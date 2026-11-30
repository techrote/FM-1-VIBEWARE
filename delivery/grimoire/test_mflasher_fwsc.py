import importlib.util, pathlib, tempfile, unittest
P=pathlib.Path(__file__).with_name("mflasher_fwsc.py")
s=importlib.util.spec_from_file_location("fw",P); fw=importlib.util.module_from_spec(s); s.loader.exec_module(fw)
class T(unittest.TestCase):
 def test_roundtrip(self):
  flash=bytes((i*17)&255 for i in range(0x6000))
  raw=fw.package("FM-1_GRIMOIRE-P0",flash)
  ident,out=fw.parse(raw); self.assertEqual(ident,"FM-1_GRIMOIRE-P0"); self.assertEqual(out,flash)
 def test_damage_rejected(self):
  raw=bytearray(fw.package("FM-1_GRIMOIRE-P0",bytes([0x55])*0x6000)); raw[-1]^=1
  with self.assertRaises(ValueError): fw.parse(bytes(raw))
 def test_alignment_rejected(self):
  with self.assertRaises(ValueError): fw.package("FM-1_GRIMOIRE-P0",b"x"*0x4001)
 def test_wrong_model_identity_rejected(self):
  with self.assertRaises(ValueError): fw.package("SMK-37_001",bytes(0x6000))
if __name__=="__main__": unittest.main()
