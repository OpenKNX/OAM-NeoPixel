#include "KnxColorControl.h"
#include <cassert>
using namespace KnxColorControl;
int main() {
 assert(cctPosition(2700,2700,6500)==0 && cctPosition(6500,2700,6500)==255);
 assert(cctPosition(4000,2700,6500)==87 && cctPosition(1000,2700,6500)==0);
 assert(cctPosition(9000,2700,6500)==255 && cctPosition(4000,6500,2700)==0);
 for(unsigned i=0;i<256;++i) assert(cctPosition(cctKelvin(i,2700,6500),2700,6500)==i);
 uint8_t mask; bool starts;
 uint8_t rgb[]={9,0,1}; assert(relative(rgb,3,false,mask,starts)&&mask==14&&starts);
 uint8_t rgbw[]={9,0,1,0,10}; assert(relative(rgbw,5,true,mask,starts)&&mask==10&&starts);
 rgbw[4]=0; assert(relative(rgbw,5,true,mask,starts)&&!starts);
 rgbw[4]=8;rgbw[0]=0; assert(relative(rgbw,5,true,mask,starts)&&!starts);
 rgbw[0]=0x19;assert(!relative(rgbw,5,true,mask,starts));
 assert(!relative(rgb,2,false,mask,starts));assert(!relative(rgb,4,false,mask,starts));
 uint8_t abs[]={0x11,0x22,0x33,0x44,0,15}; assert(absoluteWhite(abs,6));abs[4]=1;assert(!absoluteWhite(abs,6));
 for (unsigned code=0;code<8;++code) for(unsigned direction=0;direction<2;++direction) {
  Ramp a; a.start(code|(direction<<3),0); assert(a.active==(code!=0));
  int total=0;for(uint32_t t=40;t<=3000;t+=40) total+=a.step(t,3000);
  const int expected=code<=1?255:(255+(1<<(code-1))-1)/(1<<(code-1));
  assert(total==(code?expected:0)*(direction?1:-1));
 }
 Ramp r,g,b;r.start(9,0);g.start(0x0a,0);b.start(1,0);
 assert(r.step(1000,3000)==85 && g.step(1000,3000)==85 && b.step(1000,3000)==-85);
 r.start(0,1000); assert(!r.active && g.active && b.active);
 assert(g.step(2000,3000)==43 && !g.active && b.step(2000,3000)==-85);
 Ramp wrap;wrap.start(9,0xfffffff0u);assert(wrap.step(0x54,3000)==8);
 Ramp tiny;tiny.start(9,0);assert(tiny.step(1,3000)==0);assert(tiny.step(40,3000)==3);
}
