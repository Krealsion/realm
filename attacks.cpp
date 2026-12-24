// The kinds of attack: swings and whirls struck at once in an arc, bolts that follow their foe,
// rays struck at once along a line, grenades that burst when their fuse runs out, and twin beams
// curving apart as they twirl and grow.
#include "sim.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace realm {

namespace {

constexpr double pi = std::numbers::pi;

/// The angle from one point to another.
double angle_to(Vector2 from, Vector2 to) { return std::atan2(to.y - from.y, to.x - from.x); }

/// How far apart two angles are, 0 to pi.
double angle_between(double a, double b) {
  double d = std::fmod(std::abs(a - b), 2 * pi);
  return d > pi ? 2 * pi - d : d;
}

/// The distance from a point to a line segment.
double distance_to_segment(Vector2 p, Vector2 a, Vector2 b) {
  const Vector2 ab = b - a;
  const double len2 = ab.x * ab.x + ab.y * ab.y;
  const double t = len2 > 0 ? std::clamp(((p.x - a.x) * ab.x + (p.y - a.y) * ab.y) / len2, 0.0, 1.0) : 0;
  return p.distance_to(a + ab * t);
}

double radius_of(const Foe& f) { return foe_kinds()[std::size_t(f.kind)].radius * tile; }

/// A point along a twin beam's arm: `side` -1 or 1, `s` tiles out.
Vector2 arm_point(const Twin& t, Vector2 from, int side, double s) {
  const double a = t.angle + side * t.curl * s;
  return from + Vector2{std::cos(a), std::sin(a)} * (s * tile);
}

/// The foes a strike of `count` bolts goes for: its target first, then the nearest others in reach;
/// past those, the target again.
std::vector<int> bolt_targets(World& w, const Hero& h, const Strike& s, int target, int count) {
  std::vector<std::pair<double, int>> near;
  for (const Foe& f : w.foes)
    if (f.health > 0 && f.id != target && f.at.distance_to(h.at) <= s.reach * tile + radius_of(f))
      near.emplace_back(f.at.distance_to(h.at), f.id);
  std::ranges::sort(near);
  std::vector<int> out{target};
  for (std::size_t i = 0; int(out.size()) < count; ++i) out.push_back(i < near.size() ? near[i].second : target);
  return out;
}

/// The angle of the `i`th of `count` fanned about `facing`, `apart` radians from the next.
double fanned(double facing, int i, int count, double apart) { return facing + (i - (count - 1) / 2.0) * apart; }

} // namespace

void attack(World& w, Hero& h, const Strike& s, Vector2 toward, int target) {
  const double damage = s.damage; // (a hero's level and growth are in its numbers already)
  h.facing = angle_to(h.at, toward);
  const int count = std::max(1, int(s.count));
  switch (s.kind) {
    case Attack::swing:
    case Attack::whirl: {
      const double arc = s.kind == Attack::whirl ? 2 * pi : s.arc;
      for (Foe& f : w.foes)
        if (f.health > 0 && f.at.distance_to(h.at) <= s.reach * tile + radius_of(f) &&
            angle_between(angle_to(h.at, f.at), h.facing) <= arc / 2)
          hurt(w, f, damage, h.id), poison(w, f, s.poison, h.id);
      w.marks.push_back({swing_mark, h.at, toward, h.facing, arc, s.reach * tile, 0.2});
      break;
    }
    case Attack::bolt:
      for (const int id : bolt_targets(w, h, s, target, count)) w.bolts.push_back({h.at, id, false, damage, 10 * tile, h.id, s.poison});
      break;
    case Attack::ray:
      for (int i = 0; i < count; ++i) {
        const double a = fanned(h.facing, i, count, 0.22);
        const Vector2 end = h.at + Vector2{std::cos(a), std::sin(a)} * (s.reach * tile);
        for (Foe& f : w.foes)
          if (f.health > 0 && distance_to_segment(f.at, h.at, end) <= tile * 0.25 + radius_of(f)) hurt(w, f, damage, h.id), poison(w, f, s.poison, h.id);
        w.marks.push_back({ray_mark, h.at, end, a, 0, s.reach * tile, 0.15});
      }
      break;
    case Attack::grenade: {
      // Thrown at where the foe is now; it bursts where it lies, whoever is there then.
      // More than one: the rest scattered in a ring about the first, a little later each.
      Vector2 to = toward;
      if (to.distance_to(h.at) > s.reach * tile) to = h.at + (to - h.at).normalized() * (s.reach * tile);
      w.grenades.push_back({h.at, to, 0, 0.6, 1.4, s.radius, damage, h.id});
      const double turn = chance(w) * 2 * pi;
      for (int i = 1; i < count; ++i) {
        const double a = turn + 2 * pi * (i - 1) / (count - 1);
        const Vector2 at = to + Vector2{std::cos(a), std::sin(a)} * (s.radius * 0.9 * tile);
        w.grenades.push_back({h.at, at, 0, 0.6 + 0.1 * i, 1.4 + 0.15 * i, s.radius, damage, h.id});
      }
      break;
    }
    case Attack::trap: {
      // Laid at its feet; more than one, about it in a ring.
      for (int i = 0; i < count; ++i) {
        const double a = h.facing + 2 * pi * i / count;
        const Vector2 at = count == 1 ? h.at : h.at + Vector2{std::cos(a), std::sin(a)} * (s.radius * 1.6 * tile);
        w.traps.push_back({at, s.radius, damage, std::max(0.5, s.seconds), s.poison, 0.5, 40, h.id});
      }
      break;
    }
    case Attack::twin: {
      // More than one pair: turned apart evenly, twirling together.
      // One draw a line: two in one expression are taken in another order by the box's compiler.
      const double side = chance(w) < 0.5 ? -1 : 1;
      const double spin = (0.8 + 0.6 * chance(w)) * side;
      const double seconds = std::max(0.5, s.seconds);
      for (int i = 0; i < count; ++i)
        w.twins.push_back({h.id, h.facing + pi * i / count, spin, 0.35, 0.3, s.reach / seconds * 1.6, seconds, damage});
      break;
    }
  }
}

void move_attacks(World& w) {
  constexpr double dt = tick_seconds;
  // Bolts follow what they were loosed at; a hero's strike a foe, a foe's a hero.
  for (Bolt& b : w.bolts) {
    Vector2 goal = b.at;
    bool there = false;
    if (b.at_hero) {
      if (Hero* h = hero_by_id(w, b.target); h && standing(*h)) goal = h->at, there = true;
    } else if (Foe* f = foe_by_id(w, b.target)) {
      goal = f->at, there = true;
    }
    if (!there) {
      b.speed = 0;
      continue;
    }
    const Vector2 gap = goal - b.at;
    if (gap.length() <= b.speed * dt) {
      if (b.at_hero) {
        if (Hero* h = hero_by_id(w, b.target)) h->health -= b.damage;
      } else if (Foe* f = foe_by_id(w, b.target)) {
        hurt(w, *f, b.damage, b.from), poison(w, *f, b.poison, b.from);
      }
      b.speed = 0;
    } else {
      b.at += gap.normalized() * (b.speed * dt);
    }
  }
  std::erase_if(w.bolts, [](const Bolt& b) { return b.speed <= 0; });

  // Grenades fly, lie, and burst when their fuse runs out.
  for (Grenade& g : w.grenades) {
    g.flown += dt, g.fuse -= dt;
    if (g.fuse > 0) continue;
    for (Foe& f : w.foes)
      if (f.health > 0 && f.at.distance_to(g.to) <= g.radius * tile + radius_of(f)) hurt(w, f, g.damage, g.from_hero);
    w.marks.push_back({blast_mark, g.to, g.to, 0, 0, g.radius * tile, 0.3});
  }
  std::erase_if(w.grenades, [](const Grenade& g) { return g.fuse <= 0; });

  // Twin beams twirl and grow; what their arms pass over burns.
  for (Twin& t : w.twins) {
    const Hero* h = hero_by_id(w, t.owner);
    if (!h || !standing(*h)) {
      t.left = 0;
      continue;
    }
    t.left -= dt, t.angle += t.spin * dt, t.reach += t.grow * dt;
    for (Foe& f : w.foes) {
      if (f.health <= 0) continue;
      bool touched = false;
      for (int side = -1; side <= 1 && !touched; side += 2)
        for (double s = 0.3; s <= t.reach && !touched; s += 0.25)
          touched = f.at.distance_to(arm_point(t, h->at, side, s)) <= tile * 0.3 + radius_of(f);
      if (touched) hurt(w, f, t.burn * dt, t.owner);
    }
  }
  std::erase_if(w.twins, [](const Twin& t) { return t.left <= 0; });

  // Traps wait, arm, and spring on the first foe within them.
  for (Trap& t : w.traps) {
    t.armed_in -= dt, t.left -= dt;
    if (t.armed_in > 0 || t.left <= 0) continue;
    for (Foe& f : w.foes)
      if (f.health > 0 && f.at.distance_to(t.at) <= t.radius * tile + radius_of(f)) {
        hurt(w, f, t.damage, t.owner), poison(w, f, t.poison, t.owner);
        f.snared = std::max(f.snared, t.snare);
        w.marks.push_back({blast_mark, t.at, t.at, 0, 0, t.radius * tile, 0.25});
        t.left = 0;
        break;
      }
  }
  std::erase_if(w.traps, [](const Trap& t) { return t.left <= 0; });

  for (Mark& m : w.marks) m.left -= dt;
  std::erase_if(w.marks, [](const Mark& m) { return m.left <= 0; });
}

} // namespace realm
