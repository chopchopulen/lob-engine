# Plan (written before any market-making, execution or new OFI result existed)

What I had seen when fixing these values: message counts, spreads and touch sizes for two days
from the Phase 0 integrity check. No fills, markouts or P&L.

## 1. Candidate ideas, ranked

Value = how much an HFT interviewer learns about my judgment. Cost = work and run time.

| # | Idea | Value | Cost | Decision |
|---|---|---|---|---|
| 1 | Validate the queue model on real trades: does each execution hit the order my book says is first? | High | Low | **In** (Phase 0) |
| 2 | Compare fill models: true order-level queue vs "filled on touch" vs the L2 pro-rata guess. Measures how wrong a naive backtest is | High | Low | **In** (Phase 3) |
| 3 | Fill when a real order would have crossed my resting quote. Leaving it out hides the worst adverse selection | High | Medium | **In** (Phase 3) |
| 4 | Queue-imbalance filter: pull the quote on the side the book leans against | High | Low | **In** (Phase 3), as a pre-declared second policy |
| 5 | Exact P&L attribution (spread, inventory, exit cost, fees) tested as an identity | High | Low | **In** |
| 6 | Latency sweep 0 / 10 µs / 100 µs / 1 ms | High | Low | **In** |
| 7 | Value of queue position: markout by shares ahead at entry | High | Low | **In** |
| 8 | Section 31 fee on sells, which can exceed the rebate on a $1,800 stock | Medium | Low | **In** |
| 9 | Cross-check two independently written books after every message | Medium | Low | **In** (Phase 0) |
| 10 | Break-even rebate per ticker | Medium | Low | **In** |
| 11 | Does queue imbalance predict the next mid move? (microprice check) | Medium | Low | After Phase 6 |
| 12 | Order-size sensitivity | Medium | Low | After Phase 6 |
| 13 | Quote inside a wide spread | Medium | Medium | After Phase 6; no-impact assumption is weakest here |
| 14 | Queue-reactive or Hawkes simulator | Medium | High | Out: cannot be validated on 7 days |
| 15 | Diagnose the ASan hang | Medium | Unknown | After Phase 6 |

## 2. Shared conventions

- Panel: 7 days x 5 tickers, Nasdaq book only. "Best" means Nasdaq's best, not the NBBO.
- Unit of inference: the day. Report mean ± SE over 7 days per ticker, SE = sd/sqrt(7). With 6
  degrees of freedom a 95% interval is about ± 2.45 SE. Tickers share days, so they are never
  counted as extra samples.
- Mid = (best bid + best ask)/2, last valid value.
- Event timing: an action decided at time t with latency L takes effect before the first
  message whose timestamp is later than t+L. Real messages win ties. So even L=0 cannot react
  inside a burst that shares one timestamp.

## 3. Phase 2: OFI

- Cont-Kukanov-Stoikov order flow imbalance, summed over fixed clock bins of 1 s, 10 s, 60 s,
  09:30-16:00. Mid change in ticks ($0.01). OLS with intercept, fit separately per ticker-day.
- Explaining: change in bin k on OFI in bin k. Predicting: change in bin k+1 on OFI in bin k.
- Report slope and R² per ticker and horizon, mean ± SE over days. In-sample R² of a one-variable
  regression is never negative, so also report an out-of-sample R² for the predictive version:
  fit on the other six days, score on the held-out day against a zero-change forecast.

## 4. Phase 3: market maker

| Parameter | Value | Reason |
|---|---|---|
| Order size | 100 shares | One round lot; close to typical touch size in these names, so "no impact" is least bad |
| Inventory limit | ±500 shares | Five fills one way. A side is not quoted if a full fill would breach it |
| Quote price | Nasdaq best bid and best ask, joined at the back | The brief's rule; never improves the price |
| Requote rule | When the best price on a side differs from my price, cancel and re-enter at the new best. After a complete fill, re-enter. Partial fills keep their place | Simple and explainable |
| Latency | 0, 10 µs, **100 µs (base)**, 1 ms, on entry and cancel | 10 µs: a good software stack in the data centre. 100 µs: ordinary. 1 ms: slow |
| Post-only | An order that would lock or cross on arrival is rejected and re-decided | Keeps every quote passive |
| Hours | Quote 09:35-15:55, then flatten at 15:55 by crossing the displayed book | Avoids the auctions. Exit cost reported separately |
| Markouts | 1 s, 10 s, 60 s, against the mid | The brief |
| Policies | `join`; `join_imb`: same, but do not quote a side when the touch is lopsided against it (own-side share of touch size < 0.3) | 0.3 is a round number fixed now; it will not be tuned |
| Fill models | `fifo` (base), `touch`, `prorata` | See idea 2 |

**Fill rules (`fifo`).** Shares ahead = all displayed shares at my price when I arrive. A cancel
or execution of an order that arrived before me reduces it. I am filled by:
1. *queue*: an execution at my price of an order that arrived after me. Fill = min(my remaining, executed);
2. *through*: a displayed or hidden execution at a price worse for the aggressor than mine. Same cap;
3. *cross*: a new real order priced to trade against my quote. Fill = min(my remaining, its size).

Hidden executions exactly at my price do not fill me: their side is unknown, so this is the
conservative choice. *Through* and *cross* happen when the market has moved past me before my
cancel arrives, so they are the most adverse fills. The brief's cap ("fills at a price never exceed volume
executed at that price") applies to *queue* fills; the other two have their own caps and tests.

`touch`: any execution at my price fills me at once. `prorata`: what a user of level-by-level
data does: executions reduce shares ahead first, cancels reduce it in proportion to its share
of the level.

**P&L identity**, checked for every run: cash + inventory x mid = spread captured (mid minus
price at each fill) + inventory revaluation (inventory x mid changes) - exit cost - fees.

**Fees.** Net = gross + rebate x shares made - remove fee x shares taken at the exit - Section 31
on sales. Rebate grid {0, 0.0010, 0.0020, 0.0030, 0.00305}; remove fee 0.0030, the Reg NMS cap,
an upper bound. All grid cells reported.

**Grid.** 4 latencies x 2 policies with `fifo`, plus `touch` and `prorata` at base latency
with `join`: 10 configurations per ticker-day, all reported.

## 5. Phase 4: execution

- Parent size: 5% of the ticker's average Nasdaq volume in a 10-minute window (panel-average
  displayed volume / 39), rounded to 100 shares, minimum 100. Buy and sell versions of each.
- Window 10 minutes; a start every 10 minutes, 09:40 to 15:40 (37 starts per day).
- TWAP: 10 equal child orders, one a minute, crossing the displayed book.
- Almgren-Chriss: same 10 times, sizes from the sinh trajectory. Temporary impact slope from the
  average cost of walking the book, volatility from 1-minute mid changes, both estimated on the
  other six days. Risk aversion 1e-6, 1e-5, 1e-4 per dollar, all reported.
- Passive: post the whole parent at the best price (same fifo model, 100 µs), follow the best, cross the
  remainder at the deadline.
- Implementation shortfall against the arrival mid in bps, buys and sells averaged.

## 6. The plan as an interviewer would attack it, and what changed

1. *"Your orders have no impact, but you add 100 shares to a 100-share queue."* True, and worst
   in AMZN. Fills are capped by real volume, and the claim is limited to a small participant.
2. *"Backtests like this ignore the fills you do not want."* Added the *cross* and *through* rules.
3. *"How do you know the queue is right?"* Added the front-of-queue check on real executions.
4. *"You will pick the best latency."* Base case fixed now; all cells reported.
5. *"Thousands of fills, so your t-stat is huge."* No fill-level t-stats; n = 7 days.
6. *"A 100-share AMZN order is $180,000 and a 100-share ETSY order is $5,000."* P&L is given per
   share and in basis points as well as per day. No Sharpe.
7. *"Nasdaq is not the whole market."* Stated wherever a result depends on it.
8. *"What would prove you wrong?"* Prediction before results: gross of fees, joining the touch at
   100 µs loses or roughly breaks even, because the 10 s markout eats most of the half-spread;
   `touch` looks clearly better than `fifo`; the imbalance filter improves markout per share and
   lowers fill count.

## 7. Reporting buckets (also fixed now)

- Shares ahead at entry: 0-100, 101-200, 201-500, 501-1000, over 1000.
- Time of day: 09:35-10:00, then hourly from 10:00, last bucket 15:00-15:55.
- In-flight messages: each side can have several requests outstanding; each arrives L after it was
  sent, in order. If the order is completely filled first, later requests for it are rejected. A risk check at
  arrival rejects any order that could breach the inventory limit.

## 8. Follow-up studies (added after Phase 3 results, before these were run)

- **Real makers as a benchmark.** Every displayed trade has a real passive side. Give all of them
  (09:35-15:55) the same spread and markout measures as the simulated maker, share-weighted.
  Also split real orders that joined the best price by shares ahead at entry, same buckets.
- **Order size.** Base configuration with sizes 1, 10, 100, 500 and inventory limit 5 x size. At 1 share
  the no-impact assumption is nearly exact, so this tests how much the base result depends on it.
- **Imbalance signal.** Mean mid change over the next 1 s and 10 s by bid share of touch size, in five equal-width
  buckets, sampled each second. Asks whether the 0.3 filter threshold sits on a real signal.

## 9. Replication on new days (written before any of these days was downloaded in full)

**Which days.** Every full-session Nasdaq ITCH 5.0 day in the public archive listing on 2026-12-24 that is not already in the panel. The only one
left out is 2025-11-28, a half day (13:00 close). That gives 14 days: 2019-10-18; 2021-07-13, 2021-08-13; 2025-12-08 to 12 and 16 to 18; 2026-05-15, 2026-05-18, 2026-06-12.
Before downloading I looked only at the first messages of nine of them, to confirm the format. If the server fails on a day it is listed as missing, never replaced.

**No parameter changes.** Same tickers, same ten configurations, same fill rules, same hours. The original seven days stay the main result. New days are reported next to them:

- *Original*: the 7 panel days. *New*: the 14 new days. *All*: 21 days. *2025-26*: the 11 most recent, because market structure and share prices changed (splits).
- Splits make cents per share incomparable across years, so the comparison is in basis points of price.
- Eight of the new days fall in December 2025. They are close together and share a market regime, so 14 days carry less evidence than 14 spread-out days would.
  SEs are also given with the calendar month as the unit.
- Gross only. No fees for the new dates.
- Execution parents: 5% of the ticker's ten-minute volume, computed within the original and new groups separately.

**Predictions.** (a) Gross P&L is negative on average in at least four of five tickers. (b) No delay beats 1 ms.
(c) Real passive fills are worth less than zero after 10 s in at least four of five. (d) Same-window OFI R² above 0.2 and next-window R² under 0.01 at 10 s in every ticker.
(e) Posting beats TWAP in every ticker. (f) At least 98% of trades hit the front of my queue.

## 10. Trades that skip the front of the queue (written after a count, before any explanation was tested)

For each execution of an order that was not first in line, record the front order's size, age, type and what happens to it next. Candidate causes and what each predicts:

1. *Wrong priority for replaced orders*: skipped orders would mostly come from `U` messages.
2. *Self-match prevention*: the skipped order survives because it belongs to the incoming trader. Then the same order is skipped by every execution of one incoming order, but trades normally with others later.
   In "cancel oldest" mode it would instead be cancelled at the same timestamp.
3. *Message order inside one matching event*: the feed reports the same fills in a different order. Then the skipped order is executed at the same timestamp, moments later, and nothing was really skipped.

Whatever is left stays "unexplained".

### Amendment to section 9 (2026-12-24, before any new day had finished downloading)

AAPL, AMZN and NFLX split their shares between 2020 and 2025, so share counts and prices cannot be pooled across years. Anything *fitted* on other days (the out-of-sample OFI
forecast, impact, volatility, parent sizes) is therefore fitted only within the same era: 2019-20 (the panel plus 2019-10-18), 2021, and 2025-26. The panel's own
results are not recomputed. Averages over days then follow the groups listed above. The days arrive in date order, and the analysis code is written before the first one is analysed.
