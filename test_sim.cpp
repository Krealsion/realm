// Cases for realm's world: it comes out the same for the same orders, and wound back and played
// again; attacks strike what they should and not what they should not; foes come to fight as
// their kinds say; a turn lasts its seconds; bases grow and raid.
#include "camera.hpp"
#include "growth.hpp"
#include "plan.hpp"
#include "sim.hpp"
#include "town.hpp"
#include "sites.hpp"
#include "web.hpp"

#include <timeline.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace realm;

static int failures = 0;
#define CHECK(x)                                                                                                       \
  do {                                                                                                                 \
    if (!(x)) std::printf("FAILED line %d: %s\n", __LINE__, #x), ++failures;                                          \
  } while (0)

/// What two worlds must share to be the same.
static bool same(const World& a, const World& b) {
  if (a.tick != b.tick || a.keep != b.keep || a.stones != b.stones || a.chance != b.chance) return false;
  if (a.foes.size() != b.foes.size() || a.heroes.size() != b.heroes.size()) return false;
  for (std::size_t i = 0; i < a.foes.size(); ++i)
    if (a.foes[i].id != b.foes[i].id || a.foes[i].at.x != b.foes[i].at.x || a.foes[i].health != b.foes[i].health) return false;
  for (std::size_t i = 0; i < a.heroes.size(); ++i)
    if (a.heroes[i].at.x != b.heroes[i].at.x || a.heroes[i].health != b.heroes[i].health) return false;
  return true;
}

/// A world with no heroes and no foes, on the first map, for trying one thing.
static World empty_world() {
  World w = begin_world(0);
  w.heroes.clear(), w.foes.clear(); // the camps' foes too
  return w;
}
static Hero& add_hero(World& w, int cls, Vector2 at) {
  Hero h;
  h.id = w.next_id++, h.cls = cls, h.at = h.post = at, h.health = classes()[std::size_t(cls)].health;
  w.heroes.push_back(h);
  return w.heroes.back();
}
static Foe& add_foe(World& w, const char* kind, Vector2 at) {
  Foe f;
  f.id = w.next_id++, f.kind = foe_kind_named(kind), f.at = at, f.health = f.most = 1000;
  w.foes.push_back(f);
  return w.foes.back();
}

int main() {
  const Board& b = board_of(0);
  const Vector2 open = b.keep + Vector2{0, tile * 3}; // open ground below the keep

  // ---- the same orders, the same world ----
  {
    World a = begin_world(0), c = begin_world(0);
    begin_turn(a), begin_turn(c);
    for (int i = 0; i < 900; ++i) step(a, {}), step(c, {});
    CHECK(same(a, c));
    CHECK(a.tick == 900);
    CHECK(!a.foes.empty() || a.stones > 0);
  }

  // ---- wound back and played again ----
  {
    living::Track<Order> hand;
    World start = begin_world(0);
    begin_turn(start);
    const int first = start.heroes.front().id;
    for (int i = 0; i < 400; ++i) hand.put(i, Order{true, start.heroes.front().at + Vector2{tile * 3, 0}, i == 200});
    living::Timeline<World> wave(start, [&](World& w, int tick) { step(w, {{first, hand.at(tick)}}); }, 60);
    const World straight = wave.at(600);
    wave.at(150);
    CHECK(same(wave.at(600), straight));
    // A change at 300 is played from there.
    hand.put(300, Order{true, start.heroes.front().at - Vector2{tile * 4, 0}, false});
    wave.changed_from(300);
    CHECK(!same(wave.at(600), straight));
    CHECK(wave.at(299).tick == 299);
  }

  // ---- a swing: the arc in front, not behind ----
  {
    World w = empty_world();
    Hero& h = add_hero(w, 0, open);
    Foe& front = add_foe(w, "grunt", open + Vector2{tile, 0});
    Foe& behind = add_foe(w, "grunt", open - Vector2{tile, 0});
    attack(w, h, classes()[0].attack, front.at, front.id);
    CHECK(w.foes[0].health < 1000);
    CHECK(w.foes[1].health == 1000);
    (void)behind;
    // A whirl strikes all round.
    attack(w, w.heroes[0], classes()[0].skill, w.foes[0].at, w.foes[0].id);
    CHECK(w.foes[1].health < 1000);
  }

  // ---- a ray: every foe on its line, none beside it ----
  {
    World w = empty_world();
    Hero& h = add_hero(w, 2, open);
    add_foe(w, "grunt", open + Vector2{tile, 0});
    add_foe(w, "grunt", open + Vector2{tile * 3, 0});
    add_foe(w, "grunt", open + Vector2{tile * 2, tile * 1.5});
    attack(w, h, classes()[2].attack, w.foes[0].at, w.foes[0].id);
    CHECK(w.foes[0].health < 1000 && w.foes[1].health < 1000);
    CHECK(w.foes[2].health == 1000);
  }

  // ---- a grenade bursts when its fuse runs out, on whoever is there then ----
  {
    World w = empty_world();
    Hero& h = add_hero(w, 1, open);
    const Vector2 there = open + Vector2{tile * 3, 0};
    attack(w, h, classes()[1].skill, there, 0);
    w.heroes.clear(); // no one else to strike
    add_foe(w, "lurker", there + Vector2{tile * 4, 0}); // far from it
    int ticks = 0;
    for (; ticks < 90 && !w.grenades.empty(); ++ticks) {
      move_attacks(w);
      if (ticks == 30) {
        CHECK(w.foes[0].health == 1000); // landed long since, and not burst
        CHECK(std::ranges::none_of(w.marks, [](const Mark& m) { return m.kind == blast_mark; }));
        w.foes[0].at = there;            // it walks in before the burst
      }
    }
    CHECK(w.grenades.empty());
    CHECK(ticks >= int(1.3 / tick_seconds)); // not before its fuse
    CHECK(w.foes[0].health < 1000);          // there when it burst, though not when it landed
  }

  // ---- twin beams burn what their arms pass over ----
  {
    World w = empty_world();
    Hero& h = add_hero(w, 2, open);
    add_foe(w, "lurker", open + Vector2{tile * 1.5, 0});
    attack(w, h, classes()[2].skill, w.foes[0].at, w.foes[0].id);
    for (int i = 0; i < 95; ++i) move_attacks(w);
    CHECK(w.foes[0].health < 1000);
    CHECK(w.twins.empty()); // spent after its seconds
  }

  // ---- how foes come to fight ----
  {
    const auto prey_after = [&](const char* kind, double tiles_away, bool strike) {
      World w = empty_world();
      Hero& h = add_hero(w, 0, open);
      h.cooldown = h.skill_wait = 100; // it does not strike: only the foe's own choice is tried
      Foe& f = add_foe(w, kind, open + Vector2{tile * tiles_away, 0});
      if (strike) hurt(w, f, 1, w.heroes[0].id);
      step(w, {});
      return w.foes.empty() ? -1 : w.foes[0].prey;
    };
    const int hero = 1; // the first id in a world from empty_world is after begin_world's three
    (void)hero;
    CHECK(prey_after("grunt", 2, false) != 0);     // it sees a hero 2 tiles off
    CHECK(prey_after("grunt", 4, false) == 0);     // not 4
    CHECK(prey_after("brute", 1, false) == 0);     // a provoked kind ignores one beside it
    CHECK(prey_after("brute", 6, true) != 0);      // until struck, then from afar
    CHECK(prey_after("lurker", 2, false) == 0);    // only at arm's length
    CHECK(prey_after("lurker", 1, false) != 0);
    CHECK(prey_after("runner", 1, false) == 0);    // never
    CHECK(prey_after("stalker", 20, false) != 0);  // hunts anywhere
  }

  // ---- a turn lasts its seconds; then the world stands until the next ----
  {
    World w = empty_world();
    add_hero(w, 0, b.keep + Vector2{tile * 2, 0});
    begin_turn(w);
    CHECK(w.turn == 1 && w.turn_running);
    const Vector2 from = w.heroes[0].at;
    int ticks = 0;
    while (w.turn_running && ticks < 1000) step(w, {{w.heroes[0].id, Order{true, from + Vector2{0, -tile * 30}, false}}}), ++ticks;
    CHECK(std::abs(ticks - turn_seconds / tick_seconds) <= 1);
    CHECK(w.heroes[0].at.distance_to(from) <= numbers_of(w.heroes[0]).pace * turn_seconds * tile + 1); // time is its budget
    begin_turn(w), begin_turn(w); // the second does nothing while the first runs
    CHECK(w.turn == 2);
    // The town pays at a day's end, not every turn.
    const int gold = w.gold;
    w.keep = 1e9; // it stands, whatever raids come, so the day goes on
    while (w.turn_running) step(w, {});
    while (w.turn < turns_a_day - 1)
      for (begin_turn(w); w.turn_running;) step(w, {});
    CHECK(w.gold == gold && w.turn == turns_a_day - 1);
    begin_turn(w);
    while (w.turn_running) step(w, {});
    CHECK(w.gold > gold && day_of(w) == 2);
  }

  // ---- a planned turn: routes given are not seen until committed; a committed second is played
  // with every foe acting and every hero past its committed seconds holding its ground; committing
  // another plays the turn again with those committed; what is committed is never undone ----
  {
    World started = begin_world(0);
    started.foes.clear();
    Foe grunt; // a foe on its way to the keep, to see that foes act while a hero is committed
    grunt.id = started.next_id++, grunt.kind = 0, grunt.health = grunt.most = 1e6, grunt.might = 1;
    grunt.at = b.keep + Vector2{-tile * 10, -tile * 9};
    started.foes.push_back(grunt);
    begin_turn(started);
    const int a = started.heroes[3].id, c = started.heroes[1].id; // the Scout and the Ranger
    const auto where = [](const World& w, int id) { for (const Hero& h : w.heroes) if (h.id == id) return h.at; return Vector2{}; };
    const Vector2 a0 = where(started, a), c0 = where(started, c);
    PlanState state;
    Planner plan(state);
    plan.begin(started);
    CHECK(plan.end() == int(turn_seconds / tick_seconds + 0.5) && plan.present() == 0);
    const Vector2 there = a0 + Vector2{tile * 6, 0};
    plan.route({a}, there, false);
    CHECK(where(plan.at(plan.end()), a).distance_to(a0) < 1); // given, not committed: nothing of it is played
    plan.commit({a}, 60); // two seconds
    CHECK(plan.present() == 60 && plan.committed(a) == 60 && plan.committed(c) == 0);
    const Vector2 a60 = where(plan.at(60), a), a45 = where(plan.at(45), a);
    CHECK(a60.distance_to(a0) > tile * 3);
    CHECK(where(plan.at(plan.end()), a).distance_to(a60) < 1); // after its committed seconds it holds
    CHECK(plan.at(60).foes[0].at.distance_to(grunt.at) > tile); // the foes acted
    plan.commit({a}, 30);
    CHECK(plan.committed(a) == 60); // never back
    // A route changed from the committed second on: the seconds before it as they were.
    const Vector2 elsewhere = a60 + Vector2{0, tile * 4};
    plan.route({a}, elsewhere, false);
    plan.commit({a}, 120);
    CHECK(where(plan.at(45), a).distance_to(a45) < 1e-6);
    CHECK(where(plan.at(120), a).distance_to(elsewhere) < where(plan.at(60), a).distance_to(elsewhere) - tile);
    // Another, with a place after where it goes: committed, the first's part is played as it was.
    const Vector2 p1 = c0 + Vector2{0, tile * 4}, p2 = p1 + Vector2{-tile * 4, 0};
    plan.route({c}, p1, false);
    plan.route({c}, p2, true);
    plan.commit({c}, plan.end());
    CHECK(where(plan.at(plan.end()), c).distance_to(p2) < tile * 0.8);
    CHECK(where(plan.at(45), a).distance_to(a45) < 1e-6);
    CHECK(plan.present() == plan.end());
    // Played out (every hero to the turn's end), the same each time from the same plan.
    PlanState copy = state;
    Planner again(copy);
    const World end_a = plan.finish(), end_b = again.finish();
    CHECK(same(end_a, end_b) && !end_a.turn_running && !state.active);
    CHECK(where(end_a, c).distance_to(p2) < tile * 0.8);
  }

  // ---- an ability in a plan: aimed at a hero's committed second, seen only once committed ----
  {
    World started = begin_world(0);
    started.foes.clear();
    begin_turn(started);
    const Hero& arc = started.heroes[2];
    CHECK(arc.cls == 2);
    const int id = arc.id, blink = abilities_of(2)[0];
    const Vector2 from = arc.at, aim = from + Vector2{tile * 4, tile * 2};
    PlanState state;
    Planner plan(state);
    plan.begin(started);
    const auto where = [&](int tick) { for (const Hero& h : plan.at(tick).heroes) if (h.id == id) return h.at; return Vector2{}; };
    CHECK(!plan.cast(id, abilities_of(0)[0], aim)); // not its class's
    CHECK(plan.cast(id, blink, aim) && plan.waiting().size() == 1);
    CHECK(where(plan.present()).distance_to(from) < 1); // not seen yet
    plan.commit({id}, 30);
    CHECK(plan.waiting().empty() && where(30).distance_to(aim) < tile * 0.5);
    CHECK(plan.cast(id, blink, from) && plan.waiting()[0].second.tick == 30);
    plan.commit({id}, 60);
    CHECK(where(60).distance_to(aim) < tile * 0.5); // once a turn: the second did nothing
    // Two aimed at once: both, one a tick after the other.
    const int fireball = abilities_of(2)[1];
    World next = plan.at(plan.end());
    PlanState two_state;
    Planner two(two_state);
    World fresh = started;
    two.begin(fresh);
    CHECK(two.cast(id, blink, aim) && two.cast(id, fireball, aim + Vector2{tile * 3, 0}) && two.waiting().size() == 2);
    two.commit({id}, 30);
    const World& after = two.at(30);
    for (const Hero& h : after.heroes)
      if (h.id == id) CHECK(h.at.distance_to(aim) < tile * 0.5 && mana_of(h) < mana_of(arc) - 3);
    (void)next;
  }

  // ---- a world kept before the realm grew comes at the new scale, and goes back ----
  {
    World w = begin_world(0);
    CHECK(w.scale == map_scale);
    look_about(w);
    World old = w;
    rescale(old, 1); // as an older build kept it
    CHECK(old.scale == 1 && old.explored.size() * map_scale * map_scale == w.explored.size());
    CHECK(old.heroes[0].at.distance_to(w.heroes[0].at * (1.0 / map_scale)) < 1e-6);
    old.scale = map_scale; // kept before the field existed: it takes a fresh world's
    CHECK(scale_of(old) == 1 && scale_of(w) == map_scale);
    World again = old;
    rescale(again, map_scale);
    CHECK(again.scale == map_scale && again.explored.size() == w.explored.size());
    CHECK(again.heroes[0].at.distance_to(w.heroes[0].at) < 1e-6 && again.foes[0].at.distance_to(w.foes[0].at) < 1e-6);
    int seen = 0, seen_again = 0;
    for (const auto e : w.explored) seen += e;
    for (const auto e : again.explored) seen_again += e;
    CHECK(seen_again > 0 && std::abs(seen_again - seen) < seen / 2); // blocks of what was seen: about as much
  }

  // ---- night: the last turns of a day; everyone sees less ----
  {
    World w = begin_world(0);
    w.keep = 1e9;
    int nights = 0;
    double day_sight = 0, night_sight_seen = 0;
    for (int t = 0; t < turns_a_day; ++t) {
      begin_turn(w);
      nights += is_night(w);
      (is_night(w) ? night_sight_seen : day_sight) = eyes_of(w).front().second;
      while (w.turn_running) step(w, {});
    }
    CHECK(nights == night_turns && night_sight_seen < day_sight);
    CHECK(!is_night(w)); // the next day begins by day
  }

  // ---- growing: points learn nodes; at its level a hero evolves; what it learned stays ----
  {
    World w = begin_world(0);
    Hero& h = w.heroes[0]; // a Vanguard
    const Numbers plain = numbers_of(h);
    CHECK(!learn(h, "v_might")); // no points
    h.points = 1;
    CHECK(learn(h, "v_might") && h.points == 0);
    CHECK(numbers_of(h).attack.damage > plain.attack.damage * 1.1);
    h.points = 5;
    CHECK(!learn(h, "k_edge"));   // not its stage's tree
    CHECK(!learn(h, "v_might"));  // learned already
    CHECK(learn(h, "v_whirl"));   // after Might: open now
    CHECK(evolutions(h).empty()); // level 1: not yet
    h.level = 5;
    const auto can = evolutions(h);
    CHECK(can.size() == 2);
    const int knight = can[0];
    CHECK(std::string(stages()[std::size_t(knight)].name) == "Knight");
    const Numbers before = numbers_of(h);
    CHECK(evolve(h, knight));
    const Numbers after = numbers_of(h);
    CHECK(after.health > before.health * 1.3 && after.attack.arc > before.attack.arc);
    CHECK(after.skill.damage == before.skill.damage); // Whirling, learned before, still counts
    CHECK(learn(h, "k_edge"));                         // the Knight's tree now
    CHECK(!evolve(h, knight));                         // nothing further at this level
    // A Ranger evolving into a Trapper throws grenades as its attack.
    Hero& r = w.heroes[1];
    r.level = 5;
    CHECK(evolve(r, evolutions(r)[1]));
    CHECK(numbers_of(r).attack.kind == Attack::grenade && numbers_of(r).attack.radius > 1);
  }

  // ---- the town ----
  {
    World w = begin_world(0);
    const int gold = w.gold, timber = w.town.timber;
    day_held(w); // two at the mine, one cutting wood, one at the ore pit
    CHECK(w.gold == gold + 2 * day_yield * tasks()[0].gold && w.town.timber == timber + day_yield * tasks()[1].timber &&
          w.town.ore == day_yield * tasks()[2].ore); // a day of three times the turns pays three times
    CHECK(!assign(w, 3, 1));          // no idle worker
    CHECK(assign(w, 0, -1) && assign(w, 3, 1));
    const double exp = w.heroes[0].exp;
    day_held(w);
    CHECK(w.heroes[0].exp > exp || w.heroes[0].level > 1); // the training yard
    // Masons mend the keep, to whole and no further; with none, a keep whole or more is left as it is.
    const int masonry = 4;
    CHECK(tasks()[std::size_t(masonry)].mend > 0);
    CHECK(assign(w, 0, -1) && assign(w, masonry, 1));
    w.keep = 50;
    day_held(w);
    CHECK(std::abs(w.keep - (50 + day_yield * tasks()[std::size_t(masonry)].mend)) < 1e-9);
    w.keep = keep_whole - 1;
    day_held(w);
    CHECK(w.keep == keep_whole);
    CHECK(assign(w, masonry, -1) && assign(w, 0, 1));
    w.keep = 1e9;
    day_held(w);
    CHECK(w.keep == 1e9);
    // A building rises over its waves; stones hasten it.
    w.gold = 1000, w.town.timber = 100, w.town.ore = 100, w.stones = 30;
    CHECK(!forge_item(w, w.heroes[0], 0)); // no smithy yet
    CHECK(raise(w, smithy_building) && !raise(w, smithy_building));
    CHECK(!stands(w, smithy_building));
    CHECK(hasten(w, smithy_building) && w.stones == 20);
    CHECK(!stands(w, smithy_building));
    day_held(w);
    CHECK(stands(w, smithy_building));
    CHECK(!hasten(w, smithy_building)); // nothing to hasten once it stands
    // The smithy: an item changes a hero's numbers; improving it adds the way chosen.
    Hero& v = w.heroes[0];
    const Numbers bare = numbers_of(v);
    CHECK(forge_item(w, v, 0) && !forge_item(w, v, 0));
    CHECK(numbers_of(v).attack.damage > bare.attack.damage * 1.1);
    const double reach = numbers_of(v).attack.reach;
    CHECK(improve(w, v, 0, 2));                                // Length
    CHECK(numbers_of(v).attack.reach > reach + 0.1);
    CHECK(improve_cost(v.items[0]).first > 3);                 // dearer each time
    // A satchel makes a hero's attack a grenade.
    Hero& a = w.heroes[2];
    CHECK(forge_item(w, a, 3) && numbers_of(a).attack.kind == Attack::grenade);
    // The barracks: more heroes.
    CHECK(!hire_hero(w, 0));
    CHECK(raise(w, barracks_building));
    for (int i = 0; i < 3; ++i) day_held(w);
    const std::size_t heroes = w.heroes.size();
    CHECK(hire_hero(w, 1) && w.heroes.size() == heroes + 1);
  }

  // ---- camps: their foes guard them, not the keep; clearing one rewards the heroes near ----
  {
    World w = begin_world(0);
    const auto& camps = maps()[0].camps;
    CHECK(!camps.empty());
    const auto camp_foes = std::ranges::count_if(w.foes, [](const Foe& f) { return f.camp == 0; });
    CHECK(camp_foes == 3);
    begin_turn(w);
    for (Hero& h : w.heroes) h.at = h.post = b.keep; // far from every camp
    for (int i = 0; i < 30 * 30; ++i) step(w, {});
    // Thirty seconds on, no camp's foe has gone for the keep.
    for (const Foe& f : w.foes)
      if (f.camp >= 0) CHECK(f.at.distance_to(camp_middle(w, f.camp)) < tile * 2);
    CHECK(std::ranges::all_of(w.foes, [](const Foe& f) { return f.camp < 0 || !f.sieging; }));
    // Its foes felled with a hero near: cleared, experience and stones.
    World c = begin_world(0);
    Hero& h = c.heroes[0];
    h.at = h.post = camp_middle(c, 0) + Vector2{tile * 2, 0};
    const double exp = h.exp;
    const int stones = c.stones;
    for (Foe& f : c.foes)
      if (f.camp == 0) hurt(c, f, 1e6, h.id);
    step(c, {});
    CHECK(camp_cleared(c, 0) && camp_state(c, 0).times == 1);
    CHECK(c.heroes[0].exp > exp + camps[0].exp - 1 || c.heroes[0].level > 1);
    CHECK(c.stones >= stones + camps[0].stones);
    // It comes back, stronger and one more, `camp_return_turns` turns on; not before.
    const auto end_wave = [](World& at, int turn) {
      at.turn = turn, at.turn_running = true, at.turn_time = turn_seconds; // at the turn's end
      std::erase_if(at.foes, [](const Foe& f) { return f.camp < 0; });
      step(at, {});
    };
    end_wave(c, camp_return_turns - 1);
    CHECK(camp_cleared(c, 0) && camp_returns_in(c, 0) == 1);
    end_wave(c, camp_return_turns);
    CHECK(!camp_cleared(c, 0));
    const auto back = std::ranges::count_if(c.foes, [](const Foe& f) { return f.camp == 0; });
    CHECK(back == camp_foes + 1);
    for (const Foe& f : c.foes)
      if (f.camp == 0) CHECK(f.most > foe_kinds()[std::size_t(f.kind)].health * 1.5);
    // Cleared again, it gives more than the first time.
    c.heroes[0].at = camp_middle(c, 0) + Vector2{tile * 2, 0};
    const int stones_before = c.stones;
    for (Foe& f : c.foes)
      if (f.camp == 0) hurt(c, f, 1e6, c.heroes[0].id);
    step(c, {});
    CHECK(camp_state(c, 0).times == 2);
    CHECK(c.stones - stones_before >= int(camps[0].stones * 1.5) + 3 * foe_kinds()[std::size_t(foe_kind_named("grunt"))].stones);
    // A kept world from before camps came back: its empty camps are taken as cleared at the next
    // turn's end, and come back in their time.
    World old = begin_world(0);
    old.camps.clear();
    std::erase_if(old.foes, [](const Foe& f) { return f.camp == 1; });
    end_wave(old, 1);
    CHECK(camp_cleared(old, 1) && !camp_cleared(old, 0) && old.camps.size() == camps.size());
  }

  // ---- what there is: every stage, item and camp reads whole ----
  {
    for (int s = 0; s < int(stages().size()); ++s) {
      const Stage& st = stages()[std::size_t(s)];
      CHECK(!tree_of(s).nodes.empty());
      CHECK(living::parse_effects(st.does).has_value());
      CHECK((*st.parent == 0) == (parent_of(s) < 0)); // a parent named is one there is
      if (parent_of(s) >= 0) CHECK(stages()[std::size_t(parent_of(s))].cls == st.cls && st.level > stages()[std::size_t(parent_of(s))].level);
    }
    for (const ItemKind& k : item_kinds()) {
      CHECK(living::parse_effects(k.does).has_value());
      for (const char* way : k.improvements) {
        const std::string_view text = way;
        CHECK(text.find(':') != std::string_view::npos && living::parse_effects(text.substr(text.find(':') + 1)).has_value());
      }
    }
    World w = begin_world(0);
    for (int c = 0; c < int(maps()[0].camps.size()); ++c) {
      const Camp& camp = maps()[0].camps[std::size_t(c)];
      CHECK(b.walkable(camp.col, camp.row));
      CHECK(std::ranges::any_of(w.foes, [&](const Foe& f) { return f.camp == c; })); // its foes' names are known
    }
  }

  // ---- the third stages: each class's line goes on at level 8 ----
  {
    World w = empty_world();
    Hero& v = add_hero(w, 0, open);
    v.level = 9;
    CHECK(evolve(v, stage_named("knight")) && !evolve(v, stage_named("reaver"))); // a Berserker's, not a Knight's
    CHECK(evolutions(v).size() == 2);
    CHECK(evolve(v, stage_named("paladin")));
    CHECK(numbers_of(v).regen > 0);
    CHECK(std::string_view(stages()[std::size_t(stage_of(v))].name) == "Paladin");
    // A Paladin mends itself.
    v.health = 50;
    for (int i = 0; i < 30; ++i) step(w, {});
    CHECK(v.health > 52);
    // A Ranger at level 7 cannot yet go past the Marksman.
    Hero& r = add_hero(w, 1, open + Vector2{tile * 2, 0});
    r.level = 7;
    CHECK(evolve(r, stage_named("marksman")) && evolutions(r).empty());
    r.level = 8;
    CHECK(evolve(r, stage_named("stormarcher")));
    CHECK(numbers_of(r).attack.kind == Attack::bolt && numbers_of(r).attack.count == 3);
  }

  // ---- counts: bolts at as many foes, rays fanned, grenades scattered, twin pairs ----
  {
    World w = empty_world();
    Hero& r = add_hero(w, 1, open);
    r.level = 9, r.stage = stage_named("stormarcher");
    const int a = add_foe(w, "grunt", open + Vector2{tile * 2, 0}).id;
    add_foe(w, "grunt", open + Vector2{0, tile * 2});
    add_foe(w, "grunt", open + Vector2{-tile * 2, 0});
    attack(w, w.heroes[0], numbers_of(w.heroes[0]).attack, w.foes[0].at, a);
    CHECK(w.bolts.size() == 3);
    CHECK(w.bolts[0].target != w.bolts[1].target && w.bolts[1].target != w.bolts[2].target && w.bolts[0].target != w.bolts[2].target);
    // A Prism mage's three rays: three marks, a foe off to the side struck by a ray that is not the middle one.
    World p = empty_world();
    Hero& m = add_hero(p, 2, open);
    m.level = 9, m.stage = stage_named("prism");
    const Foe& ahead = add_foe(p, "grunt", open + Vector2{tile * 3, 0});
    const double off = std::tan(0.22) * tile * 3;
    add_foe(p, "grunt", open + Vector2{tile * 3, off}); // on the second ray, off the first
    attack(p, p.heroes[0], numbers_of(p.heroes[0]).attack, ahead.at, ahead.id);
    CHECK(std::ranges::count_if(p.marks, [](const Mark& k) { return k.kind == ray_mark; }) == 3);
    CHECK(p.foes[1].health < p.foes[1].most);
    // A Bombardier's barrage: three grenades, not on one spot.
    World g = empty_world();
    Hero& t = add_hero(g, 1, open);
    t.level = 9, t.stage = stage_named("bombardier");
    attack(g, g.heroes[0], numbers_of(g.heroes[0]).skill, open + Vector2{tile * 3, 0}, 0);
    CHECK(g.grenades.size() == 3 && g.grenades[1].to.distance_to(g.grenades[2].to) > tile * 0.5);
    // An Archweaver's twin beams: two pairs, turned apart.
    World tw = empty_world();
    Hero& aw = add_hero(tw, 2, open);
    aw.level = 9, aw.stage = stage_named("archweaver");
    attack(tw, tw.heroes[0], numbers_of(tw.heroes[0]).skill, open + Vector2{tile * 3, 0}, 0);
    CHECK(tw.twins.size() == 2 && std::abs(tw.twins[0].angle - tw.twins[1].angle) > 1);
  }

  // ---- leech, taunt: a Reaver drinks of its blows; a Warden draws foes from the others ----
  {
    World w = empty_world();
    Hero& v = add_hero(w, 0, open);
    v.level = 9, v.stage = stage_named("reaver"), v.health = 100;
    Foe& f = add_foe(w, "grunt", open + Vector2{tile * 0.8, 0});
    attack(w, w.heroes[0], numbers_of(w.heroes[0]).attack, f.at, f.id);
    CHECK(w.heroes[0].health > 100 && f.health < f.most);
    // A grunt nearer a Ranger turns to the Warden within its call; a runner does not.
    World t = empty_world();
    Hero& ranger = add_hero(t, 1, open);
    Hero& warden = add_hero(t, 0, open + Vector2{tile * 4.5, 0});
    warden.level = 9, warden.stage = stage_named("warden");
    const int ranger_id = ranger.id, warden_id = warden.id;
    t.heroes[0].cooldown = t.heroes[1].cooldown = 100; // neither strikes, so nothing is provoked
    Foe& grunt = add_foe(t, "grunt", open + Vector2{tile * 2, 0});
    grunt.health = grunt.most = 1e6;
    add_foe(t, "runner", open + Vector2{tile * 2.2, tile * 0.3});
    step(t, {});
    CHECK(t.foes[0].prey == warden_id && t.foes[0].prey != ranger_id);
    CHECK(t.foes[1].prey == 0);
    // Without its call, the grunt goes for the nearer Ranger.
    World u = t;
    hero_by_id(u, warden_id)->stage = stage_named("knight");
    u.foes[0].prey = 0;
    step(u, {});
    CHECK(u.foes[0].prey == ranger_id);
  }

  // ---- foes that mend, and one that bursts ----
  {
    World w = empty_world();
    Foe& g = add_foe(w, "grunt", open);
    g.health = 100;
    add_foe(w, "shaman", open + Vector2{tile * 1.5, 0});
    Foe& far = add_foe(w, "grunt", open + Vector2{tile * 9, 0});
    far.health = 100;
    for (int i = 0; i < 30; ++i) step(w, {});
    CHECK(w.foes[0].health > 104 && w.foes[2].health == 100); // only about the shaman
    World t = empty_world();
    Foe& troll = add_foe(t, "troll", open);
    troll.health = 100;
    for (int i = 0; i < 30; ++i) step(t, {});
    CHECK(t.foes[0].health > 110);
    // A bomber bursts on the hero it runs at, hurting it and the hero beside it; it gives no stones.
    World bw = empty_world();
    add_hero(bw, 0, open), add_hero(bw, 1, open + Vector2{0, tile * 0.75});
    bw.heroes[0].cooldown = bw.heroes[1].cooldown = 100;
    add_foe(bw, "bomber", open + Vector2{-tile * 2, 0});
    const int stones = bw.stones;
    const Orders hold{{bw.heroes[0].id, Order{true, bw.heroes[0].at, false}}, {bw.heroes[1].id, Order{true, bw.heroes[1].at, false}}};
    for (int i = 0; i < 60 && !bw.foes.empty(); ++i) step(bw, hold);
    CHECK(bw.foes.empty() && bw.stones == stones);
    CHECK(bw.heroes[0].health < classes()[0].health && bw.heroes[1].health < classes()[1].health);
  }

  // ---- slots: one item a slot, a new one taking the old one's place; boots walk farther ----
  {
    World w = begin_world(0);
    w.gold = 1000, w.town.ore = 100;
    raise(w, smithy_building), day_held(w), day_held(w);
    Hero& v = w.heroes[0];
    CHECK(forge_item(w, v, item_named("Tempered blade")) && forge_item(w, v, item_named("Mail")));
    CHECK(v.items.size() == 2);
    CHECK(forge_item(w, v, item_named("Great maul")));
    CHECK(v.items.size() == 2 && owned_in(v, Slot::weapon) >= 0 && v.items[std::size_t(owned_in(v, Slot::weapon))].item == item_named("Great maul"));
    CHECK(owned_in(v, Slot::charm) < 0);
    CHECK(forge_item(w, v, item_named("Spiral rod")) && numbers_of(v).skill.kind == Attack::twin);
    CHECK(forge_item(w, v, item_named("Striding boots")) && numbers_of(v).pace > classes()[0].pace + 0.4);
    CHECK(v.items.size() == 3);
  }

  // ---- sent: heroes go, each to its own place about the point, and there they stand; a route's
  // next place is walked after; with no point to go back to, a hero stands where a fight left it ----
  {
    World w = begin_world(0);
    const int a = w.heroes[0].id, c = w.heroes[1].id;
    join_party(w, a, 1), join_party(w, c, 1);
    CHECK(w.parties.size() == 1 && w.parties[0].members.size() == 2);
    const Vector2 there = b.keep + Vector2{tile * 6, tile * 3}, then = there + Vector2{0, tile * 4};
    w.foes.clear();
    send(w, {a, c}, there);
    CHECK(w.parties.size() == 1); // a group sent whole stays one
    CHECK(hero_by_id(w, a)->post.distance_to(hero_by_id(w, c)->post) > tile * 0.5); // ringed, not on one spot
    for (int i = 0; i < 30 * 8; ++i) step(w, {});
    CHECK(hero_by_id(w, a)->at.distance_to(there) < tile * 1.5 && hero_by_id(w, c)->at.distance_to(there) < tile * 1.5);
    CHECK(!hero_by_id(w, a)->going && !hero_by_id(w, c)->going);
    // A place after: walked to next.
    send(w, {a}, there + Vector2{tile * 3, 0});
    send(w, {a}, then, true);
    CHECK(hero_by_id(w, a)->route.size() == 1);
    for (int i = 0; i < 30 * 12; ++i) step(w, {});
    CHECK(hero_by_id(w, a)->at.distance_to(then) < tile * 0.8 && hero_by_id(w, a)->route.empty());
    // A foe comes near: the hero goes for it, and once it has fallen stands there, not back.
    Hero& v = *hero_by_id(w, a);
    const Vector2 stood = v.at;
    Foe f;
    f.id = w.next_id++, f.kind = 0, f.health = f.most = 30, f.might = 1;
    f.at = stood + Vector2{tile * 3.5, 0};
    w.foes = {f};
    for (int i = 0; i < 30 * 8 && !w.foes.empty(); ++i) step(w, {});
    CHECK(w.foes.empty());
    const Vector2 after = v.at;
    CHECK(after.distance_to(stood) > tile * 1.2);
    for (int i = 0; i < 30 * 4; ++i) step(w, {});
    CHECK(v.at.distance_to(after) < tile * 0.3);
    leave_party(w, a), leave_party(w, c);
    CHECK(w.parties.empty());
  }
  // A group that is not exploring has no place of its own: its heroes stand where each was sent.
  {
    World w = begin_world(0);
    w.foes.clear();
    const int a = w.heroes[0].id, c = w.heroes[1].id;
    stay(w, {a, c});
    join_party(w, a, 2), join_party(w, c, 2);
    w.parties[0].post = b.keep + Vector2{tile * 8, 0};
    const Vector2 a0 = hero_by_id(w, a)->at, c0 = hero_by_id(w, c)->at;
    for (int i = 0; i < 30 * 3; ++i) step(w, {});
    CHECK(hero_by_id(w, a)->at.distance_to(a0) < tile * 0.3 && hero_by_id(w, c)->at.distance_to(c0) < tile * 0.3);
    // Sent in another order than it was made in: each goes to its own place, and arrives.
    send(w, {c, a}, b.keep + Vector2{tile * 5, tile * 2});
    for (int i = 0; i < 30 * 8; ++i) step(w, {});
    for (const int id : {a, c}) CHECK(!hero_by_id(w, id)->going && hero_by_id(w, id)->at.distance_to(hero_by_id(w, id)->post) < tile * 0.4);
  }

  // ---- stamina: a hero walks while it has some, then holds its ground; a turn gives part back ----
  {
    World w = begin_world(0);
    w.foes.clear();
    Hero& a = w.heroes[2]; // an Arcanist: little stamina, regained slowly
    CHECK(a.cls == 2 && numbers_of(a).stamina_regen < numbers_of(w.heroes[0]).stamina_regen);
    const double most = numbers_of(a).stamina, regen = numbers_of(a).stamina_regen;
    send(w, {a.id}, a.at - Vector2{tile * 40, 0});
    begin_turn(w);
    CHECK(std::abs(stamina_of(a) - most) < 1e-9); // full: it holds no more than its most
    int walked = 0;
    Vector2 last = a.at;
    while (w.turn_running) {
      step(w, {});
      if (a.at.distance_to(last) > 0.5) ++walked;
      last = a.at;
    }
    CHECK(std::abs(walked * tick_seconds - most) < 0.2); // it walked as long as its stamina
    CHECK(stamina_of(a) <= 1e-9 && a.going);             // and stands, still on its way
    begin_turn(w);
    CHECK(std::abs(stamina_of(a) - regen) < 1e-9);       // a turn gives part of it back
    const Vector2 before = a.at;
    step(w, {});
    CHECK(a.at.distance_to(before) > 1);
  }

  // ---- abilities: aimed at places, for mana ----
  {
    const auto ability_named = [](std::string_view name) {
      for (int i = 0; i < int(abilities().size()); ++i)
        if (name == abilities()[std::size_t(i)].name) return i;
      return -1;
    };
    const int blink = ability_named("Blink"), fireball = ability_named("Fireball"), charge = ability_named("Charge"),
              gust = ability_named("Gust"), vault = ability_named("Vault");
    CHECK(blink >= 0 && fireball >= 0 && charge >= 0 && gust >= 0 && vault >= 0);
    for (int c = 0; c < int(classes().size()); ++c) CHECK(!abilities_of(c).empty());
    const Vector2 open = b.keep + Vector2{tile * 8, tile * 4};
    const auto cast = [](World& w, const Hero& h, int ability, Vector2 aim) {
      Order o;
      o.ability = ability, o.aim = aim;
      step(w, {{h.id, o}});
    };
    // Blink: there at once, within its range; once a turn; for mana.
    World w = empty_world();
    Hero& a = add_hero(w, 2, open);
    a.cooldown = a.skill_wait = 1e9;
    begin_turn(w);
    const double mana = mana_of(a);
    cast(w, a, blink, open + Vector2{tile * 20, 0});
    CHECK(std::abs(a.at.distance_to(open) - abilities()[std::size_t(blink)].range * tile) < 2);
    CHECK(std::abs(mana_of(a) - (mana - abilities()[std::size_t(blink)].mana)) < 1e-9);
    const Vector2 there = a.at;
    CHECK(!may_use(a, blink));
    cast(w, a, blink, open);
    CHECK(a.at.distance_to(there) < 1); // not twice in a turn
    for (begin_turn(w); w.turn_running;) step(w, {}); // a turn on: it may again
    begin_turn(w);
    CHECK(may_use(a, blink));
    // Not another class's.
    CHECK(!may_use(a, charge));
    // Fireball: lands after its flight, near its aim, and burns what is there.
    World f = empty_world();
    Hero& fa = add_hero(f, 2, open);
    fa.cooldown = fa.skill_wait = 1e9;
    const Vector2 target = open + Vector2{tile * 5, 0};
    Foe grunt;
    grunt.id = f.next_id++, grunt.kind = foe_kind_named("grunt"), grunt.health = grunt.most = 1000, grunt.at = target;
    f.foes = {grunt};
    cast(f, fa, fireball, target);
    CHECK(f.fireballs.size() == 1 && f.fireballs[0].lands.distance_to(target) <= fireball_scatter * tile + 1e-6);
    const Vector2 lands = f.fireballs[0].lands;
    f.foes[0].at = lands; // where it will land: the foe stands there
    for (int i = 0; i < int(fireball_flight / tick_seconds) - 2; ++i) step(f, {});
    CHECK(f.fireballs.size() == 1 && f.foes[0].health == 1000); // still flying
    for (int i = 0; i < 4; ++i) step(f, {});
    CHECK(f.fireballs.empty() && f.foes[0].health < 1000);
    // Gust: foes before it pushed away, a light one far, a heavy one hardly; one behind untouched.
    World g = empty_world();
    Hero& r = add_hero(g, 1, open);
    r.cooldown = r.skill_wait = 1e9;
    const auto foe_at = [&](World& in, std::string_view kind, Vector2 at) {
      Foe e;
      e.id = in.next_id++, e.kind = foe_kind_named(kind), e.health = e.most = 5000, e.at = at;
      in.foes.push_back(e);
      return e.id;
    };
    const int wolf = foe_at(g, "wolf", open + Vector2{tile * 2, -tile * 0.6}), ogre = foe_at(g, "ogre", open + Vector2{tile * 2.5, tile * 0.8}),
              behind = foe_at(g, "grunt", open - Vector2{tile * 2, 0});
    const Vector2 wolf0 = foe_by_id(g, wolf)->at, ogre0 = foe_by_id(g, ogre)->at, behind0 = foe_by_id(g, behind)->at;
    for (Foe& e : g.foes) e.snared = 100; // they hold still but for the wind
    cast(g, r, gust, open + Vector2{tile * 4, 0});
    for (int i = 0; i < 15; ++i) step(g, {});
    const double wolf_went = foe_by_id(g, wolf)->at.distance_to(wolf0), ogre_went = foe_by_id(g, ogre)->at.distance_to(ogre0);
    CHECK(wolf_went > tile * 2 && ogre_went < wolf_went / 5);
    CHECK(foe_by_id(g, behind)->at.distance_to(behind0) < tile * 0.3);
    // Charge: to where it was aimed, striking each foe in the way once and shoving it aside.
    World c = empty_world();
    Hero& v = add_hero(c, 0, open);
    v.cooldown = v.skill_wait = 1e9;
    const int in_way = foe_at(c, "grunt", open + Vector2{tile * 2.5, tile * 0.1});
    foe_by_id(c, in_way)->snared = 100;
    cast(c, v, charge, open + Vector2{tile * 4, 0});
    for (int i = 0; i < 30 && v.charging; ++i) step(c, {});
    CHECK(!v.charging && v.at.distance_to(open + Vector2{tile * 4, 0}) < tile * 0.6);
    CHECK(foe_by_id(c, in_way)->health < 5000 && v.charged.size() == 1);
    CHECK(std::abs(foe_by_id(c, in_way)->at.y - open.y) > tile * 0.6); // shoved aside, off its line
    // A charge across forest or water toward ground beyond it stops at the near edge, on ground.
    int wc = -1, wr = -1, beyond = 0;
    for (int r = 0; r < b.rows && wc < 0; ++r)
      for (int col = 4; col + 4 < b.cols && wc < 0; ++col)
        if (!b.walkable(col, r) && b.walkable(col - 1, r) && b.walkable(col - 2, r))
          for (int k = 1; k <= 4 && wc < 0; ++k) {
            if (!b.walkable(col + k, r)) continue;
            bool blocked = true;
            for (int m = 0; m < k; ++m) blocked = blocked && !b.walkable(col + m, r);
            if (blocked) wc = col, wr = r, beyond = k;
          }
    CHECK(wc >= 0);
    World edge = empty_world();
    Hero& ev = add_hero(edge, 0, b.middle(wc - 1, wr));
    ev.cooldown = ev.skill_wait = 1e9;
    cast(edge, ev, charge, b.middle(wc + beyond, wr));
    for (int i = 0; i < 40 && ev.charging; ++i) step(edge, {});
    CHECK(!ev.charging && ev.at.x < b.middle(wc, wr).x);
    // Vault: there, and a snare where it stood.
    World s = empty_world();
    Hero& sc = add_hero(s, 3, open);
    sc.cooldown = sc.skill_wait = 1e9;
    cast(s, sc, vault, open + Vector2{tile * 3, 0});
    CHECK(sc.at.distance_to(open + Vector2{tile * 3, 0}) < 2);
    CHECK(s.traps.size() == 1 && s.traps[0].at.distance_to(open) < 2);
    // Too little mana: nothing.
    sc.mana = 0;
    const Vector2 stood = sc.at;
    cast(s, sc, vault, open);
    CHECK(sc.at.distance_to(stood) < 2);
  }

  // ---- bodies take room: a swarm packs close, a great one is hard to move ----
  {
    World w = empty_world();
    const Vector2 open = b.keep + Vector2{tile * 8, tile * 4};
    const auto foe_at = [&](std::string_view kind, Vector2 at) {
      Foe e;
      e.id = w.next_id++, e.kind = foe_kind_named(kind), e.health = e.most = 5000, e.at = at, e.snared = 100;
      w.foes.push_back(e);
    };
    for (int i = 0; i < 12; ++i) foe_at("rat", open + Vector2{double(i % 4), double(i / 4)});
    for (int i = 0; i < 20; ++i) step(w, {});
    double widest = 0;
    for (const Foe& f : w.foes) widest = std::max(widest, f.at.distance_to(open));
    CHECK(widest > tile * 0.15 && widest < tile * 1.2); // apart, yet a dozen in about a tile
    for (std::size_t i = 0; i < w.foes.size(); ++i)
      for (std::size_t j = i + 1; j < w.foes.size(); ++j) CHECK(w.foes[i].at.distance_to(w.foes[j].at) > tile * 0.12);
    World o = empty_world();
    Foe ogre;
    ogre.id = o.next_id++, ogre.kind = foe_kind_named("ogre"), ogre.health = ogre.most = 5000, ogre.at = open, ogre.snared = 100;
    Foe grunt = ogre;
    grunt.id = o.next_id++, grunt.kind = foe_kind_named("grunt"), grunt.at = open + Vector2{tile * 0.3, 0};
    o.foes = {ogre, grunt};
    for (int i = 0; i < 20; ++i) step(o, {});
    CHECK(o.foes[0].at.distance_to(open) < tile * 0.1 && o.foes[1].at.distance_to(open) > tile * 0.7);
  }

  // ---- the view dragged by hand, and the minimap ----
  {
    const zen::Rectangle box{16, 52, 920, 568};
    Camera cam;
    cam.center = {1000, 600}, cam.zoom = 0.8;
    const Vector2 from{400, 300}, to{460, 250};
    const Vector2 held = cam.to_world(from, box);
    cam.drag(cam.center, from, to);
    CHECK(cam.to_world(to, box).distance_to(held) < 1e-9); // the ground under the hand stays under it
    const zen::Rectangle map{700, 450, 200, 120};
    const Vector2 size{1600, 960};
    CHECK(from_map({800, 510}, map, size).distance_to({800, 480}) < 1e-9);
    CHECK(from_map({700, 450}, map, size).distance_to({0, 0}) < 1e-9);
    CHECK(from_map({1200, 10}, map, size).distance_to({1600, 0}) < 1e-9); // off it: its nearest edge
  }

  // ---- late, gold and stones buy walls, archers and watch posts ----
  {
    World w = begin_world(0);
    const Board& b = board_of(0);
    w.heroes.resize(1); // one hero, held, to raise a post
    w.heroes[0].cooldown = w.heroes[0].skill_wait = 1e9;
    w.gold = 0, w.stones = 0;
    CHECK(!raise_walls(w) && !add_archer(w) && !raise_post(w, w.heroes[0])); // nothing for nothing
    CHECK(w.town.walls == 0 && w.town.archers == 0 && w.posts.empty());
    w.gold = 100000, w.stones = 100000;
    // A wall: the keep's most health and its health up, the next dearer.
    const auto first_wall = walls_cost(w);
    CHECK(raise_walls(w));
    CHECK(w.town.walls == 1 && keep_most(w) == keep_whole + wall_health && w.keep == keep_whole + wall_health);
    CHECK(w.gold == 100000 - first_wall.first && w.stones == 100000 - first_wall.second);
    CHECK(walls_cost(w).first > first_wall.first && walls_cost(w).second > first_wall.second);
    // Masons mend to the walled whole.
    w.town.tasks.resize(tasks().size(), 0);
    CHECK(assign(w, 0, -1) && assign(w, 4, 1));
    w.keep = keep_most(w) - 2;
    day_held(w);
    CHECK(w.keep == keep_most(w));
    // Archers: the keep shoots the foe nearest it within reach, a volley a while; none beyond.
    const auto first_archer = archers_cost(w);
    CHECK(add_archer(w) && add_archer(w) && w.town.archers == 2);
    CHECK(archers_cost(w).first > first_archer.first);
    w.foes.clear();
    Foe near_one, far_one;
    near_one.id = w.next_id++, near_one.kind = 2, near_one.health = near_one.most = 1e6; // a brute: fights only once struck
    near_one.at = b.keep + Vector2{tile * (archer_reach - 1), 0};
    far_one = near_one, far_one.id = w.next_id++, far_one.at = b.keep + Vector2{0, tile * (archer_reach + 3)};
    w.foes = {near_one, far_one};
    w.heroes[0].at = b.keep + Vector2{-tile * 12, 0}; // out of it
    step(w, {});
    CHECK(std::abs(w.foes[0].health - (1e6 - 2 * archer_damage)) < 1e-6 && w.foes[1].health == 1e6);
    step(w, {});
    CHECK(std::abs(w.foes[0].health - (1e6 - 2 * archer_damage)) < 1e-6); // reloading
    for (int t = 0; t < int(archer_every / tick_seconds) + 1; ++t) step(w, {});
    CHECK(w.foes[0].health < 1e6 - 2 * archer_damage - 1e-6); // and again
    far_one.snared = 100; // held where it is, so it does not walk into their reach meanwhile
    w.foes = {far_one}; // beyond their reach, alone: untouched
    for (int t = 0; t < int(3 * archer_every / tick_seconds); ++t) step(w, {});
    CHECK(w.foes.size() == 1 && w.foes[0].health == 1e6);
    // A watch post where a hero stands: it sees about it; another may not stand close by; a foe
    // come to it burns it.
    w.foes.clear();
    const Vector2 out_there = b.middle(20, 6);
    w.heroes[0].at = out_there;
    const int gold = w.gold, first_post = post_cost(w);
    CHECK(raise_post(w, w.heroes[0]) && w.posts.size() == 1 && w.gold == gold - first_post && post_cost(w) > first_post);
    CHECK(!raise_post(w, w.heroes[0]));
    w.heroes[0].at = b.keep;
    CHECK(in_sight(eyes_of(w), out_there + Vector2{tile * (post_sight - 1), 0}));
    CHECK(!in_sight(eyes_of(w), out_there + Vector2{tile * (post_sight + 1), 0}) ||
          in_sight({{b.keep, keep_sight}}, out_there + Vector2{tile * (post_sight + 1), 0}));
    Foe burner = near_one;
    burner.id = w.next_id++, burner.at = out_there + Vector2{tile * 0.3, 0};
    w.foes = {burner};
    step(w, {});
    CHECK(w.posts.empty() && !w.log.empty() && w.log.back().find("watch post") != std::string::npos);
  }

  // ---- a camp cleared pays the town a bounty, and more when it has come back ----
  {
    World w = begin_world(0);
    const auto& camps = maps()[0].camps;
    const int c = 0;
    CHECK(!camps[c].base() && camp_gold(camps[c]) > 0);
    w.heroes[0].at = camp_middle(w, c) + Vector2{tile, 0};
    const int gold = w.gold;
    for (Foe& f : w.foes)
      if (f.camp == c) hurt(w, f, 1e9, w.heroes[0].id);
    step(w, {});
    CHECK(camp_cleared(w, c) && w.gold == gold + camp_gold(camps[c]));
  }

  // ---- bold play rewarded: a great camp's legendary, once; deeds, and the feats they open ----
  {
    const auto& camps = maps()[0].camps;
    int barrow = -1, grunts = -1, horde = -1;
    for (int c = 0; c < int(camps.size()); ++c) {
      const std::string_view n = camps[std::size_t(c)].name;
      if (n == "Troll's barrow") barrow = c;
      if (n == "Grunt camp" && grunts < 0) grunts = c;
      if (n == "The Horde's warcamp") horde = c;
    }
    CHECK(barrow >= 0 && grunts >= 0 && horde >= 0);
    for (const ItemKind& k : item_kinds())
      if (k.legendary) CHECK(k.gold == 0 && k.ore == 0);
    for (const Feat& f : feats()) CHECK(living::parse_effects(f.does).has_value());
    World w = begin_world(0);
    Hero& v = w.heroes[0];
    const int id = v.id;
    const auto clear = [&](int c) {
      hero_by_id(w, id)->at = camp_middle(w, c) + Vector2{tile, 0};
      for (Foe& f : w.foes)
        if (f.camp == c) hurt(w, f, 1e9, id);
      step(w, {});
    };
    clear(grunts); // a small camp: no legendary, no deed
    CHECK(w.vault.empty() && hero_by_id(w, id)->deeds.empty());
    clear(barrow); // a troll fell: a giant; a great camp: its legendary
    CHECK(w.vault.size() == 1 && w.vault[0].item == item_named("Troll's heart"));
    const auto& deeds = hero_by_id(w, id)->deeds;
    CHECK(std::ranges::find(deeds, int(Deed::giant)) != deeds.end() && std::ranges::find(deeds, int(Deed::lair)) != deeds.end());
    CHECK(std::ranges::find(deeds, int(Deed::base)) == deeds.end());
    // Come back and cleared again: nothing more found.
    w.keep = 1e9; // it stands, whatever comes, so the turns go on
    for (int t = 0; t < camp_return_turns + 1; ++t)
      for (begin_turn(w); w.turn_running;) step(w, {});
    CHECK(!camp_cleared(w, barrow));
    clear(barrow);
    CHECK(camp_cleared(w, barrow) && w.vault.size() == 1);
    // Taken from the vault: carried, and what it replaced goes in.
    Hero& h = *hero_by_id(w, id);
    equip(h, item_named("Fang charm"));
    const double regen = numbers_of(h).regen;
    CHECK(!take_from_vault(w, h, 1));
    CHECK(take_from_vault(w, h, 0));
    CHECK(h.items[std::size_t(owned_in(h, Slot::charm))].item == item_named("Troll's heart") && numbers_of(h).regen > regen + 3);
    CHECK(w.vault.size() == 1 && w.vault[0].item == item_named("Fang charm"));
    w.gold = 10000, w.town.ore = 1000, w.town.timber = 1000, w.stones = 10000; // a smithy standing, and plenty
    CHECK(raise(w, smithy_building));
    while (hasten(w, smithy_building)) {}
    CHECK(stands(w, smithy_building) && forge_item(w, h, item_named("Mail")));
    CHECK(!forge_item(w, h, item_named("Warlord's cleaver"))); // never made
    // A feat: its deed done and points enough; once.
    int giants = -1, due = -1;
    for (int f = 0; f < int(feats().size()); ++f) {
      if (feats()[std::size_t(f)].deed == Deed::giant) giants = f;
      if (feats()[std::size_t(f)].deed == Deed::base) due = f;
    }
    h.points = 10;
    const double damage = numbers_of(h).attack.damage;
    CHECK(!learn_feat(h, due)); // no base broken
    CHECK(learn_feat(h, giants) && h.points == 10 - feats()[std::size_t(giants)].cost);
    CHECK(numbers_of(h).attack.damage > damage * 1.2);
    CHECK(!learn_feat(h, giants));
    h.points = 1;
    did(h, Deed::base);
    CHECK(!learn_feat(h, due)); // points too few
    // A base broken: its own legendary; one found already gives the next not found.
    World x = begin_world(0);
    x.vault.push_back({item_named("Warlord's cleaver"), {}});
    x.heroes[0].at = camp_middle(x, horde) + Vector2{tile * 2, 0};
    for (Foe& f : x.foes)
      if (f.camp == horde) hurt(x, f, 1e9, x.heroes[0].id);
    step(x, {});
    CHECK(camp_cleared(x, horde) && x.vault.size() == 2 && item_kinds()[std::size_t(x.vault[1].item)].legendary &&
          x.vault[1].item != item_named("Warlord's cleaver"));
    CHECK(std::ranges::find(x.heroes[0].deeds, int(Deed::base)) != x.heroes[0].deeds.end());
  }

  // ---- a raid's turns to the keep: what its first takes to get there, from anywhere ----
  {
    World w = begin_world(0);
    const Board& b = board_of(0);
    w.heroes.clear(); // nothing in its way
    w.keep = 1e9;
    const auto play = [](World& at) {
      begin_turn(at);
      while (at.turn_running) step(at, {});
    };
    for (int t = 0; t < 60 && w.raids.empty(); ++t) play(w);
    CHECK(!w.raids.empty());
    if (!w.raids.empty()) {
      const int raid = w.raids[0].id;
      const int said = raid_turns_to_keep(w, w.raids[0]);
      CHECK(said >= 2);
      // Its way starts from its foe with the least way left, not from its middle.
      const Vector2 front = raid_route(w, w.raids[0]).front();
      for (const Foe& f : w.foes)
        if (f.raid == raid) CHECK(route_to_keep(w, f.at).size() + 1 >= route_to_keep(w, front).size());
      int took = 0;
      const auto arrived = [&] {
        return std::ranges::any_of(w.foes, [&](const Foe& f) { return f.raid == raid && (f.sieging || f.at.distance_to(b.keep) < tile * 2); });
      };
      while (!arrived() && took < 40) play(w), ++took;
      CHECK(took >= said - 1 && took <= said + 1);
    }
    // From ground no foot stands on (a raid seen in a river), the way still runs to the keep.
    for (int r = 0; r < b.rows; ++r)
      for (int c = 0; c < b.cols; ++c)
        if (!b.walkable(c, r) && b.at(c, r) != 'K') {
          const auto route = route_to_keep(w, b.middle(c, r));
          bool near_ground = false;
          for (int dr = -4; dr <= 4; ++dr)
            for (int dc = -4; dc <= 4; ++dc) near_ground |= b.inside(c + dc, r + dr) && b.to_keep[std::size_t(b.index(c + dc, r + dr))] >= 0;
          if (near_ground) CHECK(route.back().distance_to(b.keep) < tile * 1.5);
        }
  }

  // ---- bases: they grow every turn, raid in their time, and a raid takes turns to arrive ----
  {
    World w = begin_world(0);
    const auto& camps = maps()[0].camps;
    int horde = -1;
    for (int c = 0; c < int(camps.size()); ++c)
      if (camps[std::size_t(c)].base() && horde < 0) horde = c;
    CHECK(horde >= 0);
    const Camp& base = camps[std::size_t(horde)];
    for (Hero& h : w.heroes) h.cooldown = h.skill_wait = 1e9; // the heroes hold still and strike nothing
    const auto play_turn = [](World& at) {
      begin_turn(at);
      const Orders hold = [&] {
        Orders o;
        for (const Hero& h : at.heroes) o.push_back({h.id, Order{true, h.at, false}});
        return o;
      }();
      while (at.turn_running) step(at, hold);
    };
    w.keep = 1e9;
    for (int t = 1; t < base.first_raid; ++t) play_turn(w);
    CHECK(w.raids.empty());
    CHECK(camp_state(w, horde).strength == base.first_raid - 1);
    for (const Foe& f : w.foes) // its garrison has grown with it, as its raids will be
      if (f.camp == horde) CHECK(f.most > foe_kinds()[std::size_t(f.kind)].health * std::pow(garrison_growth, base.first_raid - 1) - 1e-6);
    play_turn(w);
    CHECK(w.raids.size() == 1 && w.raids[0].base == horde && w.raids[0].count > 0);
    if (w.raids.empty()) return std::printf("realm: no raid came; %d failed\n", failures), 1;
    const int raid = w.raids[0].id;
    const auto raiders = [&](const World& at) {
      std::vector<Vector2> out;
      for (const Foe& f : at.foes)
        if (f.raid == raid) out.push_back(f.at);
      return out;
    };
    CHECK(int(raiders(w).size()) == w.raids[0].count);
    for (const Vector2 at : raiders(w)) CHECK(at.distance_to(camp_middle(w, horde)) < tile * 5); // they set out from it
    for (const Foe& f : w.foes)
      if (f.raid == raid) CHECK(f.might > 1 && f.most > foe_kinds()[std::size_t(f.kind)].health); // a grown base's raiders are stronger
    // Its route runs to the keep, and the turns it says are about what it takes.
    const auto route = raid_route(w, w.raids[0]);
    CHECK(route.size() > 5 && route.back().distance_to(b.keep) < tile * 1.5);
    const int eta = raid_turns_to_keep(w, w.raids[0]);
    CHECK(eta >= 2);
    // A turn on they are nearer the keep, but each only so far as its pace in one turn.
    const World before = w;
    play_turn(w);
    const auto then = raiders(w);
    CHECK(!then.empty());
    double nearest = 1e18;
    for (const Foe& f : w.foes)
      if (f.raid == raid) {
        const Foe* was = nullptr;
        for (const Foe& g : before.foes)
          if (g.id == f.id) was = &g;
        CHECK(was && f.at.distance_to(was->at) <= foe_kinds()[std::size_t(f.kind)].pace * turn_seconds * tile + 1);
        nearest = std::min(nearest, f.at.distance_to(b.keep));
      }
    CHECK(nearest > tile * 4); // not there yet: a raid takes turns to arrive
    // The same world played the same way raids the same.
    World again = begin_world(0);
    for (Hero& h : again.heroes) h.cooldown = h.skill_wait = 1e9;
    again.keep = 1e9;
    for (int t = 0; t < w.turn; ++t) play_turn(again);
    CHECK(same(w, again));
    // A base broken raids no more, grows no more; every base broken frees the realm.
    CHECK(!realm_won(w));
    w.heroes[0].at = camp_middle(w, horde) + Vector2{tile * 2, 0};
    for (Foe& f : w.foes)
      if (f.camp == horde) hurt(w, f, 1e9, w.heroes[0].id);
    step(w, {});
    CHECK(camp_cleared(w, horde));
    const int strength = camp_state(w, horde).strength, broke = w.turn;
    w.keep = 1e9; // it stands, whatever comes, so the turns go on
    for (int t = 0; t < base.raid_every + 1; ++t) play_turn(w);
    CHECK(w.turn == broke + base.raid_every + 1);
    CHECK(camp_state(w, horde).strength == strength && camp_cleared(w, horde));
    CHECK(std::ranges::none_of(w.raids, [&](const Raid& r) { return r.base == horde && r.left_on > broke; }));
    for (int c = 0; c < int(camps.size()); ++c)
      if (camps[std::size_t(c)].base())
        for (Foe& f : w.foes)
          if (f.camp == c) hurt(w, f, 1e9, w.heroes[0].id);
    step(w, {});
    CHECK(realm_won(w));
  }

  // ---- the skills menu's web: every stage and node of a class, apart, and how each stands ----
  {
    const zen::Rectangle box{0, 0, 900, 540};
    for (int cls = 0; cls < int(classes().size()); ++cls) {
      const Web web = skill_web(cls, box);
      int stage_count = 0, node_count = 0;
      for (int s = 0; s < int(stages().size()); ++s)
        if (stages()[std::size_t(s)].cls == cls) ++stage_count, node_count += int(tree_of(s).nodes.size());
      CHECK(int(web.bubbles.size()) == stage_count + node_count);
      for (std::size_t i = 0; i < web.bubbles.size(); ++i) {
        const Bubble& a = web.bubbles[i];
        CHECK(box.contains(a.at));
        for (std::size_t j = i + 1; j < web.bubbles.size(); ++j)
          CHECK(a.at.distance_to(web.bubbles[j].at) >= a.radius + web.bubbles[j].radius); // none on another
      }
      CHECK(bubble_at(web, web.bubbles[3].at) == 3);
    }
    World w = empty_world();
    Hero& v = add_hero(w, 0, open);
    const Web web = skill_web(0, box);
    const auto find = [&](std::string_view id, bool node) {
      for (const Bubble& bb : web.bubbles)
        if (node ? bb.node == id : (bb.node.empty() && stages()[std::size_t(bb.stage)].id == id)) return bb;
      return Bubble{};
    };
    CHECK(standing_of(v, find("vanguard", false)) == Standing::taken);
    CHECK(standing_of(v, find("knight", false)) == Standing::ahead);
    CHECK(standing_of(v, find("v_might", true)) == Standing::waiting); // no points
    v.points = 1;
    CHECK(standing_of(v, find("v_might", true)) == Standing::open);
    CHECK(standing_of(v, find("v_whirl", true)) == Standing::waiting); // after Might
    v.level = 5;
    CHECK(standing_of(v, find("knight", false)) == Standing::open);
    learn(v, "v_might"), evolve(v, stage_named("berserker"));
    CHECK(standing_of(v, find("v_might", true)) == Standing::taken);
    CHECK(standing_of(v, find("v_arm", true)) == Standing::beyond);  // left behind
    CHECK(standing_of(v, find("knight", false)) == Standing::beyond);
    CHECK(standing_of(v, find("reaver", false)) == Standing::ahead);
    CHECK(standing_of(v, find("pa_mend", true)) == Standing::beyond);
  }

  // ---- the Scout: poisoned darts, traps that snare, hard to see ----
  {
    World w = empty_world();
    Hero& sc = add_hero(w, 3, open);
    CHECK(std::string_view(classes()[3].name) == "Scout");
    Foe& f = add_foe(w, "grunt", open + Vector2{tile * 2, 0});
    const int foe = f.id;
    attack(w, w.heroes[0], numbers_of(w.heroes[0]).attack, f.at, f.id);
    w.heroes[0].cooldown = w.heroes[0].skill_wait = 1e9;
    const Orders hold{{sc.id, Order{true, open, false}}};
    for (int i = 0; i < 15; ++i) step(w, hold); // the dart lands
    const double struck = foe_by_id(w, foe)->health;
    CHECK(foe_by_id(w, foe)->poisoned > 0);
    for (int i = 0; i < 30; ++i) step(w, hold);
    CHECK(foe_by_id(w, foe)->health < struck - 2); // the poison burns on
    // A trap: laid, armed, springs on the first foe to step in: snared, hurt, spent.
    World t = empty_world();
    Hero& trapper = add_hero(t, 3, open);
    attack(t, t.heroes[0], numbers_of(t.heroes[0]).skill, open, 0);
    CHECK(t.traps.size() == 1);
    t.heroes[0].at = t.heroes[0].post = open + Vector2{0, tile * 6}; // away from it
    t.heroes[0].cooldown = t.heroes[0].skill_wait = 1e9;
    (void)trapper;
    Foe& runner = add_foe(t, "runner", open + Vector2{-tile * 1.5, 0});
    runner.health = runner.most = 1000;
    const int rid = runner.id;
    Vector2 caught_at;
    bool caught = false;
    for (int i = 0; i < 60 && !caught; ++i) {
      step(t, {{t.heroes[0].id, Order{true, t.heroes[0].at, false}}});
      if (const Foe* r = foe_by_id(t, rid); r && r->snared > 0) caught = true, caught_at = r->at;
    }
    CHECK(caught && t.traps.empty() && foe_by_id(t, rid)->health < 1000);
    for (int i = 0; i < 30; ++i) step(t, {{t.heroes[0].id, Order{true, t.heroes[0].at, false}}});
    CHECK(foe_by_id(t, rid)->at.distance_to(caught_at) < 1); // held where it stepped in
    // Hard to see: a grunt sees a Vanguard two tiles off, a Scout only at arm's length.
    const auto sees = [&](int cls, double tiles) {
      World v = empty_world();
      Hero& h = add_hero(v, cls, open);
      h.cooldown = h.skill_wait = 1e9;
      add_foe(v, "grunt", open + Vector2{tile * tiles, 0});
      step(v, {{h.id, Order{true, open, false}}});
      return v.foes[0].prey != 0;
    };
    CHECK(sees(0, 2) && !sees(3, 2) && sees(3, 1));
    // Its line: a Trickster lays two traps.
    World e = empty_world();
    Hero& tr = add_hero(e, 3, open);
    tr.level = 5;
    CHECK(evolutions(tr).size() == 2 && evolve(tr, stage_named("trickster")));
    attack(e, e.heroes[0], numbers_of(e.heroes[0]).skill, open, 0);
    CHECK(e.traps.size() == 2);
  }

  // ---- what is known: ground explored, foes last seen, raids spotted ----
  {
    World w = begin_world(0);
    const auto k = b.cell(b.keep);
    CHECK(k && explored(w, k->first, k->second) && !explored(w, 0, 0)); // the keep's ground, not the far corner
    CHECK(int(classes().size()) == 4 && w.heroes.size() == 4);          // the Scout among the first heroes
    // A foe seen, then out of sight: where it was is kept, when it was seen.
    World s = empty_world();
    Hero& h = add_hero(s, 0, open);
    h.cooldown = h.skill_wait = 1e9;
    Foe& f = add_foe(s, "runner", open + Vector2{tile * 3, 0});
    const int id = f.id;
    step(s, {{h.id, Order{true, open, false}}});
    CHECK(std::ranges::any_of(s.sightings, [&](const Sighting& x) { return x.foe == id; }));
    foe_by_id(s, id)->at = open + Vector2{tile * 30, 0};  // gone far off, unseen
    hero_by_id(s, h.id)->at = open + Vector2{0, tile * 3}; // and the hero moved, the spot still in sight
    step(s, {{h.id, Order{true, hero_by_id(s, h.id)->at, false}}});
    CHECK(std::ranges::none_of(s.sightings, [&](const Sighting& x) { return x.foe == id; })); // seen not there: forgotten
    // A raid unseen is not spotted; seen, it is.
    World r = begin_world(0);
    for (Hero& each : r.heroes) each.cooldown = each.skill_wait = 1e9;
    for (int t = 0; t < 3; ++t) {
      begin_turn(r);
      Orders hold;
      for (const Hero& each : r.heroes) hold.push_back({each.id, Order{true, each.at, false}});
      while (r.turn_running) step(r, hold);
    }
    CHECK(!r.raids.empty() && r.raids[0].seen_on < 0);
    const Vector2 there = raid_middle(r, r.raids[0]);
    hero_by_id(r, r.heroes[3].id)->at = there + Vector2{tile * 3, 0};
    step(r, {});
    CHECK(r.raids[0].seen_on == r.turn);
  }

  // ---- heroes leave the keep: a planned hero holds where it was left; explorers; assaults ----
  {
    const auto play_turn = [](World& at) {
      begin_turn(at);
      while (at.turn_running) step(at, {});
    };
    // Planned out to the east, it is still there a turn later (it does not walk back).
    World w = begin_world(0);
    w.foes.clear();
    World started = w;
    begin_turn(started);
    PlanState state;
    Planner plan(state);
    plan.begin(started);
    const int scout = started.heroes[3].id;
    const Vector2 there = b.keep + Vector2{tile * 12, 0};
    plan.route({scout}, there, false);
    w = plan.finish();
    const Vector2 left = hero_by_id(w, scout)->at;
    CHECK(left.distance_to(b.keep) > tile * 8);
    play_turn(w);
    CHECK(hero_by_id(w, scout)->at.distance_to(left) < tile * 1.5);
    // An explorer goes to see: far more ground known after a few turns, and far from the keep.
    // (A quiet realm: every camp and base cleared, so only the going is tried.)
    const auto quiet = [] {
      World q = begin_world(0);
      q.foes.clear();
      for (CampState& cs : q.camps) cs.cleared_on = 0, cs.times = 1;
      return q;
    };
    World e = quiet();
    auto known = [](const World& at) { return std::ranges::count(at.explored, std::uint8_t(1)); };
    const auto before = known(e);
    explore(e, {e.heroes[3].id});
    for (int t = 0; t < 6; ++t) play_turn(e);
    CHECK(known(e) > before + 300);
    CHECK(e.heroes[3].at.distance_to(b.keep) > tile * 10);
    CHECK(e.heroes[0].at.distance_to(b.keep) < tile * 4); // the others held
    // A group explores together.
    World g = quiet();
    make_group(g, {g.heroes[0].id, g.heroes[1].id}, 2);
    explore(g, {g.heroes[0].id, g.heroes[1].id});
    for (int t = 0; t < 4; ++t) play_turn(g);
    CHECK(g.heroes[0].at.distance_to(b.keep) > tile * 8 && g.heroes[0].at.distance_to(g.heroes[1].at) < tile * 3);
    // An assault on the nearest camp clears it, and the heroes then hold there.
    World a = begin_world(0);
    for (Foe& f : a.foes)
      if (f.camp != 0) f.health = 0;
    step(a, {}); // (the other camps' foes gone, but for the first)
    CHECK(camp_at(a, camp_middle(a, 0) + Vector2{tile * 0.5, 0}) == 0 && camp_at(a, b.keep) < 0);
    assault(a, {a.heroes[0].id, a.heroes[1].id}, 0);
    for (int t = 0; t < 8 && !camp_cleared(a, 0); ++t) play_turn(a);
    CHECK(camp_cleared(a, 0));
    play_turn(a);
    CHECK(a.heroes[0].stance == hold_stance && a.heroes[0].at.distance_to(camp_middle(a, 0)) < tile * 3);
  }

  // ---- sites: found, stepped into, each kind doing what it says ----
  {
    const auto site_named = [](std::string_view name) {
      const auto& all = maps()[0].sites;
      for (int i = 0; i < int(all.size()); ++i)
        if (name == all[std::size_t(i)].name) return i;
      return -1;
    };
    const auto at_site = [&](World& w, int s) { // a hero brought to it, held there
      Hero& h = add_hero(w, 0, site_middle(w, s));
      h.cooldown = h.skill_wait = 1e9;
      step(w, {{h.id, Order{true, h.at, false}}});
      return h.id;
    };
    for (int i = 0; i < int(maps()[0].sites.size()); ++i) {
      const Site& site = maps()[0].sites[std::size_t(i)];
      CHECK(b.walkable(site.col, site.row));
      if (*site.item) CHECK(item_named(site.item) >= 0);
      if (site.kind == SiteKind::shrine) CHECK(site.blessings[0] && living::parse_effects(std::string_view(site.blessings[1]).substr(std::string_view(site.blessings[1]).find(':') + 1)).has_value());
    }
    // A cache: its goods, once.
    World c = empty_world();
    const int cart = site_named("An overturned cart");
    const int gold = c.gold;
    at_site(c, cart);
    CHECK(c.gold == gold + 30 && site_state(c, cart).stage == site_done && !c.log.empty());
    step(c, {});
    CHECK(c.gold == gold + 30);
    // A wanderer joins.
    World wd = empty_world();
    at_site(wd, site_named("A wanderer's fire"));
    CHECK(wd.heroes.size() == 2);
    // A shrine: its hero chooses, and keeps what it chose.
    World sh = empty_world();
    const int oak = site_named("Shrine of the Oak");
    const int blessed = at_site(sh, oak);
    CHECK(sh.choosing == oak);
    const double before = numbers_of(*hero_by_id(sh, blessed)).health;
    CHECK(choose_blessing(sh, 0) && sh.choosing < 0 && !choose_blessing(sh, 1));
    CHECK(numbers_of(*hero_by_id(sh, blessed)).health > before * 1.15 && site_state(sh, oak).stage == site_done);
    // A quest: a camp to clear by a day, rewarded when cleared in time; past its day, it lapses.
    World q = begin_world(0);
    for (Hero& h : q.heroes) h.cooldown = h.skill_wait = 1e9;
    const int hut = site_named("The hermit's hut");
    const int asker = at_site(q, hut);
    CHECK(q.quests.size() == 1 && !camp_cleared(q, q.quests[0].camp));
    const int qgold = q.gold;
    hero_by_id(q, asker)->at = camp_middle(q, q.quests[0].camp);
    for (Foe& f : q.foes)
      if (f.camp == q.quests[0].camp) hurt(q, f, 1e9, asker);
    step(q, {});
    CHECK(q.quests[0].done && q.gold >= qgold + 60);
    World late = begin_world(0);
    at_site(late, site_named("A woodsman's lodge"));
    CHECK(late.quests.size() == 1);
    const int lgold = late.gold;
    late.turn = late.quests[0].until + 1;
    step(late, {});
    CHECK(late.quests[0].done && late.gold == lgold);
    // A dungeon: its rooms one after another, then the chest.
    World d = empty_world();
    const int crypt = site_named("The sunken crypt");
    const int delver = at_site(d, crypt);
    CHECK(room_count(crypt, 0) == 3 && site_state(d, crypt).stage == site_under_way);
    for (int room = 0; room < 3; ++room) {
      CHECK(site_state(d, crypt).room == room);
      CHECK(std::ranges::count_if(d.foes, [&](const Foe& f) { return f.site == crypt; }) > 0);
      for (Foe& f : d.foes)
        if (f.site == crypt) hurt(d, f, 1e9, delver);
      step(d, {});
    }
    CHECK(site_state(d, crypt).stage == site_done && owned_in(*hero_by_id(d, delver), Slot::charm) >= 0);
    // Its depth's legendary, in the vault; and the deed, to every hero there.
    CHECK(d.vault.size() == 1 && d.vault[0].item == item_named("Delver's lamp"));
    CHECK(std::ranges::find(hero_by_id(d, delver)->deeds, int(Deed::delve)) != hero_by_id(d, delver)->deeds.end());
    // Passing by, exploring, does not begin a dungeon; sent there, it does.
    World pass = empty_world();
    Hero& by = add_hero(pass, 3, site_middle(pass, crypt));
    by.stance = explore_stance, by.post = open;
    by.cooldown = by.skill_wait = 1e9;
    step(pass, {{by.id, Order{true, by.at, false}}});
    CHECK(site_state(pass, crypt).stage == site_waiting);
    // A challenge: too slow, it is gone with nothing; quick, its reward.
    World ch = empty_world();
    const int ring = site_named("The ring of trials");
    const int idle = at_site(ch, ring);
    const int stones = ch.stones;
    for (int i = 0; i < int(maps()[0].sites[std::size_t(ring)].seconds / tick_seconds) + 5; ++i)
      step(ch, {{idle, Order{true, hero_by_id(ch, idle)->at, false}}});
    CHECK(site_state(ch, ring).stage == site_done && ch.stones == stones);
    CHECK(std::ranges::none_of(ch.foes, [&](const Foe& f) { return f.site == ring; }));
    World quick = empty_world();
    const int duel = site_named("The duelists' circle");
    const int duelist = at_site(quick, duel);
    for (Foe& f : quick.foes)
      if (f.site == duel) hurt(quick, f, 1e9, duelist);
    step(quick, {});
    CHECK(site_state(quick, duel).stage == site_done && quick.stones >= maps()[0].sites[std::size_t(duel)].stones);
  }

  if (failures) return std::printf("realm: %d failed\n", failures), 1;
  std::printf("realm: all passed\n");
  return 0;
}
