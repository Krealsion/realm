// realm-balance: plays a whole realm with a plain policy and says how it went, a line a day, so a
// change to the numbers can be weighed against the last. Not a case: nothing here passes or fails.
//
//   realm-balance [turns] [policy] [seed] [quiet]
//
// Policies:
// - `hold`: every hero holds by the keep; the town is left as it starts.
// - `scout`: as hold, and the Scout watches the north.
// - `town`: as hold, and the town is run (below).
// - `out`: a player who goes out. The town is run; the Scout explores for three days, then watches
//   the way from the nearest base standing; the rest go together as one band. They come home to
//   meet a raid seen that would come before they could be home with a turn to spare, and to mend
//   when worn. Otherwise they do, in
//   order: a quest's camp; a site found and waiting (a dungeon or a challenge only when strong
//   enough for it); the nearest base known that they are strong enough for (camps come back, so a
//   band that took every camp first would never get to one); the nearest camp known and not
//   cleared that they are strong enough for; and with nothing known they explore.
// - `out1`: as out, with the first hero who joins kept at the keep.
//
// Running the town: idle workers go to the gold mine (to woodcutting while timber is short of the
// next building), and to masonry while the keep is hurt; a worker is hired while gold is spare, up to eight; the smithy, then the
// barracks, then the infirmary are raised and hastened with stones; a hero is hired at the barracks
// up to seven, by class in turn; each hero is forged the first item it can afford for an empty slot,
// and its items improved (the first choice) while ore and stones last. What gold is left past a
// reserve of 120 goes to the keep, an archer and a wall by turns; the Scout raises a watch post
// where it watches.
// Each hero learns the first node it can and evolves into the first stage it can, between turns,
// and a shrine's first blessing is taken.
//
// REALM_DARE in the environment sets how bold the band is (12 unless set). REALM_NO_SINKS leaves the
// late buys alone: no walls, archers or watch posts.
//
// `seed` changes the chance stream, so one policy can be played a few times. `quiet` prints the end
// alone; `every` prints every turn, with how far the heroes are and the raids under way.
#include "growth.hpp"
#include "sim.hpp"
#include "sites.hpp"
#include "town.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

using namespace realm;

namespace {

/// How strong a band is, by its heroes' levels: a camp is taken on once its experience is at most
/// this times the band's levels together.
double dare = 12; // set by REALM_DARE
constexpr int watch_from = 6;    ///< the turn the Scout stops exploring and watches
constexpr double watch_out = 12 * map_scale; ///< tiles from the keep it watches at (a dozen as the map was written)

double band_levels(const World& w, const std::vector<int>& band) {
  double n = 0;
  for (const Hero& h : w.heroes)
    if (std::ranges::find(band, h.id) != band.end()) n += h.level;
  return n;
}

double band_health(const World& w, const std::vector<int>& band) {
  double have = 0, most = 0;
  for (const Hero& h : w.heroes)
    if (std::ranges::find(band, h.id) != band.end()) have += std::max(0.0, h.health), most += numbers_of(h).health;
  return most > 0 ? have / most : 0;
}

/// What a camp asks of a band: its experience, more for each time it has come back.
double camp_threat(const World& w, int c) {
  const Camp& camp = maps()[std::size_t(w.map)].camps[std::size_t(c)];
  const int strength = camp_state(w, c).strength; // a base's garrison grows with it
  return camp.exp * (1 + 0.6 * camp_state(w, c).times) * garrison_toughness(strength) * std::sqrt(raid_might(strength));
}

void grow(World& w) {
  // Legendaries found go to the first hero whose slot is empty or holds no legendary.
  for (int i = 0; i < int(w.vault.size());) {
    const ItemKind& k = item_kinds()[std::size_t(w.vault[std::size_t(i)].item)];
    Hero* to = nullptr;
    for (Hero& h : w.heroes)
      if (const int held = owned_in(h, k.slot); k.legendary && (held < 0 || !item_kinds()[std::size_t(h.items[std::size_t(held)].item)].legendary)) {
        to = &h;
        break;
      }
    if (to) take_from_vault(w, *to, i);
    else ++i;
  }
  for (Hero& h : w.heroes) {
    for (int f = 0; f < int(feats().size()); ++f) learn_feat(h, f); // feats first: they are worth more
    if (const auto open = learnable(h); !open.empty() && h.points >= open.front()->cost) learn(h, open.front()->id);
    if (const auto can = evolutions(h); !can.empty()) evolve(h, can.front()), h.health = numbers_of(h).health;
  }
  if (w.choosing >= 0) choose_blessing(w, 0);
}

/// Whether the town buys walls and archers with what is left, and the Scout raises watch posts.
bool sinks = true;
constexpr int reserve = 120; ///< gold kept back for heroes and items

void run_town(World& w) {
  static const int order[] = {smithy_building, barracks_building, infirmary_building};
  for (const int b : order)
    if (raised(w, b) < 0) {
      raise(w, b);
      break;
    }
  for (const int b : order)
    while (hasten(w, b)) {}
  int next_timber = 0;
  for (const int b : order)
    if (raised(w, b) < 0) {
      next_timber = building_kinds()[std::size_t(b)].timber;
      break;
    }
  while (w.town.workers < 8 && w.gold >= worker_cost(w) + 40) hire_worker(w);
  while (idle_workers(w) > 0) assign(w, w.town.timber < next_timber ? 1 : 0, +1);
  if (w.town.timber >= next_timber && w.town.tasks.size() > 1 && w.town.tasks[1] > 0) assign(w, 1, -1), assign(w, 0, +1);
  // Masons while the keep is hurt, two at most; back to the mine once it is whole.
  const int masonry = 4, masons = w.town.tasks.size() > 4 ? w.town.tasks[4] : 0;
  if (w.keep < keep_whole * 0.9 && masons < 2 && w.town.tasks[0] > 0) assign(w, 0, -1), assign(w, masonry, +1);
  if (w.keep >= keep_whole && masons > 0) assign(w, masonry, -1), assign(w, 0, +1);
  if (stands(w, barracks_building) && w.heroes.size() < 7) hire_hero(w, int(w.heroes.size()) % int(classes().size()));
  for (Hero& h : w.heroes)
    for (int k = 0; k < int(item_kinds().size()); ++k)
      if (owned_in(h, item_kinds()[std::size_t(k)].slot) < 0 && forge_item(w, h, k)) break;
  for (Hero& h : w.heroes)
    for (int i = 0; i < int(h.items.size()); ++i) improve(w, h, i, 0);
  if (!sinks) return;
  // What is left, past a reserve, on the keep: an archer, then a wall, by turns.
  for (bool bought = true; bought;) {
    bought = false;
    const bool archer_first = w.town.archers <= w.town.walls;
    for (int k = 0; k < 2 && !bought; ++k) {
      const bool archer = (k == 0) == archer_first;
      const auto [gold, stones] = archer ? archers_cost(w) : walls_cost(w);
      if (w.gold >= gold + reserve && w.stones >= stones) bought = archer ? add_archer(w) : raise_walls(w);
    }
  }
}

/// What the band is doing, said.
std::string doing;

void lead_out(World& w, bool keeper) {
  const Board& b = board_of(w.map);
  const MapInfo& m = maps()[std::size_t(w.map)];
  int scout = -1, kept = -1;
  for (const Hero& h : w.heroes)
    if (h.cls == 3 && scout < 0) scout = h.id;
  if (keeper && w.heroes.size() > 4) kept = w.heroes[4].id; // the first come after the four the realm begins with
  std::vector<int> band;
  for (const Hero& h : w.heroes)
    if (h.id != scout && h.id != kept) band.push_back(h.id);
  // The Scout explores for the first days; then it watches the way from the nearest base standing,
  // a dozen tiles out, so raids are seen turns before they come.
  if (scout >= 0) {
    int watch = -1;
    double nearest = 1e18;
    for (int c = 0; c < int(m.camps.size()); ++c)
      if (m.camps[std::size_t(c)].base() && !camp_cleared(w, c) && explored(w, m.camps[std::size_t(c)].col, m.camps[std::size_t(c)].row))
        if (const double d = camp_middle(w, c).distance_to(b.keep); d < nearest) nearest = d, watch = c;
    if (w.turn < watch_from || watch < 0) {
      if (hero_by_id(w, scout)->stance != explore_stance) explore(w, {scout});
    } else {
      const auto way = route_to_keep(w, camp_middle(w, watch));
      Vector2 post = way.front();
      for (const Vector2 p : way)
        if (p.distance_to(b.keep) <= watch_out * tile) {
          post = p;
          break;
        }
      send(w, {scout}, post);
      // Where it watches, a post, so the Scout can be spared to watch the next base's way.
      if (const Hero* s = hero_by_id(w, scout); sinks && s->at.distance_to(post) < tile && w.gold >= post_cost(w) + reserve)
        raise_post(w, *s);
    }
  }
  if (kept >= 0) send(w, {kept}, b.keep + Vector2{0, tile * 1.6});
  if (band.empty()) return;
  // A raid seen that will come before the band could be home, and a turn to spare: home to meet it.
  double far = 0, slowest = 1e9; // slowest: tiles a turn, on the stamina a turn gives
  for (const Hero& h : w.heroes)
    if (std::ranges::find(band, h.id) != band.end())
      far = std::max(far, h.at.distance_to(b.keep) / tile), slowest = std::min(slowest, numbers_of(h).pace * numbers_of(h).stamina_regen);
  const int home_in = int(std::ceil(far / slowest));
  for (const Raid& r : w.raids)
    if (r.seen_on >= 0 && raid_turns_to_keep(w, r) <= home_in + 1) {
      send(w, band, b.keep + Vector2{0, tile * 1.6});
      doing = "meets a raid";
      return;
    }
  // Worn: home to mend.
  if (band_health(w, band) < 0.4) {
    send(w, band, b.keep + Vector2{0, tile * 1.6});
    doing = "mends";
    return;
  }
  const Hero* lead = hero_by_id(w, band.front());
  // Still at a camp not cleared, or a site under way: keep at it.
  if (lead->stance == assault_stance) return;
  for (int s = 0; s < int(m.sites.size()); ++s)
    if (site_state(w, s).stage == site_under_way && site_middle(w, s).distance_to(post_of(w, *lead)) < 2 * tile) return;
  const double levels = band_levels(w, band);
  // A quest's camp.
  for (const Quest& q : w.quests)
    if (!q.done && q.until >= w.turn && !camp_cleared(w, q.camp) && camp_threat(w, q.camp) <= dare * levels) {
      assault(w, band, q.camp);
      doing = std::string("quest: ") + m.camps[std::size_t(q.camp)].name;
      return;
    }
  // A site found and waiting, nearest first.
  int best = -1;
  double nearest = 1e18;
  for (int s = 0; s < int(m.sites.size()); ++s) {
    const Site& site = m.sites[std::size_t(s)];
    if (!site_found(w, s) || site_state(w, s).stage != site_waiting) continue;
    if (site.kind == SiteKind::quest && std::ranges::any_of(w.quests, [&](const Quest& q) { return q.site == s; })) continue;
    if ((site.kind == SiteKind::dungeon || site.kind == SiteKind::challenge) && site.exp > dare * levels * 0.8) continue;
    const double d = site_middle(w, s).distance_to(b.keep);
    if (d < nearest) nearest = d, best = s;
  }
  if (best >= 0) {
    send(w, band, site_middle(w, best));
    doing = std::string("to ") + m.sites[std::size_t(best)].name;
    return;
  }
  // The nearest base known that the band dares, else the nearest camp.
  for (const bool bases : {true, false}) {
    best = -1, nearest = 1e18;
    for (int c = 0; c < int(m.camps.size()); ++c) {
      const Camp& camp = m.camps[std::size_t(c)];
      if (camp.base() != bases || camp_cleared(w, c) || !explored(w, camp.col, camp.row)) continue;
      if (camp_threat(w, c) > dare * levels) continue;
      const double d = camp_middle(w, c).distance_to(b.keep);
      if (d < nearest) nearest = d, best = c;
    }
    if (best >= 0) {
      assault(w, band, best);
      doing = std::string("assaults ") + m.camps[std::size_t(best)].name;
      return;
    }
  }
  if (lead->stance != explore_stance) explore(w, band);
  doing = "explores";
}

} // namespace

int main(int argc, char** argv) {
  const int turns = argc > 1 ? std::atoi(argv[1]) : 60;
  const std::string policy = argc > 2 ? argv[2] : "hold";
  const bool quiet = argc > 4 && std::string(argv[4]) == "quiet", every = argc > 4 && std::string(argv[4]) == "every";
  if (const char* d = std::getenv("REALM_DARE")) dare = std::atof(d);
  if (std::getenv("REALM_NO_SINKS")) sinks = false;
  World w = begin_world(0);
  if (argc > 3) w.chance += std::strtoull(argv[3], nullptr, 10) * 0x9E3779B97F4A7C15ull;
  const Board& b = board_of(0);
  const MapInfo& m = maps()[0];
  const bool town = policy != "hold" && policy != "scout", out = policy.starts_with("out");
  if (policy == "scout") // the Scout sent out to watch, where it then stands
    for (const Hero& h : std::vector<Hero>(w.heroes))
      if (h.cls == 3) send(w, {h.id}, b.middle(36 * map_scale + 1, 10 * map_scale + 1));
  if (!quiet) std::printf("turn  keep  gold stones  raids foes  cleared sites  bases   heroes (stage level)  band\n");
  int falls = 0;
  double lowest = w.keep;
  std::vector<int> broke(m.camps.size(), -1);
  for (int t = 0; t < turns && w.keep > 0 && !realm_won(w); ++t) {
    grow(w);
    if (town) run_town(w);
    if (out) lead_out(w, policy == "out1");
    begin_turn(w);
    while (w.turn_running) {
      const auto down = [&] { return int(std::ranges::count_if(w.heroes, [](const Hero& h) { return !standing(h); })); };
      const int before = down();
      step(w, {});
      falls += std::max(0, down() - before);
    }
    lowest = std::min(lowest, w.keep);
    for (int c = 0; c < int(m.camps.size()); ++c)
      if (m.camps[std::size_t(c)].base() && camp_cleared(w, c) && broke[std::size_t(c)] < 0) broke[std::size_t(c)] = w.turn;
    if (quiet || (w.turn % turns_a_day && !every)) continue;
    int cleared = 0, done = 0;
    for (int c = 0; c < int(m.camps.size()); ++c) cleared += camp_state(w, c).times;
    for (int s = 0; s < int(m.sites.size()); ++s) done += site_state(w, s).stage == site_done;
    std::printf("%4d  %4.0f  %4d %6d  %5zu %4zu  %7d %5d  ", w.turn, w.keep, w.gold, w.stones, w.raids.size(), w.foes.size(), cleared,
                done);
    for (int c = 0; c < int(m.camps.size()); ++c)
      if (m.camps[std::size_t(c)].base()) std::printf(camp_cleared(w, c) ? "  - " : "%3d ", camp_state(w, c).strength);
    std::printf("  ");
    for (const Hero& h : w.heroes) std::printf(" %s %d", stages()[std::size_t(stage_of(h))].name, h.level);
    std::printf("  %s", out ? doing.c_str() : "");
    if (every) {
      double far = 0;
      for (const Hero& h : w.heroes) far = std::max(far, h.at.distance_to(b.keep) / tile);
      std::printf(" (farthest %.0f tiles)", far);
      for (const Raid& r : w.raids)
        std::printf(" [raid %d%s %d turns, at %.0f,%.0f]", r.count, r.seen_on >= 0 ? " seen" : "", raid_turns_to_keep(w, r),
                    raid_middle(w, r).x / tile, raid_middle(w, r).y / tile);
    }
    std::printf("\n");
  }
  if (!quiet)
    for (const Raid& r : w.raids) {
      int n = 0, fighting = 0;
      for (const Foe& f : w.foes)
        if (f.raid == r.id) ++n, fighting += f.prey != 0;
      std::printf("raid from %s, out since turn %d: %d of %d left, %d fighting, %.0f tiles from the keep, pace %.2f\n",
                  m.camps[std::size_t(r.base)].name, r.left_on, n, r.count, fighting, raid_middle(w, r).distance_to(b.keep) / tile,
                  raid_pace(w, r));
    }
  if (!quiet) {
    int seen = 0;
    for (const std::uint8_t e : w.explored) seen += e;
    std::printf("explored %d%% of the ground; camps not cleared:", int(100.0 * seen / double(std::max<std::size_t>(1, w.explored.size()))));
    for (int c = 0; c < int(m.camps.size()); ++c)
      if (!camp_cleared(w, c))
        std::printf(" %s%s,", m.camps[std::size_t(c)].name, explored(w, m.camps[std::size_t(c)].col, m.camps[std::size_t(c)].row) ? "" : " (unseen)");
    std::printf("\n");
  }
  int cleared = 0, camps_once = 0, done = 0, top = 0;
  for (int c = 0; c < int(m.camps.size()); ++c) cleared += camp_state(w, c).times, camps_once += camp_state(w, c).times > 0;
  for (int s = 0; s < int(m.sites.size()); ++s) done += site_state(w, s).stage == site_done;
  int legendaries = 0, learned = 0;
  for (const Hero& h : w.heroes) {
    top = std::max(top, h.level), learned += int(h.feats.size());
    for (const Owned& o : h.items) legendaries += item_kinds()[std::size_t(o.item)].legendary;
  }
  std::string fell;
  for (int c = 0; c < int(m.camps.size()); ++c)
    if (m.camps[std::size_t(c)].base()) fell += broke[std::size_t(c)] < 0 ? " -" : " " + std::to_string(broke[std::size_t(c)]);
  std::printf("%-5s seed %-3s %s at turn %d (day %d): keep %.0f (lowest %.0f), %zu heroes (top level %d), %d falls, camps "
              "cleared %d (%d of %zu once), bases broken on turns%s, sites %d of %zu, gold %d, stones %d, walls %d, archers %d, "
              "posts %zu, legendaries %d (vault %zu), feats %d\n",
              policy.c_str(), argc > 3 ? argv[3] : "0",
              w.keep <= 0 ? "the keep fell" : realm_won(w) ? "the realm is free" : "still standing", w.turn, day_of(w), w.keep, lowest,
              w.heroes.size(), top, falls, cleared, camps_once, m.camps.size(), fell.c_str(), done, m.sites.size(), w.gold, w.stones,
              w.town.walls, w.town.archers, w.posts.size(), legendaries, w.vault.size(), learned);
  return 0;
}
