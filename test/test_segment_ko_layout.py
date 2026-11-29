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
            if re.fullmatch(r"NEO_\d+Reserve[1-5]", name):
                reserved[name] = dict(element.attrib)
            objects[number] = name
            names[name] = number
            attributes[name] = dict(element.attrib)
        element.clear()
    additions = ['CCTRel', 'SecondaryRGB', 'SecondaryRGBState', 'SecondaryWW',
                 'SecondaryWWState', 'SecondaryCW', 'SecondaryCWState']
    for segment in range(1, 17):
        first = 600 + (segment - 1) * 65
        assert names[f'NEO_{segment}SegmentPower'] == first
        assert all(objects[n].startswith(f'NEO_{segment}') for n in range(first, first + 65))
        for offset, suffix in enumerate(additions, 53):
            assert names[f'NEO_{segment}{suffix}'] == first + offset
        for slot, suffix in enumerate(['CCTPercentState', 'HueState', 'SaturationState', 'ValueState', 'CCTPercent'], 60):
            assert names[f'NEO_{segment}{suffix}'] == first + slot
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
            assert attributes[f'NEO_{segment}{suffix}']['CommunicationFlag'] == 'Disabled'
    assert not any(name.startswith('NEOC_') for name in names)
    lmg = [number for number, name in objects.items() if name.startswith('LMG_')]
    assert min(lmg) == 1642 and max(lmg) == 1999, lmg
    assert names['NEO_16SecondaryCWState'] == 1634
    template = ET.parse(ROOT / 'src/NeoPixel.Segment.templ.xml')
    ns = {'k': 'http://knx.org/xml/project/20'}
    refs = template.findall('.//k:ComObjectRef', ns)
    assert all(any(ref.get("RefId").endswith(f"%CC%{slot:03d}") for ref in refs) for slot in range(65,70))
    parameters = template.findall('.//k:Parameters/k:Union/k:Parameter', ns)
    duration = next(p for p in parameters if p.get('Name') == 'NEO%C%DimmingSeconds')
    assert duration.get('Offset') == '695'
    assert not any(p.get('Offset') == '695' and p is not duration for p in parameters)
    assert max(objects) == 2057  # BI/BTN unchanged; the reserve does not raise the table maximum.
    print(f'{variant}: all 16 segments have 65 consecutive objects including CCT/HSV feedback; no KO number collisions')


if __name__ == '__main__':
    check('Dev')
    check('Release')
