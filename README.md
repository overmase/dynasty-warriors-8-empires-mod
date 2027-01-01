# Dynasty Warriors 8 Empires Mod (dinput8.dll)

[日本語](README.ja.md) | **English** | [繁體中文](README.zh-TW.md)

An unofficial mod for **Dynasty Warriors 8 Empires** (Steam version). It works as a single `dinput8.dll` and is configured with `version.ini`. It fixes bugs in the original game and prevents crashes. You can also adjust battle balance, AI behavior and the on-screen layout. It also has an **auto battle** mode that hands your character to the AI.

#When you first play with this mod, we recommend playing once with the values in the downloaded `version.ini` left as they are.

#The author likes playing on high difficulty. This mod raises the overall quality of the game and makes it harder.

- Known bugs and things that will not be fixed

Because the HUD UI has been moved, some selection items at the start of Conquest Mode are slightly out of place, and the bonus values can overlap the weapon descriptions and make them hard to read. These come from the design changes and cause no problems in the game, so they will not be fixed.

Requests to change the game core are accepted only as suggestions and will not be added (they are added only when the author finds something inconvenient in their own play).

An unofficial mod for **Dynasty Warriors 8 Empires** (Steam version). It works as a single `dinput8.dll` and is configured with `version.ini`. It fixes bugs in the original game and prevents crashes. You can also adjust battle balance, AI behavior and the on-screen layout. It also has an **auto battle** mode that hands your character to the AI.

When you download this file, Windows may detect it as a virus, but this is a false positive. Please allow the file in Windows Defender. The mod is open source on GitHub and is made with non-malicious code.
The DLL uses a feature that only changes the game's memory, so some engines on online virus scanners may also report it as "Trojan…" or "malicious…".

> **Beta for the English / Chinese versions.** The Japanese version has been tested a lot, but the English and Traditional Chinese versions have only been tested a few times. Please send a report if you find a problem (see [Reporting problems](#reporting-problems)).

See [RELEASE_NOTES.md](RELEASE_NOTES.md) for the changes since the previous release.

## Supported versions

The DLL checks the build stamp of `Launch.exe` and picks the right addresses automatically. One `dinput8.dll` and one `version.ini` work for all three versions.

| Version | Launch.exe build stamp |
|---|---|
| Japanese 1.0.5.0 | `0x56CEA82C` |
| English | `0x56CE9E3F` |
| Traditional Chinese | `0x56CEAB10` |

With any other `Launch.exe`, the DLL changes nothing. It only writes `[停止]` (stopped) to `mod_log.txt`, and the game runs normally.

## Installation

1. Download `dinput8.dll` and `version.ini`. To use the added maps, also download `dynasty-warriors-8-empires-mod-maps.zip` (the map files, about 1.4 GB) from Releases and extract it.
2. Put `dinput8.dll` and `version.ini` in the game folder (where `Launch.exe` is).
   Example: `C:\Program Files (x86)\Steam\steamapps\common\Dynasty Warriors 8 - Empires\`
3. To use the added maps (see "Added maps and gauntlet" below), copy the extracted `data` folder over the game folder as it is (the `.bin` files go into `data\dlc\data\`; no original game files are overwritten).
4. To add Keiko and Tenshin to every weapon, also extract `dynasty-warriors-8-empires-mod-moveset.zip` from Releases (92 weapon motion files) and copy its `data` folder over the game folder (the files go to `data\moveset\`; `LINKDATA0.BIN` is not changed). The mod works without it.
5. To use the tools (`DW8E_BgmEdit.pyw` / `DW8E_EditBushouEditor.pyw`), put them in the game folder (see "Tools" below).
6. Start the game as usual.

**To update:** replace `dinput8.dll`. Either replace `version.ini` with the new one, or add the new sections to your own ini (keys you don't write keep the vanilla behavior).

**To uninstall:** delete `dinput8.dll` (you can delete `version.ini` too). If you made edit officers with opposite-gender parts or extended body steps, fix or delete them with the officer editor first (they crash without the mod).

Do not use Cheat Engine scripts that change the same places at the same time. If the DLL finds a place that was already changed by something else, it skips that feature and writes `[中止]` (skipped) to the log.

## Features

Every feature can be turned on or off, or adjusted, in `version.ini` (the comments are written in Japanese and English).

### Bug fixes and crash guards

| Section | What it does |
|---|---|
| `[Mod]` StealPatch | Fixes allied officers not appearing on the battlefield when there are not enough slots |
| `[Mod]` UniqueModelBoxes | Raises how many edit / unique officers can show their own model at the same time (vanilla 6 → 14) |
| `[Mod]` LoadTableGuard | Prevents the crash when the officer load table (90 entries) becomes full |
| `[Mod]` CrashGuard… | Guards against crashes caused by bugs in the original game (including broken officer motion command data) |
| `[Mod]` RandomSeed | Fixes the game's random numbers being the same sequence every launch (Free Mode random officers etc. were always the same) |
| `[Mod]` UniqueSwapMargin / UniqueNearRange | When unique models are swapped, officers near the player are shown first (keep `LoadTableSize` at 90) |

### Soldiers and escorts

| Section | What it does |
|---|---|
| `[Mod]` AllyStrayZako / AllyEscort / EnemyEscort / EnemyLinkedZakoLevel | Turns allied stray soldiers and officers' escort squads on or off, and reduces the soldiers attached to enemy escorts |
| `[Mod]` EnemyEscortRewrite / BaseEscortRewrite / RoamingEscortRewrite | Changes the unit type of enemy escort squads (officers / base captains / roaming captains) |
| `[EnemyPower]` | Damage multiplier for enemy base captains, roaming captains and soldiers (officers are not affected) |
| `[Reinforce]` / `[ReinforceConquest]` | When reinforcements arrive and the interval between them (Free Mode / Conquest separately). In Free Mode, empty reinforcement slots can be filled with random officers (`AllyFill` / `EnemyFill`) |
| `[Mod]` EnemyOfficerEscortSize / EnemyBaseEscortSize / EnemyRoamingEscortSize | Multiplier for the number of regular escort soldiers of enemies (`EscortSizeLimit` caps the battlefield total). Only 150 bodies in total can be on the battlefield, so **raising these above 1 is not recommended** |

### Battle balance and stats

| Section | What it does |
|---|---|
| `[HpScale]` | HP multiplier per TypeID (less damage taken / a longer gauge) |
| `[Affinity]` | Weakens the slow-motion at a weapon affinity disadvantage, removes the counter window, and makes enemies flinch even at a disadvantage (`FlinchAtDisadvantage`) |
| `[Status]` | Max value of the officer info screen gauges (`GaugeMax`), stat cap (`StatMax`, up to 30000), stat rank (`StatRank`, a range like `1-6` also works). `StatRankDefense=0` keeps defense from rising |
| `[Stratagem]` | Stratagem cooldown (player / allied AI / enemy), AI wait time and point recovery, effect duration, area that affects allies, max value of your stratagem gauge |
| `[StratagemOverride]` | Cooldown and duration multipliers for each stratagem type (the number and name of every stratagem are listed in the ini) |
| `[WeaponAffinity]` | Attack bonus for each weapon aptitude (★) (vanilla 2 / 5 / 7 / 10). Can be applied to the player only |
| `[StratagemParam]` / `[StratagemInfo]` / `[StratagemShotParam]` | Directly edits stratagem definition values (effect type, duration, strength, cost, cooldown, AI use chance, number of units retreating from large-scale stratagems, whether allies are affected, etc.; advanced). The original values are written to `DW8E_StratagemParam_Default.txt` |
| `[StratagemAI]` | Unlocks the unused stratagems "Bond" and "Focused Fire" (`Unlock`), number of bases taken by Base Raid / Base Seize (`BaseRaidCount` / `BaseSeizeCount`), number of officers summoned (`SummonCount`). Ally-range stratagems can skip the user's own unit (`AlliesOnly`) |
| `[Rescue]` | Getting near an allied officer with low HP heals them ("Rescued ○○") |
| `[Mod]` OfficerDamageToUnique / Generic / Edit | Multiplier for damage an officer takes from AI officers, by the victim's kind. Testing showed unique officers took half the damage edit officers took |
| `[Chaos]` | When a battle starts, randomizes your two weapons from all types (`RandomWeapon`, strength via `RandomWeaponTier`) |
| `[OfficerMorale]` / `[OfficerPower]` | Morale at the start of a battle (0-4) and the off-screen strength multiplier, per officer (Owner number `ID…`) or per TypeID (`T…`). `2-4` gives a random value per battle |
| `[Move]` | Running speed multipliers (player / allies / enemies) |
| `[HpScale]` Side | Apply rows only to allies or enemies (`Side=ally` / `enemy` / `all`) |

### AI and the battlefield

| Section | What it does |
|---|---|
| `[AI]` | AI level (allies / enemies separately), air recovery chance, and chances of an aerial Musou / charge attack / attack / jump after an air recovery or while being juggled. Escape with recovery / aerial Musou after being juggled too long (`AirEscape...`, also after big blow-aways) |
| `[AITarget]` | Officer AI targets nearby enemy officers, drops unreachable targets, and enemy AI focuses less on the player |
| `[BaseCapture]` | How fast AI officers reduce base durability off-screen (allies / enemies separately) |
| `[OffscreenMarch]` | March speed of off-screen officers (allies / enemies separately), and speed when returning to defend the main camp |
| `[MainCamp]` | When enemy officers come near a main camp, that army's officers defend it (allies / enemies separately). They can also avoid being held up on the way back |
| `[AutoBattle]` | **Auto battle.** F8 = on / F10 = off (a pad button combination also works). The AI marches, captures bases, defends the main camp, attacks, guards and uses Musou. You can take less damage while it is on |
| `[AutoBattle]` DamageScale | Damage multiplier dealt by the player during auto battle |
| `[AI]` Aggressive… / CloseIdle… / …GuardHoldMs / ReactGuard… / ReactAfter… | Aggressive AI that skips "wait and see", actions when pressed up close, delay before releasing guard, guarding against the opponent's attacks and what to do after |
| `[AI]` AffinitySwitchAlly / AffinitySwitchEnemy / AISwitch | Allied / enemy officers also switch weapons by affinity. The cooldown and the delay before switching can be ranges such as `10000-25000` so that officers don't all switch at the same moment. Stop the AI's switch attack or replace it with another motion (experimental) |
| `[AITarget]` SkipDeadTarget / EscortNearRange | Don't keep targeting fallen opponents. Officers taken along with an escort request target nearby enemy officers |
| `[ADSC]` | Damage dealt by the AI, per attacker TypeID (can be separate "to player, to officers, to soldiers and captains"). For when AI-vs-AI attacks are too weak, e.g. a Musou can't defeat a base captain |
| `[AI]` LargeStratagemIgnoreSituation... / StratagemBaseNeed... / LargeStratagemAfterSec / LargeStratagemIntervalSec | Removes the "battle situation" condition of large-scale stratagems (when the enemy uses only the same one or none), multiplier for the bases needed, when the AI starts using them and how often it considers them |
| `[Mod]` MusouOnly1 / BlockMusouConds | Everyone (or only the AI / only the player) can use only Musou 1 |
| `[AutoBattle]` UseStratagem / AffinitySwitch / UnstuckAttack | Uses stratagems during auto battle, switches weapons with R1 by affinity, also uses normal attacks when stuck |
| `[MainCamp]` OnlyWhenReachable | Don't go back to defend the main camp when the bases don't connect to it |
| `[Situation]` | Redoes the start-of-battle base split by troop ratio (`TroopRatio`, e.g. heavy-disadvantage battles) |
| `[Base]` / `[BaseUpgrade]` / `[BaseEffect]` | Random base types and levels, main / sub camp levels, base durability multiplier, base upgrade costs, effect values of attack / defense / supply bases. Move a main camp to another base (`MainCampMove`) |
| `[StageRule]` | Per-battlefield rules: no main camp defense (`NoCampDefend`), officers keep attacking the nearest enemy officer (`Assault`), respawn time (`Respawn<number>`) |
| `[AICombo]` | AI officers branch from normal combos into charge attacks, dash attacks (Mueikyaku), EX attacks, Musou and Awakening (chances per combo step `Step1`-`Step6`). Tenshin while being hit (`TenshinPct`). Never used on the player |
| `[BaseCapture]` InBaseKill | Killing soldiers inside an enemy base lowers its durability more with more allied officers in the same base |
| `[ADSC]` AllyDifficulty / SoldierPersons | Extra multiplier per difficulty for allied AI damage. Treat bandits in request battles etc. as soldiers |
| `[AiWeapon]` | AI officers' weapons follow their Lv (Free Mode invasion / defense; the player is not changed) |

### Controls and targeting

| Section | What it does |
|---|---|
| `[Target]` LockButton | **Click a stick** to target the nearest enemy officer, click again to release (`1` = right stick click R3, `2` = left stick click L3, XInput pad) |
| `[Target]` SwitchInput | While a target is locked, hold guard (L1) and flick a stick down to switch to the next opponent (`1` = left stick, `2` = right stick) |
| `[Target]` FaceTarget / FaceTargetAI / LockCamera | Keep facing the target (only while guarding / always / only while attacking or guarding). Enemy and allied AI also face their opponent. Turn the camera toward the target and look up at a launched target (`LockCamera`). No facing correction when the opponent is almost on top of you (`FaceMinDistance`, stops spinning in place) |
| `[Target]` DoubleTapGuard | The older control: double-tap guard (L1) to target. It is now `0` (off) because repeated air recoveries released the target |

### Items and weapons

| Section | What it does |
|---|---|
| `[Drop]` | Soldiers drop items in Conquest Mode battles too (`ConquestDrop`), drop chance (`DropChance`), every squad member rolls (`AllMembers`). Chance that officers drop weapons (generic `WeaponDropChance` / unique `UniqueWeaponDropChance`), weapon drops in Conquest too (`ConquestWeapon`), drops with any finishing blow (`WeaponDropAnyKill`) |
| `[BonusItem]` | Bonus item values: True Phoenix Wing / True White Tiger Fang / True Black Tortoise Shell, Bu Guang sword, Fish Scale Armor and Gan Jiang |
| `[Item]` | Up to 4 Musou bars (`MusouBarMax`, experimental). Air recovery with L1 at any time with the Wind Pearl (`UkemiAnytime`). Adds Wind Pearl recovery to hit actions that have none (big blow-aways and launches) (`UkemiAddActions`) |
| `[ItemParam]` | Directly edits the effect values of equipment items and bonus items (advanced) |
| `[PickupItem]` | Healing of pickup items (random ranges too), item drop weights of named / nameless enemies, buff item seconds |
| `[ItemEquip]` | Equip items automatically on the preparation screen. Carry the previous officer's items over (`Carry`) |
| `[Chaos]` FixedWeapon | Your weapon becomes a fixed rank of your favorite weapon type (`…Raid` for the Gauntlet) |
| `[Conquest]` RestoreStratagems | Put back stratagems removed by request battles after the battle |

### Screen

| Section | What it does |
|---|---|
| `[Message]` | Position of the center banner ("Advance on the enemy main camp…" etc.) and the dialogue window on the left |
| `[Map]` | Adds a "hidden" step to the map toggle; position and size of the local map |
| `[AllyHP]` | Shows allied officers' names and HP at the left edge of the screen (F9 toggles it). Can also show your main camp durability on the top line (`ShowCamp`) |
| `[Hud]` | Moves HUD parts (your gauge, order panel, K.O. COUNT, map, battle situation gauge, combo counter, enemy officer gauge, base durability box). Shows the remaining time of power-ups (items and stratagems) at the bottom of the screen (`BuffTime`). Shows the number of Musou bars and HP as text (`PlayerInfo`, F9). Lets your HP gauge and the enemy officer's HP gauge grow beyond 1000 max HP (`HpBar…` / `TargetBar…`) |
| `[Hud]` EnemyStratagemCountOffset | Moves the countdown number of the enemy large-scale stratagem |
| `[Camera]` | Camera distance and angle (FOV) for normal and guard |
| `[Camera]` WallCollision | Turns off camera collision with walls and placed objects (the camera no longer stops near walls) |
| `[Hud]` TargetHP / TargetLevel / PlayerInfoLevel | Shows the targeted enemy officer's HP numbers and level, and your own level |
| `[Text]` | Replaces game text by id (stratagem names, descriptions, etc.; the stratagem slot on the battlefield does not change yet) |
| `[RawValue]` | Experimental values (advanced) |
| `[Hud]` TargetOwner / `[AllyHP]` ShowOwner | Show the target's Owner, TypeID and morale, and the Owner next to names in the ally list (to find numbers for `[OfficerMorale]` / `[OfficerPower]`) |
| `[Hud]` NoticeY / NoticeFontSize | Position and font size of the notices at the top (restored stratagems, rescue etc.) |
| `[Camera]` PitchReturn / AirFollow / DownPullBack | Keep the vertical angle you set with the right stick, look down while launched into the air, move the camera away the more it looks down |

### Battlefield environment and graphics

| Section | What it does |
|---|---|
| `[Weather]` | During battle, the weather (sunny, rain, snow, strong wind, storm, blizzard) and day / night change over time. You can set the interval (minutes) and how often each weather appears |
| `[Display]` | Depth of field (blur) strength or off (`DepthOfField`, F11 toggles with vanilla), anisotropic filtering (`Anisotropy`) |
| `[Frame]` | Writes frame-time stats (average, max, late frames) to `mod_status.txt` (`Stats`), finer frame wait (`PreciseWait`) |

### Conquest Mode

| Section | What it does |
|---|---|
| `[Conquest]` ExpBattle / ExpCommand / ExpMission | Experience multipliers for returning from battle, commands (training etc.) and in-battle missions. Can also be randomized (`…Random`) |
| `[Conquest]` Max… / EnemyMax… | Caps for supplies, troops and gold (your country / other countries) |
| `[Conquest]` Command… / Request… / Income… / EnemyIncome… | Multipliers and random spread for supplies, troops and gold from commands, officer request rewards and monthly income |
| `[Conquest]` ExecuteChance | Chance that an AI ruler executes a captured officer (the rest are released) |
| `[Conquest]` DeathTroops / DeathChance | Officers defeated with fewer troops than `DeathTroops` die with `DeathChance` % (the re-sortie rule is not changed) |
| `[CommandCost]` / `[CommandSuccess]` | Cost (supplies, troops, gold) and success chance of each command (including diplomacy). `CommandLog=1` writes each command's number to `mod_log.txt` |
| `[Conquest]` InvasionChance / InvasionChanceMul | Chance per month that an AI country plans an invasion (fixed %, or a multiplier on the vanilla chance) |
| `[Conquest]` TerritoryDamageMin/Max / EnemyTerritoryDamageMin/Max | Random multiplier on the territory damage added by raids and invasions (your territories / other countries' territories) |
| `[Conquest]` FixSortieDamage | Fixes the official bug where attacking a damaged territory also reduced the **attacker's** sortie slots |
| `[Conquest]` AllianceMonths / AllianceMonthsMax | Alliance length in months, fixed or random (e.g. 6–12) |
| `[Conquest]` HideDamageForecast | Hides the "damage forecast" in the territory info (for when territory damage is randomized) |
| `[Conquest]` AllyGrowth / EnemyGrowth | Merit growth multiplier for officers other than you (your country / other countries and free officers) |
| `[Conquest]` FatigueAdd / FatigueMul / FatigueStat / FatigueStat2 | Fatigue added when returning from battle, and the stat % lowered by fatigue |
| `[Conquest]` StageMap | Replaces the battlefield of a conquest region. Write several candidates like `7:29|144|151@50` to pick one of them; the number after `@` is the chance (%) of replacing. Added maps can be used too |
| `[Conquest]` SameSexMarriage | Confession and marriage regardless of gender |
| `[Conquest]` FamilyExtra / FamilySpouseMax / FamilySwornMax / FamilyMark | Confession and sworn-sibling requests keep coming after the spouse / sworn-sibling slots are full (the mod remembers the extra family per save, and they follow you when you leave a force etc.). Limits and a mark before family names |
| `[Conquest]` CompanionLvFix | Officers who follow you after a betrayal etc. joined at Lv 1; this gives them the player's level |
| `[AutoSave]` | Quick-saves automatically when the month changes (also after returning from battle) and keeps timestamped backups in `Savedata\ModAutoSave`. `BlockSoftReset` blocks the soft reset (Space + Delete / Start + Select) only in Conquest Mode, or always |
| `[ConquestParam]` | Directly edits the conquest fixed-value table (advanced) |
| `[Conquest]` StageMapTypes | Battle types replaced by `StageMap` (default = all except request battles) |

### Free Mode

| Section | What it does |
|---|---|
| `[FreeMode]` Random… | Whether unique / generic / edit officers are included in the random sortie officers |
| `[FreeMode]` RequestOfficer | Replaces the fixed "brigade leader" of request battles with another officer (experimental) |
| `[FreeMode]` ExtraStages / StageMap / StageName… | Adds the previous game's Xu Chang (escort), Luoyang (assassination) and the added maps to the battlefield list, replaces a region's battlefield, and sets the names in the list |
| `[FreeMode]` RandomStage | Also include the added battlefields in the random setting |
| `[FreeLevel]` | Lv choices of the preparation screen (6 values) and the Lv of "Random" (e.g. `55-99`; the screen shows "Random 55~99") |
| `[Raid]` NoStratagems / KillHeal / Items | Stratagems banned in the Gauntlet, full heal on defeating an enemy officer, items for the Gauntlet |

### Weapon moves

| Section | What it does |
|---|---|
| `[Moveset]` Replace | **Keiko and Tenshin for every weapon** (needs the moveset zip from Releases). Keiko uses the Katana / Staff / Bow / Twin Rods motion by weapon class, Tenshin uses the Dragon Spear motion. Includes the new weapons of this game and the weapons whose main weapon changed from DW8 |
| `[Action]` DashCancel / DashCancelAI / AiLandAttack | Weapons without Mueikyaku do their dash attack with □ during a charge attack (and on landing from an air charge). For AI officers too. Chance that the AI presses □ on landing |
| `[Action]` DashMotionByWeapon | Change the destination of □ during a charge per weapon type (e.g. `53:952,65:1038`) |
| `[Action]` Tenshin | Also fixes the vanilla bug where defeated officers keep using Tenshin and never disappear |

### Edit Mode

| Section | What it does |
|---|---|
| `[Edit]` BlockUpload | **Blocks uploading edit data (officers, armies, scenarios) while the mod is installed** (default 1), so players without the mod don't download officers that crash or break their game. Downloading works |
| `[Edit]` CrossGender / CrossArmor | Add opposite-gender items to the part lists (hair, accessories, contour, eyes, nose, mouth) and the armor lists. Don't mix genders; match all face parts to one gender |
| `[Body]` | Extend the steps of the body sliders (head, build, height, arms, waist, chest) |
| `[Edit]` Warning | Show the warning below when entering the edit screen |

**Warning:** officers saved with opposite-gender parts or extended body steps crash the game when loaded without the mod (they can't be deleted without it). Fix or delete them with the officer editor before removing the mod. These three (`CrossGender` / `CrossArmor` / `[Body]`) are off in the included ini.

### BGM

| Section | What it does |
|---|---|
| `[BgmTable]` | Override the BGM table (add or replace songs; battle / strategy / both / hidden). Names are `[Text]` 18579 + song. **Don't use songs 617-646; they are the game's movie songs** (use 647-699 for new songs) |
| `[BgmRandom]` | When a screen song plays (menu, Edit Mode, strategy etc.), play one of the candidates instead. Next song with a key (`NextKey`) |
| `[StageRule]` Bgmnumber | Song played on that battlefield when the BGM choice is "Default" |

### Added maps and gauntlet

| Section | What it does |
|---|---|
| `[FreeMode]` MapPort | Play 23 maps from Dynasty Warriors 8 Xtreme Legends and others as battlefields 143-165 (needs the files in `data\dlc\data`). Names are set with `StageName143` etc. |
| `[Raid]` | **Gauntlet**: turns the raid "一蓮托生" in the Free Mode raid list into a gauntlet on battlefield 165. Enemy officers come one at a time and get stronger after each defeat. Time limit (`TimeLimit`), number of officers (`Count`), bonus points. Officers on the field always target the player (`ChasePlayer`), `StatRankStepDefense=0` keeps defense from rising |
| `[StageRule]` | On the narrow map (164) officers keep attacking instead of going back to their camp, respawn time etc. (see "AI and the battlefield") |
| `[Sound]` UnlockBgm / `[BgmTable]` | Songs that have data but cannot be chosen become selectable for battles and Conquest. `[BgmTable]` rewrites the song table (advanced; when you provide your own `RES\B00ddd.bin`) |

The included `version.ini` is the settings the author actually plays with (many features are on; the author's personal BGM and song names, and the edit features that can make officers crash without the mod, are removed). Set a value back to the vanilla value written in its comment to return that part to normal.

**Not working yet:** `[Display]` `Width` / `Height`, the investigation keys in `[Debug]` (except `DumpText` / `DemoSeconds` / `WatchResetKey`; this includes `OnlineJoinTest` / `OnlineHostTest`), `[StratagemAI]` `Use` (on hold), `[Camera]` `TerrainCollision`, `[EnemyPower]` `…Difficulty` / `…AiRow`, and `[Mod]` `LoadTableSize` above 90 (it crashes). The ini also marks them with "These don't work now". Please don't change these values.

## Tools

Both run with Python 3 (with tkinter). Put them in the game folder and double-click. The UI is Japanese / English / Traditional Chinese, chosen automatically from the game version (change it with "Language" in the menu at the top).

### DW8E_BgmEdit.pyw (BGM tool)

Edits `[BgmTable]` / `[Text]` / `[BgmRandom]` / `[StageRule]` of `version.ini` on screen. **How to add a song from an ogg file:**

1. Choose a free slot in the list (**647-699 recommended**. 617-646 are hidden movie songs of the game; using them makes two songs play in movies).
2. "Make from ogg…" and choose an Ogg Vorbis file (48000Hz recommended; convert mp3 / flac etc. to Ogg Vorbis first with e.g. fre:ac). `RES\B00ddd.bin` is created and set as the file of the slot. You can set the loop start in seconds (0 = from the start, -1 = no loop).
3. Choose the category (tab of the BGM choice), the list (battle / strategy / both / hidden), the name and the description, then "Set to this slot".
4. "Save (version.ini)". Restart the game and the song appears in the BGM choice.

Names go to `[Text]` when the UI is Japanese, `[Text_EN]` for English and `[Text_CN]` for Traditional Chinese. The first save keeps `version.ini.bgm.bak`. Per-battlefield songs, the menu BGM random and the tab names can also be set with this tool.

### DW8E_EditBushouEditor.pyw (officer editor v1.13)

Changes the type, lifestyle, stratagems and stats of officers in saves (`SystemSave.dat` / `EditScenarioSaveNN.dat` / `QuickSave.dat` / `EmpireSaveNN.dat`), also randomly. The list has an Owner column (the numbers for `[OfficerMorale]` / `[OfficerPower]`).

- "Values extended by the mod": finds officers with mod values (body steps, opposite-gender parts and armor) by the `[mod]` mark, and returns them to the game's range or deletes them from SystemSave. **Use it before removing the mod.**
- Save with the game closed. The original file is kept as `name.bak_date`.
- Stratagem, lifestyle and type names stay in Japanese (change them in `DW8E_EditNames.txt`). It was checked with Japanese saves.

## Log files

The DLL writes these files to the game folder (they are written in Japanese).

| File | Contents |
|---|---|
| `mod_log.txt` | Startup log. `[OK] … を入れました` = feature enabled, `[中止]` = could not be enabled, `[設定で無効]` = turned off in the ini, `[エラー]` = invalid value in the ini |
| `mod_status.txt` | Counters for each feature (updated every 30 seconds) |
| `mod_crash.txt` | Written only when the game crashes inside `Launch.exe` |

The second line of `mod_log.txt` should say `英語版 として動きます` (running as the English version) or `中国語版 として動きます` (running as the Chinese version).

## Reporting problems

Please open an Issue and attach:

- Your game version (Japanese / English / Traditional Chinese)
- `mod_log.txt`, `mod_status.txt` (and `mod_crash.txt` if it exists)
- The `version.ini` you used
- What was happening when the problem occurred (mode, map, how long after the battle started, etc.)

## Notes

- This is an unofficial fan mod. It is not affiliated with KOEI TECMO GAMES.
- It changes only the game's memory while the game is running. It does not change `Launch.exe` or the game data files.
- Use it at your own risk. Backing up your save data before using it is recommended.
- `[AutoSave]` uses the game's own quick save. It overwrites `QuickSave.dat`, but does not touch your normal save slots.
- To stop resetting right after a failed command or a fallen officer, use `BlockSoftReset=1` (blocks the soft reset only in Conquest Mode) together with `[AutoSave]`.

## Credits

- **overmase** (main) (https://steamcommunity.com/profiles/76561198400651705)
- **もりね** (Morine)
- **絶対助けるマン** (Zettai Tasukeru Man)

## License

[MIT License](LICENSE)
