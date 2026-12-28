# Changelog

Results are in [`REPORT.md`](REPORT.md); every citable number is in [`docs/FINAL_NUMBERS.md`](docs/FINAL_NUMBERS.md).

## December 2026: market-making replay

### Added
- Order-level book that tracks queue position, checked message by message against the original engine.
- Replay simulator for a passive market maker, with entry and cancel delays, inventory limits and three fill models.
- Order flow regressions that separate explaining a price move from predicting the next one.
- Execution study: TWAP, Almgren-Chriss, and posting then crossing.
- Replication on later trading days, with predictions fixed in advance.
- Offline dashboard in `dashboard/`.
- C++ and Python tests for all of the above; `scripts/run_tests.py` runs everything.
- Documents generated from `results/*.json`, with a test that fails when they are out of date.

### Corrected
- The claim that BVC classifies trades better than Lee-Ready. The two were scored on different trades. See [`AUDIT.md`](AUDIT.md).
- The README's sample output, now labelled as older than the current timing.

### Removed
- Internal planning notes, the old status page and the superseded July audit.

### Unchanged
- The benchmarked engine source, so its speed figures stand.
