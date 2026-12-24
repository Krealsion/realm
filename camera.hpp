#pragma once

// How the view looks at the world: the point in its middle and how near. Zoomed toward the
// cursor, so the point under it stays under it. Its scale says what is drawn: close, each hero
// and foe as it is; middle, groups and routes over them; far, the strategic picture, icons only.

#include "world.hpp"

#include <zengine/keep.hpp>
#include <zengine/types.hpp>

#include <algorithm>

namespace realm {

enum class Scale { close, middle, far };

struct Camera {
  Vector2 center;     ///< the world point in the middle of the view
  double zoom = 1;    ///< screen pixels a world unit
  ZEN_KEEP(center, zoom);

  static constexpr double nearest = 1.6, farthest = 0.2;

  Scale scale() const { return zoom >= 0.75 ? Scale::close : zoom >= 0.42 ? Scale::middle : Scale::far; }

  /// The world point under a point of the screen, the view being `box`.
  Vector2 to_world(Vector2 screen, const zen::Rectangle& box) const {
    return center + (screen - box.center()) * (1 / zoom);
  }
  Vector2 to_screen(Vector2 world, const zen::Rectangle& box) const { return box.center() + (world - center) * zoom; }
  /// What of the world the view shows.
  zen::Rectangle seen(const zen::Rectangle& box) const {
    const Vector2 half{box.width / 2 / zoom, box.height / 2 / zoom};
    return {center.x - half.x, center.y - half.y, half.x * 2, half.y * 2};
  }
  /// Nearer or farther by `times`, the world point under `screen` staying there.
  void zoom_at(Vector2 screen, double times, const zen::Rectangle& box) {
    const Vector2 held = to_world(screen, box);
    zoom = std::clamp(zoom * times, farthest, nearest);
    center = held - (screen - box.center()) * (1 / zoom);
  }
  /// Dragged by hand (the middle button): the world point under `from` when the drag began, with
  /// the middle then `center_then`, comes to lie under `to`.
  void drag(Vector2 center_then, Vector2 from, Vector2 to) { center = center_then - (to - from) * (1 / zoom); }
  /// Kept over a world `size` big: its middle shown when it is smaller than the view.
  void clamp(Vector2 size, const zen::Rectangle& box) {
    const auto keep_in = [](double c, double half, double extent) {
      return half * 2 >= extent ? extent / 2 : std::clamp(c, half, extent - half);
    };
    center.x = keep_in(center.x, box.width / 2 / zoom, size.x);
    center.y = keep_in(center.y, box.height / 2 / zoom, size.y);
  }
};

/// The world point a point on a map of the whole world stands for: `map` the map on the screen,
/// `size` the world's. A point off the map counts as its nearest edge, so a drag that leaves the map
/// keeps the view at the world's edge.
inline Vector2 from_map(Vector2 screen, const zen::Rectangle& map, Vector2 size) {
  const double x = std::clamp((screen.x - map.x) / map.width, 0.0, 1.0), y = std::clamp((screen.y - map.y) / map.height, 0.0, 1.0);
  return {x * size.x, y * size.y};
}

} // namespace realm
