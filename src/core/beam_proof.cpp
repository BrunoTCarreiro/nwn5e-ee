// "!beamproof" (#186's research spike; the owner, 2026-11-24: "how do I create the vfx for a beam attack?", then "start
// the spike and I was thinking of eldritch blast"), a test command: [debug] test_commands=1 and beam_proof=1 (off by
// default, so an install changes nothing until it's tried).
// - What it proves: that a beam model nwn5e wrote (data::WriteVfxModel, from the draft tools/data/vfx/n5_bmpf.vfx) plays
//   as the game's own beams do when a visualeffects row of type B and a progfx row of type 7 point at it - one end on
//   the caster's body node, the other on the target - and what the writer still needs: the game moves a target node
//   onto the target only when it's reattachable (Gob::ReattachReference; docs/TOOLS-PLAN.md, "Beam effects"), and the
//   writer writes reattachable 0.
// - What it does: the nearest living creature within kReach, then five beams at it in turn, each held kHold seconds, a
//   new one every kStep seconds (DelayCommand, so the chunk returns at once):
//   1 row 1850, the writer's model as written (n5_bmpf0), from the hand;
//   2 row 1851, the same model with its target nodes reattachable 1 (n5_bmpf1), from the hand;
//   3 row 1851 missing (EffectBeam's bMissEffect: the server's CalculateSpellRangedMissTarget point);
//   4 row 1851 from the chest (BODY_NODE_CHEST);
//   5 row 1851 three times kStagger apart, from the hand - several beams at one target at once (Eldritch Blast's).
// The detail in nwn5e.log ("beam proof: ...").

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include <string>
#include <vector>

#include "config.h"
#include "creature.h"
#include "ee_layout.h"
#include "effects.h"
#include "engine.h"
#include "log.h"
#include "player_text.h"

namespace {

constexpr int kAsWritten = 1850;  // data/rows/visualeffects.beamproof.txt: n5_bmpf0, reattachable 0
constexpr int kPinned = 1851;     // n5_bmpf1, reattachable 1
constexpr float kReach = 30.0f;   // metres
constexpr float kHold = 3.0f;     // each beam's seconds
constexpr float kStep = 4.0f;     // between the steps' starts
constexpr float kStagger = 0.2f;  // between step 5's three beams

std::string Trimmed(std::string s) {
  while (!s.empty() && s.front() == ' ') s.erase(s.begin());
  while (!s.empty() && s.back() == ' ') s.pop_back();
  return s;
}

std::string Beam(float at, int row, const char* node, bool miss) {
  char line[256];
  sprintf_s(line,
            "DelayCommand(%.2f, ApplyEffectToObject(DURATION_TYPE_TEMPORARY, EffectBeam(%d, OBJECT_SELF, %s%s), t, %.2f));",
            at, row, node, miss ? ", TRUE" : "", kHold);
  return line;
}

}  // namespace

std::vector<std::string> BeamProofCommand(void* creature, const std::string& args) {
  if (!g_config.debug_beam_proof) return {PlayerText("test_commands.beamproof_disabled")};
  if (!Trimmed(args).empty()) return {PlayerText("test_commands.beamproof_usage")};
  const uint32_t self = Field<uint32_t>(creature, ee::kObjectId);
  char reach[16];
  sprintf_s(reach, "%.0f", kReach);
  RunScriptChunk((std::string("object t = GetNearestCreature(CREATURE_TYPE_IS_ALIVE, TRUE);"
                              "if (GetIsObjectValid(t) && GetDistanceBetween(OBJECT_SELF, t) > ") +
                  reach +
                  ".0) t = OBJECT_INVALID;"
                  "SetLocalString(OBJECT_SELF, \"nwn5e_beamproof_t\", GetIsObjectValid(t) ? ObjectToString(t) : \"\");"
                  "SetLocalString(OBJECT_SELF, \"nwn5e_beamproof_n\", GetIsObjectValid(t) ? GetName(t) : \"\");"
                  "SetLocalString(OBJECT_SELF, \"nwn5e_beamproof_d\", GetIsObjectValid(t) ? "
                  "FloatToString(GetDistanceBetween(OBJECT_SELF, t), 0, 1) : \"\");")
                     .c_str(),
                 self);
  const std::string target = engine::GetLocalString(creature, "nwn5e_beamproof_t");
  if (target.empty()) {
    Log("beam proof: 0x%08X - no living creature within %.0f m", self, kReach);
    return {PlayerText("test_commands.beamproof_no_target", {{"metres", reach}})};
  }
  const std::string name = engine::GetLocalString(creature, "nwn5e_beamproof_n");
  const std::string metres = Trimmed(engine::GetLocalString(creature, "nwn5e_beamproof_d"));
  std::string code = "object t = StringToObject(\"" + target + "\");";
  code += Beam(0.0f, kAsWritten, "BODY_NODE_HAND", false);
  code += Beam(kStep, kPinned, "BODY_NODE_HAND", false);
  code += Beam(2 * kStep, kPinned, "BODY_NODE_HAND", true);
  code += Beam(3 * kStep, kPinned, "BODY_NODE_CHEST", false);
  for (int i = 0; i < 3; ++i) code += Beam(4 * kStep + i * kStagger, kPinned, "BODY_NODE_HAND", false);
  const int ran = RunScriptChunk(code.c_str(), self);
  Log("beam proof: 0x%08X at %s (%s, %s m) - every %.0f s, each %.1f s: 1 row %d (n5_bmpf0, reattachable 0) from the "
      "hand, 2 row %d (n5_bmpf1, reattachable 1) from the hand, 3 row %d missing, 4 row %d from the chest, 5 row %d x3 "
      "%.1f s apart from the hand (script %d)",
      self, target.c_str(), name.c_str(), metres.c_str(), kStep, kHold, kAsWritten, kPinned, kPinned, kPinned, kPinned,
      kStagger, ran);
  return {PlayerText("test_commands.beamproof_on", {{"name", name}, {"metres", metres}})};
}
