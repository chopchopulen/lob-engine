# Decisions (mm-replay run)

Each entry: what I chose, why, and what the alternative was.

1. **Re-downloaded five raw days.** Only 2019-12-30 and 2020-01-30 were on disk; the other
   five had been deleted after the July extraction. They come from the same public Nasdaq
   archive the repo already uses, into gitignored `data/raw/`. `scripts/fetch_itch.py` uses 16
   connections because each one runs at about 0.25 MB/s. Alternative: a 2-day study, too few
   independent units.
2. **Per-ticker slices.** `tools/itch_slice` copies one ticker's messages, byte for byte and in
   order, plus market-wide `S` events, to `data/slices/`. Every later step reads the slices.
3. **Phase 0 does add code** (`itch_slice`, `book_check`), although the brief says no code
   changes. No existing engine source was touched; the checks could not be done without a tool.
4. **A second book, `L3Book`,** instead of changing the benchmarked `OrderBook`. It keeps
   arrival order, leaves the benchmark path untouched, and gives an independent cross-check.
5. **Fees.** Confirmed: Section 31 sell-side fee ($13.00 per $1M through 2019-04-15, $20.70 from
   2019-04-16 to 2020-02-17); a $0.00305/share top-tier Nasdaq add credit in force in late 2019
   (SR-NASDAQ-2019-094); registered market makers are exempt from FINRA's TAF on their own
   exchange. Not confirmed: Nasdaq's base add credit and standard remove fee on each date (SEC
   exhibits refuse automated fetches). So gross is the headline, net is shown over a grid of
   rebates, and Section 31 is always itemized.
6. **One web-fetch helper agent** was used to read fee filings; it returned BX figures, a
   different exchange, which were discarded.
7. **PLAN.md committed before Phase 0 was complete.** The five missing days were still downloading.
   Committing first gives a timestamp that shows the parameters predate the results.
8. **Dashboard samples follow fixed rules, not taste.** Replay windows: 2019-12-30, 60 s from 10:00:00
   and 15:30:00, every 250 ms. Heatmap: the ten minutes from 10:00:00, every second. Tracked
   orders: the first base-configuration order entered after 10:00:00 with at least 200 shares ahead
   (100 if none qualifies) that lived 5 s or more and was filled, and the first such order that was cancelled.
9. **Execution parents are marketable at the state just before the first message after each minute
   mark**, with no latency on aggressive children. That favours TWAP and Almgren-Chriss slightly.
10. **Phases were built together and committed afterwards, one commit each.** The downloads, analysis and
    dashboard overlapped, so the commits for Phases 0 and 2-6 were made near the end. Only the Phase 1 commit is
    evidence of timing: it predates every market-making, execution and new OFI result.
11. **Follow-up studies (PLAN.md 8) were chosen after seeing Phase 3 results,** and are labelled that way. They do not
    change any base parameter.
12. **All 35 trade files were rebuilt into `data/trades/`** because one archived file was cut short. The archived files
    were not touched, and the old study is still reproduced from them.
13. **The BVC claim was corrected in the README and flagged in `analytics/VPIN_RESULTS.md`.** The older
    sections of `docs/FINAL_NUMBERS.md` were left as written; section (d) supersedes them.
14. **`trade_imbalance` was logged, not fixed.** A fix changes the archived features and golden fixtures, and no result uses it.
15. **`puppeteer-core` in `node_modules`** drives the installed Chrome for screenshots. The dashboard does not need it.
16. **Documents are generated from templates,** and a test fails if they are out of date. That is how "never type a number by hand" is enforced.
17. **Stopped after ideas 11, 12 and 15.** Quoting inside the spread would lean on the weakest assumption, no impact, so its
    result would be hard to defend.
18. **Nasdaq's fees are now confirmed (supersedes the open part of 5).** Copies of Nasdaq's own price list, archived close to every panel day, show the same rates each time.
    `scripts/fetch_fees.py` reads them. The standard rebate, $0.0015 for Nasdaq-listed stocks, was not in the rebate grid of PLAN.md, so it was added; every other cell is still reported.
19. **Replication days are streamed, not stored.** Fourteen days are about 150 GB compressed. `scripts/stream_itch.py` slices them on the fly and keeps only the five tickers. gunzip's checksum guards against damage.
20. **The original seven days stay the headline after replication.** Merging the new days into them after seeing the results would blur which numbers were confirmed and which were found. Both are shown side by side.
21. **The queue-skip check on the new days was not planned in advance** and is labelled that way. It reuses the same tool without changes.
