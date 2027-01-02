// ---------------------------------------------------------------------------
// Throwing the magazine away: the reload of an empty gun, for a gun that still has rounds
// ---------------------------------------------------------------------------
// The game has two reloads for a gun with a magazine. With rounds left the hand puts the old magazine away; with none left it is
// thrown off. Which one plays is decided when the first step begins: the reload has a mark that says "the gun is empty", and the
// way into the state "ReloadEmpty" is only open with it.
// With Always Drop It, or two taps, the other one has just begun. So the mark is set, the game is asked which step it would take now, and that
// step begins in place of the running one, with the game's own function and where the game itself begins steps: in the gun's
// machine, not in the script. The rounds in the gun are not touched here (magazine.inc does that when the new magazine goes in).
namespace ditch {
constexpr uintptr_t kTurn = 0x052D9FD0;     // void (machine*): on every round of a machine, begins the next step if one is due
constexpr uintptr_t kBegin = 0x004E8B10;    // void (machine*, step*): begins this step
constexpr uintptr_t kAllowed = 0x050A9F50;  // bool (machine*, step*): may this step be taken now? Only looks
constexpr uintptr_t kRule = 0x001EB690;     // the reload's own say in that, and the way to the reload: it is in the machine's list with it
constexpr uint8_t kTurnBytes[24] = {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x83, 0xB9, 0xC4, 0x00, 0x00, 0x00, 0x00, 0x74, 0x08, 0x48, 0x83, 0xC4, 0x20, 0x5B, 0x5F, 0x5E, 0xC3};
constexpr uint8_t kBeginBytes[24] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x85, 0xD2, 0x74, 0x65, 0x48, 0xB8, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x48, 0x89, 0xD6};
constexpr uint8_t kAllowedBytes[24] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81, 0xEC, 0x28, 0x01, 0x00, 0x00, 0x48, 0x8B, 0x41, 0x08, 0x0F};
constexpr uint8_t kRuleBytes[24] = {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x48, 0x41, 0x83, 0x78, 0x04, 0x08, 0x48, 0x89, 0xD3, 0x48, 0x89, 0xCE, 0x0F, 0x85, 0xC3, 0x00};
constexpr uint32_t kReloadEmpty = 0xBE0AA5A0;  // joaat of "ReloadEmpty"
constexpr double kLatest = 0.35;  // of the first step: later the old magazine is in the hand already

enum State { kNone, kAsked, kDone, kRefused };
static std::atomic<uintptr_t> g_for;  // the machine that is asked to change its step
static std::atomic<int> g_state;
static std::atomic<const char*> g_why;
using Turn = void(__fastcall*)(uintptr_t machine);
static Turn g_turn = nullptr;
static int g_hook = 0;  // 0: not asked for yet, -1: refused

template <typename T>
static T& in(uintptr_t at, int offset) { return *reinterpret_cast<T*>(at + offset); }

// Returns nullptr when the step was changed, else why not. Nothing is written before all of it is found.
static const char* change(uintptr_t m) {  // no C++ objects here (SEH)
    __try {
        const uintptr_t graph = in<uintptr_t>(m, 8), from = in<uintptr_t>(m, 0x10), to = in<uintptr_t>(m, 0x28);
        if (in<int>(m, 0xC4) != 1 || !graph || !from || !to || !in<uintptr_t>(m, 0x20)) return "its first step was over";
        if (in<int>(from, 4) != 1 || in<int>(to, 4) != 8 || in<uint8_t>(m, 0x15A)) return "the gun wasn't in the first step of a reload";  // 1: at rest, 8: a reload
        if (in<uint32_t>(to, 0) == kReloadEmpty) return "it plays already";
        uintptr_t reload = 0;
        const uintptr_t list = in<uintptr_t>(m, 0x120), rule = times::g_base + kRule;
        for (int i = 0, n = in<uint16_t>(m, 0x128); i < n && i < 16; ++i)
            if (in<uintptr_t>(list, 16 * i + 8) == rule) reload = in<uintptr_t>(list, 16 * i);
        if (!reload || in<uint32_t>(reload, 0x128) != in<uint32_t>(m, 4)) return "the reload wasn't found";  // the number of its gun
        uint8_t& empty = in<uint8_t>(reload, 0x238);
        const uint8_t was = empty;
        if (was > 1) return "the reload doesn't look as expected";
        empty = 1;
        const uintptr_t steps = in<uintptr_t>(graph, 0x30);
        for (int i = 0, n = in<uint16_t>(graph, 0x38); i < n && i < 256; ++i) {
            const uintptr_t step = in<uintptr_t>(steps, 8 * i);
            if (in<uint32_t>(step, 4) != in<uint32_t>(from, 0) || in<uint32_t>(step, 8) != kReloadEmpty) continue;
            if (!reinterpret_cast<bool(__fastcall*)(uintptr_t, uintptr_t)>(times::g_base + kAllowed)(m, step)) continue;
            in<uintptr_t>(m, 0x28) = from;  // as if the other step had never begun: the gun is at rest, at the start of a step
            in<float>(m, 0x38) = 0;
            reinterpret_cast<void(__fastcall*)(uintptr_t, uintptr_t)>(times::g_base + kBegin)(m, step);
            return nullptr;
        }
        empty = was;
        return "this gun has no such step";
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return "something in the game's memory wasn't where it should be";
    }
}
// Runs in the game, for the machines of every gun and everybody who has one: almost always there is nothing to do.
static void __fastcall onTurn(uintptr_t machine) {
    if (machine && machine == g_for.load(std::memory_order_acquire)) {
        g_for.store(0, std::memory_order_relaxed);
        const char* const why = change(machine);
        g_why.store(why, std::memory_order_relaxed);
        g_state.store(why ? kRefused : kDone, std::memory_order_release);
    }
    g_turn(machine);
}

static void stand() {
    if (g_hook) return;
    g_hook = -1;  // asked for once
    uint8_t a[24], b[24], c[24];
    if (vh::hookInstall && times::known() && times::readSafe(times::g_base + kBegin, a, 24) && times::readSafe(times::g_base + kAllowed, b, 24) &&
        times::readSafe(times::g_base + kRule, c, 24) && !memcmp(a, kBeginBytes, 24) && !memcmp(b, kAllowedBytes, 24) && !memcmp(c, kRuleBytes, 24))
        g_hook = vh::hookInstall(g_module, reinterpret_cast<void*>(times::g_base + kTurn), reinterpret_cast<void*>(onTurn), reinterpret_cast<void**>(&g_turn), kTurnBytes, sizeof(kTurnBytes));
    if (g_hook <= 0) g_hook = -1;
    logf(g_hook > 0 ? "the old magazine can be thrown away" : "the old magazine can't be thrown away: ViceHook refused the hook. Its rounds are still lost");
}
static bool ask(uintptr_t machine) {
    if (g_hook <= 0 || !machine) return false;
    g_state.store(kAsked, std::memory_order_relaxed);
    g_for.store(machine, std::memory_order_release);
    return true;
}
static void forget() {
    g_for.store(0, std::memory_order_release);
    g_state.store(kNone, std::memory_order_relaxed);
}
}  // namespace ditch
