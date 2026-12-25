# 25 interview questions

**1. What did you build, in one minute?**
A C++ engine that rebuilds Nasdaq's order book from the raw ITCH feed, and a simulator that puts hypothetical orders into it and tracks their place in the queue. I used it to ask what a passive market maker earns. On five stocks over seven days it loses before fees in every stock, {{c(b('AAPL')['gross_per_share'])}} a share in AAPL, because prices move against its fills by more than the spread it earns.

**2. Your strategy loses money. Why show it?**
Because the reason is the lesson. It earns {{usd(pf(BASE)['spread'])}} a day in spread and gives back more. I fixed the parameters before seeing results and reported all ten configurations. A profitable naive backtest would tell you less about markets and something worse about me.

**3. How do you know your place in the queue?**
Each order has an ID in the feed, so I keep arrival order at each price. When I join, everything displayed is ahead of me; trades and cancels of those orders move me up. I tested it on real trades: {{pct(Z['front_of_queue_share'],1)}} of {{num(Z['exec_session'],0)}} hit the order I had first.

**4. What about the other {{pct(1-Z['front_of_queue_share'],1)}}?**
In {{pct(Q['same_timestamp'],0)}} of those the order in front traded at the same timestamp, just later in the list. I tested three causes. None of the skipped orders was a replacement. Only {{QT['front_cancelled_same_ts']}} of {{num(QT['skips'],0)}} were cancelled on the spot, as one form of self-match prevention would do. And when trading returned to a skipped order, the previous order had been fully used up in all {{num(QT['returns'],0)}} cases, which does not look like a second incoming order. The odd fact is that {{pct(Q['whole_dollar_of_skips'],0)}} happen at whole-dollar prices. It looks as if some orders have a later priority than the feed shows, but I cannot prove that.

**5. When exactly are you filled?**
Three cases. A trade reaches an order behind me at my price. A trade prints at a worse price, so the market passed me. Or a new real order is priced to trade with my outdated quote. In AAPL the last kind is {{pct(b('AAPL')['kind']['cross']['share']['mean'],0)}} of my volume.

**6. How much does the fill model matter?**
Assuming a fill whenever my price trades gives {{num(pf('touch_join_100us')['shares']['mean']/pf(BASE)['shares']['mean'],1)}} times the volume. In AAPL it shows {{c(cfg('AAPL','touch_join_100us')['gross_per_share'])}} a share instead of {{c(b('AAPL')['gross_per_share'])}}.

**7. What is adverse selection here, in numbers?**
In AAPL a fill earns {{c(b('AAPL')['capture'])}} against the mid, and after one second it is worth {{c(b('AAPL')['mk_1s'])}}. Most of the damage is done in the first second.

**8. Is that your simulator, or the market?**
I ran the same measure on the passive side of every real displayed trade. In AAPL they are worth {{c(real('AAPL'))}} after ten seconds; mine are worth {{c(b('AAPL')['mk_10s'])}}. The average is negative for real fills in {{sum(real(t)['mean']<0 for t in TK)}} of {{len(TK)}} stocks.

**9. Then how do real market makers make money?**
This data cannot show it, but there are candidates: rebates, choosing when to quote, better queue positions, hedging, signals from other venues, and trading with less informed flow elsewhere. Also, a markout measures an average fill, and good firms do not get average fills.

**10. How much rebate would you need?**
{{'; '.join(t+' '+c(b(t)['breakeven_rebate']) for t in TK)}} per share. Nasdaq's standard rebate was {{num(100*F['standard_add_tape_c'],2)}}¢ and its best tier {{num(100*F['top_add'],3)}}¢, so fees do not rescue the strategy. The AMZN figure has a standard error too wide to say much.

**11. Why does speed help?**
The delay decides how long an outdated quote stays exposed. No delay beats 1 ms by {{usd(PP['zero_minus_1ms'])}} a day, paired by day. It narrows the loss but does not remove it: even with none the total is {{usd(pf('fifo_join_0')['gross'])}}.

**12. Is zero latency realistic?**
No, it is a bound. Even then I cannot react within a group of messages that share one timestamp.

**13. Does queue position help?**
For waiting time in AAPL, yes: the median wait to a first fill is {{pm(M['cuts']['AAPL']['ab']['0-100']['median_wait_s'])}} s with up to 100 shares ahead and {{pm(M['cuts']['AAPL']['ab']['201-500']['median_wait_s'])}} s with 201 to 500. For value per fill the difference is within noise. Queue length also says something about the price: a long queue is a sign of support, so the comparison is not causal.

**14. Did the imbalance filter work?**
Not as I predicted. It raised gross P&L by {{usd(PP['filter_minus_base'])}} a day, but at 100 µs the ten-second value of a fill in AAPL was {{c(cfg('AAPL','fifo_joinimb_100us')['mk_10s'])}} against {{c(b('AAPL')['mk_10s'])}}. It mostly trades less. I kept the 0.3 threshold I had fixed in advance.

**15. You assume no market impact. Is that fair?**
It is the weakest point. My volume is {{num(100*min(b(t)['share_of_displayed_volume']['mean'] for t in TK),0)}}% to {{num(100*max(b(t)['share_of_displayed_volume']['mean'] for t in TK),0)}}% of displayed volume. With one-share orders, where the assumption is nearly exact, AAPL gives {{c(X['sizes']['AAPL']['1']['gross_per_share'])}}, close to the base case. That says size is not driving the sign. It does not say what others would do in response.

**16. You have hundreds of thousands of fills. Why are the error bars wide?**
Fills on one day share the same market and position, so they are not independent. I use the day as the unit: n = {{len(days)}}. A t-statistic over fills would be huge and meaningless.

**17. Seven days is not much.**
Agreed, so I repeated the study on {{len(RP['days']['new'])}} more days from 2019 to 2026. I fixed the days, six predictions and the code first. {{sum(p['held'] for p in RP['predictions'].values())}} of {{len(RP['predictions'])}} held. AMZN, which was unclear on seven days, now loses {{pm(RS['new']['AMZN']['gross_bps_base']['by_month'])}} bps with one value per month. The weak spots: eight of the new days are from one month, and WDAY's loss, {{pm(RS['new']['WDAY']['gross_bps_base']['by_month'])}} bps by month, cannot be told from zero.

**18. Does order flow imbalance predict returns?**
It explains them in the same window, with R² of {{pm(ofi('AAPL',10)['r2'])}} at 10 s in AAPL. For the next window, fitted on other days, R² is {{pm(ofi('AAPL',10)['pred_r2_oos'],4)}}. The first regression is close to accounting: OFI is built from the same quote changes that move the mid.

**19. How do you know the P&L is right?**
Cash plus position times mid must equal spread earned plus inventory moves minus closing cost. I keep money as integers, so the test is exact equality on every run, not a tolerance.

**20. How do you know the book is right?**
Two independently written books compared after every message, with {{Z['engine_mismatch_msgs']}} differences in {{num(Z['book_messages'],0)}}. No crossed books, no unknown order IDs, and no orders left at the end of the day. That does not rule out a misreading of the specification shared by both, but the queue check on real trades is separate evidence.

**21. Tell me about a mistake you found.**
My README said BVC classifies trades better than Lee-Ready, {{P['july_inputs']['bvc_mae']}} against {{P['july_inputs']['lr_c_only']}}. The two had been scored on different trades. On the same ones Lee-Ready's error is {{num(mae('all_labelable','lee_ready')['pooled_mae'],3)}} and BVC's is {{num(mae('all_labelable','bvc')['pooled_mae'],3)}}, worse than always saying 50%. I retracted it in the README and logged why.

**22. Why is posting cheaper than TWAP, if passive fills lose money?**
Different question. A market maker chooses to trade and must beat zero. An execution trader must trade anyway and must beat the cost of crossing. In AAPL posting saves {{num(-ex('AAPL','passive')['minus_twap']['mean'],2)}} ± {{num(ex('AAPL','passive')['minus_twap']['se'],2)}} bps against TWAP. The real saving would probably be smaller, since others would see the order.

**23. Why does Almgren-Chriss not beat TWAP here?**
It is not designed to. It pays some expected cost to cut risk. At the highest risk aversion in AAPL it costs {{num(ex('AAPL','ac_1e-04')['minus_twap']['mean'],2)}} bps more and lowers the standard deviation of cost from {{num(ex('AAPL','twap')['sd_within_day']['mean'],1)}} to {{num(ex('AAPL','ac_1e-04')['sd_within_day']['mean'],1)}} bps. At low risk aversion it is almost the same as TWAP.

**24. How fast is the engine?**
{{K['latency_mean_ns']}} ns mean and {{K['latency_p50_ns']}} ns median per book operation on a synthetic workload, and about {{K['end_to_end_msgs_per_s_millions']}} million messages a second end to end on a full day. Those are different things: the second includes reading and parsing. I do not quote p99, because an unpinned laptop cannot measure it. The median comes from batches of 128 operations, so it is not a single-operation latency.

**25. What would you do next?**
More days first, since n = {{len(days)}} limits everything. Then the consolidated quote, because Nasdaq's best price is not always the market's. Then quoting inside wide spreads in AMZN and WDAY, where the spread earned is large. I would also want live fills to calibrate the one thing a replay cannot test, how others react.
