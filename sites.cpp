#include "sites.hpp"

#include "content.hpp"
#include "growth.hpp"
#include "sim.hpp"
#include "town.hpp"

#include <algorithm>
#include <format>

namespace realm {

namespace {

const Site& site_of(const World& w, int s) { return maps()[std::size_t(w.map)].sites[std::size_t(s)]; }

/// The `room`th of a dungeon's rooms ("4 grunt; 2 brute"): its foe list.
std::string_view room_of(std::string_view rooms, int room) {
  for (int i = 0; i < room; ++i) {
    const auto semi = rooms.find(';');
    if (semi == std::string_view::npos) return {};
    rooms.remove_prefix(semi + 1);
  }
  return rooms.substr(0, rooms.find(';'));
}

bool any_foes_of(const World& w, int s) {
  return std::ranges::any_of(w.foes, [&](const Foe& f) { return f.site == s && f.health > 0; });
}

/// A standing hero at a point. `sent`: only one sent there (its post there, not passing by
/// exploring): dungeons and challenges are begun on purpose.
Hero* hero_at(World& w, Vector2 at, bool sent) {
  for (Hero& h : w.heroes)
    if (standing(h) && h.at.distance_to(at) <= site_reach * tile &&
        (!sent || (h.stance == hold_stance && post_of(w, h).distance_to(at) <= site_reach * 1.5 * tile)))
      return &h;
  return nullptr;
}

void level_up(Hero& h) {
  while (h.exp >= exp_to_next(h)) h.exp -= exp_to_next(h), ++h.level, ++h.points;
}

/// A site's reward: its gold, ore and stones to the town; its experience to every hero near it;
/// its item to the nearest hero.
void reward(World& w, int s) {
  const Site& site = site_of(w, s);
  const Vector2 at = site_middle(w, s);
  w.gold += site.gold, w.town.ore += site.ore, w.stones += site.stones;
  Hero* nearest = nullptr;
  for (Hero& h : w.heroes)
    if (standing(h) && h.at.distance_to(at) <= 8 * tile) {
      h.exp += site.exp, level_up(h);
      if (!nearest || h.at.distance_to(at) < nearest->at.distance_to(at)) nearest = &h;
    }
  const bool deep = site.kind == SiteKind::dungeon || site.kind == SiteKind::challenge;
  if (deep)
    for (Hero& h : w.heroes)
      if (standing(h) && h.at.distance_to(at) <= 8 * tile) did(h, Deed::delve);
  std::string got = std::format("{} gold, {} ore, {} stones", site.gold, site.ore, site.stones);
  if (const int item = item_named(site.item); item >= 0 && nearest) {
    equip(*nearest, item);
    got += std::format("; {} for the {}", site.item, stages()[std::size_t(stage_of(*nearest))].name);
  }
  tell(w, std::format("{}: {}", site.name, got));
  if (deep) find_legendary(w, site.name);
}

void open_room(World& w, int s) {
  const SiteState& st = w.sites[std::size_t(s)];
  Spawning how;
  how.site = s, how.toughness = 1 + 0.25 * st.room;
  spawn_foes(w, room_of(site_of(w, s).rooms, st.room), site_middle(w, s), how);
}

/// The camp a quest asks cleared: the nearest to the site not cleared, not a base.
int quest_camp(const World& w, int s) {
  const auto& camps = maps()[std::size_t(w.map)].camps;
  int best = -1;
  for (int c = 0; c < int(camps.size()); ++c)
    if (!camps[std::size_t(c)].base() && !camp_cleared(w, c) &&
        (best < 0 || camp_middle(w, c).distance_to(site_middle(w, s)) < camp_middle(w, best).distance_to(site_middle(w, s))))
      best = c;
  return best;
}

} // namespace

Vector2 site_middle(const World& w, int s) {
  const Site& site = site_of(w, s);
  return board_of(w.map).middle(site.col, site.row);
}

SiteState site_state(const World& w, int s) { return s >= 0 && s < int(w.sites.size()) ? w.sites[std::size_t(s)] : SiteState{}; }

bool site_found(const World& w, int s) {
  const Site& site = site_of(w, s);
  return explored(w, site.col, site.row);
}

int room_count(int s, int map) {
  const std::string_view rooms = maps()[std::size_t(map)].sites[std::size_t(s)].rooms;
  return rooms.empty() ? 0 : int(std::ranges::count(rooms, ';')) + 1;
}

void tell(World& w, std::string words) {
  w.log.push_back(std::format("Day {}: {}", day_of(w), words));
  if (w.log.size() > std::size_t(log_lines)) w.log.erase(w.log.begin());
}

bool choose_blessing(World& w, int choice) {
  if (w.choosing < 0 || choice < 0 || choice > 1) return false;
  const int s = w.choosing;
  SiteState& st = w.sites[std::size_t(s)];
  Hero* h = hero_by_id(w, st.hero);
  const char* blessing = site_of(w, s).blessings[std::size_t(choice)];
  if (h && blessing) {
    h->blessings.emplace_back(blessing);
    const std::string_view name = std::string_view(blessing).substr(0, std::string_view(blessing).find(':'));
    tell(w, std::format("{}: the {} took {}", site_of(w, s).name, stages()[std::size_t(stage_of(*h))].name, name));
  }
  st.stage = site_done, w.choosing = -1;
  return true;
}

void visit_sites(World& w) {
  const auto& sites = maps()[std::size_t(w.map)].sites;
  w.sites.resize(sites.size());
  for (int s = 0; s < int(sites.size()); ++s) {
    SiteState& st = w.sites[std::size_t(s)];
    const Site& site = sites[std::size_t(s)];
    if (st.stage == site_done || !site_found(w, s)) continue;
    const bool on_purpose = site.kind == SiteKind::dungeon || site.kind == SiteKind::challenge;
    Hero* came = st.stage == site_waiting ? hero_at(w, site_middle(w, s), on_purpose) : nullptr;
    switch (site.kind) {
      case SiteKind::cache:
        if (came) reward(w, s), st.stage = site_done;
        break;
      case SiteKind::wanderer:
        if (came) {
          Hero h;
          h.id = w.next_id++, h.cls = std::max(0, site.cls), h.at = h.post = site_middle(w, s);
          h.health = numbers_of(h).health;
          w.heroes.push_back(h);
          tell(w, std::format("{}: a {} joins", site.name, classes()[std::size_t(h.cls)].name));
          st.stage = site_done;
        }
        break;
      case SiteKind::shrine:
        if (came && w.choosing < 0) st.stage = site_under_way, st.hero = came->id, w.choosing = s;
        break;
      case SiteKind::quest:
        if (came) {
          if (const int camp = quest_camp(w, s); camp >= 0) {
            w.quests.push_back({s, camp, w.turn + quest_days * turns_a_day, false});
            tell(w, std::format("{}: clear {} within {} days", site.name, maps()[std::size_t(w.map)].camps[std::size_t(camp)].name, quest_days));
          }
          st.stage = site_done;
        }
        break;
      case SiteKind::dungeon:
        if (came) {
          st.stage = site_under_way, st.room = 0, open_room(w, s);
          tell(w, std::format("{}: the first of {} rooms", site.name, room_count(s, w.map)));
        } else if (st.stage == site_under_way && !any_foes_of(w, s)) {
          if (++st.room < room_count(s, w.map)) {
            open_room(w, s);
            tell(w, std::format("{}: room {} of {}", site.name, st.room + 1, room_count(s, w.map)));
          } else {
            reward(w, s), st.stage = site_done;
          }
        }
        break;
      case SiteKind::challenge:
        if (came) {
          st.stage = site_under_way, st.ends_tick = w.tick + int(site.seconds / tick_seconds);
          Spawning how;
          how.site = s;
          spawn_foes(w, site.rooms, site_middle(w, s), how);
          tell(w, std::format("{}: {:.0f} seconds", site.name, site.seconds));
        } else if (st.stage == site_under_way && !any_foes_of(w, s)) {
          reward(w, s), st.stage = site_done;
        } else if (st.stage == site_under_way && w.tick >= st.ends_tick) {
          std::erase_if(w.foes, [&](const Foe& f) { return f.site == s; });
          tell(w, std::format("{}: too slow; the circle is quiet now", site.name));
          st.stage = site_done;
        }
        break;
    }
  }
  // Quests: done when their camp is cleared in time, gone when the time is past.
  for (Quest& q : w.quests) {
    if (q.done) continue;
    if (camp_cleared(w, q.camp)) reward(w, q.site), q.done = true;
    else if (w.turn > q.until) {
      tell(w, std::format("{}: the time to clear {} is past", site_of(w, q.site).name, maps()[std::size_t(w.map)].camps[std::size_t(q.camp)].name));
      q.done = true;
    }
  }
}

} // namespace realm
