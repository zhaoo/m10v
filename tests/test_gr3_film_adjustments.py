"""Persistent five-control records keep the public library ABI unchanged."""
import ctypes
import subprocess
import tempfile
import unittest
import struct
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

class FilmAdjustmentsTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        src = Path(cls.tmp.name)/'test.c'
        src.write_text('#include "native/gr3/m10v_film_adjustments.h"\n'
          'unsigned get(unsigned p,unsigned f){return m10v_adjust_get(p,f);}\n'
          'unsigned set(unsigned p,unsigned f,unsigned v){return m10v_adjust_set(p,f,v);}\n'
          'int valid(unsigned p){return m10v_adjust_valid(p);}\n')
        lib = Path(cls.tmp.name)/'test.dylib'
        subprocess.run(['clang','-shared','-fPIC','-I',str(ROOT),str(src),'-o',str(lib)],check=True,capture_output=True)
        cls.lib = ctypes.CDLL(str(lib))
        for name in ('get','set'):
            getattr(cls.lib,name).restype=ctypes.c_uint32
    @classmethod
    def tearDownClass(cls): cls.tmp.cleanup()
    def test_neutral_defaults_and_independent_signed_nibbles(self):
        packed=0
        for f in range(5): self.assertEqual(self.lib.get(packed,f),4)
        for f,v in enumerate((0,2,4,6,8)): packed=self.lib.set(packed,f,v)
        self.assertEqual([self.lib.get(packed,f) for f in range(5)],[0,2,4,6,8])
        self.assertTrue(self.lib.valid(packed))
        for f in range(5): packed=self.lib.set(packed,f,4)
        self.assertEqual(packed,0)
    def test_invalid_ranges_never_alias_another_control(self):
        self.assertFalse(self.lib.valid(0x100000))
        self.assertFalse(self.lib.valid(9))
        self.assertEqual(self.lib.set(0,5,8),0)
        self.assertEqual(self.lib.set(0,0,9),0)
    def test_only_pinned_read_only_zero_slice_can_overlap_its_texture_parent(self):
        from scripts.build_gr3_isp_effect_render import _pinned_zero_alias
        small=dict(base=0x54bfc600,bytes=1536,width=32,height=16,stride=64)
        parent=dict(base=0x54bfb000,bytes=49152,width=128,height=256,stride=128)
        self.assertTrue(_pinned_zero_alias(small,parent))
        self.assertTrue(_pinned_zero_alias(parent,small))
        self.assertFalse(_pinned_zero_alias({**small,'base':small['base']+64},parent))
        self.assertFalse(_pinned_zero_alias(small,{**parent,'base':parent['base']+64}))
    def test_diagnostic_log_decodes_five_controls_as_signed_values_and_keeps_failures(self):
        from scripts.read_gr3_debug_log import page_records
        page=bytearray(4096)
        header=[0x4744564d,1,123,1,1,1,1]+[0]*9
        record=[0x474c564d,1,1,70,30,0,8,(2<<16)|0xfffe,123,1]+[0]*6
        header[15]=zlib.crc32(struct.pack('<15I',*header[:15]))
        record[15]=zlib.crc32(struct.pack('<15I',*record[:15]))
        struct.pack_into('<16I',page,0,*header);struct.pack_into('<16I',page,64,*record)
        self.assertEqual(page_records(page)[1][0]['film_adjustment'],
            {'field':'高低调','before':-4,'after':4,'slot':2,'result':-2})
