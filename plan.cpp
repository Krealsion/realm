#include "plan.hpp"

#include <algorithm>
#include <cmath>

namespace realm {

void Planner::begin(const World& started) {
  _s = PlanState{};
  _s.active = true, _s.start = started;
  for (const Hero& h : started.heroes) _s.parts.push_back({h.id, 0, {}});
  _line.reset();
}

int Planner::end() const { return std::max(0, int(std::lround((turn_seconds - _s.start.turn_time) / tick_seconds))); }

Part* Planner::part_of(int hero) {
  for (Part& p : _s.parts)
    if (p.hero == hero) return &p;
  return nullptr;
}
const Part* Planner::part_of(int hero) const {
  for (const Part& p : _s.parts)
    if (p.hero == hero) return &p;
  return nullptr;
}

int Planner::committed(int hero) const {
  const Part* p = part_of(hero);
  return p ? p->committed : 0;
}

int Planner::present() const {
  int most = 0;
  for (const Part& p : _s.parts) most = std::max(most, p.committed);
  return most;
}

int Planner::least() const {
  int least = end();
  for (const Part& p : _s.parts) least = std::min(least, p.committed);
  return least;
}

Orders Planner::orders_at(World& w, int tick) const {
  Orders out;
  for (const Part& p : _s.parts) {
    Hero* h = hero_by_id(w, p.hero);
    if (!h) continue;
    for (const Leg& leg : p.legs) // a route given from this tick on
      if (leg.tick == tick && !leg.points.empty()) {
        h->stance = hold_stance, h->has_goal = false, h->target = -1;
        h->post = leg.points.front(), h->going = true;
        h->route.assign(leg.points.begin() + 1, leg.points.end());
      }
    Order o;
    if (tick >= p.committed) o = Order{true, h->at, false}; // not committed so far: it holds its ground
    else
      for (const Cast& c : p.casts)
        if (c.tick == tick) o.ability = c.ability, o.aim = c.aim;
    if (o.given || o.ability >= 0) out.push_back({p.hero, o});
  }
  return out;
}

living::Timeline<World>& Planner::line() {
  if (!_line) _line.emplace(_s.start, [this](World& w, int tick) { step(w, orders_at(w, tick)); }, 30);
  return *_line;
}

void Planner::route(const std::vector<int>& heroes, Vector2 to, bool then) {
  int from = end();
  for (std::size_t i = 0; i < heroes.size(); ++i) {
    Part* p = part_of(heroes[i]);
    if (!p || p->committed >= end()) continue;
    const Vector2 place = ring_place(to, int(i), int(heroes.size()));
    std::vector<Vector2> points;
    const auto given = std::ranges::find_if(p->legs, [&](const Leg& l) { return l.tick == p->committed; });
    if (then && given != p->legs.end()) points = given->points; // after the route given from here
    else if (then) // after where it was going at its committed tick
      for (const Hero& h : line().at(p->committed).heroes)
        if (h.id == p->hero && h.going && h.stance == hold_stance) {
          points.push_back(h.post);
          points.insert(points.end(), h.route.begin(), h.route.end());
        }
    points.push_back(place);
    std::erase_if(p->legs, [&](const Leg& l) { return l.tick >= p->committed; });
    p->legs.push_back({p->committed, points});
    from = std::min(from, p->committed);
  }
  line().changed_from(from);
}

bool Planner::cast(int hero, int ability, Vector2 aim) {
  Part* p = part_of(hero);
  if (!p || p->committed >= end() || ability < 0 || ability >= int(abilities().size())) return false;
  const Hero* h = nullptr;
  for (const Hero& each : _s.start.heroes)
    if (each.id == hero) h = &each;
  if (!h || abilities()[std::size_t(ability)].cls != h->cls) return false;
  std::erase_if(p->casts, [&](const Cast& c) { return c.tick >= p->committed && c.ability == ability; });
  int tick = p->committed; // one ability a tick: a second aimed at once goes the tick after
  while (std::ranges::any_of(p->casts, [&](const Cast& c) { return c.tick == tick; })) ++tick;
  if (tick >= end()) return false;
  p->casts.push_back({tick, ability, aim});
  line().changed_from(p->committed);
  return true;
}

std::vector<std::pair<int, Cast>> Planner::waiting() const {
  std::vector<std::pair<int, Cast>> out;
  for (const Part& p : _s.parts)
    for (const Cast& c : p.casts)
      if (c.tick >= p.committed) out.emplace_back(p.hero, c);
  return out;
}

void Planner::commit(const std::vector<int>& heroes, int tick) {
  tick = std::clamp(tick, 0, end());
  int from = end();
  for (const int id : heroes)
    if (Part* p = part_of(id); p && p->committed < tick) from = std::min(from, p->committed), p->committed = tick;
  line().changed_from(from);
}

void Planner::commit_all(int tick) {
  std::vector<int> all;
  for (const Part& p : _s.parts) all.push_back(p.hero);
  commit(all, tick);
}

const World& Planner::at(int tick) { return line().at(std::clamp(tick, 0, end())); }

bool Planner::play_toward(int tick, std::uint64_t most) {
  tick = std::clamp(tick, 0, end());
  if (line().now() > tick) line().at(tick); // back, from the snapshot before it
  for (const std::uint64_t from = worked_out(); line().now() < tick && worked_out() - from < most;) line().at(line().now() + 1);
  return line().now() == tick;
}

int Planner::played() { return line().now(); }

World Planner::finish() {
  commit_all(end());
  World w = line().at(end());
  // A hero still on its way goes on next turn; none goes back anywhere.
  _s.active = false;
  _line.reset();
  return w;
}

} // namespace realm
