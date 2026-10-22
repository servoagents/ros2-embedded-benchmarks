import importlib.util, tempfile, unittest, json
from pathlib import Path

spec = importlib.util.spec_from_file_location(
    "summary", Path(__file__).resolve().parents[1] / "scripts/summarize.py"
)
m = importlib.util.module_from_spec(spec)
spec.loader.exec_module(m)


class SummaryTest(unittest.TestCase):
    def test_censoring_and_phase_separation(self):
        with tempfile.TemporaryDirectory() as tmp:
            p = Path(tmp)
            (p / "run.json").write_text(json.dumps({"complete": True}))
            (p / "attempts.csv").write_text(
                "seq,phase,sent_ns,received_ns,status,rtt_ns\n1,warmup,0,4,received,4\n2,measure,10,20,received,10\n3,measure,30,,timeout,\n"
            )
            (p / "events.csv").write_text(
                "seq,at_ns,kind\n3,600,late\n2,25,duplicate\n"
            )
            s = m.summarize(p)
            self.assertEqual(s["phases"]["measure"]["attempted"], 2)
            self.assertEqual(s["phases"]["measure"]["timeouts"], 1)
            self.assertEqual(s["phases"]["measure"]["rtt_ns"]["p99"], 10)
            self.assertEqual(s["phases"]["measure"]["events"]["late"], 1)
            self.assertEqual(s["phases"]["warmup"]["received"], 1)

    def test_no_success(self):
        self.assertIsNone(m.percentile([], 0.99))


if __name__ == "__main__":
    unittest.main()
