#!/usr/bin/env python3
"""Check the generated ETS object table for contiguous segments and module collisions."""
from pathlib import Path
import re
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]


def check(variant):
    path = ROOT / f'src/NeoPixel-{variant}.debug.xml'
    if not path.exists():
        raise AssertionError(f'Generate {variant} application first: {path}')
    objects = {}
    reserved = {}
    names = {}
    attributes = {}
    for _, element in ET.iterparse(path, events=('end',)):
        if element.tag.endswith('}ComObject'):
            number, name = int(element.get('Number')), element.get('Name')
            assert number not in objects, (variant, number, objects.get(number), name)
            if re.fullmatch(r"NEO_\d+Reserve[1-8]", name):
                reserved[name] = dict(element.attrib)
            objects[number] = name
            names[name] = number
            attributes[name] = dict(element.attrib)
        element.clear()
    expected = ['SegmentPower', 'SegmentPowerState', 'Lock', 'SegmentBrightness', 'BriRel', 'SegmentBrightnessState', 'RGB', 'RGBRel', 'RGBState', 'R', 'RRel', 'G', 'GRel', 'B', 'BRel', 'RGBW', 'RGBWRel', 'RGBWState', 'W', 'WRel', 'WW', 'WWRel', 'CW', 'CWRel', 'CCT', 'CCTRel', 'CCTState', 'CCTPercent', 'CCTPercentState', 'HCLState', 'H', 'HRel', 'HueState', 'S', 'SRel', 'SaturationState', 'V', 'VRel', 'ValueState', 'SecondaryRGB', 'SecondaryRGBState', 'SecondaryWW', 'SecondaryWWState', 'SecondaryCW', 'SecondaryCWState', 'Scene', 'SceneState', 'Fx', 'FxRel', 'FxState', 'EffectText', 'EffectTextAppend', 'EffectTextStatus', 'EmStart', 'EmStatus', 'EmStop', 'EmPause', 'EmRunState', 'EmCueSet', 'CueRel', 'EmCueStatus', 'SyncChain']
    for segment in range(1, 17):
        first = 600 + (segment - 1) * 70
        for offset, suffix in enumerate(expected):
            assert names[f'NEO_{segment}{suffix}'] == first + offset
        assert all(objects[n].startswith(f'NEO_{segment}') for n in range(first, first + 70))
        for reserve in range(1, 9):
            name = f'NEO_{segment}Reserve{reserve}'
            assert names[name] == first + 61 + reserve
            assert all(attributes[name][flag] == 'Disabled' for flag in
                       ('ReadFlag','WriteFlag','CommunicationFlag','TransmitFlag','UpdateFlag','ReadOnInitFlag'))
        for suffix in ['CCTPercentState','HueState','SaturationState','ValueState','CCTPercent']:
            item = attributes[f'NEO_{segment}{suffix}']
            assert item['DatapointType'] == ('DPST-5-3' if suffix == 'HueState' else 'DPST-5-1')
            assert item['ObjectSize'] == '1 Byte'
            status = suffix != 'CCTPercent'
            assert item['WriteFlag'] == ('Disabled' if status else 'Enabled')
            assert item['ReadFlag'] == ('Enabled' if status else 'Disabled')
        for suffix, dpt, size in [('RGBRel','DPST-254-600','3 Bytes'), ('RGBWRel','DPST-252-600','5 Bytes')]:
            item = attributes[f'NEO_{segment}{suffix}']
            assert item['DatapointType'] == dpt and item['ObjectSize'] == size
        for suffix in ['HSV','HSVState','HSVRel']:
            assert f'NEO_{segment}{suffix}' not in names
    assert not any(name.startswith('NEOC_') for name in names)
    lmg = [number for number, name in objects.items() if name.startswith('LMG_')]
    assert min(lmg) == 2002 and max(lmg) == 2359, lmg
    assert names['NEO_16Reserve8'] == 1719
    header = (ROOT / 'include/knxprod.h').read_text()
    for suffix in ['HSV', 'HSVState', 'HSVRel']:
        assert not re.search(r'^#define NEO_Ko' + suffix + r'\b', header, re.M)
    template = ET.parse(ROOT / 'src/NeoPixel.Segment.templ.xml')
    ns = {'k': 'http://knx.org/xml/project/20'}
    refs = template.findall('.//k:ComObjectRef', ns)
    assert all(any(ref.get("RefId").endswith(f"%CC%{slot:03d}") for ref in refs) for slot in range(65,70))
    parameters = template.findall('.//k:Parameters/k:Union/k:Parameter', ns)
    duration = next(p for p in parameters if p.get('Name') == 'NEO%C%DimmingSeconds')
    assert duration.get('Offset') == '695'
    assert not any(p.get('Offset') == '695' and p is not duration for p in parameters)
    assert max(objects) == 2457
    assert any(number == 2400 and name.startswith('BI_') for number, name in objects.items())
    assert all(n not in objects for n in range(1720,2000))
    assert all(not re.search(r'%CC%0(?:70|71|72|73|74|75|76|77)$', ref.get('RefId')) for ref in refs)
    print(f'{variant}: all 16 segments have 62 logically grouped objects + eight disabled reserves (stride 70); no KO number collisions')


if __name__ == '__main__':
    check('Dev')
    check('Release')
