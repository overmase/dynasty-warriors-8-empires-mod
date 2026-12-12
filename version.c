/*
 * version.c  真・三國無双7 Empires(日本語版 Steam、Launch.exe 1.0.5.0)用 mod
 *
 * ゲームのフォルダ(Launch.exe と同じ場所)に version.dll として置くと、ゲームの起動時に読み込まれ、
 * CE で作って実機確認した次の改造を自動で入れる(設定は同じ場所の version.ini)。
 *   1. 横取りパッチ v4          (steal_patch_v4_three_tier.CEA)
 *   2. 随伴の制御 v5            (escort_control_v5.CEA)と 味方の野良雑魚兵の有無
 *   3. 固有武将の表示上限       (unique_model_boost_v5.CEA)
 *   4. 読み込みの表の守り       (load_table_guard_v1.CEA)
 *   5. クラッシュの守り         (crash_guard_v3.CEA)と、DLL版で追加した守り(動きのデータ・範囲外の番号・付け替え先なし など)
 *   6. HPの倍率                 (TypeIDごと、version.ini の [HpScale] 区画。Mode=1 受けるダメージを減らす / Mode=2 最大HPを増やす)
 *   7. 真ん中の帯の縦の位置     (「〜を撃破せよ!」など、version.ini の [Message] BannerY)
 *   8. 会話の窓の縦の位置       (左の顔の絵・名前・セリフ、version.ini の [Message] TalkOffsetX / TalkOffsetY)
 *   9. 地図の切り替えに「非表示」を足す(全体 → 周辺 → 非表示、version.ini の [Map] ToggleHidden)
 *  10. 周辺地図の位置と大きさ   (version.ini の [Map] SurroundX / SurroundY / SurroundSize)
 *  11. 相性のスローの速さ       (敵の攻撃・反撃の演出のスロー、version.ini の [Affinity] SlowSpeed)
 *  12. 反撃の猶予の有無         (相性負けの時の、敵の攻撃の出始めの反撃の猶予、version.ini の [Affinity] CounterWindow)
 *  13. 味方のHPを左端に文字で出す(overlay.c、version.ini の [AllyHP])
 * 割り込みの命令列は hooks.S(CEA と同じ命令。Launch.exe の番地だけを実行時に埋める)。
 *
 * 安全装置:
 *   - Launch.exe の「作成日時の印」(PE の TimeDateStamp = 0x56CEA82C、日本語版 1.0.5.0)が違えば何もしない。
 *   - 書き換える場所ごとに、元の命令のバイト列が CEA の assert と同じかを確かめ、違えばその機能だけ入れない。
 *   - 書き換える間は他のスレッドを止め、書き換える場所を実行中でないことを確かめる。
 *   - 結果は同じフォルダの mod_log.txt に、動いた回数などは mod_status.txt(30秒ごと)に書く。
 *
 * ビルド(MSYS2 の「MINGW32」、またはLinuxの i686-w64-mingw32-gcc):
 *   gcc -O2 -shared -s -static-libgcc -o version.dll version.c overlay.c hooks.S version.def
 * dinput8.dll という名前に変えて置いても動く(その時は本物の dinput8.dll へ中継する)。
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>

#define MOD_VERSION "2026-12-12 (390)"
#define JP_TIMESTAMP 0x56CEA82Cu
#define EN_TIMESTAMP 0x56CE9E3Fu   /* 英語版 Launch.exe(2026-10-26 ユーザー提供の物で確認) */
#define CN_TIMESTAMP 0x56CEAB10u   /* 中国語版(繁体字)Launch.exe(2026-10-26 ユーザー提供の物で確認) */

/* ================================================================
 *  本物の DLL への中継(version.dll / dinput8.dll)
 * ================================================================ */
#define PROXY_LIST(X) \
    X(GetFileVersionInfoA) X(GetFileVersionInfoByHandle) X(GetFileVersionInfoExA) X(GetFileVersionInfoExW) \
    X(GetFileVersionInfoSizeA) X(GetFileVersionInfoSizeExA) X(GetFileVersionInfoSizeExW) X(GetFileVersionInfoSizeW) \
    X(GetFileVersionInfoW) X(VerFindFileA) X(VerFindFileW) X(VerInstallFileA) X(VerInstallFileW) \
    X(VerLanguageNameA) X(VerLanguageNameW) X(VerQueryValueA) X(VerQueryValueW) \
    X(DirectInput8Create) X(DllCanUnloadNow) X(DllGetClassObject) X(DllRegisterServer) X(DllUnregisterServer)

#define DECL_PFN(n) FARPROC pfn_##n;
PROXY_LIST(DECL_PFN)

static HMODULE g_self, g_real;
static char g_dir[MAX_PATH];
static CRITICAL_SECTION g_proxyLock;
static volatile LONG g_proxyResolved;

/* 中継の入口から最初に呼ばれた時に本物を読み込む(DllMain の中では LoadLibrary しない) */
void __cdecl resolve_proxy(void)
{
    if (g_proxyResolved) return;
    EnterCriticalSection(&g_proxyLock);
    if (!g_proxyResolved) {
        char self[MAX_PATH], sys[MAX_PATH], path[MAX_PATH];
        const char *base;
        GetModuleFileNameA(g_self, self, MAX_PATH);
        base = strrchr(self, '\\');
        base = base ? base + 1 : self;
        GetSystemDirectoryA(sys, MAX_PATH);
        snprintf(path, sizeof(path), "%s\\%s", sys, _stricmp(base, "dinput8.dll") == 0 ? "dinput8.dll" : "version.dll");
        g_real = LoadLibraryA(path);
        if (g_real) {
#define RESOLVE(n) pfn_##n = GetProcAddress(g_real, #n);
            PROXY_LIST(RESOLVE)
        }
        InterlockedExchange(&g_proxyResolved, 1);
    }
    LeaveCriticalSection(&g_proxyLock);
}

/* 中継の入口: 本物の関数へそのまま飛ぶ(引数・戻り値・スタックに触らない) */
#define PROXY_STUB(n) \
    "  .globl _proxy_" #n "\n" \
    "_proxy_" #n ":\n" \
    "  cmp dword ptr [_pfn_" #n "],0\n" \
    "  jne 1f\n" \
    "  pushad\n" \
    "  call _resolve_proxy\n" \
    "  popad\n" \
    "1:\n" \
    "  jmp dword ptr [_pfn_" #n "]\n"
__asm__(".intel_syntax noprefix\n .text\n" PROXY_LIST(PROXY_STUB) ".att_syntax\n");

/* ================================================================
 *  hooks.S の記号
 * ================================================================ */
extern DWORD g_base, g_pIsBadReadPtr, g_lref_table[], g_baseUmb;

/* ================================================================
 *  版ごとの場所(日本語版の Launch.exe+X を、今動いている版の Launch.exe+X に変える)
 * ================================================================ */
typedef struct { DWORD jp; int len; int dispAt; int n; BYTE b[16]; } VerOverride;
#include "addr_en.h"
#include "addr_cn.h"

/* (273) rand() は msvcrt ではスレッドごとに種を持ち、ゲームのスレッドでは srand されないので 起動ごとに同じ並びになっていた。
   mod の乱数は全部これ(xorshift、最初に時刻で種を入れる)を使う。0〜0x7FFF */
static volatile unsigned mrRnd;
static int mod_rand(void)
{
    unsigned x = mrRnd;
    if (!x) { LARGE_INTEGER q; QueryPerformanceCounter(&q); x = (unsigned)q.LowPart ^ GetTickCount() ^ GetCurrentProcessId() * 2654435761u ^ 0x9E3779B9u; if (!x) x = 1; }
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    mrRnd = x;
    return (int)((x >> 8) & 0x7FFF);
}
static int g_ver;               /* 0 = 日本語版、1 = 英語版、2 = 中国語版 */
#define DLC_SH ((DWORD)(g_ver == 2 ? 0xA8 : 0))   /* (373) LINKDATA の DLC の番号(0x76E7〜)は 中国語版だけ 0xA8 後ろ(0x778F〜、0x116F9 → 0x117A1 など)。それより前の番号は同じ */
static const char *g_verName = "日本語版";
static DWORD g_ghidraBase = 0x7C0000;
static void mod_log(const char *fmt, ...);
static DWORD A(DWORD jp)
{
    const DWORD (*map)[2] = g_ver == 1 ? g_enMap : g_cnMap;
    int lo = 0, hi = (int)((g_ver == 1 ? sizeof(g_enMap) : sizeof(g_cnMap)) / sizeof(g_enMap[0])) - 1;
    if (g_ver == 0) return jp;
    while (lo <= hi) {
        int m = (lo + hi) / 2;
        if (map[m][0] == jp) return map[m][1];
        if (map[m][0] < jp) lo = m + 1; else hi = m - 1;
    }
    mod_log("[作りの間違い] %s の場所の表に Launch.exe+%06lX が有りません。", g_verName, jp);
    return 0;
}
/* overlay.c から使う */
DWORD mod_addr(DWORD jp) { return A(jp); }
int mod_lang(void) { return g_ver; }
static int detect_version(DWORD ts)
{
    if (ts == JP_TIMESTAMP) { g_ver = 0; g_verName = "日本語版"; g_ghidraBase = 0x7C0000; return 1; }
    if (ts == EN_TIMESTAMP) { g_ver = 1; g_verName = "英語版"; g_ghidraBase = 0xF80000; return 1; }
    if (ts == CN_TIMESTAMP) { g_ver = 2; g_verName = "中国語版"; g_ghidraBase = 0x400000; return 1; }
    return 0;
}
static const VerOverride *ver_override(DWORD jp)
{
    size_t i;
    if (g_ver == 1) { for (i = 0; i < sizeof(g_enOv) / sizeof(g_enOv[0]); i++) if (g_enOv[i].jp == jp) return &g_enOv[i]; }
    if (g_ver == 2) { for (i = 0; i < sizeof(g_cnOv) / sizeof(g_cnOv[0]); i++) if (g_cnOv[i].jp && g_cnOv[i].jp == jp) return &g_cnOv[i]; }
    return NULL;
}
extern DWORD R_steal, R_ecReg, R_ecMember, R_ecBudgetSkip, R_ecBudgetMember, R_umb, R_ltWait, R_cgDiv, R_cgDraw, R_cgPart, R_cgFx;
extern char hk_steal[], hk_ecReg[], hk_ecMember[], hk_ecBudgetSkip[], hk_ecBudgetMember[], hk_umb[], hk_ltWait[], hk_ltFull[],
            hk_cgDiv[], hk_cgDraw[], hk_cgPart[], hk_cgFx[], hk_cgBadId[], hk_cgCharRec[],
            hk_cgRedir1[], hk_cgRedir2[], hk_cgRedir3[], hk_cgRow[], hk_hpScale[], hk_hpDmg[], hk_mapToggle[], hk_slowCap[], hk_cgNullPart[], hk_stCd[], hk_stWaitIn[], hk_stWaitOut[], hk_stArmy[], hk_stPoint[];
/* 設定 */
extern DWORD R_bgS0, R_bgS1, R_bgS2; extern char hk_bgS0[], hk_bgS1[], hk_bgS2[];
extern DWORD R_sbA0, R_sbAA, R_lsThr, R_bgPlay, R_bgName, R_lsIv1, R_lsIv2, R_lsPick; extern char hk_sbA0[], hk_sbAA[], hk_lsThr[], hk_bgPlay[], hk_bgName[], hk_lsIv1[], hk_lsIv2[], hk_lsPick[];
extern DWORD stThreshold, pbToA, pbToB, pbToN, ltMinFree, ltExtCap; extern char hk_ltReg[], hk_ltUnreg[];
extern BYTE ecMasterEnabled, ecAllyEscortEnabled, ecEnemyEscortEnabled, ecRewriteEnabled,
            ecBaseRewriteEnabled, ecRoamRewriteEnabled, ecMemberRewriteEnabled, ecBudgetFilterEnabled;
extern DWORD ecRewriteListCount, ecRewriteList[8], ecBaseRewriteListCount, ecBaseRewriteList[64],
             ecRoamRewriteListCount, ecRoamRewriteList[64], ecEnemyLinkedPercent;
/* 記録 */
extern DWORD hookHitCount, fullCount, allyFullCount, stealSuccessCount, stealFailCount;
extern char cg_motionExitA[], cg_motionExitB[], cg_boneExitA[], cg_boneExitB[];
extern DWORD cgRowSkipCount, R_cgRow, cgNullPartCount, R_cgNullPart;
extern DWORD R_baseCap, baseCapCount[2], baseCapOrig[2], baseCapNew[2];
extern float baseCapMul[2];
extern BYTE hk_baseCap[], hk_aiPF1[], hk_aiPF2[], hk_aiLv[], hk_aiNear[];
extern DWORD R_aiNear, aiNearHit, aiNearMiss, R_aiDiffRd, aiOffDiffOn, aiOffDiffVal;
extern BYTE hk_aiDiffRd[], hk_aiW1[], hk_aiW2[], hk_mainCamp[];
extern DWORD R_mainCamp, R_affHit, affHitCount;
extern BYTE hk_affHit[];
extern void mc_setOrderBase(DWORD grp, DWORD order, DWORD base), mc_setOrderUnit(DWORD grp, DWORD order, DWORD unit), mc_clearOrder(DWORD grp);
extern DWORD R_aiW1, R_aiW2, aiWeight, aiWCount, aiWLastOrig, aiWLastNew;
extern float aiNearRange;
static int tgPadBit = 28;   /* (250) */
static int tgBtn, tgSw;   /* (286) */
static DWORD swLast88[150], swPrev88[150];   /* (256) */
static void mh_add(DWORD (*h)[2], DWORD v);
extern DWORD near_stuckMs, aiNearBan, near_player, aiNearEsc, aiNearEscHit; extern float escNearR; extern int ekForceOn;
extern BYTE hk_rank1[], hk_rank2[], hk_rank3[], hk_mcNoTgt[];
extern DWORD R_mcNoTgt, mcNoTgtCount;
extern BYTE hk_abGate1[], hk_abGate2[], hk_abPad[], hk_abStick[], hk_abMove[], hk_abAiStick[], hk_abAiBtn[];
extern DWORD R_abAiStick, R_abAiBtn, abAiStickCount, abAiMoveCount, abAiBtnCount, R_abRaw, abRawCount;
extern BYTE hk_abRaw[], hk_abGrp[];
extern DWORD abGrpIdx, abGrpCount, R_abGrp;
extern BYTE hk_abMem[], hk_abGpos[];
extern DWORD abDetourOn, abExtraLo, abMaskLo, abMaskHi; extern float abDetourAdd;
extern BYTE hk_abNoInst[]; extern DWORD R_abNoInst, abNoInstCount;
static int sdOn; static DWORD sdClear[2], sdNear;   /* (262) [AITarget] SkipDeadTarget */
extern DWORD camObj, camHits, R_camObj; extern BYTE hk_camObj[];   /* (262) */
extern DWORD R_mp; extern BYTE hk_mp[];   /* (274) */
extern DWORD R_swIs, R_swFull; extern BYTE hk_swIs[], hk_swFull[]; static int famOn;   /* (304) */
extern DWORD R_swCmd, J_swCmd, P_swClean, R_evNew, R_evAct; extern BYTE hk_swCmd[], hk_evNew[], hk_evAct[];   /* (305) */
extern DWORD R_famMove; extern BYTE hk_famMove[]; extern void __cdecl fam_join(DWORD id, DWORD force);   /* (306) */
extern DWORD R_svLoad, R_svSave, R_famReset; extern BYTE hk_svLoad[], hk_svSave[], hk_famReset[];   /* (307) */
extern DWORD R_nameMark; extern BYTE hk_nameMark[]; static void fam_markConfig(void);   /* (308) */
extern DWORD R_mapId; extern BYTE hk_mapId[]; static short mapRemap[0xB4]; static int mapRemapN;   /* (314) */
static BYTE mapPort[0xB4]; static int mapPortN, mapPortFb;   /* (315) */
static BYTE mapLoose[0xB4]; static int mapLooseN;   /* (323) [FreeMode] MapLoose: DLC のマップの 拠点の表・道・小地図だけ ばらのファイルで差し替える */
static int navDumpOn;   /* (319) */
static int mePosKey, meShow;   /* (321) [MapEdit] PosKey / ShowPos */
static int hudKey; static void hud_scanTick(void); void overlay_drawProbeArm(void);   /* (381) [Debug] HudScanKey */
extern DWORD R_mpP0, R_mpP1, R_mpP2, R_mpP3, R_mpP4, P_mpP1, P_mpP2, P_mpP3, P_mpP4;   /* (316) */
extern BYTE hk_mpP0[], hk_mpP1[], hk_mpP2[], hk_mpP3[], hk_mpP4[];
extern DWORD R_mpBase, L_mpBaseGo; extern BYTE hk_mpBase[];   /* (317) */
extern DWORD R_mpNav, L_mpNavGo, R_mpGate, L_mpGateGo; extern BYTE hk_mpNav[], hk_mpGate[];   /* (318) */
extern DWORD R_mpMini, L_mpMiniGo, L_mpMiniJg; extern BYTE hk_mpMini[];   /* (323) */
extern DWORD R_navFine; extern BYTE hk_navFine[];   /* (324) */
extern DWORD R_mpNav2, L_mpNav2Go, mpMiniTex; extern BYTE hk_mpNav2[];   /* (326) */
extern DWORD R_mapObj, L_mapObjNo, mapObjLimit; extern BYTE hk_mapObj[];   /* (328) */
extern DWORD R_stgA, R_stgB, stgFrom; extern BYTE hk_stgA[], hk_stgB[];   /* (331) */
extern DWORD R_vsA, R_vsB; extern BYTE hk_vsA[], hk_vsB[];   /* (334) */
extern DWORD R_fsRowName, L_fsRowGo; extern BYTE hk_fsRowName[];   /* (336) */
extern DWORD R_fsRowName2, L_fsRow2Go; extern BYTE hk_fsRowName2[];   /* (337) */
extern DWORD R_bgmTest, R_bgmDlc; extern BYTE hk_bgmTest[], hk_bgmDlc[];   /* (338) */
static int bgmUnlock, bgmUnlockDlc; static DWORD bgmHit; static BYTE bgmLogged[0x352 / 8 + 1];
extern DWORD R_bgmApply, P_bgmIdx; extern BYTE hk_bgmApply[];   /* (339) */
extern DWORD R_bgmRes, L_bgmRes; extern BYTE hk_bgmRes[];   /* (340) */
static short bgmSet[0x352][4]; static BYTE bgmCustom[0x352]; static int bgmSetN;   /* (340) [BgmTable] 曲=ファイル,分類,戦場,番号 */
static DWORD bgmResHit;
static DWORD rdw(DWORD a);
/* (338) [Sound] UnlockBgm / UnlockBgmDlc: 曲の表 [9C3DA8]+0x3C+曲×8 の +4(word)が -1 でない(データが有る)曲を 聞いた・持っている扱いにする。
   DLC の曲 = 150〜399・450〜599・700〜849(+32C640 で DLC を持っているか見る)、それ以外は 聞いた印 [9C3BA0]+0x893C */
int __cdecl bgm_force(DWORD id)
{
    DWORD t; int dlc;
    if (id >= 0x352) return 0;
    if (bgmCustom[id] == 1) return 1;   /* (339) [BgmTable] で足した曲はいつも使える */
    if (bgmCustom[id] == 2) return 0;   /* (339) 消した曲 */
    dlc = (id >= 0x96 && id <= 0x18F) || (id >= 0x1C2 && id <= 0x257) || (id >= 0x2BC && id <= 0x351);
    if (dlc ? !bgmUnlockDlc : !bgmUnlock) return 0;
    t = rdw(g_base + A(0x9C3DA8));
    if (!t || IsBadReadPtr((void *)(t + 0x3C + id * 8), 8) || *(volatile WORD *)(t + 0x3C + id * 8 + 4) == 0xFFFF) return 0;
    bgmHit++;
    if (!(bgmLogged[id >> 3] & (1 << (id & 7)))) { bgmLogged[id >> 3] |= (BYTE)(1 << (id & 7)); mod_log("[BGM の解禁] (338) 曲 %lu%s", id, dlc ? "(DLC の番号)" : ""); }
    return 1;
}
/* (340) DLC の番号の曲(150〜399・450〜599・700〜849)は ゲームが DLC のファイルを読むので、解禁した曲で RES\B00ddd.bin(ddd = ファイルの番号)が有れば RES を読む */
int __cdecl bgm_res(DWORD id, DWORD file)
{
    static BYTE known[1000];   /* 0 = まだ、1 = 有る、2 = 無い */
    char path[MAX_PATH];
    int dlc = (id >= 150 && id <= 399) || (id >= 450 && id <= 599) || (id >= 700 && id <= 849);
    if (!dlc || id >= 0x352 || file >= 1000) return 0;
    if (!(bgmCustom[id] == 1 || bgmUnlockDlc)) return 0;
    if (!known[file]) {
        snprintf(path, sizeof(path), "%s\\RES\\B00%03lu.bin", g_dir, file);
        known[file] = GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES ? 1 : 2;
        mod_log("[BGM] (340) 曲 %lu のファイル %s: %s", id, path, known[file] == 1 ? "有る → RES から読む" : "無い(DLC のまま)");
    }
    if (known[file] != 1) return 0;
    bgmResHit++;
    return 1;
}
static void bgm_load(void);
void __cdecl bgm_apply(DWORD mgr);
extern DWORD vsChg; DWORD virtStage;   /* (334) 仮の枠で遊んでいる本当の戦場(150〜169)、0 = 無し */
static DWORD mapObjSkip;
void __cdecl map_obj_skip(DWORD used) { mapObjSkip++; if (mapObjSkip == 1 || mapObjSkip % 100 == 0) mod_log("[マップの移植] (328) マップの物の枠がいっぱいなので 飛ばした %lu 個(枠 %lu / 上限 %lu)", mapObjSkip, used, mapObjLimit); }
extern DWORD R_linkProbe, R_linkProbe2; extern BYTE hk_linkProbe[], hk_linkProbe2[]; static int lpOn; static void lp_flush(void); static CRITICAL_SECTION lpCs; static int lpCsInit; static DWORD lpTick;   /* (311) */
extern DWORD R_gateSw, R_gateSp; extern BYTE hk_gateSw[], hk_gateSp[]; static int famMax[2] = {-1, -1}; static int fam_force(DWORD id); static int fam_kindOf(DWORD id);   /* (309) */
extern DWORD R_mcmPre; extern BYTE hk_mcmPre[];   /* (282) */
extern DWORD R_camRot; extern BYTE hk_camRot[];   /* (275) */
extern DWORD R_lcY, R_lcP; extern BYTE hk_lcY[], hk_lcP[];   /* (279) */
extern DWORD R_bo1, R_bo2; extern BYTE hk_bo1[], hk_bo2[]; static int boOn; static int gwResetKey = 0x76;   /* (264) [Debug] BaseOwnerProbe */
extern DWORD R_brA, R_brB, brN[2], brCnt[2], camCtl, R_camCtl; extern BYTE hk_brA[], hk_brB[], hk_camCtl[];   /* (266) */
extern DWORD R_camCol1, R_camCol2, camColOff, camColCall, camColHit, R_camGnd, camGndOff, camGndCnt; extern BYTE hk_camGnd[];   /* (268) */
extern DWORD R_camLos, camLosCall, camLosHit; extern BYTE hk_camLos[];   /* (269) */
extern DWORD L_6DB480; extern DWORD R_saSeen, R_saUsed, saSeen[0x80], saUsed[0x80]; extern BYTE hk_saSeen[], hk_saUsed[]; static int saProbe;   /* (271) */
extern BYTE hk_stSelf[], stSelfEx[0x70]; extern DWORD R_stSelf, L_794BDF, stSelfCnt; static int stSelfOn;   /* (387) */
extern DWORD R_sm, smTab[0x70], smCnt, R_txt, txtObj, txtHit; extern BYTE hk_sm[], hk_txt[]; static int smOn, txtN; static void load_text(void);   /* (270) */ extern BYTE hk_camCol1[], hk_camCol2[]; static int camColCfg = 1;   /* (265) [Camera] WallCollision */
static int afOnCfg; static float afRange; static DWORD afCoolMs, afCoolMs2; static int afAiOn[2]; static DWORD afAiCoolMs, afAiCoolMs2, afAiDelay[2];   /* (360) 間隔の範囲・押すまでの遅れ */   /* (261) [0] 味方 / [1] 敵 */
extern DWORD abSwLo, L_6E7890, L_7072B0; extern int __cdecl call_eax1(DWORD fn, DWORD eax); extern int __cdecl call_esi1(DWORD fn, DWORD esi, DWORD arg);   /* (260) */
extern BYTE hk_abStrat[], hk_abStratInst[]; extern DWORD R_abStrat, R_abStratInst, abStratOn, abInstOff, abPlF, abStratCnt, abInstSkip;   /* (258) */
extern BYTE hk_execGate[], hk_execRoll[]; extern DWORD R_execGate, R_execRoll, execCount, execHits, execLast, execGateOff, L_9D0D5C; extern int execPct;
extern BYTE hk_deathThr[], hk_deathRoll[]; extern DWORD R_deathThr, R_deathRoll, deathRolls, deathHits, deathLast, deathRolls2, deathHits2, deathSpared; extern int deathThr, deathChance;
extern BYTE hk_rsAll[], hk_rsGold[], hk_rsTroop[], hk_rsSupply[], hk_income[]; extern DWORD R_rsAll, R_rsGold, R_rsTroop, R_rsSupply, R_income;
extern BYTE hk_expBattle[], hk_expRequest[], hk_expOtherB[], hk_expOtherA[], hk_expCalc[], hk_growMonth[], hk_armyProbe[], hk_freePool[], hk_fsCommit[], hk_fsCommit2[]; extern DWORD R_fsCommit2, R_expBattle, R_expRequest, R_expOtherB, R_expOtherA, R_expCalc, R_growMonth, R_armyProbe, R_freePool, R_fsCommit, fsCommitCnt; extern LONG fsStageV, fsMap[24]; extern BYTE hk_landSel[], fsExtra[180], hk_landName[]; extern DWORD R_landSel, fsExtraCnt, R_landName; extern BYTE hk_fatigue[], hk_situ[], hk_situB[], hk_fatTier[], hk_escSize[], hk_agA[], hk_agB[], hk_agC[]; extern DWORD R_fatigue, R_situ, R_situB, R_fatTier, R_escSize, R_agA, R_agB, R_agC; static int agPct[3], demoSec; static double escMul[3] = {1, 1, 1}; static int escLimit = 80; static double situR[2]; extern LONG fatFix; extern float fatMul; static int dpOn, rsOn = 1, pdOn, dtOn, tsOn, ftOn; static DWORD g_imageSize; extern BYTE hk_atkProbe[]; extern DWORD R_atkProbe; static int apOn; static double acW = 1.0, acH = 1.0; extern BYTE hk_cqStage1[], hk_cqStage2[]; extern DWORD R_cqStage1, R_cqStage2; static LONG cqMap[24]; static int cqMapN, bpOn, cqPct[24]; static DWORD cqKey[24], cqDec[24], cqRoll[24][2]; static int rgPct[8], rgRange = 600, rgMs = 700, rgOn; extern BYTE hk_tbProbe[]; extern DWORD R_tbProbe; static int tbOn; static DWORD tbLog[16][4], tbN; DWORD beT[3][21]; static int beOn[3]; double beHpCap = 1000.0; static int dlMode; static int bqOn, bqRange = 2000; static int rfPct[2], rfComboMs = 2500, rfComboRange = 300; static int ukFaceMs = 1000, aeGapMs = 2000, ukFaceMsPl; static int lcAirH = 150; static int lcOn, lcMin = 200, mpOn, ssmOn, gxMs[2], gxBreakMs = 1500; static double lcSpeed = 0.15, lcUp = 0.7; static double turnMul = 1.0; double turnK[3] = {0.008726646192371845, 0.1745329201221466, 0.0872664600610733}; static int ukFace, aeMs, aeMusou = 1, aePlayer; static int gmSide, gmBack, gmMs = 1500; static int usJumpIv = 300, usFwdMs, msKeep, hzMs, hzRange = 600, hzGuard, hzHits, hzRetreatMs; static int usAtk, ciMs = 0, ciRange = 400, ciPct[5], ghMs[2], mcReach = 1; static int wpnOn, wpnTier = 3; static void wpn_build(void); static int fatPct[5] = {-1, -1, -1, -1, -1}; extern DWORD fatCnt; static int gwMode;
static char fsName[180][64];   /* (180) 足したマップの名前(ゲームの文字の形) */
const char *__cdecl stage_name(int st, const char *def) { return (st >= 0 && st < 180 && fsExtra[st] && fsName[st][0]) ? fsName[st] : def; }
/* (327) マップの名前 +5ADB60(eax = マップ、140〜179 は DLC の名前の表)の入口。足した戦場(ExtraStages)で名前が有れば その名前、無ければ 0 */
DWORD dlcNameCnt;
extern DWORD virtStage, stgFrom; DWORD virtName;   /* (335) 仮の枠の名前: 確定で立て、戦場を出たら消す */
const char *__cdecl stage_name_dlc(int st) { if (virtName && virtStage && (DWORD)st == stgFrom && fsExtra[virtStage] && fsName[virtStage][0]) { dlcNameCnt++; return fsName[virtStage]; }
    if (st >= 140 && st < 180 && fsExtra[st] && fsName[st][0]) { dlcNameCnt++; return fsName[st]; } return 0; }
/* (343) [FreeMode] RandomStage: フリーモードのランダム設定(Shift)で選ぶ戦場。0 = ゲーム本来(0〜23)、1 = 全部、2 = ゲームのマップだけ(0〜23・28・29・140〜142)、3 = 足したマップだけ(143 以上) */
extern DWORD R_frStage; extern BYTE hk_frStage[];
static int fsRandMode; static DWORD fsRandCnt;
DWORD __cdecl free_rand_stage(DWORD orig)
{
    typedef char (__cdecl *LandSel)(int, int);
    LandSel ls = (LandSel)(g_base + A(0x7A3110));
    int c[200], n = 0, i, r;
    if (fsRandMode <= 0 || fsRandMode > 3) return orig;
    if (fsRandMode == 1 || fsRandMode == 2) {
        for (i = 0; i < 24; i++) c[n++] = i;
        if (fsExtra[28]) c[n++] = 28;
        if (fsExtra[29]) c[n++] = 29;
        for (i = 140; i <= 142; i++) if (fsExtra[i] || ls(i, 0)) c[n++] = i;
    }
    if (fsRandMode == 1 || fsRandMode == 3) for (i = 143; i < 180; i++) if (fsExtra[i] == 1) c[n++] = i;
    if (!n) return orig;
    r = c[mod_rand() % n];
    fsRandCnt++;
    mod_log("[フリーモード] (343) ランダムの戦場 %d(候補 %d、%s)", r, n, fsRandMode == 1 ? "全部" : fsRandMode == 2 ? "ゲームのマップ" : "足したマップ");
    return (DWORD)r;
}
/* (337) 設定の画面の「戦場」の名前: 140〜179 は上と同じ、それ以外(28・29 など)も 足した戦場で名前が有れば その名前 */
const char *__cdecl stage_name_any(int st) { if (st >= 140 && st < 180) return stage_name_dlc(st); return (st >= 0 && st < 180 && fsExtra[st] && fsName[st][0]) ? fsName[st] : 0; }
extern BYTE hk_dlcName[]; extern DWORD R_dlcName;
BYTE usOn;   /* (91) hooks.S の hk_abAiStick が見る(OfficerUnstuck) */
static void exp_tables(void);
static void cmd_tables(void);
static void cp_apply(void);
static void as_tick(void);
extern BYTE hk_qsKey[]; extern DWORD R_qsKey, L_12E0, qsPending, qsFrames, qsFired, qsWait;
extern BYTE hk_buffMod[]; extern DWORD R_buffMod;   /* (126) */
extern BYTE hk_dropMode[]; extern DWORD R_dropMode, dropConq, dropConqCnt;   /* (130) */
extern BYTE hk_aff1[], hk_aff2[], hk_aff3[], hk_aff4[]; extern DWORD R_aff1, R_aff2, R_aff3, R_aff4;   /* (134) 武器の適正の補正 */
extern BYTE hk_ukEntry[], hk_ukItem[]; extern DWORD R_ukEntry, R_ukItem;   /* (134) 定風珠の調べ */
extern BYTE hk_condEval[]; extern DWORD R_condEval;   /* (136) 動きの条件の評価 +667B80 の調べ */
static void load_item_params(void);
extern BYTE hk_tgCur[], hk_tgMax[]; extern DWORD R_tgCur, R_tgMax; extern DWORD tgOffCur, tgOffMax;   /* (145) 敵の武将の HP ゲージに HP の倍率(受けるダメージを減らす)を足す */
extern BYTE hk_hpMax[], hk_hpCur[]; extern DWORD R_hpMax, R_hpCur; extern float hpScale;   /* (139) 自分の HP ゲージの長さ */
extern BYTE hk_dropPct[], hk_wdropPct[], hk_dropMem[], hk_wboxA[], hk_wboxB[]; extern DWORD R_wboxA, R_wboxB, wbSeed, wbCnt, wbHit; extern BYTE hk_wboxOff[]; extern DWORD R_wboxOff, wbLog[48];   /* (132)(133) */
 extern DWORD R_dropPct, R_wdropPct, R_dropMem, dropMembers; extern int dropPct, wdropPct;   /* (131) */
extern BYTE hk_softReset[]; extern DWORD R_softReset, R_softResetSkip, srBlock, srCount;   /* (118) */
/* (112) 争覇の決まった値の表 [9D0D5C] の書き換え([ConquestParam] Pxxx と AllianceMonths) */
#define CP_MAX 64
static struct { int off, val, orig, seen; } cp_tab[CP_MAX];
static int cp_n, cp_amLo, cp_amHi, cp_amIdx = -1;
static DWORD cp_amTick, cp_amSeed = 0x6D2B79F5;
static DWORD cp_ptr, cp_writes;
static DWORD rs_own(int *country);
static BYTE xp_hooked[0x837];          /* (165) 倍率を掛けた武将の印(調べ用) */
static double lsMargin = 1000; static float lsNear = -1; static int dpProbe;   /* (356) */
static int mpProbe; static DWORD mpLo, mpHi;   /* (360) */
static int mbMode, mbMot[8], mbN; static DWORD mbCnt[2];   /* (363) mbMot = 止める条件の番号(103 空中無双 / 104 無双2) */   /* (362) [Mod] MusouOnly1: 無双2・空中無双の行を偽にする(1 = 全員、2 = AI だけ、3 = プレイヤーだけ) */
static int lsAfter = -1; static DWORD lsGame, lsLogged, lsCalls[2]; static DWORD lsPickN; int lsIv = -1; DWORD lsGameIvOut; int lsProbe; static float lsBaseMul[2] = {-1, -1}; static DWORD lsBaseCnt[2]; static int lsSitIgn[2]; static DWORD lsSitCnt[2][2];   /* (363) LargeStratagemIntervalSec */   /* (362) [AI] LargeStratagemAfterSec */
void ls_diagStatus(FILE *f);
extern BYTE hk_lsBase[]; extern DWORD R_lsBase;   /* (378) */
extern BYTE hk_lsSit[]; extern DWORD R_lsSit, L_6CEF30;   /* (380) */
extern BYTE hk_wdMode[]; extern DWORD R_wdMode, L_596D20, wdConq, wdConqCnt;   /* (376) */
static DWORD ukAddAct[16], ukAddMs[16], ukAddN;   /* (388) */
static float faceMinD = 150.0f; static DWORD faceNear;   /* (390) [Target] FaceMinDistance */
extern BYTE hk_wdUni[], hk_rankDef[]; extern DWORD R_wdUni, L_2DA150, L_71BDDD, L_71BF3D, wdUniPct, wdUniRoll[2], R_rankDef, rankRaw, rankDefCnt;   /* (386) */
extern BYTE hk_itProbe[], hk_obProbe[]; extern DWORD R_itProbe, R_obProbe; static int itProbe;   /* (375) */
static short sbSong[180]; static int sbOn, bgProbe; static DWORD sbgCnt, bgLogN, bnLogN;   /* (363) sbCnt は 戦況 と同じ名前で 数が混ざっていた */   /* (362) [StageRule] Bgm番号 = 曲 */
static int roamProbe; static DWORD roamLogN; static double roamSec; static BYTE roamAct[256];   /* (361) [Debug] RoamProbe */
static float dkMul[3] = {1, 1, 1}; static int dkOn; static DWORD dkCnt[3];   /* (358) 武将が AI の武将から受けるダメージの倍率: 0 無双 / 1 汎用 / 2 エディット */
static void lv_set(DWORD rec, DWORD lv0); extern DWORD __cdecl call_ecx1(DWORD fn, DWORD ecx, DWORD arg); static void rn_config(void); static void sr_config(void); static void raid_config(void), raid_pre(void), raid_tick(void), raid_status(FILE *f); int raid_block(DWORD t), raid_held(DWORD t); static int raidOn; extern BYTE hk_raidStage[]; extern DWORD R_raidStage; const char *raid_txt(DWORD obj, DWORD grp, DWORD id); int raid_txtWin(void), raid_noFill(void); static int raidTxtN, raidList, raidNoZako; static DWORD raidTxtId[8]; static int raidSlot; extern BYTE hk_rnRel[]; extern DWORD R_rnRel;   /* (291) */
static int wx_in_battle(void);
extern BYTE hk_terDmg[], hk_sortieAtk[], hk_invDmg[], hk_sortieB[], hk_sortieC[], hk_sortieD[]; extern DWORD R_invDmg, R_terDmg, R_sortieAtk, R_sortieB, R_sortieC, R_sortieD, L_381FA0;
extern BYTE hk_invChance[]; extern DWORD R_invChance, invLast, invNew, invCount, invMulOn; extern int invAbs; extern float invMul;
extern BYTE hk_cmdExec[], hk_cmdOk1[], hk_cmdOk2[], hk_dipCost[], hk_dipOk[], hk_cmdRoll[]; extern DWORD R_cmdRoll, cmdRolls, cmdRollSet, cmdRollLastIdx, cmdRollLastOrig, R_cmdExec, R_cmdOk1, R_cmdOk2, R_dipCost, R_dipOk, cmdSeq, cmdRing[128]; extern int cmdForce; extern signed char cmdRate[100];
static int cmdCost[100][3];          /* (102) [CommandCost] 番号=物資,兵力,金(-1 = そのまま) */
static BYTE cmdCostSet[100], cmdCostOn, cmdRateOn;
static DWORD cmd_tabPtr, cmd_logged, cmd_writes, cmd_typeFix;
static int cmd_orig[100][4];         /* 表を見つけた時の コスト 3 つと コストの種類(+0x6C) */
static void rs_caps(void);
static void rw_tables(void);
extern BYTE hk_abDA[], hk_hit[], hk_esE4[];
extern DWORD R_esE4, R_aiUnit, R_diff30, R_diff34;
extern BYTE hk_aiUnit[], hk_diff30[], hk_diff34[], hk_offMove[];
extern DWORD R_offMove; extern float omMul;
extern DWORD hitCur, R_hit; extern float atkMul;
extern DWORD abDACount, R_abDA, L_6FCE70, L_6F1580, L_6DB290, L_5EF7A0;
extern int __cdecl ab_callR(DWORD fn, DWORD kind, DWORD v, DWORD v2);
extern DWORD abMemIdx, abMemCount, abGposCount, R_abMem, R_abGpos;
extern DWORD abPending, abMoveCount, R_abMove, abInput, abBlock, R_abGate1, R_abGate2, R_abPad, R_abStick, abOn, abUnit, abActor, abGateCount, abPadSkip;
extern DWORD R_rank1, R_rank2, R_rank3, rankMin, rankCount;
DWORD rankLo, rankHi, rankRolls;
extern DWORD R_aiLv, aiLvOrig[2], aiLvNew[2], aiLvCount[2];
extern LONG aiLvAdd[2], aiLvMin[2];
extern DWORD R_aiPF1, R_aiPF2, aiPfChance, aiPfSeed, aiPfSkip, aiPfKeep;
extern DWORD R_stCd, stPtrBase, stPlayerCount, stEnemyCount, stLastSec, stAllyCount, R_stWaitIn, stwCount;
extern float stPlayerScale, stEnemyScale, stAllyScale, stAllyWaitScale, stEnemyWaitScale, stAllyArmyScale, stEnemyArmyScale;
extern float stTypeCdMul[0x70];
extern DWORD R_stArmy, stArmyCount, stArmyLast, R_stPoint, stAllyPointGain, stEnemyPointGain;
extern DWORD R_mapToggle, mapModeCount, mapToggleCount, mapLastMode;
extern DWORD R_slowCap, slowCapCount;
extern float slowMin, slowLastV;
extern float hpScaleTable[256], hpDmgTable[256];
extern float msgBandY, msgBandY2, msgFxY, msgFxY2;
extern double msgTalkY1, msgTalkY2;
extern float msgTalkX, msgFrameY1, msgFrameY2;
extern double msgFrameX;
extern BYTE hpBodyOnly;
extern DWORD hpScaledCount, hpLastTypeId, R_hpScale, hpDmgCount, hpDmgLastTypeId, R_hpDmg;
extern DWORD cgRedirSkipCount, cgRedirLastWhere, R_cgRedir1, R_cgRedir2, R_cgRedir3;
extern DWORD cgIdSkipCount, cgIdLastId, cgIdLastCaller, cgRecSkipCount, cgRecLastId, R_cgCharRec;
extern DWORD pbCount, ltLastFree, ltRejectCount, ltFullCount, cgSkipCount, cgDrawSkipCount, cgDrawBadPtr, cgDrawBadWho, cgFxSkipCount;
extern DWORD ecHookFireCount, ecBlockedCount, ecLinkedBlockedCount, ecRewrittenCount, ecMemberRewrittenCount,
             ecBudgetSkipCount, ecBudgetMemberClearedCount, ecBaseRewrittenCount, ecRoamRewrittenCount;

/* ================================================================
 *  記録ファイル
 * ================================================================ */
static void mod_log(const char *fmt, ...)
{
    char path[MAX_PATH], buf[1024];
    SYSTEMTIME t;
    va_list ap;
    FILE *f;
    snprintf(path, sizeof(path), "%s\\mod_log.txt", g_dir);
    f = fopen(path, "ab");
    if (!f) return;
    GetLocalTime(&t);
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    fprintf(f, "%04d-%02d-%02d %02d:%02d:%02d  %s\r\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, buf);
    fclose(f);
}

/* overlay.c から使う */
void ov_log(const char *fmt, ...)
{
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    mod_log("%s", buf);
}
int overlay_install(const char *ini);
long overlay_aniso_count(void), overlay_aniso_gamemax(void), overlay_dof_swap(void), overlay_dof_draw(void);
void overlay_recheck(void);
int overlay_enabled(void);
int overlay_iat_patched(void);
long overlay_dev_patched(void);
int overlay_visible(void);
void ov_buffDiag(FILE *f);   /* (123) */
extern DWORD ov_presentCount, ov_drawCount, ov_lastRows, ov_fontFail, ov_resetCount, ov_iatRepatch, ov_beginFail, ov_nested, ov_devSwitch, ov_nearRows, ov_farRows, ov_fontFreed, ov_bbFail, ov_endSceneCount, ov_scPresentCount, ov_overwritten, ov_lastPresentTick, ov_lostCount, ov_noSb, ov_nameOk, ov_nameFail, ov_gaijiUnknown[8];
void overlay_tick(void);
static int g_ovInstalled;

/* ================================================================
 *  設定(version.ini)
 * ================================================================ */
typedef struct {
    int stealPatch, stealThreshold;
    int allyStrayZako, allyEscort, enemyEscort, enemyEscortRewrite, enemyLinkedZakoLevel;
    int baseEscortRewrite, roamingEscortRewrite, sqProbe;
    DWORD squad[64], baseSquad[64], roamSquad[64];   /* (366) 重み付きで 64 件まで(SquadId は 8 件まで) */
    int nSquad, nBaseSquad, nRoamSquad;
    int uniqueModelBoxes;
    int loadTableGuard, loadTableGuardMinFree, loadTableSize;
    int hpScaleCount, hpDmgCount;
    double bannerY, talkOffsetY, talkOffsetX;
    int mapToggleHidden;
    double miniX, miniY, miniSize;
    double hudOff[8][2];          /* (122) [Hud] GaugeOffset / OrderOffset / KoOffset / MapOffset / BarOffset / ChainOffset / TargetOffset / BaseOffset(横, 縦) */
    double slowSpeed;
    double stPlayerCd, stEnemyCd, stEnemyWait, stDuration, stRange, stAllyCd, stAllyWait, stAllyArmy, stEnemyArmy;
    int stAllyPoint, stEnemyPoint;
    int stPlayerGaugeMax;
    int counterWindow;
    int aiDifficulty, aiDifficultyParts;
    double statGaugeMax;
    int statMax;
    double baseCapAlly, baseCapEnemy;
    int aiPlayerFirst;
    int aiLvAdd[2], aiLvMin[2];
    int aiOffDiff, aiNearest, aiWeight, aiWait, aiWaitRand, statRank, statRankLo;
    int mcDefend[2], mcRelease;
    double mcRadius;
    int mcNoFight;
    int abEnable, abKeyOn, abKeyOff, abAiType, abAiRow, abUnstuck, abAttackFlag, abSideMs, abJumpMs, abStuckDist, abStuckMs, npcUnstuck, idleSec, idleAll, abNoInstall, aoOn[2];
    double expMul[3];   /* (93→96) [Conquest] [0] ExpBattle / [1] ExpMission(+45E61E) / [2] ExpCommand(コマンドの表 [9DB38C]) */
    int expCmdRand, expBatRand;   /* (94) ExpCommandRandom / (95) ExpBattleRandom(±%) */
    double growMul[2];            /* (164) [Conquest] AllyGrowth / EnemyGrowth(自分以外の武将の経験値の倍率) */
    int xpProbe, armyProbe, bpOn; /* (165) [Debug] ExpProbe / (168) ArmyProbe / (181) BattleProbe */
    int fpOn[3];                  /* (169) [FreeMode] RandomUnique / RandomGeneric / RandomCustom */
    int frqOn, frqPick[3];        /* (172) [FreeMode] RequestOfficer / RequestUnique / RequestGeneric / RequestCustom */
    int fsStage, fsType;          /* (174) [FreeMode] AttackStage / AttackType(試験: 戦場の番号の置き換え) */
    int rsCap[2][3], rsCapOn, rsLog;
    double rwMul[4][3]; int rwRnd[4][3], rwOn[4];
    int asOn, asMonths, asKeep;   /* (114) [AutoSave] Enable / EveryMonths / Keep */
    int srBlock;                  /* (118) [AutoSave] BlockSoftReset(0 / 1 = 争覇の間 / 2 = いつも) */
    int dropConq, dropPct, wdropPct, dropMem, wdConq, wdAnyKill;   /* (376) ConquestWeapon / WeaponDropAnyKill */   /* (130) [Drop] ConquestDrop / DropChance / WeaponDropChance(-1 = ゲームのまま)/ AllMembers */
    int affOn, affPlayerOnly, affStar[4];   /* (134) [WeaponAffinity] Enable / PlayerOnly / Star1〜Star4(×100) */
    int trueVal[3];                         /* (134) [BonusItem] TrueHP / TrueAttack / TrueDefense(真・朱雀翼 / 真・白虎牙 / 真・玄武甲、元 1000) */
    int hokouPct, hokouTime;                /* (134) [BonusItem] HokouPercent / HokouTime(歩光之剣、-1 = ゲームのまま) */
    int gyorinPct, kanshoPct;               /* (135) [BonusItem] GyorinPercent(魚鱗甲 [9C3BAC]+0x6DA)/ KanshoPercent(干将 +0x6F2)、-1 = ゲームのまま */
    int musouBarMax, ukemiProbe;            /* (134) [Item] MusouBarMax(元 3)/ UkemiProbe(定風珠の調べ) */
    int ukFixAct[16], ukFixActN;            /* (138) [Item] UkemiFixActions: 真にするのは この動作の番号([[物+0x40]])の時だけ */
    int tgDbl, tgDblMs; double tgRange;    /* (146) [Target] DoubleTapGuard / DoubleTapMs / Range */
    int faceTgt, faceAI;
    int onlineTest, onlineHost;
    int fwPrecise, fwStats, resW, resH; double fwSpinMs;
    int envProbe;                          /* (157) [Weather] Probe */
    double dofVal; int dofKey;             /* (160) [Display] DepthOfField / DofToggleKey */
    int wxOn; double wxMin, dnMin; int wxPct[6], wxKind[6], wxMsg, wxDayId, wxNightId;   /* (158) [Weather] Enable / WeatherMinutes / DayNightMinutes / 確率 / 番号 */   /* (154) [Frame] PreciseWait / Stats / SpinMs、[Display] Width / Height */            /* (148) [Debug] OnlineJoinTest / (153) OnlineHostTest */                   /* (147) [Target] FaceTarget(0 / 1 ガード中 / 2 いつも) / FaceTargetAI(0 / 1) */
    int ukemiAny;
    int wdUniPct, rankDef;                  /* (386) [Drop] UniqueWeaponDropChance / [Status] StatRankDefense */
    float abDmg[2];                         /* (386) [AutoBattle] DamageScale(武将へ, 兵・兵長へ) */                           /* (144) [Item] UkemiAnytime: 定風珠を着けていれば 受身の行(条件 16・15・6 を持つ行)の 16 / 15 を真にする */
    int ukemiFix;                           /* (137) [Item] UkemiFixCond: 定風珠を着けて空中でやられている時、この番号の動きの条件を真にする(-1 = しない) */
    double tdMin[2], tdMax[2]; int sortieFix, hideForecast;   /* (107) [Conquest] 地域の損壊度の倍率 [0 自国 / 1 他国]・出撃枠の不具合の修正 */
    int invAbs; double invMul;   /* (106) [Conquest] InvasionChance(-1 / 0〜100)/ InvasionChanceMul(0〜100) */
    int cmdLog;       /* (102) [Conquest] CommandLog: コマンドを行うたびに番号などを記録 */
    int execChance;   /* (99) [Conquest] ExecuteChance(-1 = ゲームのまま、0〜100 %) */
    int deathTroops, deathPct;   /* (100) [Conquest] DeathTroops(-1 / 0〜999999)/ DeathChance(-1 / 0〜100) */   /* (98) 報酬の倍率・乱数 [0 コマンド / 1 依頼 / 2 収入(自国) / 3 収入(他国)][物資 / 兵力 / 金] */   /* (97) [Conquest] 資源の上限 [0 自国 / 1 他国][0 物資 / 1 兵力 / 2 金]、0 = 変えない */
    double abDmgScale, eaDmg[3], eaRate[3];
    int eaDiff[3], eaRow[3];
    double omSpeed[2], omDefend[2];
    int airChance, airMusouFrames, airBtnFrames, airDelay, airStuck, airGapMs, airAfter[4], airStk[4], airOn;
    DWORD abPad;
    int affFlinch;
    double aiNearRange;
    double camNormalDistance, camNormalEye, camNormalEyeHeight, camNormalEyeTilt;
    double camGuardDistance, camGuardEye, camGuardEyeHeight, camGuardEyeTilt;
    double rawVal1, rawVal2, rawVal3, rawVal4;
    int crashGuardDivZero, crashGuardBadDraw, crashGuardNullFx, crashGuardMotion, crashGuardBadId, crashGuardRedirect, crashGuardNullPart;
} Config;
static Config cfg;
static double statGaugeMax = 1000.0;
static char g_ini[MAX_PATH];

static int ini_int(const char *key, int def)
{
    return (int)GetPrivateProfileIntA("Mod", key, def, g_ini);
}

/* 奪わないID(護衛任務に必要な14種)。旅団長 2060〜2064 は書き換え先として使ってよい。
   2071 は通常の SquadId(敵の護衛の上書き)では禁止のままだが、BaseSquadId / RoamingSquadId
   (拠点・遊軍の護衛)では allowBaseRoam=1 の時に許可する(2026-11-06、ユーザーの指定)。
   2082 / 2117 はもともとこの一覧に無いので、全ての一覧で既に使用可能。 */
static int is_forbidden_owner(DWORD v, int allowBaseRoam)
{
    static const DWORD prot[] = {2055, 2071, 2075, 2076, 2078, 2079, 2080, 2083, 2084};
    size_t i;
    for (i = 0; i < sizeof(prot) / sizeof(prot[0]); i++) {
        if (v != prot[i]) continue;
        if (allowBaseRoam && v == 2071) continue;   /* 拠点/遊軍の護衛だけは許可 */
        return 1;
    }
    if (v == 2308 || v == 2309) return 2;   /* プレイヤー用 */
    /* (194) 戦場ごとに読み込む資料が要る兵(普通の戦場では 映らない・近づくと落ちる): 猛虎 2085、術使い・武闘兵 2090〜2092、
       野盗・兵器など 2099〜2116 / 2118〜2126(拠点櫓 2117 は使える)、狼・虎 2256〜2263 */
    if (v == 2085 || (v >= 2090 && v <= 2092) || (v >= 2099 && v <= 2116) || (v >= 2118 && v <= 2126) || (v >= 2256 && v <= 2263)) return 3;
    return 0;
}

/* "2065,2070" や "[2065, 2070]" を読む。不正なら -1。
   allowBaseRoam=1: BaseSquadId / RoamingSquadId 用(2071 を許可)。0: SquadId 用(2071 も禁止)。 */
static int ini_list(const char *key, DWORD out[64], int allowBaseRoam)
{
    char s[512];
    const char *p;
    int n = 0;
    GetPrivateProfileStringA("Mod", key, "", s, sizeof(s), g_ini);
    for (p = s; *p;) {
        if (*p >= '0' && *p <= '9') {
            unsigned long long v = 0;
            while (*p >= '0' && *p <= '9') { v = v * 10 + (unsigned)(*p - '0'); if (v > 0x7FFFFFFF) break; p++; }
            if (v > 0x7FFFFFFF) { mod_log("[エラー] %s: 値が大きすぎます。", key); return -1; }
            if (n >= (allowBaseRoam ? 64 : 8)) { mod_log("[エラー] %s: 候補は最大 %d 件までです。", key, allowBaseRoam ? 64 : 8); return -1; }
            if (is_forbidden_owner((DWORD)v, allowBaseRoam) == 1) { mod_log("[エラー] %s: %u は奪わないIDのため指定できません。", key, (unsigned)v); return -1; }
            if (is_forbidden_owner((DWORD)v, allowBaseRoam) == 2) { mod_log("[エラー] %s: %u はプレイヤー用のIDのため指定できません。", key, (unsigned)v); return -1; }
            if (is_forbidden_owner((DWORD)v, allowBaseRoam) == 3) { mod_log("[エラー] %s: %u は戦場ごとの資料が要る兵(動物・兵器・術使いなど)のため指定できません(映らない・落ちる)。", key, (unsigned)v); return -1; }
            out[n++] = (DWORD)v;
            if (*p == '*' && allowBaseRoam) {   /* (366) 2071*1 = 重み(出やすさ)。書かなければ 1。合わせて 64 件まで */
                int w = 0, k; p++;
                while (*p >= '0' && *p <= '9') { w = w * 10 + (*p - '0'); if (w > 64) break; p++; }
                if (w < 1 || n - 1 + w > 64) { mod_log("[エラー] %s: 重み(*の後)は 1 以上で、合わせて 64 までです。", key); return -1; }
                for (k = 1; k < w; k++) out[n++] = (DWORD)v;
            }
        } else if (*p == '-') {
            mod_log("[エラー] %s: 0以上の整数で指定してください。", key); return -1;
        } else p++;
    }
    return n;
}

/* [HpScale] 区画: 上から順に読む。"Mode=1"(受けるダメージを減らす、既定)/"Mode=2"(最大HPを増やす)の行で
   方式を切り替え、その下の "TypeID=倍率" / "最初-最後=倍率" をその方式の表に入れる。同じ方式で同じ TypeID は後の行が優先。
   BodyOnly=1/0 は両方の方式に共通。 */
static void load_hp_scale(void)
{
    static char buf[8192];
    char *p;
    int mode = 1;
    DWORD n = GetPrivateProfileSectionA("HpScale", buf, sizeof(buf), g_ini);
    hpBodyOnly = 1;
    cfg.hpScaleCount = 0;
    cfg.hpDmgCount = 0;
    for (p = buf; n && *p; p += strlen(p) + 1) {
        char key[64], *eq = strchr(p, '='), *dash, *end;
        int a, b, t;
        double v;
        size_t kl;
        if (!eq || *p == ';') continue;
        kl = (size_t)(eq - p);
        if (kl >= sizeof(key)) continue;
        memcpy(key, p, kl); key[kl] = 0;
        while (kl && (key[kl - 1] == ' ' || key[kl - 1] == '\t')) key[--kl] = 0;
        if (_stricmp(key, "BodyOnly") == 0) { hpBodyOnly = atoi(eq + 1) ? 1 : 0; continue; }
        if (_stricmp(key, "Mode") == 0) {
            int m = atoi(eq + 1);
            if (m == 1 || m == 2) mode = m;
            else mod_log("[エラー] [HpScale] %s: Mode は 1(受けるダメージを減らす)か 2(最大HPを増やす)です。", p);
            continue;
        }
        a = (int)strtol(key, &end, 10);
        if (end == key) { mod_log("[エラー] [HpScale] %s: 左側は TypeID(数字)か「最初-最後」で書いてください。", p); continue; }
        b = a;
        dash = end;
        while (*dash == ' ') dash++;
        if (*dash == '-') { b = (int)strtol(dash + 1, &end, 10); }
        v = strtod(eq + 1, &end);
        if (end == eq + 1 || v < 0.1 || v > 100.0) { mod_log("[エラー] [HpScale] %s: 倍率は 0.1〜100 で書いてください。", p); continue; }
        if (a < 0 || b > 255 || a > b) { mod_log("[エラー] [HpScale] %s: TypeID は 0〜255 です。", p); continue; }
        for (t = a; t <= b; t++) {
            if (mode == 2) hpScaleTable[t] = (v == 1.0) ? 0.0f : (float)v;
            else hpDmgTable[t] = (v == 1.0) ? 0.0f : (float)(1.0 / v);
        }
        if (mode == 2) { mod_log("[設定] HPの倍率(最大HPを増やす): TypeID %d〜%d を %.2f 倍", a, b, v); cfg.hpScaleCount++; }
        else { mod_log("[設定] HPの倍率(受けるダメージを減らす): TypeID %d〜%d の受けるダメージを 1/%.2f に", a, b, v); cfg.hpDmgCount++; }
    }
    if (cfg.hpScaleCount || cfg.hpDmgCount)
        mod_log("[設定] HPの倍率: %s", hpBodyOnly ? "武将本体だけ(随伴の兵士は元のまま)" : "随伴の兵士も含める");
}

/* (365) [ADSC] アタックダメージスケール: AI(プレイヤー以外)が与えるダメージの倍率を 当てた側の TypeID ごとに("TypeID=倍率" / "最初-最後=倍率")。
   受けた側は 誰でも(武将・兵長・プレイヤー)。HpScale と同じ書き方 */
static float adMul[256][3]; static int adOn; static DWORD adCnt[3], abDmgCnt[2];   /* (366) [0] プレイヤーへ [1] 武将へ [2] 兵・兵長へ */
static void load_adsc(void)
{
    static char buf[8192]; char *p; DWORD n = GetPrivateProfileSectionA("ADSC", buf, sizeof(buf), g_ini); int t;
    for (t = 0; t < 256; t++) adMul[t][0] = adMul[t][1] = adMul[t][2] = 1.0f;
    adOn = 0;
    for (p = buf; n && *p; p += strlen(p) + 1) {
        char key[64], *eq = strchr(p, '='), *dash, *end; int a, b; double v; size_t kl;
        if (!eq || *p == ';') continue;
        kl = (size_t)(eq - p); if (kl >= sizeof(key)) continue;
        memcpy(key, p, kl); key[kl] = 0;
        while (kl && (key[kl - 1] == ' ' || key[kl - 1] == '\t')) key[--kl] = 0;
        a = (int)strtol(key, &end, 10);
        if (end == key) { mod_log("[エラー] [ADSC] %s: 左側は 当てた側の TypeID(数字)か「最初-最後」で書いてください。", p); continue; }
        b = a; dash = end; while (*dash == ' ') dash++;
        if (*dash == '-') b = (int)strtol(dash + 1, &end, 10);
        {   /* (366) "倍率" = 全員へ / "プレイヤーへ,それ以外へ" / "プレイヤーへ,武将へ,兵・兵長へ" */
            double w[3]; int k = 0; char *q = eq + 1, *e2;
            while (k < 3) { double x = strtod(q, &e2); if (e2 == q) break; w[k++] = x; q = e2; while (*q == ' ' || *q == ',') q++; }
            if (!k) { mod_log("[エラー] [ADSC] %s: 倍率を書いてください。", p); continue; }
            if (k == 1) w[1] = w[2] = w[0]; else if (k == 2) w[2] = w[1];
            if (w[0] < 0 || w[0] > 100 || w[1] < 0 || w[1] > 100 || w[2] < 0 || w[2] > 100) { mod_log("[エラー] [ADSC] %s: 倍率は 0〜100 で書いてください。", p); continue; }
            if (a < 0 || b > 255 || a > b) { mod_log("[エラー] [ADSC] %s: TypeID は 0〜255 です。", p); continue; }
            for (t = a; t <= b; t++) { adMul[t][0] = (float)w[0]; adMul[t][1] = (float)w[1]; adMul[t][2] = (float)w[2]; }
            if (w[0] != 1.0 || w[1] != 1.0 || w[2] != 1.0) adOn = 1;
            mod_log("[設定] (366) [ADSC] TypeID %d〜%d(AI)が与えるダメージ: プレイヤーへ ×%.2f / 武将へ ×%.2f / 兵・兵長へ ×%.2f", a, b, w[0], w[1], w[2]);
        }
    }
}

/* [StratagemOverride] 区画: 秘計の種類(TypeID)ごとに、再使用までの長さ・効果時間の倍率を個別に指定する。
   [Stratagem] の全体の倍率(PlayerCooldown 等・Duration)に、さらに掛け算する(既定は両方 1 = 追加なし)。
   書き方: "TypeID=クールタイム倍率,効果時間倍率" を1行ずつ。"最初-最後=…" でまとめて書ける。効果時間倍率は省略可(既定1)。 */
#define STOV_N 0x70
static float g_stTypeDurMul[STOV_N];
static int g_stOverrideCount;
static void load_stratagem_override(void)
{
    static char buf[4096];
    char *p;
    int i;
    DWORD n;
    for (i = 0; i < STOV_N; i++) { stTypeCdMul[i] = 1.0f; g_stTypeDurMul[i] = 1.0f; }
    g_stOverrideCount = 0;
    n = GetPrivateProfileSectionA("StratagemOverride", buf, sizeof(buf), g_ini);
    for (p = buf; n && *p; p += strlen(p) + 1) {
        char key[64], *eq = strchr(p, '='), *dash, *comma, *end;
        int a, b, t;
        double cdv, duv;
        size_t kl;
        if (!eq || *p == ';') continue;
        kl = (size_t)(eq - p);
        if (kl >= sizeof(key)) continue;
        memcpy(key, p, kl); key[kl] = 0;
        while (kl && (key[kl - 1] == ' ' || key[kl - 1] == '\t')) key[--kl] = 0;
        a = (int)strtol(key, &end, 10);
        if (end == key) { mod_log("[エラー] [StratagemOverride] %s: 左側は TypeID(数字)か「最初-最後」で書いてください。", p); continue; }
        b = a;
        dash = end;
        while (*dash == ' ') dash++;
        if (*dash == '-') b = (int)strtol(dash + 1, &end, 10);
        cdv = strtod(eq + 1, &end);
        if (end == eq + 1) { mod_log("[エラー] [StratagemOverride] %s: クールタイム倍率が読めません。", p); continue; }
        comma = strchr(eq + 1, ',');
        duv = comma ? strtod(comma + 1, &end) : 1.0;
        if (cdv < 0 || cdv > 100) { mod_log("[エラー] [StratagemOverride] %s: クールタイム倍率は 0〜100 で指定してください。", p); continue; }
        if (duv < 0 || duv > 100) { mod_log("[エラー] [StratagemOverride] %s: 効果時間倍率は 0〜100 で指定してください。", p); continue; }
        if (a < 0 || b > STOV_N - 1 || a > b) { mod_log("[エラー] [StratagemOverride] %s: TypeID は 0〜%d です。", p, STOV_N - 1); continue; }
        for (t = a; t <= b; t++) { stTypeCdMul[t] = (float)cdv; g_stTypeDurMul[t] = (float)duv; }
        mod_log("[設定] 秘計の種類(TypeID) %d〜%d: クールタイム ×%.2f / 効果時間 ×%.2f", a, b, cdv, duv);
        g_stOverrideCount++;
    }
}

/* (248) [StratagemParam] 種類.場所=値(場所は 16 進、2 バイトの符号付き)/ [StratagemShotParam] 番号.場所=値(小数点があれば 4 バイトの小数、無ければ 2 バイト)
   [StratagemAI] Use=種類,…(AI が使わない秘計を使わせる: 状況の条件が「いつも偽」だけなら 条件 0(相手が近い)を足し、確率 +0x44 が 0 以下なら 100) */
typedef struct { short type, off; int isF; short v; float fv; } StParam;
static StParam spTab[8192], ssTab[256], siTab[128]; static int spN, ssN, siN; static BYTE stAiUse[0x70]; static int stAiUseN; static BYTE stUnlock[0x70]; static int stUnlockN; static int stDumpOn = 1;
static void load_strat_params(void)
{
    static char buf[524288];   /* (259) [StratagemParam] に全部の秘計の元の値(約 4500 行)を書けるように */
    char *p;
    DWORD n;
    int pass;
    spN = ssN = 0;
    for (pass = 0; pass < 2; pass++) {
        n = GetPrivateProfileSectionA(pass ? "StratagemShotParam" : "StratagemParam", buf, sizeof(buf), g_ini);
        for (p = buf; n && *p; p += strlen(p) + 1) {
            char *eq = strchr(p, '='), *dot, *end;
            long t, o;
            StParam e;
            if (*p == ';' || !eq) continue;
            t = strtol(p, &dot, 10);
            if (dot == p || *dot != '.') { mod_log("[エラー] [%s] %s: 「番号.場所(16進)=値」で書いてください。", pass ? "StratagemShotParam" : "StratagemParam", p); continue; }
            o = strtol(dot + 1, &end, 16);
            memset(&e, 0, sizeof(e));
            e.type = (short)t; e.off = (short)o;
            if (strchr(eq + 1, '.') && pass) { e.isF = 1; e.fv = (float)strtod(eq + 1, &end); }
            else e.v = (short)strtol(eq + 1, &end, 0);
            if (!pass) {
                if (t < 0 || t >= 0x70 || o < 0 || o > 0x74 || (o & 1)) { mod_log("[エラー] [StratagemParam] %s: 種類は 0〜111、場所は 0〜74(16進、偶数)です。", p); continue; }
                if (spN < 8192) spTab[spN++] = e;
            } else {
                if (t < 0 || t >= 0x200 || o < 0 || o > (e.isF ? 0x9C : 0x9E)) { mod_log("[エラー] [StratagemShotParam] %s: 番号は 0〜511、場所は 0〜9E(16進)です。", p); continue; }
                if (ssN < 256) ssTab[ssN++] = e;
            }
        }
    }
    {   char t[512], *q; memset(stAiUse, 0, sizeof(stAiUse)); stAiUseN = 0;
        GetPrivateProfileStringA("StratagemAI", "Use", "", t, sizeof(t), g_ini);
        for (q = t; *q; ) { char *e2; long v = strtol(q, &e2, 10); if (e2 == q) { q++; continue; } if (v >= 0 && v < 0x70 && !stAiUse[v]) { stAiUse[v] = 1; stAiUseN++; } q = e2; } }
    stDumpOn = GetPrivateProfileIntA("StratagemAI", "Dump", 1, g_ini) != 0;
    {   static char b2[4096]; char *p2; DWORD n2 = GetPrivateProfileSectionA("StratagemInfo", b2, sizeof(b2), g_ini);   /* (252) [StratagemInfo] 種類.場所(16進)=値(1 バイト) */
        siN = 0;
        for (p2 = b2; n2 && *p2; p2 += strlen(p2) + 1) {
            char *eq = strchr(p2, '='), *dot, *end; long t2, o2;
            if (*p2 == ';' || !eq) continue;
            t2 = strtol(p2, &dot, 10);
            if (dot == p2 || *dot != '.') continue;
            o2 = strtol(dot + 1, &end, 16);
            if (t2 < 0 || t2 >= 0x70 || o2 < 0 || o2 >= 0x18) { mod_log("[エラー] [StratagemInfo] %s: 種類は 0〜111、場所は 0〜17(16進)です。", p2); continue; }
            if (siN < 128) { siTab[siN].type = (short)t2; siTab[siN].off = (short)o2; siTab[siN].v = (short)strtol(eq + 1, &end, 0); siN++; }
        } }
    {   char t[512], *q; memset(stUnlock, 0, sizeof(stUnlock)); stUnlockN = 0;   /* (251) [StratagemAI] Unlock=種類,…: 初めから解禁(情報の表 +3 = 1)、どのモードでも装備できる(+6 bit0) */
        GetPrivateProfileStringA("StratagemAI", "Unlock", "", t, sizeof(t), g_ini);
        for (q = t; *q; ) { char *e2; long v = strtol(q, &e2, 10); if (e2 == q) { q++; continue; } if (v >= 0 && v < 0x70 && !stUnlock[v]) { stUnlock[v] = 1; stUnlockN++; } q = e2; }
        if (stUnlockN) mod_log("[設定] 初めから解禁する秘計 %d 種類", stUnlockN); }
    if (spN || ssN || stAiUseN) mod_log("[設定] 秘計の値の書き換え %d 個 / 出す物の値 %d 個 / AI に使わせる秘計 %d 種類", spN, ssN, stAiUseN);
}

static void load_config(void)
{
    snprintf(g_ini, sizeof(g_ini), "%s\\version.ini", g_dir);
    if (GetFileAttributesA(g_ini) == INVALID_FILE_ATTRIBUTES)
        mod_log("[情報] version.ini が見つからないので、全て既定の設定で動きます。");
    cfg.stealPatch = ini_int("StealPatch", 1);
    cfg.stealThreshold = ini_int("StealThreshold", 3);
    cfg.allyStrayZako = ini_int("AllyStrayZako", 1);
    cfg.allyEscort = ini_int("AllyEscort", 1);
    cfg.enemyEscort = ini_int("EnemyEscort", 1);
    cfg.enemyEscortRewrite = ini_int("EnemyEscortRewrite", 0);
    cfg.enemyLinkedZakoLevel = ini_int("EnemyLinkedZakoLevel", 4);
    cfg.baseEscortRewrite = ini_int("BaseEscortRewrite", 0);
    cfg.roamingEscortRewrite = ini_int("RoamingEscortRewrite", 0);
    cfg.nSquad = ini_list("SquadId", cfg.squad, 0);
    cfg.nBaseSquad = ini_list("BaseSquadId", cfg.baseSquad, 1);
    cfg.nRoamSquad = ini_list("RoamingSquadId", cfg.roamSquad, 1);
    cfg.uniqueModelBoxes = ini_int("UniqueModelBoxes", 14);
    cfg.loadTableGuard = ini_int("LoadTableGuard", 1);
    cfg.loadTableGuardMinFree = ini_int("LoadTableGuardMinFree", 6);
    cfg.loadTableSize = ini_int("LoadTableSize", 90);
    {   char t[32];   /* (356) 固有武将の見た目の入れ替え: 入れ替えの余裕(ゲーム 5000)/ 近いの境目(ゲーム 9000)。-1 = ゲームのまま */
        GetPrivateProfileStringA("Mod", "UniqueSwapMargin", "1000", t, sizeof(t), g_ini); lsMargin = atof(t);
        GetPrivateProfileStringA("Mod", "UniqueNearRange", "-1", t, sizeof(t), g_ini); lsNear = (float)atof(t);
        dpProbe = GetPrivateProfileIntA("Mod", "DamageProbe", 0, g_ini) != 0;
        mpProbe = GetPrivateProfileIntA("Debug", "MusouProbe", 0, g_ini) != 0;   /* (360) */
        roamProbe = GetPrivateProfileIntA("Debug", "RoamProbe", 0, g_ini) != 0;   /* (361) */
        lsAfter = GetPrivateProfileIntA("AI", "LargeStratagemAfterSec", -1, g_ini); if (lsAfter < -1 || lsAfter > 7200) lsAfter = -1;   /* (362) */
        lsProbe = GetPrivateProfileIntA("Debug", "LargeStratagemProbe", 0, g_ini) != 0;   /* (377) */
        {   char t[32];   /* (378) AI の秘計の拠点の数の条件(定義 +0x2A × 2.5)の倍率。-1 = ゲームのまま */
            GetPrivateProfileStringA("AI", "StratagemBaseNeedAlly", "-1", t, sizeof(t), g_ini); lsBaseMul[0] = (float)atof(t);
            GetPrivateProfileStringA("AI", "StratagemBaseNeedEnemy", "-1", t, sizeof(t), g_ini); lsBaseMul[1] = (float)atof(t);
            lsSitIgn[0] = GetPrivateProfileIntA("AI", "LargeStratagemIgnoreSituationAlly", 0, g_ini) != 0;   /* (380) */
            lsSitIgn[1] = GetPrivateProfileIntA("AI", "LargeStratagemIgnoreSituationEnemy", 0, g_ini) != 0;
            if (lsBaseMul[0] > 10) lsBaseMul[0] = 10; if (lsBaseMul[1] > 10) lsBaseMul[1] = 10; }
        lsIv = GetPrivateProfileIntA("AI", "LargeStratagemIntervalSec", -1, g_ini); if (lsIv < -1 || lsIv > 3600) lsIv = -1;   /* (363) */
        bgProbe = GetPrivateProfileIntA("Debug", "BgmProbe", 0, g_ini) != 0;   /* (363) */
        mbMode = GetPrivateProfileIntA("Mod", "MusouOnly1", 0, g_ini); if (mbMode < 0 || mbMode > 3) mbMode = 0;   /* (362) */
        {   char m2[128], *q = m2; mbN = 0;
            GetPrivateProfileStringA("Mod", "BlockMusouConds", "103,104", m2, sizeof(m2), g_ini);   /* (363) 動作の番号は武器ごとに違うので 条件の番号で止める */
            while (*q && mbN < 8) { char *e2; long v = strtol(q, &e2, 10); if (e2 == q) { q++; continue; } if (v > 0 && v < 0x10000) mbMot[mbN++] = (int)v; q = e2; }
            if (!mbN) mbMode = 0; }
        {   static const char *kk[3] = {"OfficerDamageToUnique", "OfficerDamageToGeneric", "OfficerDamageToEdit"}; int q;
            for (q = 0; q < 3; q++) { GetPrivateProfileStringA("Mod", kk[q], "1", t, sizeof(t), g_ini); dkMul[q] = (float)atof(t);
                if (!(dkMul[q] >= 0 && dkMul[q] <= 10)) dkMul[q] = 1; if (dkMul[q] != 1.0f) dkOn = 1; }
            if (dkOn) mod_log("[設定] (358) 武将が AI の武将から受けるダメージ: 無双 ×%.2f / 汎用 ×%.2f / エディット ×%.2f", dkMul[0], dkMul[1], dkMul[2]); } }   /* (355) 動きのパックの表の件数(90 = ゲームのまま。広げると 動きのデータの置き場 96 区画が先に尽きて落ちる) */
    cfg.crashGuardDivZero = ini_int("CrashGuardDivZero", 1);
    cfg.crashGuardBadDraw = ini_int("CrashGuardBadDraw", 1);
    cfg.crashGuardNullFx = ini_int("CrashGuardNullFx", 1);
    cfg.crashGuardMotion = ini_int("CrashGuardMotion", 1);
    cfg.crashGuardBadId = ini_int("CrashGuardBadId", 1);
    cfg.crashGuardRedirect = ini_int("CrashGuardRedirect", 1);
    cfg.crashGuardNullPart = ini_int("CrashGuardNullPart", 1);

    load_hp_scale();
    load_adsc();   /* (365) */
    load_stratagem_override();
    load_strat_params();   /* (248) */
    load_text();           /* (270) */
    {
        char t[64];
        GetPrivateProfileStringA("Message", "BannerY", "348", t, sizeof(t), g_ini);
        cfg.bannerY = atof(t);
        if (cfg.bannerY < 0 || cfg.bannerY > 672) {
            mod_log("[エラー] [Message] BannerY は 0〜672 で指定してください(%s)。348(元の位置)にします。", t);
            cfg.bannerY = 348;
        }
        GetPrivateProfileStringA("Message", "TalkOffsetX", "0", t, sizeof(t), g_ini);
        cfg.talkOffsetX = atof(t);
        if (cfg.talkOffsetX < -600 || cfg.talkOffsetX > 900) {
            mod_log("[エラー] [Message] TalkOffsetX は -600〜900 で指定してください(%s)。0(元の位置)にします。", t);
            cfg.talkOffsetX = 0;
        }
        GetPrivateProfileStringA("Message", "TalkOffsetY", "0", t, sizeof(t), g_ini);
        cfg.talkOffsetY = atof(t);
        if (cfg.talkOffsetY < -300 || cfg.talkOffsetY > 300) {
            mod_log("[エラー] [Message] TalkOffsetY は -300〜300 で指定してください(%s)。0(元の位置)にします。", t);
            cfg.talkOffsetY = 0;
        }
    }
    cfg.mapToggleHidden = GetPrivateProfileIntA("Map", "ToggleHidden", 1, g_ini);
    {
        char t[64];
        GetPrivateProfileStringA("Affinity", "SlowSpeed", "0", t, sizeof(t), g_ini);
        cfg.slowSpeed = atof(t);
        if (cfg.slowSpeed < 0 || cfg.slowSpeed > 1) {
            mod_log("[エラー] [Affinity] SlowSpeed は 0〜1 で指定してください(%s)。0(元のまま)にします。", t);
            cfg.slowSpeed = 0;
        }
        if (cfg.slowSpeed > 0) mod_log("[設定] 相性のスロー: スロー中の速さを最低 %.0f%% にする", cfg.slowSpeed * 100);
        cfg.counterWindow = GetPrivateProfileIntA("Affinity", "CounterWindow", 1, g_ini);
        GetPrivateProfileStringA("Stratagem", "PlayerCooldown", "1", t, sizeof(t), g_ini);
        cfg.stPlayerCd = atof(t);
        GetPrivateProfileStringA("Stratagem", "EnemyCooldown", "1", t, sizeof(t), g_ini);
        cfg.stEnemyCd = atof(t);
        GetPrivateProfileStringA("Stratagem", "Duration", "1", t, sizeof(t), g_ini);
        cfg.stDuration = atof(t);
        /* 「自分と周囲の味方」に効く秘計の範囲。AllyRange(古い名前 Range も読む) */
        {
            char old[64];
            GetPrivateProfileStringA("Stratagem", "Range", "1", old, sizeof(old), g_ini);
            GetPrivateProfileStringA("Stratagem", "AllyRange", old, t, sizeof(t), g_ini);
        }
        cfg.stRange = atof(t);
        if (cfg.stDuration <= 0 || cfg.stDuration > 10) { mod_log("[エラー] [Stratagem] Duration は 0より大きく10以下で指定してください(1 にします)。"); cfg.stDuration = 1; }
        if (cfg.stRange <= 0 || cfg.stRange > 20) { mod_log("[エラー] [Stratagem] AllyRange は 0より大きく20以下で指定してください(1 にします)。"); cfg.stRange = 1; }
        if (cfg.stDuration != 1 || cfg.stRange != 1) mod_log("[設定] 秘計の効果時間 ×%.2f / 自分と周囲の味方に効く範囲(定義の +0x34) ×%.2f", cfg.stDuration, cfg.stRange);
        GetPrivateProfileStringA("Stratagem", "EnemyExtraWait", "1", t, sizeof(t), g_ini);
        cfg.stEnemyWait = atof(t);
        /* 味方の AI(プレイヤーの軍の武将)。書いていなければ敵と同じ値(2026-11-06 より前は敵の設定が味方の AI にも効いていたため) */
        {
            char d[64];
            snprintf(d, sizeof(d), "%g", cfg.stEnemyCd);
            GetPrivateProfileStringA("Stratagem", "AllyCooldown", d, t, sizeof(t), g_ini);
            cfg.stAllyCd = atof(t);
            snprintf(d, sizeof(d), "%g", cfg.stEnemyWait);
            GetPrivateProfileStringA("Stratagem", "AllyExtraWait", d, t, sizeof(t), g_ini);
            cfg.stAllyWait = atof(t);
        }
        GetPrivateProfileStringA("Stratagem", "AllyArmyWait", "1", t, sizeof(t), g_ini);
        cfg.stAllyArmy = atof(t);
        GetPrivateProfileStringA("Stratagem", "EnemyArmyWait", "1", t, sizeof(t), g_ini);
        cfg.stEnemyArmy = atof(t);
        if (cfg.stAllyArmy < 0 || cfg.stAllyArmy > 10) { mod_log("[エラー] [Stratagem] AllyArmyWait は 0〜10 で指定してください(1 にします)。"); cfg.stAllyArmy = 1; }
        if (cfg.stEnemyArmy < 0 || cfg.stEnemyArmy > 10) { mod_log("[エラー] [Stratagem] EnemyArmyWait は 0〜10 で指定してください(1 にします)。"); cfg.stEnemyArmy = 1; }
        cfg.stPlayerGaugeMax = GetPrivateProfileIntA("Stratagem", "PlayerGaugeMax", 0, g_ini);
        if (cfg.stPlayerGaugeMax < 0 || cfg.stPlayerGaugeMax > 1000000) { mod_log("[エラー] [Stratagem] PlayerGaugeMax は 0〜1000000 で指定してください(0 = 変えない にします)。"); cfg.stPlayerGaugeMax = 0; }
        if (cfg.stPlayerGaugeMax > 0) mod_log("[設定] プレイヤーの秘計ゲージ1本の最大値(Launch.exe+D67A94)= %d", cfg.stPlayerGaugeMax);
        cfg.stAllyPoint = GetPrivateProfileIntA("Stratagem", "AllyPointGain", 1, g_ini);
        cfg.stEnemyPoint = GetPrivateProfileIntA("Stratagem", "EnemyPointGain", 1, g_ini);
        if (cfg.stAllyPoint < 0 || cfg.stAllyPoint > 8) { mod_log("[エラー] [Stratagem] AllyPointGain は 0〜8 で指定してください(1 にします)。"); cfg.stAllyPoint = 1; }
        if (cfg.stEnemyPoint < 0 || cfg.stEnemyPoint > 8) { mod_log("[エラー] [Stratagem] EnemyPointGain は 0〜8 で指定してください(1 にします)。"); cfg.stEnemyPoint = 1; }
        if (cfg.stAllyArmy != 1 || cfg.stEnemyArmy != 1)
            mod_log("[設定] AI の軍の秘計の待ち時間(元 45 秒 ± 14 秒): 味方の軍 ×%.2f / 敵の軍 ×%.2f", cfg.stAllyArmy, cfg.stEnemyArmy);
        if (cfg.stAllyPoint != 1 || cfg.stEnemyPoint != 1)
            mod_log("[設定] AI の秘計のポイントの回復(20 秒ごと、元 1): 味方の武将 %d / 敵の武将 %d", cfg.stAllyPoint, cfg.stEnemyPoint);
        if (cfg.stAllyCd < 0 || cfg.stAllyCd > 10) { mod_log("[エラー] [Stratagem] AllyCooldown は 0〜10 で指定してください(1 にします)。"); cfg.stAllyCd = 1; }
        if (cfg.stAllyWait < 0 || cfg.stAllyWait > 10) { mod_log("[エラー] [Stratagem] AllyExtraWait は 0〜10 で指定してください(1 にします)。"); cfg.stAllyWait = 1; }
        if (cfg.stPlayerCd < 0 || cfg.stPlayerCd > 10) { mod_log("[エラー] [Stratagem] PlayerCooldown は 0〜10 で指定してください(1 にします)。"); cfg.stPlayerCd = 1; }
        if (cfg.stEnemyCd < 0 || cfg.stEnemyCd > 10) { mod_log("[エラー] [Stratagem] EnemyCooldown は 0〜10 で指定してください(1 にします)。"); cfg.stEnemyCd = 1; }
        if (cfg.stEnemyWait < 0 || cfg.stEnemyWait > 10) { mod_log("[エラー] [Stratagem] EnemyExtraWait は 0〜10 で指定してください(1 にします)。"); cfg.stEnemyWait = 1; }
        if (cfg.stPlayerCd != 1 || cfg.stAllyCd != 1 || cfg.stEnemyCd != 1)
            mod_log("[設定] 秘計の再使用までの長さ: プレイヤー ×%.2f / 味方の武将 ×%.2f / 敵 ×%.2f", cfg.stPlayerCd, cfg.stAllyCd, cfg.stEnemyCd);
        if (cfg.stAllyWait != 1 || cfg.stEnemyWait != 1)
            mod_log("[設定] AI の秘計の追加の待ち時間: 味方の武将 ×%.2f / 敵 ×%.2f(元は 使った秘計 30〜120 秒、他の枠 15 秒)", cfg.stAllyWait, cfg.stEnemyWait);
        if (!cfg.counterWindow) mod_log("[設定] 相性負けの時の反撃の猶予(敵の攻撃の出始めのスロー): 無し");
    }
    {
        char t[64];
        GetPrivateProfileStringA("Map", "SurroundX", "1049", t, sizeof(t), g_ini);
        cfg.miniX = atof(t);
        if (cfg.miniX < 0 || cfg.miniX > 1280) {
            mod_log("[エラー] [Map] SurroundX は 0〜1280 で指定してください(%s)。1049(元の位置)にします。", t);
            cfg.miniX = 1049;
        }
        GetPrivateProfileStringA("Map", "SurroundY", "209", t, sizeof(t), g_ini);
        cfg.miniY = atof(t);
        if (cfg.miniY < 0 || cfg.miniY > 720) {
            mod_log("[エラー] [Map] SurroundY は 0〜720 で指定してください(%s)。209(元の位置)にします。", t);
            cfg.miniY = 209;
        }
        GetPrivateProfileStringA("Map", "SurroundSize", "128", t, sizeof(t), g_ini);
        cfg.miniSize = atof(t);
        if (cfg.miniSize < 32 || cfg.miniSize > 360) {
            mod_log("[エラー] [Map] SurroundSize は 32〜360 で指定してください(%s)。128(元の大きさ)にします。", t);
            cfg.miniSize = 128;
        }
    }
    {   /* (122) [Hud] 画面の部品をずらす量(1280×720 の座標。右と下が +) */
        static const char *keys[8] = {"GaugeOffset", "OrderOffset", "KoOffset", "MapOffset", "BarOffset", "ChainOffset", "TargetOffset", "BaseOffset"};
        int k;
        for (k = 0; k < 8; k++) {
            char t[64];
            double dx = 0, dy = 0;
            GetPrivateProfileStringA("Hud", keys[k], "0,0", t, sizeof(t), g_ini);
            if (sscanf(t, "%lf ,%lf", &dx, &dy) < 1 || dx < -640 || dx > 640 || dy < -360 || dy > 360) {
                mod_log("[エラー] [Hud] %s は「横,縦」で -640〜640 / -360〜360 の数で(%s)。0,0 にします。", keys[k], t);
                dx = dy = 0;
            }
            cfg.hudOff[k][0] = dx; cfg.hudOff[k][1] = dy;
            if (dx != 0 || dy != 0) mod_log("[設定] 画面の部品 %s: 横 %+.0f / 縦 %+.0f", keys[k], dx, dy);
        }
        /* MapOffset は 周辺地図の中身([Map] SurroundX / SurroundY)にも足す */
        cfg.miniX += cfg.hudOff[3][0]; cfg.miniY += cfg.hudOff[3][1];
    }
    /* [Status]: 武将情報の画面の 体力・攻撃力・防御力・統率力 のゲージの最大値(ゲーム本来は 1000。アイテムなどで 1000 を超えても見た目が満杯で止まる)。 */
    {
        char t[64];
        GetPrivateProfileStringA("Status", "GaugeMax", "1000", t, sizeof(t), g_ini);
        cfg.statGaugeMax = atof(t);
        if (cfg.statGaugeMax < 100 || cfg.statGaugeMax > 100000) {
            mod_log("[エラー] [Status] GaugeMax は 100〜100000 で指定してください(%s)。1000(元の値)にします。", t);
            cfg.statGaugeMax = 1000;
        }
        if (cfg.statGaugeMax != 1000) mod_log("[設定] 武将情報のゲージ(体力・攻撃力・防御力・統率力)の最大値 = %.0f(元は 1000)", cfg.statGaugeMax);
        cfg.statMax = GetPrivateProfileIntA("Status", "StatMax", 1000, g_ini);
        if (cfg.statMax < 1000 || cfg.statMax > 30000) { mod_log("[エラー] [Status] StatMax は 1000〜30000 で指定してください(%d)。1000(元の値)にします。", cfg.statMax); cfg.statMax = 1000; }
        if (cfg.statMax != 1000) mod_log("[設定] 武将の能力(体力・攻撃力・防御力・統率力)の上限 = %d(元は 1000)", cfg.statMax);
        {
            char t[64]; int a = 0, b = 0;
            GetPrivateProfileStringA("Status", "StatRank", "0", t, sizeof(t), g_ini);
            if (sscanf(t, "%d-%d", &a, &b) < 2) b = a;
            if (a < 0 || a > 31 || b < 0 || b > 31) { mod_log("[エラー] [Status] StatRank は 0〜31(または 1-6 のような範囲)で指定してください(%s)。0(使わない)にします。", t); a = b = 0; }
            if (a > b) { int x = a; a = b; b = x; }
            cfg.statRank = b; cfg.statRankLo = a;
            cfg.rankDef = GetPrivateProfileIntA("Status", "StatRankDefense", 1, g_ini) != 0;   /* (386) 0 = 防御力は StatRank で上げない */
        }
        if (cfg.statRank && cfg.statRankLo != cfg.statRank) mod_log("[設定] 能力の強化の段階 = 戦闘ごとに %d〜%d から選ぶ(フリーは 1、レイドは 5 ほど)", cfg.statRankLo, cfg.statRank);
        else if (cfg.statRank) mod_log("[設定] 能力の強化の段階 = 最低 %d(フリーは 1、レイドは 5 ほど)", cfg.statRank);
    }
    /* (84) [AI] AirRecoverChance: 空中で飛ばされている(体の状態 0x19)・倒れている(状態 2)武将が 行動 3 / 0x1F を選ぶ確率(%)。
       ゲームは表 [85FD54] = 0,12,25,50(4 個)を AI の強さ /5 で補間(強さ 15 で 50%)。-1 = そのまま */
    cfg.airChance = GetPrivateProfileIntA("AI", "AirRecoverChance", -1, g_ini);
    if (cfg.airChance > 100) cfg.airChance = 100;
    if (cfg.airChance >= 0) mod_log("[設定] 空中で受け身を取る確率: %d%%", cfg.airChance);
    /* (89) 空中の行動: 受け身の後(AirAfter*)と、受け身できずに飛ばされ続けた時(AirStuck*)に、確率で 無双 / チャージ / 攻撃 / ジャンプ のボタンを押させる。
       4 つの確率(%)の残りは「何もしない」。ボタン: □ bit0 / △ bit1 / ジャンプ bit2 / 無双 bit3、押している = +23 */
    {
        static const char *ka[4] = {"AirAfterMusou", "AirAfterCharge", "AirAfterAttack", "AirAfterJump"};
        static const char *ks[4] = {"AirStuckMusou", "AirStuckCharge", "AirStuckAttack", "AirStuckJump"};
        int i, sa = 0, ss = 0;
        for (i = 0; i < 4; i++) {
            cfg.airAfter[i] = GetPrivateProfileIntA("AI", ka[i], 0, g_ini);
            cfg.airStk[i] = GetPrivateProfileIntA("AI", ks[i], 0, g_ini);
            if (cfg.airAfter[i] < 0) cfg.airAfter[i] = 0;
            if (cfg.airStk[i] < 0) cfg.airStk[i] = 0;
            if (sa + cfg.airAfter[i] > 100) cfg.airAfter[i] = 100 - sa;
            if (ss + cfg.airStk[i] > 100) cfg.airStk[i] = 100 - ss;
            sa += cfg.airAfter[i]; ss += cfg.airStk[i];
        }
        cfg.airStuck = GetPrivateProfileIntA("AI", "AirStuckFrames", 0, g_ini);
        if (cfg.airStuck < 0 || cfg.airStuck > 6000) cfg.airStuck = 0;
        cfg.airGapMs = GetPrivateProfileIntA("AI", "AirStuckGapMs", 2000, g_ini);   /* (91) この間 空中を見なければ数え直す */
        if (cfg.airGapMs < 100 || cfg.airGapMs > 10000) cfg.airGapMs = 2000;
        cfg.airMusouFrames = GetPrivateProfileIntA("AI", "AirMusouFrames", 20, g_ini);
        if (cfg.airMusouFrames < 1 || cfg.airMusouFrames > 120) cfg.airMusouFrames = 20;
        cfg.airBtnFrames = GetPrivateProfileIntA("AI", "AirButtonFrames", 6, g_ini);
        if (cfg.airBtnFrames < 1 || cfg.airBtnFrames > 120) cfg.airBtnFrames = 6;
        cfg.airDelay = GetPrivateProfileIntA("AI", "AirActionDelay", 15, g_ini);
        if (cfg.airDelay < 0 || cfg.airDelay > 600) cfg.airDelay = 15;
        cfg.airOn = sa > 0 || (cfg.airStuck > 0 && ss > 0);
        if (cfg.airOn)
            mod_log("[設定] 空中の行動: 受け身の後(%d フレーム後)無双 %d / チャージ %d / 攻撃 %d / ジャンプ %d %%、飛ばされ続けて %d フレーム(0 = しない)で 無双 %d / チャージ %d / 攻撃 %d / ジャンプ %d %%",
                cfg.airDelay, cfg.airAfter[0], cfg.airAfter[1], cfg.airAfter[2], cfg.airAfter[3], cfg.airStuck, cfg.airStk[0], cfg.airStk[1], cfg.airStk[2], cfg.airStk[3]);
    }
    /* [AI] AllyLevelAdd / EnemyLevelAdd(-15〜15)・AllyLevelMin / EnemyLevelMin(0〜15): AI の強さ(+0xDB、0〜15)。 */
    {
        static const char *kA[2] = {"AllyLevelAdd", "EnemyLevelAdd"}, *kM[2] = {"AllyLevelMin", "EnemyLevelMin"};
        int i;
        for (i = 0; i < 2; i++) {
            cfg.aiLvAdd[i] = GetPrivateProfileIntA("AI", kA[i], 0, g_ini);
            cfg.aiLvMin[i] = GetPrivateProfileIntA("AI", kM[i], 0, g_ini);
            if (cfg.aiLvAdd[i] < -15 || cfg.aiLvAdd[i] > 15) { mod_log("[エラー] [AI] %s は -15〜15 で指定してください(%d)。0 にします。", kA[i], cfg.aiLvAdd[i]); cfg.aiLvAdd[i] = 0; }
            if (cfg.aiLvMin[i] < 0 || cfg.aiLvMin[i] > 15) { mod_log("[エラー] [AI] %s は 0〜15 で指定してください(%d)。0 にします。", kM[i], cfg.aiLvMin[i]); cfg.aiLvMin[i] = 0; }
        }
        if (cfg.aiLvAdd[0] || cfg.aiLvAdd[1] || cfg.aiLvMin[0] || cfg.aiLvMin[1])
            mod_log("[設定] AI の強さ(0〜15): 味方 +%d・最低 %d / 敵 +%d・最低 %d", cfg.aiLvAdd[0], cfg.aiLvMin[0], cfg.aiLvAdd[1], cfg.aiLvMin[1]);
    }
    /* [AITarget] OfficerNearest(0/1)・NearRange。 */
    cfg.aiNearest = GetPrivateProfileIntA("AITarget", "OfficerNearest", 0, g_ini);
    {
        char t[64];
        GetPrivateProfileStringA("AITarget", "NearRange", "2500", t, sizeof(t), g_ini);
        cfg.aiNearRange = atof(t);
        if (cfg.aiNearRange < 100 || cfg.aiNearRange > 20000) { mod_log("[エラー] [AITarget] NearRange は 100〜20000 で指定してください(%s)。2500 にします。", t); cfg.aiNearRange = 2500; }
    }
    {
        int st = GetPrivateProfileIntA("AITarget", "StuckSeconds", 4, g_ini);
        if (st < 0 || st > 60) { mod_log("[エラー] [AITarget] StuckSeconds は 0〜60 で指定してください(%d)。4 にします。", st); st = 4; }
        near_stuckMs = (DWORD)st * 1000;
    }
    /* (90) IdleSeconds: 敵が近くにいるのに この秒数 立ったまま動かない武将に「相手を選び直す」印(+0xD0 bit2)を付ける。
       相手が倒れている・遠すぎる(兵や武将。プレイヤーは除く)時は相手も外す。0 = しない */
    sdOn = GetPrivateProfileIntA("AITarget", "SkipDeadTarget", 0, g_ini) != 0;   /* (262) */
    if (sdOn) mod_log("[設定] HP が 0 の相手は狙わない(AI の相手から外す)");
    cfg.idleSec = GetPrivateProfileIntA("AITarget", "IdleSeconds", 0, g_ini);
    if (cfg.idleSec < 0 || cfg.idleSec > 60) { mod_log("[エラー] [AITarget] IdleSeconds は 0〜60 で指定してください(%d)。0 にします。", cfg.idleSec); cfg.idleSec = 0; }
    cfg.idleAll = GetPrivateProfileIntA("AITarget", "IdleIncludeSoldiers", 0, g_ini) != 0;
    if (cfg.idleSec) mod_log("[設定] 敵が近くにいるのに %d 秒 立ったままの%sに 相手を選び直させる", cfg.idleSec, cfg.idleAll ? "武将・兵" : "武将");
    {   char t[64]; double v;   /* (243) */
        GetPrivateProfileStringA("AITarget", "EscortNearRange", "0", t, sizeof(t), g_ini);
        v = atof(t); if (v < 0 || v > 5000) v = 0;
        escNearR = (float)v;
        if (cfg.aiNearest && v > 0) mod_log("[設定] 護衛の武将は %.0f 以内の敵の武将を狙う(それより遠い時はゲームに任せる)", v);
        ekForceOn = GetPrivateProfileIntA("AITarget", "EscortForceTarget", 0, g_ini) != 0;   /* (245) (247) 既定 0: 入れた相手はゲームがすぐ消すので 効かない */
    }
    near_player = GetPrivateProfileIntA("AITarget", "NearIncludePlayer", 1, g_ini) != 0;
    if (cfg.aiNearest && !near_player) mod_log("[設定] 一番近い敵の武将を探す時、プレイヤーは数えない(攻撃された時の仕返しはそのまま)");
    if (cfg.aiNearest) mod_log("[設定] 武将の AI は、攻撃してきた相手の次に %.0f 以内で一番近い敵の武将を狙う(近づけない時は %lu 秒で別の相手へ)", cfg.aiNearRange, near_stuckMs / 1000);
    cfg.affFlinch = GetPrivateProfileIntA("Affinity", "FlinchAtDisadvantage", 0, g_ini) != 0;
    if (cfg.affFlinch) mod_log("[設定] 相性負けでも敵が怯む(相性負けで怯まなくなる所を無くす)");
    /* [MainCamp]: 本陣が攻められたら、その軍の武将に本陣を守らせる。 */
    cfg.mcDefend[0] = GetPrivateProfileIntA("MainCamp", "AllyDefend", 0, g_ini) != 0;
    cfg.mcDefend[1] = GetPrivateProfileIntA("MainCamp", "EnemyDefend", 0, g_ini) != 0;
    cfg.mcRelease = GetPrivateProfileIntA("MainCamp", "ReleaseSeconds", 30, g_ini);
    mcReach = GetPrivateProfileIntA("MainCamp", "OnlyWhenReachable", 1, g_ini) != 0;   /* (198) */
    if (cfg.mcRelease < 0 || cfg.mcRelease > 3600) { mod_log("[エラー] [MainCamp] ReleaseSeconds は 0〜3600 で指定してください(%d)。30 にします。", cfg.mcRelease); cfg.mcRelease = 30; }
    {
        char t[64];
        GetPrivateProfileStringA("MainCamp", "Radius", "2500", t, sizeof(t), g_ini);
        cfg.mcRadius = atof(t);
        if (cfg.mcRadius < 300 || cfg.mcRadius > 20000) { mod_log("[エラー] [MainCamp] Radius は 300〜20000 で指定してください(%s)。2500 にします。", t); cfg.mcRadius = 2500; }
    }
    if (cfg.mcDefend[0] || cfg.mcDefend[1])
        mod_log("[設定] 本陣が攻められたら守る: 味方 %s / 敵 %s(攻められなくなって %d 秒で元の命令に戻す、0 = 戻さない)",
                cfg.mcDefend[0] ? "する" : "しない", cfg.mcDefend[1] ? "する" : "しない", cfg.mcRelease);
    if (cfg.mcDefend[0] || cfg.mcDefend[1]) mod_log("[設定] 本陣の近く = %.0f 以内に敵の武将がいる時", cfg.mcRadius);
    cfg.mcNoFight = GetPrivateProfileIntA("MainCamp", "NoFightOnWay", 1, g_ini) != 0;
    if ((cfg.mcDefend[0] || cfg.mcDefend[1]) && cfg.mcNoFight) mod_log("[設定] 本陣へ戻る途中の武将は、本陣から %.0f 以内に入るまで戦わない", cfg.mcRadius);
    /* [AutoBattle]: キーやパッドのボタンで、プレイヤーの操作を AI に任せる */
    cfg.abEnable = GetPrivateProfileIntA("AutoBattle", "Enable", 0, g_ini) != 0;
    cfg.abKeyOn = GetPrivateProfileIntA("AutoBattle", "KeyOn", 0x77, g_ini);
    cfg.abKeyOff = GetPrivateProfileIntA("AutoBattle", "KeyOff", 0x79, g_ini);
    {
        char t[64];
        GetPrivateProfileStringA("AutoBattle", "PadButtons", "0", t, sizeof(t), g_ini);
        cfg.abPad = (DWORD)strtoul(t, NULL, 0);
    }
    abBlock = GetPrivateProfileIntA("AutoBattle", "BlockPad", 1, g_ini) != 0;
    cfg.abAiType = GetPrivateProfileIntA("AutoBattle", "AiType", -1, g_ini);
    {   /* (386) [AutoBattle] DamageScale: オートバトル中に プレイヤーが与えるダメージの倍率(1 つ = 全部へ / 2 つ = 武将へ,兵・兵長へ) */
        char t[64]; double a = 1, b = -1; int n;
        GetPrivateProfileStringA("AutoBattle", "DamageScale", "1", t, sizeof(t), g_ini);
        n = sscanf(t, "%lf ,%lf", &a, &b);
        if (n < 1 || !(a > 0 && a <= 100)) a = 1;
        if (n < 2 || !(b > 0 && b <= 100)) b = a;
        cfg.abDmg[0] = (float)a; cfg.abDmg[1] = (float)b;
        if (a != 1 || b != 1) mod_log("[設定] (386) オートバトル中のプレイヤーの与えるダメージ: 武将へ %.2f 倍 / 兵・兵長へ %.2f 倍", a, b);
    }
    cfg.abAiRow = GetPrivateProfileIntA("AutoBattle", "AiRow", -1, g_ini);
    cfg.abUnstuck = GetPrivateProfileIntA("AutoBattle", "Unstuck", 1, g_ini) != 0;
    cfg.abSideMs = GetPrivateProfileIntA("AutoBattle", "UnstuckSideMs", 2000, g_ini);
    if (cfg.abSideMs < 200 || cfg.abSideMs > 10000) cfg.abSideMs = 2000;
    cfg.abJumpMs = GetPrivateProfileIntA("AutoBattle", "UnstuckJumpMs", 2000, g_ini);
    if (cfg.abJumpMs < 0 || cfg.abJumpMs > 10000) cfg.abJumpMs = 2000;
    usAtk = GetPrivateProfileIntA("AutoBattle", "UnstuckAttack", 0, g_ini);   /* (198) 0 なし / 1 横へずれる間 / 2 ジャンプの間 / 3 両方 */
    usJumpIv = GetPrivateProfileIntA("AutoBattle", "UnstuckJumpInterval", 300, g_ini);   /* (206) ジャンプを押す間隔(0.15 秒押す) */
    if (usJumpIv < 300 || usJumpIv > 5000) usJumpIv = 300;
    if (usJumpIv != 300) mod_log("[設定] 引っかかり: ジャンプを押す間隔 %d ミリ秒", usJumpIv);
    {   /* (216) [AI] ReactGuard…: 相手(狙っている敵)が攻撃を始めたら 種類ごとの確率でガード。種類 = 動きの記録 +0x10(357 の招式类型) */
        static const char *rk[8] = {NULL, "ReactGuardNormal", "ReactGuardCharge", "ReactGuardSwitch", NULL, NULL, "ReactGuardEX", "ReactGuardStorm"};
        int k8;
        rgOn = 0;
        for (k8 = 0; k8 < 8; k8++) {
            rgPct[k8] = rk[k8] ? GetPrivateProfileIntA("AI", rk[k8], 0, g_ini) : 0;
            if (rgPct[k8] < 0) rgPct[k8] = 0;
            if (rgPct[k8] > 100) rgPct[k8] = 100;
            if (rgPct[k8]) rgOn = 1;
        }
        rgRange = GetPrivateProfileIntA("AI", "ReactGuardRange", 600, g_ini);
        rgMs = GetPrivateProfileIntA("AI", "ReactGuardMs", 700, g_ini);
        if (rgRange < 100 || rgRange > 3000) rgRange = 600;
        if (rgMs < 100 || rgMs > 5000) rgMs = 700;
        if (rgOn) mod_log("[設定] 相手の攻撃にガード: 通常 %d / チャージ %d / 武器切り替え %d / EX %d / 暴風連撃 %d %%、%d 以内、%d ミリ秒",
                          rgPct[1], rgPct[2], rgPct[3], rgPct[6], rgPct[7], rgRange, rgMs);
        rfPct[0] = GetPrivateProfileIntA("AI", "ReactAfterJump", 0, g_ini);   /* (221) ガードの後の行動 */
        rfPct[1] = GetPrivateProfileIntA("AI", "ReactAfterCombo", 0, g_ini);
        for (k8 = 0; k8 < 2; k8++) { if (rfPct[k8] < 0) rfPct[k8] = 0; if (rfPct[k8] > 100) rfPct[k8] = 100; }
        if (rfPct[0] + rfPct[1] > 100) rfPct[1] = 100 - rfPct[0];
        rfComboMs = GetPrivateProfileIntA("AI", "ReactComboMs", 2500, g_ini);
        rfComboRange = GetPrivateProfileIntA("AI", "ReactComboRange", 300, g_ini);
        if (rfComboMs < 300 || rfComboMs > 10000) rfComboMs = 2500;
        if (rfComboRange < 50 || rfComboRange > 3000) rfComboRange = 300;
        if (rgOn && (rfPct[0] || rfPct[1])) mod_log("[設定] ガードの後: ジャンプ攻撃 %d %% / 近づいてコンボ %d %%(%d ミリ秒、%d 以内で攻撃)", rfPct[0], rfPct[1], rfComboMs, rfComboRange);
    }
    ukFace = GetPrivateProfileIntA("Target", "UkemiFace", 0, g_ini) ? 1 : 0;
    {   int v = GetPrivateProfileIntA("Target", "FaceMinDistance", 150, g_ini); if (v < 0 || v > 2000) v = 150; faceMinD = (float)v; }   /* (390) */   /* (208) 受身をとったら相手の方を向く(自分・敵・味方) */
    ukFaceMs = GetPrivateProfileIntA("Target", "UkemiFaceMs", 1000, g_ini);   /* (213) 受身の後も この間 向き続ける(空中攻撃の向き) */
    if (ukFaceMs < 0 || ukFaceMs > 5000) ukFaceMs = 1000;
    ukFaceMsPl = GetPrivateProfileIntA("Target", "UkemiFacePlayerMs", 0, g_ini);   /* (274) プレイヤーの受身の後の向き続ける時間(既定 0 = 受身の間だけ。移動・攻撃が引っ張られるため) */
    if (ukFaceMsPl < 0 || ukFaceMsPl > 5000) ukFaceMsPl = 0;
    {   char t8[32];   /* (274) [Target] LockCamera: ターゲット中 カメラを相手の方へ向け続ける(上に飛んだら見上げる) */
        lcOn = GetPrivateProfileIntA("Target", "LockCamera", 0, g_ini);   /* (279) 1 = 横と縦 / 2 = 縦だけ */
        if (lcOn < 0 || lcOn > 3) lcOn = 0;
        lcAirH = GetPrivateProfileIntA("Target", "LockCameraAirHeight", 150, g_ini);   /* (280) */
        if (lcAirH < 0 || lcAirH > 5000) lcAirH = 150;
        GetPrivateProfileStringA("Target", "LockCameraSpeed", "0.15", t8, sizeof(t8), g_ini); lcSpeed = atof(t8);
        if (!(lcSpeed > 0.0 && lcSpeed <= 1.0)) lcSpeed = 0.15;
        GetPrivateProfileStringA("Target", "LockCameraLookUp", "0.7", t8, sizeof(t8), g_ini); lcUp = atof(t8);
        if (!(lcUp >= 0.0 && lcUp <= 2.0)) lcUp = 0.7;
        lcMin = GetPrivateProfileIntA("Target", "LockCameraMinDist", 200, g_ini);
        if (lcMin < 0 || lcMin > 5000) lcMin = 200;
        if (lcOn) mod_log("[設定] (274) ターゲット中 カメラを相手へ向ける(速さ %.2f、見上げ %.2f、近すぎる %d)", lcSpeed, lcUp, lcMin);
    }
    mpOn = GetPrivateProfileIntA("Debug", "MarriageProbe", 0, g_ini) != 0;   /* (274) 結婚の調べ */
    rn_config();   /* (288) */
    raid_config();   /* (347) */
    sr_config();   /* (354) */
    {   char t8[32]; double v8;
        GetPrivateProfileStringA("AI", "AirEscapeSeconds", "0", t8, sizeof(t8), g_ini);   /* (208) この秒数 空中でやられ続けたら 受身 → 空中無双 */
        v8 = atof(t8); aeMs = (v8 > 0 && v8 <= 60) ? (int)(v8 * 1000) : 0; }
    aeMusou = GetPrivateProfileIntA("AI", "AirEscapeMusou", 1, g_ini) ? 1 : 0;
    aePlayer = GetPrivateProfileIntA("AI", "AirEscapePlayer", 0, g_ini) ? 1 : 0;
    aeGapMs = GetPrivateProfileIntA("AI", "AirEscapeGapMs", 2000, g_ini);   /* (214) この間 空中を見なければ数え直す */
    if (aeGapMs < 200 || aeGapMs > 10000) aeGapMs = 2000;
    {   char t9[32]; double v9;   /* (214) [Target] TurnSpeed: 体の向きを変える速さ(全員、+638CF0 の 0.5 / 10 / 5 度の定数)の倍率 */
        GetPrivateProfileStringA("Target", "TurnSpeed", "1", t9, sizeof(t9), g_ini); v9 = atof(t9);
        turnMul = (v9 > 0 && v9 <= 20) ? v9 : 1.0;
        turnK[0] = 0.008726646192371845 * turnMul; turnK[1] = 0.1745329201221466 * turnMul; turnK[2] = 0.0872664600610733 * turnMul;
        if (turnMul != 1.0) mod_log("[設定] 向きを変える速さ ×%.2f(全員)", turnMul); }
    if (ukFace) mod_log("[設定] 受身をとったら相手の方を向く");
    if (aeMs) mod_log("[設定] 空中でやられ続けて %d ミリ秒で受身できるようにする(武将%s)%s", aeMs, aePlayer ? "・プレイヤー" : "", aeMusou ? "、受身の後に空中無双" : "");
    gmSide = GetPrivateProfileIntA("AI", "GuardMoveSide", 0, g_ini);   /* (207) ガードしたまま 横へ回る確率 % */
    gmBack = GetPrivateProfileIntA("AI", "GuardMoveBack", 0, g_ini);   /* (207) ガードしたまま 下がる確率 % */
    gmMs = GetPrivateProfileIntA("AI", "GuardMoveMs", 1500, g_ini);    /* (207) 1 回のガードで動く長さ */
    if (gmSide < 0 || gmSide > 100) gmSide = 0;
    if (gmBack < 0 || gmBack > 100 - gmSide) gmBack = 100 - gmSide;
    if (gmMs < 100 || gmMs > 10000) gmMs = 1500;
    if (gmSide || gmBack) mod_log("[設定] ガードしたまま動く: 横 %d %% / 下がる %d %%、%d ミリ秒", gmSide, gmBack, gmMs);
    usFwdMs = GetPrivateProfileIntA("AutoBattle", "UnstuckForwardMs", 0, g_ini);   /* (205) 横へずれた後 斜め前(45 度)へ歩く長さ */
    if (usFwdMs < 0 || usFwdMs > 10000) usFwdMs = 0;
    msKeep = GetPrivateProfileIntA("AutoBattle", "MusouKeep", 0, g_ini);   /* (205) オートの間 無双ゲージをこの本数より減らさない */
    if (msKeep < 0 || msKeep > 4) msKeep = 0;
    hzMs = GetPrivateProfileIntA("AI", "AvoidMusouMs", 0, g_ini);          /* (205) 相手が無双を出してからこの間 近づかない */
    hzRange = GetPrivateProfileIntA("AI", "AvoidMusouRange", 600, g_ini);
    hzGuard = GetPrivateProfileIntA("AI", "AvoidGuard", 50, g_ini);         /* 下がる代わりにガードする確率 % */
    hzHits = GetPrivateProfileIntA("AI", "AvoidHits", 0, g_ini);            /* 2 秒の間にこの回数当たったら下がる(0 = 使わない) */
    hzRetreatMs = GetPrivateProfileIntA("AI", "AvoidRetreatMs", 1500, g_ini);
    if (hzMs < 0 || hzMs > 10000) hzMs = 0;
    if (hzRange < 100 || hzRange > 3000) hzRange = 600;
    if (hzGuard < 0 || hzGuard > 100) hzGuard = 50;
    if (hzHits < 0 || hzHits > 20) hzHits = 0;
    if (hzRetreatMs < 200 || hzRetreatMs > 10000) hzRetreatMs = 1500;
    if (usFwdMs) mod_log("[設定] 引っかかり: 横へずれた後 斜め前へ %d ミリ秒 歩く", usFwdMs);
    if (msKeep) mod_log("[設定] オートの間 無双ゲージを %d 本より減らさない", msKeep);
    if (hzMs || hzHits) mod_log("[設定] 無双・続く攻撃を避ける: 無双から %d ミリ秒・%d 以内 / %d 回当たったら %d ミリ秒 下がる(ガード %d %%)", hzMs, hzRange, hzHits, hzRetreatMs, hzGuard);
    if (usAtk < 0 || usAtk > 3) usAtk = 0;
    {   /* (198) [AI] CloseIdle*: プレイヤーのすぐ近くで何もしない敵の武将に 行動を出させる */
        static const char *ck[5] = {"CloseIdleGuard", "CloseIdleAttack", "CloseIdleCharge", "CloseIdleJump", "CloseIdleMove"};
        int i2, sum = 0;
        ciMs = GetPrivateProfileIntA("AI", "CloseIdleMs", 0, g_ini);
        if (ciMs < 0 || ciMs > 20000) ciMs = 0;
        ciRange = GetPrivateProfileIntA("AI", "CloseIdleRange", 400, g_ini);
        if (ciRange < 50 || ciRange > 3000) ciRange = 400;
        for (i2 = 0; i2 < 5; i2++) { ciPct[i2] = GetPrivateProfileIntA("AI", ck[i2], 20, g_ini); if (ciPct[i2] < 0) ciPct[i2] = 0; if (sum + ciPct[i2] > 100) ciPct[i2] = 100 - sum; sum += ciPct[i2]; }
        if (ciMs) mod_log("[設定] プレイヤーから %d 以内で %d ミリ秒 何もしない敵の武将に: ガード %d / 攻撃 %d / チャージ %d / ジャンプ %d / 移動 %d %%", ciRange, ciMs, ciPct[0], ciPct[1], ciPct[2], ciPct[3], ciPct[4]);
        ghMs[0] = GetPrivateProfileIntA("AI", "AllyGuardHoldMs", 0, g_ini);   /* (198) ガードを解くまでの遅れ */
        ghMs[1] = GetPrivateProfileIntA("AI", "EnemyGuardHoldMs", 0, g_ini);
        for (i2 = 0; i2 < 2; i2++) if (ghMs[i2] < 0 || ghMs[i2] > 5000) ghMs[i2] = 0;
        if (ghMs[0] || ghMs[1]) mod_log("[設定] ガードを解くまでの遅れ: 味方の武将 %d / 敵の武将 %d ミリ秒", ghMs[0], ghMs[1]);
        gxMs[0] = GetPrivateProfileIntA("AI", "GuardMaxMsAlly", 0, g_ini);   /* (276) */
        gxMs[1] = GetPrivateProfileIntA("AI", "GuardMaxMsEnemy", 0, g_ini);
        gxBreakMs = GetPrivateProfileIntA("AI", "GuardBreakMs", 1500, g_ini);
        for (i2 = 0; i2 < 2; i2++) if (gxMs[i2] < 0 || gxMs[i2] > 60000) gxMs[i2] = 0;
        if (gxBreakMs < 100 || gxBreakMs > 10000) gxBreakMs = 1500;
        if (gxMs[0] || gxMs[1]) mod_log("[設定] (276) ガードし続けるのを止める: 味方 %d / 敵 %d ミリ秒続いたら %d ミリ秒 攻撃", gxMs[0], gxMs[1], gxBreakMs);
        if (usAtk) mod_log("[設定] 引っかかりを抜ける間に通常攻撃も出す(%s)", usAtk == 1 ? "横へずれる間" : usAtk == 2 ? "ジャンプの間" : "両方");
    }
    {   /* (90) BlockAiBits: オートの間、AI が出してもプレイヤーには入れないボタンのビット(0〜63、カンマ区切り) */
        char t[128], *q;
        GetPrivateProfileStringA("AutoBattle", "BlockAiBits", "", t, sizeof(t), g_ini);
        for (q = t; *q; ) {
            char *e;
            long b = strtol(q, &e, 10);
            if (e == q) { q++; continue; }
            if (b >= 0 && b < 32) abMaskLo &= ~(1u << b);
            else if (b >= 32 && b < 64) abMaskHi &= ~(1u << (b - 32));
            q = e;
        }
    }
    {   /* (91) UnstuckSeconds: 引っかかりを調べる長さ(秒、1〜10、既定 2.5) */
        char t[32];
        double v;
        GetPrivateProfileStringA("AutoBattle", "UnstuckSeconds", "2.5", t, sizeof(t), g_ini);
        v = atof(t);
        if (v < 1.0 || v > 10.0) { mod_log("[エラー] [AutoBattle] UnstuckSeconds は 1〜10 で指定してください(%s)。2.5 にします。", t); v = 2.5; }
        cfg.abStuckMs = (int)(v * 1000);
    }
    {   /* (93→94) [Conquest] 経験値の倍率(0〜100、1 = ゲーム本来)。(94) 名前を ExpCommand / ExpMission に(古い ExpRequest / ExpOther も読む) */
        static const char *k[3] = {"ExpBattle", "ExpMission", "ExpCommand"}, *old[3] = {NULL, "ExpRequest", "ExpOther"};   /* (96) 1 と 2 の中身を入れ替え(ユーザーの確認) */
        int j;
        for (j = 0; j < 3; j++) {
            char t[32];
            GetPrivateProfileStringA("Conquest", k[j], "", t, sizeof(t), g_ini);
            if (!t[0] && old[j]) GetPrivateProfileStringA("Conquest", old[j], "", t, sizeof(t), g_ini);
            if (!t[0]) strcpy(t, "1");
            cfg.expMul[j] = atof(t);
            if (cfg.expMul[j] < 0 || cfg.expMul[j] > 100) { mod_log("[エラー] [Conquest] %s は 0〜100 で指定してください(%s)。1 にします。", k[j], t); cfg.expMul[j] = 1; }
        }
        cfg.expCmdRand = GetPrivateProfileIntA("Conquest", "ExpCommandRandom", 0, g_ini);
        if (cfg.expCmdRand < 0 || cfg.expCmdRand > 100) { mod_log("[エラー] [Conquest] ExpCommandRandom は 0〜100 で指定してください(%d)。0 にします。", cfg.expCmdRand); cfg.expCmdRand = 0; }
        cfg.expBatRand = GetPrivateProfileIntA("Conquest", "ExpBattleRandom", 0, g_ini);
        if (cfg.expBatRand < 0 || cfg.expBatRand > 100) { mod_log("[エラー] [Conquest] ExpBattleRandom は 0〜100 で指定してください(%d)。0 にします。", cfg.expBatRand); cfg.expBatRand = 0; }
        {   /* (164) 自分以外の武将の成長(経験値)の倍率。Ally = 自分の国の武将、Enemy = それ以外(他国・在野) */
            static const char *gk[2] = {"AllyGrowth", "EnemyGrowth"};
            for (j = 0; j < 2; j++) {
                char t[32];
                GetPrivateProfileStringA("Conquest", gk[j], "1", t, sizeof(t), g_ini);
                cfg.growMul[j] = atof(t);
                if (cfg.growMul[j] < 0 || cfg.growMul[j] > 100) { mod_log("[エラー] [Conquest] %s は 0〜100 で指定してください(%s)。1 にします。", gk[j], t); cfg.growMul[j] = 1; }
            }
            {   /* (182) 戦場から帰った時に足される疲労。FatigueAdd = 固定の量(-1 = 使わない)、FatigueMul = 倍率 */
                char t[32];
                GetPrivateProfileStringA("Conquest", "FatigueMul", "1", t, sizeof(t), g_ini);
                fatMul = (float)atof(t);
                if (fatMul < 0 || fatMul > 100) { mod_log("[エラー] [Conquest] FatigueMul は 0〜100 で指定してください(%s)。1 にします。", t); fatMul = 1; }
                fatFix = GetPrivateProfileIntA("Conquest", "FatigueAdd", -1, g_ini);
                if (fatFix > 100) fatFix = 100;
                if (fatFix < -1) fatFix = -1;
                {   /* (186) 疲労で下がる能力の割合(%)。FatigueStat = 重い,中,軽い(+7782E0、ゲーム 70,80,90)、FatigueStat2 = 重い・軽い,中(+777600、ゲーム 50,70) */
                    static const char *ks[2] = {"FatigueStat", "FatigueStat2"};
                    int j2, b0[2] = {0, 3}, nn[2] = {3, 2};
                    for (j2 = 0; j2 < 2; j2++) {
                        char t2[64], *q2 = t2; int k2;
                        GetPrivateProfileStringA("Conquest", ks[j2], "", t2, sizeof(t2), g_ini);
                        for (k2 = 0; k2 < nn[j2] && *q2; k2++) {
                            int x = atoi(q2);
                            if (x >= 0 && x <= 100) fatPct[b0[j2] + k2] = x;
                            else mod_log("[エラー] [Conquest] %s の値は 0〜100 で(%d)", ks[j2], x);
                            while (*q2 && *q2 != ',') q2++;
                            if (*q2 == ',') q2++;
                        }
                    }
                    if (fatPct[0] >= 0 || fatPct[1] >= 0 || fatPct[2] >= 0 || fatPct[3] >= 0 || fatPct[4] >= 0)
                        mod_log("[設定] 疲労で下がった時の能力: %d / %d / %d %%、%d / %d %%(-1 = ゲームのまま)", fatPct[0], fatPct[1], fatPct[2], fatPct[3], fatPct[4]);
                }
                if (fatFix >= 0) mod_log("[設定] 戦場から帰った時の疲労: いつも %d 足す", (int)fatFix);
                else if (fatMul != 1) mod_log("[設定] 戦場から帰った時の疲労: %.2f 倍", fatMul);
            }
            {   /* (182) [Situation] TroopRatio: 自軍の兵力を 敵 × この値 として戦況を決める(0 = 使わない、「0.1-0.3」で乱数) */
                char t[64], *q;
                GetPrivateProfileStringA("Situation", "TroopRatio", "0", t, sizeof(t), g_ini);
                situR[0] = situR[1] = atof(t);
                q = strchr(t + 1, '-');
                if (q) situR[1] = atof(q + 1);
                if (situR[0] < 0 || situR[1] < situR[0] || situR[1] > 10) { mod_log("[エラー] [Situation] TroopRatio は 0〜10 で指定してください(%s)。使いません。", t); situR[0] = situR[1] = 0; }
                if (situR[1] > 0) mod_log("[設定] 戦況: 自軍の兵力を 敵 × %.2f〜%.2f として計算する", situR[0], situR[1]);
            }
            cfg.xpProbe = GetPrivateProfileIntA("Debug", "ExpProbe", 0, g_ini);   /* (165) */
            cfg.armyProbe = GetPrivateProfileIntA("Debug", "ArmyProbe", 0, g_ini);   /* (168) */
            cfg.bpOn = GetPrivateProfileIntA("Debug", "BattleProbe", 0, g_ini);   /* (181) */
            gwMode = GetPrivateProfileIntA("Debug", "WatchWrite", 0, g_ini);   /* (183) */
            boOn = GetPrivateProfileIntA("Debug", "BaseOwnerProbe", 0, g_ini) != 0;   /* (264) */
            gwResetKey = GetPrivateProfileIntA("Debug", "WatchResetKey", 0x76, g_ini);   /* (267) */
            camColCfg = GetPrivateProfileIntA("Camera", "WallCollision", 1, g_ini);   /* (265) */
            saProbe = GetPrivateProfileIntA("Debug", "StratagemAIProbe", 0, g_ini) != 0;   /* (271) */
            {   int k2; static const char *bk[2] = {"BaseRaidCount", "BaseSeizeCount"};   /* (266) 拠点急襲 / 拠点占拠で取る拠点の数 */
                for (k2 = 0; k2 < 2; k2++) {
                    int v = GetPrivateProfileIntA("StratagemAI", bk[k2], 1, g_ini);
                    if (v < 1) v = 1; if (v > 19) v = 19;
                    brN[k2] = (DWORD)v;
                }
                if (brN[0] != 1 || brN[1] != 1) mod_log("[設定] 拠点急襲で %lu 拠点 / 拠点占拠で %lu 拠点を取る", brN[0], brN[1]);
            }
            {   /* (387) [StratagemAI] AlliesOnly=種類,…: 味方にも効く秘計(+32 = 1)を 使った武将の部隊には掛けない(自分以外の味方だけ) */
                char t[256], *q; int k2;
                for (k2 = 0; k2 < 0x70; k2++) stSelfEx[k2] = 0;
                GetPrivateProfileStringA("StratagemAI", "AlliesOnly", "", t, sizeof(t), g_ini);
                for (q = t; *q; ) {
                    char *e2; long ty = strtol(q, &e2, 10);
                    if (e2 == q) { q++; continue; }
                    q = e2;
                    if (ty >= 0 && ty < 0x70) { stSelfEx[ty] = 1; stSelfOn = 1; mod_log("[設定] (387) 秘計 %ld は 使った武将の部隊には掛けない(自分以外の味方だけ)", ty); }
                }
            }
            {   /* (270) [StratagemAI] SummonCount=種類:数,…(召集の効果 49 を その秘計で何回行うか、1〜6) */
                char t[256], *q; int k2;
                for (k2 = 0; k2 < 0x70; k2++) smTab[k2] = 1;
                GetPrivateProfileStringA("StratagemAI", "SummonCount", "", t, sizeof(t), g_ini);
                for (q = t; *q; ) {
                    char *e2; long ty = strtol(q, &e2, 10), n;
                    if (e2 == q) { q++; continue; }
                    q = e2;
                    if (*q != ':') continue;
                    n = strtol(q + 1, &e2, 10); q = e2;
                    if (ty >= 0 && ty < 0x70 && n >= 1 && n <= 6) { smTab[ty] = (DWORD)n; if (n > 1) smOn = 1; mod_log("[設定] 秘計 %ld の召集で %ld 人呼ぶ", ty, n); }
                }
            }
            camColOff = camColCfg == 0;
            camGndOff = GetPrivateProfileIntA("Camera", "TerrainCollision", 1, g_ini) == 0;   /* (268) */
            if (camGndOff) mod_log("[設定] カメラを回す時の 地形(壁)の高さの判定を切る");
            if (camColOff) mod_log("[設定] カメラの壁の当たり判定を切る");
            cfg.sqProbe = GetPrivateProfileIntA("Debug", "SquadProbe", 0, g_ini);   /* (190) */
            dpOn = GetPrivateProfileIntA("Debug", "DemoProbe", 0, g_ini) != 0;   /* (199) */
            pdOn = GetPrivateProfileIntA("Debug", "DumpPersons", 0, g_ini);   /* (204) (274) 2 = 人の表 0x48・武将の記録 0xD4 も 16 進で */
            dtOn = GetPrivateProfileIntA("Debug", "DumpText", 0, g_ini);      /* (215) (294) 2 = 全部の文の表を DW8E_TextAll.txt に */
            tsOn = GetPrivateProfileIntA("Debug", "TextSeen", 0, g_ini) != 0;   /* (294) 使われた文を DW8E_TextSeen.txt に */
            {   char ft1[8]; GetPrivateProfileStringA("Debug", "FindText", "", ft1, sizeof(ft1), g_ini); ftOn = ft1[0] != 0; }   /* (295) */
            apOn = GetPrivateProfileIntA("Debug", "AtkProbe", 0, g_ini) != 0;      /* (209) */
            {   char t2[256], *q; double v2;   /* (212) [AtkRange] 空中チャージ攻撃(ATK の記録 lp0 bit0)の 効果技の範囲 lp54 横 / lp56 縦 の倍率 */
                GetPrivateProfileStringA("AtkRange", "AirChargeWidth", "1", t2, sizeof(t2), g_ini); v2 = atof(t2); acW = (v2 > 0 && v2 <= 20) ? v2 : 1.0;
                GetPrivateProfileStringA("AtkRange", "AirChargeHeight", "1", t2, sizeof(t2), g_ini); v2 = atof(t2); acH = (v2 > 0 && v2 <= 20) ? v2 : 1.0;
                (void)q;
                if (acW != 1.0 || acH != 1.0) mod_log("[設定] 空中攻撃の効果の範囲: 横 ×%.2f / 縦 ×%.2f", acW, acH);
            }
            rsOn = GetPrivateProfileIntA("Mod", "RandomSeed", 1, g_ini) != 0;   /* (203) */
            {   LARGE_INTEGER q; QueryPerformanceCounter(&q); srand((unsigned)(q.QuadPart ^ GetTickCount() ^ GetCurrentProcessId())); }
            {   static const char *ak[3] = {"AggressivePlayer", "AggressiveAlly", "AggressiveEnemy"};   /* (200) */
                int j7;
                for (j7 = 0; j7 < 3; j7++) { agPct[j7] = GetPrivateProfileIntA("AI", ak[j7], 0, g_ini); if (agPct[j7] < 0) agPct[j7] = 0; if (agPct[j7] > 100) agPct[j7] = 100; }
                if (agPct[0] || agPct[1] || agPct[2]) mod_log("[設定] デモの AI と同じく 様子見をしない確率: プレイヤー(オート)%d / 味方の武将 %d / 敵の武将 %d %%", agPct[0], agPct[1], agPct[2]);
                demoSec = GetPrivateProfileIntA("Debug", "DemoSeconds", 0, g_ini);   /* (200) デモプレイの長さ(秒、0 = ゲームのまま 60) */
                if (demoSec < 0 || demoSec > 3600) demoSec = 0;
                if (demoSec) mod_log("[設定] デモプレイの長さ %d 秒", demoSec);
            }
            wpnOn = GetPrivateProfileIntA("Chaos", "RandomWeapon", 0, g_ini) != 0;   /* (194) */
            wpnTier = GetPrivateProfileIntA("Chaos", "RandomWeaponTier", 3, g_ini);
            if (wpnTier < 1 || wpnTier > 10) wpnTier = 3;
            if (wpnOn) mod_log("[設定] 戦場に入る時に 2 本の武器をランダムに(種類ごとに %d 番目の武器、天地人はランダム)", wpnTier);
            {   /* (192) [Mod] EnemyOfficerEscortSize / EnemyBaseEscortSize / EnemyRoamingEscortSize: 敵の随伴の部隊の人数の倍率(1 部隊 30 人まで) */
                static const char *ek[3] = {"EnemyOfficerEscortSize", "EnemyBaseEscortSize", "EnemyRoamingEscortSize"};
                int j4;
                for (j4 = 0; j4 < 3; j4++) {
                    char t[32];
                    GetPrivateProfileStringA("Mod", ek[j4], "1", t, sizeof(t), g_ini);
                    escMul[j4] = atof(t);
                    if (escMul[j4] < 0.1 || escMul[j4] > 10) { mod_log("[エラー] [Mod] %s は 0.1〜10 で(%s)。1 にします。", ek[j4], t); escMul[j4] = 1; }
                }
                escLimit = GetPrivateProfileIntA("Mod", "EscortSizeLimit", 80, g_ini);   /* (196) */
                if (escLimit < 0 || escLimit > 150) escLimit = 80;
                if (escMul[0] != 1 || escMul[1] != 1 || escMul[2] != 1)
                    mod_log("[設定] 敵の随伴の人数: 武将 ×%.2f / 拠点兵長 ×%.2f / 遊撃隊長 ×%.2f(1 部隊 30 人まで、戦場の人数 %d まで)", escMul[0], escMul[1], escMul[2], escLimit);
            }
            if (gwMode < 0 || gwMode > 12) gwMode = 0;   /* (303) 12 = プレイヤーの情報の 配偶者 +0x229A / 義兄弟 +0x229C〜 を読む所・書く所 */   /* (290) 11 = 増援 TypeID 29 の 武将 +0x64 / 枠 +0x1C / 状態 +0x18 と TypeID 9 の 武将 +0x64 */   /* (277) 10 = プレイヤーの性別(武将の記録 +0x13)を読む所 */   /* (263) 7 / 8 を足したのに 6 までで切っていた */   /* (253) 6 = プレイヤーのキャラの物 +0x40C / +0x45C(今の武器)に書く所 */   /* (240) 5 = 一番多い組の 最初と最後の隊員の 600 番 +0x24 / +0x28 に書く所 */   /* (239) 4 = 近くの敵の拠点の兵の組の +0x110 / +0x114 / +0x118 / +0x120 */   /* (184) 0 以外 = 疲労と拠点の持ち主 */
            cfg.fpOn[0] = GetPrivateProfileIntA("FreeMode", "RandomUnique", 1, g_ini) != 0;   /* (169) */
            cfg.fpOn[1] = GetPrivateProfileIntA("FreeMode", "RandomGeneric", 1, g_ini) != 0;
            cfg.fpOn[2] = GetPrivateProfileIntA("FreeMode", "RandomCustom", 1, g_ini) != 0;
            cfg.frqOn = GetPrivateProfileIntA("FreeMode", "RequestOfficer", 0, g_ini) != 0;   /* (172) */
            cfg.fsStage = GetPrivateProfileIntA("FreeMode", "AttackStage", -1, g_ini);   /* (174) */
            cfg.fsType = GetPrivateProfileIntA("FreeMode", "AttackType", 1, g_ini);
            if (cfg.fsStage > 0xB3 || (cfg.fsStage > 23 && cfg.fsStage != 28 && cfg.fsStage != 29 && (cfg.fsStage < 140 || cfg.fsStage > 149))) cfg.fsStage = -1;   /* (178) */
            if (cfg.fsStage >= 0) mod_log("[設定] 試験: フリーモードの戦い(種類 %d)の戦場の番号を %d にする", cfg.fsType, cfg.fsStage);
            cfg.frqPick[0] = GetPrivateProfileIntA("FreeMode", "RequestUnique", 0, g_ini) != 0;
            cfg.frqPick[1] = GetPrivateProfileIntA("FreeMode", "RequestGeneric", 0, g_ini) != 0;
            cfg.frqPick[2] = GetPrivateProfileIntA("FreeMode", "RequestCustom", 1, g_ini) != 0;
            if (cfg.frqOn) mod_log("[設定] フリーモードの依頼戦の旅団長を差し替える(無双武将 %d / 汎用武将 %d / エディット武将 %d)", cfg.frqPick[0], cfg.frqPick[1], cfg.frqPick[2]);
            if (!cfg.fpOn[0] || !cfg.fpOn[1] || !cfg.fpOn[2])
                mod_log("[設定] フリーモードのランダム設定の候補: 無双武将 %s / 汎用武将 %s / エディット武将 %s", cfg.fpOn[0] ? "入れる" : "入れない", cfg.fpOn[1] ? "入れる" : "入れない", cfg.fpOn[2] ? "入れる" : "入れない");
            if (cfg.growMul[0] != 1 || cfg.growMul[1] != 1)
                mod_log("[設定] 自分以外の武将の成長(経験値)の倍率: 自分の国の武将 %.2f / 他国・在野の武将 %.2f(毎月の成長・戦場から帰った時・コマンド)", cfg.growMul[0], cfg.growMul[1]);
        }
        if (cfg.expMul[0] != 1 || cfg.expMul[1] != 1 || cfg.expMul[2] != 1 || cfg.expCmdRand || cfg.expBatRand)
            mod_log("[設定] 経験値の倍率: 戦場から帰った時 %.2f(±%d%%)/ 戦場のミッション %.2f / コマンド %.2f(±%d%%)", cfg.expMul[0], cfg.expBatRand, cfg.expMul[1], cfg.expMul[2], cfg.expCmdRand);
    }
    {   /* (97) [Conquest] 資源・金・兵力の上限(0 = ゲーム本来の 999999) */
        static const char *k[2][3] = {{"MaxSupplies", "MaxTroops", "MaxGold"}, {"EnemyMaxSupplies", "EnemyMaxTroops", "EnemyMaxGold"}};
        int a, j;
        cfg.rsCapOn = 0;
        for (a = 0; a < 2; a++)
            for (j = 0; j < 3; j++) {
                int v = GetPrivateProfileIntA("Conquest", k[a][j], 0, g_ini);
                if (v < 0 || v > 999999) { mod_log("[エラー] [Conquest] %s は 0〜999999 で指定してください(%d)。0 にします。", k[a][j], v); v = 0; }
                cfg.rsCap[a][j] = v;
                if (v) cfg.rsCapOn = 1;
            }
        if (cfg.rsCapOn) mod_log("[設定] 資源の上限: 自国 物資 %d / 兵力 %d / 金 %d、他国 物資 %d / 兵力 %d / 金 %d(0 = そのまま)",
            cfg.rsCap[0][0], cfg.rsCap[0][1], cfg.rsCap[0][2], cfg.rsCap[1][0], cfg.rsCap[1][1], cfg.rsCap[1][2]);
        cfg.rsLog = GetPrivateProfileIntA("Conquest", "ResourceLog", 0, g_ini) != 0;
        {   /* (107) 地域の損壊度の乱数の倍率・出撃枠 */
            static const char *kn[2][2] = {{"TerritoryDamageMin", "TerritoryDamageMax"}, {"EnemyTerritoryDamageMin", "EnemyTerritoryDamageMax"}};
            int j, k;
            for (j = 0; j < 2; j++) {
                double *v[2] = {&cfg.tdMin[j], &cfg.tdMax[j]};
                for (k = 0; k < 2; k++) {
                    char t[64];
                    GetPrivateProfileStringA("Conquest", kn[j][k], "1", t, sizeof(t), g_ini);
                    *v[k] = atof(t);
                    if (*v[k] < 0 || *v[k] > 100) { mod_log("[エラー] [Conquest] %s は 0〜100 で(%s)。1 にします。", kn[j][k], t); *v[k] = 1; }
                }
                if (cfg.tdMax[j] < cfg.tdMin[j]) { double x = cfg.tdMin[j]; cfg.tdMin[j] = cfg.tdMax[j]; cfg.tdMax[j] = x; }
                if (cfg.tdMin[j] != 1 || cfg.tdMax[j] != 1) mod_log("[設定] %s の地域の損壊度: 増える量 × %.2f〜%.2f", j ? "他国" : "自国", cfg.tdMin[j], cfg.tdMax[j]);
            }
            cfg.sortieFix = GetPrivateProfileIntA("Conquest", "FixSortieDamage", 0, g_ini);
            ssmOn = GetPrivateProfileIntA("Conquest", "SameSexMarriage", 0, g_ini) != 0;   /* (276) 性別に関係なく 告白・結婚 */
            cfg.hideForecast = GetPrivateProfileIntA("Conquest", "HideDamageForecast", 0, g_ini);   /* (110) */
            if (cfg.hideForecast) mod_log("[設定] 地域の情報の「損害予測」を出さない");
            if (cfg.sortieFix) mod_log("[設定] 損壊した地域を攻める時、攻める側(プレイヤー)の出撃枠を減らさない(公式の不具合の修正)");
        }
        {   /* (106) 他国の侵攻の確率 */
            char t[64];
            cfg.invAbs = GetPrivateProfileIntA("Conquest", "InvasionChance", -1, g_ini);
            if (cfg.invAbs < -1 || cfg.invAbs > 100) { mod_log("[エラー] [Conquest] InvasionChance は -1 か 0〜100 で(%d)。-1 にします。", cfg.invAbs); cfg.invAbs = -1; }
            GetPrivateProfileStringA("Conquest", "InvasionChanceMul", "1", t, sizeof(t), g_ini);
            cfg.invMul = atof(t);
            if (cfg.invMul < 0 || cfg.invMul > 100) { mod_log("[エラー] [Conquest] InvasionChanceMul は 0〜100 で(%s)。1 にします。", t); cfg.invMul = 1; }
            invAbs = cfg.invAbs; invMul = (float)cfg.invMul; invMulOn = cfg.invMul != 1.0;
            if (cfg.invAbs >= 0) mod_log("[設定] 他国の侵攻の確率: 毎月 %d %%(国ごと)", cfg.invAbs);
            else if (cfg.invMul != 1.0) mod_log("[設定] 他国の侵攻の確率: ゲーム本来の確率 × %.2f", cfg.invMul);
        }
        {   /* (112) 争覇の決まった値の表 [9D0D5C] */
            static char sec[8192];
            char *p;
            int am = GetPrivateProfileIntA("Conquest", "AllianceMonths", -1, g_ini);
            int amx = GetPrivateProfileIntA("Conquest", "AllianceMonthsMax", -1, g_ini);   /* (113) 乱数の上 */
            {   char s[32]; int a1, a2;   /* (164) 「8-12」の書き方も読む */
                GetPrivateProfileStringA("Conquest", "AllianceMonths", "", s, sizeof(s), g_ini);
                if (sscanf(s, "%d - %d", &a1, &a2) == 2 && a1 >= 1) { am = a1; amx = a2; } }
            cp_n = 0;
            if (am != -1) {
                if (am < 1 || am > 255) mod_log("[エラー] [Conquest] AllianceMonths は -1 か 1〜255 で(%d)。使いません。", am);
                else {
                    if (amx != -1 && (amx < am || amx > 255)) { mod_log("[エラー] [Conquest] AllianceMonthsMax は AllianceMonths〜255 で(%d)。使いません。", amx); amx = -1; }
                    cp_amIdx = cp_n; cp_amLo = am; cp_amHi = amx > am ? amx : am;
                    cp_tab[cp_n].off = 0x18; cp_tab[cp_n].val = am * 1000; cp_n++;
                    if (cp_amHi > cp_amLo) mod_log("[設定] 同盟の期間 %d〜%d か月(乱数)", cp_amLo, cp_amHi);
                    else mod_log("[設定] 同盟の期間 %d か月", am);
                }
            }
            if (GetPrivateProfileSectionA("ConquestParam", sec, sizeof(sec), g_ini) > 0)
                for (p = sec; *p && cp_n < CP_MAX; p += strlen(p) + 1) {
                    unsigned off; int v;
                    if ((p[0] == 'P' || p[0] == 'p') && sscanf(p + 1, "%x = %d", &off, &v) == 2) {
                        if (off >= 0x400 || (off & 3)) { mod_log("[エラー] [ConquestParam] %s の場所は 0〜3FC の 4 の倍数で", p); continue; }
                        cp_tab[cp_n].off = off; cp_tab[cp_n].val = v; cp_n++;
                        mod_log("[設定] 争覇の決まった値 +%03X = %d", off, v);
                    }
                }
        }
        cfg.asOn = GetPrivateProfileIntA("AutoSave", "Enable", 0, g_ini);   /* (114) オートセーブ */
        cfg.asMonths = GetPrivateProfileIntA("AutoSave", "EveryMonths", 1, g_ini);
        cfg.asKeep = GetPrivateProfileIntA("AutoSave", "Keep", 10, g_ini);
        if (cfg.asMonths < 1 || cfg.asMonths > 120) cfg.asMonths = 1;
        if (cfg.asKeep < 0 || cfg.asKeep > 999) cfg.asKeep = 10;
        if (cfg.asOn) mod_log("[設定] オートセーブ: %d か月ごとに クイックセーブ、控えは %d 個まで", cfg.asMonths, cfg.asKeep);
        cfg.dropConq = GetPrivateProfileIntA("Drop", "ConquestDrop", 0, g_ini);   /* (130) */
        cfg.dropPct = GetPrivateProfileIntA("Drop", "DropChance", -1, g_ini);
        if (cfg.dropPct < -1 || cfg.dropPct > 100) { mod_log("[エラー] [Drop] DropChance は -1 か 0〜100 で(%d)。-1 にします。", cfg.dropPct); cfg.dropPct = -1; }
        cfg.wdropPct = GetPrivateProfileIntA("Drop", "WeaponDropChance", -1, g_ini);   /* (131) */
        if (cfg.wdropPct < -1 || cfg.wdropPct > 100) { mod_log("[エラー] [Drop] WeaponDropChance は -1 か 0〜100 で(%d)。-1 にします。", cfg.wdropPct); cfg.wdropPct = -1; }
        cfg.dropMem = GetPrivateProfileIntA("Drop", "AllMembers", 0, g_ini);
        cfg.wdConq = GetPrivateProfileIntA("Drop", "ConquestWeapon", 0, g_ini) != 0;   /* (376) */
        cfg.wdAnyKill = GetPrivateProfileIntA("Drop", "WeaponDropAnyKill", 0, g_ini) != 0;
        cfg.wdUniPct = GetPrivateProfileIntA("Drop", "UniqueWeaponDropChance", -1, g_ini);   /* (386) */
        if (cfg.wdUniPct < -1 || cfg.wdUniPct > 100) cfg.wdUniPct = -1;
        if (cfg.wdUniPct >= 0) mod_log("[設定] (386) 固有の武将が武器を落とす確率: %d %%(ゲームは いつも)", cfg.wdUniPct);
        if (cfg.dropConq < 0 || cfg.dropConq > 2) cfg.dropConq = 0;
        dropConq = (DWORD)cfg.dropConq; dropPct = cfg.dropPct; wdropPct = cfg.wdropPct; dropMembers = cfg.dropMem != 0;
        if (cfg.dropConq) mod_log("[設定] %s雑魚がアイテムを落とします", cfg.dropConq == 2 ? "どのモードの戦場でも " : "争覇の戦場でも ");
        if (cfg.wdropPct >= 0) mod_log("[設定] (376) 汎用の武将が武器を落とす確率 %d %%(ゲーム本来 10 %%。固有の武将はいつも)", cfg.wdropPct);
        if (cfg.wdConq) mod_log("[設定] (376) 争覇の戦場でも 武将が武器を落とす");
        if (cfg.wdAnyKill) mod_log("[設定] (376) 無双などで倒さなくても 武将が武器を落とす");
        if (cfg.dropMem) mod_log("[設定] 雑魚の隊の 2 人目以降もアイテムの乱数を引きます");
        if (cfg.dropPct >= 0) mod_log("[設定] 雑魚がアイテムを落とす確率 %d %%(ゲーム本来は難易度で 90 / 75 / 50 / 25 / 10 / 5 %%)", cfg.dropPct);
        {   /* (134) 武器の適正の補正 */
            static const char *keys[4] = {"Star1", "Star2", "Star3", "Star4"};
            static const char *defs[4] = {"2.5", "5", "7.5", "10"};
            int q;
            cfg.affOn = GetPrivateProfileIntA("WeaponAffinity", "Enable", 0, g_ini);
            cfg.affPlayerOnly = GetPrivateProfileIntA("WeaponAffinity", "PlayerOnly", 0, g_ini);
            for (q = 0; q < 4; q++) {
                char t[32]; double v;
                GetPrivateProfileStringA("WeaponAffinity", keys[q], defs[q], t, sizeof(t), g_ini);
                v = atof(t);
                if (v < -100 || v > 1000) { mod_log("[エラー] [WeaponAffinity] %s は -100〜1000 で(%s)。%s にします。", keys[q], t, defs[q]); v = atof(defs[q]); }
                cfg.affStar[q] = (int)(v * 100.0 + (v >= 0 ? 0.5 : -0.5));
            }
            if (cfg.affOn) mod_log("[設定] 武器の適正の攻撃の補正: ★ %.2f / ★★ %.2f / ★★★ %.2f / 天稟 %.2f(ゲーム本来は 適正の値÷10 = 2 / 5 / 7 / 10)%s",
                                   cfg.affStar[0] / 100.0, cfg.affStar[1] / 100.0, cfg.affStar[2] / 100.0, cfg.affStar[3] / 100.0,
                                   cfg.affPlayerOnly ? "、プレイヤーだけ" : "、全ての武将");
        }
        {   /* (134) 特典アイテム・装備アイテム */
            static const char *tk[3] = {"TrueHP", "TrueAttack", "TrueDefense"};
            int q;
            for (q = 0; q < 3; q++) {
                cfg.trueVal[q] = GetPrivateProfileIntA("BonusItem", tk[q], 1000, g_ini);
                if (cfg.trueVal[q] < 1 || cfg.trueVal[q] > 30000) { mod_log("[エラー] [BonusItem] %s は 1〜30000 で(%d)。1000 にします。", tk[q], cfg.trueVal[q]); cfg.trueVal[q] = 1000; }
            }
            if (cfg.trueVal[0] != 1000 || cfg.trueVal[1] != 1000 || cfg.trueVal[2] != 1000)
                mod_log("[設定] 真・朱雀翼 体力 %d / 真・白虎牙 攻撃 %d / 真・玄武甲 防御 %d(ゲーム本来は 1000)", cfg.trueVal[0], cfg.trueVal[1], cfg.trueVal[2]);
            cfg.hokouPct = GetPrivateProfileIntA("BonusItem", "HokouPercent", -1, g_ini);
            cfg.hokouTime = GetPrivateProfileIntA("BonusItem", "HokouTime", -1, g_ini);
            if (cfg.hokouPct < -1 || cfg.hokouPct > 10000) cfg.hokouPct = -1;
            if (cfg.hokouTime < -1 || cfg.hokouTime > 60000) cfg.hokouTime = -1;
            cfg.gyorinPct = GetPrivateProfileIntA("BonusItem", "GyorinPercent", -1, g_ini);
            cfg.kanshoPct = GetPrivateProfileIntA("BonusItem", "KanshoPercent", -1, g_ini);
            if (cfg.gyorinPct < -1 || cfg.gyorinPct > 10000 || cfg.gyorinPct == 0) cfg.gyorinPct = -1;
            if (cfg.kanshoPct < -1 || cfg.kanshoPct > 10000 || cfg.kanshoPct == 0) cfg.kanshoPct = -1;   /* 0 は割り算になるので使わない */
            cfg.musouBarMax = GetPrivateProfileIntA("Item", "MusouBarMax", 3, g_ini);
            if (cfg.musouBarMax < 3 || cfg.musouBarMax > 4) { mod_log("[エラー] [Item] MusouBarMax は 3 か 4 で(%d)。3 にします。", cfg.musouBarMax); cfg.musouBarMax = 3; }
            if (cfg.musouBarMax != 3) mod_log("[設定] 無双ゲージの本数の上限 %d(ゲーム本来は 3。青龍胆で 1 本増える分)", cfg.musouBarMax);
            cfg.ukemiProbe = GetPrivateProfileIntA("Item", "UkemiProbe", 0, g_ini);
            {   /* (146) ガードの二度押しでターゲット */
                char t[32];
                cfg.tgDbl = GetPrivateProfileIntA("Target", "DoubleTapGuard", 0, g_ini);
                cfg.tgDblMs = GetPrivateProfileIntA("Target", "DoubleTapMs", 350, g_ini);
                if (cfg.tgDblMs < 100 || cfg.tgDblMs > 2000) cfg.tgDblMs = 350;
                GetPrivateProfileStringA("Target", "Range", "3000", t, sizeof(t), g_ini);
                cfg.tgRange = atof(t);
                if (cfg.tgRange < 100 || cfg.tgRange > 100000) cfg.tgRange = 3000;
                tgPadBit = GetPrivateProfileIntA("Target", "GuardBit", 28, g_ini); if (tgPadBit < 0 || tgPadBit > 63) tgPadBit = 28;   /* (250) */
                if (cfg.tgDbl) mod_log("[設定] ガードを %d ミリ秒以内に 2 回押すと、%.0f 以内の一番近い敵の武将をターゲットする / 外す", cfg.tgDblMs, cfg.tgRange);
                tgBtn = GetPrivateProfileIntA("Target", "LockButton", 0, g_ini);   /* (286) 1 = 右スティック押し込み(R3)/ 2 = 左スティック押し込み(L3) */
                if (tgBtn < 0 || tgBtn > 2) tgBtn = 0;
                tgSw = GetPrivateProfileIntA("Target", "SwitchInput", 0, g_ini);   /* (286) 1 = ガード(L1)を押しながら 左スティックを下へ / (287) 2 = 右スティックを下へ */
                if (tgSw < 0 || tgSw > 2) tgSw = 0;
                if (tgBtn || tgSw) mod_log("[設定] (286) ターゲット: %s で付ける / 外す、%s で次の相手(XInput のパッド)", tgBtn == 1 ? "右スティック押し込み" : tgBtn == 2 ? "左スティック押し込み" : "(なし)", tgSw == 1 ? "ガード + 左スティック下" : tgSw == 2 ? "ガード + 右スティック下" : "(なし)");
                cfg.onlineTest = GetPrivateProfileIntA("Debug", "OnlineJoinTest", 0, g_ini) ? 1 : 0;
                cfg.onlineHost = GetPrivateProfileIntA("Debug", "OnlineHostTest", 0, g_ini) ? 1 : 0;
                if (cfg.onlineHost) mod_log("[設定] 試験: エンパイアの出陣武将の確認で、隠れたオンラインの戦闘メニュー(ホスト側)を出す");
                if (cfg.onlineTest) mod_log("[設定] 試験: メインメニューの「ギャラリー」で、隠れたオンライン参加の場面(場面 6 = COnlineJoin)を開く");
                {   /* (154) フレームの間隔・解像度 */
                    char t2[32];
                    cfg.fwPrecise = GetPrivateProfileIntA("Frame", "PreciseWait", 0, g_ini) ? 1 : 0;
                    cfg.fwStats = GetPrivateProfileIntA("Frame", "Stats", 1, g_ini) ? 1 : 0;
                    GetPrivateProfileStringA("Frame", "SpinMs", "2", t2, sizeof(t2), g_ini);
                    cfg.fwSpinMs = atof(t2);
                    if (cfg.fwSpinMs < 0 || cfg.fwSpinMs > 10) cfg.fwSpinMs = 2;
                    if (cfg.fwPrecise) mod_log("[設定] フレームの待ちを細かくする(最後の %.1f ミリ秒は空回し、ずれを貯めない)", cfg.fwSpinMs);
                    cfg.envProbe = GetPrivateProfileIntA("Weather", "Probe", 0, g_ini) ? 1 : 0;
                    GetPrivateProfileStringA("Display", "DepthOfField", "1", t2, sizeof(t2), g_ini); cfg.dofVal = atof(t2);
                    if (cfg.dofVal < 0 || cfg.dofVal > 4) cfg.dofVal = 1;
                    cfg.dofKey = GetPrivateProfileIntA("Display", "DofToggleKey", 0, g_ini);
                    if (cfg.dofKey < 0 || cfg.dofKey > 255) cfg.dofKey = 0;
                    if (cfg.dofVal != 1.0 || cfg.dofKey) mod_log("[設定] 被写界深度(ぼかし)の強さ × %.2f(0 = なし)、切り替えのキー %d(0 = なし)", cfg.dofVal, cfg.dofKey);
                    {   /* (158) 天候と昼夜を時間で変える */
                        static const char *pk[6] = {"Sunny", "Rain", "Snow", "Wind", "Storm", "Blizzard"}, *kk[6] = {"KindSunny", "KindRain", "KindSnow", "KindWind", "KindStorm", "KindBlizzard"};
                        static const int pd[6] = {50, 15, 5, 25, 0, 0}, kd[6] = {0, 2, 4, 18, 20, 5};   /* (159) 祭壇で出る種類: 晴 0 / 雨 2 / 雪 4 / 強風 18 / 嵐 20 / 吹雪 5 */
                        int q, tot = 0;
                        cfg.wxOn = GetPrivateProfileIntA("Weather", "Enable", 0, g_ini) ? 1 : 0;
                        GetPrivateProfileStringA("Weather", "WeatherMinutes", "3", t2, sizeof(t2), g_ini); cfg.wxMin = atof(t2);
                        GetPrivateProfileStringA("Weather", "DayNightMinutes", "10", t2, sizeof(t2), g_ini); cfg.dnMin = atof(t2);
                        if (cfg.wxMin < 0 || cfg.wxMin > 600) cfg.wxMin = 3;
                        if (cfg.dnMin < 0 || cfg.dnMin > 600) cfg.dnMin = 10;
                        for (q = 0; q < 6; q++) {
                            cfg.wxPct[q] = GetPrivateProfileIntA("Weather", pk[q], pd[q], g_ini); if (cfg.wxPct[q] < 0) cfg.wxPct[q] = 0; tot += cfg.wxPct[q];
                            cfg.wxKind[q] = GetPrivateProfileIntA("Weather", kk[q], kd[q], g_ini); if (cfg.wxKind[q] < 0 || cfg.wxKind[q] > 20) cfg.wxKind[q] = kd[q];
                        }
                        if (!tot) cfg.wxPct[0] = 1;
                        cfg.wxDayId = GetPrivateProfileIntA("Weather", "DayTimeId", 1, g_ini);
                        cfg.wxNightId = GetPrivateProfileIntA("Weather", "NightTimeId", 3, g_ini);
                        if (cfg.wxDayId < 0 || cfg.wxDayId > 3) cfg.wxDayId = 1;
                        if (cfg.wxNightId < 0 || cfg.wxNightId > 3) cfg.wxNightId = 3;
                        if (cfg.wxOn) mod_log("[設定] 天候を %.1f 分ごとに変える(晴 %d / 雨 %d / 雪 %d / 強風 %d / 嵐 %d / 吹雪 %d、割合で)、昼夜を %.1f 分ごとに切り替える(0 = しない、時間の番号 昼 %d / 夜 %d)",
                                              cfg.wxMin, cfg.wxPct[0], cfg.wxPct[1], cfg.wxPct[2], cfg.wxPct[3], cfg.wxPct[4], cfg.wxPct[5], cfg.dnMin, cfg.wxDayId, cfg.wxNightId);
                    }
                    cfg.resW = GetPrivateProfileIntA("Display", "Width", 0, g_ini);
                    cfg.resH = GetPrivateProfileIntA("Display", "Height", 0, g_ini);
                    if (cfg.resW < 640 || cfg.resW > 7680 || cfg.resH < 480 || cfg.resH > 4320) { if (cfg.resW || cfg.resH) mod_log("[エラー] [Display] Width / Height は 640〜7680 / 480〜4320 で(%d x %d)。使いません。", cfg.resW, cfg.resH); cfg.resW = cfg.resH = 0; }
                    if (cfg.resW) mod_log("[設定] 解像度: Config.exe の 1920x1080 を %d x %d に置き換える", cfg.resW, cfg.resH);
                }
                cfg.faceTgt = GetPrivateProfileIntA("Target", "FaceTarget", 0, g_ini);
                if (cfg.faceTgt < 0 || cfg.faceTgt > 3) cfg.faceTgt = 0;
                cfg.faceAI = GetPrivateProfileIntA("Target", "FaceTargetAI", 0, g_ini);
                if (cfg.faceAI < 0 || cfg.faceAI > 2) cfg.faceAI = 0;
                if (cfg.faceTgt) mod_log("[設定] プレイヤーはターゲットの方を向き続ける(%s)", cfg.faceTgt == 1 ? "ガード中だけ" : cfg.faceTgt == 2 ? "いつも" : "攻撃・ガード中");
                if (cfg.faceAI) mod_log("[設定] AI は相手の方を向く(%s)", cfg.faceAI == 1 ? "ガード中" : "ガード中と攻撃の時");
                if (cfg.faceAI) mod_log("[設定] プレイヤー以外の武将・兵も、ガード中は狙っている相手の方を向き続ける");
            }
            cfg.ukemiAny = GetPrivateProfileIntA("Item", "UkemiAnytime", 0, g_ini);
            {   /* (388) [Item] UkemiAddActions=動作:ミリ秒,…: 受身の行が無い やられの動作(大きく吹き飛ぶ 683 / 684、打ち上げ 111 など)に 受身の行を足す。
                   その動作に入ってから ミリ秒 たってから(上がりきった辺り)。定風珠を着けている 1P / 2P だけ */
                char t[256], *q;
                GetPrivateProfileStringA("Item", "UkemiAddActions", "", t, sizeof(t), g_ini);
                for (q = t; *q && ukAddN < 16; ) {
                    char *e2; long a = strtol(q, &e2, 10), ms = 0;
                    if (e2 == q) { q++; continue; }
                    q = e2;
                    if (*q == ':') { ms = strtol(q + 1, &e2, 10); q = e2; }
                    if (a > 0 && a < 0x10000 && ms >= 0 && ms <= 10000) { ukAddAct[ukAddN] = (DWORD)a; ukAddMs[ukAddN] = (DWORD)ms; ukAddN++; mod_log("[設定] (388) 定風珠: 動作 %ld に受身の行を足す(入って %ld ミリ秒から)", a, ms); }
                }
            }
            if (cfg.ukemiAny) mod_log("[設定] 定風珠: 空中でやられている時いつでも受身(受身の行の 条件 16・15 を真にする)");
            cfg.ukemiFix = GetPrivateProfileIntA("Item", "UkemiFixCond", -1, g_ini);
            if (cfg.ukemiFix < -1 || cfg.ukemiFix > 0x105) cfg.ukemiFix = -1;
            {   /* (138) 動作の番号の一覧(10 進か 0x、カンマ区切り) */
                char t[256], *q, *e;
                GetPrivateProfileStringA("Item", "UkemiFixActions", "", t, sizeof(t), g_ini);
                cfg.ukFixActN = 0;
                for (q = t; *q && cfg.ukFixActN < 16; ) {
                    long v;
                    while (*q == ' ' || *q == ',') q++;
                    if (!*q) break;
                    v = strtol(q, &e, 0);
                    if (e == q) break;
                    cfg.ukFixAct[cfg.ukFixActN++] = (int)v;
                    q = e;
                }
                if (cfg.ukemiFix >= 0 && cfg.ukFixActN == 0) { mod_log("[設定] 定風珠: UkemiFixActions が空なので UkemiFixCond は使いません"); cfg.ukemiFix = -1; }
            }
            if (cfg.ukemiFix >= 0) mod_log("[設定] 定風珠: 空中でやられている時に 動きの条件 %d 番を真にします(試験)", cfg.ukemiFix);
        }
        cfg.srBlock = GetPrivateProfileIntA("AutoSave", "BlockSoftReset", 0, g_ini);   /* (118) */
        if (cfg.srBlock < 0 || cfg.srBlock > 2) { mod_log("[エラー] [AutoSave] BlockSoftReset は 0〜2 で(%d)。0 にします。", cfg.srBlock); cfg.srBlock = 0; }
        srBlock = cfg.srBlock;
        if (cfg.srBlock) mod_log("[設定] ソフトリセット(Space+Delete / Start+Select)を止めます(%s)", cfg.srBlock == 1 ? "争覇の間" : "いつも");
        cfg.cmdLog = GetPrivateProfileIntA("Conquest", "CommandLog", 0, g_ini);   /* (102) */
        {   /* (102) [CommandCost] 番号=物資,兵力,金 / [CommandSuccess] 番号=確率 */
            int i, k;
            for (i = 0; i < 100; i++) {
                char key[8], v[96];
                int a[3] = {-1, -1, -1}, n;
                wsprintfA(key, "%d", i);
                cmdCost[i][0] = cmdCost[i][1] = cmdCost[i][2] = -1;
                if (GetPrivateProfileStringA("CommandCost", key, "", v, sizeof(v), g_ini) > 0) {
                    n = sscanf(v, "%d , %d , %d", &a[0], &a[1], &a[2]);
                    if (n < 1) { mod_log("[エラー] [CommandCost] %d=%s が読めません(物資,兵力,金 の順で、変えない所は -1)", i, v); }
                    else {
                        for (k = 0; k < 3; k++) {
                            if (a[k] < -1 || a[k] > 999999) { mod_log("[エラー] [CommandCost] %d の %d 番目 %d は -1 か 0〜999999 で。-1 にします。", i, k + 1, a[k]); a[k] = -1; }
                            cmdCost[i][k] = a[k];
                        }
                        if (a[0] >= 0 || a[1] >= 0 || a[2] >= 0) { cmdCostSet[i] = 1; cmdCostOn = 1;
                            mod_log("[設定] コマンド %d のコスト: 物資 %d / 兵力 %d / 金 %d(-1 = ゲームのまま)", i, a[0], a[1], a[2]); }
                    }
                }
                n = GetPrivateProfileIntA("CommandSuccess", key, -1, g_ini);
                if (n < -1 || n > 100) { mod_log("[エラー] [CommandSuccess] %d=%d は -1 か 0〜100 で。-1 にします。", i, n); n = -1; }
                cmdRate[i] = (signed char)n;
                if (n >= 0) { cmdRateOn = 1; mod_log("[設定] コマンド %d の成功率 %d %%", i, n); }
            }
        }
        cfg.execChance = GetPrivateProfileIntA("Conquest", "ExecuteChance", -1, g_ini);   /* (99) 君主が捕縛した武将を処断する確率 */
        if (cfg.execChance < -1 || cfg.execChance > 100) { mod_log("[エラー] [Conquest] ExecuteChance は -1 か 0〜100 で指定してください(%d)。-1 にします。", cfg.execChance); cfg.execChance = -1; }
        execPct = cfg.execChance;
        if (cfg.execChance >= 0) mod_log("[設定] 君主(AI)が捕縛した武将を処断する確率 %d %%(登用されなかった人が対象)", cfg.execChance);
        cfg.deathTroops = GetPrivateProfileIntA("Conquest", "DeathTroops", -1, g_ini);   /* (100) 戦死の対象になる兵力(これ未満) */
        if (cfg.deathTroops < -1 || cfg.deathTroops > 999999) { mod_log("[エラー] [Conquest] DeathTroops は -1 か 0〜999999 で指定してください(%d)。-1 にします。", cfg.deathTroops); cfg.deathTroops = -1; }
        cfg.deathPct = GetPrivateProfileIntA("Conquest", "DeathChance", -1, g_ini);
        if (cfg.deathPct < -1 || cfg.deathPct > 100) { mod_log("[エラー] [Conquest] DeathChance は -1 か 0〜100 で指定してください(%d)。-1 にします。", cfg.deathPct); cfg.deathPct = -1; }
        deathThr = cfg.deathTroops; deathChance = cfg.deathPct;
        if (cfg.deathTroops >= 0 || cfg.deathPct >= 0) mod_log("[設定] 戦死: 兵力 %d 未満で撃破されたら %d %% で戦死(-1 = ゲームのまま)", cfg.deathTroops, cfg.deathPct);
        {   /* (98) コマンド・依頼・毎月の収入で手に入る 物資 / 兵力 / 金 の倍率(0〜100)と乱数(± %) */
            static const char *pre[4] = {"Command", "Request", "Income", "EnemyIncome"}, *res[3] = {"Supplies", "Troops", "Gold"};
            int c, r;
            for (c = 0; c < 4; c++) {
                cfg.rwOn[c] = 0;
                for (r = 0; r < 3; r++) {
                    char key[48], t[32];
                    snprintf(key, sizeof(key), "%s%s", pre[c], res[r]);
                    GetPrivateProfileStringA("Conquest", key, "1", t, sizeof(t), g_ini);
                    cfg.rwMul[c][r] = atof(t);
                    if (cfg.rwMul[c][r] < 0 || cfg.rwMul[c][r] > 100) { mod_log("[エラー] [Conquest] %s は 0〜100 で指定してください(%s)。1 にします。", key, t); cfg.rwMul[c][r] = 1; }
                    snprintf(key, sizeof(key), "%s%sRandom", c == 3 ? "Income" : pre[c], res[r]);   /* 他国の収入の乱数は Income*Random を使う */
                    cfg.rwRnd[c][r] = GetPrivateProfileIntA("Conquest", key, 0, g_ini);
                    if (cfg.rwRnd[c][r] < 0 || cfg.rwRnd[c][r] > 100) cfg.rwRnd[c][r] = 0;
                    if (cfg.rwMul[c][r] != 1.0 || cfg.rwRnd[c][r]) cfg.rwOn[c] = 1;
                }
                if (cfg.rwOn[c]) mod_log("[設定] %s の 物資 %.2f(±%d%%)/ 兵力 %.2f(±%d%%)/ 金 %.2f(±%d%%)", pre[c],
                    cfg.rwMul[c][0], cfg.rwRnd[c][0], cfg.rwMul[c][1], cfg.rwRnd[c][1], cfg.rwMul[c][2], cfg.rwRnd[c][2]);
            }
        }
    }
    cfg.abNoInstall = GetPrivateProfileIntA("AutoBattle", "NoInstall", 1, g_ini) != 0;   /* (92) オートの時は設置物を置きに行かない */
    abStratOn = GetPrivateProfileIntA("AutoBattle", "UseStratagem", 0, g_ini) != 0;   /* (258) */
    abInstOff = GetPrivateProfileIntA("AutoBattle", "UseInstallStratagem", 0, g_ini) == 0;
    if (abStratOn) mod_log("[設定] オートバトルでも秘計を使う(設置型 %s)", abInstOff ? "は使わない" : "も使う");
    afOnCfg = GetPrivateProfileIntA("AutoBattle", "AffinitySwitch", 0, g_ini) != 0;   /* (260) */
    afRange = (float)GetPrivateProfileIntA("AutoBattle", "AffinitySwitchRange", 1000, g_ini);
    {   char t[48]; int a = 3000, b = -1;   /* (360) 「8000-14000」= その間でランダム */
        GetPrivateProfileStringA("AutoBattle", "AffinitySwitchCooldownMs", "3000", t, sizeof(t), g_ini); sscanf(t, "%d - %d", &a, &b);
        afCoolMs = a > 0 ? (DWORD)a : 3000; afCoolMs2 = b > (int)afCoolMs ? (DWORD)b : afCoolMs; }
    if (afRange < 100) afRange = 100; if (afCoolMs < 500) afCoolMs = 500; if (afCoolMs2 < afCoolMs) afCoolMs2 = afCoolMs;
    if (afOnCfg) mod_log("[設定] オートバトルで 相性が不利な武将を狙う時に 武器を切り替える(範囲 %.0f / 間隔 %lu ミリ秒)", afRange, afCoolMs);
    afAiOn[0] = GetPrivateProfileIntA("AI", "AffinitySwitchAlly", 0, g_ini) != 0;   /* (261) */
    afAiOn[1] = GetPrivateProfileIntA("AI", "AffinitySwitchEnemy", 0, g_ini) != 0;
    {   char t[48]; int a = 12000, b = -1, c = 0, d = -1;   /* (360) 間隔「8000-14000」・押すまでの遅れ AffinitySwitchDelayMs「0-1500」 */
        GetPrivateProfileStringA("AI", "AffinitySwitchCooldownMs", "12000", t, sizeof(t), g_ini); sscanf(t, "%d - %d", &a, &b);
        afAiCoolMs = a > 0 ? (DWORD)a : 12000; afAiCoolMs2 = b > (int)afAiCoolMs ? (DWORD)b : afAiCoolMs;
        GetPrivateProfileStringA("AI", "AffinitySwitchDelayMs", "0", t, sizeof(t), g_ini); sscanf(t, "%d - %d", &c, &d);
        if (c < 0) c = 0; if (c > 10000) c = 10000; if (d < c) d = c; if (d > 10000) d = 10000;
        afAiDelay[0] = (DWORD)c; afAiDelay[1] = (DWORD)d; }
    if (afAiCoolMs < 1000) afAiCoolMs = 1000; if (afAiCoolMs2 < afAiCoolMs) afAiCoolMs2 = afAiCoolMs;
    if (afAiOn[0] || afAiOn[1]) mod_log("[設定] AI の武将も 相性で武器を切り替える(味方 %s / 敵 %s、範囲 %.0f / 間隔 %lu〜%lu ミリ秒 / 押すまで %lu〜%lu ミリ秒)", afAiOn[0] ? "する" : "しない", afAiOn[1] ? "する" : "しない", afRange, afAiCoolMs, afAiCoolMs2, afAiDelay[0], afAiDelay[1]);
    /* (92) [AI] AllyAutoOrder / EnemyAutoOrder: 命令の目標が無くなって止まっている武将の部隊に、次の拠点・敵の部隊を攻める命令を出す */
    cfg.aoOn[0] = GetPrivateProfileIntA("AI", "AllyAutoOrder", 0, g_ini) != 0;
    cfg.aoOn[1] = GetPrivateProfileIntA("AI", "EnemyAutoOrder", 0, g_ini) != 0;
    if (cfg.aoOn[0] || cfg.aoOn[1]) mod_log("[設定] 目標が無くなった武将の部隊に次の命令を出す(味方 %s / 敵 %s)", cfg.aoOn[0] ? "する" : "しない", cfg.aoOn[1] ? "する" : "しない");
    cfg.npcUnstuck = GetPrivateProfileIntA("AI", "OfficerUnstuck", 0, g_ini) != 0;
    usOn = (BYTE)(cfg.npcUnstuck || gmSide || gmBack || hzMs || hzHits || ukFace);
    if (cfg.npcUnstuck) mod_log("[設定] ほかの武将も、引っかかったら横へずれてからジャンプで抜ける([AutoBattle] の Unstuck* の値を使う)");
    cfg.abStuckDist = GetPrivateProfileIntA("AutoBattle", "UnstuckDistance", 150, g_ini);
    if (cfg.abStuckDist < 50 || cfg.abStuckDist > 2000) cfg.abStuckDist = 150;
    cfg.abAttackFlag = GetPrivateProfileIntA("AutoBattle", "AttackFlag", 1, g_ini) != 0;
    {   /* (83) [OffscreenMarch]: 戦場に出ていない(画面外の)武将の進軍の速さ。味方 = プレイヤーと同じ軍 */
        static const char *k[4] = {"AllySpeed", "EnemySpeed", "AllyDefendSpeed", "EnemyDefendSpeed"};
        double *dst[4] = {&cfg.omSpeed[0], &cfg.omSpeed[1], &cfg.omDefend[0], &cfg.omDefend[1]};
        char t[64];
        int i;
        for (i = 0; i < 4; i++) {
            GetPrivateProfileStringA("OffscreenMarch", k[i], "1", t, sizeof(t), g_ini);
            *dst[i] = atof(t);
            if (*dst[i] < 0.1 || *dst[i] > 10.0) { mod_log("[エラー] [OffscreenMarch] %s は 0.1〜10 で指定してください。1 にします。", k[i]); *dst[i] = 1.0; }
        }
        mod_log("[設定] 画面外の進軍の速さ: 味方 %.2f 倍 / 敵 %.2f 倍、本陣を守りに戻る時はさらに 味方 %.2f 倍 / 敵 %.2f 倍",
            cfg.omSpeed[0], cfg.omSpeed[1], cfg.omDefend[0], cfg.omDefend[1]);
    }
    {   /* (76) [EnemyPower]: 敵の拠点兵長・遊撃隊長・兵の与えるダメージの倍率 */
        static const char *k[3] = {"BaseCaptainDamage", "RoamingCaptainDamage", "SoldierDamage"};
        char t[64];
        int i;
        for (i = 0; i < 3; i++) {
            GetPrivateProfileStringA("EnemyPower", k[i], "1", t, sizeof(t), g_ini);
            cfg.eaDmg[i] = atof(t);
            if (cfg.eaDmg[i] < 0.0 || cfg.eaDmg[i] > 20.0) { mod_log("[エラー] [EnemyPower] %s は 0〜20 で指定してください。1 にします。", k[i]); cfg.eaDmg[i] = 1.0; }
        }
        {
            static const char *kr[3] = {"BaseCaptainAttackRate", "RoamingCaptainAttackRate", "SoldierAttackRate"};
            for (i = 0; i < 3; i++) {
                GetPrivateProfileStringA("EnemyPower", kr[i], "1", t, sizeof(t), g_ini);
                cfg.eaRate[i] = atof(t);
                if (cfg.eaRate[i] < 0.1 || cfg.eaRate[i] > 20.0) { mod_log("[エラー] [EnemyPower] %s は 0.1〜20 で指定してください。1 にします。", kr[i]); cfg.eaRate[i] = 1.0; }
            }
            if (cfg.eaRate[0] != 1.0 || cfg.eaRate[1] != 1.0 || cfg.eaRate[2] != 1.0)
                mod_log("[設定] 敵の攻撃・ガードの頻度: 拠点兵長 %.2f 倍 / 遊撃隊長 %.2f 倍 / 兵 %.2f 倍", cfg.eaRate[0], cfg.eaRate[1], cfg.eaRate[2]);
        }
        {
            static const char *kd[3] = {"BaseCaptainDifficulty", "RoamingCaptainDifficulty", "SoldierDifficulty"};
            static const char *kw[3] = {"BaseCaptainAiRow", "RoamingCaptainAiRow", "SoldierAiRow"};
            for (i = 0; i < 3; i++) {
                cfg.eaDiff[i] = GetPrivateProfileIntA("EnemyPower", kd[i], -1, g_ini);
                if (cfg.eaDiff[i] > 5) cfg.eaDiff[i] = 5;
                if (cfg.eaDiff[i] < -1) cfg.eaDiff[i] = -1;
                cfg.eaRow[i] = GetPrivateProfileIntA("EnemyPower", kw[i], -1, g_ini);
                if (cfg.eaRow[i] > 255 || cfg.eaRow[i] < -1) cfg.eaRow[i] = -1;
            }
            mod_log("[設定] 敵の兵長・兵の AI の難易度(-1 = そのまま): 拠点兵長 %d / 遊撃隊長 %d / 兵 %d、AI の表の行: %d / %d / %d",
                cfg.eaDiff[0], cfg.eaDiff[1], cfg.eaDiff[2], cfg.eaRow[0], cfg.eaRow[1], cfg.eaRow[2]);
        }
        if (cfg.eaDmg[0] != 1.0 || cfg.eaDmg[1] != 1.0 || cfg.eaDmg[2] != 1.0)
            mod_log("[設定] 敵の与えるダメージ: 拠点兵長 %.2f 倍 / 遊撃隊長 %.2f 倍 / 兵 %.2f 倍", cfg.eaDmg[0], cfg.eaDmg[1], cfg.eaDmg[2]);
    }
    {
        char t[64];
        GetPrivateProfileStringA("AutoBattle", "PlayerDamageScale", "3", t, sizeof(t), g_ini);
        cfg.abDmgScale = atof(t);
        if (cfg.abDmgScale < 0.1 || cfg.abDmgScale > 100.0) cfg.abDmgScale = 1.0;
    }
    if (cfg.abAiType > 255) cfg.abAiType = 11;
    if (cfg.abAiRow > 255) cfg.abAiRow = -1;
    if (cfg.abEnable) mod_log("[設定] オートバトル: 入れるキー %d / 切るキー %d(同じなら切り替え)/ パッドのボタン 0x%lX(0 = 使わない)", cfg.abKeyOn, cfg.abKeyOff, cfg.abPad);
    /* [AITarget]: 敵の AI が相手を探す時、最初に「近くのプレイヤー」を探す確率(%)。100 = ゲーム本来。 */
    cfg.aiPlayerFirst = GetPrivateProfileIntA("AITarget", "EnemyPlayerFirst", 100, g_ini);
    if (cfg.aiPlayerFirst < 0 || cfg.aiPlayerFirst > 100) { mod_log("[エラー] [AITarget] EnemyPlayerFirst は 0〜100 で指定してください(%d)。100 にします。", cfg.aiPlayerFirst); cfg.aiPlayerFirst = 100; }
    if (cfg.aiPlayerFirst != 100) mod_log("[設定] 敵の AI が最初に近くのプレイヤーを探す確率 = %d%%(元は 100%%)", cfg.aiPlayerFirst);
    /* [BaseCapture]: AI の武将が敵の拠点を攻めて耐久力を減らす速さ(画面外の戦闘)の倍率。味方の武将 / 敵の武将で別々。 */
    {
        char t[64];
        GetPrivateProfileStringA("BaseCapture", "AllySpeed", "1", t, sizeof(t), g_ini);
        cfg.baseCapAlly = atof(t);
        if (cfg.baseCapAlly < 0 || cfg.baseCapAlly > 10) { mod_log("[エラー] [BaseCapture] AllySpeed は 0〜10 で指定してください(%s)。1 にします。", t); cfg.baseCapAlly = 1; }
        GetPrivateProfileStringA("BaseCapture", "EnemySpeed", "1", t, sizeof(t), g_ini);
        cfg.baseCapEnemy = atof(t);
        if (cfg.baseCapEnemy < 0 || cfg.baseCapEnemy > 10) { mod_log("[エラー] [BaseCapture] EnemySpeed は 0〜10 で指定してください(%s)。1 にします。", t); cfg.baseCapEnemy = 1; }
        if (cfg.baseCapAlly != 1 || cfg.baseCapEnemy != 1)
            mod_log("[設定] AI の武将が拠点を攻める速さ: 味方の武将 ×%.2f / 敵の武将 ×%.2f", cfg.baseCapAlly, cfg.baseCapEnemy);
    }
    /* [Camera]: 開発2の dw8e_camera_editor_mod.py が書き換えていた8つのカメラ距離(FOV)の数値を統合する。
       既定値はゲーム本来の値(FOV65)。1つでも違う値を指定すると、その8箇所をまとめて書き換える。 */
    {
        char t[64];
        GetPrivateProfileStringA("Camera", "NormalDistance", "500", t, sizeof(t), g_ini);
        cfg.camNormalDistance = atof(t);
        GetPrivateProfileStringA("Camera", "NormalEye", "450", t, sizeof(t), g_ini);
        cfg.camNormalEye = atof(t);
        GetPrivateProfileStringA("Camera", "NormalEyeHeight", "130", t, sizeof(t), g_ini);
        cfg.camNormalEyeHeight = atof(t);
        GetPrivateProfileStringA("Camera", "NormalEyeTilt", "-0.2443", t, sizeof(t), g_ini);
        cfg.camNormalEyeTilt = atof(t);
        GetPrivateProfileStringA("Camera", "GuardDistance", "500", t, sizeof(t), g_ini);
        cfg.camGuardDistance = atof(t);
        GetPrivateProfileStringA("Camera", "GuardEye", "450", t, sizeof(t), g_ini);
        cfg.camGuardEye = atof(t);
        GetPrivateProfileStringA("Camera", "GuardEyeHeight", "130", t, sizeof(t), g_ini);
        cfg.camGuardEyeHeight = atof(t);
        GetPrivateProfileStringA("Camera", "GuardEyeTilt", "0", t, sizeof(t), g_ini);
        cfg.camGuardEyeTilt = atof(t);
        if (cfg.camNormalDistance <= 0 || cfg.camNormalDistance > 50000) { mod_log("[エラー] [Camera] NormalDistance は 1〜50000 で指定してください。500(元の値)にします。"); cfg.camNormalDistance = 500; }
        if (cfg.camNormalEye <= 0 || cfg.camNormalEye > 50000) { mod_log("[エラー] [Camera] NormalEye は 1〜50000 で指定してください。450(元の値)にします。"); cfg.camNormalEye = 450; }
        if (cfg.camNormalEyeHeight < -50000 || cfg.camNormalEyeHeight > 50000) { mod_log("[エラー] [Camera] NormalEyeHeight は -50000〜50000 で指定してください。130(元の値)にします。"); cfg.camNormalEyeHeight = 130; }
        if (cfg.camNormalEyeTilt < -10 || cfg.camNormalEyeTilt > 10) { mod_log("[エラー] [Camera] NormalEyeTilt は -10〜10 で指定してください。-0.2443(元の値)にします。"); cfg.camNormalEyeTilt = -0.2443; }
        if (cfg.camGuardDistance <= 0 || cfg.camGuardDistance > 50000) { mod_log("[エラー] [Camera] GuardDistance は 1〜50000 で指定してください。500(元の値)にします。"); cfg.camGuardDistance = 500; }
        if (cfg.camGuardEye <= 0 || cfg.camGuardEye > 50000) { mod_log("[エラー] [Camera] GuardEye は 1〜50000 で指定してください。450(元の値)にします。"); cfg.camGuardEye = 450; }
        if (cfg.camGuardEyeHeight < -50000 || cfg.camGuardEyeHeight > 50000) { mod_log("[エラー] [Camera] GuardEyeHeight は -50000〜50000 で指定してください。130(元の値)にします。"); cfg.camGuardEyeHeight = 130; }
        if (cfg.camGuardEyeTilt < -10 || cfg.camGuardEyeTilt > 10) { mod_log("[エラー] [Camera] GuardEyeTilt は -10〜10 で指定してください。0(元の値)にします。"); cfg.camGuardEyeTilt = 0; }
        if (cfg.camNormalDistance != 500 || cfg.camNormalEye != 450 || cfg.camNormalEyeHeight != 130 || cfg.camNormalEyeTilt != -0.2443 ||
            cfg.camGuardDistance != 500 || cfg.camGuardEye != 450 || cfg.camGuardEyeHeight != 130 || cfg.camGuardEyeTilt != 0)
            mod_log("[設定] カメラ距離(FOV): 通常 距離=%.1f 目線=%.1f 高さ=%.1f 傾き=%.4f / ガード 距離=%.1f 目線=%.1f 高さ=%.1f 傾き=%.4f",
                cfg.camNormalDistance, cfg.camNormalEye, cfg.camNormalEyeHeight, cfg.camNormalEyeTilt,
                cfg.camGuardDistance, cfg.camGuardEye, cfg.camGuardEyeHeight, cfg.camGuardEyeTilt);
    }
    /* [RawValue]: 用途がまだ分かっていない4つの数値。元の値と違う時だけ書き換える(0=変えない)。 */
    {
        char t[64];
        GetPrivateProfileStringA("RawValue", "Val_8A0FB0", "0", t, sizeof(t), g_ini);
        cfg.rawVal1 = atof(t);
        GetPrivateProfileStringA("RawValue", "Val_847C00", "0", t, sizeof(t), g_ini);
        cfg.rawVal2 = atof(t);
        GetPrivateProfileStringA("RawValue", "Val_8A00EC", "0", t, sizeof(t), g_ini);
        cfg.rawVal3 = atof(t);
        GetPrivateProfileStringA("RawValue", "Val_8A21E0", "0", t, sizeof(t), g_ini);
        cfg.rawVal4 = atof(t);
        if (cfg.rawVal1 != 0) mod_log("[設定] 用途不明の数値(Launch.exe+8A0FB0。元=5000)= %.2f", cfg.rawVal1);
        if (cfg.rawVal2 != 0) mod_log("[設定] 用途不明の数値(Launch.exe+847C00。元=2500)= %.2f", cfg.rawVal2);
        if (cfg.rawVal3 != 0) mod_log("[設定] 用途不明の数値(Launch.exe+8A00EC。元=20000)= %.2f", cfg.rawVal3);
        if (cfg.rawVal4 != 0) mod_log("[設定] 用途不明の数値(Launch.exe+8A21E0。元=9000)= %.2f", cfg.rawVal4);
    }
    if (cfg.enemyLinkedZakoLevel < 0 || cfg.enemyLinkedZakoLevel > 4) {
        mod_log("[エラー] EnemyLinkedZakoLevel は 0〜4 で指定してください(%d)。4(ゲーム本来)にします。", cfg.enemyLinkedZakoLevel);
        cfg.enemyLinkedZakoLevel = 4;
    }
    if (cfg.stealThreshold < 0 || cfg.stealThreshold > 150) {
        mod_log("[エラー] StealThreshold は 0〜150 で指定してください(%d)。3にします。", cfg.stealThreshold);
        cfg.stealThreshold = 3;
    }
    if (cfg.uniqueModelBoxes != 0 && (cfg.uniqueModelBoxes < 7 || cfg.uniqueModelBoxes > 24)) {   /* (355) 17〜24 は試験 */
        mod_log("[エラー] UniqueModelBoxes は 0(使わない)か 7〜24 で指定してください(%d)。14にします。", cfg.uniqueModelBoxes);
        cfg.uniqueModelBoxes = 14;
    }
    if (cfg.loadTableGuardMinFree < 0 || cfg.loadTableGuardMinFree > 30) {
        mod_log("[エラー] LoadTableGuardMinFree は 0〜30 で指定してください(%d)。6にします。", cfg.loadTableGuardMinFree);
        cfg.loadTableGuardMinFree = 6;
    }
}

/* ================================================================
 *  書き換え
 * ================================================================ */
typedef struct {
    const char *name;
    DWORD off;
    int len;
    BYTE expect[16];
    void *hook;          /* NULL = 確かめるだけで書き換えない */
    DWORD *ret;          /* 割り込んだ場所の次の番地を入れる変数(無ければNULL) */
    void *dispVar;       /* NULL 以外: jmp ではなく、命令の中の番地(dispAt バイト目から4バイト)をこの変数の番地に書き換える */
    int dispAt;
    const BYTE *newBytes; /* NULL 以外: 命令ではなく固定の数値(.rdata)そのものを、この len バイトに書き換える */
} Site;

typedef struct {
    const char *name;
    int enabled;
    int done;            /* 1=入れた -1=入れられなかった */
    int vehOnly;         /* 1=命令は書き換えず、確かめた後で例外の受け止め役を登録するだけ */
    int dataOnly;        /* 1=固定の数値だけを書き換える(暗号化されていないので、Steamの保護が戻ったかの判断には使わない) */
    int nsite;
    Site site[8];
} Feature;

static Feature g_feat[200];
static int g_nfeat;

static Feature *add_feature(const char *name, int enabled)
{
    Feature *f;
    if (g_nfeat >= (int)(sizeof(g_feat) / sizeof(g_feat[0]))) {   /* 作りの間違い: 機能が多すぎる。最後の枠を使い回して無効にする */
        static Feature dummy;
        mod_log("[作りの間違い] 機能が多すぎます(%s)。この機能は入れません。", name);
        memset(&dummy, 0, sizeof(dummy)); dummy.name = name; dummy.enabled = 0;
        return &dummy;
    }
    f = &g_feat[g_nfeat++];
    memset(f, 0, sizeof(*f));
    f->name = name;
    f->enabled = enabled;
    return f;
}

/* 日本語版の場所(off)・バイト列を、今動いている版の物に変える。英語版で場所が無ければその機能を入れない。
   英語版で確かめるバイト列が違う所(g_enOv)は、その版のバイト列を使う(命令の中の番地は元のバイト列から写す)。 */
static int ver_site(Feature *f, const char *name, DWORD *off, int *len, const BYTE **expect, int *dispAt, BYTE *ebuf)
{
    const VerOverride *ov;
    DWORD to;
    if (g_ver == 0) return 1;
    ov = ver_override(*off);
    to = A(*off);
    if (!to) {
        mod_log("[中止] %s の %s: %s の場所が分かっていないので入れません。", f->name, name, g_verName);
        f->enabled = 0;
        return 0;
    }
    *off = to;
    if (ov) {
        memset(ebuf, 0, 16);
        memcpy(ebuf, ov->b, ov->n);
        if (ov->dispAt && dispAt) {               /* 命令の形が違う: 読む番地(実行時に入れた物)だけ元から写す */
            memcpy(ebuf + ov->dispAt, *expect + *dispAt, 4);
            *dispAt = ov->dispAt;
        }
        *len = ov->len;
        *expect = ebuf;
    }
    return 1;
}

static void add_site(Feature *f, const char *name, DWORD off, int len, const BYTE *expect, void *hook, DWORD *ret)
{
    Site *s;
    BYTE ebuf[16];
    if (f->nsite >= 8 || len > 16) {   /* 作りの間違い(確かめるバイト列は16バイトまで、場所は8か所まで): その機能は入れない */
        mod_log("[作りの間違い] %s の %s: 場所が多すぎるか、バイト列が長すぎます(%d)。この機能は入れません。", f->name, name, len);
        f->enabled = 0;
        return;
    }
    if (!ver_site(f, name, &off, &len, &expect, NULL, ebuf)) return;
    s = &f->site[f->nsite++];
    s->name = name; s->off = off; s->len = len;
    memcpy(s->expect, expect, len);
    s->hook = hook; s->ret = ret;
}

/* 命令の中の「読む番地」だけを DLL の変数に向け替える場所(例: mov eax,[定数] → mov eax,[DLLの変数]) */
static void add_disp_site(Feature *f, const char *name, DWORD off, int len, const BYTE *expect, int dispAt, void *var)
{
    Site *s;
    BYTE ebuf[16];
    if (f->nsite >= 8 || len > 16) {   /* 作りの間違い(確かめるバイト列は16バイトまで、場所は8か所まで): その機能は入れない */
        mod_log("[作りの間違い] %s の %s: 場所が多すぎるか、バイト列が長すぎます(%d)。この機能は入れません。", f->name, name, len);
        f->enabled = 0;
        return;
    }
    if (!ver_site(f, name, &off, &len, &expect, &dispAt, ebuf)) return;
    s = &f->site[f->nsite++];
    s->name = name; s->off = off; s->len = len;
    memcpy(s->expect, expect, len);
    s->hook = NULL; s->ret = NULL;
    s->dispVar = var; s->dispAt = dispAt;
}

/* 固定の数値(.rdata、暗号化されていない)を書き換える場所 */
static void add_data_site(Feature *f, const char *name, DWORD off, int len, const BYTE *expect, const BYTE *newBytes)
{
    Site *s;
    BYTE ebuf[16];
    if (f->nsite >= 8 || len > 16) {   /* 作りの間違い(確かめるバイト列は16バイトまで、場所は8か所まで): その機能は入れない */
        mod_log("[作りの間違い] %s の %s: 場所が多すぎるか、バイト列が長すぎます(%d)。この機能は入れません。", f->name, name, len);
        f->enabled = 0;
        return;
    }
    if (!ver_site(f, name, &off, &len, &expect, NULL, ebuf)) return;
    s = &f->site[f->nsite++];
    s->name = name; s->off = off; s->len = len;
    memcpy(s->expect, expect, len);
    s->newBytes = newBytes;
    f->dataOnly = 1;
}

static int site_matches(const Site *s)
{
    return memcmp((const void *)(g_base + s->off), s->expect, s->len) == 0;
}
static int site_is_jmp(const Site *s)
{
    return *(const BYTE *)(g_base + s->off) == 0xE9;
}

/* 自分以外のスレッドを止める。止めたスレッドのハンドルを返す */
static int suspend_others(HANDLE *hs, int max)
{
    DWORD pid = GetCurrentProcessId(), tid = GetCurrentThreadId();
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    THREADENTRY32 te;
    int n = 0;
    if (snap == INVALID_HANDLE_VALUE) return 0;
    te.dwSize = sizeof(te);
    if (Thread32First(snap, &te)) {
        do {
            if (te.th32OwnerProcessID == pid && te.th32ThreadID != tid && n < max) {
                HANDLE h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT, FALSE, te.th32ThreadID);
                if (h) {
                    if (SuspendThread(h) != (DWORD)-1) hs[n++] = h;
                    else CloseHandle(h);
                }
            }
            te.dwSize = sizeof(te);
        } while (Thread32Next(snap, &te));
    }
    CloseHandle(snap);
    return n;
}
static void resume_all(HANDLE *hs, int n)
{
    int i;
    for (i = 0; i < n; i++) { ResumeThread(hs[i]); CloseHandle(hs[i]); }
}

/* 止めたスレッドのどれかが、書き換える範囲の途中(先頭以外)を実行中なら 1 */
static int any_thread_inside(HANDLE *hs, int n, const Feature *f)
{
    int i, k;
    for (i = 0; i < n; i++) {
        CONTEXT c;
        memset(&c, 0, sizeof(c));
        c.ContextFlags = CONTEXT_CONTROL;
        if (!GetThreadContext(hs[i], &c)) continue;
        for (k = 0; k < f->nsite; k++) {
            DWORD a = g_base + f->site[k].off;
            if (c.Eip > a && c.Eip < a + (DWORD)f->site[k].len) return 1;
        }
    }
    return 0;
}

/* ================================================================
 *  動きのデータの守り(FUN_009d08a0、Ghidra 0x9D08A0 = Launch.exe+2108A0)
 *  動きのデータ(EBX)や骨の一覧が読めない時に起きる不正アクセス(0x2108AC など)を例外として受け止め、
 *  その1回の骨の計算だけをやめて呼び出し元へ戻す。呼び出し元 FUN_00e18b80 が結果を
 *  先に「元の姿勢(大きさ1・回転なし・移動なし)」で埋めているので、その骨は1回だけ元の姿勢になる。
 *  普段(落ちない時)は何もしないので、速さに影響しない。
 * ================================================================ */
static DWORD cgMotionSkipCount, cgMotionLastEip, cgMotionLastAddr;
static LONG CALLBACK motion_veh(EXCEPTION_POINTERS *ep)
{
    DWORD eip, off;
    char *to;
    if (ep->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;
    eip = ep->ContextRecord->Eip;
    off = eip - g_base;
    if (off == A(0x2108A9) || off == A(0x2108AC) || off == A(0x2108AF))
        to = cg_motionExitA;           /* push ebp / FLD1 / push ebx の後 */
    else if (off == A(0x2108C2))
        to = cg_motionExitB;           /* さらに push esi / push edi の後 */
    else if (off >= A(0x210C30) + 3 && off < A(0x210D25)) {
        /* (182) 兄弟の関数 FUN_009d0c30(+210C30、骨の動きの1本分、stdcall 4 引数、ebp の枠)でも 同じ不正アクセス(+210C4C、覚醒無双などの後)。
           ebp から抜ける: +210C3F より後は push ebx / push edi 済み。出力の骨は前のまま */
        CONTEXT *c = ep->ContextRecord;
        DWORD bp = c->Ebp;
        if (IsBadReadPtr((void *)(bp - 8), 0x10)) return EXCEPTION_CONTINUE_SEARCH;
        if (off >= A(0x210C30) + 0x10) { c->Edi = *(DWORD *)(bp - 8); c->Ebx = *(DWORD *)(bp - 4); }
        c->Ebp = *(DWORD *)bp; c->Eip = *(DWORD *)(bp + 4); c->Esp = bp + 8 + 0x10;
        cgMotionSkipCount++; cgMotionLastEip = off; cgMotionLastAddr = (DWORD)ep->ExceptionRecord->ExceptionInformation[1];
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    else
        return EXCEPTION_CONTINUE_SEARCH;
    cgMotionSkipCount++;
    cgMotionLastEip = off;
    cgMotionLastAddr = (DWORD)ep->ExceptionRecord->ExceptionInformation[1];
    ep->ContextRecord->Eip = (DWORD)to;
    return EXCEPTION_CONTINUE_EXECUTION;
}


/* (90) 骨の動きの守り(FUN_00e18b80、Launch.exe+658B80): 覚醒無双などで動きのデータ([EAX])が捨てられた後に読むと、
   骨の一覧(+0x14 の数・+0x20 の番地)がでたらめになり +658BA8 などで落ちる(ゲーム本来の不具合。密集地帯で起きやすい)。
   その不正アクセスを受け止め、結果を「元の姿勢」(この関数が後で入れるのと同じ値)にして呼び出し元へ戻す。 */
static DWORD cgBoneSkipCount, cgBoneLastEip, cgBoneLastAddr;
static LONG CALLBACK bone_veh(EXCEPTION_POINTERS *ep)
{
    DWORD off;
    char *to;
    if (ep->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;
    off = ep->ContextRecord->Eip - g_base;
    if (off == A(0x658B8F)) to = cg_boneExitB;                       /* push ebx / push esi の後 */
    else if (off == A(0x658BA5) || off == A(0x658BA8)) to = cg_boneExitA;   /* さらに push edi の後 */
    else return EXCEPTION_CONTINUE_SEARCH;
    cgBoneSkipCount++;
    cgBoneLastEip = off;
    cgBoneLastAddr = (DWORD)ep->ExceptionRecord->ExceptionInformation[1];
    ep->ContextRecord->Eip = (DWORD)to;
    return EXCEPTION_CONTINUE_EXECUTION;
}

/* 動きの命令の守り(FUN_009c6740、Launch.exe+206740): 動きの命令(引数2 = EBX)の +0x20 の表が壊れている時の不正アクセス
   (+2067C3〜+2067CA、+206804〜+20681D、2026-10-31 にユーザーの環境で +206807 で落ちた)を受け止め、
   その1回の命令をやめて関数の出口(+206847: pop edi/esi/ebx、mov esp,ebp、ret 0C)へ飛ぶ。 */
static DWORD cgMcmdSkipCount, cgMcmdLastEip, cgMcmdLastAddr;
static LONG CALLBACK mcmd_veh(EXCEPTION_POINTERS *ep)
{
    DWORD off;
    if (ep->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;
    off = ep->ContextRecord->Eip - g_base;
    {
        DWORD a = off - A(0x2067C3), b = off - A(0x206804);
        if (!(a == 0 || a == 3 || b == 0 || b == 3 || b == 7 || b == 9 || off == A(0x206818))) return EXCEPTION_CONTINUE_SEARCH;
    }
    cgMcmdSkipCount++;
    cgMcmdLastEip = off;
    cgMcmdLastAddr = (DWORD)ep->ExceptionRecord->ExceptionInformation[1];
    ep->ContextRecord->Eip = g_base + A(0x206847);
    return EXCEPTION_CONTINUE_EXECUTION;
}


/* ================================================================
 *  本陣の防衛(2026-11-01)
 *  本陣 = 拠点の記録 +0x1A8 が 1(軍の記録 [基準]+0x58+軍×0x2E8 の +0x78 = その軍の本陣の番号)。
 *  毎秒の耐久力の計算(+7109B7)で本陣の耐久力が減ったら、その軍の武将(プレイヤー以外)の部隊に
 *  +74A2E0(6 = 防御, 本陣)を出す。McRelease 秒 攻められなかったら、前の命令に戻す(+752760 の出し直しと同じ形)。
 *  ゲームの主のスレッドで動く(+710840 の中)。
 * ================================================================ */
#define MC_MAX 64
typedef struct { DWORD grp, o84, o78; BYTE oA5; float lastD; DWORD lastT, strict; } McSaved;
DWORD mcKickCount[2];
static McSaved g_mcSaved[2][MC_MAX];
static int g_mcN[2], g_mcActive[2];
static DWORD g_mcLastHit[2], g_mcLastIssue[2];
static DWORD mcHitCount[2], mcIssueCount[2], mcReleaseCount[2], mcLastBase[2], mcFreeCount[2];

static DWORD rdw(DWORD a) { return IsBadReadPtr((void *)a, 4) ? 0 : *(volatile DWORD *)a; }

/* 能力の強化の段階: 戦闘が始まる時の能力の計算(+71C8B3)ごとに rankLo〜rankHi から 1 つ選ぶ(hooks.S の hk_rank1 から呼ぶ) */
void __cdecl rank_roll(void)
{
    static DWORD seed;
    if (rankHi <= rankLo) { rankMin = rankHi; return; }
    if (!seed) seed = GetTickCount() | 1;
    seed = seed * 1103515245u + 12345u;
    rankMin = rankLo + (seed >> 16) % (rankHi - rankLo + 1);
    rankRolls++;
    mod_log("[能力の強化の段階] この戦闘は %lu", rankMin);
}
/* ===== 武将は一番近い敵の武将を狙う(hooks.S の hk_aiNear から呼ぶ) =====
   150個の動く物から、範囲内で一番近い敵の武将(とプレイヤー)を選ぶ。
   同じ相手を選び続けているのに near_stuckMs の間 自分がほとんど動かず相手にも近づけない時(届かない場所・立ち止まり)は、
   その相手を 15 秒だけ候補から外す(元の候補選びに任せる)。 */
DWORD aiNearBan, near_stuckMs = 4000, near_player = 1, aiNearEsc, aiNearEscHit; float escNearR;
static DWORD nr_tgt[150], nr_since[150], nr_banT[150], nr_banUntil[150];
static float nr_bestD[150], nr_sx[150], nr_sz[150];
static int near_isOfficerC(DWORD base0, DWORD i)
{
    DWORD p = base0 + 0x75B80 + i * 0x38, m, t;
    if (rdw(p + 0x0C) != 0) return 0;
    m = rdw(p + 0x08);
    if (m >= 600) return 0;
    t = rdw(base0 + 0x1B7C0 + m * 0x268 + 0x44);
    if (t <= 10 || (t >= 21 && t <= 30)) return 1;
    if (t >= 31 && t <= 40) {   /* (299) 31〜40(増援の追加の枠)も武将。(301) ただし 武将の記録を持つ人だけ(雑魚兵の部隊に使う戦場がある)。
                                   (302) 枠の人ではなく この参加者の 600 番の行の人(+0x30)で見る(盾の兵が通っていた) */
        static DWORD pt0; DWORD per = rdw(base0 + 0x1B7C0 + m * 0x268 + 0x30), ptab;
        if (!pt0) pt0 = g_base + A(0x9C3BDC);
        ptab = rdw(pt0);
        if (!ptab || per > 0x937) return 0;
        return *(volatile WORD *)(ptab + per * 0x48 + 0x30) <= 0x836;
    }
    return 0;
}
/* (301) 部隊の番号 31〜40 は 枠の人が武将の記録を持つ時だけ 武将の部隊(雑魚兵の部隊に使う戦場がある) */
/* (354) [StageRule] 戦場ごとの決まり。srNoDefNow = 今の戦場では 本陣の防衛(MainCamp)をしない */
static int srNoDefNow, raidHideSt = -1;
static int grp_isOff(DWORD base0, DWORD t)
{
    static DWORD pt0; DWORD per, ptab;
    if (t <= 30) return 1;
    if (t > 40) return 0;
    if (!pt0) pt0 = g_base + A(0x9C3BDC);
    per = rdw(base0 + 0x77C88 + t * 0x78 + 0x38); ptab = rdw(pt0);
    return ptab && per <= 0x937 && *(volatile WORD *)(ptab + per * 0x48 + 0x30) <= 0x836;
}
typedef BYTE (__stdcall *IsEnemyFn)(DWORD self, DWORD cand);
/* (262) 参加者の番号 i の HP(+0x14)が 0 以下(最大 +0x1C は正)= 倒れた体 */
static int part_dead(DWORD base0, DWORD i)
{
    DWORD p = base0 + 0x75B80 + i * 0x38;
    float hp, mx;
    if (i >= 150 || IsBadReadPtr((void *)(p + 0x14), 12)) return 0;
    hp = *(volatile float *)(p + 0x14); mx = *(volatile float *)(p + 0x1C);
    if (!(mx > 0.0f && mx < 1e7f)) return 0;
    if (!(hp > 0.0f)) return 1;
    if (hp < 1.5f && mx > 10.0f) return 1;   /* (365) 倒れた体が HP 1 のまま残る(打ち上げられている体)*/
    {   /* (365) 部隊の兵力の記録の状態 +0x18 = 1〜3(撃破・撤退)なら 倒れた体 */
        DWORD m6 = rdw(p + 8), ty, st;
        if (rdw(p + 0x0C) == 0 && m6 < 600) {
            ty = rdw(base0 + 0x1B7C0 + m6 * 0x268 + 0x44);
            if (ty <= 41) { st = rdw(base0 + 0x7DE2C + ty * 0x138 + 0x18); if (st >= 1 && st <= 3) return 1; }
        }
    }
    return 0;
}
extern DWORD L_76A2C0, L_9C39C8, L_9C39E0, L_9C39E4;
extern void hk_wait(void), hk_envSet(void), hk_dof(void);
extern DWORD R_dof, R_dofM, dofSkip, dofHexCnt, dofMergeCnt; extern float dofMul, dofApMul; extern DWORD dofApCnt[2], R_dofAp1, R_dofAp2; extern void hk_dofMerge(void), hk_dofAp1(void), hk_dofAp2(void);
static void dof_apply(void); static DWORD WINAPI dof_thread(LPVOID a);
extern DWORD R_envSet;
extern DWORD R_wait, fwOn;
extern void hk_frameRun(void), hk_winShow(void), hk_msg(void), hk_hub(void), hk_frUpd(void);
extern DWORD R_frameRun, R_winShow, R_msg, R_hub, R_frUpd;
int raidChase; DWORD raidChaseCnt, raidKickCnt;   /* (386) [Raid] ChasePlayer: 勝ち抜きの敵の武将は 距離に関係なく プレイヤーを狙う */
int raid_now(void); static int raid_armedNow(void); static int ea_unitArmy(DWORD base0, DWORD u);
DWORD __cdecl near_pick(DWORD ctl)
{
    DWORD self, tbl, base0, idx, i, pick = 0, now, pl1, pl2;
    float best, d;
    int esc = 0;
    IsEnemyFn isEnemy = (IsEnemyFn)L_76A2C0;
    if (!ctl || !isEnemy) return 0;
    self = rdw(ctl + 0x4C0);
    tbl = rdw(L_9C39C8); base0 = rdw(L_9C39E0);
    if (!self || !tbl || !base0) return 0;
    tbl += 0x237F8;
    if (self < tbl || (self - tbl) % 0xE8) return 0;
    idx = (self - tbl) / 0xE8;
    if (idx >= 150 || !near_isOfficerC(base0, idx)) return 0;
    if (raidChase && raid_armedNow()) {   /* (386) 勝ち抜き: 敵の武将はプレイヤーを狙う */
        DWORD pt = rdw(L_9C39E4), p1 = pt ? rdw(pt + 0x110) : 0xFFFF;
        if (p1 < 150 && p1 != idx && ea_unitArmy(base0, self) == 1) {
            DWORD pu = tbl + p1 * 0xE8;
            if ((*(volatile BYTE *)(pu + 0xD0) & 1) && isEnemy(self, pu)) { raidChaseCnt++; return pu; }
        }
    }
    {   /* (242) 護衛の命令(部隊 +0x84 = 7、プレイヤーの護衛要請など)の武将は ゲームの相手選びに任せる。
           遠くの武将を狙わせると 護衛でプレイヤーから離れられず 近くに敵がいても立ったままになっていた */
        DWORD mm = rdw(self + 0x80), sq = mm ? rdw(mm + 0x78) : 0;
        DWORD pt = rdw(L_9C39E4);
        if (sq && rdw(sq + 0x84) == 7 && !(pt && (rdw(pt + 0x110) == idx || rdw(pt + 0x390) == idx))) {
            if (escNearR <= 0) { nr_tgt[idx] = 0; aiNearEsc++; return 0; }
            esc = 1;   /* (243) EscortNearRange: 護衛の武将は この距離以内の敵の武将だけ */
        }
    }
    now = GetTickCount();
    best = esc ? escNearR * escNearR : aiNearRange * aiNearRange;
    {   /* プレイヤーを候補から外す時の番号(1P / 2P) */
        DWORD pt = near_player ? 0 : rdw(L_9C39E4);
        pl1 = pt ? rdw(pt + 0x110) : 0xFFFF; pl2 = pt ? rdw(pt + 0x390) : 0xFFFF;
    }
    for (i = 0; i < 150; i++) {
        DWORD c = tbl + i * 0xE8;
        float dx, dz;
        if (c == self || i == pl1 || i == pl2 || !(*(volatile BYTE *)(c + 0xD0) & 1) || !near_isOfficerC(base0, i)) continue;
        if (sdOn && part_dead(base0, i)) { sdNear++; continue; }   /* (262) */
        if (c == nr_banT[idx] && (int)(nr_banUntil[idx] - now) > 0) continue;
        dx = *(volatile float *)(c + 0x34) - *(volatile float *)(self + 0x34);
        dz = *(volatile float *)(c + 0x3C) - *(volatile float *)(self + 0x3C);
        d = dx * dx + dz * dz;
        if (!(d < best)) continue;
        if (!isEnemy(self, c)) continue;
        best = d; pick = c;
    }
    if (!pick) { nr_tgt[idx] = 0; if (esc) aiNearEsc++; return 0; }
    if (esc) aiNearEscHit++;
    if (near_stuckMs) {
        float sx = *(volatile float *)(self + 0x34), sz = *(volatile float *)(self + 0x3C);
        float mx = sx - nr_sx[idx], mz = sz - nr_sz[idx];
        if (pick != nr_tgt[idx]) {
            nr_tgt[idx] = pick; nr_bestD[idx] = best; nr_since[idx] = now; nr_sx[idx] = sx; nr_sz[idx] = sz;
        } else if (mx * mx + mz * mz > 150.0f * 150.0f || best < nr_bestD[idx] * 0.85f) {   /* 自分が動いた / 近づいた = 動いている */
            nr_bestD[idx] = best; nr_since[idx] = now; nr_sx[idx] = sx; nr_sz[idx] = sz;
        } else if (now - nr_since[idx] > near_stuckMs) {                                     /* 同じ相手のまま立ち止まっている → しばらく外す */
            nr_banT[idx] = pick; nr_banUntil[idx] = now + 15000; nr_tgt[idx] = 0; aiNearBan++;
            return 0;
        }
    }
    return pick;
}

/* その軍の武将の部隊を集める(プレイヤーの部隊は除く)。数を返す。
   部隊 = [9C39C8] + 番号 × 0xBC(番号 = TypeID = 組 [基準]+0x628+番号×0x1BC の番号、+0x90 bit0 = 有効)。
   武将の部隊 = 番号 1〜10(味方)/ 21〜30(敵)。画面の外の武将も含む。 */
static int mc_collect(int army, DWORD *out, int max)
{
    DWORD base0 = rdw(g_base + A(0x9C39E0)), b9c8 = rdw(g_base + A(0x9C39C8)), pt = rdw(g_base + A(0x9C39E4));
    DWORD pg1 = 0, pg2 = 0;
    int i, n = 0;
    if (!base0 || !b9c8) return 0;
    if (pt) {   /* プレイヤーの動く物 → 部隊 */
        DWORD ut = b9c8 + 0x237F8, p1 = rdw(pt + 0x110), p2 = rdw(pt + 0x390), g;
        if (p1 < 150) { g = rdw(ut + p1 * 0xE8 + 0x80); if (g) pg1 = rdw(g + 0x78); }
        if (p2 < 150) { g = rdw(ut + p2 * 0xE8 + 0x80); if (g) pg2 = rdw(g + 0x78); }
    }
    for (i = 1; i <= 40 && n < max; i++) {   /* (299) 40 まで */
        DWORD grp = b9c8 + i * 0xBC;
        if (i > 10 && i <= 21) continue;   /* 21 = 敵の総大将(侵攻戦などで特別な動き)はゲームに任せる */
        if (grp == pg1 || grp == pg2) continue;
        if (!(rdw(grp + 0x90) & 1)) continue;
        if (rdw(grp + 0x70) != (DWORD)i) continue;
        if ((int)rdw(base0 + 0x628 + i * 0x1BC + 0x40) != army) continue;
        if (!grp_isOff(base0, (DWORD)i)) continue;
        out[n++] = grp;
    }
    return n;
}
/* 部隊 +0x90 bit29 = 「命令を優先する」印(プレイヤーが出した命令の時にゲームが立てる、+76BEF5)。
   立っていると、隊員の戦い(+75D0E0)は相手が命令の拠点の区画にいる時だけ続け、それ以外は戦いをやめて命令の場所へ動く。
   +74A2E0 はこの印を消すので、守る命令を出した後に立てる(2026-11-02) */
#define MC_STRICT 0x20000000u
static DWORD mcStrictCount;
static void mc_strict(DWORD grp)
{
    if (!(rdw(grp + 0x90) & MC_STRICT)) { *(volatile DWORD *)(grp + 0x90) |= MC_STRICT; mcStrictCount++; }
}
static void mc_defend(int army, DWORD baseIdx)
{
    DWORD grps[MC_MAX], base0 = rdw(g_base + A(0x9C39E0));
    int n = mc_collect(army, grps, MC_MAX), i, k;
    for (i = 0; i < n; i++) {
        DWORD grp = grps[i];
        for (k = 0; k < g_mcN[army]; k++) if (g_mcSaved[army][k].grp == grp) break;
        if (rdw(grp + 0x84) == 6 && *(volatile BYTE *)(grp + 0xA5) == (BYTE)baseIdx) {   /* もう守っている */
            /* 守る命令のまま本陣に近づいていない部隊(画面外で戦っている等)は、命令を出し直して今の動きを切る(2026-11-02) */
            if (k < g_mcN[army] && base0) {
                McSaved *sv = &g_mcSaved[army][k];
                DWORD rec = base0 + 0xDC5BC + baseIdx * 0x2E8, now = GetTickCount();
                float dx = *(volatile float *)(grp + 0x00) - *(volatile float *)(rec + 0x00);
                float dz = *(volatile float *)(grp + 0x08) - *(volatile float *)(rec + 0x08);
                float d = (float)sqrt(dx * dx + dz * dz);
                if (!sv->lastT || d < sv->lastD - 300.0f || d <= (float)cfg.mcRadius) { sv->lastD = d; sv->lastT = now; }
                else if (now - sv->lastT >= 4500) {
                    mc_setOrderBase(grp, 6, baseIdx);
                    mc_strict(grp);
                    mcKickCount[army]++;
                    sv->lastD = d; sv->lastT = now;
                }
            }
            mc_strict(grp);
            continue;
        }
        if (k == g_mcN[army] && k < MC_MAX) {
            g_mcSaved[army][k].grp = grp; g_mcSaved[army][k].o84 = rdw(grp + 0x84);
            g_mcSaved[army][k].o78 = rdw(grp + 0x78); g_mcSaved[army][k].oA5 = *(volatile BYTE *)(grp + 0xA5);
            g_mcSaved[army][k].lastD = 0; g_mcSaved[army][k].lastT = 0;
            g_mcSaved[army][k].strict = rdw(grp + 0x90) & 0x20000000u;
            g_mcN[army]++;
        }
        mc_setOrderBase(grp, 6, baseIdx);
        mc_strict(grp);
        mcIssueCount[army]++;
    }
}
static void mc_release(int army, DWORD baseIdx)
{
    DWORD grps[MC_MAX], base0 = rdw(g_base + A(0x9C39E0));
    int n = mc_collect(army, grps, MC_MAX), i, k;
    for (k = 0; k < g_mcN[army]; k++) {
        McSaved *sv = &g_mcSaved[army][k];
        int ok = 0;
        for (i = 0; i < n; i++) if (grps[i] == sv->grp) break;
        if (i == n) continue;                                                  /* もう居ない部隊 */
        if (rdw(sv->grp + 0x84) != 6 || *(volatile BYTE *)(sv->grp + 0xA5) != (BYTE)baseIdx) continue;   /* 他の命令に変わっている */
        if (sv->o84 != 0 && !(sv->o84 == 6 && sv->oA5 == (BYTE)baseIdx)) {
            if (sv->o78 < 0xFA) { mc_setOrderUnit(sv->grp, sv->o84, sv->o78); ok = 1; }
            else if (sv->oA5 < 0x14 && base0) {
                /* 前の目標の拠点が今も意味があるか: 防御(6)なら自軍の拠点、それ以外(制圧 4 など)なら自軍でない拠点 */
                int owner = (int)rdw(base0 + 0xDC5BC + sv->oA5 * 0x2E8 + 0x1E0);
                if ((sv->o84 == 6) ? (owner == army) : (owner != army)) { mc_setOrderBase(sv->grp, sv->o84, sv->oA5); ok = 1; }
            }
        }
        if (!ok) { mc_clearOrder(sv->grp); mcFreeCount[army]++; }   /* 戻す先が無い → 命令を消して自由に動かす */
        else if (sv->strict) *(volatile DWORD *)(sv->grp + 0x90) |= 0x20000000u;   /* 前の命令が「命令を優先」だったら戻す */
        mcReleaseCount[army]++;
    }
    g_mcN[army] = 0;
}
/* 本陣の近く(McRadius 以内)に敵の武将(プレイヤーを含む)がいるか */
static int mc_enemyNear(int army, DWORD rec)
{
    DWORD base0 = rdw(g_base + A(0x9C39E0)), b9c8 = rdw(g_base + A(0x9C39C8)), pt = rdw(g_base + A(0x9C39E4));
    float bx = *(volatile float *)(rec + 0x00), bz = *(volatile float *)(rec + 0x08), r2 = (float)(cfg.mcRadius * cfg.mcRadius);
    int i;
    if (!base0 || !b9c8) return 0;
    for (i = 0; i <= 40; i++) {   /* (299) */
        DWORD grp = b9c8 + i * 0xBC;
        float dx, dz;
        if (i > 10 && i < 21) continue;
        if (!(rdw(grp + 0x90) & 1) || rdw(grp + 0x70) != (DWORD)i) continue;
        if ((int)rdw(base0 + 0x628 + i * 0x1BC + 0x40) == army || !grp_isOff(base0, (DWORD)i)) continue;
        dx = *(volatile float *)(grp + 0x00) - bx; dz = *(volatile float *)(grp + 0x08) - bz;
        if (dx * dx + dz * dz < r2) return 1;
    }
    if (pt && army != 0) {   /* プレイヤー(味方の軍)の今の位置 */
        DWORD ut = b9c8 + 0x237F8, p1 = rdw(pt + 0x110);
        if (p1 < 150) {
            DWORD obj = ut + p1 * 0xE8;
            float dx = *(volatile float *)(obj + 0x34) - bx, dz = *(volatile float *)(obj + 0x3C) - bz;
            if ((rdw(obj + 0xD0) & 1) && dx * dx + dz * dz < r2) return 1;
        }
    }
    return 0;
}
/* 本陣へ戻る途中の武将(と随伴の兵)は、本陣から Radius より遠い間は相手を選ばない(途中の敵と戦い始めないように)。
   hooks.S の hk_mcNoTgt(+774C10 = 相手の候補を選ぶ関数の入口)から呼ぶ。1 を返すと「相手なし」(2026-11-02) */
DWORD mcNoTgtCount;
int __cdecl mc_noTarget(DWORD ctl)
{
    DWORD self, g, grp, base0, rec;
    int army, k;
    float dx, dz, r;
    if (!g_mcActive[0] && !g_mcActive[1]) return 0;
    self = rdw(ctl + 0x4C0);
    if (!self || !(g = rdw(self + 0x80)) || !(grp = rdw(g + 0x78))) return 0;
    base0 = rdw(g_base + A(0x9C39E0));
    if (!base0) return 0;
    for (army = 0; army < 2; army++) {
        if (!g_mcActive[army]) continue;
        for (k = 0; k < g_mcN[army]; k++) if (g_mcSaved[army][k].grp == grp) break;
        if (k == g_mcN[army]) continue;
        if (rdw(grp + 0x84) != 6) return 0;
        rec = base0 + 0xDC5BC + rdw(base0 + 0x58 + army * 0x2E8 + 0x78) * 0x2E8;
        dx = *(volatile float *)(self + 0x34) - *(volatile float *)(rec + 0x00);
        dz = *(volatile float *)(self + 0x3C) - *(volatile float *)(rec + 0x08);
        r = (float)cfg.mcRadius;
        if (dx * dx + dz * dz > r * r) { mcNoTgtCount++; return 1; }
        return 0;
    }
    return 0;
}
/* ===== オートバトル(キー・パッドで切り替え、別のスレッドで 30 ミリ秒ごと) ===== */
typedef struct { DWORD packet; WORD buttons; BYTE lt, rt; SHORT lx, ly, rx, ry; } XInState;
typedef DWORD (WINAPI *XInputGetStateFn)(DWORD, XInState *);
static float ab_savedDmg0;
static DWORD ab_savedD4, ab_savedDA, ab_savedD9, ab_stuckCount, ab_defendCount, ab_saved84, ab_savedUnit, ab_toggles, abActorSeen, abInputSeen, ab_lastOrderTick, ab_orderCount, ab_lastBase = 0x14;
static int ab_isForeground(void)
{
    DWORD pid = 0;
    HWND w = GetForegroundWindow();
    if (!w) return 0;
    GetWindowThreadProcessId(w, &pid);
    return pid == GetCurrentProcessId();
}
/* (65) +0x84 = 2 にすると体の動きが止まった(ユーザー確認)ので使わない。代わりに +D0 bit27(0x08000000)を消して、
   +77CC4E の「軽い処理だけ」の道ではなく AI の本体(+77CC83〜、最後に +6F0DF0 で入力を書く)を通らせる */
#define AB_BIT 0x08000000u
/* (73) 動く物 +0xD4 bit4 = 攻撃してよい印(戦う前に 参加者 +0x34 の 0x20 から +6F112D で作る)。
   相手に近づく行動 0x47(+76AEF0)は これが無いと攻撃(0x48)に移らない。プレイヤーには無い(+D4=005F000F) */
#define AB_D4 0x10u
/* (70) ボタンの調べ: どのビットが何回出たか。0 = プレイヤーの AI(オートの時)、1 = 他の武将の AI、2 = 自分のパッド(オートを切っている時) */
static DWORD ab_bits[3][64], ab_unitWrites[150], ab_statFrames[3];
/* (250) ガードの二度押しを パッドのボタン(ガードを押している bit28)の押し始めで数える。前は 動作(ガード 10〜20 / 97)の始まりで数えていたので、
   ガードの上から攻撃を受けて 動作が ガード → のけぞり → ガード と変わると 押していないのに二度押しになり、近くの別の武将をターゲットしていた */
static DWORD tgPadT, tgPadEdges, tgPadPrev, tgPadLast, tgActDbl, swPadT; static volatile LONG tgRequest; static DWORD tgBtnCnt, tgSwCnt, tgNoPad;
static DWORD ab_lastAtk;   /* (91) オートのプレイヤーの AI が最後に攻撃・チャージ・無双・ガードを押した時刻 */
DWORD plAtkT, plMusouT, plGuardT;    /* (205) プレイヤー(パッドかオートの AI)が最後に 攻撃・チャージ / 無双 を押した時刻 */
void __cdecl ab_btnStat(DWORD src, DWORD who, DWORD lo, DWORD hi)
{
    int k, s;
    if ((src == 2 && who && who == abInputSeen && !abOn) || (src == 0 && abOn && who == abUnit)) {
        DWORD now = GetTickCount();
        if (lo & 0x3) plAtkT = now;
        if (lo & 0x8) { if (now - plMusouT > 300) { mpLo = lo; mpHi = hi; } plMusouT = now; }   /* (360) 無双を押した時の ほかのボタン */
        if ((tgPadBit < 32 ? lo >> tgPadBit : hi >> (tgPadBit - 32)) & 1) plGuardT = now;   /* (280) ガードを押している */
    }
    if (src == 2 && who && who == abInputSeen && !abOn && (lo & 0x10)) swPadT = GetTickCount();   /* (255) 切り替えのボタン */
    if (src == 2 && who && who == abInputSeen && !abOn && cfg.tgDbl) {   /* (250) */
        DWORD now = GetTickCount(), g = (tgPadBit < 32 ? lo >> tgPadBit : hi >> (tgPadBit - 32)) & 1;
        tgPadT = now;
        if (g && !tgPadPrev) {
            tgPadEdges++;
            if (tgPadLast && now - tgPadLast <= (DWORD)cfg.tgDblMs) { tgRequest = 1; tgPadLast = 0; }
            else tgPadLast = now;
        }
        tgPadPrev = g;
    }
    if (src == 2) { if (abOn || who != abInputSeen || !who) return; s = 2; }
    else {
        DWORD b9 = rdw(g_base + A(0x9C39C8)), ut, idx;
        if (!b9) return;
        ut = b9 + 0x237F8;
        if (who >= ut && (idx = (who - ut) / 0xE8) < 150) ab_unitWrites[idx]++;
        s = (abOn && who == abUnit) ? 0 : 1;
        if (s == 0 && (lo & 0x2B)) ab_lastAtk = GetTickCount();
        if (!abOn && who == ab_savedUnit && ab_savedUnit) return;   /* 切っている時のプレイヤーは数えない */
    }
    ab_statFrames[s]++;
    for (k = 0; k < 32; k++) { if (lo & (1u << k)) ab_bits[s][k]++; if (hi & (1u << k)) ab_bits[s][32 + k]++; }
}
static void ab_set(int on, DWORD unit, DWORD actor)
{
    if (on && !abOn) {
        ab_saved84 = rdw(unit + 0xD0) & AB_BIT; ab_savedUnit = unit;
        ab_savedDA = *(volatile BYTE *)(unit + 0xDA); ab_savedD9 = *(volatile BYTE *)(unit + 0xD9); ab_savedD4 = rdw(unit + 0xD4) & AB_D4;
        { DWORD g0 = rdw(unit + 0x80), gp = g0 ? rdw(g0 + 0x78) : 0; abGrpIdx = gp ? rdw(gp + 0x70) : 0xFFFF; abMemIdx = g0 ? rdw(g0 + 0x74) : 0xFFFF; }
        { DWORD b0 = rdw(g_base + A(0x9C39E0)); abPlF = (b0 && abGrpIdx < 0xFA) ? b0 + 0x628 + abGrpIdx * 0x1BC : 0; }   /* (258) */
        /* (75) オートの間だけ プレイヤー(TypeID 0)の受けるダメージを 1/PlayerDamageScale に([HpScale] Mode=1 の 0 の代わり) */
        ab_savedDmg0 = hpDmgTable[0];
        if (cfg.abDmgScale != 1.0) hpDmgTable[0] = (float)(1.0 / cfg.abDmgScale);
        abUnit = unit; abActor = actor; abInput = abInputSeen; abOn = 1; ab_toggles++; abPending = 1; ab_lastBase = 0x14;
        mod_log("[オートバトル] 入れました(動く物 %08lX、体 %08lX、入力の部品 %08lX、+D0 %08lX)", unit, actor, abInput, rdw(unit + 0xD0));
    } else if (!on && abOn) {
        abOn = 0; abInput = 0; abPending = 2; abGrpIdx = 0xFFFF; abMemIdx = 0xFFFF; abPlF = 0;
        hpDmgTable[0] = ab_savedDmg0;
        if (ab_savedUnit && ab_saved84) *(volatile DWORD *)(ab_savedUnit + 0xD0) |= AB_BIT;
        if (ab_savedUnit) { *(volatile BYTE *)(ab_savedUnit + 0xDA) = (BYTE)ab_savedDA; *(volatile BYTE *)(ab_savedUnit + 0xD9) = (BYTE)ab_savedD9;
            if (!ab_savedD4) *(volatile DWORD *)(ab_savedUnit + 0xD4) &= ~AB_D4; }
        abDetourOn = 0; abExtraLo = 0; abSwLo = 0;
        ab_toggles++;
        mod_log("[オートバトル] 切りました");
    }
}
/* ゲームのスレッドで呼ぶ(hk_abGate1 から)。abPending = 1: プレイヤーの部隊に進軍の命令を出し直す / 2: 命令を消す */
void __cdecl ab_gameTick(void)
{
    DWORD op = abPending, base0, b9, unit = abUnit, g, grp, gi;
    int army, i, best = -1, bestV = 0, votes[20];
    abPending = 0;
    base0 = rdw(g_base + A(0x9C39E0)); b9 = rdw(g_base + A(0x9C39C8));
    if (!base0 || !b9 || !unit || !(g = rdw(unit + 0x80)) || !(grp = rdw(g + 0x78))) return;
    gi = rdw(grp + 0x70);
    if (gi >= 0xFA || !(rdw(grp + 0x90) & 1)) return;
    if (op == 2) { mc_clearOrder(grp); return; }
    army = (int)rdw(base0 + 0x628 + gi * 0x1BC + 0x40);
    if (army != 0 && army != 1) return;
    /* (70) 自軍の本陣の近くに敵の武将がいれば、本陣を守る命令(6)。命令を優先の印も立てる(途中の戦いをやめて戻る) */
    {
        DWORD camp = rdw(base0 + 0x58 + army * 0x2E8 + 0x78);
        if (camp < 20) {
            DWORD rec = base0 + 0xDC5BC + camp * 0x2E8;
            if ((int)rdw(rec + 0x1E0) == army && mc_enemyNear(army, rec)) {
                if (rdw(grp + 0x84) != 6 || *(volatile BYTE *)(grp + 0xA5) != (BYTE)camp) {
                    mc_setOrderBase(grp, 6, camp);
                    ab_defendCount++;
                    mod_log("[オートバトル] 本陣 %lu の近くに敵 → プレイヤーの部隊に本陣を守る命令", camp);
                }
                mc_strict(grp);
                ab_lastBase = 0x14;
                return;
            }
        }
    }
    /* 今の目標の拠点がまだ敵の物なら、そのまま */
    if (rdw(grp + 0x84) == 4) {
        BYTE a5 = *(volatile BYTE *)(grp + 0xA5);
        if (a5 < 20 && (int)rdw(base0 + 0xDC5BC + a5 * 0x2E8 + 0x1E0) != army) return;
    }
    /* 同じ軍の武将の部隊が一番多く攻めている拠点。無ければプレイヤーから一番近い、自軍でない拠点 */
    memset(votes, 0, sizeof(votes));
    for (i = 1; i <= 40; i++) {   /* (299) */
        DWORD o = b9 + i * 0xBC;
        BYTE a5;
        if (o == grp || !(rdw(o + 0x90) & 1) || rdw(o + 0x70) != (DWORD)i) continue;
        if ((int)rdw(base0 + 0x628 + i * 0x1BC + 0x40) != army || rdw(o + 0x84) != 4 || !grp_isOff(base0, (DWORD)i)) continue;
        a5 = *(volatile BYTE *)(o + 0xA5);
        if (a5 < 20 && (int)rdw(base0 + 0xDC5BC + a5 * 0x2E8 + 0x1E0) != army) votes[a5]++;
    }
    for (i = 0; i < 20; i++) if (votes[i] > bestV) { bestV = votes[i]; best = i; }
    if (best < 0) {
        float bd = 1e30f, px = *(volatile float *)(unit + 0x34), pz = *(volatile float *)(unit + 0x3C);
        for (i = 0; i < 20; i++) {
            DWORD rec = base0 + 0xDC5BC + i * 0x2E8;
            float dx, dz;
            if ((int)rdw(rec + 0x1E0) == army) continue;
            if ((int)rdw(rec + 0x1E0) != 0 && (int)rdw(rec + 0x1E0) != 1) continue;
            dx = *(volatile float *)(rec + 0x00) - px; dz = *(volatile float *)(rec + 0x08) - pz;
            if (dx * dx + dz * dz < bd) { bd = dx * dx + dz * dz; best = i; }
        }
    }
    if (best < 0) {
        /* (75) 攻める拠点が無い(侵攻戦の最後など): 敵の総大将(部隊 21)、居なければ一番近い敵の武将の部隊を撃破する命令(3) */
        DWORD tg = 0xFFFF, cur = rdw(grp + 0x78);
        float bd = 1e30f, px = *(volatile float *)(unit + 0x34), pz = *(volatile float *)(unit + 0x3C);
        if (rdw(grp + 0x84) == 3 && cur >= 1 && cur <= 40) {
            DWORD o = b9 + cur * 0xBC;
            if ((rdw(o + 0x90) & 1) && rdw(o + 0x70) == cur && (int)rdw(base0 + 0x628 + cur * 0x1BC + 0x40) != army) return;   /* 今の相手がまだいる */
        }
        for (i = 1; i <= 40; i++) {
            DWORD o = b9 + i * 0xBC;
            float dx, dz;
            if (i > 10 && i < 21) continue;
            if (o == grp || !(rdw(o + 0x90) & 1) || rdw(o + 0x70) != (DWORD)i) continue;
            if ((int)rdw(base0 + 0x628 + i * 0x1BC + 0x40) == army || !grp_isOff(base0, (DWORD)i)) continue;
            if (i == 21) { tg = 21; break; }
            dx = *(volatile float *)(o + 0x00) - px; dz = *(volatile float *)(o + 0x08) - pz;
            if (dx * dx + dz * dz < bd) { bd = dx * dx + dz * dz; tg = (DWORD)i; }
        }
        if (tg == 0xFFFF) return;
        mc_setOrderUnit(grp, 3, tg);
        ab_orderCount++;
        if (tg + 100 != ab_lastBase) { ab_lastBase = tg + 100; mod_log("[オートバトル] 攻める拠点が無いので、プレイヤーの部隊に 部隊 %lu を撃破する命令", tg); }
        return;
    }
    mc_setOrderBase(grp, 4, (DWORD)best);
    ab_orderCount++;
    if ((DWORD)best != ab_lastBase) { ab_lastBase = best; mod_log("[オートバトル] プレイヤーの部隊に 拠点 %d への進軍の命令(同じ軍の部隊 %d)", best, bestV); }
}
/* (71) 行動の調べ: 戦っている(隊員の段階 +0x80 = 5)時の 動く物 +0x88(AI の今の行動の番号)を 30 ミリ秒ごとに数える。
   0 = プレイヤー(オートの時)/ 1 = ほかの武将。AI の強さ +0xDB と考える間隔 +0xE4 も足していく */
static DWORD ab_act[2][256], ab_actN[2], ab_lvSum[2], ab_e4Sum[2], ab_da[256], ab_d9[256], ab_d4And = 0xFFFFFFFF, ab_d4Or, ab_tgt[2], ab_tgt40[2];
static void ab_sample(DWORD unitP)
{
    DWORD b9 = rdw(g_base + A(0x9C39C8)), base0 = rdw(g_base + A(0x9C39E0)), ut, i;
    if (!b9 || !base0) return;
    ut = b9 + 0x237F8;
    for (i = 0; i < 150; i++) {
        DWORD u = ut + i * 0xE8, m, a;
        int k;
        if (!(*(volatile BYTE *)(u + 0xD0) & 1)) continue;
        k = (u == unitP) ? 0 : 1;
        if (k == 1 && !near_isOfficerC(base0, i)) continue;
        m = rdw(u + 0x80);
        if (!m || rdw(m + 0x80) != 5) continue;
        a = rdw(u + 0x88);
        ab_act[k][a & 0xFF]++; ab_actN[k]++;
        ab_lvSum[k] += *(volatile BYTE *)(u + 0xDB); ab_e4Sum[k] += *(volatile WORD *)(u + 0xE4);
        if (k == 1) { ab_da[*(volatile BYTE *)(u + 0xDA)]++; ab_d9[*(volatile BYTE *)(u + 0xD9)]++; ab_d4And &= rdw(u + 0xD4); ab_d4Or |= rdw(u + 0xD4); }
        {
            DWORD t = rdw(u + 0x90);
            if (t && !IsBadReadPtr((void *)t, 0xE8)) { ab_tgt[k]++; if (rdw(t + 0xD4) & 0x40) ab_tgt40[k]++; }
        }
    }
}
/* (76) 敵の兵長・兵の与えるダメージ。当たりの処理(+688420)の中で HP が減る時(hk_hpDmg)に呼ぶ。
   当てた側の体(当たりの情報 +0x60)を 150 の動く物から探し、プレイヤーの敵の軍で、武将でなければ種類を決める:
   0 = 拠点兵長(本体 +0x0C=0、TypeID 100〜201)、1 = 遊撃隊長(本体、TypeID 202〜249)、2 = 兵(それ以外)。倍率は atkMul に入れ、掛けるなら 1 を返す */
static DWORD ea_cnt[6], ea_tid[2][256], ea_lastBody, ea_lastIdx;
static int ea_unitArmy(DWORD base0, DWORD u)
{
    DWORD m = rdw(u + 0x80), g, gi;
    if (!m || !(g = rdw(m + 0x78)) || (gi = rdw(g + 0x70)) >= 0xFA) return -1;
    return (int)rdw(base0 + 0x628 + gi * 0x1BC + 0x40);
}
/* 動く物の番号 → 種類(0 拠点兵長 / 1 遊撃隊長 / 2 兵)。プレイヤーの敵でない・武将・分からない時は -1 */
static int ea_classOf(DWORD base0, DWORD ut, DWORD idx)
{
    DWORD pt = rdw(g_base + A(0x9C39E4)), p, member, m6, tid;
    int army, parmy;
    if (!pt || rdw(pt + 0x110) >= 150 || idx >= 150) return -1;
    parmy = ea_unitArmy(base0, ut + rdw(pt + 0x110) * 0xE8);
    army = ea_unitArmy(base0, ut + idx * 0xE8);
    if (army < 0 || army == parmy || near_isOfficerC(base0, idx)) return -1;
    p = base0 + 0x75B80 + idx * 0x38; member = rdw(p + 0x0C); m6 = rdw(p + 0x08);
    tid = m6 < 600 ? rdw(base0 + 0x1B7C0 + m6 * 0x268 + 0x44) : 0xFFFF;
    if (member == 0 && tid >= 202 && tid <= 249) return 1;
    if (member == 0 && tid >= 100 && tid <= 201) return 0;
    return 2;
}
/* (77) +7274CE から: 動く物 +0xE4 に書く値。敵の兵長・兵なら 1/AttackRate にする(最低 10) */
static DWORD es_e4Count[3], es_rowCount[3], es_diffCount[3];
static int es_unitClass(DWORD unit)
{
    DWORD b9 = rdw(g_base + A(0x9C39C8)), base0 = rdw(g_base + A(0x9C39E0)), ut;
    if (!b9 || !base0 || !unit) return -1;
    ut = b9 + 0x237F8;
    if (unit < ut || (unit - ut) % 0xE8 || (unit - ut) / 0xE8 >= 150) return -1;
    return ea_classOf(base0, ut, (unit - ut) / 0xE8);
}
/* (79) AI の処理の中で難易度を聞かれた時(+7FE0 = [9C39F4]+0x30 / +8020 = +0x34): 敵の兵長・兵なら設定の難易度を返す。
   実機: 天国 = +30 0 / +34 0、修羅 = +30 4 / +34 5 → 設定 D に対して +34 = D、+30 = D(5 なら 4) */
int __cdecl es_diff(DWORD unit, DWORD which, DWORD val)
{
    int c = es_unitClass(unit), d;
    if (c < 0 || (d = cfg.eaDiff[c]) < 0) return (int)val;
    es_diffCount[c]++;
    if (which == 0) return d >= 5 ? 4 : d;
    return d;
}
/* (80) 難易度は +7FE0 / +8020 を通さず [9C39F4]+0x30 / +0x34 を直接読む所が AI の中に多い(+703B65 / +704953 / +713460 / +71373C / +729BD1 / +737B1A / +767A9C …)。
   1 人分の AI(+77CBF0)の間だけ、敵の兵長・兵なら難易度そのものを書き換え、終わったら戻す(ゲームのスレッドの中だけ) */
static DWORD es_swapAddr, es_sv30, es_sv34, es_swapCount[3];
/* (83) 画面外の進軍: +7544FE(hk_offMove)から。隊員の記録 → 部隊 → 軍。プレイヤーと同じ軍なら味方の倍率、違えば敵の倍率。
   部隊の命令が 防御(6)で目標がその軍の本陣なら、守りに戻る倍率も掛ける */
static DWORD om_cnt[2], om_defCnt[2];
int __cdecl om_factor(DWORD mem)
{
    DWORD base0 = rdw(g_base + A(0x9C39E0)), b9 = rdw(g_base + A(0x9C39C8)), pt = rdw(g_base + A(0x9C39E4)), grp, gi, p1;
    int army, parmy, side;
    double f;
    if (!mem || !base0 || !b9 || !pt || (p1 = rdw(pt + 0x110)) >= 150) return 0;
    if (!(grp = rdw(mem + 0x78)) || (gi = rdw(grp + 0x70)) >= 0xFA) return 0;
    army = (int)rdw(base0 + 0x628 + gi * 0x1BC + 0x40);
    parmy = ea_unitArmy(base0, b9 + 0x237F8 + p1 * 0xE8);
    if (army < 0 || parmy < 0) return 0;
    side = (army == parmy) ? 0 : 1;
    f = cfg.omSpeed[side];
    if (rdw(grp + 0x84) == 6 && (army == 0 || army == 1) && *(volatile BYTE *)(grp + 0xA5) == (BYTE)rdw(base0 + 0x58 + army * 0x2E8 + 0x78)) {
        f *= cfg.omDefend[side]; om_defCnt[side]++;
    }
    if (f == 1.0) return 0;
    om_cnt[side]++;
    omMul = (float)f;
    return 1;
}
/* (81) 自分の本陣の耐久力(画面の HP の一覧に出す、overlay.c から)。本陣 = 軍の記録 [基準]+0x58+軍×0x2E8 の +0x78 の拠点、
   耐久力 = 拠点の記録 +0xB8(+710840 が毎秒 素の値 +0xBC と その拠点にいる武将などの和で書く = 戦場情報の耐久力)。無ければ 0 を返す */
int __cdecl mc_ownCamp(int *dur, int *owner)
{
    DWORD base0 = rdw(g_base + A(0x9C39E0)), b9 = rdw(g_base + A(0x9C39C8)), pt = rdw(g_base + A(0x9C39E4)), p1, camp, rec;
    int army;
    if (!base0 || !b9 || !pt || (p1 = rdw(pt + 0x110)) >= 150) return 0;
    army = ea_unitArmy(base0, b9 + 0x237F8 + p1 * 0xE8);
    if (army != 0 && army != 1) return 0;
    camp = rdw(base0 + 0x58 + army * 0x2E8 + 0x78);
    if (camp >= 20) return 0;
    rec = base0 + 0xDC5BC + camp * 0x2E8;
    *dur = (int)rdw(rec + 0xB8);
    *owner = ((int)rdw(rec + 0x1E0) == army) ? 1 : 0;
    return 1;
}
void __cdecl es_enter(DWORD unit)
{
    DWORD d = rdw(g_base + A(0x9C39F4));
    int c, v;
    es_swapAddr = 0;
    if (!d || IsBadWritePtr((void *)(d + 0x30), 8)) return;
    c = es_unitClass(unit);
    if (c < 0 || (v = cfg.eaDiff[c]) < 0) return;
    es_sv30 = rdw(d + 0x30); es_sv34 = rdw(d + 0x34); es_swapAddr = d;
    *(volatile DWORD *)(d + 0x30) = (DWORD)(v >= 5 ? 4 : v);
    *(volatile DWORD *)(d + 0x34) = (DWORD)v;
    es_swapCount[c]++;
}
void __cdecl es_leave(void)
{
    DWORD d = es_swapAddr;
    if (!d) return;
    *(volatile DWORD *)(d + 0x30) = es_sv30; *(volatile DWORD *)(d + 0x34) = es_sv34;
    es_swapAddr = 0;
}
int __cdecl es_e4(DWORD unit, DWORD val)
{
    {   /* (79) +0xD9(AI の表の行)は +6DAF10 で毎回 決め直される。同じ回の後のここで、敵の兵長・兵なら設定の行にする */
        int c = es_unitClass(unit);
        if (c >= 0 && cfg.eaRow[c] >= 0) { *(volatile BYTE *)(unit + 0xD9) = (BYTE)cfg.eaRow[c]; es_rowCount[c]++; }
    }
    DWORD b9 = rdw(g_base + A(0x9C39C8)), base0 = rdw(g_base + A(0x9C39E0)), ut;
    int c;
    val &= 0xFFFF;
    if (!b9 || !base0 || !unit) return (int)val;
    ut = b9 + 0x237F8;
    if (unit < ut || (unit - ut) % 0xE8 || (unit - ut) / 0xE8 >= 150) return (int)val;
    c = ea_classOf(base0, ut, (unit - ut) / 0xE8);
    if (c < 0 || cfg.eaRate[c] == 1.0) return (int)val;
    es_e4Count[c]++;
    val = (DWORD)(val / cfg.eaRate[c] + 0.5);
    if (val < 10) val = 10;
    if (val > 0xFFFE) val = 0xFFFE;
    return (int)val;
}
int __cdecl ea_factor(void)
{
    DWORD hc = hitCur, body, b9, base0, tab, pt, ut, i, idx = 0xFFFF, p, member, m6, tid;
    int army, parmy, cls;
    if (!hc || IsBadReadPtr((void *)hc, 0x64)) return 0;
    body = rdw(hc + 0x60);
    b9 = rdw(g_base + A(0x9C39C8)); base0 = rdw(g_base + A(0x9C39E0)); tab = rdw(g_base + A(0x9C3A28)); pt = rdw(g_base + A(0x9C39E4));
    if (!body || !b9 || !base0 || !tab || !pt) return 0;
    ut = b9 + 0x237F8;
    if (body == ea_lastBody && ea_lastIdx < 150 && rdw(tab + rdw(ut + ea_lastIdx * 0xE8 + 0x7C) * 4 + 0xDC) == body) idx = ea_lastIdx;
    else for (i = 0; i < 150; i++) {
        DWORD u = ut + i * 0xE8, h = rdw(u + 0x7C);
        if (h < 0x2000 && rdw(tab + h * 4 + 0xDC) == body) { idx = i; break; }
    }
    if (idx >= 150) { ea_cnt[4]++; return 0; }
    ea_lastBody = body; ea_lastIdx = idx;
    if (rdw(pt + 0x110) >= 150) return 0;
    parmy = ea_unitArmy(base0, ut + rdw(pt + 0x110) * 0xE8);
    army = ea_unitArmy(base0, ut + idx * 0xE8);
    if (army < 0 || army == parmy) return 0;
    if (near_isOfficerC(base0, idx)) { ea_cnt[5]++; return 0; }
    p = base0 + 0x75B80 + idx * 0x38;
    member = rdw(p + 0x0C); m6 = rdw(p + 0x08);
    tid = m6 < 600 ? rdw(base0 + 0x1B7C0 + m6 * 0x268 + 0x44) : 0xFFFF;
    if (member == 0 && tid >= 202 && tid <= 249) cls = 1;
    else if (member == 0 && tid >= 100 && tid <= 201) cls = 0;
    else cls = 2;
    ea_cnt[cls]++;
    if (tid < 256) ea_tid[member == 0 ? 0 : 1][tid]++;
    if (cfg.eaDmg[cls] == 1.0) return 0;
    atkMul = (float)cfg.eaDmg[cls];
    ea_cnt[3]++;
    return 1;
}
/* (76) 攻撃の頻度の調べ: プレイヤーから 1500 以内の敵の 拠点兵長 / 遊撃隊長 / 兵 の 行動 +0x88・AI の間隔 +0xE4・待ち +0xC0・表の行 +0xD9 を 30 ミリ秒ごとに数える */
static BYTE es_last[150];
static DWORD es_ent[3][256], es_enterN[3], es_t0, es_t1;
static DWORD es_n[3], es_act[3][256], es_e4s[3], es_c0[3], es_c0n[3], es_d9[3][32], es_lv[3];
static void ea_sample(DWORD punit)
{
    DWORD b9 = rdw(g_base + A(0x9C39C8)), base0 = rdw(g_base + A(0x9C39E0)), ut, i;
    float px, pz;
    int parmy;
    if (!b9 || !base0 || !punit) return;
    if (es_t1 && GetTickCount() - es_t1 > 10000) {   /* 10 秒以上 戦場の外だった = 次の戦い → 数え直す */
        memset(es_n, 0, sizeof(es_n)); memset(es_act, 0, sizeof(es_act)); memset(es_e4s, 0, sizeof(es_e4s)); memset(es_c0, 0, sizeof(es_c0));
        memset(es_c0n, 0, sizeof(es_c0n)); memset(es_d9, 0, sizeof(es_d9)); memset(es_lv, 0, sizeof(es_lv));
        memset(es_ent, 0, sizeof(es_ent)); memset(es_enterN, 0, sizeof(es_enterN)); memset(ea_cnt, 0, sizeof(ea_cnt)); memset(ea_tid, 0, sizeof(ea_tid));
        es_t0 = 0;
    }
    if (!es_t0) es_t0 = GetTickCount();
    es_t1 = GetTickCount();
    ut = b9 + 0x237F8;
    px = *(volatile float *)(punit + 0x34); pz = *(volatile float *)(punit + 0x3C);
    parmy = ea_unitArmy(base0, punit);
    for (i = 0; i < 150; i++) {
        DWORD u = ut + i * 0xE8, p, member, m6, tid;
        float dx, dz;
        int cls, army;
        if (u == punit || !(*(volatile BYTE *)(u + 0xD0) & 1)) continue;
        dx = *(volatile float *)(u + 0x34) - px; dz = *(volatile float *)(u + 0x3C) - pz;
        if (dx * dx + dz * dz > 1500.0f * 1500.0f) continue;
        army = ea_unitArmy(base0, u);
        if (army < 0 || army == parmy || near_isOfficerC(base0, i)) continue;
        p = base0 + 0x75B80 + i * 0x38; member = rdw(p + 0x0C); m6 = rdw(p + 0x08);
        tid = m6 < 600 ? rdw(base0 + 0x1B7C0 + m6 * 0x268 + 0x44) : 0xFFFF;
        cls = (member == 0 && tid >= 202 && tid <= 249) ? 1 : (member == 0 && tid >= 100 && tid <= 201) ? 0 : 2;
        es_n[cls]++;
        es_act[cls][rdw(u + 0x88) & 0xFF]++;
        {   /* (78) 行動が変わった(新しく選んだ)回数 */
            BYTE a = (BYTE)rdw(u + 0x88);
            if (a != es_last[i]) { es_last[i] = a; es_ent[cls][a]++; es_enterN[cls]++; }
        }
        es_e4s[cls] += *(volatile WORD *)(u + 0xE4);
        es_lv[cls] += *(volatile BYTE *)(u + 0xDB);
        if (rdw(u + 0xC0)) { es_c0[cls] += rdw(u + 0xC0); es_c0n[cls]++; }
        es_d9[cls][*(volatile BYTE *)(u + 0xD9) & 31]++;
    }
}
/* (90) 立ったまま何もしない武将に相手を選び直させる(ab_thread から 30 ミリ秒ごと。中身は 0.5 秒ごと) */
static float id_x[150], id_z[150];
static DWORD id_t0[150], id_last, idKick, idKickNone, idKickDead, idKickFar, idKickOk, idClear, idAct[256];
static void idle_sample(void)
{
    DWORD now = GetTickCount(), b9, base0, pt, p1 = 0xFFFF, p2 = 0xFFFF, ut, i;
    if (!cfg.idleSec || now - id_last < 500) return;
    id_last = now;
    b9 = rdw(g_base + A(0x9C39C8)); base0 = rdw(g_base + A(0x9C39E0)); pt = rdw(g_base + A(0x9C39E4));
    if (!b9 || !base0) return;
    if (pt) { p1 = rdw(pt + 0x110); p2 = rdw(pt + 0x390); }
    ut = b9 + 0x237F8;
    for (i = 0; i < 150; i++) {
        DWORD u = ut + i * 0xE8, t, j;
        float x, z, dx, dz;
        int army, foe = 0, kind;
        if (!(*(volatile BYTE *)(u + 0xD0) & 1)) { id_t0[i] = 0; continue; }
        if (i == p1 || i == p2 || (!cfg.idleAll && !near_isOfficerC(base0, i))) { id_t0[i] = 0; continue; }
        x = *(volatile float *)(u + 0x34); z = *(volatile float *)(u + 0x3C);
        dx = x - id_x[i]; dz = z - id_z[i];
        if (!id_t0[i] || dx * dx + dz * dz > 100.0f * 100.0f) { id_x[i] = x; id_z[i] = z; id_t0[i] = now; continue; }
        if (now - id_t0[i] < (DWORD)cfg.idleSec * 1000) continue;
        id_t0[i] = now;
        army = ea_unitArmy(base0, u);
        if (army < 0) continue;
        for (j = 0; j < 150 && !foe; j++) {   /* 2000 以内に敵がいる時だけ(拠点で待っているだけの武将には触らない) */
            DWORD v = ut + j * 0xE8;
            int a2;
            if (j == i || !(*(volatile BYTE *)(v + 0xD0) & 1)) continue;
            dx = *(volatile float *)(v + 0x34) - x; dz = *(volatile float *)(v + 0x3C) - z;
            if (dx * dx + dz * dz > 2000.0f * 2000.0f) continue;
            a2 = ea_unitArmy(base0, v);
            if (a2 >= 0 && a2 != army) foe = 1;
        }
        if (!foe) continue;
        t = rdw(u + 0x90);
        kind = 0;   /* 0 相手なし / 1 倒れている / 2 遠い / 3 普通 */
        if (t >= ut && t < ut + 150 * 0xE8 && (t - ut) % 0xE8 == 0) {
            DWORD ti = (t - ut) / 0xE8;
            dx = *(volatile float *)(t + 0x34) - x; dz = *(volatile float *)(t + 0x3C) - z;
            kind = !(*(volatile BYTE *)(t + 0xD0) & 1) ? 1 : dx * dx + dz * dz > 2500.0f * 2500.0f ? 2 : 3;
            if ((kind == 1 || kind == 2) && ti != p1 && ti != p2) idClear++;   /* (272) 別のスレッドなので +0x90 は消さない(選び直しの印だけ。消すと +0xD0 bit1 が残って落ちる) */
        } else if (t) kind = 3;
        if (kind == 0) idKickNone++; else if (kind == 1) idKickDead++; else if (kind == 2) idKickFar++; else idKickOk++;
        InterlockedOr((volatile LONG *)(u + 0xD0), 4);
        idKick++;
        idAct[rdw(u + 0x88) & 0xFF]++;
    }
}
/* (248) [Rescue] 依頼戦の「これで手当てしろ」と同じように: 味方の武将(プレイヤー以外)の HP が HpBelow % より少ない時、
   プレイヤーが Range 以内に近づくと HP を HealTo % まで回復し、画面の上に「(名前)を救援」を出す。同じ武将は Cooldown 秒あける */
static int rsEnable, rsBelow = 30, rsTo = 100, rsCool = 60; static float rsRange = 400; static DWORD rsLast, rsT[150], rsCnt, rsSeenLow; static DWORD rsRowSeen[150];
extern void ov_toastRescue(int typeId, DWORD owner, int from, int to);
static void rescue_tick(void)
{
    DWORD now = GetTickCount(), b9, base0, pt, p1, ut, i, pu;
    float px, pz;
    int parmy;
    if (!rsEnable || now - rsLast < 200) return;
    rsLast = now;
    b9 = rdw(g_base + A(0x9C39C8)); base0 = rdw(g_base + A(0x9C39E0)); pt = rdw(g_base + A(0x9C39E4));
    if (!b9 || !base0 || !pt || (p1 = rdw(pt + 0x110)) >= 150 || IsBadWritePtr((void *)(base0 + 0x75B80), 150 * 0x38)) return;
    ut = b9 + 0x237F8; pu = ut + p1 * 0xE8;
    parmy = ea_unitArmy(base0, pu);
    if (parmy != 0 && parmy != 1) parmy = 0;
    px = *(volatile float *)(pu + 0x34); pz = *(volatile float *)(pu + 0x3C);
    for (i = 0; i < 150; i++) {
        DWORD r = base0 + 0x75B80 + i * 0x38, m = rdw(r + 8), u = ut + i * 0xE8, ty;
        volatile float *cur = (volatile float *)(r + 0x14), *mx = (volatile float *)(r + 0x1C);
        float dx, dz, ratio;
        if (i == p1 || i == rdw(pt + 0x390) || m >= 600 || rdw(r + 0x0C) != 0 || !near_isOfficerC(base0, i)) continue;
        if (!(*mx > 0.0f) || !(*cur > 0.0f) || !(*(volatile BYTE *)(u + 0xD0) & 1)) continue;
        if (ea_unitArmy(base0, u) != parmy) continue;
        if (rsRowSeen[i] != m + 1) { rsRowSeen[i] = m + 1; rsT[i] = 0; }   /* 別の武将になった */
        ratio = *cur / *mx;
        if (ratio * 100.0f >= (float)rsBelow) continue;
        rsSeenLow++;
        if (rsT[i] && now - rsT[i] < (DWORD)rsCool * 1000) continue;
        dx = *(volatile float *)(u + 0x34) - px; dz = *(volatile float *)(u + 0x3C) - pz;
        if (dx * dx + dz * dz > rsRange * rsRange) continue;
        {   float nv = *mx * (float)rsTo / 100.0f;
            int from = (int)(ratio * 100.0f + 0.5f);
            if (nv <= *cur) continue;
            *cur = nv;
            rsT[i] = now; rsCnt++;
            ty = rdw(base0 + 0x1B7C0 + m * 0x268 + 0x44);
            ov_toastRescue((int)ty, rdw(base0 + 0x1B7C0 + m * 0x268 + 0x30), from, rsTo);
            mod_log("[手当て] (248) 番号 %lu(TypeID %lu)の HP %d%% → %d%%", i, ty, from, rsTo);
        }
    }
}
/* (244) 護衛の武将(部隊 +0x84 = 7)の EscortNearRange 以内に 敵の武将がいて、今の相手(+0x90)が武将でなければ、0.5 秒ごとに 相手を選び直す印(+0xD0 bit2)。
   選び直すと +774C10 → 3 番目の候補(near_pick)で その武将を選ぶ。護衛の武将はそのままだと相手を選び直さないことがある */
static DWORD ek_last, ekKick, ekTgtOff, ekTgtOther, ekTgtNone, ekSeen, ekDa[256], ekAct[256], ekForce, ekKept, ekLost, ekSet[150], ekD4[4], ekDe[3], ekB4[150], ekB4Set, ekB4Clr, ekLostB4[2], ekP1 = 0xFFFF, ekP2 = 0xFFFF, ekPl;
int ekForceOn = 0;
static void esc_kick(void)
{
    DWORD now = GetTickCount(), b9, base0, ut, i;
    if (!cfg.aiNearest || escNearR <= 0 || !ekForceOn || now - ek_last < 250) return;   /* (247) 調べ・相手を入れるのは EscortForceTarget=1 の時だけ */
    ek_last = now;
    b9 = rdw(g_base + A(0x9C39C8)); base0 = rdw(g_base + A(0x9C39E0));
    if (!b9 || !base0) return;
    ut = b9 + 0x237F8;
    {   DWORD pt = rdw(g_base + A(0x9C39E4)); ekP1 = pt ? rdw(pt + 0x110) : 0xFFFF; ekP2 = pt ? rdw(pt + 0x390) : 0xFFFF; }
    for (i = 0; i < 150; i++) {
        DWORD u = ut + i * 0xE8, mm, sq, t, j, best = 0;
        if (i == ekP1 || i == ekP2) {   /* (247) プレイヤーは触らない(護衛を連れると プレイヤーの部隊も命令 7 になり、246 でプレイヤーの相手と +D4 を書いていた) */
            if (ekB4[i]) { InterlockedAnd((volatile LONG *)(u + 0xD4), ~0x10); ekB4[i] = 0; ekB4Clr++; }
            ekSet[i] = 0; ekPl++; continue;
        }
        float x, z, bd = escNearR * escNearR;
        int army;
        if (!(*(volatile BYTE *)(u + 0xD0) & 1) || !near_isOfficerC(base0, i)) { ekSet[i] = 0; ekB4[i] = 0; continue; }
        mm = rdw(u + 0x80); sq = mm ? rdw(mm + 0x78) : 0;
        if (!sq || rdw(sq + 0x84) != 7) { ekSet[i] = 0; if (ekB4[i]) { InterlockedAnd((volatile LONG *)(u + 0xD4), ~0x10); ekB4[i] = 0; ekB4Clr++; } continue; }
        ekSeen++;
        {   DWORD d4 = rdw(u + 0xD4); ekD4[((d4 >> 2) & 1) | ((d4 >> 3) & 2)]++; }
        ekDa[*(volatile BYTE *)(u + 0xDA)]++; ekAct[rdw(u + 0x88) & 0xFF]++;
        t = rdw(u + 0x90);
        if (ekSet[i]) { if (t == ekSet[i]) ekKept++; else { ekLost++; ekLostB4[(rdw(u + 0xD4) >> 4) & 1]++; } ekSet[i] = 0; }   /* 前に入れた相手が残っているか */
        army = ea_unitArmy(base0, u);
        if (army < 0) continue;
        x = *(volatile float *)(u + 0x34); z = *(volatile float *)(u + 0x3C);
        for (j = 0; j < 150; j++) {
            DWORD v = ut + j * 0xE8;
            float dx, dz, d;
            int a2;
            if (j == i || !(*(volatile BYTE *)(v + 0xD0) & 1) || !near_isOfficerC(base0, j)) continue;
            dx = *(volatile float *)(v + 0x34) - x; dz = *(volatile float *)(v + 0x3C) - z; d = dx * dx + dz * dz;
            if (d > bd) continue;
            a2 = ea_unitArmy(base0, v);
            if (a2 >= 0 && a2 != army) { bd = d; best = v; }
        }
        if (!best) { if (ekB4[i]) { InterlockedAnd((volatile LONG *)(u + 0xD4), ~0x10); ekB4[i] = 0; ekB4Clr++; } continue; }
        {   /* (246) +76A2C0(敵か): 自分の +0xD4 の bit2 があり bit4 が無いと、相手の +0xDE(byte)が 自分の部隊の番号 +0x70 と同じ相手しか敵としない */
            BYTE de = *(volatile BYTE *)(best + 0xDE);
            ekDe[de >= 0xFA ? 2 : de == (BYTE)rdw(sq + 0x70) ? 0 : 1]++;
            /* (247) 246 の +D4 bit4 は効かなかった(近くの敵の武将の +DE はいつも なし)ので やめた */
        }
        if (t >= ut && t < ut + 150 * 0xE8 && (t - ut) % 0xE8 == 0) {
            if (near_isOfficerC(base0, (t - ut) / 0xE8) && (*(volatile BYTE *)(t + 0xD0) & 1)) { ekTgtOff++; continue; }   /* もう武将と戦っている */
            ekTgtOther++;
        } else ekTgtNone++;
        InterlockedOr((volatile LONG *)(u + 0xD0), 4);
        ekKick++;
        if (ekForceOn) { *(volatile DWORD *)(u + 0x90) = best; ekSet[i] = best; ekForce++; }   /* (245) 相手を直接入れる */
    }
}
/* (72→91) 引っかかりを抜ける(オートのプレイヤーと、[AI] OfficerUnstuck の時は ほかの武将も)。
   AI が歩かせているのに UnstuckSeconds の間に
     ・UnstuckDistance しか動いていない、または
     ・歩いた道のりが UnstuckDistance の 3 倍以上あるのに 差し引き 3 割しか進んでいない(左右に行ったり来たり・ぐるぐる回る)
   なら引っかかりとみなし、UnstuckSideMs だけ向きを ±90 度ずらす(左右を交互に)→ UnstuckJumpMs だけ前へ進みながらジャンプを繰り返す。
   その間に攻撃を受けた(HP が減った)・自分で攻撃した(プレイヤー)・相手が 400 以内にいる(ほかの武将)時は数えない(その場で戦っている・つかまれている) */
typedef struct { float ax, az, lx, lz, path, hp0; DWORD t0, moves0, phase, until, side; } UsState;
static UsState us[150];
static DWORD us_moves[150], us_detour[150], us_jumpOn[150], us_count, us_jumpCount, us_hitSkip, us_atkSkip, us_fightSkip;
static float us_add[150];
static DWORD ab_jumpCount, us_fwdCount;
/* (206) 引っかかりのジャンプ: UnstuckJumpInterval ごとに 0.15 秒だけ押す(既定 300 = 0.15 秒押す・0.15 秒離す)。
   間隔が短いと 輕功を持つ武将は 空中でもう一度押して空中ダッシュになり、2 回のジャンプで越えられる段差を越えられない */
/* (213) 引っかかりの通常攻撃: 横ずれ・斜め前は 0.15 秒ごとに押す・離す。ジャンプの間は 1 回のジャンプにつき 1 回だけ(押してから 0.3〜0.45 秒)。
   (206) でジャンプの間隔を空けたら その間 0.15 秒ごとに攻撃を連打して、空中攻撃が続き 早送りのように見えた */
static int us_atkPress(DWORD now, UsState *q)
{
    if (q->phase == 2) { DWORD t = (now - (q->until - (DWORD)cfg.abJumpMs)) % (DWORD)usJumpIv; return t >= 300 && t < 450; }
    return ((now / 150) & 1) != 0;
}
static int us_jumpPress(DWORD now, DWORD until) { return ((now - (until - (DWORD)cfg.abJumpMs)) % (DWORD)usJumpIv) < 150; }   /* 段階 2 の始めから数える(すぐ 1 回目) */
static float us_hp(DWORD base0, DWORD i) { return *(volatile float *)(base0 + 0x75B80 + i * 0x38 + 0x14); }
/* 1 人分。isPlayer = オートのプレイヤー(向きは abDetour*、ジャンプは abExtraLo)。戻り値 1 = 引っかかりとみなした */
static int us_step(DWORD base0, DWORD i, DWORD u, DWORD moves, int isPlayer)
{
    UsState *q = &us[i];
    DWORD now = GetTickCount(), W = (DWORD)cfg.abStuckMs;
    float x = *(volatile float *)(u + 0x34), z = *(volatile float *)(u + 0x3C), dx, dz, d = (float)cfg.abStuckDist;
    if (q->phase) {
        if (q->phase == 2 && isPlayer) abExtraLo = us_jumpPress(now, q->until) ? 0x2000004u : 0;   /* ジャンプ(bit2 + 押している bit25)を 0.15 秒ごとに押す・離す */
        if (isPlayer && ((q->phase != 2 && (usAtk & 1)) || (q->phase == 2 && (usAtk & 2))))   /* (198) 通常攻撃(□ bit0 + bit23)をジャンプと交互に */
            abExtraLo = (abExtraLo & ~0x800001u) | (us_atkPress(now, q) ? 0x800001u : 0);
        if ((int)(now - q->until) < 0) return 0;
        if (q->phase == 1 && usFwdMs > 0) {   /* (205) 横へずれた → 同じ側の斜め前(45 度)へ歩く */
            float add = q->side ? 0.7854f : -0.7854f;
            q->phase = 3; q->until = now + (DWORD)usFwdMs;
            if (isPlayer) { abDetourAdd = add; abExtraLo = 0; } else us_add[i] = add;
            us_fwdCount++;
            return 0;
        }
        if ((q->phase == 1 || q->phase == 3) && cfg.abJumpMs > 0) {   /* 横へずれた → 前へ進みながらジャンプ */
            q->phase = 2; q->until = now + (DWORD)cfg.abJumpMs;
            if (isPlayer) { abDetourAdd = 0.0f; ab_jumpCount++; } else { us_add[i] = 0.0f; us_jumpOn[i] = 1; us_jumpCount++; }
            return 0;
        }
        q->phase = 0;
        if (isPlayer) { abDetourOn = 0; abExtraLo = 0; } else { us_detour[i] = 0; us_jumpOn[i] = 0; }
        q->t0 = 0;
    }
    if (!q->t0) { q->t0 = now; q->ax = q->lx = x; q->az = q->lz = z; q->path = 0; q->moves0 = moves; q->hp0 = us_hp(base0, i); return 0; }
    dx = x - q->lx; dz = z - q->lz;
    q->path += sqrtf(dx * dx + dz * dz); q->lx = x; q->lz = z;
    if (now - q->t0 < W) return 0;
    {
        float net, hp = us_hp(base0, i);
        int stuck = 0;
        dx = x - q->ax; dz = z - q->az; net = sqrtf(dx * dx + dz * dz);
        if (moves - q->moves0 >= W * 60 / 1000 * 3 / 10 && (net < d || (q->path > 3.0f * d && net < 0.3f * q->path))) {
            if (hp < q->hp0) us_hitSkip++;
            else if (isPlayer && now - ab_lastAtk < 1000) us_atkSkip++;
            else {
                DWORD t = rdw(u + 0x90), ut = rdw(g_base + A(0x9C39C8)) + 0x237F8;
                if (!isPlayer && t >= ut && t < ut + 150 * 0xE8 && (*(volatile BYTE *)(t + 0xD0) & 1)) {
                    float tx = *(volatile float *)(t + 0x34) - x, tz = *(volatile float *)(t + 0x3C) - z;
                    if (tx * tx + tz * tz < 400.0f * 400.0f) { us_fightSkip++; goto next; }
                }
                stuck = 1;
            }
        }
        if (stuck) {
            float add;
            q->side ^= 1; add = q->side ? 1.5708f : -1.5708f;
            q->phase = 1; q->until = now + (DWORD)cfg.abSideMs;
            if (isPlayer) { abDetourAdd = add; abDetourOn = 1; ab_stuckCount++; } else { us_add[i] = add; us_detour[i] = 1; us_count++; }
            return 1;
        }
    }
next:
    q->t0 = now; q->ax = x; q->az = z; q->path = 0; q->moves0 = moves; q->hp0 = us_hp(base0, i);
    return 0;
}
static void ab_unstuck(DWORD unit)
{
    DWORD b9 = rdw(g_base + A(0x9C39C8)), base0 = rdw(g_base + A(0x9C39E0)), ut, i;
    if (!b9 || !base0) return;
    ut = b9 + 0x237F8;
    if (unit < ut || (i = (unit - ut) / 0xE8) >= 150) return;
    if (!abDetourOn && us[i].phase) { us[i].phase = 0; us[i].t0 = 0; }   /* オートを切って入れ直した時 */
    us_step(base0, i, unit, abAiMoveCount, 1);
}
/* (91) ほかの武将の引っかかり(ab_thread から 30 ミリ秒ごと) */
static void npc_unstuck(void)
{
    DWORD b9 = rdw(g_base + A(0x9C39C8)), base0 = rdw(g_base + A(0x9C39E0)), pt = rdw(g_base + A(0x9C39E4)), ut, i, p1 = 0xFFFF, p2 = 0xFFFF;
    if (!cfg.npcUnstuck || !b9 || !base0) return;
    if (pt) { p1 = rdw(pt + 0x110); p2 = rdw(pt + 0x390); }
    ut = b9 + 0x237F8;
    for (i = 0; i < 150; i++) {
        DWORD u = ut + i * 0xE8;
        if (i == p1 || i == p2 || !(*(volatile BYTE *)(u + 0xD0) & 1) || !near_isOfficerC(base0, i)) {
            if (us[i].phase || us_detour[i] || us_jumpOn[i]) { us[i].phase = 0; us_detour[i] = 0; us_jumpOn[i] = 0; }
            us[i].t0 = 0;
            continue;
        }
        us_step(base0, i, u, us_moves[i], 0);
    }
}
/* (91) hk_abAiStick(+6F0E59、AI が歩く向きを書く所)から、プレイヤー以外の分。歩いた回数を数え、引っかかりを抜ける間は向きをずらす。
   向き(小数のビット)を返す */
/* (207) AI に歩く向きを出させる(ガードしたまま横・後ろへ)。AI の向き(0〜2π、6.28 = 無し)と 相手の方の角度(+632840、体の向き +0x44 と同じ)の関係を
   相手に近づく行動 0x47 の間に学ぶ(a − 角度 と a + 角度 の どちらが一定か)。fd_until[i] の間 相手の方 + fd_off[i] へ歩かせる */
extern float __cdecl face_angle_call(DWORD fn, DWORD tgt, DWORD self);
DWORD fd_until[150]; float fd_off[150];
static double cal_c[2], cal_s[2]; static DWORD cal_n, fd_cnt, fd_fail;
static float stk_wrap(float a) { while (a < 0.0f) a += 6.2831853f; while (a >= 6.2831853f) a -= 6.2831853f; return a; }
static int tgt_angle(DWORD unit, DWORD ut, float *ang, float *dist)
{
    DWORD tbl = rdw(g_base + A(0x9C3A28)), t = rdw(unit + 0x90), si = rdw(unit + 0x7C), ti, so, to;
    float dx, dz, r;
    if (!tbl || t < ut || t >= ut + 150 * 0xE8 || (t - ut) % 0xE8 || !(*(volatile BYTE *)(t + 0xD0) & 1)) return 0;
    ti = rdw(t + 0x7C);
    if (si >= 0x96 || ti >= 0x96) return 0;
    so = rdw(tbl + 0xDC + si * 4); to = rdw(tbl + 0xDC + ti * 4);
    if (!so || !to || so == to) return 0;
    r = face_angle_call(g_base + A(0x632840), to, so);
    if (!(r > -100.0f && r < 100.0f)) return 0;
    dx = *(volatile float *)(t + 0x34) - *(volatile float *)(unit + 0x34); dz = *(volatile float *)(t + 0x3C) - *(volatile float *)(unit + 0x3C);
    if (dx * dx + dz * dz < faceMinD * faceMinD) { faceNear++; return 0; }   /* (390) 重なっている相手へは スティックを向けない */
    *ang = r; *dist = sqrtf(dx * dx + dz * dz);
    return 1;
}
/* 学んだ関係: 戻り値 = 向き(ang から)。sgn = +1 なら a = 角度 + 差、-1 なら a = −角度 + 差 */
static float cal_dir(float ang)
{
    int k = 0;
    double r0 = cal_c[0] * cal_c[0] + cal_s[0] * cal_s[0], r1 = cal_c[1] * cal_c[1] + cal_s[1] * cal_s[1];
    if (cal_n >= 30 && r1 > r0) k = 1;
    if (cal_n < 30) return stk_wrap(ang);
    return stk_wrap((k ? -ang : ang) + (float)atan2(cal_s[k], cal_c[k]));
}
DWORD __cdecl us_stick(DWORD unit, DWORD bits)
{
    DWORD b9 = rdw(g_base + A(0x9C39C8)), ut, i;
    float a;
    if (!b9 || !unit) return bits;
    ut = b9 + 0x237F8;
    if (unit < ut || (unit - ut) % 0xE8 || (i = (unit - ut) / 0xE8) >= 150) return bits;
    memcpy(&a, &bits, 4);
    if (fd_until[i]) {   /* (207) */
        float ang, dist;
        if ((int)(GetTickCount() - fd_until[i]) >= 0) fd_until[i] = 0;
        else if (tgt_angle(unit, ut, &ang, &dist)) {
            a = stk_wrap(cal_dir(ang) + fd_off[i]);
            memcpy(&bits, &a, 4); fd_cnt++;
            us_moves[i]++;
            return bits;
        } else fd_fail++;
    }
    if (!(a < 6.0f)) return bits;   /* 6.28 = 向き無し(止まる) */
    if (cal_n < 3000 && (rdw(unit + 0x88) & 0xFF) == 0x47 && !us_detour[i]) {   /* (207) 向きの関係を学ぶ */
        float ang, dist;
        if (tgt_angle(unit, ut, &ang, &dist) && dist > 300.0f) {
            cal_c[0] += cos(a - ang); cal_s[0] += sin(a - ang);
            cal_c[1] += cos(a + ang); cal_s[1] += sin(a + ang);
            cal_n++;
        }
    }
    us_moves[i]++;
    if (!us_detour[i]) return bits;
    a += us_add[i];
    if (a < 0.0f) a += 6.2831853f;
    if (a >= 6.2831853f) a -= 6.2831853f;
    memcpy(&bits, &a, 4);
    return bits;
}
/* (74) ゲームのスレッド(hk_abGate1、オートの時のプレイヤーの分)で 30 フレームごとに、相手に近づく行動 0x47 から攻撃へ移る条件を調べる */
static DWORD abp_frames, abp_n, abp_fce70, abp_f1580, abp_db290, abp_st0, abp_alive, abp_o11, abp_o9, abp_da17, abp_g80, abp_tgt, abp_near;
/* (260) [AutoBattle] AffinitySwitch: オートの時、狙っている敵の武将(AI の相手 +0x90、武将でなければ範囲内の一番近い敵の武将)との相性を見て、
   もう 1 本の武器の方が良ければ(不利 → あいこ・有利、あいこ → 有利)R1 を押す(パッドの bit4 + 押している bit27 を 0.12 秒)。
   武器 = [[9C39E4]+0xF8] +0x34 / +0x36、今の武器 [9C39E4]+0x240(0 / 1)、相性 = 武器の番号 % 3(0 天 > 1 地 > 2 人 > 天)。
   相手の相性 = +6E7890(eax = 参加者の番号)。確かめに +7072B0(esi = 0 = 1P、相手の相性。0 有利 / 1 あいこ / 2 不利)と比べて数える。 */
static DWORD afEval, afPress, afOk, afFail, afNoTgt, afMis, afNext, afRelT, afChkT, afChkCur, afLast[4];
static int af_score(int a, int b) { return a == b ? 1 : (b == (a + 1) % 3 ? 2 : 0); }
/* (261) 武器の相性 = 武器の表 [9C3BEC] + 番号×0x34 の +0x22(1 天 / 2 地 / 4 人。+6C6720 と同じ読み方)。(260) の 番号 % 3 は 3 割ほど違っていた */
static int af_wpnAff(DWORD id)
{
    DWORD wt = rdw(g_base + A(0x9C3BEC)); BYTE fl;
    if (!wt || id > 0x134F || IsBadReadPtr((void *)(wt + id * 0x34 + 0x22), 1)) return -1;
    fl = *(volatile BYTE *)(wt + id * 0x34 + 0x22);
    return (fl & 1) ? 0 : (fl & 2) ? 1 : ((fl >> 1) & 2);
}
static void af_tick(DWORD u)
{
    DWORD now = GetTickCount(), obj, rec, tbl, base0, t, idx = 0xFFFF;
    int cur, mine, oth, opp, sm, so;
    WORD w[2];
    if (abSwLo && (int)(now - afRelT) >= 0) abSwLo = 0;
    if (afChkT && (int)(now - afChkT) >= 0) {   /* 押した 1.5 秒後に 今の武器が変わったか */
        obj = rdw(L_9C39E4);
        if (obj && *(volatile BYTE *)(obj + 0x240) != (BYTE)afChkCur) afOk++; else { afFail++; afNext = GetTickCount() + 600; }   /* (261) 切り替わらなければ 0.6 秒後にもう一度 */
        afChkT = 0;
    }
    if ((int)(now - afNext) < 0 || abSwLo || afChkT) return;
    afNext = now + 200;
    obj = rdw(L_9C39E4); rec = obj ? rdw(obj + 0xF8) : 0;
    tbl = rdw(L_9C39C8); base0 = rdw(L_9C39E0);
    if (!rec || !tbl || !base0 || IsBadReadPtr((void *)(rec + 0x34), 4)) return;
    tbl += 0x237F8;
    cur = *(volatile BYTE *)(obj + 0x240);
    if (cur > 1) return;
    w[0] = *(volatile WORD *)(rec + 0x34); w[1] = *(volatile WORD *)(rec + 0x36);
    if (w[0] >= 0x1350 || w[1] >= 0x1350) return;
    {   int a0 = af_wpnAff(w[0]), a1 = af_wpnAff(w[1]);
        if (a0 < 0 || a1 < 0 || a0 == a1) return;   /* 2 本の相性が同じなら切り替えても同じ */ }
    t = rdw(u + 0x90);
    if (t >= tbl && t < tbl + 150 * 0xE8 && !((t - tbl) % 0xE8)) {
        DWORD i = (t - tbl) / 0xE8;
        float dx = *(volatile float *)(t + 0x34) - *(volatile float *)(u + 0x34), dz = *(volatile float *)(t + 0x3C) - *(volatile float *)(u + 0x3C);
        if ((*(volatile BYTE *)(t + 0xD0) & 1) && near_isOfficerC(base0, i) && !part_dead(base0, i) && dx * dx + dz * dz < afRange * afRange && ((IsEnemyFn)L_76A2C0)(u, t)) idx = i;
    }
    if (idx == 0xFFFF) {   /* AI の相手が武将でない時は 範囲内の一番近い敵の武将 */
        float best = afRange * afRange; DWORD i;
        for (i = 0; i < 150; i++) {
            DWORD c = tbl + i * 0xE8; float dx, dz, d;
            if (c == u || !(*(volatile BYTE *)(c + 0xD0) & 1) || !near_isOfficerC(base0, i) || part_dead(base0, i)) continue;
            dx = *(volatile float *)(c + 0x34) - *(volatile float *)(u + 0x34); dz = *(volatile float *)(c + 0x3C) - *(volatile float *)(u + 0x3C);
            d = dx * dx + dz * dz;
            if (d < best && ((IsEnemyFn)L_76A2C0)(u, c)) { best = d; idx = i; }
        }
    }
    if (idx == 0xFFFF) { afNoTgt++; return; }
    opp = call_eax1(L_6E7890, idx);
    if (opp < 0 || opp > 2) return;
    afEval++;
    mine = af_wpnAff(w[cur]); oth = af_wpnAff(w[cur ^ 1]);
    sm = af_score(mine, opp); so = af_score(oth, opp);
    {   int g = call_esi1(L_7072B0, 0, (DWORD)opp); if (g >= 0 && g <= 2 && 2 - g != sm) afMis++; }
    if (so <= sm) return;
    abSwLo = 0x08000010;   /* R1(bit4)+ 押している(bit27) */
    afRelT = now + 120; afChkT = now + 1500; afChkCur = (DWORD)cur; afNext = now + afCoolMs + (afCoolMs2 > afCoolMs ? mod_rand() % (afCoolMs2 - afCoolMs + 1) : 0);
    afPress++; afLast[0] = (DWORD)mine; afLast[1] = (DWORD)oth; afLast[2] = (DWORD)opp; afLast[3] = idx;
}
void __cdecl ab_probe(void)
{
    DWORD u = abUnit, m, grp, t;
    if (afOnCfg && u) af_tick(u);
    if (++abp_frames % 30 || !u || !L_6FCE70) return;
    abp_n++;
    if (*(volatile BYTE *)(u + 0xD0) & 1) abp_alive++;
    m = rdw(u + 0x80); grp = m ? rdw(m + 0x78) : 0;
    if (grp) {
        if (rdw(grp + 0x84) == 0x11) abp_o11++;
        if (rdw(grp + 0x84) == 9) abp_o9++;
        if (rdw(grp + 0x90) & 0x80) abp_g80++;
    }
    if (*(volatile BYTE *)(u + 0xDA) == 0x17) abp_da17++;
    if (ab_callR(L_6FCE70, 0, u, 0)) abp_fce70++;
    if (ab_callR(L_6F1580, 1, u, 0)) abp_f1580++;
    if (ab_callR(L_6DB290, 0, u, 0)) abp_db290++;
    if (rdw(u + 0x7C) < 0x2000 && ab_callR(L_5EF7A0, 2, rdw(u + 0x7C), 0)) abp_st0++;
    t = rdw(u + 0x90);
    if (t && !IsBadReadPtr((void *)t, 0xE8)) {
        float dx = *(volatile float *)(t + 0x34) - *(volatile float *)(u + 0x34), dz = *(volatile float *)(t + 0x3C) - *(volatile float *)(u + 0x3C);
        abp_tgt++;
        if (dx * dx + dz * dz < 600.0f * 600.0f) abp_near++;
    }
}
/* (84) 武将の行動の調べ: 全部の武将が新しく選んだ行動の回数(空中・倒れた時の 3 / 0x1F などを見る) */
static BYTE of_last[150];
static DWORD of_ent[256], of_entN, am_req[150], am_delay[150], am_kind[150], am_aftCnt[5], am_stkCnt[5], am_pressCnt[5];
/* 4 つの確率から種類を選ぶ(1 無双 / 2 チャージ / 3 攻撃 / 4 ジャンプ、0 = 何もしない) */
static int am_pick(const int *pct)
{
    int r = mod_rand() % 100, k, c = 0;
    for (k = 0; k < 4; k++) { c += pct[k]; if (r < c) return k + 1; }
    return 0;
}
static void of_sample(void)
{
    DWORD b9 = rdw(g_base + A(0x9C39C8)), base0 = rdw(g_base + A(0x9C39E0)), ut, i;
    if (!b9 || !base0) return;
    ut = b9 + 0x237F8;
    for (i = 0; i < 150; i++) {
        DWORD u = ut + i * 0xE8;
        BYTE a;
        if (!(*(volatile BYTE *)(u + 0xD0) & 1) || !near_isOfficerC(base0, i)) continue;
        a = (BYTE)rdw(u + 0x88);
        if (a != of_last[i]) {
            of_last[i] = a; of_ent[a]++; of_entN++;
            /* (89) 受け身(行動 3)を選んだ → 受け身が済む頃(AirActionDelay)に AirAfter* の確率でボタンを押させる予定を入れる */
            if (a == 3 && !am_delay[i] && !am_req[i]) {
                int k = am_pick(cfg.airAfter);
                am_aftCnt[k]++;
                if (k) { am_kind[i] = (DWORD)k; am_delay[i] = (DWORD)cfg.airDelay + 1; }
            }
        }
    }
}
/* (198) AI のボタンに足す 2 つ:
   ・ガードを解くまでの遅れ: AI がガード(bit5 + 押している bit28)を離してから AllyGuardHoldMs / EnemyGuardHoldMs の間 押したままにする。
   ・CloseIdle: プレイヤーから CloseIdleRange 以内にいる敵の武将が CloseIdleMs の間 攻撃・チャージ・無双・ガード・ジャンプ(bit0〜5)を押さなければ、
     ガード / 攻撃 / チャージ / ジャンプ / 移動(横へ ±90 度 0.4 秒)を確率で選んで 0.3 秒出させる。武将 TypeID 1〜10 = 味方、21〜30 = 敵 */
static DWORD ci_lastAct[150], ci_until[150], ci_kind[150], gh_last[150], ci_cnt[6], gh_cnt, us_atkCnt;
/* (276) [AI] GuardMaxMsAlly / GuardMaxMsEnemy: AI の武将がこの間 続けてガード(bit5)を押していたら、GuardBreakMs の間 ガードを離して 攻撃(□)を押させる。
   大規模秘計など 戦場全体に当たりがある間、ゲームの AI が ガードしかしなくなり 一方的に攻撃できたため(ガードの遅れ・ReactGuard の後に掛ける) */
static DWORD gx_start[150], gx_until[150], gxCnt[2], gxFrames, gx_face[150];
extern DWORD fsReq[150];
static void gx_step(DWORD base0, DWORD idx, DWORD *lo)
{
    DWORD now = GetTickCount(), m, ty;
    int side;
    if (idx >= 150 || !near_isOfficerC(base0, idx)) return;
    m = rdw(base0 + 0x75B80 + idx * 0x38 + 8);
    ty = m < 600 ? rdw(base0 + 0x1B7C0 + m * 0x268 + 0x44) : 999;
    side = (ty >= 1 && ty <= 10) ? 0 : (ty >= 21 && ty <= 40) ? 1 : -1;
    if (side < 0 || !gxMs[side]) return;
    if (gx_until[idx]) {
        if ((int)(now - gx_until[idx]) < 0) {
            *lo &= ~0x10000020u;
            if (now - gx_face[idx] >= 700) { fsReq[idx] = 1; gx_face[idx] = now; }   /* (388) */
            if ((now / 100) & 1) *lo |= 0x800001u;
            gxFrames++;
            return;
        }
        gx_until[idx] = 0; gx_start[idx] = 0;
    }
    if (*lo & 0x20) {
        if (!gx_start[idx]) gx_start[idx] = now;
        else if (now - gx_start[idx] > (DWORD)gxMs[side]) { gx_until[idx] = now + (DWORD)gxBreakMs; gx_start[idx] = 0; gxCnt[side]++; *lo &= ~0x10000020u; fsReq[idx] = 1; gx_face[idx] = now; }
    } else gx_start[idx] = 0;
}
static void ci_step(DWORD base0, DWORD unit, DWORD idx, DWORD *lo)
{
    DWORD now = GetTickCount(), m, ty;
    int side;
    if (!near_isOfficerC(base0, idx)) return;
    m = rdw(base0 + 0x75B80 + idx * 0x38 + 8);
    ty = m < 600 ? rdw(base0 + 0x1B7C0 + m * 0x268 + 0x44) : 999;
    side = (ty >= 1 && ty <= 10) ? 0 : (ty >= 21 && ty <= 40) ? 1 : -1;
    if (side < 0) return;
    if (ghMs[side]) {
        if (*lo & 0x20) gh_last[idx] = now;
        else if (gh_last[idx] && now - gh_last[idx] < (DWORD)ghMs[side] && !(*lo & 0xF)) { *lo |= 0x10000020u; gh_cnt++; }
    }
    if (!ciMs || side != 1) return;
    if (*lo & 0x3F) ci_lastAct[idx] = now;
    if (ci_until[idx]) {
        if ((int)(now - ci_until[idx]) < 0) {
            switch (ci_kind[idx]) {
            case 1: *lo |= 0x10000020u; break;
            case 2: if ((now / 100) & 1) *lo |= 0x800001u; break;
            case 3: *lo |= 0x1000002u; break;
            case 4: if ((now / 150) & 1) *lo |= 0x2000004u; break;
            }
            return;
        }
        if (ci_kind[idx] == 5) { us_detour[idx] = 0; us_add[idx] = 0; }
        ci_until[idx] = 0; ci_lastAct[idx] = now;
        return;
    }
    if (!ci_lastAct[idx]) { ci_lastAct[idx] = now; return; }
    if (now - ci_lastAct[idx] < (DWORD)ciMs) return;
    {   DWORD pt = rdw(g_base + A(0x9C39E4)), b9 = rdw(g_base + A(0x9C39C8)), p1, pu;
        float dx, dz;
        int r, c = 0, k;
        if (!pt || !b9 || (p1 = rdw(pt + 0x110)) >= 150) return;
        pu = b9 + 0x237F8 + p1 * 0xE8;
        dx = *(volatile float *)(pu + 0x34) - *(volatile float *)(unit + 0x34);
        dz = *(volatile float *)(pu + 0x3C) - *(volatile float *)(unit + 0x3C);
        if (dx * dx + dz * dz > (float)ciRange * (float)ciRange) { ci_lastAct[idx] = now; return; }
        r = mod_rand() % 100;
        for (k = 0; k < 5; k++) { c += ciPct[k]; if (r < c) break; }
        ci_lastAct[idx] = now;
        if (k >= 5) { ci_cnt[0]++; return; }
        ci_kind[idx] = (DWORD)(k + 1); ci_cnt[k + 1]++;
        ci_until[idx] = now + (k == 4 ? 400 : 300);
        if (k == 4) { us_add[idx] = (mod_rand() & 1) ? 1.5708f : -1.5708f; us_detour[idx] = 1; }
    }
}
/* (205) 無双・続く攻撃を避ける(AI の武将 TypeID 1〜10 / 21〜30):
   ・相手(+0x90)が無双(bit3)を押してから AvoidMusouMs の間、AvoidMusouRange 以内なら 攻撃ボタンを消し、AvoidGuard % でガード、ほかは向きを 180 度返して下がる。
   ・2 秒の間に AvoidHits 回 HP が減ったら(設置型の無双・続く攻撃に入っている)、最後に当たってから AvoidRetreatMs の間 同じように下がる。
   AI がその時 歩いていなければ(向きを書かない)ガードにする。aiAtkT / aiMusouT = AI が最後に攻撃・無双を押した時刻(FaceTargetAI=2 でも使う) */
DWORD aiAtkT[150], aiMusouT[150];
static DWORD hz_until[150], hz_kind[150], hz_hitT[150][4], hz_cnt[3];
static float hz_hp[150];
static void hz_end(DWORD idx)
{
    if (hz_kind[idx] == 2) fd_until[idx] = 0;
    hz_until[idx] = 0; hz_kind[idx] = 0;
}
/* (207) ガードしたまま動く: AI の武将がガードを押し始めたら 横(左右どちらか)GuardMoveSide % / 下がる GuardMoveBack % を選び、
   ガードを押している間(最長 GuardMoveMs)その向きへ歩かせる。離したら止める */
static DWORD gm_guard[150], gm_cnt[3];
static void gm_step(DWORD base0, DWORD idx, DWORD *lo)
{
    DWORD now = GetTickCount(), m, ty;
    int g = (*lo & 0x20) != 0;
    if (!g) { if (gm_guard[idx]) { gm_guard[idx] = 0; fd_until[idx] = 0; } return; }
    if (gm_guard[idx]) return;
    gm_guard[idx] = 1;
    if (!near_isOfficerC(base0, idx) || us[idx].phase) return;
    m = rdw(base0 + 0x75B80 + idx * 0x38 + 8);
    ty = m < 600 ? rdw(base0 + 0x1B7C0 + m * 0x268 + 0x44) : 999;
    if (!((ty >= 1 && ty <= 10) || (ty >= 21 && ty <= 40))) return;
    {   int r = mod_rand() % 100;
        if (r < gmSide) { fd_off[idx] = (mod_rand() & 1) ? 1.5708f : -1.5708f; gm_cnt[0]++; }
        else if (r < gmSide + gmBack) { fd_off[idx] = 3.14159f; gm_cnt[1]++; }
        else { gm_cnt[2]++; return; }
        fd_until[idx] = now + (DWORD)gmMs;
    }
}
static void hz_step(DWORD base0, DWORD unit, DWORD idx, DWORD *lo)
{
    DWORD now = GetTickCount(), m, ty, ut, b9 = rdw(g_base + A(0x9C39C8));
    float hp;
    if (*lo & 0x3) aiAtkT[idx] = now;
    if (*lo & 0x8) aiMusouT[idx] = now;
    if ((!hzMs && !hzHits) || !b9 || !near_isOfficerC(base0, idx)) return;
    m = rdw(base0 + 0x75B80 + idx * 0x38 + 8);
    ty = m < 600 ? rdw(base0 + 0x1B7C0 + m * 0x268 + 0x44) : 999;
    if (!((ty >= 1 && ty <= 10) || (ty >= 21 && ty <= 40))) return;
    ut = b9 + 0x237F8;
    if (hz_until[idx]) {
        if ((int)(now - hz_until[idx]) >= 0) { hz_end(idx); return; }
        *lo &= ~0x0Fu;
        *lo |= 0x10000020u;   /* (207) 下がる時もガードしたまま */
        if (hz_kind[idx] == 2) fd_until[idx] = hz_until[idx];
        return;
    }
    {   int start = 0;
        if (hzHits) {
            hp = us_hp(base0, idx);
            if (hp < hz_hp[idx] - 0.5f) {
                int k, n = 0;
                for (k = 3; k > 0; k--) hz_hitT[idx][k] = hz_hitT[idx][k - 1];
                hz_hitT[idx][0] = now;
                for (k = 0; k < 4; k++) if (hz_hitT[idx][k] && now - hz_hitT[idx][k] < 2000) n++;
                if (n >= hzHits) { start = 2; hz_cnt[1]++; memset(hz_hitT[idx], 0, sizeof(hz_hitT[idx])); }
            }
            hz_hp[idx] = hp;
        }
        if (!start && hzMs) {
            DWORD tu = rdw(unit + 0x90), ti, mt = 0;
            if (tu >= ut && tu < ut + 150 * 0xE8 && !((tu - ut) % 0xE8) && (*(volatile BYTE *)(tu + 0xD0) & 1)) {
                DWORD pt = rdw(g_base + A(0x9C39E4)), p1 = pt ? rdw(pt + 0x110) : 0xFFFF;
                ti = (tu - ut) / 0xE8;
                mt = (ti == p1) ? plMusouT : aiMusouT[ti];
                if (mt && now - mt < (DWORD)hzMs) {
                    float dx = *(volatile float *)(tu + 0x34) - *(volatile float *)(unit + 0x34), dz = *(volatile float *)(tu + 0x3C) - *(volatile float *)(unit + 0x3C);
                    if (dx * dx + dz * dz < (float)hzRange * (float)hzRange) { start = 1; hz_cnt[0]++; hz_until[idx] = mt + (DWORD)hzMs; }
                }
            }
        }
        if (!start) return;
        if (start == 2) hz_until[idx] = now + (DWORD)hzRetreatMs;
        if (mod_rand() % 100 < hzGuard || us[idx].phase) { hz_kind[idx] = 1; hz_cnt[2]++; }
        else { hz_kind[idx] = 2; fd_off[idx] = 3.14159f; fd_until[idx] = hz_until[idx]; }   /* (207) ガードしたまま相手から離れる */
        *lo &= ~0x0Fu;
        *lo |= 0x10000020u;
    }
}

static void ae_btn(DWORD unit, DWORD idx, DWORD *lo);   /* (208) */
static void ae_tick(void);   /* (221) */
static void dl_tick(void);   /* (226) */
static void bq_tick(void);   /* (232) */
static void gs_tick(void);   /* (241) */
static int gsN[2];
static void rg_step(DWORD base0, DWORD unit, DWORD idx, DWORD *lo);   /* (216) */
/* (85→89) hk_abAiBtn(+6F0EA7、AI がボタンを入力の部品へ書く所、全部の武将)から。空中の行動の予定がある武将なら 下位にボタンを足す */
static DWORD am_jugT0[150], am_jugLast[150], am_jugSeen, am_jugMax;
/* (248) [Debug] SwitchProbe=1: AI の武将の 今の武器(参加者の行 [9C39E4]+番号×0x280 の +0x240)が変わった時、その前 0.6 秒に押したボタンのビットと 行動 +0x88 を数える */
static int swProbe; static DWORD swBitT[150][64], swCnt, swHist[64], swAct[256], swActPrev[256], swLastAct[150], swLead[64]; static BYTE swPrevW[150], swSeen[150];
static void sw_probe(DWORD unit, DWORD idx, DWORD *lo)
{
    DWORD pt = rdw(g_base + A(0x9C39E4)), now = GetTickCount(), b, w, act = rdw(unit + 0x88) & 0xFF;
    for (b = 0; b < 64; b++) if ((b < 32 ? lo[0] >> b : lo[1] >> (b - 32)) & 1) swBitT[idx][b] = now;
    {   DWORD t = rdw(g_base + A(0x9C3A28)), c = t ? rdw(t + 0xDC + idx * 4) : 0;   /* (253) キャラの物 +0x40D = 今の武器(252 で見つけた) */
        (void)pt;
        if (!c || IsBadReadPtr((void *)(c + 0x40D), 1)) return;
        w = *(volatile BYTE *)(c + 0x40D); }
    if (swSeen[idx] && w != swPrevW[idx]) {
        swCnt++; swAct[act]++; swActPrev[swLastAct[idx] & 0xFF]++;
        for (b = 0; b < 64; b++) if (swBitT[idx][b] && now - swBitT[idx][b] < 600) { swHist[b]++; swLead[b] += now - swBitT[idx][b]; }
    }
    swPrevW[idx] = (BYTE)w; swSeen[idx] = 1;
    if (act != swLastAct[idx]) swLastAct[idx] = act;
}
/* (249) 武器の切り替えの調べ 2: プレイヤーの表 [9C39E4] は 1P / 2P の 2 行だけだった(+0x240 は AI には無い)。
   プレイヤーが武器を変えた時(1P の行 +0x240 が変わった時)、キャラの物 [[9C3A28]+0xDC+番号×4](0x1800 バイト)・動く物(0xE8)・600 番の行(0x268)の
   0.5 秒前と 0.6 秒後を比べ、「前 = 前の武器・後 = 今の武器」になったバイトの場所を数える(AI の今の武器の場所を探す) */
#define SW_CSZ 0x1800
static BYTE swSnap[16][SW_CSZ + 0xE8 + 0x268]; static DWORD swSnapT[16]; static int swSnapI;
static BYTE swOld[SW_CSZ + 0xE8 + 0x268]; static DWORD swDueT, swOldW, swNewW, swPlCnt; static WORD swCand[SW_CSZ + 0xE8 + 0x268]; static BYTE swPrevPl = 0xFF;
#define SW_NW ((SW_CSZ + 0xE8 + 0x268) / 2)
static WORD swA[SW_NW], swB[SW_NW], swTog[SW_NW], swQuiet[SW_NW]; static BYTE swHave[SW_NW]; static BYTE swPrevS[SW_CSZ + 0xE8 + 0x268]; static int swPrevOk; static DWORD swLastSw;   /* (252) */
static int sw_grab(BYTE *dst)
{
    DWORD pt = rdw(g_base + A(0x9C39E4)), p1, t, c, b9, base0, m;
    if (!pt || (p1 = rdw(pt + 0x110)) >= 150) return 0;
    t = rdw(g_base + A(0x9C3A28)); c = t ? rdw(t + 0xDC + p1 * 4) : 0;
    b9 = rdw(g_base + A(0x9C39C8)); base0 = rdw(g_base + A(0x9C39E0));
    if (!c || !b9 || !base0 || IsBadReadPtr((void *)c, SW_CSZ)) return 0;
    m = rdw(base0 + 0x75B80 + p1 * 0x38 + 8);
    if (m >= 600) return 0;
    memcpy(dst, (void *)c, SW_CSZ);
    memcpy(dst + SW_CSZ, (void *)(b9 + 0x237F8 + p1 * 0xE8), 0xE8);
    memcpy(dst + SW_CSZ + 0xE8, (void *)(base0 + 0x1B7C0 + m * 0x268), 0x268);
    return 1;
}
static void sw_tick(void)
{
    static DWORD last;
    DWORD now = GetTickCount(), pt, w;
    if (now - last < 50) return;
    last = now;
    {   DWORD b9 = rdw(g_base + A(0x9C39C8)), i;   /* (256) AI の行動 +0x88 の 1 つ前を覚える */
        if (b9) for (i = 0; i < 150; i++) { DWORD a = *(volatile BYTE *)(b9 + 0x237F8 + i * 0xE8 + 0x88); if (a != swLast88[i]) { swPrev88[i] = swLast88[i]; swLast88[i] = a; } } }
    if (!swProbe) return;
    pt = rdw(g_base + A(0x9C39E4));
    if (!pt || IsBadReadPtr((void *)(pt + 0x240), 1)) { swPrevPl = 0xFF; return; }
    if (swDueT && (int)(now - swDueT) >= 0) {   /* 0.6 秒後: 比べる */
        static BYTE cur[SW_CSZ + 0xE8 + 0x268];
        DWORD k;
        swDueT = 0;
        if (sw_grab(cur)) {
            swPlCnt++;
            for (k = 0; k < sizeof(cur); k++) if (swOld[k] == (BYTE)swOldW && cur[k] == (BYTE)swNewW && swCand[k] < 60000) swCand[k]++;
            for (k = 0; k < SW_NW; k++) {   /* (252) 2 バイトの値が 前後で違い、A ⇔ B を行き来するか */
                WORD o = ((WORD *)swOld)[k], n = ((WORD *)cur)[k];
                if (o == n) continue;
                if (!swHave[k]) { swA[k] = o; swB[k] = n; swHave[k] = 1; swTog[k] = 1; }
                else if ((o == swA[k] && n == swB[k]) || (o == swB[k] && n == swA[k])) { if (swTog[k] < 60000) swTog[k]++; }
            }
        }
    }
    if (sw_grab(swSnap[swSnapI])) {
        if (swPrevOk && now - swLastSw > 1500 && !swDueT) {   /* (252) 切り替えていない間に変わった数 */
            DWORD k; const WORD *a = (const WORD *)swPrevS, *b = (const WORD *)swSnap[swSnapI];
            for (k = 0; k < SW_NW; k++) if (a[k] != b[k] && swQuiet[k] < 60000) swQuiet[k]++;
        }
        memcpy(swPrevS, swSnap[swSnapI], sizeof(swPrevS)); swPrevOk = 1;
        swSnapT[swSnapI] = now; swSnapI = (swSnapI + 1) % 16; }
    w = *(volatile BYTE *)(pt + 0x240);
    if (swPrevPl != 0xFF && w != swPrevPl && !swDueT) {
        int k, best = -1;
        for (k = 0; k < 16; k++) if (swSnapT[k] && now - swSnapT[k] >= 400 && now - swSnapT[k] < 900 && (best < 0 || swSnapT[k] > swSnapT[best])) best = k;
        swLastSw = now;
        if (best >= 0) { memcpy(swOld, swSnap[best], sizeof(swOld)); swOldW = swPrevPl; swNewW = w; swDueT = now + 600; }
    }
    swPrevPl = (BYTE)w;
}
/* (254) [AI] AISwitch: AI の武将(プレイヤー以外)の武器の切り替え。ボタン bit4(押した)/ bit27(押している)= 切り替え(パッドの数で確認)。
   1 = 切り替えさせない(ボタンを消す)/ 2 = 攻撃していない時だけ切り替えさせる(攻撃 □△ bit0・1・23・24 を SwitchQuietMs の間 押していない時だけ通し、
   通した後 0.4 秒は □△ を消す = 切り替え攻撃にならず その場で切り替える)。0 = ゲームのまま */
static int aswMode, aswQuietMs = 600; static int aswAtkMot[8] = {817, 818, 848}, aswAtkN = 3, aswMot[8], aswMotN; static int aswRepFrom[8], aswRepTo[8], aswRepN; static DWORD aswRepCnt, aswRepRows[64]; static int aswRepRowN; static DWORD aswAtkT[150], aswHoldT[150], aswCnt[3];
static void asw_filter(DWORD unit, DWORD idx, DWORD *lo)
{
    DWORD now = GetTickCount(), pt = rdw(g_base + A(0x9C39E4));
    if (pt && (rdw(pt + 0x110) == idx || rdw(pt + 0x390) == idx)) return;   /* プレイヤー(オートを含む)は触らない */
    (void)unit;
    if (*lo & 0x01800003u) aswAtkT[idx] = now;
    if (aswHoldT[idx] && (int)(aswHoldT[idx] - now) > 0) { *lo &= ~0x01800003u; }
    if (!(*lo & 0x08000010u)) return;
    if (aswMode == 1) { *lo &= ~0x08000010u; aswCnt[0]++; return; }
    if (aswAtkT[idx] && now - aswAtkT[idx] < (DWORD)aswQuietMs) { *lo &= ~0x08000010u; aswCnt[1]++; return; }   /* 攻撃中: 今は切り替えない */
    *lo &= ~0x01800003u; aswHoldT[idx] = now + 400; aswCnt[2]++;
}
/* (261) [AI] AffinitySwitchAlly / AffinitySwitchEnemy: AI の武将も、狙っている敵の武将(+0x90、武将でなければ範囲内の一番近い敵の武将)より
   相性が有利でなければ R1 を押す(AI がボタンを書く所 +6F0EA7 で 下位に bit4 + bit27 を 0.12 秒足す)。同じ武将は AffinitySwitchCooldownMs あける。
   AI の武将の相性 = +6E7890(自分の番号)。1.5 秒後に良くなったかを数える */
static DWORD afaNext[150], afaPressEnd[150], afaPressStart[150], afaChk[150], afaChkScore[150], afaChkOpp[150], afaSeen[150];
static DWORD afaEval[2], afaPress[2], afaBetter[2], afaSame[2];
static void af_ai(DWORD unit, DWORD idx, DWORD *lo)
{
    DWORD now = GetTickCount(), tbl = rdw(L_9C39C8), base0 = rdw(L_9C39E0), pt = rdw(L_9C39E4), m, grp, gi, t, tgt = 0xFFFF;
    int army, mine, opp, sc;
    if (!tbl || !base0 || !lo) return;
    tbl += 0x237F8;
    if (pt && (rdw(pt + 0x110) == idx || rdw(pt + 0x390) == idx)) return;   /* プレイヤーはオートバトルの方(AffinitySwitch) */
    if ((int)(afaPressEnd[idx] - now) > 0) { if ((int)(now - afaPressStart[idx]) >= 0) *lo |= 0x08000010; return; }   /* (360) 押す時刻まで待つ */
    if (afaChk[idx] && (int)(now - afaChk[idx]) >= 0) {
        int mine2 = call_eax1(L_6E7890, idx), a = afaChkOpp[idx] < 3 ? (int)afaChkOpp[idx] : -1;
        m = rdw(unit + 0x80); grp = m ? rdw(m + 0x78) : 0; gi = grp ? rdw(grp + 0x70) : 0xFF;
        army = gi < 0xFA ? (int)rdw(base0 + 0x628 + gi * 0x1BC + 0x40) : -1;
        if (army == 0 || army == 1) {
            if (mine2 >= 0 && mine2 <= 2 && a >= 0 && (DWORD)af_score(mine2, a) > afaChkScore[idx]) afaBetter[army]++; else afaSame[army]++;
        }
        afaChk[idx] = 0;
    }
    if (afaSeen[idx] != (unit ^ 0x5A5A)) { afaSeen[idx] = unit ^ 0x5A5A; afaNext[idx] = now + mod_rand() % 3000; return; }   /* (360) 最初は 0〜3 秒ずらす */
    if ((int)(now - afaNext[idx]) < 0) return;
    afaNext[idx] = now + 500;
    if (!(*(volatile BYTE *)(unit + 0xD0) & 1) || !near_isOfficerC(base0, idx)) return;
    m = rdw(unit + 0x80); grp = m ? rdw(m + 0x78) : 0; gi = grp ? rdw(grp + 0x70) : 0xFF;
    if (gi >= 0xFA) return;
    army = (int)rdw(base0 + 0x628 + gi * 0x1BC + 0x40);
    if ((army != 0 && army != 1) || !afAiOn[army]) return;
    t = rdw(unit + 0x90);
    if (t >= tbl && t < tbl + 150 * 0xE8 && !((t - tbl) % 0xE8)) {
        DWORD i = (t - tbl) / 0xE8;
        float dx = *(volatile float *)(t + 0x34) - *(volatile float *)(unit + 0x34), dz = *(volatile float *)(t + 0x3C) - *(volatile float *)(unit + 0x3C);
        if ((*(volatile BYTE *)(t + 0xD0) & 1) && near_isOfficerC(base0, i) && !part_dead(base0, i) && dx * dx + dz * dz < afRange * afRange && ((IsEnemyFn)L_76A2C0)(unit, t)) tgt = i;
    }
    if (tgt == 0xFFFF) {
        float best = afRange * afRange; DWORD i;
        for (i = 0; i < 150; i++) {
            DWORD c = tbl + i * 0xE8; float dx, dz, d;
            if (c == unit || !(*(volatile BYTE *)(c + 0xD0) & 1) || !near_isOfficerC(base0, i) || part_dead(base0, i)) continue;
            dx = *(volatile float *)(c + 0x34) - *(volatile float *)(unit + 0x34); dz = *(volatile float *)(c + 0x3C) - *(volatile float *)(unit + 0x3C);
            d = dx * dx + dz * dz;
            if (d < best && ((IsEnemyFn)L_76A2C0)(unit, c)) { best = d; tgt = i; }
        }
    }
    if (tgt == 0xFFFF) return;
    mine = call_eax1(L_6E7890, idx); opp = call_eax1(L_6E7890, tgt);
    if (mine < 0 || mine > 2 || opp < 0 || opp > 2) return;
    afaEval[army]++;
    sc = af_score(mine, opp);
    if (sc >= 2) return;   /* もう有利 */
    {   DWORD dl = afAiDelay[0] + (afAiDelay[1] > afAiDelay[0] ? mod_rand() % (afAiDelay[1] - afAiDelay[0] + 1) : 0);   /* (360) 押すまでの遅れ・間隔をランダムに */
        afaPressStart[idx] = now + dl; afaPressEnd[idx] = now + dl + 120; afaChk[idx] = now + dl + 1500; afaChkScore[idx] = (DWORD)sc; afaChkOpp[idx] = (DWORD)opp;
        afaNext[idx] = now + dl + afAiCoolMs + (afAiCoolMs2 > afAiCoolMs ? mod_rand() % (afAiCoolMs2 - afAiCoolMs + 1) : 0);
        afaPress[army]++;
        if (!dl) *lo |= 0x08000010; }
}
static LONGLONG fwFreq;
/* (288) [Reinforce] 増援。戦場の武将の枠 [9C39E0]+0x77C88+TypeID×0x78(+4 = 人、-1 = 空き)、武将 [9C39E0]+0x628+TypeID×0x1BC(+0x64 bit0 = 出ている、+0x40 = 軍)。
   TypeID 9・10 = 味方の増援、29・30(と 31〜40)= 敵の増援。+6CFD60 が この TypeID の枠に「待つ」(+0x1C = 1、出る場所は +6CFAF0)を付け、
   イベントの命令 0x33E(+76FA70、[命令+4] = TypeID、[命令+8] = 1 出す / 0 消す)で戦場に出る。
   AllyTime / EnemyTime を決めた時は ゲームの 0x33E(出す)を止め、戦闘の経過(ポーズ中は数えない)がその秒になったら 自分で 0x33E を呼ぶ。
   AllyFill / EnemyFill: フリーモード(場面 4)で 戦いの情報 [9DAE94] の顔ぶれ(味方 +0x1C・敵 +0x268 から 0x1C 刻み 20 個、+0 = 記録の番号 word、
   +0x15 = TypeID、+0x18 = 1 プレイヤー)に 増援の TypeID が無ければ、空きに ランダムな武将を 2 人入れる(拠点を配る +736910 の入口 = 武将を置く +70C040 の前) */
static int rnTimeM[2][2][2] = {{{-1, -1}, {-1, -1}}, {{-1, -1}, {-1, -1}}}, rnFillTime[2][2] = {{60, 120}, {60, 120}}, rnMode, rnFill[2], rnProbe, rnOn, rnFillPick[2][3] = {{1, 1, 0}, {1, 1, 0}};
static double rnSec, rnAt[41];
static int rnLive, rnTry[41];
static BYTE rnWait[41], rnDone[41], rnFilled[41], rnGameReq[41];
static volatile DWORD rnLastAi; static volatile LONG rnSelf;
static LONGLONG rnPrevQ;
static DWORD rnSupp, rnSpawn, rnSkipAct, rnPass, rnFillCnt[2], rnFillNo[2], rnSeed, rnBattles;
#define RN_LN 24
static struct { float sec; BYTE t, ap, by; DWORD ret; } rnLog[RN_LN]; static LONG rnLogN;
#define RN_EMPTY(e) (*(WORD *)(e) > 0x836 || ((e)[0x15] == 0 && (e)[0x18] != 1))   /* 顔ぶれの空き */
static int rn_side(DWORD t) { return (t == 9 || t == 10) ? 0 : (t >= 29 && t <= 40) ? 1 : -1; }
#define rnTime rnTimeM[rnMode]   /* (293) [Reinforce] = フリー(場面 4)、[ReinforceConquest] = 争覇など それ以外 */
static void rn_setMode(void) { rnMode = rdw(g_base + A(0xA1F580) + 0x2C) == 4 ? 0 : 1; }
static int rn_managed(DWORD t) { int s = rn_side(t); return s >= 0 && (rnTime[s][0] >= 0 || rnFilled[t]); }
static void rn_log(DWORD t, int ap, int by, DWORD ret)
{
    LONG i = (rnLogN++) % RN_LN;
    rnLog[i].sec = (float)rnSec; rnLog[i].t = (BYTE)t; rnLog[i].ap = (BYTE)ap; rnLog[i].by = (BYTE)by; rnLog[i].ret = ret;
}
static DWORD rn_rand(void) { if (!rnSeed) rnSeed = GetTickCount() | 1; rnSeed = rnSeed * 1103515245u + 12345u; return rnSeed >> 8; }
static int rnIvM[2][2][2] = {{{20, 40}, {20, 40}}, {{20, 40}, {20, 40}}}; static double rnCum[2] = {-1, -1};
#define rnIv rnIvM[rnMode]
static int rn_range(int lo, int hi) { if (hi < lo) hi = lo; return lo + (hi > lo ? (int)(rn_rand() % (DWORD)(hi - lo + 1)) : 0); }
static double rn_pickTime(DWORD t)
{
    int s = rn_side(t);
    if (s < 0) return 0;
    /* (292) 1 人目は AllyTime / EnemyTime(決めていなければ 入れた人の Ally/EnemyFillTime)、2 人目からは 前の人 + AllyInterval / EnemyInterval */
    if (rnCum[s] < 0) rnCum[s] = rnTime[s][0] >= 0 ? (double)rn_range(rnTime[s][0], rnTime[s][1]) : (double)rn_range(rnFillTime[s][0], rnFillTime[s][1]);
    else rnCum[s] += (double)rn_range(rnIv[s][0], rnIv[s][1]);
    return rnCum[s];
}
static void rn_parseTimeS(const char *sec, const char *key, int *v)
{
    char s[32]; int a = -1, b = -1;
    GetPrivateProfileStringA(sec, key, "", s, sizeof(s), g_ini);
    if (s[0] && sscanf(s, "%d-%d", &a, &b) < 2) b = a;
    if (a < 0 || a > 3600) a = b = -1;
    if (b < a || b > 3600) b = a;
    v[0] = a; v[1] = b;
}
static void rn_parseTime(const char *key, int *v) { rn_parseTimeS("Reinforce", key, v); }
static void rn_config(void)
{
    char s[64]; int m, q;
    for (m = 0; m < 2; m++) {   /* (293) 0 = [Reinforce](フリー)、1 = [ReinforceConquest](争覇) */
        const char *sec = m ? "ReinforceConquest" : "Reinforce";
        rn_parseTimeS(sec, "AllyTime", rnTimeM[m][0]);
        rn_parseTimeS(sec, "EnemyTime", rnTimeM[m][1]);
        rn_parseTimeS(sec, "AllyInterval", rnIvM[m][0]); if (rnIvM[m][0][0] < 0) { rnIvM[m][0][0] = 20; rnIvM[m][0][1] = 40; }
        rn_parseTimeS(sec, "EnemyInterval", rnIvM[m][1]); if (rnIvM[m][1][0] < 0) { rnIvM[m][1][0] = 20; rnIvM[m][1][1] = 40; }
    }
    rnFill[0] = GetPrivateProfileIntA("Reinforce", "AllyFill", 0, g_ini);   /* (289) 人数。味方は TypeID 9・10 の 2 人まで */
    rnFill[1] = GetPrivateProfileIntA("Reinforce", "EnemyFill", 0, g_ini);  /* (289) 人数。敵は TypeID 31〜40・29・30 の 12 人まで */
    if (rnFill[0] < 0) rnFill[0] = 0; if (rnFill[0] > 2) rnFill[0] = 2;
    if (rnFill[1] < 0) rnFill[1] = 0; if (rnFill[1] > 12) rnFill[1] = 12;
    rn_parseTime("FillTime", rnFillTime[0]);   /* (293) 共通の FillTime → AllyFillTime / EnemyFillTime で側ごと */
    if (rnFillTime[0][0] < 0) { rnFillTime[0][0] = 60; rnFillTime[0][1] = 120; }
    rnFillTime[1][0] = rnFillTime[0][0]; rnFillTime[1][1] = rnFillTime[0][1];
    for (q = 0; q < 2; q++) { int v[2]; rn_parseTime(q ? "EnemyFillTime" : "AllyFillTime", v); if (v[0] >= 0) { rnFillTime[q][0] = v[0]; rnFillTime[q][1] = v[1]; } }
    GetPrivateProfileStringA("Reinforce", "FillPick", "1,1,0", s, sizeof(s), g_ini);   /* 無双武将, 汎用武将, エディット武将 */
    sscanf(s, "%d,%d,%d", &rnFillPick[0][0], &rnFillPick[0][1], &rnFillPick[0][2]);
    memcpy(rnFillPick[1], rnFillPick[0], sizeof(rnFillPick[0]));
    {   static const char *kp[2] = {"AllyFillPick", "EnemyFillPick"};   /* (289) 側ごとの候補(無いと FillPick) */
        for (q = 0; q < 2; q++) { GetPrivateProfileStringA("Reinforce", kp[q], "", s, sizeof(s), g_ini); if (s[0]) sscanf(s, "%d,%d,%d", &rnFillPick[q][0], &rnFillPick[q][1], &rnFillPick[q][2]); } }
    rnProbe = GetPrivateProfileIntA("Reinforce", "Probe", 0, g_ini) != 0;
    rnOn = rnTimeM[0][0][0] >= 0 || rnTimeM[0][1][0] >= 0 || rnTimeM[1][0][0] >= 0 || rnTimeM[1][1][0] >= 0 || rnFill[0] || rnFill[1] || rnProbe;
    if (rnOn) mod_log("[設定] (293) 増援: フリー 味方 %d〜%d 秒 / 敵 %d〜%d 秒、争覇 味方 %d〜%d 秒 / 敵 %d〜%d 秒(-1 = ゲームのまま)、空きに入れる 味方 %d 人(%d〜%d 秒) / 敵 %d 人(%d〜%d 秒)、調べ %d",
                      rnTimeM[0][0][0], rnTimeM[0][0][1], rnTimeM[0][1][0], rnTimeM[0][1][1], rnTimeM[1][0][0], rnTimeM[1][0][1], rnTimeM[1][1][0], rnTimeM[1][1][1],
                      rnFill[0], rnFillTime[0][0], rnFillTime[0][1], rnFill[1], rnFillTime[1][0], rnFillTime[1][1], rnProbe);
}
/* hk_rn33e(+76FA70 の入口)から。1 を返すと ゲームの命令を飛ばす */
int __cdecl rn_33e(DWORD cmd, DWORD ret)
{
    DWORD t, b0 = rdw(L_9C39E0), off;
    int ap;
    if (!cmd || IsBadReadPtr((void *)cmd, 12)) return 0;
    t = rdw(cmd + 4); ap = *(volatile signed char *)(cmd + 8);
    if (rnSelf) { rn_log(t, ap, 2, ret); return 0; }
    if (!ap || t > 40 || !b0 || !rn_managed(t)) { if (rnProbe && t <= 40) rn_log(t, ap, 0, ret); return 0; }
    off = b0 + 0x628 + t * 0x1BC;
    if (rnDone[t]) {
        if (rdw(off + 0x64) & 1) { rnSkipAct++; rn_log(t, ap, 3, ret); return 1; }   /* もう出した(元の場所へ戻さない) */
        rnPass++; rn_log(t, ap, 0, ret); return 0;   /* 倒れた後に ゲームが出し直す時は そのまま */
    }
    if (!rnWait[t]) {   /* 始めに見つけていなかった枠 */
        rnWait[t] = 1; rnAt[t] = rn_pickTime(t);
        if (rnSec >= rnAt[t]) { rnDone[t] = 1; rnPass++; rn_log(t, ap, 0, ret); return 0; }
    }
    rnGameReq[t] = 1; rnSupp++; rn_log(t, ap, 1, ret);
    return 1;
}
/* (291) hk_rnRel(+768760 = 待っている武将を戦場に出す、cdecl(TypeID, 場所, 向き, ?))の入口から。1 を返すと 出さずに戻る。
   ゲームの増援はイベントの命令 0x190(+7903E0)などから ここで出る(+0x64 bit0 を消す)。待っている増援(枠 +0x1C = 1、武将 +0x64 bit0)だけを止める */
int __cdecl rn_rel(DWORD t, DWORD ret)
{
    DWORD b0 = rdw(L_9C39E0), off, sl;
    if (raid_block(t)) return 1;   /* (347) 勝ち抜きで 待たせている武将 */
    if (roamProbe && t > 40 && roamLogN < 60) { roamLogN++; mod_log("[遊撃の調べ] (361) 待っている部隊 TypeID %lu を出す(+768760、呼び出し元 +%lX、戦闘 %.0f 秒)", t, ret - g_base, roamSec); }
    if (rnSelf || t > 40 || !b0) return 0;
    if (!rnLive) rn_setMode();
    off = b0 + 0x628 + t * 0x1BC; sl = b0 + 0x77C88 + t * 0x78;
    if (!(rdw(off + 0x64) & 1) || rdw(sl + 0x1C) != 1) return 0;
    if (!rn_managed(t) || rnDone[t]) { if (rnProbe && rn_side(t) >= 0) rn_log(t, 1, 0, ret); if (rnDone[t] == 0 && rn_side(t) >= 0) rnPass++; return 0; }
    if (!rnWait[t]) {
        rnWait[t] = 1; rnAt[t] = rn_pickTime(t);
        if (rnSec >= rnAt[t]) { rnDone[t] = 1; rnPass++; rn_log(t, 1, 0, ret); return 0; }
    }
    if (!rnGameReq[t]) rn_log(t, 1, 1, ret);
    rnGameReq[t] = 1; rnSupp++;
    return 1;
}
static void rn_reset(void)
{
    memset(rnWait, 0, sizeof(rnWait)); memset(rnDone, 0, sizeof(rnDone)); memset(rnGameReq, 0, sizeof(rnGameReq)); memset(rnTry, 0, sizeof(rnTry));
    rnSec = 0; rnLive = 0; rnCum[0] = rnCum[1] = -1;
}
static void rn_tick(void)
{
    LARGE_INTEGER n; double dt; DWORD b0, t;
    if (!rnOn) return;
    QueryPerformanceCounter(&n);
    dt = rnPrevQ && fwFreq ? (double)(n.QuadPart - rnPrevQ) / (double)fwFreq : 0.0;
    rnPrevQ = n.QuadPart;
    if (!wx_in_battle()) { if (rnLive) rn_reset(); return; }
    b0 = rdw(L_9C39E0);
    if (!b0 || IsBadReadPtr((void *)(b0 + 0x77C88), 41 * 0x78) || IsBadReadPtr((void *)(b0 + 0x628), 41 * 0x1BC)) return;
    if (!rnLive) {
        rnLive = 1; rnSec = 0; rnBattles++; rnCum[0] = rnCum[1] = -1; rn_setMode();
        for (t = 1; t <= 40; t++) {
            DWORD sl = b0 + 0x77C88 + t * 0x78, off = b0 + 0x628 + t * 0x1BC, p = rdw(sl + 4);
            if (rnProbe && p != 0xFFFFFFFF)
                mod_log("[増援の調べ] 始め TypeID %lu: 人 %lu、待つ +1C=%lu、+10=%lu、出ている +64=0x%lX、軍 %lu", t, p, rdw(sl + 0x1C), rdw(sl + 0x10), rdw(off + 0x64), rdw(off + 0x40));
            if (rn_side(t) < 0 || p > 1 || !(rdw(off + 0x64) & 1) || rdw(sl + 0x1C) != 1) continue;   /* (291) 待っている増援 = 枠 +0x1C = 1 かつ 武将 +0x64 bit0 */
            if (!rnWait[t]) { rnWait[t] = 1; rnAt[t] = rn_pickTime(t); }
        }
        return;
    }
    if (dt > 0 && dt < 0.25 && GetTickCount() - rnLastAi < 300) rnSec += dt;   /* AI が動いている間だけ(ポーズ・読み込み中は数えない) */
    if (rnProbe) {   /* (290) 増援の TypeID の 枠 +4 / +0x1C / +0x10、武将 +0x64 / +0x68 / +0x178、状態 +0x18 / +0x14 / +0x12D の変わり目 */
        static DWORD pv[41][9]; static DWORD pvB0;
        for (t = 1; t <= 40; t++) {
            DWORD sl = b0 + 0x77C88 + t * 0x78, off = b0 + 0x628 + t * 0x1BC, st = b0 + 0x7DE2C + t * 0x138, v[9]; int q, ch = 0;
            if (rn_side(t) < 0 && t != 2 && t != 22) continue;
            v[0] = rdw(sl + 4); v[1] = rdw(sl + 0x1C); v[2] = rdw(sl + 0x10); v[3] = rdw(off + 0x64); v[4] = rdw(off + 0x68); v[5] = rdw(off + 0x178);
            v[6] = rdw(st + 0x18); v[7] = rdw(st + 0x14); v[8] = *(volatile BYTE *)(st + 0x12D);
            for (q = 0; q < 9; q++) if (v[q] != pv[t][q]) ch = 1;
            if (ch && (pvB0 == b0)) mod_log("[増援の調べ] %.1f 秒 TypeID %lu: 枠 +4=%ld +1C=%lu +10=%lu / 武将 +64=0x%lX +68=0x%lX +178=%ld / 状態 +18=%ld +14=%ld +12D=%lu",
                                          rnSec, t, (long)v[0], v[1], v[2], v[3], v[4], (long)v[5], (long)v[6], (long)v[7], v[8]);
            memcpy(pv[t], v, sizeof(v));
        }
        pvB0 = b0;
    }
    for (t = 9; t <= 40; t++) {
        DWORD off, sl; float pos[4];
        if (!rnWait[t] || rnDone[t] || !rn_managed(t) || rnSec < rnAt[t]) continue;
        if (raid_held(t)) continue;   /* (347) 勝ち抜きが出す順番を決めている */
        off = b0 + 0x628 + t * 0x1BC; sl = b0 + 0x77C88 + t * 0x78;
        if (!(rdw(off + 0x64) & 1)) { rnDone[t] = 1; continue; }   /* もう出ている */
        if (rnTry[t] && rnSec < rnAt[t] + rnTry[t]) continue;
        /* (291) +7903E0(命令 0x190)と同じく +768760(TypeID, &場所{x, 0, z, 1}, 向き, 1)。場所は 枠 +0x2C / +0x30(+6CFAF0 の増援の出る所) */
        pos[0] = (float)(int)rdw(sl + 0x2C); pos[1] = 0.0f; pos[2] = (float)(int)rdw(sl + 0x30); pos[3] = 1.0f;
        if (pos[0] == 0.0f && pos[2] == 0.0f) { pos[0] = *(volatile float *)(off + 0x18); pos[2] = *(volatile float *)(off + 0x20); }
        rnSelf = 1;
        ((void (__cdecl *)(DWORD, float *, float, int))(g_base + A(0x768760)))(t, pos, 0.0f, 1);
        rnSelf = 0;
        if (!(rdw(off + 0x64) & 1)) { rnDone[t] = 1; rnSpawn++; rn_log(t, 1, 2, 0); if (rnProbe) mod_log("[増援の調べ] %.1f 秒 TypeID %lu を出しました(%.0f, %.0f)", rnSec, t, pos[0], pos[2]); }
        else if (++rnTry[t] > 10) { rnDone[t] = 1; mod_log("[増援] TypeID %lu を出せませんでした", t); }
    }
}
/* mcm_pre(+736910 の入口)から: 顔ぶれの調べと 空きへの追加 */
static void rn_pre(void)
{
    DWORD bt = rdw(g_base + A(0x9DAE94)), map = rdw(g_base + A(0x9C3B58)), ed = rdw(g_base + A(0x9C38A4)), scene = rdw(g_base + A(0xA1F580) + 0x2C);
    static WORD cand[0x837];
    int s, i, nc;
    memset(rnFilled, 0, sizeof(rnFilled));
    if (raid_noFill()) return;   /* (349) 勝ち抜きでは 増援の空きに入れない */
    if (!(rnFill[0] || rnFill[1] || rnProbe) || !bt || IsBadWritePtr((void *)bt, 0x660)) return;
    if (rnProbe) {
        mod_log("[増援の調べ] 戦いの種類 +640=%u +610=%u 戦場 +612=%d 地域 +63E=%u 場面 %lu", *(volatile BYTE *)(bt + 0x640), *(volatile WORD *)(bt + 0x610),
                *(volatile short *)(bt + 0x612), *(volatile BYTE *)(bt + 0x63E), scene);
        for (s = 0; s < 2; s++) for (i = 0; i < 20; i++) {
            BYTE *e = (BYTE *)(bt + (s ? 0x268 : 0x1C) + i * 0x1C); char hx[0x1C * 3 + 1]; int k;
            if (*(WORD *)e > 0x836 && e[0x15] == 0) continue;
            for (k = 0; k < 0x1C; k++) sprintf(hx + k * 3, "%02X ", e[k]);
            mod_log("[増援の調べ] %s %2d: 記録 %u TypeID %u +16=%u +18=%u 勢力 %d 家族 %d | %s", s ? "敵" : "味方", i, *(WORD *)e, e[0x15], e[0x16], e[0x18],
                    fam_force(*(WORD *)e), fam_kindOf(*(WORD *)e), hx);   /* (309) 勢力・家族(2 枠の配偶者 / 3 枠の義兄弟 / 1・0 追加 / -1 いいえ) */
        }
    }
    if (scene != 4 || !map) return;
    for (s = 0; s < 2; s++) {   /* (291) 顔ぶれの並び i の TypeID は ゲームが後で 味方 1+i / 敵 21+i にする(+736910 の時点の +0x15 は 0xFA)。
                                   増援 = 並び 8・9(味方 TypeID 9・10)/ 8〜19(敵 29〜40)。その空きに入れる */
        DWORD lst = bt + (s ? 0x268 : 0x1C);
        int tpl = -1, have = 0, need, i0 = 8, i1 = s ? 19 : 9;
        if (rnFill[s] <= 0) continue;
        for (i = 0; i < 20; i++) {
            BYTE *e = (BYTE *)(lst + i * 0x1C);
            if (RN_EMPTY(e)) continue;
            if (i >= i0 && i <= i1) have++;
            else if (i > 0 && e[0x18] != 1 && tpl < 0) tpl = i;
        }
        if (tpl < 0) for (i = 0; i < 20; i++) { BYTE *e = (BYTE *)(lst + i * 0x1C); if (!RN_EMPTY(e) && e[0x18] != 1) { tpl = i; break; } }
        need = rnFill[s] - have;
        if (need <= 0 || tpl < 0) { rnFillNo[s]++; continue; }
        nc = 0;
        for (i = 0; i <= 0x6A3 && nc < 0x837; i++) {
            int cat = i <= 0x52 ? 0 : (i >= 0x64 && i <= 0x345) ? 1 : (i >= 0x352) ? 2 : -1, used = 0, u, q;
            if (cat < 0 || !rnFillPick[s][cat]) continue;
            if (cat == 2 && (!ed || IsBadReadPtr((void *)(ed + (i - 0x352) * 0xD8), 1) || !(*(volatile BYTE *)(ed + (i - 0x352) * 0xD8) & 1))) continue;
            if (*(volatile WORD *)(map + 0x1C + i * 2) > 0x937) continue;
            for (q = 0; q < 2 && !used; q++) for (u = 0; u < 20 && !used; u++) { BYTE *e = (BYTE *)(bt + (q ? 0x268 : 0x1C) + u * 0x1C); if (!RN_EMPTY(e) && *(WORD *)e == (WORD)i) used = 1; }
            if (!used) cand[nc++] = (WORD)i;
        }
        if (!nc) { rnFillNo[s]++; mod_log("[増援] (291) %s: 候補の武将がいません(FillPick を見てください)", s ? "敵" : "味方"); continue; }
        for (i = i0; i <= i1 && need > 0 && nc > 0; i++) {
            DWORD r, e = lst + i * 0x1C; int t = (s ? 21 : 1) + i;
            if (!RN_EMPTY((BYTE *)e)) continue;
            r = rn_rand() % (DWORD)nc;
            memcpy((void *)e, (void *)(lst + tpl * 0x1C), 0x1C);
            *(volatile WORD *)e = cand[r];
            *(volatile BYTE *)(e + 0x18) = 0;
            rnFilled[t] = 1; rnFillCnt[s]++; need--;
            {   /* (298) Lv を 元にした武将(同じ側で 準備の画面で Lv を決めた人)と同じに(入れた人は Lv 1 のままだった) */
                DWORD recs = rdw(g_base + A(0x9C3B8C)); WORD tid = *(volatile WORD *)(lst + tpl * 0x1C);
                if (recs && tid <= 0x836) { BYTE lv = *(volatile BYTE *)(recs + tid * 0xD4 + 0x63); if (lv <= 0x62) lv_set(cand[r], lv); }
            }
            mod_log("[増援] (291) %s の増援(並び %d = TypeID %d)に 記録 %u の武将を入れました(元 %d、Lv %u)", s ? "敵" : "味方", i, t, cand[r], tpl,
                    (unsigned)*(volatile BYTE *)(rdw(g_base + A(0x9C3B8C)) + cand[r] * 0xD4 + 0x63) + 1);
            cand[r] = cand[--nc];
        }
    }
}
static void rn_status(FILE *f)
{
    LONG j, n = rnLogN < RN_LN ? rnLogN : RN_LN, st = rnLogN < RN_LN ? 0 : rnLogN % RN_LN;
    static const char *by[] = {"ゲームのまま", "ゲームの分を止めた", "この mod が出した", "?"};
    if (!rnOn) return;
    fprintf(f, "[増援] (288) 戦闘 %lu 回、今の経過 %.0f 秒。ゲームの出す命令を止めた %lu / この mod が出した %lu / 出ている人を止めた %lu / 通した %lu。空きに入れた 味方 %lu 人 / 敵 %lu 人(入れなかった %lu / %lu 回)\r\n",
            rnBattles, rnSec, rnSupp, rnSpawn, rnSkipAct, rnPass, rnFillCnt[0], rnFillCnt[1], rnFillNo[0], rnFillNo[1]);
    {   DWORD t; for (t = 9; t <= 40; t++) if (rnWait[t]) fprintf(f, "  TypeID %lu: %.0f 秒に出す予定 %s%s%s\r\n", t, rnAt[t], rnDone[t] ? "(済み)" : "", rnFilled[t] ? "(入れた人)" : "", rnGameReq[t] ? "(ゲームも出そうとした)" : ""); }
    for (j = 0; j < n; j++) {
        LONG k = (st + j) % RN_LN;
        fprintf(f, "  %.1f 秒 TypeID %u %s: %s(呼び出し元 +%06lX)\r\n", rnLog[k].sec, rnLog[k].t, "出す", by[rnLog[k].by & 3], rnLog[k].ret ? rnLog[k].ret - g_base : 0);
    }
}
static void am_extra_in(DWORD unit, DWORD *lo);
void __cdecl am_extra(DWORD unit, DWORD *lo)
{
    am_extra_in(unit, lo);
    rnLastAi = GetTickCount();   /* (288) 増援の経過を数える印 */
    if (0 && aswMode) {   /* (256) ボタンでは止まらなかったので使わない */
        DWORD b9 = rdw(g_base + A(0x9C39C8)), base0 = rdw(g_base + A(0x9C39E0)), ut, idx;
        if (!b9 || !base0 || !unit) return;
        ut = b9 + 0x237F8;
        if (unit < ut || (unit - ut) % 0xE8 || (idx = (unit - ut) / 0xE8) >= 150 || !near_isOfficerC(base0, idx)) return;
        asw_filter(unit, idx, lo);
    }
}
static void am_extra_in(DWORD unit, DWORD *lo)
{
    DWORD b9 = rdw(g_base + A(0x9C39C8)), base0 = rdw(g_base + A(0x9C39E0)), ut, idx;
    if (!b9 || !unit) return;
    ut = b9 + 0x237F8;
    if (unit < ut || (unit - ut) % 0xE8 || (idx = (unit - ut) / 0xE8) >= 150) return;
    if (sdOn && base0) {   /* (262) 狙っている相手の HP が 0(倒れた体)なら 相手を外して選び直させる(+0xD0 bit2)。倒れた体を打ち上げ続けて消えないのを防ぐ */
        DWORD t = rdw(unit + 0x90);
        if (t >= ut && t < ut + 150 * 0xE8 && !((t - ut) % 0xE8)) {
            DWORD ti = (t - ut) / 0xE8, pt = rdw(L_9C39E4);
            if (!(pt && (rdw(pt + 0x110) == ti || rdw(pt + 0x390) == ti)) && part_dead(base0, ti)) {
                /* (272) +0x90 = 0 だけにすると +0xD0 bit1(相手あり)が残り、AI の秘計の条件 12(+6D8FC0)が 相手 0 の +0xD0 を読んで落ちた。
                   ゲームの「相手を外す」+6DB480(esi = 自分: bit1 を消して +0x90 = 0)を使う */
                if (L_6DB480) ab_callR(L_6DB480, 0, unit, 0);
                *(volatile BYTE *)(unit + 0xD0) |= 4;
                sdClear[near_isOfficerC(base0, idx) ? 0 : 1]++;
            }
        }
    }
    if ((afAiOn[0] || afAiOn[1]) && base0) af_ai(unit, idx, lo);   /* (261) */
    if (swProbe && base0 && near_isOfficerC(base0, idx)) sw_probe(unit, idx, lo);   /* (248) (253) キャラの物 +0x40D で見る */
    /* (89→90) 受け身できずに飛ばされ続けている武将: 体の状態 0x19(空中)を見た時刻で数える(ゲームのスレッドなので +5EF7A0 を呼べる)。
       (89) は「毎フレーム続けて 0x19」を数えていたが、この関数は AI がボタンを書く時にしか呼ばれず、追い打ちの度に状態も揺れるので届かなかった。
       (90) 0x19 を最初に見た時刻から AirStuckFrames 分(60 = 1 秒)たったら選ぶ。0.5 秒以上 0x19 を見なければ(着地など)数え直す。(91) この間隔を AirStuckGapMs(既定 2 秒)に */
    if (cfg.airStuck && base0 && L_5EF7A0 && near_isOfficerC(base0, idx) && rdw(unit + 0x7C) < 0x2000) {
        DWORD now = GetTickCount();
        if (ab_callR(L_5EF7A0, 2, rdw(unit + 0x7C), 0x19)) {
            DWORD len;
            am_jugSeen++;
            if (!am_jugT0[idx] || now - am_jugLast[idx] > (DWORD)cfg.airGapMs) am_jugT0[idx] = now;
            am_jugLast[idx] = now;
            len = (now - am_jugT0[idx]) * 60 / 1000;
            if (len > am_jugMax) am_jugMax = len;
            if (!am_delay[idx] && !am_req[idx] && len >= (DWORD)cfg.airStuck) {
                int k = am_pick(cfg.airStk);
                am_jugT0[idx] = 0;
                am_stkCnt[k]++;
                if (k) { am_kind[idx] = (DWORD)k; am_req[idx] = k == 1 ? (DWORD)cfg.airMusouFrames : (DWORD)cfg.airBtnFrames; }
            }
        }
    }
    if (us_jumpOn[idx] && us_jumpPress(GetTickCount(), us[idx].until)) *lo |= 0x2000004u;   /* (91) ほかの武将の引っかかり: 前へ進みながらジャンプ */
    if (usAtk && (((us[idx].phase == 1 || us[idx].phase == 3) && (usAtk & 1)) || (us[idx].phase == 2 && (usAtk & 2))) && us_atkPress(GetTickCount(), &us[idx]) && !(*lo & 0x4)) { *lo |= 0x800001u; us_atkCnt++; }   /* (198) */
    if (base0) hz_step(base0, unit, idx, lo);   /* (205) 無双・続く攻撃を避ける */
    if (base0) ci_step(base0, unit, idx, lo);   /* (198) 近くで何もしない敵・ガードの遅れ */
    if (base0 && (gmSide || gmBack) && !hz_until[idx]) gm_step(base0, idx, lo);   /* (207) ガードしたまま動く */
    if (aeMs) ae_btn(unit, idx, lo);   /* (208) 空中でやられ続ける対策 */
    if (rgOn && base0 && !hz_until[idx]) rg_step(base0, unit, idx, lo);   /* (216) 相手の攻撃にガード */
    if ((gxMs[0] || gxMs[1]) && base0) gx_step(base0, idx, lo);   /* (276) ガードし続けるのを止める */
    /* (388) 386 の「mod のボタンも 押してから 0.4 秒 向き続ける」は ゲームの向きと取り合って その場で高速に反転したので やめた。
       代わりに ReactCombo / GuardBreak の始めと 0.7 秒ごとに 1 回だけ 相手の方へ向ける(fsReq → face_target) */
    if (am_delay[idx]) {   /* 受け身が済むまで待つ */
        if (--am_delay[idx] == 0) am_req[idx] = am_kind[idx] == 1 ? (DWORD)cfg.airMusouFrames : (DWORD)cfg.airBtnFrames;
        return;
    }
    if (!am_req[idx]) return;
    am_req[idx]--;
    switch (am_kind[idx]) {
    case 1: *lo |= 0x8 | 0x4000000u; break;   /* 無双(bit3 + 押している bit26) */
    case 2: *lo |= 0x2 | 0x1000000u; break;   /* △ チャージ(bit1 + bit24) */
    case 3: *lo |= 0x1 | 0x800000u; break;    /* □ 攻撃(bit0 + bit23) */
    case 4: *lo |= 0x4 | 0x2000000u; break;   /* ジャンプ(bit2 + bit25) */
    default: return;
    }
    am_pressCnt[am_kind[idx]]++;
}
/* (165) [Debug] ExpProbe: 武将の総合経験値(記録 +0x38)の変化を 0.5 秒ごとに比べ、倍率を掛けていない増え方を記録する。
   見つけたら その武将(4 人まで)の +0x38 に書き込みの見張り(デバッグ用のレジスタ)を付け、書いた命令の場所を数える */
static DWORD xp_snap[0x837], xp_tick, xp_ready, xp_ring[16][4], xp_ringN, xp_unhooked, xp_hookedCnt;
static DWORD xp_watchId[4], xp_watchN, xp_watchSet, xp_hitEip[16], xp_hitCnt[16], xp_hitOther;
static LONG CALLBACK xp_veh(EXCEPTION_POINTERS *ep)
{
    CONTEXT *c = ep->ContextRecord;
    DWORD e, i;
    if (ep->ExceptionRecord->ExceptionCode != EXCEPTION_SINGLE_STEP || !(c->Dr6 & 0xF)) return EXCEPTION_CONTINUE_SEARCH;
    e = c->Eip - g_base;
    for (i = 0; i < 16; i++) {
        if (xp_hitEip[i] == e) { xp_hitCnt[i]++; break; }
        if (!xp_hitEip[i]) { xp_hitEip[i] = e; xp_hitCnt[i] = 1; break; }
    }
    if (i == 16) xp_hitOther++;
    c->Dr6 = 0;
    return EXCEPTION_CONTINUE_EXECUTION;
}
static void __attribute__((unused)) xp_setWatch(void)
{
    DWORD recs = rdw(g_base + A(0x9C3B8C)), me = GetCurrentThreadId(), pid = GetCurrentProcessId(), i;
    HANDLE sn;
    THREADENTRY32 te;
    static int vehOn;
    if (!recs || !xp_watchN) return;
    if (!vehOn) { AddVectoredExceptionHandler(1, xp_veh); vehOn = 1; }
    sn = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (sn == INVALID_HANDLE_VALUE) return;
    te.dwSize = sizeof(te);
    if (Thread32First(sn, &te)) do {
        HANDLE h;
        CONTEXT c;
        if (te.th32OwnerProcessID != pid || te.th32ThreadID == me) continue;
        h = OpenThread(THREAD_GET_CONTEXT | THREAD_SET_CONTEXT | THREAD_SUSPEND_RESUME, FALSE, te.th32ThreadID);
        if (!h) continue;
        if (SuspendThread(h) != (DWORD)-1) {
            memset(&c, 0, sizeof(c));
            c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
            if (GetThreadContext(h, &c)) {
                DWORD *dr[4] = {&c.Dr0, &c.Dr1, &c.Dr2, &c.Dr3};
                c.Dr7 = 0;
                for (i = 0; i < 4; i++) {
                    if (i < xp_watchN) {
                        *dr[i] = recs + xp_watchId[i] * 0xD4 + 0x38;
                        c.Dr7 |= (1u << (2 * i)) | (1u << (16 + 4 * i)) | (3u << (18 + 4 * i));   /* 書き込み、4 バイト */
                    } else *dr[i] = 0;
                }
                if (SetThreadContext(h, &c)) xp_watchSet++;
            }
            ResumeThread(h);
        }
        CloseHandle(h);
    } while (Thread32Next(sn, &te));
    CloseHandle(sn);
}
/* (167) 自分以外の成長: 0.1 秒ごとに全武将の総合経験値(+0x38)を比べ、増えた分(差)に AllyGrowth / EnemyGrowth を掛けて書き直す。
   毎月の成長はゲームのあちこちで入る(書く所が 1 つではない)ため、増えた後の差で掛ける。
   - 戦場から帰った時(表で倍率済み)・コマンド(+387806 で倍率済み)は印 xp_hooked で除く(印は使ったら消す)。
   - 自分・減った武将がいる時(読み込み)・月が +1 以外に変わった時(読み込み)は掛けずに控えを取り直す。
   - 一度に 50 人以上増えた時は、月が +1 になってから 60 秒の間(または増えてから 10 秒以内に月が +1 になった時)だけ掛ける(それ以外は読み込みとみなす)。
   Lv はゲームが次に Lv を確かめる時(+3C1A9B など)に上がる。 */
static DWORD xp_monthTick, xp_batchTick, xp_scaled[2], xp_scaledCnt, xp_skipLoad;
static int xp_lastMonth = -1;
static void exp_probe(void)
{
    DWORD recs, pi, i, now = GetTickCount(), d90;
    int pid = -1, m = -1, nInc = 0, nDec = 0, gOn = cfg.growMul[0] != 1.0 || cfg.growMul[1] != 1.0, my = -1;
    static DWORD incId[0x837];
    if ((!cfg.xpProbe && !gOn) || now - xp_tick < 100) return;
    xp_tick = now;
    if (rdw(g_base + A(0xA1F580) + 0x2C) != 3) { xp_ready = 0; return; }   /* (169) 争覇(場面 3)の時だけ。フリーモードの準備で Lv から作り直す経験値に掛けない */
    recs = rdw(g_base + A(0x9C3B8C)); pi = rdw(g_base + A(0x9DAE84)); d90 = rdw(g_base + A(0x9DAE90));
    if (!recs || IsBadReadPtr((void *)recs, 0x837 * 0xD4)) { xp_ready = 0; return; }
    if (pi && !IsBadReadPtr((void *)(pi + 0x2298), 2)) pid = *(volatile short *)(pi + 0x2298);
    if (pid >= 0 && pid <= 0x836) my = *(volatile signed char *)(recs + pid * 0xD4 + 0x66);
    if (d90 && !IsBadReadPtr((void *)(d90 + 0xF1A), 2)) m = *(volatile WORD *)(d90 + 0xF1A);
    if (!xp_ready) {
        for (i = 0; i < 0x837; i++) xp_snap[i] = rdw(recs + i * 0xD4 + 0x38);
        memset(xp_hooked, 0, sizeof(xp_hooked)); xp_ready = 1; xp_lastMonth = m; xp_batchTick = 0;
        return;
    }
    if (m != xp_lastMonth) {
        if (xp_lastMonth >= 0 && m == xp_lastMonth + 1) xp_monthTick = now;
        else {   /* 月が戻った・飛んだ = 読み込み: 控えを取り直す */
            xp_lastMonth = m; xp_ready = 0; xp_skipLoad++; return;
        }
        xp_lastMonth = m;
    }
    for (i = 0; i < 0x837; i++) {
        DWORD v = rdw(recs + i * 0xD4 + 0x38), o = xp_snap[i];
        if (v == o || (int)i == pid) continue;
        if (v < o || v - o > 200000) nDec++;
        else incId[nInc++] = i;
    }
    if (nDec) {   /* 減った武将がいる = 読み込みなど: 掛けずに取り直す */
        for (i = 0; i < 0x837; i++) xp_snap[i] = rdw(recs + i * 0xD4 + 0x38);
        memset(xp_hooked, 0, sizeof(xp_hooked)); xp_batchTick = 0; xp_skipLoad++;
        return;
    }
    if (!nInc) { xp_batchTick = 0; return; }
    if (nInc >= 50) {   /* 大勢が一度に増えた: 月が +1 になった前後でなければ待つ / 10 秒たったら読み込みとみなす */
        int nearM = xp_monthTick && now - xp_monthTick < 60000;
        if (!nearM) {
            if (!xp_batchTick) xp_batchTick = now;
            if (now - xp_batchTick < 10000) return;
            for (i = 0; i < 0x837; i++) xp_snap[i] = rdw(recs + i * 0xD4 + 0x38);
            memset(xp_hooked, 0, sizeof(xp_hooked)); xp_batchTick = 0; xp_skipLoad++;
            return;
        }
    }
    xp_batchTick = 0;
    for (i = 0; i < (DWORD)nInc; i++) {
        DWORD id = incId[i], rec = recs + id * 0xD4, o = xp_snap[id], v = rdw(rec + 0x38);
        int k;
        if (v <= o) { xp_snap[id] = v; continue; }
        if (xp_hooked[id]) { xp_hooked[id] = 0; xp_hookedCnt++; xp_snap[id] = v; continue; }
        xp_unhooked++;
        {   DWORD *R = xp_ring[xp_ringN++ & 15]; R[0] = id; R[1] = o; R[2] = v; R[3] = (DWORD)m; }
        k = (my >= 0 && my <= 0x27 && *(volatile signed char *)(rec + 0x66) == my) ? 0 : 1;
        if (gOn && cfg.growMul[k] != 1.0) {
            double nv = o + (double)(v - o) * cfg.growMul[k] + 0.5;
            DWORD w = nv > 999999.0 ? 999999 : nv < 0 ? 0 : (DWORD)nv;
            if (!IsBadWritePtr((void *)(rec + 0x38), 4) && *(volatile DWORD *)(rec + 0x38) == v) {
                *(volatile DWORD *)(rec + 0x38) = w; v = w; xp_scaled[k]++; xp_scaledCnt++;
            }
        }
        xp_snap[id] = v;
    }
}
/* (172) フリーモード(場面 4)の依頼戦の「旅団長」(人 0x80C〜0x810)を、戦場の武将の枠([9C39E0]+0x77C88+TypeID×0x78 の +0x38 = 人の番号)で
   ほかの武将に差し替える(30 ミリ秒ごと)。候補 = 記録 0〜0x52 無双 / 0x64〜0x345 汎用 / 0x352〜0x6A3 エディット([9C38A4]+(番号−0x352)×0xD8 の bit0 = いる)、
   人の番号 = [9C3B58]+0x1C+記録×2。同じ戦場の枠にいる人は選ばない */
/* (298) 武将の Lv を決める +460700(ecx = 記録の番号、[esp+4] = Lv − 1(0〜0x62)、cdecl)。フリーモードの確定 +47C7C9 と同じ。
   ゲームのスレッドで呼ぶ(ab_thread からは lv_queue に入れて fw_stat で) */
static void lv_set(DWORD rec, DWORD lv0)
{
    if (rec > 0x836 || lv0 > 0x62) return;
    call_ecx1(g_base + A(0x460700), rec, lv0);
}
static DWORD lvQ[32][2]; static volatile LONG lvQn, lvDone;
static void lv_queue(DWORD rec, DWORD lv0) { LONG i = lvQn; if (i < 32) { lvQ[i][0] = rec; lvQ[i][1] = lv0; lvQn = i + 1; } }
static void lv_flush(void) { LONG i, n = lvQn; for (i = 0; i < n; i++) { lv_set(lvQ[i][0], lvQ[i][1]); lvDone++; } lvQn = 0; }
static int lv_ofList(DWORD lst)   /* 顔ぶれ(20 個)の武将の Lv − 1 の一番高い値。無ければ -1 */
{
    DWORD recs = rdw(g_base + A(0x9C3B8C)); int i, best = -1;
    if (!recs || !lst) return -1;
    for (i = 0; i < 20; i++) { WORD id = *(volatile WORD *)(lst + i * 0x1C); int lv; if (id > 0x836) continue; lv = *(volatile BYTE *)(recs + id * 0xD4 + 0x63); if (lv <= 0x62 && lv > best) best = lv; }
    return best;
}
static DWORD frq_cnt, frq_last[8][3], frq_logN, frq_seed, frq_seen, frq_nc, frq_noCand;
static void free_request_tick(void)
{
    DWORD b0 = rdw(L_9C39E0), map = rdw(g_base + A(0x9C3B58)), ed = rdw(g_base + A(0x9C38A4)), t;
    static DWORD cand[0x837];
    int nc = 0, r;
    if (!cfg.frqOn || !b0 || !map || rdw(g_base + A(0xA1F580) + 0x2C) != 4) return;
    if (IsBadReadPtr((void *)(b0 + 0x77C88), 250 * 0x78)) return;
    for (t = 0; t < 250; t++) {
        DWORD s = b0 + 0x77C88 + t * 0x78 + 0x38, p = rdw(s), k, pick;   /* (173) 人の番号は枠の +0x38(6 組の先頭) */
        if (p < 0x80C || p > 0x810) continue;
        frq_seen++;
        if (!nc) {
            for (r = 0; r <= 0x6A3 && nc < 0x837; r++) {
                int cat = r <= 0x52 ? 0 : (r >= 0x64 && r <= 0x345) ? 1 : (r >= 0x352) ? 2 : -1;
                DWORD per, u;
                int used = 0;
                if (cat < 0 || !cfg.frqPick[cat]) continue;
                if (cat == 2 && (!ed || IsBadReadPtr((void *)(ed + (r - 0x352) * 0xD8), 1) || !(*(volatile BYTE *)(ed + (r - 0x352) * 0xD8) & 1))) continue;
                per = *(volatile WORD *)(map + 0x1C + r * 2);
                if (per > 0x937) continue;
                for (u = 0; u < 250 && !used; u++) if (rdw(b0 + 0x77C88 + u * 0x78 + 0x38) == per) used = 1;
                if (!used) cand[nc++] = (DWORD)r;   /* (298) 記録の番号(人は後で) */
            }
            frq_nc = nc;
            if (!nc) { frq_noCand++; return; }
        }
        if (!frq_seed) frq_seed = GetTickCount() | 1;
        frq_seed = frq_seed * 1103515245u + 12345u;
        k = (frq_seed >> 8) % (DWORD)nc;
        pick = *(volatile WORD *)(map + 0x1C + cand[k] * 2);
        {   /* (298) 差し替えた武将の Lv を 顔ぶれの敵(無ければ味方)の一番高い Lv に(Lv 1 のままだった) */
            DWORD bt = rdw(g_base + A(0x9DAE94)); int lv = bt ? lv_ofList(bt + 0x268) : -1;
            if (lv < 0 && bt) lv = lv_ofList(bt + 0x1C);
            if (lv >= 0) lv_queue(cand[k], (DWORD)lv);
        }
        cand[k] = cand[--nc];
        *(volatile DWORD *)s = pick;
        frq_cnt++;
        { DWORD *L = frq_last[frq_logN++ & 7]; L[0] = t; L[1] = p; L[2] = pick; }
        if (!nc) break;
    }
}
/* (174) 戦場の番号の調べと置き換え: 戦いの情報 [9DAE94] の +0x610(word)/ +0x612(word、戦場の番号 0〜0xB3。侵攻は地域の番号 0〜23)/
   +0x63E(地域)/ +0x640(戦いの種類)の変化を記録。AttackStage >= 0 なら フリーモード(場面 4)で 種類が AttackType の時 +0x612 を置き換える */
static DWORD fs_log[16][6], fs_logN, fs_last[4] = {0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF}, fs_set;
static void stage_tick(void)
{
    DWORD bt = rdw(g_base + A(0x9DAE94)), sc = rdw(g_base + A(0xA1F580) + 0x2C), v[4];
    if (!bt || IsBadReadPtr((void *)(bt + 0x610), 0x34)) return;
    v[0] = *(volatile WORD *)(bt + 0x610); v[1] = *(volatile WORD *)(bt + 0x612);
    v[2] = *(volatile BYTE *)(bt + 0x63E); v[3] = *(volatile BYTE *)(bt + 0x640);
    if (0 && cfg.fsStage >= 0 && sc == 4 && (int)v[3] == cfg.fsType && v[1] != (DWORD)cfg.fsStage && v[1] < 24) {   /* (175) 確定の割り込みに変えた */
        *(volatile WORD *)(bt + 0x612) = (WORD)cfg.fsStage; v[1] = cfg.fsStage; fs_set++;
    }
    if (memcmp(v, fs_last, sizeof(v))) {
        DWORD *L = fs_log[fs_logN++ & 15];
        memcpy(fs_last, v, sizeof(v));
        L[0] = GetTickCount(); L[1] = sc; L[2] = v[0]; L[3] = v[1]; L[4] = v[2]; L[5] = v[3];
    }
}
/* (181) [Debug] BattleProbe: 戦場に入った時に 戦いの情報 [9DAE94] の一部と 武将の記録 全部を控え、戦場から出て 8 秒後に
   出陣した武将(戦いの情報の 2 軍 × 20 人、+0x1C)の記録を 2 秒ごとに比べ(次の戦場まで)、変わった場所(+オフセット)ごとの人数と例を残す(疲労・戦況を探す) */
static BYTE *bp_snap;
static BYTE bp_bt[3][0x80], bp_hist[4][3][0x80];
static DWORD bp_nb;
static int bp_state, bp_ids[40], bp_nid;
static DWORD bp_t, bp_cnt[0xD4], bp_ex[0xD4][3][3], bp_nex[0xD4], bp_runs;
static void battle_probe(void)
{
    DWORD recs = rdw(g_base + A(0x9C3B8C)), bt = rdw(g_base + A(0x9DAE94)), now = GetTickCount(), i, k;
    int inb;
    if (!cfg.bpOn || !recs || !bt) return;
    inb = wx_in_battle();
    if (bp_state == 2 && inb) bp_state = 0;   /* 次の戦場 */
    if (bp_state == 0 && inb) {   /* 戦場に入った */
        if (!bp_snap) bp_snap = (BYTE *)VirtualAlloc(NULL, 0x837 * 0xD4, MEM_COMMIT, PAGE_READWRITE);
        if (!bp_snap || IsBadReadPtr((void *)recs, 0x837 * 0xD4) || IsBadReadPtr((void *)bt, 0x680)) return;
        memcpy(bp_snap, (void *)recs, 0x837 * 0xD4);
        memcpy(bp_bt[0], (void *)(bt + 0x600), 0x80); memcpy(bp_bt[1], (void *)bt, 0x40); memcpy(bp_bt[2], (void *)(bt + 0x24C), 0x40);
        memcpy(bp_hist[bp_nb++ & 3], bp_bt, sizeof(bp_bt));   /* (181) 戦場 4 回分 */
        bp_nid = 0;
        for (k = 0; k < 2; k++) for (i = 0; i < 20; i++) {
            int id = *(volatile short *)(bt + k * 0x24C + i * 0x1C + 0x1C);
            if (id >= 0 && id <= 0x836 && bp_nid < 40) bp_ids[bp_nid++] = id;
        }
        bp_state = 1;
    } else if (bp_state == 1 && !inb) { bp_state = 2; bp_t = now; }
    else if (bp_state == 2 && now - bp_t > 2000) {   /* 戦場から出た後 2 秒ごとに 比べ直す(次の戦場まで) */
        int q;
        bp_t = now; bp_runs++;
        memset(bp_cnt, 0, sizeof(bp_cnt)); memset(bp_nex, 0, sizeof(bp_nex));
        if (IsBadReadPtr((void *)recs, 0x837 * 0xD4)) return;
        for (q = 0; q < bp_nid; q++) {
            int id = bp_ids[q];
            const BYTE *o = bp_snap + id * 0xD4, *n = (const BYTE *)(recs + id * 0xD4);
            for (k = 0; k < 0xD4; k++) if (o[k] != n[k]) {
                bp_cnt[k]++;
                if (bp_nex[k] < 3) { bp_ex[k][bp_nex[k]][0] = id; bp_ex[k][bp_nex[k]][1] = o[k]; bp_ex[k][bp_nex[k]][2] = n[k]; bp_nex[k]++; }
            }
        }
    }
}
/* (182) 戦況: +6BA450 が 両軍の兵力(戦いの情報 +0 / +0x24C)から 戦況のゲージを作る所で、自軍の兵力を 敵の兵力 × 倍率 として計算させる。
   自軍 = プレイヤーの記録([9DAE84]+0x2298)がいる軍(見つからなければ 軍 0)。倍率は [Situation] TroopRatio(「0.1-0.3」で乱数) */
static DWORD situCnt, situSide = 9, situOrig[2], situNew[2], situParam[3];
static float situRatio;
/* 倍率を選ぶ(範囲なら乱数)。5 秒以内に選んだ物があればそれを使う(同じ戦闘のゲージと拠点で同じ値に)。(273) 60 → 5 秒: 続けて戦闘を始めると前の値のままだった */
static double situ_pick(void)
{
    static double last; static DWORD lastT;
    DWORD now = GetTickCount();
    if (lastT && now - lastT < 5000) return last;
    last = situR[0] + (situR[1] - situR[0]) * (double)(mod_rand() % 1001) / 1000.0;
    lastT = now;
    return last;
}
/* 自軍 = プレイヤーの記録([9DAE84]+0x2298)がいる軍(戦いの情報の 軍 0 / 1)。見つからなければ 0 */
static int situ_side(DWORD bi)
{
    DWORD pi = rdw(g_base + A(0x9DAE84));
    int pid = -1, a, i;
    if (!bi || IsBadReadPtr((void *)bi, 0x24C * 2)) return 0;
    if (pi && !IsBadReadPtr((void *)(pi + 0x2298), 2)) pid = *(volatile short *)(pi + 0x2298);
    if (pid >= 0) for (a = 0; a < 2; a++) {
        DWORD ar = bi + a * 0x24C;
        if (*(short *)(ar + 6) == pid) return a;
        for (i = 0; i < 20; i++) if (*(short *)(ar + 0x1C + i * 0x1C) == pid) return a;
    }
    return 0;
}
static DWORD sbCnt, sbN, sbK[2], sbMin, sbMax, sbSide, sbX, sbY;
/* (185) 開始の拠点の配り方: 本陣以外の拠点 N のうち 軍 0 の数 = N × x ÷ (x + 0.01 × ([9D0D60]+0x9C ÷ 1000) × y)、
   x / y = 軍の記録([9C39E0]+0x58+軍×0x2E8)の +0x70。最少 [9D0D60]+0xA4÷1000、最多 N × [9D0D60]+0xA0 ÷ 100000 */
void __cdecl situ_bases(DWORD *pK, int k0, int mn, int mx, int n)
{
    DWORD pb = rdw(g_base + A(0x9C39E0)), pp = rdw(g_base + A(0x9D0D5C) + 4);
    double x, y, p, r;
    int side, k, c;
    if (situR[1] <= 0 || !pb || !pp) return;
    side = situ_side(rdw(g_base + A(0x9DAE94)));
    x = (double)rdw(pb + 0xC8); y = (double)rdw(pb + 0x3B0); p = (double)rdw(pp + 0x9C) / 1000.0;
    r = situ_pick();
    sbX = (DWORD)x; sbY = (DWORD)y;
    if (side == 0) x = y * r; else y = x * r;
    k = (x + 0.01 * p * y) > 0 ? (int)(n * x / (x + 0.01 * p * y)) : k0;
    c = k < mn ? mn : k;
    if (c > mx) k = mx; else if (k < mn) k = mn;
    sbCnt++; sbN = n; sbK[0] = *pK; sbK[1] = k; sbMin = mn; sbMax = mx; sbSide = side;
    mod_log("[戦況] 開始の拠点: 本陣以外 %d のうち 軍 0 が %lu → %d(自軍 = 軍 %d、兵力 %lu / %lu、倍率 %.2f、最少 %d・最多 %d)", n, *pK, k, side, sbX, sbY, r, mn, mx);
    *pK = (DWORD)k;
}
int __cdecl situ_fix(DWORD bi, float *t0)
{
    int t1 = *(int *)(bi + 0x24C), side = 0, pid = -1, a, i;
    DWORD pi = rdw(g_base + A(0x9DAE84)), pp = rdw(g_base + A(0x9D0D5C) + 4);
    double r;
    if (situR[1] <= 0) return t1;
    if (pi && !IsBadReadPtr((void *)(pi + 0x2298), 2)) pid = *(volatile short *)(pi + 0x2298);
    if (pid >= 0) for (a = 0; a < 2; a++) {
        DWORD ar = bi + a * 0x24C;
        if (*(short *)(ar + 6) == pid) { side = a; goto found; }
        for (i = 0; i < 20; i++) if (*(short *)(ar + 0x1C + i * 0x1C) == pid) { side = a; goto found; }
    }
found:
    r = situ_pick();
    situCnt++; situSide = side; situRatio = (float)r;
    situOrig[0] = (DWORD)(int)*t0; situOrig[1] = (DWORD)t1;
    if (pp && !IsBadReadPtr((void *)(pp + 0x34), 12)) { situParam[0] = rdw(pp + 0x34); situParam[1] = rdw(pp + 0x38); situParam[2] = rdw(pp + 0x3C); }
    if (side == 0) { if (t1 > 0) *t0 = (float)(t1 * r); }
    else if (*t0 > 0) t1 = (int)(*t0 * r + 0.5);
    situNew[0] = (DWORD)(int)*t0; situNew[1] = (DWORD)t1;
    mod_log("[戦況] 自軍 = 軍 %d、兵力 %lu / %lu → %lu / %lu(倍率 %.2f)", side, situOrig[0], situOrig[1], situNew[0], situNew[1], r);
    return t1;
}

/* (187) 疲労の段階の表: +594270 の呼び出し元は 直前に 表[0..3] = 1.0 / 0.9 / 0.8 / 0.7 を積み(最後が fstp [esp+X])、戻り値(段階)で引く。
   直前の命令から X を読み、表の 0.9 / 0.8 / 0.7 を FatigueStat の 軽い / 中 / 重い に書き換える */
static DWORD ftCnt, ftSkip, ftLast;
void __cdecl fat_table(DWORD ret, DWORD csp)
{
    const BYTE *p = (const BYTE *)ret;
    DWORD x;
    float *t;
    if (fatPct[0] < 0 && fatPct[1] < 0 && fatPct[2] < 0) return;
    if (IsBadReadPtr(p - 12, 12) || p[-5] != 0xE8) { ftSkip++; return; }
    if (p[-9] == 0xD9 && p[-8] == 0x5C && p[-7] == 0x24) x = p[-6];
    else if (p[-12] == 0xD9 && p[-11] == 0x9C && p[-10] == 0x24) x = *(const DWORD *)(p - 9);
    else { ftSkip++; return; }
    if (x < 0xC || x > 0x1000) { ftSkip++; return; }
    t = (float *)(csp + x - 0xC);
    if (IsBadWritePtr(t, 16) || t[0] != 1.0f || t[1] < 0.85f || t[1] > 0.95f || t[3] < 0.65f || t[3] > 0.75f) { ftSkip++; return; }
    if (fatPct[2] >= 0) t[1] = fatPct[2] / 100.0f;
    if (fatPct[1] >= 0) t[2] = fatPct[1] / 100.0f;
    if (fatPct[0] >= 0) t[3] = fatPct[0] / 100.0f;
    ftCnt++; ftLast = ret - g_base;
}

static void battle_probe_status(FILE *f)
{
    DWORD k;
    fprintf(f, "[戦場の調べ] 回数 %lu、出陣した武将 %d 人(記録の番号:", bp_runs, bp_nid);
    for (k = 0; k < (DWORD)bp_nid && k < 40; k++) fprintf(f, " %d", bp_ids[k]);
    fprintf(f, ")\r\n  記録の変わった場所(+オフセット: 人数 [例 番号 前→後]):");
    for (k = 0; k < 0xD4; k++) if (bp_cnt[k]) {
        DWORD e;
        fprintf(f, " +%02lX:%lu", k, bp_cnt[k]);
        for (e = 0; e < bp_nex[k]; e++) fprintf(f, " [%lu %lu→%lu]", bp_ex[k][e][0], bp_ex[k][e][1], bp_ex[k][e][2]);
    }
    fprintf(f, "\r\n");
    {   DWORD h, n = bp_nb < 4 ? bp_nb : 4;
        for (h = 0; h < n; h++) {
            BYTE (*B)[0x80] = bp_hist[(bp_nb - 1 - h) & 3];
            fprintf(f, "  %lu 回前の戦場に入った時: 戦いの情報 +600〜+67F:", h);
            for (k = 0; k < 0x80; k++) fprintf(f, "%s%02X", (k % 16) ? " " : (k ? " | " : " "), B[0][k]);
            fprintf(f, "\r\n    軍 0 の +00〜+3F:");
            for (k = 0; k < 0x40; k++) fprintf(f, " %02X", B[1][k]);
            fprintf(f, "\r\n    軍 1 の +00〜+3F:");
            for (k = 0; k < 0x40; k++) fprintf(f, " %02X", B[2][k]);
            fprintf(f, "\r\n");
        }
    }
}
/* (184) [Debug] WatchWrite: ハードウェアの見張り(デバッグレジスタ)で 書いた場所を調べる。
   1 = プレイヤーの疲労(記録 +0x71、DR0)と 拠点 1〜3 の持ち主(拠点の記録 +0x1E0、DR1〜DR3)。2 秒ごとに全スレッドに付け直す。
   (183) の PAGE_GUARD は 戦場の読み込みで止まったのでやめた */
#define GWW_MAX 128
typedef struct { DWORD eip, ret[3], cnt, oldv, newv, kind; } GwHit;
static GwHit gwTab[GWW_MAX];
static int gwN;
static DWORD gwAddr[4], gwWrites, gwOther, gwSet, gwLast; DWORD bqCurGrp = 0xFFFFFFFF;
static DWORD gwPrev[4];
static LONG CALLBACK gw_veh(EXCEPTION_POINTERS *ep)
{
    CONTEXT *c = ep->ContextRecord;
    DWORD e, k, d;
    if (ep->ExceptionRecord->ExceptionCode != EXCEPTION_SINGLE_STEP || !(c->Dr6 & 0xF)) return EXCEPTION_CONTINUE_SEARCH;
    for (d = 0; d < 4; d++) if (c->Dr6 & (1u << d)) break;
    c->Dr6 = 0;
    if (d == 4 || !gwAddr[d]) return EXCEPTION_CONTINUE_EXECUTION;
    e = c->Eip - g_base;
    gwWrites++;
    for (k = 0; k < (DWORD)gwN; k++) if (gwTab[k].eip == e && gwTab[k].kind == d) break;
    if (k == (DWORD)gwN) {
        if (gwN >= GWW_MAX) { gwOther++; return EXCEPTION_CONTINUE_EXECUTION; }
        memset(&gwTab[k], 0, sizeof(GwHit)); gwTab[k].eip = e; gwTab[k].kind = d; gwN++;
        {   DWORD *sp = (DWORD *)c->Esp, j; int n = 0;
            for (j = 0; j < 96 && n < 3; j++) {
                DWORD x;
                if (IsBadReadPtr(sp + j, 4)) break;
                x = sp[j];
                if (x > g_base + 0x1000 && x < g_base + 0x900000) gwTab[k].ret[n++] = x - g_base;
            }
        }
    }
    gwTab[k].cnt++;
    gwTab[k].oldv = gwPrev[d];
    if (gwMode == 3 || gwMode == 4 || gwMode == 10 || gwMode == 12) return EXCEPTION_CONTINUE_EXECUTION;   /* (223) 読みも見張るので、ここで番地を読むと また止まって 繰り返し(222 のスタックあふれ) */
    gwTab[k].newv = (gwMode >= 2) ? *(volatile DWORD *)gwAddr[d] : *(volatile BYTE *)gwAddr[d];
    gwPrev[d] = gwTab[k].newv;
    return EXCEPTION_CONTINUE_EXECUTION;
}
/* (267) +343770(カメラの向きを計算し直す)を呼んだ所ごとの回数。[Debug] WatchResetKey(既定 F7)で 見張りの表と一緒に 0 に戻す */
static DWORD ccRet[32], ccCnt[32], ccN, ccOther; static DWORD gwResets;
void __cdecl cam_caller(DWORD ret)
{
    DWORD k, r = ret - g_base;
    for (k = 0; k < ccN; k++) if (ccRet[k] == r) { ccCnt[k]++; return; }
    if (ccN < 32) { ccRet[ccN] = r; ccCnt[ccN] = 1; ccN++; } else ccOther++;
}
static void gw_tick(void)
{
    static int vehOn;
    DWORD ad[4] = {0, 0, 0, 0}, now = GetTickCount(), me = GetCurrentThreadId(), pid = GetCurrentProcessId(), i;
    HANDLE sn;
    THREADENTRY32 te;
    if (!gwMode) return;
    {   static int prev;   /* (267) 押した時に 表を空にする(壁ぎわだけの記録を取るため) */
        int down = gwResetKey > 0 && gwResetKey < 256 && (GetAsyncKeyState(gwResetKey) & 0x8000) != 0;
        if (down && !prev) { gwN = 0; gwWrites = 0; gwOther = 0; memset(ccCnt, 0, sizeof(ccCnt)); ccN = 0; ccOther = 0; gwResets++; mod_log("[書いた場所の調べ] (267) キーで記録を 0 に戻しました(%lu 回目)", gwResets); }
        prev = down;
    }
    {   DWORD recs = rdw(g_base + A(0x9C3B8C)), pi = rdw(g_base + A(0x9DAE84)), pb = rdw(g_base + A(0x9C39E0));
        int id = -1;
        if (pi && !IsBadReadPtr((void *)(pi + 0x2298), 2)) id = *(volatile short *)(pi + 0x2298);
        if (recs && id >= 0 && id <= 0x836) ad[0] = recs + id * 0xD4 + 0x71;
        if (pb) for (i = 1; i < 4; i++) ad[i] = pb + 0xDC5BC + i * 0x2E8 + 0x1E0;
        if (gwMode == 2) {   /* (218) 物資(自分の資源の記録 +0)と、プレイヤーの軍の 本陣以外の拠点 3 つの Lv(+0x1B0) */
            int oc, n = 0;
            DWORD j;
            memset(ad, 0, sizeof(ad));
            ad[0] = rs_own(&oc);
            if (pb && !IsBadReadPtr((void *)(pb + 0xDC5BC), 20 * 0x2E8))
                for (j = 0; j < 20 && n < 3; j++) {
                    DWORD r = pb + 0xDC5BC + j * 0x2E8;
                    if (rdw(r + 0x14) != j || rdw(r + 0x1E0) != 0 || rdw(r + 0x1AC) < 2 || rdw(r + 0x1AC) > 5) continue;
                    ad[1 + n++] = r + 0x1B0;
                }
        }
        if (gwMode == 4) {   /* (239) 拠点のまわりの敵(bq_tick)で一番多い組 = 拠点の兵の組 */
            memset(ad, 0, sizeof(ad));
            if (pb && bqCurGrp < 0xFA) { DWORD g = pb + 0x628 + bqCurGrp * 0x1BC; ad[0] = g + 0x110; ad[1] = g + 0x114; ad[2] = g + 0x118; ad[3] = g + 0x120; }
        }
        if (gwMode == 6) {   /* (253) */
            DWORD t = rdw(g_base + A(0x9C3A28)), pt2 = rdw(g_base + A(0x9C39E4)), p1 = pt2 ? rdw(pt2 + 0x110) : 0xFFFF, c = (t && p1 < 150) ? rdw(t + 0xDC + p1 * 4) : 0;
            memset(ad, 0, sizeof(ad));
            if (c) { ad[0] = c + 0x40C; ad[1] = c + 0x45C; }
        }
        if (gwMode == 7) {   /* (262) 拠点急襲・拠点占拠: 自軍(軍 0)の拠点につながる 敵・中立の拠点(本陣以外)の持ち主(+0x1E0)を 4 つまで */
            DWORD j, q; int n = 0;
            memset(ad, 0, sizeof(ad));
            if (pb && !IsBadReadPtr((void *)(pb + 0xDC5BC), 20 * 0x2E8))
                for (j = 0; j < 20 && n < 4; j++) {
                    DWORD r = pb + 0xDC5BC + j * 0x2E8; int nb = 0;
                    if (rdw(r + 0x14) != j || rdw(r + 0x1E0) == 0 || rdw(r + 0x1A8) == 1) continue;
                    for (q = 0; q < 8; q++) { DWORD o = rdw(r + 0x18 + q * 4); if (o < 20 && rdw(pb + 0xDC5BC + o * 0x2E8 + 0x1E0) == 0) nb = 1; }
                    if (nb) ad[n++] = r + 0x1E0;
                }
        }
        if (gwMode == 8) {   /* (262) カメラ: +343770 で見た カメラの物の 目の位置 +0x14 / +0x18 / +0x1C と 見る所 +0x04 */
            memset(ad, 0, sizeof(ad));
            if (camObj && !IsBadReadPtr((void *)camObj, 0x24)) { ad[0] = camObj + 0x14; ad[1] = camObj + 0x18; ad[2] = camObj + 0x1C; ad[3] = camObj + 0x04; }
        }
        if (gwMode == 9) {   /* (266) カメラ: 制御(+352D50 の edi)の 目の行き先 +0x88 / +0x8C / +0x90 と カメラの物の 横の向き +0x298 */
            memset(ad, 0, sizeof(ad));
            if (camCtl && !IsBadReadPtr((void *)(camCtl + 0x88), 12)) { ad[0] = camCtl + 0x88; ad[1] = camCtl + 0x8C; ad[2] = camCtl + 0x90; }
            if (camObj && !IsBadReadPtr((void *)(camObj + 0x298), 4)) ad[3] = camObj + 0x298;
        }
        if (gwMode == 5) {   /* (240) */
            memset(ad, 0, sizeof(ad));
            if (pb && bqCurGrp < 0xFA) { DWORD g = pb + 0x628 + bqCurGrp * 0x1BC, arr = rdw(g + 0x160), cnt = rdw(g + 0x168);
                if (arr && cnt && cnt < 64 && !IsBadReadPtr((void *)arr, cnt * 2)) { DWORD m0 = *(volatile WORD *)arr, m1 = *(volatile WORD *)(arr + (cnt - 1) * 2);
                    if (m0 < 600) { ad[0] = pb + 0x1B7C0 + m0 * 0x268 + 0x24; ad[1] = ad[0] + 4; }
                    if (m1 < 600 && m1 != m0) { ad[2] = pb + 0x1B7C0 + m1 * 0x268 + 0x24; ad[3] = ad[2] + 4; } } }
        }
        if (gwMode == 10) {   /* (277) 結婚: プレイヤーの性別(武将の記録 +0x13、1 バイト)を 読む所・書く所。告白 / 義兄弟願 を選ぶ所を探す */
            memset(ad, 0, sizeof(ad));
            if (recs && id >= 0 && id <= 0x836) ad[0] = recs + id * 0xD4 + 0x13;
        }
        if (gwMode == 12) {   /* (303) 配偶者 +0x229A(2 バイト)/ 義兄弟 +0x229C・+0x229E(4 バイト) */
            memset(ad, 0, sizeof(ad));
            if (pi) { ad[0] = pi + 0x229A; ad[1] = pi + 0x229C; }
        }
        if (gwMode == 11 && pb) {   /* (290) 増援が出る時に書く所 */
            memset(ad, 0, sizeof(ad));
            ad[0] = pb + 0x628 + 29 * 0x1BC + 0x64; ad[1] = pb + 0x77C88 + 29 * 0x78 + 0x1C; ad[2] = pb + 0x7DE2C + 29 * 0x138 + 0x18; ad[3] = pb + 0x628 + 9 * 0x1BC + 0x64;
        }
        if (gwMode == 3) {   /* (222) 軍の記録 [9C39E0]+0x58+軍×0x2E8 の +0x7C 補給 / +0x80 攻撃 / +0x84 防御拠点の数(軍 0)と 軍 1 の攻撃。読む所も */
            memset(ad, 0, sizeof(ad));
            if (pb) { ad[0] = pb + 0x58 + 0x7C; ad[1] = pb + 0x58 + 0x80; ad[2] = pb + 0x58 + 0x84; ad[3] = pb + 0x58 + 0x2E8 + 0x80; }
        }
    }
    if (!memcmp(ad, gwAddr, sizeof(ad)) && now - gwLast < 2000) return;
    gwLast = now;
    if (memcmp(ad, gwAddr, sizeof(ad))) {
        for (i = 0; i < 4; i++) gwPrev[i] = (ad[i] && !IsBadReadPtr((void *)ad[i], 4)) ? (gwMode >= 2 ? *(DWORD *)ad[i] : *(BYTE *)ad[i]) : 0;
        mod_log("[書いた場所の調べ] 疲労 %08lX / 拠点の持ち主 %08lX %08lX %08lX", ad[0], ad[1], ad[2], ad[3]);
    }
    memcpy(gwAddr, ad, sizeof(ad));
    if (!vehOn) { AddVectoredExceptionHandler(1, gw_veh); vehOn = 1; }
    sn = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (sn == INVALID_HANDLE_VALUE) return;
    te.dwSize = sizeof(te);
    if (Thread32First(sn, &te)) do {
        HANDLE h;
        CONTEXT c;
        if (te.th32OwnerProcessID != pid || te.th32ThreadID == me) continue;
        h = OpenThread(THREAD_GET_CONTEXT | THREAD_SET_CONTEXT | THREAD_SUSPEND_RESUME, FALSE, te.th32ThreadID);
        if (!h) continue;
        if (SuspendThread(h) != (DWORD)-1) {
            memset(&c, 0, sizeof(c));
            c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
            if (GetThreadContext(h, &c)) {
                DWORD *dr[4] = {&c.Dr0, &c.Dr1, &c.Dr2, &c.Dr3};
                c.Dr7 = 0;
                for (i = 0; i < 4; i++) {
                    *dr[i] = ad[i];
                    if (ad[i]) c.Dr7 |= (1u << (2 * i)) | ((gwMode == 3 || gwMode == 4 || gwMode == 10 || gwMode == 12 ? 3u : 1u) << (16 + 4 * i)) | ((gwMode == 10 || (i == 0 && gwMode < 2) ? 0u : (gwMode == 12 && i == 0) ? 1u : 3u) << (18 + 4 * i));   /* (222) 3 = 読み書き */   /* 書き込み、疲労 1 バイト / 持ち主 4 バイト */
                }
                if (SetThreadContext(h, &c)) gwSet++;
            }
            ResumeThread(h);
        }
        CloseHandle(h);
    } while (Thread32Next(sn, &te));
    CloseHandle(sn);
}
/* (264) [Debug] BaseOwnerProbe: 拠点の持ち主を変える 2 つの関数の入口で、呼んだ道(スタックの中の Launch.exe の番地 8 つ)と引数を残す。
   0 = +7922B0(cdecl 拠点, ?, 新しい持ち主)、1 = +795670(+79A281 から、中で +795967 が持ち主を書く) */
/* (270) [Text] 番号=文: ゲームの文(+59C980、文の物 [9D0D30]、組 0)を置き換える。番号は DW8E_Text.txt([Debug] DumpText=1)と同じ。
   ini の文(UTF-8)を ゲームの文字コード(日本語版 932 / 中国語版 950 / 英語版 1252)にする。\n で改行 */
#define TXT_MAX 1200   /* (339) 曲の名前も入れるので 128 → 1200 */
static DWORD txtId[TXT_MAX]; static char *txtStr[TXT_MAX];
static void load_text(void)
{
    static char buf[262144];
    char *p; DWORD n; int pass, nOv = 0;
    int cp = mod_lang() == 0 ? 932 : mod_lang() == 2 ? 950 : 1252;   /* (374) 中国語版は Big5(UTF-8 のままは化けた) */
    txtN = 0;
    for (pass = 0; pass < 2; pass++) {   /* (372) 2 回目 = 版ごとの [Text_EN] / [Text_CN](同じ番号は上書き。英語版は日本語が出ないので) */
    if (pass == 1 && mod_lang() == 0) break;
    n = GetPrivateProfileSectionA(pass == 0 ? "Text" : mod_lang() == 1 ? "Text_EN" : "Text_CN", buf, sizeof(buf), g_ini);
    for (p = buf; n && *p; p += strlen(p) + 1) {
        char *eq = strchr(p, '='), *e2, tmp[1024]; WCHAR w[1024]; long id; int i, j, wl, bl;
        int slot = txtN;
        if (*p == ';' || !eq) continue;
        id = strtol(p, &e2, 10);
        if (e2 == p || id < 0 || id > 0xFFFF) continue;
        if (pass == 1) for (i = 0; i < txtN; i++) if (txtId[i] == (DWORD)id) { slot = i; break; }
        if (slot >= TXT_MAX) continue;
        for (i = 0, j = 0; eq[1 + i] && j < (int)sizeof(tmp) - 1; i++) {   /* \n → 改行 */
            if (eq[1 + i] == '\\' && eq[2 + i] == 'n') { tmp[j++] = '\n'; i++; } else tmp[j++] = eq[1 + i];
        }
        tmp[j] = 0;
        wl = MultiByteToWideChar(CP_UTF8, 0, tmp, -1, w, 1024);
        if (wl <= 0) continue;
        bl = WideCharToMultiByte(cp, 0, w, -1, NULL, 0, NULL, NULL);
        if (bl <= 0) continue;
        {   char *d = (char *)HeapAlloc(GetProcessHeap(), 0, bl + 1);
            if (!d) continue;
            WideCharToMultiByte(cp, 0, w, -1, d, bl, NULL, NULL);
            txtStr[slot] = d; txtId[slot] = (DWORD)id;
            if (slot == txtN) txtN++; else nOv++;
        }
    }
    }
    if (txtN) mod_log("[設定] ゲームの文を %d 個 置き換える(版ごとの文で上書き %d 個)", txtN, nOv);
}
/* (339) [BgmTable] 曲=流れの番号,分類,戦場(1 = 戦場で選べる),並び(省略 = 曲の番号): 曲の表(+0x3C + 曲 × 8: w 並び, w 副, w 流れ, b 戦場, b 分類)を書き換える。
   分類 0〜17 = 三國無双 / 真 / 真2 / 真2猛将伝 / 真3 / 真3猛将伝 / 真3E / 真4 / 真4猛将伝 / 真4E / 真5 / 真5E / 真6 / 真6猛将伝 / 真6E / 真7 / 真7猛将伝 / 真7E(文 881 + 分類)。
   流れ = -1 で その曲を消す。名前は [Text] 18579 + 曲 */
static void bgm_load(void)
{
    static char buf[65536];
    char *p; DWORD n = GetPrivateProfileSectionA("BgmTable", buf, sizeof(buf), g_ini);
    memset(bgmCustom, 0, sizeof(bgmCustom)); bgmSetN = 0;
    for (p = buf; n && *p; p += strlen(p) + 1) {
        long id, v[4] = {-1, 15, 1, -1}; int k = 0; char *q = p, *e;   /* (340) v = ファイル, 分類, 戦場, 番号(表示の番号 − 1、省略 = 曲) */
        if (*p == ';') continue;
        id = strtol(q, &e, 10);
        if (e == q || *e != '=' || id < 0 || id >= 0x352) { mod_log("[エラー] [BgmTable] %s(曲は 0〜849)", p); continue; }
        q = e + 1;
        while (k < 4) { long x = strtol(q, &e, 10); if (e == q) break; v[k++] = x; q = e; while (*q == ',' || *q == ' ') q++; }
        if (k < 1) { mod_log("[エラー] [BgmTable] %s(曲=流れ,分類,戦場)", p); continue; }
        if (v[1] < 0 || v[1] > 17) { mod_log("[エラー] [BgmTable] 曲 %ld の分類 %ld(0〜17)", id, v[1]); continue; }
        if (v[0] >= 1000 || (v[3] >= 0x352)) { mod_log("[エラー] [BgmTable] 曲 %ld: ファイル 0〜999、番号 0〜849", id); continue; }
        bgmSet[id][0] = (short)v[0]; bgmSet[id][1] = (short)(v[3] < 0 ? id : v[3]); bgmSet[id][2] = (short)v[1]; bgmSet[id][3] = (short)(v[2] != 0);
        bgmCustom[id] = v[0] >= 0 ? 1 : 2; bgmSetN++;
    }
    if (bgmSetN) mod_log("[設定] (339) 曲の表を %d 曲 書き換える", bgmSetN);
}
void __cdecl bgm_apply(DWORD mgr)
{
    int id, n = 0;
    FILE *f; char path[MAX_PATH];
    if (!mgr || IsBadWritePtr((void *)(mgr + 0x3C), 0x352 * 8)) return;
    /* 元の表を DW8E_BgmTable.txt に(道具で使う) */
    snprintf(path, sizeof(path), "%s\\DW8E_BgmTable.txt", g_dir);
    if ((f = fopen(path, "wb")) != NULL) {
        fprintf(f, "# DW8E 曲の表(mod %s)。曲\tファイル(RES\\B00ddd)\t副\t番号(表示 − 1)\t戦場\t分類\t書き換え\r\n", MOD_VERSION);
        for (id = 0; id < 0x352; id++) {
            BYTE *e = (BYTE *)(mgr + 0x3C + id * 8);
            fprintf(f, "%d\t%d\t%d\t%d\t%d\t%d\t%d\r\n", id, *(short *)e, *(short *)(e + 2), *(short *)(e + 4), e[6], e[7], bgmCustom[id]);
        }
        fclose(f);
    }
    for (id = 0; id < 0x352; id++) {
        BYTE *e;
        if (!bgmCustom[id]) continue;
        e = (BYTE *)(mgr + 0x3C + id * 8);
        if (bgmCustom[id] == 2) { *(short *)e = -1; *(short *)(e + 2) = -1; *(short *)(e + 4) = -1; e[6] = 0; e[7] = 0xFF; n++; continue; }
        *(short *)e = bgmSet[id][0]; *(short *)(e + 2) = -1; *(short *)(e + 4) = bgmSet[id][1]; e[6] = (BYTE)bgmSet[id][3]; e[7] = (BYTE)bgmSet[id][2];
        n++;
    }
    if (n) mod_log("[BGM] (339) 曲の表を %d 曲 書き換えた", n);
}
/* (271) 呼んだ文の物・組ごとの回数(置き換える番号の時だけ)。[9D0D30] / 組 0 以外は 元の文が [9D0D30] / 組 0 の文と同じ時だけ置き換える */
extern const char *__cdecl txt_orig(DWORD obj, DWORD grp, DWORD id);
static DWORD txObj[8], txGrp[8], txCnt[8], txRep[8], txN, txMiss;
static void ts_mark(DWORD obj, DWORD grp, DWORD id);
const char *__cdecl txt_find(DWORD obj, DWORD grp, DWORD id)
{
    int k; DWORD j;
    if (tsOn) ts_mark(obj, grp, id);   /* (294) */
    if (raidTxtN || raid_txtWin()) { const char *r = raid_txt(obj, grp, id); if (r) return r; }   /* (348) */
    for (k = 0; k < txtN; k++) if (txtId[k] == id) break;
    if (k == txtN) return NULL;
    for (j = 0; j < txN; j++) if (txObj[j] == obj && txGrp[j] == grp) break;
    if (j == txN) { if (txN < 8) { txObj[j] = obj; txGrp[j] = grp; txN++; } else j = 0xFFFFFFFF; }
    if (j != 0xFFFFFFFF) txCnt[j]++;
    if (!(obj == txtObj && grp == 0)) {
        const char *a = txt_orig(obj, grp, id), *b = txt_orig(txtObj, 0, id);
        if (!a || !b || IsBadReadPtr(a, 1) || IsBadReadPtr(b, 1) || strcmp(a, b)) { txMiss++; return NULL; }
    }
    if (j != 0xFFFFFFFF) txRep[j]++;
    txtHit++;
    return txtStr[k];
}
typedef struct { DWORD which, a[3], ret[8], t, oldOwn; } BoRec;
static BoRec boRing[24]; static DWORD boN;
static DWORD boNewOwn, boRec;
void __cdecl bo_log(DWORD which, DWORD *sp);
void __cdecl bo_log1(DWORD newOwn, DWORD rec, DWORD *sp) { boNewOwn = newOwn; boRec = rec; bo_log(1, sp); }
void __cdecl bo_log(DWORD which, DWORD *sp)
{
    BoRec *r = &boRing[boN % 24];
    DWORD j, n = 0, b0 = rdw(g_base + A(0x9C39E0));
    memset(r, 0, sizeof(*r));
    r->which = which; r->t = GetTickCount();
    if (which == 0) for (j = 0; j < 3; j++) r->a[j] = IsBadReadPtr(sp + 1 + j, 4) ? 0 : sp[1 + j];
    else { r->a[0] = boNewOwn; r->a[1] = boRec; }
    if (which == 0) {   /* (265) +7922B0(拠点, 新しい持ち主, ?)。持ち主が変わる時だけ残す */
        r->oldOwn = (b0 && r->a[0] < 20) ? rdw(b0 + 0xDC5BC + r->a[0] * 0x2E8 + 0x1E0) : 0xFFFFFFFF;
        if (r->oldOwn == r->a[1]) return;
    } else {            /* (265) +795965: a[0] = 新しい持ち主(ecx)、a[1] = 拠点の記録(esi)→ 拠点の番号に */
        DWORD rec = r->a[1];
        r->a[2] = (b0 && rec >= b0 + 0xDC5BC && rec < b0 + 0xDC5BC + 20 * 0x2E8) ? (rec - b0 - 0xDC5BC) / 0x2E8 : 0xFFFFFFFF;
        r->oldOwn = rdw(rec + 0x1E0);
        if (r->oldOwn == r->a[0]) return;
    }
    for (j = 0; j < 160 && n < 8; j++) {
        DWORD x;
        if (IsBadReadPtr(sp + j, 4)) break;
        x = sp[j];
        if (x > g_base + 0x1000 && x < g_base + 0x900000) r->ret[n++] = x - g_base;
    }
    boN++;
}
static void bo_status(FILE *f)
{
    DWORD k, s0 = boN > 24 ? boN - 24 : 0;
    fprintf(f, "[拠点の持ち主の調べ] (265) 持ち主が変わった %lu 回(新しい順。種類 0 = +7922B0 引数(拠点, 新しい持ち主, ?)/ 1 = +795967 で書いた(新しい持ち主, 記録, 拠点)):\r\n", boN);
    for (k = boN; k > s0; k--) {
        BoRec *r = &boRing[(k - 1) % 24];
        fprintf(f, "  %lu 秒前 種類 %lu 引数 %ld %ld %ld(前の持ち主 %ld)呼んだ道 +%06lX +%06lX +%06lX +%06lX +%06lX +%06lX +%06lX +%06lX\r\n",
            (GetTickCount() - r->t) / 1000, r->which, (long)r->a[0], (long)r->a[1], (long)r->a[2], (long)r->oldOwn,
            r->ret[0], r->ret[1], r->ret[2], r->ret[3], r->ret[4], r->ret[5], r->ret[6], r->ret[7]);
    }
}
static void gw_status(FILE *f)
{
    int k;
    fprintf(f, "[書いた場所の調べ] 疲労 %08lX / 拠点の持ち主 %08lX %08lX %08lX、付けた %lu 回、書いた %lu 回(表から溢れた %lu)\r\n", gwAddr[0], gwAddr[1], gwAddr[2], gwAddr[3], gwSet, gwWrites, gwOther);
    for (k = 0; k < gwN; k++) {
        GwHit *h = &gwTab[k];
        fprintf(f, "  %s +%06lX(呼び出し元らしい +%06lX +%06lX +%06lX): %lu 回、最後 %lu → %lu\r\n", gwMode == 12 ? (h->kind == 0 ? "配偶者 +0x229A" : "義兄弟 +0x229C / +0x229E") : gwMode == 11 ? (h->kind == 0 ? "TypeID 29 武将 +0x64" : h->kind == 1 ? "TypeID 29 枠 +0x1C" : h->kind == 2 ? "TypeID 29 状態 +0x18" : "TypeID 9 武将 +0x64") : gwMode == 10 ? "プレイヤーの性別(+0x13)" : gwMode == 9 ? (h->kind == 0 ? "目の行き先 X(制御 +0x88)" : h->kind == 1 ? "目の行き先 Y(+0x8C)" : h->kind == 2 ? "目の行き先 Z(+0x90)" : "横の向き(カメラ +0x298)") : gwMode == 8 ? (h->kind == 0 ? "カメラの目 X(+0x14)" : h->kind == 1 ? "カメラの目 Y(+0x18)" : h->kind == 2 ? "カメラの目 Z(+0x1C)" : "カメラの見る所 X(+0x04)") : gwMode == 7 ? (h->kind == 0 ? "拠点の持ち主 1" : h->kind == 1 ? "拠点の持ち主 2" : h->kind == 2 ? "拠点の持ち主 3" : "拠点の持ち主 4") : gwMode == 6 ? (h->kind == 0 ? "キャラ +0x40C(今の武器 +0x40D)" : h->kind == 1 ? "キャラ +0x45C(+0x45F)" : "?") : gwMode == 5 ? (h->kind == 0 ? "最初の隊員 +0x24 上限" : h->kind == 1 ? "最初の隊員 +0x28 兵" : h->kind == 2 ? "最後の隊員 +0x24 上限" : "最後の隊員 +0x28 兵") : gwMode == 4 ? (h->kind == 0 ? "兵の組 +0x110" : h->kind == 1 ? "兵の組 +0x114" : h->kind == 2 ? "兵の組 +0x118" : "兵の組 +0x120") : gwMode == 3 ? (h->kind == 0 ? "軍0 補給拠点の数" : h->kind == 1 ? "軍0 攻撃拠点の数" : h->kind == 2 ? "軍0 防御拠点の数" : "軍1 攻撃拠点の数") : h->kind == 0 ? (gwMode == 2 ? "物資" : "疲労") : h->kind == 1 ? (gwMode == 2 ? "拠点の Lv 1" : "拠点 1") : h->kind == 2 ? (gwMode == 2 ? "拠点の Lv 2" : "拠点 2") : (gwMode == 2 ? "拠点の Lv 3" : "拠点 3"),
            h->eip, h->ret[0], h->ret[1], h->ret[2], h->cnt, h->oldv, h->newv);
    }
}

/* (194) [Chaos] RandomWeapon: 自分が武器を切り替えたら、もう 1 本(次に切り替える方)を ランダムな武器にする。
   プレイヤーの物体 = [9C39E4](1P の行)、+0xF8 = 戦場の記録(+0x34 / +0x36 = 2 本の武器の番号)、+0x240 = 今の武器(0 / 1)。
   武器の表 [9C3BEC] + 番号×0x34: +0 = 種類、+4 = 攻撃。番号 ÷ 3 の余り = 天 / 地 / 人。
   種類ごとに 天の番号(3 の倍数)を番号の順に並べ、RandomWeaponTier 番目(既定 3)を候補にする。戦場を出たら元の 2 本に戻す */
static WORD wpnCand[128]; static int wpnNCand, wpnBuilt;
static DWORD wpnRec, wpnCnt, wpnFail, wpnRestore; static WORD wpnOrig[2], wpnSet[2]; static int wpnLast = -1;
static void wpn_build(void)
{
    DWORD wt = rdw(g_base + A(0x9C3BEC)), id;
    int cnt[0x80];
    if (!wt || IsBadReadPtr((void *)wt, 0x1350 * 0x34)) return;
    memset(cnt, 0, sizeof(cnt));
    wpnNCand = 0;
    for (id = 0; id < 0x1350; id += 3) {
        int ty = *(short *)(wt + id * 0x34);
        if (ty < 0 || ty >= 0x7D || *(short *)(wt + id * 0x34 + 4) <= 0) continue;
        cnt[ty]++;
        if (cnt[ty] == wpnTier && wpnNCand < 128) wpnCand[wpnNCand++] = (WORD)id;
    }
    wpnBuilt = 1;
    mod_log("[武器のランダム] 候補 %d 本(種類ごとに %d 番目の武器)", wpnNCand, wpnTier);
}
static void wpn_tick(void)
{
    DWORD obj = rdw(g_base + A(0x9C39E4)), rec;
    int cur;
    if (!wpnOn) return;
    rec = (obj && !IsBadReadPtr((void *)(obj + 0xF8), 4)) ? rdw(obj + 0xF8) : 0;
    if (rec && IsBadReadPtr((void *)(rec + 0x34), 4)) rec = 0;
    if (rec && rec == wpnRec && wpnSet[0] && (*(WORD *)(rec + 0x34) != wpnSet[0] || *(WORD *)(rec + 0x36) != wpnSet[1])) {
        wpnRec = 0; wpnSet[0] = wpnSet[1] = 0;   /* (195) 同じ場所の記録をゲームが書き直した = 次の戦場。元に戻さずに選び直す */
    }
    if (rec != wpnRec) {   /* 戦場が変わった: 前の記録を元に戻す */
        if (wpnRec && !IsBadWritePtr((void *)(wpnRec + 0x34), 4)) {
            int k;
            for (k = 0; k < 2; k++) if (wpnSet[k] && *(WORD *)(wpnRec + 0x34 + k * 2) == wpnSet[k]) { *(WORD *)(wpnRec + 0x34 + k * 2) = wpnOrig[k]; wpnRestore++; }
        }
        wpnRec = rec; wpnLast = -1; wpnSet[0] = wpnSet[1] = 0;
        if (rec) {
            wpnOrig[0] = *(WORD *)(rec + 0x34); wpnOrig[1] = *(WORD *)(rec + 0x36);
            /* (195) 戦場に入った直後(読み込みの前)に 2 本ともランダムに。切り替えの時に変えると 武器の物が無く落ちる(+639866) */
            if (!wpnBuilt) wpn_build();
            if (wpnNCand > 0) {
                int k, c0 = mod_rand() % wpnNCand, c1 = wpnNCand > 1 ? (c0 + 1 + mod_rand() % (wpnNCand - 1)) % wpnNCand : c0;
                for (k = 0; k < 2; k++) {
                    WORD nw = (WORD)(wpnCand[k ? c1 : c0] + mod_rand() % 3);
                    *(WORD *)(rec + 0x34 + k * 2) = nw; wpnSet[k] = nw;
                }
                wpnCnt++;
                mod_log("[武器のランダム] 戦場に入った: %u / %u → %u / %u", wpnOrig[0], wpnOrig[1], wpnSet[0], wpnSet[1]);
            } else wpnFail++;
        }
        return;
    }
    return;   /* (195) 切り替えの時には変えない */
    if (!rec) return;
    cur = *(volatile BYTE *)(obj + 0x240);
    if (cur > 1) return;
    if (wpnLast < 0) { wpnLast = cur; return; }
    if (cur == wpnLast) return;
    wpnLast = cur;
    if (!wpnBuilt) wpn_build();
    if (wpnNCand <= 0) { wpnFail++; return; }
    {   int other = cur ^ 1;
        WORD nw = (WORD)(wpnCand[mod_rand() % wpnNCand] + mod_rand() % 3);
        *(WORD *)(rec + 0x34 + other * 2) = nw;
        wpnSet[other] = nw; wpnCnt++;
    }
}

/* (199) [Debug] DemoProbe: 戦闘の設定 [9C39F4](+0 / +4 = 64 ビットの印、+4012E0 が調べる)の 先頭 0x100 バイトを見張る。
   印が変わったら mod_log に全体を、変わった時から 1 秒ごとの値の変化(10 秒ごとにまとめ)も残す。デモの印と 60 秒を数える所を探す */
static DWORD dpLast[64], dpFlags[2], dpT0, dpChg[64], dpLastLog;
static void dp_tick(void)
{
    DWORD bab = rdw(g_base + A(0x9C39F4)), now = GetTickCount(), k;
    char buf[900]; int L = 0;
    if (!dpOn || !bab || IsBadReadPtr((void *)bab, 0x100)) return;
    if (rdw(bab) != dpFlags[0] || rdw(bab + 4) != dpFlags[1]) {
        dpFlags[0] = rdw(bab); dpFlags[1] = rdw(bab + 4); dpT0 = now; dpLastLog = now;
        L = snprintf(buf, sizeof(buf), "[デモの調べ] 印 %08lX %08lX に変わった。設定 +00〜+FC:", dpFlags[1], dpFlags[0]);
        for (k = 0; k < 64 && L < 860; k++) L += snprintf(buf + L, sizeof(buf) - L, " %lX", rdw(bab + k * 4));
        mod_log("%s", buf);
        for (k = 0; k < 64; k++) { dpLast[k] = rdw(bab + k * 4); dpChg[k] = 0; }
        return;
    }
    for (k = 0; k < 64; k++) { DWORD x = rdw(bab + k * 4); if (x != dpLast[k]) { dpChg[k]++; dpLast[k] = x; } }
    if (now - dpLastLog >= 10000 && now - dpT0 < 900000) {   /* 10 秒ごとに 変わった所の今の値 */
        dpLastLog = now;
        L = snprintf(buf, sizeof(buf), "[デモの調べ] 印が変わってから %lu 秒。変わっている所(+場所=値(回数)):", (now - dpT0) / 1000);
        for (k = 0; k < 64 && L < 860; k++) if (dpChg[k]) L += snprintf(buf + L, sizeof(buf) - L, " +%lX=%lX(%lu)", k * 4, dpLast[k], dpChg[k]);
        mod_log("%s", buf);
        for (k = 0; k < 64; k++) dpChg[k] = 0;
    }
}

/* (203) 乱数: ゲームの乱数(+40A036 などの 線形合同、種 [9C3DF4])は起動時 0 から始まるので 毎回同じ並びになる。
   この mod の rand() も種を入れていなかった。[Mod] RandomSeed=1 で、起動時と 場面([A1F580]+0x2C)が変わるたびに 種に時刻を混ぜる */
static DWORD rsCnt, rsLastScene = 0xFFFFFFFF, msKeepCnt, msZeroCnt;
static void rs_tick(void)
{
    DWORD sc = rdw(g_base + A(0xA1F580) + 0x2C), a = g_base + A(0x9C3DF4);
    LARGE_INTEGER q;
    if (!rsOn || sc == rsLastScene) return;
    rsLastScene = sc;
    QueryPerformanceCounter(&q);
    if (!IsBadWritePtr((void *)a, 4)) { *(volatile DWORD *)a ^= (DWORD)q.QuadPart * 2654435761u ^ GetTickCount(); rsCnt++; }
    srand((unsigned)(q.QuadPart ^ GetTickCount() ^ GetCurrentProcessId()));
    mrRnd ^= (unsigned)q.LowPart * 2654435761u; if (!mrRnd) mrRnd = 1;   /* (273) */
}

/* (204) [Debug] DumpPersons=1: 場面が変わるたびに 武将の表(セーブの記録の番号 → 人の番号 [9C3B58]+0x1C+k*2)と
   人の表 [9C3BDC]+人×0x48 の 名前・+0x0E キャラの番号・+0x06 モデルを DW8E_Persons.txt に書く(エディタが名前に使う) */
typedef const char *(__cdecl *NameByIdFn)(DWORD);
static DWORD pdLastScene = 0xFFFFFFFF, pdCnt;
static void pd_tick(void)
{
    DWORD sc = rdw(g_base + A(0xA1F580) + 0x2C), pt = rdw(g_base + A(0x9C3BDC)), map = rdw(g_base + A(0x9C3B58)), k;
    char path[MAX_PATH];
    FILE *f;
    int cp = mod_lang() == 0 ? 932 : mod_lang() == 2 ? 950 : 1252;
    if (!pdOn || sc == pdLastScene || !pt || !map) return;
    if (IsBadReadPtr((void *)(map + 0x1C), 0x837 * 2) || IsBadReadPtr((void *)pt, 0x48)) return;
    pdLastScene = sc;
    snprintf(path, sizeof(path), "%s\\DW8E_Persons.txt", g_dir);
    f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "\xEF\xBB\xBF# DW8E persons v1 scene=%lu lang=%d\r\n# 記録\t人\tキャラ\tモデル\t名前\r\n", sc, mod_lang());
    for (k = 0; k < 0x837; k++) {
        DWORD ow = *(volatile WORD *)(map + 0x1C + k * 2), e = pt + ow * 0x48;
        char nm[64] = "";
        int nid;
        if (ow > 0x937 || IsBadReadPtr((void *)e, 0x48)) { fprintf(f, "%lu\t%lu\t-\t-\t\r\n", k, ow); continue; }
        nid = *(volatile short *)e;
        if (nid >= 0 && nid <= 0x8DD) {
            const char *s = ((NameByIdFn)(g_base + A(0x5AE010)))((DWORD)nid);
            if (s && !IsBadReadPtr(s, 1)) {
                WCHAR w[32];
                int wl = MultiByteToWideChar(cp, 0, s, -1, w, 31);
                if (wl > 0) { w[31] = 0; WideCharToMultiByte(CP_UTF8, 0, w, -1, nm, sizeof(nm), NULL, NULL); }
            }
        }
        { char *c; for (c = nm; *c; c++) if (*c == '\t' || *c == '\r' || *c == '\n') *c = ' '; }
        fprintf(f, "%lu\t%lu\t%d\t%d\t%s", k, ow, *(volatile short *)(e + 0xE), *(volatile short *)(e + 6), nm);
        if (pdOn >= 2) {   /* (274) 性別の印を探す: 人の表 0x48 と 武将の記録([9C3B8C]+記録×0xD4)0xD4 */
            DWORD ob = rdw(g_base + A(0x9C3B8C)), j;
            fprintf(f, "\tP:");
            for (j = 0; j < 0x48; j++) fprintf(f, "%02X", *(volatile BYTE *)(e + j));
            if (ob && !IsBadReadPtr((void *)(ob + k * 0xD4), 0xD4)) { fprintf(f, "\tO:"); for (j = 0; j < 0xD4; j++) fprintf(f, "%02X", *(volatile BYTE *)(ob + k * 0xD4 + j)); }
        }
        fprintf(f, "\r\n");
    }
    if (pdOn >= 2) {   /* (274) イベントの表 [9DB38C](0x64 × 0xDC)とプレイヤーの情報 [9DAE84] の +0x2280〜+0x2560 */
        DWORD ev = rdw(g_base + A(0x9DB38C)), pi = rdw(g_base + A(0x9DAE84)), j, n;
        if (ev && !IsBadReadPtr((void *)ev, 0x64 * 0xDC)) for (n = 0; n < 0x64; n++) {
            fprintf(f, "EV\t%lu\t", n);
            for (j = 0; j < 0xDC; j++) fprintf(f, "%02X", *(volatile BYTE *)(ev + n * 0xDC + j));
            fprintf(f, "\r\n");
        }
        if (pi && !IsBadReadPtr((void *)(pi + 0x2280), 0x2E0)) {
            fprintf(f, "PI\t2280\t");
            for (j = 0; j < 0x2E0; j++) fprintf(f, "%02X", *(volatile BYTE *)(pi + 0x2280 + j));
            fprintf(f, "\r\n");
        }
    }
    fclose(f);
    pdCnt++;
}

/* (215) [Debug] DumpText=1: ゲームの文(+59C980、文の物 [9D0D30]、組 0)の 番号 0〜0xFFFF を DW8E_Text.txt に(秘計・生き様などの名前を探すため)。
   場面が 2 以上(タイトルの後)になったら 1 回だけ */
extern const char *__cdecl text_get(DWORD fn, DWORD obj, DWORD grp, DWORD id);
static DWORD dtDone, dtCnt;
static void dt_tick(void)
{
    DWORD sc = rdw(g_base + A(0xA1F580) + 0x2C), obj = g_base + A(0x9D0D30), fn = g_base + A(0x59C980), miss = g_base + A(0x846292), id;
    char path[MAX_PATH];
    FILE *f;
    int cp = mod_lang() == 0 ? 932 : mod_lang() == 2 ? 950 : 1252;
    if (!dtOn || dtDone || sc < 2 || sc > 9 || IsBadReadPtr((void *)obj, 8) || !rdw(obj + 4)) return;
    dtDone = 1;
    snprintf(path, sizeof(path), "%s\\DW8E_Text.txt", g_dir);
    f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "\xEF\xBB\xBF# DW8E text group 0, lang=%d\r\n", mod_lang());
    for (id = 0; id < 0x10000; id++) {
        const char *t = text_get(fn, obj, 0, id);
        char u[1024];
        WCHAR w[512];
        int wl, k;
        if (!t || (DWORD)t == miss || IsBadReadPtr(t, 1) || !*t) continue;
        wl = MultiByteToWideChar(cp, 0, t, -1, w, 511);
        if (wl <= 0) continue;
        w[511] = 0;
        WideCharToMultiByte(CP_UTF8, 0, w, -1, u, sizeof(u), NULL, NULL);
        for (k = 0; u[k]; k++) if (u[k] == '\r' || u[k] == '\n' || u[k] == '\t') u[k] = ' ';
        fprintf(f, "%lu\t%s\r\n", id, u);
        dtCnt++;
    }
    fclose(f);
    mod_log("[文の書き出し] DW8E_Text.txt に %lu 個", dtCnt);
}

/* (294) [Debug] DumpText=2: 文の物 [9D0D08]〜[9D0D50](8 バイト刻み 10 個、+4 = 表)と [9000A4] の表の物を 全部 DW8E_TextAll.txt に。
   表: +0xA(word)= 1 行の大きさ、+0xC = 行の始まり(表から)、+0x10〜 = 列の種類(0 文 4 / 1 4 / 2 2 / 3 1 / 4 4 / 5 2 / 6 1 / 7 小数 4)。
   文 = 表 + [+0xC] + 列の値(+59C980 / +5979D0)。行の数は 文の一番小さい場所 ÷ 1 行の大きさ(行の後ろに文が並ぶ)。
   TextSeen=1: +59C980 で取り出された(表, 列, 行)に印を付け、30 秒ごとに DW8E_TextSeen.txt に(使われていない文を探すため) */
#define TS_T 16
static DWORD tsObj[TS_T], tsRows[TS_T], tsCols[TS_T], tsN, tsDirty, tsLast, tsCnt; static BYTE *tsBits[TS_T]; static BYTE tsColT[TS_T][64], tsColO[TS_T][64];
static int ts_layout(DWORD blob, DWORD *rows, DWORD *cols, BYTE *ct, BYTE *co)
{
    static const BYTE sz[8] = {4, 4, 2, 1, 4, 2, 1, 4};
    DWORD rec, base, sum = 0, c = 0, r, minS = 0xFFFFFFFF;
    if (!blob || IsBadReadPtr((void *)blob, 0x60)) return 0;
    rec = *(volatile WORD *)(blob + 0xA); base = rdw(blob + 0xC);
    if (!rec || rec > 0x400 || base < 0x10 || base > 0x1000) return 0;
    while (sum < rec && c < 64 && 0x10 + c < base) { BYTE t = *(volatile BYTE *)(blob + 0x10 + c); if (t > 7) return 0; ct[c] = t; co[c] = (BYTE)sum; sum += sz[t]; c++; }
    if (sum != rec) return 0;
    for (r = 0; r < 400000 && (unsigned long long)r * rec < minS; r++) {
        DWORD k, rp = blob + base + r * rec;
        if (IsBadReadPtr((void *)rp, rec)) break;
        for (k = 0; k < c; k++) if (ct[k] == 0) { DWORD o = rdw(rp + co[k]); if (o && o < minS) minS = o; }
    }
    *rows = r; *cols = c;
    return 1;
}
static void ts_init(void)
{
    DWORD o0 = g_base + A(0x9D0D30) - 0x28, k;
    if (tsN) return;
    for (k = 0; k < 10; k++) tsObj[tsN++] = o0 + k * 8;
    if (g_ver == 0) for (k = 0; k < 6; k++) { DWORD o = rdw(g_base + A(0x9000A4) + k * 8); DWORD q; int dup = 0; if (!o) break; for (q = 0; q < tsN; q++) if (tsObj[q] == o) dup = 1; if (!dup && tsN < TS_T) tsObj[tsN++] = o; }
}
static void ts_mark(DWORD obj, DWORD grp, DWORD id)
{
    DWORD k;
    for (k = 0; k < tsN; k++) if (tsObj[k] == obj) break;
    if (k == tsN || !tsBits[k] || grp >= tsCols[k] || id >= tsRows[k]) return;
    {   DWORD b = id * tsCols[k] + grp;
        if (!(tsBits[k][b >> 3] & (1 << (b & 7)))) { tsBits[k][b >> 3] |= (BYTE)(1 << (b & 7)); tsDirty = 1; tsCnt++; } }
}
static void ts_u8(const char *t, char *u, int n, int cp)
{
    WCHAR w[1024]; int k;
    u[0] = 0;
    if (!t || IsBadReadPtr(t, 1)) return;
    if (MultiByteToWideChar(cp, 0, t, -1, w, 1023) <= 0) return;
    w[1023] = 0;
    WideCharToMultiByte(CP_UTF8, 0, w, -1, u, n, NULL, NULL);
    for (k = 0; u[k]; k++) if (u[k] == '\r' || u[k] == '\n' || u[k] == '\t') u[k] = ' ';
}
/* (295) [Debug] FindText=文(UTF-8、| で区切って 4 つまで): ゲームの記憶の中から その文(ゲームの文字コード)を 10 秒ごとに探し(見つかるまで)、
   見つけた場所・前後・その確保の先頭と、Launch.exe の中で その確保を指している場所(文の表の物の候補)を mod_log に */
static char ftStr[8][512]; static int ftLen[8], ftN, ftDone[8], ftTries, ftHits[8]; static DWORD ftAt[64]; static int ftAtN;
static void ft_config(void)
{
    char buf[1024], *p, *q; int cp = mod_lang() == 0 ? 932 : mod_lang() == 2 ? 950 : 1252;
    GetPrivateProfileStringA("Debug", "FindText", "", buf, sizeof(buf), g_ini);
    for (p = buf, ftN = 0; *p && ftN < 7; p = q) {
        WCHAR w[256]; char *e;
        q = strchr(p, '|'); e = q ? q : p + strlen(p); if (q) *q++ = 0; else q = e;
        if (!*p) continue;
        if (MultiByteToWideChar(CP_UTF8, 0, p, -1, w, 255) <= 0) continue;
        ftLen[ftN] = WideCharToMultiByte(cp, 0, w, -1, ftStr[ftN], 255, NULL, NULL) - 1;
        if (ftLen[ftN] > 3) ftN++; else continue;
        ftLen[ftN] = (int)wcslen(w) * 2; memcpy(ftStr[ftN], w, ftLen[ftN]); ftN++;   /* UTF-16 でも探す(番号は 2 つずつ: 偶数 = ゲームの文字コード、奇数 = UTF-16) */
    }
}
/* (297) 見つけた文を含む 文の表を探して DW8E_TextBattle.txt に。文の始まり(前の 0 の次)から 16MB 前まで 4 バイトずつ戻り、
   表の頭(+0xA 1 行の大きさ、+0xC 行の始まり、+0x10〜 列の種類)らしく、どこかの行の文の列が その文を指している所を 表の始まりとする */
static DWORD ftTab[16]; static int ftTabN;
static DWORD ft_findTable(DWORD at)
{
    DWORD st = at, p, okPage = 0;
    while (st > at - 4096 && !IsBadReadPtr((void *)(st - 1), 1) && *(BYTE *)(st - 1)) st--;
    for (p = st & ~3u; p > st - 0x1000000 && p > 0x10000; p -= 4) {
        WORD rec; DWORD base, rows, cols, r, k; BYTE ct[64], co[64];
        if ((p & ~0xFFFu) != okPage) { if (IsBadReadPtr((void *)(p & ~0xFFFu), 0x1000) || IsBadReadPtr((void *)((p & ~0xFFFu) + 0x1000), 0x40)) return 0; okPage = p & ~0xFFFu; }
        rec = *(WORD *)(p + 0xA); base = *(DWORD *)(p + 0xC);
        if (rec < 4 || rec > 0x400 || base < 0x11 || base > 0x1000 || p + base >= st) continue;
        if (*(BYTE *)(p + 0x10) > 7) continue;
        if (!ts_layout(p, &rows, &cols, ct, co) || rows < 2) continue;
        for (r = 0; r < rows; r++) for (k = 0; k < cols; k++)
            if (ct[k] == 0 && rdw(p + base + r * rec + co[k]) == st - (p + base)) { mod_log("[文を探す] (297) 文 %08lX は 表 %08lX(行 %lu / %lu、列 %lu、1 行 %u バイト)の 行 %lu 列 %lu", st, p, r, rows, cols, rec, r, k); return p; }
    }
    return 0;
}
static void ft_tables(void)
{
    int i, j, cp = mod_lang() == 0 ? 932 : mod_lang() == 2 ? 950 : 1252;
    char path[MAX_PATH]; FILE *f;
    for (i = 0; i < ftAtN; i++) {
        DWORD t = ft_findTable(ftAt[i]);
        if (!t) {   /* 表の頭が見つからない時: 文の始まりの番地をそのまま持っている所を 記憶から探す */
            DWORD st = ftAt[i], a2 = 0x10000, n = 0; MEMORY_BASIC_INFORMATION m2; static DWORD cb2[0x4000];
            while (st > ftAt[i] - 4096 && !IsBadReadPtr((void *)(st - 1), 1) && *(BYTE *)(st - 1)) st--;
            mod_log("[文を探す] (297) %08lX(文の始まり %08lX)の文の表は 見つかりませんでした。この番地を持つ所:", ftAt[i], st);
            while (a2 < 0x7FFE0000 && n < 8 && VirtualQuery((void *)a2, &m2, sizeof(m2))) {
                DWORD rb = (DWORD)m2.BaseAddress, rs = (DWORD)m2.RegionSize, off;
                if (m2.State == MEM_COMMIT && (m2.Protect & (PAGE_READWRITE | PAGE_READONLY | PAGE_WRITECOPY)) && !(m2.Protect & PAGE_GUARD))
                    for (off = 0; off < rs && n < 8; off += sizeof(cb2)) {
                        SIZE_T got = 0; DWORD q;
                        if (!ReadProcessMemory(GetCurrentProcess(), (void *)(rb + off), cb2, rs - off < sizeof(cb2) ? rs - off : sizeof(cb2), &got)) continue;
                        for (q = 0; q < got / 4 && n < 8; q++) if (cb2[q] == st) { mod_log("[文を探す]   %08lX(確保 %08lX)", rb + off + q * 4, (DWORD)m2.AllocationBase); n++; }
                    }
                a2 = rb + rs;
            }
            continue;
        }
        for (j = 0; j < ftTabN; j++) if (ftTab[j] == t) break;
        if (j == ftTabN && ftTabN < 16) ftTab[ftTabN++] = t;
    }
    ftAtN = 0;
    if (!ftTabN) return;
    snprintf(path, sizeof(path), "%s\\DW8E_TextBattle.txt", g_dir);
    if (!(f = fopen(path, "wb"))) return;
    fprintf(f, "\xEF\xBB\xBF# 見つけた文を含む表(戦闘の会話など)。行の形: 表 \t 行 \t 列ごとの値([列]文 / #数)。\\e = 色などの印\r\n");
    for (j = 0; j < ftTabN; j++) {
        DWORD b = ftTab[j], rows, cols, r, c, base, rec; BYTE ct[64], co[64]; DWORD g, gn = 0;
        if (!ts_layout(b, &rows, &cols, ct, co)) continue;
        base = rdw(b + 0xC); rec = *(WORD *)(b + 0xA);
        fprintf(f, "## 表 %d(場所 %08lX)行 %lu、列 %lu、1 行 %lu バイト、列の種類:", j, b, rows, cols, rec);
        for (c = 0; c < cols; c++) fprintf(f, " %u", ct[c]);
        for (g = g_base + 0x1000; g + 4 <= g_base + g_imageSize && gn < 8; g += 4) {   /* Launch.exe の中で 表を指す所 */
            if (IsBadReadPtr((void *)g, 4)) { g = (g | 0xFFF) - 3; continue; }
            if (*(DWORD *)g == b) { fprintf(f, " / 指す所 +%06lX", g - g_base); gn++; }
        }
        fprintf(f, "\r\n");
        for (r = 0; r < rows; r++) {
            DWORD rp = b + base + r * rec; char line[8192], u[2048]; int ln = 0, any = 0;
            ln += snprintf(line, sizeof(line), "%d\t%lu", j, r);
            for (c = 0; c < cols && ln < (int)sizeof(line) - 64; c++) {
                DWORD v = rdw(rp + co[c]); BYTE ty = ct[c];
                if (ty == 0) {
                    char raw[1024]; const char *src = v ? (const char *)(b + base + v) : NULL; int q = 0, w = 0;
                    if (src && !IsBadReadPtr(src, 1)) for (; src[q] && w < 1000; q++) { if (src[q] == 0x1B) { raw[w++] = '\\'; raw[w++] = 'e'; } else raw[w++] = src[q]; }
                    raw[w] = 0;
                    ts_u8(raw, u, sizeof(u), cp); if (u[0]) any = 1;
                    ln += snprintf(line + ln, sizeof(line) - ln, "\t[%lu]%s", c, u);
                } else if (ty == 7) ln += snprintf(line + ln, sizeof(line) - ln, "\t#%g", (double)*(float *)(rp + co[c]));
                else { long x = ty == 2 ? *(short *)(rp + co[c]) : ty == 5 ? *(WORD *)(rp + co[c]) : ty == 3 ? *(signed char *)(rp + co[c]) : ty == 6 ? *(BYTE *)(rp + co[c]) : (long)v; ln += snprintf(line + ln, sizeof(line) - ln, "\t#%ld", x); }
            }
            if (any) fprintf(f, "%s\r\n", line);
        }
    }
    fclose(f);
    mod_log("[文を探す] (297) DW8E_TextBattle.txt に 表 %d 個", ftTabN);
}
static void ft_tick(void)
{
    static DWORD last; static int inited;
    DWORD now = GetTickCount(), a = 0x10000; int k, left = 0;
    MEMORY_BASIC_INFORMATION mb;
    if (!inited) { inited = 1; ft_config(); if (ftN) mod_log("[文を探す] (295) %d 個を探します", ftN); }
    for (k = 0; k < ftN; k++) if (!ftDone[k]) left = 1;
    if (!left || now - last < 10000 || ftTries >= 30 || !wx_in_battle()) return;   /* 戦闘中だけ 10 秒ごと 30 回まで */
    last = now; ftTries++;
    while (a < 0x7FFE0000 && VirtualQuery((void *)a, &mb, sizeof(mb))) {
        DWORD rb = (DWORD)mb.BaseAddress, rs = (DWORD)mb.RegionSize;
        if (mb.State == MEM_COMMIT && !(mb.Protect & (PAGE_GUARD | PAGE_NOACCESS)) && (mb.Protect & (PAGE_READWRITE | PAGE_READONLY | PAGE_WRITECOPY | PAGE_EXECUTE_READWRITE)) && rs < 0x20000000) {
            /* (296) 読み込み中に解放された所を読んで落ちたので、ReadProcessMemory で 64KB ずつ写してから探す(読めなければ飛ばす) */
            static BYTE cb[0x10000 + 512];
            DWORD off;
            for (off = 0; off < rs; off += 0x10000) {
                SIZE_T got = 0; DWORD n = rs - off > 0x10000 + 512 ? 0x10000 + 512 : rs - off, x;
                if (!ReadProcessMemory(GetCurrentProcess(), (void *)(rb + off), cb, n, &got) || got < 16) continue;
                for (k = 0; k < ftN; k++) {
                    if (ftDone[k] || ftHits[k] >= 6) continue;
                    for (x = 0; x + ftLen[k] <= got && x < 0x10000; x++) {
                        DWORD at = rb + off + x;
                        if (cb[x] != (BYTE)ftStr[k][0] || memcmp(cb + x, ftStr[k], ftLen[k])) continue;
                        if (at >= (DWORD)ftStr && at < (DWORD)ftStr + sizeof(ftStr)) continue;
                        if (at >= (DWORD)cb && at < (DWORD)cb + sizeof(cb)) continue;
                        {   char hx[64 * 3 + 1]; BYTE pre[64]; int j; DWORD ab = (DWORD)mb.AllocationBase, g, gn = 0; SIZE_T g2 = 0;
                            memset(pre, 0, sizeof(pre));
                            ReadProcessMemory(GetCurrentProcess(), (void *)(at - 64), pre, 64, &g2);
                            for (j = 0; j < 64; j++) sprintf(hx + j * 3, "%02X ", pre[j]);
                            mod_log("[文を探す] 「%d」を %08lX で見つけた(確保の先頭 %08lX、+%lX、守り %lX)。前の 64 バイト: %s", k, at, ab, at - ab, mb.Protect, hx);
                            memset(pre, 0, sizeof(pre)); ReadProcessMemory(GetCurrentProcess(), (void *)ab, pre, 32, &g2);
                            for (j = 0; j < 32; j++) sprintf(hx + j * 3, "%02X ", pre[j]);
                            mod_log("[文を探す]   確保の先頭の 32 バイト: %s", hx);
                            for (g = g_base + 0x1000; g + 4 <= g_base + g_imageSize && gn < 12; g += 4) {   /* Launch.exe の中で この確保を指す所 */
                                DWORD v;
                                if (IsBadReadPtr((void *)g, 4)) { g = (g | 0xFFF) - 3; continue; }
                                v = *(DWORD *)g;
                                if (v >= ab && v <= at) { mod_log("[文を探す]   +%06lX = %08lX(文まで +%lX)", g - g_base, v, at - v); gn++; }
                            }
                        }
                        if (ftAtN < 64) ftAt[ftAtN++] = at;
                        if (++ftHits[k] >= 6) break;
                    }
                }
            }
        }
        a = rb + rs;
    }
    for (k = 0; k < ftN; k++) if (ftHits[k]) ftDone[k] = 1;   /* 1 回 全部を見て 見つかった文は終わり */
    ft_tables();
}
static void ts_tick(void)
{
    DWORD sc = rdw(g_base + A(0xA1F580) + 0x2C), k, r, c, now = GetTickCount();
    int cp = mod_lang() == 0 ? 932 : mod_lang() == 2 ? 950 : 1252;
    static DWORD dumpedN, lastChk; DWORD readable = 0;
    char path[MAX_PATH], u[2048];
    FILE *f;
    if ((dtOn != 2 && !tsOn) || sc < 2 || sc > 9) return;
    if (now - lastChk < 5000) return;   /* 5 秒ごと */
    lastChk = now;
    ts_init();
    for (k = 0; k < tsN; k++) if (!tsRows[k]) {   /* 表の形(読み込まれた後) */
        DWORD blob = rdw(tsObj[k] + 4);
        if (blob && ts_layout(blob, &tsRows[k], &tsCols[k], tsColT[k], tsColO[k]) && tsOn && !tsBits[k])
            tsBits[k] = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (tsRows[k] * tsCols[k] + 7) / 8 + 1);
    }
    for (k = 0; k < tsN; k++) if (tsRows[k]) readable++;
    if (dtOn == 2 && readable > dumpedN) {   /* 読める表が増えたら 書き直す(画面によって読み込まれる表がある) */
        dumpedN = readable;
        snprintf(path, sizeof(path), "%s\\DW8E_TextAll.txt", g_dir);
        if ((f = fopen(path, "wb")) != NULL) {
            fprintf(f, "\xEF\xBB\xBF# DW8E 全部の文の表 lang=%d。行の形: 表 \t 行 \t 列ごとの値([列]文 / #数)\r\n", mod_lang());
            for (k = 0; k < tsN; k++) {
                DWORD blob = rdw(tsObj[k] + 4), base, rec;
                fprintf(f, "## 表 %lu(文の物 +%06lX)行 %lu、列 %lu", k, tsObj[k] - g_base, tsRows[k], tsCols[k]);
                if (!blob || !tsRows[k]) { fprintf(f, " (読めない)\r\n"); continue; }
                fprintf(f, "、列の種類:"); for (c = 0; c < tsCols[k]; c++) fprintf(f, " %u", tsColT[k][c]); fprintf(f, "\r\n");
                base = rdw(blob + 0xC); rec = *(volatile WORD *)(blob + 0xA);
                for (r = 0; r < tsRows[k]; r++) {
                    DWORD rp = blob + base + r * rec; int any = 0;
                    char line[8192]; int ln = 0;
                    ln += snprintf(line + ln, sizeof(line) - ln, "%lu\t%lu", k, r);
                    for (c = 0; c < tsCols[k] && ln < (int)sizeof(line) - 64; c++) {
                        DWORD v = rdw(rp + tsColO[k][c]); BYTE t = tsColT[k][c];
                        if (t == 0) { const char *str = v ? (const char *)(blob + base + v) : NULL; ts_u8(str, u, sizeof(u), cp); if (u[0]) any = 1; ln += snprintf(line + ln, sizeof(line) - ln, "\t[%lu]%s", c, u); }
                        else if (t == 7) ln += snprintf(line + ln, sizeof(line) - ln, "\t#%g", (double)*(volatile float *)(rp + tsColO[k][c]));
                        else { long x = t == 2 ? *(volatile short *)(rp + tsColO[k][c]) : t == 5 ? *(volatile WORD *)(rp + tsColO[k][c]) : t == 3 ? *(volatile signed char *)(rp + tsColO[k][c]) : t == 6 ? *(volatile BYTE *)(rp + tsColO[k][c]) : (long)v; ln += snprintf(line + ln, sizeof(line) - ln, "\t#%ld", x); }
                    }
                    if (any) fprintf(f, "%s\r\n", line);
                }
            }
            fclose(f);
            mod_log("[文の書き出し] (294) DW8E_TextAll.txt に 表 %lu 個(読めた %lu 個)", tsN, readable);
        }
    }
    if (tsOn && tsDirty && now - tsLast > 30000) {
        tsDirty = 0; tsLast = now;
        snprintf(path, sizeof(path), "%s\\DW8E_TextSeen.txt", g_dir);
        if ((f = fopen(path, "wb")) != NULL) {
            fprintf(f, "\xEF\xBB\xBF# 使われた文(+59C980 で取り出された)%lu 個。表 \t 行 \t 列 \t 文\r\n", tsCnt);
            for (k = 0; k < tsN; k++) {
                DWORD blob = rdw(tsObj[k] + 4), base;
                if (!tsBits[k] || !blob) continue;
                base = rdw(blob + 0xC);
                for (r = 0; r < tsRows[k]; r++) for (c = 0; c < tsCols[k]; c++) {
                    DWORD b = r * tsCols[k] + c, v;
                    if (!(tsBits[k][b >> 3] & (1 << (b & 7)))) continue;
                    v = rdw(blob + base + r * *(volatile WORD *)(blob + 0xA) + tsColO[k][c]);
                    ts_u8(tsColT[k][c] == 0 && v ? (const char *)(blob + base + v) : NULL, u, sizeof(u), cp);
                    fprintf(f, "%lu\t%lu\t%lu\t%s\r\n", k, r, c, u);
                }
            }
            fclose(f);
        }
    }
}
/* (217) 争覇の戦場の置き換え: 戦闘の準備の 2 か所(+517DF0 / +51A3D6、戦いの情報 = [9DAE94] の物)で、場面が争覇(3)、
   戦場の番号 +0x612 が 地域 +0x63E と同じ(普通の地域の戦場)で、その地域に StageMap があれば 置き換える */
static DWORD cqCnt, cqLast[4];
static short cqList[24][16]; static int cqListN[24], cqPickV[24];   /* (360) 「地域:番号|番号|…@%」= 置き換える時は その中からランダム。150〜169 は 仮の枠(virt_pick) */
int __cdecl virt_pick(DWORD st);
extern DWORD virtStage;
void __cdecl cq_stage(DWORD info)
{
    DWORD sc = rdw(g_base + A(0xA1F580) + 0x2C);
    int reg, st, to;
    if (!cqMapN || !info || sc != 3 || IsBadWritePtr((void *)(info + 0x612), 2)) return;
    reg = *(volatile BYTE *)(info + 0x63E); st = *(volatile short *)(info + 0x612);
    cqLast[0] = (DWORD)reg; cqLast[1] = (DWORD)st; cqLast[2] = *(volatile BYTE *)(info + 0x640);
    if (st == (short)stgFrom && virtStage) return;   /* (360) もう 仮の枠にした(2 回目の呼び出し) */
    if (virtStage) virt_pick((DWORD)(st >= 0 ? st : 0));   /* (360) 前の戦いの仮の枠を終わらせる */
    if (reg < 0 || reg >= 24 || st != reg || cqMap[reg] < 0) return;
    if (cqPct[reg] < 100) {   /* (284) 「地域:番号@%」= この確率で置き換える。同じ月・同じ地域・同じ種類の戦いでは 1 回だけ決める(準備と読み込みの 2 か所から呼ばれる) */
        DWORD d = rdw(g_base + A(0x9DAE90)), key = ((d && !IsBadReadPtr((void *)(d + 0xF1A), 2)) ? *(volatile WORD *)(d + 0xF1A) : 0) * 256u + cqLast[2] + 1;
        if (cqKey[reg] != key) { cqKey[reg] = key; cqDec[reg] = (DWORD)(mod_rand() % 100) < (DWORD)cqPct[reg]; cqRoll[reg][cqDec[reg] ? 1 : 0]++;
            cqPickV[reg] = cqListN[reg] > 1 ? cqList[reg][mod_rand() % cqListN[reg]] : cqMap[reg];
            mod_log("[争覇の戦場] 地域 %d: %d %% で 戦場 %d に → %s", reg, cqPct[reg], cqPickV[reg], cqDec[reg] ? "置き換える" : "元のまま"); }
        if (!cqDec[reg]) return;
        to = cqPickV[reg];
    } else {
        DWORD d = rdw(g_base + A(0x9DAE90)), key = ((d && !IsBadReadPtr((void *)(d + 0xF1A), 2)) ? *(volatile WORD *)(d + 0xF1A) : 0) * 256u + cqLast[2] + 1;
        if (cqKey[reg] != key) { cqKey[reg] = key; cqPickV[reg] = cqListN[reg] > 1 ? cqList[reg][mod_rand() % cqListN[reg]] : cqMap[reg]; }
        to = cqPickV[reg];
    }
    {   int w = virt_pick((DWORD)to);   /* 150〜169 = 仮の枠 143 で そのマップのファイルを読む */
        *(volatile short *)(info + 0x612) = (short)w; }
    cqCnt++;
    mod_log("[争覇の戦場] 地域 %d の戦場 %d → %d(種類 %lu)%s", reg, st, to, cqLast[2], virtStage ? "(仮の枠)" : "");
}
/* (217) [Debug] BaseProbe=1: 争覇の決まった値の表 [9D0D5C] / [9D0D60](4 バイトずつ 0x800)と、戦場の拠点の記録([9C39E0]+0xDC5BC + i×0x2E8、48 個)を
   DW8E_BaseProbe.txt に(場面が変わった時と 戦場に入って 5 秒後)。拠点強化の コスト・効果、拠点の種類・Lv の場所を探す */
static DWORD bpLastScene = 0xFFFFFFFF, bpBattleT, bpDone;
static void bp_dump(const char *why)
{
    char path[MAX_PATH];
    FILE *f;
    DWORD t0 = rdw(g_base + A(0x9D0D5C)), t1 = rdw(g_base + A(0x9D0D5C) + 4), b0 = rdw(g_base + A(0x9C39E0)), k, i;
    snprintf(path, sizeof(path), "%s\\DW8E_BaseProbe.txt", g_dir);
    f = fopen(path, "ab");
    if (!f) return;
    fprintf(f, "==== %s 場面 %lu ====\r\n", why, rdw(g_base + A(0xA1F580) + 0x2C));
    for (i = 0; i < 2; i++) {
        DWORD t = i ? t1 : t0;
        fprintf(f, "[表 %s] %08lX\r\n", i ? "9D0D60" : "9D0D5C", t);
        if (!t) continue;
        for (k = 0; k < 0x800; k += 4) {
            if (IsBadReadPtr((void *)(t + k), 4)) break;
            fprintf(f, "%s+%03lX=%ld", (k % 32) ? " " : "\r\n", k, (long)rdw(t + k));
        }
        fprintf(f, "\r\n");
    }
    if (b0 && !IsBadReadPtr((void *)(b0 + 0xDC5BC), 48 * 0x2E8)) {
        for (i = 0; i < 48; i++) {
            DWORD r = b0 + 0xDC5BC + i * 0x2E8;
            fprintf(f, "[拠点 %2lu]", i);
            for (k = 0; k < 0x2E8; k++) fprintf(f, "%s%02X", (k % 32) ? "" : " ", *(BYTE *)(r + k));
            fprintf(f, "\r\n");
        }
    }
    fclose(f);
}
/* (221) BaseProbe=2: 戦場で拠点の持ち主が変わるたびに、拠点の 持ち主・種類・Lv と 軍の記録([9C39E0]+0x58、0x5D0 バイト)、
   プレイヤーの表の行([9C39E4]、0x280 バイト)を書く(攻撃・防御・補給拠点の効果の値を探す) */
static DWORD bp2Sig, bp2N;
static void bp_hex(FILE *f, const char *nm, DWORD a, DWORD n)
{
    DWORD k;
    fprintf(f, "[%s]", nm);
    if (!a || IsBadReadPtr((void *)a, n)) { fprintf(f, " 読めない\r\n"); return; }
    for (k = 0; k < n; k += 4) fprintf(f, "%s%03lX=%ld", (k % 64) ? " " : "\r\n +", k, (long)rdw(a + k));
    fprintf(f, "\r\n");
}
static void bp2_tick(void)
{
    DWORD b0 = rdw(g_base + A(0x9C39E0)), pt = rdw(g_base + A(0x9C39E4)), sig = 1, i;
    char path[MAX_PATH], line[400], *o = line;
    FILE *f;
    if (!b0 || !pt || rdw(pt + 0x110) >= 150 || IsBadReadPtr((void *)(b0 + 0xDC5BC), 20 * 0x2E8)) { bp2Sig = 0; return; }
    for (i = 0; i < 20; i++) { DWORD r = b0 + 0xDC5BC + i * 0x2E8; if (rdw(r + 0x14) != i) break; sig = sig * 31 + rdw(r + 0x1E0) + 7; }
    if (sig == bp2Sig || bp2N >= 60) return;
    bp2Sig = sig; bp2N++;
    snprintf(path, sizeof(path), "%s\\DW8E_BaseProbe.txt", g_dir);
    if (!(f = fopen(path, "ab"))) return;
    for (i = 0; i < 20; i++) {
        DWORD r = b0 + 0xDC5BC + i * 0x2E8;
        if (rdw(r + 0x14) != i) break;
        o += wsprintfA(o, " %lu:%ld/%lu/%lu", i, (long)rdw(r + 0x1E0), rdw(r + 0x1AC), rdw(r + 0x1B0) + 1);
    }
    fprintf(f, "==== 持ち主が変わった %lu 回目 %lu ミリ秒(番号:持ち主/種類/Lv)%s\r\n", bp2N, GetTickCount(), line);
    bp_hex(f, "軍の記録", b0 + 0x58, 0x5D0);
    bp_hex(f, "プレイヤーの表", pt, 0x280);
    fclose(f);
}
static void bp_tick(void)
{
    DWORD sc, pt;
    if (bpOn == 2) { bp2_tick(); return; }
    if (!bpOn) return;
    sc = rdw(g_base + A(0xA1F580) + 0x2C);
    if (sc != bpLastScene) { bpLastScene = sc; bp_dump("場面が変わった"); bpBattleT = 0; bpDone = 0; }
    pt = rdw(g_base + A(0x9C39E4));
    if (pt && rdw(pt + 0x110) < 150) {
        if (!bpBattleT) bpBattleT = GetTickCount();
        else if (!bpDone && GetTickCount() - bpBattleT > 5000) { bpDone = 1; bp_dump("戦場に入って 5 秒"); }
    } else { bpBattleT = 0; bpDone = 0; }
}

/* (218) [Base] 拠点の種類・Lv。拠点の記録 [9C39E0]+0xDC5BC+番号×0x2E8(準備の画面の 戦場情報 もこの記録を読む、+430DA0):
   +0x1AC = 種類(0 本陣 / 1 副本陣 / 2 通常 / 3 補給 / 4 攻撃 / 5 防御、文 22734+種類)、+0x1B0 = Lv−1、+0x1E0 = 持ち主(0 = プレイヤーの軍)、
   +0xBC = 耐久力の素の値 / +0xC0 = その最大(+0xB8 はこれと中の武将から毎秒計算)。観測: Lv1 80 / Lv2 120 / Lv4 200(本陣 Lv1 200 / Lv3 400)。
   ① RandomAlly / RandomEnemy %: 最初の 通常拠点 を 補給・攻撃・防御(RandomWeight の重み)の Lv(RandomLevelAlly / Enemy)に置き換える。
      記録が出来て 0.1 秒変わらなくなった時に 1 回。ゲームが元に戻したら もう一度書く(プレイヤーの拠点強化は そのまま)。
   ② DurabilityLv=Lv1,Lv2,Lv3,Lv4 / DurabilityCamp(本陣・副本陣)倍率: 戦場に入った時に +0xBC / +0xC0 に掛ける(1 回)。 */
static int bsPct[2], bsLv[2][2] = {{1, 4}, {1, 4}}, bsW[3] = {1, 1, 1}, bsCampLv[2][2][2]; static DWORD bsGarrCnt[2];   /* (231) [本陣 0 / 副本陣 1][味方 / 敵][下 / 上](0 = そのまま) */
static double bsDurLv[4] = {1, 1, 1, 1}, bsDurCamp = 1.0, bsDurCampLv[4] = {1, 1, 1, 1};
static int bsOn, bsDurOn;
static DWORD bsBase, bsSig, bsSigT, bsApplied, bsRnd, bsCnt[3], bsDurDone, bsDurCnt, bsReapply;
static signed char bsOrigT[20], bsOrigL[20], bsNewT[20], bsNewL[20];
static char bsLastTxt[160];
static DWORD bs_rand(void)
{
    if (!bsRnd) { LARGE_INTEGER q; QueryPerformanceCounter(&q); bsRnd = q.LowPart ^ GetTickCount() ^ 0x9E3779B9u; if (!bsRnd) bsRnd = 1; }
    bsRnd ^= bsRnd << 13; bsRnd ^= bsRnd >> 17; bsRnd ^= bsRnd << 5;
    return bsRnd;
}
static int bs_count(DWORD base0)
{
    int i;
    if (IsBadReadPtr((void *)(base0 + 0xDC5BC), 20 * 0x2E8)) return 0;
    for (i = 0; i < 20; i++) {
        DWORD r = base0 + 0xDC5BC + i * 0x2E8;
        float x = *(volatile float *)r, one = *(volatile float *)(r + 0x0C);
        if (rdw(r + 0x14) != (DWORD)i || one != 1.0f || x > 1.0e6f || x < -1.0e6f) break;
        if (rdw(r + 0x1AC) > 5 || rdw(r + 0x1B0) > 3) break;
    }
    return i;
}
static const float bsGameDur[4] = {80.0f, 120.0f, 160.0f, 200.0f};
static void bs_setLv(DWORD r, int t, int lv)
{
    int ol = (int)rdw(r + 0x1B0), k;
    *(volatile DWORD *)(r + 0x1AC) = (DWORD)t;
    *(volatile DWORD *)(r + 0x1B0) = (DWORD)lv;
    if (ol >= 0 && ol <= 3 && ol != lv)
        for (k = 0; k < 2; k++) {
            volatile int *p = (volatile int *)(r + 0xBC + k * 4);
            if (*p > 0 && *p < 100000) *p = (int)(*p * bsGameDur[lv] / bsGameDur[ol] + 0.5f);
        }
}
/* (219) [BaseUpgrade] 拠点強化のコスト。+47B0D0(edi = 拠点の記録、引数 0 = レベルアップ / 1〜3 = 補給・攻撃・防御へ改築)が
   コストの表 T = [9C3A0C]+0x10E4(種類ごとに 9 個の DWORD)を読む: レベルアップ = T[種類×9 + 新しい Lv−1](+6F7A30)、
   改築 = T[種類×9 + 4 + 今の Lv−1](+6F79E0)。0xFFFF = できない。フリーモードは ÷20(+6F7A12)で 特典ポイント、争覇は 物資。
   場面 3(争覇)/ 4(フリー)に合わせて 表を書き換える(フリーは 値×20 を書く)。 */
static int buLv[2][3], buRe[2][4];
static double buMul[2] = {1.0, 1.0};
static int buOn;
static DWORD buT, buOrig[54], buCalls[2][2], buLast[6];
extern BYTE hk_buLv[], hk_buRe[]; extern DWORD R_buLv, R_buRe;
/* (220) +6F7A30(kind 0 = レベルアップ)/ +6F79E0(kind 1 = 改築)の代わり。eax = 種類、ecx = Lv の番号、table = [9C3A0C]+0x10E4。
   ゲームと同じに表を引き(0xFFFF = できない → -1)、フリーモード([BAAFE8] の word が 2)は ÷20。そこへ設定の値・倍率 */
int __cdecl bu_cost(int kind, int type, int lv, DWORD table)
{
    DWORD v;
    int fm, c;
    if ((unsigned)type > 5 || (unsigned)lv > 3 || !table || IsBadReadPtr((void *)table, 54 * 4)) return -1;
    v = *(volatile DWORD *)(table + (type * 9 + lv + (kind ? 4 : 0)) * 4);
    if (v == 0xFFFF) return -1;
    fm = (*(volatile short *)(g_base + A(0xBAAFE8)) == 2) ? 1 : 0;
    if (fm) v /= 20;
    buCalls[fm][kind]++;
    c = kind ? buRe[fm][lv] : (lv >= 1 ? buLv[fm][lv - 1] : -1);
    if (v) {   /* 0 = ゲームが強化しない(+47B169)。元が 0 の所はそのまま */
        if (c >= 0) v = (DWORD)c;
        else if (buMul[fm] != 1.0) v = (DWORD)(v * buMul[fm] + 0.5);
        if (!v) v = 1;
    }
    buLast[0] = kind; buLast[1] = type; buLast[2] = lv; buLast[3] = fm; buLast[4] = v;
    return (int)v;
}
/* コストの表を見て(書き換えない)ログに出す。表は準備の画面で作られるので、0 でなくなった時に 1 回 */
static void bu_tick(void)
{
    DWORD t, T, k, nz = 0;
    t = rdw(g_base + A(0x9C3A0C));
    if (!t) return;
    T = t + 0x10E4;
    if (IsBadReadPtr((void *)T, 54 * 4)) return;
    for (k = 0; k < 54; k++) if (rdw(T + k * 4)) nz++;
    if (!nz) return;
    if (T != buT || memcmp(buOrig, (void *)T, sizeof(buOrig))) {
        char s[400], *o = s;
        int i;
        buT = T;
        memcpy(buOrig, (void *)T, sizeof(buOrig));
        for (i = 0; i < 6; i++) {
            o += wsprintfA(o, " [%d]", i);
            for (k = 0; k < 9; k++) o += wsprintfA(o, "%s%lu", k ? "," : "", buOrig[i * 9 + k]);
        }
        mod_log("[拠点強化] コストの表 %08lX(種類ごと: 0 / Lv2〜4 / 改築 Lv1〜4 / ?):%s", T, s);
    }
}
static DWORD bsStable, bsEndFull, bsNeedNew, bsWas;

/* (281) [Base] MainCampMove=戦場:味方の拠点[/敵の拠点],…: 準備の画面で 拠点の記録ができた時に 本陣を別の拠点へ移す。
   本陣 = 拠点の記録 +0x1A8 == 1・+0x1AC == 0、軍の記録([9C39E0]+0x58+軍×0x2E8)+0x78 = その軍の本陣の番号。
   移す先と元の本陣で +0x1A8 / +0x1AC / +0x1B0 / +0xB8 / +0xBC / +0xC0 を入れ替え、軍の +0x78 を移す先に。
   戦場の番号 = 戦いの情報 [9DAE94]+0x612。[Base] BaseList=1 で 拠点の一覧(番号・持ち主・種類・位置・つながり)を DW8E_Bases.txt に足す */
static int mcmN, mcmSt[16], mcmIdx[16][2], mcmBy[16], blOn;   /* (283) mcmBy = 1: 「拠点 a>b」= a にある本陣を(どちらの軍でも)b へ */
static DWORD mcmDone[2], mcmBase, mcmReap, blLastSig;
static void bs_swapCamp(DWORD base0, int a, int b)
{
    static const int off[] = {0x1A8, 0x1AC, 0x1B0, 0xB8, 0xBC, 0xC0};
    int k;
    DWORD ra = base0 + 0xDC5BC + a * 0x2E8, rb = base0 + 0xDC5BC + b * 0x2E8;
    for (k = 0; k < 6; k++) { DWORD t = rdw(ra + off[k]); *(volatile DWORD *)(ra + off[k]) = rdw(rb + off[k]); *(volatile DWORD *)(rb + off[k]) = t; }
}
static void bs_campMove(DWORD base0, int n, int check)
{
    DWORD bt = rdw(g_base + A(0x9DAE94));
    int st, j, sd;
    if (!mcmN || !bt || IsBadReadPtr((void *)(bt + 0x612), 2)) return;
    st = *(volatile short *)(bt + 0x612);
    for (j = 0; j < mcmN; j++) if (mcmSt[j] == st && !mcmBy[j]) break;   /* (283) 「a>b」は 配る前(mcm_pre)だけ */
    if (j >= mcmN) return;
    for (sd = 0; sd < 2; sd++) {
        int k = mcmIdx[j][sd], old;
        DWORD ar = base0 + 0x58 + sd * 0x2E8, rk;
        if (k < 0 || k >= n) continue;
        old = (int)rdw(ar + 0x78);
        if (old == k) continue;
        if (old < 0 || old >= n) { if (!check) mod_log("[本陣を移す] 戦場 %d の%s: 今の本陣の番号 %d が おかしいので 移しません", st, sd ? "敵" : "味方", old); continue; }
        rk = base0 + 0xDC5BC + k * 0x2E8;
        if ((int)rdw(rk + 0x1E0) != sd) { if (!check) mod_log("[本陣を移す] 戦場 %d: 拠点 %d は%sの拠点ではありません(持ち主 %d)。移しません", st, k, sd ? "敵" : "味方", (int)rdw(rk + 0x1E0)); continue; }
        bs_swapCamp(base0, old, k);
        *(volatile DWORD *)(ar + 0x78) = (DWORD)k;
        if (check) mcmReap++; else { mcmDone[sd]++; mod_log("[本陣を移す] 戦場 %d の%sの本陣を 拠点 %d → %d に移しました", st, sd ? "敵" : "味方", old, k); }
    }
    mcmBase = base0;
}
static void bs_list(DWORD base0, int n)
{
    DWORD bt = rdw(g_base + A(0x9DAE94)), sig = 2166136261u;
    char path[MAX_PATH];
    FILE *f;
    int i, q, st = (bt && !IsBadReadPtr((void *)(bt + 0x612), 2)) ? *(volatile short *)(bt + 0x612) : -1;
    for (i = 0; i < n; i++) { DWORD r = base0 + 0xDC5BC + i * 0x2E8; sig = (sig ^ rdw(r)) * 16777619u; sig = (sig ^ rdw(r + 8)) * 16777619u; }
    if (sig == blLastSig) return;
    blLastSig = sig;
    snprintf(path, sizeof(path), "%s\\DW8E_Bases.txt", g_dir);
    f = fopen(path, "ab");
    if (!f) return;
    fprintf(f, "# 戦場 %d(拠点 %d 個)味方の本陣 %d / 敵の本陣 %d。番号 持ち主(0 味方 / 1 敵) 種類(0 本陣 1 副本陣 2 通常 3 補給 4 攻撃 5 防御) Lv 位置x 位置y 位置z つながり\r\n",
            st, n, (int)rdw(base0 + 0x58 + 0x78), (int)rdw(base0 + 0x58 + 0x2E8 + 0x78));
    for (i = 0; i < n; i++) {
        DWORD r = base0 + 0xDC5BC + i * 0x2E8;
        fprintf(f, "%d\t%d\t%d\t%d\t%.0f\t%.0f\t%.0f\t", st, i, (int)rdw(r + 0x1E0), (int)rdw(r + 0x1AC), *(volatile float *)r, *(volatile float *)(r + 4), *(volatile float *)(r + 8));
        for (q = 0; q < 8; q++) { DWORD o = rdw(r + 0x18 + q * 4); if (o < 20) fprintf(f, "%lu ", o); }
        fprintf(f, "\r\n");
    }
    fclose(f);
}

/* (282) 本陣は 拠点を配る関数 +736910 の前に移す。+736910(通常の戦い)は 本陣の印 +0x1A8 == 1 の拠点の持ち主 +0x1E0 を残して 本陣の番号を集め、
   それ以外の拠点を いったん持ち主 0 にしてから 兵力の比などで配る → 前に移せば 新しい本陣を中心に つながった拠点が配られる。
   (281) の準備の画面で移す方法は 配った後だったので、味方の拠点が離れてしまった。入口 6 バイト(sub esp,0xF5C)で mcm_pre() */
/* (310) [Conquest] CompanionLvFix=1: 裏切りなどで ゲームが「付いてくる武将」(顔ぶれ +0x18 = 3)として入れた人の Lv が プレイヤーより低ければ
   プレイヤーの Lv にする(Lv 1 のまま来ていた。+460700 で能力も Lv に合わせる) */
static int cpFixOn; static DWORD cpFixN;
static void cp_fix(void)
{
    DWORD bt = rdw(g_base + A(0x9DAE94)), recs = rdw(g_base + A(0x9C3B8C)), pi = rdw(g_base + A(0x9DAE84));
    int s, i, pl; BYTE plv;
    if (!cpFixOn || !bt || !recs || !pi || IsBadReadPtr((void *)bt, 0x500) || rdw(g_base + A(0xA1F580) + 0x2C) != 3) return;
    pl = *(volatile short *)(pi + 0x2298);
    if (pl < 0 || pl > 0x836) return;
    plv = *(volatile BYTE *)(recs + pl * 0xD4 + 0x63);
    if (plv > 0x62) return;
    for (s = 0; s < 2; s++) for (i = 0; i < 20; i++) {
        BYTE *e = (BYTE *)(bt + (s ? 0x268 : 0x1C) + i * 0x1C); WORD id = *(WORD *)e; BYTE lv;
        if (id > 0x836 || e[0x18] != 3) continue;
        lv = *(volatile BYTE *)(recs + id * 0xD4 + 0x63);
        if (lv >= plv) continue;
        lv_set(id, plv); cpFixN++;
        mod_log("[付いてくる武将] (310) %s %d: 武将 %u の Lv %u → %u(プレイヤーと同じ)", s ? "敵" : "味方", i, id, (unsigned)lv + 1, (unsigned)plv + 1);
    }
}
static DWORD mcmPre[2];
void __cdecl mcm_pre(void)
{
    DWORD base0 = rdw(g_base + A(0x9C39E0)), bt = rdw(g_base + A(0x9DAE94));
    int st, j, sd, i;
    rn_pre();   /* (288) */
    raid_pre();   /* (347) */
    cp_fix();   /* (310) */
    if (!mcmN || !base0 || !bt || IsBadReadPtr((void *)(bt + 0x612), 2) || IsBadReadPtr((void *)(base0 + 0xDC5BC), 20 * 0x2E8)) return;
    st = *(volatile short *)(bt + 0x612);
    for (j = 0; j < mcmN; j++) {
    if (mcmSt[j] != st) continue;
    if (mcmBy[j]) {   /* (283) 拠点 a の本陣を b へ */
        int a = mcmIdx[j][0], b = mcmIdx[j][1], own;
        DWORD ra, rb;
        if (a < 0 || a >= 20 || b < 0 || b >= 20 || a == b) continue;
        ra = base0 + 0xDC5BC + a * 0x2E8; rb = base0 + 0xDC5BC + b * 0x2E8;
        if (rdw(ra + 0x14) != (DWORD)a || rdw(rb + 0x14) != (DWORD)b) { mod_log("[本陣を移す] 戦場 %d: 拠点 %d / %d がありません", st, a, b); continue; }
        if (rdw(rb + 0x1A8) == 1) continue;   /* もう移した(もう一方の本陣の時も) */
        if (rdw(ra + 0x1A8) != 1) { mod_log("[本陣を移す] (283) 戦場 %d: 拠点 %d は本陣ではありません(配る前)", st, a); continue; }
        own = (int)rdw(ra + 0x1E0);
        bs_swapCamp(base0, a, b);
        *(volatile DWORD *)(rb + 0x1E0) = (DWORD)own;
        if (own == 0 || own == 1) *(volatile DWORD *)(base0 + 0x58 + own * 0x2E8 + 0x78) = (DWORD)b;
        mcmPre[own == 1]++;
        mod_log("[本陣を移す] (283) 拠点を配る前に 戦場 %d の本陣(%s)を 拠点 %d → %d に移しました", st, own == 0 ? "味方" : own == 1 ? "敵" : "?", a, b);
        continue;
    }
    for (sd = 0; sd < 2; sd++) {
        int k = mcmIdx[j][sd], old = -1;
        DWORD rk;
        if (k < 0 || k >= 20) continue;
        rk = base0 + 0xDC5BC + k * 0x2E8;
        if (rdw(rk + 0x14) != (DWORD)k) { mod_log("[本陣を移す] 戦場 %d: 拠点 %d がありません", st, k); continue; }
        for (i = 0; i < 20; i++) {
            DWORD r = base0 + 0xDC5BC + i * 0x2E8;
            if (rdw(r + 0x14) != (DWORD)i) break;
            if (rdw(r + 0x1A8) == 1 && rdw(r + 0x1E0) == (DWORD)sd) { old = i; break; }
        }
        if (old < 0 || old == k) continue;
        if (rdw(rk + 0x1A8) == 1) { mod_log("[本陣を移す] 戦場 %d: 拠点 %d は もう一方の本陣です。移しません", st, k); continue; }
        bs_swapCamp(base0, old, k);
        *(volatile DWORD *)(rk + 0x1E0) = (DWORD)sd;
        *(volatile DWORD *)(base0 + 0x58 + sd * 0x2E8 + 0x78) = (DWORD)k;
        mcmPre[sd]++;
        mod_log("[本陣を移す] (282) 拠点を配る前に 戦場 %d の%sの本陣を 拠点 %d → %d に移しました", st, sd ? "敵" : "味方", old, k);
    }
    }
}
static void bs_tick(void)
{
    DWORD sc, base0, sig = 2166136261u, full, now = GetTickCount(), pt;
    int n, i, inB;
    if (!bsOn && !bsDurOn && !mcmN && !blOn) return;
    sc = rdw(g_base + A(0xA1F580) + 0x2C);
    base0 = rdw(g_base + A(0x9C39E0));
    if ((sc != 3 && sc != 4) || !base0 || (n = bs_count(base0)) < 2) { bsSig = 0; bsApplied = 0; bsDurDone = 0; bsNeedNew = 0; bsWas = 0; return; }
    for (i = 0; i < n; i++) {
        DWORD r = base0 + 0xDC5BC + i * 0x2E8;
        sig = (sig ^ rdw(r)) * 16777619u; sig = (sig ^ rdw(r + 8)) * 16777619u;
    }
    sig ^= base0 ^ (DWORD)n;
    full = sig;
    for (i = 0; i < n; i++) { DWORD r = base0 + 0xDC5BC + i * 0x2E8; full = (full ^ rdw(r + 0x1AC)) * 16777619u; full = (full ^ rdw(r + 0x1B0)) * 16777619u; }
    pt = rdw(g_base + A(0x9C39E4));
    inB = pt && rdw(pt + 0x110) < 150;
    if (inB) bsWas = 1;
    else if (bsWas) { bsWas = 0; bsNeedNew = 1; bsEndFull = full; bsDurDone = 0; }   /* 戦場を出た: 次の戦場の記録に変わるまで待つ */
    if (bsNeedNew) { if (full == bsEndFull) return; bsNeedNew = 0; bsSig = 0; }
    if (sig != bsSig) { bsSig = sig; bsStable = full; bsSigT = now; bsApplied = 0; bsDurDone = 0; return; }
    if (!bsApplied && full != bsStable) { bsStable = full; bsSigT = now; return; }
    if ((mcmN || blOn) && !bsApplied && now - bsSigT >= 150) {   /* (281) 本陣を移す・一覧 */
        if (mcmN) bs_campMove(base0, n, 0);
        if (blOn) bs_list(base0, n);
        if (!bsOn) { bsApplied = 1; bsBase = base0; }
    } else if (mcmN && bsApplied && base0 == mcmBase && !inB) bs_campMove(base0, n, 1);   /* ゲームが戻したら もう一度 */
    if (bsOn && !bsApplied && now - bsSigT >= 150) {
        char *o = bsLastTxt;
        bsApplied = 1; bsBase = base0;
        bsLastTxt[0] = 0;
        for (i = 0; i < n && i < 20; i++) {
            DWORD r = base0 + 0xDC5BC + i * 0x2E8;
            int t = (int)rdw(r + 0x1AC), lv = (int)rdw(r + 0x1B0), own = (int)rdw(r + 0x1E0), side;
            bsOrigT[i] = bsNewT[i] = (signed char)t; bsOrigL[i] = bsNewL[i] = (signed char)lv;
            /* (235) (234) の GarrisonAlly / Enemy は取りやめ: +0x48 は兵の数ではなく 部隊(組)の番号で、書き換えると拠点の兵が出なくなった */
            if ((t == 0 || t == 1) && (own == 0 || own == 1) && bsCampLv[t][own][0] > 0) {   /* (231) 本陣・副本陣の Lv */
                int lo = bsCampLv[t][own][0], hi = bsCampLv[t][own][1], nl = lo + (int)(bs_rand() % (DWORD)(hi - lo + 1)) - 1;
                if (nl != lv) {
                    bs_setLv(r, t, nl);
                    bsNewL[i] = (signed char)nl;
                    bsCnt[1 + own]++;
                    if (o - bsLastTxt < (int)sizeof(bsLastTxt) - 24) o += wsprintfA(o, " %d:%s%s Lv%d", i, own ? "敵" : "味方", t ? "副本陣" : "本陣", nl + 1);
                }
                continue;
            }
            if (t != 2 || (own != 0 && own != 1)) continue;
            side = own;
            bsCnt[0]++;
            if (bsPct[side] <= 0 || (int)(bs_rand() % 100) >= bsPct[side]) continue;
            {   int wsum = bsW[0] + bsW[1] + bsW[2], w, nt = 3, lo = bsLv[side][0], hi = bsLv[side][1], nl;
                if (wsum <= 0) continue;
                w = (int)(bs_rand() % (DWORD)wsum);
                if (w < bsW[0]) nt = 3; else if (w < bsW[0] + bsW[1]) nt = 4; else nt = 5;
                nl = lo + (int)(bs_rand() % (DWORD)(hi - lo + 1)) - 1;
                bs_setLv(r, nt, nl);
                bsNewT[i] = (signed char)nt; bsNewL[i] = (signed char)nl;
                bsCnt[1 + side]++;
                if (o - bsLastTxt < (int)sizeof(bsLastTxt) - 24) o += wsprintfA(o, " %d:%s%s Lv%d", i, side ? "敵" : "味方", nt == 3 ? "補給" : nt == 4 ? "攻撃" : "防御", nl + 1);
            }
        }
        mod_log("[拠点のランダム] 場面 %lu、拠点 %d 個%s%s", sc, n, bsLastTxt[0] ? "、置き換え" : "、置き換え無し", bsLastTxt);
    } else if (bsOn && bsApplied && base0 == bsBase) {
        for (i = 0; i < n && i < 20; i++) {
            DWORD r;
            if (bsNewT[i] == bsOrigT[i] && bsNewL[i] == bsOrigL[i]) continue;
            r = base0 + 0xDC5BC + i * 0x2E8;
            if ((int)rdw(r + 0x1AC) == bsOrigT[i] && (int)rdw(r + 0x1B0) == bsOrigL[i]) { bs_setLv(r, bsNewT[i], bsNewL[i]); bsReapply++; }
        }
    }
    if (bsDurOn && inB && !bsDurDone) {
        bsDurDone = 1;
        for (i = 0; i < n; i++) {
            DWORD r = base0 + 0xDC5BC + i * 0x2E8;
            int t = (int)rdw(r + 0x1AC), lv = (int)rdw(r + 0x1B0), k;
            double m = (t <= 1) ? bsDurCampLv[lv & 3] : bsDurLv[lv & 3];   /* (248) 本陣・副本陣も Lv ごと */
            if (m == 1.0) continue;
            for (k = 0; k < 2; k++) {
                volatile int *p = (volatile int *)(r + 0xBC + k * 4);
                if (*p > 0 && *p < 100000) { int v = (int)(*p * m + 0.5); *p = v < 1 ? 1 : v; }
            }
            bsDurCnt++;
        }
        mod_log("[拠点の耐久力] 戦場に入った時 %lu 個に倍率を掛けた", bsDurCnt);
    }
}

static DWORD WINAPI ab_thread(LPVOID arg)
{
    XInputGetStateFn xget = NULL;
    HMODULE xm;
    int prevOn = 0, prevOff = 0, prevPad = 0;
    (void)arg;
    xm = LoadLibraryA("xinput1_3.dll");
    if (!xm) xm = LoadLibraryA("xinput9_1_0.dll");
    if (xm) xget = (XInputGetStateFn)GetProcAddress(xm, "XInputGetState");
    for (;;) {
        DWORD b9 = rdw(g_base + A(0x9C39C8)), pt = rdw(g_base + A(0x9C39E4)), tab = rdw(g_base + A(0x9C3A28));
        DWORD p1, unit = 0, actor = 0, h;
        int kOn = 0, kOff = 0, pad = 0, fg = ab_isForeground();
        Sleep(30);
        exp_tables();   /* (94→96) コマンドの経験値の表 */
        rs_caps();      /* (97) 資源の上限 */
        exp_probe();    /* (165) 経験値の増え方の調べ */
        battle_probe(); /* (181) 疲労・戦況の調べ */
        gw_tick();      /* (183) 書いた場所の調べ */
        rw_tables();    /* (98) コマンド・依頼の報酬の表 */
        cp_apply();     /* (112) 争覇の決まった値 */
        as_tick();      /* (114) オートセーブ */
        free_request_tick();   /* (172) フリーモードの依頼戦の旅団長 */
        wpn_tick();            /* (194) 武器のランダム */
        dp_tick();             /* (199) デモの調べ */
        rs_tick();             /* (203) 乱数の種 */
        pd_tick();             /* (204) 武将の名前の書き出し */
        dt_tick();             /* (215) ゲームの文の書き出し */
        ts_tick();             /* (294) 全部の文の表・使われた文 */
        ft_tick();             /* (295) 文を探す */
        bp_tick();             /* (217) 拠点の調べ */
        bs_tick();             /* (218) 拠点の種類・Lv・耐久力 */
        ae_tick();             /* (221) 空中でやられている時間 */
        dl_tick();             /* (226) 防御拠点の体力 */
        bq_tick();             /* (232) 拠点のまわりの敵の数 */
        gs_tick();             /* (241) 拠点の兵の数 */
        bu_tick();             /* (219) 拠点強化のコスト */
        {   /* (206) MusouKeep の間に足したゲージで 切り替えを繰り返して無双を出し続けられないよう、オートを切った時に 無双ゲージを 0 に */
            static DWORD msPrevAb;
            if (msKeep && msPrevAb && !abOn) {
                DWORD pt3 = rdw(g_base + A(0x9C39E4)), p13 = pt3 ? rdw(pt3 + 0x110) : 0xFFFF;
                if (p13 < 0x96 && !IsBadWritePtr((void *)(pt3 + p13 * 0x280 + 0x1DC), 0xC)) {
                    *(volatile DWORD *)(pt3 + p13 * 0x280 + 0x1DC) = 0;
                    *(volatile BYTE *)(pt3 + p13 * 0x280 + 0x1E4) = 0;
                    msZeroCnt++;
                }
            }
            msPrevAb = abOn ? 1 : 0;
        }
        if (msKeep && abOn) {  /* (205) オートの間 無双ゲージの本数を保つ(デモと同じ) */
            DWORD pt2 = rdw(g_base + A(0x9C39E4)), p12 = pt2 ? rdw(pt2 + 0x110) : 0xFFFF;
            if (p12 < 0x96) {
                volatile BYTE *bars = (volatile BYTE *)(pt2 + p12 * 0x280 + 0x1E4);
                int want = msKeep < bars[1] ? msKeep : bars[1];
                if (bars[0] < want) { bars[0] = (BYTE)want; msKeepCnt++; }
            }
        }
        if (cfg.armyProbe || cfg.fsStage >= 0) stage_tick();   /* (174) 戦場の番号 */
        {   static int vnIn; int in2 = pt && rdw(pt + 0x110) < 150;   /* (335) 戦場を出たら 仮の枠の名前を元に戻す */
            if (vnIn && !in2 && virtName) { virtName = 0; mod_log("[マップの移植] (335) 戦場を出たので 枠 %lu の名前を元に", stgFrom); }
            vnIn = in2; }
        cmd_tables();   /* (102) コマンドのコスト・記録 */
        if (b9 && pt && (p1 = rdw(pt + 0x110)) < 150) {
            unit = b9 + 0x237F8 + p1 * 0xE8;
            h = rdw(unit + 0x7C);
            if (tab && h < 0x2000) actor = rdw(tab + h * 4 + 0xDC);
            if (actor && actor != abActorSeen) {   /* 体の中の入力の部品を、関数の表で探す(パッド / AutoPad / オンライン用 / 普通の入力) */
                DWORD k, v1 = g_base + A(0x863E84), v2 = g_base + A(0x863F34), v3 = g_base + A(0x86408C), v4 = g_base + A(0x861AB4);
                abInputSeen = 0;
                for (k = 0; k < 0x1800; k += 4) {
                    DWORD w = rdw(actor + k);
                    if (w == v1 || w == v2 || w == v3 || w == v4) { abInputSeen = actor + k; break; }
                }
                abActorSeen = actor;
            }
            if (!(rdw(unit + 0xD0) & 1) || !actor) unit = 0;
        }
        if (!cfg.abEnable) { prevOn = prevOff = prevPad = 0; if (unit) { ea_sample(unit); of_sample(); idle_sample(); esc_kick(); rescue_tick(); sw_tick(); npc_unstuck(); } continue; }   /* (85) オートバトルを使わない時は調べと空中の無双だけ */
        if (fg && cfg.abKeyOn > 0 && cfg.abKeyOn < 256) kOn = (GetAsyncKeyState(cfg.abKeyOn) & 0x8000) != 0;
        if (fg && cfg.abKeyOff > 0 && cfg.abKeyOff < 256) kOff = (GetAsyncKeyState(cfg.abKeyOff) & 0x8000) != 0;
        if (fg && cfg.abPad && xget) {
            XInState st;
            memset(&st, 0, sizeof(st));
            if (xget(0, &st) == 0) {
                DWORD m = st.buttons | (st.lt > 128 ? 0x10000 : 0) | (st.rt > 128 ? 0x20000 : 0);
                pad = (m & cfg.abPad) == cfg.abPad;
            }
        }
        if (!unit) { if (abOn) ab_set(0, 0, 0); abUnit = 0; abActor = 0; }
        else {
            if (abOn && (unit != abUnit || actor != abActor)) ab_set(0, 0, 0);   /* 戦場が変わった・体が変わった */
            if (cfg.abKeyOn == cfg.abKeyOff) { if (kOn && !prevOn) ab_set(!abOn, unit, actor); }
            else {
                if (kOn && !prevOn) ab_set(1, unit, actor);
                if (kOff && !prevOff) ab_set(0, 0, 0);
            }
            if (pad && !prevPad) ab_set(!abOn, unit, actor);
            if (abOn && (rdw(unit + 0xD0) & AB_BIT)) *(volatile DWORD *)(unit + 0xD0) &= ~AB_BIT;
            ea_sample(unit);
            of_sample();
            idle_sample();
            esc_kick();
            rescue_tick();   /* (248) */
            sw_tick();       /* (249) */
            npc_unstuck();
            if (abOn) {
                /* (72) 動く物 +0xDA = AI の種類。プレイヤーは 24(0x18)で、相手に近づく行動 0x47(+76AEF0)の分かれ道(0〜0x13)から外れて攻撃に移らない。
                   オートの間は武将の種類(既定 11 = デモのプレイヤーと同じ)にする。+0xD9 = AI の表の行(-1 = 変えない) */
                if (cfg.abAiType >= 0 && *(volatile BYTE *)(unit + 0xDA) != (BYTE)cfg.abAiType) *(volatile BYTE *)(unit + 0xDA) = (BYTE)cfg.abAiType;
                if (cfg.abAiRow >= 0 && *(volatile BYTE *)(unit + 0xD9) != (BYTE)cfg.abAiRow) *(volatile BYTE *)(unit + 0xD9) = (BYTE)cfg.abAiRow;
                if (cfg.abAttackFlag && !(rdw(unit + 0xD4) & AB_D4)) *(volatile DWORD *)(unit + 0xD4) |= AB_D4;
                ab_sample(unit);
                if (cfg.abUnstuck) ab_unstuck(unit);
            }
            if (abOn && GetTickCount() - ab_lastOrderTick > 3000) { ab_lastOrderTick = GetTickCount(); if (!abPending) abPending = 1; }
        }
        prevOn = kOn; prevOff = kOff; prevPad = pad;
    }
    return 0;
}
/* (92) 目標が無くなって止まっている武将の部隊に次の命令を出す(本陣の防衛と同じ、毎秒の耐久力の計算の中 = ゲームのスレッド、2 秒ごと)。
   ・拠点を攻める命令(4)で、その拠点がもう自軍の物
   ・部隊を撃破する命令(3)で、相手の部隊がもういない
   ・命令なし(0)で 8 秒以上ほとんど動いていない
   → 部隊から一番近い自軍でない拠点を攻める命令。無ければ一番近い敵の武将の部隊を撃破する命令。
   プレイヤーの部隊、本陣の防衛中の軍、命令を出し直して 8 秒たたない部隊は触らない。 */
static DWORD ao_last, ao_t[41], ao_cnt[2][3], ao_seen[2][16];   /* (300) 部隊 40 までにしたのに 31 のままで 後ろの値を壊していた */
static float ao_x[41], ao_z[41];
static DWORD ao_mt[41];
static void ao_tick(void)
{
    DWORD now = GetTickCount(), base0, b9, pt, p1, pgrp = 0, gi;
    int pa = 0, i;
    if (!cfg.aoOn[0] && !cfg.aoOn[1]) return;
    if (now - ao_last < 2000) return;
    ao_last = now;
    base0 = rdw(g_base + A(0x9C39E0)); b9 = rdw(g_base + A(0x9C39C8)); pt = rdw(g_base + A(0x9C39E4));
    if (!base0 || !b9) return;
    if (pt && (p1 = rdw(pt + 0x110)) < 150) {
        DWORD u = b9 + 0x237F8 + p1 * 0xE8, g = rdw(u + 0x80);
        pgrp = g ? rdw(g + 0x78) : 0;
        if (pgrp && rdw(pgrp + 0x70) < 0xFA) { int a = (int)rdw(base0 + 0x628 + rdw(pgrp + 0x70) * 0x1BC + 0x40); if (a == 0 || a == 1) pa = a; }
    }
    for (gi = 1; gi <= 40; gi++) {   /* (299) */
        DWORD o = b9 + gi * 0xBC, ord;
        int army, side, idle = 0, best = -1;
        float ox, oz, dx, dz, bd = 1e30f;
        if (gi > 10 && gi < 21) continue;
        if (!(rdw(o + 0x90) & 1) || rdw(o + 0x70) != gi) { ao_mt[gi] = 0; continue; }
        if ((rdw(base0 + 0x628 + gi * 0x1BC + 0x64) & 1) && rdw(base0 + 0x77C88 + gi * 0x78 + 0x1C) == 1) continue;   /* (300) まだ出ていない増援 */
        if (!grp_isOff(base0, gi)) continue;   /* (301) */
        army = (int)rdw(base0 + 0x628 + gi * 0x1BC + 0x40);
        if (army != 0 && army != 1) continue;
        side = army == pa ? 0 : 1;
        if (!cfg.aoOn[side] || o == pgrp || g_mcActive[army]) continue;
        ox = *(volatile float *)(o + 0x00); oz = *(volatile float *)(o + 0x08);
        dx = ox - ao_x[gi]; dz = oz - ao_z[gi];
        if (!ao_mt[gi] || dx * dx + dz * dz > 300.0f * 300.0f) { ao_x[gi] = ox; ao_z[gi] = oz; ao_mt[gi] = now; }
        ord = rdw(o + 0x84);
        ao_seen[side][ord & 15]++;
        if (ord == 4) {
            BYTE a5 = *(volatile BYTE *)(o + 0xA5);
            if (a5 >= 20 || (int)rdw(base0 + 0xDC5BC + a5 * 0x2E8 + 0x1E0) == army) idle = 1;
        } else if (ord == 3) {
            DWORD t = rdw(o + 0x78);
            if (t < 1 || t > 40 || !(rdw(b9 + t * 0xBC + 0x90) & 1) || rdw(b9 + t * 0xBC + 0x70) != t
                || (int)rdw(base0 + 0x628 + t * 0x1BC + 0x40) == army) idle = 1;
        } else if (ord == 0 && now - ao_mt[gi] > 8000) idle = 1;
        if (!idle || now - ao_t[gi] < 8000) continue;
        ao_t[gi] = now;
        for (i = 0; i < 20; i++) {
            DWORD rec = base0 + 0xDC5BC + i * 0x2E8;
            int ow = (int)rdw(rec + 0x1E0);
            if (ow == army || (ow != 0 && ow != 1)) continue;
            dx = *(volatile float *)(rec + 0x00) - ox; dz = *(volatile float *)(rec + 0x08) - oz;
            if (dx * dx + dz * dz < bd) { bd = dx * dx + dz * dz; best = i; }
        }
        if (best >= 0) { mc_setOrderBase(o, 4, (DWORD)best); ao_cnt[side][0]++; continue; }
        {
            DWORD tg = 0xFFFF, j;
            for (j = 1; j <= 40; j++) {
                DWORD q = b9 + j * 0xBC;
                if (j > 10 && j < 21) continue;
                if (!(rdw(q + 0x90) & 1) || rdw(q + 0x70) != j || (int)rdw(base0 + 0x628 + j * 0x1BC + 0x40) == army || !grp_isOff(base0, j)) continue;
                dx = *(volatile float *)(q + 0x00) - ox; dz = *(volatile float *)(q + 0x08) - oz;
                if (dx * dx + dz * dz < bd) { bd = dx * dx + dz * dz; tg = j; }
            }
            if (tg != 0xFFFF) { mc_setOrderUnit(o, 3, tg); ao_cnt[side][1]++; }
            else ao_cnt[side][2]++;
        }
    }
}
/* (198) 攻める側(army の相手)の本陣から、攻める側の持っている拠点をたどって、army の本陣とつながる拠点まで行けるか。
   拠点の記録 [基準]+0xDC5BC+番号×0x2E8: +0x18〜+0x34 = つながる拠点の番号 8 つ(20 以上は無し)、+0x1E0 = 持ち主、+0x1A8 = 1 なら本陣 */
static DWORD mcUnreach[2];
static int mc_reachable(DWORD base0, int army)
{
    int att = army ^ 1, i, j, adj[20][20], seen[20], st[20], sp = 0;
    DWORD ac = rdw(base0 + 0x58 + att * 0x2E8 + 0x78), dc = rdw(base0 + 0x58 + army * 0x2E8 + 0x78);
    if (ac >= 20 || dc >= 20 || IsBadReadPtr((void *)(base0 + 0xDC5BC), 20 * 0x2E8)) return 1;
    memset(adj, 0, sizeof(adj)); memset(seen, 0, sizeof(seen));
    for (i = 0; i < 20; i++) for (j = 0; j < 8; j++) {
        DWORD n = rdw(base0 + 0xDC5BC + i * 0x2E8 + 0x18 + j * 4);
        if (n < 20) { adj[i][n] = adj[n][i] = 1; }
    }
    if ((int)rdw(base0 + 0xDC5BC + ac * 0x2E8 + 0x1E0) != att) return 0;   /* 攻める側の本陣が取られている */
    st[sp++] = (int)ac; seen[ac] = 1;
    while (sp) {
        int b = st[--sp];
        if (adj[b][dc]) return 1;
        for (j = 0; j < 20; j++) if (adj[b][j] && !seen[j] && (int)rdw(base0 + 0xDC5BC + j * 0x2E8 + 0x1E0) == att) { seen[j] = 1; st[sp++] = j; }
    }
    return 0;
}
void __cdecl mc_onDurability(DWORD baseIdx, DWORD rec, int newDur, int offSum)
{
    int army, owner;
    DWORD now, base0;
    (void)newDur; (void)offSum;
    ao_tick();
    if (baseIdx >= 20 || IsBadReadPtr((void *)rec, 0x200)) return;
    base0 = rdw(g_base + A(0x9C39E0));
    if (!base0) return;
    if (srNoDefNow) {   /* (354) [StageRule] NoCampDefend の戦場: 守らない(守っていたら戻す) */
        for (army = 0; army < 2; army++) if (g_mcActive[army] && rdw(base0 + 0x58 + army * 0x2E8 + 0x78) == baseIdx) { mc_release(army, baseIdx); g_mcActive[army] = 0; }
        return;
    }
    owner = *(volatile int *)(rec + 0x1E0);
    now = GetTickCount();
    /* 本陣 = 軍の記録([基準]+0x58+軍×0x2E8)+0x78 の番号の拠点。取られて持ち主が変わったら、その軍の守りはすぐやめる(2026-11-02) */
    for (army = 0; army < 2; army++) {
        if (rdw(base0 + 0x58 + army * 0x2E8 + 0x78) != baseIdx) continue;
        if (owner != army) {
            if (g_mcActive[army]) { mc_release(army, baseIdx); g_mcActive[army] = 0; }
            continue;
        }
        if (!cfg.mcDefend[army]) continue;
        if (mcReach && !mc_reachable(base0, army)) {   /* (198) 攻める側の拠点が 本陣までつながっていない = 取られない: 守りに来ない(守り中なら ReleaseSeconds で戻る) */
            mcUnreach[army]++;
            if (g_mcActive[army] && cfg.mcRelease > 0 && now - g_mcLastHit[army] > (DWORD)cfg.mcRelease * 1000) { mc_release(army, baseIdx); g_mcActive[army] = 0; }
            continue;
        }
        /* 耐久力の減りではなく「本陣の近くに敵の武将がいるか」で判断する(遠くからの拠点ダメージ・設置物・大秘計で守りに縛られないように) */
        if (mc_enemyNear(army, rec)) {
            mcHitCount[army]++;
            g_mcLastHit[army] = now;
            mcLastBase[army] = baseIdx;
            if (!g_mcActive[army] || now - g_mcLastIssue[army] > 5000) {      /* 5秒ごとに命令を確かめ直す */
                mc_defend(army, baseIdx);
                g_mcActive[army] = 1;
                g_mcLastIssue[army] = now;
            }
        } else if (g_mcActive[army] && cfg.mcRelease > 0 && now - g_mcLastHit[army] > (DWORD)cfg.mcRelease * 1000) {
            mc_release(army, baseIdx);
            g_mcActive[army] = 0;
        }
    }
}

/* ================================================================
 *  落ちた時の記録(mod_crash.txt)
 *  Launch.exe の中で不正アクセスなどが起きた瞬間(守りで受け止めなかったもの)の場所・レジスタ・
 *  スタックの先頭・各記録の値を書く。ゲームの動きは変えない(CONTINUE_SEARCH)。
 *  ※ゲーム自身が受け止める例外も書かれることがあるので、最大20件まで。
 * ================================================================ */
static volatile LONG g_crashLogged;
static DWORD g_lastCrashEip, g_lastCrashEsp;
static LONG CALLBACK crash_veh(EXCEPTION_POINTERS *ep)
{
    char path[MAX_PATH], buf[2048];
    DWORD code = ep->ExceptionRecord->ExceptionCode, eip = ep->ContextRecord->Eip, w, i;
    CONTEXT *c = ep->ContextRecord;
    HANDLE h;
    int n;
    SYSTEMTIME t;
    if (code != EXCEPTION_ACCESS_VIOLATION && code != EXCEPTION_INT_DIVIDE_BY_ZERO && code != EXCEPTION_ILLEGAL_INSTRUCTION
        && code != EXCEPTION_STACK_OVERFLOW && code != EXCEPTION_PRIV_INSTRUCTION) return EXCEPTION_CONTINUE_SEARCH;
    if (eip < g_base || eip >= g_base + g_imageSize) {   /* (210) この DLL の中で落ちた時も記録する */
        static DWORD selfBase, selfSize;
        if (!selfBase) {
            MEMORY_BASIC_INFORMATION mb;
            if (VirtualQuery((void *)crash_veh, &mb, sizeof(mb))) {
                IMAGE_DOS_HEADER *dh = (IMAGE_DOS_HEADER *)mb.AllocationBase;
                IMAGE_NT_HEADERS *nh = (IMAGE_NT_HEADERS *)((BYTE *)dh + dh->e_lfanew);
                selfBase = (DWORD)dh; selfSize = nh->OptionalHeader.SizeOfImage;
            }
        }
        if (!selfBase || eip < selfBase || eip >= selfBase + selfSize) return EXCEPTION_CONTINUE_SEARCH;
        if (InterlockedIncrement(&g_crashLogged) > 20) return EXCEPTION_CONTINUE_SEARCH;
        GetLocalTime(&t);
        n = snprintf(buf, sizeof(buf), "==== %04d-%02d-%02d %02d:%02d:%02d  mod %s ====\r\n例外 0x%08lX  場所 dinput8.dll+%06lX  読もうとした番地 0x%08lX\r\n"
            "EAX=%08lX EBX=%08lX ECX=%08lX EDX=%08lX ESI=%08lX EDI=%08lX EBP=%08lX ESP=%08lX\r\n",
            t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, MOD_VERSION, code, eip - selfBase,
            ep->ExceptionRecord->NumberParameters > 1 ? (DWORD)ep->ExceptionRecord->ExceptionInformation[1] : 0,
            c->Eax, c->Ebx, c->Ecx, c->Edx, c->Esi, c->Edi, c->Ebp, c->Esp);
        for (i = 0; i < 24 && !IsBadReadPtr((void *)(c->Esp + i * 4), 4); i++) {
            DWORD v = *(DWORD *)(c->Esp + i * 4);
            if (v >= g_base && v < g_base + g_imageSize) n += snprintf(buf + n, sizeof(buf) - n, " [esp+%02lX] +%06lX", i * 4, v - g_base);
            else if (v >= selfBase && v < selfBase + selfSize) n += snprintf(buf + n, sizeof(buf) - n, " [esp+%02lX] dll+%06lX", i * 4, v - selfBase);
        }
        n += snprintf(buf + n, sizeof(buf) - n, "\r\n\r\n");
        snprintf(path, sizeof(path), "%s\\mod_crash.txt", g_dir);
        h = CreateFileA(path, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (h != INVALID_HANDLE_VALUE) { WriteFile(h, buf, (DWORD)n, &w, NULL); CloseHandle(h); }
        return EXCEPTION_CONTINUE_SEARCH;
    }
    if (eip == g_lastCrashEip && c->Esp == g_lastCrashEsp) return EXCEPTION_CONTINUE_SEARCH;   /* 同じ例外の2回目 */
    g_lastCrashEip = eip; g_lastCrashEsp = c->Esp;
    if (InterlockedIncrement(&g_crashLogged) > 20) return EXCEPTION_CONTINUE_SEARCH;
    GetLocalTime(&t);
    n = snprintf(buf, sizeof(buf),
        "==== %04d-%02d-%02d %02d:%02d:%02d  mod %s ====\r\n"
        "例外 0x%08lX  場所 Launch.exe+%06lX (Ghidra 0x%08lX)  読もうとした番地 0x%08lX\r\n"
        "EAX=%08lX EBX=%08lX ECX=%08lX EDX=%08lX ESI=%08lX EDI=%08lX EBP=%08lX ESP=%08lX\r\n"
        "スタック(Launch.exe内の番地は +XXXXXX で表示):\r\n",
        t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, MOD_VERSION,
        code, eip - g_base, eip - g_base + g_ghidraBase,
        (DWORD)(ep->ExceptionRecord->NumberParameters >= 2 ? ep->ExceptionRecord->ExceptionInformation[1] : 0),
        c->Eax, c->Ebx, c->Ecx, c->Edx, c->Esi, c->Edi, c->Ebp, c->Esp);
    for (i = 0; i < 48 && n < (int)sizeof(buf) - 64; i++) {
        DWORD v;
        if (IsBadReadPtr((void *)(c->Esp + i * 4), 4)) break;
        v = *(DWORD *)(c->Esp + i * 4);
        if (v >= g_base && v < g_base + g_imageSize)
            n += snprintf(buf + n, sizeof(buf) - n, " [esp+%02lX] +%06lX(G %08lX)", i * 4, v - g_base, v - g_base + g_ghidraBase);
        else
            n += snprintf(buf + n, sizeof(buf) - n, " [esp+%02lX] %08lX", i * 4, v);
        if (i % 4 == 3) n += snprintf(buf + n, sizeof(buf) - n, "\r\n");
    }
    n += snprintf(buf + n, sizeof(buf) - n,
        "\r\n記録: cgDrawSkipCount=%lu cgFxSkipCount=%lu cgIdSkipCount=%lu(最後の番号=%ld 呼び出し元=+%06lX) cgRecSkipCount=%lu cgRedirSkipCount=%lu cgRowSkipCount=%lu cgMotionSkipCount=%lu cgBoneSkipCount=%lu ltRejectCount=%lu ltFullCount=%lu\r\n\r\n",
        cgDrawSkipCount, cgFxSkipCount, cgIdSkipCount, (long)cgIdLastId, cgIdLastCaller, cgRecSkipCount, cgRedirSkipCount, cgRowSkipCount, cgMotionSkipCount, cgBoneSkipCount, ltRejectCount, ltFullCount);
    snprintf(path, sizeof(path), "%s\\mod_crash.txt", g_dir);
    h = CreateFileA(path, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) { WriteFile(h, buf, (DWORD)n, &w, NULL); CloseHandle(h); }
    return EXCEPTION_CONTINUE_SEARCH;
}

/* (155) 解像度の書き換えを、ゲームが描画の装置を作る前に入れる。
   worker の見回り(50 ミリ秒ごと)では間に合わなかった(装置を作った後に入った)ので、ゲームが設定を読むために呼ぶ RegOpenKeyExA(取り込みの表)に割り込み、
   その時に(ゲームの命令はもう元に戻っている)書き換える。 */
static volatile LONG g_setupDone, g_resEarlyDone;
typedef LONG (WINAPI *PFN_RegOpenKeyExA)(HKEY, LPCSTR, DWORD, REGSAM, PHKEY);
static PFN_RegOpenKeyExA o_RegOpenKeyExA;
static void res_apply_early(void)
{
    int i, k, waited = 0;
    if (g_resEarlyDone || !cfg.resW) return;
    while (!g_setupDone && waited < 1000) { Sleep(5); waited += 5; }
    if (!g_setupDone) return;
    for (i = 0; i < g_nfeat; i++) {
        Feature *f = &g_feat[i];
        int all = 1;
        if (f->done || !f->enabled || strncmp(f->name, "解像度", strlen("解像度")) != 0) continue;
        for (k = 0; k < f->nsite; k++) if (!site_matches(&f->site[k])) all = 0;
        if (!all) return;   /* まだ元に戻っていない: 次の呼び出しで */
        for (k = 0; k < f->nsite; k++) {
            BYTE *p = (BYTE *)(g_base + f->site[k].off);
            DWORD old;
            if (VirtualProtect(p, f->site[k].len, PAGE_EXECUTE_READWRITE, &old)) {
                memcpy(p, f->site[k].newBytes, f->site[k].len);
                VirtualProtect(p, f->site[k].len, old, &old);
            }
        }
        FlushInstructionCache(GetCurrentProcess(), NULL, 0);
        f->done = 1;
        mod_log("[OK] %s を入れました(設定を読む時、描画の装置を作る前)。", f->name);
    }
    g_resEarlyDone = 1;
}
static LONG WINAPI my_RegOpenKeyExA(HKEY k, LPCSTR sub, DWORD o, REGSAM sam, PHKEY out)
{
    if (!g_resEarlyDone) res_apply_early();
    return o_RegOpenKeyExA(k, sub, o, sam, out);
}
static void res_iat_install(void)
{
    BYTE *b = (BYTE *)GetModuleHandleA(NULL);
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
    IMAGE_DATA_DIRECTORY *dd = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    IMAGE_IMPORT_DESCRIPTOR *imp;
    if (!dd->VirtualAddress) return;
    for (imp = (IMAGE_IMPORT_DESCRIPTOR *)(b + dd->VirtualAddress); imp->Name; imp++) {
        IMAGE_THUNK_DATA *on, *ft;
        if (_stricmp((const char *)(b + imp->Name), "advapi32.dll") != 0) continue;
        on = (IMAGE_THUNK_DATA *)(b + (imp->OriginalFirstThunk ? imp->OriginalFirstThunk : imp->FirstThunk));
        ft = (IMAGE_THUNK_DATA *)(b + imp->FirstThunk);
        for (; on->u1.AddressOfData; on++, ft++) {
            DWORD old;
            if (IMAGE_SNAP_BY_ORDINAL(on->u1.Ordinal)) continue;
            if (strcmp((const char *)((IMAGE_IMPORT_BY_NAME *)(b + on->u1.AddressOfData))->Name, "RegOpenKeyExA") != 0) continue;
            if (VirtualProtect(&ft->u1.Function, 4, PAGE_READWRITE, &old)) {
                o_RegOpenKeyExA = (PFN_RegOpenKeyExA)ft->u1.Function;
                ft->u1.Function = (DWORD)my_RegOpenKeyExA;
                VirtualProtect(&ft->u1.Function, 4, old, &old);
            }
            return;
        }
    }
}

static int install_feature(Feature *f)
{
    static HANDLE hs[1024];
    int n, k, tries;
    if (f->vehOnly) return AddVectoredExceptionHandler(1, f->vehOnly == 3 ? bone_veh : f->vehOnly == 2 ? mcmd_veh : motion_veh) != NULL;
    for (k = 0; k < f->nsite; k++)
        if (f->site[k].ret) *f->site[k].ret = g_base + f->site[k].off + f->site[k].len;
    for (tries = 0; tries < 200; tries++) {
        n = suspend_others(hs, 1024);
        if (!any_thread_inside(hs, n, f)) break;
        resume_all(hs, n);
        n = -1;
        Sleep(5);
    }
    if (n < 0) return 0;
    for (k = 0; k < f->nsite; k++) {
        Site *s = &f->site[k];
        BYTE *p = (BYTE *)(g_base + s->off);
        DWORD old, rel = (DWORD)s->hook - (DWORD)(p + 5);
        int i;
        if (s->newBytes) {
            VirtualProtect(p, s->len, PAGE_EXECUTE_READWRITE, &old);   /* 命令の場所にも使うので実行も許す */
            memcpy(p, s->newBytes, s->len);
            VirtualProtect(p, s->len, old, &old);
            FlushInstructionCache(GetCurrentProcess(), p, s->len);
            continue;
        }
        if (s->dispVar) {
            DWORD v = (DWORD)s->dispVar;
            VirtualProtect(p, s->len, PAGE_EXECUTE_READWRITE, &old);
            memcpy(p + s->dispAt, &v, 4);
            VirtualProtect(p, s->len, old, &old);
            FlushInstructionCache(GetCurrentProcess(), p, s->len);
            continue;
        }
        if (!s->hook) continue;
        VirtualProtect(p, s->len, PAGE_EXECUTE_READWRITE, &old);
        p[0] = 0xE9;
        memcpy(p + 1, &rel, 4);
        for (i = 5; i < s->len; i++) p[i] = 0x90;
        VirtualProtect(p, s->len, old, &old);
        FlushInstructionCache(GetCurrentProcess(), p, s->len);
    }
    resume_all(hs, n);
    return 1;
}

/* (93→94) 争覇モード: 経験値の倍率。hooks.S の hk_exp* から。種類 0 戦場から帰った時(+385980)/ 1 戦場のミッション(+45E61E)/ 2・3 コマンド(+4838F6 / +387806)(96 で名前を訂正)。
   (94) 0 と 2・3 は、画面の表示も合うように元の表の値を変える(exp_calc / exp_tables)ので、ここでは数えるだけ。1 は倍率と乱数(±ExpCommandRandom %)を掛ける */
static DWORD exp_cnt[4], exp_calcCnt, exp_tabCnt, exp_tabSeen;
static long exp_in[4], exp_out[4];
/* (95) 乱数(rand() はスレッドごとに同じ並びから始まるので、自分の xorshift を使う) */
static DWORD exp_rng;
static double exp_randFactor(int pct)
{
    if (pct <= 0) return 1.0;
    if (!exp_rng) exp_rng = GetTickCount() * 2654435761u ^ GetCurrentProcessId() ^ 0x9E3779B9u;
    exp_rng ^= exp_rng << 13; exp_rng ^= exp_rng >> 17; exp_rng ^= exp_rng << 5;
    return 1.0 + ((int)(exp_rng % (DWORD)(2 * pct + 1)) - pct) / 100.0;
}
static int exp_cmdLog[8][2], exp_cmdLogN;
static volatile DWORD exp_cmdTick, exp_reroll;
int __cdecl exp_mul(int kind, int v)
{
    if (kind < 0 || kind > 3) return v;
    exp_cnt[kind]++;
    exp_in[kind] += v;
    if (kind == 1 && v > 0 && cfg.expMul[1] != 1.0) {   /* (96) 1 = 戦場のミッション(倍率だけ) */
        double r = v * cfg.expMul[1] + 0.5;
        if (r > 999999.0) r = 999999.0;
        v = (int)r;
    }
    if (kind == 2 || kind == 3) {   /* (96) 2・3 = コマンド(表で倍率・乱数を掛け済み)。終わったら表の乱数を引き直す */
        if (kind == 2) { exp_cmdLog[exp_cmdLogN % 8][0] = v; exp_cmdLogN++; }
        exp_cmdTick = GetTickCount(); exp_reroll = 1;
    }
    exp_out[kind] += v;
    return v;
}
/* (94) +71DCDA(戦場から帰った時の経験値を 1 人分 計算し終えた所)から。表 [9DAE94] + off + 0x22(word)に倍率を掛ける。
   この計算は毎回 元から計算し直して書くので、何度呼ばれても重ねがけにならない。word なので 32767 で止める。
   (95) ExpBattleRandom で 1 人ずつ ± % ばらつかせる(表に書くので、結果の画面と実際に入る量は同じ) */
/* (164) 自分以外の武将の成長の倍率。rec = 武将の記録、プレイヤー本人は 1。src 0 毎月 / 1 戦場 / 2 コマンド(回数を数える) */
static DWORD grow_cnt[3][2];
static double grow_factor(DWORD rec, int src)
{
    DWORD pi = rdw(g_base + A(0x9DAE84)), recs = rdw(g_base + A(0x9C3B8C)), prec = 0;
    int my = -1, c, k;
    if (cfg.growMul[0] == 1.0 && cfg.growMul[1] == 1.0) return 1.0;
    if (!rec || !recs || IsBadReadPtr((void *)(rec + 0x66), 1)) return 1.0;
    if (pi && !IsBadReadPtr((void *)(pi + 0x2298), 2)) {
        int id = *(volatile short *)(pi + 0x2298);
        if (id >= 0 && id <= 0x836) { prec = recs + id * 0xD4; my = *(volatile signed char *)(prec + 0x66); }
    }
    if (rec == prec) return 1.0;
    c = *(volatile signed char *)(rec + 0x66);
    k = (my >= 0 && my <= 0x27 && c == my) ? 0 : 1;
    if (src >= 0 && src < 3) grow_cnt[src][k]++;
    return cfg.growMul[k];
}
static double grow_factorId(int id, int src)
{
    DWORD recs = rdw(g_base + A(0x9C3B8C));
    if (id < 0 || id > 0x836 || !recs) return 1.0;
    return grow_factor(recs + id * 0xD4, src);
}
/* (164) +48B61B(毎月の成長、+48ABD0 の中): 総合経験値 +0x38 に edi + edx、+0x3C / +0x44 に edi、+0x40 に edx を足す。正の分だけ倍率を掛ける */
static DWORD gm_log[8][5], gm_logN;     /* (165) 毎月の成長の最近: 記録の番号, edi, edx(前), edi, edx(後) */
static void xp_mark(DWORD rec)
{
    DWORD recs = rdw(g_base + A(0x9C3B8C));
    if (recs && rec >= recs && rec < recs + 0x837 * 0xD4) xp_hooked[(rec - recs) / 0xD4] = 1;
}
void __cdecl grow_month(int *pEdi, int *pEdx, DWORD rec)
{
    double m = grow_factor(rec, 0);
    DWORD *L = gm_log[gm_logN++ & 7], recs = rdw(g_base + A(0x9C3B8C));
    L[0] = (recs && rec >= recs) ? (rec - recs) / 0xD4 : 0xFFFFFFFF; L[1] = *pEdi; L[2] = *pEdx;
    (void)m;   /* (167) 毎月の分は exp_probe が差で掛ける(ここでは掛けない・印も付けない) */
    L[3] = *pEdi; L[4] = *pEdx;
}
/* (169) フリーモードのランダム設定の候補を絞る。ゲームの候補の決まり(+5A0A30): 記録の番号 0〜0x52 = 無双武将、0x64〜0x345 = 汎用武将、
   0x352〜0x6A3 = エディット武将(SystemSave にいる人)。絞った後が 16 人(侵攻 8 + 防衛 8)より少なければ 絞らない */
static DWORD fp_cnt, fp_in, fp_out, fp_short;
int __cdecl free_pool(int *pool, int n)
{
    int i, m = 0, k;
    static int tmp[0x837];
    if (cfg.fpOn[0] && cfg.fpOn[1] && cfg.fpOn[2]) return n;
    if (n <= 0 || n > 0x837 || IsBadWritePtr(pool, n * 4)) return n;
    fp_cnt++; fp_in = n;
    for (i = 0; i < n; i++) {
        int r = pool[i];
        k = (r >= 0 && r <= 0x52) ? 0 : (r >= 0x64 && r <= 0x345) ? 1 : (r >= 0x352 && r <= 0x6A3) ? 2 : -1;
        if (k < 0 || cfg.fpOn[k]) tmp[m++] = r;
    }
    if (m < 16) { fp_short++; fp_out = n; return n; }
    for (i = 0; i < m; i++) pool[i] = tmp[i];
    for (; i < n; i++) pool[i] = -1;
    fp_out = m;
    return m;
}
/* (168) 軍の顔ぶれの調べ: +3CC2D0 が呼ばれるたびに 呼び出し元・戦いの種類([9DAE94]+0x640)・場面([A1F580]+0x2C)・武将の記録の番号 20 個を残す */
#define AP_N 16
static struct { DWORD t, ret, bt, sc; short id[20]; } apLog[AP_N];
static volatile LONG apN;
void __cdecl army_probe(DWORD ret, DWORD desc)
{
    LONG i = InterlockedIncrement(&apN) - 1;
    DWORD bt = rdw(g_base + A(0x9DAE94)), k;
    i %= AP_N;
    apLog[i].t = GetTickCount(); apLog[i].ret = ret - g_base;
    apLog[i].bt = (bt && !IsBadReadPtr((void *)(bt + 0x640), 1)) ? *(volatile BYTE *)(bt + 0x640) : 0xFF;
    apLog[i].sc = rdw(g_base + A(0xA1F580) + 0x2C);
    for (k = 0; k < 20; k++) {
        DWORD v = (desc && !IsBadReadPtr((void *)(desc + k * 4), 4)) ? *(volatile DWORD *)(desc + k * 4) : 0xFFFFFFFF;
        apLog[i].id[k] = v <= 0x836 ? (short)v : -1;
    }
}
/* (170) 戦場の武将の一覧(600 番の表の本人、+0x44 TypeID、+0x30 人の番号)と名前(人の表 [9C3BDC]+人×0x48 の +0 = 名前の番号 → +5AE010) */
static void officer_list(FILE *f)
{
    DWORD b0 = rdw(L_9C39E0), pt = rdw(g_base + A(0x9C3BDC)), map = rdw(g_base + A(0x9C3B58)), i, seen[64];
    int n = 0, k;
    if (!b0 || IsBadReadPtr((void *)(b0 + 0x1B7C0), 600 * 0x268)) b0 = 0;
    if (!b0) goto specials;
    fprintf(f, "[戦場の武将の一覧] 場面 %lu(TypeID / 人の番号 / 記録の番号 / 名前):", rdw(g_base + A(0xA1F580) + 0x2C));
    for (i = 0; i < 600 && n < 64; i++) {
        DWORD e = b0 + 0x1B7C0 + i * 0x268, ty = rdw(e + 0x44), ow = rdw(e + 0x30);
        int rec = -1, dup = 0;
        char nm[64] = "?";
        if (ow > 0x937 || rdw(e + 0x1C) != 0 || ty >= 600) continue;
        for (k = 0; k < n; k++) if (seen[k] == ow) dup = 1;
        if (dup) continue;
        seen[n++] = ow;
        if (map) for (k = 0; k < 0x837; k++) if (*(volatile WORD *)(map + 0x1C + k * 2) == (WORD)ow) { rec = k; break; }
        if (pt && !IsBadReadPtr((void *)(pt + ow * 0x48), 2)) {
            int nid = *(volatile short *)(pt + ow * 0x48);
            const char *s = (nid >= 0 && nid <= 0x8DD) ? ((NameByIdFn)(g_base + A(0x5AE010)))((DWORD)nid) : NULL;
            if (s && !IsBadReadPtr(s, 1)) {
                WCHAR w[32];
                int wl = MultiByteToWideChar(mod_lang() == 0 ? 932 : mod_lang() == 2 ? 950 : 1252, 0, s, -1, w, 31);
                if (wl > 0) { w[31] = 0; WideCharToMultiByte(CP_UTF8, 0, w, -1, nm, sizeof(nm), NULL, NULL); }
            }
        }
        fprintf(f, " [%lu / %lu(0x%lX) / %d / %s]", ty, ow, ow, rec, nm);
    }
    fprintf(f, "\r\n");
specials:
    /* (171) 特別な人(0x800〜0x84F)の名前と 人の表 +0x30 / +0x44 */
    if (pt) {
        DWORD q;
        fprintf(f, "[特別な人の一覧] 人の番号: 名前(+0x30, +0x44)");
        for (q = 0x800; q < 0x850; q++) {
            char nm[64] = "?";
            int nid;
            if (IsBadReadPtr((void *)(pt + q * 0x48), 0x48)) break;
            nid = *(volatile short *)(pt + q * 0x48);
            if (nid >= 0 && nid <= 0x8DD) {
                const char *s = ((NameByIdFn)(g_base + A(0x5AE010)))((DWORD)nid);
                if (s && !IsBadReadPtr(s, 1)) {
                    WCHAR w[32];
                    int wl = MultiByteToWideChar(mod_lang() == 0 ? 932 : mod_lang() == 2 ? 950 : 1252, 0, s, -1, w, 31);
                    if (wl > 0) { w[31] = 0; WideCharToMultiByte(CP_UTF8, 0, w, -1, nm, sizeof(nm), NULL, NULL); }
                }
            }
            fprintf(f, " %lX:%s(%d, %ld)", q, nm, *(volatile short *)(pt + q * 0x48 + 0x30), (long)rdw(pt + q * 0x48 + 0x44));
        }
        fprintf(f, "\r\n");
    }
}
/* (190) [Debug] SquadProbe: 600 番の表の 持ち主(+0x30)ごとに 部隊の数と 戦場に出ている人数(参加者の表 +0x08 がその番号)を数える。
   BaseSquadId でトラなどに書き換えた部隊が 出ているかを見る */
/* (192) 敵の随伴の部隊の人数の倍率。+766620 が 編成の表から読んだ人数(1〜30 に収める前)に掛ける。
   人数 2 以上の部隊だけ(1 人の部隊 = 隊長など本人は増やさない)。TypeID: 敵の武将 21〜30 / 敵の拠点 142〜181 / 敵の遊撃 202〜220 */
static DWORD escCnt[3], escLast[3][2], escCapped, escAlive;
/* (197) 増やすのは 随伴の兵(人の番号が一般の兵)の部隊だけ。武将本人の組(人 < 0x800)の人数を増やすと 見えない分身が大量にできる */
static int esc_isSoldier(DWORD p)
{
    switch (p) {
    /* (201) 卒伯 0x811・什長 0x812 / 0x813・将旗兵 0x81D は 部隊の頭(地図に印が出る)なので増やさない */
    case 0x814: case 0x815: case 0x816: case 0x818: case 0x819: case 0x81A:
    case 0x81B: case 0x81C: case 0x826: case 0x827: case 0x835: case 0x836: return 1;
    }
    return 0;
}
static DWORD escSkipNotSoldier;
int __cdecl esc_size(int n, DWORD ty, DWORD owner)
{
    int k = (ty >= 21 && ty <= 40) ? 0 : (ty >= 142 && ty <= 181) ? 1 : (ty >= 202 && ty <= 220) ? 2 : -1;
    int m;
    if (k < 0 || n < 2 || escMul[k] == 1.0) return n;
    if (!esc_isSoldier(owner)) { escSkipNotSoldier++; return n; }
    m = (int)(n * escMul[k] + 0.5);
    if (m < 1) m = 1;
    if (m > 30) m = 30;
    if (m > n && escLimit > 0) {   /* (196) 戦場に出ている人数(参加者の表で HP のある数)が EscortSizeLimit を超えないように。超えると 見えない兵が出る */
        DWORD b0 = rdw(L_9C39E0), i; int alive = 0;
        if (b0 && !IsBadReadPtr((void *)(b0 + 0x75B80), 150 * 0x38))
            for (i = 0; i < 150; i++) if (*(volatile float *)(b0 + 0x75B80 + i * 0x38 + 0x1C) > 0) alive++;
        if (alive + (m - n) > escLimit) { int room = escLimit - alive; m = room > 0 ? n + room : n; if (m > 30) m = 30; escCapped++; }
        escAlive = (DWORD)alive;
    }
    escCnt[k]++; escLast[k][0] = (DWORD)n; escLast[k][1] = (DWORD)m;
    return m;
}

/* (200) [AI] AggressivePlayer / AggressiveAlly / AggressiveEnemy(0〜100 %): デモのプレイヤーの AI と同じく、様子見の行動(0xA / 0x23 / 0xB)を選ぶ判定を
   この確率で通さない。AI の物 +0x4C0 = 動く物。動く物の番号 → 参加者 → 600 番の TypeID(0 = プレイヤー、1〜10 = 味方、21〜30 = 敵) */
static DWORD agCnt[3][3], agSeen[3];
int __cdecl ag_skip(DWORD ai, int kind)
{
    DWORD b9 = rdw(g_base + A(0x9C39C8)), base0 = rdw(g_base + A(0x9C39E0)), u, ut, idx, m, ty;
    int side;
    if (!b9 || !base0 || !ai || IsBadReadPtr((void *)(ai + 0x4C0), 4)) return 0;
    u = *(DWORD *)(ai + 0x4C0); ut = b9 + 0x237F8;
    if (u < ut || (u - ut) % 0xE8 || (idx = (u - ut) / 0xE8) >= 150) return 0;
    m = rdw(base0 + 0x75B80 + idx * 0x38 + 8);
    if (m >= 600) return 0;
    ty = rdw(base0 + 0x1B7C0 + m * 0x268 + 0x44);
    side = ty == 0 ? 0 : (ty >= 1 && ty <= 10) ? 1 : (ty >= 21 && ty <= 30) ? 2 : -1;
    if (side < 0 || agPct[side] <= 0) return 0;
    agSeen[side]++;
    if (agPct[side] < 100 && mod_rand() % 100 >= agPct[side]) return 0;
    agCnt[side][kind]++;
    return 1;
}

static void squad_probe_status(FILE *f)
{
    DWORD b0 = rdw(L_9C39E0), i, own[96], nu[96], np[96], tmin[96], tmax[96], cnt[600];
    int n = 0, k;
    if (!b0 || IsBadReadPtr((void *)(b0 + 0x1B7C0), 600 * 0x268) || IsBadReadPtr((void *)(b0 + 0x75B80), 150 * 0x38)) { fprintf(f, "[部隊の調べ] 戦場の表なし\r\n"); return; }
    memset(cnt, 0, sizeof(cnt));
    for (i = 0; i < 150; i++) { DWORD m = rdw(b0 + 0x75B80 + i * 0x38 + 8); if (m < 600 && *(volatile float *)(b0 + 0x75B80 + i * 0x38 + 0x1C) > 0) cnt[m]++; }
    for (i = 0; i < 600; i++) {
        DWORD e = b0 + 0x1B7C0 + i * 0x268, ow = rdw(e + 0x30), ty = rdw(e + 0x44);
        if (ow == 0 || ow > 0x937 || ty >= 600) continue;
        for (k = 0; k < n; k++) if (own[k] == ow) break;
        if (k == n) { if (n >= 96) continue; own[n] = ow; nu[n] = np[n] = 0; tmin[n] = tmax[n] = ty; n++; }
        nu[k]++; np[k] += cnt[i];
        if (ty < tmin[k]) tmin[k] = ty;
        if (ty > tmax[k]) tmax[k] = ty;
    }
    {   DWORD ft = g_base + A(0x9C5CA8), j;   /* 編成の表(+766620 が 随伴の 2 つ目の値で引く、0x180 ずつ、+0 = 人数) */
        if (A(0x9C5CA8) && !IsBadReadPtr((void *)ft, 0x27 * 0x180)) {
            fprintf(f, "[部隊の調べ] 編成の表の人数(番号:人数):");
            for (j = 0; j < 0x27; j++) fprintf(f, " %lu:%ld", j, (long)rdw(ft + j * 0x180));
            fprintf(f, "\r\n");
        }
    }
    {   DWORD sl = b0 + 0x77C88, t, c = 0;   /* 戦場の武将の枠の 随伴の組(人, 2 つ目の値) */
        fprintf(f, "[部隊の調べ] 枠の組(TypeID: 人/値 …):");
        for (t = 0; t < 250 && c < 40; t++) {
            DWORD s = sl + t * 0x78, j2;
            if (IsBadReadPtr((void *)s, 0x78) || rdw(s + 0x38) == 0xFFFFFFFF || rdw(s + 0x38) == 0) continue;
            fprintf(f, " %lu:", t); c++;
            for (j2 = 0; j2 < 6 && rdw(s + 0x38 + j2 * 8) != 0xFFFFFFFF; j2++) fprintf(f, "%lX/%ld,", rdw(s + 0x38 + j2 * 8), (long)rdw(s + 0x3C + j2 * 8));
        }
        fprintf(f, "\r\n");
    }
    {   DWORD hp[0x50], hz[0x50], j3, any = 0;   /* 参加者の表の人(+0x28)が 0x800〜0x84F の数(HP あり / HP 0) */
        memset(hp, 0, sizeof(hp)); memset(hz, 0, sizeof(hz));
        for (j3 = 0; j3 < 150; j3++) {
            DWORD p = b0 + 0x75B80 + j3 * 0x38, pr = rdw(p + 0x28);
            if (pr >= 0x800 && pr < 0x850) { if (*(volatile float *)(p + 0x1C) > 0) hp[pr - 0x800]++; else hz[pr - 0x800]++; }
        }
        fprintf(f, "[部隊の調べ] 参加者の表の特別な人(人: HP あり / なし):");
        for (j3 = 0; j3 < 0x50; j3++) if (hp[j3] || hz[j3]) { fprintf(f, " 0x%lX:%lu/%lu", 0x800 + j3, hp[j3], hz[j3]); any = 1; }
        if (!any) fprintf(f, " なし");
        fprintf(f, "\r\n");
    }
    {   DWORD pt = rdw(g_base + A(0x9C3BDC)), mg = rdw(g_base + A(0x9C3A6C)), j5;
        static const WORD who[] = {0x811, 0x815, 0x817, 0x822, 0x825, 0x83F, 0x840, 0x841, 0x842, 0x843, 0x844, 0x845, 0x846, 0x849, 0x84A,
            0x8D0, 0x8D1, 0x8D2, 0x8D3, 0x8D4, 0x8D5, 0x8D6, 0x8D7, 0x8D8, 0x8D9, 0x8DA, 0x8DB, 0x8DC, 0x8DD, 0x8DE, 0x8DF};
        fprintf(f, "[部隊の調べ] 人の表(人: +06 +0E +18 +1A +30 +3C +3F):");
        if (pt) for (j5 = 0; j5 < sizeof(who) / sizeof(who[0]); j5++) {
            DWORD e = pt + who[j5] * 0x48;
            if (IsBadReadPtr((void *)e, 0x48)) break;
            {   char nm[48] = "?"; int nid = *(volatile short *)e;
                if (nid >= 0 && nid <= 0x8DD) {
                    const char *s = ((NameByIdFn)(g_base + A(0x5AE010)))((DWORD)nid);
                    if (s && !IsBadReadPtr(s, 1)) { WCHAR w[24]; int wl = MultiByteToWideChar(mod_lang() == 0 ? 932 : mod_lang() == 2 ? 950 : 1252, 0, s, -1, w, 23); if (wl > 0) { w[23] = 0; WideCharToMultiByte(CP_UTF8, 0, w, -1, nm, sizeof(nm), NULL, NULL); } }
                }
                fprintf(f, " %X(%s):%d,%d,%d,%d,%d,%02X,%02X", who[j5], nm, *(short *)(e + 6), *(short *)(e + 0xE), *(short *)(e + 0x18), *(short *)(e + 0x1A), *(short *)(e + 0x30), *(BYTE *)(e + 0x3C), *(BYTE *)(e + 0x3F));
            }
        }
        fprintf(f, "\r\n[部隊の調べ] モデルの管理 %08lX の配列の件数(0〜13):", mg);
        if (mg && !IsBadReadPtr((void *)(mg + 0x38), 0x38)) for (j5 = 0; j5 < 14; j5++) fprintf(f, " %ld", (long)rdw(mg + 0x38 + j5 * 4));
        fprintf(f, "、[9C3A18] = %08lX\r\n", rdw(g_base + A(0x9C3A18)));
        if (mg && !IsBadReadPtr((void *)(mg + 0x1C), 4)) {   /* 配列 4(1 件 0x200)の中身(+08 +0C +10 +14 +18 +1C) */
            DWORD a4 = rdw(mg + 0x1C), n4 = rdw(mg + 0x54), j6;
            static char lastB[6000];
            char b4[6000]; int L = 0;
            DWORD st = rdw(g_base + A(0x9DAE94));
            L += snprintf(b4 + L, sizeof(b4) - L, "配列 4 の中身(戦場 %d、番号: +08 +0C +10 +14 +18 +1C):", st ? *(short *)(st + 0x612) : -1);
            for (j6 = 0; j6 < n4 && j6 < 80 && L < (int)sizeof(b4) - 80; j6++) {
                DWORD e4 = a4 + j6 * 0x200;
                if (IsBadReadPtr((void *)e4, 0x20)) break;
                if (!rdw(e4 + 8) && !rdw(e4 + 0xC) && !rdw(e4 + 0x10)) continue;
                L += snprintf(b4 + L, sizeof(b4) - L, " %lu:%lX,%lX,%lX,%lX,%lX,%lX", j6, rdw(e4 + 8), rdw(e4 + 0xC), rdw(e4 + 0x10), rdw(e4 + 0x14), rdw(e4 + 0x18), rdw(e4 + 0x1C));
            }
            fprintf(f, "[部隊の調べ] %s\r\n", b4);
            if (strcmp(b4, lastB)) {   /* 変わった時は mod_log にも(戦場ごとに残す。1 行 900 バイトずつ) */
                int o = 0, ln = (int)strlen(b4);
                strcpy(lastB, b4);
                while (o < ln) { char c9[904]; int k9 = ln - o > 900 ? 900 : ln - o; memcpy(c9, b4 + o, k9); c9[k9] = 0; mod_log("[部隊の調べ] %s", c9); o += k9; }
            }
        }
    }
    fprintf(f, "[部隊の調べ] 随伴の人数の倍率を掛けた回数 武将 %lu(最後 %lu → %lu)/ 拠点 %lu(%lu → %lu)/ 遊撃 %lu(%lu → %lu)、人数の上限で減らした %lu 回(最後の人数 %lu)、兵でないので増やさなかった %lu 回\r\n",
        escCnt[0], escLast[0][0], escLast[0][1], escCnt[1], escLast[1][0], escLast[1][1], escCnt[2], escLast[2][0], escLast[2][1], escCapped, escAlive, escSkipNotSoldier);
    fprintf(f, "[部隊の調べ] 持ち主(人の番号): 部隊の数 / 出ている人数(TypeID の範囲) 随伴の書き換え 合計 %lu 回:", ecRewrittenCount);
    for (k = 0; k < n; k++) fprintf(f, " 0x%lX:%lu/%lu(%lu〜%lu)", own[k], nu[k], np[k], tmin[k], tmax[k]);
    fprintf(f, "\r\n");
}
static void army_status(FILE *f)
{
    officer_list(f);
    {   /* (177) 依頼などの表 [9C3BBC] + 番号 × 0x2C(256 件)を 16 進で(戦場の番号を探すため) */
        DWORD st = rdw(g_base + A(0x9C3BBC)), i, k;
        if (st && !IsBadReadPtr((void *)st, 256 * 0x2C)) {
            fprintf(f, "[依頼などの表] [9C3BBC] + 番号 × 0x2C:\r\n");
            for (i = 0; i < 256; i++) {
                const BYTE *e = (const BYTE *)(st + i * 0x2C);
                int nz = 0;
                for (k = 0; k < 0x2C; k++) if (e[k]) nz = 1;
                if (!nz) continue;
                fprintf(f, "  %3lu:", i);
                for (k = 0; k < 0x2C; k++) fprintf(f, "%s%02X", (k % 4) ? "" : " ", e[k]);
                fprintf(f, "\r\n");
            }
        }
    }
    LONG j, n = apN < AP_N ? apN : AP_N, st = apN < AP_N ? 0 : apN % AP_N;
    DWORD recs = rdw(g_base + A(0x9C3B8C)), map = rdw(g_base + A(0x9C3B58));
    fprintf(f, "[軍の顔ぶれの調べ] +3CC2D0 が呼ばれた %ld 回(古い順。何秒前 / 呼び出し元 / 戦いの種類 / 場面 / 武将の記録の番号(人の番号, Lv)):\r\n", apN);
    for (j = 0; j < n; j++) {
        LONG k2 = (st + j) % AP_N, q;
        fprintf(f, "  %lu 秒前 +%06lX 種類 %lu 場面 %lu:", (GetTickCount() - apLog[k2].t) / 1000, apLog[k2].ret, apLog[k2].bt, apLog[k2].sc);
        for (q = 0; q < 20; q++) {
            int id = apLog[k2].id[q];
            if (id < 0) continue;
            fprintf(f, " %d(%d, %d)", id, map ? *(volatile short *)(map + 0x1C + id * 2) : -1, recs ? *(volatile BYTE *)(recs + id * 0xD4 + 0x63) + 1 : -1);
        }
        fprintf(f, "\r\n");
    }
}
/* (164) +387806(コマンドで武将に経験値): rec = 武将の記録、v = 足す量 */
int __cdecl grow_cmd(DWORD rec, int v)
{
    double m;
    if (v <= 0) return v;
    xp_mark(rec);
    m = grow_factor(rec, 2);
    if (m != 1.0) { double r = v * m + 0.5; v = r > 999999.0 ? 999999 : (int)r; }
    return v;
}
void __cdecl exp_calc(DWORD off)
{
    DWORD t = rdw(g_base + A(0x9DAE94));
    volatile short *p;
    double r;
    if (!t || off > 0x498 || (cfg.expMul[0] == 1.0 && !cfg.expBatRand && cfg.growMul[0] == 1.0 && cfg.growMul[1] == 1.0)) return;
    p = (volatile short *)(t + off + 0x22);
    if (*p <= 0) return;
    {   int rid = *(volatile short *)(t + off + 0x1C);   /* (164) +0x1C = 武将の記録の番号 */
        if (rid >= 0 && rid <= 0x836) xp_hooked[rid] = 1;   /* (165) */
        r = *p * cfg.expMul[0] * exp_randFactor(cfg.expBatRand) * grow_factorId(rid, 1) + 0.5; }
    if (r > 32767.0) r = 32767.0;
    if (r < 0) r = 0;
    *p = (short)r;
    exp_calcCnt++;
}
/* (94→96) コマンドの表 [9DB38C] + 番号 × 0xDC(100 件、訓練・全軍特訓など)の +0xCC(武将の経験値)/ +0x84(プレイヤーの経験値)に
   倍率 ExpCommand × (1 ± ExpCommandRandom %) を掛けておく(ab_thread から 30 ミリ秒ごと)。表示も実際に入る量もこの値。
   こちらが書いた値と違っていたら、ゲームが新しく書いた元の値とみなして掛け直す。コマンドで経験値が入った 1 秒後に乱数を引き直す */
static DWORD exp_tabPtr, exp_tabW[100][2], exp_tabO[100][2], exp_rerollCnt;
static void exp_tables(void)
{
    DWORD t = rdw(g_base + A(0x9DB38C)), i, k;
    int rr = 0;
    static const DWORD offs[2] = {0xCC, 0x84};
    if (!t || (cfg.expMul[2] == 1.0 && !cfg.expCmdRand) || IsBadWritePtr((void *)t, 100 * 0xDC)) return;
    if (t != exp_tabPtr) { exp_tabPtr = t; memset(exp_tabW, 0xFF, sizeof(exp_tabW)); memset(exp_tabO, 0, sizeof(exp_tabO)); exp_tabSeen++; }
    if (exp_reroll && GetTickCount() - exp_cmdTick > 1000) { exp_reroll = 0; rr = 1; exp_rerollCnt++; }
    for (i = 0; i < 100; i++)
        for (k = 0; k < 2; k++) {
            volatile int *p = (volatile int *)(t + i * 0xDC + offs[k]);
            int v = *p;
            double r;
            if ((DWORD)v != exp_tabW[i][k]) {
                if (v <= 0 || v > 999999) continue;
                exp_tabO[i][k] = (DWORD)v;
            } else if (!rr || !exp_tabO[i][k]) continue;
            r = exp_tabO[i][k] * cfg.expMul[2] * exp_randFactor(cfg.expCmdRand) + 0.5;
            if (r > 999999.0) r = 999999.0;
            if (r < 0) r = 0;
            *p = (int)r;
            exp_tabW[i][k] = (DWORD)(int)r;
            exp_tabCnt++;
        }
}
/* (98) 報酬の表に倍率・乱数を掛けておく(コマンド = [9DB38C] + 番号 × 0xDC の +0x78 物資 / +0x7C 兵力 / +0x80 金、100 件、
   依頼 = [9DAEC4] + 種類 × 0x50 の +0x1C / +0x20 / +0x24、64 件)。exp_tables と同じく、こちらが書いた値と違えば元の値とみなして掛け直す。
   表示も実際に入る量もこの値。報酬が入った 1 秒後に乱数を引き直す */
static volatile DWORD rw_tick, rw_reroll;
typedef struct { DWORD ptrAddr, n, stride, off; DWORD ptr, W[100][3], O[100][3], cnt, seen; } RwTab;
static RwTab rw_tab[2] = {{0x9DB38C, 100, 0xDC, 0x78}, {0x9DAEC4, 64, 0x50, 0x1C}};
static DWORD rw_rerollCnt;
/* (107) 地域の損壊度・出撃枠 */
static DWORD td_cnt[2], td_lastT = 0xFFFFFFFF, sortie_cnt[2], sortie_site[5][2];
static int td_lastIn, td_lastOut, sortie_last = -1;
static DWORD td_seed = 0x2545F491;
static int ter_country(int t)
{
    DWORD tt = rdw(g_base + A(0x9DAED0)), recs = rdw(g_base + A(0x9C3B8C));
    int id;
    if (!tt || !recs || t < 0 || t > 23 || IsBadReadPtr((void *)(tt + t * 8), 2)) return -1;
    id = *(volatile short *)(tt + t * 8);
    if (id < 0 || id > 0x836 || IsBadReadPtr((void *)(recs + id * 0xD4 + 0x66), 1)) return -1;
    return *(volatile signed char *)(recs + id * 0xD4 + 0x66);
}
int __cdecl td_mul(int t, int amt, DWORD ret)
{
    int my, c, k, out;
    double lo, hi, r;
    rs_own(&my);
    c = ter_country(t);
    k = (c >= 0 && c == my) ? 0 : 1;
    if (cfg.cmdLog) {
        DWORD bt = rdw(g_base + A(0x9DAE94));
        char who[40];
        if (ret == 1) lstrcpyA(who, "侵攻"); else wsprintfA(who, "呼び出し元 +%lX", ret - g_base);
        mod_log("[損壊度] 地域 %d(%s、国 %d、今 %d)に %+d(%s、戦いの種類 %d)", t, k ? "他国" : "自国", c,
            (rdw(g_base + A(0x9DAED0)) && t >= 0 && t < 24) ? *(volatile BYTE *)(rdw(g_base + A(0x9DAED0)) + t * 8 + 5) : -1,
            amt, who, (bt && !IsBadReadPtr((void *)(bt + 0x640), 1)) ? *(volatile signed char *)(bt + 0x640) : -99);
    }
    if (amt <= 0) return amt;
    lo = cfg.tdMin[k]; hi = cfg.tdMax[k];
    if (lo == 1 && hi == 1) return amt;
    td_seed ^= td_seed << 13; td_seed ^= td_seed >> 17; td_seed ^= td_seed << 5;
    r = lo + (hi - lo) * ((td_seed & 0xFFFFFF) / (double)0x1000000);
    out = (int)(amt * r + 0.5);
    if (out < 0) out = 0;
    if (out > 255) out = 255;
    td_cnt[k]++; td_lastT = t; td_lastIn = amt; td_lastOut = out;
    return out;
}
/* (164) mode 1 = +43A2DB(攻める国の側、いつも 0)、2〜4 = +3F3F04 / +402BA1 / +48ED80(プレイヤーの国の側) */
int __cdecl sortie_stage(int t, int mode)
{
    typedef int (__cdecl *StageFn)(int);
    int st = ((StageFn)L_381FA0)(t), my, c, k = (mode >= 1 && mode <= 4) ? mode : 0;
    if (!cfg.sortieFix) return st;
    if (mode != 1) {
        rs_own(&my);
        c = ter_country(t);
        if (c >= 0 && c == my) { sortie_cnt[0]++; sortie_site[k][0]++; return st; }   /* 自分の国の地域を守る時は ゲームのまま減らす */
    }
    sortie_cnt[1]++; sortie_site[k][1]++; if (st) sortie_last = st;
    return 0;
}

/* (114) オートセーブ: 月の数([9DAE90]+0xF1A)が変わったら _qsPending を立てる(軍略の画面で hk_qsKey がクイックセーブさせる)。
   クイックセーブのファイル(QuickSave.dat)が新しくなったら、Savedata\ModAutoSave に日時付きで写し、Keep 個より古い物を消す。 */
static int as_lastMonth = -1, as_count;
static DWORD as_lastSave, as_copies, as_tick0, as_pendT, as_giveUp;
static FILETIME as_ft;
static char as_dir[MAX_PATH];
static void as_findDir(void)
{
    static const char *nm[3] = {"Shin Sangokumusou 7 Empires", "Dynasty Warriors 8 Empires", "Shin Sangokumusou 7 Empires TC"};
    typedef HRESULT (WINAPI *SHGF)(HWND, int, HANDLE, DWORD, LPSTR);
    char docs[MAX_PATH] = "";
    HMODULE sh = LoadLibraryA("shell32.dll");
    SHGF f = sh ? (SHGF)GetProcAddress(sh, "SHGetFolderPathA") : NULL;
    if (!f || f(NULL, 5 /* CSIDL_PERSONAL */, NULL, 0, docs) != 0) {
        const char *up = getenv("USERPROFILE");
        if (!up) return;
        wsprintfA(docs, "%s\\Documents", up);
    }
    wsprintfA(as_dir, "%s\\KoeiTecmo\\%s\\Savedata", docs, nm[g_ver >= 0 && g_ver <= 2 ? g_ver : 0]);
    mod_log("[オートセーブ] セーブのフォルダ: %s", as_dir);
}
static void as_backup(void)
{
    char src[MAX_PATH], dir[MAX_PATH], dst[MAX_PATH], pat[MAX_PATH];
    SYSTEMTIME st;
    WIN32_FIND_DATAA fd;
    HANDLE h;
    static char names[1000][64];
    int n = 0, i, j;
    wsprintfA(src, "%s\\QuickSave.dat", as_dir);
    wsprintfA(dir, "%s\\ModAutoSave", as_dir);
    CreateDirectoryA(dir, NULL);
    GetLocalTime(&st);
    wsprintfA(dst, "%s\\QuickSave_%04d%02d%02d_%02d%02d%02d_m%d.dat", dir, st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, as_lastMonth);
    if (!CopyFileA(src, dst, FALSE)) { mod_log("[オートセーブ] 控えを作れませんでした(%lu): %s", GetLastError(), dst); return; }
    as_copies++;
    mod_log("[オートセーブ] 控えを作りました: %s", dst);
    if (cfg.asKeep <= 0) return;
    wsprintfA(pat, "%s\\QuickSave_*.dat", dir);
    h = FindFirstFileA(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do { if (n < 1000) lstrcpynA(names[n++], fd.cFileName, 64); } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    for (i = 0; i < n; i++) for (j = i + 1; j < n; j++) if (lstrcmpA(names[i], names[j]) > 0) { char t[64]; lstrcpyA(t, names[i]); lstrcpyA(names[i], names[j]); lstrcpyA(names[j], t); }
    for (i = 0; i + cfg.asKeep < n; i++) {
        wsprintfA(pat, "%s\\%s", dir, names[i]);
        if (DeleteFileA(pat)) mod_log("[オートセーブ] 古い控えを消しました: %s", names[i]);
    }
}
/* (120) ソフトリセットのボタンが押された時の様子(争覇かどうかを見分ける値を探すため)。hk_softReset から呼ぶ */
static double wmapY = 81.0, wmapY2 = 75.0;   /* (123) 全体の地図の上 */
static float koDigY = 606.0f;               /* (123) K.O.COUNT の数字の縦 */
static double chainLX = 121.0, chainDY = 275.0; static float chainDX = 217.0f;   /* (123) 連撃数 */
static DWORD sr_rec[8][8], sr_recN;
void sr_note(DWORD root)
{
    DWORD *r = sr_rec[sr_recN++ & 7], a1 = g_base + A(0xA1F580), d, p;
    static DWORD lastT;
    DWORD now = GetTickCount();
    if (now - lastT < 1500) { sr_recN--; return; }   /* 押している間は 1 回だけ */
    lastT = now;
    r[0] = rdw(root);   /* 場面の物の vtable */
    if (r[0]) r[0] -= g_base;
    r[1] = rdw(a1 + 0x2C); r[2] = rdw(a1 + 0x30);
    d = rdw(g_base + A(0x9DAE90)); r[3] = d ? 1 : 0;
    r[4] = d ? (rdw(d + 0xF1A) & 0xFFFF) : 0xFFFF;
    p = rdw(g_base + A(0x9DAE84)); r[5] = p ? 1 : 0;
    r[6] = p ? (rdw(p + 0x2298) & 0xFFFF) : 0xFFFF;
    r[7] = d ? (rdw(d + 0xF1E) & 0xFF) : 0xFF;
}
static void as_tick(void)
{
    DWORD d, now = GetTickCount();
    WIN32_FILE_ATTRIBUTE_DATA fa;
    char src[MAX_PATH];
    int m;
    if (!cfg.asOn) return;
    if (!as_dir[0]) as_findDir();
    d = rdw(g_base + A(0x9DAE90));
    if (d && !IsBadReadPtr((void *)(d + 0xF1A), 2)) {
        m = *(volatile unsigned short *)(d + 0xF1A);
        if (as_lastMonth >= 0 && m != as_lastMonth) {
            as_count++;
            if (as_count >= cfg.asMonths) { as_count = 0; qsFrames = 0; qsWait = 90; qsPending = 1; as_pendT = now; mod_log("[オートセーブ] 月が変わりました(%d → %d)。軍略の画面でクイックセーブします。", as_lastMonth, m); }
        }
        as_lastMonth = m;
    }
    if (qsPending && now - as_pendT > 600000) { qsPending = 0; as_giveUp++; mod_log("[オートセーブ] 10 分たってもセーブできなかったので やめました"); }
    if (now - as_tick0 < 2000 || !as_dir[0]) return;
    as_tick0 = now;
    wsprintfA(src, "%s\\QuickSave.dat", as_dir);
    if (GetFileAttributesExA(src, GetFileExInfoStandard, &fa)) {
        if (as_ft.dwLowDateTime == 0 && as_ft.dwHighDateTime == 0) as_ft = fa.ftLastWriteTime;
        else if (CompareFileTime(&fa.ftLastWriteTime, &as_ft) != 0) {
            if (now - as_lastSave > 3000 || as_lastSave == 0) {
                as_ft = fa.ftLastWriteTime; as_lastSave = now;
                if (qsPending) { qsPending = 0; mod_log("[オートセーブ] クイックセーブができました(試した %lu 回目まで)", qsFired); }
                if (cfg.asKeep > 0) as_backup();
            }
        }
    }
}

static void cp_apply(void)
{
    DWORD t;
    int i;
    if (!cp_n) return;
    t = rdw(g_base + A(0x9D0D5C));
    if (!t || IsBadWritePtr((void *)t, 0x400)) return;
    if (t != cp_ptr) { cp_ptr = t; for (i = 0; i < cp_n; i++) cp_tab[i].seen = 0; }
    if (cp_amIdx >= 0 && cp_amHi > cp_amLo && GetTickCount() - cp_amTick > 3000) {   /* (113) 3 秒ごとに 同盟の期間を引き直す(結ぶたびに違う月数になる) */
        cp_amTick = GetTickCount();
        cp_amSeed ^= cp_amSeed << 13; cp_amSeed ^= cp_amSeed >> 17; cp_amSeed ^= cp_amSeed << 5;
        cp_tab[cp_amIdx].val = (cp_amLo + (int)(cp_amSeed % (DWORD)(cp_amHi - cp_amLo + 1))) * 1000;
    }
    for (i = 0; i < cp_n; i++) {
        volatile int *q = (volatile int *)(t + cp_tab[i].off);
        if (*q != cp_tab[i].val) {
            if (!cp_tab[i].seen) { cp_tab[i].orig = *q; cp_tab[i].seen = 1; }
            *q = cp_tab[i].val; cp_writes++;
        }
        else if (!cp_tab[i].seen) { cp_tab[i].orig = *q; cp_tab[i].seen = 1; }
    }
}

static void cmd_tables(void)
{
    DWORD t, i, k;
    if (!cfg.cmdLog && !cmdCostOn) return;
    t = rdw(g_base + A(0x9DB38C));
    if (!t || IsBadWritePtr((void *)t, 100 * 0xDC)) return;
    if (t != cmd_tabPtr) {
        cmd_tabPtr = t;
        for (i = 0; i < 100; i++) {
            for (k = 0; k < 3; k++) cmd_orig[i][k] = *(int *)(t + i * 0xDC + 8 + k * 4);
            cmd_orig[i][3] = *(signed char *)(t + i * 0xDC + 0x6C);
        }
        if (cfg.cmdLog) mod_log("[コマンド] 表を見つけました(%08lX)", t);
    }
    for (i = 0; i < 100; i++)   /* 元の値: こちらが書いた値と違う時は ゲームの値として控える(表を見つけた時はまだ空のことがある) */
        for (k = 0; k < 3; k++) {
            int v = *(volatile int *)(t + i * 0xDC + 8 + k * 4);
            if (!cmdCostSet[i] || cmdCost[i][k] < 0 || v != cmdCost[i][k]) cmd_orig[i][k] = v;
        }
    if (cmdCostOn)
        for (i = 0; i < 100; i++) {
            if (!cmdCostSet[i]) continue;
            for (k = 0; k < 3; k++) {
                volatile int *p = (volatile int *)(t + i * 0xDC + 8 + k * 4);
                if (cmdCost[i][k] >= 0 && *p != cmdCost[i][k]) { *p = cmdCost[i][k]; cmd_writes++; }
            }
            if (*(volatile signed char *)(t + i * 0xDC + 0x6C) == 1) { *(volatile signed char *)(t + i * 0xDC + 0x6C) = 2; cmd_typeFix++; }   /* 1 = 表のコストを使わない種類 → 2(両方) */
        }
    if (cfg.cmdLog) {
        DWORD seq = cmdSeq;
        if (seq - cmd_logged > 16) cmd_logged = seq - 16;
        while (cmd_logged != seq) {
            DWORD *e = &cmdRing[(cmd_logged & 15) * 8], n = e[0];
            BYTE *r = (n < 100) ? (BYTE *)(t + n * 0xDC) : NULL;
            char rs[200] = "";
            if (r) wsprintfA(rs, "種類 +01=%d / +00=%d、コスト(種類 %d・%d)物資 %d 兵力 %d 金 %d", (signed char)r[1], r[0], (signed char)r[0x6C], (signed char)r[0x6D],
                *(int *)(r + 8), *(int *)(r + 0xC), *(int *)(r + 0x10));
            if (e[4] == 1)
                mod_log("[外交] 申し込み 番号 %lu(外交の種類 %ld)| %s", n, (long)e[5], rs);
            else if (e[4] == 2)
                mod_log("[外交] 返事 番号 %lu(外交の種類 %ld): %s%s", n, (long)e[5], e[1] ? "成功" : "失敗", (int)e[3] >= 0 ? "(成功率の設定で決めた)" : "");
            else if (r)
                mod_log("[コマンド] 番号 %lu: %s%s(呼び出し元 +%lX)| %s、報酬 %d / %d / %d(対象 %d)、+A0=%d +A4=%d +D4=%d +D8=%d",
                    n, e[1] ? "成功" : "失敗", (int)e[3] >= 0 ? "(成功率の設定で決めた)" : "", e[2] - g_base, rs,
                    *(int *)(r + 0x78), *(int *)(r + 0x7C), *(int *)(r + 0x80), *(int *)(r + 0x74),
                    *(int *)(r + 0xA0), *(int *)(r + 0xA4), *(int *)(r + 0xD4), *(int *)(r + 0xD8));
            else mod_log("[コマンド] 番号 %lu: %s(呼び出し元 +%lX)", n, e[1] ? "成功" : "失敗", e[2] - g_base);
            cmd_logged++;
        }
    }
}

static void rw_tables(void)
{
    int c, rr = 0;
    if (!cfg.rwOn[0] && !cfg.rwOn[1]) return;
    if (rw_reroll && GetTickCount() - rw_tick > 1000) { rw_reroll = 0; rr = 1; rw_rerollCnt++; }
    for (c = 0; c < 2; c++) {
        RwTab *T = &rw_tab[c];
        DWORD t = rdw(g_base + A(T->ptrAddr)), i, k;
        if (!cfg.rwOn[c] || !t || IsBadWritePtr((void *)t, T->n * T->stride)) continue;
        if (t != T->ptr) { T->ptr = t; memset(T->W, 0xFF, sizeof(T->W)); memset(T->O, 0, sizeof(T->O)); T->seen++; }
        for (i = 0; i < T->n; i++)
            for (k = 0; k < 3; k++) {
                volatile int *p = (volatile int *)(t + i * T->stride + T->off + k * 4);
                int v = *p;
                double r;
                if ((DWORD)v != T->W[i][k]) {
                    if (v <= 0 || v > 999999) { T->W[i][k] = 0xFFFFFFFF; T->O[i][k] = 0; continue; }
                    T->O[i][k] = (DWORD)v;
                } else if (!rr || !T->O[i][k]) continue;
                if (cfg.rwMul[c][k] == 1.0 && !cfg.rwRnd[c][k]) continue;
                r = T->O[i][k] * cfg.rwMul[c][k] * exp_randFactor(cfg.rwRnd[c][k]) + 0.5;
                if (r > 999999.0) r = 999999.0;
                if (r < 0) r = 0;
                *p = (int)r;
                T->W[i][k] = (DWORD)(int)r;
                T->cnt++;
            }
    }
}
/* (97) 争覇モード: 自分の資源の記録(+3CDC00 と同じ選び方)。国に所属していれば [9DAE78] + 国 × 0xE4 + 0x18、
   武将の記録 +0x65 が 9 なら 武将の記録 +0x18。*country = 国の番号(無ければ -1) */
static DWORD rs_own(int *country)
{
    DWORD pi = rdw(g_base + A(0x9DAE84)), recs = rdw(g_base + A(0x9C3B8C)), ct = rdw(g_base + A(0x9DAE78)), rec;
    int id, c;
    *country = -1;
    if (!pi || !recs || IsBadReadPtr((void *)(pi + 0x2298), 2)) return 0;
    id = *(volatile short *)(pi + 0x2298);
    if (id < 0 || id > 0x836) return 0;
    rec = recs + id * 0xD4;
    if (IsBadReadPtr((void *)rec, 0xD4)) return 0;
    c = *(volatile signed char *)(rec + 0x66);
    if (c >= 0 && c <= 0x27) *country = c;
    if (*(volatile BYTE *)(rec + 0x65) == 9) return rec + 0x18;
    return (ct && *country >= 0) ? ct + *country * 0xE4 + 0x18 : 0;
}
/* (98) 毎月の収入(hk_income から、国ごと)。res = その国の資源の記録、d = 足す量(物資 / 兵力 / 金) */
static DWORD inc_cnt[2];
static long inc_in[2][3], inc_out[2][3];
void __cdecl income_mul(DWORD res, int *d)
{
    int oc, c, k;
    DWORD own = rs_own(&oc);
    c = (res && res == own) ? 2 : 3;
    if (!cfg.rwOn[c] || IsBadWritePtr(d, 12)) return;
    inc_cnt[c - 2]++;
    for (k = 0; k < 3; k++) {
        double r;
        inc_in[c - 2][k] += d[k];
        if (d[k] > 0) {
            r = d[k] * cfg.rwMul[c][k] * exp_randFactor(cfg.rwRnd[c][k]) + 0.5;
            if (r > 999999.0) r = 999999.0;
            if (r < 0) r = 0;
            d[k] = (int)r;
        }
        inc_out[c - 2][k] += d[k];
    }
}
/* (97) 資源の上限: 30 ミリ秒ごとに 40 か国の記録(と 自分の記録)の 物資 / 兵力 / 金 を上限で止める */
static DWORD rs_capCnt[2][3];
static void rs_caps(void)
{
    DWORD ct, own, c;
    int oc, j;
    if (!cfg.rsCapOn) return;
    ct = rdw(g_base + A(0x9DAE78));
    own = rs_own(&oc);
    if (ct && !IsBadWritePtr((void *)ct, 0x28 * 0xE4))
        for (c = 0; c < 0x28; c++) {
            DWORD r = ct + c * 0xE4 + 0x18;
            int a = (r == own) ? 0 : 1;
            for (j = 0; j < 3; j++) {
                volatile int *p = (volatile int *)(r + j * 4);
                int cap = cfg.rsCap[a][j];
                if (cap && *p > cap) { *p = cap; rs_capCnt[a][j]++; }
            }
        }
    if (own && (!ct || own < ct || own >= ct + 0x28 * 0xE4) && !IsBadWritePtr((void *)own, 12))
        for (j = 0; j < 3; j++) {
            volatile int *p = (volatile int *)(own + j * 4);
            int cap = cfg.rsCap[0][j];
            if (cap && *p > cap) { *p = cap; rs_capCnt[0][j]++; }
        }
}
/* (97) 資源を足す関数の入口から(hooks.S の hk_rs*)。自分の記録に増える分を、呼び出し元ごとに数え、最近の 16 件を覚える */
typedef struct { DWORD caller, type, cnt; long sum, last; } RsCaller;
static RsCaller rs_callers[40];
static struct { DWORD t, caller, type; long v[3]; } rs_recent[16];
static DWORD rs_recentN, rs_logCnt;
void __cdecl rs_log(DWORD type, DWORD ret, DWORD dst, DWORD amt)
{
    int oc, k;
    long v[3] = {0, 0, 0};
    DWORD own = rs_own(&oc), caller = ret - g_base;
    if (!dst || dst != own) return;
    if ((type == 3 || (int)amt > 0) && (cfg.rwOn[0] || cfg.rwOn[1])) { rw_tick = GetTickCount(); rw_reroll = 1; }   /* (98) 報酬が入ったら 1 秒後に表の乱数を引き直す */
    rs_logCnt++;
    if (type == 3) { if (IsBadReadPtr((void *)amt, 12)) return; v[0] = *(int *)amt; v[1] = *(int *)(amt + 4); v[2] = *(int *)(amt + 8); }
    else v[type] = (long)(int)amt;
    k = (int)(rs_recentN++ % 16);
    rs_recent[k].t = GetTickCount(); rs_recent[k].caller = caller; rs_recent[k].type = type;
    rs_recent[k].v[0] = v[0]; rs_recent[k].v[1] = v[1]; rs_recent[k].v[2] = v[2];
    for (k = 0; k < 40; k++) {
        if (!rs_callers[k].cnt) { rs_callers[k].caller = caller; rs_callers[k].type = type; }
        if (rs_callers[k].caller == caller && rs_callers[k].type == type) {
            rs_callers[k].cnt++; rs_callers[k].last = v[0] + v[1] + v[2]; rs_callers[k].sum += rs_callers[k].last;
            break;
        }
    }
}
static void setup_features(void)
{
    static const BYTE b_steal[] = {0xE8, 0xB9, 0x96, 0xFA, 0xFF, 0x84, 0xC0, 0x75, 0xE4};
    static const BYTE b_mp1[] = {0x75, 0x0D, 0x38, 0x5E, 0x10, 0x74, 0x08, 0x89, 0x46, 0x0C, 0x88, 0x5E, 0x10, 0xEB, 0x16};
    static const BYTE b_mp2[] = {0x8B, 0x46, 0x08, 0x40, 0x25, 0x01, 0x00, 0x00, 0x80};
    static const BYTE b_mp3[] = {0x79, 0x05, 0x48, 0x83, 0xC8, 0xFE, 0x40, 0x89, 0x46, 0x0C, 0x89, 0x46, 0x08};
    static BYTE b_mp4[] = {0x8B, 0x15, 0, 0, 0, 0};
    static const BYTE b_sl1[] = {0xFF, 0xD0};
    static const BYTE b_sl2[] = {0xD8, 0x4C, 0x24, 0x10, 0xD9, 0x5C, 0x24, 0x10};
    static const BYTE b_sl3[] = {0x80, 0xBF, 0x08, 0x03, 0x00, 0x00, 0x00};
    static const BYTE b_ecReg[] = {0x51, 0x3D, 0x58, 0x02, 0x00, 0x00};
    static const BYTE b_ecBS[] = {0x8B, 0x44, 0x24, 0x30, 0x83, 0x7C, 0xF0, 0x04, 0x00};
    static const BYTE b_ecBM[] = {0x8B, 0xC2, 0xD1, 0xE8, 0x25, 0x55, 0x55, 0x55, 0x55};
    static const BYTE b_prolog[] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8};
    static const BYTE b_ltFull[] = {0x83, 0xFD, 0x5A, 0x72, 0xF1};
    static const BYTE b_cgDiv[] = {0xDA, 0x74, 0x24, 0x10, 0xF7, 0xF6};
    static const BYTE b_cgDraw[] = {0x8B, 0x03, 0x8B, 0x50, 0x08};
    static const BYTE b_cgPart[] = {0x8B, 0x4C, 0x24, 0x0C, 0x89, 0x44, 0x24, 0x10};
    /* 0x9D08A0〜0x9D08C7: push ebp / mov ebp,esp / fld1 / push ebx / mov ebx,[ebp+8] / mov eax,[ebx+20] /
       mov eax,[eax+ecx*4] / mov edx,[ebx+24] / push esi / mov esi,eax / shr eax,10 / push edi /
       lea edi,[edx+eax*4] / mov eax,[ebp+C] / and esi,F / cmp word ptr [edi],0 / jnz */
    static const BYTE b_motion1[] = {0x55, 0x8B, 0xEC, 0xD9, 0xE8, 0x53, 0x8B, 0x5D, 0x08, 0x8B, 0x43, 0x20, 0x8B, 0x04, 0x88};
    static const BYTE b_motion2[] = {0x8B, 0x53, 0x24, 0x56, 0x8B, 0xF0, 0xC1, 0xE8, 0x10, 0x57, 0x8D, 0x3C, 0x82, 0x8B, 0x45};
    static const BYTE b_motion3[] = {0x0C, 0x83, 0xE6, 0x0F, 0x66, 0x83, 0x3F, 0x00, 0x75, 0x3B};
    static const BYTE b_badId1[] = {0x8D, 0x88, 0xD4, 0xFE, 0xFF, 0xFF, 0x81, 0xF9, 0x95, 0x00, 0x00, 0x00};
    static const BYTE b_badId2[] = {0x3D, 0x96, 0x00, 0x00, 0x00, 0x72, 0x06};
    static const BYTE b_badId3[] = {0x33, 0xC0, 0x8B, 0x40, 0x28, 0xC3};
    static const BYTE b_rec1[] = {0x8B, 0x73, 0x08, 0x8B, 0x46, 0x10, 0xE8, 0x7F, 0xC2, 0xF8, 0xFF};
    static const BYTE b_rec2[] = {0x3D, 0x37, 0x09, 0x00, 0x00};
    static const BYTE b_rec3[] = {0x77, 0x0D, 0x8D, 0x14, 0xC0, 0xA1};
    static const BYTE b_rec5[] = {0x8D, 0x04, 0xD0, 0xEB, 0x02, 0x33, 0xC0, 0x0F, 0xBF, 0x40, 0x0E};
    BYTE b_rec4[4];
    static const BYTE b_rd1[] = {0xE8, 0x86, 0xAA, 0xFF, 0xFF};                                 /* call FUN_00dab7e0 */
    static const BYTE b_rdEdi[] = {0x8B, 0xBC, 0x86, 0xDC, 0x00, 0x00, 0x00};                   /* mov edi,[esi+eax*4+DC] */
    static const BYTE b_rd2[] = {0xE8, 0xE9, 0xA9, 0xFF, 0xFF, 0x8B, 0x54, 0x24, 0x10};         /* call / mov edx,[esp+10] */
    static const BYTE b_rdEsi[] = {0x8B, 0xB4, 0x82, 0xDC, 0x00, 0x00, 0x00};                   /* mov esi,[edx+eax*4+DC] */
    static const BYTE b_rd3[] = {0xE8, 0x96, 0xA9, 0xFF, 0xFF, 0x8B, 0x54, 0x24, 0x10};
    static const BYTE b_rdEbx[] = {0x8B, 0x9C, 0x82, 0xDC, 0x00, 0x00, 0x00};                   /* mov ebx,[edx+eax*4+DC] */
    static const BYTE b_row2[] = {0x8B, 0x4B, 0x0C, 0x8B, 0x53, 0x08, 0x55};                    /* mov ecx,[ebx+C] / mov edx,[ebx+8] / push ebp */
    static const BYTE b_row3[] = {0x8B, 0xAC, 0x88, 0xDC, 0x00, 0x00, 0x00};                    /* mov ebp,[eax+ecx*4+DC] */
    static const BYTE b_row4[] = {0x89, 0x74, 0x24, 0x10, 0x85, 0xED, 0x0F, 0x84};              /* mov [esp+10],esi / test ebp,ebp / jz */
    BYTE b_row1[5] = {0xA1};
    static const BYTE b_hp1[] = {0xE8, 0x78, 0x69, 0xFF, 0xFF};        /* call FUN_00f27a20 */
    static const BYTE b_hp2[] = {0x80, 0x7C, 0x24, 0x1F, 0x00};        /* cmp byte ptr [esp+1F],0(本体か) */
    static const BYTE b_hp3[] = {0xD9, 0x44, 0x24, 0x48};              /* fld dword ptr [esp+48](最大HP) */
    static const BYTE b_dmg1[] = {0x83, 0xEC, 0x08, 0x3D, 0x96, 0x00, 0x00, 0x00};              /* sub esp,8 / cmp eax,96 */
    static const BYTE b_dmg3[] = {0x8D, 0x0C, 0xC5, 0x00, 0x00, 0x00, 0x00, 0x2B, 0xC8, 0x8D, 0x8C, 0xCA, 0x80, 0x5B, 0x07, 0x00};
    BYTE b_dmg2[6] = {0x8B, 0x15};                                                             /* mov edx,[DAT_011839e0] */
    BYTE b_bn1[5] = {0xA1}, b_bn2[6] = {0xD9, 0x05}, b_bn3[6] = {0xD9, 0x05}, b_bn4[6] = {0xD9, 0x05}, b_bn5[6] = {0xD9, 0x05};
    static const BYTE b_bn6[] = {0x8B, 0x0D};
    BYTE b_tk1[6] = {0xDC, 0x05}, b_tk2[6] = {0xDC, 0x05}, b_tk4[6] = {0xD9, 0x05};
    BYTE b_fr1[6] = {0xDC, 0x05}, b_fr2[6] = {0xD9, 0x05}, b_fr3[6] = {0xD9, 0x05};
    BYTE b_sg[6] = {0xDC, 0x35};                                                                /* fdiv qword ptr [DAT_010603e0](1000.0) */
    BYTE b_sgl[6] = {0xDD, 0x05};                                                               /* fld qword ptr [DAT_010603e0](1000.0) */
    static const BYTE b_tk3[] = {0x25, 0x00, 0x00, 0x40, 0x00};
    BYTE b_ecMem[7] = {0x8B, 0x04, 0x85};
    DWORD disp = g_base + A(0x9C5DB0);
    Feature *f;
    int escortNeeded, rw, brw, rrw;
    static const DWORD pct[5] = {0, 30, 50, 70, 100};

    memcpy(b_ecMem + 3, &disp, 4);
    disp = g_base + A(0x84F97C); memcpy(b_bn1 + 1, &disp, 4);   /* DAT_0100f97c */
    disp = g_base + A(0x8A1F48); memcpy(b_tk1 + 2, &disp, 4);   /* DAT_01061f48 */
    disp = g_base + A(0x8534C8); memcpy(b_tk4 + 2, &disp, 4);   /* DAT_010134c8 */
    disp = g_base + A(0x8A15B8); memcpy(b_fr1 + 2, &disp, 4);   /* DAT_010615b8 */
    disp = g_base + A(0x85AD20); memcpy(b_fr2 + 2, &disp, 4);   /* DAT_0101ad20 */
    disp = g_base + A(0x8A1BB0); memcpy(b_fr3 + 2, &disp, 4);   /* DAT_01061bb0 */
    disp = g_base + A(0x8A1F40); memcpy(b_tk2 + 2, &disp, 4);   /* DAT_01061f40 */
    disp = g_base + A(0x8A079C); memcpy(b_bn2 + 2, &disp, 4);   /* DAT_0106079c */
    disp = g_base + A(0x8A0280); memcpy(b_bn3 + 2, &disp, 4);   /* DAT_01060280 */
    disp = g_base + A(0x8A0774); memcpy(b_bn4 + 2, &disp, 4);   /* DAT_01060774 */
    disp = g_base + A(0x8A0280); memcpy(b_bn5 + 2, &disp, 4);
    disp = g_base + A(0x8A03E0); memcpy(b_sg + 2, &disp, 4); memcpy(b_sgl + 2, &disp, 4);   /* DAT_010603e0 = 1000.0(double、453か所で共有なので数値そのものは変えない) */
    disp = g_base + A(0x9C39E0);
    memcpy(b_dmg2 + 2, &disp, 4);
    memcpy(b_mp4 + 2, &disp, 4);              /* mov edx,[DAT_011839e0] */
    disp = g_base + A(0x9C3A28);                 /* mov eax,[DAT_01183a28](描画の表) */
    memcpy(b_row1 + 1, &disp, 4);
    disp = g_base + A(0x9C3BDC);                 /* mov eax,[DAT_01183bdc](武将の記録の表) */
    memcpy(b_rec4, &disp, 4);

    /* 1. 横取りパッチ */
    stThreshold = (DWORD)cfg.stealThreshold;
    f = add_feature("横取りパッチ v4", cfg.stealPatch != 0);
    add_site(f, "+77B6B2", 0x77B6B2, 9, b_steal, hk_steal, &R_steal);

    /* 2. 随伴の制御 */
    rw = cfg.enemyEscortRewrite && cfg.nSquad > 0;
    brw = cfg.baseEscortRewrite && cfg.nBaseSquad > 0;
    rrw = cfg.roamingEscortRewrite && cfg.nRoamSquad > 0;
    if (cfg.enemyEscortRewrite && cfg.nSquad <= 0) mod_log("[情報] SquadId が空か不正なので、敵随伴の書き換えはしません。");
    if (cfg.baseEscortRewrite && cfg.nBaseSquad <= 0) mod_log("[情報] BaseSquadId が空か不正なので、拠点兵長の随伴の書き換えはしません。");
    if (cfg.roamingEscortRewrite && cfg.nRoamSquad <= 0) mod_log("[情報] RoamingSquadId が空か不正なので、遊撃隊長の随伴の書き換えはしません。");
    ecMasterEnabled = 1;
    ecAllyEscortEnabled = cfg.allyEscort ? 1 : 0;
    ecEnemyEscortEnabled = cfg.enemyEscort ? 1 : 0;
    ecRewriteEnabled = rw ? 1 : 0;
    ecRewriteListCount = rw ? (DWORD)cfg.nSquad : 0;
    if (rw) memcpy(ecRewriteList, cfg.squad, sizeof(DWORD) * cfg.nSquad);
    ecBaseRewriteEnabled = brw ? 1 : 0;
    ecBaseRewriteListCount = brw ? (DWORD)cfg.nBaseSquad : 0;
    if (brw) memcpy(ecBaseRewriteList, cfg.baseSquad, sizeof(DWORD) * cfg.nBaseSquad);
    ecRoamRewriteEnabled = rrw ? 1 : 0;
    ecRoamRewriteListCount = rrw ? (DWORD)cfg.nRoamSquad : 0;
    if (rrw) memcpy(ecRoamRewriteList, cfg.roamSquad, sizeof(DWORD) * cfg.nRoamSquad);
    ecEnemyLinkedPercent = pct[cfg.enemyLinkedZakoLevel];
    /* (202) 随伴の兵の登録を止める方式(EnemyLinkedZakoLevel 1〜3)は、止めた部隊の印だけが地図に残る(謎の武将の印が大量)。
       代わりに 部隊の人数そのもの(+76672F の esc_size)に 30 / 50 / 70 % を掛ける。0 は EnemyEscort=0(随伴を出さない)と同じにする */
    if (cfg.enemyEscort && cfg.enemyLinkedZakoLevel < 4) {
        if (cfg.enemyLinkedZakoLevel == 0) { cfg.enemyEscort = 0; ecEnemyEscortEnabled = 0; mod_log("[設定] EnemyLinkedZakoLevel=0 は 敵の武将の随伴を出さない(EnemyEscort=0 と同じ)にします"); }
        else { escMul[0] *= pct[cfg.enemyLinkedZakoLevel] / 100.0; mod_log("[設定] EnemyLinkedZakoLevel=%d は 敵の武将の随伴の人数を ×%.2f にします(登録を止める方式はやめました)", cfg.enemyLinkedZakoLevel, escMul[0]); }
        ecEnemyLinkedPercent = 100; cfg.enemyLinkedZakoLevel = 4;
    }
    escortNeeded = !cfg.allyEscort || !cfg.enemyEscort || rw || brw || rrw || cfg.enemyLinkedZakoLevel < 4;
    f = add_feature("随伴の制御 v5", escortNeeded || raidNoZako);
    add_site(f, "+7891A0", 0x7891A0, 6, b_ecReg, hk_ecReg, &R_ecReg);
    add_site(f, "+770F34", 0x770F34, 7, b_ecMem, hk_ecMember, &R_ecMember);
    add_site(f, "+6DA010", 0x6DA010, 9, b_ecBS, hk_ecBudgetSkip, &R_ecBudgetSkip);
    add_site(f, "+6DA1A4", 0x6DA1A4, 9, b_ecBM, hk_ecBudgetMember, &R_ecBudgetMember);

    /* 3. 固有武将の表示上限 */
    pbToA = (DWORD)cfg.uniqueModelBoxes; pbToB = 0; pbToN = 0;
    f = add_feature("固有武将の表示上限", cfg.uniqueModelBoxes != 0);
    add_site(f, "+659AF0", 0x659AF0, 6, b_prolog, hk_umb, &R_umb);

    /* 4. 読み込みの表の守り */
    ltMinFree = (DWORD)cfg.loadTableGuardMinFree;
    f = add_feature("読み込みの表の守り", cfg.loadTableGuard != 0);
    add_site(f, "+657480", 0x657480, 6, b_prolog, hk_ltWait, &R_ltWait);
    add_site(f, "+5D9ADB", 0x5D9ADB, 5, b_ltFull, hk_ltFull, NULL);

    /* 4d. (362) 軍の AI の秘計の 序盤 / 後半の境目 */
    f = add_feature("大規模秘計の時間", lsAfter >= 0);
    {   static const BYTE b_ls[] = {0x39, 0x51, 0x44, 0x1A, 0xC0};
        add_site(f, "+786E42", 0x786E42, 5, b_ls, hk_lsThr, &R_lsThr); }
    {   static const BYTE b_l1[] = {0x8B, 0x86, 0x2C, 0x03, 0x00, 0x00}, b_l2[] = {0x89, 0xB0, 0x2C, 0x03, 0x00, 0x00}, b_l3[] = {0x8B, 0x4C, 0x24, 0x28, 0x85, 0xC9};
        f = add_feature("大規模秘計の間隔", lsIv >= 0 || lsProbe);   /* (363) 軍の AI が秘計を考える間隔(秒) */
        add_site(f, "+786BFD", 0x786BFD, 6, b_l1, hk_lsIv1, &R_lsIv1);
        add_site(f, "+786CEB", 0x786CEB, 6, b_l2, hk_lsIv2, &R_lsIv2);
        add_site(f, "+786F9D", 0x786F9D, 6, b_l3, hk_lsPick, &R_lsPick); }

    {   /* (378) AI が秘計を使えるか +76E240 の中、+76E2C3: 拠点の数の条件 = 定義 +0x2A × 5 ÷ 2(プレイヤーの軍は × 1)。
           lea eax,[ecx+ecx*4] / shr edx,8 / shr eax,1(8 バイト)を ls_baseNeed(軍 [ebx+0x40], 数) に */
        static const BYTE b_bn[] = {0x8D, 0x04, 0x89, 0xC1, 0xEA, 0x08, 0xD1, 0xE8};
        f = add_feature("AI の秘計の拠点の数の条件", lsBaseMul[0] >= 0 || lsBaseMul[1] >= 0);
        add_site(f, "+76E2C3", 0x76E2C3, 8, b_bn, hk_lsBase, &R_lsBase); }
    {   /* (380) 軍の AI の秘計の判断(+786BA0)で 分類 6(表 [9C3BD0]+秘計×0x18 の +4、大規模秘計)の時だけ +786F4C call +6CEF30(武将)= 戦況の条件
           (両軍の拠点の数・武将の数の比など)。偽なら選ばない → 序盤は使えない。LargeStratagemIgnoreSituation で 真に */
        static const BYTE b_si[] = {0xE8, 0xDF, 0x7F, 0xF4, 0xFF};
        L_6CEF30 = g_base + A(0x6CEF30);
        f = add_feature("大規模秘計の戦況の条件を外す", (lsSitIgn[0] || lsSitIgn[1] || lsProbe) && L_6CEF30 != g_base);
        add_site(f, "+786F4C", 0x786F4C, 5, b_si, hk_lsSit, &R_lsSit); }

    /* 4c. (362) 戦場の曲(初期設定曲): [StageRule] Bgm番号 */
    f = add_feature("戦場の曲", sbOn != 0 || bgProbe);   /* (363) 曲を鳴らす +32D720 の入口で */
    add_site(f, "+32D720", 0x32D720, 6, b_prolog, hk_bgPlay, &R_bgPlay);
    {   static const BYTE b_s0[] = {0x8B, 0x76, 0x04, 0x81, 0xFE, 0x96, 0x00, 0x00, 0x00}, b_s1[] = {0x8B, 0x70, 0x04, 0xD9, 0x5C, 0x24, 0x18}, b_s2[] = {0x8B, 0x86, 0x40, 0x03, 0x00, 0x00};
        add_site(f, "+7217C4", 0x7217C4, 9, b_s0, hk_bgS0, &R_bgS0);
        add_site(f, "+72145B", 0x72145B, 7, b_s1, hk_bgS1, &R_bgS1);
        add_site(f, "+721A3E", 0x721A3E, 6, b_s2, hk_bgS2, &R_bgS2); }
    {   static const BYTE b_bn[] = {0x8D, 0x88, 0x44, 0xFD, 0xFF, 0xFF};
        f = add_feature("曲名の調べ", bgProbe);
        add_site(f, "+5AD940", 0x5AD940, 6, b_bn, hk_bgName, &R_bgName); }

    /* (375) [Debug] ItemProbe=1: 物を置く +66E600(アイテムの番号 [esp+4])・物を作る +65DB60(ecx = 種類、0x7A〜0x7E = アイテム・箱)を DW8E_ItemProbe.txt に。
       武将の武器の箱が どこから出て どの武器の番号を持つかを調べる */
    {   static const BYTE b_ip[] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8}, b_op[] = {0x53, 0x8B, 0x5C, 0x24, 0x08, 0x57};
        itProbe = GetPrivateProfileIntA("Debug", "ItemProbe", 0, g_ini) != 0;
        f = add_feature("アイテム・箱の調べ", itProbe);
        add_site(f, "+66E600", 0x66E600, 6, b_ip, hk_itProbe, &R_itProbe);
        add_site(f, "+65DB60", 0x65DB60, 6, b_op, hk_obProbe, &R_obProbe); }

    /* 4b. (355) 動きのパックの表(90 件)を大きくする: 登録 +5D9A60 / 外す +5D99D0 を DLL の表で行う(印 R+0x3D90 はゲームのまま使う) */
    if (cfg.loadTableSize > 90 && cfg.loadTableSize <= 1344) ltExtCap = (DWORD)cfg.loadTableSize; else ltExtCap = 0;
    f = add_feature("読み込みの表の拡張", ltExtCap != 0);
    {   static const BYTE b_ltReg[] = {0x53, 0x8B, 0x5C, 0x24, 0x08, 0x55}, b_ltUnreg[] = {0x53, 0x56, 0x8B, 0x74, 0x24, 0x0C};
        add_site(f, "+5D9A60", 0x5D9A60, 6, b_ltReg, hk_ltReg, NULL);
        add_site(f, "+5D99D0", 0x5D99D0, 6, b_ltUnreg, hk_ltUnreg, NULL); }

    /* 5. クラッシュの守り(3つは別々に入れ切りできる) */
    f = add_feature("クラッシュの守り(0での割り算)", cfg.crashGuardDivZero != 0);
    add_site(f, "+7FB6B8", 0x7FB6B8, 6, b_cgDiv, hk_cgDiv, &R_cgDiv);
    f = add_feature("クラッシュの守り(描画の物体)", cfg.crashGuardBadDraw != 0);
    add_site(f, "+5F0E59", 0x5F0E59, 5, b_cgDraw, hk_cgDraw, &R_cgDraw);
    add_site(f, "+5F0E6F", 0x5F0E6F, 8, b_cgPart, hk_cgPart, &R_cgPart);
    f = add_feature("クラッシュの守り(演出の部品)", cfg.crashGuardNullFx != 0);
    add_site(f, "+625030", 0x625030, 6, b_prolog, hk_cgFx, &R_cgFx);

    /* 6. 動きのデータの守り: FUN_009d08a0 の先頭〜0x9D08C6 が想定どおりの時だけ受け止め役を登録する */
    f = add_feature("クラッシュの守り(動きのデータ)", cfg.crashGuardMotion != 0);
    f->vehOnly = 1;
    add_site(f, "+2108A0", 0x2108A0, 15, b_motion1, NULL, NULL);
    add_site(f, "+2108AF", 0x2108AF, 15, b_motion2, NULL, NULL);
    add_site(f, "+2108BE", 0x2108BE, 10, b_motion3, NULL, NULL);

    /* 6b. 動きの命令の守り: FUN_009c6740(+206740)の読む所と出口が想定どおりの時だけ受け止め役を登録する */
    {
        static const BYTE b_mc1[] = {0x8B, 0x53, 0x20, 0x0F, 0xB7, 0x04, 0xBA};               /* +2067C3 mov edx,[ebx+20] / movzx eax,word [edx+edi*4] */
        static const BYTE b_mc2[] = {0x8B, 0x43, 0x20, 0x0F, 0xB7, 0x04, 0xB8, 0x8B, 0x11, 0x0F, 0xBF, 0x72, 0x06};   /* +206804 */
        static const BYTE b_mc3[] = {0x0F, 0xBF, 0x44, 0x42, 0x0C};                           /* +206818 */
        static const BYTE b_mc4[] = {0x5F, 0x5E, 0x5B, 0x8B, 0xE5, 0x5D, 0xC2, 0x0C, 0x00};   /* +206847 出口 */
        f = add_feature("クラッシュの守り(動きの命令)", cfg.crashGuardMotion != 0);
        f->vehOnly = 2;
        add_site(f, "+2067C3", 0x2067C3, 7, b_mc1, NULL, NULL);
        add_site(f, "+206804", 0x206804, 13, b_mc2, NULL, NULL);
        add_site(f, "+206818", 0x206818, 5, b_mc3, NULL, NULL);
        add_site(f, "+206847", 0x206847, 9, b_mc4, NULL, NULL);
    }

    /* 6c. (90) 骨の動きの守り: FUN_00e18b80(+658B80)の読む所が想定どおりの時だけ受け止め役を登録する */
    {
        static const BYTE b_bn1[] = {0x8B, 0x10, 0x53, 0x56, 0x8B, 0xF1, 0x0F, 0xB7, 0x4A, 0x14, 0x33, 0xC0, 0x57};   /* +658B89 */
        static const BYTE b_bn2[] = {0x8B, 0x52, 0x20, 0x0F, 0xB7, 0x3A, 0xC1, 0xEF, 0x04, 0x3B, 0xFE, 0x74, 0x0B};   /* +658BA5 */
        static const BYTE b_bn3[] = {0x5F, 0x5E, 0x5B, 0x8B, 0xE5, 0x5D, 0xC3};                                       /* +658D06 出口 */
        f = add_feature("クラッシュの守り(骨の動き)", cfg.crashGuardMotion != 0);
        f->vehOnly = 3;
        add_site(f, "+658B89", 0x658B89, 13, b_bn1, NULL, NULL);
        add_site(f, "+658BA5", 0x658BA5, 13, b_bn2, NULL, NULL);
        add_site(f, "+658D06", 0x658D06, 7, b_bn3, NULL, NULL);
    }

    /* 9. HPの倍率: FUN_00f30e90(Ghidra 0xF30E90、戦場への登録)で FUN_00f27a20 が最大HP(小数、[esp+48])を
          計算した直後(0xF310A8)に、600番の行の TypeID(+0x44)が対象なら倍にする。今のHPは「最大HP×割合」で
          この後に計算されるので同じ倍率になる。登録のたびに計算し直されるので重ねがけにならない。 */
    f = add_feature("HPの倍率(最大HPを増やす)", cfg.hpScaleCount > 0);
    add_site(f, "+7710A3", 0x7710A3, 5, b_hp1, NULL, NULL);
    add_site(f, "+7710A8", 0x7710A8, 5, b_hp2, hk_hpScale, &R_hpScale);
    add_site(f, "+77113A", 0x77113A, 4, b_hp3, NULL, NULL);

    /* 11. 真ん中の帯の縦の位置: FUN_00eeeba0(Ghidra 0xEEEBA0、8種類の帯の全てが通る)の中で、帯の背景の四角の上端(348、
           特別なモードでは336)と、一緒に出す演出の縦の位置(360 / 348)を読む5つの命令の「読む番地」を、DLL の変数に
           向け替える。定数そのもの(他の画面でも使われる)は変えない。画面は横1280×縦720の座標。 */
    {
        float d = (float)(cfg.bannerY - 348.0);
        msgBandY = 348.0f + d; msgBandY2 = 336.0f + d; msgFxY = 360.0f + d; msgFxY2 = 348.0f + d;
    }
    {   /* (356) 固有武将の見た目の入れ替え(段取り +679A60): 読みたい武将より 余裕(5000)以上遠い 読み込み済みの武将しか追い出さない。
           余裕を小さくすると プレイヤーの近くの武将が優先して見える。近いの境目 9000(5 か所)も変えられる。定数の読む番地だけを DLL の変数に */
        static BYTE b_lm[6] = {0xDC, 0x05}, b_ln[6] = {0xD9, 0x05}; static double lsMarginV; static float lsNearV;
        DWORD d2;
        d2 = g_base + A(0x8A0588); memcpy(b_lm + 2, &d2, 4);
        d2 = g_base + A(0x8A21E0); memcpy(b_ln + 2, &d2, 4);
        lsMarginV = lsMargin; lsNearV = lsNear;
        f = add_feature("固有武将の見た目の入れ替え(近くを優先)", lsMargin >= 0 && lsMargin != 5000.0);
        add_disp_site(f, "+679F9B", 0x679F9B, 6, b_lm, 2, &lsMarginV);
        f = add_feature("固有武将の見た目の入れ替え(近いの境目)", lsNear > 0 && lsNear != 9000.0f);
        add_disp_site(f, "+679BCF", 0x679BCF, 6, b_ln, 2, &lsNearV);
        add_disp_site(f, "+679BEF", 0x679BEF, 6, b_ln, 2, &lsNearV);
        add_disp_site(f, "+679EF6", 0x679EF6, 6, b_ln, 2, &lsNearV);
        add_disp_site(f, "+679F1A", 0x679F1A, 6, b_ln, 2, &lsNearV);
        add_disp_site(f, "+679F56", 0x679F56, 6, b_ln, 2, &lsNearV);
        if (lsMargin >= 0 && lsMargin != 5000.0) mod_log("[設定] (356) 固有武将の見た目の入れ替えの余裕 %.0f(ゲーム 5000)、近いの境目 %.0f(-1 = ゲームの 9000)", lsMargin, (double)lsNear);
    }
    f = add_feature("真ん中の帯の位置", cfg.bannerY != 348.0);
    add_disp_site(f, "+72ECAA", 0x72ECAA, 5, b_bn1, 1, &msgBandY);    /* mov eax,[DAT_0100f97c] (348) */
    add_disp_site(f, "+72EC98", 0x72EC98, 6, b_bn2, 2, &msgBandY2);   /* fld [DAT_0106079c] (336) */
    add_disp_site(f, "+72ED41", 0x72ED41, 6, b_bn3, 2, &msgFxY);      /* fld [DAT_01060280] (360) */
    add_disp_site(f, "+72ED53", 0x72ED53, 6, b_bn4, 2, &msgFxY2);     /* fld [DAT_01060774] (348) */
    add_disp_site(f, "+72ED73", 0x72ED73, 6, b_bn5, 2, &msgFxY);      /* fld [DAT_01060280] (360) */
    add_site(f, "+72ECB7", 0x72ECB7, 2, b_bn6, NULL, NULL);           /* mov ecx,[DAT_0100f980] の先頭 */

    /* (214) 体の向きを変える速さ: +638CF0(動きの物の毎フレームの向きの処理)で 向きの一歩 = 動きの値 +0x20 × 定数(0.5 度 [8A0C50] / 10 度 [8A0AC0] / 5 度 [8A0F80])。
       この 6 つの fmul の読む番地を DLL の変数(定数 × TurnSpeed)に向け替える。定数そのものは他でも使うので変えない */
    {   BYTE b_tn0[6] = {0xDC, 0x0D}, b_tn1[6] = {0xDC, 0x0D}, b_tn2[6] = {0xDC, 0x0D};
        disp = g_base + A(0x8A0C50); memcpy(b_tn0 + 2, &disp, 4);
        disp = g_base + A(0x8A0AC0); memcpy(b_tn1 + 2, &disp, 4);
        disp = g_base + A(0x8A0F80); memcpy(b_tn2 + 2, &disp, 4);
        f = add_feature("向きを変える速さ", turnMul != 1.0);
        add_disp_site(f, "+638D65", 0x638D65, 6, b_tn0, 2, &turnK[0]);
        add_disp_site(f, "+638D70", 0x638D70, 6, b_tn1, 2, &turnK[1]);
        add_disp_site(f, "+638E1B", 0x638E1B, 6, b_tn0, 2, &turnK[0]);
        add_disp_site(f, "+638E67", 0x638E67, 6, b_tn2, 2, &turnK[2]);
        add_disp_site(f, "+638F40", 0x638F40, 6, b_tn0, 2, &turnK[0]);
        add_disp_site(f, "+639117", 0x639117, 6, b_tn2, 2, &turnK[2]);
    }

    /* 12. 会話の窓の縦の位置: FUN_00eee650(Ghidra 0xEEE650、会話の窓を作る)はセリフの縦の位置を
           78 − (文の高さ×0.5) + 296 または 371(double、[DAT_01061f48] / [DAT_01061f40])で決める。この2つの
           「読む番地」を DLL の変数(+TalkOffsetY)に向け替える。横は 223。 */
    msgTalkY1 = 296.0 + cfg.talkOffsetY;
    msgTalkY2 = 371.0 + cfg.talkOffsetY;
    msgTalkX = (float)(223.0 + cfg.talkOffsetX);
    /* 枠・顔の絵・名前の欄は、毎フレーム描く FUN_00ed76f0(Ghidra 0xED76F0)が 横 68([DAT_010615b8]、double)と
       縦 371 / 296([DAT_01061bb0] / [DAT_0101ad20]、float)を基準に置く。ここも同じ量だけずらす。 */
    msgFrameX = 68.0 + cfg.talkOffsetX;
    msgFrameY1 = (float)(296.0 + cfg.talkOffsetY);
    msgFrameY2 = (float)(371.0 + cfg.talkOffsetY);
    f = add_feature("会話の窓の位置", cfg.talkOffsetY != 0.0 || cfg.talkOffsetX != 0.0);
    add_disp_site(f, "+72EA56", 0x72EA56, 6, b_tk4, 2, &msgTalkX);    /* fld [DAT_010134c8] (横 223) */
    add_disp_site(f, "+7177AB", 0x7177AB, 6, b_fr1, 2, &msgFrameX);   /* fadd double ptr [DAT_010615b8] (枠の横 68) */
    add_disp_site(f, "+7177D0", 0x7177D0, 6, b_fr2, 2, &msgFrameY1);  /* fld [DAT_0101ad20] (枠の縦 296) */
    add_disp_site(f, "+7177D8", 0x7177D8, 6, b_fr3, 2, &msgFrameY2);  /* fld [DAT_01061bb0] (枠の縦 371) */
    add_disp_site(f, "+72EAC3", 0x72EAC3, 6, b_tk1, 2, &msgTalkY1);   /* fadd double ptr [DAT_01061f48] (296) */
    add_disp_site(f, "+72EACF", 0x72EACF, 6, b_tk2, 2, &msgTalkY2);   /* fadd double ptr [DAT_01061f40] (371) */
    add_site(f, "+72EAB4", 0x72EAB4, 5, b_tk3, NULL, NULL);            /* and eax,400000 */

    /* 12b. 武将情報のゲージの最大値: 武将情報の画面(FUN_00f82xxx / FUN_00f9axxx の2つの画面)は、体力・攻撃力・防御力・統率力の
           値(FUN_00d5fe60 / d5ff80 / d5fef0 / d5fdd0 の結果)を 1000.0([DAT_010603e0]、double)で割ってゲージの長さにする(1 で頭打ち)。
           アイテムで 1000 を超えても満杯のままになるので、この割る数の「読む番地」を DLL の変数(GaugeMax)に向け替える(2026-10-28)。 */
    statGaugeMax = cfg.statGaugeMax;
    f = add_feature("武将情報のゲージの最大値(画面1)", cfg.statGaugeMax != 1000);
    add_disp_site(f, "+7C2852", 0x7C2852, 6, b_sg, 2, &statGaugeMax);
    add_disp_site(f, "+7C28DB", 0x7C28DB, 6, b_sg, 2, &statGaugeMax);
    add_disp_site(f, "+7C2963", 0x7C2963, 6, b_sg, 2, &statGaugeMax);
    add_disp_site(f, "+7C29EA", 0x7C29EA, 6, b_sg, 2, &statGaugeMax);
    /* 画面3: 武将情報の画面(FUN_00fac100 付近、CE の whoCalls で確認 2026-10-30)。体力(+5B7170)・攻撃(+5B7040)・防御(+5B6F10)を 1000.0 で割り、
       統率(武将の記録 +0x52)は防御で読み込んだ 1000.0 をそのまま使って割る → 0〜1 に丸めてゲージの長さにする。 */
    f = add_feature("武将情報のゲージの最大値(画面3)", cfg.statGaugeMax != 1000);
    add_disp_site(f, "+7EC497", 0x7EC497, 6, b_sg, 2, &statGaugeMax);
    add_disp_site(f, "+7EC4C3", 0x7EC4C3, 6, b_sg, 2, &statGaugeMax);
    add_disp_site(f, "+7EC4EF", 0x7EC4EF, 6, b_sgl, 2, &statGaugeMax);
    /* 同じ画面の2本目の値(FUN_00fab410 = +7EB410、+7E8E30 の値を 1000.0 で割る。正の数は全部 +7EB452 を通る)。 */
    add_disp_site(f, "+7EB452", 0x7EB452, 6, b_sg, 2, &statGaugeMax);
    add_disp_site(f, "+7EB470", 0x7EB470, 6, b_sg, 2, &statGaugeMax);
    add_disp_site(f, "+7EB48E", 0x7EB48E, 6, b_sg, 2, &statGaugeMax);
    add_disp_site(f, "+7EB4AC", 0x7EB4AC, 6, b_sg, 2, &statGaugeMax);
    f = add_feature("武将情報のゲージの最大値(画面2)", cfg.statGaugeMax != 1000);
    add_disp_site(f, "+7DA97E", 0x7DA97E, 6, b_sg, 2, &statGaugeMax);
    add_disp_site(f, "+7DAA07", 0x7DAA07, 6, b_sg, 2, &statGaugeMax);
    add_disp_site(f, "+7DAA8E", 0x7DAA8E, 6, b_sg, 2, &statGaugeMax);
    add_disp_site(f, "+7DAB16", 0x7DAB16, 6, b_sg, 2, &statGaugeMax);

    /* 12d. 武将の能力の上限: 能力を上げるアイテムを使った時(+3C7400 → +593980 体力 / +593A10 攻撃 / +5939C0 防御 / +5938A0 統率)、
           武将の記録 +0x18 からの +0x34〜+0x3A(word)に足して 1000 で頭打ちにする。戦場の表([9C3BDC]、0x48刻み)へ写す所(+71C7B9 体力 / +71C82A 攻撃 / +71C852 防御)は
           1000 を超えると写さない。この 1000 を StatMax に変える(2026-10-30)。 */
    {
        static const BYTE e_cmp[] = {0x3D, 0xE8, 0x03, 0x00, 0x00};
        static const BYTE e_mov[] = {0xB8, 0xE8, 0x03, 0x00, 0x00};
        static const BYTE e_cmp1[] = {0x81, 0xF9, 0xE7, 0x03, 0x00, 0x00};
        static BYTE n_cmp[5] = {0x3D}, n_mov[5] = {0xB8}, n_cmp1[6] = {0x81, 0xF9};
        DWORD v = (DWORD)cfg.statMax, v1 = v - 1;
        memcpy(n_cmp + 1, &v, 4); memcpy(n_mov + 1, &v, 4); memcpy(n_cmp1 + 2, &v1, 4);
        {
            static const BYTE e_a1[] = {0, 0, 0, 0, 12, 0, 0, 0, 25, 0, 0, 0, 50, 0, 0, 0};   /* 表は 4 個(AI の強さ /5 = 0〜3) */
            static BYTE n_a[16];
            int q;
            for (q = 0; q < 4; q++) { DWORD v = (DWORD)(cfg.airChance < 0 ? 0 : cfg.airChance); memcpy(n_a + q * 4, &v, 4); }
            f = add_feature("空中・倒れた時の行動の確率", cfg.airChance >= 0);
            add_data_site(f, "+85FD54", 0x85FD54, 16, e_a1, n_a);
        }
        f = add_feature("武将の能力の上限(体力・攻撃力)", cfg.statMax != 1000);
        add_data_site(f, "+59398A", 0x59398A, 5, e_cmp, n_cmp);
        add_data_site(f, "+593991", 0x593991, 5, e_mov, n_mov);
        add_data_site(f, "+5939A8", 0x5939A8, 5, e_cmp, n_cmp);
        add_data_site(f, "+593A1A", 0x593A1A, 5, e_cmp, n_cmp);
        add_data_site(f, "+593A21", 0x593A21, 5, e_mov, n_mov);
        add_data_site(f, "+593A45", 0x593A45, 5, e_cmp, n_cmp);
        f = add_feature("武将の能力の上限(防御力・統率力)", cfg.statMax != 1000);
        add_data_site(f, "+5939CA", 0x5939CA, 5, e_cmp, n_cmp);
        add_data_site(f, "+5939D1", 0x5939D1, 5, e_mov, n_mov);
        add_data_site(f, "+5939F5", 0x5939F5, 5, e_cmp, n_cmp);
        add_data_site(f, "+5938AA", 0x5938AA, 5, e_cmp, n_cmp);
        add_data_site(f, "+5938B1", 0x5938B1, 5, e_mov, n_mov);
        add_data_site(f, "+5938C8", 0x5938C8, 5, e_cmp, n_cmp);
        f = add_feature("武将の能力の上限(戦場の表へ写す)", cfg.statMax != 1000);
        add_data_site(f, "+71C7B9", 0x71C7B9, 5, e_cmp, n_cmp);
        add_data_site(f, "+71C82A", 0x71C82A, 6, e_cmp1, n_cmp1);
        add_data_site(f, "+71C852", 0x71C852, 6, e_cmp1, n_cmp1);
        /* (299) Lv を決める +460700(フリーモードの確定・(298) の増援の Lv)も 能力を 1000 で止めていた */
        f = add_feature("武将の能力の上限(Lv を決める時)", cfg.statMax != 1000);
        add_data_site(f, "+4607B3", 0x4607B3, 5, e_cmp, n_cmp);
        add_data_site(f, "+4607BA", 0x4607BA, 5, e_mov, n_mov);
        add_data_site(f, "+4607CF", 0x4607CF, 5, e_cmp, n_cmp);
        add_data_site(f, "+460826", 0x460826, 5, e_cmp, n_cmp);
        add_data_site(f, "+46082D", 0x46082D, 5, e_mov, n_mov);
        add_data_site(f, "+460847", 0x460847, 5, e_cmp, n_cmp);
        add_data_site(f, "+46087E", 0x46087E, 5, e_cmp, n_cmp);
        add_data_site(f, "+460885", 0x460885, 5, e_mov, n_mov);
        f = add_feature("武将の能力の上限(Lv を決める時 2)", cfg.statMax != 1000);   /* (333) 1 つの機能は 8 か所まで(9 か所目からで まるごと入っていなかった) */
        add_data_site(f, "+46089F", 0x46089F, 5, e_cmp, n_cmp);
        add_data_site(f, "+4608B4", 0x4608B4, 5, e_cmp, n_cmp);
        add_data_site(f, "+4608BB", 0x4608BB, 5, e_mov, n_mov);
        /* 強化の段階で能力を掛ける所(+6C1700: 体力 +22 / 攻撃 +1E / 防御 +20)も 1000 で止めている(2026-11-02) */
        f = add_feature("武将の能力の上限(強化の段階の計算)", cfg.statMax != 1000);
        add_data_site(f, "+6C176B", 0x6C176B, 5, e_cmp, n_cmp);
        add_data_site(f, "+6C1772", 0x6C1772, 5, e_mov, n_mov);
        add_data_site(f, "+6C17C3", 0x6C17C3, 5, e_cmp, n_cmp);
        add_data_site(f, "+6C17CA", 0x6C17CA, 5, e_mov, n_mov);
        add_data_site(f, "+6C17DD", 0x6C17DD, 5, e_cmp, n_cmp);
        add_data_site(f, "+6C1829", 0x6C1829, 5, e_cmp, n_cmp);
        add_data_site(f, "+6C1830", 0x6C1830, 5, e_mov, n_mov);
        add_data_site(f, "+6C184F", 0x6C184F, 5, e_cmp, n_cmp);
    }

    /* 12f. AI の強さ: FUN_00ee7140(+727140)は AI の強さ(物 +0xDB、0〜15)を
           難易度の表 [85FDAC](天国 1・易しい 1・普通 3・難しい 5・7・修羅 7)+ 武将の組 +0x40 × 0.5 + 格の表 [85FDC4](-3,-1,0,1,3)+ 軍の勢い/2000 で計算して
           0〜15 に丸める(特別な武将は 15)。この値で AI の行動の表([9C39C8]+0x4AC20、種類 +0xD9 × 4 + 強さ/5)を選ぶ。書く所(+72743B)で足す数と最低の値を掛ける(2026-10-31)。 */
    aiLvAdd[0] = cfg.aiLvAdd[0]; aiLvAdd[1] = cfg.aiLvAdd[1];
    aiLvMin[0] = cfg.aiLvMin[0]; aiLvMin[1] = cfg.aiLvMin[1];
    {
        static const BYTE e_lv[] = {0x88, 0x90, 0xDB, 0x00, 0x00, 0x00};   /* mov [eax+0xDB],dl */
        f = add_feature("AI の強さ", cfg.aiLvAdd[0] || cfg.aiLvAdd[1] || cfg.aiLvMin[0] || cfg.aiLvMin[1]);
        add_site(f, "+72743B", 0x72743B, 6, e_lv, hk_aiLv, &R_aiLv);
    }

    /* 12k. 能力の強化の段階: 設定の記録 [9C39F4]+0x40(フリー 1、レイド 5、上限 31)。能力の計算は (難易度の表の値 + 段階) の 2 乗を使う。
           読む 3 か所(+71C8B3 能力の計算 / +724E24 段階*3+100 / +767AC0)だけで最低の値を StatRank にする。イベントの条件(+708C81)には触らない(2026-11-02)。 */
    rankMin = (DWORD)cfg.statRank; rankLo = (DWORD)cfg.statRankLo; rankHi = (DWORD)cfg.statRank;
    {
        static const BYTE e_r1[] = {0x8B, 0x40, 0x40, 0xBA, 0x28, 0x00, 0x00, 0x00};   /* mov eax,[eax+40] / mov edx,28 */
        static const BYTE e_r2[] = {0x8B, 0x40, 0x40, 0x8D, 0x44, 0x40, 0x64};         /* mov eax,[eax+40] / lea eax,[eax+eax*2+64] */
        static const BYTE e_r3[] = {0x8B, 0x40, 0x40, 0xD9, 0x5C, 0x24, 0x18};         /* mov eax,[eax+40] / fstp [esp+18] */
        f = add_feature("能力の強化の段階", cfg.statRank != 0);
        add_site(f, "+71C8B3", 0x71C8B3, 8, e_r1, hk_rank1, &R_rank1);
        add_site(f, "+724E24", 0x724E24, 7, e_r2, hk_rank2, &R_rank2);
        add_site(f, "+767AC0", 0x767AC0, 7, e_r3, hk_rank3, &R_rank3);
    }
    {   /* (386) [Status] StatRankDefense=0: 能力の計算 +71C8B3 の 防御力の分(+71C98A add ecx,eax / mov [esp+14],ecx)だけ ゲームの段階(StatRank 前)で */
        static const BYTE e_rd[] = {0x03, 0xC8, 0x89, 0x4C, 0x24, 0x14};
        f = add_feature("能力の強化の段階(防御力は上げない)", cfg.statRank != 0 && !cfg.rankDef);
        add_site(f, "+71C98A", 0x71C98A, 6, e_rd, hk_rankDef, &R_rankDef);
    }

    /* 12h. 武将の相手の候補の3番目(+774C78 の call +774310)を「近くで一番近い敵の武将」に。 */
    aiNearRange = (float)cfg.aiNearRange;
    {
        static const BYTE e_nr[] = {0xE8, 0x93, 0xF6, 0xFF, 0xFF};   /* call +774310 */
        f = add_feature("武将は一番近い敵の武将を狙う", cfg.aiNearest != 0);
        add_site(f, "+774C78", 0x774C78, 5, e_nr, hk_aiNear, &R_aiNear);
    }

    /* 12l. 相性負けでも敵が怯む: 当たりの反応の種類を返す +6693D0 は、相性(+7072B0)が 2(プレイヤーが相性負け)なら
           1(怯まない)を返して出る(+6694A8 cmp eax,2 / +6694AB je +669656)。この je を無くす(CE の試験 A で確認、2026-11-02)。
           以前の +66F400(当たりの情報 +8 を書き換える)は効果が無かったので使わない。 */
    {
        static const BYTE e_af0[] = {0x83, 0xF8, 0x02};                           /* cmp eax,2 */
        static const BYTE e_af1[] = {0x0F, 0x84, 0xA5, 0x01, 0x00, 0x00};         /* je +669656 */
        static const BYTE n_af1[] = {0x90, 0x90, 0x90, 0x90, 0x90, 0x90};
        f = add_feature("相性負けでも敵が怯む", cfg.affFlinch);
        add_data_site(f, "+6694AB", 0x6694AB, 6, e_af1, n_af1);
        add_site(f, "+6694A8", 0x6694A8, 3, e_af0, NULL, NULL);
    }

    /* 12k. 本陣の防衛: FUN_00ed0840(+710840)の耐久力を書く所(+7109B7)で mc_onDurability を呼ぶ。 */
    {
        static const BYTE e_mc[] = {0x89, 0xBD, 0xB8, 0x00, 0x00, 0x00};   /* mov [ebp+0xB8],edi */
        f = add_feature("本陣の防衛", cfg.mcDefend[0] || cfg.mcDefend[1] || cfg.aoOn[0] || cfg.aoOn[1]);   /* (92) 命令の出し直しも同じ所 */
        add_site(f, "+7109B7", 0x7109B7, 6, e_mc, hk_mainCamp, &R_mainCamp);
    }
    {
        static const BYTE e_nt[] = {0x8B, 0x86, 0xC0, 0x04, 0x00, 0x00};   /* mov eax,[esi+0x4C0] */
        f = add_feature("本陣の防衛(戻る途中は戦わない)", (cfg.mcDefend[0] || cfg.mcDefend[1]) && cfg.mcNoFight);
        add_site(f, "+774C10", 0x774C10, 6, e_nt, hk_mcNoTgt, &R_mcNoTgt);
    }
    /* 12m. オートバトル: AI の武将と同じ処理(動く物 +D0 bit27 を消して AI の本体 +77CC83〜 → +6F0DF0 が AI の入力を体の入力の部品へ書く)をプレイヤーにも使う。
           +6F0DF0 の「プレイヤーが操る体なら書かない」(+0x18 & 0x100)をオートの時だけ無視し、パッドのボタン(+5F8657)・スティック(+65251B)を書かせない(2026-11-02)。 */
    {
        static const BYTE e_g[] = {0x25, 0x00, 0x01, 0x00, 0x00};                                   /* and eax,0x100 */
        static const BYTE e_p[] = {0x8B, 0x57, 0x1C, 0x50, 0x8B, 0xCE, 0xFF, 0xD2};                 /* mov edx,[edi+1C] / push eax / mov ecx,esi / call edx */
        static const BYTE e_s[] = {0x8B, 0x50, 0x14, 0x68, 0x40, 0x38, 0x00, 0x00, 0x51, 0x8B, 0xCF, 0xD9, 0x1C, 0x24, 0xFF, 0xD2};   /* mov edx,[eax+14] / push 3840 / push ecx / mov ecx,edi / fstp [esp] / call edx */
        f = add_feature("オートバトル", cfg.abEnable || afAiOn[0] || afAiOn[1] || sdOn || cfg.airOn || cfg.npcUnstuck || ciMs || ghMs[0] || ghMs[1] || gxMs[0] || gxMs[1] || cfg.faceTgt == 3 || cfg.faceAI == 2 || hzMs || hzHits || gmSide || gmBack || aeMs || ukFace || rgOn || rnOn);   /* (85) 空中の無双も AI のボタンの割り込み(+6F0EA7)を使う */
        add_site(f, "+6F0E34", 0x6F0E34, 5, e_g, hk_abGate1, &R_abGate1);
        add_site(f, "+6F0E8A", 0x6F0E8A, 5, e_g, hk_abGate2, &R_abGate2);
        add_site(f, "+5F8657", 0x5F8657, 8, e_p, hk_abPad, &R_abPad);
        add_site(f, "+65251B", 0x65251B, 16, e_s, hk_abStick, &R_abStick);
        {
            static const BYTE e_m[] = {0x66, 0x89, 0x47, 0x5A, 0x66, 0x85, 0xF6};   /* mov [edi+5A],ax / test si,si */
            add_site(f, "+6524BC", 0x6524BC, 7, e_m, hk_abMove, &R_abMove);
        }
        {
            static const BYTE e_as[] = {0x8B, 0x42, 0x14, 0xFF, 0xD0};                                  /* mov eax,[edx+14] / call eax */
            static const BYTE e_ab[] = {0x51, 0x8B, 0x4C, 0x24, 0x14, 0x51, 0x8B, 0xC8, 0xFF, 0xD2};    /* push ecx / mov ecx,[esp+14] / push ecx / mov ecx,eax / call edx */
            add_site(f, "+6F0E59", 0x6F0E59, 5, e_as, hk_abAiStick, &R_abAiStick);
            add_site(f, "+6F0EA7", 0x6F0EA7, 10, e_ab, hk_abAiBtn, &R_abAiBtn);
            {
                static const BYTE e_r[] = {0x8B, 0xF9, 0x8B, 0x47, 0x54};   /* mov edi,ecx / mov eax,[edi+54] */
                add_site(f, "+652237", 0x652237, 5, e_r, hk_abRaw, &R_abRaw);
            }
        }
    }

    {   /* (264) [Debug] BaseOwnerProbe: 拠点の持ち主を変える関数の入口 */
        static const BYTE e_b1[] = {0x83, 0xEC, 0x20, 0x53, 0x55, 0x56, 0x57, 0x83, 0xF8, 0x14};   /* +7922BA: sub esp,20 / push ebx,ebp,esi,edi / cmp eax,14 */
        static const BYTE e_b2[] = {0x6A, 0x01, 0x89, 0x8E, 0xE0, 0x01, 0x00, 0x00};   /* +795965: push 1 / mov [esi+1E0],ecx(+795670 の中で持ち主を書く所) */
        f = add_feature("拠点の持ち主の調べ", boOn);
        add_site(f, "+7922BA", 0x7922BA, 10, e_b1, hk_bo1, &R_bo1);
        add_site(f, "+795965", 0x795965, 8, e_b2, hk_bo2, &R_bo2);
    }
    {   /* (266) 拠点急襲(効果 59 → +793E10)/ 拠点占拠(効果 60 → +793CC0): 秘計の効果の振り分け +794833〜 の 2 か所(mov eax,ebp / mov ecx,edi / call)。
           どちらも 1 回で 1 拠点(+6CF5F0 で選び +7922B0 で持ち主を変える)なので、設定の数だけ呼ぶ */
        static const BYTE e_ra[] = {0x8B, 0xC5, 0x8B, 0xCF, 0xE8, 0x8D, 0xF4, 0xFF, 0xFF}, e_rb[] = {0x8B, 0xC5, 0x8B, 0xCF, 0xE8, 0x32, 0xF3, 0xFF, 0xFF};
        f = add_feature("拠点急襲・拠点占拠の拠点の数", brN[0] != 1 || brN[1] != 1);
        add_site(f, "+79497A", 0x79497A, 9, e_ra, hk_brA, &R_brA);
        add_site(f, "+794985", 0x794985, 9, e_rb, hk_brB, &R_brB);
    }
    {   /* (268) [Camera] TerrainCollision=0: 右スティックでカメラを回す時(+353F60 → +353850)、目の位置の地面の高さ(+3538D5 call +320D10、下へ当たりを調べる)を
           見る所の地面の高さ(+3538CA の結果 [esp+0x10])と同じにする。壁の上の高さで 回る向き・高さが止められるのを避ける */
        static const BYTE e_g[] = {0xE8, 0x36, 0xD4, 0xFC, 0xFF};   /* call +320D10 */
        f = add_feature("カメラを回す時の地形の高さの判定を切る", camGndOff);
        add_site(f, "+3538D5", 0x3538D5, 5, e_g, hk_camGnd, &R_camGnd);
    }
    {   /* (271) [Debug] StratagemAIProbe: AI の秘計を決める所(+77C640)で 枠ごとに見た秘計(+77C82A: mov ebx,[ebx-0C] / mov [esp+24],ebx)と
           使うと決めた秘計(+77C972: mov ecx,[esp+14] / cmp ecx,6、種類 = [esp+0x24])を 種類ごとに数える */
        static const BYTE e_a[] = {0x8B, 0x5B, 0xF4, 0x89, 0x5C, 0x24, 0x24}, e_b[] = {0x8B, 0x4C, 0x24, 0x14, 0x83, 0xF9, 0x06};
        f = add_feature("AI の秘計の調べ", saProbe);
        add_site(f, "+77C82A", 0x77C82A, 7, e_a, hk_saSeen, &R_saSeen);
        add_site(f, "+77C972", 0x77C972, 7, e_b, hk_saUsed, &R_saUsed);
    }
    {   /* (270) 召集(効果 49 → +79491A: push ebp / mov edx,edi / call +76E930)を 秘計の種類([esp+0x14] = 定義)ごとの数だけ */
        static const BYTE e_s[] = {0x55, 0x8B, 0xD7, 0xE8, 0x0E, 0xA0, 0xFD, 0xFF};
        f = add_feature("召集で呼ぶ人数", smOn);
        add_site(f, "+79491A", 0x79491A, 8, e_s, hk_sm, &R_sm);
    }
    {   /* (387) 味方にも効く秘計の部隊の並び(+794B72〜): +794B8D test [eax+64],7 / mov [esp+1C],eax / jne +794BDF(次の部隊)。
           [esp+2C] = 部隊の番号、[esp+10] = 使った依頼(+0x20 = 使った武将の部隊)、[esp+14] = 秘計の定義(+0 = 種類) */
        static const BYTE e_ss[] = {0xF6, 0x40, 0x64, 0x07, 0x89, 0x44, 0x24, 0x1C, 0x75, 0x48};
        L_794BDF = g_base + A(0x794BDF);
        f = add_feature("自分以外の味方だけに効く秘計", stSelfOn && L_794BDF != g_base);
        add_site(f, "+794B8D", 0x794B8D, 10, e_ss, hk_stSelf, &R_stSelf);
    }
    {   /* (270) [Text] ゲームの文の置き換え: +59C980(esi = 文の物、ecx = 組、[esp+4] = 番号、ret 4)の入口 mov eax,[esi+4] / test eax,eax */
        static const BYTE e_t[] = {0x8B, 0x46, 0x04, 0x85, 0xC0};
        txtObj = g_base + A(0x9D0D30);
        f = add_feature("ゲームの文の置き換え", (txtN > 0 || tsOn || raidTxtN > 0 || raid_txtWin()) && !cfg.onlineTest);
        add_site(f, "+59C980", 0x59C980, 5, e_t, hk_txt, &R_txt);
    }
    {   /* (265) [Camera] WallCollision=0: カメラの目の位置の当たり判定 +315160(ステージの当たり、半径 50)を呼ぶ 2 か所で、結果をいつも「当たらない」に。
           +3530F7(+352D50 の中、目 = 見る所 + 向き × 距離 を書いた後、当たれば押し戻した位置で書き直す)/ +3519D4(別のカメラ) */
        static const BYTE e_c1[] = {0xE8, 0x64, 0x20, 0xFC, 0xFF}, e_c2[] = {0xE8, 0x87, 0x37, 0xFC, 0xFF};   /* call +315160 */
        f = add_feature("カメラの壁の当たり判定を切る", camColOff);
        add_site(f, "+3530F7", 0x3530F7, 5, e_c1, hk_camCol1, &R_camCol1);
        add_site(f, "+3519D4", 0x3519D4, 5, e_c2, hk_camCol2, &R_camCol2);
        {   /* (269) +34D3B0 = 見る所 → 目 の間に ステージ(壁)があるかの線の判定(+300420、印 8)。カメラの 11 か所(+351E10 の見る所の書き直し など)から。
               当たると 見る所・目を壁の手前や上へ動かす(壁を少しずつ越えて真上になる)ので、いつも「当たらない」に */
            static const BYTE e_l[] = {0x83, 0xEC, 0x10, 0x53, 0x8B, 0x5C, 0x24, 0x1C};   /* sub esp,10 / push ebx / mov ebx,[esp+1C] */
            add_site(f, "+34D3B0", 0x34D3B0, 8, e_l, hk_camLos, &R_camLos);
        }
    }
    {   /* (262) [Debug] WatchWrite=8 用: カメラの物を控える(+343770、esi = カメラの物、入口 push ebp / mov ebp,esp / and esp,-8) */
        static const BYTE e_cam[] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x83, 0xEC, 0x20, 0xD9, 0x46, 0x14};
        static const BYTE e_ctl[] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x83, 0xEC, 0x30};   /* (266) +352D50: push ebp / mov ebp,esp / and esp,-8 / sub esp,30(edi = カメラの制御) */
        f = add_feature("カメラの物の調べ", gwMode == 8 || gwMode == 9);
        add_site(f, "+343770", 0x343770, 12, e_cam, hk_camObj, &R_camObj);
        add_site(f, "+352D50", 0x352D50, 9, e_ctl, hk_camCtl, &R_camCtl);
    }
    {   /* (275) [Target] LockCamera: 右スティックでカメラを回す関数 +353F60 の入口 9 バイト(esi = カメラの制御) */
        static const BYTE e_ly[] = {0xE8, 0x71, 0xEE, 0xFE, 0xFF, 0xD9, 0x5C, 0x24, 0x0C};   /* (279) +353FBA call +342E30 / fstp [esp+0C] */
        static const BYTE e_lp[] = {0xE8, 0x94, 0xED, 0xFE, 0xFF, 0xD9, 0x5C, 0x24, 0x10};   /* +353FD7 call +342D70 / fstp [esp+10] */
        f = add_feature("カメラのロック", lcOn);
        add_site(f, "+353FBA", 0x353FBA, 5, e_ly, hk_lcY, &R_lcY);
        add_site(f, "+353FD7", 0x353FD7, 5, e_lp, hk_lcP, &R_lcP);
    }
    {   /* (276) [Conquest] SameSexMarriage: 性別は 武将の記録([9C3B8C]+番号×0xD4)の +0x13(0 男 / 1 女)。
           +495DDC: 告白のイベント(0x35)を出せるか = 親密 +0x62 が 6 以上の「性別が違う」武将がいるか(同じなら飛ばす je)→ 性別を見ない。
           +3CA1C0(edi = 武将): 告白の相手にできるか = プレイヤーが男なら相手が女、女なら男(+3CA20C / +3CA231 の jne)→ 性別を見ない(親子などの決まりは残す)。
           +3F1D71 / +409B0B / +44EAA9 から(親密 +0x62 が 10 の武将)。同じ性別の義兄弟のイベント(0x34、+495D4C)は そのまま */
        static const BYTE e_s1[] = {0x8A, 0x47, 0x13, 0x3A, 0x41, 0x13, 0x74, 0x06}, n_s1[] = {0x8A, 0x47, 0x13, 0x3A, 0x41, 0x13, 0x90, 0x90};
        static const BYTE e_s2[] = {0x80, 0x78, 0x13, 0x01, 0x75, 0x54, 0x0F, 0xBF}, n_s2[] = {0x80, 0x78, 0x13, 0x01, 0x90, 0x90, 0x0F, 0xBF};
        static const BYTE e_s3[] = {0x80, 0x78, 0x13, 0x00, 0x75, 0x2F, 0x85, 0xC9}, n_s3[] = {0x80, 0x78, 0x13, 0x00, 0x90, 0x90, 0x85, 0xC9};
        /* (278) 本命: +3A4AE0(ecx = 武将)= プレイヤーと性別が違うか(男 + 女 / 女 + 男 だけ真)。WatchWrite=10 で 告白の画面の前に 359 万回(+409AE3 から)。
           呼び出し元は 告白できるかを見る 2 つの関数だけ(+3F1D40 / +409ADE。義兄弟・配偶者・子 0x6A4 でない → これ → 親密 +0x62 == 10 → +3CA1C0)→ call を mov al,1 に */
        static const BYTE e_s4[] = {0xE8, 0x9B, 0x2D, 0xFB, 0xFF, 0x84, 0xC0, 0x74}, n_s4[] = {0xB0, 0x01, 0x90, 0x90, 0x90, 0x84, 0xC0, 0x74};
        static const BYTE e_s5[] = {0xE8, 0xFD, 0xAF, 0xF9, 0xFF, 0x84, 0xC0, 0x74}, n_s5[] = {0xB0, 0x01, 0x90, 0x90, 0x90, 0x84, 0xC0, 0x74};
        f = add_feature("性別に関係なく結婚", ssmOn);
        add_data_site(f, "+495DDC", 0x495DDC, 8, e_s1, n_s1);
        add_data_site(f, "+3CA208", 0x3CA208, 8, e_s2, n_s2);
        add_data_site(f, "+3CA22D", 0x3CA22D, 8, e_s3, n_s3);
        add_data_site(f, "+3F1D40", 0x3F1D40, 8, e_s4, n_s4);
        add_data_site(f, "+409ADE", 0x409ADE, 8, e_s5, n_s5);
    }
    {   /* (304) [Conquest] FamilyExtra: 義兄弟願(+40B470)・告白(+40B4C0)の「枠が埋まっている」で出さない所を外す、あふれた人を覚える */
        static const BYTE e_g1[] = {0x83, 0xF9, 0x02, 0x72, 0x03}, n_g1[] = {0x83, 0xF9, 0x02, 0xEB, 0x03};   /* +40B497 cmp ecx,2 / jb → jmp */
        static const BYTE e_g2[] = {0x85, 0xC0, 0x78, 0x0A}, n_g2[] = {0x85, 0xC0, 0xEB, 0x0A};                 /* +40B4D0 test eax,eax / js → jmp */
        static const BYTE e_sf[] = {0x5E, 0x5B, 0x32, 0xC0, 0x5F, 0xC3};                                        /* +3A0512 */
        static const BYTE e_si[] = {0x85, 0xC0, 0x74, 0x14, 0x33, 0xC0, 0x8B, 0xFF};                            /* +3A4BF8 */
        int fo = GetPrivateProfileIntA("Conquest", "FamilyExtra", 0, g_ini) != 0 && g_ver != 1;   /* (307) 英語版はプレイヤーの情報の並びが違う(大きさ 0x42A4)ので使わない */
        f = add_feature("義兄弟・配偶者の枠が埋まった後も 告白・義兄弟願", fo);
        static const BYTE e_g3[] = {0x85, 0xC0, 0x78, 0x0A, 0x3D, 0x37, 0x08, 0x00, 0x00, 0x7D, 0x03};   /* (309) +40B4D0 test / js / cmp eax,0x837 / jge */
        (void)n_g1; (void)n_g2; (void)e_g2;
        add_site(f, "+40B497", 0x40B497, 5, e_g1, hk_gateSw, &R_gateSw);   /* (309) 上限(FamilySwornMax)を見る */
        add_site(f, "+40B4D0", 0x40B4D0, 11, e_g3, hk_gateSp, &R_gateSp);  /* (309) 上限(FamilySpouseMax)を見る */
        add_site(f, "+3A0512", 0x3A0512, 6, e_sf, hk_swFull, &R_swFull);
        add_site(f, "+3A4BF8", 0x3A4BF8, 8, e_si, hk_swIs, &R_swIs);
    }
    {   /* (305) 義兄弟願の「後の処理」+4B3A5A(cmp eax,2 / jae +4B3BCF = 枠が埋まっていれば何もしない)→ あふれた人を覚える。
           イベントの調べ: +4ED0A0(cmp esi,0x63 / ja)・+4B2E70(sub esp,0x7F8) */
        static const BYTE e_sc[] = {0x83, 0xF8, 0x02, 0x0F, 0x83, 0x6C, 0x01, 0x00, 0x00};
        static const BYTE e_en[] = {0x83, 0xFE, 0x63, 0x77, 0x0A};
        static const BYTE e_ea[] = {0x81, 0xEC, 0xF8, 0x07, 0x00, 0x00};
        int fo = GetPrivateProfileIntA("Conquest", "FamilyExtra", 0, g_ini) != 0 && g_ver != 1;   /* (307) 英語版はプレイヤーの情報の並びが違う(大きさ 0x42A4)ので使わない */
        J_swCmd = g_base + A(0x4B3BCF); P_swClean = g_base + A(0x58EE00);
        f = add_feature("義兄弟願の枠いっぱい・イベントの調べ", fo && J_swCmd != g_base && P_swClean != g_base);
        add_site(f, "+4B3A5A", 0x4B3A5A, 9, e_sc, hk_swCmd, &R_swCmd);
        add_site(f, "+4ED0A0", 0x4ED0A0, 5, e_en, hk_evNew, &R_evNew);
        add_site(f, "+4B2E70", 0x4B2E70, 6, e_ea, hk_evAct, &R_evAct);
    }
    {   /* (306) 勢力に入れる +406EC0 の入口(push ecx / push ebx / mov ebx,[esp+0xC])。追加の家族も プレイヤーと一緒に動かす */
        static const BYTE e_fm[] = {0x51, 0x53, 0x8B, 0x5C, 0x24, 0x0C};
        int fo = GetPrivateProfileIntA("Conquest", "FamilyExtra", 0, g_ini) != 0 && g_ver != 1;   /* (307) 英語版はプレイヤーの情報の並びが違う(大きさ 0x42A4)ので使わない */
        f = add_feature("追加の家族を一緒に連れて行く", fo && A(0x3A5AB0) != 0 && A(0x9C3B8C) != 0);
        add_site(f, "+406EC0", 0x406EC0, 6, e_fm, hk_famMove, &R_famMove);
    }
    {   /* (307) セーブを読む +801E40(sub esp,8 / push ebx / push ebp)・書く +803950(push ebp / mov ebp,esp / and esp,-8)・
           プレイヤーの情報を作り直す +58EC10(push ebx / push esi / push edi / push 0x2904) */
        static const BYTE e_sl[] = {0x83, 0xEC, 0x08, 0x53, 0x55};
        static const BYTE e_ss[] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8};
        static const BYTE e_rs[] = {0x53, 0x56, 0x57, 0x68, 0x04, 0x29, 0x00, 0x00};
        int fo = GetPrivateProfileIntA("Conquest", "FamilyExtra", 0, g_ini) != 0 && g_ver != 1;   /* (307) 英語版はプレイヤーの情報の並びが違う(大きさ 0x42A4)ので使わない */
        f = add_feature("追加の家族をセーブデータごとに", fo && A(0x800040) != 0);
        add_site(f, "+801E40", 0x801E40, 5, e_sl, hk_svLoad, &R_svLoad);
        add_site(f, "+803950", 0x803950, 6, e_ss, hk_svSave, &R_svSave);
        add_site(f, "+58EC10", 0x58EC10, 8, e_rs, hk_famReset, &R_famReset);
    }
    {   /* (308) 名前を返す +5AE010 の入口(mov eax,[esp+4] / lea ecx,[eax-0x3FC])。家族の名前に印 */
        static const BYTE e_nm[] = {0x8B, 0x44, 0x24, 0x04, 0x8D, 0x88, 0x04, 0xFC, 0xFF, 0xFF};
        int fo = GetPrivateProfileIntA("Conquest", "FamilyExtra", 0, g_ini) != 0 && g_ver != 1 && GetPrivateProfileIntA("Conquest", "FamilyMark", 1, g_ini) != 0;
        f = add_feature("家族の名前に印", fo);
        add_site(f, "+5AE010", 0x5AE010, 10, e_nm, hk_nameMark, &R_nameMark);
    }
    {   /* (314) [FreeMode] MapRemap: +2FCCA0 の入口(push ebx / push ebp / mov ebp,[esp+0xC]) */
        static const BYTE e_mr[] = {0x53, 0x55, 0x8B, 0x6C, 0x24, 0x0C};
        char buf[512], *p; int i;
        for (i = 0; i < 0xB4; i++) mapRemap[i] = -1;
        mapRemapN = 0;
        GetPrivateProfileStringA("FreeMode", "MapRemap", "", buf, sizeof(buf), g_ini);
        for (p = buf; *p; ) {
            char *e; long a = strtol(p, &e, 10), b;
            if (e == p || *e != ':') break;
            b = strtol(e + 1, &p, 10);
            if (a >= 0 && a < 0xB4 && b >= 0 && b <= 0x8B) { mapRemap[a] = (short)b; mapRemapN++; }
            else mod_log("[エラー] [FreeMode] MapRemap の %ld:%ld(元 0〜179、先 0〜139)", a, b);
            while (*p == ',' || *p == ' ') p++;
        }
        if (mapRemapN) mod_log("[設定] (314) マップの差し替え %d 個", mapRemapN);
        /* (315) [FreeMode] MapPort=143,…: 140〜169 の DLC 枠のマップを data\dlc\data\%05d.bin(ばらのファイル)から読む(日本語版だけ) */
        memset(mapPort, 0, sizeof(mapPort)); mapPortN = 0;
        mapPortFb = GetPrivateProfileIntA("FreeMode", "MapPortFallback", 0, g_ini);
        if (mapPortFb < 0 || mapPortFb > 0x8B) mapPortFb = 0;
        GetPrivateProfileStringA("FreeMode", "MapPort", "", buf, sizeof(buf), g_ini);
        for (p = buf; *p; ) {
            char *e; long a = strtol(p, &e, 10);
            if (e == p) break;
            if (a >= 0x8C && a <= 0xA9) { mapPort[a] = 1; mapPortN++; }
            else mod_log("[エラー] [FreeMode] MapPort の %ld(140〜169、日本語版だけ)", a);
            p = e; while (*p == ',' || *p == ' ') p++;
        }
        if (mapPortN) mod_log("[設定] (315) マップの移植 %d 個(足りない塊はマップ %d)", mapPortN, mapPortFb);
        memset(mapLoose, 0, sizeof(mapLoose)); mapLooseN = 0;   /* (323) 140〜149(移植に使っていない物)。例 MapLoose=142(剣閣) */
        GetPrivateProfileStringA("FreeMode", "MapLoose", "", buf, sizeof(buf), g_ini);
        for (p = buf; *p; ) {
            char *e; long a = strtol(p, &e, 10);
            if (e == p) break;
            if (((a >= 0x8C && a <= 0x95 && !mapPort[a]) || (a >= 0 && a <= 23) || a == 28 || a == 29)) { mapLoose[a] = 1; mapLooseN++; }
            else mod_log("[エラー] [FreeMode] MapLoose の %ld(0〜23・28・29・140〜149 の MapPort でない物、日本語版だけ)", a);
            p = e; while (*p == ',' || *p == ' ') p++;
        }
        if (mapLooseN) mod_log("[設定] (323) 拠点の表・道・小地図を ばらのファイルで差し替えるマップ %d 個", mapLooseN);
        navDumpOn = GetPrivateProfileIntA("Debug", "NavDump", 0, g_ini) != 0;   /* (319) */
        mePosKey = GetPrivateProfileIntA("MapEdit", "PosKey", 0, g_ini);       /* (321) 押すと今の位置を DW8E_Pos.txt に足す */
        hudKey = GetPrivateProfileIntA("Debug", "HudScanKey", 0, g_ini); if (hudKey < 0 || hudKey > 255) hudKey = 0;   /* (381) */
        if (mePosKey < 0 || mePosKey > 255) mePosKey = 0;
        meShow = GetPrivateProfileIntA("MapEdit", "ShowPos", 0, g_ini) != 0;  /* (321) 今の位置(x/100・z/100)と一番近い拠点を画面に */
        if (mePosKey || meShow) mod_log("[設定] (321) マップの編集の手伝い: 位置を記録するキー %d(0 = なし)、今の位置を出す %s", mePosKey, meShow ? "入" : "切");
        if (mapPortN > 0) {   /* (316) マップの読み込みの結果の調べ(日本語版だけ) */
            static const BYTE e0[] = {0x83, 0xC4, 0x10, 0x3B, 0xC3}, e1[] = {0xE8, 0x90, 0xBC, 0xFE, 0xFF}, e2[] = {0xE8, 0x63, 0x4B, 0xFE, 0xFF},
                              e3[] = {0xE8, 0xEA, 0x8D, 0xFD, 0xFF}, e4[] = {0xE8, 0x32, 0x3C, 0xFF, 0xFF};
            Feature *g = add_feature("マップの読み込みの調べ", 1);
            P_mpP1 = g_base + A(0x305280); P_mpP2 = g_base + A(0x2FE1C0); P_mpP3 = g_base + A(0x2F24A0); P_mpP4 = g_base + A(0x30C480);
            add_site(g, "+3195BC", 0x3195BC, 5, e0, hk_mpP0, &R_mpP0);
            add_site(g, "+3195EB", 0x3195EB, 5, e1, hk_mpP1, &R_mpP1);
            add_site(g, "+319658", 0x319658, 5, e2, hk_mpP2, &R_mpP2);
            add_site(g, "+3196B1", 0x3196B1, 5, e3, hk_mpP3, &R_mpP3);
            add_site(g, "+318849", 0x318849, 5, e4, hk_mpP4, &R_mpP4);
        }
        if (mapPortN + mapLooseN > 0) {   /* (317) 拠点の表(マップごと 25227 + マップ、DLC 枠は 0x116F9 + マップ)もばらのファイルから */
            static const BYTE eb[] = {0x8D, 0x87, 0x8B, 0x62, 0x00, 0x00};   /* +745336 lea eax,[edi+0x628B] */
            Feature *g = add_feature("移植したマップの拠点の表・道", 1);
            L_mpBaseGo = g_base + A(0x745399);
            add_site(g, "+745336", 0x745336, 6, eb, hk_mpBase, &R_mpBase);
            {   /* (318) 道(画面外の移動)25133 + マップ(DLC 0x116EF)、門の道すじ 25306 + マップ(DLC 0x11704) */
                static const BYTE en[] = {0x8D, 0x87, 0x2D, 0x62, 0x00, 0x00}, eg[] = {0x8D, 0x86, 0xDA, 0x62, 0x00, 0x00};
                L_mpNavGo = g_base + A(0x6E6B05); L_mpGateGo = g_base + A(0x744936);
                add_site(g, "+6E6A97", 0x6E6A97, 6, en, hk_mpNav, &R_mpNav);
                add_site(g, "+7448B8", 0x7448B8, 6, eg, hk_mpGate, &R_mpGate);
            }
            {   /* (323) 小地図 +74A7A0(eax = マップ): 入口の cmp eax,0x20 / jg の所で、絵 0x11736 + マップ・配置 0x11FA2 + マップ の ばらのファイルが両方あれば DLC の道(+74A839)へ */
                static const BYTE em[] = {0x83, 0xF8, 0x20, 0x7F, 0x11};
                L_mpMiniGo = g_base + A(0x74A839); L_mpMiniJg = g_base + A(0x74A7D2);
                add_site(g, "+74A7BC", 0x74A7BC, 5, em, hk_mpMini, &R_mpMini);
            }
            {   /* (324) 道の節の細かい位置: 節の読み込み +6C79A0 の終わり +6C7A48(pop edi / fstp st(1) / pop esi / fstp st(0))で、
                   ファイルの節の 4 バイト目が 0xC0〜0xCF なら 位置を 1000 のマスの中の 250 刻み(0〜3)にする */
                static const BYTE ef[] = {0x5F, 0xDD, 0xD9, 0x5E, 0xDD, 0xD8};
                add_site(g, "+6C7A48", 0x6C7A48, 6, ef, hk_navFine, &R_navFine);
            }
            {   /* (326) もう一つの道の読み込み +745900(ecx = マップ)。+745917(push 0 ×3、ecx = マップ − 0x8C、eax = 番号)で 差し替え */
                static const BYTE e2[] = {0x6A, 0x00, 0x6A, 0x00, 0x6A, 0x00};
                L_mpNav2Go = g_base + A(0x74591D);
                add_site(g, "+745917", 0x745917, 6, e2, hk_mpNav2, &R_mpNav2);
            }
            {   /* (328) マップの物(+3008E0 の繰り返し → +2FEDE0)は 512 の枠を使い切ると その後の +2FEBA0(決まった 120 個、空きを確かめない)で落ちる(宛城)。
                   +2FEDE9 cmp [ebx+0xB10],0x200 / jae を 上限 mapObjLimit(既定 388 = 512 − 124)にする */
                static const BYTE eo[] = {0x81, 0xBB, 0x10, 0x0B, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x0F, 0x83, 0xDA, 0x01, 0x00, 0x00};
                int lim = GetPrivateProfileIntA("FreeMode", "MapObjLimit", 388, g_ini);
                if (lim < 64 || lim > 512) lim = 388;
                mapObjLimit = (DWORD)lim; L_mapObjNo = g_base + A(0x2FEFD3);
                add_site(g, "+2FEDE9", 0x2FEDE9, 16, eo, hk_mapObj, &R_mapObj);
            }
            {   /* (331) 部隊の配置のファイル(+390E10)は 140〜149 だけ(0x141 / 0x137 + 戦場)で、150 以上は 0(無い)になり 物の並べで落ちた。
                   150〜169 は [FreeMode] StageFileFrom(既定 143)の戦場のファイルを使う */
                static const BYTE ea[] = {0x8D, 0x91, 0x74, 0xFF, 0xFF, 0xFF}, eb2[] = {0x8D, 0x81, 0x74, 0xFF, 0xFF, 0xFF};
                int sf = GetPrivateProfileIntA("FreeMode", "StageFileFrom", 143, g_ini);
                if (sf < 0x8C || sf > 0x95) sf = 143;
                stgFrom = (DWORD)sf;
                {   /* (333) 1 つの機能は 8 か所まで(9 か所目で この組がまるごと入らなかった)ので 別の機能にする */
                    Feature *g2 = add_feature("150 以上の戦場の部隊の配置", 1);
                    add_site(g2, "+390E55", 0x390E55, 6, ea, hk_stgA, &R_stgA);
                    add_site(g2, "+390E79", 0x390E79, 6, eb2, hk_stgB, &R_stgB);
                }
            }
        }
        {   /* (338) [Sound] UnlockBgm / UnlockBgmDlc(日本語版だけ) */
            static const BYTE e_bt[] = {0x3D, 0x96, 0x00, 0x00, 0x00}, e_bd[] = {0x56, 0x8B, 0xF0, 0x81, 0xFE, 0x52, 0x03, 0x00, 0x00};
            Feature *fb;
            bgmUnlock = GetPrivateProfileIntA("Sound", "UnlockBgm", 0, g_ini) != 0;
            bgmUnlockDlc = GetPrivateProfileIntA("Sound", "UnlockBgmDlc", 0, g_ini) != 0;
            bgm_load();
            fb = add_feature("BGM の解禁", (bgmUnlock || bgmUnlockDlc || bgmSetN));
            add_site(fb, "+5B3400", 0x5B3400, 5, e_bt, hk_bgmTest, &R_bgmTest);
            add_site(fb, "+32C640", 0x32C640, 9, e_bd, hk_bgmDlc, &R_bgmDlc);
            {   /* (339) 曲の表を読んだ後(+337B63 call +324C50)で [BgmTable] を書き、DW8E_BgmTable.txt に元の表を書く */
                static const BYTE e_ba[] = {0xE8, 0xE8, 0xD0, 0xFE, 0xFF};
                Feature *fa = add_feature("曲の表の書き換え(BgmTable)", 1);
                P_bgmIdx = g_base + A(0x324C50);
                add_site(fa, "+337B63", 0x337B63, 5, e_ba, hk_bgmApply, &R_bgmApply);
                {   /* (340) +32B8DB lea ecx,[edi-0x17C]: 解禁した DLC の番号の曲は RES\B00ddd.bin を読む */
                    static const BYTE e_br[] = {0x8D, 0x8F, 0x84, 0xFE, 0xFF, 0xFF};
                    L_bgmRes = g_base + A(0x32B990);
                    add_site(fa, "+32B8DB", 0x32B8DB, 6, e_br, hk_bgmRes, &R_bgmRes);
                }
            }
        }
        f = add_feature("マップの差し替え", mapRemapN > 0 || mapPortN > 0);
        add_site(f, "+2FCCA0", 0x2FCCA0, 6, e_mr, hk_mapId, &R_mapId);
    }
    {   /* (311) [Debug] LinkProbe: LINKDATA の番号の大きさを聞く +5364D0(lea edx,[ecx-0x76E7])*/
        static const BYTE e_lp[] = {0x8D, 0x86, 0x19, 0x89, 0xFF, 0xFF};   /* (312) +5364D0 は呼ばれていなかった → 大きさ +5377EB・読む +537B05(どちらも lea eax,[esi-0x76E7]、esi = 番号) */
        lpOn = GetPrivateProfileIntA("Debug", "LinkProbe", 0, g_ini) != 0;
        if (lpOn && !lpCsInit) { InitializeCriticalSection(&lpCs); lpCsInit = 1; lpTick = GetTickCount(); }
        f = add_feature("LINKDATA の読み込みの調べ", lpOn && g_ver != 2);   /* 中国語版は DLC の番号の始まりが違う(0x778F)ので無し */
        add_site(f, "+5377EB", 0x5377EB, 6, e_lp, hk_linkProbe, &R_linkProbe);
        add_site(f, "+537B05", 0x537B05, 6, e_lp, hk_linkProbe2, &R_linkProbe2);
    }
    {   /* (282) [Base] MainCampMove: 拠点を配る +736910 の入口(sub esp,0xF5C) */
        static const BYTE e_mp2[] = {0x81, 0xEC, 0x5C, 0x0F, 0x00, 0x00, 0xA1};
        {   char mm2[8]; GetPrivateProfileStringA("Base", "MainCampMove", "", mm2, sizeof(mm2), g_ini);   /* (283) 設定を読む前に ここが来るので ini を直接見る */
            cpFixOn = GetPrivateProfileIntA("Conquest", "CompanionLvFix", 1, g_ini) != 0;   /* (310) */
            f = add_feature("本陣を移す", mm2[0] != 0 || rnFill[0] || rnFill[1] || rnProbe || cpFixOn || raidOn); }
        add_site(f, "+736910", 0x736910, 6, e_mp2, hk_mcmPre, &R_mcmPre);
    }
    {   /* (348) [Raid] RaidList: レイドシナリオの一覧の 6 つ目を出す・右の欄の文の番号・レイドの確定で 仮の枠と勝ち抜き */
        static const BYTE e_flt[] = {0x83, 0xF8, 0x6C, 0x0F, 0x95, 0xC0}, n_flt[] = {0xB0, 0x01, 0x90, 0x90, 0x90, 0x90};   /* cmp eax,6C / setne al → mov al,1 */
        static const BYTE e_tm[] = {0x6A, 0x34}, n_tm[] = {0x6A, 0x42}, e_rw[] = {0x6A, 0x16}, n_rw[] = {0x6A, 0x43};
        static const BYTE e_rs[] = {0x66, 0x89, 0x86, 0x12, 0x06, 0x00, 0x00};   /* mov [esi+0x612],ax */
        int k, hasT = 0, hasR = 0;
        for (k = 0; k < raidTxtN; k++) { if (raidTxtId[k] == 0x42) hasT = 1; if (raidTxtId[k] == 0x43) hasR = 1; }
        f = add_feature("勝ち抜きをレイドの一覧に", raidList);
        add_data_site(f, "+79C9CE", 0x79C9CE, 6, e_flt, n_flt);
        if (hasT) add_data_site(f, "+7AFF22", 0x7AFF22, 2, e_tm, n_tm);
        if (hasR) add_data_site(f, "+7AFFDC", 0x7AFFDC, 2, e_rw, n_rw);
        add_site(f, "+3EE766", 0x3EE766, 7, e_rs, hk_raidStage, &R_raidStage);
    }
    {   /* (291) [Reinforce] 待っている武将を戦場に出す +768760 の入口(sub esp,0x64 / mov eax,[esp+0x68]) */
        static const BYTE e_rn[] = {0x83, 0xEC, 0x64, 0x8B, 0x44, 0x24, 0x68};
        f = add_feature("増援の時間", rnOn || raidOn);
        add_site(f, "+768760", 0x768760, 7, e_rn, hk_rnRel, &R_rnRel);
    }
    {   /* (274) [Debug] MarriageProbe: 配偶者を決める +3A53C0(eax = 武将、cmp eax,0x836) */
        static const BYTE e_mp[] = {0x3D, 0x36, 0x08, 0x00, 0x00, 0x77, 0x3F, 0x8B, 0x0D};
        famOn = GetPrivateProfileIntA("Conquest", "FamilyExtra", 0, g_ini) != 0 && g_ver != 1;   /* (304)(307 英語版は無し) */
        fam_markConfig();   /* (308) */
        famMax[1] = GetPrivateProfileIntA("Conquest", "FamilySpouseMax", -1, g_ini);   /* (309) 配偶者の上限(枠の 1 人を含む、-1 = 無し) */
        famMax[0] = GetPrivateProfileIntA("Conquest", "FamilySwornMax", -1, g_ini);    /* (309) 義兄弟の上限(枠の 2 人を含む、-1 = 無し) */
        if (famOn) mod_log("[追加の家族] (309) 上限: 配偶者 %d 人 / 義兄弟 %d 人(-1 = 無し、枠の分を含む)", famMax[1], famMax[0]);
        f = add_feature("結婚の調べ", mpOn || famOn);
        add_site(f, "+3A53C0", 0x3A53C0, 5, e_mp, hk_mp, &R_mp);
    }
    {   /* (93) 争覇モード: 経験値の倍率(武将の記録 [9C3B8C]+番号×0xD4 の +0x38 = 総合経験値に足す 4 か所) */
        static const BYTE e_x0[] = {0x0F, 0xBF, 0x07, 0x69, 0xC9, 0xD4, 0x00, 0x00, 0x00};   /* +385980 movsx eax,word [edi] / imul ecx,ecx,0xD4 */
        static const BYTE e_x1[] = {0x8B, 0x54, 0x24, 0x24, 0x5D, 0x89, 0x7A, 0x04};         /* +45E61E mov edx,[esp+24] / pop ebp / mov [edx+4],edi */
        static const BYTE e_x2[] = {0x8B, 0xB0, 0x84, 0x00, 0x00, 0x00};                     /* +4838F6 mov esi,[eax+0x84] */
        static const BYTE e_x3[] = {0x8B, 0x4E, 0x38, 0x8D, 0x04, 0x11};                     /* +387806 mov ecx,[esi+38] / lea eax,[ecx+edx] */
        static const BYTE e_xc[] = {0x83, 0x44, 0x24, 0x10, 0x1C};                           /* +71DCDA add dword [esp+10],1C */
        int gOn = cfg.growMul[0] != 1.0 || cfg.growMul[1] != 1.0;   /* (164) */
        f = add_feature("経験値の倍率(戦場から帰った時)", cfg.expMul[0] != 1.0 || cfg.expBatRand || gOn);
        add_site(f, "+385980", 0x385980, 9, e_x0, hk_expBattle, &R_expBattle);
        add_site(f, "+71DCDA", 0x71DCDA, 5, e_xc, hk_expCalc, &R_expCalc);
        f = add_feature("経験値の倍率(戦場のミッション)", cfg.expMul[1] != 1.0);
        add_site(f, "+45E61E", 0x45E61E, 8, e_x1, hk_expRequest, &R_expRequest);
        f = add_feature("経験値の倍率(コマンド)", cfg.expMul[2] != 1.0 || cfg.expCmdRand || gOn);
        add_site(f, "+4838F6", 0x4838F6, 6, e_x2, hk_expOtherB, &R_expOtherB);
        add_site(f, "+387806", 0x387806, 6, e_x3, hk_expOtherA, &R_expOtherA);
        {   static const BYTE e_fp[] = {0x8B, 0xCB, 0x8D, 0x74, 0x24, 0x50};   /* (169) +3EEDA9 mov ecx,ebx / lea esi,[esp+50] */
            f = add_feature("フリーモードのランダム設定の候補", !cfg.fpOn[0] || !cfg.fpOn[1] || !cfg.fpOn[2]);
            add_site(f, "+3EEDA9", 0x3EEDA9, 6, e_fp, hk_freePool, &R_freePool); }
        {   static const BYTE e_fs[] = {0x66, 0x89, 0x88, 0x12, 0x06, 0x00, 0x00};   /* (175) +47C774 mov [eax+0x612],cx(フリーの侵攻戦の確定) */
            int nm = 0;
            fsStageV = cfg.fsStage;
            {   /* (177) [FreeMode] StageMap=地域:戦場の番号,地域:戦場の番号 …(地域 0〜23 を選んだ時の戦場) */
                char s[512], *q = s;
                GetPrivateProfileStringA("FreeMode", "StageMap", "", s, sizeof(s), g_ini);
                while (*q) {
                    int a1, a2, used = 0;
                    if (sscanf(q, " %d : %d%n", &a1, &a2, &used) >= 2 && a1 >= 0 && a1 < 24 && a2 >= 0 && a2 <= 0xB3 &&
                        !(a2 <= 23 || a2 == 28 || a2 == 29 || (a2 >= 140 && a2 <= 149))) {   /* (178) 24〜27 などは落ちる(ユーザーの試験) */
                        mod_log("[エラー] [FreeMode] StageMap の 戦場の番号 %d は使えません(使えるのは 0〜23、28、29、140〜149)。地域 %d は置き換えません。", a2, a1);
                    } else if (sscanf(q, " %d : %d%n", &a1, &a2, &used) >= 2 && a1 >= 0 && a1 < 24 && a2 >= 0 && a2 <= 0xB3) {
                        fsMap[a1] = a2; nm++;
                        mod_log("[設定] フリーモードの侵攻戦: 地域 %d を選ぶと 戦場の番号 %d", a1, a2);
                    }
                    while (*q && *q != ',') q++;
                    if (*q == ',') q++;
                }
            }
            {   /* (217) [Conquest] StageMap=地域:番号,…(争覇の 地域の戦場を置き換える。使える番号は FreeMode と同じ) */
                char s[256], *q = s;
                int k;
                for (k = 0; k < 24; k++) cqMap[k] = -1;
                cqMapN = 0;
                GetPrivateProfileStringA("Conquest", "StageMap", "", s, sizeof(s), g_ini);
                while (*q) {
                    int a1, a2, used = 0;
                    if (sscanf(q, " %d : %d%n", &a1, &a2, &used) >= 2 && a1 >= 0 && a1 < 24) {
                        int pc = 100, ok = 0;
                        char *r2 = q;
                        cqListN[a1] = 0;
                        while (*r2 && *r2 != ':') r2++;
                        if (*r2 == ':') r2++;
                        while (*r2 && *r2 != ',' && *r2 != '@') {   /* (360) 「7:29|151|162@50」 */
                            int v = (int)strtol(r2, &r2, 10);
                            if (v <= 23 || v == 28 || v == 29 || (v >= 140 && v <= 149) || (v >= 150 && v <= 169 && mapPort[v])) {
                                if (cqListN[a1] < 16) cqList[a1][cqListN[a1]++] = (short)v; ok = 1;
                            } else mod_log("[エラー] [Conquest] StageMap の 戦場の番号 %d は使えません(0〜23、28、29、140〜149、MapPort の 150〜169)。", v);
                            while (*r2 == ' ' || *r2 == '|' || *r2 == '/') r2++;
                            if (!(*r2 >= '0' && *r2 <= '9')) break;
                        }
                        while (*r2 && *r2 != ',' && *r2 != '@') r2++;
                        if (*r2 == '@') pc = atoi(r2 + 1);   /* (284) 「7:29@50」= 50 % */
                        if (pc < 0) pc = 0;
                        if (pc > 100) pc = 100;
                        if (ok) { cqMap[a1] = cqList[a1][0]; cqPct[a1] = pc; cqMapN++; mod_log("[設定] 争覇: 地域 %d の戦場を 番号 %d ほか %d 個から(%d %%)", a1, cqList[a1][0], cqListN[a1], pc); }
                    }
                    while (*q && *q != ',') q++;
                    if (*q == ',') q++;
                }
                bpOn = GetPrivateProfileIntA("Debug", "BaseProbe", 0, g_ini);   /* (217) 1 = 表と拠点 / (221) 2 = 拠点の持ち主が変わるたびに 軍の記録 */
            }
            {   /* (219) [BaseUpgrade] 拠点強化のコスト(争覇 = 物資 / フリー = 特典ポイント) */
                static const char *kl[2] = {"LevelCost", "FreeLevelCost"}, *kr[2] = {"RebuildCost", "FreeRebuildCost"}, *km[2] = {"CostMul", "FreeCostMul"};
                char s2[128];
                int m, k, n;
                buOn = 0;
                for (m = 0; m < 2; m++) {
                    for (k = 0; k < 3; k++) buLv[m][k] = -1;
                    for (k = 0; k < 4; k++) buRe[m][k] = -1;
                    GetPrivateProfileStringA("BaseUpgrade", kl[m], "", s2, sizeof(s2), g_ini);
                    if (s2[0]) {
                        n = sscanf(s2, " %d , %d , %d", &buLv[m][0], &buLv[m][1], &buLv[m][2]);
                        for (k = n < 1 ? 0 : n; k < 3; k++) buLv[m][k] = n >= 1 ? buLv[m][n - 1] : -1;
                    }
                    GetPrivateProfileStringA("BaseUpgrade", kr[m], "", s2, sizeof(s2), g_ini);
                    if (s2[0]) {
                        n = sscanf(s2, " %d , %d , %d , %d", &buRe[m][0], &buRe[m][1], &buRe[m][2], &buRe[m][3]);
                        for (k = n < 1 ? 0 : n; k < 4; k++) buRe[m][k] = n >= 1 ? buRe[m][n - 1] : -1;
                    }
                    for (k = 0; k < 3; k++) if (buLv[m][k] > 3000000 / (m ? 20 : 1)) buLv[m][k] = 3000000 / (m ? 20 : 1);
                    for (k = 0; k < 4; k++) if (buRe[m][k] > 3000000 / (m ? 20 : 1)) buRe[m][k] = 3000000 / (m ? 20 : 1);
                    GetPrivateProfileStringA("BaseUpgrade", km[m], "1", s2, sizeof(s2), g_ini);
                    buMul[m] = atof(s2);
                    if (buMul[m] < 0 || buMul[m] > 100) buMul[m] = 1;
                    for (k = 0; k < 3; k++) if (buLv[m][k] >= 0) buOn = 1;
                    for (k = 0; k < 4; k++) if (buRe[m][k] >= 0) buOn = 1;
                    if (buMul[m] != 1.0) buOn = 1;
                    mod_log("[設定] 拠点強化(%s): レベルアップ %d,%d,%d / 改築 %d,%d,%d,%d(-1 = ゲーム × %.2f)", m ? "フリー 特典ポイント" : "争覇 物資",
                            buLv[m][0], buLv[m][1], buLv[m][2], buRe[m][0], buRe[m][1], buRe[m][2], buRe[m][3], buMul[m]);
                }
            }
            {   /* (224) [BaseEffect] 攻撃・防御・補給拠点の効果の表(持っている数 0〜20 → 値)。ゲームは 1 つの表 +902E78 を 3 つで使う */
                static const char *kn[3] = {"AttackTable", "DefenseTable", "SupplyTable"}, *jn[3] = {"攻撃", "防御", "補給"};
                char s2[512], *q;
                int t, k, n, v;
                DWORD gt = g_base + A(0x902E78);
                for (t = 0; t < 3; t++) {
                    {   static const DWORD gdef[21] = {100, 150, 180, 200, 230, 250, 270, 290, 300, 310, 320, 330, 340, 350, 360, 370, 380, 390, 400, 400, 400};
                        int ok = !IsBadReadPtr((void *)gt, 84) && rdw(gt) == 100 && rdw(gt + 4) > 100 && rdw(gt + 4) < 1000;
                        for (k = 0; k < 21; k++) beT[t][k] = ok ? rdw(gt + k * 4) : gdef[k]; }
                    beOn[t] = 0;
                    GetPrivateProfileStringA("BaseEffect", kn[t], "", s2, sizeof(s2), g_ini);
                    q = s2; n = 0; v = -1;
                    while (*q && n < 20) {
                        int used = 0;
                        if (sscanf(q, " %d%n", &v, &used) < 1) break;
                        if (v < 0) v = 0;
                        if (v > 100000) v = 100000;
                        beT[t][1 + n++] = (DWORD)v;
                        q += used;
                        while (*q == ' ' || *q == ',') q++;
                    }
                    if (n) {
                        for (k = 1 + n; k < 21; k++) beT[t][k] = (DWORD)v;
                        beOn[t] = 1;
                        mod_log("[設定] %s拠点の効果の表(1〜5 個): %lu,%lu,%lu,%lu,%lu …(ゲーム %lu,%lu,%lu,%lu,%lu)", jn[t], beT[t][1], beT[t][2], beT[t][3], beT[t][4], beT[t][5],
                                150UL, 180UL, 200UL, 230UL, 250UL);
                    }
                }
            }
            {   /* (225) [BaseEffect] HPCap: 戦場の体力(最大体力)の上限。ゲームは 体力 × 強さ × 防御拠点の倍率 を 1000 で止める */
                char s3[32];
                GetPrivateProfileStringA("BaseEffect", "HPCap", "0", s3, sizeof(s3), g_ini);
                beHpCap = atof(s3);
                if (beHpCap <= 0) beHpCap = 1000.0;
                if (beHpCap < 1000) beHpCap = 1000.0;
                if (beHpCap > 30000) beHpCap = 30000.0;
                if (beHpCap != 1000.0) mod_log("[設定] 戦場の体力の上限 %.0f(ゲーム 1000)", beHpCap);
                dlMode = GetPrivateProfileIntA("BaseEffect", "DefenseLive", 0, g_ini);   /* (226) */
                bqOn = GetPrivateProfileIntA("Debug", "BaseCrowdProbe", 0, g_ini) != 0;   /* (232) */
                swProbe = GetPrivateProfileIntA("Debug", "SwitchProbe", 0, g_ini) != 0;   /* (248) */
                aswMode = GetPrivateProfileIntA("AI", "AISwitch", 0, g_ini); if (aswMode < 0 || aswMode > 2) aswMode = 0;   /* (254) */
                {   char t[128], *q; int *dst; int pass;   /* (255) */
                    for (pass = 0; pass < 2; pass++) {
                        GetPrivateProfileStringA("AI", pass ? "SwitchMotions" : "SwitchAttackMotions", pass ? "" : "817,818,848", t, sizeof(t), g_ini);
                        dst = pass ? aswMot : aswAtkMot; if (pass) aswMotN = 0; else aswAtkN = 0;
                        for (q = t; *q; ) { char *e2; long v = strtol(q, &e2, 10); if (e2 == q) { q++; continue; } if (v > 0 && v < 0x10000) { if (pass) { if (aswMotN < 8) dst[aswMotN++] = (int)v; } else if (aswAtkN < 8) dst[aswAtkN++] = (int)v; } q = e2; } } }
                {   char t[128], *q = t; aswRepN = 0;   /* (257) SwitchReplace=848:847,817:847 … */
                    GetPrivateProfileStringA("AI", "SwitchReplace", "848:847", t, sizeof(t), g_ini);
                    while (*q && aswRepN < 8) { char *e2; long a = strtol(q, &e2, 10), b; if (e2 == q) { q++; continue; } q = e2; if (*q != ':') continue; b = strtol(q + 1, &e2, 10); q = e2;
                        if (a > 0 && a < 0x10000 && b > 0 && b < 0x10000) { aswRepFrom[aswRepN] = (int)a; aswRepTo[aswRepN] = (int)b; aswRepN++; } } }
                aswQuietMs = GetPrivateProfileIntA("AI", "SwitchQuietMs", 600, g_ini); if (aswQuietMs < 0 || aswQuietMs > 5000) aswQuietMs = 600;
                if (aswMode) mod_log("[設定] 武器の切り替えの動作: %s", aswMode == 1 ? "AI は SwitchAttackMotions に入れない" : "SwitchReplace で置き換える(全員)");
                rsEnable = GetPrivateProfileIntA("Rescue", "Enable", 0, g_ini) != 0;   /* (248) */
                rsBelow = GetPrivateProfileIntA("Rescue", "HpBelow", 30, g_ini); if (rsBelow < 1 || rsBelow > 99) rsBelow = 30;
                rsTo = GetPrivateProfileIntA("Rescue", "HealTo", 100, g_ini); if (rsTo < 1 || rsTo > 100) rsTo = 100;
                rsCool = GetPrivateProfileIntA("Rescue", "Cooldown", 60, g_ini); if (rsCool < 0 || rsCool > 3600) rsCool = 60;
                rsRange = (float)GetPrivateProfileIntA("Rescue", "Range", 400, g_ini); if (rsRange < 50 || rsRange > 5000) rsRange = 400;
                if (rsEnable) mod_log("[設定] 手当て: 味方の武将の HP が %d%% より少ない時 %.0f 以内に近づくと %d%% まで回復(同じ武将は %d 秒あける)", rsBelow, rsRange, rsTo, rsCool);
                gsN[0] = GetPrivateProfileIntA("Base", "GarrisonSoldiers", 0, g_ini);   /* (241) */
                gsN[1] = GetPrivateProfileIntA("Base", "GarrisonSoldiersAlly", 0, g_ini);
                {   int w; for (w = 0; w < 2; w++) { if (gsN[w] < 2) gsN[w] = 0; if (gsN[w] > 32) gsN[w] = 32; } }
                if (gsN[0] || gsN[1]) mod_log("[設定] 拠点の兵の組の 隊員ごとの兵の上限 敵 %d / 味方 %d(0 = そのまま、ゲームは 30 か 9)", gsN[0], gsN[1]);
                bqRange = GetPrivateProfileIntA("Debug", "BaseCrowdRange", 2000, g_ini);
                if (bqRange < 300 || bqRange > 10000) bqRange = 2000;
                if (dlMode < 0 || dlMode > 2) dlMode = 0;
                if (dlMode) mod_log("[設定] 防御拠点の数が変わったら 体力を掛け直す(%s)", dlMode == 1 ? "プレイヤーだけ" : "プレイヤーと武将・兵");
            }
            {   /* (218) [Base] 拠点のランダム・耐久力 */
                char s2[128];
                int k, a, b;
                static const char *nm[2] = {"Ally", "Enemy"};
                for (k = 0; k < 2; k++) {
                    char key[32];
                    wsprintfA(key, "Random%s", nm[k]);
                    bsPct[k] = GetPrivateProfileIntA("Base", key, 0, g_ini);
                    if (bsPct[k] < 0) bsPct[k] = 0;
                    if (bsPct[k] > 100) bsPct[k] = 100;
                    wsprintfA(key, "RandomLevel%s", nm[k]);
                    GetPrivateProfileStringA("Base", key, "1-4", s2, sizeof(s2), g_ini);
                    if (sscanf(s2, " %d - %d", &a, &b) < 2) b = a = atoi(s2);
                    if (a < 1) a = 1;
                    if (a > 4) a = 4;
                    if (b > 4) b = 4;
                    if (b < a) b = a;
                    bsLv[k][0] = a; bsLv[k][1] = b;
                }
                GetPrivateProfileStringA("Base", "RandomWeight", "1,1,1", s2, sizeof(s2), g_ini);
                if (sscanf(s2, " %d , %d , %d", &bsW[0], &bsW[1], &bsW[2]) < 3) { bsW[0] = bsW[1] = bsW[2] = 1; mod_log("[エラー] [Base] RandomWeight=%s が読めません(補給,攻撃,防御 の重み)", s2); }
                for (k = 0; k < 3; k++) if (bsW[k] < 0) bsW[k] = 0;
                bsOn = (bsPct[0] > 0 || bsPct[1] > 0) && bsW[0] + bsW[1] + bsW[2] > 0;
                {   /* (281) MainCampMove=戦場:味方[/敵],… / BaseList */
                    char mm[256], *p;
                    blOn = GetPrivateProfileIntA("Base", "BaseList", 0, g_ini) != 0;
                    GetPrivateProfileStringA("Base", "MainCampMove", "", mm, sizeof(mm), g_ini);
                    mcmN = 0;
                    for (p = mm; *p && mcmN < 16; ) {
                        int st2, al = -1, en = -1, nn = 0;
                        while (*p == ' ' || *p == ',') p++;
                        if (!*p) break;
                        if (sscanf(p, "%d : %d > %d%n", &st2, &al, &en, &nn) >= 3) {   /* (283) 拠点 a の本陣を b へ(侵攻・防衛どちらの軍でも) */
                            mcmSt[mcmN] = st2; mcmIdx[mcmN][0] = al; mcmIdx[mcmN][1] = en; mcmBy[mcmN] = 1; mcmN++;
                            mod_log("[設定] (283) 戦場 %d: 拠点 %d にある本陣を 拠点 %d に移す(味方・敵どちらでも)", st2, al, en);
                        } else if (sscanf(p, "%d : %d / %d%n", &st2, &al, &en, &nn) >= 3 || (en = -1, sscanf(p, "%d : %d%n", &st2, &al, &nn) >= 2)) {
                            mcmSt[mcmN] = st2; mcmIdx[mcmN][0] = al; mcmIdx[mcmN][1] = en; mcmBy[mcmN] = 0; mcmN++;
                            mod_log("[設定] (281) 戦場 %d の本陣を 味方 拠点 %d / 敵 拠点 %d に移す(-1 = そのまま)", st2, al, en);
                        } else { mod_log("[エラー] [Base] MainCampMove の「%s」が読めません(戦場:味方の拠点/敵の拠点)", p); break; }
                        p += nn > 0 ? nn : 1;
                        while (*p && *p != ',') p++;
                    }
                }
                {   /* (231) MainCampLevelAlly / Enemy、SubCampLevelAlly / Enemy(「2-4」、空 = そのまま) */
                    static const char *ck[2][2] = {{"MainCampLevelAlly", "MainCampLevelEnemy"}, {"SubCampLevelAlly", "SubCampLevelEnemy"}};
                    int c, sd;
                    for (c = 0; c < 2; c++) for (sd = 0; sd < 2; sd++) {
                        bsCampLv[c][sd][0] = bsCampLv[c][sd][1] = 0;
                        GetPrivateProfileStringA("Base", ck[c][sd], "", s2, sizeof(s2), g_ini);
                        if (!s2[0]) continue;
                        if (sscanf(s2, " %d - %d", &a, &b) < 2) b = a = atoi(s2);
                        if (a < 1 || a > 4) continue;
                        if (b < a) b = a;
                        if (b > 4) b = 4;
                        bsCampLv[c][sd][0] = a; bsCampLv[c][sd][1] = b;
                        bsOn = 1;
                        mod_log("[設定] %s(%s)の Lv を %d〜%d に", c ? "副本陣" : "本陣", sd ? "敵" : "味方", a, b);
                    }
                }
                GetPrivateProfileStringA("Base", "DurabilityLv", "1,1,1,1", s2, sizeof(s2), g_ini);
                if (sscanf(s2, " %lf , %lf , %lf , %lf", &bsDurLv[0], &bsDurLv[1], &bsDurLv[2], &bsDurLv[3]) < 4) { bsDurLv[0] = bsDurLv[1] = bsDurLv[2] = bsDurLv[3] = 1; mod_log("[エラー] [Base] DurabilityLv=%s が読めません(Lv1,Lv2,Lv3,Lv4 の倍率)", s2); }
                GetPrivateProfileStringA("Base", "DurabilityCamp", "1", s2, sizeof(s2), g_ini);
                {   int nc = sscanf(s2, " %lf , %lf , %lf , %lf", &bsDurCampLv[0], &bsDurCampLv[1], &bsDurCampLv[2], &bsDurCampLv[3]);   /* (248) 1 つ = 全部、4 つ = Lv1〜Lv4 */
                    if (nc < 1) bsDurCampLv[0] = 1;
                    if (nc < 4) bsDurCampLv[1] = bsDurCampLv[2] = bsDurCampLv[3] = bsDurCampLv[0];
                    bsDurCamp = bsDurCampLv[0]; }
                for (k = 0; k < 4; k++) { if (bsDurLv[k] < 0.01 || bsDurLv[k] > 100) bsDurLv[k] = 1; if (bsDurCampLv[k] < 0.01 || bsDurCampLv[k] > 100) bsDurCampLv[k] = 1; }
                bsDurOn = bsDurLv[0] != 1 || bsDurLv[1] != 1 || bsDurLv[2] != 1 || bsDurLv[3] != 1 || bsDurCampLv[0] != 1 || bsDurCampLv[1] != 1 || bsDurCampLv[2] != 1 || bsDurCampLv[3] != 1;
                if (bsOn) mod_log("[設定] 拠点のランダム: 味方 %d %%(Lv%d〜%d)/ 敵 %d %%(Lv%d〜%d)、重み 補給 %d / 攻撃 %d / 防御 %d",
                                  bsPct[0], bsLv[0][0], bsLv[0][1], bsPct[1], bsLv[1][0], bsLv[1][1], bsW[0], bsW[1], bsW[2]);
                if (bsDurOn) mod_log("[設定] 拠点の耐久力の倍率: Lv1 %.2f / Lv2 %.2f / Lv3 %.2f / Lv4 %.2f / 本陣・副本陣 Lv1〜4 %.2f / %.2f / %.2f / %.2f", bsDurLv[0], bsDurLv[1], bsDurLv[2], bsDurLv[3], bsDurCampLv[0], bsDurCampLv[1], bsDurCampLv[2], bsDurCampLv[3]);
            }
            {   /* (179) [FreeMode] ExtraStages=28,29: フリーモードの戦場の一覧に足す番号(使えるのは 28・29・143〜149) */
                char s[256], *q = s;
                int ne = 0;
                GetPrivateProfileStringA("FreeMode", "ExtraStages", "", s, sizeof(s), g_ini);
                while (*q) {
                    int v;
                    if (sscanf(q, " %d", &v) == 1) {
                        if (v == 28 || v == 29 || (v >= 143 && v <= 169)) {   /* (329) 150〜169 も */
                            char key[32], nm[128];
                            const char *defJ = v == 29 ? "前作 許昌(護衛)" : v == 28 ? "前作 洛陽(暗殺)" : "北平(BGM 違い)";
                            const char *defE = v == 29 ? "DW7 Xuchang (Escort)" : v == 28 ? "DW7 Luoyang (Assassination)" : "Beiping (other BGM)";
                            const char *defC = v == 29 ? "前作 許昌(護衛)" : v == 28 ? "前作 洛陽(暗殺)" : "北平(其他BGM)";   /* (374) 繁体字(Big5)に */
                            int lg = mod_lang();
                            fsExtra[v] = v == raidHideSt ? 2 : 1; ne++;   /* (354) 2 = 一覧に出さない(勝ち抜きの戦場) */
                            /* (189) 名前(ini は UTF-8)。版ごとに別の名前: 日本語版 StageName番号(Shift-JIS に)、
                               英語版 StageName番号_EN(半角の英数字だけ)、中国語版 StageName番号_CN(繁体字。(374) Big5 に変える) */
                            wsprintfA(key, lg == 1 ? "StageName%d_EN" : lg == 2 ? "StageName%d_CN" : "StageName%d", v);
                            GetPrivateProfileStringA("FreeMode", key, lg == 0 ? defJ : lg == 1 ? defE : defC, nm, sizeof(nm), g_ini);
                            if (lg == 1) {   /* 英語版は半角だけ(日本語・漢字は出ない) */
                                const BYTE *b = (const BYTE *)nm;
                                while (*b && *b < 0x80) b++;
                                if (*b) { mod_log("[エラー] [FreeMode] %s は半角の英数字だけにしてください。既定の名前にします。", key); lstrcpynA(nm, defE, sizeof(nm)); }
                            }
                            if (lg == 0) {   /* 日本語版は Shift-JIS に */
                                WCHAR w[64];
                                int wl = MultiByteToWideChar(CP_UTF8, 0, nm, -1, w, 63);
                                if (wl > 0) { w[63] = 0; WideCharToMultiByte(932, 0, w, -1, fsName[v], sizeof(fsName[v]) - 1, NULL, NULL); }
                            } else if (lg == 2) {   /* (374) 中国語版は Big5 に */
                                WCHAR w[64];
                                int wl = MultiByteToWideChar(CP_UTF8, 0, nm, -1, w, 63);
                                if (wl > 0) { w[63] = 0; WideCharToMultiByte(950, 0, w, -1, fsName[v], sizeof(fsName[v]) - 1, NULL, NULL); }
                            } else lstrcpynA(fsName[v], nm, sizeof(fsName[v]));
                            mod_log("[設定] フリーモードの戦場の一覧に 番号 %d を足す(名前 %s)", v, nm);
                        }
                        else mod_log("[エラー] [FreeMode] ExtraStages の %d は足せません(使えるのは 28、29、143〜169)", v);
                    }
                    while (*q && *q != ',') q++;
                    if (*q == ',') q++;
                }
                if (ne) {
                    static const BYTE e_ls[] = {0x57, 0x8B, 0x7C, 0x24, 0x08};   /* +7A3110 push edi / mov edi,[esp+8] */
                    f = add_feature("フリーモードの戦場の一覧に足す", 1);
                    add_site(f, "+7A3110", 0x7A3110, 5, e_ls, hk_landSel, &R_landSel);
                    {   static const BYTE e_ln[] = {0xD9, 0x5F, 0x44, 0x89, 0x47, 0x38};   /* (180) +3EF96D fstp [edi+44] / mov [edi+38],eax(名前の無い番号) */
                        add_site(f, "+3EF96D", 0x3EF96D, 6, e_ln, hk_landName, &R_landName); }
                    {   static const BYTE e_dn[] = {0x8D, 0x88, 0x74, 0xFF, 0xFF, 0xFF};   /* (327) +5ADB60 lea ecx,[eax-0x8C](DLC の枠 140〜149 の名前) */
                        add_site(f, "+5ADB60", 0x5ADB60, 6, e_dn, hk_dlcName, &R_dlcName); }
                    {   /* (336) 設定の画面の「戦場」の名前: +7DF207(DLC の表を直に読む)を hk_fsRowName、+7DC958 の cmp ecx,9 を 0x27(150〜179 も +5ADB60 へ)。
                           ほかの版の場所は調べていないので 別の機能(日本語版だけ)にする */
                        static const BYTE e_rn[] = {0x8D, 0x90, 0x74, 0xFF, 0xFF, 0xFF}, e_c9[] = {0x83, 0xF9, 0x09}, n_c9[] = {0x83, 0xF9, 0x27};
                        Feature *f2 = add_feature("足した戦場の名前(設定の画面)", 1);
                        L_fsRowGo = g_base + A(0x7DF2A2);
                        add_site(f2, "+7DF207", 0x7DF207, 6, e_rn, hk_fsRowName, &R_fsRowName);
                        add_data_site(f2, "+7DC958", 0x7DC958, 3, e_c9, n_c9);
                        {   static const BYTE e_r2[] = {0x8D, 0x88, 0x74, 0xFF, 0xFF, 0xFF};   /* (337) +7DC952 lea ecx,[eax-0x8C]: 28・29 なども名前を出す */
                            L_fsRow2Go = g_base + A(0x7DC9E1);
                            add_site(f2, "+7DC952", 0x7DC952, 6, e_r2, hk_fsRowName2, &R_fsRowName2); } }
                }
            }
            {   /* (343) [FreeMode] RandomStage(日本語版だけ): +3EF038 mov [ecx+0x1D28],eax */
                static const BYTE e_rs[] = {0x89, 0x81, 0x28, 0x1D, 0x00, 0x00};
                Feature *f3;
                fsRandMode = GetPrivateProfileIntA("FreeMode", "RandomStage", 0, g_ini);
                f3 = add_feature("フリーモードのランダムの戦場", fsRandMode >= 1 && fsRandMode <= 3);
                add_site(f3, "+3EF038", 0x3EF038, 6, e_rs, hk_frStage, &R_frStage);
            }
            {   int i, nv = 0; for (i = 0x96; i <= 0xA9; i++) nv += mapPort[i];   /* (334) 150〜169 の移植が有れば 仮の枠のために入れる */
            f = add_feature("フリーモードの侵攻戦の戦場の番号(試験)", cfg.fsStage >= 0 || nm > 0 || nv);
            add_site(f, "+47C774", 0x47C774, 7, e_fs, hk_fsCommit, &R_fsCommit);
            add_site(f, "+47CC07", 0x47CC07, 7, e_fs, hk_fsCommit2, &R_fsCommit2);   /* (176) 種類 0 の側 */
            if (nv) {   /* (334) ほかの 2 つの確定(mov [esi+0x612],ax) */
                static const BYTE e_va[] = {0x66, 0x89, 0x86, 0x12, 0x06, 0x00, 0x00};
                add_site(f, "+47C3E7", 0x47C3E7, 7, e_va, hk_vsA, &R_vsA);
                add_site(f, "+47C52C", 0x47C52C, 7, e_va, hk_vsB, &R_vsB);
            } } }
        {   static const BYTE e_c1[] = {0x0F, 0xBF, 0x8E, 0x12, 0x06, 0x00, 0x00};   /* (217) +517DF0 movsx ecx,word [esi+612] */
            static const BYTE e_c2[] = {0x0F, 0xBF, 0x85, 0x12, 0x06, 0x00, 0x00};   /* +51A3D6 movsx eax,word [ebp+612] */
            {   /* (224) 拠点の効果: 表 +902E78 を読む命令を DLL の表に向ける。攻撃 = 与えるダメージ ×(1 + 値 × 0.0025)(+642D00)・AI の見積もり(+77893A)、
                   防御 = 最大体力 ×(値 + 100)÷ 200(+7681DB / +767BA8 / +767BAF)・AI(+778BB3)、補給 = 兵力の回復 × 値 ÷ 100(+70F468) */
                BYTE b_e1[7] = {0x8B, 0x04, 0x85}, b_e2[7] = {0x8B, 0x14, 0x85}, b_e3[7] = {0xDB, 0x04, 0x85}, b_e4[8] = {0x0F, 0xAF, 0x14, 0x8D};
                DWORD dsp = g_base + A(0x902E78);
                memcpy(b_e1 + 3, &dsp, 4); memcpy(b_e2 + 3, &dsp, 4); memcpy(b_e3 + 3, &dsp, 4); memcpy(b_e4 + 4, &dsp, 4);
                f = add_feature("攻撃拠点の効果", beOn[0]);
                add_disp_site(f, "+642D00", 0x642D00, 7, b_e1, 3, &beT[0][0]);
                add_disp_site(f, "+77893A", 0x77893A, 7, b_e1, 3, &beT[0][0]);
                f = add_feature("防御拠点の効果", beOn[1]);
                add_disp_site(f, "+7681DB", 0x7681DB, 7, b_e1, 3, &beT[1][0]);
                add_disp_site(f, "+767BA8", 0x767BA8, 7, b_e2, 3, &beT[1][0]);
                add_disp_site(f, "+767BAF", 0x767BAF, 7, b_e3, 3, &beT[1][0]);
                add_disp_site(f, "+778BB3", 0x778BB3, 7, b_e1, 3, &beT[1][0]);
                f = add_feature("補給拠点の効果", beOn[2]);
                add_disp_site(f, "+70F468", 0x70F468, 8, b_e4, 4, &beT[2][0]);
            }
            {   /* (229) [Debug] GaugeProbe */
                static const BYTE e_tb[] = {0x83, 0xEC, 0x38, 0x33, 0xC0};
                tbOn = GetPrivateProfileIntA("Debug", "GaugeProbe", 0, g_ini) != 0;
                f = add_feature("HP ゲージの調べ", tbOn);
                add_site(f, "+7A77A0", 0x7A77A0, 5, e_tb, hk_tbProbe, &R_tbProbe);
            }
            {   /* (225) 体力の計算(+768xxx / +767xxx、[esi+0x14] = min(体力 × 強さ × 防御拠点の倍率, 1000))の 1000([8A03E0] double)を HPCap に */
                BYTE b_hc[6] = {0xDD, 0x05};
                DWORD dsp = g_base + A(0x8A03E0);
                memcpy(b_hc + 2, &dsp, 4);
                f = add_feature("戦場の体力の上限", beHpCap != 1000.0);
                add_disp_site(f, "+768178", 0x768178, 6, b_hc, 2, &beHpCap);
                add_disp_site(f, "+767BF6", 0x767BF6, 6, b_hc, 2, &beHpCap);
            }
            {   /* (220) 拠点強化のコスト: +6F7A30 / +6F79E0 を bu_cost に置き換える */
                static const BYTE e_bl[] = {0x83, 0xF8, 0x05, 0x77, 0x3E};
                static const BYTE e_br[] = {0x83, 0xF8, 0x05, 0x77, 0x3F};
                f = add_feature("拠点強化のコスト", buOn);
                add_site(f, "+6F7A30", 0x6F7A30, 5, e_bl, hk_buLv, &R_buLv);
                add_site(f, "+6F79E0", 0x6F79E0, 5, e_br, hk_buRe, &R_buRe);
            }
            f = add_feature("争覇の戦場の置き換え", cqMapN > 0);
            add_site(f, "+517DF0", 0x517DF0, 7, e_c1, hk_cqStage1, &R_cqStage1);
            add_site(f, "+51A3D6", 0x51A3D6, 7, e_c2, hk_cqStage2, &R_cqStage2); }
        {   static const BYTE e_si[] = {0xD9, 0x5C, 0x24, 0x0C, 0xDB, 0x81, 0x4C, 0x02, 0x00, 0x00};   /* (182) +6BA46E fstp [esp+C] / fild [ecx+24C](戦況のゲージ) */
            f = add_feature("戦況(自軍の兵力の倍率)", situR[1] > 0);
            add_site(f, "+6BA46E", 0x6BA46E, 10, e_si, hk_situ, &R_situ);
            {   static const BYTE e_sb[] = {0x8D, 0x44, 0x24, 0x48, 0x50};   /* (185) +736C00 lea eax,[esp+48] / push eax(開始の拠点の数) */
                add_site(f, "+736C00", 0x736C00, 5, e_sb, hk_situB, &R_situB); } }
        {   /* (186) 疲労で下がる能力の割合: mov edx,割合 の数字を書き換える */
            static const BYTE e46[] = {0xBA, 0x46, 0, 0, 0}, e50[] = {0xBA, 0x50, 0, 0, 0}, e5a[] = {0xBA, 0x5A, 0, 0, 0}, e32[] = {0xBA, 0x32, 0, 0, 0};
            static BYTE nb[5][5];
            int j3;
            for (j3 = 0; j3 < 5; j3++) { nb[j3][0] = 0xBA; nb[j3][1] = (BYTE)fatPct[j3]; nb[j3][2] = nb[j3][3] = nb[j3][4] = 0; }
            {   static const BYTE e_ft[] = {0xDC, 0xF9, 0xD9, 0xC9, 0xD9, 0x1C, 0x24};   /* (187) +594285 fdiv st(1),st / fxch / fstp [esp] */
                f = add_feature("疲労で下がる能力(画面・能力の表)", fatPct[0] >= 0 || fatPct[1] >= 0 || fatPct[2] >= 0);
                add_site(f, "+594285", 0x594285, 7, e_ft, hk_fatTier, &R_fatTier); }
            f = add_feature("疲労で下がる能力(重い)", fatPct[0] >= 0);
            add_data_site(f, "+778A06", 0x778A06, 5, e46, nb[0]);
            f = add_feature("疲労で下がる能力(中)", fatPct[1] >= 0);
            add_data_site(f, "+778A45", 0x778A45, 5, e50, nb[1]);
            f = add_feature("疲労で下がる能力(軽い)", fatPct[2] >= 0);
            add_data_site(f, "+778A80", 0x778A80, 5, e5a, nb[2]);
            f = add_feature("疲労で下がる能力 2(重い・軽い)", fatPct[3] >= 0);
            add_data_site(f, "+777C2D", 0x777C2D, 5, e32, nb[3]);
            f = add_feature("疲労で下がる能力 2(中)", fatPct[4] >= 0);
            add_data_site(f, "+777BE1", 0x777BE1, 5, e46, nb[4]);
        }
        {   static const BYTE e_ag[] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8};   /* (200) push ebp / mov ebp,esp / and esp,-8 */
            static const BYTE e_dm[] = {0x3D, 0x10, 0x0E, 0x00, 0x00};   /* (200) +733C20 cmp eax,0xE10(デモの 60 秒 = 3600 フレーム) */
            static BYTE n_dm[5];
            f = add_feature("様子見をしない AI(デモと同じ)", agPct[0] || agPct[1] || agPct[2]);
            add_site(f, "+7266E0", 0x7266E0, 6, e_ag, hk_agA, &R_agA);
            add_site(f, "+7265D0", 0x7265D0, 6, e_ag, hk_agB, &R_agB);
            add_site(f, "+726490", 0x726490, 6, e_ag, hk_agC, &R_agC);
            f = add_feature("ATK の調べ", apOn || acW != 1.0 || acH != 1.0);   /* (209) 当たりの処理 +0x38 の入口 */
            add_site(f, "+6611D0", 0x6611D0, 6, e_ag, hk_atkProbe, &R_atkProbe);
            n_dm[0] = 0x3D; { DWORD fr = (DWORD)demoSec * 60; memcpy(n_dm + 1, &fr, 4); }
            f = add_feature("デモプレイの長さ", demoSec > 0);
            add_data_site(f, "+733C20", 0x733C20, 5, e_dm, n_dm); }
        {   static const BYTE e_es[] = {0x8B, 0x00, 0x89, 0x44, 0x24, 0x14};   /* (192) +76672F mov eax,[eax] / mov [esp+14],eax(随伴の人数) */
            f = add_feature("敵の随伴の人数", escMul[0] != 1 || escMul[1] != 1 || escMul[2] != 1);
            add_site(f, "+76672F", 0x76672F, 6, e_es, hk_escSize, &R_escSize); }
        {   static const BYTE e_fa[] = {0xDB, 0x44, 0x24, 0x18, 0xD8, 0xF1};   /* (182) +3858D3 fild [esp+18] / fdiv st,st(1)(戦場から帰った時の疲労) */
            f = add_feature("戦場から帰った時の疲労", fatFix >= 0 || fatMul != 1);
            add_site(f, "+3858D3", 0x3858D3, 6, e_fa, hk_fatigue, &R_fatigue); }
        {   static const BYTE e_ap[] = {0x81, 0xEC, 0x84, 0x00, 0x00, 0x00};   /* (168) +3CC2D0 sub esp,0x84(軍の設定) */
            f = add_feature("軍の顔ぶれの調べ", cfg.armyProbe != 0);
            add_site(f, "+3CC2D0", 0x3CC2D0, 6, e_ap, hk_armyProbe, &R_armyProbe); }
        {   static const BYTE e_gm[] = {0x8D, 0x04, 0x3A, 0x8B, 0x4E, 0x38};   /* (164) +48B61B lea eax,[edx+edi] / mov ecx,[esi+38](毎月の成長) */
            f = add_feature("自分以外の武将の成長(毎月)", gOn);
            add_site(f, "+48B61B", 0x48B61B, 6, e_gm, hk_growMonth, &R_growMonth); }
    }
    {   /* (97) 争覇モード: 資源を足す関数の入口で記録(ResourceLog=1 の時) */
        static const BYTE e_ra[] = {0x8B, 0x4A, 0x08, 0x8B, 0x46, 0x08};                   /* +596250 mov ecx,[edx+8] / mov eax,[esi+8] */
        static const BYTE e_rg[] = {0x8B, 0x42, 0x08, 0x85, 0xC9};                         /* +58EA80 mov eax,[edx+8] / test ecx,ecx */
        static const BYTE e_rt[] = {0x8B, 0x42, 0x04, 0x85, 0xC9};                         /* +58EAD0 mov eax,[edx+4] / test ecx,ecx */
        static const BYTE e_rs[] = {0x85, 0xD2, 0x75, 0x03, 0x33, 0xC0, 0xC3};             /* +389470 test edx,edx / jne +3 / xor eax,eax / ret */
        f = add_feature("資源を足す所の記録", cfg.rsLog || cfg.rwOn[0] || cfg.rwOn[1]);   /* (98) 報酬の乱数を引き直す合図にも使う */
        add_site(f, "+596250", 0x596250, 6, e_ra, hk_rsAll, &R_rsAll);
        add_site(f, "+58EA80", 0x58EA80, 5, e_rg, hk_rsGold, &R_rsGold);
        add_site(f, "+58EAD0", 0x58EAD0, 5, e_rt, hk_rsTroop, &R_rsTroop);
        add_site(f, "+389470", 0x389470, 7, e_rs, hk_rsSupply, &R_rsSupply);
    }
    {   /* (98) 毎月の収入の倍率: +455AA1(mov edi,[esp+14] / lea esi,[edi-8] / lea edx,[esp+2C])の後 +455AAC で +596250 を呼ぶ前 */
        static const BYTE e_in[] = {0x8B, 0x7C, 0x24, 0x14, 0x8D, 0x77, 0xF8, 0x8D, 0x54, 0x24, 0x2C};
        f = add_feature("毎月の収入の倍率", cfg.rwOn[2] || cfg.rwOn[3]);
        add_site(f, "+455AA1", 0x455AA1, 11, e_in, hk_income, &R_income);
    }
    {   /* (100) 戦死: +765C39(call +2C0DB0 = 兵力の条件)と +765E50(add ebx,edx / xor edx,edx / div ecx = 確率と乱数) */
        static const BYTE e_dt[] = {0x8B, 0x7C, 0x24, 0x24, 0x39, 0x47, 0x08, 0x7C, 0x3F};
        static const BYTE e_dr[] = {0x03, 0xDA, 0x33, 0xD2, 0xF7, 0xF1};
        f = add_feature("戦死の兵力の条件", cfg.deathTroops >= 0);
        add_site(f, "+765C3E", 0x765C3E, 9, e_dt, hk_deathThr, &R_deathThr);   /* (101) 再出撃の兵力は変えず、比べる所だけ */
        f = add_feature("戦死の確率", 1);   /* 回数を数えるため いつも入れる(確率は DeathChance が -1 ならゲームのまま) */
        add_site(f, "+765E50", 0x765E50, 6, e_dr, hk_deathRoll, &R_deathRoll);
    }
    {   /* (102) コマンド: +4B3C47(mov eax,[edi+0x744])/ +4B3C86・+4B3C9A(call edx / test al,al / je = 成否) */
        static const BYTE e_ce[] = {0x8B, 0x87, 0x44, 0x07, 0x00, 0x00};
        static const BYTE e_c1[] = {0xFF, 0xD2, 0x84, 0xC0, 0x74, 0x07};
        static const BYTE e_c2[] = {0xFF, 0xD2, 0x84, 0xC0, 0x74, 0x27};
        f = add_feature("コマンドの成功率", cmdRateOn);
        {   static const BYTE e_cr[] = {0x3B, 0xD1, 0x0F, 0x92, 0xC0};   /* (105) +393D3D: cmp edx,ecx / setb al(成功の乱数) */
            add_site(f, "+393D3D", 0x393D3D, 5, e_cr, hk_cmdRoll, &R_cmdRoll); }
        f = add_feature("コマンドの記録", cfg.cmdLog || cmdRateOn);
        add_site(f, "+4B3C47", 0x4B3C47, 6, e_ce, hk_cmdExec, &R_cmdExec);
        add_site(f, "+4B3C86", 0x4B3C86, 6, e_c1, hk_cmdOk1, &R_cmdOk1);
        add_site(f, "+4B3C9A", 0x4B3C9A, 6, e_c2, hk_cmdOk2, &R_cmdOk2);
    }
    {   /* (104) 外交: +4B0C9A(call +3F4960 = 申し込みのコスト)/ +4B0B1A(call edx / test al,al / jne = 相手の返事) */
        static const BYTE e_dc[] = {0xE8, 0xC1, 0x3C, 0xF4, 0xFF};
        static const BYTE e_do[] = {0xFF, 0xD2, 0x84, 0xC0, 0x75, 0x45};
        f = add_feature("外交の記録", cfg.cmdLog || cmdRateOn);
        add_site(f, "+4B0C9A", 0x4B0C9A, 5, e_dc, hk_dipCost, &R_dipCost);
        add_site(f, "+4B0B1A", 0x4B0B1A, 6, e_do, hk_dipOk, &R_dipOk);
    }
    {   /* (107) 地域の損壊度: +3878A0(push ecx / push esi / mov esi,eax / cmp esi,0x17)。出撃枠: +43A2DB(call +381FA0) */
        static const BYTE e_td[] = {0x51, 0x56, 0x8B, 0xF0, 0x83, 0xFE, 0x17};
        static const BYTE e_sa[] = {0xE8, 0xC0, 0x7C, 0xF4, 0xFF};
        f = add_feature("地域の損壊度の倍率・記録", cfg.cmdLog || cfg.tdMin[0] != 1 || cfg.tdMax[0] != 1 || cfg.tdMin[1] != 1 || cfg.tdMax[1] != 1);
        add_site(f, "+3878A0", 0x3878A0, 7, e_td, hk_terDmg, &R_terDmg);
        {   static BYTE e_id[6] = {0x8B, 0x15, 0, 0, 0, 0};   /* (109) +4D0D42: mov edx,[9D0D5C](侵攻の損壊度) */
            DWORD a = g_base + A(0x9D0D5C);
            memcpy(e_id + 2, &a, 4);
            add_site(f, "+4D0D42", 0x4D0D42, 6, e_id, hk_invDmg, &R_invDmg); }
        {   /* (110) 損害予測を出さない: +48127D / +481498 の call +480E60(侵攻の後の損壊度の予測)を「-1 = 予測なし」に */
            static const BYTE e_f1[] = {0xE8, 0xDE, 0xFB, 0xFF, 0xFF}, e_f2[] = {0xE8, 0xC3, 0xF9, 0xFF, 0xFF}, n_f[] = {0x58, 0x83, 0xC8, 0xFF, 0x90};   /* (111) +480E60 は ret 4(引数を自分で外す)ので、押した引数を pop eax で外してから -1 */
            f = add_feature("損害予測を出さない", cfg.hideForecast);
            add_data_site(f, "+48127D", 0x48127D, 5, e_f1, n_f);
            add_data_site(f, "+481498", 0x481498, 5, e_f2, n_f);
        }
        f = add_feature("出撃枠の不具合の修正", cfg.sortieFix);
        add_site(f, "+43A2DB", 0x43A2DB, 5, e_sa, hk_sortieAtk, &R_sortieAtk);
        {   static const BYTE e_sb[] = {0xE8, 0x97, 0xE0, 0xF8, 0xFF}, e_sc[] = {0xE8, 0xFA, 0xF3, 0xF7, 0xFF}, e_sd[] = {0xE8, 0x1B, 0x32, 0xEF, 0xFF};   /* (164) */
            add_site(f, "+3F3F04", 0x3F3F04, 5, e_sb, hk_sortieB, &R_sortieB);
            add_site(f, "+402BA1", 0x402BA1, 5, e_sc, hk_sortieC, &R_sortieC);
            add_site(f, "+48ED80", 0x48ED80, 5, e_sd, hk_sortieD, &R_sortieD); }
    }
    {   /* (114) オートセーブ: +4FCE88(call +12E0 = クイックセーブのボタン) */
        static const BYTE e_qs[] = {0xE8, 0x53, 0x44, 0xB0, 0xFF};
        f = add_feature("オートセーブ(クイックセーブ)", cfg.asOn);
        add_site(f, "+4FCE88", 0x4FCE88, 5, e_qs, hk_qsKey, &R_qsKey);
    }
    {   /* (130) 争覇の戦場でも雑魚がアイテムを落とす: +724344(cmp byte [eax+640],0C / sete al)。
           落とす確率: +7046C2 が 表 +902EF8(難易度 0〜5 ごとの %、90 / 75 / 50 / 25 / 10 / 5)と 乱数 %100 を比べる。表を書き換える */
        static const BYTE e_dm[] = {0x80, 0xB8, 0x40, 0x06, 0x00, 0x00, 0x0C, 0x0F, 0x94, 0xC0};
        f = add_feature("争覇の戦場でも雑魚がアイテムを落とす", cfg.dropConq != 0);
        add_site(f, "+724344", 0x724344, 10, e_dm, hk_dropMode, &R_dropMode);
        {   /* (131) 確率は表を書き換えず、比べる命令に割り込む(難易度の番号が 6 以上の時にも効くように) */
            static BYTE e_dp[7] = {0x3B, 0x14, 0x85}, e_wp[7] = {0x3B, 0x14, 0xB5};
            static const BYTE e_mb[] = {0x83, 0x7F, 0x0C, 0x00, 0x75, 0x5A};
            DWORD d4 = g_base + A(0x902EF8);
            memcpy(e_dp + 3, &d4, 4);
            d4 = g_base + A(0x85FE4C); memcpy(e_wp + 3, &d4, 4);
            f = add_feature("雑魚がアイテムを落とす確率", cfg.dropPct >= 0);
            add_site(f, "+7046C2", 0x7046C2, 7, e_dp, hk_dropPct, &R_dropPct);
            (void)e_wp;   /* (376) +7048B0 は 特別な雑魚の物の確率で 武器とは関係なかった。使わない */
            {   /* (376) 武将の武器を落とす = +71BC60(ecx = 人、+7240A0 の +724267 から。武将の記録 ≤ 0x63 の固有武将はいつも、それ以外は +71BDCB push 0x0A の 10 %)。
                   候補 = 武器の表で 落とせる印(+0x22 & 8)・まだ持っていない(+6F8950)。+709170 が アイテムの表の 0x1D〜0x30 の行に 分類 0xC・武器の番号を入れ、その行を落とす。
                   モード: +71BCCC call +596D20 が +640 = 0x0C(争覇)などで偽 → ConquestWeapon で真に。倒し方: +724254 je(無双・覚醒・属性で倒した時だけ)→ WeaponDropAnyKill で外す */
                static const BYTE e_wc[] = {0xE8, 0x4F, 0xB0, 0xE7, 0xFF}, e_pc[] = {0x6A, 0x0A}, e_ak[] = {0x74, 0x33}, n_ak[] = {0x90, 0x90};
                static BYTE n_pc[2] = {0x6A, 0x0A};
                n_pc[1] = (BYTE)(cfg.wdropPct >= 0 ? cfg.wdropPct : 10);
                f = add_feature("汎用の武将が武器を落とす確率", cfg.wdropPct >= 0);
                add_data_site(f, "+71BDCB", 0x71BDCB, 2, e_pc, n_pc);
                L_596D20 = g_base + A(0x596D20); wdConq = cfg.wdConq;
                f = add_feature("争覇でも武将が武器を落とす", cfg.wdConq && L_596D20 != g_base);
                add_site(f, "+71BCCC", 0x71BCCC, 5, e_wc, hk_wdMode, &R_wdMode);
                f = add_feature("倒し方を問わず武将が武器を落とす", cfg.wdAnyKill);
                add_data_site(f, "+724254", 0x724254, 2, e_ak, n_ak);
                {   /* (386) 固有の武将(記録 ≦ 0x63)は +71BDC9 jne で いつも落とす → UniqueWeaponDropChance % で +2DA150(確率)を引く */
                    static const BYTE e_wu[] = {0x84, 0xC0, 0x75, 0x12};
                    L_2DA150 = g_base + A(0x2DA150); L_71BDDD = g_base + A(0x71BDDD); L_71BF3D = g_base + A(0x71BF3D); wdUniPct = cfg.wdUniPct;
                    f = add_feature("固有の武将が武器を落とす確率", cfg.wdUniPct >= 0 && L_2DA150 != g_base && L_71BDDD != g_base && L_71BF3D != g_base);
                    add_site(f, "+71BDC7", 0x71BDC7, 4, e_wu, hk_wdUni, &R_wdUni);
                }
            }
            {   /* (132) 武将を倒した時の武器の箱: +72A0F2 / +714267(重みの合計と乱数を比べる所) */
                static const BYTE e_wa[] = {0x3B, 0xF3, 0x73, 0x0A, 0xC7, 0x44, 0x24, 0x14, 0x4C, 0x00, 0x00, 0x00};
                static const BYTE e_wb[] = {0x03, 0xEB, 0x03, 0xEF, 0x03, 0xEE, 0x3B, 0xC5};
                /* (133) +72A0F2 / +714267 は「落とす物を持っているか」の問い合わせ(毎フレーム何度も呼ばれる)で、実際に落とす所ではなかった。
                   割り込みは止め、武将が兵力尽きで倒れた時(+7241CE、武将の記録 +13C)に割り込む */
                static const BYTE e_wo[] = {0x8B, 0x81, 0x3C, 0x01, 0x00, 0x00};
                (void)e_wa; (void)e_wb; (void)hk_wboxA; (void)hk_wboxB; (void)R_wboxA; (void)R_wboxB;
                wbSeed = GetTickCount() | 1;
                (void)e_wo;   /* (376) +7241CE の 行 +0x30 = 0x4C は 中身の無い箱だったので やめた */
            }
            f = add_feature("雑魚の隊の全員がアイテムの乱数を引く", cfg.dropMem != 0);
            add_site(f, "+7243E5", 0x7243E5, 6, e_mb, hk_dropMem, &R_dropMem);
        }
    }
    {   /* (134) 武器の適正の攻撃の補正: 武将の記録 +0x58 + 武器の分類(0〜3)の 適正の値 ÷ 10 を 武器の攻撃に足す。
           ÷10(mov eax,0xCCCCCCCD / mul edx / shr edx,3)の所 4 か所に割り込む。+6320AA 戦場の攻撃力(+632040)、+631F85 / +631F98 2本の武器(+631Fxx)、+4A0F8D 画面の表示 */
        static const BYTE e_af[] = {0xB8, 0xCD, 0xCC, 0xCC, 0xCC, 0xF7, 0xE2, 0xC1, 0xEA, 0x03};
        f = add_feature("武器の適正の攻撃の補正", cfg.affOn != 0);
        add_site(f, "+6320AA", 0x6320AA, 10, e_af, hk_aff1, &R_aff1);
        add_site(f, "+631F85", 0x631F85, 10, e_af, hk_aff2, &R_aff2);
        add_site(f, "+631F98", 0x631F98, 10, e_af, hk_aff3, &R_aff3);
        add_site(f, "+4A0F8D", 0x4A0F8D, 10, e_af, hk_aff4, &R_aff4);
    }
    {   /* (134) 特典アイテム 真・朱雀翼(印 1)/ 真・白虎牙(2)/ 真・玄武甲(4): 能力を読む関数が 印があると元の値を 1000 にしてから装備の倍率を掛ける。
           整数の版 +5B7222 体力 / +5B70F2 攻撃 / +5B6FC2 防御(mov edi,0x3E8)、小数の版 +5B49F1 / +5B48A5 / +5B4765(fld [+847C04] = 1000.0) */
        static float trueF[3];
        static const BYTE e_mv[] = {0xBF, 0xE8, 0x03, 0x00, 0x00};
        static BYTE n_mv[3][5] = {{0xBF}, {0xBF}, {0xBF}};
        static BYTE e_fl[6] = {0xD9, 0x05};
        DWORD d4 = g_base + A(0x847C04);
        int q;
        memcpy(e_fl + 2, &d4, 4);
        for (q = 0; q < 3; q++) { DWORD v = (DWORD)cfg.trueVal[q]; memcpy(n_mv[q] + 1, &v, 4); trueF[q] = (float)cfg.trueVal[q]; }
        f = add_feature("特典アイテム 真・朱雀翼 / 真・白虎牙 / 真・玄武甲 の値", cfg.trueVal[0] != 1000 || cfg.trueVal[1] != 1000 || cfg.trueVal[2] != 1000);
        add_data_site(f, "+5B7222", 0x5B7222, 5, e_mv, n_mv[0]);
        add_data_site(f, "+5B70F2", 0x5B70F2, 5, e_mv, n_mv[1]);
        add_data_site(f, "+5B6FC2", 0x5B6FC2, 5, e_mv, n_mv[2]);
        f = add_feature("特典アイテム 真・朱雀翼 / 真・白虎牙 / 真・玄武甲 の値(小数の版)", cfg.trueVal[0] != 1000 || cfg.trueVal[1] != 1000 || cfg.trueVal[2] != 1000);
        add_disp_site(f, "+5B49F1", 0x5B49F1, 6, e_fl, 2, &trueF[0]);
        add_disp_site(f, "+5B48A5", 0x5B48A5, 6, e_fl, 2, &trueF[1]);
        add_disp_site(f, "+5B4765", 0x5B4765, 6, e_fl, 2, &trueF[2]);
    }
    {   /* (134) 無双ゲージの本数の上限: +5B03C0(レベルの表の本数(3 まで)+ 青龍胆(装備の種類 1)で 1、合わせて 3 で頭打ち)。+5B0483 mov eax,3 / +5B0488 cmp esi,3 */
        static const BYTE e_m1[] = {0xB8, 0x03, 0x00, 0x00, 0x00}, e_m2[] = {0x83, 0xFE, 0x03};
        static BYTE n_m1[5] = {0xB8}, n_m2[3] = {0x83, 0xFE};
        DWORD v = (DWORD)cfg.musouBarMax;
        memcpy(n_m1 + 1, &v, 4); n_m2[2] = (BYTE)v;
        f = add_feature("無双ゲージの本数の上限", cfg.musouBarMax != 3);
        add_data_site(f, "+5B0483", 0x5B0483, 5, e_m1, n_m1);
        add_data_site(f, "+5B0488", 0x5B0488, 3, e_m2, n_m2);
        {   /* (136) 画面の無双ゲージの長さ: +72F6xx(1 本の長さ × 本数)を 1500(0x5DC = 500 × 3 本)で頭打ち。+72F71F cmp edx,0x5DC / +72F727 mov eax,0x5DC */
            static const BYTE e_h1[] = {0x81, 0xFA, 0xDC, 0x05, 0x00, 0x00}, e_h2[] = {0xB8, 0xDC, 0x05, 0x00, 0x00};
            static BYTE n_h1[6] = {0x81, 0xFA}, n_h2[5] = {0xB8};
            DWORD w = 500 * (DWORD)cfg.musouBarMax;
            memcpy(n_h1 + 2, &w, 4); memcpy(n_h2 + 1, &w, 4);
            f = add_feature("無双ゲージの表示の長さ", cfg.musouBarMax != 3);
            add_data_site(f, "+72F71F", 0x72F71F, 6, e_h1, n_h1);
            add_data_site(f, "+72F727", 0x72F727, 5, e_h2, n_h2);
        }
    }
    {   /* (139) 自分の HP ゲージの長さ: +72F4B0(画面の自分のゲージの更新)が 最大HP(参加者 +0x1C)を長さにして 1〜3000 で頭打ち、今の HP(+0x14)も同じ。
           両方に HpGaugeScale を掛ける。+72F4F8 fld [eax+0x1C] / fstp [esp+0xC]、+72F55D fstp st(0) / fld [eax+0x14] */
        static const BYTE e_hm[] = {0xD9, 0x40, 0x1C, 0xD9, 0x5C, 0x24, 0x0C}, e_hc[] = {0xDD, 0xD8, 0xD9, 0x40, 0x14};
        char t[32];
        GetPrivateProfileStringA("Hud", "HpGaugeScale", "1", t, sizeof(t), g_ini);
        hpScale = (float)atof(t);
        if (hpScale <= 0.0f || hpScale > 10.0f) { mod_log("[エラー] [Hud] HpGaugeScale は 0 より大きく 10 以下で(%s)。1 にします。", t); hpScale = 1.0f; }
        if (hpScale != 1.0f) mod_log("[設定] 自分の HP ゲージの長さ × %.2f", (double)hpScale);
        f = add_feature("自分の HP ゲージの長さ", hpScale != 1.0f);
        add_site(f, "+72F4F8", 0x72F4F8, 7, e_hm, hk_hpMax, &R_hpMax);
        add_site(f, "+72F55D", 0x72F55D, 5, e_hc, hk_hpCur, &R_hpCur);
        {   /* (140) 長さの頭打ち 3000(+72F513 cmp eax,0xBB8 / +72F51A mov [esp+0xC],0xBB8)を HpGaugeCap に */
            static const BYTE e_c1[] = {0x3D, 0xB8, 0x0B, 0x00, 0x00}, e_c2[] = {0xC7, 0x44, 0x24, 0x0C, 0xB8, 0x0B, 0x00, 0x00};
            static BYTE n_c1[5] = {0x3D}, n_c2[8] = {0xC7, 0x44, 0x24, 0x0C};
            DWORD cap = (DWORD)GetPrivateProfileIntA("Hud", "HpGaugeCap", 3000, g_ini), bm = (DWORD)GetPrivateProfileIntA("Hud", "HpBarMaxHP", 1000, g_ini);
            if (bm > cap && bm <= 100000) cap = bm;   /* (141) 絵の上限を上げたら こちらも合わせる */
            if (cap < 100 || cap > 100000) { mod_log("[エラー] [Hud] HpGaugeCap は 100〜100000 で(%lu)。3000 にします。", cap); cap = 3000; }
            if (cap != 3000) mod_log("[設定] 自分の HP ゲージの長さの上限 %lu(ゲーム本来は 3000)", cap);
            memcpy(n_c1 + 1, &cap, 4); memcpy(n_c2 + 4, &cap, 4);
            f = add_feature("自分の HP ゲージの長さの上限", cap != 3000);
            add_data_site(f, "+72F513", 0x72F513, 5, e_c1, n_c1);
            add_data_site(f, "+72F51A", 0x72F51A, 8, e_c2, n_c2);
        }
    }
    {   /* (141) 自分の HP ゲージの絵の長さ: +7A7B60(ゲージを描く)。長さ(画面の点)= 100 + 最大HP × 700 / 1000、最大HP が 1000 を超えると 800 で止める。
           +7A7C07 cmp eax,0x3E8 → HpBarMaxHP、+7A7C0E imul eax,eax,0x2BC → HpBarWidth(1000 HP あたりの点)、+7A7C35 fld [+84CB2C](800.0)→ 100 + 幅 × 上限 / 1000 */
        static const BYTE e_b1[] = {0x3D, 0xE8, 0x03, 0x00, 0x00}, e_b2[] = {0x69, 0xC0, 0xBC, 0x02, 0x00, 0x00};
        static BYTE n_b1[5] = {0x3D}, n_b2[6] = {0x69, 0xC0}, e_b3[6] = {0xD9, 0x05};
        static float barMax;
        DWORD bm = (DWORD)GetPrivateProfileIntA("Hud", "HpBarMaxHP", 1000, g_ini), bw = (DWORD)GetPrivateProfileIntA("Hud", "HpBarWidth", 700, g_ini), d4 = g_base + A(0x84CB2C);
        if (bm < 100 || bm > 100000) { mod_log("[エラー] [Hud] HpBarMaxHP は 100〜100000 で(%lu)。1000 にします。", bm); bm = 1000; }
        if (bw < 10 || bw > 5000) { mod_log("[エラー] [Hud] HpBarWidth は 10〜5000 で(%lu)。700 にします。", bw); bw = 700; }
        barMax = (float)(100.0 + (double)bw * bm / 1000.0);
        memcpy(n_b1 + 1, &bm, 4); memcpy(n_b2 + 2, &bw, 4); memcpy(e_b3 + 2, &d4, 4);
        if (bm != 1000 || bw != 700) mod_log("[設定] 自分の HP ゲージの絵: 最大HP %lu まで伸びる、1000 HP あたり %lu 点(一番長い時 %.0f 点。ゲーム本来は 1000 まで・700 点・800 点)", bm, bw, (double)barMax);
        f = add_feature("自分の HP ゲージの絵の長さ", bm != 1000 || bw != 700);
        add_data_site(f, "+7A7C07", 0x7A7C07, 5, e_b1, n_b1);
        add_data_site(f, "+7A7C0E", 0x7A7C0E, 6, e_b2, n_b2);
        f = add_feature("自分の HP ゲージの絵の長さ(上限)", bm != 1000 || bw != 700);
        add_disp_site(f, "+7A7C35", 0x7A7C35, 6, e_b3, 2, &barMax);
    }
    {   /* (145) 敵の武将の HP ゲージ: +6F7662 今の HP / +6F76A0 最大HP(mov [esi+0x4D8/0x4D4],eax、ebp = 参加者の番号)に HP の倍率(Mode=1)を掛ける */
        static const BYTE e_g1[] = {0x89, 0x86, 0xD8, 0x04, 0x00, 0x00}, e_g2[] = {0x89, 0x86, 0xD4, 0x04, 0x00, 0x00};
        if (mod_lang() == 1) { tgOffCur = 0xA18; tgOffMax = 0xA14; }   /* 英語版は表示の物の並びが違う */
        f = add_feature("敵の武将の HP ゲージに HP の倍率を足す", GetPrivateProfileIntA("Hud", "TargetBarEffectiveHP", 0, g_ini) != 0 && cfg.hpDmgCount > 0);
        add_site(f, "+6F7662", 0x6F7662, 6, e_g1, hk_tgCur, &R_tgCur);
        add_site(f, "+6F76A0", 0x6F76A0, 6, e_g2, hk_tgMax, &R_tgMax);
    }
    load_item_params();
    {   /* (143) 敵の武将(ターゲット)の HP ゲージの絵の長さ: +7A77A0。長さ = 100 + 最大HP × 300 / 1000、1000 を超えると [+84CABC] = 400。
           +7A7821 cmp eax,0x3E8 / +7A7828 imul eax,eax,0x12C / +7A784F fld [+84CABC] */
        static const BYTE e_t1[] = {0x3D, 0xE8, 0x03, 0x00, 0x00}, e_t2[] = {0x69, 0xC0, 0x2C, 0x01, 0x00, 0x00};
        static BYTE n_t1[5] = {0x3D}, n_t2[6] = {0x69, 0xC0}, e_t3[6] = {0xD9, 0x05};
        static float tBarMax;
        DWORD bm = (DWORD)GetPrivateProfileIntA("Hud", "TargetBarMaxHP", 1000, g_ini), bw = (DWORD)GetPrivateProfileIntA("Hud", "TargetBarWidth", 300, g_ini), d4 = g_base + A(0x84CABC);
        if (bm < 100 || bm > 100000) { mod_log("[エラー] [Hud] TargetBarMaxHP は 100〜100000 で(%lu)。1000 にします。", bm); bm = 1000; }
        if (bw < 10 || bw > 5000) { mod_log("[エラー] [Hud] TargetBarWidth は 10〜5000 で(%lu)。300 にします。", bw); bw = 300; }
        tBarMax = (float)(100.0 + (double)bw * bm / 1000.0);
        memcpy(n_t1 + 1, &bm, 4); memcpy(n_t2 + 2, &bw, 4); memcpy(e_t3 + 2, &d4, 4);
        if (bm != 1000 || bw != 300) mod_log("[設定] 敵の武将の HP ゲージの絵: 最大HP %lu まで伸びる、1000 HP あたり %lu 点(一番長い時 %.0f 点。ゲーム本来は 1000 まで・300 点・400 点)", bm, bw, (double)tBarMax);
        f = add_feature("敵の武将の HP ゲージの絵の長さ", bm != 1000 || bw != 300);
        add_data_site(f, "+7A7821", 0x7A7821, 5, e_t1, n_t1);
        add_data_site(f, "+7A7828", 0x7A7828, 6, e_t2, n_t2);
        f = add_feature("敵の武将の HP ゲージの絵の長さ(上限)", bm != 1000 || bw != 300);
        add_disp_site(f, "+7A784F", 0x7A784F, 6, e_t3, 2, &tBarMax);
        {   /* (230) ターゲットの物に写す所 +6C069D〜 が 最大 HP([物+0x4D4])を 1000 で止めていた(cmp ecx,3E8 / mov ecx,3E8)。100 万に */
            static const BYTE e_c1[] = {0x81, 0xF9, 0xE8, 0x03, 0x00, 0x00}, e_c2[] = {0xB9, 0xE8, 0x03, 0x00, 0x00};
            static const BYTE n_c1[] = {0x81, 0xF9, 0x40, 0x42, 0x0F, 0x00}, n_c2[] = {0xB9, 0x40, 0x42, 0x0F, 0x00};
            f = add_feature("敵の武将の HP ゲージの最大 HP(1000 で止めない)", bm != 1000);
            add_data_site(f, "+6C06AE", 0x6C06AE, 6, e_c1, n_c1);
            add_data_site(f, "+6C06B6", 0x6C06B6, 5, e_c2, n_c2);
        }
    }
    {   /* (134) 定風珠の調べ: 受身の条件(動きの条件 44 番)+6214F0 の入口と、装備を調べる所 +621574(mov edx,[9C39E4]) */
        static const BYTE e_ue[] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8};
        static BYTE e_ui[6] = {0x8B, 0x15};
        DWORD d4 = g_base + A(0x9C39E4);
        memcpy(e_ui + 2, &d4, 4);
        f = add_feature("定風珠の調べ", cfg.ukemiProbe != 0);
        add_site(f, "+6214F0", 0x6214F0, 6, e_ue, hk_ukEntry, &R_ukEntry);
        add_site(f, "+621574", 0x621574, 6, e_ui, hk_ukItem, &R_ukItem);
        {   /* (148) メインメニューの選択 → 場面の番号(+533F68 の表)。4 = ギャラリー → 場面 7 を 場面 6(COnlineJoin、PC 版では どの項目からも行けない)に */
            static const BYTE e_on[] = {0xBE, 0x07, 0x00, 0x00, 0x00}, n_on[] = {0xBE, 0x06, 0x00, 0x00, 0x00};
            f = add_feature("隠れたオンライン参加の場面の試験", cfg.onlineTest != 0);
            add_data_site(f, "+533F96", 0x533F96, 5, e_on, n_on);
            {
                static const BYTE e_fr[] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8}, e_ws[] = {0x8B, 0x06, 0x8B, 0x50, 0x40};
                add_site(f, "+517580", 0x517580, 6, e_fr, hk_frameRun, &R_frameRun);
                add_site(f, "+36EE80", 0x36EE80, 5, e_ws, hk_winShow, &R_winShow);
                {
                    static const BYTE e_ms[] = {0x8B, 0x46, 0x04, 0x85, 0xC0}, e_hb[] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8};
                    add_site(f, "+59C980", 0x59C980, 5, e_ms, hk_msg, &R_msg);
                    add_site(f, "+4D2EE0", 0x4D2EE0, 6, e_hb, hk_hub, &R_hub);
                    {
                        static const BYTE e_fu[] = {0x57, 0x8B, 0xF9, 0x8B, 0x87, 0x08, 0x79, 0x00, 0x00};
                        if (g_ver == 0) add_site(f,  "+512D40", 0x512D40, 9, e_fu, hk_frUpd, &R_frUpd);
                        {   /* (152) 試験: 参加の画面の状態 1(参加の窓を出した後)をすぐ 2(終わり)に進めない = 状態 1 のまま */
                            static const BYTE e_s1[] = {0xC7, 0x87, 0x08, 0x79, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00}, n_s1[] = {0xC7, 0x87, 0x08, 0x79, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00};
                            if (g_ver == 0) add_data_site(f,  "+512E12", 0x512E12, 10, e_s1, n_s1);
                        }   /* 日本語版だけ(英語版は画面の中の並びが違う) */
                    }
                }
            }
        }
        {   /* (153) ホスト側: 出陣武将の確認・選択の決定で [BAAFEB](オンラインの印)が 0 でなければ オンラインの戦闘メニューを出す。その je を消す(日本語版だけ) */
            static const BYTE e_h1[] = {0x74, 0x15, 0x8D, 0xB7, 0x9C, 0xC7, 0x00, 0x00}, e_h2[] = {0x74, 0x15, 0x8D, 0xB7, 0x40, 0xCD, 0x00, 0x00},
                              e_h3[] = {0x74, 0x23, 0x8D, 0xB7, 0xC8, 0xC4, 0x00, 0x00}, n_nop[] = {0x90, 0x90};
            BYTE n1[8], n2[8], n3[8];
            static BYTE s1[8], s2[8], s3[8];
            (void)n1; (void)n2; (void)n3;
            memcpy(s1, e_h1, 8); memcpy(s1, n_nop, 2);
            memcpy(s2, e_h2, 8); memcpy(s2, n_nop, 2);
            memcpy(s3, e_h3, 8); memcpy(s3, n_nop, 2);
            f = add_feature("隠れたオンラインの戦闘メニュー(ホスト側)の試験", cfg.onlineHost != 0);
            if (g_ver == 0) {
                add_data_site(f,  "+4805F5", 0x4805F5, 8, e_h1, s1);
                add_data_site(f,  "+480882", 0x480882, 8, e_h2, s2);
                add_data_site(f,  "+488A35", 0x488A35, 8, e_h3, s3);
            }
        }
        {   /* (154) フレームの待ち +2D8805(sub esp,0x44 / cmp byte [eax+0xA],0) */
            static const BYTE e_fw[] = {0x83, 0xEC, 0x44, 0x80, 0x78, 0x0A, 0x00};
            f = add_feature("フレームの間隔", cfg.fwPrecise != 0 || cfg.fwStats != 0 || cfg.wxOn != 0 || cfg.envProbe != 0 || rnOn || raidOn || cfg.frqOn || navDumpOn || mePosKey || meShow || hudKey);
            add_site(f, "+2D8805", 0x2D8805, 7, e_fw, hk_wait, &R_wait);
            fwOn = cfg.fwPrecise;
        }
        {   /* (154) 解像度: 番号 → 幅 / 高さ の表の 1920 / 1080 を置き換える(日本語版だけ)。Config.exe で 1920x1080 を選ぶ */
            static BYTE nW[5], nH[5], nHd[5];
            static const BYTE eW[] = {0xB8, 0x80, 0x07, 0x00, 0x00}, eH[] = {0xB8, 0x38, 0x04, 0x00, 0x00}, eHd[] = {0xBA, 0x38, 0x04, 0x00, 0x00};
            static const DWORD wAt[] = {0x5CC0, 0x637E, 0x7F1504, 0x8043D3, 0x8044B1, 0x804D77, 0x804E93, 0x804F64, 0x805480};
            static const char *wNm[] = {"+005CC0", "+00637E", "+7F1504", "+8043D3", "+8044B1", "+804D77", "+804E93", "+804F64", "+805480"};
            int q;
            nW[0] = 0xB8; memcpy(nW + 1, &cfg.resW, 4);
            nH[0] = 0xB8; memcpy(nH + 1, &cfg.resH, 4);
            nHd[0] = 0xBA; memcpy(nHd + 1, &cfg.resH, 4);
            f = add_feature("解像度(幅)", cfg.resW != 0);
            if (g_ver == 0) for (q = 0; q < 8; q++) add_data_site(f,  wNm[q], wAt[q], 5, eW, nW);
            f = add_feature("解像度(高さ)", cfg.resW != 0);
            if (g_ver == 0) {
                add_data_site(f,  wNm[8], wAt[8], 5, eW, nW);
                add_data_site(f,  "+005C80", 0x5C80, 5, eHd, nHd);
                add_data_site(f,  "+006070", 0x6070, 5, eH, nH);
                add_data_site(f,  "+7F14A6", 0x7F14A6, 5, eH, nH);
                add_data_site(f,  "+7F7650", 0x7F7650, 5, eH, nH);
            }
        }
        {   /* (157) 戦場の環境(時間・天候)の調べ */
            static const BYTE e_ev[] = {0x32, 0xC0, 0x53, 0x8B, 0xD9};
            f = add_feature("戦場の環境の調べ", cfg.envProbe != 0);
            add_site(f, "+160030", 0x160030, 5, e_ev, hk_envSet, &R_envSet);
        }
        {   /* (160) 被写界深度の強さ: +248F59(mov eax,[ebx+0x40] / mov edi,[ebx+8]) */
            static const BYTE e_df[] = {0x8B, 0x43, 0x40, 0x8B, 0x7B, 0x08};
            f = add_feature("被写界深度の強さ", cfg.dofVal != 1.0 || cfg.dofKey != 0);
            add_site(f, "+248F59", 0x248F59, 6, e_df, hk_dof, &R_dof);
            {   /* (163) 絞り: +3571D9(mov edi,[edi+esi*4] / lea ecx,[esp+0x10])、+357748(fstp [esp+0xC] / mov edi,[ecx+esi*4+4]) */
                static const BYTE e_a1[] = {0x8B, 0x3C, 0xB7, 0x8D, 0x4C, 0x24, 0x10}, e_a2[] = {0xD9, 0x5C, 0x24, 0x0C, 0x8B, 0x7C, 0xB1, 0x04};
                add_site(f, "+3571D9", 0x3571D9, 7, e_a1, hk_dofAp1, &R_dofAp1);
                add_site(f, "+357748", 0x357748, 8, e_a2, hk_dofAp2, &R_dofAp2);
            }
            {
                static const BYTE e_dm[] = {0x55, 0x8B, 0xEC, 0x8B, 0x55, 0x0C};
                add_site(f, "+24A410", 0x24A410, 6, e_dm, hk_dofMerge, &R_dofM);
            }
            dof_apply();
            if (cfg.dofKey) CloseHandle(CreateThread(NULL, 0, dof_thread, NULL, 0, NULL));
        }
        f = add_feature("動きの条件の調べ", cfg.ukemiProbe != 0 || cfg.ukemiFix >= 0 || cfg.ukemiAny != 0 || ukAddN || cfg.tgDbl != 0 || cfg.faceTgt != 0 || cfg.faceAI != 0 || ukFace || aeMs || apOn || acW != 1.0 || acH != 1.0 || rgOn || aswMode || mpProbe || mbMode);   /* (255) AI の切り替え攻撃を止める (360) 無双の調べ */
        add_site(f, "+667B80", 0x667B80, 6, e_ue, hk_condEval, &R_condEval);
    }
    {   /* (126) 強化の表を持つ物を集める(強化の残り時間の表示のため): +6769E0 */
        static const BYTE e_bm[] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8};
        f = add_feature("強化の残り時間(物を集める)", GetPrivateProfileIntA("Hud", "BuffTime", 0, g_ini) != 0);
        add_site(f, "+6769E0", 0x6769E0, 6, e_bm, hk_buffMod, &R_buffMod);
    }
    {   /* (118) ソフトリセットを止める: +47BF20(cmp byte [edi+0x10],0 / push esi / je +47BF86)。
           [edi+0x10] = リセットしてよい場面、[[9C3E04]+0x19E] = リセットのボタン。両方立つと 状態 4(タイトルへ)にする */
        static const BYTE e_sr[] = {0x80, 0x7F, 0x10, 0x00, 0x56, 0x74, 0x5F};
        f = add_feature("ソフトリセットを止める", cfg.srBlock != 0);
        add_site(f, "+47BF20", 0x47BF20, 5, e_sr, hk_softReset, &R_softReset);
        /* 止める時の飛び先 +47BF86 は hooks.S の中で R_softReset + 0x61 として求める(R_softReset は入れる時に決まる) */
    }
    {   /* (106) 他国の侵攻の確率: +490C6F(cmp ebp,eax / jbe / mov ebp,eax = 確率の上限) */
        static const BYTE e_iv[] = {0x3B, 0xE8, 0x76, 0x02, 0x8B, 0xE8};
        f = add_feature("他国の侵攻の確率", 1);   /* 回数と確率を mod_status に出すため いつも入れる */
        add_site(f, "+490C6F", 0x490C6F, 6, e_iv, hk_invChance, &R_invChance);
    }
    {   /* (101) 処断の確率: 君主(AI)が捕縛した武将を決める所。+3FF242(call +386FD0 / test al,al / je)と +3FF270(cmp edx,esi / jae) */
        static const BYTE e_xg[] = {0xE8, 0x89, 0x7D, 0xF8, 0xFF, 0x84, 0xC0, 0x0F, 0x84, 0xB2, 0x00, 0x00, 0x00};
        static const BYTE e_xr[] = {0x3B, 0xD6, 0x0F, 0x83, 0x89, 0x00, 0x00, 0x00};
        f = add_feature("処断の確率", 1);   /* 回数を数えるため いつも入れる(ExecuteChance が -1 ならゲームのまま) */
        add_site(f, "+3FF242", 0x3FF242, 13, e_xg, hk_execGate, &R_execGate);
        add_site(f, "+3FF270", 0x3FF270, 8, e_xr, hk_execRoll, &R_execRoll);
    }
    {   /* (258) オートバトルでも AI と同じく秘計を使う(+77C64D)・設置型を使わない(+77C8AD) */
        static const BYTE e_as[] = {0x8B, 0x46, 0x68, 0xC1, 0xE8, 0x08};
        static const BYTE e_ai[] = {0x0F, 0xBF, 0x53, 0x44, 0x52};
        f = add_feature("オートバトル(秘計を使う)", cfg.abEnable && abStratOn);
        add_site(f, "+77C64D", 0x77C64D, 6, e_as, hk_abStrat, &R_abStrat);
        add_site(f, "+77C8AD", 0x77C8AD, 5, e_ai, hk_abStratInst, &R_abStratInst);
    }
    {   /* (92) オートの時は設置物を置きに行かない: +77395F の call +773410(真なら行動 0x27 = 設置物を置きに行く) */
        static const BYTE e_ni[] = {0xE8, 0xAC, 0xFA, 0xFF, 0xFF};
        f = add_feature("オートバトル(設置物を置かない)", cfg.abEnable && cfg.abNoInstall);
        add_site(f, "+77395F", 0x77395F, 5, e_ni, hk_abNoInst, &R_abNoInst);
    }
    {
        static const BYTE e_gr[] = {0x39, 0x81, 0x08, 0x01, 0x00, 0x00, 0x74, 0x08, 0x39, 0x81, 0x88, 0x03, 0x00, 0x00, 0x75, 0x18};
        f = add_feature("オートバトル(プレイヤーの部隊の命令)", cfg.abEnable);
        add_site(f, "+75283B", 0x75283B, 16, e_gr, hk_abGrp, &R_abGrp);
        {
            static const BYTE e_da[] = {0x39, 0x99, 0x10, 0x01, 0x00, 0x00, 0x74, 0x08, 0x39, 0x99, 0x90, 0x03, 0x00, 0x00, 0x75, 0x26};
            add_site(f, "+72750C", 0x72750C, 16, e_da, hk_abDA, &R_abDA);
        }
        {
            static const BYTE e_me[] = {0x39, 0x81, 0x0C, 0x01, 0x00, 0x00, 0x74, 0x08, 0x39, 0x81, 0x8C, 0x03, 0x00, 0x00, 0x75, 0x23};
            static const BYTE e_gp[] = {0x39, 0x81, 0x0C, 0x01, 0x00, 0x00, 0x74, 0x08, 0x39, 0x81, 0x8C, 0x03, 0x00, 0x00, 0x75, 0x31};
            add_site(f, "+75D7C0", 0x75D7C0, 16, e_me, hk_abMem, &R_abMem);
            add_site(f, "+72AD37", 0x72AD37, 16, e_gp, hk_abGpos, &R_abGpos);
        }
    }

    /* 12e. AI の相手の候補: FUN_00f34c10(+774C10)は相手の候補を 順に +774960(2000 以内の一番近いプレイヤー、+0xD4 bit2 の時)→ +7748D0(仕返し)
           → +774310 → +774960 → … と探す。敵はプレイヤーが近いとほぼ必ずプレイヤーを選ぶので、敵の時だけ +774960 を確率で飛ばす(2026-10-31)。 */
    aiPfChance = (DWORD)cfg.aiPlayerFirst;
    aiPfSeed = GetTickCount() | 1;
    {
        static const BYTE e_pf1[] = {0xE8, 0xF8, 0xFC, 0xFF, 0xFF};   /* call +774960 */
        static const BYTE e_pf2[] = {0xE8, 0xD9, 0xFC, 0xFF, 0xFF};   /* call +774960 */
        f = add_feature("敵がプレイヤーを先に探す確率", cfg.aiPlayerFirst != 100);
        add_site(f, "+774C63", 0x774C63, 5, e_pf1, hk_aiPF1, &R_aiPF1);
        add_site(f, "+774C82", 0x774C82, 5, e_pf2, hk_aiPF2, &R_aiPF2);
    }

    /* 12c. 拠点を攻める速さ: FUN_00ee5fd0(+725FD0、AI の武将ごとに呼ばれる)は、武将が敵の拠点にいると、減らす量(edi、普通は 1)を
           拠点の記録([基準]+0xDC5BC+番号×0x2E8)の +0xBC から引く(call +6AEAA0)。耐久力(+0xB8)は毎秒 +0xBC などから計算し直される
           (FUN_00ed0840、+7109B7)。プレイヤーは対象外(+0x68 bit8 で除外)。減らす量に軍ごとの倍率を掛ける(2026-10-30)。 */
    baseCapMul[0] = (float)cfg.baseCapAlly;
    baseCapMul[1] = (float)cfg.baseCapEnemy;
    {
        static const BYTE e_bc[] = {0x8B, 0x4C, 0x24, 0x14, 0xF7, 0xDF, 0x57};   /* mov ecx,[esp+14] / neg edi / push edi */
        static const BYTE e_bc2[] = {0xE8};                                         /* call +6AEAA0 */
        f = add_feature("拠点を攻める速さ", cfg.baseCapAlly != 1 || cfg.baseCapEnemy != 1);
        add_site(f, "+7261E8", 0x7261E8, 7, e_bc, hk_baseCap, &R_baseCap);
        add_site(f, "+7261EF", 0x7261EF, 1, e_bc2, NULL, NULL);
    }

    /* 13. 地図の切り替え: FUN_00f13400(Ghidra 0xF13400、毎フレームの地図の処理)は、切り替えのボタン
           (キーボード[.] / Xbox の View など)が押されると、地図の物体の +0x8(前の状態)から
           「(前の状態+1)を2で割った余り」を +0xC(今の状態: 0=全体 1=周辺)に入れる。+0xC が 2 だと地図は描かれない
           (毒弓兵の秘計の時と同じ)。ここを 0 → 1 → 2 → 0 の順に回るようにする。 */
    mapModeCount = 3;
    R_mapToggle = g_base + A(0x7534B0);
    f = add_feature("地図の切り替えに非表示を足す", cfg.mapToggleHidden != 0);
    add_site(f, "+75348B", 0x75348B, 15, b_mp1, NULL, NULL);         /* jnz / cmp [esi+10],bl / jz / mov [esi+0C],eax ... */
    add_site(f, "+75349A", 0x75349A, 9, b_mp2, hk_mapToggle, NULL);  /* mov eax,[esi+8] / inc eax / and eax,80000001 */
    add_site(f, "+7534A3", 0x7534A3, 13, b_mp3, NULL, NULL);         /* jns / dec / or / inc / mov [esi+0C],eax / mov [esi+8],eax */
    add_site(f, "+7534B0", 0x7534B0, 6, b_mp4, NULL, NULL);          /* mov edx,[DAT_011839e0](戻り先) */

    /* 14. 周辺地図の位置と大きさ: FUN_00ec1270(Ghidra 0xEC1270、毎フレーム)は周辺地図の四角を
           中心の横 [DAT_01060560]=1049(float)、中心の縦 [DAT_01061510]=209(double)、中心から端まで [DAT_01014354]=128(float)
           で決める(1人プレイの時。2人プレイは 1055.5 / 197.5 を使い、ここでは変えない)。CE で直接この3つの数値を
           変えて実機確認済み(2026-11-03)なので、同じく数値そのものを書き換える。 */
    {
        static const BYTE e_x[4] = {0x00, 0x20, 0x83, 0x44};                          /* 1049.0f */
        static const BYTE e_y[8] = {0, 0, 0, 0, 0, 0x20, 0x6A, 0x40};                 /* 209.0 */
        static const BYTE e_s[4] = {0x00, 0x00, 0x00, 0x43};                          /* 128.0f */
        static BYTE n_x[4], n_y[8], n_s[4];
        float fx = (float)cfg.miniX, fs = (float)cfg.miniSize;
        double dy = cfg.miniY;
        memcpy(n_x, &fx, 4); memcpy(n_y, &dy, 8); memcpy(n_s, &fs, 4);
        f = add_feature("周辺地図の位置と大きさ", cfg.miniX != 1049.0 || cfg.miniY != 209.0 || cfg.miniSize != 128.0);
        add_data_site(f, "+8A0560", 0x8A0560, 4, e_x, n_x);
        add_data_site(f, "+8A1510", 0x8A1510, 8, e_y, n_y);
        add_data_site(f, "+854354", 0x854354, 4, e_s, n_s);
    }

    /* (122) 画面の部品の位置: 1 人プレイの配置の表(.rdata、横・縦の小数)を書き換える。
           +84F8E8/EC = 自分のゲージ(87, 608。+7A917D・+7BA59D などが読む)、+84F8F8/FC = ゲージの上のアイコン(120, 584)、
           +84F908/0C = 命令の枠(100, 490)、+8A1BB8/B4 = K.O.COUNT(1053, 646。+7188E5)、+84F958/5C = 周辺地図の枠(915, 66。+7BA3B3) */
    {
        static BYTE e_h[10][4], n_h[10][4];
        static const float ov_[10] = {87.0f, 608.0f, 120.0f, 584.0f, 100.0f, 490.0f, 1053.0f, 646.0f, 915.0f, 66.0f};
        static const int grp[10] = {0, 0, 0, 0, 1, 1, 2, 2, 4, 4}, ax[10] = {0, 1, 0, 1, 0, 1, 0, 1, 0, 1};
        int i;
        for (i = 0; i < 10; i++) {
            float nv = ov_[i] + (float)cfg.hudOff[grp[i]][ax[i]];
            memcpy(e_h[i], &ov_[i], 4); memcpy(n_h[i], &nv, 4);
        }
        f = add_feature("自分のゲージの位置", cfg.hudOff[0][0] != 0 || cfg.hudOff[0][1] != 0);
        add_data_site(f, "+84F8E8", 0x84F8E8, 4, e_h[0], n_h[0]);
        add_data_site(f, "+84F8EC", 0x84F8EC, 4, e_h[1], n_h[1]);
        add_data_site(f, "+84F8F8", 0x84F8F8, 4, e_h[2], n_h[2]);
        add_data_site(f, "+84F8FC", 0x84F8FC, 4, e_h[3], n_h[3]);
        f = add_feature("命令の枠の位置", cfg.hudOff[1][0] != 0 || cfg.hudOff[1][1] != 0);
        add_data_site(f, "+84F908", 0x84F908, 4, e_h[4], n_h[4]);
        add_data_site(f, "+84F90C", 0x84F90C, 4, e_h[5], n_h[5]);
        f = add_feature("K.O.COUNT の位置", cfg.hudOff[2][0] != 0 || cfg.hudOff[2][1] != 0);
        add_data_site(f, "+8A1BB8", 0x8A1BB8, 4, e_h[6], n_h[6]);
        add_data_site(f, "+8A1BB4", 0x8A1BB4, 4, e_h[7], n_h[7]);
        f = add_feature("戦局のゲージの位置", cfg.hudOff[4][0] != 0 || cfg.hudOff[4][1] != 0);
        add_data_site(f, "+84F958", 0x84F958, 4, e_h[8], n_h[8]);
        add_data_site(f, "+84F95C", 0x84F95C, 4, e_h[9], n_h[9]);
    }
    /* (123) 全体の地図: +6BFEA0 が 左 = [8A0870](1049、小数 8 バイト)− 幅 × 0.5、上 = [8A0858](81)+ 0.5 で置く(+6F55C1 / +6F55D5 も同じ)。
             81 と 75([8A0FE8])は他でも使う値なので、読む命令の番地を DLL の変数に向け替える。
       (123) K.O.COUNT の数字: +6E1EAA が 横 [8A0DE4](1141)・縦 [8A0DE0](606)。606 は他でも使うので向け替える */
    {
        static BYTE e_wx[8], n_wx[8], e_kx[4], n_kx[4];
        static BYTE b_wy1[6] = {0xDC, 0x05}, b_wy2[6] = {0xDC, 0x05}, b_wy3[6] = {0xDD, 0x05}, b_ky[6] = {0xD9, 0x05};
        double wx0 = 1049.0, wx1 = 1049.0 + cfg.hudOff[3][0];
        float kx0 = 1141.0f, kx1 = 1141.0f + (float)cfg.hudOff[2][0];
        DWORD d2;
        memcpy(e_wx, &wx0, 8); memcpy(n_wx, &wx1, 8); memcpy(e_kx, &kx0, 4); memcpy(n_kx, &kx1, 4);
        d2 = g_base + A(0x8A0858); memcpy(b_wy1 + 2, &d2, 4);
        d2 = g_base + A(0x8A0FE8); memcpy(b_wy2 + 2, &d2, 4); memcpy(b_wy3 + 2, &d2, 4);
        d2 = g_base + A(0x8A0DE0); memcpy(b_ky + 2, &d2, 4);
        wmapY = 81.0 + cfg.hudOff[3][1]; wmapY2 = 75.0 + cfg.hudOff[3][1]; koDigY = 606.0f + (float)cfg.hudOff[2][1];
        f = add_feature("全体の地図の位置", cfg.hudOff[3][0] != 0 || cfg.hudOff[3][1] != 0);
        add_data_site(f, "+8A0870", 0x8A0870, 8, e_wx, n_wx);
        add_disp_site(f, "+6BFF48", 0x6BFF48, 6, b_wy1, 2, &wmapY);    /* fadd qword [8A0858](81) */
        add_disp_site(f, "+6F55D5", 0x6F55D5, 6, b_wy2, 2, &wmapY2);   /* fadd qword [8A0FE8](75) */
        add_disp_site(f, "+6F55DD", 0x6F55DD, 6, b_wy3, 2, &wmapY2);   /* fld qword [8A0FE8](75) */
        f = add_feature("K.O.COUNT の数字の位置", cfg.hudOff[2][0] != 0 || cfg.hudOff[2][1] != 0);
        add_data_site(f, "+8A0DE4", 0x8A0DE4, 4, e_kx, n_kx);
        add_disp_site(f, "+6E1EB4", 0x6E1EB4, 6, b_ky, 2, &koDigY);    /* fld dword [8A0DE0](606) */
    }
    /* (123) 連撃数(CHAIN): +71A3B0 など。文字は 横 [8A1898](121、共用)+…・縦 [8A1BFC](316)、または 横 [85C838] / [8A1C00](185)。
             数字は 横 [85EEFC](217、共用)・縦 [8A12D0](275、共用)。共用の値は読む命令を向け替える */
    {
        static BYTE e_c[3][8], n_c[3][8];
        static BYTE b_cl[6] = {0xDC, 0x05}, b_cdx[6] = {0xD9, 0x05}, b_cdy[6] = {0xDD, 0x05};
        float cy0 = 316.0f, cy1 = 316.0f + (float)cfg.hudOff[5][1], cx0 = 185.0f, cx1 = 185.0f + (float)cfg.hudOff[5][0];
        double dx0 = 185.0, dx1 = 185.0 + cfg.hudOff[5][0];
        DWORD d3;
        memcpy(e_c[0], &cy0, 4); memcpy(n_c[0], &cy1, 4);
        memcpy(e_c[1], &cx0, 4); memcpy(n_c[1], &cx1, 4);
        memcpy(e_c[2], &dx0, 8); memcpy(n_c[2], &dx1, 8);
        d3 = g_base + A(0x8A1898); memcpy(b_cl + 2, &d3, 4);
        d3 = g_base + A(0x85EEFC); memcpy(b_cdx + 2, &d3, 4);
        d3 = g_base + A(0x8A12D0); memcpy(b_cdy + 2, &d3, 4);
        chainLX = 121.0 + cfg.hudOff[5][0]; chainDX = 217.0f + (float)cfg.hudOff[5][0]; chainDY = 275.0 + cfg.hudOff[5][1];
        f = add_feature("連撃数(CHAIN)の位置", cfg.hudOff[5][0] != 0 || cfg.hudOff[5][1] != 0);
        add_data_site(f, "+8A1BFC", 0x8A1BFC, 4, e_c[0], n_c[0]);
        add_data_site(f, "+85C838", 0x85C838, 4, e_c[1], n_c[1]);
        add_data_site(f, "+8A1C00", 0x8A1C00, 8, e_c[2], n_c[2]);
        add_disp_site(f, "+71A841", 0x71A841, 6, b_cl, 2, &chainLX);    /* fadd qword [8A1898](121) */
        add_disp_site(f, "+71A937", 0x71A937, 6, b_cdx, 2, &chainDX);   /* fld dword [85EEFC](217) */
        add_disp_site(f, "+71A94B", 0x71A94B, 6, b_cdy, 2, &chainDY);   /* fld qword [8A12D0](275) */
    }
    /* (124) 戦っている敵の武将のゲージ(名前・HP・秘計の印): 配置の表 +84F918(90, 42)。+718EF4 / +7A9094 / +7A90FD / +7BA42D が読む。
             拠点の耐久力の枠(城の印と数): +84F928(578, 39)。+717040 が読む */
    {
        static BYTE e_t[4][4], n_t[4][4];
        static const float ov2[4] = {90.0f, 42.0f, 578.0f, 39.0f};
        int i;
        for (i = 0; i < 4; i++) {
            float nv = ov2[i] + (float)cfg.hudOff[6 + i / 2][i % 2];
            memcpy(e_t[i], &ov2[i], 4); memcpy(n_t[i], &nv, 4);
        }
        f = add_feature("敵の武将のゲージの位置", cfg.hudOff[6][0] != 0 || cfg.hudOff[6][1] != 0);
        add_data_site(f, "+84F918", 0x84F918, 4, e_t[0], n_t[0]);
        add_data_site(f, "+84F91C", 0x84F91C, 4, e_t[1], n_t[1]);
        f = add_feature("拠点の耐久力の枠の位置", cfg.hudOff[7][0] != 0 || cfg.hudOff[7][1] != 0);
        add_data_site(f, "+84F928", 0x84F928, 4, e_t[2], n_t[2]);
        add_data_site(f, "+84F92C", 0x84F92C, 4, e_t[3], n_t[3]);
    }

    /* 15. 相性のスローの速さ: FUN_00e14400(Ghidra 0xE14400)は武将ごとの「1回の更新で進む時間」(行動の部品 +0x20、普段 1.0)を、
           いくつかの倍率を掛けて決める。その中の「状態 0x0C の効果」(状態の一覧の種類 0x0C、+0x2F0 が立っている時)が
           相性で負けている時の敵の攻撃・武器切り替え攻撃・反撃の演出のスロー(CE の試験で確認、2026-11-03)。
           その倍率が SlowSpeed より小さい時は SlowSpeed にする(1 = スロー無し、0 = 元のまま)。 */
    slowMin = (float)cfg.slowSpeed;
    f = add_feature("相性のスローの速さ", cfg.slowSpeed > 0);
    add_site(f, "+6545F5", 0x6545F5, 2, b_sl1, NULL, NULL);            /* call eax(効果->+0xC) */
    add_site(f, "+6545F7", 0x6545F7, 8, b_sl2, hk_slowCap, &R_slowCap); /* fmul [esp+10] / fstp [esp+10] */
    add_site(f, "+6545FF", 0x6545FF, 7, b_sl3, NULL, NULL);            /* cmp byte ptr [edi+308],0 */

    /* 16. 反撃の猶予の有無: FUN_00e2e300(Ghidra 0xE2E300、呼び出し元 FUN_00e36860)は、その武将の相性がプレイヤーより有利で
           近くにいれば 1 を返し、敵のチャージ攻撃・武器切り替え攻撃の出始めに「武器切り替えで反撃できる猶予(スロー)」を作る。
           CounterWindow=0 の時は、比べた結果の分岐 jnz を必ず飛ぶ jmp にして、常に 0 を返させる(CE の試験で確認、2026-11-04)。 */
    {
        static const BYTE e_cw0[] = {0x83, 0xF8, 0x02};
        static const BYTE e_cw1[] = {0x0F, 0x85, 0x90, 0x00, 0x00, 0x00};
        static const BYTE n_cw1[] = {0xE9, 0x91, 0x00, 0x00, 0x00, 0x90};
        f = add_feature("反撃の猶予を無くす", cfg.counterWindow == 0);
        add_data_site(f, "+66E34B", 0x66E34B, 6, e_cw1, n_cw1);
        add_site(f, "+66E348", 0x66E348, 3, e_cw0, NULL, NULL);    /* cmp eax,2 */
    }

    /* 17. 秘計の再使用までの長さ: FUN_00eba0c0(Ghidra 0xEBA0C0、秘計を使った時)は、定義の表([Launch+9C3BD4] + 種類×0x76)の
           +0x20(秒)× 60 を「使えるようになる時刻」に足す。その秒に、プレイヤー側 / 敵で別々の倍率を掛ける。 */
    stPtrBase = g_base + A(0x9C39E0);
    stPlayerScale = (float)cfg.stPlayerCd;
    stEnemyScale = (float)cfg.stEnemyCd;
    stAllyScale = (float)cfg.stAllyCd;
    {
        static const BYTE e_st1[] = {0x0F, 0xBF, 0x46, 0x20, 0x89, 0x4C, 0x3A, 0x28};               /* movsx eax,word [esi+20] / mov [edx+edi+28],ecx */
        static const BYTE e_st0[] = {0x8B, 0x53, 0x14, 0x8B, 0x48, 0x44, 0x6B, 0xD2, 0x2C};         /* mov edx,[ebx+14] / mov ecx,[eax+44] / imul edx,edx,2C */
        static const BYTE e_st2[] = {0x83, 0xF8, 0xFF, 0x75, 0x10};                                 /* cmp eax,-1 / jnz */
        static const BYTE e_st3[] = {0x8B, 0xD0, 0xC1, 0xE2, 0x04, 0x2B, 0xD0, 0x8D, 0x04, 0x91};   /* eax*60 + ecx */
        f = add_feature("秘計の再使用までの長さ", cfg.stPlayerCd != 1 || cfg.stEnemyCd != 1 || cfg.stAllyCd != 1 || g_stOverrideCount > 0);
        add_site(f, "+6FA142", 0x6FA142, 9, e_st0, NULL, NULL);
        add_site(f, "+6FA14B", 0x6FA14B, 8, e_st1, hk_stCd, &R_stCd);
        add_site(f, "+6FA153", 0x6FA153, 5, e_st2, NULL, NULL);
        add_site(f, "+6FA168", 0x6FA168, 10, e_st3, NULL, NULL);
    }
    /* 18. AI の秘計の追加の待ち時間: 同じ関数の後半で、プレイヤー以外(勢力の欄 +0x68 bit8 が無い)の時だけ、6枠全部に
           +900(15秒)、使った枠は +1800(30秒)/ 種類 0x15・0x18 は +4500 / 0x19・0x28・0x29 は +3600 / 0x1E・0x1F・0x22・0x23・0x3C は +7200 を足す。
           ループの前(+6FA1A7)で6枠の値を控え、関数の出口(+6FA20A)で足された分に倍率を掛ける。依頼 +0x34 = 0 なら味方の武将、それ以外は敵。 */
    stAllyWaitScale = (float)cfg.stAllyWait;
    stEnemyWaitScale = (float)cfg.stEnemyWait;
    {
        static const BYTE e_w0[] = {0xC1, 0xE8, 0x08, 0xA8, 0x01, 0x75, 0x63};                          /* shr eax,8 / test al,1 / jnz +63 */
        static const BYTE e_w1[] = {0x33, 0xF6, 0x8D, 0x57, 0x24, 0x8D, 0x64, 0x24, 0x00};              /* xor esi,esi / lea edx,[edi+24] / lea esp,[esp] */
        static const BYTE e_w2[] = {0x8B, 0x4A, 0xF8, 0x83, 0xF9, 0x7F};                                /* mov ecx,[edx-8] / cmp ecx,7F */
        static const BYTE e_w3[] = {0x46, 0x83, 0xC2, 0x2C, 0x83, 0xFE, 0x06, 0x7C, 0xA6};              /* inc esi / add edx,2C / cmp esi,6 / jl */
        static const BYTE e_w4[] = {0x5F, 0x5E, 0x5D, 0x5B, 0xC3, 0x90};                                /* pop edi / pop esi / pop ebp / pop ebx / ret / nop */
        f = add_feature("AI の秘計の追加の待ち時間", cfg.stAllyWait != 1 || cfg.stEnemyWait != 1);
        add_site(f, "+6FA1A0", 0x6FA1A0, 7, e_w0, NULL, NULL);
        add_site(f, "+6FA1A7", 0x6FA1A7, 9, e_w1, hk_stWaitIn, &R_stWaitIn);
        add_site(f, "+6FA1B0", 0x6FA1B0, 6, e_w2, NULL, NULL);
        add_site(f, "+6FA201", 0x6FA201, 9, e_w3, NULL, NULL);
        add_site(f, "+6FA20A", 0x6FA20A, 6, e_w4, hk_stWaitOut, NULL);
    }

    /* 19. AI の軍の秘計の待ち時間: FUN_00f3c640(Ghidra 0xF3C640、AI の武将が秘計を使うかを決める)は、軍の誰かが秘計を使うと
           軍の欄([基準]+0x58+軍×0x2E8)の +0xA4 = 今 + 45秒 ± 揺らぎ にし、それまで軍の全員が使わない。その待ちに倍率。 */
    stAllyArmyScale = (float)cfg.stAllyArmy;
    stEnemyArmyScale = (float)cfg.stEnemyArmy;
    {
        static const BYTE e_a0[] = {0x2B, 0xDF, 0x8B, 0xCB, 0xC1, 0xE1, 0x04, 0x2B, 0xCB, 0x03, 0xC6, 0x8D, 0x14, 0x88};   /* sub ebx,edi … add eax,esi / lea edx,[eax+ecx*4] */
        static const BYTE e_a1[] = {0x8B, 0x44, 0x24, 0x18, 0x89, 0x90, 0xA4, 0x00, 0x00, 0x00};                         /* mov eax,[esp+18] / mov [eax+A4],edx */
        static const BYTE e_a2[] = {0x5F, 0x5E, 0x5B, 0x8B, 0xE5, 0x5D, 0xC3};                                           /* 後始末 */
        f = add_feature("AI の軍の秘計の待ち時間", cfg.stAllyArmy != 1 || cfg.stEnemyArmy != 1);
        add_site(f, "+77CAD2", 0x77CAD2, 14, e_a0, NULL, NULL);
        add_site(f, "+77CAE0", 0x77CAE0, 10, e_a1, hk_stArmy, &R_stArmy);
        add_site(f, "+77CAEA", 0x77CAEA, 7, e_a2, NULL, NULL);
    }
    /* 20. AI の秘計のポイントの回復: 同じ関数で、20 秒に1回 武将の秘計の記録 +0x10(ポイント、上限 +0x0C = 8)を +1 する。その量を変える。 */
    stAllyPointGain = (DWORD)cfg.stAllyPoint;
    stEnemyPointGain = (DWORD)cfg.stEnemyPoint;
    {
        static const BYTE e_p0[] = {0x83, 0xFA, 0x01, 0x75, 0x20};                                                       /* cmp edx,1 / jnz */
        static const BYTE e_p1[] = {0x8B, 0x43, 0x10, 0x8B, 0x4B, 0x0C, 0x33, 0xD2, 0x40};                               /* mov eax,[ebx+10] / mov ecx,[ebx+C] / xor edx,edx / inc eax */
        static const BYTE e_p2[] = {0x0F, 0x98, 0xC2, 0x4A, 0x23, 0xD0, 0x3B, 0xD1, 0x7F, 0x0A, 0x33, 0xC9, 0x85};       /* sets dl / dec edx / and / cmp / jg … */
        f = add_feature("AI の秘計のポイントの回復", cfg.stAllyPoint != 1 || cfg.stEnemyPoint != 1);
        add_site(f, "+77C6EC", 0x77C6EC, 5, e_p0, NULL, NULL);
        add_site(f, "+77C6F1", 0x77C6F1, 9, e_p1, hk_stPoint, &R_stPoint);
        add_site(f, "+77C6FA", 0x77C6FA, 13, e_p2, NULL, NULL);
    }

    /* 10. HPの倍率(受けるダメージを減らす): FUN_00ea78e0(Ghidra 0xEA78E0、HPを増減させる関数。EAX=参加者の番号、
           引数=増減量の小数)の入口で、増減量が負(ダメージ)で、その武将の TypeID が対象なら、増減量に 1/倍率 を掛ける。
           ゲージの長さ(最大HP)は元のまま。参照元12か所の全てのダメージ・回復がここを通る。 */
    {
        int ea;
        if (cfg.abDmg[0] != 1.0f || cfg.abDmg[1] != 1.0f) adOn = 1;   /* (386) オートバトル中のプレイヤーの倍率も ADSC の所で */
        ea = cfg.eaDmg[0] != 1.0 || cfg.eaDmg[1] != 1.0 || cfg.eaDmg[2] != 1.0 || dpProbe || dkOn || adOn;   /* (365) ADSC (356) ダメージの調べも 当たりの処理を使う(358 種類ごとの倍率も) */
        static const BYTE e_hit[] = {0x56, 0x8B, 0xF1, 0x8B, 0x06};   /* push esi / mov esi,ecx / mov eax,[esi] */
        static const BYTE e_e4[] = {0x8B, 0x8E, 0xC0, 0x04, 0x00, 0x00, 0x66, 0x89, 0x81, 0xE4, 0x00, 0x00, 0x00};
        f = add_feature("敵の兵長・兵の攻撃・ガードの頻度(AI の表の行)", cfg.eaRate[0] != 1.0 || cfg.eaRate[1] != 1.0 || cfg.eaRate[2] != 1.0
            || cfg.eaRow[0] >= 0 || cfg.eaRow[1] >= 0 || cfg.eaRow[2] >= 0);
        add_site(f, "+7274CE", 0x7274CE, 13, e_e4, hk_esE4, &R_esE4);
        {
            static const BYTE e_cu[] = {0xE8, 0x90, 0xFC, 0xFF, 0xFF};          /* call +77CBF0 */
            static const BYTE e_d30[] = {0x8B, 0x40, 0x30, 0xC3, 0xCC};         /* mov eax,[eax+30] / ret / int3 */
            static const BYTE e_d34[] = {0x8B, 0x40, 0x34, 0xC3, 0xCC};
            f = add_feature("敵の兵長・兵の AI の難易度", cfg.eaDiff[0] >= 0 || cfg.eaDiff[1] >= 0 || cfg.eaDiff[2] >= 0);
            add_site(f, "+77CF5B", 0x77CF5B, 5, e_cu, hk_aiUnit, &R_aiUnit);
            add_site(f, "+8018", 0x8018, 5, e_d30, hk_diff30, &R_diff30);
            add_site(f, "+8058", 0x8058, 5, e_d34, hk_diff34, &R_diff34);
        }
        {
            static const BYTE e_om[] = {0xD9, 0x44, 0x24, 0x0C, 0xD9, 0xEE, 0xDA, 0xE9};   /* fld [esp+0c] / fldz / fucompp */
            f = add_feature("画面外の進軍の速さ", cfg.omSpeed[0] != 1.0 || cfg.omSpeed[1] != 1.0 || cfg.omDefend[0] != 1.0 || cfg.omDefend[1] != 1.0);
            add_site(f, "+7544FE", 0x7544FE, 8, e_om, hk_offMove, &R_offMove);
        }
        f = add_feature("敵の兵長・兵の与えるダメージ(当たりの処理)", ea);
        add_site(f, "+688420", 0x688420, 5, e_hit, hk_hit, &R_hit);
        f = add_feature("HPの倍率(受けるダメージを減らす)", cfg.hpDmgCount > 0 || (cfg.abEnable && cfg.abDmgScale != 1.0) || ea);
    }
    add_site(f, "+6E78E0", 0x6E78E0, 8, b_dmg1, hk_hpDmg, &R_hpDmg);
    add_site(f, "+6E78EA", 0x6E78EA, 6, b_dmg2, NULL, NULL);
    add_site(f, "+6E78F0", 0x6E78F0, 16, b_dmg3, NULL, NULL);

    /* 8. 付け替え先なしの守り: 描画の FUN_00db0d10 / FUN_00db0d80 は、物体を別の行へ付け替える
          FUN_00dab7e0 が「見つからない」(-1)を返しても確かめず、表の -1 番目(=0x2378 の入った欄)を
          物体として使って落ちる(0x5F0D61 / 0x5F0E59 / 0x5F0E66 のクラッシュ)。-1 の時は付け替えをやめ、元の物体のまま続ける。 */
    f = add_feature("クラッシュの守り(付け替え先なし)", cfg.crashGuardRedirect != 0);
    add_site(f, "+5F0D55", 0x5F0D55, 5, b_rd1, NULL, NULL);
    add_site(f, "+5F0D5A", 0x5F0D5A, 7, b_rdEdi, hk_cgRedir1, &R_cgRedir1);
    add_site(f, "+5F0DF2", 0x5F0DF2, 9, b_rd2, NULL, NULL);
    add_site(f, "+5F0DFB", 0x5F0DFB, 7, b_rdEsi, hk_cgRedir2, &R_cgRedir2);
    add_site(f, "+5F0E45", 0x5F0E45, 9, b_rd3, NULL, NULL);
    add_site(f, "+5F0E4E", 0x5F0E4E, 7, b_rdEbx, hk_cgRedir3, &R_cgRedir3);
    /* FUN_00e26d70(0xE26D70): 記録の +0xC の行が -1(居ない馬)でも表を読み、0x2378 を物体として使う
       (0x666E22 のクラッシュ)。行が負なら物体を 0 にして、ゲーム自身の「物体が無い」時の流れ(0xE2707E)へ進ませる。 */
    f = add_feature("クラッシュの守り(馬の居ない記録)", cfg.crashGuardRedirect != 0);
    add_site(f, "+666D89", 0x666D89, 5, b_row1, NULL, NULL);
    add_site(f, "+666D8E", 0x666D8E, 7, b_row2, NULL, NULL);
    add_site(f, "+666D95", 0x666D95, 7, b_row3, hk_cgRow, &R_cgRow);
    add_site(f, "+666DA4", 0x666DA4, 8, b_row4, NULL, NULL);

    /* 8b. 部品が無いの守り: G 0xDDDD6D〜 で ESI->+0xA0() が 0 を返すと 0xDDDD7D `mov [eax+14],edi` で落ちる(2026-11-05、クリアまでの途中)。
           0 の時はこの関数の残りを飛ばして元と同じ後始末で戻る。 */
    {
        static const BYTE e_np1[] = {0x8B, 0x06, 0x8B, 0x90, 0xA0, 0x00, 0x00, 0x00, 0x8B, 0xCE, 0xFF, 0xD2};   /* mov eax,[esi] / mov edx,[eax+A0] / mov ecx,esi / call edx */
        static const BYTE e_np2[] = {0x8B, 0x4C, 0x24, 0x10, 0x89, 0x78, 0x14};                               /* mov ecx,[esp+10] / mov [eax+14],edi */
        static const BYTE e_np3[] = {0x89, 0x48, 0x3C, 0xC7, 0x40, 0x40, 0x00, 0x00, 0x00, 0x00, 0x8B, 0x40, 0x48};   /* mov [eax+3C],ecx / mov [eax+40],0 / mov eax,[eax+48] */
        static const BYTE e_np4[] = {0x5F, 0x5E, 0x85, 0xC0, 0x74, 0x06};                                       /* pop edi / pop esi / test eax,eax / jz */
        f = add_feature("クラッシュの守り(部品が無い)", cfg.crashGuardNullPart != 0);
        add_site(f, "+61DD6D", 0x61DD6D, 12, e_np1, NULL, NULL);
        add_site(f, "+61DD79", 0x61DD79, 7, e_np2, hk_cgNullPart, &R_cgNullPart);
        add_site(f, "+61DD80", 0x61DD80, 13, e_np3, NULL, NULL);
        add_site(f, "+61DD8D", 0x61DD8D, 6, e_np4, NULL, NULL);
    }

    /* 7. 範囲外の番号の守り: FUN_00dd6d30(Ghidra 0xDD6D30)は番号が 150〜299 か 450 以上(1802以外)だと
          わざと 0 番地を読んで落ちる(0xDD6D74 `xor eax,eax / mov eax,[eax+28]`)。そこで -1(「無し」、
          同じ関数が 300〜449 で中身が無い時に返す値)を返す。 */
    f = add_feature("クラッシュの守り(範囲外の番号)", cfg.crashGuardBadId != 0);
    add_site(f, "+616D30", 0x616D30, 12, b_badId1, NULL, NULL);
    add_site(f, "+616D6D", 0x616D6D, 7, b_badId2, NULL, NULL);
    add_site(f, "+616D74", 0x616D74, 6, b_badId3, hk_cgBadId, NULL);
    /* 呼び出し元 FUN_00e4a080(0xE4AAAC で呼ぶ)は、結果が 0x937 を超えると 0 番地+0xE を読んで落ちる
       (0x68AAC7 のクラッシュ。ゲームが -1 を返す時も同じ)。そこで、範囲外の時は中身が全て0の
       「空の武将の記録」を読ませる(+0xE が 0 = 特別な武将ではない、の扱いになる)。 */
    add_site(f, "+68AAA6", 0x68AAA6, 11, b_rec1, NULL, NULL);
    add_site(f, "+68AAB1", 0x68AAB1, 5, b_rec2, hk_cgCharRec, &R_cgCharRec);
    add_site(f, "+68AAB6", 0x68AAB6, 6, b_rec3, NULL, NULL);
    add_site(f, "+68AABC", 0x68AABC, 4, b_rec4, NULL, NULL);
    add_site(f, "+68AAC0", 0x68AAC0, 11, b_rec5, NULL, NULL);

    /* 18. カメラ距離(FOV)設定: 開発2の dw8e_camera_editor_mod.py が外部から書き換えていた8つの固定の
           数値([Launch.exe+9000E8]〜+900118、.data にある初期値で、カメラの処理が毎フレーム読む。
           通常カメラ/ガードカメラそれぞれ 目線・距離・目線の高さ・目線傾き)。.py はゲームの外から
           WriteProcessMemory で書き込んでいたが、同じ値はDLLの中から起動時に一度書き換えれば以後も
           保たれる(他の .rdata の数値上書きと同じ仕組み)。2026-11-06、ユーザー提供の値で確認済みのバイト列。 */
    {
        static const BYTE e_nd[4] = {0x00, 0x00, 0xFA, 0x43};   /* 500.0f */
        static const BYTE e_ne[4] = {0x00, 0x00, 0xE1, 0x43};   /* 450.0f */
        static const BYTE e_nh[4] = {0x00, 0x00, 0x02, 0x43};   /* 130.0f */
        static const BYTE e_nt[4] = {0xDD, 0x35, 0x7A, 0xBE};   /* -0.2443f */
        static const BYTE e_gd[4] = {0x00, 0x00, 0xFA, 0x43};   /* 500.0f */
        static const BYTE e_ge[4] = {0x00, 0x00, 0xE1, 0x43};   /* 450.0f */
        static const BYTE e_gh[4] = {0x00, 0x00, 0x02, 0x43};   /* 130.0f */
        static const BYTE e_gt[4] = {0x00, 0x00, 0x00, 0x00};   /* 0.0f */
        static BYTE n_nd[4], n_ne[4], n_nh[4], n_nt[4], n_gd[4], n_ge[4], n_gh[4], n_gt[4];
        float cv;
        cv = (float)cfg.camNormalDistance;  memcpy(n_nd, &cv, 4);
        cv = (float)cfg.camNormalEye;       memcpy(n_ne, &cv, 4);
        cv = (float)cfg.camNormalEyeHeight; memcpy(n_nh, &cv, 4);
        cv = (float)cfg.camNormalEyeTilt;   memcpy(n_nt, &cv, 4);
        cv = (float)cfg.camGuardDistance;   memcpy(n_gd, &cv, 4);
        cv = (float)cfg.camGuardEye;        memcpy(n_ge, &cv, 4);
        cv = (float)cfg.camGuardEyeHeight;  memcpy(n_gh, &cv, 4);
        cv = (float)cfg.camGuardEyeTilt;    memcpy(n_gt, &cv, 4);
        f = add_feature("カメラ距離(FOV)設定",
            cfg.camNormalDistance != 500 || cfg.camNormalEye != 450 || cfg.camNormalEyeHeight != 130 || cfg.camNormalEyeTilt != -0.2443 ||
            cfg.camGuardDistance != 500 || cfg.camGuardEye != 450 || cfg.camGuardEyeHeight != 130 || cfg.camGuardEyeTilt != 0);
        add_data_site(f, "+9000E8(通常目線)",   0x9000E8, 4, e_ne, n_ne);
        add_data_site(f, "+9000EC(通常距離)",   0x9000EC, 4, e_nd, n_nd);
        add_data_site(f, "+9000F0(通常高さ)",   0x9000F0, 4, e_nh, n_nh);
        add_data_site(f, "+9000F8(通常傾き)",   0x9000F8, 4, e_nt, n_nt);
        add_data_site(f, "+900104(ガード目線)", 0x900104, 4, e_ge, n_ge);
        add_data_site(f, "+900108(ガード距離)", 0x900108, 4, e_gd, n_gd);
        add_data_site(f, "+90010C(ガード高さ)", 0x90010C, 4, e_gh, n_gh);
        add_data_site(f, "+900114(ガード傾き)", 0x900114, 4, e_gt, n_gt);
    }

    /* 19. 用途不明の数値の上書き(.rdata、4箇所)。デフォルト値と実機のバイト列は2026-11-06に
           Launch.exe から直接確認済み。元の値と違う時だけ、それぞれ独立した機能として書き換える。 */
    {
        static const BYTE e_r1[4] = {0x00, 0x40, 0x9C, 0x45};   /* 5000.0f */
        static const BYTE e_r2[4] = {0x00, 0x40, 0x1C, 0x45};   /* 2500.0f */
        static const BYTE e_r3[4] = {0x00, 0x40, 0x9C, 0x46};   /* 20000.0f */
        static const BYTE e_r4[4] = {0x00, 0xA0, 0x0C, 0x46};   /* 9000.0f */
        static BYTE n_r1[4], n_r2[4], n_r3[4], n_r4[4];
        float cv;
        cv = (float)cfg.rawVal1; memcpy(n_r1, &cv, 4);
        cv = (float)cfg.rawVal2; memcpy(n_r2, &cv, 4);
        cv = (float)cfg.rawVal3; memcpy(n_r3, &cv, 4);
        cv = (float)cfg.rawVal4; memcpy(n_r4, &cv, 4);
        f = add_feature("用途不明の数値1(+8A0FB0)", cfg.rawVal1 != 0);
        add_data_site(f, "+8A0FB0", 0x8A0FB0, 4, e_r1, n_r1);
        f = add_feature("用途不明の数値2(+847C00)", cfg.rawVal2 != 0);
        add_data_site(f, "+847C00", 0x847C00, 4, e_r2, n_r2);
        f = add_feature("用途不明の数値3(+8A00EC)", cfg.rawVal3 != 0);
        add_data_site(f, "+8A00EC", 0x8A00EC, 4, e_r3, n_r3);
        f = add_feature("用途不明の数値4(+8A21E0)", cfg.rawVal4 != 0);
        add_data_site(f, "+8A21E0", 0x8A21E0, 4, e_r4, n_r4);
    }
}

/* ================================================================
 *  味方の野良雑魚兵(AllyStrayZako=0 の時、2つの値を0にし続ける)
 * ================================================================ */
static DWORD g_strayResetCount;
static void keep_stray_zero(void)
{
    static const DWORD offs[2] = {0x8A0D80, 0x84CA60};
    int i;
    for (i = 0; i < 2; i++) {
        volatile float *p = (volatile float *)(g_base + A(offs[i]));
        if (*p != 0.0f) {
            DWORD old;
            if (VirtualProtect((void *)p, 4, PAGE_READWRITE, &old)) {
                *p = 0.0f;
                VirtualProtect((void *)p, 4, old, &old);
                g_strayResetCount++;
            }
        }
    }
}

/* ================================================================
 *  秘計の効果時間・範囲(定義の表 [Launch.exe+9C3BD4] + 種類×0x76、0x70 種類)を、読み込まれた後のメモリの上で書き換える。
 *  効果は8バイトずつ 3つ: +0x02 / +0x0A / +0x12 = ?、+0x04 / +0x0C / +0x14 = 効果時間(秒、-1 = 無し)、+0x06 / +0x0E / +0x16 = 効果の種類、+0x08 / … = 強さ。
 *  毒霧・妖霧(効果の種類 2 = 場に置く物)は +0x02 も効果時間と同じ値なので一緒に変える。+0x34 = 味方に効く半径とみられる(1000)。
 *  ゲームが表を読み直したら(中身が書いた値と違ったら)、その時の中身を元の値として掛け直す(重ねがけしない)。
 * ================================================================ */
#define ST_N 0x70
#define ST_SZ 0x76
static BYTE g_stWritten[ST_N * ST_SZ];
static int stDumped; static DWORD stAiCnt[2], spApplied, ssApplied, spSame; static BYTE stOrigTab[ST_N * ST_SZ];   /* (259) ゲームの元の値(同じ値の行は書かない) */
/* (248) 秘計の名前(ini の [StratagemOverride] の一覧と同じ、0〜77) */
static const char *const stNames[78] = {
 "炎撃(火計)","氷撃(氷計)","雷撃(雷計)","暗器(闇の計)","発破(爆発)","発破改(衝撃)","毒霧","妖霧","戦神術(戦闘の術)","藤甲術(鎧護)",
 "韋駄天術(運命の翼)","単騎掛け(強襲)","無双","疾風迅雷","阿修羅の力","究極の力","鉄壁の守り","不動","威圧","神速の強襲",
 "変身","回復","奮い立て","集中","養生","接収","前線帰還","簡易櫓","遠距離櫓","強化櫓",
 "弓兵櫓","射手櫓","回復櫓","治癒櫓","投石機","大型投石機","日の祭壇","雨の祭壇","雪の祭壇","風の祭壇",
 "団結","慈愛","進軍","気勢を上げる","防備強化","不退転","鼓舞","召集","連帯","不屈",
 "金城鉄壁","出陣","一撃集中","火攻め","弓兵伏兵","毒矢","拠点罠","強化罠","浸透作戦","流言",
 "挑発","包囲網","偽伝令","拠点修復","援護射撃","業火","洪水","豪雷","雹嵐","疾風",
 "拠点急襲","拠点占拠","全体修復","雁行陣","鱗形陣","蛇行陣","全軍鼓舞","大増援"};
static const char *const stCondNames[19] = {"相手が +42 の範囲","1","2","3","4 自分の HP が少なく相手が近い","5","6","7 いつも偽","8","9","10","11","12","13","14","15","16 いつも偽","17 いつも偽","18 いつも偽"};
static void st_dump(DWORD tab)
{
    char path[MAX_PATH];
    FILE *f;
    int i, k;
    DWORD shotBase = 0, sb = rdw(g_base + A(0x9C3A70));
    if (sb) shotBase = rdw(sb + 0x788);
    snprintf(path, sizeof(path), "%s\\DW8E_Stratagems.txt", g_dir);
    f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "\xEF\xBB\xBF; (248) 秘計の定義の表 [Launch.exe+9C3BD4] + 種類×0x76(ゲームの元の値。mod の倍率を掛ける前)\r\n");
    fprintf(f, "; 変える時は version.ini の [StratagemParam] に「種類.場所(16進)=値」。例: 50.44=100(金城鉄壁の AI の確率)、52.22=2(一撃集中のコストを 2)\r\n");
    fprintf(f, "; 分かっている場所: +02/+0A/+12 ?(場に置く物は効果時間と同じ)、+04/+0C/+14 効果時間(秒)、+06/+0E/+16 効果の種類、+08/+10/+18 強さ(種類 2 = 出す物の番号)\r\n");
    fprintf(f, ";   +20 再使用までの秒、+22 コスト(0 = 使えない)、+32 味方にも効く印、+34 味方に効く半径、+42 AI が使う距離(条件 0)、+44 AI が使う確率(%%)、+48/+4A AI の状況の条件の bit\r\n");
    fprintf(f, "; 出す物(効果の種類 2 の強さの番号)の記録 [[9C3A70]+0x788] + 番号×0xA0 は 下の方。変える時は [StratagemShotParam] に「番号.場所(16進)=値」(小数点ありで 4 バイトの小数)\r\n\r\n");
    for (i = 0; i < ST_N; i++) {
        const short *w = (const short *)((const BYTE *)tab + i * ST_SZ);
        WORD c0 = (WORD)w[0x48 / 2], c1 = (WORD)w[0x4A / 2];
        int any = 0;
        for (k = 0; k < ST_SZ / 2; k++) if (w[k] && w[k] != -1) any = 1;
        if (!any) continue;
        fprintf(f, "[%d] 0x%02X %s  再使用 %d 秒 / コスト %d / AI の確率 %d / AI の距離 %d / 味方の半径 %d\r\n", i, i, i < 78 ? stNames[i] : "?", w[0x20 / 2], w[0x22 / 2], w[0x44 / 2], w[0x42 / 2], w[0x34 / 2]);
        {   DWORD it = rdw(g_base + A(0x9C3BD0)); int b;
            if (it && !IsBadReadPtr((void *)(it + i * 0x18), 0x18)) { const BYTE *r = (const BYTE *)it + i * 0x18;
                fprintf(f, "   情報の表(+3 初めから解禁 %d / +4 分類 %d / +6 bit0 争覇以外でも %d):", r[3], (signed char)r[4], r[6] & 1);
                for (b = 0; b < 0x18; b++) fprintf(f, " %02X", r[b]);
                fprintf(f, "\r\n"); } }
        for (k = 0; k < 3; k++) fprintf(f, "   効果%d: +%02X=%d 時間 %d 種類 %d 強さ %d\r\n", k + 1, 2 + k * 8, w[(2 + k * 8) / 2], w[(4 + k * 8) / 2], w[(6 + k * 8) / 2], w[(8 + k * 8) / 2]);
        fprintf(f, "   AI の条件:");
        for (k = 0; k < 19; k++) if ((k < 16 ? c0 >> k : c1 >> (k - 16)) & 1) fprintf(f, " [%s]", stCondNames[k]);
        if (!(c0 & ~0x0080)) fprintf(f, " → AI は使わない(いつも偽の条件だけ)");
        fprintf(f, "  (+48=%04X +4A=%04X)\r\n   全部(+00 から 2 バイトずつ):", c0, c1);
        for (k = 0; k < ST_SZ / 2; k++) { if (k % 16 == 0) fprintf(f, "\r\n    +%02X:", k * 2); fprintf(f, " %d", w[k]); }
        fprintf(f, "\r\n\r\n");
    }
    if (shotBase && !IsBadReadPtr((void *)shotBase, 0x200 * 0xA0)) {
        BYTE seen[0x200]; memset(seen, 0, sizeof(seen));
        fprintf(f, "; ===== 出す物の記録(効果の種類 2 で使われている番号と その +0x1D)=====\r\n");
        for (i = 0; i < ST_N; i++) for (k = 0; k < 3; k++) {
            const short *w = (const short *)((const BYTE *)tab + i * ST_SZ);
            int id = w[(8 + k * 8) / 2], j;
            if (w[(6 + k * 8) / 2] != 2 || id < 0 || id >= 0x1E0) continue;
            for (j = 0; j < 2; j++) {
                int q = id + j * 0x1D, m;
                const BYTE *r = (const BYTE *)shotBase + q * 0xA0;
                if (q >= 0x200 || seen[q]) continue;
                seen[q] = 1;
                fprintf(f, "[出す物 %d] (秘計 %d %s)\r\n   2 バイト:", q, i, i < 78 ? stNames[i] : "?");
                for (m = 0; m < 0xA0; m += 2) { if (m % 32 == 0) fprintf(f, "\r\n    +%02X:", m); fprintf(f, " %d", *(const short *)(r + m)); }
                fprintf(f, "\r\n   4 バイトの小数:");
                for (m = 0; m < 0xA0; m += 4) { float fv = *(const float *)(r + m); if (fv > 0.001f && fv < 100000.0f) fprintf(f, " +%02X=%.3f", m, fv); }
                fprintf(f, "\r\n\r\n");
            }
        }
    }
    fclose(f);
    mod_log("[秘計] DW8E_Stratagems.txt に定義の表を書き出しました(%08lX)", tab);
    /* (260) [StratagemParam] にそのまま写せる形の 元の値の一覧(0〜77、+02〜+74)。DW8E_StratagemParam_Default.txt */
    snprintf(path, sizeof(path), "%s\\DW8E_StratagemParam_Default.txt", g_dir);
    f = fopen(path, "wb");
    if (!f) return;
    {   static const struct { int o; const char *n; } lab[] = {
            {0x02, "効果1 ?(場に置く物は時間と同じ)"}, {0x04, "効果1 時間(秒)"}, {0x06, "効果1 種類"}, {0x08, "効果1 強さ"},
            {0x0A, "効果2 ?"}, {0x0C, "効果2 時間(秒)"}, {0x0E, "効果2 種類"}, {0x10, "効果2 強さ"},
            {0x12, "効果3 ?"}, {0x14, "効果3 時間(秒)"}, {0x16, "効果3 種類"}, {0x18, "効果3 強さ"},
            {0x1E, "使う条件の種類(-1 = 条件なし)"}, {0x20, "再使用までの秒(-1 = 1 回だけ)"}, {0x22, "コスト(-1 = 使えない)"},
            {0x26, "大規模: 撤退する部隊の数"}, {0x28, "大規模: 発動までの秒"}, {0x2A, "大規模: 必要な拠点の数"},
            {0x32, "味方にも効く印"}, {0x34, "味方に効く半径"}, {0x42, "AI が使う距離(条件 0)"}, {0x44, "AI が使う確率(%)"},
            {0x48, "AI の状況の条件(bit 0〜15)"}, {0x4A, "AI の状況の条件(bit 16〜18 ほか)"}, {0, 0} };
        fprintf(f, "\xEF\xBB\xBF; (260) 秘計の定義の ゲームの元の値(戦場に入った時に mod が書き出します。mod の倍率を掛ける前)\r\n");
        fprintf(f, "; 変えたい行だけを version.ini の [StratagemParam] に写して、数字を変えてください(; から後ろは説明で、読み飛ばされます)\r\n");
        fprintf(f, "; 説明の無い場所は 何に使うか分かっていない値です。場所 +00(種類の番号)は書いていません\r\n");
        fprintf(f, "; Vanilla stratagem values. Copy only the lines you want to change into [StratagemParam] in version.ini\r\n");
        for (i = 0; i < 78; i++) {
            const short *w = (const short *)((const BYTE *)tab + i * ST_SZ);
            fprintf(f, "\r\n; ==== [%d] %s ====\r\n", i, stNames[i]);
            for (k = 2; k < ST_SZ; k += 2) {
                char key[40]; const char *n = 0; int q;
                for (q = 0; lab[q].n; q++) if (lab[q].o == k) n = lab[q].n;
                if (k == 0x48 || k == 0x4A) snprintf(key, sizeof(key), "%d.%02X=0x%04X", i, k, (WORD)w[k / 2]);
                else snprintf(key, sizeof(key), "%d.%02X=%d", i, k, w[k / 2]);
                if (n) fprintf(f, "%-14s; %s\r\n", key, n); else fprintf(f, "%s\r\n", key);
            }
        }
    }
    fclose(f);
    mod_log("[秘計] DW8E_StratagemParam_Default.txt に元の値の一覧を書き出しました");
}
/* (251) 秘計の情報の表 [9C3BD0] + 種類×0x18: +3 = 1 なら初めから解禁(無ければ 覚えた印 [9C3BA0]+0x87F0 の bit を見る、+79DA90)、
   +4 = 分類、+6 bit0 = モード 0xC([9DAE94]+0x640、争覇以外)でも装備できる(+7E4CFB)。Unlock の種類は +3 = 1・+6 |= 1 を保つ */
static DWORD suApplied;
static void st_unlock(void)
{
    DWORD t;
    int i;
    if (!stUnlockN && !siN) return;
    t = rdw(g_base + A(0x9C3BD0));
    if (!t || IsBadWritePtr((void *)t, 0x70 * 0x18)) return;
    {   int q; for (q = 0; q < siN; q++) { BYTE *r = (BYTE *)t + siTab[q].type * 0x18 + siTab[q].off; if (*r != (BYTE)siTab[q].v) { *r = (BYTE)siTab[q].v; suApplied++; } } }   /* (252) */
    for (i = 0; i < 0x70; i++) if (stUnlock[i]) {
        BYTE *r = (BYTE *)t + i * 0x18;
        if (r[3] != 1) { r[3] = 1; suApplied++; }
        if (!(r[6] & 1)) { r[6] |= 1; suApplied++; }
    }
}
/* (258) 設置型の秘計か(情報の表 [9C3BD0] + 種類×0x18 の +4 分類 = 2 建設)。罠(56 / 57)も入れる */
int __cdecl st_isInstall(int type)
{
    DWORD t = rdw(g_base + A(0x9C3BD0));
    if (type == 56 || type == 57) return 1;
    if (!t || type < 0 || type >= 0x70 || IsBadReadPtr((void *)(t + type * 0x18), 0x18)) return 0;
    return *(volatile signed char *)(t + type * 0x18 + 4) == 2;
}
/* (248) 出す物の記録の書き換え(0.5 秒ごと、違っていたら書く) */
static void st_shotParams(void)
{
    DWORD sb, base;
    int q;
    if (!ssN) return;
    sb = rdw(g_base + A(0x9C3A70)); base = sb ? rdw(sb + 0x788) : 0;
    if (!base || IsBadWritePtr((void *)base, 0x200 * 0xA0)) return;
    for (q = 0; q < ssN; q++) {
        BYTE *r = (BYTE *)base + ssTab[q].type * 0xA0 + ssTab[q].off;
        if (ssTab[q].isF) { if (*(float *)r != ssTab[q].fv) { *(float *)r = ssTab[q].fv; ssApplied++; } }
        else if (*(short *)r != ssTab[q].v) { *(short *)r = ssTab[q].v; ssApplied++; }
    }
}
static DWORD g_stPtr, g_stPtrSeen, g_stApplyCount;
static void apply_strat_table(void)
{
    DWORD tab;
    int i, k;
    if (cfg.stDuration == 1 && cfg.stRange == 1 && !g_stOverrideCount && !spN && !stAiUseN && !stDumpOn) return;
    tab = *(volatile DWORD *)(g_base + A(0x9C3BD4));
    if (!tab || IsBadReadPtr((void *)tab, ST_N * ST_SZ)) { g_stPtrSeen = 0; return; }
    if (tab != g_stPtrSeen) { g_stPtrSeen = tab; return; }            /* 同じ番地が2回続いてから(読み込み途中を避ける) */
    if (tab == g_stPtr && memcmp((void *)tab, g_stWritten, ST_N * ST_SZ) == 0) return;   /* 掛け済み */
    {
        DWORD old;
        if (stDumpOn && !stDumped) { st_dump(tab); stDumped = 1; }   /* (248) 書き換える前の値 */
        if (tab != g_stPtr) memcpy(stOrigTab, (void *)tab, ST_N * ST_SZ);   /* (259) 新しい表 = ゲームの元の値 */
        if (!VirtualProtect((void *)tab, ST_N * ST_SZ, PAGE_READWRITE, &old)) return;
        for (i = 0; i < ST_N; i++) {
            BYTE *d = (BYTE *)tab + i * ST_SZ;
            short v;
            double durMul = cfg.stDuration * g_stTypeDurMul[i];   /* 全体の倍率 × この種類だけの追加倍率(既定1) */
            for (k = 0; k < 3; k++) {
                short *dur = (short *)(d + 0x04 + k * 8);
                short *pre = (short *)(d + 0x02 + k * 8);
                if (*dur > 0) {
                    int nv = (int)(*dur * durMul + 0.5);
                    if (k == 0 && *pre == *dur) *pre = (short)(nv > 30000 ? 30000 : nv);
                    *dur = (short)(nv < 1 ? 1 : nv > 30000 ? 30000 : nv);
                }
            }
            /* 範囲: 味方にも効く秘計は +0x32 = 1、+0x34 = 1000(自分と周囲の味方に効く半径とみられる)。+0x42 は範囲ではなかった(2026-11-06 実機) */
            v = *(short *)(d + 0x34);
            if (v > 0) { int nv = (int)(v * cfg.stRange + 0.5); *(short *)(d + 0x34) = (short)(nv < 1 ? 1 : nv > 30000 ? 30000 : nv); }
            if (stAiUse[i]) {   /* (248) AI に使わせる: 状況の条件(+0x48 / +0x4A の bit 0〜18)が いつも偽(7 / 16 / 17 / 18)だけなら 条件 0 を足す */
                WORD *c0 = (WORD *)(d + 0x48), *c1 = (WORD *)(d + 0x4A);
                (void)c1; if (!(*c0 & ~0x0080)) { *c0 |= 1; stAiCnt[0]++; }
                if (*(short *)(d + 0x44) <= 0) { *(short *)(d + 0x44) = 100; stAiCnt[1]++; }
            }
        }
        {   int q, w = 0, sm = 0;   /* (248) (259) ゲームの元の値と同じ行は書かない(倍率の設定を消さないため) */
            for (q = 0; q < spN; q++) {
                int o = spTab[q].type * ST_SZ + spTab[q].off;
                if (*(short *)(stOrigTab + o) == spTab[q].v) { sm++; continue; }
                *(short *)((BYTE *)tab + o) = spTab[q].v; w++;
            }
            spApplied += w; spSame = sm; }
        VirtualProtect((void *)tab, ST_N * ST_SZ, old, &old);
    }
    memcpy(g_stWritten, (void *)tab, ST_N * ST_SZ);
    g_stPtr = tab;
    g_stApplyCount++;
    mod_log("[秘計] 定義の表(%08lX)の効果時間 ×%.2f・範囲 ×%.2f を書き換えました(%lu 回目)。", tab, cfg.stDuration, cfg.stRange, g_stApplyCount);
}

/* ================================================================
 *  プレイヤーの秘計ゲージ1本の最大値(Launch.exe+D67A94、.data の初期値なしの場所。ゲームが動いている間に値が入る)。
 *  ユーザーが CE で確かめた場所(2026-11-06)。0 以外の値が入っていて、設定の値と違えば設定の値にする(0.5 秒ごと)。
 * ================================================================ */
static DWORD g_gaugeOrig, g_gaugeSetCount;
static int g_lastDiff = -100;
static void log_difficulty(void)
{
    DWORD p;
    int d;
    if (IsBadReadPtr((void *)(g_base + A(0x9C39F4)), 4)) return;
    p = *(volatile DWORD *)(g_base + A(0x9C39F4));
    if (!p || IsBadReadPtr((void *)(p + 0x30), 4)) return;
    d = *(volatile int *)(p + 0x30);
    {
        static int last34 = -999;
        int d2 = IsBadReadPtr((void *)(p + 0x34), 4) ? -1 : *(volatile int *)(p + 0x34);
        if (d != g_lastDiff || d2 != last34) { g_lastDiff = d; last34 = d2; mod_log("[情報] ゲームの難易度 = %d(0〜5)/ 2つ目の値(+0x34)= %d", d, d2); }
    }
}
static void keep_player_gauge(void)
{
    volatile int *p;
    if (cfg.stPlayerGaugeMax <= 0) return;
    p = (volatile int *)(g_base + A(0xD67A94));
    if (IsBadWritePtr((void *)p, 4)) return;
    if (*p != 0 && *p != cfg.stPlayerGaugeMax) {
        if (!g_gaugeOrig) { g_gaugeOrig = (DWORD)*p; mod_log("[秘計] プレイヤーの秘計ゲージ1本の最大値 %d → %d", *p, cfg.stPlayerGaugeMax); }
        *p = cfg.stPlayerGaugeMax;
        g_gaugeSetCount++;
    }
}

/* ================================================================
 *  (134) 武器の適正の攻撃の補正・特典アイテム・定風珠の調べ
 * ================================================================ */
DWORD affCnt[4], affChanged;
/* 適正の値(武将の記録 +0x58 + 武器の分類、25 = ★ / 50 = ★★ / 75 = ★★★ / 100 = 天稟、使うと少しずつ増える)から 攻撃の補正を返す。
   ゲーム本来は 値 ÷ 10(切り捨て)。設定の 4 つの値(×100)を 0・25・50・75・100 の間で直線で結ぶ。
   kind 0 = ptr は参加者の行([9C39E4] + 番号×0x280)、1 = ptr は武将の記録(画面の表示) */
int __cdecl aff_value(DWORD points, DWORD ptr, int kind)
{
    static const int P[5] = {0, 25, 50, 75, 100};
    int V[5], v, q;
    if (kind >= 0 && kind < 4) affCnt[kind]++;
    if (cfg.affPlayerOnly) {
        DWORD pt = rdw(L_9C39E4), p1, row;
        int isPl = 0;
        if (pt) {
            p1 = rdw(pt + 0x110);
            if (p1 < 0x96) {
                row = pt + p1 * 0x280;
                if (kind == 1 ? (ptr == rdw(row + 0xF8)) : (ptr == row)) isPl = 1;
            }
        }
        if (!isPl) return (int)(points / 10);
    }
    V[0] = 0;
    for (q = 0; q < 4; q++) V[q + 1] = cfg.affStar[q];
    if ((int)points >= 100) v = V[4] + ((int)points - 100) * (V[4] - V[3]) / 25;
    else {
        q = (int)points / 25;
        v = V[q] + ((int)points - P[q]) * (V[q + 1] - V[q]) / 25;
    }
    v = v >= 0 ? v / 100 : -((-v + 99) / 100);
    if (v != (int)(points / 10)) affChanged++;
    if (v < -999) v = -999;
    return v;
}

/* 定風珠(装備の種類 0x15)の受身の条件 +6214F0(動きの条件 44 番)を調べる */
DWORD ukCnt, ukPlayer, ukF400, ukF2, ukNo100, ukItemCnt, ukItemHave, ukCombo[8][4];
void __cdecl ukemi_entry(DWORD obj)
{
    DWORD o8 = rdw(obj + 0x8), f = o8 ? rdw(o8 + 0x18) : 0, o40 = rdw(obj + 0x40), sp = o40 ? rdw(o40 + 0x10) : 0;
    DWORD s0 = sp ? rdw(sp) : 0, s1 = sp ? rdw(sp + 4) : 0;
    int k;
    ukCnt++;
    if (!(f & 3)) return;
    ukPlayer++;
    if (s0 & 0x400) ukF400++;
    if (s1 & 2) ukF2++;
    if (!(f & 0x100)) ukNo100++;
    for (k = 0; k < 8; k++) {
        if (ukCombo[k][3] && ukCombo[k][0] == (s0 & 0xFFFF) && ukCombo[k][1] == (s1 & 0xFF) && ukCombo[k][2] == (f & 0xFFFF)) { ukCombo[k][3]++; return; }
        if (!ukCombo[k][3]) { ukCombo[k][0] = s0 & 0xFFFF; ukCombo[k][1] = s1 & 0xFF; ukCombo[k][2] = f & 0xFFFF; ukCombo[k][3] = 1; return; }
    }
}
void __cdecl ukemi_item(DWORD pidx)
{
    DWORD pt = rdw(L_9C39E4);
    int k;
    ukItemCnt++;
    if (!pt || pidx > 1) return;
    for (k = 0; k < 6; k++) if (rdw(pt + pidx * 0x280 + 0x264 + k * 4) == 0x15) { ukItemHave++; break; }
}

/* (136) 動きの条件の評価 +667B80(ecx = 物、引数 = 条件の番号 0〜0x105)。プレイヤーの物だけ、条件ごとに 回数 / 真 を数える。
   空中でやられている(定風珠の関数が見る 状態 +0 & 0x400 かつ +4 & 2)時と、それ以外に分ける */
DWORD cdAll[0x106], cdTrue[0x106], cdAir[0x106], cdAirTrue[0x106], cdAirFrames, ukFixCnt;
DWORD actHist[32][4];
DWORD actAll[48][5];
/* (142) 動作が変わった所の記録: 直前に調べた条件 16 個(番号, 結果)と 変わる前・後の動作の番号。受身(104 など)に変わった所を探す */
static DWORD trRing[16][2], trPos, trLastAct = 0xFFFFFFFF;
DWORD trLog[24][2 + 32], trN;
/* (143) 条件 16 を調べた時の 呼び出し元 と その前の スタック(行のデータを探す) */
static DWORD c16Snap[1 + 32], c16Ret[8][2];
DWORD c16Log[6][2 + 1 + 32], c16N;
DWORD rowLog[8][9], rowN, ukAnyCnt;
static int tgPrevGuard; static DWORD tgLastStart;   /* (146) */
DWORD tgSetCnt, tgClearCnt, tgNoneCnt, tgLastPick[3];   /* (144) 条件 16 を持つ動きの行(最初の 0x20 バイト = 16 bit × 16)と回数 */   /* (139) 条件 8 / 9 / 12 を調べた時の 動作の番号, 回数, 8 真, 9 真, 12 真(空中に関係なく) */   /* (138) 空中で 条件 8 / 12 を調べた時の 動作の番号, 回数, 8 が真, 12 が真 */
static DWORD cdLastAirTick;
static DWORD __inline rd_fast(DWORD a) { return (a >= 0x10000 && a < 0x7FFF0000) ? *(volatile DWORD *)a : 0; }
/* (147) ターゲットの方を向き続ける。ゲームの「ガードを押した時に振り向く」(+637DB8〜、動きが変わった時の向きの関数 vt+0x10C = +637920)と同じやり方:
   角度 = +632840(ECX = 相手の体, ESI = 自分の体 = [[動きの物+8]+0xC])、差 = 角度 − [体の物+0x44](−π〜π)、+0x44 に足して vt+0x80(差)。
   体の物 = [動きの物+0x30] か [動きの物+0x10]。プレイヤーの相手 = [[9C39E4]+番号×0x280+0x11C]、それ以外 = 動く物 +0x90 の相手の +0x7C。 */
extern float __cdecl face_angle_call(DWORD fn, DWORD tgt, DWORD self);
typedef void (__attribute__((thiscall)) *TurnFn)(DWORD self, float d);
DWORD faceCnt[4], faceWhy[4];   /* (274) プレイヤーが向いた理由: ガード / 受身の間 / 受身の後 / 攻撃(FaceTarget=2・3) */
DWORD faceCnt_dummy;   /* プレイヤーが向いた / AI が向いた / 相手が見つからない / 自分が見つからない */
static DWORD faceCacheObj[16], faceCacheIdx[16];
static float wrap_pi(float a)
{
    while (a > 3.14159265f) a -= 6.2831853f;
    while (a < -3.14159265f) a += 6.2831853f;
    return a;
}
/* (208) 一番近い敵の武将(HP あり、3000 以内)。無ければ 0x96 */
static DWORD near_enemy_officer(DWORD units, DWORD self)
{
    typedef BYTE (__stdcall *IsEnemyFn3)(DWORD self, DWORD cand);
    IsEnemyFn3 isEnemy = (IsEnemyFn3)L_76A2C0;
    DWORD base0 = rd_fast(L_9C39E0), i, pick = 0x96;
    float best = 3000.0f * 3000.0f;
    if (!base0 || !isEnemy) return 0x96;
    for (i = 0; i < 150; i++) {
        DWORD c = units + i * 0xE8;
        float dx, dz, d;
        if (c == self || !(*(volatile BYTE *)(c + 0xD0) & 1) || !near_isOfficerC(base0, i)) continue;
        if (!(*(volatile float *)(base0 + 0x75B80 + i * 0x38 + 0x14) > 0.0f)) continue;
        dx = *(volatile float *)(c + 0x34) - *(volatile float *)(self + 0x34);
        dz = *(volatile float *)(c + 0x3C) - *(volatile float *)(self + 0x3C);
        d = dx * dx + dz * dz;
        if (!(d < best) || !isEnemy(self, c)) continue;
        best = d; pick = rd_fast(c + 0x7C);
    }
    return pick;
}
DWORD ukFaceCnt, ukStickCnt;
/* (213) 受身の後も UkemiFaceMs の間 向き続ける(受身の後の空中攻撃がその時の向き・スティックの向きに出るため)。体ごとの 受身の時刻 */
static DWORD ukBody[64], ukT[64];
static void uk_mark(DWORD body, DWORD now) { DWORD h = (body >> 4) & 63; ukBody[h] = body; ukT[h] = now; }
static int uk_recent(DWORD body, DWORD now, int ms) { DWORD h = (body >> 4) & 63; return ukBody[h] == body && now - ukT[h] < (DWORD)ms; }
/* (274) [Target] LockCamera: ゲームのターゲット(1P の行 +0x11C)がいる間、カメラの物の目(+0x14〜+0x1C)を
   見る所(+0x04〜+0x0C、プレイヤーの頭の上)を中心に回して、相手が プレイヤーの向こうに見えるようにする(横の向き)。
   相手が上にいる時は 目を下げて見上げる(縦)。+343770(目と見る所から 向き +0x298 / +0x29C を計算し直す)の入口で書くので、次のフレームも その向きから続く。
   見る所がプレイヤーから遠いカメラ(地図など)は触らない。 */
DWORD lcCnt[4]; float lcLast[4]; static float lcBase; static DWORD lcTgt = 0xFFFFFFFF;
/* (275) +343770 は 32 か所から いろいろな物で呼ばれ、カメラ以外の物も書き換えていた(視点がどこかへ飛ぶ)。
   → 右スティックでカメラを回す関数 +353F60(esi = カメラの制御)の入口で、カメラの物 [制御+4] の目を 注目点 制御+0x88(ゲームが回す中心)のまわりに回す */
DWORD lcDbg[4]; float lcDbgF[4];
void __cdecl cam_lock(DWORD ctl)
{
    DWORD cam;
    DWORD pt, tidx, p1, units, pu, tu, base0, k;
    float Lx, Ly, Lz, Ex, Ey, Ez, px, py, pz, tx, ty, tz, wx, wz, wl, vx, vy, vz, hl, dist, aCur, aDes, bCur, bDes, th, a, b, kk;
    if (!lcOn || ctl < 0x10000 || IsBadReadPtr((void *)ctl, 0x98)) return;
    cam = *(volatile DWORD *)(ctl + 4);
    if (cam < 0x10000 || IsBadWritePtr((void *)cam, 0x20)) return;
    pt = rd_fast(g_base + A(0x9C39E4));
    if (!pt) return;
    tidx = rd_fast(pt + 0x11C); p1 = rd_fast(pt + 0x110);
    if (tidx >= 0x96 || p1 >= 150) { if (lcTgt != 0xFFFFFFFF) lcCnt[3]++; lcTgt = 0xFFFFFFFF; return; }
    if (plMusouT && GetTickCount() - plMusouT < 4000) return;   /* 無双の間は ゲームのカメラのまま */
    units = rd_fast(g_base + A(0x9C39C8));
    base0 = rd_fast(L_9C39E0);
    if (!units || !base0) return;
    units += 0x237F8;
    pu = units + p1 * 0xE8;
    tu = units + tidx * 0xE8;
    if (rd_fast(tu + 0x7C) != tidx) {
        for (k = 0; k < 150; k++) if (rd_fast(units + k * 0xE8 + 0x7C) == tidx) break;
        if (k >= 150) return;
        tu = units + k * 0xE8;
    }
    if (!(*(volatile BYTE *)(tu + 0xD0) & 1) || !(*(volatile float *)(base0 + 0x75B80 + ((tu - units) / 0xE8) * 0x38 + 0x14) > 0.0f)) { if (lcTgt != 0xFFFFFFFF) lcCnt[3]++; lcTgt = 0xFFFFFFFF; return; }
    Lx = *(volatile float *)(ctl + 0x88); Ly = *(volatile float *)(ctl + 0x8C); Lz = *(volatile float *)(ctl + 0x90);   /* 注目点 */
    Ex = *(volatile float *)(cam + 0x14); Ey = *(volatile float *)(cam + 0x18); Ez = *(volatile float *)(cam + 0x1C);
    px = *(volatile float *)(pu + 0x34); py = *(volatile float *)(pu + 0x38); pz = *(volatile float *)(pu + 0x3C);
    tx = *(volatile float *)(tu + 0x34); ty = *(volatile float *)(tu + 0x38); tz = *(volatile float *)(tu + 0x3C);
    if (!(Lx == Lx && Ex == Ex && tx == tx && px == px)) return;
    if ((Lx - px) * (Lx - px) + (Lz - pz) * (Lz - pz) > 800.0f * 800.0f) { lcCnt[2]++; return; }
    vx = Ex - Lx; vy = Ey - Ly; vz = Ez - Lz;
    hl = sqrtf(vx * vx + vz * vz); dist = sqrtf(hl * hl + vy * vy);
    lcDbgF[0] = dist; lcDbgF[1] = sqrtf((Lx - px) * (Lx - px) + (Lz - pz) * (Lz - pz)); lcDbgF[2] = sqrtf((tx - px) * (tx - px) + (tz - pz) * (tz - pz)); lcDbgF[3] = Ly - py;
    if (dist < 50.0f || dist > 5000.0f) { lcDbg[0]++; return; }
    aCur = atan2f(vx, vz); bCur = atan2f(vy, hl);
    if (lcTgt != tidx) { lcTgt = tidx; lcBase = bCur; }   /* 付けた時の縦の角度を 普段の角度にする */
    wx = Lx - tx; wz = Lz - tz; wl = sqrtf(wx * wx + wz * wz);
    th = atan2f(ty + (Ly - py) - Ly, wl + hl);   /* 相手(の頭の高さ)の見上げる角度 */
    bDes = lcBase - th * (float)lcUp;
    if (bDes < -0.45f) bDes = -0.45f;
    if (bDes > 1.2f) bDes = 1.2f;
    kk = (float)lcSpeed;
    if (wl >= (float)lcMin) { aDes = atan2f(wx, wz); a = aCur + wrap_pi(aDes - aCur) * kk; }
    else { a = aCur; lcCnt[1]++; }
    b = bCur + (bDes - bCur) * kk;
    lcLast[0] = aCur; lcLast[1] = a; lcLast[2] = bCur; lcLast[3] = b;
    *(volatile float *)(cam + 0x14) = Lx + dist * cosf(b) * sinf(a);
    *(volatile float *)(cam + 0x18) = Ly + dist * sinf(b);
    *(volatile float *)(cam + 0x1C) = Lz + dist * cosf(b) * cosf(a);
    lcCnt[0]++;
}

/* (279) LockCamera を 右スティックの入力に足す形に。(275) は目を毎フレーム書き換えたので ゲームの追従と取り合い、横を向くとカクついた。
   +353F60(esi = カメラの制御)の中の +353FBA call +342E30(横の入力 = 右スティック X × 感度 0.035 rad/フレーム)と
   +353FD7 call +342D70(縦の入力)の戻り値に、相手の方へ向く分を足す → ゲーム自身がスティックと同じように回す(当たり・なめらかさはゲームのまま)。
   向き(+ が どちらへ回るか)は分からないので、足した分と 次のフレームの角度の変わり方を比べて 10 回で決める。
   LockCamera = 1 横と縦 / 2 縦だけ(相手が上に飛んだら見上げる)。右スティックを倒している間は足さない */
DWORD lcIn[6], lcAg[2][2], lcAirCnt[3]; float lcSgn[2] = {0, 0}; static float lcGy; static DWORD lcGyT, lcAirT, lcGyTgt; static float lcCorr[2], lcPrevD[2], lcPrevA[2]; static int lcLearn[2]; static float lcPitchD; static DWORD lcFrameT;
static int rg_isAtk(DWORD tb, DWORD now);
float __cdecl lc_in(int axis, float stick, DWORD ctl)
{
    DWORD cam, pt, tidx, p1, units, pu, tu, base0, k;
    float Lx, Ly, Lz, Ex, Ey, Ez, py, tx, ty, tz, wx, wz, wl, vx, vy, vz, hl, dist, aCur, bCur, bDes, th, dY = 0, dP = 0, m = 0.035f, cur[2];
    int i;
    if (!lcOn || ctl < 0x10000 || IsBadReadPtr((void *)ctl, 0x98)) return 0;
    if (axis == 1) { float r = lcPitchD; lcPitchD = 0; return (stick > 0.002f || stick < -0.002f) ? 0 : r; }
    if (stick > 0.002f || stick < -0.002f) { lcIn[1]++; lcPrevD[0] = lcPrevD[1] = 0; return 0; }   /* 自分で回している */
    cam = *(volatile DWORD *)(ctl + 4);
    if (cam < 0x10000 || IsBadReadPtr((void *)cam, 0x20)) return 0;
    pt = rd_fast(g_base + A(0x9C39E4));
    if (!pt) return 0;
    tidx = rd_fast(pt + 0x11C); p1 = rd_fast(pt + 0x110);
    if (tidx >= 0x96 || p1 >= 150) { lcTgt = 0xFFFFFFFF; lcPrevD[0] = lcPrevD[1] = 0; return 0; }
    if (plMusouT && GetTickCount() - plMusouT < 4000) { lcPrevD[0] = lcPrevD[1] = 0; return 0; }
    units = rd_fast(g_base + A(0x9C39C8)); base0 = rd_fast(L_9C39E0);
    if (!units || !base0) return 0;
    units += 0x237F8;
    pu = units + p1 * 0xE8; tu = units + tidx * 0xE8;
    if (rd_fast(tu + 0x7C) != tidx) {
        for (k = 0; k < 150; k++) if (rd_fast(units + k * 0xE8 + 0x7C) == tidx) break;
        if (k >= 150) return 0;
        tu = units + k * 0xE8;
    }
    if (!(*(volatile BYTE *)(tu + 0xD0) & 1) || !(*(volatile float *)(base0 + 0x75B80 + ((tu - units) / 0xE8) * 0x38 + 0x14) > 0.0f)) { lcTgt = 0xFFFFFFFF; return 0; }
    Lx = *(volatile float *)(ctl + 0x88); Ly = *(volatile float *)(ctl + 0x8C); Lz = *(volatile float *)(ctl + 0x90);
    Ex = *(volatile float *)(cam + 0x14); Ey = *(volatile float *)(cam + 0x18); Ez = *(volatile float *)(cam + 0x1C);
    py = *(volatile float *)(pu + 0x38);
    tx = *(volatile float *)(tu + 0x34); ty = *(volatile float *)(tu + 0x38); tz = *(volatile float *)(tu + 0x3C);
    if (!(Lx == Lx && Ex == Ex && tx == tx)) return 0;
    vx = Ex - Lx; vy = Ey - Ly; vz = Ez - Lz;
    hl = sqrtf(vx * vx + vz * vz); dist = sqrtf(hl * hl + vy * vy);
    if (dist < 50.0f || dist > 5000.0f) { lcDbg[0]++; return 0; }
    aCur = atan2f(vx, vz); bCur = atan2f(vy, hl);
    cur[0] = aCur; cur[1] = bCur;
    if (lcTgt != tidx) { lcTgt = tidx; lcBase = bCur; lcPrevD[0] = lcPrevD[1] = 0; }
    if (lcOn == 3) {   /* (280) ガードの間だけ・縦だけ。ガードを押した時の縦の角度を 普段の角度にする */
        static int wasG;
        int g = plGuardT && GetTickCount() - plGuardT < 150;
        if (!g) { wasG = 0; lcPrevD[0] = lcPrevD[1] = 0; lcIn[2]++; return 0; }
        if (!wasG) { wasG = 1; lcBase = bCur; }
    }
    /* 向きを学ぶ: 前のフレームに足した分 d と 角度の変わり方 */
    for (i = 0; i < 2; i++) {
        /* (285) 10 回の積で決めると、縦の端(ゲームの止め)で動かない時に 0 → + と決まって逆向き(下を向く)になった。
           動いた時だけ 向きが合った / 逆 を数え、12 回以上で 75 % 以上そろったら決める。決まっても 逆が続けば決め直す */
        if (lcPrevD[i] != 0) {
            float ch = wrap_pi(cur[i] - lcPrevA[i]), pr = ch * lcPrevD[i];
            if (ch > 0.0003f || ch < -0.0003f) {
                if (pr > 0) lcAg[i][0]++; else lcAg[i][1]++;
                lcLearn[i] = (int)(lcAg[i][0] + lcAg[i][1]);
                if (lcLearn[i] >= 12) {
                    if (lcAg[i][0] * 4 >= (DWORD)lcLearn[i] * 3) lcSgn[i] = 1.0f;
                    else if (lcAg[i][1] * 4 >= (DWORD)lcLearn[i] * 3) lcSgn[i] = -1.0f;
                    if (lcLearn[i] >= 40) { lcAg[i][0] = lcAg[i][0] * 3 / 4; lcAg[i][1] = lcAg[i][1] * 3 / 4; }   /* 古い分を減らす */
                }
            }
        }
    }
    wx = Lx - tx; wz = Lz - tz; wl = sqrtf(wx * wx + wz * wz);
    th = atan2f(ty + (Ly - py) - Ly, wl + hl);
    bDes = lcBase - th * (float)lcUp;
    if (lcOn == 3) {   /* (285) 「打ち上げられた」= 相手の足もと(低い所を覚えて ゆっくり上げる)より LockCameraAirHeight 以上 高い状態が 0.25 秒続き、
                          攻撃の動き(ジャンプ攻撃など)ではなく、1500 以内。段差の上の相手やジャンプ攻撃で 見上げていたため */
        DWORD now = GetTickCount(), tb = rd_fast(rd_fast(g_base + A(0x9C3A28)) + 0xDC + tidx * 4);
        int atk = tb && rg_isAtk(tb, now);
        if (lcGyTgt != tidx || ty < lcGy) { lcGyTgt = tidx; lcGy = ty; }
        else { float dt = (float)(now - lcGyT) * 0.001f; if (dt > 0.1f) dt = 0.1f; lcGy += 150.0f * dt; if (lcGy > ty) lcGy = ty; }   /* 1 秒に 150 ずつ 足もとを上げる */
        lcGyT = now;
        if (ty - lcGy > (float)lcAirH && !atk && wl < 1500.0f) { if (!lcAirT) lcAirT = now; }
        else { lcAirT = 0; if (atk) lcAirCnt[2]++; }
        if (!(lcAirT && now - lcAirT >= 250)) bDes = lcBase;   /* 打ち上げられていない時は ガードを押した時の角度へ戻す */
        else lcAirCnt[0]++;
    }
    if (bDes < -0.45f) bDes = -0.45f;
    if (bDes > 1.2f) bDes = 1.2f;
    if (lcOn == 1 && wl >= (float)lcMin) {   /* 目は相手の反対側へ: 目の角度 → atan2(wx, wz) */
        float e = wrap_pi(atan2f(wx, wz) - aCur);
        dY = e * (float)lcSpeed;
    }
    dP = (bDes - bCur) * (float)lcSpeed;
    if (dY > m) dY = m; if (dY < -m) dY = -m;
    if (dP > m) dP = m; if (dP < -m) dP = -m;
    /* まだ向きが分からない時は小さく足して学ぶ。分かったら その向きに */
    dY = lcSgn[0] != 0 ? dY * lcSgn[0] : (dY > 0.003f ? 0.01f : dY < -0.003f ? -0.01f : 0);   /* (285) ずれが小さい時は 試しに回さない */
    dP = lcSgn[1] != 0 ? dP * lcSgn[1] : (dP > 0.003f ? 0.01f : dP < -0.003f ? -0.01f : 0);
    lcPrevD[0] = dY; lcPrevD[1] = dP; lcPrevA[0] = aCur; lcPrevA[1] = bCur;
    lcPitchD = dP;
    lcLast[0] = aCur; lcLast[1] = dY; lcLast[2] = bCur; lcLast[3] = dP;
    lcDbgF[0] = dist; lcDbgF[1] = wl; lcDbgF[2] = th; lcDbgF[3] = bDes;
    lcCnt[0]++;
    return dY;
}
/* (274) [Debug] MarriageProbe=1: 配偶者を決める +3A53C0(eax = 武将)を通ったら、呼び出し元(スタックのコードの番地)と esi(イベントの物)を残す */
typedef struct { DWORD id, esi; long ev; char stk[160]; } MpEnt;
MpEnt mpLog[8]; DWORD mpN;
/* (304) [Conquest] FamilyExtra=1: 配偶者 1 人・義兄弟 2 人の枠が埋まった後も 告白・義兄弟願を出せるようにし、
   あふれた人を「追加の家族」として DW8E_Family.txt に覚える(プレイヤーの武将の番号ごと)。
   追加の家族は「義兄弟か」+3A4BD0 で 家族と答える(配偶者か・家族かの判定・告白 / 義兄弟願の相手から外す などに効く)。
   ゲームの枠(プレイヤーの情報 +0x229A / +0x229C / +0x229E)は そのまま */
#define FAM_MAX 64
static struct { WORD player, id; BYTE kind; } famTab[FAM_MAX]; static int famN, famLoaded; static DWORD famAdd[2];
/* (307) 追加の家族は セーブデータごと。ゲームがセーブを書いた時(+803950)に その書いたファイルの中身の印(FNV-1a)で
   DW8E_Family\<印>.txt に書き、セーブを読んだ時(+801E40)に 読んだファイルの印の物を読む(無ければ 空)。
   プレイヤーの情報を作り直す +58EC10(新しく始める時など)では 空にする(読んだ直後 60 秒は消さない)。
   (304)〜(306) の DW8E_Family.txt は 最初に読んだセーブのプレイヤーの分だけ取り込み、DW8E_Family_old.txt に名前を変える */
static DWORD famLoadTick; static int fam_player(void);
static void fam_dir(char *p, int n) { snprintf(p, n, "%s\\DW8E_Family", g_dir); }
static int fam_readFile(const char *path, int onlyPl)
{
    char line[128]; FILE *f; int n = 0;
    if (!(f = fopen(path, "rb"))) return -1;
    while (fgets(line, sizeof(line), f) && famN < FAM_MAX) {
        unsigned a, b; char k[16];
        if (line[0] == '#' || sscanf(line, "%u %15s %u", &a, k, &b) != 3 || a > 0x836 || b > 0x836) continue;
        if (onlyPl >= 0 && (int)a != onlyPl) continue;
        famTab[famN].player = (WORD)a; famTab[famN].id = (WORD)b; famTab[famN].kind = (BYTE)(k[0] == 's' && k[1] == 'p' ? 1 : 0); famN++; n++;
    }
    fclose(f);
    return n;
}
static void fam_writeFile(const char *path)
{
    FILE *f; int i;
    if (!(f = fopen(path, "wb"))) return;
    fprintf(f, "# DW8E 追加の家族(mod が覚える)。プレイヤーの武将の番号 / sworn = 義兄弟・spouse = 配偶者 / 相手の武将の番号。消すとその人は家族でなくなります\r\n");
    for (i = 0; i < famN; i++) fprintf(f, "%u %s %u\r\n", famTab[i].player, famTab[i].kind ? "spouse" : "sworn", famTab[i].id);
    fclose(f);
}
static void fam_load(void) { famLoaded = 1; }
static void fam_save(void)   /* 今の(まだセーブしていない)家族を見るための写し */
{
    char path[MAX_PATH];
    fam_dir(path, sizeof(path)); CreateDirectoryA(path, NULL);
    snprintf(path, sizeof(path), "%s\\DW8E_Family\\_current.txt", g_dir);
    fam_writeFile(path);
}
static int fam_fileHash(const char *path, DWORD *out)
{
    static BYTE buf[65536]; FILE *f; size_t n; DWORD h = 2166136261u, len = 0;
    if (!(f = fopen(path, "rb"))) return 0;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) { size_t i; for (i = 0; i < n; i++) { h ^= buf[i]; h *= 16777619u; } len += (DWORD)n; }
    fclose(f);
    *out = h ^ len;
    return len > 0x1000;
}
static int fam_isConqSave(const char *path)
{
    const char *b = strrchr(path, '\\'); b = b ? b + 1 : path;
    return _strnicmp(b, "EmpireSave", 10) == 0 || _strnicmp(b, "QuickSave", 9) == 0;
}
extern DWORD __cdecl sv_path(DWORD fn, DWORD req);
static DWORD famSvN[2];
void __cdecl sv_done(DWORD req, DWORD res, DWORD isSave)
{
    char path[MAX_PATH], side[MAX_PATH]; const char *sp; DWORD h; int n;
    if (!famOn || res != 0 || req < 0x10000 || IsBadReadPtr((void *)req, 0x40)) return;
    sp = (const char *)sv_path(g_base + A(0x800040), req);
    if (!sp || IsBadReadPtr(sp, 4)) return;
    snprintf(path, sizeof(path), "%s", sp);
    if (!fam_isConqSave(path) || !fam_fileHash(path, &h)) return;
    fam_dir(side, sizeof(side)); CreateDirectoryA(side, NULL);
    snprintf(side, sizeof(side), "%s\\DW8E_Family\\%08lX.txt", g_dir, h);
    famLoaded = 1; famSvN[isSave ? 1 : 0]++;
    if (isSave) {
        if (famN) fam_writeFile(side); else DeleteFileA(side);
        mod_log("[追加の家族] (307) セーブ %s(印 %08lX)に %d 人を覚えました", strrchr(path, '\\') ? strrchr(path, '\\') + 1 : path, h, famN);
        return;
    }
    famN = 0; famLoadTick = GetTickCount();
    n = fam_readFile(side, -1);
    if (n < 0) {   /* (304)〜(306) の一つのファイルを 1 回だけ取り込む */
        char old[MAX_PATH], bak[MAX_PATH]; int pl = fam_player();
        snprintf(old, sizeof(old), "%s\\DW8E_Family.txt", g_dir);
        if (pl >= 0 && GetFileAttributesA(old) != INVALID_FILE_ATTRIBUTES) {
            n = fam_readFile(old, pl);
            snprintf(bak, sizeof(bak), "%s\\DW8E_Family_old.txt", g_dir);
            MoveFileExA(old, bak, MOVEFILE_REPLACE_EXISTING);
            mod_log("[追加の家族] (307) 前の DW8E_Family.txt から プレイヤー %d の %d 人を このセーブに取り込みました(元は DW8E_Family_old.txt)", pl, n);
        }
    }
    fam_save();
    mod_log("[追加の家族] (307) セーブ %s(印 %08lX)を読みました: 追加の家族 %d 人", strrchr(path, '\\') ? strrchr(path, '\\') + 1 : path, h, famN);
}
void __cdecl fam_reset(void)
{
    if (!famOn) return;
    if (famLoadTick && GetTickCount() - famLoadTick < 60000) return;
    if (famN) mod_log("[追加の家族] (307) プレイヤーの情報を作り直したので 追加の家族(%d 人)を空にしました", famN);
    famN = 0; famLoaded = 1;
    fam_save();
}
static int fam_player(void) { DWORD pi = rdw(g_base + A(0x9DAE84)); return pi ? *(volatile short *)(pi + 0x2298) : -1; }
static int fam_has(int pl, DWORD id) { int i; for (i = 0; i < famN; i++) if (famTab[i].player == pl && famTab[i].id == id) return 1; return 0; }
/* (309) 今のプレイヤーの家族の数(kind 1 = 配偶者 / 0 = 義兄弟、枠 + 追加)と 上限 FamilySpouseMax / FamilySwornMax(-1 = 無し) */
static int fam_count(int kind)
{
    DWORD pi = rdw(g_base + A(0x9DAE84)); int pl, n = 0, i;
    if (!pi) return 0;
    pl = *(volatile short *)(pi + 0x2298);
    if (kind) { short sp = *(volatile short *)(pi + 0x229A); if (sp >= 0 && sp <= 0x836) n++; }
    else for (i = 0; i < 2; i++) { short w = *(volatile short *)(pi + 0x229C + i * 2); if (w >= 0 && w <= 0x836) n++; }
    if (!famLoaded) fam_load();
    for (i = 0; i < famN; i++) if (famTab[i].player == pl && (famTab[i].kind ? 1 : 0) == kind) n++;
    return n;
}
int __cdecl fam_canMore(int kind)
{
    int r = famMax[kind] < 0 || fam_count(kind) < famMax[kind];
    return r;
}
static int fam_kindOf(DWORD id)   /* 2 = 枠の配偶者 / 3 = 枠の義兄弟 / 1 = 追加の配偶者 / 0 = 追加の義兄弟 / -1 = 家族でない */
{
    DWORD pi = rdw(g_base + A(0x9DAE84)); int pl, i;
    if (!pi || id > 0x836) return -1;
    if (*(volatile short *)(pi + 0x229A) == (short)id) return 2;
    if (*(volatile short *)(pi + 0x229C) == (short)id || *(volatile short *)(pi + 0x229E) == (short)id) return 3;
    pl = *(volatile short *)(pi + 0x2298);
    for (i = 0; i < famN; i++) if (famTab[i].player == pl && famTab[i].id == id) return famTab[i].kind ? 1 : 0;
    return -1;
}
static int fam_addOne(DWORD id, int kind)
{
    int pl = fam_player();
    if (!famLoaded) fam_load();
    if (pl < 0 || pl > 0x836 || id > 0x836 || (DWORD)pl == id) return 0;
    if (!fam_has(pl, id)) {
        if (famN >= FAM_MAX) return 0;
        if (famMax[kind] >= 0 && fam_count(kind) >= famMax[kind]) {   /* (309) 上限 */
            mod_log("[追加の家族] (309) %s の上限 %d 人なので 武将 %lu は加えません", kind ? "配偶者" : "義兄弟", famMax[kind], id);
            return kind ? 1 : 0;   /* 配偶者は 1 で戻る(ゲームが今の配偶者を書き換えないように) */
        }
        famTab[famN].player = (WORD)pl; famTab[famN].id = (WORD)id; famTab[famN].kind = (BYTE)kind; famN++;
        fam_save(); famAdd[kind]++;
        mod_log("[追加の家族] (304) 武将 %d の%s に 武将 %lu を加えました(枠が埋まっていたので mod が覚えます)", pl, kind ? "配偶者" : "義兄弟", id);
    }
    return 1;
}
int __cdecl fam_sworn(DWORD id) { return famOn ? fam_addOne(id, 0) : 0; }
int __cdecl fam_spouse(DWORD id)
{
    DWORD pi; int sp;
    if (!famOn || id > 0x836 || !(pi = rdw(g_base + A(0x9DAE84)))) return 0;
    sp = *(volatile short *)(pi + 0x229A);
    if (sp < 0 || sp > 0x836 || (DWORD)sp == id) return 0;   /* 空いている・同じ人 = ゲームのまま */
    return fam_addOne(id, 1);
}
/* (305) イベントの調べ: 場面を作る +4ED0A0(esi = イベントの番号)と 後の処理 +4B2E70([esp+4] = 場面)を残す。
   最初の 1 回は イベントの表 [9DB38C](100 個 × 0xDC)を DW8E_Events.txt に書く */
static int evDumped; static DWORD evNewN, evActN, swCmdN;
static void ev_dump(DWORD tb)
{
    char path[MAX_PATH]; FILE *f; DWORD i, k;
    snprintf(path, sizeof(path), "%s\\DW8E_Events.txt", g_dir);
    if (!(f = fopen(path, "wb"))) return;
    fprintf(f, "# (305) イベントの表 [9DB38C] 100 個 x 0xDC バイト。行の頭 = 番号\r\n");
    for (i = 0; i < 100; i++) {
        const BYTE *e = (const BYTE *)(tb + i * 0xDC);
        fprintf(f, "%3lu:", i);
        for (k = 0; k < 0xDC; k++) fprintf(f, "%s%02X", (k & 15) ? " " : "  ", e[k]);
        fprintf(f, "\r\n");
    }
    fclose(f);
}
void __cdecl ev_new(DWORD idx)
{
    DWORD tb; const BYTE *e;
    if (!famOn) return;
    tb = rdw(g_base + A(0x9DB38C));
    if (!tb || idx > 0x63 || IsBadReadPtr((void *)tb, 100 * 0xDC)) return;
    if (!evDumped) { evDumped = 1; ev_dump(tb); }
    e = (const BYTE *)(tb + idx * 0xDC); evNewN++;
    mod_log("[イベントの調べ] (305) 場面を作る: イベント %lu(+01=%d +19=%d +1C=%ld +6E=%d +6F=%d +70=%d +71=%d)", idx, (signed char)e[1], (signed char)e[0x19], *(const long *)(e + 0x1C), (signed char)e[0x6E], (signed char)e[0x6F], (signed char)e[0x70], (signed char)e[0x71]);
}
void __cdecl ev_act(DWORD sc)
{
    DWORD tb, idx; const BYTE *e;
    if (!famOn || sc < 0x10000 || IsBadReadPtr((void *)(sc + 0x744), 4)) return;
    idx = *(volatile DWORD *)(sc + 0x744); tb = rdw(g_base + A(0x9DB38C));
    if (!tb || idx > 0x63) return;
    e = (const BYTE *)(tb + idx * 0xDC); evActN++;
    mod_log("[イベントの調べ] (305) 後の処理: イベント %lu の +6E=%d(11 = 義兄弟になる)", idx, (signed char)e[0x6E]);
}
int __cdecl fam_swCmd(DWORD id) { swCmdN++; return fam_sworn(id); }
/* (306) 勢力に入れる +406EC0(eax = 武将、[esp+4] = 勢力 0〜0x27、[esp+8] = 身分 -1)の後で呼ばれる。
   下野・転籍・勇退・裏切り・謀反などで ゲームは枠の家族(配偶者・義兄弟 2 人)だけを プレイヤーと同じ勢力へ動かすので、
   枠の家族かプレイヤーが動いた時、プレイヤーと同じ勢力になったら 追加の家族も同じ勢力へ入れる */
static long famPend = -1; static DWORD famMoved, famMoveSeen;
static int fam_force(DWORD id)
{
    DWORD recs = rdw(g_base + A(0x9C3B8C));
    if (!recs || id > 0x836) return -1;
    return *(volatile signed char *)(recs + id * 0xD4 + 0x66);
}
void __cdecl fam_moved(DWORD id, DWORD force, DWORD caller)
{
    DWORD pi; int pl, sp, s0, s1, isSlot, i;
    if (!famOn || force > 0x27 || !(pi = rdw(g_base + A(0x9DAE84)))) return;
    pl = *(volatile short *)(pi + 0x2298); sp = *(volatile short *)(pi + 0x229A);
    s0 = *(volatile short *)(pi + 0x229C); s1 = *(volatile short *)(pi + 0x229E);
    if (pl < 0 || pl > 0x836) return;
    isSlot = ((int)id == sp || (int)id == s0 || (int)id == s1);
    if (!isSlot && (int)id != pl) return;
    if (!famLoaded) fam_load();
    famMoveSeen++;
    mod_log("[追加の家族] (306) %s 武将 %lu が 勢力 %lu へ(呼び出し元 +%lX、プレイヤーの勢力 %d)", isSlot ? "枠の家族" : "プレイヤー", id, force, caller - g_base, fam_force(pl));
    if (fam_force(pl) != (int)force) { if (isSlot) famPend = (long)force; return; }   /* プレイヤーがまだ動いていない: プレイヤーが同じ勢力へ動いた時に連れて行く */
    if (!isSlot && famPend != (long)force) return;
    famPend = -1;
    for (i = 0; i < famN; i++) {
        DWORD e = famTab[i].id; int ok;
        if (famTab[i].player != pl || (int)e == pl || e > 0x836 || fam_force(e) == (int)force) continue;
        ok = call_ecx1(g_base + A(0x3A5AB0), e, 0) & 0xFF;   /* ゲームが枠の家族に使う「連れて行けるか」 */
        if (!ok) { mod_log("[追加の家族] (306) 武将 %lu は連れて行けない状態(+3A5AB0 が偽)", e); continue; }
        fam_join(e, force); famMoved++;
        mod_log("[追加の家族] (306) 武将 %lu を 勢力 %lu へ連れて行きました(今の勢力 %d)", e, force, fam_force(e));
    }
}
/* (308) [Conquest] FamilyMark: 争覇の間(場面 [A1F580]+0x2C = 3)、名前を返す +5AE010(cdecl 名前の番号)の結果に
   家族(枠の配偶者・義兄弟と追加の家族)なら 印を前に付ける。配偶者 = FamilyMarkSpouse(既定 ★)、義兄弟 = FamilyMarkSworn(既定 ◆)。
   名前の番号 = 武将の記録 +0x74 → [9C3B58]+0x108A+×2。0.5 秒ごとに作り直す */
static int markOn; static char markStr[2][16];
static struct { WORD nid; BYTE kind; } markTab[80]; static int markN; static DWORD markTick, markHit;
static struct { WORD nid; char s[64]; const char *src; } markBuf[48]; static int markBufN;
static DWORD markCaller[24], markCallerN[24]; static int markCallerK;
static void fam_markConfig(void)
{
    static const char *def[2] = {"\xE2\x98\x85", "\xE2\x97\x86"};   /* ★ ◆(UTF-8) */
    char tmp[64]; WCHAR w[16]; int k, cp = mod_lang() == 0 ? 932 : mod_lang() == 2 ? 950 : 1252;
    markOn = famOn && GetPrivateProfileIntA("Conquest", "FamilyMark", 1, g_ini) != 0;
    for (k = 0; k < 2; k++) {
        GetPrivateProfileStringA("Conquest", k ? "FamilyMarkSworn" : "FamilyMarkSpouse", def[k], tmp, sizeof(tmp), g_ini);
        markStr[k][0] = 0;
        if (MultiByteToWideChar(CP_UTF8, 0, tmp, -1, w, 16) > 0) WideCharToMultiByte(cp, 0, w, -1, markStr[k], sizeof(markStr[k]) - 1, NULL, NULL);
    }
    if (markOn) mod_log("[家族の印] (308) 争覇の間 家族の名前に印を付けます(FamilyMarkSpouse / FamilyMarkSworn、%d・%d バイト)", (int)strlen(markStr[0]), (int)strlen(markStr[1]));
}
static int fam_nameIdOf(DWORD id)
{
    DWORD recs = rdw(g_base + A(0x9C3B8C)), map = rdw(g_base + A(0x9C3B58)), t; int nid;
    if (!recs || !map || id > 0x836) return -1;
    t = *(volatile DWORD *)(recs + id * 0xD4 + 0x74);
    if (t > 0x836) return -1;
    nid = *(volatile short *)(map + 0x108A + t * 2);
    return (nid < 0 || nid > 0x8DD) ? -1 : nid;
}
static void fam_markBuild(void)
{
    DWORD pi = rdw(g_base + A(0x9DAE84)); int pl, i, k, n;
    markN = 0;
    if (!pi) return;
    pl = *(volatile short *)(pi + 0x2298);
    for (k = 0; k < 3; k++) {
        int id = *(volatile short *)(pi + 0x229A + k * 2);
        if (id >= 0 && (n = fam_nameIdOf(id)) >= 0 && markN < 80) { markTab[markN].nid = (WORD)n; markTab[markN].kind = (BYTE)(k ? 1 : 0); markN++; }
    }
    for (i = 0; i < famN; i++)
        if (famTab[i].player == pl && (n = fam_nameIdOf(famTab[i].id)) >= 0 && markN < 80) { markTab[markN].nid = (WORD)n; markTab[markN].kind = (BYTE)(famTab[i].kind ? 0 : 1); markN++; }
}
const char * __cdecl fam_name(DWORD nid, const char *s, DWORD caller)
{
    int i, kind = -1;
    if (!markOn || !s || nid > 0x8DD || rdw(g_base + A(0xA1F580) + 0x2C) != 3) return s;
    if (GetTickCount() - markTick > 500) { markTick = GetTickCount(); fam_markBuild(); }
    for (i = 0; i < markN; i++) if (markTab[i].nid == nid) { kind = markTab[i].kind; break; }
    if (kind < 0 || !markStr[kind][0]) return s;
    markHit++;
    for (i = 0; i < markCallerK; i++) if (markCaller[i] == caller) { markCallerN[i]++; break; }
    if (i == markCallerK && markCallerK < 24) { markCaller[markCallerK] = caller; markCallerN[markCallerK++] = 1; }
    for (i = 0; i < markBufN; i++) if (markBuf[i].nid == nid && markBuf[i].src == s && markBuf[i].s[0]) break;
    if (i == markBufN) {
        if (markBufN < 48) i = markBufN++; else i = (int)(nid % 48);
        markBuf[i].nid = (WORD)nid; markBuf[i].src = s;
        snprintf(markBuf[i].s, sizeof(markBuf[i].s), "%s%s", markStr[kind], s);
    }
    return markBuf[i].s;
}
static void fam_status(FILE *f)
{
    if (!famOn) return;
    if (markOn) { int i; fprintf(f, "[家族の印] (308) 印を付けた回数 %lu / 呼び出し元:", markHit); for (i = 0; i < markCallerK; i++) fprintf(f, " +%lX×%lu", markCaller[i] - g_base, markCallerN[i]); fprintf(f, "\r\n"); }
    fprintf(f, "[追加の家族] (306) 覚えている %d 人 / この起動で加えた 義兄弟 %lu・配偶者 %lu / 義兄弟願の枠いっぱい %lu 回 / イベントの場面 %lu・後の処理 %lu / 家族の移動 %lu 回・連れて行った %lu 人 / セーブを読んだ %lu・書いた %lu\r\n", famN, famAdd[0], famAdd[1], swCmdN, evNewN, evActN, famMoveSeen, famMoved, famSvN[0], famSvN[1]);
}
int __cdecl fam_is(DWORD id)
{
    int pl;
    if (!famOn) return 0;
    if (!famLoaded) fam_load();
    pl = fam_player();
    return pl >= 0 && id <= 0x836 && fam_has(pl, id);
}
void __cdecl mp_log(DWORD id, DWORD esi, DWORD sp)
{
    MpEnt *e = &mpLog[mpN & 7];
    DWORD i, n = 0, lo = g_base + 0x1000, hi = g_base + 0x8F0000;
    int o = 0;
    e->id = id; e->esi = esi; e->ev = (esi >= 0x10000 && !IsBadReadPtr((void *)(esi + 0x744), 4)) ? *(volatile long *)(esi + 0x744) : -1;
    e->stk[0] = 0;
    if (!IsBadReadPtr((void *)sp, 0x100)) for (i = 0; i < 64 && n < 8; i++) {
        DWORD v = ((DWORD *)sp)[i];
        if (v >= lo && v < hi) { o += snprintf(e->stk + o, sizeof(e->stk) - o, "+%lX ", v - g_base); n++; if (o >= (int)sizeof(e->stk) - 12) break; }
    }
    mod_log("[結婚の調べ] 配偶者を決めた: 武将 %lu、esi %08lX(+744 = %ld)、呼び出し元 %s", id, esi, e->ev, e->stk);
    mpN++;
}
static DWORD faceFb;   /* (386) 相手が居ない時に 近くの敵の武将を向いた回数 */
DWORD fsReq[150], fsCnt;   /* (388) 1 回だけ向ける頼み */
/* (388) 受身の行を足す: 受身の行(条件 16・15・6、行き先 104)を 1 つ写しておき、足す動作の 今の動作の物 [物+0x40] の 行の並び(+0x38 表、+0x3C 始め、+0x3E 数)を
   先頭に写しの行を足した 新しい表に差し替える(同じ並びは 作った表を使い回す)。写しの行は mod の物なので 定風珠が無い時・時間前は 条件 16 を偽にする */
static DWORD ukAddPatch, ukAddUse, ukAddBlk;
static BYTE *ukRowCopy; static int ukRowHave;
static struct { DWORD arr, st, n, mine; } ukArr[64]; static int ukArrN;
static DWORD ukCurAct = 0xFFFFFFFF, ukCurT;
static int uk_hasPearl(DWORD f)
{
    DWORD pt = rd_fast(L_9C39E4), pidx = (f & 1) ? 0 : 1; int k;
    if (!pt) return 0;
    for (k = 0; k < 6; k++) if (rd_fast(pt + pidx * 0x280 + 0x264 + k * 4) == 0x15) return 1;
    return 0;
}
static void uk_addStep(DWORD obj, DWORD f, DWORD id, DWORD row)
{
    DWORD a40 = rd_fast(obj + 0x40), act, now = GetTickCount(), arr, st, n; int k, j;
    if (!a40) return;
    act = rd_fast(a40);
    if ((f & 1) && act != ukCurAct) { ukCurAct = act; ukCurT = now; }
    if (!ukRowHave && id == 16 && row >= 0x10000 && !IsBadReadPtr((void *)row, 0x20)) {   /* 本物の受身の行を写す */
        int h16 = 0, h15 = 0, h6 = 0;
        for (k = 0; k < 5; k++) { WORD c = *(volatile WORD *)(row + k * 2); if (c == 16) h16 = 1; if (c == 15) h15 = 1; if (c == 6) h6 = 1; }
        if (h16 && h15 && h6 && *(volatile WORD *)(row + 0x10) == 104) {
            if (!ukRowCopy) ukRowCopy = (BYTE *)VirtualAlloc(NULL, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
            if (ukRowCopy) {
                memcpy(ukRowCopy, (void *)row, 0x40);
                {   /* (389) 条件は 16・15・6 だけに(条件 0 の有る行も有るが、AirEscape が真にするのは 16・15・6 なので) */
                    WORD *w = (WORD *)ukRowCopy; w[0] = 16; w[1] = 15; w[2] = 6; w[3] = 0xFFFF; w[4] = 0xFFFF;
                }
                ukRowHave = 1; mod_log("[定風珠] (388) 受身の行を写しました(元 %08lX)", row);
            }
        }
    }
    if (!ukRowHave) return;
    for (k = 0; k < (int)ukAddN; k++) if (ukAddAct[k] == act) break;
    if (k >= (int)ukAddN || IsBadWritePtr((void *)(a40 + 0x38), 8)) return;
    arr = rd_fast(a40 + 0x38); st = *(volatile WORD *)(a40 + 0x3C); n = *(volatile WORD *)(a40 + 0x3E);
    for (j = 0; j < ukArrN; j++) if (ukArr[j].mine == arr) return;   /* もう差し替えてある */
    if (!arr || n > 200) return;
    for (j = 0; j < ukArrN; j++) if (ukArr[j].arr == arr && ukArr[j].st == st && ukArr[j].n == n) break;
    if (j >= ukArrN) {
        DWORD *na;
        if (ukArrN >= 64 || IsBadReadPtr((void *)(arr + st * 4), n * 4)) return;
        na = (DWORD *)VirtualAlloc(NULL, (n + 1) * 4, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (!na) return;
        na[0] = (DWORD)ukRowCopy;
        memcpy(na + 1, (void *)(arr + st * 4), n * 4);
        ukArr[ukArrN].arr = arr; ukArr[ukArrN].st = st; ukArr[ukArrN].n = n; ukArr[ukArrN].mine = (DWORD)na; ukArrN++;
        mod_log("[定風珠] (388) 動作 %lu の行の並び(%lu 個)に 受身の行を足しました", act, n);
    }
    *(volatile DWORD *)(a40 + 0x38) = ukArr[j].mine; *(volatile WORD *)(a40 + 0x3C) = 0; *(volatile WORD *)(a40 + 0x3E) = (WORD)(n + 1);
    ukAddPatch++;
}
/* 写しの行の条件: 定風珠が無い・動作に入って ミリ秒 前 なら 偽 */
static int uk_addGate(DWORD f)
{
    int k;
    if (!uk_hasPearl(f)) return 0;
    for (k = 0; k < (int)ukAddN; k++) if (ukAddAct[k] == ukCurAct) return GetTickCount() - ukCurT >= ukAddMs[k];
    return 1;
}
/* (387) 定風珠の調べ: 1P が やられ(今の動き +0x10 の +0 bit10)の間、動作ごとに 調べた回数・条件 16 / 15 / 6 の回数と真・高さの変わり方(体 +0x34 の y?)を数え、
   動作が変わった所を mod_log に(最初の 120 回)。どの動作に 受身の行があるか・打ち上げの上りの動作で 何が偽かを見る */
static DWORD ukaAct[40][9], ukaN, ukaLast = 0xFFFFFFFF, ukaLastT, ukaLogN;
static void uk_airProbe(DWORD obj, DWORD o40, DWORD s0, DWORD s1, DWORD id, DWORD res, DWORD row)
{
    DWORD act = o40 ? rd_fast(o40) : 0xFFFFFFFF, now = GetTickCount();
    int k;
    if (!(s0 & 0x400)) { ukaLast = 0xFFFFFFFF; return; }
    for (k = 0; k < 40; k++) {
        if (ukaAct[k][1] && ukaAct[k][0] == act) break;
        if (!ukaAct[k][1]) { ukaAct[k][0] = act; ukaN++; break; }
    }
    if (k < 40) {
        DWORD *e = ukaAct[k];
        e[1]++;
        if (s1 & 2) e[2]++;
        if (id == 16) { e[3]++; if (res & 0xFF) e[4]++; }
        if (id == 15) { e[5]++; if (res & 0xFF) e[6]++; }
        if (id == 6) { e[7]++; if (res & 0xFF) e[8]++; }
    }
    if (act != ukaLast) {
        if (ukaLogN < 120) {
            ukaLogN++;
            mod_log("[定風珠の調べ] (387) やられ中の動作 %ld → %lu(前の動作から %lu ミリ秒、空中の印 %d、条件 %lu の行 %08lX)",
                    (long)ukaLast, act, ukaLastT ? now - ukaLastT : 0, (s1 & 2) ? 1 : 0, id, row);
        }
        ukaLast = act; ukaLastT = now;
    }
}
static BYTE rf_kind[150];
static void face_target(DWORD obj, DWORD o8, DWORD f)
{
    DWORD o40 = rd_fast(obj + 0x40), act = o40 ? rd_fast(o40) : 0xFFFFFFFF;
    int guard = (act >= 10 && act <= 20) || act == 97;
    int uk = ukFace && (act == 104 || act == 107);   /* (208) 受身 */
    int snap = 0;   /* (388) */
    DWORD tbl, selfObj, tidx = 0xFFFFFFFF, tgtObj, actor, vt, units, u = 0;
    float ang, yaw, d;
    DWORD now = GetTickCount();
    if (ukFace) {   /* (213) */
        DWORD b = rd_fast(o8 + 0xC);
        if (uk) { uk_mark(b, now); if (f & 3) faceWhy[1]++; }
        else if (b && uk_recent(b, now, (f & 3) ? ukFaceMsPl : ukFaceMs)) { uk = 1; if (f & 3) faceWhy[2]++; }   /* (274) プレイヤーは UkemiFacePlayerMs */
    }
    if (!uk) {
        if (f & 3) { if (!cfg.faceTgt || (cfg.faceTgt == 1 && !guard) || (cfg.faceTgt == 3 && !guard && now - plAtkT > 400)) return; faceWhy[guard ? 0 : 3]++; }
        else if (!cfg.faceAI && !ukFace) return;
        else if (!cfg.faceAI || (cfg.faceAI == 1 && !guard)) { if (!ukFace) return; }
    }
    tbl = rd_fast(g_base + A(0x9C3A28)); selfObj = rd_fast(o8 + 0xC);
    units = rd_fast(g_base + A(0x9C39C8));
    if (!tbl || !selfObj || !units) return;
    units += 0x237F8;
    if (f & 3) {
        DWORD pt, p1;
        pt = rd_fast(g_base + A(0x9C39E4));
        if (!pt) return;
        tidx = rd_fast(pt + ((f & 1) ? 0 : 0x280) + 0x11C);
        if (tidx >= 0x96) {
            if (!uk) return;
            p1 = rd_fast(pt + ((f & 1) ? 0x110 : 0x390));
            if (p1 >= 150) return;
            u = units + p1 * 0xE8;
            tidx = near_enemy_officer(units, u);
            if (tidx >= 0x96) { faceCnt[2]++; return; }
        }
    } else {
        DWORD i, h = (selfObj >> 4) & 15, t;
        i = faceCacheIdx[h];
        if (faceCacheObj[h] != selfObj || i >= 150 || rd_fast(tbl + 0xDC + i * 4) != selfObj) {
            for (i = 0; i < 150; i++) if (rd_fast(tbl + 0xDC + i * 4) == selfObj) break;
            if (i >= 150) { faceCnt[3]++; return; }
            faceCacheObj[h] = selfObj; faceCacheIdx[h] = i;
        }
        u = units + i * 0xE8;
        if (rd_fast(u + 0x7C) != i) {
            DWORD k;
            for (k = 0; k < 150; k++) if (rd_fast(units + k * 0xE8 + 0x7C) == i) break;
            if (k >= 150) { faceCnt[3]++; return; }
            u = units + k * 0xE8;
        }
        if (ukFace && !uk && (rd_fast(u + 0x88) & 0xFF) == 3) { uk = 1; uk_mark(selfObj, now); }   /* (208) AI の行動 3 = 空中の受身(向きは乱数で決まる) */
        if (uk) {   /* (213) AI のスティックも相手の方へ(受身の後の攻撃の向き)。ガードで動いている間は除く */
            DWORD ui = (u - units) / 0xE8;
            if (ui < 150 && (!fd_until[ui] || (int)(fd_until[ui] - now) < 0 || fd_off[ui] == 0.0f)) { fd_off[ui] = 0.0f; fd_until[ui] = now + 150; ukStickCnt++; }
        }
        {   DWORD ui0 = (u - units) / 0xE8;   /* (388) 1 回だけ向ける頼み: ここで消す(向けなくても 次の頼みまで待つ) */
            if (ui0 < 150 && fsReq[ui0]) { fsReq[ui0] = 0; snap = 1; fsCnt++; }
        }
        if (!uk && !snap) {
            if (!cfg.faceAI || (cfg.faceAI == 1 && !guard)) return;
            if (!guard) {   /* (205) FaceTargetAI=2: 攻撃・チャージ・無双を押してから 0.4 秒 */
                DWORD ui = (u - units) / 0xE8, ta = ui < 150 ? aiAtkT[ui] : 0, tm = ui < 150 ? aiMusouT[ui] : 0;
                if ((!ta || now - ta > 400) && (!tm || now - tm > 400)) return;
            }
        }
        t = rd_fast(u + 0x90);
        if (t < units || t >= units + 150 * 0xE8 || !(*(volatile BYTE *)(t + 0xD0) & 1)) {
            DWORD ui = (u - units) / 0xE8;
            int mine = snap;   /* (388) 1 回だけ向ける時は 相手が無くても 近くの敵の武将 */
            tidx = (uk || mine) ? near_enemy_officer(units, u) : 0x96;
            if (mine && tidx < 0x96) faceFb++;
        }
        else {
            float ddx = *(volatile float *)(t + 0x34) - *(volatile float *)(u + 0x34), ddz = *(volatile float *)(t + 0x3C) - *(volatile float *)(u + 0x3C);
            if (ddx * ddx + ddz * ddz < faceMinD * faceMinD) { faceNear++; return; }   /* (390) 重なっている相手(非表示の武将など)は 向きが定まらず高速で回るので 向けない */
            tidx = rd_fast(t + 0x7C);
        }
        if (tidx >= 0x96) { faceCnt[2]++; return; }
    }
    tgtObj = rd_fast(tbl + 0xDC + tidx * 4);
    if (!tgtObj || tgtObj == selfObj) { faceCnt[2]++; return; }
    actor = rd_fast(obj + 0x30);
    if (!actor) actor = rd_fast(obj + 0x10);
    if (!actor || !(vt = rd_fast(actor)) || !rd_fast(vt + 0x80)) return;
    ang = face_angle_call(g_base + A(0x632840), tgtObj, selfObj);
    if (!(ang > -100.0f && ang < 100.0f)) return;
    yaw = *(volatile float *)(actor + 0x44);
    d = wrap_pi(ang - yaw);
    if (d > -0.002f && d < 0.002f) return;
    *(volatile float *)(actor + 0x44) = wrap_pi(yaw + d);
    ((TurnFn)rd_fast(vt + 0x80))(actor, d);
    faceCnt[(f & 3) ? 0 : 1]++;
    if (uk) ukFaceCnt++;
}

/* (149) 画面の流れの調べ(OnlineJoinTest の時だけ): 動いた画面(+517580)と出した窓(+36EE80)の型の名前(RTTI)・呼んだ場所・結果を順に記録 */
#define FL_N 80
static struct { char kind; char name[56]; DWORD ret, res; } flLog[FL_N];
static volatile LONG flN;
static void rtti_name(DWORD obj, char *out, int n)
{
    DWORD vt, col, td;
    out[0] = 0;
    if (!obj || IsBadReadPtr((void *)obj, 4)) { lstrcpynA(out, "?", n); return; }
    vt = *(DWORD *)obj;
    if (!vt || IsBadReadPtr((void *)(vt - 4), 4)) { lstrcpynA(out, "?vt", n); return; }
    col = *(DWORD *)(vt - 4);
    if (!col || IsBadReadPtr((void *)col, 16)) { lstrcpynA(out, "?col", n); return; }
    td = *(DWORD *)(col + 12);
    if (!td || IsBadReadPtr((void *)(td + 8), 8)) { lstrcpynA(out, "?td", n); return; }
    lstrcpynA(out, (const char *)(td + 8 + 4), n);   /* ".?AV" を飛ばす */
    { char *a = strstr(out, "@@"); if (a) *a = 0; }
}
static void fl_add(char kind, DWORD obj, DWORD ret, DWORD res)
{
    LONG i = (InterlockedIncrement(&flN) - 1) % FL_N;
    flLog[i].kind = kind; rtti_name(obj, flLog[i].name, sizeof(flLog[i].name));
    flLog[i].ret = ret - g_base; flLog[i].res = res;
}
static volatile LONG olActive, olN;
void __cdecl fr_log(DWORD ret, DWORD frame)
{
    fl_add('F', frame, ret, 0xFFFFFFFF);
    if (strstr(flLog[(flN - 1) % FL_N].name, "OnlineJoin")) { olN = 0; olActive = 1; }
}
void __cdecl fr_done(DWORD frame, DWORD res) { fl_add('R', frame, 0, res); if (strstr(flLog[(flN - 1) % FL_N].name, "OnlineJoin")) olActive = 0; }
/* (150) 参加の画面の間だけ: 取り出した文(番号・呼んだ場所・中身)と、参加の窓の知らせ(状態など) */
#define OL_N 60
static struct { char kind; DWORD a, b, c, ret; char txt[64]; } olLog[OL_N];
void __cdecl msg_log(DWORD id, DWORD ret, DWORD idx, DWORD str)
{
    LONG i;
    if (1) return;   /* (151) 文の記録は使わない(文ではなかった) */
    i = InterlockedIncrement(&olN) - 1;
    if (i >= OL_N) return;
    olLog[i].kind = 'M'; olLog[i].a = id; olLog[i].b = idx; olLog[i].ret = ret - g_base;
    olLog[i].txt[0] = 0;
    if (str && !IsBadReadPtr((void *)str, 64)) lstrcpynA(olLog[i].txt, (const char *)str, sizeof(olLog[i].txt));
}
static DWORD fuLast[5] = {0xFFFFFFFF, 0, 0, 0, 0};
void __cdecl fu_log(DWORD fr, DWORD ret)
{
    DWORD v[5];
    LONG i;
    v[0] = rdw(fr + 0x7908); v[1] = rdw(fr + 0x779C); v[2] = rdw(fr + 0x79D8); v[3] = rdw(fr + 8);
    v[4] = *(volatile BYTE *)(g_base + A(0x9DB470));
    if (!memcmp(v, fuLast, sizeof(v))) return;
    memcpy(fuLast, v, sizeof(v));
    i = InterlockedIncrement(&olN) - 1;
    if (i >= OL_N) return;
    olLog[i].kind = 'U'; olLog[i].ret = ret - g_base;
    sprintf(olLog[i].txt, "状態 %ld / 779C %ld / 79D8 %ld / 結果 %ld / 9DB470 %lu", (long)v[0], (long)v[1], (long)v[2], (long)v[3], v[4]);
}
void __cdecl hub_log(DWORD win, DWORD ret)
{
    LONG i = InterlockedIncrement(&olN) - 1;
    if (i >= OL_N) return;
    olLog[i].kind = 'H'; olLog[i].ret = ret - g_base; olLog[i].txt[0] = 0;
    olLog[i].a = rdw(win + 0xCC); olLog[i].b = rdw(win + 0x1A4); olLog[i].c = rdw(win + 0xD0);
}
void __cdecl ws_log(DWORD win, DWORD ret) { fl_add('W', win, ret, 0xFFFFFFFF); }

/* (154) フレームの待ち: ゲームは「前の時刻 + 進むフレーム数 / 60 秒」まで Sleep(残りのミリ秒、切り捨て)で待ち、終わった時刻を次の基準にする(遅れが貯まる)。
   PreciseWait=1: 1 ミリ秒ずつ休み、最後の SpinMs は空回しで正確に待つ。間に合った時は「目標の時刻」を次の基準にして、ずれを貯めない。 */
static LONGLONG fwFreq, fwPrev;
static volatile LONG fwN, fwOver20, fwOver34, fwOver50;
static double fwSum, fwMax, fwTotSum; static LONG fwTotN, fwTotOver20;
static void wx_tick(void);
/* (311) [Debug] LinkProbe=1: LINKDATA の番号ごとの大きさを聞く +5364D0(ecx = 番号、eax = 読む仕組みの物)を通った番号を
   DW8E_LinkProbe.txt に書く(場面・戦場が変わるたびに 区切りを書き、その間は同じ番号を 1 回だけ)。マップを移すための調べ。
   +0x140 + 番号 × 0x18 = 大きさ。番号 0x76E7〜0x126AE は 表 [9C38C4] の印が 0 以外なら 別のファイル(RES / data/dlc)から読む */
static BYTE lpSeen[0x126B0 / 8 + 1]; static FILE *lpF; static long lpStage = -9, lpScene = -9; static DWORD lpN;
static int lpWhy; static DWORD lpSp;
void __cdecl lp_note3(DWORD id, DWORD fs, DWORD sp);
void __cdecl lp_note(DWORD id, DWORD fs) { lp_note3(id, fs, 0); }
void __cdecl lp_note3(DWORD id, DWORD fs, DWORD sp)
{
    lpWhy = (int)(fs == 1); if (fs == 1) fs = 0; lpSp = sp;
    long st, sc; DWORD bt, sz = 0; BYTE fl = 0xFF;
    if (!lpOn || id >= 0x126AF) return;
    if (!lpCsInit) return;
    EnterCriticalSection(&lpCs);
    bt = rdw(g_base + A(0x9DAE94));
    st = (bt && !IsBadReadPtr((void *)(bt + 0x612), 2)) ? *(volatile short *)(bt + 0x612) : -1;
    sc = (long)rdw(g_base + A(0xA1F580) + 0x2C);
    if (!lpF) { char path[MAX_PATH]; snprintf(path, sizeof(path), "%s\\DW8E_LinkProbe.txt", g_dir); lpF = fopen(path, "ab"); if (lpF) fprintf(lpF, "\r\n# (311) %s 起動。行 = 経過ミリ秒 / 番号 / 大きさ / DLC の印(FF = 範囲外)\r\n", MOD_VERSION); }
    if (st != lpStage || sc != lpScene) {
        memset(lpSeen, 0, sizeof(lpSeen)); lpStage = st; lpScene = sc;
        if (lpF) fprintf(lpF, "== 場面 %ld 戦場 %ld(経過 %lu ミリ秒)\r\n", sc, st, GetTickCount() - lpTick);
    }
    if (!(lpSeen[id >> 3] & (1 << (id & 7)))) {
        lpSeen[id >> 3] |= (BYTE)(1 << (id & 7));
        if (!fs && g_ver != 2) fs = g_base + A(0xBAB598);   /* (312) 読む仕組みの物(日本語版) */
        if (fs && !IsBadReadPtr((void *)(fs + 0x140 + id * 0x18), 4)) sz = *(volatile DWORD *)(fs + 0x140 + id * 0x18);
        if (id >= 0x76E7 && g_ver != 2) { DWORD t = rdw(g_base + A(0x9C38C4)); if (t && !IsBadReadPtr((void *)(t + id - 0x76E7), 1)) fl = *(volatile BYTE *)(t + id - 0x76E7); }
        if (lpF) {
            char stk[200]; int o = 0; stk[0] = 0;
            if (lpSp && !IsBadReadPtr((void *)lpSp, 0x500)) {   /* (313) 呼び出し元(スタックの中の Launch.exe の番地 8 つ) */
                DWORD i, n = 0, lo = g_base + 0x1000, hi = g_base + 0x8F0000;
                for (i = 0; i < 320 && n < 8; i++) { DWORD v = ((DWORD *)lpSp)[i]; if (v >= lo && v < hi) { o += snprintf(stk + o, sizeof(stk) - o, " +%lX", v - g_base); n++; if (o > 180) break; } }
            }
            fprintf(lpF, "%lu\t%lu\t%lu\t%02X\t%s\t%s\r\n", GetTickCount() - lpTick, id, sz, fl, lpWhy ? "読む" : "大きさ", stk);
        }
        lpN++;
    }
    LeaveCriticalSection(&lpCs);
}
static void lp_flush(void) { if (lpOn && lpCsInit) { EnterCriticalSection(&lpCs); if (lpF) fflush(lpF); LeaveCriticalSection(&lpCs); } }
/* (314) [FreeMode] MapRemap=元:先,…: マップの番号から LINKDATA の番号を決める +2FCCA0(edi = マップの番号、eax = 塊の始まり 0x5F / 0xEB / …、
   [esp+4] = DLC の始まり)で、元のマップの番号を 先の番号に差し替える(塊は 140 ずつ 9 つ、マップ 0〜139)。
   140〜149 の空きの戦場はマップ 143 などで来て 北平(0)になっていた */
static DWORD mapRemapHit[2]; static long mapRemapLast = -1;
int __cdecl map_remap(DWORD m)
{
    int t;
    if (m >= 0xB4) return -1;
    t = mapRemap[m];
    if (t < 0) return -1;
    if (mapRemapLast != (long)m) { mapRemapLast = (long)m; mod_log("[マップの差し替え] (314) マップ %lu → %d", m, t); }
    mapRemapHit[0]++;
    return t;
}
/* (315) [FreeMode] MapPort: マップ m(140〜169)の塊の番号を DLC の始まり + (m-140) にして、data\dlc\data\(番号-0x76E7).bin が有れば
   ばらのファイルの印(表 [9C38C4]、2 = data/dlc/data)を立てて その番号を返す。無い塊は 元の始まり + MapPortFallback(既定 0 = 北平)。 */
static long mapPortLast[8] = {-1, -1, -1, -1, -1, -1, -1, -1}; static int mapPortLi;
/* (334) 150〜169 はゲームの中の色々な所(140〜149 だけを DLC として扱う)で 落ちるので、フリーモードの確定の時に
   戦場の番号を 仮の枠 stgFrom(既定 143)にし、マップのファイル(塊・拠点の表・道・小地図)だけ 本当の戦場の物を読む */
int __cdecl virt_pick(DWORD st)
{
    if (st >= 0x96 && st <= 0xA9 && mapPort[st]) {
        if (virtStage != st) mod_log("[マップの移植] (334) 戦場 %lu を 仮の枠 %lu で遊ぶ(マップのファイルは %lu の物)", st, stgFrom, st);
        virtStage = st; vsChg = 1; virtName = 1;
        return stgFrom;
    }
    vsChg = 0; virtName = 0;
    if (virtStage) mod_log("[マップの移植] (334) 仮の枠を終わり(戦場 %lu)", st);
    virtStage = 0;
    return st;
}
static DWORD map_virt(DWORD m) { return (virtStage && m == stgFrom) ? virtStage : m; }
/* (347) [Raid] 勝ち抜き(フリーモードの 戦場 Stage(既定 165)= 前作の勝ち抜きのマップ)。
   敵の武将を 1 人ずつ出す: 戦闘の始めに 1 人目以外を イベントの命令 0x33E(+76FA70、[命令+8] = 1 で 待たせる)で 待たせ、
   今の武将が倒れたら Delay 秒後に 次の武将を +768760(TypeID, 場所, 向き, 1)で 敵の本陣(SpawnBase)に出す。
   順番 = 敵の顔ぶれの並び(TypeID 22〜40)で 総大将(21)が最後(Order=1 なら 21 から)。
   倒した = 体の参加者(+75B80 + i×0x38、600 番の行の +0x44 = TypeID)の HP が 0、か 状態 [9C39E0]+0x7DE2C+t×0x138 の +0x18 が 1〜3。
   倒すごとに 次の武将の 人の表 [9C3BDC]+人×0x48 の 体力 +22 / 攻撃 +1E / 防御 +20 を 強化の段階 +StatRankStep 分(能力の計算 +71C8B3 と同じ (表[難易度] + 段階)² の比)上げる。
   特典ポイント = [9C3BA0]+0x8EC8(上限 999999、拠点強化の払い +424140 と同じ)。撃破ごとに KillPoints、全員倒したら ClearPoints。
   全員倒したら 敵の本陣の持ち主を味方に(+7922B0(拠点, 0, 0))して 勝ちにする。それまでは 敵の本陣の耐久力 +0xBC を 最大 +0xC0 に保つ(制圧では勝たない)。
   確定(+47C774 / +47CC07)で この戦場なら 窓の Lv(+0x1D24 味方 / +0x1D20 敵、表 1,5,10,20,55,99 の番号)と 難易度 [9C39F4]+0x30 を決める(戦闘の後 元に) */
static int raidOn, raidStage = 165, raidOrder, raidSpawnBase = -1, raidDiff = 4, raidLv[2] = {99, 99}, raidRankStep = 1, raidRankDef = 1, raidKillPts = 600, raidClearPts = 15000, raidProbe, raidLock = 1;
static double raidDelay = 3.0;
static DWORD raidSlotCnt;
static volatile int raidArmed;   /* この戦闘は勝ち抜き(確定で立て、戦闘を出たら消す) */
static int raidWarn30, raidRelFail; static double raidOut;
/* (348) [Raid] RaidList=1: フリーモードの レイドシナリオの一覧に 隠れている 6 つ目(シナリオ 0x6C「一蓮托生」)を出して 勝ち抜きにする。
   一覧の絞り込み IsFreeRaidBattle(+79C9C0: 0x68〜0x6D で 0x6C 以外)の +79C9CE を「いつも 1」に。名前 = 文 14785(+3B09D0)、説明 = 15385、
   右の欄(+7AFE80: レイドごとの 6 個の表)の 制限時間 = 表 8 の 0x34(臥薪嘗胆と同じ)→ 新しい番号 0x42、クリア報酬 0x16(四面楚歌と同じ)→ 0x43、
   特殊ルール = 表 8 の 57 / 58(+7B07C0、一蓮托生だけ)。レイドの確定 +3EE6C0([窓+0x948] = シナリオ、+0x93C = 戦場)の +3EE766 で 仮の枠と 勝ち抜き */
static int raidList, raidSlot, raidScen = 0x6C, raidTxtN;
/* (349) 何もない場での 1 対 1: AllyOfficers(プレイヤー以外の味方の武将の数、既定 0)・EnemyCount(敵の武将の数、既定 8 = 増援のページは使わない)・
   NoSoldiers(1 = 武将以外の人(雑魚・兵長・随伴)を登録させない、+7891A0 随伴の制御の入口)・AttackOrder(1 = 出た敵将に プレイヤーの部隊を撃破する命令 3)・
   勝利条件の文(表 4 の 1279「%sの制圧」)を WinText に */
/* (350) Count = 倒す人数(0 = 顔ぶれの人数)。顔ぶれを倒し終えたら 倒した枠の人を 差し替え(イベントの命令 0x320 = +744BD0、stdcall {番号, TypeID, 人})て 出し直す。
   候補 = Pool(無双, 汎用, エディット)。新しい人の 人の表の 体力・攻撃・防御 = 記録の能力(+59FE60 / +59FF80 / +59FEF0、esi = 記録 + 0x18)× 1 人目の比。
   勝ち = WinMode 1: +71F5D0(レイドの「撤退して勝利」と同じ イベント 0x12C・0x136 を積む)/ 2: 敵の本陣を味方に(+7922B0) */
/* (352) Swap: 0 = 倒した武将が そのまま強くなって戻る(既定)/ 1 = 読み込み済みのモデルが同じ武将にだけ差し替える(試験)。
   戦闘の途中で別の人に差し替えると モデルが読み込まれていないので 体が見えなかった(351) */
/* (353) 制限時間(分)。設定の記録 [9C39F4] +0x48 = 制限(フレーム、60 / 秒。-1 = 無し)、+0x44 = 経過。
   レイドはイベントの命令 0x35C(+6FB480、分 × 3600)で入れる。-1 = ゲームのまま / 0 = 無し(試験)/ 1〜99 分 */
static int raidTimeMin = 60, raidTimeLog;
static int raidSwap, raidBaseV[70][3]; static DWORD raidBasePer[70], raidModels[64]; static int raidModelN;
static int raidCount = 30, raidPool[3] = {1, 1, 1}, raidWinMode = 1, raidSpawned, raidRecyc; static float raidRefK[3]; static BYTE raidUsedRec[0x837];
static int raidAllyKeep, raidEnemyN = 8, raidNoZako = 1, raidOrderOn = 1; static DWORD raidZakoBlk[4], raidOrderCnt; static char *raidWinTxt;
static DWORD raidTxtObj[8], raidTxtId[8]; static char *raidTxt[8];
static void raid_txtAdd(DWORD objRva, DWORD id, const char *key, const char *def)
{
    char u[512], *d; WCHAR w[512]; int bl;
    char k2[64];   /* (371) 英語版は キー_EN(半角の英数字)、中国語版は キー_CN(UTF-8 のまま)。既定の文は呼ぶ側が版ごとに渡す */
    wsprintfA(k2, g_ver == 1 ? "%s_EN" : g_ver == 2 ? "%s_CN" : "%s", key);
    GetPrivateProfileStringA("Raid", k2, def, u, sizeof(u), g_ini);
    if (!u[0] || raidTxtN >= 8) return;
    { char *q, *r; for (q = r = u; *q; q++) { if (q[0] == '\\' && q[1] == 'n') { *r++ = '\n'; q++; } else *r++ = *q; } *r = 0; }
    if (g_ver == 1) {   /* (374) 英語版は 半角のまま。中国語版は Big5(950)に(373 の UTF-8 のままは化けた) */
        bl = lstrlenA(u) + 1;
        if (!(d = (char *)HeapAlloc(GetProcessHeap(), 0, bl))) return;
        memcpy(d, u, bl);
    } else {
    int cp = g_ver == 2 ? 950 : 932;
    if (MultiByteToWideChar(CP_UTF8, 0, u, -1, w, 512) <= 0) return;
    bl = WideCharToMultiByte(cp, 0, w, -1, NULL, 0, NULL, NULL);
    if (bl <= 0 || !(d = (char *)HeapAlloc(GetProcessHeap(), 0, bl + 1))) return;
    WideCharToMultiByte(cp, 0, w, -1, d, bl, NULL, NULL);
    }
    raidTxtObj[raidTxtN] = objRva; raidTxtId[raidTxtN] = id; raidTxt[raidTxtN] = d; raidTxtN++;
}
int raid_now(void);
const char *raid_txt(DWORD obj, DWORD grp, DWORD id)
{
    int k;
    if (grp) return NULL;
    if (id == 1279 && raidWinTxt && obj == g_base + A(0x9D0D28) && raid_now()) return raidWinTxt;
    for (k = 0; k < raidTxtN; k++) if (raidTxtId[k] == id && g_base + A(raidTxtObj[k]) == obj) return raidTxt[k];
    return NULL;
}
static int raidLive, raidWasIn, raidQN, raidCur, raidKills, raidDone, raidWinTry, raidHidden, raidRehide, raidRank0, raidD, raidSavedDiff = -1;
static BYTE raidQ[50], raidSt[70], raidSeen[70], raidScaled[70], raidRecy[70], raidOrdLog[70]; static double raidKoAt[70];   /* (351) 差し替えた枠 / 倒した時刻 */   /* (348) TypeID 21〜69(レイドは 40 より上も使う) */
static double raidSec, raidNextAt, raidWinAt, raidRelAt[70];
static float raidHpK0;   /* 1 人目の 参加者の最大 HP ÷ 人の表の体力(後の人で 表の変更が HP に入ったかを見る) */
static int raidRowHp[70][2];   /* 出す前 / 後の 人の表の体力 */
static DWORD raidPtsGiven, raidCamp = 0xFF, raidBattles, raidClears;
static LONGLONG raidPrevQ;
static void raid_config(void)
{
    char s[32];
    raidOn = GetPrivateProfileIntA("Raid", "Enable", 0, g_ini) != 0;
    raidStage = GetPrivateProfileIntA("Raid", "Stage", 165, g_ini);
    raidOrder = GetPrivateProfileIntA("Raid", "Order", 0, g_ini);
    raidSpawnBase = GetPrivateProfileIntA("Raid", "SpawnBase", -1, g_ini);
    raidDiff = GetPrivateProfileIntA("Raid", "Difficulty", 4, g_ini); if (raidDiff < -1 || raidDiff > 5) raidDiff = 4;
    raidLv[0] = GetPrivateProfileIntA("Raid", "AllyLv", 99, g_ini); raidLv[1] = GetPrivateProfileIntA("Raid", "EnemyLv", 99, g_ini);
    if (raidLv[0] < 0 || raidLv[0] > 99) raidLv[0] = 0; if (raidLv[1] < 0 || raidLv[1] > 99) raidLv[1] = 0;
    raidRankStep = GetPrivateProfileIntA("Raid", "StatRankStep", 1, g_ini); if (raidRankStep < 0 || raidRankStep > 10) raidRankStep = 1;
    raidRankDef = GetPrivateProfileIntA("Raid", "StatRankStepDefense", 1, g_ini) != 0;   /* (386) */
    raidChase = GetPrivateProfileIntA("Raid", "ChasePlayer", 1, g_ini) != 0;            /* (386) */
    raidKillPts = GetPrivateProfileIntA("Raid", "KillPoints", 600, g_ini); if (raidKillPts < 0 || raidKillPts > 999999) raidKillPts = 600;
    raidClearPts = GetPrivateProfileIntA("Raid", "ClearPoints", 15000, g_ini); if (raidClearPts < 0 || raidClearPts > 999999) raidClearPts = 15000;
    GetPrivateProfileStringA("Raid", "Delay", "3", s, sizeof(s), g_ini); raidDelay = atof(s); if (!(raidDelay >= 0 && raidDelay <= 120)) raidDelay = 3;
    raidLock = GetPrivateProfileIntA("Raid", "LockMainCamp", 1, g_ini) != 0;
    raidProbe = GetPrivateProfileIntA("Raid", "Probe", 0, g_ini) != 0;
    if (raidStage < 0x8C || raidStage > 0xA9) raidStage = 165;
    raidCount = GetPrivateProfileIntA("Raid", "Count", 30, g_ini); if (raidCount < 0 || raidCount > 999) raidCount = 30;
    raidWinMode = GetPrivateProfileIntA("Raid", "WinMode", 1, g_ini);
    raidSwap = GetPrivateProfileIntA("Raid", "Swap", 0, g_ini);
    raidTimeMin = GetPrivateProfileIntA("Raid", "TimeLimit", 60, g_ini); if (raidTimeMin < -1 || raidTimeMin > 99) raidTimeMin = 60;
    { char pl[32]; GetPrivateProfileStringA("Raid", "Pool", "1,1,1", pl, sizeof(pl), g_ini); sscanf(pl, "%d,%d,%d", &raidPool[0], &raidPool[1], &raidPool[2]); }
    raidAllyKeep = GetPrivateProfileIntA("Raid", "AllyOfficers", 0, g_ini); if (raidAllyKeep < 0 || raidAllyKeep > 19) raidAllyKeep = 0;
    raidEnemyN = GetPrivateProfileIntA("Raid", "EnemyCount", 8, g_ini); if (raidEnemyN < 1 || raidEnemyN > 20) raidEnemyN = 8;
    raidNoZako = raidOn && GetPrivateProfileIntA("Raid", "NoSoldiers", 1, g_ini) != 0;
    raidOrderOn = GetPrivateProfileIntA("Raid", "AttackOrder", 1, g_ini) != 0;
    {   int n0 = raidTxtN; raid_txtAdd(0x9D0D28, 1279, "WinText", g_ver == 1 ? "Defeat the last enemy officer" : g_ver == 2 ? "\xE6\x93\x8A\xE7\xA0\xB4\xE6\x9C\x80\xE5\xBE\x8C\xE7\x9A\x84\xE6\x95\xB5\xE5\xB0\x87" : "最後の敵将の撃破");   /* 勝利条件(戦闘中だけ) */
        if (raidTxtN > n0) { raidWinTxt = raidTxt[n0]; raidTxtN = n0; } }
    raidList = GetPrivateProfileIntA("Raid", "ShowHidden", 1, g_ini) != 0;   /* 一覧に 一蓮托生 を出す */
    raidSlot = raidOn && GetPrivateProfileIntA("Raid", "RaidSlot", 1, g_ini) != 0;        /* 一蓮托生 を 勝ち抜き(戦場 Stage)に */
    if (raidList && raidSlot && GetPrivateProfileIntA("Raid", "HideStage", 1, g_ini) != 0) {   /* (354) 勝ち抜きの戦場は フリーモードの戦場の一覧に出さない */
        raidHideSt = raidStage;
        if (fsExtra[raidStage] == 1) fsExtra[raidStage] = 2;
    }
    if (raidList && raidSlot) {   /* 文(UTF-8)。空 = ゲームのまま。名前・説明は [Text] 14785 / 15385 でも変えられる */
        raid_txtAdd(0x9D0D30, 14785, "Name", "");
        raid_txtAdd(0x9D0D30, 15385, "Description", "");
        {   /* (353) 既定の文は TimeLimit / ClearPoints から(全角の数字) */
            char tt[64], rt[64], num[16]; int i, n;
            if (g_ver == 1) {   /* (371) 英語版は 半角 */
                if (raidTimeMin > 0) sprintf(tt, "%d min", raidTimeMin); else if (raidTimeMin == 0) strcpy(tt, "None"); else tt[0] = 0;
                sprintf(rt, "%d PT", raidClearPts);
            } else {
            if (raidTimeMin > 0) { n = sprintf(num, "%d", raidTimeMin); tt[0] = 0; for (i = 0; i < n; i++) sprintf(tt + strlen(tt), "\xEF\xBC%c", (char)(0x90 + num[i] - '0')); strcat(tt, "\xE5\x88\x86"); }
            else if (raidTimeMin == 0) strcpy(tt, g_ver == 2 ? "\xE7\x84\xA1" : "\xE3\x81\xAA\xE3\x81\x97"); else tt[0] = 0;
            n = sprintf(num, "%d", raidClearPts); rt[0] = 0; for (i = 0; i < n; i++) sprintf(rt + strlen(rt), "\xEF\xBC%c", (char)(0x90 + num[i] - '0')); strcat(rt, "PT");
            }
            raid_txtAdd(0x9D0D48, 0x42, "TimeText", tt);
            raid_txtAdd(0x9D0D48, 0x43, "RewardText", rt);
        }
        raid_txtAdd(0x9D0D48, 57, "Rule1", g_ver == 1 ? "- Enemy officers appear one at a time; defeat one and the next appears" : g_ver == 2 ? "‧敵將逐一出現，擊破後下一名敵將登場" : "・敵将が一人ずつ出現し、撃破すると次の敵将が出現");
        raid_txtAdd(0x9D0D48, 58, "Rule2", g_ver == 1 ? "- Each defeat makes the next enemy officer stronger" : g_ver == 2 ? "‧每擊破一名敵將，下一名敵將的能力就會提升" : "・敵将を撃破するごとに 次の敵将の能力が上昇");
        mod_log("[設定] (348) 勝ち抜きを レイドシナリオの一覧(6 つ目 = シナリオ 0x%X)に出す。文 %d 個", raidScen, raidTxtN);
    } else if (raidList) mod_log("[設定] (348) レイドシナリオの一覧に 一蓮托生(シナリオ 0x%X)を出す(勝ち抜きにはしない)", raidScen);
    if (raidOn) mod_log("[設定] (347) 勝ち抜き: 戦場 %d、順番 %d(0 = 総大将が最後)、出す拠点 %d(-1 = 敵の本陣)、間 %.1f 秒、難易度 %d、Lv 味方 %d / 敵 %d、段階 +%d / 人、特典ポイント 撃破 %d / クリア %d、本陣の固定 %d",
                        raidStage, raidOrder, raidSpawnBase, raidDelay, raidDiff, raidLv[0], raidLv[1], raidRankStep, raidKillPts, raidClearPts, raidLock);
}
static int raid_lvIdx(int lv) { static const int t[6] = {1, 5, 10, 20, 55, 99}; int i; for (i = 0; i < 6; i++) if (t[i] == lv) return i; return -1; }
/* vs_pick_cx(確定の hk_fsCommit / hk_fsCommit2、esi = 設定の窓)から。st = 選んだ戦場 */
/* (348) レイドの確定 +3EE766(esi = 戦いの情報、edi = 窓、ax = 戦場)から: 勝ち抜きのシナリオなら 勝ち抜きにして、150 以上の戦場は 仮の枠に */
int __cdecl raid_scenPick(DWORD st, DWORD win)
{
    DWORD sc = win && !IsBadReadPtr((void *)(win + 0x948), 4) ? rdw(win + 0x948) : 0xFFFFFFFF, cf = rdw(g_base + A(0x9C39F4));
    (void)cf;
    if (raidSlot && sc == (DWORD)raidScen) {
        raidArmed = 2;
        raidSlotCnt++;
        mod_log("[勝ち抜き] (348) レイドシナリオ 0x%lX を確定: 戦場 %lu → %d の 勝ち抜きにします", sc, st, raidStage);
        st = (DWORD)raidStage;
    } else if (raidArmed) raidArmed = 0;
    if (raidOn) mod_log("[勝ち抜き] (348) レイドの確定: シナリオ 0x%lX 戦場 %lu", sc, st);
    return virt_pick(st);
}
void __cdecl raid_commit(DWORD st, DWORD win)
{
    DWORD cf = rdw(g_base + A(0x9C39F4));
    int s;
    if (!raidOn) return;
    if (st != (DWORD)raidStage || rdw(g_base + A(0xA1F580) + 0x2C) != 4) {
        if (raidArmed) mod_log("[勝ち抜き] (347) 別の戦場 %lu を確定したので 勝ち抜きを外しました", st);
        raidArmed = 0; return;
    }
    raidArmed = 1;
    for (s = 0; s < 2; s++) {
        int k = raidLv[s] ? raid_lvIdx(raidLv[s]) : -1;
        if (k >= 0 && win && !IsBadWritePtr((void *)(win + 0x1D20), 8)) *(volatile DWORD *)(win + (s ? 0x1D20 : 0x1D24)) = (DWORD)k;
    }
    mod_log("[勝ち抜き] (347) 戦場 %lu を確定: 勝ち抜きにします(Lv 味方 %d / 敵 %d、難易度は 戦闘の準備で %d に)", st, raidLv[0], raidLv[1], raidDiff);
}
/* (348) 難易度 [9C39F4]+0x30 は 確定の時は -1 で、その後 ゲームが入れる(347 では上書きされて 普通 2 のままだった)。
   戦闘の準備(+736910)と 戦闘の始め(raid_init)で書き、元の値(-1 でない物)を 戦闘の後に戻す */
static void raid_setDiff(const char *when)
{
    DWORD cf = rdw(g_base + A(0x9C39F4)); int v;
    if (raidDiff < 0 || !cf || IsBadWritePtr((void *)(cf + 0x30), 8)) return;
    v = (int)rdw(cf + 0x30);
    if (v == raidDiff) return;
    if (raidSavedDiff < 0 && v >= 0 && v <= 5) raidSavedDiff = v;
    *(volatile DWORD *)(cf + 0x30) = (DWORD)raidDiff;
    mod_log("[勝ち抜き] (348) %s: 難易度 %d → %d(+0x34 = %ld)", when, v, raidDiff, (long)rdw(cf + 0x34));
}
/* mcm_pre(+736910 の入口 = 武将を置く前、ゲームのスレッド)から: 顔ぶれ全員(増援のページも)を Lv に */
static void raid_pre(void)
{
    DWORD bt = rdw(g_base + A(0x9DAE94)), recs = rdw(g_base + A(0x9C3B8C));
    int s, i, n = 0;
    if (!raidOn || !raidArmed || !bt || !recs || IsBadReadPtr((void *)bt, 0x500)) return;
    raid_setDiff("戦闘の準備");
    {   /* (349) 顔ぶれを 1 対 1 に: 味方は プレイヤー(+0x18 = 1)と AllyOfficers 人、敵は 前から EnemyCount 人(並び 8〜19 = 増援のページ も その数まで) */
        int kept[2] = {0, 0}, cut[2] = {0, 0};
        for (s = 0; s < 2; s++) for (i = 0; i < 20; i++) {
            BYTE *e = (BYTE *)(bt + (s ? 0x268 : 0x1C) + i * 0x1C);
            if (*(WORD *)e > 0x836) continue;
            if (!s && e[0x18] == 1) continue;
            if (kept[s] < (s ? raidEnemyN : raidAllyKeep)) { kept[s]++; continue; }
            *(volatile WORD *)e = 0xFFFF; e[0x15] = 0; e[0x16] = 0; e[0x18] = 0; cut[s]++;
        }
        mod_log("[勝ち抜き] (349) 顔ぶれ: 味方 %d 人を外した(残す %d)、敵 %d 人を外した(残す %d)", cut[0], kept[0], cut[1], kept[1]);
    }
    for (s = 0; s < 2; s++) {
        if (!raidLv[s]) continue;
        for (i = 0; i < 20; i++) {
            WORD id = *(volatile WORD *)(bt + (s ? 0x268 : 0x1C) + i * 0x1C);
            if (id > 0x836) continue;
            if (*(volatile BYTE *)(recs + id * 0xD4 + 0x63) != (BYTE)(raidLv[s] - 1)) { lv_set(id, (DWORD)(raidLv[s] - 1)); n++; }
        }
    }
    if (n) mod_log("[勝ち抜き] (347) 顔ぶれの %d 人の Lv を決めました", n);
}
int raid_block(DWORD t) { return raidLive && t < 70 && raidSt[t] == 1 && !rnSelf; }
int raid_txtWin(void) { return raidWinTxt != NULL; }
int raid_now(void) { return raidArmed == 2 || (raidArmed == 1 && virtStage == (DWORD)raidStage); }
static int raid_armedNow(void) { return raidOn && raidArmed && raid_now(); }   /* この戦闘(準備・戦闘中)は勝ち抜き */
int raid_noFill(void) { return raidOn && raid_now(); }
/* (349) 随伴の制御 +7891A0 の入口(eax = 600 番)から: 勝ち抜きの戦闘で 武将でない人(人の表の記録が 0x836 より上)なら 1 = 登録させない */
static DWORD raidMemBlk;
int __cdecl raid_unitBlock(DWORD m, DWORD mem)
{
    DWORD b0, e, per, ptab, ty;
    if (!raidNoZako || !raid_now() || m >= 600) return 0;
    b0 = rdw(L_9C39E0); ptab = rdw(g_base + A(0x9C3BDC));
    if (!b0 || !ptab) return 0;
    e = b0 + 0x1B7C0 + m * 0x268; per = rdw(e + 0x30); ty = rdw(e + 0x44);
    /* (370) 敵の武将の隊の 随伴の兵(隊の中の番号 1〜0x5F)。人は 武将本人のまま登録されるので 人の番号では分からない */
    if (ty >= 21 && ty <= 69 && mem >= 1 && mem <= 0x5F) {
        DWORD row = rdw(e + 0x2C), sp;   /* 随伴の制御と同じく 隊の表 +9C5DB0[行×0x60+番号] の人が 兵(0x807〜0x836)か確かめる */
        if (row <= 0x3FF) { sp = rdw(g_base + A(0x9C5DB0) + (row * 0x60 + mem) * 4); if (sp >= 0x807 && sp <= 0x836) { raidZakoBlk[1]++; raidMemBlk++; return 1; } }
    }
    if (per <= 0x937 && !(per >= 0x807 && per <= 0x836) && *(volatile WORD *)(ptab + per * 0x48 + 0x30) <= 0x836) return 0;   /* (365) 0x807〜0x836 = 随伴の兵の人(EnemyLinkedZakoLevel ≥ 1 で出ていた) */
    raidZakoBlk[ty <= 69 ? (ty <= 10 ? 0 : 1) : ty < 0xFA ? 2 : 3]++;
    return 1;
}
int raid_held(DWORD t) { return raidLive && t < 70 && raidSt[t] != 0; }
static DWORD raid_rec(DWORD t)   /* (348) TypeID の武将の記録の番号 = 人の表 [9C3BDC]+人×0x48 の +0x30(人 = 枠 +0x38)。武将でなければ 0xFFFF */
{
    DWORD b0 = rdw(L_9C39E0), ptab = rdw(g_base + A(0x9C3BDC)), per;
    if (!b0 || !ptab || t >= 70) return 0xFFFF;
    per = rdw(b0 + 0x77C88 + t * 0x78 + 0x38);
    if (per > 0x937) return 0xFFFF;
    return *(volatile WORD *)(ptab + per * 0x48 + 0x30);
}
static int raid_body(DWORD b0, DWORD t, float *hp, float *mx, DWORD *pi)   /* 体の参加者を探す。1 = 見つけた */
{
    DWORD i;
    for (i = 0; i < 150; i++) {
        DWORD p = b0 + 0x75B80 + i * 0x38, m;
        if (rdw(p + 0x0C) != 0) continue;
        m = rdw(p + 0x08);
        if (m >= 600 || rdw(b0 + 0x1B7C0 + m * 0x268 + 0x44) != t) continue;
        *hp = *(volatile float *)(p + 0x14); *mx = *(volatile float *)(p + 0x1C); if (pi) *pi = i;
        return 1;
    }
    return 0;
}
static void raid_hide(DWORD t)
{
    DWORD cmd[4] = {0x33E, t, 1, 0};
    rnSelf = 1;
    ((void (__stdcall *)(DWORD *))(g_base + A(0x76FA70)))(cmd);
    rnSelf = 0;
}
static void raid_points(int add, const char *why)
{
    DWORD p = rdw(g_base + A(0x9C3BA0)), v, po = g_ver == 1 ? 0xF548 : 0x8EC8;   /* (371) 英語版は プレイヤーの情報の並びが違い +0xF548(+4084C8 で確かめた) */
    if (add <= 0 || !p || IsBadWritePtr((void *)(p + po), 4)) return;
    v = rdw(p + po);
    v = v + (DWORD)add > 999999 ? 999999 : v + (DWORD)add;
    *(volatile DWORD *)(p + po) = v;
    raidPtsGiven += (DWORD)add;
    mod_log("[勝ち抜き] (347) %s: 特典ポイント +%d(今 %lu)", why, add, v);
}
/* 人の表の 体力 / 攻撃 / 防御 を 段階 +k 分に(元の値からの比。同じ人は 1 回だけ) */
static void raid_scale(DWORD b0, DWORD t, int k)
{
    static const int T[3][6] = {{16, 20, 24, 34, 40, 40}, {25, 31, 36, 45, 50, 50}, {10, 16, 22, 28, 34, 34}};
    static const int off[3] = {0x22, 0x1E, 0x20};
    DWORD per = rdw(b0 + 0x77C88 + t * 0x78 + 0x38), ptab = rdw(g_base + A(0x9C3BDC)), row;
    int q, cap = cfg.statMax > 0 ? cfg.statMax : 1000;
    if (cap > 32767) cap = 32767;
    if (!ptab || per > 0x937 || k <= 0 || raidScaled[t]) return;
    row = ptab + per * 0x48;
    if (IsBadWritePtr((void *)(row + 0x1E), 6)) return;
    if (raidBasePer[t] != per + 1) { for (q = 0; q < 3; q++) raidBaseV[t][q] = *(volatile short *)(row + off[q]); raidBasePer[t] = per + 1; }   /* (352) 上げる前の値(同じ人が戻る時は ここから) */
    raidRowHp[t][0] = raidBaseV[t][0];
    for (q = 0; q < 3; q++) {
        double a = T[q][raidD] + raidRank0, r = (a + k) * (a + k) / (a * a);
        if (q == 2 && !raidRankDef) r = 1.0;   /* (386) StatRankStepDefense=0: 防御力は上げない */
        int v = raidBaseV[t][q], nv = (int)(v * r + 0.5);
        if (nv > cap) nv = cap; if (nv < 1) nv = 1;
        *(volatile short *)(row + off[q]) = (short)nv;
    }
    raidRowHp[t][1] = *(volatile short *)(row + 0x22);
    raidScaled[t] = 1;
    mod_log("[勝ち抜き] (347) TypeID %lu(人 %lu)の能力を 段階 +%d に: 体力 %d → %d・攻撃 %d・防御 %d", t, per, k, raidRowHp[t][0], raidRowHp[t][1],
            *(volatile short *)(row + 0x1E), *(volatile short *)(row + 0x20));
}
static int raid_release(DWORD b0, DWORD t)
{
    DWORD off = b0 + 0x628 + t * 0x1BC, sl = b0 + 0x77C88 + t * 0x78, cb;
    int bi = raidSpawnBase >= 0 && raidSpawnBase < 20 ? raidSpawnBase : (int)raidCamp;
    float pos[4] = {0, 0, 0, 1};
    if (bi >= 0 && bi < 20) { cb = b0 + 0xDC5BC + bi * 0x2E8; pos[0] = *(volatile float *)cb; pos[2] = *(volatile float *)(cb + 8); }
    if (!(pos[0] > 0.0f || pos[2] > 0.0f)) { pos[0] = (float)(int)rdw(sl + 0x2C); pos[2] = (float)(int)rdw(sl + 0x30); }
    if (pos[0] == 0.0f && pos[2] == 0.0f) { pos[0] = *(volatile float *)(off + 0x18); pos[2] = *(volatile float *)(off + 0x20); }
    raid_scale(b0, t, raidKills * raidRankStep);
    rnSelf = 1;
    if (raidRecy[t]) {   /* (351) 倒した枠は 隊が消えているので +768760 では出ない。再出撃と同じ +78C280(TypeID, 場所)= 隊を作って出す(+78E917 と同じ前後の書き込み) */
        DWORD st = b0 + 0x7DE2C + t * 0x138; BYTE ok;
        *(volatile DWORD *)(off + 0x178) = 0xFFFFFFFF;
        if (t <= 41) *(volatile DWORD *)(st + 0x18) = 0xFFFFFFFF;
        ok = ((BYTE (__cdecl *)(DWORD, float *))(g_base + A(0x78C280)))(t, pos);
        if (t <= 41) { *(volatile DWORD *)(st + 0x14) = 0xFFFFFFFF; *(volatile BYTE *)(st + 0x12D) = 0; }
        rnSelf = 0;
        mod_log("[勝ち抜き] (351) TypeID %lu を 再出撃の形(+78C280)で出す: 結果 %u、+64=0x%lX", t, ok, rdw(off + 0x64));
        if (!ok) return 0;
        raidRecy[t] = 0;
    } else
    ((void (__cdecl *)(DWORD, float *, float, int))(g_base + A(0x768760)))(t, pos, 0.0f, 1);
    rnSelf = 0;
    if (rdw(off + 0x64) & 1) { mod_log("[勝ち抜き] (347) TypeID %lu を出せませんでした(+64=0x%lX)", t, rdw(off + 0x64)); return 0; }
    raidSt[t] = 2; raidSeen[t] = 0; raidRelAt[t] = raidSec; raidSpawned++; raidOrdLog[t] = 0;
    mod_log("[勝ち抜き] (347) %.1f 秒: %d 人目 TypeID %lu(記録 %lu)を (%.0f, %.0f) に出しました", raidSec, raidCur + 1, t, raid_rec(t), pos[0], pos[2]);
    return 1;
}
static void raid_reset(void)
{
    memset(raidSt, 0, sizeof(raidSt)); memset(raidSeen, 0, sizeof(raidSeen)); memset(raidScaled, 0, sizeof(raidScaled)); memset(raidRecy, 0, sizeof(raidRecy)); memset(raidOrdLog, 0, sizeof(raidOrdLog)); memset(raidBasePer, 0, sizeof(raidBasePer)); raidModelN = 0; raidTimeLog = 0;
    raidWarn30 = raidRelFail = 0; raidSpawned = raidRecyc = 0; raidRefK[0] = raidRefK[1] = raidRefK[2] = 0; memset(raidUsedRec, 0, sizeof(raidUsedRec));
    raidLive = 0; raidQN = raidCur = raidKills = raidDone = raidWinTry = raidHidden = raidRehide = 0; raidSec = 0; raidHpK0 = 0; raidCamp = 0xFF;
}
static void raid_init(DWORD b0)
{
    DWORD cf = rdw(g_base + A(0x9C39F4)), t;
    int i, n = 0;
    raidLive = 1; raidBattles++;
    raid_setDiff("戦闘の始め");
    raidCamp = rdw(b0 + 0x58 + 0x2E8 + 0x78);
    raidRank0 = cf ? (int)rdw(cf + 0x40) : 1; if ((DWORD)raidRank0 < rankMin) raidRank0 = (int)rankMin; if (raidRank0 < 0 || raidRank0 > 31) raidRank0 = 1;
    raidD = cf ? (int)rdw(cf + 0x30) : 4; if (raidD < 0 || raidD > 5) raidD = 4;
    for (i = 0; i < 49 && n < 50; i++) {
        t = raidOrder ? 21 + i : (i < 48 ? 22 + i : 21);
        if (rdw(b0 + 0x77C88 + t * 0x78 + 4) == 0xFFFFFFFF || raid_rec(t) > 0x836 || rdw(b0 + 0x628 + t * 0x1BC + 0x40) != 1) continue;
        raidQ[n++] = (BYTE)t;
    }
    raidQN = n;
    {   /* (352) 読み込み済みのモデル = 戦場の枠の人の 人の表 +0 */
        DWORD ptab = rdw(g_base + A(0x9C3BDC));
        raidModelN = 0;
        for (t = 1; t < 70 && ptab; t++) {
            DWORD per = rdw(b0 + 0x77C88 + t * 0x78 + 0x38), md; int j;
            if (rdw(b0 + 0x77C88 + t * 0x78 + 4) == 0xFFFFFFFF || per > 0x937) continue;
            md = (DWORD)*(volatile short *)(ptab + per * 0x48);
            for (j = 0; j < raidModelN && raidModels[j] != md; j++);
            if (j == raidModelN && raidModelN < 64) raidModels[raidModelN++] = md;
        }
    }
    for (i = 0; i < n; i++) {   /* (349) 倒れた後に再出撃しないように 兵力の記録 +8 を 1 に(+765C42: 2000 未満なら 再出撃しない) */
        DWORD tr = b0 + 0x7DE2C + raidQ[i] * 0x138 + 8;
        if (raidQ[i] <= 41 && !IsBadWritePtr((void *)tr, 4) && (int)rdw(tr) > 1) *(volatile DWORD *)tr = 1;
    }
    mod_log("[勝ち抜き] (347) 始め: 敵の武将 %d 人、敵の本陣 %lu、難易度 %d、段階 %d、戦いの種類 0x%X 番号 %u", n, raidCamp, raidD, raidRank0,
            *(volatile BYTE *)(rdw(g_base + A(0x9DAE94)) + 0x640), *(volatile WORD *)(rdw(g_base + A(0x9DAE94)) + 0x610));
    if (raidProbe) for (t = 1; t <= 80; t++) {   /* (348) レイドの TypeID は 40 より上も使う */
        DWORD sl = b0 + 0x77C88 + t * 0x78, off = b0 + 0x628 + t * 0x1BC;
        if (rdw(sl + 4) == 0xFFFFFFFF) continue;
        mod_log("[勝ち抜き] (348)   枠 TypeID %lu: 側 %lu 人 %lu 待つ %lu 軍 %lu +64=0x%lX", t, rdw(sl + 4), rdw(sl + 0x38), rdw(sl + 0x1C), rdw(off + 0x40), rdw(off + 0x64));
    }
    for (i = 0; i < n; i++) {
        DWORD off, sl; t = raidQ[i]; off = b0 + 0x628 + t * 0x1BC; sl = b0 + 0x77C88 + t * 0x78;
        if (i == 0) {
            if ((rdw(off + 0x64) & 1) && rdw(sl + 0x1C) == 1) raid_release(b0, t);
            else { raidSt[t] = 2; raidRelAt[t] = 0; raidSpawned++; }
            {   /* (350) 新しい人の能力の比 = この人の 人の表 ÷ 記録の能力 */
                DWORD per = rdw(sl + 0x38), ptab = rdw(g_base + A(0x9C3BDC)), recs = rdw(g_base + A(0x9C3B8C)), rec = raid_rec(t), row; int q;
                static const DWORD gfn[3] = {0x59FE60, 0x59FF80, 0x59FEF0}; static const int off[3] = {0x22, 0x1E, 0x20};
                if (ptab && recs && per <= 0x937 && rec <= 0x836) for (q = 0; q < 3; q++) {
                    int gv = A(gfn[q]) ? (int)call_esi1(g_base + A(gfn[q]), recs + rec * 0xD4 + 0x18, 0) : 0; row = ptab + per * 0x48;   /* (372) 場所が無い版で 0 番地を呼んで落ちていた */
                    if (gv > 0) raidRefK[q] = (float)*(volatile short *)(row + off[q]) / (float)gv;
                }
                mod_log("[勝ち抜き] (350) 能力の比(人の表 ÷ 記録): 体力 %.3f / 攻撃 %.3f / 防御 %.3f", raidRefK[0], raidRefK[1], raidRefK[2]);
            }
        } else {
            if (!((rdw(off + 0x64) & 1) && rdw(sl + 0x1C) == 1)) raid_hide(t);
            raidSt[t] = (rdw(off + 0x64) & 1) ? 1 : 0;
            if (raidSt[t] == 1) raidHidden++; else mod_log("[勝ち抜き] (347) TypeID %lu を待たせられませんでした(+64=0x%lX)", t, rdw(off + 0x64));
        }
        { DWORD r0 = raid_rec(t); if (r0 <= 0x836) raidUsedRec[r0] = 1; }
        mod_log("[勝ち抜き] (347)   %d 番目: TypeID %lu 記録 %lu 人 %lu %s", i + 1, t, raid_rec(t), rdw(sl + 0x38), raidSt[t] == 2 ? "(戦場)" : raidSt[t] == 1 ? "(待つ)" : "(?)");
    }
    if (!n) { raidDone = 1; mod_log("[勝ち抜き] (347) 敵の武将がいません"); }
}
/* (350) 倒した枠(一番前に倒した人)を 新しい武将に差し替えて 待たせる */
static void raid_recycle(DWORD b0)
{
    DWORD map = rdw(g_base + A(0x9C3B58)), ed = rdw(g_base + A(0x9C38A4)), recs = rdw(g_base + A(0x9C3B8C)), ptab = rdw(g_base + A(0x9C3BDC));
    static WORD cand[0x837];
    int nc = 0, i, q; DWORD t = 0, best = 0, rec, per, cmd[4], row;
    double old = 1e30;
    for (i = 0; i < raidQN; i++) { DWORD u = raidQ[i]; if (raidSt[u] == 3 && raidRelAt[u] < old) { old = raidRelAt[u]; best = u; } }
    {   /* (365) 倒した武将の中から ランダムに(直前に倒した人は 他がいれば外す) */
        DWORD dl[70]; int dn = 0; double last = -1; DWORD lastT = 0;
        for (i = 0; i < raidQN; i++) { DWORD u = raidQ[i]; if (raidSt[u] == 3 && raidKoAt[u] > last) { last = raidKoAt[u]; lastT = u; } }
        for (i = 0; i < raidQN; i++) { DWORD u = raidQ[i]; if (raidSt[u] == 3 && u != lastT) dl[dn++] = u; }
        if (dn) best = dl[rn_rand() % (DWORD)dn];
    }
    t = best;
    if (!t || !map || !recs || !ptab) { raidNextAt = raidSec + 3.0; return; }
    for (i = 0; i <= 0x6A3; i++) {
        int cat = i <= 0x52 ? 0 : (i >= 0x64 && i <= 0x345) ? 1 : (i >= 0x352) ? 2 : -1;
        if (cat < 0 || !raidPool[cat] || raidUsedRec[i]) continue;
        if (cat == 2 && (!ed || IsBadReadPtr((void *)(ed + (i - 0x352) * 0xD8), 1) || !(*(volatile BYTE *)(ed + (i - 0x352) * 0xD8) & 1))) continue;
        if (*(volatile WORD *)(map + 0x1C + i * 2) > 0x937) continue;
        if (raidSwap) {   /* (352) モデルが読み込み済みの人だけ */
            DWORD md = (DWORD)*(volatile short *)(ptab + *(volatile WORD *)(map + 0x1C + i * 2) * 0x48); int j;
            for (j = 0; j < raidModelN && raidModels[j] != md; j++);
            if (j == raidModelN) continue;
        }
        cand[nc++] = (WORD)i;
    }
    if (!raidSwap || !nc) {   /* (352) 同じ武将が 強くなって戻る */
        if (raidSwap) mod_log("[勝ち抜き] (352) 同じモデルの候補がいないので 同じ武将を出します");
        if (t <= 41) *(volatile DWORD *)(b0 + 0x7DE2C + t * 0x138 + 8) = 1;
        raidScaled[t] = 0; raidSt[t] = 1; raidRecy[t] = 1; raidRecyc++;
        mod_log("[勝ち抜き] (352) TypeID %lu(記録 %lu)を もう一度出します", t, raid_rec(t));
        return;
    }
    rec = cand[rn_rand() % (DWORD)nc]; raidUsedRec[rec] = 1;
    per = *(volatile WORD *)(map + 0x1C + rec * 2);
    if (raidLv[1]) lv_set(rec, (DWORD)(raidLv[1] - 1));
    cmd[0] = 0x320; cmd[1] = t; cmd[2] = per; cmd[3] = 0;
    ((void (__stdcall *)(DWORD *))(g_base + A(0x744BD0)))(cmd);
    mod_log("[勝ち抜き] (352) 同じモデルの候補 %d 人から選びました", nc);
    if (t <= 41) *(volatile DWORD *)(b0 + 0x7DE2C + t * 0x138 + 8) = 1;   /* 兵力 1(倒れても再出撃しない) */
    row = ptab + per * 0x48;
    {   static const DWORD gfn[3] = {0x59FE60, 0x59FF80, 0x59FEF0}; static const int off[3] = {0x22, 0x1E, 0x20};
        int cap = cfg.statMax > 0 ? cfg.statMax : 1000; if (cap > 32767) cap = 32767;
        for (q = 0; q < 3; q++) if (raidRefK[q] > 0) {
            int gv = A(gfn[q]) ? (int)call_esi1(g_base + A(gfn[q]), recs + rec * 0xD4 + 0x18, 0) : 0, nv = (int)(gv * raidRefK[q] + 0.5f);
            if (gv > 0) { if (nv > cap) nv = cap; if (nv < 1) nv = 1; *(volatile short *)(row + off[q]) = (short)nv; }
        }
    }
    raidScaled[t] = 0; raidSt[t] = 1; raidRecy[t] = 1; raidRecyc++;
    mod_log("[勝ち抜き] (350) TypeID %lu を 記録 %lu(人 %lu)に差し替え(%s、体力 %d 攻撃 %d 防御 %d)", t, rec, per, "次に出す",
            *(volatile short *)(row + 0x22), *(volatile short *)(row + 0x1E), *(volatile short *)(row + 0x20));
}
static void raid_tick(void)
{
    LARGE_INTEGER q; double dt; DWORD b0, bt, t;
    int in;
    if (!raidOn) return;
    QueryPerformanceCounter(&q);
    dt = raidPrevQ && fwFreq ? (double)(q.QuadPart - raidPrevQ) / (double)fwFreq : 0.0;
    raidPrevQ = q.QuadPart;
    if (dt < 0 || dt > 0.25) dt = 0;
    in = wx_in_battle();
    if (!in) { raidOut += dt > 0 ? dt : 0.016; if (raidOut < 1.5) return; } else raidOut = 0;
    if (!in) {
        if (raidLive) { mod_log("[勝ち抜き] (347) 戦闘の終わり: 倒した %d / %d 人%s", raidKills, raidQN, raidDone ? "(クリア)" : ""); raid_reset(); }
        if (raidWasIn && raidArmed) {
            DWORD cf = rdw(g_base + A(0x9C39F4));
            if (raidSavedDiff >= 0 && cf) { *(volatile DWORD *)(cf + 0x30) = (DWORD)raidSavedDiff; mod_log("[勝ち抜き] (347) 難易度を %d に戻しました", raidSavedDiff); raidSavedDiff = -1; }
            raidArmed = 0;
        }
        raidWasIn = 0;
        return;
    }
    raidWasIn = 1;
    if (!raidArmed || (raidArmed == 1 && virtStage != (DWORD)raidStage)) return;
    b0 = rdw(L_9C39E0); bt = rdw(g_base + A(0x9DAE94));
    if (!b0 || !bt || IsBadReadPtr((void *)(b0 + 0x77C88), 70 * 0x78) || IsBadReadPtr((void *)(b0 + 0x628), 70 * 0x1BC) || IsBadReadPtr((void *)(b0 + 0x7DE2C), 70 * 0x138)) return;
    if (raidArmed == 1 && *(volatile short *)(bt + 0x612) != (short)stgFrom) return;
    if (raidArmed == 2 && (*(volatile BYTE *)(bt + 0x640) != 0x0D || *(volatile WORD *)(bt + 0x610) != (WORD)raidScen)) return;
    raidSec += dt;
    if (raidTimeMin >= 0) {   /* (353) 制限時間 */
        DWORD cf = rdw(g_base + A(0x9C39F4)), want = raidTimeMin ? (DWORD)raidTimeMin * 3600 : 0xFFFFFFFF, cur;
        if (cf && !IsBadWritePtr((void *)(cf + 0x48), 4) && (cur = rdw(cf + 0x48)) != want && (cur != 0xFFFFFFFF || raidTimeMin == 0 || raidSec >= 3.0)) {
            *(volatile DWORD *)(cf + 0x48) = want;
            if (raidTimeLog++ < 3) mod_log("[勝ち抜き] (353) 制限時間: %ld → %ld フレーム(%d 分、経過 %lu)", (long)cur, (long)want, raidTimeMin, rdw(cf + 0x44));
        }
    }
    if (!raidLive) { if (raidSec >= 1.0) raid_init(b0); return; }
    if (raidLock && !raidDone && raidCamp < 20) {   /* 敵の本陣を制圧させない(耐久力を最大に) */
        DWORD r = b0 + 0xDC5BC + raidCamp * 0x2E8;
        if (rdw(r + 0x1E0) == 1 && (int)rdw(r + 0xBC) < (int)rdw(r + 0xC0)) *(volatile DWORD *)(r + 0xBC) = rdw(r + 0xC0);
    }
    for (t = 21; t < 70; t++) {
        float hp = 0, mx = 0; DWORD pi = 0; int f, ko = 0, st;
        if (raidSt[t] != 2 && raidSt[t] != 3) continue;
        f = raid_body(b0, t, &hp, &mx, &pi);
        st = t <= 41 ? (int)rdw(b0 + 0x7DE2C + t * 0x138 + 0x18) : 0;   /* 部隊の兵力の記録は 42 件 */
        if (raidSt[t] == 3) {   /* 倒した後に戻ってきたら また待たせる */
            if (f && hp > 0.0f && raidSec - raidKoAt[t] > 6.0 && !(rdw(b0 + 0x628 + t * 0x1BC + 0x64) & 1)) { raid_hide(t); raidRehide++; mod_log("[勝ち抜き] (347) 倒した TypeID %lu が戻ったので 待たせました", t); }
            continue;
        }
        if (f && hp > 0.0f) {
            if (!raidSeen[t]) {
                raidSeen[t] = 1;
                {   DWORD per = rdw(b0 + 0x77C88 + t * 0x78 + 0x38), ptab = rdw(g_base + A(0x9C3BDC));
                    int rh = (ptab && per <= 0x937) ? *(volatile short *)(ptab + per * 0x48 + 0x22) : 0;
                    if (!raidHpK0 && rh > 0 && mx > 0) raidHpK0 = mx / (float)rh;
                    else if (raidScaled[t] && raidHpK0 > 0 && raidRowHp[t][0] > 0 && raidRowHp[t][1] > raidRowHp[t][0]) {
                        float want = raidHpK0 * raidRowHp[t][1], old = raidHpK0 * raidRowHp[t][0];
                        if (mx < want * 0.98f && mx > old * 0.98f && mx < old * 1.02f) {   /* 表の変更が HP に入っていない → 参加者の HP を直接 */
                            float r = (float)raidRowHp[t][1] / (float)raidRowHp[t][0], *ph = (float *)(b0 + 0x75B80 + pi * 0x38 + 0x14);
                            ph[2] = mx * r; ph[0] = hp * r;
                            mod_log("[勝ち抜き] (347) TypeID %lu の最大 HP を %.0f → %.0f に(参加者)", t, mx, mx * r); mx *= r;
                        }
                    }
                    if (raidProbe) mod_log("[勝ち抜き] (347) TypeID %lu を見つけました: HP %.0f / %.0f、人の表の体力 %d(倍率 %.3f)", t, hp, mx, rh, raidHpK0);
                }
            }
        } else if (raidSeen[t] && f && !(hp > 0.0f)) ko = 1;
        if (raidSeen[t] && st >= 1 && st <= 3) ko = 1;
        if (!raidSeen[t] && raidSec - raidRelAt[t] > 30.0 && raidWarn30 != (int)t) { raidWarn30 = (int)t; mod_log("[勝ち抜き] (347) TypeID %lu が 30 秒 見つかりません", t); }
        if (ko) {
            raidSt[t] = 3; raidKills++; raidKoAt[t] = raidSec;
            mod_log("[勝ち抜き] (347) %.1f 秒: TypeID %lu を倒しました(%d / %d 人、状態 %d)", raidSec, t, raidKills, raidQN, st);
            raid_points(raidKillPts, "撃破");
            if (raidQ[raidCur] == t) raidCur++;
            raidNextAt = raidSec + raidDelay;
        }
    }
    if (raidOrderOn) {   /* (349) 出ている敵将に プレイヤーの部隊(TypeID 1)を撃破する命令 3 を(3 秒ごとに確かめる) */
        static double nextOrd;
        DWORD b9 = rdw(g_base + A(0x9C39C8));
        if (b9 && raidSec >= nextOrd) {
            nextOrd = raidSec + 3.0;
            for (t = 21; t < 70; t++) {
                DWORD o = b9 + t * 0xBC;
                if (raidSt[t] != 2 || !raidSeen[t] || IsBadReadPtr((void *)o, 0xBC)) continue;
                if (rdw(o + 0x84) != 3 || rdw(o + 0x78) != 1) {
                    mc_setOrderUnit(o, 3, 1); raidOrderCnt++;
                    if (raidProbe && !raidOrdLog[t]) { raidOrdLog[t] = 1; mod_log("[勝ち抜き] (349) TypeID %lu に プレイヤーを撃破する命令(前 %lu / %lu、以後は記録しない)", t, rdw(o + 0x84), rdw(o + 0x78)); }
                }
            }
        }
    }
    if (raidChase) {   /* (386) 出ている敵将の相手が プレイヤーでなければ 0.5 秒ごとに 選び直させる(near_pick が プレイヤーを返す) */
        static double nextKick;
        DWORD b9 = rdw(g_base + A(0x9C39C8)), pt = rdw(g_base + A(0x9C39E4)), p1 = pt ? rdw(pt + 0x110) : 0xFFFF;
        if (b9 && p1 < 150 && raidSec >= nextKick) {
            DWORD ut = b9 + 0x237F8, pu = ut + p1 * 0xE8;
            nextKick = raidSec + 0.5;
            if (*(volatile BYTE *)(pu + 0xD0) & 1) for (t = 21; t < 70; t++) {
                float hp = 0, mx = 0; DWORD pi = 0, u;
                if (raidSt[t] != 2 || !raidSeen[t] || !raid_body(b0, t, &hp, &mx, &pi) || pi >= 150 || pi == p1 || !(hp > 0.0f)) continue;
                u = ut + pi * 0xE8;
                if (!(*(volatile BYTE *)(u + 0xD0) & 1) || rdw(u + 0x90) == pu) continue;
                InterlockedOr((volatile LONG *)(u + 0xD0), 4); raidKickCnt++;
            }
        }
    }
    {   int goal = raidCount > 0 ? raidCount : raidQN, onField = 0, i;
        for (i = 0; i < raidQN; i++) if (raidSt[raidQ[i]] == 2) onField++;
        if (!raidDone && raidQN > 0 && raidKills >= goal) {
            raidDone = 1; raidClears++; raidWinAt = raidSec + 2.0;
            mod_log("[勝ち抜き] (350) %.1f 秒: %d 人 倒しました(クリア)", raidSec, raidKills);
            raid_points(raidClearPts, "クリア");
        }
        if (raidDone) {
            if (raidWinTry < 3 && raidSec >= raidWinAt) {
                raidWinTry++; raidWinAt = raidSec + 10.0;
                if (raidWinMode == 2 || (raidWinTry >= 2 && raidCamp < 20)) {
                    BYTE ok = ((BYTE (__cdecl *)(DWORD, DWORD, DWORD))(g_base + A(0x7922B0)))(raidCamp, 0, 0);
                    mod_log("[勝ち抜き] (350) 敵の本陣 %lu を味方に(%u)", raidCamp, ok);
                } else {
                    ((void (__cdecl *)(void))(g_base + A(0x71F5D0)))();
                    mod_log("[勝ち抜き] (350) 勝ちのイベント(+71F5D0)を積みました%s", raidWinTry > 1 ? "(もう一度)" : "");
                }
            }
            return;
        }
        if (onField || raidSec < raidNextAt || raidSpawned >= goal) return;
        /* 次の人: 待っている人(顔ぶれの順)、いなければ 倒した枠を差し替える */
        t = 0;
        for (i = 0; i < raidQN && !t; i++) if (raidSt[raidQ[i]] == 1) t = raidQ[i];
        if (!t) { raid_recycle(b0); raidNextAt = raidSec + 0.5; return; }
        if (!raid_release(b0, t)) { raidNextAt = raidSec + 2.0; if (++raidRelFail > 20) { raidSt[t] = 3; raidRelFail = 0; } }
    }
}
static void raid_status(FILE *f)
{
    int i;
    if (!raidOn) return;
    fprintf(f, "[勝ち抜き] (347) 戦場 %d: 戦闘 %lu 回 / クリア %lu 回、今 %s 倒した %d / %d 人、待たせた %d、戻ったのを待たせた %d、特典ポイント +%lu、敵の本陣 %lu\r\n",
            raidStage, raidBattles, raidClears, raidLive ? "戦闘中" : "-", raidKills, raidCount > 0 ? raidCount : raidQN, raidHidden, raidRehide, raidPtsGiven, raidCamp);
    fprintf(f, "  (350) 出した %d 人 / 差し替え %d 回 / 勝ちの試み %d 回\r\n", raidSpawned, raidRecyc, raidWinTry);
    if (raidSlot) fprintf(f, "  (348) 一蓮托生を勝ち抜きにした確定 %lu 回\r\n", raidSlotCnt);
    fprintf(f, "  (349) 登録させなかった人: 味方の武将の隊 %lu / 敵の武将の隊 %lu / 兵 %lu / その他 %lu、敵将に出した命令 %lu 回\r\n", raidZakoBlk[0], raidZakoBlk[1], raidZakoBlk[2], raidZakoBlk[3], raidOrderCnt);
    fprintf(f, "  (386) プレイヤーを狙わせた(相手選び)%lu 回 / 選び直させた %lu 回(ChasePlayer=%d)、防御力も上げる StatRankStepDefense=%d\r\n", raidChaseCnt, raidKickCnt, raidChase, raidRankDef);
    fprintf(f, "  (370) そのうち 敵の武将の隊の随伴の兵(隊の中の番号 1〜) %lu\r\n", raidMemBlk);
    for (i = 0; i < raidQN; i++) fprintf(f, "  %d: TypeID %u %s\r\n", i + 1, raidQ[i], raidSt[raidQ[i]] == 3 ? "倒した" : raidSt[raidQ[i]] == 2 ? "戦場" : raidSt[raidQ[i]] == 1 ? "待つ" : "?");
}
int __cdecl map_port(DWORD m, DWORD base, DWORD dlc)
{
    char path[64]; DWORD id, t; int ok;
    m = map_virt(m);
    DWORD lb = 0x76E7 + DLC_SH;   /* (373) 中国語版は DLC の番号が 0xA8 後ろ(0x778F〜) */
    if (m < 0x8C || m > 0xA9 || !mapPort[m]) return -1;
    id = dlc + (m - 0x8C);
    if (id < lb || id > 0x126AE + DLC_SH) return -1;
    wsprintfA(path, "data\\dlc\\data\\%05lu.bin", id - lb);
    ok = GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
    if (ok) {
        t = rdw(g_base + A(0x9C38C4));
        if (t && !IsBadWritePtr((void *)(t + id - lb), 1)) *(volatile BYTE *)(t + id - lb) = 2; else ok = 0;
    }
    {   int i, seen = 0; long key = (long)(id * 2 + ok);
        for (i = 0; i < 8; i++) if (mapPortLast[i] == key) seen = 1;
        if (!seen) { mapPortLast[mapPortLi++ & 7] = key;
            mod_log("[マップの移植] (315) マップ %lu 塊 0x%lX: %s → %s", m, base, path, ok ? "ばらのファイル" : "無い(元のマップ)"); }
    }
    return ok ? (int)id : (int)(base + (DWORD)mapPortFb);
}
/* (317) マップごとのデータで DLC の番号(始まり + マップ)を使う所: 移植するマップで ばらのファイルが有れば 印 2 を立てて番号、無ければ -1 */
/* (326) ゲーム本体のマップ(0〜23・28・29)は DLC の番号の空き(ばらのファイル 44800 + 種類 × 32 + マップ)に置く。
   種類 0 = 拠点の表、1 = 道、2 = 門の道すじ、3 = 小地図の絵、4 = 小地図の配置 */
static int map_native_kind(DWORD base)
{
    switch (base) { case 0x116F9: return 0; case 0x116EF: return 1; case 0x11704: return 2; case 0x11736: return 3; case 0x11FA2: return 4; }
    return -1;
}
int __cdecl map_port_id(DWORD m, DWORD base, const char *what)
{
    char path[64]; DWORD id, t; int ok;
    m = map_virt(m);
    if (m > 0xA9 || !(mapPort[m] || mapLoose[m])) return -1;
    if (m < 0x8C) {
        int k = map_native_kind(base);
        if (k < 0 || m >= 32) return -1;
        id = 0x76E7 + 44800 + (DWORD)k * 32 + m;
    } else if (m >= 0x96) {   /* (329) 150〜169: DLC の枠の表は 10 ずつなので 空きの番号 44400 + 種類 × 20 + (マップ − 150) */
        int k = map_native_kind(base);
        if (k < 0) return -1;
        id = 0x76E7 + 44400 + (DWORD)k * 20 + (m - 0x96);
    } else id = base + m;
    if (id < 0x76E7 || id > 0x126AE) return -1;
    wsprintfA(path, "data\\dlc\\data\\%05lu.bin", id - 0x76E7);   /* (373) ファイルの番号は どの版も同じ。ゲームの番号は 中国語版だけ +0xA8 */
    id += DLC_SH;
    ok = GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
    if (ok) {
        t = rdw(g_base + A(0x9C38C4));
        if (t && !IsBadWritePtr((void *)(t + id - 0x76E7 - DLC_SH), 1)) *(volatile BYTE *)(t + id - 0x76E7 - DLC_SH) = 2; else ok = 0;
    }
    if (!ok && m >= 0x96 && mapPort[m] && !(virtStage && map_native_kind(base) == 2)) {   /* (335) 仮の枠の門の道すじは 無ければ 仮の枠の物(-1) */   /* (332) 150〜169 で ばらのファイルが無い物は ゲーム本体のマップ MapPortFallback(既定 0 = 北平)の物 */
        static const DWORD nb[5] = {0x628B, 0x622D, 0x62DA, 0x6421, 0x636D};
        int k = map_native_kind(base);
        DWORD fb = (mapPortFb >= 0 && mapPortFb < 24) ? (DWORD)mapPortFb : 0;
        mod_log("[マップの移植] (332) マップ %lu の%s: %s が無いので マップ %lu の物", m, what, path, fb);
        return (int)(nb[k] + fb);
    }
    mod_log("[マップの移植] (317) マップ %lu の%s: %s → %s", m, what, path, ok ? "ばらのファイル" : "無い(元のまま)");
    return ok ? (int)id : -1;
}
int __cdecl map_port_base(DWORD m) { return map_port_id(m, 0x116F9, "拠点の表"); }
int __cdecl map_port_nav(DWORD m) { return map_port_id(m, 0x116EF, "道"); }
int __cdecl map_port_gate(DWORD m) { return map_port_id(m, 0x11704, "門の道すじ"); }
/* (323) 小地図: 絵と配置が両方 ばらのファイルにあれば マップ(= DLC の枠)を返す */
/* (324) 節の細かい位置。e0 = 道のファイルの [0](節 128 × 5 B: 種類, x, z, 細かい位置, 有効)。
   3 バイト目が 0xC0 | (x の 4 分の 1 << 2) | z の 4 分の 1 なら 位置 = マス × 1000 + 4 分の 1 × 250(既定の真ん中は 2 = 500) */
DWORD navFineCnt;
void __cdecl nav_fine(const BYTE *e0)
{
    DWORD w = rdw(g_base + A(0x9C39E0)), i;
    if (!w || IsBadReadPtr(e0, 640) || IsBadWritePtr((void *)(w + 0x8115C), 0x568 * 128)) return;
    for (i = 1; i < 128; i++) {
        const BYTE *n = e0 + i * 5;
        float *f = (float *)(w + 0x8115C + i * 0x568);
        if (n[0] >= 6 || (n[3] & 0xF0) != 0xC0) continue;
        f[0] = (float)(n[1] * 1000 + ((n[3] >> 2) & 3) * 250);
        f[2] = (float)(n[2] * 1000 + (n[3] & 3) * 250);
        navFineCnt++;
    }
    if (navFineCnt) mod_log("[マップの移植] (324) 節の細かい位置 %lu 個", navFineCnt);
    navFineCnt = 0;
}
DWORD mpMiniTex;
int __cdecl map_port_mini(DWORD m)   /* (326) 戻り = 配置の番号(絵の番号は mpMiniTex)、無ければ -1 */
{
    int t, l;
    if (m > 0xA9 || !(mapPort[m] || mapLoose[m])) return -1;
    if ((t = map_port_id(m, 0x11736, "小地図の絵")) < 0) return -1;
    if ((l = map_port_id(m, 0x11FA2, "小地図の配置")) < 0) return -1;
    mpMiniTex = (DWORD)t;
    return l;
}
/* (316) マップのモデル(+319560)・環境(+318730)の読み込みの途中の結果。種類 0 = 読んだ物(eax、edi = 番号)、1 = +305280、2 = +2FE1C0、3 = +2F24A0、4 = 環境 +30C480 */
void __cdecl mp_probe(int kind, DWORD v, DWORD id)
{
    static const char *nm[] = {"モデルを読んだ", "モデルの組み立て(+305280)", "テクスチャー(+2FE1C0)", "差し替えのテクスチャー(+2F24A0)", "環境(+30C480)"};
    if (kind == 0) {
        char hx[64] = ""; int i;
        if (v && !IsBadReadPtr((void *)v, 16)) for (i = 0; i < 16; i++) wsprintfA(hx + i * 3, "%02X ", *(BYTE *)(v + i));
        mod_log("[マップの調べ] (316) %s: 番号 %lu → %08lX %s", nm[0], id, v, hx);
    } else if (kind >= 1 && kind <= 4) mod_log("[マップの調べ] (316) %s → %lu", nm[kind], v & 0xFF);
}
/* (319) [Debug] NavDump=1: 戦場の道(節の表 [9C39E0]+0x8115C + 番号×0x568)を 30 秒ごとに DW8E_Nav.txt へ */
static void nav_dump(void)
{
    static DWORD t0; char path[MAX_PATH]; FILE *f; DWORD w, nd, i, k, b;
    if (GetTickCount() - t0 < 30000) return;
    t0 = GetTickCount();
    w = rdw(g_base + A(0x9C39E0));
    if (!w || IsBadReadPtr((void *)(w + 0x8115C), 0x568 * 128)) return;
    snprintf(path, sizeof(path), "%s\\DW8E_Nav.txt", g_dir);
    f = fopen(path, "w"); if (!f) return;
    fprintf(f, "# (319) 節: 番号 種類 x z +55C +55D +562 / 隣(番号 p1 p2 今p1 今p2) / 拠点の節までの距離\n");
    for (b = 0; b < 20; b++) {
        DWORD br = w + 0xDC5BC + b * 0x2E8, cnt;
        if (IsBadReadPtr((void *)br, 0x2E8)) break;
        cnt = rdw(br + 0xA8); if (cnt > 24) cnt = 24;
        fprintf(f, "拠点 %lu: 位置 %.0f %.0f 節の数 %lu:", b, *(float *)(br), *(float *)(br + 8), cnt);
        for (k = 0; k < cnt; k++) fprintf(f, " %lu", rdw(br + 0x48 + k * 4));
        fprintf(f, "\n");
    }
    for (i = 0; i < 128; i++) {
        BYTE *n = (BYTE *)(w + 0x8115C + i * 0x568);
        nd = *(DWORD *)(n + 0x58);
        if (nd >= 6) continue;
        fprintf(f, "%3lu t%lu %6.0f %6.0f a%u b%u c%u |", i, nd, *(float *)n, *(float *)(n + 8), n[0x55C], n[0x55D], n[0x562]);
        for (k = 0; k < 8; k++) { BYTE *l = n + 0x10 + k * 6; if (l[0] < 0x80) fprintf(f, " %u(%u,%u,%u,%u)", l[0], l[2], l[3], l[4], l[5]); }
        fprintf(f, " | d:");
        for (b = 0; b < 20; b++) {
            DWORD br = w + 0xDC5BC + b * 0x2E8, bn;
            if (rdw(br + 0xA8) == 0) continue;
            bn = rdw(br + 0x48); if (bn >= 128) continue;
            fprintf(f, " %lu", (unsigned long)*(WORD *)(n + 0x5C + bn * 2));
        }
        fprintf(f, "\n");
    }
    fclose(f);
}
/* (321) [MapEdit]: プレイヤーの位置(動く物 +0x34 / +0x3C)を x/100・z/100 で。
   PosKey を押すと DW8E_Pos.txt に「マップ  x  z  一番近い拠点」を 1 行足す(拠点の編集の道具 DW8E_MapEdit.pyw が読む) */
extern void ov_toastText(const WCHAR *t), ov_setPosLine(const WCHAR *t);
static void mapedit_tick(void)
{
    static int prev; static DWORD tShow, nRec;
    DWORD pt = rdw(g_base + A(0x9C39E4)), b9 = rdw(g_base + A(0x9C39C8)), w = rdw(g_base + A(0x9C39E0)), p1, u, b;
    int down, best = -1, map = -1;
    float x, z, bd = 1e30f;
    WCHAR line[160];
    down = mePosKey && (GetAsyncKeyState(mePosKey) & 0x8000) != 0;
    if (!pt || !b9 || !w) { prev = down; return; }
    p1 = rdw(pt + 0x110);
    if (p1 >= 150) { prev = down; return; }
    u = b9 + 0x237F8 + p1 * 0xE8;
    if (IsBadReadPtr((void *)u, 0xE8)) { prev = down; return; }
    x = *(volatile float *)(u + 0x34) / 100.0f; z = *(volatile float *)(u + 0x3C) / 100.0f;
    if (!IsBadReadPtr((void *)(g_base + A(0xBAAFF6)), 2)) map = *(volatile WORD *)(g_base + A(0xBAAFF6));
    if (virtStage && map == (int)stgFrom) map = (int)virtStage;   /* (367) 仮の枠(143)で遊んでいる 150〜169 は 本当の戦場の番号で記録 */
    if (!IsBadReadPtr((void *)(w + 0xDC5BC), 20 * 0x2E8))
        for (b = 0; b < 20; b++) {
            DWORD br = w + 0xDC5BC + b * 0x2E8;
            float dx = *(float *)br / 100.0f - x, dz = *(float *)(br + 8) / 100.0f - z, d;
            if (rdw(br + 0x14) != b || rdw(br + 0xA8) == 0) continue;
            d = dx * dx + dz * dz;
            if (d < bd) { bd = d; best = (int)b; }
        }
    if (down && !prev) {
        char path[MAX_PATH]; FILE *f;
        snprintf(path, sizeof(path), "%s\\DW8E_Pos.txt", g_dir);
        f = fopen(path, "a");
        if (f) { fprintf(f, "%d\t%.1f\t%.1f\t%d\n", map, x, z, best); fclose(f); }
        nRec++;
        /* 「位置を記録 n: (x, z) 近い拠点 b」 */
        _snwprintf(line, 160, L"\x4F4D\x7F6E\x3092\x8A18\x9332 %lu: (%.0f, %.0f)  \x8FD1\x3044\x62E0\x70B9 %d", nRec, x, z, best);
        line[159] = 0; ov_toastText(line);
        mod_log("[マップの編集] (321) 位置を記録 %lu: マップ %d (%.1f, %.1f) 一番近い拠点 %d", nRec, map, x, z, best);
    }
    prev = down;
    if (meShow && GetTickCount() - tShow > 200) {
        tShow = GetTickCount();
        /* 「マップ m  位置 (x, z)  近い拠点 b(距離 d)」 */
        _snwprintf(line, 160, L"\x30DE\x30C3\x30D7 %d  \x4F4D\x7F6E (%.1f, %.1f)  \x8FD1\x3044\x62E0\x70B9 %d (%.0f)", map, x, z, best, best >= 0 ? sqrtf(bd) : 0.0f);
        line[159] = 0; ov_setPosLine(line);
    }
}

/* ================= (354) [StageRule] 戦場ごとの決まり =================
   NoCampDefend = 戦場の番号の並び: 本陣の防衛([MainCamp])をしない。
   Assault = 戦場の番号の並び: AssaultSeconds ごとに 出ている武将(両軍、プレイヤー以外)に 一番近い敵の武将を撃破する命令(3)。
             敵の武将が居なければ 敵の本陣を制圧する命令(4)、それも無ければ 命令を消す。
   Respawn番号 = 秒 か 味方,敵 の秒: 再出撃までの時間。部隊の兵力の記録 [9C39E0]+0x7DE2C+t×0x138 の +0x14 = 再出撃できる時刻
             (設定の記録 [9C39F4]+0x44 の経過フレーム、60 / 秒。-1 = 待っていない)。+77C0F0 が 経過 ≧ +0x14 で 出られる印 +0x12D = 1。
             ゲームが -1 から 値を入れた時に 今 + 秒 × 60 に書き換える(ゲームが後で延ばした分はそのまま)。 */
static BYTE srNoDef[180], srAssault[180];
static short srResp[180][2];
static int srOn, srIv = 3, srStage = -1, srLogN;
static double srNextAt, srSec;
static LONG srSet[42] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
static DWORD srOrd, srRespN;
static void sr_list(const char *key, BYTE *out)
{
    char s[512], *q = s; int v;
    GetPrivateProfileStringA("StageRule", key, "", s, sizeof(s), g_ini);
    while (*q) {
        if (sscanf(q, " %d", &v) == 1 && v >= 0 && v < 180) { out[v] = 1; srOn = 1; }
        while (*q && *q != ',') q++;
        if (*q == ',') q++;
    }
}
static void sr_config(void)
{
    static char sec[16384]; char *p; int i, n = 0;
    for (i = 0; i < 180; i++) srResp[i][0] = srResp[i][1] = -1;
    sr_list("NoCampDefend", srNoDef); sr_list("Assault", srAssault);
    srIv = GetPrivateProfileIntA("StageRule", "AssaultSeconds", 3, g_ini); if (srIv < 1 || srIv > 60) srIv = 3;
    if (GetPrivateProfileSectionA("StageRule", sec, sizeof(sec), g_ini) > 0)
        for (p = sec; *p; p += strlen(p) + 1) {
            int st, a, b;
            if (!_strnicmp(p, "Bgm", 3) && sscanf(p + 3, "%d", &st) == 1 && st >= 0 && st < 180) {   /* (362) Bgm番号 = 曲(0〜849) */
                char *e = strchr(p, '='); if (e && sscanf(e + 1, " %d", &a) == 1 && a >= 0 && a <= 0x351) { sbSong[st] = (short)(a + 1); sbOn = 1; }
                continue; }
            if (_strnicmp(p, "Respawn", 7) || sscanf(p + 7, "%d", &st) != 1 || st < 0 || st >= 180) continue;
            { char *e = strchr(p, '='); int k; if (!e) continue; k = sscanf(e + 1, " %d , %d", &a, &b); if (k < 1) continue; if (k < 2) b = a;
              if (a < -1 || a > 3600) a = -1; if (b < -1 || b > 3600) b = -1; srResp[st][0] = (short)a; srResp[st][1] = (short)b; if (a >= 0 || b >= 0) { srOn = 1; n++; } }
        }
    if (sbOn) { int c = 0; for (i = 0; i < 180; i++) c += sbSong[i] != 0; mod_log("[設定] (362) 戦場の曲(初期設定曲)を決めた戦場 %d", c); }
    if (srOn) { int a = 0, d = 0; for (i = 0; i < 180; i++) { a += srAssault[i]; d += srNoDef[i]; }
        mod_log("[設定] (354) 戦場ごとの決まり: 本陣を守らない %d 戦場 / 攻め続ける %d 戦場(%d 秒ごと)/ 再出撃の時間 %d 戦場", d, a, srIv, n); }
}
static int sr_curStage(void)
{
    DWORD bt = rdw(g_base + A(0x9DAE94)); int st;
    if (!bt) return -1;
    st = *(volatile short *)(bt + 0x612);
    if (virtStage && (DWORD)st == stgFrom) st = (int)virtStage;
    return st >= 0 && st < 180 ? st : -1;
}
/* (359) 出ている武将 = 参加者の本体(+0x0C = 0)で HP > 0、動く物(ut + i×0xE8)+0xD0 bit0、TypeID 1〜10・21〜40。位置は 動く物 +0x34 / +0x3C。
   部隊 +0x90 bit0 は 総大将などで立っていないことがあり(354 では 総大将を狙わなかった)、待っている武将にも残る */
static DWORD srSnap[41][6]; static float srSnapD[41]; static DWORD srSnapN, srSnapT;
static void sr_assault(DWORD base0)
{
    DWORD b9c8 = rdw(g_base + A(0x9C39C8)), pt = rdw(g_base + A(0x9C39E4)), ut, p1 = 0xFFFF;
    int i, j, army[41], alive[41];
    float x[41], z[41];
    if (!b9c8 || IsBadReadPtr((void *)(base0 + 0x75B80), 150 * 0x38)) return;
    ut = b9c8 + 0x237F8;
    if (pt) p1 = rdw(pt + 0x110);
    memset(alive, 0, sizeof(alive));
    for (i = 0; i < 150; i++) {
        DWORD p = base0 + 0x75B80 + i * 0x38, m6 = rdw(p + 8), t, u = ut + i * 0xE8;
        if (rdw(p + 0x0C) != 0 || m6 >= 600 || !(*(volatile float *)(p + 0x14) > 0)) continue;
        t = rdw(base0 + 0x1B7C0 + m6 * 0x268 + 0x44);
        if (!((t >= 1 && t <= 10) || (t >= 21 && t <= 40))) continue;
        if (!(rdw(u + 0xD0) & 1)) continue;
        army[t] = (int)rdw(base0 + 0x628 + t * 0x1BC + 0x40);
        if (army[t] != 0 && army[t] != 1) continue;
        x[t] = *(volatile float *)(u + 0x34); z[t] = *(volatile float *)(u + 0x3C);
        alive[t] = (DWORD)i == p1 ? 2 : 1;   /* 2 = プレイヤー(狙われるが 命令は出さない) */
    }
    srSnapN = 0; srSnapT = GetTickCount();
    for (i = 1; i <= 40; i++) {
        DWORD grp = b9c8 + i * 0xBC; int best = 0; float bd = 0;
        if (alive[i] != 1) continue;
        for (j = 1; j <= 40; j++) {
            float dx, dz, d;
            if (!alive[j] || army[j] == army[i]) continue;
            dx = x[j] - x[i]; dz = z[j] - z[i]; d = dx * dx + dz * dz;
            if (!best || d < bd) { best = j; bd = d; }
        }
        if (best) {
            if (rdw(grp + 0x84) != 3 || rdw(grp + 0x78) != (DWORD)best) { mc_setOrderUnit(grp, 3, (DWORD)best); srOrd++; }
        } else {
            DWORD camp = rdw(base0 + 0x58 + (army[i] ^ 1) * 0x2E8 + 0x78);
            if (camp < 20 && (int)rdw(base0 + 0xDC5BC + camp * 0x2E8 + 0x1E0) != army[i]) {
                if (rdw(grp + 0x84) != 4 || *(volatile BYTE *)(grp + 0xA5) != (BYTE)camp) { mc_setOrderBase(grp, 4, camp); srOrd++; }
            } else if (rdw(grp + 0x84) != 0) { mc_clearOrder(grp); srOrd++; }
        }
        {   DWORD *q = srSnap[srSnapN];
            q[0] = (DWORD)i; q[1] = (DWORD)army[i]; q[2] = (DWORD)best; q[3] = rdw(grp + 0x84); q[4] = rdw(grp + 0x78); q[5] = rdw(grp + 0x88);
            srSnapD[srSnapN] = best ? (float)sqrt(bd) : -1; srSnapN++; }
    }
}
static void sr_status(FILE *f)
{
    DWORD k;
    if (!srOn) return;
    fprintf(f, "[戦場の決まり] (359) 今の戦場 %d、攻め続ける命令を出した %lu 回、再出撃の時間を変えた %lu 回。最後に見た時(%lu ミリ秒前)の武将:\r\n", srStage, srOrd, srRespN, GetTickCount() - srSnapT);
    for (k = 0; k < srSnapN; k++)
        fprintf(f, "  TypeID %2lu 軍 %lu → 狙う TypeID %2lu(距離 %.0f)/ 今の命令 %lu 相手 %lu 段階 %lu\r\n", srSnap[k][0], srSnap[k][1], srSnap[k][2], (double)srSnapD[k], srSnap[k][3], srSnap[k][4], srSnap[k][5]);
}
static void sr_respawn(DWORD base0, int st)
{
    DWORD cf = rdw(g_base + A(0x9C39F4)), now; int t;
    if (!cf) return;
    now = rdw(cf + 0x44);
    for (t = 0; t < 42; t++) {
        volatile LONG *p = (volatile LONG *)(base0 + 0x7DE2C + t * 0x138 + 0x14);
        LONG v = *p; int a, sec;
        if (v == -1) { srSet[t] = -1; continue; }
        if (srSet[t] != -1) { if (v != srSet[t]) srSet[t] = v; continue; }   /* もう決めた(ゲームが延ばした分はそのまま) */
        a = (int)rdw(base0 + 0x628 + t * 0x1BC + 0x40);
        sec = srResp[st][a == 0 ? 0 : 1];
        if (sec < 0) { srSet[t] = v; if (srLogN++ < 20) mod_log("[戦場の決まり] (354) TypeID %d(軍 %d)の再出撃: ゲームのまま %.1f 秒後", t, a, (double)(v - (LONG)now) / 60.0); continue; }
        srSet[t] = (LONG)(now + (DWORD)sec * 60);
        *p = srSet[t]; srRespN++;
        if (srLogN++ < 20) mod_log("[戦場の決まり] (354) TypeID %d(軍 %d)の再出撃: ゲームは %.1f 秒後 → %d 秒後", t, a, (double)(v - (LONG)now) / 60.0, sec);
    }
}
/* (362) 軍の AI の秘計の決め方 +786BA0: 経過フレーム < [9D0D60]+0x140 ÷ 1000 × 60 なら 印 0x15(序盤)、それ以外 0x16(後半)を
   秘計の定義 +0x48(32 ビット)で見て、印の無い秘計は選ばない。大規模秘計 64〜77 は 0x15 か 0x16 のどちらか。LargeStratagemAfterSec で 境目の秒を変える */
DWORD __cdecl ls_thr(DWORD edx)
{
    DWORD r = lsAfter >= 0 ? (DWORD)lsAfter * 60 : edx, cf = rdw(g_base + A(0x9C39F4));
    lsGame = edx;
    if (cf) lsCalls[rdw(cf + 0x44) < r ? 0 : 1]++;
    if (!lsLogged) {
        DWORD tb = rdw(g_base + A(0x9C3BD4)); int k; char b[512]; int n = 0;
        lsLogged = 1;
        b[0] = 0;
        if (tb && !IsBadReadPtr((void *)(tb + 64 * 0x76), 14 * 0x76))
            for (k = 64; k <= 77; k++) { DWORD fl = rdw(tb + k * 0x76 + 0x48); n += snprintf(b + n, sizeof(b) - n, " %d:%s", k, (fl & 0x200000) && (fl & 0x400000) ? "両方" : (fl & 0x200000) ? "序盤" : (fl & 0x400000) ? "後半" : "無し"); }
        mod_log("[大規模秘計の時間] (362) 序盤 / 後半の境目 ゲーム %lu 秒 → %lu 秒。秘計ごと:%s", edx / 60, r / 60, b);
    }
    return r;
}
void __cdecl ls_pick(DWORD id)   /* (363) 軍の AI が選んだ秘計(+786F9D、[esp+0x28]) */
{
    DWORD cf = rdw(g_base + A(0x9C39F4));
    if (id > 0x6F) return;
    lsPickN++;
    if (lsPickN <= 60) mod_log("[大規模秘計の時間] (363) 軍の AI が秘計 %lu を選んだ(経過 %lu 秒、間隔 ゲーム %lu 秒)", id, cf ? rdw(cf + 0x44) / 60 : 0, lsGameIvOut);
}
/* (363) 曲を鳴らす +32D720(stdcall: [esp+4] = 表、[esp+8] = 曲)の入口。sp = 入口の esp。
   戦場の曲の 3 つの呼び出し元(+7214DE 命令 0xAA / +721827 命令 0xA0 / +721AAA 途中から)で、曲選びが「初期設定曲」なら Bgm番号 の曲に */
void __cdecl bgm_play(DWORD *sp)
{
    DWORD ret = sp[0] - g_base, song = sp[2], o = rdw(g_base + A(0x9C3DA4)); int st = -1, k = -1;
    if (ret == A(0x7214DE)) k = 0; else if (ret == A(0x721827)) k = 1; else if (ret == A(0x721AAA)) k = 2;
    if (k >= 0 || bgProbe) st = sr_curStage();
    if (bgProbe && bgLogN < 200) {
        DWORD c[4]; int n = 0, i;
        for (i = 1; i < 64 && n < 4; i++) { DWORD v = sp[i] - g_base; if (v > 0x1000 && v < 0x880000 && i != 2) c[n++] = v; }
        bgLogN++;
        mod_log("[曲の調べ] (363) 鳴らす 曲 %lu、呼び出し元 +%lX(+%lX +%lX +%lX)、戦場 %d、曲選び %lu", song, ret, n > 1 ? c[1] : 0, n > 2 ? c[2] : 0, n > 3 ? c[3] : 0, st, o ? rdw(o + 0x88) : 0xFFFFFFFF);
    }
    (void)k;   /* (365) 書き換えは 曲を決める所(bgm_song)で。ここで引数だけ変えても ゲームは元の曲(+0x8C)を鳴らし直していた */
}
/* (365) 戦場の曲を決める 3 か所(+7217C4 命令 0xA0 / +72145B 命令 0xAA / +721A3E 途中から [esi+0x340])で 曲を Bgm番号 に */
DWORD __cdecl bgm_song(DWORD song, DWORD kind)
{
    DWORD o = rdw(g_base + A(0x9C3DA4)); int st;
    if (!sbOn || song > 0x351) return song;
    if (o && rdw(o + 0x88) <= 0x351) return song;
    st = sr_curStage();
    if (st < 0 || st >= 180 || !sbSong[st]) return song;
    if (song == 59 || song == 60 || song == 61 || song == 66 || song == (DWORD)(sbSong[st] - 1)) return song;
    sbgCnt++;
    if (sbgCnt <= 30) mod_log("[戦場の曲] (365) 戦場 %d: 曲 %lu → %d(%s)", st, song, sbSong[st] - 1, kind == 0 ? "命令 0xA0" : kind == 1 ? "命令 0xAA" : "途中から");
    return (DWORD)(sbSong[st] - 1);
}
void __cdecl bgm_obj(DWORD obj)
{
    DWORD v;
    if (!sbOn || obj < 0x10000 || IsBadWritePtr((void *)(obj + 0x340), 4)) return;
    v = rdw(obj + 0x340);
    if (v <= 0x351) *(volatile DWORD *)(obj + 0x340) = bgm_song(v, 2);
}
/* (363) 曲名 +5AD940(eax = 曲)の調べ */
void __cdecl bgm_nameProbe(DWORD song, DWORD ret)
{
    static DWORD seen[64][2]; int i;
    if (!bgProbe) return;
    for (i = 0; i < 64; i++) { if (seen[i][0] == song + 1 && seen[i][1] == ret) return; if (!seen[i][0]) { seen[i][0] = song + 1; seen[i][1] = ret; break; } }
    if (i >= 64 || bnLogN++ > 60) return;
    mod_log("[曲の調べ] (363) 曲名 曲 %ld、呼び出し元 +%lX、戦場 %d", (long)song, ret - g_base, sr_curStage());
}
/* (362) 戦場の曲: イベントの命令 0xA0(+721760、esi = 命令の記録、+4 = 曲)・0xAA(+7213F0、eax = 記録)が 曲を鳴らす前に、
   曲選びが「初期設定曲」([9C3DA4]+0x88 > 0x351)で この戦場に Bgm番号 が有れば 記録の曲を書き換える(勝利・敗北など 59〜61・66 はそのまま) */
void __cdecl sb_cmd(DWORD rec, DWORD kind)
{
    DWORD o = rdw(g_base + A(0x9C3DA4)), song; int st;
    if (!sbOn || rec < 0x10000 || IsBadReadPtr((void *)rec, 8)) return;
    if (o && rdw(o + 0x88) <= 0x351) return;
    st = sr_curStage();
    song = rdw(rec + 4);
    if (st < 0 || st >= 180 || !sbSong[st] || song == 59 || song == 60 || song == 61 || song == 66) return;
    if (song != (DWORD)(sbSong[st] - 1)) {
        DWORD old;
        if (VirtualProtect((void *)(rec + 4), 4, PAGE_READWRITE, &old)) { *(volatile DWORD *)(rec + 4) = (DWORD)(sbSong[st] - 1); VirtualProtect((void *)(rec + 4), 4, old, &old); }

    }
}
static void sr_tick(void)
{
    static LONGLONG prev; LARGE_INTEGER q; double dt; DWORD base0; int st;
    if (!srOn) return;
    QueryPerformanceCounter(&q);
    dt = prev && fwFreq ? (double)(q.QuadPart - prev) / (double)fwFreq : 0; prev = q.QuadPart;
    if (dt < 0 || dt > 0.25) dt = 0;
    base0 = rdw(L_9C39E0);
    st = wx_in_battle() && base0 && !IsBadReadPtr((void *)(base0 + 0x7DE2C), 42 * 0x138) ? sr_curStage() : -1;
    if (st != srStage) {
        srStage = st; srSec = 0; srNextAt = 2.0; srLogN = 0; { int t; for (t = 0; t < 42; t++) srSet[t] = -1; }
        if (st >= 0 && (srNoDef[st] || srAssault[st] || srResp[st][0] >= 0 || srResp[st][1] >= 0))
            mod_log("[戦場の決まり] (354) 戦場 %d: 本陣を守らない %d / 攻め続ける %d / 再出撃 味方 %d 秒・敵 %d 秒(-1 = ゲームのまま)", st, srNoDef[st], srAssault[st], srResp[st][0], srResp[st][1]);
    }
    srNoDefNow = st >= 0 && srNoDef[st];
    if (st < 0) return;
    srSec += dt;
    if (srNoDef[st] || srAssault[st] || srResp[st][0] >= 0 || srResp[st][1] >= 0) sr_respawn(base0, st);
    if (srAssault[st] && srSec >= srNextAt && !(raidArmed && raid_now())) { srNextAt = srSec + srIv; sr_assault(base0); }
}

/* ================= (355) 動きのパックの表の拡張 =================
   読み込みの記録 R(= モデルの管理 [9C3A6C] + 0x70)の 表 1(R+0、16 バイト × 90 件: +4 使っている数、+8 番号)は
   動きのパック(番号 < 0x511)の 使っている数を数えるだけの表(データは [9C3A70]+0x4D0 の 番号で引く置き場)。90 件で 12〜14 体が限度だった。
   登録 +5D9A60 / 外す +5D99D0(どちらも edi = R、[esp+4] = 番号、ret 4、al = 1 で 新しく入れた / 外し終えた)を 置き換え、
   使っている数は DLL の配列(番号ごと)で数える。登録済みかの印 R+0x3D90(番号 >> 6 ごとに 64 ビット、1344 番まで)はゲームと同じく立てる・消す
   (ほかの所 +7D0E30 などが印を見る。全部消す +5D2A10 / 初期化 +5D9B00 は印も消すので、印が無ければ 新しい扱いにする)。
   件数の上限 = LoadTableSize。読めるかの判断(hk_ltWait)は 上限 − 印の数 を 空きとして見る。 */
DWORD ltExtCap, ltExtUsedMax, ltExtBad, ltExtReg, ltExtFull;
static DWORD ltExtR[4]; static WORD ltExtCnt[4][1344];
static int lt_slot(DWORD r)
{
    int i;
    for (i = 0; i < 4; i++) if (ltExtR[i] == r) return i;
    for (i = 0; i < 4; i++) if (!ltExtR[i]) { ltExtR[i] = r; memset(ltExtCnt[i], 0, sizeof(ltExtCnt[i])); return i; }
    return 3;
}
static DWORD lt_used(DWORD r)
{
    DWORD n = 0; int i;
    for (i = 0; i < 0xA8 / 4; i++) { DWORD v = *(volatile DWORD *)(r + 0x3D90 + i * 4); while (v) { v &= v - 1; n++; } }
    return n;
}
DWORD __cdecl lt_free(DWORD mgr)
{
    DWORD u = lt_used(mgr + 0x70);
    if (u > ltExtUsedMax) ltExtUsedMax = u;
    return u >= ltExtCap ? 0 : ltExtCap - u;
}
DWORD __cdecl lt_reg(DWORD r, DWORD id)
{
    volatile DWORD *w; DWORD bit; int k;
    if (id >= 1344) { ltExtBad++; return 0; }
    w = (volatile DWORD *)(r + 0x3D90 + (id >> 5) * 4); bit = 1u << (id & 31);
    k = lt_slot(r);
    if (*w & bit) { if (ltExtCnt[k][id] < 0xFFFF) ltExtCnt[k][id]++; if (!ltExtCnt[k][id]) ltExtCnt[k][id] = 1; return 0; }
    if (lt_used(r) >= ltExtCap) { ltExtFull++; return 0; }   /* 満杯(ゲームの守り +5D9ADB と同じく 失敗) */
    *w |= bit; ltExtCnt[k][id] = 1; ltExtReg++;
    { DWORD u = lt_used(r); if (u > ltExtUsedMax) ltExtUsedMax = u; }
    return 1;
}
DWORD __cdecl lt_unreg(DWORD r, DWORD id)
{
    volatile DWORD *w; DWORD bit; int k;
    if (id >= 1344) return 0;
    w = (volatile DWORD *)(r + 0x3D90 + (id >> 5) * 4); bit = 1u << (id & 31);
    if (!(*w & bit)) return 0;
    k = lt_slot(r);
    if (ltExtCnt[k][id] > 1) { ltExtCnt[k][id]--; return 0; }
    ltExtCnt[k][id] = 0; *w &= ~bit;
    return 1;
}

/* ================= (356) [Mod] DamageProbe: 武将どうしのダメージの調べ =================
   HP の増減 +6E78E0(hk_hpDmg の終わり、eax = 参加者の番号、量 = 実際に引く量)で、当たりの処理(hitCur、+0x60 = 当てた側の体)から当てた側を探し、
   当てた側も受けた側も 武将の本体(参加者 +0x0C = 0、TypeID 1〜10・21〜40)なら 人ごとに 与えた / 受けた を足す。最初の 150 回は mod_log に 1 行ずつ。 */
static DWORD dpLastBody, dpLastIdx = 0xFFFF, dpN, dpNoAtk, dpLog;
static double dpDealt[0x938], dpTaken[0x938]; static DWORD dpHits[0x938], dpGot[0x938], dpBig[0x938];
static float dpBigV[0x938];
static double dpTk[3][0x938]; static DWORD dpTn[3][0x938]; static float dpTmax[3][0x938]; static DWORD dpLogU, dpLogBig;   /* (357) 受けた側ごと: 0 武将から / 1 兵などから / 2 当てた側が分からない */
static int dp_off(DWORD base0, DWORD idx, DWORD *tid, DWORD *per)
{
    DWORD p = base0 + 0x75B80 + idx * 0x38, m6 = rdw(p + 8), t;
    if (rdw(p + 0x0C) != 0 || m6 >= 600) return 0;
    t = rdw(base0 + 0x1B7C0 + m6 * 0x268 + 0x44);
    if (!((t >= 1 && t <= 10) || (t >= 21 && t <= 40))) return 0;
    *tid = t; *per = rdw(base0 + 0x1B7C0 + m6 * 0x268 + 0x30);
    return *per <= 0x937;
}
static const char *dp_kind(DWORD per, DWORD *rec, int *lv)
{
    DWORD ptab = rdw(g_base + A(0x9C3BDC)), recs = rdw(g_base + A(0x9C3B8C)), r;
    *rec = 0xFFFF; *lv = 0;
    if (!ptab) return "?";
    r = *(volatile WORD *)(ptab + per * 0x48 + 0x30); *rec = r;
    if (r <= 0x836 && recs) *lv = *(volatile BYTE *)(recs + r * 0xD4 + 0x63) + 1;
    return r <= 0x52 ? "無双" : (r >= 0x64 && r <= 0x345) ? "汎用" : r >= 0x352 && r <= 0x836 ? "エディット" : "他";
}
void __cdecl dmg_probe(DWORD idx, float *pd)
{
    DWORD hc = hitCur, body, b9, base0, tab, ut, i, a = 0xFFFF, ttid, tper, atid, aper;
    float dv = -*pd;
    float mx0;
    int cls;
    if ((!dpProbe && !dkOn && !adOn) || dv <= 0 || idx >= 150) return;
    base0 = rdw(g_base + A(0x9C39E0)); b9 = rdw(g_base + A(0x9C39C8)); tab = rdw(g_base + A(0x9C3A28));
    if (!base0 || !b9 || !tab) return;
    if (adOn) {   /* (365) [ADSC] 当てた側(AI)の TypeID の倍率。受けた側は誰でも */
        DWORD hb = 0, aa = 0xFFFF, pt = rdw(g_base + A(0x9C39E4)), u0 = b9 + 0x237F8, k;
        if (hc && !IsBadReadPtr((void *)hc, 0x64)) hb = rdw(hc + 0x60);
        if (hb) {
            if (hb == dpLastBody && dpLastIdx < 150) aa = dpLastIdx;
            else for (k = 0; k < 150; k++) { DWORD h = rdw(u0 + k * 0xE8 + 0x7C); if (h < 0x2000 && rdw(tab + h * 4 + 0xDC) == hb) { aa = k; break; } }
            if (aa < 150) { dpLastBody = hb; dpLastIdx = aa; }
        }
        if (aa < 150 && aa != idx && !(pt && rdw(pt + 0x110) == aa)) {
            DWORD m6 = rdw(base0 + 0x75B80 + aa * 0x38 + 8), at = m6 < 600 ? rdw(base0 + 0x1B7C0 + m6 * 0x268 + 0x44) : 0xFFFF;
            if (at < 256) {
                DWORD vr = base0 + 0x75B80 + idx * 0x38, vm = rdw(vr + 8), vt = vm < 600 ? rdw(base0 + 0x1B7C0 + vm * 0x268 + 0x44) : 0xFFFF;
                int vc = (pt && rdw(pt + 0x110) == idx) ? 0 : (rdw(vr + 0x0C) == 0 && vt < 70) ? 1 : 2;   /* 本体で TypeID < 70 = 武将、随伴・兵長・兵 = 2 */
                if (adMul[at][vc] != 1.0f) { *pd *= adMul[at][vc]; dv = -*pd; adCnt[vc]++; }
            }
        } else if (aa < 150 && aa != idx && (abOn & 0xFF) && pt && rdw(pt + 0x110) == aa && (cfg.abDmg[0] != 1.0f || cfg.abDmg[1] != 1.0f)) {   /* (386) オートバトル中のプレイヤー */
            DWORD vr = base0 + 0x75B80 + idx * 0x38, vm = rdw(vr + 8), vt = vm < 600 ? rdw(base0 + 0x1B7C0 + vm * 0x268 + 0x44) : 0xFFFF;
            int vc = (rdw(vr + 0x0C) == 0 && vt < 70) ? 0 : 1;
            *pd *= cfg.abDmg[vc]; dv = -*pd; abDmgCnt[vc]++;
        }
    }
    if (!dpProbe && !dkOn) return;
    if (!dp_off(base0, idx, &ttid, &tper)) return;
    mx0 = *(volatile float *)(base0 + 0x75B80 + idx * 0x38 + 0x1C);
    body = 0;
    if (hc && !IsBadReadPtr((void *)hc, 0x64)) body = rdw(hc + 0x60);
    ut = b9 + 0x237F8;
    if (body) {
        if (body == dpLastBody && dpLastIdx < 150) a = dpLastIdx;
        else for (i = 0; i < 150; i++) { DWORD h = rdw(ut + i * 0xE8 + 0x7C); if (h < 0x2000 && rdw(tab + h * 4 + 0xDC) == body) { a = i; break; } }
        if (a < 150) { dpLastBody = body; dpLastIdx = a; }
    }
    cls = a >= 150 ? 2 : (dp_off(base0, a, &atid, &aper) ? 0 : 1);
    if (a == idx) return;
    if (dkOn && cls == 0) {   /* (358) AI の武将(プレイヤー以外)からの当たり: 受けた側の種類で倍率 */
        DWORD pt = rdw(g_base + A(0x9C39E4)), rr = 0xFFFF; int ll, kk;
        if (!pt || rdw(pt + 0x110) != a) {
            dp_kind(tper, &rr, &ll);
            kk = rr <= 0x52 ? 0 : (rr >= 0x64 && rr <= 0x345) ? 1 : (rr >= 0x352 && rr <= 0x836) ? 2 : -1;
            if (kk >= 0 && dkMul[kk] != 1.0f) { *pd *= dkMul[kk]; dv = -*pd; dkCnt[kk]++; }
        }
    }
    if (!dpProbe) return;
    dpTk[cls][tper] += dv; dpTn[cls][tper]++; if (dv > dpTmax[cls][tper]) dpTmax[cls][tper] = dv;
    if (cls != 0) {   /* (357) 武将以外から・当てた側が分からない当たり */
        if (cls == 2) dpNoAtk++;
        if ((cls == 2 && dpLogU < 60) || (mx0 > 0 && dv >= mx0 * 0.08f && dpLogBig < 60)) {
            DWORD rr; int ll; const char *kk = dp_kind(tper, &rr, &ll);
            if (cls == 2) dpLogU++; else dpLogBig++;
            mod_log("[ダメージの調べ] (357) %s → TypeID %lu(人 %lu %s 軍 %lu): %.0f(最大 %.0f の %.1f%%)当たりの情報 %s",
                    cls == 2 ? "当てた側が分からない" : "兵など", ttid, tper, kk, rdw(base0 + 0x628 + ttid * 0x1BC + 0x40), dv, mx0, mx0 > 0 ? dv * 100.0 / mx0 : 0.0,
                    !hc ? "無し" : !body ? "体なし" : "体あり");
        }
        return;
    }
    dpN++; dpDealt[aper] += dv; dpHits[aper]++; dpTaken[tper] += dv; dpGot[tper]++;
    if (dv > dpBigV[aper]) { dpBigV[aper] = dv; dpBig[aper] = tper; }
    if (dpLog < 150) {
        DWORD ptab = rdw(g_base + A(0x9C3BDC)), ar, tr; int al, tl;
        const char *ak = dp_kind(aper, &ar, &al), *tk = dp_kind(tper, &tr, &tl);
        float hp = *(volatile float *)(base0 + 0x75B80 + idx * 0x38 + 0x14), mx = *(volatile float *)(base0 + 0x75B80 + idx * 0x38 + 0x1C);
        dpLog++;
        if (dpLog > 40 && !(mx > 0 && dv >= mx * 0.08f)) { dpLog--; goto dp_done; }   /* (357) 41 回目からは 大きい一撃(最大HP の 8% 以上)だけ */
        mod_log("[ダメージの調べ] (356) TypeID %lu(人 %lu %s Lv%d 攻撃 %d 軍 %lu)→ TypeID %lu(人 %lu %s Lv%d 防御 %d 軍 %lu): %.0f(残り %.0f / 最大 %.0f = %.1f%%)",
                atid, aper, ak, al, ptab ? *(volatile short *)(ptab + aper * 0x48 + 0x1E) : 0, rdw(base0 + 0x628 + atid * 0x1BC + 0x40),
                ttid, tper, tk, tl, ptab ? *(volatile short *)(ptab + tper * 0x48 + 0x20) : 0, rdw(base0 + 0x628 + ttid * 0x1BC + 0x40),
                dv, hp, mx, mx > 0 ? dv * 100.0 / mx : 0.0);
    }
dp_done:;
}
static void dp_status(FILE *f)
{
    DWORD ptab = rdw(g_base + A(0x9C3BDC)), base0 = rdw(g_base + A(0x9C39E0)), p; int n = 0;
    if (adOn) fprintf(f, "[ADSC] (366) AI が与えるダメージに倍率を掛けた回数 プレイヤーへ %lu / 武将へ %lu / 兵・兵長へ %lu / (386) オートバトル中のプレイヤー 武将へ %lu / 兵・兵長へ %lu\r\n", adCnt[0], adCnt[1], adCnt[2], abDmgCnt[0], abDmgCnt[1]);
    if (dkOn) fprintf(f, "[武将の受けるダメージ] (358) 倍率を掛けた回数 無双 %lu(×%.2f)/ 汎用 %lu(×%.2f)/ エディット %lu(×%.2f)\r\n", dkCnt[0], dkMul[0], dkCnt[1], dkMul[1], dkCnt[2], dkMul[2]);
    if (!dpProbe) return;
    fprintf(f, "[ダメージの調べ] (356) 武将どうしの当たり %lu 回(当てた側が分からない %lu 回)。人ごと(能力は人の表、最大HP は戦場に居る時):\r\n", dpN, dpNoAtk);
    for (p = 0; p <= 0x937 && n < 80; p++) {
        DWORD rec; int lv; const char *k; float mx = 0; DWORD i;
        if (!dpHits[p] && !dpGot[p] && !dpTn[1][p] && !dpTn[2][p]) continue;
        k = dp_kind(p, &rec, &lv);
        if (base0) for (i = 0; i < 150; i++) { DWORD q = base0 + 0x75B80 + i * 0x38, m6 = rdw(q + 8); if (rdw(q + 0x0C) == 0 && m6 < 600 && rdw(base0 + 0x1B7C0 + m6 * 0x268 + 0x30) == p) { mx = *(volatile float *)(q + 0x1C); break; } }
        fprintf(f, "  人 %4lu %-10s Lv%2d 体力 %4d 攻撃 %4d 防御 %4d 最大HP %6.0f | 与えた %8.0f(%lu 回、平均 %.0f、最大 %.0f → 人 %lu)\r\n"
                   "        受けた: 武将から %.0f(%lu 回、平均 %.0f、最大 %.0f)/ 兵などから %.0f(%lu 回、平均 %.0f、最大 %.0f)/ 分からない %.0f(%lu 回、平均 %.0f、最大 %.0f)\r\n",
                p, k, lv, ptab ? *(volatile short *)(ptab + p * 0x48 + 0x22) : 0, ptab ? *(volatile short *)(ptab + p * 0x48 + 0x1E) : 0, ptab ? *(volatile short *)(ptab + p * 0x48 + 0x20) : 0, mx,
                dpDealt[p], dpHits[p], dpHits[p] ? dpDealt[p] / dpHits[p] : 0.0, dpBigV[p], dpBig[p],
                dpTk[0][p], dpTn[0][p], dpTn[0][p] ? dpTk[0][p] / dpTn[0][p] : 0.0, dpTmax[0][p],
                dpTk[1][p], dpTn[1][p], dpTn[1][p] ? dpTk[1][p] / dpTn[1][p] : 0.0, dpTmax[1][p],
                dpTk[2][p], dpTn[2][p], dpTn[2][p] ? dpTk[2][p] / dpTn[2][p] : 0.0, dpTmax[2][p]);
        n++;
    }
}
void __cdecl fw_stat(void)
{
    if (navDumpOn) nav_dump();
    if (mePosKey || meShow) mapedit_tick();
    if (hudKey) hud_scanTick();   /* (381) */
    LARGE_INTEGER n;
    double ms;
    if (!fwFreq) { LARGE_INTEGER f; QueryPerformanceFrequency(&f); fwFreq = f.QuadPart; }
    QueryPerformanceCounter(&n);
    if (lpOn) { static DWORD lpT; if (GetTickCount() - lpT > 2000) { lpT = GetTickCount(); lp_flush(); } }   /* (311) */
    if (fwPrev) {
        ms = (double)(n.QuadPart - fwPrev) * 1000.0 / (double)fwFreq;
        if (ms < 1000.0) {
            fwN++; fwSum += ms; if (ms > fwMax) fwMax = ms;
            if (ms > 20.0) fwOver20++;
            if (ms > 34.0) fwOver34++;
            if (ms > 50.0) fwOver50++;
        }
    }
    fwPrev = n.QuadPart;
    wx_tick();
    rn_tick();   /* (288) */
    raid_tick();   /* (347) */
    sr_tick();   /* (354) */
    if (roamProbe) {   /* (361) 遊撃・拠点の部隊(TypeID 41〜255)の部隊 +0x90 bit0 が立った・消えた時刻 */
        static LONGLONG pq; LARGE_INTEGER q; DWORD b9 = rdw(g_base + A(0x9C39C8)), t; int in = wx_in_battle();
        QueryPerformanceCounter(&q);
        if (!in) { roamSec = 0; memset(roamAct, 0, sizeof(roamAct)); pq = 0; }
        else {
            if (pq && fwFreq) { double d = (double)(q.QuadPart - pq) / (double)fwFreq; if (d > 0 && d < 0.25) roamSec += d; }
            pq = q.QuadPart;
            if (b9 && roamSec > 1.0) for (t = 200; t < 250; t++) {
                DWORD g = b9 + t * 0xBC; BYTE a = (rdw(g + 0x90) & 1) && rdw(g + 0x70) == t;
                if (a != roamAct[t]) {
                    if (roamLogN < 200) { roamLogN++; mod_log("[遊撃の調べ] (361) 戦闘 %.0f 秒: 部隊 TypeID %lu が %s(軍 %ld)", roamSec, t, a ? "出た" : "消えた", (long)rdw(rdw(L_9C39E0) + 0x628 + (t < 0xFA ? t : 0) * 0x1BC + 0x40)); }
                    roamAct[t] = a;
                }
            }
        }
    }
    if (lvQn) lv_flush();   /* (298) */
}
void __stdcall fw_wait(LONGLONG *last, int frames)
{
    static int inited;
    LARGE_INTEGER n;
    LONGLONG per, target, spin, rem;
    if (!inited) { inited = 1; timeBeginPeriod(1); if (!fwFreq) { LARGE_INTEGER f; QueryPerformanceFrequency(&f); fwFreq = f.QuadPart; } }
    if (frames < 1) frames = 1;
    if (frames > 4) frames = 4;
    per = fwFreq * frames / 60;
    target = *last + per;
    spin = (LONGLONG)(cfg.fwSpinMs * (double)fwFreq / 1000.0);
    for (;;) {
        QueryPerformanceCounter(&n);
        rem = target - n.QuadPart;
        if (rem <= 0) break;
        if (rem > spin) Sleep(1);
        else YieldProcessor();
    }
    /* 間に合った(1 フレーム未満の遅れ)なら目標の時刻を、大きく遅れたら今の時刻を次の基準に(遅れを取り戻すために速くしない) */
    *last = (n.QuadPart - target < fwFreq / 60) ? target : n.QuadPart;
}

/* (157) 戦場の環境の調べ: 番号を決めた所(型・番号・すぐか・呼んだ場所)と、今の時間・天候の番号 */
#define EV_N 48
static struct { DWORD t, id, imm, ret; char name[40]; } evLog[EV_N];
static volatile LONG evN;
void __cdecl env_log(DWORD obj, DWORD ret, DWORD id, DWORD imm)
{
    LONG i = InterlockedIncrement(&evN) - 1;
    i %= EV_N;
    evLog[i].t = GetTickCount(); evLog[i].id = id; evLog[i].imm = imm & 0xFF; evLog[i].ret = ret - g_base;
    rtti_name(obj, evLog[i].name, sizeof(evLog[i].name));
}
static void env_status(FILE *f)
{
    DWORD mgr = rdw(g_base + A(0x9C3DE8)), cur, k;
    LONG j, n = evN < EV_N ? evN : EV_N, st = evN < EV_N ? 0 : evN % EV_N;
    fprintf(f, "[戦場の環境の調べ] 管理 %08lX", mgr);
    if (mgr) {
        cur = rdw(mgr + 0xC0);
        fprintf(f, " 今の枠 %lu", cur);
        for (k = 0; k < 4; k++) {
            DWORD env = rdw(mgr + k * 0x24 + 0x10), tc, wc;
            if (!env) continue;
            tc = rdw(env + 0x14); wc = rdw(env + 0x18);
            fprintf(f, " | 枠%lu 環境 %08lX 時間[%ld→%ld 待ち%ld 変化%ld] 天候[%ld→%ld 待ち%ld 変化%ld]", k, env,
                    tc ? (long)rdw(tc + 4) : -9, tc ? (long)rdw(tc + 8) : -9, tc ? (long)rdw(tc + 0xC) : -9, tc ? (long)rdw(tc + 0x10) : -9,
                    wc ? (long)rdw(wc + 4) : -9, wc ? (long)rdw(wc + 8) : -9, wc ? (long)rdw(wc + 0xC) : -9, wc ? (long)rdw(wc + 0x10) : -9);
        }
    }
    fprintf(f, "\r\n  番号を決めた所 %ld 件(古い順、何秒前 / 型 / 番号 / すぐ / 呼んだ場所):\r\n", evN);
    for (j = 0; j < n; j++) {
        LONG k2 = (st + j) % EV_N;
        fprintf(f, "  %lu 秒前 %s 番号 %ld すぐ %lu ← +%06lX\r\n", (GetTickCount() - evLog[k2].t) / 1000, evLog[k2].name, (long)evLog[k2].id, evLog[k2].imm, evLog[k2].ret);
    }
}

/* (158) 天候と昼夜を時間で変える(毎フレーム、フレームの待ちの所 = ゲームの主の流れから呼ぶ)
   天候: 祭壇の秘計と同じく [ [9C39F4] + 0x58 ] = 天候の種類(0 晴 / 1 雨 / 4 雪 …)にして +2FD2A0(種類) で見た目を変える。
   昼夜: +2FF390(EAX = 組 0〜11、ECX = 環境の物)。組 = (夜なら 6) + 天候の明るさ(0〜2)。時間の番号 1 = 昼、3 = 夜。 */
extern void __cdecl wx_preset_call(DWORD fn, DWORD env, DWORD preset);
typedef DWORD (__cdecl *GetEnvFn)(void);
typedef void (__cdecl *ApplyWxFn)(int kind);
static DWORD wxLastEnv, wxRnd = 12345;
static double wxSec, wxNextWx, wxNextDn;
static LONGLONG wxPrevQ;
static LONG wxSetCnt, wxDnCnt; static int wxLastKind = -1, wxLastTime = -1;
#define WK_N 24
static struct { DWORD t; int from, to, by; } wkLog[WK_N];   /* by: 0 = ゲーム(祭壇など)、1 = この mod */
static LONG wkN;
static void wk_add(int from, int to, int by) { LONG i = (wkN++) % WK_N; wkLog[i].t = GetTickCount(); wkLog[i].from = from; wkLog[i].to = to; wkLog[i].by = by; }
static int wx_in_battle(void)
{
    DWORD pt = rdw(g_base + A(0x9C39E4)), tbl = rdw(g_base + A(0x9C39C8)), p1;
    if (!pt || !tbl) return 0;
    p1 = rdw(pt + 0x110);
    if (p1 >= 150) return 0;
    return (*(volatile BYTE *)(tbl + 0x237F8 + p1 * 0xE8 + 0xD0) & 1) != 0;
}
static void wx_tick(void)
{
    LARGE_INTEGER n;
    DWORD env, bab, tc, wc;
    double dt;
    int kind, tim, lig;
    if (!cfg.wxOn && !cfg.envProbe) return;
    QueryPerformanceCounter(&n);
    dt = wxPrevQ && fwFreq ? (double)(n.QuadPart - wxPrevQ) / (double)fwFreq : 0.0;
    wxPrevQ = n.QuadPart;
    if (!wx_in_battle()) { wxLastEnv = 0; return; }
    env = ((GetEnvFn)(g_base + A(0x2ED4F0)))();
    bab = rdw(g_base + A(0x9C39F4));
    if (!env || !bab || IsBadReadPtr((void *)env, 0x20)) return;
    tc = rdw(env + 0x14); wc = rdw(env + 0x18);
    if (!tc || !wc) return;
    kind = (int)rdw(bab + 0x58); tim = (int)rdw(tc + 4); lig = (int)rdw(wc + 4);
    if (env != wxLastEnv) {   /* 新しい戦闘 */
        wxLastEnv = env; wxSec = 0; wxNextWx = cfg.wxMin * 60.0; wxNextDn = cfg.dnMin * 60.0;
        wxLastKind = kind; wxLastTime = tim;
        wxRnd ^= GetTickCount();
        return;
    }
    if (kind != wxLastKind) { wk_add(wxLastKind, kind, 0); wxLastKind = kind; }
    wxLastTime = tim;
    if (!cfg.wxOn) return;
    if (dt > 0 && dt < 0.25) wxSec += dt;   /* ロードなどの長い止まりは数えない */
    if (cfg.wxMin > 0 && wxSec >= wxNextWx) {
        int tot = cfg.wxPct[0] + cfg.wxPct[1] + cfg.wxPct[2] + cfg.wxPct[3] + cfg.wxPct[4] + cfg.wxPct[5], r, q, nk;
        wxNextWx += cfg.wxMin * 60.0;
        wxRnd = wxRnd * 1103515245u + 12345u;
        r = (int)((wxRnd >> 8) % (DWORD)(tot > 0 ? tot : 1));
        for (q = 0; q < 5 && r >= cfg.wxPct[q]; q++) r -= cfg.wxPct[q];
        nk = cfg.wxKind[q];
        if (nk != kind) {
            *(volatile DWORD *)(bab + 0x58) = (DWORD)nk;
            ((ApplyWxFn)(g_base + A(0x2FD2A0)))(nk);
            wk_add(kind, nk, 1); wxLastKind = nk; wxSetCnt++;
        }
    }
    if (cfg.dnMin > 0 && wxSec >= wxNextDn) {
        int night = (tim == 3 || tim == cfg.wxNightId) && tim != cfg.wxDayId ? 0 : 1, nt = night ? 3 : 1, ps;   /* 次が夜か */
        wxNextDn += cfg.dnMin * 60.0;
        if (lig < 0 || lig > 2) lig = 0;
        ps = (nt == 3 ? 6 : 0) + lig;
        wx_preset_call(g_base + A(0x2FF390), env, (DWORD)ps);
        {   /* (159) 試験: 昼・夜の時間の番号を 1 / 3 以外(0 / 2)にする時は、時間の物に直接その番号を入れる */
            int want = night ? cfg.wxNightId : cfg.wxDayId;
            if (want != nt) {
                typedef BYTE (__attribute__((thiscall)) *SetIdFn)(DWORD self, int id, int imm);
                DWORD vt = rdw(tc);
                if (vt && rdw(vt + 0xC)) ((SetIdFn)rdw(vt + 0xC))(tc, want, 1);
            }
        }
        kind = (int)rdw(bab + 0x58);
        if (kind >= 0 && kind <= 20) ((ApplyWxFn)(g_base + A(0x2FD2A0)))(kind);   /* 雨・雪の粒などを今の天候に合わせ直す */
        wxDnCnt++;
    }
}
static void wx_status(FILE *f)
{
    LONG j, n = wkN < WK_N ? wkN : WK_N, st = wkN < WK_N ? 0 : wkN % WK_N;
    fprintf(f, "[天候と昼夜] %s。戦闘の経過 %.0f 秒、今の天候の種類 %d / 時間の番号 %d(1 昼 3 夜)。この mod が天候を変えた %ld 回 / 昼夜を切り替えた %ld 回\r\n",
            cfg.wxOn ? "あり" : "なし(調べだけ)", wxSec, wxLastKind, wxLastTime, wxSetCnt, wxDnCnt);
    for (j = 0; j < n; j++) {
        LONG k = (st + j) % WK_N;
        fprintf(f, "  %lu 秒前 天候の種類 %d → %d(%s)\r\n", (GetTickCount() - wkLog[k].t) / 1000, wkLog[k].from, wkLog[k].to, wkLog[k].by ? "この mod" : "ゲーム・祭壇など");
    }
}

/* (160) 被写界深度: dofMul = 使う倍率。切り替えのキーで「設定の値」⇔「ゲーム本来(1)」 */
static volatile LONG dofToggled;
static void dof_apply(void)
{
    double v = dofToggled ? 1.0 : cfg.dofVal;
    dofSkip = 0;   /* (163) 絵の差し替えは使わない(描く命令は後でまとめて出るため効かなかった) */
    dofApMul = (float)v;   /* (163) 絞り × 倍率(0 = ぼかし無し) */
    if (v < 0.0001) v = 0.0001;   /* 0 で割る所があっても困らないよう、ごく小さく */
    dofMul = (float)v;
}
static DWORD WINAPI dof_thread(LPVOID a)
{
    int prev = 0;
    (void)a;
    for (;;) {
        int down;
        Sleep(40);
        down = (GetAsyncKeyState(cfg.dofKey) & 0x8000) != 0;
        if (down && !prev) {
            DWORD pid = 0;
            GetWindowThreadProcessId(GetForegroundWindow(), &pid);
            if (pid == GetCurrentProcessId()) { dofToggled = !dofToggled; dof_apply(); mod_log("[被写界深度] 切り替え: %s", dofToggled ? "ゲーム本来" : "設定の値"); }
        }
        prev = down;
    }
    return 0;
}

/* (208) 空中でやられ続ける対策: 体(本体の物)ごとに 空中でやられている状態(今の動き +0x10 の flags +0 bit10 と +4 bit1)の続いた時間を数え、
   AirEscapeSeconds を超えたら 受身の行(条件 16・15・6 を持つ行)の 16 / 15 / 6 を真にする(6 = プレイヤーの条件なので AI も通れる)。
   AI はその間 ガード(受身のボタン)を押し、受身(動作 104 / 107)に入ったら AirEscapeMusou で空中無双を押す(am_extra) */
/* (209) [Debug] AtkProbe=1: 当たりの処理 +0x38(+6611D0、ecx = 当たりの情報 H)で 攻撃のデータ(ATK の記録)= [[H+0x50]+0x40][[H+0x50]+0x44] を集める。
   当てた側 = [H+0x64](行動の部品 = 体 + 0x130 の見込み)。プレイヤーが当てた物だけ、その時のプレイヤーの動作の番号と 記録の中身 0xA0 バイトを mod_status に */
typedef struct { DWORD ptr, cnt, act, ao, idx; BYTE raw[0xA0]; } AkEnt;
static AkEnt akE[48];
static DWORD akN, akHits, akPl, akSamp[4][3], akSampN, plActNow;
/* (213) 空中攻撃の効果の範囲: (212) の「lp0 bit0 = 空中」は誤り(表の半分に立っていた)。表の個数も戦場ごとに増え、掛け直しで倍率が重なっていた。
   当たった記録ごとに覚える方式に: 当てた側(体)が 0.7 秒以内に空中(動きの flags +0 bit10 と +4 bit1)だった時の記録で、効果の範囲 lp54 / lp56 がある物を
   空中攻撃の記録とみなし、元の値を覚えて倍率を掛ける。値が覚えた倍率の値と違えば(読み直し)今の値を元として掛け直す */
typedef struct { DWORD rec; WORD w0, h0, ws, hs; } AcEnt;
static AcEnt acTab[2048];
static DWORD acN, acReapply, acGround, airBody[256], airT[256];
static void air_mark(DWORD body, DWORD now) { DWORD h = (body >> 4) & 255; airBody[h] = body; airT[h] = now; }
static int air_recent(DWORD body, DWORD now) { DWORD h = (body >> 4) & 255; return airBody[h] == body && now - airT[h] < 700; }
static WORD ac_mul(WORD v, double m) { double r = v * m + 0.5; return (WORD)(r > 65000 ? 65000 : r); }
static void ac_hit(DWORD P, DWORD attBody)
{
    DWORD k, now = GetTickCount();
    WORD w = *(volatile WORD *)(P + 0x54), h = *(volatile WORD *)(P + 0x56);
    for (k = 0; k < acN; k++) if (acTab[k].rec == P) {
        if (w != acTab[k].ws || h != acTab[k].hs) {   /* 読み直された */
            acTab[k].w0 = w; acTab[k].h0 = h; acTab[k].ws = ac_mul(w, acW); acTab[k].hs = ac_mul(h, acH);
            *(volatile WORD *)(P + 0x54) = acTab[k].ws; *(volatile WORD *)(P + 0x56) = acTab[k].hs; acReapply++;
        }
        return;
    }
    if (!w && !h) return;
    if (!attBody || !air_recent(attBody, now)) { acGround++; return; }
    if (acN >= 2048) return;
    acTab[acN].rec = P; acTab[acN].w0 = w; acTab[acN].h0 = h; acTab[acN].ws = ac_mul(w, acW); acTab[acN].hs = ac_mul(h, acH);
    *(volatile WORD *)(P + 0x54) = acTab[acN].ws; *(volatile WORD *)(P + 0x56) = acTab[acN].hs;
    if (acN < 30) mod_log("[空中攻撃の範囲] 記録 %08lX: 横 %u → %u / 縦 %u → %u", P, w, acTab[acN].ws, h, acTab[acN].hs);
    acN++;
}
void __cdecl atk_probe(DWORD hit)
{
    DWORD ao, arr, i, P, att, pt, p1, tbl, units, body = 0, k;
    if ((!apOn && acW == 1.0 && acH == 1.0) || !hit || IsBadReadPtr((void *)hit, 0x68)) return;
    ao = rdw(hit + 0x50);
    if (!ao || IsBadReadPtr((void *)ao, 0x48)) return;
    arr = rdw(ao + 0x40); i = rdw(ao + 0x44);
    if (!arr || i > 512 || IsBadReadPtr((void *)(arr + i * 4), 4)) return;
    P = rdw(arr + i * 4);
    if (!P || IsBadReadPtr((void *)P, 0xA0)) return;
    att = rdw(hit + 0x64);
    if ((acW != 1.0 || acH != 1.0) && att > 0x130) ac_hit(P, att - 0x130);   /* (213) */
    if (!apOn) return;
    akHits++;
    pt = rdw(g_base + A(0x9C39E4)); tbl = rdw(g_base + A(0x9C3A28)); units = rdw(g_base + A(0x9C39C8));
    if (pt && tbl && units && (p1 = rdw(pt + 0x110)) < 150) {
        DWORD si = rdw(units + 0x237F8 + p1 * 0xE8 + 0x7C);
        if (si < 0x96) body = rdw(tbl + 0xDC + si * 4);
    }
    if (akSampN < 4) { akSamp[akSampN][0] = att; akSamp[akSampN][1] = body; akSamp[akSampN][2] = rdw(hit + 0x60); akSampN++; }
    if (!body || (att != body + 0x130 && att != body)) return;
    akPl++;
    for (k = 0; k < akN; k++) if (akE[k].ptr == P) { akE[k].cnt++; akE[k].act = plActNow; return; }
    if (akN >= 48) return;
    akE[akN].ptr = P; akE[akN].cnt = 1; akE[akN].act = plActNow; akE[akN].ao = ao; akE[akN].idx = i;
    memcpy(akE[akN].raw, (void *)P, 0xA0);
    akN++;
}
static void atk_probe_status(FILE *f)
{
    DWORD k, a, b;
    fprintf(f, "[ATK の調べ] (209) 当たり %lu 回、プレイヤーが当てた %lu 回、記録 %lu 個。当てた側の例(H+0x64 / プレイヤーの体 / H+0x60):", akHits, akPl, akN);
    for (k = 0; k < akSampN; k++) fprintf(f, " %08lX/%08lX/%08lX", akSamp[k][0], akSamp[k][1], akSamp[k][2]);
    fprintf(f, "\r\n");
    for (k = 0; k < akN; k++) {
        DWORD P = akE[k].ptr, cand = 0, cid = 0, coff = 0;
        if (mod_lang() == 0) {   /* 日本語版だけ: この記録を含む表の先頭を 大域変数 +9C3000〜+9C4000 から探す(0xA0 刻み) */
            for (a = 0x9C3000; a < 0x9C4000 && !cand; a += 4) {
                DWORD v = rdw(g_base + a), o;
                if (v < 0x10000 || v > P) continue;
                for (o = 0; o <= 0x20; o += 4) if (P >= v + o && (P - v - o) % 0xA0 == 0 && (P - v - o) / 0xA0 < 20000) { cand = a; cid = (P - v - o) / 0xA0; coff = o; break; }
            }
        }
        fprintf(f, "  [ATK %2lu] 記録 %08lX 当たり %lu 回 動作 %lu 物 %08lX[%lu] 表 +%lX(番号 %lu、頭 +%lX)lp54=%u lp56=%u lp65=%u:",
                k, P, akE[k].cnt, akE[k].act, akE[k].ao, akE[k].idx, cand, cid, coff,
                *(WORD *)(akE[k].raw + 0x54), *(WORD *)(akE[k].raw + 0x56), akE[k].raw[0x65]);
        for (b = 0; b < 0xA0; b++) fprintf(f, "%s%02X", (b % 16) ? "" : " ", akE[k].raw[b]);
        fprintf(f, "\r\n");
    }
}
typedef struct { DWORD body, t0, last, ukT, used, obj; } AeEnt;
static AeEnt aeTab[256];
static DWORD aeForce, aeUkemi, aeMusouCnt, aeLongest, aeOtherRow, aeTicks;
static AeEnt *ae_get(DWORD body, int make)
{
    DWORD h = (body >> 4) & 255, k, now = GetTickCount();
    for (k = 0; k < 256; k++) { AeEnt *e = &aeTab[(h + k) & 255]; if (e->body == body) return e; if (!e->body) break; }
    if (!make) return NULL;
    for (k = 0; k < 256; k++) {
        AeEnt *e = &aeTab[(h + k) & 255];
        if (!e->body || now - e->used > 5000) { e->body = body; e->t0 = 0; e->last = 0; e->ukT = 0; e->used = now; e->obj = 0; return e; }
    }
    return NULL;
}
static int ae_ready(AeEnt *e, DWORD now) { return e && e->t0 && now - e->last < (DWORD)aeGapMs && now - e->t0 >= (DWORD)aeMs; }
/* (210) 体が武将・兵(体の表 [9C3A28]+0xDC の 150 個)か。条件の判定は武器・飛び道具など 他の物でも呼ばれ、
   その物の [[物+0x40]+0x10] は動きの記録ではなく、読むと落ちていた(209) */
static DWORD bcBody[32], bcRes[32];
static int body_is_char(DWORD body)
{
    DWORD h = (body >> 4) & 31, tbl, i;
    if (bcBody[h] == body) return (int)bcRes[h];
    tbl = rd_fast(g_base + A(0x9C3A28));
    bcBody[h] = body; bcRes[h] = 0;
    if (!tbl) return 0;
    for (i = 0; i < 150; i++) if (rd_fast(tbl + 0xDC + i * 4) == body) { bcRes[h] = 1; break; }
    return (int)bcRes[h];
}
static DWORD ae_cond(DWORD obj, DWORD o8, DWORD f, DWORD id, DWORD res, DWORD row)
{
    DWORD o40, sp, body = rd_fast(o8 + 0xC), now = GetTickCount(), act;
    int air;
    AeEnt *e;
    if (!body || ((f & 3) && !aePlayer)) return res;
    if (!(f & 3) && !body_is_char(body)) return res;
    o40 = rd_fast(obj + 0x40); sp = o40 ? rd_fast(o40 + 0x10) : 0;
    if (!sp) return res;
    air = (rd_fast(sp) & 0x400) && (rd_fast(sp + 4) & 2);
    e = ae_get(body, 1);   /* (221) 空中でなくても覚える(ae_tick が見る) */
    if (!e) return res;
    e->used = now;
    e->obj = obj;   /* (221) 30 ミリ秒ごとの見張り(ae_tick)用 */
    act = o40 ? rd_fast(o40) : 0xFFFFFFFF;
    if (act == 104 || act == 107) {
        if (e->t0 && now - e->t0 >= (DWORD)aeMs) { e->ukT = now; aeUkemi++; }
        e->t0 = 0;
        return res;
    }
    if (air) {
        if (!e->t0 || now - e->last > (DWORD)aeGapMs) e->t0 = now;
        e->last = now;
        if (now - e->t0 > aeLongest) aeLongest = now - e->t0;
    }
    if ((id != 16 && id != 15 && id != 6) || (res & 0xFF) || !ae_ready(e, now) || !row || IsBadReadPtr((void *)row, 0x10)) return res;
    {   int k, h16 = 0, h15 = 0, h6 = 0;
        for (k = 0; k < 5; k++) { WORD c = (WORD)(rd_fast(row + k * 2) & 0xFFFF); if (c == 16) h16 = 1; if (c == 15) h15 = 1; if (c == 6) h6 = 1; }
        if (!(h16 && h15 && h6)) return res;
        {   WORD to = (WORD)(rd_fast(row + 0x10) & 0xFFFF);   /* (221) 行 +0x10 = 移る動作。受身(104 / 107)の行だけ */
            if (to != 104 && to != 107) { aeOtherRow++; return res; } }
    }
    aeForce++;
    return (res & ~0xFFu) | 1;
}
/* am_extra から: AI の武将が 受身できる時はガードを押す、受身に入ったら空中無双 */
static void ae_btn(DWORD unit, DWORD idx, DWORD *lo)
{
    DWORD tbl = rdw(g_base + A(0x9C3A28)), si = rdw(unit + 0x7C), now = GetTickCount();
    AeEnt *e;
    if (!tbl || si >= 0x96) return;
    e = ae_get(rdw(tbl + 0xDC + si * 4), 0);
    if (!e) return;
    if (e->ukT && now - e->ukT < 800) {
        if (aeMusou && !am_req[idx]) { am_kind[idx] = 1; am_req[idx] = (DWORD)cfg.airMusouFrames; am_delay[idx] = 0; aeMusouCnt++; }
        e->ukT = 0;
        return;
    }
    if (ae_ready(e, now) && ((now / 100) & 1)) *lo |= 0x10000020u;
}

/* (221) 空中の数えを 30 ミリ秒ごとに(条件の判定は やられている間 ほとんど呼ばれず、数えが途切れて 2 秒に届かなかった)。
   体の表 [9C3A28]+0xDC の 150 個のうち ae_cond が覚えた物(obj)を見る。プレイヤーは 動作の移り変わりも記録([空中の調べ]) */
static DWORD aePlLog[40][4], aePlN, aePlAct = 0xFFFFFFFF, aePlAir = 2;
static void ae_tick(void)
{
    DWORD tbl, now = GetTickCount(), i;
    if (!aeMs) return;
    tbl = rdw(g_base + A(0x9C3A28));
    if (!tbl || IsBadReadPtr((void *)(tbl + 0xDC), 150 * 4)) return;
    aeTicks++;
    for (i = 0; i < 150; i++) {
        DWORD body = rdw(tbl + 0xDC + i * 4), obj, o8, o40, sp, act;
        AeEnt *e;
        int air;
        if (!body || !(e = ae_get(body, 0)) || !(obj = e->obj)) continue;
        if (IsBadReadPtr((void *)obj, 0x44) || !(o8 = rdw(obj + 8)) || IsBadReadPtr((void *)o8, 0x1C) || rdw(o8 + 0xC) != body) { e->obj = 0; continue; }
        if (!(o40 = rdw(obj + 0x40)) || IsBadReadPtr((void *)o40, 0x14) || !(sp = rdw(o40 + 0x10)) || IsBadReadPtr((void *)sp, 0x14)) continue;
        act = rdw(o40);
        air = (rdw(sp) & 0x400) && (rdw(sp + 4) & 2);
        e->used = now;
        if (rdw(o8 + 0x18) & 1) {
            if (act != aePlAct || (DWORD)air != aePlAir) {
                DWORD *L = aePlLog[aePlN % 40];
                L[0] = now; L[1] = act; L[2] = (DWORD)air | ((DWORD)*(volatile BYTE *)(sp + 0x10) << 8); L[3] = e->t0 ? now - e->t0 : 0;
                aePlN++; aePlAct = act; aePlAir = (DWORD)air;
            }
        }
        if (act == 104 || act == 107) {
            if (e->t0 && now - e->t0 >= (DWORD)aeMs) { e->ukT = now; aeUkemi++; }
            e->t0 = 0;
            continue;
        }
        if (air) {
            if (!e->t0 || now - e->last > (DWORD)aeGapMs) e->t0 = now;
            e->last = now;
            if (now - e->t0 > aeLongest) aeLongest = now - e->t0;
        }
    }
}

/* (229) [Debug] GaugeProbe: HP ゲージの絵 +7A77A0 の呼び出し元と 最大 / 今 */
void __cdecl tb_probe(DWORD ret, DWORD mx, DWORD cur)
{
    DWORD r = ret - g_base, k;
    for (k = 0; k < 16 && k < tbN; k++) if (tbLog[k][0] == r) { tbLog[k][1] = mx; tbLog[k][2] = cur; tbLog[k][3]++; return; }
    if (tbN < 16) { tbLog[tbN][0] = r; tbLog[tbN][1] = mx; tbLog[tbN][2] = cur; tbLog[tbN][3] = 1; tbN++; }
}
/* (226) [BaseEffect] DefenseLive: 防御拠点の倍率 m =(表 + 100)÷ 200 を 体力(参加者の行 [9C39E0]+0x75B80+番号×0x38 の +0x14 今 / +0x1C 最大)に
   30 ミリ秒ごとに合わせる。ゲームは 武将・兵が出る時だけ掛け(プレイヤーには掛けない)、後から拠点を取っても変わらない。
   1 = プレイヤーだけ(出た時は倍率 1 とみなす)/ 2 = 全員(武将・兵は 出た時の数で掛かっているとみなす) */
static float dlApplied[150], dlLastMax[150];
static DWORD dlRow[150], dlCnt[3]; static DWORD dlDbgRow = 999; static int dlLastArmy = -9, dlLastCnt = -1; static float dlLastM, dlLastHp;
static double dl_m(int army, DWORD base0)
{
    DWORD c;
    if (army != 0 && army != 1) return 1.0;
    c = rdw(base0 + 0x58 + army * 0x2E8 + 0x84);
    if (c > 20) c = 20;
    return ((double)beT[1][c] + 100.0) * 0.5 * 0.01;
}
static void dl_tick(void)
{
    DWORD base0, b9, pt, p1, i;
    if (!dlMode) return;
    base0 = rdw(g_base + A(0x9C39E0)); b9 = rdw(g_base + A(0x9C39C8)); pt = rdw(g_base + A(0x9C39E4));
    if (!base0 || !b9 || !pt || (p1 = rdw(pt + 0x110)) >= 150) { memset(dlRow, 0, sizeof(dlRow)); return; }
    if (IsBadWritePtr((void *)(base0 + 0x75B80), 150 * 0x38)) return;
    for (i = 0; i < 150; i++) {
        DWORD r = base0 + 0x75B80 + i * 0x38, row = rdw(r + 8);
        volatile float *cur = (volatile float *)(r + 0x14), *mx = (volatile float *)(r + 0x1C);
        int pl = (i == p1), army;
        if (pl) dlDbgRow = row;
        double m;
        float k;
        if (!pl && dlMode < 2) continue;
        if (row >= 600 || !(*mx > 0.0f) || !(*cur > 0.0f)) { dlRow[i] = 0; continue; }
        if (!pl && (rdw(r + 0x0C) != 0 || !near_isOfficerC(base0, i))) continue;   /* 武将の本体だけ */
        army = ea_unitArmy(base0, b9 + 0x237F8 + i * 0xE8);
        if (pl && army != 0 && army != 1) army = 0;   /* (227) プレイヤーの軍が分からない時は 0(プレイヤーの軍) */
        m = dl_m(army, base0);
        if (pl) { dlLastArmy = army; dlLastCnt = (int)rdw(base0 + 0x58 + army * 0x2E8 + 0x84); dlLastM = (float)m; dlLastHp = *mx; }
        if (dlRow[i] != row + 1 || *mx != dlLastMax[i]) {   /* 新しく出た(または ゲームが最大を書き直した) */
            dlRow[i] = row + 1;
            dlApplied[i] = pl ? 1.0f : (float)m;
            dlLastMax[i] = *mx;
            dlCnt[0]++;
        }
        if ((float)m == dlApplied[i]) continue;
        k = (float)m / dlApplied[i];
        *mx = *mx * k;
        *cur = *cur * k;
        dlApplied[i] = (float)m; dlLastMax[i] = *mx;
        dlCnt[pl ? 1 : 2]++;
    }
}

/* (232) [Debug] BaseCrowdProbe=1: プレイヤーが敵の拠点の近く(BaseCrowdRange 以内)にいる間、0.5 秒ごとに その拠点のまわりの敵の数を数える。
   拠点ごとに 一番多かった数・その時の 種類 / Lv / 耐久力(+0xB8 / +0xBC / +0xC0)/ 戦場の全員の数(150 まで)/ 敵軍の数 を mod_status に */
typedef struct { DWORD seen, maxN, type, lv, dur, durBase, durMax, alive, enemyAll, captains, t; } BqEnt;
static BqEnt bqTab[20];
static DWORD bqRec[20][0x2E8 / 4], bqGrp[20][16][2], bqTy[20][16][2], bqGRec[20][0x1BC / 4], bqGTop[20];   /* (237) 一番多かった時の 組の番号 / TypeID ごとの数 */   /* (233) 一番多かった時の拠点の記録 */
static DWORD bqLast;
/* (241) [Base] GarrisonSoldiers / GarrisonSoldiersAlly: 拠点の兵の組(142+番号 / 162+番号)の隊員(600 番 +0x44 が組の番号の行)の
   連れられる兵の上限 +0x24 が 2 以上でこの値より小さければ この値に(ゲームは 30 か 9。9 の拠点は兵が 21 体くらいしか出ない)。
   拠点の持ち主(+0x1E0)が 0 なら Ally、それ以外は 敵。0 = しない、2〜32 */
static DWORD gsCnt[2], gsLast, gsRows[2];
static void gs_tick(void)
{
    DWORD base0, now = GetTickCount(), j;
    if ((!gsN[0] && !gsN[1]) || now - gsLast < 500) return;
    gsLast = now;
    base0 = rdw(g_base + A(0x9C39E0));
    if (!base0 || IsBadReadPtr((void *)(base0 + 0xDC5BC), 20 * 0x2E8) || IsBadReadPtr((void *)(base0 + 0x628), 0xFA * 0x1BC) || IsBadReadPtr((void *)(base0 + 0x1B7C0), 600 * 0x268)) return;
    for (j = 0; j < 20; j++) {
        DWORD r = base0 + 0xDC5BC + j * 0x2E8, own, w, gi;
        int n;
        if (rdw(r + 0x14) != j) break;
        own = rdw(r + 0x1E0);
        w = own == 0 ? 1 : 0;
        n = gsN[w];
        if (!n) continue;
        for (gi = 0x8E + j; gi <= 0xA2 + j; gi += 0x14) {
            DWORD g = base0 + 0x628 + gi * 0x1BC, arr = rdw(g + 0x160), cnt = rdw(g + 0x168), q;
            if (!arr || !cnt || cnt > 16 || IsBadReadPtr((void *)arr, cnt * 2)) continue;
            for (q = 0; q < cnt; q++) {
                DWORD m = *(volatile WORD *)(arr + q * 2), e, c;
                if (m >= 600) continue;
                e = base0 + 0x1B7C0 + m * 0x268;
                if (rdw(e + 0x44) != gi) continue;
                c = rdw(e + 0x24);
                if (c < 2 || c >= (DWORD)n) continue;
                *(volatile DWORD *)(e + 0x24) = (DWORD)n;
                gsCnt[w]++; gsRows[w] = m;
            }
        }
    }
}
/* (240) 拠点ごとの兵の組(162 + 番号 / 142 + 番号)の隊員の 600 番 +0x24(連れられる兵の数の上限)/ +0x28(今 連れている数)/ +0x4C の和と、
   組 +0xF8 / +0xFC / +0x11C / +0x120 / +0x174。戦場の間 0.5 秒ごとに 一番大きかった和と 最初に見た値を持つ */
typedef struct { DWORD seen, n, s24, s28, s4c, m24, m28, f24, f28, st, stMax, tc, tp, g174, owner, dur; } BgEnt;
static BgEnt bgTab[2][20];
static void bg_sum(DWORD b0, DWORD gi, BgEnt *e, DWORD owner, DWORD dur)
{
    DWORD g = b0 + 0x628 + gi * 0x1BC, arr, cnt, q, s24 = 0, s28 = 0, s4c = 0;
    if (IsBadReadPtr((void *)g, 0x1BC)) return;
    arr = rdw(g + 0x160); cnt = rdw(g + 0x168);
    if (!arr || cnt > 64 || IsBadReadPtr((void *)arr, cnt * 2 + 2)) return;
    for (q = 0; q < cnt; q++) { DWORD m = *(volatile WORD *)(arr + q * 2), r; if (m >= 600) continue; r = b0 + 0x1B7C0 + m * 0x268; s24 += rdw(r + 0x24); s28 += rdw(r + 0x28); s4c += rdw(r + 0x4C); }
    if (!e->seen) { e->f24 = s24; e->f28 = s28; }
    e->seen++; e->n = cnt; e->s24 = s24; e->s28 = s28; e->s4c = s4c;
    if (s24 > e->m24) e->m24 = s24;
    if (s28 > e->m28) e->m28 = s28;
    e->st = rdw(g + 0xF8); e->stMax = rdw(g + 0xFC); e->tc = rdw(g + 0x11C); e->tp = rdw(g + 0x120); e->g174 = rdw(g + 0x174); e->owner = owner; e->dur = dur;
}
static void bq_tick(void)
{
    DWORD base0, b9, pt, p1, now = GetTickCount(), i, ut, best = 99;
    float px, pz, bd = 1e30f;
    if (!bqOn || now - bqLast < 500) return;
    bqLast = now;
    base0 = rdw(g_base + A(0x9C39E0)); b9 = rdw(g_base + A(0x9C39C8)); pt = rdw(g_base + A(0x9C39E4));
    if (!base0 || !b9 || !pt || (p1 = rdw(pt + 0x110)) >= 150 || IsBadReadPtr((void *)(base0 + 0xDC5BC), 20 * 0x2E8)) return;
    ut = b9 + 0x237F8;
    {   static DWORD bgBattle; DWORD j;   /* (240) */
        if (bgBattle != base0) { memset(bgTab, 0, sizeof(bgTab)); bgBattle = base0; }
        if (!IsBadReadPtr((void *)(base0 + 0x628), 0xFA * 0x1BC))
            for (j = 0; j < 20; j++) { DWORD r = base0 + 0xDC5BC + j * 0x2E8; if (rdw(r + 0x14) != j) break;
                bg_sum(base0, 0xA2 + j, &bgTab[0][j], rdw(r + 0x1E0), rdw(r + 0xB8)); bg_sum(base0, 0x8E + j, &bgTab[1][j], rdw(r + 0x1E0), rdw(r + 0xB8)); } }
    px = *(volatile float *)(ut + p1 * 0xE8 + 0x34); pz = *(volatile float *)(ut + p1 * 0xE8 + 0x3C);
    for (i = 0; i < 20; i++) {
        DWORD r = base0 + 0xDC5BC + i * 0x2E8;
        float dx, dz;
        if (rdw(r + 0x14) != i) break;
        if (rdw(r + 0x1E0) != 1) continue;   /* 敵(軍 1)の拠点だけ */
        dx = *(volatile float *)r - px; dz = *(volatile float *)(r + 8) - pz;
        if (dx * dx + dz * dz < bd) { bd = dx * dx + dz * dz; best = i; }
    }
    if (best >= 20 || bd > (float)bqRange * (float)bqRange) return;
    {
        DWORD r = base0 + 0xDC5BC + best * 0x2E8, n = 0, alive = 0, en = 0, cap = 0, gh[16][2], th[16][2];
        memset(gh, 0, sizeof(gh)); memset(th, 0, sizeof(th));
        float bx = *(volatile float *)r, bz = *(volatile float *)(r + 8);
        BqEnt *e = &bqTab[best];
        for (i = 0; i < 150; i++) {
            DWORD row = base0 + 0x75B80 + i * 0x38, m;
            float dx, dz;
            int army;
            if (!(*(volatile float *)(row + 0x14) > 0.0f)) continue;
            alive++;
            army = ea_unitArmy(base0, ut + i * 0xE8);
            if (army != 1) continue;
            en++;
            dx = *(volatile float *)(ut + i * 0xE8 + 0x34) - bx; dz = *(volatile float *)(ut + i * 0xE8 + 0x3C) - bz;
            if (dx * dx + dz * dz > (float)bqRange * (float)bqRange) continue;
            n++;
            m = rdw(row + 8);
            if (m < 600) { DWORD ty = rdw(base0 + 0x1B7C0 + m * 0x268 + 0x44); if (ty >= 0x8E && ty <= 0xB5) cap++;
                {   int q; for (q = 0; q < 16; q++) { if (th[q][1] && th[q][0] == ty) { th[q][1]++; break; } if (!th[q][1]) { th[q][0] = ty; th[q][1] = 1; break; } } } }
            {   DWORD u = ut + i * 0xE8, mm = rdw(u + 0x80), g = mm ? rdw(mm + 0x78) : 0, gix = g ? rdw(g + 0x70) : 0xFFFF;
                int q; for (q = 0; q < 16; q++) { if (gh[q][1] && gh[q][0] == gix) { gh[q][1]++; break; } if (!gh[q][1]) { gh[q][0] = gix; gh[q][1] = 1; break; } } }
        }
        e->seen++;
        {   int q; DWORD bn = 0; for (q = 0; q < 16; q++) if (gh[q][1] > bn && gh[q][0] < 0xFA) { bn = gh[q][1]; bqCurGrp = gh[q][0]; } }   /* (239) */
        if (n >= e->maxN) {
            e->maxN = n; e->type = rdw(r + 0x1AC); e->lv = rdw(r + 0x1B0) + 1; e->dur = rdw(r + 0xB8); e->durBase = rdw(r + 0xBC); e->durMax = rdw(r + 0xC0);
            e->alive = alive; e->enemyAll = en; e->captains = cap; e->t = now;
            memcpy(bqRec[best], (void *)r, 0x2E8);
            memcpy(bqGrp[best], gh, sizeof(gh)); memcpy(bqTy[best], th, sizeof(th));
            {   int q; DWORD bn = 0, gt = 0xFFFFFFFF;   /* (238) 一番多い組の記録をその時に写す */
                for (q = 0; q < 16; q++) if (gh[q][1] > bn && gh[q][0] < 0xFA) { bn = gh[q][1]; gt = gh[q][0]; }
                bqGTop[best] = gt;
                if (gt < 0xFA && !IsBadReadPtr((void *)(base0 + 0x628 + gt * 0x1BC), 0x1BC)) memcpy(bqGRec[best], (void *)(base0 + 0x628 + gt * 0x1BC), 0x1BC); }
        }
    }
}

/* (216) 体ごとに 今の動きの番号と 攻撃の種類(動きの記録 [[物+0x40]+0x10] の +0x10 = 357 の招式类型:
   1 通常 / 2 チャージ / 3 武器切り替え / 4 無双 / 5 反撃 / 6 EX / 7 暴風連撃)。動きが変わるたびに 回数(inst)を増やす */
typedef struct { DWORD body, act, inst, t; BYTE type; } RgEnt;
static RgEnt rgTab[256];
static int rg_isAtk(DWORD tb, DWORD now) { RgEnt *e = &rgTab[(tb >> 4) & 255]; return e->body == tb && e->type >= 1 && e->type <= 7 && now - e->t < 300; }   /* (285) */
static DWORD rgSeenAll[16], rgSeenPl[16], rgTry[8], rgDo[8], rgSeen[150];
static void rg_mark(DWORD obj, DWORD o8, DWORD f)
{
    DWORD body = rd_fast(o8 + 0xC), q40, qsp, act, now;
    BYTE mt;
    RgEnt *e;
    if (!body || (!(f & 3) && !body_is_char(body))) return;
    q40 = rd_fast(obj + 0x40); qsp = q40 ? rd_fast(q40 + 0x10) : 0;
    if (!qsp) return;
    act = rd_fast(q40); mt = *(volatile BYTE *)(qsp + 0x10);
    e = &rgTab[(body >> 4) & 255];
    if (e->body != body) { e->body = body; e->act = 0xFFFFFFFF; e->inst = 0; e->type = 0; }
    if (act == e->act) { if (mt >= 1 && mt <= 7) e->t = GetTickCount(); return; }
    e->act = act; e->type = mt;
    now = GetTickCount();
    if (mt >= 1 && mt <= 7) { e->inst++; e->t = now; }
    rgSeenAll[mt & 15]++;
    if (f & 3) rgSeenPl[mt & 15]++;
}
/* am_extra から: AI の武将が 狙っている相手(+0x90)の新しい攻撃を見たら 種類ごとの確率で ReactGuardMs の間ガード */
static DWORD rg_until[150];
/* (221) ReactGuard の後の行動: 1 = 相手へ向かってジャンプ攻撃 / 2 = 近づいて通常攻撃のコンボを最後まで。fd(スティックを相手へ)とボタンを出す */
static BYTE rf_kind[150];
static DWORD rf_t0[150], rf_tgt[150], rfCnt[3], rf_face[150], rf_faceT0[150];
static int rf_step(DWORD unit, DWORD idx, DWORD *lo)
{
    DWORD now = GetTickCount(), el, t = rf_tgt[idx];
    float dx, dz, d2;
    if (!rf_kind[idx]) return 0;
    el = now - rf_t0[idx];
    if (!t || rdw(unit + 0x90) != t || !(*(volatile BYTE *)(t + 0xD0) & 1)) { rf_kind[idx] = 0; return 0; }
    dx = *(volatile float *)(t + 0x34) - *(volatile float *)(unit + 0x34); dz = *(volatile float *)(t + 0x3C) - *(volatile float *)(unit + 0x3C);
    d2 = dx * dx + dz * dz;
    if (rf_t0[idx] != rf_faceT0[idx] || now - rf_face[idx] >= 700) { fsReq[idx] = 1; rf_face[idx] = now; rf_faceT0[idx] = rf_t0[idx]; }   /* (388) 始めと 0.7 秒ごとに 1 回だけ相手を向く */
    *lo &= ~0x1000002Fu;   /* AI 自身のガード・攻撃のボタンは止める */
    if (rf_kind[idx] == 1) {   /* ジャンプ攻撃: 0〜0.12 秒 ジャンプ、0.25〜1.1 秒 □ を連打 */
        if (el > 1100) { rf_kind[idx] = 0; return 0; }
        fd_off[idx] = 0.0f; fd_until[idx] = now + 120;
        if (el < 120) *lo |= 0x2000004u;
        else if (el >= 250 && ((el / 80) & 1)) *lo |= 0x800001u;
        return 1;
    }
    if (el > (DWORD)rfComboMs) { rf_kind[idx] = 0; return 0; }   /* コンボ: 近づいて □ を連打 */
    if (d2 > (float)rfComboRange * (float)rfComboRange) { fd_off[idx] = 0.0f; fd_until[idx] = now + 120; }
    if (d2 <= (float)(rfComboRange * 2) * (float)(rfComboRange * 2) && ((el / 80) & 1)) *lo |= 0x800001u;
    return 1;
}
static void rg_step(DWORD base0, DWORD unit, DWORD idx, DWORD *lo)
{
    DWORD now = GetTickCount(), m, ty, t, ut, tbl, ti, tb, b9 = rdw(g_base + A(0x9C39C8));
    RgEnt *e;
    if (rf_step(unit, idx, lo)) return;
    if (rg_until[idx]) {
        if ((int)(now - rg_until[idx]) < 0) { *lo &= ~0x0Fu; *lo |= 0x10000020u; return; }
        rg_until[idx] = 0;
        if (rfPct[0] || rfPct[1]) {   /* (221) ガードの後 */
            int r = mod_rand() % 100;
            DWORD tt = rdw(unit + 0x90);
            if (tt && r < rfPct[0] + rfPct[1]) {
                rf_kind[idx] = r < rfPct[0] ? 1 : 2; rf_t0[idx] = now; rf_tgt[idx] = tt; rfCnt[rf_kind[idx]]++;
                rf_step(unit, idx, lo);
                return;
            }
            rfCnt[0]++;
        }
    }
    if (!b9 || !near_isOfficerC(base0, idx)) return;
    m = rdw(base0 + 0x75B80 + idx * 0x38 + 8);
    ty = m < 600 ? rdw(base0 + 0x1B7C0 + m * 0x268 + 0x44) : 999;
    if (!((ty >= 1 && ty <= 10) || (ty >= 21 && ty <= 40))) return;
    ut = b9 + 0x237F8; t = rdw(unit + 0x90); tbl = rdw(g_base + A(0x9C3A28));
    if (!tbl || t < ut || t >= ut + 150 * 0xE8 || (t - ut) % 0xE8 || !(*(volatile BYTE *)(t + 0xD0) & 1)) return;
    ti = rdw(t + 0x7C);
    if (ti >= 0x96 || !(tb = rdw(tbl + 0xDC + ti * 4))) return;
    e = &rgTab[(tb >> 4) & 255];
    if (e->body != tb || e->type < 1 || e->type > 7 || now - e->t > 300) return;
    if (rgSeen[idx] == (e->inst ^ tb)) return;
    rgSeen[idx] = e->inst ^ tb;
    if (!rgPct[e->type]) return;
    {   float dx = *(volatile float *)(t + 0x34) - *(volatile float *)(unit + 0x34), dz = *(volatile float *)(t + 0x3C) - *(volatile float *)(unit + 0x3C);
        if (dx * dx + dz * dz > (float)rgRange * (float)rgRange) return; }
    rgTry[e->type]++;
    if (mod_rand() % 100 >= rgPct[e->type]) return;
    rgDo[e->type]++;
    rg_until[idx] = now + (DWORD)rgMs;
    *lo &= ~0x0Fu; *lo |= 0x10000020u;
}

/* (255) 動きの行の行き先(行 +0x10)で 武器の切り替えを見分ける。プレイヤーが切り替えのボタン(bit4)を押してから 0.8 秒の間に入った動作と、
   AI が入った動作(700〜1300)を数える。AISwitch=1 / 2 の時、AI(プレイヤー以外)が SwitchAttackMotions(既定 816,848 = 切り替え攻撃)に入る行を偽にする。
   AISwitch=1 の時は SwitchMotions(切り替えそのもの)も偽にする */
static DWORD aswBlk[2];
static DWORD mhPl[48][2], mhAi[48][2], mhLastPl = 0xFFFFFFFF;
/* (360) [Debug] MusouProbe: 1P が 無双のボタンを押してから 1.5 秒の間に 動作が変わったら、その前に真になった行(条件の 5 枠 +0〜+8・行き先 +0x10)と ボタンを mod_log に */
static DWORD mpRow, mpRowW[16], mpLastAct = 0xFFFFFFFF, mpLogN, mpSeen[64][3];
static DWORD swAiBody[256], swAiAct[256], swAiN, swAiH88[48][2], swAiPrev88[48][2], swAiMot[2], swAiDa[48][2];
static void sw_aiEnter(DWORD body, DWORD act)
{
    DWORD tbl = rd_fast(g_base + A(0x9C3A28)), units = rd_fast(g_base + A(0x9C39C8)), i, u;
    swAiN++; swAiMot[act == 848 ? 1 : 0]++;
    if (!tbl || !units) return;
    units += 0x237F8;
    for (i = 0; i < 150; i++) if (rd_fast(tbl + 0xDC + i * 4) == body) break;
    if (i >= 150) return;
    u = units + i * 0xE8;
    if (rd_fast(u + 0x7C) != i) { DWORD k; for (k = 0; k < 150; k++) if (rd_fast(units + k * 0xE8 + 0x7C) == i) break; if (k >= 150) return; u = units + k * 0xE8; i = k; }
    mh_add(swAiH88, rd_fast(u + 0x88) & 0xFF);
    mh_add(swAiPrev88, swPrev88[i]);
    mh_add(swAiDa, *(volatile BYTE *)(u + 0xDA));
}

static void mh_add(DWORD (*h)[2], DWORD v) { int k; for (k = 0; k < 48; k++) { if (h[k][1] && h[k][0] == v) { h[k][1]++; return; } if (!h[k][1]) { h[k][0] = v; h[k][1] = 1; return; } } }
DWORD __cdecl cond_probe(DWORD obj, DWORD id, DWORD res, DWORD row)
{
    DWORD o8, f, o40, sp, s0, s1;
    int air;
    if (id >= 0x106) return res;
    o8 = rd_fast(obj + 0x8);
    f = o8 ? rd_fast(o8 + 0x18) : 0;
    if (ukAddN && o8 && row >= 0x10000 && row < 0x7FFF0000) uk_addStep(obj, f, id, row);   /* (389) AI にも 受身の行を足す(AirEscapeSeconds が使う) */
    if (mbMode && o8 && (res & 0xFF) && (mbMode == 1 || (mbMode == 2 && !(f & 3)) || (mbMode == 3 && (f & 3)))) {   /* (363) 無双1 だけ: 条件 104(R1 + 無双2 が有る)・103(空中無双が有る)を偽に = 汎用武将と同じ */
        int k;
        for (k = 0; k < mbN; k++) if ((int)id == mbMot[k]) { mbCnt[(f & 3) ? 0 : 1]++; return res & ~0xFFu; }
    }
    if (o8 && row >= 0x10000 && row < 0x7FFF0000) {   /* (255) (257) IsBadReadPtr は重いので使わない */
        DWORD mot = *(volatile WORD *)(row + 0x10);
        if (f & 1) {
            DWORD a40 = rd_fast(obj + 0x40), act = a40 ? rd_fast(a40) : 0xFFFFFFFF;
            if (act != mhLastPl) { if (swPadT && GetTickCount() - swPadT < 800) mh_add(mhPl, act); mhLastPl = act; }
            if (mpProbe) {   /* (360) */
                if ((res & 0xFF) && mot != act) { int k; mpRow = row; for (k = 0; k < 16; k++) mpRowW[k] = *(volatile WORD *)(row + k * 2); }
                if (act != mpLastAct) {
                    DWORD now = GetTickCount();
                    if (plMusouT && now - plMusouT < 1500 && mpLogN < 80) {
                        int k, dup = 0;
                        for (k = 0; k < 64; k++) if (mpSeen[k][0] == mpLastAct + 1 && mpSeen[k][1] == act + 1 && mpSeen[k][2] == (mpLo & 0xFF)) dup = 1;
                        if (!dup) {
                            DWORD sp0 = 0, sp1 = 0, q = a40 ? rd_fast(a40 + 0x10) : 0;
                            if (q) { sp0 = rd_fast(q); sp1 = rd_fast(q + 4); }
                            for (k = 0; k < 64; k++) if (!mpSeen[k][0]) { mpSeen[k][0] = mpLastAct + 1; mpSeen[k][1] = act + 1; mpSeen[k][2] = mpLo & 0xFF; break; }
                            mpLogN++;
                            mod_log("[無双の調べ] (360) 1P 動作 %ld → %lu(無双を押して %lu ミリ秒、ボタン 下 %08lX 上 %08lX、空中 %d)行 %s: 条件 %u %u %u %u %u / 行き先 %u / 他 %u %u %u %u %u %u %u %u %u %u",
                                    (long)mpLastAct, act, now - plMusouT, mpLo, mpHi, (sp0 & 0x400) && (sp1 & 2), mpRowW[8] == act ? "合う" : "違う",
                                    mpRowW[0], mpRowW[1], mpRowW[2], mpRowW[3], mpRowW[4], mpRowW[8], mpRowW[5], mpRowW[6], mpRowW[7], mpRowW[9], mpRowW[10], mpRowW[11], mpRowW[12], mpRowW[13], mpRowW[14], mpRowW[15]);
                        }
                    }
                    mpLastAct = act;
                }
            }
        } else if (!(f & 2) && (res & 0xFF) && mot >= 700 && mot <= 1300) mh_add(mhAi, mot);
        if (!(f & 3)) {   /* (256) AI が切り替えの動作(816 / 848)に入った時の AI の行動 +0x88 */
            DWORD a40 = rd_fast(obj + 0x40), act = a40 ? rd_fast(a40) : 0xFFFFFFFF, body = rd_fast(o8 + 0xC), h = (body >> 4) & 255;
            if (body && act != 0xFFFFFFFF) {
                if (swAiBody[h] != body) { swAiBody[h] = body; swAiAct[h] = act; }
                else if (act != swAiAct[h]) {
                    if (act == 816 || act == 848) sw_aiEnter(body, act);
                    swAiAct[h] = act;
                }
            }
        }
        if (aswMode == 1 && !(f & 3) && (res & 0xFF)) {   /* (257) AI(プレイヤー以外)は SwitchAttackMotions の動作に入れない */
            int k;
            for (k = 0; k < aswAtkN; k++) if ((int)mot == aswAtkMot[k]) { aswBlk[0]++; return res & ~0xFFu; }
        }
        if (aswMode == 2 && aswRepN) {   /* (257) 行の行き先を置き換える(全員。848 → 847 など) */
            int k;
            for (k = 0; k < aswRepN; k++) if ((int)mot == aswRepFrom[k]) {
                DWORD old;
                if (VirtualProtect((void *)(row + 0x10), 2, PAGE_READWRITE, &old)) { *(volatile WORD *)(row + 0x10) = (WORD)aswRepTo[k]; VirtualProtect((void *)(row + 0x10), 2, old, &old); aswRepCnt++; if (aswRepRowN < 64) aswRepRows[aswRepRowN++] = row; }
                break;
            }
        }
    }
    if ((cfg.faceTgt || cfg.faceAI || ukFace) && o8) face_target(obj, o8, f);
    if (rgOn && o8) rg_mark(obj, o8, f);   /* (216) 攻撃の種類 */
    if ((acW != 1.0 || acH != 1.0) && o8) {   /* (213) 体ごとに 空中にいた時刻 */
        DWORD bd = rd_fast(o8 + 0xC);
        if (bd && ((f & 3) || body_is_char(bd))) {
            DWORD q40 = rd_fast(obj + 0x40), qsp = q40 ? rd_fast(q40 + 0x10) : 0;
            if (qsp && (rd_fast(qsp) & 0x400) && (rd_fast(qsp + 4) & 2)) air_mark(bd, GetTickCount());
        }
    }
    if (aeMs && o8) { DWORD r2 = ae_cond(obj, o8, f, id, res, row); if (r2 != res) return r2; }   /* (214) 全部の条件で数える */
    if (!(f & 3) && ukRowCopy && row == (DWORD)ukRowCopy && (id == 16 || id == 15)) return res & ~0xFFu;   /* (389) AI は 足した受身の行を AirEscape の時だけ */
    if (!(f & 3)) return res;
    o40 = rd_fast(obj + 0x40); sp = o40 ? rd_fast(o40 + 0x10) : 0;
    s0 = sp ? rd_fast(sp) : 0; s1 = sp ? rd_fast(sp + 4) : 0;
    air = (s0 & 0x400) && (s1 & 2);
    if (f & 1) plActNow = o40 ? rd_fast(o40) : 0xFFFFFFFF;   /* (209) */
    if (cfg.ukemiProbe && (f & 1)) uk_airProbe(obj, o40, s0, s1, id, res, row);   /* (387) 空中でやられている間の 動作ごとの条件 */
    if (cfg.tgDbl && (f & 1)) {   /* (146) 1P のガードの始まり(動作 10〜20 に入った時)を数える */
        DWORD act = o40 ? rd_fast(o40) : 0xFFFFFFFF, now;
        int g = (act >= 10 && act <= 20) || act == 97;   /* 97 = ガードで受け止めた動き(ガードの続き) */
        if (g && !tgPrevGuard) {
            now = GetTickCount();
            if (tgLastStart && now - tgLastStart <= (DWORD)cfg.tgDblMs) {
                tgLastStart = 0;
                if (!tgPadT || now - tgPadT > 2000) tgRequest = 1;   /* (250) パッドのボタンが見えない時だけ 動作で数える */
                else tgActDbl++;
            }
            else tgLastStart = now;
        }
        tgPrevGuard = g;
    }
    if (ukAddN && (f & 1)) {   /* (388) */
        if (ukRowCopy && row == (DWORD)ukRowCopy && (id == 16 || id == 15)) {
            if (!uk_addGate(f)) { ukAddBlk++; return res & ~0xFFu; }
            ukAddUse++; return (res & ~0xFFu) | 1;
        }
    }
    if ((id == 16 || id == 15) && row && !IsBadReadPtr((void *)row, 0x20)) {   /* (144) 受身の行: 条件の 5 枠(+0〜+8 の word)に 16・15・6 がある */
        WORD c[5];
        int k, h16 = 0, h15 = 0, h6 = 0;
        for (k = 0; k < 5; k++) { c[k] = (WORD)(rd_fast(row + k * 2) & 0xFFFF); if (c[k] == 16) h16 = 1; if (c[k] == 15) h15 = 1; if (c[k] == 6) h6 = 1; }
        if (id == 16) {
            for (k = 0; k < 8; k++) {
                if (rowLog[k][8] && rowLog[k][0] == row) { rowLog[k][8]++; break; }
                if (!rowLog[k][8]) { int q; rowLog[k][0] = row; for (q = 0; q < 7; q++) rowLog[k][1 + q] = rd_fast(row + q * 4); rowLog[k][8] = 1; rowN++; break; }
            }
        }
        if (cfg.ukemiAny && !(res & 0xFF) && h16 && h15 && h6 && ((rd_fast(row + 0x10) & 0xFFFF) == 104 || (rd_fast(row + 0x10) & 0xFFFF) == 107)) {   /* (221) 受身の行だけ */
            DWORD pt = rd_fast(L_9C39E4), pidx = (f & 1) ? 0 : 1;
            for (k = 0; k < 6; k++) if (pt && rd_fast(pt + pidx * 0x280 + 0x264 + k * 4) == 0x15) { ukAnyCnt++; return (res & ~0xFFu) | 1; }
        }
    }
    if (id == 16) {   /* (143) */
        DWORD E = (DWORD)&obj + 52, ret = rd_fast(E);
        int k;
        c16Snap[0] = ret;
        for (k = 0; k < 32; k++) c16Snap[1 + k] = rd_fast(E + 8 + k * 4);
        for (k = 0; k < 8; k++) {
            if (c16Ret[k][1] && c16Ret[k][0] == ret) { c16Ret[k][1]++; break; }
            if (!c16Ret[k][1]) { c16Ret[k][0] = ret; c16Ret[k][1] = 1; break; }
        }
    }
    {   /* (142) 動作の変わり目 */
        DWORD act = o40 ? rd_fast(o40) : 0xFFFFFFFF;
        if (act != trLastAct) {
            if (act == 104 && c16N < 6) {   /* (143) 受身に変わる直前の 条件 16 の時のスタック */
                c16Log[c16N][0] = trLastAct; c16Log[c16N][1] = act;
                memcpy(&c16Log[c16N][2], c16Snap, sizeof(c16Snap));
                c16N++;
            }
            if (trLastAct != 0xFFFFFFFF && trN < 24 && act >= 95 && act <= 120) {
                int k;
                trLog[trN][0] = trLastAct; trLog[trN][1] = act;
                for (k = 0; k < 16; k++) { DWORD *e = trRing[(trPos + k) & 15]; trLog[trN][2 + k * 2] = e[0]; trLog[trN][3 + k * 2] = e[1]; }
                trN++;
            }
            trLastAct = act;
        }
        trRing[trPos & 15][0] = id; trRing[trPos & 15][1] = res & 0xFF; trPos++;
    }
    if (id == 8 || id == 9 || id == 12) {   /* (139) 空中に関係なく 動作の番号を数える */
        DWORD act = o40 ? rd_fast(o40) : 0xFFFFFFFF;
        int k;
        for (k = 0; k < 48; k++) {
            if (actAll[k][1] && actAll[k][0] == act) break;
            if (!actAll[k][1]) { actAll[k][0] = act; break; }
        }
        if (k < 48) { actAll[k][1]++; if (res & 0xFF) actAll[k][id == 8 ? 2 : id == 9 ? 3 : 4]++; }
    }
    cdAll[id]++;
    if (res & 0xFF) cdTrue[id]++;
    if (air) {
        DWORD t = GetTickCount();
        if (t != cdLastAirTick) { cdLastAirTick = t; cdAirFrames++; }
        cdAir[id]++;
        if (res & 0xFF) cdAirTrue[id]++;
        if (id == 8 || id == 12) {
            DWORD act = o40 ? rd_fast(o40) : 0xFFFFFFFF;
            int k;
            for (k = 0; k < 32; k++) {
                if (actHist[k][1] && actHist[k][0] == act) break;
                if (!actHist[k][1]) { actHist[k][0] = act; break; }
            }
            if (k < 32) { actHist[k][1]++; if (res & 0xFF) actHist[k][id == 8 ? 2 : 3]++; }
        }
        if ((int)id == cfg.ukemiFix && !(res & 0xFF)) {
            DWORD act = o40 ? rd_fast(o40) : 0xFFFFFFFF;
            int k, hit = 0;
            for (k = 0; k < cfg.ukFixActN; k++) if ((DWORD)cfg.ukFixAct[k] == act) hit = 1;
            if (!hit) return res;
        }
        if ((int)id == cfg.ukemiFix && !(res & 0xFF)) {   /* (137) 定風珠(装備の種類 0x15)を着けていれば真にする */
            DWORD pt = rd_fast(L_9C39E4), pidx = (f & 1) ? 0 : 1;
            int k;
            if (pt) for (k = 0; k < 6; k++) if (rd_fast(pt + pidx * 0x280 + 0x264 + k * 4) == 0x15) { ukFixCnt++; return (res & ~0xFFu) | 1; }
        }
    }
    return res;
}

/* (146) ガードの二度押し: 1P のターゲット(プレイヤーの表 [9C39E4] の 1P の行 +0x11C、無し = 0x96 以上)を
   一番近い敵の武将にする / 外す。選ぶのは別の糸(30 ミリ秒ごと)で行う */
static DWORD WINAPI tg_thread(LPVOID a)
{
    typedef BYTE (__stdcall *IsEnemyFn2)(DWORD self, DWORD cand);
    XInputGetStateFn xg = NULL;
    WORD prevB = 0; int prevDown = 0; LONG req;
    (void)a;
    if (tgBtn || tgSw) {   /* (286) */
        HMODULE xm = LoadLibraryA("xinput1_3.dll");
        if (!xm) xm = LoadLibraryA("xinput9_1_0.dll");
        if (xm) xg = (XInputGetStateFn)GetProcAddress(xm, "XInputGetState");
        if (!xg) mod_log("[エラー] (286) XInput が読めないので LockButton / SwitchInput は使えません");
    }
    for (;;) {
        Sleep(30);
        if (xg && ab_isForeground()) {   /* (286) R3 / L3 で付ける・外す、L1 + 左スティック下で次の相手 */
            XInState st;
            memset(&st, 0, sizeof(st));
            if (xg(0, &st) == 0) {
                WORD b = st.buttons, m = tgBtn == 1 ? 0x0080 : tgBtn == 2 ? 0x0040 : 0;
                int down = (tgSw == 2 ? st.ry : st.ly) < -20000, l1 = (b & 0x0100) != 0;
                if (m && (b & m) && !(prevB & m)) { tgRequest = 1; tgBtnCnt++; }
                if (tgSw && l1 && down && !prevDown) { tgRequest = 3; tgSwCnt++; }
                prevB = b; prevDown = down;
            } else tgNoPad++;
        }
        req = InterlockedExchange(&tgRequest, 0);
        if (!req) continue;
        {
            DWORD pt = rdw(L_9C39E4), tbl = rdw(L_9C39C8), base0 = rdw(L_9C39E0), p1, self, i, pick = 0xFFFFFFFF, cur;
            IsEnemyFn2 isEnemy = (IsEnemyFn2)L_76A2C0;
            float best, d;
            if (!pt || !tbl || !base0 || !isEnemy) continue;
            p1 = rdw(pt + 0x110);
            if (p1 >= 150) continue;
            cur = rdw(pt + 0x11C);
            if (req != 3 && cur < 0x96) { *(volatile DWORD *)(pt + 0x11C) = 0xFFFFFFFF; tgClearCnt++; continue; }
            tbl += 0x237F8;
            self = tbl + p1 * 0xE8;
            best = (float)(cfg.tgRange * cfg.tgRange);
            if (req == 3) {   /* (286) 次の相手: 今の相手より遠い中で一番近い武将(いなければ 一番近い武将に戻る) */
                float dc = -1.0f, bn = best, bf = best;
                DWORD pn = 0xFFFFFFFF, pf = 0xFFFFFFFF;
                if (cur < 150) { DWORD c = tbl + cur * 0xE8; float dx = *(volatile float *)(c + 0x34) - *(volatile float *)(self + 0x34), dz = *(volatile float *)(c + 0x3C) - *(volatile float *)(self + 0x3C); dc = dx * dx + dz * dz; }
                for (i = 0; i < 150; i++) {
                    DWORD c = tbl + i * 0xE8;
                    float dx, dz;
                    if (i == p1 || i == cur || !(*(volatile BYTE *)(c + 0xD0) & 1) || !near_isOfficerC(base0, i)) continue;
                    if (!(*(volatile float *)(base0 + 0x75B80 + i * 0x38 + 0x14) > 0.0f)) continue;
                    dx = *(volatile float *)(c + 0x34) - *(volatile float *)(self + 0x34);
                    dz = *(volatile float *)(c + 0x3C) - *(volatile float *)(self + 0x3C);
                    d = dx * dx + dz * dz;
                    if (!(d < best) || !isEnemy(self, c)) continue;
                    if (d >= dc && d < bn) { bn = d; pn = i; }
                    if (d < bf) { bf = d; pf = i; }
                }
                pick = pn < 0x96 ? pn : pf;
                if (pick < 0x96) { *(volatile DWORD *)(pt + 0x120) = 0xFFFFFFFF; *(volatile DWORD *)(pt + 0x11C) = pick; tgSetCnt++; }
                else tgNoneCnt++;
                continue;
            }
            for (i = 0; i < 150; i++) {
                DWORD c = tbl + i * 0xE8;
                float dx, dz;
                if (i == p1 || !(*(volatile BYTE *)(c + 0xD0) & 1) || !near_isOfficerC(base0, i)) continue;
                if (!(*(volatile float *)(base0 + 0x75B80 + i * 0x38 + 0x14) > 0.0f)) continue;   /* HP が 0 */
                dx = *(volatile float *)(c + 0x34) - *(volatile float *)(self + 0x34);
                dz = *(volatile float *)(c + 0x3C) - *(volatile float *)(self + 0x3C);
                d = dx * dx + dz * dz;
                if (!(d < best)) continue;
                if (!isEnemy(self, c)) continue;
                best = d; pick = i;
            }
            if (pick < 0x96) { *(volatile DWORD *)(pt + 0x120) = 0xFFFFFFFF; *(volatile DWORD *)(pt + 0x11C) = pick; tgSetCnt++;
                {   DWORD m = rdw(base0 + 0x75B80 + pick * 0x38 + 8); tgLastPick[0] = m < 600 ? rdw(base0 + 0x1B7C0 + m * 0x268 + 0x44) : 999; tgLastPick[1] = m < 600 ? rdw(base0 + 0x1B7C0 + m * 0x268 + 0x30) : 0; tgLastPick[2] = pick; } }   /* (302) */
            else tgNoneCnt++;
        }
    }
    return 0;
}

/* 歩光之剣(特典アイテムの印 0x100): 戦闘の始めから [9C3BAC]+0x6C4 の間、プレイヤーの攻撃のダメージ × [9C3BAC]+0x6C2 %。 */
static int hokouOrig[2] = {-1, -1}, gyorinOrig = -1, kanshoOrig = -1;
static DWORD msLast[4], msMaxBars, msMaxMax;
/* (145) 参加者の番号 → HP の倍率(Mode=1 の 受けるダメージ 1/v の v)を掛けた値 */
extern float hpDmgTable[256];
int __cdecl tg_scale(int v, DWORD part)
{
    DWORD b0 = rdw(L_9C39E0), row, idx, tid;
    float d;
    if (!b0 || part >= 0x96) return v;
    row = b0 + 0x75B80 + part * 0x38;
    idx = rdw(row + 0x08);
    if (idx >= 600) return v;
    tid = rdw(b0 + 0x1B7C0 + idx * 0x268 + 0x44);
    if (tid >= 256) return v;
    d = hpDmgTable[tid];
    if (d <= 0.0f) return v;
    return (int)((float)v / d + 0.5f);
}
/* (145) [ItemParam] 装備アイテム・特典アイテムの値の表 [9C3BAC] + 2 + 番号×0x18(word × 12)。番号 0〜29 = 装備の種類、64 + n = 特典アイテムの印 n。
   書き方: 番号.枠=値(枠 0〜11)。例 6.0=50(白刃珠の確率 50 %)、6.1=100(白刃珠のダメージ +100 % = 2 倍) */
static int ipN, ipKind[64], ipSlot[64], ipVal[64], ipDumped;
static WORD ipOrig[96][4];
static void load_item_params(void)
{
    static char buf[4096];
    char *p;
    DWORD n = GetPrivateProfileSectionA("ItemParam", buf, sizeof(buf), g_ini);
    ipN = 0;
    for (p = buf; n && *p && ipN < 64; p += strlen(p) + 1) {
        int k, sl, v;
        if (*p == ';') continue;
        if (sscanf(p, "%d.%d=%d", &k, &sl, &v) != 3 || k < 0 || k > 95 || sl < 0 || sl > 11 || v < 0 || v > 65535) {
            mod_log("[エラー] [ItemParam] %s: 「番号.枠=値」(番号 0〜95、枠 0〜11、値 0〜65535)で書いてください。", p);
            continue;
        }
        ipKind[ipN] = k; ipSlot[ipN] = sl; ipVal[ipN] = v; ipN++;
        mod_log("[設定] アイテムの値: 番号 %d の 枠 %d を %d に", k, sl, v);
    }
}
static void apply_item_params(void)
{
    DWORD t = rdw(g_base + A(0x9C3BAC));
    {   /* (137) プレイヤーの無双ゲージ(参加者の行 +0x1DC 値 / +0x1E0 1本の最大 / +0x1E4 本数 / +0x1E5 最大本数)を見る */
        DWORD pt = rdw(L_9C39E4), p1, row;
        if (pt) {
            p1 = rdw(pt + 0x110);
            if (p1 < 0x96) {
                row = pt + p1 * 0x280;
                msLast[0] = rdw(row + 0x1DC); msLast[1] = rdw(row + 0x1E0);
                msLast[2] = rdw(row + 0x1E4) & 0xFF; msLast[3] = (rdw(row + 0x1E4) >> 8) & 0xFF;
                if (msLast[2] > msMaxBars) msMaxBars = msLast[2];
                if (msLast[3] > msMaxMax) msMaxMax = msLast[3];
            }
        }
    }
    if (!t || IsBadWritePtr((void *)(t + 0x6C2), 4)) return;
    if (hokouOrig[0] < 0) {
        hokouOrig[0] = *(volatile WORD *)(t + 0x6C2);
        hokouOrig[1] = *(volatile WORD *)(t + 0x6C4);
        mod_log("[特典アイテム] 歩光之剣: 攻撃のダメージ %d %% が 戦闘開始から %d の間(ゲームの値)", hokouOrig[0], hokouOrig[1]);
        gyorinOrig = *(volatile WORD *)(t + 0x6DA);
        kanshoOrig = *(volatile WORD *)(t + 0x6F2);
        mod_log("[特典アイテム] 魚鱗甲 %d %% / 干将 %d %% / 屈慮之弓 ×%d(ゲームの値)", gyorinOrig, kanshoOrig, *(volatile WORD *)(t + 0x76A));
    }
    if (!ipDumped && !IsBadReadPtr((void *)t, 0x910)) {   /* (145) 元の値を覚える(mod_status に出す) */
        int k, q;
        for (k = 0; k < 96; k++) for (q = 0; q < 4; q++) ipOrig[k][q] = *(volatile WORD *)(t + 2 + k * 0x18 + q * 2);
        ipDumped = 1;
    }
    {
        int i;
        for (i = 0; i < ipN && ipDumped; i++) {
            volatile WORD *w = (volatile WORD *)(t + 2 + ipKind[i] * 0x18 + ipSlot[i] * 2);
            if (*w != (WORD)ipVal[i]) *w = (WORD)ipVal[i];
        }
    }
    if (cfg.gyorinPct > 0 && *(volatile WORD *)(t + 0x6DA) != (WORD)cfg.gyorinPct) *(volatile WORD *)(t + 0x6DA) = (WORD)cfg.gyorinPct;
    if (cfg.kanshoPct > 0 && *(volatile WORD *)(t + 0x6F2) != (WORD)cfg.kanshoPct) *(volatile WORD *)(t + 0x6F2) = (WORD)cfg.kanshoPct;
    if (cfg.hokouPct >= 0 && *(volatile WORD *)(t + 0x6C2) != (WORD)cfg.hokouPct) *(volatile WORD *)(t + 0x6C2) = (WORD)cfg.hokouPct;
    if (cfg.hokouTime >= 0 && *(volatile WORD *)(t + 0x6C4) != (WORD)cfg.hokouTime) *(volatile WORD *)(t + 0x6C4) = (WORD)cfg.hokouTime;
}

static void write_status(void)
{
    char path[MAX_PATH];
    FILE *f;
    SYSTEMTIME t;
    snprintf(path, sizeof(path), "%s\\mod_status.txt", g_dir);
    f = fopen(path, "wb");
    if (!f) return;
    GetLocalTime(&t);
    fprintf(f, "mod %s  最終更新 %04d-%02d-%02d %02d:%02d:%02d(30秒ごとに更新)\r\n\r\n",
            MOD_VERSION, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    if (cfg.sqProbe) squad_probe_status(f);   /* (190→191) 先頭に */
    if (wpnOn || cfg.sqProbe) {   /* (194) */
        DWORD obj = rdw(g_base + A(0x9C39E4)), rec = obj ? rdw(obj + 0xF8) : 0, wt = rdw(g_base + A(0x9C3BEC));
        int k;
        if (!wpnBuilt && wt) wpn_build();
        fprintf(f, "[武器のランダム] 入れ替えた %lu 回、候補なし %lu、戻した %lu。候補 %d 本:", wpnCnt, wpnFail, wpnRestore, wpnNCand);
        for (k = 0; k < wpnNCand && k < 128; k++) fprintf(f, " %u(種類 %d)", wpnCand[k], wt ? *(short *)(wt + wpnCand[k] * 0x34) : -1);
        fprintf(f, "\r\n");
        if (rec && !IsBadReadPtr((void *)(rec + 0x34), 4) && wt) {
            WORD a = *(WORD *)(rec + 0x34), b = *(WORD *)(rec + 0x36);
            fprintf(f, "[武器のランダム] 今の武器 %u 本目: 1 本目 %u(種類 %d、攻撃 %d)/ 2 本目 %u(種類 %d、攻撃 %d)、元 %u / %u\r\n", *(BYTE *)(obj + 0x240) + 1,
                a, a < 0x1350 ? *(short *)(wt + a * 0x34) : -1, a < 0x1350 ? *(short *)(wt + a * 0x34 + 4) : -1,
                b, b < 0x1350 ? *(short *)(wt + b * 0x34) : -1, b < 0x1350 ? *(short *)(wt + b * 0x34 + 4) : -1, wpnOrig[0], wpnOrig[1]);
        }
        if (wt && !IsBadReadPtr((void *)wt, 0x1350 * 0x34)) {   /* 種類ごとの 天の武器(番号 / 攻撃) */
            int ty;
            fprintf(f, "[武器のランダム] 種類ごとの天の武器(番号/攻撃):");
            for (ty = 0; ty < 0x7D; ty++) {
                DWORD id; int n = 0;
                for (id = 0; id < 0x1350; id += 3) if (*(short *)(wt + id * 0x34) == ty && *(short *)(wt + id * 0x34 + 4) > 0) {
                    if (!n) fprintf(f, " | 種類 %d:", ty);
                    if (n < 8) fprintf(f, " %lu/%d", id, *(short *)(wt + id * 0x34 + 4));
                    n++;
                }
                if (n > 8) fprintf(f, " …(%d 本)", n);
            }
            fprintf(f, "\r\n");
        }
    }
    fprintf(f, "[横取りパッチ] hookHitCount=%lu fullCount=%lu allyFullCount=%lu stealSuccessCount=%lu stealFailCount=%lu\r\n",
            hookHitCount, fullCount, allyFullCount, stealSuccessCount, stealFailCount);
    fprintf(f, "[随伴の制御] ecHookFireCount=%lu ecBlockedCount=%lu ecLinkedBlockedCount=%lu ecRewrittenCount=%lu ecMemberRewrittenCount=%lu\r\n"
               "             ecBudgetSkipCount=%lu ecBudgetMemberClearedCount=%lu ecBaseRewrittenCount=%lu ecRoamRewrittenCount=%lu\r\n",
            ecHookFireCount, ecBlockedCount, ecLinkedBlockedCount, ecRewrittenCount, ecMemberRewrittenCount,
            ecBudgetSkipCount, ecBudgetMemberClearedCount, ecBaseRewrittenCount, ecRoamRewrittenCount);
    fprintf(f, "[味方の野良雑魚兵] 0に戻した回数=%lu\r\n", g_strayResetCount);
    fprintf(f, "[固有武将の表示上限] pbCount=%lu\r\n", pbCount);
    fprintf(f, "[読み込みの表の守り] ltLastFree=%ld ltRejectCount=%lu ltFullCount=%lu\r\n", (long)ltLastFree, ltRejectCount, ltFullCount);
    dp_status(f);   /* (356) */
    sr_status(f);   /* (359) */
    if (mbMode) fprintf(f, "[無双1 だけ] (363) 種類 %d(1 = 全員、2 = AI、3 = プレイヤー)。止めた条件 プレイヤー %lu 回 / AI %lu 回\r\n", mbMode, mbCnt[0], mbCnt[1]);
    fprintf(f, "[大規模秘計の時間] (363) ゲームの境目 %lu 秒 / 使う境目 %s%d 秒。判断の回数 序盤 %lu / 後半 %lu。考える間隔 ゲーム %lu 秒 / 使う %d 秒(-1 = ゲーム)。選んだ回数 %lu\r\n", lsGame / 60, lsAfter < 0 ? "ゲームのまま " : "", lsAfter < 0 ? (int)(lsGame / 60) : lsAfter, lsCalls[0], lsCalls[1], lsGameIvOut, lsIv, lsPickN);
    if (sbOn) fprintf(f, "[戦場の曲] (363) 曲を書き換えた %lu 回\r\n", sbgCnt);
    if (ltExtCap) {   /* (355) */
        DWORD mgr = rdw(g_base + A(0x9C3A6C)), pool = rdw(g_base + A(0x9C3A70)) ;
        MEMORYSTATUSEX ms; ms.dwLength = sizeof(ms);
        fprintf(f, "[読み込みの表の拡張] 上限 %lu 件、今 %lu 件、一番多かった時 %lu 件、新しく入れた %lu 回、満杯で断った %lu 回、番号の範囲外 %lu 回\r\n",
                ltExtCap, mgr ? lt_used(mgr + 0x70) : 0, ltExtUsedMax, ltExtReg, ltExtFull, ltExtBad);
        (void)pool;
        if (GlobalMemoryStatusEx(&ms)) {
            IMAGE_DOS_HEADER *dh = (IMAGE_DOS_HEADER *)g_base; IMAGE_NT_HEADERS *nh = (IMAGE_NT_HEADERS *)(g_base + dh->e_lfanew);
            fprintf(f, "  メモリ: ゲームが使っている番地 %lu MB / 全部 %lu MB(4GB の印 %s)\r\n",
                    (unsigned long)((ms.ullTotalVirtual - ms.ullAvailVirtual) >> 20), (unsigned long)(ms.ullTotalVirtual >> 20),
                    (nh->FileHeader.Characteristics & 0x20) ? "あり" : "なし");
        }
        {   DWORD fl = rdw(g_base + A(0x9C3A44)), fl2 = rdw(g_base + A(0x9C3A48)); int q;
            for (q = 0; q < 2; q++) { DWORD h = q ? fl2 : fl, p, n = 0;
                if (!h || IsBadReadPtr((void *)h, 0x14)) continue;
                for (p = rdw(h + 4); p && n < 100000 && !IsBadReadPtr((void *)p, 4); p = rdw(p)) n++;
                fprintf(f, "  モデルの入れ物 %s: 残り %lu / 全体 %lu\r\n", q ? "a48" : "a44", n, rdw(h + 8)); }
        }
    }
    fprintf(f, "[クラッシュの守り] cgSkipCount=%lu cgDrawSkipCount=%lu cgDrawBadPtr=0x%lX cgDrawBadWho=%lu cgFxSkipCount=%lu\r\n",
            cgSkipCount, cgDrawSkipCount, cgDrawBadPtr, cgDrawBadWho, cgFxSkipCount);
    fprintf(f, "[HPの倍率] 最大HPを増やした回数 hpScaledCount=%lu(最後のTypeID=%lu) / 受けるダメージを減らした回数 hpDmgCount=%lu(最後のTypeID=%lu)\r\n",
            hpScaledCount, hpLastTypeId, hpDmgCount, hpDmgLastTypeId);
    fprintf(f, "[付け替え先なしの守り] cgRedirSkipCount=%lu 最後の場所=%lu(1=0xDB0D5A 2=0xDB0DFB 3=0xDB0E4E) / 馬の居ない記録 cgRowSkipCount=%lu / 部品が無い cgNullPartCount=%lu\r\n",
            cgRedirSkipCount, cgRedirLastWhere, cgRowSkipCount, cgNullPartCount);
    fprintf(f, "[範囲外の番号の守り] cgIdSkipCount=%lu 最後の番号=%ld 呼び出し元=+%06lX / 空の武将の記録を使った回数 cgRecSkipCount=%lu(最後の値=%ld)\r\n",
            cgIdSkipCount, (long)cgIdLastId, cgIdLastCaller, cgRecSkipCount, (long)cgRecLastId);
    fprintf(f, "[地図の切り替え] 切り替えた回数 mapToggleCount=%lu 最後の状態=%lu(0=全体 1=周辺 2=非表示)\r\n",
            mapToggleCount, mapLastMode);
    fprintf(f, "[相性のスロー] 速さを置き換えた回数(フレーム) slowCapCount=%lu 最後に見た元の倍率=%.4f(最低の速さ %.2f)\r\n",
            slowCapCount, (double)slowLastV, (double)slowMin);
    ov_buffDiag(f);
    fprintf(f, "[味方のHP] 有効=%d 割り込み(取り込みの表)=%d 装置=%ld 描く前の呼び出し=%lu 描いた回数=%lu 最後の人数=%lu 表示=%d 文字の失敗=%lu Reset=%lu 掛け直し=%lu 場面の中=%lu 入れ子=%lu 装置の切り替え=%lu 近く=%lu 遠く=%lu 文字の部品を手放した=%lu 画面の大きさが取れない=%lu\r\n"
               "           EndScene=%lu 交換の鎖のPresent=%lu 書き換えられた=%lu 最後のPresentから=%lu ミリ秒 装置が失われていた=%lu 状態のまとめが使えない=%lu 名前(取れた/取れない)=%lu/%lu\r\n"
               "           表に無い外字(16進)=%04lX %04lX %04lX %04lX %04lX %04lX %04lX %04lX\r\n",
            overlay_enabled(), overlay_iat_patched(), overlay_dev_patched(), ov_presentCount, ov_drawCount, ov_lastRows,
            overlay_visible(), ov_fontFail, ov_resetCount, ov_iatRepatch, ov_beginFail, ov_nested, ov_devSwitch, ov_nearRows, ov_farRows, ov_fontFreed, ov_bbFail,
            ov_endSceneCount, ov_scPresentCount, ov_overwritten, ov_lastPresentTick ? GetTickCount() - ov_lastPresentTick : 0, ov_lostCount, ov_noSb, ov_nameOk, ov_nameFail,
            ov_gaijiUnknown[0], ov_gaijiUnknown[1], ov_gaijiUnknown[2], ov_gaijiUnknown[3],
            ov_gaijiUnknown[4], ov_gaijiUnknown[5], ov_gaijiUnknown[6], ov_gaijiUnknown[7]);
    {   extern DWORD ov_lvLast[2], ov_lvRec[2], ov_lvMiss;   /* (164) */
        fprintf(f, "[Lv の表示] 自分 人 %ld → 記録 %ld / ターゲット 人 %ld → 記録 %ld / 記録が見つからない %lu 回\r\n",
            (long)ov_lvLast[0], (long)ov_lvRec[0], (long)ov_lvLast[1], (long)ov_lvRec[1], ov_lvMiss); }
    fprintf(f, "[秘計] 使った回数(再使用までの長さを変えた) プレイヤー=%lu 味方の武将=%lu 敵=%lu 最後の秒=%ld(倍率 %.2f / %.2f / %.2f)/ 追加の待ち時間を変えた枠=%lu / 定義の表を書き換えた回数=%lu\r\n"
               "       軍の待ち時間を変えた回数=%lu(最後の待ち %ld フレーム、倍率 味方の軍 %.2f / 敵の軍 %.2f)/ ポイントの回復 味方 %lu / 敵 %lu\r\n",
            stPlayerCount, stAllyCount, stEnemyCount, (long)stLastSec, (double)stPlayerScale, (double)stAllyScale, (double)stEnemyScale, stwCount, g_stApplyCount,
            stArmyCount, (long)stArmyLast, (double)stAllyArmyScale, (double)stEnemyArmyScale, stAllyPointGain, stEnemyPointGain);
    fprintf(f, "       プレイヤーの秘計ゲージ1本の最大値: 今=%d 設定=%d 元=%lu 書き直した回数=%lu\r\n",
            IsBadReadPtr((void *)(g_base + A(0xD67A94)), 4) ? -1 : *(volatile int *)(g_base + A(0xD67A94)), cfg.stPlayerGaugeMax, g_gaugeOrig, g_gaugeSetCount);
    fprintf(f, "       (248) 定義の表の書き出し %s(DW8E_Stratagems.txt)/ [StratagemParam] %d 個(書いた %lu・元と同じで飛ばした %lu)/ [StratagemShotParam] %d 個(書いた %lu)/ AI に使わせる %d 種類: 条件を足した %lu・確率を 100 に %lu / (251) 初めから解禁 %d 種類(書いた %lu)\r\n", stDumped ? "済" : "まだ", spN, spApplied, spSame, ssN, ssApplied, stAiUseN, stAiCnt[0], stAiCnt[1], stUnlockN, suApplied);
    fprintf(f, "[AI の強さ] 計算した回数 味方=%lu 敵=%lu / 最後の値(元→今) 味方 %lu→%lu 敵 %lu→%lu\r\n",
            aiLvCount[0], aiLvCount[1], aiLvOrig[0], aiLvNew[0], aiLvOrig[1], aiLvNew[1]);
    fprintf(f, "[能力の強化の段階] 読んだ回数=%lu 今の戦闘の段階=最低 %lu(範囲 %lu〜%lu、選んだ回数 %lu)\r\n", rankCount, rankMin, rankLo, rankHi, rankRolls);
    if (cfg.statRank && !cfg.rankDef) fprintf(f, "  (386) 防御力はゲームの段階 %lu のまま(%lu 回)\r\n", rankRaw, rankDefCnt);
    if (cfg.wdUniPct >= 0) fprintf(f, "[武器を落とす] (386) 固有の武将 %d %%: 落とした %lu / 落とさなかった %lu\r\n", cfg.wdUniPct, wdUniRoll[1], wdUniRoll[0]);
    if (0 && aswMode) fprintf(f, "[AI の武器の切り替え] (254) %s: 消した %lu 回 / 攻撃中なので待たせた %lu 回 / 攻撃を止めて切り替えさせた %lu 回\r\n", aswMode == 1 ? "させない" : "攻撃していない時だけ", aswCnt[0], aswCnt[1], aswCnt[2]);
    {   int k;   /* (255) */
        fprintf(f, "[AI の武器の切り替え] (257) 置き換えた行 %lu 個(%lu 回)\r\n", (DWORD)aswRepRowN, aswRepCnt);
        fprintf(f, "[AI の武器の切り替え] (255) 切り替え攻撃の動きを止めた %lu 回 / 切り替えの動きを止めた %lu 回。プレイヤーが切り替えのボタンの後に入った動作:", aswBlk[0], aswBlk[1]);
        for (k = 0; k < 48 && mhPl[k][1]; k++) fprintf(f, " %lu:%lu", mhPl[k][0], mhPl[k][1]);
        fprintf(f, "\r\n  (256) AI が切り替えの動作に入った %lu 回(816: %lu / 848: %lu)。その時の AI の行動 +88:", swAiN, swAiMot[0], swAiMot[1]);
        for (k = 0; k < 48 && swAiH88[k][1]; k++) fprintf(f, " 0x%02lX:%lu", swAiH88[k][0], swAiH88[k][1]);
        fprintf(f, " / 1 つ前の行動:"); for (k = 0; k < 48 && swAiPrev88[k][1]; k++) fprintf(f, " 0x%02lX:%lu", swAiPrev88[k][0], swAiPrev88[k][1]);
        fprintf(f, " / AI の種類 +DA:"); for (k = 0; k < 48 && swAiDa[k][1]; k++) fprintf(f, " %lu:%lu", swAiDa[k][0], swAiDa[k][1]);
        fprintf(f, "\r\n  AI が入った動作(700〜1300、行の行き先):");
        for (k = 0; k < 48 && mhAi[k][1]; k++) fprintf(f, " %lu:%lu", mhAi[k][0], mhAi[k][1]);
        fprintf(f, "\r\n"); }
    if (rsEnable) fprintf(f, "[手当て] (248) 回復させた %lu 回(HP が少ない武将を見た %lu 回)、%d%% より少ない → %d%%、%.0f 以内、%d 秒あける\r\n", rsCnt, rsSeenLow, rsBelow, rsTo, (double)rsRange, rsCool);
    if (swProbe) { int k, n = 0; char b[900]; DWORD q, shown = 0;
        b[0] = 0;
        fprintf(f, "[武器の切り替えの調べ] (249) プレイヤーが武器を変えた %lu 回(比べた回数)。毎回 前の武器 → 今の武器 になった場所(キャラの物 C+ / 動く物 U+ / 600 番 R+):", swPlCnt);
        for (q = 0; q < SW_CSZ + 0xE8 + 0x268 && shown < 40; q++) if (swPlCnt >= 2 && swCand[q] >= swPlCnt) {
            if (q < SW_CSZ) fprintf(f, " C+%lX", q); else if (q < SW_CSZ + 0xE8) fprintf(f, " U+%lX", q - SW_CSZ); else fprintf(f, " R+%lX", q - SW_CSZ - 0xE8);
            shown++; }
        fprintf(f, "\r\n  (252) 毎回 2 つの値を行き来して 切り替えていない間は変わらない 2 バイト(場所 = 値A/値B、切り替えていない間に変わった回数):");
        shown = 0;
        for (q = 0; q < SW_NW && shown < 40; q++) if (swHave[q] && swPlCnt >= 3 && swTog[q] + 1 >= swPlCnt && swQuiet[q] <= 2) {
            DWORD o = q * 2;
            if (o < SW_CSZ) fprintf(f, " C+%lX", o); else if (o < SW_CSZ + 0xE8) fprintf(f, " U+%lX", o - SW_CSZ); else fprintf(f, " R+%lX", o - SW_CSZ - 0xE8);
            fprintf(f, "=%u/%u(%u)", swA[q], swB[q], swQuiet[q]); shown++; }
        fprintf(f, "\r\n");
        fprintf(f, "[武器の切り替えの調べ] (248) AI の武将が武器を変えた %lu 回。その前 0.6 秒に押したボタンのビット(回数 / 平均で何ミリ秒前):", swCnt);
        for (k = 0; k < 64; k++) if (swHist[k]) fprintf(f, " %d:%lu/%lu", k, swHist[k], swLead[k] / swHist[k]);
        for (k = 0; k < 256; k++) if (swAct[k] && n < 860) n += snprintf(b + n, sizeof(b) - n, " 0x%02X:%lu", k, swAct[k]);
        fprintf(f, "\r\n  変えた時の行動 +88:%s\r\n", b);
        n = 0; b[0] = 0; for (k = 0; k < 256; k++) if (swActPrev[k] && n < 860) n += snprintf(b + n, sizeof(b) - n, " 0x%02X:%lu", k, swActPrev[k]);
        fprintf(f, "  その前の行動:%s\r\n", b); }
    if (escNearR > 0) { int k, n = 0; char b[600];
        fprintf(f, "[護衛の武将] (244) 見た %lu 回、近くに敵の武将: もう武将が相手 %lu / 相手が兵など %lu / 相手なし %lu → 選び直させた %lu 回。(245) 相手を入れた %lu 回、0.5 秒後に残っていた %lu / 消えていた %lu\r\n", ekSeen, ekTgtOff, ekTgtOther, ekTgtNone, ekKick, ekForce, ekKept, ekLost);
        b[0] = 0; for (k = 0; k < 256; k++) if (ekDa[k] && n < 560) n += snprintf(b + n, sizeof(b) - n, " %d:%lu", k, ekDa[k]);
        fprintf(f, "  AI の種類 +DA:%s\r\n", b);
        fprintf(f, "  +D4 の bit2/bit4: なし %lu / bit2 だけ %lu / bit4 だけ %lu / 両方 %lu。近くの敵の武将の +DE: 自分の部隊 %lu / 別の部隊 %lu / なし %lu。(246) bit4 を立てた %lu / 戻した %lu、消えた時の bit4 なし %lu / あり %lu。(247) プレイヤーを飛ばした %lu\r\n", ekD4[0], ekD4[1], ekD4[2], ekD4[3], ekDe[0], ekDe[1], ekDe[2], ekB4Set, ekB4Clr, ekLostB4[0], ekLostB4[1], ekPl);
        n = 0; b[0] = 0; for (k = 0; k < 256; k++) if (ekAct[k] && n < 560) n += snprintf(b + n, sizeof(b) - n, " 0x%02X:%lu", k, ekAct[k]);
        fprintf(f, "  行動 +88:%s\r\n", b); }
    fprintf(f, "[武将は一番近い敵の武将を狙う] 見つけた=%lu 元の候補へ=%lu 近づけないので外した=%lu 護衛中なのでゲームに任せた=%lu 護衛中に近くの武将を狙わせた=%lu(範囲 %.0f、護衛 %.0f)\r\n", aiNearHit, aiNearMiss, aiNearBan, aiNearEsc, aiNearEscHit, (double)aiNearRange, (double)escNearR);
    fprintf(f, "[相性負けでも怯む] %s\r\n", cfg.affFlinch ? "使う" : "使わない");
    fprintf(f, "[本陣の防衛] (198) 本陣までつながっていないので守らなかった 味方 %lu / 敵 %lu(OnlyWhenReachable=%d)\r\n", mcUnreach[0], mcUnreach[1], mcReach);
    fprintf(f, "[AI の追加] (200) 様子見をしなかった(0xA / 0x23 / 0xB): プレイヤー %lu / %lu / %lu、味方 %lu / %lu / %lu、敵 %lu / %lu / %lu(判定に来た プレイヤー %lu / 味方 %lu / 敵 %lu)\r\n",
        agCnt[0][0], agCnt[0][1], agCnt[0][2], agCnt[1][0], agCnt[1][1], agCnt[1][2], agCnt[2][0], agCnt[2][1], agCnt[2][2], agSeen[0], agSeen[1], agSeen[2]);
    fprintf(f, "[AI の追加] (198) 引っかかりの通常攻撃 %lu、近くで何もしない敵に出させた 何もしない %lu / ガード %lu / 攻撃 %lu / チャージ %lu / ジャンプ %lu / 移動 %lu、ガードを延ばした %lu\r\n",
        us_atkCnt, ci_cnt[0], ci_cnt[1], ci_cnt[2], ci_cnt[3], ci_cnt[4], ci_cnt[5], gh_cnt);
    fprintf(f, "[本陣の防衛] 本陣の近くに敵がいた回数 味方 %lu / 敵 %lu、命令を出した数 %lu / %lu、戻した数 %lu / %lu(うち自由にした %lu / %lu)、守っている %d / %d(本陣 %lu / %lu)\r\n",
            mcHitCount[0], mcHitCount[1], mcIssueCount[0], mcIssueCount[1], mcReleaseCount[0], mcReleaseCount[1], mcFreeCount[0], mcFreeCount[1], g_mcActive[0], g_mcActive[1], mcLastBase[0], mcLastBase[1]);
    fprintf(f, "[本陣の防衛] 戻る途中で相手を選ばせなかった回数 %lu、近づかないので命令を出し直した数 味方 %lu / 敵 %lu、命令を優先させた数 %lu\r\n", mcNoTgtCount, mcKickCount[0], mcKickCount[1], mcStrictCount);
    fprintf(f, "[オートバトル] 今 %s、切り替えた回数 %lu、AI の入力を通した回数 %lu、パッドのボタンを止めた回数 %lu(入力の部品 %08lX)、歩かせた回数 %lu、進軍の命令 %lu(拠点 %lu)\r\n", abOn ? "入" : "切", ab_toggles, abGateCount, abPadSkip, abInputSeen, abMoveCount, ab_orderCount, ab_lastBase);
    fprintf(f, "[オートバトル] AI の向き %lu 回(うち歩く向き %lu 回)、AI のボタン %lu 回、生のスティックを倒した %lu 回\r\n", abAiStickCount, abAiMoveCount, abAiBtnCount, abRawCount);
    {
        DWORD g = abUnit ? rdw(abUnit + 0x80) : 0, grp = g ? rdw(g + 0x78) : 0;
        if (grp) fprintf(f, "[オートバトル] 部隊の処理を普通にした回数 %lu、隊員の処理を普通にした回数 %lu、部隊の位置をプレイヤーに合わせなかった回数 %lu、本陣を守る命令 %lu\r\n", abGrpCount, abMemCount, abGposCount, ab_defendCount);
        if (grp) fprintf(f, "[オートバトル] プレイヤーの部隊 %08lX: 番号 %lu 命令 +84=%lu 段階 +88=%lu 拠点 +A5=%u +90=%08lX 位置 %.0f,%.0f 行き先 %.0f,%.0f 次 %.0f,%.0f\r\n",
            grp, rdw(grp + 0x70), rdw(grp + 0x84), rdw(grp + 0x88), *(volatile BYTE *)(grp + 0xA5), rdw(grp + 0x90),
            *(volatile float *)(grp + 0x00), *(volatile float *)(grp + 0x08), *(volatile float *)(grp + 0x20), *(volatile float *)(grp + 0x28),
            *(volatile float *)(grp + 0x30), *(volatile float *)(grp + 0x38));
        if (g) fprintf(f, "[オートバトル] プレイヤーの隊員 %08lX: 600番 %lu 段階 +80=%lu 相手 +84=%08lX +8C=%08lX 位置 %.0f,%.0f 行き先 %.0f,%.0f / 動く物の位置 %.0f,%.0f\r\n",
            g, rdw(g + 0x74), rdw(g + 0x80), rdw(g + 0x84), rdw(g + 0x8C), *(volatile float *)(g + 0x00), *(volatile float *)(g + 0x08),
            *(volatile float *)(g + 0x30), *(volatile float *)(g + 0x38), *(volatile float *)(abUnit + 0x34), *(volatile float *)(abUnit + 0x3C));
    }
    {   /* (70) ボタンの調べ */
        int k, nu = 0;
        DWORD sum = 0, pl = 0, b9 = rdw(g_base + A(0x9C39C8)), pt = rdw(g_base + A(0x9C39E4)), p1 = pt ? rdw(pt + 0x110) : 0xFFFF;
        for (k = 0; k < 150; k++) { if ((DWORD)k == p1) pl = ab_unitWrites[k]; else if (ab_unitWrites[k]) { nu++; sum += ab_unitWrites[k]; } }
        (void)b9;
        fprintf(f, "[オートバトル] AI がボタンを書いた回数: プレイヤー %lu / 他の武将 1 人あたり %lu(%d 人)。数えたフレーム プレイヤーの AI %lu / 他の AI %lu / 自分のパッド %lu\r\n",
            pl, nu ? sum / nu : 0, nu, ab_statFrames[0], ab_statFrames[1], ab_statFrames[2]);
        fprintf(f, "[オートバトル] 戦っている時の行動: 数えた回数 プレイヤー %lu / ほかの武将 %lu、AI の強さ(平均) %.1f / %.1f、+E4(平均) %.0f / %.0f\r\n",
            ab_actN[0], ab_actN[1], ab_actN[0] ? (double)ab_lvSum[0] / ab_actN[0] : 0.0, ab_actN[1] ? (double)ab_lvSum[1] / ab_actN[1] : 0.0,
            ab_actN[0] ? (double)ab_e4Sum[0] / ab_actN[0] : 0.0, ab_actN[1] ? (double)ab_e4Sum[1] / ab_actN[1] : 0.0);
        {
            char b1[400], b2[400]; int n1 = 0, n2 = 0;
            b1[0] = b2[0] = 0;
            for (k = 0; k < 256; k++) {
                if (ab_da[k] && n1 < 380) n1 += snprintf(b1 + n1, sizeof(b1) - n1, " %d:%lu", k, ab_da[k]);
                if (ab_d9[k] && n2 < 380) n2 += snprintf(b2 + n2, sizeof(b2) - n2, " %d:%lu", k, ab_d9[k]);
            }
            fprintf(f, "[オートバトル] プレイヤーの +DA=%u +D9=%u(入れる前 %lu / %lu)、引っかかりを抜けた回数 %lu(うちジャンプまでした %lu)、設置物を置きに行かせなかった %lu 回\r\n",
                abUnit ? *(volatile BYTE *)(abUnit + 0xDA) : 0, abUnit ? *(volatile BYTE *)(abUnit + 0xD9) : 0, ab_savedDA, ab_savedD9, ab_stuckCount, ab_jumpCount, abNoInstCount);
        if (abStratOn) fprintf(f, "[オートバトル] (258) 秘計を AI と同じに判断させた %lu 回 / 設置型を飛ばした %lu 回\r\n", abStratCnt, abInstSkip);
        if (afOnCfg) { static const char *an[] = {"天", "地", "人"};
            fprintf(f, "[オートバトル] (260) 相性で武器を切り替え: 相性を見た %lu 回 / R1 を押した %lu 回(切り替わった %lu・変わらなかった %lu)/ 範囲に敵の武将がいない %lu 回 / ゲームの判定と違った %lu 回",
                afEval, afPress, afOk, afFail, afNoTgt, afMis);
            if (afPress) fprintf(f, "(最後: 自分 %s → %s、相手 %s・番号 %lu)", an[afLast[0] % 3], an[afLast[1] % 3], an[afLast[2] % 3], afLast[3]);
            fprintf(f, "\r\n"); }
        if (afAiOn[0] || afAiOn[1])
            fprintf(f, "[AI の武器の切り替え] (261) 相性で R1: 味方 見た %lu・押した %lu(良くなった %lu・変わらない %lu)/ 敵 見た %lu・押した %lu(良くなった %lu・変わらない %lu)\r\n",
                afaEval[0], afaPress[0], afaBetter[0], afaSame[0], afaEval[1], afaPress[1], afaBetter[1], afaSame[1]);
            fprintf(f, "[オートバトル] プレイヤーの +D4=%08lX(入れる前の bit4 %s)/ 戦っている武将の +D4 全員にある %08lX・誰かにある %08lX\r\n",
                abUnit ? rdw(abUnit + 0xD4) : 0, ab_savedD4 ? "有" : "無", ab_d4And, ab_d4Or);
            fprintf(f, "[オートバトル] 戦っている時に相手(+0x90)がいた割合 プレイヤー %.0f%% / ほか %.0f%%、相手の +D4 bit6 プレイヤー %.0f%% / ほか %.0f%%\r\n",
                ab_actN[0] ? 100.0 * ab_tgt[0] / ab_actN[0] : 0.0, ab_actN[1] ? 100.0 * ab_tgt[1] / ab_actN[1] : 0.0,
                ab_tgt[0] ? 100.0 * ab_tgt40[0] / ab_tgt[0] : 0.0, ab_tgt[1] ? 100.0 * ab_tgt40[1] / ab_tgt[1] : 0.0);
            fprintf(f, "[オートバトル] 攻撃の条件(ゲームのスレッドで %lu 回): +6FCE70 真 %lu(+6F1580 真 %lu、+6DB290 真 %lu、体の状態 0 %lu、生きている %lu、命令 0x11 %lu / 9 %lu、+DA=0x17 %lu、部隊 bit7 %lu)、相手あり %lu(600 以内 %lu)、種類を武将の道で決めた回数 %lu\r\n",
                abp_n, abp_fce70, abp_f1580, abp_db290, abp_st0, abp_alive, abp_o11, abp_o9, abp_da17, abp_g80, abp_tgt, abp_near, abDACount);
            fprintf(f, "[オートバトル] ほかの武将の +DA(種類:回数)%s\r\n[オートバトル] ほかの武将の +D9%s\r\n", b1, b2);
        }
        for (k = 0; k < 256; k++)
            if ((ab_actN[0] && ab_act[0][k] * 200 >= ab_actN[0]) || (ab_actN[1] && ab_act[1][k] * 200 >= ab_actN[1]))
                fprintf(f, "[オートバトル] 行動 %3d (0x%02X): プレイヤー %4.1f%% / ほかの武将 %4.1f%%\r\n", k, k,
                    ab_actN[0] ? 100.0 * ab_act[0][k] / ab_actN[0] : 0.0, ab_actN[1] ? 100.0 * ab_act[1][k] / ab_actN[1] : 0.0);
        for (k = 0; k < 64; k++)
            if (ab_bits[0][k] || ab_bits[1][k] || ab_bits[2][k])
                fprintf(f, "[オートバトル] ボタンのビット %2d: プレイヤーの AI %lu / 他の AI %lu / 自分のパッド %lu\r\n", k, ab_bits[0][k], ab_bits[1][k], ab_bits[2][k]);
        if (abMaskLo != 0xFFFFFFFFu || abMaskHi != 0xFFFFFFFFu)
            fprintf(f, "[オートバトル] 入れないボタン(BlockAiBits): 下位 %08lX / 上位 %08lX\r\n", ~abMaskLo, ~abMaskHi);
    }
    {
        int k, n1 = 0, n2 = 0;
        char b1[600], b2[600];
        b1[0] = b2[0] = 0;
        for (k = 0; k < 256; k++) {
            if (ea_tid[0][k] && n1 < 560) n1 += snprintf(b1 + n1, sizeof(b1) - n1, " %d:%lu", k, ea_tid[0][k]);
            if (ea_tid[1][k] && n2 < 560) n2 += snprintf(b2 + n2, sizeof(b2) - n2, " %d:%lu", k, ea_tid[1][k]);
        }
        fprintf(f, "[敵の攻撃力] 当てた回数 拠点兵長 %lu / 遊撃隊長 %lu / 兵 %lu(倍率 %.2f / %.2f / %.2f)、倍率を掛けた %lu、当てた側が見つからない %lu、武将 %lu\r\n",
            ea_cnt[0], ea_cnt[1], ea_cnt[2], cfg.eaDmg[0], cfg.eaDmg[1], cfg.eaDmg[2], ea_cnt[3], ea_cnt[4], ea_cnt[5]);
        {
            static const char *nm[3] = {"拠点兵長", "遊撃隊長", "兵"};
            int c;
            {
                DWORD d = rdw(g_base + A(0x9C39F4));
                fprintf(f, "[敵の攻撃の頻度] 難易度 +30=%ld +34=%ld、調べた時間 %.0f 秒\r\n", d ? (long)rdw(d + 0x30) : -1L, d ? (long)rdw(d + 0x34) : -1L, (es_t1 - es_t0) / 1000.0);
            }
            for (c = 0; c < 3; c++) {
                char b[700]; int n = 0, a;
                b[0] = 0;
                for (a = 0; a < 256; a++) if (es_n[c] && es_act[c][a] * 100 >= es_n[c] && n < 600) n += snprintf(b + n, sizeof(b) - n, " 0x%02X:%.0f%%", a, 100.0 * es_act[c][a] / es_n[c]);
                fprintf(f, "[敵の攻撃の頻度] %s: 倍率 %.2f、+E4 を変えた回数 %lu、数えた %lu、AI の強さ %.1f、+E4 %.0f、待ち +C0 がある割合 %.0f%%(平均 %.0f)、行動%s\r\n", nm[c], cfg.eaRate[c], es_e4Count[c], es_n[c],
                    es_n[c] ? (double)es_lv[c] / es_n[c] : 0.0, es_n[c] ? (double)es_e4s[c] / es_n[c] : 0.0, es_n[c] ? 100.0 * es_c0n[c] / es_n[c] : 0.0,
                    es_c0n[c] ? (double)es_c0[c] / es_c0n[c] : 0.0, b);
                n = 0; b[0] = 0;
                for (a = 0; a < 32; a++) if (es_d9[c][a] && n < 600) n += snprintf(b + n, sizeof(b) - n, " %d:%lu", a, es_d9[c][a]);
                fprintf(f, "[敵の攻撃の頻度] %s: 表の行 +D9%s(行を変えた %lu 回、設定 %d)、難易度を変えた %lu 回(設定 %d、AI の間だけ書き換えた %lu 回)\r\n", nm[c], b, es_rowCount[c], cfg.eaRow[c], es_diffCount[c], cfg.eaDiff[c], es_swapCount[c]);
                n = 0; b[0] = 0;
                for (a = 0; a < 256; a++) if (es_ent[c][a] && es_ent[c][a] * 100 >= es_enterN[c] && n < 600) n += snprintf(b + n, sizeof(b) - n, " 0x%02X:%lu", a, es_ent[c][a]);
                fprintf(f, "[敵の攻撃の頻度] %s: 新しく選んだ行動 %lu 回(1 人 1 秒あたり %.2f 回)%s\r\n", nm[c], es_enterN[c],
                    es_n[c] ? es_enterN[c] / (es_n[c] * 0.03) : 0.0, b);
            }
        }
        fprintf(f, "[敵の攻撃力] 当てた側の TypeID(本体:回数)%s\r\n[敵の攻撃力] 当てた側の TypeID(随伴:回数)%s\r\n", b1, b2);
    }
    {
        char b[900]; int n = 0, k;
        b[0] = 0;
        for (k = 0; k < 256; k++) if (of_ent[k] && (k == 2 || k == 3 || k == 4 || k == 5 || k == 0x1F || of_ent[k] * 50 >= of_entN) && n < 860) n += snprintf(b + n, sizeof(b) - n, " 0x%02X:%lu", k, of_ent[k]);
        fprintf(f, "[武将の行動] 新しく選んだ行動 %lu 回(設定 AirRecoverChance %d):%s\r\n", of_entN, cfg.airChance, b);
        fprintf(f, "[武将の行動] 受け身の後に選んだ: 何もしない %lu / 無双 %lu / チャージ %lu / 攻撃 %lu / ジャンプ %lu(設定 %d / %d / %d / %d %%、%d フレーム後)\r\n",
            am_aftCnt[0], am_aftCnt[1], am_aftCnt[2], am_aftCnt[3], am_aftCnt[4], cfg.airAfter[0], cfg.airAfter[1], cfg.airAfter[2], cfg.airAfter[3], cfg.airDelay);
        fprintf(f, "[武将の行動] 飛ばされ続けて選んだ: 何もしない %lu / 無双 %lu / チャージ %lu / 攻撃 %lu / ジャンプ %lu(設定 %d / %d / %d / %d %%、%d フレーム続いたら)\r\n",
            am_stkCnt[0], am_stkCnt[1], am_stkCnt[2], am_stkCnt[3], am_stkCnt[4], cfg.airStk[0], cfg.airStk[1], cfg.airStk[2], cfg.airStk[3], cfg.airStuck);
        fprintf(f, "[武将の行動] ボタンを入れたフレーム: 無双 %lu / チャージ %lu / 攻撃 %lu / ジャンプ %lu\r\n", am_pressCnt[1], am_pressCnt[2], am_pressCnt[3], am_pressCnt[4]);
        if (cfg.idleSec) {
            int k, n = 0;
            char b[400];
            b[0] = 0;
            for (k = 0; k < 256; k++) if (idAct[k] && n < 360) n += snprintf(b + n, sizeof(b) - n, " 0x%02X:%lu", k, idAct[k]);
            fprintf(f, "[立ったままの武将] 選び直させた %lu 回(相手なし %lu / 相手が倒れていた %lu / 相手が遠い %lu / 相手あり %lu、相手を外した %lu)、%d 秒\r\n",
                idKick, idKickNone, idKickDead, idKickFar, idKickOk, idClear, cfg.idleSec);
            fprintf(f, "[立ったままの武将] その時の行動:%s\r\n", b);
        }
        if (cfg.npcUnstuck || cfg.abEnable)
            fprintf(f, "[引っかかり] ほかの武将が抜けた %lu 回(うちジャンプまで %lu)/ 数えなかった: 攻撃を受けていた %lu・自分で攻撃していた %lu・相手が近い %lu(%.1f 秒・距離 %d)\r\n",
                us_count, us_jumpCount, us_hitSkip, us_atkSkip, us_fightSkip, cfg.abStuckMs / 1000.0, cfg.abStuckDist);
        fprintf(f, "[武将の行動] 飛ばされ続けの調べ: 空中(体の状態 0x19)を見た回数 %lu、一番長く空中にいた %lu フレーム\r\n", am_jugSeen, am_jugMax);
    }
    if (cfg.armyProbe) army_status(f);   /* (168) */
    if (situR[1] > 0 || situCnt) {   /* (182) */
        DWORD pb = rdw(g_base + A(0x9C39E0)), g0 = 0, g1 = 0;
        if (pb && !IsBadReadPtr((void *)(pb + 0x77C60), 0x38)) { g0 = rdw(pb + 0x77C68); g1 = rdw(pb + 0x77C84); }
        {   DWORD pb2 = rdw(g_base + A(0x9C39E0)), i2, c3[4] = {0, 0, 0, 0};
        if (pb2 && !IsBadReadPtr((void *)(pb2 + 0xDC5BC), 20 * 0x2E8)) {
            for (i2 = 0; i2 < 20; i2++) { DWORD o = rdw(pb2 + 0xDC5BC + i2 * 0x2E8 + 0x1E0); c3[o < 3 ? o : 3]++; }
            fprintf(f, "[戦況] 今の拠点の持ち主(20 か所の記録): 軍 0 = %lu / 軍 1 = %lu / なし(2) = %lu / ほか = %lu\r\n", c3[0], c3[1], c3[2], c3[3]);
        }
    }
    if (sbCnt) fprintf(f, "[戦況] 開始の拠点 %lu 回(最後: 本陣以外 %lu のうち 軍 0 が %lu → %lu、自軍 = 軍 %lu、兵力 %lu / %lu、最少 %lu・最多 %lu)\r\n", sbCnt, sbN, sbK[0], sbK[1], sbSide, sbX, sbY, sbMin, sbMax);
    fprintf(f, "[戦況] 書き換えた %lu 回(最後: 自軍 = 軍 %lu、兵力 %lu / %lu → %lu / %lu、倍率 %.2f、値 %lu / %lu / %lu)。今のゲージ 軍 0 = %ld / 軍 1 = %ld\r\n",
            situCnt, situSide, situOrig[0], situOrig[1], situNew[0], situNew[1], situRatio, situParam[0], situParam[1], situParam[2], (long)g0, (long)g1);
    }
    {
        DWORD pp = rdw(g_base + A(0x9D0D5C));
        fprintf(f, "[疲労] 戦場から帰った時に足す疲労: %s %.2f(+385870 を通った %lu 回、元の値 %ld)\r\n", fatFix >= 0 ? "いつも" : "ゲーム本来 ×", fatFix >= 0 ? (double)fatFix : (double)fatMul, fatCnt, pp ? (long)rdw(pp + 0x2E0) : -1L);
        {   DWORD recs = rdw(g_base + A(0x9C3B8C)), pi = rdw(g_base + A(0x9DAE84));
            int id = -1;
            if (pi && !IsBadReadPtr((void *)(pi + 0x2298), 2)) id = *(volatile short *)(pi + 0x2298);
            if (recs && id >= 0 && id <= 0x836 && !IsBadReadPtr((void *)(recs + id * 0xD4), 0xD4)) {
                BYTE *r = (BYTE *)(recs + id * 0xD4);
                fprintf(f, "[疲労] 自分(記録 %d)の能力の元(疲労で下がる前・装備なし): 体力 %u / 攻撃 %u / 防御 %u / 統率 %u、疲労 %u\r\n", id,
                    *(WORD *)(r + 0x4C), *(WORD *)(r + 0x4E), *(WORD *)(r + 0x50), *(WORD *)(r + 0x52), r[0x71]);
            }
        }
        fprintf(f, "[疲労] 能力の表を書き換えた %lu 回(形が違い飛ばした %lu、最後の呼び出し元 +%06lX)\r\n", ftCnt, ftSkip, ftLast);
        if (pp) fprintf(f, "[疲労] 能力が下がる疲労の境目(ゲームの値 ÷ 1000): 重い %ld 以上 / 中 %ld 以上 / 軽い %ld 以上(P2CC / P2D0 / P2D4)\r\n", (long)rdw(pp + 0x2CC) / 1000, (long)rdw(pp + 0x2D0) / 1000, (long)rdw(pp + 0x2D4) / 1000);
    }
    if (cfg.bpOn) battle_probe_status(f);   /* (181) */
    if (gwMode) gw_status(f);   /* (183) */
    if (boOn) bo_status(f);     /* (264) */
    fprintf(f, "[乱数] 種に時刻を混ぜた %lu 回(RandomSeed=%d)、今のゲームの種 %08lX\r\n", rsCnt, rsOn, rdw(g_base + A(0x9C3DF4)));
    if (pdOn) fprintf(f, "[武将の名前の書き出し] DW8E_Persons.txt に %lu 回書いた\r\n", pdCnt);
    if (msKeep || usFwdMs || hzMs || hzHits || cfg.faceTgt == 3 || cfg.faceAI == 2)
        fprintf(f, "[AI の追加] (205) 無双ゲージを足した %lu 回(オートを切って 0 にした %lu 回)、斜め前へ歩いた %lu 回、無双を避けた %lu / 続けて当たって下がった %lu(うちガード %lu)\r\n",
                msKeepCnt, msZeroCnt, us_fwdCount, hz_cnt[0], hz_cnt[1], hz_cnt[2]);
    if (apOn) atk_probe_status(f);
    if (buOn || buT) { int i2, k2; fprintf(f, "[拠点強化のコスト] (220) 争覇 レベルアップ %lu 回・改築 %lu 回 / フリー %lu・%lu 回 計算、最後 %s 種類 %lu Lv番号 %lu %s → %lu。ゲームの表 %08lX(種類 0 本陣〜5 防御: 0 / Lv2,Lv3,Lv4 / 改築 Lv1〜4 / ?):\r\n",
        buCalls[0][0], buCalls[0][1], buCalls[1][0], buCalls[1][1], buLast[0] ? "改築" : "レベルアップ", buLast[1], buLast[2], buLast[3] ? "フリー" : "争覇", buLast[4], buT);
        if (buT) for (i2 = 0; i2 < 6; i2++) { fprintf(f, "  種類 %d:", i2); for (k2 = 0; k2 < 9; k2++) fprintf(f, " %lu", buOrig[i2 * 9 + k2]); fprintf(f, "\r\n"); } }
    if (bsOn || bsDurOn) fprintf(f, "[拠点の種類・耐久力] (218) 見た通常拠点 %lu、置き換え 味方 %lu / 敵 %lu、書き直し %lu、耐久力に倍率 %lu 個。(234) 兵の数を増やした 味方 %lu / 敵 %lu。最後:%s\r\n",
                                 bsCnt[0], bsCnt[1], bsCnt[2], bsReapply, bsDurCnt, bsGarrCnt[0], bsGarrCnt[1], bsLastTxt[0] ? bsLastTxt : " (無し)");
    if (cqMapN) fprintf(f, "[争覇の戦場] (217) 置き換えた %lu 回。最後に見た 地域 %lu / 戦場 %lu / 種類 %lu\r\n", cqCnt, cqLast[0], cqLast[1], cqLast[2]);
    if (tbOn) { DWORD k; fprintf(f, "[HP ゲージの調べ] (229) +7A77A0 の呼び出し(呼び出し元: 回数 最大 今):");
        for (k = 0; k < tbN && k < 16; k++) { float a, b; memcpy(&a, &tbLog[k][1], 4); memcpy(&b, &tbLog[k][2], 4); fprintf(f, " +%06lX:%lu %.0f %.0f", tbLog[k][0], tbLog[k][3], (double)a, (double)b); }
        fprintf(f, "\r\n"); }
    if (bqOn) { DWORD k; fprintf(f, "[拠点のまわりの敵] (232) %d 以内。拠点ごとに 一番多かった時(番号: 敵の数 / 拠点兵長 / 種類 Lv / 耐久力 今・素・最大 / 戦場の全員 / 敵軍の全員 / 見た回数):\r\n", bqRange);
        for (k = 0; k < 20; k++) if (bqTab[k].seen) fprintf(f, "  %lu: %lu 人 / 兵長 %lu / 種類 %lu Lv%lu / %lu・%lu・%lu / 全員 %lu / 敵 %lu / %lu 回\r\n", k, bqTab[k].maxN, bqTab[k].captains, bqTab[k].type, bqTab[k].lv,
                                                       bqTab[k].dur, bqTab[k].durBase, bqTab[k].durMax, bqTab[k].alive, bqTab[k].enemyAll, bqTab[k].seen);
        for (k = 0; k < 20; k++) if (bqTab[k].seen) {   /* (237) */
            int q;
            fprintf(f, "  拠点 %lu のまわりの敵の 組(番号:人数):", k);
            for (q = 0; q < 16 && bqGrp[k][q][1]; q++) fprintf(f, " %lu:%lu", bqGrp[k][q][0], bqGrp[k][q][1]);
            fprintf(f, " / TypeID(番号:人数):");
            for (q = 0; q < 16 && bqTy[k][q][1]; q++) fprintf(f, " %lu:%lu", bqTy[k][q][0], bqTy[k][q][1]);
            fprintf(f, "\r\n");
        }
        {   /* (233) 見た拠点どうしで違う所(位置 +0x00〜+0x10 とつながり +0x18〜+0x34 は除く) */
            DWORD o, kk; int nseen = 0;
            for (k = 0; k < 20; k++) if (bqTab[k].seen) nseen++;
            if (nseen >= 2) {
                fprintf(f, "  拠点の記録で違う所(+場所: 番号=値):\r\n");
                for (o = 0x38 / 4; o < 0x2E8 / 4; o++) {
                    DWORD v0 = 0xFFFFFFFF; int diff = 0, first = 1;
                    for (k = 0; k < 20; k++) if (bqTab[k].seen) { if (first) { v0 = bqRec[k][o]; first = 0; } else if (bqRec[k][o] != v0) diff = 1; }
                    if (!diff) continue;
                    fprintf(f, "   +%03lX:", o * 4);
                    for (kk = 0; kk < 20; kk++) if (bqTab[kk].seen) fprintf(f, " %lu=%ld", kk, (long)bqRec[kk][o]);
                    fprintf(f, "\r\n");
                }
            }
            {   /* (235) 拠点の +0x48〜 の部隊(組 [9C39E0]+0x628+番号×0x1BC)。拠点ごとの組の番号の並びと、最初の組どうしで違う所 */
                DWORD b0 = rdw(g_base + A(0x9C39E0)), gi[20], o2;
                int ng = 0;
                for (k = 0; k < 20; k++) if (bqTab[k].seen) {
                    DWORD q;
                    fprintf(f, "  拠点 %lu の組:", k);
                    for (q = 0; q < 12; q++) fprintf(f, " %lu", bqRec[k][0x48 / 4 + q]);
                    fprintf(f, "\r\n");
                }
                for (k = 0; k < 20; k++) {   /* (238) 拠点の兵の組 = まわりの敵で一番多い組(162 + 拠点の番号 だった) */
                    int q; DWORD bn = 0;
                    gi[k] = 0xFFFFFFFF;
                    if (!bqTab[k].seen) continue;
                    for (q = 0; q < 16; q++) if (bqGrp[k][q][1] > bn && bqGrp[k][q][0] < 0xFA) { bn = bqGrp[k][q][1]; gi[k] = bqGrp[k][q][0]; }
                    (void)bn;
                }
                /* (236) 組の隊員(組 +0x160 = 600 番の行の番号の並び(word)、+0x168 = 数)。600 番の行: +0x44 TypeID / +0x30 種類 / +0x1C 隊の中の番号 / +0x38 HP の割合 */
                if (b0 && !IsBadReadPtr((void *)(b0 + 0x628), 0xFA * 0x1BC))
                    for (k = 0; k < 20; k++) if (gi[k] < 0xFA) {
                        DWORD g = b0 + 0x628 + gi[k] * 0x1BC, arr = rdw(g + 0x160), cnt = rdw(g + 0x168), q, alive = 0;
                        fprintf(f, "  拠点 %lu の兵の組 %lu: 隊員 %lu 人(+0x54=%lu +0x84=%lu +0x88=%lu +0x64=%08lX +0x68=%08lX):", k, gi[k], cnt, rdw(g + 0x54), rdw(g + 0x84), rdw(g + 0x88), rdw(g + 0x64), rdw(g + 0x68));
                        if (arr && cnt < 600 && !IsBadReadPtr((void *)arr, cnt * 2))
                            for (q = 0; q < cnt; q++) {
                                DWORD m = *(volatile WORD *)(arr + q * 2);
                                if (m >= 600) { fprintf(f, " [%lu]", m); continue; }
                                {   DWORD e = b0 + 0x1B7C0 + m * 0x268;
                                    if ((int)rdw(e + 0x38) > 0) alive++;
                                    if (q < 24) fprintf(f, " %lu(T%lu/%lu/#%lu/%ld 兵%ld/%ld 減%ld)", m, rdw(e + 0x44), rdw(e + 0x30), rdw(e + 0x1C), (long)rdw(e + 0x38), (long)rdw(e + 0x28), (long)rdw(e + 0x24), (long)rdw(e + 0x4C)); }
                            }
                        fprintf(f, " … HP あり %lu\r\n", alive);
                    }
                for (k = 0; k < 20; k++) if (gi[k] < 0xFA) ng++;
                if (b0 && ng >= 2 && !IsBadReadPtr((void *)(b0 + 0x628), 0xFA * 0x1BC)) {
                    fprintf(f, "  拠点の兵の組で違う所(+場所: 拠点=値):\r\n");
                    for (o2 = 0; o2 < 0x1BC; o2 += 4) {
                        DWORD v0 = 0; int diff = 0, first = 1;
                        for (k = 0; k < 20; k++) if (gi[k] < 0xFA) { DWORD v = bqGRec[k][o2 / 4]; if (first) { v0 = v; first = 0; } else if (v != v0) diff = 1; }
                        if (!diff) continue;
                        fprintf(f, "   +%03lX:", o2);
                        for (k = 0; k < 20; k++) if (gi[k] < 0xFA) fprintf(f, " %lu=%ld", k, (long)bqGRec[k][o2 / 4]);
                        fprintf(f, "\r\n");
                    }
                }
            }
        } }
    if (gsN[0] || gsN[1]) fprintf(f, "[拠点の兵の数] (241) 隊員の兵の上限を上げた 敵 %lu 回(%d)/ 味方 %lu 回(%d)、最後の行 %lu / %lu\r\n", gsCnt[0], gsN[0], gsCnt[1], gsN[1], gsRows[0], gsRows[1]);
    if (bqOn) {   /* (240) */
        int k, w;
        fprintf(f, "[拠点の兵の組] (240) 組 162+番号 / 142+番号。番号(持ち主 耐久力): 隊員 / 連れている兵 今・最大・最初 / 上限 今・最大・最初 / 減 / 残り +0xF8/+0xFC / 時計 +0x11C/+0x120 / +0x174\r\n");
        for (w = 0; w < 2; w++) for (k = 0; k < 20; k++) { BgEnt *e = &bgTab[w][k]; if (!e->seen || !e->n) continue;
            fprintf(f, "  %s 拠点 %d(軍 %lu 耐久 %ld): %lu 人 / 兵 %lu・%lu・%lu / 上限 %lu・%lu・%lu / 減 %lu / %lu/%lu / %lu/%lu / %ld\r\n", w ? "142+" : "162+", k, e->owner, (long)e->dur, e->n, e->s28, e->m28, e->f28, e->s24, e->m24, e->f24, e->s4c, e->st, e->stMax, e->tc, e->tp, (long)e->g174); }
    }
    if (dlMode) fprintf(f, "[防御拠点の体力] (227) 見つけた %lu 回、掛け直した プレイヤー %lu 回 / 武将 %lu 回。プレイヤー: 軍 %d / 防御拠点 %d 個 / 倍率 %.3f / 最大 HP %.0f(行の番号 %lu)\r\n", dlCnt[0], dlCnt[1], dlCnt[2], dlLastArmy, dlLastCnt, dlLastM, dlLastHp, dlDbgRow);
    if (rgOn && (rfPct[0] || rfPct[1])) fprintf(f, "[ガードの後] (221) ジャンプ攻撃 %lu 回 / 近づいてコンボ %lu 回 / いつもどおり %lu 回\r\n", rfCnt[1], rfCnt[2], rfCnt[0]);
    if (rgOn) {
        int k;
        fprintf(f, "[相手の攻撃にガード] (216) 試した/ガードした: 通常 %lu/%lu チャージ %lu/%lu 武器切り替え %lu/%lu EX %lu/%lu 暴風連撃 %lu/%lu。動きの種類(全員:プレイヤー):",
                rgTry[1], rgDo[1], rgTry[2], rgDo[2], rgTry[3], rgDo[3], rgTry[6], rgDo[6], rgTry[7], rgDo[7]);
        for (k = 0; k < 16; k++) if (rgSeenAll[k]) fprintf(f, " %d=%lu:%lu", k, rgSeenAll[k], rgSeenPl[k]);
        fprintf(f, "\r\n");
    }
    if (acW != 1.0 || acH != 1.0) fprintf(f, "[空中攻撃の範囲] (213) 範囲を広げた記録 %lu 個(読み直して掛け直した %lu 回)、空中でない時の範囲つきの当たり %lu 回\r\n", acN, acReapply, acGround);
    if (ukFace || aeMs)
        fprintf(f, "[AI の追加] (213) 受身の後 AI のスティックを相手へ %lu 回\r\n", ukStickCnt);
    if (ukFace || aeMs)
        fprintf(f, "[AI の追加] (208) 受身で相手の方を向いた %lu 回、空中でやられ続けて受身の条件を真にした %lu 回 → 受身 %lu 回 → 空中無双を押した %lu 回(一番長く空中 %lu ミリ秒)\r\n",
                ukFaceCnt, aeForce, aeUkemi, aeMusouCnt, aeLongest);
    if (aeMs) {   /* (221) */
        DWORD k, n = aePlN < 40 ? aePlN : 40;
        fprintf(f, "[空中の調べ] (221) 見張り %lu 回、受身以外の行(無双など)は真にしなかった %lu 回。プレイヤーの動作の移り変わり(新しい順: 動作 / 空中 / 攻撃の種類 / 空中の数え ミリ秒):\r\n ", aeTicks, aeOtherRow);
        for (k = 0; k < n; k++) { DWORD *L = aePlLog[(aePlN - 1 - k) % 40]; fprintf(f, " %lu/%lu/%lu/%lu", L[1], L[2] & 1, L[2] >> 8, L[3]); }
        fprintf(f, "\r\n");
    }
    if (gmSide || gmBack || hzMs || hzHits) {
        int k = (cal_c[1] * cal_c[1] + cal_s[1] * cal_s[1] > cal_c[0] * cal_c[0] + cal_s[0] * cal_s[0]) ? 1 : 0;
        double rr = cal_n ? sqrt(cal_c[k] * cal_c[k] + cal_s[k] * cal_s[k]) / cal_n : 0;
        fprintf(f, "[AI の追加] (207) ガードしたまま 横 %lu / 下がる %lu / 動かない %lu、歩かせた %lu フレーム(相手が分からない %lu)、"
                   "向きの関係 %lu 件 %s 差 %.0f 度 そろい %.2f(1 に近いほど確か)\r\n",
                gm_cnt[0], gm_cnt[1], gm_cnt[2], fd_cnt, fd_fail, cal_n, k ? "a=−角度+" : "a=角度+",
                cal_n ? atan2(cal_s[k], cal_c[k]) * 57.29578 : 0.0, rr);
    }
    if (cfg.armyProbe || cfg.fsStage >= 0) {   /* (174) */
        DWORD k;
        fprintf(f, "[戦場の番号の調べ] 一覧に足した番号を出した %lu 回。確定の時に置き換えた %lu 回 / 後から置き換えた %lu 回。変化(新しい順。何秒前 / 場面 / +610 / 戦場の番号 +612 / 地域 +63E / 種類 +640):", fsExtraCnt, fsCommitCnt, fs_set);
        for (k = 0; k < 16 && k < fs_logN; k++) { DWORD *L = fs_log[(fs_logN - 1 - k) & 15]; fprintf(f, " [%lu 秒前 / %lu / %lu / %lu / %lu / %lu]", (GetTickCount() - L[0]) / 1000, L[1], L[2], L[3], L[4], L[5]); }
        (void)0;
        fprintf(f, "\r\n");
    }
    if (cfg.frqOn) {   /* (172) */
        DWORD k;
        fprintf(f, "[フリーモードの依頼戦] 旅団長を見つけた %lu 回、候補 %lu 人、候補なし %lu 回。差し替えた %lu 回(最近: TypeID, 元の人 → 新しい人):", frq_seen, frq_nc, frq_noCand, frq_cnt);
        for (k = 0; k < 8 && k < frq_logN; k++) { DWORD *L = frq_last[(frq_logN - 1 - k) & 7]; fprintf(f, " [%lu, %lX → %lX]", L[0], L[1], L[2]); }
        fprintf(f, "\r\n");
    }
    if (!cfg.fpOn[0] || !cfg.fpOn[1] || !cfg.fpOn[2])   /* (169) */
        fprintf(f, "[フリーモードのランダム設定] 絞った %lu 回(最後: 候補 %lu 人 → %lu 人)、残りが 16 人より少なく絞らなかった %lu 回\r\n", fp_cnt, fp_in, fp_out, fp_short);
    if (cfg.growMul[0] != 1.0 || cfg.growMul[1] != 1.0 || cfg.xpProbe) {   /* (165) */
        DWORD pi = rdw(g_base + A(0x9DAE84)), recs = rdw(g_base + A(0x9C3B8C)), k;
        int pid = (pi && !IsBadReadPtr((void *)(pi + 0x2298), 2)) ? *(volatile short *)(pi + 0x2298) : -1;
        fprintf(f, "[自分以外の成長の調べ] 自分の記録 %d(国 %d)。毎月の成長の最近(記録, edi, edx → edi, edx):", pid,
            (pid >= 0 && pid <= 0x836 && recs) ? *(volatile signed char *)(recs + pid * 0xD4 + 0x66) : -99);
        for (k = 0; k < 8 && k < gm_logN; k++) { DWORD *L = gm_log[(gm_logN - 1 - k) & 7]; fprintf(f, " [%ld, %ld, %ld → %ld, %ld]", (long)L[0], (long)L[1], (long)L[2], (long)L[3], (long)L[4]); }
        fprintf(f, "\r\n    経験値が増えた 倍率を掛けた %lu 回 / 掛けていない %lu 回。掛けていない最近(記録, 前 → 後, 月):", xp_hookedCnt, xp_unhooked);
        for (k = 0; k < 16 && k < xp_ringN; k++) { DWORD *R = xp_ring[(xp_ringN - 1 - k) & 15]; fprintf(f, " [%lu, %lu → %lu, %lu]", R[0], R[1], R[2], R[3]); }
        fprintf(f, "\r\n    差で倍率を掛けた 自分の国 %lu / 他国・在野 %lu 回、読み込みとみなして取り直した %lu 回", xp_scaled[0], xp_scaled[1], xp_skipLoad);
        fprintf(f, "\r\n    見張り %lu 人(記録 %ld %ld %ld %ld、付けたスレッド %lu)。書いた場所:", xp_watchN, (long)xp_watchId[0], (long)xp_watchId[1], (long)xp_watchId[2], (long)xp_watchId[3], xp_watchSet);
        for (k = 0; k < 16 && xp_hitEip[k]; k++) fprintf(f, " +%lX × %lu", xp_hitEip[k], xp_hitCnt[k]);
        fprintf(f, "(ほか %lu)\r\n", xp_hitOther);
    }
    if (cfg.growMul[0] != 1.0 || cfg.growMul[1] != 1.0)   /* (164) */
        fprintf(f, "[自分以外の成長] 倍率 自分の国 %.2f / 他国・在野 %.2f。掛けた回数(自分の国 / 他国): 毎月 %lu / %lu、戦場 %lu / %lu、コマンド %lu / %lu\r\n",
            cfg.growMul[0], cfg.growMul[1], grow_cnt[0][0], grow_cnt[0][1], grow_cnt[1][0], grow_cnt[1][1], grow_cnt[2][0], grow_cnt[2][1]);
    if (cfg.expMul[0] != 1.0 || cfg.expMul[1] != 1.0 || cfg.expMul[2] != 1.0 || cfg.expCmdRand || cfg.expBatRand) {
        fprintf(f, "[経験値] 戦場から帰った時: 表を書き換えた %lu 人分、足した %lu 回(合計 %ld、倍率 %.2f、±%d%%)\r\n", exp_calcCnt, exp_cnt[0], exp_out[0], cfg.expMul[0], cfg.expBatRand);
        fprintf(f, "[経験値] 戦場のミッション: %lu 回(元 %ld → 今 %ld、倍率 %.2f)\r\n", exp_cnt[1], exp_in[1], exp_out[1], cfg.expMul[1]);
        fprintf(f, "[経験値] コマンド: 表を書き換えた %lu か所(表を見つけた %lu 回、乱数を引き直した %lu 回)、足した 武将 %lu 回(合計 %ld)・プレイヤー %lu 回(合計 %ld)、倍率 %.2f(±%d%%)\r\n",
            exp_tabCnt, exp_tabSeen, exp_rerollCnt, exp_cnt[3], exp_out[3], exp_cnt[2], exp_out[2], cfg.expMul[2], cfg.expCmdRand);
        {
            int k, n = 0, i0 = exp_cmdLogN > 8 ? exp_cmdLogN - 8 : 0;
            char b[300];
            b[0] = 0;
            for (k = i0; k < exp_cmdLogN; k++) n += snprintf(b + n, sizeof(b) - n, " %d", exp_cmdLog[k % 8][0]);
            fprintf(f, "[経験値] コマンドでプレイヤーに入った最近の量:%s\r\n", b);
        }
    }
    if (cfg.rsCapOn) {
        int oc;
        DWORD own = rs_own(&oc);
        fprintf(f, "[資源の上限] 止めた回数 自国 物資 %lu / 兵力 %lu / 金 %lu、他国 物資 %lu / 兵力 %lu / 金 %lu。自分の国 %d(記録 %08lX)",
            rs_capCnt[0][0], rs_capCnt[0][1], rs_capCnt[0][2], rs_capCnt[1][0], rs_capCnt[1][1], rs_capCnt[1][2], oc, own);
        if (own && !IsBadReadPtr((void *)own, 12)) fprintf(f, " 今 物資 %d / 兵力 %d / 金 %d", *(int *)own, *(int *)(own + 4), *(int *)(own + 8));
        fprintf(f, "\r\n");
    }
    if (cfg.rwOn[0] || cfg.rwOn[1] || cfg.rwOn[2] || cfg.rwOn[3]) {
        fprintf(f, "[報酬] コマンドの表を書き換えた %lu か所(表を見つけた %lu 回)、依頼の表 %lu か所(%lu 回)、乱数を引き直した %lu 回\r\n",
            rw_tab[0].cnt, rw_tab[0].seen, rw_tab[1].cnt, rw_tab[1].seen, rw_rerollCnt);
        fprintf(f, "[報酬] 毎月の収入 自国 %lu 回(元 物資 %ld / 兵力 %ld / 金 %ld → 今 %ld / %ld / %ld)、他国 %lu 回(元 %ld / %ld / %ld → 今 %ld / %ld / %ld)\r\n",
            inc_cnt[0], inc_in[0][0], inc_in[0][1], inc_in[0][2], inc_out[0][0], inc_out[0][1], inc_out[0][2],
            inc_cnt[1], inc_in[1][0], inc_in[1][1], inc_in[1][2], inc_out[1][0], inc_out[1][1], inc_out[1][2]);
    }
    fprintf(f, "[戦死] 再出撃できない兵力で撃破 → 確率を引いた %lu 回、うち戦死 %lu 回、DeathTroops 以上で助かった %lu 回(最後のゲーム本来の確率 %lu %%)\r\n",
        deathRolls, deathHits, deathSpared, deathLast);
    fprintf(f, "[戦死] 再出撃できる兵力だが DeathTroops 未満 → 確率を引いた %lu 回、うち戦死 %lu 回(設定 兵力 %d 未満・%d %%)\r\n",
        deathRolls2, deathHits2, cfg.deathTroops, cfg.deathPct);
    if (cfg.cmdLog || cmdCostOn || cmdRateOn) {
        DWORD t = cmd_tabPtr, i;
        fprintf(f, "[コマンド] 行った %lu 回、コストを書いた %lu か所(種類 1 → 2 にした %lu 回)\r\n", cmdSeq, cmd_writes, cmd_typeFix);
        fprintf(f, "[コマンド] 成功の乱数を引いた %lu 回、うち成功率を設定の値にした %lu 回(最後: 番号 %ld、ゲーム本来の確率 %lu %%)\r\n",
            cmdRolls, cmdRollSet, (long)cmdRollLastIdx, cmdRollLastOrig);
        if (cfg.cmdLog && t && !IsBadReadPtr((void *)t, 100 * 0xDC))
            for (i = 0; i < 100; i++) {
                BYTE *r = (BYTE *)(t + i * 0xDC);
                fprintf(f, "  番号 %2lu: +00=%3d +01=%2d  コスト(種類 %d・%d)%6d / %6d / %6d(元 %d / %d / %d・種類 %d)  報酬 %6d / %6d / %6d(対象 %d)  +A0=%d +A4=%d +D4=%d +D8=%d  成功率 %d\r\n",
                    i, r[0], (signed char)r[1], (signed char)r[0x6C], (signed char)r[0x6D], *(int *)(r + 8), *(int *)(r + 0xC), *(int *)(r + 0x10),
                    cmd_orig[i][0], cmd_orig[i][1], cmd_orig[i][2], cmd_orig[i][3],
                    *(int *)(r + 0x78), *(int *)(r + 0x7C), *(int *)(r + 0x80), *(int *)(r + 0x74),
                    *(int *)(r + 0xA0), *(int *)(r + 0xA4), *(int *)(r + 0xD4), *(int *)(r + 0xD8), cmdRate[i]);
            }
    }
    fprintf(f, "[損壊度] 倍率を掛けた 自国 %lu 回 / 他国 %lu 回(最後: 地域 %ld、%d → %d)。出撃枠: 自分の地域を守る時 %lu 回(そのまま)、攻める時 %lu 回(減らさない、最後の段階 %d)\r\n",
        td_cnt[0], td_cnt[1], (long)td_lastT, td_lastIn, td_lastOut, sortie_cnt[0], sortie_cnt[1], sortie_last);
    if (cfg.sortieFix) fprintf(f, "[出撃枠] 攻める国の側(+43A2DB)減らさない %lu / 自分の国の側(+3F3F04)そのまま %lu・減らさない %lu / (+402BA1)%lu・%lu / 自分の国の侵攻(+48ED80)%lu・%lu\r\n",
        sortie_site[1][1], sortie_site[2][0], sortie_site[2][1], sortie_site[3][0], sortie_site[3][1], sortie_site[4][0], sortie_site[4][1]);
    if (cp_n) {
        int i;
        fprintf(f, "[争覇の決まった値] 書いた %lu 回(表 %08lX):", cp_writes, cp_ptr);
        for (i = 0; i < cp_n; i++) fprintf(f, " +%03X 元 %d → %d%s", cp_tab[i].off, cp_tab[i].orig, cp_tab[i].val, cp_tab[i].seen ? "" : "(まだ)");
        fprintf(f, "\r\n");
    }
    if (cfg.affOn) fprintf(f, "[武器の適正] 補正を計算 %lu 回(戦場 %lu / 2本の武器 %lu / 画面 %lu)、ゲームと違う値にした %lu 回\r\n",
                           affCnt[0] + affCnt[2] + affCnt[3], affCnt[0], affCnt[2], affCnt[1], affChanged);
    if (hokouOrig[0] >= 0) fprintf(f, "[特典アイテム] 歩光之剣: プレイヤーの攻撃のダメージ %d %%、戦闘開始から %d の間(ゲームの値。HokouPercent=%d / HokouTime=%d)\r\n",
                                   hokouOrig[0], hokouOrig[1], cfg.hokouPct, cfg.hokouTime);
    if (ipDumped) {   /* (145) */
        int k;
        fprintf(f, "[アイテムの値] 番号: 枠0 枠1 枠2 枠3(ゲームの元の値。番号 0〜29 = 装備の種類、64〜 = 特典アイテム)\r\n ");
        for (k = 0; k < 96; k++) {
            if (k >= 30 && k < 64) continue;
            fprintf(f, " %d:%u/%u/%u/%u", k, ipOrig[k][0], ipOrig[k][1], ipOrig[k][2], ipOrig[k][3]);
            if (k % 8 == 7) fprintf(f, "\r\n ");
        }
        fprintf(f, "\r\n");
    }
    if (gyorinOrig >= 0) fprintf(f, "[特典アイテム] 魚鱗甲 %d %% / 干将 %d %%(ゲームの値。GyorinPercent=%d / KanshoPercent=%d)\r\n",
                                 gyorinOrig, kanshoOrig, cfg.gyorinPct, cfg.kanshoPct);
    if (cfg.musouBarMax != 3)
        fprintf(f, "[無双ゲージ] 今 値 %lu / 1本の最大 %lu / 本数 %lu / 最大本数 %lu。この起動で一番多かった 本数 %lu / 最大本数 %lu\r\n",
                msLast[0], msLast[1], msLast[2], msLast[3], msMaxBars, msMaxMax);
    if (cfg.ukemiFix >= 0) fprintf(f, "[定風珠] 条件 %d 番を真にした %lu 回\r\n", cfg.ukemiFix, ukFixCnt);
    if (cfg.onlineTest) {
        LONG j, k, n = flN < FL_N ? flN : FL_N, st = flN < FL_N ? 0 : flN % FL_N;
        fprintf(f, "[画面の流れの調べ] %ld 件のうち最後の %ld 件(F = 画面を動かす、R = その結果、W = 窓を出す。呼んだ場所は Launch.exe+)\r\n", flN, n);
        for (j = 0; j < n; j++) {
            k = (st + j) % FL_N;
            if (flLog[k].kind == 'R') fprintf(f, "  R %s → 結果 %ld\r\n", flLog[k].name, (long)flLog[k].res);
            else fprintf(f, "  %c %s ← +%06lX\r\n", flLog[k].kind, flLog[k].name, flLog[k].ret);
        }
        fprintf(f, "[参加の画面の中] %ld 件(U = 参加の画面の状態が変わった時、H = 参加の窓の知らせ 状態/選んだ番号/+D0)\r\n", olN);
        for (k = 0; k < (olN < OL_N ? olN : OL_N); k++) {
            if (olLog[k].kind == 'M') fprintf(f, "  M %lu / %lu / +%06lX / %s\r\n", olLog[k].a, olLog[k].b, olLog[k].ret, olLog[k].txt);
            else if (olLog[k].kind == 'U') fprintf(f, "  U %s ← +%06lX\r\n", olLog[k].txt, olLog[k].ret);
            else fprintf(f, "  H 状態 %ld / 選んだ %ld / +D0 %08lX ← +%06lX\r\n", (long)olLog[k].a, (long)olLog[k].b, olLog[k].c, olLog[k].ret);
        }
    }
    if (cfg.dofVal != 1.0 || cfg.dofKey) fprintf(f, "[被写界深度] 今 %s(倍率 %.4f、合成 %s)。六角形のぼかしを描いた回数 %lu / 合成の回数 %lu\r\n",
                                              dofToggled ? "ゲーム本来" : "設定の値", dofMul, dofSkip ? "ぼかしを差し替える" : "ゲーム本来", dofHexCnt, dofMergeCnt);
    if (cfg.dofVal != 1.0 || cfg.dofKey) fprintf(f, "  絞りに倍率 %.3f を掛けた回数 %lu(画面効果 低) / %lu(中・高)\r\n", dofApMul, dofApCnt[0], dofApCnt[1]);
    if (cfg.envProbe) env_status(f);
    if (cfg.envProbe || cfg.wxOn) wx_status(f);
    rn_status(f);   /* (288) */
    raid_status(f);   /* (347) */
    ls_diagStatus(f);   /* (377) */
    fam_status(f);   /* (305) */
    { long ac = overlay_aniso_count(); if (ac) fprintf(f, "[異方性フィルタ] 絵の絞り方を異方性にした回数 %ld(ゲームが指定した最大の度合い %ld)\r\n", ac, overlay_aniso_gamemax()); }
    if (cfg.fwStats || cfg.fwPrecise) {
        LONG n = fwN;
        fwTotN += n; fwTotSum += fwSum; fwTotOver20 += fwOver20;
        fprintf(f, "[フレームの間隔] 細かい待ち %s。この 30 秒: %ld フレーム、平均 %.2f ms、最大 %.1f ms、20ms 超え %ld 回 / 34ms 超え %ld 回 / 50ms 超え %ld 回。起動から: 平均 %.2f ms、20ms 超え %ld 回\r\n",
                cfg.fwPrecise ? "あり" : "なし(ゲーム本来)", n, n ? fwSum / n : 0.0, fwMax, (long)fwOver20, (long)fwOver34, (long)fwOver50,
                fwTotN ? fwTotSum / fwTotN : 0.0, fwTotOver20);
        fwN = 0; fwSum = 0; fwMax = 0; fwOver20 = fwOver34 = fwOver50 = 0;
    }
    if (cfg.faceTgt || cfg.faceAI) fprintf(f, "[ターゲットの方を向く] プレイヤー %lu 回 / それ以外 %lu 回 / 相手が分からない %lu 回 / 自分が分からない %lu 回 / (386) 相手が無く近くの敵の武将を向いた %lu 回 / (388) mod の攻撃の始めに 1 回向けた %lu 回 / (390) 重なっていて向けなかった %lu 回\r\n", faceCnt[0], faceCnt[1], faceCnt[2], faceCnt[3], faceFb, fsCnt, faceNear);
    if (cfg.faceTgt || cfg.faceAI || ukFace) fprintf(f, "[ターゲットの方を向く] (274) プレイヤーが向いた理由: ガード %lu / 受身の間 %lu / 受身の後 %lu(UkemiFacePlayerMs=%d)/ ガード以外(FaceTarget=2・3)%lu\r\n", faceWhy[0], faceWhy[1], faceWhy[2], ukFaceMsPl, faceWhy[3]);
    if (gxMs[0] || gxMs[1]) fprintf(f, "[AI の追加] (276) ガードし続けたので攻撃させた: 味方 %lu 回 / 敵 %lu 回(%lu フレーム)\r\n", gxCnt[0], gxCnt[1], gxFrames);
    if (lcOn) fprintf(f, "[カメラのロック] (285) 向きの数え 横 合った %lu / 逆 %lu・縦 合った %lu / 逆 %lu、打ち上げで見上げた %lu 回、攻撃の動きで見上げなかった %lu 回\r\n", lcAg[0][0], lcAg[0][1], lcAg[1][0], lcAg[1][1], lcAirCnt[0], lcAirCnt[2]);
    if (lcOn) fprintf(f, "[カメラのロック] (279) 右スティックに足した %lu 回 / 自分で回していた %lu 回 / ガードしていない %lu 回、向き 横 %+.0f(%d 回で学習)・縦 %+.0f(%d 回)。最後: 横 %.2f に %+.4f、縦 %.2f に %+.4f、目の距離 %.0f / 相手との距離 %.0f / 見上げ %.2f → 縦の目標 %.2f、距離がおかしくて止めた %lu 回\r\n", lcCnt[0], lcIn[1], lcIn[2], lcSgn[0], lcLearn[0], lcSgn[1], lcLearn[1], lcLast[0], lcLast[1], lcLast[2], lcLast[3], lcDbgF[0], lcDbgF[1], lcDbgF[2], lcDbgF[3], lcDbg[0]);
    if (mpOn) {
        DWORD k;
        fprintf(f, "[結婚の調べ] (274) 配偶者を決める +3A53C0 を通った %lu 回\r\n", mpN);
        for (k = 0; k < mpN && k < 8; k++) fprintf(f, "  %lu: 武将 %lu、esi %08lX(+744 = %ld)、呼び出し元 %s\r\n", k, mpLog[k].id, mpLog[k].esi, mpLog[k].ev, mpLog[k].stk);
    }
    if (tgBtn || tgSw) fprintf(f, "[ターゲット] (286) ボタンで付ける・外す %lu 回 / ガード + スティック下で次の相手 %lu 回、ターゲットした %lu 回 / 外した %lu 回 / 相手なし %lu 回、パッドが読めなかった %lu 回。(302) 最後に付けた相手: 参加者 %lu、TypeID %lu、人 %lu\r\n", tgBtnCnt, tgSwCnt, tgSetCnt, tgClearCnt, tgNoneCnt, tgNoPad, tgLastPick[2], tgLastPick[0], tgLastPick[1]);
    if (cfg.tgDbl) fprintf(f, "[ターゲット] ガードの二度押しで ターゲットした %lu 回 / 外した %lu 回 / 近くに敵の武将がいなかった %lu 回。(250) ガードのボタン(bit %d)の押し始め %lu 回、ボタンでなく動作だけの二度押し(数えない)%lu 回\r\n", tgSetCnt, tgClearCnt, tgNoneCnt, tgPadBit, tgPadEdges, tgActDbl);
    if (cfg.ukemiProbe) {
        int k;
        fprintf(f, "[定風珠の調べ] 受身の条件 %lu 回(プレイヤー %lu / 状態0x400あり %lu / 状態2あり %lu / 0x100なし %lu)、装備を調べた %lu 回(定風珠あり %lu)\r\n",
                ukCnt, ukPlayer, ukF400, ukF2, ukNo100, ukItemCnt, ukItemHave);
        for (k = 0; k < 8 && ukCombo[k][3]; k++)
            fprintf(f, "  状態 %04lX / %02lX / 印 %04lX : %lu 回\r\n", ukCombo[k][0], ukCombo[k][1], ukCombo[k][2], ukCombo[k][3]);
        fprintf(f, "[動きの条件の調べ] 空中でやられていた時間 %lu(ミリ秒の刻み)。空中の時に調べた条件(番号: 空中 回数/真 | 全体 回数/真):\r\n", cdAirFrames);
        for (k = 0; k < 0x106; k++) if (cdAir[k])
            fprintf(f, "  %3d(0x%02X): %lu/%lu | %lu/%lu\r\n", k, k, cdAir[k], cdAirTrue[k], cdAll[k], cdTrue[k]);
        fprintf(f, "  空中で条件 8 / 12 を調べた時の動作の番号(番号: 回数 / 8 が真 / 12 が真):");
        for (k = 0; k < 32 && actHist[k][1]; k++) fprintf(f, " 0x%lX:%lu/%lu/%lu", actHist[k][0], actHist[k][1], actHist[k][2], actHist[k][3]);
        fprintf(f, "\r\n");
        fprintf(f, "  条件 8 / 9 / 12 を調べた時の動作の番号(番号: 回数 / 8 真 / 9 真 / 12 真):");
        for (k = 0; k < 48 && actAll[k][1]; k++) fprintf(f, " %lu:%lu/%lu/%lu/%lu", actAll[k][0], actAll[k][1], actAll[k][2], actAll[k][3], actAll[k][4]);
        fprintf(f, "\r\n");
        fprintf(f, "  動作が 95〜120 番に変わった所(前の動作 → 後の動作: 直前に調べた条件 番号=結果、古い順):\r\n");
        for (k = 0; k < (int)trN; k++) {
            int q;
            fprintf(f, "    %lu → %lu:", trLog[k][0], trLog[k][1]);
            for (q = 0; q < 16; q++) if (trLog[k][2 + q * 2] || trLog[k][3 + q * 2]) fprintf(f, " %lu=%lu", trLog[k][2 + q * 2], trLog[k][3 + q * 2]);
            fprintf(f, "\r\n");
        }
        fprintf(f, "  条件 16 を持つ動きの行(番地: 0x1C バイト / 回数):\r\n");
        for (k = 0; k < 8 && rowLog[k][8]; k++) {
            int q;
            fprintf(f, "    %08lX:", rowLog[k][0]);
            for (q = 0; q < 7; q++) fprintf(f, " %04lX %04lX", rowLog[k][1 + q] & 0xFFFF, rowLog[k][1 + q] >> 16);
            fprintf(f, " / %lu 回\r\n", rowLog[k][8]);
        }
        fprintf(f, "  (388) 受身の行を足す: 写し %d、差し替え %lu 回(表 %d 個)、足した行の条件 通した %lu / 止めた %lu(定風珠なし・時間前)\r\n", ukRowHave, ukAddPatch, ukArrN, ukAddUse, ukAddBlk);
        fprintf(f, "  (387) やられ中の動作ごと(動作: 調べた回数 / 空中の印 / 条件16 調べ・真 / 15 調べ・真 / 6 調べ・真):\r\n");
        for (k = 0; k < 40 && ukaAct[k][1]; k++)
            fprintf(f, "    %lu: %lu / %lu / %lu・%lu / %lu・%lu / %lu・%lu\r\n", ukaAct[k][0], ukaAct[k][1], ukaAct[k][2], ukaAct[k][3], ukaAct[k][4], ukaAct[k][5], ukaAct[k][6], ukaAct[k][7], ukaAct[k][8]);
        fprintf(f, "  [定風珠] いつでも受身にした %lu 回(UkemiAnytime=%d)\r\n", ukAnyCnt, cfg.ukemiAny);
        fprintf(f, "  条件 16 の呼び出し元:");
        for (k = 0; k < 8 && c16Ret[k][1]; k++) fprintf(f, " +%lX:%lu", c16Ret[k][0] - g_base, c16Ret[k][1]);
        fprintf(f, "\r\n");
        for (k = 0; k < (int)c16N; k++) {
            int q;
            fprintf(f, "  受身の前の条件 16: %lu → %lu 呼び出し元 +%lX スタック:", c16Log[k][0], c16Log[k][1], c16Log[k][2] - g_base);
            for (q = 0; q < 32; q++) fprintf(f, " %lX", c16Log[k][3 + q]);
            fprintf(f, "\r\n");
        }
        fprintf(f, "  (空中では調べない条件)");
        for (k = 0; k < 0x106; k++) if (!cdAir[k] && cdAll[k]) fprintf(f, " %d:%lu/%lu", k, cdAll[k], cdTrue[k]);
        fprintf(f, "\r\n");
    }
    if (cfg.dropConq || cfg.dropPct >= 0 || cfg.wdropPct >= 0 || cfg.dropMem)
        fprintf(f, "[アイテムを落とす] 落とす判定に進めた %lu 回(ConquestDrop=%d / DropChance=%d / WeaponDropChance=%d / AllMembers=%d)\r\n", dropConqCnt, cfg.dropConq, cfg.dropPct, cfg.wdropPct, cfg.dropMem);
    if (cfg.wdConq) fprintf(f, "[武器を落とす] (376) 争覇の戦場で 武器の抽選に進めた %lu 回\r\n", wdConqCnt);
    if (cfg.srBlock)
        fprintf(f, "[ソフトリセット] 止めた %lu 回(BlockSoftReset=%d)\r\n", srCount, cfg.srBlock);
    if (cfg.srBlock && sr_recN) {
        DWORD i, n = sr_recN < 8 ? sr_recN : 8;
        for (i = 0; i < n; i++) {
            DWORD *r = sr_rec[(sr_recN - n + i) & 7];
            fprintf(f, "  押した時 %lu: 場面 vtable +%06lX / 場面の番号 %lu(前 %lu)/ 争覇の物 %lu 月 %lu 難易度 %lu / 君主の物 %lu 自分 %lu\r\n",
                i + 1, r[0], r[1], r[2], r[3], r[4], r[7], r[5], r[6]);
        }
    }
    if (cfg.asOn)
        fprintf(f, "[オートセーブ] クイックセーブさせた %lu 回(待ち %lu)、控え %lu 個作成、月の数 %d、フォルダ %s\r\n", qsFired, qsPending, as_copies, as_lastMonth, as_dir);
    fprintf(f, "[侵攻] 他国の侵攻の確率を決めた %lu 回(月ごと)。最後: ゲーム本来 %lu %% → %lu %%(設定 InvasionChance %d / InvasionChanceMul %.2f)\r\n",
        invCount, invLast, invNew, cfg.invAbs, cfg.invMul);
    fprintf(f, "[処断] 君主(AI)が捕縛した武将の 処断の確率を引いた %lu 回、うち処断 %lu 回(最後のゲーム本来の確率 %lu %%、設定 %d %%)。ゲームが「処断しない」とした %lu 回\r\n",
        execCount, execHits, execLast, cfg.execChance, execGateOff);
    if (cfg.rsLog) {
        int k;
        static const char *tn[4] = {"物資", "兵力", "金", "まとめて"};
        fprintf(f, "[資源の記録] 自分の資源に足した %lu 回。呼び出し元ごと(種類・回数・合計・最後):\r\n", rs_logCnt);
        for (k = 0; k < 40 && rs_callers[k].cnt; k++)
            fprintf(f, "   +%06lX %s %lu 回 合計 %ld 最後 %ld\r\n", rs_callers[k].caller, tn[rs_callers[k].type & 3], rs_callers[k].cnt, rs_callers[k].sum, rs_callers[k].last);
        fprintf(f, "[資源の記録] 最近の 16 件(古い順、何秒前・呼び出し元・物資 / 兵力 / 金):\r\n");
        for (k = rs_recentN > 16 ? (int)rs_recentN - 16 : 0; k < (int)rs_recentN; k++) {
            int i = k % 16;
            fprintf(f, "   %lu 秒前 +%06lX %ld / %ld / %ld\r\n", (GetTickCount() - rs_recent[i].t) / 1000, rs_recent[i].caller, rs_recent[i].v[0], rs_recent[i].v[1], rs_recent[i].v[2]);
        }
    }
    if (cfg.aoOn[0] || cfg.aoOn[1]) {
        int sd, k;
        for (sd = 0; sd < 2; sd++) {
            char b[200]; int n = 0;
            b[0] = 0;
            for (k = 0; k < 16; k++) if (ao_seen[sd][k]) n += snprintf(b + n, sizeof(b) - n, " %d:%lu", k, ao_seen[sd][k]);
            fprintf(f, "[命令の出し直し] %s: 拠点を攻める命令 %lu / 部隊を撃破する命令 %lu / 攻める相手が無い %lu(見た命令 +84:%s)\r\n",
                sd ? "敵" : "味方", ao_cnt[sd][0], ao_cnt[sd][1], ao_cnt[sd][2], b);
        }
    }
    fprintf(f, "[画面外の進軍] 倍率を掛けた回数 味方 %lu / 敵 %lu(うち本陣を守りに戻る 味方 %lu / 敵 %lu)、倍率 味方 %.2f / 敵 %.2f、戻る時 %.2f / %.2f\r\n",
        om_cnt[0], om_cnt[1], om_defCnt[0], om_defCnt[1], cfg.omSpeed[0], cfg.omSpeed[1], cfg.omDefend[0], cfg.omDefend[1]);
    fprintf(f, "[AI の相手] 敵がプレイヤーを先に探す確率 %lu%%: 探した=%lu 飛ばした=%lu\r\n", aiPfChance, aiPfKeep, aiPfSkip);
    if (sdOn) fprintf(f, "[AI の相手] (262) HP 0 の相手を外した: 武将 %lu 回 / 兵など %lu 回、一番近い武将の候補から外した %lu 回\r\n", sdClear[0], sdClear[1], sdNear);
    if (gwMode == 8 || gwMode == 9) fprintf(f, "[カメラの調べ] (262) カメラの物 %08lX(+343770 を通った %lu 回)\r\n", camObj, camHits);
    if (smOn) fprintf(f, "[秘計] (270) 召集を行った %lu 回(設定で増やした分を含む)\r\n", smCnt);
    if (stSelfOn) fprintf(f, "[秘計] (387) 自分以外の味方だけ(AlliesOnly): 使った武将の部隊を外した %lu 回\r\n", stSelfCnt);
    if (txtN) { DWORD j; fprintf(f, "[文] (271) 置き換える文 %d 個、置き換えた %lu 回、元の文が違って置き換えなかった %lu 回。呼んだ所(文の物 / 組: 回数 / 置き換え):", txtN, txtHit, txMiss);
        for (j = 0; j < txN; j++) fprintf(f, " %s%08lX/%lu: %lu/%lu", txObj[j] == txtObj ? "*" : "", txObj[j] - g_base, txGrp[j], txCnt[j], txRep[j]);
        fprintf(f, "\r\n"); }
    if (saProbe) { int k; fprintf(f, "[AI の秘計の調べ] (271) 種類: 見た回数 / 使った回数:");
        for (k = 0; k < 0x80; k++) if (saSeen[k] || saUsed[k]) fprintf(f, " %d: %lu/%lu", k, saSeen[k], saUsed[k]);
        fprintf(f, "\r\n"); }
    if (brN[0] != 1 || brN[1] != 1) fprintf(f, "[秘計] (266) 拠点急襲 %lu 拠点ずつ(呼んだ %lu 回)/ 拠点占拠 %lu 拠点ずつ(呼んだ %lu 回)\r\n", brN[0], brCnt[0], brN[1], brCnt[1]);
    if (gwMode == 9) fprintf(f, "[カメラの調べ] (266) カメラの制御 %08lX / カメラの物 %08lX\r\n", camCtl, camObj);
    if (gwMode == 8 || gwMode == 9) { DWORD k; fprintf(f, "[カメラの調べ] (267) キーで 0 に戻した %lu 回。+343770 を呼んだ所:", gwResets);
        for (k = 0; k < ccN; k++) fprintf(f, " +%06lX=%lu", ccRet[k], ccCnt[k]);
        fprintf(f, "(ほか %lu)\r\n", ccOther); }
    if (camGndOff) fprintf(f, "[カメラ] (268) 回す時の地形の高さの判定を切った %lu 回\r\n", camGndCnt);
    if (camColOff) fprintf(f, "[カメラ] (265) 壁の当たり判定を切った: 調べた %lu 回 / そのうち当たっていた(押し戻さなかった)%lu 回 / (269) 壁の線の判定 %lu 回(当たっていた %lu 回)\r\n", camColCall, camColHit, camLosCall, camLosHit);
    fprintf(f, "[拠点を攻める速さ] 回数 味方の武将=%lu 敵の武将=%lu / 減らした量(元→今) 味方 %lu→%lu 敵 %lu→%lu(倍率 %.2f / %.2f)\r\n",
            baseCapCount[0], baseCapCount[1], baseCapOrig[0], baseCapNew[0], baseCapOrig[1], baseCapNew[1], (double)baseCapMul[0], (double)baseCapMul[1]);
    fprintf(f, "[動きのデータの守り] cgMotionSkipCount=%lu 最後の場所=+%06lX 読めなかった番地=0x%08lX / 動きの命令 cgMcmdSkipCount=%lu 最後の場所=+%06lX 読めなかった番地=0x%08lX\r\n",
            cgMotionSkipCount, cgMotionLastEip, cgMotionLastAddr, cgMcmdSkipCount, cgMcmdLastEip, cgMcmdLastAddr);
    fprintf(f, "[骨の動きの守り] cgBoneSkipCount=%lu 最後の場所=+%06lX 読めなかった番地=0x%08lX\r\n", cgBoneSkipCount, cgBoneLastEip, cgBoneLastAddr);
    fclose(f);
}

static DWORD WINAPI worker(LPVOID arg)
{
    IMAGE_DOS_HEADER *dos;
    IMAGE_NT_HEADERS *nt;
    DWORD ts, start = GetTickCount(), lastStatus = 0;
    int i, pending, reported = 0, decrypted = 0;
    (void)arg;

    g_base = (DWORD)GetModuleHandleA(NULL);
    dos = (IMAGE_DOS_HEADER *)g_base;
    nt = (IMAGE_NT_HEADERS *)(g_base + dos->e_lfanew);
    ts = nt->FileHeader.TimeDateStamp;
    mod_log("==== mod %s 起動。ゲーム本体の先頭=0x%08lX、作成日時の印=0x%08lX ====", MOD_VERSION, g_base, ts);
    if (!detect_version(ts)) {
        mod_log("[停止] 日本語版 1.0.5.0(0x%08X)・英語版(0x%08X)・中国語版(0x%08X)のどれでもないので、何も書き換えません。", JP_TIMESTAMP, EN_TIMESTAMP, CN_TIMESTAMP);
        return 0;
    }
    mod_log("[情報] %s として動きます。", g_verName);
    g_pIsBadReadPtr = (DWORD)GetProcAddress(GetModuleHandleA("kernel32.dll"), "IsBadReadPtr");
    g_imageSize = nt->OptionalHeader.SizeOfImage;
    AddVectoredExceptionHandler(0, crash_veh);   /* 最後に呼ばれる受け止め役(記録だけ) */
    for (i = 0; g_lref_table[i * 2]; i++)
        *(DWORD *)g_lref_table[i * 2] = g_base + A(g_lref_table[i * 2 + 1]);
    g_baseUmb = g_base + A(0x9C3A74) - 0x9C3A74;   /* hooks.S の固有武将の上限は [Launch.exe+9C3A74 …] を g_baseUmb から読む */
    load_config();
    setup_features();
    g_setupDone = 1;
    if (cfg.abEnable || cfg.airOn || cfg.idleSec || (cfg.aiNearest && escNearR > 0) || rsEnable || cfg.npcUnstuck || cfg.expMul[2] != 1.0 || cfg.expCmdRand || cfg.rsCapOn || cfg.rwOn[0] || cfg.rwOn[1] || cfg.cmdLog || cmdCostOn || cp_n || cfg.asOn || dtOn || tsOn || ftOn) CloseHandle(CreateThread(NULL, 0, ab_thread, NULL, 0, NULL));
    for (i = 0; i < g_nfeat; i++)
        if (!g_feat[i].enabled) { g_feat[i].done = 1; mod_log("[設定で無効] %s", g_feat[i].name); }
    if (!cfg.allyStrayZako) mod_log("[設定] 味方の野良雑魚兵 = 無(500msごとに値を0に保つ)");
    if (!overlay_enabled()) mod_log("[設定で無効] 味方のHPの表示");
    else if (g_ovInstalled) mod_log("[OK] 味方のHPの表示: d3d9 の Direct3DCreate9 に割り込みました(描画の装置ができたら表示します)。");
    else mod_log("[中止] 味方のHPの表示: Launch.exe の取り込みの表に d3d9.dll!Direct3DCreate9 が見つかりません。");

    for (;;) {
        pending = 0;
        /* Steamの保護が中身を元に戻したか: どれか1つの機能の場所が全て想定どおりなら戻っている。
           戻る前の(暗号化された)バイト列は偶然 E9 のことがあるので、戻った後でしか「書き換え済み」と判断しない。
           (2026-10-23、+2108A0 の暗号化されたバイトが E9 で、動きのデータの守りを誤って中止した) */
        if (!decrypted) {
            for (i = 0; i < g_nfeat && !decrypted; i++) {
                int k, all = 1;
                if (g_feat[i].dataOnly) continue;
                if (g_feat[i].done == 1 && g_feat[i].enabled) { decrypted = 1; break; }
                for (k = 0; k < g_feat[i].nsite; k++) if (!site_matches(&g_feat[i].site[k])) all = 0;
                if (all) decrypted = 1;
            }
        }
        for (i = 0; i < g_nfeat; i++) {
            Feature *f = &g_feat[i];
            int k, all = 1, anyJmp = 0;
            if (f->done) continue;
            if (f->dataOnly && !decrypted) { pending++; continue; }   /* 数値の書き換えは、Steamの保護が戻った後に */
            for (k = 0; k < f->nsite; k++) {
                if (!site_matches(&f->site[k])) all = 0;
                if (decrypted && !f->vehOnly && site_is_jmp(&f->site[k])) anyJmp = 1;
            }
            if (all) {
                if (install_feature(f)) { f->done = 1; mod_log("[OK] %s を入れました。", f->name); }
                else pending++;
            } else if (anyJmp) {
                f->done = -1;
                mod_log("[中止] %s: 既に別のもの(CEなど)で書き換えられています。CEのmodは同時に使わないでください。", f->name);
            } else pending++;
        }
        if (!pending && !reported) { reported = 1; mod_log("全ての機能の準備が終わりました。"); }
        if (pending && !reported && GetTickCount() - start > 300000) {
            reported = 1;
            for (i = 0; i < g_nfeat; i++) {
                Feature *f = &g_feat[i];
                int k;
                if (f->done) continue;
                f->done = -1;
                for (k = 0; k < f->nsite; k++) {
                    const BYTE *p = (const BYTE *)(g_base + f->site[k].off);
                    if (!site_matches(&f->site[k]))
                        mod_log("[中止] %s: %s の命令が想定と違います(%02X %02X %02X %02X %02X %02X)。", f->name, f->site[k].name,
                             p[0], p[1], p[2], p[3], p[4], p[5]);
                }
            }
        }
        if (!cfg.allyStrayZako) keep_stray_zero();
        if (g_ovInstalled && GetTickCount() - start < 600000) overlay_recheck();
        if (g_ovInstalled) overlay_tick();
        if (decrypted) { apply_strat_table(); st_shotParams(); st_unlock(); }   /* (248) (251) */
        if (decrypted) keep_player_gauge();
        if (decrypted) log_difficulty();
        if (decrypted) apply_item_params();
        if (decrypted && (cfg.tgDbl || tgBtn || tgSw)) { static int tgStarted; if (!tgStarted) { tgStarted = 1; CloseHandle(CreateThread(NULL, 0, tg_thread, NULL, 0, NULL)); } }
        if (GetTickCount() - lastStatus > 30000) { lastStatus = GetTickCount(); write_status(); }
        Sleep(reported ? 500 : 50);
    }
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        char *p;
        g_self = h;
        DisableThreadLibraryCalls(h);
        InitializeCriticalSection(&g_proxyLock);
        GetModuleFileNameA(h, g_dir, MAX_PATH);
        p = strrchr(g_dir, '\\');
        if (p) *p = 0;
        {
            /* 味方のHPの表示: ゲームが描画の装置を作る前に、取り込みの表を差し替えておく(日本語版 1.0.5.0・英語版・中国語版の時だけ) */
            BYTE *b = (BYTE *)GetModuleHandleA(NULL);
            IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
            if (detect_version(nt->FileHeader.TimeDateStamp)) {
                char ini[MAX_PATH];
                snprintf(ini, sizeof(ini), "%s\\version.ini", g_dir);
                g_ovInstalled = overlay_install(ini);
                if (GetPrivateProfileIntA("Display", "Width", 0, ini) > 0) res_iat_install();   /* (155) */
            }
        }
        CloseHandle(CreateThread(NULL, 0, worker, NULL, 0, NULL));
    }
    return TRUE;
}

/* (375) [Debug] ItemProbe: 物を置く(+66E600)・物を作る(+65DB60)の調べ */
static FILE *itF; static DWORD itN, itTick; static long itStage = -99;
static void it_open(void)
{
    if (!itF) { char path[MAX_PATH]; snprintf(path, sizeof(path), "%s\\DW8E_ItemProbe.txt", g_dir); itF = fopen(path, "ab");
        if (itF) fprintf(itF, "\r\n# (375) %s %s 起動。I = 物を置く +66E600(アイテム, 表 +8 分類, +0xC 武器の番号)/ O = 物を作る +65DB60(種類)。呼び出し元 = スタックの Launch.exe の番地\r\n", MOD_VERSION, g_verName); itTick = GetTickCount(); }
}
static void it_stack(DWORD *sp, char *o, int n)
{
    int i, k = 0, m = 0; DWORD lo = g_base + 0x1000, hi = g_base + 0x8F0000; o[0] = 0;
    if (IsBadReadPtr(sp, 0x300)) return;
    for (i = 0; i < 0xC0 && m < 8; i++) { DWORD v = sp[i]; if (v >= lo && v < hi) { k += snprintf(o + k, n - k, " +%lX", v - g_base); m++; if (k > n - 12) break; } }
}
static void it_stageCheck(void)
{
    DWORD bt = rdw(g_base + A(0x9DAE94)); long st = (bt && !IsBadReadPtr((void *)(bt + 0x612), 2)) ? *(volatile short *)(bt + 0x612) : -1;
    if (st != itStage) {
        DWORD tab = rdw(g_base + A(0x9C3BB0)); int i;
        itStage = st;
        if (itF) {
            fprintf(itF, "== 戦場 %ld(場面 %lu、モード +640 = %02X、経過 %lu ms)\r\n", st, rdw(g_base + A(0xA1F580) + 0x2C), bt ? *(volatile BYTE *)(bt + 0x640) : 0xFF, GetTickCount() - itTick);
            if (tab && !IsBadReadPtr((void *)tab, 0x53 * 0x14)) for (i = 0; i < 0x53; i++) {
                const BYTE *e = (const BYTE *)(tab + i * 0x14); int j;
                fprintf(itF, "  表 %02X:", i); for (j = 0; j < 0x14; j++) fprintf(itF, " %02X", e[j]); fprintf(itF, "\r\n");
            }
        }
    }
}
void __cdecl item_probe(DWORD *sp)
{
    char stk[160]; DWORD id = sp[1], tab;
    if (!itProbe || itN >= 3000) return;
    it_open(); if (!itF) return;
    it_stageCheck();
    tab = rdw(g_base + A(0x9C3BB0));
    it_stack(sp, stk, sizeof(stk));
    if (id <= 0x52 && tab && !IsBadReadPtr((void *)(tab + id * 0x14), 0x14))
        fprintf(itF, "%lu\tI\t%02lX\t分類 %d\t武器 %d\t%s\r\n", GetTickCount() - itTick, id, *(volatile short *)(tab + id * 0x14 + 8), *(volatile short *)(tab + id * 0x14 + 0xC), stk);
    else fprintf(itF, "%lu\tI\t%lX\t-\t-\t%s\r\n", GetTickCount() - itTick, id, stk);
    itN++; if ((itN & 15) == 0) fflush(itF);
}
void __cdecl obj_probe(DWORD type, DWORD *sp)
{
    char stk[160];
    if (!itProbe || itN >= 3000 || type < 0x7A || type > 0x7E) return;
    it_open(); if (!itF) return;
    it_stageCheck();
    it_stack(sp, stk, sizeof(stk));
    fprintf(itF, "%lu\tO\t%02lX\t引数 %08lX %08lX %08lX\t%s\r\n", GetTickCount() - itTick, type, sp[1], sp[2], sp[3], stk);
    itN++; fflush(itF);
}

/* (377) [Debug] LargeStratagemProbe: 軍の AI が秘計を考える時(+786BFD、esi = 軍の AI、+4 = 軍 0 / 1)に、+786CF1〜 と同じ順で
   軍の武将 × 6 枠の秘計を調べ、大規模(64〜77)が どの条件で外れたかを 軍ごとに数える。
   武将: 軍の欄 [9C39E0]+0x58+軍×0x2E8 の +0x1B4(番号の並び)/ +0x1BC(数)。外す: 武将の欄 +0x64 & 7・+0x68 bit8(プレイヤー)。
   枠: 状態 [9C39E0]+0x7DE2C+番号×0x138 の +0x1C + 枠×0x2C = 秘計、+0x24 = 使えるようになる時刻(今 = [9C39F4]+0x44)。
   序盤 / 後半: 定義 [9C3BD4]+秘計×0x76 の +0x48 の bit 0x15(序盤)/ 0x16(後半)。最後: 軍の値 +0x2B4[難易度] < +0x2B4[表 [9C3A0C]+難易度×0x19+(定義 +0x46)+4] なら選ぶ */
static DWORD lsD[2][8], lsDn[2], lsF[2][6]; static int lsDlog;
extern DWORD __cdecl call_q(DWORD fn, DWORD ea, DWORD ec, DWORD ed, DWORD npush, DWORD arg); extern DWORD __cdecl call_q2(DWORD fn, DWORD arg);
void __cdecl ls_diag(DWORD ai)
{
    DWORD b0 = rdw(g_base + A(0x9C39E0)), cf = rdw(g_base + A(0x9C39F4)), tb = rdw(g_base + A(0x9C3BD4)), tq = rdw(g_base + A(0x9C3A0C)), cs = rdw(g_base + A(0x9D0D60));
    DWORD side, ar, n, lst, now, thr, i, k, dif; int late; char ln[600]; int o = 0;
    if (!b0 || !cf || !tb || IsBadReadPtr((void *)ai, 8)) return;
    side = rdw(ai + 4); if (side >= 2) return;
    ar = b0 + 0x58 + side * 0x2E8; n = rdw(ar + 0x1BC); lst = rdw(ar + 0x1B4);
    now = rdw(cf + 0x44); dif = rdw(cf + 0x58);
    thr = cs ? rdw(cs + 0x140) / 1000 * 60 : 180 * 60;
    if (lsAfter >= 0) thr = (DWORD)lsAfter * 60;
    late = now >= thr;
    lsDn[side]++;
    o = snprintf(ln, sizeof(ln), "軍 %lu 経過 %lu 秒 %s 武将 %lu 拠点 %lu:", side, now / 60, late ? "後半" : "序盤", n, rdw(ar + 0x290));
    if (n > 40 || !lst) n = 0;
    for (i = 0; i < n; i++) {
        DWORD u = *(volatile BYTE *)(lst + i), ur, st, q;
        if (u >= 0x2A) continue;
        ur = b0 + 0x628 + u * 0x1BC;
        if ((*(volatile BYTE *)(ur + 0x64) & 7) || (rdw(ur + 0x68) >> 8 & 1)) { lsD[side][0]++; continue; }
        st = b0 + 0x7DE2C + u * 0x138;
        for (k = 0; k < 6; k++) {
            DWORD id = rdw(st + 0x1C + k * 0x2C), rd = rdw(st + 0x24 + k * 0x2C), d, fl; short cur = 0, need = 0; int pers = -1;
            if (id < 64 || id > 77) continue;
            lsD[side][1]++;
            d = tb + id * 0x76; fl = *(volatile WORD *)(d + 0x48 + ((late ? 0x16 : 0x15) >> 4) * 2);
            if (!(fl & (1u << ((late ? 0x16 : 0x15) & 15)))) { lsD[side][2]++; q = 2; }
            else if (rd == 0xFFFFFFFF || rd > now) { lsD[side][3]++; q = 3; }
            else {
                if (dif < 0x15) cur = *(volatile short *)(ar + 0x2B4 + dif * 2);
                if (tq) { int c = *(volatile signed char *)(tq + dif * 0x19 + *(volatile short *)(d + 0x46) + 4); if (c > 0x14) need = 0x7FFF; else if (c >= 0) need = *(volatile short *)(ar + 0x2B4 + c * 2); }
                if (cur < need) { lsD[side][5]++; q = 5; } else { lsD[side][4]++; q = 4; }
                if (q == 5) {   /* (379) ゲームの残りの判定を 同じ順で呼ぶ。最初に偽になった所を数える */
                    int r = 0;
                    if (!call_q(g_base + A(0x6CFA70), u, k, 0, 0, 0)) r = 1;
                    else if (!call_q(g_base + A(0x6F8720), k, u, 0, 0, 0)) r = 2;
                    else if (!call_q(g_base + A(0x6E5D10), u, k, 0, 0, 0)) r = 3;
                    else if (!call_q(g_base + A(0x76E240), k, u, 0, 1, 0)) r = 4;
                    else if (!call_q(g_base + A(0x6E57B0), 0, k, u, 0, 0)) r = 5;
                    lsF[side][r]++;
                    if (r) q = 10 + r;
                    pers = (int)call_q2(g_base + A(0x6E56B0), u);
                }
            }
            if (o < (int)sizeof(ln) - 60) o += snprintf(ln + o, sizeof(ln) - o, " [%lu 秘計%lu %s%s]", u, id, q == 2 ? "時期×" : q == 3 ? "待ち" : q == 4 ? "条件×" : q == 11 ? "使用中×" : q == 12 ? "待ち×" : q == 13 ? "判定3×" : q == 14 ? "人・拠点・対象×" : q == 15 ? "判定5×" : "候補",
                                        q == 3 ? (rd == 0xFFFFFFFF ? "(無)" : "") : "");
            if (q == 3 && o < (int)sizeof(ln) - 30 && rd != 0xFFFFFFFF) o += snprintf(ln + o, sizeof(ln) - o, "残り%lu秒", (rd - now) / 60);
            if (q >= 5 && o < (int)sizeof(ln) - 50) o += snprintf(ln + o, sizeof(ln) - o, "(人%d/%d 拠点%d 種%d)", pers, *(volatile short *)(d + 0x26), *(volatile short *)(d + 0x2A), *(volatile short *)(d + 0x1E));
        }
    }
    if (lsDlog < 200) { lsDlog++; mod_log("[大規模秘計の調べ] (377) %s", ln); }
}
void ls_diagStatus(FILE *f)
{
    int s;
    if (!lsProbe && lsBaseMul[0] < 0 && lsBaseMul[1] < 0 && !lsSitIgn[0] && !lsSitIgn[1]) return;
    fprintf(f, "[大規模秘計の調べ] (380) 戦況の条件(+6CEF30): 味方 真 %lu / 偽 %lu、敵 真 %lu / 偽 %lu(外す 味方 %d / 敵 %d)\r\n", lsSitCnt[0][1], lsSitCnt[0][0], lsSitCnt[1][1], lsSitCnt[1][0], lsSitIgn[0], lsSitIgn[1]);
    fprintf(f, "[大規模秘計の調べ] (378) 拠点の数の条件の倍率 味方 %.2f / 敵 %.2f(-1 = ゲーム 2.5)、使った 味方 %lu / 敵 %lu 回\r\n", lsBaseMul[0], lsBaseMul[1], lsBaseCnt[0], lsBaseCnt[1]);
    for (s = 0; s < 2; s++)
        fprintf(f, "[大規模秘計の調べ] (377) 軍 %d(%s): 判断 %lu 回、大規模の枠 %lu(プレイヤー等で外す武将 %lu)/ 時期が違う %lu / 再使用の待ち %lu / 軍の値の条件で外れ %lu / 候補 %lu\r\n",
                s, s ? "敵" : "味方", lsDn[s], lsD[s][1], lsD[s][0], lsD[s][2], lsD[s][3], lsD[s][4], lsD[s][5]);
    for (s = 0; s < 2; s++)
        fprintf(f, "  (379) 軍 %d の候補を ゲームの判定に通した: 通った %lu / 使用中(+6CFA70)%lu / 待ち(+6F8720)%lu / +6E5D10 %lu / 人・拠点・対象(+76E240)%lu / +6E57B0 %lu\r\n",
                s, lsF[s][0], lsF[s][1], lsF[s][2], lsF[s][3], lsF[s][4], lsF[s][5]);
}

/* (378) AI の秘計の拠点の数の条件: n = 定義 +0x2A、ゲームは AI なら n × 5 ÷ 2 */
DWORD __cdecl ls_baseNeed(DWORD side, DWORD n)
{
    float m = lsBaseMul[side ? 1 : 0];
    if (m < 0) return n * 5 / 2;
    lsBaseCnt[side ? 1 : 0]++;
    return (DWORD)(n * m + 0.5f);
}

/* (380) +786F4C: 戦況の条件 +6CEF30(武将)の結果 res。武将の軍(武将の欄 +0x40)で 外す設定なら 真 */
DWORD __cdecl ls_sit(DWORD unit, DWORD res)
{
    DWORD b0 = rdw(g_base + A(0x9C39E0)), side = 1;
    if (b0 && unit < 0xFA) side = rdw(b0 + 0x628 + unit * 0x1BC + 0x40) ? 1 : 0;
    lsSitCnt[side][res ? 1 : 0]++;
    if (res & 0xFF) return 1;
    return lsSitIgn[side] ? 1 : 0;
}

/* (381) [Debug] HudScanKey: 押した時に 書き込めるメモリ全部から 画面の位置らしい 小数の組(x, y)を探して DW8E_HudScan.txt に。
   大規模秘計の準備の秒の数字(敵 = 小地図の中の左上、味方 = 小地図の外の左)の位置を探す。1280×720 と 1920×1080 の両方の見込みで */
static int hudDown, hudN;
static void hud_scanTick(void)
{
    int down = (GetAsyncKeyState(hudKey) & 0x8000) != 0;
    char path[MAX_PATH]; FILE *f; MEMORY_BASIC_INFORMATION mb; BYTE *a = (BYTE *)0x10000; int hits = 0; DWORD t0;
    static const float rg[4][4] = {{1060, 1170, 50, 110}, {930, 1020, 50, 110}, {1590, 1750, 80, 150}, {1400, 1530, 80, 150}};
    static const char *nm[4] = {"敵 1280", "味方 1280", "敵 1920", "味方 1920"};
    if (!down) { hudDown = 0; return; }
    if (hudDown) return;
    hudDown = 1; hudN++;
    overlay_drawProbeArm();   /* (382) 描画の調べ([Debug] DrawProbe=1 の時) */
    if (!GetPrivateProfileIntA("Debug", "HudScanMem", 0, g_ini)) { mod_log("[画面の位置の調べ] (382) %d 回目: 描画の調べ", hudN); return; }
    snprintf(path, sizeof(path), "%s\\DW8E_HudScan.txt", g_dir);
    if (!(f = fopen(path, "ab"))) return;
    t0 = GetTickCount();
    fprintf(f, "\r\n== (381) %s 押した %d 回目(Launch.exe の先頭 %08lX)\r\n", MOD_VERSION, hudN, g_base);
    while ((DWORD)a < 0x7FFE0000 && VirtualQuery(a, &mb, sizeof(mb)) == sizeof(mb)) {
        BYTE *e = (BYTE *)mb.BaseAddress + mb.RegionSize;
        if (mb.State == MEM_COMMIT && (mb.Protect & (PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READWRITE)) && !(mb.Protect & PAGE_GUARD) && mb.RegionSize < 0x10000000) {
            float *p = (float *)((BYTE *)mb.BaseAddress + 16), *pe = (float *)(e - 32);
            for (; p < pe && hits < 600; p++) {
                float x = p[0], y = p[1]; int k;
                if (!(x > 900 && x < 1800)) continue;
                if (x != (float)(int)x && x * 2 != (float)(int)(x * 2)) continue;
                for (k = 0; k < 4; k++) if (x >= rg[k][0] && x <= rg[k][1] && y >= rg[k][2] && y <= rg[k][3]) {
                    DWORD ad = (DWORD)p; int j;
                    fprintf(f, "%s\t%08lX\t%s\tx %.1f y %.1f\t", nm[k], ad, (ad >= g_base && ad < g_base + 0x2000000) ? "exe" : "heap", x, y);
                    for (j = -4; j < 8; j++) fprintf(f, " %08lX", ((DWORD *)p)[j]);
                    fprintf(f, "\r\n"); hits++; break;
                }
            }
        }
        a = e;
    }
    fprintf(f, "== 見つけた %d 個(%lu ms)\r\n", hits, GetTickCount() - t0);
    fclose(f);
    mod_log("[画面の位置の調べ] (381) %d 回目 %d 個 → DW8E_HudScan.txt", hudN, hits);
}
