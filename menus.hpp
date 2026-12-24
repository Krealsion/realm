#pragma once

// The menus that open over the view, one at a time: the skills as a web of bubbles (`web`),
// and the hero sheet (its numbers, its three slots, and the smithy).

#include "world.hpp"

#include <zengine/ui/component.hpp>

#include <functional>
#include <string>
#include <vector>

namespace zen {
class Input;
}

namespace realm {

/// The chosen hero's class drawn as a web: every stage and node, how each stands for it, what the
/// mouse rests on said at the foot. A click on an open bubble learns it or evolves into it.
class SkillWeb : public zen::Component {
public:
  SkillWeb(const zen::Input* input, std::function<Hero*()> hero, std::function<bool()> may_grow);

protected:
  void draw(zen::Graphics& g) override;
  void on_press(zen::Vector2 at) override;

private:
  const zen::Input* _input;
  std::function<Hero*()> _hero;
  std::function<bool()> _may_grow;
  zen::Rectangle web_box() const;
};

/// A picture drawn by a function, which takes a press too: the map menu's map.
class Picture : public zen::Component {
public:
  Picture(std::function<void(zen::Graphics&, zen::Rectangle)> draw, std::function<void(zen::Vector2)> press)
      : _draw(std::move(draw)), _press(std::move(press)) {
    on_click([] {});
  }

protected:
  void draw(zen::Graphics& g) override {
    if (_draw) _draw(g, box());
  }
  void on_press(zen::Vector2 at) override {
    if (_press) _press(at);
  }

private:
  std::function<void(zen::Graphics&, zen::Rectangle)> _draw;
  std::function<void(zen::Vector2)> _press;
};

/// The pictures the menu bar draws, each from a few shapes.
enum class Icon { speed, play, hold, commit, town, map, skills, hero, help, explore, stay, post };

/// One button of the menu bar: its picture, its word, its key, and what a press does. One that
/// `holds` acts for as long as it is held (`IconBar::held`) rather than once.
struct BarItem {
  Icon icon = Icon::play;
  std::function<std::string()> word;
  std::string key;
  std::function<void()> press;
  std::function<bool()> lit = [] { return false; };   ///< drawn as on (an open menu, a playing turn)
  std::function<bool()> shown = [] { return true; };
  bool holds = false;
};

/// A bar of buttons with pictures, the word under each and its key in a corner; the mouse over
/// one lights it.
class IconBar : public zen::Component {
public:
  IconBar(const zen::Input* input, std::vector<BarItem> items);
  /// Whether an item that holds is held down now.
  bool held(int item) const;
  /// The width the bar wants for its items shown.
  static constexpr double item_width = 74, item_height = 58, gap = 6;

protected:
  void draw(zen::Graphics& g) override;
  void on_press(zen::Vector2 at) override;

private:
  std::vector<zen::Rectangle> places() const;
  const zen::Input* _input;
  std::vector<BarItem> _items;
  int _pressed = -1;
};

/// Draws an icon in a box.
void draw_icon(zen::Graphics& g, Icon icon, zen::Rectangle box, zen::Color c);

} // namespace realm
