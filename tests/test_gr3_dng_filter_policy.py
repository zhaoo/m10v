"""DNG policy codec and per-exposure original settings, independent of pixels."""
import ctypes as C
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]

class DngFilterPolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory();cls.addClassCleanup(cls.tmp.cleanup)
        p=Path(cls.tmp.name)/'policy.dylib'
        subprocess.run(['clang','-O2','-shared','-fPIC','-I',str(ROOT/'native/gr3'),
            str(ROOT/'native/gr3/m10v_dng_filter_policy.c'),'-o',str(p)],check=True,capture_output=True)
        cls.lib=C.CDLL(str(p))
        cls.lib.m10v_dng_filter_pack.restype=C.c_uint32

    def record(self,seq,value):
        out=C.create_string_buffer(16)
        self.assertEqual(self.lib.m10v_dng_filter_encode(out,seq,value),1)
        return out

    def test_record_roundtrip_and_invalid_crc_never_enable_filter(self):
        for value in (0,1):
            r=self.record(123,value);seq=C.c_uint32(999);enabled=C.c_uint32(999)
            self.assertEqual(self.lib.m10v_dng_filter_decode(r,C.byref(seq),C.byref(enabled)),1)
            self.assertEqual((seq.value,enabled.value),(123,value))
            r[8]=bytes([r.raw[8]^1])
            self.assertEqual(self.lib.m10v_dng_filter_decode(r,C.byref(seq),C.byref(enabled)),0)
            self.assertEqual((seq.value,enabled.value),(123,value))

    def test_default_is_off_and_invalid_enable_is_rejected(self):
        self.assertEqual(self.lib.m10v_dng_filter_default(),0)
        r=C.create_string_buffer(b'\xa5'*16,16)
        self.assertEqual(self.lib.m10v_dng_filter_encode(r,1,2),0)
        self.assertEqual(r.raw,b'\xa5'*16)

    def test_snapshot_retains_body_wb_tone_and_clarity_at_both_axes_extremes(self):
        for enabled in (0,1):
            for gm,ba in ((0,28),(28,0),(14,14)):
                p=self.lib.m10v_dng_filter_pack(enabled,253,gm,ba,25,8)
                self.assertEqual(p&1,enabled)
                self.assertEqual((p>>1)&255,253)
                self.assertEqual((p>>9)&31,gm)
                self.assertEqual((p>>14)&31,ba)
                self.assertEqual((p>>19)&255,25)
                self.assertEqual((p>>27)&15,8)
                self.assertTrue(p&0x80000000)
        for args in [(2,0,14,14,25,4),(0,256,14,14,25,4),(0,0,29,14,25,4),(0,0,14,29,25,4),(0,0,14,14,256,4),(0,0,14,14,25,9)]:
            self.assertEqual(self.lib.m10v_dng_filter_pack(*args),0)

    def select(self,a,b):
        seq=C.c_uint32(777);enabled=C.c_uint32(777)
        chosen=self.lib.m10v_dng_filter_select(a,b,C.byref(seq),C.byref(enabled))
        return chosen,seq.value,enabled.value

    def test_journal_selects_committed_generation_and_handles_wrap(self):
        self.assertEqual(self.select(self.record(1,0),self.record(2,1)),(1,2,1))
        self.assertEqual(self.select(self.record(2,0),self.record(1,1)),(0,2,0))
        self.assertEqual(self.select(self.record(0xffffffff,1),self.record(0,0)),(1,0,0))
        self.assertEqual(self.select(self.record(8,0),self.record(8,0)),(0,8,0))

    def test_torn_write_keeps_previous_value_and_ambiguous_records_are_rejected(self):
        old=self.record(11,0);new=self.record(12,1)
        # Every truncated replacement is represented by native read's zeroed buffer.
        for length in range(16):
            torn=C.create_string_buffer(new.raw[:length]+b'\0'*(16-length),16)
            # Trailing CRC zero bytes can already coincide with the full record.
            expected=(1,12,1) if torn.raw==new.raw else (0,11,0)
            self.assertEqual(self.select(old,torn),expected)
        self.assertEqual(self.select(None,new),(1,12,1))
        self.assertEqual(self.select(old,None),(0,11,0))
        for a,b in ((None,None),(self.record(4,0),self.record(4,1)),
                    (self.record(4,0),self.record(0x80000004,1))):
            self.assertEqual(self.select(a,b),(-1,777,777))
