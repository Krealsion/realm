#include "draw.hpp"

#include "content.hpp"
#include "growth.hpp"
#include "sites.hpp"
#include "sim.hpp"

#include <algorithm>
#include <cmath>
#include <format>

namespace realm {

using zen::Color;
using zen::Graphics;
using zen::Rectangle;

namespace {

bool has(const std::vector<int>& ids, int id) { return std::ranges::find(ids, id) != ids.end(); }

/// Screen pixels as world units at this zoom: words and marks that stay one size on the screen.
double px(const Look& look) { return 1 / look.camera.zoom; }


void draw_camps(Graphics& g, const Look& look) {
  const World& w = *look.world;
  const bool far = look.camera.scale() == Scale::far;
  const double p = px(look);
  const auto& camps = maps()[std::size_t(w.map)].camps;
  for (int c = 0; c < int(camps.size()); ++c) {
    const Vector2 m = camp_middle(w, c);
    if (!explored(w, camps[std::size_t(c)].col, camps[std::size_t(c)].row)) continue; // not found yet
    const bool done = camp_cleared(w, c);
    if (camps[std::size_t(c)].base()) {
      // A base: a dark fort, its strength, and when it raids next.
      const double s = far ? 20 * p : tile * 0.9;
      const Color fort = Color::hex(done ? 0x4a4a4a : 0x5a1a1a);
      g.fill_rectangle({m.x - s, m.y - s * 0.8, s * 2, s * 1.6}, fort, Color::hex(0x1a0a0a), 4 * p);
      for (int i = 0; i < 3; ++i) g.fill_rectangle({m.x - s + i * s * 0.8, m.y - s * 1.1, s * 0.4, s * 0.35}, fort);
      // What is known of it: as it is while watched, else as it was last seen.
      const CampState cs = camp_state(w, c);
      const bool watched = in_sight(look.eyes, m);
      const int next = std::max(0, cs.seen_next_raid - w.turn);
      std::string says = std::format("{}\nstrength {} · raids in {} turn{}", camps[std::size_t(c)].name, cs.seen_strength, next,
                                     next == 1 ? "" : "s");
      if (!watched) says += std::format("\n(as seen {} turn{} ago)", w.turn - cs.seen_on, w.turn - cs.seen_on == 1 ? "" : "s");
      if (done) says = std::format("{}: broken", camps[std::size_t(c)].name);
      g.draw_text(says, {m.x, m.y + s + 4 * p}, 13 * p, Color::hex(done ? 0xa0a0a0 : 0xff9080), zen::Align::Center);
      continue;
    }
    const int times = camp_state(w, c).times;
    const double f = done ? 0.35 : 1;
    const double s = far ? 14 * p : tile * 0.45; // a tent: a screen-sized icon when far
    g.fill_shape({{m.x, m.y - s * 1.1}, {m.x + s, m.y + s * 0.65}, {m.x - s, m.y + s * 0.65}},
                 Color::hex(times && !done ? 0xa83a2a : 0x8a5a3a).faded(f));
    int foes = 0;
    for (const Foe& foe : w.foes) foes += foe.camp == c;
    std::string name = camps[std::size_t(c)].name;
    if (done) name += std::format(" (back in {})", camp_returns_in(w, c));
    else if (times) name += std::format(", back x{}", times);
    if (!done && look.camera.scale() != Scale::close) name += std::format(" · {}", foes);
    g.draw_text(name, {m.x, m.y + s * 0.9}, 13 * p, Color::hex(0xffe0c0).faded(f), zen::Align::Center);
  }
}

/// The sites found: an icon each by its kind, its name, and what it is doing; faded once done.
void draw_sites(Graphics& g, const Look& look) {
  const World& w = *look.world;
  const double p = px(look);
  const double s = look.camera.scale() == Scale::far ? 11 * p : tile * 0.4;
  const auto& sites = maps()[std::size_t(w.map)].sites;
  for (int i = 0; i < int(sites.size()); ++i) {
    if (!site_found(w, i)) continue;
    const Site& site = sites[std::size_t(i)];
    const SiteState st = site_state(w, i);
    const double f = st.stage == site_done ? 0.3 : 1;
    const Vector2 m = site_middle(w, i);
    switch (site.kind) {
      case SiteKind::cache: g.fill_rectangle({m.x - s, m.y - s * 0.6, s * 2, s * 1.2}, Color::hex(0xc89a40).faded(f), Color::hex(0x5a4010).faded(f), 3 * p); break;
      case SiteKind::wanderer: g.fill_circle(m, s * 0.8, Color::hex(0xe0d0b0).faded(f), Color::hex(0x806040).faded(f)); break;
      case SiteKind::shrine:
        g.fill_shape({{m.x, m.y - s * 1.2}, {m.x + s, m.y}, {m.x, m.y + s * 1.2}, {m.x - s, m.y}}, Color::hex(0xf0f0ff).faded(f));
        break;
      case SiteKind::quest:
        g.fill_shape({{m.x, m.y - s * 1.2}, {m.x + s, m.y - s * 0.2}, {m.x + s, m.y + s}, {m.x - s, m.y + s}, {m.x - s, m.y - s * 0.2}},
                     Color::hex(0x9a7a50).faded(f));
        break;
      case SiteKind::dungeon:
        g.fill_rectangle({m.x - s, m.y - s, s * 2, s * 2}, Color::hex(0x3a3440).faded(f), Color::hex(0x101018).faded(f), 3 * p);
        g.fill_circle({m.x, m.y + s * 0.2}, s * 0.55, Color::hex(0x000000).faded(f));
        break;
      case SiteKind::challenge:
        g.draw_circle(m, s * 1.1, Color::hex(0xff9060).faded(f), 3 * p);
        g.draw_line(m - Vector2{s * 0.7, s * 0.7}, m + Vector2{s * 0.7, s * 0.7}, Color::hex(0xff9060).faded(f), 3 * p);
        g.draw_line(m - Vector2{s * 0.7, -s * 0.7}, m + Vector2{s * 0.7, -s * 0.7}, Color::hex(0xff9060).faded(f), 3 * p);
        break;
    }
    std::string says = site.name;
    if (st.stage == site_under_way && site.kind == SiteKind::dungeon) says += std::format(": room {} of {}", st.room + 1, room_count(i, w.map));
    if (st.stage == site_under_way && site.kind == SiteKind::challenge)
      says += std::format(": {:.0f} s", std::max(0.0, (st.ends_tick - w.tick) * tick_seconds));
    if (st.stage == site_under_way && site.kind == SiteKind::shrine) says += ": a choice waits";
    g.draw_text(says, m + Vector2{0, s * 1.3}, 12 * p, Color::hex(0xf0e8d0).faded(f), zen::Align::Center);
  }
}

void draw_marks(Graphics& g, const World& w) {
  for (const Mark& m : w.marks) {
    const double t = std::min(1.0, m.left * 5);
    if (m.kind == swing_mark) {
      const int pieces = std::max(3, int(m.arc * 6));
      std::vector<Vector2> fan{m.at};
      for (int i = 0; i <= pieces; ++i) {
        const double a = m.angle - m.arc / 2 + m.arc * i / pieces;
        fan.push_back(m.at + Vector2{std::cos(a), std::sin(a)} * m.reach);
      }
      g.fill_shape(fan, Color::hex(0xe8e8f0).faded(0.25 * t));
    } else if (m.kind == ray_mark) {
      g.draw_line(m.at, m.to, Color::hex(0xc090ff).faded(0.4 * t), 8);
      g.draw_line(m.at, m.to, Color::hex(0xf0e0ff).faded(t), 2);
    } else if (m.kind == blink_mark) {
      g.draw_line(m.at, m.to, Color::hex(0xc090ff).faded(0.3 * t), 3);
      g.draw_circle(m.at, tile * 0.4 * (1.6 - t), Color::hex(0xc090ff).faded(t), 2);
      g.draw_circle(m.to, tile * 0.4 * (0.6 + t), Color::hex(0xf0e0ff).faded(t), 2);
    } else if (m.kind == gust_mark) {
      for (int i = -2; i <= 2; ++i) {
        const double a = m.angle + i * 0.15;
        g.draw_line(m.at, m.at + Vector2{std::cos(a), std::sin(a)} * (m.reach * (1.2 - t * 0.5)), Color::hex(0xd8f0ff).faded(0.5 * t), 2);
      }
    } else if (m.kind == blast_mark) {
      g.fill_circle(m.at, m.reach * (1.2 - t * 0.3), Color::hex(0xffa040).faded(0.45 * t));
    } else {
      g.draw_circle(m.at, tile * 0.6 * (1.5 - t), Color::hex(0xff6060).faded(t), 2);
    }
  }
  // Fireballs in flight: where each will land, and the ball on its way there.
  for (const Fireball& fb : w.fireballs) {
    const double flight = fireball_flight / tick_seconds, left = std::clamp((fb.lands_tick - w.tick) / flight, 0.0, 1.0);
    g.draw_circle(fb.lands, fb.radius * tile, Color::hex(0xff7030).faded(0.7), 2);
    g.fill_circle(fb.lands, fb.radius * tile, Color::hex(0xff7030).faded(0.12));
    const Vector2 at = fb.lands + (fb.from - fb.lands) * left - Vector2{0, std::sin((1 - left) * 3.1416) * tile * 1.5};
    g.fill_circle(at, tile * 0.22, Color::hex(0xffd060), Color::hex(0xff5020));
  }
  // Twin beams: their two arms, curving apart.
  for (const Twin& tw : w.twins)
    for (const Hero& h : w.heroes)
      if (h.id == tw.owner)
        for (int side = -1; side <= 1; side += 2) {
          Vector2 last = h.at;
          for (double s = 0.25; s <= tw.reach; s += 0.25) {
            const double a = tw.angle + side * tw.curl * s;
            const Vector2 p = h.at + Vector2{std::cos(a), std::sin(a)} * (s * tile);
            g.draw_line(last, p, Color::hex(0xb070ff).faded(0.35), 9);
            g.draw_line(last, p, Color::hex(0xf0d8ff), 3);
            last = p;
          }
        }
  // Grenades: in the air on an arc, then lying with their fuse burning down.
  for (const Grenade& gr : w.grenades) {
    const double f = std::min(1.0, gr.flown / gr.flight);
    const Vector2 at = gr.from + (gr.to - gr.from) * f - Vector2{0, std::sin(f * 3.14159) * tile * 1.2};
    g.fill_circle(at, 6, Color::hex(0x404040), Color::hex(0x202020));
    if (f >= 1) g.draw_circle(gr.to, gr.radius * tile * std::min(1.0, gr.fuse), Color::hex(0xffa040).faded(0.5), 2);
  }
  for (const Bolt& bo : w.bolts) g.fill_circle(bo.at, 3.5, bo.at_hero ? Color::hex(0xff9080) : Color::hex(0xf0f0c0));
}

/// Each raid: the way it will walk to the keep, and, from the middle scale out, one badge with how
/// many it is and how many turns it needs.
void draw_raids(Graphics& g, const Look& look) {
  const World& w = *look.world;
  const double p = px(look);
  for (const Raid& r : w.raids) {
    if (r.seen_on < 0) continue; // not spotted: a surprise
    // Where it is known to be: the middle of where its foes were last seen.
    Vector2 known;
    std::vector<Vector2> seen;
    for (const Sighting& s : w.sightings)
      if (s.raid == r.id) known += s.at, seen.push_back(s.at);
    const int count = int(seen.size());
    if (!count) continue;
    known = known * (1.0 / count);
    // The way, and the turns, from the first of them to arrive; the badge where most of them are.
    const auto route = route_to_keep(w, first_to_keep(w, seen));
    for (std::size_t i = 1; i < route.size(); i += 1)
      if (i % 2) g.draw_line(route[i - 1], route[i], Color::hex(0xff5040).faded(0.55), 3 * p); // dashed, a tile a dash
    const Vector2 m = known;
    const int turns = turns_along(route, raid_pace(w, r));
    std::string says = std::format("raid of {} · {} turn{} to the keep", count, turns, turns == 1 ? "" : "s");
    if (r.seen_on < w.turn) says += std::format(" (seen {} ago)", w.turn - r.seen_on);
    if (look.camera.scale() == Scale::close) {
      g.draw_text(says, m - Vector2{0, tile * 1.2}, 13 * p, Color::hex(0xff9080), zen::Align::Center);
      continue;
    }
    g.fill_circle(m, 15 * p, Color::hex(0x3a1010), Color::hex(0xff5040));
    g.draw_text(std::format("{}", count), m - Vector2{0, 8 * p}, 14 * p, Color::hex(0xffd0c0), zen::Align::Center);
    g.draw_text(says, m + Vector2{0, 17 * p}, 12 * p, Color::hex(0xff9080), zen::Align::Center);
  }
}

void draw_foes(Graphics& g, const Look& look) {
  const bool far = look.camera.scale() == Scale::far;
  const double p = px(look);
  for (const Foe& f : look.world->foes) {
    if (!in_sight(look.eyes, f.at)) continue; // out of sight: drawn as last seen, below
    const FoeKind& k = foe_kinds()[std::size_t(f.kind)];
    if (far) { // a dot each, one size on the screen
      g.fill_circle(f.at, 3 * p, Color::hex(k.color).lighter(0.2));
      continue;
    }
    const double r = k.radius * tile;
    g.fill_circle(f.at, r, Color::hex(k.color).lighter(0.2), Color::hex(k.color).darker(0.3));
    if (f.prey) g.draw_circle(f.at, r + 3, Color::hex(0xff4040).faded(0.6), 2);
    if (k.mends > 0) g.draw_circle(f.at, mend_reach * tile, Color::hex(k.color).faded(0.15), 1);
    if (k.bursts > 0) g.fill_circle(f.at, r * 0.4, Color::hex(0xffe060));
    if (f.health < f.most && look.camera.scale() == Scale::close) {
      g.fill_rectangle({f.at.x - r, f.at.y - r - 8, r * 2, 4}, Color::hex(0x301010));
      g.fill_rectangle({f.at.x - r, f.at.y - r - 8, r * 2 * std::max(0.0, f.health / f.most), 4}, Color::hex(0x60e060));
    }
  }
}

/// Each group's post and number: a ring where it holds, from the middle scale out.
void draw_groups(Graphics& g, const Look& look) {
  const World& w = *look.world;
  const double p = px(look);
  const bool far = look.camera.scale() == Scale::far;
  for (const Party& party : w.parties) {
    if (party.members.empty()) continue;
    Vector2 mid;
    int standing_members = 0;
    for (const int id : party.members)
      for (const Hero& h : w.heroes)
        if (h.id == id && standing(h)) mid += h.at, ++standing_members;
    if (standing_members) mid = mid * (1.0 / standing_members);
    const Color c = Color::hex(0xfff060);
    if (look.camera.scale() != Scale::close) g.draw_circle(party.post, tile * 1.4, c.faded(0.35), 2 * p);
    if (!far) continue;
    // Far: one badge for the group, where its heroes are, with its number and how many.
    if (!standing_members) mid = party.post;
    g.fill_circle(mid, 13 * p, Color::hex(0x202830), c);
    g.draw_text(std::format("{}", party.id % 10), mid - Vector2{0, 8 * p}, 15 * p, c, zen::Align::Center);
    g.draw_text(party.members.size() == 1 ? std::string("1 hero") : std::format("{} heroes", party.members.size()), mid + Vector2{0, 14 * p}, 11 * p, c.faded(0.8), zen::Align::Center);
  }
}

void draw_heroes(Graphics& g, const Look& look) {
  const World& w = *look.world;
  const double p = px(look);
  const Scale scale = look.camera.scale();
  for (const Hero& h : w.heroes) {
    if (!standing(h)) continue;
    const Party* party = party_of(w, h.id);
    const bool picked = has(look.picked, h.id);
    if (scale == Scale::far) {
      if (!party) g.fill_circle(h.at, 6 * p, class_color(h.cls), Color::hex(picked ? 0xfff060 : 0x101010));
      else if (picked) g.draw_circle(h.at, 8 * p, Color::hex(0xfff060), 2 * p);
      continue;
    }
    const Numbers n = numbers_of(h);
    if (picked) g.draw_circle(h.at, n.attack.reach * tile, Color::hex(0xffffff).faded(0.3), 1);
    if (n.taunt > 0) g.draw_circle(h.at, n.taunt * tile, class_color(h.cls).faded(0.18), 1);
    g.fill_circle(h.at + Vector2{3, tile * 0.28}, tile * 0.26, Color::hex(0x000000).faded(0.25));
    g.fill_circle(h.at, tile * 0.3, class_color(h.cls).lighter(0.15), class_color(h.cls).darker(0.4));
    g.draw_line(h.at, h.at + Vector2{std::cos(h.facing), std::sin(h.facing)} * (tile * 0.42), Color::hex(0xffffff), 3);
    if (picked) g.draw_circle(h.at, tile * 0.42, Color::hex(0xfff060), 2);
    { // its stamina and its mana, under it
      const double sw = std::clamp(stamina_of(h) / n.stamina, 0.0, 1.0), mw = n.mana > 0 ? std::clamp(mana_of(h) / n.mana, 0.0, 1.0) : 0;
      g.fill_rectangle({h.at.x - tile * 0.32, h.at.y + tile * 0.38, tile * 0.64, 7}, Color::hex(0x202830));
      g.fill_rectangle({h.at.x - tile * 0.32, h.at.y + tile * 0.38, tile * 0.64 * sw, 3}, Color::hex(0xf0c040));
      g.fill_rectangle({h.at.x - tile * 0.32, h.at.y + tile * 0.38 + 4, tile * 0.64 * mw, 3}, Color::hex(0x5090ff));
    }
    // Its group's number above it.
    if (party) g.draw_text(std::format("{}", party->id % 10), h.at - Vector2{0, tile * 0.5 + 16 * p}, 12 * p, Color::hex(0xfff060), zen::Align::Center);
    g.fill_rectangle({h.at.x - tile * 0.32, h.at.y - tile * 0.5, tile * 0.64, 4}, Color::hex(0x301010));
    g.fill_rectangle({h.at.x - tile * 0.32, h.at.y - tile * 0.5, tile * 0.64 * std::max(0.0, h.health / n.health), 4}, Color::hex(0x40c0ff));
  }
}

} // namespace

Color class_color(int cls) { return Color::hex(classes()[std::size_t(cls)].color); }

void draw_board(Graphics& g, const Look& look, const Rectangle& seen) {
  const World& w = *look.world;
  const Board& b = board_of(w.map);
  // No squares: open ground is one field; forest drawn as trees, water as water.
  g.fill_rectangle({0, 0, b.cols * tile, b.rows * tile}, Color::hex(0x2f4b2a));
  const int c0 = std::max(0, int(seen.x / tile)), c1 = std::min(b.cols, int((seen.x + seen.width) / tile) + 1);
  const int r0 = std::max(0, int(seen.y / tile)), r1 = std::min(b.rows, int((seen.y + seen.height) / tile) + 1);
  for (int r = r0; r < r1; ++r)
    for (int c = c0; c < c1; ++c) {
      const Rectangle cell{c * tile - 0.5, r * tile - 0.5, tile + 1, tile + 1}; // overlapping: no seams
      switch (b.at(c, r)) {
        case 'w': g.fill_rectangle(cell, Color::hex(0x24507a)); break;
        case 'x': g.fill_circle({c * tile + tile / 2, r * tile + tile / 2}, tile * 0.48, Color::hex(0x2f5a2a), Color::hex(0x1e3a1a)); break;
        case 'A': g.fill_circle({c * tile + tile / 2, r * tile + tile / 2}, tile * 0.6, Color::hex(0x7a6648)); break;
        default: break;
      }
    }
  // The keep.
  const Vector2 k = b.keep;
  g.fill_rectangle({k.x - tile * 0.9, k.y - tile * 0.9, tile * 1.8, tile * 1.8}, Color::hex(0x8a8070), Color::hex(0x4a4238), 6);
  for (int i = 0; i < 4; ++i)
    g.fill_rectangle({k.x - tile * 0.9 + i * tile * 0.5, k.y - tile * 1.05, tile * 0.3, tile * 0.25}, Color::hex(0x8a8070));
  g.fill_rectangle({k.x - tile * 0.9, k.y + tile * 0.95, tile * 1.8 * std::max(0.0, w.keep / keep_most(w)), 5}, Color::hex(0x60d060));
  for (int i = 0; i < w.town.walls && i < 8; ++i) // a ring for each wall raised
    g.draw_rectangle({k.x - tile * (1.05 + 0.12 * i), k.y - tile * (1.05 + 0.12 * i), tile * (2.1 + 0.24 * i), tile * (2.1 + 0.24 * i)},
                     Color::hex(0x8a8070).faded(0.7), 2);
}

/// Watch posts: a little tower each, and, close, the ground it sees.
void draw_posts(Graphics& g, const Look& look) {
  const double p = px(look);
  for (const Post& post : look.world->posts) {
    if (look.camera.scale() == Scale::close) g.draw_circle(post.at, post_sight * tile, Color::hex(0xd0c080).faded(0.25), 1.5 * p);
    const double s = std::max(tile * 0.35, 7 * p);
    g.fill_rectangle({post.at.x - s * 0.5, post.at.y - s * 1.4, s, s * 1.4}, Color::hex(0x9a7a50), Color::hex(0x4a3a20), 2);
    g.fill_rectangle({post.at.x - s * 0.8, post.at.y - s * 1.7, s * 1.6, s * 0.4}, Color::hex(0xc0a070));
  }
}

/// The fog: ground never seen is dark; ground seen but out of sight now, dimmed. Then the foes
/// out of sight where they were last seen, fainter the older the sighting.
void draw_fog(Graphics& g, const Look& look, const Rectangle& seen) {
  const World& w = *look.world;
  const Board& b = board_of(w.map);
  const int c0 = std::max(0, int(seen.x / tile)), c1 = std::min(b.cols, int((seen.x + seen.width) / tile) + 1);
  const int r0 = std::max(0, int(seen.y / tile)), r1 = std::min(b.rows, int((seen.y + seen.height) / tile) + 1);
  // In runs along each row, none over another, so no seams show where they meet.
  const auto fog_of = [&](int c, int r) { return !explored(w, c, r) ? 2 : in_sight(look.eyes, b.middle(c, r)) ? 0 : 1; };
  for (int r = r0; r < r1; ++r)
    for (int c = c0; c < c1;) {
      const int kind = fog_of(c, r);
      int end = c + 1;
      while (end < c1 && fog_of(end, r) == kind) ++end;
      if (kind == 2) g.fill_rectangle({c * tile, r * tile - 0.5, (end - c) * tile, tile + 1}, Color::hex(0x0b0f0b)); // never seen: opaque
      else if (kind == 1) g.fill_rectangle({c * tile, r * tile, (end - c) * tile, tile}, Color::hex(0x000000).faded(0.42));
      c = end;
    }
  const double p = px(look);
  for (const Sighting& s : w.sightings) {
    if (in_sight(look.eyes, s.at)) continue;
    const FoeKind& k = foe_kinds()[std::size_t(s.kind)];
    const double age = std::clamp(1.0 - (w.turn - s.turn) / double(2 * turns_a_day), 0.25, 1.0);
    const double r = look.camera.scale() == Scale::far ? 3 * p : k.radius * tile;
    g.draw_circle(s.at, r, Color::hex(k.color).faded(0.7 * age), 2 * p);
  }
}

/// Held or planned: every foe in sight's line to the hero it goes for, and every hero's to its post.
void draw_tactics(Graphics& g, const Look& look) {
  const World& w = *look.world;
  const double p = px(look);
  for (const Foe& f : w.foes)
    if (f.prey && in_sight(look.eyes, f.at))
      for (const Hero& h : w.heroes)
        if (h.id == f.prey) g.draw_line(f.at, h.at, Color::hex(0xff5040).faded(0.45), 1.5 * p);
}

/// Where each hero is going: its route as a dashed line, a dot for each second of stamina it has
/// left (bright), then faint for the turns after. Bolder for the heroes chosen.
void draw_routes(Graphics& g, const Look& look) {
  const World& w = *look.world;
  const double p = px(look);
  for (const Hero& h : w.heroes) {
    if (!standing(h) || h.stance != hold_stance || !h.going) continue;
    const bool chosen = has(look.picked, h.id);
    std::vector<Vector2> way{h.at, h.post};
    way.insert(way.end(), h.route.begin(), h.route.end());
    const double pace = numbers_of(h).pace * tile; // a second's walk
    double left = stamina_of(h) * pace; // what it walks yet, on the stamina it has
    const Color c = Color::hex(0xfff060);
    double walked = 0, next_dot = pace;
    for (std::size_t i = 1; i < way.size(); ++i) {
      const Vector2 a = way[i - 1], b = way[i];
      const double len = a.distance_to(b);
      if (len < 1) continue;
      const Vector2 dir = (b - a) * (1 / len);
      for (double d = 0; d < len; d += 12 * p) { // dashes
        const double e = std::min(len, d + 7 * p);
        const bool now = walked + d < left;
        g.draw_line(a + dir * d, a + dir * e, c.faded(now ? (chosen ? 0.9 : 0.5) : 0.22), (chosen ? 2.5 : 1.5) * p);
      }
      while (next_dot <= walked + len && next_dot <= left + 1e-6) { // a dot a second of this turn
        g.fill_circle(a + dir * (next_dot - walked), (chosen ? 3.5 : 2.5) * p, c.faded(chosen ? 0.95 : 0.6));
        next_dot += pace;
      }
      walked += len;
    }
    g.draw_circle(way.back(), 6 * p, c.faded(chosen ? 0.9 : 0.5), 2 * p);
    if (chosen && walked > left + 1) { // where this turn ends on it
      double at = 0;
      for (std::size_t i = 1; i < way.size(); ++i) {
        const double len = way[i - 1].distance_to(way[i]);
        if (at + len >= left) {
          const Vector2 stop = way[i - 1] + (way[i] - way[i - 1]) * ((left - at) / std::max(1.0, len));
          g.draw_line(stop - Vector2{6 * p, 6 * p}, stop + Vector2{6 * p, 6 * p}, c, 2 * p);
          g.draw_line(stop - Vector2{6 * p, -6 * p}, stop + Vector2{6 * p, -6 * p}, c, 2 * p);
          break;
        }
        at += len;
      }
    }
  }
}

/// Abilities aimed and not yet committed, and the one being aimed: where each will go, its reach.
void draw_aims(Graphics& g, const Look& look) {
  const World& w = *look.world;
  const double p = px(look);
  const auto hero = [&](int id) -> const Hero* {
    for (const Hero& h : w.heroes)
      if (h.id == id) return &h;
    return nullptr;
  };
  const auto mark = [&](const Hero& h, int ability, Vector2 aim, double fade) {
    const Ability& a = abilities()[std::size_t(ability)];
    const Vector2 at = aimed(h, ability, aim);
    const Color c = Color::hex(a.kind == AbilityKind::fireball ? 0xff8040 : a.kind == AbilityKind::gust ? 0xd0f0ff : 0xc090ff);
    for (double d = 0; d < h.at.distance_to(at); d += 10 * p)
      g.fill_circle(h.at + (at - h.at).normalized() * d, 1.5 * p, c.faded(0.7 * fade));
    if (a.kind == AbilityKind::fireball) g.draw_circle(at, (a.radius + fireball_scatter) * tile, c.faded(0.5 * fade), 1.5 * p); // where it may land
    if (a.radius > 0 && a.kind != AbilityKind::gust) g.draw_circle(at, a.radius * tile, c.faded(0.8 * fade), 2 * p);
    g.draw_circle(at, 6 * p, c.faded(fade), 2 * p);
    g.draw_text(a.name, at + Vector2{0, 10 * p}, 11 * p, c.faded(fade), zen::Align::Center);
  };
  for (const auto& [id, ability, aim] : look.aimed)
    if (const Hero* h = hero(id)) mark(*h, ability, aim, 0.8);
  if (look.aiming >= 0)
    if (const Hero* h = hero(look.aiming_hero)) {
      const Ability& a = abilities()[std::size_t(look.aiming)];
      g.draw_circle(h->at, a.range * tile, Color::hex(0xffffff).faded(0.45), 1.5 * p);
      mark(*h, look.aiming, look.mouse, 1);
    }
}

void draw_world(Graphics& g, const Look& look) {
  draw_camps(g, look);
  draw_sites(g, look);
  draw_posts(g, look);
  if (look.camera.scale() != Scale::far) draw_marks(g, *look.world);
  draw_foes(g, look);
  draw_groups(g, look);
  if (look.camera.scale() != Scale::far) draw_routes(g, look), draw_aims(g, look);
  draw_heroes(g, look);
  if (look.tactical) draw_tactics(g, look);
  draw_fog(g, look, look.camera.seen(look.view));
  draw_raids(g, look); // over the fog: what is known of them is the point
}

void draw_minimap(Graphics& g, const Look& look, const Rectangle& m, const Rectangle& seen) {
  const World& w = *look.world;
  const Board& b = board_of(w.map);
  g.fill_rectangle({m.x - 2, m.y - 2, m.width + 4, m.height + 4}, Color::hex(0x101810).faded(0.85), 4);
  const double cw = m.width / b.cols, ch = m.height / b.rows;
  // Tiles alike in one shape, as wide and then as deep as they go: one by one, the ground never seen alone would be
  // 20,000 shapes a picture.
  const auto together = [&](auto of, auto color) {
    struct Run {
      int from, to, top;
      char kind;
    };
    std::vector<Run> open; // from the row above, still going down
    for (int r = 0; r <= b.rows; ++r) {
      std::vector<Run> here;
      for (int c = 0; c < b.cols && r < b.rows;) {
        const int from = c;
        const char kind = of(c, r);
        while (++c < b.cols && of(c, r) == kind) {}
        if (kind != '.') here.push_back({from, c, r, kind});
      }
      for (const Run& run : open) {
        const auto on = std::ranges::find_if(here, [&](const Run& h) { return h.from == run.from && h.to == run.to && h.kind == run.kind; });
        if (on != here.end()) {
          on->top = run.top;
          continue;
        }
        const Rectangle box{m.x + run.from * cw, m.y + run.top * ch, (run.to - run.from) * cw + 0.5, (r - run.top) * ch + 0.5};
        g.fill_rectangle(box, color(run.kind));
        if (r - run.top < 3) g.fill_rectangle(box, color(run.kind)); // a strip as thin as a point covers it by half
      }
      open = std::move(here);
    }
  };
  together([&](int c, int r) { return b.at(c, r); }, [](char t) {
    return t == 'w' ? Color::hex(0x2a5a8a) : t == 'x' ? Color::hex(0x2f5a2a) : t == 'K' ? Color::hex(0xe8c860) : Color::hex(0x8a7650);
  });
  const double sx = m.width / (b.cols * tile), sy = m.height / (b.rows * tile);
  for (int c = 0; c < int(maps()[std::size_t(w.map)].camps.size()); ++c)
    if (!camp_cleared(w, c) && explored(w, maps()[std::size_t(w.map)].camps[std::size_t(c)].col, maps()[std::size_t(w.map)].camps[std::size_t(c)].row)) {
      const Vector2 at = camp_middle(w, c);
      g.draw_circle({m.x + at.x * sx, m.y + at.y * sy}, 4, Color::hex(0xffa060), 1.5);
    }
  // Each tile was laid half a point over the next, so what is under them came through a thirtieth, and not the tenth that
  // one alone lets through.
  together([&](int c, int r) { return explored(w, c, r) ? '.' : '?'; }, [](char) { return Color::hex(0x070a07).faded(0.97); });
  for (const Foe& f : w.foes)
    if (in_sight(look.eyes, f.at)) g.fill_circle({m.x + f.at.x * sx, m.y + f.at.y * sy}, 2, Color::hex(0xff5040));
  for (const Sighting& s : w.sightings)
    if (!in_sight(look.eyes, s.at)) g.draw_circle({m.x + s.at.x * sx, m.y + s.at.y * sy}, 2, Color::hex(0xff5040).faded(0.5), 1);
  for (const Hero& h : w.heroes)
    if (standing(h)) g.fill_circle({m.x + h.at.x * sx, m.y + h.at.y * sy}, 2.5, class_color(h.cls));
  g.draw_rectangle({m.x + seen.x * sx, m.y + seen.y * sy, seen.width * sx, seen.height * sy}, Color::hex(0xffffff).faded(0.7), 1);
}

} // namespace realm
