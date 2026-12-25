## (d) Market-making replay run (branch `mm-replay`)

Mean ± SE over {{len(days)}} trading days ({{days[0]}} to {{days[-1]}}, one to four months apart), Nasdaq book only. Base configuration: join the best
price with 100 shares, limit ±500, 100 µs delay, 09:35-15:55. "Value after 10 s" is the fill marked to the mid ten seconds later. ¢ are per share.

### Claimable

| Number | Source | Caveat |
|---|---|---|
| Book integrity: 0 errors and 0 disagreements between two independent books over {{num(Z['book_messages'],0)}} book messages, {{Z['ticker_days']}} ticker-days | `results/integrity.json` | Compares the top ten prices a side and the order count after each message |
| Queue model: {{pct(Z['front_of_queue_share'],1)}} of {{num(Z['exec_session'],0)}} displayed trades hit the order reconstructed as first in line | `results/integrity.json` | See AUDIT.md 4 for the rest |
| Gross P&L, five tickers: {{usd(pf(BASE)['gross'])}} a day | `results/mm_replay.json` | Simulated; before fees; no market impact assumed |
| Gross P&L per share: {{'; '.join(t+' '+c(b(t)['gross_per_share']) for t in TK)}} | `results/mm_replay.json` | AMZN is not distinguishable from zero |
| Spread earned at the fill: {{'; '.join(t+' '+c(b(t)['capture']) for t in TK)}} | `results/mm_replay.json` | Against the mid just before the fill |
| Value after 10 s, simulated: {{'; '.join(t+' '+c(b(t)['mk_10s']) for t in TK)}} | `results/mm_replay.json` | |
| Value after 10 s, all real passive fills: {{'; '.join(t+' '+c(real(t)) for t in TK)}} | `results/extras.json` | Displayed fills only |
| Net P&L, five tickers, a day: {{usd(pf(BASE)['net']['0.0015'])}} at Nasdaq's standard rebate, {{usd(pf(BASE)['net']['0.00305'])}} at the best tier | `results/mm_replay.json`, `results/fees.json` | After exchange and SEC fees only |
| Nasdaq fees on the panel dates, ¢ per share: standard rebate {{num(100*F['standard_add_tape_c'],2)}}, best rebate {{num(100*F['top_add'],3)}}, remove {{num(100*F['remove'],2)}} | `results/fees.json` | Nasdaq-listed stocks; {{len(FS)}} archived price lists |
| Latency: no delay beats 1 ms by {{usd(PP['zero_minus_1ms'])}} a day gross, paired by day | `results/mm_replay.json` | Five tickers together |
| Fill on touch trades {{num(pf('touch_join_100us')['shares']['mean']/pf(BASE)['shares']['mean'],1)}} times the volume of the queue-aware model | `results/mm_replay.json` | |
| Same-window OFI R² at 10 s: {{'; '.join(t+' '+pm(ofi(t,10)['r2']) for t in TK)}} | `results/ofi.json` | Explains, does not predict |
| Next-window OFI R², out of sample: {{num(100*min(ofi(t,h)['pred_r2_oos']['mean'] for t in TK for h in (1,10,60)),2)}}% to {{num(100*max(ofi(t,h)['pred_r2_oos']['mean'] for t in TK for h in (1,10,60)),2)}}% over 15 ticker-horizon pairs | `results/ofi.json` | Leave one day out |
| Posting then crossing costs less than TWAP by {{'; '.join(t+' '+num(-ex(t,'passive')['minus_twap']['mean'],2)+' ± '+num(ex(t,'passive')['minus_twap']['se'],2) for t in TK)}} bps | `results/execution.json` | Before fees; simulated |
| Trade classification error, same {{num(T['targets']['all_labelable']['buckets'],0)}} buckets: Lee-Ready {{num(mae('all_labelable','lee_ready')['pooled_mae'],3)}}, constant 50% {{num(mae('all_labelable','always_half')['pooled_mae'],3)}}, BVC {{num(mae('all_labelable','bvc')['pooled_mae'],3)}} | `results/trade_classification.json` | Replaces the comparison in section (a) |

### Replication on {{len(RP['days']['new'])}} new days (fixed in advance, PLAN.md 9)

| Number | Source | Caveat |
|---|---|---|
| {{sum(p['held'] for p in RP['predictions'].values())}} of {{len(RP['predictions'])}} predictions held | `results/replication.json` | Days: {{', '.join(RP['days']['new'])}} |
| Gross P&L, five tickers: {{usd(RP['portfolio']['new']['base'])}} a day | `results/replication.json` | Before fees; eight days are from one month |
| Gross P&L in bps of price, one value per month: {{'; '.join(t+' '+pm(RS['new'][t]['gross_bps_base']['by_month']) for t in TK)}} | `results/replication.json` | {{RS['new']['AAPL']['gross_bps_base']['by_month']['n_months']}} months |
| Book: {{RI['engine_mismatch_msgs']}} disagreements in {{num(RI['book_messages'],0)}} messages; {{pct(RI['exec_front_of_queue']/RI['exec_session'],1)}} of {{num(RI['exec_session'],0)}} trades hit the front of the queue | `results/replication.json` | |

### Not claimable

- "BVC beats Lee-Ready". Wrong comparison; retired (AUDIT.md 1).
- Net P&L without naming the rebate tier. It also leaves out clearing and connection costs.
- That the imbalance filter improves quality. It cuts the loss in dollars mostly by trading less.
- A Sharpe ratio, a return on capital, or a t-statistic over fills.
- That this strategy would lose or make these amounts live.
- That WDAY's loss is confirmed on the new days: counted by month it is not distinguishable from zero.

### Open

- What makes some orders lose their place, mostly at whole-dollar prices (AUDIT.md 4).
- How results change with quotes on other exchanges visible.
