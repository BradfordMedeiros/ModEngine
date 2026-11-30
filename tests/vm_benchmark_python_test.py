import subprocess
import sys
import unittest
from pathlib import Path

SCRIPT = Path(__file__).with_name("vm_benchmark_python.py")
BINARY = sys.argv.pop()


class PythonComparisonTest(unittest.TestCase):
    def run_comparison(self, *args):
        result = subprocess.run(
            [sys.executable, str(SCRIPT), "--binary", BINARY, "--samples", "1", *args],
            capture_output=True, text=True, check=True,
        )
        return result.stdout

    def test_ordinary_workloads_and_checksums(self):
        output = self.run_comparison("--iterations", "64")
        for name in ("mixed", "branches", "memory", "floating"):
            row = next(line.split() for line in output.splitlines()
                       if line.startswith(name + " "))
            self.assertEqual(len(row), 5)
            for value in row[1:]:
                self.assertGreaterEqual(float(value), 0)
            self.assertIn(f"{name}: C/VM/Python C-like checksum", output)
        self.assertIn("ordinary Python checksum", output)

    def test_integer_growth_limit(self):
        for count, skipped in ((2000, False), (2001, True)):
            output = self.run_comparison("--workload", "branches",
                                         "--iterations", str(count))
            row = next(line.split() for line in output.splitlines()
                       if line.startswith("branches "))
            self.assertEqual(row[-1] == "N/A", skipped)

    def test_float_is_not_subject_to_integer_limit(self):
        output = self.run_comparison("--workload", "floating",
                                     "--iterations", "2001")
        row = next(line.split() for line in output.splitlines()
                   if line.startswith("floating "))
        self.assertGreaterEqual(float(row[-1]), 0)


if __name__ == "__main__":
    unittest.main()
