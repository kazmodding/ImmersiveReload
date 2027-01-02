// ---------------------------------------------------------------------------
// The old magazine: keep it, or let it fall with the rounds that are left in it
// ---------------------------------------------------------------------------
// In the game a reload never costs you a round. Here it can: when the new magazine goes in, the rounds that were left in the old
// one are taken from your total. It is done the way the game takes the round of a shot: with its own two functions, first the
// magazine, then the total, so your inventory knows about it too. A reload that is cancelled before that costs nothing.
//
// One tap keeps the magazine: where the hand is furthest from the gun, at the belt, the movement slows down for a moment and the
// wrist turns, as if the magazine was put away. Two taps throw it away: the reload of
// an empty gun plays (ditch.inc), faster.
namespace magazine {
enum Mode { kAsInGame, kAlwaysLost, kByTaps };
struct Settings {
    int mode = kByTaps;
    int stowMs = 400;    // what keeping a magazine with rounds in it costs
    int quick = 130;     // percent: how fast the reload goes on after two taps
    int windowMs = 350;  // two taps this close together are a double tap
};

// Guns loaded round by round, and those with a single shot, have no magazine that could fall.
static bool has(const Gun& g) {
    if (g.page == 8 || g.page == 9) return false;                                            // launchers and special guns
    if (g.page == 6) return g.hash == 0xF6F083A9;                                            // of the sniper rifles only the FF-50
    return g.kind != 0x2F09E46D && g.kind != 0x84F88966 && g.kind != 0x9E63054C;             // revolvers, pump and double-barrelled shotguns
}

// ---- the rounds
constexpr uintptr_t kSetRounds = 0x00DFA360;  // void (gun*, rounds, which): what is in the magazine
constexpr uintptr_t kSetTotal = 0x00DFB290;   // void (gun*, rounds, which): all you have for the gun, the magazine included
constexpr uint8_t kSetRoundsBytes[24] = {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x28, 0xF6, 0x81, 0xCB, 0x11, 0x00, 0x00, 0x02, 0x0F, 0x84, 0xA5, 0x00, 0x00};
constexpr uint8_t kSetTotalBytes[24] = {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x78, 0xC5, 0xF8, 0x29, 0x7C, 0x24, 0x60, 0xC5, 0xF8, 0x29, 0x74, 0x24, 0x50};
struct Load {
    int which = 0, rounds = 0, total = 0;
};

static bool known() {
    static int state = 0;  // 0: not checked yet
    if (state) return state > 0;
    uint8_t a[24], b[24];
    state = times::known() && times::readSafe(times::g_base + kSetRounds, a, 24) && times::readSafe(times::g_base + kSetTotal, b, 24) && !memcmp(a, kSetRoundsBytes, 24) &&
                    !memcmp(b, kSetTotalBytes, 24)
                ? 1
                : -1;
    return state > 0;
}
// A gun has a short list of loads, 20 bytes each, and a number that says which one is in it.
static bool read(uintptr_t gun, uint32_t weapon, Load* out) {
    uint8_t flags = 0;
    uint32_t which = 0;
    uint16_t count = 0;
    int load[5];
    if (!gun || times::get<uint32_t>(gun + 0x10) != weapon || !times::readSafe(gun + 0x11CB, &flags, 1) || !(flags & 2)) return false;
    if (!times::readSafe(gun + 0x330, &count, 2) || !times::readSafe(gun + 0x338, &which, 4) || count < 1 || count > 16 || which >= count) return false;
    if (!times::readSafe(times::get<uintptr_t>(gun + 0x328) + which * 20ull, load, sizeof(load))) return false;
    *out = {static_cast<int>(which), load[3], load[4]};
    return out->rounds >= 0 && out->rounds <= out->total && out->total <= 0x7FFF;
}
static bool tell(uintptr_t function, uintptr_t gun, int value, int which) {  // no C++ objects here (SEH)
    __try {
        reinterpret_cast<void(__fastcall*)(uintptr_t, int, int)>(times::g_base + function)(gun, value, which);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// The new magazine has just gone in, and these rounds fell with the old one. clip: what the game says is in the gun now.
enum Drop { kDropped, kCantDrop, kUnexpected };
static Drop drop(uintptr_t gun, uint32_t weapon, int clip, int left, Load* now) {
    Load was;
    if (!known()) return kCantDrop;
    if (left <= 0 || !read(gun, weapon, &was) || was.rounds != clip) return kUnexpected;
    const int total = was.total - left, rounds = (std::min)(was.rounds, total);
    if (total < 1) return kUnexpected;  // there was a magazine to load, so more must be left
    if (rounds != was.rounds && !tell(kSetRounds, gun, rounds, -1)) return kUnexpected;
    if (!tell(kSetTotal, gun, total, was.which) || !read(gun, weapon, now)) return kUnexpected;
    return now->total == total && now->rounds == rounds ? kDropped : kUnexpected;
}

// ---- putting it away. Like a fumble: told how far the step is, it answers with the pace to set.
struct Stow {
    enum Stage { kNone, kPlanned, kSlow, kDone } stage = kNone;
    double low = -1, high = -1;  // the hand's distance from the other one, in cm: the nearest yet, and the furthest after that
    double waited = 0, lasts = 0, turn = 0;  // turn: how much of it the slowing down takes, and the speeding up
    bool active() const { return stage == kSlow; }
};
constexpr double kSlowest = 0.05;  // of the normal pace: never stopped
constexpr double kTuck = 9;  // degrees

static double slowness(const Stow& s, double u) { return fumble::ease(0, s.turn, u) - fumble::ease(1 - s.turn, 1, u); }
// away: the hand's distance now (below 0: not known). latest: how much of the step may be done when it begins.
static fumble::Move step(Stow& s, double costMs, double done, double should, double frame, double away, double latest) {
    fumble::Move m;
    if (frame <= 0) return m;
    if (s.stage == Stow::kPlanned) {
        if (done > latest) {
            s.stage = Stow::kDone;  // the hand never was where a magazine is kept
            return m;
        }
        if (away < 0) return m;
        if (s.low < 0 || (s.high < 0 && away < s.low)) s.low = away;
        if (s.high >= 0 || away > s.low + 10) s.high = (std::max)(s.high, away);
        if (s.high < 0 || away > s.high - 1) return m;
        s.stage = Stow::kSlow;  // it was at the belt, and comes back now
        const double cost = costMs / 1000.0, soft = (std::min)(0.12 * should, 0.25 * cost);  // in a short step it has to be quick about it
        s.lasts = cost / (1 - kSlowest) + soft;  // so that exactly the cost is lost
        s.turn = soft / s.lasts;
    } else if (s.stage == Stow::kSlow) {
        s.waited += frame;
        if (s.waited >= s.lasts - frame * 0.5) {
            s.stage = Stow::kDone;
            m.time = should;
            return m;
        }
    } else {
        return m;
    }
    const double u = (s.waited + frame * 0.5) / s.lasts;  // the middle of the next frame
    m.time = should / (1 - (1 - kSlowest) * slowness(s, u));
    m.bend = kTuck * slowness(s, u);
    return m;
}

// ---- the reload button. The reload of the first tap begins at once, so one tap never waits for a second.
struct Taps {
    int last = -100000, twice = -100000;  // when it was pressed, and when that was the second time
    bool press(int now, int window) {     // true: a double tap
        const bool two = now - last >= 0 && now - last <= window;
        last = two ? now - 100000 : now;  // a third tap begins anew
        if (two) twice = now;
        return two;
    }
};
}  // namespace magazine
