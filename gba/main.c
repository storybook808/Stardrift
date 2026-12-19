// Stardrift: Rogue Run, the GBA edition of the web game.
// Weapons fire automatically. Collect XP gems, level up, pick 1 of 3 upgrades.
// Scrap buys permanent hangar upgrades; missions unlock ships; the Dreadnought waits at 4:30.
#include "types.h"
#include "gfx.h"
#include "music.h"

// ---------------------------------------------------------------- hardware
#define REG16(a) (*(vu16 *)(a))
#define REG32(a) (*(vu32 *)(a))
#define DISPCNT   REG16(0x04000000)
#define VCOUNT    REG16(0x04000006)
#define BG0CNT    REG16(0x04000008)
#define BG1CNT    REG16(0x0400000A)
#define BG2CNT    REG16(0x0400000C)
#define BG0HOFS   REG16(0x04000010)
#define BG0VOFS   REG16(0x04000012)
#define BG1HOFS   REG16(0x04000014)
#define BG1VOFS   REG16(0x04000016)
#define WIN0H     REG16(0x04000040)
#define WIN0V     REG16(0x04000044)
#define WININ     REG16(0x04000048)
#define WINOUT    REG16(0x0400004A)
#define BLDCNT    REG16(0x04000050)
#define BLDY      REG16(0x04000054)
#define KEYINPUT  REG16(0x04000130)
#define WAITCNT   REG16(0x04000204)
#define SND1SWEEP REG16(0x04000060)
#define SND1CNT   REG16(0x04000062)
#define SND1FREQ  REG16(0x04000064)
#define SND2CNT   REG16(0x04000068)
#define SND2FREQ  REG16(0x0400006C)
#define SND4CNT   REG16(0x04000078)
#define SND4FREQ  REG16(0x0400007C)
#define SNDCNT_L  REG16(0x04000080)
#define SNDCNT_H  REG16(0x04000082)
#define SNDCNT_X  REG16(0x04000084)
#define FIFO_A_ADDR 0x040000A0
#define DMA1SAD   REG32(0x040000BC)
#define DMA1DAD   REG32(0x040000C0)
#define DMA1CNT_H REG16(0x040000C6)
#define TM0CNT_L  REG16(0x04000100)
#define TM0CNT_H  REG16(0x04000102)
#define TM1CNT_L  REG16(0x04000104)
#define TM1CNT_H  REG16(0x04000106)
#define BG_PALRAM  ((vu16 *)0x05000000)
#define OBJ_PALRAM ((vu16 *)0x05000200)
#define CHARBLOCK0 ((vu32 *)0x06000000)
#define OBJ_VRAM   ((vu32 *)0x06010000)
#define SCREENBLK(n) ((vu16 *)(0x06000000 + (n) * 0x800))
#define OAM        ((vu16 *)0x07000000)
#define SRAM       ((volatile u8 *)0x0E000000)

#define KEY_A 0x01
#define KEY_B 0x02
#define KEY_SELECT 0x04
#define KEY_START 0x08
#define KEY_RIGHT 0x10
#define KEY_LEFT 0x20
#define KEY_UP 0x40
#define KEY_DOWN 0x80
#define KEY_R 0x100
#define KEY_L 0x200

#define SB_FAR 30
#define SB_NEAR 31
#define SB_HUD 29
#define VERSION "V43"
#define W 240
#define H 160

// BG text palette banks (see make_gfx.py)
enum { C_YELLOW, C_GREY, C_RED, C_CYAN, C_PINK, C_GOLD, C_WHITE, C_DIM, C_PURPLE, C_ORANGE, C_LIME, C_SLATE };
// OBJ palette banks
enum { PB_MAIN, PB_IRON, PB_WHITE, PB_GOLD, PB_ELITE, PB_SPLIT, PB_SHIELD, PB_HIVE, PB_DREAD, PB_RELIC, PB_CACHE,
       PB_SKIN, PB_ICE, PB_FX, PB_ICON0, PB_ICON1 };

// Tells emulators (including Delta) that this game uses battery-backed SRAM.
__attribute__((used, aligned(4))) static const char save_tag[] = "SRAM_V113";
extern const u8 music_bin[];

void *memset(void *d, int c, unsigned n) { u8 *p = d; while (n--) *p++ = (u8)c; return d; }
void *memcpy(void *d, const void *s, unsigned n) { u8 *p = d; const u8 *q = s; while (n--) *p++ = *q++; return d; }

// Hot loops run as ARM code from IWRAM (copied there at boot with .data): about 3x faster
// than Thumb from ROM. The linker adds the Thumb<->ARM interworking stubs.
#define IWRAM_CODE __attribute__((section(".iwram"), target("arm"), noinline))
#define EWRAM_BSS __attribute__((section(".ewram")))

// ---------------------------------------------------------------- utils
#define F8(x) ((s32)((x) * 256))
#define FP(x) ((x) * 256)
static u32 rng = 0x2545F491;
// xorshift32 with a multiplied output (xorshift*).
static u32 rand32(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng * 0x9E3779BBu; }
static int rnd(int n) { return n <= 0 ? 0 : (int)(((rand32() >> 16) * (u32)n) >> 16); }
static int isin(int a) { return sin_tab[a & 255]; }
static int icos(int a) { return sin_tab[(a + 64) & 255]; }
static int iabs(int v) { return v < 0 ? -v : v; }
static int imin(int a, int b) { return a < b ? a : b; }
static int imax(int a, int b) { return a > b ? a : b; }
static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
// Angle of (x, y) in 256ths of a turn, 0 = right, 64 = down.
static int iatan2(int y, int x) {
    if (!x && !y) return 64;
    int ax = iabs(x), ay = iabs(y), t;
    if (ax >= ay) t = atan_tab[ay * 32 / ax];
    else t = 64 - atan_tab[ax * 32 / ay];
    if (x < 0) t = 128 - t;
    if (y < 0) t = 256 - t;
    return t & 255;
}
static u32 isqrt(u32 v) {
    u32 r = 0, b = 1u << 30;
    while (b > v) b >>= 2;
    while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; }
    return r;
}
// Rough length of (x, y): max + 3/8 min, within about 7%.
static int ilen(int x, int y) { x = iabs(x); y = iabs(y); return x > y ? x + (y * 3 >> 3) : y + (x * 3 >> 3); }
static int popcount(u32 v) { int n = 0; while (v) { n += v & 1; v >>= 1; } return n; }

static u16 keys, keys_prev;
static void poll_keys(void) { keys_prev = keys; keys = ~KEYINPUT & 0x3FF; }
static int held(u16 k) { return keys & k; }
static int pressed(u16 k) { return (keys & k) && !(keys_prev & k); }
static void vsync(void) { while (VCOUNT >= 160); while (VCOUNT < 160); }

// ---------------------------------------------------------------- text
static void put_text_ex(int x, int y, const char *s, int base, int bank) {
    vu16 *map = SCREENBLK(SB_HUD);
    for (; *s && x < 32; s++, x++) if (x >= 0) map[y * 32 + x] = (u16)((base + char_lut[(u8)*s & 127]) | (bank << 12));
}
static void put_text(int x, int y, const char *s) { put_text_ex(x, y, s, T_FONT_BASE, 0); }
static void put_ptext(int x, int y, const char *s, int bank) { put_text_ex(x, y, s, T_FONT_PANEL, bank); }
static void put_big(int x, int y, const char *s, int bank) {   // 2x2-tile letters
    vu16 *map = SCREENBLK(SB_HUD);
    for (; *s; s++, x += 2) {
        int t = T_BIG + big_lut[(u8)*s & 127] * 4;
        map[y * 32 + x] = (u16)(t | bank << 12); map[y * 32 + x + 1] = (u16)((t + 1) | bank << 12);
        map[(y + 1) * 32 + x] = (u16)((t + 2) | bank << 12); map[(y + 1) * 32 + x + 1] = (u16)((t + 3) | bank << 12);
    }
}
static int str_len(const char *s) { int n = 0; while (s[n]) n++; return n; }
static void put_bigc(int y, const char *s, int bank) { put_big((30 - str_len(s) * 2) / 2, y, s, bank); }
static void fmt_num(char *buf, u32 v, int width) {
    buf[width] = 0;
    for (int i = width - 1; i >= 0; i--) { buf[i] = (char)('0' + v % 10); v /= 10; }
}
// Plain decimal, no padding; returns length.
static int fmt_dec(char *buf, u32 v) {
    char t[12]; int n = 0;
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v);
    for (int i = 0; i < n; i++) buf[i] = t[n - 1 - i];
    buf[n] = 0; return n;
}
static void fmt_time(char *buf, u32 secs) {
    fmt_num(buf, secs / 60 > 99 ? 99 : secs / 60, 2); buf[2] = ':'; fmt_num(buf + 3, secs % 60, 2);
}
// 12345 -> "12.3K" past 10000
static void fmt_k(char *b, u32 v) {
    if (v < 10000) { fmt_dec(b, v); return; }
    int n = fmt_dec(b, v / 1000); b[n] = '.'; b[n + 1] = (char)('0' + v / 100 % 10); b[n + 2] = 'K'; b[n + 3] = 0;
}
static void str_cat(char *d, const char *s) { while (*d) d++; while ((*d++ = *s++)); }
static void cat_dec(char *d, u32 v) { while (*d) d++; fmt_dec(d, v); }
static void clear_rows(int y0, int y1) {
    vu16 *map = SCREENBLK(SB_HUD);
    for (int y = y0; y <= y1; y++) for (int x = 0; x < 32; x++) map[y * 32 + x] = 0;
}
static void put_center_ex(int y, const char *s, int bank) { put_text_ex((30 - str_len(s)) / 2, y, s, T_FONT_BASE, bank); }
static void put_center(int y, const char *s) { put_center_ex(y, s, C_YELLOW); }
static void put_pcenter(int y, const char *s, int bank) { put_ptext((30 - str_len(s)) / 2, y, s, bank); }
static void put_pright(int xr, int y, const char *s, int bank) { put_ptext(xr - str_len(s) + 1, y, s, bank); }
static void fill_panel(int x0, int y0, int x1, int y1) {
    vu16 *map = SCREENBLK(SB_HUD);
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++)
        map[y * 32 + x] = (u16)(y == y0 && y0 > 0 ? T_BORDER_H : y == y1 && y1 < 19 ? T_BORDER_B : T_PANEL);
}
static void full_panel(void) { fill_panel(0, 0, 29, 19); }
// A bar of `cells` tiles filled to num/den, on the panel or on the plain background.
static void put_bar(int x, int y, int cells, int num, int den, int bank, int on_panel) {
    vu16 *map = SCREENBLK(SB_HUD);
    int fill = den > 0 ? (int)((s32)clamp(num, 0, den) * cells * 8 / den) : 0;
    for (int i = 0; i < cells; i++)
        map[y * 32 + x + i] = (u16)(((on_panel ? T_PBAR : T_XPBAR) + clamp(fill - i * 8, 0, 8)) | (bank << 12));
}

// ---------------------------------------------------------------- sprites
static u16 oam_shadow[128 * 4];
static int oam_n, aff_n;
static u32 aff_key[32];
static int ofs_x, ofs_y;     // screen shake applied to every world sprite
static int oam_want;         // on-screen sprites requested this frame (debug: can exceed 128)
// size: 0 = 8x8, 1 = 16x16, 2 = 32x32, 3 = 64x64 (square). prio 0 draws above the text layer.
IWRAM_CODE static void obj_add_p(int x, int y, int tile, int size, int pal, int flip, int prio) {
    x += ofs_x; y += ofs_y;
    int px = 8 << size;
    if (x <= -px || x >= 240 || y <= -px || y >= 160) return;
    oam_want++;
    if (oam_n >= 128) return;
    u16 *o = &oam_shadow[oam_n++ * 4];
    o[0] = (u16)(y & 0xFF);
    o[1] = (u16)((x & 0x1FF) | (size << 14) | ((flip & 3) << 12));
    o[2] = (u16)(tile | (prio << 10) | (pal << 12));
}
static void obj_add(int x, int y, int tile, int size, int pal, int flip) { obj_add_p(x, y, tile, size, pal, flip, 1); }
// Rotated and scaled sprite centred on (cx, cy), drawn in a double-size box.
// ang is 0-255 with 0 = right and 64 = down; art points up (192) unless base says otherwise. scale is 8.8 (256 = 1x).
IWRAM_CODE static void obj_add_aff(int cx, int cy, int tile, int size, int pal, int ang, int scale, int prio) {
    cx += ofs_x; cy += ofs_y;
    int half = 8 << size;   // double-size box is 2x the sprite
    if (cx < -half || cx > 240 + half || cy < -half || cy > 160 + half) return;
    oam_want++;
    if (oam_n >= 128) return;
    u32 key = (u32)(ang & 255) | (u32)scale << 8;
    int k = 0;
    while (k < aff_n && aff_key[k] != key) k++;   // sprites with the same angle and scale share a matrix
    if (k == aff_n) {
        if (aff_n >= 32) {      // out of matrices: draw it unrotated
            obj_add_p(cx - ofs_x - half / 2, cy - ofs_y - half / 2, tile, size, pal, 0, prio); return;
        }
        int t = (ang - 192) & 255, c = sin_tab[(t + 64) & 255], sn = sin_tab[t];
        int inv = 65536 / scale;
        aff_key[aff_n++] = key;
        oam_shadow[(k * 4 + 0) * 4 + 3] = (u16)(c * inv >> 8);
        oam_shadow[(k * 4 + 1) * 4 + 3] = (u16)(sn * inv >> 8);
        oam_shadow[(k * 4 + 2) * 4 + 3] = (u16)(-sn * inv >> 8);
        oam_shadow[(k * 4 + 3) * 4 + 3] = (u16)(c * inv >> 8);
    }
    u16 *o = &oam_shadow[oam_n++ * 4];
    o[0] = (u16)(((cy - half) & 0xFF) | 0x0100 | 0x0200);
    o[1] = (u16)(((cx - half) & 0x1FF) | (k << 9) | (size << 14));
    o[2] = (u16)(tile | (prio << 10) | (pal << 12));
}
static void obj_add_rot(int cx, int cy, int tile, int ang) { obj_add_aff(cx, cy, tile, 0, PB_MAIN, ang, 256, 1); }
static void oam_finish(void) { while (oam_n < 128) oam_shadow[oam_n++ * 4] = 0x0200; }
static void oam_flush(void) { for (int i = 0; i < 128 * 4; i++) OAM[i] = oam_shadow[i]; }

// ---------------------------------------------------------------- settings and save data
typedef struct {
    u32 magic, version;
    u32 best_score, best_secs, scrap;
    u8 rank[10];
    u8 ship, threat, threat_max, sfx_on, music_on, shake_on;
    u8 skin[4];
    u32 missions, evos, dex_u, dex_r, seen;
    u32 runs, kills, secs, bosses, wins, best_streak;
    u32 mastery[18];
    u32 ek[11];
    struct { u8 ship, threat, won, lv; u32 secs, score; } hist[8];
    u8 nhist, unlock_all, pad[2];   // unlock_all: the Settings easter egg
    u32 sum;
} Save;
EWRAM_BSS static Save sv;

// ---------------------------------------------------------------- sound
static void sfx_shot(void);
static int sfx_budget, mis_sfx_cd, mhit_sfx_cd;
#define SFX_OK (sv.sfx_on && sfx_budget-- > 0)
#define SFX_ON (sv.sfx_on)
static void sfx_shot(void)    { if (SFX_OK) { SND1SWEEP = 0x002A; SND1CNT = 0x6140; SND1FREQ = 0x8000 | 1800; } }
static void sfx_boom(void)    { if (SFX_OK) { SND4CNT = 0xA200; SND4FREQ = 0x8000 | 0x0063; } }
static void sfx_missile(void) { if (SFX_ON && !mis_sfx_cd) { mis_sfx_cd = 12; SND1SWEEP = 0x002B; SND1CNT = 0x7140; SND1FREQ = 0x8000 | 1050; SND4CNT = 0x7100; SND4FREQ = 0x8000 | 0x0053; } }
static void sfx_mhit(void)    { if (SFX_OK && !mhit_sfx_cd) { mhit_sfx_cd = 8; SND4CNT = 0x8100; SND4FREQ = 0x8000 | 0x0065; } }
static void sfx_hurt(void)    { if (SFX_ON) { SND4CNT = 0xF400; SND4FREQ = 0x8000 | 0x0071; } }
static void sfx_bit(void)     { if (SFX_OK) { SND2CNT = 0x5180; SND2FREQ = 0x8000 | 1850; } }
static void sfx_nova(void)    { if (SFX_ON) { SND4CNT = 0xC300; SND4FREQ = 0x8000 | 0x0045; } }
static void sfx_select(void)  { if (SFX_ON) { SND2CNT = 0x8180; SND2FREQ = 0x8000 | 1750; } }
static void sfx_warn(void)    { if (SFX_ON) { SND1SWEEP = 0x003F; SND1CNT = 0xF780; SND1FREQ = 0x8000 | 1100; } }
static void sfx_bossdie(void) { if (SFX_ON) { SND4CNT = 0xF700; SND4FREQ = 0x8000 | 0x0077; } }
static void sfx_zap(void)     { if (SFX_OK) { SND4CNT = 0x6100; SND4FREQ = 0x8000 | 0x0021; } }
static void sfx_dash(void)    { if (SFX_OK) { SND1SWEEP = 0x0025; SND1CNT = 0x7280; SND1FREQ = 0x8000 | 1400; } }
static void sfx_boost(void)   { if (SFX_ON) { SND1SWEEP = 0x0012; SND1CNT = 0x9180; SND1FREQ = 0x8000 | 1797; } }
static void sfx_graze(void)   { if (SFX_OK) { SND2CNT = 0x4140; SND2FREQ = 0x8000 | 1998; } }
static void sfx_lock(void)    { if (SFX_OK) { SND2CNT = 0x6140; SND2FREQ = 0x8000 | 1900; } }
static void sfx_denied(void)  { if (SFX_ON) { SND2CNT = 0x8280; SND2FREQ = 0x8000 | 1100; } }
// Short jingles play one note per step on channel 2.
static const u16 *jg_notes; static int jg_n, jg_i, jg_gap, jg_cnt;
static void jingle(const u16 *notes, int n, int gap) {
    if (!SFX_ON) return;
    jg_notes = notes; jg_n = n; jg_i = 0; jg_gap = gap; jg_cnt = 0;
}
static void jingle_tick(void) {
    if (!jg_notes) return;
    if (jg_cnt-- > 0) return;
    if (jg_i >= jg_n) { jg_notes = 0; return; }
    SND2CNT = 0xA280; SND2FREQ = 0x8000 | jg_notes[jg_i++]; jg_cnt = jg_gap;
}
// GBA square-wave frequency values: 2048 - 131072 / Hz
#define NOTE(hz) (2048 - 131072 / (hz))
static const u16 J_LEVEL[] = { NOTE(523), NOTE(784), NOTE(1046) };
static const u16 J_CRATE[] = { NOTE(523), NOTE(659), NOTE(784), NOTE(1046) };
static const u16 J_BUY[] = { NOTE(660), NOTE(990), NOTE(1320) };
static const u16 J_MISSION[] = { NOTE(784), NOTE(988), NOTE(1175), NOTE(1568) };
static const u16 J_POWER[] = { NOTE(660), NOTE(880), NOTE(1320) };
static const u16 J_RELIC[] = { NOTE(440), NOTE(554), NOTE(659), NOTE(880), NOTE(1108) };
static const u16 J_VICTORY[] = { NOTE(523), NOTE(659), NOTE(784), NOTE(1046), NOTE(784), NOTE(1046), NOTE(1318) };
static const u16 J_ULT[] = { NOTE(392), NOTE(523), NOTE(659), NOTE(784) };
static const u16 GEM_NOTES[10] = { NOTE(880), NOTE(988), NOTE(1109), NOTE(1319), NOTE(1480), NOTE(1760), NOTE(1976), NOTE(2217), NOTE(2637), NOTE(2960) };
static void sfx_gem(int chain) {
    if (SFX_OK) { int k = chain < 0 ? 0 : chain > 9 ? 9 : chain; SND2CNT = 0x5180; SND2FREQ = 0x8000 | GEM_NOTES[k]; }
}
static void sfx_levelup(void) { jingle(J_LEVEL, 3, 5); }
static void sfx_crate(void)   { jingle(J_CRATE, 4, 4); }
static void sfx_buy(void)     { jingle(J_BUY, 3, 4); }
static void sfx_mission(void) { jingle(J_MISSION, 4, 5); }
static void sfx_power(void)   { jingle(J_POWER, 3, 3); }
static void sfx_relic(void)   { jingle(J_RELIC, 5, 5); }
static void sfx_victory(void) { jingle(J_VICTORY, 7, 8); }
static void sfx_ult(void)     { if (SFX_ON) { SND4CNT = 0xC300; SND4FREQ = 0x8000 | 0x0031; } jingle(J_ULT, 4, 3); }

// ---------------------------------------------------------------- music (DirectSound A, 8-bit PCM streamed from ROM)
// Timer 0 sets the sample rate (13379 Hz); timer 1 counts samples so we know where the track is.
enum { MOOD_MENU, MOOD_RUN, MOOD_BOSS, MOOD_NONE };
static int mus_track = -1, mus_loud = 0;
static u32 mus_pos[MUSIC_N];   // bytes played in each track (run tracks resume after a boss)
static u16 mus_tm1;
static int run_track;          // which of the three run tracks this run uses
static void music_stop(void) {
    DMA1CNT_H = 0; TM0CNT_H = 0; TM1CNT_H = 0;
    SNDCNT_H = (u16)(SNDCNT_H & ~0x0300);
    mus_track = -1;
}
static void music_volume(int loud) {   // DirectSound A at 100% or 50%
    mus_loud = loud;
    SNDCNT_H = (u16)((SNDCNT_H & ~0x0004) | (loud ? 0x0004 : 0));
}
static void music_play(int k) {
    if (k == mus_track) return;
    DMA1CNT_H = 0; TM0CNT_H = 0; TM1CNT_H = 0;
    if (mus_pos[k] >= track_len[k]) mus_pos[k] = 0;
    mus_pos[k] &= ~3u;
    SNDCNT_H = (u16)(SNDCNT_H | 0x0800);          // reset FIFO A
    DMA1SAD = (u32)(music_bin + track_off[k] + mus_pos[k]);
    DMA1DAD = FIFO_A_ADDR;
    DMA1CNT_H = 0xB640;                            // enable, FIFO timing, 32-bit, repeat, dest fixed
    TM1CNT_L = 0; TM1CNT_H = 0x0084;               // cascade: counts timer 0 overflows (samples)
    TM0CNT_L = (u16)(65536 - 1254); TM0CNT_H = 0x0080;
    SNDCNT_H = (u16)(SNDCNT_H | 0x0300);           // DS A to both speakers, timer 0
    mus_track = k; mus_tm1 = 0;
}
// Called once per frame: advance the position, loop or move on at the end of a track.
static void music_update(int mood, int quiet) {
    if (mus_track >= 0) {
        u16 now = TM1CNT_L;
        mus_pos[mus_track] += (u16)(now - mus_tm1); mus_tm1 = now;
    }
    if (!sv.music_on || mood == MOOD_NONE) { if (mus_track >= 0) music_stop(); return; }
    int want = mood == MOOD_MENU ? 0 : mood == MOOD_BOSS ? 1 : 2 + run_track;
    if (mus_track >= 0 && mus_pos[mus_track] >= track_len[mus_track]) {   // finished
        int done = mus_track;
        mus_pos[done] = 0; mus_track = -1;
        if (done >= 2 && want == done) { run_track = (run_track + 1) % 3; want = 2 + run_track; mus_pos[want] = 0; }
    }
    if (want != mus_track) music_play(want);
    int loud = !quiet && mood == MOOD_MENU;
    if (loud != mus_loud) music_volume(loud);
}

// ---------------------------------------------------------------- game data
// Upgrade ids: weapons 0-3, 8-11 and 12-15; passives 4-7 and 16-17 (same as the web version).
enum { U_BLASTER, U_MISSILE, U_ORBIT, U_NOVA, U_HULL, U_THRUST, U_MAGNET, U_CLOCK, U_ZAP, U_REAR, U_MINES, U_WING,
       U_WAKE, U_CRYO, U_VORTEX, U_DISC, U_AMP, U_FUEL, UP_N };
enum { SRC_RAM = UP_N, SRC_ULT, SRC_RELIC, SRC_BOMB, SRC_N };
#define REPAIR 100
#define EVO 200
#define RELIC 300
#define RELIC_SKIP 399
#define RISK 400
#define MAX_WEAPONS 4
static const char *const up_name[SRC_N] = {
    "BLASTER", "MISSILES", "ORBITERS", "NOVA", "HULL", "THRUSTERS", "MAGNET", "OVERCLOCK", "CHAIN ZAP", "REAR GUN",
    "MINES", "WINGMEN", "PLASMA WAKE", "CRYO BEAM", "VORTEX", "RAZOR DISC", "AMPLIFIER", "FUEL CELL",
    "RAMMING", "ULTIMATE", "RELICS", "BOMB" };
static const u8 WEAPONS[12] = { 0, 1, 2, 3, 8, 9, 10, 11, 12, 13, 14, 15 };
static const u8 PASSIVES[6] = { 4, 5, 6, 7, 16, 17 };
static int is_weapon(int id) { return id < 4 || (id >= 8 && id <= 15); }
static int up_max(int id) { return id == U_HULL ? 4 : 5; }
static const char *const up_desc[UP_N][5] = {
    { "AUTO FIRE FORWARD", "FASTER FIRE RATE", "TWIN SHOT", "FASTER FIRE RATE", "TRIPLE SPREAD" },
    { "HOMING MISSILE", "FASTER RELOAD", "TWO MISSILES", "HEAVIER WARHEADS", "THREE MISSILES" },
    { "ONE SHIELD ORB", "TWO ORBS", "THREE ORBS", "FOUR ORBS", "WIDER FASTER ORBS" },
    { "PULSE BLAST NEARBY", "BIGGER RADIUS", "MORE DAMAGE", "FASTER PULSE", "MEGA PULSE" },
    { "+1 MAX HP AND +1 HP" }, { "+MOVE SPEED" }, { "+PICKUP RANGE" }, { "-10% COOLDOWNS" },
    { "ZAPS 3 ENEMIES", "FASTER ZAPS", "ZAPS 4 ENEMIES", "HARDER ZAPS", "ZAPS 6 ENEMIES" },
    { "COVERS YOUR FLANKS", "FASTER FIRE", "THREE-WAY SHOTS", "HEAVIER SHOTS", "FIVE-WAY FAN" },
    { "LOBS PROXIMITY MINES", "FASTER LOBS", "BIGGER BLAST", "HEAVIER BLAST", "TWIN MINES" },
    { "ONE WINGMAN", "FASTER FIRE", "TWO WINGMEN", "HEAVIER SHOTS", "THREE WINGMEN" },
    { "BURNING TRAIL", "+25% TRAIL DAMAGE", "TRAIL LASTS LONGER", "WIDER TRAIL", "KILLS BURST INTO FIRE" },
    { "SLOWING FROST BEAM", "STRONGER SLOW", "FREEZES AFTER 3 HITS", "BEAM SPLITS TO 2", "FROZEN TAKE +25% DMG" },
    { "PULLS ENEMIES IN", "LASTS LONGER", "WIDER PULL", "CORE DEALS DAMAGE", "COLLAPSES IN A BLAST" },
    { "BOUNCING SAW DISC", "+2 BOUNCES", "TWO DISCS", "FASTER DISCS", "DISCS NEVER STOP" },
    { "+10% AREA" }, { "+15% DURATION" },
};
static const char *up_line(int id, int lv) { return is_weapon(id) ? up_desc[id][lv > 4 ? 4 : lv] : up_desc[id][0]; }
// Codex notes for weapons that combine with another
static const char *dex_note(int id) {
    switch (id) {
    case U_MISSILE: return "IGNITES BURNING FOES";
    case U_ORBIT:   return "SUPERCHARGES RAZOR DISCS";
    case U_ZAP:     return "FROZEN FOES TAKE 2X";
    case U_WAKE:    return "HOTTER FAST. MISSILES IGNITE";
    case U_CRYO:    return "FREEZES. CHAIN ZAP HITS 2X";
    case U_VORTEX:  return "PULLS MINES, +35% BLAST DMG";
    case U_DISC:    return "ORBITERS SUPERCHARGE DISCS";
    default: return 0;
    }
}
// Weapon mastery: kills across all runs earn stars; each star adds 5% damage with that weapon.
static const u32 MASTERY[5] = { 50, 250, 1000, 3000, 8000 };
static int stars_of(int id) { int n = 0; for (int i = 0; i < 5; i++) if (sv.mastery[id] >= MASTERY[i]) n++; return n; }
// Enemies, in Codex order
enum { E_ROCK, E_IRON, E_SPLIT, E_SHARD, E_DRONE, E_SHIELD, E_DART, E_TURRET, E_BOSS };
enum { K_MOTHER = 8, K_HIVE, K_DREAD };   // Codex/kill-count slots for the bosses
static const char *const dex_ename[11] = { "ASTEROID", "IRON ROCK", "SPLITTER", "SHARD", "DRONE", "SHIELD DRONE",
    "DART", "TURRET", "MOTHERSHIP", "HIVE QUEEN", "DREADNOUGHT" };
static const char *const dex_edesc[11] = { "DRIFTS DOWN, BREAKS ON IMPACT", "ARMORED, SHRUGS OFF RAMS",
    "BREAKS INTO TWO SHARDS", "FAST FRAGMENT OF A SPLITTER", "HUNTS YOUR SHIP", "ITS SHIELD SOAKS DAMAGE",
    "IMMUNE SPINNING IN, CHARGES", "FIRES AIMED BULLETS", "BOSS. BULLET WALLS", "BOSS. GUARDS AND BLINKS", "FINAL BOSS AT 4:30" };
// Weapon evolutions: a maxed weapon plus its partner passive at level 2+ can evolve from a supply crate.
typedef struct { const char *name; u8 base, pass; const char *desc; } Evo;
static const Evo EVOS[12] = {
    { "PULSE LASER", 0, 7, "PIERCING BEAMS" }, { "SWARM", 1, 6, "FIVE MISSILES, FAST" },
    { "AEGIS", 2, 4, "SIX ORBS BLOCK BULLETS" }, { "SUPERNOVA", 3, 5, "HUGE RAPID PULSE" },
    { "TEMPEST", 8, 7, "ZAPS 8, VERY FAST" }, { "AFTERBURNER", 9, 5, "PIERCING REAR FAN" },
    { "MINEFIELD", 10, 4, "HUGE RAPID MINES" }, { "SQUADRON", 11, 6, "FOUR FAST WINGMEN" },
    { "SOLAR WAKE", 12, 17, "WIDE FIRE, BURNS LONG" }, { "ABSOLUTE ZERO", 13, 16, "FROZEN FOES SHATTER" },
    { "EVENT HORIZON", 14, 16, "A FIELD RIDES AHEAD" }, { "SAWSTORM", 15, 6, "THREE DISCS RETURN" },
};
// Permanent hangar upgrades, bought with scrap between runs.
enum { M_PLATING, M_FIRE, M_ENGINES, M_TRACTOR, M_GROWTH, M_SALVAGE, M_REROLL, M_BANISH, M_SKIP, M_ARMORY, META_N };
static const char *const meta_name[META_N] = {
    "PLATING", "FIREPOWER", "ENGINES", "TRACTOR BEAM", "GROWTH", "SALVAGE", "REROLLS", "BANISH", "SKIP", "ARMORY" };
static const char *const meta_desc[META_N] = {
    "+1 STARTING HP", "+10% DAMAGE", "+6% MOVE SPEED", "+15% PICKUP RANGE", "+8% XP", "+15% SCRAP",
    "+1 REROLL PER RUN", "+1 BANISH PER RUN", "SKIP PICKS FOR SCRAP", "START WITH +1 UPGRADE" };
static const u16 meta_cost[META_N][5] = {
    { 100, 280, 650 }, { 75, 175, 350, 650, 1100 }, { 60, 140, 280, 500, 850 }, { 60, 140, 280, 500, 850 },
    { 80, 190, 380, 700, 1200 }, { 100, 240, 480, 850, 1400 }, { 150, 400, 900 }, { 180, 450, 950 }, { 120 }, { 300, 950 } };
static const u8 meta_max[META_N] = { 3, 5, 5, 5, 5, 5, 3, 3, 1, 2 };
// Ships: each starts with a different weapon and stats. Locked ones open through missions.
typedef struct { const char *name, *desc; u8 start; s8 hp; s16 spd, dmg, mag; s8 unlock; } Ship;
static const Ship SHIPS[4] = {
    { "STARDRIFT", "BLASTER. BALANCED", 0, 0, 256, 256, 256, -1 },
    { "WARDEN", "ORBITERS. +1 HP, SLOWER", 2, 1, 230, 256, 256, 2 },
    { "SPARK", "CHAIN ZAP. FAST, -1 HP", 8, -1, 294, 256, 256, 3 },
    { "RAVEN", "MISSILES. +15% DMG", 1, 0, 256, 294, 307, 4 },
};
typedef struct { const char *name, *desc; u16 dur; } Ult;
static const Ult ULTS[4] = {
    { "OVERDRIVE", "2X FIRE RATE, +50% DMG", 360 }, { "BULWARK", "INVULNERABLE SHIELD", 300 },
    { "STORM", "LIGHTNING EVERYWHERE", 180 }, { "BARRAGE", "24 SPLASH MISSILES", 60 },
};
// Missions: checked during and after each run. Rewards are scrap or a ship.
typedef struct { const char *name, *desc; u16 reward; s8 ship; } Mission;
enum { MI_FIRST, MI_VETERAN, MI_HOLD, MI_SLAYER, MI_EVOLVED, MI_ARSENAL, MI_STREAK, MI_UNTOUCH, MI_EXTERMIN, MI_MARATHON,
       MI_ROLLER, MI_COLLECTOR, MI_VICTOR, MI_HARDENED, MI_BEYOND, MISSION_N };
static const Mission MISSIONS[MISSION_N] = {
    { "FIRST FLIGHT", "SURVIVE 1:00", 20, -1 }, { "VETERAN", "REACH LEVEL 10", 30, -1 },
    { "HOLD THE LINE", "SURVIVE 3:00", 0, 1 }, { "GIANT SLAYER", "DESTROY A BOSS", 0, 2 },
    { "EVOLVED", "EVOLVE A WEAPON", 0, 3 }, { "ARSENAL", "HOLD 4 WEAPONS", 35, -1 },
    { "ON A ROLL", "50 KILL STREAK", 45, -1 }, { "UNTOUCHABLE", "BEAT A BOSS UNHIT", 80, -1 },
    { "EXTERMINATOR", "500 KILLS IN A RUN", 60, -1 }, { "MARATHON", "SURVIVE 4:30", 100, -1 },
    { "HIGH ROLLER", "SCORE 50000", 80, -1 }, { "COLLECTOR", "FIND 8 EVOLUTIONS", 150, -1 },
    { "VICTORY", "DESTROY THE DREADNOUGHT", 150, -1 }, { "HARDENED", "WIN AT THREAT 5+", 250, -1 },
    { "BEYOND", "SURVIVE 15:00", 200, -1 },
};
static const char *const THREAT_MODS[11] = { "NORMAL DIFFICULTY", "ENEMIES +12% HP PER LEVEL", "ELITES TWICE AS COMMON",
    "BOSSES EVERY 1:15", "ENEMY SHOTS 20% FASTER", "-1 STARTING HP", "NEW ENEMIES 0:45 SOONER", "ELITE MODIFIERS FROM 0:45",
    "REPAIRS HEAL 1 HP", "DREADNOUGHT +50% HP", "EVERYTHING 25% TOUGHER" };
static const char *const RELIC_NAME[10] = { "VAMPIRIC CORE", "GLASS CANNON", "CHAIN REACTOR", "PHASE SHIFTER", "GRAVITY WELL",
    "HOT REACTOR", "SCRAP HOARD", "THORN PLATING", "LUCKY DICE", "SURGE CELL" };
static const char *const RELIC_DESC[10] = { "HEAL 1 HP PER 40 KILLS", "DOUBLE DAMAGE, 1 MAX HP", "KILLS MAY EXPLODE",
    "LONGER SAFETY, 10% DODGE", "2X MAGNET, +25% XP", "ALL COOLDOWNS -15%", "DOUBLE SCRAP PICKUPS", "GETTING HIT BLASTS AREA",
    "+2 REROLLS, +1 PER BOSS", "ULTIMATE CHARGES FASTER" };
// Random events: 25 s each, good or bad, with 35-55 s of quiet between. Index 0 is "no event".
#define EV_N 7
static const char *const SECTOR_NAME[EV_N] = { "DEEP SPACE", "NEBULA", "ION STORM", "METEOR SHOWER", "SOLAR WIND", "SALVAGE FIELD", "STARFALL" };
static const char *const SECTOR_DESC[EV_N] = { "", "VISIBILITY REDUCED", "MAGNET WEAKENED", "HEAVY ROCK WAVES",
    "WEAPONS FIRE 30% FASTER", "DOUBLE SCRAP", "DOUBLE XP" };
static const u16 SECTOR_BG[EV_N] = { 0x0400, 0x0C02, 0x0C40, 0x0021, 0x0023, 0x0040, 0x0C20 };    // backdrop colours (15-bit)
#define EV_BAD(k) ((k) >= 1 && (k) <= 3)
// Risk cards: give something up now for power later or a bigger score. Each can be taken once a run.
#define RISK_N 8
static const char *const RISK_NAME[RISK_N] = { "BLOOD PACT", "HIGH STAKES", "SWARM CALL", "NO REPAIRS", "INVESTMENT",
    "HOT SHOTS", "SCRAP BET", "OVERHEAT" };
static const char *const RISK_DESC[RISK_N] = { "-1 MAX HP, +25% DAMAGE", "FOE+25%HP +15%DMG X1.5", "+40% FOES, +40% XP",
    "NO REPAIRS +2 MAXHP X2", "+2 LEVELS AFTER A BOSS", "FAST SHOT +15%SPD X1.5", "-1 HP +1 ROLL +50% SCRAP",
    "-20% COOLDOWN, FAST FOES" };
enum { AF_NONE, AF_FAST, AF_ARMORED, AF_VOLATILE, AF_SPLITTING, AF_REFLECT };
enum { PW_OVER, PW_VAC, PW_WARP, PW_BOMB };
static const char *const POWER_NAME[4] = { "OVERCHARGE", "VACUUM", "TIME WARP", "BOMB" };
static const u16 POWER_DUR[4] = { 600, 90, 480, 0 };
// Skins: the first four are each ship's own hull; the rest are earned. Any unlocked skin fits any ship.
enum { SK_CLASSIC, SK_WARDEN, SK_SPARK, SK_RAVEN, SK_BASTION, SK_KESTREL, SK_HOLLOW, SK_SCRAPPER, SK_EXCAVATOR, SK_PRISM,
       SK_MECHANOID, SK_SOLAR, SK_WYRM, SK_BIOMORPH, SK_PRECURSOR, SK_IRONCLAD };
static const char *const SKIN_GOAL[SKIN_N] = { "", "", "", "",
    "SURVIVE 8:00 IN ONE RUN", "PLAY 20 RUNS", "DEFEAT 25 BOSSES", "PLAY 5 RUNS", "DEFEAT 10 BOSSES",
    "EVOLVE 3 DIFFERENT WEAPONS", "COMPLETE 8 MISSIONS", "FLY 60 MINUTES IN TOTAL", "REACH A 300 KILL STREAK",
    "DESTROY 10000 ENEMIES", "DESTROY THE DREADNOUGHT", "WIN ON THREAT 3+" };
static int ship_unlocked(int i) { return SHIPS[i].unlock < 0 || (sv.missions >> SHIPS[i].unlock & 1); }
static void skin_progress(int k, u32 *c, u32 *n) {
    switch (k) {
    case SK_BASTION: *c = sv.best_secs / 60; *n = 8; break;
    case SK_KESTREL: *c = sv.runs; *n = 20; break;
    case SK_HOLLOW: *c = sv.bosses; *n = 25; break;
    case SK_SCRAPPER: *c = sv.runs; *n = 5; break;
    case SK_EXCAVATOR: *c = sv.bosses; *n = 10; break;
    case SK_PRISM: *c = (u32)popcount(sv.evos); *n = 3; break;
    case SK_MECHANOID: *c = (u32)popcount(sv.missions); *n = 8; break;
    case SK_SOLAR: *c = sv.secs / 60; *n = 60; break;
    case SK_WYRM: *c = sv.best_streak; *n = 300; break;
    case SK_BIOMORPH: *c = sv.kills; *n = 10000; break;
    case SK_PRECURSOR: *c = sv.wins; *n = 1; break;
    case SK_IRONCLAD: *c = sv.threat_max >= 4; *n = 1; break;
    default: *c = 0; *n = 1;
    }
}
static int skin_unlocked(int k) {
    if (sv.unlock_all) return 1;
    if (k < 4) return ship_unlocked(k);
    u32 c, n; skin_progress(k, &c, &n); return c >= n;
}
static int ship_skin(int i) { int k = sv.skin[i]; return k < SKIN_N && skin_unlocked(k) ? k : i; }

// ---------------------------------------------------------------- run state
#define MAX_EN 40
#define BOSS_SLOT (MAX_EN - 1)   // bosses always have a slot of their own
#define MAX_SHOTS 40
#define MAX_MISS 24
#define MAX_GEMS 36
#define MAX_BOOMS 18
#define MAX_EB 90
#define MAX_BITS 24
#define MAX_CRATES 4
#define MAX_CACHES 3
#define MAX_MINES 10
#define MAX_WAKE 20
#define MAX_BOLTS 14
#define MAX_VORT 3
#define MAX_BLASTS 16
#define BOSS_EVERY (90 * 60)
#define FINAL_AT (270 * 60)
#define EVENT_LEN (25 * 60)
#define DART_ENTER 50
#define DART_TRACK 40
#define DART_LOCK 22

typedef struct {
    u8 on, type, flash, hitcd, gen, elite, affix, flip;
    u8 s, phase, sflash, wakecd, ultcd, disccd, frost, slowk;
    s16 t, slowT, frozenT, stopY;
    s32 x, y, vx, vy, hp, shield;
    s16 sx, sy, hx, hy, curl, nx, ny; u16 rot;      // darts: path and heading (rot in 1/256 of a 256-step turn)
    u8 guard, ga, grazed, burnT;                   // Hive Queen guard drone, graze flag, plasma burn timer
} Enemy;
typedef struct { u8 on, src, spr, nhit; s8 pierce; u8 hit[3]; u8 ang; s32 x, y, vx, vy, d; } Shot;   // ang: SPR_AIM heading
// Missiles fly at a heading and can only turn a little each frame (a fixed turn radius).
typedef struct { u8 on, tgen, recede, ult; u16 life; s32 x, y, ang, spd, best; int tgt; } Missile;
typedef struct { u8 on, big, pop; s32 x, y; } Gem;
typedef struct { u8 on, t; s16 x, y; } Boom;
typedef struct { u8 on, grazed; s32 x, y, vx, vy; } EBullet;   // x, y = centre
typedef struct { u8 on, k; s16 t; s32 x, y; } Pickup;  // scrap, crates, caches, power-ups (top-left)
typedef struct { u8 on; s16 x, y, t, life, r; s32 d; } Wake;
typedef struct { u8 on, idx, gen, t; } Beam;
typedef struct { u8 on, follow; s16 t, life; s32 x, y, tx, ty, R; } Vort;
typedef struct { u8 on, spin, charged; s16 b, t; s32 x, y, vx, vy; } Disc;
typedef struct { u8 t; s16 x1, y1, x2, y2; } Bolt;
typedef struct { u8 on; s16 t, life; s32 x, y, vx, vy, r, d; } Mine;
typedef struct { s16 x, y, r; u8 src, freeze, hurts; s32 d; } Blast;

static struct Run {
    s32 px, py, lpx, lpy;
    int hp, maxhp, inv, xp, need, lv, pending;   // xp in hundredths
    u8 L[UP_N], evo[12], banned[UP_N], relics[10], nrel;
    u16 has;                                     // relic bit mask
    int ship, threat;
    s32 diff, ebspd, dmgmul, spdmul, magmul, xpmul, scrapmul, cdmod, dmgnow;   // 8.8
    u32 boss_every, next_boss;
    int ult, ultT, ultBanner;                    // ult charge in tenths of a percent
    u8 won, endless, final_spawned, warn_final, quit, new_best, unlocked, bossHit, cleanBoss;
    int victoryT;
    int power[3];
    int sector, secBanner, vamp, ionFlash, evT, lastEv; u32 nextEv;   // sector = current random event (0 none)
    u8 risks; u8 norepair; int invest; s32 scoremul, riskhp, riskrate, riskspd, riskcd, ebnow;   // risk cards (8.8)
    u32 end_at; int endless_bosses;
    int hitstop, dashT, dashCd, dashMaxCd, graze, grazeFlash, gemChain, gemChainT, lastWave;
    s32 dashVx, dashVy; u32 nextWave; u8 earlyRelic;
    int boss_blink, boss_hx, boss_hy, boss_guards;   // Hive Queen: blink timer, home point, live guards
    int rerolls, banish;
    u32 wk[UP_N], ek[11];
    s16 mb[UP_N]; u8 starsAt[UP_N];
    int cdB, cdM, cdN, cdC, cdR, cdMine, cdW, cdCryo, cdVort, cdDisc, novaT, novaR, orbA, spawn;
    int warn, bossKills, bossesSpawned, shake;
    int boss_kind, boss_t, boss_t0, boss_ph; s32 boss_maxhp;   // boss_t0: frame the boss finished flying in (-1 before)
    int streak, bestStreak;
    s32 dmgBy[SRC_N];                            // 8.8 damage dealt by each source
    u8 done[MISSION_N], ndone;
    u8 banner_m[4]; s16 banner_t[4]; int nbanner;
    u32 score, kills, frames; int scrap, payout;
    char note[24]; int note_t, note_bank;
    int nw; s32 wx[4], wy[4];
    Enemy en[MAX_EN];
    Shot shots[MAX_SHOTS];
    Missile miss[MAX_MISS];
    Gem gems[MAX_GEMS];
    Boom booms[MAX_BOOMS];
    EBullet eb[MAX_EB];
    Pickup bits[MAX_BITS], crates[MAX_CRATES], caches[MAX_CACHES], powerup;
    Wake wake[MAX_WAKE];
    Beam beams[3];
    Vort vort[MAX_VORT];
    Disc discs[3];
    Bolt bolts[MAX_BOLTS];
    Mine mines[MAX_MINES];
    Blast blasts[MAX_BLASTS]; int nblast;
} R;

enum { ST_TITLE, ST_PLAY, ST_LEVELUP, ST_PAUSE, ST_CONFIRM, ST_OVER, ST_VICTORY, ST_HANGAR, ST_SHIPS, ST_SKINS,
       ST_MISSIONS, ST_CODEX, ST_RECORDS, ST_SETTINGS };
static int state, hud_dirty, over_delay, menu_delay;
static int choice[3], nchoice, cursor, lu_mode, lu_ban;   // lu_mode 0 level, 1 crate, 2 relic
static const char *lu_title;
static u32 tick;

static u32 secs(void) { return R.frames / 60; }
static int has_relic(int k) { return (R.has >> k) & 1; }
static s32 amp(void) { return 256 + 26 * R.L[U_AMP]; }
static s32 dur(void) { return 256 + 38 * R.L[U_FUEL]; }
// Cooldown frames from a base, after Overclock and relic/power/ultimate modifiers (rounded up).
static int cd_scale(int base) { return (int)(((s32)base * (10 - R.L[U_CLOCK]) * R.cdmod + 2559) / 2560); }
static int ecx(const Enemy *e) { return (e->x >> 8) + e->s / 2; }
static int ecy(const Enemy *e) { return (e->y >> 8) + e->s / 2; }
static int immune(const Enemy *e) { return (e->type == E_DART && e->phase == 0) || (e->type == E_BOSS && R.boss_blink > 0); }
// Endless: frames since the Dreadnought fell. Enemy HP grows 20% a minute (compounding, capped at 30 minutes),
// and spawn rate, speed and shot speed climb too, so each extra minute is harder than the last.
static s64 imin64(s64 a, s64 b) { return a < b ? a : b; }
static u32 end_frames(void) { return R.endless && R.frames > R.end_at ? R.frames - R.end_at : 0; }
static s32 hp_scale(void) {   // enemy HP multiplier (8.8): threat, risk cards, plus endless growth
    s32 k = R.diff * R.riskhp >> 8;
    u32 f = end_frames(); if (f > 30 * 3600) f = 30 * 3600;
    for (u32 m = f / 3600; m; m--) k = k * 307 >> 8;
    return k + (k / 5) * (s32)(f % 3600) / 3600;
}
static s32 enemy_spd(void) {   // 8.8
    s32 k = (256 + 8 * R.threat) * R.riskspd >> 8;
    if (R.endless) k = k * imin(384, 256 + (int)(10 * end_frames() / 3600)) >> 8;
    return k;
}
static int weapons_held(void) { int n = 0; for (int i = 0; i < 12; i++) if (R.L[WEAPONS[i]]) n++; return n; }
static int streak_mul2(void) { return imin(8, 2 + R.streak / 25); }   // streak multiplier in halves
static int flow_tier(void) { return R.streak >= 100 ? 2 : R.streak >= 50 ? 1 : 0; }
static u32 pts(u32 base, int sm) { return (u32)((u64)base * (u32)sm / 2 * (u32)R.scoremul >> 8); }   // risk cards raise scoremul
static void note(const char *s, int bank) { R.note[0] = 0; str_cat(R.note, s); R.note_t = 70; R.note_bank = bank; }

// ---------------------------------------------------------------- save
// v3 saves live at 0x100 as one checksummed block. A v1/v2 save (fixed offsets at 0) is migrated once.
// A run in progress is mirrored to 0x1000 every few seconds; if the power goes off, the next boot banks it.
#define SAVE_MAGIC 0x33525453       // "STR3"
#define SAVE_AT 0x100
#define LIVE_AT 0x1000
static u32 sram_read32(int off) { u32 v = 0; for (int i = 0; i < 4; i++) v |= (u32)SRAM[off + i] << (8 * i); return v; }
static u32 save_sum(const u8 *p, int n) { u32 h = 2166136261u; for (int i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u; return h; }
static void write_save(void) {
    sv.magic = SAVE_MAGIC; sv.version = 3;
    sv.sum = save_sum((const u8 *)&sv, (int)sizeof sv - 4);
    const u8 *p = (const u8 *)&sv;
    for (int i = 0; i < (int)sizeof sv; i++) SRAM[SAVE_AT + i] = p[i];
}
static void default_settings(void) { sv.sfx_on = 1; sv.music_on = 1; sv.shake_on = 1; for (int i = 0; i < 4; i++) sv.skin[i] = (u8)i; }
static void load_save(void) {
    u8 *p = (u8 *)&sv;
    for (int i = 0; i < (int)sizeof sv; i++) p[i] = SRAM[SAVE_AT + i];
    if (sv.magic == SAVE_MAGIC && sv.sum == save_sum(p, (int)sizeof sv - 4)) {
        for (int i = 0; i < META_N; i++) if (sv.rank[i] > meta_max[i]) sv.rank[i] = meta_max[i];
        if (sv.threat_max > 10) sv.threat_max = 10;
        if (sv.threat > sv.threat_max) sv.threat = sv.threat_max;
        if (sv.ship > 3) sv.ship = 0;
        if (sv.nhist > 8) sv.nhist = 8;
        return;
    }
    memset(&sv, 0, sizeof sv);
    default_settings();
    if (sram_read32(0) == 0x31525453) {            // older GBA save: best, scrap, ranks, bosses, evolutions
        sv.best_score = sram_read32(4); sv.best_secs = sram_read32(8);
        if (sram_read32(12) == 0x02325644) {
            sv.scrap = sram_read32(16);
            static const u8 map[8] = { M_PLATING, M_FIRE, M_ENGINES, M_TRACTOR, M_GROWTH, M_SALVAGE, M_REROLL, M_ARMORY };
            for (int i = 0; i < 8; i++) { int r = SRAM[20 + i]; sv.rank[map[i]] = (u8)(r > meta_max[map[i]] ? meta_max[map[i]] : r); }
            sv.bosses = sram_read32(28);
            sv.evos = sram_read32(32) & 15;
        }
        write_save();
    }
}
typedef struct { u32 magic; u8 ship, threat, won, lv; u32 secs, score, kills, bosses, streak, scrap, mul, evos, dex;
                 u32 wk[UP_N], ek[11]; } Live;
EWRAM_BSS static Live live;
static void save_live(int active) {
    memset(&live, 0, sizeof live);
    if (active) {
        live.magic = 0x4556494C; live.ship = (u8)R.ship; live.threat = (u8)R.threat; live.won = R.won; live.lv = (u8)imin(R.lv, 255);
        live.secs = secs(); live.score = R.score; live.kills = R.kills; live.bosses = (u32)R.bossKills; live.streak = (u32)R.bestStreak;
        live.scrap = (u32)R.scrap; live.mul = (u32)R.scrapmul;
        for (int k = 0; k < 12; k++) if (R.evo[k]) live.evos |= 1u << k;
        for (int i = 0; i < UP_N; i++) if (R.L[i]) live.dex |= 1u << i;
        for (int k = 0; k < R.nrel; k++) live.dex |= 1u << (20 + R.relics[k]);
        for (int i = 0; i < UP_N; i++) live.wk[i] = R.wk[i];
        for (int i = 0; i < 11; i++) live.ek[i] = R.ek[i];
    }
    const u8 *p = (const u8 *)&live;
    for (int i = 0; i < (int)sizeof live; i++) SRAM[LIVE_AT + i] = p[i];
}
static u32 payout_for(u32 scrap, u32 s, u32 bosses, s32 mul) { return ((scrap + s / 15 + bosses * 10) * (u32)mul + 128) >> 8; }
// Banks a finished run into the save: scrap, records, history, mastery, Codex.
static void bank_run(int ship, int threat, int won, int lv, u32 s, u32 score, u32 kills, u32 bosses, u32 streak, u32 payout,
                     u32 evos, u32 dex, const u32 *wk, const u32 *ek) {
    for (int i = 0; i < UP_N; i++) if (is_weapon(i)) sv.mastery[i] += wk[i];
    for (int i = 0; i < 11; i++) sv.ek[i] += ek[i];
    sv.scrap += payout;
    if (score > sv.best_score) sv.best_score = score;
    if (s > sv.best_secs) sv.best_secs = s;
    sv.runs++; sv.kills += kills; sv.secs += s; sv.bosses += bosses;
    if (streak > sv.best_streak) sv.best_streak = streak;
    sv.evos |= evos;
    sv.dex_u |= dex & 0x3FFFF; sv.dex_r |= dex >> 20;
    for (int i = 7; i > 0; i--) sv.hist[i] = sv.hist[i - 1];
    sv.hist[0].ship = (u8)ship; sv.hist[0].threat = (u8)threat; sv.hist[0].won = (u8)won; sv.hist[0].lv = (u8)lv;
    sv.hist[0].secs = s; sv.hist[0].score = score;
    if (sv.nhist < 8) sv.nhist++;
}
static u32 recovered_payout;
static void recover_live(void) {
    u8 *p = (u8 *)&live;
    for (int i = 0; i < (int)sizeof live; i++) p[i] = SRAM[LIVE_AT + i];
    if (live.magic != 0x4556494C) return;
    s32 mul = clamp((int)live.mul, 256, 6 * 256);
    u32 pay = payout_for(live.scrap, live.secs, live.bosses, mul);
    bank_run(live.ship & 3, imin(live.threat, 10), live.won ? 1 : 0, live.lv, live.secs, live.score, live.kills, live.bosses, live.streak,
             pay, live.evos & 0xFFF, live.dex, live.wk, live.ek);
    write_save();
    save_live(0);
    recovered_payout = pay ? pay : 1;
}

// ---------------------------------------------------------------- spawning
static void spawn_boom_t(int x, int y, int t) {
    for (int i = 0; i < MAX_BOOMS; i++) if (!R.booms[i].on) { Boom *b = &R.booms[i]; b->on = 1; b->t = (u8)t; b->x = (s16)x; b->y = (s16)y; return; }
}
static void spawn_boom(int x, int y) { spawn_boom_t(x, y, 16); }
static void add_xp(int n);
static void spawn_gem(s32 x, s32 y, int big) {
    for (int i = 0; i < MAX_GEMS; i++) if (!R.gems[i].on) { Gem *g = &R.gems[i]; g->on = 1; g->big = (u8)big; g->pop = 0; g->x = x; g->y = y; return; }
    add_xp(big ? 4 : 1);   // pool full: grant directly
}
static Pickup *spawn_pickup(Pickup *pool, int n, s32 x, s32 y) {
    for (int i = 0; i < n; i++) if (!pool[i].on) { Pickup *p = &pool[i]; p->on = 1; p->x = x; p->y = y; p->t = 0; p->k = 0; return p; }
    if (pool == R.bits) R.scrap++;   // pool full: bank the scrap directly
    return 0;
}
static void add_blast(int x, int y, int r, s32 d, int src, int freeze, int hurts) {
    if (R.nblast >= MAX_BLASTS) return;
    Blast *b = &R.blasts[R.nblast++];
    b->x = (s16)x; b->y = (s16)y; b->r = (s16)r; b->d = d; b->src = (u8)src; b->freeze = (u8)freeze; b->hurts = (u8)hurts;
}
static void fire_eb(int x, int y, int ang, int spd) {
    for (int i = 0; i < MAX_EB; i++) if (!R.eb[i].on) {
        EBullet *b = &R.eb[i];
        b->on = 1; b->grazed = 0; b->x = FP(x); b->y = FP(y);
        b->vx = icos(ang) * spd >> 8; b->vy = isin(ang) * spd >> 8;
        return;
    }
}
static void aimed_shot(int x, int y, int spd, const s8 *spread, int n) {
    int a0 = iatan2((R.py >> 8) + 8 - y, (R.px >> 8) + 8 - x);
    for (int i = 0; i < n; i++) fire_eb(x, y, a0 + spread[i], spd);
}
static const s8 SPREAD1[1] = { 0 };
static int count_type(int type) { int n = 0; for (int i = 0; i < BOSS_SLOT; i++) if (R.en[i].on && R.en[i].type == type) n++; return n; }
static Enemy *free_enemy(void) { for (int i = 0; i < BOSS_SLOT; i++) if (!R.en[i].on) return &R.en[i]; return 0; }
static Enemy *new_enemy(int type, int size) {
    Enemy *e = free_enemy();
    if (!e) return 0;
    u8 g = e->gen; memset(e, 0, sizeof *e);
    e->gen = (u8)(g + 1); e->on = 1; e->type = (u8)type; e->s = (u8)size; e->flip = (u8)rnd(4);
    return e;
}
// Pick a Dart hover/landing point at least 64 px away from the player so it never lands on top of you.
static void pick_dart_hover(int pref_x, int pref_y, s16 *hx, s16 *hy) {
    int pcx = (R.px >> 8) + 8, pcy = (R.py >> 8) + 8;
    if (pref_x >= 0) {
        int dx = pref_x + 8 - pcx, dy = pref_y + 8 - pcy;
        if (dx * dx + dy * dy >= 64 * 64) { *hx = (s16)pref_x; *hy = (s16)pref_y; return; }
    }
    for (int i = 0; i < 12; i++) {
        int x = 16 + rnd(W - 48), y = 16 + rnd(H * 35 / 100);
        int dx = x + 8 - pcx, dy = y + 8 - pcy;
        if (dx * dx + dy * dy >= 64 * 64) { *hx = (s16)x; *hy = (s16)y; return; }
    }
    *hx = (s16)(pcx < W / 2 ? W - 40 : 24); *hy = 20;
}
static Enemy *spawn_enemy(int force) {
    int t = (int)secs(), r = rnd(100), te = t + (R.threat >= 6 ? 45 : 0);
    int type = E_ROCK;
    if (force >= 0) type = force;
    else if (te >= 20 && r < 20 + imin(35, te / 5)) type = E_DRONE;
    else if (te >= 35 && r >= 55 && r < 63) type = E_SPLIT;
    else if (te >= 60 && r >= 63 && r < 70) type = E_SHIELD;
    else if (te >= 75 && r >= 70 && r < 76) type = E_DART;
    else if (te >= 115 && r >= 76 && r < 80 && count_type(E_TURRET) < 2) type = E_TURRET;
    else if (te >= 50 && r >= 85) type = E_IRON;
    int has_elite = 0;
    for (int i = 0; i < BOSS_SLOT; i++) if (R.en[i].on && R.en[i].elite) has_elite = 1;
    Enemy *e = new_enemy(type, 16);
    if (!e) return 0;
    s32 hp, sh = 0;
    if (type == E_DRONE || type == E_SHIELD) {
        int side = rnd(4);
        if (side == 0)      { e->x = FP(rnd(W - 16)); e->y = FP(-16); }
        else if (side == 1) { e->x = FP(rnd(W - 16)); e->y = FP(H); }
        else if (side == 2) { e->x = FP(-16); e->y = FP(12 + rnd(H - 40)); }
        else                { e->x = FP(W); e->y = FP(12 + rnd(H - 40)); }
        if (type == E_SHIELD) { hp = 3 + t / 70; sh = 8 + t / 25; }
        else {
            hp = 2 + t / 70;
            // Elite drones: tougher, gold, and always drop a supply crate.
            if (t >= 45 && rnd(100) < (R.threat >= 2 ? 10 : 5) && !has_elite) { e->elite = 1; hp = imax(14, hp * 7); }
        }
    } else if (type == E_DART) {
        // Darts spin in along a curve to a hover point (clear of the player), turn to face, then charge.
        int side = rnd(10);
        e->sx = (s16)(side < 6 ? 16 + rnd(W - 48) : side < 8 ? -18 : W + 2);
        e->sy = (s16)(side < 6 ? -18 : 14 + rnd(H / 3));
        e->x = FP(e->sx); e->y = FP(e->sy);
        pick_dart_hover(-1, -1, &e->hx, &e->hy);
        e->curl = (s16)((rnd(2) ? 1 : -1) * (24 + rnd(20)));
        int dx = e->hx - e->sx, dy = e->hy - e->sy, len = (int)isqrt((u32)(dx * dx + dy * dy));
        if (len < 1) len = 1;
        e->nx = (s16)(-dy * 256 / len); e->ny = (s16)(dx * 256 / len);
        e->rot = (u16)(rnd(256) << 8);
        hp = 4 + t / 40; sh = 4 + t / 30; e->phase = 0;
    } else if (type == E_TURRET) {
        e->x = FP(8 + rnd(W - 32)); e->y = FP(-16); e->vy = 128; hp = 10 + t / 20; e->stopY = (s16)(14 + rnd(34));
    } else {
        e->x = FP(rnd(W - 16)); e->y = FP(-16);
        e->vx = rnd(97) - 48; e->vy = 110 + rnd(120) + imin(240, t);
        hp = type == E_IRON ? 12 + t / 25 : type == E_SPLIT ? 5 + t / 50 : 3 + t / 60;
        int k = enemy_spd(); e->vx = e->vx * k >> 8; e->vy = e->vy * k >> 8;
    }
    s32 hp8 = hp * 256;
    // Elite modifiers: from 1:30 (0:45 at threat 7+), some enemies roll a trait shown by a coloured ring.
    int affT = R.threat >= 7 ? 45 : 90;
    if (!e->elite && t >= affT && rnd(100) < imin(25, 8 + (t - affT) / 24)) {
        e->affix = (u8)(1 + rnd(5));
        hp8 = e->affix == AF_ARMORED ? hp8 * 5 / 2 : hp8 * 13 / 10;
        if (e->affix == AF_FAST) { e->vx = e->vx * 8 / 5; e->vy = e->vy * 8 / 5; }
    }
    e->hp = (s32)((s64)hp8 * hp_scale() >> 8);
    e->shield = sh * hp_scale();
    return e;
}
// Curated mini-wave formations between bosses so the 4:30 run has rhythmic spikes.
static void spawn_wave(void) {
    int t = (int)secs(), has_elite = 0;
    for (int i = 0; i < BOSS_SLOT; i++) if (R.en[i].on && R.en[i].elite) has_elite = 1;
    int avail[4], na = 0;
    avail[na++] = 0; avail[na++] = 1;
    if (t >= 80) avail[na++] = 2;
    if (t >= 65 && !has_elite) avail[na++] = 3;
    int k;
    do k = avail[rnd(na)]; while (na > 1 && k == R.lastWave);
    R.lastWave = k;
    if (k == 0) {   // Drone V-chevron across the top
        int cx = clamp((R.px >> 8) + 8, 52, W - 52);
        for (int i = -2; i <= 2; i++) {
            Enemy *e = spawn_enemy(E_DRONE);
            if (e) { e->elite = 0; e->x = FP(clamp(cx + i * 20 - 8, 4, W - 20)); e->y = FP(-16 - iabs(i) * 12); }
        }
        note("DRONE SQUADRON", C_YELLOW);
    } else if (k == 1) {   // Asteroid wall with a guaranteed navigable gap
        int cols = 7, gap = 1 + rnd(cols - 2), step = W / cols;
        for (int i = 0; i < cols; i++) {
            if (i == gap || i == gap + 1) continue;
            Enemy *e = spawn_enemy(i % 3 == 0 ? E_SPLIT : E_ROCK);
            if (e) { e->x = FP(i * step + (step - 16) / 2); e->y = FP(-16 - (i & 1) * 8); e->vx = 0; e->vy = (166 + imin(128, t / 3)) * enemy_spd() >> 8; }
        }
        note("ASTEROID WALL", C_ORANGE);
    } else if (k == 2) {   // Simultaneous Dart ambush from both flanks
        int n = t >= 200 ? 4 : 3;
        for (int i = 0; i < n; i++) {
            Enemy *e = spawn_enemy(E_DART);
            if (e) {
                e->sx = (s16)(i & 1 ? W + 2 : -18); e->sy = (s16)(14 + i * 14);
                e->x = FP(e->sx); e->y = FP(e->sy);
                pick_dart_hover(22 + (W - 60) * (i * 2 + 1) / (n * 2), 16 + (i & 1) * 22, &e->hx, &e->hy);
                int dx = e->hx - e->sx, dy = e->hy - e->sy, len = (int)isqrt((u32)(dx * dx + dy * dy));
                if (len < 1) len = 1;
                e->nx = (s16)(-dy * 256 / len); e->ny = (s16)(dx * 256 / len);
            }
        }
        note("DART AMBUSH", C_RED);
    } else {   // Escort convoy: 1 Elite Drone flanked by 2 Shield Drones
        Enemy *lead = spawn_enemy(E_DRONE);
        if (lead) {
            lead->elite = 1; lead->hp = (s32)((s64)imax(16, (2 + t / 70) * 7) * 256 * hp_scale() >> 8);
            lead->x = FP(W / 2 - 8); lead->y = FP(-18);
            for (int d = -1; d <= 1; d += 2) {
                Enemy *g = spawn_enemy(E_SHIELD);
                if (g) { g->x = FP(W / 2 - 8 + d * 24); g->y = FP(-28); }
            }
        }
        note("ELITE CONVOY", C_GOLD);
    }
}
// Which boss comes next: Mothership and Hive Queen take turns; in endless every third boss is another Dreadnought.
static int next_boss_kind(void) { return R.endless && R.endless_bosses % 3 == 2 ? K_DREAD : R.bossesSpawned % 2 ? K_HIVE : K_MOTHER; }
static void spawn_final(void);
static void spawn_boss(void) {
    int kind = next_boss_kind();
    if (R.endless) R.endless_bosses++;
    if (kind == K_DREAD) { spawn_final(); return; }
    Enemy *e = &R.en[BOSS_SLOT];
    u8 g = e->gen; memset(e, 0, sizeof *e);
    R.bossesSpawned++;
    R.boss_kind = kind;
    R.boss_maxhp = (s32)imin64((s64)(320 * 256 * (10 + 16 * (R.bossesSpawned - 1)) / 10) * hp_scale() >> 8, 1000000000);
    if (R.endless) R.boss_maxhp = (s32)imin64((s64)R.boss_maxhp * 3 / 2, 1000000000);
    e->on = 1; e->type = E_BOSS; e->gen = (u8)(g + 1); e->s = 32;
    e->x = FP(W / 2 - 16); e->y = FP(-34); e->hp = R.boss_maxhp;
    R.boss_t = 0; R.boss_t0 = -1; R.bossHit = 0; hud_dirty = 1;
    R.boss_blink = 0; R.boss_hx = W / 2 - 16; R.boss_hy = 18; R.boss_guards = 0;
    mus_pos[1] = 0;
}
static void spawn_final(void) {
    Enemy *e = &R.en[BOSS_SLOT];
    u8 g = e->gen; memset(e, 0, sizeof *e);
    R.final_spawned = 1; R.boss_kind = K_DREAD; R.boss_ph = 1; R.boss_blink = 0; R.boss_guards = 0;
    R.boss_maxhp = (s32)imin64((s64)8500 * hp_scale() * (R.threat >= 9 ? 3 : 2) / 2, 1000000000);
    e->on = 1; e->type = E_BOSS; e->gen = (u8)(g + 1); e->s = 48;
    e->x = FP(W / 2 - 24); e->y = FP(-50); e->hp = R.boss_maxhp;
    R.boss_t = 0; R.boss_t0 = -1; R.bossHit = 0; hud_dirty = 1;
    mus_pos[1] = 0;
}
static void boss_drone(int x, int y, int k) {
    Enemy *d = new_enemy(E_DRONE, 16);
    if (!d) return;
    d->x = FP(x - 8 + (k - 1) * 14); d->y = FP(y - 4); d->vx = (k - 1) * 128; d->vy = 154;
    d->hp = (2 + (s32)secs() / 70) * hp_scale();
}
static void update_boss(Enemy *e) {
    int t = ++R.boss_t;
    if (R.boss_kind == K_DREAD) {
        if (R.boss_t0 < 0) { if (e->y < FP(10)) { e->y += 102; return; } R.boss_t0 = t; }
        s32 f = e->hp * 100 / R.boss_maxhp;
        int ph = f > 66 ? 1 : f > 33 ? 2 : 3;
        if (ph != R.boss_ph) { R.boss_ph = ph; R.shake = 18; R.hitstop = imax(R.hitstop, 3); e->flash = 16; sfx_warn(); hud_dirty = 1; }
        e->x = FP(W / 2 - 24) + isin(((t - R.boss_t0) * (ph == 3 ? 91 : 75)) >> 8) * 90;
        int x = ecx(e), y = ecy(e) + 10;
        int ring_cd = ph == 3 ? 58 : ph == 2 ? 70 : 80;
        if (t % ring_cd == 0) {
            int n = ph == 3 ? 24 : ph == 2 ? 20 : 18, dir = ph == 3 && ((t / 58) & 1) ? -1 : 1;
            int a0 = dir * ((t * 1860) >> 8);
            for (int k = 0; k < n; k++) fire_eb(x, y, a0 + k * 256 / n, 282);
        }
        if (t % (ph == 1 ? 45 : ph == 2 ? 36 : 26) == 0) {
            static const s8 S5[5] = { -13, -6, 0, 6, 13 };
            aimed_shot(x, y, ph == 1 ? 512 : ph == 2 ? 538 : 576, S5, 5);
        }
        if (ph >= 2 && (ph == 3 ? t % 140 < 110 : t % 170 < 100) && t % 6 == 0) {
            int arms = ph == 3 ? 4 : 3, a = (t * 835) >> 8;
            for (int k = 0; k < arms; k++) fire_eb(x, y - 8, a + k * 256 / arms, 269);
        }
        if (ph >= 2 && t % (ph == 3 ? 150 : 200) == 0) {
            spawn_enemy(E_DART); spawn_enemy(E_DART);
            if (ph == 2) spawn_enemy(E_SHIELD);
        }
        return;
    }
    // sway is timed from arrival, so the boss starts it from the centre instead of jumping sideways
    if (R.boss_t0 < 0) { if (e->y < FP(18)) { e->y += 128; return; } R.boss_t0 = t; }
    int mt = t - R.boss_t0, rage = e->hp < R.boss_maxhp / 2;
    if (R.boss_kind == K_MOTHER) {
        e->x = FP(W / 2 - 16) + isin((mt * 95) >> 8) * 86;
        int x = ecx(e), y = ecy(e) + 6;
        if (t % (rage ? 70 : 100) == 0) {
            int n = rage ? 14 : 10, a0 = (t * 348) >> 8;
            for (int k = 0; k < n; k++) fire_eb(x, y, a0 + k * 256 / n, 282);
        }
        if (t % (rage ? 40 : 60) == 0) { static const s8 S3[3] = { -9, 0, 9 }; aimed_shot(x, y, 435, S3, 3); }
    } else {
        // Hive Queen: hides behind a ring of guard drones (she takes 40% less damage while any live), and every few
        // seconds blinks out (can't be hurt while faded) and reappears somewhere else. Sprays a spiral; births chasers in rage.
        if (R.boss_blink > 0) {
            if (--R.boss_blink == 20) { R.boss_hx = 18 + rnd(W - 68); R.boss_hy = 12 + rnd(28); }
        } else if (mt % (rage ? 200 : 280) == 140) R.boss_blink = 40;
        e->x = FP(clamp(R.boss_hx + (isin((mt * 109) >> 8) * 26 >> 8), 2, W - 34));
        e->y = FP(R.boss_hy) + isin((mt * 232) >> 8) * 8;
        int x = ecx(e), y = ecy(e) + 6, g = 0;
        if (!R.boss_blink && t % 210 < 120 && t % 6 == 0) {
            int arms = rage ? 3 : 2, a = (t * 939) >> 8;
            for (int k = 0; k < arms; k++) fire_eb(x, y, a + k * 256 / arms, 269);
        }
        for (int i = 0; i < BOSS_SLOT; i++) if (R.en[i].on && R.en[i].guard) g++;
        R.boss_guards = g;
        if ((mt == 1 || t % (rage ? 300 : 420) == 0) && g < 4) for (int k = g; k < 4; k++) {
            Enemy *d = new_enemy(E_DRONE, 16);
            if (!d) break;
            d->guard = 1; d->ga = (u8)(k * 64 + t); d->x = FP(x - 8); d->y = FP(y - 8);
            d->hp = (8 + (s32)secs() / 15) * hp_scale();
        }
        if (rage && t % 180 == 0) for (int k = 0; k < 3; k += 2) boss_drone(x, y, k);
    }
}

// ---------------------------------------------------------------- level up, missions, relics
static void add_xp(int n) {
    R.xp += n * R.xpmul * (R.sector == 6 ? 200 : 100) >> 8;
    while (R.xp >= R.need) {
        R.xp -= R.need; R.lv++; R.pending++;
        R.need = (5 + R.lv * 4 + R.lv * R.lv * 35 / 100) * 100;
    }
    hud_dirty = 1;
}
static int run_evos(void) { int n = 0; for (int k = 0; k < 12; k++) n += R.evo[k]; return n; }
static int mission_met(int m) {
    u32 s = secs();
    switch (m) {
    case MI_FIRST: return s >= 60;
    case MI_VETERAN: return R.lv >= 10;
    case MI_HOLD: return s >= 180;
    case MI_SLAYER: return R.bossKills >= 1;
    case MI_EVOLVED: return run_evos() >= 1;
    case MI_ARSENAL: return weapons_held() >= 4;
    case MI_STREAK: return R.bestStreak >= 50;
    case MI_UNTOUCH: return R.cleanBoss;
    case MI_EXTERMIN: return R.kills >= 500;
    case MI_MARATHON: return s >= 270;
    case MI_ROLLER: return R.score >= 50000;
    case MI_COLLECTOR: return popcount(sv.evos) >= 8;
    case MI_VICTOR: return R.won;
    case MI_HARDENED: return R.won && R.threat >= 5;
    case MI_BEYOND: return s >= 900;
    }
    return 0;
}
static void check_missions(void) {
    int any = 0;
    for (int m = 0; m < MISSION_N; m++) if (!(sv.missions >> m & 1) && mission_met(m)) {
        sv.missions |= 1u << m; sv.scrap += MISSIONS[m].reward; any = 1;
        R.done[R.ndone++] = (u8)m;
        if (R.nbanner < 4) { R.banner_m[R.nbanner] = (u8)m; R.banner_t[R.nbanner] = 200; R.nbanner++; }
    }
    if (any) { write_save(); sfx_mission(); }
}
static void add_ult(int n) {
    if (R.ultT > 0) return;
    int fl = flow_tier();
    int v = has_relic(9) ? n * 3 / 2 : n;
    if (fl == 2) v = v * 7 / 5; else if (fl == 1) v = v * 6 / 5;
    R.ult = imin(1000, R.ult + v);
}
static void on_graze(int big) {
    R.graze++; R.grazeFlash = 8;
    add_ult(big ? 60 : 25);
    R.score += pts(big ? 75 : 25, streak_mul2());
    sfx_graze();
    if (big || R.graze % 10 == 0) note(big ? "DART GRAZE!" : "GRAZE!", C_CYAN);
    hud_dirty = 1;
}
static void add_relic(int k) {
    R.relics[R.nrel++] = (u8)k; R.has |= (u16)(1 << k);
    if (k == 1) { R.maxhp = 1; R.hp = 1; }
    if (k == 4) R.xpmul = R.xpmul * 5 / 4;
    if (k == 8) R.rerolls += 2;
    hud_dirty = 1;
}

// ---------------------------------------------------------------- combat
static void end_run(void);
static void kill_enemy(Enemy *e, int src) {
    int ex = e->x >> 8, ey = e->y >> 8, cx = ecx(e), cy = ecy(e);
    e->on = 0; R.kills++;
    hud_dirty = 1;
    int dk = e->type == E_BOSS ? R.boss_kind : e->type;
    R.ek[dk]++;
    if (src < UP_N) R.wk[src]++;
    if (src == U_WAKE && R.L[U_WAKE] >= 5) add_blast(cx, cy, 18 * amp() >> 8, F8(2), U_WAKE, 0, 0);
    if (e->frozenT > 0 && R.evo[9]) add_blast(cx, cy, 22 * amp() >> 8, F8(3), U_CRYO, 50, 0);
    R.streak++; if (R.streak > R.bestStreak) R.bestStreak = R.streak;
    add_ult(e->type == E_BOSS ? 250 : e->elite ? 80 : e->affix ? 20 : 5);
    if (has_relic(0) && ++R.vamp >= 40) { R.vamp = 0; if (R.hp < R.maxhp) { R.hp++; note("+1 HP", C_CYAN); } }
    int sm = streak_mul2();
    if (e->type == E_BOSS && R.boss_kind == K_DREAD && !R.endless) {
        for (int i = 0; i < 14; i++) spawn_boom_t(ex + rnd(44) - 6, ey + rnd(44) - 6, 16 + rnd(30));
        for (int i = 0; i < 20; i++) spawn_gem(FP(ex + rnd(40)), FP(ey + rnd(40)), 1);
        for (int i = 0; i < 20; i++) spawn_pickup(R.bits, MAX_BITS, FP(ex + rnd(40)), FP(ey + rnd(40)));
        spawn_pickup(R.caches, MAX_CACHES, FP(ex + 16), FP(ey + 16));
        R.score += pts(10000, sm); R.shake = 40; R.hitstop = 5; R.bossKills++;
        memset(R.eb, 0, sizeof R.eb);
        if (!R.bossHit) R.cleanBoss = 1;
        R.won = 1; R.victoryT = 120; R.pending += R.invest; R.invest = 0;
        R.scrap += 150 * (4 + R.threat) / 4;
        sv.wins++;
        R.unlocked = R.threat >= sv.threat_max && R.threat < 10;
        if (R.unlocked) sv.threat_max = (u8)(R.threat + 1);
        write_save(); sfx_bossdie(); sfx_victory();
        return;
    }
    if (e->type == E_BOSS) {
        for (int i = 0; i < 9; i++) spawn_boom_t(ex + rnd(28) - 6, ey + rnd(28) - 6, 16 + rnd(14));
        for (int i = 0; i < 12; i++) spawn_gem(FP(ex + rnd(28)), FP(ey + rnd(28)), 1);
        for (int i = 0; i < 15; i++) spawn_pickup(R.bits, MAX_BITS, FP(ex + rnd(28)), FP(ey + rnd(28)));
        spawn_pickup(R.crates, MAX_CRATES, FP(ex + 8), FP(ey + 8));
        spawn_pickup(R.caches, MAX_CACHES, FP(ex + 8), FP(ey + 20));
        R.score += pts(1000, sm); R.shake = 26; R.hitstop = 5; R.bossKills++;
        memset(R.eb, 0, sizeof R.eb);
        if (!R.bossHit) R.cleanBoss = 1;
        if (has_relic(8)) R.rerolls++;
        if (R.invest) { R.pending += R.invest; R.invest = 0; note("INVESTMENT PAYS OFF", C_CYAN); }
        R.boss_guards = 0; R.boss_blink = 0;
        // Main run: bosses keep to their slots (1:30, 3:00) but come at least 45 s apart; endless: one every 1:30 after a kill.
        R.next_boss = R.endless ? R.frames + R.boss_every : (u32)imax((int)R.frames + 45 * 60, (R.bossesSpawned + 1) * (int)R.boss_every);
        sfx_bossdie();
        return;
    }
    spawn_boom(cx - 8, cy - 8);
    int big = e->type == E_IRON || e->elite || e->type == E_TURRET || e->type == E_SHIELD;
    spawn_gem(FP(cx - 4), FP(cy - 4), big);
    static const u8 SCRAP_CHANCE[8] = { 6, 60, 10, 2, 15, 25, 15, 70 };
    static const u8 POINTS[8] = { 10, 50, 20, 5, 15, 30, 25, 60 };
    if (e->elite) {
        spawn_pickup(R.crates, MAX_CRATES, e->x, e->y);
        for (int i = 0; i < 5; i++) spawn_pickup(R.bits, MAX_BITS, FP(ex + rnd(14)), FP(ey + rnd(14)));
        R.shake = imax(R.shake, 8); R.hitstop = imax(R.hitstop, 2);
        int first_rel = !R.earlyRelic && R.nrel == 0;
        if ((first_rel || rnd(100) < 8) && R.nrel < 6) { spawn_pickup(R.caches, MAX_CACHES, FP(ex + 6), FP(ey - 10)); R.earlyRelic = 1; }
    } else if (rnd(100) < SCRAP_CHANCE[e->type]) spawn_pickup(R.bits, MAX_BITS, FP(cx - 4), FP(cy - 4));
    if (e->type == E_SPLIT || (e->affix == AF_SPLITTING && e->type != E_SHARD)) for (int d = -1; d <= 1; d += 2) {
        Enemy *s = new_enemy(E_SHARD, 8);
        if (!s) break;
        s->x = FP(ex + 4 + d * 3); s->y = FP(ey + 4);
        if (e->type == E_SPLIT) { s->vx = d * 230; s->vy = imax(154, e->vy) + 77; s->hp = (1 + (s32)secs() / 120) * 256; }
        else { s->vx = d * 282; s->vy = 205; s->hp = (1 + (s32)secs() / 120) * hp_scale(); }
    }
    if (e->affix == AF_VOLATILE) add_blast(cx, cy, 30, 0, SRC_RAM, 0, 1);
    if (has_relic(2) && rnd(100) < 25) add_blast(cx, cy, 24, F8(6), SRC_RELIC, 0, 0);
    if (secs() >= 60 && !R.powerup.on && (rnd(1000) < 8 || (e->elite && rnd(100) < 35))) {
        Pickup *p = &R.powerup; p->on = 1; p->x = FP(cx - 4); p->y = FP(cy - 4); p->k = (u8)rnd(4); p->t = 0;
    }
    u32 pts_ = e->elite ? 200 : POINTS[e->type];
    if (e->affix) pts_ = pts_ * 3 / 2;
    R.score += pts(pts_, sm);
    sfx_boom();
}
// Damage is 8.8 fixed point; Firepower, ship, relics, Overdrive and mastery all multiply it.
IWRAM_CODE static void damage(Enemy *e, s32 d, int src) {
    if (!e->on || immune(e)) return;
    s32 dealt = d * R.dmgnow >> 8;
    if (src < UP_N) dealt = dealt * R.mb[src] >> 8;
    if (e->frozenT > 0) { if (src == U_ZAP) dealt *= 2; else if (R.L[U_CRYO] >= 5) dealt = dealt * 5 >> 2; }
    if (src == U_MINES || src == U_NOVA) {
        int ex = ecx(e), ey = ecy(e);
        for (int i = 0; i < MAX_VORT; i++) if (R.vort[i].on) {
            int dx = ex - (R.vort[i].x >> 8), dy = ey - (R.vort[i].y >> 8), rr = R.vort[i].R >> 8;
            if (dx * dx + dy * dy < rr * rr) { dealt = dealt * 346 >> 8; break; }
        }
    }
    if (e->type == E_BOSS && R.boss_kind == K_HIVE && R.boss_guards) dealt = dealt * 154 >> 8;   // brood shield
    if (e->affix == AF_REFLECT && (src == U_BLASTER || src == U_REAR || src == U_WING) && rnd(100) < 15)
        aimed_shot(ecx(e), ecy(e), 410, SPREAD1, 1);
    R.dmgBy[src] += dealt;
    if (e->shield > 0) { s32 a = e->shield < dealt ? e->shield : dealt; e->shield -= a; dealt -= a; e->sflash = 6; }
    if (dealt <= 0) return;
    e->hp -= dealt; e->flash = 4;
    if (e->type == E_BOSS) hud_dirty = 1;
    if (e->hp <= 0) kill_enemy(e, src);
}
static void fire_shot(s32 x, s32 y, s32 vx, s32 vy, s32 d, int src, int spr, int pierce) {
    for (int i = 0; i < MAX_SHOTS; i++) if (!R.shots[i].on) {
        Shot *s = &R.shots[i];
        s->on = 1; s->x = x; s->y = y; s->vx = vx; s->vy = vy; s->d = d; s->src = (u8)src; s->spr = (u8)spr; s->ang = (u8)(spr >> 8);
        s->pierce = (s8)pierce; s->nhit = 0;
        return;
    }
}
enum { SPR_BULLET, SPR_LASER, SPR_AIM };
#define MISSILE_TURN 48         // 3 of 256 steps per frame
#define MISSILE_SPD_MAX 820     // 3.2 px per frame
static int target_ok(Missile *m) { return m->tgt >= 0 && R.en[m->tgt].on && R.en[m->tgt].gen == m->tgen && !immune(&R.en[m->tgt]); }
// Nearest enemy, skipping `skip`, preferring ones no other missile has locked.
IWRAM_CODE static void lock_target(Missile *m, int skip) {
    u64 locked = 0;
    for (int k = 0; k < MAX_MISS; k++) if (&R.miss[k] != m && R.miss[k].on && R.miss[k].tgt >= 0) locked |= 1ull << R.miss[k].tgt;
    int best = -1; s32 bd = 0x7FFFFFFF;
    s32 mx = m->x >> 8, my = m->y >> 8;
    for (int i = 0; i < MAX_EN; i++) if (R.en[i].on && i != skip && !immune(&R.en[i])) {
        s32 dx = ecx(&R.en[i]) - mx, dy = ecy(&R.en[i]) - my;
        s32 d = dx * dx + dy * dy;
        if (locked & (1ull << i)) d += 4000;
        if (d < bd) { bd = d; best = i; }
    }
    if (best < 0 && skip >= 0 && R.en[skip].on) best = skip;   // only the missed one left: loop back
    m->tgt = best; m->tgen = best >= 0 ? R.en[best].gen : 0;
    m->best = 0x7FFFFFFF; m->recede = 0;
}
static void fire_missile(int x, int y, int ang, int spd, int life, int ult) {
    for (int i = 0; i < MAX_MISS; i++) if (!R.miss[i].on) {
        Missile *m = &R.miss[i];
        m->on = 1; m->life = (u16)life; m->x = FP(x); m->y = FP(y); m->ult = (u8)ult;
        m->ang = (ang & 255) << 4; m->spd = spd;
        lock_target(m, -1);
        return;
    }
}
// Chain Zap: lightning jumps from the ship to the nearest enemy, then on to its neighbours.
static void add_bolt(int x1, int y1, int x2, int y2) {
    for (int i = 0; i < MAX_BOLTS; i++) if (!R.bolts[i].t) {
        Bolt *b = &R.bolts[i]; b->t = 9; b->x1 = (s16)x1; b->y1 = (s16)y1; b->x2 = (s16)x2; b->y2 = (s16)y2; return;
    }
}
static void chain_zap(int jumps, s32 dmg) {
    u8 hit[8]; int nh = 0;
    int x = (R.px >> 8) + 8, y = (R.py >> 8) + 4;
    for (int j = 0; j < jumps; j++) {
        int best = -1; s32 bd = j == 0 ? 110 * 110 : 64 * 64;
        for (int i = 0; i < MAX_EN; i++) {
            Enemy *e = &R.en[i];
            if (!e->on || immune(e)) continue;
            int seen = 0; for (int q = 0; q < nh; q++) if (hit[q] == i) seen = 1;
            if (seen) continue;
            s32 dx = ecx(e) - x, dy = ecy(e) - y, d = dx * dx + dy * dy;
            if (d < bd) { bd = d; best = i; }
        }
        if (best < 0) break;
        add_bolt(x, y, ecx(&R.en[best]), ecy(&R.en[best]));
        x = ecx(&R.en[best]); y = ecy(&R.en[best]); hit[nh++] = (u8)best;
    }
    for (int q = 0; q < nh; q++) damage(&R.en[hit[q]], dmg, U_ZAP);
    if (nh) sfx_zap();
}
static void detonate(Mine *m) {
    m->on = 0;
    int mx = m->x >> 8, my = m->y >> 8, r = m->r >> 8;
    for (int i = 0; i < MAX_EN; i++) {
        Enemy *e = &R.en[i];
        if (!e->on) continue;
        s32 dx = ecx(e) - mx, dy = ecy(e) - my, rr = r + e->s / 2;
        if (dx * dx + dy * dy < rr * rr) damage(e, m->d, U_MINES);
    }
    int n = r > 36 ? 4 : 2;
    for (int k = 0; k < n; k++) spawn_boom_t(mx - 8 + rnd(r) - r / 2, my - 8 + rnd(r) - r / 2, 14);
    R.shake = imax(R.shake, 3); sfx_boom();
}
static int orb_count(void) { return R.evo[2] ? 6 : imin(4, R.L[U_ORBIT]); }
static void orb_pos(int i, int *ox, int *oy) {
    int n = orb_count();
    int r = R.evo[2] ? 38 : R.L[U_ORBIT] >= 5 ? 34 : 26;
    int a = R.orbA + i * 256 / n;
    *ox = (R.px >> 8) + 4 + (icos(a) * r >> 8);
    *oy = (R.py >> 8) + 4 + (isin(a) * r >> 8);
}
// Nearest live enemy to the ship (optionally weighting ones beside/behind); returns its angle or `dflt`.
static int aim_nearest(int dflt, int rear, int skip_boss) {
    int pcx = (R.px >> 8) + 8, pcy = (R.py >> 8) + 8, best = dflt; s32 bd = 0x7FFFFFFF;
    for (int i = 0; i < MAX_EN; i++) {
        Enemy *e = &R.en[i];
        if (!e->on || immune(e) || (skip_boss && (e->type == E_BOSS || (e->y >> 8) <= 0))) continue;
        s32 dx = ecx(e) - pcx, dy = ecy(e) - pcy, d = dx * dx + dy * dy;
        if (rear && ecy(e) > (R.py >> 8) - 6) d >>= 2;
        if (d < bd) { bd = d; best = iatan2(dy, dx); }
    }
    return best;
}

// ---------------------------------------------------------------- weapons
static void update_weapons(void) {
    int sx = R.px >> 8, sy = R.py >> 8, pcx = sx + 8, pcy = sy + 8;
    // Blaster (evolves into the Pulse Laser)
    int bl = R.L[U_BLASTER];
    if (bl && --R.cdB <= 0) {
        int laser = R.evo[0];
        R.cdB = cd_scale(laser ? 7 : bl >= 4 ? 9 : bl >= 2 ? 12 : 16);
        s32 vy = laser ? -FP(6) : -FP(5), d = laser ? F8(3) : F8(2);
        int spr = laser ? SPR_LASER : SPR_BULLET, pr = laser ? 3 : 0;
        if (bl >= 3) { fire_shot(R.px + FP(1), R.py - FP(4), 0, vy, d, U_BLASTER, spr, pr); fire_shot(R.px + FP(7), R.py - FP(4), 0, vy, d, U_BLASTER, spr, pr); }
        else fire_shot(R.px + FP(4), R.py - FP(6), 0, vy, d, U_BLASTER, spr, pr);
        if (bl >= 5) { fire_shot(R.px, R.py, -FP(1), vy, d, U_BLASTER, spr, pr); fire_shot(R.px + FP(8), R.py, FP(1), vy, d, U_BLASTER, spr, pr); }
        sfx_shot();
    }
    // Rear Gun (evolves into Afterburner): aims at the nearest enemy, preferring ones beside or behind
    int rl = R.L[U_REAR];
    if (rl && --R.cdR <= 0) {
        int ab = R.evo[5];
        R.cdR = cd_scale(ab ? 9 : rl >= 2 ? 14 : 18);
        s32 d = ab ? F8(2.5) : rl >= 4 ? F8(1.75) : F8(1.25);
        int a0 = aim_nearest(64, 1, 0);
        static const s8 FAN5[5] = { -20, -10, 0, 10, 20 }, FAN3[3] = { -12, 0, 12 };
        const s8 *fan = ab || rl >= 5 ? FAN5 : rl >= 3 ? FAN3 : SPREAD1;
        int n = ab || rl >= 5 ? 5 : rl >= 3 ? 3 : 1;
        for (int i = 0; i < n; i++) {
            int a = a0 + fan[i];
            fire_shot(FP(sx + 4) + icos(a) * 6 - FP(4), FP(sy + 4) + isin(a) * 6 - FP(4), icos(a) * 5, isin(a) * 5, d, U_REAR,
                      SPR_AIM | (a & 255) << 8, ab ? 2 : 0);
        }
        sfx_shot();
    }
    // Missiles (evolve into Swarm): finite fuel lifespan scaled by Fuel Cell (dur)
    int ml = R.L[U_MISSILE];
    if (ml && --R.cdM <= 0) {
        int sw = R.evo[1], life = (int)(75 * dur() >> 8);
        R.cdM = cd_scale(sw ? 42 : ml >= 2 ? 55 : 80);
        int count = sw ? 5 : ml >= 5 ? 3 : ml >= 3 ? 2 : 1, step = sw ? 14 : 20;
        for (int i = 0; i < count; i++) fire_missile(sx + 8, sy + 4, 192 + (count == 1 ? 0 : (i * 2 - (count - 1)) * step), 384, life, 0);
        sfx_missile();
    }
    // Nova (evolves into Supernova)
    int nl = R.L[U_NOVA];
    if (nl && --R.cdN <= 0) {
        int sn = R.evo[3];
        R.cdN = cd_scale(sn ? 75 : nl >= 4 ? 120 : 170);
        int r = 30 + nl * 7 + (nl >= 5 ? 14 : 0);
        if (sn) r = r * 145 / 100;
        R.novaR = r = r * amp() >> 8;
        s32 dmg = F8(3 + nl + (nl >= 3 ? 2 : 0) + (sn ? 6 : 0));
        for (int i = 0; i < MAX_EN; i++) if (R.en[i].on) {
            Enemy *e = &R.en[i];
            int rr = r + e->s / 2 - 8;
            s32 dx = ecx(e) - pcx, dy = ecy(e) - pcy;
            if (dx * dx + dy * dy < rr * rr) damage(e, dmg, U_NOVA);
        }
        R.novaT = 14;
        if (sn) R.shake = imax(R.shake, 4);
        sfx_nova();
    }
    if (R.novaT) R.novaT--;
    R.orbA += R.evo[2] ? 6 : R.L[U_ORBIT] >= 5 ? 5 : 3;
    // Chain Zap (evolves into Tempest)
    int cl = R.L[U_ZAP];
    if (cl && --R.cdC <= 0) {
        int tp = R.evo[4];
        static const u8 JUMPS[5] = { 3, 3, 4, 4, 6 };
        R.cdC = cd_scale(tp ? 30 : cl >= 2 ? 62 : 75);
        chain_zap(tp ? 8 : JUMPS[cl - 1], F8(tp ? 7 : cl >= 4 ? 5 : 3));
    }
    // Mines (evolve into Minefield): lobbed toward the nearest enemy, sliding to a stop on its path
    int mn = R.L[U_MINES];
    if (mn && --R.cdMine <= 0) {
        int mf = R.evo[6];
        R.cdMine = cd_scale(mf ? 40 : mn >= 2 ? 70 : 90);
        s32 r = (mf ? 44 : mn >= 5 ? 38 : mn >= 3 ? 32 : 26) * amp(), d = F8(mf ? 16 : mn >= 4 ? 12 : 8);
        int a0 = aim_nearest(192, 0, 0);
        int twin = mf || mn >= 5;
        for (int k = 0; k < (twin ? 2 : 1); k++) {
            int dx = twin ? (k ? 7 : -7) : 0;
            for (int i = 0; i < MAX_MINES; i++) if (!R.mines[i].on) {
                Mine *m = &R.mines[i];
                m->on = 1; m->x = FP(pcx + dx); m->y = FP(sy + 6); m->vx = icos(a0) * 3; m->vy = isin(a0) * 3;
                m->t = 0; m->life = (s16)(420 * dur() >> 8); m->r = r; m->d = d;
                break;
            }
        }
    }
    // Wingmen (evolve into Squadron)
    int wl = R.L[U_WING];
    static const u8 NW[5] = { 1, 1, 2, 2, 3 };
    static const s8 SLOT[4][2] = { { -16, 8 }, { 16, 8 }, { 0, 18 }, { -26, 16 } };
    int nw = R.evo[7] ? 4 : wl ? NW[wl - 1] : 0;
    while (R.nw < nw) { R.wx[R.nw] = R.px; R.wy[R.nw] = R.py + FP(10); R.nw++; }
    R.nw = nw;
    for (int i = 0; i < nw; i++) {
        R.wx[i] += (R.px + FP(SLOT[i][0] + 4) - R.wx[i]) * 38 >> 8;
        R.wy[i] += (R.py + FP(SLOT[i][1] + 4) - R.wy[i]) * 38 >> 8;
    }
    if (nw && --R.cdW <= 0) {
        int sq = R.evo[7];
        R.cdW = cd_scale(sq ? 9 : wl >= 2 ? 13 : 18);
        for (int i = 0; i < nw; i++)
            fire_shot(R.wx[i] - FP(4), R.wy[i] - FP(10), 0, -FP(5), sq ? F8(3.5) : wl >= 4 ? F8(3) : F8(2), U_WING, SPR_BULLET, sq ? 1 : 0);
    }
    // Plasma Wake (evolves into Solar Wake): burning trail; moving faster makes hotter fire
    int moved = ilen(R.px - R.lpx, R.py - R.lpy);   // 8.8 px this frame
    R.lpx = R.px; R.lpy = R.py;
    int pw = R.L[U_WAKE];
    if (pw && (R.frames % 5 == 0 || R.dashT > 0)) {
        int sw = R.evo[8];
        for (int i = 0; i < MAX_WAKE; i++) if (!R.wake[i].on) {
            Wake *p = &R.wake[i];
            p->on = 1; p->x = (s16)pcx; p->y = (s16)(sy + 14);
            p->life = p->t = (s16)((sw ? 110 : pw >= 3 ? 65 : 40) * dur() >> 8);
            p->r = (s16)((sw ? 11 : pw >= 4 ? 9 : 6) * amp() >> 8);
            s32 heat = imin(512, 128 + moved * 256 / 384);        // min(2, .5 + moved / 1.5)
            p->d = (sw ? F8(2) : F8(1.2)) * (pw >= 2 ? 5 : 4) / 4 * heat >> 8;
            break;
        }
    }
    int nwake = 0;
    for (int i = 0; i < MAX_WAKE; i++) if (R.wake[i].on && --R.wake[i].t <= 0) R.wake[i].on = 0; else if (R.wake[i].on) nwake++;
    if (nwake) for (int k = 0; k < MAX_EN; k++) {
        Enemy *e = &R.en[k];
        if (!e->on) continue;
        if (e->wakecd) { e->wakecd--; continue; }
        int ex = ecx(e), ey = ecy(e);
        for (int i = 0; i < MAX_WAKE; i++) if (R.wake[i].on) {
            Wake *p = &R.wake[i];
            int rr = p->r + e->s / 2, dx = ex - p->x, dy = ey - p->y;
            if (dx * dx + dy * dy < rr * rr) { e->wakecd = R.evo[8] ? 10 : 15; e->burnT = 120; damage(e, p->d, U_WAKE); break; }
        }
    }
    // Cryo Beam (evolves into Absolute Zero): slows, stacks into a freeze
    int cb = R.L[U_CRYO];
    if (cb && --R.cdCryo <= 0) {
        int az = R.evo[9], range = 100 * amp() >> 8, want = az ? 3 : cb >= 4 ? 2 : 1;
        R.cdCryo = cd_scale(az ? 10 : 14);
        int pick[3]; s32 pd[3]; int np = 0;
        for (int i = 0; i < MAX_EN; i++) {
            Enemy *e = &R.en[i];
            if (!e->on || immune(e) || (e->y >> 8) <= -8) continue;
            s32 dx = ecx(e) - pcx, dy = ecy(e) - pcy, d = dx * dx + dy * dy;
            if (d >= range * range) continue;
            int j = np < want ? np++ : want;      // insertion into the sorted top list
            if (j == want) { if (d >= pd[want - 1]) continue; j = want - 1; }
            while (j > 0 && pd[j - 1] > d) { pd[j] = pd[j - 1]; pick[j] = pick[j - 1]; j--; }
            pd[j] = d; pick[j] = i;
        }
        for (int q = 0; q < np; q++) {
            Enemy *e = &R.en[pick[q]];
            Beam *b = &R.beams[q]; b->on = 1; b->idx = (u8)pick[q]; b->gen = e->gen; b->t = 10;
            if (e->type != E_BOSS) {
                e->slowT = (s16)(90 * dur() >> 8); e->slowk = cb >= 2 ? 90 : 128;
                if (cb >= 3 && e->frozenT <= 0 && ++e->frost >= (az ? 2 : 3)) { e->frost = 0; e->frozenT = (s16)(60 * dur() >> 8); }
            }
            damage(e, (az ? F8(2.2) : F8(1.2)) + cb * F8(0.2), U_CRYO);
        }
    }
    for (int q = 0; q < 3; q++) {
        Beam *b = &R.beams[q];
        if (b->on && (--b->t == 0 || !R.en[b->idx].on || R.en[b->idx].gen != b->gen)) b->on = 0;
    }
    // Vortex (evolves into Event Horizon): pulls enemies into a clump
    int vl = R.L[U_VORTEX];
    if (vl && R.evo[10]) {   // Event Horizon: one field that rides ahead of the ship and pulses
        Vort *v = 0;
        for (int i = 0; i < MAX_VORT; i++) if (R.vort[i].on && R.vort[i].follow) v = &R.vort[i];
        if (!v) {
            for (int i = 0; i < MAX_VORT; i++) R.vort[i].on = 0;
            v = &R.vort[0]; memset(v, 0, sizeof *v); v->on = 1; v->follow = 1; v->x = FP(pcx); v->y = FP(sy - 50); v->life = -1;
        }
        v->x += (FP(pcx) - v->x) * 26 >> 8; v->y += (FP(imax(24, sy - 50)) - v->y) * 26 >> 8; v->R = 64 * amp();
        if (--R.cdVort <= 0) {
            R.cdVort = cd_scale(240);
            add_blast(v->x >> 8, v->y >> 8, 36 * amp() >> 8, F8(10), U_VORTEX, 0, 0);
            R.shake = imax(R.shake, 4); sfx_boom();
        }
    } else if (vl && --R.cdVort <= 0) {
        R.cdVort = cd_scale(vl >= 2 ? 260 : 300);
        int tx = pcx, ty = sy - 50; s32 bd = 0x7FFFFFFF;   // thrown at the nearest enemy
        for (int i = 0; i < BOSS_SLOT; i++) {
            Enemy *e = &R.en[i];
            if (!e->on || (e->y >> 8) <= 0) continue;
            s32 dx = ecx(e) - pcx, dy = ecy(e) - pcy, d = dx * dx + dy * dy;
            if (d < bd) { bd = d; tx = ecx(e); ty = ecy(e); }
        }
        for (int i = 0; i < MAX_VORT; i++) if (!R.vort[i].on) {
            Vort *v = &R.vort[i]; memset(v, 0, sizeof *v);
            v->on = 1; v->x = FP(pcx); v->y = FP(sy + 4); v->tx = FP(tx); v->ty = FP(imax(16, ty));
            v->life = (s16)((vl >= 2 ? 180 : 120) * dur() >> 8); v->R = (vl >= 3 ? 55 : 40) * amp();
            break;
        }
    }
    for (int i = 0; i < MAX_VORT; i++) if (R.vort[i].on) {
        Vort *v = &R.vort[i];
        v->t++;
        if (!v->follow && v->t < 24) { v->x += (v->tx - v->x) * 38 >> 8; v->y += (v->ty - v->y) * 38 >> 8; }
        int core = R.evo[10] || vl >= 4, vx = v->x >> 8, vy = v->y >> 8, Rr = v->R >> 8;
        for (int k = 0; k < BOSS_SLOT; k++) {
            Enemy *e = &R.en[k];
            if (!e->on) continue;
            int dx = vx - ecx(e), dy = vy - ecy(e), d = ilen(dx, dy);
            if (d < Rr && d > 2) {
                s32 f = 282 * (Rr - d) / Rr + 64;   // 1.1 * (1 - d / R) + .25, in 8.8
                e->x += dx * f / d; e->y += dy * f / d;
            }
            if (core && d < 12 && R.frames % 10 == 0) damage(e, R.evo[10] ? F8(2.5) : F8(1.5), U_VORTEX);
        }
        if (R.evo[10]) for (int k = 0; k < MAX_EB; k++) if (R.eb[k].on) {
            EBullet *b = &R.eb[k];
            int dx = (b->x >> 8) - vx, dy = (b->y >> 8) - vy;
            if (dx * dx + dy * dy < Rr * Rr) { b->x -= (b->vx * R.ebspd >> 8) / 2; b->y -= (b->vy * R.ebspd >> 8) / 2; }
        }
        // Vortex pulls armed Mines into its core
        for (int k = 0; k < MAX_MINES; k++) if (R.mines[k].on && R.mines[k].t > 12) {
            Mine *m = &R.mines[k];
            int dx = vx - (m->x >> 8), dy = vy - (m->y >> 8), d = ilen(dx, dy);
            if (d < Rr && d > 4) { m->x += dx * 282 / d; m->y += dy * 282 / d; }
        }
        if (v->life >= 0 && v->t >= v->life) {
            v->on = 0;
            if (vl >= 5) { add_blast(vx, vy, Rr * 6 / 10, F8(10), U_VORTEX, 0, 0); R.shake = imax(R.shake, 4); sfx_boom(); }
        }
    }
    // Razor Disc (evolves into Sawstorm): saws that bounce off the screen edges and enemies
    int rd = R.L[U_DISC];
    if (rd) {
        int ss = R.evo[11], want = ss ? 3 : rd >= 3 ? 2 : 1;
        s32 spd = ss ? F8(3.6) : rd >= 4 ? F8(3.2) : F8(2.5);
        int bounces = ss || rd >= 5 ? -1 : rd >= 2 ? 5 : 3;
        s32 dd = ss ? F8(7) : rd >= 4 ? F8(5.5) : F8(4);
        int have = 0; for (int i = 0; i < 3; i++) have += R.discs[i].on;
        if (have < want && --R.cdDisc <= 0) {
            R.cdDisc = cd_scale(45);
            for (int i = 0; i < 3; i++) if (!R.discs[i].on) {
                Disc *c = &R.discs[i]; memset(c, 0, sizeof *c);
                c->on = 1; c->x = FP(pcx); c->y = FP(sy + 2); c->b = (s16)bounces;
                int a = 192 + rnd(66) - 33;
                c->vx = icos(a) * spd >> 8; c->vy = isin(a) * spd >> 8;
                break;
            }
        }
        int oxD[6], oyD[6], norbD = orb_count();
        for (int i = 0; i < norbD; i++) orb_pos(i, &oxD[i], &oyD[i]);
        for (int i = 0; i < 3; i++) if (R.discs[i].on) {
            Disc *c = &R.discs[i];
            c->t++; c->spin += c->charged ? 2 : 1;
            if (c->charged) c->charged--;
            for (int q = 0; q < norbD; q++) if (iabs(oxD[q] + 4 - (c->x >> 8)) < 11 && iabs(oyD[q] + 4 - (c->y >> 8)) < 11) { c->charged = 90; break; }
            s32 cspd = c->charged ? spd * 135 / 100 : spd, cdd = c->charged ? dd * 140 / 100 : dd;
            if (c->b >= 0 && bounces < 0) c->b = -1;   // upgraded mid-flight
            int back = ss && c->t % 180 > 150;         // Sawstorm discs fly home, slicing through everything
            if (back) {
                int dx = pcx - (c->x >> 8), dy = pcy - (c->y >> 8), d = imax(1, ilen(dx, dy));
                c->vx = dx * cspd * 6 / 5 / d; c->vy = dy * cspd * 6 / 5 / d;
                if (d < 10) { int a = 192 + rnd(66) - 33; c->vx = icos(a) * cspd >> 8; c->vy = isin(a) * cspd >> 8; c->t = 0; }
            } else {
                int v = imax(1, ilen(c->vx, c->vy));
                c->vx = c->vx * cspd / v; c->vy = c->vy * cspd / v;
            }
            c->x += c->vx; c->y += c->vy;
            int x = c->x >> 8, y = c->y >> 8;
            if (x < 4 || x > W - 4 || y < 4 || y > H - 4) {
                if (c->b != 0 && !back) {
                    if (x < 4 || x > W - 4) c->vx = -c->vx;
                    if (y < 4 || y > H - 4) c->vy = -c->vy;
                    c->x = FP(clamp(x, 4, W - 4)); c->y = FP(clamp(y, 4, H - 4));
                    if (c->b > 0) c->b--;
                } else if (x < -10 || x > W + 10 || y < -10 || y > H + 10) { c->on = 0; continue; }
            }
            for (int k = 0; k < MAX_EN; k++) {
                Enemy *e = &R.en[k];
                if (!e->on || immune(e) || e->disccd) continue;
                int h = e->s / 2 + 5;
                if (iabs(ecx(e) - x) < h && iabs(ecy(e) - y) < h) {
                    e->disccd = 12;
                    damage(e, cdd, U_DISC);
                    if (!back && c->b != 0) {
                        int dx = x - ecx(e), dy = y - ecy(e), d = imax(1, ilen(dx, dy));
                        c->vx = dx * cspd / d; c->vy = dy * cspd / d;
                        if (c->b > 0) c->b--;
                    }
                    break;
                }
            }
        }
    }
}

// Enemy hitboxes cached once per frame for the shot and missile loops.
static s16 hb_x[MAX_EN], hb_y[MAX_EN], hb_s[MAX_EN];
static u8 hb_i[MAX_EN];
IWRAM_CODE static void update_projectiles(void) {
    int nb = 0;
    for (int k = 0; k < MAX_EN; k++) if (R.en[k].on && !immune(&R.en[k])) {
        hb_x[nb] = (s16)(R.en[k].x >> 8); hb_y[nb] = (s16)(R.en[k].y >> 8); hb_s[nb] = R.en[k].s; hb_i[nb++] = (u8)k;
    }
    for (int i = 0; i < MAX_SHOTS; i++) if (R.shots[i].on) {
        Shot *s = &R.shots[i];
        s->x += s->vx; s->y += s->vy;
        if (s->y < FP(-8) || s->y > FP(H + 8) || s->x < FP(-8) || s->x > FP(W)) { s->on = 0; continue; }
        int sx = s->x >> 8, sy = s->y >> 8;
        for (int j = 0; j < nb; j++) {
            int ey = hb_y[j], es = hb_s[j];
            if (sy + 7 <= ey + 1 || sy >= ey + es - 1) continue;
            int ex = hb_x[j];
            if (sx + 6 <= ex + 1 || sx + 2 >= ex + es - 1) continue;
            int k = hb_i[j];
            if (!R.en[k].on) continue;
            int seen = 0;
            for (int q = 0; q < s->nhit; q++) if (s->hit[q] == k) seen = 1;
            if (seen) continue;
            damage(&R.en[k], s->d, s->src);
            if (s->pierce > 0) { s->pierce--; if (s->nhit < 3) s->hit[s->nhit++] = (u8)k; continue; }
            s->on = 0; break;
        }
    }
    s32 mdmg = R.evo[1] ? F8(8) : R.L[U_MISSILE] >= 4 ? F8(7) : F8(4);
    for (int i = 0; i < MAX_MISS; i++) if (R.miss[i].on) {
        Missile *m = &R.miss[i];
        int mx = m->x >> 8, my = m->y >> 8;
        if (--m->life == 0) { m->on = 0; spawn_boom_t(mx - 8, my - 8, 12); continue; }
        if (!target_ok(m)) lock_target(m, -1);              // target destroyed by something else
        if (m->tgt >= 0) {
            Enemy *t = &R.en[m->tgt];
            s32 dx = ecx(t) - mx, dy = ecy(t) - my;
            int a = (m->ang >> 4) & 255;
            s32 vx = icos(a), vy = isin(a);
            s32 cross = vx * dy - vy * dx, dot = vx * dx + vy * dy;
            if (!(dot > 0 && iabs(cross) * 16 < dot))         // not already lined up: turn toward it
                m->ang += cross >= 0 ? MISSILE_TURN : -MISSILE_TURN;
            // Missed: it got close, then the gap kept growing. Swing round to the next target.
            s32 d2 = dx * dx + dy * dy, near = 12 + t->s;
            if (d2 < m->best) { m->best = d2; m->recede = 0; }
            else if (m->best < near * near && ++m->recede > 6) lock_target(m, m->tgt);
        }
        m->ang &= 4095;
        if (m->spd < MISSILE_SPD_MAX) m->spd += 16;
        int a = m->ang >> 4;
        m->x += icos(a) * m->spd >> 8; m->y += isin(a) * m->spd >> 8;
        mx = m->x >> 8; my = m->y >> 8;
        if (mx < -40 || mx > W + 40 || my < -40 || my > H + 40) { m->on = 0; continue; }
        for (int j = 0; j < nb; j++) {
            int ex = hb_x[j], ey = hb_y[j], es = hb_s[j], k = hb_i[j];
            if (mx > ex - 1 && mx < ex + es + 1 && my > ey - 1 && my < ey + es + 1 && R.en[k].on) {
                m->on = 0; spawn_boom_t(mx - 8, my - 8, 12); sfx_mhit();
                s32 udmg = F8(10 + R.lv * 4 / 5);
                if (R.en[k].burnT > 0) {
                    R.en[k].burnT = 0;
                    add_blast(ecx(&R.en[k]), ecy(&R.en[k]), 24 * amp() >> 8, F8(5), U_MISSILE, 0, 0);
                }
                if (m->ult) add_blast(mx, my, 22 * amp() >> 8, udmg * 11 / 20, SRC_ULT, 0, 0);
                damage(&R.en[k], m->ult ? udmg : mdmg, m->ult ? SRC_ULT : U_MISSILE); break;
            }
        }
    }
    // Mines arm after a moment, then blow when anything comes close
    for (int i = 0; i < MAX_MINES; i++) if (R.mines[i].on) {
        Mine *m = &R.mines[i];
        m->t++; m->x += m->vx; m->y += m->vy; m->vx = m->vx * 235 >> 8; m->vy = m->vy * 235 >> 8;
        if (m->t > m->life) { detonate(m); continue; }
        if (m->t > 20) {
            int mx = m->x >> 8, my = m->y >> 8;
            for (int j = 0; j < nb; j++) {
                int h = hb_s[j] / 2, dx = hb_x[j] + h - mx, dy = hb_y[j] + h - my, rr = 18 + h;
                if (dx * dx + dy * dy < rr * rr) { detonate(m); break; }
            }
        }
    }
}

static void end_run(void);
static void hurt_player(void) {
    if (R.ultT > 0 && R.ship == 1) return;                                     // Bulwark: invulnerable
    if (has_relic(3) && rnd(100) < 10) { R.inv = 40; note("DODGE", C_CYAN); return; }
    if (has_relic(7)) add_blast((R.px >> 8) + 8, (R.py >> 8) + 8, 44, F8(20), SRC_RELIC, 0, 0);
    R.hp -= end_frames() >= 8 * 3600 ? 2 : 1;   // deep in endless, hits cost 2 HP
    R.inv = has_relic(3) ? 150 : 75; R.shake = 10; R.hitstop = 3; hud_dirty = 1; sfx_hurt();
    R.streak = 0;
    if (R.en[BOSS_SLOT].on) R.bossHit = 1;
    if (R.hp <= 0) end_run();
}

IWRAM_CODE static void update_enemies(int frozen) {
    int pcx = (R.px >> 8) + 8, pcy = (R.py >> 8) + 8;
    int ox[6], oy[6], norb = orb_count();
    for (int i = 0; i < norb; i++) orb_pos(i, &ox[i], &oy[i]);
    s32 odmg = R.evo[2] ? F8(4) : R.L[U_ORBIT] >= 5 ? F8(3) : F8(2);
    s32 ds = (150 + imin(300, (int)secs()) / 2) * enemy_spd() >> 8;
    for (int i = 0; i < MAX_EN; i++) if (R.en[i].on) {
        Enemy *e = &R.en[i];
        if (e->flash) e->flash--;
        if (e->sflash) e->sflash--;
        if (e->hitcd) e->hitcd--;
        if (e->ultcd) e->ultcd--;
        if (e->disccd) e->disccd--;
        if (e->burnT) e->burnT--;
        if (e->slowT > 0) e->slowT--;
        s32 sk = e->slowT > 0 ? e->slowk : 256;
        if (frozen) {}
        else if (e->frozenT > 0 && e->type != E_BOSS) e->frozenT--;
        else if (e->type == E_BOSS) update_boss(e);
        else if (e->type == E_DART) {
            e->t++;
            if (e->phase == 0) {               // 1. spin in on a curved path, slowing as it arrives
                int p = imin(256, e->t * 256 / DART_ENTER), q = 256 - p;
                int k = 256 - (q * q >> 8) * q / 256;                  // ease out: 1 - (1 - p)^3
                int bow = isin(p >> 1) * e->curl >> 8;                 // sin(p * pi) * curl
                int dx = e->hx - e->sx, dy = e->hy - e->sy;
                e->x = FP(e->sx) + dx * k + e->nx * bow; e->y = FP(e->sy) + dy * k + e->ny * bow;
                e->rot += (u16)(((22 * q) >> 8) * 256 + 845);          // .55 * (1 - p) + .08 rad per frame
                if (p >= 256) { e->phase = 1; e->t = 0; }
            } else if (e->phase == 1) {        // 2. stop and turn to face the player
                int want = iatan2(pcy - ecy(e), pcx - ecx(e)) << 8;
                s16 d = (s16)(want - e->rot);
                e->rot += (u16)clamp(d, -1660, 1660);
                if (e->t >= DART_TRACK) { e->phase = 2; e->t = 0; sfx_lock(); }
            } else if (e->phase == 2) {        // 3. direction frozen: a short tell before the charge
                if (e->t >= DART_LOCK) {
                    int v = e->affix == AF_FAST ? 1398 : 1075, a = e->rot >> 8;
                    e->vx = icos(a) * v >> 8; e->vy = isin(a) * v >> 8; e->phase = 3; sfx_dash();
                }
            } else {                           // 4. straight charge, no steering
                e->x += e->vx * sk >> 8; e->y += e->vy * sk >> 8;
                int x = e->x >> 8, y = e->y >> 8;
                if (y > H + 8 || y < -24 || x < -24 || x > W + 8) { e->on = 0; continue; }
            }
        } else if (e->type == E_TURRET) {
            if ((e->y >> 8) < e->stopY || e->t > 420) e->y += e->t > 420 ? 102 : e->vy;
            else { e->t++; if (e->t % 80 == 40) aimed_shot(ecx(e), ecy(e) + 6, 358, SPREAD1, 1); }
            if (e->t > 420) e->t++;
            if ((e->y >> 8) > H + 4) { e->on = 0; continue; }
        } else if (e->guard && R.en[BOSS_SLOT].on && R.boss_kind == K_HIVE) {   // Hive Queen's guard: circles her, blocks shots
            Enemy *q = &R.en[BOSS_SLOT];
            e->ga += R.frames % 3 ? 1 : 2;
            e->x = FP(ecx(q) - 8) + icos(e->ga) * 26; e->y = FP(ecy(q) - 8) + isin(e->ga) * 22;
        } else {
            e->guard = 0;   // its queen died: it hunts the player like any drone
            if (e->type == E_DRONE || e->type == E_SHIELD) {
                s32 k = (e->elite ? 205 : e->type == E_SHIELD ? 218 : 256) * (e->affix == AF_FAST ? 410 : 256) >> 8;
                s32 cap = ds * k >> 8;
                e->vx += FP(pcx - 8) > e->x ? 12 : -12; e->vy += FP(pcy - 8) > e->y ? 12 : -12;
                e->vx = clamp(e->vx, -cap, cap); e->vy = clamp(e->vy, -cap, cap);
            }
            e->x += e->vx * sk >> 8; e->y += e->vy * sk >> 8;
            int x = e->x >> 8, y = e->y >> 8;
            if (e->type != E_DRONE && e->type != E_SHIELD && (y > H + 4 || x < -24 || x > W + 8)) { e->on = 0; continue; }
        }
        int h = e->s >> 1;
        int ex = ecx(e), ey = ecy(e);
        // orbiters
        if (!e->hitcd) for (int k = 0; k < norb; k++) {
            if (iabs(ox[k] + 4 - ex) < 3 + h && iabs(oy[k] + 4 - ey) < 3 + h) { e->hitcd = 10; damage(e, odmg, U_ORBIT); break; }
        }
        if (!e->on) continue;
        // player contact (Darts spinning in do not hurt on contact; dashing Darts can be grazed)
        if (!R.inv && R.hp > 0 && !(e->type == E_DART && e->phase == 0) && iabs(ex - pcx) < h + 3 && iabs(ey - pcy) < h + 3) {
            if (e->type == E_BOSS) damage(e, F8(10), SRC_RAM);
            else if (e->type == E_IRON || e->elite || e->type == E_TURRET || e->affix == AF_ARMORED) damage(e, F8(4), SRC_RAM);
            else if (!immune(e)) kill_enemy(e, SRC_RAM);
            hurt_player();
            if (R.hp <= 0) return;
        } else if (e->type == E_DART && e->phase == 3 && !e->grazed && (!R.inv || R.dashT > 0) && iabs(ex - pcx) < 22 && iabs(ey - pcy) < 22) {
            e->grazed = 1; on_graze(1);
        }
    }
    // Enemy bullets (Aegis orbs block them; near-misses graze)
    for (int i = 0; i < MAX_EB; i++) if (R.eb[i].on) {
        EBullet *b = &R.eb[i];
        if (!frozen) { b->x += b->vx * R.ebnow >> 8; b->y += b->vy * R.ebnow >> 8; }
        int bx = b->x >> 8, by = b->y >> 8;
        if (bx < -8 || bx > W + 8 || by < -8 || by > H + 8) { b->on = 0; continue; }
        if (R.evo[2]) {
            int k;
            for (k = 0; k < norb; k++) if (iabs(ox[k] + 4 - bx) < 6 && iabs(oy[k] + 4 - by) < 6) break;
            if (k < norb) { b->on = 0; continue; }
        }
        if (!R.inv && iabs(bx - pcx) < 4 && iabs(by - pcy) < 4) {
            b->on = 0; hurt_player();
            if (R.hp <= 0) return;
        } else if (!b->grazed && (!R.inv || R.dashT > 0) && iabs(bx - pcx) < 16 && iabs(by - pcy) < 16) {
            b->grazed = 1; on_graze(0);
        }
    }
}

// Pull a pickup toward the ship when in magnet range; returns 1 when collected.
static int pull(s32 *x, s32 *y, int size, int pcx, int pcy, int mr, int vac) {
    int dx = pcx - (*x >> 8) - size / 2, dy = pcy - (*y >> 8) - size / 2;
    if (vac || dx * dx + dy * dy < mr * mr) {
        int d = imax(1, ilen(dx, dy)), v = vac ? 7 * 256 : 819;
        *x += dx * v / d; *y += dy * v / d;
    } else *y += 41;   // slow drift down
    int r = 9 + size / 4;
    return iabs(dx) < r && iabs(dy) < r;
}
// Returns 1 for a supply crate, 2 for a relic cache.
static int update_pickups(void) {
    int pcx = (R.px >> 8) + 8, pcy = (R.py >> 8) + 8, vac = R.power[PW_VAC] > 0;
    int mr = (28 + R.L[U_MAGNET] * 14) * R.magmul >> 8;
    if (has_relic(4)) mr *= 2;
    if (R.sector == 2) mr = mr * 45 / 100;   // Ion Storm
    for (int i = 0; i < MAX_GEMS; i++) if (R.gems[i].on) {
        Gem *g = &R.gems[i];
        int dx = pcx - (g->x >> 8) - 4, dy = pcy - (g->y >> 8) - 4;
        if (vac || dx * dx + dy * dy < mr * mr) {
            int d = imax(1, ilen(dx, dy));
            if (!vac && g->pop == 0) g->pop = 5;   // 1..5: tiny 4-frame outward pop before zipping in
            if (g->pop > 1) { g->pop--; g->x -= dx * 360 / d; g->y -= dy * 360 / d; }
            else { int v = vac ? 7 * 256 : 1075; g->x += dx * v / d; g->y += dy * v / d; }
        } else g->y += 41;
        if (iabs(dx) < 11 && iabs(dy) < 11) {
            g->on = 0; add_xp(g->big ? 4 : 1); R.score += 2;
            if (R.gemChain < 9) R.gemChain++;
            R.gemChainT = 22; sfx_gem(R.gemChain);
        } else if (g->y > FP(H + 10)) g->on = 0;
    }
    for (int i = 0; i < MAX_BITS; i++) if (R.bits[i].on) {
        Pickup *b = &R.bits[i];
        if (pull(&b->x, &b->y, 8, pcx, pcy, mr, vac)) { b->on = 0; R.scrap += (has_relic(6) ? 2 : 1) * (R.sector == 5 ? 2 : 1); sfx_bit(); }
        else if (b->y > FP(H + 10)) b->on = 0;
    }
    int got = 0;
    for (int i = 0; i < MAX_CRATES; i++) if (R.crates[i].on) {
        Pickup *c = &R.crates[i];
        // only one crate opens per frame; a second one waits on the field for the next
        if (pull(&c->x, &c->y, 16, pcx, pcy, mr, vac) && !got) { c->on = 0; got = 1; }
        else if (c->y > FP(H + 10)) c->on = 0;
    }
    for (int i = 0; i < MAX_CACHES; i++) if (R.caches[i].on) {
        Pickup *c = &R.caches[i];
        if (pull(&c->x, &c->y, 16, pcx, pcy, mr, vac) && !got) { c->on = 0; got = 2; }
        else if (c->y > FP(H + 10)) c->on = 0;
    }
    Pickup *p = &R.powerup;
    if (p->on) {
        if (++p->t > 600 || p->y > FP(H + 10)) p->on = 0;
        else if (pull(&p->x, &p->y, 8, pcx, pcy, mr, vac)) {
            p->on = 0; sfx_power(); note(POWER_NAME[p->k], C_ORANGE);
            if (p->k == PW_BOMB) {
                for (int i = 0; i < MAX_EN; i++) {
                    Enemy *e = &R.en[i];
                    if (e->on && (e->y >> 8) > -16 && (e->y >> 8) < H && (e->x >> 8) > -16 && (e->x >> 8) < W) damage(e, F8(30), SRC_BOMB);
                }
                memset(R.eb, 0, sizeof R.eb); R.shake = 18; R.hitstop = imax(R.hitstop, 4);
                for (int i = 0; i < 10; i++) spawn_boom_t(rnd(W) - 8, rnd(H) - 8, 10 + rnd(12));
            } else R.power[p->k] = POWER_DUR[p->k];
        }
    }
    return got;
}

// ---------------------------------------------------------------- level-up screen
static int risk_ok(int k) { return !(R.risks >> k & 1) && (k != 0 || (R.maxhp > 1 && !has_relic(1))) && (k != 6 || R.hp > 1); }
static int risk_pool(int *rp) { int n = 0; for (int k = 0; k < RISK_N; k++) if (risk_ok(k)) rp[n++] = k; return n; }
static void take_risk(int k) {
    R.risks |= (u8)(1 << k); R.shake = imax(R.shake, 6);
    switch (k) {
    case 0: R.maxhp--; R.hp = imin(R.hp, R.maxhp); R.dmgmul = R.dmgmul * 5 / 4; break;
    case 1: R.riskhp = R.riskhp * 5 / 4; R.dmgmul = R.dmgmul * 23 / 20; R.scoremul = R.scoremul * 3 / 2; break;
    case 2: R.riskrate = R.riskrate * 7 / 5; R.xpmul = R.xpmul * 7 / 5; break;
    case 3: R.norepair = 1; if (!has_relic(1)) { R.maxhp += 2; R.hp += 2; } R.scoremul *= 2; break;
    case 4: R.invest += 2; break;
    case 5: R.ebspd = R.ebspd * 5 / 4; R.spdmul = R.spdmul * 23 / 20; R.scoremul = R.scoremul * 3 / 2; break;
    case 6: R.hp--; R.rerolls++; R.scrapmul = R.scrapmul * 3 / 2; break;
    case 7: R.riskcd = R.riskcd * 4 / 5; R.riskspd = R.riskspd * 23 / 20; break;
    }
}
// Repair kits heal 2 HP (1 at threat 8+ or in endless), so they can't keep a maxed-out ship alive forever.
static int repair_amt(void) { return R.threat >= 8 || R.endless ? 1 : 2; }
static void roll_choices(void) {
    int pool[UP_N], n = 0, full = weapons_held() >= MAX_WEAPONS;
    for (int i = 0; i < 12; i++) { int id = WEAPONS[i]; if ((R.L[id] ? R.L[id] < up_max(id) : !full) && !R.banned[id]) pool[n++] = id; }
    for (int i = 0; i < 6; i++) { int id = PASSIVES[i]; if (R.L[id] < up_max(id) && !R.banned[id]) pool[n++] = id; }
    nchoice = 0;
    if (lu_mode == 1) {   // crate: an available evolution is always the first card
        for (int k = 0; k < 12; k++)
            if (!R.evo[k] && R.L[EVOS[k].base] >= up_max(EVOS[k].base) && R.L[EVOS[k].pass] >= 2) { choice[nchoice++] = EVO + k; break; }
    }
    while (nchoice < 3 && n > 0) { int k = rnd(n); choice[nchoice++] = pool[k]; pool[k] = pool[--n]; }
    // From 1:00 a level-up sometimes swaps one card for a risk card; once upgrades run out, risks fill the gaps.
    int rp[RISK_N], rn = risk_pool(rp);
    if (lu_mode == 0 && nchoice == 3 && secs() >= 60 && rn && rnd(100) < 20) { int k = rnd(rn); choice[2] = RISK + rp[k]; rp[k] = rp[--rn]; }
    while (nchoice < 3 && rn) { int k = rnd(rn); choice[nchoice++] = RISK + rp[k]; rp[k] = rp[--rn]; }
    if (nchoice < 3 && !R.norepair) choice[nchoice++] = REPAIR;
    if (!nchoice) choice[nchoice++] = RELIC_SKIP;
}
static int upgrades_left(void) {
    int rp[RISK_N], n = risk_pool(rp);
    int full = weapons_held() >= MAX_WEAPONS;
    for (int i = 0; i < 12; i++) { int id = WEAPONS[i]; if ((R.L[id] ? R.L[id] < up_max(id) : !full) && !R.banned[id]) n++; }
    for (int i = 0; i < 6; i++) { int id = PASSIVES[i]; if (R.L[id] < up_max(id) && !R.banned[id]) n++; }
    return n;
}
static int crate_has_evo(void) {
    for (int k = 0; k < 12; k++)
        if (!R.evo[k] && R.L[EVOS[k].base] >= up_max(EVOS[k].base) && R.L[EVOS[k].pass] >= 2) return 1;
    return 0;
}
static int relics_left(void) {
    int n = 0; for (int k = 0; k < 10; k++) if (!has_relic(k)) n++; return n;
}
static void grant_level_pts(void) {
    u32 n = R.pending > 0 ? (u32)R.pending : 1;
    R.score += (u32)((u64)250 * n * (u32)R.scoremul >> 8); R.pending = 0;
    note("MAX LEVEL +250", C_CYAN); sfx_gem(4); hud_dirty = 1;
}
static int skip_scrap(void) { return 3 + R.lv / 4; }
static int can_reroll(void) { return R.rerolls > 0 && lu_mode != 2; }
static int banishable(int id) { return id < UP_N; }
static int can_banish(void) {
    if (R.banish <= 0 || lu_mode == 2) return 0;
    for (int i = 0; i < nchoice; i++) if (banishable(choice[i])) return 1;
    return 0;
}
static int can_skip(void) { return sv.rank[M_SKIP] > 0 && lu_mode != 2; }
static void draw_choices(void);
static void open_levelup(int mode) {
    lu_mode = mode; lu_ban = 0;
    if (mode == 2) {   // relic cache: up to three relics you don't have (B leaves it for +300)
        int pool[10], n = 0;
        for (int k = 0; k < 10; k++) if (!has_relic(k)) pool[n++] = k;
        nchoice = 0;
        while (nchoice < 3 && n > 0) { int k = rnd(n); choice[nchoice++] = RELIC + pool[k]; pool[k] = pool[--n]; }
        if (nchoice < 3) choice[nchoice++] = RELIC_SKIP;
        lu_title = "RELIC CACHE"; sfx_relic();
    } else {
        roll_choices();
        lu_title = mode == 1 ? "SUPPLY CRATE" : R.frames < 5 ? "HANGAR BONUS" : "LEVEL UP!";
        if (mode == 1) sfx_crate(); else sfx_levelup();
    }
    cursor = 0; menu_delay = 20;
    state = ST_LEVELUP;
    draw_choices();
}
static void after_choice(void) {
    clear_rows(2, 18);
    hud_dirty = 1;
    if (R.pending > 0) {
        if (upgrades_left() > 1) { open_levelup(0); return; }
        grant_level_pts();
    }
    state = ST_PLAY;
}
static void reroll(void) {
    if (!can_reroll()) { sfx_denied(); return; }
    R.rerolls--; roll_choices(); lu_ban = 0; sfx_select();
    if (cursor >= nchoice) cursor = nchoice - 1;
    draw_choices();
}
static void skip_choice(void) {
    if (!can_skip()) { sfx_denied(); return; }
    R.scrap += skip_scrap(); R.score += 100; sfx_bit();
    char b[20] = "+"; cat_dec(b, (u32)skip_scrap()); str_cat(b, " SCRAP"); note(b, C_CYAN);
    if (lu_mode == 0) R.pending--;
    after_choice();
}
static void banish_choice(int i) {
    int id = choice[i];
    if (!banishable(id)) { sfx_denied(); return; }
    R.banned[id] = 1; R.banish--; lu_ban = 0; sfx_denied();
    // replace it with something not already offered
    int pool[UP_N], n = 0, full = weapons_held() >= MAX_WEAPONS;
    for (int k = 0; k < UP_N; k++) {
        if (R.banned[k] || R.L[k] >= up_max(k) || (is_weapon(k) && !R.L[k] && full)) continue;
        int dup = 0; for (int j = 0; j < nchoice; j++) if (choice[j] == k) dup = 1;
        if (!dup) pool[n++] = k;
    }
    int has_rep = 0; for (int j = 0; j < nchoice; j++) if (choice[j] == REPAIR) has_rep = 1;
    if (n) choice[i] = pool[rnd(n)];
    else if (!has_rep && !R.norepair) choice[i] = REPAIR;
    else { for (int j = i; j < nchoice - 1; j++) choice[j] = choice[j + 1]; nchoice--; if (cursor >= nchoice) cursor = nchoice - 1; }
    draw_choices();
}
static void apply_choice(int id) {
    if (id == REPAIR) { R.hp = imin(R.maxhp, R.hp + repair_amt()); R.score += 500; }
    else if (id == RELIC_SKIP) R.score += 300;
    else if (id >= RISK) take_risk(id - RISK);
    else if (id >= RELIC) add_relic(id - RELIC);
    else if (id >= EVO) { int k = id - EVO; R.evo[k] = 1; R.score += 1000; R.shake = 10; sv.evos |= 1u << k; }
    else { R.L[id]++; if (id == U_HULL) { if (!has_relic(1)) R.maxhp++; R.hp = imin(R.maxhp, R.hp + 1); } }
    if (lu_mode == 0) R.pending--;
    sfx_select();
    check_missions();
    after_choice();
}

// ---------------------------------------------------------------- run start and end
static char over_msg[2][30];
static void new_run(int ship) {
    memset(&R, 0, sizeof R);
    const Ship *sh = &SHIPS[ship];
    int th = imin(sv.threat, sv.threat_max);
    R.ship = ship; R.threat = th;
    R.L[sh->start] = 1;
    R.px = FP(112); R.py = FP(120); R.lpx = R.px; R.lpy = R.py;
    R.maxhp = R.hp = imax(1, 3 + sv.rank[M_PLATING] + sh->hp - (th >= 5 ? 1 : 0));
    R.inv = 60; R.xp = 0; R.need = 500; R.lv = 1; R.pending = sv.rank[M_ARMORY];
    R.dmgmul = (256 + 26 * sv.rank[M_FIRE]) * sh->dmg >> 8;
    R.spdmul = (256 + 15 * sv.rank[M_ENGINES]) * sh->spd >> 8;
    R.magmul = (256 + 38 * sv.rank[M_TRACTOR]) * sh->mag >> 8;
    R.xpmul = 256 + 20 * sv.rank[M_GROWTH];
    R.scrapmul = (256 + 38 * sv.rank[M_SALVAGE]) * (4 + th) / 4;
    R.diff = 256 + 31 * th + (th >= 10 ? 64 : 0);
    R.ebspd = th >= 4 ? 307 : 256;
    R.boss_every = th >= 3 ? 75 * 60 : BOSS_EVERY;
    R.next_boss = R.boss_every;
    R.rerolls = sv.rank[M_REROLL]; R.banish = sv.rank[M_BANISH];
    for (int i = 0; i < UP_N; i++) { R.starsAt[i] = (u8)stars_of(i); R.mb[i] = (s16)(256 + 13 * R.starsAt[i]); }
    R.cdmod = 256; R.dmgnow = R.dmgmul; R.cdVort = 90; R.spawn = 60;
    R.scoremul = R.riskhp = R.riskrate = R.riskspd = R.riskcd = 256; R.ebnow = R.ebspd;
    R.nextEv = (u32)(40 + rnd(15)) * 60;
    R.nextWave = 35 * 60; R.lastWave = -1; R.dashMaxCd = 180; R.dashVy = -256;
    hud_dirty = 1;
    clear_rows(0, 19);
    run_track = (run_track + 1) % 3; mus_pos[2 + run_track] = 0;
}
static int over_sel;
static void draw_over(void);
static void end_run(void) {
    u32 s = secs();
    state = ST_OVER; over_delay = 45; over_sel = 0;
    spawn_boom(R.px >> 8, R.py >> 8);
    check_missions();
    R.payout = (int)payout_for((u32)R.scrap, s, (u32)R.bossKills, R.scrapmul);
    R.new_best = R.score > sv.best_score;
    int skin_was[SKIN_N]; for (int k = 0; k < SKIN_N; k++) skin_was[k] = skin_unlocked(k);
    u32 evos = 0, dex = 0;
    for (int k = 0; k < 12; k++) if (R.evo[k]) evos |= 1u << k;
    for (int i = 0; i < UP_N; i++) if (R.L[i]) dex |= 1u << i;
    for (int k = 0; k < R.nrel; k++) dex |= 1u << (20 + R.relics[k]);
    bank_run(R.ship, R.threat, R.won, R.lv, s, R.score, R.kills, (u32)R.bossKills, (u32)R.bestStreak, (u32)R.payout, evos, dex, R.wk, R.ek);
    // News for the game-over screen: new skins first, then mastery stars
    over_msg[0][0] = over_msg[1][0] = 0;
    int nm = 0;
    for (int k = 4; k < SKIN_N && nm < 2; k++) if (!skin_was[k] && skin_unlocked(k)) {
        str_cat(over_msg[nm], "NEW SKIN: "); str_cat(over_msg[nm], skin_names[k]); nm++;
    }
    for (int i = 0; i < 12 && nm < 2; i++) {
        int id = WEAPONS[i], st = stars_of(id);
        if (st > R.starsAt[id]) { str_cat(over_msg[nm], up_name[id]); str_cat(over_msg[nm], " MASTERY "); cat_dec(over_msg[nm], (u32)st); nm++; }
    }
    save_live(0);
    write_save();
    hud_dirty = 1;
    draw_over();
}
static void trigger_dash(void) {
    if (R.dashCd > 0 || R.dashT > 0) return;
    s32 dx = 0, dy = 0;
    if (held(KEY_LEFT)) dx -= 256;
    if (held(KEY_RIGHT)) dx += 256;
    if (held(KEY_UP)) dy -= 256;
    if (held(KEY_DOWN)) dy += 256;
    if (!dx && !dy) dy = -256;
    else if (dx && dy) { dx = dx * 181 >> 8; dy = dy * 181 >> 8; }
    R.dashVx = dx; R.dashVy = dy; R.dashT = 12;
    R.dashMaxCd = imax(75, cd_scale(180)); R.dashCd = R.dashMaxCd;
    R.inv = imax(R.inv, 16); R.shake = imax(R.shake, 3); sfx_boost(); hud_dirty = 1;
}
static void fire_barrage_salvo(void) {
    int off = R.ultT < 45 ? 10 : 0, life = (int)(95 * dur() >> 8);
    for (int i = 0; i < 12; i++) fire_missile((R.px >> 8) + 8, (R.py >> 8) + 8, (i * 256 / 12 + off) & 255, 560, life, 1);
    sfx_missile();
}
static void trigger_ult(void) {
    if (R.ult < 1000 || R.ultT > 0) return;
    R.ult = 0; R.ultT = ULTS[R.ship].dur; R.ultBanner = 80; R.shake = imax(R.shake, 8); sfx_ult();
    if (R.ship == 3) fire_barrage_salvo();
    hud_dirty = 1;
}
static void open_pause(void);
static void open_victory(void);

volatile int dbg_spawn;   // test harness: spawn enemy type + 1
static void update_play(void) {
    if (R.hitstop > 0) { R.hitstop--; if (R.shake) R.shake--; return; }
    int sp = (384 + R.L[U_THRUST] * 64) * R.spdmul >> 8;   // 1.5 px/frame, +0.25 per level
    if (R.dashCd > 0 && --R.dashCd == 0) hud_dirty = 1;
    if (R.grazeFlash > 0) R.grazeFlash--;
    if (R.gemChainT > 0 && --R.gemChainT == 0) R.gemChain = 0;
    s32 dx = 0, dy = 0;
    if (R.dashT > 0) {
        if (--R.dashT == 0) hud_dirty = 1;
        dx = (R.dashVx * sp >> 8) * 34 / 10;
        dy = (R.dashVy * sp >> 8) * 34 / 10;
    } else {
        if (held(KEY_LEFT)) dx -= sp;
        if (held(KEY_RIGHT)) dx += sp;
        if (held(KEY_UP)) dy -= sp;
        if (held(KEY_DOWN)) dy += sp;
        if (dx && dy) { dx = dx * 181 >> 8; dy = dy * 181 >> 8; }   // normalise diagonals
    }
    R.px = clamp(R.px + dx, 0, FP(W - 16)); R.py = clamp(R.py + dy, FP(10), FP(H - 24));
    if (R.inv) R.inv--;
    if (R.shake) R.shake--;
    R.frames++;
    if (dbg_spawn) { spawn_enemy(dbg_spawn - 1); dbg_spawn = 0; }
    u32 t = secs();
    if (R.frames % 60 == 0) hud_dirty = 1;
    if (R.frames % 30 == 0) check_missions();
    if (R.frames % 300 == 0) save_live(1);
    // Modifiers for this frame: relics, power-ups, Flow streak and Overdrive.
    int overdrive = R.ultT > 0 && R.ship == 0, fl = flow_tier();
    R.cdmod = (has_relic(5) ? 218 : 256) * (R.power[PW_OVER] ? 128 : 256) >> 8;
    if (overdrive) R.cdmod >>= 1;
    if (R.sector == 4) R.cdmod = R.cdmod * 179 >> 8;   // Solar Wind
    if (fl == 2) R.cdmod = R.cdmod * 218 >> 8; else if (fl == 1) R.cdmod = R.cdmod * 236 >> 8;
    R.cdmod = R.cdmod * R.riskcd >> 8;
    R.ebnow = R.endless ? R.ebspd * imin(410, 256 + (int)(13 * end_frames() / 3600)) >> 8 : R.ebspd;
    R.dmgnow = R.dmgmul * (has_relic(1) ? 2 : 1) * (overdrive ? 3 : 2) / 2;
    for (int k = 0; k < 3; k++) if (R.power[k] > 0 && --R.power[k] == 0) hud_dirty = 1;
    int frozen = R.power[PW_WARP] && (R.frames & 1);   // Time Warp: enemies move every other frame
    if (R.ultBanner) R.ultBanner--;
    if (R.note_t) R.note_t--;
    if (R.victoryT && --R.victoryT == 0) { open_victory(); return; }
    // Random events: short, good or bad, never the same one twice in a row.
    if (R.sector) { if (--R.evT <= 0) { R.sector = 0; R.nextEv = R.frames + (u32)(25 + rnd(16)) * 60; hud_dirty = 1; } }
    else if (R.frames >= R.nextEv) {
        int k; do k = 1 + rnd(EV_N - 1); while (k == R.lastEv);
        R.sector = R.lastEv = k; R.evT = EVENT_LEN; R.secBanner = 220; sfx_warn();
    }
    if (R.secBanner) R.secBanner--;
    if (R.sector == 3 && R.frames % 200 == 0) for (int k = 0; k < 3; k++) {
        Enemy *e = spawn_enemy(rnd(4) ? E_ROCK : E_IRON);
        if (e) { e->vx = (rnd(2) ? 1 : -1) * (77 + rnd(102)); e->vy = e->vy * 6 / 5; }
    }
    if (R.sector == 2 && !rnd(150)) R.ionFlash = 6;
    if (R.ionFlash) R.ionFlash--;
    // Ultimate effects
    if (R.ultT > 0) {
        if (--R.ultT == 0) hud_dirty = 1;
        int cx = (R.px >> 8) + 8, cy = (R.py >> 8) + 8;
        if (R.ship == 1) {
            for (int i = 0; i < MAX_EN; i++) {
                Enemy *e = &R.en[i];
                if (!e->on || e->ultcd) continue;
                int ddx = ecx(e) - cx, ddy = ecy(e) - cy, rr = 30 + e->s / 2;
                if (ddx * ddx + ddy * ddy < rr * rr) { e->ultcd = 15; damage(e, F8(10), SRC_ULT); }
            }
            for (int i = 0; i < MAX_EB; i++) if (R.eb[i].on) {
                int ddx = (R.eb[i].x >> 8) - cx, ddy = (R.eb[i].y >> 8) - cy;
                if (ddx * ddx + ddy * ddy < 32 * 32) R.eb[i].on = 0;
            }
        } else if (R.ship == 2 && R.ultT % 8 == 0) {
            u8 live[MAX_EN]; int n = 0;
            for (int i = 0; i < MAX_EN; i++) {
                Enemy *e = &R.en[i]; int x = e->x >> 8, y = e->y >> 8;
                if (e->on && y > -8 && y < H && x > -8 && x < W) live[n++] = (u8)i;
            }
            for (int k = 0; k < 4 && n; k++) {
                int j = rnd(n); Enemy *e = &R.en[live[j]]; live[j] = live[--n];
                add_bolt(ecx(e) + rnd(30) - 15, 0, ecx(e), ecy(e)); damage(e, F8(12), SRC_ULT);
            }
            sfx_zap();
        } else if (R.ship == 3 && R.ultT == 30) {
            fire_barrage_salvo();
        }
    }
    // Bosses at 1:30 and 3:00, announced by a warning; Mothership and Hive Queen take turns.
    int boss = R.en[BOSS_SLOT].on;
    if (!R.endless && !R.final_spawned) {   // the Dreadnought at 4:30; no regular boss in the 35 s before it
        if (R.frames >= FINAL_AT && !boss && !R.warn) { R.warn = 180; R.warn_final = 1; R.next_boss = 0xFFFFFFFF; sfx_warn(); mus_pos[1] = 0; }
        else if (R.next_boss != 0xFFFFFFFF && R.next_boss > FINAL_AT - 35 * 60) R.next_boss = 0xFFFFFFFF;
    }
    if (!boss && !R.warn && R.frames >= R.next_boss) { R.warn = 150; R.next_boss = 0xFFFFFFFF; sfx_warn(); mus_pos[1] = 0; }
    if (R.warn && --R.warn == 0) { if (R.warn_final) { R.warn_final = 0; spawn_final(); } else spawn_boss(); }
    if (R.warn && R.warn % 50 == 0) sfx_warn();
    if (!boss && !R.warn && R.frames >= R.nextWave) { spawn_wave(); R.nextWave = R.frames + (u32)(30 + rnd(11)) * 60; }
    if (--R.spawn <= 0) {
        s32 rate = (256 + 13 * R.threat + (s32)(38 * end_frames() / 3600)) * R.riskrate >> 8;
        int base = clamp(40 - (int)t * 2 / 9, 6, 40) + rnd(8);
        if (boss || R.warn) base = base * 22 / 10;
        R.spawn = imax(3, base * 256 / rate);
        spawn_enemy(-1);
        if (t > 90 && rnd(3) == 0) spawn_enemy(-1);
        if (t > 180 && rnd(3) == 0) spawn_enemy(-1);
    }
    update_weapons();
    update_projectiles();
    update_enemies(frozen);
    if (state != ST_PLAY) return;
    // Blasts: Chain Reactor kills, Thorn Plating hits, volatile enemies, Plasma Wake and Absolute Zero bursts
    for (int pass = 0; pass < 2 && R.nblast; pass++) {
        Blast list[MAX_BLASTS]; int n = R.nblast;
        memcpy(list, R.blasts, sizeof(Blast) * n); R.nblast = 0;
        int pcx = (R.px >> 8) + 8, pcy = (R.py >> 8) + 8;
        for (int q = 0; q < n; q++) {
            Blast *b = &list[q];
            for (int k = 0; k < (b->r > 30 ? 4 : 2); k++) spawn_boom_t(b->x - 8 + rnd(b->r) - b->r / 2, b->y - 8 + rnd(b->r) - b->r / 2, 12);
            if (b->d) for (int i = 0; i < MAX_EN; i++) {
                Enemy *e = &R.en[i];
                if (!e->on) continue;
                int ddx = ecx(e) - b->x, ddy = ecy(e) - b->y, rr = b->r + e->s / 2;
                if (ddx * ddx + ddy * ddy < rr * rr) {
                    if (b->freeze && e->type != E_BOSS && !immune(e)) e->frozenT = (s16)imax(e->frozenT, b->freeze);
                    damage(e, b->d, b->src);
                }
            }
            if (b->hurts && !R.inv) {
                int ddx = pcx - b->x, ddy = pcy - b->y, rr = b->r - 6;
                if (ddx * ddx + ddy * ddy < rr * rr) { hurt_player(); if (R.hp <= 0) return; }
            }
        }
    }
    R.nblast = 0;
    if (state != ST_PLAY) return;
    int got = update_pickups();
    for (int i = 0; i < MAX_BOOMS; i++) if (R.booms[i].on && --R.booms[i].t == 0) R.booms[i].on = 0;
    for (int i = 0; i < MAX_BOLTS; i++) if (R.bolts[i].t) R.bolts[i].t--;
    for (int i = 0; i < R.nbanner; i++) if (--R.banner_t[i] <= 0) {
        for (int j = i; j < R.nbanner - 1; j++) { R.banner_m[j] = R.banner_m[j + 1]; R.banner_t[j] = R.banner_t[j + 1]; }
        R.nbanner--; i--;
    }
    if (got == 1) {
        if (crate_has_evo() || upgrades_left() > 1) open_levelup(1);
        else { R.score += (u32)((u64)500 * (u32)R.scoremul >> 8); note("CRATE +500", C_CYAN); sfx_crate(); hud_dirty = 1; }
    }
    else if (got == 2) {
        if (relics_left() > 0) open_levelup(2);
        else { R.score += (u32)((u64)300 * (u32)R.scoremul >> 8); note("CACHE +300", C_CYAN); sfx_gem(4); hud_dirty = 1; }
    }
    else if (R.pending > 0) {
        if (upgrades_left() > 1) open_levelup(0);
        else grant_level_pts();
    }
    else if (pressed(KEY_START)) open_pause();
    else {
        if (pressed(KEY_B)) trigger_dash();
        if (pressed(KEY_A) || pressed(KEY_R) || pressed(KEY_L)) trigger_ult();
    }
}

// ---------------------------------------------------------------- palettes
static void load_obj_bank(int bank, const u16 *src) { for (int i = 0; i < 16; i++) OBJ_PALRAM[bank * 16 + i] = src[i]; }
static void load_skin(int bank, int k) { load_obj_bank(bank, &skin_pal[k * 16]); }
static void game_palettes(void) {
    for (int i = 0; i < 16 * 16; i++) OBJ_PALRAM[i] = obj_pal[i];
    load_skin(PB_SKIN, ship_skin(sv.ship));
}
static void set_backdrop(int sector) { BG_PALRAM[0] = SECTOR_BG[sector]; }

// ---------------------------------------------------------------- draw the world
// Icon for an upgrade card: tile, size, palette, offset
static void icon_for(int id, int *tile, int *size, int *pal) {
    static const u8 T8[UP_N] = { S_BULLET, S_MISSILE, S_ORB, S_SPARK, 0, 0, S_GEM, S_GEM, S_ZAP, S_BULLET_DOWN, S_MINE, S_WING };
    static const u8 E8[8] = { S_LASER, S_MISSILE, S_ORB, S_SPARK, S_ZAP, S_BULLET_DOWN, S_MINE, S_WING };
    *size = 0; *pal = PB_MAIN;
    if (id == REPAIR || id == U_HULL || id == U_THRUST) { *tile = S_SKIN + ship_skin(R.ship) * 4; *size = 1; *pal = PB_SKIN; return; }
    if (id == RELIC_SKIP) { *tile = S_SCRAP; return; }
    if (id >= RISK) { *tile = S_MINE_RED; return; }
    if (id >= RELIC) { *tile = S_RELIC + id - RELIC; *pal = PB_RELIC; return; }
    int k = -1;
    if (id >= EVO) { int e = id - EVO; if (e < 8) { *tile = E8[e]; return; } k = e - 8; }
    else if (id >= U_WAKE) k = id - U_WAKE;
    else { *tile = T8[id]; if (id == U_CLOCK) *pal = PB_GOLD; return; }
    *tile = S_ICON + k * 4; *size = 1; *pal = k < 3 ? PB_ICON0 : PB_ICON1;
}
static void draw_icon(int id, int x, int y, int prio) {   // centred in a 16x16 cell at (x, y)
    int t, s, p; icon_for(id, &t, &s, &p);
    if (s) obj_add_p(x, y, t, 1, p, 0, prio); else obj_add_p(x + 4, y + 4, t, 0, p, 0, prio);
}
volatile u32 dbg_oam_peak;
static int pause_rel_y;
IWRAM_CODE static void draw_world(void) {
    int alive = state != ST_OVER;
    int sx = R.px >> 8, sy = R.py >> 8, pcx = sx + 8, pcy = sy + 8;
    if (alive && (R.dashT > 0 || !(R.inv && (tick & 4))))
        obj_add(sx, sy, S_SKIN + ship_skin(R.ship) * 4, 1, R.dashT > 0 ? PB_ICE : PB_SKIN, 0);
    if (alive && R.dashT > 0)
        obj_add(sx - (R.dashVx * 8 >> 8) + 4, sy - (R.dashVy * 8 >> 8) + 4, S_SPARK, 0, PB_ICE, 0);
    if (alive && R.grazeFlash > 0)
        obj_add(pcx - 4 + ((tick & 2) ? 6 : -6), pcy - 4 + ((tick & 1) ? -6 : 6), S_SPARK, 0, PB_ICE, 0);
    if (alive && R.ultT > 0 && R.ship == 1) obj_add(pcx - 32, pcy - 32, S_BIGRING, 3, PB_FX, 0);
    Enemy *bo = &R.en[BOSS_SLOT];
    if (bo->on) {
        int pal = bo->flash && (tick & 2) ? PB_WHITE : R.boss_kind == K_HIVE ? PB_HIVE : R.boss_kind == K_DREAD ? PB_DREAD : PB_MAIN;
        if (R.boss_kind == K_DREAD) obj_add_aff(ecx(bo), ecy(bo), S_DREAD, 2, pal, 192, 384, 1);
        else if (!R.boss_blink || (tick & (R.boss_blink > 8 && R.boss_blink < 32 ? 3 : 1)) == 0)   // Hive Queen blinking: flickers out and back
            obj_add(bo->x >> 8, bo->y >> 8, R.boss_kind == K_HIVE ? S_HIVE : S_BOSS, 2, pal, 0);
        if (R.boss_kind == K_HIVE && R.boss_guards && (tick & 8)) obj_add(ecx(bo) - 16, ecy(bo) - 16, S_RING + 4 * 16, 2, PB_FX, 0);
    }
    for (int i = 0; i < MAX_EB; i++) if (R.eb[i].on) obj_add((R.eb[i].x >> 8) - 4, (R.eb[i].y >> 8) - 4, S_EBULLET, 0, 0, 0);
    for (int i = 0; i < BOSS_SLOT; i++) if (R.en[i].on) {
        Enemy *e = &R.en[i];
        int x = e->x >> 8, y = e->y >> 8, tile, pal = PB_MAIN, flip = 0;
        switch (e->type) {
        case E_IRON: tile = S_ROCK; pal = PB_IRON; flip = e->flip; break;
        case E_SPLIT: tile = S_ROCK; pal = PB_SPLIT; flip = e->flip; break;
        case E_SHARD: tile = S_SHARD; pal = PB_SPLIT; flip = e->flip; break;
        case E_DRONE: tile = S_DRONE; pal = e->elite ? PB_ELITE : e->guard ? PB_SHIELD : PB_MAIN; break;
        case E_SHIELD: tile = S_DRONE; pal = PB_SHIELD; break;
        case E_DART: tile = S_DART; break;
        case E_TURRET: tile = S_TURRET; break;
        default: tile = S_ROCK; flip = e->flip;
        }
        if (e->flash) pal = PB_WHITE; else if (e->frozenT > 0) pal = PB_ICE;
        if (e->type == E_DART) {   // art points down
            if (e->phase == 2 && (tick & 4)) pal = PB_WHITE;
            obj_add_aff(x + 8, y + 8, tile, 1, pal, (e->rot >> 8) + 128, 256, 1);   // art down -> heading
        } else obj_add(x, y, tile, e->s == 8 ? 0 : 1, pal, flip);
        int ring = -1;
        if (immune(e)) ring = (tick & 4) ? 5 : -1;
        else if (e->affix && !(e->affix == AF_VOLATILE && (tick & 4))) ring = e->affix - 1;
        else if (e->shield > 0) ring = e->sflash ? 5 : 4;
        if (ring >= 0) obj_add(ecx(e) - 16, ecy(e) - 16, S_RING + ring * 16, 2, PB_FX, 0);
    }
    if (alive) for (int i = 0; i < R.nw; i++) obj_add((R.wx[i] >> 8) - 4, (R.wy[i] >> 8) - 4, S_WING, 0, 0, 0);
    if (alive) { int n = orb_count(); for (int i = 0; i < n; i++) { int ox, oy; orb_pos(i, &ox, &oy); obj_add(ox, oy, S_ORB, 0, 0, 0); } }
    for (int i = 0; i < MAX_MISS; i++) if (R.miss[i].on && (R.miss[i].life >= 16 || !(tick & 2))) obj_add_rot(R.miss[i].x >> 8, R.miss[i].y >> 8, S_MISSILE, R.miss[i].ang >> 4);
    for (int i = 0; i < MAX_CRATES; i++) if (R.crates[i].on) obj_add(R.crates[i].x >> 8, R.crates[i].y >> 8, S_CRATE, 1, (tick >> 4) & 1 ? PB_GOLD : 0, 0);
    for (int i = 0; i < MAX_CACHES; i++) if (R.caches[i].on) obj_add(R.caches[i].x >> 8, R.caches[i].y >> 8, (tick >> 3) & 1 ? S_CACHE_B : S_CACHE, 1, PB_CACHE, 0);
    if (R.powerup.on && (R.powerup.t < 480 || (tick & 4))) obj_add(R.powerup.x >> 8, R.powerup.y >> 8, S_POWER + R.powerup.k, 0, PB_RELIC, 0);
    for (int i = 0; i < MAX_SHOTS; i++) if (R.shots[i].on) {
        Shot *s = &R.shots[i];
        if (s->spr == SPR_AIM) obj_add_rot((s->x >> 8) + 4, (s->y >> 8) + 4, S_BULLET, (s->ang + 4) & 0xF8);   // rear shots point along their path
        else obj_add(s->x >> 8, s->y >> 8, s->spr == SPR_LASER ? S_LASER : S_BULLET, 0, 0, 0);
    }
    for (int i = 0; i < 3; i++) if (R.discs[i].on) obj_add((R.discs[i].x >> 8) - 4, (R.discs[i].y >> 8) - 4, (R.discs[i].spin >> 1) & 1 ? S_DISC1 : S_DISC0, 0, R.discs[i].charged ? PB_GOLD : PB_FX, 0);
    for (int i = 0; i < MAX_BOLTS; i++) if (R.bolts[i].t) {
        Bolt *b = &R.bolts[i];
        for (int k = 1; k < 4; k++) {
            int j = ((b->t & 2) ? 1 : -1) * ((k * 37 + b->t * 13) % 7 - 3);
            obj_add(b->x1 + (b->x2 - b->x1) * k / 4 + j - 4, b->y1 + (b->y2 - b->y1) * k / 4 - j - 4, S_BOLTDOT, 0, 0, 0);
        }
    }
    for (int q = 0; q < 3; q++) if (R.beams[q].on) {
        Enemy *e = &R.en[R.beams[q].idx];
        int x1 = pcx, y1 = sy + 2, x2 = ecx(e), y2 = ecy(e), n = imin(8, ilen(x2 - x1, y2 - y1) / 12 + 1);
        for (int k = 1; k <= n; k++) obj_add(x1 + (x2 - x1) * k / n - 4, y1 + (y2 - y1) * k / n - 4, S_BEAMDOT, 0, 0, 0);
    }
    if (alive && R.novaT) {
        int r = R.novaR * (15 - R.novaT) / 14, n = R.evo[3] ? 16 : 12;
        for (int k = 0; k < n; k++) {
            int a = k * 256 / n + (int)tick;
            obj_add(sx + 4 + (icos(a) * r >> 8), sy + 4 + (isin(a) * r >> 8), S_SPARK, 0, 0, 0);
        }
    }
    for (int i = 0; i < MAX_MINES; i++) if (R.mines[i].on) {
        Mine *m = &R.mines[i];
        obj_add((m->x >> 8) - 4, (m->y >> 8) - 4, m->t > 20 && ((m->t >> 3) & 1) ? S_MINE_RED : S_MINE, 0, 0, 0);
    }
    for (int i = 0; i < MAX_BOOMS; i++) if (R.booms[i].on) obj_add(R.booms[i].x, R.booms[i].y, S_BOOM, 1, 0, (R.booms[i].t >> 2) & 1);
    for (int i = 0; i < MAX_BITS; i++) if (R.bits[i].on) obj_add(R.bits[i].x >> 8, R.bits[i].y >> 8, S_SCRAP, 0, 0, 0);
    for (int i = 0; i < MAX_GEMS; i++) if (R.gems[i].on) obj_add(R.gems[i].x >> 8, R.gems[i].y >> 8, S_GEM, 0, R.gems[i].big ? PB_GOLD : 0, 0);
    // Dart landing reticles (while spinning in) and charge lanes (while aiming/locked)
    for (int i = 0; i < BOSS_SLOT; i++) {
        Enemy *e = &R.en[i];
        if (!e->on || e->type != E_DART) continue;
        if (e->phase == 0) {
            obj_add(e->hx - 8, e->hy - 8, S_RING + ((tick & 4) ? 5 : 2) * 16, 2, PB_FX, 0);
            if (tick & 2) obj_add(e->hx + 4, e->hy + 4, S_LANEDOT, 0, 0, 0);
            continue;
        }
        if (e->phase != 1 && e->phase != 2) continue;
        if (e->phase == 1 ? (tick & 3) : (tick & 2)) continue;
        int a = e->rot >> 8, x = ecx(e), y = ecy(e);
        for (int k = 1; k <= 8; k++) obj_add(x + (icos(a) * k * 16 >> 8) - 4, y + (isin(a) * k * 16 >> 8) - 4, S_LANEDOT, 0, 0, 0);
    }
    for (int i = 0; i < MAX_VORT; i++) if (R.vort[i].on) {
        Vort *v = &R.vort[i];
        int vx = v->x >> 8, vy = v->y >> 8, Rr = v->R >> 8;
        obj_add(vx - 4, vy - 4, S_VCORE, 0, PB_FX, 0);
        for (int k = 0; k < 6; k++) {
            int f = (int)((tick + k * 8) % 48), rr = Rr * (48 - f) * 9 / 480 + 5, a = k * 43 + f * 122 / 48;
            obj_add(vx + (icos(a) * rr >> 8) - 4, vy + (isin(a) * rr >> 8) - 4, k & 1 ? S_MOTE2 : S_MOTE, 0, PB_FX, 0);
        }
    }
    for (int i = 0; i < MAX_WAKE; i++) if (R.wake[i].on) {
        Wake *p = &R.wake[i];
        int k = p->t * 100 / p->life;
        obj_add(p->x - 4, p->y - 4, k > 70 ? S_FIRE0 : k > 45 ? S_FIRE1 : k > 20 ? S_FIRE2 : S_FIRE3, 0, 0, 0);
    }
}
static void draw_sprites(void) {
    oam_n = 0; aff_n = 0; oam_want = 0;
    ofs_x = ofs_y = 0;
    if (state == ST_LEVELUP) {
        for (int i = 0; i < nchoice; i++) draw_icon(choice[i], 16, (6 + i * 3) * 8, 0);
    }
    if (state == ST_PAUSE) for (int k = 0; k < R.nrel; k++) obj_add_p(56 + k * 10, pause_rel_y, S_RELIC + R.relics[k], 0, PB_RELIC, 0, 0);
    if (state == ST_PLAY || state == ST_LEVELUP || state == ST_OVER || state == ST_PAUSE || state == ST_CONFIRM || state == ST_VICTORY) {
        if (R.shake && sv.shake_on && (state == ST_PLAY || state == ST_OVER)) {
            int k = R.shake / 4 > 4 ? 4 : R.shake / 4;
            if (k) { ofs_x = rnd(2 * k + 1) - k; ofs_y = rnd(2 * k + 1) - k; }
        }
        draw_world();
    }
    if ((u32)oam_want > dbg_oam_peak) dbg_oam_peak = (u32)oam_want;
}

// ---------------------------------------------------------------- HUD and banners
static void draw_hud(void) {
    char b[24];
    clear_rows(0, 1);
    put_text(0, 0, "LV"); fmt_num(b, (u32)imin(R.lv, 99), 2); put_text(2, 0, b);
    put_text_ex(5, 0, "HP", T_FONT_BASE, C_GREY);
    fmt_dec(b, (u32)imax(0, R.hp)); put_text_ex(7, 0, b, T_FONT_BASE, R.hp <= 1 ? C_RED : C_WHITE);
    int n = str_len(b); put_text_ex(7 + n, 0, "/", T_FONT_BASE, C_GREY); fmt_dec(b, (u32)R.maxhp); put_text_ex(8 + n, 0, b, T_FONT_BASE, C_GREY);
    fmt_time(b, secs()); put_text_ex(13, 0, b, T_FONT_BASE, R.endless ? C_ORANGE : C_WHITE);
    if (R.threat) { b[0] = 'T'; fmt_dec(b + 1, (u32)R.threat); put_text_ex(19, 0, b, T_FONT_BASE, C_GREY); }
    fmt_num(b, R.score > 9999999 ? 9999999 : R.score, 7); put_text(23, 0, b);
    vu16 *map = SCREENBLK(SB_HUD);
    int fill = R.xp * 240 / R.need;
    for (int x = 0; x < 30; x++) map[19 * 32 + x] = (u16)(T_XPBAR + clamp(fill - x * 8, 0, 8));
    Enemy *bo = &R.en[BOSS_SLOT];
    if (bo->on && state != ST_OVER) {
        int bank = R.boss_kind == K_DREAD ? C_ORANGE : R.boss_kind == K_HIVE ? C_LIME : C_RED;
        put_text_ex(0, 1, dex_ename[R.boss_kind], T_FONT_BASE, bank);
        put_bar(15, 1, 15, bo->hp, R.boss_maxhp, bank, 0);
        if (R.boss_kind == K_DREAD) { b[0] = 'P'; b[1] = (char)('0' + R.boss_ph); b[2] = 0; put_text_ex(12, 1, b, T_FONT_BASE, C_ORANGE); }
    }
    // bottom line: streak/flow on the left, dash in the middle, ultimate on the right
    clear_rows(18, 18);
    if (R.streak >= 10) {
        int m = streak_mul2(), fl = flow_tier(); b[0] = 0;
        if (m > 2) { str_cat(b, "X"); cat_dec(b, (u32)(m / 2)); if (m & 1) str_cat(b, ".5"); str_cat(b, " "); }
        str_cat(b, fl == 2 ? "HYPR " : fl == 1 ? "FLOW " : "STK "); cat_dec(b, (u32)R.streak);
        put_text_ex(0, 18, b, T_FONT_BASE, fl == 2 ? C_ORANGE : fl == 1 || m > 2 ? C_YELLOW : C_GREY);
    }
    if (R.dashT > 0) put_text_ex(14, 18, "DASH!", T_FONT_BASE, C_WHITE);
    else if (R.dashCd <= 0) put_text_ex(14, 18, "B:DSH", T_FONT_BASE, C_CYAN);
    else { b[0] = 0; str_cat(b, "DSH "); cat_dec(b, (u32)(R.dashCd + 59) / 60); put_text_ex(14, 18, b, T_FONT_BASE, C_DIM); }
    if (R.ultT > 0) { put_text_ex(21, 18, "ULT", T_FONT_BASE, C_WHITE); put_bar(25, 18, 5, R.ultT, ULTS[R.ship].dur, C_WHITE, 0); }
    else if (R.ult >= 1000) put_text_ex(21, 18, (tick & 16) ? "ULT  A!" : "ULT READY", T_FONT_BASE, C_YELLOW);
    else { put_text_ex(21, 18, "ULT", T_FONT_BASE, C_GREY); put_bar(25, 18, 5, R.ult, 1000, C_CYAN, 0); }
}
static void draw_overlays(void) {
    char b[32];
    clear_rows(2, 17);
    for (int i = 0; i < R.nbanner && i < 2; i++) {
        const Mission *m = &MISSIONS[R.banner_m[i]];
        b[0] = 0; str_cat(b, "MISSION: "); str_cat(b, m->name);
        put_center_ex(2 + i * 2, b, C_CYAN);
        b[0] = 0;
        if (m->ship >= 0) { str_cat(b, SHIPS[m->ship].name); str_cat(b, " UNLOCKED"); }
        else { str_cat(b, "+"); cat_dec(b, m->reward); str_cat(b, " SCRAP"); }
        put_center_ex(3 + i * 2, b, C_WHITE);
    }
    if (R.ultBanner) { b[0] = 0; str_cat(b, ULTS[R.ship].name); str_cat(b, "!"); put_bigc(6, b, C_YELLOW); }
    if (R.warn && ((tick >> 3) & 1)) {
        put_bigc(7, "WARNING", C_RED);
        b[0] = 0; str_cat(b, R.warn_final ? "DREADNOUGHT" : dex_ename[next_boss_kind()]); str_cat(b, " APPROACHING");
        put_center(10, b);
    }
    if (R.secBanner && R.frames > 120 && !R.warn && R.sector) {
        b[0] = 0; str_cat(b, "EVENT: "); str_cat(b, SECTOR_NAME[R.sector]);
        put_center_ex(12, b, EV_BAD(R.sector) ? C_ORANGE : C_LIME); put_center_ex(13, SECTOR_DESC[R.sector], C_GREY);
    }
    if (R.sector) {
        b[0] = 0; str_cat(b, SECTOR_NAME[R.sector]); str_cat(b, " "); cat_dec(b, (u32)(R.evT + 59) / 60);
        put_center_ex(16, b, EV_BAD(R.sector) ? C_ORANGE : C_LIME);
    }
    if (R.note_t && (R.note_t > 10 || (tick & 2))) put_center_ex(15, R.note, R.note_bank);
    b[0] = 0;
    for (int k = 0; k < 3; k++) if (R.power[k] > 0) {
        if (b[0]) str_cat(b, "  ");
        str_cat(b, POWER_NAME[k]); str_cat(b, " "); cat_dec(b, (u32)(R.power[k] + 59) / 60);
    }
    if (b[0]) put_center_ex(17, b, C_ORANGE);
}

// ---------------------------------------------------------------- run screens: level up, pause, game over, victory
static void draw_lpanel(void) { fill_panel(1, 3, 28, 16); }
static int evo_hint(int id, char *out) {
    out[0] = 0;
    if (id >= UP_N) return 0;
    if (is_weapon(id)) {
        for (int k = 0; k < 12; k++) if (EVOS[k].base == id) {
            if (R.evo[k] || !R.L[EVOS[k].pass]) return 0;
            if (R.L[id] + 1 >= up_max(id) && R.L[EVOS[k].pass] >= 2) { str_cat(out, "EVO READY! (CRATE)"); return C_GOLD; }
            str_cat(out, "EVO WITH "); str_cat(out, up_name[EVOS[k].pass]); return C_CYAN;
        }
        return 0;
    }
    int first = -1;
    for (int k = 0; k < 12; k++) if (EVOS[k].pass == id && R.L[EVOS[k].base] > 0 && !R.evo[k]) {
        if (R.L[EVOS[k].base] >= up_max(EVOS[k].base) && R.L[id] + 1 >= 2) { str_cat(out, "EVO READY! (CRATE)"); return C_GOLD; }
        if (first < 0) first = EVOS[k].base;
    }
    if (first >= 0) { str_cat(out, "EVOLVES "); str_cat(out, up_name[first]); return C_CYAN; }
    return 0;
}
static void draw_choices(void) {
    char b[28];
    draw_lpanel();
    put_pcenter(4, lu_ban ? "BANISH WHICH?" : lu_title, lu_ban ? C_PINK : lu_mode == 1 ? C_CYAN : lu_mode == 2 ? C_PURPLE : C_YELLOW);
    if (lu_mode != 2 && !lu_ban) { b[0] = 0; str_cat(b, "WPN "); cat_dec(b, (u32)weapons_held()); str_cat(b, "/4"); put_pright(27, 5, b, C_DIM); }
    for (int i = 0; i < nchoice; i++) {
        int id = choice[i], y = 6 + i * 3, on = i == cursor;
        int isevo = id >= EVO && id < RELIC, isrel = id >= RELIC && id < RELIC_SKIP, skip = id == RELIC_SKIP;
        put_ptext(1, y, on ? ">" : " ", lu_ban ? C_PINK : C_YELLOW);
        const char *name, *d, *tag = "";
        int tb = C_GREY;
        if (id >= RISK) { name = RISK_NAME[id - RISK]; d = RISK_DESC[id - RISK]; tag = "RISK"; tb = C_RED; }
        else if (isrel || skip) {
            name = skip ? "LEAVE IT" : RELIC_NAME[id - RELIC]; d = skip ? "+300 POINTS" : RELIC_DESC[id - RELIC];
            if (isrel) { tag = "RELIC"; tb = C_PURPLE; }
        } else if (isevo) { name = EVOS[id - EVO].name; d = EVOS[id - EVO].desc; tag = "EVOLVE"; tb = C_GOLD; }
        else if (id == REPAIR) { name = "REPAIR KIT"; d = repair_amt() == 1 ? "REPAIR 1 HP +500 PTS" : "REPAIR 2 HP +500 PTS"; }
        else {
            name = up_name[id]; d = up_line(id, R.L[id]);
            if (is_weapon(id) && !R.L[id]) { tag = "NEW"; tb = C_CYAN; }
            else { b[0] = 'L'; b[1] = 'V'; b[2] = (char)('1' + R.L[id]); b[3] = 0; tag = b; tb = on ? C_YELLOW : C_GREY; }
        }
        int dim = lu_ban && !banishable(id);
        put_ptext(4, y, name, dim ? C_DIM : lu_ban && on ? C_PINK : isevo || on ? C_YELLOW : C_WHITE);
        if (is_weapon(id) && id < UP_N && stars_of(id)) {
            char st[6]; int n = stars_of(id); for (int k = 0; k < n; k++) st[k] = '*'; st[n] = 0;
            put_ptext(5 + str_len(name), y, st, C_GOLD);
        }
        put_pright(27, y, tag, dim ? C_DIM : tb);
        put_ptext(4, y + 1, d, dim ? C_DIM : id >= RISK ? C_PINK : C_GREY);
        if (!dim) { char eh[26]; int eb = evo_hint(id, eh); if (eb) put_ptext(4, y + 2, eh, eb); }
    }
    if (lu_mode == 2) {
        b[0] = 0; str_cat(b, "RELICS "); cat_dec(b, (u32)R.nrel); str_cat(b, "/10"); put_ptext(2, 15, b, C_DIM);
        put_pright(27, 15, "B LEAVE +300", C_GREY);
        return;
    }
    b[0] = 0; str_cat(b, "SEL SKIP"); if (can_skip()) { str_cat(b, "+"); cat_dec(b, (u32)skip_scrap()); }
    put_ptext(2, 15, b, can_skip() ? C_YELLOW : C_SLATE);
    b[0] = 0; str_cat(b, lu_ban ? "L UNDO" : "L BAN"); if (!lu_ban && R.banish) { str_cat(b, " "); cat_dec(b, (u32)R.banish); }
    put_ptext(13, 15, b, can_banish() || lu_ban ? C_PINK : C_SLATE);
    b[0] = 0; str_cat(b, "B ROLL"); if (R.rerolls) { str_cat(b, " "); cat_dec(b, (u32)R.rerolls); }
    put_pright(27, 15, b, can_reroll() ? C_CYAN : C_SLATE);
}
static int pause_sel;
static void draw_pause(void) {
    char b[32];
    full_panel();
    put_ptext(1, 1, "PAUSED", C_YELLOW);
    b[0] = 0; str_cat(b, SHIPS[R.ship].name); str_cat(b, " ");
    fmt_time(b + str_len(b), secs());
    if (R.threat) { str_cat(b, " T"); cat_dec(b, (u32)R.threat); }
    if (R.endless) str_cat(b, " ENDLESS");
    put_pright(28, 1, b, R.endless ? C_ORANGE : C_GREY);
    put_ptext(1, 3, "BUILD", C_YELLOW); put_pright(23, 3, "DAMAGE", C_DIM); put_pright(28, 3, "DPS", C_DIM);
    u32 t = imax(1, (int)secs()), total = 0;
    for (int i = 0; i < SRC_N; i++) total += (u32)R.dmgBy[i] >> 8;
    // weapons held, then other sources, by damage
    int ids[SRC_N], n = 0;
    for (int i = 0; i < SRC_N; i++) if ((i < UP_N && is_weapon(i) && R.L[i]) || (i >= UP_N && R.dmgBy[i] >= 256)) ids[n++] = i;
    for (int i = 1; i < n; i++) for (int j = i; j > 0 && R.dmgBy[ids[j]] > R.dmgBy[ids[j - 1]]; j--) { int x = ids[j]; ids[j] = ids[j - 1]; ids[j - 1] = x; }
    int y = 4;
    for (int q = 0; q < n && q < 8; q++, y++) {
        int id = ids[q]; const char *label = up_name[id]; const char *tag = "";
        int tb = C_GREY;
        if (id < UP_N) {
            int ek = -1; for (int k = 0; k < 12; k++) if (EVOS[k].base == id) ek = k;
            if (ek >= 0 && R.evo[ek]) { label = EVOS[ek].name; tag = "EVO"; tb = C_GOLD; }
            else { b[0] = 'L'; b[1] = 'V'; b[2] = (char)('0' + R.L[id]); b[3] = 0; tag = b; }
        }
        put_ptext(1, y, label, id < UP_N ? C_WHITE : C_GREY);
        put_ptext(15, y, tag, tb);
        char v[12]; fmt_k(v, (u32)R.dmgBy[id] >> 8); put_pright(23, y, v, C_YELLOW);
        fmt_dec(v, ((u32)R.dmgBy[id] >> 8) / t); put_pright(28, y, v, C_CYAN);
    }
    put_ptext(1, y, "TOTAL", C_GREY);
    { char v[12]; fmt_k(v, total); put_pright(23, y, v, C_YELLOW); fmt_dec(v, total / t); put_pright(28, y, v, C_CYAN); }
    y += 2;
    static const char *const SHORT[6] = { "HULL", "THRUST", "MAGNET", "CLOCK", "AMP", "FUEL" };
    b[0] = 0;
    for (int i = 0; i < 6; i++) if (R.L[PASSIVES[i]]) { if (b[0]) str_cat(b, " "); str_cat(b, SHORT[i]); cat_dec(b, R.L[PASSIVES[i]]); }
    put_ptext(1, y, b[0] ? b : "NO PASSIVES YET", C_DIM);
    y++;
    if (R.nrel) { put_ptext(1, y, "RELICS", C_PURPLE); pause_rel_y = y * 8; }
    static const char *const OPT[3] = { "RESUME", "SETTINGS", "QUIT" };
    for (int i = 0; i < 3; i++) {
        int x = 2 + i * 9;
        put_ptext(x, 17, pause_sel == i ? ">" : " ", C_YELLOW);
        put_ptext(x + 1, 17, OPT[i], pause_sel == i ? C_YELLOW : i == 2 ? C_PINK : C_WHITE);
    }
}
static void open_pause(void) { state = ST_PAUSE; pause_sel = 0; save_live(1); draw_pause(); }
static int confirm_sel;
static void draw_confirm(void) {
    clear_rows(0, 19);
    fill_panel(3, 6, 26, 13);
    put_pcenter(7, "END THIS RUN?", C_PINK);
    put_pcenter(9, "YOU KEEP THE SCRAP EARNED", C_GREY);
    put_ptext(6, 11, confirm_sel == 0 ? ">KEEP FLYING" : " KEEP FLYING", confirm_sel == 0 ? C_YELLOW : C_WHITE);
    put_ptext(18, 11, confirm_sel == 1 ? ">END RUN" : " END RUN", confirm_sel == 1 ? C_YELLOW : C_PINK);
}
static int victory_sel;
static void draw_victory(void) {
    char b[32];
    clear_rows(0, 19);
    fill_panel(1, 3, 28, 16);
    put_bigc(5, "VICTORY", C_GOLD);
    put_pcenter(8, "THE DREADNOUGHT IS DESTROYED", C_WHITE);
    b[0] = 0; str_cat(b, "+"); cat_dec(b, (u32)(150 * (4 + R.threat) / 4)); str_cat(b, " SCRAP BONUS"); put_pcenter(10, b, C_CYAN);
    if (R.unlocked) { b[0] = 0; str_cat(b, "THREAT "); cat_dec(b, (u32)R.threat + 1); str_cat(b, " UNLOCKED"); put_pcenter(11, b, C_ORANGE); }
    put_ptext(3, 14, victory_sel == 0 ? ">KEEP GOING" : " KEEP GOING", victory_sel == 0 ? C_YELLOW : C_WHITE);
    put_ptext(17, 14, victory_sel == 1 ? ">END RUN" : " END RUN", victory_sel == 1 ? C_YELLOW : C_WHITE);
    put_pcenter(15, "ENDLESS: TOUGHER EVERY MINUTE", C_DIM);
}
static void open_victory(void) { state = ST_VICTORY; victory_sel = 0; save_live(1); draw_victory(); }
static int can_afford_hangar(void) {
    for (int i = 0; i < META_N; i++) if (sv.rank[i] < meta_max[i] && sv.scrap >= meta_cost[i][sv.rank[i]]) return 1;
    return 0;
}
static void draw_over_btns(void) {
    int aff = can_afford_hangar();
    static const char *const OPT[3] = { "RETRY", "HANGAR", "TITLE" };
    for (int i = 0; i < 3; i++) {
        int x = 3 + i * 9;
        put_ptext(x, 17, over_sel == i ? ">" : " ", C_YELLOW);
        put_ptext(x + 1, 17, i == 1 && aff ? "HANGAR!" : OPT[i], over_sel == i ? C_YELLOW : i == 1 && aff ? C_CYAN : C_WHITE);
    }
}
static void draw_over(void) {
    char b[32];
    clear_rows(0, 19);
    fill_panel(1, 1, 28, 18);
    put_pcenter(2, R.won && !R.endless ? "VICTORY" : R.won ? "ENDLESS RUN OVER" : R.quit ? "RUN ENDED" : "SHIP DESTROYED",
                R.won ? C_GOLD : C_PINK);
    put_ptext(3, 4, "TIME", C_GREY); fmt_time(b, secs()); put_pright(26, 4, b, C_YELLOW);
    put_ptext(3, 5, "LEVEL", C_GREY); fmt_dec(b, (u32)R.lv); put_pright(26, 5, b, C_YELLOW);
    put_ptext(3, 6, "SCORE", C_GREY); fmt_num(b, R.score, 7); if (R.new_best) str_cat(b, " BEST!"); put_pright(26, 6, b, R.new_best ? C_ORANGE : C_YELLOW);
    put_ptext(3, 7, "BEST STREAK", C_GREY); fmt_dec(b, (u32)R.bestStreak); if (R.graze) { str_cat(b, " GRZ "); cat_dec(b, (u32)R.graze); } put_pright(26, 7, b, C_YELLOW);
    put_ptext(3, 8, "SCRAP EARNED", C_GREY); b[0] = '+'; fmt_dec(b + 1, (u32)R.payout); put_pright(26, 8, b, C_CYAN);
    put_ptext(3, 9, "SCRAP BANK", C_GREY); fmt_dec(b, sv.scrap); put_pright(26, 9, b, C_CYAN);
    // top damage sources
    int ids[SRC_N], n = 0; u32 top = 1;
    for (int i = 0; i < SRC_N; i++) if (R.dmgBy[i] >= 256) ids[n++] = i;
    for (int i = 1; i < n; i++) for (int j = i; j > 0 && R.dmgBy[ids[j]] > R.dmgBy[ids[j - 1]]; j--) { int x = ids[j]; ids[j] = ids[j - 1]; ids[j - 1] = x; }
    if (n) top = (u32)R.dmgBy[ids[0]] >> 8;
    put_ptext(3, 11, "DAMAGE BY WEAPON", C_YELLOW);
    for (int q = 0; q < n && q < 3; q++) {
        u32 v = (u32)R.dmgBy[ids[q]] >> 8;
        put_ptext(3, 12 + q, up_name[ids[q]], C_GREY);
        put_bar(15, 12 + q, 6, (int)(v * 100 / top), 100, q == 0 ? C_YELLOW : C_CYAN, 1);
        fmt_k(b, v); put_pright(26, 12 + q, b, C_WHITE);
    }
    int y = 15;
    if (R.ndone) { b[0] = 0; cat_dec(b, R.ndone); str_cat(b, R.ndone > 1 ? " MISSIONS COMPLETE" : " MISSION COMPLETE"); put_pcenter(y++, b, C_CYAN); }
    for (int i = 0; i < 2 && y < 17; i++) if (over_msg[i][0]) put_pcenter(y++, over_msg[i], C_CYAN);
    if (y < 17 && can_afford_hangar()) put_pcenter(y++, "HANGAR UPGRADE READY!", C_GOLD);
    if (!over_delay) draw_over_btns();
}

// ---------------------------------------------------------------- menus
static char toast[30]; static int toast_t, toast_bank;
static void say(const char *a, const char *b, int bank) { toast[0] = 0; str_cat(toast, a); if (b) str_cat(toast, b); toast_t = 180; toast_bank = bank; }
static void hint(const char *s) { put_pcenter(19, s, C_DIM); }
static void menu_row(int x, int y, const char *s, int on, int bank) {
    put_ptext(x - 1, y, on ? ">" : " ", C_YELLOW);
    put_ptext(x, y, s, on ? C_YELLOW : bank);
}
static int nav(int sel, int n) {
    if (pressed(KEY_UP)) { sfx_select(); return (sel + n - 1) % n; }
    if (pressed(KEY_DOWN)) { sfx_select(); return (sel + 1) % n; }
    return sel;
}
static int dex_total(int *found) {
    int f = popcount(sv.dex_u & 0x3FFFF) + popcount(sv.evos & 0xFFF) + popcount(sv.dex_r & 0x3FF);
    for (int i = 0; i < 11; i++) if (sv.ek[i]) f++;
    *found = f; return 18 + 12 + 10 + 11;
}
static int new_skins(void) { int n = 0; for (int k = 0; k < SKIN_N; k++) if (skin_unlocked(k) && !(sv.seen >> k & 1)) n++; return n; }

// Title
static int title_sel;
static void draw_title(void) {
    char b[30];
    clear_rows(0, 19);
    put_bigc(1, "STARDRIFT", C_YELLOW);
    put_center_ex(4, "ROGUE RUN", C_CYAN);
    int found, all = dex_total(&found);
    static const char *const ROWS[7] = { "START RUN", "HANGAR", "MISSIONS", "CODEX", "SKINS", "RECORDS", "SETTINGS" };
    for (int i = 0; i < 7; i++) {
        int y = 9 + i, on = title_sel == i;
        put_text_ex(9, y, on ? ">" : " ", T_FONT_BASE, C_YELLOW);
        put_text_ex(10, y, ROWS[i], T_FONT_BASE, on ? C_YELLOW : C_WHITE);
        b[0] = 0;
        if (i == 1) cat_dec(b, sv.scrap);
        if (i == 2) { cat_dec(b, (u32)popcount(sv.missions)); str_cat(b, "/15"); }
        if (i == 3) { cat_dec(b, (u32)found); str_cat(b, "/"); cat_dec(b, (u32)all); }
        if (i == 4 && new_skins()) str_cat(b, "NEW!");
        put_text_ex(19, y, b, T_FONT_BASE, i == 1 ? C_YELLOW : C_CYAN);
    }
    if (sv.best_score) {
        put_text_ex(5, 17, "BEST", T_FONT_BASE, C_GREY); fmt_num(b, sv.best_score, 7); put_text(10, 17, b);
        fmt_time(b, sv.best_secs); put_text(19, 17, b);
    }
    if (toast_t) put_center_ex(18, toast, toast_bank);
    put_text_ex(26, 19, VERSION, T_FONT_BASE, C_DIM);
}
static void open_title(void) { state = ST_TITLE; game_palettes(); set_backdrop(0); draw_title(); }

// Ship select, with the threat level
static int ship_sel;
static void draw_ships(void) {
    char b[30];
    full_panel();
    put_ptext(1, 0, "CHOOSE YOUR SHIP", C_YELLOW);
    b[0] = 0; str_cat(b, "THREAT "); cat_dec(b, sv.threat);
    put_ptext(1, 2, sv.threat ? "<" : " ", C_DIM);
    put_ptext(2, 2, b, sv.threat ? C_ORANGE : C_WHITE);
    put_ptext(3 + str_len(b) - 1, 2, sv.threat_max > sv.threat ? ">" : " ", C_DIM);
    if (sv.threat) { b[0] = 0; str_cat(b, "+"); cat_dec(b, 25u * sv.threat); str_cat(b, "% SCRAP"); put_pright(28, 2, b, C_CYAN); }
    else if (!sv.threat_max) put_pright(28, 2, "WIN TO RAISE", C_DIM);
    put_ptext(2, 3, THREAT_MODS[sv.threat], C_GREY);
    for (int i = 0; i < 4; i++) {
        int y = 5 + i * 3, on = ship_sel == i, ok = ship_unlocked(i);
        put_ptext(0, y, on ? ">" : " ", C_YELLOW);
        put_ptext(4, y, SHIPS[i].name, !ok ? C_DIM : on ? C_YELLOW : C_WHITE);
        if (!ok) {
            put_pright(28, y, "LOCKED", C_PINK);
            b[0] = 0; str_cat(b, "MISSION: "); str_cat(b, MISSIONS[SHIPS[i].unlock].name); put_ptext(4, y + 1, b, C_DIM);
        } else {
            put_ptext(4, y + 1, SHIPS[i].desc, C_GREY);
            b[0] = 0; str_cat(b, "ULT "); str_cat(b, ULTS[i].name); put_pright(28, y, b, C_CYAN);
        }
    }
    hint("A LAUNCH  SELECT SKINS  B BACK");
}
static void open_ships(void) {
    state = ST_SHIPS; ship_sel = ship_unlocked(sv.ship) ? sv.ship : 0;
    for (int i = 0; i < 4; i++) load_skin(PB_ELITE + i, ship_skin(i));   // borrow enemy banks for the four hulls
    draw_ships();
}
static void set_threat(int d) {
    int v = clamp(sv.threat + d, 0, sv.threat_max);
    if (v == sv.threat) { sfx_denied(); return; }
    sv.threat = (u8)v; write_save(); sfx_select(); draw_ships();
}

// Skins
static int skin_ship, skin_sel, skin_from;
static void draw_skins(void) {
    char b[30];
    full_panel();
    b[0] = 0; str_cat(b, "SKINS: "); str_cat(b, SHIPS[skin_ship].name);
    put_ptext(1, 0, b, C_YELLOW); put_pright(28, 0, "L/R SHIP", C_DIM);
    for (int k = 0; k < SKIN_N; k++) {
        int x = k < 8 ? 2 : 16, y = 2 + (k & 7), ok = skin_unlocked(k), on = skin_sel == k;
        put_ptext(x - 1, y, on ? ">" : " ", C_YELLOW);
        put_ptext(x, y, skin_names[k], !ok ? C_SLATE : on ? C_YELLOW : ship_skin(skin_ship) == k ? C_CYAN : C_WHITE);
        if (ship_skin(skin_ship) == k) put_ptext(x + str_len(skin_names[k]) + 1, y, "*", C_CYAN);
    }
    int k = skin_sel;
    put_pcenter(11, skin_names[k], skin_unlocked(k) ? C_WHITE : C_DIM);
    if (k < 4) {
        if (ship_unlocked(k)) { b[0] = 0; str_cat(b, SHIPS[k].name); str_cat(b, "'S OWN HULL"); }
        else { b[0] = 0; str_cat(b, "UNLOCK "); str_cat(b, SHIPS[k].name); }
        put_pcenter(16, b, C_GREY);
    } else {
        u32 c, n; skin_progress(k, &c, &n);
        put_pcenter(16, SKIN_GOAL[k], C_GREY);
        b[0] = 0; if (c > n) c = n; cat_dec(b, c); str_cat(b, "/"); cat_dec(b, n);
        put_pcenter(17, b, c >= n ? C_CYAN : C_PINK);
    }
    if (ship_skin(skin_ship) == k) put_pcenter(18, "EQUIPPED", C_CYAN);
    else if (skin_unlocked(k)) put_pcenter(18, "A EQUIP", C_YELLOW);
    else put_pcenter(18, "LOCKED", C_PINK);
    hint("B BACK");
    load_skin(PB_SKIN, k);
    if (skin_unlocked(k) && !(sv.seen >> k & 1)) { sv.seen |= 1u << k; write_save(); }
}
static void open_skins(int ship, int from) {
    if (!ship_unlocked(ship)) ship = 0;
    skin_from = from; skin_ship = ship; skin_sel = ship_skin(ship); state = ST_SKINS; draw_skins();
}

// Hangar
static int hangar_sel, hangar_sell, reset_arm;
static u32 refund_all(void) { u32 t = 0; for (int i = 0; i < META_N; i++) for (int r = 0; r < sv.rank[i]; r++) t += meta_cost[i][r]; return t; }
static void draw_hangar(void) {
    char b[30];
    full_panel();
    put_ptext(1, 0, "HANGAR", C_YELLOW);
    put_ptext(8, 0, hangar_sell ? "SELL" : "BUY", hangar_sell ? C_PINK : C_CYAN);
    b[0] = 0; cat_dec(b, sv.scrap); str_cat(b, " SCRAP"); put_pright(28, 0, b, C_YELLOW);
    vu16 *map = SCREENBLK(SB_HUD);
    for (int i = 0; i < META_N; i++) {
        int y = 2 + i, on = i == hangar_sel, k = sv.rank[i], max = meta_max[i];
        put_ptext(0, y, on ? ">" : " ", C_YELLOW);
        put_ptext(1, y, meta_name[i], on ? C_YELLOW : C_WHITE);
        for (int j = 0; j < max; j++) map[y * 32 + 14 + j] = (u16)(T_PIP + (j < k ? 0 : 1));
        int bank;
        if (hangar_sell) {
            if (k) { b[0] = '+'; fmt_dec(b + 1, meta_cost[i][k - 1]); bank = C_CYAN; } else { b[0] = '-'; b[1] = 0; bank = C_DIM; }
        } else if (k >= max) { b[0] = 0; str_cat(b, "MAX"); bank = C_CYAN; }
        else { fmt_dec(b, meta_cost[i][k]); bank = sv.scrap >= meta_cost[i][k] ? C_YELLOW : C_PINK; }
        put_pright(28, y, b, bank);
    }
    put_ptext(1, 13, meta_desc[hangar_sel], C_GREY);
    if (toast_t) put_ptext(1, 15, toast, toast_bank);
    put_pcenter(17, hangar_sell ? "A SELL  R BUY MODE" : "A BUY  R SELL MODE", C_DIM);
    hint("SEL RESET ALL  B BACK");
}
static void buy_meta(int i) {
    char b[8];
    int r = sv.rank[i];
    if (r >= meta_max[i]) { say(meta_name[i], " IS MAXED", C_GREY); sfx_denied(); return; }
    u32 cost = meta_cost[i][r];
    if (sv.scrap < cost) { fmt_dec(b, cost); say("NEED ", b, C_PINK); str_cat(toast, " SCRAP"); sfx_denied(); return; }
    sv.scrap -= cost; sv.rank[i] = (u8)(r + 1); write_save();
    sfx_buy();
    fmt_dec(b, (u32)(r + 1)); say(meta_name[i], " RANK ", C_YELLOW); str_cat(toast, b);
}
// Selling refunds the full price of the top rank, so scrap can move between upgrades freely.
static void sell_meta(int i) {
    char b[8];
    int r = sv.rank[i];
    if (r <= 0) { say("NOTHING TO SELL", 0, C_GREY); sfx_denied(); return; }
    u32 back = meta_cost[i][r - 1];
    sv.scrap += back; sv.rank[i] = (u8)(r - 1); write_save();
    sfx_select(); fmt_dec(b, back); say("SOLD FOR ", b, C_CYAN); str_cat(toast, " SCRAP");
}
static void reset_meta(void) {
    char b[10];
    u32 total = refund_all();
    if (!total) { say("NOTHING TO RESET", 0, C_GREY); sfx_denied(); return; }
    if (!reset_arm) { reset_arm = 180; fmt_dec(b, total); say("SEL AGAIN: REFUND ", b, C_PINK); sfx_select(); return; }
    for (int i = 0; i < META_N; i++) sv.rank[i] = 0;
    sv.scrap += total; reset_arm = 0; write_save(); sfx_buy(); fmt_dec(b, total); say("REFUNDED ", b, C_CYAN);
}

// Missions
static int mission_sel;
static void draw_missions(void) {
    char b[30];
    full_panel();
    b[0] = 0; str_cat(b, "MISSIONS "); cat_dec(b, (u32)popcount(sv.missions)); str_cat(b, "/15");
    put_ptext(1, 0, b, C_YELLOW);
    for (int m = 0; m < MISSION_N; m++) {
        int y = 2 + m, done = sv.missions >> m & 1, on = m == mission_sel;
        put_ptext(0, y, on ? ">" : " ", C_YELLOW);
        put_ptext(1, y, done ? "*" : " ", C_CYAN);
        put_ptext(3, y, MISSIONS[m].name, on ? C_YELLOW : done ? C_DIM : C_WHITE);
        if (MISSIONS[m].ship >= 0) { b[0] = 0; str_cat(b, SHIPS[MISSIONS[m].ship].name); }
        else { b[0] = '+'; fmt_dec(b + 1, MISSIONS[m].reward); }
        put_pright(28, y, b, done ? C_DIM : MISSIONS[m].ship >= 0 ? C_CYAN : C_YELLOW);
    }
    b[0] = 0; str_cat(b, MISSIONS[mission_sel].desc); if (sv.missions >> mission_sel & 1) str_cat(b, "  DONE");
    put_pcenter(18, b, C_GREY);
}

// Codex
static int dex_tab, dex_sel, dex_top;
static int dex_count(int tab) { return tab == 0 ? 30 : tab == 1 ? 10 : 11; }
static int dex_found(int tab, int i) {
    if (sv.unlock_all) return 1;
    if (tab == 0) return i < 18 ? (int)(sv.dex_u >> (i < 12 ? WEAPONS[i] : PASSIVES[i - 12]) & 1) : (int)(sv.evos >> (i - 18) & 1);
    if (tab == 1) return (int)(sv.dex_r >> i & 1);
    return sv.ek[i] > 0;
}
static const char *dex_name(int tab, int i) {
    if (tab == 0) return i < 12 ? up_name[WEAPONS[i]] : i < 18 ? up_name[PASSIVES[i - 12]] : EVOS[i - 18].name;
    return tab == 1 ? RELIC_NAME[i] : dex_ename[i];
}
static void draw_codex(void) {
    char b[32];
    full_panel();
    int found, all = dex_total(&found);
    b[0] = 0; str_cat(b, "CODEX "); cat_dec(b, (u32)found); str_cat(b, "/"); cat_dec(b, (u32)all);
    put_ptext(1, 0, b, C_PURPLE);
    static const char *const TABS[3] = { "UPGRADES", "RELICS", "ENEMIES" };
    for (int t = 0; t < 3; t++) put_ptext(2 + t * 9, 1, TABS[t], t == dex_tab ? C_YELLOW : C_DIM);
    int n = dex_count(dex_tab);
    if (dex_sel < dex_top) dex_top = dex_sel;
    if (dex_sel >= dex_top + 11) dex_top = dex_sel - 10;
    for (int r = 0; r < 11 && dex_top + r < n; r++) {
        int i = dex_top + r, y = 3 + r, f = dex_found(dex_tab, i), on = i == dex_sel;
        put_ptext(1, y, on ? ">" : " ", C_YELLOW);
        put_ptext(2, y, f ? dex_name(dex_tab, i) : "???", !f ? C_DIM : on ? C_YELLOW : C_WHITE);
        if (dex_tab == 0 && i < 12 && f) { int s = stars_of(WEAPONS[i]); for (int k = 0; k < 5; k++) b[k] = k < s ? '*' : '-'; b[5] = 0; put_pright(28, y, b, C_GOLD); }
        if (dex_tab == 0 && i >= 18) put_pright(28, y, "EVO", f ? C_GOLD : C_DIM);
        if (dex_tab == 2 && f) { fmt_k(b, sv.ek[i]); put_pright(28, y, b, C_CYAN); }
    }
    if (n > 11) { put_ptext(29, 3, dex_top > 0 ? "+" : " ", C_DIM); put_ptext(29, 13, dex_top + 11 < n ? "+" : " ", C_DIM); }
    int i = dex_sel, f = dex_found(dex_tab, i);
    const char *d1 = 0; char d2[32]; d2[0] = 0;
    if (!f) {
        d1 = dex_tab == 0 ? (i >= 18 ? "MAX A WEAPON + ITS PASSIVE" : "TAKE IT IN A RUN TO LOG IT") :
             dex_tab == 1 ? "FIND IT IN A RELIC CACHE" : "DESTROY ONE TO LOG IT";
    } else if (dex_tab == 0 && i < 18) {
        int id = i < 12 ? WEAPONS[i] : PASSIVES[i - 12];
        d1 = up_desc[id][0];
        if (i < 12) {
            if (dex_note(id)) str_cat(d2, dex_note(id));
            else { int s = stars_of(id); str_cat(d2, "KILLS "); cat_dec(d2, sv.mastery[id]); if (s < 5) { str_cat(d2, " NEXT "); cat_dec(d2, MASTERY[s]); } }
        }
    } else if (dex_tab == 0) {
        const Evo *e = &EVOS[i - 18]; d1 = e->desc;
        str_cat(d2, up_name[e->base]); str_cat(d2, " + "); str_cat(d2, up_name[e->pass]);
    } else if (dex_tab == 1) d1 = RELIC_DESC[i];
    else { d1 = dex_edesc[i]; str_cat(d2, "DESTROYED "); cat_dec(d2, sv.ek[i]); }
    put_ptext(1, 15, f ? dex_name(dex_tab, i) : "UNDISCOVERED", f ? C_YELLOW : C_DIM);
    put_ptext(1, 16, d1, C_GREY);
    put_ptext(1, 17, d2, C_CYAN);
    hint("L/R TAB  B BACK");
}

// Records
static void draw_records(void) {
    char b[32];
    full_panel();
    put_ptext(1, 0, "RECORDS", C_YELLOW);
    static const char *const L[9] = { "RUNS", "ENEMIES DESTROYED", "TIME FLOWN", "BOSSES DEFEATED", "DREADNOUGHT WINS",
                                      "BEST SCORE", "BEST TIME", "BEST STREAK", "EVOLUTIONS FOUND" };
    for (int i = 0; i < 9; i++) {
        put_ptext(1, 2 + i, L[i], C_GREY);
        b[0] = 0;
        switch (i) {
        case 0: cat_dec(b, sv.runs); break;
        case 1: cat_dec(b, sv.kills); break;
        case 2: cat_dec(b, sv.secs / 3600); str_cat(b, "H "); cat_dec(b, sv.secs / 60 % 60); str_cat(b, "M"); break;
        case 3: cat_dec(b, sv.bosses); break;
        case 4: cat_dec(b, sv.wins); break;
        case 5: cat_dec(b, sv.best_score); break;
        case 6: fmt_time(b, sv.best_secs); break;
        case 7: cat_dec(b, sv.best_streak); break;
        case 8: cat_dec(b, (u32)popcount(sv.evos)); str_cat(b, "/12"); break;
        }
        put_pright(28, 2 + i, b, C_YELLOW);
    }
    put_ptext(1, 12, "LAST RUNS", C_YELLOW);
    if (!sv.nhist) put_ptext(1, 13, "NO RUNS YET", C_DIM);
    for (int i = 0; i < sv.nhist && i < 5; i++) {
        int y = 13 + i;
        put_ptext(1, y, SHIPS[sv.hist[i].ship & 3].name, C_WHITE);
        fmt_time(b, sv.hist[i].secs); put_ptext(11, y, b, C_GREY);
        if (sv.hist[i].threat) { b[0] = 'T'; fmt_dec(b + 1, sv.hist[i].threat); put_ptext(17, y, b, C_ORANGE); }
        fmt_num(b, sv.hist[i].score, 7); put_pright(28, y, b, sv.hist[i].won ? C_GOLD : C_YELLOW);
    }
    hint("B BACK");
}

// Settings
// Rows: three toggles, RESET PROGRESS (title only, behind a confirmation), BACK.
// Easter egg: press SELECT 7 times in a row on this screen (from the title) to unlock everything.
static int set_sel, set_from, reset_ask, reset_sel, egg_n; static u32 egg_at;
static void draw_settings(void) {
    full_panel();
    put_ptext(1, 0, "SETTINGS", C_YELLOW);
    put_pright(28, 0, VERSION, C_DIM);
    if (reset_ask) {
        fill_panel(2, 5, 27, 14);
        int un = reset_ask == 2;   // 1: erase progress, 2: the easter egg's unlock-everything
        put_pcenter(6, un ? "UNLOCK EVERYTHING?" : "ERASE ALL PROGRESS?", un ? C_YELLOW : C_RED);
        put_pcenter(8, un ? "SHIPS, SKINS, UPGRADES," : "SCRAP, UPGRADES, SHIPS,", C_GREY);
        put_pcenter(9, un ? "THREAT LEVELS AND CODEX." : "SKINS, MISSIONS, RECORDS", C_GREY);
        put_pcenter(10, un ? "SKIPS THE GRIND. NO UNDO." : "AND STATS. NO UNDO.", C_GREY);
        put_ptext(6, 12, reset_sel == 0 ? ">CANCEL" : " CANCEL", reset_sel == 0 ? C_YELLOW : C_WHITE);
        put_ptext(18, 12, reset_sel == 1 ? (un ? ">UNLOCK" : ">ERASE") : (un ? " UNLOCK" : " ERASE"), reset_sel == 1 ? C_YELLOW : un ? C_GOLD : C_RED);
        hint("A PICKS  B CANCELS");
        return;
    }
    static const char *const L[3] = { "SOUND EFFECTS", "MUSIC", "SCREEN SHAKE" };
    u8 *v[3] = { &sv.sfx_on, &sv.music_on, &sv.shake_on };
    for (int i = 0; i < 3; i++) {
        menu_row(2, 3 + i * 2, L[i], set_sel == i, C_WHITE);
        put_pright(27, 3 + i * 2, *v[i] ? "ON" : "OFF", *v[i] ? C_CYAN : C_DIM);
    }
    menu_row(2, 9, "RESET PROGRESS", set_sel == 3, C_PINK);
    put_pright(27, 9, set_from == ST_TITLE ? "ERASE" : "TITLE ONLY", set_from == ST_TITLE ? C_RED : C_DIM);
    menu_row(2, 11, "BACK", set_sel == 4, C_WHITE);
    put_pcenter(14, "MUSIC IS QUIETER DURING RUNS", C_DIM);
    if (toast_t) put_pcenter(16, toast, toast_bank);
    hint("A OR LEFT/RIGHT CHANGES");
}
static void open_settings(int from) { set_from = from; set_sel = 0; reset_ask = 0; egg_n = 0; state = ST_SETTINGS; draw_settings(); }
static void reset_progress(void) {   // wipe everything but the sound and shake settings
    u8 sfx = sv.sfx_on, mus = sv.music_on, shk = sv.shake_on;
    memset(&sv, 0, sizeof sv);
    default_settings(); sv.sfx_on = sfx; sv.music_on = mus; sv.shake_on = shk;
    write_save(); save_live(0);
    say("PROGRESS ERASED", 0, C_PINK); sfx_denied();
}
static void unlock_everything(void) {
    sv.unlock_all = 1; sv.threat_max = 10; sv.missions |= (1u << MISSION_N) - 1;
    for (int i = 0; i < META_N; i++) sv.rank[i] = meta_max[i];
    write_save(); say("EVERYTHING UNLOCKED", 0, C_YELLOW); sfx_mission();
}

// ---------------------------------------------------------------- menu sprites
static void draw_menu_sprites(void) {
    oam_n = 0; aff_n = 0; oam_want = 0; ofs_x = ofs_y = 0;
    if (state == ST_TITLE) {
        int bob = isin((int)tick * 2) * 3 >> 8;
        obj_add_aff(120, 52 + bob, S_SKIN + ship_skin(sv.ship) * 4, 1, PB_SKIN, 192, 512, 0);
    } else if (state == ST_SHIPS) {
        for (int i = 0; i < 4; i++) if (ship_unlocked(i)) obj_add_p(8, (5 + i * 3) * 8 - 2, S_SKIN + ship_skin(i) * 4, 1, PB_ELITE + i, 0, 0);
    } else if (state == ST_SKINS) {
        if (skin_unlocked(skin_sel)) obj_add_aff(120, 108, S_SKIN + skin_sel * 4, 1, PB_SKIN, 192, 512, 0);
    }
    oam_finish();
}

// ---------------------------------------------------------------- per-state input
static void start_run(int i) {
    sv.ship = (u8)i; write_save();
    new_run(i);
    game_palettes(); set_backdrop(0);
    state = ST_PLAY;
    if (R.pending > 0) open_levelup(0);
}
static void step_title(void) {
    int s0 = title_sel;
    title_sel = nav(title_sel, 7);
    if (title_sel != s0) draw_title();
    if (pressed(KEY_START) || (pressed(KEY_A) && title_sel == 0)) { sfx_select(); open_ships(); return; }
    if (!pressed(KEY_A)) return;
    sfx_select();
    switch (title_sel) {
    case 1: state = ST_HANGAR; hangar_sel = 0; hangar_sell = 0; reset_arm = 0; toast_t = 0; draw_hangar(); break;
    case 2: state = ST_MISSIONS; mission_sel = 0; draw_missions(); break;
    case 3: state = ST_CODEX; dex_tab = 0; dex_sel = 0; dex_top = 0; draw_codex(); break;
    case 4: open_skins(ship_unlocked(sv.ship) ? sv.ship : 0, ST_TITLE); break;
    case 5: state = ST_RECORDS; draw_records(); break;
    case 6: open_settings(ST_TITLE); break;
    }
}
static void step_ships(void) {
    int s0 = ship_sel;
    ship_sel = nav(ship_sel, 4);
    if (ship_sel != s0) draw_ships();
    if (pressed(KEY_LEFT) || pressed(KEY_L)) set_threat(-1);
    if (pressed(KEY_RIGHT) || pressed(KEY_R)) set_threat(1);
    if (pressed(KEY_SELECT)) { sfx_select(); open_skins(ship_sel, ST_SHIPS); return; }
    if (pressed(KEY_A) || pressed(KEY_START)) {
        if (ship_unlocked(ship_sel)) { sfx_select(); start_run(ship_sel); }
        else sfx_denied();
        return;
    }
    if (pressed(KEY_B)) { sfx_select(); open_title(); }
}
static void step_skins(void) {
    int s0 = skin_sel;
    if (pressed(KEY_UP)) skin_sel = (skin_sel & 8) | ((skin_sel + 7) & 7);
    if (pressed(KEY_DOWN)) skin_sel = (skin_sel & 8) | ((skin_sel + 1) & 7);
    if (pressed(KEY_LEFT) || pressed(KEY_RIGHT)) skin_sel ^= 8;
    if (pressed(KEY_L) || pressed(KEY_R)) {
        int d = pressed(KEY_L) ? 3 : 1;
        do skin_ship = (skin_ship + d) % 4; while (!ship_unlocked(skin_ship));
        skin_sel = ship_skin(skin_ship); sfx_select(); draw_skins(); return;
    }
    if (skin_sel != s0) { sfx_select(); draw_skins(); }
    if (pressed(KEY_A)) {
        if (skin_unlocked(skin_sel)) { sv.skin[skin_ship] = (u8)skin_sel; write_save(); sfx_buy(); draw_skins(); }
        else sfx_denied();
    }
    if (pressed(KEY_B) || pressed(KEY_START)) {
        sfx_select();
        if (skin_from == ST_SHIPS) { game_palettes(); ship_sel = skin_ship; open_ships(); ship_sel = skin_ship; draw_ships(); }
        else open_title();
    }
}
static void step_hangar(void) {
    int redraw = 0;
    if (toast_t && --toast_t == 0) redraw = 1;
    if (reset_arm) reset_arm--;
    int s0 = hangar_sel;
    hangar_sel = nav(hangar_sel, META_N);
    if (s0 != hangar_sel) { toast_t = 0; reset_arm = 0; redraw = 1; }
    if (pressed(KEY_R) || pressed(KEY_L)) { hangar_sell ^= 1; sfx_select(); toast_t = 0; redraw = 1; }
    if (pressed(KEY_A)) { if (hangar_sell) sell_meta(hangar_sel); else buy_meta(hangar_sel); redraw = 1; }
    if (pressed(KEY_SELECT)) { reset_meta(); redraw = 1; }
    if (pressed(KEY_B) || pressed(KEY_START)) { sfx_select(); toast_t = 0; open_title(); return; }
    if (redraw) draw_hangar();
}
static void step_codex(void) {
    int n = dex_count(dex_tab), s0 = dex_sel, t0 = dex_tab;
    if (pressed(KEY_UP)) dex_sel = (dex_sel + n - 1) % n;
    if (pressed(KEY_DOWN)) dex_sel = (dex_sel + 1) % n;
    if (pressed(KEY_LEFT)) dex_sel = imax(0, dex_sel - 10);
    if (pressed(KEY_RIGHT)) dex_sel = imin(n - 1, dex_sel + 10);
    if (pressed(KEY_R)) dex_tab = (dex_tab + 1) % 3;
    if (pressed(KEY_L)) dex_tab = (dex_tab + 2) % 3;
    if (dex_tab != t0) { dex_sel = 0; dex_top = 0; }
    if (dex_sel != s0 || dex_tab != t0) { sfx_select(); draw_codex(); }
    if (pressed(KEY_B) || pressed(KEY_START) || pressed(KEY_A)) { sfx_select(); open_title(); }
}
static void step_settings(void) {
    if (toast_t && --toast_t == 0) draw_settings();
    if (reset_ask) {
        if (pressed(KEY_LEFT) || pressed(KEY_RIGHT)) { reset_sel ^= 1; sfx_select(); draw_settings(); }
        if (pressed(KEY_B) || pressed(KEY_START) || (pressed(KEY_A) && reset_sel == 0)) { reset_ask = 0; sfx_select(); draw_settings(); }
        else if (pressed(KEY_A)) { int m = reset_ask; reset_ask = 0; if (m == 2) unlock_everything(); else reset_progress(); draw_settings(); }
        return;
    }
    if (pressed(KEY_SELECT) && set_from == ST_TITLE) {
        egg_n = tick - egg_at < 60 ? egg_n + 1 : 1; egg_at = tick;
        if (egg_n == 7) { egg_n = 0; reset_ask = 2; reset_sel = 0; sfx_select(); draw_settings(); return; }
    }
    int s0 = set_sel;
    set_sel = nav(set_sel, 5);
    if (s0 != set_sel) draw_settings();
    if (set_sel == 3 && pressed(KEY_A)) {
        if (set_from == ST_TITLE) { reset_ask = 1; reset_sel = 0; sfx_select(); draw_settings(); } else sfx_denied();
        return;
    }
    int back = pressed(KEY_B) || pressed(KEY_START) || (pressed(KEY_A) && set_sel == 4);
    if (!back && set_sel < 3 && (pressed(KEY_A) || pressed(KEY_LEFT) || pressed(KEY_RIGHT))) {
        u8 *v[3] = { &sv.sfx_on, &sv.music_on, &sv.shake_on };
        *v[set_sel] ^= 1; write_save(); sfx_select(); draw_settings();
    }
    if (back) {
        sfx_select();
        if (set_from == ST_PAUSE) { state = ST_PAUSE; draw_pause(); } else open_title();
    }
}
static void step_levelup(void) {
    if (menu_delay) { menu_delay--; return; }
    if (pressed(KEY_UP)) { cursor = (cursor + nchoice - 1) % nchoice; draw_choices(); sfx_select(); }
    if (pressed(KEY_DOWN)) { cursor = (cursor + 1) % nchoice; draw_choices(); sfx_select(); }
    if (lu_mode == 2) {
        if (pressed(KEY_B) || pressed(KEY_SELECT)) { apply_choice(RELIC_SKIP); return; }
    } else {
        if (pressed(KEY_B)) { reroll(); return; }
        if (pressed(KEY_L)) { if (lu_ban) { lu_ban = 0; sfx_select(); } else if (can_banish()) { lu_ban = 1; sfx_select(); } else sfx_denied(); draw_choices(); return; }
        if (pressed(KEY_SELECT)) { skip_choice(); return; }
    }
    if (pressed(KEY_A) || pressed(KEY_START)) {
        if (lu_ban) banish_choice(cursor);
        else apply_choice(choice[cursor]);
    }
}
static void step_pause(void) {
    int s0 = pause_sel;
    if (pressed(KEY_LEFT)) pause_sel = (pause_sel + 2) % 3;
    if (pressed(KEY_RIGHT)) pause_sel = (pause_sel + 1) % 3;
    if (s0 != pause_sel) { sfx_select(); draw_pause(); }
    if (pressed(KEY_START) || pressed(KEY_B) || (pressed(KEY_A) && pause_sel == 0)) { sfx_select(); clear_rows(0, 19); hud_dirty = 1; state = ST_PLAY; return; }
    if (pressed(KEY_A) && pause_sel == 1) { sfx_select(); open_settings(ST_PAUSE); return; }
    if (pressed(KEY_A) && pause_sel == 2) { sfx_select(); state = ST_CONFIRM; confirm_sel = 0; draw_confirm(); }
}
static void step_confirm(void) {
    if (pressed(KEY_LEFT) || pressed(KEY_RIGHT)) { confirm_sel ^= 1; sfx_select(); draw_confirm(); }
    if (pressed(KEY_B) || (pressed(KEY_A) && confirm_sel == 0)) { sfx_select(); state = ST_PAUSE; draw_pause(); return; }
    if (pressed(KEY_A) && confirm_sel == 1) { sfx_select(); R.quit = 1; end_run(); }
}
static void step_victory(void) {
    if (pressed(KEY_LEFT) || pressed(KEY_RIGHT)) { victory_sel ^= 1; sfx_select(); draw_victory(); }
    if (pressed(KEY_A) || pressed(KEY_START)) {
        sfx_select();
        if (victory_sel == 0) {   // keep going: endless mode, tougher every minute, a boss every 1:30
            R.endless = 1; R.end_at = R.frames; R.boss_every = 90 * 60; R.next_boss = R.frames + 45 * 60; state = ST_PLAY;
            clear_rows(0, 19); hud_dirty = 1; note("ENDLESS MODE", C_ORANGE);
        } else end_run();
    }
}

// ---------------------------------------------------------------- main
volatile u32 dbg_worst_lines;
static int music_mood(void) {
    switch (state) {
    case ST_PLAY: case ST_LEVELUP: case ST_PAUSE: case ST_CONFIRM: case ST_VICTORY: case ST_OVER:
        return (R.en[BOSS_SLOT].on || R.warn) && state != ST_OVER ? MOOD_BOSS : MOOD_RUN;
    case ST_SETTINGS: return set_from == ST_PAUSE ? (R.en[BOSS_SLOT].on || R.warn ? MOOD_BOSS : MOOD_RUN) : MOOD_MENU;
    default: return MOOD_MENU;
    }
}
static void sector_fx(void) {
    int in_run = state == ST_PLAY || state == ST_LEVELUP;
    int sec = in_run || state == ST_PAUSE || state == ST_OVER ? R.sector : 0;
    set_backdrop(state == ST_TITLE || state >= ST_HANGAR ? 0 : sec);
    if (state == ST_PLAY && R.sector == 1) {   // Nebula: only the area around the ship is visible
        int cx = clamp((R.px >> 8) + 8, 0, 240), cy = clamp((R.py >> 8) + 8, 0, 160);
        int x0 = imax(0, cx - 64), x1 = imin(240, cx + 64), y0 = imax(0, cy - 48), y1 = imin(160, cy + 48);
        WIN0H = (u16)(x0 << 8 | x1); WIN0V = (u16)(y0 << 8 | y1);
        WININ = 0x1F; WINOUT = 0x3F;      // outside: all layers, with the darkening effect (it skips the HUD layer)
        BLDCNT = 0x00F3 | 0x0020; BLDY = 11;
        DISPCNT = (u16)(DISPCNT | 0x2000);
    } else if (state == ST_PLAY && R.sector == 2 && R.ionFlash) {
        DISPCNT = (u16)(DISPCNT & ~0x2000);
        BLDCNT = 0x00B3; BLDY = 4;         // brief brightness flash on the starfield and sprites
    } else {
        DISPCNT = (u16)(DISPCNT & ~0x2000);
        BLDCNT = 0;
    }
}

int main(void) {
    WAITCNT = 0x4317;          // faster ROM access
    DISPCNT = 0x0080;
    for (int i = 0; i < (int)(sizeof bg_pal / 2); i++) BG_PALRAM[i] = bg_pal[i];
    for (int i = 0; i < (int)(sizeof bg_tiles / 4); i++) CHARBLOCK0[i] = bg_tiles[i];
    for (int i = 0; i < (int)(sizeof obj_tiles / 4); i++) OBJ_VRAM[i] = obj_tiles[i];
    for (int i = 0; i < 32 * 32; i++) SCREENBLK(SB_FAR)[i] = (u16)(rnd(9) == 0 ? 1 + rnd(2) : 0);
    for (int i = 0; i < 32 * 32; i++) SCREENBLK(SB_NEAR)[i] = (u16)(rnd(22) == 0 ? 3 + rnd(3) : 0);
    BG2CNT = (SB_HUD << 8) | 0;
    BG1CNT = (SB_NEAR << 8) | 2;
    BG0CNT = (SB_FAR << 8) | 3;
    SNDCNT_X = 0x0080; SNDCNT_L = 0xBB77; SNDCNT_H = 0x0002;

    load_save();
    recover_live();
    if (recovered_payout) { char b[12]; fmt_dec(b, recovered_payout); say("LAST RUN ENDED  +", b, C_CYAN); str_cat(toast, " SCRAP"); toast_t = 400; }
    clear_rows(0, 19);
    oam_n = 0; oam_finish(); oam_flush();
    DISPCNT = 0x0040 | 0x0100 | 0x0200 | 0x0400 | 0x1000;
    open_title();

    u32 far_y = 0, near_y = 0;
    for (;;) {
        poll_keys();
        tick++;
        rand32();
        sfx_budget = 3;
        if (mis_sfx_cd) mis_sfx_cd--;
        if (mhit_sfx_cd) mhit_sfx_cd--;
        jingle_tick();
        switch (state) {
        case ST_TITLE:
            if (toast_t && --toast_t == 0) draw_title();
            step_title(); break;
        case ST_SHIPS: step_ships(); break;
        case ST_SKINS: step_skins(); break;
        case ST_HANGAR: step_hangar(); break;
        case ST_MISSIONS: {
            int s0 = mission_sel; mission_sel = nav(mission_sel, MISSION_N);
            if (s0 != mission_sel) draw_missions();
            if (pressed(KEY_B) || pressed(KEY_A) || pressed(KEY_START)) { sfx_select(); open_title(); }
            break;
        }
        case ST_CODEX: step_codex(); break;
        case ST_RECORDS: if (pressed(KEY_B) || pressed(KEY_A) || pressed(KEY_START)) { sfx_select(); open_title(); } break;
        case ST_SETTINGS: step_settings(); break;
        case ST_PLAY: update_play(); break;
        case ST_LEVELUP: step_levelup(); break;
        case ST_PAUSE: step_pause(); break;
        case ST_CONFIRM: step_confirm(); break;
        case ST_VICTORY: step_victory(); break;
        case ST_OVER:
            for (int i = 0; i < MAX_BOOMS; i++) if (R.booms[i].on && --R.booms[i].t == 0) R.booms[i].on = 0;
            if (R.shake) R.shake--;
            if (over_delay) { if (--over_delay == 0) draw_over_btns(); break; }
            if (pressed(KEY_LEFT))  { over_sel = (over_sel + 2) % 3; sfx_select(); draw_over_btns(); }
            if (pressed(KEY_RIGHT)) { over_sel = (over_sel + 1) % 3; sfx_select(); draw_over_btns(); }
            if (pressed(KEY_START) || pressed(KEY_B)) { sfx_select(); open_title(); break; }
            if (pressed(KEY_A)) {
                sfx_select();
                if (over_sel == 0) start_run(R.ship);
                else if (over_sel == 1) { state = ST_HANGAR; hangar_sel = 0; hangar_sell = 0; reset_arm = 0; toast_t = 0; game_palettes(); set_backdrop(0); draw_hangar(); }
                else open_title();
            }
            break;
        }
        int in_run = state == ST_PLAY || state == ST_LEVELUP || state == ST_OVER || state == ST_PAUSE || state == ST_CONFIRM || state == ST_VICTORY;
        if (in_run) { draw_sprites(); oam_finish(); } else draw_menu_sprites();

        u32 line = VCOUNT;
        u32 used = (line + 228 - 160) % 228;
        if (used > dbg_worst_lines && tick > 2 && state == ST_PLAY) dbg_worst_lines = used;

        vsync();
        oam_flush();
        if (state == ST_PLAY) {
            if (hud_dirty || (tick & 3) == 0) { draw_hud(); hud_dirty = 0; }
            if ((tick & 3) == 0) draw_overlays();
        }
        sector_fx();
        music_update(music_mood(), state != ST_TITLE && state < ST_HANGAR);
        int slow = !in_run;
        far_y += slow ? 35 : 70; near_y += slow ? 100 : 200;
        BG0HOFS = (u16)-ofs_x; BG1HOFS = (u16)-ofs_x;
        BG0VOFS = (u16)(-(s32)(far_y >> 8) - ofs_y);
        BG1VOFS = (u16)(-(s32)(near_y >> 8) - ofs_y);
    }
}

// Debug: field offsets inside the run state, read by the test harness.
#define OFF(f) (u32)__builtin_offsetof(struct Run, f)
__attribute__((used)) const u32 dbg_off[] = {
    OFF(px), OFF(py), OFF(hp), OFF(maxhp), OFF(L), OFF(evo), OFF(frames), OFF(en), sizeof(Enemy), OFF(crates), OFF(caches),
    OFF(score), OFF(lv), OFF(pending), OFF(ult), OFF(sector), OFF(threat), OFF(kills), OFF(nrel), OFF(warn), OFF(bossKills),
    OFF(won), OFF(eb), OFF(gems), OFF(inv), OFF(next_boss), OFF(boss_kind), OFF(endless), OFF(power), OFF(powerup), OFF(relics),
    OFF(has), OFF(scrap), OFF(ultT), OFF(banish), OFF(rerolls), OFF(streak), OFF(dmgBy), OFF(ship), OFF(boss_ph), OFF(victoryT),
    sizeof(Pickup), OFF(wk), OFF(nbanner), OFF(evT), OFF(risks), OFF(boss_guards), OFF(boss_blink), OFF(bossesSpawned), OFF(scoremul),
    OFF(end_at) };
