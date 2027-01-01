// The trained network in plain C++, used by the browser build, the study tool and self-play during training.
#pragma once
#include "observe.hpp"

#ifdef __wasm__
#define PER_THREAD static          // the browser build runs one thread per worker
#else
#define PER_THREAD thread_local
#endif
namespace tft {
struct Dense { int in = 0, out = 0; std::vector<float> w, b;      // w stored by input, so zero inputs are skipped
  void load(const float *&p, int i, int o) { in = i; out = o; w.resize((size_t)i * o); b.resize(o); for (int r = 0; r < o; r++) for (int c = 0; c < i; c++) w[(size_t)c * o + r] = *p++; for (float &v : b) v = *p++; }
  void run(const float *x, float *y) const { std::memcpy(y, b.data(), sizeof(float) * out); for (int c = 0; c < in; c++) { float v = x[c]; if (v == 0) continue; const float *k = &w[(size_t)c * out]; for (int r = 0; r < out; r++) y[r] += v * k[r]; } } };
struct Norm { std::vector<float> g, b; void load(const float *&p, int n) { g.assign(p, p + n); p += n; b.assign(p, p + n); p += n; }
  void run(float *x) const { int n = (int)g.size(); float m = 0, v = 0; for (int i = 0; i < n; i++) m += x[i]; m /= n; for (int i = 0; i < n; i++) v += (x[i] - m) * (x[i] - m); v = 1 / std::sqrt(v / n + 1e-5f); for (int i = 0; i < n; i++) { x[i] = (x[i] - m) * v * g[i] + b[i]; if (x[i] < 0) x[i] = 0; } } };
struct Mind {
  static constexpr int E = 32, NBASE = 6 + N_ACT - A_FORM0;      // outputs scored from the whole situation: end, roll, level, augment rerolls, then everything from A_FORM0 on
   int U, I, G, D, H, K; std::vector<float> eu, ei, ea; Dense slot, a, b, base, key, bias, v0, v1; Norm na, nb;
  void load(const float *p, int u, int i, int g, int d, int h, int k) {
    U = u; I = i; G = g; D = d; H = h; K = k; auto emb = [&](std::vector<float> &v, int n) { v.assign(p, p + (size_t)(n + 1) * E); p += (size_t)(n + 1) * E; }; emb(eu, U); emb(ei, I); emb(ea, G);
    slot.load(p, E + TOK_F, K); a.load(p, D + 5 * K + E, H); na.load(p, H); b.load(p, H, H); nb.load(p, H); base.load(p, H, NBASE); key.load(p, H, 8 * K); bias.load(p, K, 8); v0.load(p, H, 128); v1.load(p, 128, 1);
  }
  // Scores one observation. lg gets a score for every legal action (or is null for the value only). Mirrors train/net.py.
  float infer(const float *obs, const int32_t *ids, const float *tf, const uint8_t *m, float *lg) const {
    PER_THREAD std::vector<float> x, h1, h2, q, tk; x.assign(D + 5 * K + E, 0); std::memcpy(x.data(), obs, sizeof(float) * D); h1.resize(H); h2.resize(H); q.resize(8 * K); tk.assign(NTOK * K, 0);
    static const int gs[6] = {0, 5, 25, 37, 40, 49}; float in[E + TOK_F];
    for (int gi = 0; gi < 5; gi++) for (int t = gs[gi]; t < gs[gi + 1]; t++) { const int32_t *d = &ids[t * 3]; if (!(d[0] + d[1] + d[2])) continue; for (int c = 0; c < E; c++) in[c] = eu[(size_t)d[0] * E + c] + ei[(size_t)d[1] * E + c] + ea[(size_t)d[2] * E + c]; std::memcpy(in + E, &tf[t * TOK_F], sizeof(float) * TOK_F); float *y = &tk[t * K]; slot.run(in, y); for (int c = 0; c < K; c++) { if (y[c] < 0) y[c] = 0; x[D + gi * K + c] += 0.3f * y[c]; } }
    for (int i = 0; i < MAX_AUG; i++) for (int c = 0; c < E; c++) x[D + 5 * K + c] += ea[(size_t)ids[NTOK * 3 + i] * E + c];
    a.run(x.data(), h1.data()); na.run(h1.data()); b.run(h1.data(), h2.data()); nb.run(h2.data()); float y[128], o; v0.run(h2.data(), y); for (float &z : y) if (z < 0) z = 0; v1.run(y, &o); if (!lg) return o;
    float bs[NBASE], bb[8]; base.run(h2.data(), bs); key.run(h2.data(), q.data()); bool give = obs[49] > 0, pick = obs[D - PLACE_F - PK_OBS] > 0;      // positions of the "placing an item" and "choosing an offer" flags
    auto tok = [&](int t, int k) { const float *y = &tk[t * K], *w = &q[k * K]; float d = 0; for (int c = 0; c < K; c++) d += y[c] * w[c]; bias.run(y, bb); return d / 8 + bb[k]; };
    for (int i = 0; i < N_ACT; i++) { if (!m[i]) { lg[i] = -1e9f; continue; } lg[i] = i < A_BUY0 ? bs[i] : i < A_UNIT0 ? tok(i - A_BUY0, 0) : i < A_ITEM0 ? tok(5 + i - A_UNIT0, tf[(5 + i - A_UNIT0) * TOK_F + 12] > 0 ? 7 : give ? 2 : 1) : i < A_AUG0 ? tok(25 + i - A_ITEM0, 3) : i < A_AUGR0 ? tok(37 + i - A_AUG0, 4) : i < A_CAR0 ? bs[3 + i - A_AUGR0] : i < A_FORM0 ? tok(40 + i - A_CAR0, 5) : bs[6 + i - A_FORM0] + (i >= A_PICK0 && i < A_MOVE && pick && ids[(25 + i - A_PICK0) * 3 + 1] ? tok(25 + i - A_PICK0, 6) : 0); }      // formations, lock, remover, reforger, then offers, which also look at the item shown, then move and hexes
    return o;
  }
  float run(const Game &g, int s, float *lg, std::vector<float> *dump = nullptr, std::vector<int32_t> *dids = nullptr) const {
    PER_THREAD std::vector<float> x, tf; PER_THREAD std::vector<int32_t> ids; x.assign(D, 0); tf.assign(NTOK * TOK_F, 0); ids.assign(N_IDS, 0); observe(g, s, x.data(), ids.data(), tf.data());
    if (dump) { dump->assign(x.begin(), x.end()); dump->insert(dump->end(), tf.begin(), tf.end()); } if (dids) *dids = ids; uint8_t m[N_ACT]; if (lg) g.maskOf(s, m); return infer(x.data(), ids.data(), tf.data(), m, lg);
  }
  int sample(const float *lg, Rng &r, float temp) const { float m = -1e9f, t = 0, p[N_ACT]; for (int i = 0; i < N_ACT; i++) m = std::max(m, lg[i]); for (int i = 0; i < N_ACT; i++) t += p[i] = lg[i] < -1e8f ? 0 : std::exp((lg[i] - m) * temp); float z = r.uni() * t; int last = A_END; for (int i = 0; i < N_ACT; i++) if (p[i] > 0) { last = i; if ((z -= p[i]) < 0) return i; } return last; }
  // Targets to choose from: every trait worth building around, then every real comp.
  static int options(const FullSet &S) { return (int)(S.goals.size() + S.metas.size()); }
  static int option(const FullSet &S, int i) { int G = (int)S.goals.size(); return i < G ? S.goals[i] : Game::META0 + i - G; }
  std::vector<float> goalValues(Game &g, int s) const { Player &p = g.P[s]; int keep = g.code(p); std::vector<float> v; for (int i = 0; i < options(*g.S); i++) { g.setTarget(p, option(*g.S, i)); v.push_back(run(g, s, nullptr)); } g.setTarget(p, keep); return v; }
  static constexpr float STICK = 0.12f;      // a new direction after stage 2 must look clearly better
  void chooseGoal(Game &g, int s, Rng &r, float temp) const { auto v = goalValues(g, s); if (g.stage > 2) for (size_t i = 0; i < v.size(); i++) if (option(*g.S, (int)i) == g.code(g.P[s])) v[i] += STICK; float m = -1e9f, t = 0; for (float x : v) m = std::max(m, x); int pick = 0; if (temp <= 0) pick = (int)(std::max_element(v.begin(), v.end()) - v.begin()); else { for (float &x : v) t += x = std::exp((x - m) / temp); float z = r.uni() * t; for (size_t i = 0; i < v.size(); i++) { pick = (int)i; if ((z -= v[i]) < 0) break; } } g.setTarget(g.P[s], option(*g.S, pick)); g.arrange(g.P[s]); }
};
}  // namespace tft
