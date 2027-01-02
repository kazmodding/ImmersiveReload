// ---------------------------------------------------------------------------
// Automatic Reload off: an empty gun waits until you press reload
// ---------------------------------------------------------------------------
// On every frame the game asks whether your character should reload. It says yes when you press reload or a script asks for it
// (kPressed), and also when the gun is empty. With the option off, and nothing pressed, the mod leaves out that question and does
// the rest of the function as it is. Only the player's characters come this way; NPCs have another.
namespace manual {
constexpr uintptr_t kWants = 0x056C4DE0;    // void (stance*)
constexpr uintptr_t kPressed = 0x00BC4670;  // bool (ped's number): only reads the buttons and a mark that scripts set
constexpr uintptr_t kBefore = 0x056C50B0, kAfter = 0x056C5530;  // void (stance*): what it does before and after the question
constexpr uint8_t kWantsBytes[24] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x89, 0xCE, 0xE8, 0xC2, 0x02, 0x00, 0x00, 0x48, 0x8B, 0x46, 0x08, 0x8B, 0x88, 0x9C, 0x00, 0x00, 0x00};

using Plain = void(__fastcall*)(uintptr_t stance);
static Plain g_wants = nullptr;
static int g_hook = 0;  // 0: not asked for yet, -1: refused
static std::atomic<bool> g_on;
static std::atomic<uint64_t> g_pressedAt;

static void __fastcall onWants(uintptr_t stance) {
    if (!g_on.load(std::memory_order_relaxed)) return g_wants(stance);
    const uintptr_t ped = *reinterpret_cast<const uintptr_t*>(stance + 8);
    const uint32_t who = ped ? *reinterpret_cast<const uint32_t*>(ped + 0x9C) : 0;
    if (!who || who != npc::g_me.load(std::memory_order_relaxed)) return g_wants(stance);
    if (reinterpret_cast<bool(__fastcall*)(uint32_t)>(times::g_base + kPressed)(who)) {
        g_pressedAt.store(GetTickCount64(), std::memory_order_relaxed);
        return g_wants(stance);
    }
    reinterpret_cast<Plain>(times::g_base + kBefore)(stance);
    reinterpret_cast<Plain>(times::g_base + kAfter)(stance);
}
static void set(bool on) {
    if (on && !g_hook) {
        g_hook = -1;  // asked for once
        if (vh::hookInstall && times::known())
            g_hook = vh::hookInstall(g_module, reinterpret_cast<void*>(times::g_base + kWants), reinterpret_cast<void*>(onWants), reinterpret_cast<void**>(&g_wants), kWantsBytes, sizeof(kWantsBytes));
        if (g_hook <= 0) g_hook = -1;
        logf(g_hook > 0 ? "automatic reload can be switched off" : "automatic reload can't be switched off: ViceHook refused the hook");
    }
    g_on.store(on && g_hook > 0, std::memory_order_relaxed);
}
static bool pressedJustNow() { return GetTickCount64() - g_pressedAt.load(std::memory_order_relaxed) < 1500; }
}  // namespace manual
