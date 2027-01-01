/*
 * overlay.c  味方の HP を画面の左端に文字で出す(ロードマップ No.15)
 *
 * しくみ:
 *   - DllMain の時点で、Launch.exe の取り込みの表(IAT)にある d3d9.dll の Direct3DCreate9 を自分の関数に差し替える。
 *   - ゲームが作った IDirect3D9 の CreateDevice(関数の表 16 番)を包み、出来た装置(デバイス)の
 *     Reset(16 番)と Present(17 番)を包む。
 *   - Present の直前に、ゲームが読み込んでいる d3dx9_43.dll の文字の描画(ID3DXFont)で文字を描く。
 *   - 中身: 参加者の表(基準 [Launch.exe+9C39E0] + 0x75B80、0x38 刻み、150 行)のうち本人の行(+0xC == 0)で、
 *     600番の行(基準 + 0x1B7C0 + 番号 * 0x268)の TypeID(+0x44)が MinID〜MaxID のもの。HP = 行 +0x14、最大 = 行 +0x1C(小数)。
 * 設定: version.ini の [AllyHP]。
 */
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <d3d9.h>
#include <d3dx9core.h>

extern DWORD g_base;
extern DWORD abOn;   /* hooks.S: オートバトル中なら 0 以外 */
int __cdecl mc_ownCamp(int *dur, int *owner);   /* version.c: 自分の本陣の耐久力 */
DWORD mod_addr(DWORD jp);   /* version.c: 日本語版の Launch.exe+X を今の版の場所に */
int mod_lang(void);   /* 0 = 日本語版、1 = 英語版、2 = 中国語版 */
void ov_log(const char *fmt, ...);

typedef IDirect3D9 *(WINAPI *PFN_Create9)(UINT);
typedef HRESULT (WINAPI *PFN_CreateDevice)(IDirect3D9 *, UINT, D3DDEVTYPE, HWND, DWORD, D3DPRESENT_PARAMETERS *, IDirect3DDevice9 **);
typedef HRESULT (WINAPI *PFN_Reset)(IDirect3DDevice9 *, D3DPRESENT_PARAMETERS *);
typedef HRESULT (WINAPI *PFN_Present)(IDirect3DDevice9 *, const RECT *, const RECT *, HWND, const RGNDATA *);
typedef HRESULT (WINAPI *PFN_EndScene)(IDirect3DDevice9 *);
typedef HRESULT (WINAPI *PFN_SetSamplerState)(IDirect3DDevice9 *, DWORD, D3DSAMPLERSTATETYPE, DWORD);
typedef HRESULT (WINAPI *PFN_ScPresent)(IDirect3DSwapChain9 *, const RECT *, const RECT *, HWND, const RGNDATA *, DWORD);
typedef HRESULT (WINAPI *PFN_CreateFontW)(IDirect3DDevice9 *, INT, UINT, UINT, UINT, BOOL, DWORD, DWORD, DWORD, DWORD, LPCWSTR, ID3DXFont **);

static PFN_Create9 o_Create9;
/* 関数の表(vtable)ごとに元の関数を覚える(種類の違う装置が2つ作られることがあるため) */
typedef struct { void **vt; void *fn[10]; void *chainPresent, *chainReset; int dead; } VtOrig;
static VtOrig ov_devVt[8], ov_d3dVt[8];
static int ov_nDevVt, ov_nD3dVt;
static VtOrig *vt_find(VtOrig *t, int n, void **vt) { int i; for (i = 0; i < n; i++) if (t[i].vt == vt) return &t[i]; return NULL; }
static PFN_CreateFontW p_CreateFontW;

/* 設定 */
static int ov_showName = 1, ov_showCamp = 1;
static int ov_resW, ov_resH;   /* (154) [Display] Width / Height */
static int ov_aniso; static volatile LONG ov_anisoCnt, ov_anisoMax;
static int ov_drawProbe; static volatile LONG ov_dpFrames, ov_dpN, ov_dpBrief, ov_dpCnt[4];
static int ov_lsMove; static float ov_lsDx, ov_lsDy; static volatile LONG ov_lsMoved, ov_lsMoved2;   /* (385) */ static char ov_dpPath[MAX_PATH]; static FILE *ov_dpF;   /* (382) [Debug] DrawProbe */
static int ov_dofHook; static IDirect3DBaseTexture9 *ov_tex[16]; static volatile LONG ov_dofSwap, ov_dofDraw;   /* (162) 被写界深度 */
extern DWORD dofInMerge, dofSkip;   /* (156) [Display] Anisotropy */
static int ov_enable = 1, ov_minId = 2, ov_maxId = 8, ov_toggleKey = 0x78 /* F9 */, ov_showMax = 1;
static int ov_allyOn = 1, ov_buffOn = 0, ov_buffAll = 0;   /* (122) [AllyHP] Enable / [Hud] BuffTime / BuffShowAll */
static double ov_buffX = 670, ov_buffY = 690;
static int ov_infoOn = 0;                       /* (139) [Hud] PlayerInfo: 自分の 無双ゲージの本数・HP の数値 */
static double ov_infoX = 330, ov_infoY = 690;
static int ov_tgLvOn = 0, ov_lvAdd = 1, ov_infoLv = 1, ov_tgHpOn = 0, ov_tgOwn = 0, ov_allyOwn = 0;   /* (486) ov_tgOwn = [Hud] TargetOwner、ov_allyOwn = [AllyHP] ShowOwner */
   /* (228) ov_tgHpOn = [Hud] TargetHP */           /* (164) [Hud] TargetLevel / LevelAdd / PlayerInfoLevel */
static double ov_tgLvX = 160, ov_tgLvY = 118;                   /* (164) ターゲットの Lv の位置(TargetOffset を足す) */
DWORD ov_lvLast[2] = {0xFFFFFFFF, 0xFFFFFFFF}, ov_lvRec[2] = {0xFFFFFFFF, 0xFFFFFFFF}, ov_lvMiss;
static double ov_x = 12, ov_y = 118, ov_font = 15, ov_gap = 2, ov_noticeY = 230;   /* (395) [Hud] NoticeY: お知らせの縦の位置(1280×720、既定 230。前は 150) */
static WCHAR ov_fontName[64] = L"Meiryo";

/* 状態 */
static volatile LONG ov_iatPatched, ov_devPatched;
static void **ov_iatSlot;
DWORD ov_iatRepatch;
static IDirect3DDevice9 *ov_dev;
static ID3DXFont *ov_fnt;
static ID3DXFont *ov_fntN; static int ov_fntNPx; static double ov_noticeFont = 24;   /* (400) お知らせ用の大きい文字([Hud] NoticeFontSize、既定 24) */
#define OV_FREE_N() do { if (ov_fntN) { ID3DXFont_Release(ov_fntN); ov_fntN = NULL; } } while (0)
static int ov_fontPx, ov_bbW, ov_bbH, ov_visible = 1, ov_keyPrev;
DWORD ov_presentCount, ov_drawCount, ov_lastRows, ov_fontFail, ov_resetCount, ov_beginFail, ov_nested, ov_devSwitch;
static int ov_depth, ov_idleFrames, ov_ppW, ov_ppH;
DWORD ov_noSb, ov_lostCount, ov_endSceneCount, ov_scPresentCount, ov_overwritten, ov_lastPresentTick;
static VtOrig ov_scVt[8];
static int ov_nScVt;
DWORD ov_bbFail;
DWORD ov_fontFreed;

/* ---------------------------------------------------------------- */
static void patch_ptr(void **slot, void *val)
{
    DWORD old;
    if (VirtualProtect(slot, sizeof(void *), PAGE_EXECUTE_READWRITE, &old)) {
        *slot = val;
        VirtualProtect(slot, sizeof(void *), old, &old);
    }
}

/* (384) 描画の調べ: 関数の表の差し替えの手伝い */
static HRESULT WINAPI my_SetTexture(IDirect3DDevice9 *, DWORD, IDirect3DBaseTexture9 *);
static HRESULT WINAPI my_DrawPrimitive(IDirect3DDevice9 *, D3DPRIMITIVETYPE, UINT, UINT);
static HRESULT WINAPI my_DrawIndexedPrimitive(IDirect3DDevice9 *, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT);
static HRESULT WINAPI my_DrawPrimitiveUP(IDirect3DDevice9 *, D3DPRIMITIVETYPE, UINT, const void *, UINT);
static HRESULT WINAPI my_DrawIndexedPrimitiveUP(IDirect3DDevice9 *, D3DPRIMITIVETYPE, UINT, UINT, UINT, const void *, D3DFORMAT, const void *, UINT);
static const char *dp_mod(void *p, char *buf, int n)
{
    HMODULE m = NULL; char *q;
    if (!p || !GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)p, &m) || !m) { lstrcpynA(buf, "どの DLL でもない(ヒープなど)", n); return buf; }
    if (!GetModuleFileNameA(m, buf, n)) { lstrcpynA(buf, "?", n); return buf; }
    q = strrchr(buf, '\\'); if (q) memmove(buf, q + 1, strlen(q + 1) + 1);
    return buf;
}
static int dp_patchDraw(VtOrig *o)
{
    static const int k[5] = { 65, 81, 82, 83, 84 };
    void *mine[5]; int i, n = 0;
    mine[0] = (void *)my_SetTexture; mine[1] = (void *)my_DrawPrimitive; mine[2] = (void *)my_DrawIndexedPrimitive; mine[3] = (void *)my_DrawPrimitiveUP; mine[4] = (void *)my_DrawIndexedPrimitiveUP;
    for (i = 0; i < 5; i++) if (o->vt[k[i]] != mine[i]) { if (!o->fn[4 + i]) o->fn[4 + i] = o->vt[k[i]]; patch_ptr(&o->vt[k[i]], mine[i]); n++; }
    return n;
}

static int dp_patchLs(VtOrig *o)   /* (385) 敵の秘計の数字のために 絵(65) と 番号付きの描画(82) だけ */
{
    int n = 0;
    if (o->vt[65] != (void *)my_SetTexture) { if (!o->fn[4]) o->fn[4] = o->vt[65]; patch_ptr(&o->vt[65], (void *)my_SetTexture); n++; }
    if (o->vt[82] != (void *)my_DrawIndexedPrimitive) { if (!o->fn[6]) o->fn[6] = o->vt[82]; patch_ptr(&o->vt[82], (void *)my_DrawIndexedPrimitive); n++; }
    return n;
}

static void read_gaiji(const char *ini);
static void read_config(const char *ini)
{
    char t[64];
    ov_allyOn = GetPrivateProfileIntA("AllyHP", "Enable", 1, ini);
    ov_buffOn = GetPrivateProfileIntA("Hud", "BuffTime", 0, ini);   /* (122) 強化アイテムの残り時間 */
    ov_buffAll = GetPrivateProfileIntA("Hud", "BuffShowAll", 0, ini);
    GetPrivateProfileStringA("Hud", "BuffX", "670", t, sizeof(t), ini); ov_buffX = atof(t);
    GetPrivateProfileStringA("Hud", "BuffY", "690", t, sizeof(t), ini); ov_buffY = atof(t);
    ov_infoOn = GetPrivateProfileIntA("Hud", "PlayerInfo", 0, ini);   /* (139) */
    GetPrivateProfileStringA("Hud", "InfoX", "330", t, sizeof(t), ini); ov_infoX = atof(t);
    GetPrivateProfileStringA("Hud", "InfoY", "690", t, sizeof(t), ini); ov_infoY = atof(t);
    ov_tgLvOn = GetPrivateProfileIntA("Hud", "TargetLevel", 0, ini);   /* (164) */
    ov_tgHpOn = GetPrivateProfileIntA("Hud", "TargetHP", 0, ini);   /* (228) ターゲットの HP の数を Lv の横に */
    if (ov_tgHpOn) ov_tgLvOn = 1;
    ov_tgOwn = GetPrivateProfileIntA("Hud", "TargetOwner", 0, ini);   /* (486) ターゲットの Owner・TypeID・戦意 */
    if (ov_tgOwn) ov_tgLvOn = 1;
    ov_allyOwn = GetPrivateProfileIntA("AllyHP", "ShowOwner", 0, ini);   /* (486) 味方の一覧の名前の横に Owner */
    ov_infoLv = GetPrivateProfileIntA("Hud", "PlayerInfoLevel", 1, ini);
    ov_lvAdd = GetPrivateProfileIntA("Hud", "LevelAdd", 1, ini);
    GetPrivateProfileStringA("Hud", "TargetLevelX", "160", t, sizeof(t), ini); ov_tgLvX = atof(t);
    GetPrivateProfileStringA("Hud", "TargetLevelY", "118", t, sizeof(t), ini); ov_tgLvY = atof(t);
    {   double dx = 0, dy = 0;
        GetPrivateProfileStringA("Hud", "TargetOffset", "0,0", t, sizeof(t), ini);
        if (sscanf(t, "%lf ,%lf", &dx, &dy) >= 1 && dx >= -640 && dx <= 640 && dy >= -360 && dy <= 360) { ov_tgLvX += dx; ov_tgLvY += dy; } }
    ov_enable = ov_allyOn || ov_buffOn || ov_infoOn || ov_tgLvOn || GetPrivateProfileIntA("Rescue", "Enable", 0, ini) != 0   /* (248) 手当てのお知らせ */
        || GetPrivateProfileIntA("MapEdit", "ShowPos", 0, ini) != 0 || GetPrivateProfileIntA("MapEdit", "PosKey", 0, ini) != 0;   /* (321) */
    ov_resW = GetPrivateProfileIntA("Display", "Width", 0, ini);
    ov_resH = GetPrivateProfileIntA("Display", "Height", 0, ini);
    if (ov_resW < 640 || ov_resW > 7680 || ov_resH < 480 || ov_resH > 4320) ov_resW = ov_resH = 0;
    ov_drawProbe = GetPrivateProfileIntA("Debug", "DrawProbe", 0, ini) != 0;   /* (382) */
    GetPrivateProfileStringA("Hud", "NoticeFontSize", "24", t, sizeof(t), ini); ov_noticeFont = atof(t); if (ov_noticeFont < 8 || ov_noticeFont > 80) ov_noticeFont = 24;   /* (400) */
    GetPrivateProfileStringA("Hud", "NoticeY", "230", t, sizeof(t), ini); ov_noticeY = atof(t); if (ov_noticeY < 0 || ov_noticeY > 700) ov_noticeY = 230;   /* (395) */
    {   /* (385) [Hud] EnemyStratagemCountOffset: 敵の大規模秘計の発動までの数字をずらす量(1280×720 の座標、横,縦) */
        char t[64]; double dx = 0, dy = 0;
        GetPrivateProfileStringA("Hud", "EnemyStratagemCountOffset", "0,0", t, sizeof(t), ini);
        if (sscanf(t, "%lf ,%lf", &dx, &dy) < 1 || dx < -1280 || dx > 1280 || dy < -720 || dy > 720) dx = dy = 0;
        ov_lsDx = (float)dx; ov_lsDy = (float)dy; ov_lsMove = (dx != 0 || dy != 0);
        if (ov_lsMove) ov_log("[設定] (385) 敵の大規模秘計の数字の位置: 横 %+.0f / 縦 %+.0f", dx, dy);
    }
    GetModuleFileNameA(NULL, ov_dpPath, MAX_PATH); { char *q = strrchr(ov_dpPath, '\\'); if (q) strcpy(q + 1, "DW8E_DrawProbe.txt"); }
    ov_aniso = GetPrivateProfileIntA("Display", "Anisotropy", 0, ini);
    if (ov_aniso != 2 && ov_aniso != 4 && ov_aniso != 8 && ov_aniso != 16) ov_aniso = 0;
    GetPrivateProfileStringA("Display", "DepthOfField", "1", t, sizeof(t), ini);
    ov_dofHook = (atof(t) != 1.0) || GetPrivateProfileIntA("Display", "DofToggleKey", 0, ini) != 0;
    ov_minId = GetPrivateProfileIntA("AllyHP", "MinID", 2, ini);
    ov_maxId = GetPrivateProfileIntA("AllyHP", "MaxID", 8, ini);
    ov_toggleKey = GetPrivateProfileIntA("AllyHP", "ToggleKey", 0x78, ini);
    ov_showMax = GetPrivateProfileIntA("AllyHP", "ShowMax", 1, ini);
    ov_showName = GetPrivateProfileIntA("AllyHP", "ShowName", 1, ini);
    ov_showCamp = GetPrivateProfileIntA("AllyHP", "ShowCamp", 1, ini);
    read_gaiji(ini);
    GetPrivateProfileStringA("AllyHP", "X", "12", t, sizeof(t), ini); ov_x = atof(t);
    GetPrivateProfileStringA("AllyHP", "Y", "118", t, sizeof(t), ini); ov_y = atof(t);
    GetPrivateProfileStringA("AllyHP", "FontSize", "15", t, sizeof(t), ini); ov_font = atof(t);
    GetPrivateProfileStringA("AllyHP", "LineGap", "2", t, sizeof(t), ini); ov_gap = atof(t);
    GetPrivateProfileStringA("AllyHP", "FontName", "Meiryo", t, sizeof(t), ini);
    MultiByteToWideChar(CP_ACP, 0, t, -1, ov_fontName, 64);
    if (ov_font < 6 || ov_font > 100) ov_font = 15;
    if (ov_minId < 0) ov_minId = 0;
    if (ov_maxId > 599) ov_maxId = 599;
}

/* ---------------------------------------------------------------- */
typedef struct { int typeId; float hp, maxHp; float ratio; DWORD owner; } Row;   /* maxHp = 0 なら最大HPが分からない(割合だけ) */

/* 最後に分かった最大HP(600番の行ごと)。近くにいる間(参加者の表に登録中)に覚え、離れたら割合 × これで出す */
static struct { DWORD owner; int typeId; float maxHp; } ov_maxCache[600];
DWORD ov_nearRows, ov_farRows;

static int collect_rows(Row *out, int max)
{
    DWORD base, i;
    int n = 0, a, b;
    static int nearOf[600];
    if (!g_base) return 0;
    base = *(volatile DWORD *)(g_base + mod_addr(0x9C39E0));
    if (!base || IsBadReadPtr((void *)(base + 0x1B7C0), 600 * 0x268) || IsBadReadPtr((void *)(base + 0x75B80), 150 * 0x38)) return 0;
    /* 参加者の表(近くにいて登録されている武将)の本人の行 */
    for (i = 0; i < 600; i++) nearOf[i] = -1;
    for (i = 0; i < 150; i++) {
        const BYTE *row = (const BYTE *)(base + 0x75B80 + i * 0x38);
        DWORD link = *(const DWORD *)(row + 8), member = *(const DWORD *)(row + 0xC);
        if (link < 600 && member == 0) nearOf[link] = (int)i;
    }
    ov_nearRows = ov_farRows = 0;
    /* 600番の行(戦場の全ての武将。離れていても残る)。+0x38 = HPの割合(1000 で満タン) */
    for (i = 0; i < 600 && n < max; i++) {
        const BYTE *e = (const BYTE *)(base + 0x1B7C0 + i * 0x268);
        int typeId = *(const int *)(e + 0x44);
        DWORD owner = *(const DWORD *)(e + 0x30);
        int pm = *(const int *)(e + 0x38);
        if (typeId < ov_minId || typeId > ov_maxId) continue;
        if (owner == 0 || owner >= 0x10000) continue;
        if (owner >= 2055 && owner <= 2092) continue;   /* 汎用の兵士(随伴・兵長など)。武将ではない */
        if (*(const DWORD *)(e + 0x1C) != 0) continue;  /* 隊の中の番号(0 = 本人、1〜 = 随伴) */
        {
            int k, dup = 0;
            for (k = 0; k < n; k++) if (out[k].owner == owner) dup = 1;
            if (dup) continue;
        }
        if (ov_maxCache[i].owner != owner || ov_maxCache[i].typeId != typeId) {
            ov_maxCache[i].owner = owner; ov_maxCache[i].typeId = typeId; ov_maxCache[i].maxHp = 0;
        }
        out[n].typeId = typeId; out[n].owner = owner;
        if (nearOf[i] >= 0) {
            const BYTE *row = (const BYTE *)(base + 0x75B80 + nearOf[i] * 0x38);
            float hp = *(const float *)(row + 0x14), mx = *(const float *)(row + 0x1C);
            if (mx > 0.0f && mx < 1e7f && hp == hp) {
                if (hp < 0) hp = 0;
                ov_maxCache[i].maxHp = mx;
                out[n].hp = hp; out[n].maxHp = mx; out[n].ratio = hp / mx;
                n++; ov_nearRows++;
                continue;
            }
        }
        if (pm < 0 || pm > 100000) continue;
        out[n].ratio = pm / 1000.0f;
        if (out[n].ratio > 1.0f) out[n].ratio = 1.0f;
        out[n].maxHp = ov_maxCache[i].maxHp;
        out[n].hp = out[n].ratio * out[n].maxHp;
        n++; ov_farRows++;
    }
    /* TypeID の順に並べる(同じ TypeID が2つあれば両方出す) */
    for (a = 1; a < n; a++)
        for (b = a; b > 0 && out[b - 1].typeId > out[b].typeId; b--) { Row t = out[b]; out[b] = out[b - 1]; out[b - 1] = t; }
    return n;
}

/* 名前: 帯のメッセージの名前の欄を作る FUN_00ec8e90 の種類 1 と同じ方法。
   TypeID(0〜0x13)ごとの武将の欄 = [Launch.exe+9C39E0] + 0xDC5BC + TypeID × 0x2E8 を EAX に入れて
   FUN_00ebbca0(Ghidra、Launch.exe+6FBCA0)を呼ぶと Shift-JIS の名前が返る(エディット武将も正しい番号で名前を引く。ESI は保たれる)。
   ゲームの外字(Shift-JIS に無い字。例: F0 4B =「蒯」)は表で置き換える。1人1回だけ呼んで覚える(TypeID と Owner が変われば取り直す)。 */
static struct { DWORD owner; int state; WCHAR name[24]; } ov_nameCache[0x14];   /* state 0 = まだ、1 = 名前あり、2 = 取れない */
DWORD ov_nameOk, ov_nameFail, ov_gaijiUnknown[8];
static int ov_nGaijiUnknown;
static struct { WORD code; WCHAR ch; } ov_gaiji[64] = { {0xF04B, 0x84AF /* 蒯 */} };
static int ov_nGaiji = 1;

static __attribute__((unused)) const char *call_name_fn(DWORD slot)
{
    const char *r;
    DWORD fn = g_base + mod_addr(0x6FBCA0);
    __asm__ volatile ("call *%[f]" : "=a"(r) : "a"(slot), [f] "r"(fn) : "ecx", "edx", "memory", "cc");
    return r;
}

/* Shift-JIS(ゲームの外字を含む)→ UTF-16 */
static int sjis_to_w(const unsigned char *p, int n, WCHAR *out, int max)
{
    int i = 0, o = 0;
    while (i < n && o < max - 1) {
        unsigned c = p[i];
        if (((c >= 0x81 && c <= 0x9F) || (c >= 0xE0 && c <= 0xFC)) && i + 1 < n) {
            WORD code = (WORD)((c << 8) | p[i + 1]);
            int k, done = 0;
            for (k = 0; k < ov_nGaiji; k++) if (ov_gaiji[k].code == code) { out[o++] = ov_gaiji[k].ch; done = 1; break; }
            if (!done) {
                if (c >= 0xF0 && c <= 0xF9) {   /* 表に無い外字: 記録して「□」 */
                    int seen = 0;
                    for (k = 0; k < ov_nGaijiUnknown; k++) if (ov_gaijiUnknown[k] == code) seen = 1;
                    if (!seen && ov_nGaijiUnknown < 8) ov_gaijiUnknown[ov_nGaijiUnknown++] = code;
                    out[o++] = 0x25A1;
                } else if (MultiByteToWideChar(932, 0, (const char *)p + i, 2, out + o, 1) == 1) o++;
                else out[o++] = 0x30FB;
            }
            i += 2;
        } else {
            if (MultiByteToWideChar(932, 0, (const char *)p + i, 1, out + o, 1) == 1) o++;
            i++;
        }
    }
    out[o] = 0;
    return o;
}

typedef const char *(__cdecl *PFN_NameById)(DWORD);
static void get_name(const Row *row, WCHAR *buf, int len)
{
    int t = row->typeId;
    if (ov_showName && t >= 0 && t < 0x14) {
        if (ov_nameCache[t].state == 0 || ov_nameCache[t].owner != row->owner) {
            /* ゲームの FUN_00ebbce0 と同じ: 武将の記録の番号(600番の Owner、0〜0x937)→ 記録の表 [Launch.exe+9C3BDC] + 番号×0x48 の
               +0(2バイト)= 名前の番号(0〜0x8DD、エディット武将は 1100 など)→ FUN_00d6e010(Launch.exe+5AE010)で Shift-JIS の名前 */
            const char *p = NULL;
            DWORD rec = *(volatile DWORD *)(g_base + mod_addr(0x9C3BDC));
            if (row->owner <= 0x937 && rec && !IsBadReadPtr((void *)(rec + row->owner * 0x48), 2)) {
                int nameId = *(const short *)(rec + row->owner * 0x48);
                if (nameId >= 0 && nameId <= 0x8DD) p = ((PFN_NameById)(g_base + mod_addr(0x5AE010)))((DWORD)nameId);
            }
            int k = 0;
            ov_nameCache[t].owner = row->owner;
            ov_nameCache[t].state = 2;
            if (p && !IsBadReadPtr(p, 1)) {
                while (k < 40 && !IsBadReadPtr(p + k, 1) && p[k]) k++;
                if (k > 0 && k < 40) {
                    if (mod_lang() != 0) {   /* 英語版・中国語版: UTF-8 として読めなければ Windows-1252(英語)/ Big5(繁体字、950) */
                        int kk = k > 23 ? 23 : k;
                        int w = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, p, kk, ov_nameCache[t].name, 23);
                        if (w <= 0) w = MultiByteToWideChar(mod_lang() == 2 ? 950 : 1252, 0, p, kk, ov_nameCache[t].name, 23);
                        if (w > 0) { ov_nameCache[t].name[w] = 0; ov_nameCache[t].state = 1; }
                    } else if (sjis_to_w((const unsigned char *)p, k, ov_nameCache[t].name, 24) > 0) ov_nameCache[t].state = 1;
                }
            }
            if (ov_nameCache[t].state == 1) ov_nameOk++; else ov_nameFail++;
        }
        if (ov_nameCache[t].state == 1) { _snwprintf(buf, len, L"%ls", ov_nameCache[t].name); buf[len - 1] = 0; return; }
    }
    _snwprintf(buf, len, L"ID:%d", t);
    buf[len - 1] = 0;
}

/* version.ini の [AllyHP] Gaiji=F04B:84AF,F04C:xxxx(外字のコード:Unicode、16進)で外字の表を足す */
static void read_gaiji(const char *ini)
{
    char t[512], *q;
    GetPrivateProfileStringA("AllyHP", "Gaiji", "", t, sizeof(t), ini);
    for (q = t; *q && ov_nGaiji < 64;) {
        unsigned long a, b;
        char *e;
        while (*q == ' ' || *q == ',') q++;
        a = strtoul(q, &e, 16);
        if (e == q || *e != ':') break;
        q = e + 1;
        b = strtoul(q, &e, 16);
        if (e == q) break;
        q = e;
        if (a >= 0x8140 && a <= 0xFCFC && b > 0 && b < 0x10000) { ov_gaiji[ov_nGaiji].code = (WORD)a; ov_gaiji[ov_nGaiji].ch = (WCHAR)b; ov_nGaiji++; }
    }
}

static void draw_text(const WCHAR *s, int x, int y, D3DCOLOR col)
{
    RECT r;
    static const int ox[8] = {-1, 1, 0, 0, -1, -1, 1, 1}, oy[8] = {0, 0, -1, 1, -1, 1, -1, 1};
    int k, w = ov_fontPx >= 24 ? 2 : 1;
    for (k = 0; k < 8; k++) {
        SetRect(&r, x + ox[k] * w, y + oy[k] * w, x + 2000, y + 400);
        ID3DXFont_DrawTextW(ov_fnt, NULL, s, -1, &r, DT_NOCLIP | DT_LEFT | DT_TOP, D3DCOLOR_ARGB(230, 0, 0, 0));
    }
    SetRect(&r, x, y, x + 2000, y + 400);
    ID3DXFont_DrawTextW(ov_fnt, NULL, s, -1, &r, DT_NOCLIP | DT_LEFT | DT_TOP, col);
}

/* 描画の設定の控え(状態のまとめ CreateStateBlock が使えない装置でも戻せるように、文字の部品が変える物を1つずつ控える) */
static const D3DRENDERSTATETYPE ov_rsList[] = {
    D3DRS_ZENABLE, D3DRS_ZWRITEENABLE, D3DRS_ZFUNC, D3DRS_FILLMODE, D3DRS_SHADEMODE, D3DRS_CULLMODE,
    D3DRS_ALPHABLENDENABLE, D3DRS_SRCBLEND, D3DRS_DESTBLEND, D3DRS_BLENDOP, D3DRS_SEPARATEALPHABLENDENABLE,
    D3DRS_SRCBLENDALPHA, D3DRS_DESTBLENDALPHA, D3DRS_BLENDOPALPHA, D3DRS_ALPHATESTENABLE, D3DRS_ALPHAREF, D3DRS_ALPHAFUNC,
    D3DRS_STENCILENABLE, D3DRS_CLIPPING, D3DRS_CLIPPLANEENABLE, D3DRS_LIGHTING, D3DRS_FOGENABLE, D3DRS_SPECULARENABLE,
    D3DRS_VERTEXBLEND, D3DRS_INDEXEDVERTEXBLENDENABLE, D3DRS_COLORWRITEENABLE, D3DRS_SCISSORTESTENABLE,
    D3DRS_SRGBWRITEENABLE, D3DRS_MULTISAMPLEANTIALIAS, D3DRS_TEXTUREFACTOR, D3DRS_RANGEFOGENABLE, D3DRS_DITHERENABLE,
    D3DRS_ANTIALIASEDLINEENABLE, D3DRS_TWOSIDEDSTENCILMODE, D3DRS_COLORVERTEX, D3DRS_NORMALIZENORMALS, D3DRS_WRAP0
};
#define OV_NRS (sizeof(ov_rsList) / sizeof(ov_rsList[0]))
static const D3DTEXTURESTAGESTATETYPE ov_tsList[] = {
    D3DTSS_COLOROP, D3DTSS_COLORARG1, D3DTSS_COLORARG2, D3DTSS_ALPHAOP, D3DTSS_ALPHAARG1, D3DTSS_ALPHAARG2,
    D3DTSS_TEXCOORDINDEX, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTSS_RESULTARG
};
#define OV_NTS (sizeof(ov_tsList) / sizeof(ov_tsList[0]))
static const D3DSAMPLERSTATETYPE ov_ssList[] = {
    D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV, D3DSAMP_ADDRESSW, D3DSAMP_MAGFILTER, D3DSAMP_MINFILTER, D3DSAMP_MIPFILTER,
    D3DSAMP_MIPMAPLODBIAS, D3DSAMP_MAXMIPLEVEL, D3DSAMP_SRGBTEXTURE
};
#define OV_NSS (sizeof(ov_ssList) / sizeof(ov_ssList[0]))
typedef struct {
    DWORD rs[OV_NRS]; BYTE rsOk[OV_NRS];
    DWORD ts[2][OV_NTS]; BYTE tsOk[2][OV_NTS];
    DWORD ss[OV_NSS]; BYTE ssOk[OV_NSS];
    IDirect3DBaseTexture9 *tex[2];
    IDirect3DVertexShader9 *vs; IDirect3DPixelShader9 *ps; IDirect3DVertexDeclaration9 *decl;
    DWORD fvf; int fvfOk;
    IDirect3DVertexBuffer9 *vb; UINT vbOff, vbStride; IDirect3DIndexBuffer9 *ib;
    D3DMATRIX m[3]; BYTE mOk[3];
} OvSaved;
static const D3DTRANSFORMSTATETYPE ov_mList[3] = {D3DTS_WORLD, D3DTS_VIEW, D3DTS_PROJECTION};

static void ov_save(IDirect3DDevice9 *d, OvSaved *v)
{
    unsigned i, k;
    memset(v, 0, sizeof(*v));
    for (i = 0; i < OV_NRS; i++) v->rsOk[i] = SUCCEEDED(IDirect3DDevice9_GetRenderState(d, ov_rsList[i], &v->rs[i]));
    for (k = 0; k < 2; k++) for (i = 0; i < OV_NTS; i++) v->tsOk[k][i] = SUCCEEDED(IDirect3DDevice9_GetTextureStageState(d, k, ov_tsList[i], &v->ts[k][i]));
    for (i = 0; i < OV_NSS; i++) v->ssOk[i] = SUCCEEDED(IDirect3DDevice9_GetSamplerState(d, 0, ov_ssList[i], &v->ss[i]));
    for (k = 0; k < 2; k++) if (FAILED(IDirect3DDevice9_GetTexture(d, k, &v->tex[k]))) v->tex[k] = NULL;
    if (FAILED(IDirect3DDevice9_GetVertexShader(d, &v->vs))) v->vs = NULL;
    if (FAILED(IDirect3DDevice9_GetPixelShader(d, &v->ps))) v->ps = NULL;
    if (FAILED(IDirect3DDevice9_GetVertexDeclaration(d, &v->decl))) v->decl = NULL;
    v->fvfOk = SUCCEEDED(IDirect3DDevice9_GetFVF(d, &v->fvf));
    if (FAILED(IDirect3DDevice9_GetStreamSource(d, 0, &v->vb, &v->vbOff, &v->vbStride))) v->vb = NULL;
    if (FAILED(IDirect3DDevice9_GetIndices(d, &v->ib))) v->ib = NULL;
    for (i = 0; i < 3; i++) v->mOk[i] = SUCCEEDED(IDirect3DDevice9_GetTransform(d, ov_mList[i], &v->m[i]));
}

static void ov_restore(IDirect3DDevice9 *d, OvSaved *v)
{
    unsigned i, k;
    for (i = 0; i < OV_NRS; i++) if (v->rsOk[i]) IDirect3DDevice9_SetRenderState(d, ov_rsList[i], v->rs[i]);
    for (k = 0; k < 2; k++) for (i = 0; i < OV_NTS; i++) if (v->tsOk[k][i]) IDirect3DDevice9_SetTextureStageState(d, k, ov_tsList[i], v->ts[k][i]);
    for (i = 0; i < OV_NSS; i++) if (v->ssOk[i]) IDirect3DDevice9_SetSamplerState(d, 0, ov_ssList[i], v->ss[i]);
    for (k = 0; k < 2; k++) { IDirect3DDevice9_SetTexture(d, k, v->tex[k]); if (v->tex[k]) IDirect3DBaseTexture9_Release(v->tex[k]); }
    IDirect3DDevice9_SetVertexShader(d, v->vs); if (v->vs) IDirect3DVertexShader9_Release(v->vs);
    IDirect3DDevice9_SetPixelShader(d, v->ps); if (v->ps) IDirect3DPixelShader9_Release(v->ps);
    if (v->decl) { IDirect3DDevice9_SetVertexDeclaration(d, v->decl); IDirect3DVertexDeclaration9_Release(v->decl); }
    else if (v->fvfOk) IDirect3DDevice9_SetFVF(d, v->fvf);
    IDirect3DDevice9_SetStreamSource(d, 0, v->vb, v->vbOff, v->vbStride); if (v->vb) IDirect3DVertexBuffer9_Release(v->vb);
    IDirect3DDevice9_SetIndices(d, v->ib); if (v->ib) IDirect3DIndexBuffer9_Release(v->ib);
    for (i = 0; i < 3; i++) if (v->mOk[i]) IDirect3DDevice9_SetTransform(d, ov_mList[i], &v->m[i]);
}

/* (122) プレイヤーの強化(アイテムの効果)。キャラ = [[9C3A28]+0xDC+番号*4](番号 = [[9C39E4]+0x110])。
   キャラ +0x208 から つながった表: +4 種類(0 攻撃 2 倍、1 防御 2 倍、2 移動速度)、+0xC 次、+0x10 最大、+0x14 残り(フレーム、60 で 1 秒) */
static DWORD ov_rd(DWORD a) { return (a && !IsBadReadPtr((void *)a, 4)) ? *(volatile DWORD *)a : 0; }
static float ov_rf(DWORD a) { return (a && !IsBadReadPtr((void *)a, 4)) ? *(volatile float *)a : 0.0f; }
DWORD ov_buffSeen;
extern DWORD bmRing[32], bmPos;   /* hooks.S (126): 強化の表を持つ物の輪 */
static DWORD ov_bmMod, ov_bmOff, ov_bmUnit;   /* 見つけたプレイヤーの物・自分の物を指す場所・自分の物 */
DWORD ov_bmFound;
static DWORD player_unit(void)
{
    DWORD pt, p1, t;
    if (!g_base) return 0;
    pt = ov_rd(g_base + mod_addr(0x9C39E4));
    if (!pt) return 0;
    p1 = ov_rd(pt + 0x110);
    if (p1 >= 0x96) return 0;
    t = ov_rd(g_base + mod_addr(0x9C3A28));
    return t ? ov_rd(t + 0xDC + p1 * 4) : 0;
}
/* (139) 自分(1P)の 無双ゲージの本数 / 最大本数(プレイヤーの表 [9C39E4] の 1P の行 +0x1E4 / +0x1E5)と HP / 最大HP(参加者の表 +0x14 / +0x1C) */
static int player_info(int *bars, int *maxBars, float *hp, float *maxHp)
{
    DWORD pt, p1, b0, w;
    if (!g_base) return 0;
    pt = ov_rd(g_base + mod_addr(0x9C39E4));
    if (!pt) return 0;
    p1 = ov_rd(pt + 0x110);
    if (p1 >= 0x96) return 0;
    w = ov_rd(pt + 0x1E4);
    *bars = (int)(w & 0xFF); *maxBars = (int)((w >> 8) & 0xFF);
    b0 = ov_rd(g_base + mod_addr(0x9C39E0));
    if (!b0) return 0;
    *hp = ov_rf(b0 + 0x75B80 + p1 * 0x38 + 0x14);
    *maxHp = ov_rf(b0 + 0x75B80 + p1 * 0x38 + 0x1C);
    if (*maxHp <= 0.0f || *maxHp > 1e7f || *maxBars > 9) return 0;
    return 1;
}
/* (164) 参加者の番号 → 武将の Lv。参加者の表 +0x28 = 人の番号(0〜0x937)。武将の記録([9C3B8C] + 番号 × 0xD4)の +0x63 = Lv − 1、
   記録の番号 → 人の番号 は [9C3B58] + 0x1C + 番号 × 2(word)。逆向きは探して覚える(k = 0 自分 / 1 ターゲット)。無ければ -1 */
static int part_level(DWORD part, int k)
{
    DWORD b0, person, map, recs, i;
    if (!g_base || part >= 0x96) return -1;
    b0 = ov_rd(g_base + mod_addr(0x9C39E0));
    if (!b0) return -1;
    person = ov_rd(b0 + 0x75B80 + part * 0x38 + 0x28);
    if (person > 0x937) return -1;
    map = ov_rd(g_base + mod_addr(0x9C3B58)); recs = ov_rd(g_base + mod_addr(0x9C3B8C));
    if (k == 0 && recs) {   /* (165) 自分は 争覇の自分の記録の番号([9DAE84]+0x2298)を先に使う(エディット武将は人の番号から探せない) */
        DWORD pi = ov_rd(g_base + mod_addr(0x9DAE84));
        if (pi && !IsBadReadPtr((void *)(pi + 0x2298), 2)) {
            int id = *(volatile short *)(pi + 0x2298);
            if (id >= 0 && id <= 0x836 && !IsBadReadPtr((void *)(recs + id * 0xD4 + 0x63), 1)) {
                ov_lvLast[0] = person; ov_lvRec[0] = (DWORD)id;
                return (int)*(volatile BYTE *)(recs + id * 0xD4 + 0x63) + ov_lvAdd;
            }
        }
    }
    if (!map || !recs || IsBadReadPtr((void *)(map + 0x1C), 0x837 * 2) || IsBadReadPtr((void *)recs, 0x837 * 0xD4)) return -1;
    if (person != ov_lvLast[k] || ov_lvRec[k] > 0x836 || *(volatile WORD *)(map + 0x1C + ov_lvRec[k] * 2) != (WORD)person) {
        ov_lvLast[k] = person; ov_lvRec[k] = 0xFFFFFFFF;
        for (i = 0; i < 0x837; i++) if (*(volatile WORD *)(map + 0x1C + i * 2) == (WORD)person) { ov_lvRec[k] = i; break; }
        if (ov_lvRec[k] > 0x836) ov_lvMiss++;
    }
    if (ov_lvRec[k] > 0x836) return -1;
    return (int)*(volatile BYTE *)(recs + ov_lvRec[k] * 0xD4 + 0x63) + ov_lvAdd;
}
/* (164) ターゲット(プレイヤーの表の 1P の行 +0x11C = 狙っている参加者の番号)の Lv。HP が 0 なら出さない */
static int target_level(void)
{
    DWORD pt, part, b0;
    if (!g_base) return -1;
    pt = ov_rd(g_base + mod_addr(0x9C39E4));
    if (!pt) return -1;
    part = ov_rd(pt + 0x11C);
    if (part >= 0x96) return -1;
    b0 = ov_rd(g_base + mod_addr(0x9C39E0));
    if (!b0 || IsBadReadPtr((void *)(b0 + 0x75B80 + part * 0x38), 0x38)) return -1;
    if (!(*(volatile float *)(b0 + 0x75B80 + part * 0x38 + 0x14) > 0.0f)) return -1;
    return part_level(part, 1);
}
/* (486) ターゲットの Owner(600 番の行 +0x30)・TypeID(+0x44)・戦意(組 +0xE0、0〜4) */
static int target_owner(DWORD *own, int *tid, int *mor)
{
    DWORD pt, part, b0, link, e, g;
    if (!g_base) return 0;
    pt = ov_rd(g_base + mod_addr(0x9C39E4));
    if (!pt || (part = ov_rd(pt + 0x11C)) >= 0x96) return 0;
    b0 = ov_rd(g_base + mod_addr(0x9C39E0));
    if (!b0 || IsBadReadPtr((void *)(b0 + 0x75B80 + part * 0x38), 0x38)) return 0;
    link = *(volatile DWORD *)(b0 + 0x75B80 + part * 0x38 + 8);
    if (link >= 600) return 0;
    e = b0 + 0x1B7C0 + link * 0x268;
    *own = *(volatile DWORD *)(e + 0x30); *tid = *(volatile int *)(e + 0x44); *mor = -1;
    if (*tid >= 0 && *tid < 0xFA) { g = b0 + 0x628 + *tid * 0x1BC; if (!IsBadReadPtr((void *)(g + 0xE0), 4)) *mor = *(volatile int *)(g + 0xE0); }
    return *own > 0 && *own < 0x10000;
}
/* (228) ターゲットの HP(参加者の行 +0x14 今 / +0x1C 最大)。無ければ 0 */
static int target_hp(float *hp, float *mx)
{
    DWORD pt, part, b0;
    if (!g_base) return 0;
    pt = ov_rd(g_base + mod_addr(0x9C39E4));
    if (!pt || (part = ov_rd(pt + 0x11C)) >= 0x96) return 0;
    b0 = ov_rd(g_base + mod_addr(0x9C39E0));
    if (!b0 || IsBadReadPtr((void *)(b0 + 0x75B80 + part * 0x38), 0x38)) return 0;
    *hp = *(volatile float *)(b0 + 0x75B80 + part * 0x38 + 0x14);
    *mx = *(volatile float *)(b0 + 0x75B80 + part * 0x38 + 0x1C);
    return *hp > 0.0f && *mx > 0.0f && *mx < 1e7f;
}
static int player_level(void)
{
    DWORD pt;
    if (!g_base) return -1;
    pt = ov_rd(g_base + mod_addr(0x9C39E4));
    return pt ? part_level(ov_rd(pt + 0x110), 0) : -1;
}
/* 輪の中の物のうち、中(0〜0x800)に自分の物の番地を持つ物をプレイヤーの物とする。
   場所が一度分かったら、その場所だけで確かめる(30 フレームごとに探し直す) */
static DWORD find_player_mod(void)
{
    /* (128) 自分の物([[9C3A28]+0xDC+番号*4])そのものが強化の表(+0x208)を持つ。秘計の強化はその中の部品(+0x130 など、輪で見つける) */
    DWORD u = player_unit();
    if (u && u != ov_bmMod) { ov_bmMod = u; ov_bmUnit = u; ov_bmOff = 0; ov_bmFound++; }
    return u;
}
/* (129) 種類 → 出す分類。0 攻撃 / 1 防御 / 2 速さ(アイテム 0〜2、秘計 49〜51)、3 攻撃速度(52)、4 回復(53)、5 無敵(55・56)、
   6 羅刹(57)、7 修羅(58)、8 不動(59、スーパーアーマー)、9 捕縛(60)。武器の効果(4 貫通・26 など)や分からない物は -1(出さない) */
#define BUFF_NCAT 10
static int buff_cat(DWORD ty)
{
    if (ty <= 2) return (int)ty;
    if (ty >= 49 && ty <= 53) return (int)(ty - 49);
    if (ty == 55 || ty == 56) return 5;
    if (ty >= 57 && ty <= 60) return (int)(ty - 51);
    return -1;
}
static float bmul[16];
/* プレイヤーの物(+0x208)と、その中の部品(輪の物のうち 自分の物〜+0x1000)の強化を集め、
   分類ごとに残りの一番長い物を 1 つ出す(後から使った物で上書きされるため)。BuffShowAll=1 なら分からない種類も出す(調べる用) */
static int collect_buffs(int *typ, float *sec, int max)
{
    DWORD mods[8], u;
    int nm = 0, i, n = 0;
    float best[BUFF_NCAT], bm[BUFF_NCAT];
    u = find_player_mod();
    if (!u) return 0;
    for (i = 0; i < BUFF_NCAT; i++) best[i] = bm[i] = 0;
    mods[nm++] = u;
    for (i = 0; i < 32 && nm < 8; i++) if (bmRing[i] > u && bmRing[i] < u + 0x1000) mods[nm++] = bmRing[i];
    for (i = 0; i < nm; i++) {
        DWORD node = ov_rd(mods[i] + 0x208), k;
        for (k = 0; k < 32 && node; k++) {
            DWORD ty = ov_rd(node + 4);
            float mx = ov_rf(node + 0x10), rem = ov_rf(node + 0x14), mul = ov_rf(node + 8);
            if (mx > 0.5f && mx <= 72000.0f && rem > 0.0f && rem <= mx) {
                int c = buff_cat(ty);
                if (c >= 0) { if (rem > best[c]) { best[c] = rem; bm[c] = mul; } }
                else if (ov_buffAll && ty < 200 && n < max - BUFF_NCAT) { typ[n] = 100 + (int)ty; sec[n] = rem / 60.0f; bmul[n] = mul; n++; }
            }
            node = ov_rd(node + 0xC);
        }
    }
    for (i = 0; i < BUFF_NCAT && n < max; i++) if (best[i] > 0) { typ[n] = i; sec[n] = best[i] / 60.0f; bmul[n] = bm[i]; n++; }
    if (n) ov_buffSeen++;
    return n;
}
/* (123) mod_status 用: 強化を探す道筋の値と、強化を持っているキャラの番号 */
void ov_buffDiag(FILE *f)
{
    DWORD pt, p1 = 0xFFFFFFFF, t, i;
    int shown = 0;
    if (!g_base) return;
    pt = ov_rd(g_base + mod_addr(0x9C39E4));
    if (pt) p1 = ov_rd(pt + 0x110);
    t = ov_rd(g_base + mod_addr(0x9C3A28));
    fprintf(f, "[強化の残り時間] 表示 %d 回 / プレイヤーの番号 %ld / 物の表 %08lX / 自分の物 %08lX / 強化の物 %08lX(+%lX、見つけた %lu 回)/ 集めた %lu\r\n", (int)ov_buffSeen, (long)p1, t,
        (t && p1 < 0x96) ? ov_rd(t + 0xDC + p1 * 4) : 0, ov_bmMod, ov_bmOff, ov_bmFound, bmPos);
    if (!t) return;
    if (p1 < 0x96) {   /* プレイヤーのつながった表を全部(8 個まで) */
        DWORD ch = ov_rd(t + 0xDC + p1 * 4), node = ch ? ov_rd(ch + 0x208) : 0, k;
        for (k = 0; k < 8 && node; k++) {
            fprintf(f, "  自分の %lu 個目 %08lX: +0 %08lX +4 %08lX +10 %g +14 %g\r\n", k + 1, node, ov_rd(node), ov_rd(node + 4), ov_rf(node + 0x10), ov_rf(node + 0x14));
            node = ov_rd(node + 0xC);
        }
    }
    for (i = 0; i < 0x96 && shown < 6; i++) {
        DWORD ch = ov_rd(t + 0xDC + i * 4), node, k;
        if (!ch) continue;
        node = ov_rd(ch + 0x208);
        for (k = 0; k < 32 && node; k++) {
            float mx = ov_rf(node + 0x10), rem = ov_rf(node + 0x14);
            if (mx > 0.5f && rem > 0.5f && rem < 1e6f) {
                fprintf(f, "  番号 %lu のキャラ %08lX: 種類 %ld 最大 %.0f 残り %.0f\r\n", i, ch, (long)ov_rd(node + 4), mx, rem);
                shown++;
            }
            node = ov_rd(node + 0xC);
        }
    }
}
/* (125) 調べ: 30 フレームごとに全員の強化を見て、新しい (番号, 種類, 最大) を mod_log に書く(64 種類まで) */
static void buff_probe(void)
{
    static DWORD cnt, seen[64][3];
    static int nSeen;
    DWORD i, pm;
    if (++cnt % 30 || nSeen >= 64 || !g_base) return;
    pm = ov_bmMod;
    for (i = 0; i < 32; i++) {
        DWORD ch = bmRing[i], node, k;
        if (!ch) continue;
        node = ov_rd(ch + 0x208);
        for (k = 0; k < 32 && node; k++) {
            DWORD ty = ov_rd(node + 4);
            float mx = ov_rf(node + 0x10), rem = ov_rf(node + 0x14);
            if (mx > 0.5f && mx < 1e6f && rem > 0.5f) {
                int j, dup = 0;
                for (j = 0; j < nSeen; j++) if (seen[j][0] == (pm && ch >= pm && ch < pm + 0x1000) && seen[j][1] == ty && seen[j][2] == (DWORD)mx) dup = 1;
                if (!dup && nSeen < 64) {
                    seen[nSeen][0] = (pm && ch >= pm && ch < pm + 0x1000); seen[nSeen][1] = ty; seen[nSeen][2] = (DWORD)mx; nSeen++;
                    ov_log("[強化の調べ] %s の物 %08lX: 種類 %lu 最大 %.0f 残り %.0f +8 %g", (pm && ch >= pm && ch < pm + 0x1000) ? "自分" : "他", ch, ty, mx, rem, ov_rf(node + 8));
                }
            }
            node = ov_rd(node + 0xC);
        }
    }
}
/* (248) 短いお知らせ(手当てなど): 画面の上の真ん中に 3 秒。version.c の ov_toastRescue から */
static WCHAR ov_toast[128]; static volatile DWORD ov_toastUntil;
void ov_toastRescue(int typeId, DWORD owner, int from, int to)
{
    Row r;
    WCHAR nm[64];
    memset(&r, 0, sizeof(r)); r.typeId = typeId; r.owner = owner;
    get_name(&r, nm, 64);
    /* (260) 「○○を救援」に */
    if (mod_lang() == 1) _snwprintf(ov_toast, 128, L"Rescued %ls  HP %d%% -> %d%%", nm, from, to);
    else if (mod_lang() == 2) _snwprintf(ov_toast, 128, L"\x6551\x63F4 %ls  HP %d%% \x2192 %d%%", nm, from, to);   /* 「救援 ○○」 */
    else _snwprintf(ov_toast, 128, L"%ls\x3092\x6551\x63F4  HP %d%% \x2192 %d%%", nm, from, to);                  /* 「○○を救援」 */
    ov_toast[127] = 0;
    ov_toastUntil = GetTickCount() + 3000;
}
/* (321) [MapEdit] 位置の記録のお知らせ(3 秒)と 今の位置の行(更新が 1.5 秒止まると消える) */
static WCHAR ov_posLine[160]; static volatile DWORD ov_posUntil;
void ov_toastText(const WCHAR *t) { wcsncpy(ov_toast, t, 127); ov_toast[127] = 0; ov_toastUntil = GetTickCount() + 3000; }
void ov_toastTextMs(const WCHAR *t, int ms) { wcsncpy(ov_toast, t, 127); ov_toast[127] = 0; ov_toastUntil = GetTickCount() + (DWORD)ms; }   /* (392) */
/* (476) 注意の数行(エディット画面に入った時など): お知らせの下に 黄色で */
static WCHAR ov_warn[4][160]; static int ov_warnN; static volatile DWORD ov_warnUntil;
void ov_warnLines(const WCHAR *const *t, int n, int ms) { int i; if (n > 4) n = 4; for (i = 0; i < n; i++) { wcsncpy(ov_warn[i], t[i], 159); ov_warn[i][159] = 0; } ov_warnN = n; ov_warnUntil = GetTickCount() + (DWORD)ms; }
void ov_setPosLine(const WCHAR *t) { wcsncpy(ov_posLine, t, 159); ov_posLine[159] = 0; ov_posUntil = GetTickCount() + 1500; }
static void draw_text_center(const WCHAR *s, int cx, int y, D3DCOLOR col)
{
    RECT r = {0, 0, 0, 0};
    ID3DXFont_DrawTextW(ov_fnt, NULL, s, -1, &r, DT_CALCRECT | DT_LEFT | DT_TOP | DT_NOCLIP, col);
    draw_text(s, cx - (r.right - r.left) / 2, y, col);
}

static void render(IDirect3DDevice9 *dev)
{
    Row rows[16];
    int n, i, px, showHp, bt[16], nb = 0, inf = 0, iBars = 0, iMax = 0, iLv = -1, tLv = -1;
    float iHp = 0, iMaxHp = 0;
    float bs[16];
    double sc;
    if (ov_toggleKey > 0 && ov_toggleKey < 256) {
        int down = (GetAsyncKeyState(ov_toggleKey) & 0x8000) != 0;
        if (down && !ov_keyPrev) ov_visible = !ov_visible;
        ov_keyPrev = down;
    }
    showHp = ov_allyOn && ov_visible;
    int toastOn = (int)(ov_toastUntil - GetTickCount()) > 0;   /* (248) */
    int posOn = (int)(ov_posUntil - GetTickCount()) > 0;       /* (321) */
    int warnOn = ov_warnN > 0 && (int)(ov_warnUntil - GetTickCount()) > 0;   /* (476) */
    if (!showHp && !ov_buffOn && !(ov_infoOn && ov_visible) && !(ov_tgLvOn && ov_visible) && !toastOn && !posOn && !warnOn) {
        if (ov_fnt && dev == ov_dev) { ID3DXFont_Release(ov_fnt); ov_fnt = NULL; OV_FREE_N(); ov_fontFreed++; }
        return;
    }
    /* 全画面で別の画面に切り替えた時など、装置が失われている間は描かず、文字の部品も手放す(Reset の邪魔をしない) */
    if (IDirect3DDevice9_TestCooperativeLevel(dev) != D3D_OK) {
        ov_lostCount++;
        if (ov_fnt) { ID3DXFont_Release(ov_fnt); ov_fnt = NULL; OV_FREE_N(); ov_fontFreed++; }
        return;
    }
    n = showHp ? collect_rows(rows, 16) : 0;
    ov_lastRows = (DWORD)n;
    if (ov_buffOn) buff_probe();   /* (125) */
    nb = ov_buffOn ? collect_buffs(bt, bs, 16) : 0;   /* (122) */
    if (ov_infoOn && ov_visible) inf = player_info(&iBars, &iMax, &iHp, &iMaxHp);   /* (139) */
    if (inf && ov_infoLv) iLv = player_level();                       /* (164) */
    if (ov_tgLvOn && ov_visible) tLv = target_level();               /* (164) */
    if (n <= 0 && nb <= 0 && !inf && tLv < 0 && !toastOn && !posOn && !warnOn) {
        /* 戦場の外(メニュー・読み込み・終了の前)が続いたら文字の部品を手放す。
           文字の部品は描画の装置を掴んだままにするので、ゲームが装置を片付ける時に邪魔をしないように。 */
        if (++ov_idleFrames >= 60 && ov_fnt && dev == ov_dev) { ID3DXFont_Release(ov_fnt); ov_fnt = NULL; OV_FREE_N(); ov_fontFreed++; }
        return;
    }
    ov_idleFrames = 0;

    if (dev != ov_dev) {   /* 別の装置: 古い文字の部品は解放せずに捨てる(その装置が既に無いかもしれないため) */
        ov_dev = dev; ov_fnt = NULL; ov_fntN = NULL; ov_bbH = 0; ov_devSwitch++;
    }
    if (!ov_bbH) {
        IDirect3DSurface9 *bb = NULL;
        D3DSURFACE_DESC d;
        if (SUCCEEDED(IDirect3DDevice9_GetBackBuffer(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &bb)) && bb) {
            if (SUCCEEDED(IDirect3DSurface9_GetDesc(bb, &d))) { ov_bbW = (int)d.Width; ov_bbH = (int)d.Height; }
            IDirect3DSurface9_Release(bb);
        }
        if (!ov_bbH) {   /* バックバッファが取れない時: 作った時・Reset の時の大きさ、それも無ければ窓の大きさ */
            ov_bbFail++;
            if (ov_ppW > 0 && ov_ppH > 0) { ov_bbW = ov_ppW; ov_bbH = ov_ppH; }
            else {
                D3DDEVICE_CREATION_PARAMETERS cp;
                RECT rc;
                if (SUCCEEDED(IDirect3DDevice9_GetCreationParameters(dev, &cp)) && cp.hFocusWindow && GetClientRect(cp.hFocusWindow, &rc)) {
                    ov_bbW = rc.right - rc.left; ov_bbH = rc.bottom - rc.top;
                }
            }
        }
        if (ov_bbH <= 0) { ov_bbH = 0; return; }
    }
    sc = ov_bbH / 720.0;   /* 位置と大きさは 横1280×縦720 の座標(ゲームの画面の座標と同じ) */
    px = (int)(ov_font * sc + 0.5);
    if (ov_fnt && px != ov_fontPx) { ID3DXFont_Release(ov_fnt); ov_fnt = NULL; OV_FREE_N(); }
    if (!ov_fnt) {
        if (!p_CreateFontW) {
            HMODULE m = GetModuleHandleA("d3dx9_43.dll");
            if (!m) m = LoadLibraryA("d3dx9_43.dll");
            if (m) p_CreateFontW = (PFN_CreateFontW)GetProcAddress(m, "D3DXCreateFontW");
            if (!p_CreateFontW) { ov_fontFail++; return; }
        }
        if (FAILED(p_CreateFontW(dev, px, 0, FW_BOLD, 1, FALSE, SHIFTJIS_CHARSET, OUT_DEFAULT_PRECIS,
                                 ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, ov_fontName, &ov_fnt))) { ov_fnt = NULL; ov_fontFail++; return; }
        ov_fontPx = px;
    }
    if (toastOn) {   /* (400) お知らせの文字 */
        int pxN = (int)(ov_noticeFont * sc + 0.5);
        if (ov_fntN && pxN != ov_fntNPx) OV_FREE_N();
        if (!ov_fntN && pxN != px && FAILED(p_CreateFontW(dev, pxN, 0, FW_BOLD, 1, FALSE, SHIFTJIS_CHARSET, OUT_DEFAULT_PRECIS,
                                 ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, ov_fontName, &ov_fntN))) ov_fntN = NULL;
        ov_fntNPx = pxN;
    }

    {
        IDirect3DSurface9 *oldRt = NULL, *bb = NULL;
        IDirect3DStateBlock9 *sb = NULL;
        D3DVIEWPORT9 vp;
        /* 描く前のゲームの場面の中かどうかに関係なく描けるように: BeginScene が失敗したら(場面の中)そのまま描き、EndScene しない */
        int began = SUCCEEDED(IDirect3DDevice9_BeginScene(dev));
        if (!began) ov_beginFail++;
        static OvSaved sv;
        IDirect3DDevice9_CreateStateBlock(dev, D3DSBT_ALL, &sb);
#ifdef OV_TEST_NOSB
        if (sb) { IDirect3DStateBlock9_Release(sb); sb = NULL; }
#endif
        if (!sb) { ov_save(dev, &sv); ov_noSb++; }
        IDirect3DDevice9_GetViewport(dev, &vp);
        /* 画面そのもの(バックバッファ)に描く */
        if (SUCCEEDED(IDirect3DDevice9_GetRenderTarget(dev, 0, &oldRt)) &&
            SUCCEEDED(IDirect3DDevice9_GetBackBuffer(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &bb)) && bb && bb != oldRt)
            IDirect3DDevice9_SetRenderTarget(dev, 0, bb);
        {
            D3DVIEWPORT9 v = {0, 0, (DWORD)ov_bbW, (DWORD)ov_bbH, 0.0f, 1.0f};
            IDirect3DDevice9_SetViewport(dev, &v);
        }
        /* 変える描画の設定は、元の値が読める時だけ変えて、後で必ず戻す(色の変換 sRGB には触らない) */
        static const D3DRENDERSTATETYPE rsK[4] = {D3DRS_ZENABLE, D3DRS_STENCILENABLE, D3DRS_SCISSORTESTENABLE, D3DRS_COLORWRITEENABLE};
        static const DWORD rsV[4] = {FALSE, FALSE, FALSE, 0xF};
        DWORD rsOld[4];
        int rsOk[4], q;
        for (q = 0; q < 4; q++) {
            rsOk[q] = SUCCEEDED(IDirect3DDevice9_GetRenderState(dev, rsK[q], &rsOld[q]));
            if (rsOk[q] && rsOld[q] != rsV[q]) IDirect3DDevice9_SetRenderState(dev, rsK[q], rsV[q]); else rsOk[q] = 0;
        }
        if (toastOn) { ID3DXFont *f0 = ov_fnt; int p0 = ov_fontPx; if (ov_fntN) { ov_fnt = ov_fntN; ov_fontPx = ov_fntNPx; }
            draw_text_center(ov_toast, (int)(640 * sc), (int)(ov_noticeY * sc), D3DCOLOR_ARGB(255, 140, 255, 160));
            ov_fnt = f0; ov_fontPx = p0; }
        if (warnOn) { int wi; ID3DXFont *f0 = ov_fnt; int p0 = ov_fontPx; if (ov_fntN) { ov_fnt = ov_fntN; ov_fontPx = ov_fntNPx; }
            for (wi = 0; wi < ov_warnN; wi++) draw_text_center(ov_warn[wi], (int)(640 * sc), (int)((ov_noticeY + 40 + wi * (ov_noticeFont + 8)) * sc), D3DCOLOR_ARGB(255, 255, 220, 90));
            ov_fnt = f0; ov_fontPx = p0; }   /* (476) */
        if (posOn) draw_text_center(ov_posLine, (int)(640 * sc), (int)((ov_noticeY + ov_noticeFont + 10) * sc), D3DCOLOR_ARGB(255, 255, 230, 140));   /* (321) */
        if (nb > 0) {   /* (122) 強化の残り時間(下の真ん中に 1 行で) */
            WCHAR line[256], part[40];
            int q2;
            line[0] = 0;
            for (q2 = 0; q2 < nb; q2++) {
                static const WCHAR *nmJ[BUFF_NCAT] = {L"\x653B\x6483", L"\x9632\x5FA1", L"\x901F\x3055", L"\x653B\x6483\x901F\x5EA6", L"\x56DE\x5FA9",
                    L"\x7121\x6575", L"\x7F85\x5239", L"\x4FEE\x7F85", L"\x4E0D\x52D5", L"\x6355\x7E1B"};   /* 攻撃 防御 速さ 攻撃速度 回復 無敵 羅刹 修羅 不動 捕縛 */
                static const WCHAR *nmE[BUFF_NCAT] = {L"ATK", L"DEF", L"SPD", L"ATK SPD", L"REGEN", L"INVINCIBLE", L"RAKSHASA", L"ASURA", L"ARMOR", L"BIND"};
                static const WCHAR *nmC[BUFF_NCAT] = {L"\x653B\x51FB", L"\x9632\x5FA1", L"\x901F\x5EA6", L"\x653B\x901F", L"\x56DE\x590D",
                    L"\x65E0\x654C", L"\x7F57\x5239", L"\x4FEE\x7F57", L"\x9738\x4F53", L"\x6355\x7F1A"};   /* 攻击 防御 速度 攻速 回复 无敌 罗刹 修罗 霸体 捕缚 */
                const WCHAR *nm = NULL;
                int secI = (int)(bs[q2] + 0.999f);
                if (bt[q2] >= 0 && bt[q2] < BUFF_NCAT) nm = mod_lang() == 1 ? nmE[bt[q2]] : mod_lang() == 2 ? nmC[bt[q2]] : nmJ[bt[q2]];
                if (nm && bt[q2] <= 2) _snwprintf(part, 40, L"%s%s x%.1f %d", q2 ? L"   " : L"", nm, (double)bmul[q2], secI);
                else if (nm) _snwprintf(part, 40, L"%s%s %d", q2 ? L"   " : L"", nm, secI);
                else _snwprintf(part, 40, L"%s#%d x%.2f %d", q2 ? L"   " : L"", bt[q2] - 100, (double)bmul[q2], secI);
                part[39] = 0;
                wcsncat(line, part, 255 - wcslen(line));
            }
            draw_text_center(line, (int)(ov_buffX * sc), (int)(ov_buffY * sc), D3DCOLOR_ARGB(255, 255, 210, 90));
        }
        if (inf) {   /* (139) 自分の 無双ゲージの本数 と HP の数値(強化の残り時間の左) */
            WCHAR line[96];
            WCHAR lvs[24];
            lvs[0] = 0;
            if (iLv > 0) { _snwprintf(lvs, 24, L"Lv %d   ", iLv); lvs[23] = 0; }   /* (164) Lv 無双 HP の順 */
            if (mod_lang() == 1) _snwprintf(line, 96, L"%sMusou %d/%d   HP %d / %d", lvs, iBars, iMax, (int)(iHp + 0.5f), (int)(iMaxHp + 0.5f));
            else if (mod_lang() == 2) _snwprintf(line, 96, L"%s\x65E0\x53CC %d/%d   HP %d / %d", lvs, iBars, iMax, (int)(iHp + 0.5f), (int)(iMaxHp + 0.5f));   /* 无双 */
            else _snwprintf(line, 96, L"%s\x7121\x53CC %d/%d   HP %d / %d", lvs, iBars, iMax, (int)(iHp + 0.5f), (int)(iMaxHp + 0.5f));        /* 無双 */
            line[95] = 0;
            draw_text_center(line, (int)(ov_infoX * sc), (int)(ov_infoY * sc), D3DCOLOR_ARGB(255, 255, 210, 90));
        }
        if (ov_visible && (tLv > 0 || ov_tgHpOn || ov_tgOwn)) {   /* (164) ターゲットの Lv(左上の敵の武将のゲージの下)、(228) HP の数 */
            WCHAR line[64];
            float th = 0, tm = 0;
            line[0] = 0;
            if (ov_tgHpOn && target_hp(&th, &tm)) {
                if (tLv > 0) _snwprintf(line, 64, L"Lv %d   HP %d / %d", tLv, (int)(th + 0.5f), (int)(tm + 0.5f));
                else _snwprintf(line, 64, L"HP %d / %d", (int)(th + 0.5f), (int)(tm + 0.5f));
            } else if (tLv > 0) _snwprintf(line, 64, L"Lv %d", tLv);
            line[63] = 0;
            if (ov_tgOwn) {   /* (486) */
                DWORD own; int tid, mor; WCHAR o2[64];
                if (target_owner(&own, &tid, &mor)) {
                    if (mor >= 0 && mor <= 4) _snwprintf(o2, 64, L"%ls%lsOwner %lu  T%d  %ls %d", line, line[0] ? L"   " : L"", own, tid, mod_lang() == 1 ? L"Morale" : mod_lang() == 2 ? L"\x6218\x610F" : L"\x6226\x610F", mor);
                    else _snwprintf(o2, 64, L"%ls%lsOwner %lu  T%d", line, line[0] ? L"   " : L"", own, tid);
                    o2[63] = 0; memcpy(line, o2, sizeof(line));
                }
            }
            if (line[0]) draw_text(line, (int)(ov_tgLvX * sc), (int)(ov_tgLvY * sc), D3DCOLOR_ARGB(255, 255, 210, 90));
        }
        if (showHp) {
            int x = (int)(ov_x * sc), y = (int)(ov_y * sc), step = px + (int)(ov_gap * sc);
            if (abOn) draw_text(L"AutoBattle", x, y - step - (int)(ov_gap * sc * 2), D3DCOLOR_ARGB(255, 120, 200, 255));   /* (75) オートの間は一番上の行の上に */
            if (ov_showCamp) {   /* (82) 一番上に 自分の本陣の耐久力(水色、短く) */
                int dur = 0, own = 0;
                if (mc_ownCamp(&dur, &own)) {
                    WCHAR line[64];
                    if (mod_lang() == 1) _snwprintf(line, 64, L"Base %d", dur);
                    else if (mod_lang() == 2) _snwprintf(line, 64, L"\x672C\x9635 %d", dur);   /* 本阵 */
                    else _snwprintf(line, 64, L"\x672C\x9663 %d", dur);                       /* 本陣 */
                    line[63] = 0;
                    draw_text(line, x, y, D3DCOLOR_ARGB(255, 120, 200, 255));
                    y += step + (int)(ov_gap * sc * 2);
                }
            }
            for (i = 0; i < n; i++) {
                WCHAR name[64], line[64];
                float r = rows[i].ratio;
                D3DCOLOR col = r > 0.5f ? D3DCOLOR_ARGB(255, 120, 255, 120) : r > 0.25f ? D3DCOLOR_ARGB(255, 255, 230, 80) :
                               r > 0.0f ? D3DCOLOR_ARGB(255, 255, 90, 80) : D3DCOLOR_ARGB(255, 160, 160, 160);
                get_name(&rows[i], name, 64);
                if (ov_allyOwn) { WCHAR n2[64]; _snwprintf(n2, 64, L"%ls  (%lu)", name, rows[i].owner); n2[63] = 0; memcpy(name, n2, sizeof(n2)); }   /* (486) */
                draw_text(name, x, y, D3DCOLOR_ARGB(255, 255, 255, 255));
                y += step;
                /* ShowMax=0: 「HP 58%」だけ / ShowMax=1: 数値が分かれば「HP 58%  90 / 156」 */
                if (ov_showMax && rows[i].maxHp > 0.0f)
                    _snwprintf(line, 64, L"HP %d%%  %d / %d", (int)(r * 100.0f + 0.5f), (int)(rows[i].hp + 0.5f), (int)(rows[i].maxHp + 0.5f));
                else _snwprintf(line, 64, L"HP %d%%", (int)(r * 100.0f + 0.5f));
                line[63] = 0;
                draw_text(line, x, y, col);
                y += step + (int)(ov_gap * sc * 2);
            }
        }
        if (oldRt) { if (bb && bb != oldRt) IDirect3DDevice9_SetRenderTarget(dev, 0, oldRt); IDirect3DSurface9_Release(oldRt); }
        if (bb) IDirect3DSurface9_Release(bb);
        IDirect3DDevice9_SetViewport(dev, &vp);
        for (q = 0; q < 4; q++) if (rsOk[q]) IDirect3DDevice9_SetRenderState(dev, rsK[q], rsOld[q]);
        if (sb) { IDirect3DStateBlock9_Apply(sb); IDirect3DStateBlock9_Release(sb); }
        else ov_restore(dev, &sv);
        if (began) IDirect3DDevice9_EndScene(dev);
    }
    ov_drawCount++;
}

/* ---------------------------------------------------------------- */
static HRESULT WINAPI my_Present(IDirect3DDevice9 *dev, const RECT *a, const RECT *b, HWND w, const RGNDATA *d)
{
    HRESULT hr;
    VtOrig *o = vt_find(ov_devVt, ov_nDevVt, *(void ***)dev);
    ov_presentCount++;
    ov_lastPresentTick = GetTickCount();
    /* 包む側の装置の Present が中の装置の Present を呼ぶ場合(装置が2つ)、外側の1回だけで描く */
    if (ov_depth > 0) {
        ov_nested++;
        /* 入れ子(他の道具が私の関数を元の関数として呼んだ時など)は本当の元の関数へ */
        return o ? ((PFN_Present)o->fn[1])(dev, a, b, w, d) : D3DERR_INVALIDCALL;
    }
    if (ov_enable) render(dev);
    if (ov_dpFrames > 0) {   /* (382) */
        if (!ov_dpF) { ov_dpF = fopen(ov_dpPath, "ab"); if (ov_dpF) fprintf(ov_dpF, "\r\n== (384) 調べ %ld 回目\r\n", ov_dpN);
            if (ov_dpF) {   /* (384) 今 Present に来た装置と、覚えている関数の表の様子 */
                void **cv = *(void ***)dev; char m1[MAX_PATH], m2[MAX_PATH]; int i, j;
                fprintf(ov_dpF, "装置 %p 関数の表 %p (%s) 覚えている表の中か: %s\r\n", (void *)dev, (void *)cv, dp_mod(cv, m1, MAX_PATH), o ? "はい" : "いいえ");
                for (i = 0; i < ov_nDevVt; i++) {
                    VtOrig *q = &ov_devVt[i];
                    fprintf(ov_dpF, "表 %d: %p 使わなくなった=%d", i, (void *)q->vt, q->dead);
                    if (!q->dead) for (j = 0; j < 5; j++) { static const int kk[5] = { 65, 81, 82, 83, 84 }; fprintf(ov_dpF, " [%d]%p(%s)", kk[j], q->vt[kk[j]], dp_mod(q->vt[kk[j]], m2, MAX_PATH)); }
                    fprintf(ov_dpF, " 元[17]%p(%s)\r\n", q->fn[1], dp_mod(q->fn[1], m2, MAX_PATH));
                }
                if (o) { int n = dp_patchDraw(o); fprintf(ov_dpF, "この表の描画の関数を %d 個 付け直しました\r\n", n); }
                else if (ov_nDevVt < 8) {   /* 知らない表: 覚えて描画だけ差し替える(Present は元のまま) */
                    VtOrig *q = &ov_devVt[ov_nDevVt]; memset(q, 0, sizeof(*q)); q->vt = cv; q->fn[0] = cv[16]; q->fn[1] = cv[17]; q->fn[2] = cv[42]; q->fn[3] = cv[69]; ov_nDevVt++;
                    fprintf(ov_dpF, "知らない表なので描画の関数を %d 個 差し替えました\r\n", dp_patchDraw(q));
                }
            } ov_dpBrief = 0; ov_dpCnt[0] = ov_dpCnt[1] = ov_dpCnt[2] = ov_dpCnt[3] = 0; }
        else { fprintf(ov_dpF, "-- 画面の区切り(残り %ld) 描画の数: 入れ物 %ld 番号付き %ld 直接 %ld 番号付き直接 %ld\r\n", ov_dpFrames - 1, ov_dpCnt[0], ov_dpCnt[1], ov_dpCnt[2], ov_dpCnt[3]); ov_dpBrief = 0; ov_dpCnt[0] = ov_dpCnt[1] = ov_dpCnt[2] = ov_dpCnt[3] = 0; if (--ov_dpFrames == 0) { fclose(ov_dpF); ov_dpF = NULL; ov_log("[描画の調べ] (384) %ld 回目を DW8E_DrawProbe.txt に書きました", ov_dpN); } }
    }
    ov_depth++;
    hr = o ? ((PFN_Present)(o->chainPresent ? o->chainPresent : o->fn[1]))(dev, a, b, w, d) : D3DERR_INVALIDCALL;
    ov_depth--;
    return hr;
}

static HRESULT WINAPI my_EndScene(IDirect3DDevice9 *dev)
{
    VtOrig *o = vt_find(ov_devVt, ov_nDevVt, *(void ***)dev);
    ov_endSceneCount++;
    /* Present がこちらを通らなくなって 1 秒たったら、文字の部品を手放す(残すと全画面の切り替えの Reset が失敗する) */
    if (ov_fnt && ov_lastPresentTick && GetTickCount() - ov_lastPresentTick > 1000) { ID3DXFont_Release(ov_fnt); ov_fnt = NULL; OV_FREE_N(); ov_fontFreed++; }
    return o ? ((PFN_EndScene)o->fn[2])(dev) : D3DERR_INVALIDCALL;
}

static HRESULT WINAPI my_ScPresent(IDirect3DSwapChain9 *sc, const RECT *a, const RECT *b, HWND w, const RGNDATA *d, DWORD fl)
{
    HRESULT hr;
    VtOrig *o = vt_find(ov_scVt, ov_nScVt, *(void ***)sc);
    ov_scPresentCount++;
    if (ov_depth == 0 && ov_enable) {
        IDirect3DDevice9 *dev = NULL;
        if (SUCCEEDED(IDirect3DSwapChain9_GetDevice(sc, &dev)) && dev) {
            render(dev);
            IDirect3DDevice9_Release(dev);
        }
    }
    ov_depth++;
    hr = o ? ((PFN_ScPresent)o->fn[0])(sc, a, b, w, d, fl) : D3DERR_INVALIDCALL;
    ov_depth--;
    return hr;
}

static void pp_adjust(D3DPRESENT_PARAMETERS *pp, const char *what);
static HRESULT WINAPI my_Reset(IDirect3DDevice9 *dev, D3DPRESENT_PARAMETERS *pp)
{
    HRESULT hr;
    ov_resetCount++;
    pp_adjust(pp, "装置を作り直す");
    /* 画面の切り替え(窓 ⇔ 全画面)の前に、文字の部品を必ず手放す(どの装置の Reset でも)。残っていると Reset が失敗して落ちる */
    if (ov_fnt) { ID3DXFont_Release(ov_fnt); ov_fnt = NULL; OV_FREE_N(); ov_fontFreed++; }
    {
        VtOrig *o = vt_find(ov_devVt, ov_nDevVt, *(void ***)dev);
        hr = o ? ((PFN_Reset)(o->chainReset ? o->chainReset : o->fn[0]))(dev, pp) : D3DERR_INVALIDCALL;
    }
    if (SUCCEEDED(hr) && pp && pp->BackBufferWidth && pp->BackBufferHeight) { ov_ppW = (int)pp->BackBufferWidth; ov_ppH = (int)pp->BackBufferHeight; }
    ov_bbH = 0;
    return hr;
}

/* (156) 異方性フィルタの強制: 絵(テクスチャ)の縮小の絞り方が「直線」なら「異方性」に変え、最大の度合いを [Display] Anisotropy に */
static HRESULT WINAPI my_SetSamplerState(IDirect3DDevice9 *dev, DWORD smp, D3DSAMPLERSTATETYPE ty, DWORD v)
{
    VtOrig *o = vt_find(ov_devVt, ov_nDevVt, *(void ***)dev);
    PFN_SetSamplerState fn = o ? (PFN_SetSamplerState)o->fn[3] : NULL;
    if (!fn) return D3DERR_INVALIDCALL;
    if (ov_aniso && smp < 16) {
        if (ty == D3DSAMP_MINFILTER && (v == D3DTEXF_LINEAR || v == D3DTEXF_ANISOTROPIC)) {
            HRESULT hr = fn(dev, smp, D3DSAMP_MINFILTER, D3DTEXF_ANISOTROPIC);
            fn(dev, smp, D3DSAMP_MAXANISOTROPY, (DWORD)ov_aniso);
            ov_anisoCnt++;
            return hr;
        }
        if (ty == D3DSAMP_MAXANISOTROPY) { if ((LONG)v > ov_anisoMax) ov_anisoMax = (LONG)v; v = (DWORD)ov_aniso; }
    }
    return fn(dev, smp, ty, v);
}
long overlay_aniso_count(void) { return ov_anisoCnt; }
long overlay_aniso_gamemax(void) { return ov_anisoMax; }

/* (162) 被写界深度を消す: 合成(DOFMerge)の間に描く時、縮めた絵(ぼかし)が付いた段を、同じ形式の画面と同じ大きさの絵(くっきりした絵)に差し替える */
typedef HRESULT (WINAPI *PFN_SetTexture)(IDirect3DDevice9 *, DWORD, IDirect3DBaseTexture9 *);
typedef HRESULT (WINAPI *PFN_DrawPrimitive)(IDirect3DDevice9 *, D3DPRIMITIVETYPE, UINT, UINT);
typedef HRESULT (WINAPI *PFN_DrawIndexedPrimitive)(IDirect3DDevice9 *, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT);
typedef HRESULT (WINAPI *PFN_DrawPrimitiveUP)(IDirect3DDevice9 *, D3DPRIMITIVETYPE, UINT, const void *, UINT);
static HRESULT WINAPI my_SetTexture(IDirect3DDevice9 *dev, DWORD st, IDirect3DBaseTexture9 *t)
{
    VtOrig *o = vt_find(ov_devVt, ov_nDevVt, *(void ***)dev);
    if (st < 16) ov_tex[st] = t;
    return o ? ((PFN_SetTexture)o->fn[4])(dev, st, t) : D3DERR_INVALIDCALL;
}
static int tex_desc(IDirect3DBaseTexture9 *t, D3DSURFACE_DESC *d)
{
    if (!t || IDirect3DBaseTexture9_GetType(t) != D3DRTYPE_TEXTURE) return 0;
    return SUCCEEDED(IDirect3DTexture9_GetLevelDesc((IDirect3DTexture9 *)t, 0, d));
}
/* 差し替えたら 1(元に戻す段を *lo に) */
static int dof_swap(IDirect3DDevice9 *dev, VtOrig *o, int *lo)
{
    D3DSURFACE_DESC d[8];
    int ok[8], i, j, maxW = 0;
    if (!dofInMerge || !dofSkip || !o) return 0;
    ov_dofDraw++;
    for (i = 0; i < 8; i++) { ok[i] = tex_desc(ov_tex[i], &d[i]); if (ok[i] && (int)d[i].Width > maxW) maxW = (int)d[i].Width; }
    for (i = 0; i < 8; i++) {
        if (!ok[i] || (int)d[i].Width * 3 > maxW * 2) continue;   /* 縮めた絵(一番大きい絵の 2/3 以下) */
        for (j = 0; j < 8; j++) {
            if (!ok[j] || (int)d[j].Width != maxW || d[j].Format != d[i].Format) continue;
            ((PFN_SetTexture)o->fn[4])(dev, (DWORD)i, ov_tex[j]);
            *lo = i; ov_dofSwap++;
            return 1;
        }
    }
    return 0;
}
/* (382) 描画の調べ: overlay_drawProbeArm() の後 2 回の Present の間、右上(画面の 55 % より右・45 % より上)に掛かる描画を DW8E_DrawProbe.txt に */
typedef HRESULT (WINAPI *PFN_DrawIndexedPrimitiveUP)(IDirect3DDevice9 *, D3DPRIMITIVETYPE, UINT, UINT, UINT, const void *, D3DFORMAT, const void *, UINT);
void overlay_drawProbeArm(void) { if (ov_drawProbe && !ov_dpFrames) { ov_dpFrames = 3; InterlockedIncrement(&ov_dpN); } }
static UINT dp_vcount(D3DPRIMITIVETYPE t, UINT c) { return t == D3DPT_TRIANGLELIST ? c * 3 : t == D3DPT_TRIANGLESTRIP || t == D3DPT_TRIANGLEFAN ? c + 2 : t == D3DPT_LINELIST ? c * 2 : c + 1; }
static void dp_log(IDirect3DDevice9 *dev, const char *kind, D3DPRIMITIVETYPE t, UINT c, const BYTE *v, UINT nv, UINT st)
{
    D3DVIEWPORT9 vp; DWORD fvf = 0; float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f; UINT i; D3DSURFACE_DESC td; int hasT;
    if (!ov_dpF || !v || st < 16 || nv == 0 || nv > 20000) return;
    IDirect3DDevice9_GetViewport(dev, &vp); IDirect3DDevice9_GetFVF(dev, &fvf);
    for (i = 0; i < nv; i++) { const float *f = (const float *)(v + i * st); if (f[0] < x0) x0 = f[0]; if (f[0] > x1) x1 = f[0]; if (f[1] < y0) y0 = f[1]; if (f[1] > y1) y1 = f[1]; }
    hasT = tex_desc(ov_tex[0], &td);
    if (ov_dpBrief < 1500) {   /* (383) 絞らない短い記録: 全ての描画の形を残す(1 画面 1500 行まで) */
        IDirect3DVertexShader9 *vs = NULL; IDirect3DDevice9_GetVertexShader(dev, &vs); if (vs) IDirect3DVertexShader9_Release(vs);
        ov_dpBrief++;
        fprintf(ov_dpF, "  ・%s %d 数%u 頂%u 幅%u FVF%lX VS%p 絵%ux%u 範囲 %.1f,%.1f - %.1f,%.1f\r\n", kind, (int)t, c, nv, st, fvf, (void *)vs,
                hasT ? td.Width : 0, hasT ? td.Height : 0, x0, y0, x1, y1);
    }
    if (x1 < vp.Width * 0.55f || y0 > vp.Height * 0.45f || x0 < 0 || y0 < 0 || x1 > vp.Width + 8 || y1 > vp.Height + 8) return;
    fprintf(ov_dpF, "%s\t種類 %d\t数 %u\t頂点 %u\t幅 %u\tFVF %lX\t範囲 %.1f,%.1f - %.1f,%.1f\t絵 %p %ux%u\t色 %08lX",
            kind, (int)t, c, nv, st, fvf, x0, y0, x1, y1, (void *)ov_tex[0], hasT ? td.Width : 0, hasT ? td.Height : 0, st >= 20 ? *(const DWORD *)(v + 16) : 0);
    if (nv <= 8) { fprintf(ov_dpF, "\t頂点:"); for (i = 0; i < nv; i++) { const float *f = (const float *)(v + i * st); fprintf(ov_dpF, " (%.1f,%.1f)", f[0], f[1]); } }
    fprintf(ov_dpF, "\r\n");
}
static HRESULT WINAPI my_DrawIndexedPrimitiveUP(IDirect3DDevice9 *dev, D3DPRIMITIVETYPE t, UINT mi, UINT nv, UINT pc, const void *ix, D3DFORMAT fmt, const void *v, UINT st)
{
    VtOrig *o = vt_find(ov_devVt, ov_nDevVt, *(void ***)dev);
    if (ov_dpFrames > 0) ov_dpCnt[3]++;
    if (ov_dpFrames > 0) dp_log(dev, "IUP", t, pc, (const BYTE *)v + mi * st, nv, st);
    return o ? ((PFN_DrawIndexedPrimitiveUP)o->fn[8])(dev, t, mi, nv, pc, ix, fmt, v, st) : D3DERR_INVALIDCALL;
}
static HRESULT WINAPI my_DrawPrimitive(IDirect3DDevice9 *dev, D3DPRIMITIVETYPE t, UINT a, UINT b)
{
    VtOrig *o = vt_find(ov_devVt, ov_nDevVt, *(void ***)dev);
    if (ov_dpFrames > 0 && ov_dpF) {   /* (382) 頂点の入れ物の描画: 入れ物を読んで同じく記録 */
        IDirect3DVertexBuffer9 *vb = NULL; UINT off = 0, st = 0;
        ov_dpCnt[0]++;
        if (SUCCEEDED(IDirect3DDevice9_GetStreamSource(dev, 0, &vb, &off, &st)) && vb) {
            void *p = NULL; UINT nv = dp_vcount(t, b);
            if (st >= 16 && SUCCEEDED(IDirect3DVertexBuffer9_Lock(vb, off + a * st, nv * st, &p, D3DLOCK_READONLY)) && p) { dp_log(dev, "VB", t, b, (const BYTE *)p, nv, st); IDirect3DVertexBuffer9_Unlock(vb); }
            IDirect3DVertexBuffer9_Release(vb);
        }
    }
    int lo = -1, sw = dof_swap(dev, o, &lo);
    HRESULT hr = o ? ((PFN_DrawPrimitive)o->fn[5])(dev, t, a, b) : D3DERR_INVALIDCALL;
    if (sw) ((PFN_SetTexture)o->fn[4])(dev, (DWORD)lo, ov_tex[lo]);
    return hr;
}
/* (385) 敵の大規模秘計の発動までの数字: 画面に直接置く頂点(幅 28・FVF 144)で、絵が 256×128、
   場所が 1280×720 で 横 1060〜1200・縦 30〜90 に収まる物(ずらす前の位置。味方の数字は横 980 ほどなので入らない)を、設定の量だけずらす */
static void ls_move(IDirect3DDevice9 *dev, INT bv, UINT mi, UINT nv)
{
    IDirect3DVertexBuffer9 *vb = NULL; UINT off = 0, st = 0; D3DSURFACE_DESC td; DWORD fvf = 0;
    if (!tex_desc(ov_tex[0], &td) || td.Width != 256 || td.Height != 128) return;
    if (FAILED(IDirect3DDevice9_GetFVF(dev, &fvf)) || fvf != (D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1)) return;
    if (FAILED(IDirect3DDevice9_GetStreamSource(dev, 0, &vb, &off, &st)) || !vb) return;
    if (st == 28) {
        D3DVIEWPORT9 vp; D3DVERTEXBUFFER_DESC bd; BYTE *p = NULL; UINT i;
        IDirect3DDevice9_GetViewport(dev, &vp);
        if (vp.Width && vp.Height && SUCCEEDED(IDirect3DVertexBuffer9_GetDesc(vb, &bd))) {
            float sx = vp.Width / 1280.0f, sy = vp.Height / 720.0f, x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
            DWORD lf = (bd.Usage & D3DUSAGE_DYNAMIC) ? D3DLOCK_NOOVERWRITE : 0;
            if (SUCCEEDED(IDirect3DVertexBuffer9_Lock(vb, off + (UINT)(bv + (INT)mi) * st, nv * st, (void **)&p, lf)) && p) {
                for (i = 0; i < nv; i++) { const float *f = (const float *)(p + i * st); if (f[0] < x0) x0 = f[0]; if (f[0] > x1) x1 = f[0]; if (f[1] < y0) y0 = f[1]; if (f[1] > y1) y1 = f[1]; }
                if (x0 >= 1060 * sx && x1 <= 1200 * sx && y0 >= 30 * sy && y1 <= 90 * sy) {
                    for (i = 0; i < nv; i++) { float *f = (float *)(p + i * st); f[0] += ov_lsDx * sx; f[1] += ov_lsDy * sy; }
                    if (InterlockedIncrement(&ov_lsMoved) == 1) ov_log("[敵の秘計の数字] (385) 数字を見つけてずらしました(元 %.0f,%.0f - %.0f,%.0f)", x0, y0, x1, y1);
                }
                else if (!(nv & 3) && y0 >= 30 * sy && y1 <= 90 * sy) {   /* (410) 味方の数字と同じ描画で来た時(両軍が使った時): 1 字 = 頂点 4 個ずつ見て 敵の場所の字だけずらす */
                    UINT q, moved = 0;
                    for (q = 0; q < nv; q += 4) {
                        float qx0 = 1e9f, qx1 = -1e9f; UINT k;
                        for (k = 0; k < 4; k++) { const float *f = (const float *)(p + (q + k) * st); if (f[0] < qx0) qx0 = f[0]; if (f[0] > qx1) qx1 = f[0]; }
                        if (qx0 >= 1060 * sx && qx1 <= 1200 * sx) { for (k = 0; k < 4; k++) { float *f = (float *)(p + (q + k) * st); f[0] += ov_lsDx * sx; f[1] += ov_lsDy * sy; } moved++; }
                    }
                    if (moved && InterlockedIncrement(&ov_lsMoved2) == 1) ov_log("[敵の秘計の数字] (410) 味方の数字と一緒の描画から 敵の %u 字をずらしました(全体 %.0f,%.0f - %.0f,%.0f、頂点 %u)", moved, x0, y0, x1, y1, nv);
                }
                IDirect3DVertexBuffer9_Unlock(vb);
            }
        }
    }
    IDirect3DVertexBuffer9_Release(vb);
}
static HRESULT WINAPI my_DrawIndexedPrimitive(IDirect3DDevice9 *dev, D3DPRIMITIVETYPE t, INT bv, UINT mi, UINT nv, UINT si, UINT pc)
{
    VtOrig *o = vt_find(ov_devVt, ov_nDevVt, *(void ***)dev);
    if (ov_dpFrames > 0 && ov_dpF) {   /* (383) 番号付きの入れ物の描画(絵を並べる描き方はほぼこれ) */
        IDirect3DVertexBuffer9 *vb = NULL; UINT off = 0, st = 0;
        ov_dpCnt[1]++;
        if (SUCCEEDED(IDirect3DDevice9_GetStreamSource(dev, 0, &vb, &off, &st)) && vb) {
            void *p = NULL;
            if (st >= 16 && nv && nv <= 20000 && SUCCEEDED(IDirect3DVertexBuffer9_Lock(vb, off + (UINT)(bv + (INT)mi) * st, nv * st, &p, D3DLOCK_READONLY)) && p) { dp_log(dev, "IVB", t, pc, (const BYTE *)p, nv, st); IDirect3DVertexBuffer9_Unlock(vb); }
            else if (ov_dpBrief < 1500) { ov_dpBrief++; fprintf(ov_dpF, "  ・IVB 読めず 数%u 頂%u 幅%u\r\n", pc, nv, st); }
            IDirect3DVertexBuffer9_Release(vb);
        }
    }
    if (ov_lsMove && t == D3DPT_TRIANGLELIST && pc >= 2 && pc <= 16 && nv >= 4 && nv <= 40 && ov_tex[0]) ls_move(dev, bv, mi, nv);   /* (385) */
    int lo = -1, sw = dof_swap(dev, o, &lo);
    HRESULT hr = o ? ((PFN_DrawIndexedPrimitive)o->fn[6])(dev, t, bv, mi, nv, si, pc) : D3DERR_INVALIDCALL;
    if (sw) ((PFN_SetTexture)o->fn[4])(dev, (DWORD)lo, ov_tex[lo]);
    return hr;
}
static HRESULT WINAPI my_DrawPrimitiveUP(IDirect3DDevice9 *dev, D3DPRIMITIVETYPE t, UINT c, const void *v, UINT st)
{
    VtOrig *o = vt_find(ov_devVt, ov_nDevVt, *(void ***)dev);
    if (ov_dpFrames > 0) ov_dpCnt[2]++;
    if (ov_dpFrames > 0) dp_log(dev, "UP", t, c, (const BYTE *)v, dp_vcount(t, c), st);
    int lo = -1, sw = dof_swap(dev, o, &lo);
    HRESULT hr = o ? ((PFN_DrawPrimitiveUP)o->fn[7])(dev, t, c, v, st) : D3DERR_INVALIDCALL;
    if (sw) ((PFN_SetTexture)o->fn[4])(dev, (DWORD)lo, ov_tex[lo]);
    return hr;
}
long overlay_dof_swap(void) { return ov_dofSwap; }
long overlay_dof_draw(void) { return ov_dofDraw; }

/* (154) 描画の装置を作る・作り直す時の大きさ(記録と、[Display] の大きさに置き換え) */
static void pp_adjust(D3DPRESENT_PARAMETERS *pp, const char *what)
{
    if (!pp) return;
    ov_log("[解像度] %s: ゲームの指定 %u x %u(%s、%u Hz)", what, pp->BackBufferWidth, pp->BackBufferHeight, pp->Windowed ? "窓" : "全画面", pp->FullScreen_RefreshRateInHz);
    if (ov_resW && !pp->Windowed) {   /* 全画面: モニターが対応しない大きさだと落ちるので、その時は窓にする */
        DEVMODEA dm; DWORD m; int ok = 0;
        memset(&dm, 0, sizeof(dm)); dm.dmSize = sizeof(dm);
        for (m = 0; EnumDisplaySettingsA(NULL, m, &dm); m++) if (dm.dmPelsWidth == pp->BackBufferWidth && dm.dmPelsHeight == pp->BackBufferHeight) { ok = 1; break; }
        if (ok) return;
        pp->Windowed = TRUE; pp->FullScreen_RefreshRateInHz = 0;
        ov_log("[解像度] %s: モニターが %u x %u の全画面に対応していないので、窓にしました", what, pp->BackBufferWidth, pp->BackBufferHeight);
    }
    if (ov_resW && (pp->BackBufferWidth != (UINT)ov_resW || pp->BackBufferHeight != (UINT)ov_resH)) {
        pp->BackBufferWidth = (UINT)ov_resW; pp->BackBufferHeight = (UINT)ov_resH;
        ov_log("[解像度] %s: %d x %d に置き換えました", what, ov_resW, ov_resH);
    }
}

static HRESULT WINAPI my_CreateDevice(IDirect3D9 *d3d, UINT ad, D3DDEVTYPE t, HWND w, DWORD fl, D3DPRESENT_PARAMETERS *pp, IDirect3DDevice9 **out)
{
    VtOrig *oc = vt_find(ov_d3dVt, ov_nD3dVt, *(void ***)d3d);
    HRESULT hr;
    pp_adjust(pp, "装置を作る");
    hr = oc ? ((PFN_CreateDevice)oc->fn[0])(d3d, ad, t, w, fl, pp, out) : D3DERR_INVALIDCALL;
    if (SUCCEEDED(hr) && out && *out) {
        void **vt = *(void ***)*out;
        if (vt[17] != (void *)my_Present && ov_nDevVt < 8) {
            VtOrig *o = &ov_devVt[ov_nDevVt];
            o->vt = vt; o->fn[0] = vt[16]; o->fn[1] = vt[17]; o->fn[2] = vt[42]; o->fn[3] = vt[69];
            ov_nDevVt++;
            if (ov_aniso) { patch_ptr(&vt[69], (void *)my_SetSamplerState); ov_log("[異方性フィルタ] %d 倍にする所に割り込みました。", ov_aniso); }
            o->fn[4] = vt[65]; o->fn[5] = vt[81]; o->fn[6] = vt[82]; o->fn[7] = vt[83];
            o->fn[8] = vt[84];
            if (ov_drawProbe) {   /* (382) 2D の描画の調べ */
                patch_ptr(&vt[65], (void *)my_SetTexture);
                patch_ptr(&vt[83], (void *)my_DrawPrimitiveUP);
                patch_ptr(&vt[84], (void *)my_DrawIndexedPrimitiveUP);
                patch_ptr(&vt[81], (void *)my_DrawPrimitive);
                patch_ptr(&vt[82], (void *)my_DrawIndexedPrimitive);
                ov_log("[描画の調べ] (384) 描画に割り込みました(番号付きも)。");
            }
            else if (ov_lsMove) { dp_patchLs(o); ov_log("[敵の秘計の数字] (385) 描画に割り込みました。"); }
            if (0 && ov_dofHook) {
                patch_ptr(&vt[65], (void *)my_SetTexture);
                patch_ptr(&vt[81], (void *)my_DrawPrimitive);
                patch_ptr(&vt[82], (void *)my_DrawIndexedPrimitive);
                patch_ptr(&vt[83], (void *)my_DrawPrimitiveUP);
                ov_log("[被写界深度] 絵の差し替えのために描画に割り込みました。");
            }
            patch_ptr(&vt[16], (void *)my_Reset);
            patch_ptr(&vt[17], (void *)my_Present);
            patch_ptr(&vt[42], (void *)my_EndScene);
            InterlockedIncrement(&ov_devPatched);
            ov_log("[味方のHP] 描画の装置を作った所に割り込みました(%ld 回目)。", ov_devPatched);
        }
        {   /* 交換の鎖(スワップチェーン)の Present も包む(ゲームがこちらで画面を出す場合のため) */
            IDirect3DSwapChain9 *sc = NULL;
            if (SUCCEEDED(IDirect3DDevice9_GetSwapChain(*out, 0, &sc)) && sc) {
                void **svt = *(void ***)sc;
                if (svt[3] != (void *)my_ScPresent && ov_nScVt < 8) {
                    VtOrig *so = &ov_scVt[ov_nScVt++];
                    so->vt = svt; so->fn[0] = svt[3];
                    patch_ptr(&svt[3], (void *)my_ScPresent);
                }
                IDirect3DSwapChain9_Release(sc);
            }
        }
        ov_dev = *out; ov_fnt = NULL; ov_fntN = NULL; ov_bbH = 0;
        if (pp && pp->BackBufferWidth && pp->BackBufferHeight) { ov_ppW = (int)pp->BackBufferWidth; ov_ppH = (int)pp->BackBufferHeight; }
    }
    return hr;
}

static IDirect3D9 *WINAPI my_Create9(UINT sdk)
{
    IDirect3D9 *d = o_Create9(sdk);
    if (d) {
        void **vt = *(void ***)d;
        if (vt[16] != (void *)my_CreateDevice && ov_nD3dVt < 8) {
            VtOrig *o = &ov_d3dVt[ov_nD3dVt];
            o->vt = vt; o->fn[0] = vt[16];
            ov_nD3dVt++;
            patch_ptr(&vt[16], (void *)my_CreateDevice);
        }
    }
    return d;
}

/* Launch.exe の取り込みの表から d3d9.dll!Direct3DCreate9 を探して差し替える(DllMain から呼ぶ) */
int overlay_install(const char *ini)
{
    BYTE *b = (BYTE *)GetModuleHandleA(NULL);
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
    IMAGE_DATA_DIRECTORY *dd = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    IMAGE_IMPORT_DESCRIPTOR *imp;
    read_config(ini);
    if ((!ov_enable && !ov_resW && !ov_aniso && !ov_dofHook && !ov_drawProbe && !ov_lsMove) || !dd->VirtualAddress) return 0;
    for (imp = (IMAGE_IMPORT_DESCRIPTOR *)(b + dd->VirtualAddress); imp->Name; imp++) {
        IMAGE_THUNK_DATA *on, *ft;
        if (_stricmp((const char *)(b + imp->Name), "d3d9.dll") != 0) continue;
        on = (IMAGE_THUNK_DATA *)(b + (imp->OriginalFirstThunk ? imp->OriginalFirstThunk : imp->FirstThunk));
        ft = (IMAGE_THUNK_DATA *)(b + imp->FirstThunk);
        for (; on->u1.AddressOfData; on++, ft++) {
            if (IMAGE_SNAP_BY_ORDINAL(on->u1.Ordinal)) continue;
            if (strcmp((const char *)((IMAGE_IMPORT_BY_NAME *)(b + on->u1.AddressOfData))->Name, "Direct3DCreate9") == 0) {
                o_Create9 = (PFN_Create9)ft->u1.Function;
                ov_iatSlot = (void **)&ft->u1.Function;
                patch_ptr(ov_iatSlot, (void *)my_Create9);
                ov_iatPatched = 1;
                return 1;
            }
        }
    }
    return 0;
}

/* Steam の保護などが取り込みの表を書き戻した時のために、装置がまだ無い間は確かめ直す(worker から呼ぶ) */
void overlay_recheck(void)
{
    if (ov_iatSlot && !ov_devPatched && *ov_iatSlot != (void *)my_Create9) {
        o_Create9 = (PFN_Create9)*ov_iatSlot;
        patch_ptr(ov_iatSlot, (void *)my_Create9);
        ov_iatRepatch++;
    }
}

/* 他の道具(画面の上の表示など)が関数の表を書き換えて、こちらが呼ばれなくなっていないかを確かめる(worker から 0.5 秒ごと) */
static int is_code_ptr(void *p)
{
    MEMORY_BASIC_INFORMATION mi;
    if (!p || !VirtualQuery(p, &mi, sizeof(mi)) || mi.State != MEM_COMMIT) return 0;
    return (mi.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0;
}
static int is_readable_mem(void *p, SIZE_T len)
{
    MEMORY_BASIC_INFORMATION mi;
    if (!p || !VirtualQuery(p, &mi, sizeof(mi)) || mi.State != MEM_COMMIT) return 0;
    if (mi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) return 0;
    return (BYTE *)p + len <= (BYTE *)mi.BaseAddress + mi.RegionSize;
}

void overlay_tick(void)
{
    int i;
    for (i = 0; i < ov_nDevVt; i++) {
        VtOrig *o = &ov_devVt[i];
        if (o->dead) continue;
        /* 関数の表が読めない・中身が関数でない(片付けられた装置の表)なら、二度と触らない。
           (関数の表がヒープにある装置もある(包む道具の装置)ので、DLL の中かどうかでは判断しない) */
        if (!is_readable_mem(o->vt, 43 * sizeof(void *)) || !is_code_ptr(o->vt[16]) || !is_code_ptr(o->vt[17])) {
            o->dead = 1;
            ov_log("[味方のHP] 描画の装置の関数の表 %p は使われなくなったので、見張りをやめます。", (void *)o->vt);
            continue;
        }
        if (o->vt[17] != (void *)my_Present) {
            if (++ov_overwritten <= 5) { char mb[MAX_PATH]; ov_log("[味方のHP] 描画の装置の Present が他の物に書き換えられていました(%p %s)。付け直します。", o->vt[17], dp_mod(o->vt[17], mb, MAX_PATH)); }
            o->chainPresent = o->vt[17];
            patch_ptr(&o->vt[17], (void *)my_Present);
        }
        if (!ov_drawProbe && ov_lsMove) dp_patchLs(o);
        if (ov_drawProbe) { static int nre; int n = dp_patchDraw(o); if (n && ++nre <= 10) ov_log("[描画の調べ] (384) 表 %p の描画の関数が書き換えられていたので %d 個 付け直しました", (void *)o->vt, n); }
        if (o->vt[16] != (void *)my_Reset) {
            if (++ov_overwritten <= 5) ov_log("[味方のHP] 描画の装置の Reset が他の物に書き換えられていました(%p)。付け直します。", o->vt[16]);
            o->chainReset = o->vt[16];
            patch_ptr(&o->vt[16], (void *)my_Reset);
        }
    }
}

int overlay_enabled(void) { return ov_enable; }
int overlay_iat_patched(void) { return ov_iatPatched; }
long overlay_dev_patched(void) { return ov_devPatched; }
int overlay_visible(void) { return ov_visible; }
