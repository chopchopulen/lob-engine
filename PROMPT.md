HOW TO TREAT THIS BRIEF
The phases below are a floor, not a ceiling. You own this project; use your
own judgment and creativity.
- Before writing PLAN.md, generate your own ideas: what would make this the
  strongest market-making / microstructure project a student could show an
  HFT interviewer? List at least 10 candidate improvements (new analyses,
  better methods, engine improvements, visualizations, tests), rank them by
  value to an interviewer vs. cost, and build the best ones into the plan.
- You may reorder, merge, replace or drop parts of the phases below if you
  find a better route to the goal. Log each change and why in DECISIONS.md.
- After Phase 6, if you have budget left, keep going: take the next-best idea
  from your list, implement it under the same rules, add it to the dashboard,
  and update REPORT.md. Finish each idea fully (tested, committed,
  documented) before starting the next. Stop when you run out of good ideas.
- If you find anything wrong anywhere in the repo, fix it or log it, even if
  no phase asks.
The only fixed things are the rules in CLAUDE.md. They protect the honesty of
the numbers, not your choice of ideas.

Read CLAUDE.md and docs/FINAL_NUMBERS.md first. I'm away for this whole run.
Work through every phase in order without waiting for me. After each phase:
run tests, update PROGRESS.md, and commit with the message "Phase N: <summary>".

GOAL: turn this engine into a market-making research project on real data:
a queue-aware passive market maker replayed on the real ITCH panel, measured
honestly, with an interactive dashboard.

PHASE 0 - Inventory and data check (no code changes)
Build the engine and run all tests. Find the ITCH data (7 trading days,
5 tickers); record paths, dates, venue and file sizes in STATUS.md. For every
day and ticker, replay the book and check integrity: crossed or locked books,
negative sizes, orphan order refs, messages after the close. In STATUS.md,
table every number in FINAL_NUMBERS.md and the README: claimable / retired /
void, and whether it reproduces (skip benchmarks). Log problems in AUDIT.md.

PHASE 1 - Plan
Write PLAN.md for Phases 2-6. Improve on this brief where it makes the project
stronger for a market-making interview at an HFT firm, as long as each
addition is measured and explainable. Fix every strategy parameter here,
before any result exists: order size, inventory limit, requote rule, latency
values, markout horizons, fee assumptions, each with a reason. Then critique
the plan as an HFT interviewer would, and revise it.

PHASE 2 - Regenerate order flow imbalance (OFI)
Rerun the existing OFI study on the fixed parser over the full panel:
regression of mid-price changes on OFI (Cont, Kukanov & Stoikov 2014) per
ticker at 1s, 10s and 60s, with R-squared and slope, mean ± SE across days.
Add the lagged (predictive) version so explaining vs predicting is visible.
Write results/ofi.json.

PHASE 3 - Queue-aware passive market maker (the core of this run)
Build a replay simulator that adds hypothetical orders to the real book
without changing it:
 - Post at the best bid and ask, at the back of the queue. Track shares ahead
   using the real order-level messages: cancels and executions of orders
   ahead move you up; an execution of an order behind you, or a trade through
   your price, means you would have been filled first.
 - Requote when the best price moves, with cancel/replace latency as a
   parameter (include 0 and at least one realistic value). Inventory limit:
   stop quoting the side that would breach it. Flatten at the close and report
   that cost separately.
 - State the assumptions plainly: your orders don't change anyone's behavior;
   hidden liquidity is invisible to the queue.
 - Tests first: hand-built message sequences with known answers; a zero-size
   order must leave the replayed book byte-identical to the original; your
   fills at a price can never exceed volume executed at that price; cash plus
   inventory times mark must equal the sum of the attributed components.
 - Measure per ticker and day: fill rate, time to fill vs queue position at
   entry, spread captured, markouts at 1s/10s/60s (adverse selection), P&L per
   share and per day, gross and net of exchange fees. Look up the venue's fee
   schedule for the data dates; if you can't confirm it, report gross plus a
   sensitivity over fee levels and log that. Break results down by queue
   position at entry and by time of day. No Sharpe: there is no capital base.
Write results/mm_replay.json.

PHASE 4 - Execution (only if Phases 0-3 are done and solid)
On the same replay, buy and sell a parent order (size a fixed % of each
ticker's volume, set in PLAN.md) over a fixed window, from many start times
per day. Compare: TWAP crossing the spread; Almgren-Chriss with impact
estimated from the book (method stated); post passively, then cross at the
deadline. Measure implementation shortfall vs the arrival mid in bps, mean
± SE across days. Aggressive orders walk the real displayed book; state that
the book does not react to them. Write results/execution.json.

PHASE 5 - Dashboard (dashboard/)
Static HTML + Plotly.js saved locally (no CDN), reading only dashboard/data.js
(window.DATA = {...}), built by scripts/build_dashboard_data.py from
results/*.json, so it opens by double-click. Reuse dashboard/style.css (copied
from my other project); you may add to it. Keep data.js under 20 MB: sample
windows and downsample, and label anything sampled. Pages:
1. Overview: what the engine does in 3 sentences, 4 headline numbers, and the
   citable throughput/latency from FINAL_NUMBERS.md.
2. Book replay: animated depth ladder over a few sampled windows, with trades,
   play/pause and a time slider.
3. Liquidity heatmap: depth by price x time, with the mid and trades overlaid.
4. Queue position: follow one simulated order from entry to fill or cancel;
   time to fill by queue position at entry.
5. Market making: markout curves, spread capture vs adverse selection, P&L
   gross and net, inventory paths, by ticker and day.
6. Order flow: OFI vs mid change, R-squared by ticker and horizon, explaining
   vs predicting.
7. Trade classification: BVC vs Lee-Ready vs ground truth, from existing results.
8. Execution (only if Phase 4 ran).
9. Checks: data integrity, tests, the zero-size non-interference check, and
   retired and void numbers.

PHASE 6 - Verify, explain, report
Run all tests. Open each page in a headless browser and screenshot it; fix
anything blank or broken (if a headless browser can't be installed, log it and
compare data.js with results/ instead). Check every number on every page
against results/. Add a new section to docs/FINAL_NUMBERS.md for this run
(claimable, not claimable, open); don't rewrite the old sections. Write
EXPLAIN.md (each method and chart in plain language, math in LaTeX),
INTERVIEW_QA.md (25 questions a market-making interviewer at an HFT firm would
ask about this project, with answers), and REPORT.md: what changed per phase,
every headline number with its source file, bugs found, decisions made,
numbers safe for my resume, what not to claim, how to open the dashboard, and
follow-ups. Print REPORT.md at the end.
