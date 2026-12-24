#include "content.hpp"

namespace realm {

const std::vector<ClassInfo>& classes() {
  // The first three, each to grow into others by experience.
  static const std::vector<ClassInfo> all{
      ClassInfo{"Vanguard", "holds the line at arm's length: wide swings, a whirlwind", 240, 1.8,
                Strike{.kind = Attack::swing, .damage = 18, .reach = 1.25, .every = 0.8, .arc = 1.9},
                Strike{.kind = Attack::whirl, .damage = 30, .reach = 1.6, .every = 8, .arc = 6.2832}, 0xc0c8d8, 6, 1, 8, 16, 2, 4, 4},
      ClassInfo{"Ranger", "arrows from afar; a grenade with a short fuse", 120, 2.0,
                Strike{.kind = Attack::bolt, .damage = 12, .reach = 4, .every = 0.6},
                Strike{.kind = Attack::grenade, .damage = 60, .reach = 4.5, .every = 7, .radius = 1.6}, 0x8ad070, 6, 1, 9, 18, 2, 4, 2},
      ClassInfo{"Arcanist", "a ray through every foe in its line; twin beams twirling out", 100, 1.7,
                Strike{.kind = Attack::ray, .damage = 16, .reach = 4.5, .every = 1.1},
                Strike{.kind = Attack::twin, .damage = 40, .reach = 3.5, .every = 10, .seconds = 3}, 0xb070ff, 6, 1, 3, 6, 4, 8, 1.5},
      ClassInfo{"Scout", "fast, weak, hard to see, far-sighted: poisoned darts; traps", 80, 2.6,
                Strike{.kind = Attack::bolt, .damage = 6, .reach = 3.5, .every = 0.7, .poison = 4},
                Strike{.kind = Attack::trap, .damage = 30, .reach = 0.5, .every = 6, .radius = 0.9, .seconds = 3, .poison = 6},
                0xd8b060, 9, 0.5, 12, 24, 2, 4, 1.2},
  };
  return all;
}

const std::vector<Ability>& abilities() {
  using enum AbilityKind;
  static const std::vector<Ability> all{
      {"Blink", "to where it is aimed, at once: the Arcanist's way of going", 2, blink, 2, 5, true},
      {"Fireball", "thrown where it is aimed; it lands a moment later, near there, and bursts", 2, fireball, 2, 7, false, 50, 1.6},
      {"Charge", "a dash to where it is aimed, striking and shoving aside what is in the way", 0, charge, 2, 5, false, 25},
      {"Gust", "a wind before it: foes pushed away, the light ones far", 1, gust, 2, 4.5, false, 5, 1.2},
      {"Vault", "a leap to where it is aimed, a snare left where it stood", 3, vault, 1, 4, false, 20, 0.9},
  };
  return all;
}

std::vector<int> abilities_of(int cls) {
  std::vector<int> out;
  for (int a = 0; a < int(abilities().size()); ++a)
    if (abilities()[std::size_t(a)].cls == cls) out.push_back(a);
  return out;
}

const std::vector<Stage>& stages() {
  // Each class, what it grows into at level 5, and what those grow into at level 8. Ids in trees
  // are the stage's own.
  static const std::vector<Stage> all{
      Stage{"vanguard", "Vanguard", "", 0, "", 1, "", -1, -1, R"(
v_might: Might | cost 1 | does damage*1.15 | says Swings hit harder
v_arm: Long arm | cost 1 | does reach+0.25 | says Swings reach farther
v_brawn: Brawn | cost 1 | does health*1.2 | says More health
v_whirl: Whirling | cost 2 | after v_might | does skill_damage*1.4, skill_every*0.85 | says A stronger whirlwind, sooner
v_stride: Stride | cost 1 | does pace+0.3 | says Quicker afoot
)"},
      Stage{"knight", "Knight", "a wall of steel: wide swings, much health", 0, "vanguard", 5, "arc+0.6, health*1.4, damage*1.1", -1, -1, R"(
k_bulwark: Bulwark | cost 1 | does health*1.25 | says Still more health
k_sweep: Sweep | cost 1 | does arc+0.5 | says Swings sweep wider
k_vigil: Vigil | cost 2 | after k_bulwark | does skill_reach+0.6, skill_damage*1.3 | says A whirlwind that reaches farther
k_edge: Keen edge | cost 1 | does damage*1.2 | says Harder swings
)"},
      Stage{"berserker", "Berserker", "fury: quick swings, a great whirlwind", 0, "vanguard", 5, "every*0.7, damage*1.15, skill_every*0.7", -1, -1, R"(
b_frenzy: Frenzy | cost 1 | does every*0.85 | says Quicker swings
b_rend: Rend | cost 1 | does damage*1.25 | says Harder swings
b_storm: Bladestorm | cost 2 | after b_frenzy | does skill_damage*1.6, skill_reach+0.5 | says A great whirlwind
b_rush: Rush | cost 1 | does pace+0.5 | says Much quicker afoot
)"},
      Stage{"ranger", "Ranger", "", 1, "", 1, "", -1, -1, R"(
r_aim: Steady aim | cost 1 | does damage*1.15 | says Harder arrows
r_eye: Keen eye | cost 1 | does reach+0.6 | says Arrows reach farther
r_quick: Quick draw | cost 1 | does every*0.85 | says Arrows more often
r_bomb: Blasting powder | cost 2 | after r_aim | does skill_radius+0.4, skill_damage*1.3 | says A wider, harder grenade
r_feet: Light feet | cost 1 | does pace+0.3 | says Quicker afoot
)"},
      Stage{"marksman", "Marksman", "shots that pierce every foe in their line", 1, "ranger", 5, "damage*1.4, reach+1, every*1.2", 3, -1, R"(
m_pierce: Piercing | cost 1 | does damage*1.2 | says Harder shots
m_far: Far sight | cost 1 | does reach+1 | says Shots reach farther
m_rapid: Rapid fire | cost 2 | after m_pierce | does every*0.75 | says Shots more often
m_cluster: Cluster charge | cost 1 | does skill_radius+0.5 | says A wider grenade
)"},
      Stage{"trapper", "Trapper", "grenades as its attack, with short fuses", 1, "ranger", 5, "damage*1.5, every*2.4, radius+1.1, reach*0.9", 4, -1, R"(
t_fuse: Short fuse | cost 1 | does every*0.8 | says Grenades more often
t_charge: Big charge | cost 1 | does radius+0.4, damage*1.15 | says Wider, harder grenades
t_barrage: Barrage | cost 2 | after t_fuse | does skill_damage*1.5, skill_radius+0.6 | says A greater grenade
t_snare: Snares | cost 1 | does health*1.2 | says More health
)"},
      Stage{"arcanist", "Arcanist", "", 2, "", 1, "", -1, -1, R"(
a_focus: Focus | cost 1 | does damage*1.15 | says Harder rays
a_reach: Reach | cost 1 | does reach+0.6 | says Rays reach farther
a_twin: Twin weave | cost 2 | after a_focus | does skill_damage*1.3, skill_seconds+1 | says Longer, hotter twin beams
a_ward: Ward | cost 1 | does health*1.25 | says More health
)"},
      Stage{"weaver", "Weaver", "twin beams more often, longer and hotter", 2, "arcanist", 5, "skill_every*0.6, skill_seconds+1.5, skill_damage*1.2", -1, -1, R"(
w_loom: Loom | cost 1 | does skill_reach+1 | says Longer arms
w_spin: Spin | cost 1 | does skill_every*0.8 | says Twin beams sooner
w_blaze: Blaze | cost 2 | after w_spin | does skill_damage*1.5 | says Hotter twin beams
w_ray: Bright ray | cost 1 | does damage*1.25 | says Harder rays
)"},
      Stage{"pyromancer", "Pyromancer", "fire bursts about it: a nova as its skill, grenades of flame", 2, "arcanist", 5,
            "damage*1.3, every*1.6, radius+1.2, skill_reach+0.5, skill_damage*1.2", 4, 1, R"(
p_heat: Heat | cost 1 | does damage*1.2 | says Hotter bursts
p_spread: Spread | cost 1 | does radius+0.5 | says Wider bursts
p_nova: Nova | cost 2 | after p_heat | does skill_damage*1.5, skill_reach+0.6 | says A greater nova
p_ash: Ashen skin | cost 1 | does health*1.3 | says More health
)"},
      // ---- the third stages, at level 8 ----
      Stage{"paladin", "Paladin", "mends itself as it fights; a hallowed whirlwind", 0, "knight", 8,
            "regen+4, health*1.15, skill_damage*1.25", -1, -1, R"(
pa_mend: Mending | cost 1 | does regen+3 | says Mends faster
pa_halo: Halo | cost 1 | does skill_reach+0.8 | says A whirlwind that reaches farther
pa_oath: Oath | cost 1 | does health*1.3 | says More health
pa_light: Light | cost 2 | after pa_mend | does regen+4, skill_every*0.8 | says Mends still faster; whirls sooner
)"},
      Stage{"warden", "Warden", "draws foes to it from afar, and stands", 0, "knight", 8, "taunt+3, health*1.5", -1, -1, R"(
wa_call: Call | cost 1 | does taunt+1.5 | says Draws foes from farther
wa_hide: Thick hide | cost 1 | does health*1.3 | says More health
wa_stand: Stand | cost 1 | does damage*1.3 | says Harder swings
wa_wall: Living wall | cost 2 | after wa_call | does health*1.4, arc+0.6 | says Much more health; wider swings
)"},
      Stage{"reaver", "Reaver", "drinks the life of what it strikes", 0, "berserker", 8, "leech+0.2, damage*1.2", -1, -1, R"(
re_thirst: Thirst | cost 1 | does leech+0.1 | says Drinks more of each blow
re_cleave: Cleave | cost 1 | does arc+0.6 | says Wider swings
re_gore: Gore | cost 1 | does damage*1.3 | says Harder swings
re_feast: Feast | cost 2 | after re_thirst | does leech+0.15, skill_damage*1.4 | says Drinks still more; a greater whirlwind
)"},
      Stage{"bladedancer", "Bladedancer", "every strike a whirl, quick and all about it", 0, "berserker", 8,
            "every*0.8, reach+0.2, pace+0.3", 1, -1, R"(
bd_flow: Flow | cost 1 | does every*0.85 | says Quicker whirls
bd_edge: Edges | cost 1 | does damage*1.25 | says Harder whirls
bd_wide: Wide steps | cost 1 | does reach+0.3, pace+0.25 | says Whirls reach farther; quicker afoot
bd_tempest: Tempest | cost 2 | after bd_flow | does skill_damage*1.6, skill_reach+0.8 | says A great whirlwind
)"},
      Stage{"sharpshooter", "Sharpshooter", "one ray from very far, very hard", 1, "marksman", 8, "damage*1.6, reach+1.5, every*1.15", -1, -1, R"(
ss_still: Stillness | cost 1 | does damage*1.25 | says Harder shots
ss_far: Farther | cost 1 | does reach+1 | says Shots reach farther
ss_calm: Calm | cost 1 | does every*0.85 | says Shots more often
ss_mark: Death mark | cost 2 | after ss_still | does damage*1.4, skill_damage*1.3 | says Much harder shots
)"},
      Stage{"stormarcher", "Storm archer", "arrows again, three at a time at three foes", 1, "marksman", 8,
            "count+2, damage*0.7, every*0.85", 2, -1, R"(
sa_more: Fourth arrow | cost 2 | does count+1 | says An arrow more each time
sa_quick: Quick hands | cost 1 | does every*0.85 | says Arrows more often
sa_heads: Broadheads | cost 1 | does damage*1.2 | says Harder arrows
sa_feet: Wind feet | cost 1 | does pace+0.6 | says Much quicker afoot
)"},
      Stage{"bombardier", "Bombardier", "its grenade a barrage: three, scattered about the mark", 1, "trapper", 8,
            "skill_count+2, skill_radius+0.3, skill_every*0.85", -1, -1, R"(
bo_more: Another shell | cost 2 | does skill_count+1 | says A grenade more in the barrage
bo_wide: Scatter | cost 1 | does skill_radius+0.4 | says Wider bursts
bo_load: Heavy load | cost 1 | does skill_damage*1.3 | says Harder bursts
bo_quick: Quick loading | cost 1 | does every*0.85, skill_every*0.85 | says Throws more often
)"},
      Stage{"demolisher", "Demolisher", "great charges, seldom, that break whatever they lie among", 1, "trapper", 8,
            "damage*1.9, radius+0.8, every*1.4", -1, -1, R"(
de_charge: Great charge | cost 1 | does damage*1.3 | says Harder bursts
de_wide: Wide blast | cost 1 | does radius+0.5 | says Wider bursts
de_far: Long throw | cost 1 | does reach+1 | says Throws farther
de_cascade: Cascade | cost 2 | after de_charge | does count+1 | says A second charge each throw
)"},
      Stage{"archweaver", "Archweaver", "two pairs of twin beams at once, four arms twirling", 2, "weaver", 8,
            "skill_count+1, skill_seconds+1", -1, -1, R"(
aw_third: Third pair | cost 2 | does skill_count+1 | says Another pair of arms
aw_long: Long arms | cost 1 | does skill_reach+1 | says Longer arms
aw_hot: White heat | cost 1 | does skill_damage*1.3 | says Hotter beams
aw_rays: Split ray | cost 1 | does count+1, damage*0.85 | says Two rays at once
)"},
      Stage{"prism", "Prism mage", "its ray split in three, fanned", 2, "weaver", 8, "count+2, damage*0.85, reach+0.5", -1, -1, R"(
pr_fan: Fifth ray | cost 2 | does count+2 | says Two rays more
pr_bright: Brightness | cost 1 | does damage*1.25 | says Harder rays
pr_far: Far light | cost 1 | does reach+1 | says Rays reach farther
pr_quick: Flicker | cost 1 | does every*0.85 | says Rays more often
)"},
      Stage{"inferno", "Inferno", "a nova that reaches far, and often", 2, "pyromancer", 8,
            "skill_damage*1.6, skill_reach+1, skill_every*0.7", -1, -1, R"(
in_fuel: Fuel | cost 1 | does skill_damage*1.3 | says A hotter nova
in_wide: Wildfire | cost 1 | does skill_reach+0.8 | says A wider nova
in_quick: Kindling | cost 1 | does skill_every*0.8 | says Novas sooner
in_ember: Embers | cost 2 | after in_fuel | does count+1, damage*0.9 | says Two fire bursts each throw
)"},
      Stage{"phoenix", "Phoenix", "fire that mends it; it drinks of what it burns", 2, "pyromancer", 8,
            "regen+5, leech+0.1, health*1.2", -1, -1, R"(
ph_rise: Rising | cost 1 | does regen+3 | says Mends faster
ph_drink: Drinking flame | cost 1 | does leech+0.1 | says Drinks more of what it burns
ph_wings: Wings | cost 1 | does pace+0.6 | says Much quicker afoot
ph_pyre: Pyre | cost 2 | after ph_rise | does skill_damage*1.5, damage*1.2 | says Hotter bursts and nova
)"},
      // ---- the Scout's line: knowing (the Pathfinder's) or harrying (the Trickster's) ----
      Stage{"scout", "Scout", "", 3, "", 1, "", -1, -1, R"(
s_eye: Far eye | cost 1 | does sight+2 | says Sees farther
s_venom: Venom | cost 1 | does poison+3 | says Stronger poison
s_soft: Soft step | cost 1 | does seen*0.8 | says Harder to see
s_snare: Better snares | cost 2 | after s_venom | does skill_seconds+1.5, skill_damage*1.3 | says Traps hold longer, hurt more
s_legs: Long legs | cost 1 | does pace+0.3 | says Quicker afoot
)"},
      Stage{"pathfinder", "Pathfinder", "sees far, unseen, quicker than anything", 3, "scout", 5, "sight+3, pace+0.4, seen*0.8", -1, -1, R"(
pf_wide: Wide eyes | cost 1 | does sight+2 | says Sees farther still
pf_shadow: Shadow | cost 1 | does seen*0.75 | says Harder to see
pf_dart: Keen darts | cost 1 | does damage*1.3, reach+0.5 | says Harder, longer darts
pf_wind: Windrunner | cost 2 | after pf_shadow | does pace+0.5 | says Much quicker afoot
)"},
      Stage{"trickster", "Trickster", "two traps at once, poisons that bite", 3, "scout", 5, "poison*1.6, skill_count+1, skill_every*0.8", -1, -1, R"(
tr_toxin: Toxin | cost 1 | does poison+3, skill_poison+4 | says Stronger poison
tr_wire: Tripwire | cost 1 | does skill_radius+0.4 | says Wider traps
tr_spikes: Spikes | cost 1 | does skill_damage*1.4 | says Traps hurt more
tr_more: Another trap | cost 2 | after tr_wire | does skill_count+1 | says A trap more each time
)"},
      Stage{"outrider", "Outrider", "strikes on the move, quickest of all", 3, "pathfinder", 8, "pace+0.5, every*0.75, damage*1.25", -1, -1, R"(
or_hooves: Hooves | cost 1 | does pace+0.4 | says Quicker afoot
or_volley: Volley | cost 2 | does count+1 | says A dart more each throw
or_edge: Barbs | cost 1 | does damage*1.25 | says Harder darts
or_hide: Unseen | cost 1 | does seen*0.7 | says Harder to see
)"},
      Stage{"watcher", "Watcher", "sees farthest; one long, hard shot", 3, "pathfinder", 8, "sight+5, damage*2.2, reach+2.5, every*1.4", -1, -1, R"(
wa_hawk: Hawk's eye | cost 1 | does sight+3, reach+1 | says Sees and shoots farther
wa_still: Stillness | cost 1 | does damage*1.3 | says Harder shots
wa_ghost: Ghost | cost 1 | does seen*0.6 | says Hardly seen at all
wa_quick: Quick hands | cost 2 | after wa_still | does every*0.75 | says Shoots more often
)"},
      Stage{"venomancer", "Venomancer", "poison that lasts and burns hard", 3, "trickster", 8, "poison*2, skill_poison*2", -1, -1, R"(
ve_bile: Bile | cost 1 | does poison+5 | says Stronger poison
ve_cloud: Cloud | cost 2 | does count+1 | says A dart more each throw
ve_rot: Rot | cost 1 | does skill_poison+8 | says Traps poison more
ve_skin: Toad skin | cost 1 | does health*1.4 | says More health
)"},
      Stage{"trapmaster", "Trapmaster", "fields of traps, wide and cruel", 3, "trickster", 8, "skill_count+2, skill_radius+0.5, skill_damage*1.5", -1, -1, R"(
tm_field: Minefield | cost 2 | does skill_count+1 | says A trap more each time
tm_jaw: Iron jaws | cost 1 | does skill_seconds+2 | says Traps hold longer
tm_quick: Quick hands | cost 1 | does skill_every*0.75 | says Traps sooner
tm_blast: Blasting traps | cost 1 | does skill_damage*1.5, skill_radius+0.3 | says Traps that burst
)"},
  };
  return all;
}

int stage_named(std::string_view id) {
  for (int s = 0; s < int(stages().size()); ++s)
    if (id == stages()[std::size_t(s)].id) return s;
  return -1;
}

int parent_of(int stage) {
  if (stage < 0 || stage >= int(stages().size()) || !*stages()[std::size_t(stage)].parent) return -1;
  return stage_named(stages()[std::size_t(stage)].parent);
}

const char* slot_name(Slot s) {
  switch (s) {
    case Slot::weapon: return "Weapon";
    case Slot::armor: return "Armor";
    case Slot::charm: return "Charm";
  }
  return "";
}

const std::vector<Task>& tasks() {
  static const std::vector<Task> all{
      Task{"Gold mine", "gold", 8, 0, 0, 0},
      Task{"Woodcutting", "timber, for buildings", 0, 3, 0, 0},
      Task{"Ore pit", "ore, for the smithy", 0, 0, 2, 0},
      Task{"Training yard", "experience to every hero", 0, 0, 0, 6},
      Task{"Masonry", "mends the keep", 0, 0, 0, 0, 4},
  };
  return all;
}

const std::vector<BuildingKind>& building_kinds() {
  static const std::vector<BuildingKind> all{
      BuildingKind{"Smithy", "makes items for a hero, and improves them", 60, 12, 2},
      BuildingKind{"Infirmary", "heroes are healed whole each day (else a third)", 50, 10, 2},
      BuildingKind{"Barracks", "more heroes can be hired", 80, 16, 3},
  };
  return all;
}

const std::vector<ItemKind>& item_kinds() {
  // A hero carries one of each slot; a weapon may change its attack, a charm its skill.
  using enum Slot;
  static const std::vector<ItemKind> all{
      // Weapons.
      ItemKind{"Tempered blade", "harder strikes", weapon, 40, 4, "damage*1.15", -1, -1,
               {"Edge: damage*1.12", "Balance: every*0.92", "Length: reach+0.2"}},
      ItemKind{"Great maul", "a slow, heavy swing as its attack", weapon, 60, 6, "damage*1.7, every*1.35, arc+0.4, reach+0.1", 0, -1,
               {"Weight: damage*1.15", "Grip: every*0.9", "Sweep: arc+0.4"}},
      ItemKind{"Twinned bow", "two arrows at a time as its attack", weapon, 60, 5, "count+1, damage*0.85, reach+0.5", 2, -1,
               {"Third string: count+1, damage*0.9", "Long limbs: reach+0.6", "Fletching: damage*1.12"}},
      ItemKind{"Satchel", "grenades as its attack", weapon, 70, 6, "damage*1.4, every*2.2, radius+1, reach*0.9", 4, -1,
               {"Bigger charges: radius+0.3", "Shorter fuses: every*0.9", "Heavier: damage*1.15"}},
      ItemKind{"Lens of rays", "a ray through every foe in its line, as its attack", weapon, 70, 6, "damage*1.2, reach+0.5", 3, -1,
               {"Brighter: damage*1.12", "Farther: reach+0.5", "Quicker: every*0.9"}},
      // Armor.
      ItemKind{"Mail", "more health", armor, 40, 5, "health*1.2", -1, -1,
               {"Plates: health*1.15", "Padding: pace+0.15", "Links: health*1.08, pace+0.08"}},
      ItemKind{"Striding boots", "much quicker afoot", armor, 45, 3, "pace+0.5", -1, -1,
               {"Swift: pace+0.2", "Far: pace+0.15, reach+0.1", "Sure: health*1.1"}},
      ItemKind{"Ash robe", "mends itself as it fights", armor, 50, 4, "regen+2, health*1.05", -1, -1,
               {"Warmth: regen+1.5", "Hardiness: health*1.12", "Calm: skill_every*0.92"}},
      // Charms.
      ItemKind{"Focus stone", "a stronger skill", charm, 50, 4, "skill_damage*1.2", -1, -1,
               {"Sharpen: skill_damage*1.12", "Quicken: skill_every*0.9", "Widen: skill_reach+0.3, skill_radius+0.3"}},
      ItemKind{"Fang charm", "drinks of what it strikes", charm, 55, 4, "leech+0.08", -1, -1,
               {"Deeper: leech+0.05", "Bloodied: damage*1.1", "Hunger: leech+0.03, pace+0.1"}},
      ItemKind{"War banner", "draws foes to it, away from the others", charm, 50, 3, "taunt+2.5, health*1.1", -1, -1,
               {"Louder: taunt+1", "Stout: health*1.12", "Rally: damage*1.08"}},
      ItemKind{"Spiral rod", "twin beams as its skill", charm, 80, 6, "skill_seconds+2.5, skill_reach+0.5", -1, 5,
               {"Wider spiral: skill_reach+0.6", "Hotter: skill_damage*1.15", "Second pair: skill_count+1, skill_damage*0.85"}},
      // Legendary: found, never made (a base broken, a great camp cleared, a dungeon's last room, a
      // challenge won); the smithy improves them as any other.
      ItemKind{"Warlord's cleaver", "the Horde's warlord's own: far harder, quicker strikes", weapon, 0, 0, "damage*1.45, every*0.85", -1, -1,
               {"Hewing: damage*1.15", "Bloodied: leech+0.08", "Dread: taunt+1.5"}, true},
      ItemKind{"Heartwood bow", "grown, not made: two more arrows, and far", weapon, 0, 0, "count+2, reach+1, damage*1.1", -1, -1,
               {"Living string: every*0.9", "Rootdeep: health*1.15", "Greenwood: regen+2"}, true},
      ItemKind{"Duelist's edge", "the circle's prize: strikes in a blur", weapon, 0, 0, "every*0.7, damage*1.15", -1, -1,
               {"Riposte: health*1.12", "Feint: seen*0.85", "Flourish: damage*1.12"}, true},
      ItemKind{"Ogre-hide", "an ogre's hide, cured: much more health, and it mends", armor, 0, 0, "health*1.6, regen+2", -1, -1,
               {"Thick: health*1.12", "Scarred: regen+2", "Light: pace+0.25"}, true},
      ItemKind{"Giant's girdle", "a giant's strength: health, pace and blows", armor, 0, 0, "health*1.3, pace+0.4, damage*1.15", -1, -1,
               {"Girded: health*1.1", "Long stride: pace+0.2", "Heavy hand: damage*1.1"}, true},
      ItemKind{"Pit-king's eye", "the Cult's master's: sees far, strikes hard, mends", charm, 0, 0, "damage*1.2, regen+3, sight+2", -1, -1,
               {"Unblinking: sight+1.5", "Cruel: damage*1.12", "Hungry: leech+0.1"}, true},
      ItemKind{"Troll's heart", "still beating: mends quickly, never tires", charm, 0, 0, "regen+5, health*1.2", -1, -1,
               {"Stubborn: regen+2", "Thick blood: health*1.12", "Wild: damage*1.1"}, true},
      ItemKind{"Delver's lamp", "it lights more than the dark: reach, pace and blows", charm, 0, 0, "reach+0.8, pace+0.3, damage*1.15", -1, -1,
               {"Brighter: reach+0.4", "Steady: every*0.92", "Warm: regen+1.5"}, true},
      ItemKind{"Crown of the circle", "worn by who won the ring: all quicker", charm, 0, 0, "every*0.8, skill_every*0.8, health*1.15", -1, -1,
               {"Champion: damage*1.1", "Crowd's roar: taunt+1", "Laurel: health*1.1"}, true},
  };
  return all;
}

const char* legendary_of(std::string_view place) {
  static const std::pair<std::string_view, const char*> of[]{
      {"The Horde's warcamp", "Warlord's cleaver"}, {"The Wilds' heart", "Heartwood bow"}, {"The Cult's pit", "Pit-king's eye"},
      {"Ogre's lair", "Ogre-hide"},                 {"Troll's barrow", "Troll's heart"},   {"The sunken crypt", "Delver's lamp"},
      {"The deep mine", "Giant's girdle"},          {"The ring of trials", "Crown of the circle"},
      {"The duelists' circle", "Duelist's edge"}};
  for (const auto& [name, item] : of)
    if (name == place) return item;
  return "";
}

const std::vector<Feat>& feats() {
  using enum Deed;
  static const std::vector<Feat> all{
      {"Giantsbane", "harder blows, learned felling a giant", giant, 2, "damage*1.25"},
      {"Lairbreaker", "more health, mending, learned in a great camp", lair, 2, "health*1.2, regen+1.5"},
      {"Warlord's due", "all of it: blows, quickness, health, learned breaking a base", base, 3, "damage*1.15, every*0.9, health*1.15"},
      {"Delver", "quicker afoot, reaching farther, learned in the deep", delve, 2, "pace+0.3, reach+0.3, sight+1"},
  };
  return all;
}

const char* deed_name(Deed d) {
  switch (d) {
    case Deed::giant: return "felled a giant (an ogre or a troll)";
    case Deed::lair: return "cleared a great camp";
    case Deed::base: return "broken a base";
    case Deed::delve: return "won a dungeon or a challenge";
    case Deed::count: break;
  }
  return "";
}

const std::vector<FoeKind>& foe_kinds() {
  static const std::vector<FoeKind> all{
      FoeKind{"grunt", "goes for the first hero it sees", 60, 1.1, 0.22, 8, Aggro::sees, 2.5, 1, 1},
      FoeKind{"runner", "fast; goes for the keep, whatever is near", 30, 2.0, 0.17, 5, Aggro::never, 0, 1, 1,
              0, 0, 0xe8c840},
      FoeKind{"brute", "slow and strong; fights only once struck", 240, 0.7, 0.32, 22, Aggro::provoked, 0, 4, 2,
              0, 0, 0x8a4a9a},
      FoeKind{"lurker", "fights only what comes to arm's length", 130, 0.8, 0.27, 18, Aggro::close, 1.2, 3, 1,
              0, 0, 0x4a6a4a},
      FoeKind{"stalker", "hunts the weakest hero anywhere", 70, 1.7, 0.2, 26, Aggro::hunts, 0, 3, 1,
              0, 0, 0x3a3a44},
      FoeKind{"slinger", "shoots the heroes it sees, from afar", 50, 0.9, 0.2, 5, Aggro::sees, 3.5, 2, 1,
              7, 3.0, 0xa09080},
      FoeKind{"ogre", "a great brute: fights only once struck, and hard", 1500, 0.5, 0.6, 45, Aggro::provoked, 0, 30,
              8, 0, 0, 0x9a2a2a},
      FoeKind{"shaman", "mends the foes about it; fights only once struck", 80, 0.8, 0.22, 6, Aggro::provoked, 0, 4, 1,
              6, 3.0, 0x40b0a0, 9},
      FoeKind{"troll", "mends itself quickly; fights what comes close", 420, 0.75, 0.45, 26, Aggro::close, 1.6, 8, 3,
              0, 0, 0x5a8a3a, 0, 14},
      FoeKind{"bomber", "runs at the first hero it sees and bursts", 40, 1.6, 0.2, 0, Aggro::sees, 3.0, 1, 4,
              0, 0, 0xff8030, 0, 0, 55},
      FoeKind{"wolf", "quick; hunts in packs what it sees", 55, 2.2, 0.2, 10, Aggro::sees, 4.0, 1, 1,
              0, 0, 0x9a9aa0},
      FoeKind{"rat", "tiny; a swarm of them goes for what it sees", 14, 1.9, 0.09, 3, Aggro::sees, 3.0, 0, 1,
              0, 0, 0x7a6a5a},
  };
  return all;
}

const std::vector<GrownKind>& grown_kinds() {
  static const std::vector<GrownKind> all{
      {"grunt", 1, 1, 0},   {"runner", 0.6, 1, 0},  {"brute", 4, 3, 0},   {"slinger", 1.5, 4, 0},
      {"lurker", 2.5, 5, 0}, {"stalker", 3, 5, 0},  {"wolf", 1.2, 5, 0},  {"bomber", 2, 7, 6},
      {"shaman", 3, 8, 3},  {"troll", 6, 9, 3},     {"ogre", 25, 10, 1},
  };
  return all;
}

int item_named(std::string_view name) {
  for (int k = 0; k < int(item_kinds().size()); ++k)
    if (name == item_kinds()[std::size_t(k)].name) return k;
  return -1;
}

int foe_kind_named(std::string_view name) {
  const auto& all = foe_kinds();
  for (int k = 0; k < int(all.size()); ++k)
    if (name == all[std::size_t(k)].name) return k;
  return -1;
}

namespace {

/// The maps as they are written, a character a tile, before `map_scale`.
const std::vector<MapInfo>& written_maps() {
  static const std::vector<MapInfo> all{
      MapInfo{"The Realm", R"(
.............ww.....A.......................A....ww.............
...x..x......ww..................................ww.............
..xx..x......ww..................................ww.............
...x.........ww.........................xx.x.....ww.............
..x.x........ww...............xx.................ww.............
.............ww............x......................ww............
..............ww...........x.xx...................ww............
.............................x....................ww............
...........................xx.....................ww............
..............wwx....xx..x.xx.x...................ww............
A.............ww.........x...x...................ww............A
..............ww.........x.xxx...................ww.....x.......
.............ww......x...x..x.xx.................ww.....x.......
.............ww.x....x.x..................................x.....
.............ww..............x.x.......................x........
.............ww.......................x..x........ww......x.....
.......x.....ww......................x..........x.ww............
.......x.....ww...............................xxx.wwx...........
..............ww.................................xwwx...........
......x.......ww...............KK.................ww............
....x.x.......ww...............KK.............x.xwwx..x.........
.......x......ww.................................wwx.....x...x..
....x.x.x.....ww.................................wwxx.x....xx...
.....x........ww.................................ww...x.....x...
.............ww..................................ww..xx.....x...
.....x.......ww...................................ww.....x...x..
........x....ww................................x................
.............ww................................x.x..............
......x......ww...................................ww............
A............ww...............................x...ww...........A
.................................................ww.............
.................................................ww.............
..............ww................................xww.............
..............ww.............................x...ww.............
..........x...ww.................................ww.............
.........x...xwwx............................x..xxww............
.............wwx..................................ww............
.........x...ww...................................ww............
..........xxxww...................................ww............
.............ww....A........................A.....ww............
)",
              {Camp{"Grunt camp", 24, 14, "3 grunt", 30, 4}, Camp{"Grunt camp", 40, 26, "3 grunt, 1 slinger", 35, 5},
               Camp{"Lurkers' hollow", 20, 30, "3 lurker", 50, 8}, Camp{"Slingers' rise", 44, 8, "3 slinger, 2 grunt", 50, 8},
               Camp{"Brutes' den", 8, 18, "2 brute, 3 grunt", 80, 12}, Camp{"Stalkers' wood", 56, 20, "3 stalker", 80, 12},
               Camp{"Ogre's lair", 58, 36, "1 ogre, 2 brute", 200, 40}, Camp{"Ogre's lair", 5, 4, "1 ogre, 3 lurker", 200, 40},
               Camp{"Wolf den", 34, 12, "4 wolf", 45, 6}, Camp{"Shamans' circle", 30, 30, "2 shaman, 3 grunt", 70, 10},
               Camp{"Bombers' pit", 36, 34, "5 bomber", 60, 8}, Camp{"Troll's barrow", 10, 10, "1 troll, 2 lurker", 120, 18}, Camp{"Rat warren", 16, 24, "30 rat", 50, 6},
               // The bases: the horde to the north, the wilds to the east, the cult to the south-west.
               Camp{"The Horde's warcamp", 36, 2, "5 grunt, 3 brute, 2 slinger, 1 ogre", 400, 80, 6, 3, "grunt, runner, brute, slinger, ogre"},
               Camp{"The Wilds' heart", 60, 30, "5 wolf, 2 troll, 3 stalker", 400, 80, 7, 6, "wolf, stalker, lurker, troll"},
               Camp{"The Cult's pit", 4, 36, "3 shaman, 4 bomber, 3 slinger, 1 ogre", 400, 80, 8, 9, "shaman, bomber, slinger, runner, grunt"}},
              {Site{"An overturned cart", SiteKind::cache, 38, 18, "a cart on its side, its load still in it", 30, 4},
               Site{"A fallen scout's pack", SiteKind::cache, 28, 22, "stones in a pack, its owner long gone", 20, 0, 15},
               Site{"A wanderer's fire", SiteKind::wanderer, 20, 6, "a sellsword by a fire, looking for work", 0, 0, 0, 0, "", 0},
               Site{"Shrine of the Oak", SiteKind::shrine, 22, 20, "an oak older than the keep", 0, 0, 0, 0, "", -1,
                    {"Oak's patience: health*1.2, regen+1", "Oak's anger: damage*1.15, skill_damage*1.1"}},
               Site{"Storm altar", SiteKind::shrine, 54, 4, "a stone the lightning keeps finding", 0, 0, 0, 0, "", -1,
                    {"Storm's speed: pace+0.4, every*0.9", "Storm's eye: sight+3, reach+0.5"}},
               Site{"The hermit's hut", SiteKind::quest, 34, 26, "a hermit who would have a camp cleared", 60, 0, 20, 60},
               Site{"A woodsman's lodge", SiteKind::quest, 8, 30, "a woodsman troubled by his neighbours", 40, 10, 10, 60},
               Site{"The sunken crypt", SiteKind::dungeon, 52, 12, "steps down into the dark: three rooms", 0, 0, 30, 150, "Fang charm", -1, {},
                    "4 grunt; 3 lurker, 2 slinger; 1 brute, 2 shaman, 2 lurker"},
               Site{"The deep mine", SiteKind::dungeon, 42, 38, "a mine dug too deep: three rooms", 0, 20, 60, 300, "Great maul", -1, {},
                    "5 runner, 2 grunt; 2 troll; 1 ogre, 3 bomber"},
               Site{"The ring of trials", SiteKind::challenge, 26, 36, "a ring of stones: fell the pack within twenty seconds", 0, 0, 25, 120, "",
                    -1, {}, "6 wolf", 20},
               Site{"The duelists' circle", SiteKind::challenge, 44, 22, "a circle of sand: fell them within sixteen seconds", 0, 0, 20, 100, "",
                    -1, {}, "1 brute, 2 grunt", 16}}},
  };
  return all;
}

/// A map made `map_scale` times larger: each tile a block of tiles, camps and sites at their
/// block's middle. The keep stays its own size (two tiles by two) at its middle, and a gate is one
/// tile at its block's middle, so only the land grows: the realm is wider, not its buildings.
MapInfo scaled(const MapInfo& m, std::vector<std::string>& kept_rows) {
  std::vector<std::string> in;
  std::string_view text = m.rows;
  while (!text.empty()) {
    const auto end = text.find('\n');
    if (const std::string_view line = text.substr(0, end); !line.empty()) in.emplace_back(line);
    if (end == std::string_view::npos) break;
    text.remove_prefix(end + 1);
  }
  const int k = map_scale, mid = map_scale / 2;
  double kc = 0, kr = 0;
  int keeps = 0;
  std::vector<std::string> out;
  for (int r = 0; r < int(in.size()); ++r)
    for (int dr = 0; dr < k; ++dr) {
      std::string line;
      for (int c = 0; c < int(in[std::size_t(r)].size()); ++c)
        for (int dc = 0; dc < k; ++dc) {
          const char t = in[std::size_t(r)][std::size_t(c)];
          if (t == 'K') {
            if (dr == 0 && dc == 0) kc += c + 0.5, kr += r + 0.5, ++keeps;
            line += '.';
          } else if (t == 'A') {
            line += dr == mid && dc == mid ? 'A' : '.';
          } else {
            line += t;
          }
        }
      out.push_back(std::move(line));
    }
  if (keeps) { // the keep: two by two about where its middle was
    const int c0 = int(std::lround(kc / keeps * k)) - 1, r0 = int(std::lround(kr / keeps * k)) - 1;
    for (int r = r0; r < r0 + 2; ++r)
      for (int c = c0; c < c0 + 2; ++c) out[std::size_t(r)][std::size_t(c)] = 'K';
  }
  std::string joined;
  for (const std::string& line : out) joined += line + '\n';
  kept_rows.push_back(std::move(joined));
  MapInfo s = m;
  s.rows = nullptr; // set by the caller, once its rows stand still
  for (Camp& c : s.camps) c.col = c.col * k + mid, c.row = c.row * k + mid;
  for (Site& st : s.sites) st.col = st.col * k + mid, st.row = st.row * k + mid;
  return s;
}

} // namespace

const std::vector<MapInfo>& maps() {
  static std::vector<std::string> rows;
  static const std::vector<MapInfo> all = [] {
    std::vector<MapInfo> out;
    for (const MapInfo& m : written_maps()) out.push_back(scaled(m, rows));
    rows.shrink_to_fit();
    for (std::size_t i = 0; i < out.size(); ++i) out[i].rows = rows[i].c_str();
    return out;
  }();
  return all;
}

} // namespace realm
