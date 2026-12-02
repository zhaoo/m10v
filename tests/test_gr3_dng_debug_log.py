import struct,unittest,zlib
from scripts.read_gr3_debug_log import page_records
class DngDebugLogTests(unittest.TestCase):
 def test_decoder_names_stock_fallback_and_body_wb_and_signed_error(self):
  body=0x80000000|(3<<1)|(12<<9)|(16<<14)|(25<<19)|(4<<27)
  rows=[(430,0x60000000,0,0xfffffffb,7),(431,0x60001000,0,5,body),
        (431,0x60001000,1,9,614335),(431,0x60001000,2,0xfffffffd,0)]
  p=bytearray(4096);struct.pack_into('<7I',p,0,0x4744564d,1,0x12345678,len(rows),len(rows),len(rows),1)
  for i,row in enumerate(rows):
   record=bytearray(64);struct.pack_into('<10I',record,0,0x474c564d,1,i+1,*row,0x12345678,1)
   struct.pack_into('<I',record,60,zlib.crc32(record[:60]));p[64+i*64:128+i*64]=record
  struct.pack_into('<I',p,60,zlib.crc32(p[:60]))
  result=page_records(bytes(p))
  records=result['records'] if isinstance(result,dict) else result[1]
  self.assertEqual(records[0]['dng_filter']['result'],-5)
  self.assertEqual(records[1]['dng_capture']['phase_name'],'stock-fallback')
  self.assertEqual((records[1]['dng_capture']['body_gm'],records[1]['dng_capture']['body_ba']),(-2,2))
  self.assertEqual(records[3]['dng_capture']['result'],-3)
