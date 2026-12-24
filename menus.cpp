#include "menus.hpp"

#include "content.hpp"
#include "draw.hpp"
#include "growth.hpp"
#include "web.hpp"

#include <zengine/graphics.hpp>
#include <zengine/input.hpp>

#include <format>

namespace realm {

using zen::Color;

namespace {

Color shade(Standing s, Color own) {
  switch (s) {
    case Standing::taken: return own;
    case Standing::open: return Color::hex(0xfff060);
    case Standing::waiting: return Color::hex(0xa8b0b8);
    case Standing::ahead: return Color::hex(0x6a7480);
    case Standing::beyond: return Color::hex(0x3a4048);
  }
  return own;
}

/// What a bubble is, in words: for the foot of the menu.
std::string telling(const Hero& h, const Bubble& b) {
  const Stage& st = stages()[std::size_t(b.stage)];
  if (b.node.empty()) {
    std::string out = std::format("{}: {}", st.name, *st.says ? st.says : classes()[std::size_t(st.cls)].says);
    if (parent_of(b.stage) >= 0) out += std::format(". At level {}: {}", st.level, st.does);
    if (standing_of(h, b) == Standing::open) out += ". Click to become it.";
    return out;
  }
  const living::Node* n = tree_of(b.stage).find(b.node);
  if (!n) return {};
  std::string out = std::format("{} ({} point{}): {}. {}", n->name, n->cost, n->cost == 1 ? "" : "s", n->says, living::to_text(n->does));
  if (!n->after.empty()) out += ". After " + n->after.front();
  switch (standing_of(h, b)) {
    case Standing::open: out += ". Click to learn it."; break;
    case Standing::beyond: out += ". Not on its line."; break;
    case Standing::ahead: out += std::format(". Once it is a {}.", st.name); break;
    default: break;
  }
  return out;
}

} // namespace

SkillWeb::SkillWeb(const zen::Input* input, std::function<Hero*()> hero, std::function<bool()> may_grow)
    : _input(input), _hero(std::move(hero)), _may_grow(std::move(may_grow)) {
  on_click([] {}); // it takes the mouse: presses come to on_press
}

zen::Rectangle SkillWeb::web_box() const {
  const zen::Rectangle b = box();
  return {b.x + 10, b.y + 34, b.width - 20, b.height - 90};
}

void SkillWeb::draw(zen::Graphics& g) {
  Hero* h = _hero ? _hero() : nullptr;
  if (!h) return;
  const zen::Rectangle b = box();
  const Web web = skill_web(h->cls, web_box());
  const Color own = class_color(h->cls);
  g.draw_text(std::format("{}, level {}: {} point{} to spend{}", stages()[std::size_t(stage_of(*h))].name, h->level, h->points,
                          h->points == 1 ? "" : "s", _may_grow() ? "" : " (between turns)"),
              {b.x + 12, b.y + 8}, 16, Color::hex(0xffffff));
  for (const auto& [from, to] : web.joins) {
    const Standing s = standing_of(*h, web.bubbles[std::size_t(to)]);
    g.draw_line(web.bubbles[std::size_t(from)].at, web.bubbles[std::size_t(to)].at, shade(s, own).faded(s == Standing::beyond ? 0.4 : 0.7),
                s == Standing::taken ? 3 : 1.5);
  }
  const int under = _input ? bubble_at(web, _input->mouse()) : -1;
  for (int i = 0; i < int(web.bubbles.size()); ++i) {
    const Bubble& bb = web.bubbles[std::size_t(i)];
    const Standing s = standing_of(*h, bb);
    const Color c = shade(s, own);
    const bool full = s == Standing::taken;
    g.fill_circle(bb.at, bb.radius, full ? c : Color::hex(0x1a2028), c);
    if (s == Standing::open) g.draw_circle(bb.at, bb.radius + 4, c.faded(0.6), 2);
    if (i == under) g.draw_circle(bb.at, bb.radius + 2, Color::hex(0xffffff), 2);
    const bool stage = bb.node.empty();
    const char* name = stage ? stages()[std::size_t(bb.stage)].name : "";
    std::string label = name;
    if (!stage)
      if (const living::Node* n = tree_of(bb.stage).find(bb.node)) label = n->name;
    const Color words = s == Standing::beyond ? Color::hex(0x6a7078) : Color::hex(0xe8ecf0);
    if (stage) g.draw_text(label, bb.at + Vector2{0, bb.radius + 3}, 13, words, zen::Align::Center);
    else g.draw_text(label, bb.at + Vector2{bb.radius + 4, -7}, 11, words);
  }
  if (under >= 0)
    g.draw_text(telling(*h, web.bubbles[std::size_t(under)]), {b.x + 12, b.y + b.height - 46}, 13, Color::hex(0xfff0c0));
  else
    g.draw_text("Full: learned or become. Lit: can be taken now. Grey: this stage, not yet. Dim: ahead, or off its line.",
                {b.x + 12, b.y + b.height - 46}, 12, Color::hex(0xa0a8b0));
}

void SkillWeb::on_press(zen::Vector2 at) {
  Hero* h = _hero ? _hero() : nullptr;
  if (!h || !_may_grow()) return;
  const Web web = skill_web(h->cls, web_box());
  const int i = bubble_at(web, at);
  if (i < 0) return;
  const Bubble& bb = web.bubbles[std::size_t(i)];
  if (standing_of(*h, bb) != Standing::open) return;
  if (bb.node.empty()) {
    if (evolve(*h, bb.stage)) h->health = numbers_of(*h).health;
  } else {
    learn(*h, bb.node);
  }
}

} // namespace realm

namespace realm {

IconBar::IconBar(const zen::Input* input, std::vector<BarItem> items) : _input(input), _items(std::move(items)) {
  on_click([] {}); // presses come to on_press
}

std::vector<zen::Rectangle> IconBar::places() const {
  std::vector<zen::Rectangle> out(_items.size());
  const zen::Rectangle b = box();
  double x = b.x;
  for (std::size_t i = 0; i < _items.size(); ++i) {
    if (!_items[i].shown()) continue;
    out[i] = {x, b.y, item_width, item_height};
    x += item_width + gap;
  }
  return out;
}

bool IconBar::held(int item) const { return item == _pressed && _input && _input->held(zen::Mouse::Left); }

void IconBar::on_press(zen::Vector2 at) {
  const auto at_places = places();
  for (int i = 0; i < int(_items.size()); ++i)
    if (_items[std::size_t(i)].shown() && at_places[std::size_t(i)].contains(at)) {
      _pressed = i;
      if (!_items[std::size_t(i)].holds && _items[std::size_t(i)].press) _items[std::size_t(i)].press();
      return;
    }
}

void IconBar::draw(zen::Graphics& g) {
  if (_pressed >= 0 && !(_input && _input->held(zen::Mouse::Left))) _pressed = -1;
  const auto at_places = places();
  const zen::Vector2 mouse = _input ? _input->mouse() : zen::Vector2{-1, -1};
  for (std::size_t i = 0; i < _items.size(); ++i) {
    const BarItem& it = _items[i];
    if (!it.shown()) continue;
    const zen::Rectangle r = at_places[i];
    const bool over = r.contains(mouse), on = it.lit(), down = int(i) == _pressed;
    g.fill_rectangle(r, Color::hex(down ? 0x4a5a40 : on ? 0x3a4a34 : over ? 0x2e3a2e : 0x222a24), 8);
    g.draw_rectangle(r, Color::hex(on ? 0xfff060 : over ? 0x90a090 : 0x46524a), on ? 2 : 1, 8);
    const Color c = Color::hex(on ? 0xfff060 : 0xe0e8d8);
    draw_icon(g, it.icon, {r.x + r.width / 2 - 13, r.y + 6, 26, 26}, c);
    g.draw_text(it.word ? it.word() : std::string(), {r.x + r.width / 2, r.y + 36}, 12, c, zen::Align::Center);
    if (!it.key.empty()) g.draw_text(it.key, {r.x + r.width - 5, r.y + 2}, 9, Color::hex(0x90a090), zen::Align::End);
  }
}

void draw_icon(zen::Graphics& g, Icon icon, zen::Rectangle b, zen::Color c) {
  using zen::Vector2;
  const double x = b.x, y = b.y, w = b.width, h = b.height;
  const auto at = [&](double fx, double fy) { return Vector2{x + fx * w, y + fy * h}; };
  switch (icon) {
    case Icon::play: g.fill_shape({at(0.25, 0.15), at(0.85, 0.5), at(0.25, 0.85)}, c); break;
    case Icon::hold:
      g.fill_rectangle({x + w * 0.22, y + h * 0.15, w * 0.2, h * 0.7}, c, 2);
      g.fill_rectangle({x + w * 0.58, y + h * 0.15, w * 0.2, h * 0.7}, c, 2);
      break;
    case Icon::speed:
      g.fill_shape({at(0.1, 0.2), at(0.5, 0.5), at(0.1, 0.8)}, c);
      g.fill_shape({at(0.5, 0.2), at(0.9, 0.5), at(0.5, 0.8)}, c);
      break;
    case Icon::commit: // an hourglass
      g.fill_shape({at(0.2, 0.1), at(0.8, 0.1), at(0.5, 0.5)}, c);
      g.fill_shape({at(0.5, 0.5), at(0.8, 0.9), at(0.2, 0.9)}, c.faded(0.6));
      g.draw_line(at(0.15, 0.08), at(0.85, 0.08), c, 2), g.draw_line(at(0.15, 0.92), at(0.85, 0.92), c, 2);
      break;
    case Icon::town: // a house
      g.fill_shape({at(0.1, 0.5), at(0.5, 0.12), at(0.9, 0.5)}, c);
      g.fill_rectangle({x + w * 0.2, y + h * 0.5, w * 0.6, h * 0.4}, c);
      g.fill_rectangle({x + w * 0.43, y + h * 0.62, w * 0.14, h * 0.28}, Color::hex(0x222a24));
      break;
    case Icon::map: // a folded map
      g.fill_shape({at(0.08, 0.2), at(0.36, 0.1), at(0.36, 0.8), at(0.08, 0.9)}, c);
      g.fill_shape({at(0.36, 0.1), at(0.64, 0.2), at(0.64, 0.9), at(0.36, 0.8)}, c.faded(0.6));
      g.fill_shape({at(0.64, 0.2), at(0.92, 0.1), at(0.92, 0.8), at(0.64, 0.9)}, c);
      break;
    case Icon::skills: // bubbles joined
      g.draw_line(at(0.25, 0.7), at(0.5, 0.3), c, 2), g.draw_line(at(0.5, 0.3), at(0.78, 0.65), c, 2);
      g.fill_circle(at(0.25, 0.7), w * 0.14, c), g.fill_circle(at(0.5, 0.3), w * 0.16, c), g.fill_circle(at(0.78, 0.65), w * 0.12, c);
      break;
    case Icon::hero: // a shield
      g.fill_shape({at(0.2, 0.12), at(0.8, 0.12), at(0.8, 0.5), at(0.5, 0.9), at(0.2, 0.5)}, c);
      break;
    case Icon::help:
      g.draw_circle(at(0.5, 0.5), w * 0.42, c, 2);
      g.draw_text("?", at(0.5, 0.18), h * 0.6, c, zen::Align::Center);
      break;
    case Icon::explore: // an eye
      g.fill_oval({x + w * 0.08, y + h * 0.28, w * 0.84, h * 0.44}, c);
      g.fill_circle(at(0.5, 0.5), w * 0.14, Color::hex(0x222a24));
      break;
    case Icon::stay: // a flag
      g.draw_line(at(0.3, 0.1), at(0.3, 0.9), c, 2);
      g.fill_shape({at(0.32, 0.12), at(0.85, 0.28), at(0.32, 0.45)}, c);
      break;
    case Icon::post: // a tower
      g.fill_rectangle({x + w * 0.35, y + h * 0.3, w * 0.3, h * 0.6}, c);
      g.fill_rectangle({x + w * 0.22, y + h * 0.12, w * 0.56, h * 0.2}, c);
      break;
  }
}

} // namespace realm
