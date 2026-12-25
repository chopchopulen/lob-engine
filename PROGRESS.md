# Progress

| Phase | State |
|---|---|
| 0 Data and integrity | Done: STATUS.md, AUDIT.md, results/integrity.json, results/reproduction.json |
| 1 Plan | Done: PLAN.md |
| 2 Order flow | Done: results/ofi.json |
| 3 Market maker | Done: results/mm_replay.json |
| 4 Execution | Done: results/execution.json |
| 5 Dashboard | Done: dashboard/index.html |
| 6 Verify, explain, report | Done: EXPLAIN.md, INTERVIEW_QA.md, REPORT.md, docs/FINAL_NUMBERS.md section (d) |
| Extra ideas 11 and 12 | Done: results/extras.json |
| Extra idea 15, sanitizer hang | Diagnosed: AUDIT.md 9 |
| Follow-up: Nasdaq fees | Done: results/fees.json |
| Follow-up: trades that skip the queue | Tested, cause open: results/queue_skips.json, AUDIT.md 4 |
| Follow-up: 14 new days | Done, none missing: results/replication.json |

## Rebuild everything

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j8
scripts/run_pipeline.sh                                   # needs the raw days, see STATUS.md
for s in integrity analyze_ofi analyze_mm analyze_exec analyze_extras analyze_classification record_samples reproduce_old extract_citable; do
  .venv/bin/python scripts/$s.py; done
.venv/bin/python scripts/stream_itch.py                   # new days, about 150 GB streamed, five tickers kept
for s in fetch_fees replicate analyze_queue; do .venv/bin/python scripts/$s.py; done
.venv/bin/python scripts/build_dashboard_data.py
.venv/bin/python scripts/run_tests.py
.venv/bin/python scripts/build_dashboard_data.py          # picks up the test results
.venv/bin/python scripts/build_docs.py                    # STATUS, AUDIT, EXPLAIN, INTERVIEW_QA, REPORT, README, FINAL_NUMBERS
```

Not done, on purpose: quoting inside the spread (idea 13).
