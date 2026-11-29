#pragma once

#include <stdint.h>

#include <set>
#include <vector>

namespace rules {

// #39 level 3 (owner, 2026-11-24: "Revivify: B" - the corpse investigation's body-keeping built now, ahead of build 6;
// "C2: always, 40 max for now / go with your recs for the rest"; docs/PLAN.md, "Corpses for Animate Dead and Speak with
// Dead"). An ordinary NPC's body stays where it fell, so Revivify reaches it within its minute (and, with build 6,
// Animate Dead and Speak with Dead): its Remains bag comes at the engine's usual time, beside it (C1 A), and the body
// goes - with no second bag - once no player character is left in its area. Every such body is kept (C2), 40 an area
// at most, the oldest let go first. Faithful only (a new behaviour): NWN mode keeps NWN's decay. The engine's side:
// core/rules_body_keeping.cpp.
constexpr int kKeptBodiesPerArea = 40;

// A creature as death takes it - before the engine's death (CNWSEffectListHandler::OnApplyDeath, which runs its
// module's OnDeath script inside it).
// 0.99.155 (KB-1: "Body disappears. Loot is correct"): "dead before" can't be read from the creature - an NPC is dead at
// 0 HP or less (CNWSObject::GetDead), and a damage kill applies its death effect only once it is (OnApplyDamage
// 0x429607), so every weapon or spell kill comes here dead already. A second death is one on a body nwn5e keeps.
struct DyingBody {
  bool load_game = false;     // the effect put back as a saved game loads
  bool kept = false;          // nwn5e keeps its body already: a second death on it
  bool modules = false;       // an earlier death of it went to its module (its OnDeath, a script changed its flags)
  bool player = false;        // a player character (or a possessed familiar)
  bool associate = false;     // henchman, companion, familiar, summon, dominated...: their own death scripts
  bool destroyable = true;    // SetIsDestroyable(FALSE) before the death: a module keeps the body
  bool lootable = false;      // "Leaves Lootable Corpse": the engine keeps the body until its bag is empty
  bool spectacular = false;   // a gory death (EffectDeath's first argument): no body to keep
  bool engine_decays = true;  // its decay time is under a game day: the engine queues its decay (else it never does)
  bool in_area = false;
};
// nwn5e takes the death over: the engine's decay is put off for its call (and nwn5e decides after it). A kept body's
// second death too (unless gory): its decay put off again, so the engine doesn't delete it. A body whose earlier
// death went to its module stays the module's.
bool TakesOverDeath(const DyingBody& body);

// The same creature after the engine's death, for a death nwn5e took over.
struct DeadBody {
  bool dead = false;           // the death took (an immortal creature is left at 1 HP)
  bool destroyable = true;
  bool lootable = false;
  bool flags_changed = false;  // its OnDeath changed SetIsDestroyable's flags or Lootable
  bool kept = false;           // kept already (a second death on its body)
};
enum class AfterDeath {
  kKeep,          // kept: its bag at the engine's time, the body beside it until its area empties
  kStillKept,     // a second death on a kept body: still kept as it was (its death's time, its bag, its belongings)
  kEnginesDecay,  // its module's: the engine's own decay queued, as the engine would have
  kNothing,       // no death; or Lootable now (the engine queues no decay for a Lootable body)
};
AfterDeath AfterTheDeath(const DeadBody& body);

// A kept body's bag comes when the engine's would: its death plus its decay time ("Corpse Decay Time").
bool BagDue(uint64_t now_ms, uint64_t died_ms, uint32_t decay_ms);
// Revivify can still reach it: a minute from its death (kRevivifySeconds).
bool ClickableNow(uint64_t now_ms, uint64_t died_ms);
// #194 (owner, 2026-11-29: "go for ... KB-1b (dead body as a container)"): a kept body is its own container - a click
// on it opens what its bag holds. It can be clicked (selectable when dead) while it holds that loot, and in Revivify's
// minute (a death whose time is known: not one found again after a load).
bool KeptBodyClickable(uint64_t now_ms, uint64_t died_ms, bool known_time, bool holds_loot);

// The kept bodies of every area (an area's object id), oldest first.
class KeptBodies {
 public:
  // `id` kept in `area`. Past `cap` there, the area's oldest are let go: returned (and forgotten). Kept again (dead a
  // second time) it becomes the newest. A cap under 1 keeps only the newest, as 1 does.
  std::vector<uint32_t> Keep(uint32_t id, uint32_t area, int cap);
  bool Forget(uint32_t id);  // gone, revived or let go: false if it wasn't kept
  bool Has(uint32_t id) const;
  void MoveTo(uint32_t id, uint32_t area);  // where it lies now (a script can move a body)
  // Every body in an area no player character is in: let go (returned and forgotten), oldest first.
  std::vector<uint32_t> LetGoWhereNoPlayer(const std::set<uint32_t>& areas_with_players);
  int CountIn(uint32_t area) const;
  std::vector<uint32_t> Ids() const;  // oldest first
  size_t Size() const { return entries_.size(); }
  void Clear() { entries_.clear(); }

 private:
  struct Entry {
    uint32_t id;
    uint32_t area;
  };
  std::vector<Entry> entries_;  // oldest first
};

}  // namespace rules
