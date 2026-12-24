#pragma once

// A deterministic world wound back and played again (a tool-assisted run, a planned battle): a
// state moved on one tick at a time by a step that reads whatever inputs it was given for that
// tick; snapshots kept every so many ticks; any tick's state found again from the nearest
// snapshot at or before it. When inputs change from a tick on, what was worked out after it is
// forgotten. One actor's inputs are a `Track`, which can be set: then it refuses change.
//
//     living::Track<Order> hero;                     // what the player did, a tick each
//     living::Timeline<World> wave(start, [&](World& w, int tick) { step(w, hero.at(tick)); });
//     hero.put(120, Order{...}); wave.changed_from(120); // played again from tick 120
//     const World& then = wave.at(90);                // wound back
//
// Header only, on the standard library alone; the step must give the same state for the same
// state and inputs, or what is found again will not be what was played.

#include <cstddef>
#include <functional>
#include <iterator>
#include <map>
#include <utility>
#include <vector>

namespace living {

/// One actor's inputs, a tick each from tick 0, and whether its part is set.
template <class Input> class Track {
public:
  explicit Track(Input rest = {}) : _rest(std::move(rest)) {}
  /// The input for a tick: the one put for it, else the resting one (doing nothing).
  const Input& at(int tick) const {
    return tick >= 0 && tick < int(_inputs.size()) ? _inputs[std::size_t(tick)] : _rest;
  }
  /// Puts the input for a tick, and forgets those after it, which are played again from here.
  /// Ticks skipped over rest. Refused (false) once the track is set.
  bool put(int tick, Input in) {
    if (_set || tick < 0) return false;
    _inputs.resize(std::size_t(tick), _rest);
    _inputs.push_back(std::move(in));
    return true;
  }
  /// Forgets the inputs from a tick on. Refused once set.
  bool cut(int tick) {
    if (_set) return false;
    if (tick >= 0 && tick < int(_inputs.size())) _inputs.resize(std::size_t(tick));
    return true;
  }
  /// Sets the track: from now on it is played as it is, and cannot be changed.
  void set() { _set = true; }
  bool is_set() const { return _set; }
  /// The ticks it has inputs for.
  int length() const { return int(_inputs.size()); }
  const std::vector<Input>& inputs() const { return _inputs; }

private:
  std::vector<Input> _inputs;
  Input _rest;
  bool _set = false;
};

/// A state at every tick, found by stepping from snapshots.
template <class State> class Timeline {
public:
  /// Moves a state on from `tick` to `tick + 1`.
  using Step = std::function<void(State&, int tick)>;

  Timeline(State start, Step step, int every = 30)
      : _step(std::move(step)), _every(every > 0 ? every : 1), _now(start) {
    _kept.emplace(0, std::move(start));
  }

  /// The state at a tick (0 or later): from the state worked out last or from a snapshot, whichever
  /// is the nearest at or before it; snapshots kept on the way.
  const State& at(int tick) {
    if (tick < 0) tick = 0;
    const auto from = std::prev(_kept.upper_bound(tick));
    if (tick < _now_tick || from->first > _now_tick) _now = from->second, _now_tick = from->first;
    while (_now_tick < tick) {
      _step(_now, _now_tick);
      ++_now_tick;
      if (_now_tick % _every == 0) _kept.insert_or_assign(_now_tick, _now);
    }
    return _now;
  }

  /// Inputs from `tick` on have changed: what was worked out after it is forgotten. The state at
  /// `tick` itself stands, since a step reads a tick's inputs to go past it.
  void changed_from(int tick) {
    if (tick < 0) tick = 0;
    _kept.erase(_kept.upper_bound(tick), _kept.end());
    if (_now_tick > tick) {
      const auto from = std::prev(_kept.upper_bound(tick));
      _now = from->second, _now_tick = from->first;
    }
  }

  /// The tick worked out last.
  int now() const { return _now_tick; }
  /// How many snapshots are kept.
  std::size_t snapshots() const { return _kept.size(); }

private:
  Step _step;
  int _every;
  std::map<int, State> _kept;
  State _now;
  int _now_tick = 0;
};

} // namespace living
