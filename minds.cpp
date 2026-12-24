// How a hero thinks when it is given no order this tick: on its way where it was sent, it goes on,
// keeping to its route and striking only what comes in reach as it passes; otherwise it stands where
// it is, with no point it goes back to. Standing, it goes for a foe that comes near it (an assault:
// near the camp too), standing at its reach, not on top of it, unless it fights at arm's length;
// after, it stands where the fight left it. It uses its skill when enough foes are
// about. Keeping apart from the others, as a flock does, is in the step itself.
#include "growth.hpp"
#include "sim.hpp"

#include <cmath>

namespace realm {

namespace {
constexpr double engage = 4.5;   ///< tiles from the hero within which it goes for a foe
constexpr double guard = 3.5;    ///< tiles from the camp it assaults within which it goes for a foe
} // namespace

Order think(const World& w, const Hero& h) {
  const Numbers ci = numbers_of(h);
  Order o;
  const Vector2 post = post_of(w, h);
  const bool going = h.going || h.stance != hold_stance;
  o.given = true, o.to = going ? post : h.at;
  const Foe* target = nullptr;
  double best = 1e18;
  int near = 0;
  for (const Foe& f : w.foes) {
    if (f.health <= 0) continue;
    const double d = f.at.distance_to(h.at);
    if (d <= ci.skill.reach * tile) ++near;
    if (d > engage * tile && (h.stance != assault_stance || f.at.distance_to(post) > guard * tile)) continue;
    if (h.stance == explore_stance && f.prey != h.id && d > 1.5 * tile) continue; // an explorer fights only what comes for it
    if (h.stance == hold_stance && h.going) continue; // on a route it was given: it keeps to it, striking what it passes
    if (d < best) best = d, target = &f;
  }
  if (target) {
    // To its reach: a little within it for those who strike from afar; up close for a swing.
    // A hero that is hard to see keeps at the edge of its reach: it strikes, and is not struck.
    const double reach = ci.attack.reach * tile * (ci.attack.kind == Attack::swing ? 0.6 : ci.seen < 0.8 ? 0.95 : 0.85);
    const Vector2 away = h.at - target->at;
    o.to = away.length() > reach ? target->at + away.normalized() * reach : h.at;
  }
  o.skill = near >= 2 || (target && foe_kinds()[std::size_t(target->kind)].health >= 1000);
  if (ci.skill.kind == Attack::trap) o.skill = target && best <= 3 * tile; // a trap laid in a foe's way
  return o;
}

} // namespace realm
