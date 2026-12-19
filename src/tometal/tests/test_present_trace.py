import unittest

from present_trace import parse, summarize


class TraceTest(unittest.TestCase):
    def test_time_domain_and_unique_frames(self):
        data = parse("""[MetalTrace] render 10 3.90
[MetalTrace] render 11 4.01
[MetalTrace] render 12 4.02
[MetalTrace] tick 0 4.00 4.01 4.02
[MetalTrace] tick 11 4.01 4.02 4.03
[MetalTrace] present 12 4.02 0
[MetalTrace] present 11 4.01 4.025
[MetalTrace] present 10 3.91 4.0
[MetalTrace] present 11 4.02 4.025
[MetalTrace] present 13 4.99 5.0
""".splitlines())
        sample = summarize(data, 4, 5)
        self.assertEqual(sample["render_fps"], 2)
        self.assertEqual(sample["ticks_per_sec"], 2)
        self.assertEqual(sample["empty_ticks"], 1)
        self.assertEqual(sample["present_fps"], 4)
        self.assertEqual(sample["dropped"], 1)
        self.assertEqual(sample["shown_fps"], 2)
        self.assertEqual(sample["distinct_source_frames"], 2)
        self.assertEqual(sample["p95_ms"], 25)

    def test_delay_uses_display_window(self):
        data = parse("""[MetalTrace] present 1 0.975 1.000
[MetalTrace] present 2 1.004 0
[MetalTrace] present 3 1.010 1.025
[MetalTrace] present 4 1.994 2.000
""".splitlines())
        sample = summarize(data, 1, 2)
        self.assertEqual(sample["median_submit_to_present_ms"], 20)

    def test_no_visible_frames(self):
        data = parse(["[MetalTrace] render 1 2.01", "[MetalTrace] present 1 2.1 0"])
        sample = summarize(data, 2, 3)
        self.assertEqual(sample["shown_fps"], 0)
        self.assertIsNone(sample["p95_ms"])
        self.assertIsNone(sample["median_submit_to_present_ms"])
        with self.assertRaises(ValueError):
            summarize(data, 3, 3)


if __name__ == "__main__":
    unittest.main()
