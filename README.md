# lob-engine

A high-performance C++17 limit order book reconstruction engine for Nasdaq ITCH 5.0 binary
feeds, with microstructure feature extraction and out-of-sample alpha research.

It reconstructs a full **268,744,780-message** trading session (8.2 GB, 2019-12-30) in
**14.68 s** end to end — locate resolution, parse, book reconstruction and CSV write, single
merged timer. A free-list pool allocator cut per-operation latency **28–54%** across the book
benchmarks, and a spec-anchored early exit on the stock-directory scan cut wall time
**1.88×** (27.63 s → 14.68 s).

Two research results come out of it. One is negative: **there is no tradeable OFI signal at a
1-second horizon**, and the statistical significance that suggested otherwise is a statement
about sample size. The other is positive and, as far as the standard literature goes, novel:
using ITCH order-ID linkage to derive **ground-truth** aggressor labels, **BVC classifies
buy-volume more accurately than Lee-Ready once the tautological buckets are removed** —
MAE **0.198** vs **0.291**.

[`docs/FINAL_NUMBERS.md`](docs/FINAL_NUMBERS.md) is the single source of truth for every number
here. If a figure appears in this README and not there, treat this README as stale.

No third-party C++ libraries are required.

---

## Build and run

```bash
make                                              # -> ./lob_engine  (-O2 -std=c++17)
./lob_engine data/raw/12302019.NASDAQ_ITCH50 AAPL data/features_AAPL.csv
python3 scripts/analysis.py data/features_AAPL.csv
```

Requires a C++17 compiler (Apple Clang ≥ 12, GCC ≥ 9), GNU Make, and Python 3 with
`pandas`/`numpy`/`statsmodels` for the analysis script.

ITCH 5.0 files come from the [Nasdaq Historical Data](https://emi.nasdaq.com/ITCH/Nasdaq%20ITCH/)
portal — 5–12 GB per trading day, excluded from this repo via `.gitignore`. Place them in
`data/`.

Real output, AAPL against the 2019-12-30 main feed:

```
Done.
  Messages matched (this ticker): 1512179
  Trades:              60543
  Feature rows:        24729
  Active orders left:  0
  Elapsed (locate resolution + parse + reconstruct + write): 27.8694s
  File size:           8251.41 MB
```

"Messages matched" is AAPL's filtered count (~0.56% of the file's 268.74M total) — every message
type carries `stock_locate`, so filtering is per-message, not a separate pass. Note that
**"matched messages ÷ elapsed" is not a meaningful throughput metric**: it divides a filtered
numerator by a full-file-scan denominator. That is why MB/s is reported instead.

---

## Architecture

```
┌─────────────────────────────────────────────────────────┐
│  Layer 1 — Feed Parser   (include/feed/, src/feed/)     │
│  Reads raw ITCH 5.0 binary; emits typed message structs │
├─────────────────────────────────────────────────────────┤
│  Layer 2 — Order Book    (include/book/, src/book/)     │
│  Bid/ask price levels as flat sorted arrays             │
│  (replaced std::map; −11% pipeline latency at depth 20) │
├─────────────────────────────────────────────────────────┤
│  Layer 3 — Feature Engine (include/features/, src/)     │
│  OFI, bid-ask spread, trade imbalance on 1s intervals   │
├─────────────────────────────────────────────────────────┤
│  Layer 4 — Analysis      (scripts/analysis.py,          │
│                           analytics/vpin_pipeline.py)   │
│  OLS of OFI against forward returns; VPIN and aggressor │
│  classification against ITCH ground truth               │
└─────────────────────────────────────────────────────────┘
```

The flat sorted-array book eliminates pointer-chasing and improves cache locality at the common
case of 5–20 active price levels per side.

---

## Performance

Apple Silicon (arm64), single core, release build. Full methodology and cv tables:
[`bench/BASELINE.md`](bench/BASELINE.md).

| Metric | Value | What it covers |
|---|---|---|
| Mean per-**operation** latency | 17.17 ns | One `OrderBook` pipeline op, grouped-batch timed |
| Median (p50) per-**operation** latency | 16.93 ns | p50 cv ≤ 2.81% across all 8 benchmarks |
| Whole-file parse throughput, unfiltered | 18.4–18.8M msg/s (263.24M messages) | Parse only — no book/feature reconstruction |
| Real end-to-end | ~19.5M msg/s; **14.68 s** average full run | Locate + parse + reconstruct + write, averaged over 5 study tickers |

**These are different quantities and must not be conflated.** The end-to-end run is 268,744,780
message frames in 14.68 s, i.e. **~54.6 ns per message** — the residual over the 16.93 ns book
op is parse, dispatch and bookkeeping, which this project has **not** decomposed. Do not present
16.93 ns as a per-message number.

### Pool allocator — the 28–54% figure, per benchmark

Apples-to-apples pre/post-fix rebuild against the same corrected harness
([`bench/BASELINE.md`](bench/BASELINE.md) Phase 4):

| benchmark | mean reduction |
|---|---:|
| DeleteOrder (20 levels) | **−54.0%** |
| AddOrder (20 levels) | −41.8% |
| DeleteOrder | −39.7% |
| FullPipeline (20 levels) | −38.7% |
| ReplaceOrder | −34.5% |
| AddOrder | −28.6% |
| FullPipeline | −27.5% |
| ExecuteOrder | +0.6% (noise) |

ExecuteOrder's ~0% is a **predicted null**, not a partial fix — that benchmark never touches
`orders_` insert/erase.

### Early exit — 1.88×, not 2×

Anchoring the stock-directory scan to the ITCH spec's ordering guarantee lets it stop early
rather than scan the whole file: 27.63 s → 14.68 s, a **1.88×** speedup. That is *less* than the
2× a naive byte-count argument predicts; the shortfall is attributed to page-cache warmth on the
early-exit region, measured rather than assumed. The hot path is confirmed unaffected
(`BM_FullPipeline` p50 unchanged outside run-to-run noise).

### Benchmark methodology

Per-op timing on this hardware is quantized to a measured ~41.667 ns timer tick
(`mach_timebase_info` numer=125 denom=3 — there is no userspace cycle counter on Apple Silicon).
The harness therefore times 128-op groups with 500 warmup groups discarded per run. Reported
percentiles are percentiles of *per-op-equivalent group means*, not single-operation
percentiles.

**Only mean and p50 are citable.** p99/p999 are retired as unmeasurable on this host — p99 cv is
27–97% on 6 of 8 benchmarks, p999 18–108% on all 8. On an unpinned, multi-tenant machine the
measured tail reflects OS scheduling, not engine behaviour. Stable tail measurement would
require core pinning on an otherwise-quiet host, ideally Linux with isolated CPUs.

---

## Research

### Aggressor classification against ITCH ground truth

Trade-classification methods are normally validated against each other, because trade-level
ground truth is not usually available. It *is* available here: ITCH order-ID linkage identifies
which side initiated each execution, so both Lee-Ready and BVC can be scored against truth
rather than against one another.

Doing that surfaced a circularity that invalidates the naive comparison. **100.00% of `'E'`
executions price exactly at the prevailing bid/ask, on all 5 tickers** — so scoring the quote
rule against ground truth on `'E'` trades is tautological by construction. `'E'` is 76.4% of
bucket volume. Any whole-bucket Lee-Ready score is inflated by volume that was never a real test.

Removing it inverts the result. Per-bucket buy-fraction MAE, pooled over 1,712 buckets:

| method | MAE | note |
|---|---:|---|
| **BVC** | **0.198** | mean signed error −0.0002 (essentially zero-mean, std 0.240) |
| Lee-Ready, `'C'`-only (non-circular) | **0.291** | n = 870 buckets |
| ~~Lee-Ready, whole-bucket~~ | ~~0.031~~ | **circular — retired**, inflated by the `'E'` tautology |

**BVC wins on the non-tautological comparison**, despite having zero trade-level information —
the opposite of this project's own earlier "BVC ~6× worse" framing, which is retired. The error
propagates to ~0.40 on VPIN's own 0–1 scale (`d(VPIN)/db = ±2`).

Detail: [`analytics/VPIN_RESULTS.md`](analytics/VPIN_RESULTS.md) §2–3.

### OFI → forward returns: a negative result

Data: 5 tickers (AAPL, AMZN, ETSY, NFLX, WDAY) × 7 dates, regular session only,
quote-validity-filtered, on a reconstruction verified free of the `uint32_t` underflow bug.
Full detail: [`results/OFI_STUDY.md`](results/OFI_STUDY.md).

**Contemporaneous OFI → return** (a validation that reconstruction is correct, *not* a
predictive result):

| Ticker | AAPL | AMZN | NFLX | WDAY | ETSY |
|---|---|---|---|---|---|
| R² (7-date pooled) | 0.5579 | 0.3361 | 0.3003 | 0.2436 | 0.1899 |

The liquidity gradient runs as theory predicts. Do not read these as forecasting numbers.

**Predictive OFI → 1-second forward return.** Train on the 4 earliest dates, test on the 3
latest (~2 months apart), HAC(5) standard errors — a deliberately cross-regime split, since the
panel has no daily contiguity:

| Ticker | AMZN | NFLX | ETSY | AAPL | WDAY |
|---|---|---|---|---|---|
| pooled R²_out | +0.0062 | +0.0037 | +0.0017 | +0.0014 | −0.0018 |

Across all 15 ticker × test-date cells, R²_out ranges from −0.0077 to +0.0069.

**Every coefficient is HAC(5)-significant (p < 0.05, most p < 0.0001) — and that is a statement
about sample size (N = 35k–88k), not economic content.** There is no tradeable OFI signal here
at a 1-second horizon.

### Depth-of-book informativeness (planned)

The feature CSV exports OFI at L1, L5 and L10. `analysis.py --depth-dir` is implemented and
ready; running it requires three engine passes at different `--depth` settings. The direction is
genuinely ambiguous — deeper levels can add signal or add noise.

---

## Corrections and retired results

The `uint32_t` underflow is the reason this section exists. It silently corrupted book
reconstruction while the downstream signal still landed inside published literature ranges
(contemporaneous R² ≈ 0.35–0.45) — so the result *looked* like confirmation and was
coincidence. Everything computed on that reconstruction is retired.

| retired | why |
|---|---|
| The entire original OFI research section (Iterations 1–3, RQ 4 cross-asset lead-lag, Addition 2 multi-frequency decay) | Three independent disqualifying defects: corrupted reconstruction from the `uint32_t` underflow; a within-day 70/30 split crossing the intraday U-shape regime boundary; and 58% undisclosed extended-hours data |
| RQ 2, spread vs volatility regimes | Same data provenance. Never re-run on the clean panel, so no result is claimed |
| "226M messages / 7.8M msg/s / 29.0 s" | Corresponds to no measurement this codebase can produce — `OrderBook` reconstructs one instrument at a time and no code path books every instrument simultaneously |
| "~18.8k msg/s" end-to-end draft | Mismatched denominator: filtered-match numerator over a full-file-scan time |
| All pre-harness-fix latency figures | Tick-quantized by the ~41.667 ns Apple Silicon timer |
| p99 / p999 tail latencies | Unmeasurable on this host (see methodology) |
| "BVC ~6× worse than Lee-Ready" (0.198 vs 0.031) | Circular — see the aggressor section above |

**Iteration 2 (normalized OFI) and RQ 4 (cross-asset SPY → AAPL) have no corrected equivalent.**
They were not re-run on the clean panel, so no result is claimed for either. The
normalization-hurts conclusion and the no-lead-lag conclusion are both currently unsupported —
they may well be true, but nothing in this repository demonstrates them.

`results/signal_decay.png` was generated from stale data and removed from version control: it is
a build artifact of a retired dataset, not a result.

Full defect list: [`audit/FINDINGS.md`](audit/FINDINGS.md). One known open issue: ASan/UBSan
builds hang indefinitely — logged, reproduces on code predating the pool-allocator fix, and
**not** diagnosed. The hypothesis (macOS ASan shadow-memory init pathology) is a guess. Plain
`-O2` release builds have never shown it.

---

## References

- Cont, R., Kukanov, A., & Stoikov, S. (2014). [The Price Impact of Order Book Events](https://doi.org/10.1093/jjfinec/nbt002). *Journal of Financial Econometrics*, 12(1), 47–88.
- Easley, D., López de Prado, M., & O'Hara, M. (2012). Flow Toxicity and Liquidity in a High-Frequency World. *Review of Financial Studies*, 25(5), 1457–1493.
- Lee, C. M. C., & Ready, M. J. (1991). Inferring Trade Direction from Intraday Data. *Journal of Finance*, 46(2), 733–746.
- Nasdaq (2019). [Nasdaq TotalView-ITCH 5.0 Specification](https://www.nasdaqtrader.com/content/technicalsupport/specifications/dataproducts/NQTVITCHspecification.pdf).
