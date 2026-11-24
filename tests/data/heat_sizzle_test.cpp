#include <stdlib.h>

#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "check.h"
#include "data/vfx_model.h"
#include "rules/spells2024.h"

// Heat Metal's sizzle and smoke (the owner, 2026-11-24, on 0.99.147: "the sizzling sound isn't very "sizzly". How can I
// customize that? And cadd a little bit of smoke coming out of the equipment affected by the heat metal?"):
// tools/data/heat/build.js makes, from the VFX Bench draft tools/data/vfx/n5_heat_sizzle.vfx, the same effect for each
// place - n5_heat_sizzle (the chest, and the ground), n5_heat_sizzle_r and _l (the hands) - their drafts and models, and the
// four rows of data/rows/visualeffects.sizzle.txt with the draft's sound.

namespace {

std::string ReadLf(const std::string& path) {
  std::ifstream file(path, std::ios::binary);
  std::ostringstream text;
  text << file.rdbuf();
  std::string out;
  for (char c : text.str()) {
    if (c != '\r') out += c;
  }
  return out;
}

std::vector<std::string> Words(const std::string& line) {
  std::istringstream in(line);
  std::vector<std::string> words;
  std::string word;
  while (in >> word) words.push_back(word);
  return words;
}

// The rows file: row -> column -> value.
std::map<int, std::map<std::string, std::string>> Rows(const std::string& path, std::vector<std::string>* header) {
  std::map<int, std::map<std::string, std::string>> rows;
  std::istringstream in(ReadLf(path));
  std::string line;
  while (std::getline(in, line)) {
    const size_t first = line.find_first_not_of(" \t");
    if (first == std::string::npos || line[first] == '#') continue;
    const std::vector<std::string> words = Words(line);
    if (header->empty()) {
      *header = words;
      continue;
    }
    if (words.size() != header->size() + 1) {
      rows[-1]["bad"] = line;
      continue;
    }
    auto& row = rows[atoi(words[0].c_str())];
    for (size_t i = 0; i < header->size(); ++i) row[(*header)[i]] = words[i + 1];
  }
  return rows;
}

bool ReadDraft(const std::string& name, data::VfxEffect* effect, std::string* text) {
  *text = ReadLf("tools/data/vfx/" + name + ".vfx");
  std::string error;
  return !text->empty() && data::ReadVfxDraft(*text, effect, &error);
}

}  // namespace

// Each draft reads and writes back its own bytes and writes the committed model through the game's model writer - the
// Detect Magic way: the draft the bench opens, the model the game plays. The hands' are the master's look under their
// own name and attach point.
TEST(HeatSizzleDraftsWriteTheModels) {
  data::VfxEffect master;
  std::string master_text;
  CHECK_EQ(ReadDraft("n5_heat_sizzle", &master, &master_text), true);
  CHECK_EQ(data::WriteVfxDraft(master) == master_text, true);
  CHECK_EQ(master.duration && !master.beam && master.attach == "impact", true);  // lasting: loops while it's hot
  CHECK_EQ(!master.sound.empty(), true);
  const struct {
    const char* name;
    const char* attach;
  } models[] = {{"n5_heat_sizzle", "impact"}, {"n5_heat_sizzle_r", "rhand"}, {"n5_heat_sizzle_l", "lhand"}};
  for (const auto& m : models) {
    data::VfxEffect effect;
    std::string text;
    CHECK_EQ(ReadDraft(m.name, &effect, &text), true);
    CHECK_EQ(data::WriteVfxDraft(effect) == text, true);
    CHECK_EQ(effect.name == m.name && effect.attach == m.attach, true);
    data::VfxEffect as_master = effect;
    as_master.name = master.name;
    as_master.attach = master.attach;
    CHECK_EQ(data::WriteVfxDraft(as_master) == master_text, true);  // the master's look, nothing else
    const std::string model = ReadLf(std::string("data/files/") + m.name + ".mdl");
    CHECK_EQ(!model.empty() && data::WriteVfxModel(effect, m.name) == model, true);
  }
}

// "a little bit of smoke": the recipe's wisp is thin - a few puffs alive at once, faint, small, rising - and nothing
// else: no light, no flames.
TEST(HeatSizzleSmokeIsALittle) {
  data::VfxEffect effect;
  std::string text;
  CHECK_EQ(ReadDraft("n5_heat_sizzle", &effect, &text), true);
  CHECK_EQ(effect.emitters.size(), 1u);
  CHECK_EQ(effect.lights.empty() && effect.planes.empty(), true);
  if (effect.emitters.empty()) return;
  const data::VfxEmitter& smoke = effect.emitters[0];
  CHECK_EQ(smoke.texture == "fxpa_smoke01", true);
  CHECK_EQ(smoke.birthrate * smoke.life <= 10.0f, true);  // alive at once
  CHECK_EQ(smoke.alpha_start <= 0.5f && smoke.size_end <= 0.5f, true);
  CHECK_EQ(smoke.velocity > 0.0f && smoke.mass <= 0.0f, true);  // rising
}

// The rows: the four places, each a lasting effect with the master's sound - the chest's and the ground's model the
// master, the hands' their own, sent to the hand's node upright; the rules' rows.
TEST(HeatSizzleRowsShowTheModels) {
  data::VfxEffect master;
  std::string master_text;
  CHECK_EQ(ReadDraft("n5_heat_sizzle", &master, &master_text), true);
  std::vector<std::string> header;
  auto rows = Rows("data/rows/visualeffects.sizzle.txt", &header);
  CHECK_EQ(rows.count(-1), 0u);
  CHECK_EQ(rows.size(), 4u);
  const struct {
    int row;
    const char* label;
    const char* impact;
    const char* root;
    const char* node;
  } want[] = {
      {rules::kHeatSizzleVfx, "NWN5E_HEAT_SIZZLE", "n5_heat_sizzle", "****", "****"},
      {rules::kHeatSizzleVfxRight, "NWN5E_HEAT_SIZZLE_R", "n5_heat_sizzle_r", "****", "rhand"},
      {rules::kHeatSizzleVfxLeft, "NWN5E_HEAT_SIZZLE_L", "n5_heat_sizzle_l", "****", "lhand"},
      {rules::kHeatSizzleVfxGround, "NWN5E_HEAT_SIZZLE_GROUND", "****", "n5_heat_sizzle", "****"},
  };
  for (const auto& w : want) {
    CHECK_EQ(rows.count(w.row), 1u);
    auto& r = rows[w.row];
    CHECK_EQ(r["Label"] == w.label, true);
    CHECK_EQ(r["Type_FD"] == "D" && r["OrientWithGround"] == "0", true);
    CHECK_EQ(r["SoundDuration"] == master.sound, true);
    CHECK_EQ(r["Imp_Impact_Node"] == w.impact, true);
    for (const char* column : {"Imp_Root_S_Node", "Imp_Root_M_Node", "Imp_Root_L_Node", "Imp_Root_H_Node"}) {
      CHECK_EQ(r[column] == w.root, true);
    }
    CHECK_EQ(r["NWN5E_Node"] == w.node, true);
    CHECK_EQ(r["NWN5E_NodeUpright"] == (std::string(w.node) == "****" ? "****" : "1"), true);  // smoke rises
  }
}
