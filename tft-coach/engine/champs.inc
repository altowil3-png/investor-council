// Set 19 champion abilities. Included inside class Combat.
// V(k) is the k-th data field bound in defs.hpp at this unit's star level.
#define V(k) (x.d->p[k][x.star])

bool enshrouded(const U &x) const { return x.age < x.d->p[4][x.star] && countAlive(x.side) - 1 >= (int)x.d->p[5][x.star]; }

// Champions that leap to a new target instead of walking.
bool hops(const U &x) const { return x.d->script == CAMILLE || x.d->script == GWEN || (x.d->script == GRAVES && x.c[0] > 0); }

// Champions that only attacks cannot target.
bool misty(const U &x) const { return !x.hero && (x.d->script == GWEN || x.d->script == EVELYNN || x.d->script == AKALI_TD); }

void champBegin(int i) {
  U &x = u[i];
  switch (x.d->script) {
    case KENNEN: x.flatdr = V(1) + V(2) * AP(x); break;
    case AMUMU: { bool alone = true; for (int j = 0; j < n; j++) if (j != i && u[j].alive && u[j].side == x.side && dist(i, j) <= 1) alone = false; if (alone) { x.armor += V(4); x.mr += V(4); } break; }
    case EVELYNN: { int f = nearest(i, false); if (f >= 0) behind(i, f); x.untT = V(4); break; }
    case KSANTE: if (x.bias) { x.armor += V(4); x.mr += V(4); } break;
    case AHRI: x.c[0] = V(3); break;
    case ALISTAR: if (x.maxhp - x.d->hp * (x.star == 0 ? 1.f : x.star == 1 ? 1.8f : 3.24f) > V(5)) x.dr += V(6); break;
    case JHIN: x.ad += V(5) * x.asb; x.asb = 0; x.manamax = 0; break;
    case GNAR: case SMEECH: x.manamax = 0; break;
    case APHELIOS: x.c[0] = x.bias ? V(9) : 0; break;
    case MUNDO: if (x.maxhp >= V(6)) { gainHp(x, x.maxhp * (V(7) - 1)); x.c[1] = 1; } break;
    case GWEN: if (!x.top) break; x.untT = V(5); for (int j = 0; j < n; j++) if (u[j].side == x.side && dist(i, j) <= 1) addBuff(u[j], S_DR, V(6), V(5)); break;
    case JANNA: for (int j = 0; j < n; j++) if (u[j].alive && u[j].side != x.side && std::fabs(hex().x[u[j].cell] - hex().x[x.cell]) <= 0.8f) stun(j, V(5)); break;
    case NUNU: x.regen += V(0); x.c[0] = 1; break;
    case BARD: if (x.bare && horn) { x.c[3] = 1; x.manamax += 130; } break;      // the horn stays on while he carries nothing: experience for a dearer ability
    case RAKAN: for (int k = 0; k < (int)V(5); k++) {
      int s = summon(x.side, freeNear(x.cell), x.maxhp * V(3), x.aa, x.as0, 2, x.armor, false); if (s < 0) break; U &y = u[s];      // clones share his stats and items
      y.echo = V(4); y.mr = x.mr; y.ad = x.ad; y.adm = x.adm; y.ap = x.ap; y.apm = x.apm; y.asb = x.asb; y.crit = x.crit; y.critdmg = x.critdmg; y.prec = x.prec; y.amp = x.amp; y.dr = x.dr; y.vamp = x.vamp; y.items = x.items; y.np = x.np; y.star = x.star;
      for (int q = 0; q < 3; q++) { y.procs[q] = x.procs[q]; y.pv[q] = x.pv[q]; y.itemIx[q] = x.itemIx[q]; } begin(s); } break;
    case TWISTEDFATE: { int b = -1, bd = 99; for (int j = 0; j < n; j++) if (j != i && u[j].alive && u[j].side == x.side && dist(i, j) < bd) { bd = dist(i, j); b = j; } x.asb += V(3); x.c[1] = (float)b; if (b >= 0) u[b].asb += V(3); break; }
    case VLADIMIR: x.vamp += V(0); vlad[x.side] = i; break;
    default: break;
  }
}

// The moment the mana bar fills, before the ability takes effect.
void champStart(int i) {
  U &x = u[i];
  if (x.d->script == ZAC) { addBuff(x, S_DR, V(2), V(3)); float h = M(x, V(0)) + V(1) * x.maxhp; heal(i, h * 0.4f); over(O_HEAL, i, i, h * 0.15f, V(3) / 4, 4); }
}

template <class F> void champTick(int i, F every, bool second) {
  U &x = u[i];
  switch (x.d->script) {
    case KENNEN: if (second) aoe(i, x.cell, 1, M(x, V(0)), MAGIC); break;
    case JHIN: if (x.asb != 0) { x.ad += V(5) * x.asb; x.asb = 0; } break;      // fixed attack speed: bonus speed becomes attack damage
    case KAYN: if (x.bias && !x.c[0] && x.hp < V(2) * x.maxhp) { x.c[0] = 1; x.untT = 1; x.stun = 0; } break;
    case OLAF: if (x.revived) { x.hp -= V(3) * x.maxhp * DT; if (x.hp <= 0) die(i, -1); } break;
    case SETT: if (x.bias && every(V(4))) heal(i, V(5) * x.maxhp * (1 + missing(x))); break;
    case EKKO: if (x.c[0] > 0) { float h = std::min(x.c[0], x.c[1] * DT); x.c[0] -= h; heal(i, h); } break;
    case EVELYNN: if (x.untT > 0 && !enshrouded(x)) x.untT = 0; break;
    case SWAIN: if (x.c[0] > 0 && second) aoe(i, x.cell, 1, M(x, x.c[1]), MAGIC); break;
    case TIBBERS: {
      if (!x.c[0]) { bool annie = false, dead = false; for (int j = 0; j < n; j++) if (u[j].side == x.side && u[j].d->script == ANNIE) { annie = true; dead |= !u[j].alive; } if (x.hp < V(2) * x.maxhp || (annie && dead)) { x.c[0] = 1; gainHp(x, V(3)); x.ad += V(4); x.c[1] = V(6); } }
      if (x.c[1] > 0) { float was = V(5) * x.c[1] / V(6); x.asb -= x.c[2]; x.c[1] -= DT; x.c[2] = was; x.asb += was; } else if (x.c[2] > 0) { x.asb -= x.c[2]; x.c[2] = 0; } break; }
    case GAREN: if (!x.c[0] && x.hp < V(5) * x.maxhp) { x.c[0] = 1; shield(i, V(6) * x.recv, V(7)); } break;
    case KAYLE: if (x.c[0] > 0) { x.c[0] -= DT; if (x.c[0] <= 0) { x.range = x.d->range; int j = prim(i); if (j >= 0) { aoe(i, u[j].cell, (int)V(4), M(x, V(3)), MAGIC); hit(i, j, M(x, V(5)) * x.c[1], MAGIC, F_AB); } x.c[1] = 0; } } break;
    case SHYVANA: if (!x.c[0] && x.hp < V(3) * x.maxhp) { x.c[0] = 1; gainHp(x, V(4)); x.asb += V(5); } break;
    case THRESH: if (every(V(5))) { int b = -1, bd = -1; for (int j = 0; j < n; j++) if (u[j].alive && u[j].side != x.side && u[j].capT <= 0 && dist(i, j) > bd) { bd = dist(i, j); b = j; } if (b >= 0) captivate(i, b, V(6)); } break;
    case VAYNE: if (x.c[1] > 0) x.c[1] -= DT; break;
    case YUUMI: if (second) for (int j = 0; j < n; j++) if (u[j].alive && u[j].side != x.side && u[j].discs > 0) u[j].mr = std::max(0.f, u[j].mr - V(5)); break;
    case MUNDO: if (!x.c[1] && x.maxhp >= V(6)) { gainHp(x, x.maxhp * (V(7) - 1)); x.c[1] = 1; } break;
    case JANNA: if (x.c[0] > 0 && every(0.5f)) for (int j = 0; j < n; j++) if (u[j].side != x.side) hit(i, j, M(x, V(3)) * 0.5f / V(4), MAGIC, F_AB | F_DOT); break;
    case NUNU: if (every(3.2f)) { int j = prim(i); if (j >= 0) aoe(i, u[j].cell, x.c[0] > 1.5f ? 2 : 1, M(x, V(1)) * x.c[0], MAGIC); } if (second) { for (int k = 0; k < n; k++) if (u[k].side == x.side) heal(k, 0.008f * u[k].maxhp); } break;
    case PYKE: if (every(0.3f)) { float th = V(1) + V(0) * AP(x); for (int j = 0; j < n; j++) if (u[j].alive && u[j].side != x.side && u[j].hp < th * u[j].maxhp) { hit(i, j, A(x, V(2)), PHYS, F_AB); if (u[j].alive) { x.dealt += u[j].hp; u[j].hp = 0; die(j, i); } break; } } break;
    case RELL: if (!x.c[0] && x.hp < V(5) * x.maxhp) { x.c[0] = 1; x.manamax = std::max(20.f, x.manamax - V(6)); x.mana = std::min(x.mana, x.manamax); x.stun = 0; over(O_HEAL, i, i, x.maxhp / 5, 0.3f, 5); } break;
    case SMEECH: x.c[1] += DT; if (x.c[1] >= V(2) && x.castT <= 0) { x.c[1] = -std::max(1.2f, x.d->anim); x.castT = 0.3f; } break;
    case SONA: if (x.ad != 0 || x.asb != 0) { x.ap += x.ad + x.asb; x.ad = x.asb = 0; }      // Producer: both become ability power
      if (every(V(0)) && x.castT <= 0) { gainMana(x, V(1)); int o[MAX_UNITS], c = nearestN(i, x.cell, (int)V(3), o, 1 - x.side); for (int q = 0; q < c; q++) hit(i, o[q], M(x, V(2)), MAGIC, F_AB); c = nearestN(i, x.cell, (int)V(5), o, x.side, i); for (int q = 0; q < c; q++) shield(o[q], M(x, V(4)), 3); if (x.mana >= x.manamax) startCast(i); } break;
    case ZERI: break;
    case NIDALEE: if (x.c[0] > 0 && x.hp < 0.5f * x.maxhp) { x.c[0] = 0; x.manamax += V(7); x.range = 6; } break;
    default: break;
  }
}

void champNewTarget(int i) {
  U &x = u[i];
  if (x.d->script == CAMILLE && x.natk > 0 && x.tgt != (int)x.c[0] - 1) { hit(i, x.tgt, A(x, V(2)), PHYS, F_AB); }
  if (x.d->script == CAMILLE) x.c[0] = (float)x.tgt + 1;
}

// Returns true when the basic attack was replaced entirely.
bool champAttack(int i, int b) {
  U &x = u[i]; int o[MAX_UNITS], c;
  switch (x.d->script) {
    case GNAR: if (x.natk % 3 == 0) { hit(i, b, A(x, V(0)), PHYS, F_ATK); x.asb += V(1) * AP(x); return true; } return false;
    case OLAF: heal(i, V(0) * AP(x) + V(1) * x.maxhp); return false;
    case YUNARA: if (x.c[0] > 0) hit(i, b, (A(x, V(0)) + M(x, V(1))) * x.c[0], PHYS, F_ATK); return false;
    case ZIGGS: hit(i, b, M(x, V(2)), MAGIC, F_ATK); return false;
    case KAYLE: hit(i, b, M(x, V(0)), MAGIC, F_ATK); if (x.c[0] > 0) x.c[1]++; return false;
    case ASHE: if (x.c[0] > 0) { x.c[0]--; for (int k = 0; k < (int)V(3); k++) hit(i, b, A(x, V(4)), PHYS, F_ATK); if (x.c[0] <= 0) x.asb -= x.c[1]; return true; } return false;
    case GRAGAS: if (x.c[0] > x.age) hit(i, b, (M(x, V(4)) + V(3) * x.maxhp) * x.c[1], MAGIC, F_ATK); return false;
    case BARD: if (x.c[3] > 0) gainMana(x, V(3)); return false;
    case BRIAR: if (x.c[0] > 0) { x.c[0]--; hit(i, b, A(x, V(3)), PHYS, F_ATK); if (x.c[0] <= 0) x.asb -= V(4); return true; } return false;
    case KSANTE: if (x.bias) hit(i, b, V(5) * (x.armor + x.mr) * 0.5f, PHYS, F_ATK); return false;
    case KAISA: if (x.natk % (int)V(0) == 0) { c = inRange(u[b].cell, 2, 1 - x.side, o, b); for (int k = 0; k < (int)V(1); k++) hit(i, rng.uni() < 0.5f || !c ? b : o[rng.below(c)], A(x, V(2)) + M(x, V(3)), PHYS, F_AB); } return false;
    case GRAVES: if (x.c[0] > 0) {
        x.c[0]--; int m = (int)V(2); float d = A(x, V(3)) + M(x, V(4)); c = coneOf(i, b, 2, o); int live = countAlive(1 - x.side);
        for (int k = 0; k < m; k++) hit(i, k < 3 || c < 2 ? b : o[1 + rng.below(c - 1)], d, PHYS, F_ATK);
        if (countAlive(1 - x.side) < live) x.c[0]++; if (x.c[0] <= 0) x.asb -= x.c[1]; return true; } return false;
    case JHIN: {      // each shot calls a violin that joins from the next one; the fourth is empowered
      x.c[0]++; const float en = 1 + enc(x); bool full = x.c[1] >= V(6); int viol = full ? 3 : (int)x.c[0] - 1; if (full) x.range = 15;
      auto pierce = [&](float d) { if (!full) { hit(i, b, d, PHYS, F_ATK); return; } c = lineOf(i, b, 12, o); float w = 1; for (int q = 0; q < c; q++) { hit(i, o[q], d * w, PHYS, F_ATK); w = std::max(0.4f, w * (1 - V(3))); } };
      captivate(i, b, V(4));
      if (x.c[0] >= 4) { pierce((A(x, V(1)) + M(x, V(2))) * en); x.c[0] = 0; x.c[1]++; if (full) for (int k = 0; k < 3; k++) pierce(A(x, V(0)) * en); return true; }
      for (int k = 0; k < std::min(viol, 3); k++) pierce(A(x, V(0)) * en);
      return false; }
    case LOCKE: hit(i, b, M(x, V(0)) * (1 + V(3) * nails(b)), MAGIC, F_ATK); return false;
    case SHYVANA: if (x.c[0] > 0 && ++x.c[1] >= 3) { x.c[1] = 0; aoe(i, u[b].cell, 1, M(x, V(6)), MAGIC); } return false;
    case VAYNE: if (x.c[0] > 0) { x.c[0]--; hit(i, b, A(x, V(1)), PHYS, F_ATK); hit(i, b, V(2) * u[b].maxhp, TRUE_DMG, F_ATK); return true; } return false;
    case YONE: return false;
    case APHELIOS:
      if (x.natk % (int)V(7) == 0 && x.c[0] < V(8)) { x.c[0]++; if (x.c[0] >= V(8)) { x.ad += V(10); x.range = 15; } }
      if (x.c[0] > 0) hit(i, b, A(x, V(6)) * x.c[0], PHYS, F_ATK); return false;
    case MUNDO: if (x.c[1] > 0) hit(i, b, V(8) + V(9) * x.maxhp, MAGIC, F_ATK); return false;
    case GWEN: hit(i, b, M(x, V(0)), MAGIC, F_ATK); c = coneOf(i, b, 2, o); for (int q = 1; q < c; q++) hit(i, o[q], M(x, V(1)), MAGIC, F_ATK); return false;
    case MORDEKAISER: if (x.c[0] > 0) { hit(i, b, M(x, V(5)), MAGIC, F_ATK); aoe(i, u[b].cell, (int)V(7), M(x, V(6)), MAGIC, b); return true; } return false;
    case RELL: if (x.c[0] > 0 && x.natk % 3 == 0) { float v = V(7 + std::min(2, x.star)) * (x.armor + x.mr + buff(x, S_ARMOR) + buff(x, S_MR)); c = lineOf(i, b, 3, o); for (int q = 0; q < c; q++) hit(i, o[q], v, MAGIC, F_AB); } return false;
    case SMEECH: x.c[0] += V(0) + rng.uni() * (V(1) - V(0)); return false;
    case TEEMO: viral(i, b, M(x, V(0))); return false;
    case TWISTEDFATE: if (x.c[0] > 0) {
        x.c[0]--; hit(i, b, M(x, V(1)), MAGIC, F_ATK); c = nearestN(i, u[b].cell, 2, o, 1 - x.side, b); for (int q = 0; q < c; q++) hit(i, o[q], M(x, V(2)), MAGIC, F_ATK);
        if (x.c[0] <= 0) { x.asb -= V(0); x.lockT = 0; } return true; } return false;
    default: return false;
  }
}
void viral(int i, int j, float v) { U &b = u[j]; if (!b.alive) return; b.venom = std::max(b.venom, v); b.venomR = 15; b.venomSrc = i; }       // refreshes, does not stack
int nails(int b) const { return u[b].nail; }

void champDamaged(int bi, int ai, float v, int fl) {
  U &x = u[bi]; (void)ai;
  if (x.d->script == EKKO) { x.c[0] += V(1) * v; x.c[1] = x.c[0] / V(2); }
  else if (x.d->script == VAYNE && x.c[1] <= 0 && (fl & F_ATK)) tumble(x);
}
void tumble(U &x) { x.c[1] = V(5); addBuff(x, S_DR, std::min(0.9f, V(3) * AP(x)), V(4)); uint64_t m = hex().neigh[x.cell] & ~occ & ALL; if (m && x.range > 1) moveTo(x, nth(m)); }

void onDeath(int i, int by) {
  U &x = u[i]; (void)by;
  if (x.discs > 0) for (int j = 0; j < n; j++) if (u[j].alive && u[j].d->script == YUUMI && u[j].side != x.side) { int o[MAX_UNITS]; if (nearestN(j, x.cell, 1, o, x.side)) { u[o[0]].discs += x.discs; u[o[0]].discDmg += x.discDmg; } break; }
  if (x.venom > 0 && x.venomSrc >= 0 && u[x.venomSrc].d->script == TEEMO) {     // infected enemies burst onto a neighbour
    int s = x.venomSrc, o[MAX_UNITS]; float b = u[s].d->p[1][u[s].star] * AP(u[s]), q = u[s].d->p[0][u[s].star] * AP(u[s]);
    if (nearestN(s, x.cell, 1, o, x.side)) { int c0 = u[o[0]].cell, w[MAX_UNITS], c = inRange(c0, 1, x.side, w); for (int k = 0; k < c; k++) { viral(s, w[k], q); hit(s, w[k], b, MAGIC, F_AB | F_DOT); } }
  }
}

void champCast(int i) {
  actor = i;
  U &x = u[i]; int tg = prim(i), o[MAX_UNITS], c; if (tg < 0) return;
  const bool first = x.casts == 1; const float en = enc(x); const int foe = 1 - x.side;
  auto mag = [&](int j, float v) { return hit(i, j, v, MAGIC, F_AB); };
  auto phy = [&](int j, float v) { return hit(i, j, v, PHYS, F_AB); };
  switch (x.d->script) {
    // ---- 1 cost
    case ELISE: { if (first) gainHp(x, M(x, V(0))); else heal(i, M(x, V(1))); int e = topDamage(foe); if (e < 0) e = tg; e = firstHit(i, e); stun(e, V(2)); mag(e, M(x, V(3))); break; }
    case KATARINA: c = inRange(x.cell, 1, foe, o); for (int q = 0; q < c; q++) { captivate(i, o[q], V(2)); mag(o[q], M(x, V(0))); } captivate(i, tg, V(2)); mag(tg, M(x, V(1))); break;
    case KAYN: { dashTo(i, tg); float v = A(x, V(0)) + M(x, V(1)); c = lineOf(i, tg, V(4), o); for (int q = 0; q < c; q++) { phy(o[q], v); if (x.c[0] > 0) mag(o[q], v * V(3)); } break; }
    case KOBUKO: over(O_HEAL, i, i, M(x, V(0)) + V(1) * x.maxhp, 1, (int)V(2)); break;
    case LILLIA: heal(i, M(x, V(0))); c = inRange(u[tg].cell, 1, foe, o); for (int q = 0; q < c; q++) { weaken(u[o[q]], V(2) * 0.01f, V(3)); mag(o[q], M(x, V(1))); } break;
    case NEEKO: for (int q = 0; q < (int)V(1); q++) { int j = prim(i); if (j >= 0) mag(j, M(x, V(0))); } if (en > 0) { int j = prim(i); if (j >= 0) mag(j, M(x, V(0)) * en); } break;
    case SETT: heal(i, M(x, V(1)) + V(2) * x.maxhp); phy(tg, V(3) * x.maxhp); phy(tg, V(3) * x.maxhp); break;
    case TARIC: { shield(i, M(x, V(0)), V(1)); int a = lowestAlly(i, true); if (a >= 0) shield(a, M(x, V(0)), V(1)); break; }
    case VARUS: { float v = A(x, V(0)) + M(x, V(1)); int cell = u[tg].cell; for (int r = 0; r < (en > 0 ? 2 : 1); r++) { float w = r ? v * en : v; c = inRange(cell, 1, foe, o, tg); phy(tg, w); for (int q = 0; q < c; q++) { slowIt(u[o[q]], V(3) * 0.01f, V(4)); phy(o[q], w * V(2)); } } slowIt(u[tg], V(3) * 0.01f, V(4)); break; }
    case YUNARA: x.c[0]++; break;
    case ZIGGS: { int cell = u[tg].cell; mag(tg, M(x, V(0))); aoe(i, cell, 1, M(x, V(1)), MAGIC, tg); break; }
    case ZOE: { int f = farthest(i); c = lineOf(i, f, 12, o, 0.5f); int j = f; for (int q = 1; q < c; q++) if (dist(i, o[q]) < dist(i, j)) j = o[q]; float v = M(x, V(0)); for (int z = 0; z < 3 && j >= 0 && v > 20; z++) { float h = u[j].hp + u[j].shield, d = mag(j, v); if (u[j].alive) break; v *= std::max(0.f, 1 - h / std::max(1.f, d)); j = nearestN(i, u[j].cell, 1, o, foe) ? o[0] : -1; } break; }
    // ---- 2 cost
    case ANNIE: shield(i, M(x, V(0)), V(1)); c = coneOf(i, tg, 2, o); for (int q = 0; q < c; q++) { burn(i, u[o[q]], V(3)); mag(o[q], M(x, V(2))); } break;
    case ASHE: if (x.c[0] > 0) x.asb -= x.c[1]; x.c[0] = V(2); x.c[1] = V(0) + V(1) * AP(x); x.asb += x.c[1]; break;
    case CAMILLE: c = coneOf(i, tg, 2, o); for (int q = 0; q < c; q++) phy(o[q], A(x, V(0)) + M(x, V(1))); break;
    case EZREAL: { float v = (A(x, V(0)) + M(x, V(1))) * (x.bias ? 1 + V(3) : 1); int r = x.bias && x.casts % 3 == 0 ? 2 : 1, cell = u[tg].cell; phy(tg, v); aoe(i, cell, r, v * V(2), PHYS, tg); if (en > 0) { phy(tg, v * en); aoe(i, cell, 1, v * V(2) * en, PHYS, tg); } break; }
    case GRAGAS: { float k = 1; for (int j = 0; j < n; j++) if (u[j].side == x.side && u[j].star >= 2 && has1(u[j], TS_KDA)) k += V(5); over(O_HEAL, i, i, (M(x, V(2)) + V(1) * x.maxhp) * k, 1, (int)V(0)); x.c[0] = x.age + V(0); x.c[1] = k; break; }
    case ILLAOI: heal(i, M(x, V(0))); c = lineOf(i, tg, 2, o); for (int q = 0; q < c; q++) mag(o[q], M(x, V(1))); break;
    case JAX: { float d = mag(tg, M(x, V(0))); heal(i, V(1) * d); x.asb += V(2); if (edm(x)) { c = nearestN(i, x.cell, (int)V(3), o, foe); int w[MAX_UNITS]; for (int q = 0; q < c; q++) { if (!u[o[q]].alive) continue; int k = lineOf(i, o[q], 12, w); std::sort(w, w + k, [&](int a, int b) { return dist(i, a) < dist(i, b); }); float f = M(x, V(4)); for (int z = 0; z < k; z++) { mag(w[z], f); f *= 1 - V(5); } } } break; }
    case KARTHUS: { float v = M(x, V(0)); for (int z = 0; z < 4; z++) { int j = prim(i); if (j < 0) break; mag(j, v); if (u[j].alive) break; v *= V(1); } break; }
    case LUCIAN: { uint64_t m = hex().neigh[x.cell] & ~occ & ALL; if (m) moveTo(x, nth(m)); float v = A(x, V(0)) + M(x, V(1)); phy(tg, v); int j = prim(i); if (j >= 0) phy(j, v); if (en > 0 && (j = prim(i)) >= 0) phy(j, v * en); break; }
    case LULU: { int b = -1; if (x.casts % 2) { float bs = -1; for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == x.side && j != i && u[j].role != TANK) { float s = u[j].items * 5 + u[j].cost + rng.uni(); if (s > bs) { bs = s; b = j; } } if (b < 0) b = i; float as = V(0) + V(1) * AP(x); fading(u[b], S_AS, as, V(2)); u[b].onhit = M(x, V(3)); u[b].onhitT = V(2); }
      else { b = lowestAlly(i); float h = M(x, V(4)); gainHp(u[b], h); u[b].grown += h; u[b].grownT = V(5); over(O_AURA, i, b, M(x, V(6)), 1, (int)V(5)); } break; }
    case LUX: { float v = M(x, V(0)); c = nearestN(i, u[tg].cell, 1, o, foe, tg); mag(tg, v); if (!u[tg].alive) x.mana += V(2); if (c) { mag(o[0], M(x, V(1))); if (!u[o[0]].alive) x.mana += V(2); } break; }
    case NASUS: { int nt = (int)V(1); over(O_HEAL, i, i, M(x, V(2)), 1, nt); c = inRange(x.cell, (int)V(0), x.side, o, i); for (int q = 0; q < c; q++) over(O_HEAL, i, o[q], M(x, V(3)), 1, nt); c = inRange(x.cell, (int)V(0), foe, o); for (int q = 0; q < c; q++) if (u[o[q]].maxhp < x.maxhp) captivate(i, o[q], V(1)); Over &z = over(O_ZONE, i, -1, M(x, V(4)), 1, nt); z.cell = (int8_t)x.cell; z.radius = (int8_t)V(0); break; }
    case QIYANA: { int ring = rng.below(3); dashTo(i, tg); float v = (A(x, V(0)) + M(x, V(1))) * (ring == 0 ? 1 + V(3) : 1), d = 0; c = lineOf(i, tg, 2, o); for (int q = 0; q < c; q++) d += phy(o[q], q ? v * V(2) : v); if (ring == 1) heal(i, d * V(4)); if (ring == 2) x.mana += V(5); break; }
    case RENATA: { float v = M(x, V(0)); auto hold = [&](int j) { captivate(i, j, u[j].star < x.star ? V(6) : V(5)); }; hold(tg); venomAdd(i, tg, v * V(2), V(1)); c = nearestN(i, u[tg].cell, (int)V(4), o, foe, tg); for (int q = 0; q < c; q++) { hold(o[q]); venomAdd(i, o[q], v * V(3), V(1)); } break; }
    case RENEKTON: gainHp(x, M(x, V(0))); aoe(i, x.cell, 1, A(x, V(1)) + V(2) * x.maxhp, PHYS); break;
    case SAMIRA: volley(i, tg, (int)V(0), A(x, V(1)) + M(x, V(2)), PHYS, 1.2f, 1, 1); break;
    case SERAPHINE: {      // notes stream for 2.5 seconds while she goes on attacking; champions with three stars make her a Rising Star, then a Superstar
      over(O_HIT, i, tg, M(x, V(0)) / 10, 0.25f, 10).mode = M_CURRENT; int fans = 0; for (int j = 0; j < n; j++) if (u[j].side == x.side && !u[j].summon && u[j].star >= 2) { bool seen = false; for (int k = 0; k < j; k++) seen |= u[k].side == x.side && u[k].d == u[j].d && u[k].star >= 2; fans += !seen; }
      if (fans >= 1) { Over &z = over(O_HIT, i, tg, M(x, V(1)), 2.5f / V(2), (int)V(2)); z.mode = M_SPREAD; z.pct = 0; z.radius = 2; } if (fans >= (int)V(4)) { c = inRange(x.cell, 15, foe, o); for (int q = 0; q < c; q++) mag(o[q], M(x, V(3))); } break; }
    case TRISTANA: { c = nearestN(i, u[tg].cell, 3, o, foe); float v = A(x, V(0)) + M(x, V(1)); for (int q = 0; q < 3; q++) phy(o[q % c], v * (q == 2 ? V(2) : 1)); break; }
    // ---- 3 cost
    case AMUMU: heal(i, M(x, V(0))); c = nearestN(i, x.cell, (int)V(2), o, foe); for (int q = 0; q < c; q++) { stun(o[q], V(3)); mag(o[q], M(x, V(1))); } break;
    case BARD: { c = lineOf(i, tg, 8, o, 0.9f); float w = 1; for (int q = 0; q < c; q++) { mag(o[q], M(x, V(0)) * w); w = std::max(V(2), w * (1 - V(1))); } break; }
    case BRAUM: shield(i, M(x, V(0)) + V(1) * x.maxhp, V(2)); c = inRange(x.cell, 1, foe, o); for (int q = 0; q < c; q++) { stun(o[q], V(4)); mag(o[q], M(x, V(3))); } break;
    case BRIAR: { heal(i, M(x, V(0))); int f = farthest(i, (int)V(5)); if (f < 0) f = tg; dashTo(i, f); aoe(i, u[f].cell, 1, A(x, V(1)), PHYS); if (x.c[0] <= 0) x.asb += V(4); x.c[0] = V(2); break; }
    case DRAVEN: { int cell = u[tg].cell; phy(tg, A(x, V(0))); Over &z = over(O_SPLITZONE, i, -1, A(x, V(1)) + M(x, V(2)), 1, (int)V(3), PHYS); z.cell = (int8_t)cell; z.radius = 1; z.next = t + 0.3f; break; }
    case EKKO: heal(i, x.c[0] + M(x, V(0))); x.c[0] = 0; mag(tg, M(x, V(3))); break;
    case EVELYNN: c = halfCircle(i, tg, o); x.shred0 = V(3); mag(tg, M(x, V(0))); for (int q = 0; q < c; q++) mag(o[q], M(x, V(1))); x.shred0 = 0; break;
    case GALIO: { shield(i, M(x, V(0)) + V(1) * x.maxhp, V(2)); int e = topDamage(foe); if (e < 0) e = tg; stun(e, V(4)); mag(e, M(x, V(3))); break; }
    case KSANTE: shield(i, M(x, V(0)), V(1)); c = lineOf(i, tg, 2.5f, o); for (int q = 0; q < c; q++) stun(o[q], V(2)); phy(tg, A(x, V(3))); c = inRange(x.cell, 2, foe, o); for (int q = 0; q < c; q++) u[o[q]].tgt = hex().dist[u[o[q]].cell][x.cell] <= u[o[q]].range ? i : u[o[q]].tgt; break;
    case KAISA: x.asb += V(4); break;
    case MALZAHAR: { volley(i, tg, 4, M(x, V(0)) / 4, MAGIC, V(1), 1, 1); int cell = u[tg].cell; c = inRange(cell, 1, foe, o); for (int q = 0; q < c; q++) shredMR(u[o[q]], V(3) * 0.01f, V(4)); Over &z = over(O_ZONE, i, -1, M(x, V(2)), V(1) / 4, 4); z.cell = (int8_t)cell; z.radius = 1; break; }
    case SENNA: { float v = A(x, V(0)) + M(x, V(1)); if ((int)x.c[0] - 1 == tg) { phy(tg, v * V(2)); x.amp += V(3); x.c[0] = 0; } else { phy(tg, v); x.c[0] = u[tg].alive ? (float)tg + 1 : 0; } break; }
    case SWAIN: if (first) { gainHp(x, M(x, V(0))); x.c[0] = 1; x.c[1] = V(2); } else { heal(i, M(x, V(1))); x.c[1] += V(3); } break;
    case SYNDRA: {      // bounces to the enemy behind the target with the fewest items; with nobody behind, to the nearest
      const Hex &H = hex(); float dx = H.x[u[tg].cell] - H.x[x.cell], dy = H.y[u[tg].cell] - H.y[x.cell]; int b = -1; float bs = 1e9f; for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == foe && j != tg) { bool back = (H.x[u[j].cell] - H.x[u[tg].cell]) * dx + (H.y[u[j].cell] - H.y[u[tg].cell]) * dy > 0; float s = (back ? 0 : 1000) + (back ? 100 * u[j].items : 0) + dist(tg, j); if (s < bs) { bs = s; b = j; } }
      mag(tg, M(x, V(0))); if (b >= 0) mag(b, M(x, V(1))); break; }
    case TIBBERS: shield(i, M(x, V(0)), V(1)); if (x.c[0] > 0) x.c[1] = V(6); break;
    case VIEGO: volley(i, tg, (int)(V(0) + x.c[3]), A(x, V(1)) + M(x, V(2)), PHYS, 0.6f, 1, 1); break;
    // ---- 4 cost
    case AHRI: { int k = (int)x.c[0]; if (k < (int)V(4)) volley(i, tg, k, M(x, V(0)), MAGIC, 0.6f, 1, 1); else {      // the flow state starts with a full set of fox-fires
        mag(tg, M(x, V(1))); int j = prim(i); if (j >= 0) volley(i, j, k, M(x, V(0)), MAGIC, 0.6f, 0.4f, (int)V(5)); } x.c[0] = std::min(V(4), x.c[0] + V(2)); break; }
    case ALISTAR: heal(i, M(x, V(0)) * (1 + V(1) * missing(x))); c = inRange(u[tg].cell, (int)V(3), foe, o); for (int q = 0; q < c; q++) { stun(o[q], V(4)); mag(o[q], M(x, V(2))); } break;
    case ALUNE: { int cell = u[tg].cell; mag(tg, M(x, V(0))); if (!u[tg].alive && u[tg].hp < 0) { float over = -u[tg].hp; c = nearestN(i, cell, (int)V(5), o, foe); for (int q = 0; q < c; q++) mag(o[q], over / c); } c = inRange(cell, (int)V(2), foe, o); float v = M(x, V(1)); for (int q = 0; q < c; q++) mag(o[q], v / c); if (x.bias) for (int q = 0; q < (int)V(3); q++) { int j = prim(i); if (j >= 0) mag(j, M(x, V(4))); } break; }
    case AURORA: { int best = tg, bc = 0; for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == foe) { int w[MAX_UNITS], k = lineOf(i, j, 12, w, 1.1f); if (k > bc) { bc = k; best = j; } } c = lineOf(i, best, 12, o, 1.1f); std::sort(o, o + c, [&](int a, int b) { return u[a].hp > u[b].hp; }); for (int q = 0; q < c; q++) mag(o[q], M(x, q < 2 ? V(0) : V(1))); break; }
    case GAREN: heal(i, M(x, V(0)) + V(1) * x.maxhp); c = lineOf(i, tg, 10, o, 1.1f); for (int q = 0; q < c; q++) { weaken(u[o[q]], V(3) * 0.01f, V(4)); phy(o[q], A(x, V(2))); } break;
    case GRAVES: if (x.c[0] <= 0) { x.c[1] = V(1); x.asb += V(1); } x.c[0] += V(0); dashTo(i, tg); break;
    case JINX: volley(i, tg, (int)(V(0) + (x.asb + buff(x, S_AS)) / V(4)), A(x, V(1)) + M(x, V(2)), PHYS, 1.8f, V(3), 2); break;
    case KAYLE: x.c[0] = V(1); x.c[1] = 0; addBuff(x, S_AS, V(2), V(1)); x.range = 15; break;
    case LEONA: shield(i, M(x, V(0)), V(1)); c = inRange(x.cell, (int)V(4), foe, o); if (!c) c = nearestN(i, x.cell, 3, o, foe); for (int q = 0; q < (int)V(2); q++) { int j = o[q % c]; u[j].mr = std::max(0.f, u[j].mr - V(5)); mag(j, M(x, V(3))); } break;
    case LOCKE: { int f = farthest(i, (int)V(4)); if (f < 0) f = tg; for (int k = 0; k < 3; k++) { c = lineOf(i, f, V(4), o, 1.1f); for (int q = 0; q < c; q++) { if (!u[o[q]].alive) continue; u[o[q]].nail++; mag(o[q], M(x, V(1)) * (1 + V(3) * nails(o[q]))); } } dashTo(i, f); if (!u[f].alive) f = prim(i); if (f >= 0) { mag(f, M(x, V(2)) * (1 + V(3) * nails(f))); x.tgt = -1; } break; }
    case MEL: { c = nearestN(i, u[tg].cell, (int)V(0), o, foe); int m = (int)V(1); float v = M(x, V(2)); for (int k = 0; k < m; k++) { int q = rng.uni() < V(3) || c < 2 ? 0 : 1 + rng.below(c - 1); if (!u[o[q]].alive) { int j = prim(i); if (j < 0) break; o[q] = j; } int j = o[q]; mag(j, v * (1 + V(4) * (u[j].blues / (int)V(5)))); u[j].blues++; } break; }
    case SHYVANA: shield(i, M(x, V(0)) + V(1) * x.maxhp, V(2)); break;
    case THRESH: { heal(i, M(x, V(0))); addBuff(x, S_DR, V(4), V(2)); c = nearestN(i, x.cell, (int)V(3), o, foe); float v = M(x, V(1)); for (int q = 0; q < c; q++) { over(O_HIT, i, o[q], v / 6, V(2) / 6, 6); } x.maxhp += v * c; over(O_HEAL, i, i, v * c / 6, V(2) / 6, 6); break; }
    case VAYNE: x.c[0] = V(0); tumble(x); break;
    case WUKONG: { over(O_HEAL, i, i, (M(x, V(0)) + V(1) * x.maxhp) * 0.5f, 0.3f, 2); float got = 0; c = inRange(x.cell, 2, foe, o); for (int q = 0; q < c; q++) { int hits = std::min(4, (int)V(2) / std::max(1, c) + 1); for (int k = 0; k < hits; k++) { u[o[q]].armor = std::max(0.f, u[o[q]].armor - V(3)); u[o[q]].mr = std::max(0.f, u[o[q]].mr - V(3)); got += V(3); phy(o[q], A(x, V(4))); } } x.armor += got; x.mr += got; break; }
    case XAYAH: volley(i, tg, (int)V(0), A(x, V(1)) + M(x, V(2)), PHYS, 1.0f, 1, 1).rend = V(3); break;
    case YASUO: if (x.casts % (int)V(4) == 0) { int cell = u[tg].cell; stun(tg, V(5)); phy(tg, A(x, V(1))); aoe(i, cell, (int)V(6), A(x, V(2)) + M(x, V(3)), PHYS); } else { dashTo(i, tg); c = lineOf(i, tg, V(7), o); for (int q = 0; q < c; q++) phy(o[q], A(x, V(0))); } break;
    case YONE: { bool ap = AP(x) > AD(x); float k = ap ? AP(x) : AD(x); int ty = ap ? MAGIC : PHYS, m = (int)(V(0) + (x.bias ? V(5) : 0)); volley(i, tg, m, V(1) * k, ty, 1.0f, V(4), 2, x.bias ? V(6) : 0); Over &z = over(O_HIT, i, tg, V(2) * k, 1.05f, 1, ty); z.mode = M_CURRENT; z.pen = x.bias ? V(6) : 0; break; }
    case YORICK: { float h = M(x, V(0)) + V(1) * x.maxhp; heal(i, h * 0.4f); over(O_HEAL, i, i, h * 0.2f, 0.7f, 3); Over &z = over(O_ZONE, i, -1, M(x, V(3)), 1, 3); z.cell = (int8_t)x.cell; z.radius = (int8_t)V(2); Over &y = over(O_ZONE, i, -1, M(x, V(4)), 3, 1); y.cell = (int8_t)x.cell; y.radius = (int8_t)V(2); c = inRange(x.cell, (int)V(2), foe, o); for (int q = 0; q < c; q++) slowIt(u[o[q]], V(5) * 0.01f, V(6) + 2); break; }
    case YUUMI: for (int r = 0; r < (en > 0 ? 2 : 1); r++) { float v = M(x, V(0)) * (r ? en : 1); int j = prim(i); if (j < 0) break; u[j].discs++; u[j].discDmg += v; mag(j, v); if (u[j].alive && u[j].discs > V(1)) { float all = u[j].discDmg; u[j].discs = 0; u[j].discDmg = 0; c = nearestN(i, u[j].cell, (int)V(4), o, foe, j); mag(j, all * V(2)); for (int q = 0; q < c; q++) mag(o[q], all * V(3) / c); } } break;
    case ZAC: { dashTo(i, tg); c = inRange(x.cell, (int)V(6), foe, o); for (int q = 0; q < c; q++) { stun(o[q], V(5)); mag(o[q], M(x, V(4))); } break; }
    // ---- 5 cost
    case AKALI_KDA: { int f = farthest(i); c = lineOf(i, f, 12, o, 0.9f); float v = A(x, V(0)) + M(x, V(1)); for (int q = 0; q < c; q++) { u[o[q]].vuln = V(2) * 0.01f; u[o[q]].vulnT = 99; phy(o[q], v); } dashTo(i, f); if (x.casts % (int)V(4) == 0) for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == foe && u[j].vulnT > 0) phy(j, v * V(3)); break; }
    case AKALI_TD: { addBuff(x, S_DR, V(3), V(5)); x.untT = V(5); mag(tg, M(x, V(0)) * (u[tg].role == TANK ? V(1) : 1)); c = inRange(u[tg].cell, (int)V(4), foe, o); float v = M(x, V(2)); for (int q = 0; q < c; q++) mag(o[q], v / c); break; }
    case APHELIOS: { c = nearestN(i, u[tg].cell, (int)V(2), o, foe); float v = A(x, V(0)) + M(x, V(1)); int cell[3]; for (int q = 0; q < c; q++) { cell[q] = u[o[q]].cell; phy(o[q], v); } for (int q = 0; q < c; q++) aoe(i, cell[q], 2, v * V(5), PHYS, o[q]); addBuff(x, S_AS, V(3), V(4)); break; }
    case BARON: { c = inRange(x.cell, 15, foe, o); for (int q = 0; q < c; q++) { stun(o[q], V(2)); phy(o[q], A(x, V(0)) / c); mag(o[q], M(x, V(1)) / c); if (first) { u[o[q]].ad -= V(5); u[o[q]].ap -= V(5); u[o[q]].asb -= V(5); u[o[q]].crit -= V(5); x.ad += V(5); x.ap += V(5); x.asb += V(5); x.crit += V(5); } } int j = prim(i); if (j >= 0) { Over &z = over(O_HIT, i, j, A(x, V(3)), 0.25f, 8 * (int)V(4), PHYS); z.mode = M_SPREAD; z.pct = 0.4f; z.radius = 15; } break; }
    case MUNDO: { float h = V(0) + V(1) * x.maxhp; heal(i, h * 0.4f); int k = (int)V(2); over(O_HEAL, i, i, h * 0.6f / k, 1, k); Over &z = over(O_AURA, i, -1, M(x, V(3)) + V(4) * x.maxhp, 1, k); z.radius = (int8_t)V(5); break; }
    case GWEN: { int row = u[tg].cell / COLS; c = 0; for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == foe && u[j].cell / COLS == row) o[c++] = j; for (int q = 0; q < c; q++) mag(o[q], M(x, V(2)) + M(x, V(3)) / c); if (c <= 1) x.mana += V(4); break; }
    case JANNA: c = nearestN(i, u[tg].cell, (int)V(0), o, foe); for (int q = 0; q < c; q++) mag(o[q], M(x, V(1))); if (x.casts == (int)V(2)) x.c[0] = 1; break;
    case LEESIN: { int k = (int)(V(4) + V(5) * (x.casts - 1)); float v = A(x, V(0)) + M(x, V(1)); for (int m = 0; m < std::min(k, 9); m++) { int j = prim(i); if (j < 0) break; int cell = u[j].cell, kind = m % 3; if (kind == 0) { phy(j, v); aoe(i, cell, 2, v * V(6), PHYS, j); } else if (kind == 1) { stun(j, V(8)); phy(j, v * V(2)); aoe(i, cell, 1, v * V(2) * V(7), PHYS, j); } else { bool mark = (int)x.c[0] - 1 == j; phy(j, v * V(3)); if (mark) { hit(i, j, v * V(3) * V(9), TRUE_DMG, F_AB); x.c[0] = 0; } else x.c[0] = (float)j + 1; } } break; }
    case MISSFORTUNE: { float v = A(x, V(0)) + M(x, V(1)), w = 1; int j = tg; for (int k = 0; k < (int)V(4); k++) { if (j < 0) break; phy(j, v * w); w = std::max(V(3), w * (1 - V(2))); c = inRange(u[j].cell, 15, foe, o, j); j = c ? o[rng.below(c)] : (u[j].alive ? j : -1); } break; }
    case MORDEKAISER: { addBuff(x, S_DR, V(9), 1); c = lineOf(i, tg, 12, o, 1.6f); std::sort(o, o + c, [&](int a, int b) { return dist(i, a) < dist(i, b); }); for (int q = 0; q < c; q++) { bool y = q < (int)V(2); mag(o[q], M(x, V(0)) * (y ? 1 + V(1) : 1)); if (y && u[o[q]].alive) { stun(o[q], V(3)); uint64_t m = hex().within[x.cell][2] & ~occ & ALL; if (m && dist(i, o[q]) > 2) moveTo(u[o[q]], nth(m)); } } if (!x.c[0]) { x.c[0] = 1; x.vamp += V(4); x.range += (int)V(8); x.manamax = 0; } break; }
    case NIDALEE: if (x.hp > V(8) * x.maxhp) { if (!x.c[0]) { x.c[0] = 1; x.manamax -= V(7); x.range = 1; } dashTo(i, tg); for (int k = 0; k < (int)V(2); k++) { c = inRange(x.cell, 2, foe, o); int j = c ? o[rng.below(c)] : prim(i); if (j < 0) break; mag(j, M(x, V(0)) * (1 + V(1) * k)); } } else { heal(i, M(x, V(3))); int cell = u[tg].cell; mag(tg, M(x, V(4))); for (int k = 0; k < (int)V(6); k++) aoe(i, cell, 1, M(x, V(5)), MAGIC); } break;
    case NUNU: x.c[0] += V(2); if (x.casts == 5) for (int j = 0; j < n; j++) if (u[j].side == x.side) u[j].asb += 1.25f; break;
    case PYKE: { int cell = u[tg].cell; c = inRange(cell, 2, foe, o, tg); phy(tg, A(x, V(2))); const Hex &H = hex(); for (int q = 0; q < c; q++) { float dx = H.x[u[o[q]].cell] - H.x[cell], dy = H.y[u[o[q]].cell] - H.y[cell]; if (std::fabs(std::fabs(dx) * 0.866f - std::fabs(dy) * 0.5f) < 0.45f) phy(o[q], A(x, V(3))); } break; }      // two crossing lines
    case RAKAN: { int best = tg, bc = 0; for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == foe) { int k = inRange(u[j].cell, 1, foe, o); if (k > bc) { bc = k; best = j; } } dashTo(i, best); c = inRange(u[best].cell, 1, foe, o); float v = M(x, V(1)); int m = (int)V(0) + (int)(V(0) * V(5) * V(4)); for (int k = 0; k < m; k++) mag(o[k % c], v); c = inRange(u[best].cell, 2, foe, o); for (int q = 0; q < c; q++) { stun(o[q], V(2)); mag(o[q], v * 0.5f); } break; }
    case RELL: { float r = x.armor + x.mr + buff(x, S_ARMOR) + buff(x, S_MR); if (!x.c[0]) { shield(i, M(x, V(0)), V(1)); Over &z = over(O_AURA, i, -1, r * V(2), 1, (int)V(1)); z.radius = 2; } else { mag(tg, r * V(2) * V(3)); c = inRange(u[tg].cell, 2, foe, o); for (int q = 0; q < c; q++) mag(o[q], r * V(2) * V(4) / c); } break; }
    case SMEECH: { shield(i, M(x, V(3)), V(4)); aoe(i, x.cell, 2, A(x, V(5)), PHYS); for (int k = 0; k < (int)V(6); k++) { int j = prim(i); if (j < 0) break; phy(j, A(x, V(7) + V(8) * x.c[0])); } x.c[0] = 0; break; }
    case SONA: { c = inRange(x.cell, 15, foe, o); for (int q = 0; q < c; q++) { stun(o[q], V(7)); mag(o[q], M(x, V(6)) / c); } c = inRange(x.cell, 15, x.side, o); for (int q = 0; q < c; q++) shield(o[q], M(x, V(8)) / c, V(9)); break; }
    case TALIYAH: if (x.casts % (int)V(2) == 0) { c = lineOf(i, tg, 12, o, 1.0f); for (int q = 0; q < c; q++) { stun(o[q], V(5)); mag(o[q], M(x, V(3)) + V(4) * AP(x) * u[o[q]].maxhp); } } else { for (int k = 0; k < (int)V(1); k++) { int j = prim(i); if (j >= 0) mag(j, M(x, V(0))); } if (en > 0) { int j = prim(i); if (j >= 0) mag(j, M(x, V(0)) * en); } } break;
    case TEEMO: { int best = tg, bc = 0; for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == foe) { int k = inRange(u[j].cell, 2, foe, o); if (k > bc) { bc = k; best = j; } } int cell = u[best].cell; c = inRange(cell, 3, foe, o); for (int q = 0; q < c; q++) { float d = hex().dist[cell][u[o[q]].cell]; viral(i, o[q], M(x, V(0))); mag(o[q], M(x, V(2)) * (1 - V(3) * d)); } break; }
    case TWISTEDFATE: if (x.c[0] <= 0) x.asb += V(0); x.c[0] = 5; x.lockT = 20; break;
    case VI: { shield(i, M(x, V(0)), V(1)); c = nearestN(i, x.cell, (int)V(3), o, x.side, i); for (int q = 0; q < c; q++) shield(o[q], M(x, V(2)), V(1)); int k = (int)V(4) + (edm(x) ? (int)V(8) : 0); float d = 0; for (int m = 0; m < k; m++) { int j = prim(i); if (j < 0) break; int cell = u[j].cell; d += phy(j, A(x, V(5))); c = inRange(cell, 2, foe, o, j); for (int q = 0; q < c; q++) d += phy(o[q], A(x, V(6))); } if (edm(x)) heal(i, d * V(7)); break; }
    case VLADIMIR: if (x.casts % (int)V(4) == 0) { int cell = u[tg].cell; c = inRange(cell, 15, foe, o); for (int q = 0; q < c; q++) mag(o[q], M(x, V(5)) * std::max(0.01f, 1 - V(6) * hex().dist[cell][u[o[q]].cell])); } c = nearestN(i, x.cell, (int)V(2), o, foe); for (int q = 0; q < c; q++) { captivate(i, o[q], V(3)); mag(o[q], M(x, V(1))); } break;
    case ZERI: { float v = A(x, V(1)) + M(x, V(2)); for (int k = 0; k < (int)V(0); k++) { int j = prim(i); if (j < 0) break; c = lineOf(i, j, 12, o); for (int q = 0; q < c; q++) { x.shred0 = V(3); phy(o[q], v); } x.shred0 = 0; if (k % 2 && x.alive && u[j].alive) { x.tgt = j; attack(i); if (!x.alive) break; } } break; }
    default: break;
  }
}
#undef V
