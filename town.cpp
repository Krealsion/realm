#include "town.hpp"

#include "content.hpp"
#include "growth.hpp"
#include "sim.hpp"
#include "sites.hpp"

#include <algorithm>
#include <format>
#include <numeric>

namespace realm {

int idle_workers(const World& w) {
  return w.town.workers - std::accumulate(w.town.tasks.begin(), w.town.tasks.end(), 0);
}

void day_held(World& w) {
  Town& t = w.town;
  t.tasks.resize(tasks().size(), 0);
  for (std::size_t i = 0; i < tasks().size(); ++i) {
    const Task& task = tasks()[i];
    const int n = t.tasks[i];
    const int y = day_yield * n;
    w.gold += task.gold * y, t.timber += task.timber * y, t.ore += task.ore * y;
    if (task.mend > 0 && n > 0 && w.keep > 0 && w.keep < keep_most(w)) w.keep = std::min(keep_most(w), w.keep + task.mend * y);
    if (task.exp > 0)
      for (Hero& h : w.heroes) {
        h.exp += task.exp * y;
        while (h.exp >= exp_to_next(h)) h.exp -= exp_to_next(h), ++h.level, ++h.points;
      }
  }
  for (Raising& r : t.buildings) r.days_done += 1;
  // Heroes mend each day: a third of their health, or whole with an infirmary.
  const double mend = stands(w, infirmary_building) ? 1.0 : 1.0 / 3;
  for (Hero& h : w.heroes)
    if (standing(h)) h.health = std::min(numbers_of(h).health, h.health + numbers_of(h).health * mend);
}

bool assign(World& w, int task, int delta) {
  Town& t = w.town;
  t.tasks.resize(tasks().size(), 0);
  if (task < 0 || task >= int(t.tasks.size())) return false;
  if (delta > 0 && idle_workers(w) <= 0) return false;
  if (delta < 0 && t.tasks[std::size_t(task)] <= 0) return false;
  t.tasks[std::size_t(task)] += delta > 0 ? 1 : -1;
  return true;
}

int worker_cost(const World& w) { return 20 + 10 * w.town.workers; }

bool hire_worker(World& w) {
  if (w.gold < worker_cost(w)) return false;
  w.gold -= worker_cost(w), ++w.town.workers;
  return true;
}

double raised(const World& w, int kind) {
  for (const Raising& r : w.town.buildings)
    if (r.kind == kind) return r.days_done;
  return -1;
}

bool stands(const World& w, int kind) {
  return raised(w, kind) >= building_kinds()[std::size_t(kind)].days;
}

bool raise(World& w, int kind) {
  if (kind < 0 || kind >= int(building_kinds().size()) || raised(w, kind) >= 0) return false;
  const BuildingKind& b = building_kinds()[std::size_t(kind)];
  if (w.gold < b.gold || w.town.timber < b.timber) return false;
  w.gold -= b.gold, w.town.timber -= b.timber;
  w.town.buildings.push_back({kind, 0});
  return true;
}

bool hasten(World& w, int kind) {
  for (Raising& r : w.town.buildings)
    if (r.kind == kind && r.days_done < building_kinds()[std::size_t(kind)].days && w.stones >= stones_a_day) {
      w.stones -= stones_a_day, r.days_done += 1;
      return true;
    }
  return false;
}

bool forge_item(World& w, Hero& h, int item) {
  if (!stands(w, smithy_building) || item < 0 || item >= int(item_kinds().size()) || item_kinds()[std::size_t(item)].legendary) return false;
  if (std::ranges::any_of(h.items, [&](const Owned& o) { return o.item == item; })) return false;
  const ItemKind& k = item_kinds()[std::size_t(item)];
  if (w.gold < k.gold || w.town.ore < k.ore) return false;
  w.gold -= k.gold, w.town.ore -= k.ore;
  equip(h, item);
  return true;
}

void equip(Hero& h, int item) {
  if (item < 0 || item >= int(item_kinds().size())) return;
  if (const int held = owned_in(h, item_kinds()[std::size_t(item)].slot); held >= 0) h.items[std::size_t(held)] = {item, {}}; // the old one melted down
  else h.items.push_back({item, {}});
}

bool found(const World& w, int item) {
  const auto has = [&](const Owned& o) { return o.item == item; };
  return std::ranges::any_of(w.vault, has) || std::ranges::any_of(w.heroes, [&](const Hero& h) { return std::ranges::any_of(h.items, has); });
}

int find_legendary(World& w, std::string_view place) {
  int item = item_named(legendary_of(place));
  if (item >= 0 && found(w, item)) item = -1;
  for (int k = 0; item < 0 && k < int(item_kinds().size()); ++k)
    if (item_kinds()[std::size_t(k)].legendary && !found(w, k) && *legendary_of(place)) item = k;
  if (item < 0) return -1;
  w.vault.push_back({item, {}});
  tell(w, std::format("found: {}, legendary, in the vault (a hero takes it in the hero sheet)", item_kinds()[std::size_t(item)].name));
  return item;
}

bool take_from_vault(World& w, Hero& h, int index) {
  if (w.turn_running || index < 0 || index >= int(w.vault.size())) return false;
  const Owned taken = w.vault[std::size_t(index)];
  w.vault.erase(w.vault.begin() + index);
  if (const int held = owned_in(h, item_kinds()[std::size_t(taken.item)].slot); held >= 0) {
    w.vault.push_back(h.items[std::size_t(held)]); // what it carried goes in, improvements and all
    h.items[std::size_t(held)] = taken;
  } else {
    h.items.push_back(taken);
  }
  return true;
}

void did(Hero& h, Deed d) {
  if (std::ranges::find(h.deeds, int(d)) == h.deeds.end()) h.deeds.push_back(int(d));
}

bool may_learn_feat(const Hero& h, int feat) {
  if (feat < 0 || feat >= int(feats().size())) return false;
  const Feat& f = feats()[std::size_t(feat)];
  return std::ranges::find(h.deeds, int(f.deed)) != h.deeds.end() && std::ranges::find(h.feats, feat) == h.feats.end() && h.points >= f.cost;
}

bool learn_feat(Hero& h, int feat) {
  if (!may_learn_feat(h, feat)) return false;
  h.points -= feats()[std::size_t(feat)].cost, h.feats.push_back(feat);
  return true;
}

int owned_in(const Hero& h, Slot slot) {
  for (int i = 0; i < int(h.items.size()); ++i)
    if (const int k = h.items[std::size_t(i)].item; k >= 0 && k < int(item_kinds().size()) && item_kinds()[std::size_t(k)].slot == slot)
      return i;
  return -1;
}

std::pair<int, int> improve_cost(const Owned& o) {
  const int level = int(o.chosen.size()) + 1;
  return {3 * level, 5 * level};
}

bool improve(World& w, Hero& h, int owned, int choice) {
  if (!stands(w, smithy_building) || owned < 0 || owned >= int(h.items.size()) || choice < 0 || choice > 2) return false;
  Owned& o = h.items[std::size_t(owned)];
  if (int(o.chosen.size()) >= most_improvements) return false;
  const auto [ore, stones] = improve_cost(o);
  if (w.town.ore < ore || w.stones < stones) return false;
  w.town.ore -= ore, w.stones -= stones;
  o.chosen.push_back(choice);
  return true;
}

std::pair<int, int> walls_cost(const World& w) { return {40 * (w.town.walls + 1), 60 * (w.town.walls + 1)}; }

bool raise_walls(World& w) {
  const auto [gold, stones] = walls_cost(w);
  if (w.gold < gold || w.stones < stones || w.keep <= 0) return false;
  w.gold -= gold, w.stones -= stones, ++w.town.walls, w.keep += wall_health;
  return true;
}

std::pair<int, int> archers_cost(const World& w) { return {50 * (w.town.archers + 1), 80 * (w.town.archers + 1)}; }

bool add_archer(World& w) {
  const auto [gold, stones] = archers_cost(w);
  if (w.gold < gold || w.stones < stones) return false;
  w.gold -= gold, w.stones -= stones, ++w.town.archers;
  return true;
}

int post_cost(const World& w) { return 50 + 25 * int(w.posts.size()); }

bool raise_post(World& w, const Hero& h) {
  if (!standing(h) || w.gold < post_cost(w)) return false;
  if (std::ranges::any_of(w.posts, [&](const Post& p) { return p.at.distance_to(h.at) < post_apart * tile; })) return false;
  w.gold -= post_cost(w);
  w.posts.push_back({h.at});
  return true;
}

int hero_cost(const World& w) { return 60 + 30 * int(w.heroes.size()); }

bool hire_hero(World& w, int cls) {
  if (!stands(w, barracks_building) || cls < 0 || cls >= int(classes().size()) || w.gold < hero_cost(w)) return false;
  w.gold -= hero_cost(w);
  Hero h;
  h.id = w.next_id++, h.cls = cls;
  h.at = h.post = board_of(w.map).keep + Vector2{0, tile * 2.2};
  h.health = numbers_of(h).health;
  w.heroes.push_back(std::move(h));
  return true;
}

} // namespace realm
