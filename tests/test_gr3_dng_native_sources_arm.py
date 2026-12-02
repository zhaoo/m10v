"""Original Store pointer wiring only; no pixel or hardware completion claims."""
import hashlib
from pathlib import Path
import struct
import unittest
from unicorn import arm_const as A
from tests.test_gr3_isp_base import StockISP

ROOT=Path(__file__).resolve().parents[1]

class DngNativeSourceTests(unittest.TestCase):
    def test_actual_store_setup_and_selectors_preserve_three_distinct_preview_sources(self):
        rom=(ROOT/'builds/gr3-extension-validation/official-rtos.bin').read_bytes()
        self.assertEqual(hashlib.sha256(rom).hexdigest(),
            '8a4eafcad2716e0b21e9909264e1242e534f0e39e05cba82a53546ceb4070b67')
        e=StockISP(rom);r=e.alloc(0x5000);si=e.alloc(0x1000);fp=e.alloc(0x100)+0x80
        e.w32(r+0x44c8,si);e.w32(r+0x190,0x71000000)
        e.w32(r+0x1a4,57600);e.w32(r+0x954,0x72000000)
        e.u.reg_write(A.UC_ARM_REG_R0,r);e.u.reg_write(A.UC_ARM_REG_R4,r)
        e.u.reg_write(A.UC_ARM_REG_R11,fp)
        e.u.emu_start(0x5350e93c,0x5350ea00,count=200)
        self.assertEqual(e.u.reg_read(A.UC_ARM_REG_PC),0x5350ea00)
        c=r+0xb4c
        expected={0x40:0xb0,0x44:0xd0,0x48:0xf0,0x4c:0x110,
                  0x50:0x130,0x54:0x148,0x58:0x160,0x5c:0x178}
        for slot,offset in expected.items():
            self.assertEqual(struct.unpack('<I',e.u.mem_read(c+slot,4))[0],r+offset)
        for index,offset in enumerate((0xb0,0xd0,0xf0,0x110)):
            e.u.mem_write(r+offset,b'\1')
            e.u.mem_write(r+offset+0x10,struct.pack('<HH',160,120))
        for index,offset in enumerate((0x130,0x148,0x160,0x178)):
            e.w32(r+offset,0x73000000+index*0x100000)
            e.w32(r+offset+0xc,1000+index)
        # Native geometry helpers are leaves; no image source is dereferenced.
        e.services.update((0x536a2f50,0x536a3008))
        pointers={}
        for kind in range(5):
            out=e.alloc(0x50);e.call(0x5350afec,0,out,c,kind)
            pointers[kind]=struct.unpack('<I',e.u.mem_read(out+0x34,4))[0]
        self.assertEqual(pointers,{0:0x73000000,1:0x73100000,2:0x73200000,
                                   3:0x73300000,4:0x72000000})
        # type3 points at a developed encoded output; RAW is a separate API.
        self.assertNotIn(0x71000000,pointers.values())
        self.assertEqual(e.assertions,[])
