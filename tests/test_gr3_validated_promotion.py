import hashlib,json,os,tempfile,unittest,zipfile
from pathlib import Path
from scripts.promote_gr3_validated import PAYLOADS,promote
class ValidatedPromotionTests(unittest.TestCase):
 def setUp(self):
  if not os.environ.get('M10V_VALIDATED_SOURCE_ZIP') or not os.environ.get('M10V_FORMAL_ZIP'):self.skipTest('requires actual validated and formal ZIPs')
  self.source=Path(os.environ['M10V_VALIDATED_SOURCE_ZIP']);self.formal=Path(os.environ['M10V_FORMAL_ZIP'])
 def test_actual_release_preserves_all_seven_camera_payloads_and_acceptance(self):
  with zipfile.ZipFile(self.source) as a,zipfile.ZipFile(self.formal) as b:
   m=json.loads(b.read('manifest.json'))
   self.assertEqual(m['schema'],'m10v-gr3-formal-package/v1');self.assertTrue(m['cameraTested']);self.assertTrue(m['diagnosticsEnabled'])
   self.assertEqual(m['validatedSourceZipSha256'],hashlib.sha256(self.source.read_bytes()).hexdigest())
   for name in PAYLOADS:self.assertEqual(a.read(name),b.read(name),name)
   self.assertIsNone(b.testzip())
 def test_unconfirmed_zip_hash_cannot_be_promoted(self):
  with tempfile.TemporaryDirectory() as d:
   out=Path(d)/'release.zip'
   with self.assertRaisesRegex(ValueError,'user-validated'):promote(self.source,out,'0'*64)
   self.assertFalse(out.exists())
