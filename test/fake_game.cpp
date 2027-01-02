// Stands in for ViceHook.dll and the game, for reload_test.cpp: four guns with their tables of times, and a machine that runs a
// reload step by step. As in the game, the gun looks at the running step's time on every frame, the hands only when a step begins
// or the pace of the player's animations changes, and a step ends when its time is up. Which part of the movement is shown follows
// from how much of the step is done, so g_jumps counts every time that isn't steady. g_deaf: a game whose hands never look again.
#include <windows.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#define E extern "C" __declspec(dllexport)

// ---- ViceHook
struct Script { HMODULE m; void (*main)(); void* fiber; void (*unload)(); };
static Script g_s;
static void* g_host;
static uint64_t g_id, g_a[8];
alignas(16) static uint64_t g_r[4];
static int g_n;
static void CALLBACK run(void* p) { ((Script*)p)->main(); for (;;) SwitchToFiber(g_host); }
E void scriptRegister(HMODULE m, void (*f)()) { g_s = {m, f, nullptr, nullptr}; }
E void scriptUnregister(HMODULE) { if (g_s.fiber) DeleteFiber(g_s.fiber); g_s = {}; }
E void unloadHandlerRegister(HMODULE, void (*f)()) { g_s.unload = f; }
static void *g_detourWants;  // and of the question whether the player should reload
static void *g_detour, *g_detourHand, *g_detourGun, *g_detourTurn;  // what a plugin put in front of the game's choice of a record
E int g_refuse = 0;  // 1: no hooks at all, 2: none for the pace of clips
E int g_wristSet = 0; E double g_wristMost = 0;  // degrees
struct Who { uint64_t a, b; };
E BOOL pedBoneRotationSet(Who w, int bone, float x, float y, float z) { if (!w.a || bone != 0x872E) return FALSE; g_wristSet = 1; for (float v : {x, y, z}) if (std::fabs(v) > g_wristMost) g_wristMost = std::fabs(v); return TRUE; }
E void pedBoneRotationClear(Who, int bone) { if (bone == 0x872E) g_wristSet = 0; }
E void leave() { if (g_s.unload) g_s.unload(); g_detour = g_detourHand = g_detourGun = g_detourWants = g_detourTurn = nullptr; g_wristSet = 0; }  // what a plugin reload does before unloading
E void scriptWait(DWORD) { SwitchToFiber(g_host); }
E uint32_t g_version = 1794606036;
E uint32_t getGameVersion() { return g_version; }
E BOOL nativeExists(uint64_t) { return TRUE; }
E char g_log[1 << 16] = "";
E void logLine(const char* s) { if (strlen(g_log) + strlen(s) + 2 < sizeof g_log) { strcat(g_log, s); strcat(g_log, "\n"); } }

// ---- the tables of times
struct Record { uint32_t hash; float time, second; uint32_t pad; uint64_t when; };
struct Set { uint64_t u0; Record* first; uint32_t u1, count; Record** more; };
struct Entry { uint32_t hash, pad; Set* set; };
struct Table { uint64_t u0; uint32_t id, parent; uint64_t u1; Entry* entries; uint16_t count; };
struct Line { uint32_t hash; float time, second; int more; };  // more: variants, each 0.1 s longer
// Guns: 0 Duke 556, 1 VF5, 2 VF5C (they share a table), 3 Gorse 425 (shell by shell).
static const uint32_t kHash[4] = {0x298D4E30, 0x9B877501, 0xEDDA1BF8, 0x73C0E6BD};
static const uint32_t kKind[4] = {0x792C3EC5, 0xA3BDC99D, 0xA3BDC99D, 0x84F88966};
static const Line kLines[3][7] = {
    {{0x062BE6B3, 0.75f, 0, 0}, {0x2132DCD0, 0.70f, 0.1f, 1}, {0x4C2741FC, 1.55f, 0, 2}, {0x86DAD29B, 1.30f, 0, 0}, {0xCFFF585F, 1.30f, 0, 1}},  // the last: not a reload
    {{0x062BE6B3, 0.60f, 0, 0}, {0x4C2741FC, 1.20f, 0, 0}, {0xF000069B, 0.40f, 0, 0}},
    {{0x11B81C77, 0.50f, 0, 0}, {0x3A39C8CE, 0.40f, 0, 0}, {0x4EDDC971, 0.90f, 0, 0}}};
static Record g_rec[2][3][7][3];
static Record* g_more[2][3][7][2];
static Set g_set[2][3][7];
static Entry g_ent[2][3][7];
static Table g_tab[2][3];
static int g_place = 0;
static uint8_t g_weaponRec[4][0x160];
static void* g_data[4][4];
static uint64_t g_item[4][8];
static int tableIndex(int gun) { return gun < 2 ? gun : gun - 1; }
E Record* record(int gun, uint32_t hash, int variant) {
    const int t = tableIndex(gun);
    for (int i = 0; i < 7; ++i) if (kLines[t][i].hash == hash) return &g_rec[g_place][t][i][variant];
    return nullptr;
}
E void loadSave(int moved) {  // the game builds its data again
    g_place = moved;
    for (int t = 0; t < 3; ++t) {
        int n = 0;
        for (int i = 0; i < 7 && kLines[t][i].hash; ++i, ++n) {
            const Line& l = kLines[t][i];
            for (int v = 0; v < 3; ++v) g_rec[moved][t][i][v] = {0x1234u + v, l.time + 0.1f * v, l.second, 0, 0};
            for (int v = 0; v < 2; ++v) g_more[moved][t][i][v] = &g_rec[moved][t][i][v + 1];
            g_set[moved][t][i] = {0, &g_rec[moved][t][i][0], 0, (uint32_t)l.more, l.more ? g_more[moved][t][i] : nullptr};
            g_ent[moved][t][i] = {l.hash, 0, &g_set[moved][t][i]};
        }
        g_tab[moved][t] = {0, 0xAA00u + t, 0, 0, g_ent[moved][t], (uint16_t)n};
    }
    for (int i = 0; i < 4; ++i) {
        g_item[i][5] = (uint64_t)g_data[i];
        g_data[i][2] = g_weaponRec[i];
        *(uint32_t*)(g_weaponRec[i] + 0x74) = 0xAA00u + tableIndex(i);
        *(uint32_t*)(g_weaponRec[i] + 0x148) = kKind[i];
    }
}
E void oddRecord(int gun) { *(uint32_t*)(g_weaponRec[gun] + 0x148) = 1; }
E int g_lookups = 0;
static uintptr_t findItem(uint32_t h) { ++g_lookups; for (int i = 0; i < 4; ++i) if (kHash[i] == h) return (uintptr_t)g_item[i]; return 0; }
static uintptr_t findTable(uint32_t id) { return id - 0xAA00u < 3 ? (uintptr_t)&g_tab[g_place][id - 0xAA00u] : 0; }

// ---- the player and the guns' machines: one for each gun
struct Machine { uint8_t b[0x160]; template <class T> T& at(int i) { return *(T*)(b + i); } };
static Machine g_stance, g_machine[5], g_stranger;  // machine 0 is nobody's; a stranger holds the same gun as you
static uint8_t g_ped[0x100], g_part4B[0x1800], g_part33[0x1100], g_body[0xD00], g_object[5][0x11D0];
static uint16_t g_index[2 * 0x4D];
static struct { void* at; uint64_t size; } g_parts[0x4D];
static uint32_t g_ids[5] = {0, 0x00160000, 0x00160000, 0x00160000, 0x00160000};
static struct { void* at; uint32_t size, u[7]; void* ids; uint32_t full; } g_weapons;
E float& pace() { return *(float*)(g_body + 0xCA4); }
E uint32_t g_weapon = 0;
static int held() { for (int i = 0; i < 4; ++i) if (kHash[i] == g_weapon) return i; return -1; }

// The game's choice when a step begins: one of the step's records. A plugin may stand in front of it.
static int g_variant = 0;
using Choose = uintptr_t(__fastcall*)(uintptr_t, uintptr_t, uintptr_t);
static uintptr_t __fastcall chooseItself(uintptr_t machine, uintptr_t, uintptr_t set) { const Set* s = (Set*)set; return *(uint32_t*)machine == 0 ? 0 : (uintptr_t)(g_variant ? s->more[g_variant - 1] : s->first); }
static Record* choose(Machine& m, int gun, uint32_t step, int variant) {
    const int t = tableIndex(gun);
    for (int i = 0; i < 7; ++i)
        if (kLines[t][i].hash == step) {
            g_variant = variant;
            return (Record*)(g_detour ? (Choose)g_detour : chooseItself)((uintptr_t)&m, (uintptr_t)&kLines[t][i], (uintptr_t)&g_set[g_place][t][i]);
        }
    return nullptr;
}
E double given(int gun, uint32_t step, int variant, int stranger) {  // the time your gun (or a stranger's) would get for a step
    const int h = held();
    return choose(stranger || h < 0 ? g_stranger : g_machine[h + 1], gun, step, variant)->time;
}
E double givenPause(int gun, uint32_t step) { return choose(held() < 0 ? g_stranger : g_machine[held() + 1], gun, step, 0)->second; }
static const uint8_t kChooseBytes[16] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81, 0xEC, 0x38};
E void* getGameBase();
E float& pace();
// How fast a clip runs: the hands' and the gun's.
static const uint8_t kHandBytes[24] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81, 0xEC, 0x58, 0x01, 0x00, 0x00, 0xC5, 0x78, 0x29, 0xAC, 0x24};
static const uint8_t kGunBytes[16] = {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x28, 0x40, 0x8A, 0x6A, 0x08};
using HandPace = float(__fastcall*)(uintptr_t, uintptr_t, uintptr_t, uint32_t, uint64_t);
using GunPaces = void(__fastcall*)(uintptr_t, uint8_t*, float*, float*);
static double timeNow();
static float __fastcall handItself(uintptr_t, uintptr_t b, uintptr_t c, uint32_t d, uint64_t e) { return b == 2 && c == 3 && d == 4 && (e & 0xFF) == 5 ? pace() / (float)timeNow() : 99.0f; }
static void __fastcall gunItself(uintptr_t, uint8_t* fresh, float* first, float*) { const float v = (float)(1 / timeNow()); if (v != first[1]) first[1] = v, fresh[8] = 1; }
static uintptr_t __fastcall whose(uintptr_t part) { return *(uintptr_t*)(part + 0x10); }
// Should the player reload? Only asked with g_auto = 1. g_foreign: the stance of somebody who isn't the player.
E int g_auto = 0, g_pressed = 0, g_before = 0, g_after = 0, g_foreign = 0;
E int g_rounds;
E int g_reloading;
E void startReload();
static uint8_t g_other[0x100];
static uintptr_t g_asks[4];
static bool __fastcall pressedItself(uint32_t who) { return who == 0x460001 && g_pressed; }
static void __fastcall beforeItself(uintptr_t) { ++g_before; }
static void __fastcall afterItself(uintptr_t) { ++g_after; }
static void __fastcall wantsItself(uintptr_t s) { beforeItself(s); if (!g_reloading && (pressedItself(0x460001) || g_rounds == 0)) startReload(); afterItself(s); }
static const uint8_t kWantsBytes[24] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x89, 0xCE, 0xE8, 0xC2, 0x02, 0x00, 0x00, 0x48, 0x8B, 0x46, 0x08, 0x8B, 0x88, 0x9C, 0x00, 0x00, 0x00};
// The gun's two reloads: a small graph with the states at rest, part-full and empty, and the rule that keeps the last one shut.
struct State { uint32_t hash; int kind; };
struct Edge { uint32_t hash, from, to, rest[15]; };
struct Graph { uint8_t a[0x20]; State** states; uint64_t stateCount; Edge** edges; uint64_t edgeCount; };
static State g_rest = {0x71C21326, 1}, g_partState = {0x1A52D583, 8}, g_emptyState = {0xBE0AA5A0, 8};
static Edge g_edges[2] = {{0x86DAD29B, 0x71C21326, 0x1A52D583}, {0x4C2741FC, 0x71C21326, 0xBE0AA5A0}};
static State* g_stateList[3] = {&g_rest, &g_partState, &g_emptyState};
static Edge* g_edgeList[2] = {&g_edges[0], &g_edges[1]};
static Graph g_graph = {{}, g_stateList, 3, g_edgeList, 2};
static uint8_t g_task[0x400];
static uintptr_t g_rules[2];
E int g_noEmpty = 0, g_swapped = 0;  // 1: this gun has no way into the empty reload; how often a step took another's place
static void begin(uint32_t step);
static void __fastcall turnItself(uintptr_t) {}
static bool __fastcall allowedItself(uintptr_t, uintptr_t step) { return !g_noEmpty && (((Edge*)step)->to != 0xBE0AA5A0 || g_task[0x238]); }
static void __fastcall beginItself(uintptr_t, uintptr_t step) { ++g_swapped; begin(((Edge*)step)->hash); }
static const uint8_t kTurnBytes[24] = {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x83, 0xB9, 0xC4, 0x00, 0x00, 0x00, 0x00, 0x74, 0x08, 0x48, 0x83, 0xC4, 0x20, 0x5B, 0x5F, 0x5E, 0xC3};
static const uint8_t kRuleBytes[24] = {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x48, 0x41, 0x83, 0x78, 0x04, 0x08, 0x48, 0x89, 0xD3, 0x48, 0x89, 0xCE, 0x0F, 0x85, 0xC3, 0x00};
E int hookInstall(HMODULE, void* target, void* detour, void** original, const void* expected, int size) {
    uint8_t* const base = (uint8_t*)getGameBase();
    for (int i = 0; i < 5; ++i) if (((uint8_t*)target)[i] == 0xC5 || ((uint8_t*)target)[i] == 0xC4) return 0;  // what the hook can't move
    if (((uint8_t*)target)[4] == 0xC5) return 0;
    if (g_refuse != 2 && !g_refuse && !g_detourHand && target == base + 0x1255C60 && !memcmp(target, expected, size)) { *original = (void*)handItself; g_detourHand = detour; return 8; }
    if (!g_refuse && !g_detourGun && target == base + 0x7F7240 && !memcmp(target, expected, size)) { *original = (void*)gunItself; g_detourGun = detour; return 9; }
    if (g_refuse != 1 && !g_detourWants && target == base + 0x56C4DE0 && !memcmp(target, expected, size)) { *original = (void*)wantsItself; g_detourWants = detour; return 10; }
    if (!g_refuse && !g_detourTurn && target == base + 0x52D9FD0 && !memcmp(target, expected, size)) { *original = (void*)turnItself; g_detourTurn = detour; return 11; }
    if (g_refuse == 1 || g_detour || target != (uint8_t*)getGameBase() + 0x4EAF00 || memcmp(target, expected, size)) return 0;
    *original = (void*)chooseItself;
    g_detour = detour;
    return 7;
}

// What is in the gun: a list of loads in its object, and the game's two functions that change it.
E int g_total = 90, g_keepsTotal = 0;  // g_keepsTotal: a game that doesn't take the new total
E uint32_t g_tap = 0;  // the control that is pressed in this frame
E int g_belt = 0;      // 1: the hand goes down to the belt in the middle of a step
struct LoadOf { uint32_t size, zero, kind; int rounds, total; };
static LoadOf g_loads[5][2];
static void showLoad(int gun) {
    uint8_t* const o = g_object[gun + 1];
    *(uint32_t*)(o + 0x10) = kHash[gun];
    o[0x11CB] = 2;
    *(void**)(o + 0x328) = g_loads[gun + 1];
    *(uint16_t*)(o + 0x330) = 2;
    *(uint32_t*)(o + 0x338) = 1;  // the second one is in it
    g_loads[gun + 1][1].rounds = g_rounds;
    g_loads[gun + 1][1].total = g_total;
}
static void __fastcall setRounds(uintptr_t o, int n, int) { g_rounds = n; (*(LoadOf**)(o + 0x328))[1].rounds = n; }
static void __fastcall setTotal(uintptr_t o, int n, int which) { if (g_keepsTotal || which != 1) return; g_total = n; (*(LoadOf**)(o + 0x328))[1].total = n; }

static void put(uint8_t* p, uintptr_t rva, const void* v, size_t n) { VirtualAlloc(p + rva, n, MEM_COMMIT, PAGE_EXECUTE_READWRITE); memcpy(p + rva, v, n); }
template <class T> static void ptr(uint8_t* p, uintptr_t rva, T v) { put(p, rva, &v, sizeof v); }
E void* getGameBase() {
    static uint8_t* p = nullptr;
    if (p) return p;
    p = (uint8_t*)VirtualAlloc(nullptr, 0xAC00000, MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    loadSave(0);
    // Begins like the game's search, then calls findItem.
    uint8_t c[] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x28, 0x85, 0xC9, 0x0F, 0x84, 0x0C, 0, 0, 0, 0x48, 0xB8, 0, 0, 0, 0,
                   0, 0, 0, 0, 0xFF, 0xD0, 0x48, 0x83, 0xC4, 0x28, 0x5B, 0x5F, 0x5E, 0x41, 0x5C, 0x41, 0x5E, 0x41, 0x5F, 0xC3};
    auto* f = &findItem;
    memcpy(c + 23, &f, 8);
    put(p, 0x81790, c, sizeof c);
    // push rsi; mov rax, [there]; test; sete; test ... then: pop rsi; jump to findTable.
    uint8_t d[] = {0x56, 0x48, 0x8B, 0x05, 0x38, 0x7A, 0x93, 0x05, 0x48, 0x85, 0xC0, 0x0F, 0x94, 0xC2, 0x85, 0xC9, 0x5E, 0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0};
    auto* t = &findTable;
    memcpy(d + 19, &t, 8);
    put(p, 0x2C309F0, d, sizeof d);
    ptr<uint64_t>(p, 0x8568430, 0);
    put(p, 0x4EAF00, kChooseBytes, sizeof kChooseBytes);
    put(p, 0x1255C60, kHandBytes, sizeof kHandBytes);
    put(p, 0x7F7240, kGunBytes, sizeof kGunBytes);
    uint8_t w[] = {0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0};  // jump to whose
    auto* wf = &whose;
    memcpy(w + 2, &wf, 8);
    put(p, 0x4DB7A60, w, sizeof w);
    put(p, 0x56C4DE0, kWantsBytes, sizeof kWantsBytes);
    auto* pf = &pressedItself; memcpy(w + 2, &pf, 8); put(p, 0xBC4670, w, sizeof w);
    auto* bf = &beforeItself; memcpy(w + 2, &bf, 8); put(p, 0x56C50B0, w, sizeof w);
    auto* af = &afterItself; memcpy(w + 2, &af, 8); put(p, 0x56C5530, w, sizeof w);
    // Each begins like the game's own, then gives the stack back and jumps to the function above.
    uint8_t sr[] = {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x28, 0xF6, 0x81, 0xCB, 0x11, 0x00, 0x00, 0x02, 0x0F, 0x84, 0xA5, 0x00, 0x00, 0x00,
                    0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0x48, 0x83, 0xC4, 0x28, 0x5B, 0x5D, 0x5F, 0x5E, 0x41, 0x5E, 0x41, 0x5F, 0xFF, 0xE0};
    auto* srf = &setRounds; memcpy(sr + 27, &srf, 8); put(p, 0xDFA360, sr, sizeof sr);
    uint8_t ta[] = {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x78, 0xC5, 0xF8, 0x29, 0x7C, 0x24, 0x60, 0xC5, 0xF8, 0x29, 0x74, 0x24, 0x50,
                    0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0x48, 0x83, 0xC4, 0x78, 0x5B, 0x5D, 0x5F, 0x5E, 0x41, 0x5E, 0x41, 0x5F, 0xFF, 0xE0};
    auto* taf = &setTotal; memcpy(ta + 26, &taf, 8); put(p, 0xDFB290, ta, sizeof ta);
    // These two begin like the game's own and take a step: the stack back, then on to the function above.
    put(p, 0x52D9FD0, kTurnBytes, sizeof kTurnBytes);
    put(p, 0x1EB690, kRuleBytes, sizeof kRuleBytes);
    uint8_t be[] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x85, 0xD2, 0x74, 0x65, 0x48, 0xB8, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x48, 0x89, 0xD6,
                    0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0x48, 0x83, 0xC4, 0x28, 0x5F, 0x5E, 0xFF, 0xE0};
    auto* bef = &beginItself; memcpy(be + 26, &bef, 8); put(p, 0x4E8B10, be, sizeof be);
    uint8_t al[] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81, 0xEC, 0x28, 0x01, 0x00, 0x00, 0x48, 0x8B, 0x41, 0x08, 0x0F, 0x1F, 0x00,
                    0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0x48, 0x81, 0xC4, 0x28, 0x01, 0x00, 0x00, 0x5B, 0x5D, 0x5F, 0x5E, 0x41, 0x5C, 0x41, 0x5D, 0x41, 0x5E, 0x41, 0x5F, 0xFF, 0xE0};
    auto* alf = &allowedItself; memcpy(al + 28, &alf, 8); put(p, 0x50A9F50, al, sizeof al);
    g_rules[0] = (uintptr_t)g_task;
    g_rules[1] = (uintptr_t)p + 0x1EB690;
    *(uint32_t*)(g_other + 0x9C) = 0x20002;
    // the player: index 1 in the list of peds, with its parts 0x33 and 0x4B
    *(uint32_t*)(g_ped + 0x9C) = 0x460001;
    memset(g_index, 0xFF, sizeof g_index);
    g_index[0x4D + 0x33] = g_index[0x4D + 0x4B] = 0;
    g_parts[0x33] = {g_part33, sizeof g_part33};
    g_parts[0x4B] = {g_part4B, sizeof g_part4B};
    ptr(p, 0xA94ACC0, (void*)g_ped);
    ptr<uint32_t>(p, 0xABBEECC, 0x4D);
    ptr(p, 0xABBEED8, (void*)g_index);
    ptr(p, 0xABBEEE8, (void*)g_parts);
    *(void**)(g_part33 + 0x10A8) = g_body;
    pace() = 1.0f;
    *(void**)(g_part4B + 0x1718) = &g_stance;
    g_stance.at<uint32_t>(4) = 0x1FFFF;
    g_weapons = {g_object, sizeof g_object[0], {}, g_ids, 0x80000000u};
    for (int i = 1; i < 5; ++i) {
        g_machine[i].at<uint32_t>(0) = 0x20001;  // whose it is
        g_machine[i].at<uint32_t>(4) = 0x160000 + i;
        *(void**)(g_object[i] + 0x780) = &g_machine[i];
    }
    g_stranger.at<uint32_t>(0) = 0x20002;
    g_stranger.at<uint32_t>(4) = 0x160009;
    ptr(p, 0xABBE940, (void*)&g_weapons);
    return p;
}

E int g_there = 1, g_rounds = 30, g_reloading = 0, g_mute = 0, g_deaf = 0, g_time = 1000;
E double g_wall = 0, g_handsLeft = 0, g_gunLeft = 0, g_slowest = 9;  // left: the furthest a movement was from its end when its time was up, beyond the one frame it can't help
E int g_jumps = 0;      // how often the part of the movement that is shown went back, or on by more than a frame
E double g_pulled = 0, g_lowest = 1;  // how far the hand came back, and the least of the step that was shown after it had passed 0.8
static double g_furthest;
E double g_reach = 30;  // cm the hand moves in the last fifth of a step, straight at the gun
E int g_foe = 0, g_badList = 0, g_asked = 0;  // somebody fights the player; the list can't be read; how often it was asked for
E int g_split = 0;  // 1: the step has a second clip from 0.88 on
E double g_apart = 0;   // the furthest the hands were from the part of the movement they should show
static double g_hands, g_gun, g_handsRate, g_gunRate, g_was;
static float g_timeSeen;
static float g_paceSeen = 1;
static uint32_t g_step;
static int g_shells;  // to come
static Machine* g_run = nullptr;
static Record* running() { return g_run->at<Record*>(0x68); }
static double timeNow() { return running()->time; }
static float askHand() { return (g_detourHand ? (HandPace)g_detourHand : handItself)((uintptr_t)g_ped, 2, 3, 4, 0xFFFFFF05); }
static float askGun() { static uintptr_t part[4]; const int gun = held(); part[2] = (uintptr_t)g_object[gun + 1]; static uintptr_t control[4]; control[2] = (uintptr_t)part; static float first[2], second[2] = {0, 7}; uint8_t fresh[16] = {}; (g_detourGun ? (GunPaces)g_detourGun : gunItself)((uintptr_t)control, fresh, first, second); return second[1] == 7 ? first[1] : 99.0f; }
struct Clip { uint32_t u; float share; };
struct Trans { uint8_t u[0x28]; Clip** clips; uint16_t count; };
static Clip g_clips[2] = {{0, 0.88f}, {0, 0.12f}};
static Clip* g_clipList[2] = {&g_clips[0], &g_clips[1]};
static Trans g_trans = {{}, g_clipList, 2};
static double progress() { const double p = g_run->at<float>(0x38) / running()->time; return p < 0 ? 0 : p > 1 ? 1 : p; }
static void begin(uint32_t step) {
    g_step = step;
    const int gun = held();
    g_run = &g_machine[gun + 1];
    g_run->at<Record*>(0x68) = choose(*g_run, gun, step, step == 0x4C2741FC && gun == 0 ? 1 : 0);  // the game picks a variant: 1.65 s
    g_run->at<float>(0x38) = 0;
    g_run->at<uint32_t>(0xC4) = 1;
    g_hands = g_gun = g_was = g_furthest = 0;
    g_run->at<Trans*>(0x20) = g_split ? &g_trans : (Trans*)&g_edges[step == 0x4C2741FC];
    g_run->at<Graph*>(8) = &g_graph;
    g_run->at<State*>(0x10) = &g_rest;
    g_run->at<State*>(0x28) = step == 0x4C2741FC ? &g_emptyState : &g_partState;
    g_run->at<uintptr_t*>(0x120) = g_rules;
    g_run->at<uint16_t>(0x128) = 1;
    g_paceSeen = pace();
    g_timeSeen = running()->time;
    g_handsRate = askHand();
    g_gunRate = askGun();
}
E double runningTime() { return g_run && g_reloading ? running()->time : 0; }
E void startReload() {
    g_reloading = 1;
    g_wall = g_handsLeft = g_gunLeft = g_apart = g_pulled = g_wristMost = 0;
    g_lowest = 1;
    g_slowest = 9;
    g_jumps = 0;
    const int gun = held();
    g_shells = 6 - g_rounds;
    g_task[0x238] = g_rounds == 0;
    *(uint32_t*)(g_task + 0x128) = 0x160001 + gun;
    begin(gun == 3 ? 0x4EDDC971 : g_rounds && gun == 0 ? 0x86DAD29B : 0x4C2741FC);
}
static void rest() { g_reloading = 0; g_run->at<uint32_t>(0xC4) = 3; g_run->at<float>(0x38) = 0; g_run = nullptr; }
static void stepOver() {
    switch (g_step) {
        case 0x4C2741FC: g_rounds = 30; begin(0x062BE6B3); break;
        case 0x86DAD29B: g_rounds = 30; begin(0x2132DCD0); break;
        case 0x4EDDC971:
        case 0x11B81C77: ++g_rounds; begin(--g_shells > 0 ? 0x11B81C77 : 0x3A39C8CE); break;
        default: rest();
    }
}
E void tick(int ms) {
    g_time += ms;
    const int gun = held();
    g_stance.at<uint32_t>(4) = gun < 0 ? 0x1FFFF : 0x160001 + gun;
    if (gun >= 0) g_machine[gun + 1].at<Table*>(0x58) = &g_tab[g_place][tableIndex(gun)];
    if (g_auto && gun >= 0) { g_asks[1] = (uintptr_t)(g_foreign ? g_other : g_ped); (g_detourWants ? (void(__fastcall*)(uintptr_t))g_detourWants : wantsItself)((uintptr_t)g_asks); }
    if (g_run && (!g_reloading || gun < 0 || g_run != &g_machine[gun + 1])) rest();  // cancelled
    if (g_run && g_detourTurn) ((void(__fastcall*)(uintptr_t))g_detourTurn)((uintptr_t)g_run);
    if (g_run) {
        g_wall += ms;
        const double dt = ms / 1000.0 * pace();
        float& at = g_run->at<float>(0x38);
        const double was = progress();  // with what a plugin did since the last frame
        if (std::fabs(was - g_was) > 0.35 || std::fabs((g_hands > 1 ? 1 : g_hands) - was) > 0.05) ++g_jumps;
        if (g_furthest > 0.8 && was < g_lowest) g_lowest = was;
        g_was = was;
        at += (float)dt;
        if (pace() != g_paceSeen && !g_deaf) g_paceSeen = pace(), g_handsRate = askHand();
        if (running()->time != g_timeSeen) g_timeSeen = running()->time, g_gunRate = askGun();
        g_gun += dt * g_gunRate;
        g_hands += ms / 1000.0 * g_handsRate;
        if (g_hands > g_furthest) g_furthest = g_hands;
        if (g_furthest - g_hands > g_pulled) g_pulled = g_furthest - g_hands;
        if (g_handsRate < g_slowest) g_slowest = g_handsRate;
        const double off = std::fabs((g_hands > 1 ? 1 : g_hands) - (g_gun > 1 ? 1 : g_gun));
        if (off > g_apart) g_apart = off;
        uint32_t& phase = g_run->at<uint32_t>(0xC4);  // 1: the movement, 2: a pause after it
        const float time = running()->time, all = time + running()->second;
        if (phase == 1 && at >= time) {
            const double hands = (g_hands > 1 ? g_hands - 1 : 1 - g_hands) - ms / 1000.0 * g_handsRate, gun = (g_gun > 1 ? g_gun - 1 : 1 - g_gun) - dt / time;
            if (hands > g_handsLeft) g_handsLeft = hands;
            if (gun > g_gunLeft) g_gunLeft = gun;
            phase = 2;
        }
        if (at >= all) stepOver();
    }
    if (gun >= 0) showLoad(gun);
    if (!g_host) g_host = ConvertThreadToFiber(nullptr);
    if (!g_s.m) return;
    if (!g_s.fiber) g_s.fiber = CreateFiber(1 << 20, run, &g_s);
    SwitchToFiber(g_s.fiber);
    g_tap = 0;
}

// ---- the game's functions
E void nativeInit(uint64_t id) { g_id = id; g_n = 0; }
E void nativePush64(uint64_t v) { g_a[g_n++ & 7] = v; }
E uint64_t* nativeCall() {
    g_r[0] = g_r[1] = 0;
    if (g_id == 0x6471F11FF69D8A77ull) g_r[0] = g_there;
    else if (g_id == 0x465FE2ABC5781BB4ull) *(uint32_t*)g_a[2] = g_weapon;
    else if (g_id == 0xC498B5E24B6DE1D7ull) { *(uint64_t*)g_a[2] = 0x77; g_r[0] = !g_mute; }
    else if (g_id == 0x767F0AE99870FF7Aull) { *(int*)g_a[2] = *(uint64_t*)g_a[3] == 0x77 ? g_rounds : -5; g_r[0] = 1; }
    else if (g_id == 0x739BA6AEDB4EFF39ull) g_r[0] = g_reloading;
    else if (g_id == 0xBF1794B1E83F8039ull) {  // a bone's place: she walks and turns all the time
        const double a = g_time * 0.0007, h = g_hands < 0.8 ? 0 : (g_hands - 0.8) * 5 * g_reach / 100;
        double p[3] = {0, 0, 0};
        switch ((int)g_a[2]) { case 0x872E: p[0] = 0.3; p[2] = -0.4 + h; break; case 0x590E: break; case 0xD3AB: p[1] = -0.25; break; default: p[1] = -0.35; p[2] = 0.2; }
        if (g_belt && (int)g_a[2] == 0x872E) {  // 25 cm away, to the magazine (10), down to the belt (45) and back
            const double at = g_hands < 0 ? 0 : g_hands > 1 ? 1 : g_hands, d = at < 0.15 ? 25 - 100 * at : at < 0.4 ? 10 + 140 * (at - 0.15) : at < 0.75 ? 45 - 100 * (at - 0.4) : 10;
            p[0] = 0.6 * d / 100; p[2] = -0.8 * d / 100;
        }
        float* o = (float*)g_r; o[0] = (float)(g_time * 0.002 + p[0] * std::cos(a) - p[1] * std::sin(a)); o[1] = (float)(5 + p[0] * std::sin(a) + p[1] * std::cos(a)); o[2] = (float)(1 + p[2]);
    }
    else if (g_id == 0x8173B594DC070A03ull) {  // everybody near: somebody walking by, a dead foe, and the one who fights
        static uint64_t list[11] = {1, 0, 3, 0, 1, 501, 9, 502, 9, 503, 9};
        ++g_asked;
        *(uint64_t*)g_a[2] = g_badList ? 0x123456789008ull : (uint64_t)list;
    }
    else if (g_id == 0x9959D871B7A60E03ull) g_r[0] = g_a[2] == g_there && (g_a[0] == 502 || (g_a[0] == 503 && g_foe));
    else if (g_id == 0x7736AFC7CCE82124ull) g_r[0] = g_a[0] == 502;
    else if (g_id == 0xD1F0E9882BD42914ull) g_r[0] = 1;
    else if (g_id == 0xE224B6D0A7FBE8EFull) g_r[0] = g_tap && g_a[0] == 0 && g_a[1] == g_tap;
    else if (g_id == 0x582C0998B0981713ull) g_r[0] = g_time;
    return g_r;
}
