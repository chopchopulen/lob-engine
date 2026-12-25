Trade-classification methods are normally checked against each other, because the true side of a trade is not
usually known. Here it is: ITCH names the resting order that was hit. Mean absolute error of the buy share per volume bucket:

| Method | All trades with a known side ({{num(T['targets']['all_labelable']['buckets'],0)}} buckets) | `C` trades only ({{T['targets']['c_trades_only']['buckets']}} buckets) |
|---|---:|---:|
| Lee-Ready | **{{num(mae('all_labelable','lee_ready')['pooled_mae'],3)}}** | **{{num(mae('c_trades_only','lee_ready')['pooled_mae'],3)}}** |
| Always answer 50% | {{num(mae('all_labelable','always_half')['pooled_mae'],3)}} | {{num(mae('c_trades_only','always_half')['pooled_mae'],3)}} |
| BVC | {{num(mae('all_labelable','bvc')['pooled_mae'],3)}} | {{num(mae('c_trades_only','bvc')['pooled_mae'],3)}} |

Displayed (`E`) trades always print at the best bid or ask, so with exact quotes the quote rule cannot miss on them. `C` trades,
which execute away from the displayed price, are the harder test. Lee-Ready wins on both. BVC does carry information: its estimates correlate
with the truth ({{num(min(T['targets']['all_labelable']['bvc_corr_with_truth'].values()),2)}} to {{num(max(T['targets']['all_labelable']['bvc_corr_with_truth'].values()),2)}} by ticker), but they are far too extreme.

**Correction.** This section used to say BVC wins, {{P['july_inputs']['bvc_mae']}} against {{P['july_inputs']['lr_c_only']}}. Those two figures were scored on different trades; see [`AUDIT.md`](AUDIT.md).
