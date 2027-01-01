# -*- coding: utf-8 -*-
r"""DW8E_BgmEdit.pyw (424): 真・三國無双7 Empires の 曲の表(BGM)の空き枠に 曲を足す道具。戦場ごとの 初期設定曲 も決められる。
ゲームのフォルダ(Launch.exe と同じ所)に置いて ダブルクリック。Python 3(tkinter 付き)だけで動く。

・曲 = ゲームの中の曲の番号(0〜849)。
・ファイル = 鳴らす曲のデータ RES\B00ddd.bin の ddd(0〜999)。真三国无双7辅助工具 の BGM Modify の一覧の名前と同じ。
・番号 = サウンドテストや曲選びで 曲名の前に出る番号(例「123.官渡の戦い２」の 123)。ほかの曲と重ならないように。
・分類 = 曲選びのタブ(三國無双 〜 真・三國無双７ Empires)。
・出す所(420)= 戦場の曲(戦場の曲選び・ランダム)/ 軍略の曲(争覇の軍略画面の曲選び・ランダム)/ 両方。「両方」は DLL 420 以降。
  (424) どこにも出さない = 曲選びにもゲームのランダムにも出ない。画面の曲のランダム([BgmRandom])で 番号を書いた時だけ鳴る(DLL 422 以降)。
・名前 = 曲名、説明 = 曲名の下の英語の副題。
・保存 = version.ini の [BgmTable](曲=ファイル,分類,戦場,番号−1)と [Text](18579 + 曲 = 名前、19429 + 曲 = 説明)を書く(最初に version.ini.bgm.bak を残す)。
・曲のデータは 自分で RES に B00ddd.bin として置いてください(BGM Modify の Import か、ファイルを写す)。
・戦場の曲(362)= 曲選びが「初期設定曲」の時に その戦場で鳴らす曲。version.ini の [StageRule] Bgm番号=曲 を書く(DLL 362 以降)。
・画面の曲のランダム(420)= エディットモードの画面(曲 604)などの曲を 鳴らす時に 候補から選んで代える。version.ini の [BgmRandom] 曲=候補 を書く。
・分類の名前(421)= 曲選びのタブの名前(文 表 4 の 881〜898)。version.ini の [Text] 4:881=名前 を書く(DLL 421 以降)。
  分類 0「三國無双」は 元の曲が 1 つも無いので 新しい曲(例 三國無双 ORIGINS)の置き場に使えます。
・空き枠(曲の表に無い曲): 104〜149・424〜449・647〜699 は そのまま RES\\B00ddd.bin を読む。(507) 617〜646 はゲームのムービー用の隠れた曲なので 使わない(ムービーで曲が 2 つ鳴る)。DLC の番号(150〜399・450〜599・700〜849)は UnlockBgmDlc=1 で使う。
・ogg から曲のファイルを作る(422)= Ogg Vorbis(.ogg、48000Hz がおすすめ)を ゲームの形(_L1G + KOVS)にして RES\\B00ddd.bin を作る。
  空き枠を選んで「ogg から作る」→ 空いているファイルの番号(644〜)に作って その枠のファイルに入れる → 「この枠に設定」→ 保存。
  mp3・flac などは 先に fre:ac などで Ogg Vorbis にしてください。
・(507) 画面の言葉は 日本語 / English / 繁體中文(上のメニュー Language で切り替え。名前は 日本語 = [Text]、English = [Text_EN]、繁體中文 = [Text_CN] に書きます)。
・DLL (340) 以降が要ります。ゲームを一度起動すると DW8E_BgmTable.txt(元の曲の表)ができます(無くても 同梱の表で動きます)。
"""
import os, sys, re, json, shutil
import tkinter as tk
from tkinter import ttk, messagebox, filedialog
import struct

# ---------------------------------------------------------------- (507) 言語 / Language / 語言
# 画面の言葉: DW8E_ToolLang.txt(ja / en / zh)か、無ければ 同じフォルダの Launch.exe の版で決める。
# UI language: DW8E_ToolLang.txt (ja / en / zh), otherwise detected from Launch.exe in the same folder.
def _tool_lang():
    d = os.path.dirname(os.path.abspath(sys.argv[0] if sys.argv and sys.argv[0] else __file__))
    try:
        v = open(os.path.join(d, 'DW8E_ToolLang.txt'), encoding='utf-8').read().strip().lower()
        if v in ('ja', 'en', 'zh'): return v
    except OSError:
        pass
    try:
        with open(os.path.join(d, 'Launch.exe'), 'rb') as f:
            h = f.read(0x400)
        pe = struct.unpack_from('<I', h, 0x3C)[0]
        ts = struct.unpack_from('<I', h, pe + 8)[0]
        return {0x56CE9E3F: 'en', 0x56CEAB10: 'zh'}.get(ts, 'ja')
    except Exception:
        return 'ja'
LANG = _tool_lang()
_TR = {'en': {'三國無双': 'Dynasty Warriors (1997)', '真・三國無双': 'Dynasty Warriors 2', '真・三國無双２': 'Dynasty Warriors 3', '真・三國無双２ 猛将伝': 'Dynasty Warriors 3 XL', '真・三國無双３': 'Dynasty Warriors 4', '真・三國無双３ 猛将伝': 'Dynasty Warriors 4 XL', '真・三國無双３ Empires': 'Dynasty Warriors 4 Empires', '真・三國無双４': 'Dynasty Warriors 5', '真・三國無双４ 猛将伝': 'Dynasty Warriors 5 XL', '真・三國無双４ Empires': 'Dynasty Warriors 5 Empires', '真・三國無双５': 'Dynasty Warriors 6', '真・三國無双５ Empires': 'Dynasty Warriors 6 Empires', '真・三國無双６': 'Dynasty Warriors 7', '真・三國無双６ 猛将伝': 'Dynasty Warriors 7 XL', '真・三國無双６ Empires': 'Dynasty Warriors 7 Empires', '真・三國無双７': 'Dynasty Warriors 8', '真・三國無双７ 猛将伝': 'Dynasty Warriors 8 XL', '真・三國無双７ Empires': 'Dynasty Warriors 8 Empires', '軍略の曲(軍略画面)': 'Strategy music (strategy screen)', '戦場の曲': 'Battle music', '両方': 'Both', 'どこにも出さない(画面の曲のランダム用)': 'Hidden (only for the menu BGM random)', '軍略': 'Strategy', '戦場': 'Battle', '出さない': 'Hidden', '曲の表': 'BGM table', 'DW8E_BgmTable.txt が読めないので 同梱の表を使います\n%s': 'DW8E_BgmTable.txt could not be read, so the built-in table is used\n%s', 'Ogg のファイルではありません(頭が OggS でない)': 'Not an Ogg file (the header is not OggS)', 'Vorbis ではありません(Opus・FLAC 入りの ogg は使えません)': 'Not Vorbis (ogg files with Opus or FLAC cannot be used)', 'DW8E 曲の表の編集 (424)': 'DW8E BGM table editor (424)', 'version.ini が見つかりません。ゲームのフォルダに置いてください。': 'version.ini was not found. Put this tool in the game folder.', '分類': 'Category', '(全部)': '(all)', '空き枠だけ': 'Free slots only', 'DLC の番号の曲も使えるように(UnlockBgmDlc)': 'Allow DLC song numbers (UnlockBgmDlc)', '保存(version.ini)': 'Save (version.ini)', '曲': 'Song', 'ファイル(RES)': 'File (RES)', '番号': 'Number', '出す所': 'List', '名前': 'Name', '説明': 'Description', '状態': 'State', '選んだ枠': 'Selected slot', '曲: -': 'Song: -', 'ファイル B00': 'File B00', 'この枠に設定': 'Set to this slot', '元に戻す': 'Revert', 'ogg から作る…': 'Make from ogg…', 'ループの始め(秒)': 'Loop start (sec)', '(422) ogg から作る時: 曲の終わりから戻る所。0 = 頭から。-1 = 繰り返さない': '(422) When making from ogg: where the song jumps back to at its end. 0 = from the start. -1 = no loop', '戦場の曲(曲選びが「初期設定曲」の時にこの戦場で鳴らす曲)': 'Battle BGM (played on this battlefield when the BGM choice is "Default")', 'この戦場に設定': 'Set for this battlefield', 'ゲームのまま': 'Keep vanilla', '分類の名前(421、曲選びのタブの名前。[Text] 4:881〜898)': 'Category names (421, the tab names of the BGM choice. [Text] 4:881-898)', 'この分類の名前にする': 'Use this category name', '元の名前': 'Original name', '画面の曲のランダム(420、[BgmRandom])= この曲を鳴らす時に 候補から選んで代える': 'Menu BGM random (420, [BgmRandom]) = when this song plays, play one of the candidates instead', '候補': 'Candidates', 'この曲に設定': 'Set for this song', '候補の書き方: 曲の番号・範囲(例 0-33,85-103)/ battle = 戦場の曲全部 / strategy = 軍略の曲全部 / all = 両方 / setting = ゲームの曲選びで選んだ曲(ランダムなら戦場の曲から)': 'Candidates: song numbers / ranges (e.g. 0-33,85-103) / battle = all battle songs / strategy = all strategy songs / all = both / setting = the song chosen in the in-game BGM setting (battle songs if random)', '次の曲のキー': 'Next song key', '1 曲鳴り終わったら次の曲(NextOnEnd)': 'Next song when one song has finished (NextOnEnd)', '分類の名前': 'Category name', '分類を選んでください': 'Choose a category', '分類 %d の名前を %s にしました(まだ保存していません)': 'Category %d is now named %s (not saved yet)', '分類 %d の名前を 元に戻しました(まだ保存していません)': 'Category %d name reverted (not saved yet)', '設定済み: ': 'Set: ', 'なし': 'none', '画面の曲のランダム': 'Menu BGM random', '曲を選んでください': 'Choose a song', '候補 %s が分かりません(番号・範囲・battle・strategy・all・setting)': 'Candidates %s are not understood (numbers, ranges, battle, strategy, all, setting)', '曲 %d を 鳴らす時に %s から選ぶようにしました(まだ保存していません)': 'Song %d now picks from %s when it plays (not saved yet)', '曲 %d を ゲームのまま にしました(まだ保存していません)': 'Song %d is back to vanilla (not saved yet)', '%d.%s (曲 %d / B00%03d)': '%d.%s (song %d / B00%03d)', '曲 %d': 'Song %d', '設定済み: なし(全部ゲームのまま)': 'Set: none (all vanilla)', '戦場と曲を選んでください': 'Choose a battlefield and a song', '戦場 %d の曲を 曲 %d にしました(まだ保存していません)': 'Battlefield %d now plays song %d (not saved yet)', '戦場 %d の曲を ゲームのまま にしました(まだ保存していません)': 'Battlefield %d is back to vanilla (not saved yet)', ' (無い)': ' (missing)', '消す': 'Delete', '追加': 'Added', '変更': 'Changed', '元': 'Original', '空き': 'Free', 'RES に有るが 曲の表で使っていないファイル: ': 'Files in RES that the BGM table does not use: ', 'RES フォルダが見つかりません(ファイルの有る無しは分かりません)': 'The RES folder was not found (cannot tell which files exist)', '曲: %d': 'Song: %d', 'この曲の番号はゲームの決まりで 軍略の曲選び・ランダムには出ません(戦場の曲にはできます)': "By the game's rules this song number does not appear in the strategy BGM choice or random (it can be a battle song)", 'ogg から作る': 'Make from ogg', '先に 表で枠を選んでください(空き枠がおすすめ)': 'First choose a slot in the table (a free slot is recommended)', 'Ogg Vorbis の曲を選ぶ': 'Choose an Ogg Vorbis song', 'すべて': 'All files', '毎秒の数が %d です(ゲームの曲は 48000)。このまま作りますか?': 'The sample rate is %d (game songs are 48000). Make it anyway?', 'ループ': 'Loop', 'ループの始めは 秒の数で': 'Enter the loop start in seconds', 'ループの始めが 曲の長さ(%.1f 秒)より後です': 'The loop start is after the end of the song (%.1f sec)', '空いているファイルの番号が有りません': 'There is no free file number', 'RES\\B00%03d.bin を作りました(%.1f 秒、%d Hz、%d ch、ループ %s)。分類・名前を決めて「この枠に設定」→ 保存してください': 'Made RES\\B00%03d.bin (%.1f sec, %d Hz, %d ch, loop %s). Choose the category and name, then "Set to this slot" → Save', '無し': 'none', '%.1f 秒から': 'from %.1f sec', '数字': 'Number', 'ファイル と 番号 に数字を入れてください': 'Enter numbers for File and Number', 'ファイル': 'File', 'ファイルは 0〜999(RES\\B00ddd.bin の ddd)': 'File must be 0-999 (ddd of RES\\B00ddd.bin)', '番号は 1〜850': 'Number must be 1-850', 'RES\\B00%03d.bin が有りません。このまま設定しますか?': 'RES\\B00%03d.bin does not exist. Set it anyway?', '番号 %d は 曲 %s が使っています。ほかの番号にしてください(例 %d)': 'Number %d is used by song %s. Use another number (e.g. %d)', '同じファイル': 'Same file', 'B00%03d は 曲 %s も鳴らしています。このまま設定しますか?': 'B00%03d is also played by song %s. Set it anyway?', '曲 %d を設定しました(まだ保存していません)': 'Song %d set (not saved yet)', '曲 %d を元に戻しました(まだ保存していません)': 'Song %d reverted (not saved yet)', '保存': 'Save', 'version.ini に保存しました(曲 %d 個、画面の曲のランダム %d 個)。ゲームを起動し直すと反映されます。': 'Saved to version.ini (%d songs, %d menu BGM random entries). Restart the game to apply.'}, 'zh': {'三國無双': '三國無雙', '真・三國無双': '真・三國無雙', '真・三國無双２': '真・三國無雙2', '真・三國無双２ 猛将伝': '真・三國無雙2 猛將傳', '真・三國無双３': '真・三國無雙3', '真・三國無双３ 猛将伝': '真・三國無雙3 猛將傳', '真・三國無双３ Empires': '真・三國無雙3 Empires', '真・三國無双４': '真・三國無雙4', '真・三國無双４ 猛将伝': '真・三國無雙4 猛將傳', '真・三國無双４ Empires': '真・三國無雙4 Empires', '真・三國無双５': '真・三國無雙5', '真・三國無双５ Empires': '真・三國無雙5 Empires', '真・三國無双６': '真・三國無雙6', '真・三國無双６ 猛将伝': '真・三國無雙6 猛將傳', '真・三國無双６ Empires': '真・三國無雙6 Empires', '真・三國無双７': '真・三國無雙7', '真・三國無双７ 猛将伝': '真・三國無雙7 猛將傳', '真・三國無双７ Empires': '真・三國無雙7 Empires', '軍略の曲(軍略画面)': '軍略的曲子(軍略畫面)', '戦場の曲': '戰場的曲子', '両方': '兩者', 'どこにも出さない(画面の曲のランダム用)': '不顯示(只用於畫面曲子的隨機)', '軍略': '軍略', '戦場': '戰場', '出さない': '不顯示', '曲の表': '曲子表', 'DW8E_BgmTable.txt が読めないので 同梱の表を使います\n%s': '無法讀取 DW8E_BgmTable.txt,改用內建的表\n%s', 'Ogg のファイルではありません(頭が OggS でない)': '不是 Ogg 檔案(開頭不是 OggS)', 'Vorbis ではありません(Opus・FLAC 入りの ogg は使えません)': '不是 Vorbis(含 Opus・FLAC 的 ogg 無法使用)', 'DW8E 曲の表の編集 (424)': 'DW8E 曲子表編輯器 (424)', 'version.ini が見つかりません。ゲームのフォルダに置いてください。': '找不到 version.ini。請把本工具放在遊戲資料夾。', '分類': '分類', '(全部)': '(全部)', '空き枠だけ': '只顯示空位', 'DLC の番号の曲も使えるように(UnlockBgmDlc)': '也能使用 DLC 編號的曲子(UnlockBgmDlc)', '保存(version.ini)': '儲存(version.ini)', '曲': '曲子', 'ファイル(RES)': '檔案(RES)', '番号': '編號', '出す所': '顯示位置', '名前': '名稱', '説明': '說明', '状態': '狀態', '選んだ枠': '選取的位置', '曲: -': '曲子: -', 'ファイル B00': '檔案 B00', 'この枠に設定': '設定到此位置', '元に戻す': '還原', 'ogg から作る…': '從 ogg 製作…', 'ループの始め(秒)': '循環起點(秒)', '(422) ogg から作る時: 曲の終わりから戻る所。0 = 頭から。-1 = 繰り返さない': '(422) 從 ogg 製作時:曲子結束後回到的位置。0 = 從頭。-1 = 不循環', '戦場の曲(曲選びが「初期設定曲」の時にこの戦場で鳴らす曲)': '戰場的曲子(曲子選擇為「初期設定曲」時,在這個戰場播放的曲子)', 'この戦場に設定': '設定到此戰場', 'ゲームのまま': '維持遊戲原樣', '分類の名前(421、曲選びのタブの名前。[Text] 4:881〜898)': '分類名稱(421,曲子選擇的分頁名稱。[Text] 4:881~898)', 'この分類の名前にする': '使用此分類名稱', '元の名前': '原本的名稱', '画面の曲のランダム(420、[BgmRandom])= この曲を鳴らす時に 候補から選んで代える': '畫面曲子的隨機(420,[BgmRandom])= 播放這首曲子時,從候選中挑選一首代替', '候補': '候選', 'この曲に設定': '設定到此曲子', '候補の書き方: 曲の番号・範囲(例 0-33,85-103)/ battle = 戦場の曲全部 / strategy = 軍略の曲全部 / all = 両方 / setting = ゲームの曲選びで選んだ曲(ランダムなら戦場の曲から)': '候選的寫法: 曲子編號・範圍(例 0-33,85-103)/ battle = 全部戰場曲子 / strategy = 全部軍略曲子 / all = 兩者 / setting = 遊戲曲子選擇中選的曲子(隨機時從戰場曲子)', '次の曲のキー': '下一首的按鍵', '1 曲鳴り終わったら次の曲(NextOnEnd)': '一首播完就換下一首(NextOnEnd)', '分類の名前': '分類名稱', '分類を選んでください': '請選擇分類', '分類 %d の名前を %s にしました(まだ保存していません)': '已將分類 %d 的名稱設為 %s(尚未儲存)', '分類 %d の名前を 元に戻しました(まだ保存していません)': '已還原分類 %d 的名稱(尚未儲存)', '設定済み: ': '已設定: ', 'なし': '無', '画面の曲のランダム': '畫面曲子的隨機', '曲を選んでください': '請選擇曲子', '候補 %s が分かりません(番号・範囲・battle・strategy・all・setting)': '無法理解候選 %s(編號・範圍・battle・strategy・all・setting)', '曲 %d を 鳴らす時に %s から選ぶようにしました(まだ保存していません)': '曲子 %d 播放時改從 %s 中挑選(尚未儲存)', '曲 %d を ゲームのまま にしました(まだ保存していません)': '曲子 %d 已改回遊戲原樣(尚未儲存)', '%d.%s (曲 %d / B00%03d)': '%d.%s (曲子 %d / B00%03d)', '曲 %d': '曲子 %d', '設定済み: なし(全部ゲームのまま)': '已設定: 無(全部維持遊戲原樣)', '戦場と曲を選んでください': '請選擇戰場與曲子', '戦場 %d の曲を 曲 %d にしました(まだ保存していません)': '已將戰場 %d 的曲子設為曲子 %d(尚未儲存)', '戦場 %d の曲を ゲームのまま にしました(まだ保存していません)': '已將戰場 %d 的曲子改回遊戲原樣(尚未儲存)', ' (無い)': ' (沒有)', '消す': '刪除', '追加': '新增', '変更': '變更', '元': '原本', '空き': '空位', 'RES に有るが 曲の表で使っていないファイル: ': 'RES 中有、但曲子表沒有使用的檔案: ', 'RES フォルダが見つかりません(ファイルの有る無しは分かりません)': '找不到 RES 資料夾(無法得知檔案是否存在)', '曲: %d': '曲子: %d', 'この曲の番号はゲームの決まりで 軍略の曲選び・ランダムには出ません(戦場の曲にはできます)': '依遊戲的規則,這個曲子編號不會出現在軍略的曲子選擇・隨機中(可設為戰場的曲子)', 'ogg から作る': '從 ogg 製作', '先に 表で枠を選んでください(空き枠がおすすめ)': '請先在表中選擇位置(建議選空位)', 'Ogg Vorbis の曲を選ぶ': '選擇 Ogg Vorbis 的曲子', 'すべて': '所有檔案', '毎秒の数が %d です(ゲームの曲は 48000)。このまま作りますか?': '取樣率是 %d(遊戲的曲子是 48000)。仍要製作嗎?', 'ループ': '循環', 'ループの始めは 秒の数で': '請以秒數輸入循環起點', 'ループの始めが 曲の長さ(%.1f 秒)より後です': '循環起點在曲子長度(%.1f 秒)之後', '空いているファイルの番号が有りません': '沒有可用的檔案編號', 'RES\\B00%03d.bin を作りました(%.1f 秒、%d Hz、%d ch、ループ %s)。分類・名前を決めて「この枠に設定」→ 保存してください': '已製作 RES\\B00%03d.bin(%.1f 秒、%d Hz、%d ch、循環 %s)。請決定分類・名稱,按「設定到此位置」→ 儲存', '無し': '無', '%.1f 秒から': '從 %.1f 秒', '数字': '數字', 'ファイル と 番号 に数字を入れてください': '請在檔案與編號輸入數字', 'ファイル': '檔案', 'ファイルは 0〜999(RES\\B00ddd.bin の ddd)': '檔案為 0~999(RES\\B00ddd.bin 的 ddd)', '番号は 1〜850': '編號為 1~850', 'RES\\B00%03d.bin が有りません。このまま設定しますか?': '沒有 RES\\B00%03d.bin。仍要設定嗎?', '番号 %d は 曲 %s が使っています。ほかの番号にしてください(例 %d)': '編號 %d 已被曲子 %s 使用。請改用其他編號(例 %d)', '同じファイル': '相同的檔案', 'B00%03d は 曲 %s も鳴らしています。このまま設定しますか?': 'B00%03d 也被曲子 %s 播放。仍要設定嗎?', '曲 %d を設定しました(まだ保存していません)': '已設定曲子 %d(尚未儲存)', '曲 %d を元に戻しました(まだ保存していません)': '已還原曲子 %d(尚未儲存)', '保存': '儲存', 'version.ini に保存しました(曲 %d 個、画面の曲のランダム %d 個)。ゲームを起動し直すと反映されます。': '已儲存到 version.ini(曲子 %d 首、畫面曲子的隨機 %d 個)。重新啟動遊戲後生效。'}}
def _T(s):
    return _TR.get(LANG, {}).get(s, s)
MOVIE = range(617, 647)   # (507) ゲームのムービー用の隠れた曲(入れるとムービーで曲が 2 つ鳴る)
TEXT_SEC = {'ja': 'Text', 'en': 'Text_EN', 'zh': 'Text_CN'}[LANG]   # (507) 名前を書く節(版ごと)
_TR['en'].update({'ムービー用(使わない)': 'Movie (do not use)', 'すべて': 'All files',
    'この枠(617〜646)はゲームのムービー用の隠れた曲です。ここに入れると ムービーで曲が 2 つ鳴ります。647〜699 の空き枠を使ってください。このまま設定しますか?': 'Slots 617-646 are hidden movie songs of the game. Using them makes two songs play in movies. Use the free slots 647-699. Set it anyway?'})
_TR['zh'].update({'ムービー用(使わない)': '電影用(請勿使用)', 'すべて': '所有檔案',
    'この枠(617〜646)はゲームのムービー用の隠れた曲です。ここに入れると ムービーで曲が 2 つ鳴ります。647〜699 の空き枠を使ってください。このまま設定しますか?': '位置 617~646 是遊戲電影用的隱藏曲子。使用後電影中會同時播放兩首曲子。請使用 647~699 的空位。仍要設定嗎?'})
def set_tool_lang(root, v):
    """(507) 言語を変えて DW8E_ToolLang.txt に書く(起動し直すと反映)"""
    d = os.path.dirname(os.path.abspath(sys.argv[0] if sys.argv and sys.argv[0] else __file__))
    try:
        with open(os.path.join(d, 'DW8E_ToolLang.txt'), 'w', encoding='utf-8') as f:
            f.write(v)
    except OSError:
        return
    messagebox.showinfo('Language', {'ja': '言語を変えました。ツールを起動し直してください。', 'en': 'Language changed. Restart the tool.', 'zh': '已變更語言。請重新啟動工具。'}[v])
def add_lang_menu(root):
    m = tk.Menu(root)
    lm = tk.Menu(m, tearoff=0)
    for code, label in (('ja', '日本語'), ('en', 'English'), ('zh', '繁體中文')):
        lm.add_command(label=label + (' ✓' if code == LANG else ''), command=lambda c=code: set_tool_lang(root, c))
    m.add_cascade(label='Language / 言語 / 語言', menu=lm)
    root.config(menu=m)

HERE = os.path.dirname(os.path.abspath(sys.argv[0] if sys.argv and sys.argv[0] else __file__))
INI = os.path.join(HERE, 'version.ini')
TABF = os.path.join(HERE, 'DW8E_BgmTable.txt')
RES = os.path.join(HERE, 'RES')
NAME_BASE = 18579   # 曲名の文 = 18579 + 曲
SUB_BASE = 19429    # 曲名の下の説明 = 19429 + 曲
CATS = [_T('三國無双'), _T('真・三國無双'), _T('真・三國無双２'), _T('真・三國無双２ 猛将伝'), _T('真・三國無双３'), _T('真・三國無双３ 猛将伝'),
        _T('真・三國無双３ Empires'), _T('真・三國無双４'), _T('真・三國無双４ 猛将伝'), _T('真・三國無双４ Empires'), _T('真・三國無双５'),
        _T('真・三國無双５ Empires'), _T('真・三國無双６'), _T('真・三國無双６ 猛将伝'), _T('真・三國無双６ Empires'), _T('真・三國無双７'),
        _T('真・三國無双７ 猛将伝'), _T('真・三國無双７ Empires')]
PLACES = [_T('軍略の曲(軍略画面)'), _T('戦場の曲'), _T('両方'), _T('どこにも出さない(画面の曲のランダム用)')]   # (420) 表の +6: 0 / 1 / 2、(424) 3(DLL 422 以降)
PLACE_SHORT = [_T('軍略'), _T('戦場'), _T('両方'), _T('出さない')]
NO_BATTLE = set([59, 60, 61, 67] + list(range(69, 78)) + [400, 401, 402, 403, 411, 412, 413, 600, 616])
CAT_TEXT = 881   # (421) 分類の名前 = 文 表 4 の 881 + 分類([Text] 4:881=)
HEAD_JA = '; (340) 曲の表の書き換え(DW8E_BgmEdit.pyw で作る)。曲=ファイル,分類,出す所,番号  ファイル = RES\\B00ddd.bin の ddd、分類 0〜17、出す所 0 = 軍略の曲 / 1 = 戦場の曲 / 2 = 両方(420) / 3 = どこにも出さない(422、[BgmRandom] の番号の候補だけ)、番号 = 表示の番号 − 1'
HEAD_EN = '; (340) BGM table overrides (made by DW8E_BgmEdit.pyw). song=file(RES\\B00ddd),category,list(0 strategy / 1 battle / 2 both / 3 hidden: only for [BgmRandom] by number),number-1'
def is_dlc(i): return 150 <= i <= 399 or 450 <= i <= 599 or 700 <= i <= 849
NAMES = json.loads('{"0": "虎牢関の戦い", "1": "宛城の戦い", "2": "官渡の戦い", "3": "赤壁の戦い", "4": "合肥の戦い", "5": "漢中攻防戦", "6": "樊城の戦い", "7": "夷陵の戦い", "8": "合肥新城の戦い", "9": "五丈原の戦い", "10": "正始の変", "11": "成都の戦い", "12": "鎮圧戦", "13": "首都攻略戦", "14": "小覇王惨禍", "15": "進軍・魏", "16": "進軍・呉", "17": "進軍・蜀", "18": "進軍・晋", "19": "白帝城の戦い・ＩＦ", "20": "赤壁の戦い・ＩＦ", "21": "許昌の戦い・ＩＦ", "22": "南中の戦い・ＩＦ", "23": "急襲", "24": "圧倒", "25": "救出戦", "26": "激戦", "27": "好敵手", "28": "行軍", "29": "優勢", "30": "劣勢", "31": "危機一髪", "32": "行軍・ＩＦ", "33": "呂布のテーマ", "34": "魏・序曲", "35": "魏・導入", "36": "魏・静寂", "37": "魏・悲哀", "38": "魏・勇壮", "39": "呉・序曲", "40": "呉・導入", "41": "呉・静寂", "42": "呉・悲哀", "43": "呉・勇壮", "44": "蜀・序曲", "45": "蜀・導入", "46": "蜀・静寂", "47": "蜀・悲哀", "48": "蜀・勇壮", "49": "晋・序曲", "50": "晋・導入", "51": "晋・静寂", "52": "晋・悲哀", "53": "晋・勇壮", "54": "基地・領主・昼", "55": "基地・領主・夜", "56": "基地・和風・昼", "57": "基地・和風・夜", "58": "将星モード・決戦", "59": "勝利", "60": "敗北", "61": "死亡", "62": "メインメニュー", "63": "選択画面", "64": "事典", "65": "ギャラリー", "66": "結果表示", "67": "オープニング", "68": "スタッフロール・史実", "69": "スタッフロール・ＩＦ", "70": "スタッフロール・将星", "71": "鮮やかなる世", "72": "呉帝誕生", "73": "共に新たな天下を", "74": "仁の世", "75": "光満ちる世", "76": "天命遙か", "77": "天命の先へ", "78": "軍議", "79": "平穏", "80": "英雄の死", "81": "ムービー曲Ｋ", "82": "ムービー曲Ｌ", "83": "ムービー曲Ｍ", "84": "ムービー曲Ｎ", "85": "合肥の戦い・ＩＦ", "86": "樊城の戦い・ＩＦ", "87": "成都の戦い・ＩＦ", "88": "ＩＦ戦闘・魏１", "89": "ＩＦ戦闘・魏２", "90": "ＩＦ戦闘・呉１", "91": "ＩＦ戦闘・呉２", "92": "ＩＦ戦闘・呉３", "93": "ＩＦ戦闘・蜀１", "94": "ＩＦ戦闘・蜀２", "95": "ＩＦ戦闘・晋１", "96": "ＩＦ戦闘・晋２", "97": "優勢・ＩＦ", "98": "黄巾結集戦", "99": "董卓誅滅戦", "100": "虎牢関猛追戦", "101": "官渡奔走戦", "102": "許昌幻影戦", "103": "白帝城救出戦", "150": "基地・遊園地風・昼", "151": "基地・遊園地風・夜", "152": "基地・ミリタリー風・昼", "153": "基地・ミリタリー風・夜", "154": "基地・ＳＦ風・昼", "155": "基地・ＳＦ風・夜", "156": "基地・トロピカル風・昼", "157": "基地・トロピカル風・夜", "158": "基地・レトロ風・昼", "159": "基地・レトロ風・夜", "170": "黄巾の乱２", "171": "虎牢関の戦い２", "172": "官渡の戦い２", "173": "行軍２", "174": "長坂の戦い・魏２", "175": "合肥の戦い・魏２", "176": "夷陵の戦い・呉２", "177": "五丈原の戦い・蜀２", "178": "逃亡劇３", "179": "圧倒３", "180": "制圧戦３", "181": "行軍３", "182": "夷陵の戦い３", "183": "五丈原の戦い３", "184": "建業の戦い３", "185": "事典３", "186": "黄巾の乱４", "187": "虎牢関の戦い４", "188": "白帝城の戦い４", "189": "南蛮のテーマ４", "190": "長坂の戦い４", "191": "赤壁の戦い・追撃４", "192": "樊城の戦い４", "193": "事典４", "194": "虎牢関の戦い５", "195": "許都侵攻戦５", "196": "長坂の戦い５", "197": "赤壁の戦い５", "198": "夷陵の戦い５", "199": "漢中攻防戦５", "200": "五丈原の戦い５", "201": "事典５", "202": "進軍６", "203": "赤壁の戦い・魏６", "204": "長坂の戦い・蜀６", "205": "赤壁の戦い・呉６", "206": "樊城の戦い・蜀６", "207": "毋丘倹・文欽の乱・晋６", "208": "成都攻略戦・晋６", "209": "事典６", "376": "キャラクターソング「王異」", "377": "キャラクターソング「陸遜」", "378": "キャラクターソング「張苞」", "379": "キャラクターソング「文鴦」", "380": "遊興６", "381": "限界突破６", "382": "南中の戦い６", "390": "敵中突破", "391": "最終決戦", "392": "進撃", "393": "戦場の絆", "400": "オープニング・猛将伝", "401": "呂布伝エンディング・史実", "402": "呂布伝エンディング・ＩＦ", "403": "将星・天下統一", "404": "チャレンジモード・メニュー", "405": "チャレンジモード・ランキング", "406": "チャレンジモード・暴風", "407": "チャレンジモード・彗星", "408": "チャレンジモード・迅雷", "409": "チャレンジモード・百花", "410": "チャレンジモード・烈火", "411": "毅然たる終焉", "414": "下\ue012略奪戦", "415": "下\ue012落日戦・開戦", "416": "下\ue012落日戦", "417": "長安奪還戦", "418": "呂布・序曲", "419": "呂布・顛落", "420": "徐州侵攻戦・ＩＦ", "421": "呉郡攻略戦・ＩＦ", "422": "官渡迎撃戦・ＩＦ", "423": "猛獣愛護戦", "450": "合肥新城の戦い・魏２", "451": "合肥新城の戦い・呉２", "452": "合肥の戦い・呉２", "453": "優勢２", "454": "成都の戦い３", "455": "許昌の戦い３", "456": "追撃戦３", "457": "虎牢関の戦い３", "458": "急襲４", "459": "夷陵の戦い４", "460": "好敵手４", "461": "合肥の戦い４", "462": "激戦５", "463": "総大将５", "464": "危機一髪５", "465": "行軍５", "466": "決意を秘めて６", "467": "洞口の戦い・呉６", "468": "五丈原の戦い・蜀６", "469": "樊城の戦い・魏６", "500": "キャラクターソング「朱然」", "501": "キャラクターソング「郭嘉」", "510": "制圧戦", "511": "進軍", "512": "衝突", "513": "防衛戦", "600": "オープニング・Empires", "601": "メインメニュー", "602": "争覇モード", "603": "フリーモード", "604": "エディットモード", "605": "オンラインプレイ", "606": "大軍議", "607": "軍議", "608": "軍略", "609": "外交", "610": "決意", "611": "勇敢", "612": "希望", "613": "不穏", "614": "エンディング", "615": "最終戦", "616": "スタッフロール"}')
NAMES_INT = set(int(k) for k in NAMES)   # (420)
SUBS = json.loads('{"0": "SOLID STATE MIND", "1": "DESPERATE RUN", "2": "SILENT URGE", "3": "CAPRICIOUS WIND", "4": "CYCLONIZED TYPHOON", "5": "THE MOUNTAIN", "6": "SOLO", "7": "WITH VENGEANCE", "8": "STRONGHOLD", "9": "HOPEFUL PAIN", "10": "WHO IS JUSTICE?", "11": "RESTART", "12": "MIGHTY SWEEP", "13": "HEAVENLY STRIKE", "14": "UNINVITED GUEST", "15": "BEYOND THE DESTINY", "16": "THE INHERITED FANG", "17": "TRIO THE BERYL", "18": "QUIET HOWL", "19": "THE KING OF SADNESS -DW 7th MIX-", "20": "THOUSAND SUNS -DW 7th MIX-", "21": "WELCOME TO CHINA -DW 7th MIX-", "22": "TROPICAL WARS", "23": "GOOD PUNCH", "24": "MASS ATTACK", "25": "QUIRK OF FATE", "26": "OVERDOSE", "27": "SMASH AND SMASH", "28": "SEVENTH JOURNEY", "29": "UPPER DRIVE", "30": "CHROMATIC DAMAGE", "31": "SO EXTREME", "32": "ARENA -DW 7th MIX-", "33": "THEME OF LU BU -DW 7th MIX-", "34": "DEEP BLUE I.History", "35": "DEEP BLUE II.Introduction", "36": "DEEP BLUE III.Silence", "37": "DEEP BLUE IV.Pathetic", "38": "DEEP BLUE V.Crossroads", "39": "WARM RED I.History", "40": "WARM RED II.Introduction", "41": "WARM RED III.Silence", "42": "WARM RED IV.Pathetic", "43": "WARM RED V.Crossroads", "44": "HUMANE GREEN I.History", "45": "HUMANE GREEN II.Introduction", "46": "HUMANE GREEN III.Silence", "47": "HUMANE GREEN IV.Pathetic", "48": "HUMANE GREEN V.Crossroads", "49": "ALTERED BLUE I.History", "50": "ALTERED BLUE II.Introduction", "51": "ALTERED BLUE III.Silence", "52": "ALTERED BLUE IV.Pathetic", "53": "ALTERED BLUE V.Crossroads", "54": "KINGDOM -Daytime-", "55": "KINGDOM -Night-", "56": "JAPANESQUE -Daytime-", "57": "JAPANESQUE -Night-", "58": "FINAL GAME", "59": "VICTORY JUBILEE -DW 7th MIX-", "60": "IN CONCLUSION -DW 7th MIX-", "61": "DEATHBLOW -DW 7th MIX-", "62": "TOUCH THE NEW WORLD", "63": "SEQUENCE START", "64": "SCROLLS", "65": "TALESBOX", "66": "A TRIUMPHANT RETURN", "67": "FAN THE FLAMES", "68": "嵐が丘", "69": "生路～CIRCUIT～", "70": "ALL TOGETHER", "71": "BE SATISFIED", "72": "MAKE A DECISION", "73": "BANQUET", "74": "BE HOPEFUL", "75": "MAKE A FRESH RESOLVE", "76": "TWO SIDES", "77": "AS ALWAYS", "78": "IN PREPARATION", "79": "TO CALM", "80": "DEATH OF A HERO", "81": "ムービー曲Ｋ", "82": "ムービー曲Ｌ", "83": "ムービー曲Ｍ", "84": "ムービー曲Ｎ", "85": "GREAT RED SPIRIT", "86": "CHAOTIC FIELD", "87": "STRUGGLE FOR EXISTENCE", "88": "INTERCEPTOR", "89": "AGAINST ALL ODDS", "90": "ENDLESS FIGHT", "91": "ORIENTAL RUSH", "92": "A GREAT GIANT", "93": "HEAVY GAUGE", "94": "THE CREST OF THIRST", "95": "MY BAD FELLOW", "96": "THE MEN OF INTELLIGENCE", "97": "GAIN MOMENTUM", "98": "IGNITION", "99": "THE WOMAN FROM HELL", "100": "THE WALL OF FATE", "101": "IN FULL BLOOM", "102": "DESPERATE SCHEME", "103": "THE CALM TROPICS", "150": "IN THE WONDERLAND -Daytime-", "151": "IN THE WONDERLAND -Night-", "152": "WARFARE -Daytime-", "153": "WARFARE -Night-", "154": "MECHANICAL WORLD -Daytime-", "155": "MECHANICAL WORLD -Night-", "156": "EVERLASTING SUMMER -Daytime-", "157": "EVERLASTING SUMMER -Night-", "158": "NOSTALGIA -Daytime-", "159": "NOSTALGIA -Night-", "170": "YELLOW STORM Ver.2", "171": "JUMP INTO THE BATTLEFIELD Ver.2", "172": "CRISIS Ver.2", "173": "ARENA", "174": "CHASE THE WAVE", "175": "WALLCRUSHER", "176": "IN FLAMES Ver.2", "177": "SACRED GROUND Ver.2", "178": "EVE", "179": "STRAIGHT AHEAD", "180": "HOLD DOWN", "181": "PARADE OF DEATH", "182": "AVENGING BATTLE", "183": "SACRED NIGHT", "184": "EVIL FESTIVAL", "185": "LONG TIME AGO", "186": "ANCIENT HEROES", "187": "THE BRINGER OF WAR", "188": "THE KING OF SADNESS", "189": "PRIMITIVE POWER", "190": "BREAKTHROUGH", "191": "PERSISTENT FELLOWS", "192": "GLOOMY SHADOW", "193": "MEMORIES", "194": "SLASH THE DEMON", "195": "WELCOME TO CHINA", "196": "THE TWO HEROES", "197": "FLAME AND RAPIDITY", "198": "THE BATTLE WITHOUT JUSTICE", "199": "ROCK AND ROLL OVER", "200": "GENIUSES\' SANCTUARIES", "201": "THE MOUNTAIN KNOWS", "202": "Crush\'em All", "203": "Withdrawal", "204": "Flying Cloud", "205": "Thousand Suns", "206": "Large Feather", "207": "Male Roar", "208": "The Last Battle", "209": "The Lost Nation Left Nature", "376": "Endless Sorrow（Short Version）", "377": "Blaze of Mind（Short Version）", "378": "Back to Back（Short Version）", "379": "Trust Myself（Short Version）", "380": "Kid Around Ska", "381": "Over The Limit", "382": "O ar Quente", "390": "THE EPIC", "391": "THE WORLD BORN AGAIN", "392": "LIKE A DANCER", "393": "SYNC CHORDS", "400": "THIS IS LUBU", "401": "ALL IS OVER", "402": "THE ETERNAL POWER", "403": "EVERLASTING", "404": "UNDER THE GARAGE", "405": "TO GREATER STRENGTH", "406": "RUSH RUSH RUSH", "407": "MATCHLESS", "408": "TOP SPEED STAR", "409": "GO AHEAD", "410": "BE LIKE INFERNO", "411": "RESOLUTE", "414": "INVINCIBLE POWER", "415": "KARMA AGAINST HARD INVASION", "416": "VANISH", "417": "STRENGTH, WEAKNESS", "418": "TALES OF LUBU", "419": "GRIEF OF LUBU", "420": "SINCERE MATCH", "421": "LAST STAND", "422": "ULTIMATE PRESSURE", "423": "THE SEVENTH HARDSHIP", "450": "The Men of Intelligence", "451": "Blast from the East", "452": "Surprise Attack", "453": "Superior", "454": "Struggle for Existence", "455": "Desperate Scheme", "456": "A Running Fight", "457": "The Wall of Fate", "458": "DANCE MACABRE", "459": "FATE CORRODES ME", "460": "A RISING FEELING", "461": "GREAT RED SPIRIT", "462": "CHAOTIC FIELD", "463": "MAGNIFICENT SHOW", "464": "THE MOST DANGEROUS WAY", "465": "ORIENTAL RUSH", "466": "HIDE EMOTION", "467": "INTENSE COLLISION", "468": "ENTRUSTED HOPE", "469": "EPIC MAN", "500": "Red Passion（Short Version）", "501": "Endless Glory（Short Version）", "510": "THE SWORD OF A FLOWER", "511": "COURAGEOUS ADVANCE", "512": "RUN WITH JAGUAR", "513": "KEEPER OF THE WALLS", "600": "THE RISING", "601": "LEGENDS OF YOUR EMPIRE", "602": "STRUGGLING FOR SUPREMACY", "603": "INSATIABLE BATTLE", "604": "THE CREATION OF MONARCH", "605": "HERE COMES A CHALLENGER", "606": "HUGE COUNCIL", "607": "STRATEGY SESSION", "608": "TACTICAL MOMENTS", "609": "DIPLOMATIC ISSUE", "610": "OUR DETERMINATION", "611": "BRAVE WARRIORS", "612": "RAY OF HOPE", "613": "EERINESS IN THE AIR", "614": "TRAJECTORY OF YOUR EMPIRE", "615": "MOMENT OF TRUTH", "616": "WITNESS TO HISTORY"}')
ORIG = json.loads('{"0": [0, -1, 7, 1, 15], "1": [1, -1, 8, 1, 15], "2": [2, -1, 9, 1, 15], "3": [3, -1, 10, 1, 15], "4": [4, -1, 11, 1, 15], "5": [5, -1, 12, 1, 15], "6": [6, -1, 13, 1, 15], "7": [7, -1, 14, 1, 15], "8": [8, -1, 15, 1, 15], "9": [9, -1, 16, 1, 15], "10": [10, -1, 17, 1, 15], "11": [11, -1, 18, 1, 15], "12": [12, -1, 19, 1, 15], "13": [13, -1, 20, 1, 15], "14": [14, -1, 21, 1, 15], "15": [15, -1, 3, 1, 15], "16": [16, -1, 4, 1, 15], "17": [17, -1, 5, 1, 15], "18": [18, -1, 6, 1, 15], "19": [19, -1, 76, 1, 15], "20": [20, -1, 77, 1, 15], "21": [21, -1, 78, 1, 15], "22": [22, -1, 79, 1, 15], "23": [23, -1, 22, 1, 15], "24": [24, -1, 23, 1, 15], "25": [25, -1, 24, 1, 15], "26": [26, -1, 25, 1, 15], "27": [27, -1, 26, 1, 15], "28": [28, -1, 27, 1, 15], "29": [29, -1, 28, 1, 15], "30": [30, -1, 29, 1, 15], "31": [31, -1, 30, 1, 15], "32": [32, -1, 80, 1, 15], "33": [33, -1, 31, 1, 15], "34": [34, 0, 33, 0, 15], "35": [34, 1, 34, 0, 15], "36": [34, 2, 35, 0, 15], "37": [34, 3, 36, 0, 15], "38": [34, 4, 37, 0, 15], "39": [35, 0, 38, 0, 15], "40": [35, 1, 39, 0, 15], "41": [35, 2, 40, 0, 15], "42": [35, 3, 41, 0, 15], "43": [35, 4, 42, 0, 15], "44": [36, 0, 43, 0, 15], "45": [36, 1, 44, 0, 15], "46": [36, 2, 45, 0, 15], "47": [36, 3, 46, 0, 15], "48": [36, 4, 47, 0, 15], "49": [37, 0, 48, 0, 15], "50": [37, 1, 49, 0, 15], "51": [37, 2, 50, 0, 15], "52": [37, 3, 51, 0, 15], "53": [37, 4, 52, 0, 15], "54": [38, 0, 53, 0, 15], "55": [38, 1, 54, 0, 15], "56": [39, 0, 55, 0, 15], "57": [39, 1, 56, 0, 15], "58": [44, -1, 32, 1, 15], "59": [45, -1, 57, 0, 15], "60": [46, -1, 58, 0, 15], "61": [47, -1, 59, 0, 15], "62": [48, -1, 1, 0, 15], "63": [49, -1, 2, 0, 15], "64": [50, -1, 60, 0, 15], "65": [51, -1, 61, 0, 15], "66": [52, -1, 62, 0, 15], "67": [53, -1, 0, 0, 15], "68": [54, -1, 73, 0, 15], "69": [55, -1, 74, 0, 15], "70": [56, -1, 75, 0, 15], "71": [57, -1, 63, 0, 15], "72": [58, -1, 64, 0, 15], "73": [59, -1, 65, 0, 15], "74": [60, -1, 66, 0, 15], "75": [61, -1, 67, 0, 15], "76": [62, -1, 68, 0, 15], "77": [63, -1, 69, 0, 15], "78": [64, -1, 70, 0, 15], "79": [65, -1, 71, 0, 15], "80": [66, -1, 72, 0, 15], "85": [71, -1, 81, 1, 15], "86": [72, -1, 82, 1, 15], "87": [73, -1, 83, 1, 15], "88": [74, -1, 91, 1, 15], "89": [75, -1, 92, 1, 15], "90": [76, -1, 93, 1, 15], "91": [77, -1, 94, 1, 15], "92": [78, -1, 95, 1, 15], "93": [79, -1, 96, 1, 15], "94": [80, -1, 97, 1, 15], "95": [81, -1, 98, 1, 15], "96": [82, -1, 99, 1, 15], "97": [83, -1, 90, 1, 15], "98": [84, -1, 84, 1, 15], "99": [85, -1, 85, 1, 15], "100": [86, -1, 86, 1, 15], "101": [87, -1, 87, 1, 15], "102": [88, -1, 88, 1, 15], "103": [89, -1, 89, 1, 15], "170": [170, -1, 120, 1, 2], "171": [171, -1, 121, 1, 2], "172": [172, -1, 122, 1, 2], "173": [173, -1, 123, 1, 2], "174": [174, -1, 124, 1, 2], "175": [175, -1, 125, 1, 2], "176": [176, -1, 126, 1, 2], "177": [177, -1, 127, 1, 2], "178": [178, -1, 128, 1, 4], "179": [179, -1, 129, 1, 4], "180": [180, -1, 130, 1, 4], "181": [181, -1, 131, 1, 4], "182": [182, -1, 132, 1, 4], "183": [183, -1, 133, 1, 4], "184": [184, -1, 134, 1, 4], "185": [185, -1, 135, 1, 4], "186": [186, -1, 136, 1, 7], "187": [187, -1, 137, 1, 7], "188": [188, -1, 138, 1, 7], "189": [189, -1, 139, 1, 7], "190": [190, -1, 140, 1, 7], "191": [191, -1, 141, 1, 7], "192": [192, -1, 142, 1, 7], "193": [193, -1, 143, 1, 7], "194": [194, -1, 144, 1, 10], "195": [195, -1, 145, 1, 10], "196": [196, -1, 146, 1, 10], "197": [197, -1, 147, 1, 10], "198": [198, -1, 148, 1, 10], "199": [199, -1, 149, 1, 10], "200": [200, -1, 150, 1, 10], "201": [201, -1, 151, 1, 10], "202": [202, -1, 152, 1, 12], "203": [203, -1, 153, 1, 12], "204": [204, -1, 154, 1, 12], "205": [205, -1, 155, 1, 12], "206": [206, -1, 156, 1, 12], "207": [207, -1, 157, 1, 12], "208": [208, -1, 158, 1, 12], "209": [209, -1, 159, 1, 12], "380": [380, -1, 330, 1, 12], "381": [381, -1, 331, 1, 12], "382": [382, -1, 332, 1, 12], "390": [390, -1, 340, 1, 12], "391": [391, -1, 341, 1, 12], "392": [392, -1, 342, 1, 12], "393": [393, -1, 343, 1, 12], "400": [400, -1, 400, 0, 16], "401": [401, -1, 418, 0, 16], "402": [402, -1, 419, 0, 16], "403": [403, -1, 421, 0, 16], "404": [404, -1, 401, 0, 16], "405": [405, -1, 402, 0, 16], "406": [406, -1, 403, 1, 16], "407": [407, -1, 404, 1, 16], "408": [408, -1, 405, 1, 16], "409": [409, -1, 406, 1, 16], "410": [410, -1, 407, 1, 16], "411": [411, -1, 420, 0, 16], "414": [414, -1, 408, 1, 16], "415": [415, -1, 409, 1, 16], "416": [416, -1, 410, 1, 16], "417": [417, -1, 411, 1, 16], "418": [418, -1, 416, 0, 16], "419": [419, -1, 417, 0, 16], "420": [420, -1, 412, 1, 16], "421": [421, -1, 413, 1, 16], "422": [422, -1, 414, 1, 16], "423": [423, -1, 415, 1, 16], "450": [450, -1, 450, 1, 2], "451": [451, -1, 451, 1, 2], "452": [452, -1, 452, 1, 2], "453": [453, -1, 453, 1, 2], "454": [454, -1, 454, 1, 4], "455": [455, -1, 455, 1, 4], "456": [456, -1, 456, 1, 4], "457": [457, -1, 457, 1, 4], "458": [458, -1, 458, 1, 7], "459": [459, -1, 459, 1, 7], "460": [460, -1, 460, 1, 7], "461": [461, -1, 461, 1, 7], "462": [462, -1, 462, 1, 10], "463": [463, -1, 463, 1, 10], "464": [464, -1, 464, 1, 10], "465": [465, -1, 465, 1, 10], "466": [466, -1, 466, 1, 12], "467": [467, -1, 467, 1, 12], "468": [468, -1, 468, 1, 12], "469": [469, -1, 469, 1, 12], "510": [510, -1, 510, 1, 16], "511": [511, -1, 511, 1, 16], "512": [512, -1, 512, 1, 16], "513": [513, -1, 513, 1, 16], "600": [600, -1, 600, 0, 17], "601": [601, -1, 601, 0, 17], "602": [602, -1, 602, 0, 17], "603": [603, -1, 603, 0, 17], "604": [604, -1, 604, 0, 17], "605": [605, -1, 605, 0, 17], "606": [606, -1, 606, 0, 17], "607": [607, -1, 607, 0, 17], "608": [608, -1, 608, 0, 17], "609": [609, -1, 609, 0, 17], "610": [610, -1, 610, 0, 17], "611": [611, -1, 611, 0, 17], "612": [612, -1, 612, 0, 17], "613": [613, -1, 613, 0, 17], "614": [614, -1, 614, 0, 17], "615": [615, -1, 615, 1, 17], "616": [616, -1, 616, 0, 17]}')   # 曲 → [ファイル, 副, 番号, 戦場, 分類](同梱の元の表)

def read_text(p):
    raw = open(p, 'rb').read()
    if raw.startswith(b'\xef\xbb\xbf'): return raw[3:].decode('utf-8', 'replace'), 'utf-8-sig'
    for enc in ('utf-8', 'cp932'):
        try: return raw.decode(enc), enc
        except UnicodeDecodeError: pass
    return raw.decode('utf-8', 'replace'), 'utf-8'

def load_orig():
    t = {int(k): v for k, v in ORIG.items()}
    if os.path.exists(TABF):
        try:
            txt, _ = read_text(TABF); t2 = {}
            for line in txt.splitlines():
                if line.startswith('#') or not line.strip(): continue
                p = [int(v) for v in line.split('\t')[:6]]
                if p[3] >= 0: t2[p[0]] = p[1:6]
            if t2: t = t2
        except Exception as e:
            messagebox.showwarning(_T('曲の表'), _T('DW8E_BgmTable.txt が読めないので 同梱の表を使います\n%s') % e)
    return t

def res_files():
    out = set()
    if os.path.isdir(RES):
        for n in os.listdir(RES):
            m = re.match(r'B00(\d{3})\.bin$', n, re.I)
            if m: out.add(int(m.group(1)))
    return out

def ogg_info(raw):
    """(422) Ogg Vorbis の (毎秒の数, チャンネル, 長さの数) か 例外"""
    if raw[:4] != b'OggS': raise ValueError(_T('Ogg のファイルではありません(頭が OggS でない)'))
    k = raw.find(b'\x01vorbis', 0, 4096)
    if k < 0: raise ValueError(_T('Vorbis ではありません(Opus・FLAC 入りの ogg は使えません)'))
    ch = raw[k + 11]; rate = struct.unpack_from('<I', raw, k + 12)[0]
    p = raw.rfind(b'OggS'); gran = struct.unpack_from('<q', raw, p + 6)[0] if p >= 0 else 0
    return rate, ch, gran

def make_kovs(raw, loop_samples=0, no_loop=False):
    """(422) Ogg → RES\\B00ddd.bin の中身(_L1G0000 + KOVS + 頭 0x100 バイトを番号で XOR した Ogg)"""
    ogg = bytearray(raw)
    for i in range(min(0x100, len(ogg))): ogg[i] ^= i
    kovs = b'KOVS' + struct.pack('<7I', len(raw), loop_samples, 0, 1 if no_loop else 0, 0, 0, 0)
    total = 0x1C + len(kovs) + len(ogg)
    head = b'_L1G0000' + struct.pack('<5I', total, 0x1C, 0, 1, 0x1C)
    return head + kovs + bytes(ogg)

class Ini:
    def __init__(self, path):
        self.path = path
        txt, self.enc = read_text(path)
        self.nl = '\r\n' if '\r\n' in txt else '\n'
        self.lines = txt.split(self.nl)
    def section(self, name):
        s = e = None
        for i, l in enumerate(self.lines):
            m = re.match(r'\s*\[(.+?)\]', l)
            if m:
                if s is not None and e is None: e = i
                if m.group(1).strip().lower() == name.lower(): s = i
        if s is not None and e is None: e = len(self.lines)
        return s, e
    def items(self, name):
        s, e = self.section(name); out = []
        if s is None: return out
        for l in self.lines[s + 1:e]:
            if '=' in l and not l.lstrip().startswith(';'):
                k, v = l.split('=', 1); out.append((k.strip(), v.strip()))
        return out
    def get(self, name, key, default=None):
        for k, v in self.items(name):
            if k.lower() == key.lower(): return v
        return default
    def set(self, name, key, val):
        s, e = self.section(name)
        if s is None:
            self.lines += ['', '[%s]' % name, '%s=%s' % (key, val)]; return
        for i in range(s + 1, e):
            l = self.lines[i]
            if '=' in l and not l.lstrip().startswith(';') and l.split('=', 1)[0].strip().lower() == key.lower():
                self.lines[i] = '%s=%s' % (key, val); return
        self.lines.insert(e, '%s=%s' % (key, val))
    def replace_keys(self, name, keep, new_lines, head=None):
        s, e = self.section(name)
        if s is None:
            self.lines += [''] + (head or []) + ['[%s]' % name] + new_lines; return
        body = [l for l in self.lines[s + 1:e]
                if not ('=' in l and not l.lstrip().startswith(';')) or keep(l.split('=', 1)[0].strip())]
        while body and not body[-1].strip(): body.pop()
        last = max([k for k, l in enumerate(body) if '=' in l and not l.lstrip().startswith(';')] or [-1])
        if 0 <= last < len(body) - 1:   # (362) 次の節の前の説明の行より前に入れる
            self.lines[s + 1:e] = body[:last + 1] + new_lines + body[last + 1:] + ['']
        elif last < 0:   # (420) 値の行が無い時は 節の頭に入れる(後ろの説明の行は 次の節の説明)
            while body and not body[0].strip(): body.pop(0)
            self.lines[s + 1:e] = new_lines + ([''] if body else []) + body + ['']
        else:
            self.lines[s + 1:e] = body + new_lines + ['']
    def save(self):
        bak = self.path + '.bgm.bak'
        if not os.path.exists(bak): shutil.copy(self.path, bak)
        t = self.nl.join(self.lines)
        if not t.endswith(self.nl): t += self.nl
        open(self.path, 'wb').write(t.encode(self.enc))

class App:
    def __init__(self, root):
        self.root = root
        root.title(_T('DW8E 曲の表の編集 (424)'))
        if not os.path.exists(INI):
            messagebox.showerror('version.ini', _T('version.ini が見つかりません。ゲームのフォルダに置いてください。')); root.destroy(); return
        self.orig = load_orig()
        self.res = res_files()
        self.ini = Ini(INI)
        self.custom = {}   # 曲 → [ファイル, 分類, 戦場, 番号, 名前, 説明]
        tx = {}
        for k, v in self.ini.items(TEXT_SEC):
            if k.isdigit(): tx[int(k)] = v
        self.tx = tx
        for k, v in self.ini.items('BgmTable'):
            if not k.isdigit(): continue
            p = [int(x) for x in re.findall(r'-?\d+', v)]
            if not p: continue
            i = int(k)
            self.custom[i] = [p[0], p[1] if len(p) > 1 else 15, p[2] if len(p) > 2 else 1, p[3] if len(p) > 3 else i,
                              tx.get(NAME_BASE + i, ''), tx.get(SUB_BASE + i, '')]
        self.sbgm = {}   # (362) 戦場 → 曲
        for k, v in self.ini.items('StageRule'):
            m = re.match(r'Bgm(\d+)$', k, re.I); n = re.match(r'\s*(\d+)', v)
            if m and n: self.sbgm[int(m.group(1))] = int(n.group(1))
        self.snames = {}
        for k, v in self.ini.items('FreeMode'):
            m = re.match(r'StageName(\d+)$', k)
            if m and v.strip(): self.snames[int(m.group(1))] = v.split(';')[0].strip()
        self.rnd = {}   # (420) 曲 → 候補
        for k, v in self.ini.items('BgmRandom'):
            if k.isdigit() and v.strip(): self.rnd[int(k)] = v.strip()
        self.catn = {}   # (421) 分類 → 名前
        for k, v in self.ini.items(TEXT_SEC):
            m = re.match(r'4:(\d+)$', k)
            if m and CAT_TEXT <= int(m.group(1)) < CAT_TEXT + len(CATS) and v.strip(): self.catn[int(m.group(1)) - CAT_TEXT] = v.strip()
        self.build()
        self.refresh()

    def name_of(self, i):
        if i in self.custom and self.custom[i][4]: return self.custom[i][4]
        return self.tx.get(NAME_BASE + i) or NAMES.get(str(i), '')
    def sub_of(self, i):
        if i in self.custom and self.custom[i][5]: return self.custom[i][5]
        return self.tx.get(SUB_BASE + i) or SUBS.get(str(i), '')
    def entry(self, i):
        """(ファイル, 分類, 戦場, 番号) か None"""
        if i in self.custom:
            v = self.custom[i]
            return None if v[0] < 0 else (v[0], v[1], v[2], v[3])
        if i in self.orig:
            f, _, n, b, c = self.orig[i]; return (f, c, b, n)
        return None
    def used_numbers(self, skip=None):
        u = {}
        for i in range(850):
            if i == skip: continue
            e = self.entry(i)
            if e: u.setdefault(e[3], []).append(i)
        return u
    def used_files(self):
        return set(e[0] for e in (self.entry(i) for i in range(850)) if e)

    def build(self):
        top = ttk.Frame(self.root); top.pack(fill='x', padx=6, pady=4)
        ttk.Label(top, text=_T('分類')).pack(side='left')
        self.fcat = ttk.Combobox(top, state='readonly', width=24, values=[_T('(全部)')] + self.cat_labels())
        self.fcat.current(0); self.fcat.pack(side='left', padx=4); self.fcat.bind('<<ComboboxSelected>>', lambda e: self.refresh())
        self.fempty = tk.BooleanVar(value=False)
        ttk.Checkbutton(top, text=_T('空き枠だけ'), variable=self.fempty, command=self.refresh).pack(side='left', padx=8)
        self.dlc = tk.BooleanVar(value=(self.ini.get('Sound', 'UnlockBgmDlc', '0') or '0').strip() not in ('0', ''))
        ttk.Checkbutton(top, text=_T('DLC の番号の曲も使えるように(UnlockBgmDlc)'), variable=self.dlc).pack(side='left', padx=8)
        ttk.Button(top, text=_T('保存(version.ini)'), command=self.save).pack(side='right')
        self.free = ttk.Label(self.root, text='', foreground='#336'); self.free.pack(fill='x', padx=6)
        mid = ttk.Frame(self.root); mid.pack(fill='both', expand=True, padx=6)
        cols = ('id', 'cat', 'file', 'num', 'battle', 'name', 'sub', 'state')
        self.tv = ttk.Treeview(mid, columns=cols, show='headings', height=20)
        for c, t, w in zip(cols, (_T('曲'), _T('分類'), _T('ファイル(RES)'), _T('番号'), _T('出す所'), _T('名前'), _T('説明'), _T('状態')), (45, 160, 110, 50, 50, 200, 170, 90)):
            self.tv.heading(c, text=t); self.tv.column(c, width=w, anchor='w')
        sb = ttk.Scrollbar(mid, orient='vertical', command=self.tv.yview); self.tv.configure(yscrollcommand=sb.set)
        self.tv.pack(side='left', fill='both', expand=True); sb.pack(side='left', fill='y')
        self.tv.bind('<<TreeviewSelect>>', self.on_sel)
        ed = ttk.LabelFrame(self.root, text=_T('選んだ枠')); ed.pack(fill='x', padx=6, pady=6)
        self.lid = ttk.Label(ed, text=_T('曲: -')); self.lid.grid(row=0, column=0, sticky='w', padx=4)
        ttk.Label(ed, text=_T('名前')).grid(row=0, column=1); self.ename = ttk.Entry(ed, width=30); self.ename.grid(row=0, column=2, padx=4)
        ttk.Label(ed, text=_T('説明')).grid(row=1, column=1); self.esub = ttk.Entry(ed, width=30); self.esub.grid(row=1, column=2, padx=4)
        ttk.Label(ed, text=_T('分類')).grid(row=0, column=3)
        self.ecat = ttk.Combobox(ed, state='readonly', width=24, values=self.cat_labels()); self.ecat.grid(row=0, column=4, padx=4)
        ttk.Label(ed, text=_T('ファイル B00')).grid(row=1, column=3); self.efile = ttk.Entry(ed, width=6); self.efile.grid(row=1, column=4, sticky='w', padx=4)
        ttk.Label(ed, text=_T('番号')).grid(row=2, column=1); self.enum = ttk.Entry(ed, width=6); self.enum.grid(row=2, column=2, sticky='w', padx=4)
        ttk.Label(ed, text=_T('出す所')).grid(row=2, column=3)   # (420) 0 = 軍略 / 1 = 戦場 / 2 = 両方
        self.ebat = ttk.Combobox(ed, state='readonly', width=24, values=PLACES); self.ebat.grid(row=2, column=4, padx=4, sticky='w')
        ttk.Button(ed, text=_T('この枠に設定'), command=self.apply).grid(row=0, column=5, padx=4)
        ttk.Button(ed, text=_T('元に戻す'), command=self.reset).grid(row=1, column=5, padx=4)
        ttk.Button(ed, text=_T('ogg から作る…'), command=self.from_ogg).grid(row=2, column=5, padx=4)   # (422)
        ttk.Label(ed, text=_T('ループの始め(秒)')).grid(row=3, column=1)
        self.eloop = ttk.Entry(ed, width=8); self.eloop.grid(row=3, column=2, sticky='w', padx=4); self.eloop.insert(0, '0')
        ttk.Label(ed, text=_T('(422) ogg から作る時: 曲の終わりから戻る所。0 = 頭から。-1 = 繰り返さない'), foreground='#336').grid(row=3, column=3, columnspan=3, sticky='w')
        sf = ttk.LabelFrame(self.root, text=_T('戦場の曲(曲選びが「初期設定曲」の時にこの戦場で鳴らす曲)')); sf.pack(fill='x', padx=6, pady=(0, 6))
        ttk.Label(sf, text=_T('戦場')).grid(row=0, column=0, padx=4)
        self.stl = [i for i in list(range(0, 30)) + list(range(140, 180))]
        self.est = ttk.Combobox(sf, state='readonly', width=28, values=[self.stage_label(i) for i in self.stl]); self.est.grid(row=0, column=1, padx=4)
        self.est.bind('<<ComboboxSelected>>', self.on_stage)
        ttk.Label(sf, text=_T('曲')).grid(row=0, column=2, padx=4)
        self.esong = ttk.Combobox(sf, state='readonly', width=46); self.esong.grid(row=0, column=3, padx=4)
        ttk.Button(sf, text=_T('この戦場に設定'), command=self.st_apply).grid(row=0, column=4, padx=4)
        ttk.Button(sf, text=_T('ゲームのまま'), command=self.st_clear).grid(row=0, column=5, padx=4)
        self.lst = ttk.Label(sf, text='', foreground='#336', wraplength=900, justify='left'); self.lst.grid(row=1, column=0, columnspan=6, sticky='w', padx=4, pady=2)
        cf = ttk.LabelFrame(self.root, text=_T('分類の名前(421、曲選びのタブの名前。[Text] 4:881〜898)')); cf.pack(fill='x', padx=6, pady=(0, 6))
        self.ccat = ttk.Combobox(cf, state='readonly', width=28, values=self.cat_labels()); self.ccat.grid(row=0, column=0, padx=4)
        self.ccat.bind('<<ComboboxSelected>>', self.c_sel)
        ttk.Label(cf, text=_T('名前')).grid(row=0, column=1, padx=4)
        self.cname = ttk.Entry(cf, width=30); self.cname.grid(row=0, column=2, padx=4)
        ttk.Button(cf, text=_T('この分類の名前にする'), command=self.c_apply).grid(row=0, column=3, padx=4)
        ttk.Button(cf, text=_T('元の名前'), command=self.c_clear).grid(row=0, column=4, padx=4)
        rf = ttk.LabelFrame(self.root, text=_T('画面の曲のランダム(420、[BgmRandom])= この曲を鳴らす時に 候補から選んで代える')); rf.pack(fill='x', padx=6, pady=(0, 6))
        ttk.Label(rf, text=_T('曲')).grid(row=0, column=0, padx=4)
        self.rkeys = list(range(600, 617)) + [i for i in range(0, 600) if i in NAMES_INT]
        self.rkey = ttk.Combobox(rf, state='readonly', width=28, values=['%d %s' % (i, NAMES.get(str(i), '')) for i in self.rkeys]); self.rkey.grid(row=0, column=1, padx=4)
        self.rkey.bind('<<ComboboxSelected>>', self.r_sel)
        ttk.Label(rf, text=_T('候補')).grid(row=0, column=2, padx=4)
        self.rval = ttk.Entry(rf, width=40); self.rval.grid(row=0, column=3, padx=4)
        ttk.Button(rf, text=_T('この曲に設定'), command=self.r_apply).grid(row=0, column=4, padx=4)
        ttk.Button(rf, text=_T('ゲームのまま'), command=self.r_clear).grid(row=0, column=5, padx=4)
        ttk.Label(rf, text=_T('候補の書き方: 曲の番号・範囲(例 0-33,85-103)/ battle = 戦場の曲全部 / strategy = 軍略の曲全部 / all = 両方 / setting = ゲームの曲選びで選んだ曲(ランダムなら戦場の曲から)'),
                  foreground='#336', wraplength=900, justify='left').grid(row=1, column=0, columnspan=6, sticky='w', padx=4)
        self.lrd = ttk.Label(rf, text='', foreground='#336', wraplength=900, justify='left'); self.lrd.grid(row=2, column=0, columnspan=6, sticky='w', padx=4, pady=2)
        ttk.Label(rf, text=_T('次の曲のキー')).grid(row=3, column=0, padx=4)   # (421)
        self.rkeyv = ttk.Combobox(rf, width=10, values=['', 'Shift', 'Ctrl', 'Alt', 'Tab', 'Space'] + ['F%d' % i for i in range(1, 13)])
        self.rkeyv.grid(row=3, column=1, sticky='w', padx=4); self.rkeyv.set(self.ini.get('BgmRandom', 'NextKey', 'Shift') or '')
        self.rend = tk.BooleanVar(value=(self.ini.get('BgmRandom', 'NextOnEnd', '1') or '0').strip() not in ('0', ''))
        ttk.Checkbutton(rf, text=_T('1 曲鳴り終わったら次の曲(NextOnEnd)'), variable=self.rend).grid(row=3, column=2, columnspan=3, sticky='w', padx=4)
        self.msg = ttk.Label(self.root, text='', foreground='#a33'); self.msg.pack(fill='x', padx=6, pady=(0, 6))
        self.r_refresh()
        self.st_refresh()
        self.sel = None

    def cat_name(self, c):
        return self.catn.get(c) or CATS[c]
    def cat_labels(self):
        return ['%d %s' % (i, self.cat_name(i)) for i in range(len(CATS))]
    def c_refresh(self):
        v = self.cat_labels()
        for cb, pre in ((self.fcat, [_T('(全部)')]), (self.ecat, []), (self.ccat, [])):
            i = cb.current(); cb.config(values=pre + v)
            if i >= 0: cb.current(i)
        self.refresh()
    def c_sel(self, e=None):
        c = self.ccat.current()
        self.cname.delete(0, 'end'); self.cname.insert(0, self.cat_name(c))
    def c_apply(self):
        c = self.ccat.current()
        if c < 0: messagebox.showerror(_T('分類の名前'), _T('分類を選んでください')); return
        v = self.cname.get().strip()
        if not v or v == CATS[c]: self.c_clear(); return
        self.catn[c] = v; self.c_refresh()
        self.msg.config(text=_T('分類 %d の名前を %s にしました(まだ保存していません)') % (c, v))
    def c_clear(self):
        c = self.ccat.current()
        if c < 0: return
        self.catn.pop(c, None); self.c_sel(); self.c_refresh()
        self.msg.config(text=_T('分類 %d の名前を 元に戻しました(まだ保存していません)') % c)
    def r_refresh(self):
        self.lrd.config(text=_T('設定済み: ') + (' / '.join('%d %s → %s' % (k, self.name_of(k), v) for k, v in sorted(self.rnd.items())) or _T('なし')))
    def r_sel(self, e=None):
        k = self.rkeys[self.rkey.current()]
        self.rval.delete(0, 'end'); self.rval.insert(0, self.rnd.get(k, ''))
    def r_apply(self):
        if self.rkey.current() < 0: messagebox.showerror(_T('画面の曲のランダム'), _T('曲を選んでください')); return
        k = self.rkeys[self.rkey.current()]; v = self.rval.get().strip()
        if not v: self.r_clear(); return
        for w in re.split(r'[\s,|]+', v):
            if w and not re.match(r'^(\d+(-\d+)?|battle|strategy|all|setting)$', w, re.I):
                messagebox.showerror(_T('画面の曲のランダム'), _T('候補 %s が分かりません(番号・範囲・battle・strategy・all・setting)') % w); return
        self.rnd[k] = v; self.r_refresh()
        self.msg.config(text=_T('曲 %d を 鳴らす時に %s から選ぶようにしました(まだ保存していません)') % (k, v))
    def r_clear(self):
        if self.rkey.current() < 0: return
        k = self.rkeys[self.rkey.current()]
        self.rnd.pop(k, None); self.rval.delete(0, 'end'); self.r_refresh()
        self.msg.config(text=_T('曲 %d を ゲームのまま にしました(まだ保存していません)') % k)
    def stage_label(self, i):
        return '%d %s' % (i, self.snames.get(i, ''))
    def song_list(self):
        out = []
        for i in range(850):
            e = self.entry(i)
            if not e or e[2] not in (1, 2): continue   # (420) 戦場の曲・両方
            out.append((e[3] + 1, i, _T('%d.%s (曲 %d / B00%03d)') % (e[3] + 1, self.name_of(i), i, e[0])))
        out.sort()
        return out
    def st_refresh(self):
        self.songs = self.song_list()
        self.esong.config(values=[t for _, _, t in self.songs])
        if self.sbgm:
            parts = []
            for st, sg in sorted(self.sbgm.items()):
                e = self.entry(sg)
                parts.append('%s → %s%s' % (self.stage_label(st), '%d.%s' % (e[3] + 1, self.name_of(sg)) if e else _T('曲 %d') % sg, ' (B00%03d)' % e[0] if e else ''))
            self.lst.config(text=_T('設定済み: ') + ' / '.join(parts))
        else:
            self.lst.config(text=_T('設定済み: なし(全部ゲームのまま)'))
    def on_stage(self, e=None):
        st = self.stl[self.est.current()]
        sg = self.sbgm.get(st)
        for k, (_, i, _) in enumerate(self.songs):
            if i == sg: self.esong.current(k); return
        self.esong.set('')
    def st_apply(self):
        if self.est.current() < 0 or self.esong.current() < 0:
            messagebox.showerror(_T('戦場の曲'), _T('戦場と曲を選んでください')); return
        st = self.stl[self.est.current()]; sg = self.songs[self.esong.current()][1]
        self.sbgm[st] = sg; self.st_refresh()
        self.msg.config(text=_T('戦場 %d の曲を 曲 %d にしました(まだ保存していません)') % (st, sg))
    def st_clear(self):
        if self.est.current() < 0: return
        st = self.stl[self.est.current()]
        self.sbgm.pop(st, None); self.esong.set(''); self.st_refresh()
        self.msg.config(text=_T('戦場 %d の曲を ゲームのまま にしました(まだ保存していません)') % st)

    def fstr(self, f):
        if f is None or f < 0: return ''
        return 'B00%03d%s' % (f, '' if f in self.res else _T(' (無い)')) if self.res else 'B00%03d' % f

    def row(self, i):
        e = self.entry(i)
        if i in self.custom: state = _T('消す') if e is None else _T('追加') if i not in self.orig else _T('変更')
        elif e: state = _T('元') + ('(DLC)' if is_dlc(i) else '')
        elif i in MOVIE: state = _T('ムービー用(使わない)')
        else: state = _T('空き')
        if not e: return (i, '', '', '', '', self.name_of(i), self.sub_of(i), state)
        f, c, b, n = e
        return (i, '%d %s' % (c, self.cat_name(c) if 0 <= c < 18 else '?'), self.fstr(f), n + 1, PLACE_SHORT[b] if 0 <= b <= 3 else str(b), self.name_of(i), self.sub_of(i), state)

    def refresh(self):
        self.tv.delete(*self.tv.get_children())
        fc = self.fcat.current() - 1
        for i in range(850):
            r = self.row(i)
            if self.fempty.get() and r[7] != _T('空き'): continue
            if fc >= 0 and not str(r[1]).startswith('%d ' % fc): continue
            self.tv.insert('', 'end', iid=str(i), values=r)
        if self.res:
            un = sorted(self.res - self.used_files())
            self.free.config(text=_T('RES に有るが 曲の表で使っていないファイル: ') + (', '.join('B00%03d' % f for f in un) if un else _T('なし')))
        else:
            self.free.config(text=_T('RES フォルダが見つかりません(ファイルの有る無しは分かりません)'))

    def suggest_num(self, i):
        u = self.used_numbers(i)
        if i not in u: return i
        for n in list(range(850)):
            if n not in u: return n
        return i

    def on_sel(self, e=None):
        s = self.tv.selection()
        if not s: return
        i = int(s[0]); self.sel = i
        self.lid.config(text=_T('曲: %d') % i)
        self.ename.delete(0, 'end'); self.ename.insert(0, self.name_of(i))
        self.esub.delete(0, 'end'); self.esub.insert(0, self.sub_of(i))
        en = self.entry(i)
        if en: f, c, b, n = en
        else: f, c, b, n = -1, 0, 1, self.suggest_num(i)
        self.ecat.current(c if 0 <= c < 18 else 0)
        self.efile.delete(0, 'end'); self.efile.insert(0, '%03d' % f if f >= 0 else '')
        self.enum.delete(0, 'end'); self.enum.insert(0, str(n + 1))
        self.ebat.current(b if 0 <= b <= 3 else 1)
        self.msg.config(text=_T('この曲の番号はゲームの決まりで 軍略の曲選び・ランダムには出ません(戦場の曲にはできます)') if i in NO_BATTLE else '')

    def free_file(self):
        """(422) RES に無く 曲の表でも使っていない ファイルの番号(644 から)"""
        used = self.used_files() | set(self.res)
        for f in list(range(644, 1000)) + list(range(0, 644)):
            if f not in used and not os.path.exists(os.path.join(RES, 'B00%03d.bin' % f)): return f
        return None
    def from_ogg(self):
        i = self.sel
        if i is None: messagebox.showerror(_T('ogg から作る'), _T('先に 表で枠を選んでください(空き枠がおすすめ)')); return
        path = filedialog.askopenfilename(title=_T('Ogg Vorbis の曲を選ぶ'), filetypes=[('Ogg Vorbis', '*.ogg'), (_T('すべて'), '*.*')])
        if not path: return
        try:
            raw = open(path, 'rb').read(); rate, ch, gran = ogg_info(raw)
        except Exception as e:
            messagebox.showerror(_T('ogg から作る'), '%s\n%s' % (os.path.basename(path), e)); return
        if rate != 48000 and not messagebox.askyesno(_T('ogg から作る'), _T('毎秒の数が %d です(ゲームの曲は 48000)。このまま作りますか?') % rate): return
        try: ls = float(self.eloop.get() or '0')
        except ValueError: messagebox.showerror(_T('ループ'), _T('ループの始めは 秒の数で')); return
        no_loop = ls < 0
        loop = 0 if no_loop else int(round(ls * rate))
        if gran and loop >= gran: messagebox.showerror(_T('ループ'), _T('ループの始めが 曲の長さ(%.1f 秒)より後です') % (gran / rate)); return
        f = self.free_file()
        if f is None: messagebox.showerror(_T('ogg から作る'), _T('空いているファイルの番号が有りません')); return
        os.makedirs(RES, exist_ok=True)
        dst = os.path.join(RES, 'B00%03d.bin' % f)
        try: open(dst, 'wb').write(make_kovs(raw, loop, no_loop))
        except Exception as e: messagebox.showerror(_T('ogg から作る'), str(e)); return
        self.res.add(f)
        self.efile.delete(0, 'end'); self.efile.insert(0, '%03d' % f)
        if not self.ename.get().strip() or not self.entry(i):
            self.ename.delete(0, 'end'); self.ename.insert(0, os.path.splitext(os.path.basename(path))[0])
        # (423) ここで表を作り直すと 選び直し(on_sel)が走って 入れたファイル・名前が消えていた。「この枠に設定」で表に出る
        self.msg.config(text=_T('RES\\B00%03d.bin を作りました(%.1f 秒、%d Hz、%d ch、ループ %s)。分類・名前を決めて「この枠に設定」→ 保存してください')
                        % (f, gran / rate if rate else 0, rate, ch, _T('無し') if no_loop else _T('%.1f 秒から') % (loop / rate)))

    def apply(self):
        i = self.sel
        if i is None: return
        try: f = int(self.efile.get()); n = int(self.enum.get()) - 1
        except ValueError: messagebox.showerror(_T('数字'), _T('ファイル と 番号 に数字を入れてください')); return
        if not 0 <= f <= 999: messagebox.showerror(_T('ファイル'), _T('ファイルは 0〜999(RES\\B00ddd.bin の ddd)')); return
        if not 0 <= n <= 849: messagebox.showerror(_T('番号'), _T('番号は 1〜850')); return
        if i in MOVIE and not messagebox.askyesno(_T('ムービー用(使わない)'), _T('この枠(617〜646)はゲームのムービー用の隠れた曲です。ここに入れると ムービーで曲が 2 つ鳴ります。647〜699 の空き枠を使ってください。このまま設定しますか?')): return
        if self.res and f not in self.res and not messagebox.askyesno(_T('ファイル'), _T('RES\\B00%03d.bin が有りません。このまま設定しますか?') % f): return
        u = self.used_numbers(i)
        if n in u: messagebox.showerror(_T('番号'), _T('番号 %d は 曲 %s が使っています。ほかの番号にしてください(例 %d)') % (n + 1, ', '.join(map(str, u[n])), self.suggest_num(i) + 1)); return
        other = [j for j in range(850) if j != i and self.entry(j) and self.entry(j)[0] == f]
        if other and not messagebox.askyesno(_T('同じファイル'), _T('B00%03d は 曲 %s も鳴らしています。このまま設定しますか?') % (f, ', '.join(map(str, other)))): return
        name = self.ename.get().strip(); sub = self.esub.get().strip()
        pl = self.ebat.current()
        if pl < 0: pl = 1
        self.custom[i] = [f, self.ecat.current(), pl, n, name, sub]
        self.refresh(); self.tv.selection_set(str(i)); self.tv.see(str(i))
        self.msg.config(text=_T('曲 %d を設定しました(まだ保存していません)') % i)

    def reset(self):
        i = self.sel
        if i is None: return
        self.custom.pop(i, None); self.tx.pop(NAME_BASE + i, None); self.tx.pop(SUB_BASE + i, None)
        self.refresh(); self.tv.selection_set(str(i)); self.on_sel()
        self.msg.config(text=_T('曲 %d を元に戻しました(まだ保存していません)') % i)

    def save(self):
        ini = self.ini
        bt = ['%d=%d,%d,%d,%d' % (i, v[0], v[1], v[2], v[3]) for i, v in sorted(self.custom.items())]
        ini.replace_keys('BgmTable', lambda k: False, bt, head=[
            HEAD_JA, HEAD_EN])
        for k, l in enumerate(ini.lines):   # (420) 前の説明の行を新しい説明に
            if l.startswith('; (340) 曲の表の書き換え'): ini.lines[k] = HEAD_JA
            elif l.startswith('; (340) BGM table overrides'): ini.lines[k] = HEAD_EN
        ini.replace_keys('BgmRandom', lambda k: False, ['NextKey=%s' % self.rkeyv.get().strip(), 'NextOnEnd=%d' % (1 if self.rend.get() else 0)] + ['%d=%s' % (k, v) for k, v in sorted(self.rnd.items())], head=[
            '; (420) 画面の曲のランダム(DW8E_BgmEdit.pyw でも作れます)。曲=候補: その曲を鳴らす時に 候補から 1 つ選んで代わりに鳴らす(画面に入るたびに引き直し)。例 604=battle(エディットモードの画面)',
            ';   候補 = 曲の番号・範囲(0-33,85-103)/ battle = 戦場の曲全部 / strategy = 軍略の曲全部 / all = 両方 / setting = ゲームの曲選びで選んだ曲(ランダムなら戦場の曲から、初期設定曲ならそのまま)。使える曲だけ',
            '; (420) Menu BGM random. song=candidates: when the game plays that song, play one of the candidates instead (e.g. 604=battle for the Edit Mode screen).',
            ';   Candidates = song numbers / ranges, battle, strategy, all, or setting (the song chosen in the in-game BGM setting). Only unlocked songs',
            '; (421) NextKey = 押すと次の曲(Shift / Ctrl / Alt / Tab / Space / F1〜F12、空 = 無し)、NextOnEnd = 1 で 1 曲鳴り終わったら次の曲(長さは RES の曲のファイルから)',
            '; (421) NextKey = key for the next random song (Shift, Ctrl, Alt, Tab, Space, F1-F12; empty = off). NextOnEnd = 1: next song when the song has played once'])
        tx = []
        for i, v in sorted(self.custom.items()):
            if v[4] and v[4] != NAMES.get(str(i), ''): tx.append('%d=%s' % (NAME_BASE + i, v[4]))
            if v[5] and v[5] != SUBS.get(str(i), ''): tx.append('%d=%s' % (SUB_BASE + i, v[5]))
        mine = set()
        for i in self.custom: mine |= {NAME_BASE + i, SUB_BASE + i}
        gone = set(k for k in range(NAME_BASE, NAME_BASE + 850) if k not in self.tx) | set(k for k in range(SUB_BASE, SUB_BASE + 850) if k not in self.tx)
        tx += ['4:%d=%s' % (CAT_TEXT + c, v) for c, v in sorted(self.catn.items())]   # (421)
        ini.replace_keys(TEXT_SEC, lambda k: not (k.isdigit() and (int(k) in mine or int(k) in gone)) and not re.match(r'4:(88[1-9]|89[0-8])$', k), tx)
        ini.set('Sound', 'UnlockBgmDlc', '1' if self.dlc.get() else '0')
        ini.replace_keys('StageRule', lambda k: not re.match(r'Bgm\d+$', k, re.I), ['Bgm%d=%d' % (st, sg) for st, sg in sorted(self.sbgm.items())], head=[
            '; (354) 戦場ごとの決まり / Per-battlefield rules'])
        try: ini.save()
        except Exception as e: messagebox.showerror(_T('保存'), str(e)); return
        self.ini = Ini(INI)
        self.tx = {int(k): v for k, v in self.ini.items(TEXT_SEC) if k.isdigit()}
        self.st_refresh()
        messagebox.showinfo(_T('保存'), _T('version.ini に保存しました(曲 %d 個、画面の曲のランダム %d 個)。ゲームを起動し直すと反映されます。') % (len(bt), len(self.rnd)))

if __name__ == '__main__':
    root = tk.Tk()
    add_lang_menu(root)
    App(root)
    root.mainloop()
