# Dynasty Warriors 8 Empires Mod (dinput8.dll)

[日本語](README.ja.md) | **English** | [繁體中文](README.zh-TW.md)

An unofficial mod for **Dynasty Warriors 8 Empires** (Steam version). It works as a single `dinput8.dll` and is configured with `version.ini`. It fixes bugs in the original game and prevents crashes. You can also adjust battle balance, AI behavior and the on-screen layout. It also has an **auto battle** mode that hands your character to the AI.

#When you first play with this mod, we recommend playing once with the values in the downloaded `version.ini` left as they are.

#The author likes playing on high difficulty. This mod raises the overall quality of the game and makes it harder.

- Known bugs and things that will not be fixed

Because the HUD UI has been moved, some selection items at the start of Conquest Mode are slightly out of place, and the bonus values can overlap the weapon descriptions and make them hard to read. These come from the design changes and cause no problems in the game, so they will not be fixed.

Values edited with 357E Editor cannot be reverted or edited again. Please edit these yourself before making a request.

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

1. Download `dinput8.dll` and `version.ini`.
2. Put both files in the game folder (where `Launch.exe` is).
   Example: `C:\Program Files (x86)\Steam\steamapps\common\Dynasty Warriors 8 - Empires\`
3. Start the game as usual.

**To update:** replace `dinput8.dll`. Either replace `version.ini` with the new one, or add the new sections to your own ini (keys you don't write keep the vanilla behavior).

**To uninstall:** delete `dinput8.dll` (you can delete `version.ini` too).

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

### Soldiers and escorts

| Section | What it does |
|---|---|
| `[Mod]` AllyStrayZako / AllyEscort / EnemyEscort / EnemyLinkedZakoLevel | Turns allied stray soldiers and officers' escort squads on or off, and reduces the soldiers attached to enemy escorts |
| `[Mod]` EnemyEscortRewrite / BaseEscortRewrite / RoamingEscortRewrite | Changes the unit type of enemy escort squads (officers / base captains / roaming captains) |
| `[EnemyPower]` | Damage multiplier for enemy base captains, roaming captains and soldiers (officers are not affected) |
| `[Mod]` EnemyOfficerEscortSize / EnemyBaseEscortSize / EnemyRoamingEscortSize | Multiplier for the number of regular escort soldiers of enemies (`EscortSizeLimit` caps the battlefield total). Only 150 bodies in total can be on the battlefield, so **raising these above 1 is not recommended** |

### Battle balance and stats

| Section | What it does |
|---|---|
| `[HpScale]` | HP multiplier per TypeID (less damage taken / a longer gauge) |
| `[Affinity]` | Weakens the slow-motion at a weapon affinity disadvantage, removes the counter window, and makes enemies flinch even at a disadvantage (`FlinchAtDisadvantage`) |
| `[Status]` | Max value of the officer info screen gauges (`GaugeMax`), stat cap (`StatMax`, up to 30000), stat rank (`StatRank`, a range like `1-6` also works) |
| `[Stratagem]` | Stratagem cooldown (player / allied AI / enemy), AI wait time and point recovery, effect duration, area that affects allies, max value of your stratagem gauge |
| `[StratagemOverride]` | Cooldown and duration multipliers for each stratagem type (the number and name of every stratagem are listed in the ini) |
| `[WeaponAffinity]` | Attack bonus for each weapon aptitude (★) (vanilla 2 / 5 / 7 / 10). Can be applied to the player only |
| `[StratagemParam]` / `[StratagemInfo]` / `[StratagemShotParam]` | Directly edits stratagem definition values (effect type, duration, strength, cost, cooldown, AI use chance, number of units retreating from large-scale stratagems, whether allies are affected, etc.; advanced). The original values are written to `DW8E_StratagemParam_Default.txt` |
| `[StratagemAI]` | Unlocks the unused stratagems "Bond" and "Focused Fire" (`Unlock`), number of bases taken by Base Raid / Base Seize (`BaseRaidCount` / `BaseSeizeCount`), number of officers summoned (`SummonCount`) |
| `[Rescue]` | Getting near an allied officer with low HP heals them ("Rescued ○○") |
| `[Chaos]` | When a battle starts, randomizes your two weapons from all types (`RandomWeapon`, strength via `RandomWeaponTier`) |

### AI and the battlefield

| Section | What it does |
|---|---|
| `[AI]` | AI level (allies / enemies separately), air recovery chance, and chances of an aerial Musou / charge attack / attack / jump after an air recovery or while being juggled |
| `[AITarget]` | Officer AI targets nearby enemy officers, drops unreachable targets, and enemy AI focuses less on the player |
| `[BaseCapture]` | How fast AI officers reduce base durability off-screen (allies / enemies separately) |
| `[OffscreenMarch]` | March speed of off-screen officers (allies / enemies separately), and speed when returning to defend the main camp |
| `[MainCamp]` | When enemy officers come near a main camp, that army's officers defend it (allies / enemies separately). They can also avoid being held up on the way back |
| `[AutoBattle]` | **Auto battle.** F8 = on / F10 = off (a pad button combination also works). The AI marches, captures bases, defends the main camp, attacks, guards and uses Musou. You can take less damage while it is on |
| `[AI]` Aggressive… / CloseIdle… / …GuardHoldMs / ReactGuard… / ReactAfter… | Aggressive AI that skips "wait and see", actions when pressed up close, delay before releasing guard, guarding against the opponent's attacks and what to do after |
| `[AI]` AffinitySwitchAlly / AffinitySwitchEnemy / AISwitch | Allied / enemy officers also switch weapons by affinity (with a cooldown). Stops the AI's switch attack or replaces it with another move (experimental) |
| `[AITarget]` SkipDeadTarget / EscortNearRange | Don't keep targeting fallen opponents. Officers taken along with an escort request target nearby enemy officers |
| `[AutoBattle]` UseStratagem / AffinitySwitch / UnstuckAttack | Uses stratagems during auto battle, switches weapons with R1 by affinity, also uses normal attacks when stuck |
| `[MainCamp]` OnlyWhenReachable | Don't go back to defend the main camp when the bases don't connect to it |
| `[Situation]` | Redoes the start-of-battle base split by troop ratio (`TroopRatio`, e.g. heavy-disadvantage battles) |
| `[Base]` / `[BaseUpgrade]` / `[BaseEffect]` | Random base types and levels, main / sub camp levels, base durability multiplier, base upgrade costs, effect values of attack / defense / supply bases |

### Controls and targeting

| Section | What it does |
|---|---|
| `[Target]` | Quickly double-tap guard (L1) to target the nearest enemy officer, double-tap again to release. Keep facing the target (`FaceTarget`: only while guarding / always). Enemy and allied AI also face their opponent while guarding (`FaceTargetAI`) |

### Items and weapons

| Section | What it does |
|---|---|
| `[Drop]` | Soldiers drop items in Conquest Mode battles too (`ConquestDrop`), drop chance (`DropChance`), every squad member rolls (`AllMembers`) |
| `[BonusItem]` | Bonus item values: True Phoenix Wing / True White Tiger Fang / True Black Tortoise Shell, Bu Guang sword, Fish Scale Armor and Gan Jiang |
| `[Item]` | Up to 4 Musou bars (`MusouBarMax`, experimental). Air recovery with L1 at any time with the Wind Pearl (`UkemiAnytime`) |
| `[ItemParam]` | Directly edits the effect values of equipment items and bonus items (advanced) |

### Screen

| Section | What it does |
|---|---|
| `[Message]` | Position of the center banner ("Advance on the enemy main camp…" etc.) and the dialogue window on the left |
| `[Map]` | Adds a "hidden" step to the map toggle; position and size of the local map |
| `[AllyHP]` | Shows allied officers' names and HP at the left edge of the screen (F9 toggles it). Can also show your main camp durability on the top line (`ShowCamp`) |
| `[Hud]` | Moves HUD parts (your gauge, order panel, K.O. COUNT, map, battle situation gauge, combo counter, enemy officer gauge, base durability box). Shows the remaining time of power-ups (items and stratagems) at the bottom of the screen (`BuffTime`). Shows the number of Musou bars and HP as text (`PlayerInfo`, F9). Lets your HP gauge and the enemy officer's HP gauge grow beyond 1000 max HP (`HpBar…` / `TargetBar…`) |
| `[Camera]` | Camera distance and angle (FOV) for normal and guard |
| `[Camera]` WallCollision | Turns off camera collision with walls and placed objects (the camera no longer stops near walls) |
| `[Hud]` TargetHP / TargetLevel / PlayerInfoLevel | Shows the targeted enemy officer's HP numbers and level, and your own level |
| `[Text]` | Replaces game text by id (stratagem names, descriptions, etc.; the stratagem slot on the battlefield does not change yet) |
| `[RawValue]` | Experimental values (advanced) |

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
| `[Conquest]` StageMap | Replaces the battlefield of a conquest region |
| `[AutoSave]` | Quick-saves automatically when the month changes (also after returning from battle) and keeps timestamped backups in `Savedata\ModAutoSave`. `BlockSoftReset` blocks the soft reset (Space + Delete / Start + Select) only in Conquest Mode, or always |
| `[ConquestParam]` | Directly edits the conquest fixed-value table (advanced) |

### Free Mode

| Section | What it does |
|---|---|
| `[FreeMode]` Random… | Whether unique / generic / edit officers are included in the random sortie officers |
| `[FreeMode]` RequestOfficer | Replaces the fixed "brigade leader" of request battles with another officer (experimental) |
| `[FreeMode]` ExtraStages / StageMap / StageName… | Adds maps such as the previous game's Xu Chang (escort) and Luoyang (assassination) to the stage list, replaces region battlefields, list names |

The included `version.ini` is the settings the author actually plays with (many features are on). Set a value back to the vanilla value written in its comment to return that part to normal.

**Not working yet:** `[Drop]` `WeaponDropChance`, `[Display]` `Width` / `Height`, the investigation keys in `[Debug]` (except `DumpText` / `DemoSeconds` / `WatchResetKey`), `[StratagemAI]` `Use` (on hold), `[Camera]` `TerrainCollision`, and `[EnemyPower]` `…Difficulty` / `…AiRow`. The ini also marks them with "These don't work now". Please don't change these values.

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
