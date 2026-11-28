#include <math.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "check.h"
#include "data/anim_flight.h"
#include "data/anim_look.h"
#include "data/anim_look_sound.h"

// Spell looks (data/anim_look.h): what the Spell & Attack Bench saves and the game plays. Breaks caught: a look that
// loses a key or a variant on the way back, or comes back in another form than the bench's JS writes (the fixture is
// the shared canonical text); a section that doesn't start from the defaults or keeps their sounds; a value that would
// break the script text it becomes (a quote, a long resref) or a table column that isn't presentation; a release before
// the rule runs.

namespace {

std::string Fixture(const char* name) {
  std::ifstream file(std::string("tests/data/fixtures/") + name, std::ios::binary);
  std::stringstream read;
  read << file.rdbuf();
  std::string text = read.str();
  text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());  // a checkout may give it CRLFs
  return text;
}

}  // namespace

// #162 1A: a look on its caster (an armed smite; the bench's Personal rows): nothing flies to oneself - the missile goes,
// in the defaults and every [row] section; the hit, the cast effect and the sounds stay.
TEST(AnimLookOnCaster) {
  data::SpellLook look;
  look.rows = {1183, 1184};
  look.parts.missile = 2100;
  look.parts.hit = 71;
  look.parts.cast_vfx = 44;
  look.parts.sounds.push_back({});
  data::LookParts own = look.parts;
  own.missile = 2101;
  own.hit = 61;
  look.variants[1184] = own;
  const data::SpellLook on = data::LookOnCaster(look);
  CHECK_EQ(on.parts.missile, 0);
  CHECK_EQ(on.parts.hit, 71);
  CHECK_EQ(on.parts.cast_vfx, 44);
  CHECK_EQ(static_cast<int>(on.parts.sounds.size()), 1);
  CHECK_EQ(data::LookPartsFor(on, 1184).missile, 0);
  CHECK_EQ(data::LookPartsFor(on, 1184).hit, 61);
  CHECK_EQ(data::LookFlies(on, 1183) || data::LookFlies(on, 1184), false);
  CHECK_EQ(data::LookFlies(look, 1183), true);  // the look itself is untouched
}

// "No animation" (owner, 2026-11-13, AS-11: "there should be an option for no animation"): clip = (none), which isn't a
// resref - no recipe can be taken for it, and a recipe named none stays a recipe. The fixture is the JS twin's too.
TEST(AnimLookStill) {
  const std::string text = Fixture("still_smite.look");
  data::SpellLook look;
  std::string error;
  CHECK_EQ(data::ReadSpellLook(text, &look, &error), true);
  CHECK_EQ(data::LookStill(look), true);
  CHECK_EQ(data::WriteSpellLook(look) == text, true);
  std::string recipe = text;
  recipe.replace(recipe.find("(none)"), 6, "none");
  data::SpellLook named;
  CHECK_EQ(data::ReadSpellLook(recipe, &named, &error) && named.clip == "none" && !data::LookStill(named), true);
  // Only the cast's clip can be (none): the conjure's clip and the bases are recipes or animations.
  data::SpellLook bad;
  CHECK_EQ(data::ReadSpellLook(text + "conj_clip = (none)\n", &bad, &error), false);
  std::string base = text;
  base.replace(base.find("castself"), 8, "(none)");
  CHECK_EQ(data::ReadSpellLook(base, &bad, &error), false);
}

// The swaps a look's cast asks for (StartLookCast): its recipes; a still look, the conjure (hand and head) and the
// cast's base each to the game's own idle - the caster stands through the cast, its conjure recipe ignored. On its
// caster a still look plays no gesture: nothing to swap.
TEST(AnimLookClipSwaps) {
  data::SpellLook look;
  look.clip = "n5_cast";
  look.clip_base = "castout";
  look.conj_clip = "n5_conj";
  look.conj_clip_base = "conjure2";
  auto swaps = data::LookClipSwaps(look);
  CHECK_EQ(static_cast<int>(swaps.size()), 2);
  CHECK_EQ(swaps[0].first == "conjure2" && swaps[0].second == "n5_conj", true);
  CHECK_EQ(swaps[1].first == "castout" && swaps[1].second == "n5_cast", true);
  look.clip = data::kNoClip;
  look.clip_base = "castself";
  swaps = data::LookClipSwaps(look);
  CHECK_EQ(static_cast<int>(swaps.size()), 3);
  CHECK_EQ(swaps[0].first == "conjure1" && swaps[1].first == "conjure2" && swaps[2].first == "castself", true);
  bool still = true;
  for (const auto& s : swaps) still = still && s.second == data::kStillAnimation;
  CHECK_EQ(still, true);
  CHECK_EQ(data::LookClipSwaps(data::SpellLook()).empty(), true);
  const data::SpellLook on = data::LookOnCaster(look);
  CHECK_EQ(on.clip.empty() && on.conj_clip.empty() && data::LookClipSwaps(on).empty(), true);
  look.clip = "n5_cast";
  CHECK_EQ(data::LookOnCaster(look).clip == "n5_cast", true);  // a recipe on its caster stays: the gesture swaps it
}

TEST(AnimLookReadsTheFixture) {
  data::SpellLook look;
  std::string error;
  CHECK_EQ(data::ReadSpellLook(Fixture("chromatic_orb.look"), &look, &error), true);
  CHECK_EQ(look.name == "chromatic_orb", true);
  CHECK_EQ(look.rows.size(), 7);
  CHECK_EQ(data::LookPartsFor(look, 1154).missile, 2100);  // no section: the defaults
  CHECK_EQ(data::LookPartsFor(look, 1155).missile, 2101);
  CHECK_EQ(data::LookPartsFor(look, 1155).hit, 63);
  CHECK_EQ(data::LookPartsFor(look, 1155).sounds.size(), 1);  // a section's sounds replace the defaults'
  CHECK_EQ(data::LookPartsFor(look, 1155).table.at("ConjAnim") == "hand", true);  // copied from the defaults
}

TEST(AnimLookWritesTheFixtureBack) {  // the canonical form; the JS twin must match it too
  data::SpellLook look;
  std::string error;
  const std::string text = Fixture("chromatic_orb.look");
  CHECK_EQ(text.empty(), false);
  CHECK_EQ(data::ReadSpellLook(text, &look, &error), true);
  CHECK_EQ(data::WriteSpellLook(look) == text, true);
}

TEST(AnimLookRefuses) {
  const std::string head = "name = x\nrows = 1153\nrule_at = 1.5\nrelease = 1.6\n";
  data::SpellLook look;
  std::string error;
  CHECK_EQ(data::ReadSpellLook(head + "sound = hit 0 sim\"x\n", &look, &error), false);             // a quote
  CHECK_EQ(data::ReadSpellLook(head + "sound = hit 0 abcdefghijklmnopq\n", &look, &error), false);  // 17 characters
  CHECK_EQ(data::ReadSpellLook(head + "table.CastTime = 500\n", &look, &error), false);
  CHECK_EQ(error.find("CastTime") != std::string::npos, true);
  CHECK_EQ(data::ReadSpellLook("name = x\nrows = 1153\nrule_at = 1.5\nrelease = 1.2\n", &look, &error), false);  // before the rule
  CHECK_EQ(data::ReadSpellLook("name = x\nrule_at = 1\nrelease = 1\n", &look, &error), false);  // no rows
  CHECK_EQ(data::ReadSpellLook(head + "[1155]\nrelease = 2\n", &look, &error), false);  // can't vary
  CHECK_EQ(error.find("line 6") != std::string::npos, true);
}

// The timing and the script text (Task 2). Breaks caught: a flight time off the game's Magic Missile curve, or one that
// goes negative or jumps near the curve's knee (under a metre); a release that goes negative when the rule runs late;
// a hit that doesn't wait one flight after the release; script text that applies the wrong row, at the wrong time, or
// sounds on the wrong creature.

TEST(AnimLookFlightCurve) {
  CHECK_EQ(std::fabs(data::MirvFlightSeconds(10) - 1.1226f) < 0.001f, true);
  CHECK_EQ(std::fabs(data::MirvFlightSeconds(5) - 0.7323f) < 0.001f, true);
  CHECK_EQ(std::fabs(data::MirvFlightSeconds(0.5f) - 0.5f) < 0.001f, true);  // under the curve's knee: d / 1
  CHECK_EQ(data::MirvFlightSeconds(0) == 0.0f, true);
  CHECK_EQ(std::fabs(data::MirvFlightSeconds(0.7165f) - 0.7165f) < 0.002f, true);  // continuous at the knee
}

TEST(AnimLookTiming) {
  data::SpellLook look;
  std::string error;
  data::ReadSpellLook(Fixture("chromatic_orb.look"), &look, &error);
  const data::LookTiming t = data::LookHitTiming(look, look.parts, 1.5f, 10);
  CHECK_EQ(std::fabs(t.release_in - 0.1f) < 0.001f, true);
  CHECK_EQ(std::fabs(t.hit_in - 1.2226f) < 0.001f, true);
  CHECK_EQ(t.late, false);
}

TEST(AnimLookLate) {
  data::SpellLook look;
  std::string error;
  data::ReadSpellLook(Fixture("chromatic_orb.look"), &look, &error);
  const data::LookTiming t = data::LookHitTiming(look, look.parts, 2.0f, 10);
  CHECK_EQ(t.release_in == 0.0f, true);
  CHECK_EQ(t.late, true);
  CHECK_EQ(std::fabs(t.hit_in - 1.1226f) < 0.001f, true);
}

TEST(AnimLookHitScript) {  // a missile with no flight twin: the game's MIRV, as before
  data::LookParts p;
  p.missile = 9000;
  p.hit = 61;
  p.sounds = {{data::LookAnchor::kRelease, 0, "sco_x"}, {data::LookAnchor::kHit, 0.05f, "sim_explflame"}};
  const std::string s = data::LookHitScript(p, 0x1a2b, {0.10f, 1.22f, false});
  CHECK_EQ(s.find("object t = StringToObject(\"1a2b\");") != std::string::npos, true);
  CHECK_EQ(s.find("DelayCommand(0.10, ApplyEffectToObject(DURATION_TYPE_INSTANT, EffectVisualEffect(9000), t));") !=
               std::string::npos,
           true);
  CHECK_EQ(s.find("DelayCommand(1.22, ApplyEffectToObject(DURATION_TYPE_INSTANT, EffectVisualEffect(61), t));") !=
               std::string::npos,
           true);
  CHECK_EQ(s.find("DelayCommand(0.10, PlaySound(\"sco_x\"));") != std::string::npos, true);
  CHECK_EQ(s.find("AssignCommand(t, DelayCommand(1.27, PlaySound(\"sim_explflame\")));") != std::string::npos, true);
  p.missile = 0;
  CHECK_EQ(data::LookHitScript(p, 0x1a2b, {0.10f, 0.10f, false}).find("EffectVisualEffect(9000)") == std::string::npos,
           true);
}

// Chromatic Orb's leap is another orb, not a beam (owner, 2026-11-28: "the leat should be another orb, not a beam"): the
// look's own missile (its flight) or beam leaves the creature it hit and goes to the next, with its hit there.
// leap_beam and leap_for retire - read and dropped, so the drafts still open - and leap_after is how long after a hit
// the orb leaves again. Breaks caught: an old look refused (the owner's drafts would stop opening), a retired key written
// back, a bad value let through unseen, leap_after lost; the caster's release sounds played at the creature hit, the
// leap leaving from the ground or head, a beam leap from a goblin's hand; the leap leaving at the look's release instead
// of after the hit, or flagged late.
TEST(AnimLookRetiredLeapKeys) {
  const std::string head = "name = x\nrows = 1153 1155\nrule_at = 1.5\nrelease = 1.6\nleap_for = 2\nleap_after = 0.4\n";
  data::SpellLook look;
  std::string error;
  CHECK_EQ(data::ReadSpellLook(head + "missile = 2100\nleap_beam = 210\n[1155]\nmissile = 2101\nleap_beam = 211\n", &look,
                               &error),
           true);
  CHECK_EQ(std::fabs(look.leap_after - 0.4f) < 0.001f && data::LookPartsFor(look, 1155).missile == 2101, true);
  const std::string text = data::WriteSpellLook(look);
  CHECK_EQ(text.find("leap_beam") == std::string::npos && text.find("leap_for") == std::string::npos, true);
  CHECK_EQ(text.find("release = 1.6\nleap_after = 0.4\nmissile = 2100\nhit = 0\n") != std::string::npos, true);
  CHECK_EQ(text.find("[1155]\nmissile = 2101\n") != std::string::npos, true);
  CHECK_EQ(data::ReadSpellLook("name = x\nrows = 1153\nrule_at = 1.5\nrelease = 1.6\nleap_after = 0.4\nleap_for = 2\n", &look,
                               &error),
           true);
  CHECK_EQ(std::fabs(look.leap_after - 0.4f) < 0.001f, true);  // a leap_for after it changes nothing
  CHECK_EQ(data::ReadSpellLook(head + "leap_beam = x\n", &look, &error), false);  // still checked: a typo isn't lost
  CHECK_EQ(error.find("leap_beam") != std::string::npos, true);
  CHECK_EQ(data::ReadSpellLook("name = x\nrows = 1153\nrule_at = 1.5\nrelease = 1.6\nleap_for = 11\n", &look, &error), false);
  CHECK_EQ(error.find("leap_for") != std::string::npos, true);
}

TEST(AnimLookLeapParts) {
  data::LookParts p;
  p.missile = 2100;
  p.hit = 61;
  p.flight.kind = data::FlightKind::kArc;
  p.launch = "ground";
  p.beam_from = "hand";
  data::LookSound fx_release = {data::LookAnchor::kRelease, 0.05f, "spr_fx"};
  fx_release.echo = 0.3f;
  data::LookSound fx_hit = {data::LookAnchor::kHit, 0.05f, "sim_fx"};
  fx_hit.reverb = 0.4f;
  p.sounds = {{data::LookAnchor::kCast, 0, "sco_x"}, {data::LookAnchor::kRelease, 0, "spr_x"}, fx_release,
              {data::LookAnchor::kHit, 0, "sim_x"}, fx_hit};
  const data::LookParts leap = data::LookLeapParts(p);
  CHECK_EQ(leap.missile == 2100 && leap.hit == 61 && leap.flight.kind == data::FlightKind::kArc, true);
  CHECK_EQ(leap.launch == "hand" && leap.beam_from == "chest", true);  // from the creature hit, about its chest
  CHECK_EQ(leap.sounds.size(), 3u);
  for (const data::LookSound& s : leap.sounds) CHECK_EQ(s.anchor == data::LookAnchor::kRelease, false);
  const std::string script = data::LookHitScript(leap, 0x12, {0.30f, 1.00f, false});
  CHECK_EQ(script.find("spr_x") == std::string::npos && script.find("sim_x") != std::string::npos, true);
  const std::vector<data::SoundCue> cues = data::LookHitCues(leap, 0x11, 0x12, {0.30f, 1.00f, false});
  CHECK_EQ(cues.size(), 1u);
  CHECK_EQ(cues[0].sound.resref == "sim_fx" && cues[0].at == 0x12u, true);
}

TEST(AnimLookLeapTiming) {
  data::SpellLook look;
  look.rule_at = 1.5f;
  look.release = 1.6f;
  look.leap_after = 0.3f;
  data::LookParts p;
  p.missile = 2100;
  const data::LookTiming t = data::LookHitTiming(look, p, data::LookLeapSince(look, 0.8f), 5.0f);
  CHECK_EQ(std::fabs(t.release_in - 1.1f) < 0.001f, true);  // the previous hit, then leap_after
  CHECK_EQ(std::fabs(t.hit_in - (1.1f + data::MirvFlightSeconds(5.0f))) < 0.001f, true);
  CHECK_EQ(t.late, false);
  const data::LookTiming now = data::LookHitTiming(look, p, data::LookLeapSince(look, -1.0f), 5.0f);
  CHECK_EQ(std::fabs(now.release_in - 0.3f) < 0.001f && !now.late, true);  // a hit already past: from now
  look.release = 0.0f;
  CHECK_EQ(std::fabs(data::LookHitTiming(look, p, data::LookLeapSince(look, 0.8f), 5.0f).release_in - 1.1f) < 0.001f, true);
}

// The final review's finds (2026-11-10). A variant's own cast-effect timing must survive Save when the defaults have no
// cast effect (their timing isn't written, so the reader sees 0 there); the check for a row a look names must read the
// row's Type_FD, so a row the game doesn't serve shows in the log.

TEST(AnimLookVariantCastVfxSurvives) {
  data::SpellLook look;
  look.name = "x";
  look.rows = {1153, 1155};
  look.rule_at = 1.5f;
  look.release = 1.6f;
  look.parts.cast_vfx = 0;  // no shared cast effect, but timing left in memory from an edit
  look.parts.cast_vfx_at = 0.5f;
  look.parts.cast_vfx_for = 1.0f;
  data::LookParts own = look.parts;
  own.cast_vfx = 9;
  look.variants[1155] = own;
  data::SpellLook back;
  std::string error;
  CHECK_EQ(data::ReadSpellLook(data::WriteSpellLook(look), &back, &error), true);
  CHECK_EQ(data::LookPartsFor(back, 1155).cast_vfx, 9);
  CHECK_EQ(std::fabs(data::LookPartsFor(back, 1155).cast_vfx_at - 0.5f) < 0.001f, true);
  CHECK_EQ(std::fabs(data::LookPartsFor(back, 1155).cast_vfx_for - 1.0f) < 0.001f, true);
}

TEST(AnimLookRowCheckScript) {
  const std::string s = data::LookRowCheckScript(2100);
  CHECK_EQ(s.find("SetLocalString(OBJECT_SELF, \"n5look_row\", Get2DAString(\"visualeffects\", \"Type_FD\", 2100));") !=
               std::string::npos,
           true);
}

// Sound effects on a look's sounds (owner, 2026-11-10: "a way to add the effects we looked at earlier to each of the
// effects" - pitch, pitch shift, muffle, echo, reverb, volume; #154's proof) and a sound's voice (a chant moved from the
// spell row plays for the caster's own). Breaks caught: an effect lost or reordered on the way back (the JS twin writes
// the same), a value out of range or an unknown one passed to the player, a voice line played for both.

TEST(AnimLookSoundEffects) {
  const std::string head = "name = x\nrows = 1153\nrule_at = 1.5\nrelease = 1.6\n";
  data::SpellLook look;
  std::string error;
  CHECK_EQ(data::ReadSpellLook(head + "sound = hit 0 sim_x pitch=0.8 muffle=0.5 echo=0.3 reverb=0.4 shift=-3 volume=1.5\n"
                                      "sound = cast 0 vs_chant_evoc_lf voice=female\n",
                               &look, &error),
           true);
  const data::LookSound& s = look.parts.sounds[0];
  CHECK_EQ(std::fabs(s.pitch - 0.8f) < 1e-4f && std::fabs(s.muffle - 0.5f) < 1e-4f && std::fabs(s.echo - 0.3f) < 1e-4f, true);
  CHECK_EQ(std::fabs(s.reverb - 0.4f) < 1e-4f && std::fabs(s.shift + 3.0f) < 1e-4f && std::fabs(s.volume - 1.5f) < 1e-4f, true);
  CHECK_EQ(look.parts.sounds[1].voice == "female", true);
  const std::string text = data::WriteSpellLook(look);  // the canonical order: pitch shift muffle echo reverb volume voice
  CHECK_EQ(text.find("sound = hit 0 sim_x pitch=0.8 shift=-3 muffle=0.5 echo=0.3 reverb=0.4 volume=1.5\n") != std::string::npos, true);
  CHECK_EQ(text.find("sound = cast 0 vs_chant_evoc_lf voice=female\n") != std::string::npos, true);
  data::SpellLook back;
  CHECK_EQ(data::ReadSpellLook(text, &back, &error), true);
  CHECK_EQ(data::WriteSpellLook(back) == text, true);
  CHECK_EQ(data::ReadSpellLook(head + "sound = hit 0 sim_x pitch=9\n", &look, &error), false);  // out of range
  CHECK_EQ(data::ReadSpellLook(head + "sound = hit 0 sim_x wobble=1\n", &look, &error), false);  // unknown
  CHECK_EQ(data::ReadSpellLook(head + "sound = hit 0 sim_x voice=robot\n", &look, &error), false);
}

TEST(AnimLookVoiceInTheScript) {  // a voice line plays only for that voice (GetGender)
  data::LookParts p;
  p.sounds = {{data::LookAnchor::kCast, 0, "vs_chant_evoc_lf"}};
  p.sounds[0].voice = "female";
  const std::string s = data::LookCastScript(p);
  CHECK_EQ(s.find("if (GetGender(OBJECT_SELF) == GENDER_FEMALE) DelayCommand(0.00, PlaySound(\"vs_chant_evoc_lf\"));") !=
               std::string::npos,
           true);
}

// A conjure of one's own (owner, 2026-11-10: "can I create other conjure setups?"): a recipe swapped for the conjure
// (conjure1 for hand, conjure2 for head), as the clip is for the cast. Breaks caught: the conjure clip lost on the way
// back or written elsewhere than the JS twin writes it, a base that isn't a conjure.

TEST(AnimLookConjureClip) {
  const std::string head = "name = x\nrows = 1153\nrule_at = 1.5\nrelease = 1.6\n";
  data::SpellLook look;
  std::string error;
  CHECK_EQ(data::ReadSpellLook(head + "conj_clip = n5_cridle\nconj_clip_base = conjure2\n", &look, &error), true);
  CHECK_EQ(look.conj_clip == "n5_cridle" && look.conj_clip_base == "conjure2", true);
  const std::string text = data::WriteSpellLook(look);
  CHECK_EQ(text.find("rule_at = 1.5\nconj_clip = n5_cridle\nconj_clip_base = conjure2\nrelease = 1.6\n") != std::string::npos, true);
  data::SpellLook plain;
  CHECK_EQ(data::ReadSpellLook(head, &plain, &error), true);
  CHECK_EQ(plain.conj_clip.empty() && plain.conj_clip_base == "conjure1", true);
  CHECK_EQ(data::WriteSpellLook(plain).find("conj_clip") == std::string::npos, true);
  CHECK_EQ(data::ReadSpellLook(head + "conj_clip = n5_cridle\nconj_clip_base = jump\n", &look, &error), false);
}

TEST(AnimLookMissScript) {  // a miss (owner, 2026-11-10: "A"): the orb flies as for a hit and fizzles - no hit effect or sound
  data::LookParts p;
  p.missile = 9000;  // no flight twin: the game's MIRV
  p.hit = 61;
  p.sounds = {{data::LookAnchor::kRelease, 0, "spr_x"}, {data::LookAnchor::kHit, 0.05f, "sim_x"}};
  const std::string s = data::LookMissScript(p, 0x1a2b, {0.10f, 1.22f, false});
  CHECK_EQ(s.find("DelayCommand(0.10, ApplyEffectToObject(DURATION_TYPE_INSTANT, EffectVisualEffect(9000), t));") !=
               std::string::npos,
           true);
  CHECK_EQ(s.find("PlaySound(\"spr_x\")") != std::string::npos, true);
  CHECK_EQ(s.find("EffectVisualEffect(61)") == std::string::npos && s.find("sim_x") == std::string::npos, true);
  // A leap that misses (the miss script, run as the creature hit): its orb flies, no hit, and none of the caster's
  // release sounds.
  const std::string l = data::LookMissScript(data::LookLeapParts(p), 0x11, {1.22f, 1.90f, false});
  CHECK_EQ(l.find("DelayCommand(1.22, ApplyEffectToObject(DURATION_TYPE_INSTANT, EffectVisualEffect(9000), t));") !=
               std::string::npos,
           true);
  CHECK_EQ(l.find("EffectVisualEffect(61)") == std::string::npos && l.find("sim_x") == std::string::npos &&
               l.find("spr_x") == std::string::npos,
           true);
}

// A look's flight (piece 2a, docs/superpowers/specs/2026-11-10-spell-bench-flight-paths-design.md): the kind, its
// settings, the darts' fan and stagger and where the missile leaves from, as parts keys. Breaks caught: a key lost on
// the way back or written out of the JS twin's order, a default written (every old look would change), a section's
// flight leaking to the other rows, a value outside anim_flight.h's ranges let through.

TEST(AnimLookFlightKeys) {
  const std::string head = "name = x\nrows = 1153 1155\nrule_at = 1.5\nrelease = 1.6\n";
  data::SpellLook look;
  std::string error;
  CHECK_EQ(data::ReadSpellLook(head + "flight = rise_dash\nflight_speed = 20\nflight_height = 1.5\nflight_rise = 0.4\n"
                                      "darts_fan = 30\nlaunch = head\n",
                               &look, &error),
           true);
  const data::FlightSettings& f = look.parts.flight;
  CHECK_EQ(f.kind == data::FlightKind::kRiseDash && f.speed == 20.0f && f.fan == 30.0f && look.parts.launch == "head", true);
  std::string text = data::WriteSpellLook(look);
  CHECK_EQ(text.find("hit = 0\nflight = rise_dash\nflight_speed = 20\ndarts_fan = 30\nlaunch = head\n") !=
               std::string::npos,
           true);
  CHECK_EQ(text.find("flight_height") == std::string::npos && text.find("flight_rise") == std::string::npos, true);
  // Every key, in the written order.
  CHECK_EQ(data::ReadSpellLook(head + "launch = ground\ndarts_stagger = 0.1\nflight_speedup = 1\nflight_fall = 0.3\n"
                                      "flight_rise = 1\nflight_height = 2\nflight = straight\n",
                               &look, &error),
           true);
  text = data::WriteSpellLook(look);
  CHECK_EQ(text.find("hit = 0\nflight = straight\nflight_height = 2\nflight_rise = 1\nflight_fall = 0.3\n"
                     "flight_speedup = 1\ndarts_stagger = 0.1\nlaunch = ground\n") != std::string::npos,
           true);
  // A section's flight holds for its row only.
  CHECK_EQ(data::ReadSpellLook(head + "[1155]\nflight = arc\n", &look, &error), true);
  CHECK_EQ(data::LookPartsFor(look, 1155).flight.kind == data::FlightKind::kArc &&
               data::LookPartsFor(look, 1153).flight.kind == data::FlightKind::kHoming,
           true);
  CHECK_EQ(data::WriteSpellLook(look).find("[1155]\nflight = arc\n") != std::string::npos, true);
  // Outside the ranges: refused, naming the key.
  for (const char* bad : {"flight_fall = 0.95", "flight = zigzag", "flight_speed = 0.5", "flight_height = 11",
                          "flight_rise = 0.01", "flight_speedup = 2", "darts_fan = 91", "darts_stagger = 0.6",
                          "launch = feet"}) {
    const std::string line = bad;
    CHECK_EQ(data::ReadSpellLook(head + line + "\n", &look, &error), false);
    CHECK_EQ(error.find(line.substr(0, line.find(' '))) != std::string::npos, true);
  }
}

TEST(AnimLookFlightDefaults) {  // Review Focus 5: a look without flight keys - the rebuilt homing, from the hand
  data::SpellLook look;
  std::string error;
  const std::string text = Fixture("chromatic_orb.look");
  CHECK_EQ(data::ReadSpellLook(text, &look, &error), true);
  const data::FlightSettings plain;
  const data::FlightSettings& f = look.parts.flight;
  CHECK_EQ(f.kind == data::FlightKind::kHoming && f.speed == plain.speed && f.height == plain.height &&
               f.rise == plain.rise && f.fall == plain.fall && !f.speedup && f.fan == plain.fan &&
               f.stagger == plain.stagger && look.parts.launch == "hand",
           true);
  CHECK_EQ(data::WriteSpellLook(look) == text, true);
}

// The look player flies the look's flight (Task 5). Breaks caught: the missile leaving from the feet or the wrong side
// of the caster, a hit that lands on the MIRV time instead of the flight's, the game's MIRV fired on top of the flight
// (two orbs), a missile with no twin left with no missile at all.

TEST(AnimLookLaunchPoint) {
  const auto at = [](data::FlightPoint p, float x, float y, float z) {
    return std::fabs(p.x - x) < 0.001f && std::fabs(p.y - y) < 0.001f && std::fabs(p.z - z) < 0.001f;
  };
  CHECK_EQ(at(data::LaunchPoint({0, 0, 0}, {10, 0, 0}, "hand"), 0.3f, 0, 1.3f), true);
  CHECK_EQ(at(data::LaunchPoint({0, 0, 0}, {10, 0, 0}, "head"), 0, 0, 1.8f), true);
  CHECK_EQ(at(data::LaunchPoint({0, 0, 0}, {10, 0, 0}, "ground"), 0.3f, 0, 0.1f), true);
  CHECK_EQ(at(data::LaunchPoint({1, 2, 0}, {1, 12, 0}, "hand"), 1, 2.3f, 1.3f), true);  // toward the target
  CHECK_EQ(at(data::LaunchPoint({0, 0, 0}, {0, 0, 5}, "hand"), 0.3f, 0, 1.3f), true);   // straight above: along x
}

TEST(AnimLookHitTimingUsesTheFlight) {  // Review Focus 4: the hit waits for the flight, not the MIRV time
  data::SpellLook look;
  look.rule_at = 1.5f;
  look.release = 1.6f;
  const data::LookTiming t = data::LookFlightTiming(look, 1.5f, 2.4f);
  CHECK_EQ(std::fabs(t.release_in - 0.1f) < 0.001f && std::fabs(t.hit_in - 2.5f) < 0.001f && !t.late, true);
  const data::LookTiming late = data::LookFlightTiming(look, 2.0f, 2.4f);
  CHECK_EQ(late.release_in == 0.0f && late.late && std::fabs(late.hit_in - 2.4f) < 0.001f, true);
}

// Who carries the missile is the look player's call (the final review, 2026-11-11): it knows whether the flight ran.
// When it did, the hit script gets LookFlown(parts) - no MIRV on top, one orb; when it couldn't (no twin, a place it
// couldn't read), the parts as they are - the game's MIRV, never no missile (Review Focus 2).
TEST(AnimLookHitScriptLeavesTheMissileToTheFlight) {
  data::LookParts p;
  p.missile = 2100;
  p.hit = 61;
  p.sounds = {{data::LookAnchor::kRelease, 0, "spr_x"}};
  const std::string h = data::LookHitScript(data::LookFlown(p), 0x1a2b, {0.10f, 1.22f, false});
  CHECK_EQ(h.find("EffectVisualEffect(2100)") == std::string::npos, true);
  CHECK_EQ(h.find("EffectVisualEffect(61)") != std::string::npos && h.find("PlaySound(\"spr_x\")") != std::string::npos, true);
  CHECK_EQ(data::LookMissScript(data::LookFlown(p), 0x1a2b, {0.10f, 1.22f, false}).find("EffectVisualEffect(2100)") ==
               std::string::npos,
           true);
  // Not flown (the flight couldn't run): the MIRV still shows.
  CHECK_EQ(data::LookHitScript(p, 0x1a2b, {0.10f, 1.22f, false}).find("EffectVisualEffect(2100), t));") != std::string::npos, true);
}

// A missile's projectile row, asked of the game (a bench copy isn't in FlightTwinRow's table): its ProgFX_Impact.
TEST(AnimLookProgfxScript) {
  CHECK_EQ(data::LookProgfxScript(2106) ==
               "SetLocalString(OBJECT_SELF, \"n5look_pfx\", Get2DAString(\"visualeffects\", \"ProgFX_Impact\", 2106));\n",
           true);
}

TEST(AnimLookHitScriptKeepsMirvWithoutTwin) {  // Review Focus 2: a missile with no twin keeps the game's own flight
  data::LookParts p;
  p.missile = 9000;
  const std::string h = data::LookHitScript(p, 0x1a2b, {0.10f, 1.22f, false});
  CHECK_EQ(h.find("DelayCommand(0.10, ApplyEffectToObject(DURATION_TYPE_INSTANT, EffectVisualEffect(9000), t));") !=
               std::string::npos,
           true);
}

// Where the caster and the target stand, through the script, so a flight works for any target the distance does (a
// door, a placeable - not only creatures). Breaks caught: the target's position read off the caster, a short or garbled
// answer taken as a position.
TEST(AnimLookPlaces) {
  const std::string s = data::LookPlacesScript(0x1a2b);
  CHECK_EQ(s.find("vector a = GetPosition(OBJECT_SELF);") != std::string::npos, true);
  CHECK_EQ(s.find("vector b = GetPosition(StringToObject(\"1a2b\"));") != std::string::npos, true);
  CHECK_EQ(s.find("SetLocalString(OBJECT_SELF, \"n5look_p\", ") != std::string::npos, true);
  data::FlightPoint caster, target;
  CHECK_EQ(data::ReadPlaces("1.5 2 0.25 11.5 2 0", &caster, &target), true);
  CHECK_EQ(caster.x == 1.5f && caster.y == 2.0f && caster.z == 0.25f && target.x == 11.5f && target.z == 0.0f, true);
  CHECK_EQ(data::ReadPlaces("", &caster, &target) || data::ReadPlaces("1 2 3 4 5", &caster, &target), false);
}

// A beam instead of a missile (#186 part b; owner, 2026-11-24: "I'll accept your recommendations": a hold time on the
// look, several beams staggered, each with its own hit or miss). Breaks caught: a beam key lost on the way back or
// written out of the JS twin's order, a default written (every old look would change), a look that flies both, a beam on
// the wrong body node or held the wrong time, a miss that still lands its hit, a hit that waits for a flight, beams
// fired all at once.
TEST(AnimLookBeamFixture) {
  const std::string text = Fixture("beam_look.look");
  data::SpellLook look;
  std::string error;
  CHECK_EQ(data::ReadSpellLook(text, &look, &error), true);
  CHECK_EQ(look.parts.beam, 444);
  CHECK_EQ(look.parts.beam_for == 0.6f && look.parts.beam_from == "hand" && look.parts.beam_stagger == 0.25f, true);
  const data::LookParts& cold = data::LookPartsFor(look, 1155);
  CHECK_EQ(cold.beam == 73 && cold.beam_for == 3.0f && cold.beam_from == "chest" && cold.beam_stagger == 0.1f, true);
  CHECK_EQ(data::WriteSpellLook(look) == text, true);
}

TEST(AnimLookBeamKeys) {
  const std::string head = "name = x\nrows = 1153 1155\nrule_at = 1.5\nrelease = 1.6\n";
  data::SpellLook look;
  std::string error;
  CHECK_EQ(data::ReadSpellLook(head + "beam = 73\n", &look, &error), true);
  CHECK_EQ(look.parts.beam_for == 1.0f && look.parts.beam_from == "hand" && look.parts.beam_stagger == 0.25f, true);
  CHECK_EQ(data::WriteSpellLook(look).find("hit = 0\nbeam = 73\n") != std::string::npos, true);
  CHECK_EQ(data::WriteSpellLook(look).find("beam_") == std::string::npos, true);  // defaults aren't written
  CHECK_EQ(data::ReadSpellLook(head + "beam = 73\nbeam_for = 0\n", &look, &error), true);  // 0: the default second
  CHECK_EQ(look.parts.beam_for == 1.0f, true);
  // Every key, in the written order, after the flight's.
  CHECK_EQ(data::ReadSpellLook(head + "beam_stagger = 0\nbeam_from = chest\nbeam_for = 0.1\nbeam = 73\nlaunch = head\n", &look,
                               &error),
           true);
  CHECK_EQ(data::WriteSpellLook(look).find(
               "hit = 0\nlaunch = head\nbeam = 73\nbeam_for = 0.1\nbeam_from = chest\nbeam_stagger = 0\n") !=
               std::string::npos,
           true);
  for (const char* bad : {"beam = -1", "beam = x", "beam_for = 0.05", "beam_for = 5.1", "beam_from = head", "beam_stagger = 0.6",
                          "beam_stagger = -0.1"}) {
    const std::string line = bad;
    CHECK_EQ(data::ReadSpellLook(head + line + "\n", &look, &error), false);
    CHECK_EQ(error.find(line.substr(0, line.find(' '))) != std::string::npos, true);
  }
  // A missile or a beam, never both: in the shared settings, and in a section (which copies them).
  CHECK_EQ(data::ReadSpellLook(head + "missile = 2100\nbeam = 73\n", &look, &error), false);
  CHECK_EQ(error.find("a missile or a beam") != std::string::npos, true);
  CHECK_EQ(data::ReadSpellLook(head + "missile = 2100\n[1155]\nbeam = 73\n", &look, &error), false);
  CHECK_EQ(error.find("line 6: ") == 0 && error.find("a missile or a beam") != std::string::npos, true);
  CHECK_EQ(data::ReadSpellLook(head + "missile = 2100\n[1155]\nmissile = 0\nbeam = 73\n", &look, &error), true);
  CHECK_EQ(data::LookPartsFor(look, 1153).beam == 0 && data::LookPartsFor(look, 1155).beam == 73, true);
}

TEST(AnimLookBeamScript) {
  data::LookParts p;
  p.beam = 444;
  p.beam_for = 0.6f;
  p.hit = 61;
  p.sounds = {{data::LookAnchor::kRelease, 0, "spr_x"}, {data::LookAnchor::kHit, 0.05f, "sim_x"}};
  const std::string h = data::LookHitScript(p, 0x1a2b, {0.10f, 0.10f, false});
  CHECK_EQ(h.find("DelayCommand(0.10, ApplyEffectToObject(DURATION_TYPE_TEMPORARY, EffectBeam(444, OBJECT_SELF, "
                  "BODY_NODE_HAND), t, 0.60));\n") != std::string::npos,
           true);
  CHECK_EQ(h.find("EffectVisualEffect(61)") != std::string::npos && h.find("sim_x") != std::string::npos, true);
  const std::string m = data::LookMissScript(p, 0x1a2b, {0.10f, 0.10f, false});
  CHECK_EQ(m.find("EffectBeam(444, OBJECT_SELF, BODY_NODE_HAND, TRUE), t, 0.60));\n") != std::string::npos, true);
  CHECK_EQ(m.find("EffectVisualEffect(61)") == std::string::npos && m.find("sim_x") == std::string::npos &&
               m.find("spr_x") != std::string::npos,
           true);
  p.beam_from = "chest";
  CHECK_EQ(data::LookHitScript(p, 0x1a2b, {0.0f, 0.0f, false}).find("EffectBeam(444, OBJECT_SELF, BODY_NODE_CHEST), t, 0.60") !=
               std::string::npos,
           true);
  CHECK_EQ(data::LookHitScript(data::LookFlown(p), 0x1a2b, {0.0f, 0.0f, false}).find("EffectBeam(444") != std::string::npos, true);
  p.beam = 0;
  CHECK_EQ(data::LookHitScript(p, 0x1a2b, {0.0f, 0.0f, false}).find("EffectBeam") == std::string::npos, true);
}

TEST(AnimLookBeamTiming) {
  data::SpellLook look;
  look.rule_at = 1.5f;
  look.release = 1.6f;
  data::LookParts p;
  p.beam = 73;
  const data::LookTiming t = data::LookHitTiming(look, p, 1.5f, 20.0f);  // nothing flies: the hit as the beam appears
  CHECK_EQ(std::fabs(t.release_in - 0.1f) < 0.001f && std::fabs(t.hit_in - t.release_in) < 0.001f, true);
  p.beam_stagger = 0.3f;
  p.flight.stagger = 0.05f;
  CHECK_EQ(data::LookShotStart(p, 0) == 0.0f && std::fabs(data::LookShotStart(p, 2) - 0.6f) < 0.001f, true);
  p.beam = 0;
  p.missile = 2100;
  CHECK_EQ(std::fabs(data::LookShotStart(p, 2) - data::FlightStart(p.flight, 2)) < 0.001f, true);
}

TEST(AnimLookBeamRules) {  // a beam is what the rules ask a look for; none on oneself
  data::SpellLook look;
  std::string error;
  CHECK_EQ(data::ReadSpellLook("name = x\nrows = 1153 1155\nrule_at = 1.5\nrelease = 1.6\nbeam = 73\n[1155]\nbeam = 0\n", &look,
                               &error),
           true);
  CHECK_EQ(data::LookFlies(look, 1153) && !data::LookFlies(look, 1155), true);
  look.variants[1155].beam = 210;
  const data::SpellLook on = data::LookOnCaster(look);
  CHECK_EQ(on.parts.beam == 0 && data::LookPartsFor(on, 1155).beam == 0 && look.parts.beam == 73, true);
}

// Whether a row's look flies something (the game session, 2026-11-11: Magic Missile's darts go through the look only
// when it does - a saved look with missile = 0 would otherwise replace NWN's bolts with nothing). Per row: a section
// may set its own missile.
TEST(AnimLookFlies) {
  data::SpellLook look;
  std::string error;
  CHECK_EQ(data::ReadSpellLook("name = x\nrows = 1153 1155\nrule_at = 1.5\nrelease = 1.6\nmissile = 2100\n[1155]\nmissile = 0\n",
                               &look, &error),
           true);
  CHECK_EQ(data::LookFlies(look, 1153) && !data::LookFlies(look, 1155), true);
  data::SpellLook none;
  CHECK_EQ(data::ReadSpellLook("name = y\nrows = 107\nrule_at = 1.5\nrelease = 1.6\n", &none, &error), true);
  CHECK_EQ(data::LookFlies(none, 107), false);  // missile = 0: the hit on the target, nothing flies
}
