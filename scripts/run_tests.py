"""Run every test, C++ and Python, and record the outcome in results/tests.json."""
import re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from mm_common import *


def run(cmd, cwd=ROOT):
    r = subprocess.run(list(map(str, cmd)), cwd=cwd, capture_output=True, text=True)
    return r.returncode, r.stdout + r.stderr


def main():
    out, ok = {}, True
    slices = sorted(s for s in SLICES.glob("*_*.itch") if (SLICES / f"{s.name[:8]}.json").exists())  # finished days only
    with ThreadPoolExecutor(8) as ex:
        eng = ex.submit(run, ["./lob_test"], ROOT / "build")
        hand = ex.submit(run, ["build/mm_test"])
        prov = ex.submit(run, [sys.executable, "test_provenance.py"], ROOT / "scripts")
        py = ex.submit(run, [sys.executable, "-m", "pytest", "-q", "test/test_analysis.py"])
        real = list(ex.map(lambda s: run(["build/mm_test", s]), slices))
        for name, (rc, t) in (("engine (C++)", eng.result()), ("simulator, hand-built (C++)", hand.result()), ("provenance (Python)", prov.result())):
            out[name] = {"passed": len(re.findall(r"^PASS", t, re.M)), "ok": rc == 0}
        rc, t = py.result()
        m = re.search(r"(\d+) passed", t)
        out["analysis (Python)"] = {"passed": int(m.group(1)) if m else 0, "ok": rc == 0}
        if rc: print(t)
    out["simulator, real data (C++)"] = {"passed": sum(rc == 0 for rc, _ in real), "ok": all(rc == 0 for rc, _ in real), "unit": "ticker-days",
                                         "individual_checks": sum(int(re.search(r"(\d+) checks passed", t).group(1)) for rc, t in real if rc == 0)}
    for s, (rc, t) in zip(slices, real):
        if rc: print(s.name, t[-300:])
    ok = all(v["ok"] for v in out.values())
    write("tests.json", {"all_passed": ok, "suites": out})
    for k, v in out.items(): print("PASS" if v["ok"] else "FAIL", k, v)
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
