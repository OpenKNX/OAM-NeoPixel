#!/usr/bin/env python3
"""Execute the production dimming loop with real Segment and RGB/HSV conversion code."""
from pathlib import Path
import subprocess, tempfile, shutil
ROOT=Path(__file__).resolve().parents[1]
source=(ROOT/'src/SegmentController.cpp').read_text()
loop=source[source.index('void SegmentController::processActiveDimming()'):source.index('// Segment KO processor wrapper')]
helper=source[source.index('void SegmentController::applyColorChannelDimming('):source.index('void SegmentController::processColorChannelKo(')]
start=source[source.index('void SegmentController::startStopDimming('):source.index('// ========== Helper Functions')]
STUB=r'''
#include "Segment.h"
#include "KnxColorControl.h"
#include "colorhelper.h"
#include <vector>
#include <cassert>
struct NeoPixelBusModule {
 struct SegmentConfig {
  enum DimmingChannel {NONE,BRIGHTNESS,RED,GREEN,BLUE,WHITE,WARM_WHITE,COOL_WHITE,HUE,SATURATION,VALUE,CCT};
  Segment* segment;
  uint8_t savedBrightness=200,currentH=0,currentS=0,currentV=0;
  uint16_t dimmingCctPosition=0,dimmingCctLevel=0;
  bool hsvTracked=false;
  uint8_t dimmingWhiteScale=1;
  int16_t dimmingWhiteWW=-1;
  uint32_t dimmingDurationMs=3000;
  KnxColorControl::Ramp ramps[CCT+1];
  struct EM {bool isRunning(){return false;} void reapplyMasterBrightness(Segment*) {assert(false);}} emController;
 };
 std::vector<SegmentConfig> _segments;
 uint8_t global=255;
 uint8_t getGlobalBrightness(){return global;}
 void applyWhiteLevel(size_t i,uint16_t level){_segments[i].segment->setPrimaryWhiteLevel(level);}
 void captureDirectColor(size_t){}
 void queueStatus(size_t,bool){}
 void cctRange(size_t,uint16_t& w,uint16_t& c){w=2700;c=6500;}
 void applyCct(size_t i,uint16_t k,uint16_t level) {
  auto* seg=_segments[i].segment;uint8_t ww,cw;
  ProtocolHelper::kelvinToWWCW(k,ww,cw,2700,6500);
  seg->setPrimaryColor(0,0,0,(uint16_t(ww)*level+127)/255,(uint16_t(cw)*level+127)/255);seg->getConfig().primaryKelvin=k;
 }
};
struct SegmentController {
 NeoPixelBusModule* _module;
 void processActiveDimming();
 void applyColorChannelDimming(Segment*,uint8_t,int16_t);
 void startStopDimming(uint8_t,uint8_t,uint8_t);
};
'''
TEST=r'''
int main(){
 VirtualStrip strip(2,ColorOrder::RGBCCT);Segment seg(&strip,0,1);
 NeoPixelBusModule m;m._segments.push_back({&seg});SegmentController c{&m};auto& cfg=m._segments[0];
 using C=NeoPixelBusModule::SegmentConfig;
 seg.setPrimaryColor(100,110,120,60,180);seg.getConfig().primaryKelvin=4000;
 c.startStopDimming(0,C::RED,9);c.startStopDimming(0,C::GREEN,1);c.startStopDimming(0,C::BLUE,0x0a);
 fakeNow=1000;c.processActiveDimming();
 assert(seg.getConfig().r()==185&&seg.getConfig().g()==25&&seg.getConfig().b()==205);
 assert(seg.getConfig().ww()==60&&seg.getConfig().cw()==180&&seg.getConfig().primaryKelvin==4000);
 c.startStopDimming(0,C::RED,0);assert(!cfg.ramps[C::RED].active&&cfg.ramps[C::GREEN].active);
 c.startStopDimming(0,C::WHITE,1);fakeNow=2000;c.processActiveDimming();
 assert(seg.getConfig().ww()+seg.getConfig().cw()==155&&seg.getConfig().primaryKelvin==4000);
 c.startStopDimming(0,C::WHITE,1);fakeNow=5000;c.processActiveDimming();assert(!seg.getConfig().ww()&&!seg.getConfig().cw());
 c.startStopDimming(0,C::WHITE,9);fakeNow=6000;c.processActiveDimming();
 assert(seg.getConfig().ww()+seg.getConfig().cw()==85&&seg.getConfig().cw()>seg.getConfig().ww()*2);
 seg.setPrimaryRGB(0,0,0);cfg.hsvTracked=false;c.startStopDimming(0,C::VALUE,9);fakeNow=7000;c.processActiveDimming();
 assert(seg.getConfig().r()==85&&seg.getConfig().g()==85&&seg.getConfig().b()==85&&seg.getConfig().primaryKelvin==4000);
 const auto before=seg.getConfig();m.global=128;c.startStopDimming(0,C::VALUE,0);c.startStopDimming(0,C::WHITE,0);c.startStopDimming(0,C::BRIGHTNESS,1);
 fakeNow=8000;c.processActiveDimming();assert(cfg.savedBrightness==115);
 assert(seg.getConfig().primaryRGBW==before.primaryRGBW&&seg.getConfig().cw()==before.cw()&&seg.getConfig().primaryKelvin==4000);
 assert(seg.getMasterBrightness()==115*128/255);
 seg.setAll(seg.getConfig().r(),seg.getConfig().g(),seg.getConfig().b(),seg.getConfig().ww(),seg.getConfig().cw());
 uint8_t r,g,b,ww,cw;assert(seg.getPixel(0,r,g,b,ww,cw));
 const auto level=seg.getMasterBrightness();
 assert(r==(uint16_t(before.r())*level+127)/255);
 assert(ww==(uint16_t(before.ww())*level+127)/255&&cw==(uint16_t(before.cw())*level+127)/255);
 // Native channels can move independently; generic W/CCT conflicts are scoped.
 c.startStopDimming(0,C::WARM_WHITE,9);c.startStopDimming(0,C::COOL_WHITE,1);
 assert(cfg.ramps[C::WARM_WHITE].active&&cfg.ramps[C::COOL_WHITE].active);
 c.startStopDimming(0,C::CCT,9);assert(!cfg.ramps[C::WARM_WHITE].active&&!cfg.ramps[C::COOL_WHITE].active);

}
'''
with tempfile.TemporaryDirectory(prefix='neopixel-dimming-') as d:
 p=Path(d)
 (p/'Arduino.h').write_text('''#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
template<class A,class B> auto min(A a,B b)->decltype(a+b){return a<b?a:b;}
template<class A,class B> auto max(A a,B b)->decltype(a+b){return a>b?a:b;}
inline uint32_t fakeNow=0;
inline uint32_t millis(){return fakeNow;}
template<class T,class L,class H> T constrain(T v,L lo,H hi){return std::max<T>(lo,std::min<T>(hi,v));}
''')
 (p/'OpenKNX.h').write_text('#pragma once\n#define logInfoP(...) ((void)0)\n#define logDebugP(...) ((void)0)\n#define logWarningP(...) ((void)0)\n#define logErrorP(...) ((void)0)\ninline int freeMemory(){return 1000000;}\n')
 (p/'HardwareConfig.h').write_text('#pragma once\n'+''.join(f'#define HW_LEVELSHIFTER_{n} {i}\n' for i,n in enumerate(['NONE','TXS0108E','SN74HCT125','SN74AHCT125','SN74LV8T245'])))
 (p/'test.cpp').write_text(STUB+loop+helper+start+TEST)
 lib=ROOT/'lib/OFM-NeoPixel/src'
 strip='-Wl,-dead_strip' if __import__('sys').platform=='darwin' else '-Wl,--gc-sections'
 subprocess.run([shutil.which('clang++') or 'c++','-std=c++17','-fsanitize=address,undefined','-ffunction-sections',strip,'-I'+str(p),'-I'+str(lib),'-I'+str(ROOT/'src'),str(p/'test.cpp'),str(lib/'Segment.cpp'),str(lib/'VirtualStrip.cpp'),str(ROOT/'src/colorhelper.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
print('Production independent ramps, partial stop, native white ratio, HSV Value and master cascade passed')
