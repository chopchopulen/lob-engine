"""Known-answer tests for the Python analysis layer, and consistency of results/."""
import json, math, subprocess, sys
from pathlib import Path
import numpy as np
import pandas as pd
import pytest

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))
import mm_common
import analyze_exec, analyze_mm, analyze_ofi, mm_common

R = lambda n: json.load(open(ROOT / "results" / n))


def test_mean_se():
    m = mm_common.mean_se([1.0, 2.0, 3.0])
    assert m["mean"] == 2 and m["se"] == pytest.approx(1 / math.sqrt(3)) and m["n_days"] == 3


def test_ols_matches_numpy():
    rng = np.random.default_rng(0)
    x = rng.normal(size=500); y = 3 * x + 1 + rng.normal(size=500)
    b, a, r2 = analyze_ofi.ols(x, y)
    assert (b, a) == pytest.approx(tuple(np.polyfit(x, y, 1))) and r2 == pytest.approx(np.corrcoef(x, y)[0, 1] ** 2)


def test_almgren_chriss_limits():
    n, k = analyze_exec.ac_schedule(1000, 1e-12, 1e-6, 1e-3)
    assert list(n) == [100] * 10                                   # no risk aversion: equal slices
    n, k = analyze_exec.ac_schedule(1000, 1.0, 1.0, 1e-6)
    assert n[0] > 990 and n.sum() == 1000                          # extreme risk aversion: trade at once
    n, k = analyze_exec.ac_schedule(1000, 1e-3, 1e-3, 1e-5)
    assert n.sum() == 1000 and all(np.diff(n) <= 1)                # front-loaded


def test_almgren_chriss_is_optimal():
    lam, s2, k, X = 1e-3, 1e-3, 1e-5, 100000
    n, _ = analyze_exec.ac_schedule(X, lam, s2, k)
    def cost(m):
        x = X - np.cumsum(m)
        return k * (m ** 2).sum() + lam * s2 * analyze_exec.TAU * (x ** 2).sum()
    rng = np.random.default_rng(1)
    for _ in range(300):
        d = rng.normal(size=10) * 50; d -= d.mean()
        assert cost(n + d) >= cost(n.astype(float)) - 1e-6 * cost(n.astype(float))


def test_fill_economics_signs():
    f = pd.DataFrame({"side": ["B", "S"], "price": [1000000, 1000200], "qty": [100, 100], "mid2": [2000200, 2000200],
                      "mid2_1s": [2000000, 2000000], "mid2_10s": [2000400, 2000400], "mid2_60s": [2000200, 2000200]})
    f = analyze_mm.add_economics(f)
    assert f.capture.tolist() == pytest.approx([0.01, 0.01])
    assert f.mk_1s.tolist() == pytest.approx([0.0, 0.02]) and f.mk_10s.tolist() == pytest.approx([0.02, 0.0])


def test_results_identity():
    r = R("mm_replay.json")
    for t, days in r["by_day"].items():
        for d, v in days.items():
            assert v["gross"] == pytest.approx(v["spread"] + v["reval"] - v["exit_cost"], abs=1e-3)
            assert v["net"]["0.0015"] == pytest.approx(v["gross"] + 0.0015 * v["shares"] - 0.003 * v["exit_shares"] - v["sec31"], abs=1e-2)
        g = [v["gross"] for v in days.values()]
        assert r["configs"][t][r["base"]]["gross"]["mean"] == pytest.approx(np.mean(g))


def test_fee_rates_match_the_archived_price_list():
    f = R("fees.json")["rates"]
    assert f["remove"] == analyze_mm.TAKE_FEE
    assert {f[k] for k in ("standard_add_tape_c", "add_250k_tape_ab", "top_add")} <= set(analyze_mm.REBATES)


def test_replication_is_complete_and_recomputes():
    TICKERS = mm_common.TICKERS
    r = R("replication.json")
    assert set(r["days"]["new"]) | set(r["missing"]) == {mm_common.iso(d) for d in mm_common.NEW_DAYS} and not set(r["days"]["new"]) & set(r["days"]["original"])
    old = R("mm_replay.json")
    for t in TICKERS:
        for g, days in r["days"].items():
            v = np.array([r["by_day"][t][d]["gross_bps_base"] for d in days])
            s = r["summary"][g][t]["gross_bps_base"]
            assert s["mean"] == pytest.approx(v.mean()) and s["se"] == pytest.approx(v.std(ddof=1) / len(v) ** 0.5)
            m = pd.Series(v, [d[:7] for d in days]).groupby(level=0).mean()
            assert s["by_month"]["mean"] == pytest.approx(m.mean()) and s["by_month"]["se"] == pytest.approx(m.sem())
        for d in r["days"]["original"]:  # the panel is untouched
            assert r["by_day"][t][d]["gross_bps_base"] == pytest.approx(old["by_day"][t][d]["gross_bps"])
    S = r["summary"]["new"]
    n = {"a": sum(S[t]["gross_bps_base"]["mean"] < 0 for t in TICKERS), "c": sum(S[t]["real_mk_10s_bps"]["mean"] < 0 for t in TICKERS), "e": sum(S[t]["passive_minus_twap_bps"]["mean"] < 0 for t in TICKERS)}
    assert all(r["predictions"][k]["count"] == v for k, v in n.items())


def test_dashboard_matches_results():
    s = (ROOT / "dashboard/data.js").read_text()
    data = json.loads(s[len("window.DATA = "):].rstrip().rstrip(";"))
    for name, v in data.items():
        if name != "tests":
            assert v == R(name + ".json"), name


def test_documents_are_current():
    r = subprocess.run([sys.executable, str(ROOT / "scripts/build_docs.py"), "--check"], capture_output=True, text=True)
    assert r.returncode == 0, r.stdout + r.stderr
