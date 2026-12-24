#pragma once

// How a hero grows: its stage (its class, or what that evolved into), the skill tree of each
// stage on its line, and the numbers all of that makes. Levels bring points; a point learns a
// node of the hero's present stage's tree; at a stage's level a hero may evolve into it.

#include "content.hpp"
#include "world.hpp"

#include <tree.hpp>

#include <string_view>
#include <vector>

namespace realm {

/// A hero's numbers, from its class, its stages and what it has learned.
struct Numbers {
  double health = 1, pace = 1;
  Strike attack, skill;
  double regen = 0;   ///< health a second it mends while standing
  double leech = 0;   ///< of the damage it deals, the share it drinks as health
  double taunt = 0;   ///< tiles within which foes that would fight a hero fight it before any other
  double sight = 6;   ///< tiles it sees
  double seen = 1;    ///< how openly it moves: foes see it at their sight times this
  double stamina = 16, stamina_regen = 8; ///< seconds of walking it holds at most, and regains a turn
  double mana = 4, mana_regen = 2;        ///< for its abilities: the most it holds, and what a turn gives
  double mass = 2;                        ///< how hard it is to push about
};
Numbers numbers_of(const Hero& h);

/// The stage a hero is at (its class's first, until it evolves).
int stage_of(const Hero& h);
/// The stages it could evolve into now.
std::vector<int> evolutions(const Hero& h);
/// Evolves a hero into a stage; refused (false) if that is not one it could evolve into now.
bool evolve(Hero& h, int stage);
/// The nodes of its present stage's tree it could learn now (points aside).
std::vector<const living::Node*> learnable(const Hero& h);
/// Learns a node for its cost in points; refused (false) if it cannot.
bool learn(Hero& h, std::string_view node);
/// A stage's tree.
const living::Tree& tree_of(int stage);

/// Experience to the next level.
inline double exp_to_next(const Hero& h) { return 30.0 * h.level + 10; }

} // namespace realm
