#include <fstream>
#include <sstream>
#include <string>

#include "check.h"
#include "data/vfx_model.h"

// #186 (the owner, 2026-11-24: "build the beam type as you suggested"): a Beam effect (the draft's type B). Breaks caught:
// a beam's target written reattachable 0 (the game leaves its far end off the target), any other effect's written
// reattachable 1 (its bytes change), the type or the sound lost through the draft (the bench's twin, nwn5e-tools
// vfx_bench/public/core.js, writes the fixture's text the same: check_beam.js), a beam that no longer lasts as a D does,
// a sound line written when there's none (every draft before it loses its bytes).

using namespace data;

namespace {

std::string BeamFixture() {
  std::ifstream file("tests/data/fixtures/beam.vfx", std::ios::binary);
  std::ostringstream read;
  read << file.rdbuf();
  std::string text;
  for (char c : read.str())
    if (c != '\r') text += c;
  return text;
}

VfxEffect SampleBeam() {
  VfxEffect effect;
  effect.name = "n5_testbeam";
  effect.beam = true;
  effect.seconds = 2.0f;
  effect.sound = "sim_raylight";
  VfxEmitter bolt;
  bolt.name = "bolt";
  bolt.update = "Lightning";
  bolt.render = "Linked";
  bolt.blend = "Lighten";
  bolt.texture = "fxpa_lbolt2l";
  bolt.birthrate = 17.0f;
  bolt.life = 1.0f;
  bolt.velocity = 0.0f;
  bolt.randvel = 0.0f;
  bolt.spread = 0.0f;
  bolt.size_start = 0.12f;
  bolt.size_end = 0.08f;
  bolt.alpha_end = 1.0f;
  bolt.lightning_delay = 0.08f;
  bolt.lightning_radius = 0.15f;
  bolt.lightning_scale = 0.2f;
  bolt.inherit_local = true;
  effect.emitters.push_back(bolt);
  VfxNode target;
  target.name = "bolt_t";
  target.parent = "bolt";
  target.position[1] = 6.0f;
  target.ref_model = "n5_testend";
  effect.nodes.push_back(target);
  return effect;
}

bool Has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

}  // namespace

TEST(VfxBeamThroughTheDraft) {
  const VfxEffect beam = SampleBeam();
  const std::string draft = WriteVfxDraft(beam);
  CHECK_EQ(draft == BeamFixture(), true);  // the bench writes the same (check_beam.js)
  CHECK_EQ(Has(draft, "\ntype = B\n"), true);
  CHECK_EQ(Has(draft, "\nsound = sim_raylight\n"), true);
  VfxEffect back;
  std::string error;
  CHECK_EQ(ReadVfxDraft(BeamFixture(), &back, &error), true);
  CHECK_EQ(back.beam, true);
  CHECK_EQ(back.duration, true);  // it lasts while applied, as a D does
  CHECK_EQ(back.sound == "sim_raylight", true);
  CHECK_EQ(back.nodes.size() == 1 && back.nodes[0].ref_model == "n5_testend", true);
  CHECK_EQ(WriteVfxDraft(back) == draft, true);
  // D and F read as before, never a beam; a draft without a sound writes no sound line.
  VfxEffect d, f;
  CHECK_EQ(ReadVfxDraft("name = x\ntype = D\n", &d, &error) && !d.beam && d.duration, true);
  CHECK_EQ(ReadVfxDraft("name = x\ntype = F\n", &f, &error) && !f.beam && !f.duration, true);
  VfxEffect quiet = beam;
  quiet.sound.clear();
  CHECK_EQ(Has(WriteVfxDraft(quiet), "sound ="), false);
  VfxEffect lasting = beam;
  lasting.beam = false;
  CHECK_EQ(Has(WriteVfxDraft(lasting), "\ntype = D\n"), true);
}

TEST(VfxBeamTargetsReattachable) {
  const VfxEffect beam = SampleBeam();
  const std::string model = WriteVfxModel(beam, "n5vx0001");
  CHECK_EQ(Has(model, "node reference n5vx0001_n0_bolt_t\n"), true);
  CHECK_EQ(Has(model, "  refModel n5_testend\n  reattachable 1\n"), true);
  CHECK_EQ(Has(model, "reattachable 0"), false);
  CHECK_EQ(Has(model, "newanim duration n5vx0001"), true);  // lasting, as a D's model
  // Not a beam: the same target as before, reattachable 0 - every other model's bytes as they were.
  VfxEffect lasting = beam;
  lasting.beam = false;
  const std::string before = WriteVfxModel(lasting, "n5vx0001");
  CHECK_EQ(Has(before, "  refModel n5_testend\n  reattachable 0\n"), true);
  CHECK_EQ(Has(before, "reattachable 1"), false);
  std::string swapped = model;
  const size_t at = swapped.find("reattachable 1");
  if (at != std::string::npos) swapped.replace(at, 14, "reattachable 0");
  CHECK_EQ(at != std::string::npos && swapped == before, true);  // the one line is all a beam changes in its model
}
