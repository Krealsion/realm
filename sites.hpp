#pragma once

// Places on the map to find and step into: caches, wanderers, shrines, quests, dungeons and
// challenge rooms (content's `Site`). A site is found when its ground is first seen, and comes
// alive when a standing hero is at it: what each kind then does is here, a tick at a time, with
// what happened said in the world's log.

#include "world.hpp"

#include <string>

namespace realm {

/// Each tick: sites a hero is at come alive; dungeons and challenges go on; quests end.
void visit_sites(World& w);
/// A site as it stands (none yet: waiting).
SiteState site_state(const World& w, int site);
/// Whether a site has been found: its ground seen.
bool site_found(const World& w, int site);
/// Chooses one of the waiting shrine's two blessings (0 or 1) for the hero that found it.
bool choose_blessing(World& w, int choice);
/// Says what happened, in the realm's log; the last `log_lines` are kept.
void tell(World& w, std::string words);
constexpr int log_lines = 8;
/// A dungeon's rooms, counted.
int room_count(int site, int map);

} // namespace realm
