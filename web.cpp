#include "web.hpp"

#include "content.hpp"
#include "growth.hpp"

#include <algorithm>

namespace realm {

namespace {

/// Whether `ancestor` is `stage` or one it grows from.
bool grows_from(int stage, int ancestor) {
  for (int s = stage; s >= 0; s = parent_of(s))
    if (s == ancestor) return true;
  return false;
}

} // namespace

Web skill_web(int cls, const zen::Rectangle& box) {
  Web web;
  // Each tier's stages, children in their parents' order, so a stage's evolutions sit near it.
  std::vector<std::vector<int>> tiers;
  for (int s = 0; s < int(stages().size()); ++s)
    if (stages()[std::size_t(s)].cls == cls && parent_of(s) < 0) tiers.push_back({s});
  while (!tiers.back().empty()) {
    std::vector<int> next;
    for (const int parent : tiers.back())
      for (int s = 0; s < int(stages().size()); ++s)
        if (parent_of(s) == parent) next.push_back(s);
    tiers.push_back(next);
  }
  tiers.pop_back();
  const double column = box.width / double(std::max<std::size_t>(1, tiers.size()));
  std::vector<int> stage_bubble(stages().size(), -1);
  for (std::size_t t = 0; t < tiers.size(); ++t) {
    const double band = box.height / double(tiers[t].size());
    for (std::size_t i = 0; i < tiers[t].size(); ++i) {
      const int s = tiers[t][i];
      const Vector2 at{box.x + column * double(t) + 24, box.y + band * (double(i) + 0.5)};
      stage_bubble[std::size_t(s)] = int(web.bubbles.size());
      web.bubbles.push_back({s, {}, at, 20});
      if (const int p = parent_of(s); p >= 0) web.joins.emplace_back(stage_bubble[std::size_t(p)], stage_bubble[std::size_t(s)]);
      // Its tree after it: a column for each depth, its rows about the stage's own height.
      const living::Tree& tree = tree_of(s);
      const auto places = tree.places();
      int rows = 1, depths = 1;
      for (const auto& p : places) rows = std::max(rows, p.row + 1), depths = std::max(depths, p.column + 1);
      const double gap_x = std::min(92.0, (column - 70) / depths), gap_y = std::min(34.0, band / (rows + 0.5));
      const int first = int(web.bubbles.size());
      for (std::size_t n = 0; n < tree.nodes.size(); ++n)
        web.bubbles.push_back({s, tree.nodes[n].id,
                               at + Vector2{54 + gap_x * places[n].column, gap_y * (places[n].row - (rows - 1) / 2.0)}, 10});
      for (std::size_t n = 0; n < tree.nodes.size(); ++n) {
        if (tree.nodes[n].after.empty()) web.joins.emplace_back(stage_bubble[std::size_t(s)], first + int(n));
        for (const std::string& before : tree.nodes[n].after)
          for (std::size_t m = 0; m < tree.nodes.size(); ++m)
            if (tree.nodes[m].id == before) web.joins.emplace_back(first + int(m), first + int(n));
      }
    }
  }
  return web;
}

int bubble_at(const Web& web, Vector2 at) {
  for (int i = 0; i < int(web.bubbles.size()); ++i)
    if (web.bubbles[std::size_t(i)].at.distance_to(at) <= web.bubbles[std::size_t(i)].radius + 3) return i;
  return -1;
}

Standing standing_of(const Hero& h, const Bubble& b) {
  const int now = stage_of(h);
  if (b.node.empty()) {
    if (grows_from(now, b.stage)) return Standing::taken;
    const auto can = evolutions(h);
    if (std::ranges::find(can, b.stage) != can.end()) return Standing::open;
    return grows_from(b.stage, now) ? Standing::ahead : Standing::beyond;
  }
  if (std::ranges::find(h.taken, b.node) != h.taken.end()) return Standing::taken;
  if (b.stage == now) {
    const living::Tree& t = tree_of(now);
    const living::Node* n = t.find(b.node);
    return n && t.can_take(h.taken, b.node) == living::Can::Take && h.points >= n->cost ? Standing::open : Standing::waiting;
  }
  return grows_from(b.stage, now) && b.stage != now ? Standing::ahead : Standing::beyond;
}

} // namespace realm
