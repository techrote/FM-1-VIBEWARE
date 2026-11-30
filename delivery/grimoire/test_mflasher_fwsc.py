import importlib.util
import json
import pathlib
import struct
import tempfile
import unittest

P = pathlib.Path(__file__).with_name("mflasher_fwsc.py")
spec = importlib.util.spec_from_file_location("fw", P)
fw = importlib.util.module_from_spec(spec)
spec.loader.exec_module(fw)


class PackageTests(unittest.TestCase):
    def test_crc_known_answer(self):
        self.assertEqual(fw.crc16(b"123456789"), 0x31C3)

    def test_roundtrip_nonzero_crc(self):
        flash = bytes((i * 17) & 255 for i in range(0x6000))
        self.assertNotEqual(fw.crc16(flash), 0)
        raw = fw.package("FM-1_GRIMOIRE-P0", flash)
        ident, out = fw.parse(raw)
        self.assertEqual(ident, "FM-1_GRIMOIRE-P0")
        self.assertEqual(out, flash)
        self.assertEqual(raw, fw.package(ident, flash))

    def test_ufw_crc_field_is_at_offset_four(self):
        flash = bytes([0x55]) * 0x6000
        raw = fw.package("FM-1_GRIMOIRE-P0", flash)
        image = b"".join(raw[i * 48:i * 48 + 47] for i in range(20)) + raw[960:]
        entry = fw.enc(image[0x40:0x90])
        self.assertEqual(struct.unpack_from("<H", entry, 2)[0], 0)  # index
        self.assertEqual(struct.unpack_from("<H", entry, 4)[0], fw.crc16(flash))

    def test_damage_rejected(self):
        raw = bytearray(fw.package("FM-1_GRIMOIRE-P0", bytes([0x55]) * 0x6000))
        for index in (0, 70, len(raw) - 1):
            changed = bytearray(raw)
            changed[index] ^= 1
            with self.assertRaises(ValueError):
                fw.parse(bytes(changed))

    def test_truncation_rejected(self):
        raw = fw.package("FM-1_GRIMOIRE-P0", bytes(0x6000))
        for size in (0, 100, 1000, 0x1000, len(raw) - 1):
            with self.assertRaises(ValueError):
                fw.parse(raw[:size])

    def test_alignment_and_capacity_rejected(self):
        for size in (0x4000, 0x4001, 0x101000):
            with self.assertRaises(ValueError):
                fw.package("FM-1_GRIMOIRE-P0", bytes(size))

    def test_identity_rejections(self):
        for identity in ("SMK-37_001", "FM-1_", "FM-1_X" * 5,
                         "FM-1_\u00e9", "FM-1_w", "FM-1_A\n"):
            with self.assertRaises(ValueError, msg=identity):
                fw.package(identity, bytes(0x6000))

    def test_wrong_model_on_parse_rejected(self):
        raw = bytearray(fw.package("FM-1_GRIMOIRE-P0", bytes(0x6000)))
        raw[47] = ord("X") + 1
        with self.assertRaises(ValueError):
            fw.parse(bytes(raw))

    def test_sfc_roundtrip_and_wrong_key(self):
        plain = bytes((i * 11 + 3) & 255 for i in range(0x100))
        encrypted = fw.sfc_crypt_area(plain, 0x980f)
        self.assertNotEqual(encrypted, plain)
        self.assertEqual(fw.sfc_crypt_area(encrypted, 0x980f), plain)
        self.assertNotEqual(fw.sfc_crypt_area(encrypted, 0x375f), plain)

    def test_sfc_offset_changes_cipher(self):
        plain = bytes(range(32))
        self.assertNotEqual(fw.sfc_crypt_area(plain, 0x980f, 0),
                            fw.sfc_crypt_area(plain, 0x980f, 32))

    def test_sfc_bad_bounds(self):
        for key, offset, length in ((-1, 0, 32), (65536, 0, 32),
                                    (0, -32, 32), (0, 1, 32), (0, 0, 31)):
            with self.assertRaises(ValueError):
                fw.sfc_crypt_area(bytes(length), key, offset)

    def test_backup_key_metadata(self):
        with tempfile.TemporaryDirectory() as directory:
            path = pathlib.Path(directory) / "fm1.json"
            path.write_text(json.dumps({"chip key": "0x980F"}))
            self.assertEqual(fw.chip_key_from_backup_json(str(path)), 0x980f)
            for bad in ({}, [], {"chip key": "0x10000"}, {"chip key": "980F"}):
                path.write_text(json.dumps(bad))
                with self.assertRaises(ValueError):
                    fw.chip_key_from_backup_json(str(path))


if __name__ == "__main__":
    unittest.main()
