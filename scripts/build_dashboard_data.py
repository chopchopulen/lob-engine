"""Build dashboard/data.js from results/*.json and nothing else."""
import json
from mm_common import *

FILES = ["integrity", "ofi", "mm_replay", "mm_paths", "execution", "trade_classification", "samples", "citable", "tests", "extras", "fees", "queue_skips", "replication"]


def main():
    data = {}
    for n in FILES:
        p = RESULTS / f"{n}.json"
        if p.exists():
            data[n] = json.load(open(p))
        else:
            print("missing", n)
    s = "window.DATA = " + json.dumps(data, separators=(",", ":")).replace("</", "<\\/") + ";\n"
    assert len(s) < 20e6, len(s)
    (ROOT / "dashboard/data.js").write_text(s)
    print(f"data.js {len(s)/1e6:.2f} MB")


if __name__ == "__main__":
    main()
