<!-- Generated from docs/templates/REPORT.md by scripts/build_docs.py. Edit the template. -->
# Report: queue-aware market making on Nasdaq ITCH data

**Result.** A market maker that joins the best price with 100 shares loses 13,974 ± 3,594 dollars a day before fees across five stocks. It earns the spread, then
loses more to price moves. Real passive fills show the same pattern. No tested delay or fill model makes it profitable.

Averages are over 7 trading days, ± one standard error. The book is Nasdaq's only, and simulated orders are assumed not to change anyone's behaviour.

## Open the dashboard

Double-click `dashboard/index.html`. It needs no server and no internet connection.

## Headline numbers

| Number | Value | Source |
|---|---|---|
| Gross P&L a day, five tickers | −$13,974 ± $3,594 | `results/mm_replay.json` |
| Net P&L a day at Nasdaq's standard rebate (0.15¢) | −$15,447 ± $3,581 | `results/mm_replay.json`, `results/fees.json` |
| Net P&L a day at its best rebate (0.305¢) | −$13,932 ± $3,571 | same |
| Spread earned a day | $23,104 ± $2,424 | `results/mm_replay.json` |
| No delay minus 1 ms delay, a day | $11,609 ± $2,665 | `results/mm_replay.json` |
| Volume if filled on touch, against the queue model | 2.6 times | `results/mm_replay.json` |
| Trades hitting the order I had first in line | 99.08% of 760,557 | `results/integrity.json` |
| Book errors | 0 in 20,899,165 messages | `results/integrity.json` |
| Classification error: Lee-Ready / always 50% / BVC | 0.031 / 0.118 / 0.198 | `results/trade_classification.json` |

By ticker (¢ per share, except the last three columns):

| Ticker | Spread earned | Value after 10 s | Real fills after 10 s | Gross P&L | Break-even rebate | OFI R², same 10 s | OFI R², next 10 s | Posting saves vs TWAP (bps) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| AAPL | 0.62 ± 0.10 | −0.67 ± 0.09 | −0.61 ± 0.07 | −0.69 ± 0.11 | 0.91 ± 0.14 | 0.62 ± 0.04 | 0.0005 ± 0.0009 | 0.43 ± 0.09 |
| AMZN | 15.50 ± 0.85 | −6.50 ± 1.76 | −5.71 ± 2.25 | −8.43 ± 7.61 | 10.11 ± 7.65 | 0.42 ± 0.04 | 0.0017 ± 0.0022 | 1.26 ± 0.33 |
| ETSY | 0.98 ± 0.12 | −0.77 ± 0.08 | −0.79 ± 0.13 | −0.95 ± 0.18 | 1.00 ± 0.18 | 0.35 ± 0.04 | 0.0008 ± 0.0015 | 1.51 ± 0.31 |
| NFLX | 3.83 ± 0.39 | −1.92 ± 0.30 | −1.22 ± 0.33 | −2.14 ± 0.55 | 2.44 ± 0.53 | 0.42 ± 0.03 | 0.0006 ± 0.0004 | 1.34 ± 0.20 |
| WDAY | 3.94 ± 0.28 | −1.88 ± 0.35 | −1.37 ± 0.42 | −2.74 ± 0.95 | 2.90 ± 0.96 | 0.31 ± 0.03 | 0.0028 ± 0.0013 | 2.14 ± 0.58 |

Sources: `mm_replay.json`, `extras.json`, `ofi.json`, `execution.json`. AMZN's P&L is only 1.1 standard errors from zero.

All ten configurations, five tickers together, gross dollars a day:

| Configuration | Gross | Shares a day |
|---|---:|---:|
| `fifo_join_100us` | −$13,974 ± $3,594 | 977,451 |
| `fifo_join_0` | −$8,818 ± $3,225 | 819,540 |
| `fifo_join_10us` | −$9,763 ± $3,329 | 820,093 |
| `fifo_join_1ms` | −$20,426 ± $4,015 | 1,194,316 |
| `fifo_joinimb_100us` | −$9,124 ± $3,175 | 531,150 |
| `fifo_joinimb_0` | −$6,161 ± $2,715 | 419,028 |
| `fifo_joinimb_10us` | −$6,856 ± $2,825 | 417,738 |
| `fifo_joinimb_1ms` | −$15,229 ± $3,527 | 732,534 |
| `touch_join_100us` | −$28,156 ± $4,495 | 2,518,218 |
| `prorata_join_100us` | −$15,052 ± $3,767 | 1,052,538 |

## Predictions made before the results

| Prediction (PLAN.md 6) | Outcome |
|---|---|
| The base case loses or breaks even before fees | Right: it loses on average in 5 of 5 tickers |
| Fill on touch looks clearly better | Half right: better per share in 5 of 5 tickers, but it loses more dollars because it trades more |
| The imbalance filter improves the 10 s value per share | Mostly wrong at 100 µs: better in 2 of 5 tickers |
| The imbalance filter lowers fills | Right: 531,150 shares a day against 977,451 |

## Replication on new days

The day list, six predictions and the analysis code were committed before any of these days was analysed (PLAN.md 9). 14 new days, no parameter changed, 0 missing.

| Prediction | Held |
|---|---|
| Gross P&L negative on average in at least 4 of 5 tickers | Yes |
| No delay beats 1 ms (five tickers together) | Yes |
| Real passive fills below zero after 10 s in at least 4 of 5 tickers | Yes |
| Order flow R² at 10 s above 0.2 in the same window and under 0.01 in the next, every ticker | Yes |
| Posting beats TWAP in every ticker | Yes |
| At least 98% of trades hit the front of the queue | Yes |

Gross P&L per share traded, in basis points of price:

| Ticker | Original | New | New, by month | 2025-26, by month |
|---|---:|---:|---:|---:|
| AAPL | −0.29 ± 0.03 | −0.17 ± 0.02 | −0.17 ± 0.03 | −0.15 ± 0.05 |
| AMZN | −0.46 ± 0.41 | −0.26 ± 0.04 | −0.31 ± 0.08 | −0.26 ± 0.03 |
| ETSY | −1.71 ± 0.28 | −1.82 ± 0.24 | −1.87 ± 0.47 | −2.13 ± 0.80 |
| NFLX | −0.67 ± 0.18 | −0.40 ± 0.07 | −0.57 ± 0.14 | −0.30 ± 0.03 |
| WDAY | −1.47 ± 0.53 | −0.66 ± 0.22 | −0.60 ± 0.32 | −0.12 ± 0.46 |

- Five tickers together: −$13,411 ± $1,415 a day on the new days, −$13,974 ± $3,594 on the original ones.
- AMZN was unclear on seven days. On the new ones it loses 4.1 standard errors, counting by month.
- WDAY stays unclear: counted by month it loses −0.60 ± 0.32 bps, which cannot be told from zero. The 2025-26 column has only 3 months, too few to judge any ticker alone.
- Eight new days are from December 2025, so the columns by month are the safer ones. The 2021 forecasts are fitted on a single other day.

## What changed, by phase

- **0, data.** Five of the seven raw days were missing and were downloaded again. Integrity checked for 35 ticker-days. Old studies rerun: 8 of 9 output files identical, the other equal to rounding.
- **1, plan.** Parameters and predictions committed before any result.
- **2, order flow.** New regressions at 1, 10 and 60 s, explaining and predicting.
- **3, market maker.** Order-level book, simulator, tests, ten configurations. Follow-ups: real fills as a benchmark, order size, imbalance signal.
- **4, execution.** TWAP, Almgren-Chriss at three risk levels, and posting then crossing.
- **5, dashboard.** Ten pages, all read from one generated data file.
- **6, verification.** Tests: all passed (engine (C++) 17; simulator, hand-built (C++) 8; provenance (Python) 3; analysis (Python) 10; simulator, real data (C++) 105 ticker-days). Every page opened in headless Chrome at two widths without script errors or empty charts.

The benchmarked engine source was not touched, so its speed figures stand and were not measured again.

## Problems found

Details in `AUDIT.md`.

1. **The README's claim that BVC beats Lee-Ready was wrong.** The two were scored on different trades. Corrected.
2. One July trade file was cut short, which shifted a few classification figures slightly. Rebuilt; the old file is kept.
3. The `trade_imbalance` feature column is total volume, not an imbalance. Not used by any result; left as is.
4. About 0.9% of trades skip the front of the queue, mostly at whole-dollar prices. Three explanations were tested; part is the order in which the feed lists trades, and the rest is open.
5. The README's sample output showed an old running time. Labelled.

## Main decisions

All are in `DECISIONS.md`. The ones that matter most:

- Gross P&L is the headline, because the rebate depends on a firm's size. Net is given at every confirmed tier.
- Fills include the cases where the market runs past an outdated quote.
- The trading day is the unit of evidence, so n = 7.

## Safe for a resume

- "Built a C++17 Nasdaq ITCH 5.0 order book engine processing about 19.5M messages/s end to end, 17.17 ns mean per book operation."
- "Validated order-level queue reconstruction against 761K real trades: 99.1% hit the order predicted to be first."
- "Built a queue-aware market-making replay on 7 days and 5 stocks, then confirmed 6 of 6 pre-registered predictions on 14 new days; showed that adverse selection exceeds spread capture, and that fill-on-touch overstates volume 2.6 times."
- "Showed that order flow imbalance explains 31-62% of 10-second price moves but under 0.3% of the next one, out of sample."

## Do not claim

- That BVC beats Lee-Ready.
- A profitable strategy, a Sharpe ratio, or live trading results.
- A net P&L figure without its rebate tier.
- p99 or p999 latency, or 17 ns "per message" (it is per book operation).
- That order flow imbalance predicts returns.

## Follow-ups

1. Quote inside wide spreads (AMZN, WDAY). Not done, because the no-impact assumption is weakest there.
2. Ask Nasdaq why some resting orders lose their place at whole-dollar prices.
3. Run AddressSanitizer on Linux. On this machine it hangs even for an empty program, so the July hang was not this code. UndefinedBehaviorSanitizer reports nothing (AUDIT.md 9).
