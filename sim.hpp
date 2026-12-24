#pragma once

// The world moved on one fixed tick at a time. Same world, same orders, same outcome: what the
// planning's rewinding stands on.

#include "content.hpp"
#include "world.hpp"

#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace realm {

/// A map as the world walks it: its tiles, gates and keep, and every tile's cost to the keep.
struct Board {
  int cols = 0, rows = 0;
  std::vector<std::string> tiles;
  std::vector<int> gates;      ///< tile indices
  std::vector<int> keep_tiles;
  Vector2 keep;                ///< the keep's middle
  std::vector<int> to_keep;    ///< each tile's cost to the keep, for foes on foot (-1: none)

  char at(int col, int row) const;
  bool inside(int col, int row) const { return col >= 0 && row >= 0 && col < cols && row < rows; }
  /// Ground one on foot can stand on.
  bool walkable(int col, int row) const;
  std::optional<std::pair<int, int>> cell(Vector2 p) const;
  Vector2 middle(int col, int row) const { return {(col + 0.5) * tile, (row + 0.5) * tile}; }
  int index(int col, int row) const { return row * cols + col; }
  /// Each tile's cost to a tile: of every tile, or, for a walker, of those no further from it than the tile `from`, which
  /// is all that its next step asks; -1 where there is none, or none yet. Those asked for lately are kept, so what this
  /// gives holds until the next is asked for.
  const std::vector<int>& way_to(int col, int row, std::optional<std::pair<int, int>> from = std::nullopt) const;
};
const Board& board_of(int map);

/// Orders for the heroes in hand this tick, by hero id.
using Orders = std::vector<std::pair<int, Order>>;

/// A new world on a map: the keep whole, the first three heroes at it.
World begin_world(int map);
/// The scale a world's places are at. A world kept before the realm grew has no `scale` of its own
/// (it takes a fresh world's), so it is told by its ground explored, kept a tile a cell.
int scale_of(const World& w);
/// A world kept at another scale of the map (`scale_of`) brought to `to`: every place
/// in it moved with the land, ground explored grown or shrunk with it. Back and forth are the same
/// world, but what moved within a tile of the larger is rounded to its block.
void rescale(World& w, int to);
/// Begins the next turn: `turn_seconds` of the world, played out by `step`.
void begin_turn(World& w);
/// The day a world is in, from 1.
int day_of(const World& w);
/// Whether the turn under way (or, between turns, the next) is in the night: the last
/// `night_turns` of a day. Everyone sees less.
bool is_night(const World& w);
/// Whether every base of the map is broken.
bool realm_won(const World& w);

// ---- what is known: sight, ground explored ----
/// Tiles the keep sees about it.
constexpr double keep_sight = 6;
/// The most health the keep has: whole, and more for each wall raised.
double keep_most(const World& w);
/// Who sees, where and how far (tiles): the keep, every standing hero and every watch post.
using Eyes = std::vector<std::pair<Vector2, double>>;
Eyes eyes_of(const World& w);
bool in_sight(const Eyes& eyes, Vector2 at);
/// What the heroes and the keep see now is taken in: ground explored, foes last seen, raids and
/// bases spotted. `step` does it every tick; a world kept from before sight is given it once.
void look_about(World& w);
/// Whether a tile has ever been seen.
bool explored(const World& w, int col, int row);

// ---- raids, as the player is shown them ----
/// Where a raid is: the middle of its foes.
Vector2 raid_middle(const World& w, const Raid& r);
/// Of points, the one with the least way left to the keep on foot: the first to arrive.
Vector2 first_to_keep(const World& w, const std::vector<Vector2>& points);
/// Where a raid's first will come from: its foe with the least way left to the keep. A raid's way
/// and its turns are reckoned from here, not from its middle, so a raid spread wide is not said to
/// be further off than its front is.
Vector2 raid_front(const World& w, const Raid& r);
/// How fast a raid marches, in tiles a second: its slowest member's pace, a little slower.
double raid_pace(const World& w, const Raid& r);
/// The way a raid will walk from where it is to the keep, a point a tile.
std::vector<Vector2> raid_route(const World& w, const Raid& r);
/// The way foes walk from a point to the keep, a point a tile (from where a raid was last seen). A
/// point on ground no foot can stand on starts from the nearest ground that can.
std::vector<Vector2> route_to_keep(const World& w, Vector2 from);
/// Turns a route takes at a pace (tiles a second).
int turns_along(const std::vector<Vector2>& route, double pace);
/// Turns until a raid reaches the keep, marching as it does.
int raid_turns_to_keep(const World& w, const Raid& r);
/// One tick.
void step(World& w, const Orders& orders);
/// What the ticks played so far were to work out, in rough machine steps, for whoever plays many at once and may not go
/// on for long: a tick is a few hundred thousand, and one in which a way across the realm is asked for some millions.
std::uint64_t worked_out();

/// A hero's stamina now: seconds of walking it has left. It walks only while it has some (a group
/// exploring together, while each of them has); then it holds its ground, striking what comes in
/// reach. Each turn gives back its `stamina_regen`, up to its most.
double stamina_of(const Hero& h);
/// A hero's mana now, for its abilities.
double mana_of(const Hero& h);
/// Whether a hero can walk on: stamina left, and (exploring together) its group's too.
bool can_walk(const World& w, const Hero& h);
/// Whether a hero may use an ability now: its own class's, mana enough, and (once a turn) not used.
bool may_use(const Hero& h, int ability);
/// Where an ability aimed at a point takes effect: the point, brought within the ability's range.
Vector2 aimed(const Hero& h, int ability, Vector2 aim);
/// Seconds a fallen hero is down before it rises at the keep.
constexpr double fall_seconds = 8;

// ---- for the parts of the step (attacks.cpp, minds.cpp) ----
double chance(World& w);
Foe* foe_by_id(World& w, int id);
Hero* hero_by_id(World& w, int id);
bool standing(const Hero& h);
/// Poison in a foe: damage a second for `poison_seconds`, put to the hero that dealt it.
void poison(World& w, Foe& f, double dps, int by);
/// Damage to a foe, put to the hero that dealt it (who drinks its share, if it leeches).
void hurt(World& w, Foe& f, double damage, int by);
/// The hero strikes with a strike at a foe (or a point, for a grenade).
void attack(World& w, Hero& h, const Strike& s, Vector2 toward, int target);
/// Bolts, grenades and twin beams move on; marks fade.
void move_attacks(World& w);
/// Where a hero not in hand goes this tick, and whether it uses its skill.
Order think(const World& w, const Hero& h);

// ---- camps and parties ----
/// How foes come out of a list ("3 grunt, 1 brute"): whose they are, and how strong.
struct Spawning {
  int camp = -1, site = -1;
  double toughness = 1, might = 1; ///< health, and blows, times their kind's
  int more_of_first = 0;           ///< more of the first kind listed
};
/// Foes from a list, ringed about a point; how many came.
int spawn_foes(World& w, std::string_view list, Vector2 around, const Spawning& how);
/// Where a foe that keeps a camp or a site goes back to; none for a raider.
std::optional<Vector2> home_of(const World& w, const Foe& f);
/// A site's middle, in the world.
Vector2 site_middle(const World& w, int site);
/// A camp's middle, in the world.
Vector2 camp_middle(const World& w, int camp);
/// A camp's state (none yet: standing, never cleared).
CampState camp_state(const World& w, int camp);
bool camp_cleared(const World& w, int camp);
/// Waves until a cleared camp comes back, or -1 if it stands.
int camp_returns_in(const World& w, int camp);
constexpr double camp_leash = 7;   ///< tiles from its camp past which a camp's foe turns back
constexpr double camp_reward_reach = 8; ///< tiles from a cleared camp within which heroes share its experience
/// Puts a hero in a party (made if there is none of that id), out of any other.
void join_party(World& w, int hero, int party);
void leave_party(World& w, int hero);
/// Makes heroes a control group (a party, `group` 1 to 10): those in it before leave it, and these
/// leave any other; it holds where they stand together. No heroes: the group is gone.
void make_group(World& w, const std::vector<int>& heroes, int group);
/// The heroes of a group, by id; none if there is no such group.
std::vector<int> group_of(const World& w, int group);
/// Sends heroes to a point, each to its own place about it (a group sent whole stays one; the rest
/// leave theirs); once there each stands where it is. `then`: the point comes after where each is
/// going already, as the next place of its route.
void send(World& w, const std::vector<int>& heroes, Vector2 to, bool then = false);
/// The `i`th of `n` heroes' own place about a point they are sent to, ringed.
Vector2 ring_place(Vector2 to, int i, int n);
/// Heroes hold where they stand now (after a planned turn: where it left them). A group of which
/// any were among them holds about where those stand.
void stay(World& w, const std::vector<int>& heroes);
/// Heroes go and see what is not yet seen, keeping off camps known and not cleared; a group goes
/// together. With nothing left to see, they hold where they are.
void explore(World& w, const std::vector<int>& heroes);
/// Heroes go to a camp and fight there until it is cleared; then they hold there.
void assault(World& w, const std::vector<int>& heroes, int camp);
/// The camp (or base) at a point, within a tile and a half of its middle, or -1.
int camp_at(const World& w, Vector2 at);
/// Tiles from a known camp, not cleared, that an explorer keeps away.
constexpr double explore_wide_of = 5;
/// Sets where a party holds; its members keep to it, ringed about it.
void set_party_post(World& w, int party, Vector2 at);
/// The party a hero is in, or none.
const Party* party_of(const World& w, int hero);
/// Where a hero keeps to: its party's post (its place in the ring), else its own.
Vector2 post_of(const World& w, const Hero& h);

} // namespace realm
