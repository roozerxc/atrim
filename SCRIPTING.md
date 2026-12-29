# atrim: Game Logic Scripts

This page lists everything atrim changes in the HPL2/Amnesia script API compared to the vanilla *Amnesia: The Dark Descent* client: new functions, new overloads, fixed functions, and functions that now do nothing or have been removed from the game. Most of the new functions come from *Amnesia: A Machine for Pigs*, which was merged into atrim in v1.4.6.

For config files, entity variables and the other settings a mod can use, see [MODDING.md](MODDING.md).

Anything that's not listed here works exactly as described on the [Frictional Games Engine Scripts page](https://wiki.frictionalgames.com/page/HPL2/Engine_Scripts).

> [!WARNING]
> Scripts that use anything on this page will only work on the latest atrim client version. On the vanilla game client, the map script will fail to compile, which causes the game to crash and report a script compilation error. If your mod needs to run on vanilla too, keep the atrim-only calls out of it, or ship an atrim-only version (recommended).

---

## Contents

- [Script runtime changes](#script-runtime-changes)
- [Sanity drain](#sanity-drain)
- [Terror meter](#terror-meter)
- [Game scripts: General](#general)
- [Screen Effects](#screen-effects)
- [Player](#player)
- [Journal](#journal)
- [Particle Systems](#particle-systems)
- [Sounds & Music](#sounds--music)
- [Entities](#entities)
  - [General](#entities-general)
  - [Props](#props)
  - [Lamps](#lamps)
  - [Doors](#doors)
  - [Buttons](#buttons)
  - [Phones](#phones)
  - [Enemies](#enemies)
- [A Machine for Pigs functions](#a-machine-for-pigs-functions)
- [Amnesia: Remodded functions](#amnesia-remodded-functions)
- [Changed and fixed functions](#changed-and-fixed-functions)
- [Removed and no-op functions](#removed-and-no-op-functions)
- [Quick reference](#quick-reference)

---

## Script runtime changes

### `#include` directive

Map scripts can include other script files, like in *Amnesia: The Dark Descent* 1.5:

```cpp
#include "shared_functions.hps"
```

A relative path is resolved from the folder of the script that contains the `#include`. Each file is only included once, even if several scripts include it.

### `#if` blocks

Code between `#if WORD` and `#endif` is only compiled when the client defines `WORD`. atrim defines two words:

| Word | Defined since | Meaning |
|---|---|---|
| `ATRIM` | v1.4.666+ | The script runs on atrim. |
| `REMODDED` | v1.4.666+ | The client supports the *Amnesia: Remodded* script API. atrim defines it so scripts made for Remodded compile with their Remodded-only code. |

```cpp
#if ATRIM
    // atrim-only calls
#endif
```

There is no `#else`, and `#if` takes a single word. To run different code on other clients, wrap only the extra calls in `#if`.

### Functions with the same name as a game function

A script can have a function with the same name and parameters as one that the game has added since, e.g. its own `RemoveAllHints()`. The script is then built with its own function renamed to `ixiRemoveAllHints`, along with the calls to it, so it keeps working as before. Nothing has to be changed in the script:

- Timers and other callbacks still use the name in the script file (`AddTimer("hints", 1, "RemoveAllHints")`).
- Only functions that clash are renamed. A callback such as `void FadeIn(string &in asTimer)` can be used next to the game's `FadeIn(float afTime)`, as always.
- Every renamed function is listed in `hpl.log`.

> [!NOTE]
> The `ixi` prefix is reserved for this. Don't start the names of your own functions with it.

### Arrays

`array<T>` can be used as another way to write `T[]`, as in newer versions of AngelScript and the scripts of *A Machine for Pigs*. Both are the same type. Arrays also have the newer methods:

```cpp
void insertAt(uint, const T &in);
void insertLast(const T &in);
void removeAt(uint);
void removeLast();
int find(const T &in);
int find(uint, const T &in);
bool isEmpty();
void reserve(uint);
void set_length(uint);
void sortAsc();
void sortAsc(uint, uint);
void sortDesc();
void sortDesc(uint, uint);
```

- `find` works on arrays of strings, numbers and handles. The version with a `uint` starts at that index.
- `sortAsc` and `sortDesc` only work on arrays of strings and numbers.

```cpp
array<string> vNames;
vNames.insertLast("door_2");
vNames.insertLast("door_1");
vNames.sortAsc();
```

### `OnUpdate(float afStep)`

If a map script defines this function, the game calls it once per logic step (60 times per second) with the step length in seconds.

```cpp
void OnUpdate(float afStep)
{
    // runs every logic step
}
```

Since v1.4.666, `OnUpdate`:
- runs after map changes and after loading a save (before, it only ran when `OnEnter` had run),
- runs exactly once per step (it used to run twice),
- doesn't run while the game is paused, or while the inventory, journal or a menu is open.

Keep `OnUpdate` cheap. It runs 60 times a second, so use timers or collide callbacks when you can.

### Timer callbacks

Timer callbacks with the usual signature `void MyTimer(string &in asTimer)` are now called directly, with a proper script string as the argument. Callbacks with any other signature still run the old way.

### Wildcards

Functions that take an entity name and change a property accept `*` wildcards, as in vanilla (e.g. `SetLampLit("candle_*", true, true)`). `AddPropForce` and `AddPropImpulse` now accept them as well.

### Script classes and `cEntity`

An entity can run its own script class, without callbacks in the map script. This also adds the script types `cEntity` and `cVector3f`, and the functions `Map_GetEntity`, `Map_GetEntityByID`, `Player_GetPosition`, `Player_GetFeetPosition` and `Player_GetCameraPosition`, which map scripts can use too. See [Script props](MODDING.md#script-props) in MODDING.md.

---

## Sanity drain

Vanilla has one switch, `SetSanityDrainDisabled`, and it only stops the darkness from draining sanity. atrim adds a new global switch that blocks *every* sanity loss.

```cpp
void SetGlobalSanityDrainDisabled(bool abX);
```

Blocks all sanity loss for the player: darkness, seeing enemies, `GiveSanityDamage`, insanity events, and anything else that lowers sanity through the game. The "enemy seen" and "sanity hit" hints are not shown while this is on. Since v1.4.666 the setting is kept in save games.

This is the way to make a whole map sanity-proof. You no longer need to use `SetEnemySanityDecreaseActive("*", false)` with wildcards.

1. *abX* - true disables all sanity loss, false restores normal behavior

> [!IMPORTANT]
> `SetPlayerSanity` and `AddPlayerSanity` with a negative value still changes sanity directly, so a script can still lower it on purpose.

```cpp
void SetPlayerSanityDrainDisabled(bool abX);
```

An alias of `SetSanityDrainDisabled`, with a name that matches the other `SetPlayer...` functions. Like its counterpart, it only stops the darkness from draining sanity. Enemies and scripted events still lower it.

1. *abX* - true stops darkness drain

```cpp
void SetSanityDrainDisabled(bool abX);
```

Works as in vanilla: it only affects the darkness drain (Early v1.4.6 betas also made it stop drain from looking at enemies. This is no longer the case)

```cpp
void SetEnemySanityDecreaseActive(string &in asName, bool abX);
```

Works as in vanilla. Use it when you only want specific enemies to stop draining sanity.

**Which one to use**

| Goal | Function |
|---|---|
| No sanity loss at all on this map | `SetGlobalSanityDrainDisabled(true)` |
| Darkness doesn't drain, everything else does | `SetSanityDrainDisabled(true)` / `SetPlayerSanityDrainDisabled(true)` |
| One enemy (or group) doesn't drain | `SetEnemySanityDecreaseActive("name", false)` |

---

## Terror meter

The terror meter is the screeching sound that fades in while an enemy is chasing the player. Players can already turn it off for themselves in the sound options. However, these script functions let a map mute it too.

```cpp
void SetGlobalMuteTerrorSound(bool abX);
```

Mutes the terror meter for every enemy in the map. The setting is kept in save games.

1. *abX* - true mutes the terror meter, false restores it

```cpp
void SetPlayerMuteTerrorSound(bool abX);
```

An alias of `SetGlobalMuteTerrorSound`, with a name that matches the other `SetPlayer...` functions.

1. *abX* - true mutes the terror meter, false restores it

```cpp
void SetEnemyMuteTerrorSound(string &in asName, bool abX);
```

Mutes the terror meter for one enemy (or several, with `*` wildcards). The sound only plays while at least one enemy that isn't muted is after the player. If only muted enemies are after the player, the sound fades out. If a non-muted enemy joins the chase, it comes back at the current terror level. The setting is kept in save games.

1. *asName* - the enemy's name
2. *abX* - true mutes this enemy's terror meter, false restores it

To mute the terror meter for every single enemy in the whole map, use `SetGlobalMuteTerrorSound(true)` rather than `SetEnemyMuteTerrorSound("*", true)`, since the wildcard only reaches enemies that exist when it's called.

---

## General

```cpp
void CheckPoint(string &in asName, string &in asStartPos, string &in asCallback,
                string &in asDeathHintCat, string &in asDeathHintEntry, bool abKeepPlayerInLimbo);
```

A new overload of `CheckPoint` with an extra "limbo" flag. The old 5-parameter version still works and behaves like vanilla.

When *abKeepPlayerInLimbo* is true and the player dies, the death screen stays black and the checkpoint callback runs right away, while the player is still "dead". The player doesn't respawn until the script calls `ReleasePlayerFromLimbo()`. You can use this to change the map behind the black screen before the player wakes up. The callback only runs once, not again on respawn.

1. *asName* - the internal name
2. *asStartPos* - the name of the start position to respawn at
3. *asCallback* - the function to call when the player dies. Syntax: `void MyFunc(string &in asName, int alCount)`
4. *asDeathHintCat* - the category of the death hint message in the .lang file
5. *asDeathHintEntry* - the entry of the death hint message in the .lang file
6. *abKeepPlayerInLimbo* - keep the player dead on a black screen until `ReleasePlayerFromLimbo` is called

```cpp
void ReleasePlayerFromLimbo();
```

Lets a player who is held in limbo (see `CheckPoint` above) respawn at the checkpoint.

```cpp
void SetFogType(int alType);
```

Sets how the map's fog thickens with distance (v1.4.666+). `SetFogActive` and `SetFogColor` work the same for all types.

| Value | Type | Meaning |
|---|---|---|
| 0 | Linear | The vanilla fog (the default). Goes from the start to the end distance set with `SetFogProperties`. |
| 1 | Exponential | Thickens with distance, by the density set with `SetFogDensity`. |
| 2 | Height | Like exponential, but thins out above the height set with `SetFogHeight`. Use it for fog that lies low in valleys and rooms. |

```cpp
void SetFogDensity(float afDensity);
```

Sets how fast exponential and height fog thickens, per meter. The default is 0.05. Has no effect on linear fog.

```cpp
void SetFogHeight(float afHeight, float afFalloff);
```

Sets the layer used by height fog.

1. *afHeight* - the height (Y position in the map) where the fog has the density set with `SetFogDensity`. It's thicker below it and thinner above it. The default is 0
2. *afFalloff* - how fast the fog thins out with height. Higher values give a thinner layer. The default is 0.5

```cpp
// A low layer of mist
SetFogActive(true);
SetFogColor(0.5f, 0.55f, 0.6f, 1);
SetFogProperties(0, 100, 1, false);
SetFogType(2);
SetFogDensity(0.2f);
SetFogHeight(0, 1.5f);
```

> [!IMPORTANT]
> Exponential and height fog still start at the start distance of `SetFogProperties`, but ignore its end distance and falloff exponent. Its *abCulling* does still hide everything past the end distance, so set it to false for these types, or objects may disappear before the fog covers them.

The fog type, density and height are kept in save games.

---

## Screen Effects

```cpp
void ShowScreenImage(string &in asImageName, float afX, float afY, float afScale,
                     bool abUseRelativeCoordinates, float afDuration, float afFadeIn, float afFadeOut);
```

Shows an image on top of the screen, with a fade in and a fade out. Only one screen image can be shown at a time. Calling this again replaces the current image.

1. *asImageName* - the image file
2. *afX* - X offset from the center of the screen
3. *afY* - Y offset from the center of the screen
4. *afScale* - size of the image (see the note below)
5. *abUseRelativeCoordinates* - if true, *afX*/*afY* are fractions of the screen size (0.5 = half the screen). If false, they are pixels
6. *afDuration* - how long the image stays fully visible, in seconds
7. *afFadeIn* - fade in time in seconds
8. *afFadeOut* - fade out time in seconds

> [!WARNING]
> *afScale* is used as the width and height in pixels, so the image is drawn square, from its top-left corner rather than centered. This is the same as in *A Machine for Pigs* and is kept on purpose, so mods made for it look the same. For example, *Lifeless - Descent Into Abandon* uses it to show an item icon count on the bottom right corner.

```cpp
void HideScreenImageImmediately();
```

Removes the screen image right away.

```cpp
void HideScreenImageWithFade(float afFadeOut);
```

Fades out the current screen image.

1. *afFadeOut* - fade out time in seconds

```cpp
void AddEffectVoice(string &in asVoiceFile, string &in asEffectFile, string &in asTextCat, string &in asTextEntry,
                    bool abUsePosition, string &in asPosEntity, float afMinDistance, float afMaxDistance,
                    int alPriority, bool abStopInterrupted);
```

A new overload of `AddEffectVoice` with a priority. Lines with the same priority are queued one after the other, as in vanilla (all vanilla lines use priority 0). A line with a **higher** priority interrupts a playing line with a lower priority.

1. *asVoiceFile* - the voice sound file
2. *asEffectFile* - the effect sound file (radio crackle etc.), can be ""
3. *asTextCat* - the .lang category of the subtitle
4. *asTextEntry* - the .lang entry of the subtitle
5. *abUsePosition* - play the voice from an entity's position
6. *asPosEntity* - the entity to play from, if *abUsePosition* is true
7. *afMinDistance* - minimum distance of the 3D sound
8. *afMaxDistance* - maximum distance of the 3D sound
9. *alPriority* - priority of the line (default lines are 0)
10. *abStopInterrupted* - if true, an interrupted line is dropped. If false, it picks up where it stopped once this line is over

```cpp
void AddEffectVoice2(string &in asVoiceFile, string &in asEffectFile, string &in asTextCat,
                     string &in asTextEntry, float afTextDelay,
                     string &in asText2Entry, float afText2Delay,
                     bool abUsePosition, string &in asPosEntity, float afMinDistance, float afMaxDistance);
```

Plays one voice file with several subtitle lines that appear one after another. Each delay is counted in seconds from the start of the voice line. Each subtitle replaces the one before it. `AddEffectVoice3` to `AddEffectVoice7` work the same way, with 3 to 7 subtitle entries (`asText3Entry, afText3Delay`, ... up to `asText7Entry, afText7Delay`), placed before *abUsePosition*. All entries use the same *asTextCat*. An empty entry is skipped.

1. *asVoiceFile* - the voice sound file
2. *asEffectFile* - the effect sound file, can be ""
3. *asTextCat* - the .lang category for all subtitles
4. *asTextEntry* - first subtitle entry
5. *afTextDelay* - when the first subtitle appears (0 = right away)
6. *asText2Entry* - second subtitle entry
7. *afText2Delay* - when the second subtitle appears
8. *abUsePosition*, *asPosEntity*, *afMinDistance*, *afMaxDistance* - same as `AddEffectVoice`

```cpp
void FadeImageTrailTo(float afAmount, float afSpeed);
```

**No longer does anything.** atrim removed the image trail effect and replaced it with HPL1/Penumbra-style motion blur, which the player turns on in the options menu. Scripts can't control it. The function still exists so old maps keep loading.

---

## Player

```cpp
float GetPlayerBodyPitch();
float GetPlayerBodyYaw();
```

Return the current pitch / yaw of the player's character body, in **radians**.

```cpp
float GetPlayerCameraPitch();
float GetPlayerCameraYaw();
```

Return the current pitch / yaw of the player's camera (where the player is looking), in **radians**. To get degrees, multiply by `57.2958f`.

```cpp
float GetPlayerXSpeed();
float GetPlayerZSpeed();
```

Return the player's speed along the world X / Z axis, as a companion to the vanilla `GetPlayerYSpeed`.

```cpp
void FadePlayerPitchTo(float afX, float afSpeedMul, float afMaxSpeed);
```

Tilts the player's head up or down (pitch), like `FadePlayerRollTo` does for roll.

1. *afX* - pitch in degrees
2. *afSpeedMul* - speed multiplier (higher = faster)
3. *afMaxSpeed* - maximum speed in degrees per second

```cpp
void SetLanternFlickerActive(bool abX);
```

Makes the player's lantern flicker.

1. *abX* - flicker on/off

---

## Journal

```cpp
void SetJournalDisabled(bool abX);
bool GetJournalDisabled();
```

Takes the journal away from the player, e.g. for a "lost journal" moment in your story. While it's disabled:

- the Journal and Quest Log keys do nothing,
- the journal icon is hidden in the inventory (it can't be clicked or reached with a gamepad),
- the player can't reread the last note, and the "reread" hint isn't shown.

Picking up a note or diary still shows it once and adds it to the journal. When the journal is enabled again, everything the player found is there. The setting is kept in save games. `GetJournalDisabled` returns the current setting (false by default).

1. *abX* - true takes the journal away, false gives it back

---

## Particle Systems

```cpp
void DestroyParticleSystemInstantly(string &in asName);
```

Removes a particle system and all of its particles right away. `DestroyParticleSystem` only stops emitting and lets the existing particles fade out.

1. *asName* - the particle system's name

```cpp
void SetParticleSystemActive(string &in asName, bool abActive);
```

Turns a particle system on or off without destroying it.

1. *asName* - the particle system's name
2. *abActive* - on/off

---

## Sounds & Music

```cpp
void PlaySoundAtPosition(string &in asSoundName, string &in asSoundFile,
                         float afX, float afY, float afZ, float afFadeSpeed, bool abSaveSound);
```

Like `PlaySoundAtEntity`, but plays at world coordinates.

1. *asSoundName* - internal name
2. *asSoundFile* - the sound file
3. *afX*, *afY*, *afZ* - world position
4. *afFadeSpeed* - fade in time in seconds (0 = no fade)
5. *abSaveSound* - save the sound in save games (use true for looping sounds)

---

## Entities

### Entities: General

```cpp
bool GetEntityActive(string &in asName);
```

Returns true if the entity is active. Returns false if it's inactive or doesn't exist.

```cpp
void CreateEntityAtArea(string &in asEntityName, string &in asEntityFile, string &in asAreaName, bool abFullGameSave,
                        float afPosX, float afPosY, float afPosZ, float afRotX, float afRotY, float afRotZ);
```

A new overload of `CreateEntityAtArea` with an offset. The 4-parameter version still works.

1. *asEntityName* - name of the new entity
2. *asEntityFile* - the .ent file
3. *asAreaName* - the area to create it at
4. *abFullGameSave* - save the whole entity state in save games
5. *afPosX*, *afPosY*, *afPosZ* - position offset, relative to the area
6. *afRotX*, *afRotY*, *afRotZ* - rotation offset in degrees, relative to the area

```cpp
void SetPhysicsAutoDisable(string &in asName, bool abAutoDisable);
```

Sets whether a prop's physics body may go to sleep when it stops moving. Turn auto-disable off for props that must keep reacting (e.g. something that's moved by a script every frame).

1. *asName* - the prop's name
2. *abAutoDisable* - allow the body to sleep

### Props

```cpp
void PlayCurrentPropAnimation(string &in asProp, float afFadeTime, bool abLoop);
void PauseCurrentPropAnimation(string &in asProp, float afFadeTime);
void StopPropAnimation(string &in asProp);
```

Resume, pause or stop the animation that's currently set on a prop (see vanilla `PlayPropAnimation`).

1. *asProp* - the prop's name
2. *afFadeTime* - blend time in seconds
3. *abLoop* - loop the animation

```cpp
void SetPropAnimationSpeed(string &in asProp, float afSpeed);
```

Sets the playback speed of all of a prop's animations (1 = normal).

```cpp
void SetPropAnimationPosition(string &in asProp, float afPos);
```

Jumps the prop's active animation to a time position, in seconds.

```cpp
void AttachPropToBone(string &in asChildEntityName, string &in asParentEntityName, string &in asParentBoneName,
                      float fPosX, float fPosY, float fPosZ, float fRotX, float fRotY, float fRotZ);
```

Attaches an existing prop to a bone of another entity (e.g. an enemy's hand), so it follows the bone's animation.

1. *asChildEntityName* - the prop to attach
2. *asParentEntityName* - the entity with the bone
3. *asParentBoneName* - the bone's name
4. *fPosX*, *fPosY*, *fPosZ* - position offset from the bone
5. *fRotX*, *fRotY*, *fRotZ* - rotation offset in degrees

```cpp
void DetachPropFromBone(string &in asChildEntityName);
```

Detaches a prop that was attached with `AttachPropToBone`.

```cpp
void AttachAreaToProp(string &in asAreaName, string &in asProp, int alBody);
```

Attaches an area to one of a prop's bodies, so the area moves with the prop.

1. *asAreaName* - the area
2. *asProp* - the prop
3. *alBody* - index of the prop's body (0 = first)

### Lamps

```cpp
void FadeLampTo(string &in asName, float afR, float afG, float afB, float afA, float afRadius, float afTime);
```

Fades the light(s) of a lamp entity to a new color and radius. Use a negative value to keep any value as it is. This also turns off the lamp's flickering.

1. *asName* - the lamp's name
2. *afR*, *afG*, *afB*, *afA* - color (0-1), negative = keep
3. *afRadius* - radius, negative = keep
4. *afTime* - fade time in seconds

```cpp
void SetLampCanBeLitByPlayer(string &in asName, bool abLit);
```

Sets whether the player can light the lamp with a tinderbox. This is saved in save games.

```cpp
void SetLampFlickerActive(string &in asName, bool abActive);
```

Turns a lamp entity's flickering on or off. `SetLightFlickerActive` does the same for plain lights.

```cpp
void SetBoxLightGroundColor(string &in asLightName, float afR, float afG, float afB);
```

Gives surfaces that face down a different color than surfaces that face up in a box light, for softer ambient light (v1.4.666+). This is kept in save games.

1. *asLightName* - the box light's name. Wildcards don't work here
2. *afR*, *afG*, *afB* - multiplies the light's color for surfaces that face down. `1, 1, 1` lights all sides the same, as in vanilla. A negative value goes back to the default, which is the player's `AmbientShading` setting

The effect isn't shown in the simpler render modes for weak video cards, where the box light looks as in vanilla.

### Doors

```cpp
void SetSwingDoorOpenAmount(string &in asName, float afOpenAmount, float afDuration, bool abOpenTowardsMaxAngle);
```

Opens a swing door to a set amount, smoothly.

1. *asName* - the door's name
2. *afOpenAmount* - how far to open it: 0 = closed, 1 = fully open
3. *afDuration* - time in seconds (0 = instant)
4. *abOpenTowardsMaxAngle* - open towards the hinge's max angle (true) or min angle (false). Nothing happens if that side's angle is 0

### Buttons

```cpp
void SetButtonCanBeSwitchedOn(string &in asName, bool abCanBeSwitchedOn);
void SetButtonCanBeSwitchedOff(string &in asName, bool abCanBeSwitchedOff);
```

Sets whether the player can press a button entity on / off.

### Phones

```cpp
void StartPhoneRinging(string &in asName);
void StopPhoneRinging(string &in asName);
void HangUpPhone(string &in asName);
```

Control a `PhoneBox` prop (the AMFP phone).

These only affect `PhoneBox` props. If the name matches another prop type, nothing happens and a warning is logged. Wildcards only match phones.

### Enemies

```cpp
int GetEnemyState(string &in asName);
```

Returns the enemy's current AI state as a number. `GetEnemyStateName` returns the same as text.

| Value | State | | Value | State |
|---|---|---|---|---|
| 0 | Idle | | 10 | HuntPause |
| 1 | GoHome | | 11 | HuntWander |
| 2 | Wait | | 12 | AttackMeleeShort |
| 3 | Patrol | | 13 | AttackMeleeLong |
| 4 | Investigate | | 14 | AttackRange |
| 5 | Alert | | 15 | BreakDoor |
| 6 | Search | | 16 | Dead |
| 7 | Eat | | 18 | Flee |
| 8 | Hurt | | 19 | Stalk |
| 9 | Hunt | | 20 | Track |

```cpp
float GetEnemyPlayerDistance(string &in asEnemyName);
```

Returns the distance between the enemy and the player.

```cpp
bool GetPlayerCanSeeEnemy(string &in asEnemyName);
```

Returns true if the enemy is currently seen by the player.

```cpp
void SetEnemyBlind(string &in asName, bool abX);
void SetEnemyDeaf(string &in asName, bool abX);
```

A blind enemy can't see the player. A deaf enemy ignores sounds. Both are saved in save games.

```cpp
void SetEnemyRunning(string &in asName, bool abX);
```

Makes the enemy always move at its run speed, in every AI state (patrol, investigate, search, etc.), without making it hunt the player. The run animation plays on its own, since the animation follows the speed. Calling it with false goes back to the speed the current state uses. The setting is kept in save games and isn't reset when the player respawns at a checkpoint.

1. *asName* - the enemy's name (`*` wildcards work)
2. *abX* - true makes the enemy run, false gives the speed back to the AI

> [!IMPORTANT]
> The ManPig's `RunSpeedMul` is applied by its own states when they switch to running. If you turn `SetEnemyRunning` on or off in the middle of a ManPig state, it moves at plain run speed until its next state change.

```cpp
void SetEnemyRoaming(string &in asName, bool abX);
```

Makes an enemy that has no patrol nodes roam around the map's path nodes instead of standing still (v1.4.666+). It prefers places it hasn't been to lately. Patrol nodes still come first if it has any. This is kept in save games.

1. *asName* - the enemy's name (`*` wildcards work)
2. *abX* - turn roaming on or off

It can also be set with the `Roaming` variable of the enemy. See [Enemies](MODDING.md#enemies) in MODDING.md.

```cpp
void SetEnemyActivationDistance(string &in asName, float afX);
```

Sets the distance at which the enemy reacts to the player (the entity's `ActivationDistance`).

```cpp
void ForceEnemyWaitState(string &in asName);
```

Puts the enemy in its Wait state right away.

```cpp
void SendEnemyTimeOut(string &in asEnemyName, float afTimeOut);
```

Sends the enemy's current AI state a "time out" message after *afTimeOut* seconds. It's the same message the AI uses internally to end waits, searches, etc.

```cpp
void PlayEnemyAnimation(string &in asEnemyName, string &in asAnimName, bool abLoop, float afFadeTime);
```

Plays an animation on the enemy. **This clears the enemy's patrol nodes.**

1. *asEnemyName* - the enemy
2. *asAnimName* - the animation name
3. *abLoop* - loop
4. *afFadeTime* - blend time in seconds

```cpp
void PlayScriptedAnimation(string &in asEnemyName, string &in asAnimationName, bool abLoopAnimation);
```

Plays an animation on the enemy with a 0.5 second blend, without clearing patrol nodes.

```cpp
void ChangeEnemyPose(string &in asName, string &in asPoseType);
```

Switches the pose of enemies that have several poses: `"Biped"` or `"Quadruped"`. Only the AMFP Manpig and Child enemy types react to it.

```cpp
void AddEnemyPatrolNode(string &in asEnemyName, string &in asNodeName, float afWaitTime,
                        string &in asAnimation, bool abLoopAnimation);
```

A new overload of `AddEnemyPatrolNode` that sets whether the animation at the node loops. The 4-parameter version still works and loops, as in vanilla.

---
 
## A Machine for Pigs functions

These can be called in any story, but infection and hints only do something with a `game.cfg` made for *A Machine for Pigs* (see [game.cfg](MODDING.md#gamecfg)). Sanity stays at 100 there, so `GiveSanityDamage` and the other functions that lower it have no effect.

```cpp
void SetPlayerInfection(float afInfection);
void AddPlayerInfection(float afInfection);
float GetPlayerInfection();
void GiveInfectionDamage(float afAmount, bool abUseEffect);
void SetInfectionFauxMode(bool abFauxMode);
void SetPlayerUsesDragFootsteps(bool abX);
```

- `SetPlayerInfection`, `AddPlayerInfection`, `GetPlayerInfection` - the infection, from 0 to 100. In *The Dark Descent* it stays 0.
- `GiveInfectionDamage` - raises the infection. *abUseEffect* also plays the hit effect.
- `SetInfectionFauxMode` - shows the effects of the infection without the player dying from it.
- `SetPlayerUsesDragFootsteps` - plays dragging footsteps while the player walks.

```cpp
void AddHint(string& asNameAndTextEntry, string& asImage);
void RemoveHint(string& asName);
void RemoveAllHints();
```

Hints are listed in the journal, and the Quest Log key opens the newest one. In *The Dark Descent*, `AddHint` does nothing. The text comes from the `Hint_<name>_Name` and `Hint_<name>_Text` entries in the `Journal` category. *asImage* is not used.

> [!IMPORTANT]
> `RemoveHint` is in both games, but does not do the same in them:
> - *The Dark Descent*: a hint of `GiveHint` can be shown again, as always. Nothing changes for existing mods.
> - *A Machine for Pigs*: removes a hint of `AddHint` from the journal. It has no effect on the hints of `GiveHint`.

---

## Amnesia: Remodded functions

atrim supports the script functions that *Amnesia: Remodded* (1.0, 1.2 and 2.0) adds, so that mods made for Remodded can also run on atrim. They are listed here, so atrim modders can use them too. Angles are in radians unless stated otherwise.

### Transforms

```cpp
float GetEntityRotationX(string &in asName, int alBody);
float GetEntityRotationY(string &in asName, int alBody);
float GetEntityRotationZ(string &in asName, int alBody);
```

Returns the rotation (XYZ euler angles) of one of the entity's physics bodies, relative to its parent.

1. *asName* - the entity's name
2. *alBody* - index of the body (0 for the main body)

```cpp
void SetEntityRotation(string &in asName, float afRotX, float afRotY, float afRotZ, int alBody);
```

Sets the world rotation (XYZ euler angles) of one of the entity's physics bodies, keeping its position.

```cpp
void SetEntityRotationAndPosition(string &in asName, float afRotX, float afRotY, float afRotZ,
                                  float afPosX, float afPosY, float afPosZ, int alBody);
```

Sets the world rotation and position of one of the entity's physics bodies. Unlike in Remodded, where *afRotZ* was also used as the Z position, rotation and position are independent, so this bug has been fixed, thus this script function can finally be used properly here.

```cpp
float GetBonePosX(string &in asEntity, string &in asBone);
float GetBonePosY(string &in asEntity, string &in asBone);
float GetBonePosZ(string &in asEntity, string &in asBone);
float GetBoneRotX(string &in asEntity, string &in asBone);
float GetBoneRotY(string &in asEntity, string &in asBone);
float GetBoneRotZ(string &in asEntity, string &in asBone);
```

Returns the world position or rotation (XYZ euler angles) of a bone in an animated entity, such as an enemy.

```cpp
float GetCameraRotationX();
float GetCameraRotationY();
float GetCameraRotationZ();
```

Returns the player camera's pitch, yaw and roll.

```cpp
float fLerp(float a, float b, float t);
```

Linear interpolation from *a* to *b*: returns *a* when *t* is 0 and *b* when *t* is 1.

### Queries

```cpp
bool CheckEntityLineOfSight(string &in asEntity1, string &in asEntity2);
bool CheckEntityLineOfSight(string &in asEntity1, string &in asEntity2, bool abCheckShadows);
```

Returns true if nothing blocks a straight line between the two entities' main bodies. Use `"Player"` for the player. The 2-parameter version (Remodded 1.x) doesn't count shadow-casting geometry, same as passing `false`.

```cpp
bool CheckIfEnemyDetectsPlayer(string &in asEnemy);
```

Returns true if the enemy currently detects the player.

```cpp
float GetLightLevelAtPos(float afX, float afY, float afZ, float afRadius);
```

Returns how lit a point is, the same measure the player's sanity uses for darkness. *afRadius* is added to each light's radius.

```cpp
bool GetLampLit(string &in asName);
```

Returns true if the lamp is lit.

```cpp
bool GetPropAwake(string &in asName);
void SetPropAwake(string &in asName, bool abAwake);
```

Gets or wakes up a prop's physics bodies. `SetPropAwake` with `false` does nothing; bodies go to sleep on their own when they stop moving.

```cpp
void DeleteEntity(string &in asName);
```

Removes the entity from the map. Supports wildcards. It's safe for an entity's own callback to delete it; the entity is removed after the script returns.

```cpp
bool IsHardMode();
bool GetHardmodeEnabled();
```

Return true if the game runs in hard mode. `IsHardMode` is the Remodded 1.x name, `GetHardmodeEnabled` the Remodded 2.0 name.

### Gravity

```cpp
void SetPlayerGravity(float afX, float afY, float afZ);
void ResetPlayerGravity();
void SetWorldGravity(float afX, float afY, float afZ);
void ResetWorldGravity();
```

Set the gravity of the player or of every other physics body in the map, in m/s². The reset functions go back to `GravityForce` in `game.cfg` for the player and to 9.81 m/s² down for the world.

The gravity belongs to the map it was set in. It's kept in save games and when the player comes back to that map later; in other maps the player and world have normal gravity. (In Remodded, it was lost when loading a save.)

### Journal and tinderboxes

```cpp
int AddDiary(string &in asNameAndTextEntry, string &in asImage);
```

Same as vanilla, but returns the number of the entry that was added (1 for the first entry of that diary), as in Remodded 2.0. Scripts that ignore the result still work.

```cpp
void RemoveNote(string &in asNameAndTextEntry);
void RemoveAllNotes();
```

Removes a note (the same name you passed to `AddNote`), or every note, from the journal.

```cpp
void RemoveDiary(string &in asNameAndTextEntry, int alEntryIdx);
void RemoveDiaries(string &in asNameAndTextEntry);
void RemoveAllDiaries();
```

Removes one entry of a diary, every entry of a diary, or every diary from the journal.

1. *asNameAndTextEntry* - the diary's name, as passed to `AddDiary`
2. *alEntryIdx* - the entry number `AddDiary` returned; a negative number removes the latest entry

The next `AddDiary` for that diary continues from the number of entries left, as when the entries were picked up.

```cpp
int GetTinderboxes();
void SetTinderboxes(int alAmount);
void AddTinderboxes(int alAmount);
void RemoveTinderboxes(int alAmount);
```

Gets or changes how many tinderboxes the player carries. The count never goes below 0.

### Items

```cpp
void GiveItemStack(string &in asName, string &in asType, string &in asSubTypeName,
                   string &in asImageName, float afAmount, int alCount);
void RemoveItemStack(string &in asName, int alCount);
```

`GiveItemStack` gives the player *alCount* items of a stackable type (Remodded 1.2), with the same parameters as `GiveItem`. If the player already has the item, the items are added to its stack. The stack never goes over the item type's max count (`game.cfg`). For `tinderbox`, *alCount* tinderboxes are added. A type that doesn't stack (e.g. `lantern`) logs a warning and gives one item.

`RemoveItemStack` takes *alCount* items from the stack and removes the item when none are left. An item that doesn't stack logs a warning and isn't changed.

> [!IMPORTANT]
> In Remodded, `GiveItemStack` set the stack to *alCount* (dropping what the player had), could go over the max count and crashed for tinderboxes.

### Lanterns

```cpp
void SetCurrentLantern(string &in asLantern);
string& GetCurrentLantern();
```

Sets or gets which lantern hand object the player uses (Remodded 2.0). `"lantern"` is the vanilla one and the default. The name is the folder and `.ho` file in `models/hand_objects`. If the lantern is lit, it's swapped in the player's hand right away. A name that isn't a `LightSource` hand object logs an error and keeps the current lantern. The current lantern is kept in save games.

```cpp
void SetLantern(int alLantern);
int GetLantern();
```

The Remodded 1.x way to pick a lantern, by number: 0 is `"lantern"` (the vanilla lantern, or the one a full conversion replaces it with), and any other number N is `"lantern<N>"`. `GetLantern` returns -1 if the current lantern isn't named like that.

Lantern items can pick their own lantern, with these variables in the item's `.ent` file:

| Variable | Default | Meaning |
|---|---|---|
| `LanternUseHandObject` | `false` | Using the item switches to the lantern in `LanternHandObject`. |
| `LanternHandObject` | `lantern` | The lantern hand object to use. |

Using another lantern item while a lantern is lit swaps it and keeps it lit.

A lantern's `.ho` file can set these in its `Settings` element. Each one falls back to `Player_Lantern` in `game.cfg`:

| Attribute | Remodded 1.x name | `game.cfg` fallback | Meaning |
|---|---|---|---|
| `OnSound` | `LanternOnSound` | `TurnOnSound` | Sound when the lantern is lit. |
| `OffSound` | `LanternOffSound` | `TurnOffSound` | Sound when the lantern is put away. |
| `NoOilSound` | `LanternNoOilSound` | `OutOfOilSound` | Sound when it runs out of oil. |
| `FuelDrainSpeed` | `LanternOilDrainSpeed` | `LowerOilSpeed` | How fast it uses oil. |

`SetLanternFlickerActive` affects the current lantern.

```cpp
void SetLanternDisabledEx(bool abX, bool abForceInactive);
```

Same as `SetLanternDisabled` (Remodded 1.2), but with *abForceInactive* `false` a lit lantern stays lit. Once it's put away, it can't be lit again until the lantern is enabled.

```cpp
void SetLanternActiveWithCallback(bool abX, bool abUseEffects, string &in asCallback);
```

Same as `SetLanternActive` (Remodded 1.2), then calls *asCallback* once the hands have finished drawing or putting away the lantern. Until then, the player can't toggle the lantern.

Callback syntax: `void MyFunc(bool abLit)`

*abLit* tells whether the lantern is lit. If the lantern already is in the asked state, or can't be toggled (no lantern, no oil, disabled), the callback runs right away. (In Remodded, it then waited for some later toggle.) Leaving the map drops a callback that hasn't run yet.

### Saving

```cpp
void ForceSave(string &in asName);
```

Saves the game right away. *asName* goes at the start of the save file name and is shown in the load menu; only letters, digits and dashes are kept (an empty name becomes `Save`). In hard mode it makes a hard mode save instead, so Continue still works. Forced saves count towards the autosave limit, so the oldest saves are deleted as with autosaves.

### Ropes

```cpp
void CreateRope(string &in asName, string &in asStartArea, string &in asEndArea,
                string &in asStartBody, string &in asEndBody,
                float afMinTotalLength, float afMaxTotalLength,
                float afSegmentLength, float afDamping, float afStrength, float afStiffness,
                string &in asMaterial, float afRadius, float afLengthTileAmount, float afLengthTileSize,
                string &in asSound, float afSoundStartSpeed, float afSoundStopSpeed,
                bool abAutoMove, float afAutoMoveAcc, float afAutoMoveMaxSpeed);
```

Creates a rope from one area to another, like a rope area placed in the level editor. The rope is kept in save games and when the player comes back to the map. (In Remodded 1.2, script ropes got lost or mixed up with map ropes.)

1. *asName* - the rope's name
2. *asStartArea*, *asEndArea* - areas at the two ends
3. *asStartBody*, *asEndBody* - a body or prop to attach each end to, or ""
4. *afMinTotalLength*, *afMaxTotalLength* - length limits
5. *afSegmentLength* - length of each segment (must be above 0)
6. *afDamping*, *afStrength*, *afStiffness* - rope physics
7. *asMaterial* - the rope's material file
8. *afRadius* - the rope's thickness
9. *afLengthTileAmount*, *afLengthTileSize* - texture tiling along the rope
10. *asSound*, *afSoundStartSpeed*, *afSoundStopSpeed* - motor sound, and the speeds where it starts and stops
11. *abAutoMove*, *afAutoMoveAcc*, *afAutoMoveMaxSpeed* - make the rope move on its own

### Hands

```cpp
void SetCurrentHands(string &in asHands);
string& GetCurrentHands();
```

Sets or gets which hands model the player has (Remodded 2.0): `models/player/hands/<asHands>.ent`. `"hands"` is the vanilla one and the default. If the player holds something (e.g. the lantern), it's put away, the hands are swapped and it's drawn again. A file that can't be found logs an error and keeps the current hands. The current hands are kept in save games and between maps.

```cpp
void SetArm(int alArm);
int GetArm();
```

The Remodded 1.x way to pick hands, by number: 0 is `"hands"` (the vanilla hands, or the ones a full conversion replaces them with), and any other number N is `"hands<N>"`. `GetArm` returns -1 if the current hands aren't named like that.

The hands model needs the bones and animations the hand objects use (e.g. the lantern's attach bone and its draw, idle and holster animations).

### Camera

```cpp
void AttachPlayerCameraToEntity(string &in asEntity);
void DetachPlayerCamera();
```

Moves the player's view to an entity (Remodded 2.0), e.g. for a cutscene or a security camera. Every update the camera takes the position and rotation of the entity's main body, or of its mesh if it has no body. The camera looks down the entity's -Z axis, with +Y up. `DetachPlayerCamera` gives back the view the player had.

- The player can't look around while the camera is attached, but can still move. Use `SetPlayerActive(false)` to stop that too.
- The attachment is kept in save games. Leaving the map or dying detaches the camera, so the death and the respawn play out from the player's view.
- If the entity is removed, the camera detaches and a warning is logged.

> [!IMPORTANT]
> Remodded took the camera's pitch from the entity's Z rotation and its roll from its X rotation. atrim uses the entity's real rotation. Entities that are only turned around Y look the same on both.

### Content files

atrim also reads these Remodded settings outside of scripts:

| Where | Setting | Meaning |
|---|---|---|
| `custom_story_settings.cfg` | `RemoddedStartMap` | The map a custom story starts at, used instead of `StartMap` (which a story made for Remodded may point at a "this needs Remodded" map). `RemoddedVersion` is only written to `hpl.log`. |
| `main_init.cfg` | `[RemoddedStartMap]` `File`, `Folder`, `Pos` | Same for full conversions, used instead of `[StartMap]` when all three are set. |
| Lamp entities | `ConnectionType` | How the lamp changes its `ConnectionLight`: `Add` (the default) adds the lamp's light, `Mul` multiplies the light by the lamp's `ConnectionLightAmount` and how lit the lamp is, so it goes dark when the lamp is out. |
| ManPig enemies | `Quadruped_Walk_ForwardSpeed`, `Quadruped_Run_ForwardSpeed`, `Quadruped_StoppedToWalkSpeed`, ... | Remodded's names for the quadruped speeds, read when the *A Machine for Pigs* names (`WalkQuadruped_ForwardSpeed`, ...) aren't set. |
| `game.cfg` | `MaxExamineSanity` | Read from `Player_Interaction`, where vanilla and Remodded have it, when `Insanity` doesn't set it. |

---

## Changed and fixed functions
 
These functions keep their vanilla signature, but behave differently or have been fixed:

| Function | What changed |
|---|---|
| `GiveSanityDamage` | Does nothing while `SetGlobalSanityDrainDisabled(true)` is on. |
| `SetSanityDrainDisabled` | Only affects darkness drain, as in vanilla (early atrim v1.4.6 builds also blocked enemy drain). |
| `ShowEnemyPlayerPosition` | Fixed: in vanilla, it always forced the enemy into Hunt, cancelling attacks and door breaking. Now it only switches to Hunt if the enemy isn't already hunting, attacking or breaking a door. |
| `AddPropForce`, `AddPropImpulse` | Now accept `*` wildcards in the name. |
| `PlaceEntityAtEntity` | Fixed: a missing target entity now aborts cleanly instead of being used anyway. |
| `InsanityEventIsActive` | Now actually returns a `bool` (vanilla registered it as `void`). |
| `AddEffectVoice` | Lines with equal priority are always queued. A line no longer cuts off the one before it. |
| `AddDiary` | Returns the number of the added entry (`int`), as in Amnesia: Remodded 2.0. |
| `SetLanternFlickerActive` | Affects the current lantern (see `SetCurrentLantern`), not always the vanilla one. |
| `StopPlayerSpawnPS` | Now fully resets the spawned particle effect. |
| `GetPlayerSpeed`, `GetPlayerYSpeed` | Use the engine's real logic step instead of a hard-coded 1/60. |
| `CheckPoint`, `CreateEntityAtArea`, `AddEnemyPatrolNode`, `AddEffectVoice` | Have new overloads (see above). The vanilla versions are unchanged. |
| `AddEnemyPatrolNode` | A route that is set while the enemy is chasing or searching is followed from its first node afterwards, instead of from the closest one. |
| Several functions | Use `string &in` instead of `string&` (e.g. `AttachPropToProp`, `FadeInSound`, `PreloadSound`, `GiveItemFromFile`). Existing scripts keep working. |

Kept on purpose, for compatibility with existing mods (vanilla bugs):
- `AddAttachedPropToProp` still uses *fRotZ* as the Z position, except with the *A Machine for Pigs* rules, where it uses the real Z position. Use `AttachPropToProp` instead.
- `StartEffectFlash` still uses *afFadeOut* for the fade in as well.

---

## Removed and no-op functions

| Function | Status |
|---|---|
| `StartDemoEnd()` | No-op, since the demo code is gone. Registered again even though nothing uses it anyway. |
| `FadeImageTrailTo` | No-op. The image trail was replaced by motion blur from the options menu. |
| `UnlockAchievement` | No-op. Steam/Console achievement code was removed in atrim v1.4.6. |
| `SetEnemyMoveType` | Registered but does nothing yet. |
| `SetManPigType` | Registered but does nothing yet. |
| `StopAnimationAndContinue` | Registered, but no enemy type handles it yet, so it has no effect. |

---

## Quick reference

All script functions added in atrim (✱ = written for atrim, the rest come from AMFP). All require atrim v1.4.6+ or newer.

| Category | Functions |
|---|---|
| Sanity | `SetGlobalSanityDrainDisabled`✱, `SetPlayerSanityDrainDisabled`✱ |
| Terror meter | `SetGlobalMuteTerrorSound`✱, `SetPlayerMuteTerrorSound`✱, `SetEnemyMuteTerrorSound`✱ |
| General | `CheckPoint` (limbo overload), `ReleasePlayerFromLimbo`, `SetFogType`✱, `SetFogDensity`✱, `SetFogHeight`✱ |
| Screen effects | `ShowScreenImage`, `HideScreenImageImmediately`, `HideScreenImageWithFade`, `AddEffectVoice` (priority overload), `AddEffectVoice2`–`AddEffectVoice7` |
| Player | `GetPlayerBodyPitch`✱, `GetPlayerBodyYaw`✱, `GetPlayerCameraPitch`✱, `GetPlayerCameraYaw`✱, `GetPlayerXSpeed`✱, `GetPlayerZSpeed`✱, `FadePlayerPitchTo`, `SetLanternFlickerActive` |
| Journal | `SetJournalDisabled`, `GetJournalDisabled` |
| Particles | `DestroyParticleSystemInstantly`, `SetParticleSystemActive` |
| Sound | `PlaySoundAtPosition` |
| Entities | `GetEntityActive`, `CreateEntityAtArea` (offset overload), `SetPhysicsAutoDisable` |
| Props | `PlayCurrentPropAnimation`, `PauseCurrentPropAnimation`, `StopPropAnimation`, `SetPropAnimationSpeed`, `SetPropAnimationPosition`, `AttachPropToBone`, `DetachPropFromBone`, `AttachAreaToProp` |
| Lamps | `FadeLampTo`, `SetLampCanBeLitByPlayer`, `SetLampFlickerActive`, `SetBoxLightGroundColor`✱ |
| Doors | `SetSwingDoorOpenAmount` |
| Buttons | `SetButtonCanBeSwitchedOn`, `SetButtonCanBeSwitchedOff` |
| Phones | `StartPhoneRinging`, `StopPhoneRinging`, `HangUpPhone` |
| Enemies | `GetEnemyState`, `GetEnemyPlayerDistance`, `GetPlayerCanSeeEnemy`, `SetEnemyBlind`, `SetEnemyDeaf`, `SetEnemyRunning`✱, `SetEnemyRoaming`✱, `SetEnemyActivationDistance`, `ForceEnemyWaitState`, `SendEnemyTimeOut`, `PlayEnemyAnimation`, `PlayScriptedAnimation`, `ChangeEnemyPose`, `AddEnemyPatrolNode` (loop overload), `SetEnemyMoveType`, `SetManPigType`, `StopAnimationAndContinue` |
| Script types | `Map_GetEntity`✱, `Map_GetEntityByID`✱, `Player_GetPosition`✱, `Player_GetFeetPosition`✱, `Player_GetCameraPosition`✱ |
| A Machine for Pigs | `SetPlayerInfection`, `AddPlayerInfection`, `GetPlayerInfection`, `GiveInfectionDamage`, `SetInfectionFauxMode`, `SetPlayerUsesDragFootsteps`, `AddHint`, `RemoveHint`, `RemoveAllHints` |
| Remodded | `GetEntityRotationX/Y/Z`, `SetEntityRotation`, `SetEntityRotationAndPosition`, `GetBonePosX/Y/Z`, `GetBoneRotX/Y/Z`, `GetCameraRotationX/Y/Z`, `fLerp`, `CheckEntityLineOfSight`, `CheckIfEnemyDetectsPlayer`, `GetLightLevelAtPos`, `GetLampLit`, `GetPropAwake`, `SetPropAwake`, `DeleteEntity`, `IsHardMode`, `GetHardmodeEnabled`, `SetPlayerGravity`, `ResetPlayerGravity`, `SetWorldGravity`, `ResetWorldGravity`, `RemoveNote`, `RemoveAllNotes`, `RemoveDiary`, `RemoveDiaries`, `RemoveAllDiaries`, `GetTinderboxes`, `SetTinderboxes`, `AddTinderboxes`, `RemoveTinderboxes`, `SetCurrentLantern`, `GetCurrentLantern`, `SetLantern`, `GetLantern`, `ForceSave`, `CreateRope`, `SetCurrentHands`, `GetCurrentHands`, `SetArm`, `GetArm`, `AttachPlayerCameraToEntity`, `DetachPlayerCamera`, `GiveItemStack`, `RemoveItemStack`, `SetLanternDisabledEx`, `SetLanternActiveWithCallback` |
