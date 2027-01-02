// ImmersiveReload.asi - reload speed per weapon, and reloads that can go wrong, for GTA VI under ViceHook (LarpCity, CNF 2.0).
// Copyright (C) 2026 kaz. SPDX-License-Identifier: GPL-3.0-or-later
//
// How it works: the game has a time for every step of a gun's reload, and the gun, the hands and the game's own clock all follow
// it. When a step of the gun in your hand begins, the mod answers the game's question for that time with the one you chose
// (times.inc). A fumble makes the step in which the magazine goes in very long for a moment, so the hand stops and then goes on
// (fumble.inc), and the reload always finishes by itself. NPCs can have a speed and a chance of their own (npc.inc), an empty gun
// can wait for you instead of reloading by itself (manual.inc) and click (click.inc), and the old magazine can fall with the rounds
// that are left in it (magazine.inc).
//
// Two parts: a ViceHook script, which works with or without Kerosene, and a Kerosene addon (Addons > Immersive Reload) that
// changes the settings live and writes them back to ImmersiveReload.ini. No hotkeys.
// ViceHook's exports are looked up at run time, so this builds without ViceHook.lib.

#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <string>

#include "../include/kerosene_addon.h"

#define IMMERSIVERELOAD_VERSION "0.6.2"

// ---------------------------------------------------------------------------
// ViceHook (resolved at run time)
// ---------------------------------------------------------------------------
namespace vh {
void (*scriptRegister)(HMODULE, void (*)());
void (*scriptUnregister)(HMODULE);
void (*scriptWait)(DWORD);
void (*nativeInit)(uint64_t);
void (*nativePush64)(uint64_t);
uint64_t* (*nativeCall)();
BOOL (*nativeExists)(uint64_t);
void (*logLine)(const char*);
uint32_t (*getGameVersion)();
void* (*getGameBase)();
void (*unloadHandlerRegister)(HMODULE, void (*)());
int (*hookInstall)(HMODULE, void*, void*, void**, const void*, int);
struct Who { uint64_t a, b; };
BOOL (*pedBoneRotationSet)(Who, int, float, float, float);
void (*pedBoneRotationClear)(Who, int);

template <typename T>
static bool get(HMODULE h, const char* name, T& out) {
    out = reinterpret_cast<T>(GetProcAddress(h, name));
    return out != nullptr;
}
static bool resolve() {
    HMODULE h = GetModuleHandleW(L"ViceHook.dll");
    if (!h) return false;
    get(h, "logLine", logLine);
    get(h, "getGameVersion", getGameVersion);
    get(h, "getGameBase", getGameBase);
    get(h, "unloadHandlerRegister", unloadHandlerRegister);
    get(h, "hookInstall", hookInstall);
    get(h, "pedBoneRotationSet", pedBoneRotationSet);
    get(h, "pedBoneRotationClear", pedBoneRotationClear);
    return get(h, "scriptRegister", scriptRegister) && get(h, "scriptUnregister", scriptUnregister) && get(h, "scriptWait", scriptWait) &&
           get(h, "nativeInit", nativeInit) && get(h, "nativePush64", nativePush64) && get(h, "nativeCall", nativeCall) &&
           get(h, "nativeExists", nativeExists);
}
}  // namespace vh

static void logf(const char* fmt, ...) {
    if (!vh::logLine) return;
    char buf[512];
    const int n = snprintf(buf, sizeof(buf), "[ImmersiveReload] ");
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf + n, sizeof(buf) - n, fmt, ap);
    va_end(ap);
    vh::logLine(buf);
}

// ---------------------------------------------------------------------------
// The game's functions (ids for build 1794606036). Arguments and results are 8-byte cells; an entity is two.
// ---------------------------------------------------------------------------
struct Entity {
    uint64_t a = 0, b = 0;
    bool valid() const { return a != 0 || b != 0; }
};

namespace nid {
constexpr uint64_t PLAYER_PED_ID = 0x6471F11FF69D8A77ull;
constexpr uint64_t GET_PED_BONE_COORDS = 0xBF1794B1E83F8039ull;
constexpr uint64_t GET_CURRENT_PED_WEAPON = 0x465FE2ABC5781BB4ull;
constexpr uint64_t GET_CURRENT_PED_WEAPON_GUID = 0xC498B5E24B6DE1D7ull;
constexpr uint64_t GET_AMMO_IN_CLIP_BY_INVENTORY_UID = 0x767F0AE99870FF7Aull;
constexpr uint64_t IS_PED_RELOADING = 0x739BA6AEDB4EFF39ull;
constexpr uint64_t GET_GAME_TIMER = 0x582C0998B0981713ull;
constexpr uint64_t GET_PED_NEARBY_PEDS = 0x8173B594DC070A03ull;
constexpr uint64_t IS_PED_IN_COMBAT = 0x9959D871B7A60E03ull;
constexpr uint64_t IS_PED_DEAD_OR_DYING = 0x7736AFC7CCE82124ull;
constexpr uint64_t DOES_ENTITY_EXIST = 0xD1F0E9882BD42914ull;
constexpr uint64_t IS_CONTROL_JUST_PRESSED = 0xE224B6D0A7FBE8EFull;
}  // namespace nid

static void push(uint64_t c) { vh::nativePush64(c); }
static void push(const Entity& e) { push(e.a); push(e.b); }
static void push(void* p) { push(static_cast<uint64_t>(reinterpret_cast<uintptr_t>(p))); }

static Entity playerPed() {
    vh::nativeInit(nid::PLAYER_PED_ID);
    const uint64_t* r = vh::nativeCall();
    return {r[0], r[1]};
}
static uint32_t heldWeapon(const Entity& ped) {
    alignas(16) uint64_t out[2] = {};
    vh::nativeInit(nid::GET_CURRENT_PED_WEAPON);
    push(ped);
    push(out);
    push(0ull);
    push(0ull);
    vh::nativeCall();
    return static_cast<uint32_t>(out[0]);
}
// The rounds in the magazine of the gun in hand (-1: the game doesn't say).
static int roundsIn(const Entity& ped) {
    alignas(16) uint64_t gun[4] = {}, n[2] = {};
    vh::nativeInit(nid::GET_CURRENT_PED_WEAPON_GUID);
    push(ped);
    push(gun);
    if (!(vh::nativeCall()[0] & 0xFF)) return -1;
    vh::nativeInit(nid::GET_AMMO_IN_CLIP_BY_INVENTORY_UID);
    push(ped);
    push(n);
    push(gun);
    if (!(vh::nativeCall()[0] & 0xFF)) return -1;
    return static_cast<int>(static_cast<uint32_t>(n[0]));
}
static bool reloading(const Entity& ped) {
    vh::nativeInit(nid::IS_PED_RELOADING);
    push(ped);
    return (vh::nativeCall()[0] & 0xFF) != 0;
}
static int gameTimer() {
    vh::nativeInit(nid::GET_GAME_TIMER);
    return static_cast<int>(vh::nativeCall()[0]);
}
constexpr uint32_t kReloadButton = 0xE30CD707, kTrigger = 0x07CE1E61;  // INPUT_RELOAD, INPUT_ATTACK: whatever key or button it is
static bool pressed(uint32_t control) {
    static int can = -1;
    if (can < 0) can = vh::nativeExists(nid::IS_CONTROL_JUST_PRESSED) ? 1 : 0;
    if (!can) return false;
    vh::nativeInit(nid::IS_CONTROL_JUST_PRESSED);
    push(0ull);
    push(static_cast<uint64_t>(control));
    return (vh::nativeCall()[0] & 0xFF) != 0;
}
// ---------------------------------------------------------------------------
// Guns and settings (ImmersiveReload.ini beside the .asi)
// ---------------------------------------------------------------------------
struct Gun {
    uint32_t hash, story;
    float speed;
    uint32_t kind;
    int page;
    const char* name;
};
#include "guns.inc"
constexpr int kGunCount = sizeof(kGuns) / sizeof(kGuns[0]);
constexpr int kPageCount = sizeof(kPages) / sizeof(kPages[0]);
constexpr int kMin = 25, kMax = 300;

static HMODULE g_module;
#include "times.inc"
#include "fumble.inc"
#include "npc.inc"
#include "manual.inc"
#include "magazine.inc"
#include "ditch.inc"
#include "click.inc"

struct GunState {
    int percent = 100;
    double wall[2] = {};     // the last clean reload with a part-full [0] and an empty [1] magazine: seconds
    int wallPercent[2] = {}; // and the speed it was done at
};
static GunState g_guns[kGunCount];

static struct Config {
    bool enabled = true;
    int all = 100;
    fumble::Settings fumble;
    bool autoReload = false;  // false: an empty gun waits until you press reload
    int npcSpeed = 100, npcChance = 30;
    magazine::Settings magazine;
    int click = 60;  // percent: how loud an empty gun clicks, 0 = not at all
    bool logReloads = true;
} cfg;

static std::wstring g_ini;
static ULONGLONG g_lastChange = 0;
static const KeroseneApiV1* g_api = nullptr;
static bool g_npcOff = false;  // "Turn Everything Off" was chosen: their numbers stay, but don't count
static bool g_gunOff = false;  // the same for the magazine and the click
static int magazineMode() { return g_gunOff ? magazine::kAsInGame : cfg.magazine.mode; }

static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static int iniInt(const wchar_t* sec, const wchar_t* key, int def, int lo, int hi) {
    return clamp(static_cast<int>(GetPrivateProfileIntW(sec, key, def, g_ini.c_str())), lo, hi);
}
static void loadConfig() {
    static bool loaded = false;
    if (loaded) return;
    loaded = true;
    wchar_t path[MAX_PATH * 2];
    GetModuleFileNameW(g_module, path, MAX_PATH * 2);
    g_ini = path;
    const size_t dot = g_ini.find_last_of(L'.');
    if (dot != std::wstring::npos) g_ini.resize(dot);
    g_ini += L".ini";
    cfg.enabled = iniInt(L"general", L"enabled", 1, 0, 1) != 0;
    cfg.all = iniInt(L"general", L"all_guns", 100, kMin, kMax);
    cfg.fumble.fumbles = iniInt(L"general", L"fumbles", 1, 0, 1) != 0;
    cfg.fumble.chance = iniInt(L"general", L"fumble_chance", 10, 0, 100);
    cfg.fumble.stress = iniInt(L"general", L"combat_stress", 1, 0, 1) != 0;
    cfg.fumble.stressChance = iniInt(L"general", L"combat_chance", 25, 0, 100);
    cfg.fumble.costMs = iniInt(L"general", L"fumble_time", 700, 200, 3000);
    cfg.fumble.motion = iniInt(L"general", L"fumble_motion", 0, 0, 1);
    cfg.fumble.pullCm = iniInt(L"general", L"fumble_pull", 4, 1, 10);
    cfg.fumble.earlyMs = iniInt(L"general", L"fumble_early", 150, 0, 1000);
    cfg.fumble.varied = iniInt(L"general", L"fumble_varied", 1, 0, 1) != 0;
    cfg.magazine.mode = iniInt(L"general", L"magazine", 2, 0, 2);
    cfg.magazine.stowMs = iniInt(L"general", L"magazine_stow", 400, 0, 1500);
    cfg.magazine.quick = iniInt(L"general", L"magazine_quick", 130, 100, 200);
    cfg.magazine.windowMs = iniInt(L"general", L"double_tap", 350, 150, 800);
    cfg.click = iniInt(L"general", L"empty_click", 60, 0, 100);
    cfg.autoReload = iniInt(L"general", L"auto_reload", 0, 0, 1) != 0;
    cfg.npcSpeed = iniInt(L"general", L"npc_speed", 100, kMin, kMax);
    cfg.npcChance = iniInt(L"general", L"npc_fumble_chance", 30, 0, 100);
    cfg.logReloads = iniInt(L"general", L"log_reloads", 1, 0, 1) != 0;
    for (int i = 0; i < kGunCount; ++i) {
        wchar_t key[16];
        swprintf(key, 16, L"0x%08X", kGuns[i].hash);
        g_guns[i].percent = iniInt(L"guns", key, 100, kMin, kMax);
    }
}

// The whole file at once: one write takes a moment, one for each setting took many.
static void saveConfig() {
    static SRWLOCK lock = SRWLOCK_INIT;  // the menu and the script both save
    AcquireSRWLockExclusive(&lock);
    g_lastChange = 0;
    const fumble::Settings& f = cfg.fumble;
    static char text[8192];
    int n = snprintf(text, sizeof(text),
                     "; ImmersiveReload - settings. The mod's page in Kerosene (F4 > Addons > Immersive Reload) changes them too.\r\n"
                     "[general]\r\n"
                     "; 1 = reloads take the speeds below, 0 = the game's own\r\n"
                     "enabled = %d\r\n"
                     "; percent, on top of each gun's own number\r\n"
                     "all_guns = %d\r\n"
                     "; 1 = you can fumble a reload: the magazine misses, and goes in after a moment\r\n"
                     "fumbles = %d\r\n"
                     "; how many reloads in a hundred\r\n"
                     "fumble_chance = %d\r\n"
                     "; 1 = another chance while somebody is fighting you, and for 5 seconds after\r\n"
                     "combat_stress = %d\r\n"
                     "combat_chance = %d\r\n"
                     "; about how long a fumble costs you, in milliseconds\r\n"
                     "fumble_time = %d\r\n"
                     "; what the hand does: 0 = tries again, 1 = stops short\r\n"
                     "fumble_motion = %d\r\n"
                     "; how far the hand comes out again before it tries a second time, in centimetres\r\n"
                     "fumble_pull = %d\r\n"
                     "; how long before the magazine is in the hand stops, in milliseconds at the game's own speed\r\n"
                     "fumble_early = %d\r\n"
                     "; 1 = fumbles differ: a quick bump, one failed try, a longer struggle, or two failed tries. 0 = always one failed try\r\n"
                     "fumble_varied = %d\r\n"
                     "; the old magazine: 0 = as in the game, no round is ever lost, 1 = the rounds left in it are always lost,\r\n"
                     "; 2 = one tap of the reload button keeps it, two taps drop it for a faster reload\r\n"
                     "magazine = %d\r\n"
                     "; with 2: what keeping it costs in milliseconds, the speed after two taps in percent, and how close together they are\r\n"
                     "magazine_stow = %d\r\n"
                     "magazine_quick = %d\r\n"
                     "double_tap = %d\r\n"
                     "; how loud an empty gun clicks when you pull the trigger, in percent. 0 = it doesn't\r\n"
                     "empty_click = %d\r\n"
                     "; 1 = an empty gun reloads by itself, as in the game, 0 = it waits until you press reload\r\n"
                     "auto_reload = %d\r\n"
                     "; NPCs: the speed of their reloads in percent (100 = the game's own), and how many in a hundred go wrong\r\n"
                     "npc_speed = %d\r\n"
                     "npc_fumble_chance = %d\r\n"
                     "; 1 = write every reload to ViceHook.log\r\n"
                     "log_reloads = %d\r\n\r\n"
                     "; Reload speed of each gun in percent: 100 = as in the game, 80 = slower, 125 = faster\r\n"
                     "[guns]\r\n",
                     cfg.enabled, cfg.all, f.fumbles, f.chance, f.stress, f.stressChance, f.costMs, f.motion, f.pullCm, f.earlyMs, f.varied, cfg.magazine.mode, cfg.magazine.stowMs,
                     cfg.magazine.quick, cfg.magazine.windowMs, cfg.click, cfg.autoReload, cfg.npcSpeed, cfg.npcChance, cfg.logReloads);
    for (int p = 0; p < kPageCount; ++p) {
        n += snprintf(text + n, sizeof(text) - n, "; %s\r\n", kPages[p]);
        for (int i = 0; i < kGunCount; ++i)
            if (kGuns[i].page == p) n += snprintf(text + n, sizeof(text) - n, "0x%08X = %d ; %s\r\n", kGuns[i].hash, g_guns[i].percent, kGuns[i].name);
    }
    const std::wstring fresh = g_ini + L".new";  // written beside it, then put in its place: never half a file
    const HANDLE h = CreateFileW(fresh.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    DWORD done = 0;
    bool ok = h != INVALID_HANDLE_VALUE;
    if (ok) {
        ok = WriteFile(h, text, static_cast<DWORD>(n), &done, nullptr) && done == static_cast<DWORD>(n);
        CloseHandle(h);
        ok = ok && MoveFileExW(fresh.c_str(), g_ini.c_str(), MOVEFILE_REPLACE_EXISTING);
    }
    if (!ok) logf("the settings could not be saved (error %lu)", GetLastError());
    ReleaseSRWLockExclusive(&lock);
}
static void touched() { g_lastChange = GetTickCount64(); }

static int gunIndex(uint32_t hash) {
    for (int i = 0; hash && i < kGunCount; ++i)
        if (kGuns[i].hash == hash || kGuns[i].story == hash) return i;
    return -1;
}
static int percentOf(int gun) { return cfg.enabled ? clamp(g_guns[gun].percent * cfg.all / 100, 10, 500) : 100; }

// ---------------------------------------------------------------------------
// The script
// ---------------------------------------------------------------------------
constexpr double kGapMs = 120;  // a gap in the reloading flag shorter than this isn't the end

struct Reload {
    bool on = false;
    double wall = 0, gone = 0;            // ms: since it began; how long the flag has been down
    int clipFirst = -1, clipLast = -1;    // rounds in the magazine
    double inAt = -1;                     // when the first rounds went in
    times::Machine machine;
    int step = -1, steps = 0;             // the step that runs now, and how many there were
    double done = 0, stepFrom = 0;        // how far it is, 0 to 1; when it began, in ms
    double planned = 0;                   // how long all of them should take, in seconds
    int fumbledStep = -1;
    bool back = false;                    // the movement runs backwards now
    bool hands = true;                    // the hands follow (another mod may hold their pace)
    double lowest = 0;                    // how far back the hand may go
    Entity wrist;                         // whose wrist is turned
    struct Spot { double done; float at[3]; } way[160];  // where the hand was on its way in
    int spots = 0;
    float edge[3] = {};                   // where the magazine caught
    bool measured = false;
    double cameOut = 0;                   // the furthest the hand was from there, in cm
    fumble::Fumble fumble;
    magazine::Stow stow;
    bool quick = false;                   // two taps: the magazine falls
    int ditch = ditch::kNone;             // and the reload of an empty gun plays, which throws it away
    bool paced = false;                   // the running step was changed for it
    int lost = 0;                         // rounds that fell with the magazine
    char parts[120] = "";
};

static struct State {
    uint32_t weapon = 0;
    int gun = -1;
    times::Result found = times::kNotFound;
    Reload reload;
    bool forced = false;           // "Fumble the Next Reload"
    char last[96] = "reload a gun";
    int timer = 0, looked = 0;
    magazine::Taps taps;
} st;

static uint32_t dice(uint32_t n) {
    static uint64_t x = 0;
    if (!x) {
        LARGE_INTEGER q;
        QueryPerformanceCounter(&q);
        x = static_cast<uint64_t>(q.QuadPart) * 2654435769ull | 1;
    }
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    return static_cast<uint32_t>((x >> 24) % n);
}

// The left wrist, on top of the reload's movement. Only in a fumble: never while she aims.
constexpr int kLeftHand = 0x872E, kRightHand = 0x590E, kRightForearm = 0xD3AB, kRightUpperArm = 0xB3F1;  // SKEL_L_HAND, SKEL_R_...
static void wristBack() {
    Entity& e = st.reload.wrist;
    if (e.valid() && vh::pedBoneRotationClear) vh::pedBoneRotationClear({e.a, e.b}, kLeftHand);
    e = Entity{};
}
// The left hand as the right one sees it, in metres: the right hand holds the gun, so walking and turning don't count.
static bool boneAt(const Entity& ped, int bone, float out[3]) {
    vh::nativeInit(nid::GET_PED_BONE_COORDS);
    push(ped);
    push(static_cast<uint64_t>(bone));
    push(0ull);
    push(0ull);
    memcpy(out, vh::nativeCall(), 12);
    return std::isfinite(out[0]) && std::isfinite(out[1]) && std::isfinite(out[2]) && (out[0] != 0 || out[1] != 0);
}
static bool handAt(float out[3]) {
    const Entity ped = playerPed();
    float hand[3], o[3], elbow[3], shoulder[3], x[3], y[3], z[3], v[3];
    if (!ped.valid() || !boneAt(ped, kLeftHand, hand) || !boneAt(ped, kRightHand, o) || !boneAt(ped, kRightForearm, elbow) || !boneAt(ped, kRightUpperArm, shoulder)) return false;
    for (int i = 0; i < 3; ++i) x[i] = elbow[i] - o[i], y[i] = shoulder[i] - o[i], v[i] = hand[i] - o[i];
    const auto cross = [](const float* a, const float* b, float* c) { for (int i = 0; i < 3; ++i) c[i] = a[(i + 1) % 3] * b[(i + 2) % 3] - a[(i + 2) % 3] * b[(i + 1) % 3]; };
    const auto unit = [](float* a) {
        const float n = std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
        for (int i = 0; i < 3; ++i) a[i] /= n > 1e-6f ? n : 1;
        return n;
    };
    cross(x, y, z);
    if (unit(x) < 0.05f || unit(z) < 0.004f) return false;  // a straight arm has no plane
    cross(z, x, y);
    out[0] = v[0] * x[0] + v[1] * x[1] + v[2] * x[2];
    out[1] = v[0] * y[0] + v[1] * y[1] + v[2] * y[2];
    out[2] = v[0] * z[0] + v[1] * z[1] + v[2] * z[2];
    return out[0] * out[0] + out[1] * out[1] + out[2] * out[2] < 4;
}
static double apart(const float a[3], const float b[3]) {
    const double x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return std::sqrt(x * x + y * y + z * z) * 100;  // cm
}
// How much of the step was done when the hand was this far (cm) from where it is now. Below 0: not known.
static double wayBack(double done, double cm) {
    Reload& r = st.reload;
    constexpr int kMost = sizeof(r.way) / sizeof(r.way[0]);
    r.measured = false;
    if (!handAt(r.edge)) return -1;
    if (r.spots == kMost) memmove(r.way, r.way + 1, sizeof(r.way[0]) * --r.spots);
    Reload::Spot& now = r.way[r.spots++];
    now.done = done;
    memcpy(now.at, r.edge, sizeof(now.at));
    r.measured = true;
    double from = 0, best = 0, bestAt = -1;
    for (int i = r.spots - 2; i >= 0; --i) {
        const double d = apart(r.way[i].at, r.edge);
        if (d >= cm) return r.way[i].done + (r.way[i + 1].done - r.way[i].done) * (d > from ? (d - cm) / (d - from) : 0);
        if (d > best) best = d, bestAt = r.way[i].done;
        from = d;
    }
    return best >= 0.5 ? bestAt : -1;  // it never was that far: as far as it was
}
static void wrist(const fumble::Move& m) {
    if (!vh::pedBoneRotationSet || !vh::pedBoneRotationClear) return;
    if (fabs(m.twist) < 0.05 && fabs(m.bend) < 0.05) return wristBack();
    const Entity ped = playerPed();
    if (ped.valid() && vh::pedBoneRotationSet({ped.a, ped.b}, kLeftHand, static_cast<float>(m.twist), 0.0f, static_cast<float>(m.bend))) st.reload.wrist = ped;
}

// The step that ran has ended (or was left): what a fumble changed goes back.
static void stepEnded() {
    Reload& r = st.reload;
    if (r.step < 0) return;
    wristBack();
    if (r.back) times::backwards(r.machine, r.back = false);
    if (r.fumble.active() && cfg.logReloads && cfg.fumble.motion == fumble::kTriesAgain) {
        if (r.measured) logf("  the hand came out %.1f cm", r.cameOut);
        else logf("  the hand's way couldn't be measured");
    }
    r.spots = 0;
    if (r.fumble.active() || r.stow.active() || r.paced) {
        const float should = times::scaled(times::g_time[r.step].base[0]);
        times::Running now;
        if (times::look(r.machine, &now) && now.step == r.step && now.ours) times::retime(r.machine, now, should);  // it still runs: it goes on from here
        else times::g_copies->copy[r.step].time = should;
        times::handsBack();
        if (r.fumble.active()) r.fumble.stage = fumble::kDone;
        if (r.stow.active()) r.stow.stage = magazine::Stow::kDone;
        r.paced = false;
    }
    const size_t n = strlen(r.parts);
    snprintf(r.parts + n, sizeof(r.parts) - n, "%s%.2f", n ? " + " : "", (r.wall - r.stepFrom) / 1000.0);
    r.step = -1;
}

static void reloadEnded() {
    stepEnded();
    Reload& r = st.reload;
    GunState& g = g_guns[st.gun];
    const int k = r.clipFirst == 0 || r.ditch == ditch::kDone ? 1 : 0, percent = r.quick ? times::g_percent : percentOf(st.gun);
    const bool loaded = r.inAt >= 0, fumbled = r.fumble.happened();
    const double secs = r.wall / 1000.0;
    snprintf(st.last, sizeof(st.last), "%.2f s%s%s%s", secs, r.quick ? ", quick" : "", fumbled ? ", fumbled" : "", loaded ? "" : ", not finished");
    if (cfg.logReloads) {
        logf("reload %s, %s magazine: %.2f s at %d %%, %.2f s planned%s (steps %s), rounds %d -> %d at %.2f s", kGuns[st.gun].name, r.clipFirst == 0 ? "empty" : r.ditch == ditch::kDone ? "part-full (thrown away)" : "part-full", secs,
             percent, r.planned, fumbled ? " with a fumble" : "", r.steps ? r.parts : "not seen", r.clipFirst, r.clipLast, r.inAt / 1000.0);
        if (r.fumble.waiting()) logf("  a fumble was due, but the step was over before it could begin");
        if (loaded && !fumbled && g.wall[k] > 0 && g.wallPercent[k] != percent) logf("  %.2f s at %d %% before", g.wall[k], g.wallPercent[k]);
    }
    if (loaded && !fumbled && !r.quick) g.wall[k] = secs, g.wallPercent[k] = percent;
    ditch::forget();
    r = Reload{};
}

// The first rounds are in the gun: the ones left in the old magazine fall with it. Returns what is in the gun then, -1: as before.
static int dropRounds(int clip, int left) {
    Reload& r = st.reload;
    const int mode = magazineMode();
    if (left <= 0 || !magazine::has(kGuns[st.gun]) || !(mode == magazine::kAlwaysLost || (mode == magazine::kByTaps && r.quick))) return -1;
    magazine::Load now;
    const magazine::Drop d = magazine::drop(r.machine.object, st.weapon, clip, left, &now);
    if (d != magazine::kDropped) {
        logf("  %d rounds should fall with the magazine, but %s", left, d == magazine::kCantDrop ? "the game's functions for it aren't the known ones" : "the gun doesn't look as expected");
        return -1;
    }
    r.lost = left;
    if (cfg.logReloads) logf("  %d rounds fell with the magazine: %d in the gun, %d in all", left, now.rounds, now.total);
    return now.rounds;
}

// Once for each reload with two taps, or for every one with Always Drop It, as soon as its first step runs.
static void throwAway(const times::Running& now) {
    Reload& r = st.reload;
    if (r.ditch == ditch::kAsked && ditch::g_state.load(std::memory_order_acquire) == ditch::kRefused) {
        r.ditch = ditch::kRefused;
        const char* const why = ditch::g_why.load(std::memory_order_relaxed);
        logf("  the magazine is put away, not thrown: %s", why ? why : "?");
    }
    if (!(r.quick || magazineMode() == magazine::kAlwaysLost) || r.ditch != ditch::kNone || r.step < 0 || r.clipFirst <= 0) return;
    r.ditch = now.done <= ditch::kLatest && ditch::ask(r.machine.at) ? ditch::kAsked : ditch::kRefused;
    if (r.ditch == ditch::kRefused && ditch::g_hook > 0 && cfg.logReloads) logf("  too late to throw the magazine away: %.0f %% of the step was done", now.done * 100);
}

// Two taps: the rest of the reload is faster. One tap: the magazine is put away first. True: this frame's pace is set.
static bool keepOrDrop(const times::Running& now, double secs) {
    Reload& r = st.reload;
    if (magazineMode() == magazine::kAsInGame || !magazine::has(kGuns[st.gun]) || r.fumble.happened() || r.inAt >= 0) return false;
    throwAway(now);
    if (magazineMode() != magazine::kByTaps) return false;
    const bool into = r.step >= 0 && times::g_time[r.step].way == times::kInto;
    if (!r.quick && st.timer - st.taps.twice >= 0 && st.timer - st.taps.twice < r.wall + cfg.magazine.windowMs && (r.step < 0 || into)) {
        r.quick = true;
        const double was = r.step >= 0 ? times::scaled(times::g_time[r.step].base[0]) : 0;
        times::hurry(r.machine, now, clamp(percentOf(st.gun) * cfg.magazine.quick / 100, 10, 500));
        if (r.stow.active()) wristBack();
        r.stow.stage = magazine::Stow::kDone;
        if (r.step >= 0) {
            r.planned += (times::scaled(times::g_time[r.step].base[0]) - was) * (1 - now.done);
            r.paced = true;
            r.hands = times::handsLook();
        }
        if (cfg.logReloads) logf("  two taps: the magazine falls, and the reload goes on at %d %% (%.0f %% of its first step was done)", times::g_percent, now.done * 100);
        throwAway(now);
        return true;
    }
    if (r.quick || !into || !now.ours || now.done >= 1) return false;
    if (r.stow.stage == magazine::Stow::kNone) r.stow.stage = r.clipFirst > 0 && cfg.magazine.stowMs > 0 ? magazine::Stow::kPlanned : magazine::Stow::kDone;
    if (r.stow.stage == magazine::Stow::kDone) return false;
    float hand[3];
    const float zero[3] = {};
    const double away = handAt(hand) ? apart(hand, zero) : -1, should = times::scaled(times::g_time[r.step].base[0]);
    const bool was = r.stow.active();
    const fumble::Move move = magazine::step(r.stow, cfg.magazine.stowMs, now.done, should, secs, away, 0.7);
    if (!was && cfg.logReloads) {
        if (r.stow.active()) logf("  one tap: the magazine is put away at %.0f %% of the step, the hand was %.0f cm out (%.0f at the gun)", now.done * 100, r.stow.high, r.stow.low);
        else if (r.stow.stage == magazine::Stow::kDone) logf("  one tap: the hand never went to the belt, so nothing was put away (%.0f to %.0f cm)", r.stow.low, r.stow.high);
    }
    if (move.time <= 0) return false;
    if (!was) r.planned += cfg.magazine.stowMs / 1000.0;
    r.paced = true;
    times::retime(r.machine, now, move.time);
    wrist(move);
    r.hands = times::handsLook();
    return true;
}

// One frame of a reload. ms: since the last one.
static void reloadGoesOn(double ms, int clip) {
    Reload& r = st.reload;
    r.wall += ms;
    if (clip >= 0 && r.clipLast >= 0 && clip > r.clipLast && r.inAt < 0) {
        r.inAt = r.wall;
        if (const int now = dropRounds(clip, r.clipLast); now >= 0) clip = now;
    }
    if (clip >= 0) r.clipLast = clip;
    if (!r.machine) r.machine = times::machine();
    times::Running now;
    if (!times::look(r.machine, &now)) r.machine = times::Machine{};
    if (r.back && now.step == r.step) now.done = 2 * r.done - now.done;  // the game's clock only runs forwards
    const double fell = r.fumble.stage == fumble::kTrying ? 0.4 : 0.02;
    if (now.step != r.step || now.done < r.done - fell) {  // a gun loaded round by round runs the same step again and again
        stepEnded();
        if (now.step >= 0) {
            const double began = r.wall - now.done * now.time * 1000.0;
            r.step = now.step;
            r.stepFrom = began > 0 ? began : 0;
            if (r.ditch == ditch::kAsked && ditch::g_state.load(std::memory_order_acquire) == ditch::kDone) {  // it took the first step's place
                r.ditch = ditch::kDone;
                r.planned = r.stepFrom / 1000.0;
                r.fumbledStep = -1;
                if (cfg.logReloads) logf("  the magazine is thrown away: the reload of an empty gun plays from its beginning");
            }
            r.planned += now.time + (now.ours ? times::g_copies->copy[now.step].second : times::g_time[now.step].base[1]);
            ++r.steps;
            if (r.fumbledStep < 0 && times::g_time[now.step].way != times::kOut) r.fumbledStep = r.steps;
        }
    }
    r.done = now.done;
    if (keepOrDrop(now, ms / 1000.0)) return;
    if (r.step < 0 || r.steps != r.fumbledStep || !now.ours || now.done >= 1) return;
    const double own = times::g_time[r.step].base[0], should = times::scaled(times::g_time[r.step].base[0]);
    const bool before = r.fumble.happened();
    if (!before) r.lowest = times::g_canPull ? times::clipBegins(r.machine, now.done) : now.done;
    double outAt = -1;
    float hand[3];
    if (r.fumble.waiting() && cfg.fumble.motion == fumble::kTriesAgain) outAt = wayBack(now.done, cfg.fumble.pullCm);
    else if (r.fumble.active() && r.measured && handAt(hand)) r.cameOut = (std::max)(r.cameOut, apart(hand, r.edge));
    fumble::Move move = fumble::step(r.fumble, cfg.fumble, now.done, should, own, ms / 1000.0, r.lowest, outAt);
    if (move.time <= 0) return;
    if (move.back && !(times::g_canPull && r.hands)) {  // it can't be pulled out: it waits at the edge
        move.back = false;
        move.time = (should + r.fumble.cost) * fumble::kStill;
    }
    r.back = move.back;
    times::backwards(r.machine, r.back);
    times::retime(r.machine, now, move.time);
    wrist(move);
    r.hands = times::handsLook();
    if (!before) {
        r.planned += r.fumble.cost;
        if (cfg.logReloads)
            logf("fumble with %s at %.0f %% of a step of %.2f s, for %.2f s, pulls back over %.0f ms of the movement, %s%s", kGuns[st.gun].name, now.done * 100, should, r.fumble.cost, cfg.fumble.motion == fumble::kTriesAgain ? r.fumble.pull * own * 1000 : 0.0,
                 fumble::kNames[r.fumble.kind],
                 r.hands ? "" : " (the hands can't be stopped now)");
    }
}

static void setSpeed(bool drawn) {
    // Once a second, and more often until the gun itself is found: loading a save may move everything.
    const int since = st.timer - st.looked;
    const bool fresh = drawn || since < 0 || since >= (times::g_table && !times::g_copies->gun ? 100 : 1000);
    if (fresh) st.looked = st.timer;
    const times::Result was = st.found;
    const int percent = percentOf(st.gun);
    st.found = times::put(kGuns[st.gun], st.weapon, percent, fresh);
    if (st.found == times::kWritten && drawn) logf("%s: %d times of its reload at %d %%", kGuns[st.gun].name, times::g_count, percent);
    else if (st.found != was && st.found > times::kWritten)
        logf("%s: the times of its reload %s", kGuns[st.gun].name, st.found == times::kFailed ? "can't be changed: ViceHook doesn't let the mod answer the game" : "were not found");
}

#include "combat.inc"

static void frame() {
    const int now = gameTimer();
    double ms = now - st.timer;
    st.timer = now;
    if (ms < 0 || ms > 1000) ms = 0;  // a save was loaded, or the first frame
    const Entity ped = playerPed();
    npc::g_me.store(ped.valid() ? times::playerNumber() : 0, std::memory_order_relaxed);
    if (npc::set(g_npcOff ? 100 : cfg.npcSpeed, g_npcOff ? 0 : cfg.npcChance, cfg.fumble.costMs) && times::stand()) npc::report(now, cfg.logReloads);
    manual::set(!cfg.autoReload);
    if (magazineMode() != magazine::kAsInGame) ditch::stand();
    const uint32_t weapon = ped.valid() ? heldWeapon(ped) : 0;
    const bool drawn = weapon != st.weapon;
    if (drawn) {
        if (st.reload.on) reloadEnded();
        st.weapon = weapon;
        st.gun = gunIndex(weapon);
        if (st.gun < 0) times::allBack();
    }
    if (st.gun < 0) return;
    if (magazineMode() == magazine::kByTaps && pressed(kReloadButton)) st.taps.press(now, cfg.magazine.windowMs);
    if (cfg.click > 0 && !g_gunOff && !st.reload.on && pressed(kTrigger) && !reloading(ped) && roundsIn(ped) == 0) click::play(cfg.click);
    if (magazineMode() == magazine::kAsInGame && !cfg.enabled && !cfg.fumble.fumbles && !st.forced && !st.reload.on) {
        times::allBack();
        return;
    }
    Reload& r = st.reload;
    const bool busy = reloading(ped);
    if (!cfg.fumble.fumbles || !cfg.fumble.stress) combat::off();
    else if (!r.on) combat::look(ped, now, busy, cfg.logReloads);
    if (!r.on) {
        setSpeed(drawn);  // never in the middle of a reload: the hands wouldn't follow
        if (!busy) return;
        r.on = true;
        r.clipFirst = r.clipLast = roundsIn(ped);
        if (manual::g_on.load(std::memory_order_relaxed) && cfg.logReloads) logf("automatic reload is off: %s", manual::pressedJustNow() ? "you asked for this one" : "the game began this one by itself");
        fumble::plan(r.fumble, cfg.fumble, combat::g_now, static_cast<int>(dice(100)), static_cast<int>(dice(100)), static_cast<int>(dice(100)), st.forced);
        st.forced = false;
        reloadGoesOn(0, r.clipFirst);
    } else if (busy) {
        ms += r.gone;
        r.gone = 0;
        reloadGoesOn(ms, roundsIn(ped));
    } else if ((r.gone += ms) >= kGapMs) {
        reloadEnded();
    } else {
        stepEnded();
    }
}

static void onUnload() {  // a plugin reload: a fumble goes on at once, and every step after this one has the game's own time
    stepEnded();
    times::allBack();
    ditch::forget();
    npc::off();
    manual::g_on.store(false, std::memory_order_relaxed);
    click::stop();
}

static void scriptMain() {
    loadConfig();
    for (uint64_t id : {nid::PLAYER_PED_ID, nid::GET_CURRENT_PED_WEAPON, nid::GET_CURRENT_PED_WEAPON_GUID, nid::GET_AMMO_IN_CLIP_BY_INVENTORY_UID,
                        nid::IS_PED_RELOADING, nid::GET_GAME_TIMER})
        if (!vh::nativeExists(id)) {
            logf("native 0x%016llX not found in this game: ImmersiveReload stops", static_cast<unsigned long long>(id));
            cfg.enabled = cfg.fumble.fumbles = false;
            for (;;) vh::scriptWait(1000);
        }
    if (!times::known()) {
        logf("this game version isn't known: ImmersiveReload changes nothing");
        for (;;) vh::scriptWait(1000);
    }
    logf("v" IMMERSIVERELOAD_VERSION " ready: speeds %s, fumbles %s (%d %%, in combat %d %%)", cfg.enabled ? "on" : "off", cfg.fumble.fumbles ? "on" : "off", cfg.fumble.chance, fumble::chanceNow(cfg.fumble, true));
    for (;;) {
        if (g_lastChange && GetTickCount64() - g_lastChange > 1000) saveConfig();
        frame();
        vh::scriptWait(0);
    }
}

// ---------------------------------------------------------------------------
// Kerosene: Addons > Immersive Reload
// ---------------------------------------------------------------------------
static KeroItem g_onItem = 0, g_fumbleItem = 0, g_autoItem = 0;

static void changed() { touched(); }
static void KEROSENE_CALL onEnabled(void*, int32_t v) { cfg.enabled = v != 0; changed(); }
static void KEROSENE_CALL onFumbles(void*, int32_t v) { cfg.fumble.fumbles = v != 0; changed(); }
static void KEROSENE_CALL onStress(void*, int32_t v) { cfg.fumble.stress = v != 0; changed(); }
static void KEROSENE_CALL onAuto(void*, int32_t v) { cfg.autoReload = v != 0; changed(); }
static void KEROSENE_CALL onLog(void*, int32_t v) { cfg.logReloads = v != 0; changed(); }
static void KEROSENE_CALL onNumber(void* user, int32_t v) { *static_cast<int*>(user) = v; changed(); }
static void KEROSENE_CALL onNpc(void* user, int32_t v) { g_npcOff = false; onNumber(user, v); }
static void KEROSENE_CALL onGunPart(void* user, int32_t v) { g_gunOff = false; onNumber(user, v); }
static void KEROSENE_CALL onVaried(void*, int32_t v) { cfg.fumble.varied = v != 0; changed(); }
static void KEROSENE_CALL onClick(void* user, int32_t v) {  // so you hear how loud it is
    onGunPart(user, v);
    if (v > 0) click::play(v);
}
static void KEROSENE_CALL onGun(void* user, int32_t v) {
    GunState* g = static_cast<GunState*>(user);
    g->percent = v;
    touched();
}
static void KEROSENE_CALL onNext(void*) {
    st.forced = true;
    if (g_api) g_api->notify(g_api->context, "Immersive Reload: your next reload will go wrong.");
}

static void KEROSENE_CALL infoGun(void*, char* out, uint32_t cap) { snprintf(out, cap, "%s", st.gun >= 0 ? kGuns[st.gun].name : "no gun with a reload"); }
static void KEROSENE_CALL infoSpeed(void*, char* out, uint32_t cap) {
    if (times::g_known < 0) snprintf(out, cap, "this game version isn't known");
    else if (st.gun < 0) snprintf(out, cap, "-");
    else if (!cfg.enabled) snprintf(out, cap, "the game's own");
    else if (st.found == times::kFailed) snprintf(out, cap, "can't be changed");
    else if (st.found == times::kNotFound) snprintf(out, cap, "not found for this gun");
    else snprintf(out, cap, "%d%%", percentOf(st.gun));
}
static void KEROSENE_CALL infoMagazine(void*, char* out, uint32_t cap) {
    if (st.gun < 0) snprintf(out, cap, "-");
    else if (!magazine::has(kGuns[st.gun])) snprintf(out, cap, "no magazine to drop");
    else snprintf(out, cap, "%s", magazineMode() == magazine::kAsInGame ? "always kept" : magazineMode() == magazine::kAlwaysLost ? "always dropped" : "one tap keeps, two drop");
}
static void KEROSENE_CALL infoChance(void*, char* out, uint32_t cap) {
    if (!cfg.fumble.fumbles) snprintf(out, cap, "fumbles are off");
    else snprintf(out, cap, "%d%%%s", fumble::chanceNow(cfg.fumble, combat::g_now), combat::g_now ? " (in combat)" : "");
}
static void KEROSENE_CALL infoLast(void*, char* out, uint32_t cap) { snprintf(out, cap, "%s", st.last); }
static void KEROSENE_CALL onEffectsOff(void*, const KeroEventV1*) {  // for this session only
    cfg.enabled = cfg.fumble.fumbles = false;
    cfg.autoReload = true;
    g_npcOff = g_gunOff = true;
    if (g_api && g_autoItem) g_api->item_set_toggle(g_api->context, g_autoItem, 1);
    if (g_api && g_onItem) g_api->item_set_toggle(g_api->context, g_onItem, 0);
    if (g_api && g_fumbleItem) g_api->item_set_toggle(g_api->context, g_fumbleItem, 0);
}
static void KEROSENE_CALL onMenuClosed(void*, const KeroEventV1*) { if (g_lastChange) saveConfig(); }

static void buildMenu(const KeroseneApiV1* api) {
    void* c = api->context;
    const KeroMenu main = api->menu_create(c, "Immersive Reload");
    if (!main) return;
    g_onItem = api->add_toggle(c, main, "Change Reload Speeds", "The guns in your hand reload at the speeds set here. Off: the game's own.", cfg.enabled ? 1 : 0, onEnabled, nullptr);
    api->add_int(c, main, "All Guns", "The speed of every reload, on top of each gun's own number. 100% is the game's.", cfg.all, kMin, kMax, 5, "%d%%", onNumber, &cfg.all);
    g_autoItem = api->add_toggle(c, main, "Automatic Reload", "On: an empty gun reloads by itself, as in the game. Off: it waits until you press reload.", cfg.autoReload ? 1 : 0, onAuto, nullptr);
    api->add_header(c, main, "Guns");
    for (int p = 0; p < kPageCount; ++p) {
        const KeroMenu page = api->menu_create(c, kPages[p]);
        if (!page) continue;
        char d[96];
        snprintf(d, sizeof(d), "Reload speeds of the %s.", kPages[p]);
        api->add_link(c, main, kPages[p], d, page);
        for (int i = 0; i < kGunCount; ++i)
            if (kGuns[i].page == p)
                api->add_int(c, page, kGuns[i].name, "How fast it reloads: 100% is as in the game, 80% is slower, 125% is faster.", g_guns[i].percent, kMin, kMax, 5, "%d%%",
                             onGun, &g_guns[i]);
    }
    api->add_header(c, main, "More");
    if (const KeroMenu page = api->menu_create(c, "Magazine and Trigger")) {
        api->add_link(c, main, "Magazine and Trigger", "What happens to the old magazine, and the click of an empty gun.", page);
        static const char* const kModes[] = {"As in the Game", "Always Drop It", "Tap Keeps, Two Drop"};
        api->add_list(c, page, "Old Magazine", "As in the Game: no round is ever lost. Always Drop It: it is thrown away with the rounds left in it. Tap Keeps, Two Drop: one tap of the "
                      "reload button puts it away, two taps throw it away with its rounds for a faster reload.", kModes, 3, cfg.magazine.mode, onGunPart, &cfg.magazine.mode);
        api->add_int(c, page, "Putting It Away Takes", "One tap, with rounds left in the magazine: how much longer the reload takes. 0 is no longer.", cfg.magazine.stowMs, 0, 1500, 100, "%d ms",
                     onGunPart, &cfg.magazine.stowMs);
        api->add_int(c, page, "Speed After Two Taps", "How fast the reload goes on when you drop the magazine. 100% is no faster.", cfg.magazine.quick, 100, 200, 5, "%d%%", onGunPart,
                     &cfg.magazine.quick);
        api->add_int(c, page, "Two Taps Within", "How close together two taps have to be.", cfg.magazine.windowMs, 150, 800, 50, "%d ms", onGunPart, &cfg.magazine.windowMs);
        api->add_info(c, page, "Gun in Hand", "What a reload of this gun does with its magazine. Guns loaded round by round have none.", infoMagazine, nullptr);
        api->add_int(c, page, "Empty Gun Click", "How loud an empty gun clicks when you pull the trigger. 0% is off.", cfg.click, 0, 100, 10, "%d%%", onClick, &cfg.click);
    }
    if (const KeroMenu page = api->menu_create(c, "Fumbled Reloads")) {
        api->add_link(c, main, "Fumbled Reloads", "Reloads that go wrong: how often, in a fight, and what they look like.", page);
        g_fumbleItem = api->add_toggle(c, page, "Fumbled Reloads", "Now and then the magazine misses, and goes in after a moment. The reload always finishes.", cfg.fumble.fumbles ? 1 : 0, onFumbles, nullptr);
        api->add_int(c, page, "Chance", "How many reloads in a hundred go wrong.", cfg.fumble.chance, 0, 100, 5, "%d%%", onNumber, &cfg.fumble.chance);
        api->add_toggle(c, page, "Combat Stress", "While somebody is fighting you, and for 5 seconds after, reloads go wrong as often as set below.", cfg.fumble.stress ? 1 : 0, onStress, nullptr);
        api->add_int(c, page, "Chance in Combat", "How many reloads in a hundred go wrong in a fight, with Combat Stress on.", cfg.fumble.stressChance, 0, 100, 5, "%d%%", onNumber, &cfg.fumble.stressChance);
        api->add_info(c, page, "Chance Now", "The chance your next reload has.", infoChance, nullptr);
        api->add_int(c, page, "Time Lost", "About how long it costs you. It varies, more so with Varied Fumbles.", cfg.fumble.costMs, 200, 3000, 100, "%d ms", onNumber, &cfg.fumble.costMs);
        api->add_action(c, page, "Fumble the Next Reload", "To try it: your next reload goes wrong for sure.", onNext, nullptr);
        api->add_header(c, page, "What It Looks Like");
        api->add_toggle(c, page, "Varied Fumbles", "On: a quick bump, one failed try, a longer struggle, or two failed tries. Off: always one failed try.", cfg.fumble.varied ? 1 : 0, onVaried, nullptr);
        static const char* const kMotion[] = {"Tries Again", "Stops Short"};
        api->add_list(c, page, "Fumble Motion", "Tries Again: the magazine catches on the edge, the hand pulls back a little and tries again. "
                      "Stops Short: the hand only waits.", kMotion, 2, cfg.fumble.motion, onNumber, &cfg.fumble.motion);
        api->add_int(c, page, "Pull Back", "How far the hand comes out again before the second try.", cfg.fumble.pullCm, 1, 10, 1, "%d cm", onNumber, &cfg.fumble.pullCm);
        api->add_int(c, page, "Fumble Starts Early", "How long before the magazine is in the hand stops. Raise it if the magazine is already in.", cfg.fumble.earlyMs, 0, 1000,
                     50, "%d ms", onNumber, &cfg.fumble.earlyMs);
    }
    if (const KeroMenu page = api->menu_create(c, "NPCs")) {
        api->add_link(c, main, "NPCs", "How everybody else reloads.", page);
        api->add_int(c, page, "NPC Reload Speed", "How fast everybody else reloads, friends too. 100% is the game's.", cfg.npcSpeed, kMin, kMax, 5, "%d%%", onNpc, &cfg.npcSpeed);
        api->add_int(c, page, "NPC Fumble Chance", "How many of their reloads in a hundred take longer, by about the Time Lost of your own fumbles. 0% is off.", cfg.npcChance, 0, 100, 5,
                     "%d%%", onNpc, &cfg.npcChance);
    }
    api->add_header(c, main, "Gun in Hand");
    api->add_info(c, main, "Gun", "The gun you hold now.", infoGun, nullptr);
    api->add_info(c, main, "Speed", "The reload speed set for it now.", infoSpeed, nullptr);
    api->add_info(c, main, "Last Reload", "How long your last reload took.", infoLast, nullptr);
    api->add_toggle(c, main, "Log Reloads", "Writes every reload and how long it took to ViceHook.log.", cfg.logReloads ? 1 : 0, onLog, nullptr);
    if (KEROSENE_API_HAS(api, subscribe)) {
        api->subscribe(c, KEROSENE_EVENT_EFFECTS_OFF, onEffectsOff, nullptr);
        api->subscribe(c, KEROSENE_EVENT_MENU_CLOSED, onMenuClosed, nullptr);
    }
}

extern "C" {
KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_info(KeroseneAddonInfoV1* out) {
    out->abi_major = KEROSENE_ADDON_ABI_MAJOR;
    out->abi_minor = 1;  // events need 1.1: Kerosene 0.10.0 and later
    snprintf(out->id, sizeof(out->id), "immersivereload");
    snprintf(out->name, sizeof(out->name), "Immersive Reload");
    snprintf(out->version, sizeof(out->version), IMMERSIVERELOAD_VERSION);
    return KEROSENE_OK;
}
KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_init(const KeroseneApiV1* api) {
    if (api->abi_major != KEROSENE_ADDON_ABI_MAJOR) return KEROSENE_UNSUPPORTED_ABI;
    loadConfig();
    g_api = api;
    buildMenu(api);
    return KEROSENE_OK;
}
KEROSENE_EXPORT void KEROSENE_CALL kerosene_addon_shutdown(void) {
    if (g_lastChange) saveConfig();
    g_api = nullptr;
    g_onItem = g_fumbleItem = g_autoItem = 0;
}
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID ending) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = module;
        DisableThreadLibraryCalls(module);
        if (!vh::resolve()) return TRUE;  // not loaded by ViceHook: stay idle
        vh::scriptRegister(module, scriptMain);
        if (vh::unloadHandlerRegister) vh::unloadHandlerRegister(module, onUnload);
    } else if (reason == DLL_PROCESS_DETACH) {
        if (vh::scriptUnregister) vh::scriptUnregister(module);
        if (!ending && vh::scriptRegister) onUnload();
    }
    return TRUE;
}
