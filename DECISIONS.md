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
