# SPDX-License-Identifier: Apache-2.0
import pathlib
import subprocess
import tempfile
import unittest

from nqonl import parse_record, encode_record


class NqonlNanaaIntegrationTest(unittest.TestCase):
    def test_nanaa_parses_nqonl_manifest(self):
        root = pathlib.Path(__file__).resolve().parents[1]
        cli = root.parent / "NANAA" / "build" / "bin" / "nanaa"
        if not cli.exists():
            self.skipTest("NANAA CLI not built")
        rec = encode_record({"record": "tensor", "value": {"name": "w", "dtype": "b158", "shape": [4, 4]}})
        parsed = parse_record(rec)
        self.assertEqual(parsed["value"]["dtype"], "b158")
        with tempfile.TemporaryDirectory() as tmp:
            p = pathlib.Path(tmp) / "manifest.nqonl"
            p.write_text(rec + "\n", encoding="utf-8")
            res = subprocess.run([str(cli), "parse-nqonl", str(p)], check=True, capture_output=True, text=True)
            self.assertIn("Valid NQONL records: 1", res.stdout)


if __name__ == "__main__":
    unittest.main()
