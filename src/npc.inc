// ---------------------------------------------------------------------------
// NPCs: how fast everybody else reloads, and how often it goes wrong
// ---------------------------------------------------------------------------
// The same question as for your gun (times.inc), asked for a gun that somebody else holds. The answer is a record of our own with
// another time. Several people may use the same one at once, so a record is never changed after it was given: a new time is a new
// record, and none is given back, because a gun may point at it for as long as its step lasts.
// A fumble only makes the step in which the magazine goes in longer. Moving each NPC's hand as yours does would need every one of
// them to be followed on every frame.
namespace npc {
using times::Record;
constexpr int kMost = 4096;  // more different times than anybody will set; after that the game's own are given

static std::atomic<uint32_t> g_me;  // the player's number (0: not known, so nobody is answered)
static std::atomic<int> g_speed{100}, g_chance{0}, g_cost{700};
static std::atomic<uint32_t> g_answers, g_fumbles;  // for the log
static std::atomic<Record*> g_pool;
static int g_used = 0;
static SRWLOCK g_lock = SRWLOCK_INIT;

static uintptr_t keep(const Record& r) {
    Record* const pool = g_pool.load(std::memory_order_acquire);
    if (!pool) return 0;
    uintptr_t at = 0;
    AcquireSRWLockExclusive(&g_lock);
    for (int i = 0; i < g_used && !at; ++i)
        if (memcmp(&pool[i], &r, sizeof(r)) == 0) at = reinterpret_cast<uintptr_t>(&pool[i]);
    if (!at && g_used < kMost) {
        pool[g_used] = r;
        at = reinterpret_cast<uintptr_t>(&pool[g_used++]);
    }
    ReleaseSRWLockExclusive(&g_lock);
    return at;
}
static uint32_t mix(uint32_t a, uint32_t b, uint32_t c) {
    uint64_t x = (static_cast<uint64_t>(a) << 32 | b) ^ c * 0x9E3779B97F4A7C15ull;
    x = (x ^ x >> 30) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ x >> 27) * 0x94D049BB133111EBull;
    return static_cast<uint32_t>(x ^ x >> 31);
}

// Runs in the game, on whatever thread a step begins. The game may ask more than once for one step, so the same person with the
// same gun gets the same answer for six seconds.
static uintptr_t answer(uintptr_t machine, uintptr_t step, uintptr_t record) {
    const uint32_t me = g_me.load(std::memory_order_relaxed);
    const int speed = g_speed.load(std::memory_order_relaxed), chance = g_chance.load(std::memory_order_relaxed);
    if (!me || !record || !step || (speed == 100 && chance <= 0)) return record;
    const uint32_t who = *reinterpret_cast<const uint32_t*>(machine), gun = *reinterpret_cast<const uint32_t*>(machine + 4);
    if (who == me || (who & 0x1FFFF) == 0x1FFFF || (gun & 0x1FFFF) == 0x1FFFF) return record;
    const times::Step* part = nullptr;
    for (const times::Step& s : times::kSteps)
        if (s.hash == *reinterpret_cast<const uint32_t*>(step)) part = &s;
    if (!part) return record;
    Record r = *reinterpret_cast<const Record*>(record);
    if (!times::sane(r.time) || !(r.second >= 0 && r.second <= times::kLongest)) return record;
    r.time *= 100.0f / static_cast<float>(speed);
    r.second *= 100.0f / static_cast<float>(speed);
    bool fumbled = false;
    if (part->way == times::kInto && chance > 0) {
        const uint32_t dice = mix(who, gun, static_cast<uint32_t>((GetTickCount64() + who % 64 * 977ull) / 6000));
        fumbled = static_cast<int>(dice % 100) < chance;
        if (fumbled) r.time += static_cast<float>(g_cost.load(std::memory_order_relaxed)) * (0.7f + 0.2f * static_cast<float>((dice >> 16) % 4)) / 1000.0f;  // 70 to 130 %
    }
    if (speed == 100 && !fumbled) return record;
    const uintptr_t mine = keep(r);
    if (!mine) return record;
    g_answers.fetch_add(1, std::memory_order_relaxed);
    if (fumbled) g_fumbles.fetch_add(1, std::memory_order_relaxed);
    return mine;
}

static void off() {
    g_speed.store(100, std::memory_order_relaxed);
    g_chance.store(0, std::memory_order_relaxed);
}
// Every frame. True: somebody may be answered.
static bool set(int speed, int chance, int cost) {
    if (speed == 100 && chance <= 0) {
        off();
        return false;
    }
    if (!g_pool.load(std::memory_order_relaxed))
        g_pool.store(static_cast<Record*>(VirtualAlloc(nullptr, sizeof(Record) * kMost, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)), std::memory_order_release);
    g_cost.store(cost, std::memory_order_relaxed);
    g_chance.store(chance, std::memory_order_relaxed);
    g_speed.store(speed, std::memory_order_relaxed);
    return true;
}
// Now and then, so that the log shows whether it works without a line for each person.
static void report(int timer, bool log) {
    static int last = 0;
    static uint32_t answers = 0, fumbles = 0;
    if (timer - last >= 0 && timer - last < 30000) return;
    last = timer;
    const uint32_t a = g_answers.load(std::memory_order_relaxed), f = g_fumbles.load(std::memory_order_relaxed);
    if (log && a != answers) logf("NPCs: %u reload steps with another time in the last half minute, %u of them fumbled", a - answers, f - fumbles);
    answers = a, fumbles = f;
}
}  // namespace npc

static uintptr_t times::forOthers(uintptr_t machine, uintptr_t step, uintptr_t record) { return npc::answer(machine, step, record); }
