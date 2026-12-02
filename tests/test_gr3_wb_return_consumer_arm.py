"""Actual native WB route consumer and retained-controller lifecycle.

The R23 factory returned null after save/cancel. Original5316ca60 has no null
guard before its5316ca90 vtable load; exercising the genuine consumer catches
the device fault rather than accepting a stubbed controller return.
"""
import unittest
from unicorn import UC_HOOK_CODE
from unicorn import arm_const as A
from tests import test_gr3_adjustment_responsiveness_arm as responsiveness


class WhiteBalanceReturnConsumerTests(unittest.TestCase):
    setUpClass=classmethod(responsiveness.AdjustmentResponsivenessTests.setUpClass.__func__)
    call=responsiveness.AdjustmentResponsivenessTests.call
    publish_owner=responsiveness.AdjustmentResponsivenessTests.publish_owner
    selection_machine=responsiveness.AdjustmentResponsivenessTests.selection_machine
    editor=responsiveness.AdjustmentResponsivenessTests.editor
    packed=responsiveness.AdjustmentResponsivenessTests.packed

    def consumer(self,e):
        # Only the UI service singleton is a leaf. The route query, its actual
        # TopMenu factory and the controller-vtable read execute unchanged.
        gate=e.alloc(32);e.u.mem_write(gate+0x10,b'\1')
        def singleton(u,at,size,unused):
            u.reg_write(A.UC_ARM_REG_R0,gate)
            u.reg_write(A.UC_ARM_REG_PC,u.reg_read(A.UC_ARM_REG_LR))
        hook=e.u.hook_add(UC_HOOK_CODE,singleton,begin=0x5320afbc,end=0x5320afbc)
        try:
            e.call(0x5316ca60,0,0x0200f10b)
            self.assertEqual(e.u.reg_read(A.UC_ARM_REG_R0),1)
        finally:e.u.hook_del(hook)

    def test_native_consumer_resolves_retained_page_after_save_and_cancel(self):
        for save in (True,False):
            with self.subTest(save=save):
                self.real_wb_return=True
                e,c,ui,w,pad,body=self.editor()
                self.call(e,'m10v_wb_accept' if save else 'm10v_wb_cancel',w)
                self.assertEqual(self.queued_routes[-1],(w,0x02000014,0x10000000))
                self.consumer(e)
                self.call(e,'m10v_wb_leave',w)
                self.consumer(e)
                self.assertEqual(self.body_writes,[])

    def test_repeated_native_return_finalize_and_reentry_reuse_the_same_page(self):
        self.real_wb_return=True
        e,c,ui,w,pad,body=self.editor();constructed=[]
        def observe(u,at,size,unused):constructed.append(u.reg_read(A.UC_ARM_REG_R0))
        hook=e.u.hook_add(UC_HOOK_CODE,observe,begin=0x531c1d20,end=0x531c1d20)
        try:
            for cycle in range(4):
                self.call(e,'m10v_wb_accept' if cycle%2==0 else 'm10v_wb_cancel',w)
                self.consumer(e)
                self.call(e,'m10v_wb_leave',w)
                # Actual common close resets the return marker/parent.
                e.u.reg_write(A.UC_ARM_REG_R4,w)
                e.u.emu_start(0x5316cb74,0x5316cb8c,count=20)
                self.assertEqual(e.u.mem_read(w+0x154,1),b'\0')
                self.call(e,'m10v_wb_open',ui,0)
                self.assertEqual(self.call(e,'m10v_wb_factory'),w)
                # Actual common enter installs route/parent before virtual enter.
                e.u.reg_write(A.UC_ARM_REG_R4,w)
                e.u.reg_write(A.UC_ARM_REG_R5,0x0200f10b)
                e.u.reg_write(A.UC_ARM_REG_R2,0x02000014)
                e.u.emu_start(0x5316dfe8,0x5316dff4,count=10)
                self.call(e,'m10v_wb_enter',w,0x0200f10b,0)
                self.assertEqual(self.call(e,'m10v_wb_factory'),w)
        finally:e.u.hook_del(hook)
        self.assertEqual(constructed,[],'return/reentry must not reconstruct retained widgets')
        self.assertEqual(self.body_writes,[])

    def test_dispose_calls_native_non_deleting_destructor_once(self):
        e,c,ui,w,pad,body=self.editor();counts={'destructor':0,'graphics_cleanup':0}
        def graphics(u,at,size,unused):
            if at==0x531c1328:counts['destructor']+=1;return
            # The test constructor supplies fake widgets; only their cleanup
            # and BaseController cleanup are leaves, not the WB destructor.
            counts['graphics_cleanup']+=1
            u.reg_write(A.UC_ARM_REG_R0,0)
            u.reg_write(A.UC_ARM_REG_PC,u.reg_read(A.UC_ARM_REG_LR))
        hooks=[e.u.hook_add(UC_HOOK_CODE,graphics,begin=at,end=at)
               for at in (0x531c1328,0x5316cde8,0x5316c774)]
        try:
            self.call(e,'m10v_wb_dispose',w-0x74c0)
            self.assertEqual(self.call(e,'m10v_wb_factory'),0)
            self.call(e,'m10v_wb_dispose',w-0x74c0)
        finally:
            for hook in hooks:e.u.hook_del(hook)
        self.assertEqual(counts,{'destructor':1,'graphics_cleanup':2})
        self.assertEqual(self.body_writes,[])
