# Heat Metal's sizzle and smoke: build.js

The owner, 2026-11-24, on 0.99.147: **"the sizzling sound isn't very "sizzly". How can I customize that? And cadd a little
bit of smoke coming out of the equipment affected by the heat metal?"** While Heat Metal's object is red-hot it carries one
lasting effect: a thin wisp of smoke and a looping sizzle. It plays where the object is:

| where the object is | row | model | node |
|---|---|---|---|
| worn (armour) | 1593 `NWN5E_HEAT_SIZZLE` | `n5_heat_sizzle` | the chest (impact) |
| in the main hand | 1594 `NWN5E_HEAT_SIZZLE_R` | `n5_heat_sizzle_r` | the right hand, upright |
| in the off hand (a shield too) | 1595 `NWN5E_HEAT_SIZZLE_L` | `n5_heat_sizzle_l` | the left hand, upright |
| dropped, on the ground | 1596 `NWN5E_HEAT_SIZZLE_GROUND` | `n5_heat_sizzle` | an invisible object where it lies (the root columns) |

The game session's rules (`src\core\rules_spells2024.cpp`, `rules::HeatMetalSizzleVfx`) put the right row on the holder or
wearer, or on the invisible object, and take it off as the object cools. A hand's model has a name of its own because a
model a row sends to a node can't be shared with a row that doesn't (`src\data\effect_nodes.h`).

## The master

`tools\data\vfx\n5_heat_sizzle.vfx` is the one effect, a VFX Bench draft. `build.js` makes everything else from it:

- `tools\data\vfx\n5_heat_sizzle_r.vfx` and `_l.vfx`: the same look under the hands' names and attach points;
- `data\files\n5_heat_sizzle.mdl`, `_r.mdl` and `_l.mdl`: the models, written by the game's own writer (`WriteVfxModel`,
  through `tools\data\floatdisk`'s `mdlmesh --model`), the way Detect Magic's were;
- `data\rows\visualeffects.sizzle.txt`: the four rows, each with the master's `sound` as its SoundDuration.

It writes only those files, and only the ones whose bytes changed.

## The smoke

The recipe in `build.js` (`--new`) is a little smoke, as asked:

- 4 puffs a second, each lasting 1.6 s;
- rising at 0.25 m/s and lifting a little (mass -0.02), drifting with a small spread and the area's wind;
- growing from 6 to 30 cm and fading from a third to nothing;
- light grey going paler, from a 6 x 6 cm patch 5 cm over the point;
- the game's smoke sheet (`fxpa_smoke01`, 4 x 4 frames at 10 a second), turning slowly;
- left in the world as it rises, so a swung weapon trails a little of it.

No light and no flames.

## The sound

`as_na_steamshrt1`, the game's short steam hiss. The game's sound names were searched for sizzle, hiss, sear, steam, burn,
fry, acid and fire, and for the fire and acid hits and the creature and placeable loops. Each candidate was scored by how
much high, hissing sound it has (zero crossings, a first-difference high-pass), how much it crackles (20 ms loudness
flicker), and whether it loops without a gap (its start and end as loud as the whole). The 0.99.147 sound,
`sdr_acidshield`, is a low bubbling (421 crossings a second, almost no high sound): not sizzly. The top five:

1. `as_na_steamshrt1` (1.3 s): the hissiest that loops without a gap (13,000 crossings a second, high 0.54), with a little
   flicker. The default.
2. `al_cv_firecppot1` (5.8 s): a cooking pot over a fire, the most crackle (0.51) with some hiss. Closest to frying.
3. `al_na_steamsm1` (5.7 s): a small steam vent's loop, a smooth, steady hiss made to loop.
4. `as_na_steamlong1` (6.5 s): a long steam hiss, steady from start to end.
5. `scm_hitacid` (0.6 s): the game's acid hit, a short sizzle. Looped, it repeats about twice a second.

## Changing it on the VFX Bench

1. Open the VFX Bench. In the **nwn5e** list, open `n5_heat_sizzle`. It opens as your copy, `n5_heat_sizzle_c`. Leave
   `_r` and `_l` alone: they're made from this one.
2. Change the **Sound** in the Effect card and use **Hear it** to try each one; change the smoke's emitter as you like.
   **Play in game** shows it on your character with the sound.
3. **Save**. The draft goes to the build's `vfxedit\saved\n5_heat_sizzle_c.vfx`.
4. Tell the game session. It runs
   `node tools\data\heat\build.js --from <the build>\vfxedit\saved\n5_heat_sizzle_c.vfx`, which takes your copy as the
   master and writes the three drafts, the three models and the four rows with your sound. It commits them, and the next
   install has them.

`--check` writes nothing and says which files differ from what the master makes. For a sound alone, nwn5e-tools'
`vfx_bench\ship_sound.js` sets the rows that show one model (`--model n5_heat_sizzle`, then `_r` and `_l`), but
`build.js` does all four at once and keeps the drafts and models in step.

## Run

```
node tools\data\heat\build.js [--from <saved draft>] [--new] [--check] [--tools <nwn5e-tools>] [--reader <mdlmesh.exe>]
```

- `--tools`: nwn5e-tools (default `NWN5E_TOOLS`, else beside this repo). The VFX Bench's `core.js` reads and writes the
  drafts.
- `--reader`: `NWN5E_MDLMESH`, else `build\floatdisk\mdlmesh.exe` (built by `..\floatdisk\build_mdlmesh.bat` when missing
  or older than its sources).

`tests\data\heat_sizzle_test.cpp` (test.bat) checks that:

- each draft writes back its own bytes;
- each committed model is what the game's writer makes of its draft;
- the hands' drafts are the master's look;
- the smoke is a little;
- the four rows show the right models with the master's sound.
