#pragma once

// The world, as plain kept data: what `step` moves on a tick at a time, and what the
// timeline keeps snapshots of. Nothing here draws, reads input or the clock; chance is drawn from
// the stream the world keeps, so the same world and the same orders always come out the same.

#include <zengine/keep.hpp>
#include <zengine/types.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace realm {

using zen::Vector2;

constexpr double tick_seconds = 1.0 / 30; ///< one step of the world
constexpr double tile = 48;               ///< a tile's side, in the world's units (pixels at zoom 1)

/// An item a hero carries: one of `content`'s, improved so many times, a choice each time.
struct Owned {
  int item = 0;
  std::vector<int> chosen; ///< the improvement chosen at each level past the first
  ZEN_KEEP(item, chosen);
};

/// A building of the town, rising over days.
struct Raising {
  int kind = 0;
  double days_done = 0; ///< days it has risen (stones hasten it)
  ZEN_KEEP(kind, days_done);
};

/// The town behind the keep: its workers and their tasks (not on the map), what they gather, and
/// its buildings.
struct Town {
  int workers = 4;
  std::vector<int> tasks{2, 1, 1, 0}; ///< workers at each of `content`'s tasks
  int timber = 0, ore = 0;
  std::vector<Raising> buildings;
  int walls = 0;   ///< the keep's walls raised, each more health (`wall_health`)
  int archers = 0; ///< archers on the keep, each more damage to foes near it
  ZEN_KEEP(workers, tasks, timber, ore, buildings, walls, archers);
};

/// What a hero does when not in hand: keep to its post, go and see what is not yet seen, or go and
/// clear a camp (then hold there).
enum Stance { hold_stance = 0, explore_stance, assault_stance };

/// A hero: one of the classes in `content`, grown by experience.
struct Hero {
  int id = 0, cls = 0;
  Vector2 at, post;         ///< where it stands, and where it was last sent (it goes there while `going`)
  double facing = 0;        ///< radians: where it looks, and where a swing sweeps
  double health = 1;
  double cooldown = 0;      ///< seconds before its attack comes again
  double skill_wait = 2;    ///< seconds before its skill comes again
  double down_for = 0;      ///< fallen: seconds before it rises at the keep
  int level = 1;
  double exp = 0;
  int points = 0;           ///< skill points not yet spent: one a level
  int stage = -1;           ///< its stage in `content`'s stages; -1: its class's first
  std::vector<std::string> taken; ///< the nodes it has learned, of every stage's tree on its line
  std::vector<Owned> items;       ///< from the smithy, or the vault
  std::vector<int> deeds;         ///< `Deed`s it has done, each once
  std::vector<int> feats;         ///< `feats()` it has learned
  std::vector<std::string> blessings; ///< from shrines: "Name: effects", its own for good
  int stance = hold_stance;
  int target = -1;          ///< the camp it goes to clear, assaulting
  Vector2 goal;             ///< where it goes to see, exploring
  bool has_goal = false;
  bool going = false;       ///< on its way to `post`; once there it stands where it is: no point it goes back to
  std::vector<Vector2> route; ///< where it goes after `post`, in order
  double stamina = -1;        ///< seconds of walking it has left (regained in part each turn); -1: all it holds
  double mana = -1;           ///< for its abilities; -1: all it holds
  std::vector<int> used;      ///< abilities used this turn (those once a turn are not used again in it)
  bool charging = false;      ///< dashing to `charge_to`, striking what it passes
  Vector2 charge_to;
  std::vector<int> charged;   ///< foes struck on this charge, each once
  ZEN_KEEP(id, cls, at, post, facing, health, cooldown, skill_wait, down_for, level, exp, points, stage, taken, items, stance, target,
           goal, has_goal, blessings, going, route, deeds, feats, stamina, mana, used, charging, charge_to, charged);
};

/// A foe: one of the kinds in `content`.
struct Foe {
  int id = 0, kind = 0;
  Vector2 at;
  double health = 1, most = 1;
  int prey = 0;             ///< the hero (by id) it goes for; 0: the keep
  bool hurt = false;        ///< it has been struck (a provoked kind turns on heroes only then)
  int hurt_by = 0;          ///< the hero that struck it last; -1: it fell by its own burst
  double cooldown = 0;      ///< seconds before it strikes again
  bool sieging = false;     ///< at the keep, striking it
  int camp = -1;            ///< the camp it keeps, or -1 for a raider
  int site = -1;            ///< the site (a dungeon's room, a challenge) it keeps, or -1
  int raid = 0;             ///< the raid it marches in, or 0
  double might = 1;         ///< how much harder than its kind it strikes (raids of a strong base, camps come back)
  double poisoned = 0, poison_left = 0; ///< damage a second it takes from poison, and for how long
  double snared = 0;        ///< seconds it cannot move (a trap holds it)
  Vector2 shove;            ///< a push under way (a gust, a charge): units a second, for `shoved` more seconds
  double shoved = 0;
  ZEN_KEEP(id, kind, at, health, most, prey, hurt, hurt_by, cooldown, sieging, camp, site, raid, might, poisoned, poison_left, snared,
           shove, shoved);
};

/// A bolt in flight: it follows its foe (or the hero a foe shot at), and strikes when it reaches it.
struct Bolt {
  Vector2 at;
  int target = 0;           ///< a foe's id, or a hero's when `at_hero`
  bool at_hero = false;
  double damage = 0, speed = 0;
  int from = 0;             ///< the hero that loosed it, for experience
  double poison = 0;        ///< poison it leaves in what it strikes, damage a second
  ZEN_KEEP(at, target, at_hero, damage, speed, from, poison);
};

/// A grenade: thrown in an arc to a point, it lies there until its fuse runs out, and then bursts,
/// whatever it touched on the way.
struct Grenade {
  Vector2 from, to;
  double flown = 0, flight = 0.6; ///< seconds in the air so far, and in all
  double fuse = 1.2;              ///< seconds from the throw to the burst
  double radius = 1.5, damage = 0;
  int from_hero = 0;
  ZEN_KEEP(from, to, flown, flight, fuse, radius, damage, from_hero);
};

/// Twin beams: two arms from a hero, curving away from each other as they reach out, twirling as
/// they grow; what an arm passes over is burned each moment.
struct Twin {
  int owner = 0;
  double angle = 0, spin = 0;     ///< where they point, and how fast they turn (radians a second)
  double curl = 0;                ///< how much an arm bends along its length (radians a tile)
  double reach = 0, grow = 0;     ///< how long the arms are now, and how fast they grow (tiles a second)
  double left = 0, burn = 0;      ///< seconds yet; damage a second along them
  ZEN_KEEP(owner, angle, spin, curl, reach, grow, left, burn);
};

/// A trap laid: it waits until armed, then the first foe to step within it is snared, hurt and
/// poisoned, and the trap is spent.
struct Trap {
  Vector2 at;
  double radius = 0.9, damage = 0, snare = 3, poison = 0;
  double armed_in = 0.5, left = 40; ///< seconds until it is armed, and until it falls apart
  int owner = 0;
  ZEN_KEEP(at, radius, damage, snare, poison, armed_in, left, owner);
};

/// A fireball in flight: thrown from where its hero stood, to land where chance put it near the aim.
struct Fireball {
  Vector2 from, lands;
  int lands_tick = 0;
  double damage = 0, radius = 1.6; ///< radius in tiles
  int by = 0;
  ZEN_KEEP(from, lands, lands_tick, damage, radius, by);
};

/// A foe last seen where it was, when it is out of sight: what the player knows of it.
struct Sighting {
  int foe = 0, kind = 0, raid = 0;
  Vector2 at;
  int turn = 0; ///< the turn it was seen in
  ZEN_KEEP(foe, kind, raid, at, turn);
};

/// What is drawn of an attack that happened at once (a swing, a ray, a blast), for a moment.
struct Mark {
  int kind = 0;                   ///< a `MarkKind`
  Vector2 at, to;
  double angle = 0, arc = 0, reach = 0, left = 0;
  ZEN_KEEP(kind, at, to, angle, arc, reach, left);
};
enum MarkKind { swing_mark = 0, ray_mark, blast_mark, fall_mark, blink_mark, gust_mark };

/// Heroes grouped to hold an area together: their post, and who is in it.
struct Party {
  int id = 0;
  Vector2 post;
  std::vector<int> members; ///< heroes, by id
  ZEN_KEEP(id, post, members);
};

/// A camp of the map, as it stands: cleared (and when), and how often it has come back.
struct CampState {
  int cleared_on = -1; ///< the turn it was cleared in (0: before the first), or -1 while its foes stand
  int times = 0;       ///< how often it has been cleared; it comes back stronger each time
  int strength = 0;    ///< a base's: grows every turn; its raids grow with it
  int next_raid = 0;   ///< a base's: the turn its next raid leaves
  int seen_on = -1;    ///< the turn it was last in a hero's sight, or -1: never
  int seen_strength = 0, seen_next_raid = 0; ///< a base's as it was then
  ZEN_KEEP(cleared_on, times, strength, next_raid, seen_on, seen_strength, seen_next_raid);
};

/// A site of the map, as it stands: waiting to be found and stepped into, under way (a dungeon's
/// rooms, a challenge's clock, a shrine's choice), or done.
enum SiteStage { site_waiting = 0, site_under_way, site_done };
struct SiteState {
  int stage = site_waiting;
  int room = 0;        ///< a dungeon's room under way
  int ends_tick = 0;   ///< a challenge's last tick
  int hero = 0;        ///< who came: a shrine's chooser
  ZEN_KEEP(stage, room, ends_tick, hero);
};

/// A watch post a hero raised: it sees about it, for good, until a foe comes to it and burns it.
struct Post {
  Vector2 at;
  ZEN_KEEP(at);
};

/// A camp to be cleared by a day, asked at a site, for that site's reward.
struct Quest {
  int site = 0, camp = 0;
  int until = 0;       ///< the last turn
  bool done = false;
  ZEN_KEEP(site, camp, until, done);
};

/// A raiding party sent from a base: which, when, how many set out.
struct Raid {
  int id = 0, base = 0;
  int left_on = 0;     ///< the turn it set out
  int count = 0;
  int seen_on = -1;    ///< the turn it was last seen, or -1: not yet spotted
  ZEN_KEEP(id, base, left_on, count, seen_on);
};

/// Everything the realm is: kept between turns, moved on within them.
struct World {
  int map = 0;
  int scale = 0;             ///< `map_scale` its places are at (see `scale_of`: kept from before, it is not here)
  int tick = 0;
  int turn = 0;              ///< turns played; 0 before the first
  double turn_time = 0;      ///< seconds into the turn being played
  bool turn_running = false;
  double keep = 100;         ///< the keep's health (`keep_whole` at most)
  int stones = 0;            ///< magic stones: dropped by foes, the unit of power
  int gold = 0;
  Town town;
  std::vector<Hero> heroes;
  std::vector<Foe> foes;
  std::vector<Bolt> bolts;
  std::vector<Grenade> grenades;
  std::vector<Twin> twins;
  std::vector<Mark> marks;
  std::vector<Party> parties;
  std::vector<CampState> camps; ///< by index in their map's list
  std::vector<Raid> raids;      ///< raids under way
  std::vector<Trap> traps;
  std::vector<Fireball> fireballs;
  std::vector<std::uint8_t> explored; ///< tile by tile (row by row): 1 once seen by a hero or the keep
  std::vector<Sighting> sightings;    ///< foes out of sight, where they were last seen
  std::vector<SiteState> sites;       ///< by index in their map's list
  std::vector<Quest> quests;
  std::vector<std::string> log;       ///< what happened, said: the last few
  int choosing = -1;                  ///< a shrine waiting for its hero's choice, or -1
  std::vector<Post> posts;            ///< watch posts standing
  std::vector<Owned> vault;           ///< items found and not carried (legendaries; what they replaced)
  double keep_cooldown = 0;           ///< seconds until the keep's archers loose again
  int next_id = 1;
  std::uint64_t chance = 0x5eed1234; ///< the stream chance is drawn from
  ZEN_KEEP(map, tick, turn, turn_time, turn_running, keep, stones, gold, town, heroes, foes, bolts, grenades, twins, marks,
           parties, camps, raids, traps, explored, sightings, sites, quests, log, choosing,
           next_id, chance, posts, keep_cooldown, vault, fireballs, scale);
};

/// What the player tells a hero in hand to do this tick; heroes not in hand think for themselves.
struct Order {
  bool given = false;        ///< false: the hero thinks for itself
  Vector2 to;                ///< where it goes
  bool skill = false;        ///< use its skill now, if it can
  int ability = -1;          ///< an ability (into `abilities()`) to use now, at `aim`, given or not
  Vector2 aim;
  ZEN_KEEP(given, to, skill, ability, aim);
};

} // namespace realm
