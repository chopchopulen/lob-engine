"use strict";
// All numbers come from window.DATA (dashboard/data.js), built from results/*.json.
const D = window.DATA, $ = id => document.getElementById(id);
const TK = ["AAPL", "AMZN", "ETSY", "NFLX", "WDAY"];
const C = { blue: "#338ced", orange: "#e76624", aqua: "#00a888", yellow: "#d28e05", magenta: "#e24d8b", grey: "#9aa7b5" };
const TC = { AAPL: C.blue, AMZN: C.orange, ETSY: C.aqua, NFLX: C.yellow, WDAY: C.magenta };
const SYM = { AAPL: "circle", AMZN: "square", ETSY: "diamond", NFLX: "triangle-up", WDAY: "x" };
const f = (x, d = 2) => x == null ? "n/a" : (x < 0 ? "−" : "") + Math.abs(x).toLocaleString("en-US", { minimumFractionDigits: d, maximumFractionDigits: d });
const pm = (o, d = 2, k = 1) => o.mean == null ? "n/a" : `${f(o.mean * k, d)} ± ${f(o.se * k, d)}`;
const usd = (o, d = 0) => o.mean == null ? "n/a" : `${o.mean < 0 ? "−" : ""}$${f(Math.abs(o.mean), d)} ± $${f(o.se, d)}`;
const pct = (x, d = 1) => f(100 * x, d) + "%";

function plot(id, traces, o = {}) {
  const ax = { gridcolor: "#232a34", zerolinecolor: "#4a5563", linecolor: "#2a313c", automargin: true, title: { standoff: 8 } };
  const mk = (a, b) => Object.assign({}, ax, a, b, { title: { text: (b && b.t) || "", standoff: 8, font: { size: 12, color: "#9aa7b5" } } });
  const multi = traces.filter(t => t.showlegend !== false && t.name).length > 1;
  const L = {
    paper_bgcolor: "#161b22", plot_bgcolor: "#161b22", font: { color: "#e6edf3", family: "IBM Plex Sans, Segoe UI, sans-serif", size: 12 },
    title: { text: o.title || "", x: 0.01, xanchor: "left", y: 0.98, yanchor: "top", font: { size: 14 } }, height: o.h || 380,
    margin: { l: 60, r: 20, t: multi ? 70 : 44, b: 48 }, legend: { orientation: "h", x: 0, y: 1.02, yanchor: "bottom", font: { color: "#9aa7b5" } }, showlegend: multi,
    xaxis: mk({}, o.x), yaxis: mk({}, o.y), hovermode: o.hover || "closest", bargap: 0.28, bargroupgap: 0.08,
    hoverlabel: { bgcolor: "#0b0e13", bordercolor: "#2a313c", font: { color: "#e6edf3" } }, shapes: o.shapes || [], annotations: o.ann || [], barmode: o.bar || "group"
  };
  // Text labels such as "10-11" must never be parsed as dates.
  if (!L.xaxis.type && traces.some(t => typeof (t.x || [])[0] === "string")) L.xaxis.type = "category";
  delete L.xaxis.t; delete L.yaxis.t;
  return Plotly.react($(id), traces, L, { displayModeBar: false, responsive: true });
}
const err = (a, k = 1) => ({ type: "data", array: a.map(o => (o.se || 0) * k), thickness: 1.2, width: 4, color: "#9aa7b5" });
function table(id, head, rows) {
  $(id).innerHTML = "<table><thead><tr>" + head.map((h, i) => `<th${i ? ' class="num"' : ""}>${h}</th>`).join("") + "</tr></thead><tbody>" +
    rows.map(r => "<tr>" + r.map((c, i) => `<td${i ? ' class="num"' : ""}>${c}</td>`).join("") + "</tr>").join("") + "</tbody></table>";
}
function pick(id, opts, fn, first) {
  $(id).innerHTML = opts.map(o => `<option${o === first ? " selected" : ""}>${o}</option>`).join("");
  $(id).addEventListener("change", fn);
}
const hms = s => new Date(s * 1000).toISOString().substr(11, 8);
const M = D.mm_replay, BASE = M.base, base = t => M.configs[t][BASE], nd = M.days.length;
const CFG = { fifo_join_0: "Join, 0 delay", fifo_join_10us: "Join, 10 µs", fifo_join_100us: "Join, 100 µs (base)", fifo_join_1ms: "Join, 1 ms",
  fifo_joinimb_0: "Imbalance filter, 0 delay", fifo_joinimb_10us: "Imbalance filter, 10 µs", fifo_joinimb_100us: "Imbalance filter, 100 µs", fifo_joinimb_1ms: "Imbalance filter, 1 ms",
  touch_join_100us: "Naive: fill on touch, 100 µs", prorata_join_100us: "Naive: level-data guess, 100 µs" };

const P = {
  index() {
    const T = D.integrity.totals, pf = M.portfolio[BASE], aa = base("AAPL");
    const card = (l, v, s) => `<div class="metric"><div class="label">${l}</div><div class="value">${v}</div><div class="sub">${s}</div></div>`;
    $("heads").innerHTML =
      card("Gross P&L per day, five tickers", usd(pf.gross), `base configuration, mean ± SE over ${nd} days`) +
      card("Spread earned per day", usd(pf.spread), "before the price moves against the position") +
      card("Trades that hit the front of my queue", pct(T.front_of_queue_share), `of ${f(T.exec_session, 0)} real displayed trades`) +
      card("Order-book errors found", f(T.orphan_refs + T.duplicate_refs + T.oversize_reductions + T.crossed_msgs_session + T.engine_mismatch_msgs, 0), `in ${f(T.book_messages, 0)} book messages, ${T.ticker_days} ticker-days`);
    const neg = TK.filter(t => base(t).gross.mean < 0).length, r2 = t => D.ofi.tickers[t]["10"], tc = D.trade_classification.targets.all_labelable.methods;
    const touch = M.portfolio.touch_join_100us, li = [];
    li.push(`<b>Joining the best price loses money before fees in ${neg} of 5 tickers.</b> In AAPL each fill earns ${f(aa.capture.mean * 100, 2)}¢ of spread, but ten seconds later that is worth ${f(aa.mk_10s.mean * 100, 2)}¢.`);
    const rm = D.extras.real_makers.AAPL.all.mk_10s;
    li.push(`<b>Real makers face the same problem.</b> The average real passive fill in AAPL is worth ${f(rm.mean * 100, 2)}¢ after ten seconds, close to the simulated figure.`);
    li.push(`<b>Speed matters.</b> Gross P&L per day is ${usd(M.portfolio.fifo_join_0.gross)} with no delay and ${usd(M.portfolio.fifo_join_1ms.gross)} with 1 ms.`);
    li.push(`<b>A naive backtest trades far too much.</b> Assuming a fill whenever the price is touched gives ${f(touch.shares.mean / pf.shares.mean, 1)} times the volume of the queue-aware replay.`);
    li.push(`<b>Order flow explains the present, not the future.</b> In AAPL it accounts for ${pct(r2("AAPL").r2.mean, 0)} of 10-second mid moves in the same window, and ${pct(r2("AAPL").pred_r2_oos.mean, 2)} of the next one out of sample.`);
    li.push(`<b>An earlier claim was wrong.</b> Bulk volume classification does not beat Lee-Ready: on equal terms its error is ${f(tc.bvc.pooled_mae, 3)} against ${f(tc.lee_ready.pooled_mae, 3)}.`);
    const rp = D.replication, held = Object.values(rp.predictions).filter(p => p.held).length;
    li.push(`<b>The results hold on new data.</b> ${held} of ${Object.keys(rp.predictions).length} predictions fixed in advance came true on ${rp.days.new.length} further days (<a href="replication.html">New days</a>).`);
    $("keys").innerHTML = li.map(x => `<li>${x}</li>`).join("");
    const e = D.citable;
    table("engine", ["Measure", "Value"], [["Mean time per book operation", e.latency_mean_ns + " ns"], ["Median time per book operation", e.latency_p50_ns + " ns"],
      ["Whole pipeline, one ticker", `~${e.end_to_end_msgs_per_s_millions}M messages/s`], ["Time for one full day", `${e.end_to_end_seconds} s for ${f(e.frames, 0)} messages`]]);
    $("scope").textContent = `Data: Nasdaq's own book only, ${TK.join(", ")}, on ${M.days.join(", ")}. The trading day is the unit of evidence, so n = ${nd}. The simulated orders are assumed not to change anyone's behaviour.`;
  },

  replay() {
    const S = D.samples; $("sampled").textContent = `Sampled: ${S.day}, 60-second windows, one frame every 250 ms.`;
    let W, k = 0, timer = null, X;
    const load = () => {
      W = S.replay[$("tk").value][$("win").value]; k = 0; $("t").max = W.frames.length - 1;
      X = Math.max(...W.frames.flatMap(fr => fr.flat().map(l => l[1]))) * 1.05;
      const xs = W.frames.map((_, i) => i * W.step), side = s => W.trades.filter(t => t[3] === s);
      const tr = (s, n, col, sym) => ({ x: side(s).map(t => t[0]), y: side(s).map(t => t[1]), text: side(s).map(t => t[2] + " shares"), name: n, mode: "markers", type: "scatter", marker: { color: col, symbol: sym, size: 8, line: { color: "#161b22", width: 1 } } });
      plot("strip", [{ x: xs, y: W.frames.map(a => a[0][0][0]), name: "Best bid", mode: "lines", line: { color: C.blue, width: 2, shape: "hv" } },
        { x: xs, y: W.frames.map(a => a[1][0][0]), name: "Best ask", mode: "lines", line: { color: C.orange, width: 2, shape: "hv" } },
        tr("B", "Buyer crossed", C.aqua, "triangle-up"), tr("S", "Seller crossed", C.magenta, "triangle-down"), tr("H", "Hidden trade", C.grey, "circle-open")],
        { x: { t: "Seconds into the window" }, y: { t: "Price ($)" }, h: 340 });
      draw();
    };
    const draw = () => {
      const [b, a] = W.frames[k], now = k * W.step, rec = W.trades.filter(t => t[0] <= now && t[0] > now - 1);
      $("t").value = k; $("clock").textContent = hms(W.t0 + now);
      const lab = p => "$" + p.toFixed(2), order = b.map(l => l[0]).reverse().concat(a.map(l => l[0]));
      const near = p => order.reduce((m, q) => Math.abs(q - p) < Math.abs(m - p) ? q : m, order[0]);
      plot("ladder", [
        { type: "bar", orientation: "h", name: "Bids", y: b.map(l => lab(l[0])), x: b.map(l => l[1]), marker: { color: C.blue } },
        { type: "bar", orientation: "h", name: "Asks", y: a.map(l => lab(l[0])), x: a.map(l => l[1]), marker: { color: C.orange } },
        { type: "scatter", mode: "markers", name: "Trades, last second", y: rec.map(t => lab(near(t[1]))), x: rec.map(t => Math.min(t[2], X)), text: rec.map(t => `${t[2]} at $${t[1]}`), marker: { color: "#e6edf3", symbol: "diamond", size: 10, line: { color: "#161b22", width: 1.5 } } }],
        { h: 560, bar: "overlay", x: { t: "Displayed shares", range: [0, X] }, y: { type: "category", categoryorder: "array", categoryarray: order.map(lab) } });
    };
    const stop = () => { clearInterval(timer); timer = null; $("play").textContent = "Play"; };
    $("play").onclick = () => {
      if (timer) return stop();
      if (k >= W.frames.length - 1) k = 0;
      $("play").textContent = "Pause";
      let last = performance.now(), acc = 0;
      timer = setInterval(() => {
        const n = performance.now(); acc += (n - last) / 1000 * +$("spd").value; last = n;
        const s = Math.floor(acc / W.step); if (!s) return;
        acc -= s * W.step; k = Math.min(k + s, W.frames.length - 1); draw(); if (k >= W.frames.length - 1) stop();
      }, 60);
    };
    $("t").oninput = e => { stop(); k = +e.target.value; draw(); };
    pick("tk", TK, () => { stop(); load(); }); pick("win", ["10:00", "15:30"], () => { stop(); load(); }); load();
  },

  heatmap() {
    $("sampled").textContent = `Sampled: ${D.samples.day}, 10:00 to 10:10, one column per second, 15 prices a side.`;
    const go = () => {
      const t = $("tk").value, W = D.samples.heatmap[t], F = W.frames, mids = F.map(a => (a[0][0][0] + a[1][0][0]) / 2);
      const ps = F.flatMap(a => a.flat().map(l => l[0])).sort((x, y) => x - y), lo = ps[Math.floor(ps.length * 0.02)], hi = ps[Math.floor(ps.length * 0.98)];
      const raw = (hi - lo) / 70, step = [0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1].find(s => s >= raw) || 1, n = Math.round((hi - lo) / step) + 1;
      const y = Array.from({ length: n }, (_, i) => +(lo + i * step).toFixed(4)), z = y.map(() => new Array(F.length).fill(null));
      F.forEach((a, j) => a.flat().forEach(([p, q]) => { const i = Math.round((p - lo) / step); if (i >= 0 && i < n) z[i][j] = (z[i][j] || 0) + q; }));
      const xs = F.map((_, i) => i * W.step), T = s => W.trades.filter(r => r[3] === s && r[1] >= lo && r[1] <= hi);
      const tr = (s, name, col, sym) => ({ type: "scatter", mode: "markers", name, x: T(s).map(r => r[0]), y: T(s).map(r => r[1]), text: T(s).map(r => r[2] + " shares"), marker: { color: col, symbol: sym, size: 7, line: { color: "#0b0e13", width: 1 } } });
      plot("heat", [{ type: "heatmap", x: xs, y, z: z.map(r => r.map(v => v ? Math.log10(v) : null)), customdata: z, hovertemplate: "%{x:.0f} s, $%{y:.2f}<br>%{customdata} shares<extra></extra>",
          colorscale: [[0, "#12213a"], [0.35, "#0f4a96"], [0.65, "#338ced"], [1, "#cce3fd"]], zmin: 0.5, zmax: 3.7, colorbar: { title: { text: "Shares" }, tickvals: [1, 2, 3], ticktext: ["10", "100", "1,000"], thickness: 12, outlinewidth: 0 } },
        { type: "scatter", mode: "lines", name: "Mid", x: xs, y: mids, line: { color: "#ffffff", width: 1.5, shape: "hv" } },
        tr("B", "Buyer crossed", C.aqua, "triangle-up"), tr("S", "Seller crossed", C.magenta, "triangle-down"), tr("H", "Hidden trade", C.yellow, "circle-open")],
        { h: 620, x: { t: "Seconds after 10:00:00" }, y: { t: `Price ($), ${step < 1 ? Math.round(step * 100) + "¢" : "$1"} rows` } });
    };
    pick("tk", TK, go); go();
  },

  queue() {
    const go = () => {
      const o = D.samples.orders[$("tk").value][$("oc").value];
      if (!o) { $("story").textContent = "No order met the selection rule."; Plotly.purge($("trace")); return; }
      const p = o.points, x = p.map(r => r[0]), g = { "enter": ["Entered", "circle", "#e6edf3"], "trade ahead": ["Trade ahead of me", "triangle-down", C.orange], "cancel ahead": ["Cancel ahead of me", "square", C.yellow], "behind": ["Change behind me", "line-ns-open", C.grey], "fill": ["My fill", "star", C.aqua] };
      $("story").textContent = `${D.samples.day}: a ${o.side === "B" ? "buy" : "sell"} of 100 at $${o.price.toFixed(2)} entered at ${hms(o.entry)} behind ${f(o.ahead0, 0)} shares. ` +
        (o.end === "F" ? `It was completely filled after ${f(o.end_after, 1)} seconds.` : `It was cancelled unfilled after ${f(o.end_after, 1)} seconds because the best price moved.`);
      const ex = x.concat([o.end_after]);
      plot("trace", [{ x: ex, y: p.map(r => r[2]).concat([p[p.length - 1][2]]), name: "All shares at my price", mode: "lines", line: { color: C.grey, width: 1.5, shape: "hv", dash: "dot" } },
        { x: ex, y: p.map(r => r[1]).concat([p[p.length - 1][1]]), name: "Shares ahead of me", mode: "lines", line: { color: C.blue, width: 2.5, shape: "hv" } },
        ...Object.entries(g).map(([k, [n, s, c]]) => { const q = p.filter(r => r[4] === k); return { x: q.map(r => r[0]), y: q.map(r => r[1]), name: n, mode: "markers", cliponaxis: false, marker: { symbol: s, size: k === "fill" ? 15 : 9, color: c } }; }).filter(t => t.x.length)],
        { h: 420, x: { t: "Seconds since entry" }, y: { t: "Shares", rangemode: "tozero" } });
    };
    const labs = Object.keys(M.cuts.AAPL.ab), pair = () => {
      const t = $("tk").value, R = D.extras.real_makers[t];
      plot("mk", [["Simulated maker", C.blue, "circle", l => M.cuts[t].ab[l].mk_10s], ["Real orders that joined the best price", C.aqua, "diamond", l => R[l].mk_10s]].map(([n, c, m, g]) => { const a = labs.map(g); return { x: labs, y: a.map(o => o.mean == null ? null : o.mean * 100), error_y: err(a, 100), name: n, mode: "lines+markers", line: { color: c, width: 2 }, marker: { symbol: m, size: 9 } }; }), { title: `${t}: value kept 10 s after a fill (¢ per share)`, x: { t: "Shares ahead at entry" } });
    };
    pick("tk", TK, () => { go(); pair(); }); pair(); $("oc").addEventListener("change", go); go();
    const ln = (m, k) => TK.map(t => { const a = labs.map(l => M.cuts[t].ab[l][m]); return { x: labs, y: a.map(o => o.mean == null ? null : o.mean * k), error_y: err(a, k), name: t, mode: "lines+markers", line: { color: TC[t], width: 2 }, marker: { symbol: SYM[t], size: 9 } }; });
    plot("fr", ln("fill_rate", 100), { title: "Orders with any fill (%)", x: { t: "Shares ahead at entry" }, y: { rangemode: "tozero" } });
    plot("wait", ln("median_wait_s", 1), { title: "Median wait to first fill (s)", x: { t: "Shares ahead at entry" }, y: { type: "log" } });
    table("tab", ["Ticker, shares ahead", "Orders/day", "Fill rate", "Median wait (s)", "Spread (¢)", "10 s markout (¢)"], TK.flatMap(t => labs.map(l => { const c = M.cuts[t].ab[l]; return [t + ", " + l, f(c.orders.mean, 0), pct(c.fill_rate.mean || 0, 2), pm(c.median_wait_s, 2), pm(c.capture, 2, 100), pm(c.mk_10s, 2, 100)]; })));
  },

  mm() {
    const go = () => {
      const t = $("tk").value, b = base(t), hz = ["At fill", "1 s", "10 s", "60 s"], ks = ["capture", "mk_1s", "mk_10s", "mk_60s"];
      const sel = [["fifo_join_0", C.aqua, "diamond"], [BASE, C.blue, "circle"], ["fifo_join_1ms", C.orange, "square"]];
      plot("mark", sel.map(([c, col, s]) => { const a = ks.map(k => M.configs[t][c][k]); return { x: hz, y: a.map(o => o.mean * 100), error_y: err(a, 100), name: CFG[c], mode: "lines+markers", line: { color: col, width: 2 }, marker: { symbol: s, size: 9 } }; }),
        { title: `${t}: value kept per share (¢)`, x: { t: "Time after the fill" } });
      const parts = [["Spread earned", b.spread, 1], ["Inventory moves", b.reval, 1], ["Closing cost", b.exit_cost, -1], ["Gross P&L", b.gross, 1], ["Section 31 fee", b.sec31, -1]];
      plot("attr", [{ type: "bar", x: parts.map(p => p[0]), y: parts.map(p => p[1].mean * p[2]), error_y: err(parts.map(p => p[1])), marker: { color: parts.map(p => p[1].mean * p[2] < 0 ? C.orange : C.blue) }, hovertemplate: "%{x}: $%{y:,.0f}<extra></extra>" }], { title: "Dollars per day, gross split into parts" });
      const rb = Object.keys(b.net), a = rb.map(r => b.net_per_share[r]);
      plot("net", [{ x: rb.map(Number).map(x => x * 100), y: a.map(o => o.mean * 100), error_y: err(a, 100), mode: "lines+markers", line: { color: C.blue, width: 2 }, marker: { size: 9 } }], { title: "Net P&L per share (¢) by rebate", x: { t: "Rebate for adding liquidity (¢ per share)" } });
      $("feenote").innerHTML = `Break-even rebate for ${t}: <b>${pm(b.breakeven_rebate, 2, 100)}¢</b> per share, against Nasdaq's standard ${f(100 * D.fees.rates.standard_add_tape_c, 2)}¢ and best tier of ${f(100 * D.fees.rates.top_add, 3)}¢ on these dates. Net figures include the SEC's Section 31 fee on sales and the ${f(100 * D.fees.rates.remove, 2)}¢ fee for the closing trade.`;
      const cs = Object.keys(CFG).reverse(), ca = cs.map(c => M.configs[t][c].gross_per_share);
      plot("cfg", [{ type: "scatter", mode: "markers", y: cs.map(c => CFG[c]), x: ca.map(o => o.mean * 100), error_x: err(ca, 100), marker: { size: 11, symbol: cs.map(c => c.startsWith("fifo") ? "circle" : "diamond-open"), color: cs.map(c => c === BASE ? C.blue : C.grey) } }], { title: `${t}: gross P&L per share (¢), mean ± SE over ${nd} days`, h: 430, x: { zeroline: true } });
      const kk = [["queue", "My turn in the queue"], ["through", "Market traded past me"], ["cross", "New order hit my stale quote"]];
      plot("kinds", [["capture", "At fill", C.blue], ["mk_10s", "After 10 s", C.orange]].map(([m, n, col]) => ({ type: "bar", name: n, x: kk.map(k => `${k[1]}<br>${pct(b.kind[k[0]].share.mean, 0)} of shares`), y: kk.map(k => b.kind[k[0]][m].mean * 100), error_y: err(kk.map(k => b.kind[k[0]][m]), 100), marker: { color: col } })), { title: "Value per share by kind of fill (¢)" });
      const tl = Object.keys(M.cuts[t].tod);
      plot("tod", [["capture", "At fill", C.blue], ["mk_10s", "After 10 s", C.orange]].map(([m, n, col]) => ({ type: "bar", name: n, x: tl, y: tl.map(l => M.cuts[t].tod[l][m].mean * 100), error_y: err(tl.map(l => M.cuts[t].tod[l][m]), 100), marker: { color: col } })), { title: "Value per share by time of day (¢)" });
      table("days", ["Day", "Shares", "Share of displayed volume", "Spread $", "Inventory $", "Closing $", "Gross $", "Section 31 $", "Net $ at standard rebate"], M.days.map(d => { const v = M.by_day[t][d]; return [d, f(v.shares, 0), pct(v.share_of_displayed_volume), f(v.spread, 0), f(v.reval, 0), f(-v.exit_cost, 0), f(v.gross, 0), f(-v.sec31, 0), f(v.net["0.0015"], 0)]; })
        .concat([["<b>Mean ± SE</b>", pm(b.shares, 0), pm(b.share_of_displayed_volume, 1, 100) + "%", pm(b.spread, 0), pm(b.reval, 0), pm(b.exit_cost, 0, -1).replace("± −", "± "), pm(b.gross, 0), pm(b.sec31, 0, -1).replace("± −", "± "), pm(b.net["0.0015"], 0)]]));
      const X = D.extras, sz = Object.keys(X.sizes[t]);
      plot("size", [{ x: sz, y: sz.map(k => X.sizes[t][k].gross_per_share.mean * 100), error_y: err(sz.map(k => X.sizes[t][k].gross_per_share), 100), mode: "lines+markers", line: { color: C.blue, width: 2 }, marker: { size: 9 } }], { title: `${t}: gross P&L per share (¢) by order size`, x: { t: "Order size (shares)", type: "category" } });
      const lb = Object.keys(X.signal[t]["1"]);
      plot("sig", [["1", "Next 1 s", C.blue, "circle"], ["10", "Next 10 s", C.orange, "square"]].map(([h, n, c, m]) => ({ x: lb, y: lb.map(l => X.signal[t][h][l].mean), error_y: err(lb.map(l => X.signal[t][h][l])), name: n, mode: "lines+markers", line: { color: c, width: 2 }, marker: { symbol: m, size: 9 } })), { title: `${t}: mean mid move (¢) by bid share of touch size`, x: { t: "Shares at best bid, % of both sides" } });
      day();
    };
    const RX = D.extras.real_makers;
    for (const [id, k, ti] of [["realcap", "capture", "Spread earned at the fill (¢ per share)"], ["real10", "mk_10s", "Value 10 s after the fill (¢ per share)"]])
      plot(id, [["Real makers, all fills", C.aqua, t => RX[t].all[k]], ["Simulated maker", C.blue, t => base(t)[k]]].map(([n, c, g]) => ({ type: "bar", name: n, x: TK, y: TK.map(t => g(t).mean * 100), error_y: err(TK.map(g), 100), marker: { color: c } })), { title: ti });
    $("realsay").textContent = `In AAPL a real passive fill is worth ${pm(RX.AAPL.all.mk_10s, 2, 100)}¢ per share after ten seconds, and a simulated one ${pm(base("AAPL").mk_10s, 2, 100)}¢. Average real fills are underwater in ${TK.filter(t => RX[t].all.mk_10s.mean < 0).length} of 5 tickers, so the simulated losses are in line with what the feed shows for real traders. Real makers can still profit through rebates, better timing and hedges that this measure cannot see.`;
    const day = () => {
      const p = D.mm_paths.paths[$("tk").value][$("day").value], x = p.sec.map(s => hms(s).slice(0, 5));
      const nt = { nticks: 8, type: "category" };
      plot("inv", [{ x, y: p.pos, mode: "lines", line: { color: C.blue, width: 1.5, shape: "hv" } }], { title: "Shares held (sampled each minute)", x: nt, y: { range: [-550, 550] }, h: 320 });
      plot("pnl", [{ x, y: p.pnl, mode: "lines", line: { color: C.blue, width: 2 } }], { title: "Gross P&L so far, marked to mid ($)", x: nt, h: 320 });
    };
    pick("day", M.days, day, M.days[M.days.length - 1]); pick("tk", TK, go); go();
  },

  ofi() {
    const O = D.ofi, hs = O.horizons_s.map(String), ln = (m, k) => TK.map(t => { const a = hs.map(h => O.tickers[t][h][m]); return { x: hs.map(h => h + " s"), y: a.map(o => o.mean * k), error_y: err(a, k), name: t, mode: "lines+markers", line: { color: TC[t], width: 2 }, marker: { symbol: SYM[t], size: 9 } }; });
    plot("r2", ln("r2", 100), { title: "Same window: % of mid moves explained", x: { t: "Window length" }, y: { range: [0, 100] } });
    plot("oos", ln("pred_r2_oos", 100), { title: "Next window, out of sample: % explained", x: { t: "Window length" }, y: { t: "Note the much smaller scale" } });
    const all = TK.flatMap(t => hs.map(h => O.tickers[t][h].pred_r2_oos.mean)), con = TK.flatMap(t => hs.map(h => O.tickers[t][h].r2.mean));
    $("say").textContent = `Averaged over days, same-window R² runs from ${pct(Math.min(...con), 0)} to ${pct(Math.max(...con), 0)}. For the next window it runs from ${pct(Math.min(...all), 2)} to ${pct(Math.max(...all), 2)}; a negative value means the forecast is worse than assuming no change. Forecasts are fitted on the other days and scored on the day left out.`;
    const go = () => {
      const t = $("tk").value, s = O.scatter_sample[t]; $("sampled").textContent = `Sampled: ${s.day}, 10-second windows, every ${s.every}th one shown.`;
      plot("sc", [{ x: s.ofi, y: s.dmid, mode: "markers", type: "scatter", marker: { color: C.blue, size: 6, opacity: 0.55 } }], { title: `${t}: mid change (¢) against OFI (shares)`, x: { t: "Order flow imbalance (shares)" }, y: { t: "Mid change (¢)" }, h: 440 });
    };
    pick("tk", TK, go); go();
    table("tab", ["Ticker, window", "Slope, same window (¢ per 1,000 shares)", "R² same", "Slope, next window", "R² next, in sample", "R² next, out of sample"], TK.flatMap(t => hs.map(h => { const r = O.tickers[t][h]; return [`${t}, ${h} s`, pm(r.slope, 3, 1000), pm(r.r2, 3), pm(r.pred_slope, 3, 1000), pm(r.pred_r2, 4), pm(r.pred_r2_oos, 4)]; })));
  },

  classify() {
    const Q = D.trade_classification, nm = { lee_ready: "Lee-Ready", always_half: "Always answer 50%", bvc: "BVC" }, ks = Object.keys(nm);
    const bar = (id, key, title) => { const m = Q.targets[key].methods; plot(id, [{ type: "bar", x: ks.map(k => nm[k]), y: ks.map(k => m[k].by_day.mean), error_y: err(ks.map(k => m[k].by_day)), text: ks.map(k => f(m[k].by_day.mean, 3)), textposition: "inside", insidetextanchor: "start", textfont: { color: "#fff" }, marker: { color: C.blue } }], { title: `${title} (${f(Q.targets[key].buckets, 0)} buckets)`, y: { t: "Mean error of the buy share", rangemode: "tozero" } }); };
    bar("all", "all_labelable", "All trades with a known side"); bar("conly", "c_trades_only", "Only trades away from the displayed price");
    const a = Q.targets.all_labelable.methods, cr = Q.targets.all_labelable.bvc_corr_with_truth;
    $("say").textContent = `Each bucket holds 1/50 of a day's volume; the error is the gap between the estimated and true share bought. Pooled, BVC misses by ${f(a.bvc.pooled_mae, 3)}, answering 50% every time misses by ${f(a.always_half.pooled_mae, 3)}, and Lee-Ready misses by ${f(a.lee_ready.pooled_mae, 3)}. BVC does carry information (its correlation with the truth is ${f(Math.min(...Object.values(cr)), 2)} to ${f(Math.max(...Object.values(cr)), 2)} by ticker), but its answers are far too extreme. An earlier write-up said BVC beat Lee-Ready; it had scored the two on different trades.`;
    const A = Q.c_trade_accuracy;
    plot("acc", [["away_from_mid_pct", "Away from the midpoint", C.blue], ["at_midpoint_pct", "At the midpoint", C.orange]].map(([k, n, c]) => ({ type: "bar", name: n, x: TK, y: TK.map(t => A[t][k]), customdata: TK.map(t => k[0] === "a" && k[1] === "w" ? A[t].away_n : A[t].mid_n), hovertemplate: "%{x}: %{y:.1f}% of %{customdata} trades<extra></extra>", marker: { color: c } })), { title: "Lee-Ready accuracy (%), pooled over seven days; 50% is a coin flip", y: { range: [0, 100] }, shapes: [{ type: "line", xref: "paper", x0: 0, x1: 1, y0: 50, y1: 50, line: { color: "#9aa7b5", width: 1, dash: "dot" } }] });
    const o = TK.slice().sort((x, y) => Q.hidden_pct[y] - Q.hidden_pct[x]);
    plot("hid", [{ type: "bar", x: o, y: o.map(t => Q.hidden_pct[t]), text: o.map(t => f(Q.hidden_pct[t], 1) + "%"), textposition: "outside", marker: { color: C.blue } }], { title: "Hidden share of volume (%)", y: { range: [0, 40] }, h: 320 });
  },

  execution() {
    const E = D.execution, S = [["twap", "TWAP, crossing", C.blue], ["ac_1e-06", "AC, 1e-6", C.aqua], ["ac_1e-05", "AC, 1e-5", C.yellow], ["ac_1e-04", "AC, 1e-4", C.magenta], ["passive", "Post, then cross", C.orange]];
    const bars = (id, k, title, list) => plot(id, list.map(([s, n, c]) => ({ type: "bar", name: n, x: TK, y: TK.map(t => E.tickers[t][s][k].mean), error_y: err(TK.map(t => E.tickers[t][s][k])), marker: { color: c } })), { title });
    bars("bps", "bps", `Cost against the arrival mid (bps), mean ± SE over ${E.days.length} days`, S);
    bars("rel", "minus_twap", "Difference from TWAP on the same day (bps)", S.slice(1));
    bars("risk", "sd_within_day", "Spread of outcomes: standard deviation of cost (bps)", S);
    const best = TK.filter(t => E.tickers[t].passive.minus_twap.mean < 0).length;
    $("say").textContent = `Posting first and crossing only what is left costs less than TWAP on average in ${best} of 5 tickers. It fills ${pct(Math.min(...TK.map(t => E.tickers[t].passive.passive_share.mean)), 0)} to ${pct(Math.max(...TK.map(t => E.tickers[t].passive.passive_share.mean)), 0)} of shares passively.`;
    table("tab", ["Ticker (shares)", ...S.map(s => s[1] + " (bps)"), "Post − TWAP", "Filled passively"], TK.map(t => [`${t} (${f(E.parent_shares[t], 0)})`, ...S.map(s => pm(E.tickers[t][s[0]].bps)), pm(E.tickers[t].passive.minus_twap), pm(E.tickers[t].passive.passive_share, 0, 100) + "%"]));
  },

  replication() {
    const R = D.replication, S = R.summary, G = [["original", `Original ${R.days.original.length} days`, C.blue], ["new", `New ${R.days.new.length} days`, C.orange], ["2025-26", `Of which 2025-26 (${R.days["2025-26"].length})`, C.aqua]];
    const n = R.days.new.length, neg = t => S.new[t].gross_bps_base;
    table("pred", ["Prediction", "Needed", "Found", "Held"], Object.values(R.predictions).map(p => [p.text, p.needed, p.count, p.held ? '<span class="ok">✓ yes</span>' : '<span class="no">✗ no</span>']));
    const bars = (m, k = 1, e = 1) => G.map(([g, name, c]) => ({ type: "bar", name, x: TK, y: TK.map(t => S[g][t][m].mean * k), error_y: err(TK.map(t => S[g][t][m]), k), marker: { color: c } }));
    plot("gross", bars("gross_bps_base"), { title: "Gross P&L of the base configuration (basis points of price, ± SE over days)", y: { t: "basis points" } });
    const clear = TK.filter(t => { const m = neg(t).by_month; return m.mean + 2.57 * m.se < 0; });
    $("say").textContent = `Mean gross P&L is negative in ${TK.filter(t => neg(t).mean < 0).length} of 5 tickers on the new days. With the calendar month as the unit (${neg("AAPL").by_month.n_months} months), the 95% interval excludes zero in ${clear.length}: ${clear.join(", ")}.`;
    const ds = R.days.all;
    plot("days", TK.map(t => ({ x: ds, y: ds.map(d => R.by_day[t][d].gross_bps_base), name: t, mode: "markers", marker: { color: TC[t], symbol: SYM[t], size: 9 } })),
      { title: "The same, every day", y: { t: "basis points" }, x: { type: "category", tickangle: -60 }, h: 440 });
    plot("real", bars("real_mk_10s_bps").slice(0, 2), { title: "Real passive fills: value after 10 s (bps)", y: { t: "basis points" } });
    plot("r2", bars("r2_10s").slice(0, 2), { title: "Order flow R², same 10 s window", y: { t: "R²", rangemode: "tozero" } });
    table("tab", ["Ticker (bps)", "Original", "New", "New, by month", "2025-26", "2025-26, by month", "All"], TK.map(t => [t, pm(S.original[t].gross_bps_base), pm(neg(t)), pm(neg(t).by_month), pm(S["2025-26"][t].gross_bps_base), pm(S["2025-26"][t].gross_bps_base.by_month), pm(S.all[t].gross_bps_base)]));
    $("monthnote").textContent = "Several new days fall in one month, so they are not fully independent. The columns by month average each month first and are the safer ones.";
    const N = [["base", "Join, 100 µs (base)"], ["zero", "Join, 0 delay"], ["1ms", "Join, 1 ms"], ["zero_minus_1ms", "0 delay minus 1 ms, same day"], ["filter", "Imbalance filter, 100 µs"], ["touch", "Naive: fill on touch"]];
    table("port", ["Configuration", "Original", "New", "2025-26", "All"], N.map(([k, l]) => [l, ...["original", "new", "2025-26", "all"].map(g => usd(R.portfolio[g][k]))]));
    const I = R.integrity_new;
    $("scope").textContent = `New days: ${R.days.new.join(", ")}. ${R.missing.length ? "Missing: " + R.missing.join(", ") + "." : "None is missing."} Before fees. The book checks found ${f(I.engine_mismatch_msgs + I.orphan_refs + I.duplicate_refs + I.oversize_reductions + I.crossed_msgs_session, 0)} errors in ${f(I.book_messages, 0)} messages. Basis points are used because share splits make cents per share incomparable across years.`;
  },

  checks() {
    const I = D.integrity, T = I.totals;
    if (D.tests) table("tests", ["Suite", "Passed", "Result"], Object.entries(D.tests.suites).map(([k, v]) => [k, f(v.passed, 0) + (v.unit ? " " + v.unit : ""), v.ok ? '<span class="ok">✓ pass</span>' : '<span class="no">✗ fail</span>']).concat((r => r ? [["Zero-size orders leave the real book unchanged (part of the real-data suite)", f(r.passed, 0) + " " + r.unit, r.ok ? '<span class="ok">✓ pass</span>' : '<span class="no">✗ fail</span>']] : [])(D.tests.suites["simulator, real data (C++)"])));
    const z = [["Messages referring to an unknown order", "orphan_refs"], ["Order numbers used twice", "duplicate_refs"], ["Reductions larger than the order (negative size)", "oversize_reductions"], ["Crossed book after a message", "crossed_msgs_session"], ["Locked book after a message", "locked_msgs_session"],
      ["Disagreements between the two independent books", "engine_mismatch_msgs"], ["Timestamps going backwards", "time_backwards"], ["Orders left at the end of the day", "orders_left_at_end"], ["Trading halts in regular hours", "halt_msgs_session"]];
    table("tot", ["Check", "Count", ""], [["Messages replayed", f(T.messages, 0), ""], ["Ticker-days", T.ticker_days, ""], ...z.map(([n, k]) => [n, f(T[k], 0), T[k] ? '<span class="no">✗ look</span>' : '<span class="ok">✓ none</span>']),
      ["Messages after 16:00 (expected: after-hours trading)", f(T.msgs_after_1600, 0), "info"], ["July feature files reproduced byte for byte", `${T.reproduced_features} of ${T.ticker_days}`, T.reproduced_features === T.ticker_days ? '<span class="ok">✓</span>' : '<span class="no">✗</span>'],
      ["July trade files reproduced byte for byte (AMZN 2019-03-27 was cut short in July; rebuilt here)", `${T.reproduced_trades} of ${T.ticker_days}`, T.reproduced_trades === T.ticker_days ? '<span class="ok">✓</span>' : '<span class="no">✗ fixed</span>']]);
    const ds = Object.keys(I.checks);
    plot("front", TK.map(t => ({ x: ds, y: ds.map(d => 100 * I.checks[d][t].exec_front_of_queue / I.checks[d][t].exec_session), name: t, mode: "lines+markers", line: { color: TC[t], width: 2 }, marker: { symbol: SYM[t], size: 9 } })), { title: "Displayed trades that hit the order I had first in line (%)", x: { type: "category" }, y: { range: [95, 100.3], t: "Axis starts at 95%" } });
    const qs = D.queue_skips.shares, qt = D.queue_skips.totals;
    $("skipsay").textContent = `${f(qt.skips, 0)} trades (${pct(qs.skip_rate, 2)}) hit an order that was not first. In ${pct(qs.same_timestamp, 0)} of these the order in front traded at the same timestamp, so it was processed late rather than passed over. ${pct(qs.whole_dollar_of_skips, 0)} happen at whole-dollar prices, which hold ${pct(qs.whole_dollar_of_trades, 1)} of trades. None involve a replaced order.` + (D.queue_skips.new_days ? ` On the ${D.replication.days.new.length} new days ${pct(D.queue_skips.new_days.shares.skip_rate, 2)} of trades skip, ${pct(D.queue_skips.new_days.shares.whole_dollar_of_skips, 0)} of them at whole-dollar prices.` : "");
    table("files", ["Day", "File", "Bytes, uncompressed", "Messages in file", "Truncated"], Object.entries(I.files).map(([d, v]) => [d, v.path, f(v.uncompressed_bytes, 0), f(v.frames, 0), v.truncated ? "yes" : "no"]));
    table("status", ["Number", "Status"], D.citable.status.map(s => [s.item, s.status]));
  }
};
try { P[document.body.dataset.page](); } catch (e) { $("err").textContent = "This page failed to draw: " + e.message; $("err").classList.add("show"); throw e; }
