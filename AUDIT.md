<!-- Generated from docs/templates/AUDIT.md by scripts/build_docs.py. Edit the template. -->
# Audit log

Problems found in this run, what is right, and what was done.

## 1. The README's headline research claim was wrong

**Claim:** "BVC classifies buy-volume more accurately than Lee-Ready", 0.1981 against 0.2911.

**Problem:** the two errors measure different things. BVC was scored on all volume with a known side, in
1,712 buckets. Lee-Ready was scored only on `C` trades, which are 0.6% of volume, in about half as many buckets.
Predicting the buy share of a handful of trades is harder, whatever the method.

**On equal terms** (`results/trade_classification.json`, mean absolute error, pooled):

| Target | Lee-Ready | Always answer 50% | BVC |
|---|---:|---:|---:|
| All trades with a known side | 0.031 | 0.118 | 0.198 |
| `C` trades only | 0.291 | 0.363 | 0.414 |

Lee-Ready wins on both, and BVC does worse than a constant 50%. The old "circularity" argument is half right:
with exact, synchronized quotes the quote rule cannot miss on displayed trades. But that is a fact about good data,
not a flaw that lets BVC win. **Fixed:** README corrected; the old claim is retired. FINAL_NUMBERS.md's older
sections are left as they were, and its new section records this.

## 2. One trade file was cut short in July

`analytics/trades/trades_AMZN_03272019.csv` ends mid-line at about 15:47: 31,613 rows where the rebuilt file has 34,025.
Nothing checked for completeness. Effect: BVC error 0.1981 becomes 0.1983; AMZN `C` trades 353 becomes 364.
**Right:** the rebuilt files in `data/trades/`, used by `scripts/analyze_classification.py`. The old file is kept as evidence.

## 3. `trade_imbalance` in the feature files is not an imbalance

`src/main.cpp` passes `'B'` as the aggressor for every trade, so the column is total traded volume over ten seconds.
The true side is available from the resting order. No published number uses the column. **Not changed:** a fix would alter the
golden test fixtures and break byte-for-byte reproduction of the archived files. Do not use the column.

## 4. About 0.9% of trades skip the front of the reconstructed queue

Tested on all 6,990 cases with `tools/queue_skips.cpp` (`results/queue_skips.json`):

| Explanation | Prediction | Finding |
|---|---|---|
| I gave replaced orders the wrong priority | Skipped orders come from replaces | 0 did. Ruled out |
| Self-match prevention cancels the resting order | It is cancelled at the same timestamp | 2 were. Ruled out as a main cause |
| Self-match prevention leaves it resting, then another incoming order reaches it | The order traded just before it is often only partly used | Fully used in 1,194 of 1,194. Does not fit |
| The feed lists one event's trades in a different order | The skipped order trades at the same timestamp | True for 58%. Explains part |

84% of skips are at whole-dollar prices, which hold 7.5% of trades: the rate is 10.3% there and 0.16% elsewhere. 33% are in the first five
minutes, before the simulated maker starts. The pattern suggests that some orders have a later priority than their arrival in the feed, for a reason the feed does not show. On the 14 new days, a check not planned in advance finds the same: 13.5% at whole-dollar prices against
0.28% elsewhere, and 85% of skipped orders trade at the same timestamp. **That
last step is a guess, and the cause stays open.** The simulator is unchanged; while it trades, 0.68% of trades are affected.

## 5. The README's sample output was out of date

It shows 27.87 s for a run the same page says takes 14.68 s. The sample predates the early exit. **Fixed:** labelled.

## 6. The raw data was not on this machine

The brief expected seven days; five had been deleted after July's extraction. They were downloaded again (DECISIONS.md 1).

## 7. The older OFI study samples irregular seconds

`FeatureEngine` writes a row at the first message at least one second after the last row, so its "seconds" drift. The new study
uses fixed clock bins. Its R² values therefore differ slightly from FINAL_NUMBERS.md (AAPL at 1 s: 0.551, mean of daily
regressions, against 0.5579 pooled). Both are right for what they measure.

## 8. Still open from before

The order-number collision gap in `OrderBook` was not worked on. The case never occurs in this data (0 duplicates).

## 9. The AddressSanitizer hang is not caused by this code

An empty `int main(){return 0;}` built with `-fsanitize=address` hangs in the same way on this machine (Apple clang 17.0.0, macOS 26.6.2). So the
July hang came from the toolchain. UndefinedBehaviorSanitizer works when used alone: the engine tests, the simulator tests
(with three real ticker-days) and one full engine run on AMZN finish without a report. As a partial replacement for AddressSanitizer, the engine and hand-built simulator
tests also pass under macOS's guard allocator (`libgmalloc`), which does stop a deliberately broken control program. That covers heap overruns
and use after free, not stack errors. A Linux machine is needed for a real AddressSanitizer run.

The apparent 16-versus-17 test count is also explained: `lob_test` has 16 tests, and one prints a line for each of two tickers.
