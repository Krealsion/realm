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

ZEN_TEST("whoever begins is told what to do next, for three turns, and never again") {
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
  ZEN_CHECK(p.sees("Draw a box round your heroes"));
  for (int turn = 2; turn <= 3; ++turn) {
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
