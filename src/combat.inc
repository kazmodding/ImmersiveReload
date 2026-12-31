// Is somebody fighting the player? Asked twice a second and when a reload begins, and only while Combat Stress is on.
// GET_PED_NEARBY_PEDS writes a pointer to the game's own list into the first cell: the count in cell 2, then 16-byte references
// from cell 5 on. The police and the military count as soon as they attack; being wanted or shooting at nothing doesn't.
namespace combat {
constexpr int kEveryMs = 500;
constexpr int kCalmMs = 5000;  // stressed for this long after the last sign of a fight
constexpr int kMost = 512;

static int g_can = -1;      // the game has the natives (-1: not looked yet)
static int g_looked = 0;
static int g_calmAt = 0;
static bool g_now = false;
static Entity g_foe;        // the last one found: asked first

static bool yes(uint64_t native, const Entity& a, const Entity* b) {
    vh::nativeInit(native);
    push(a);
    if (b) push(*b);
    else push(1ull);
    return (vh::nativeCall()[0] & 0xFF) != 0;
}
static bool exists(const Entity& e) {
    vh::nativeInit(nid::DOES_ENTITY_EXIST);
    push(e);
    return (vh::nativeCall()[0] & 0xFF) != 0;
}
static bool fights(const Entity& who, const Entity& ped) {
    return who.valid() && !(who.a == ped.a && who.b == ped.b) && exists(who) && yes(nid::IS_PED_IN_COMBAT, who, &ped) && !yes(nid::IS_PED_DEAD_OR_DYING, who, nullptr);
}
static int copyList(uint64_t from, Entity* out) {
    if (from < 0x10000 || from >= 0x7FFFFFFF0000ull || (from & 7)) return 0;
    __try {
        const uint64_t* q = reinterpret_cast<const uint64_t*>(from);
        const uint64_t n = q[2];
        if (n > kMost) return 0;
        for (uint64_t i = 0; i < n; ++i) out[i].a = q[5 + i * 2], out[i].b = q[6 + i * 2];
        return static_cast<int>(n);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
static bool foeNear(const Entity& ped) {
    if (fights(g_foe, ped)) return true;
    static Entity near_[kMost];
    alignas(16) uint64_t out[8] = {};
    vh::nativeInit(nid::GET_PED_NEARBY_PEDS);
    push(ped);
    push(out);
    push(0xFFFFFFFFull);  // -1: of every kind
    vh::nativeCall();
    const int n = copyList(out[0], near_);
    for (int i = 0; i < n; ++i)
        if (fights(near_[i], ped)) {
            g_foe = near_[i];
            return true;
        }
    g_foe = Entity{};
    return false;
}
static bool can() {
    if (g_can < 0) {
        g_can = 1;
        for (uint64_t id : {nid::GET_PED_NEARBY_PEDS, nid::IS_PED_IN_COMBAT, nid::IS_PED_DEAD_OR_DYING, nid::DOES_ENTITY_EXIST})
            if (!vh::nativeExists(id)) g_can = 0;
        if (!g_can) logf("this game can't say who is fighting you: Combat Stress does nothing");
    }
    return g_can > 0;
}
static void look(const Entity& ped, int timer, bool atOnce, bool log) {
    const int since = timer - g_looked;
    if (since < 0) g_calmAt = timer, g_foe = Entity{};  // a save was loaded
    else if (since < kEveryMs && !atOnce) return;
    if (!can()) return;
    g_looked = timer;
    if (foeNear(ped)) g_calmAt = timer + kCalmMs;
    const bool was = g_now;
    g_now = g_calmAt - timer > 0;
    if (g_now != was && log) logf("combat: %s", g_now ? "somebody is fighting you" : "over");
}
static void off() { g_now = false, g_calmAt = g_looked, g_foe = Entity{}; }
}  // namespace combat
