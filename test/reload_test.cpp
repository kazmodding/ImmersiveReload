// Plays whole reloads against fake_game.cpp (built as ViceHook.dll). reload_test <folder with ViceHook.dll, ImmersiveReload.asi and ImmersiveReload.ini>
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include "../include/kerosene_addon.h"
struct Record { uint32_t hash; float time, second; uint32_t pad; uint64_t when; };
static int bad;
static void check(bool ok, const char* what, const std::string& got = "") { printf("%s %s%s%s\n", ok ? "ok  " : "BAD ", what, got.empty() ? "" : ": ", got.c_str()); bad += !ok; }
static HMODULE vh, mod;
static std::wstring g_dir;
template <class T> static T& var(const char* n) { return *(T*)GetProcAddress(vh, n); }
template <class T> static T fn(const char* n) { return (T)GetProcAddress(vh, n); }
static float table(int gun, uint32_t step, int variant = 0) { return fn<Record* (*)(int, uint32_t, int)>("record")(gun, step, variant)->time; }  // what the game's own data says: never changed
static double time_(int gun, uint32_t step, int variant = 0, int stranger = 0) { return fn<double (*)(int, uint32_t, int, int)>("given")(gun, step, variant, stranger); }  // what a gun gets when it asks
static bool about(double a, double b, double by) { return std::fabs(a - b) <= by; }
static std::string num(double v) { char b[32]; snprintf(b, sizeof b, "%.3g", v); return b; }
// ---- Kerosene
struct Row { KeroIntFn num = nullptr; KeroToggleFn flip = nullptr; KeroActionFn act = nullptr; KeroTextFn text = nullptr; void* user = nullptr; int value = 0, lo = 0, hi = 0; };
static std::map<std::string, Row> g_rows; static uint32_t g_next = 1; static KeroEventFn g_off, g_closed; static std::map<uint32_t, std::string> g_names;
static KeroMenu KEROSENE_CALL mk(void*, const char*) { return g_next++; }
static KeroItem add(const char* l, Row r) { check(!g_rows.count(l), "a row of its own", l); g_rows[l] = r; g_names[g_next] = l; return g_next++; }
static KeroItem KEROSENE_CALL tog(void*, KeroMenu, const char* l, const char*, int32_t v, KeroToggleFn f, void* u) { Row r; r.flip = f; r.user = u; r.value = v; return add(l, r); }
static KeroItem KEROSENE_CALL whole(void*, KeroMenu, const char* l, const char*, int32_t v, int32_t lo, int32_t hi, int32_t, const char*, KeroIntFn f, void* u) { Row r; r.num = f; r.user = u; r.value = v; r.lo = lo; r.hi = hi; return add(l, r); }
static KeroItem KEROSENE_CALL list(void*, KeroMenu, const char* l, const char*, const char* const*, uint32_t, int32_t v, KeroIntFn f, void* u) { Row r; r.num = f; r.user = u; r.value = v; return add(l, r); }
static KeroItem KEROSENE_CALL act(void*, KeroMenu, const char* l, const char*, KeroActionFn f, void* u) { Row r; r.act = f; r.user = u; return add(l, r); }
static KeroItem KEROSENE_CALL info(void*, KeroMenu, const char* l, const char*, KeroTextFn f, void* u) { Row r; r.text = f; r.user = u; return add(l, r); }
static KeroItem KEROSENE_CALL link(void*, KeroMenu, const char*, const char*, KeroMenu) { return g_next++; }
static KeroItem KEROSENE_CALL header(void*, KeroMenu, const char*) { return g_next++; }
static int32_t KEROSENE_CALL setTog(void*, KeroItem i, int32_t v) { g_rows[g_names[i]].value = v; return 0; }
static void KEROSENE_CALL notify(void*, const char*) {}
static int32_t KEROSENE_CALL sub(void*, uint32_t e, KeroEventFn f, void*) { (e == KEROSENE_EVENT_EFFECTS_OFF ? g_off : g_closed) = f; return 1; }
static Row& row(const char* l) { if (!g_rows.count(l)) { printf("BAD  no row %s\n", l); ++bad; } return g_rows[l]; }
static void set(const char* l, int v) { Row& r = row(l); if (r.num) r.num(r.user, v); else if (r.flip) r.flip(r.user, v); }
static std::string says(const char* l) { char b[128] = ""; if (row(l).text) row(l).text(row(l).user, b, sizeof b); return b; }
static KeroseneApiV1 api() {
    KeroseneApiV1 a{}; a.size = sizeof a; a.abi_major = KEROSENE_ADDON_ABI_MAJOR; a.abi_minor = 1; a.menu_create = mk; a.add_toggle = tog; a.add_int = whole; a.add_list = list;
    a.add_action = act; a.add_info = info; a.add_link = link; a.add_header = header; a.item_set_toggle = setTog; a.notify = notify; a.subscribe = sub; return a;
}
// ---- playing
static int g_step = 38;  // ms a frame, about 26 fps
static void frames(int ms) { for (int t = 0; t < ms; t += g_step) fn<void (*)(int)>("tick")(g_step); }
static void hold(uint32_t w) { var<uint32_t>("g_weapon") = w; frames(200); }
static double reload(int rounds) {  // seconds it took
    var<int>("g_rounds") = rounds; fn<void (*)()>("startReload")(); int guard = 0;
    while (var<int>("g_reloading") && ++guard < 2000) fn<void (*)(int)>("tick")(g_step);
    const double w = var<double>("g_wall") / 1000; frames(400); return guard < 2000 ? w : 999;
}
static void start() {
    g_rows.clear(); var<char[1 << 16]>("g_log")[0] = 0;
    mod = LoadLibraryW((g_dir + L"ImmersiveReload.asi").c_str()); static KeroseneApiV1 a; a = api();
    if (!mod || ((int32_t(KEROSENE_CALL*)(const KeroseneApiV1*))GetProcAddress(mod, "kerosene_addon_init"))(&a) != 0) { printf("BAD  doesn't start\n"); exit(9); }
    frames(100);
}
static void stop() { fn<void (*)()>("leave")(); ((void(KEROSENE_CALL*)())GetProcAddress(mod, "kerosene_addon_shutdown"))(); FreeLibrary(mod); check(!GetModuleHandleW(L"ImmersiveReload.asi"), "unloads"); }
static std::string log() { return fn<char*>("g_log"); }
static int count(const std::string& s, const char* w) { int n = 0; for (size_t p = s.find(w); p != s.npos; p = s.find(w, p + 1)) ++n; return n; }

enum : uint32_t { duke = 0x298D4E30, vf5 = 0x9B877501, vf5c = 0xEDDA1BF8, gorse = 0x73C0E6BD, in0 = 0x4C2741FC, out0 = 0x062BE6B3, inPart = 0x86DAD29B, outPart = 0x2132DCD0, notReload = 0xCFFF585F };
static bool clean() {  // the table that many guns and other mods look at
    return table(0, in0) == 1.55f && table(0, in0, 1) == 1.55f + 0.1f && table(0, out0) == 0.75f && table(0, inPart) == 1.30f && table(0, outPart) == 0.70f && table(1, in0) == 1.20f && table(1, out0) == 0.60f &&
           table(0, notReload) == 1.30f && about(time_(0, in0, 0, 1), 1.55, 1e-4) && about(time_(0, out0, 0, 1), 0.75, 1e-4) && about(time_(1, in0, 0, 1), 1.20, 1e-4);
}
static bool dukeAt(double f) {  // every step of the Duke's reload is this many times as long, and nothing else is changed
    return about(time_(0, in0), 1.55 * f, 1e-4) && about(time_(0, in0, 1), 1.65 * f, 1e-4) && about(time_(0, in0, 2), 1.75 * f, 1e-4) && about(time_(0, out0), 0.75 * f, 1e-4) &&
           about(time_(0, inPart), 1.30 * f, 1e-4) && about(time_(0, outPart, 1), 0.80 * f, 1e-4) && about(fn<double (*)(int, uint32_t)>("givenPause")(0, outPart), 0.1 * f, 1e-4) &&
           about(time_(0, notReload), 1.30, 1e-4) && about(time_(0, notReload, 1), 1.40, 1e-4) && clean();
}
static bool untouched() { return dukeAt(1) && about(time_(1, in0), 1.20, 1e-4) && about(time_(1, out0), 0.60, 1e-4); }
static bool steady() { return var<int>("g_jumps") == 0 && var<double>("g_apart") < 0.05; }  // the movement never jumps, and the gun, the hands and the clock stay together
static bool together() { return var<double>("g_handsLeft") < 0.04 && var<double>("g_gunLeft") < 0.04; }  // gun and hands reach the end of every step just when it ends
static float pace() { return fn<float& (*)()>("pace")(); }
static void untilHeld() { int n = 0; while (pace() == 1.0f && ++n < 200) frames(1); }

static LONG CALLBACK crashed(EXCEPTION_POINTERS* e) {  // where, as an offset in its file
    HMODULE m = nullptr; char name[MAX_PATH] = "?"; void* at = e->ExceptionRecord->ExceptionAddress;
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)at, &m)) GetModuleFileNameA(m, name, MAX_PATH);
    const char* n = strrchr(name, '\\'); printf("BAD  crashed: %08lX at %s+0x%llX, address 0x%llX\nFAIL\n", e->ExceptionRecord->ExceptionCode, n ? n + 1 : name, (unsigned long long)((char*)at - (char*)m), (unsigned long long)e->ExceptionRecord->ExceptionInformation[1]);
    void* frame[12]; const int k = CaptureStackBackTrace(0, 12, frame, nullptr); for (int i = 0; i < k; ++i) { HMODULE f = nullptr; GetModuleHandleExA(6, (LPCSTR)frame[i], &f); GetModuleFileNameA(f, name, MAX_PATH); n = strrchr(name, '\\'); printf("     %s+0x%llX\n", n ? n + 1 : name, (unsigned long long)((char*)frame[i] - (char*)f)); }
    TerminateProcess(GetCurrentProcess(), 9); return 0;
}
int wmain(int, wchar_t** v) {
    setvbuf(stdout, nullptr, _IONBF, 0); SetUnhandledExceptionFilter((LPTOP_LEVEL_EXCEPTION_FILTER)crashed);
    g_dir = std::wstring(v[1]) + L"\\"; const std::wstring ini = g_dir + L"ImmersiveReload.ini";
    vh = LoadLibraryW((g_dir + L"ViceHook.dll").c_str()); if (!vh) return 9;
    auto save = fn<void (*)(int)>("loadSave"); fn<void* (*)()>("getGameBase")();
    WritePrivateProfileStringW(L"general", L"fumble_chance", L"0", ini.c_str()); WritePrivateProfileStringW(L"general", L"fumble_varied", L"0", ini.c_str());
    for (const wchar_t* key : {L"magazine", L"empty_click", L"npc_fumble_chance"}) WritePrivateProfileStringW(L"general", key, L"0", ini.c_str());  // one thing at a time
    WritePrivateProfileStringW(L"general", L"auto_reload", L"1", ini.c_str());

    puts("-- speeds"); start();
    check(row("Duke 556").lo == 25 && row("Duke 556").value == 100, "a slider for the Duke, at 100");
    hold(duke); check(untouched() && time_(0, in0) == 1.55f, "at 100 % the game's own times exactly");
    const double normal = reload(0); check(about(normal, 2.4, 0.08) && together(), "a clean reload", num(normal));
    set("Duke 556", 50); frames(100); check(dukeAt(2), "50 %: every step twice as long, nothing else"); double t = reload(0); check(about(t, 2 * normal, 0.1) && together() && steady(), "the reload too, gun and hands together", num(t)); check(about(time_(0, in0, 0, 1), 1.55, 1e-4) && clean(), "somebody else with the same gun: the game's speed");
    check(log().find("4.") != std::string::npos && log().find("4.80 s planned (steps 3.") != std::string::npos, "the log has the plan and the steps", log().substr(log().rfind("[ImmersiveReload] reload Duke")).substr(0, 130));
    set("Duke 556", 300); frames(100); t = reload(0); check(about(t, normal / 3, 0.08) && together(), "300 %: a third", num(t)); set("Duke 556", 25); frames(100); t = reload(0); check(about(t, 9.6, 0.1) && together(), "25 %: four times", num(t)); set("Duke 556", 50);
    set("All Guns", 200); frames(100); check(untouched(), "All Guns at 200 % on top of 50 %: the game's times"); check(says("Speed") == "100%", "the menu says so");
    set("Duke 556", 100); set("All Guns", 100); set("Vom Feuer VF5", 150); frames(100);
    hold(vf5); check(about(time_(1, in0), 0.8, 1e-4) && dukeAt(1), "another gun: its own speed, the Duke's is back"); hold(vf5c); check(time_(1, in0) == 1.20f, "VF5C shares the VF5's times and keeps its own speed");
    hold(vf5); check(about(time_(1, in0), 0.8, 1e-4), "and back"); hold(0x9C); check(untouched(), "a weapon without a reload: all as in the game");
    hold(duke); set("Duke 556", 80); frames(100); save(0); frames(1200); check(dukeAt(1.25), "a save is loaded: still set");
    save(1); frames(1200); check(dukeAt(1.25), "the data moved: found again"); save(0); frames(1200); check(dukeAt(1.25), "and back"); frames(3000); check(dukeAt(1.25), "looked up every second: never scaled twice");
    set("Change Reload Speeds", 0); frames(100); check(untouched(), "switched off: the game's times"); set("Change Reload Speeds", 1); frames(100); check(dukeAt(1.25), "on again");
    var<int>("g_rounds") = 0; fn<void (*)()>("startReload")(); frames(300); set("Duke 556", 40); frames(300); check(dukeAt(1.25), "a slider moved during a reload waits"); while (var<int>("g_reloading")) frames(1); frames(400); check(dukeAt(2.5), "until it is over"); set("Duke 556", 80); frames(100);
    fn<void (*)(int)>("oddRecord")(0); frames(1200); check(untouched(), "a record that looks different: left alone"); check(says("Speed") == "not found for this gun", "and the menu says so");
    var<int>("g_lookups") = 0; frames(3000); check(var<int>("g_lookups") <= 4, "and isn't looked for on every frame", num(var<int>("g_lookups"))); save(0); frames(1200); check(dukeAt(1.25), "there again: set again");
    LARGE_INTEGER q0, q1, qf; QueryPerformanceFrequency(&qf); QueryPerformanceCounter(&q0); for (int i = 0; i < 2000; ++i) fn<void (*)(int)>("tick")(38); QueryPerformanceCounter(&q1); double us = (q1.QuadPart - q0.QuadPart) * 1e6 / qf.QuadPart / 2000; check(us < 100, "a frame costs next to nothing", num(us) + " us");
    stop(); check(untouched(), "unloaded: the game's times are back"); check(about(reload(0), normal, 0.08), "and a reload is the game's own");
    check(GetPrivateProfileIntW(L"guns", L"0x298D4E30", 0, ini.c_str()) == 80 && GetPrivateProfileIntW(L"guns", L"0x9B877501", 0, ini.c_str()) == 150 && GetPrivateProfileIntW(L"guns", L"0xF591E1D5", 0, ini.c_str()) == 100, "all sliders are saved");
    check(GetPrivateProfileIntW(L"general", L"fumble_time", 0, ini.c_str()) == 700 && GetFileAttributesW((ini + L".new").c_str()) == INVALID_FILE_ATTRIBUTES, "the rest too, and nothing is left beside the file");

    puts("-- saving"); start(); check(row("Duke 556").value == 80 && row("Vom Feuer VF5").value == 150 && row("Chance").value == 0, "read back"); hold(duke);
    double worst = 0; for (int i = 0; i < 5; ++i) { set("Duke 556", 60 + i); for (int k = 0; k < 40; ++k) { QueryPerformanceCounter(&q0); fn<void (*)(int)>("tick")(38); QueryPerformanceCounter(&q1); const double ms = (q1.QuadPart - q0.QuadPart) * 1e3 / qf.QuadPart; worst = ms > worst ? ms : worst; Sleep(30); } } printf("     the longest frame with a save in it: %.2f ms\n", worst);
    check(GetPrivateProfileIntW(L"guns", L"0x298D4E30", 0, ini.c_str()) == 64, "a second after the change it is saved");

    puts("-- fumbles"); set("Duke 556", 100); set("Time Lost", 700); frames(100);
    int n = 0; for (int i = 0; i < 20; ++i) n += reload(0) > normal + 0.15; check(n == 0, "chance 0: none in 20");
    set("Chance", 100); frames(100); double lo = 99, hi = 0, worstEnd = 0, slow = 9, apart = 0; bool right = true, still = true;
    for (int i = 0; i < 20; ++i) { t = reload(0) - normal; lo = t < lo ? t : lo; hi = t > hi ? t : hi; if (t > 0.3) ++n; worstEnd = (std::max)(worstEnd, (std::max)(var<double>("g_handsLeft"), var<double>("g_gunLeft"))); slow = (std::min)(slow, var<double>("g_slowest")); right = right && untouched() && pace() == 1.0f; still = still && steady(); apart = (std::max)(apart, var<double>("g_apart")); }
    check(n == 20, "chance 100: 20 of 20"); check(lo > 0.4 && hi < 1.0 && hi - lo > 0.15, "each costs 0.5 to 0.9 s, and not always the same", num(lo) + " to " + num(hi)); check(slow < 0, "the hand goes back", num(slow)); check(var<double>("g_pulled") > 0.015 && var<double>("g_pulled") < 0.05, "by about 4 cm", num(var<double>("g_pulled"))); check(var<double>("g_wristMost") > 2 && var<double>("g_wristMost") <= 6.01 && !var<int>("g_wristSet"), "the wrist turns softly, and is let go", num(var<double>("g_wristMost"))); check(worstEnd < 0.04, "gun and hands end with the step", num(worstEnd));
    check(right, "after each one the times and the pace are as before"); check(still, "the hand stays where it stopped: no jump to another part of the movement", num(apart)); check(var<int>("g_rounds") == 30, "and the gun is loaded"); check(says("Last Reload").find("fumbled") != std::string::npos, "the menu says so", says("Last Reload"));
    check(log().find("with a fumble (steps") != std::string::npos, "the log too", log().substr(log().rfind("[ImmersiveReload] fumble")).substr(0, 260));
    set("Fumble Motion", 1); frames(100); lo = 99; hi = 0; for (int i = 0; i < 20; ++i) { t = reload(0) - normal; lo = t < lo ? t : lo; hi = t > hi ? t : hi; check(together() && steady() && untouched() && pace() == 1.0f && var<double>("g_pulled") < 0.001 && var<double>("g_wristMost") == 0, "Stops Short", num(t)); } check(lo > 0.4 && hi < 1.05, "Stops Short: costs the same", num(lo) + " to " + num(hi));
    for (int m = 0; m < 2; ++m) for (int cost : {200, 700, 3000}) for (int p : {25, 100, 300}) { set("Fumble Motion", m); set("Time Lost", cost); set("Duke 556", p); frames(100); t = reload(0) - 2.4 * 100 / p; const double c = cost / 1000.0; check(t > c * 0.7 - 0.09 && t < c * 1.3 + 0.15 && together() && steady(), "any speed and any time lost", (m ? "stops, " : "tries again, ") + num(cost) + " ms at " + num(p) + " %: +" + num(t) + " s, off by " + num((std::max)(var<double>("g_handsLeft"), var<double>("g_gunLeft")))); }
    set("Fumble Motion", 0); set("Duke 556", 100); set("Time Lost", 700); frames(100); t = reload(12) - 2.1; check(about(t, 0.7, 0.35) && together(), "a part-full magazine can go wrong at once", num(t));
    set("Chance", 25); frames(100); n = 0; for (int i = 0; i < 400; ++i) { g_step = 50; n += reload(0) > normal + 0.3; } g_step = 38; check(n > 65 && n < 135, "chance 25: about a quarter of 400", num(n));
    set("Chance", 0); frames(100); row("Fumble the Next Reload").act(nullptr); check(reload(0) > normal + 0.3, "on request, with chance 0"); check(about(reload(0), normal, 0.08), "only once");
    set("Chance", 100); frames(100); var<int>("g_rounds") = 0; fn<void (*)()>("startReload")(); untilHeld(); check(!untouched(), "(in the middle of a fumble)"); hold(vf5); check(dukeAt(1) && about(time_(1, in0), 0.8, 1e-4) && pace() == 1.0f && !var<int>("g_wristSet"), "another gun drawn in it: all times are right"); var<int>("g_reloading") = 0; frames(300);
    hold(duke); var<int>("g_rounds") = 0; fn<void (*)()>("startReload")(); untilHeld(); var<int>("g_reloading") = 0; frames(300); check(untouched() && pace() == 1.0f && !var<int>("g_wristSet"), "cancelled in it: the times are right"); check(says("Last Reload").find("not finished") != std::string::npos, "the menu says so", says("Last Reload"));
    fn<void (*)()>("startReload")(); untilHeld(); check(fn<double (*)()>("runningTime")() > 20, "(stopped)"); stop(); check(untouched() && pace() == 1.0f && fn<double (*)()>("runningTime")() < 1.8, "plugins reloaded in it: all of the game's own is back");
    n = 0; while (var<int>("g_reloading") && ++n < 200) frames(1); check(n < 40 && steady(), "and the reload goes on to its end", num(n) + " frames"); frames(200);

    puts("-- the pull"); start(); hold(duke); set("Chance", 100); set("Fumble Motion", 0); frames(100);
    var<int>("g_split") = 1; reload(0); check(var<double>("g_lowest") >= 0.875 && steady() && together(), "never back into the clip before", num(var<double>("g_lowest"))); var<int>("g_split") = 0;
    for (int ms : {8, 16, 33, 50, 70}) { g_step = ms; t = reload(0) - normal; check(t > 0.35 && t < 1.1 && steady(), "any frame rate", num(1000.0 / ms) + " fps: +" + num(t) + " s, back by " + num(var<double>("g_pulled")) + ", apart " + num(var<double>("g_apart"))); } g_step = 38;
    for (int cm : {2, 4, 8}) for (double reach : {15.0, 30.0, 60.0}) { set("Pull Back", cm); var<double>("g_reach") = reach; frames(100); reload(0); const double out = var<double>("g_pulled") * 5 * reach; check(about(out, cm, 1.3) && steady(), "slow hand or fast, it comes out as far as asked", num(cm) + " cm: " + num(out)); }
    set("Pull Back", 4); var<double>("g_reach") = 30; check(log().find("the hand came out ") != std::string::npos, "the log says how far", log().substr(log().rfind("the hand came out"), 24));
    stop(); var<int>("g_refuse") = 2; start(); hold(duke); frames(100); t = reload(0) - normal; check(t > 0.4 && t < 1.05 && steady() && together() && var<double>("g_pulled") < 0.001, "no pace hooks: it waits at the edge", num(t)); stop(); var<int>("g_refuse") = 0;

    puts("-- combat stress"); start(); hold(duke); set("Chance", 0); set("Chance in Combat", 100); set("Combat Stress", 1); frames(100);
    check(about(reload(0), normal, 0.08) && says("Chance Now") == "0%", "calm: the calm chance", says("Chance Now"));
    var<int>("g_foe") = 1; frames(30); check(says("Chance Now") == "100% (in combat)", "somebody attacks", says("Chance Now")); check(reload(0) > normal + 0.3, "in combat: the other chance");
    var<int>("g_foe") = 0; frames(60); check(says("Chance Now") == "100% (in combat)", "still stressed just after"); frames(150); check(says("Chance Now") == "0%" && about(reload(0), normal, 0.08), "and calm again", says("Chance Now"));
    var<int>("g_foe") = 1; set("Chance", 100); set("Chance in Combat", 0); frames(100); check(about(reload(0), normal, 0.08), "it can be lower in combat too");
    set("Combat Stress", 0); frames(30); check(reload(0) > normal + 0.3 && says("Chance Now") == "100%", "off: one chance for all", says("Chance Now")); n = var<int>("g_asked"); frames(100); check(var<int>("g_asked") == n, "off: nobody is asked");
    set("Combat Stress", 1); var<int>("g_foe") = 0; frames(300); n = var<int>("g_asked"); frames(100); n = var<int>("g_asked") - n; check(n >= 5 && n <= 9, "asked about twice a second", num(n));
    var<int>("g_badList") = 1; frames(300); check(says("Chance Now") == "100%", "a list that can't be read is nobody"); var<int>("g_badList") = 0; set("Chance", 100);

    puts("-- other guns and answers"); start(); hold(gorse); set("Chance", 0); frames(100); const double shells = reload(2); check(about(shells, 2.8, 0.2) && log().find("s planned (steps 0.") != std::string::npos && count(log().substr(log().rfind("(steps")), " + ") == 4, "shell by shell", log().substr(log().rfind("[ImmersiveReload] reload")).substr(0, 170));
    set("Chance", 100); frames(100); t = reload(2); check(t > shells + 0.3 && t < shells + 1.1 && together(), "one fumble with the first shell", num(shells) + " s, then " + num(t)); check(var<int>("g_rounds") == 6, "all six are in"); set("Fortune & Son Gorse 425", 200); set("Chance", 0); frames(100); check(about(reload(2), shells / 2, 0.2), "and at double speed");
    hold(duke); set("Chance", 100); frames(100); fn<float& (*)()>("pace")() = 1.1f; reload(0); check(pace() == 1.1f && untouched(), "another mod changes the pace: it is left alone"); check(log().find("can't be stopped") != std::string::npos, "and the log says so"); fn<float& (*)()>("pace")() = 1.0f;
    var<int>("g_deaf") = 1; t = reload(0); check(about(t, normal + 0.7, 0.35), "hands that don't look again: the reload still ends", num(t)); var<int>("g_deaf") = 0;
    var<int>("g_mute") = 1; t = reload(0); check(t < 5, "rounds unknown: the reload still ends", num(t)); var<int>("g_mute") = 0;
    g_off(nullptr, nullptr); frames(100); check(untouched() && about(reload(0), normal, 0.08) && row("Fumbled Reloads").value == 0, "Turn Everything Off: as in the game");
    var<int>("g_there") = 0; frames(200); check(untouched(), "no player: nothing changed"); var<int>("g_there") = 1; stop();

    puts("-- NPCs"); start(); hold(duke); set("Fumbled Reloads", 1); set("Chance", 0); set("Change Reload Speeds", 1); set("Duke 556", 100); frames(100);
    check(untouched(), "at 100 % and no chance: theirs are the game's"); set("NPC Reload Speed", 50); frames(100);
    check(about(time_(0, in0, 0, 1), 3.1, 1e-3) && about(time_(0, out0, 0, 1), 1.5, 1e-3) && about(time_(0, notReload, 0, 1), 1.30, 1e-4), "50 %: their reload takes twice as long, nothing else does");
    check(about(time_(0, in0), 1.55, 1e-4) && table(0, in0) == 1.55f, "yours and the table stay"); set("Duke 556", 200); frames(100); check(about(time_(0, in0), 0.775, 1e-3) && about(time_(0, in0, 0, 1), 3.1, 1e-3), "each has its own speed");
    set("Duke 556", 100); set("NPC Reload Speed", 100); set("NPC Fumble Chance", 100); set("Time Lost", 1000); frames(100); t = time_(0, in0, 0, 1); check(t > 1.55 + 0.69 && t < 1.55 + 1.31 && about(time_(0, out0, 0, 1), 0.75, 1e-4) && about(time_(0, in0), 1.55, 1e-4), "chance 100: only the step with the magazine is longer, and only theirs", num(t));
    hold(0x9C); t = time_(0, in0, 0, 1); check(t > 2.2, "whatever you hold", num(t)); hold(duke); g_off(nullptr, nullptr); frames(100); check(untouched(), "Turn Everything Off: the game's"); check(row("Automatic Reload").value == 1, "and guns reload by themselves");
    set("NPC Fumble Chance", 0); set("NPC Reload Speed", 80); frames(1500); stop(); check(untouched(), "unloaded: the game's"); check(GetPrivateProfileIntW(L"general", L"npc_speed", 0, ini.c_str()) == 80, "saved");

    puts("-- automatic reload"); start(); hold(duke); set("NPC Reload Speed", 100); set("Chance", 0); frames(100); var<int>("g_auto") = 1;
    const auto starts = [&](int ms) { var<int>("g_reloading") = 0; frames(300); var<int>("g_rounds") = 0; frames(ms); return var<int>("g_reloading") != 0; };
    check(starts(100), "on: an empty gun reloads by itself"); set("Automatic Reload", 0); frames(100); check(!starts(3000), "off: it waits"); check(var<int>("g_before") == var<int>("g_after"), "the rest of the game's function still runs");
    var<int>("g_pressed") = 1; frames(60); check(var<int>("g_reloading") != 0, "the button reloads"); var<int>("g_pressed") = 0; while (var<int>("g_reloading")) frames(1); check(var<int>("g_rounds") == 30, "to the end"); check(log().find("you asked for this one") != std::string::npos, "the log says so");
    var<int>("g_foreign") = 1; check(starts(100), "somebody else isn't touched"); var<int>("g_foreign") = 0; set("Automatic Reload", 1); frames(100); check(starts(100), "on again: by itself"); var<int>("g_auto") = 0; while (var<int>("g_reloading")) frames(1); stop();

    puts("-- varied fumbles"); start(); hold(duke); set("Duke 556", 100); set("Fumble Motion", 0); set("Time Lost", 700); set("Chance", 100); set("Varied Fumbles", 1); var<char[1 << 16]>("g_log")[0] = 0; frames(100);
    lo = 99; hi = 0; double sum = 0; still = true; for (int i = 0; i < 60; ++i) { if (i % 10 == 0) set("Time Lost", 700); t = reload(0) - normal; sum += t; lo = (std::min)(lo, t); hi = (std::max)(hi, t); still = still && steady() && together() && untouched() && !var<int>("g_wristSet"); }
    check(still, "60 of them: nothing jumps, and all goes back"); check(lo < 0.45 && hi > 1.0 && hi < 1.7 && about(sum / 60, 0.73, 0.15), "short ones and long ones, the same on average", num(lo) + " to " + num(hi) + ", mean " + num(sum / 60));
    for (const char* k : {"one failed try", "a quick bump", "a longer struggle", "two failed tries"}) check(log().find(k) != std::string::npos, "seen", k);
    for (int ms : {8, 16, 33, 50, 70}) { g_step = ms; still = true; for (int i = 0; i < 12; ++i) { reload(0); still = still && steady(); } check(still, "any frame rate", num(1000.0 / ms) + " fps"); } g_step = 38;
    set("Chance", 0); set("Varied Fumbles", 0); stop();

    puts("-- the magazine"); start(); hold(duke); frames(100);
    const auto play = [&](int rounds, int total, int secondTap) {  // pressing reload, and again after this many ms (0: once)
        var<int>("g_rounds") = rounds; var<int>("g_total") = total; frames(60); var<uint32_t>("g_tap") = 0xE30CD707; frames(1); fn<void (*)()>("startReload")(); int at = 0, guard = 0;
        while (var<int>("g_reloading") && ++guard < 2000) { if (secondTap && at < secondTap && at + g_step >= secondTap) var<uint32_t>("g_tap") = 0xE30CD707; at += g_step; fn<void (*)(int)>("tick")(g_step); }
        const double w = var<double>("g_wall") / 1000; frames(400); return w; };
    const auto has = [&](int rounds, int total) { return var<int>("g_rounds") == rounds && var<int>("g_total") == total; };
    const auto got = [&] { return num(var<int>("g_rounds")) + " of " + num(var<int>("g_total")); };
    const double part = play(12, 90, 200); check(has(30, 90), "as in the game: no round is lost, taps or not", got());
    set("Old Magazine", 1); frames(100); t = play(12, 90, 0); check(has(30, 78) && var<int>("g_swapped") == 1 && about(t, normal, 0.12) && steady() && together() && untouched(), "always dropped: 12 are gone, with the reload of an empty gun", num(t) + " s, " + got());
    play(12, 35, 0); check(has(23, 23), "fewer left than the magazine holds", got()); play(0, 60, 0); check(has(30, 60), "an empty one: nothing to lose", got());
    var<int>("g_keepsTotal") = 1; play(12, 90, 0); check(log().find("the gun doesn't look as expected") != std::string::npos, "a game that doesn't take it: the log says so"); var<int>("g_keepsTotal") = 0;
    var<int>("g_rounds") = 12; var<int>("g_total") = 90; fn<void (*)()>("startReload")(); frames(300); var<int>("g_reloading") = 0; frames(400); check(has(12, 90), "cancelled: nothing is lost", got());
    hold(gorse); play(2, 40, 0); check(has(6, 40) && says("Gun in Hand") == "no magazine to drop", "shell by shell: nothing falls", got()); hold(duke);
    var<int>("g_swapped") = 0; set("Old Magazine", 2); set("Putting It Away Takes", 500); set("Speed After Two Taps", 150); var<int>("g_belt") = 1; frames(100);
    t = play(12, 90, 0) - part; check(has(30, 90) && about(t, 0.5, 0.1) && steady() && together() && untouched(), "one tap: kept, and put away", num(t) + " s, " + got()); check(var<double>("g_wristMost") > 4 && !var<int>("g_wristSet"), "with a turn of the wrist", num(var<double>("g_wristMost")));
    t = play(0, 90, 0); check(about(t, normal, 0.08) && has(30, 90), "an empty one isn't put away", num(t));
    t = play(12, 90, 200); check(has(30, 78) && var<int>("g_swapped") == 1 && about(t, 0.2 + normal / 1.5, 0.12) && together() && untouched(), "two taps: the reload of an empty gun, faster, and the rounds are gone", num(part) + " s, then " + num(t) + ", " + got());
    check(log().find("the magazine is thrown away") != std::string::npos, "the log says so");
    var<int>("g_noEmpty") = 1; t = play(12, 90, 200); check(has(30, 78) && var<int>("g_swapped") == 1 && t < part * 0.8 && t > part * 0.6 && steady() && together() && untouched() && log().find("this gun has no such step") != std::string::npos, "a gun without that reload: only faster, and the log says why", num(t)); var<int>("g_noEmpty") = 0;
    t = play(12, 90, 800); check(has(30, 90) && t > part + 0.3, "too far apart: one tap", got()); t = play(0, 90, 200); check(t < normal * 0.8 && has(30, 90) && var<int>("g_swapped") == 1, "two taps with an empty one: faster, nothing lost, no step changed", num(t));
    set("Chance", 100); frames(100); t = play(12, 90, 0); check(has(30, 90) && t > part + 0.8 && steady(), "put away, and then a fumble", num(t)); t = play(12, 90, 200); check(has(30, 78) && untouched() && var<int>("g_swapped") == 2, "thrown away, and then a fumble", num(t)); set("Chance", 0);
    var<int>("g_belt") = 0; frames(100); t = play(12, 90, 0); check(about(t, part, 0.1), "a hand that never goes to the belt: as in the game", num(t));
    g_off(nullptr, nullptr); frames(100); play(12, 90, 200); check(has(30, 90), "Turn Everything Off: no round is lost", got()); stop();
    check(GetPrivateProfileIntW(L"general", L"magazine", 0, ini.c_str()) == 2 && GetPrivateProfileIntW(L"general", L"magazine_quick", 0, ini.c_str()) == 150, "saved");

    puts("-- another game version"); var<uint32_t>("g_version") = 1; start(); hold(duke); set("Duke 556", 50); frames(1200); check(untouched() && says("Speed") == "this game version isn't known", "changes nothing, and says so"); stop();
    var<uint32_t>("g_version") = 1794606036; var<int>("g_refuse") = 1; start(); hold(duke); check(says("Speed") == "the game's own", "switched off: the menu says so", says("Speed")); set("Change Reload Speeds", 1); frames(1200); check(untouched() && says("Speed") == "can't be changed", "ViceHook refuses: changes nothing, and says so", says("Speed")); stop();
    puts(bad ? "FAIL" : "PASS"); return bad;
}
