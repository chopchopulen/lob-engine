# Report: queue-aware market making on Nasdaq ITCH data

**Result.** A market maker that joins the best price with 100 shares loses {{num(-pf(BASE)['gross']['mean'],0)}} ± {{num(pf(BASE)['gross']['se'],0)}} dollars a day before fees across five stocks. It earns the spread, then
loses more to price moves. Real passive fills show the same pattern. No tested delay or fill model makes it profitable.

Averages are over {{len(days)}} trading days, ± one standard error. The book is Nasdaq's only, and simulated orders are assumed not to change anyone's behaviour.

## Open the dashboard

Double-click `dashboard/index.html`. It needs no server and no internet connection.

## Headline numbers

| Number | Value | Source |
|---|---|---|
| Gross P&L a day, five tickers | {{usd(pf(BASE)['gross'])}} | `results/mm_replay.json` |
| Net P&L a day at Nasdaq's standard rebate ({{num(100*F['standard_add_tape_c'],2)}}¢) | {{usd(pf(BASE)['net']['0.0015'])}} | `results/mm_replay.json`, `results/fees.json` |
| Net P&L a day at its best rebate ({{num(100*F['top_add'],3)}}¢) | {{usd(pf(BASE)['net']['0.00305'])}} | same |
| Spread earned a day | {{usd(pf(BASE)['spread'])}} | `results/mm_replay.json` |
| No delay minus 1 ms delay, a day | {{usd(PP['zero_minus_1ms'])}} | `results/mm_replay.json` |
| Volume if filled on touch, against the queue model | {{num(pf('touch_join_100us')['shares']['mean']/pf(BASE)['shares']['mean'],1)}} times | `results/mm_replay.json` |
| Trades hitting the order I had first in line | {{pct(Z['front_of_queue_share'],2)}} of {{num(Z['exec_session'],0)}} | `results/integrity.json` |
| Book errors | {{Z['engine_mismatch_msgs']}} in {{num(Z['book_messages'],0)}} messages | `results/integrity.json` |
| Classification error: Lee-Ready / always 50% / BVC | {{num(mae('all_labelable','lee_ready')['pooled_mae'],3)}} / {{num(mae('all_labelable','always_half')['pooled_mae'],3)}} / {{num(mae('all_labelable','bvc')['pooled_mae'],3)}} | `results/trade_classification.json` |

By ticker (¢ per share, except the last three columns):

| Ticker | Spread earned | Value after 10 s | Real fills after 10 s | Gross P&L | Break-even rebate | OFI R², same 10 s | OFI R², next 10 s | Posting saves vs TWAP (bps) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
{{rows(TK, lambda t: (t, pm(b(t)['capture'],2,100), pm(b(t)['mk_10s'],2,100), pm(real(t),2,100), pm(b(t)['gross_per_share'],2,100), pm(b(t)['breakeven_rebate'],2,100), pm(ofi(t,10)['r2']), pm(ofi(t,10)['pred_r2_oos'],4), num(-ex(t,'passive')['minus_twap']['mean'],2)+' ± '+num(ex(t,'passive')['minus_twap']['se'],2)))}}

Sources: `mm_replay.json`, `extras.json`, `ofi.json`, `execution.json`. AMZN's P&L is only {{num(z(b('AMZN')['gross_per_share']),1)}} standard errors from zero.

All ten configurations, five tickers together, gross dollars a day:

| Configuration | Gross | Shares a day |
|---|---:|---:|
{{rows(M['portfolio'], lambda n: ('`'+n+'`', usd(pf(n)['gross']), num(pf(n)['shares']['mean'],0)))}}

## Predictions made before the results

| Prediction (PLAN.md 6) | Outcome |
|---|---|
| The base case loses or breaks even before fees | Right: it loses on average in {{sum(b(t)['gross']['mean']<0 for t in TK)}} of {{len(TK)}} tickers |
| Fill on touch looks clearly better | Half right: better per share in {{sum(cfg(t,'touch_join_100us')['gross_per_share']['mean']>b(t)['gross_per_share']['mean'] for t in TK)}} of {{len(TK)}} tickers, but it loses more dollars because it trades more |
| The imbalance filter improves the 10 s value per share | Mostly wrong at 100 µs: better in {{sum(cfg(t,'fifo_joinimb_100us')['mk_10s']['mean']>b(t)['mk_10s']['mean'] for t in TK)}} of {{len(TK)}} tickers |
| The imbalance filter lowers fills | {{'Right' if pf('fifo_joinimb_100us')['shares']['mean'] < pf(BASE)['shares']['mean'] else 'Wrong'}}: {{num(pf('fifo_joinimb_100us')['shares']['mean'],0)}} shares a day against {{num(pf(BASE)['shares']['mean'],0)}} |

## Replication on new days

The day list, six predictions and the analysis code were committed before any of these days was analysed (PLAN.md 9). {{len(RP['days']['new'])}} new days, no parameter changed, {{len(RP['missing'])}} missing.

| Prediction | Held |
|---|---|
{{rows(RP['predictions'].values(), lambda p: (p['text'], 'Yes' if p['held'] else 'No'))}}

Gross P&L per share traded, in basis points of price:

| Ticker | Original | New | New, by month | 2025-26, by month |
|---|---:|---:|---:|---:|
{{rows(TK, lambda t: (t, pm(RS['original'][t]['gross_bps_base']), pm(RS['new'][t]['gross_bps_base']), pm(RS['new'][t]['gross_bps_base']['by_month']), pm(RS['2025-26'][t]['gross_bps_base']['by_month'])))}}

- Five tickers together: {{usd(RP['portfolio']['new']['base'])}} a day on the new days, {{usd(RP['portfolio']['original']['base'])}} on the original ones.
- AMZN was unclear on seven days. On the new ones it loses {{num(z(RS['new']['AMZN']['gross_bps_base']['by_month']),1)}} standard errors, counting by month.
- WDAY stays unclear: counted by month it loses {{pm(RS['new']['WDAY']['gross_bps_base']['by_month'])}} bps, which cannot be told from zero. The 2025-26 column has only {{RS['2025-26']['AAPL']['gross_bps_base']['by_month']['n_months']}} months, too few to judge any ticker alone.
- Eight new days are from December 2025, so the columns by month are the safer ones. The 2021 forecasts are fitted on a single other day.

## What changed, by phase

- **0, data.** Five of the seven raw days were missing and were downloaded again. Integrity checked for {{Z['ticker_days']}} ticker-days. Old studies rerun: {{sum(v=='identical' for v in P['files'].values())}} of {{len(P['files'])}} output files identical, the other equal to rounding.
- **1, plan.** Parameters and predictions committed before any result.
- **2, order flow.** New regressions at 1, 10 and 60 s, explaining and predicting.
- **3, market maker.** Order-level book, simulator, tests, ten configurations. Follow-ups: real fills as a benchmark, order size, imbalance signal.
- **4, execution.** TWAP, Almgren-Chriss at three risk levels, and posting then crossing.
- **5, dashboard.** Ten pages, all read from one generated data file.
- **6, verification.** Tests: {{'all passed' if R['tests']['all_passed'] else 'FAILURES, see results/tests.json'}} ({{'; '.join(k+' '+str(v['passed'])+(' '+v['unit'] if 'unit' in v else '') for k,v in TS.items())}}). Every page opened in headless Chrome at two widths without script errors or empty charts.

The benchmarked engine source was not touched, so its speed figures stand and were not measured again.

## Problems found

Details in `AUDIT.md`.

1. **The README's claim that BVC beats Lee-Ready was wrong.** The two were scored on different trades. Corrected.
2. One July trade file was cut short, which shifted a few classification figures slightly. Rebuilt; the old file is kept.
3. The `trade_imbalance` feature column is total volume, not an imbalance. Not used by any result; left as is.
4. About {{pct(1-Z['front_of_queue_share'],1)}} of trades skip the front of the queue, mostly at whole-dollar prices. Three explanations were tested; part is the order in which the feed lists trades, and the rest is open.
5. The README's sample output showed an old running time. Labelled.

## Main decisions

All are in `DECISIONS.md`. The ones that matter most:

- Gross P&L is the headline, because the rebate depends on a firm's size. Net is given at every confirmed tier.
- Fills include the cases where the market runs past an outdated quote.
- The trading day is the unit of evidence, so n = {{len(days)}}.

## Safe for a resume

- "Built a C++17 Nasdaq ITCH 5.0 order book engine processing about {{K['end_to_end_msgs_per_s_millions']}}M messages/s end to end, {{K['latency_mean_ns']}} ns mean per book operation."
- "Validated order-level queue reconstruction against {{num(Z['exec_session']/1000,0)}}K real trades: {{pct(Z['front_of_queue_share'],1)}} hit the order predicted to be first."
- "Built a queue-aware market-making replay on 7 days and 5 stocks, then confirmed {{sum(p['held'] for p in RP['predictions'].values())}} of {{len(RP['predictions'])}} pre-registered predictions on {{len(RP['days']['new'])}} new days; showed that adverse selection exceeds spread capture, and that fill-on-touch overstates volume {{num(pf('touch_join_100us')['shares']['mean']/pf(BASE)['shares']['mean'],1)}} times."
- "Showed that order flow imbalance explains {{num(100*min(ofi(t,10)['r2']['mean'] for t in TK),0)}}-{{num(100*max(ofi(t,10)['r2']['mean'] for t in TK),0)}}% of 10-second price moves but under 0.3% of the next one, out of sample."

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
