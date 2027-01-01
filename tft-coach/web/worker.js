// Hosts the simulator. Used as a Web Worker, or on the page itself when workers are unavailable.
function makeEngine(base) {
  let X, info, ready, locks = 0;
  const u8 = () => new Uint8Array(X.memory.buffer);
  const put = a => { const p = X.w_alloc(a.byteLength || 4); u8().set(new Uint8Array(a.buffer, a.byteOffset, a.byteLength), p); return p; };
  const withInts = (lists, f) => { const ps = lists.map(l => put(Int32Array.from(l))); const r = f(...ps); ps.forEach(p => X.w_free(p)); return r; };
  const ints = n => Array.from(new Int32Array(X.memory.buffer, X.w_out(), n));
  const half = b => { const u = new Uint16Array(b), o = new Float32Array(u.length); for (let i = 0; i < u.length; i++) { const h = u[i], s = h >> 15 ? -1 : 1, e = h >> 10 & 31, m = h & 1023; o[i] = s * (e ? 2 ** (e - 15) * (1 + m / 1024) : 2 ** -14 * (m / 1024)); } return o; };
  const get = async (f, k) => { const r = await fetch(new URL(f, base)); if (!r.ok) throw new Error(f + " " + r.status); return r[k](); };
  function seat(a) { if (a.pos) { const p = a.pos; withInts([p.units.flat(), p.inv, p.shop || [-2, 0, 0, 0, 0], p.augs || []], (u, v, s, g) => { for (let t = 0; t < a.tables; t++) X.w_seat(t, a.seat, p.hp, p.gold, p.level, p.xp, p.streak, p.goal ?? -2, u, p.units.length, v, p.inv.length, s, g, (p.augs || []).length); }); } }
  const api = {
    async init() {
      return ready ??= (async () => {
        const [w, d, r, m] = await Promise.all([get("tft.wasm", "arrayBuffer"), get("set.json", "json"), get("rate.bin", "arrayBuffer"), get("mind.bin", "arrayBuffer")]);
        const mod = await WebAssembly.compile(w), imp = {}; for (const i of WebAssembly.Module.imports(mod)) (imp[i.module] ??= {})[i.name] = () => 0;
        X = (await WebAssembly.instantiate(mod, imp)).exports; X._initialize?.(); info = d[0]; const t = new TextEncoder().encode(info.data);
        X.w_init(put(t), t.length, put(new Float32Array(r)), put(half(m)), info.hid, info.k); const { data, ...rest } = info; rest.locks = [...data.matchAll(/^LOCK (\d+)/gm)].map(m => +m[1]); locks = rest.locks.length; return rest;
      })();
    },
    // A planning phase: n tables at a round, optionally with one seat replaced by a described position.
    tables(a) { const n = X.w_tables(a.stage, a.round, a.n, a.seed); seat({ ...a, tables: n }); return n; },
    state(a) {
      const o = ints(X.w_state(a.t, a.seat)), take = (n, w) => w ? Array.from({ length: n }, () => o.splice(0, w)) : o.splice(0, n); const [stage, round, hp, gold, level, xp, streak, ni, no, str, phase, goal, free, slots, na, need, event, form] = take(18);
      const shop = take(5), offer = take(3), augs = take(na), inv = take(ni), units = take(no, 6), foes = take(8, 3), ring = take(9, 2), craft = take(take(1)[0]), open = take(locks); return { stage, round, hp, gold, level, xp, streak, str, phase, goal, free, slots, need, event, form, shop, offer, augs, inv, units, foes, ring, craft, open };
    },
    goals(a) { const n = X.w_goals(a.t, a.seat), o = ints(n * 2), r = []; for (let k = 0; k < n; k++) r.push([o[k * 2], o[k * 2 + 1] / 1000]); return r.sort((x, y) => y[1] - x[1]); },
    rollouts(a) { const r = []; for (let k = 0; k < a.seeds.length; k++) r.push(withInts([a.force || []], f => X.w_rollout(a.ts[k], a.seat, a.seeds[k], a.level | 0, a.floor ?? (a.free ? -2 : -1), a.goal ?? -2, f, (a.force || []).length))); return r; },
    policy(a) { const n = X.w_policy(a.t, a.seat, a.seed || 1), o = ints(n * 4), r = []; for (let k = 0; k < n; k++) r.push(o.slice(k * 4, k * 4 + 4)); return r; },
    team(a) { const n = X.w_team(a.t, a.seat), o = ints(n * 6), r = []; for (let k = 0; k < n; k++) r.push(o.slice(k * 6, k * 6 + 6)); return r; },
    place(a) { return a.cells.map((c, i) => withInts([c], p => X.w_placement(a.t, a.seat, p, a.reps, a.seed + (a.vary ? i : 0)))); },
    game(a) { const avoid = a.avoid || [], n = withInts([avoid], p => X.w_game(a.seed, p, avoid.length)), o = ints(n * 12 + 9), log = []; for (let k = 0; k < n; k++) log.push(o.slice(k * 12, k * 12 + 12)); return { log, places: o.slice(n * 12, n * 12 + 8), event: o[n * 12 + 8], fights: X.w_fights() }; },
    fight(a) { const T = X.w_fight(a.k), o = ints(10 + 192), N = o[8]; const teams = [0, 1].map(s => { const r = []; for (let i = 0; i < 16; i++) { const u = o.slice(10 + (s * 16 + i) * 6, 16 + (s * 16 + i) * 6); if (u[0] >= 0) r.push(u); } return r; }); return { i: o[0], j: o[1], ghost: o[2], stage: o[3], round: o[4], winner: o[5], n: [o[6], o[7]], N, T, teams, f: new Float32Array(X.memory.buffer, X.w_frames(), T * N * 8).slice() }; },
  };
  return async (f, a) => { await api.init(); return f === "init" ? api.init() : api[f](a); };
}
if (typeof WorkerGlobalScope !== "undefined" && self instanceof WorkerGlobalScope) {
  let run; self.onmessage = async e => { const { id, f, a, base } = e.data; try { run ??= makeEngine(base); self.postMessage({ id, r: await run(f, a) }); } catch (x) { self.postMessage({ id, e: String(x && x.message || x) }); } };
}
