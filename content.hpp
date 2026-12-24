#pragma once

// What there is: classes and their attacks, kinds of foe and how they come to fight, maps, waves.
// Data only; `sim` makes it act.

#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace realm {

/// The kinds of attack. Each is done by `sim`'s `attack`, from the numbers given with it.
enum class Attack {
  swing,   ///< an arc before the hero, struck at once
  whirl,   ///< a swing all the way round
  bolt,    ///< a missile that follows its foe
  ray,     ///< a line struck at once, through every foe on it
  grenade, ///< thrown to a point, bursting when its fuse runs out
  twin,    ///< two beams curving away from each other, twirling as they grow
  trap,    ///< laid where the hero stands: it waits, then snares, hurts and poisons what steps on it
};

/// One way a hero strikes: its kind and its numbers.
struct Strike {
  Attack kind = Attack::swing;
  double damage = 10;
  double reach = 1.2;   ///< tiles
  double every = 1;     ///< seconds
  double arc = 1.9;     ///< a swing's, in radians
  double radius = 0;    ///< a grenade's burst, in tiles
  double seconds = 0;   ///< a twin's
  double count = 1;     ///< bolts or rays fanned at once, grenades scattered, twin pairs turned apart, traps laid
  double poison = 0;    ///< damage a second, for `poison_seconds`, to what it strikes
};
constexpr double poison_seconds = 4;

/// A class: what a hero of it is, and its attack and skill.
struct ClassInfo {
  const char* name;
  const char* says;
  double health, pace; ///< tiles a second
  Strike attack, skill;
  std::uint32_t color;
  double sight = 6;  ///< tiles it sees
  double seen = 1;   ///< how openly it moves: foes see it at their sight times this
  double stamina_regen = 8, stamina = 16; ///< seconds of walking regained each turn, and the most it holds
  double mana_regen = 2, mana = 4;        ///< mana regained each turn for its abilities, and the most
  double mass = 2;   ///< how hard it is to push about (a grunt is 1)
};

/// What a hero's ability does: each is aimed at a place, and its place is what it is for.
enum class AbilityKind { blink, fireball, charge, gust, vault };
/// An ability of a class, used where the player aims it, for mana.
struct Ability {
  const char* name;
  const char* says;
  int cls;              ///< the class it belongs to (its evolutions keep it)
  AbilityKind kind;
  double mana;
  double range;         ///< tiles to where it is aimed, at most
  bool once_a_turn = false;
  double damage = 0;    ///< as its hero grows
  double radius = 0;    ///< tiles: a fireball's burst, a gust's width
};
const std::vector<Ability>& abilities();
/// The abilities a class has, by index into `abilities()`, in order (Q, W).
std::vector<int> abilities_of(int cls);
constexpr double fireball_flight = 1.2;  ///< seconds a fireball flies before it lands
constexpr double fireball_scatter = 1.5; ///< tiles it may land from where it was aimed
constexpr double charge_pace = 7;        ///< tiles a second, charging
constexpr double gust_push = 3;          ///< tiles a gust pushes a foe of mass 1 (less, the heavier)
constexpr double shove_seconds = 0.35;   ///< how long a push takes

/// How a foe comes to fight a hero, rather than go on to the keep.
enum class Aggro {
  never,    ///< it goes for the keep, whatever is near
  sees,     ///< it goes for the first hero within its sight
  provoked, ///< only once struck, and then for the hero that struck it
  close,    ///< only for a hero at arm's length
  hunts,    ///< for the weakest hero anywhere
};

struct FoeKind {
  const char* name;
  const char* says;
  double health, pace, radius; ///< tiles a second; tiles
  double bite;                 ///< damage a strike, every second, to a hero at its reach
  Aggro aggro;
  double sight;                ///< tiles, for `sees`
  int stones;                  ///< magic stones it drops
  int siege;                   ///< what it costs the keep a blow
  double shoot = 0, shoot_reach = 0; ///< a ranged foe's bolt at a hero, and its reach (tiles)
  std::uint32_t color = 0xc8644a;
  double mends = 0;      ///< health a second it gives every foe within `mend_reach` (itself too)
  double regen = 0;      ///< health a second it gives itself
  double bursts = 0;     ///< damage it bursts for, about it, when it reaches its prey; it falls doing so
  /// How hard it is to push about, from its size: a grunt is 1, an ogre a score, a rat nothing.
  double mass() const { return std::pow(radius / 0.22, 3); }
};
constexpr double mend_reach = 2.5;  ///< tiles
constexpr double burst_radius = 1.3; ///< tiles

const std::vector<ClassInfo>& classes();

/// Seconds of the world in a turn: everyone, hero and foe, moves only within turns. Three times
/// what it was when the realm was a third the size, so a turn crosses as much of it.
constexpr double turn_seconds = 24;
/// Turns in a day: the town pays, buildings rise and heroes mend at a day's end. The last
/// `night_turns` of them are night.
constexpr int turns_a_day = 9;
constexpr int night_turns = 3;
/// A day's yield of the town, of what a day of three turns gave: so it pays as much a turn.
constexpr int day_yield = turns_a_day / 3;
/// How far everyone sees at night, of what they see by day.
constexpr double night_sight = 0.6;

/// A stage of a class's growth: the class itself (no parent), or what it evolves into at a level.
/// Each stage has a skill tree of its own (`core/tree` text, its numbers named as in `growth`);
/// what a hero learned at earlier stages stays with it.
struct Stage {
  const char* id;
  const char* name;
  const char* says;
  int cls;
  const char* parent; ///< the id of the stage it grows from; "" for a class's first
  int level;         ///< the level it can be taken at
  const char* does;  ///< what taking it changes (`core/tree` effects), on top of the stage before
  int attack = -1, skill = -1; ///< an `Attack` it changes to, or -1 to keep the one before
  const char* tree = "";
};
const std::vector<Stage>& stages();
/// A stage's index by its id, or -1.
int stage_named(std::string_view id);
/// The index of the stage a stage grows from, or -1.
int parent_of(int stage);
const std::vector<FoeKind>& foe_kinds();

/// What a worker can be put to, off the map: so much a worker for each wave held.
struct Task {
  const char* name;
  const char* says;
  int gold, timber, ore;
  double exp;      ///< to each hero
  double mend = 0; ///< the keep's health mended
};
/// The keep's health whole as it begins (walls raise it: `keep_most`).
constexpr double keep_whole = 100;
// ---- what gold and stones buy late: walls, archers, watch posts ----
constexpr double wall_health = 30;    ///< the keep's health each wall raised gives
constexpr double archer_damage = 12;  ///< damage each archer on the keep gives a volley
constexpr double archer_every = 3.0;  ///< seconds between the keep's volleys (as many a turn as when turns were 8 s)
constexpr double archer_reach = 5;    ///< tiles from the keep its archers reach
constexpr double post_sight = 7;      ///< tiles a watch post sees about it
constexpr double post_apart = 4;      ///< tiles at least between two watch posts
constexpr double post_burns = 0.9;    ///< tiles within which a foe burns a watch post
const std::vector<Task>& tasks();

/// A building of the town: what it costs, how many waves it takes to rise, what it gives.
struct BuildingKind {
  const char* name;
  const char* says;
  int gold, timber;
  int days; ///< days it takes to rise
};
enum BuildingId { smithy_building = 0, infirmary_building, barracks_building };
const std::vector<BuildingKind>& building_kinds();
constexpr int stones_a_day = 10; ///< magic stones that hasten a rising building by a day

/// Where a hero carries an item: one of each.
enum class Slot { weapon, armor, charm };
constexpr int slot_count = 3;
const char* slot_name(Slot s);

/// An item the smithy makes: what it costs and does, and the three ways each improvement can go.
struct ItemKind {
  const char* name;
  const char* says;
  Slot slot;
  int gold, ore;
  const char* does;        ///< `core/tree` effects, as a stage's
  int attack = -1;         ///< an `Attack` it changes a hero's attack to, or -1
  int skill = -1;          ///< an `Attack` it changes a hero's skill to, or -1
  std::array<const char*, 3> improvements{}; ///< "Name: effects", one chosen at each improvement
  bool legendary = false;  ///< found, never made: a base broken, a great camp, a dungeon's depth
};
const std::vector<ItemKind>& item_kinds();
/// The legendary item a camp or a site gives the first time, by its name ("" for none). One found
/// already: the next legendary not yet found is given instead.
const char* legendary_of(std::string_view place);

/// What a hero did that was bold: each opens a feat it may learn.
enum class Deed { giant, lair, base, delve, count };
/// A skill no tree has: earned by a deed, learned with points, by any class.
struct Feat {
  const char* name;
  const char* says;
  Deed deed;
  int cost;
  const char* does; ///< `core/tree` effects
};
const std::vector<Feat>& feats();
const char* deed_name(Deed d);
/// A camp hard enough that clearing it is a deed, and gives a legendary item.
inline bool great_camp(int exp, bool base) { return base || exp >= 120; }
/// An item kind's index by its name, or -1.
int item_named(std::string_view name);
constexpr int most_improvements = 4;
int foe_kind_named(std::string_view name);

/// A camp of foes on a map, to clear between raids: where, who, and what clearing it brings. A
/// base is a camp that raids: very dangerous, growing stronger every turn, sending raiding
/// parties at the keep every so many turns; cleared, it is broken for good.
struct Camp {
  const char* name;
  int col, row;
  const char* foes;  ///< "3 grunt, 1 brute"
  int exp, stones;   ///< to every hero near it when it is cleared; stones to the keep
  int raid_every = 0;       ///< turns between its raids; 0: not a base
  int first_raid = 0;       ///< the turn its first raid leaves
  const char* raiders = ""; ///< the kinds its raids are grown from: "grunt, brute, ogre"
  bool base() const { return raid_every > 0; }
};
/// The gold a camp pays the town when it is cleared (more each time it has come back): a bounty, so
/// that going out pays for the town as well as the heroes.
inline int camp_gold(const Camp& c) { return c.exp / 2; }
constexpr int camp_return_turns = turns_a_day; ///< turns after its clearing that a camp comes back, stronger

/// A kind a raid may bring (grown by `core/waves`' `grown`): what one costs of a raid's budget, the
/// first raid number it may come in, the most one group may have (0: none).
struct GrownKind {
  const char* kind;
  double cost;
  int from, most;
};
const std::vector<GrownKind>& grown_kinds();
inline constexpr double raid_growth_health = 1.03, raid_growth_might = 1.02; ///< (realm-balance: a keep only held falls about turn 90)
/// A raid's budget of threat and its number (which kinds it may bring), from its base's strength.
inline double raid_budget(int strength) { return 8 + 1.2 * strength; }
inline int raid_number(int strength) { return 1 + strength / 3; }
/// How much more health, and how much harder a blow, a raider has than its kind, by its base's
/// strength: compounding, as heroes' growth does, so a base left alone outgrows any defense.
inline double raid_toughness(int strength) { return std::pow(raid_growth_health, strength); }
/// How much a base's garrison grows each turn it stands, in health (its blows grow as its raiders'
/// do): slower than its raids, so breaking a base later is harder but never out of reach.
inline constexpr double garrison_growth = 1.004;
inline double garrison_toughness(int strength) { return std::pow(garrison_growth, strength); }
inline double raid_might(int strength) { return std::pow(raid_growth_might, strength); }

/// A place on a map to find and step into. What happens there is said by its kind.
enum class SiteKind {
  cache,     ///< found goods: gold, ore, stones
  wanderer,  ///< one who joins as a hero
  shrine,    ///< the hero who finds it chooses one of two blessings, its own for good
  quest,     ///< one who asks a camp cleared within days, for a reward
  dungeon,   ///< rooms of foes, one after another; a chest at the end
  challenge, ///< foes to fell before the time runs out; failed, it is gone
};
struct Site {
  const char* name;
  SiteKind kind;
  int col, row;
  const char* says;
  int gold = 0, ore = 0, stones = 0, exp = 0; ///< what it gives (exp: to every hero near)
  const char* item = "";                    ///< an item it gives (a dungeon's chest), by name
  int cls = -1;                             ///< a wanderer's class
  std::array<const char*, 2> blessings{};   ///< a shrine's: "Name: effects"
  const char* rooms = "";                   ///< a dungeon's rooms ("4 grunt; 2 brute"), a challenge's foes
  double seconds = 0;                       ///< a challenge's time
};
constexpr double site_reach = 1.2;          ///< tiles from a site within which a hero is at it
constexpr int quest_days = 3;               ///< days a quest gives to clear its camp

/// A map: its rows, one a line: '.' ground, 'x' forest, 'w' water, 'A' a gate, 'K' the keep.
struct MapInfo {
  const char* name;
  const char* rows;
  std::vector<Camp> camps; ///< bases among them
  std::vector<Site> sites;
};
/// The maps as played: written a character a tile, each made `map_scale` times larger, so the
/// realm is wide and its creatures small in it.
const std::vector<MapInfo>& maps();
constexpr int map_scale = 3;

} // namespace realm
