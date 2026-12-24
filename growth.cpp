#include "growth.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>

namespace realm {

namespace {

/// The stages from a class's first to `stage`, first first.
std::vector<int> line_of(int stage) {
  std::vector<int> line;
  for (int s = stage; s >= 0; s = parent_of(s)) line.insert(line.begin(), s);
  return line;
}

void put(living::Stats& s, const char* prefix, const Strike& k) {
  const std::string p = prefix;
  s[p + "damage"] = k.damage, s[p + "reach"] = k.reach, s[p + "every"] = k.every, s[p + "arc"] = k.arc;
  s[p + "radius"] = k.radius, s[p + "seconds"] = k.seconds, s[p + "count"] = k.count, s[p + "poison"] = k.poison;
}
Strike take(const living::Stats& s, const char* prefix, Strike k) {
  const std::string p = prefix;
  const auto get = [&](const std::string& n) { const auto at = s.find(n); return at == s.end() ? 0.0 : at->second; };
  k.damage = get(p + "damage"), k.reach = get(p + "reach"), k.every = std::max(0.1, get(p + "every"));
  k.arc = get(p + "arc"), k.radius = get(p + "radius"), k.seconds = get(p + "seconds");
  k.count = std::max(1.0, std::floor(get(p + "count") + 1e-9));
  k.poison = std::max(0.0, get(p + "poison"));
  return k;
}

using Effects = std::vector<living::Effect>;
Effects effects_of(std::string_view text) { return living::parse_effects(text).value_or(Effects{}); }

const std::vector<Effects>& stage_effects() {
  static const auto read = [] {
    std::vector<Effects> out;
    for (const Stage& s : stages()) out.push_back(effects_of(s.does));
    return out;
  }();
  return read;
}

/// The feats' effects, read once.
const std::vector<Effects>& feat_effects() {
  static const auto read = [] {
    std::vector<Effects> out;
    for (const Feat& f : feats()) out.push_back(effects_of(f.does));
    return out;
  }();
  return read;
}

/// An item's effects, read once: what it does, then each of its three improvements.
struct ItemEffects {
  Effects does;
  std::array<Effects, 3> ways;
};
const std::vector<ItemEffects>& item_effects() {
  static const auto read = [] {
    std::vector<ItemEffects> out;
    for (const ItemKind& k : item_kinds()) {
      ItemEffects e{effects_of(k.does), {}};
      for (std::size_t c = 0; c < 3; ++c)
        if (const std::string_view way = k.improvements[c] ? k.improvements[c] : ""; way.find(':') != std::string_view::npos)
          e.ways[c] = effects_of(way.substr(way.find(':') + 1));
      out.push_back(std::move(e));
    }
    return out;
  }();
  return read;
}

/// A blessing's effects ("Name: effects"), read once each.
const Effects& blessing_effects(const std::string& blessing) {
  static std::map<std::string, Effects> read;
  if (const auto at = read.find(blessing); at != read.end()) return at->second;
  const auto colon = blessing.find(':');
  return read[blessing] = colon == std::string::npos ? Effects{} : effects_of(std::string_view(blessing).substr(colon + 1));
}

} // namespace

const living::Tree& tree_of(int stage) {
  static const auto read = [] {
    std::vector<living::Tree> out;
    for (const Stage& s : stages()) out.push_back(living::Tree::parse(s.tree).value_or(living::Tree{}));
    return out;
  }();
  return read[std::size_t(stage)];
}

int stage_of(const Hero& h) {
  if (h.stage >= 0 && h.stage < int(stages().size())) return h.stage;
  for (int s = 0; s < int(stages().size()); ++s)
    if (stages()[std::size_t(s)].cls == h.cls && parent_of(s) < 0) return s;
  return 0;
}

namespace {
Numbers work_out(const Hero& h);

/// Whether a hero is what another was in all that its numbers come from.
bool same_growth(const Hero& a, const Hero& b) {
  const auto same_item = [](const Owned& x, const Owned& y) { return x.item == y.item && x.chosen == y.chosen; };
  return a.cls == b.cls && a.stage == b.stage && a.level == b.level && a.taken == b.taken && a.feats == b.feats && a.blessings == b.blessings &&
         std::ranges::equal(a.items, b.items, same_item);
}
} // namespace

Numbers numbers_of(const Hero& h) {
  // Asked many times a tick of the same few heroes, who change between turns, or when one rises a level.
  struct Known {
    Hero of; ///< what they were worked out for, and nothing else of it
    Numbers are;
  };
  static std::map<int, Known> known;
  const auto at = known.find(h.id);
  if (at != known.end() && same_growth(at->second.of, h)) return at->second.are;
  Known k;
  k.of.cls = h.cls, k.of.stage = h.stage, k.of.level = h.level, k.of.taken = h.taken, k.of.items = h.items, k.of.feats = h.feats,
  k.of.blessings = h.blessings, k.are = work_out(h);
  return known.insert_or_assign(h.id, std::move(k)).first->second.are;
}

namespace {
Numbers work_out(const Hero& h) {
  const ClassInfo& ci = classes()[std::size_t(h.cls)];
  Strike attack = ci.attack, skill = ci.skill;
  living::Stats s{{"health", ci.health}, {"pace", ci.pace}, {"regen", 0}, {"leech", 0}, {"taunt", 0},
                  {"sight", ci.sight}, {"seen", ci.seen},
                  {"stamina", ci.stamina}, {"stamina_regen", ci.stamina_regen}, {"mana", ci.mana}, {"mana_regen", ci.mana_regen}};
  put(s, "", attack), put(s, "skill_", skill);
  for (const int st : line_of(stage_of(h))) {
    const Stage& stage = stages()[std::size_t(st)];
    if (stage.attack >= 0) attack.kind = Attack(stage.attack);
    if (stage.skill >= 0) skill.kind = Attack(stage.skill);
    s = living::apply(s, stage_effects()[std::size_t(st)]);
    s = tree_of(st).apply(s, h.taken); // what it learned at this stage stays with it
  }
  // Its items, and the way each improvement of them went.
  for (const Owned& o : h.items) {
    if (o.item < 0 || o.item >= int(item_kinds().size())) continue;
    const ItemKind& k = item_kinds()[std::size_t(o.item)];
    const ItemEffects& e = item_effects()[std::size_t(o.item)];
    if (k.attack >= 0) attack.kind = Attack(k.attack);
    if (k.skill >= 0) skill.kind = Attack(k.skill);
    s = living::apply(s, e.does);
    for (const int c : o.chosen)
      if (c >= 0 && c < 3) s = living::apply(s, e.ways[std::size_t(c)]);
  }
  // Its feats, earned by deeds.
  for (const int f : h.feats)
    if (f >= 0 && f < int(feats().size())) s = living::apply(s, feat_effects()[std::size_t(f)]);
  // Its blessings, from shrines, last.
  for (const std::string& b : h.blessings) s = living::apply(s, blessing_effects(b));
  const double grown = 1 + 0.08 * (h.level - 1);
  Numbers n;
  n.health = s["health"] * grown, n.pace = s["pace"];
  n.attack = take(s, "", attack), n.skill = take(s, "skill_", skill);
  n.attack.damage *= grown, n.skill.damage *= grown;
  n.regen = s["regen"] * grown, n.leech = std::clamp(s["leech"], 0.0, 0.9), n.taunt = s["taunt"];
  n.sight = s["sight"], n.seen = std::clamp(s["seen"], 0.1, 2.0);
  n.stamina = std::max(1.0, s["stamina"]), n.stamina_regen = std::clamp(s["stamina_regen"], 0.0, n.stamina);
  n.mana = std::max(0.0, s["mana"]), n.mana_regen = std::clamp(s["mana_regen"], 0.0, n.mana);
  n.mass = ci.mass;
  n.attack.poison *= grown, n.skill.poison *= grown;
  return n;
}
} // namespace

std::vector<int> evolutions(const Hero& h) {
  std::vector<int> out;
  const int now = stage_of(h);
  for (int s = 0; s < int(stages().size()); ++s)
    if (parent_of(s) == now && h.level >= stages()[std::size_t(s)].level) out.push_back(s);
  return out;
}

bool evolve(Hero& h, int stage) {
  const auto can = evolutions(h);
  if (std::ranges::find(can, stage) == can.end()) return false;
  h.stage = stage;
  return true;
}

std::vector<const living::Node*> learnable(const Hero& h) {
  return tree_of(stage_of(h)).open(h.taken);
}

bool learn(Hero& h, std::string_view node) {
  const living::Tree& t = tree_of(stage_of(h));
  const living::Node* n = t.find(node);
  if (!n || t.can_take(h.taken, node) != living::Can::Take || h.points < n->cost) return false;
  h.points -= n->cost;
  h.taken.emplace_back(node);
  return true;
}

} // namespace realm
