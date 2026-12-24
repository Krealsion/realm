#pragma once

// Drawing the world, at the camera's scale: close, each hero and foe with its health and what it
// strikes; middle, the same smaller, with groups' rings and posts; far, the strategic picture:
// groups as badges, camps as icons with their danger, foes as dots, words kept readable.

#include "camera.hpp"
#include "sim.hpp"
#include "world.hpp"

#include <zengine/graphics.hpp>

#include <tuple>
#include <vector>

namespace realm {

/// What the view shows besides the world itself.
struct Look {
  const World* world = nullptr;
  Camera camera;
  std::vector<int> picked;   ///< heroes chosen, by id
  bool planning = false;     ///< a turn being planned
  /// Abilities aimed and not yet committed: hero id, ability, where.
  std::vector<std::tuple<int, int, zen::Vector2>> aimed;
  int aiming_hero = 0, aiming = -1; ///< an ability being aimed now, by the mouse
  zen::Vector2 mouse;               ///< the mouse, in the world
  Eyes eyes;                 ///< who sees what: foes out of sight are drawn as last seen
  zen::Rectangle view;       ///< the view's box on the screen
  bool tactical = false;     ///< a turn held or planned: who goes for whom drawn
};

/// The ground of the board, then the keep; only what the camera sees.
void draw_board(zen::Graphics& g, const Look& look, const zen::Rectangle& seen);
/// Camps, attacks, foes, heroes and groups, in world units (the caller has moved and scaled).
void draw_world(zen::Graphics& g, const Look& look);
/// The whole board small in `box`, with the camera's frame; a click on it looks there.
void draw_minimap(zen::Graphics& g, const Look& look, const zen::Rectangle& box, const zen::Rectangle& seen);
/// A class's colour.
zen::Color class_color(int cls);

} // namespace realm
