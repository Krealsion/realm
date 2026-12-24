#pragma once

// Where the skills menu puts its bubbles: a class's whole family of stages, left to right by
// tier (the class, its two evolutions, their four), each stage a large bubble with its tree's
// nodes as small ones after it, joined to what they come after (`core/tree`'s placing). The
// hero's line, what it has learned, what it could learn and what it could become are told
// apart when it is drawn; here is only where everything goes, for drawing and for clicks.

#include "world.hpp"

#include <zengine/types.hpp>

#include <string>
#include <vector>

namespace realm {

struct Bubble {
  int stage = 0;
  std::string node;   ///< the tree node's id; empty for the stage's own bubble
  Vector2 at;
  double radius = 10;
};
struct Web {
  std::vector<Bubble> bubbles;
  std::vector<std::pair<int, int>> joins; ///< bubbles (by index) joined, from what comes first
};

/// A class's web, laid out in `box`.
Web skill_web(int cls, const zen::Rectangle& box);
/// The bubble under a point, or -1.
int bubble_at(const Web& web, Vector2 at);

/// How a bubble stands for a hero.
enum class Standing {
  beyond,    ///< a stage off its line, or a node of one: what it did not become
  ahead,     ///< on a stage it could still become, not yet open
  open,      ///< it could take this now (a node with points, or an evolution at its level)
  waiting,   ///< a node of its present stage it cannot take yet (points, or what it comes after)
  taken,     ///< a stage it went through or is at; a node it learned
};
Standing standing_of(const Hero& h, const Bubble& b);

} // namespace realm
