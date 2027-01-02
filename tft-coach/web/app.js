{
const $ = i => document.getElementById(i), esc = s => String(s).replace(/[&<>"']/g, c => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c]));
const COST = { 1: "#a9b9bb", 2: "#3fc46b", 3: "#4aa3ff", 4: "#d966ff", 5: "#ffb52e", 7: "#ff5d73" }, W = 100, H = 86.6, base = new URL(".", document.baseURI).href;
const store = { get(k, d) { try { return JSON.parse(localStorage.getItem("tft-" + k)) ?? d; } catch { return d; } }, set(k, v) { try { localStorage.setItem("tft-" + k, JSON.stringify(v)); } catch { } } };
let info;

// ---------------------------------------------------------------- engine access
const pool = []; let local;
function spawn() {
  const w = new Worker(new URL("worker.js", base)), wait = new Map(); let n = 0;
  w.onmessage = e => { const p = wait.get(e.data.id); wait.delete(e.data.id); e.data.e ? p[1](new Error(e.data.e)) : p[0](e.data.r); };
  w.onerror = e => { for (const p of wait.values()) p[1](new Error(e.message || "worker")); wait.clear(); };
  return (f, a) => new Promise((ok, no) => { wait.set(++n, [ok, no]); w.postMessage({ id: n, f, a, base }); });
}
async function boot() {
  try { const first = spawn(); info = await Promise.race([first("init"), new Promise((_, no) => setTimeout(() => no(new Error("slow")), 25000))]); pool.push(first); const extra = Math.min(5, (navigator.hardwareConcurrency || 2) - 1); for (let i = 0; i < extra; i++) { const w = spawn(); w("init").then(() => pool.push(w)).catch(() => { }); } }
  catch { await new Promise((ok, no) => { const s = document.createElement("script"); s.src = "worker.js"; s.onload = ok; s.onerror = no; document.head.append(s); }); local = makeEngine(base); info = await local("init"); pool.push(async (f, a) => { await new Promise(r => setTimeout(r)); return local(f, a); }); }
}

// ---------------------------------------------------------------- board drawing
const xy = c => { const r = Math.floor(c / 7), k = c % 7; return [70 + k * W + (r & 1 ? W / 2 : 0), 640 - r * H]; };
const hexp = (x, y, r) => [0, 1, 2, 3, 4, 5].map(i => { const a = Math.PI / 180 * (60 * i - 90); return (x + r * Math.cos(a)).toFixed(1) + "," + (y + r * Math.sin(a)).toFixed(1); }).join(" ");
const grid = n => Array.from({ length: n }, (_, c) => { const [x, y] = xy(c); return `<polygon points="${hexp(x, y, 55)}" fill="${c < 28 ? "#0f4049" : "#3a2a2b"}" stroke="#051a1f" stroke-width="3"/>`; }).join("");
const short = n => { n = n.replace(/ \(.*/, "").replace(" & Willump", ""); return n.length > 9 ? n.split(" ")[0].slice(0, 9) : n; };
function token(u, us) {
  const q = u && info.units[u[0]], n = q ? q[0] : "ตัวเสริม", col = q ? COST[q[1]] : "#889", its = u ? u.slice(3, 6).filter(x => x >= 0) : [];
  return `<polygon points="${hexp(0, 0, 42)}" fill="${us ? "#14665c" : "#7c3322"}" stroke="${col}" stroke-width="6"/><text y="3" font-size="17" font-weight="600">${esc(short(n))}</text><text y="21" font-size="15" style="fill:#ffd166">${"★".repeat(u ? u[1] : 0)}</text>${its.map((k, i) => `<rect x="${-22 + i * 16}" y="29" width="13" height="13" rx="3" fill="#ffd166" stroke="#051a1f" stroke-width="2"><title>${esc(info.items[k][0])}</title></rect>`).join("")}`;
}
const still = (team, label) => `<svg viewBox="5 325 780 380" role="img" aria-label="${label}">${grid(28)}${team.map(u => { const [x, y] = xy(u[2]); return `<g transform="translate(${x} ${y})">${token(u, 1)}</g>`; }).join("")}</svg>`;
const chip = (u, s) => info.units[u] ? `<span class="chip" style="border-color:${COST[info.units[u][1]]}">${esc(info.units[u][0])}${s > 0 ? " " + "★".repeat(s) : ""}</span>` : "";
function traits(units) {
  const c = {}, seen = new Map; for (const u of units) seen.set(u[0], Math.max(seen.get(u[0]) || 0, u[1]));
  for (const [u, s] of seen) for (const t of info.units[u][4]) c[t] = (c[t] || 0) + (info.traits[t][2] ? s : 1);
  const on = Object.entries(c).filter(([t, n]) => !info.traits[t][3] && n >= Math.max(2, info.traits[t][1][0])).sort((a, b) => b[1] - a[1]);
  return on.length ? on.map(([t, n]) => `<span><b>${n}</b> ${esc(info.traits[t][0])}</span>`).join("") : "<span>ยังไม่มี</span>";
}
const TIER = ["#b9c6cf", "#ffd166", "#e79bff"], TIERN = ["เงิน", "ทอง", "ปริซึม"], FORM = ["ตัวทำดาเมจอยู่มุมซ้าย", "ตัวทำดาเมจอยู่มุมขวา", "ตัวทำดาเมจอยู่กลางแถวหลัง", "วางกระจายทั้งกระดาน", "ขยับแนวหลังขึ้นหนึ่งแถว", "ตั้งแนวรับถอยหลัง"], MIX = ["เน้นดาเมจ แบ่งให้เลือด", "ดาเมจก่อน", "เลือดก่อน", "เงินก่อน ที่เหลือลงดาเมจ", "เงินก่อน ที่เหลือลงเลือด"], ROW = ["แถวหลังสุด", "แถวที่ 2 จากหลัง", "แถวที่ 2 จากหน้า", "แถวหน้าสุด"];
const EVENT = ["ออกเมนต์ไล่ระดับจากเงินถึงปริซึม", "อัปเลเวลถูกลง", "ออกเมนต์ทองทั้งสามรอบ", "เปลี่ยนตัวเลือกออกเมนต์ได้เพิ่ม", "เริ่มพร้อมไอเทมสำเร็จ 1 ชิ้น", "เริ่มพร้อมชิ้นส่วน 2 ชิ้น", "ได้เงินเพิ่มทุกช่วง", "ออกเมนต์แรกเป็นทอง", "ได้ชิ้นส่วนเพิ่มเป็นของขวัญ", "ได้ไอเทมสำเร็จ 2 ชิ้นตอน 4-1", "สุ่มร้านฟรีทุกช่วง", "รอบมอนสเตอร์ให้เงินเพิ่ม", "เริ่มด้วยตัว 2 เหรียญ", "เริ่มด้วยตัว 3 เหรียญ", "เริ่มด้วยตัว 2 ดาว", "ได้ของชุดใหญ่ตอนเลือดเหลือน้อย", "เริ่มพร้อมตรากลุ่ม 3 ชิ้น", "ออกเมนต์แรกเป็นปริซึม", "ออกเมนต์ปริซึมทั้งสามรอบ", "เริ่มพร้อมตัว 5 เหรียญ", "ได้ไอเทมเรืองแสงตอน 4-1", "ออกเมนต์ปริซึมทั้งสามรอบและตัวเพิ่ม", "ได้ตัวแรกเพิ่มทุก 2 รอบ", "ออกเมนต์สุดท้ายเป็นทอง", "ออกเมนต์สุดท้ายเป็นปริซึม"];
const aug = k => info.augments[k] ? `<span class="chip" style="border-color:${TIER[info.augments[k][1]]}" title="${esc(info.augments[k][2])}">${esc(info.augments[k][0])}</span>` : "", item = k => info.items[k] ? `<span class="chip" style="border-color:#ffd166">${esc(info.items[k][0])}</span>` : "";
// What a seat aims for: a trait, or a comp real players use (META0 + its place in info.comps).
const META0 = 1000, comp = t => t >= META0 ? info.comps[t - META0] : null, known = t => !!(t >= META0 ? comp(t) : info.traits[t]);
const tname = t => known(t) ? esc(t >= META0 ? comp(t).label : info.traits[t][0]) : "ยังไม่เลือก", tkind = t => known(t) ? `<small class="tag${t >= META0 ? " real" : ""}">${t >= META0 ? "ทีม meta" : "เน้นคุณสมบัติ"}</small>` : "", target = t => `<b>${tname(t)}</b> ${tkind(t)}`;
const pace = c => c.hold ? `สุ่มค้างที่เลเวล ${c.hold}` : "เร่งเลเวล";
function labelComps() {          // two comps may share a name: tell them apart by a champion only one of them has
  for (const c of info.comps ??= []) { const o = info.comps.find(x => x !== c && x.name === c.name), d = o && c.units.find(u => !o.units.includes(u)), m = o && o.units.find(u => !c.units.includes(u)); c.label = c.name + (d != null ? ` (มี ${info.units[d][0]})` : m != null ? ` (ไม่มี ${info.units[m][0]})` : ""); }
}
const nums = L => `<div class="nums">${L.map(([a, b]) => `<div><span>${a}</span><b class="n">${b}</b></div>`).join("")}</div>`;

// ---------------------------------------------------------------- tab 1: watch
let G, cur = 0, fr = 0, play = true, fast = false, F = null, els = [], flip = false, hold = 0;
async function newGame(seed, avoid) {       // avoid: what the winners of the last few games watched were playing
  $("wnew").disabled = true; $("wnew").textContent = "กำลังเล่น…"; const g = await pool[0]("game", { seed, avoid }), hero = g.places.indexOf(1), rounds = new Map; let augs = [];
  for (const [s, st, rd, a, u, star, gold, lv, hp, xp, streak, goal] of g.log) { if (s !== hero) continue; const k = st + "-" + rd; let r = rounds.get(k); if (!r) rounds.set(k, r = { r: k, gold, lv, hp, a: [] }); r.goal = goal; if (a === 7) augs = [...augs, u]; r.augs = augs; if (a) r.a.push([a, u, star]); else { r.end = gold; r.lv2 = lv; } }
  const fights = []; for (let k = 0; k < g.fights; k++) fights.push(await pool[0]("fight", { k }));
  G = [...rounds.values()]; G.hero = hero; G.event = g.event; G.forEach((r, i) => { r.f = fights.find(f => f.stage + "-" + f.round === r.r && (f.i === hero || (f.j === hero && !f.ghost))); r.hp2 = G[i + 1] ? G[i + 1].hp : r.hp; if (r.f) r.win = r.f.winner < 0 ? -1 : +((r.f.i === hero) === (r.f.winner === 0)); });
  $("time").innerHTML = G.map(r => `<button class="${r.f ? (r.win === 1 ? "w" : "l") : ""}" aria-label="รอบ ${r.r} ${r.f ? ["แพ้", "ชนะ"][r.win] || "เสมอ" : "ไม่มีไฟต์กับผู้เล่น"} เลือด ${r.hp}"><u style="height:${Math.max(2, .78 * r.hp)}px"></u>${r.r}</button>`).join(""); [...$("time").children].forEach((b, i) => b.onclick = () => go(i));
  const s = G.findIndex(r => r.r === "4-1" && r.f); go(s < 0 ? nextFight(0) : s); $("wnew").disabled = false; $("wnew").textContent = "ให้ AI เล่นเกมใหม่"; store.set("game", { seed, avoid });
  const last = G[G.length - 1].goal; if (known(last)) store.set("seen", [last, ...seen().filter(t => t !== last)].slice(0, 5));
}
const seen = () => store.get("seen", []).filter(known);
const mirror = c => flip && c >= 0 ? 55 - c : c;
function setup() {
  const r = G[cur]; F = r.f || null; fr = 0; hold = 0; let h = grid(56) + '<g id="fx"></g>';
  if (F) { flip = F.j === G.hero && F.i !== G.hero; const side = i => i < F.n[0] ? 0 : i < F.n[0] + F.n[1] ? 1 : -1; for (let i = 0; i < F.N; i++) { const s = side(i), u = s === 0 ? F.teams[0][i] : s === 1 ? F.teams[1][i - F.n[0]] : null, us = s < 0 ? true : (s === 0) !== flip; h += `<g class="u" style="opacity:0">${token(u, us)}<g class="sh" opacity="0"><polygon points="${hexp(0, 0, 49)}" fill="none" stroke="#fff" stroke-width="3" stroke-dasharray="6 5"/></g><rect x="-34" y="-52" width="68" height="9" rx="3" fill="#031114"/><rect class="bar hp" x="-33" y="-51" width="66" height="7" rx="2" fill="${us ? "#4fe0c6" : "#ff7a59"}"/><rect x="-34" y="-42" width="68" height="5" rx="2" fill="#031114"/><rect class="bar mp" x="-33" y="-41" width="0" height="3" fill="#69b7ff"/><text class="sp" y="-60" font-size="17" font-weight="600" style="fill:#ffd166" opacity="0">${u ? esc(info.units[u[0]][3]) : ""}</text></g>`; } }
  else h += `<text x="400" y="345" font-size="28">${r.a.some(x => x[0] === 9) ? "รอบวงล้อ เลือกตัวละครพร้อมไอเทม 1 ตัว" : "รอบมอนสเตอร์ รับของและเงินอย่างเดียว"}</text>`;
  $("bd").innerHTML = h; els = [...$("bd").querySelectorAll(".u")]; $("seek").max = F ? F.T - 1 : 0; $("thn").textContent = F ? "ผู้เล่น " + ((flip ? F.i : F.j) + 1) : ""; $("usn").textContent = "AI ผู้เล่น " + (G.hero + 1); draw(); side();
}
function draw() {
  if (!F) { $("res").textContent = ""; return; } const { f, N } = F, o = fr * N * 8, p = Math.max(0, fr - 1) * N * 8, fx = [];
  for (let i = 0; i < N; i++) {
    const k = o + i * 8, c = mirror(f[k]), e = els[i]; if (f[k] < 0) { e.style.opacity = 0; continue; } const [x, y] = xy(c); e.style.opacity = 1; e.style.transform = `translate(${x}px,${y}px)`;
    e.querySelector(".hp").setAttribute("width", 66 * Math.min(1, f[k + 1])); e.querySelector(".mp").setAttribute("width", 66 * Math.min(1, f[k + 2])); e.querySelector(".sh").setAttribute("opacity", f[k + 5] ? .9 : 0);
    const sp = e.querySelector(".sp"); sp.setAttribute("opacity", f[k + 3] ? 1 : 0); sp.style.textAnchor = x < 180 ? "start" : x > 620 ? "end" : "middle"; sp.setAttribute("x", x < 180 ? -36 : x > 620 ? 36 : 0); e.querySelector("polygon").setAttribute("fill-opacity", f[k + 6] ? .35 : 1);
    const t = f[k + 4]; if (t >= 0 && (f[k + 7] !== f[p + i * 8 + 7] || f[k + 3]) && f[o + t * 8] >= 0) { const [X, Y] = xy(mirror(f[o + t * 8])); fx.push(`<line x1="${x}" y1="${y}" x2="${X}" y2="${Y}" stroke="${f[k + 3] ? "#ffd166" : "#fff"}" stroke-width="${f[k + 3] ? 7 : 3}" stroke-opacity="${f[k + 3] ? .75 : .5}" stroke-linecap="round"/>`); }
  }
  $("fx").innerHTML = fx.join(""); $("seek").value = fr; $("res").textContent = fr >= F.T - 1 ? (G[cur].win === 1 ? "ชนะ" : G[cur].win === 0 ? "แพ้" : "เสมอ") : Math.floor(fr * .2) + " วินาที";
}
function steps(a) {       // [action, champion, star] with star > 10 meaning an upgrade just happened
  const L = []; for (const [k, u, s] of a) { const q = L[L.length - 1]; if (k < 3 && q && q.k === k) { q.n++; q.s = s; } else if (k === 3 && q && q.k === 3 && q.u === u && q.s < 10) { q.n++; q.s = s; } else L.push({ k, u, s, n: 1 }); }
  const more = { 5: x => `<li class="up"><i>ทำไอเทม</i>${item(x.u)}</li>`, 6: x => `<li><i>ใส่ให้</i>${chip(x.u, x.s)}</li>`, 7: x => `<li class="up"><i>ออกเมนต์</i>${aug(x.u)}</li>`, 8: () => `<li><i>ออกเมนต์</i>ขอเปลี่ยนตัวเลือก</li>`, 9: x => `<li class="up"><i>วงล้อ</i>${x.u >= 0 ? chip(x.u) : ""} ${x.s >= 0 ? item(x.s) : ""}</li>`, 10: x => `<li><i>จัดแถว</i>${FORM[x.u]}</li>`, 11: () => `<li><i>ล็อกร้าน</i>เก็บร้านนี้ไว้รอบหน้า</li>`, 12: x => `<li><i>ถอดไอเทม</i>${chip(x.u, x.s)}</li>`, 13: x => `<li><i>หลอมไอเทม</i>${chip(x.u, x.s)}</li>`, 14: x => `<li class="up"><i>เลือกของ</i>${item(x.u)}</li>`, 15: x => `<li><i>ปรับเสียง</i>${MIX[x.u]}</li>`, 16: x => `<li class="${x.u ? "" : "up"}"><i>True Damage</i>${x.u ? "เก็บแต้มต่อ" : "ขึ้นเงิน"}<em>${x.s} Bling</em></li>`, 17: x => `<li class="up"><i>คัมภีร์</i>${x.u === 2 ? "สัตว์ร้าย" : "คำอธิษฐาน"}</li>`, 20: x => `<li><i>ย้ายตำแหน่ง</i>${chip(x.u)} ไป${ROW[x.s / 7 | 0]} ช่องที่ ${x.s % 7 + 1} จากซ้าย</li>` };
  return L.length ? L.map(x => more[x.k] ? more[x.k](x) : x.k === 1 ? `<li><i>สุ่มร้าน</i>${x.n} ครั้ง<em>−${x.n * 2} เหรียญ</em></li>` : x.k === 2 ? `<li><i>ซื้อเลเวล</i>${x.n} ครั้ง<em>เลเวล ${x.s}</em></li>` : x.k === 3 ? `<li class="${x.s > 10 ? "up" : ""}"><i>ซื้อ</i>${chip(x.u)}${x.n > 1 ? " " + x.n + " ใบ" : ""}<em>${x.s > 10 ? "รวมเป็น " + "★".repeat(x.s - 10) : ""}</em></li>` : x.k === 4 ? `<li><i>ขาย</i>${chip(x.u, x.s)}</li>` : "").join("") || "<li>ไม่ซื้ออะไร เก็บเงินไว้</li>" : "<li>ไม่ซื้ออะไร เก็บเงินไว้</li>";
}
function side() {
  const r = G[cur]; $("rt").textContent = "รอบ " + r.r; $("wn").innerHTML = nums([["เงินเริ่มรอบ", r.gold], ["เงินที่เก็บไว้", r.end ?? r.gold], ["เลเวล", r.lv2 && r.lv2 !== r.lv ? r.lv + " → " + r.lv2 : r.lv], ["เลือด", r.hp2 !== r.hp ? r.hp + " → " + Math.max(0, r.hp2) : r.hp]]); $("acts").innerHTML = steps(r.a); $("plan").innerHTML = `<div class="row"><span>ทีมที่ตั้งใจเล่น</span>${target(r.goal)}</div><div class="row"><span>ออกเมนต์</span>${r.augs.map(aug).join("") || "ยังไม่ได้เลือก"}</div><p class="note">เหตุการณ์ของเกมนี้: ${EVENT[G.event]}</p>`;
  $("tr").innerHTML = F ? traits(F.teams[flip ? 1 : 0]) : "<span>ดูได้ในรอบต่อสู้</span>"; [...$("time").children].forEach((b, i) => b.setAttribute("aria-pressed", i === cur)); const b = $("time").children[cur], t = $("time"); if (b) t.scrollLeft = b.offsetLeft - t.offsetLeft - t.clientWidth / 2 + 22;
}
const go = i => { cur = Math.max(0, Math.min(G.length - 1, i)); setup(); }, nextFight = i => { const k = G.findIndex((r, j) => j > i && r.f); return k < 0 ? G.length - 1 : k; };
function loop() { setTimeout(() => { if (play && G && !$("watch").hidden) { if (F && fr < F.T - 1) { fr++; draw(); } else if (++hold > 9 && cur < G.length - 1) go(nextFight(cur)); } loop(); }, fast ? 90 : 200); }
const setPlay = v => { play = v; $("play").textContent = v ? "หยุด" : "เล่น"; };
$("play").onclick = () => { setPlay(!play); if (play && F && fr >= F.T - 1) fr = 0; }; $("prev").onclick = () => go(cur - 1); $("next").onclick = () => go(cur + 1); $("spd").onclick = () => { fast = !fast; $("spd").setAttribute("aria-pressed", fast); };
$("seek").oninput = e => { fr = +e.target.value; setPlay(false); draw(); }; $("wnew").onclick = () => newGame(1 + Math.floor(Math.random() * 1e6), seen());

// ---------------------------------------------------------------- plans and their evaluation
const NEED = [0, 2, 2, 6, 10, 20, 36, 60, 68, 68, 9999];
function plansFor(level, xp, gold, need = NEED[level]) {
  const cost = 4 * Math.ceil((need - xp) / 4), P = [{ name: "เก็บเงิน ไม่สุ่ม ไม่อัปเลเวล" }]; if (level < 10 && cost <= gold) P.push({ name: "อัปเป็นเลเวล " + (level + 1), level: level + 1 });
  for (const f of [50, 30, 10, 0]) if (gold - 2 >= f + (f ? 4 : 0)) P.push({ name: f ? `สุ่มร้านจนเหลือ ${f} เหรียญ` : "สุ่มร้านจนหมดเงิน", floor: f });
  if (level < 10 && cost + 10 <= gold) { const k = gold - cost > 20; P.push({ name: `อัปเป็นเลเวล ${level + 1} แล้วสุ่มจน${k ? "เหลือ 10 เหรียญ" : "หมดเงิน"}`, level: level + 1, floor: k ? 10 : 0 }); } return P;
}
// What the player can choose: spend plans, one of the offered augments, or a team to aim for (two real comps and two traits).
async function optionsFor(run, type, seat, st) {
  if (type === "aug") return st.phase === 1 ? st.offer.filter(x => x >= 0).map((x, i) => ({ name: info.augments[x][0], text: info.augments[x][2], force: [40 + i], free: 1 })) : [];
  if (type === "team") {
    const all = (await run("goals", { t: 0, seat })).map(x => x[0]), P = [], used = new Set, have = new Set(st.units.map(u => u[0])), main = t => t < 1000 ? t : info.comps[t - 1000].main;
    for (const real of [true, false]) for (const t of all) if (t >= 1000 === real && !used.has(main(t)) && P.filter(p => p.goal >= 1000 === real).length < 2) {
      used.add(main(t)); const c = info.comps[t - 1000], U = c ? c.units : info.units.map((_, u) => u).filter(u => info.units[u][4].includes(t) && info.units[u][1] <= 5), got = U.filter(u => have.has(u)), nm = L => L.map(u => info.units[u][0]).join(", ");
      P.push({ name: "เล่น " + (c ? c.label || c.name : info.traits[t][0]), text: (c ? `ทีม meta ${c.hold ? `สุ่มค้างที่เลเวล ${c.hold} หาตัวหลัก 3 ดาว` : "เร่งเลเวลไปหาตัวแพง"}\nตัวหลักคือ ${nm(c.units.slice(0, 3))}` : `เน้นคุณสมบัติ ใช้ตัวไหนก็ได้ที่เป็น ${info.traits[t][0]} เช่น ${nm(U.slice(0, 5))}`) + (got.length ? `\nตอนนี้มีแล้ว ${got.length} ตัว คือ ${nm(got)}` : "\nตอนนี้ยังไม่มีตัวในทีมนี้"), goal: t, free: 1 });
    }
    return P;
  }
  return st.phase ? [] : plansFor(st.level, st.xp, st.gold, st.need);
}
let job = 0, enough = false;
// Every option is played on the same seeds, so they are compared game by game. At each look, options clearly behind the leader are dropped and
// only the close ones play on. LIMIT (by number of options) keeps the chance of ever dropping the truly best one under 5% over all five looks.
const LOOKS = [40, 60, 80, 100, 120], FULL = 120, LIMIT = [0, 0, 2.1, 2.3, 2.5, 2.6, 2.65, 2.7], limit = (k, n) => (LIMIT[k] || 2.9) * (FULL / n) ** .1;
const avg = L => L.reduce((a, b) => a + b, 0) / L.length, shared = L => { const o = []; for (let i = 0; i < FULL; i++) if (L.every(r => r[i] > 0)) o.push(i); return o; };
function versus(a, b) { const ix = shared([a, b]), d = ix.map(i => a[i] - b[i]), m = avg(d); return { ix, gap: m, se: Math.sqrt(avg(d.map(x => (x - m) ** 2)) / Math.max(1, d.length - 1)) }; }
function leader(R, live) { const ix = shared(live.map(k => R[k])), m = live.map(k => avg(ix.map(i => R[k][i]))); return { n: ix.length, k: live[m.indexOf(Math.min(...m))] }; }
async function evaluate(args, plans, seat, onUpdate) {
  const me = ++job, R = plans.map(() => []), ready = new Map; let live = plans.map((_, k) => k), from = 0; enough = false; const give = () => onUpdate(summarize(R, live, ""), R.reduce((a, r) => a + r.filter(x => x > 0).length, 0));
  for (const to of LOOKS) {
    const tasks = []; for (let s = from; s < to; s += 2) for (const k of live) tasks.push([k, s]);
    const stop = () => me !== job || (enough && from >= LOOKS[0]);
    await Promise.all([...pool].map(async w => {
      if (!ready.has(w)) { const n = await w("tables", args); if (!n) throw new Error("no table"); ready.set(w, n); }
      while (tasks.length && !stop()) { const [k, s] = tasks.shift(), p = plans[k], seeds = [1000 + s, 1001 + s], r = await w("rollouts", { seat, seeds, ts: seeds.map(x => x % ready.get(w)), level: p.level, floor: p.floor, goal: p.goal, force: p.force, free: p.free }); if (me !== job) return; r.forEach((v, i) => R[k][s + i] = v); give(); }
    }));
    if (me !== job) return null; if (enough && from >= LOOKS[0]) return summarize(R, live, "asked");
    const b = leader(R, live).k; live = live.filter(k => { if (k === b) return true; const v = versus(R[k], R[b]); return v.gap <= limit(plans.length, to) * v.se; }); from = to; if (live.length === 1) break;
    if (to < FULL && live.every(k => { const v = versus(R[k], R[b]); return k === b || v.gap * Math.sqrt(FULL / to) < v.se; })) return summarize(R, live, "even"); give();       // too close for the remaining games to separate
  }
  return summarize(R, live, live.length === 1 ? "clear" : "full");
}
// Options that stopped early are placed by how far behind the leader they were in the games both played.
function summarize(R, live, end) {
  const { n, k: best } = leader(R, live); if (n < 8) return null; const ix = shared([R[best]]), place = avg(ix.map(i => R[best][i])), t4 = (r, L) => avg(L.map(i => +(r[i] <= 4)));
  const S = R.map((r, k) => { const v = versus(r, R[best]), q = k === best ? 0 : v.gap; return { k, place: Math.max(1, Math.min(8, place + q)), top4: Math.max(0, Math.min(1, t4(R[best], ix) + t4(r, v.ix) - t4(R[best], v.ix))), gap: q, tie: live.includes(k), best: k === best, n: r.filter(x => x > 0).length }; });
  return Object.assign(S, { end, n, games: S.reduce((a, x) => a + x.n, 0), ready: n >= LOOKS[0] });
}
function showResult(el, plans, S, pick, played = 0) {
  if (!S) { el.innerHTML = `<p class="wait">กำลังลองเล่นต่อจนจบเกม ${played ? `ได้แล้ว ${played} เกม ` : ""}อีกสักครู่จะเห็นผลช่วงแรก…</p>`; return; } const o = [...S].sort((a, b) => b.tie - a.tie || a.place - b.place), even = S.end && o.filter(s => s.tie).length > 1;
  const tag = s => s.best ? (!S.end ? "นำอยู่" : even ? "ตัวเลขดีที่สุด แต่ยังสูสี" : "ดีที่สุด") : !s.tie ? "แพ้ชัด" : S.end ? "สูสีกับข้อที่ดีที่สุด" : "";
  el.innerHTML = o.map(s => `<div class="opt${s.tie ? " ok" : ""}${pick === s.k ? " me" : ""}"><div><b>${esc(plans[s.k].name)}</b>${plans[s.k].text ? `<div class="note">${esc(plans[s.k].text)}</div>` : ""}</div>${pick === s.k || tag(s) ? `<div>${pick === s.k ? "<small>คุณเลือกข้อนี้</small>" : ""}<small class="how">${tag(s)}</small></div>` : ""}<div class="meter"><i style="width:${(8 - s.place) / 7 * 100}%"></i></div><span><b class="n">${s.place.toFixed(2)}</b> ติด 4 อันดับแรก ${Math.round(s.top4 * 100)}% <span class="note">จาก ${s.n} เกม</span></span></div>`).join("") +
    `<p class="note">ตัวเลขใหญ่คืออันดับเฉลี่ยตอนจบ ยิ่งน้อยยิ่งดี ${!S.end ? `ลองไปแล้ว ${S.games} เกม ${S.ready ? "ทางที่แพ้ชัดหยุดลองแล้ว กำลังเทียบทางที่ยังสูสี" : "ผลช่วงแรกยังเปลี่ยนได้"}` : `ใช้ทั้งหมด ${S.games} เกม ${S.end === "clear" ? (S.games < FULL * S.length ? `จากที่เตรียมไว้ ${FULL * S.length} เกม หยุดก่อนเพราะเห็นชัดแล้ว` : "") : S.end === "even" ? "หยุดก่อนครบ เพราะทางที่เหลือสูสีกันมากจนลองต่อก็ไม่น่าแยกออก" : S.end === "moved" ? "หยุดกลางทางเพราะครูไปตอบเรื่องอื่น" : S.end === "asked" ? "หยุดตามที่คุณกด ทางที่ยังสูสีอาจสลับอันดับกันได้ถ้าลองต่อ" : `ลองทางที่สูสีครบทางละ ${FULL} เกมแล้ว`}`}</p>${!S.end && S.ready ? '<button data-enough="1">พอแล้ว สรุปเลย</button>' : ""}`;
}
document.addEventListener("click", e => { if (e.target.dataset?.enough) { enough = true; e.target.disabled = true; e.target.textContent = "กำลังสรุป…"; } });
const tell = t => $("live").textContent = t, calm = matchMedia("(prefers-reduced-motion:reduce)").matches, reveal = (el, block) => { el.focus({ preventScroll: true }); el.scrollIntoView({ block, behavior: calm ? "auto" : "smooth" }); };
const stateView = (s, team) => still(team, "กระดานของคุณ") + nums([["เงิน", s.gold], ["เลเวล", s.level + ` <small>${s.level > 9 ? "สูงสุด" : s.xp + "/" + s.need}</small>`], ["เลือด", s.hp], [s.streak < 0 ? "แพ้ติดกัน" : "ชนะติดกัน", Math.abs(s.streak)]]) +
  `<div class="row"><span>ทีมที่ตั้งใจเล่น</span>${target(s.goal)}</div>${s.augs.length ? `<div class="row"><span>ออกเมนต์ที่มี</span>${s.augs.map(aug).join("")}</div>` : ""}<h3>ร้านค้า</h3><div class="row">${s.shop.map(u => u < 0 ? "<span class='chip'>ว่าง</span>" : chip(u) + "").join("")}</div><h3>ม้านั่งสำรอง</h3><div class="row">${s.units.filter(u => !u[2]).map(u => chip(u[0], u[1])).join("") || "ว่าง"}</div>${s.inv.length ? `<h3>ของที่ยังไม่ได้ใช้</h3><div class="row">${s.inv.map(i => `<span class="chip">${esc(info.items[i][0])}</span>`).join("")}</div>` : ""}<h3>คุณสมบัติที่ทำงานอยู่</h3><div class="tr">${traits(s.units.filter(u => u[2]))}</div>`;

// ---------------------------------------------------------------- tab 2: practice
const SPOTS = [[2, 5], [3, 1], [3, 3], [3, 5], [4, 1], [4, 3], [4, 5], [5, 1], [5, 5], [2, 1, "aug"], [3, 2, "aug"], [4, 2, "aug"], [3, 1, "team"], [4, 1, "team"]]; let Q = null, bank = []; const score = store.get("score", { n: 0, good: 0, loss: 0 });
const showScore = () => $("score").textContent = score.n ? `ทำแล้ว ${score.n} ข้อ เลือกได้ดี ${score.good} ข้อ เสียอันดับเฉลี่ยข้อละ ${(score.loss / score.n).toFixed(2)}` : "เลือกทางที่คิดว่าจะจบอันดับดีที่สุด แล้วครูจะลองเล่นต่อจนจบเกมให้ดู";
async function question() {
  settle?.(); job++; $("qnew").disabled = true; $("qres").innerHTML = ""; $("qai").innerHTML = ""; $("qopts").innerHTML = `<p class="wait">กำลังหาสถานการณ์…</p>`;
  const load = async (args, seat, type) => {
    if (!await pool[0]("tables", args)) return false; let st;
    for (const s of seat == null ? [0, 1, 2, 3, 4, 5, 6, 7].sort(() => Math.random() - .5) : [seat]) { const x = await pool[0]("state", { t: 0, seat: s }); if (x.foes[s][0] > 0) { st = x; seat = s; break; } }
    if (!st) return false; const P = await optionsFor(pool[0], type, seat, st); if (P.length < 3) return false;
    Q = { type, args, seat, st, P, team: await pool[0]("team", { t: 0, seat }), ai: await pool[0]("policy", { t: 0, seat }) }; return true;
  };
  // Prepared positions where the choice matters; each is replayed from its seed. Falls back to a random one.
  let ok = false; if (bank.length) { let k = store.get("bankpos", 0); for (let z = 0; z < 3 && !ok; z++) { const b = bank[k++ % bank.length]; ok = await load({ stage: b[0], round: b[1], n: 1, seed: b[2] }, b[3], b[7]); } store.set("bankpos", k % bank.length); }
  for (let z = 0; z < 12 && !ok; z++) { const [stage, round, type] = SPOTS[Math.floor(Math.random() * SPOTS.length)]; ok = await load({ stage, round, n: 1, seed: 1 + Math.floor(Math.random() * 1e6) }, null, type); }
  if (!ok) { $("qopts").innerHTML = "<p>หาสถานการณ์ไม่สำเร็จ กดข้อต่อไปอีกครั้ง</p>"; $("qnew").disabled = false; return; }
  $("qt").textContent = `รอบ ${Q.st.stage}-${Q.st.round} ${Q.type === "aug" ? "คุณจะเลือกออกเมนต์ไหน" : Q.type === "team" ? "คุณจะเล่นทีมไหนต่อ" : "คุณจะทำอะไร"}`; $("qs").innerHTML = stateView(Q.st, Q.team); const f = Q.st.foes.map((x, i) => [...x, i]).filter(x => x[3] !== Q.seat && x[0] > 0).sort((a, b) => b[0] - a[0]);
  $("qf").innerHTML = `<h3>คู่แข่งที่เหลือ ${f.length} คน</h3>` + f.map(x => `<div class="foe"><span>เลือด ${x[0]}</span><div class="meter"><i style="width:${x[0]}%"></i></div><span>เลเวล ${x[1]}</span></div>`).join("");
  $("qopts").innerHTML = Q.P.map((p, i) => `<button data-i="${i}">${esc(p.name)}${p.text ? `<small>${esc(p.text)}</small>` : ""}</button>`).join(""); [...$("qopts").children].forEach(b => b.onclick = () => answer(+b.dataset.i)); $("qnew").disabled = false;
}
let settle = null;         // counts the running question with what is known so far, if it has been tried enough
async function answer(i) {
  const q = Q, out = $("qres"); $("qopts").innerHTML = ""; showResult(out, q.P, null, i); reveal(out, "nearest"); let last = null;
  const count = S => { settle = null; const me = S[i]; score.n++; score.good += me.tie; score.loss += me.best ? 0 : Math.max(0, me.gap); store.set("score", score); showScore(); }; settle = () => { if (last?.ready) count(last); settle = null; };
  let S; try { S = await evaluate(q.args, q.P, q.seat, (S, g) => { last = S; showResult(out, q.P, S, i, g); }); } catch { out.innerHTML = "<p>ลองเล่นต่อไม่สำเร็จ กดข้อต่อไปได้เลย</p>"; settle = null; return; } if (Q !== q) return;
  if (!S) { settle?.(); if (last) { last.end = "moved"; showResult(out, q.P, last, i); } else out.innerHTML = "<p>หยุดลองข้อนี้แล้ว เพราะครูไปตอบเรื่องอื่น</p>"; return; }       // another question took over
  showResult(out, q.P, S, i); count(S); const me = S[i], best = S.find(s => s.best), t = S.every(s => s.tie) ? "ข้อนี้เลือกทางไหนก็จบใกล้เคียงกัน" : me.best ? (S.filter(s => s.tie).length > 1 ? "เลือกได้ดี ทางของคุณได้ตัวเลขดีที่สุด แต่ยังมีทางที่สูสีกัน" : "ข้อนี้คุณเลือกทางที่ดีที่สุด") : me.tie ? "ใช้ได้ ทางที่คุณเลือกแทบไม่ต่างจากทางที่ดีที่สุด" : `ทางที่ดีกว่าคือ “${q.P[best.k].name}” ทางที่คุณเลือกจบแย่กว่าเฉลี่ย ${me.gap.toFixed(1)} อันดับ`;
  out.insertAdjacentHTML("afterbegin", `<p class="say">${esc(t)}</p>`); tell(t);
  $("qai").innerHTML = `<h3>ถ้าเป็น AI จะทำแบบนี้</h3><ol>${steps(q.ai.map(x => [x[0], x[1], x[2]]))}</ol>`;
}
$("qnew").onclick = question;

// ---------------------------------------------------------------- tab 3: ask
const blank = { round: "4-1", hp: 62, gold: 54, level: 7, xp: 4, streak: -2, units: [["Qiyana", 2, ["Hand Of Justice", "Edge of Night", "Deathblade"]], ["Gragas", 2, ["Gargoyle Stoneplate", "Sunfire Cape"]], ["Evelynn", 2, ["Jeweled Gauntlet"]], ["Ekko", 2, []], ["Camille", 2, []], ["Kennen", 2, []], ["Graves", 1, []], ["Aurora", 1, []]], shop: ["", "", "", "", ""], inv: [], augs: [], goal: "" };
let P0 = { ...blank, ...store.get("ask2", blank) }, uid, iid, gid, itemOpts = "";
const keep = () => store.set("ask2", P0), F1 = ["round", "hp", "gold", "level", "xp", "streak"];
function readForm() { for (const k of F1) P0[k] = k === "round" ? $("a-round").value : Math.round(+$("a-" + k).value || 0); P0.hp = Math.max(1, Math.min(100, P0.hp)); P0.gold = Math.max(0, Math.min(200, P0.gold)); P0.level = Math.max(1, Math.min(10, P0.level)); keep(); }
function drawAsk() {
  for (const k of F1) $("a-" + k).value = P0[k];
  $("a-units").innerHTML = P0.units.map((u, i) => `<div class="unit"><b class="chip" style="border-color:${COST[info.units[uid[u[0]]][1]]}">${esc(u[0])}</b><button data-s="${i}" aria-label="${esc(u[0])} ${u[1]} ดาว กดเพื่อเปลี่ยน">${"★".repeat(u[1])}</button><select data-it="${i}" id="it-${i}" aria-label="เพิ่มไอเทมให้ ${esc(u[0])}"><option value="">${u[2].length ? esc(u[2].join(", ")) : "ไม่มีไอเทม"}</option>${u[2].length ? '<option value="-">เอาไอเทมออกทั้งหมด</option>' : ""}${u[2].length < 3 ? itemOpts : ""}</select><button data-x="${i}" aria-label="เอา ${esc(u[0])} ออก">ลบ</button></div>`).join("") || "<p>ยังไม่มีตัวละคร พิมพ์ชื่อด้านล่างเพื่อเพิ่ม</p>";
  $("a-shop").innerHTML = P0.shop.map((s, i) => `<input id="shop-${i}" data-sh="${i}" list="names" value="${esc(s)}" placeholder="ช่อง ${i + 1}" aria-label="ร้านค้าช่อง ${i + 1}">`).join("");
  $("a-augs").innerHTML = P0.augs.map((s, i) => `<button data-g="${i}">${esc(s)} ✕</button>`).join(""); $("a-goal").value = P0.goal; if ($("a-goal").selectedIndex < 0) $("a-goal").value = P0.goal = "";
  $("a-inv").innerHTML = P0.inv.map((s, i) => `<button data-v="${i}">${esc(s)} ✕</button>`).join("");
}
$("ask").addEventListener("click", e => { const d = e.target.dataset; if (d.s) { const u = P0.units[d.s]; u[1] = u[1] % 3 + 1; } else if (d.x) P0.units.splice(d.x, 1); else if (d.v) P0.inv.splice(d.v, 1); else if (d.g) P0.augs.splice(d.g, 1); else return; keep(); drawAsk(); });
$("ask").addEventListener("change", e => { const d = e.target.dataset, v = e.target.value; if (d.it) { const u = P0.units[d.it]; if (v === "-") u[2] = []; else if (v) u[2].push(v); keep(); drawAsk(); } else if (d.sh) { P0.shop[d.sh] = v in uid ? v : ""; e.target.value = P0.shop[d.sh]; keep(); } else if (e.target.id === "a-comp" && v) { if (P0.inv.length < 10) P0.inv.push(v); e.target.value = ""; keep(); drawAsk(); } else if (e.target.id === "a-aug" && v) { const n = Object.keys(gid).find(x => x.toLowerCase() === v.trim().toLowerCase()); $("a-msg").textContent = n ? "" : "ไม่พบออกเมนต์ชื่อนี้"; if (n) { if (P0.augs.length < 3) P0.augs.push(n); e.target.value = ""; keep(); drawAsk(); } } else if (e.target.id === "a-goal") { P0.goal = v; keep(); } else if (e.target.id?.startsWith("a-")) readForm(); });
function addUnit() { const v = $("a-add").value.trim().toLowerCase(), n = Object.keys(uid).find(x => x.toLowerCase() === v) || Object.keys(uid).find(x => v && x.toLowerCase().startsWith(v)); if (!n) { $("a-msg").textContent = "ไม่พบชื่อนี้ในเซ็ต 19"; return; } if (P0.units.length >= 18) { $("a-msg").textContent = "ใส่ได้ไม่เกิน 18 ตัว"; return; } $("a-msg").textContent = ""; P0.units.push([n, 1, []]); $("a-add").value = ""; keep(); drawAsk(); $("a-add").focus(); }
$("a-addb").onclick = addUnit; $("a-add").onkeydown = e => { if (e.key === "Enter") { e.preventDefault(); addUnit(); } }; $("a-clear").onclick = () => { P0 = { ...structuredClone(blank), units: [] }; keep(); drawAsk(); fresh(); }; $("a-demo").onclick = () => { P0 = structuredClone(blank); keep(); drawAsk(); fresh(); };
function asPos() { readForm(); const [stage, round] = P0.round.split("-").map(Number), shop = P0.shop.some(x => x) ? P0.shop.map(x => x ? uid[x] : -1) : null; return { args: { stage, round, n: 4, seed: 4242, seat: 0, pos: { hp: P0.hp, gold: P0.gold, level: P0.level, xp: Math.min(P0.xp, NEED[P0.level] - 1), streak: P0.streak, units: P0.units.map(u => [uid[u[0]], u[1], ...[0, 1, 2].map(k => u[2][k] ? iid[u[2][k]] : -1)]), inv: P0.inv.map(x => iid[x]), shop, augs: P0.augs.map(x => gid[x]), goal: P0.goal === "" ? -2 : +P0.goal } }, P: plansFor(P0.level, P0.xp, P0.gold) }; }
async function askCoach() {
  if (!P0.units.length) { $("a-msg").textContent = "เพิ่มตัวละครอย่างน้อย 1 ตัวก่อน"; return; } const b = $("a-go"); b.disabled = true; b.textContent = "ครูกำลังลองเล่น…"; $("a-msg").textContent = ""; $("a-ai").innerHTML = "";
  try { const { args, P } = asPos(); $("a-for").innerHTML = `รอบ ${P0.round} เลเวล ${P0.level} เงิน ${P0.gold} ${P0.goal === "" ? "ครูเลือกทีมให้" : "เล่นทีม " + tname(+P0.goal)}`; const out = $("a-res"); showResult(out, P, null); if (innerWidth <= 860) reveal(out.parentNode, "start"); const S = await evaluate(args, P, 0, (S, g) => showResult(out, P, S, null, g)); if (S) { showResult(out, P, S); tell("ครูตอบแล้ว ทางที่จบดีที่สุดคือ " + P[S.find(s => s.best).k].name); const w = pool[0], ai = await w("policy", { t: 0, seat: 0 }), gs = await w("goals", { t: 0, seat: 0 }), st = await w("state", { t: 0, seat: 0 }); const near = st.open.map((v, i) => [info.locks[i], v]).filter(x => x[1] >= 50 && x[1] < 100).sort((a, b) => b[1] - a[1]).slice(0, 5); $("a-ai").innerHTML = `<h3>ทีมที่ครูเห็นว่าไปต่อได้ดี</h3><div class="row">${gs.filter(x => known(x[0])).slice(0, 5).map(([t], i) => `<span class="chip"${i ? "" : ' style="border-color:#ffd166"'}>${tname(t)} ${tkind(t)}</span>`).join("")}</div>${near.length ? `<h3>ใกล้ปลดล็อก</h3><div class="row">${near.map(([u, v]) => `${chip(u)} ${v}%`).join(" ")}</div>` : ""}` + (args.pos.shop ? `<h3>ถ้าเป็น AI จะทำแบบนี้</h3><ol>${steps(ai.map(x => x.slice(0, 3)))}</ol>` : ""); } } catch { $("a-msg").textContent = "จำลองสถานการณ์นี้ไม่สำเร็จ ลองเปลี่ยนรอบหรือลดจำนวนตัวละคร"; } b.disabled = false; b.textContent = "ถามครู";
}
$("a-go").onclick = askCoach;
const fresh = () => { $("a-note").innerHTML = $("a-place").innerHTML = ""; };
// A believable mid-game position for a real comp, as a starting point to edit: where it usually sits before its big rolldown.
function sample(t) {
  const c = comp(t), [round, level, gold, cap] = { 5: ["3-1", 5, 50, 2], 6: ["3-5", 6, 50, 3], 7: ["4-2", 7, 50, 4] }[c.hold] || ["4-5", 8, 50, 4], cost = u => info.units[u][1], hard = new Set(info.locked), held = new Map(c.items);
  const team = c.units.filter(u => cost(u) <= cap).slice(0, level), add = L => { for (const u of L) if (team.length < level && !team.includes(u)) team.push(u); };
  add(c.units.filter(u => cost(u) === cap + 1 && !hard.has(u)).slice(0, 1)); add(info.units.map((_, u) => u).filter(u => info.units[u][4].includes(c.main) && cost(u) <= cap && !hard.has(u) && info.units[u][0]).sort((a, b) => cost(b) - cost(a)));
  let left = 2; return { ...structuredClone(blank), round, level, gold, hp: 70, xp: 0, streak: 0, goal: String(t), units: team.map(u => { const it = (held.get(u) || []).slice(0, left ? left + 1 : 0); if (it.length) left--; return [info.units[u][0], cost(u) <= (level > 5 ? 3 : 2) ? 2 : 1, it.map(i => info.items[i][0])]; }) };
}
function askAbout(t) {
  const old = structuredClone(P0); fresh(); P0 = sample(t); keep(); drawAsk(); history.replaceState(null, "", "#ask"); show("ask"); scrollTo(0, 0);
  $("a-note").innerHTML = `<p>ใส่ตัวอย่างสถานการณ์ของทีม ${tname(t)} ให้แล้ว ครูกำลังตอบจากตัวอย่างนี้ แก้ให้ตรงกับเกมของคุณแล้วถามใหม่ได้</p><button id="a-undo">เอาที่กรอกไว้เดิมกลับมา</button>`; $("a-undo").onclick = () => { P0 = old; keep(); drawAsk(); fresh(); $("a-goal").focus(); };
  if (!$("a-go").disabled) askCoach();
}
$("a-pos").onclick = async () => {
  if (!P0.units.length) { $("a-msg").textContent = "เพิ่มตัวละครอย่างน้อย 1 ตัวก่อน"; return; } const b = $("a-pos"); b.disabled = true; job++; const w = pool[0], { args } = asPos(); await w("tables", args); const t0 = await w("team", { t: 0, seat: 0 }); let best = t0.map(u => u[2]), out = $("a-place");
  const val = async (L, reps, seed) => { const r = await w("place", { t: 0, seat: 0, cells: L, reps, seed }); return r; }; let [bv] = await val([best], 24, 9);
  for (let g = 0; g < 14; g++) { const L = Array.from({ length: 12 }, () => { const c = [...best], i = Math.floor(Math.random() * c.length), to = Math.floor(Math.random() * 28), j = c.indexOf(to); if (j >= 0) c[j] = c[i]; c[i] = to; return c; }); const r = await val(L, 6, 100 + g), o = r.map((v, i) => [v, i]).sort((a, b) => b[0] - a[0]).slice(0, 3), r2 = await val(o.map(x => L[x[1]]), 24, 9); r2.forEach((v, i) => { if (v > bv + .005) { bv = v; best = L[o[i][1]]; } }); out.innerHTML = `<p class="wait">ลองวางไปแล้ว ${(g + 1) * 12} แบบ</p>`; }
  const [a, c] = await val([t0.map(u => u[2]), best], 120, 777); const up = c > a + .01, show = up ? best : t0.map(u => u[2]); out.innerHTML = `<h3>ตำแหน่งวางที่ชนะบ่อยที่สุดเท่าที่ลอง</h3>${still(t0.map((u, i) => [u[0], u[1], show[i], ...u.slice(3)]), "ตำแหน่งที่แนะนำ")}<p class="say">${up ? `ชนะคู่แข่งทั่วไปในรอบนี้ ${Math.round(c * 100)}% เทียบกับการวางตามสูตร ${Math.round(a * 100)}%` : a < .1 ? `ลองวางหลายแบบแล้วผลแทบไม่ต่าง ทีมนี้ยังอ่อนกว่าคู่แข่งในรอบนี้มาก ชนะ ${Math.round(a * 100)}%` : `การวางตามสูตร แนวหน้าอยู่หน้า ตัวทำดาเมจอยู่มุมหลัง ดีอยู่แล้ว ชนะ ${Math.round(a * 100)}%`}</p><p class="note">แถวล่างสุดคือแถวหลังของคุณ</p>`; b.disabled = false;
};

// ---------------------------------------------------------------- tab 4: comps real players use
const M = { kind: "", sort: "place", all: false }, FIRST = 12, MSORT = { place: (a, b) => a.place - b.place, top4: (a, b) => b.top4 - a.top4, win: (a, b) => b.win - a.win, games: (a, b) => b.games - a.games };
const augList = c => c.aug ? `<details class="augs"><summary>ออกเมนต์ที่ช่วยทีมนี้สู้</summary><p>โอกาสชนะที่เพิ่มขึ้นในตัวจำลอง จากไม่มีออกเมนต์ชนะ ${c.aug.base}% ของการสู้กับทีม meta อื่น</p>${c.aug.top.map((L, t) => `<div><span>${TIERN[t]}</span><ul>${L.map(([a, v]) => `<li title="${esc(info.augments[a][2])}"><b>${esc(info.augments[a][0])}</b><em>+${v}%</em></li>`).join("")}</ul></div>`).join("")}</details>` : "";
function drawMeta() {
  const hard = new Set(info.locked), who = u => `<span class="chip" style="border-color:${COST[info.units[u][1]]}">${esc(info.units[u][0])} <small>${info.units[u][1]}${hard.has(u) ? " ปลดล็อก" : ""}</small></span>`;
  const L = info.comps.map((c, i) => ({ ...c, t: META0 + i })).filter(c => !M.kind || (M.kind === "roll") === !!c.hold).sort(MSORT[M.sort]), shown = M.all ? L : L.slice(0, FIRST);
  for (const b of $("m-kind").children) b.setAttribute("aria-pressed", b.dataset.kind === M.kind);
  $("m-body").innerHTML = shown.map(c => `<article class="comp"><div class="top"><h3>${esc(c.label)}</h3><small class="tag${c.hold ? " roll" : ""}">${pace(c)}</small></div>${nums([["อันดับเฉลี่ย", c.place.toFixed(2)], ["ติด 4 อันดับแรก", c.top4.toFixed(1) + "%"], ["ได้ที่ 1", c.win.toFixed(1) + "%"]])}
<div class="hold">${c.items.map(([u, its]) => `<div>${who(u)}<span>${its.map(i => esc(info.items[i][0])).join(", ")}</span></div>`).join("")}</div><div class="row"><span>ตัวอื่น</span>${c.units.filter(u => !c.items.some(x => x[0] === u)).map(who).join("")}</div>
<p>${c.hold ? `อยู่เลเวล ${c.hold} สุ่มร้านจนตัวหลักครบ 3 ดาว แล้วค่อยขึ้นเลเวล` : "ไม่ค้างเลเวล เก็บเงินขึ้นเลเวลไปหาตัวแพง"}</p>${augList(c)}<div class="end"><button data-ask="${c.t}" aria-label="ถามครูเรื่องทีม ${esc(c.label)}">ถามครูเรื่องทีมนี้</button><span class="note">จาก ${c.games.toLocaleString("en-US")} เกม</span></div></article>`).join("");
  $("m-more").hidden = shown.length === L.length; $("m-more").textContent = `ดูอีก ${L.length - shown.length} ทีม`; $("m-count").textContent = `มี ${L.length} ทีม`;
}
$("m-kind").onclick = e => { if (e.target.dataset.kind != null) { M.kind = e.target.dataset.kind; drawMeta(); } }; $("m-sort").onchange = e => { M.sort = e.target.value; drawMeta(); };
$("m-more").onclick = () => { M.all = true; drawMeta(); $("m-body").children[FIRST]?.querySelector("button").focus({ preventScroll: true }); }; $("m-body").onclick = e => { if (e.target.dataset.ask) askAbout(+e.target.dataset.ask); };

// ---------------------------------------------------------------- tab 5: lessons
async function lessons() {
  const L = (await (await fetch("lessons.json")).json())[0], bar = (v, max) => `<div class="meter"><i style="width:${Math.max(2, v / max * 100)}%"></i></div>`;
  $("l-body").innerHTML = L.cards.map(c => `<article><h3>${esc(c.title)}</h3><p>${esc(c.text)}</p>${c.rows ? `<div class="rows">${c.rows.map(r => r.length === 1 ? `<h4>${esc(r[0])}</h4>` : `<div><span>${esc(r[0])}${r[3] ? `<small>${esc(r[3])}</small>` : ""}</span>${bar(r[1], c.max)}<b>${esc(r[2])}</b></div>`).join("")}</div>` : ""}</article>`).join(""); $("l-foot").textContent = L.foot;
}

// ---------------------------------------------------------------- tabs and start
const TABS = ["watch", "practice", "ask", "meta", "lessons"]; let seenQ = false;
function show(t) { if (!TABS.includes(t)) t = "watch"; for (const k of TABS) { $(k).hidden = k !== t; $("t-" + k).setAttribute("aria-current", k === t ? "page" : "false"); } if (t === "practice" && !seenQ && pool.length) { seenQ = true; question(); } }
for (const k of TABS) $("t-" + k).onclick = e => { e.preventDefault(); history.replaceState(null, "", "#" + k); show(k); }; addEventListener("hashchange", () => show(location.hash.slice(1)));
addEventListener("keydown", e => { if (e.target.matches("input,select,button,a") || $("watch").hidden || !G) return; if (e.key === "ArrowRight") go(cur + 1); if (e.key === "ArrowLeft") go(cur - 1); });
show(location.hash.slice(1)); showScore(); if (calm) setPlay(false);
boot().then(async () => {
  labelComps(); drawMeta();
  try { bank = await (await fetch("bank.json")).json(); } catch { }
  uid = Object.fromEntries(info.units.map((u, i) => [u[0], i]).filter(([n]) => n)); iid = Object.fromEntries(info.items.map((x, i) => [x[0], i])); $("names").innerHTML = Object.keys(uid).sort().map(n => `<option value="${esc(n)}">`).join(""); gid = Object.fromEntries(info.augments.map((x, i) => [x[0], i])); $("augs").innerHTML = Object.keys(gid).sort().map(n => `<option value="${esc(n)}">`).join(""); const build = (await pool[0]("tables", { stage: 2, round: 1, n: 1, seed: 1 }) ? await pool[0]("goals", { t: 0, seat: 0 }) : []).map(x => x[0]).filter(t => t < META0 && known(t)).sort((a, b) => info.traits[a][0].localeCompare(info.traits[b][0]));
  $("a-goal").innerHTML = '<option value="">ให้ครูเลือกทีม</option>' + `<optgroup label="ทีม meta ที่คนเล่นจริง">${info.comps.map((c, i) => `<option value="${META0 + i}">${esc(c.label)}</option>`).join("")}</optgroup><optgroup label="เน้นคุณสมบัติ">${build.map(t => `<option value="${t}">${tname(t)}</option>`).join("")}</optgroup>`;
  const grp = [[1, "ไอเทมสำเร็จ"], [2, "ตรากลุ่ม"], [3, "ไอเทมเรืองแสง"], [4, "อาร์ติแฟกต์"]].map(([k, n]) => `<optgroup label="${n}">${info.items.filter(x => x[2] === k).map(x => `<option>${esc(x[0])}</option>`).join("")}</optgroup>`).join(""); itemOpts = grp;
  $("a-comp").innerHTML = '<option value="">เพิ่มของ</option>' + `<optgroup label="ชิ้นส่วน">${info.items.filter(x => !x[2]).map(x => `<option>${esc(x[0])}</option>`).join("")}</optgroup>` + grp;
  P0.augs = P0.augs.filter(x => x in gid); P0.units = P0.units.filter(u => u[0] in uid); drawAsk(); $("sub").textContent = `AI ตัวนี้ฝึกเองด้วยการเล่นกับตัวเอง ตัดสินใจมาแล้ว ${(info.decisions / 1e6).toFixed(0)} ล้านครั้ง ในเกมจำลองเซ็ต 19`; $("main").classList.remove("load"); lessons().catch(() => $("l-body").innerHTML = "<p>โหลดบทเรียนไม่สำเร็จ ลองเปิดหน้านี้ใหม่</p>"); if (!$("practice").hidden) { seenQ = true; question(); } const g = store.get("game", { seed: 7, avoid: [] }); await newGame(g.seed, g.avoid); loop();
}).catch(e => { $("sub").textContent = "เปิดตัวจำลองไม่สำเร็จ ลองเปิดหน้านี้ใหม่ในเบราว์เซอร์รุ่นล่าสุด"; console.error(e); });
}
