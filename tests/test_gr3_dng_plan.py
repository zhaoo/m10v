"""Pinned real native planner metadata, host C execution; no DSP or firmware build."""
import ctypes as C
import hashlib
from pathlib import Path
import subprocess
import tempfile
import unittest
from collections import Counter

ROOT = Path(__file__).resolve().parents[1]
CAPACITY = 128
SIZE = 0x404
# Captured by executing official GR III 2.10 53511418; header remains1.
STEPS = {0: [(1, 19, 0), (10, 0, 0), (1, 0, 0), (10, 0, 0), (3, 2, 0), (3, 3, 0), (1, 16, 0), (10, 0, 0), (1, 1, 0), (10, 0, 0), (1, 8, 0), (10, 0, 0), (2, 5, 0), (1, 9, 0), (10, 0, 0), (1, 2, 0), (10, 0, 0), (5, 2, 0), (10, 0, 0), (1, 4, 0), (10, 0, 0), (3, 1, 0), (1, 21, 0), (10, 0, 0), (1, 12, 0), (10, 0, 0), (1, 10, 0), (10, 0, 0), (3, 12, 0), (1, 11, 0), (10, 0, 0), (3, 22, 0), (1, 5, 0), (10, 0, 0), (4, 0, 0), (1, 6, 0), (10, 0, 0), (3, 5, 0), (3, 6, 0), (5, 1, 0), (10, 0, 0), (1, 7, 0), (10, 0, 0), (3, 8, 0), (3, 7, 0), (3, 4, 0), (11, 0, 0)], 1: [(1, 19, 0), (10, 0, 0), (1, 0, 0), (10, 0, 0), (3, 2, 0), (3, 3, 0), (1, 16, 0), (10, 0, 0), (1, 1, 0), (10, 0, 0), (1, 8, 0), (10, 0, 0), (2, 5, 0), (1, 9, 0), (10, 0, 0), (1, 2, 0), (10, 0, 0), (5, 2, 0), (10, 0, 0), (1, 4, 0), (10, 0, 0), (6, 2, 0), (1, 10, 0), (10, 0, 0), (3, 12, 0), (1, 11, 0), (10, 0, 0), (3, 22, 0), (1, 5, 0), (10, 0, 0), (1, 6, 0), (10, 0, 0), (3, 5, 0), (3, 6, 0), (5, 0, 0), (10, 0, 0), (5, 1, 0), (10, 0, 0), (1, 7, 0), (10, 0, 0), (3, 8, 0), (3, 7, 0), (3, 4, 0), (11, 0, 0)]}
SHA = {0: '1b28d92039e26dc1e2aa70ca89da764640936236d0c7f46db404494520557c8d',
       1: 'c5d004a00c39030f809fef77430845affcbd65a7613908bbcf582ad3a3d2dc44'}


class Plan(C.Structure):
    _fields_ = [('header', C.c_uint32), ('kind', C.c_uint32 * CAPACITY),
                ('module', C.c_uint16 * CAPACITY), ('extra', C.c_uint16 * CAPACITY)]


class Result(C.Structure):
    _fields_ = [('source_count', C.c_uint32), ('total_count', C.c_uint32),
                ('prefix_begin', C.c_uint32), ('prefix_end', C.c_uint32)]


def source_plan(mode=0, steps=None):
    plan = Plan()
    plan.header = 1
    for index, (kind, module, extra) in enumerate(STEPS[mode] if steps is None else steps):
        plan.kind[index], plan.module[index], plan.extra[index] = kind, module, extra
    return plan


def rows(plan, count):
    return [(plan.kind[i], plan.module[i], plan.extra[i]) for i in range(count)]


class DngPlanTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.lib = None
        source = ROOT / 'native/gr3/m10v_dng_plan.c'
        if not source.exists():
            return
        cls.tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.tmp.cleanup)
        library = Path(cls.tmp.name) / 'plan.dylib'
        subprocess.run(['clang', '-O2', '-shared', '-fPIC', '-Wall', '-Wextra', '-Werror',
                        '-I', str(source.parent), str(source), '-o', str(library)],
                       check=True, capture_output=True)
        cls.lib = C.CDLL(str(library))
        cls.lib.m10v_dng_plan_build.argtypes = [C.POINTER(Plan), C.POINTER(Plan),
                                              C.c_uint32, C.POINTER(Result)]
        cls.lib.m10v_dng_plan_build.restype = C.c_int

    def function(self):
        self.assertIsNotNone(self.lib, 'native stock-first plan helper is missing')
        return self.lib.m10v_dng_plan_build

    def invoke(self, source, mode=0):
        output = Plan.from_buffer_copy(b'\xa5' * SIZE)
        result = Result.from_buffer_copy(b'\xc3' * C.sizeof(Result))
        rc = self.function()(C.byref(source), C.byref(output), mode, C.byref(result))
        return rc, output, result

    def assert_rejected(self, source, mode=0):
        original = bytes(source)
        rc, output, result = self.invoke(source, mode)
        self.assertLess(rc, 0)
        self.assertEqual(bytes(source), original)
        self.assertEqual(bytes(output), b'\xa5' * SIZE)
        self.assertEqual(bytes(result), b'\xc3' * C.sizeof(Result))

    def test_native_layout_and_exact_stock_first_prefix_for_both_modes(self):
        self.assertEqual(C.sizeof(Plan), SIZE)
        for mode, added in ((0, 14), (1, 10)):
            with self.subTest(mode=mode):
                source = source_plan(mode)
                self.assertEqual(hashlib.sha256(bytes(source)).hexdigest(), SHA[mode])
                original = bytes(source)
                rc, output, result = self.invoke(source, mode)
                self.assertEqual(rc, 1)
                self.assertEqual(bytes(source), original)
                first4 = next(i for i, s in enumerate(STEPS[mode]) if s[:2] == (1, 4))
                first6 = next(i for i, s in enumerate(STEPS[mode]) if s[:2] == (1, 6))
                prefix = []
                for i in range(first4, first6 + 1):
                    if STEPS[mode][i][0] == 1:
                        prefix.extend(STEPS[mode][i:i + 2])
                expected = STEPS[mode][:first4] + prefix + STEPS[mode][first4:]
                self.assertEqual(len(prefix), added)
                self.assertEqual((result.source_count, result.total_count, result.prefix_begin,
                                  result.prefix_end),
                                 (len(STEPS[mode]), len(expected), first4, first4 + added))
                self.assertEqual(output.header, 1)
                self.assertEqual(rows(output, len(expected)), expected)
                self.assertEqual(rows(output, CAPACITY)[len(expected):],
                                 [(0, 0, 0)] * (CAPACITY - len(expected)))
                for kind in (2, 3, 4, 5, 6, 11):
                    self.assertEqual(Counter(s for s in expected if s[0] == kind),
                                     Counter(s for s in STEPS[mode] if s[0] == kind))
                self.assertEqual(sum(s[:2] == (1, 19) for s in expected), 1)

    def test_preserves_all_original_and_copied_extra_words(self):
        steps = [(kind, module, 1000 + i) for i, (kind, module, _) in enumerate(STEPS[0])]
        source = source_plan(steps=steps)
        rc, output, result = self.invoke(source)
        self.assertEqual(rc, 1)
        begin, end = result.prefix_begin, result.prefix_end
        self.assertEqual(rows(output, begin), steps[:begin])
        self.assertEqual(rows(output, result.total_count)[end:], steps[begin:])
        copied = rows(output, result.total_count)[begin:end]
        self.assertTrue(all(step in steps for step in copied))
        self.assertTrue(all(step[2] >= 1000 for step in copied))

    def test_rejects_unsupported_modes_and_mismatched_native_mode(self):
        for mode in (2, 7, 12, 0xffffffff):
            self.assert_rejected(source_plan(), mode)
        self.assert_rejected(source_plan(1), 0)
        self.assert_rejected(source_plan(0), 1)

    def test_rejects_corrupt_steps_headers_and_missing_waits(self):
        cases = []
        for header in (0, 47, 0xa55a5aa5):
            plan = source_plan(); plan.header = header; cases.append(plan)
        for index, field, value in ((0, 'kind', 99), (0, 'module', 24),
                                    (20, 'kind', 3), (19, 'module', 9),
                                    (35, 'module', 8), (41, 'module', 4),
                                    (46, 'kind', 0), (28, 'kind', 10)):
            plan = source_plan(); getattr(plan, field)[index] = value; cases.append(plan)
        for index, plan in enumerate(cases):
            with self.subTest(case=index):
                self.assert_rejected(plan)

    def test_capacity_exact_fit_and_overflow_without_writes(self):
        for extra, expected in ((67, 1), (68, -1)):
            steps = STEPS[0][:-1] + [(3, 22, 0)] * extra + STEPS[0][-1:]
            source = source_plan(steps=steps)
            if expected < 0:
                self.assert_rejected(source)
            else:
                rc, output, result = self.invoke(source)
                self.assertEqual(rc, 1)
                self.assertEqual(result.total_count, CAPACITY)
                self.assertEqual(output.kind[CAPACITY - 1], 11)

    def test_rejects_null_unaligned_and_overlapping_source_output_or_result(self):
        function = self.function()
        memory = C.create_string_buffer(2 * SIZE + 8)
        address = C.addressof(memory)
        source = source_plan()
        result = Result.from_buffer_copy(b'\xc3' * C.sizeof(Result))
        for delta in (0, 4, 64, SIZE - 4):
            C.memmove(address, C.byref(source), SIZE)
            before = bytes(memory)
            rc = function(C.cast(address, C.POINTER(Plan)),
                          C.cast(address + delta, C.POINTER(Plan)), 0, C.byref(result))
            self.assertLess(rc, 0)
            self.assertEqual(bytes(memory), before)
        output = Plan.from_buffer_copy(b'\xa5' * SIZE)
        for p, q, r in ((None, C.byref(output), C.byref(result)),
                        (C.byref(source), None, C.byref(result)),
                        (C.byref(source), C.byref(output), None),
                        (C.byref(source), C.byref(output), C.cast(C.byref(source), C.POINTER(Result))),
                        (C.byref(source), C.byref(output), C.cast(C.byref(output), C.POINTER(Result))),
                        (C.cast(address + 1, C.POINTER(Plan)), C.byref(output), C.byref(result))):
            self.assertLess(function(p, q, 0, r), 0)
        self.assertEqual(bytes(output), b'\xa5' * SIZE)
        self.assertEqual(bytes(result), b'\xc3' * C.sizeof(Result))
        C.memmove(address, C.byref(source), SIZE)
        self.assertEqual(function(C.cast(address, C.POINTER(Plan)),
                                  C.cast(address + SIZE, C.POINTER(Plan)),
                                  0, C.byref(result)), 1)

    def test_unused_source_tail_is_not_published(self):
        source = source_plan()
        for index in range(len(STEPS[0]), CAPACITY):
            source.kind[index], source.module[index], source.extra[index] = 99, 0xabcd, 0xef01
        rc, output, result = self.invoke(source)
        self.assertEqual(rc, 1)
        self.assertEqual(rows(output, CAPACITY)[result.total_count:],
                         [(0, 0, 0)] * (CAPACITY - result.total_count))

    def test_optional_actual_arm_exports_match_pinned_fixtures(self):
        for mode in (0, 1):
            path = Path(f'/tmp/m10v-native-plan-mode{mode}.bin')
            if not path.exists():
                self.skipTest('optional native ARM planner export absent')
            self.assertEqual(path.read_bytes(), bytes(source_plan(mode)))


if __name__ == '__main__':
    unittest.main()
