"""Read Nasdaq's own price list as archived near each panel day -> results/fees.json.

Source: nasdaqtrader.com "Price List - Trading 2", copies kept by the Internet
Archive. All five tickers are Nasdaq-listed, so the Tape C rate applies.
"""
import html, re, urllib.request
from mm_common import *

SNAPS = {"20190122231632": "http://nasdaqtrader.com/Trader.aspx?id=PriceListTrading2", "20190403120639": "http://www.nasdaqtrader.com/Trader.aspx?id=PriceListTrading2",
         "20190819002950": "https://www.nasdaqtrader.com/trader.aspx?id=pricelisttrading2", "20191207142614": "https://www.nasdaqtrader.com/trader.aspx?id=pricelisttrading2",
         "20200201153207": "http://www.nasdaqtrader.com/Trader.aspx?id=PriceListTrading2"}
PAT = {"standard_add_tape_c": r"All other firms \| \$0\.0020 for Tape A & B Securities \| \$(0\.\d+) for Tape C",
       "add_250k_tape_ab": r"Minimum of 250,000 shares added per day in Tape A or Tape B securities \(combined\) \| \$(0\.\d+)",
       "top_add": r"Greater than 1\.\d+% add \| \$(0\.\d+)",
       "remove": r"Fees to Remove Liquidity, Shares Executed at or above \$1\.00 \| All MPIDs \| \$(0\.\d+) \| R"}


def main():
    out = {"source": "Nasdaq price list, archived copies; displayed orders at or above $1.00", "snapshots": {}}
    for ts, u in SNAPS.items():
        url = f"https://web.archive.org/web/{ts}/{u}"
        s = urllib.request.urlopen(url.replace(ts, ts + "id_"), timeout=60).read().decode("utf-8", "replace")
        s = re.sub(r"(?s)<(script|style).*?</\1>", "", s)
        s = html.unescape(re.sub(r"\s+", " ", re.sub(r"<[^>]+>", " | ", s)))
        s = re.sub(r"(\s*\|\s*)+", " | ", s)
        out["snapshots"][iso(ts)] = {"url": url, **{k: float(re.search(p, s)[1]) for k, p in PAT.items()}}
    v = list(out["snapshots"].values())
    out["constant_over_snapshots"] = {k: len({x[k] for x in v}) == 1 for k in PAT}
    assert all(out["constant_over_snapshots"].values()), v
    out["rates"] = {k: v[0][k] for k in PAT}
    write("fees.json", out)
    print(out["rates"])


if __name__ == "__main__":
    main()
