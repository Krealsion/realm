// The realm played without a window: a turn played again in parts, as a box has it, comes to what it does at once.
#include <zengine.hpp>

#include <zengine/rehearsal.hpp>

#include <timeline.hpp>
#include <tree.hpp>

#include <algorithm>
#include <cmath>
#include <format>
#include <map>
#include <optional>

// The cases below look at how far it has come.
#define private public
#include "../realm.cpp"
#undef private

namespace {
using realm::Realm;

struct Play : zen::Rehearsal<Realm> {
  /// With `most` of work an update; nothing: as much as it takes.
  explicit Play(std::uint64_t most = ~0ull) {
    Realm::most_an_update = most;
    step(2);
  }
  Realm& realm() { return *state<Realm>(); }
  /// Updates until the turn is played as far as it is to be shown; how many that took.
  int settled() {
    int n = 0;
    for (; (realm().behind || !realm().given.empty()) && n < 5000; ++n) step(1);
    return n;
  }
  zen::Vector2 on_screen(zen::Vector2 world) { return realm().camera.to_screen(world, Realm::view_box()); }
  void choose(int hero) { // by its place in the list
    realm().picked = {realm().shown().heroes[std::size_t(hero)].id};
  }
  void send(zen::Vector2 tiles, bool then = false) { // from the keep
    if (then) hold(zen::Key::LeftShift);
    realm().given.push_back({.heroes = realm().picked, .to = realm::board_of(0).keep + tiles * realm::tile, .then = then});
    step(1);
    if (then) release(zen::Key::LeftShift);
  }
  void commit(double seconds) {
    hold(zen::Key::C);
    run(seconds);
    release(zen::Key::C);
    step(1);
  }
  std::string whole(const realm::World& w) { return zen::Keeper::save(w).to_bytes(); }
  std::string turn() { return zen::Keeper::save(realm().plan).to_bytes() + whole(realm().shown()); }
};

/// A turn planned and committed a hero at a time, with every way there is of changing it; the turn as it stands after each.
std::vector<std::string> a_turn(Play& p, int* most_behind = nullptr) {
  std::vector<std::string> out;
  const auto look = [&] {
    const int n = p.settled();
    if (most_behind) *most_behind = std::max(*most_behind, n);
    out.push_back(p.turn());
  };
  p.choose(0);
  realm::send(p.realm().world, p.realm().picked, realm::board_of(0).keep + zen::Vector2{8, 3} * realm::tile);
  p.commit(20), look();
  p.choose(1), p.send({-6, 5}), look();
  p.commit(9), look();
  p.send({-9, 1}, true), look();          // a place after the one it goes to
  p.choose(3), p.commit(14), look();
  p.realm().picked = {p.realm().shown().heroes[3].id, p.realm().shown().heroes[1].id, p.realm().shown().heroes[2].id};
  p.press(zen::Key::Z), look();           // three hold where they are, each at its own second
  p.choose(2), p.press(zen::Key::Q);
  p.click(p.on_screen(p.realm().shown().heroes[2].at + zen::Vector2{150, 60})), look(); // a blink
  p.commit(3), look();
  return out;
}
} // namespace

ZEN_TEST("a turn committed a hero at a time comes to the same in parts as at once, and new code finds it again") {
  Play at_once;
  const std::vector<std::string> all = a_turn(at_once);
  ZEN_CHECK_SAME(at_once.trouble(), "");
  int behind = 0;
  Play in_parts(2'000'000); // a few ticks an update
  const std::vector<std::string> parts = a_turn(in_parts, &behind);
  ZEN_CHECK(behind > 20); // it did take many
  ZEN_CHECK_SAME(parts.size(), all.size());
  for (std::size_t i = 0; i < std::min(all.size(), parts.size()); ++i)
    if (parts[i] != all[i]) zen::testing::failed(__FILE__, __LINE__, std::format("the turn is another after step {}", i + 1));
  in_parts.reload();
  in_parts.step(1);
  ZEN_CHECK(in_parts.settled() > 20);
  ZEN_CHECK(in_parts.turn() == all.back());
  // Played out, both come to the same realm.
  at_once.press(zen::Key::Space), at_once.run(26);
  in_parts.press(zen::Key::Space), in_parts.settled(), in_parts.run(26);
  for (int n = 0; n < 3000 && in_parts.realm().playing; ++n) in_parts.step(1);
  ZEN_CHECK(!at_once.realm().plan.active && !in_parts.realm().plan.active);
  ZEN_CHECK(at_once.whole(at_once.realm().world) == in_parts.whole(in_parts.realm().world));
}

ZEN_TEST("while a turn is played again, what was shown last stays, and the play waits") {
  Play p(2'000'000);
  p.choose(0), p.commit(24.5), p.settled();
  ZEN_CHECK(p.sees("Committed to 24 of 24 s"));
  p.choose(1), p.commit(2);
  ZEN_CHECK(p.realm().behind);
  const int tick = p.realm().shown().tick; // as far as the second hero has come
  for (int n = 0; p.realm().behind && n < 5000; ++n) {
    ZEN_CHECK_SAME(p.realm().shown().tick, tick);
    p.step(1);
  }
  ZEN_CHECK(p.realm().shown().tick > tick + 500); // and then the present
  // New code in a turn that all are committed in: played out at once, it goes on from there, and not before it is there.
  for (const realm::Hero& h : p.realm().shown().heroes) p.realm().picked.push_back(h.id);
  p.commit(12), p.settled();
  p.reload();
  p.press(zen::Key::Space);
  const double from = p.realm().play_at;
  ZEN_CHECK(p.realm().behind && from >= 300);
  for (int n = 0; p.realm().behind && n < 5000; ++n) {
    ZEN_CHECK_SAME(p.realm().play_at, from);
    p.step(1);
  }
  p.step(2);
  ZEN_CHECK(p.realm().playing && p.realm().play_at > from);
  ZEN_CHECK_SAME(p.trouble(), "");
}

ZEN_TEST("whoever begins is told what to do next, for four turns, and never again") {
  Play p;
  ZEN_CHECK(p.sees("Click the brown one, the Scout"));
  p.choose(3);
  p.step(1);
  ZEN_CHECK(p.sees("Right-click on the edge of the dark"));
  p.press(zen::Key::X);
  p.step(2);
  ZEN_CHECK(p.sees("Hold C, and it goes"));
  p.commit(1);
  ZEN_CHECK(p.sees("Space plays the turn to its end"));
  p.press(zen::Key::Space);
  p.step(2);
  ZEN_CHECK(p.sees("A turn is 24 seconds"));
  p.run(30);
  ZEN_CHECK_SAME(p.realm().world.turn, 1);
  ZEN_CHECK(p.sees("let two go, and two stay with the keep"));
  for (int turn = 2; turn <= 4; ++turn) {
    ZEN_CHECK(turn == 2 || p.sees(turn == 3 ? "its road is drawn in red" : "T is the town"));
    p.press(zen::Key::Space);
    p.run(30);
    ZEN_CHECK_SAME(p.realm().world.turn, turn);
  }
  ZEN_CHECK(p.realm().knows && !p.sees("F1 has all the rest"));
  p.realm().world = realm::begin_world(0); // a new realm
  p.step(2);
  ZEN_CHECK(!p.sees("Click the brown one"));
  ZEN_CHECK_SAME(p.trouble(), "");
}

/// Where a word stands over the edge of what it stands on, or a button over the edge of its panel: a line for each.
std::string over_the_edge(const Play& p) {
  std::string out;
  std::vector<const zen::Mark*> fills;
  const auto under = [&](zen::Rectangle r, const zen::Mark* itself) { // the smallest one that its left end lies on
    const zen::Mark* best = nullptr;
    const zen::Vector2 at{r.x + 1, r.center().y};
    for (const zen::Mark* f : fills)
      if (f != itself && f->covers().contains(at) && f->covers().width > r.width * 0.5 && (!itself || f->covers().height > r.height + 1) &&
          (!best || f->covers().width * f->covers().height < best->covers().width * best->covers().height))
        best = f;
    return best;
  };
  const auto over = [&](const zen::Mark& m, const zen::Mark* on, const std::string& what) {
    if (!on) return;
    const zen::Rectangle r = m.covers(), b = on->covers();
    if (r.right() > b.right() + 0.5 || r.bottom() > b.bottom() + 0.5) out += std::format("  {} by {:.0f}, {:.0f}\n", what, r.right() - b.right(), r.bottom() - b.bottom());
  };
  std::string last;
  for (const zen::Mark& m : p.marks()) {
    if (m.clip && *m.clip == Realm::view_box()) continue; // what is drawn in the view ends at its edge
    if (m.clip) { // in a list that is scrolled: down it may go on, but not across
      if (m.covers().right() > m.clip->right() + 0.5) out += std::format("  \"{}\" in a list by {:.0f}\n", m.text, m.covers().right() - m.clip->right());
      continue;
    }
    if (m.kind == zen::Mark::Kind::Fill && m.color.alpha > 100 && m.covers().width > 20) {
      over(m, under(m.covers(), &m), std::format("a box at {:.0f}, {:.0f}", m.covers().x, m.covers().y));
      fills.push_back(&m);
    } else if (m.kind == zen::Mark::Kind::Text) {
      over(m, under(m.covers(), nullptr), "\"" + m.text + "\"");
    }
  }
  return out;
}

ZEN_TEST("every word stays in its panel, also late in a realm, when the numbers are long") {
  Play p;
  realm::World& w = p.realm().world;
  w.gold = 128450, w.stones = 94210, w.town.timber = 21400, w.town.ore = 18350, w.town.workers = 64, w.town.walls = 38, w.town.archers = 41;
  w.turn = 1284, w.keep = realm::keep_most(w);
  for (int n = 0; n < 34; ++n) w.posts.push_back({{100.0 * n, 100}});
  while (w.heroes.size() < 10) w.heroes.push_back(w.heroes[w.heroes.size() % 4]), w.heroes.back().id = w.next_id++;
  for (std::size_t i = 0; i < w.heroes.size(); ++i) {
    realm::Hero& h = w.heroes[i];
    h.level = 24, h.points = 13, h.exp = 1234;
    for (int s = 0; s < int(realm::stages().size()); ++s) // the longest name of its class
      if (realm::stages()[std::size_t(s)].cls == h.cls && std::string(realm::stages()[std::size_t(s)].name).size() > std::string(realm::stages()[std::size_t(realm::stage_of(h))].name).size()) h.stage = s;
    for (int f = 0; f < int(realm::feats().size()); ++f) h.feats.push_back(f), h.deeds.push_back(f);
    for (int k = 0; k < int(realm::item_kinds().size()); ++k)
      if (realm::item_kinds()[std::size_t(k)].legendary && realm::owned_in(h, realm::item_kinds()[std::size_t(k)].slot) < 0) h.items.push_back({k, {0, 1, 2}});
    h.health = realm::numbers_of(h).health;
  }
  for (int k = 0; k < int(realm::item_kinds().size()); ++k) if (realm::item_kinds()[std::size_t(k)].legendary) w.vault.push_back({k, {0, 1, 2}});
  for (int g = 1; g <= 3; ++g) w.parties.push_back({g, w.heroes[0].at, {w.heroes[0].id, w.heroes[1].id, w.heroes[2].id, w.heroes[3].id}});
  std::string found;
  const auto look = [&](const std::string& what) {
    p.step(3);
    if (const std::string o = over_the_edge(p); !o.empty()) found += what + ":\n" + o;
  };
  look("nobody chosen");
  for (int h = 0; h < 4; ++h) {
    p.realm().menu = Realm::no_menu;
    p.choose(h);
    look(std::format("hero {}", h));
    for (const int menu : {Realm::hero_menu, Realm::skills_menu}) p.realm().menu = menu, look(std::format("hero {}, menu {}", h, menu));
  }
  p.realm().picked.clear();
  for (const int menu : {Realm::town_menu, Realm::map_menu, Realm::help_menu}) p.realm().menu = menu, look(std::format("menu {}", menu));
  ZEN_CHECK_SAME(found, "");
}
