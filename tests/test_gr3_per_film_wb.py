"""Final per-film WB axes share the existing word without changing state ABI."""
import unittest
import struct
import zlib
from tests import test_gr3_film_adjustments as adjustments

def wb(gm,ba):
    return (0x400|gm|(ba<<5))<<20

class WhiteBalancePackingTests(unittest.TestCase):
    setUpClass=classmethod(adjustments.FilmAdjustmentsTests.setUpClass.__func__)
    tearDownClass=classmethod(adjustments.FilmAdjustmentsTests.tearDownClass.__func__)
    def test_explicit_center_and_extremes_are_distinct_from_inheritance(self):
        for gm,ba in ((14,14),(0,0),(28,28),(0,28),(28,0)):
            p=wb(gm,ba)
            self.assertNotEqual(p,0)
            self.assertTrue(self.lib.valid(p),(gm,ba))
            for f,v in enumerate((0,2,4,6,8)):
                p=self.lib.set(p,f,v)
            self.assertEqual(p&0x7ff00000,wb(gm,ba))
            self.assertEqual([self.lib.get(p,f) for f in range(5)],[0,2,4,6,8])

    def test_invalid_axis_reserved_bit_and_unenabled_payload_are_rejected(self):
        for p in (wb(29,14),wb(14,29),wb(31,31),0x80000000,0x100000,0x3ff00000):
            self.assertFalse(self.lib.valid(p),hex(p))

    def test_diagnostic_page_decodes_axes_and_failed_save_for_the_selected_film(self):
        from scripts.read_gr3_debug_log import page_records
        p=wb(0,28);page=bytearray(4096)
        header=[0x4744564d,1,123,1,1,1,1]+[0]*9
        record=[0x474c564d,1,1,422,2,66,p,0xfffffffe,123,1]+[0]*6
        header[15]=zlib.crc32(struct.pack('<15I',*header[:15]));record[15]=zlib.crc32(struct.pack('<15I',*record[:15]))
        struct.pack_into('<16I',page,0,*header);struct.pack_into('<16I',page,64,*record)
        self.assertEqual(page_records(page)[1][0]['white_balance'],
            {'slot':2,'film':66,'native_gm':0,'native_ba':28,'gm_shift':-14,'ba_shift':14,'result':-2})
