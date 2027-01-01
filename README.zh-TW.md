# 真・三國無雙7 Empires Mod(dinput8.dll)

[日本語](README.ja.md) | [English](README.md) | **繁體中文**

這是 **真・三國無雙7 Empires**(Steam 版)的非官方 Mod。只需要一個 `dinput8.dll`,並以 `version.ini` 進行設定。可以修正遊戲原有的錯誤、防止當機,也能調整戰鬥平衡、AI 的行為與畫面配置。還有把玩家的操作交給 AI 的「自動戰鬥」。

#第一次使用此 Mod 遊玩時,建議先保持下載的 `version.ini` 中設定的數值不變,玩過一次。

#作者喜歡以高難度遊玩。此 Mod 會提升遊戲整體的品質,並提高難度。

- 已知錯誤與不修正的規格

由於更改了 HUD UI 的位置,
爭霸模式開始時的部分選項位置會有些偏移,武器說明也可能被加成數值蓋住而不易閱讀。這些是規格變更造成的影響,對遊戲沒有問題,因此不會修正。

修改遊戲核心的要求只接受提案,不會加入(只有在作者自己遊玩時覺得不方便的情況才會加入)。

這是 **真・三國無雙7 Empires**(Steam 版)的非官方 Mod。只需要一個 `dinput8.dll`,並以 `version.ini` 進行設定。可以修正遊戲原有的錯誤、防止當機,也能調整戰鬥平衡、AI 的行為與畫面配置。還有把玩家的操作交給 AI 的「自動戰鬥」。

下載此檔案時,Windows 可能會將其偵測為病毒,但這是誤判。請在 Windows Defender 中允許此檔案。本 Mod 在 GitHub 上開放原始碼,並以非惡意的程式碼製作。
DLL 使用的是只修改遊戲記憶體的功能,因此在線上病毒掃描網站上,部分防毒軟體也可能判定為「Trojan…」或「惡意…」等。

> **英文版與繁體中文版目前為測試版。** 日文版已經測試過很多次,但英文版和繁體中文版的測試次數還很少。如果發現問題,請回報(請參閱[回報問題](#回報問題))。

自上次發布以來的變更請參閱 [RELEASE_NOTES.zh-TW.md](RELEASE_NOTES.zh-TW.md)。

## 支援的版本

DLL 會讀取 `Launch.exe` 的建置時間戳記,自動使用對應版本的位址。同一個 `dinput8.dll` 和 `version.ini` 可用於三個版本。

| 版本 | Launch.exe 建置時間戳記 |
|---|---|
| 日文版 1.0.5.0 | `0x56CEA82C` |
| 英文版 | `0x56CE9E3F` |
| 繁體中文版 | `0x56CEAB10` |

如果是其他的 `Launch.exe`,DLL 不會做任何修改,只會在 `mod_log.txt` 寫入 `[停止]`,遊戲會正常執行。

## 安裝方法

1. 下載 `dinput8.dll` 與 `version.ini`。要使用追加地圖時,也請從 Releases 下載 `dynasty-warriors-8-empires-mod-maps.zip`(地圖檔案,約 1.4GB)並解壓縮。
2. 把 `dinput8.dll` 與 `version.ini` 放到遊戲資料夾(`Launch.exe` 所在的位置)。
   例如:`C:\Program Files (x86)\Steam\steamapps\common\Dynasty Warriors 8 - Empires\`
3. 要使用追加地圖(見下方「追加地圖・連戰」)時,把解壓縮後的 `data` 資料夾直接疊放到遊戲資料夾(`.bin` 檔會放進 `data\dlc\data\`,不會覆蓋遊戲原有的檔案)。
4. 要讓所有武器都能輕功・轉身時,也請解壓縮 Releases 的 `dynasty-warriors-8-empires-mod-moveset.zip`(武器的動作檔案 92 個),把其中的 `data` 資料夾直接疊放到遊戲資料夾(會放入 `data\moveset\`。不會改寫 `LINKDATA0.BIN`)。沒有這些檔案 mod 也能運作。
5. 要使用工具(`DW8E_BgmEdit.pyw` / `DW8E_EditBushouEditor.pyw`)時,放到遊戲資料夾(見下方「工具」)。
6. 照平常的方式啟動遊戲。

**更新:** 替換 `dinput8.dll`。`version.ini` 可以換成新的,或是把新的區段加到自己的 ini 中(沒有寫的項目會維持遊戲原始狀態)。

**解除安裝:** 刪除 `dinput8.dll` 即可(也可以一併刪除 `version.ini`)。如果有使用異性零件・擴大體型段數的編輯武將,請先用武將編輯器修正或刪除(沒有 mod 時讀取會當機)。

請不要同時使用會修改相同位置的 Cheat Engine 腳本。如果 DLL 發現某個位置已經被其他程式修改,就不會啟用該功能,並在記錄中寫入 `[中止]`。

## 功能

所有功能都可以在 `version.ini` 中開啟、關閉或調整(檔案內的說明為日文與英文)。

### 錯誤修正・防止當機

| 區段 | 說明 |
|---|---|
| `[Mod]` StealPatch | 修正欄位不足時,我方武將不出現在戰場上的問題 |
| `[Mod]` UniqueModelBoxes | 增加可同時以專屬外觀出場的編輯武將・固有武將人數(原本 6 → 14) |
| `[Mod]` LoadTableGuard | 防止武將讀取表(90 筆)滿載時當機 |
| `[Mod]` CrashGuard… | 防止遊戲原有錯誤造成的當機(包含武將動作指令資料損壞時的防護) |
| `[Mod]` RandomSeed | 修正遊戲亂數每次啟動都是相同順序,使自由模式的隨機武將等每次都一樣的問題 |
| `[Mod]` UniqueSwapMargin / UniqueNearRange | 替換專屬外觀時,優先顯示玩家附近的武將(`LoadTableSize` 請保持 90) |

### 士兵・護衛

| 區段 | 說明 |
|---|---|
| `[Mod]` AllyStrayZako / AllyEscort / EnemyEscort / EnemyLinkedZakoLevel | 是否讓我方的散兵與武將的護衛出現,並減少敵方護衛附帶的士兵 |
| `[Mod]` EnemyEscortRewrite / BaseEscortRewrite / RoamingEscortRewrite | 改寫敵方護衛(武將・據點兵長・遊擊隊長)的兵種 |
| `[EnemyPower]` | 敵方據點兵長・遊擊隊長・士兵造成傷害的倍率(不影響武將) |
| `[Reinforce]` / `[ReinforceConquest]` | 援軍到來的秒數與間隔(自由 / 爭霸分開)。自由模式中可在空的援軍欄位放入隨機武將(`AllyFill` / `EnemyFill`) |
| `[Mod]` EnemyOfficerEscortSize / EnemyBaseEscortSize / EnemyRoamingEscortSize | 敵方護衛一般士兵人數的倍率(`EscortSizeLimit` 為戰場人數上限)。戰場上有實體的人數總共只有 150 人,**不建議設為大於 1** |

### 戰鬥平衡・能力

| 區段 | 說明 |
|---|---|
| `[HpScale]` | 依 TypeID 設定 HP 倍率(減少受到的傷害 / 延長量表) |
| `[Affinity]` | 減弱武器相性不利時的慢動作、取消反擊的緩衝時間、相性不利時也能讓敵人硬直(`FlinchAtDisadvantage`) |
| `[Status]` | 武將資訊畫面量表的最大值(`GaugeMax`)、能力上限(`StatMax`,最大 30000)、能力強化的階段(`StatRank`,也可以寫成 `1-6` 這樣的範圍)。`StatRankDefense=0` 不提升防禦力 |
| `[Stratagem]` | 秘計的冷卻時間(自己 / 我方 AI / 敵方)、AI 的等待時間與點數回復、效果時間、對我方有效的範圍、自己的秘計量表最大值 |
| `[StratagemOverride]` | 依秘計種類設定冷卻時間與效果時間的倍率(ini 中列出了所有秘計的編號與名稱) |
| `[WeaponAffinity]` | 各武器適性(★)的攻擊加成(原始 2 / 5 / 7 / 10)。也可以只對玩家 |
| `[StratagemParam]` / `[StratagemInfo]` / `[StratagemShotParam]` | 直接改寫秘計定義的數值(效果種類・時間・強度・消耗・冷卻・AI 使用機率・大規模秘計撤退的部隊數・是否對友軍有效等,進階使用者)。原始數值會寫到 `DW8E_StratagemParam_Default.txt` |
| `[StratagemAI]` | 解鎖無法使用的秘計「絆」「集中射擊」(`Unlock`)、據點急襲・據點佔領奪取的據點數(`BaseRaidCount` / `BaseSeizeCount`)、召集的人數(`SummonCount`)、讓對友軍有效的秘計只作用於自己以外的友軍(`AlliesOnly`) |
| `[Rescue]` | 接近 HP 偏低的我方武將時回復其 HP(「救援○○」) |
| `[Mod]` OfficerDamageToUnique / Generic / Edit | 武將受到 AI 武將攻擊時的傷害倍率(依受傷方的種類)。調查發現無雙武將受到的傷害是編輯武將的一半 |
| `[Chaos]` | 進入戰場時,自己的 2 把武器從所有種類中隨機決定(`RandomWeapon`,強度用 `RandomWeaponTier`) |
| `[OfficerMorale]` / `[OfficerPower]` | 依武將(Owner 編號 `ID…`)・依 TypeID(`T…`)決定戰場開始時的戰意(0~4)與畫面外戰鬥的強度倍率。寫成 `2-4` 時每場戰鬥隨機 |
| `[Move]` | 奔跑時移動速度的倍率(自己・我方・敵方) |
| `[HpScale]` Side | 讓各行只套用在我方或敵方(`Side=ally` / `enemy` / `all`) |

### AI・戰場

| 區段 | 說明 |
|---|---|
| `[AI]` | AI 強度(我方・敵方分開)、空中受身的機率,以及受身後或持續被打飛時使出空中無雙・蓄力攻擊・攻擊・跳躍的機率。持續在空中被打時以受身・空中無雙脫離(`AirEscape…`,大幅被打飛時也有效) |
| `[AITarget]` | 武將的 AI 鎖定附近的敵方武將、排除到不了的對象、減少敵方 AI 只鎖定玩家的情況 |
| `[BaseCapture]` | AI 武將在畫面外削減據點耐久力的速度(我方・敵方分開) |
| `[OffscreenMarch]` | 畫面外武將的進軍速度(我方・敵方分開),以及回防本陣時的速度 |
| `[MainCamp]` | 敵方武將靠近本陣時,讓該軍的武將防守本陣(我方・敵方分開)。也可以設定為回防途中不被拖住 |
| `[AutoBattle]` | **自動戰鬥**。F8 開啟 / F10 關閉(也可以同時按手把按鍵)。AI 會進軍、壓制、防守本陣、攻擊、防禦與使用無雙。開啟期間可以減少受到的傷害 |
| `[AutoBattle]` DamageScale | 自動戰鬥中玩家造成傷害的倍率 |
| `[AI]` Aggressive… / CloseIdle… / …GuardHoldMs / ReactGuard… / ReactAfter… | 跳過「觀望」的積極 AI、被貼身時的行動、解除防禦前的延遲、對對手攻擊的防禦與之後的行動 |
| `[AI]` AffinitySwitchAlly / AffinitySwitchEnemy / AISwitch | 我方・敵方武將也依相性切換武器。冷卻與切換前的延遲可寫成 `10000-25000` 這樣的範圍而隨機(避免同時一起切換)。不讓 AI 使出切換攻擊,或換成別的動作(試驗) |
| `[AITarget]` SkipDeadTarget / EscortNearRange | 不持續瞄準倒下的對象。護衛要請帶著的武將瞄準附近的敵方武將 |
| `[ADSC]` | 依攻擊方 TypeID 設定 AI 造成傷害的倍率(也可分為「對玩家, 對武將, 對士兵・兵長」)。適用於 AI 之間的攻擊太弱、無雙也打不倒據點兵長等情況 |
| `[AI]` LargeStratagemIgnoreSituation… / StratagemBaseNeed… / LargeStratagemAfterSec / LargeStratagemIntervalSec | 移除大規模秘計的「戰況」條件(敵方只用同一個或不用時)、所需據點數的倍率、開始使用的時間與思考間隔 |
| `[Mod]` MusouOnly1 / BlockMusouConds | 讓所有人(或只限 AI・只限玩家)只能用無雙1 |
| `[AutoBattle]` UseStratagem / AffinitySwitch / UnstuckAttack | 自動戰鬥中使用秘計、依相性按 R1 切換武器、卡住時也使出通常攻擊 |
| `[MainCamp]` OnlyWhenReachable | 據點沒有連到本陣時,不回去防守本陣 |
| `[Situation]` | 以兵力比重新決定戰鬥開始時的據點分配(`TroopRatio`,例如極度劣勢的戰鬥) |
| `[Base]` / `[BaseUpgrade]` / `[BaseEffect]` | 據點種類與 Lv 的隨機、本陣・副本陣的 Lv、據點耐久力的倍率、據點強化的費用、攻擊・防禦・補給據點的效果數值。把本陣移到其他據點(`MainCampMove`) |
| `[StageRule]` | 各戰場的規則:不防衛本陣(`NoCampDefend`)、武將持續攻擊最近的敵方武將(`Assault`)、再出擊的秒數(`Respawn編號`) |
| `[AICombo]` | AI 武將從普通攻擊途中派生出蓄力攻擊・衝刺攻擊(無影腳)・EX 攻擊・無雙・覺醒(連段每段的機率 `Step1`~`Step6`)。受到攻擊時轉身(`TenshinPct`)。不會用在玩家身上 |
| `[BaseCapture]` InBaseKill | 在敵方據點中打倒士兵時,依同據點中我方武將人數增加耐久力的減少量 |
| `[ADSC]` AllyDifficulty / SoldierPersons | 依難易度對我方 AI 的傷害再乘上倍率。把委託戰的野盜等當作「士兵」 |
| `[AiWeapon]` | 依 Lv 決定 AI 武將的武器(自由模式的侵攻・防衛。不變更玩家) |

### 操作・鎖定目標

| 區段 | 說明 |
|---|---|
| `[Target]` LockButton | **按下搖桿**鎖定附近的敵方武將,再按一次解除(`1` = 按下右搖桿 R3、`2` = 按下左搖桿 L3,XInput 手把) |
| `[Target]` SwitchInput | 鎖定中按住防禦(L1)並把搖桿往下撥,切換到下一個對手(`1` = 左搖桿、`2` = 右搖桿) |
| `[Target]` FaceTarget / FaceTargetAI / LockCamera | 持續面向目標(只在防禦中 / 一律 / 只在攻擊・防禦時)。敵我 AI 也會面向對手。讓鏡頭轉向目標、仰望被打上空的目標(`LockCamera`)。與對手幾乎重疊時不調整方向(`FaceMinDistance`,防止原地高速旋轉) |
| `[Target]` DoubleTapGuard | 舊的操作:按兩下防禦(L1)鎖定。因連續受身會解除鎖定,現在設為 `0`(不使用) |

### 道具・武器

| 區段 | 說明 |
|---|---|
| `[Drop]` | 爭霸模式的戰場上士兵也會掉落道具(`ConquestDrop`)、掉落機率(`DropChance`)、部隊所有人都會抽選(`AllMembers`)。武將掉落武器的機率(泛用 `WeaponDropChance` / 專屬 `UniqueWeaponDropChance`)、爭霸中也掉落武器(`ConquestWeapon`)、任何擊倒方式都掉落(`WeaponDropAnyKill`) |
| `[BonusItem]` | 特典道具的數值:真・朱雀翼 / 真・白虎牙 / 真・玄武甲、步光之劍、魚鱗甲・干將 |
| `[Item]` | 無雙量表最多 4 條(`MusouBarMax`,測試中)。裝備定風珠時隨時能按 L1 受身(`UkemiAnytime`)。在沒有受身入口的被打動作(大幅被打飛・被打上空)加入定風珠的受身(`UkemiAddActions`) |
| `[ItemParam]` | 直接改寫裝備道具・特典道具的效果數值(進階使用者) |
| `[PickupItem]` | 撿取回復道具的回復量(也可隨機)、有名字 / 無名對手掉落道具的權重、強化道具的秒數 |
| `[ItemEquip]` | 在準備畫面自動裝備道具。換武將也沿用前一位的裝備(`Carry`) |
| `[Chaos]` FixedWeapon | 把自己的武器固定為擅長武器中指定順位的武器(連戰用的 `…Raid` 也有) |
| `[Conquest]` RestoreStratagems | 戰鬥後放回委託戰中被拿掉的秘計 |

### 畫面

| 區段 | 說明 |
|---|---|
| `[Message]` | 畫面中央的訊息條(「向敵軍本陣進軍…」等)與左側對話視窗的位置 |
| `[Map]` | 在地圖切換中加入「隱藏」,周邊地圖的位置與大小 |
| `[AllyHP]` | 在畫面左側顯示我方武將的名字與 HP(F9 切換)。也可以在最上方顯示自己本陣的耐久力(`ShowCamp`) |
| `[Hud]` | 移動畫面元件(自己的量表・指令框・K.O.COUNT・地圖・戰況量表・連擊數・敵方武將的量表・據點耐久力框)的位置。在畫面下方顯示強化(道具・秘計)的剩餘時間(`BuffTime`)。以文字顯示無雙量表的條數與 HP 數值(`PlayerInfo`,F9)。讓自己與敵方武將的 HP 量表超過最大 HP 1000 繼續延長(`HpBar…` / `TargetBar…`) |
| `[Hud]` EnemyStratagemCountOffset | 移動敵方大規模秘計發動前倒數數字的位置 |
| `[Camera]` | 一般時・防禦時鏡頭的距離與角度(FOV) |
| `[Camera]` WallCollision | 關閉鏡頭對牆壁・設置物的碰撞(靠牆時鏡頭也不會停住) |
| `[Hud]` TargetHP / TargetLevel / PlayerInfoLevel | 顯示鎖定中敵方武將的 HP 數值・Lv,以及自己的 Lv |
| `[Text]` | 以編號替換遊戲文字(秘計的名稱・說明等。戰場上的秘計欄還不會改變) |
| `[RawValue]` | 測試中的數值(進階使用者) |
| `[Hud]` TargetOwner / `[AllyHP]` ShowOwner | 顯示目標武將的 Owner・TypeID・戰意,以及我方清單名稱旁的 Owner(查詢 `[OfficerMorale]` / `[OfficerPower]` 的編號時) |
| `[Hud]` NoticeY / NoticeFontSize | 畫面上方通知(秘計的恢復・救援等)的位置與文字大小 |
| `[Camera]` PitchReturn / AirFollow / DownPullBack | 不拉回用右搖桿調整的上下角度、被打飛到空中時往下看、越往下看鏡頭越遠 |

### 戰場環境・畫質

| 區段 | 說明 |
|---|---|
| `[Weather]` | 戰鬥中隨時間改變天候(晴・雨・雪・強風・暴風雨・暴風雪)與白天・夜晚。可以設定間隔(分鐘)與各天候出現的比重 |
| `[Display]` | 景深(模糊)的強度・關閉(`DepthOfField`,F11 與原始狀態切換)、異向性過濾(`Anisotropy`) |
| `[Frame]` | 在 `mod_status.txt` 寫入畫格間隔(平均・最大・延遲次數)(`Stats`)、更精細的畫格等待(`PreciseWait`) |

### 爭霸模式

| 區段 | 說明 |
|---|---|
| `[Conquest]` ExpBattle / ExpCommand / ExpMission | 從戰場回來時・指令(訓練等)・戰場任務所得經驗值的倍率。也可以加上隨機浮動(`…Random`) |
| `[Conquest]` Max… / EnemyMax… | 物資・兵力・金錢的上限(本國 / 其他國家) |
| `[Conquest]` Command… / Request… / Income… / EnemyIncome… | 指令・武將委託的報酬・每月收入所得物資・兵力・金錢的倍率與隨機浮動 |
| `[Conquest]` ExecuteChance | AI 君主處斬被俘武將的機率(其餘釋放) |
| `[Conquest]` DeathTroops / DeathChance | 兵力少於 `DeathTroops` 時被擊敗的武將,以 `DeathChance` % 的機率戰死(不改變再出擊的規則) |
| `[CommandCost]` / `[CommandSuccess]` | 各指令(含外交)的花費(物資・兵力・金錢)與成功率。`CommandLog=1` 會在 `mod_log.txt` 寫出指令的編號 |
| `[Conquest]` InvasionChance / InvasionChanceMul | AI 國家每月計畫侵攻的機率(固定 %,或對原始機率的倍率) |
| `[Conquest]` TerritoryDamageMin/Max / EnemyTerritoryDamageMin/Max | 襲擊・侵攻時增加的地區損壞度的隨機倍率(本國地區 / 其他國家地區) |
| `[Conquest]` FixSortieDamage | 修正官方錯誤:攻入已損壞的地區時,連**進攻方**的出擊人數也會減少 |
| `[Conquest]` AllianceMonths / AllianceMonthsMax | 同盟的期間(月)。可固定或隨機(例: 6〜12) |
| `[Conquest]` HideDamageForecast | 不顯示地區資訊的「損害預測」(損壞度設為隨機時使用) |
| `[Conquest]` AllyGrowth / EnemyGrowth | 自己以外武將(本國 / 其他國家・在野)的功績增加倍率 |
| `[Conquest]` FatigueAdd / FatigueMul / FatigueStat / FatigueStat2 | 從戰場回來時增加的疲勞量,以及疲勞造成能力下降的 % |
| `[Conquest]` StageMap | 替換爭霸地區的戰場。寫成 `7:29|144|151@50` 這樣可從多個候補中選擇,`@` 後面是替換的機率(%)。也能使用追加地圖 |
| `[Conquest]` SameSexMarriage | 不論性別都能告白・結婚 |
| `[Conquest]` FamilyExtra / FamilySpouseMax / FamilySwornMax / FamilyMark | 配偶・義兄弟的欄位滿了之後仍會出現告白・義兄弟請求(追加的家人由 Mod 依存檔記住,下野等時也會跟隨)。人數上限、名字前的記號 |
| `[Conquest]` CompanionLvFix | 因背叛等跟隨而來的武將原本是 Lv 1,改為與玩家相同的 Lv |
| `[AutoSave]` | 月份變更時(從戰場回來時也是)自動快速存檔,並在 `Savedata\ModAutoSave` 保留附日期時間的備份。`BlockSoftReset` 可以只在爭霸模式中、或一律阻止軟重置(Space + Delete / Start + Select) |
| `[ConquestParam]` | 直接改寫爭霸的固定數值表(進階使用者) |
| `[Conquest]` StageMapTypes | `StageMap` 要替換的戰鬥種類(預設 = 委託戰以外) |

### 自由模式

| 區段 | 說明 |
|---|---|
| `[FreeMode]` Random… | 出擊武將的隨機是否包含 無雙武將 / 泛用武將 / 編輯武將 |
| `[FreeMode]` RequestOfficer | 把委託戰固定的「旅團長」換成其他武將(試驗) |
| `[FreeMode]` ExtraStages / StageMap / StageName… | 在戰場清單加入前作的許昌(護衛)・洛陽(暗殺)與追加地圖、替換地區的戰場、清單中的名稱 |
| `[FreeMode]` RandomStage | 隨機設定的戰場也包含追加的戰場 |
| `[FreeLevel]` | 準備畫面的 Lv 選項(6 個)與「隨機」的 Lv(例 `55-99`,畫面會顯示「隨機 55~99」) |
| `[Raid]` NoStratagems / KillHeal / Items | 連戰中禁止的秘計、打倒敵將時全回復、連戰的裝備道具 |

### 武器的招式・動作

| 區段 | 內容 |
|---|---|
| `[Moveset]` Replace | **所有武器都能輕功・轉身**(需要 Releases 的 moveset zip)。輕功依武器類別使用 刀・棍・弓・雙杖 的動作,轉身使用龍槍的動作。也包含本作追加的武器與主武器自前作改變的武器 |
| `[Action]` DashCancel / DashCancelAI / AiLandAttack | 沒有無影腳的武器在蓄力攻擊中(與空中蓄力攻擊著地時)按 □ 使出衝刺攻擊。AI 武將也可以。AI 著地時按 □ 的機率 |
| `[Action]` DashMotionByWeapon | 依武器種類改變蓄力中 □ 的去向(例 `53:952,65:1038`) |
| `[Action]` Tenshin | 也修正了倒下的武將一直轉身、不會消失的遊戲原本的錯誤 |

### 編輯模式

| 區段 | 內容 |
|---|---|
| `[Edit]` BlockUpload | **安裝 mod 期間停用編輯資料的上傳(武將・軍隊・劇本)**(預設 1)。防止沒有 mod 的玩家下載用 mod 製作的武將後當機或損壞。可以下載 |
| `[Edit]` CrossGender / CrossArmor | 在零件(頭髮・裝飾・輪廓・眼・鼻・口)與防具的清單中加上異性的項目。男女零件請勿混用,統一為同一性別 |
| `[Body]` | 擴大體型滑桿的段數(頭・胖瘦・身高・手臂・腰・胸) |
| `[Edit]` Warning | 進入編輯畫面時顯示下面的注意事項 |

**注意:** 裝上異性零件或擴大體型段數後儲存的武將,在沒有 mod 時讀取會使遊戲當機(沒有 mod 時無法刪除)。移除 mod 前請用武將編輯器修正或刪除。隨附的 ini 中這 3 項(`CrossGender` / `CrossArmor` / `[Body]`)是關閉的。

### BGM

| 區段 | 內容 |
|---|---|
| `[BgmTable]` | 改寫曲子表(新增・替換曲子,戰場 / 軍略 / 兩者 / 不顯示)。曲名為 `[Text]` 18579 + 曲子。**請勿使用曲子 617~646,那是遊戲電影用的曲子**(新增的曲子用 647~699) |
| `[BgmRandom]` | 播放畫面的曲子(選單・編輯模式・軍略等)時從候選中挑選代替。用按鍵換下一首(`NextKey`) |
| `[StageRule]` Bgm編號 | 曲子選擇為「初期設定曲」時在該戰場播放的曲子 |

### 追加地圖・連戰

| 區段 | 說明 |
|---|---|
| `[FreeMode]` MapPort | 將真・三國無雙7 猛將傳等的 23 張地圖當作戰場 143〜165 遊玩(需要 `data\dlc\data` 的檔案)。名稱以 `StageName143` 等設定 |
| `[Raid]` | **連戰(勝ち抜き)**:把自由模式突襲劇本清單中的「一蓮托生」改為戰場 165 的連戰。敵方武將一個一個出現,每打倒一人就變強。時間限制(`TimeLimit`)、打倒人數(`Count`)、特典點數。場上的敵將總是瞄準玩家(`ChasePlayer`)、`StatRankStepDefense=0` 不提升防禦力 |
| `[StageRule]` | 在狹窄的地圖(164)讓武將不回本陣而持續進攻、再出擊秒數等(見「AI・戰場」) |
| `[Sound]` UnlockBgm / `[BgmTable]` | 讓有資料卻無法選擇的曲子能在戰場・爭霸的選曲中使用。`[BgmTable]` 改寫曲目表(進階;自行準備 `RES\B00ddd.bin` 時) |

隨附的 `version.ini` 是作者實際遊玩時的設定(開啟了許多功能。已移除作者個人加入的 BGM・曲名,以及可能製作出沒有 mod 就會當機之武將的編輯功能)。把數值改回說明中寫的原始值,該部分就會恢復原狀。

**目前無法使用的項目:** `[Display]` `Width` / `Height`、`[Debug]` 的調查用項目(`DumpText` / `DemoSeconds` / `WatchResetKey` 以外,包含 `OnlineJoinTest` / `OnlineHostTest`)、`[StratagemAI]` `Use`(暫緩中)、`[Camera]` `TerrainCollision`、`[EnemyPower]` 的 `…Difficulty` / `…AiRow`、`[Mod]` `LoadTableSize` 大於 90(會當機)。ini 中也標有「These don't work now」。請不要更改這些數值。

## 工具

兩者都以 Python 3(含 tkinter)執行。放到遊戲資料夾後按兩下即可。畫面文字有 日本語 / English / 繁體中文,會依遊戲的版本自動選擇(可用上方選單的 Language 變更)。

### DW8E_BgmEdit.pyw(BGM 工具)

在畫面上編寫 `version.ini` 的 `[BgmTable]` / `[Text]` / `[BgmRandom]` / `[StageRule]`。**從 ogg 加入曲子的方法:**

1. 在清單中選擇空位(**建議 647~699**。617~646 是遊戲電影用的隱藏曲子,放入後電影中會同時播放兩首曲子)。
2. 按「從 ogg 製作…」選擇 Ogg Vorbis 檔案(建議 48000Hz。mp3・flac 等請先用 fre:ac 等轉成 Ogg Vorbis)。會建立 `RES\B00ddd.bin` 並設為該位置的檔案。也可以設定循環起點(秒)(0 = 從頭,-1 = 不循環)。
3. 決定分類(曲子選擇的分頁)・顯示位置(戰場 / 軍略 / 兩者 / 不顯示)・名稱・說明後,按「設定到此位置」。
4. 按「儲存(version.ini)」。重新啟動遊戲後就會出現在曲子選擇中。

畫面文字為日本語時名稱寫入 `[Text]`,English 時寫入 `[Text_EN]`,繁體中文時寫入 `[Text_CN]`。第一次儲存時會保留 `version.ini.bgm.bak`。各戰場的曲子・畫面曲子的隨機・分頁名稱也能用這個工具設定。

### DW8E_EditBushouEditor.pyw(武將編輯器 v1.13)

變更存檔(`SystemSave.dat` / `EditScenarioSaveNN.dat` / `QuickSave.dat` / `EmpireSaveNN.dat`)中武將的類型・生存方式・秘計・能力(也可隨機)。清單中有 Owner 欄位(`[OfficerMorale]` / `[OfficerPower]` 的編號)。

- 「mod 擴大的值」: 以 `[mod]` 標記找出含有 mod 數值(體型的段數・異性零件・異性防具)的武將,改回遊戲的範圍或從 SystemSave 刪除。**請在移除 mod 之前使用。**
- 請關閉遊戲後再儲存。原本的檔案會保留為 `原檔名.bak_日時`。
- 秘計・生存方式・類型的名稱維持日文(可在 `DW8E_EditNames.txt` 變更)。作者是用日文版的存檔確認的。

## 記錄檔

DLL 會在遊戲資料夾寫入以下檔案(內容為日文)。

| 檔案 | 內容 |
|---|---|
| `mod_log.txt` | 啟動記錄。`[OK] … を入れました` = 已啟用功能,`[中止]` = 無法啟用,`[設定で無効]` = 在 ini 中關閉,`[エラー]` = ini 的數值錯誤 |
| `mod_status.txt` | 各功能的次數等(每 30 秒更新) |
| `mod_crash.txt` | 只有在 `Launch.exe` 內當機時才會寫入 |

`mod_log.txt` 的第二行應該顯示 `中国語版 として動きます`(以中文版執行)。

## 回報問題

請建立 Issue,並附上:

- 遊戲版本(日文版 / 英文版 / 繁體中文版)
- `mod_log.txt`、`mod_status.txt`(如果有的話也附上 `mod_crash.txt`)
- 使用的 `version.ini`
- 發生問題時的情況(模式、地圖、戰鬥開始後多久等)

## 注意事項

- 本 Mod 為非官方的玩家自製 Mod,與 KOEI TECMO GAMES 無關。
- 只會修改遊戲執行期間的記憶體,不會修改 `Launch.exe` 或遊戲資料檔。
- 使用時請自行承擔風險。建議使用前先備份存檔。
- `[AutoSave]` 使用遊戲本身的快速存檔。會覆寫 `QuickSave.dat`,但不會動到一般的存檔欄位。
- 若不想在指令失敗或武將戰死後立刻重置,請將 `BlockSoftReset=1`(只在爭霸模式中阻止軟重置)與 `[AutoSave]` 一起使用。

## 作者

- **overmase**(主要)(https://steamcommunity.com/profiles/76561198400651705)
- **もりね**
- **絶対助けるマン**

## 授權

[MIT 授權條款](LICENSE)
