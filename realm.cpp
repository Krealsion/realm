// realm: the piece. It keeps the world, moves it on in fixed ticks, takes the player's hand and
// draws. What the world is and does is in sim; this file only shows it and passes on orders.
#include <zengine.hpp>

#include "camera.hpp"
#include "draw.hpp"
#include "growth.hpp"
#include "menus.hpp"
#include "plan.hpp"
#include "sites.hpp"
#include "sim.hpp"

#include "town.hpp"

#include <algorithm>
#include <cmath>
#include <format>

using namespace zen;

namespace realm {

/// How to play: the page the bar's "How to" opens (F1), in two columns.
constexpr const char* how_to_left =
    "HOW TO PLAY\n"
    "The realm: a keep in the middle, three enemy bases that grow\n"
    "every turn and send raids at it, and camps and places to find\n"
    "between. Break every base to free the realm; lose the keep and\n"
    "it is over.\n"
    "\nA TURN\n"
    "Each turn is 24 seconds of the world; a day is nine, the last three\n"
    "night (everyone sees less). A hero walks only on stamina (the yellow\n"
    "bar under it); then it holds its ground, striking what is in reach.\n"
    "Mana (the blue bar) is for its abilities. Each turn gives some back.\n"
    "Q, W: aim the chosen hero's abilities, a click places it: the\n"
    "Arcanist blinks (its way of going) and throws fireballs that land\n"
    "near the aim; the Vanguard charges; the Ranger's gust pushes foes,\n"
    "light ones far; the Scout vaults, leaving a snare.\n\n"
    "1. Choose heroes: a click, a box, or a group's number.\n"
    "2. Right-click where they go. Shift + right-click: then there.\n"
    "   The dots on a route are its seconds of stamina; past the cross,\n"
    "   the turns after. Nothing of it is seen yet.\n"
    "3. Hold C (or the Commit button): the chosen heroes act on,\n"
    "   a second at a time, every foe acting with them. Let go and\n"
    "   it stops at the next whole second. Committed is for good.\n"
    "4. Choose others and commit them: the turn plays again from its\n"
    "   start with all those committed, so you see what it changed.\n"
    "   A route or an ability can be given from its committed second.\n"
    "   Commit a fireball, then see where it falls: a gust may push\n"
    "   foes into it.\n"
    "5. Space plays the rest out, every hero on its route. Space\n"
    "   again holds it still, to see who goes for whom.";
constexpr const char* how_to_right =
    "ORDERS, BETWEEN TURNS\n"
    "X explore: it goes to see what is not yet seen, wide of camps.\n"
    "Z hold: it stands where it is.\n"
    "Right-click a camp: clear it, then stand there.\n"
    "V: a watch post where it stands (sees about it until burned).\n"
    "Ctrl+1-0: make the chosen a group; 1-0 chooses it, twice looks.\n"
    "E: the next hero.\n"
    "A hero goes where it is sent and stands there: there is no\n"
    "point it walks back to. A fallen hero rises at the keep.\n\n"
    "KNOWING\n"
    "Ground never seen is dark; out of sight, dimmed, with foes where\n"
    "they were last seen. A spotted raid shows its way and the turns\n"
    "it needs to reach the keep. Post the Scout where raids come.\n\n"
    "GROWING (between turns)\n"
    "K: the skills, a web of bubbles: a click learns or evolves.\n"
    "H: the hero, its items, and the smithy once it stands.\n"
    "T: the town: workers to tasks, buildings, walls and archers for\n"
    "the keep, heroes from the barracks.\n"
    "M: the map, and all that is known in words.\n"
    "Bold deeds open feats (K): a giant felled, a great camp cleared,\n"
    "a base broken, the deep won. Bases, great camps and the deep give\n"
    "legendary items, kept in the vault until a hero takes one (H).\n\n"
    "THE VIEW\n"
    "Wheel: zoom. Arrows, the middle button, or the minimap held:\n"
    "move the view. Home: the keep. F: speed.";

class Realm : public GameState {
public:
  static Window window() { return {.title = "Realm", .width = 1230, .height = 680}; }

  World world = begin_world(0);
  std::vector<int> picked; ///< the heroes (by id) the player has chosen(); the first is shown in the panel
  int speed = 1;      ///< 1, 2 or 3 ticks' worth a frame
  Camera camera;
  double carry = 0;   ///< seconds not yet stepped
  PlanState plan;     ///< the turn being planned and committed, once a second of it is
  bool playing = false; ///< the turn being played out to its end
  bool held = false;    ///< ...held still, the tactical overlay on it
  double play_at = 0;   ///< the tick of the turn the play is at
  int menu = 0;             ///< the menu open over the view: a `Menu`
  int smithy_slot = 0;      ///< the slot the smithy shows: a `Slot`
  ZEN_KEEP(world, picked, speed, camera, carry, plan, menu, smithy_slot, playing, held, play_at);
  bool knows = false; ///< it has been played for some turns once, and gives no more advice
  ZEN_REMEMBER(knows);
  /// The menus that open over the view, one at a time.
  enum Menu { no_menu = 0, hero_menu, skills_menu, town_menu, map_menu, help_menu };

  Realm() {
    auto& top = root.add<Layout>().horizontal().spacing(22).pin(Spot::Top, {0, 14});
    top.add<Text>([this] {
         const World& w = shown();
         return w.town.walls ? std::format("Keep {:.0f} of {:.0f}", w.keep, keep_most(w)) : std::format("Keep {:.0f}", w.keep);
       }).text_size(22);
    top.add<Text>([this] {
         const World& w = shown();
         const int turn = w.turn_running ? w.turn : w.turn + 1; // the one under way, or the next
         return std::format("Day {}, turn {} of {}{}", (turn - 1) / turns_a_day + 1, (turn - 1) % turns_a_day + 1, turns_a_day,
                            is_night(w) ? ", night" : "");
       }).text_size(22);
    top.add<Text>([this] { return std::format("Stones {}", shown().stones); }).text_size(22);
    top.add<Text>([this] {
         if (playing) return std::format("{} {:.1f} of {:.0f} s", held ? "Held at" : "Playing:", play_at * tick_seconds, turn_seconds);
         if (committing) return std::format("Committing: {:.1f} s", commit_at * tick_seconds);
         if (plan.active) return std::format("Committed to {:.0f} of {:.0f} s", planner.present() * tick_seconds, turn_seconds);
         if (realm_won(world)) return std::string("Every base is broken: the realm is free");
         return std::string();
       }).text_size(22);

    auto& side = root.add<Layout>().panel().spacing(6).width(270).pin(Spot::TopRight, {-8, 56});
    side.add<Text>([this] { return menu == hero_menu ? brief() : describe(); }).text_size(15);
    // The roster, when no hero is chosen: a row a hero; a click chooses it, twice looks at it.
    auto& roster = side.add<ScrollView>().spacing(3).width(fill()).max_height(340); // ten of them, and the wheel for more
    roster.shown_when([this] { return !chosen_hero(); });
    roster.add<Repeat>([this] { return int(world.heroes.size()); }, [this](Layout& row, int i) {
      row.add<Button>([this, i] {
            if (i >= int(world.heroes.size())) return std::string();
            const Hero& h = world.heroes[std::size_t(i)];
            const Party* p = party_of(world, h.id);
            // The row has room for so much. What it does is said when it is more than standing there, in a word; and its stamina
            // and mana, which its bars show too, when there is nothing else to say.
            const std::string does = !standing(h) ? ", fallen" : h.stance == explore_stance ? ", exploring" : h.stance == assault_stance ? ", to a camp" : h.going ? ", going" : "";
            const std::string who = std::format("{} {}: {:.0f} hp", stages()[std::size_t(stage_of(h))].name, h.level, std::max(0.0, h.health));
            const std::string bars = std::format(", {:.0f} st, {:.0f} mp", stamina_of(h), mana_of(h));
            const std::string more = (h.points ? std::format(", {} to spend", h.points) : std::string()) + (p ? std::format(" ({})", p->id % 10) : std::string()) + does;
            return who + (more.empty() ? bars : more);
          })
          .width(fill())
          .text_size(12)
          .on_click([this, i] {
            if (i >= int(world.heroes.size())) return;
            const Hero& h = world.heroes[std::size_t(i)];
            if (chosen() == h.id) look_at(h.at);
            picked = {h.id};
          });
    }).width(fill());
    // The menus for the chosen hero.
    auto& opens = side.add<Layout>().wrap().spacing(6).width(fill());
    opens.shown_when([this] { return chosen_hero() != nullptr; });
    opens.add<Button>([this] {
          const Hero* h = chosen_hero();
          return h && h->points ? std::format("Skills (K): {} to spend", h->points) : std::string("Skills (K)");
        })
        .text_size(14)
        .on_click([this] { toggle(skills_menu); });
    opens.add<Button>("Hero and items (H)").text_size(14).on_click([this] { toggle(hero_menu); });
    // Its abilities: aimed with the mouse, given at its committed second.
    auto& powers = side.add<Layout>().spacing(4).width(fill());
    powers.shown_when([this] { return chosen_hero() != nullptr && !playing; });
    for (int which = 0; which < 2; ++which)
      powers.add<Button>([this, which] {
            const Hero* h = chosen_hero();
            if (!h) return std::string();
            const auto own = abilities_of(h->cls);
            if (which >= int(own.size())) return std::string();
            const Ability& a = abilities()[std::size_t(own[std::size_t(which)])];
            return std::format("{}{} ({}): {:.0f} mana, {:.0f} tiles{}", aiming == own[std::size_t(which)] ? "> " : "", a.name, which ? "W" : "Q",
                               a.mana, a.range, a.once_a_turn ? ", once a turn" : "");
          })
          .width(fill())
          .text_size(12)
          .shown_when([this, which] { const Hero* h = chosen_hero(); return h && which < int(abilities_of(h->cls).size()); })
          .on_click([this, which] { aim(which); });
    // Standing orders for what is chosen: go and see, or hold where they are (a right-click on a
    // camp sends them to clear it).
    auto& orders = side.add<Layout>().wrap().spacing(6).width(fill());
    orders.shown_when([this] { return !picked.empty() && !plan.active && !playing; });
    orders.add<Button>("Explore (X)").text_size(14).on_click([this] { explore(world, picked); });
    orders.add<Button>("Hold here (Z)").text_size(14).on_click([this] { stay(world, picked); });
    orders.add<Button>([this] { return std::format("Watch post here (V): {} gold", post_cost(world)); }).text_size(14).on_click([this] { post_here(); });
    orders.add<Text>("Right-click: go there (Shift: then there).\nRight-click a camp: clear it.").text_size(12);
    side.add<Text>("Right-click: a new route from its\ncommitted second (Shift: then there).\nZ: hold where it is. Hold C: commit.")
        .text_size(12)
        .shown_when([this] { return !picked.empty() && plan.active && !playing; });

    // The menu bar: a picture, a word and a key each.
    bar = &root.add<IconBar>(&input, std::vector<BarItem>{
        BarItem{Icon::speed, [this] { return std::format("Speed x{}", speed); }, "F", [this] { speed = speed % 3 + 1; }},
        BarItem{Icon::commit, [this] { return std::string(committing ? "Committing" : "Commit (hold)"); }, "C", {},
                [this] { return committing; }, [this] { return !playing && world.keep > 0; }, true},
        BarItem{Icon::play, [this] { return std::string(playing ? "Hold" : "Play turn"); }, "Space", [this] { play(); },
                [this] { return playing && !held; }, [this] { return world.keep > 0; }},
        BarItem{Icon::town, [] { return std::string("Town"); }, "T", [this] { toggle(town_menu); }, [this] { return menu == town_menu; }},
        BarItem{Icon::map, [] { return std::string("Map"); }, "M", [this] { toggle(map_menu); }, [this] { return menu == map_menu; }},
        BarItem{Icon::hero, [] { return std::string("Hero"); }, "H", [this] { toggle(hero_menu); }, [this] { return menu == hero_menu; },
                [this] { return chosen_hero() != nullptr; }},
        BarItem{Icon::skills, [] { return std::string("Skills"); }, "K", [this] { toggle(skills_menu); }, [this] { return menu == skills_menu; },
                [this] { return chosen_hero() != nullptr; }},
        BarItem{Icon::help, [] { return std::string("How to"); }, "F1", [this] { toggle(help_menu); }, [this] { return menu == help_menu; }},
    });
    bar->width(8 * (IconBar::item_width + IconBar::gap)).height(IconBar::item_height).pin(Spot::BottomLeft, {16, -4});

    // How to play, opened from the bar (F1): a page of its own, not words always on the screen.
    auto& help = root.add<Layout>().panel().horizontal().spacing(18).width(920).height(view_box().height).pin(Spot::TopLeft, {16, 52});
    help.shown_when([this] { return menu == help_menu; });
    help.add<Text>(how_to_left).text_size(14).width(fill());
    help.add<Text>(how_to_right).text_size(14).width(fill());

    // The hero sheet: its numbers, what it carries in each slot and how each was improved; the
    // smithy, when it stands, makes and improves them here.
    // Two columns, so that a weapon slot's every make fits the window: the hero, then the smithy.
    auto& sheet_box = root.add<Layout>().panel().horizontal().spacing(16).width(900).pin(Spot::TopLeft, {28, 64});
    sheet_box.shown_when([this] { return menu == hero_menu && chosen_hero(); });
    auto& about = sheet_box.add<Layout>().spacing(8).width(330);
    about.add<Text>([this] { return describe(); }).text_size(14);
    about.add<Text>([this] { return carried(); }).text_size(14);
    // The vault: legendaries found, and what they replaced; a hero takes one between turns.
    about.add<Text>([this] { return std::format("The vault: {}", world.vault.empty() ? "nothing yet (bases, great camps and the deep give legendaries)" : "a click gives it to this hero"); })
        .text_size(13);
    auto& vault = about.add<ScrollView>().width(fill()).max_height(150); // it grows for as long as the realm goes on
    vault.add<Repeat>([this] { return int(world.vault.size()); }, [this](Layout& row, int i) {
      row.add<Button>([this, i] {
            if (i >= int(world.vault.size())) return std::string();
            const Owned& o = world.vault[std::size_t(i)];
            const ItemKind& k = item_kinds()[std::size_t(o.item)];
            return std::format("{}{} ({}{}): {}", k.name, o.chosen.empty() ? "" : std::format(" +{}", o.chosen.size()), slot_name(k.slot),
                               k.legendary ? ", legendary" : "", k.says);
          })
          .width(fill())
          .text_size(12)
          .enabled_when([this] { return growing(); })
          .on_click([this, i] { if (Hero* h = hero_by_id(world, chosen())) take_from_vault(world, *h, i); });
    }).width(fill());
    auto& sheet = sheet_box.add<Layout>().spacing(5).width(fill());
    sheet.add<Text>("The smithy is not raised yet: the town (T) raises it.")
        .text_size(13)
        .shown_when([this] { return !stands(world, smithy_building); });
    sheet.add<Text>("Between turns the smithy makes and improves items.")
        .text_size(13)
        .shown_when([this] { return stands(world, smithy_building) && !growing(); });
    // A slot at a time: what the hero carries in it, the ways to improve that, and what else the
    // smithy can make for it (taking its place).
    auto& slots = sheet.add<Layout>().wrap().spacing(6).width(fill());
    slots.shown_when([this] { return smithy_shown(); });
    for (int sl = 0; sl < slot_count; ++sl)
      slots.add<Button>([this, sl] { return std::format("{}{}", smithy_slot == sl ? "> " : "", slot_name(Slot(sl))); })
          .on_click([this, sl] { smithy_slot = sl; });
    sheet.add<Text>([this] {
          const Hero* h = chosen_hero();
          const int held = h ? owned_in(*h, Slot(smithy_slot)) : -1;
          if (held < 0) return std::format("{}: nothing yet", slot_name(Slot(smithy_slot)));
          const Owned& o = h->items[std::size_t(held)];
          const ItemKind& k = item_kinds()[std::size_t(o.item)];
          return std::format("{}: {}, improved {} of {}", slot_name(Slot(smithy_slot)), k.name, o.chosen.size(), most_improvements);
        })
        .text_size(14)
        .shown_when([this] { return smithy_shown(); });
    for (int way = 0; way < 3; ++way)
      sheet.add<Button>([this, way] {
            const Hero* h = chosen_hero();
            const int held = h ? owned_in(*h, Slot(smithy_slot)) : -1;
            if (held < 0) return std::string();
            const Owned& o = h->items[std::size_t(held)];
            const auto [ore, stones] = improve_cost(o);
            return std::format("Improve: {} ({} ore, {} stones)", item_kinds()[std::size_t(o.item)].improvements[std::size_t(way)], ore, stones);
          })
          .width(fill())
          .text_size(12)
          .shown_when([this] {
            const Hero* h = chosen_hero();
            const int held = h ? owned_in(*h, Slot(smithy_slot)) : -1;
            return smithy_shown() && held >= 0 && int(h->items[std::size_t(held)].chosen.size()) < most_improvements;
          })
          .on_click([this, way] {
            if (Hero* h = hero_by_id(world, chosen()))
              if (const int held = owned_in(*h, Slot(smithy_slot)); held >= 0) improve(world, *h, held, way);
          });
    for (int i = 0; i < int(item_kinds().size()); ++i)
      sheet.add<Button>([i] {
            const ItemKind& k = item_kinds()[std::size_t(i)];
            return std::format("Make {}: {} gold, {} ore ({})", k.name, k.gold, k.ore, k.says);
          })
          .width(fill())
          .text_size(12)
          .shown_when([this, i] { return smithy_shown() && int(item_kinds()[std::size_t(i)].slot) == smithy_slot && !owns(i) && !item_kinds()[std::size_t(i)].legendary; })
          .on_click([this, i] { if (Hero* h = hero_by_id(world, chosen())) forge_item(world, *h, i); });

    // The control groups there are, and only those: a row each, chosen by a click or its number.
    auto& groups = root.add<Layout>().panel().spacing(4).width(210).pin(Spot::TopLeft, {24, 62});
    groups.shown_when([this] { return menu == no_menu && !world.parties.empty(); });
    groups.add<Text>("Groups (Ctrl+1-0 makes one)").text_size(12);
    groups.add<Repeat>([this] { return int(world.parties.size()); }, [this](Layout& row, int i) {
      row.add<Button>([this, i] { return group_line(i); })
          .width(fill())
          .text_size(12)
          .on_click([this, i] {
            if (i < int(world.parties.size())) pick_group(sorted_groups()[std::size_t(i)]);
          });
    });

    // The town.
    auto& town = root.add<Layout>().panel().spacing(5).width(380).pin(Spot::TopLeft, {28, 64});
    town.shown_when([this] { return menu == town_menu; });
    // Beside it, what gold and stones buy for the keep, and heroes once the barracks stands.
    auto& keep = root.add<Layout>().panel().spacing(5).width(320).pin(Spot::TopLeft, {420, 64});
    keep.shown_when([this] { return menu == town_menu; });

    // The map: the whole realm with all that is known, and the same in words beside it.
    auto& map = root.add<Layout>().panel().horizontal().spacing(10).width(1198).height(view_box().height).pin(Spot::TopLeft, {16, 52});
    map.shown_when([this] { return menu == map_menu; });
    map.add<Picture>([this](Graphics& g, Rectangle box) { draw_map(g, box); },
                     [this](Vector2 at) { look_at(map_camera(last_map_box).to_world(at, last_map_box)), menu = no_menu; })
        .width(860)
        .height(fill());
    map.add<Text>([this] { return intel(); }).text_size(13).width(fill());

    // A shrine's choice, waiting for its hero.
    auto& shrine = root.add<Layout>().panel().spacing(8).width(460).pin(Spot::Middle, {-150, -40});
    shrine.shown_when([this] { return world.choosing >= 0 && !plan.active; });
    shrine.add<Text>([this] {
          if (world.choosing < 0) return std::string();
          const Site& s = maps()[std::size_t(world.map)].sites[std::size_t(world.choosing)];
          const Hero* h = hero_by_id(world, site_state(world, world.choosing).hero);
          return std::format("{}\n{}.\nThe {} may take one blessing, its own for good:", s.name, s.says,
                             h ? stages()[std::size_t(stage_of(*h))].name : "hero");
        }).text_size(15);
    for (int c = 0; c < 2; ++c)
      shrine.add<Button>([this, c] {
            if (world.choosing < 0) return std::string();
            const char* b = maps()[std::size_t(world.map)].sites[std::size_t(world.choosing)].blessings[std::size_t(c)];
            return b ? std::string(b) : std::string();
          })
          .width(fill())
          .primary()
          .on_click([this, c] { choose_blessing(world, c); });

    // What happened lately, said.
    root.add<Text>([this] {
          std::string out;
          const std::size_t from = world.log.size() > 4 ? world.log.size() - 4 : 0;
          for (std::size_t i = from; i < world.log.size(); ++i) out += (out.empty() ? "" : "\n") + world.log[i];
          return out;
        })
        .text_size(12)
        .pin(Spot::BottomLeft, {26, -80})
        .shown_when([this] { return !world.log.empty() && menu == no_menu; });

    // The skills, as a web of bubbles.
    auto& skills = root.add<Layout>().panel().width(920).height(view_box().height).pin(Spot::TopLeft, {16, 52});
    skills.shown_when([this] { return menu == skills_menu && chosen_hero(); });
    skills.add<SkillWeb>(&input, [this] { return hero_by_id(world, chosen()); }, [this] { return growing(); }).width(fill()).height(fill());
    // Feats: skills no tree has, each opened by a bold deed.
    auto& feat_row = skills.add<Layout>().horizontal().spacing(6).width(fill());
    for (int f = 0; f < int(feats().size()); ++f)
      feat_row.add<Button>([this, f] {
            const Feat& ft = feats()[std::size_t(f)];
            const Hero* h = chosen_hero();
            if (!h) return std::string();
            if (std::ranges::find(h->feats, f) != h->feats.end()) return std::format("{}: learned\n{}", ft.name, ft.says);
            if (std::ranges::find(h->deeds, int(ft.deed)) == h->deeds.end()) return std::format("{}: not yet\nonce it has {}", ft.name, deed_name(ft.deed));
            return std::format("{} ({} points)\n{}", ft.name, ft.cost, ft.says);
          })
          .width(fill())
          .height(56) // three lines, as some say more
          .text_size(11)
          .enabled_when([this, f] { const Hero* h = chosen_hero(); return h && growing() && may_learn_feat(*h, f); })
          .on_click([this, f] { if (Hero* h = hero_by_id(world, chosen())) learn_feat(*h, f); });
    town.add<Text>([this] {
          return std::format("The town\nGold {}, timber {}, ore {}, stones {}\nWorkers {}, idle {}", world.gold, world.town.timber,
                             world.town.ore, world.stones, world.town.workers, idle_workers(world));
        }).text_size(15);
    town.add<Button>([this] { return std::format("Hire a worker: {} gold", worker_cost(world)); })
        .width(fill())
        .on_click([this] { hire_worker(world); });
    for (int t = 0; t < int(tasks().size()); ++t) {
      auto& row = town.add<Layout>().horizontal().spacing(6);
      row.add<Text>([this, t] {
            const int n = t < int(world.town.tasks.size()) ? world.town.tasks[std::size_t(t)] : 0;
            return std::format("{}: {} ({})", tasks()[std::size_t(t)].name, n, tasks()[std::size_t(t)].says);
          })
          .text_size(14)
          .width(fill());
      row.add<Button>("-").on_click([this, t] { assign(world, t, -1); });
      row.add<Button>("+").on_click([this, t] { assign(world, t, 1); });
    }
    for (int b = 0; b < int(building_kinds().size()); ++b)
      town.add<Button>([this, b] {
            const BuildingKind& k = building_kinds()[std::size_t(b)];
            const double done = raised(world, b);
            if (done < 0) return std::format("Raise the {}: {} gold, {} timber, {} days", k.name, k.gold, k.timber, k.days);
            if (!stands(world, b)) return std::format("The {} rising: {:.0f} of {} days; hasten: {} stones", k.name, done, k.days, stones_a_day);
            return std::format("The {} stands: {}", k.name, k.says);
          })
          .width(fill())
          .text_size(13)
          .on_click([this, b] {
            if (raised(world, b) < 0) raise(world, b);
            else hasten(world, b);
          });
    keep.add<Text>("The keep").text_size(15);
    keep.add<Button>([this] {
          const auto [gold, stones] = walls_cost(world);
          return std::format("Raise a wall ({} now): +{:.0f} keep, {} gold, {} stones", world.town.walls, wall_health, gold, stones);
        })
        .width(fill())
        .text_size(13)
        .on_click([this] { raise_walls(world); });
    keep.add<Button>([this] {
          const auto [gold, stones] = archers_cost(world);
          return std::format("Post an archer ({} now): the keep shoots, {} gold, {} stones", world.town.archers, gold, stones);
        })
        .width(fill())
        .text_size(13)
        .on_click([this] { add_archer(world); });
    town.add<Button>("Begin a new realm").width(fill()).text_size(13).on_click([this] {
      world = begin_world(0), plan = PlanState{}, picked.clear(), menu = no_menu, playing = held = committing = false;
      look_at(board_of(0).keep);
    });
    for (int c = 0; c < int(classes().size()); ++c)
      keep.add<Button>([this, c] { return std::format("Hire a {}: {} gold", classes()[std::size_t(c)].name, hero_cost(world)); })
          .width(fill())
          .shown_when([this] { return stands(world, barracks_building); })
          .on_click([this, c] { hire_hero(world, c); });
  }

  void start() override { look_at(board_of(world.map).keep); }

  /// What to do next, a sentence or two at a time, in the first four turns that somebody ever plays. Whoever goes out with
  /// all four, and does not come home, has lost the keep by the fourteenth: so the words send two.
  std::string advice() const {
    if (knows || menu != no_menu || world.keep <= 0) return {};
    if (playing) return held ? "Held still. Space lets it go on." : "A turn is 24 seconds. Space holds it still, and F makes it go faster.";
    if (plan.active) return "What was acted is done, and its way from here on can still be changed. Space plays the turn to its end.";
    if (world.turn == 1)
      return "Out there are camps with gold and magic stones, and three bases that will send raids. So let two go, and two stay with the keep: "
             "click the green one, the Ranger, and with Shift the Scout, and press X. They look round by themselves.";
    if (world.turn == 2)
      return "The first raid will soon be on its way. Once somebody sees it, its road is drawn in red, with the turns that it still needs. "
             "Right-click beside the keep, to have your heroes home by then.";
    if (world.turn == 3)
      return "T is the town: give your workers a task, and they bring in gold. M is the map, and F1 has all the rest. "
             "The realm is free once all three bases are broken.";
    if (std::ranges::any_of(world.heroes, [this](const Hero& h) { return doing(h) != "standing"; }))
      return "Hold C, and it goes for as long as you hold, and whatever is out there acts with it. Or press Space, and the turn is played to its end.";
    if (picked.empty())
      return "These four are yours, and the keep behind them. Nobody knows yet what is out there. Click the brown one, the Scout: it sees farthest and walks farthest.";
    return "Right-click on the edge of the dark, and that is where it will go. The dots are the seconds it takes.";
  }

  /// A watch post where the first hero chosen stands, if it can be raised there.
  void post_here() {
    if (const Hero* h = chosen_hero(); h && !plan.active) {
      if (raise_post(world, *h)) realm::tell(world, std::format("a watch post raised by the {}", classes()[std::size_t(h->cls)].name));
      else if (world.gold < post_cost(world)) realm::tell(world, std::format("a watch post wants {} gold", post_cost(world)));
      else realm::tell(world, "too near another watch post");
    }
  }

  void update(double dt) override {
    update_began = worked_out();
    if (const int at = scale_of(world); at != map_scale) { // kept before the realm grew: brought to its scale, and the view
      rescale(world, map_scale);
      camera.center = camera.center * (double(map_scale) / at);
      plan = PlanState{}, planner.begin_again(); // a plan under way begins again from the turn's start
      playing = held = committing = false;
    }
    pan(dt);
    if (world.turn_running && !plan.active) planner.begin(world); // a world kept from before, mid-turn
    if (input.pressed(Key::Space) && world.keep > 0) play();
    if (input.pressed(Key::F)) speed = speed % 3 + 1;
    if (input.pressed(Key::F1)) toggle(help_menu);
    if (input.pressed(Key::Escape)) {
      if (aiming >= 0) aiming = -1;
      else if (menu != no_menu) menu = no_menu;
      else picked.clear();
    }
    if (input.pressed(Key::Q)) aim(0);
    if (input.pressed(Key::W)) aim(1);
    if (input.pressed(Key::T)) toggle(town_menu);
    if (input.pressed(Key::H) && chosen_hero()) toggle(hero_menu);
    if (input.pressed(Key::K) && chosen_hero()) toggle(skills_menu);
    if (input.pressed(Key::M)) toggle(map_menu);
    if (input.pressed(Key::X) && !plan.active && !playing) explore(world, picked);
    if (input.pressed(Key::Z) && !playing) hold_here();
    if (input.pressed(Key::V) && !plan.active && !playing) post_here();
    if (input.pressed(Key::E)) next_hero();
    if (world.explored.empty()) look_about(world); // kept from before sight: see once
    if (world.turn > 3) knows = true;
    group_keys();
    mouse();
    if (!given.empty()) catch_up(); // before anything more is committed
    commit_step(dt);
    play_step(dt);
    catch_up();
  }

  void draw(Graphics& g) override {
    g.fill_rectangle(screen(), Color::hex(0x141c14));
    const Look look = looking();
    const Rectangle box = view_box(), seen = camera.seen(box);
    {
      auto inside = g.clipped(box);
      auto centered = g.moved(box.center());
      auto scaled = g.scaled(camera.zoom);
      auto moved = g.moved(Vector2{} - camera.center);
      draw_board(g, look, seen);
      draw_world(g, look);
    }
    if (is_night(shown())) g.fill_rectangle(box, Color::hex(0x081030).faded(0.38));
    if (dragging && drag_from.distance_to(input.mouse()) > 6) {
      const Rectangle r = drag_box();
      g.fill_rectangle(r, Color::hex(0xfff060).faded(0.08));
      g.draw_rectangle(r, Color::hex(0xfff060).faded(0.7), 1);
    }
    if (camera.scale() != Scale::far) draw_minimap(g, look, minimap(), seen);
    g.draw_text(camera.scale() == Scale::close ? "zoom: near" : camera.scale() == Scale::middle ? "zoom: middle" : "zoom: far, the whole realm",
                {box.x + 8, box.y + box.height - 22}, 13, Color::hex(0xffffff).faded(0.5));
    if (const std::string words = advice(); !words.empty()) {
      // At the view's upper edge, where the log and the small map are not. Drawn, and no component: a click on it goes to the ground.
      const Vector2 room = g.measure_text(words, 17, 640);
      const Rectangle at{box.x + box.width / 2 - 336, box.y + 12, 672, room.y + 20};
      g.fill_rectangle(at, Color::hex(0x10181f).faded(0.92), 8);
      g.draw_rectangle(at, Color::hex(0xffd860).faded(0.7), 2, 8);
      g.draw_text(words, Rectangle{at.x + 16, at.y + 10, 640, room.y}, 17, Color::hex(0xfff4d0), Align::Start);
    }
    if (world.keep <= 0) g.draw_text("The keep has fallen", {box.x + box.width / 2, 300}, 40, Color::hex(0xff8070), Align::Center);
  }

private:
  // ---- the view ----
  static Rectangle view_box() { return {16, 52, 920, 552}; }
  Vector2 world_size() const { const Board& b = board_of(world.map); return {b.cols * tile, b.rows * tile}; }
  void look_at(Vector2 p) { camera.center = p, camera.clamp(world_size(), view_box()); }
  void pan(double dt) {
    camera.center += Vector2{input.axis(Key::Left, Key::Right), input.axis(Key::Up, Key::Down)} * (900 * dt / camera.zoom);
    if (input.pressed(Key::Home)) look_at(board_of(world.map).keep);
    if (const double turn = input.wheel().y; turn != 0 && input.mouse_over() && view_box().contains(input.mouse()))
      camera.zoom_at(input.mouse(), std::pow(1.15, turn), view_box());
    camera.clamp(world_size(), view_box());
  }
  Rectangle minimap() const {
    const Board& b = board_of(world.map);
    const double w = 200, h = w * b.rows / std::max(1, b.cols);
    return {view_box().x + view_box().width - w - 8, view_box().y + view_box().height - h - 8, w, h};
  }
  Look looking() {
    Look look;
    look.world = &shown(), look.camera = camera, look.picked = picked;
    look.planning = !playing && world.keep > 0;
    if (plan.active)
      for (const auto& [hero, c] : planner.waiting()) look.aimed.emplace_back(hero, c.ability, c.aim);
    look.aiming = aiming, look.aiming_hero = chosen(), look.mouse = camera.to_world(input.mouse(), view_box());
    look.eyes = eyes_of(shown()), look.view = view_box();
    look.tactical = (plan.active && !playing) || (playing && held);
    return look;
  }

  // ---- the mouse: choosing by a click or a box, posts by the right button ----
  bool dragging = false;
  Vector2 drag_from;
  Rectangle drag_box() const {
    const Vector2 a = drag_from, b = input.mouse();
    return {std::min(a.x, b.x), std::min(a.y, b.y), std::abs(a.x - b.x), std::abs(a.y - b.y)};
  }
  // The minimap held: the view follows the cursor over it until the button is let go, off it too.
  bool on_minimap = false;
  // The middle button held: the world is dragged with the cursor.
  bool panning = false;
  Vector2 pan_from, center_then;
  void mouse() {
    const bool over_view = input.mouse_over() && view_box().contains(input.mouse());
    if (input.pressed(Mouse::Middle) && over_view) panning = true, pan_from = input.mouse(), center_then = camera.center;
    if (panning) {
      if (input.held(Mouse::Middle)) camera.drag(center_then, pan_from, input.mouse()), camera.clamp(world_size(), view_box());
      else panning = false;
    }
    if (input.clicked() && over_view && camera.scale() != Scale::far && minimap().contains(input.mouse())) on_minimap = true;
    if (on_minimap) {
      if (input.held(Mouse::Left)) look_at(from_map(input.mouse(), minimap(), world_size()));
      else on_minimap = false;
      return;
    }
    if (over_view && camera.scale() != Scale::far && minimap().contains(input.mouse())) return; // the map is no ground to choose on
    if (aiming >= 0) { // an ability being aimed: a click places it, the right button lets it be
      if (input.clicked() && over_view) place_aim(camera.to_world(input.mouse(), view_box()));
      if (input.pressed(Mouse::Right)) aiming = -1;
      return;
    }
    if (input.clicked() && over_view) dragging = true, drag_from = input.mouse();
    if (dragging && input.released(Mouse::Left)) {
      dragging = false;
      const Vector2 at = camera.to_world(input.mouse(), view_box());
      if (drag_from.distance_to(input.mouse()) <= 6) click(at);
      else pick_in(drag_box());
    }
    if (input.pressed(Mouse::Right) && over_view && !playing && !picked.empty()) {
      const Vector2 at = camera.to_world(input.mouse(), view_box());
      if (plan.active) { // a route from each one's committed second on; nothing of it is seen until committed
        given.push_back({.heroes = picked, .to = at, .then = input.shift()});
      } else {
        // On a camp or a base: go and clear it. Elsewhere: go there (Shift: then there).
        if (const int camp = camp_at(world, at); camp >= 0 && !camp_cleared(world, camp) && !input.shift()) assault(world, picked, camp);
        else realm::send(world, picked, at, input.shift());
      }
    }
  }
  /// The heroes inside a box on the screen are chosen (added to what is, with Shift).
  void pick_in(const Rectangle& screen_box) {
    if (!input.shift()) picked.clear();
    for (const Hero& h : shown().heroes)
      if (standing(h) && screen_box.contains(camera.to_screen(h.at, view_box())) && std::ranges::find(picked, h.id) == picked.end())
        picked.push_back(h.id);
  }

  // ---- control groups ----
  double last_group_press = -1;
  int last_group = 0;
  std::vector<int> sorted_groups() const {
    std::vector<int> ids;
    for (const Party& p : world.parties) ids.push_back(p.id);
    std::ranges::sort(ids);
    return ids;
  }
  std::string group_line(int i) const {
    const auto ids = sorted_groups();
    if (i >= int(ids.size())) return {};
    std::string out = std::format("{}:", ids[std::size_t(i)] % 10);
    for (const int id : group_of(world, ids[std::size_t(i)]))
      for (const Hero& h : world.heroes)
        if (h.id == id)
          out += std::format(" {} {:.0f}%", stages()[std::size_t(stage_of(h))].name,
                             standing(h) ? 100 * std::max(0.0, h.health) / numbers_of(h).health : 0.0);
    return out;
  }
  void pick_group(int group) {
    const auto members = group_of(world, group);
    if (members.empty()) return;
    const bool again = group == last_group && clock() - last_group_press < 0.4;
    picked = members, last_group = group, last_group_press = clock();
    if (again) // twice: the camera goes to it
      if (const Party* p = party_of(world, members.front())) look_at(p->post);
  }
  double clock() const { return double(world.tick) * tick_seconds + seconds_running; }
  double seconds_running = 0;
  void group_keys() {
    seconds_running += 1.0 / 60;
    for (int n = 0; n < 10; ++n) {
      const Key key = n == 9 ? Key::Num0 : Key(int(Key::Num1) + n);
      if (!input.pressed(key)) continue;
      const int group = n + 1;
      if (input.ctrl()) make_group(world, picked, group);
      else if (input.shift()) {
        for (const int id : group_of(world, group))
          if (std::ranges::find(picked, id) == picked.end()) picked.push_back(id);
      } else {
        pick_group(group);
      }
    }
  }

  // ---- a turn: routes given, committed a second at a time, played out ----
  Planner planner{plan};
  IconBar* bar = nullptr;
  static constexpr int commit_item = 1; ///< the bar's commit button
  bool committing = false;   ///< commitment held down
  double commit_at = 0;      ///< the tick it has come to
  std::vector<int> committed_heroes;

  // The turn is played again from where something of it changed, as far as it is shown: 24 seconds of it, when a hero is
  // committed after another, or new code takes the realm over. That is many times what a box lets one update do. So it is
  // played in parts, some in each update, and until it is there the world stays as it was shown last.
  static inline std::uint64_t most_an_update = 45'000'000; ///< of `worked_out`: some 90 of a box's 200 million
  std::uint64_t update_began = 0;
  bool behind = true;          ///< the turn is not played yet as far as it is to be shown
  std::optional<World> before; ///< what is shown meanwhile; nothing: as far as it has come
  /// A route given, or the order to hold, waiting until the turn is played as far as it needs to know.
  struct Given {
    std::vector<int> heroes;
    Vector2 to;
    bool then = false, hold = false;
  };
  std::vector<Given> given;

  /// The tick of the turn that is to be shown.
  int wanted() const { return playing ? int(play_at) : committing ? int(commit_at) : planner.present(); }
  /// Something of the turn is about to change: the world as it is shown is held on to.
  void changing() {
    if (plan.active && !behind) before = shown();
  }
  /// The turn played on, by as much as an update may: to where each order given needs it, and then to what is to be shown.
  void catch_up() {
    if (!plan.active) return behind = false, given.clear(), before.reset();
    const auto played = [&](int tick) { return planner.play_toward(tick, most_an_update - std::min(most_an_update, worked_out() - update_began)); };
    if (!given.empty()) changing();
    behind = true;
    for (; !given.empty(); given.erase(given.begin())) {
      Given& g = given.front();
      if (g.hold) { // one after another: each changes the turn for the next
        for (; !g.heroes.empty(); g.heroes.erase(g.heroes.begin())) {
          const int id = g.heroes.front(), at = planner.committed(id);
          if (!played(at)) return;
          for (const Hero& h : planner.at(at).heroes)
            if (h.id == id) {
              planner.route({id}, h.at, false);
              break;
            }
        }
      } else {
        int furthest = 0;
        for (const int id : g.heroes) furthest = std::max(furthest, planner.committed(id));
        if (g.then && !played(furthest)) return;
        planner.route(g.heroes, g.to, g.then);
      }
    }
    behind = !played(wanted());
    if (!behind) before.reset();
  }

  /// The turn's plan, begun from the world between turns at the first second committed or played.
  void ensure_plan() {
    if (plan.active) return;
    World started = world;
    if (!started.turn_running) begin_turn(started);
    planner.begin(started);
  }
  /// While commitment is held, the heroes chosen act on in the turn, a second's worth a second (at
  /// speed 1), the turn played again from its start with all committed; let go, it rounds on to
  /// the next whole second. What it comes to is seen only as it is committed.
  void commit_step(double dt) {
    if (!given.empty()) return; // first what was given before it
    const bool holding = (input.held(Key::C) || (bar && bar->held(commit_item))) && !playing && world.keep > 0;
    if (holding) {
      if (!committing) {
        if (picked.empty()) return;
        ensure_plan();
        changing();
        committed_heroes = picked;
        commit_at = planner.end();
        for (const int id : committed_heroes) commit_at = std::min(commit_at, double(planner.committed(id)));
        committing = true;
      }
      commit_at = std::min(double(planner.end()), commit_at + dt * speed / tick_seconds);
      planner.commit(committed_heroes, int(commit_at));
    } else if (committing) {
      changing();
      committing = false;
      const int a_second = int(std::lround(1 / tick_seconds));
      planner.commit(committed_heroes, std::min(planner.end(), int(std::ceil(commit_at / a_second - 1e-9)) * a_second));
    }
  }
  /// Space: the turn played out to its end from its least committed second, every hero acting; again,
  /// held still or let go on.
  void play() {
    if (playing) {
      held = !held;
      return;
    }
    if (world.keep <= 0) return;
    ensure_plan();
    changing();
    playing = true, held = false, committing = false, play_at = planner.least();
  }
  void play_step(double dt) {
    if (!playing || behind || !given.empty()) return;
    if (!held) play_at = std::min(double(planner.end()), play_at + dt * speed / tick_seconds);
    planner.commit_all(int(play_at));
    if (play_at >= planner.end()) world = planner.finish(), playing = held = false;
  }
  /// Z: the heroes chosen hold where they are (planned: from their committed second on).
  void hold_here() {
    if (!plan.active) return stay(world, picked);
    given.push_back({.heroes = picked, .hold = true});
  }
  /// E: the next standing hero is chosen, and the view goes to it.
  void next_hero() {
    const World& w = shown();
    if (w.heroes.empty()) return;
    const auto at = std::ranges::find_if(w.heroes, [&](const Hero& h) { return h.id == chosen(); });
    const std::size_t from = at == w.heroes.end() ? w.heroes.size() - 1 : std::size_t(at - w.heroes.begin());
    for (std::size_t k = 1; k <= w.heroes.size(); ++k)
      if (const Hero& h = w.heroes[(from + k) % w.heroes.size()]; standing(h)) {
        picked = {h.id};
        look_at(h.at);
        return;
      }
  }
  /// The world as it is to be seen: between turns, as it stands; planning, at the committed present
  /// (or where commitment has come to, as it is held); playing, where the play is. While the turn is
  /// played again as far as that, as it was before.
  const World& shown() {
    if (!plan.active) return world;
    if (behind) return before ? *before : planner.at(planner.played());
    return planner.at(wanted());
  }
  /// A hero's stamina and mana, said (as shown: at the committed present while planning), and its
  /// seconds committed.
  std::string time_said(const Hero& h) {
    const Hero* now = &h;
    for (const Hero& each : shown().heroes)
      if (each.id == h.id) now = &each;
    const Numbers n = numbers_of(h);
    std::string out = std::format("stamina {:.0f} of {:.0f} (+{:.0f}), mana {:.0f} of {:.0f} (+{:.0f})", stamina_of(*now), n.stamina,
                                  n.stamina_regen, mana_of(*now), n.mana, n.mana_regen);
    if (plan.active && planner.committed(h.id) > 0) out += std::format(", {:.0f} s committed", planner.committed(h.id) * tick_seconds);
    return out;
  }

  // ---- abilities, aimed with the mouse ----
  int aiming = -1; ///< the ability being aimed (into `abilities()`), or -1
  /// Q or W: the chosen hero's first or second ability, to aim; again, let it be.
  void aim(int which) {
    const Hero* h = chosen_hero();
    if (!h || playing || world.keep <= 0) return;
    const auto own = abilities_of(h->cls);
    if (which >= int(own.size())) return;
    aiming = aiming == own[std::size_t(which)] ? -1 : own[std::size_t(which)];
  }
  /// The ability aimed is given the chosen hero, at its committed second; seen once committed.
  void place_aim(Vector2 at) {
    if (aiming < 0 || !chosen_hero()) return;
    ensure_plan();
    changing();
    planner.cast(chosen(), aiming, at);
    aiming = -1;
  }

  /// The hero the panel shows: the first chosen.
  int chosen() const { return picked.empty() ? 0 : picked.front(); }
  const Hero* chosen_hero() const {
    for (const Hero& h : world.heroes)
      if (h.id == chosen()) return &h;
    return nullptr;
  }
  /// Heroes learn and evolve between turns: before a second of the next is committed or played.
  bool growing() const { return !plan.active && !world.turn_running && !playing; }
  bool smithy_shown() const { return menu == hero_menu && chosen_hero() && stands(world, smithy_building) && growing(); }
  void toggle(Menu m) { menu = menu == m ? no_menu : m; }
  /// A hero's standing order, in a word or two.
  std::string doing(const Hero& h) const {
    if (h.stance == explore_stance) return "exploring";
    if (h.stance == assault_stance && h.target >= 0) return std::format("clearing {}", maps()[std::size_t(world.map)].camps[std::size_t(h.target)].name);
    return h.going ? "on its way" : "standing";
  }

  // ---- the map menu ----
  Rectangle last_map_box;
  /// A camera that fits the whole realm in a box.
  Camera map_camera(const Rectangle& box) const {
    const Vector2 size = world_size();
    return Camera{size * 0.5, std::min(box.width / size.x, box.height / size.y)};
  }
  void draw_map(Graphics& g, const Rectangle& box) {
    last_map_box = box;
    Look look = looking();
    look.camera = map_camera(box), look.view = box;
    auto inside = g.clipped(box);
    auto centered = g.moved(box.center());
    auto scaled = g.scaled(look.camera.zoom);
    auto moved = g.moved(Vector2{} - look.camera.center);
    draw_board(g, look, look.camera.seen(box));
    draw_world(g, look);
    // Where the view looks now.
    const Rectangle now = camera.seen(view_box());
    g.draw_rectangle(now, Color::hex(0xffffff).faded(0.6), 2 / look.camera.zoom);
  }
  /// All that is known, in words: bases, raids, groups, camps.
  std::string intel() const {
    const World& w = world;
    const auto& camps = maps()[std::size_t(w.map)].camps;
    const Eyes eyes = eyes_of(w);
    std::string out = std::format("Day {}; {} turns played.\n\nBases\n", day_of(w), w.turn);
    for (int c = 0; c < int(camps.size()); ++c) {
      if (!camps[std::size_t(c)].base()) continue;
      const CampState cs = camp_state(w, c);
      if (camp_cleared(w, c)) out += std::format("  {}: broken\n", camps[std::size_t(c)].name);
      else if (cs.seen_on < 0) out += std::format("  {}: not yet found\n", camps[std::size_t(c)].name);
      else
        out += std::format("  {}: strength {}, raids in {}{}\n", camps[std::size_t(c)].name, cs.seen_strength,
                           std::max(0, cs.seen_next_raid - w.turn),
                           in_sight(eyes, camp_middle(w, c)) ? std::string(" (watched)") : std::format(" (seen turn {})", cs.seen_on));
    }
    out += "\nRaids\n";
    int unseen = 0;
    for (const Raid& r : w.raids) {
      if (r.seen_on < 0) {
        ++unseen;
        continue;
      }
      int count = 0;
      for (const Sighting& s : w.sightings) count += s.raid == r.id;
      out += std::format("  from {}: {} seen, {} turns to the keep{}\n", camps[std::size_t(r.base)].name, count, raid_turns_to_keep(w, r),
                         r.seen_on < w.turn ? std::format(" (seen turn {})", r.seen_on) : std::string());
    }
    if (w.raids.empty() || unseen == int(w.raids.size())) out += "  none seen\n";
    out += "\nGroups\n";
    for (int i = 0; i < int(w.parties.size()); ++i) out += std::format("  {}\n", group_line(i));
    if (w.parties.empty()) out += "  none (Ctrl+1-0 makes one)\n";
    int found = 0, cleared = 0, all = 0;
    for (int c = 0; c < int(camps.size()); ++c)
      if (!camps[std::size_t(c)].base()) ++all, found += explored(w, camps[std::size_t(c)].col, camps[std::size_t(c)].row), cleared += camp_cleared(w, c);
    out += std::format("\nCamps: {} found of {}, {} cleared\n", found, all, cleared);
    out += "\nSites\n";
    const auto& sites = maps()[std::size_t(w.map)].sites;
    int known = 0;
    for (int s = 0; s < int(sites.size()); ++s)
      if (site_found(w, s)) {
        ++known;
        const SiteState st = site_state(w, s);
        out += std::format("  {}{}\n", sites[std::size_t(s)].name, st.stage == site_done ? " (done)" : st.stage == site_under_way ? " (under way)" : "");
      }
    if (!known) out += "  none found yet: explore (X)\n";
    for (const Quest& q : w.quests)
      if (!q.done)
        out += std::format("Quest: clear {} by turn {} ({})\n", camps[std::size_t(q.camp)].name, q.until, sites[std::size_t(q.site)].name);
    out += "\nA click on the map looks there.";
    return out;
  }
  /// The chosen hero in a few words, beside a menu that says the rest.
  std::string brief() const {
    const Hero* h = chosen_hero();
    if (!h) return {};
    return std::format("{}, level {}, {}\nhealth {:.0f} of {:.0f}\n{} point{} to spend", stages()[std::size_t(stage_of(*h))].name, h->level,
                       doing(*h), std::max(0.0, h->health), numbers_of(*h).health, h->points, h->points == 1 ? "" : "s");
  }
  /// What the chosen hero carries, a line a slot: the item, its improvements as pips and names.
  std::string carried() const {
    const Hero* h = chosen_hero();
    if (!h) return {};
    std::string out;
    for (int sl = 0; sl < slot_count; ++sl) {
      out += std::format("{}{}: ", out.empty() ? "" : "\n", slot_name(Slot(sl)));
      const int held = owned_in(*h, Slot(sl));
      if (held < 0) {
        out += "nothing";
        continue;
      }
      const Owned& o = h->items[std::size_t(held)];
      const ItemKind& k = item_kinds()[std::size_t(o.item)];
      out += std::format("{}{} ", k.name, k.legendary ? " (legendary)" : "");
      out += "[" + std::string(o.chosen.size(), '#') + std::string(std::size_t(most_improvements) - o.chosen.size(), '.') + "]";
      for (const int c : o.chosen) {
        const std::string_view way = k.improvements[std::size_t(c)];
        out += std::format("  {}", way.substr(0, way.find(':')));
      }
    }
    return out;
  }
  bool owns(int item) const {
    const Hero* h = chosen_hero();
    return h && std::ranges::any_of(h->items, [&](const Owned& o) { return o.item == item; });
  }

  // ---- the player's hand ----
  /// A hero clicked is chosen (added, with Shift); ground clicked chooses no one.
  void click(Vector2 at) {
    const double near = std::max(tile * 0.5, 10 / camera.zoom);
    for (const Hero& h : shown().heroes)
      if (standing(h) && h.at.distance_to(at) <= near) {
        if (!input.shift()) picked.clear();
        if (std::ranges::find(picked, h.id) == picked.end()) picked.push_back(h.id);
        return;
      }
    if (!input.shift()) picked.clear();
  }

  std::string describe() {
    const Hero* h = nullptr;
    for (const Hero& each : shown().heroes)
      if (each.id == chosen()) h = &each;
    if (!h) {
      const World& w = shown();
      std::string out = "Heroes: a click or a box chooses them.";
      int camps = 0, cleared = 0, bases = 0, broken = 0;
      const auto& all = maps()[std::size_t(w.map)].camps;
      for (int c = 0; c < int(all.size()); ++c)
        (all[std::size_t(c)].base() ? bases : camps) += 1, (all[std::size_t(c)].base() ? broken : cleared) += camp_cleared(w, c);
      out += std::format("\n\nGold {}\nRaids under way: {}\nBases broken: {} of {}\nCamps cleared: {} of {}\n\nF1: how to play",
                         w.gold, w.raids.size(), broken, bases, cleared, camps);
      return out;
    }
    const Stage& st = stages()[std::size_t(stage_of(*h))];
    const Numbers n = numbers_of(*h);
    static constexpr std::array attack_names{"swing", "whirlwind", "arrows", "ray", "grenade", "twin beams", "traps"};
    const auto strike = [&](const Strike& k) {
      return std::format("{}{} {:.0f}", k.count > 1 ? std::format("{} x ", k.count) : std::string(), attack_names[std::size_t(k.kind)], k.damage);
    };
    std::string gifts;
    if (n.regen > 0) gifts += std::format("mends {:.1f}/s  ", n.regen);
    if (n.leech > 0) gifts += std::format("drinks {:.0f}%  ", n.leech * 100);
    if (n.taunt > 0) gifts += std::format("draws foes {:.1f} tiles", n.taunt);
    for (const int f : h->feats) gifts += std::format("{}{}", gifts.empty() ? "" : ", ", feats()[std::size_t(f)].name);
    std::string carried;
    for (int sl = 0; sl < slot_count; ++sl)
      if (const int held = owned_in(*h, Slot(sl)); held >= 0)
        carried += std::format("{}{} {}", carried.empty() ? "\n" : ", ", item_kinds()[std::size_t(h->items[std::size_t(held)].item)].name,
                               h->items[std::size_t(held)].chosen.size());
    return std::format("{}, level {} ({:.0f} of {:.0f} to the next)\n{}\nhealth {:.0f} of {:.0f}\n{}, reach {:.1f}, every {:.1f} s\n"
                       "skill: {}, every {:.0f} s{}{}\npoints {}; {:.1f} tiles a second\n{}; {}{}",
                       st.name, h->level, h->exp, exp_to_next(*h), *st.says ? st.says : classes()[std::size_t(h->cls)].says,
                       std::max(0.0, h->health), n.health, strike(n.attack), n.attack.reach, n.attack.every, strike(n.skill),
                       n.skill.every, gifts.empty() ? "" : "\n" + gifts, carried, h->points, n.pace, doing(*h), time_said(*h),
                       standing(*h) ? "" : std::format("\nfallen: rises in {:.0f} s", h->down_for));
  }
};

ZEN_GAME(Realm)

} // namespace realm
