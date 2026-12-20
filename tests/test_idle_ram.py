#!/usr/bin/env python3
import importlib.util
from pathlib import Path
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("idle_ram", ROOT / "tools/ci/idle-ram.py")
idle_ram = importlib.util.module_from_spec(spec)
spec.loader.exec_module(idle_ram)


class SampleTests(unittest.TestCase):
    def test_guest_usage_swap_and_component_pss_are_separate(self):
        with tempfile.TemporaryDirectory() as temp:
            proc = Path(temp)
            (proc / "meminfo").write_text(
                "MemTotal: 4096 kB\nMemAvailable: 2048 kB\n"
                "SwapTotal: 1024 kB\nSwapFree: 1000 kB\n"
            )
            (proc / "7").mkdir()
            (proc / "7/smaps_rollup").write_text("Pss: 512 kB\n")
            report = idle_ram.sample(proc, [7, 9, 7])
            self.assertEqual(report["guest_used_bytes"], 2048 * 1024)
            self.assertEqual(report["swap_used_bytes"], 24 * 1024)
            self.assertEqual(report["selected_process_pss_bytes"], {7: 512 * 1024, 9: None})
            self.assertEqual(report["whole_guest_idle_target_bytes"], 100_000_000)

    def test_bad_guest_values_are_rejected(self):
        with tempfile.TemporaryDirectory() as temp:
            proc = Path(temp)
            (proc / "meminfo").write_text(
                "MemTotal: 2 kB\nMemAvailable: 3 kB\nSwapTotal: 0 kB\nSwapFree: 0 kB\n"
            )
            with self.assertRaises(ValueError):
                idle_ram.sample(proc, [])


if __name__ == "__main__":
    unittest.main()
