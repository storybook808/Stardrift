// End-to-end test harness for Stardrift GBA v3 (runs the ROM headless in mGBA).
#include <mgba/core/core.h>
#include <mgba/core/config.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static struct mCore *core;
static uint32_t *buf; static unsigned W, H;
static char outdir[256];
static int fails = 0;
#define CHECK(c, ...) do { if (c) { printf("PASS: "); } else { printf("FAIL: "); fails++; } printf(__VA_ARGS__); puts(""); } while (0)
struct sym { char name[64]; uint32_t addr; } syms[2048]; int nsym;
static uint32_t A(const char *n) {
    for (int i = 0; i < nsym; i++) if (!strcmp(syms[i].name, n)) return syms[i].addr;
    fprintf(stderr, "missing symbol %s\n", n); exit(2);
}
static void load_syms(const char *elf) {
    char cmd[512]; snprintf(cmd, sizeof cmd, "arm-none-eabi-nm %s", elf);
    FILE *p = popen(cmd, "r"); char line[256];
    while (fgets(line, sizeof line, p) && nsym < 2048) {
        unsigned a; char t; char n[64];
        if (sscanf(line, "%x %c %63s", &a, &t, n) == 3) { strcpy(syms[nsym].name, n); syms[nsym].addr = a; nsym++; }
    }
    pclose(p);
}
static uint32_t rd32(uint32_t a) { return core->busRead32(core, a); }
static uint32_t rd8(uint32_t a) { return core->busRead8(core, a); }
static void wr32(uint32_t a, uint32_t v) { core->busWrite32(core, a, v); }
static void wr8(uint32_t a, uint8_t v) { core->busWrite8(core, a, v); }
static uint32_t r32(const char *n) { return rd32(A(n)); }
static void w32(const char *n, uint32_t v) { wr32(A(n), v); }
// run-state fields by index into dbg_off
enum { O_PX, O_PY, O_HP, O_MAXHP, O_L, O_EVO, O_FRAMES, O_EN, O_ENSZ, O_CRATES, O_CACHES, O_SCORE, O_LV, O_PENDING, O_ULT,
       O_SECTOR, O_THREAT, O_KILLS, O_NREL, O_WARN, O_BOSSKILLS, O_WON, O_EB, O_GEMS, O_INV, O_NEXTBOSS, O_BOSSKIND, O_ENDLESS,
       O_POWER, O_POWERUP, O_RELICS, O_HAS, O_SCRAP, O_ULTT, O_BANISH, O_REROLLS, O_STREAK, O_DMGBY, O_SHIP, O_BOSSPH, O_VICT,
       O_PKSZ, O_WK, O_NBANNER, O_EVT, O_RISKS, O_GUARDS, O_BLINK, O_BSPAWNED, O_SCOREMUL, O_ENDAT };
static uint32_t off(int k) { return rd32(A("dbg_off") + k * 4); }
static uint32_t RA(int k) { return A("R") + off(k); }
static int32_t R32(int k) { return (int32_t)rd32(RA(k)); }
static void W32(int k, uint32_t v) { wr32(RA(k), v); }
// save struct offsets (match Save in main.c)
#define SV_SCRAP 16
#define SV_RANK 20
#define SV_MISSIONS 40
static uint32_t SV(int o) { return rd32(A("sv") + o); }

static void shot(const char *name) {
    char p[512]; snprintf(p, sizeof p, "%s/%s.ppm", outdir, name);
    FILE *f = fopen(p, "wb"); fprintf(f, "P6\n%u %u\n255\n", W, H);
    for (unsigned i = 0; i < W * H; i++) { unsigned char c[3] = { buf[i] & 255, (buf[i] >> 8) & 255, (buf[i] >> 16) & 255 }; fwrite(c, 1, 3, f); }
    fclose(f); printf("  [screenshot %s]\n", name);
}
static int frame_no;
static void run(int keys, int n) { for (int i = 0; i < n; i++) { core->setKeys(core, keys); core->runFrame(core); frame_no++; } }
static void tap(int keys) { run(keys, 2); run(0, 2); }
enum { ST_TITLE, ST_PLAY, ST_LEVELUP, ST_PAUSE, ST_CONFIRM, ST_OVER, ST_VICTORY, ST_HANGAR, ST_SHIPS, ST_SKINS,
       ST_MISSIONS, ST_CODEX, ST_RECORDS, ST_SETTINGS };
#define KA 1
#define KB 2
#define KSEL 4
#define KSTART 8
#define KR 16
#define KL 32
#define KU 64
#define KD 128
#define KRB 256
#define KLB 512

static int god = 1;
static int steer_to(int tx, int ty) {
    int sx = R32(O_PX) >> 8, sy = R32(O_PY) >> 8, k = 0;
    if (tx > sx + 3) k |= KR; else if (tx < sx - 3) k |= KL;
    if (ty > sy + 3) k |= KD; else if (ty < sy - 3) k |= KU;
    return k;
}
static int wander_t, wander_k;
static int bot_keys(void) {
    if (god) { W32(O_MAXHP, 9); W32(O_HP, 9); }
    int pk = off(O_PKSZ);
    for (int i = 0; i < 4; i++) if (rd8(RA(O_CRATES) + i * pk)) {
        int cx = (int)rd32(RA(O_CRATES) + i * pk + 4) >> 8, cy = (int)rd32(RA(O_CRATES) + i * pk + 8) >> 8;
        return steer_to(cx, cy);
    }
    for (int i = 0; i < 3; i++) if (rd8(RA(O_CACHES) + i * pk)) {
        int cx = (int)rd32(RA(O_CACHES) + i * pk + 4) >> 8, cy = (int)rd32(RA(O_CACHES) + i * pk + 8) >> 8;
        return steer_to(cx, cy);
    }
    if (--wander_t <= 0) { static const int d[] = { KL, KR, KL | KD, KR | KD, KL | KU, KR | KU, KD, 0 }; wander_k = d[rand() % 8]; wander_t = 20 + rand() % 40; }
    int sy = R32(O_PY) >> 8;
    int k = wander_k; if (sy < 90) k = (k & ~KU) | KD;
    if (R32(O_ULT) >= 1000 && (frame_no & 1)) k |= KA;
    return k;
}
static int play_frame(void) {
    int st = r32("state");
    if (st == ST_LEVELUP) {
        if (r32("menu_delay") == 0 && (frame_no & 1)) run(KA, 1); else run(0, 1);
    } else if (st == ST_VICTORY) { run(KA, 1); run(0, 1); }
    else run(bot_keys(), 1);
    return r32("state");
}
// Plays `n` frames and returns how many game ticks ran (fewer than n means slowdown).
static uint32_t slow_frames;
static void play(int n) {
    for (int i = 0; i < n; i++) {
        uint32_t t0 = r32("tick");
        play_frame();
        uint32_t t1 = r32("tick");
        if (t1 == t0 && r32("state") == ST_PLAY) slow_frames++;
    }
}
static void setL(int id, int lv) { wr8(RA(O_L) + id, lv); }
static void setEvo(int k, int v) { wr8(RA(O_EVO) + k, v); }

int main(int argc, char **argv) {
    if (argc < 4) { puts("usage: test rom elf outdir"); return 1; }
    strcpy(outdir, argv[3]);
    load_syms(argv[2]);
    core = mCoreFind(argv[1]); core->init(core); mCoreInitConfig(core, NULL);
    core->desiredVideoDimensions(core, &W, &H); buf = calloc(W * H, 4); core->setVideoBuffer(core, (color_t *)buf, W);
    if (!mCoreLoadFile(core, argv[1])) { puts("load fail"); return 1; }
    core->reset(core);
    srand(7);
    const char *mode = argc > 4 ? argv[4] : "all";

    if (!strcmp(mode, "dart")) {
        run(0, 10); tap(KA); run(0, 3); tap(KA); run(0, 3);
        for (int i = 0; i < 40 && r32("state") != ST_PLAY; i++) { run(KA, 1); run(0, 1); }
        for (int i = 0; i < 18; i++) setL(i, 0);
        setL(9, 5); W32(O_MAXHP, 9); W32(O_HP, 9);
        w32("dbg_spawn", 7); w32("dbg_spawn", 7);
        for (int f = 0; f < 140; f++) {
            W32(O_HP, 9); run(0, 1);
            if (f % 10 == 0) {
                int pk = off(O_ENSZ);
                for (int i = 0; i < 4; i++) { uint32_t e = RA(O_EN) + i * pk; if (rd8(e)) printf("f%d en%d on type? phase? \n", f, i); }
                for (int o = 0; o < 128; o++) { uint16_t a0 = core->busRead16(core, 0x07000000 + o * 8), a1 = core->busRead16(core, 0x07000000 + o * 8 + 2);
                    if ((a0 & 0x300) == 0x300) { int k = (a1 >> 9) & 31; int16_t pa = core->busRead16(core, 0x07000006 + k * 32), pb = core->busRead16(core, 0x0700000E + k * 32);
                        printf("  f%d obj%d aff k%d pa %d pb %d\n", f, o, k, pa, pb); } }
                char nm[32]; snprintf(nm, sizeof nm, "dart_%03d", f); shot(nm);
            }
        }
        return 0;
    }
    if (!strcmp(mode, "new")) {   // risk cards, settings reset and the unlock-everything easter egg
        run(0, 10); tap(KA); run(0, 3); tap(KA); run(0, 3);
        for (int i = 0; i < 100 && r32("state") != ST_PLAY; i++) tap(KA);
        play(60 * 5);
        for (int i = 0; i < 500 && r32("state") != ST_PLAY; i++) play_frame();
        int ws[4] = { 0, 1, 2, 3 }; for (int i = 0; i < 18; i++) setL(i, 0);
        for (int i = 0; i < 4; i++) setL(ws[i], 5);
        setL(4, 4); setL(5, 5); setL(6, 5); setL(7, 5); setL(16, 5); setL(17, 5);
        W32(O_FRAMES, 120 * 60); W32(O_PENDING, 1); play(3); run(0, 22);
        CHECK(r32("state") == ST_LEVELUP, "maxed ship: level-up offers risk cards");
        shot("40_risk_cards");
        tap(KA); run(0, 3);
        CHECK(rd8(RA(O_RISKS)) != 0, "risk card taken (mask %02x, score mul %d)", rd8(RA(O_RISKS)), R32(O_SCOREMUL));
        // take every risk card, then a maxed level-up gives points only (no heal)
        for (int k = 0; k < 12; k++) {
            for (int i = 0; i < 200 && r32("state") != ST_PLAY; i++) { tap(KA); run(0, 3); }
            W32(O_MAXHP, 9); W32(O_HP, 9); W32(O_PENDING, 1); play(3); run(0, 22);
        }
        for (int i = 0; i < 200 && r32("state") != ST_PLAY; i++) { tap(KA); run(0, 3); }
        printf("  risks %02x\n", rd8(RA(O_RISKS)));
        W32(O_MAXHP, 9); W32(O_HP, 5); W32(O_PENDING, 1); run(0, 3);
        CHECK(r32("state") == ST_PLAY && R32(O_HP) <= 5, "maxed level-up with no risks left does not heal (hp %d, state %u)", R32(O_HP), r32("state"));
        // quit to the title
        run(KSTART, 2); run(0, 4); tap(KR); tap(KR); tap(KA); run(0, 3); tap(KR); tap(KA); run(0, 60);
        for (int i = 0; i < 10 && r32("state") != ST_TITLE; i++) { tap(KSTART); run(0, 10); }
        CHECK(r32("state") == ST_TITLE, "back at the title (%u)", r32("state"));
        for (int i = 0; i < 6; i++) tap(KD);
        tap(KA); run(0, 3);
        CHECK(r32("state") == ST_SETTINGS, "settings open (%u)", r32("state"));
        for (int i = 0; i < 7; i++) tap(KSEL);
        run(0, 2); shot("41a_unlock_ask");
        CHECK(rd8(A("sv") + 297) == 0, "easter egg asks first");
        tap(KR); tap(KA); run(0, 2); shot("41_unlocked");
        CHECK(rd8(A("sv") + 297) == 1 && rd8(A("sv") + 32) == 10, "easter egg unlocks everything (flag %u, threat max %u)", rd8(A("sv") + 297), rd8(A("sv") + 32));
        tap(KD); tap(KD); tap(KD); tap(KA); run(0, 3); shot("42_reset_confirm");
        tap(KA); run(0, 3);
        CHECK(rd8(A("sv") + 297) == 1, "CANCEL keeps progress");
        tap(KA); run(0, 3); tap(KR); tap(KA); run(0, 3); shot("43_reset_done");
        CHECK(rd8(A("sv") + 297) == 0 && SV(SV_SCRAP) == 0 && SV(SV_MISSIONS) == 0, "ERASE wipes progress (flag %u, scrap %u)", rd8(A("sv") + 297), SV(SV_SCRAP));
        printf("%s: %d failures\n", fails ? "FAILED" : "OK", fails);
        return fails != 0;
    }
    if (!strcmp(mode, "extra")) {
        run(0, 10);
        w32("sv", 0); // force fresh save next boot? (not needed)
        tap(KA); run(0, 3); tap(KA); run(0, 3);   // start run
        for (int i = 0; i < 100 && r32("state") != ST_PLAY; i++) { tap(KA); }
        play(60 * 20);
        // each ship's ultimate
        for (int sh = 0; sh < 4; sh++) {
            for (int i = 0; i < 500 && r32("state") != ST_PLAY; i++) play_frame();
            W32(O_SHIP, sh); W32(O_ULT, 1000); run(KA, 2); run(0, 3);
            CHECK(R32(O_ULTT) > 0, "ship %d ultimate fires (ultT %d)", sh, R32(O_ULTT));
            run(0, 20); char nm[32]; snprintf(nm, sizeof nm, "30_ult%d", sh); shot(nm);
            play(400);
        }
        W32(O_SHIP, 0);
        // evolution card from a crate
        for (int i = 0; i < 500 && r32("state") != ST_PLAY; i++) play_frame();
        setL(8, 5); setL(7, 3);
        { uint32_t c = RA(O_CRATES); wr8(c, 1); wr32(c + 4, R32(O_PX)); wr32(c + 8, R32(O_PY)); }
        for (int i = 0; i < 60 && r32("state") != ST_LEVELUP; i++) run(0, 1);
        run(0, 22); shot("31_evolve_card");
        tap(KA); run(0, 3);
        CHECK(rd8(RA(O_EVO) + 4) == 1, "Tempest evolution taken");
        play(200); shot("32_tempest");
        // live-run recovery: power off mid-run
        W32(O_FRAMES, 3 * 60 * 60); play(310);
        uint32_t sc = SV(SV_SCRAP);
        core->reset(core); run(0, 20);
        CHECK(SV(SV_SCRAP) > sc, "power-off mid-run banks the run (%u -> %u)", sc, SV(SV_SCRAP));
        shot("33_title_recovered");
        // codex and skins after some progress
        tap(KD); tap(KD); tap(KD); tap(KA); run(0, 3); shot("34_codex"); tap(KR); tap(KR); run(0,2); shot("34b_codex_page"); tap(KB);
        tap(KD); tap(KA); run(0, 3); tap(KD); tap(KD); tap(KD); tap(KD); run(0, 2); shot("35_skins"); tap(KB);
        tap(KD); tap(KA); run(0, 3); shot("36_records"); tap(KB);
        printf("%s: %d failures\n", fails ? "FAILED" : "OK", fails);
        return fails != 0;
    }

    // ---- 1. a v2 GBA save migrates (scrap, ranks with ARMORY moved, bosses, evolutions)
    run(0, 5);
    uint8_t v2[40] = { 0x53, 0x54, 0x52, 0x31, 0xd2, 0x04, 0, 0, 77, 0, 0, 0, 0x44, 0x56, 0x32, 0x02, 0xE8, 0x03, 0, 0,
                       1, 2, 0, 0, 0, 1, 2, 1, 3, 0, 0, 0, 5, 0, 0, 0 };
    for (int i = 0; i < 0x2000; i++) wr8(0x0E000000 + i, i < 40 ? v2[i] : 0xff);
    core->reset(core); run(0, 10);
    CHECK(SV(8) == 1234 && SV(12) == 77 && SV(SV_SCRAP) == 1000, "v2 save migrates best %u, time %u, scrap %u", SV(8), SV(12), SV(SV_SCRAP));
    CHECK(rd8(A("sv") + SV_RANK) == 1 && rd8(A("sv") + SV_RANK + 1) == 2 && rd8(A("sv") + SV_RANK + 6) == 2 && rd8(A("sv") + SV_RANK + 9) == 1,
          "v2 ranks map (plating %u fire %u reroll %u armory %u)", rd8(A("sv") + SV_RANK), rd8(A("sv") + SV_RANK + 1), rd8(A("sv") + SV_RANK + 6), rd8(A("sv") + SV_RANK + 9));
    core->reset(core); run(0, 10);
    CHECK(SV(SV_SCRAP) == 1000, "v3 save persists across reset (scrap %u)", SV(SV_SCRAP));
    shot("01_title");

    // ---- 2. menus
    tap(KD); tap(KA); run(0, 2);
    CHECK(r32("state") == ST_HANGAR, "hangar opens (state %u)", r32("state"));
    wr32(A("sv") + SV_SCRAP, 5000);
    tap(KD); tap(KA); tap(KA);           // firepower 3 and 4 (40 + 80 already rank 2 -> 140 + 220)
    for (int i = 0; i < 6; i++) tap(KD);  // banish
    tap(KA); tap(KD); tap(KA);           // banish 1, skip
    run(0, 2); shot("02_hangar");
    CHECK(rd8(A("sv") + SV_RANK + 7) == 1 && rd8(A("sv") + SV_RANK + 8) == 1 && rd8(A("sv") + SV_RANK + 1) == 4,
          "hangar buys banish/skip/firepower (fire %u banish %u skip %u)", rd8(A("sv") + SV_RANK + 1), rd8(A("sv") + SV_RANK + 7), rd8(A("sv") + SV_RANK + 8));
    tap(KRB); tap(KA); run(0, 2);        // sell mode: sell skip
    CHECK(rd8(A("sv") + SV_RANK + 8) == 0, "selling refunds a rank");
    shot("03_hangar_sell");
    tap(KA); tap(KRB); tap(KA); tap(KB);   // (nothing to sell) back to buy, rebuy skip, leave
    CHECK(r32("state") == ST_TITLE, "back to title");
    tap(KD); tap(KA); run(0, 2); shot("04_missions"); tap(KB);
    tap(KD); tap(KA); run(0, 2); shot("05_codex"); tap(KRB); run(0, 2); shot("05b_codex_relics"); tap(KRB); shot("05c_codex_enemies"); tap(KB);
    tap(KD); tap(KA); run(0, 2); shot("06_skins"); tap(KB);
    tap(KD); tap(KA); run(0, 2); shot("07_records"); tap(KB);
    tap(KD); tap(KA); run(0, 2); shot("08_settings"); tap(KB);
    for (int i = 0; i < 6; i++) tap(KU);
    CHECK(r32("title_sel") == 0, "title cursor back on START RUN");
    tap(KA); run(0, 4);
    CHECK(r32("state") == ST_SHIPS, "START RUN opens ship select (state %u)", r32("state"));
    shot("09_ships");

    // ---- 3. a run with the starter ship
    tap(KA); run(0, 3);
    int st = r32("state");
    CHECK(st == ST_LEVELUP || st == ST_PLAY, "run starts (state %d)", st);
    if (st == ST_LEVELUP) { run(0, 25); shot("10_hangar_bonus"); }
    play(60 * 40);
    CHECK(R32(O_KILLS) > 10, "kills after 40 s: %d", R32(O_KILLS));
    shot("11_play");
    // level-up screen with skip/banish/reroll
    W32(O_PENDING, 1); play(3); run(0, 22);
    CHECK(r32("state") == ST_LEVELUP, "level-up opens");
    shot("12_levelup");
    uint32_t sc0 = R32(O_SCRAP);
    tap(KSEL); run(0, 2);
    CHECK(R32(O_SCRAP) > (int)sc0, "skip gives scrap (%u -> %d)", sc0, R32(O_SCRAP));
    W32(O_PENDING, 1); play(3); run(0, 22);
    int ban0 = R32(O_BANISH);
    tap(KLB); run(0, 2); shot("13_banish"); tap(KA); run(0, 2);
    CHECK(R32(O_BANISH) == ban0 - 1, "banish uses a charge (%d -> %d)", ban0, R32(O_BANISH));
    tap(KA); run(0, 4);

    // ---- 4. every weapon at max with evolutions: performance and visuals
    int weapons[12] = { 0, 1, 2, 3, 8, 9, 10, 11, 12, 13, 14, 15 };
    for (int g = 0; g < 3; g++) {
        for (int i = 0; i < 18; i++) setL(i, 0);
        for (int i = 0; i < 12; i++) setEvo(i, 0);
        for (int i = 0; i < 4; i++) { setL(weapons[g * 4 + i], 5); setEvo(g * 4 + i, 1); }
        setL(4, 4); setL(5, 5); setL(6, 5); setL(7, 5); setL(16, 5); setL(17, 5);
        W32(O_FRAMES, (2 * 60 + 10) * 60);
        slow_frames = 0;
        play(60 * 25);
        char nm[64]; snprintf(nm, sizeof nm, "14_weapons_group%d", g); shot(nm);
        printf("  weapons group %d: slow frames %u of %u, kills %d, oam peak %u\n", g, slow_frames, 60 * 25, R32(O_KILLS), r32("dbg_oam_peak"));
    }
    // the same with evolutions off (base weapons at L5)
    for (int i = 0; i < 12; i++) setEvo(i, 0);
    play(60 * 10); shot("15_base_weapons");
    // ---- 5. random events: nebula, ion storm, meteor shower, then a good one; each ends on its own
    W32(O_FRAMES, 150 * 60);
    W32(O_SECTOR, 1); W32(O_EVT, 600); play(200); shot("16_nebula");
    W32(O_SECTOR, 2); W32(O_EVT, 600); play(200); shot("17_ion");
    W32(O_SECTOR, 3); W32(O_EVT, 600); play(400); shot("18_meteors");
    W32(O_SECTOR, 6); W32(O_EVT, 100); play(60); shot("18b_starfall");
    for (int i = 0; i < 600 && R32(O_SECTOR); i++) play_frame();
    CHECK(R32(O_SECTOR) == 0, "event ends after its timer (sector %d)", R32(O_SECTOR));
    // ---- 6. bosses
    W32(O_NEXTBOSS, R32(O_FRAMES) + 5); play(60); shot("19_warning"); play(400);
    shot("20_boss");
    printf("  boss kind %d\n", R32(O_BOSSKIND));
    { uint32_t bo = RA(O_EN) + 39 * off(O_ENSZ); wr32(bo + 40, 256); }   // hp of the boss slot
    play(120);
    CHECK(R32(O_BOSSKILLS) >= 1, "boss killed (%d)", R32(O_BOSSKILLS));
    // the Hive Queen: guard drones circle her and she blinks
    for (int i = 0; i < 2000 && r32("state") != ST_PLAY; i++) play_frame();
    W32(O_BSPAWNED, 1); W32(O_NEXTBOSS, R32(O_FRAMES) + 5); play(400);
    CHECK(R32(O_BOSSKIND) == 9, "Hive Queen spawned (kind %d)", R32(O_BOSSKIND));
    printf("  hive: kind %d frames %d\n", R32(O_BOSSKIND), R32(O_FRAMES));
    { int g = 0, bl = 0; for (int i = 0; i < 700; i++) { play(1); if (R32(O_GUARDS) > g) g = R32(O_GUARDS); if (R32(O_BLINK) > 0) bl = 1; if (i == 120) shot("20a_hive_guards"); }
      CHECK(g >= 1, "Hive Queen has guard drones (max %d)", g); CHECK(bl, "Hive Queen blinks"); }
    shot("20b_hive");
    { uint32_t bo = RA(O_EN) + 39 * off(O_ENSZ); wr32(bo + 40, 256); W32(O_BLINK, 0); }
    play(200);
    CHECK(R32(O_BOSSKILLS) >= 2, "Hive Queen killed (%d)", R32(O_BOSSKILLS));
    // ---- 7. pause screen
    for (int i = 0; i < 2000 && r32("state") != ST_PLAY; i++) play_frame();
    run(KSTART, 2); run(0, 4); shot("21_pause");
    CHECK(r32("state") == ST_PAUSE, "START pauses");
    run(KSTART, 2); run(0, 2);
    // ---- 8. the Dreadnought at 6:00, victory, endless
    for (int i = 0; i < 2000 && r32("state") != ST_PLAY; i++) play_frame();
    W32(O_FRAMES, 360 * 60 - 30); W32(O_NEXTBOSS, 0xFFFFFFFF); slow_frames = 0;
    play(300); shot("22_dread_warn"); play(400); shot("23_dread");
    CHECK(R32(O_BOSSKIND) == 10, "Dreadnought spawned (kind %d)", R32(O_BOSSKIND));
    { uint32_t bo = RA(O_EN) + 39 * off(O_ENSZ); wr32(bo + 40, 300 * 256); }
    play(600); shot("24_dread_p3");
    printf("  dreadnought fight: slow frames %u\n", slow_frames);
    { uint32_t bo = RA(O_EN) + 39 * off(O_ENSZ); wr32(bo + 40, 256); }
    for (int i = 0; i < 400 && r32("state") != ST_VICTORY; i++) { run(bot_keys(), 1); if (r32("state") == ST_LEVELUP) run(KA, 2); }
    CHECK(R32(O_WON) & 0xFF, "Dreadnought destroyed: run won");
    shot("25_victory");
    if (r32("state") == ST_VICTORY) { tap(KA); run(0, 4); }
    CHECK((R32(O_ENDLESS) & 0xFF) == 1 && r32("state") == ST_PLAY, "keep going: endless mode");
    play(600); shot("26_endless");
    // deep endless: 10 minutes in, enemies are much tougher and hits cost 2 HP
    W32(O_FRAMES, 40000); W32(O_ENDAT, 40000 - 10 * 3600); play(300); shot("26b_endless_10min");
    { god = 0; for (int i = 0; i < 2000 && r32("state") != ST_PLAY; i++) play_frame();
      W32(O_MAXHP, 9); W32(O_HP, 9); W32(O_INV, 0); int h0 = 9;
      for (int i = 0; i < 3000 && R32(O_HP) == h0; i++) { if (r32("state") == ST_PLAY) W32(O_INV, 0); play_frame(); }
      CHECK(R32(O_HP) == 7, "a hit deep in endless costs 2 HP (hp %d)", R32(O_HP)); god = 1; }
    // ---- 9. relic cache and power-ups
    for (int i = 0; i < 2000 && r32("state") != ST_PLAY; i++) play_frame();
    { uint32_t c = RA(O_CACHES); wr8(c, 1); wr32(c + 4, R32(O_PX)); wr32(c + 8, R32(O_PY)); }
    for (int i = 0; i < 60 && r32("state") != ST_LEVELUP; i++) run(0, 1);
    run(0, 22); shot("27_relic");
    CHECK(r32("state") == ST_LEVELUP, "relic cache opens a relic choice");
    tap(KA); run(0, 3);
    CHECK(R32(O_NREL) >= 1, "relic taken (%d)", R32(O_NREL));
    // ---- 10. death and game over
    god = 0; W32(O_HP, 1); W32(O_INV, 0);
    for (int i = 0; i < 3000 && r32("state") != ST_OVER; i++) { if (r32("state") == ST_PLAY) { W32(O_HP, 1); W32(O_MAXHP, 1); } play_frame(); }
    CHECK(r32("state") == ST_OVER, "game over (state %u)", r32("state"));
    run(0, 50); shot("28_gameover");
    printf("  missions %08x scrap %u runs %u\n", SV(SV_MISSIONS), SV(SV_SCRAP), SV(68));
    tap(KSTART); run(0, 5);
    CHECK(r32("state") == ST_TITLE, "back to title");
    // ---- 11. music is streaming
    uint32_t p0 = r32("mus_track"), m0 = rd32(A("mus_pos")); run(0, 60);
    printf("  music advanced %u samples in 60 frames (expect ~13379)\n", rd32(A("mus_pos")) - m0);
    printf("  music track %d, DMA1CNT_H %04x\n", (int)r32("mus_track"), core->busRead16(core, 0x040000C6));
    CHECK((int)r32("mus_track") == 0 && (core->busRead16(core, 0x040000C6) & 0x8000), "menu music streams on the title (track %d)", (int)p0);
    printf("%s: %d failures\n", fails ? "FAILED" : "OK", fails);
    (void)mode;
    return fails != 0;
}
