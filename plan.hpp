#pragma once

// A turn planned without foresight, and committed a second at a time.
//
// Each hero is given a route: where it goes, in order. Nothing is played as it is given, so what
// the route will come to is not seen. Then a hero's seconds in the turn are committed, held a while
// as the player holds a button: the turn is played from its start with every hero's committed
// seconds, each hero acting in them (on its route, or by itself), every foe acting, and every hero
// past its committed seconds holding its ground. What happens is seen only as it is committed.
// Committing another hero plays the turn again from its start with all those committed, so the
// player sees how the one changed what came of the others.
//
// A route may be changed from a hero's committed second on; what is committed is never undone.
// So may an ability be aimed: used at the hero's committed second, it is seen (a blink's landing,
// a fireball's fall) once that second is committed. A hero walks only while it has stamina: the
// sim holds it after.
// On `core/timeline`, which keeps snapshots and plays again only from where a change is.

#include "sim.hpp"

#include <timeline.hpp>

#include <cstdint>
#include <optional>
#include <vector>

namespace realm {

/// A route given a hero from a tick of the turn on: the places it goes, in order.
struct Leg {
  int tick = 0;
  std::vector<Vector2> points;
  ZEN_KEEP(tick, points);
};

/// An ability aimed for a hero at a tick of the turn.
struct Cast {
  int tick = 0, ability = 0;
  Vector2 aim;
  ZEN_KEEP(tick, ability, aim);
};

/// One hero's part in a planned turn: the ticks committed, and the routes and abilities given it.
struct Part {
  int hero = 0;
  int committed = 0;     ///< ticks of the turn played as it acts; after them it holds its ground
  std::vector<Leg> legs; ///< by tick
  std::vector<Cast> casts;
  ZEN_KEEP(hero, committed, legs, casts);
};

/// A planned turn, as kept: the world at its start and each hero's part.
struct PlanState {
  bool active = false;
  World start;
  std::vector<Part> parts;
  ZEN_KEEP(active, start, parts);
};

/// Plays a planned turn. Its kept state is a `PlanState`; the timeline is made again from it.
class Planner {
public:
  explicit Planner(PlanState& state) : _s(state) {}

  /// Begins planning a turn from a world in which it has just begun (`begin_turn`). Each hero's
  /// route there is its route from the start.
  void begin(const World& started);
  /// Forgets the timeline made from the plan: its state was replaced.
  void begin_again() { _line.reset(); }
  /// Ticks in the turn.
  int end() const;
  /// The ticks committed of a hero (0 for one not in the plan).
  int committed(int hero) const;
  /// The furthest committed: the present the player sees.
  int present() const;
  bool any_committed() const { return present() > 0; }
  /// The least committed of any hero: where playing the rest out begins.
  int least() const;
  /// Gives heroes a route from each one's committed tick on: to a point, each to its own place about
  /// it (`ring_place`), replacing where it was going; with `then`, the point after where it goes.
  void route(const std::vector<int>& heroes, Vector2 to, bool then);
  /// Aims an ability of a hero, used at its committed tick (replacing that ability aimed already;
  /// another aimed there already goes first, this one the tick after).
  /// False when the turn is committed to its end for it, or the ability is not its class's.
  bool cast(int hero, int ability, Vector2 aim);
  /// The abilities aimed and not yet committed: what the player has given and not seen.
  std::vector<std::pair<int, Cast>> waiting() const;
  /// Commits heroes to a tick of the turn (never back, never past the turn's end).
  void commit(const std::vector<int>& heroes, int tick);
  /// Commits every hero to a tick.
  void commit_all(int tick);
  /// The world at a tick of the turn, as committed.
  const World& at(int tick);
  /// Plays the turn toward a tick until about `most` steps' worth is worked out (`worked_out`); true when it is there, and
  /// `at` has the world at once. For a turn played again from far back, which a box does not let one update do.
  bool play_toward(int tick, std::uint64_t most);
  /// The tick it has been played to.
  int played();
  /// Commits every hero to the turn's end and plays it out; the world at the end. Planning is over.
  World finish();

private:
  Orders orders_at(World& w, int tick) const;
  living::Timeline<World>& line();
  Part* part_of(int hero);
  const Part* part_of(int hero) const;

  PlanState& _s;
  std::optional<living::Timeline<World>> _line;
};

} // namespace realm
