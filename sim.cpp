#include "sim.hpp"

#include "growth.hpp"
#include "sites.hpp"
#include "town.hpp"

#include <grid.hpp>
#include <waves.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <format>
#include <map>

namespace realm {

namespace {

living::Grid grid_of(const Board& b) { return {.cols = b.cols, .rows = b.rows, .x = 0, .y = 0, .size = tile}; }

Board read_board(int map) {
  Board b;
  std::string_view text = maps()[std::size_t(map)].rows;
  while (!text.empty()) {
    const auto end = text.find('\n');
    if (const std::string_view line = text.substr(0, end); !line.empty()) b.tiles.emplace_back(line);
    if (end == std::string_view::npos) break;
    text.remove_prefix(end + 1);
  }
  b.rows = int(b.tiles.size()), b.cols = b.tiles.empty() ? 0 : int(b.tiles.front().size());
  Vector2 sum;
  for (int r = 0; r < b.rows; ++r)
    for (int c = 0; c < b.cols; ++c) {
      if (b.at(c, r) == 'A') b.gates.push_back(b.index(c, r));
      if (b.at(c, r) == 'K') b.keep_tiles.push_back(b.index(c, r)), sum += b.middle(c, r);
    }
  if (!b.keep_tiles.empty()) b.keep = sum * (1.0 / double(b.keep_tiles.size()));
  const int first = b.keep_tiles.empty() ? 0 : b.keep_tiles.front();
  b.to_keep = living::costs_to(grid_of(b), {first % b.cols, first / b.cols},
                               [&](living::Cell c) { return b.walkable(c.col, c.row) ? 1 : -1; });
  return b;
}

constexpr double siege_every = 6; ///< seconds between a sieging foe's blows on the keep (as many a turn as when turns were 8 s)
constexpr double march_pace = 0.8; ///< a marching raid's pace, of its slowest member's
constexpr double share_reach = 8;  ///< tiles from a felled foe within which heroes share its experience

} // namespace

char Board::at(int col, int row) const { return inside(col, row) ? tiles[std::size_t(row)][std::size_t(col)] : 'x'; }

bool Board::walkable(int col, int row) const {
  const char t = at(col, row);
  return t == '.' || t == 'A' || t == 'K';
}

std::optional<std::pair<int, int>> Board::cell(Vector2 p) const {
  const int c = int(std::floor(p.x / tile)), r = int(std::floor(p.y / tile));
  if (!inside(c, r)) return std::nullopt;
  return std::pair{c, r};
}

namespace {
std::uint64_t effort = 0; ///< `worked_out`

/// The ways to one tile, worked out outward from it, ring by ring, and no further than anybody asked: a foe after a hero
/// is a few tiles from it, and the hero is on another tile soon. When a tile's cost is known, so are all lower ones.
struct Ways {
  std::vector<int> costs;
  std::vector<int> found; ///< the tiles whose costs are known, in the order they were
  std::size_t looked = 0; ///< how many of those have had their neighbours looked at
  std::uint64_t asked = 0;
};
constexpr std::size_t ways_kept = 64; ///< 6 MB of them. All that were ever asked for would be 2 GB, and a box has 64 MB
} // namespace

std::uint64_t worked_out() { return effort; }

const std::vector<int>& Board::way_to(int col, int row, std::optional<std::pair<int, int>> from) const {
  static std::map<std::pair<const Board*, int>, Ways> kept;
  static std::uint64_t asks = 0;
  const auto key = std::pair{this, index(col, row)};
  auto at = kept.find(key);
  if (at == kept.end()) {
    if (kept.size() >= ways_kept) kept.erase(std::ranges::min_element(kept, {}, [](const auto& each) { return each.second.asked; }));
    at = kept.emplace(key, Ways{}).first;
    at->second.costs.assign(std::size_t(cols * rows), -1);
    if (inside(col, row)) at->second.costs[std::size_t(key.second)] = 0, at->second.found.push_back(key.second);
    effort += 30'000;
  }
  Ways& w = at->second;
  w.asked = ++asks;
  const int until = from && inside(from->first, from->second) ? index(from->first, from->second) : -1;
  const std::size_t looked = w.looked;
  while (w.looked < w.found.size() && (until < 0 || w.costs[std::size_t(until)] < 0)) {
    const int i = w.found[w.looked++], c = i % cols, r = i / cols;
    for (const auto [dc, dr] : {std::pair{1, 0}, {0, 1}, {-1, 0}, {0, -1}}) {
      if (!walkable(c + dc, r + dr) || w.costs[std::size_t(index(c + dc, r + dr))] >= 0) continue;
      w.costs[std::size_t(index(c + dc, r + dr))] = w.costs[std::size_t(i)] + 1;
      w.found.push_back(index(c + dc, r + dr));
    }
  }
  effort += 200 * (w.looked - looked);
  return w.costs;
}

const Board& board_of(int map) {
  static std::map<int, Board> read;
  if (const auto at = read.find(map); at != read.end()) return at->second;
  return read[map] = read_board(map);
}

double chance(World& w) {
  std::uint64_t z = (w.chance += 0x9E3779B97F4A7C15ull);
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
  return double((z ^ (z >> 31)) >> 11) / double(1ull << 53);
}

Foe* foe_by_id(World& w, int id) {
  for (Foe& f : w.foes)
    if (f.id == id && f.health > 0) return &f;
  return nullptr;
}
Hero* hero_by_id(World& w, int id) {
  for (Hero& h : w.heroes)
    if (h.id == id) return &h;
  return nullptr;
}
bool standing(const Hero& h) { return h.down_for <= 0; }

void hurt(World& w, Foe& f, double damage, int by) {
  if (f.health <= 0) return;
  f.health -= damage, f.hurt = true;
  if (!by) return;
  f.hurt_by = by;
  if (Hero* h = hero_by_id(w, by); h && standing(*h))
    if (const Numbers n = numbers_of(*h); n.leech > 0) h->health = std::min(n.health, h->health + damage * n.leech);
}

int spawn_foes(World& w, std::string_view list, Vector2 around, const Spawning& how) {
  int n = 0;
  bool first = true;
  while (!list.empty()) {
    const auto comma = list.find(',');
    std::string_view part = list.substr(0, comma);
    while (!part.empty() && part.front() == ' ') part.remove_prefix(1);
    const auto space = part.find(' ');
    const int count = std::atoi(std::string(part.substr(0, space)).c_str()) + (first ? how.more_of_first : 0);
    const int kind = space == std::string_view::npos ? -1 : foe_kind_named(part.substr(space + 1));
    for (int k = 0; k < count && kind >= 0; ++k, ++n) {
      Foe f;
      f.id = w.next_id++, f.kind = kind, f.camp = how.camp, f.site = how.site;
      f.at = around + Vector2{std::cos(n * 1.9), std::sin(n * 1.9)} * (tile * (0.6 + 0.25 * n));
      f.health = f.most = foe_kinds()[std::size_t(kind)].health * how.toughness;
      f.might = how.might;
      w.foes.push_back(f);
    }
    first = false;
    if (comma == std::string_view::npos) break;
    list.remove_prefix(comma + 1);
  }
  return n;
}

std::optional<Vector2> home_of(const World& w, const Foe& f) {
  if (f.camp >= 0) return camp_middle(w, f.camp);
  if (f.site >= 0) return site_middle(w, f.site);
  return std::nullopt;
}

namespace {

/// A camp's foes, about its middle: stronger, and one more, each time it has come back.
void fill_camp(World& w, int camp) {
  const int times = camp_state(w, camp).times;
  Spawning how;
  how.camp = camp, how.toughness = 1 + 0.6 * times, how.might = 1 + 0.3 * times, how.more_of_first = times;
  spawn_foes(w, maps()[std::size_t(w.map)].camps[std::size_t(camp)].foes, camp_middle(w, camp), how);
}

/// At a turn's end: a camp found empty is cleared (as a world kept from before would have one;
/// a base found so, never yet cleared, is new to that world and is filled), and a camp cleared
/// long enough comes back. A base cleared never does.
void settle_camps(World& w) {
  const auto& camps = maps()[std::size_t(w.map)].camps;
  w.camps.resize(camps.size());
  for (int c = 0; c < int(camps.size()); ++c) {
    CampState& cs = w.camps[std::size_t(c)];
    const bool base = camps[std::size_t(c)].base();
    const bool empty = std::ranges::none_of(w.foes, [&](const Foe& f) { return f.camp == c; });
    if (cs.cleared_on < 0 && empty) {
      if (base && cs.times == 0) fill_camp(w, c);
      else cs.cleared_on = w.turn, cs.times = std::max(cs.times, 1);
    }
    if (!base && cs.cleared_on >= 0 && w.turn - cs.cleared_on >= camp_return_turns) cs.cleared_on = -1, fill_camp(w, c);
  }
}

} // namespace

World begin_world(int map) {
  World w;
  w.map = map, w.scale = map_scale;
  w.gold = 100, w.town.timber = 15; // enough to begin one building
  const Board& b = board_of(map);
  w.camps.resize(maps()[std::size_t(map)].camps.size());
  for (int c = 0; c < int(w.camps.size()); ++c) {
    fill_camp(w, c);
    w.camps[std::size_t(c)].next_raid = maps()[std::size_t(map)].camps[std::size_t(c)].first_raid;
  }
  for (int c = 0; c < int(classes().size()); ++c) {
    Hero h;
    h.id = w.next_id++, h.cls = c;
    h.health = numbers_of(h).health;
    h.at = h.post = b.keep + Vector2{(c - 1) * tile * 1.5, tile * 1.6};
    w.heroes.push_back(std::move(h));
  }
  look_about(w); // the ground about the keep is known from the start
  return w;
}

void begin_turn(World& w) {
  if (w.turn_running || w.keep <= 0) return;
  ++w.turn, w.turn_time = 0, w.turn_running = true;
  // Each hero regains part of its stamina and mana, and its abilities once a turn are fresh.
  for (Hero& h : w.heroes) {
    const Numbers n = numbers_of(h);
    h.stamina = std::min(n.stamina, stamina_of(h) + n.stamina_regen);
    h.mana = std::min(n.mana, mana_of(h) + n.mana_regen);
    h.used.clear();
  }
}

int scale_of(const World& w) {
  const Board& b = board_of(w.map);
  const std::size_t written = std::size_t((b.cols / map_scale) * (b.rows / map_scale));
  for (int k = 1; k <= map_scale; ++k)
    if (!w.explored.empty() && w.explored.size() == written * std::size_t(k * k)) return k;
  return w.scale > 0 ? w.scale : map_scale;
}

void rescale(World& w, int to) {
  const int from = scale_of(w);
  if (from == to || to <= 0) return;
  const double k = double(to) / from;
  const auto at = [&](Vector2& p) { p = p * k; };
  for (Hero& h : w.heroes) {
    at(h.at), at(h.post), at(h.goal), at(h.charge_to);
    for (Vector2& r : h.route) at(r);
  }
  for (Foe& f : w.foes) at(f.at), f.shove = f.shove * k;
  for (Bolt& b : w.bolts) at(b.at);
  for (Grenade& g : w.grenades) at(g.from), at(g.to);
  for (Trap& t : w.traps) at(t.at);
  for (Fireball& f : w.fireballs) at(f.from), at(f.lands);
  for (Sighting& s : w.sightings) at(s.at);
  for (Mark& m : w.marks) at(m.at), at(m.to);
  for (Party& p : w.parties) at(p.post);
  for (Post& p : w.posts) at(p.at);
  // Ground explored: each tile seen at the old scale is a block seen at the new (or a block's
  // middle tile, going back).
  const Board& b = board_of(w.map); // as played, at `map_scale`: its size as written, then at each scale
  if (!w.explored.empty()) {
    const int cols = b.cols / map_scale, rows = b.rows / map_scale;
    const int old_cols = cols * from, old_rows = rows * from, new_cols = cols * to, new_rows = rows * to;
    std::vector<std::uint8_t> seen(std::size_t(new_cols * new_rows), 0);
    for (int r = 0; r < new_rows; ++r)
      for (int c = 0; c < new_cols; ++c) {
        // The old tile under the middle of this one.
        const int oc = int((c + 0.5) / k), orow = int((r + 0.5) / k);
        const std::size_t i = std::size_t(orow * old_cols + oc);
        if (oc < old_cols && orow < old_rows && i < w.explored.size()) seen[std::size_t(r * new_cols + c)] = w.explored[i];
      }
    w.explored = std::move(seen);
  }
  w.scale = to;
}

double stamina_of(const Hero& h) { return h.stamina < 0 ? numbers_of(h).stamina : h.stamina; }
double mana_of(const Hero& h) { return h.mana < 0 ? numbers_of(h).mana : h.mana; }

bool may_use(const Hero& h, int ability) {
  if (ability < 0 || ability >= int(abilities().size()) || !standing(h) || h.charging) return false;
  const Ability& a = abilities()[std::size_t(ability)];
  if (a.cls != h.cls || mana_of(h) < a.mana - 1e-9) return false;
  return !a.once_a_turn || std::ranges::find(h.used, ability) == h.used.end();
}

Vector2 aimed(const Hero& h, int ability, Vector2 aim) {
  const double range = abilities()[std::size_t(ability)].range * tile;
  const Vector2 d = aim - h.at;
  return d.length() > range ? h.at + d.normalized() * range : aim;
}

int day_of(const World& w) { return w.turn / turns_a_day + 1; }

bool is_night(const World& w) {
  const int turn = w.turn_running ? w.turn : w.turn + 1; // from 1
  return (turn - 1) % turns_a_day >= turns_a_day - night_turns;
}

bool realm_won(const World& w) {
  const auto& camps = maps()[std::size_t(w.map)].camps;
  bool any = false;
  for (int c = 0; c < int(camps.size()); ++c)
    if (camps[std::size_t(c)].base()) {
      any = true;
      if (!camp_cleared(w, c)) return false;
    }
  return any;
}

namespace {

/// The kinds a base's raids are grown from, out of all a raid may bring.
std::vector<living::Kind> raiders_of(const Camp& base) {
  std::vector<living::Kind> out;
  const std::string_view names = base.raiders;
  for (const GrownKind& g : grown_kinds())
    for (std::size_t at = names.find(g.kind); at != std::string_view::npos; at = names.find(g.kind, at + 1)) {
      const bool starts = at == 0 || names[at - 1] == ' ' || names[at - 1] == ',';
      const std::size_t end = at + std::string_view(g.kind).size();
      if (starts && (end == names.size() || names[end] == ',')) {
        out.push_back({g.kind, g.cost, g.from, g.most});
        break;
      }
    }
  return out;
}

/// At a turn's end every standing base grows (its garrison with it), and one whose time has come
/// sends a raid: a party grown from its strength, setting out together from it for the keep.
void launch_raids(World& w) {
  const auto& camps = maps()[std::size_t(w.map)].camps;
  w.camps.resize(camps.size());
  for (int c = 0; c < int(camps.size()); ++c) {
    const Camp& base = camps[std::size_t(c)];
    CampState& cs = w.camps[std::size_t(c)];
    if (!base.base() || cs.cleared_on >= 0) continue;
    ++cs.strength;
    for (Foe& f : w.foes) // its garrison grows as its raids do: a base left alone is only harder to break
      if (f.camp == c && f.health > 0)
        f.most *= garrison_growth, f.health *= garrison_growth, f.might = std::max(f.might, raid_might(cs.strength));
    if (cs.next_raid <= 0) cs.next_raid = w.turn + base.first_raid; // a world kept from before bases
    if (w.turn < cs.next_raid) continue;
    cs.next_raid = w.turn + base.raid_every;
    const living::Wave grown = living::grown(raid_number(cs.strength), raiders_of(base), raid_budget(cs.strength),
                                             std::uint64_t(w.turn) * 31 + std::uint64_t(c));
    Raid raid{w.next_id++, c, w.turn, 0};
    for (const living::Group& g : grown.groups)
      for (int k = 0; k < g.count; ++k) {
        const int kind = foe_kind_named(g.kind);
        if (kind < 0) continue;
        Foe f;
        f.id = w.next_id++, f.kind = kind, f.raid = raid.id;
        const double a = raid.count * 2.4, r = tile * (1.0 + 0.55 * std::sqrt(double(raid.count))); // packed about the base
        f.at = camp_middle(w, c) + Vector2{std::cos(a), std::sin(a)} * r;
        f.health = f.most = foe_kinds()[std::size_t(kind)].health * raid_toughness(cs.strength);
        f.might = raid_might(cs.strength);
        w.foes.push_back(f), ++raid.count;
      }
    if (raid.count) w.raids.push_back(raid);
  }
}

/// What foes go by of each standing hero this tick: its taunt (tiles within which it draws foes to
/// it) and how openly it moves (foes see it at their sight times this).
struct Facts {
  int hero = 0;
  double taunt = 0, seen = 1;
};
using Taunts = std::vector<Facts>;
double seen_of(const Taunts& facts, int hero) {
  for (const Facts& f : facts)
    if (f.hero == hero) return f.seen;
  return 1;
}

/// Whom a foe goes for, by its kind's aggro; a taunting hero near draws any foe that would fight.
void choose_prey(World& w, Foe& f, const Taunts& taunts) {
  const FoeKind& k = foe_kinds()[std::size_t(f.kind)];
  if (f.sieging) return;
  const auto keeps = home_of(w, f);
  const bool guards = keeps.has_value();
  const Vector2 home = keeps.value_or(Vector2{});
  const bool would_fight = k.aggro != Aggro::never && (k.aggro != Aggro::provoked || f.hurt);
  const bool leashed = guards && f.at.distance_to(home) > camp_leash * tile;
  if (would_fight && !leashed) {
    const Hero* drawn = nullptr;
    double nearest = 1e18;
    for (const Facts& facts : taunts)
      if (const Hero* h = hero_by_id(w, facts.hero); h && facts.taunt > 0)
        if (const double d = h->at.distance_to(f.at); d <= facts.taunt * tile && d < nearest) nearest = d, drawn = h;
    if (drawn) {
      f.prey = drawn->id;
      return;
    }
  }
  if (Hero* now = f.prey ? hero_by_id(w, f.prey) : nullptr; now && standing(*now)) {
    if (!leashed && (k.aggro != Aggro::sees || now->at.distance_to(f.at) <= k.sight * tile * 2 * seen_of(taunts, now->id))) return;
  }
  f.prey = 0;
  const Hero* best = nullptr;
  double score = 1e18;
  for (const Hero& h : w.heroes) {
    if (!standing(h)) continue;
    const double d = h.at.distance_to(f.at);
    double s = 1e18;
    switch (k.aggro) {
      case Aggro::never: break;
      case Aggro::sees:
      case Aggro::close:
        if (d <= k.sight * tile * seen_of(taunts, h.id)) s = d;
        break;
      case Aggro::provoked:
        if (f.hurt && h.id == f.hurt_by) s = 0;
        break;
      case Aggro::hunts: // a camp's hunter hunts only near its camp
        if (!guards || h.at.distance_to(home) <= camp_leash * tile) s = h.health * 1e4 + d;
        break;
    }
    if (s < score) score = s, best = &h;
  }
  if (best) f.prey = best->id;
}

/// One step of a walker toward a point by the costs to a tile: downhill, then straight at the end.
void walk_toward(const Board& b, Vector2& at, const std::vector<int>& costs, Vector2 goal, double step) {
  Vector2 target = goal;
  if (at.distance_to(goal) > tile * 1.3)
    if (const auto c = b.cell(at)) {
      const living::Grid g{.cols = b.cols, .rows = b.rows, .x = 0, .y = 0, .size = tile};
      if (const auto next = living::downhill(g, costs, {c->first, c->second})) target = b.middle(next->col, next->row);
    }
  const Vector2 to = target - at;
  if (to.length() > 0) at += to.normalized() * std::min(step, to.length());
}

/// The keep's archers loose at the foe nearest it within their reach, one volley a while.
void keep_shoots(World& w, const Board& b) {
  if (w.town.archers <= 0) return;
  w.keep_cooldown = std::max(0.0, w.keep_cooldown - tick_seconds);
  if (w.keep_cooldown > 0) return;
  Foe* nearest = nullptr;
  for (Foe& f : w.foes)
    if (f.health > 0 && f.at.distance_to(b.keep) <= archer_reach * tile &&
        (!nearest || f.at.distance_to(b.keep) < nearest->at.distance_to(b.keep)))
      nearest = &f;
  if (!nearest) return;
  hurt(w, *nearest, archer_damage * w.town.archers, 0);
  w.marks.push_back({ray_mark, b.keep, nearest->at, 0, 0, 0, 0.15});
  w.keep_cooldown = archer_every;
}

/// A watch post a foe comes to is burned.
void burn_posts(World& w) {
  const auto burned = std::erase_if(w.posts, [&](const Post& p) {
    return std::ranges::any_of(w.foes, [&](const Foe& f) { return f.health > 0 && f.at.distance_to(p.at) <= post_burns * tile; });
  });
  if (burned) tell(w, burned == 1 ? "a watch post was burned" : std::format("{} watch posts were burned", burned));
}

/// A bomber's burst: the heroes about it hurt, the keep too if it is there; it falls.
void burst(World& w, Foe& f, const FoeKind& k, bool at_keep) {
  const double damage = k.bursts * f.might;
  for (Hero& h : w.heroes)
    if (standing(h) && h.at.distance_to(f.at) <= burst_radius * tile) h.health -= damage;
  if (at_keep) w.keep -= k.siege;
  f.health = 0, f.hurt_by = -1;
  w.marks.push_back({blast_mark, f.at, f.at, 0, 0, burst_radius * tile, 0.3});
}

/// Poison burns, snares hold: each counted down.
void afflict(World& w) {
  for (Foe& f : w.foes) {
    if (f.health <= 0) continue;
    f.snared = std::max(0.0, f.snared - tick_seconds);
    if (f.poison_left <= 0) continue;
    f.poison_left -= tick_seconds;
    hurt(w, f, f.poisoned * tick_seconds, f.hurt_by > 0 ? f.hurt_by : 0);
    if (f.poison_left <= 0) f.poisoned = 0;
  }
}

/// What the heroes and the keep see: ground explored, foes seen (or last seen), raids spotted,
/// camps and bases watched.
void look_now(World& w) {
  const Board& b = board_of(w.map);
  w.explored.resize(std::size_t(b.cols * b.rows), 0);
  const auto eyes = eyes_of(w);
  for (const auto& [at, sight] : eyes) {
    const auto c = b.cell(at);
    if (!c) continue;
    const int reach = int(std::ceil(sight));
    for (int r = std::max(0, c->second - reach); r <= std::min(b.rows - 1, c->second + reach); ++r)
      for (int col = std::max(0, c->first - reach); col <= std::min(b.cols - 1, c->first + reach); ++col)
        if (b.middle(col, r).distance_to(at) <= sight * tile) w.explored[std::size_t(b.index(col, r))] = 1;
  }
  // Every standing foe by its id, and whether it is in sight: a raid at the keep is hundreds in sight, each with a sighting.
  std::vector<std::pair<int, bool>> foes;
  for (const Foe& f : w.foes)
    if (f.health > 0) foes.emplace_back(f.id, in_sight(eyes, f.at));
  std::ranges::sort(foes);
  enum Known { gone, unseen, seen };
  const auto known = [&](int foe) {
    const auto at = std::ranges::lower_bound(foes, foe, {}, &std::pair<int, bool>::first);
    return at == foes.end() || at->first != foe ? gone : at->second ? seen : unseen;
  };
  // Those in sight are noted anew, where they are now.
  std::erase_if(w.sightings, [&](const Sighting& s) { return known(s.foe) == seen; });
  for (const Foe& f : w.foes) {
    if (f.health <= 0 || known(f.id) != seen) continue;
    w.sightings.push_back({f.id, f.kind, f.raid, f.at, w.turn});
    for (Raid& r : w.raids)
      if (r.id == f.raid) r.seen_on = w.turn;
  }
  // A last sighting gone stale: its place is in sight and the foe is not there, or it is old.
  std::erase_if(w.sightings, [&](const Sighting& s) {
    if (w.turn - s.turn > 2 * turns_a_day) return true;
    return in_sight(eyes, s.at) && known(s.foe) != seen;
  });
  const auto& camps = maps()[std::size_t(w.map)].camps;
  w.camps.resize(camps.size());
  for (int c = 0; c < int(camps.size()); ++c)
    if (in_sight(eyes, camp_middle(w, c))) {
      CampState& cs = w.camps[std::size_t(c)];
      cs.seen_on = w.turn, cs.seen_strength = cs.strength, cs.seen_next_raid = cs.next_raid;
    }
}

/// Bodies take room: two that overlap are pushed apart, the lighter the more, so a swarm of small
/// ones packs close and a great one is hard to move. Heroes take room among foes too.
void keep_apart(World& w, const Board& b) {
  struct Body {
    Vector2* at;
    double radius, mass;
  };
  std::vector<Body> bodies;
  for (Foe& f : w.foes)
    if (f.health > 0 && !f.sieging) bodies.push_back({&f.at, foe_kinds()[std::size_t(f.kind)].radius * tile, foe_kinds()[std::size_t(f.kind)].mass()});
  if (bodies.empty()) return;
  for (Hero& h : w.heroes)
    if (standing(h)) bodies.push_back({&h.at, 0.3 * tile, numbers_of(h).mass});
  // Near ones only: a coarse grid of the bodies by tile.
  std::map<std::pair<int, int>, std::vector<std::size_t>> cells;
  for (std::size_t i = 0; i < bodies.size(); ++i) cells[{int(bodies[i].at->x / tile), int(bodies[i].at->y / tile)}].push_back(i);
  std::vector<Vector2> moved(bodies.size());
  for (std::size_t i = 0; i < bodies.size(); ++i) {
    const int cx = int(bodies[i].at->x / tile), cy = int(bodies[i].at->y / tile);
    for (int dy = -1; dy <= 1; ++dy)
      for (int dx = -1; dx <= 1; ++dx) {
        const auto at = cells.find({cx + dx, cy + dy});
        if (at == cells.end()) continue;
        effort += 12 * at->second.size(); // a raid packed at the keep has hundreds within a tile or two
        for (const std::size_t j : at->second) {
          if (j <= i) continue;
          const Vector2 d = *bodies[i].at - *bodies[j].at;
          const double room = bodies[i].radius + bodies[j].radius, len = d.length();
          if (len >= room) continue;
          const Vector2 way = len > 0.01 ? d * (1 / len) : Vector2{double((i * 7 + j) % 5) - 2, double((i * 3 + j) % 5) - 2}.normalized();
          const double overlap = (room - len) * 0.5, total = bodies[i].mass + bodies[j].mass;
          moved[i] += way * (overlap * bodies[j].mass / total);
          moved[j] -= way * (overlap * bodies[i].mass / total);
        }
      }
  }
  for (std::size_t i = 0; i < bodies.size(); ++i) {
    const Vector2 next = *bodies[i].at + moved[i];
    if (const auto c = b.cell(next); c && b.walkable(c->first, c->second)) *bodies[i].at = next;
  }
}

/// Fireballs that have flown their time land and burst, burning every foe in their reach.
void land_fireballs(World& w) {
  for (const Fireball& fb : w.fireballs) {
    if (w.tick < fb.lands_tick) continue;
    for (Foe& f : w.foes)
      if (f.health > 0 && f.at.distance_to(fb.lands) <= (fb.radius + foe_kinds()[std::size_t(f.kind)].radius) * tile) hurt(w, f, fb.damage, fb.by);
    w.marks.push_back({blast_mark, fb.lands, fb.lands, 0, 0, fb.radius * tile, 0.4});
  }
  std::erase_if(w.fireballs, [&](const Fireball& fb) { return w.tick >= fb.lands_tick; });
}

/// Foes that mend: themselves, and (a shaman) every foe about them.
void mend_foes(World& w) {
  for (const Foe& f : w.foes) {
    const FoeKind& k = foe_kinds()[std::size_t(f.kind)];
    if (f.health <= 0 || k.mends <= 0) continue;
    for (Foe& other : w.foes)
      if (other.health > 0 && other.at.distance_to(f.at) <= mend_reach * tile)
        other.health = std::min(other.most, other.health + k.mends * tick_seconds);
  }
  for (Foe& f : w.foes)
    if (const double r = foe_kinds()[std::size_t(f.kind)].regen; f.health > 0 && r > 0)
      f.health = std::min(f.most, f.health + r * tick_seconds);
}

void move_foes(World& w, const Board& b) {
  Taunts taunts;
  for (const Hero& h : w.heroes)
    if (standing(h)) {
      const Numbers n = numbers_of(h);
      taunts.push_back({h.id, n.taunt, n.seen});
    }
  // A raid marches together: as fast as its slowest, a little slower still, until it fights.
  std::vector<std::pair<int, double>> marching;
  for (const Raid& r : w.raids) marching.emplace_back(r.id, raid_pace(w, r));
  const auto march_of = [&](const Foe& f, double own) {
    for (const auto& [id, pace] : marching)
      if (id == f.raid) return std::min(own, pace);
    return own;
  };
  for (Foe& f : w.foes) {
    const FoeKind& k = foe_kinds()[std::size_t(f.kind)];
    if (f.health <= 0) continue;
    f.cooldown = std::max(0.0, f.cooldown - tick_seconds);
    if (f.sieging) {
      if (k.bursts > 0) burst(w, f, k, true);
      else if (f.cooldown <= 0) w.keep -= k.siege, f.cooldown = siege_every;
      continue;
    }
    if (f.shoved > 0) { // pushed: it goes where it is pushed, over ground only
      f.shoved -= tick_seconds;
      const Vector2 next = f.at + f.shove * tick_seconds;
      if (const auto c = b.cell(next); c && b.walkable(c->first, c->second)) f.at = next;
      else f.shoved = 0;
      continue;
    }
    choose_prey(w, f, taunts);
    const double step = f.snared > 0 ? 0 : k.pace * tile * tick_seconds; // a snared foe still strikes, but cannot walk
    if (Hero* h = f.prey ? hero_by_id(w, f.prey) : nullptr) {
      const double d = h->at.distance_to(f.at);
      if (k.shoot > 0 && d <= k.shoot_reach * tile) {
        // A ranged foe stands and shoots.
        if (f.cooldown <= 0) {
          w.bolts.push_back({f.at, h->id, true, k.shoot * f.might, 8 * tile, 0});
          f.cooldown = 1.8;
        }
        continue;
      }
      if (d <= (k.radius + 0.35) * tile) {
        if (k.bursts > 0) burst(w, f, k, false);
        else if (f.cooldown <= 0) h->health -= k.bite * f.might, f.cooldown = 1;
        continue;
      }
      if (const auto c = b.cell(h->at)) walk_toward(b, f.at, b.way_to(c->first, c->second, b.cell(f.at)), h->at, step);
      continue;
    }
    if (const auto keeps = home_of(w, f)) {
      // A camp's (or a site's) foe with no hero to fight goes back to it, and stays there.
      const Vector2 home = *keeps;
      if (f.at.distance_to(home) > tile * 1.2)
        if (const auto c = b.cell(home)) walk_toward(b, f.at, b.way_to(c->first, c->second, b.cell(f.at)), home, step);
      continue;
    }
    if (const auto c = b.cell(f.at); c && b.at(c->first, c->second) == 'K') {
      f.sieging = true, f.cooldown = 0.5;
      continue;
    }
    walk_toward(b, f.at, b.to_keep, b.keep, f.raid && step > 0 ? march_of(f, k.pace) * tile * tick_seconds : step);
  }
}

/// The next point on a walker's way to a goal: the middle of the next tile down its costs, or the
/// goal itself once near it (or when the goal is not ground to stand on).
Vector2 way_toward(const Board& b, Vector2 at, Vector2 goal) {
  if (at.distance_to(goal) <= tile * 1.3) return goal;
  const auto from = b.cell(at), to = b.cell(goal);
  if (!from || !to || !b.walkable(to->first, to->second)) return goal;
  const living::Grid g{.cols = b.cols, .rows = b.rows, .x = 0, .y = 0, .size = tile};
  if (const auto next = living::downhill(g, b.way_to(to->first, to->second, from), {from->first, from->second}))
    return b.middle(next->col, next->row);
  return goal;
}

/// The ground not yet seen a hero should go to next: near it, outward from the keep, that it can
/// walk to, kept wide of camps known and not cleared; none, if there is none.
std::optional<Vector2> nearest_unseen(const World& w, const Board& b, Vector2 from) {
  const auto c = b.cell(from);
  if (!c) return std::nullopt;
  const auto& camps = maps()[std::size_t(w.map)].camps;
  std::vector<Vector2> danger;
  for (int k = 0; k < int(camps.size()); ++k)
    if (!camp_cleared(w, k) && explored(w, camps[std::size_t(k)].col, camps[std::size_t(k)].row)) danger.push_back(camp_middle(w, k));
  const auto& costs = b.way_to(c->first, c->second); // from every tile to here: the same both ways
  effort += 150 * std::uint64_t(b.cols * b.rows);
  // Near first, but outward rather than about the keep: so it pushes into the realm, not round it.
  int best = -1;
  double best_score = 0;
  for (int r = 0; r < b.rows; ++r)
    for (int col = 0; col < b.cols; ++col) {
      const int i = b.index(col, r), cost = costs[std::size_t(i)];
      if (cost < 0 || explored(w, col, r) || !b.walkable(col, r)) continue;
      const Vector2 m = b.middle(col, r);
      if (std::ranges::any_of(danger, [&](Vector2 d) { return d.distance_to(m) < explore_wide_of * tile; })) continue;
      const double score = cost - 0.6 * m.distance_to(b.keep) / tile;
      if (best < 0 || score < best_score) best = i, best_score = score;
    }
  if (best < 0) return std::nullopt;
  return b.middle(best % b.cols, best / b.cols);
}

/// A hero's standing order, kept up: an explorer (or its group's first) is given the next unseen
/// ground once it has seen its last; an assault on a camp cleared becomes holding there.
void keep_stance(World& w, const Board& b, Hero& h) {
  if (h.stance == assault_stance && (h.target < 0 || camp_cleared(w, h.target))) h.stance = hold_stance, h.target = -1;
  if (h.stance != explore_stance) return;
  Party* party = nullptr;
  for (Party& p : w.parties)
    if (std::ranges::find(p.members, h.id) != p.members.end()) party = &p;
  if (party) // the group's first standing explorer leads it; the rest keep about its post
    for (const int id : party->members)
      if (const Hero* m = hero_by_id(w, id); m && standing(*m) && m->stance == explore_stance) {
        if (m->id != h.id) return;
        break;
      }
  const bool seen = h.has_goal && [&] { const auto c = b.cell(h.goal); return !c || explored(w, c->first, c->second); }();
  const bool risky = h.has_goal && [&] { // a camp found near where it was going: go elsewhere
    const auto& camps = maps()[std::size_t(w.map)].camps;
    for (int k = 0; k < int(camps.size()); ++k)
      if (!camp_cleared(w, k) && explored(w, camps[std::size_t(k)].col, camps[std::size_t(k)].row) &&
          camp_middle(w, k).distance_to(h.goal) < explore_wide_of * tile)
        return true;
    return false;
  }();
  if (h.has_goal && !seen && !risky && h.at.distance_to(h.goal) > tile * 0.6) return;
  if (party) // a group goes on only together: the leader waits for one left behind
    for (const int id : party->members)
      if (const Hero* m = hero_by_id(w, id); m && standing(*m) && m->at.distance_to(h.at) > tile * 4) return;
  if (const auto next = nearest_unseen(w, b, h.at)) {
    h.goal = *next, h.has_goal = true;
    if (party) party->post = *next;
    else h.post = *next;
  } else {
    h.stance = hold_stance, h.has_goal = false, h.post = h.at, h.going = false; // nothing left to see
    if (party) party->post = h.at;
  }
}

/// Heroes: risings, their attacks and skills, and their steps toward where they go.
} // namespace

bool can_walk(const World& w, const Hero& h) {
  if (!w.turn_running) return true; // between turns (and in cases) the world is not in a turn: no budget
  if (stamina_of(h) <= 1e-9) return false;
  if (const Party* p = party_of(w, h.id); p && h.stance == explore_stance) // a group going together goes as long as its least
    for (const int id : p->members)
      for (const Hero& m : w.heroes)
        if (m.id == id && m.stance == explore_stance && standing(m) && stamina_of(m) <= 1e-9) return false;
  return true;
}

namespace {

/// The nearest ground one can stand on to a point, on the line back toward `from` (a blink into a
/// lake lands on its shore).
Vector2 ground_toward(const Board& b, Vector2 from, Vector2 to) {
  for (int i = 0; i <= 20; ++i) {
    const Vector2 p = to + (from - to) * (i / 20.0);
    if (const auto c = b.cell(p); c && b.walkable(c->first, c->second)) return p;
  }
  return from;
}

/// A foe pushed: `tiles` away along a way, less the heavier it is, over `shove_seconds`.
void push(Foe& f, Vector2 way, double tiles) {
  if (way.length() < 0.01) return;
  const double far = tiles / std::max(1.0, foe_kinds()[std::size_t(f.kind)].mass()) * tile;
  f.shove = way.normalized() * (far / shove_seconds), f.shoved = shove_seconds;
}

void use_ability(World& w, const Board& b, Hero& h, const Numbers& n, int ability, Vector2 aim) {
  const Ability& a = abilities()[std::size_t(ability)];
  const Vector2 at = aimed(h, ability, aim);
  const double grown = 1 + 0.08 * (h.level - 1);
  h.mana = mana_of(h) - a.mana, h.used.push_back(ability);
  switch (a.kind) {
    case AbilityKind::blink:
    case AbilityKind::vault: {
      const Vector2 from = h.at, to = ground_toward(b, h.at, at);
      if (a.kind == AbilityKind::vault) w.traps.push_back({from, a.radius, a.damage * grown, 3, 0, 0.3, 40, h.id});
      h.at = to;
      if (h.going && h.stance == hold_stance && h.route.empty() && h.post.distance_to(to) < tile * 0.6) h.going = false;
      if (!h.going && h.stance == hold_stance) h.post = to; // it stands where it landed
      w.marks.push_back({blink_mark, from, to, 0, 0, 0, 0.4});
      break;
    }
    case AbilityKind::fireball: {
      const double angle = chance(w) * 6.2832, off = std::sqrt(chance(w)) * fireball_scatter * tile;
      const Vector2 lands = at + Vector2{std::cos(angle), std::sin(angle)} * off;
      w.fireballs.push_back({h.at, lands, w.tick + int(std::lround(fireball_flight / tick_seconds)), a.damage * grown, a.radius, h.id});
      break;
    }
    case AbilityKind::charge:
      h.charging = true, h.charge_to = ground_toward(b, h.at, at), h.charged.clear();
      break;
    case AbilityKind::gust: {
      const Vector2 dir = (at - h.at).length() > 0.01 ? (at - h.at).normalized() : Vector2{std::cos(h.facing), std::sin(h.facing)};
      for (Foe& f : w.foes) {
        const Vector2 d = f.at - h.at;
        const double along = d.x * dir.x + d.y * dir.y, across = std::abs(d.x * dir.y - d.y * dir.x);
        if (f.health <= 0 || along < 0 || along > a.range * tile || across > (a.radius + along / tile * 0.35) * tile) continue;
        hurt(w, f, a.damage * grown, h.id);
        push(f, d.length() > 1 ? d : dir, gust_push);
      }
      w.marks.push_back({gust_mark, h.at, h.at + dir * (a.range * tile), std::atan2(dir.y, dir.x), 0.7, a.range * tile, 0.4});
      break;
    }
  }
  (void)n;
}

/// A charging hero's tick: on toward where it charges, striking each foe it comes on once and
/// shoving it aside; it stops there, or at ground it cannot cross.
void charge_step(World& w, const Board& b, Hero& h, const Numbers& n) {
  const Ability* a = nullptr;
  for (const Ability& each : abilities())
    if (each.kind == AbilityKind::charge) a = &each;
  const double grown = 1 + 0.08 * (h.level - 1);
  const Vector2 d = h.charge_to - h.at;
  const double step = charge_pace * tile * tick_seconds;
  const Vector2 next = d.length() <= step ? h.charge_to : h.at + d.normalized() * step;
  const auto c = b.cell(next);
  if (!c || !b.walkable(c->first, c->second)) {
    h.charging = false;
    return;
  }
  if (d.length() > 0.01) h.facing = std::atan2(d.y, d.x);
  h.at = next;
  for (Foe& f : w.foes) {
    if (f.health <= 0 || std::ranges::find(h.charged, f.id) != h.charged.end()) continue;
    if (f.at.distance_to(h.at) > (foe_kinds()[std::size_t(f.kind)].radius + 0.35) * tile) continue;
    h.charged.push_back(f.id);
    hurt(w, f, (a ? a->damage : 25) * grown, h.id);
    const Vector2 side{-d.y, d.x}; // aside, off the charge's line
    const double which = (f.at - h.at).x * side.x + (f.at - h.at).y * side.y >= 0 ? 1 : -1;
    push(f, side * which + d.normalized() * 0.5, 1.5);
  }
  if (h.at.distance_to(h.charge_to) < 1) {
    h.charging = false;
    if (h.stance == hold_stance && !h.going) h.post = h.at;
  }
  (void)n;
}

void move_heroes(World& w, const Board& b, const Orders& orders) {
  for (Hero& h : w.heroes) {
    const Numbers ci = numbers_of(h);
    if (!standing(h)) {
      if ((h.down_for -= tick_seconds) <= 0) h.down_for = 0, h.health = ci.health, h.at = b.keep;
      continue;
    }
    if (ci.regen > 0 && h.health > 0) h.health = std::min(ci.health, h.health + ci.regen * tick_seconds);
    keep_stance(w, b, h);
    // Come where it was sent: on to the next place of its route, or, at its end, it stands there.
    if (h.going && h.stance == hold_stance && h.at.distance_to(h.post) < tile * 0.4) {
      if (!h.route.empty()) h.post = h.route.front(), h.route.erase(h.route.begin());
      else h.going = false;
    }
    Order o;
    int ability = -1;
    Vector2 aim;
    for (const auto& [id, given] : orders)
      if (id == h.id) {
        if (given.given) o = given;
        if (given.ability >= 0) ability = given.ability, aim = given.aim;
      }
    if (ability >= 0 && may_use(h, ability)) use_ability(w, b, h, ci, ability, aim); // first: where it stands after is what it thinks from
    if (!o.given) o = think(w, h);
    if (h.charging) { // a charge: no stamina, nothing else this tick
      charge_step(w, b, h, ci);
      continue;
    }
    if (!can_walk(w, h)) o.to = h.at; // its stamina spent: it holds its ground
    // Its attack, at the nearest foe in reach.
    h.cooldown = std::max(0.0, h.cooldown - tick_seconds), h.skill_wait = std::max(0.0, h.skill_wait - tick_seconds);
    Foe* nearest = nullptr;
    double best = 1e18;
    for (Foe& f : w.foes)
      if (const double d = f.at.distance_to(h.at); f.health > 0 && d < best) best = d, nearest = &f;
    if (nearest && h.cooldown <= 0 &&
        best <= (ci.attack.reach + foe_kinds()[std::size_t(nearest->kind)].radius) * tile) {
      attack(w, h, ci.attack, nearest->at, nearest->id);
      h.cooldown = ci.attack.every;
    }
    if (o.skill && h.skill_wait <= 0 && nearest && (ci.skill.kind == Attack::trap || best <= ci.skill.reach * tile * 1.2)) {
      attack(w, h, ci.skill, nearest->at, nearest->id);
      h.skill_wait = ci.skill.every;
    }
    // Its step: toward where it goes, kept apart from the others.
    Vector2 v = way_toward(b, h.at, o.to) - h.at; // round water and forest, not into them
    if (o.to.distance_to(h.at) > 2 && v.length() > 0.01) v = v.normalized();
    else v = {};
    for (const Hero& other : w.heroes)
      if (&other != &h && standing(other))
        if (const Vector2 apart = h.at - other.at; apart.length() < tile * 0.7 && apart.length() > 0.01)
          v += apart.normalized() * (0.8 * (1 - apart.length() / (tile * 0.7)));
    if (v.length() > 1) v = v.normalized();
    if (w.turn_running && o.to.distance_to(h.at) > 2) h.stamina = std::max(0.0, stamina_of(h) - tick_seconds); // walking tires
    double step = ci.pace * tile * tick_seconds * v.length();
    if (step > 0 && v.length() > 0) {
      const Vector2 next = h.at + v.normalized() * step;
      if (const auto c = b.cell(next); c && b.walkable(c->first, c->second)) {
        h.at = next;
      }
    }
    if (h.health <= 0) {
      h.down_for = fall_seconds, h.health = 0;
      w.marks.push_back({fall_mark, h.at, h.at, 0, 0, 0, 0.6});
    }
  }
}

/// The fallen foes: stones to the keep, experience to the hero that felled each.
void reap(World& w) {
  for (const Foe& f : w.foes) {
    if (f.health > 0) continue;
    const FoeKind& k = foe_kinds()[std::size_t(f.kind)];
    if (f.hurt_by < 0) continue; // it burst: nothing to take from it
    w.stones += k.stones;
    // Its experience is shared by the heroes near it (a party grows together), a little more
    // in all than one hero alone would have; none near, the one that felled it takes it all.
    if (!hero_by_id(w, f.hurt_by)) continue;
    const double exp = 4 + 3 * k.stones;
    std::vector<Hero*> near;
    for (Hero& h : w.heroes)
      if (standing(h) && (h.id == f.hurt_by || h.at.distance_to(f.at) <= share_reach * tile)) near.push_back(&h);
    const bool giant = foe_kinds()[std::size_t(f.kind)].health >= 400; // an ogre, a troll
    for (Hero* h : near) {
      if (giant) did(*h, Deed::giant);
      h->exp += near.size() == 1 ? exp : exp * 1.3 / double(near.size());
      while (h->exp >= exp_to_next(*h)) h->exp -= exp_to_next(*h), ++h->level, ++h->points;
    }
  }
  // A camp whose foes have all fallen is cleared: stones, and experience to every hero near it.
  std::vector<int> emptied;
  for (const Foe& f : w.foes)
    if (f.health <= 0 && f.camp >= 0 && std::ranges::find(emptied, f.camp) == emptied.end()) emptied.push_back(f.camp);
  std::erase_if(w.foes, [](const Foe& f) { return f.health <= 0; });
  std::erase_if(w.raids, [&](const Raid& r) { return std::ranges::none_of(w.foes, [&](const Foe& f) { return f.raid == r.id; }); });
  w.camps.resize(maps()[std::size_t(w.map)].camps.size());
  for (const int camp : emptied) {
    if (std::ranges::any_of(w.foes, [&](const Foe& f) { return f.camp == camp; })) continue;
    CampState& cs = w.camps[std::size_t(camp)];
    if (cs.cleared_on >= 0) continue;
    const Camp& c = maps()[std::size_t(w.map)].camps[std::size_t(camp)];
    const double richer = 1 + 0.5 * cs.times; // a camp come back gives more
    const bool great = great_camp(c.exp, c.base());
    if (great && cs.times == 0) find_legendary(w, c.name); // the first time: what it kept
    cs.cleared_on = w.turn, ++cs.times, w.stones += int(c.stones * richer), w.gold += int(camp_gold(c) * richer);
    tell(w, std::format("{} {}: {} gold, {} stones", c.name, c.base() ? "broken" : "cleared", int(camp_gold(c) * richer),
                        int(c.stones * richer)));
    for (Hero& h : w.heroes)
      if (standing(h) && h.at.distance_to(camp_middle(w, camp)) <= camp_reward_reach * tile) {
        if (great) did(h, c.base() ? Deed::base : Deed::lair);
        h.exp += c.exp * richer;
        while (h.exp >= exp_to_next(h)) h.exp -= exp_to_next(h), ++h.level, ++h.points;
      }
  }
}

} // namespace

Vector2 camp_middle(const World& w, int camp) {
  const Camp& c = maps()[std::size_t(w.map)].camps[std::size_t(camp)];
  return board_of(w.map).middle(c.col, c.row);
}

void look_about(World& w) { look_now(w); }

double keep_most(const World& w) { return keep_whole + wall_health * w.town.walls; }

Eyes eyes_of(const World& w) {
  const double dark = is_night(w) ? night_sight : 1;
  Eyes out{{board_of(w.map).keep, keep_sight * dark}};
  for (const Hero& h : w.heroes)
    if (standing(h)) out.emplace_back(h.at, numbers_of(h).sight * dark);
  for (const Post& p : w.posts) out.emplace_back(p.at, post_sight * dark);
  return out;
}

bool in_sight(const Eyes& eyes, Vector2 at) {
  return std::ranges::any_of(eyes, [&](const auto& e) { return e.first.distance_to(at) <= e.second * tile; });
}

bool explored(const World& w, int col, int row) {
  const Board& b = board_of(w.map);
  const std::size_t i = std::size_t(b.index(col, row));
  return b.inside(col, row) && i < w.explored.size() && w.explored[i];
}

void poison(World& w, Foe& f, double dps, int by) {
  if (f.health <= 0 || dps <= 0) return;
  f.poisoned = std::max(f.poisoned, dps), f.poison_left = poison_seconds;
  if (by) f.hurt_by = by, f.hurt = true;
  (void)w;
}

Vector2 raid_middle(const World& w, const Raid& r) {
  Vector2 sum;
  int n = 0;
  for (const Foe& f : w.foes)
    if (f.raid == r.id && f.health > 0) sum += f.at, ++n;
  return n ? sum * (1.0 / n) : camp_middle(w, r.base);
}

namespace {
/// A point's way left to the keep on foot, in the board's costs; -1 where it has none.
int way_left(const Board& b, Vector2 at) {
  const auto c = b.cell(at);
  return c ? b.to_keep[std::size_t(b.index(c->first, c->second))] : -1;
}
} // namespace

Vector2 first_to_keep(const World& w, const std::vector<Vector2>& points) {
  const Board& b = board_of(w.map);
  Vector2 best = points.empty() ? b.keep : points.front();
  int least = -1;
  for (const Vector2 p : points)
    if (const int left = way_left(b, p); left >= 0 && (least < 0 || left < least)) least = left, best = p;
  return best;
}

Vector2 raid_front(const World& w, const Raid& r) {
  std::vector<Vector2> at;
  for (const Foe& f : w.foes)
    if (f.raid == r.id && f.health > 0) at.push_back(f.at);
  return at.empty() ? camp_middle(w, r.base) : first_to_keep(w, at);
}

double raid_pace(const World& w, const Raid& r) {
  double slowest = 1e9;
  for (const Foe& f : w.foes)
    if (f.raid == r.id && f.health > 0) slowest = std::min(slowest, foe_kinds()[std::size_t(f.kind)].pace);
  return slowest >= 1e9 ? 0 : slowest * march_pace;
}

std::vector<Vector2> route_to_keep(const World& w, Vector2 from) {
  const Board& b = board_of(w.map);
  const living::Grid g = grid_of(b);
  std::vector<Vector2> route{from};
  auto at = b.cell(from);
  if (at && b.to_keep[std::size_t(b.index(at->first, at->second))] < 0) { // in water or wood: from the nearest ground
    std::optional<std::pair<int, int>> ground;
    for (int ring = 1; ring <= 4 && !ground; ++ring)
      for (int dr = -ring; dr <= ring && !ground; ++dr)
        for (int dc = -ring; dc <= ring && !ground; ++dc)
          if (const int c = at->first + dc, r = at->second + dr; b.inside(c, r) && b.to_keep[std::size_t(b.index(c, r))] >= 0)
            ground = std::pair{c, r};
    at = ground;
    if (at) route.push_back(b.middle(at->first, at->second));
  }
  for (int n = 0; at && n < b.cols * b.rows && b.at(at->first, at->second) != 'K'; ++n) {
    const auto next = living::downhill(g, b.to_keep, {at->first, at->second});
    if (!next) break;
    at = std::pair{next->col, next->row};
    route.push_back(b.middle(next->col, next->row));
  }
  return route;
}

std::vector<Vector2> raid_route(const World& w, const Raid& r) { return route_to_keep(w, raid_front(w, r)); }

int turns_along(const std::vector<Vector2>& route, double pace) {
  double tiles = 0;
  for (std::size_t i = 1; i < route.size(); ++i) tiles += route[i].distance_to(route[i - 1]) / tile;
  const double a_turn = pace * turn_seconds;
  return a_turn > 0 ? int(std::ceil(tiles / a_turn)) : 0;
}

int raid_turns_to_keep(const World& w, const Raid& r) { return turns_along(raid_route(w, r), raid_pace(w, r)); }

CampState camp_state(const World& w, int camp) {
  return camp >= 0 && camp < int(w.camps.size()) ? w.camps[std::size_t(camp)] : CampState{};
}
bool camp_cleared(const World& w, int camp) { return camp_state(w, camp).cleared_on >= 0; }
int camp_returns_in(const World& w, int camp) {
  const CampState cs = camp_state(w, camp);
  return cs.cleared_on < 0 ? -1 : std::max(0, cs.cleared_on + camp_return_turns - w.turn);
}

const Party* party_of(const World& w, int hero) {
  for (const Party& p : w.parties)
    if (std::ranges::find(p.members, hero) != p.members.end()) return &p;
  return nullptr;
}

void leave_party(World& w, int hero) {
  for (Party& p : w.parties) std::erase(p.members, hero);
  std::erase_if(w.parties, [](const Party& p) { return p.members.empty(); });
}

void join_party(World& w, int hero, int party) {
  leave_party(w, hero);
  for (Party& p : w.parties)
    if (p.id == party) {
      p.members.push_back(hero);
      return;
    }
  Vector2 at;
  if (const Hero* h = hero_by_id(w, hero)) at = h->post;
  w.parties.push_back({party, at, {hero}});
}

void make_group(World& w, const std::vector<int>& heroes, int group) {
  for (const int id : group_of(w, group)) leave_party(w, id);
  Vector2 mid;
  int n = 0;
  for (const int id : heroes)
    if (const Hero* h = hero_by_id(w, id)) join_party(w, id, group), mid += h->at, ++n;
  if (n) set_party_post(w, group, mid * (1.0 / n));
}

std::vector<int> group_of(const World& w, int group) {
  for (const Party& p : w.parties)
    if (p.id == group) return p.members;
  return {};
}

Vector2 ring_place(Vector2 to, int i, int n) {
  if (n <= 1) return to;
  const double a = -1.5708 + 6.2832 * double(i) / double(n);
  return to + Vector2{std::cos(a), std::sin(a)} * (tile * 0.9);
}

void send(World& w, const std::vector<int>& heroes, Vector2 to, bool then) {
  std::vector<int> going;
  for (const int id : heroes)
    if (Hero* h = hero_by_id(w, id)) {
      const Party* p = party_of(w, id);
      const bool whole = p && std::ranges::all_of(p->members, [&](int m) { return std::ranges::find(heroes, m) != heroes.end(); });
      if (whole) set_party_post(w, p->id, to); // a group sent whole stays one
      else if (p) leave_party(w, id);
      going.push_back(id);
    }
  // Each its own place about the point, ringed, so they do not stand on one spot.
  for (std::size_t i = 0; i < going.size(); ++i) {
    Hero* h = hero_by_id(w, going[i]);
    const Vector2 there = ring_place(to, int(i), int(going.size()));
    if (then && h->going && h->stance == hold_stance) {
      h->route.push_back(there);
      continue;
    }
    h->stance = hold_stance, h->has_goal = false, h->target = -1;
    h->post = there, h->going = true, h->route.clear();
  }
}

void stay(World& w, const std::vector<int>& heroes) {
  for (Party& p : w.parties) {
    Vector2 sum;
    int n = 0;
    for (const int id : heroes)
      if (const Hero* h = hero_by_id(w, id); h && std::ranges::find(p.members, id) != p.members.end()) sum += h->at, ++n;
    if (n) p.post = sum * (1.0 / n);
  }
  for (const int id : heroes)
    if (Hero* h = hero_by_id(w, id)) h->post = h->at, h->stance = hold_stance, h->has_goal = false, h->going = false, h->route.clear();
}

void explore(World& w, const std::vector<int>& heroes) {
  for (const int id : heroes)
    if (Hero* h = hero_by_id(w, id)) h->stance = explore_stance, h->has_goal = false, h->target = -1;
}

void assault(World& w, const std::vector<int>& heroes, int camp) {
  if (camp < 0 || camp >= int(maps()[std::size_t(w.map)].camps.size())) return;
  send(w, heroes, camp_middle(w, camp));
  for (const int id : heroes)
    if (Hero* h = hero_by_id(w, id)) h->stance = assault_stance, h->target = camp, h->has_goal = false;
}

int camp_at(const World& w, Vector2 at) {
  const auto& camps = maps()[std::size_t(w.map)].camps;
  for (int c = 0; c < int(camps.size()); ++c)
    if (camp_middle(w, c).distance_to(at) <= tile * 1.5) return c;
  return -1;
}

void set_party_post(World& w, int party, Vector2 at) {
  for (Party& p : w.parties)
    if (p.id == party) p.post = at;
}

Vector2 post_of(const World& w, const Hero& h) {
  const Party* p = party_of(w, h.id);
  if (!p || h.stance != explore_stance) return h.post; // a group keeps together only while it explores
  const auto at = std::ranges::find(p->members, h.id) - p->members.begin();
  const double n = double(p->members.size());
  if (n <= 1) return p->post;
  const double a = -1.5708 + 6.2832 * double(at) / n;
  return p->post + Vector2{std::cos(a), std::sin(a)} * (tile * 0.9);
}

void step(World& w, const Orders& orders) {
  const Board& b = board_of(w.map);
  effort += 100'000 + 2'500 * w.foes.size();
  ++w.tick;
  if (w.turn_running) w.turn_time += tick_seconds;
  move_heroes(w, b, orders);
  move_foes(w, b);
  keep_apart(w, b);
  land_fireballs(w);
  keep_shoots(w, b);
  burn_posts(w);
  mend_foes(w);
  afflict(w);
  move_attacks(w);
  reap(w);
  look_about(w);
  visit_sites(w);
  w.keep = std::max(0.0, w.keep);
  // A turn's end: bases grow and raid, camps settle, and at a day's end the town's day is done.
  if (w.turn_running && w.turn_time >= turn_seconds - 1e-9) {
    w.turn_running = false;
    if (w.keep > 0) {
      launch_raids(w), settle_camps(w);
      if (w.turn % turns_a_day == 0) day_held(w);
      look_about(w); // what the turn's end brought is seen as the next is planned
    }
  }
}

} // namespace realm
