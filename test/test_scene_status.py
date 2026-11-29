#!/usr/bin/env python3
"""Execute the production scene-status branch: zero-based payload, no invented scene."""
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]
source=(ROOT/'src/NeoPixelModule.cpp').read_text()
branch=source[source.index('        case kSegScene:'):source.index('        case kSegRgb:')]
code=r'''
#include <cassert>
#include <cstdint>
enum { kSegScene, KoNEO_SceneState=646, DPT_Value_1_Ucount=510 };
struct Config { uint8_t savedSceneNumber=0; } cfg;
int writes=0,raw=-1;
bool writeStatus(int ko,uint8_t value,int dpt,int mode) {
    assert(ko==KoNEO_SceneState && dpt==DPT_Value_1_Ucount && mode==2);
    ++writes;raw=value;return true;
}
bool status() { bool sent=false;int mode=2;switch(kSegScene) {
'''+branch+r'''
}return sent;}
int main() {
 assert(!status() && writes==0); // no active scene must not mean scene 1
 cfg.savedSceneNumber=1;assert(status() && raw==0);
 cfg.savedSceneNumber=10;assert(status() && raw==9);
 cfg.savedSceneNumber=64;assert(status() && raw==63); // reserved/learn bits clear
 cfg.savedSceneNumber=65;assert(!status() && writes==3);
}
'''
with tempfile.TemporaryDirectory(prefix='neopixel-scene-status-') as directory:
    path=Path(directory);(path/'test.cpp').write_text(code)
    subprocess.run([shutil.which('clang++') or 'c++','-std=c++17','-fsanitize=address,undefined',str(path/'test.cpp'),'-o',str(path/'test')],check=True)
    subprocess.run([str(path/'test')],check=True)
print('Scene status: active recall, zero-based DPT18 payload, absent and invalid scenes passed')
