"""Read docs/FINAL_NUMBERS.md into results/citable.json, so that the dashboard
never holds a hand-typed copy of an engine number."""
import re
from mm_common import *


def main():
    txt = (ROOT / "docs/FINAL_NUMBERS.md").read_text().split("<!-- mm-replay")[0]
    f = lambda pat: float(re.search(pat, txt).group(1).replace(",", ""))
    out = {"source": "docs/FINAL_NUMBERS.md",
           "latency_mean_ns": f(r"`BM_FullPipeline` mean: ([\d.]+) ns"), "latency_p50_ns": f(r"`BM_FullPipeline` p50: ([\d.]+) ns"),
           "end_to_end_msgs_per_s_millions": f(r"~([\d.]+)M msg/s single-pass"), "end_to_end_seconds": f(r"([\d.]+)s average full-run"),
           "frames": f(r"([\d,]+) = exact total message-frame count"), "status": []}
    status = None
    for line in txt.splitlines():
        m = re.match(r"## \((\w)\) (\w+)", line)
        if m:
            status = {"a": "claimable", "b": "retired", "c": "open"}.get(m.group(1))
        elif line.startswith("|") and status and not line.startswith("|---") and not re.match(r"\| (Number|Item) \|", line):
            cell = re.sub(r"[`*]", "", line.split(" | ")[0].strip("| "))
            out["status"].append({"status": status, "item": cell if len(cell) < 170 else cell[:167] + "..."})
    out["status"].append({"status": "void", "item": "All OFI results before the stock_locate fix (commit 3253443)"})
    out["status"].append({"status": "retired", "item": "BVC classifies more accurately than Lee-Ready (0.198 vs 0.291): scored on different trades; see AUDIT.md"})
    write("citable.json", out)
    print({k: v for k, v in out.items() if k != "status"}, len(out["status"]))


if __name__ == "__main__":
    main()
