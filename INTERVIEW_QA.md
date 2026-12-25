<!-- Generated from docs/templates/INTERVIEW_QA.md by scripts/build_docs.py. Edit the template. -->
# 25 interview questions

**1. What did you build, in one minute?**
A C++ engine that rebuilds Nasdaq's order book from the raw ITCH feed, and a simulator that puts hypothetical orders into it and tracks their place in the queue. I used it to ask what a passive market maker earns. On five stocks over seven days it loses before fees in every stock, −0.69 ± 0.11¢ a share in AAPL, because prices move against its fills by more than the spread it earns.

**2. Your strategy loses money. Why show it?**
Because the reason is the lesson. It earns $23,104 ± $2,424 a day in spread and gives back more. I fixed the parameters before seeing results and reported all ten configurations. A profitable naive backtest would tell you less about markets and something worse about me.

**3. How do you know your place in the queue?**
Each order has an ID in the feed, so I keep arrival order at each price. When I join, everything displayed is ahead of me; trades and cancels of those orders move me up. I tested it on real trades: 99.1% of 760,557 hit the order I had first.

**4. What about the other 0.9%?**
In 58% of those the order in front traded at the same timestamp, just later in the list. I tested three causes. None of the skipped orders was a replacement. Only 2 of 6,990 were cancelled on the spot, as one form of self-match prevention would do. And when trading returned to a skipped order, the previous order had been fully used up in all 1,194 cases, which does not look like a second incoming order. The odd fact is that 84% happen at whole-dollar prices. It looks as if some orders have a later priority than the feed shows, but I cannot prove that.

**5. When exactly are you filled?**
Three cases. A trade reaches an order behind me at my price. A trade prints at a worse price, so the market passed me. Or a new real order is priced to trade with my outdated quote. In AAPL the last kind is 29% of my volume.

**6. How much does the fill model matter?**
Assuming a fill whenever my price trades gives 2.6 times the volume. In AAPL it shows −0.47 ± 0.07¢ a share instead of −0.69 ± 0.11¢.

**7. What is adverse selection here, in numbers?**
In AAPL a fill earns 0.62 ± 0.10¢ against the mid, and after one second it is worth −0.54 ± 0.07¢. Most of the damage is done in the first second.

**8. Is that your simulator, or the market?**
I ran the same measure on the passive side of every real displayed trade. In AAPL they are worth −0.61 ± 0.07¢ after ten seconds; mine are worth −0.67 ± 0.09¢. The average is negative for real fills in 5 of 5 stocks.

**9. Then how do real market makers make money?**
This data cannot show it, but there are candidates: rebates, choosing when to quote, better queue positions, hedging, signals from other venues, and trading with less informed flow elsewhere. Also, a markout measures an average fill, and good firms do not get average fills.

**10. How much rebate would you need?**
AAPL 0.91 ± 0.14¢; AMZN 10.11 ± 7.65¢; ETSY 1.00 ± 0.18¢; NFLX 2.44 ± 0.53¢; WDAY 2.90 ± 0.96¢ per share. Nasdaq's standard rebate was 0.15¢ and its best tier 0.305¢, so fees do not rescue the strategy. The AMZN figure has a standard error too wide to say much.

**11. Why does speed help?**
The delay decides how long an outdated quote stays exposed. No delay beats 1 ms by $11,609 ± $2,665 a day, paired by day. It narrows the loss but does not remove it: even with none the total is −$8,818 ± $3,225.

**12. Is zero latency realistic?**
No, it is a bound. Even then I cannot react within a group of messages that share one timestamp.

**13. Does queue position help?**
For waiting time in AAPL, yes: the median wait to a first fill is 0.31 ± 0.08 s with up to 100 shares ahead and 0.72 ± 0.12 s with 201 to 500. For value per fill the difference is within noise. Queue length also says something about the price: a long queue is a sign of support, so the comparison is not causal.

**14. Did the imbalance filter work?**
Not as I predicted. It raised gross P&L by $4,850 ± $1,453 a day, but at 100 µs the ten-second value of a fill in AAPL was −0.72 ± 0.11¢ against −0.67 ± 0.09¢. It mostly trades less. I kept the 0.3 threshold I had fixed in advance.

**15. You assume no market impact. Is that fair?**
It is the weakest point. My volume is 13% to 20% of displayed volume. With one-share orders, where the assumption is nearly exact, AAPL gives −0.65 ± 0.10¢, close to the base case. That says size is not driving the sign. It does not say what others would do in response.

**16. You have hundreds of thousands of fills. Why are the error bars wide?**
Fills on one day share the same market and position, so they are not independent. I use the day as the unit: n = 7. A t-statistic over fills would be huge and meaningless.

**17. Seven days is not much.**
Agreed, so I repeated the study on 14 more days from 2019 to 2026. I fixed the days, six predictions and the code first. 6 of 6 held. AMZN, which was unclear on seven days, now loses −0.31 ± 0.08 bps with one value per month. The weak spots: eight of the new days are from one month, and WDAY's loss, −0.60 ± 0.32 bps by month, cannot be told from zero.

**18. Does order flow imbalance predict returns?**
It explains them in the same window, with R² of 0.62 ± 0.04 at 10 s in AAPL. For the next window, fitted on other days, R² is 0.0005 ± 0.0009. The first regression is close to accounting: OFI is built from the same quote changes that move the mid.

**19. How do you know the P&L is right?**
Cash plus position times mid must equal spread earned plus inventory moves minus closing cost. I keep money as integers, so the test is exact equality on every run, not a tolerance.

**20. How do you know the book is right?**
Two independently written books compared after every message, with 0 differences in 20,899,165. No crossed books, no unknown order IDs, and no orders left at the end of the day. That does not rule out a misreading of the specification shared by both, but the queue check on real trades is separate evidence.

**21. Tell me about a mistake you found.**
My README said BVC classifies trades better than Lee-Ready, 0.1981 against 0.2911. The two had been scored on different trades. On the same ones Lee-Ready's error is 0.031 and BVC's is 0.198, worse than always saying 50%. I retracted it in the README and logged why.

**22. Why is posting cheaper than TWAP, if passive fills lose money?**
Different question. A market maker chooses to trade and must beat zero. An execution trader must trade anyway and must beat the cost of crossing. In AAPL posting saves 0.43 ± 0.09 bps against TWAP. The real saving would probably be smaller, since others would see the order.

**23. Why does Almgren-Chriss not beat TWAP here?**
It is not designed to. It pays some expected cost to cut risk. At the highest risk aversion in AAPL it costs 0.37 bps more and lowers the standard deviation of cost from 10.3 to 6.1 bps. At low risk aversion it is almost the same as TWAP.

**24. How fast is the engine?**
17.17 ns mean and 16.93 ns median per book operation on a synthetic workload, and about 19.5 million messages a second end to end on a full day. Those are different things: the second includes reading and parsing. I do not quote p99, because an unpinned laptop cannot measure it. The median comes from batches of 128 operations, so it is not a single-operation latency.

**25. What would you do next?**
More days first, since n = 7 limits everything. Then the consolidated quote, because Nasdaq's best price is not always the market's. Then quoting inside wide spreads in AMZN and WDAY, where the spread earned is large. I would also want live fills to calibrate the one thing a replay cannot test, how others react.
