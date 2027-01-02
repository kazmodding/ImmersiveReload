// ---------------------------------------------------------------------------
// How long each step of a gun's reload takes
// ---------------------------------------------------------------------------
// A gun is a small machine that goes from one state to the next, and one of its states is "reload". A table has the time of
// every step in seconds, and the game stretches the gun's animation, the hands and its own clock to that time. A reload is the
// steps that lead into the reload state, stay in it (guns loaded round by round) and leave it; kSteps has all of them, found
// with the machines of all 56 guns.
// Nothing in that table is changed: many guns share one, other mods look at it, and so do other people's guns. When a step
// begins, the game picks the record with its time. The mod stands behind that choice: for the gun in your hand it answers with
// a copy of its own, which has the time you set.
// The way to the table: the game's search by the weapon's hash, [[item + 0x28] + 0x10] is the weapon's record, and 0x74 into it
// is the number of its table.
namespace times {
constexpr uint32_t kBuild = 1794606036;
constexpr uintptr_t kFindItem = 0x00081790;   // item* (uint32 hash): only looks in a table
constexpr uintptr_t kFindTable = 0x02C309F0;  // table* (uint32 id): the same
constexpr uintptr_t kChoose = 0x004EAF00;     // record* (machine*, step*, set*): when a step begins, or to ask how long one would take
constexpr uintptr_t kHandPace = 0x01255C60;   // float (ped*, ...): how fast the clip of the hands runs
constexpr uintptr_t kGunPaces = 0x007F7240;   // void (control*, new flags*, clip's state*, second clip's state*): hands a changed pace to a gun's clips
constexpr uintptr_t kWhose = 0x04DB7A60;      // entity* (part): the ped or gun a part belongs to
constexpr uint8_t kItemBytes[16] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x28, 0x85, 0xC9, 0x0F};
constexpr uint8_t kTableBytes[16] = {0x56, 0x48, 0x8B, 0x05, 0x38, 0x7A, 0x93, 0x05, 0x48, 0x85, 0xC0, 0x0F, 0x94, 0xC2, 0x85, 0xC9};
constexpr uint8_t kChooseBytes[16] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81, 0xEC, 0x38};
constexpr uint8_t kGunPacesBytes[16] = {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x28, 0x40, 0x8A, 0x6A, 0x08};
constexpr uint8_t kHandPaceBytes[24] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81, 0xEC, 0x58, 0x01, 0x00, 0x00, 0xC5, 0x78, 0x29, 0xAC, 0x24};
constexpr uintptr_t kPlayer = 0x0A94ACC0, kWeapons = 0x0ABBE940;                         // the player's ped; all weapon objects
constexpr uintptr_t kPartsWide = 0x0ABBEECC, kPartsIndex = 0x0ABBEED8, kParts = 0x0ABBEEE8;  // the parts a ped is made of
constexpr float kShortest = 0.05f, kLongest = 20.0f;

enum Way { kInto, kRound, kOut };
struct Step {
    uint32_t hash;
    Way way;
};
constexpr Step kSteps[] = {
    {0x0943DAD8, kInto},  {0x15113136, kInto},  {0x22223368, kInto},  {0x3377A9D7, kInto},  {0x4C2741FC, kInto},  {0x4EDDC971, kInto},
    {0x7976AF11, kInto},  {0x7A00363B, kInto},  {0x86DAD29B, kInto},  {0x8C10F16D, kInto},  {0xB816E6B8, kInto},  {0xC421ACCC, kInto},
    {0xCD33EF18, kInto},  {0xD00E2EDF, kInto},  {0xDC7AABB5, kInto},  {0xE04C9469, kInto},  {0xEC205004, kInto},  {0xEF31EDD0, kInto},
    {0xFAC9861E, kInto},  {0x0114925F, kRound}, {0x11B81C77, kRound}, {0x18342DFA, kRound}, {0x383ED12D, kRound}, {0x3C0D5C12, kRound},
    {0x7E5CABD7, kRound}, {0x95C4CBC6, kRound}, {0xDEC0DA45, kRound}, {0xF27AB949, kRound}, {0x009255F3, kOut},   {0x062BE6B3, kOut},
    {0x12AFB554, kOut},   {0x161F1223, kOut},   {0x2132DCD0, kOut},   {0x3A39C8CE, kOut},   {0x4109E0E6, kOut},   {0x4F6EDFB5, kOut},
    {0x5D5C5553, kOut},   {0x6C43DE34, kOut},   {0x6FB0E135, kOut},   {0x7B16A587, kOut},   {0x8CB9C626, kOut},   {0x8EB73F00, kOut},
    {0x93B5E7D9, kOut},   {0x9679AE60, kOut},   {0x9A0AE472, kOut},   {0xA49BC318, kOut},   {0xA9E5CE2C, kOut},   {0xBECE9E86, kOut},
    {0xC07306EA, kOut},   {0xD49B541E, kOut},   {0xDAC4FBBE, kOut},   {0xDF66E589, kOut},   {0xF466A5D6, kOut},
};

struct Record {  // as the game has it
    uint32_t hash;
    float time, second;  // the second is nearly always 0: a pause after the movement
    uint32_t pad;
    uint64_t when;
};
static_assert(sizeof(Record) == 0x18, "the record's layout");
constexpr int kMost = 96;  // the fullest table has 24

// The copies. This memory is never given back: after a plugin reload a gun may still point at the last one it used.
struct Copies {
    std::atomic<uint32_t> gun;  // whose they are (0: nobody's)
    std::atomic<int> count;
    uintptr_t from[kMost];  // the game's record
    Record copy[kMost];
};
static Copies* g_copies = nullptr;
struct Time {
    Way way = kInto;
    float base[2] = {};  // the game's own
};
static Time g_time[kMost];
static int g_count = 0;
static uintptr_t g_table = 0;
static int g_percent = 100;
static uintptr_t g_base = 0;
static int g_known = 0;  // 0: not checked yet, 1: this game version is known, -1: it isn't

static bool readSafe(uintptr_t a, void* out, size_t n) {
    SIZE_T got = 0;
    return a > 0x10000 && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<LPCVOID>(a), out, n, &got) && got == n;
}
// Only for a place that has just been read. (Far quicker than WriteProcessMemory.)
static bool write(uintptr_t a, float v) {  // no C++ objects here (SEH)
    if (a <= 0x10000) return false;
    __try {
        *reinterpret_cast<volatile float*>(a) = v;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
template <typename T>
static T get(uintptr_t a) {
    T v{};
    return readSafe(a, &v, sizeof(v)) ? v : T{};
}

static bool known() {
    if (g_known) return g_known > 0;
    g_known = -1;
    uint8_t b[16];
    if (!vh::getGameBase || !vh::getGameVersion || vh::getGameVersion() != kBuild) return false;
    g_base = reinterpret_cast<uintptr_t>(vh::getGameBase());
    if (!g_base || !readSafe(g_base + kFindItem, b, 16) || memcmp(b, kItemBytes, 16) != 0 || !readSafe(g_base + kFindTable, b, 16) || memcmp(b, kTableBytes, 16) != 0)
        return false;
    g_known = 1;
    return true;
}
static uintptr_t ask(uintptr_t function, uint32_t id) {  // no C++ objects here (SEH)
    __try {
        return reinterpret_cast<uintptr_t(__fastcall*)(uint32_t)>(g_base + function)(id);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

static uintptr_t tableOf(const Gun& g, uint32_t hash) {
    const uintptr_t item = known() ? ask(kFindItem, hash) : 0;
    const uintptr_t record = item ? get<uintptr_t>(get<uintptr_t>(item + 0x28) + 0x10) : 0;
    if (!record || get<uint32_t>(record + 0x148) != g.kind) return 0;  // the kind of reload: is it the record we think it is?
    const uint32_t id = get<uint32_t>(record + 0x74);
    const uintptr_t table = id ? ask(kFindTable, id) : 0;
    return table && get<uint32_t>(table + 8) == id ? table : 0;
}

static bool sane(float v) { return v >= kShortest && v <= kLongest; }
static float scaled(float base) { return g_percent == 100 ? base : base * 100.0f / static_cast<float>(g_percent); }

static uintptr_t forOthers(uintptr_t machine, uintptr_t step, uintptr_t record);  // npc.inc

// Runs in the game, on whatever thread a step begins.
using Choose = uintptr_t(__fastcall*)(uintptr_t machine, uintptr_t step, uintptr_t set);
static Choose g_choose = nullptr;
static int g_hook = 0;  // 0: not asked for yet, -1: refused
static uintptr_t __fastcall onChoose(uintptr_t machine, uintptr_t step, uintptr_t set) {
    const uintptr_t record = g_choose(machine, step, set);
    Copies* const c = g_copies;
    const uint32_t gun = c->gun.load(std::memory_order_acquire);
    if (!record) return record;
    if (!gun || *reinterpret_cast<const uint32_t*>(machine + 4) != gun) return forOthers(machine, step, record);
    const int n = c->count.load(std::memory_order_acquire);
    for (int i = 0; i < n; ++i)
        if (c->from[i] == record) return reinterpret_cast<uintptr_t>(&c->copy[i]);
    return record;
}

// Backwards: a step's time can't be negative, but the pace of a clip can. While a fumble pulls the magazine out, the pace the game
// works out for your hands and your gun gets a minus.
static std::atomic<uintptr_t> g_backPed, g_backGun;  // 0: forwards
using HandPace = float(__fastcall*)(uintptr_t ped, uintptr_t b, uintptr_t c, uint32_t d, uint64_t e);
using GunPaces = void(__fastcall*)(uintptr_t control, uint8_t* fresh, float* first, float* second);
static HandPace g_handPace = nullptr;
static GunPaces g_gunPaces = nullptr;
static bool g_canPull = false;
static float __fastcall onHandPace(uintptr_t ped, uintptr_t b, uintptr_t c, uint32_t d, uint64_t e) {
    const float v = g_handPace(ped, b, c, d, e);
    return ped && ped == g_backPed.load(std::memory_order_relaxed) ? -v : v;
}
// The function that works out a gun's pace can't be hooked itself (its second instruction is one the hook doesn't know), so this is
// the one that calls it: a pace that is new has its flag set.
static void __fastcall onGunPaces(uintptr_t control, uint8_t* fresh, float* first, float* second) {
    g_gunPaces(control, fresh, first, second);
    const uintptr_t ped = g_backPed.load(std::memory_order_relaxed);
    if (!ped || !(fresh[8] | fresh[9])) return;
    const uintptr_t whose = reinterpret_cast<uintptr_t(__fastcall*)(uintptr_t)>(g_base + kWhose)(*reinterpret_cast<const uintptr_t*>(control + 0x10));
    if (!whose || (whose != ped && whose != g_backGun.load(std::memory_order_relaxed))) return;
    if (fresh[8] && first[1] > 0) first[1] = -first[1];
    if (fresh[9] && second[1] > 0) second[1] = -second[1];
}

static bool stand() {
    if (g_hook) return g_hook > 0;
    g_hook = -1;  // asked for once, not on every frame
    if (!vh::hookInstall || !known()) return false;
    if (!g_copies) g_copies = static_cast<Copies*>(VirtualAlloc(nullptr, sizeof(Copies), MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!g_copies) return false;
    const int id = vh::hookInstall(g_module, reinterpret_cast<void*>(g_base + kChoose), reinterpret_cast<void*>(onChoose), reinterpret_cast<void**>(&g_choose), kChooseBytes,
                             sizeof(kChooseBytes));
    if (id > 0) g_hook = id;
    g_canPull = id > 0 &&
                vh::hookInstall(g_module, reinterpret_cast<void*>(g_base + kHandPace), reinterpret_cast<void*>(onHandPace), reinterpret_cast<void**>(&g_handPace), kHandPaceBytes,
                                sizeof(kHandPaceBytes)) > 0 &&
                vh::hookInstall(g_module, reinterpret_cast<void*>(g_base + kGunPaces), reinterpret_cast<void*>(onGunPaces), reinterpret_cast<void**>(&g_gunPaces), kGunPacesBytes,
                                sizeof(kGunPacesBytes)) > 0;
    if (id > 0 && !g_canPull && vh::logLine) vh::logLine("[ImmersiveReload] the hand can't go backwards: ViceHook refused a hook. A fumble only waits.");
    return g_hook > 0;
}

// From now on every step has the game's own time again.
static void restore() {
    if (g_copies) g_copies->gun.store(0, std::memory_order_release);
    g_count = 0;
    g_table = 0;
}

static bool readTable(uintptr_t table) {
    struct Entry {
        uint32_t hash, pad;
        uintptr_t set;
    };
    static Entry e[512];
    static uintptr_t more[256], from[kMost];
    static Record rec[kMost];
    static Way way[kMost];
    int count = 0;
    const int n = get<uint16_t>(table + 0x20);
    if (n < 1 || n > 512 || !readSafe(get<uintptr_t>(table + 0x18), e, n * sizeof(Entry))) return false;
    for (int i = 0; i < n; ++i) {
        const Step* step = nullptr;
        for (const Step& s : kSteps)
            if (s.hash == e[i].hash) step = &s;
        if (!step) continue;
        const uint32_t extra = get<uint32_t>(e[i].set + 0x14);
        more[0] = get<uintptr_t>(e[i].set + 8);
        if (extra > 255 || (extra && !readSafe(get<uintptr_t>(e[i].set + 0x18), more + 1, extra * 8))) continue;
        for (uint32_t m = 0; m <= extra && count < kMost; ++m) {
            Record& r = rec[count];
            if (!more[m] || !readSafe(more[m], &r, sizeof(r)) || !sane(r.time) || !(r.second >= 0 && r.second <= kLongest)) continue;
            way[count] = step->way;
            from[count++] = more[m];
        }
    }
    Copies& c = *g_copies;
    bool same = count == g_count && table == g_table;
    for (int i = 0; same && i < count; ++i) same = c.from[i] == from[i] && g_time[i].base[0] == rec[i].time && g_time[i].base[1] == rec[i].second;
    if (same) return count > 0;
    c.gun.store(0, std::memory_order_release);  // nobody is answered while the list changes
    c.count.store(0, std::memory_order_release);
    for (int i = 0; i < count; ++i) {
        c.from[i] = from[i];
        c.copy[i] = rec[i];
        g_time[i].way = way[i];
        g_time[i].base[0] = rec[i].time;
        g_time[i].base[1] = rec[i].second;
    }
    c.count.store(count, std::memory_order_release);
    g_count = count;
    g_table = count ? table : 0;
    return count > 0;
}

// ---- the gun's machine: which step is running, and how far it is
static uint32_t playerNumber() {  // 0: there is none
    const uintptr_t ped = known() ? get<uintptr_t>(g_base + kPlayer) : 0;
    return ped ? get<uint32_t>(ped + 0x9C) : 0;
}
static uintptr_t partOf(uintptr_t ped, uint32_t slot) {
    const uint32_t id = get<uint32_t>(ped + 0x9C), wide = get<uint32_t>(g_base + kPartsWide);
    if ((id & 0x3E0000) != 0x60000 || slot >= wide || wide > 1000) return 0;
    const uint16_t i = get<uint16_t>(get<uintptr_t>(g_base + kPartsIndex) + 2ull * (static_cast<uint64_t>(id & 0x1FFFF) * wide + slot));
    const uintptr_t pool = get<uintptr_t>(g_base + kParts) + 16ull * slot;
    const uint64_t size = get<uint64_t>(pool + 8);
    return i == 0xFFFF || size > 0x100000 ? 0 : get<uintptr_t>(pool) + i * size;
}

struct Machine {
    uintptr_t at = 0;
    uintptr_t object = 0;  // the gun it belongs to
    uint32_t gun = 0;
    explicit operator bool() const { return at != 0; }
};
struct Running {
    int step = -1;      // in g_time; -1: none of the reload's
    double done = 0;    // how much of it: 0 to 1
    double time = 0;    // how long it takes, in seconds
    bool ours = false;  // it has the copy, so it can be changed
};

static Machine machine() {
    const uintptr_t ped = known() ? get<uintptr_t>(g_base + kPlayer) : 0, part = ped ? partOf(ped, 0x4B) : 0;
    const uintptr_t stance = part ? get<uintptr_t>(part + 0x1718) : 0, all = get<uintptr_t>(g_base + kWeapons);
    Machine m;
    if (!stance || !all) return m;
    m.gun = get<uint32_t>(stance + 4);
    const uint32_t i = m.gun & 0x1FFFF, now = get<uint32_t>(get<uintptr_t>(all + 0x28) + 4ull * i);
    if (i == 0x1FFFF || (now & 0x07FE0000) != (m.gun & 0xFFFE0000)) return Machine{};
    m.object = get<uintptr_t>(all) + static_cast<uint64_t>(i) * get<uint32_t>(all + 8);
    m.at = get<uintptr_t>(m.object + 0x780);
    if (get<uint32_t>(m.at + 4) != m.gun || get<uintptr_t>(m.at + 0x58) != g_table) return Machine{};
    return m;
}

static bool look(const Machine& m, Running* out) {
    uint8_t b[0xC8];
    uint32_t gun, phase;
    uintptr_t table, record;
    float at;
    *out = Running{};
    if (!m || !readSafe(m.at, b, sizeof(b))) return false;
    memcpy(&gun, b + 4, 4);
    memcpy(&table, b + 0x58, 8);
    memcpy(&record, b + 0x68, 8);
    memcpy(&at, b + 0x38, 4);
    memcpy(&phase, b + 0xC4, 4);
    if (gun != m.gun || table != g_table) return false;
    if ((phase != 1 && phase != 2) || !(at >= 0)) return true;  // 2: the pause after the movement
    for (int i = 0; i < g_count; ++i) {
        const Record& c = g_copies->copy[i];
        out->ours = record == reinterpret_cast<uintptr_t>(&c);
        if (!out->ours && record != g_copies->from[i]) continue;
        out->step = i;
        out->time = out->ours ? c.time : g_time[i].base[0];
        out->done = at / out->time;
        return true;
    }
    return true;
}

// A step can be made of several clips, and which one is shown follows from how much is done: where the current one begins.
static double clipBegins(const Machine& m, double done) {
    const uintptr_t step = get<uintptr_t>(m.at + 0x20), list = step ? get<uintptr_t>(step + 0x28) : 0;
    const int n = step ? get<uint16_t>(step + 0x30) : 0;
    double all = 0, before = 0, from = 0;
    if (!list || n < 1 || n > 32) return 0;
    for (int i = 0; i < n; ++i) all += get<float>(get<uintptr_t>(list + 8ull * i) + 4);
    if (!(all > 0)) return 0;
    for (int i = 0; i < n; ++i) {
        if (before / all <= done) from = before / all;
        before += get<float>(get<uintptr_t>(list + 8ull * i) + 4);
    }
    return from;
}
static void backwards(const Machine& m, bool on) {
    g_backGun.store(on ? m.object : 0, std::memory_order_relaxed);
    g_backPed.store(on ? get<uintptr_t>(g_base + kPlayer) : 0, std::memory_order_relaxed);
}

// The running step takes this long from now on, and is exactly as far as it was: the game shows the part of the movement that
// belongs to (time since the beginning) / (time it takes), so both change together. The larger time is there first: otherwise
// the step could seem to be over in between.
static bool retime(const Machine& m, const Running& r, double seconds) {
    if (r.step < 0 || !r.ours) return false;
    Record& c = g_copies->copy[r.step];
    const float time = static_cast<float>(seconds), at = static_cast<float>(r.done * seconds);
    if (time > c.time) {
        c.time = time;
        return write(m.at + 0x38, at);
    }
    const bool ok = write(m.at + 0x38, at);
    c.time = time;
    return ok;
}

// ---- the speed of the gun in hand
enum Result { kSame, kWritten, kNotFound, kFailed };

// Never while a reload runs. fresh: look its table and the gun itself up again (a save that was loaded may have moved them).
static Result put(const Gun& g, uint32_t hash, int percent, bool fresh) {
    if (!stand()) return kFailed;
    if (fresh) {
        const uintptr_t table = tableOf(g, hash);
        if (!table || !readTable(table)) {
            restore();
            return kNotFound;
        }
    } else if (!g_table) {
        return kNotFound;
    }
    g_percent = percent;
    Result res = kSame;
    for (int i = 0; i < g_count; ++i) {
        Record& c = g_copies->copy[i];
        const float a = scaled(g_time[i].base[0]), b = scaled(g_time[i].base[1]);
        if (a != c.time || b != c.second) res = kWritten;
        c.time = a;
        c.second = b;
    }
    if (fresh) g_copies->gun.store(machine().gun, std::memory_order_release);
    return res;
}

// In the middle of a reload: the step that runs goes on at this speed from where it is, and the next ones have it too. The hands
// have to be told (handsLook). The next put() sets the gun's own speed again.
static void hurry(const Machine& m, const Running& r, int percent) {
    g_percent = percent;
    for (int i = 0; i < g_count; ++i) {
        if (i == r.step && r.ours) continue;
        g_copies->copy[i].time = scaled(g_time[i].base[0]);
        g_copies->copy[i].second = scaled(g_time[i].base[1]);
    }
    if (r.step < 0 || !r.ours) return;
    g_copies->copy[r.step].second = scaled(g_time[r.step].base[1]);
    retime(m, r, scaled(g_time[r.step].base[0]));
}

// ---- the hands
// The gun looks at the time of the running step on every frame. The hands only do when the step begins, or when the pace of the
// player's animations changes. So while a step is held, that pace changes by a twentieth of a percent, too little to see.
static uintptr_t g_pace = 0;  // where it is, while it is changed
static float g_paceSet = 1.0f;

static void handsBack() {
    if (g_pace && get<float>(g_pace) == g_paceSet) write(g_pace, 1.0f);
    g_pace = 0;
    g_paceSet = 1.0f;
}
static bool handsLook() {
    if (!g_pace) {
        const uintptr_t ped = get<uintptr_t>(g_base + kPlayer), part = ped ? partOf(ped, 0x33) : 0;
        const uintptr_t body = part ? get<uintptr_t>(part + 0x10A8) : 0;
        if (!body || get<float>(body + 0xCA4) != 1.0f) return false;  // something else changes it: leave it alone
        g_pace = body + 0xCA4;
    } else if (get<float>(g_pace) != g_paceSet) {
        g_pace = 0;
        g_paceSet = 1.0f;
        return false;
    }
    const float v = g_paceSet == 1.0005f ? 1.001f : 1.0005f;
    if (!write(g_pace, v)) return false;
    g_paceSet = v;
    return true;
}

static void allBack() {
    g_backPed.store(0, std::memory_order_relaxed);
    handsBack();
    restore();
}
}  // namespace times
