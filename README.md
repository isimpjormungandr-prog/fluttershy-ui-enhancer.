# Fluttershy UI Enhancer

A small Geode mod for Geometry Dash 2.2091 (Windows) that repaints the few
interface colours the game builds **in code** rather than reading from a file.
The Fluttershy texture pack paints every sprite; this paints the rest.

It is deliberately separate from the texture pack: install it and the extra
colours appear, remove it and the pack is exactly as it was. Every feature has
its own setting, and the master switch makes the mod do nothing at all.

## What it changes

| In game | What the game draws | What the mod does |
|---|---|---|
| Level-list, leaderboard, achievement and profile rows | flat brown `CCLayerColor` fills | pink `#F3B5DE` |
| Online, search and level-info backdrop | a flat full-screen colour layer | the layer is hidden and a pink-to-cream gradient is drawn behind the content |
| Garage backdrop | the same flat layer under the Icon Kit's tint | same treatment |
| Normal-mode progress | a white bar tinted green at draw time | tinted `#F3B5DE` |
| Practice-mode progress | the same bar, tinted cyan | tinted `#FAF280` |
| Green general-purpose buttons | plain green tints on shared chrome | tinted `#F3B5DE` (main menu, garage, search, leaderboards) |
| Official level-selection art | the level's own saturated background sprite | a translucent pale-pink veil is drawn over it (`#FADCF0` at 47 % alpha), which lowers its saturation instead of darkening it |

The backdrop gradient runs `#FADCEE` (pink) at the top to `#FFF8D6` (cream) at
the bottom.

## How it works, and why that matters

Nine hooks, each on an `init` that exists in the game's own Geode bindings
table: `GJGarageLayer`, `LevelBrowserLayer`, `LevelSearchLayer`,
`LevelInfoLayer`, `LevelSelectLayer`, `LeaderboardsLayer`, `MenuLayer`,
`ProfilePage`, `PlayLayer`.

After the game builds the scene, the mod walks that scene (a capped, depth-limited
walk) and changes only nodes that match a **whitelist**:

- an exact list of the browns the engine uses for rows (candidates: a value the
  engine does not use would simply never match), or — for a `CCLayerColor`,
  which can only be a painted rectangle and never artwork — a brown *shape*;
- near-pure green and near-pure cyan, which are the engine's two progress tints
  and its plain utility buttons.

Lists load asynchronously, so the list layers re-run the walk on a 0.3 s timer.
`PlayLayer` sweeps twenty times at 0.25 s and stops; it only looks three levels
deep, where the progress fills live.

A backdrop cannot be fixed by multiplying it — a multiply can only darken, and
saturation goes *up*. So a screen whose backdrop is a flat colour layer gets its
layer hidden and a gradient drawn behind the content; a screen whose backdrop is
a sprite (the garage's sky strip, the official level art) gets a translucent
pale-pink layer drawn just above that sprite instead. If the backdrop sits above
the content (z ≥ 2), the veil is skipped and the log says so rather than covering
buttons.

## What it never touches

- Gameplay. Every `GameObject` is skipped before any colour is looked at, so a
  colour trigger, a custom object colour or a shader-driven object in a level
  cannot be changed by this mod.
- Player colour 1 and 2, editor category chips, difficulty faces, coins, stars
  and every other place where the colour *is* the information. The difficulty
  faces, including the gauntlet's demon island that stayed vanilla for so long,
  are texture work and already ship in the texture pack (10.1); this mod does not
  and should not touch them.
- The Fluttershy menu background, the title, the profile picture, the font and
  the custom gameplay icons: those belong to the texture pack and the Fluttershy
  Menu Background mod, and none of them is a flat layer colour.

## Install

1. Build the `.geode` (below) or use the artifact from the Actions run.
2. Drop the `.geode` into `Geometry Dash/geode/mods/`.
3. Restart the game. Settings are in Geode → Mods → Fluttershy UI Enhancer.

## Build (no local toolchain needed)

The repository builds itself on GitHub Actions:

- push to any branch, or run the workflow by hand;
- the workflow uses `geode-sdk/build-geode-mod`, which fetches the Geode SDK and
  the MSVC toolchain, then uploads `FluttershyUIEnhancer.geode` as an artifact;
- the SDK tag defaults to `v6.0.0`, the version this mod's `mod.json` declares.
  If your installed Geode is a different major version, change **both**: the
  `geode` field in `mod.json` and the `sdk` input (workflow default, or the
  manual run's input).

To build locally instead, with the Geode SDK installed:

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

## Honest status

- This source has **not been compiled on the machine it was written on**: there
  is no local Geode SDK or C++ toolchain. The first Actions run is the real
  compile check, and any API mismatch shows up there as a normal compiler error
  with a file and line.
- **Nothing here has been run in Geometry Dash.** The table above describes what
  the code does to nodes, not what a screenshot shows.
- The riskiest assumptions are the hook signatures, because a Geode header is
  the only authority on them: `LevelBrowserLayer::init(GJSearchObject*)`,
  `LevelSearchLayer::init()`, `LevelInfoLayer::init(GJGameLevel*)`,
  `LevelSelectLayer::init(int)`, `LeaderboardsLayer::init(LeaderboardType,
  LeaderboardStat)`, `MenuLayer::init()`, `ProfilePage::init(GJUserScore*)`,
  `PlayLayer::init(GJGameLevel*, bool, bool)`. All nine class/`init` pairs exist
  in the game's bindings table; the argument lists come from Geode 6 headers. If one disagrees, that single hook is the line to fix
  and the rest of the mod is unaffected.
- How much each surface moves is a guess until it is seen: the whitelist values
  are the ones the engine is known to use, and the timers are generous on
  purpose. If a row or a bar stays vanilla, its colour is simply not in the
  whitelist — add the value, do not widen the rule.

## Layout

```
mod.json                    Geode manifest: id, version, settings
CMakeLists.txt              the same shape as the working Menu Background mod
main.cpp                    colour rules, backdrop helpers, the nine hooks
.github/workflows/build.yml GitHub Actions build
```
