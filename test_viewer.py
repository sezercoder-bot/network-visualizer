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
        for row in ["86400,TCP,3", "0,TCP,-1", "1,,10"]:
            self.path.write_text("second,protocol,bytes\n" + row)
            with self.assertRaisesRegex(ValueError, "line 2"):
                load(self.path)
