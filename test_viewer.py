import os
from pathlib import Path
import tempfile
import unittest

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")

from viewer import QApplication, Window, load


class ViewerTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app = QApplication.instance() or QApplication([])

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.path = Path(temp.name) / "capture.csv"
        self.window = Window()
        self.addCleanup(self.window.close)

    def test_sample_filter(self):
        self.window.filter.setCurrentText("ICMP")
        self.assertEqual(sum(self.window.chart.values), 128)

    def test_bucket_boundaries_and_case(self):
        self.path.write_text("second,protocol,bytes\n0,tcp,10\n1,TCP,3\n60,UDP,8\n")
        self.window.show_data(self.path)
        self.assertEqual(self.window.chart.step, 2)
        self.assertEqual(self.window.chart.values, [13] + [0] * 29 + [8])
        self.window.filter.setCurrentText("TCP")
        self.assertEqual(sum(self.window.chart.values), 13)

    def test_rejects_out_of_range_values(self):
        for row in ["86400,TCP,3", "0,TCP,-1", "1,,10", "0,TCP,4294967297",
                    "+0,TCP,1", "0,TCP,1_0", " 0,TCP,1", "0,ABCDEFGHIJKLMNOPQ,1",
                    "0,TCP_1,1", "0,TCP,1,extra"]:
            with self.subTest(row=row):
                self.path.write_text("second,protocol,bytes\n" + row)
                with self.assertRaisesRegex(ValueError, "line 2"):
                    load(self.path)

    def test_empty_header_bom_and_boundaries(self):
        self.path.write_text("", encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "Expected"):
            load(self.path)
        self.path.write_text("second,protocol,bytes\n", encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "Empty capture"):
            load(self.path)
        self.path.write_bytes(
            b"\xef\xbb\xbfsecond,protocol,bytes\r\n"
            b"0,tcp,0\r\n"
            b"86399,abcdefghijklmnop,4294967296\r\n"
        )
        totals = load(self.path)
        self.assertEqual(totals[(0, "TCP")], 0)
        self.assertEqual(totals[(86399, "ABCDEFGHIJKLMNOP")], 2**32)
