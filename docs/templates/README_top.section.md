Three research results come out of it, all on real Nasdaq data (five stocks, seven days; ± is one standard error across days):

- **Passive quoting at the best price loses money before fees.** A queue-aware simulated market maker makes {{c(b('AAPL')['gross_per_share'])}} a share in AAPL.
  Real passive fills look the same ten seconds later ({{c(real('AAPL'))}} against {{c(b('AAPL')['mk_10s'])}} simulated).
- **Order flow imbalance explains price moves but does not predict them.** Out of sample it accounts for under 0.3% of the next move at 1, 10 and 60 seconds.
- **BVC is a poor trade classifier.** Scored against true sides from the feed, its error ({{num(mae('all_labelable','bvc')['pooled_mae'],3)}}) is worse than always answering 50% ({{num(mae('all_labelable','always_half')['pooled_mae'],3)}});
  Lee-Ready's is {{num(mae('all_labelable','lee_ready')['pooled_mae'],3)}}. An earlier version of this page claimed the opposite; see [`AUDIT.md`](AUDIT.md).

The same code then ran on {{len(RP['days']['new'])}} new days up to {{RP['days']['new'][-1]}}, with six predictions fixed in advance: {{sum(p['held'] for p in RP['predictions'].values())}} held.

**Dashboard:** open [`dashboard/index.html`](dashboard/index.html) in a browser. **Full write-up:** [`REPORT.md`](REPORT.md). **Methods:** [`docs/METHODS.md`](docs/METHODS.md). **Changes:** [`CHANGELOG.md`](CHANGELOG.md).
