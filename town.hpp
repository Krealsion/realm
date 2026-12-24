#pragma once

// The town behind the keep: workers put to tasks bring in gold, timber, ore and experience at
// each day's end; buildings rise over days, hastened by magic stones; the smithy makes items for
// a hero and improves them; the barracks hires more heroes.

#include "content.hpp"
#include "world.hpp"

namespace realm {

/// What a day's end brings: the workers' gathering and training, the buildings' rising, healing.
void day_held(World& w);
/// Moves a worker to (delta 1) or from (delta -1) a task; refused when there is none to move.
bool assign(World& w, int task, int delta);
int idle_workers(const World& w);
/// A worker more, for gold; what it costs now.
int worker_cost(const World& w);
bool hire_worker(World& w);
/// Starts raising a building, for its gold and timber; refused if it stands or is rising.
bool raise(World& w, int kind);
/// Hastens a rising building by a day, for magic stones.
bool hasten(World& w, int kind);
/// Whether a building stands (has risen).
bool stands(const World& w, int kind);
/// Days so far toward a building, or -1 if it is not begun.
double raised(const World& w, int kind);
/// The smithy makes an item for a hero, for gold and ore; it takes the place of what the hero
/// carried in that slot.
bool forge_item(World& w, Hero& h, int item);
/// Puts an item in a hero's hands, in place of what it carried in that slot (a gift: no cost).
void equip(Hero& h, int item);
/// A legendary item found at a place (`legendary_of`) put in the vault, or the next not yet found;
/// none left: nothing. Says what was found; gives the item's index, or -1.
int find_legendary(World& w, std::string_view place);
/// Whether an item is found already: carried or in the vault.
bool found(const World& w, int item);
/// A hero takes an item from the vault, between turns; what it carried in that slot goes in.
bool take_from_vault(World& w, Hero& h, int index);
/// A hero has done a deed (once is enough).
void did(Hero& h, Deed d);
/// Whether a hero may learn a feat now: its deed done, points enough, not learned.
bool may_learn_feat(const Hero& h, int feat);
bool learn_feat(Hero& h, int feat);
/// The index in a hero's items of what it carries in a slot, or -1.
int owned_in(const Hero& h, Slot slot);
/// What improving a hero's item costs next: ore and stones.
std::pair<int, int> improve_cost(const Owned& o);
/// The smithy improves a hero's item one of its three ways.
bool improve(World& w, Hero& h, int owned, int choice);
/// The barracks hires a hero of a class, for gold; what it costs now.
int hero_cost(const World& w);
/// What the keep's next wall costs: gold, stones (each dearer than the last).
std::pair<int, int> walls_cost(const World& w);
/// Raises a wall: the keep's most health, and its health, `wall_health` more.
bool raise_walls(World& w);
/// What the keep's next archer costs: gold, stones (each dearer than the last).
std::pair<int, int> archers_cost(const World& w);
bool add_archer(World& w);
/// What the next watch post costs, in gold (each dearer than the last).
int post_cost(const World& w);
/// A watch post raised where a hero stands: not on a post's ground (`post_apart`), nor by a fallen
/// hero.
bool raise_post(World& w, const Hero& h);
bool hire_hero(World& w, int cls);

} // namespace realm
