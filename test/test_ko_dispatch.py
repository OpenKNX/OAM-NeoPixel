#!/usr/bin/env python3
"""Execute production KO classifiers with the regenerated symbolic addresses."""
from pathlib import Path
import re, subprocess, tempfile, shutil
ROOT=Path(__file__).resolve().parents[1]
source=(ROOT/'src/NeoPixelModule.cpp').read_text()
header=(ROOT/'include/knxprod.h').read_text()
constants='\n'.join(line for line in header.splitlines() if re.fullmatch(r'#define NEO_(?:Ko\w+|ChannelCount)\s+\d+',line))
a=source.index('    const int channel =',source.index('bool NeoPixelBusModule::processColourKo('))
z=source.index('    if (size_t(channel)',a)
colour=source[a:z]
em=re.search(r'if \((emKoIndex == NEO_KoEmStart.*?)\)\s*\{',source,re.S).group(1)
test=r'''
int main() {
 const std::set<int> colour={NEO_KoCCTRel,NEO_KoCCTPercent,NEO_KoCCTPercentState,NEO_KoHueState,NEO_KoSaturationState,NEO_KoValueState,
  NEO_KoSecondaryRGB,NEO_KoSecondaryRGBState,NEO_KoSecondaryWW,NEO_KoSecondaryWWState,NEO_KoSecondaryCW,NEO_KoSecondaryCWState};
 const std::set<int> em={NEO_KoEmStart,NEO_KoEmStatus,NEO_KoEmStop,NEO_KoEmCueStatus,NEO_KoEmCueSet,NEO_KoEffectText,
  NEO_KoEffectTextStatus,NEO_KoEffectTextAppend,NEO_KoSyncChain,NEO_KoEmPause,NEO_KoEmRunState};
 assert(NEO_KoBlockSize==70);
 for(int channel : {0,1,15}) for(int item=0;item<70;++item) {
  const uint16_t number=NEO_KoBlockOffset+channel*70+item;
  assert(handlesColour(number)==bool(item>=NEO_KoReserve1 || colour.count(item)));
  assert(handlesEm(item)==bool(em.count(item)));
 }
 for(uint16_t number : {0,400,599,1720,1999,2000,2400,2457}) assert(!handlesColour(number));
 assert(!handlesEm(NEO_KoCueRel));
}
'''
code='#include <cstdint>\n#include <cstddef>\n#include <cassert>\n#include <set>\n'+constants+'''
#define NEO_KoCalcChannel(number) ((number >= NEO_KoBlockOffset && number < NEO_KoBlockOffset + NEO_ChannelCount * NEO_KoBlockSize) ? (number - NEO_KoBlockOffset) / NEO_KoBlockSize : -1)
bool handlesColour(uint16_t number) {
'''+colour+'return true;\n}\nbool handlesEm(int emKoIndex){return ('+em+');}\n'+test
with tempfile.TemporaryDirectory(prefix='neopixel-ko-dispatch-') as directory:
 p=Path(directory);(p/'test.cpp').write_text(code)
 subprocess.run([shutil.which('clang++') or 'c++','-std=c++17','-fsanitize=address,undefined',str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
print('Production colour/EM classifiers: segments 1, 2, 16, all 70 slots and following modules passed')
