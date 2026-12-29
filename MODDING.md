# atrim: Modding Guide

This page lists the settings that atrim adds for custom stories and full conversions: config files, entity variables, and the other content files a mod can ship. Where it helps, it also explains how existing vanilla settings behave in atrim.

Script functions have their own page, [SCRIPTING.md](SCRIPTING.md). Anything that's not listed on either page works as it does on the vanilla *Amnesia: The Dark Descent* client.

All of this is available in atrim v1.4.666+. Older versions only support some of it.

> [!IMPORTANT]
> The vanilla client ignores config settings it doesn't know, so most of the settings here are safe to ship in a mod that also runs on vanilla. The exceptions are the new entity types ([script props](#script-props), [phones](#phones-and-voice-triggers), ...), which vanilla can't load.

---

## Contents

- [Custom stories](#custom-stories)
- [Full conversions](#full-conversions)
  - [Starting from the custom story menu](#starting-from-the-custom-story-menu)
  - [main_init.cfg](#main_initcfg)
  - [Where files are looked for](#where-files-are-looked-for)
  - [Saves and player settings](#saves-and-player-settings)
- [Hard mode and saving](#hard-mode-and-saving)
- [Replacing game files](#replacing-game-files)
- [Languages and hints](#languages-and-hints)
- [menu.cfg](#menucfg)
- [pre_menu.cfg](#pre_menucfg)
- [game.cfg](#gamecfg)
- [Entities](#entities)
  - [Enemies](#enemies)
  - [Color grading and infection areas](#color-grading-and-infection-areas)
  - [Props](#props)
  - [Lamps](#lamps)
  - [Phones and voice triggers](#phones-and-voice-triggers)
  - [Script props](#script-props)
- [FBX models](#fbx-models)
- [Hand objects](#hand-objects)
- [Lights, sounds and materials](#lights-sounds-and-materials)
- [Testing your mod](#testing-your-mod)
- [Quick reference](#quick-reference)

---

## Custom stories

A custom story is a folder in `custom_stories/` with a `custom_story_settings.cfg`:

```xml
<Main
    Name = "My Story"
    Author = "Me"
    ImgFile = "my_story.jpg"

    MapsFolder = "maps/"
    StartMap = "01_start.map"
    StartPos = "PlayerStartArea_1"

    ForceHardMode = "false"
    HardModeSupported = "true"
    DisableSaveButton = "false"
/>
```

atrim adds these settings to `<Main>`:

| Setting | Default | Meaning |
|---|---|---|
| `InitCfgFile` | | Makes this a full conversion that can be started from the custom story menu. See [Full conversions](#starting-from-the-custom-story-menu). |
| `HardModeSupported` | `false` | The story was made with hard mode in mind. Skips the warning shown when the player picks hard mode. |
| `ForceHardMode` | `false` | The story is always played in hard mode, and the hard mode checkbox is hidden. Implies `HardModeSupported`. |
| `DisableSaveButton` | `false` | The player can't save from the in-game menu. See [Hard mode and saving](#hard-mode-and-saving). |
| `RemoddedStartMap` | | *Amnesia: Remodded* setting. Used instead of `StartMap` when set. |

The description shown in the story window comes from the story's language file, as in vanilla: category `CustomStoryMain`, entry `Description`.

---

## Full conversions

A full conversion has its own `main_init.cfg`, and so its own menus, game settings, language files and saves. atrim can start one from the custom story menu, so players don't need a batch file or a separate launcher.

### Starting from the custom story menu

Put the full conversion in its own folder in `custom_stories/`, and point `InitCfgFile` at its init config. The path is relative to the story folder:

```xml
<Main
    Name = "My Full Conversion"
    Author = "Me"
    ImgFile = "my_fc.jpg"

    InitCfgFile = "config/main_init.cfg"
/>
```

A typical folder looks like this:

```
custom_stories/
  my_fc/
    custom_story_settings.cfg
    config/
      main_init.cfg
      resources.cfg
      game.cfg
      menu.cfg
      pre_menu.cfg
      default_main_settings.cfg
      default_user_settings.cfg
      default_user_keys.cfg
      base_english.lang
      lang_main/
        english.lang
    maps/
    entities/
    ...
```

- `StartMap` isn't needed here. The start map comes from `main_init.cfg`.
- atrim restarts itself to load the full conversion, and returns to the base game when the player quits it.
- The story window only shows **Start** and **Cancel**. Saves are loaded from the full conversion's own menu.
- If the init config is missing, this is written to `hpl.log` and the folder is treated as a normal custom story. Set `StartMap` too if you want the mod to have such a fallback.

The old way, passing the init config on the command line from a batch file, still works.

### main_init.cfg

atrim adds these settings:

| Section | Setting | Default | Meaning |
|---|---|---|---|
| `ConfigFiles` | `DefaultPatchLanguage` | `patch_english.lang` | Fallback for atrim's own menu texts. |
| `Directories` | `PatchLanguageFolder` | `config/` | Folder with atrim's `patch_<language>.lang` files. |
| `Variables` | `ForceHardMode` | `false` | New games always use hard mode, without asking the player. Works even if `AllowHardMode` is off. |
| `Variables` | `DisableSaveButton` | `false` | See [Hard mode and saving](#hard-mode-and-saving). |
| `RemoddedStartMap` | `File`, `Folder`, `Pos` | | *Amnesia: Remodded* setting. Used instead of `StartMap` when all three are set. |

Leave the two patch language settings out unless you ship your own versions of those files.

> [!IMPORTANT]
> atrim doesn't read `DefaultMainSettingsSDL2`, `DefaultUserKeysSDL2` or `Demo`. A full conversion made for the 1.5 client must also set `DefaultMainSettings` and `DefaultUserKeys`.

A complete example:

```xml
<ConfigFiles
    Resources = "config/resources.cfg"
    Materials = "materials.cfg"

    Game = "config/game.cfg"
    Menu = "config/menu.cfg"
    PreMenu = "config/pre_menu.cfg"

    DefaultMainSettings = "config/default_main_settings.cfg"
    DefaultUserSettings = "config/default_user_settings.cfg"
    DefaultUserKeys = "config/default_user_keys.cfg"

    DefaultBaseLanguage = "base_english.lang"
    DefaultGameLanguage = "english.lang"
/>

<Directories
    MainSaveFolder = "my_fc"

    BaseLanguageFolder = "config/"
    GameLanguageFolder = "config/lang_main/"

    CustomStoryPath = ""
/>

<Variables
    GameName = "My Full Conversion"
    AllowHardMode = "true"
    ForceHardMode = "false"
    DisableSaveButton = "false"
/>

<StartMap
    File = "01_start.map"
    Folder = "maps/"
    Pos = "PlayerStartArea_1"
/>
```

### Where files are looked for

When a full conversion is started from the custom story menu, each of these is looked for in its own folder first, then in the game folder:

- the files in `ConfigFiles`
- the language folders
- the `Folder` of the start map
- `CustomStoryPath`
- the folders listed in its `resources.cfg`

This means a full conversion only has to ship the files it changes. For example, `Game = "config/game.cfg"` uses the base game's file if yours doesn't have one.

The base game's `resources.cfg` is always added after yours, so you don't have to list the base game's folders.

### Saves and player settings

Saves, settings and logs go in `settings/<MainSaveFolder>/` in the game folder. Give `MainSaveFolder` a unique name. If it's missing, or is the same as the base game's, the name of the full conversion's folder is used instead.

> [!IMPORTANT]
> The first time a full conversion starts, it copies the player's settings (graphics, sound, input, ...) from the base game. If the player has already run the base game, those replace the values in your `default_main_settings.cfg`. Only the `Main` section (`ShowPreMenu`, `ShowMenu`, `DefaultProfileName`, ...) is always taken from your file.

---

## Hard mode and saving

Hard mode is the one from *Amnesia: The Dark Descent* 1.4. In short:

- There are no autosaves. Saving from the menu costs 4 tinderboxes.
- Most tinderboxes and some of the oil are removed from the maps.
- Dying loads the last save, or returns to the main menu if there is none.
- Running out of sanity kills the player.
- Enemies are faster, notice more and do twice the damage, and there's no danger music.

A story can support it (`HardModeSupported`, custom stories only), allow it (`AllowHardMode`, full conversions only) or require it (`ForceHardMode`, both). Scripts can check for it with `IsHardMode`.

`DisableSaveButton` works in both kinds of mods and in both modes:

| Mode | Effect |
|---|---|
| Normal | "Save and Exit" is removed from the in-game menu. |
| Hard mode | The Save button and its tinderbox cost are removed. |

With the button gone, your scripts have to save the game with `AutoSave` or `ForceSave`. Checkpoints only set where the player respawns, they don't write a save.

> [!WARNING]
> The script function `AutoSave` does nothing in hard mode. If your mod can be played in hard mode and uses `DisableSaveButton`, save with [`ForceSave`](SCRIPTING.md#saving), which works in both modes. Otherwise the player can never save.

---

## Replacing game files

A custom story can replace files of the base game by shipping its own version. Nothing has to be set up for this, and the replacements are removed again when the player leaves the story.

Keep the same folder structure as the base game:

```
custom_stories/my_story/entities/lamp/candlestick01/candlestick01.ent
```

- If several files have the same name, the one whose folders best match the requested path is used. The story's file wins a tie.
- If the file is requested by name only, the story's file is used.
- Hand models (`models/player/hands/`) and hand objects (`models/hand_objects/<name>/<name>.ho`) are replaced from any folder in the story.
- Files that share a name with a file in `core/` are never replaced.
- Each replacement is written to `hpl.log` as `Using '...' from the preferred directory`.

> [!WARNING]
> This also happens by accident. If your story has its own `door.dds` that has nothing to do with the base game's, it may replace it. Give your own files unique names.

### File rules

- Paths in `resources.cfg`, in the `<RESOURCES>` of language files and in script `#include` must stay inside the game folder. Absolute paths, other drives, network paths and paths that leave the folder with `..` are refused.
- Keep those paths under 150 characters.
- Sound files can be `.wav`, `.ogg` or `.flac`. If the named file doesn't exist, the other formats are tried, so you can convert sounds without editing the files that use them.
- Missing textures and materials show a bright placeholder, and missing files are listed in `hpl.log` after the map has loaded.
- Don't ship map caches. atrim ignores caches made on another PC and builds its own.

---

## Languages and hints

If the same entry is in more than one language file, the first file in this order wins:

1. The story's `extra_<language>.lang`
2. atrim's `patch_<language>.lang`
3. The game's `<language>.lang`
4. The game's `base_<language>.lang`
5. The same four again, in the default language

So a custom story can change **any** text in the game, including menus and item names, by using the same category and entry name in its own language file.

### Hints for gamepads

Add a second entry with `_Gamepad` at the end of its name, and it's shown instead while the player uses a gamepad:

```xml
<CATEGORY Name="Hints">
    <Entry Name="LookAround">Use $Look to look around. Press $ButInteract to pick things up.</Entry>
    <Entry Name="LookAround_Gamepad">Use $Look to look around. Press $ButInteract to pick things up, and hold it to carry them.</Entry>
</CATEGORY>
```

- The `_Gamepad` entry is optional. The normal one is used if it doesn't exist.
- This works for hints that are given by category and entry, such as with `GiveHint`.
- `$But<Action>` and `$Look` already show the right button or stick for the device in use. You only need a `_Gamepad` entry if the text itself has to be different.

---

## menu.cfg

These settings can be changed by a full conversion. Colors are `"r g b a"` from 0 to 1, and need all four numbers. The default is used otherwise.

### `<Main>`

| Setting | Default | Meaning |
|---|---|---|
| `TopMenuFontColor` | `1 1 1 1` | Text color of the main menu items. |
| `TopMenuFontHighlightColor` | `0.91 0.788 0.11 1` | Same, while the item is selected. |
| `TopMenuHoverSound` | | Sound when a main menu item becomes selected. |
| `TopMenuSelectSound` | | Sound when a main menu item is clicked. |
| `GuiMenuButtonSound` | | Sound when a button in a menu window is clicked. |
| `GuiMenuClickSound` | | Sound for checkboxes, combo boxes and lists. |

No sound is played for settings that are left empty.

### `<LoadScreen>`

| Setting | Default | Meaning |
|---|---|---|
| `LoadingTextColor` | `1 1 1 1` | The story text shown while loading. |
| `GameLoadingTextColor` | `1 0 0 1` | "Loading" on screens that have a story text. |
| `BaseLoadingTextColor` | `1 1 1 1` | "Loading" on screens without one, such as when loading a save. |
| `BarEnabled` | `false` | Shows a progress bar above "Loading". |
| `BarWidth` | `500` | Width of the bar. The screen is 800x600 units. |
| `BarHeight` | `10` | Height of the bar. |
| `BarGap` | `12` | Distance between the bar and the "Loading" text. |
| `BarBackColor` | `0.118 0.098 0.075 1` | Color of the empty part. |
| `BarFillColor` | `0.51 0.427 0.318 1` | Color of the filled part. |

The alpha of these colors is ignored.

The names from *A Machine for Pigs* work too, if the ones above are not set: `TextFontColor` for `LoadingTextColor` and `LoadingFontColor` for `GameLoadingTextColor`.

### `<Hints>`

| Setting | Default | Meaning |
|---|---|---|
| `HeaderColor` | `1 0 0 1` | Color of the hint header. |
| `HeaderOscillate` | `true` | The header fades back and forth between two colors. |
| `HeaderOscillateColor` | halfway from `HeaderColor` to white | The second color. |
| `HeaderOscillateTime` | `2` | Seconds for a full cycle. |
| `TextColor` | `1 1 1 1` | Color of the hint text. |

Example:

```xml
<LoadScreen
    BarEnabled = "true"
    BarWidth = "400"
    BarFillColor = "0.6 0.1 0.1 1"
/>
```

Only add the new settings to the sections that your `menu.cfg` already has. Don't add a second section with the same name.

---

## pre_menu.cfg

The screens shown before the main menu work as in vanilla. atrim always shows its own "atrim is FREE" notice first. It's not part of `pre_menu.cfg` and can't be turned off by a mod.

---

## game.cfg

A full conversion can change these in its own `game.cfg`.

### Penumbra movement style

The player can pick a movement style in the options. `<Player_Movement_Penumbra>` holds the values used by the *Penumbra* one:

| Setting | Default | Meaning |
|---|---|---|
| `WalkMaxHeadMove`, `WalkMinHeadMove`, `WalkHeadMoveSpeed` | `0.05`, `-0.06`, `0.38` | Head bob while walking: highest point, lowest point and speed. |
| `RunMaxHeadMove`, `RunMinHeadMove`, `RunHeadMoveSpeed` | `0.07`, `-0.08`, `0.81` | Same while running. |
| `CrouchMaxHeadMove`, `CrouchMinHeadMove`, `CrouchHeadMoveSpeed` | `0.04`, `-0.04`, `0.28` | Same while crouching. |
| `HeadMoveBackSpeed` | `0.23` | How fast the head returns to its normal height when the player stops. |
| `InAirHeadMoveBackSpeed` | `0.33` | Same while in the air. |
| `CrouchHeightSpeed`, `StandHeightSpeed` | `1.8`, `1.5` | How fast the view moves when crouching and standing up. |
| `HandsDrawTime`, `HandsHolsterTime` | `0.3`, `0.3` | Seconds to draw and put away a hand object. |
| `HandsHolsterOffset` | `0.1 -0.3 0` | Where the hands move to when put away. |
| `HandsHolsterRotation` | `-40 0 0` | How the hands turn when put away, in degrees. |
| `HandsHolsterPivot` | `0 -0.3 -0.4` | The point they turn around. |
| `HandsBobMul` | `0.1` | How much the hands move with the head bob. |
| `FreezeHandsIdle` | `true` | Stops the idle animation of the hands. |

To make it the default for new profiles, set it in your `default_user_settings.cfg`. The player can still change it.

```xml
<Game MovementStyle = "Penumbra" />
```

### Other settings

| Section | Setting | Default | Meaning |
|---|---|---|---|
| `Player_General` | `HeadSpinHitSound` | | Sound for the head spin effect when the player is hit. |
| `Insanity` | `MaxExamineSanity` | | If it's not set here, it's read from `Player_Interaction`, where vanilla has it. |

### A Machine for Pigs

A `game.cfg` with `NumberOfInfectionLevels` above 0 in `<Player_Infection>` turns on the *A Machine for Pigs* rules: infection instead of sanity, no inventory, a lantern without oil, hints in the journal and 25% more gravity. Custom stories in *A Machine for Pigs* get them on their own. For a full conversion, start from that game's `game.cfg`.

The game's random chance that opening the journal fails while the player is chased is left out.

### `<VoiceFlashback>`

The screen effects used by [phones and voice triggers](#phones-and-voice-triggers).

> [!WARNING]
> This section isn't in the game's `game.cfg`, and every setting defaults to 0. Without it, the player can't move while a voice plays, and the field of view of a voice trigger closes down to nothing. Add it if your full conversion uses either entity.

| Setting | Meaning |
|---|---|
| `PhoneBoxMoveSpeedMultiplier` | Player speed while a phone is playing. `1` is normal speed. |
| `VoiceTriggerMoveSpeedMultiplier` | Player speed while a voice trigger is playing. `1` is normal speed. |
| `FovMultiplier` | Field of view during the effect. `1` leaves it unchanged. |
| `EffectFadeInTime`, `EffectFadeOutTime` | Seconds to fade the effect in and out. |
| `LightFadeAmount` | How much the lights fade. |
| `SepiaAmount` | How strong the sepia effect is. |
| `BlurStartDistance`, `BlurAmount` | Where the blur starts, and how strong it is. |

The effect settings only apply to voice triggers. Phones only slow the player down. `ImageTrailAmount`, `PhoneBoxMouseSensitivityModifier` and `VoiceTriggerMouseSensitivityModifier` from *A Machine for Pigs* are accepted, but have no effect.

A starting point that changes little:

```xml
<VoiceFlashback
    EffectFadeInTime = "1"
    EffectFadeOutTime = "1"
    FovMultiplier = "1"
    PhoneBoxMoveSpeedMultiplier = "0.5"
    VoiceTriggerMoveSpeedMultiplier = "0.5"
/>
```

---

## Entities

Entity settings are set in one of two places:

- **File variables** are in the `.ent` file and apply to every copy of the entity:

  ```xml
  <UserDefinedVariables EntityType="Lamp" EntitySubType="">
      <Var Name="CanBeTurnedOff" Value="true" />
  </UserDefinedVariables>
  ```

- **Instance variables** are set for each entity in a map.

> [!IMPORTANT]
> The level editor only shows instance variables that are in its entity class definitions. The ones below aren't part of the vanilla editor, so you have to add them to its definitions first.

atrim adds these entity types: `Enemy_ManPig`, `Enemy_Child`, `PhoneBox` and `VoiceFlashbackTrigger` from *A Machine for Pigs*, and `AnimatedProp` and `ScriptProp`.

### Enemies

File variables, for all enemies:

| Variable | Default | Meaning |
|---|---|---|
| `Roaming` | `false` | The enemy walks around on its own when it has no patrol nodes. |
| `DarknessStillSightRangeMul` | `1.0` | Multiplies the enemy's sight range while the player stands still in the dark. *A Machine for Pigs* uses `0.5`. |
| `PathNodeReachedCheckVolumeScaleFactor` | `1.3` (`1.2` for `Enemy_ManPig`) | How close the enemy must get to a path node before it moves on to the next. |

Enemies can have different speeds for walking on two and on four legs. Each one falls back to its vanilla name if it's not set:

| Variables | Falls back to |
|---|---|
| `WalkBiped_ForwardSpeed`, `WalkQuadruped_ForwardSpeed` | `Walk_ForwardSpeed` |
| `RunBiped_ForwardSpeed`, `RunQuadruped_ForwardSpeed` | `Run_ForwardSpeed` |
| Same with `_BackwardSpeed`, `_ForwardAcc`, `_ForwardDeacc` | `Walk_...`, `Run_...` |
| `StoppedToWalkSpeed_Biped`, `StoppedToWalkSpeed_Quadruped` | `StoppedToWalkSpeed` |
| Same for `WalkToStoppedSpeed`, `WalkToRunSpeed`, `RunToWalkSpeed`, `WalkToJogSpeed`, `RunToJogSpeed` | The name without the suffix |

Instance variables, for all enemies:

| Variable | Default | Meaning |
|---|---|---|
| `Roaming` | from the `.ent` | Overrides the file variable. |
| `Blind` | `false` | The enemy can't see the player. |
| `Deaf` | `false` | The enemy can't hear the player. |
| `Pose` | `biped` | `biped` or `quadruped`. |
| `AutoRemoveAtPathEnd` | from the `.ent` | The enemy disappears at the end of its path. |

`Enemy_WaterLurker` also has the instance variable `RunSpeedMul` (default `1`), and `Enemy_Child` has `PatrolMoveSpeed` (`Walk` or `Run`, default `Walk`).

#### `Enemy_ManPig`

Instance variables:

| Variable | Default | Meaning |
|---|---|---|
| `IdleBehavior` | `None` | `None`, `Stalk` or `Track`. |
| `PatrolMoveSpeed` | `Walk` | `Walk` or `Run`. |
| `AllowZeroNodeWaitTimes` | `false` | Allows patrol nodes with a wait time of 0. |
| `ThreatenOnAlert` | `false` | The enemy threatens the player when it's alerted. |
| `FleeFromPlayer` | `false` | The enemy runs away from the player. |
| `AutoDisableAfterFlee` | `false` | The enemy is disabled after it has fled. |
| `DamageMul` | `1` | Multiplies the damage it does. |
| `RunSpeedMul` | `1` | Multiplies its running speed. |
| `HuntPauseTimeMul` | `1` | Multiplies its pauses while hunting. |
| `LanternSensitivity` | `1` | How strongly it reacts to the lantern. |
| `PlayActivateSound` | `true` | Plays a sound when it's activated. |

These file variables from *A Machine for Pigs* are also read, so its enemies can be ported with their original values:

- Sounds: `NoticeSound`, `GiveUpNoticeSound`, `EnabledSound`, `ChaseSound`, `TeslaSoundLoop`
- Noticing the player: `AlertToHuntDistance`, `AlertToInstantHuntDistance`, `IncreaseAlertSpeedDistance`, `IncreasedAlertSpeedMul`, `AlertRunTowardsToHuntLimit`, `AlertRunTowardsCheckDistance`
- Hunting: `HuntPauseMinTime`, `HuntPauseMaxTime`
- Other: `GroggyDamageCount`, `IsTelsa` (the misspelling is the real name)

Remodded's names for the quadruped speeds work too. See [Content files](SCRIPTING.md#content-files) in SCRIPTING.md. Enemy behavior can also be changed from scripts: see [Enemies](SCRIPTING.md#enemies).

### Color grading and infection areas

Both area types come from *A Machine for Pigs*.

**`ColorGrading`** fades to other colors while the player is inside. It works in any story.

| Variable | Default | Meaning |
|---|---|---|
| `LookUpTable` | | Image with the colors, from `textures/gradingmaps`. |
| `FadeTime` | `1` | Seconds to fade, at least `0.5`. |

A table called `<map name>_colorgrading.png` is used for the whole map. A table is an image of 32x1024 pixels (the height is the width times itself). Start from `colorgrading_base.png` of *A Machine for Pigs*, which changes nothing, and put a copy in your mod: without it, colors switch halfway instead of fading.

**`Infection`** raises or lowers the infection while the player is inside. It needs the *A Machine for Pigs* rules.

| Variable | Default | Meaning |
|---|---|---|
| `IncrementSpeed` | `0` | Change per second, negative heals. |
| `TotalIncrementBound` | `0` | The area turns off after this much change. `0` is no limit. |
| `InfectionLevelLowerBound`, `InfectionLevelUpperBound` | `-1`, `5` | Infection levels the area doesn't go past. |
| `DisableOnLevelBoundHit` | `false` | Turns the area off when it reaches such a level. |

Other areas and objects have infection variables too, which are only used with the *A Machine for Pigs* rules:

| Variable | Where | Meaning |
|---|---|---|
| `InfectionLevel` | `Liquid` areas | The infection level the player gets at least while in the liquid. Default `0`. |
| `DescInfectedCat`, `DescInfectedEntry`, `InfectedSound` | `Examine` areas | Used instead of `DescInsaneCat`, `DescInsaneEntry` and `InsaneSound`. |
| `VisionMinInfection` | `Object` props | The infection needed to see an object that is only seen when infected. Default `30`. |

### Props

Instance variables:

| Variable | Default | Meaning |
|---|---|---|
| `GlowEnabled` | `true` | The prop glows when the player looks at it. |
| `GlowColor` | `0.5 0.5 1 0` | Color of the glow. |
| `GlowOutlineColor` | `0 0 0.5 0` | Color of the outline. |
| `IsOccluder` | `false` | The prop hides what's behind it from the renderer. Only use it for large, solid props. |

Static objects have `IsOccluder` as an attribute in the `.map` file, but there the default is `true`. Turn it off for objects with holes in them if things behind them disappear.

Physics bodies have the attribute `BlocksPathfinding` (default `false`), set on the body itself in the `.ent` file.

> [!IMPORTANT]
> Despite its name, a body with `BlocksPathfinding` on is skipped by line of sight checks, so it doesn't hide the player from enemies.

`AnimatedProp` has one instance variable, `CastShadows`.

### Lamps

File variables:

| Variable | Default | Meaning |
|---|---|---|
| `CanBeTurnedOff` | `false` | The player can put the lamp out. |
| `NeedsTinderbox` | `true`, or `false` if `CanBeTurnedOff` is on | Lighting the lamp uses a tinderbox. |

Instance variables:

| Variable | Default | Meaning |
|---|---|---|
| `ConnectionType` | `Add` | How the lamp changes its connected light. See [Content files](SCRIPTING.md#content-files) in SCRIPTING.md. |
| `ConnectedLight2` | | Name of a second light connected to the lamp. |
| `ConnectionLight2Amount` | `0` | How much the lamp affects the second light. |
| `ConnectionLight2UseOnColor`, `ConnectionLight2UseSpec` | `false` | Same as the vanilla settings for the first light. |
| `SynchronizeFlickering` | `false` | Flickers the connected light together with the lamp. |
| `FlickerActive` | `false` | The lamp flickers from the start. |

A lamp that works like a light switch, without tinderboxes:

```xml
<UserDefinedVariables EntityType="Lamp" EntitySubType="">
    <Var Name="CanBeTurnedOff" Value="true" />
    <Var Name="NeedsTinderbox" Value="false" />
</UserDefinedVariables>
```

### Phones and voice triggers

Both come from *A Machine for Pigs*, and both need the [`<VoiceFlashback>`](#voiceflashback) section in `game.cfg`.

`PhoneBox` is a phone the player can answer. Instance variables:

| Variable | Meaning |
|---|---|
| `VoiceFile1` | The voice file to play. |
| `TextEntry1` to `TextEntry7` | Subtitles, as entries in the language category `Voice`. |
| `Delay1` to `Delay7` | Timing of each subtitle. |

The phone uses the sounds `telephone_up` and `telephone_down`, and the animation `switch`. Your mod has to include them. For the script side, see [Phones](SCRIPTING.md#phones).

`VoiceFlashbackTrigger` plays a voice with screen effects when the player interacts with it. It has the instance variables `VoiceFile` and `TextEntry`.

### Script props

A `ScriptProp` is a prop that runs its own script class. It lets you make a new kind of entity that works in every map, without adding callbacks to each map script.

File variables:

| Variable | Default | Meaning |
|---|---|---|
| `ScriptFile` | | Script file with the class. Required. |
| `ScriptClass` | | Name of the class. Required. |
| `InteractCrosshair` | `Default` | Crosshair shown over the prop: `Default`, `Grab`, `Push`, `Ignite`, `Pick`, `LevelDoor` or `Note`. |

```xml
<UserDefinedVariables EntityType="ScriptProp" EntitySubType="">
    <Var Name="ScriptFile" Value="counter.hps" />
    <Var Name="ScriptClass" Value="cCounter" />
    <Var Name="InteractCrosshair" Value="Push" />
</UserDefinedVariables>
```

`counter.hps`:

```cpp
class cCounter
{
    int mlUses;

    void OnInit(cEntity aSelf)
    {
        mlUses = 0;
    }

    bool CanInteract(cEntity aSelf)
    {
        return mlUses < 3;
    }

    void OnInteract(cEntity aSelf)
    {
        mlUses++;

        // Disappears after the third use
        if(mlUses == 3) aSelf.SetActive(false);
    }
}
```

All methods are optional. The first argument is always the prop itself:

| Method | Called |
|---|---|
| `void OnInit(cEntity aSelf)` | Once, when the prop first runs. |
| `void OnLoad(cEntity aSelf)` | Instead of `OnInit`, after a save has been loaded. |
| `void OnUpdate(cEntity aSelf, float afStep)` | Every logic update. |
| `bool CanInteract(cEntity aSelf)` | To check if the player can interact with the prop. Without it, the player can if the class has `OnInteract`. |
| `void OnInteract(cEntity aSelf)` | When the player interacts with the prop. |
| `void OnSetActive(cEntity aSelf, bool abActive)` | When the prop is activated or deactivated. |
| `void OnConnectionStateChange(cEntity aSelf, cEntity aSender, int alState)` | When a connected entity, such as a lever, changes state. |
| `void OnDamage(cEntity aSelf, float afAmount, int alStrength)` | When the prop takes damage. |
| `void OnDestroy(cEntity aSelf)` | When the prop is destroyed in the game. Not when the map is unloaded. |

Script props only run while the player is in their map.

Class members are kept in save games if they are of type `int`, `uint`, `float`, `double`, `bool`, `string`, `cVector3f` or `cEntity`. If you change the type of a member in an update of your mod, its old saved value is skipped.

#### `cEntity`

A `cEntity` is a reference to an entity in the current map:

| Method | Returns |
|---|---|
| `bool IsValid()` | Whether the entity exists. Check this before using a reference you've kept. |
| `string@ GetName()` | Its name. |
| `int GetID()` | Its ID. |
| `eEntityType GetEntityType()` | `eEntityType_Prop`, `eEntityType_Area`, `eEntityType_Enemy`, `eEntityType_Rope`, `eEntityType_CommentaryIcon` or `eEntityType_None`. |
| `bool IsActive()` | Whether it's active. |
| `void SetActive(bool)` | |
| `cVector3f GetPosition()` | Its position. |

These functions go with it:

```cpp
cEntity Map_GetEntity(const string &in asName);
cEntity Map_GetEntityByID(int alID);

cVector3f Player_GetPosition();
cVector3f Player_GetFeetPosition();
cVector3f Player_GetCameraPosition();
```

---

## FBX models

Entities can use `.fbx` files for models and animations, as in *A Machine for Pigs*. If there is a `.msh` or `.anm` file next to the `.fbx`, that one is used. Otherwise the `.fbx` is read and the `.msh` or `.anm` file is saved.

- Blend shapes, vertex caches and animated scale are not supported and are left out.
- Only the first skin of a mesh is used.
- What was left out is written to `hpl.log` as a warning.

---

## Hand objects

These can be set in the `<Settings>` of a `.ho` file. They override the values from [`<Player_Movement_Penumbra>`](#penumbra-movement-style) for that object:

| Setting | Replaces |
|---|---|
| `PenumbraDrawTime` | `HandsDrawTime` |
| `PenumbraHolsterTime` | `HandsHolsterTime` |
| `PenumbraHolsterOffset` | `HandsHolsterOffset` |
| `PenumbraHolsterRotation` | `HandsHolsterRotation` |

Lantern hand objects can also have their own sounds and oil use (`OnSound`, `OffSound`, `NoOilSound`, `FuelDrainSpeed`), and a lantern item can choose its hand object. See [Lanterns](SCRIPTING.md#lanterns) in SCRIPTING.md.

---

## Lights, sounds and materials

**Lights**, in the light elements of `.ent` and `.map` files:

| Attribute | Default | Meaning |
|---|---|---|
| `Brightness` | `1` | Multiplies the color of the light. |
| `Falloff` | `1` | Shape of the light's falloff. Only works with the full light shader, so don't rely on it for how a map looks. |

**Sound entities**, in the `<PROPERTIES>` of `.snt` files:

| Attribute | Default | Meaning |
|---|---|---|
| `AIVolume` | same as `Volume` | How loud the sound is to enemies. Use it for sounds that are loud to the player but shouldn't attract enemies, or the other way around. |
| `KeepPlayingOutOfRange` | `false` | A looping 3D sound keeps playing while the player is out of range, instead of starting over. |

**Materials**, in `.mat` files:

- `<IlluminationModulate>` is a new texture in `<TextureUnits>`. Its red channel scrolls over the `Illumination` texture and multiplies it, for things like flowing or pulsing light:

  ```xml
  <TextureUnits>
      <Illumination AnimFrameTime="" AnimMode="" File="pipe_illum.dds" Mipmaps="true" Type="2D" Wrap="Repeat" />
      <IlluminationModulate AnimFrameTime="" AnimMode="" File="pipe_flow.dds" Mipmaps="true" Type="2D" Wrap="Repeat" />
  </TextureUnits>
  ```

- `FresnelBias` and `FresnelPow` can be spelled correctly. The vanilla `FrenselBias` and `FrenselPow` still work.

---

## Testing your mod

These are settings in the player's own `main_settings.cfg`, in `settings/<MainSaveFolder>/`. Use them on your PC while making a mod. They aren't meant to be shipped with it.

| Section | Setting | Default | Meaning |
|---|---|---|---|
| `Main` | `LoadDebugMenu` | `false` | Turns on the debug menu. |
| `Main` | `ShowVersionInfo` | `false` | Shows the atrim version on screen. |
| `Main` | `FrameProfiler` | `false` | Shows where the frame time goes. |
| `Main` | `FrameProfilerSpikesOnly` | `false` | With `FrameProfiler` on, only logs hitches, so the game runs at its normal speed. |
| `Main` | `FrameProfilerCpuUsage` | `false` | With `FrameProfiler` on, logs what used the processor during a hitch. |
| `Main` | `ForceCacheLoadingAndSkipSaving` | `true` | Set this to `false` while you work on maps. See below. |
| `GraphicsAdvanced` | `LightShaderMode` | `0` | `0` picks the light shader for the video card, `1` is the full one and `2` the lite one for older cards. Try your maps with both `1` and `2`: the lite one has no normal maps, and only spotlights use their gobo. |

> [!IMPORTANT]
> With `ForceCacheLoadingAndSkipSaving` on, the game keeps using the existing enemy path node files even if the map is newer. Enemies then walk as if the map hadn't changed. Turn it off, start each map once, and ship the updated files.

### Debug toolbar

With `LoadDebugMenu` on, the debug toolbar has the tools of both *The Dark Descent* and *A Machine for Pigs*, in the tabs `Debug texts`, `Rendering`, `Map` and `Game`. These are the less obvious ones:

| Option | What it does |
|---|---|
| Show frame timing | Shows the CPU time of the game logic and of the rendering, and the number of draw calls. |
| Show AI log | Lists the last state changes of the enemies (e.g. `grunt_1: Patrol -> Hunt`). |
| Show G-buffer | Shows the textures that the lights are drawn from: color, normals and depth. |
| Show light complexity | Colors the screen from green (cheap) to red (expensive) by the lights on it, and lists the most expensive ones by name. |
| Show overdraw | The same for translucent materials that are drawn on top of each other, e.g. particles and fog. |
| Position attached props | Places every prop attached with `AttachPropToProp` at the position and rotation in the boxes, to find the values to use in the script. |

Light complexity and overdraw need the full light shader (`LightShaderMode` `1`), and don't work in Potato Mode.

- `hpl.log`, in the same folder, is the first place to look when something doesn't work. It lists missing files, script errors and replaced files. After a map has loaded, it also lists what took the most time and how much memory is in use.
- You can start a full conversion directly with `-fc`. Add `-hardmode` to start it in hard mode:

  ```
  amnesia-x64-Release.exe -fc "custom_stories/my_fc"
  ```

- `-nosound` starts the game without sound.

Before a release, also try your mod with a clean `settings` folder, as a new player would have it.

---

## Quick reference

**`custom_story_settings.cfg`**, `<Main>`: `InitCfgFile`, `HardModeSupported`, `ForceHardMode`, `DisableSaveButton`, `RemoddedStartMap`

**`main_init.cfg`**
- `<ConfigFiles>`: `DefaultPatchLanguage`
- `<Directories>`: `PatchLanguageFolder`
- `<Variables>`: `ForceHardMode`, `DisableSaveButton`
- `<RemoddedStartMap>`: `File`, `Folder`, `Pos`

**`menu.cfg`**
- `<Main>`: `TopMenuFontColor`, `TopMenuFontHighlightColor`, `TopMenuHoverSound`, `TopMenuSelectSound`, `GuiMenuButtonSound`, `GuiMenuClickSound`
- `<LoadScreen>`: `LoadingTextColor`, `GameLoadingTextColor`, `BaseLoadingTextColor`, `BarEnabled`, `BarWidth`, `BarHeight`, `BarGap`, `BarBackColor`, `BarFillColor`
- `<Hints>`: `HeaderColor`, `HeaderOscillate`, `HeaderOscillateColor`, `HeaderOscillateTime`, `TextColor`

**`game.cfg`**: `<Player_Movement_Penumbra>`, `<VoiceFlashback>`, `<Player_General>` `HeadSpinHitSound`

**`default_user_settings.cfg`**: `<Game>` `MovementStyle`

**Language files**: `<Entry>_Gamepad`

**Entity types**: `Enemy_ManPig`, `Enemy_Child`, `PhoneBox`, `VoiceFlashbackTrigger`, `AnimatedProp`, `ScriptProp`. **Area types**: `ColorGrading`, `Infection`

**Entity variables**
- Enemies: `Roaming`, `Blind`, `Deaf`, `Pose`, `AutoRemoveAtPathEnd`, `DarknessStillSightRangeMul`, `PathNodeReachedCheckVolumeScaleFactor`
- Props: `GlowEnabled`, `GlowColor`, `GlowOutlineColor`, `IsOccluder`. Bodies: `BlocksPathfinding`
- Lamps: `CanBeTurnedOff`, `NeedsTinderbox`, `ConnectionType`, `ConnectedLight2`, `ConnectionLight2Amount`, `ConnectionLight2UseOnColor`, `ConnectionLight2UseSpec`, `SynchronizeFlickering`, `FlickerActive`
- Areas: `LookUpTable`, `FadeTime` (`ColorGrading`), `IncrementSpeed`, `TotalIncrementBound`, `InfectionLevelLowerBound`, `InfectionLevelUpperBound`, `DisableOnLevelBoundHit` (`Infection`), `InfectionLevel` (`Liquid`), `DescInfectedCat`, `DescInfectedEntry`, `InfectedSound` (`Examine`)
- Objects: `VisionMinInfection`
- Script props: `ScriptFile`, `ScriptClass`, `InteractCrosshair`

**`.ho` files**: `PenumbraDrawTime`, `PenumbraHolsterTime`, `PenumbraHolsterOffset`, `PenumbraHolsterRotation`

**Lights**: `Brightness`, `Falloff`. **`.snt` files**: `AIVolume`, `KeepPlayingOutOfRange`. **`.mat` files**: `IlluminationModulate`, `FresnelBias`, `FresnelPow`
