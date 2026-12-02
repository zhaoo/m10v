"""DNG setting artwork preserves every unrelated menu record and size budget."""
import importlib.util
from pathlib import Path
import struct
import sys
import unittest

ROOT=Path(__file__).resolve().parents[1]

class DngMenuArtTests(unittest.TestCase):
    def test_new_setting_preserves_existing_artwork_and_bounded_native_patches(self):
        script=ROOT/'scripts/build_gr3_dng_menu_art.py'
        self.assertTrue(script.is_file(),'DNG setting resource generator is missing')
        sys.path.insert(0,str(ROOT/'scripts'))
        self.addCleanup(lambda:sys.path.remove(str(ROOT/'scripts')))
        spec=importlib.util.spec_from_file_location('dng_menu_art',script)
        module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
        donor=(ROOT/'web/gr3/MENU-R8.M10').read_bytes()
        result,manifest=module.build(donor)
        magic,version,count,size=struct.unpack_from('<4sIII',result)
        self.assertEqual((magic,version,count,size),(b'MNU9',9,578,len(result)))
        self.assertLess(size,32*1024*1024)
        self.assertEqual(manifest['dng_filter']['label'],'DNG滤镜')
        self.assertFalse(manifest['dng_filter']['default'])
        for index in range(count):
            def record(data):
                offset,checksum,x,y,w,h=struct.unpack_from('<IIHHHH',data,16+index*16)
                n=1024+w*h if index>=512 and w*h else w*h*4
                return checksum,x,y,w,h,data[offset:offset+n]
            new,old=record(result),record(donor)
            if index not in (8,9,507,508,509,510,511):
                self.assertEqual(new,old,f'unrelated artwork {index} changed')
            elif index>=507:
                self.assertGreater(len(new[-1]),0)
                self.assertLessEqual(len(new[-1]),48*1024)
        self.assertEqual(manifest['dng_filter']['overview_rows'],{'8':5,'9':6})
