#include "data/anim_look.h"

#include "data/anim_look_sound.h"  // a sound with effects is the sound player's, not the script's

#include <stdio.h>
#include <stdlib.h>

#include <algorithm>
#include <cmath>
#include <set>
#include <sstream>

namespace data {

namespace {

// The spells.2da columns a look may set (the game session's row server takes no others).
const char* const kTableColumns[] = {
    "ConjAnim",       "ConjHeadVisual", "ConjHandVisual", "ConjGrndVisual", "ConjSoundVFX",   "ConjSoundMale",
    "ConjSoundFemale", "CastAnim",      "CastHeadVisual", "CastHandVisual", "CastGrndVisual", "CastSound",
    "Proj",           "ProjModel",      "ProjType",       "ProjSpwnPoint",  "ProjSound",      "ProjOrientation"};

std::string Trim(const std::string& text) {
  const size_t begin = text.find_first_not_of(" \t\r\n");
  if (begin == std::string::npos) return "";
  return text.substr(begin, text.find_last_not_of(" \t\r\n") - begin + 1);
}

bool IsResref(const std::string& text, size_t longest) {
  if (text.empty() || text.size() > longest) return false;
  for (char c : text) {
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false;
  }
  return true;
}

bool IsTableValue(const std::string& text) {  // one 2DA cell: no spaces, no quotes
  if (text.empty() || text.size() > 32) return false;
  for (char c : text) {
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '*')) {
      return false;
    }
  }
  return true;
}

bool IsTableColumn(const std::string& column) {
  for (const char* known : kTableColumns) {
    if (column == known) return true;
  }
  return false;
}

bool ParseSeconds(const std::string& text, float* out) {
  char* end = nullptr;
  const float value = strtof(text.c_str(), &end);
  if (text.empty() || *end != '\0' || !(value >= 0.0f && value <= 10.0f)) return false;
  *out = value;
  return true;
}

bool ParseRow(const std::string& text, int* out) {  // a 2DA row number: 0-20000
  char* end = nullptr;
  const long value = strtol(text.c_str(), &end, 10);
  if (text.empty() || *end != '\0' || value < 0 || value > 20000) return false;
  *out = static_cast<int>(value);
  return true;
}

const char* AnchorName(LookAnchor anchor) {
  switch (anchor) {
    case LookAnchor::kRelease: return "release";
    case LookAnchor::kHit: return "hit";
    default: return "cast";
  }
}

std::string Number(float value) {  // at most 3 decimals, trailing zeros trimmed: 1.5, 1, 0.05
  char text[32];
  snprintf(text, sizeof text, "%.3f", value);
  std::string out = text;
  while (!out.empty() && out.back() == '0') out.pop_back();
  if (!out.empty() && out.back() == '.') out.pop_back();
  if (out == "-0") out = "0";
  return out;
}

// A sound's effects as written: " pitch=0.8 shift=-3 ..." in this order, only those not at their default.
std::string SoundEffects(const LookSound& s) {
  std::string out;
  auto add =[&out](const char* key, float value, float plain) {
    if (Number(value) != Number(plain)) out += std::string(" ") + key + "=" + Number(value);
  };
  add("pitch", s.pitch, 1.0f);
  add("shift", s.shift, 0.0f);
  add("muffle", s.muffle, 0.0f);
  add("echo", s.echo, 0.0f);
  add("reverb", s.reverb, 0.0f);
  add("volume", s.volume, 1.0f);
  if (!s.voice.empty()) out += " voice=" + s.voice;
  return out;
}

bool SameSound(const LookSound& a, const LookSound& b) {
  return a.anchor == b.anchor && Number(a.at) == Number(b.at) && a.resref == b.resref && SoundEffects(a) == SoundEffects(b);
}

bool SameSounds(const std::vector<LookSound>& a, const std::vector<LookSound>& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i) {
    if (!SameSound(a[i], b[i])) return false;
  }
  return true;
}

std::string SoundLine(const LookSound& sound) {
  return std::string("sound = ") + AnchorName(sound.anchor) + " " + Number(sound.at) + " " + sound.resref +
         SoundEffects(sound) + "\n";
}

// One `key=value` of a sound's effects into *sound; false and *why on a bad one.
bool ReadSoundEffect(const std::string& word, LookSound* sound, std::string* why) {
  const size_t eq = word.find('=');
  const std::string key = word.substr(0, eq), value = eq == std::string::npos ? "" : word.substr(eq + 1);
  if (key == "voice") {
    if (value != "male" && value != "female") {
      *why = "a sound's voice is male or female";
      return false;
    }
    sound->voice = value;
    return true;
  }
  struct Range {
    const char* key;
    float LookSound::*field;
    float low, high;
  };
  static const Range kRanges[] = {{"pitch", &LookSound::pitch, 0.5f, 2.0f},    {"shift", &LookSound::shift, -12.0f, 12.0f},
                                  {"muffle", &LookSound::muffle, 0.0f, 1.0f},  {"echo", &LookSound::echo, 0.0f, 0.9f},
                                  {"reverb", &LookSound::reverb, 0.0f, 1.0f},  {"volume", &LookSound::volume, 0.0f, 2.0f}};
  for (const Range& r : kRanges) {
    if (key != r.key) continue;
    char* end = nullptr;
    const float v = strtof(value.c_str(), &end);
    if (value.empty() || *end != '\0' || !(v >= r.low && v <= r.high)) {
      *why = std::string("a sound's ") + r.key + " is " + Number(r.low) + " to " + Number(r.high);
      return false;
    }
    sound->*r.field = v;
    return true;
  }
  *why = "a sound's effects are pitch, shift, muffle, echo, reverb, volume and voice - not '" + key + "'";
  return false;
}

// The flight's number keys (anim_flight.h's ranges), in the written order around flight_speedup.
struct FlightKey {
  const char* key;
  float FlightSettings::*field;
  float low, high;
};
const FlightKey kFlightKeys[] = {{"flight_speed", &FlightSettings::speed, 1.0f, 60.0f},
                                 {"flight_height", &FlightSettings::height, 0.0f, 10.0f},
                                 {"flight_rise", &FlightSettings::rise, 0.05f, 3.0f},
                                 {"flight_fall", &FlightSettings::fall, 0.1f, 0.9f}};
const FlightKey kDartKeys[] = {{"darts_fan", &FlightSettings::fan, 0.0f, 90.0f},
                               {"darts_stagger", &FlightSettings::stagger, 0.0f, 0.5f}};

bool ReadFlightNumber(const FlightKey& k, const std::string& value, LookParts* parts, std::string* why) {
  char* end = nullptr;
  const float v = strtof(value.c_str(), &end);
  if (value.empty() || *end != '\0' || !(v >= k.low && v <= k.high)) {
    *why = std::string(k.key) + " is " + Number(k.low) + " to " + Number(k.high);
    return false;
  }
  parts->flight.*k.field = v;
  return true;
}

// A flight key into *parts: false (and *why) on a bad value; *known = false when `key` isn't one.
bool ReadFlightKey(const std::string& key, const std::string& value, LookParts* parts, bool* known, std::string* why) {
  *known = true;
  if (key == "flight") {
    if (!FlightKindFromName(value, &parts->flight.kind)) {
      *why = "flight is homing, arc, straight or rise_dash";
      return false;
    }
    return true;
  }
  if (key == "flight_speedup") {
    if (value != "0" && value != "1") {
      *why = "flight_speedup is 0 or 1";
      return false;
    }
    parts->flight.speedup = value == "1";
    return true;
  }
  if (key == "launch") {
    if (value != "hand" && value != "head" && value != "ground") {
      *why = "launch is hand, head or ground";
      return false;
    }
    parts->launch = value;
    return true;
  }
  for (const FlightKey& k : kFlightKeys) {
    if (key == k.key) return ReadFlightNumber(k, value, parts, why);
  }
  for (const FlightKey& k : kDartKeys) {
    if (key == k.key) return ReadFlightNumber(k, value, parts, why);
  }
  *known = false;
  return false;
}

// The flight keys where `p` differs from `base` (the defaults' own, or a section's against the look's defaults).
std::string FlightLines(const LookParts& p, const LookParts& base) {
  const FlightSettings &f = p.flight, &b = base.flight;
  std::string out;
  if (f.kind != b.kind) out += std::string("flight = ") + FlightKindName(f.kind) + "\n";
  for (const FlightKey& k : kFlightKeys) {
    if (Number(f.*k.field) != Number(b.*k.field)) out += std::string(k.key) + " = " + Number(f.*k.field) + "\n";
  }
  if (f.speedup != b.speedup) out += std::string("flight_speedup = ") + (f.speedup ? "1" : "0") + "\n";
  for (const FlightKey& k : kDartKeys) {
    if (Number(f.*k.field) != Number(b.*k.field)) out += std::string(k.key) + " = " + Number(f.*k.field) + "\n";
  }
  if (p.launch != base.launch) out += "launch = " + p.launch + "\n";
  return out;
}

// The beam's keys where `p` differs from `base`, in the written order.
std::string BeamLines(const LookParts& p, const LookParts& base) {
  std::string out;
  if (p.beam != base.beam) out += "beam = " + std::to_string(p.beam) + "\n";
  if (Number(p.beam_for) != Number(base.beam_for)) out += "beam_for = " + Number(p.beam_for) + "\n";
  if (p.beam_from != base.beam_from) out += "beam_from = " + p.beam_from + "\n";
  if (Number(p.beam_stagger) != Number(base.beam_stagger)) out += "beam_stagger = " + Number(p.beam_stagger) + "\n";
  return out;
}

// A beam key into *parts: false (and *why) on a bad value; *known = false when `key` isn't one.
bool ReadBeamKey(const std::string& key, const std::string& value, LookParts* parts, bool* known, std::string* why) {
  *known = true;
  if (key == "beam_from") {
    if (value != "hand" && value != "chest") {
      *why = "beam_from is hand or chest";
      return false;
    }
    parts->beam_from = value;
    return true;
  }
  if (key == "beam_for" || key == "beam_stagger") {
    const bool hold = key == "beam_for";
    char* end = nullptr;
    const float v = strtof(value.c_str(), &end);
    const bool number = !value.empty() && *end == '\0';
    if (hold && number && v == 0.0f) {
      parts->beam_for = LookParts().beam_for;
      return true;
    }
    if (!number || !(hold ? v >= 0.1f && v <= 5.0f : v >= 0.0f && v <= 0.5f)) {
      *why = hold ? "beam_for is 0.1 to 5" : "beam_stagger is 0 to 0.5";
      return false;
    }
    (hold ? parts->beam_for : parts->beam_stagger) = v;
    return true;
  }
  *known = false;
  return false;
}

// A parts key (allowed in a section too). Returns false and sets *why when the line is bad; *known = false when the key
// isn't a parts key at all.
bool ReadPartsKey(const std::string& key, const std::string& value, bool* first_sound, LookParts* parts, bool* known,
                  std::string* why) {
  *known = true;
  if (key == "cast_vfx" || key == "missile" || key == "hit" || key == "leap_beam" || key == "beam") {
    int row = 0;
    if (!ParseRow(value, &row)) {
      *why = key + " must be a visualeffects row (0 = none)";
      return false;
    }
    (key == "cast_vfx" ? parts->cast_vfx
     : key == "missile" ? parts->missile
     : key == "hit"     ? parts->hit
     : key == "beam"    ? parts->beam
                        : parts->leap_beam) = row;
    return true;
  }
  if (key.compare(0, 5, "beam_") == 0) {
    const bool read = ReadBeamKey(key, value, parts, known, why);
    if (*known) return read;
    *known = true;  // (the flight's reader below says whether it is anything else)
  }
  if (key == "cast_vfx_at" || key == "cast_vfx_for") {
    if (!ParseSeconds(value, key == "cast_vfx_at" ? &parts->cast_vfx_at : &parts->cast_vfx_for)) {
      *why = key + " must be 0-10 s";
      return false;
    }
    return true;
  }
  if (key == "sound") {
    if (*first_sound) {
      parts->sounds.clear();
      *first_sound = false;
    }
    if (value == "none") return true;
    std::istringstream words(value);
    std::string anchor, at, resref, extra;
    words >> anchor >> at >> resref;
    LookSound sound;
    if (anchor == "cast") {
      sound.anchor = LookAnchor::kCast;
    } else if (anchor == "release") {
      sound.anchor = LookAnchor::kRelease;
    } else if (anchor == "hit") {
      sound.anchor = LookAnchor::kHit;
    } else {
      *why = "a sound is 'sound = <cast|release|hit> <seconds> <resref>'";
      return false;
    }
    if (!ParseSeconds(at, &sound.at)) {
      *why = "a sound's time must be 0-10 s";
      return false;
    }
    if (!IsResref(resref, 16)) {
      *why = "a sound's resref must be 1-16 of a-z, 0-9 and _";
      return false;
    }
    while (words >> extra) {
      if (!ReadSoundEffect(extra, &sound, why)) return false;
    }
    sound.resref = resref;
    parts->sounds.push_back(sound);
    return true;
  }
  if (key.compare(0, 6, "table.") == 0) {
    const std::string column = key.substr(6);
    if (!IsTableColumn(column)) {
      *why = column + " isn't a presentation column a look may set";
      return false;
    }
    if (!IsTableValue(value)) {
      *why = key + " must be one 2DA value (letters, digits, _ or ****)";
      return false;
    }
    parts->table[column] = value;
    return true;
  }
  return ReadFlightKey(key, value, parts, known, why);
}

}  // namespace

bool ReadSpellLook(const std::string& text, SpellLook* look, std::string* error) {
  SpellLook l;
  LookParts* parts = &l.parts;
  bool first_sound = false;  // the defaults' sounds accumulate; a section's first sound line clears its copy
  int section_row = 0;
  std::map<int, int> section_lines;
  std::istringstream in(text);
  std::string raw;
  int line_number = 0;
  auto fail = [&](const std::string& why) {  // line 0: the whole file
    if (error) *error = line_number ? "line " + std::to_string(line_number) + ": " + why : why;
    return false;
  };
  while (std::getline(in, raw)) {
    ++line_number;
    const std::string line = Trim(raw.substr(0, raw.find('#')));
    if (line.empty()) continue;
    if (line.front() == '[') {
      int row = 0;
      if (line.back() != ']' || !ParseRow(line.substr(1, line.size() - 2), &row) || row == 0) {
        return fail("a section is '[<spells.2da row>]'");
      }
      if (l.variants.count(row)) return fail("a second [" + std::to_string(row) + "] section");
      l.variants[row] = l.parts;
      parts = &l.variants[row];
      first_sound = true;
      section_row = row;
      section_lines[row] = line_number;
      continue;
    }
    const size_t equals = line.find('=');
    if (equals == std::string::npos) return fail("no '='");
    const std::string key = Trim(line.substr(0, equals));
    const std::string value = Trim(line.substr(equals + 1));
    bool known = false;
    std::string why;
    if (ReadPartsKey(key, value, &first_sound, parts, &known, &why)) continue;
    if (known) return fail(why);
    if (section_row) return fail(key + " can't vary by row (only the parts can)");
    if (key == "name") {
      if (!IsResref(value, 32)) return fail("the name must be 1-32 of a-z, 0-9 and _");
      l.name = value;
    } else if (key == "clip" || key == "clip_base" || key == "conj_clip") {
      const bool none = key == "clip" && value == kNoClip;  // the Animation card's None (AS-11): no recipe is called that
      if (!value.empty() && !none && !IsResref(value, 16)) {
        return fail(key + (key == "clip" ? " must be (none) or 1-16 of a-z, 0-9 and _" : " must be 1-16 of a-z, 0-9 and _"));
      }
      (key == "clip" ? l.clip : key == "clip_base" ? l.clip_base : l.conj_clip) = value;
    } else if (key == "conj_clip_base") {
      if (value != "conjure1" && value != "conjure2") return fail("conj_clip_base is conjure1 (hand) or conjure2 (head)");
      l.conj_clip_base = value;
    } else if (key == "rows") {
      std::istringstream words(value);
      std::string word;
      std::set<int> seen;
      l.rows.clear();
      while (words >> word) {
        int row = 0;
        if (!ParseRow(word, &row) || row == 0 || !seen.insert(row).second) {
          return fail("rows are spells.2da rows, each once");
        }
        l.rows.push_back(row);
      }
    } else if (key == "rule_at" || key == "clip_seconds" || key == "release" || key == "leap_for" ||
               key == "leap_after") {
      float* target = key == "rule_at"        ? &l.rule_at
                      : key == "clip_seconds" ? &l.clip_seconds
                      : key == "release"      ? &l.release
                      : key == "leap_for"     ? &l.leap_for
                                              : &l.leap_after;
      if (!ParseSeconds(value, target)) return fail(key + " must be 0-10 s");
    } else {
      return fail("unknown key '" + key + "'");
    }
  }
  line_number = 0;
  if (l.name.empty()) return fail("a look needs a name");
  if (l.rows.empty()) return fail("a look needs rows (the spells.2da rows it dresses)");
  if (l.release < l.rule_at) {
    return fail("the release (" + Number(l.release) + " s) comes before the rule runs (" + Number(l.rule_at) + " s)");
  }
  for (const auto& section : section_lines) {
    if (std::find(l.rows.begin(), l.rows.end(), section.first) == l.rows.end()) {
      line_number = section.second;
      return fail("a section for row " + std::to_string(section.first) + ", which the look's rows don't list");
    }
  }
  const char* const both = "a look has a missile or a beam, not both (missile = 0 with a beam)";
  if (l.parts.missile && l.parts.beam) return fail(both);
  for (const auto& section : section_lines) {
    const LookParts& v = l.variants[section.first];
    if (v.missile && v.beam) {
      line_number = section.second;
      return fail(both);
    }
  }
  *look = l;
  return true;
}

std::string WriteSpellLook(const SpellLook& look) {
  std::string out = "# nwn5e spell look - key = value\n";
  out += "name = " + look.name + "\n";
  out += "rows =";
  for (int row : look.rows) out += " " + std::to_string(row);
  out += "\n";
  out += "rule_at = " + Number(look.rule_at) + "\n";
  if (!look.conj_clip.empty()) {
    out += "conj_clip = " + look.conj_clip + "\n";
    out += "conj_clip_base = " + look.conj_clip_base + "\n";
  }
  if (!look.clip.empty()) {
    out += "clip = " + look.clip + "\n";
    out += "clip_base = " + look.clip_base + "\n";
    out += "clip_seconds = " + Number(look.clip_seconds) + "\n";
  }
  out += "release = " + Number(look.release) + "\n";
  out += "leap_for = " + Number(look.leap_for) + "\n";
  out += "leap_after = " + Number(look.leap_after) + "\n";
  const LookParts& d = look.parts;
  if (d.cast_vfx != 0) {
    out += "cast_vfx = " + std::to_string(d.cast_vfx) + "\n";
    out += "cast_vfx_at = " + Number(d.cast_vfx_at) + "\n";
    out += "cast_vfx_for = " + Number(d.cast_vfx_for) + "\n";
  }
  out += "missile = " + std::to_string(d.missile) + "\n";
  out += "hit = " + std::to_string(d.hit) + "\n";
  out += "leap_beam = " + std::to_string(d.leap_beam) + "\n";
  out += FlightLines(d, LookParts());
  out += BeamLines(d, LookParts());
  for (const LookSound& sound : d.sounds) out += SoundLine(sound);
  for (const auto& cell : d.table) out += "table." + cell.first + " = " + cell.second + "\n";
  for (const auto& variant : look.variants) {
    const LookParts& v = variant.second;
    std::string keys;
    // Against the defaults as the reader sees them: their timing isn't written without a cast effect, so it reads 0.
    const float d_at = d.cast_vfx ? d.cast_vfx_at : 0.0f, d_for = d.cast_vfx ? d.cast_vfx_for : 0.0f;
    if (v.cast_vfx != d.cast_vfx) keys += "cast_vfx = " + std::to_string(v.cast_vfx) + "\n";
    if (Number(v.cast_vfx_at) != Number(d_at)) keys += "cast_vfx_at = " + Number(v.cast_vfx_at) + "\n";
    if (Number(v.cast_vfx_for) != Number(d_for)) keys += "cast_vfx_for = " + Number(v.cast_vfx_for) + "\n";
    if (v.missile != d.missile) keys += "missile = " + std::to_string(v.missile) + "\n";
    if (v.hit != d.hit) keys += "hit = " + std::to_string(v.hit) + "\n";
    if (v.leap_beam != d.leap_beam) keys += "leap_beam = " + std::to_string(v.leap_beam) + "\n";
    keys += FlightLines(v, d);
    keys += BeamLines(v, d);
    if (!SameSounds(v.sounds, d.sounds)) {
      if (v.sounds.empty()) keys += "sound = none\n";
      for (const LookSound& sound : v.sounds) keys += SoundLine(sound);
    }
    for (const auto& cell : v.table) {
      const auto same = d.table.find(cell.first);
      if (same == d.table.end() || same->second != cell.second) {
        keys += "table." + cell.first + " = " + cell.second + "\n";
      }
    }
    if (keys.empty()) continue;  // the same as the defaults: nothing to say
    out += "\n[" + std::to_string(variant.first) + "]\n" + keys;
  }
  return out;
}

const LookParts& LookPartsFor(const SpellLook& look, int row) {
  const auto found = look.variants.find(row);
  return found == look.variants.end() ? look.parts : found->second;
}

bool LookFlies(const SpellLook& look, int row) {
  const LookParts& parts = LookPartsFor(look, row);
  return parts.missile != 0 || parts.beam != 0;
}

float LookShotStart(const LookParts& parts, int shot) {
  return parts.beam ? parts.beam_stagger * static_cast<float>(shot) : FlightStart(parts.flight, shot);
}

SpellLook LookOnCaster(const SpellLook& look) {
  SpellLook on = look;
  on.parts.missile = on.parts.beam = 0;
  for (auto& [row, parts] : on.variants) parts.missile = parts.beam = 0;
  if (LookStill(look)) {  // no gesture on oneself: nothing to swap
    on.clip.clear();
    on.conj_clip.clear();
  }
  return on;
}

bool LookStill(const SpellLook& look) { return look.clip == kNoClip; }

std::vector<std::pair<std::string, std::string>> LookClipSwaps(const SpellLook& look) {
  std::vector<std::pair<std::string, std::string>> swaps;
  if (LookStill(look)) {
    for (const char* base : {"conjure1", "conjure2"}) swaps.emplace_back(base, kStillAnimation);
    swaps.emplace_back(look.clip_base, kStillAnimation);
    return swaps;
  }
  if (!look.conj_clip.empty()) swaps.emplace_back(look.conj_clip_base, look.conj_clip);
  if (!look.clip.empty()) swaps.emplace_back(look.clip_base, look.clip);
  return swaps;
}

float MirvFlightSeconds(float metres) {
  if (!(metres > 0.0f)) return 0.0f;
  return metres / std::max(1.0f, 3.0f * std::log(metres) + 2.0f);
}

LookTiming LookHitTiming(const SpellLook& look, const LookParts& parts, float since_cast, float metres) {
  return LookFlightTiming(look, since_cast, parts.missile ? MirvFlightSeconds(metres) : 0.0f);
}

LookTiming LookFlightTiming(const SpellLook& look, float since_cast, float flight_seconds) {
  LookTiming timing;
  timing.late = since_cast > look.release;
  timing.release_in = std::max(0.0f, look.release - since_cast);
  timing.hit_in = timing.release_in + flight_seconds;
  return timing;
}

FlightPoint LaunchPoint(FlightPoint caster, FlightPoint target, const std::string& launch) {
  if (launch == "head") return {caster.x, caster.y, caster.z + 1.8f};
  const float dx = target.x - caster.x, dy = target.y - caster.y, ground = std::sqrt(dx * dx + dy * dy);
  const float ux = ground < 0.001f ? 1.0f : dx / ground, uy = ground < 0.001f ? 0.0f : dy / ground;
  return {caster.x + ux * 0.3f, caster.y + uy * 0.3f, caster.z + (launch == "ground" ? 0.1f : 1.3f)};
}

namespace {

std::string Seconds(float value) {
  char text[32];
  snprintf(text, sizeof text, "%.2f", std::max(0.0f, value));
  return text;
}

std::string Object(uint32_t id) {
  char text[48];
  snprintf(text, sizeof text, "StringToObject(\"%x\")", id);
  return text;
}

// `on` null: OBJECT_SELF. A voice line plays only for that voice: the caster's (OBJECT_SELF of the chunk).
std::string Sound(const char* on, float at, const std::string& resref, const std::string& voice = "") {
  const std::string play = "DelayCommand(" + Seconds(at) + ", PlaySound(\"" + resref + "\"))";
  const std::string when =
      voice.empty() ? "" : std::string("if (GetGender(OBJECT_SELF) == ") + (voice == "female" ? "GENDER_FEMALE" : "GENDER_MALE") + ") ";
  return when + (on ? std::string("AssignCommand(") + on + ", " + play + ");\n" : play + ";\n");
}

std::string Instant(float at, int row) {
  return "DelayCommand(" + Seconds(at) + ", ApplyEffectToObject(DURATION_TYPE_INSTANT, EffectVisualEffect(" +
         std::to_string(row) + "), t));\n";
}

}  // namespace

std::string LookCastScript(const LookParts& parts) {
  std::string code;
  if (parts.cast_vfx) {
    const std::string effect = "EffectVisualEffect(" + std::to_string(parts.cast_vfx) + ")";
    code += "DelayCommand(" + Seconds(parts.cast_vfx_at) + ", ApplyEffectToObject(" +
            (parts.cast_vfx_for > 0.0f ? "DURATION_TYPE_TEMPORARY, " + effect + ", OBJECT_SELF, " +
                                             Seconds(parts.cast_vfx_for)
                                       : "DURATION_TYPE_INSTANT, " + effect + ", OBJECT_SELF") +
            "));\n";
  }
  for (const LookSound& sound : parts.sounds) {
    if (sound.anchor == LookAnchor::kCast && !SoundHasEffects(sound)) code += Sound(nullptr, sound.at, sound.resref, sound.voice);
  }
  return code;
}

namespace {

// The missile and the release, then - a hit - the hit effect and the `hit` sounds; a miss fizzles without them.
std::string ArrivalScript(const LookParts& parts, uint32_t target, const LookTiming& timing, bool hits) {
  std::string code = "object t = " + Object(target) + ";\n";
  if (parts.missile) code += Instant(timing.release_in, parts.missile);  // 0 when the flight carries it (LookFlown)
  if (parts.beam) {  // the caster's body node to the target, held beam_for; a miss goes past it (EffectBeam's miss flag)
    code += "DelayCommand(" + Seconds(timing.release_in) + ", ApplyEffectToObject(DURATION_TYPE_TEMPORARY, EffectBeam(" +
            std::to_string(parts.beam) + ", OBJECT_SELF, " +
            (parts.beam_from == "chest" ? "BODY_NODE_CHEST" : "BODY_NODE_HAND") + (hits ? "" : ", TRUE") + "), t, " +
            Seconds(parts.beam_for) + "));\n";
  }
  if (parts.hit && hits) code += Instant(timing.hit_in, parts.hit);
  for (const LookSound& sound : parts.sounds) {
    if (SoundHasEffects(sound)) continue;  // the sound player's (LookHitCues / LookMissCues)
    if (sound.anchor == LookAnchor::kRelease) code += Sound(nullptr, timing.release_in + sound.at, sound.resref, sound.voice);
    if (sound.anchor == LookAnchor::kHit && hits) code += Sound("t", timing.hit_in + sound.at, sound.resref, sound.voice);
  }
  return code;
}

// The leap's beam, then - a hit - its hit effect and the `hit` sounds.
std::string LeapScript(const LookParts& parts, float leap_for, uint32_t from, uint32_t to, float beam_in, float hit_in,
                       bool hits) {
  std::string code = "object t = " + Object(to) + ";\n";
  if (parts.leap_beam) {
    code += "DelayCommand(" + Seconds(beam_in) + ", ApplyEffectToObject(DURATION_TYPE_TEMPORARY, EffectBeam(" +
            std::to_string(parts.leap_beam) + ", " + Object(from) + ", BODY_NODE_CHEST), t, " + Seconds(leap_for) +
            "));\n";
  }
  if (!hits) return code;
  if (parts.hit) code += Instant(hit_in, parts.hit);
  for (const LookSound& sound : parts.sounds) {
    if (sound.anchor == LookAnchor::kHit && !SoundHasEffects(sound)) code += Sound("t", hit_in + sound.at, sound.resref, sound.voice);
  }
  return code;
}

}  // namespace

std::string LookHitScript(const LookParts& parts, uint32_t target, const LookTiming& timing) {
  return ArrivalScript(parts, target, timing, true);
}

std::string LookMissScript(const LookParts& parts, uint32_t target, const LookTiming& timing) {
  return ArrivalScript(parts, target, timing, false);
}

std::string LookLeapScript(const LookParts& parts, float leap_for, uint32_t from, uint32_t to, float beam_in,
                           float hit_in) {
  return LeapScript(parts, leap_for, from, to, beam_in, hit_in, true);
}

std::string LookLeapMissScript(const LookParts& parts, float leap_for, uint32_t from, uint32_t to, float beam_in) {
  return LeapScript(parts, leap_for, from, to, beam_in, 0.0f, false);
}

std::string LookRowCheckScript(int row) {
  return "SetLocalString(OBJECT_SELF, \"n5look_row\", Get2DAString(\"visualeffects\", \"Type_FD\", " +
         std::to_string(row) + "));\n";
}

std::string LookDistanceScript(uint32_t target) {
  return "SetLocalString(OBJECT_SELF, \"n5look_d\", FloatToString(GetDistanceBetween(OBJECT_SELF, " + Object(target) +
         "), 0, 3));\n";
}

std::string LookPlacesScript(uint32_t target) {
  return "vector a = GetPosition(OBJECT_SELF);\nvector b = GetPosition(" + Object(target) + ");\n" +
         "SetLocalString(OBJECT_SELF, \"n5look_p\", FloatToString(a.x, 0, 3) + \" \" + FloatToString(a.y, 0, 3) + \" \" + "
         "FloatToString(a.z, 0, 3) + \" \" + FloatToString(b.x, 0, 3) + \" \" + FloatToString(b.y, 0, 3) + \" \" + "
         "FloatToString(b.z, 0, 3));\n";
}

std::string LookProgfxScript(int row) {
  return "SetLocalString(OBJECT_SELF, \"n5look_pfx\", Get2DAString(\"visualeffects\", \"ProgFX_Impact\", " +
         std::to_string(row) + "));\n";
}

LookParts LookFlown(const LookParts& parts) {
  LookParts flown = parts;
  flown.missile = 0;
  return flown;
}

bool ReadPlaces(const std::string& text, FlightPoint* caster, FlightPoint* target) {
  std::istringstream in(text);
  FlightPoint a, b;
  if (!(in >> a.x >> a.y >> a.z >> b.x >> b.y >> b.z)) return false;
  *caster = a;
  *target = b;
  return true;
}

}  // namespace data
