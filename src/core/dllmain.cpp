// nwn5e.dll for NWN: Enhanced Edition (64-bit) — loaded into nwmain.exe by
// nwn5e.exe before the game's entry point. Engine functions are found by
// their exported names (docs/EE-RECON.md); what is ported so far and in what
// order: docs/EE-PORT.md.

#include <windows.h>
#include <shlwapi.h>

#include <string>
#include <vector>

#include "chat.h"
#include "config.h"
#include "hooks.h"
#include "log.h"
#include "dev_seam.h"
#include "player_text.h"

#pragma comment(lib, "shlwapi.lib")

void InstallCritRules();
void InstallAttackRules();
void InstallExtraAttackRules();
void InstallSheetRules();
void InstallDebugSwitches();
void InstallRacialRules();
void InstallTwoWeaponRules();
void InstallAdvantageRules();
void InstallRetargetRules();
void InstallOpportunityRules();
void InstallPotionRules();
void InstallConditionRules();
void InstallMasteryRules();
void InstallSaveRules();
void InstallSaveRollRules();
void InstallLabelRules();
void InstallSkillRules();
void InstallNwnOnlySkillRules();
void InstallCastingRules();
void InstallInitiativeRules();
void InstallSpellAttackRules();
void InstallShoveRules();
void InstallGrappleRules();
void InstallClientSmoothing();  // client_smoothing.cpp
void InstallRogueRules();
void InstallCombatOptions();
void InstallActionQueue();
void InstallResourcePanel();
void InstallHudClock();
void InstallThiefRules();
void InstallSkillDcRules();
void InstallPerceptionRules();
void InstallDataServing(const wchar_t* dll_directory);
void InstallProgressionRules();
void InstallAlignmentRules();
void InstallHitPointRules();
void InstallFeatCadenceRules();
void InstallAbilityRules();
void InstallFeatureRules();
void InstallFighterRules();
void InstallBarbarianRules();
void InstallMonkRules();
void InstallClericRules();  // rules_cleric.cpp (#42)
void InstallWizardRules();  // rules_wizard.cpp (#47)
void InstallBonusActions();  // Phase 6 (#52)
void InstallActionOrders();  // Phase 6 (#120)
void InstallDefaultAttack();  // Phase 6 (#120)
void InstallDisengage();  // Phase 6 (#54)
void InstallStapleActions();  // Phase 6 (#56)
void InstallExtraActions();  // Phase 6 (#53)
void InstallRoundBar();  // #127
void InstallRoundSwings();  // #53 (0.66.2): one swing per attack
void InstallGrenades();     // #124 (0.68.0): grenades as 2024 gear
void InstallHazardWatch();  // #131 (0.73.0): living creatures keep out of hazards
void InstallSpellSlots();   // #36 (0.74.0): the 2024 spell slots
void InstallPrepareSpells();  // #36 Part 3a (0.75.0): the Prepare spells window
void InstallBarbarianStrikes();
void InstallRestRules();
void InstallConcentration();  // #37 (0.86.0): SRD 5.2's Concentration
void InstallComponents();     // #38 (0.87.0): costly material components in gold
void InstallCantrips();       // #39 (0.88.0): SRD 5.2's damage cantrips
void InstallSpells2024();     // #39 Part 2a (0.99.0): SRD 5.2's levelled spells
void InstallDyingRules();
void InstallShortRestButton();
void InstallLowHpLook();
void InstallStanceLook();
void InstallStealthWatch();
void InstallStealthGhost();
void InstallLightSources();
void InstallDriveFix();
void InstallAnimLayers();
void InstallVfxNodes();  // #144 (0.95.0): visual effects that follow a body part
void InstallRadialClassFeats();
void InstallRadialSpecialAttacks();
void InstallRadialRetarget();  // #140 (0.89.0): radial casting retargets
void InstallEquipCancelFix();
void InstallQuickbar();
void InstallNuiTest();
void InstallClientUi();
void InstallChatInput();  // chat_input.cpp (#158)
void InstallCreationPages();
void InstallCreationSteps();
void InstallFeatRules();
void InstallSkillsPage();
void InstallStartingEquipment();
void InstallCarrying();
void InstallArmorRules();
void InstallWeaponSizeRules();
void InstallFinesseRules();
void InstallTestCommands();
void InstallOriginFeats();
#ifdef NWN5E_PRIVATE
void InstallPrivateRules();  // private/src (docs/PRIVATE-LAYER.md)
#endif

namespace {

constexpr const char* kVersion = "0.99.162";

// #173 (owner, 2026-11-20: "is there a way in-game to check the installed version?" - "A for the version command"):
// "!version" answers with this DLL's version.
std::vector<std::string> VersionCommand(void* /*creature*/, const std::string& /*args*/) {
  return {PlayerText("version.line", {{"version", kVersion}})};
}

void Start(HMODULE self) {
  wchar_t directory[MAX_PATH];
  GetModuleFileNameW(self, directory, MAX_PATH);
  PathRemoveFileSpecW(directory);
  LogOpen(directory);
  Log("nwn5e-ee %s loaded", kVersion);
#ifdef NWN5E_PRIVATE
  Log("private layer: compiled in (personal use only; never share this DLL)");
#endif
  wchar_t host[MAX_PATH];
  GetModuleFileNameW(nullptr, host, MAX_PATH);
  Log("host: %ls", host);
  ConfigLoad(directory);
  if (!HooksBegin()) return;
  InstallDataServing(directory);  // first: its strings feed the label hook
  InstallCritRules();
  InstallAttackRules();
  InstallExtraAttackRules();
  InstallSheetRules();
  InstallRacialRules();
  InstallTwoWeaponRules();
  InstallAdvantageRules();
  InstallRetargetRules();
  InstallOpportunityRules();
  InstallPotionRules();
  InstallConditionRules();
  InstallMasteryRules();
  InstallSaveRules();
  InstallSaveRollRules();
  InstallLabelRules();
  InstallSkillRules();
  InstallNwnOnlySkillRules();
  InstallCastingRules();
  InstallInitiativeRules();
  InstallSpellAttackRules();
  InstallShoveRules();
  InstallGrappleRules();
  InstallClientSmoothing();
  InstallRogueRules();
  InstallCombatOptions();
  InstallActionQueue();
  InstallThiefRules();
  InstallSkillDcRules();
  InstallPerceptionRules();
  InstallProgressionRules();
  InstallAlignmentRules();
  InstallHitPointRules();
  InstallFeatCadenceRules();
  InstallAbilityRules();
  InstallFeatureRules();
  AddChatCommand("!version", &VersionCommand);
  InstallFighterRules();
  InstallBarbarianRules();
  InstallBarbarianStrikes();
  InstallMonkRules();
  InstallClericRules();
  InstallWizardRules();   // #47: before the panel's install (Arcane Recovery's pool)
  InstallBonusActions();   // Phase 6 (#52): after the class rules
  InstallActionOrders();   // Phase 6 (#120): an order mid-round keeps the attack
  InstallDefaultAttack();  // Phase 6 (#120): a queue run dry in a fight attacks again
  InstallDisengage();      // Phase 6 (#54): everyone's Disengage action
  InstallStapleActions();  // Phase 6 (#56): Dodge, Dash; Help (a house rule)
  InstallExtraActions();   // Phase 6 (#53): Action Surge, Thief's Reflexes, Cunning Action, Steady Aim
  InstallRoundBar();       // #127: the round bar under the action queue strip
  InstallRoundSwings();    // #53 (0.66.2): one swing per attack; Action Surge's mid-round swings
  InstallGrenades();       // #124 (0.68.0): grenades as 2024 gear
  InstallHazardWatch();    // #131 (0.73.0): living creatures keep out of hazards
  InstallSpellSlots();     // #36 (0.74.0): the 2024 spell slots
  InstallPrepareSpells();  // #36 Part 3a (0.75.0): the Prepare spells window
  InstallConcentration();  // #37 (0.86.0): before the panel's install (it gives a pool)
  InstallComponents();     // #38 (0.87.0)
  InstallCantrips();       // #39 (0.88.0)
  InstallSpells2024();     // #39 Part 2a (0.99.0)
  InstallResourcePanel();  // after the class rules: they give its pools
  InstallHudClock();       // #105: the game time over the compass
  InstallRestRules();
  InstallDyingRules();
  InstallLowHpLook();
  InstallStanceLook();
  InstallStealthWatch();
  InstallStealthGhost();
  InstallLightSources();
  InstallAnimLayers();
  InstallVfxNodes();
  InstallRadialClassFeats();
  InstallRadialSpecialAttacks();
  InstallRadialRetarget();  // #140 (0.89.0)
  InstallEquipCancelFix();
  InstallQuickbar();
  InstallDriveFix();
  InstallShortRestButton();
#ifdef NWN5E_DEV
  InstallDev();  // the dev layer (nwn5e-tools\dev): !animtrace, the !anim browser, the VFX editor, !vfx, !light
  Log("dev layer: installed (a development build; never share this DLL)");
#endif
  InstallNuiTest();
  InstallClientUi();
  InstallChatInput();
  InstallCreationPages();
  InstallCreationSteps();
  InstallFeatRules();
  InstallSkillsPage();
  InstallStartingEquipment();
  InstallCarrying();
  InstallArmorRules();
  InstallWeaponSizeRules();
  InstallFinesseRules();
  InstallTestCommands();
  InstallOriginFeats();
  InstallDebugSwitches();
#ifdef NWN5E_PRIVATE
  InstallPrivateRules();
#endif
  Log(HooksCommit() ? "hooks active" : "hooks NOT active");
}

}  // namespace

BOOL WINAPI DllMain(HMODULE module, DWORD reason, LPVOID) {
  if (reason == DLL_PROCESS_ATTACH) {
    DisableThreadLibraryCalls(module);
    Start(module);
  }
  return TRUE;
}
