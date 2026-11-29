#!/usr/bin/env python3
"""Unsigned products must contain the master dictionary and every referenced asset."""
import importlib.util
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
from zipfile import ZipFile
import xml.etree.ElementTree as ET

ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('inputtest',ROOT/'scripts/inputtest.py')
package_module=importlib.util.module_from_spec(spec);spec.loader.exec_module(package_module)

class ProductPackage(unittest.TestCase):
    def test_complete_archive_and_missing_asset_rejection(self):
        with tempfile.TemporaryDirectory() as directory:
            root=Path(directory);(root/'src').mkdir();(root/'include').mkdir()
            (root/'include/knxprod.h').write_text('#define MAIN_ApplicationVersion 63\n#define MAIN_ApplicationNumber 1\n#define BI_ChannelCount 2\n#define BTN_ChannelCount 4\n')
            (root/'src/NeoPixel-Dev.xml').write_text(f'<KNX xmlns:op="{package_module.OP}"><op:ETS ApplicationVersion="3.15" ApplicationNumber="1"/></KNX>')
            (root/'src/NeoPixel-Dev.debug.xml').write_text(f'''<KNX xmlns="{package_module.NS}"><ManufacturerData><Manufacturer RefId="M-00FA">
              <Catalog/><Hardware/><Baggages><Baggage TargetPath="AD\\01\\3F" Name="ets.png"/></Baggages>
              <ApplicationPrograms><ApplicationProgram Id="M-00FA_A-AD01-3F-0000" ApplicationVersion="63"><Pattern Pattern="x\\z"/></ApplicationProgram></ApplicationPrograms>
              </Manufacturer></ManufacturerData></KNX>''')
            master=root/'master.xml';master.write_text('<KNX/>')
            assets=root/'release/data/NeoPixel.baggages/AD/01/3F';assets.mkdir(parents=True)
            (assets/'ets.png').write_bytes(b'referenced asset')
            with patch.dict(os.environ,{'KNX_MASTER_XML':str(master)}):
                package_module.package(root,'NeoPixel-Dev')
                with ZipFile(root/'release/NeoPixel-Dev-xknx.knxprod') as z:
                    self.assertEqual(z.read('knx_master.xml'),master.read_bytes())
                    self.assertEqual(z.read('M-00FA/Baggages/AD/01/3F/ets.png'),b'referenced asset')
                    app=ET.fromstring(z.read('M-00FA/M-00FA_A-AD01-3F-0000.xml'))
                    self.assertFalse(any(r'\z' in x.get('Pattern','') for x in app.iter()))
                (assets/'ets.png').unlink()
                with self.assertRaisesRegex(FileNotFoundError,'Missing referenced baggage'):
                    package_module.package(root,'NeoPixel-Dev')

if __name__=='__main__':unittest.main()
