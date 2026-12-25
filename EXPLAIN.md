<!-- Generated from docs/templates/EXPLAIN.md by scripts/build_docs.py. Edit the template. -->
# How this project works

Written for a strong math student who has not seen the code. All averages are taken within a trading day first, then
across the 7 days: a value is the mean of the daily values and ± is one standard error, $s/\sqrt{7}$. With seven days a 95% interval is
about ±2.45 standard errors.

## 1. The order book

A limit order says "buy (or sell) this many shares at this price or better". Orders that cannot trade yet wait in the *book*. The highest
waiting buy price is the best bid $b$, the lowest waiting sell price is the best ask $a$. The *spread* is $a-b$ and the *mid* is $m=(a+b)/2$.

Nasdaq's ITCH feed publishes every change: a new order, a cancel, a trade, a replacement. Replaying the messages in order rebuilds the book exactly.
Two separately written books do this here. `OrderBook` is the fast one that was benchmarked and stores totals per price. `L3Book` also stores who arrived when.
They agreed after every one of 20,899,165 messages (`results/integrity.json`).

What is missing: other exchanges, and hidden orders until they trade.

## 2. Place in the queue

Trades go to the best price first and, at one price, to the order that arrived first. So a new order at a price must wait for the shares ahead of it, $Q$.
$Q$ falls when an earlier order trades or cancels. Changes to later orders do not matter.

**Is the rebuilt queue right?** Each trade message names the resting order that was hit. If the queue is right, it should be the oldest order at that price.
It was in 99.08% of 760,557 trades. In 58% of the other cases the order in front traded at the same timestamp, only later in the list.
The rest are unexplained (`AUDIT.md` 4).

**Chart: One simulated order.** The solid line is $Q$ over time, the dotted line all shares at that price. Orange marks are trades ahead of me; the star is my fill.

**Chart: Does a better place help?** Orders are grouped by $Q$ at entry. The wait covers only orders that did fill, so it is too short as an estimate for all orders.
A short queue is not simply good: short queues also form at prices that are about to be broken.

## 3. The simulated market maker

It keeps one 100-share order at the best bid and one at the best ask, always joining the back of the queue. When the best price moves it cancels and
re-enters. It stops quoting a side that could take its position beyond ±500 shares, and at 15:55 it closes by trading against the displayed book.
Each action takes effect after a delay $L$ (base case 100 µs). `PLAN.md` fixed all of this before any result existed.

It is filled in one of three ways:

| Kind | What happened | AAPL share of volume | AAPL value after 10 s |
|---|---|---:|---:|
| Queue | A trade reached an order behind me at my price, so it would have reached me first | 64% | −0.58 ± 0.09¢ |
| Through | A trade happened at a worse price than mine, so the market went past me | 7% | −1.24 ± 0.24¢ |
| Cross | A new real order arrived at a price that would trade with my outdated quote | 29% | −0.79 ± 0.14¢ |

A backtest that leaves out the last two hides some of its worst fills.

**Main assumption.** Nobody reacts to my orders. My volume is 13% to 20% of displayed volume, which is not small. As a check, the same
strategy with one-share orders gives −0.65 ± 0.10¢ a share in AAPL, against −0.69 ± 0.11¢ with 100.

## 4. Spread capture and markout

For a fill at price $p$ with sign $s=+1$ for a buy and $-1$ for a sell, value per share against the mid at horizon $h$ is

$$ V(h) = s\,\bigl(m_{t+h} - p\bigr). $$

$V(0)$ is the spread earned, measured against the mid just before the fill. $V(h)$ is the markout. The fall $V(0)-V(h)$ is *adverse selection*: the price
tends to move against whoever was just filled, because the other side chose the moment.

In AAPL $V(0)$ is 0.62 ± 0.10¢ and $V(10\text{ s})$ is −0.67 ± 0.09¢.

**Chart: Spread earned against value lost** plots $V(h)$. **Chart: Do real market makers lose too?** applies the same formula to the passive side
of every real displayed trade. The simulated maker earns less at the fill and ends in a similar place, so its losses are not an artefact of a bad simulator.

## 5. Splitting the P&L

Let $q_t$ be the position and $C_t$ the cash. For every run the following holds exactly, in integer arithmetic:

$$ C_T + q_T m_T = \underbrace{\sum_i s_i (m_{t_i} - p_i)\,n_i}_{\text{spread earned}} + \underbrace{\sum_t q_{t^-}\,(m_t - m_{t^-})}_{\text{inventory moves}} - \text{closing cost}. $$

For the five tickers together the average day is $23,104 ± $2,424 of spread, −$36,961 ± $3,458 of inventory moves, and
−$13,974 ± $3,594 gross.

**Fees.** Net $=$ gross $+$ rebate × shares made $-$ remove fee × shares closed $-$ the SEC's Section 31 fee on sales. Nasdaq's archived
price lists give the same three rates near every panel day: 0.15¢ standard rebate for Nasdaq-listed stocks, 0.305¢ for the largest firms, 0.30¢ to remove. At the standard
rebate the five tickers net −$15,447 ± $3,581 a day; at the best, −$13,932 ± $3,571. The *break-even rebate* is the one that makes net zero: 0.91 ± 0.14¢ in AAPL.

## 6. Fill models and delay

**Chart: Every configuration that was run** shows all ten settings.

- *Fill on touch* assumes any trade at my price fills me. It gives 2.6 times the volume, looks better per share, and loses more dollars.
- *Level-data guess* is what you can do without order-level data: assume cancels are spread evenly along the queue.
- *Imbalance filter* stops quoting a side that holds under 30% of the shares at the best prices.
- *Delay*: with no delay the five tickers together do $11,609 ± $2,665 a day better than with 1 ms, comparing the same days.

**Chart: Imbalance signal.** The more of the displayed size sits on the bid, the more the mid tends to rise next. The signal is real but small compared with
the losses, so the filter does not rescue the strategy.

## 7. Order flow imbalance (OFI)

Following Cont, Kukanov and Stoikov (2014), each book update $n$ contributes

$$ e_n = q^b_n \mathbf 1[P^b_n \ge P^b_{n-1}] - q^b_{n-1}\mathbf 1[P^b_n \le P^b_{n-1}] - q^a_n \mathbf 1[P^a_n \le P^a_{n-1}] + q^a_{n-1}\mathbf 1[P^a_n \ge P^a_{n-1}], $$

where $P$ and $q$ are the best price and its size on the bid ($b$) or ask ($a$). OFI over a window is the sum of $e_n$: buying pressure is positive. Two regressions:

$$ \Delta m_k = \alpha + \beta\,\mathrm{OFI}_k + \varepsilon_k \quad\text{(explaining)}, \qquad \Delta m_{k+1} = \alpha + \beta\,\mathrm{OFI}_k + \varepsilon_k \quad\text{(predicting)}. $$

At 10 s the first has $R^2$ of 0.62 ± 0.04 in AAPL. The second, fitted on six days and scored on the seventh, has 0.0005 ± 0.0009. Knowing
the flow during a window tells you much about the move in that window and almost nothing about the next. An out-of-sample $R^2$ below zero means the forecast was worse than predicting no change.

## 8. Who started the trade?

*Lee-Ready* says a trade above the mid was started by a buyer and below it by a seller; at the mid it looks at the last price change. *BVC* never looks at single trades. It takes the
price change $\Delta P$ over a bar and calls a fraction $\Phi(\Delta P/\sigma)$ of the volume buying. Here the truth is known, because ITCH says which resting order was hit.

The score is the mean absolute error of the buy share per bucket, where a bucket is 1/50 of a day's volume. On the same trades: Lee-Ready 0.031, always
answering 50% 0.118, BVC 0.198. True buy shares sit near 50%, and $\Phi$ pushes BVC's answers toward 0 and 1.
Hidden trades are excluded because their side is not published.

## 9. Executing a large order

The task is to buy or sell $X$ shares in ten minutes. *Implementation shortfall* is the average price paid against the mid at the start, in basis points (1 bp = 0.01%):

$$ \mathrm{IS} = 10^4 \cdot s\,\frac{\bar p - m_0}{m_0}. $$

- **TWAP** crosses the spread with ten equal orders, one a minute.
- **Almgren-Chriss** trades faster early to reduce the risk of price moves. With price variance $\sigma^2$, impact cost per share $\eta$ and risk aversion $\lambda$, remaining shares follow

$$ x_j = X\,\frac{\sinh\bigl(\kappa (T - t_j)\bigr)}{\sinh(\kappa T)}, \qquad \kappa \approx \sqrt{\lambda\sigma^2/\eta}. $$

  $\eta$ comes from the average cost of walking the displayed book and $\sigma$ from one-minute mid moves, both estimated on the other six days.
- **Post, then cross** waits in the queue like the market maker and crosses with what is left at the deadline.

Posting first is cheaper on average in 5 of 5 tickers. The book does not react to these orders, which favours all methods, and the passive one most: a visible
parent order can scare the market away. **Chart: Spread of outcomes** shows why anyone would pay to trade early: less uncertainty.

## 10. Book replay and heatmap

Both are samples of one day, chosen by a fixed rule in `DECISIONS.md` 8. The ladder shows displayed shares at the ten best prices a side. The heatmap shows the same through time; colour is
$\log_{10}$ of shares. Blank areas far from the mid were not recorded; they are not empty.

## 11. The checks

- Hand-built message sequences with answers worked out on paper.
- On every ticker-day: an agent with zero-size orders leaves the best prices identical after every message, and the full queue contents identical at every 2,000th.
- Fills in the queue at a price never exceed shares traded at that price; the P&L identity is exact; the position limit is never broken.
- Every dashboard number is compared with `results/*.json` by a test, and these documents are generated from the same files.

## 12. Do the results hold on new days?

A result found on one set of days may be luck. So the day list, six predictions and the code were committed first, and only then were 14 new days analysed. 6 of 6 predictions held.

Two adjustments make old and new days comparable. Several of these stocks split, which divides the price and multiplies the share count, so cents per share mean different things in different years. The
comparison therefore uses basis points: $10^4 \times$ P&L / value traded. And days in the same month resemble each other, so the page also averages each month first and treats months as the units. That
leaves 6 values, and usually a larger error.

**Chart: Gross P&L of the base configuration** compares the old and new days. AAPL loses −0.17 ± 0.02 bps on new days against −0.29 ± 0.03 before.
