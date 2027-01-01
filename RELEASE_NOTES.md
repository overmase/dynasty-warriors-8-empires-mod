# What's new — v7 2027-01-01 (507)

Changes since the previous public build **v6 2026-12-12 (390)**. Older changes are listed further down under "Changes in earlier builds".

> **About the included `version.ini`:** it is again the settings the author actually plays with (the author's personal BGM and song names are removed). To try something closer to the vanilla game, set the items back to the "vanilla" values written in their descriptions.

> **English and Traditional Chinese versions:** the new features were checked on the Japanese version. They are supported on the English and Chinese versions automatically, but not tested there yet. Please report anything that doesn't work or crashes.

## New files to install

- Besides `dinput8.dll` and `version.ini`, Releases has **`dynasty-warriors-8-empires-mod-moveset.zip`** (92 weapon motion files, about 100MB extracted). Extract it and copy its `data` folder over the game folder (the files go to `data\moveset\`. Game files such as `LINKDATA0.BIN` are not changed).
  - The mod works without it. Only "Keiko and Tenshin for every weapon" below is unavailable then.
  - These files are made from the game data after the fixes of 357EEditor.
- Two tools are included (see "Tools" below). They need Python 3.

## Weapon moves `[Moveset]` / `[Action]`

- **Keiko (light step) and Tenshin for every weapon** (`[Moveset] Replace=1`, needs the zip above): the weapon motion files are replaced with the mod's files. Keiko weapons get Tenshin, Tenshin weapons get Keiko, and Mueikyaku / whirlwind weapons get both.
  - The Keiko motion comes from the weapon class: blades → Katana, blunt / long weapons → Staff, ranged → Bow, special → Twin Rods. Tenshin comes from the Dragon Spear.
  - The 6 weapon types added in this game (三尖刀・火焔弓・連結布・兵法簡・十字戟・陣杖) and the 9 weapons whose main weapon changed from DW8 are included too.
  - Tenshin while being hit still needs the Tenshin aptitude, as in the vanilla game.
- **□ during a charge attack → dash attack** `[Action] DashCancel=1`: weapons without Mueikyaku (Keiko / Tenshin / whirlwind weapons) do their dash attack when you press □ during a charge attack, and also on landing from an air charge attack.
  - `DashCancelAI=1` gives this to AI officers. `AiLandAttack` (%) is the chance that the AI presses □ on landing from an air charge attack (Mueikyaku weapons use Mueikyaku).
  - `DashMotionByWeapon=type:motion,…`: changes the destination of □ per weapon type (e.g. `53:952,65:1038`). After entering that motion the same row is not used again, so the attack cannot loop forever.
- The air charge attack range (`AirChargeWidth` / `AirChargeHeight`) now also works on landing shock waves and projectiles (except the landing attack of the Katana). The maximum is 20.
- **Fix**: defeated officers no longer keep using Tenshin forever and stay on the field (a vanilla bug, for enemies and the player).

## AI moves `[AICombo]` (new section)

- AI officers branch from a normal combo into a charge attack, a dash attack (Mueikyaku) after it, an EX attack, a Musou or Awakening. The game's own motion rows are copied, so the game's conditions (Musou gauge etc.) still apply.
- `Step1`-`Step6` = chances per combo step (charge, dash after the charge, EX, Musou, Awakening). Set step 1 / 6 to 0 to disable them there.
- `TenshinPct` / `TenshinDelay`: chance of Tenshin while being hit, and the frames before it can fire.
- `DelayFrames`: delays the rows that would fire at once, leaving room to guard or dodge.
- Motion data is shared by everyone with the same weapon, so the choice is made per officer. **Never used on the player.** After an added move or Tenshin the officer turns toward its target.

## Morale and off-screen strength `[OfficerMorale]` / `[OfficerPower]` (new sections)

- `[OfficerMorale]`: morale when the battle starts (0-4, 2 = normal; arrows ↓ ↘ → ↗ ↑) per officer. `2-4` gives a random value per battle.
- `[OfficerPower]`: strength multiplier for off-screen fights (0.1-10). Damage dealt × strength, damage taken ÷ strength.
- Format: `IDnumber=value` (the officer's Owner number) or `Tnumber=value` (battle TypeID). ID wins over T. The player is not affected.
- You can find the Owner number with `[Hud] TargetOwner=1` (shows the target's Owner, TypeID and morale), `[AllyHP] ShowOwner=1` (next to names in the ally list), or the "Owner" column of the officer editor.

## AI and battlefield

- `[BaseCapture] InBaseKill` / `InBaseKillPerAlly` / `InBaseKillMax`: killing soldiers inside an enemy base lowers its durability more when more allied officers are in the same base.
- `[ADSC] AllyDifficulty`: an extra multiplier per difficulty for damage dealt by allied AI (allies are weaker on easy difficulties). `SoldierPersons`: person numbers treated as "soldiers" (bandits in request battles etc.).
- `[HpScale] Side=ally / enemy / all`: rows can apply only to allies or enemies (e.g. the escort carriage `27` in request battles).
- `[Move] PlayerSpeed` / `AllySpeed` / `EnemySpeed`: running speed multipliers (player / allies / enemies), for the large added maps.
- `[AiWeapon]`: AI officers' weapons follow their Lv (`Levels=1-10:2, … 99:8|7`; numbers are the order inside the favorite weapon type). Free Mode invasion / defense (restored after the battle). Your own officer is never changed.
- **Fix**: with `[AITarget] IdleSeconds`, AI officers no longer turn to another officer in the middle of a Musou they fire in place (bow Musou etc.). They keep their target while attacking.
- **Fix**: the HP multiplier of defense bases stacked each time you were defeated.
- When both armies wait for a large-scale stratagem, the enemy number is now also drawn at `EnemyStratagemCountOffset`.

## Items and weapons

- `[PickupItem]` (new section): healing amount of pickup items (`Heal`, ranges like `120-180` for random), drop weights for named enemies / nameless soldiers (`DropWeight` / `DropWeight2`), buff item seconds (`BuffSeconds`).
- `[ItemEquip]` (new section): equips items automatically on the preparation screen (`ID`, `Mode`). With an empty `ID` and `Carry=1`, the previous officer's items carry over when you change officers (Free Mode).
- `[Chaos] FixedWeapon` / `FixedWeaponRank` (and `…Raid` for the Gauntlet): your weapon becomes a fixed rank of your favorite weapon type.
- `[Conquest] RestoreStratagems=1`: stratagems removed by request battles are put back after the battle, with a notice.

## Conquest, Free Mode, Gauntlet

- `[Conquest] StageMapTypes`: battle types replaced by `StageMap` (default `all,-12` = everything except request battles).
- `[FreeLevel]` (new section): the Lv choices of the Free Mode preparation screen (`AllyLevels` / `EnemyLevels`, 6 values) and the Lv used by "Random" (`AllyRandom` / `EnemyRandom`, e.g. `55-99`; the screen shows "Random 55~99").
- `[Raid] NoStratagems`: stratagems that can't be used in the Gauntlet (healing ones etc.). `KillHeal`: full HP (and Musou) when you defeat an enemy officer. `Items`: items equipped for the Gauntlet.

## Screen and camera

- `[Hud] NoticeY` / `NoticeFontSize`: position and font size of the notices at the top (restored stratagems, rescue etc.). Stratagem names in notices use the game's names.
- `[Camera] PitchReturn=0` / `PitchHold`: the game no longer pulls the camera tilt back after you move it up / down with the right stick.
- `[Camera] AirFollow` / `AirTilt` / `AirSpeed` / `AirDelayMs`: the camera looks down while you are launched into the air (and returns after landing).
- `[Camera] DownPullBack` / `DownPullStart`: the camera moves farther away the more it looks down.

## BGM `[BgmTable]` / `[BgmRandom]` / `[StageRule]`

- Songs added with `[BgmTable]` can be listed as battle, strategy, both or hidden. Names and descriptions are `[Text]` (English `[Text_EN]`, Chinese `[Text_CN]`) 18579 + song / 19429 + song. The tab names of the BGM choice can be changed too (`[Text] 4:881`-). Names of songs 700-849 now show.
- `[BgmRandom]` (new section): when a screen song plays (menu, Edit Mode, strategy etc.), one of the candidates plays instead (`604=battle` etc.). `NextKey` (Shift etc.) skips to the next song, `NextOnEnd=1` plays the next song when one has finished.
- `[StageRule] Bgmnumber=song`: the song played on that battlefield when the BGM choice is "Default".
- **Fix**: while a song is replaced, the game still sees the original song number as playing (`[BgmRandom] KeepOriginalId`).
- **Note**: songs 617-646 are hidden movie songs of the game. Putting songs there makes two songs play in movies (event / ending gallery). Put new songs in the free slots 647-699 (the BGM tool now says so too).

## Edit Mode `[Edit]` / `[Body]` (new sections)

- **`[Edit] BlockUpload=1` (default 1)**: while the mod is installed, **uploading** edit data (officers, armies, scenarios) is blocked. Officers made with the mod can crash or spoil the game for players who download them without the mod. Pressing upload ends in the game's "failed", and the reason is shown on screen. **Downloading works as usual.**
- `[Edit] CrossGender=1`: opposite-gender parts are added after the part lists (hair, accessory 1 / 2, contour, eyes, nose, mouth). `CrossArmor=1` adds armor (5 parts) too.
  - Don't mix genders on one face. When using opposite-gender parts, match the contour, eyes, nose and mouth too (otherwise the hair shifts and the face breaks).
  - About 20 of the last opposite-gender DLC hair styles don't appear in the list.
- `[Body] HeadRange` / `ThickRange` / `HeightRange` / `ArmRange` / `WaistRange` / `ChestRange`: extends the steps of the body sliders (the existing steps keep their look).
- `Warning=1`: shows the warning below when you enter the edit screen.
- **Warning**: officers saved with opposite-gender parts or extended body steps **crash the game when loaded without the mod** (they can't even be deleted without it). Before removing the mod, fix or delete them with "Values extended by the mod" in the officer editor. In the included ini, `CrossGender` / `CrossArmor` are `0` and the body steps are vanilla.

## Tools (newly included)

Both run with Python 3 (with tkinter). Put them in the game folder (where `Launch.exe` is) and double-click. The UI is Japanese / English / Traditional Chinese, chosen automatically from the game version (change it with "Language" in the menu at the top).

- **`DW8E_BgmEdit.pyw` (BGM tool)**: edits `[BgmTable]` / `[Text]` / `[BgmRandom]` / `[StageRule]` of `version.ini` on screen. **You can add songs from ogg files**:
  1. Choose a free slot in the list (647-699 recommended).
  2. "Make from ogg…" and choose an Ogg Vorbis file (48000Hz recommended; convert mp3 / flac etc. to Ogg Vorbis first with e.g. fre:ac). `RES\B00ddd.bin` is created and set as the file of that slot. You can set the loop start (seconds).
  3. Choose the category, the list (battle / strategy / both / hidden), the name and the description, then "Set to this slot".
  4. "Save (version.ini)". Restart the game and the song appears in the BGM choice.
  - Names are written to `[Text]` when the UI is Japanese, `[Text_EN]` for English, `[Text_CN]` for Traditional Chinese.
  - `version.ini.bgm.bak` is kept the first time.
- **`DW8E_EditBushouEditor.pyw` (officer editor v1.13)**: changes the type, lifestyle, stratagems and stats of edit officers in saves (`SystemSave.dat` etc.). The list has an Owner column. "Values extended by the mod" returns officers with mod values (body steps, opposite-gender parts and armor) to the game's range, or deletes them.
  - Stratagem, lifestyle and type names stay in Japanese (you can change them in `DW8E_EditNames.txt`).
  - It was checked with Japanese saves. Back up your saves before using it.

## Known issues and limits

- The air charge range doesn't work on the attack the Katana does as it lands.
- The Iron Fan (鉄扇) only gets Tenshin, because its original moves sometimes let you fly with Keiko → Keiko or repeat the first □ very fast.
- 連結布 can use Tenshin anywhere (we think this is a vanilla bug).
- `[AICombo] AwakenPct` (Awakening) is experimental. Set it to `0` if it crashes.
- `[AiWeapon] Conquest` is disabled for now because it crashed in Conquest Mode.
- `[Step]` (step dodge) was dropped. Keep `Enable=0`.
- Opposite-gender armor can look broken because male and female skeletons differ.
- Keep the `[Debug]` research items (`TurnProbe` / `StepProbe` / `EditProbe` / `GroupDump` / `SnapKey` etc.) at `0`.

---

# Changes in earlier builds — v6 2026-12-12 (390)

Changes since the previous public build **2026-11-25 (272)**. Older changes are listed further down under "Changes in earlier builds".

> **About the included `version.ini`:** it is again the author's own play settings. The investigation (probe) keys are turned off. The author's personal song settings (`[BgmTable]` and the song names in `[Text]`) are not included.

> **Added maps:** to use the added maps, extract `dynasty-warriors-8-empires-mod-maps.zip` from Releases and put its `data` folder into the game folder (see "Installation" in the README). Added maps, the gauntlet and the BGM unlock now work on the Japanese, English and Traditional Chinese versions.

## Added maps (battlefields 143-165) `[FreeMode]`
- `MapPort`: 23 maps from Dynasty Warriors 8 Xtreme Legends and others can be played in Free Mode as battlefields 143-165. Terrain, bases, paths and the minimap are read from the files in `data\dlc\data`.
  - 143 Hulao Gate / 144 Guandu / 145 Onin War / 146 Wuzhang Plains / 147 Wancheng / 148 Xuzhou / 149 Jingzhou / 150 Fan Castle / 151 Raid on Xu Chang / 152 Yiling / 153 New Hefei Castle / 154 Runan / 155 Sima Shi / 156 Raid on Chang'an / 157 Tong Gate / 158 Wuzhang Palace / 159 Guandu / 160 Nanzhong / 161 Shouchun / 162 Xu Chang Coup / 163 Swift Thunder, 164 Storm (Challenge Mode maps) / 165 previous game's gauntlet
- Add them to the list with `ExtraStages` and name them with `StageName<number>` (`StageName<number>_EN` for the English version, `StageName<number>_CN` for the Chinese version). The name also appears on the "Battlefield" row of the setup screen.
- `RandomStage=1`: the random setting can also pick the added battlefields.
- `MapPortFallback` / `MapObjLimit` etc.: the map used when a file is missing, and the limit of map objects (to avoid crashes).
- 150 Fan Castle: removed the rocks that blocked the roads (objects that a Xtreme Legends event removes).

## Gauntlet `[Raid]`
- Shows the hidden raid "一蓮托生" in the Free Mode raid list (`ShowHidden`) and turns it into a gauntlet on battlefield 165 (`RaidSlot`).
- Enemy officers appear one at a time, and the stat rank goes up after each defeat (`StatRankStep`). You can set the number of officers to defeat (`Count`), the number of first enemy officers (`EnemyCount`, up to 20; after that, random ones from the defeated officers), the candidate pool (`Pool`), difficulty and level, bonus points (`KillPoints` / `ClearPoints`) and the time limit (`TimeLimit`, minutes).
- `StatRankStepDefense=0`: each defeat raises only HP and attack, not defense (so enemies don't get too tough).
- `ChasePlayer=1`: officers on the field always target the player regardless of distance (you can't run away to heal).
- Soldiers no longer come with the enemy officers (`NoSoldiers=1`).
- The gauntlet battlefield can be hidden from the Free Mode battlefield list (`HideStage`).

## Per-battlefield rules `[StageRule]`
- `NoCampDefend`: no main camp defense on that battlefield (on narrow maps both armies otherwise keep going back to their camp).
- `Assault` / `AssaultSeconds`: officers on both sides (except the player) keep attacking the nearest enemy officer, or the enemy main camp when there is none.
- `Respawn<number>=sec` / `=ally sec,enemy sec`: respawn time.
- `Bgm<number>=song`: the song played as the "default" BGM on an added map.
- The included ini uses these on 164 (Storm), which also has no base facilities.

## Stratagems
- **Enemy large-scale stratagems**: the enemy army's AI used only the same large-scale stratagem, or hardly any, because of each stratagem's "battle situation" condition.
  - `[AI] LargeStratagemIgnoreSituationAlly` / `LargeStratagemIgnoreSituationEnemy`: removes that condition (the included ini: enemies only).
  - `[AI] StratagemBaseNeedAlly` / `StratagemBaseNeedEnemy`: multiplier for the number of bases a large-scale stratagem needs (the AI uses 2.5x in the original game; `-1` = keep).
  - `[AI] LargeStratagemAfterSec` / `LargeStratagemIntervalSec`: when the army AI starts using large-scale stratagems and how often it considers them.
- `[Hud] EnemyStratagemCountOffset`: moves the countdown number of the enemy large-scale stratagem (it overlapped the map when the map was moved with `MapOffset`; the included ini puts it below the map on the right).
- `[StratagemAI] AlliesOnly=type,...`: stratagems that also affect allies skip the user's own unit (allies only).
- "Bond" and "Focused Attack" are reworked in the included ini.
  - **Bond** (`AlliesOnly=48`): movement speed x1.6 and attack speed x1.2 for nearby allies (not yourself) for 90 seconds, cost 4.
  - **Focused Attack**: summons 2 officers and gives nearby allies attack x3.5 for 90 seconds, cost 4 (the summoned officers appear later, so they may not get it).
  - When the game gives an effect to allied units it uses the time of effect 1 (`.04`). Put seconds in `.04` even when effect 1 has no duration (such as summon).

## AI and damage
- `[ADSC]` (attack damage scale): damage dealt by the AI (everyone except the player) per attacker TypeID. With three values it is "to player, to officers, to soldiers and captains" (officers include the enemy commander). Useful when AI-vs-AI attacks are too weak, e.g. a Musou can't defeat a base captain.
- `[AutoBattle] DamageScale`: damage dealt by the player during auto battle (two values = "to officers, to soldiers and captains").
- `[Status] StatRankDefense=0`: the stat rank (`StatRank`) doesn't raise defense.
- `[Mod] MusouOnly1` / `BlockMusouConds`: everyone, including you, can use only Musou 1 (like generic officers that have no Musou 2 / aerial Musou). `MusouOnly1=2` = AI only, `3` = player only.
- `[AI] AffinitySwitchCooldownMs` / `AffinitySwitchDelayMs`: ranges such as `10000-25000` make the affinity weapon-switch cooldown and delay random per officer.
- `[Mod] OfficerDamageToUnique` / `OfficerDamageToGeneric` / `OfficerDamageToEdit`: damage officers take from AI officers, by the victim's kind.
- `[AITarget] SkipDeadTarget`: also stops targeting officers that are down with almost no HP or whose troops are gone.
- **Fix**: AI officers sometimes attacked facing away from their opponent in the combo after guarding (`ReactAfterCombo`) or the attack after guarding too long (`GuardMaxMs...`). They now turn to the opponent once at the start.
- `[Target] FaceMinDistance` (default 150): no facing correction when the opponent is almost on top of you. This fixes officers spinning in place when they overlapped a hidden officer (an officer that only has an icon).

## Air recovery
- `[Item] UkemiAddActions=action:ms,...`: in the original game the Wind Pearl recovery only works after small knockbacks and launches (the big blow-away actions have no recovery entry). This adds recovery to those actions, usable after the given milliseconds in that action (around the top of the arc). The included ini uses `111:200,683:350,684:0`.
- `[AI] AirEscapeSeconds` etc. (escape with recovery / aerial Musou after being juggled too long, against infinite combos): it also uses the added recovery, so it now works after big blow-aways too. The same for the AI.

## Items and weapons `[Drop]`
- `WeaponDropChance`: chance (%) that a generic officer drops a weapon (original 10). It didn't work in earlier builds and has been remade.
- `UniqueWeaponDropChance`: chance (%) that a unique officer drops a weapon (`-1` = original, always).
- `ConquestWeapon=1`: officers drop weapons in Conquest Mode battles too, and you get them.
- `WeaponDropAnyKill=1`: weapons drop with any kind of finishing blow, not only Musou / Awakening / elemental.

## English and Traditional Chinese versions
- Added maps, the gauntlet and the BGM unlock now work on the English and Chinese versions (including the shifted DLC numbers in the Chinese LINKDATA).
- `[Text_EN]` / `[Text_CN]`: text used only by that version (overrides the same id in `[Text]`). Use ASCII for English and Traditional Chinese for Chinese. The gauntlet name and description and the Bond / Focused Attack descriptions are included.
- `StageName<number>_EN` / `StageName<number>_CN`: names of the added battlefields (the Chinese names are now Traditional Chinese).

## Reinforcements `[Reinforce]` / `[ReinforceConquest]`
- When reinforcements arrive (`AllyTime` / `EnemyTime`) and the interval from the second one (`AllyInterval` / `EnemyInterval`, ranges such as `90-120` work). Free Mode and Conquest are separate.
- In Free Mode, empty reinforcement slots can be filled with random officers (`AllyFill` / `EnemyFill`, candidates `...FillPick`).

## Conquest Mode `[Conquest]`
- `StageMap`: added maps can be used for Conquest regions. Write several candidates like `region:number|number|number@chance` to pick one each battle (examples in the included ini).
- `SameSexMarriage=1`: confession and marriage regardless of gender.
- `FamilyExtra=1`: confession and sworn-sibling requests keep coming after the slots are full. The extra family is remembered by the mod per save and follows you when you leave a force, change force or betray. Limits with `FamilySpouseMax` / `FamilySwornMax`, a mark before the name with `FamilyMark`.
- `CompanionLvFix=1`: officers who follow you after a betrayal etc. joined at Lv 1; now they get the player's level.

## Bases and soldiers `[Base]` / `[Mod]`
- `MainCampMove=battlefield:base>base,...`: moves a main camp to another base. `BaseList=1` writes the bases of each battlefield to `DW8E_Bases.txt`.
- `BaseSquadId` / `RoamingSquadId`: `number*weight` sets how often each appears (up to 64 entries). Now also works for the captains of bases 15-19.
- `UniqueSwapMargin` / `UniqueNearRange`: when unique models are swapped, officers near the player are shown first. **Keep `LoadTableSize` at 90** (larger values crash).

## Target `[Target]`
- **Targeting now uses a stick click**: `LockButton=1` (right stick click R3) / `2` (left stick click L3). Click again to release.
- `SwitchInput`: while a target is locked, hold guard (L1) and flick a stick down to switch to the next opponent.
- `LockCamera`: keep the camera on the target (`1`), vertical only (`2`), vertical only while guarding (`3`).
- `UkemiFacePlayerMs`: how long the player keeps facing the opponent after an air recovery.
- The older double-tap guard (`DoubleTapGuard`) is off in the included ini because repeated air recoveries released the target.

## BGM `[Sound]` / `[BgmTable]`
- `UnlockBgm=1`: songs that have data but could not be chosen become selectable for battles, Conquest and the sound test. `UnlockBgmDlc` also unlocks songs in the DLC ranges (without the DLC they may not play or may crash).
- `[BgmTable]`: rewrites the song table (advanced; when you provide your own `RES\B00ddd.bin`).

## Other changes and fixes
- `[Debug] DumpText=2` writes the whole text table to `DW8E_TextAll.txt`, and `TextSeen=1` writes the text the game used to `DW8E_TextSeen.txt` (to find ids for `[Text]`).
- Fixed: the random range of `[Situation] TroopRatio` (`0.1-0.5`) didn't work.
- Officers in the reinforcement slots (TypeID 31-40) are now treated as officers too (targeting, AI targets, orders, escorts).

## Known issues and limitations
- The frequency of roaming units can't be changed yet.
- In the Free Mode map selection, the regions of added maps and DLC maps are not highlighted.
- Some added maps still have visual problems such as missing water textures. The ladder on 150 Fan Castle is invisible, but you can climb it when you get close (the climb icon appears).
- On 153 New Hefei Castle the drawbridges that a Xtreme Legends event lowers stay up, so some places can't be passed.
- The number of officers that can be shown with their models at the same time is limited, so in battles with many officers (8 vs 8 etc.) some officers may become invisible (icon only).

---

# Changes in earlier builds — 2026-11-25 (272)

Changes since the previous tester build **2026-11-13 (163)**. Older changes are listed further down under "Changes in earlier builds".

> **About the included `version.ini`:** it is again the author's own play settings. It also reworks the "Bond" and "Focused Fire" stratagems (see "Stratagems" below) and turns off the camera's wall collision. To test something closer to the original game, set each value back to the "vanilla" value written in its comment.

> **English / Traditional Chinese versions:** the new features were tested on the Japanese version. They are ported to the English and Chinese versions automatically but have not been tested in-game there yet. Please report any problem or crash.

## Stratagems

### Edit stratagem values directly `[StratagemParam]` / `[StratagemInfo]` / `[StratagemShotParam]` (advanced)
- `[StratagemParam]` `type.offset(hex)=value`: rewrites a value in the stratagem definition: effect type, duration, strength, cost, cooldown, AI use chance, and for large-scale stratagems the number of units that retreat (`+26`), the delay before it fires (`+28`) and the number of bases needed (`+2A`), whether it also affects allies (`+32`) and its radius (`+34`), etc.
  - The original values of every stratagem are written to **`DW8E_StratagemParam_Default.txt`** in a copy-and-paste format (made when you enter a battle with `[StratagemAI] Dump=1`). Copy only the lines you want to change into `[StratagemParam]` and edit the numbers.
  - A line equal to the game's original value does nothing (multipliers such as `[StratagemOverride]` still apply).
  - Example (included ini): `64.26=0` to `77.26=0` — officers no longer retreat when a large-scale stratagem is used.
- `[StratagemInfo]` `type.offset=value`: rewrites the stratagem info table (unlocked from the start, category, usable modes).
- `[StratagemShotParam]`: rewrites the values of objects fired by attack stratagems (fire blast etc.).

### Make Bond and Focused Fire usable `[StratagemAI] Unlock`
- `Unlock=48,52`: unlocks "Bond" and "Focused Fire" — they exist in the data but could not be used — from the start, equippable in every mode.
- The included ini reworks both:
  - **Bond**: raises move speed and attack speed of yourself and nearby allies for 25 seconds (`48.04` / `48.06` / `48.08` / `48.0E` / `48.10` / `48.32` / `48.34`).
  - **Focused Fire → Focused Attack**: same effect as Summon, pulls 2 officers to you (`52.06=49` and `[StratagemAI] SummonCount=52:2`).

### Number of bases taken by Base Raid / Base Seize `[StratagemAI]`
- `BaseRaidCount` / `BaseSeizeCount` (1–19, vanilla 1): number of bases taken by Base Raid / Base Seize. Also applies when the enemy uses them.

### Number of officers summoned `[StratagemAI]`
- `SummonCount=type:count,…` (1–6): how many officers a stratagem with the Summon effect pulls. Example: `52:2`.

### Replace game text `[Text]`
- `id=text`: replaces a game text (ini is UTF-8, `\n` for a new line). The ids are the same as in `DW8E_Text.txt` made by `[Debug] DumpText=1`.
- Stratagem name = 20878 + type, description = 21134 + type, short description = 21262 + type.
- The included ini (Japanese text) renames Focused Fire to "Focused Attack" and updates the Bond / Focused Attack descriptions.

## Rescue `[Rescue]`
- Like "use this to heal" in request battles: when you get near (`Range`) an allied officer whose HP is low (`HpBelow` %), their HP is restored to `HealTo` %. "Rescued ○○" is shown at the top of the screen. The same officer waits `Cooldown` seconds. Turn on with `Enable=1`.

## AI

### Weapon switching
- `[AI] AffinitySwitchAlly` / `AffinitySwitchEnemy`: allied / enemy officers also switch weapons when they are not at an advantage against the officer they are targeting (`AffinitySwitchCooldownMs`, default 12000 = 12 seconds per officer).
- `[AI] AISwitch` (experimental): stops the AI's switch attack (the delayed switch) (`1`), or replaces it with another motion (`SwitchReplace`) (`2`).

### Target choice `[AITarget]`
- `SkipDeadTarget=1`: the AI stops targeting someone whose HP is 0 (a fallen body). Prevents allies from juggling a defeated enemy forever so the body never disappears and nothing moves on.

### Auto battle `[AutoBattle]`
- `UseStratagem=1`: uses stratagems during auto battle, with the same decision as officer AI.
- `UseInstallStratagem`: use (`1`) / don't use (`0`) placed stratagems (tower, catapult, altar, traps).
- `AffinitySwitch=1`: checks affinity against the targeted enemy officer and switches with R1 if the other weapon is better (`AffinitySwitchRange` / `AffinitySwitchCooldownMs`).

## Camera `[Camera]`
- `WallCollision=0`: turns off the camera's collision with walls and placed objects. The camera no longer gets stuck near walls (you may see inside or behind walls).

## Conquest `[Conquest]`

- **Growth of other officers** `AllyGrowth` / `EnemyGrowth`: multiplier for merit (EXP) gained by officers of your force / other forces and free officers. Applies to monthly growth, battles and commands. Does not apply to the player. Levels go up the next day as in the game.
- **Fatigue after a battle** `FatigueAdd` / `FatigueMul`: a fixed amount of fatigue to add (`-1` = off), or a multiplier for the vanilla amount (about 20 per battle).
- **Stats lowered by fatigue** `FatigueStat=heavy,medium,light` (vanilla 70,80,90) / `FatigueStat2=heavy/light,medium` (vanilla 50,70): stat % at each fatigue stage. The numbers on the officer info screen change too.
  - HP and defense get item bonuses added afterwards, so they look less affected than attack and command.
- `AllianceMonths` now accepts a range like `8-12`.
- `StageMap`: replaces the battlefield of a conquest region, same format as Free Mode.
- `[CommandCost]`: Retire (87) can also be given troop / gold costs (example in the ini).
- **Fix**: with `FixSortieDamage=1`, the attacker's sortie slots were also reduced when you were not the ruler or when another force attacked. Fixed.

## Starting situation `[Situation]`

- `TroopRatio`: redoes the start-of-battle base split as if your troops were "enemy troops × this value". Around `0.2` is a heavy disadvantage, `0` = off, `0.1-0.5` = random. The same multiplier goes into the situation gauge.

## Free Mode `[FreeMode]`

- **Random candidates** `RandomUnique` / `RandomGeneric` / `RandomCustom`: choose whether unique / generic / edit officers are included in the random sortie officers (not filtered if fewer than 16 would remain).
- **Replace the request battle brigade leader** `RequestOfficer=1` (experimental): replaces the fixed "brigade leader" in Free Mode request battles with an officer from the candidates (`RequestUnique` / `RequestGeneric` / `RequestCustom`).
- **Special maps** `ExtraStages=29,28`: adds the previous game's Xu Chang (escort) / Luoyang (assassination) maps to the Free Mode stage list (28, 29, 143–149 can be used).
  - `StageMap=region:id,…` / `AttackStage`: changes the battlefield when a region is chosen (0–23, 28, 29, 140–149; 24–27 crash and cannot be used).
  - `StageName<id>` (Japanese version) / `StageName<id>_EN` (English version, ASCII only) / `StageName<id>_CN` (Chinese version, Simplified): name shown in the list.

## Bases `[Base]` / `[BaseUpgrade]` / `[BaseEffect]`

- **Random bases** `RandomAlly` / `RandomEnemy` (%): in Conquest / Free Mode, replaces bases that start as normal bases with supply / attack / defense bases. Level from `RandomLevelAlly` / `RandomLevelEnemy` (e.g. `2-4`), type weights from `RandomWeight=supply,attack,defense`.
- **Main / sub camp level** `MainCampLevelAlly` / `MainCampLevelEnemy` / `SubCampLevelAlly` / `SubCampLevelEnemy`: 1–4, or random like `2-4`.
- **Base durability** `DurabilityLv=Lv1,Lv2,Lv3,Lv4` / `DurabilityCamp` (main / sub camps; one value for all, or four for each level): durability multiplier when the battle starts.
- **Base upgrade cost** `LevelCost` (level up, Lv2,Lv3,Lv4) / `RebuildCost` (rebuild, current Lv 1–4): Conquest supplies. `FreeLevelCost` / `FreeRebuildCost` are Free Mode bonus points. One value = all the same, empty = vanilla. `CostMul` / `FreeCostMul` multiply the ones not written.
- **Base effects** `AttackTable` / `DefenseTable` / `SupplyTable`: value when you hold 1, 2, 3 … bases (vanilla 150,180,200 …). Attack = damage × (1 + value × 0.0025), defense = max HP × (value + 100) ÷ 200, supply = troop recovery × value ÷ 100.
- `HPCap`: battle HP cap (vanilla 1000). Keeps the defense base multiplier from being lost at 1000.
- `DefenseLive`: re-applies HP when the number of defense bases changes (1 = player / 2 = officers too). In the vanilla game the player does not get the defense base effect.
- The base level cap of 4 cannot be changed.

## Enemy escorts `[Mod]`

- `EnemyOfficerEscortSize` / `EnemyBaseEscortSize` / `EnemyRoamingEscortSize`: multiplier for the number of escort soldiers of enemy officers / base captains / roaming captains (up to 30 per unit). Only regular soldiers (soldiers, guards, cavalry, archers, etc.) increase.
  - **Raising these above 1 is not recommended** (see "Known issues" below).
- `EscortSizeLimit` (default 80, 0 = none): cap on the number of people on the battlefield when escorts are increased.
- Changed what `EnemyLinkedZakoLevel` below 4 does with `EnemyEscort=1`: `0` = no escorts, `1`–`3` = enemy officer escort size × 0.3 / 0.5 / 0.7.
- **Fix**: with `EnemyEscort=1` and `EnemyLinkedZakoLevel` below 4, many invisible enemy officer icons appeared on the map and auto battle stopped moving on. Fixed.
- `SquadId` / `BaseSquadId` / `RoamingSquadId` no longer accept battlefield-only units (tigers, siege weapons, sorcerers, bandits, etc.) because they are invisible or crash (an error is written to mod_log).

## Random weapons `[Chaos]`

- `RandomWeapon=1`: when a battle starts, your two weapons are randomized from all types (affinity random too). They go back to your original two when you leave the battle.
- `RandomWeaponTier` (1–10, default 3): which strength rank of each weapon type is used. A range like `4-9` also works.

## AI behavior `[AI]` / `[AITarget]` / auto battle / main camp defense

- **Aggressive AI** `[AI] AggressivePlayer` / `AggressiveAlly` / `AggressiveEnemy` (0–100 %): like the demo play AI, skips "wait and see" actions with this chance. Player = yourself in auto battle.
- **When pressed up close** `[AI] CloseIdleMs` / `CloseIdleRange` / `CloseIdleGuard` / `Attack` / `Charge` / `Jump` / `Move`: when an enemy officer stays idle right next to you for `CloseIdleMs`, makes it guard / attack / charge / jump / move a little by chance.
- **Guard release delay** `[AI] AllyGuardHoldMs` / `EnemyGuardHoldMs`: the AI keeps guarding for this long (ms) after it would stop.
- **Guard against attacks** `[AI] ReactGuardNormal` / `Charge` / `Switch` / `EX` / `Storm` (%), `ReactGuardRange` / `ReactGuardMs`.
- **After guarding** `ReactAfterJump` (jump attack at the opponent) / `ReactAfterCombo` (close in with a normal combo) (%), `ReactComboMs` / `ReactComboRange`.
- `[Target] TurnSpeed`: turning speed. **2.25 or more breaks movement when hit by a grab-type Musou**, so keep it at 2.2 or less.
- `[AutoBattle] UnstuckAttack`: also uses normal attacks while sliding sideways when stuck or while jumping (1 = sideways, 2 = jump, 3 = both).
- `[MainCamp] OnlyWhenReachable=1`: does not go back to defend the main camp when the attacker's bases do not connect to it (the main camp cannot be taken).
- `[AITarget] EscortNearRange` (default 0, recommended 600–1000): officers you lead from an escort request target an enemy officer within this distance. Works only with `OfficerNearest=1`.
- **Fix**: with `[AITarget] OfficerNearest=1`, officers from an escort request stood still doing nothing even with enemies nearby. Fixed.

## Screen `[Hud]`

- `TargetHP=1`: shows the targeted enemy officer's HP (current / max) next to the level.
- `PlayerInfoLevel=1`: shows your level at the start of the PlayerInfo text.
- `TargetLevel=1`: shows the targeted enemy officer's level under the gauge (position `TargetLevelX` / `TargetLevelY`).
- `LevelAdd`: correction when the shown level is off by 1.
- **Fix**: the enemy officer HP gauge at the top left stopped at max HP 1000 (when `TargetBarMaxHP` is not 1000). Fixed.

## Other / fixes

- `[Mod] RandomSeed=1`: the game's random numbers were the same sequence every launch, so Free Mode random officers etc. were always the same. Fixed.
- `[Debug] DemoSeconds`: length of the demo play (the battle that starts when you wait at the title screen) in seconds (vanilla 60).
- **Fix**: target lock by pressing guard twice sometimes suddenly stopped you from moving left / right and pulled you toward the opponent (like `FaceTarget=2`). Fixed.
- **Fix**: after adding `SkipDeadTarget`, the game could crash while the AI was deciding on a stratagem. Fixed (272).

## Known issues / not possible yet

- **Only 150 bodies in total can be on the battlefield.** If escort sizes (`EnemyOfficerEscortSize` / `EnemyBaseEscortSize` / `EnemyRoamingEscortSize`) or base soldiers (`[Base] GarrisonSoldiers`, experimental) push past that, you get invisible, unkillable soldiers that exist only as map icons, the AI swings at nothing, and bases can't be captured. Keep these at 1 / 0.
  - Some bases having about 21 soldiers and others 50 or more is how the vanilla game works.
- Officers from an escort request fight soldiers and captains but sometimes not enemy officers. This also happens in the vanilla game.
- Stratagem names / descriptions changed with `[Text]` show in the stratagem screens, but **the stratagem slot on the battlefield (card name and short description) does not change yet**.
- `[StratagemAI] Use` (make the AI use stratagems it normally doesn't) is on hold. Stratagems like Impregnable Fortress, Rumor and Base Repair have other per-stratagem conditions that stop the AI from using them. The included ini leaves it empty.
- `[Camera] TerrainCollision` had no effect. Keep it at `1`.
- `[AI] AirEscape*` (breaking out with a recovery / aerial Musou when juggled in the air for a long time) is experimental.
- Animals (tigers), siege weapons, etc. cannot be put on normal battlefields (the battlefield-only data is missing; they are invisible or crash).
- Random weapons are limited to two.
- `RequestOfficer` is experimental.
- Extra maps may show a different name on the battle preparation screen.
- Keep the `[Debug]` investigation keys (`WatchWrite` / `BaseOwnerProbe` / `StratagemAIProbe` / `SwitchProbe` / `SquadProbe` / `DemoProbe` / `BattleProbe` / `ExpProbe` / `ArmyProbe` / `DumpPersons` / `BaseProbe` / `GaugeProbe` / `BaseCrowdProbe`, etc.) at `0`.

---

# Changes in earlier builds — 2026-11-13 (163)

Changes since the previous tester build **2026-11-09 (129)**. Older changes are listed further down under "Changes in earlier builds".

> **About the included `version.ini`:** this time the `version.ini` is the author's own play settings, so **many features are turned on** (in earlier builds most of them were off). To test something closer to the original game, set each value back to the "vanilla" value written in its comment.

> **English / Traditional Chinese versions:** the new features were tested on the Japanese version. They are ported to the English and Chinese versions automatically but have not been tested in-game there yet. Please report any problem or crash.

## New features: battlefield environment and graphics

### Changing weather and day / night `[Weather]`
- During battle, the **weather** and **day / night** change as time passes (`Enable=1`).
- `WeatherMinutes`: minutes between weather changes. 4 in the included ini.
- `DayNightMinutes`: minutes between day and night. 8 in the included ini.
- `Sunny` / `Rain` / `Snow` / `Wind` / `Storm` / `Blizzard`: how often each weather is picked (weights; they do not need to add up to 100).
- The weather types are the same ones the altars use (sunny 0 / rain 2 / snow 4 / strong wind 18 / storm 20 / blizzard 5).
- Time is only counted during battle (while your character is on the field).

### Turn off depth of field (blur) `[Display]`
- `DepthOfField`: strength of the near / far blur. `1` = vanilla, `0` = no blur, `0.5` = half. `0` (no blur) in the included ini.
- `DofToggleKey`: in battle, this key switches between the value above and vanilla (default 122 = **F11**).

### Anisotropic filtering `[Display]`
- `Anisotropy`: makes ground and wall textures seen at an angle sharper (2 / 4 / 8 / 16). 16 in the included ini. `0` = vanilla.

### Frame-time log `[Frame]`
- `Stats=1`: writes the average / maximum frame time and the number of late frames to [フレームの間隔] in `mod_status.txt`. Useful when reporting stutter.
- `PreciseWait=1`: a finer frame limiter (stays at 60 FPS). The vanilla timing was fine on the author's PC, so it is `0` in the included ini.

## New features: controls

### Target lock `[Target]`
- `DoubleTapGuard=1`: **double-tap guard (L1)** to target the nearest enemy officer. Double-tap again to release. `DoubleTapMs` = max time between the presses, `Range` = search distance.
- `FaceTarget`: keep facing the target. `1` = only while guarding, `2` = always (your running direction is pulled toward it too).
- `FaceTargetAI=1`: other characters (enemies and allies) also keep facing their target while guarding.

## New features: items and weapons

### Items dropped by soldiers `[Drop]`
- `ConquestDrop`: `1` = soldiers also drop items (meat buns, wine, Ares' Axe…) in conquest mode battles (vanilla: no drops). `2` = in every mode.
- `DropChance`: drop chance (%). `-1` = vanilla (90–5 % by difficulty).
- `AllMembers=1`: every soldier in a squad rolls for an item (vanilla: only the squad leader).

### Weapon affinity `[WeaponAffinity]`
- Changes the attack bonus for each weapon affinity level (`Star1`–`Star4`; vanilla 2 / 5 / 7 / 10). `PlayerOnly=1` = player only.

### Bonus items `[BonusItem]`
- `TrueHP` / `TrueAttack` / `TrueDefense`: values of True Phoenix Wing / True White Tiger Fang / True Black Tortoise Shell (vanilla 1000).
- `HokouPercent` / `HokouTime`: % and duration of the Bu Guang sword (attack boost at the start of battle).
- `GyorinPercent` / `KanshoPercent`: % of Fish Scale Armor (raises allied officers' abilities) / Gan Jiang (lowers enemy officers' abilities).
- The game's original values are shown under [特典アイテム] in `mod_status.txt`.

### Equipment items `[Item]`
- `MusouBarMax=4`: up to 4 Musou gauge bars. The Azure Dragon item adds the 4th bar even at Lv 24+ (**experimental**).
- `UkemiAnytime=1`: with the Wind Pearl equipped, you can **air-recover with L1 at any time** while being juggled (vanilla: only near the end of the hit reaction while falling).

### Item effect values `[ItemParam]` (advanced)
- Directly changes the effect values of equipment and bonus items (e.g. Swift Talisman move speed, White Blade chance and multiplier). The original values are listed under [アイテムの値] in `mod_status.txt`.

## New features and improvements: HUD `[Hud]`
- `PlayerInfo=1`: shows your **Musou bars (current/max)** and **HP numbers (current/max)** as text (F9 toggles it; position `InfoX` / `InfoY`).
- `HpBarMaxHP` / `HpBarWidth`: length of your HP gauge. In vanilla it stops growing at 1000 max HP; this lets it keep growing.
- `TargetBarMaxHP` / `TargetBarWidth`: length of the targeted enemy officer's HP gauge (also beyond 1000).
- `TargetBarEffectiveHP=1`: includes the `[HpScale]` Mode=1 (damage reduction) factor in the enemy officer's HP gauge (HP as you actually have to chip it away).

## Other
- `[Conquest]` `HideDamageForecast=1`: hides the territory "damage forecast" (it is wrong when territory damage is randomized). Added to the ini.
- `[StratagemOverride]`: the number and name of every stratagem is now listed in the ini (Japanese / English / Chinese).

## Known issues and limits
- `[Drop]` `WeaponDropChance` (weapon box drop chance from enemy officers) **does not work yet**. Please leave it as is.
- `[Display]` `Width` / `Height` (higher resolutions) **cannot be used yet**. Keep them at `0`.
- The `[Debug]` options (research into the leftover PS3 online screens) are for testing only. Keep them at `0`.
- `[EnemyPower]` `…Difficulty` / `…AiRow` have no effect. Keep them at `-1`.
- `[CommandSuccess]` does not accept a range (like `20-60`). Use a single number.
- `[Item]` `MusouBarMax=4` is experimental.
- There are only two times of day: day and night.

---

# Changes in earlier builds — 2026-11-09 (129)

### New features: conquest mode

All of these are in the `[Conquest]` section unless another section is named.

#### Experience and resources
- `ExpBattle` / `ExpCommand` / `ExpMission`: experience multipliers for returning from battle (all officers), commands such as training, and in-battle missions. `ExpBattleRandom` / `ExpCommandRandom` add a random spread (±%). The numbers on the result screen and the command screen change too.
- `MaxSupplies` / `MaxTroops` / `MaxGold` (and `EnemyMax…`): caps for your country and for all other countries (vanilla 999999).
- `Command…` / `Request…` / `Income…` / `EnemyIncome…`: multipliers and random spread for supplies, troops and gold from commands, officer requests and monthly income.

#### Execution and death
- `ExecuteChance`: chance (%) that an AI ruler executes a captured officer; the rest are released. This applies to enemy rulers, and to the ruler of your own country when you are not the ruler yourself. Officers the ruler recruits first are not affected.
- `DeathTroops` / `DeathChance`: officers defeated with fewer troops than `DeathTroops` die with `DeathChance` %. The re-sortie threshold (vanilla 2000 troops) is not changed.

#### Command cost and success rate `[CommandCost]` `[CommandSuccess]`
- Set the cost (supplies, troops, gold) of each command by its number, for example `40=5000,10000,20000`. `-1` keeps the vanilla value for that item.
- Set the success chance of commands that show a chance on screen (recruit, headhunt, diplomacy…), for example `35=30`. The chance on screen changes too, and the result always matches it.
- `CommandLog=1` writes the number, result, cost and reward of every command to `mod_log.txt`. The ini lists the numbers of all commands.

#### Invasions and territory damage
- `InvasionChance`: chance (%) per month that each AI country plans an invasion. `InvasionChanceMul` multiplies the vanilla chance instead. The current chance is shown in `mod_status.txt`.
- `TerritoryDamageMin` / `TerritoryDamageMax` (and `EnemyTerritoryDamage…`): random multiplier for the territory damage from raids and invasions. For example, `1` and `4` = 1–4 times. Repairs and monthly recovery are not changed.
- `FixSortieDamage=1`: fixes the official bug where attacking a damaged territory also reduced **your** sortie slots. Only the defender loses slots, as intended.

#### Alliances
- `AllianceMonths` / `AllianceMonthsMax`: alliance length in months for new alliances (vanilla 6). Set both for a random length, for example 6–12.

#### Auto save `[AutoSave]`
- When the month changes and you are back on the strategy menu, the mod quick-saves automatically (the same as pressing Delete). Returning from battle also changes the month, so it is saved too.
- Every quick save (including your own) is copied to `Savedata\ModAutoSave` with the date and time. `Keep` sets how many copies to keep.
- To go back to an older state: close the game, copy a backup over `Savedata\QuickSave.dat`, start the game and quick-load.
- `BlockSoftReset`: blocks the soft reset (Space + Delete / Start + Select). `1` = only in conquest mode (strategy screen and battles), `2` = always. With auto save, you can no longer undo a failed command or a fallen officer by resetting.

#### Conquest parameter table `[ConquestParam]` (advanced)
- Write values directly into the game's conquest parameter table (`P<offset>=value`). Most values are stored ×1000.

### New features: screen

#### HUD positions and power-up timers `[Hud]`
- `GaugeOffset` / `OrderOffset` / `KoOffset` / `MapOffset` / `BarOffset` / `ChainOffset` / `TargetOffset` / `BaseOffset`: move the player gauge, order panel, K.O. count, map (whole map and local map), battle situation bar, combo counter, target officer gauge and base durability box. Write "x,y" in 1280×720 coordinates (right / down = +). `0,0` = vanilla.
- `BuffTime=1`: shows the remaining seconds of power-ups at the bottom of the screen, for example "ATK x3.0 25   SPD x1.8 90   INVINCIBLE 12". Items (Ares' Axe / Armor, Speed Boots) and stratagems (attack, defense, speed, attack speed, regeneration, invincibility, Rakshasa, Asura, super armor, bind) are shown. When several power-ups of the same kind are active, the one with the longest time left is shown. Weapon effects are not shown. `BuffX` / `BuffY` set the position.

### New features: battlefield

#### Auto battle `[AutoBattle]`
- Press **F8 to turn on / F10 to turn off** to let the officer AI control your character (set `Enable=1`).
- It marches to bases and captures them, and goes back when your main camp is attacked. It uses normal attacks, guard, charge attacks and Musou.
- When there are no bases left to attack, it goes after the enemy commander (e.g. at the end of an invasion battle).
- When it gets stuck on objects, it steps sideways to get free (`Unstuck`).
- While it is on, "AutoBattle" is shown above the HP list and you take 1/`PlayerDamageScale` damage (default 3).
- The camera does not follow automatically. It turns toward the target when the AI guards.

#### Main camp defense `[MainCamp]`
- When enemy officers come near a main camp (`Radius`), that army's officers (except the player) are ordered to defend it. Allies and enemies can be turned on separately.
- Officers off-screen or in combat also come back. Their previous orders are restored `ReleaseSeconds` seconds after the attack stops.
- With `NoFightOnWay=1`, officers going back do not get stopped by enemies on the way.

#### Off-screen march speed `[OffscreenMarch]`
- Multiplier for the march speed of officers that are off-screen (not spawned on the field), for allies and enemies separately.
- An extra multiplier applies while they return to defend their main camp (`AllyDefendSpeed` / `EnemyDefendSpeed`).

#### Base capture speed `[BaseCapture]`
- How fast AI officers reduce the durability of a base off-screen, for allies and enemies separately (the player is not affected).

#### AI targeting `[AITarget]`
- `OfficerNearest=1`: after the officer that attacked it, an officer's AI targets the nearest enemy officer within `NearRange`.
- `StuckSeconds`: if an officer keeps a target it cannot reach and stands still, that target is skipped for a while.
- `NearIncludePlayer=0`: the player is not counted when looking for the nearest enemy officer (stops officers far behind from crowding around the player).
- `EnemyPlayerFirst`: lowers the chance that enemy AI looks for the player first, so enemies also fight allied officers and soldiers.

#### AI level and aerial actions `[AI]`
- `AllyLevelAdd` / `AllyLevelMin` / `EnemyLevelAdd` / `EnemyLevelMin`: AI level (0-15). Officers are already at the max, so this mainly affects soldiers.
- `AirRecoverChance`: chance that a juggled officer air-recovers (vanilla 0-50 % depending on AI level).
- Aerial actions (officers only): after an air recovery (`AirAfter…`) and when juggled without recovering (`AirStuck…`), chances for an aerial Musou, charge attack, normal attack and jump.

#### Enemy captain / soldier damage `[EnemyPower]`
- Damage multiplier for enemy base captains, roaming captains and soldiers (escorts and base soldiers). Officers are not affected.

#### Officer stats and gauges `[Status]`
- `GaugeMax`: max value of the gauges on the officer info screen (vanilla 1000), so stats above 1000 are visible.
- `StatMax`: stat cap (vanilla 1000, up to 30000). Stat-up items can raise stats above 1000.
- `StatRank`: minimum stat rank. Write a range like `1-6` to pick one per battle (makes both enemies and allies stronger).

#### Weapon affinity `[Affinity]`
- `FlinchAtDisadvantage=1`: enemies flinch from your attacks even when you are at an affinity disadvantage.

#### Allied HP display `[AllyHP]`
- `ShowCamp=1`: shows your main camp durability on the first line ("Base 321"; "本陣 321" on the Japanese version, "本阵 321" on the Chinese version).

### Fixes and improvements
- English / Chinese versions: auto save (detecting the month change) and the own/other country check of territory damage did not work because two addresses were missing. Fixed.
- Conquest mode: fixed the official bug where attacking a damaged territory also reduced the attacker's sortie slots (`FixSortieDamage`).
- Added a guard against the crash caused by broken officer motion command data (part of `CrashGuardMotion`).
- Fixed defense orders staying active after an army lost its main camp in invasion battles, which left the commander and others idle.
- `GaugeMax` now also applies to the third officer info screen.

### Known limits
- The **attack frequency** of enemy captains and soldiers cannot be changed yet (only the damage multiplier works).
- Only **off-screen** officers return to the main camp faster. Officers on the field move at normal speed.
- The camera does not follow automatically during auto battle.
- Auto save waits until you are back on the strategy menu. Events and invasion reports at the start of a month come first.
