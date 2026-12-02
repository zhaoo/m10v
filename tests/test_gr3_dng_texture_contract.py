"""Pinned resource packing provides code space without changing any ISP field."""
from copy import deepcopy
import hashlib
import json
from pathlib import Path
import unittest

ROOT=Path(__file__).resolve().parents[1]

class DngTextureContractTests(unittest.TestCase):
    def test_packed_fields_are_exact_and_only_complete_pinned_layout_allows_aliases(self):
        path=ROOT/'native/gr3/isp-texture-overlap.json'
        self.assertTrue(path.is_file(),'lossless DNG texture layout is missing')
        contract=json.loads(path.read_text())
        old=ROOT/'builds/gr3-controls-wb-r24-20261202/native-final'
        m=json.loads((old/'M10V-runtime-manifest.json').read_text())
        image=(old/'M10V-runtime-arm.bin').read_bytes()
        resource=m['pure_isp_effects']['runtime_assets'];offset=resource['base']-m['base']
        blob=image[offset:offset+resource['bytes']]
        from scripts.gr3_immutable_overlap import pack_immutable
        packed,result=pack_immutable(resource['manifest'],blob)
        self.assertEqual(hashlib.sha256(result).hexdigest(),contract['blob_sha256'])
        self.assertEqual(len(result),contract['blob_length'])
        self.assertEqual(resource['bytes']-len(result),57408)
        for before,after,pin in zip(resource['manifest']['assets'],packed['assets'],contract['assets']):
            self.assertEqual(after,pin)
            self.assertEqual(blob[before['offset']:before['offset']+before['length']],
                             result[after['offset']:after['offset']+after['length']])
        from scripts.build_gr3_isp_effect_render import _validated,EXTERNALS
        fields=[dict(base=contract['base']+v['offset'],bytes=v['length'],width=v['width'],
                     height=v['height'],stride=v['stride']) for v in packed['assets']]
        pairs=lambda values:[values[n:n+2] for n in range(0,len(values),2)]
        rainbows=fields[37:]
        bindings={'grain':fields[0],'leaks':pairs(fields[1:19]),'leaks_vertical':pairs(fields[19:37]),
            'rainbows':[[pairs(rainbows[b*24+v*6:b*24+v*6+6]) for v in range(4)] for b in range(2)]}
        external={name:0x540d0000+i*16 for i,name in enumerate(EXTERNALS)}
        _validated(0x541e0000,bindings,external)
        bad=deepcopy(bindings);bad['grain']['base']+=64
        with self.assertRaisesRegex(ValueError,'overlap'):_validated(0x541e0000,bad,external)
