"""Byte-exact, aligned immutable packing; no generated texture dependency."""
import copy
import hashlib
import importlib
import json
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
try:
    pack_immutable = importlib.import_module('scripts.gr3_immutable_overlap').pack_immutable
except ModuleNotFoundError:
    pack_immutable = None


def sha(data):
    return hashlib.sha256(data).hexdigest()


def fixture(payloads):
    blob = b''.join(payloads)
    offset = 0
    assets = []
    for index, data in enumerate(payloads):
        assets.append(dict(name=str(index), offset=offset, length=len(data),
                           sha256=sha(data), marker={'index': index}))
        offset += len(data)
    return dict(schema='fixture', blob_length=len(blob), blob_sha256=sha(blob), assets=assets), blob


class ImmutableOverlapTests(unittest.TestCase):
    def pack(self, manifest, blob, **kwargs):
        self.assertIsNotNone(pack_immutable, 'lossless immutable overlap helper is missing')
        return pack_immutable(manifest, blob, **kwargs)

    def assert_faithful(self, old, source, new, packed):
        self.assertEqual(len(old['assets']), len(new['assets']))
        self.assertEqual(new['blob_length'], len(packed))
        self.assertEqual(new['blob_sha256'], sha(packed))
        for before, after in zip(old['assets'], new['assets']):
            self.assertEqual({k: v for k, v in before.items() if k != 'offset'},
                             {k: v for k, v in after.items() if k != 'offset'})
            self.assertEqual(after['offset'] % 64, 0)
            expected = source[before['offset']:before['offset'] + before['length']]
            self.assertEqual(packed[after['offset']:after['offset'] + after['length']], expected)

    def test_exact_overlap_and_duplicates_preserve_logical_records(self):
        a, b, c = (bytes([n]) * 64 for n in (1, 2, 3))
        manifest, source = fixture([a + b, b + c, a + b])
        unchanged = copy.deepcopy(manifest)
        new, packed = self.pack(manifest, source, reorder=False)
        self.assertEqual(packed, a + b + c)
        self.assertEqual([x['offset'] for x in new['assets']], [0, 64, 0])
        self.assertEqual(manifest, unchanged)
        self.assert_faithful(manifest, source, new, packed)

    def test_aligned_interior_alias_and_zero_surface_share_parent_bytes(self):
        a, z, c = b'A' * 64, bytes(128), b'C' * 64
        manifest, source = fixture([z, a + z + c, bytes(64)])
        new, packed = self.pack(manifest, source)
        self.assertEqual(packed, a + z + c)
        self.assertEqual(new['assets'][0]['offset'], 64)
        self.assert_faithful(manifest, source, new, packed)

    def test_longest_overlap_handles_nonmonotonic_periodic_prefixes(self):
        a, b, c = b'A' * 64, b'B' * 64, b'C' * 64
        manifest, source = fixture([a + b + a + b + a + b, a + b + a + b + a + c])
        new, packed = self.pack(manifest, source, reorder=False)
        self.assertEqual(len(packed), 8 * 64)
        self.assert_faithful(manifest, source, new, packed)

    def test_unaligned_shared_bytes_never_create_unaligned_bindings(self):
        manifest, source = fixture([b'A' * 96 + b'B' * 32, b'B' * 32 + b'C' * 96])
        new, packed = self.pack(manifest, source)
        self.assertEqual(len(packed), 256)
        self.assert_faithful(manifest, source, new, packed)

    def test_reordering_improves_chain_and_is_deterministic(self):
        a, b, c, d, e = (bytes([n]) * 64 for n in range(1, 6))
        manifest, source = fixture([a + b, d + e, b + c, c + d])
        fixed, fixed_blob = self.pack(manifest, source, reorder=False)
        new, packed = self.pack(manifest, source)
        self.assertEqual(len(packed), 5 * 64)
        self.assertLess(len(packed), len(fixed_blob))
        self.assertEqual(self.pack(manifest, source), (new, packed))
        self.assert_faithful(manifest, source, new, packed)

    def test_rejects_stale_hash_bounds_and_non_aligned_extents(self):
        manifest, source = fixture([b'A' * 128])
        for field, value in (('sha256', '0' * 64), ('offset', 64), ('length', 127)):
            invalid = copy.deepcopy(manifest)
            invalid['assets'][0][field] = value
            with self.subTest(field=field), self.assertRaises(ValueError):
                self.pack(invalid, source)
        invalid = copy.deepcopy(manifest)
        invalid['blob_sha256'] = '0' * 64
        with self.assertRaises(ValueError):
            self.pack(invalid, source)
        with self.assertRaises(ValueError):
            self.pack(manifest, source, alignment=3)

    def test_empty_assets_are_valid_but_empty_asset_payload_is_rejected(self):
        manifest, source = fixture([])
        new, packed = self.pack(manifest, source)
        self.assertEqual(packed, b'')
        self.assertEqual(new['assets'], [])
        invalid, source = fixture([b''])
        with self.assertRaises(ValueError):
            self.pack(invalid, source)

    def test_existing_smaller_source_is_retained_without_claiming_candidate_order(self):
        source = b'A' * 64 + b'B' * 64 + b'C' * 64
        manifest, _ = fixture([source[64:], source[:128]])
        manifest['assets'][0]['offset'] = 64
        manifest['assets'][1]['offset'] = 0
        manifest.update(blob_length=len(source), blob_sha256=sha(source))
        new, packed = self.pack(manifest, source, reorder=False)
        self.assertEqual(packed, source)
        self.assertEqual(new['packing']['strategy'], 'retained-smaller-source')
        self.assertEqual(new['packing']['physical_root_order'], [])
        self.assert_faithful(manifest, source, new, packed)

    def test_small_random_payloads_verify_against_original_bytes(self):
        import random
        randomizer = random.Random(20261202)
        for case in range(24):
            payloads = [b''.join(bytes([randomizer.randrange(4)]) * 64
                                for _ in range(randomizer.randrange(1, 9)))
                        for _ in range(7)]
            manifest, source = fixture(payloads)
            for reorder in (False, True):
                with self.subTest(case=case, reorder=reorder):
                    new, packed = self.pack(manifest, source, reorder=reorder)
                    self.assertLessEqual(len(packed), len(source))
                    self.assert_faithful(manifest, source, new, packed)

    def test_r24_all_99_nv12_assets_remain_byte_exact_in_one_blob(self):
        directory = ROOT / 'builds/gr3-controls-wb-r24-20261202/native-final'
        path = directory / 'M10V-runtime-manifest.json'
        if not path.exists():
            self.skipTest('optional pinned R24 artifact unavailable')
        runtime = json.loads(path.read_text())
        binary = (directory / 'M10V-runtime-arm.bin').read_bytes()
        effects = runtime['pure_isp_effects']
        textures = effects['runtime_assets']
        imprints = effects['imprint']['assets']
        base = textures['base']
        source = binary[base - runtime['base']:imprints['base'] - runtime['base'] + imprints['bytes']]
        assets = copy.deepcopy(textures['manifest']['assets'])
        for asset in assets:
            asset['name'] = 'texture/' + asset['name']
        for index, original in enumerate(imprints['manifest']['assets']):
            asset = copy.deepcopy(original)
            asset['name'] = f'imprint/{index}'
            asset['offset'] += imprints['base'] - base
            assets.append(asset)
        manifest = dict(schema='r24-combined', blob_length=len(source),
                        blob_sha256=sha(source), assets=assets)
        new, packed = self.pack(manifest, source)
        self.assertEqual(len(new['assets']), 99)
        self.assertLessEqual(len(packed), len(source) - 57000)
        for asset in new['assets']:
            self.assertEqual(asset['length'], asset['stride'] * asset['height'] * 3 // 2)
        self.assert_faithful(manifest, source, new, packed)


if __name__ == '__main__':
    unittest.main()
