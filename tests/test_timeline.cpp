// Cases for core/timeline: a world wound back and played again finds what was played; changed
// inputs are played from where they change; a set track refuses change.
#include "timeline.hpp"

#include <cstdio>

using namespace living;

static int failures = 0;
#define CHECK(x)                                                                                                       \
  do {                                                                                                                 \
    if (!(x)) std::printf("FAILED line %d: %s\n", __LINE__, #x), ++failures;                                           \
  } while (0)

struct World {
  long sum = 0;   // what the inputs have added up to
  long mixed = 7; // a value that depends on the order of everything before it
  int steps = 0;
};

int main() {
  // ---- tracks ----
  {
    Track<int> t(0);
    CHECK(t.at(5) == 0);
    CHECK(t.put(3, 9));
    CHECK(t.length() == 4 && t.at(0) == 0 && t.at(3) == 9 && t.at(4) == 0); // skipped ticks rest
    CHECK(t.put(1, 5));
    CHECK(t.length() == 2 && t.at(1) == 5 && t.at(3) == 0); // what came after is forgotten
    CHECK(t.cut(1) && t.length() == 1);
    t.set();
    CHECK(t.is_set());
    CHECK(!t.put(0, 1) && !t.cut(0)); // a set track refuses change
    CHECK(t.at(0) == 0);
  }

  // ---- a timeline ----
  {
    Track<int> input(0);
    for (int i = 0; i < 200; ++i) input.put(i, (i * 37) % 11);
    int stepped = 0;
    Timeline<World> line(World{}, [&](World& w, int tick) {
      ++stepped;
      w.sum += input.at(tick);
      w.mixed = (w.mixed * 31 + input.at(tick)) % 1000003;
      ++w.steps;
    }, 25);
    // Played straight through, the same as a plain loop.
    World plain;
    for (int i = 0; i < 150; ++i) plain.sum += input.at(i), plain.mixed = (plain.mixed * 31 + input.at(i)) % 1000003;
    const World at150 = line.at(150);
    CHECK(at150.sum == plain.sum && at150.mixed == plain.mixed && at150.steps == 150);
    CHECK(line.snapshots() == 7); // 0, 25, ... 150
    // Wound back: found again from the snapshot before it, not from the start.
    stepped = 0;
    const World at60 = line.at(60);
    CHECK(at60.steps == 60);
    CHECK(stepped == 10); // from 50
    World plain60;
    for (int i = 0; i < 60; ++i) plain60.mixed = (plain60.mixed * 31 + input.at(i)) % 1000003;
    CHECK(at60.mixed == plain60.mixed);
    // Forward again from there, to the same as before.
    CHECK(line.at(150).mixed == at150.mixed);
    // Back, and then on past snapshots that still stand: from the last of those, and not all the way again.
    int played = 0;
    living::Timeline<World> counted(World{}, [&](World& w, int tick) { ++played, w.sum += input.at(tick); }, 30);
    counted.at(150), counted.at(5), played = 0;
    CHECK(counted.at(149).sum + input.at(149) == at150.sum && played == 29);
    // An input changed at 100: played from there; before it, nothing changes.
    input.put(100, 1000);
    line.changed_from(100);
    CHECK(line.now() <= 100);
    const World after = line.at(150);
    CHECK(after.sum != at150.sum);
    World plain2;
    for (int i = 0; i < 150; ++i) plain2.sum += input.at(i);
    CHECK(after.sum == plain2.sum); // (put also cut what came after 100: those rest)
    CHECK(line.at(99).sum == World{}.sum + [&] { long s = 0; for (int i = 0; i < 99; ++i) s += input.at(i); return s; }());
    // A change at the start forgets all but the start.
    line.changed_from(0);
    CHECK(line.snapshots() == 1 && line.now() == 0);
    CHECK(line.at(0).steps == 0);
  }

  if (failures) return std::printf("timeline: %d failed\n", failures), 1;
  std::printf("timeline: all passed\n");
  return 0;
}
