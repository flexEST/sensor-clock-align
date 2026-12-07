"""Exercise the built CLI with Python's standard library."""
import pathlib
import subprocess
import tempfile
import unittest
import sys

exe = pathlib.Path(sys.argv.pop(1)).resolve()

class Alignment(unittest.TestCase):
    def run_case(self, anchors, events, threshold, status, fragments=()):
        with tempfile.TemporaryDirectory() as d:
            a, e = pathlib.Path(d)/"a.csv", pathlib.Path(d)/"e.csv"
            a.write_text("sensor_tick,reference_tick\n" + anchors)
            e.write_text("sensor_tick\n" + events)
            result = subprocess.run([str(exe), str(a), str(e), str(threshold)],
                                    capture_output=True, text=True)
        self.assertEqual(result.returncode, status, result)
        for s in fragments:
            self.assertIn(s, result.stdout + result.stderr)
        if status == 2:
            self.assertFalse(result.stdout)
        return result.stdout

    def test_offset(self):
        self.run_case("0,10\n5,15\n10,20\n", "7\n", 0, 0, ["7,17,in_range,residual_within_limit"])
    def test_drift_residual(self):
        self.run_case("100,200\n150,256\n200,310\n", "128\n", 1, 0,
                      ["# scale=110/100", "residual_ticks=1", "128,231,in_range"])
    def test_threshold_exceeded(self):
        self.run_case("100,200\n150,256\n200,310\n", "128\n", 0, 1, ["residual_exceeded"])
    def test_extrapolate_either_side(self):
        self.run_case("10,0\n15,5\n20,10\n", "0\n25\n", 0, 1,
                      ["0,-10,extrapolated", "25,15,extrapolated"])
    def test_unvalidated_two_anchors(self):
        self.run_case("100,200\n200,300\n", "110\n", 0, 1, ["unavailable", "110,210,in_range,unvalidated"])
    def test_bad_anchor_order(self):
        self.run_case("100,200\n200,199\n", "110\n", 0, 2, ["strictly increasing"])
    def test_round_half_away_from_anchor(self):
        self.run_case("10,10\n12,11\n14,12\n", "9\n11\n13\n", 0, 1,
                      ["9,9,extrapolated", "11,11,in_range", "13,12,in_range"])
    def test_large_products(self):
        self.run_case("0,0\n400000000000,200000000000\n800000000000,400000000000\n",
                      "999999999999\n", 0, 1, ["999999999999,500000000000,extrapolated"])
    def test_enforce_scale_bound(self):
        self.run_case("0,0\n2,5\n", "1\n", 0, 2, ["scale outside"])
    def test_malformed_input_rejected_before_output(self):
        self.run_case("0,0\n1,1\n2,2\n", "1\n6,9\n", 0, 2, ["wrong number of fields"])

if __name__ == "__main__":
    unittest.main()
