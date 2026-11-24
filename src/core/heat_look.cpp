// Heat Metal's look (owner, 2026-11-24, on 0.99.141's S2-25c: "the wepon doesn change, at all, can it get a red hue? we
// don't need a light on the axe, just a change of its color"): the heated object itself turns red-hot while the spell
// lasts - a weapon or a shield in a hand, armour, a weapon lying where it fell - and back when it ends, no light and no
// flames. rules_spells2024.cpp says where the object is (rules::HeatMetalLook) and publishes it here by caster; the
// client tints that model after a client creature's update (stealth_ghost.cpp's hook) - the holder's or wearer's own,
// and once a tick for all.
//
// How the client draws it (read from nwmain.exe 89.8193.37, named from nwmain-linux's symbols):
// - A model (Gob) has a colour shift (+0xfc, RGB; its alpha +0x108) that multiplies its light, and an illumination
//   (+0x110, RGB) its shaders add to the light (inc_lighting: TotalLight = materialFrontEmissive + ..., the texture
//   times it) - Gob::SetColorShifting (vtable +0x178) and Gob::SetIllumination (+0x180), exported; with `propagate`
//   they pass on to the models attached to it (PropagateColorShifting / Illumination). So a red-orange illumination
//   makes the object's own texture glow red-orange, its bright metal most, and the shift reddens the rest of its light:
//   rules::HeatTintOver.
// - An item has one model of its own, in the hand or on the ground: CNWCAnimBaseWield::ShowWieldedItems (rva 0x99cf50)
//   attaches the wielded item's own model - the client item's CNWCObject part (+0x48) -> GetModel(0xff) (vtable
//   +0x140: its animation object +0x78 -> +0xc8) - to the body. A composite weapon's parts hang off that model
//   (CNWCAnimBaseItemComp: "part2" ... "part5" attached at its root), given its tint too. Found by the item's id:
//   the client app's object array (CGameObjectArray::GetGameObject, exported; the client id is the server's with bit 31
//   set) gives the item's CNWCObject part (type 6), as the engine's own lookups (0x6d82a0, 0x6abc80) do.
// - Armour has no model of its own: a part-based body's armour pieces are appended into the body model
//   (CNWCAnimBaseParts::LoadModel, Gob::Append), the client object's animation object (+0x78) -> its model (+0xc8),
//   as stealth_ghost.cpp reads it; the head ("head"), the held items and the cloak are models of their own, the robe
//   ("robe") too. Worn (owner, 2026-11-24: "armor: 1. try B"): only the armour's metal colour layers turn red-hot.
//   Each body part is dyed by CNWCAnimBaseParts::ReplaceTexture (0x99eef0) through Gob::ReplaceTextureSubtree (Gob
//   vtable +0x68, exported): the part's node, its PLT and ten colours (NWN's layers: skin, hair, metal 1 and 2, cloth 1
//   and 2, leather 1 and 2, tattoo 1 and 2; "Bad palette (scheme) info" for any other count), each colour a row of the
//   palettes' atlas (glImageBasic: PLTscheme = (row + 0.5) / the atlas height; Material::ReplaceTexturePLT keeps them
//   as row / 1792 - seven palettes of 256 rows), drawn by fs_pltgen. Hooked here, every such dye is kept (the model,
//   node, PLT and colours) and, for a heated wearer's body or robe, made with both metal layers on the first metal
//   palette's red-hot row (rules::HeatMetalColours); heating dyes its kept parts again that way, the end again with
//   the engine's own colours - exactly. Skin, hair, cloth, leather and tattoos keep theirs. A body with no dyed parts
//   (an appearance without parts) gets the whole-body tint instead: the body model tinted, not passed on.
// - The body passes its values on to what's attached (a hover's highlight, a fade), over a held item's tint: what the
//   engine sets is kept as the model's own (its base) and the tint put back over it; the base is put back at the end.
// - Why not the script commands: ReplaceObjectTexture on a creature reaches its body, head, tail, wings and cloak
//   (CNWCAnimBase / ...TW / ...Head / ...Parts ReplaceTexture: CNWCAnimBaseWield has none) - never the wielded items -
//   and an item's texture list goes only with its own object update, not with the appearance of the creature holding
//   it (AddItemAppearanceToMessage); SetTextureOverride swaps a texture for every model that uses it, for every player;
//   SetMaterialShaderUniform* needs a material that declares the parameter, which the game's weapons don't have.
// Everything is checked before a write: the animation object by its RTTI, each model by its vtable (Gob's), the setter
// slots against the exports at load; a missing piece skips the look (logged), never writes blind.

#include <windows.h>

#include <math.h>
#include <stdint.h>
#include <string.h>

#include <atomic>
#include <vector>

#include "config.h"
#include "creature.h"
#include "ee_layout.h"
#include "hooks.h"
#include "log.h"
#include "rules/spells2024.h"

namespace {

using rules::HeatLook;

// --- What the server publishes: each caster's heated object - where it shows, its holder or wearer (0 on the ground),
// the item.
struct Published {
  std::atomic<uint32_t> caster{0};
  std::atomic<uint32_t> holder{0};
  std::atomic<uint32_t> item{0};
  std::atomic<int> look{0};
};
constexpr int kPublished = 8;
Published g_published[kPublished];

HeatLook LookOf(const Published& p) { return p.caster.load() ? static_cast<HeatLook>(p.look.load()) : HeatLook::kNone; }

bool AnyPublished() {
  for (const Published& p : g_published) {
    if (LookOf(p) != HeatLook::kNone) return true;
  }
  return false;
}

// --- The client.
constexpr size_t kClientObjectAnim = 0x78;  // CNWCObject -> its animation object
constexpr size_t kAnimModel = 0xc8;         // -> its model (Gob): GetModel(0xff)
constexpr size_t kGobName = 0x24;           // char[] (Gob::GetName)
constexpr size_t kGobAttached = 0x4a8;      // Gob** (Gob::AddAttachment)
constexpr size_t kGobAttachedCount = 0x4b0;  // int32
constexpr size_t kGobShift = 0xfc;          // float[3] (Gob::SetColorShifting)
constexpr size_t kGobAlpha = 0x108;         // float
constexpr size_t kGobGlow = 0x110;          // float[3] (Gob::SetIllumination)
constexpr int kSetColorShiftingSlot = 0x178 / 8;
constexpr int kSetIlluminationSlot = 0x180 / 8;
constexpr size_t kClientAppInternal = 0x8;  // CClientExoApp -> its internal object
constexpr size_t kInternalObjects = 0x28;   // -> its CGameObjectArray
constexpr uint32_t kClientIdBit = 0x80000000u;
constexpr int kMaxAttached = 256;
constexpr const char* kSetColorShifting = "?SetColorShifting@Gob@@UEAAXVVector@@MH@Z";
constexpr const char* kSetIllumination = "?SetIllumination@Gob@@UEAAXVVector@@H@Z";
constexpr const char* kGetGameObject = "?GetGameObject@CGameObjectArray@@QEAAEIPEAPEAVCGameObject@@@Z";
constexpr const char* kAppManager = "?g_pAppManager@@3PEAVCAppManager@@EA";

using ColorShiftFn = void (*)(void* gob, const float* colour, float alpha, int propagate);
using IlluminationFn = void (*)(void* gob, const float* colour, int propagate);
using GetGameObjectFn = uint8_t (*)(void* array, uint32_t id, void** object);

uintptr_t g_gob_vtable = 0;
GetGameObjectFn g_get_object = nullptr;
void** g_app_manager = nullptr;
uintptr_t g_image_begin = 0, g_image_end = 0;

// One model the client tinted (the client's thread only): an item's own (owner the item), or a wearer's body (owner
// the wearer). Pointers are compared, never followed: each tint finds its model afresh.
struct Tinted {
  uint32_t owner = 0;  // the server's id
  bool worn = false;
  void* gob = nullptr;
  float base_shift[3] = {1.0f, 1.0f, 1.0f};  // its own values: what it had, or what the engine set since
  float base_glow[3] = {0.0f, 0.0f, 0.0f};
  float wrote_shift[3] = {0.0f, 0.0f, 0.0f};
  float wrote_glow[3] = {0.0f, 0.0f, 0.0f};
  bool base_known = false;
  uint64_t seen = 0;  // GetTickCount64 at its last tint
};
constexpr int kTinted = 16;
Tinted g_tinted[kTinted];
int g_tinted_count = 0;
bool g_logged_body = false, g_logged_item = false;

const char* LookName(HeatLook look) {
  switch (look) {
    case HeatLook::kMainHand: return "weapon in the main hand";
    case HeatLook::kOffHand: return "weapon or shield in the off hand";
    case HeatLook::kWorn: return "armour";
    case HeatLook::kGround: return "dropped weapon";
    default: return "nothing";
  }
}

bool Readable(const void* at, size_t size) {
  if (!at) return false;
  MEMORY_BASIC_INFORMATION info{};
  if (!VirtualQuery(at, &info, sizeof(info)) || info.State != MEM_COMMIT) return false;
  if (info.Protect & (PAGE_GUARD | PAGE_NOACCESS)) return false;
  const DWORD readable = PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE |
                         PAGE_EXECUTE_WRITECOPY;
  if (!(info.Protect & readable)) return false;
  const uintptr_t end = reinterpret_cast<uintptr_t>(info.BaseAddress) + info.RegionSize;
  return reinterpret_cast<uintptr_t>(at) + size <= end;
}

bool IsGob(const void* object) { return object && g_gob_vtable && Field<uintptr_t>(object, 0) == g_gob_vtable; }

void* Virtual(void* object, int slot) { return reinterpret_cast<void* const*>(Field<void*>(object, 0))[slot]; }

void ReadShift(const void* gob, float* rgb) { memcpy(rgb, static_cast<const uint8_t*>(gob) + kGobShift, 12); }
void ReadGlow(const void* gob, float* rgb) { memcpy(rgb, static_cast<const uint8_t*>(gob) + kGobGlow, 12); }

bool Same(const float* a, const float* b) {
  for (int i = 0; i < 3; ++i) {
    if (fabsf(a[i] - b[i]) > 0.002f) return false;
  }
  return true;
}

// The model's shift (keeping its alpha) and illumination, set only where they differ; `propagate`: passed on to the
// models attached to it (a composite weapon's parts).
void Paint(void* gob, const float* shift, const float* glow, int propagate) {
  float now[3];
  ReadShift(gob, now);
  if (!Same(now, shift)) {
    reinterpret_cast<ColorShiftFn>(Virtual(gob, kSetColorShiftingSlot))(gob, shift, Field<float>(gob, kGobAlpha),
                                                                          propagate);
  }
  ReadGlow(gob, now);
  if (!Same(now, glow)) reinterpret_cast<IlluminationFn>(Virtual(gob, kSetIlluminationSlot))(gob, glow, propagate);
}

// The model attached to `body` with that name, or null.
void* Attached(void* body, const char* name) {
  void* const* list = Field<void* const*>(body, kGobAttached);
  const int count = Field<int32_t>(body, kGobAttachedCount);
  if (!list || count <= 0 || count > kMaxAttached) return nullptr;
  for (int i = 0; i < count; ++i) {
    void* gob = list[i];
    if (IsGob(gob) && strncmp(static_cast<const char*>(gob) + kGobName, name, 32) == 0) return gob;
  }
  return nullptr;
}

// A composite weapon's other parts hang off its model ("part2" ... "part5", attached at its root by
// CNWCAnimBaseItemComp): given the same values, not left to the engine's passing on.
void PaintAttached(void* gob, const float* shift, const float* glow) {
  void* const* list = Field<void* const*>(gob, kGobAttached);
  const int count = Field<int32_t>(gob, kGobAttachedCount);
  if (!list || count <= 0 || count > kMaxAttached) return;
  for (int i = 0; i < count; ++i) {
    if (IsGob(list[i])) Paint(list[i], shift, glow, 1);
  }
}

void* BodyOf(void* client_creature) {
  void* anim = Field<void*>(client_creature, kClientObjectAnim);
  void* model = anim ? Field<void*>(anim, kAnimModel) : nullptr;
  if (IsGob(model)) return model;
  if (model && !g_logged_body) {
    g_logged_body = true;
    Log("heat look: a body model %p isn't a model the look knows (vtable %p) - not tinted", model,
        reinterpret_cast<void*>(Field<uintptr_t>(model, 0)));
  }
  return nullptr;
}

// An item's own model, in a hand or on the ground, by its id; null when the client hasn't it.
void* ItemModel(uint32_t item) {
  if (!item || !g_get_object || !g_app_manager || !*g_app_manager) return nullptr;
  void* client = Field<void*>(*g_app_manager, 0);
  void* internal = client ? Field<void*>(client, kClientAppInternal) : nullptr;
  void* objects = internal ? Field<void*>(internal, kInternalObjects) : nullptr;
  if (!objects) return nullptr;
  void* object = nullptr;  // the item's CNWCObject part
  if (g_get_object(objects, item | kClientIdBit, &object) != 0 || !object) return nullptr;
  if (Field<uint8_t>(object, ee::kGameObjectType) != ee::kObjectTypeItem) return nullptr;
  if (!Readable(static_cast<uint8_t*>(object) + kClientObjectAnim, 8)) return nullptr;
  void* anim = Field<void*>(object, kClientObjectAnim);
  if (!Readable(anim, kAnimModel + 8)) return nullptr;
  // Its animation object by its RTTI (a CNWCAnimBase...), then its model by its vtable.
  const uintptr_t vtable = Field<uintptr_t>(anim, 0);
  bool anim_ok = vtable > g_image_begin + 8 && vtable < g_image_end;
  if (anim_ok) {
    const uintptr_t locator = reinterpret_cast<const uintptr_t*>(vtable)[-1];
    anim_ok = locator > g_image_begin && locator + 24 < g_image_end;
    if (anim_ok) {
      const uint32_t type = reinterpret_cast<const uint32_t*>(locator)[3];
      anim_ok = g_image_begin + type + 0x30 < g_image_end &&
                strncmp(reinterpret_cast<const char*>(g_image_begin + type + 0x10), ".?AVCNWCAnimBase", 16) == 0;
    }
  }
  if (!anim_ok) {
    if (!g_logged_item) {
      g_logged_item = true;
      Log("heat look: item 0x%08X's animation object %p isn't one the look knows - not tinted", item, anim);
    }
    return nullptr;
  }
  void* model = Field<void*>(anim, kAnimModel);
  return Readable(model, 8) && IsGob(model) ? model : nullptr;
}

Tinted* Find(uint32_t owner, bool worn) {
  for (Tinted& t : g_tinted) {
    if (t.owner == owner && t.worn == worn) return &t;
  }
  return nullptr;
}

Tinted* FindOrAdd(uint32_t owner, bool worn) {
  if (Tinted* t = Find(owner, worn)) return t;
  for (Tinted& t : g_tinted) {
    if (!t.owner) {
      t = Tinted{};
      t.owner = owner;
      t.worn = worn;
      ++g_tinted_count;
      return &t;
    }
  }
  return nullptr;
}

void Forget(Tinted* t) {
  *t = Tinted{};
  --g_tinted_count;
}

// The tint over the model's own values: what it had, or what the engine set since the last tint (a hover, a fade, its
// body's passed on), is its base.
void TintOwn(Tinted* t, void* gob, int propagate, uint64_t now) {
  float shift[3], glow[3];
  ReadShift(gob, shift);
  ReadGlow(gob, glow);
  if (!t->base_known || t->gob != gob) {
    memcpy(t->base_shift, shift, sizeof(shift));
    memcpy(t->base_glow, glow, sizeof(glow));
    t->base_known = true;
  } else {
    if (!Same(shift, t->wrote_shift)) memcpy(t->base_shift, shift, sizeof(shift));
    if (!Same(glow, t->wrote_glow)) memcpy(t->base_glow, glow, sizeof(glow));
  }
  const rules::HeatTint tint = rules::HeatTintOver(t->base_shift, t->base_glow);
  Paint(gob, tint.shift, tint.glow, propagate);
  memcpy(t->wrote_shift, tint.shift, sizeof(tint.shift));
  memcpy(t->wrote_glow, tint.glow, sizeof(tint.glow));
  t->gob = gob;
  t->seen = now;
}

// An item's own model red-hot (in a hand, or on the ground).
void TintItem(const Published& p, uint64_t now) {
  const uint32_t item = p.item.load();
  void* model = ItemModel(item);
  if (!model) return;
  Tinted* t = FindOrAdd(item, false);
  if (!t) return;
  if (t->gob != model) Log("heat look: item 0x%08X, the %s, red-hot (model %p)", item, LookName(LookOf(p)), model);
  TintOwn(t, model, 1, now);
  PaintAttached(model, t->wrote_shift, t->wrote_glow);
}

// A wearer's body red-hot (its armour pieces), and its robe; not passed on to the head, the held items, the cloak.
void TintWorn(uint32_t wearer, void* body, uint64_t now) {
  Tinted* t = FindOrAdd(wearer, true);
  if (!t) return;
  void* robe = Attached(body, rules::kHeatLookRobe);
  if (t->gob != body) {
    Log("heat look: 0x%08X's armour red-hot (its body's model %p%s)", wearer, body, robe ? ", its robe" : "");
  }
  TintOwn(t, body, 0, now);
  if (robe) {
    const rules::HeatTint tint = rules::HeatTintOver(t->base_shift, t->base_glow);
    Paint(robe, tint.shift, tint.glow, 1);
  }
}

bool WantedItem(uint32_t item) {
  for (const Published& p : g_published) {
    if (rules::HeatLookOnItem(LookOf(p)) && p.item.load() == item) return true;
  }
  return false;
}

bool WantedWorn(uint32_t wearer) {
  for (const Published& p : g_published) {
    if (LookOf(p) == HeatLook::kWorn && p.holder.load() == wearer) return true;
  }
  return false;
}

// Back to its own values: an item's model found again by its id, a body by its creature's update.
void Restore(Tinted* t, void* model) {
  if (model && model == t->gob && t->base_known) {
    Paint(model, t->base_shift, t->base_glow, t->worn ? 0 : 1);
    if (t->worn) {
      if (void* robe = Attached(model, rules::kHeatLookRobe)) Paint(robe, t->base_shift, t->base_glow, 1);
    } else {
      PaintAttached(model, t->base_shift, t->base_glow);
    }
    Log("heat look: %s 0x%08X back to normal", t->worn ? "the armour of" : "item", t->owner);
  }
  Forget(t);
}

// --- Armour: its metal colour layers red-hot (owner, 2026-11-24: "armor: 1. try B").
constexpr const char* kReplaceSubtree = "?ReplaceTextureSubtree@Gob@@UEAAHPEBD0HPEAG@Z";
constexpr int kReplaceSubtreeSlot = 0x68 / 8;
using SubtreeFn = int (*)(void* gob, const char* node, const char* plt, int count, uint16_t* colours);
SubtreeFn g_subtree = nullptr;  // the engine's, past the hook

// One part's dye as the engine last made it (every one, the client's thread only): its model, node, PLT and colours;
// `hot`: drawn now with its metal red-hot.
struct PartDye {
  void* gob = nullptr;
  char node[24] = {};
  char plt[24] = {};
  uint16_t colours[rules::kPltLayers] = {};
  bool hot = false;
  uint64_t at = 0;  // GetTickCount64 at the engine's last dye of it
};
constexpr size_t kMaxDyes = 2048;
std::vector<PartDye> g_dyes;

// A heated wearer's model (its body, its robe) and when the wearer was last seen in it: a dye of a model seen within
// kHotFresh is made red-hot; one not seen for a while (gone, another area) isn't, and is forgotten.
struct HotModel {
  void* gob = nullptr;
  uint32_t wearer = 0;
  uint64_t seen = 0;
};
constexpr int kHotModels = 16;
HotModel g_hot[kHotModels];
constexpr uint64_t kHotFresh = 500;
uint32_t g_logged_tint[8] = {};  // wearers whose whole-body tint was logged

bool Hot(const void* gob, uint64_t now) {
  for (const HotModel& h : g_hot) {
    if (h.gob && h.gob == gob && now - h.seen <= kHotFresh) return true;
  }
  return false;
}

void MarkHot(void* gob, uint32_t wearer, uint64_t now) {
  HotModel* free_slot = nullptr;
  for (HotModel& h : g_hot) {
    if (h.gob == gob) {
      h.wearer = wearer;
      h.seen = now;
      return;
    }
    if (!free_slot && (!h.gob || now - h.seen > 4000)) free_slot = &h;
  }
  if (free_slot) *free_slot = HotModel{gob, wearer, now};
}

void CopyName(char* to, size_t size, const char* from) {
  size_t i = 0;
  for (; i + 1 < size && from[i]; ++i) to[i] = from[i];
  to[i] = 0;
}

// The kept dye of a model's part, or a new one (the longest unchanged given up when full); never null.
PartDye* DyeOf(void* gob, const char* node) {
  for (PartDye& d : g_dyes) {
    if (d.gob == gob && strncmp(d.node, node, sizeof(d.node) - 1) == 0) return &d;
  }
  if (g_dyes.size() < kMaxDyes) {
    g_dyes.emplace_back();
    return &g_dyes.back();
  }
  PartDye* oldest = &g_dyes[0];
  for (PartDye& d : g_dyes) {
    if (d.at < oldest->at) oldest = &d;
  }
  *oldest = PartDye{};
  return oldest;
}

// Gob::ReplaceTextureSubtree, hooked: the dye kept; a heated wearer's made with its metal red-hot.
int ReplaceSubtree(void* gob, const char* node, const char* plt, int count, uint16_t* colours) {
  if (!gob || !node || !plt || !colours || count != rules::kPltLayers || !node[0] || !plt[0]) {
    return g_subtree(gob, node, plt, count, colours);
  }
  const uint64_t now = GetTickCount64();
  PartDye* d = DyeOf(gob, node);
  d->gob = gob;
  CopyName(d->node, sizeof(d->node), node);
  CopyName(d->plt, sizeof(d->plt), plt);
  memcpy(d->colours, colours, sizeof(d->colours));
  d->at = now;
  d->hot = Hot(gob, now);
  if (!d->hot) return g_subtree(gob, node, plt, count, colours);
  uint16_t hot[rules::kPltLayers];
  memcpy(hot, colours, sizeof(hot));
  rules::HeatMetalColours(hot);
  return g_subtree(gob, node, plt, count, hot);
}

bool HasDyes(const void* gob) {
  if (!gob) return false;
  for (const PartDye& d : g_dyes) {
    if (d.gob == gob) return true;
  }
  return false;
}

// A model's kept parts dyed again - red-hot, or in the engine's own colours - those not so already; how many.
int Redye(void* gob, bool hot) {
  int parts = 0;
  for (PartDye& d : g_dyes) {
    if (d.gob != gob || d.hot == hot) continue;
    uint16_t colours[rules::kPltLayers];
    memcpy(colours, d.colours, sizeof(colours));
    if (hot) rules::HeatMetalColours(colours);
    g_subtree(gob, d.node, d.plt, rules::kPltLayers, colours);
    d.hot = hot;
    ++parts;
  }
  return parts;
}

// A wearer's armour: its metal red-hot (B), else its whole body tinted.
void HeatArmour(uint32_t wearer, void* body, uint64_t now) {
  void* robe = Attached(body, rules::kHeatLookRobe);
  if (g_subtree && (HasDyes(body) || HasDyes(robe))) {
    MarkHot(body, wearer, now);
    if (robe) MarkHot(robe, wearer, now);
    const int parts = Redye(body, true) + (robe ? Redye(robe, true) : 0);
    if (parts) {
      Log("heat look: 0x%08X's armour - its metal red-hot (%d parts of its body%s dyed again)", wearer, parts,
          robe ? " and robe" : "");
    }
    if (Tinted* t = Find(wearer, true)) Restore(t, body);  // a whole-body tint it had: off
    return;
  }
  bool logged = false;
  for (const uint32_t w : g_logged_tint) {
    if (w == wearer) logged = true;
  }
  if (!logged) {
    for (uint32_t& w : g_logged_tint) {
      if (!w) {
        w = wearer;
        break;
      }
    }
    Log("heat look: 0x%08X's armour - no dyed armour parts on its body (%s): its whole body tinted instead", wearer,
        g_subtree ? "an appearance without parts" : "the dye hook isn't installed");
  }
  TintWorn(wearer, body, now);
}

// A wearer no longer heated: its red-hot metal dyed again in the engine's own colours, a whole-body tint given back.
void CoolArmour(uint32_t wearer, void* body) {
  void* robe = body ? Attached(body, rules::kHeatLookRobe) : nullptr;
  for (HotModel& h : g_hot) {
    if (!h.gob || h.wearer != wearer) continue;
    if (body && (h.gob == body || h.gob == robe)) {
      const int parts = Redye(h.gob, false);
      Log("heat look: the armour of 0x%08X back to normal (%d parts dyed again in their own colours)", wearer, parts);
    }
    h = HotModel{};
  }
  if (Tinted* t = Find(wearer, true)) Restore(t, body);
  for (uint32_t& w : g_logged_tint) {
    if (w == wearer) w = 0;
  }
}

bool AnyHot() {
  for (const HotModel& h : g_hot) {
    if (h.gob) return true;
  }
  return false;
}

bool HotFor(uint32_t wearer) {
  for (const HotModel& h : g_hot) {
    if (h.gob && h.wearer == wearer) return true;
  }
  return false;
}

// Once a tick: every heated item's model; the items no longer heated given back; what wasn't seen for a while (gone,
// another area) forgotten.
void Step(uint64_t now) {
  for (const Published& p : g_published) {
    if (rules::HeatLookOnItem(LookOf(p))) TintItem(p, now);
  }
  for (Tinted& t : g_tinted) {
    if (!t.owner) continue;
    if (!t.worn && !WantedItem(t.owner)) {
      Restore(&t, ItemModel(t.owner));
    } else if (t.seen && now - t.seen > 4000) {
      Forget(&t);
    }
  }
  for (HotModel& h : g_hot) {
    if (h.gob && now - h.seen > 4000) h = HotModel{};  // its wearer gone, or another area: its model too
  }
}

}  // namespace

// rules_spells2024.cpp: `caster`'s heated object shows `look` - held or worn by `holder` (0 on the ground), the item
// `item`; kNone clears it. Any thread.
void SetHeatLook(uint32_t caster, uint32_t holder, uint32_t item, rules::HeatLook look) {
  if (!caster) return;
  const bool clear = look == HeatLook::kNone || (rules::HeatLookOnItem(look) ? !item : !holder);
  Published* free_slot = nullptr;
  for (Published& p : g_published) {
    const uint32_t held = p.caster.load();
    if (held == caster) {
      if (clear) {
        p.caster.store(0);
        p.look.store(static_cast<int>(HeatLook::kNone));
        p.holder.store(0);
        p.item.store(0);
      } else {
        p.holder.store(holder);
        p.item.store(item);
        p.look.store(static_cast<int>(look));
      }
      return;
    }
    if (!held && !free_slot) free_slot = &p;
  }
  if (clear || !free_slot) return;
  free_slot->holder.store(holder);
  free_slot->item.store(item);
  free_slot->look.store(static_cast<int>(look));
  free_slot->caster.store(caster);
}

// A new game or a loaded one: nothing heated.
void ClearHeatLooks() {
  for (Published& p : g_published) {
    p.caster.store(0);
    p.look.store(static_cast<int>(HeatLook::kNone));
    p.holder.store(0);
    p.item.store(0);
  }
}

bool HeatLookOn() { return g_config.spellcasting == rules::RuleVariant::kFaithful; }

// stealth_ghost.cpp's client creature update, after the engine's: once a tick every heated item; this creature's own
// heated objects again (over what its update just passed on to them), its armour tinted or given back.
void HeatLookClient(void* creature) {
  if (!g_gob_vtable || !creature) return;
  if (g_tinted_count == 0 && !AnyPublished() && !AnyHot()) return;
  const uint64_t now = GetTickCount64();
  static uint64_t step_at = 0;
  if (now != step_at) {
    step_at = now;
    Step(now);
  }
  const uint32_t client_id = Field<uint32_t>(creature, ee::kClientObjectId);
  if (client_id == ee::kObjectInvalid) return;
  const uint32_t id = client_id & ~kClientIdBit;
  for (const Published& p : g_published) {
    const HeatLook look = LookOf(p);
    if (p.holder.load() != id || (look != HeatLook::kMainHand && look != HeatLook::kOffHand)) continue;
    TintItem(p, now);
  }
  const bool worn = WantedWorn(id);
  if (!worn && !Find(id, true) && !HotFor(id)) return;
  void* body = BodyOf(creature);
  if (worn) {
    if (body) HeatArmour(id, body, now);
  } else {
    CoolArmour(id, body);
  }
}

// Its engine pieces: false (logged) when one isn't found - no look, the spell as it was.
bool InstallHeatLook() {
  g_gob_vtable = FindVtable("a model (heat look)", ".?AVGob@@");
  const uintptr_t shift = EngineExport(kSetColorShifting);
  const uintptr_t glow = EngineExport(kSetIllumination);
  if (!g_gob_vtable || !shift || !glow || VtableSlot(g_gob_vtable, kSetColorShiftingSlot) != shift ||
      VtableSlot(g_gob_vtable, kSetIlluminationSlot) != glow) {
    Log("SKIP heat look: a model's colour setters aren't where they were read (vtable %p) - Heat Metal's object "
        "isn't drawn red-hot",
        reinterpret_cast<void*>(g_gob_vtable));
    g_gob_vtable = 0;
    return false;
  }
  g_get_object = reinterpret_cast<GetGameObjectFn>(EngineExport(kGetGameObject));
  g_app_manager = reinterpret_cast<void**>(EngineExport(kAppManager));
  const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(GetModuleHandleW(nullptr));
  const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(reinterpret_cast<const uint8_t*>(dos) + dos->e_lfanew);
  g_image_begin = reinterpret_cast<uintptr_t>(dos);
  g_image_end = g_image_begin + nt->OptionalHeader.SizeOfImage;
  if (!g_get_object || !g_app_manager) {
    Log("heat look: no client object lookup - a heated weapon or shield isn't drawn red-hot (armour is)");
  }
  const uintptr_t subtree = EngineExport(kReplaceSubtree);
  if (subtree && VtableSlot(g_gob_vtable, kReplaceSubtreeSlot) == subtree) {
    HookExport("Gob::ReplaceTextureSubtree (Heat Metal: an armour's metal red-hot)", kReplaceSubtree,
               reinterpret_cast<void*>(&ReplaceSubtree), reinterpret_cast<void**>(&g_subtree));
  }
  if (!g_subtree) Log("heat look: the body parts' dye isn't where it was read - heated armour tints the whole body");
  Log("heat look: Heat Metal's object drawn red-hot - its light x(%.2f, %.2f, %.2f), a glow +(%.2f, %.2f, %.2f)",
      rules::kHeatShift[0], rules::kHeatShift[1], rules::kHeatShift[2], rules::kHeatGlow[0], rules::kHeatGlow[1],
      rules::kHeatGlow[2]);
  return true;
}
