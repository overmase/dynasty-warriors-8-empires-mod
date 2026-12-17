# 真・三國無双7 Empires mod(dinput8.dll)

.exe側で動くmodは別々になりこちらに移行しました　https://github.com/overmase/dynasty-warriors-8-empires-AI-mod
357E Editorで作られたmodもあります、これは.exeで使うため,このmodのDLLと一緒に併用できます　このmodと両方入れて遊ぶと大分カオスになります おすすめです

**日本語** | [English](README.md) | [繁體中文](README.zh-TW.md)

**真・三國無双7 Empires**(Steam 版)の非公式 mod です。`dinput8.dll` 1つで動き、`version.ini` で設定します。ゲーム本来の不具合を直したり、クラッシュを防いだりします。戦いのバランスや AI の動き、画面の配置も調整できます。プレイヤーの操作を AI に任せる「オートバトル」もあります。

#このmodでゲームをプレイするとき最初はダウンロードした`version.ini`の設定されてる値はそのままで一度プレイすることをおすすめします

#作者は高い難易度で遊ぶのが好きです、このmodはゲーム全体の質を高め、難易度を上げます

- 既知のバグと直さない仕様

HUD UIの位置を変えているので
争覇モード開始時の選択項目の位置が一部ズレていたり武器の説明に補正が被って見にくかったり仕様による変更の影響でゲームに問題ないため直しません

ゲームコアを変更するリクエストは提案だけ受け付けていて、追加はしません(自分のゲームプレイで不便に思った時だけ)

**真・三國無双7 Empires**(Steam 版)の非公式 mod です。`dinput8.dll` 1つで動き、[`version.ini`] で設定します。ゲーム本来の不具合を直したり、クラッシュを防いだりします。戦いのバランスや AI の動き、画面の配置も調整できます。プレイヤーの操作を AI に任せる「オートバトル」もあります。

このファイルをダウンロードすると、Windowsがウイルスとして検出する場合がありますが、これは誤検出です。Windows Defenderのファイルを許可してくださいgithubにてオープンソースにしてあり,悪意のないコードを使ってmodを作っています
dllでゲーム内のメモリのみを変える機能を使っていてWeb Online Scanner でも一部のソフトからTrojan..や悪意のある..等という判定にもなってしまします

前回の公開からの変更は [RELEASE_NOTES.ja.md](RELEASE_NOTES.ja.md) を見てください。

## 対応している版

DLL が `Launch.exe` の作成日時の印を見て、版に合った場所を自動で使います。1つの `dinput8.dll` と `version.ini` で3つの版に対応しています。

| 版 | Launch.exe の作成日時の印 |
|---|---|
| 日本語版 1.0.5.0 | `0x56CEA82C` |
| 英語版 | `0x56CE9E3F` |
| 繁体字中国語版 | `0x56CEAB10` |

これ以外の `Launch.exe` の時は何も書き換えません。`mod_log.txt` に `[停止]` と書くだけで、ゲームは普通に動きます。

## 入れ方

1. `dinput8.dll` と `version.ini` をダウンロードします。追加マップを使う時は、Releases の `dynasty-warriors-8-empires-mod-maps.zip`(マップのファイル、約 1.4GB)もダウンロードして展開します。
2. `dinput8.dll` と `version.ini` をゲームのフォルダ(`Launch.exe` がある所)に置きます。
   例: `C:\Program Files (x86)\Steam\steamapps\common\Dynasty Warriors 8 - Empires\`
3. 追加マップ(下の「追加マップ・勝ち抜き」)を使う時は、展開した中の `data` フォルダを ゲームのフォルダにそのまま重ねて置きます(`data\dlc\data\` に `.bin` のファイルが入ります。ゲーム本来のファイルは上書きしません)。
4. いつもどおりゲームを起動します。

**更新する時:** `dinput8.dll` を入れ替えます。`version.ini` は新しい物に入れ替えるか、自分の ini に新しい区画を書き足してください(書いていない項目はゲーム本来のまま動きます)。

**外し方:** `dinput8.dll` を消してください(`version.ini` も消して構いません)。

同じ場所を書き換える Cheat Engine のスクリプトとは一緒に使わないでください。別の物で既に書き換えられている所を見つけると、DLL はその機能を入れずに、ログに `[中止]` と書きます。

## 機能

全ての機能は `version.ini` で入り切りや調整ができます(説明は日本語と英語で書いてあります)。

### 不具合の対策・クラッシュの守り

| 区画 | 内容 |
|---|---|
| `[Mod]` StealPatch | 枠が足りない時に味方武将が戦場に出てこない不具合の対策 |
| `[Mod]` UniqueModelBoxes | エディット武将・固有武将を同時に固有の見た目で出せる人数を増やす(ゲーム本来 6 → 14) |
| `[Mod]` LoadTableGuard | 武将の読み込みの表(90件)が満杯になって落ちるのを防ぐ |
| `[Mod]` CrashGuard… | ゲーム本来の不具合によるクラッシュの守り(武将の動きの命令のデータが壊れている時の守りを含む) |
| `[Mod]` RandomSeed | ゲームの乱数が起動ごとに同じ並びになり、フリーモードのランダム武将などが毎回同じになる不具合の対策 |
| `[Mod]` UniqueSwapMargin / UniqueNearRange | 固有の見た目の入れ替えで、プレイヤーの近くの武将を優先して見せる(`LoadTableSize` は 90 のままにしてください) |

### 兵・随伴

| 区画 | 内容 |
|---|---|
| `[Mod]` AllyStrayZako / AllyEscort / EnemyEscort / EnemyLinkedZakoLevel | 味方の野良雑魚兵や武将の随伴を出す・出さない、敵の随伴に付く雑魚兵を減らす |
| `[Mod]` EnemyEscortRewrite / BaseEscortRewrite / RoamingEscortRewrite | 敵の随伴(武将・拠点兵長・遊撃隊長)の兵の種類を書き換える |
| `[EnemyPower]` | 敵の拠点兵長・遊撃隊長・兵が与えるダメージの倍率(武将は対象外) |
| `[Reinforce]` / `[ReinforceConquest]` | 増援が来る秒と間隔(フリー / 争覇 別々)。フリーでは空いている増援の枠にランダムな武将を入れる(`AllyFill` / `EnemyFill`) |
| `[Mod]` EnemyOfficerEscortSize / EnemyBaseEscortSize / EnemyRoamingEscortSize | 敵の随伴の一般の兵の人数の倍率(`EscortSizeLimit` で戦場の人数の上限)。戦場に体を持って出られるのは全部で 150 人までなので、**1 より大きくするのはおすすめしません** |

### 戦いのバランス・能力

| 区画 | 内容 |
|---|---|
| `[HpScale]` | TypeID ごとの HP の倍率(受けるダメージを減らす / ゲージを伸ばす) |
| `[Affinity]` | 武器の相性で負けている時のスローを弱める、反撃の猶予を無くす、相性負けでも敵を怯ませる(`FlinchAtDisadvantage`) |
| `[Status]` | 武将情報の画面のゲージの最大値(`GaugeMax`)、能力の上限(`StatMax`、最大 30000)、能力の強化の段階(`StatRank`、`1-6` のように範囲も可)。`StatRankDefense=0` で防御力は上げない |
| `[Stratagem]` | 秘計の再使用までの長さ(自分 / 味方の AI / 敵)、AI の待ち時間・ポイントの回復、効果時間、味方に効く範囲、自分の秘計ゲージの最大値 |
| `[StratagemOverride]` | 秘計の種類ごとのクールタイム・効果時間の倍率(全部の秘計の番号と名前を ini に書いてあります) |
| `[WeaponAffinity]` | 武器の適正(★)ごとの攻撃の補正(ゲーム本来 2 / 5 / 7 / 10)。プレイヤーだけにもできる |
| `[StratagemParam]` / `[StratagemInfo]` / `[StratagemShotParam]` | 秘計の定義の値(効果の種類・時間・強さ・コスト・クールタイム・AI が使う確率・大規模秘計で撤退する部隊の数・味方に効くか など)を直接書き換える(上級者向け)。元の値は `DW8E_StratagemParam_Default.txt` に書き出されます |
| `[StratagemAI]` | 使えなかった秘計「絆」「集中射撃」の解禁(`Unlock`)、拠点急襲・拠点占拠で取る拠点の数(`BaseRaidCount` / `BaseSeizeCount`)、召集で呼ぶ人数(`SummonCount`)、味方にも効く秘計を自分以外の味方だけにする(`AlliesOnly`) |
| `[Rescue]` | HP が少ない味方の武将に近づくと HP を回復する(「○○を救援」) |
| `[Mod]` OfficerDamageToUnique / Generic / Edit | 武将が AI の武将から受けるダメージの倍率(受けた側の種類ごと)。調べでは無双武将の受けるダメージはエディット武将の半分でした |
| `[Chaos]` | 戦場に入った時、自分の武器 2 本を全種類からランダムにする(`RandomWeapon`、強さは `RandomWeaponTier`) |

### AI・戦場の動き

| 区画 | 内容 |
|---|---|
| `[AI]` | AI の強さ(味方・敵別々)、空中で受け身を取る確率、受け身の後・飛ばされ続けた時に空中無双・チャージ攻撃・攻撃・ジャンプを出す確率。空中でやられ続けたら 受身・空中無双で抜ける(`AirEscape…`、大きく吹き飛ぶ時にも効きます) |
| `[AITarget]` | 武将の AI が近くの敵の武将を狙う、届かない相手を外す、敵の AI がプレイヤーばかり狙うのを減らす |
| `[BaseCapture]` | 画面の外で AI の武将が拠点の耐久力を減らす速さ(味方・敵別々) |
| `[OffscreenMarch]` | 画面の外の武将の進軍の速さ(味方・敵別々)、本陣を守りに戻る時の速さ |
| `[MainCamp]` | 本陣の近くに敵の武将が来たら、その軍の武将に本陣を守らせる(味方・敵別々)。戻る途中で足止めされないようにもできる |
| `[AutoBattle]` | **オートバトル**。F8 で入れる / F10 で切る(パッドのボタンの同時押しも可)。進軍・制圧・本陣の防衛・攻撃・ガード・無双を AI が行う。オートの間は受けるダメージを減らせる |
| `[AutoBattle]` DamageScale | オートバトル中に プレイヤーが与えるダメージの倍率 |
| `[AI]` Aggressive… / CloseIdle… / …GuardHoldMs / ReactGuard… / ReactAfter… | 「様子見」を飛ばす攻撃的な AI、密着された時の行動、ガードを解くまでの遅れ、相手の攻撃へのガードとその後の行動 |
| `[AI]` AffinitySwitchAlly / AffinitySwitchEnemy / AISwitch | 味方・敵の武将も相性を見て武器を切り替える。クールタイムと切り替えまでの遅れは `10000-25000` のように範囲で書くとランダム(一斉に切り替えて来ないように)。AI の切り替え攻撃を出さない・別の動きにする(試験) |
| `[AITarget]` SkipDeadTarget / EscortNearRange | 倒れた相手を狙い続けない。護衛要請で連れた武将が近くの敵の武将を狙う |
| `[ADSC]` | AI が与えるダメージの倍率を 当てた側の TypeID ごとに(「プレイヤーへ, 武将へ, 兵・兵長へ」で別々にも)。AI どうしの攻撃が弱く 無双で拠点兵長を倒せない時などに |
| `[AI]` LargeStratagemIgnoreSituation… / StratagemBaseNeed… / LargeStratagemAfterSec / LargeStratagemIntervalSec | 大規模秘計の「戦況」の条件を外す(敵が同じ大規模秘計しか使わない・使わない時に)、要る拠点の数の倍率、使い始める時間と考える間隔 |
| `[Mod]` MusouOnly1 / BlockMusouConds | 全員(または AI だけ・プレイヤーだけ)を 無双1 だけにする |
| `[AutoBattle]` UseStratagem / AffinitySwitch / UnstuckAttack | オートバトル中に秘計を使う、相性を見て R1 で武器を切り替える、引っかかった時に通常攻撃も出す |
| `[MainCamp]` OnlyWhenReachable | 本陣まで拠点がつながっていない時は 本陣を守りに戻らない |
| `[Situation]` | 戦闘の始めの拠点の割り振りを 兵力の比で決め直す(`TroopRatio`、超劣勢の戦いなど) |
| `[Base]` / `[BaseUpgrade]` / `[BaseEffect]` | 拠点の種類と Lv のランダム、本陣・副本陣の Lv、拠点の耐久力の倍率、拠点強化のコスト、攻撃・防御・補給拠点の効果の値。本陣を別の拠点へ移す(`MainCampMove`) |
| `[StageRule]` | 戦場ごとの決まり: 本陣の防衛をしない(`NoCampDefend`)、武将が近くの敵の武将を攻め続ける(`Assault`)、再出撃までの秒(`Respawn番号`) |

### 操作・ターゲット

| 区画 | 内容 |
|---|---|
| `[Target]` LockButton | **スティックの押し込み**で 近くの敵の武将をターゲット、もう一度押すと外す(`1` = 右スティック押し込み R3、`2` = 左スティック押し込み L3、XInput のパッド) |
| `[Target]` SwitchInput | ターゲット中に ガード(L1)を押しながらスティックを下へはじくと 次の相手へ切り替える(`1` = 左スティック、`2` = 右スティック) |
| `[Target]` FaceTarget / FaceTargetAI / LockCamera | ターゲットの方を向き続ける(ガード中だけ / いつも / 攻撃・ガードの間だけ)。敵・味方の AI も相手の方を向く。カメラを相手へ向ける・打ち上げられた相手を見上げる(`LockCamera`)。相手とほぼ重なっている時は向けない(`FaceMinDistance`、その場で高速に回るのを防ぐ) |
| `[Target]` DoubleTapGuard | 前の版の操作: ガード(L1)の二度押しでターゲット。受身の連打で外れるので 今は `0`(使わない)にしてあります |

### アイテム・武器

| 区画 | 内容 |
|---|---|
| `[Drop]` | 雑魚が争覇の戦場でもアイテムを落とす(`ConquestDrop`)、落とす確率(`DropChance`)、隊の全員が抽選する(`AllMembers`)。武将が武器を落とす確率(汎用 `WeaponDropChance` / 固有 `UniqueWeaponDropChance`)、争覇でも武器を落とす(`ConquestWeapon`)、どの倒し方でも落とす(`WeaponDropAnyKill`) |
| `[BonusItem]` | 特典アイテムの値: 真・朱雀翼 / 真・白虎牙 / 真・玄武甲、歩光之剣、魚鱗甲・干将 |
| `[Item]` | 無双ゲージを 4 本まで(`MusouBarMax`、試験中)。定風珠でいつでも L1 で受身(`UkemiAnytime`)。受身の入口が無い やられ(大きく吹き飛ぶ・打ち上げ)にも 定風珠の受身を足す(`UkemiAddActions`) |
| `[ItemParam]` | 装備アイテム・特典アイテムの効果の値を直接書き換える(上級者向け) |

### 画面

| 区画 | 内容 |
|---|---|
| `[Message]` | 真ん中の帯(「敵本陣へ進軍し…」など)と左の会話の窓の位置 |
| `[Map]` | 地図の切り替えに「非表示」を足す、周辺地図の位置と大きさ |
| `[AllyHP]` | 味方の武将の名前と HP を画面の左端に出す(F9 で入り切り)。一番上に自分の本陣の耐久力も出せる(`ShowCamp`) |
| `[Hud]` | 画面の部品(自分のゲージ・命令の枠・K.O.COUNT・地図・戦局のゲージ・連撃数・敵の武将のゲージ・拠点の耐久力の枠)の位置をずらす。強化(アイテム・秘計)の残り時間を画面の下に出す(`BuffTime`)。無双ゲージの本数と HP の数値を文字で出す(`PlayerInfo`、F9)。自分と敵の武将の HP ゲージを最大HP 1000 より先まで伸ばす(`HpBar…` / `TargetBar…`) |
| `[Hud]` EnemyStratagemCountOffset | 敵の大規模秘計の発動までの数字の位置をずらす |
| `[Camera]` | 通常時・ガード時のカメラの距離と角度(FOV) |
| `[Camera]` WallCollision | カメラの壁・設置物の当たり判定を切る(壁ぎわでもカメラが止まらない) |
| `[Hud]` TargetHP / TargetLevel / PlayerInfoLevel | ターゲットした敵の武将の HP の数・Lv、自分の Lv を出す |
| `[Text]` | ゲームの文を番号で置き換える(秘計の名前・説明など。戦場の秘計の欄はまだ変わりません) |
| `[RawValue]` | 試験中の数値(上級者向け) |

### 戦場の環境・画質

| 区画 | 内容 |
|---|---|
| `[Weather]` | 戦闘中、時間がたつと天候(晴・雨・雪・強風・嵐・吹雪)と昼・夜が変わる。間隔(分)と天候の出やすさを決められる |
| `[Display]` | 被写界深度(ぼかし)の強さ・消す(`DepthOfField`、F11 でゲーム本来と切り替え)、異方性フィルタ(`Anisotropy`) |
| `[Frame]` | フレームの間隔(平均・最大・遅れた回数)を `mod_status.txt` に書く(`Stats`)、細かいフレームの待ち(`PreciseWait`) |

### 争覇モード

| 区画 | 内容 |
|---|---|
| `[Conquest]` ExpBattle / ExpCommand / ExpMission | 戦場から帰った時・コマンド(訓練など)・戦場のミッションで入る経験値の倍率。乱数でばらつかせることもできる(`…Random`) |
| `[Conquest]` Max… / EnemyMax… | 物資・兵力・金の上限(自国 / 他国) |
| `[Conquest]` Command… / Request… / Income… / EnemyIncome… | コマンド・武将の依頼の報酬・毎月の収入で入る 物資・兵力・金 の倍率と乱数 |
| `[Conquest]` ExecuteChance | AI の君主が捕縛した武将を処断する確率(残りは開放) |
| `[Conquest]` DeathTroops / DeathChance | 兵力が `DeathTroops` 未満で撃破された武将が `DeathChance` % で戦死する(再出撃の決まりは変えない) |
| `[CommandCost]` / `[CommandSuccess]` | コマンドごと(外交も含む)のコスト(物資・兵力・金)と成功率。`CommandLog=1` で `mod_log.txt` にコマンドの番号が出る |
| `[Conquest]` InvasionChance / InvasionChanceMul | AI の国が毎月 侵攻を計画する確率(% で固定、またはゲーム本来の確率への倍率) |
| `[Conquest]` TerritoryDamageMin/Max / EnemyTerritoryDamageMin/Max | 襲撃・侵攻で増える地域の損壊度に掛ける乱数の倍率(自国の地域 / 他国の地域) |
| `[Conquest]` FixSortieDamage | 損壊した地域に攻め込む時に、**攻める側**の出撃枠まで減ってしまう公式の不具合の修正 |
| `[Conquest]` AllianceMonths / AllianceMonthsMax | 同盟の期間(か月)。固定、または乱数(例: 6〜12) |
| `[Conquest]` HideDamageForecast | 地域の情報の「損害予測」を出さない(損壊度を乱数にした時用) |
| `[Conquest]` AllyGrowth / EnemyGrowth | 自分以外の武将(自国 / 他国・在野)の功績の増え方の倍率 |
| `[Conquest]` FatigueAdd / FatigueMul / FatigueStat / FatigueStat2 | 戦場から帰った時に増える疲労の量と、疲労で下がる能力の % |
| `[Conquest]` StageMap | 争覇の地域の戦場を置き換える。`7:29|144|151@50` のように 候補をいくつも書くと その中から選び、`@` の後は置き換える確率(%)。追加マップも使えます |
| `[Conquest]` SameSexMarriage | 性別に関係なく 告白・結婚できる |
| `[Conquest]` FamilyExtra / FamilySpouseMax / FamilySwornMax / FamilyMark | 配偶者・義兄弟の枠が埋まった後も 告白・義兄弟願が出る(追加の家族は mod がセーブデータごとに覚え、下野などでも付いてくる)。人数の上限、名前の印 |
| `[Conquest]` CompanionLvFix | 裏切りなどで付いてくる武将が Lv 1 で来るのを プレイヤーと同じ Lv にする |
| `[AutoSave]` | 月が変わった時(戦場から帰った時も)に自動でクイックセーブし、`Savedata\ModAutoSave` に日時付きの控えを残す。`BlockSoftReset` でソフトリセット(Space + Delete / Start + Select)を争覇の間だけ、またはいつも止められる |
| `[ConquestParam]` | 争覇の決まった値の表を直接書き換える(上級者向け) |

### フリーモード

| 区画 | 内容 |
|---|---|
| `[FreeMode]` Random… | 出撃武将のランダムに 無双武将 / 汎用武将 / エディット武将 を入れるか |
| `[FreeMode]` RequestOfficer | 依頼戦の固定の「旅団長」を別の武将に差し替える(試験) |
| `[FreeMode]` ExtraStages / StageMap / StageName… | 前作の許昌(護衛)・洛陽(暗殺)や追加マップを戦場の一覧に足す、地域の戦場を置き換える、一覧の名前 |
| `[FreeMode]` RandomStage | ランダム設定の戦場に 足した戦場も入れる |

### 追加マップ・勝ち抜き

| 区画 | 内容 |
|---|---|
| `[FreeMode]` MapPort | 真・三國無双7 猛将伝などのマップ 23 個を 戦場 143〜165 として遊べる(`data\dlc\data` のファイルが要ります)。名前は `StageName143` など |
| `[Raid]` | **勝ち抜き**: フリーモードのレイドシナリオの一覧の「一蓮托生」を 勝ち抜き(戦場 165)にする。敵の武将が 1 人ずつ出て、倒すたびに強くなる。制限時間(`TimeLimit`)、倒す人数(`Count`)、特典ポイント。出ている敵将はいつもプレイヤーを狙う(`ChasePlayer`)、`StatRankStepDefense=0` で防御力は上げない |
| `[StageRule]` | 狭いマップ(164 暴風)で 本陣に戻らず攻め続ける・再出撃の秒など(上の「AI・戦場の動き」) |
| `[Sound]` UnlockBgm / `[BgmTable]` | データは有るのに選べない曲を 戦場・争覇の曲選びで使えるようにする。`[BgmTable]` は 曲の表の書き換え(上級者向け。`RES\B00ddd.bin` を自分で用意する時) |

同梱の `version.ini` は、作者が実際に遊んでいる設定です(多くの機能が入っています)。説明に書いてあるゲーム本来の値に戻すと、その部分は元どおりになります。

**今は使えない項目:** `[Display]` `Width` / `Height`、`[Debug]` の調べ用の項目(`DumpText` / `DemoSeconds` / `WatchResetKey` 以外。`OnlineJoinTest` / `OnlineHostTest` も)、`[StratagemAI]` `Use`(保留中)、`[Camera]` `TerrainCollision`、`[EnemyPower]` の `…Difficulty` / `…AiRow`、`[Mod]` `LoadTableSize` の 91 以上(落ちます)。ini にも「These don't work now」と書いてあります。値を変えないでください。

## ログの見方

DLL はゲームのフォルダに次のファイルを書きます。

| ファイル | 中身 |
|---|---|
| `mod_log.txt` | 起動の記録。`[OK] … を入れました` = 機能が入った、`[中止]` = 入れられなかった、`[設定で無効]` = ini で切ってある、`[エラー]` = ini の値が正しくない |
| `mod_status.txt` | 機能ごとの回数など(30秒ごとに更新) |
| `mod_crash.txt` | `Launch.exe` の中で落ちた時だけ書かれる |

## 不具合の報告

Issue に次の物を付けて送ってください。

- ゲームの版(日本語版 / 英語版 / 繁体字中国語版)
- `mod_log.txt`、`mod_status.txt`(あれば `mod_crash.txt` も)
- 使った `version.ini`
- 不具合が起きた時の状況(モード、マップ、戦闘が始まってからの時間など)

## 注意

- 非公式のファン mod です。コーエーテクモゲームスとは関係ありません。
- 書き換えるのはゲームが動いている間のメモリの上だけです。`Launch.exe` やゲームのデータのファイルは変えません。
- 使う時は自己責任でお願いします。使う前にセーブデータのバックアップを取っておくと安心です。
- `[AutoSave]` はゲームのクイックセーブを使います。`QuickSave.dat` を上書きしますが、普通のセーブの枠には触りません。
- コマンドの失敗や武将の戦死の直後にリセットできないようにするには、`[AutoSave]` と一緒に `BlockSoftReset=1`(争覇の間だけソフトリセットを止める)を使ってください。

## 作者

- **overmase**(メイン) (https://steamcommunity.com/profiles/76561198400651705)
- **もりね**
- **絶対助けるマン**

## ライセンス

[MIT ライセンス](LICENSE)
