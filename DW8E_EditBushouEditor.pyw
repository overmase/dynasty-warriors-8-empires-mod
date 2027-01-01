# -*- coding: utf-8 -*-
"""
真・三國無双7 Empires  エディット武将エディタ

開けるファイル(どれも Savedata フォルダの中):
  SystemSave.dat          エディットモードの武将(850 枠)。型・生き様・秘計・能力。
  EditScenarioSaveNN.dat  エディットで作ったシナリオ。シナリオの中のエディット武将の写し(850 枠)。
  QuickSave.dat / EmpireSaveNN.dat
                          遊んでいる途中のセーブ。武将の今の 秘計 6 つ と 体力・攻撃・防御・統率。

使い方:
  1. ゲームを閉じてから、このファイルをダブルクリック(Python 3 が必要)。
  2. 「開く」でファイルを選ぶ(SystemSave.dat はいつもの場所なら自動で開きます)。
  3. 一覧で武将を選び(Ctrl / Shift で複数)、右で値を選んで「選んだ武将に反映」。
  4. 「保存」。元のファイルは同じフォルダに 元の名前.bak_日時 として残ります。

秘計・生き様・型の名前は、同じフォルダの DW8E_EditNames.txt で変えられます(無ければ作ります)。

v1.8: 遊んでいる途中のセーブは 一覧の上のタブで 無双武将 / 汎用武将 / エディット武将 に分けて表示。
  ランダムの対象に「一覧に出ている全員」(タブ・検索で絞った全員)を追加。
  無双・汎用武将の名前とキャラ番号(呂布 = 16 の印)は、mod の version.ini の [Debug] DumpPersons=1 で
  ゲームが書き出す DW8E_Persons.txt から読みます(「武将の名前を読む」で選ぶ。ゲームのフォルダかこのツールの隣なら自動)。

v1.9: ゲームのフォルダの LINKDATA0.BIN も開けます(357EEditor の「NPC」の表と同じ所)。
  無双武将・汎用武将の 秘計 6 つ と 生き様 を変える / ランダムにする(新しく始めるゲームに効く)。
  保存すると LINKDATA0.BIN の中のこの表(約 48KB)だけを書き換え、前の表を このツールの隣の
  LINKDATA_backup フォルダに残します(「LINKDATA の表を元に戻す」で戻せます)。ゲームを閉じてから保存してください。

v1.11: mod(version.ini の [Body] の段・[Edit] CrossGender)で ゲームの範囲の外の値(体型のバーを広げた段・異性の部品)を
  入れて保存した武将は、mod 無しで読み込むと ゲームが落ちます(mod 無しでは その武将を消すこともできません)。
  右の「mod で広げた値」で、その武将を ゲームの範囲に戻す / SystemSave から消す ことができます。一覧の名前に [mod] の印が付きます。

v1.12: 一覧に「Owner」の列(戦場での武将の番号。mod の version.ini の [OfficerMorale] / [OfficerPower] の ID に使う)。
  エディット武将(SystemSave・シナリオ)= 850 + 枠の番号(No − 1)。遊んでいる途中のセーブ・LINKDATA = 番号そのまま。

v1.13: 画面の言葉を 日本語 / English / 繁體中文 に(上のメニュー Language)。mod(CrossArmor)の異性の防具(値 128〜195)も [mod] に入れ、戻すと 0 番の防具にする。
  秘計・生き様・型の名前は 日本語のままです(DW8E_EditNames.txt で変えられます)。
"""
import os
import sys
import struct
import random
import shutil
import datetime
import tkinter as tk
from tkinter import ttk, filedialog, messagebox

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
_TR = {'en': {'名前': 'Name', 'なし': 'none', 'すべて': 'All files', '保存': 'Save', 'DW8E 武将エディタ v1.13': 'DW8E Officer Editor v1.13', '体力': 'HP', '攻撃力': 'Attack', '防御力': 'Defense', '統率力': 'Command', '移動速度': 'Speed', 'SystemSave(エディット武将)': 'SystemSave (edit officers)', 'エディットのシナリオ(シナリオの中のエディット武将)': 'Edit scenario (edit officers inside a scenario)', '遊んでいる途中のセーブ(武将の今の値)': 'Save in progress (current values of officers)', 'LINKDATA0.BIN(無双・汎用武将の元の 秘計・生き様)': 'LINKDATA0.BIN (original stratagems and lifestyles of unique / generic officers)', '無双武将': 'Unique officers', '汎用武将': 'Generic officers', 'エディット武将': 'Edit officers', '武将の行がありません': 'There are no officer rows', '型%d(体%d 攻%d 防%d 統%d)': 'Type %d (HP %d Atk %d Def %d Cmd %d)', '秘計%02d': 'Stratagem %02d', '生き様%02d': 'Lifestyle %02d', '頭の大きさ': 'Head size', '太さ': 'Build', '身長': 'Height', '腕の長さ': 'Arm length', '腰の高さ': 'Waist height', '胸の大きさ': 'Chest size', '輪郭': 'Contour', '顔の部品(枠1)': 'Face part (slot 1)', '顔の部品(枠2)': 'Face part (slot 2)', '顔の部品(枠3)': 'Face part (slot 3)', '髪': 'Hair', '装飾1': 'Accessory 1', '装飾2': 'Accessory 2', '%s(異性 %d)': '%s (opposite gender %d)', '(番号 %d)': '(No. %d)', '対応していないファイルです(大きさ %d バイト)。\n': 'This file is not supported (%d bytes).\n', 'SystemSave.dat / EditScenarioSaveNN.dat / QuickSave.dat / EmpireSaveNN.dat を選んでください': 'Choose SystemSave.dat / EditScenarioSaveNN.dat / QuickSave.dat / EmpireSaveNN.dat', '壊れているか、日本語版のセーブではありません(1 重目の合計が合いません)': 'The file is broken or not a supported save (the first checksum does not match)', 'SystemSave.dat ではないか、壊れています(2 重目の合計が合いません)': 'Not SystemSave.dat, or it is broken (the second checksum does not match)', 'セーブの印がありません': 'The save mark is missing', '武将の表の位置が合いません(違うバージョンのセーブかもしれません)': 'The officer table is not where it should be (the save may be from another version)', '消せるのは SystemSave.dat のエディット武将だけです': 'Only edit officers in SystemSave.dat can be deleted', '空きの枠が無いので 消し方の見本がありません': 'There is no free slot to copy, so the officer cannot be deleted', '保存する前の確かめで失敗しました(保存していません)': 'The check before saving failed (nothing was saved)', '同じフォルダに LINKDATA.IDX がありません': 'LINKDATA.IDX is not in the same folder', 'LINKDATA の 0 番が思っていた形ではありません(圧縮されている?)': 'Entry 0 of LINKDATA is not in the expected form (compressed?)', '武将の表(XL、2103 人 × 0x17)が見つかりません(%d 個)': 'The officer table (XL, 2103 × 0x17) was not found (%d found)', 'LINKDATA0.BIN のこの表が、開いた後に変わっています。読み直してください(保存していません)': 'This table in LINKDATA0.BIN changed after it was opened. Reload it (nothing was saved)', '書いた後の確かめで合いませんでした': 'The check after writing did not match', 'LINKDATA0.BIN に書けません。ゲームや 357EEditor を閉じてから保存してください': 'Cannot write LINKDATA0.BIN. Close the game and 357EEditor before saving', 'この表の控えではありません': 'This is not a backup of this table', 'LINKDATA0.BIN に書けません。ゲームや 357EEditor を閉じてください': 'Cannot write LINKDATA0.BIN. Close the game and 357EEditor', '(そのまま)': '(keep)', '(能力は空欄ならそのまま。※ SystemSave の 能力 と 初期秘計1・2 は、ゲームが\n 能力のタイプの値を使うので効きません)': '(Empty stats are kept. * The stats and initial stratagems 1-2 in SystemSave have no effect,\n because the game uses the values of the stat type)', '(試験: シナリオの中のエディット武将の写しを変えます。\n このシナリオで新しく始めた時に、能力と初期秘計1・2 が効くか試してください)': '(Test: changes the copies of edit officers inside the scenario.\n Check whether the stats and initial stratagems 1-2 work when you start a new game with this scenario)', '(LINKDATA0.BIN の無双・汎用武将の元の値。新しく始めるゲームに効きます。\n 変えられるのは 秘計 6 つ と 生き様。保存の前にゲームと 357EEditor を閉じてください)': '(Original values of unique / generic officers in LINKDATA0.BIN. Affects new games.\n Only the 6 stratagems and the lifestyle can be changed. Close the game and 357EEditor before saving)', '(遊んでいる途中の今の値を直接変えます。秘計 6 つは全部自由(保存の前に小さい順に並べます)。\n 移動・型・生き様・キャラ番号は、このファイルでは変えられません。キャラ番号は見るだけ)': '(Changes the current values of a game in progress. The 6 stratagems are free (sorted before saving).\n Speed, type, lifestyle and the character number cannot be changed in this file. The character number is shown only)', '初期秘計1': 'Initial stratagem 1', '初期秘計2': 'Initial stratagem 2', '得意秘計1': 'Favorite stratagem 1', '得意秘計2': 'Favorite stratagem 2', '得意秘計3': 'Favorite stratagem 3', '得意秘計4': 'Favorite stratagem 4', '秘計1': 'Stratagem 1', '秘計2': 'Stratagem 2', '秘計3': 'Stratagem 3', '秘計4': 'Stratagem 4', '秘計5': 'Stratagem 5', '秘計6': 'Stratagem 6', 'DW8E_Persons.txt を選ぶ(ゲームのフォルダ)': 'Choose DW8E_Persons.txt (game folder)', '武将の名前': 'Officer names', '読めませんでした:\n%s\n\n%s': 'Could not read:\n%s\n\n%s', '武将の名前を読みました: %d 人(%s)': 'Officer names loaded: %d (%s)', ' ほか %d 人': ' and %d more', 'x 印を消す': 'x clear the mark', '-- なし': '-- none', '開く': 'Open', '読み直す(変更を捨てる)': 'Reload (discard changes)', '武将の名前を読む': 'Load officer names', 'LINKDATA の表を元に戻す': 'Restore the LINKDATA table', '空きの枠も表示': 'Show free slots', '検索:': 'Search:', 'キャラ番号:': 'Character No.:', '絞り込む': 'Filter', '(ファイル未選択)': '(no file)', '能力のタイプ': 'Stat type', '生き様': 'Lifestyle', '攻撃': 'Atk', '防御': 'Def', '統率': 'Cmd', '移動': 'Spd', 'キャラ': 'Char', '選んだ武将: 0 人': 'Selected officers: 0', '選んだ武将を変える(「(そのまま)」の所は変えない)': 'Change the selected officers ("(keep)" items are not changed)', 'タイプを変えたら 初期秘計1・2 と能力をそのタイプの標準にする': "When the type changes, set initial stratagems 1-2 and stats to that type's defaults", 'キャラ番号(子供の印)': 'Character No. (child mark)', '(16 = 呂布(敵で出ると呂布のテーマ)。179〜217 は特殊な番号なので入れない。\n 空欄 = そのまま、x = 印を消す。一覧は 無双・汎用武将の持っている番号\n(DW8E_Persons.txt を読んだ時))': '(16 = Lu Bu (his theme plays when he is an enemy). 179-217 are special numbers, do not use them.\n Empty = keep, x = clear the mark. The list shows the numbers unique / generic officers have\n(after loading DW8E_Persons.txt))', '選んだ武将に反映': 'Apply to the selected officers', '入力を(そのまま)に戻す': 'Reset the inputs to (keep)', 'mod で広げた値(体型の段・異性の部品)': 'Values extended by the mod (body steps, opposite-gender parts)', 'mod 無しで ゲームの範囲の外の値の武将を読み込むと 落ちます(消すこともできません)。\n': "Loading an officer with values outside the game's range without the mod crashes the game (it cannot even be deleted).\n", 'mod を外す前に ここで直すか消して 保存してください。一覧の [mod] が対象です。': 'Before removing the mod, fix or delete them here and save. Officers marked [mod] in the list are affected.', '[mod] の武将を全部選ぶ': 'Select all [mod] officers', '選んだ武将をゲームの範囲に戻す': "Return the selected officers to the game's range", '選んだ武将を消す': 'Delete the selected officers', 'ランダムに入れる': 'Randomize', '対象:': 'Target:', '選んだ武将': 'Selected officers', '一覧に出ている全員': 'Everyone in the list', 'No の範囲': 'No. range', '秘計': 'Stratagems', '能力': 'Stats', '入れる能力:': 'Stats to set:', '範囲:': 'Range:', '能力ごとに別の数': 'Different value for each stat', '1 人の中は全部同じ数': 'Same value for all stats of one officer', '能力をランダムに入れる': 'Randomize stats', '入れる枠:': 'Slots to fill:', '初1': 'Init 1', '初2': 'Init 2', '得1': 'Fav 1', '得2': 'Fav 2', '得3': 'Fav 3', '得4': 'Fav 4', '1 人の中で同じ秘計を重ねない': 'Do not repeat a stratagem within one officer', '使う秘計(Ctrl / Shift で複数。何も選ばなければ 52 以外の全部):': 'Stratagems to use (Ctrl / Shift for several. None selected = all except 52):', '秘計をランダムに入れる': 'Randomize stratagems', '使う生き様(Ctrl / Shift で複数。何も選ばなければ全部):': 'Lifestyles to use (Ctrl / Shift for several. None selected = all):', '画面で選べない生き様(悪鬼羅刹など)も使う': 'Also use lifestyles that cannot be chosen on screen (such as 悪鬼羅刹)', '生き様をランダムに入れる': 'Randomize lifestyles', '使うタイプ(Ctrl / Shift で複数。何も選ばなければ全部):': 'Types to use (Ctrl / Shift for several. None selected = all):', '初期秘計1・2 と能力をタイプの標準にする(ゲームと同じ)': "Set initial stratagems 1-2 and stats to the type's defaults (same as the game)", '得意秘計が新しい初期秘計と重なったら、別の秘計に入れ替える': 'If a favorite stratagem overlaps a new initial stratagem, replace it with another one', '能力のタイプをランダムに入れる': 'Randomize stat types', 'セーブ か LINKDATA0.BIN を選ぶ': 'Choose a save or LINKDATA0.BIN', 'セーブ・LINKDATA': 'Save / LINKDATA', '開けませんでした:\n%s\n\n%s': 'Could not open:\n%s\n\n%s', '開きました: LINKDATA0.BIN の表(位置 0x%X) 無双武将 %d 人・汎用武将 %d 人': 'Opened: LINKDATA0.BIN table (offset 0x%X), %d unique officers, %d generic officers', '開きました: 無双武将 %d 人・汎用武将 %d 人・エディット武将 %d 人%s': 'Opened: %d unique officers, %d generic officers, %d edit officers%s', '(名前は「武将の名前を読む」で DW8E_Persons.txt を読むと出ます)': ' (names appear after loading DW8E_Persons.txt with "Load officer names")', '開きました: エディット武将 %d 人(850 枠)%s': 'Opened: %d edit officers (850 slots)%s', '。枠と番号が違う武将 %d 人(取り込んだ武将など。そのままにします)': '. %d officers whose slot and number differ (imported officers etc., kept as they are)', '空きの番号も表示': 'Show free numbers', '保存しますか?(ゲームを閉じてから保存してください)\n\n%s': 'Save? (close the game before saving)\n\n%s', 'LINKDATA0.BIN の武将の表(約 48KB)だけを書き換えます。前の表は LINKDATA_backup に残します。\n': 'Only the officer table (about 48KB) in LINKDATA0.BIN is rewritten. The previous table is kept in LINKDATA_backup.\n', 'ゲームと 357EEditor を閉じてから保存してください。保存しますか?\n\n%s': 'Close the game and 357EEditor before saving. Save?\n\n%s', '保存できませんでした:\n%s': 'Could not save:\n%s', '保存しました。元のファイル: %s': 'Saved. Original file: %s', '(なし)': '(none)', '保存しました。\n元のファイルは次の名前で残しています:\n%s': 'Saved.\nThe original file is kept as:\n%s', '戻す表の控えを選ぶ(NPC_table_first.bin = このツールで最初に保存する前)': 'Choose the table backup to restore (NPC_table_first.bin = before the first save with this tool)', '表の控え': 'Table backup', 'LINKDATA0.BIN の武将の表を この控えに戻しますか?(ゲームを閉じてから)\n\n%s': 'Restore the officer table in LINKDATA0.BIN from this backup? (close the game first)\n\n%s', '戻せませんでした:\n%s': 'Could not restore:\n%s', 'LINKDATA0.BIN の武将の表を戻しました: %s': 'Officer table in LINKDATA0.BIN restored: %s', '保存していない変更があります。捨てますか?': 'There are unsaved changes. Discard them?', '(空き)': '(free)', '(出ていない)': '(not appearing)', '型%d': 'Type %d', '選んだ武将: %d 人': 'Selected officers: %d', '一覧で武将を選んでください': 'Select officers in the list', '%d はゲームが特別に扱う番号(兵器・特殊な兵など)です。おかしくなるかもしれません。入れますか?': '%d is a number the game treats specially (siege weapons, special soldiers, etc.). It may break things. Use it?', 'キャラ番号は 0〜65535 の数か x で入れてください': 'Enter the character number as 0-65535 or x', '%s は 1〜65535 の数で入れてください': 'Enter %s as a number from 1 to 65535', '空きの枠が %d 個含まれています。空きの枠も書き換えますか?': '%d free slots are included. Change the free slots too?', '%d 人を変えました(まだ保存していません)': 'Changed %d officers (not saved yet)', '入れる枠を選んでください': 'Choose the slots to fill', '使う秘計の数が、入れる枠の数より少ないです': 'There are fewer stratagems to use than slots to fill', '%d 人の秘計(%d 枠)をランダムに入れますか?': '%d officers: randomize the stratagems (%d slots)?', '%d 人の秘計をランダムに入れました(まだ保存していません)': 'Randomized the stratagems of %d officers (not saved yet)', 'No の範囲は数で入れてください': 'Enter the No. range as numbers', '対象の武将がいません(選んでいないか、範囲に武将がいません)': 'No target officers (none selected, or none in the range)', '%d 人の生き様を %d 種類からランダムに入れますか?': 'Randomize the lifestyles of %d officers from %d kinds?', '%d 人の生き様をランダムに入れました(まだ保存していません)': 'Randomized the lifestyles of %d officers (not saved yet)', '%d 人の能力のタイプを %d 種類からランダムに入れますか?': 'Randomize the stat types of %d officers from %d kinds?', '%d 人の能力のタイプをランダムに入れました(重なった得意秘計の入れ替え %d 個。まだ保存していません)': 'Randomized the stat types of %d officers (%d overlapping favorite stratagems replaced. Not saved yet)', '入れる能力を選んでください': 'Choose the stats to set', '範囲は 1〜65535 の数で入れてください': 'Enter the range as numbers from 1 to 65535', '%d 人の %s を %d〜%d のランダムにしますか?': '%d officers: set %s to random %d-%d?', '%d 人の能力をランダムに入れました(まだ保存していません)': 'Randomized the stats of %d officers (not saved yet)', '[mod] の武将 %d 人を選びました': 'Selected %d [mod] officers', '選んだ武将に ゲームの範囲の外の値はありません': "The selected officers have no values outside the game's range", '…ほか %d 人': '…and %d more', '次の値を ゲームの範囲に戻します(体型は端の段、異性の部品は 同じ番号の自分の性別の部品)。\n\n': "These values are returned to the game's range (body: the last step; opposite-gender parts: the own-gender part with the same number).\n\n", '\n\nよろしいですか?(この後「保存」で書き込みます)': '\n\nOK? (they are written with "Save" afterwards)', '%d 人の %d か所を ゲームの範囲に戻しました。「保存」で書き込みます': '%d officers: returned %d places to the game\'s range. Write them with "Save"', '消せるのは SystemSave.dat のエディット武将だけです。\n': 'Only edit officers in SystemSave.dat can be deleted.\n', 'シナリオや遊んでいる途中のセーブは「ゲームの範囲に戻す」を使ってください': 'For scenarios and saves in progress, use "Return to the game\'s range"', '\n…ほか %d 人': '\n…and %d more', '次の %d 人を SystemSave から消します(空きの枠にします)。\n\n%s\n\n': 'These %d officers are deleted from SystemSave (made into free slots).\n\n%s\n\n', '元に戻せません(保存すると .bak_日時 は残ります)。よろしいですか?': 'This cannot be undone (a .bak_date file is kept when you save). OK?', '%d 人を消しました。「保存」で書き込みます': 'Deleted %d officers. Write it with "Save"'}, 'zh': {'名前': '名稱', 'なし': '無', 'すべて': '所有檔案', '保存': '儲存', 'DW8E 武将エディタ v1.13': 'DW8E 武將編輯器 v1.13', '体力': '體力', '攻撃力': '攻擊力', '防御力': '防禦力', '統率力': '統率力', '移動速度': '移動速度', 'SystemSave(エディット武将)': 'SystemSave(編輯武將)', 'エディットのシナリオ(シナリオの中のエディット武将)': '編輯的劇本(劇本中的編輯武將)', '遊んでいる途中のセーブ(武将の今の値)': '遊玩中的存檔(武將目前的值)', 'LINKDATA0.BIN(無双・汎用武将の元の 秘計・生き様)': 'LINKDATA0.BIN(無雙・泛用武將原本的秘計・生存方式)', '無双武将': '無雙武將', '汎用武将': '泛用武將', 'エディット武将': '編輯武將', '武将の行がありません': '沒有武將的資料', '型%d(体%d 攻%d 防%d 統%d)': '類型%d(體%d 攻%d 防%d 統%d)', '秘計%02d': '秘計%02d', '生き様%02d': '生存方式%02d', '頭の大きさ': '頭的大小', '太さ': '胖瘦', '身長': '身高', '腕の長さ': '手臂長度', '腰の高さ': '腰的高度', '胸の大きさ': '胸部大小', '輪郭': '輪廓', '顔の部品(枠1)': '臉部零件(欄位1)', '顔の部品(枠2)': '臉部零件(欄位2)', '顔の部品(枠3)': '臉部零件(欄位3)', '髪': '頭髮', '装飾1': '裝飾1', '装飾2': '裝飾2', '%s(異性 %d)': '%s(異性 %d)', '(番号 %d)': '(編號 %d)', '対応していないファイルです(大きさ %d バイト)。\n': '不支援的檔案(大小 %d 位元組)。\n', 'SystemSave.dat / EditScenarioSaveNN.dat / QuickSave.dat / EmpireSaveNN.dat を選んでください': '請選擇 SystemSave.dat / EditScenarioSaveNN.dat / QuickSave.dat / EmpireSaveNN.dat', '壊れているか、日本語版のセーブではありません(1 重目の合計が合いません)': '檔案損壞,或不是支援的存檔(第 1 層的合計不符)', 'SystemSave.dat ではないか、壊れています(2 重目の合計が合いません)': '不是 SystemSave.dat,或已損壞(第 2 層的合計不符)', 'セーブの印がありません': '沒有存檔的標記', '武将の表の位置が合いません(違うバージョンのセーブかもしれません)': '武將表的位置不符(可能是其他版本的存檔)', '消せるのは SystemSave.dat のエディット武将だけです': '只能刪除 SystemSave.dat 的編輯武將', '空きの枠が無いので 消し方の見本がありません': '沒有空位可作為刪除的範本', '保存する前の確かめで失敗しました(保存していません)': '儲存前的檢查失敗(沒有儲存)', '同じフォルダに LINKDATA.IDX がありません': '同一資料夾中沒有 LINKDATA.IDX', 'LINKDATA の 0 番が思っていた形ではありません(圧縮されている?)': 'LINKDATA 的 0 號不是預期的格式(被壓縮了?)', '武将の表(XL、2103 人 × 0x17)が見つかりません(%d 個)': '找不到武將表(XL,2103 人 × 0x17)(%d 個)', 'LINKDATA0.BIN のこの表が、開いた後に変わっています。読み直してください(保存していません)': 'LINKDATA0.BIN 的這個表在開啟後被變更了。請重新讀取(沒有儲存)', '書いた後の確かめで合いませんでした': '寫入後的檢查不符', 'LINKDATA0.BIN に書けません。ゲームや 357EEditor を閉じてから保存してください': '無法寫入 LINKDATA0.BIN。請關閉遊戲與 357EEditor 後再儲存', 'この表の控えではありません': '這不是這個表的備份', 'LINKDATA0.BIN に書けません。ゲームや 357EEditor を閉じてください': '無法寫入 LINKDATA0.BIN。請關閉遊戲與 357EEditor', '(そのまま)': '(維持原樣)', '(能力は空欄ならそのまま。※ SystemSave の 能力 と 初期秘計1・2 は、ゲームが\n 能力のタイプの値を使うので効きません)': '(能力留空則維持原樣。※ SystemSave 的能力與初期秘計1・2,遊戲會\n 使用能力類型的值,所以沒有效果)', '(試験: シナリオの中のエディット武将の写しを変えます。\n このシナリオで新しく始めた時に、能力と初期秘計1・2 が効くか試してください)': '(測試: 變更劇本中編輯武將的副本。\n 請試試用這個劇本開新遊戲時,能力與初期秘計1・2 是否有效)', '(LINKDATA0.BIN の無双・汎用武将の元の値。新しく始めるゲームに効きます。\n 変えられるのは 秘計 6 つ と 生き様。保存の前にゲームと 357EEditor を閉じてください)': '(LINKDATA0.BIN 中無雙・泛用武將原本的值。對新開始的遊戲有效。\n 只能變更 6 個秘計與生存方式。儲存前請關閉遊戲與 357EEditor)', '(遊んでいる途中の今の値を直接変えます。秘計 6 つは全部自由(保存の前に小さい順に並べます)。\n 移動・型・生き様・キャラ番号は、このファイルでは変えられません。キャラ番号は見るだけ)': '(直接變更遊玩中目前的值。6 個秘計可自由設定(儲存前會由小到大排序)。\n 移動・類型・生存方式・角色編號在這個檔案中無法變更。角色編號只能查看)', '初期秘計1': '初期秘計1', '初期秘計2': '初期秘計2', '得意秘計1': '擅長秘計1', '得意秘計2': '擅長秘計2', '得意秘計3': '擅長秘計3', '得意秘計4': '擅長秘計4', '秘計1': '秘計1', '秘計2': '秘計2', '秘計3': '秘計3', '秘計4': '秘計4', '秘計5': '秘計5', '秘計6': '秘計6', 'DW8E_Persons.txt を選ぶ(ゲームのフォルダ)': '選擇 DW8E_Persons.txt(遊戲資料夾)', '武将の名前': '武將名稱', '読めませんでした:\n%s\n\n%s': '無法讀取:\n%s\n\n%s', '武将の名前を読みました: %d 人(%s)': '已讀取武將名稱: %d 人(%s)', ' ほか %d 人': ' 另外 %d 人', 'x 印を消す': 'x 清除標記', '-- なし': '-- 無', '開く': '開啟', '読み直す(変更を捨てる)': '重新讀取(放棄變更)', '武将の名前を読む': '讀取武將名稱', 'LINKDATA の表を元に戻す': '還原 LINKDATA 的表', '空きの枠も表示': '也顯示空位', '検索:': '搜尋:', 'キャラ番号:': '角色編號:', '絞り込む': '篩選', '(ファイル未選択)': '(尚未選擇檔案)', '能力のタイプ': '能力類型', '生き様': '生存方式', '攻撃': '攻擊', '防御': '防禦', '統率': '統率', '移動': '移動', 'キャラ': '角色', '選んだ武将: 0 人': '選取的武將: 0 人', '選んだ武将を変える(「(そのまま)」の所は変えない)': '變更選取的武將(「(維持原樣)」的項目不變更)', 'タイプを変えたら 初期秘計1・2 と能力をそのタイプの標準にする': '變更類型時,把初期秘計1・2 與能力設為該類型的標準', 'キャラ番号(子供の印)': '角色編號(子的標記)', '(16 = 呂布(敵で出ると呂布のテーマ)。179〜217 は特殊な番号なので入れない。\n 空欄 = そのまま、x = 印を消す。一覧は 無双・汎用武将の持っている番号\n(DW8E_Persons.txt を読んだ時))': '(16 = 呂布(作為敵人出現時播放呂布的主題曲)。179~217 是特殊編號,請勿輸入。\n 留空 = 維持原樣,x = 清除標記。清單是無雙・泛用武將擁有的編號\n(讀取 DW8E_Persons.txt 後))', '選んだ武将に反映': '套用到選取的武將', '入力を(そのまま)に戻す': '把輸入改回(維持原樣)', 'mod で広げた値(体型の段・異性の部品)': 'mod 擴大的值(體型的段數・異性的零件)', 'mod 無しで ゲームの範囲の外の値の武将を読み込むと 落ちます(消すこともできません)。\n': '沒有 mod 時讀取含有遊戲範圍外數值的武將,遊戲會當機(也無法刪除)。\n', 'mod を外す前に ここで直すか消して 保存してください。一覧の [mod] が対象です。': '移除 mod 前,請在這裡修正或刪除並儲存。清單中標有 [mod] 的武將為對象。', '[mod] の武将を全部選ぶ': '選取全部 [mod] 的武將', '選んだ武将をゲームの範囲に戻す': '把選取的武將改回遊戲的範圍', '選んだ武将を消す': '刪除選取的武將', 'ランダムに入れる': '隨機填入', '対象:': '對象:', '選んだ武将': '選取的武將', '一覧に出ている全員': '清單中顯示的全部', 'No の範囲': 'No 的範圍', '秘計': '秘計', '能力': '能力', '入れる能力:': '要填入的能力:', '範囲:': '範圍:', '能力ごとに別の数': '每個能力不同的數', '1 人の中は全部同じ数': '一人之中全部相同的數', '能力をランダムに入れる': '隨機填入能力', '入れる枠:': '要填入的欄位:', '初1': '初1', '初2': '初2', '得1': '擅1', '得2': '擅2', '得3': '擅3', '得4': '擅4', '1 人の中で同じ秘計を重ねない': '一人之中不重複相同的秘計', '使う秘計(Ctrl / Shift で複数。何も選ばなければ 52 以外の全部):': '使用的秘計(Ctrl / Shift 可多選。都不選 = 52 以外的全部):', '秘計をランダムに入れる': '隨機填入秘計', '使う生き様(Ctrl / Shift で複数。何も選ばなければ全部):': '使用的生存方式(Ctrl / Shift 可多選。都不選 = 全部):', '画面で選べない生き様(悪鬼羅刹など)も使う': '也使用畫面上無法選擇的生存方式(惡鬼羅剎等)', '生き様をランダムに入れる': '隨機填入生存方式', '使うタイプ(Ctrl / Shift で複数。何も選ばなければ全部):': '使用的類型(Ctrl / Shift 可多選。都不選 = 全部):', '初期秘計1・2 と能力をタイプの標準にする(ゲームと同じ)': '把初期秘計1・2 與能力設為類型的標準(與遊戲相同)', '得意秘計が新しい初期秘計と重なったら、別の秘計に入れ替える': '擅長秘計與新的初期秘計重複時,換成其他秘計', '能力のタイプをランダムに入れる': '隨機填入能力類型', 'セーブ か LINKDATA0.BIN を選ぶ': '選擇存檔或 LINKDATA0.BIN', 'セーブ・LINKDATA': '存檔・LINKDATA', '開けませんでした:\n%s\n\n%s': '無法開啟:\n%s\n\n%s', '開きました: LINKDATA0.BIN の表(位置 0x%X) 無双武将 %d 人・汎用武将 %d 人': '已開啟: LINKDATA0.BIN 的表(位置 0x%X) 無雙武將 %d 人・泛用武將 %d 人', '開きました: 無双武将 %d 人・汎用武将 %d 人・エディット武将 %d 人%s': '已開啟: 無雙武將 %d 人・泛用武將 %d 人・編輯武將 %d 人%s', '(名前は「武将の名前を読む」で DW8E_Persons.txt を読むと出ます)': '(讀取「讀取武將名稱」的 DW8E_Persons.txt 後會顯示名稱)', '開きました: エディット武将 %d 人(850 枠)%s': '已開啟: 編輯武將 %d 人(850 個欄位)%s', '。枠と番号が違う武将 %d 人(取り込んだ武将など。そのままにします)': '。欄位與編號不同的武將 %d 人(匯入的武將等,維持原樣)', '空きの番号も表示': '也顯示空的編號', '保存しますか?(ゲームを閉じてから保存してください)\n\n%s': '要儲存嗎?(請關閉遊戲後再儲存)\n\n%s', 'LINKDATA0.BIN の武将の表(約 48KB)だけを書き換えます。前の表は LINKDATA_backup に残します。\n': '只改寫 LINKDATA0.BIN 的武將表(約 48KB)。之前的表會保留在 LINKDATA_backup。\n', 'ゲームと 357EEditor を閉じてから保存してください。保存しますか?\n\n%s': '請關閉遊戲與 357EEditor 後再儲存。要儲存嗎?\n\n%s', '保存できませんでした:\n%s': '無法儲存:\n%s', '保存しました。元のファイル: %s': '已儲存。原本的檔案: %s', '(なし)': '(無)', '保存しました。\n元のファイルは次の名前で残しています:\n%s': '已儲存。\n原本的檔案保留為:\n%s', '戻す表の控えを選ぶ(NPC_table_first.bin = このツールで最初に保存する前)': '選擇要還原的表的備份(NPC_table_first.bin = 用本工具第一次儲存之前)', '表の控え': '表的備份', 'LINKDATA0.BIN の武将の表を この控えに戻しますか?(ゲームを閉じてから)\n\n%s': '要把 LINKDATA0.BIN 的武將表還原成這個備份嗎?(請先關閉遊戲)\n\n%s', '戻せませんでした:\n%s': '無法還原:\n%s', 'LINKDATA0.BIN の武将の表を戻しました: %s': '已還原 LINKDATA0.BIN 的武將表: %s', '保存していない変更があります。捨てますか?': '有尚未儲存的變更。要放棄嗎?', '(空き)': '(空位)', '(出ていない)': '(未出場)', '型%d': '類型%d', '選んだ武将: %d 人': '選取的武將: %d 人', '一覧で武将を選んでください': '請在清單中選擇武將', '%d はゲームが特別に扱う番号(兵器・特殊な兵など)です。おかしくなるかもしれません。入れますか?': '%d 是遊戲特別處理的編號(兵器・特殊的兵等)。可能會出問題。要輸入嗎?', 'キャラ番号は 0〜65535 の数か x で入れてください': '角色編號請輸入 0~65535 的數字或 x', '%s は 1〜65535 の数で入れてください': '%s 請輸入 1~65535 的數字', '空きの枠が %d 個含まれています。空きの枠も書き換えますか?': '包含 %d 個空位。也要改寫空位嗎?', '%d 人を変えました(まだ保存していません)': '已變更 %d 人(尚未儲存)', '入れる枠を選んでください': '請選擇要填入的欄位', '使う秘計の数が、入れる枠の数より少ないです': '使用的秘計數量少於要填入的欄位數', '%d 人の秘計(%d 枠)をランダムに入れますか?': '要隨機填入 %d 人的秘計(%d 個欄位)嗎?', '%d 人の秘計をランダムに入れました(まだ保存していません)': '已隨機填入 %d 人的秘計(尚未儲存)', 'No の範囲は数で入れてください': 'No 的範圍請輸入數字', '対象の武将がいません(選んでいないか、範囲に武将がいません)': '沒有對象武將(沒有選取,或範圍內沒有武將)', '%d 人の生き様を %d 種類からランダムに入れますか?': '要把 %d 人的生存方式從 %d 種中隨機填入嗎?', '%d 人の生き様をランダムに入れました(まだ保存していません)': '已隨機填入 %d 人的生存方式(尚未儲存)', '%d 人の能力のタイプを %d 種類からランダムに入れますか?': '要把 %d 人的能力類型從 %d 種中隨機填入嗎?', '%d 人の能力のタイプをランダムに入れました(重なった得意秘計の入れ替え %d 個。まだ保存していません)': '已隨機填入 %d 人的能力類型(替換重複的擅長秘計 %d 個。尚未儲存)', '入れる能力を選んでください': '請選擇要填入的能力', '範囲は 1〜65535 の数で入れてください': '範圍請輸入 1~65535 的數字', '%d 人の %s を %d〜%d のランダムにしますか?': '要把 %d 人的 %s 設為 %d~%d 的隨機嗎?', '%d 人の能力をランダムに入れました(まだ保存していません)': '已隨機填入 %d 人的能力(尚未儲存)', '[mod] の武将 %d 人を選びました': '已選取 [mod] 的武將 %d 人', '選んだ武将に ゲームの範囲の外の値はありません': '選取的武將沒有遊戲範圍外的值', '…ほか %d 人': '…另外 %d 人', '次の値を ゲームの範囲に戻します(体型は端の段、異性の部品は 同じ番号の自分の性別の部品)。\n\n': '把下列的值改回遊戲的範圍(體型為最端的段數,異性的零件改為同編號的本身性別零件)。\n\n', '\n\nよろしいですか?(この後「保存」で書き込みます)': '\n\n確定嗎?(之後按「儲存」寫入)', '%d 人の %d か所を ゲームの範囲に戻しました。「保存」で書き込みます': '已把 %d 人的 %d 處改回遊戲的範圍。請按「儲存」寫入', '消せるのは SystemSave.dat のエディット武将だけです。\n': '只能刪除 SystemSave.dat 的編輯武將。\n', 'シナリオや遊んでいる途中のセーブは「ゲームの範囲に戻す」を使ってください': '劇本與遊玩中的存檔請使用「改回遊戲的範圍」', '\n…ほか %d 人': '\n…另外 %d 人', '次の %d 人を SystemSave から消します(空きの枠にします)。\n\n%s\n\n': '將從 SystemSave 刪除以下 %d 人(改為空位)。\n\n%s\n\n', '元に戻せません(保存すると .bak_日時 は残ります)。よろしいですか?': '無法復原(儲存時會保留 .bak_日時)。確定嗎?', '%d 人を消しました。「保存」で書き込みます': '已刪除 %d 人。請按「儲存」寫入'}}
def _T(s):
    return _TR.get(LANG, {}).get(s, s)
_TR['en'].update({'すべて': 'All', '防具(枠%d)': 'Armor (slot %d)'})
_TR['zh'].update({'すべて': '全部', '防具(枠%d)': '防具(欄位%d)'})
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

APP_TITLE = _T("DW8E 武将エディタ v1.13")   # (507) 言語の切り替え・異性の防具
DEFAULT_PATH = os.path.join(os.path.expanduser("~"), "Documents", "KoeiTecmo",
                            "Shin Sangokumusou 7 Empires", "Savedata", "SystemSave.dat")
HERE = os.path.dirname(os.path.abspath(sys.argv[0] if sys.argv and sys.argv[0] else __file__))
NAMES_FILE = os.path.join(HERE, "DW8E_EditNames.txt")
NAMES_VER = "names-v4"
PERSONS_NAME = "DW8E_Persons.txt"
SETTINGS_FILE = os.path.join(HERE, "DW8E_EditBushouEditor.ini")
GAME_DIRS = [r"H:\SteamLibrary\steamapps\common\Dynasty Warriors 8 - Empires",
             r"C:\Program Files (x86)\Steam\steamapps\common\Dynasty Warriors 8 - Empires",
             r"D:\SteamLibrary\steamapps\common\Dynasty Warriors 8 - Empires",
             r"E:\SteamLibrary\steamapps\common\Dynasty Warriors 8 - Empires"]

# ---------------------------------------------------------------- ファイルの暗号
HEADER = 0x408


def _crypt1(data, seed):
    """1 重目(+0x408 から後)。暗号と復号は同じ計算。"""
    b = bytearray(data)
    n = len(b) // 4
    k = seed
    for i in range(n):
        k = (k * 0x5B1A7851 + 0xCE4E) & 0xFFFFFFFF
        v = struct.unpack_from("<I", b, i * 4)[0] ^ k
        struct.pack_into("<I", b, i * 4, v)
    a = seed & 0xFF
    for i in range(n * 4, len(b)):
        a = (a * 0x51 + 0x4E) & 0xFF
        b[i] ^= a
    return b


def _sum16(data):
    s = 0
    for i in range(0, len(data) - 1, 2):
        s += data[i] | (data[i + 1] << 8)
    return s & 0xFFFF


def _sys_layer(body, decode):
    """2 重目(SystemSave だけ)。最後の 1 バイト = 解いた後のバイトの和。"""
    b = bytearray(body)
    k = 0x14082801
    s = 0
    for i in range(len(b) - 1):
        k = (k * 0x41C64E6D + 0x3039) & 0xFFFFFFFF
        x = (k >> 16) & 0xFF
        if decode:
            b[i] ^= x
            s = (s + b[i]) & 0xFF
        else:
            s = (s + b[i]) & 0xFF
            b[i] ^= x
    if decode:
        return b, b[-1] == s
    b[-1] = s
    return b


# ---------------------------------------------------------------- 武将の表
TABLE_OFS = 0x991C      # 2 重を解いた本体の中
REC_SIZE = 0xC0
REC_COUNT = 850
ID_BASE = 0x3FC          # 武将の番号 = ID_BASE + 枠

OFS_FLAG = 0x00
OFS_NAME = 0x02
OFS_KATA = 0x78
OFS_STRAT = 0xB4         # 6 バイト(1・2 番目 = 型で決まる初期秘計)
OFS_IKI = 0xBE
STATS = [                # (名前, 位置)
    (_T("体力"), 0xA0),
    (_T("攻撃力"), 0x9C),
    (_T("防御力"), 0x9E),
    (_T("統率力"), 0xB0),
    (_T("移動速度"), 0xA6),
]
LEVEL_MIN = 200          # 能力のランダムの既定の範囲
LEVEL_MAX = 325

# ファイルの種類(ファイルの大きさで見分ける)
KIND_SYSTEM = "system"
KIND_SCEN = "scenario"
KIND_PLAY = "play"
KIND_LINK = "linkdata"
FILE_SIZE = {0x35658: KIND_SYSTEM, 0x46238: KIND_SCEN, 0x106DC4: KIND_PLAY}
KIND_TEXT = {KIND_SYSTEM: _T("SystemSave(エディット武将)"),
             KIND_SCEN: _T("エディットのシナリオ(シナリオの中のエディット武将)"),
             KIND_PLAY: _T("遊んでいる途中のセーブ(武将の今の値)"),
             KIND_LINK: _T("LINKDATA0.BIN(無双・汎用武将の元の 秘計・生き様)")}

# EditScenarioSaveNN.dat: エディット武将(SystemSave と同じ 0xC0 の記録)を 3 つに分けて持つ。枠 = SystemSave の枠
SCEN_APP = 0x8FF0        # +0x00〜+0x7F(見た目・名前・型)  × 0x80
SCEN_TAIL = 0x37FB0      # +0xB0〜+0xBF(統率・秘計・生き様) × 0x10
SCEN_HEAD = 0x3B4D0      # +0x80〜+0xAF(番号・能力)        × 0x30

# QuickSave.dat / EmpireSaveNN.dat: 武将の表(357EEditor の「无双武将」と同じ)
PLAY_TABLE = 0x3B6F4     # × 0x5C、2103 人
PLAY_REC = 0x5C
PLAY_COUNT = 0x837
PLAY_EDIT_BASE = 850     # 850〜2049 = シナリオに入れたエディット武将(枠 = 番号 − 850)
PLAY_APP = 0x68AC        # エディット武将の見た目の写し(番号 850 から、× 0x80、1200 人)
PLAY_APP_COUNT = 1200
PLAY_STRAT = 0x1C        # 秘計 6 つ(空きは 0xFF)
PLAY_STATS = {0: 0x3A, 1: 0x3C, 2: 0x3E, 3: 0x40}   # 体力・攻撃・防御・統率(移動は無い)
PLAY_LEVEL = 0x4B
PLAY_APPEAR = 0x4C       # 255 = このシナリオに出ていない
# 遊んでいる途中のセーブの番号の分け方(ユーザーのセーブで確認: 83〜99 と 838〜849 と 2050〜 は空き)
CAT_ALL, CAT_UNIQ, CAT_GEN, CAT_EDIT = "all", "uniq", "gen", "edit"
CATS = [(CAT_ALL, _T("すべて")), (CAT_UNIQ, _T("無双武将")), (CAT_GEN, _T("汎用武将")), (CAT_EDIT, _T("エディット武将"))]
CAT_RANGE = {CAT_UNIQ: (0, 99), CAT_GEN: (100, 849), CAT_EDIT: (850, 2049), CAT_ALL: (0, 0x836)}


def play_cat(idx):
    if idx < 100:
        return CAT_UNIQ
    if idx < 850:
        return CAT_GEN
    if idx < 2050:
        return CAT_EDIT
    return None


class Persons:
    """DW8E_Persons.txt(mod がゲームから書き出す): 記録の番号 → (人の番号, キャラ番号, モデル, 名前)"""
    def __init__(self):
        self.rec = {}
        self.path = None

    def load(self, path):
        rec = {}
        with open(path, "r", encoding="utf-8-sig", errors="replace") as f:
            for line in f:
                if line.startswith("#"):
                    continue
                t = line.rstrip("\r\n").split("\t")
                if len(t) < 5:
                    continue
                try:
                    k = int(t[0])
                    ch = int(t[2]) if t[2] not in ("-", "") else None
                    md = int(t[3]) if t[3] not in ("-", "") else None
                    rec[k] = (int(t[1]), ch, md, t[4].strip())
                except ValueError:
                    continue
        if not rec:
            raise ValueError(_T("武将の行がありません"))
        self.rec = rec
        self.path = path

    def name(self, k):
        r = self.rec.get(k)
        return r[3] if r and r[3] else None

    def char(self, k):
        r = self.rec.get(k)
        return None if not r else r[1]

    def char_list(self):
        """キャラ番号 → その番号を持つ 無双・汎用武将の名前(最初の 1 人)"""
        out = {}
        for k in sorted(self.rec):
            if play_cat(k) not in (CAT_UNIQ, CAT_GEN):
                continue
            p, ch, md, nm = self.rec[k]
            if ch is None or not nm or ch < 0:
                continue
            out.setdefault(ch, [])
            out[ch].append(nm)
        return out


PERSONS = Persons()

OFS_SPD_A = 0xA4         # 型で決まる隠れた速さ(画面に出ない)
OFS_SPD_B = 0xA8
NO_STRAT = 0xFF
STRAT_MAX = 77           # 0〜77 がゲームの秘計(ファイルに入っている値の範囲)
IKI_MAX = 57
KATA_MAX = 12

# 型ごとの 初期秘計・標準の能力(体力, 攻撃, 防御, 統率)・速さ(+A4, 移動, +A8)。ユーザーのセーブ 553 人から。
KATA_INFO = {
    0: ((1, 53), (250, 250, 250, 250), (146, 130, 90)),
    1: ((8, 60), (250, 275, 225, 250), (146, 130, 90)),
    2: ((14, 43), (250, 300, 200, 250), (146, 130, 90)),
    3: ((9, 21), (250, 225, 275, 250), (148, 135, 94)),
    4: ((20, 44), (250, 200, 300, 250), (150, 137, 96)),
    5: ((26, 58), (237, 237, 237, 287), (146, 130, 90)),
    6: ((54, 47), (237, 237, 237, 325), (146, 130, 90)),
    7: ((10, 3), (237, 237, 237, 237), (153, 146, 99)),
    8: ((42, 19), (237, 237, 237, 237), (160, 162, 108)),
    9: ((16, 18), (262, 262, 262, 262), (138, 117, 84)),
    10: ((45, 17), (275, 275, 275, 275), (131, 104, 79)),
    11: ((61, 46), (225, 225, 225, 225), (138, 117, 84)),
    12: ((41, 24), (200, 200, 200, 200), (131, 104, 79)),
}

DEFAULT_STRAT_NAMES = {
    0: '炎撃',
    1: '氷撃',
    2: '雷撃',
    3: '暗器',
    4: '発破',
    5: '発破・改',
    6: '毒霧',
    7: '妖霧',
    8: '戦神術',
    9: '藤甲術',
    10: '韋駄天術',
    11: '単騎駆け',
    12: '天下無双',
    13: '疾風迅雷',
    14: '修羅の武',
    15: '羅刹の武',
    16: '絶対防御',
    17: '仁王立ち',
    18: '大喝',
    19: '強襲',
    20: '転身',
    21: '回復',
    22: '気合',
    23: '精神統一',
    24: '快癒',
    25: '接収',
    26: '戦線復帰',
    27: '拠点櫓',
    28: '射撃櫓',
    29: '射撃櫓・改',
    30: '遠弓櫓',
    31: '遠弓櫓・改',
    32: '回復櫓',
    33: '回復櫓・改',
    34: '投石車',
    35: '投石車・改',
    36: '招晴祭壇',
    37: '招雨祭壇',
    38: '招雪祭壇',
    39: '招風祭壇',
    40: '団結',
    41: '慈愛',
    42: '行軍',
    43: '気炎',
    44: '堅守',
    45: '不退転',
    46: '鼓舞',
    47: '召集',
    48: '絆',
    49: '不屈',
    50: '金城鉄壁',
    51: '出陣',
    52: '集中射撃 (エディット武将では効かない)',
    53: '火計',
    54: '伏兵・弓',
    55: '伏兵・毒弓',
    56: '拠点罠',
    57: '拠点罠・改',
    58: '看破',
    59: '偽報',
    60: '挑発',
    61: '捕縛戦法',
    62: '偽指令',
    63: '拠点補修',
    64: '大援護射撃',
    65: '大火計',
    66: '水計',
    67: '豪雷',
    68: '氷嵐',
    69: '暴風',
    70: '拠点急襲',
    71: '拠点奪取',
    72: '全拠点補修',
    73: '鶴翼陣',
    74: '魚鱗陣',
    75: '長蛇陣',
    76: '全軍鼓舞',
    77: '大増援',
}
# (v1.10) 名前はゲームの文(DW8E_Text.txt の 20878〜 / 22286〜)から。LINKDATA と SystemSave は同じ番号
DEFAULT_IKI_NAMES = {
    0: '漢中王',
    1: '暴虐の愚王',
    2: '乱世の奸雄',
    3: '小覇王',
    4: '臥龍鳳雛',
    5: '鬼才の知謀',
    6: '二心の剽軽者',
    7: '王佐の才',
    8: '飛将軍',
    9: '一身之胆',
    10: '軍神',
    11: '白面郎君',
    12: '傾国の美女',
    13: '錦心の仁君',
    14: '争乱の暴君',
    15: '幹国の才',
    16: '中原の覇者',
    17: '蓋世の知将',
    18: '詭計の謀将',
    19: '異色の策略家',
    20: '帷幄の臣下',
    21: '斗南の一人',
    22: '気炎の将星',
    23: '不敗の宿将',
    24: '凡夫',
    25: '天馬行空',
    26: '活眼の知将',
    27: '衣錦の栄',
    28: '頼れる豪傑',
    29: '普天の将星',
    30: '堅甲利兵',
    31: '股肱の臣',
    32: '犬馬の労',
    33: '流浪の民',
    34: '草莽の臣',
    35: '大願成就',
    36: '大器晩成',
    37: '波乱万丈',
    38: '栄華の極み',
    39: '猛き闘将',
    40: '明哲なる知将',
    41: '忠義の士',
    42: '沈着なる奸臣',
    43: '乱世の将',
    44: '凡百の将',
    45: '森羅万象',
    46: '泰山北斗',
    47: '一騎当千',
    48: '至誠如神',
    49: '悪鬼羅刹(画面で選べない)',
    50: '栄枯盛衰',
    51: '千古不易',
    52: '城狐社鼠',
    53: '清廉の美丈夫',
    54: '解語の花',
}
# 生き様を選ぶ画面の並び(Launch.exe の表 +8EDE48、上から順の番号)
IKI_ORDER = [24, 44, 43, 41, 42, 39, 40, 38, 34, 32, 33, 27, 35, 52, 31, 30, 29, 25, 22, 23, 28, 53, 54, 36, 37, 26, 51, 50, 21, 20, 19, 17, 18, 16, 15, 13, 14, 12, 11, 10, 9, 8, 0, 1, 2, 3, 4, 5, 6, 7, 46, 47, 48, 45]
# 49 悪鬼羅刹 / 55〜57 は画面に出ない(表 +8EDE48 では 46,47,48,49,45,55,56,57 の順。49 は飛ばされる)
DEFAULT_KATA_NAMES = {0: '標準型', 1: '攻撃型', 2: '猛攻型', 3: '防御型', 4: '鉄壁型', 5: '統率型', 6: '統御型', 7: '俊足型', 8: '神速型', 9: '重量型', 10: '鈍足型', 11: '凡庸型', 12: '凡愚型'}


def kata_default_name(k):
    if k in DEFAULT_KATA_NAMES:
        return DEFAULT_KATA_NAMES[k]
    st = KATA_INFO[k][1]
    return _T("型%d(体%d 攻%d 防%d 統%d)") % (k, st[0], st[1], st[2], st[3])


class Names:
    def __init__(self):
        self.strat = {i: _T("秘計%02d") % i for i in range(STRAT_MAX + 1)}
        self.strat.update(DEFAULT_STRAT_NAMES)
        self.iki = {i: _T("生き様%02d") % i for i in range(IKI_MAX + 1)}
        self.iki.update(DEFAULT_IKI_NAMES)
        self.kata = {i: kata_default_name(i) for i in range(KATA_MAX + 1)}

    def load(self, path):
        if os.path.exists(path):
            with open(path, "r", encoding="utf-8-sig") as f:
                head = f.read(200)
            if NAMES_VER not in head:
                # 古い版の名前の表: 残して作り直す
                try:
                    shutil.copy2(path, path + ".old")
                except OSError:
                    pass
                self.write(path)
                return
        if not os.path.exists(path):
            self.write(path)
            return
        sec = None
        table = {"秘計": self.strat, "生き様": self.iki, "型": self.kata}
        with open(path, "r", encoding="utf-8-sig") as f:
            for line in f:
                line = line.strip()
                if not line or line.startswith(("#", ";")):
                    continue
                if line.startswith("[") and line.endswith("]"):
                    sec = table.get(line[1:-1].strip())
                    continue
                if sec is None or "=" not in line:
                    continue
                k, v = line.split("=", 1)
                try:
                    sec[int(k.strip())] = v.strip()
                except ValueError:
                    pass

    def write(self, path):
        try:
            with open(path, "w", encoding="utf-8-sig") as f:
                f.write("# DW8E エディット武将エディタの名前の表 %s。番号=名前 の形で書き換えられます。\n" % NAMES_VER)
                f.write("# 秘計・生き様の番号はファイルの中の値。名前はゲームの文(日本語版)から。\n\n")
                for title, tbl in (("型", self.kata), ("生き様", self.iki), ("秘計", self.strat)):
                    f.write("[%s]\n" % title)
                    for k in sorted(tbl):
                        f.write("%d=%s\n" % (k, tbl[k]))
                    f.write("\n")
        except OSError:
            pass


# ---------------------------------------------------------------- (v1.11) mod で広げた値
# 見た目の 0x80 バイト(SystemSave / シナリオ / 遊んでいる途中のセーブで同じ並び):
#   +0x12 + 2k = 部品の枠 k(word、符号つき)。+0x61〜+0x66 = 体型のバー 頭・太さ・身長・腕・腰・胸(byte、真ん中 + 位置)
MOD_BODY = [(0x61, _T("頭の大きさ"), 4), (0x62, _T("太さ"), 20), (0x63, _T("身長"), 20), (0x64, _T("腕の長さ"), 4), (0x65, _T("腰の高さ"), 4), (0x66, _T("胸の大きさ"), 4)]
MOD_PART_W = {0: 10, 1: 92, 2: 92, 3: 92, 4: 125, 10: 70, 11: 70}   # この値以上 = mod で足した異性の部品
MOD_ARMOR = range(5, 10)   # (507) 防具の枠 5〜9: 128〜195 = mod(CrossArmor)で足した異性の防具(mod 無しでは 0 番になる)
MOD_PART_NAME = {0: _T("輪郭"), 1: _T("顔の部品(枠1)"), 2: _T("顔の部品(枠2)"), 3: _T("顔の部品(枠3)"), 4: _T("髪"), 10: _T("装飾1"), 11: _T("装飾2")}


def app_base(o):
    """見た目の 0x80 バイトの先頭(無ければ None)"""
    if isinstance(o, PlayOfficer):
        return o.app if o.edit else None
    return o._p(0) if o.used else None


def mod_issues(o):
    """ゲームの範囲の外の値の説明のリスト"""
    p = app_base(o)
    if p is None:
        return []
    b = o.body
    out = []
    for off, nm, mx in MOD_BODY:
        v = b[p + off]
        if v > mx:
            out.append("%s %d" % (nm, v - 0x100 if v >= 0x80 else v))
    for k, w in MOD_PART_W.items():
        v = struct.unpack_from("<h", b, p + 0x12 + 2 * k)[0]
        if v >= w:
            out.append(_T("%s(異性 %d)") % (MOD_PART_NAME[k], v))
    for k in MOD_ARMOR:
        v = struct.unpack_from("<h", b, p + 0x12 + 2 * k)[0]
        if 128 <= v < 196:
            out.append(_T("%s(異性 %d)") % (_T("防具(枠%d)") % k, v))
    return out


def mod_fix(o):
    """範囲の外の値を ゲームの範囲に戻す。直した数を返す"""
    p = app_base(o)
    if p is None:
        return 0
    b = o.body
    n = 0
    for off, nm, mx in MOD_BODY:
        v = b[p + off]
        if v > mx:
            b[p + off] = 0 if v >= 0x80 else mx
            n += 1
    for k, w in MOD_PART_W.items():
        v = struct.unpack_from("<h", b, p + 0x12 + 2 * k)[0]
        if v >= w:
            nv = v - w
            if nv >= w:
                nv = 0
            struct.pack_into("<h", b, p + 0x12 + 2 * k, nv)
            n += 1
    for k in MOD_ARMOR:   # (507) 異性の防具は 0 番に
        v = struct.unpack_from("<h", b, p + 0x12 + 2 * k)[0]
        if 128 <= v < 196:
            struct.pack_into("<h", b, p + 0x12 + 2 * k, 0)
            n += 1
    return n


def _name_at(body, p):
    raw = bytes(body[p:p + 13]).split(b"\0")[0]
    try:
        return raw.decode("cp932")
    except UnicodeDecodeError:
        return raw.decode("cp932", "replace")


class Officer:
    """エディット武将 1 人(SystemSave の 0xC0 の記録。シナリオでは 3 か所に分かれている)"""
    has_kata = True
    has_iki = True
    has_par = True
    level = None

    def __init__(self, body, slot, scen=False):
        self.body = body
        self.slot = slot
        self.scen = scen
        self.ofs = TABLE_OFS + slot * REC_SIZE

    def _p(self, o):
        if not self.scen:
            return self.ofs + o
        if o < 0x80:
            return SCEN_APP + self.slot * 0x80 + o
        if o < 0xB0:
            return SCEN_HEAD + self.slot * 0x30 + (o - 0x80)
        return SCEN_TAIL + self.slot * 0x10 + (o - 0xB0)

    def _b(self, o):
        return self.body[self._p(o)]

    def _setb(self, o, v):
        self.body[self._p(o)] = v & 0xFF

    def _w(self, o):
        return struct.unpack_from("<H", self.body, self._p(o))[0]

    def _setw(self, o, v):
        struct.pack_into("<H", self.body, self._p(o), v & 0xFFFF)

    @property
    def no(self):
        return self.slot + 1

    @property
    def owner(self):
        return 850 + self.slot   # (v1.12) 戦場の Owner

    @property
    def used(self):
        return self._w(OFS_FLAG) != 0

    @property
    def officer_id(self):
        return self._w(0x80)

    @property
    def listed(self):
        return self.used

    @property
    def name(self):
        return _name_at(self.body, self._p(OFS_NAME))

    kata = property(lambda s: s._b(OFS_KATA), lambda s, v: s._setb(OFS_KATA, v))

    # (試験) 子供の印: +0x84 word 0x0419、+0x86〜+0x8B = FF、+0x8C word = 親の番号?(天火 = 0x10 で呂布のテーマ)
    def child_parent(self):
        if self._w(0x84) == 0:
            return None
        return self._w(0x8C)

    def set_child_parent(self, v):
        if v is None:
            for k in range(0x84, 0x8E):
                self._setb(k, 0)
            return
        self._setw(0x84, 0x0419)
        for k in range(0x86, 0x8C):
            self._setb(k, 0xFF)
        self._setw(0x8C, v)
    iki = property(lambda s: s._b(OFS_IKI), lambda s, v: s._setb(OFS_IKI, v))

    def strat(self, i):
        return self._b(OFS_STRAT + i)

    def set_strat(self, i, v):
        self._setb(OFS_STRAT + i, v)

    def stat(self, i):
        return self._w(STATS[i][1])

    def set_stat(self, i, v):
        self._setw(STATS[i][1], v)

    def apply_kata_standard(self):
        info = KATA_INFO.get(self.kata)
        if not info:
            return
        (s1, s2), st, sp = info
        self.set_strat(0, s1)
        self.set_strat(1, s2)
        for i in range(4):
            self.set_stat(i, st[i])
        self._setw(OFS_SPD_A, sp[0])
        self.set_stat(4, sp[1])
        self._setw(OFS_SPD_B, sp[2])


class PlayOfficer:
    """遊んでいる途中のセーブの武将 1 人(0x5C の記録)。秘計 6 つ と 能力 4 つ だけ変える"""
    has_kata = False
    has_iki = False
    has_par = False

    def __init__(self, body, idx):
        self.body = body
        self.slot = idx
        self.ofs = PLAY_TABLE + idx * PLAY_REC
        self.cat = play_cat(idx)
        k = idx - PLAY_EDIT_BASE
        self.app = PLAY_APP + k * 0x80 if 0 <= k < PLAY_APP_COUNT else None

    @property
    def no(self):
        return self.slot

    @property
    def owner(self):
        return self.slot   # (v1.12) 戦場の Owner

    @property
    def edit(self):
        return self.app is not None and struct.unpack_from("<H", self.body, self.app)[0] != 0

    @property
    def appear(self):
        return self.body[self.ofs + PLAY_APPEAR] != 0xFF

    @property
    def empty(self):         # 秘計が 6 つとも空き = 使っていない番号
        return bytes(self.body[self.ofs + PLAY_STRAT:self.ofs + PLAY_STRAT + 6]) == b"\xff" * 6

    @property
    def used(self):
        if self.cat == CAT_EDIT:
            return self.edit
        return self.cat is not None and not self.empty

    @property
    def listed(self):
        return self.used

    @property
    def name(self):
        if self.edit:
            return _name_at(self.body, self.app + OFS_NAME)
        return PERSONS.name(self.slot) or _T("(番号 %d)") % self.slot

    @property
    def kata(self):
        return self.body[self.app + OFS_KATA] if self.edit else None

    iki = None

    @property
    def level(self):
        return self.body[self.ofs + PLAY_LEVEL]

    def child_parent(self):  # ゲームの人の表 +0x0E(DW8E_Persons.txt から。このファイルでは変えられない)
        return PERSONS.char(self.slot)

    def strat(self, i):
        return self.body[self.ofs + PLAY_STRAT + i]

    def set_strat(self, i, v):
        self.body[self.ofs + PLAY_STRAT + i] = v & 0xFF

    def sort_strats(self):
        """ゲームのセーブと同じく 小さい順・空き(0xFF)は後ろ、同じ秘計は 1 つにする"""
        p = self.ofs + PLAY_STRAT
        v = sorted({x for x in self.body[p:p + 6] if x != NO_STRAT})
        v += [NO_STRAT] * (6 - len(v))
        self.body[p:p + 6] = bytes(v)

    def stat(self, i):
        o = PLAY_STATS.get(i)
        return None if o is None else struct.unpack_from("<H", self.body, self.ofs + o)[0]

    def set_stat(self, i, v):
        o = PLAY_STATS.get(i)
        if o is not None:
            struct.pack_into("<H", self.body, self.ofs + o, v & 0xFFFF)


class SaveFile:
    def __init__(self, path):
        self.path = path
        raw = open(path, "rb").read()
        self.kind = FILE_SIZE.get(len(raw))
        if self.kind is None:
            raise ValueError((_T("対応していないファイルです(大きさ %d バイト)。\n") +
                             _T("SystemSave.dat / EditScenarioSaveNN.dat / QuickSave.dat / EmpireSaveNN.dat を選んでください")) % len(raw))
        self.header = raw[:HEADER]
        chk, self.seed = struct.unpack_from("<HH", raw, HEADER)
        body1 = _crypt1(raw[HEADER + 4:], self.seed)
        if _sum16(body1) != chk:
            raise ValueError(_T("壊れているか、日本語版のセーブではありません(1 重目の合計が合いません)"))
        if self.kind == KIND_SYSTEM:
            body1, ok = _sys_layer(body1, True)
            if not ok:
                raise ValueError(_T("SystemSave.dat ではないか、壊れています(2 重目の合計が合いません)"))
        if bytes(body1[:4]) != b"\xf1\x28\x08\x14":
            raise ValueError(_T("セーブの印がありません"))
        self.body = body1
        if self.kind == KIND_PLAY:
            self.officers = [PlayOfficer(self.body, i) for i in range(PLAY_COUNT)]
            return
        scen = self.kind == KIND_SCEN
        self.officers = [Officer(self.body, i, scen) for i in range(REC_COUNT)]
        # +0x80 の番号は 枠と同じとは限らない(取り込んだ武将などは元の番号のまま。同じ番号が 2 人いることもある)。
        # 範囲の外の番号がある時だけ 形が違うとみなす
        used = [o for o in self.officers if o.used]
        out = [o.slot for o in used if not ID_BASE <= o.officer_id < ID_BASE + REC_COUNT]
        if used and len(out) > len(used) // 2:
            raise ValueError(_T("武将の表の位置が合いません(違うバージョンのセーブかもしれません)"))
        self.id_mismatch = sum(1 for o in used if o.officer_id != ID_BASE + o.slot)

    def delete_officer(self, o):
        """(v1.11) SystemSave の武将を 空きの枠にする(空きの枠の中身を写し、番号 +0x80 は この枠の番号)"""
        if self.kind != KIND_SYSTEM:
            raise ValueError(_T("消せるのは SystemSave.dat のエディット武将だけです"))
        tmpl = None
        for q in self.officers:
            if not q.used and q.slot != o.slot:
                tmpl = bytes(self.body[q.ofs:q.ofs + REC_SIZE])
                break
        if tmpl is None:
            raise ValueError(_T("空きの枠が無いので 消し方の見本がありません"))
        self.body[o.ofs:o.ofs + REC_SIZE] = tmpl
        struct.pack_into("<H", self.body, o.ofs + 0x80, ID_BASE + o.slot)

    def _encode(self, body):
        b1 = bytearray(body)
        if self.kind == KIND_SYSTEM:
            b1[-1] = sum(b1[:-1]) & 0xFF   # 2 重目の和(最後の 1 バイト)
            self.body[-1] = b1[-1]
            b1 = _sys_layer(b1, False)
        chk = _sum16(b1)
        return self.header + struct.pack("<HH", chk, self.seed) + bytes(_crypt1(b1, self.seed))

    def build(self):
        return self._encode(self.body)

    def _decode(self, data):
        chk, seed = struct.unpack_from("<HH", data, HEADER)
        b1 = _crypt1(data[HEADER + 4:], seed)
        if _sum16(b1) != chk:
            return None
        if self.kind == KIND_SYSTEM:
            b1, ok = _sys_layer(b1, True)
            if not ok:
                return None
        return b1

    def save(self, path=None):
        path = path or self.path
        data = self.build()
        # 書いた物をもう一度解いて確かめる
        if len(data) not in FILE_SIZE or self._decode(data) != self.body:
            raise RuntimeError(_T("保存する前の確かめで失敗しました(保存していません)"))
        backup = None
        if os.path.exists(path):
            backup = path + ".bak_" + datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
            shutil.copy2(path, backup)
        with open(path, "wb") as f:
            f.write(data)
        return backup


# ---------------------------------------------------------------- LINKDATA0.BIN
# LINKDATA.IDX = 32 バイト × 件数(位置, 大きさ, 圧縮後の大きさ, 圧縮の印 各 8 バイト)。件 0 は圧縮なしの入れ物で、
# その中の XL の表(357EEditor の「NPC」、Aldnoah の 003.xl)= 2103 人 × 0x17 バイト(+0x24 から)。
# 記録: +0x0A〜+0x0F 秘計 6 つ(空き 0xFF)、+0x10 生き様、+0x11〜+0x14 輕功など、+0x15 word 番号
LINK_COUNT = 0x837
LINK_REC = 0x17
LINK_DATA = 0x24
LINK_STRAT = 0x0A
LINK_IKI = 0x10
LINK_SIZE = LINK_DATA + LINK_COUNT * LINK_REC
LINK_BACKUP_DIR = os.path.join(HERE, "LINKDATA_backup")
ALD_NAMES_REL = os.path.join("Aldnoah-Engine-2.023", "Aldnoah_Logic", "dw8e_doc", "dw8e_unit_names.txt")
ALD_WOL_REL = os.path.join("Aldnoah-Engine-2.023", "Aldnoah_Logic", "dw8e_doc", "dw8e_wayoflife.txt")
# (v1.10) LINKDATA の生き様の番号は SystemSave と同じ(ゲームの文で確認: 0 漢中王 … 8 飛将軍 … 12 傾国の美女 … 54 解語の花)。
# 下の英語の表は Aldnoah の物(使っていない、参考)
LINK_IKI_MAX = 54
LINK_IKI_NAMES_EN = ["King of Hanzhong", "Tyrannical King", "Hero of Chaos", "The Little Conqueror", "Unrecognized Genius",
                     "Unparalleled Strategist", "Duplicitous Joker", "Aide to Kings", "Flying General", "Bold and Brave",
                     "God of War", "Tall and Handsome", "Seductive Beauty", "Benevolent Ruler", "Tyrant of Chaos",
                     "Outstanding Talent", "Ruler of the Midlands", "Unmatched Intellect", "Wiley Tactician", "Unpredictable Schemer",
                     "Close Adviser", "Unmatched Under Heaven", "High Spirited Commander", "Undefeated Veteran", "Ordinary Man",
                     "Devil May Care Warrior", "Keen Eyed General", "Rising Star", "Trustworthy Hero", "General of the Land",
                     "Elite Warrior", "Lord's Right Hand", "Loyal General", "Wandering Warrior", "Humble Retainer",
                     "Heroic Unifier", "Diamond in the Rough", "Stormy Life", "Pinnacle of Splendor", "Raging Commander",
                     "Precise Intellect", "Loyal Warrior", "Calm Traitor", "General Amid Chaos", "Many Faceted General",
                     "All Encompassing", "Great Authority", "Mighty Warriors", "Virtuous Saint", "Fiendish Beast",
                     "Life of Ups and Downs", "Immortal", "Unprincipled Thug", "Honest and Handsome", "Fair Flower"]


def is_linkdata(path):
    return os.path.basename(path).upper().startswith("LINKDATA") and path.upper().endswith(".BIN")


def link_table_ok(b):
    return (len(b) >= LINK_SIZE and b[:2] == b"XL" and struct.unpack_from("<HHHI", b, 6) == (0x14, LINK_COUNT, LINK_REC, LINK_DATA))


class LinkOfficer:
    """LINKDATA0.BIN の武将の 1 人(0x17 の記録)。秘計 6 つ と 生き様"""
    has_kata = False
    has_iki = True
    has_par = False
    edit = False
    appear = True
    kata = None
    level = None
    ald_names = []

    def __init__(self, body, idx):
        self.body = body
        self.slot = idx
        self.ofs = LINK_DATA + idx * LINK_REC
        self.cat = play_cat(idx)

    @property
    def no(self):
        return self.slot

    @property
    def owner(self):
        return self.slot   # (v1.12) 戦場の Owner

    @property
    def used(self):
        if self.cat not in (CAT_UNIQ, CAT_GEN):
            return False
        r = self.body[self.ofs + LINK_STRAT:self.ofs + LINK_IKI + 1]
        return bytes(r) != b"\xff" * 7

    @property
    def listed(self):
        return self.used

    @property
    def name(self):
        nm = PERSONS.name(self.slot)
        if not nm and self.slot < len(self.ald_names):
            nm = self.ald_names[self.slot]
        return nm or _T("(番号 %d)") % self.slot

    iki = property(lambda s: s.body[s.ofs + LINK_IKI],
                   lambda s, v: s.body.__setitem__(s.ofs + LINK_IKI, v & 0xFF))

    def child_parent(self):
        return PERSONS.char(self.slot)

    def strat(self, i):
        return self.body[self.ofs + LINK_STRAT + i]

    def set_strat(self, i, v):
        self.body[self.ofs + LINK_STRAT + i] = v & 0xFF

    def stat(self, i):
        return None

    def set_stat(self, i, v):
        pass


class LinkFile:
    kind = KIND_LINK

    def __init__(self, path):
        self.path = path
        idx = os.path.join(os.path.dirname(path), "LINKDATA.IDX")
        if not os.path.exists(idx):
            raise ValueError(_T("同じフォルダに LINKDATA.IDX がありません"))
        with open(idx, "rb") as f:
            off, size, csize, flag = struct.unpack("<QQQQ", f.read(32))
        if flag != 0 or not 0 < size < 0x1000000:
            raise ValueError(_T("LINKDATA の 0 番が思っていた形ではありません(圧縮されている?)"))
        with open(path, "rb") as f:
            f.seek(off)
            ent = f.read(size)
        hits = []
        p = ent.find(b"XL")
        while p >= 0:
            if link_table_ok(ent[p:p + LINK_SIZE]):
                hits.append(p)
            p = ent.find(b"XL", p + 1)
        if len(hits) != 1:
            raise ValueError(_T("武将の表(XL、2103 人 × 0x17)が見つかりません(%d 個)") % len(hits))
        self.pos = off + hits[0]
        self.orig = bytes(ent[hits[0]:hits[0] + LINK_SIZE])
        self.body = bytearray(self.orig)
        LinkOfficer.ald_names = self.load_ald_names(os.path.dirname(path))
        self.officers = [LinkOfficer(self.body, i) for i in range(LINK_COUNT)]

    @staticmethod
    def load_ald_names(game_dir):
        p = os.path.join(game_dir, ALD_NAMES_REL)
        try:
            with open(p, "r", encoding="utf-8-sig", errors="replace") as f:
                return [x.strip() for x in f.read().splitlines()]
        except OSError:
            return []

    def _write(self, data, expect):
        with open(self.path, "r+b") as f:
            f.seek(self.pos)
            if f.read(LINK_SIZE) != expect:
                raise RuntimeError(_T("LINKDATA0.BIN のこの表が、開いた後に変わっています。読み直してください(保存していません)"))
            f.seek(self.pos)
            f.write(data)
            f.flush()
            f.seek(self.pos)
            if f.read(LINK_SIZE) != bytes(data):
                raise RuntimeError(_T("書いた後の確かめで合いませんでした"))

    def save(self, path=None):
        os.makedirs(LINK_BACKUP_DIR, exist_ok=True)
        first = os.path.join(LINK_BACKUP_DIR, "NPC_table_first.bin")
        if not os.path.exists(first):
            with open(first, "wb") as f:
                f.write(self.orig)
        backup = os.path.join(LINK_BACKUP_DIR, "NPC_table_" + datetime.datetime.now().strftime("%Y%m%d_%H%M%S") + ".bin")
        with open(backup, "wb") as f:
            f.write(self.orig)
        try:
            self._write(self.body, self.orig)
        except PermissionError:
            raise RuntimeError(_T("LINKDATA0.BIN に書けません。ゲームや 357EEditor を閉じてから保存してください"))
        self.orig = bytes(self.body)
        return backup

    def restore(self, path):
        data = open(path, "rb").read()
        if len(data) != LINK_SIZE or not link_table_ok(data):
            raise ValueError(_T("この表の控えではありません"))
        try:
            self._write(data, self.orig)
        except PermissionError:
            raise RuntimeError(_T("LINKDATA0.BIN に書けません。ゲームや 357EEditor を閉じてください"))
        self.orig = data
        self.body[:] = data


# ---------------------------------------------------------------- 画面
KEEP = _T("(そのまま)")
NOTE = {
    KIND_SYSTEM: _T("(能力は空欄ならそのまま。※ SystemSave の 能力 と 初期秘計1・2 は、ゲームが\n 能力のタイプの値を使うので効きません)"),
    KIND_SCEN: _T("(試験: シナリオの中のエディット武将の写しを変えます。\n このシナリオで新しく始めた時に、能力と初期秘計1・2 が効くか試してください)"),
    KIND_LINK: _T("(LINKDATA0.BIN の無双・汎用武将の元の値。新しく始めるゲームに効きます。\n 変えられるのは 秘計 6 つ と 生き様。保存の前にゲームと 357EEditor を閉じてください)"),
    KIND_PLAY: _T("(遊んでいる途中の今の値を直接変えます。秘計 6 つは全部自由(保存の前に小さい順に並べます)。\n 移動・型・生き様・キャラ番号は、このファイルでは変えられません。キャラ番号は見るだけ)"),
}
COLS = ["no", "own", "name", "kata", "iki", "s1", "s2", "s3", "s4", "s5", "s6",
        "hp", "atk", "def", "cmd", "spd", "par", "lv"]
STRAT_LABELS = {True: [_T("初期秘計1"), _T("初期秘計2"), _T("得意秘計1"), _T("得意秘計2"), _T("得意秘計3"), _T("得意秘計4")],
                False: [_T("秘計1"), _T("秘計2"), _T("秘計3"), _T("秘計4"), _T("秘計5"), _T("秘計6")]}


class App:
    def __init__(self, root):
        self.root = root
        self.sf = None
        self.dirty = False
        self.names = Names()
        self.names.load(NAMES_FILE)
        self.cat = CAT_ALL
        self.load_persons_auto()
        root.title(APP_TITLE)
        root.geometry("1680x860")
        root.protocol("WM_DELETE_WINDOW", self.on_close)
        self.build_ui()
        if os.path.exists(DEFAULT_PATH):
            self.open_file(DEFAULT_PATH)

    # --- 武将の名前(DW8E_Persons.txt)
    def persons_candidates(self):
        c = []
        try:
            with open(SETTINGS_FILE, "r", encoding="utf-8-sig") as f:
                for line in f:
                    if line.startswith("persons="):
                        c.append(line.split("=", 1)[1].strip())
        except OSError:
            pass
        c.append(os.path.join(HERE, PERSONS_NAME))
        c += [os.path.join(d, PERSONS_NAME) for d in GAME_DIRS]
        return c

    def load_persons_auto(self):
        for path in self.persons_candidates():
            if path and os.path.exists(path):
                try:
                    PERSONS.load(path)
                    return True
                except (OSError, ValueError):
                    continue
        return False

    def ask_persons(self):
        init = next((d for d in GAME_DIRS if os.path.isdir(d)), HERE)
        p = filedialog.askopenfilename(title=_T("DW8E_Persons.txt を選ぶ(ゲームのフォルダ)"), initialdir=init,
                                       filetypes=[(_T("武将の名前"), "DW8E_Persons*.txt"), (_T("すべて"), "*.*")])
        if not p:
            return
        try:
            PERSONS.load(p)
        except Exception as e:
            messagebox.showerror(APP_TITLE, _T("読めませんでした:\n%s\n\n%s") % (p, e))
            return
        try:
            with open(SETTINGS_FILE, "w", encoding="utf-8-sig") as f:
                f.write("persons=%s\n" % p)
        except OSError:
            pass
        self.fill_par_values()
        self.refresh()
        self.set_status(_T("武将の名前を読みました: %d 人(%s)") % (len(PERSONS.rec), p))

    def fill_par_values(self):
        vals = []
        for ch, nms in sorted(PERSONS.char_list().items()):
            t = "、".join(nms[:3]) + (_T(" ほか %d 人") % (len(nms) - 3) if len(nms) > 3 else "")
            vals.append("%d %s" % (ch, t))
        try:
            self.cb_par.configure(values=[_T("x 印を消す")] + vals)
        except AttributeError:
            pass

    # --- 名前の一覧
    def strat_values(self, with_keep=True):
        v = [KEEP] if with_keep else []
        v.append(_T("-- なし"))
        v += ["%02d %s" % (i, self.names.strat[i]) for i in range(STRAT_MAX + 1)]
        return v

    def iname(self, v, default=None):
        return self.names.iki.get(v, default if default is not None else _T("生き様%02d") % v)

    def iki_values(self):
        # ゲームの画面と同じ並び(上から)。最後に画面で選べない番号
        order = IKI_ORDER + [i for i in range(IKI_MAX + 1) if i not in IKI_ORDER]
        return [KEEP] + ["%02d %s" % (i, self.names.iki[i]) for i in order]

    def kata_values(self):
        return [KEEP] + ["%02d %s" % (i, self.names.kata[i]) for i in range(KATA_MAX + 1)]

    def sname(self, v):
        if v == NO_STRAT:
            return _T("なし")
        return self.names.strat.get(v, _T("秘計%02d") % v)

    @staticmethod
    def parse_id(text):
        if not text or text == KEEP:
            return None
        if text.startswith("--"):
            return NO_STRAT
        try:
            return int(text.split()[0])
        except (ValueError, IndexError):
            return None

    # --- 画面の部品
    def build_ui(self):
        top = ttk.Frame(self.root, padding=4)
        top.pack(fill="x")
        ttk.Button(top, text=_T("開く"), command=self.ask_open).pack(side="left")
        ttk.Button(top, text=_T("保存"), command=self.save).pack(side="left", padx=4)
        ttk.Button(top, text=_T("読み直す(変更を捨てる)"), command=self.reload).pack(side="left")
        ttk.Button(top, text=_T("武将の名前を読む"), command=self.ask_persons).pack(side="left", padx=4)
        self.btn_restore = ttk.Button(top, text=_T("LINKDATA の表を元に戻す"), command=self.restore_link, state="disabled")
        self.btn_restore.pack(side="left")
        self.show_empty = tk.BooleanVar(value=False)
        self.chk_empty = ttk.Checkbutton(top, text=_T("空きの枠も表示"), variable=self.show_empty,
                                         command=self.refresh)
        self.chk_empty.pack(side="left", padx=10)
        ttk.Label(top, text=_T("検索:")).pack(side="left")
        self.search = tk.StringVar()
        e = ttk.Entry(top, textvariable=self.search, width=16)
        e.pack(side="left")
        e.bind("<Return>", lambda ev: self.refresh())
        ttk.Label(top, text=_T("キャラ番号:")).pack(side="left", padx=(8, 0))
        self.par_q = tk.StringVar()
        e2 = ttk.Entry(top, textvariable=self.par_q, width=6)
        e2.pack(side="left")
        e2.bind("<Return>", lambda ev: self.refresh())
        ttk.Button(top, text=_T("絞り込む"), command=self.refresh).pack(side="left", padx=2)
        self.path_lbl = ttk.Label(top, text=_T("(ファイル未選択)"))
        self.path_lbl.pack(side="left", padx=10)

        main = ttk.PanedWindow(self.root, orient="horizontal")
        main.pack(fill="both", expand=True)

        # 一覧
        lf = ttk.Frame(main)
        self.cat_nb = ttk.Notebook(lf)
        for key, t in CATS:
            self.cat_nb.add(ttk.Frame(self.cat_nb, height=1), text=t)
        self.cat_nb.pack(side="top", fill="x")
        self.cat_nb.bind("<<NotebookTabChanged>>", self.on_cat)
        tf = ttk.Frame(lf)
        tf.pack(side="top", fill="both", expand=True)
        cols = COLS
        heads = ["No", "Owner", _T("名前"), _T("能力のタイプ"), _T("生き様"), _T("初期秘計1"), _T("初期秘計2"),
                 _T("得意秘計1"), _T("得意秘計2"), _T("得意秘計3"), _T("得意秘計4"),
                 _T("体力"), _T("攻撃"), _T("防御"), _T("統率"), _T("移動"), _T("キャラ"), "Lv"]
        widths = [45, 55, 110, 95, 100, 120, 120, 125, 125, 125, 125, 45, 45, 45, 45, 45, 45, 35]
        self.tree = ttk.Treeview(tf, columns=cols, show="headings", selectmode="extended")
        for c, h, w in zip(cols, heads, widths):
            self.tree.heading(c, text=h, command=lambda c=c: self.sort_by(c))
            self.tree.column(c, width=w, anchor="w" if c in ("name", "kata", "iki") or c.startswith("s") else "e")
        sb = ttk.Scrollbar(tf, orient="vertical", command=self.tree.yview)
        self.tree.configure(yscrollcommand=sb.set)
        self.tree.pack(side="left", fill="both", expand=True)
        sb.pack(side="left", fill="y")
        self.tree.bind("<<TreeviewSelect>>", self.on_select)
        main.add(lf, weight=3)

        # 右: 編集
        rf = ttk.Frame(main, padding=6)
        main.add(rf, weight=1)
        self.sel_lbl = ttk.Label(rf, text=_T("選んだ武将: 0 人"))
        self.sel_lbl.pack(anchor="w")

        ef = ttk.LabelFrame(rf, text=_T("選んだ武将を変える(「(そのまま)」の所は変えない)"), padding=6)
        ef.pack(fill="x", pady=4)
        r = 0
        ttk.Label(ef, text=_T("能力のタイプ")).grid(row=r, column=0, sticky="w")
        self.kata_widgets = []
        self.cb_kata = ttk.Combobox(ef, values=self.kata_values(), width=28, state="readonly")
        self.kata_widgets.append(self.cb_kata)
        self.cb_kata.grid(row=r, column=1, sticky="w")
        r += 1
        self.kata_std = tk.BooleanVar(value=True)
        w = ttk.Checkbutton(ef, text=_T("タイプを変えたら 初期秘計1・2 と能力をそのタイプの標準にする"),
                            variable=self.kata_std)
        w.grid(row=r, column=0, columnspan=2, sticky="w")
        self.kata_widgets.append(w)
        r += 1
        ttk.Label(ef, text=_T("生き様")).grid(row=r, column=0, sticky="w")
        self.cb_iki = ttk.Combobox(ef, values=self.iki_values(), width=28, state="readonly")
        self.kata_widgets.append(self.cb_iki)
        self.cb_iki.grid(row=r, column=1, sticky="w")
        r += 1
        self.cb_strat = []
        self.strat_lbls = []
        for i, t in enumerate(STRAT_LABELS[True]):
            lb = ttk.Label(ef, text=t)
            lb.grid(row=r, column=0, sticky="w")
            self.strat_lbls.append(lb)
            cb = ttk.Combobox(ef, values=self.strat_values(), width=28, state="readonly")
            cb.grid(row=r, column=1, sticky="w")
            self.cb_strat.append(cb)
            r += 1
        self.ent_stat = []
        self.stat_widgets = []
        for i, (t, _) in enumerate(STATS):
            ttk.Label(ef, text=t).grid(row=r, column=0, sticky="w")
            v = tk.StringVar()
            w = ttk.Entry(ef, textvariable=v, width=10)
            w.grid(row=r, column=1, sticky="w")
            if i == 4:
                self.kata_widgets.append(w)
            else:
                self.stat_widgets.append(w)
            self.ent_stat.append(v)
            r += 1
        ttk.Label(ef, text=_T("キャラ番号(子供の印)")).grid(row=r, column=0, sticky="w")
        self.ent_par = tk.StringVar()
        w = ttk.Combobox(ef, textvariable=self.ent_par, width=28)
        w.grid(row=r, column=1, sticky="w")
        self.cb_par = w
        self.kata_widgets.append(w)
        r += 1
        ttk.Label(ef, text=_T("(16 = 呂布(敵で出ると呂布のテーマ)。179〜217 は特殊な番号なので入れない。\n 空欄 = そのまま、x = 印を消す。一覧は 無双・汎用武将の持っている番号\n(DW8E_Persons.txt を読んだ時))"),
                  foreground="#666").grid(row=r, column=0, columnspan=2, sticky="w")
        r += 1
        self.note_lbl = ttk.Label(ef, text=NOTE[KIND_SYSTEM], foreground="#666")
        self.note_lbl.grid(row=r, column=0, columnspan=2, sticky="w")
        r += 1
        bf = ttk.Frame(ef)
        bf.grid(row=r, column=0, columnspan=2, sticky="w", pady=4)
        ttk.Button(bf, text=_T("選んだ武将に反映"), command=self.apply_edit).pack(side="left")
        ttk.Button(bf, text=_T("入力を(そのまま)に戻す"), command=self.clear_edit).pack(side="left", padx=4)

        # (v1.11) mod で広げた値
        mbox = ttk.LabelFrame(rf, text=_T("mod で広げた値(体型の段・異性の部品)"), padding=6)
        mbox.pack(fill="x", pady=4)
        ttk.Label(mbox, text=(_T("mod 無しで ゲームの範囲の外の値の武将を読み込むと 落ちます(消すこともできません)。\n") +
                  _T("mod を外す前に ここで直すか消して 保存してください。一覧の [mod] が対象です。")),
                  foreground="#a33").pack(anchor="w")
        mb = ttk.Frame(mbox)
        mb.pack(anchor="w", pady=2)
        ttk.Button(mb, text=_T("[mod] の武将を全部選ぶ"), command=self.mod_select).pack(side="left")
        ttk.Button(mb, text=_T("選んだ武将をゲームの範囲に戻す"), command=self.mod_fix_sel).pack(side="left", padx=4)
        ttk.Button(mb, text=_T("選んだ武将を消す"), command=self.mod_delete_sel).pack(side="left")

        # ランダム
        rbox = ttk.LabelFrame(rf, text=_T("ランダムに入れる"), padding=6)
        rbox.pack(fill="both", expand=True, pady=4)
        tg = ttk.Frame(rbox)
        tg.pack(fill="x")
        self.rnd_target = tk.StringVar(value="sel")
        ttk.Label(tg, text=_T("対象:")).pack(side="left")
        ttk.Radiobutton(tg, text=_T("選んだ武将"), variable=self.rnd_target, value="sel").pack(side="left")
        ttk.Radiobutton(tg, text=_T("一覧に出ている全員"), variable=self.rnd_target, value="shown").pack(side="left", padx=(8, 0))
        ttk.Radiobutton(tg, text=_T("No の範囲"), variable=self.rnd_target, value="range").pack(side="left", padx=(8, 0))
        self.rnd_from = tk.StringVar(value="1")
        self.rnd_to = tk.StringVar(value="850")
        ttk.Entry(tg, textvariable=self.rnd_from, width=5).pack(side="left")
        ttk.Label(tg, text="〜").pack(side="left")
        ttk.Entry(tg, textvariable=self.rnd_to, width=5).pack(side="left")
        nb = ttk.Notebook(rbox)
        nb.pack(fill="both", expand=True, pady=(4, 0))
        rnd = ttk.Frame(nb, padding=4)
        nb.add(rnd, text=_T("秘計"))
        rik = ttk.Frame(nb, padding=4)
        nb.add(rik, text=_T("生き様"))
        rkt = ttk.Frame(nb, padding=4)
        nb.add(rkt, text=_T("能力のタイプ"))
        self.rkt_tab = rkt
        self.rnd_nb = nb
        rst = ttk.Frame(nb, padding=4)
        nb.add(rst, text=_T("能力"))
        ttk.Label(rst, text=_T("入れる能力:")).grid(row=0, column=0, sticky="w")
        stf = ttk.Frame(rst)
        stf.grid(row=0, column=1, sticky="w")
        self.rnd_stats = []
        for i, (t, _) in enumerate(STATS[:4]):
            v = tk.BooleanVar(value=True)
            ttk.Checkbutton(stf, text=t, variable=v).pack(side="left")
            self.rnd_stats.append(v)
        ttk.Label(rst, text=_T("範囲:")).grid(row=1, column=0, sticky="w")
        rgf = ttk.Frame(rst)
        rgf.grid(row=1, column=1, sticky="w")
        self.st_min = tk.StringVar(value=str(LEVEL_MIN))
        self.st_max = tk.StringVar(value=str(LEVEL_MAX))
        ttk.Entry(rgf, textvariable=self.st_min, width=6).pack(side="left")
        ttk.Label(rgf, text="〜").pack(side="left")
        ttk.Entry(rgf, textvariable=self.st_max, width=6).pack(side="left")
        self.st_each = tk.BooleanVar(value=True)
        ttk.Radiobutton(rst, text=_T("能力ごとに別の数"), variable=self.st_each, value=True).grid(
            row=2, column=0, columnspan=2, sticky="w")
        ttk.Radiobutton(rst, text=_T("1 人の中は全部同じ数"), variable=self.st_each, value=False).grid(
            row=3, column=0, columnspan=2, sticky="w")
        ttk.Button(rst, text=_T("能力をランダムに入れる"), command=self.randomize_stats).grid(
            row=4, column=0, columnspan=2, sticky="w", pady=4)
        ttk.Label(rnd, text=_T("入れる枠:")).grid(row=2, column=0, sticky="w")
        sf = ttk.Frame(rnd)
        sf.grid(row=2, column=1, sticky="w")
        self.rnd_slots = []
        self.rnd_slot_cbs = []
        for i, t in enumerate([_T("初1"), _T("初2"), _T("得1"), _T("得2"), _T("得3"), _T("得4")]):
            v = tk.BooleanVar(value=i >= 2)
            cb = ttk.Checkbutton(sf, text=t, variable=v)
            cb.pack(side="left")
            self.rnd_slots.append(v)
            self.rnd_slot_cbs.append(cb)
        self.rnd_nodup = tk.BooleanVar(value=True)
        ttk.Checkbutton(rnd, text=_T("1 人の中で同じ秘計を重ねない"), variable=self.rnd_nodup).grid(
            row=3, column=0, columnspan=2, sticky="w")
        ttk.Label(rnd, text=_T("使う秘計(Ctrl / Shift で複数。何も選ばなければ 52 以外の全部):")).grid(
            row=4, column=0, columnspan=2, sticky="w")
        pf = ttk.Frame(rnd)
        pf.grid(row=5, column=0, columnspan=2, sticky="nsew")
        rnd.rowconfigure(5, weight=1)
        rnd.columnconfigure(1, weight=1)
        self.pool = tk.Listbox(pf, selectmode="extended", height=8, exportselection=False)
        psb = ttk.Scrollbar(pf, orient="vertical", command=self.pool.yview)
        self.pool.configure(yscrollcommand=psb.set)
        self.pool.pack(side="left", fill="both", expand=True)
        psb.pack(side="left", fill="y")
        for i in range(STRAT_MAX + 1):
            self.pool.insert("end", "%02d %s" % (i, self.names.strat[i]))
        ttk.Button(rnd, text=_T("秘計をランダムに入れる"), command=self.randomize).grid(row=6, column=0, columnspan=2, sticky="w", pady=4)

        # 生き様のランダム
        ttk.Label(rik, text=_T("使う生き様(Ctrl / Shift で複数。何も選ばなければ全部):")).pack(anchor="w")
        self.iki_hidden = tk.BooleanVar(value=False)
        ttk.Checkbutton(rik, text=_T("画面で選べない生き様(悪鬼羅刹など)も使う"), variable=self.iki_hidden,
                        command=self.fill_iki_pool).pack(anchor="w")
        ipf = ttk.Frame(rik)
        ipf.pack(fill="both", expand=True)
        self.iki_pool = tk.Listbox(ipf, selectmode="extended", height=8, exportselection=False)
        isb = ttk.Scrollbar(ipf, orient="vertical", command=self.iki_pool.yview)
        self.iki_pool.configure(yscrollcommand=isb.set)
        self.iki_pool.pack(side="left", fill="both", expand=True)
        isb.pack(side="left", fill="y")
        self.fill_iki_pool()
        ttk.Button(rik, text=_T("生き様をランダムに入れる"), command=self.randomize_iki).pack(anchor="w", pady=4)

        # 能力のタイプのランダム
        ttk.Label(rkt, text=_T("使うタイプ(Ctrl / Shift で複数。何も選ばなければ全部):")).pack(anchor="w")
        kpf = ttk.Frame(rkt)
        kpf.pack(fill="both", expand=True)
        self.kata_pool = tk.Listbox(kpf, selectmode="extended", height=8, exportselection=False)
        ksb = ttk.Scrollbar(kpf, orient="vertical", command=self.kata_pool.yview)
        self.kata_pool.configure(yscrollcommand=ksb.set)
        self.kata_pool.pack(side="left", fill="both", expand=True)
        ksb.pack(side="left", fill="y")
        for i in range(KATA_MAX + 1):
            self.kata_pool.insert("end", "%02d %s" % (i, self.names.kata[i]))
        self.kata_rnd_std = tk.BooleanVar(value=True)
        ttk.Checkbutton(rkt, text=_T("初期秘計1・2 と能力をタイプの標準にする(ゲームと同じ)"),
                        variable=self.kata_rnd_std).pack(anchor="w")
        self.kata_rnd_dup = tk.BooleanVar(value=True)
        ttk.Checkbutton(rkt, text=_T("得意秘計が新しい初期秘計と重なったら、別の秘計に入れ替える"),
                        variable=self.kata_rnd_dup).pack(anchor="w")
        ttk.Button(rkt, text=_T("能力のタイプをランダムに入れる"), command=self.randomize_kata).pack(anchor="w", pady=4)

        self.status = ttk.Label(self.root, text="", relief="sunken", anchor="w")
        self.status.pack(fill="x")
        self.sort_col = "no"
        self.sort_rev = False

    # --- ファイル
    def ask_open(self):
        if not self.confirm_discard():
            return
        init = os.path.dirname(DEFAULT_PATH) if os.path.isdir(os.path.dirname(DEFAULT_PATH)) else HERE
        p = filedialog.askopenfilename(title=_T("セーブ か LINKDATA0.BIN を選ぶ"), initialdir=init,
                                       filetypes=[(_T("セーブ・LINKDATA"), "SystemSave*.dat* EditScenarioSave*.dat* QuickSave*.dat* EmpireSave*.dat* LINKDATA0.BIN"),
                                                  (_T("すべて"), "*.*")])
        if p:
            self.open_file(p)

    def open_file(self, path):
        try:
            self.sf = LinkFile(path) if is_linkdata(path) else SaveFile(path)
        except Exception as e:
            messagebox.showerror(APP_TITLE, _T("開けませんでした:\n%s\n\n%s") % (path, e))
            return
        self.dirty = False
        self.path_lbl.config(text="%s   [%s]" % (path, KIND_TEXT[self.sf.kind]))
        self.setup_mode()
        self.refresh()
        if self.sf.kind == KIND_LINK:
            cnt = {c: sum(1 for o in self.sf.officers if o.cat == c and o.used) for c in (CAT_UNIQ, CAT_GEN)}
            self.set_status(_T("開きました: LINKDATA0.BIN の表(位置 0x%X) 無双武将 %d 人・汎用武将 %d 人") % (
                self.sf.pos, cnt[CAT_UNIQ], cnt[CAT_GEN]))
        elif self.sf.kind == KIND_PLAY:
            cnt = {c: sum(1 for o in self.sf.officers if o.cat == c and o.used) for c in (CAT_UNIQ, CAT_GEN, CAT_EDIT)}
            self.set_status(_T("開きました: 無双武将 %d 人・汎用武将 %d 人・エディット武将 %d 人%s") % (
                cnt[CAT_UNIQ], cnt[CAT_GEN], cnt[CAT_EDIT],
                "" if PERSONS.rec else _T("(名前は「武将の名前を読む」で DW8E_Persons.txt を読むと出ます)")))
        else:
            n = sum(1 for o in self.sf.officers if o.used)
            mm = getattr(self.sf, "id_mismatch", 0)
            self.set_status(_T("開きました: エディット武将 %d 人(850 枠)%s") % (
                n, _T("。枠と番号が違う武将 %d 人(取り込んだ武将など。そのままにします)") % mm if mm else ""))

    @property
    def play(self):
        return bool(self.sf) and self.sf.kind == KIND_PLAY

    @property
    def link(self):
        return bool(self.sf) and self.sf.kind == KIND_LINK

    @property
    def numbered(self):    # 番号の表(無双・汎用・エディットが並ぶ)
        return self.play or self.link

    def setup_mode(self):
        play = self.numbered
        st = "disabled" if play else "normal"
        for w in self.kata_widgets:
            on = not play or (self.link and w is self.cb_iki)
            try:
                w.configure(state=("disabled" if not on else ("readonly" if isinstance(w, ttk.Combobox) and w is not self.cb_par else "normal")))
            except tk.TclError:
                pass
        for w in self.stat_widgets:
            w.configure(state="disabled" if self.link else "normal")
        self.btn_restore.configure(state="normal" if self.link else "disabled")
        self.cb_iki.configure(values=self.iki_values())
        self.fill_iki_pool()
        for lb, t in zip(self.strat_lbls, STRAT_LABELS[not play]):
            lb.configure(text=t)
        heads = STRAT_LABELS[not play]
        for c, t in zip(["s1", "s2", "s3", "s4", "s5", "s6"], heads):
            self.tree.heading(c, text=t)
        self.chk_empty.configure(text=_T("空きの番号も表示") if play else _T("空きの枠も表示"))
        for i, (key, t) in enumerate(CATS):
            if self.link:
                ok = key != CAT_EDIT
            else:
                ok = play or key in (CAT_ALL, CAT_EDIT)
            self.cat_nb.tab(i, state="normal" if ok else "disabled")
        if (not play and self.cat not in (CAT_ALL, CAT_EDIT)) or (self.link and self.cat == CAT_EDIT):
            self.cat_nb.select(0)
            self.cat = CAT_ALL
        self.note_lbl.configure(text=NOTE[self.sf.kind])
        self.rnd_nb.tab(1, state="normal" if (self.link or not play) else "disabled")   # 生き様
        self.rnd_nb.tab(2, state=st)                                                   # 能力のタイプ
        self.rnd_nb.tab(3, state="disabled" if self.link else "normal")                # 能力
        if play:
            self.rnd_nb.select(0)
        self.rnd_slot_labels(play)
        for i, v in enumerate(self.rnd_slots):
            v.set(True if play else i >= 2)
        self.set_range_for_cat()
        self.fill_par_values()

    def set_range_for_cat(self):
        if self.numbered:
            a, b = CAT_RANGE[self.cat]
            if self.link and self.cat == CAT_ALL:
                a, b = 0, 849
        else:
            a, b = 1, 850
        self.rnd_from.set(str(a))
        self.rnd_to.set(str(b))

    def on_cat(self, ev=None):
        try:
            self.cat = CATS[self.cat_nb.index(self.cat_nb.select())][0]
        except (tk.TclError, IndexError):
            self.cat = CAT_ALL
        if self.sf:
            self.set_range_for_cat()
            self.refresh()

    def rnd_slot_labels(self, play):
        t = ["1", "2", "3", "4", "5", "6"] if play else [_T("初1"), _T("初2"), _T("得1"), _T("得2"), _T("得3"), _T("得4")]
        for cb, x in zip(self.rnd_slot_cbs, t):
            cb.configure(text=x)

    def reload(self):
        if self.sf and self.confirm_discard():
            self.open_file(self.sf.path)

    def save(self):
        if not self.sf:
            return
        msg = _T("保存しますか?(ゲームを閉じてから保存してください)\n\n%s") % self.sf.path
        if self.link:
            msg = ((_T("LINKDATA0.BIN の武将の表(約 48KB)だけを書き換えます。前の表は LINKDATA_backup に残します。\n") +
                   _T("ゲームと 357EEditor を閉じてから保存してください。保存しますか?\n\n%s")) % self.sf.path)
        if not messagebox.askyesno(APP_TITLE, msg):
            return
        try:
            bk = self.sf.save()
        except Exception as e:
            messagebox.showerror(APP_TITLE, _T("保存できませんでした:\n%s") % e)
            return
        self.dirty = False
        self.set_status(_T("保存しました。元のファイル: %s") % (bk or _T("(なし)")))
        messagebox.showinfo(APP_TITLE, _T("保存しました。\n元のファイルは次の名前で残しています:\n%s") % (bk or _T("(なし)")))

    def restore_link(self):
        if not self.link:
            return
        init = LINK_BACKUP_DIR if os.path.isdir(LINK_BACKUP_DIR) else HERE
        p = filedialog.askopenfilename(title=_T("戻す表の控えを選ぶ(NPC_table_first.bin = このツールで最初に保存する前)"),
                                       initialdir=init, filetypes=[(_T("表の控え"), "NPC_table_*.bin"), (_T("すべて"), "*.*")])
        if not p:
            return
        if not messagebox.askyesno(APP_TITLE, _T("LINKDATA0.BIN の武将の表を この控えに戻しますか?(ゲームを閉じてから)\n\n%s") % p):
            return
        try:
            self.sf.restore(p)
        except Exception as e:
            messagebox.showerror(APP_TITLE, _T("戻せませんでした:\n%s") % e)
            return
        self.dirty = False
        self.refresh()
        self.set_status(_T("LINKDATA0.BIN の武将の表を戻しました: %s") % p)

    def confirm_discard(self):
        if self.dirty:
            return messagebox.askyesno(APP_TITLE, _T("保存していない変更があります。捨てますか?"))
        return True

    def on_close(self):
        if self.confirm_discard():
            self.root.destroy()

    # --- 一覧
    def row_values(self, o):
        nm = o.name if o.used else _T("(空き)")
        if o.used and mod_issues(o):
            nm = "[mod] " + nm
        if self.play and o.used and not o.appear:
            nm += _T("(出ていない)")
        k = o.kata
        v = [o.no, o.owner, nm,
             "" if k is None else self.names.kata.get(k, _T("型%d") % k),
             "" if o.iki is None else (_T("なし") if o.iki == 0xFF else self.iname(o.iki))]
        v += [self.sname(o.strat(i)) for i in range(6)]
        v += [("" if o.stat(i) is None else o.stat(i)) for i in range(len(STATS))]
        cp = o.child_parent() if o.used else None
        v.append("" if cp is None else ("-" if cp == 0xFFFF else cp))
        v.append("" if o.level is None else o.level)
        return v

    def refresh(self):
        sel = set(self.tree.selection())
        self.tree.delete(*self.tree.get_children())
        if not self.sf:
            return
        q = self.search.get().strip()
        pq = self.par_q.get().strip()
        rows = []
        for o in self.sf.officers:
            if self.numbered and self.cat != CAT_ALL and o.cat != self.cat:
                continue
            if not o.listed and not self.show_empty.get():
                continue
            vals = self.row_values(o)
            if q and not any(q in str(x) for x in vals[1:11]):
                continue
            if pq and str(vals[COLS.index("par")]) != pq:
                continue
            rows.append((o.slot, vals))
        idx = COLS.index(self.sort_col)
        rows.sort(key=lambda r: (isinstance(r[1][idx], str), r[1][idx] if not isinstance(r[1][idx], str) else str(r[1][idx])),
                  reverse=self.sort_rev)
        for slot, vals in rows:
            iid = str(slot)
            self.tree.insert("", "end", iid=iid, values=vals)
        keep = [i for i in sel if self.tree.exists(i)]
        if keep:
            self.tree.selection_set(keep)
        self.update_sel_label()

    def sort_by(self, col):
        if self.sort_col == col:
            self.sort_rev = not self.sort_rev
        else:
            self.sort_col, self.sort_rev = col, False
        self.refresh()

    def selected(self):
        return [self.sf.officers[int(i)] for i in self.tree.selection()] if self.sf else []

    def update_sel_label(self):
        self.sel_lbl.config(text=_T("選んだ武将: %d 人") % len(self.tree.selection()))

    def on_select(self, ev=None):
        self.update_sel_label()
        sel = self.selected()
        if len(sel) == 1:
            o = sel[0]
            if o.has_kata:
                self.cb_kata.set("%02d %s" % (o.kata, self.names.kata.get(o.kata, "")))
            else:
                self.cb_kata.set(KEEP)
            if o.has_iki and o.iki is not None and o.iki != 0xFF:
                self.cb_iki.set("%02d %s" % (o.iki, self.iname(o.iki, "")))
            else:
                self.cb_iki.set(KEEP)
            for i, cb in enumerate(self.cb_strat):
                v = o.strat(i)
                cb.set(_T("-- なし") if v == NO_STRAT else "%02d %s" % (v, self.sname(v)))
            for i, v in enumerate(self.ent_stat):
                x = o.stat(i)
                v.set("" if x is None else str(x))
            cp = o.child_parent()
            self.ent_par.set("" if cp is None else str(cp))
        else:
            self.clear_edit()

    def clear_edit(self):
        self.cb_kata.set(KEEP)
        self.cb_iki.set(KEEP)
        for cb in self.cb_strat:
            cb.set(KEEP)
        for v in self.ent_stat:
            v.set("")
        self.ent_par.set("")

    # --- 変更
    def apply_edit(self):
        sel = self.selected()
        if not sel:
            messagebox.showinfo(APP_TITLE, _T("一覧で武将を選んでください"))
            return
        kata = self.parse_id(self.cb_kata.get())
        iki = self.parse_id(self.cb_iki.get())
        strats = [self.parse_id(cb.get()) for cb in self.cb_strat]
        par = self.ent_par.get().strip()
        if par:
            par = par.split()[0]
        if not par:
            par = None
        elif par.lower() != "x":
            try:
                par = int(par)
                if not 0 <= par <= 0xFFFF:
                    raise ValueError
                if 0xB3 <= par <= 0xD9 and not messagebox.askyesno(
                        APP_TITLE, _T("%d はゲームが特別に扱う番号(兵器・特殊な兵など)です。おかしくなるかもしれません。入れますか?") % par):
                    return
            except ValueError:
                messagebox.showerror(APP_TITLE, _T("キャラ番号は 0〜65535 の数か x で入れてください"))
                return
        else:
            par = "x"
        stats = []
        for (t, _), v in zip(STATS, self.ent_stat):
            s = v.get().strip()
            if not s:
                stats.append(None)
                continue
            try:
                n = int(s)
                if not 1 <= n <= 65535:
                    raise ValueError
            except ValueError:
                messagebox.showerror(APP_TITLE, _T("%s は 1〜65535 の数で入れてください") % t)
                return
            stats.append(n)
        if self.play:
            kata = iki = par = None
            stats[4] = None
        if self.link:
            kata = par = None
            stats = [None] * len(stats)
        empties = [o for o in sel if not o.used]
        if empties and not messagebox.askyesno(
                APP_TITLE, _T("空きの枠が %d 個含まれています。空きの枠も書き換えますか?") % len(empties)):
            sel = [o for o in sel if o.used]
        n = 0
        for o in sel:
            if kata is not None and kata != o.kata:
                o.kata = kata
                if self.kata_std.get():
                    o.apply_kata_standard()
            if iki is not None:
                o.iki = iki
            for i, v in enumerate(strats):
                if v is not None:
                    o.set_strat(i, v)
            if self.play and any(v is not None for v in strats):
                o.sort_strats()
            if par is not None:
                o.set_child_parent(None if par == "x" else par)
            for i, v in enumerate(stats):
                if v is not None:
                    o.set_stat(i, v)
            n += 1
        if n:
            self.dirty = True
        self.refresh()
        self.set_status(_T("%d 人を変えました(まだ保存していません)") % n)

    def randomize(self):
        if not self.sf:
            return
        slots = [i for i, v in enumerate(self.rnd_slots) if v.get()]
        if not slots:
            messagebox.showinfo(APP_TITLE, _T("入れる枠を選んでください"))
            return
        pool = [int(self.pool.get(i).split()[0]) for i in self.pool.curselection()]
        if not pool:
            pool = [x for x in range(STRAT_MAX + 1) if x != 52]   # 52 は効かない秘計
        targets = self.rnd_targets()
        if not targets:
            return
        nodup = self.rnd_nodup.get()
        if nodup and len(pool) < len(slots):
            messagebox.showerror(APP_TITLE, _T("使う秘計の数が、入れる枠の数より少ないです"))
            return
        if not messagebox.askyesno(APP_TITLE, _T("%d 人の秘計(%d 枠)をランダムに入れますか?") % (len(targets), len(slots))):
            return
        for o in targets:
            if nodup:
                keep = {o.strat(i) for i in range(6) if i not in slots}
                cand = [x for x in pool if x not in keep]
                if len(cand) < len(slots):
                    cand = list(pool)
                pick = random.sample(cand, len(slots))
            else:
                pick = [random.choice(pool) for _ in slots]
            for i, v in zip(slots, pick):
                o.set_strat(i, v)
            if self.play:
                o.sort_strats()
        self.dirty = True
        self.refresh()
        self.set_status(_T("%d 人の秘計をランダムに入れました(まだ保存していません)") % len(targets))

    def rnd_targets(self):
        if self.rnd_target.get() == "sel":
            targets = [o for o in self.selected() if o.used]
        elif self.rnd_target.get() == "shown":
            targets = [self.sf.officers[int(i)] for i in self.tree.get_children()]
            targets = [o for o in targets if o.used]
        else:
            try:
                a, b = int(self.rnd_from.get()), int(self.rnd_to.get())
            except ValueError:
                messagebox.showerror(APP_TITLE, _T("No の範囲は数で入れてください"))
                return []
            if a > b:
                a, b = b, a
            targets = [o for o in self.sf.officers if o.used and a <= o.no <= b]
        if not targets:
            messagebox.showinfo(APP_TITLE, _T("対象の武将がいません(選んでいないか、範囲に武将がいません)"))
        return targets

    def iki_pool_ids(self):
        ids = list(IKI_ORDER)
        if self.iki_hidden.get():
            ids += [i for i in range(IKI_MAX + 1) if i not in IKI_ORDER]
        return ids

    def fill_iki_pool(self):
        self.iki_pool.delete(0, "end")
        for i in self.iki_pool_ids():
            self.iki_pool.insert("end", "%02d %s" % (i, self.iname(i)))

    def randomize_iki(self):
        if not self.sf:
            return
        pool = [int(self.iki_pool.get(i).split()[0]) for i in self.iki_pool.curselection()]
        if not pool:
            pool = self.iki_pool_ids()
        targets = self.rnd_targets()
        if not targets:
            return
        if not messagebox.askyesno(APP_TITLE, _T("%d 人の生き様を %d 種類からランダムに入れますか?") % (len(targets), len(pool))):
            return
        for o in targets:
            o.iki = random.choice(pool)
        self.dirty = True
        self.refresh()
        self.set_status(_T("%d 人の生き様をランダムに入れました(まだ保存していません)") % len(targets))

    def randomize_kata(self):
        if not self.sf:
            return
        pool = [int(self.kata_pool.get(i).split()[0]) for i in self.kata_pool.curselection()]
        if not pool:
            pool = list(range(KATA_MAX + 1))
        targets = self.rnd_targets()
        if not targets:
            return
        if not messagebox.askyesno(APP_TITLE, _T("%d 人の能力のタイプを %d 種類からランダムに入れますか?") % (len(targets), len(pool))):
            return
        swapped = 0
        for o in targets:
            o.kata = random.choice(pool)
            if self.kata_rnd_std.get():
                o.apply_kata_standard()
            if self.kata_rnd_dup.get():
                init = {o.strat(0), o.strat(1)}
                for i in range(2, 6):
                    v = o.strat(i)
                    if v in init:
                        used = {o.strat(j) for j in range(6)}
                        cand = [x for x in range(STRAT_MAX + 1) if x not in used and x != 52]   # 52 は効かない秘計
                        if cand:
                            o.set_strat(i, random.choice(cand))
                            swapped += 1
        self.dirty = True
        self.refresh()
        self.set_status(_T("%d 人の能力のタイプをランダムに入れました(重なった得意秘計の入れ替え %d 個。まだ保存していません)")
                        % (len(targets), swapped))

    def randomize_stats(self):
        if not self.sf:
            return
        which = [i for i, v in enumerate(self.rnd_stats) if v.get()]
        if not which:
            messagebox.showinfo(APP_TITLE, _T("入れる能力を選んでください"))
            return
        try:
            a, b = int(self.st_min.get()), int(self.st_max.get())
            if a > b:
                a, b = b, a
            if a < 1 or b > 65535:
                raise ValueError
        except ValueError:
            messagebox.showerror(APP_TITLE, _T("範囲は 1〜65535 の数で入れてください"))
            return
        targets = self.rnd_targets()
        if not targets:
            return
        names = "・".join(STATS[i][0] for i in which)
        if not messagebox.askyesno(APP_TITLE, _T("%d 人の %s を %d〜%d のランダムにしますか?") % (len(targets), names, a, b)):
            return
        each = self.st_each.get()
        for o in targets:
            same = random.randint(a, b)
            for i in which:
                o.set_stat(i, random.randint(a, b) if each else same)
        self.dirty = True
        self.refresh()
        self.set_status(_T("%d 人の能力をランダムに入れました(まだ保存していません)") % len(targets))

    # --- (v1.11) mod で広げた値
    def mod_select(self):
        if not self.sf:
            return
        ids = [str(o.slot) for o in self.sf.officers if o.used and mod_issues(o) and self.tree.exists(str(o.slot))]
        self.tree.selection_set(ids)
        self.update_sel_label()
        self.set_status(_T("[mod] の武将 %d 人を選びました") % len(ids))

    def mod_fix_sel(self):
        sel = [o for o in self.selected() if o.used and mod_issues(o)]
        if not sel:
            messagebox.showinfo(APP_TITLE, _T("選んだ武将に ゲームの範囲の外の値はありません"))
            return
        lines = ["%s: %s" % (o.name, "、".join(mod_issues(o))) for o in sel[:15]]
        if len(sel) > 15:
            lines.append(_T("…ほか %d 人") % (len(sel) - 15))
        if not messagebox.askyesno(APP_TITLE, _T("次の値を ゲームの範囲に戻します(体型は端の段、異性の部品は 同じ番号の自分の性別の部品)。\n\n")
                                   + "\n".join(lines) + _T("\n\nよろしいですか?(この後「保存」で書き込みます)")):
            return
        n = sum(mod_fix(o) for o in sel)
        self.dirty = True
        self.refresh()
        self.set_status(_T("%d 人の %d か所を ゲームの範囲に戻しました。「保存」で書き込みます") % (len(sel), n))

    def mod_delete_sel(self):
        if not self.sf or self.sf.kind != KIND_SYSTEM:
            messagebox.showinfo(APP_TITLE, (_T("消せるのは SystemSave.dat のエディット武将だけです。\n") +
                                _T("シナリオや遊んでいる途中のセーブは「ゲームの範囲に戻す」を使ってください")))
            return
        sel = [o for o in self.selected() if o.used]
        if not sel:
            return
        names = "\n".join(o.name for o in sel[:15]) + (_T("\n…ほか %d 人") % (len(sel) - 15) if len(sel) > 15 else "")
        if not messagebox.askyesno(APP_TITLE, (_T("次の %d 人を SystemSave から消します(空きの枠にします)。\n\n%s\n\n") +
                                   _T("元に戻せません(保存すると .bak_日時 は残ります)。よろしいですか?")) % (len(sel), names), icon="warning"):
            return
        for o in sel:
            self.sf.delete_officer(o)
        self.dirty = True
        self.refresh()
        self.set_status(_T("%d 人を消しました。「保存」で書き込みます") % len(sel))

    def set_status(self, t):
        self.status.config(text=t)


def main():
    root = tk.Tk()
    add_lang_menu(root)
    try:
        root.tk.call("tk", "scaling", 1.3)
    except tk.TclError:
        pass
    App(root)
    root.mainloop()


if __name__ == "__main__":
    main()
