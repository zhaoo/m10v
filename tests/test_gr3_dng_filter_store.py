"""Persistent global DNG policy: actual journal/cache logic with faulted I/O."""
import ctypes as C
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
READ=C.CFUNCTYPE(C.c_int,C.c_void_p,C.c_uint32,C.c_void_p)
WRITE=C.CFUNCTYPE(C.c_int,C.c_void_p,C.c_uint32,C.c_void_p)

class Cache(C.Structure):
    _fields_=[(key,C.c_uint32) for key in ('committed','sequence','busy','reserved')]

class IO(C.Structure):
    _fields_=[('context',C.c_void_p),('read',READ),('write',WRITE)]

class DngFilterStoreTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory();cls.addClassCleanup(cls.tmp.cleanup)
        lib=Path(cls.tmp.name)/'store.dylib'
        subprocess.run(['clang','-O2','-shared','-fPIC','-I',str(ROOT/'native/gr3'),
            str(ROOT/'native/gr3/m10v_dng_filter_policy.c'),
            str(ROOT/'native/gr3/m10v_dng_filter_store.c'),'-o',str(lib)],
            check=True,capture_output=True)
        cls.lib=C.CDLL(str(lib))
        cls.lib.m10v_dng_filter_store_value.restype=C.c_uint32

    def setUp(self):
        self.cache=Cache();self.pages={};self.calls=[]
        self.fail_write=False;self.corrupt=False;self.during_write=None;self.read_error=False
        def read(ctx,page,out):
            self.calls.append(('read',page))
            if self.read_error:return -1
            if page not in self.pages:return 0
            C.memmove(out,self.pages[page],16);return 1
        def write(ctx,page,data):
            self.calls.append(('write',page))
            if self.during_write:self.during_write()
            if self.fail_write:return 0
            raw=C.string_at(data,16)
            self.pages[page]=raw[:9]+b'\0'*7 if self.corrupt else raw
            return 1
        self.read=READ(read);self.write=WRITE(write)
        self.io=IO(None,self.read,self.write)

    def call(self,name,*args):
        return getattr(self.lib,'m10v_dng_filter_store_'+name)(C.byref(self.cache),*args)

    def test_missing_legacy_records_default_off_and_capture_never_reads_storage(self):
        self.assertEqual(self.call('load',C.byref(self.io)),0)
        self.assertEqual(self.calls,[('read',0),('read',1)])
        for _ in range(10):self.assertEqual(self.call('value'),0)
        self.assertEqual(len(self.calls),2)

    def test_save_readback_and_reboot_keep_global_policy(self):
        self.assertEqual(self.call('load',C.byref(self.io)),0)
        self.assertEqual(self.call('save',C.byref(self.io),1),0)
        self.assertEqual(self.call('value'),1)
        self.assertEqual(self.calls[-2:],[('write',1),('read',1)])
        self.cache=Cache()
        self.assertEqual(self.call('load',C.byref(self.io)),0)
        self.assertEqual(self.call('value'),1)
        self.assertEqual(self.call('save',C.byref(self.io),0),0)
        self.assertEqual(self.call('value'),0)

    def test_failed_write_or_readback_does_not_publish(self):
        self.call('load',C.byref(self.io))
        for failure in ('fail_write','corrupt'):
            self.call('load',C.byref(self.io))
            setattr(self,failure,True)
            self.assertLess(self.call('save',C.byref(self.io),1),0)
            self.assertEqual(self.call('value'),0)
            self.assertEqual(self.cache.sequence,0)
            self.assertEqual(self.cache.busy,0)
            setattr(self,failure,False)

    def test_io_failure_is_distinct_from_missing_and_never_initializes_cache(self):
        self.read_error=True
        self.assertLess(self.call('load',C.byref(self.io)),0)
        self.assertEqual(self.cache.committed,0)
        self.assertLess(self.call('save',C.byref(self.io),1),0)
        self.assertFalse(any(kind=='write' for kind,_ in self.calls))

    def test_unconfirmed_write_requires_reload_before_another_save(self):
        self.call('load',C.byref(self.io))
        self.during_write=lambda:setattr(self,'read_error',True)
        self.assertEqual(self.call('save',C.byref(self.io),1),-5)
        self.assertEqual(self.call('value'),0)
        self.during_write=None;self.read_error=False;self.calls.clear()
        self.assertEqual(self.call('save',C.byref(self.io),1),-5)
        self.assertEqual(self.calls,[])
        self.assertEqual(self.call('load',C.byref(self.io)),0)
        self.assertEqual(self.call('value'),1)

    def test_save_never_overwrites_only_valid_page_regardless_of_sequence_parity(self):
        record=C.create_string_buffer(16)
        self.lib.m10v_dng_filter_encode(record,2,1)
        self.pages[1]=record.raw
        self.assertEqual(self.call('load',C.byref(self.io)),0)
        self.calls.clear()
        self.assertEqual(self.call('save',C.byref(self.io),0),0)
        self.assertEqual(self.calls,[('write',0),('read',0)])
        self.assertEqual(self.pages[1],record.raw)

    def test_capture_reads_previous_commit_during_write_and_writer_reentry_rejected(self):
        self.call('load',C.byref(self.io));observed=[]
        def reenter():
            observed.append(self.call('value'))
            observed.append(self.call('save',C.byref(self.io),1))
        self.during_write=reenter
        self.assertEqual(self.call('save',C.byref(self.io),1),0)
        self.assertEqual(observed,[0,-3])
        self.assertEqual(self.call('value'),1)

    def test_noop_and_invalid_value_never_write_and_warm_missing_records_rejected(self):
        self.call('load',C.byref(self.io));self.calls.clear()
        self.assertEqual(self.call('save',C.byref(self.io),0),0)
        self.assertEqual(self.call('save',C.byref(self.io),2),-1)
        self.assertEqual(self.calls,[])
        self.assertEqual(self.call('save',C.byref(self.io),1),0)
        self.pages.clear()
        self.assertLess(self.call('load',C.byref(self.io)),0)
        self.assertEqual(self.call('value'),1)
