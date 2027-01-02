// ---------------------------------------------------------------------------
// A fumble: the magazine misses in the step of the reload in which it goes in
// ---------------------------------------------------------------------------
// The magazine catches on the edge just before it goes in. The hand pushes a little, pulls back, tries again, and then the same
// step goes on to its end. Nothing is cancelled, and the gun is loaded as always. The hand moves along the reload's own movement,
// backwards for the pull (times.inc), and the wrist turns by a few degrees on top of it. Not every fumble is the same: see Kind.
// Nothing here touches the game: it is told how far the step is and answers with the pace to set.
namespace fumble {
enum Motion { kTriesAgain, kStopsShort };
enum Kind { kOnce, kBump, kStruggle, kTwice, kKinds };
static const char* const kNames[kKinds] = {"one failed try", "a quick bump", "a longer struggle", "two failed tries"};
constexpr int kOften[kKinds] = {40, 25, 18, 17};                // of a hundred
constexpr double kCosts[kKinds] = {1.0, 0.45, 1.4, 1.65};       // times the time set: about the same on average
constexpr double kPulls[kKinds] = {1.0, 0.35, 0.8, 1.0};        // times the way out
constexpr double kQuickest[kKinds] = {0.35, 0.5, 0.25, 0.2};    // of the fumble, for the way out: a shorter one pulls less far
struct Settings {
    bool fumbles = false;
    int chance = 0;            // of 100
    bool stress = true;        // another chance while somebody fights the player
    int stressChance = 25;
    int costMs = 700;          // the time a fumble takes, about
    int motion = kTriesAgain;
    bool varied = true;
    int pullCm = 4;            // how far the hand comes out again
    int earlyMs = 150;         // how long before the end of the step the magazine catches, at the game's own speed
};

constexpr double kStill = 40;       // "stopped": the hand moves on by a fortieth at most, never 0, in case the game divides by it
constexpr double kPull = 0.11;      // how much of the movement the pull goes back over when it can't be measured, in seconds at the game's own speed
constexpr double kPush = 0.012;     // and each push goes on by this much
constexpr double kTwist = 6, kBend = 3.5;  // the wrist, in degrees at most

enum Stage { kNone, kPlanned, kTrying, kGoingOn, kDone };

struct Fumble {
    Stage stage = kNone;
    Kind kind = kOnce;
    double cost = 0;    // seconds
    double waited = 0;  // of them
    double at = 0;      // where in the step it caught: 0 to 1
    double pull = 0, push = 0;  // how far the hand goes from there, as parts of the step
    bool happened() const { return stage >= kTrying; }
    bool waiting() const { return stage == kPlanned; }
    bool active() const { return stage == kTrying || stage == kGoingOn; }
};
struct Move {
    double time = 0;     // the time to set for the step; 0: leave it
    bool back = false;   // the movement runs backwards
    double twist = 0, bend = 0;  // the wrist
};

static int chanceNow(const Settings& s, bool fighting) { return s.stress && fighting ? s.stressChance : s.chance; }

// roll, spread, which: 0..99. force: a fumble for sure.
static void plan(Fumble& f, const Settings& s, bool fighting, int roll, int spread, int which, bool force) {
    f = Fumble{};
    if (!force && !(s.fumbles && roll < chanceNow(s, fighting))) return;
    f.stage = kPlanned;
    for (int k = 0; s.varied && k < kKinds; ++k) {
        if (which < kOften[k]) {
            f.kind = static_cast<Kind>(k);
            break;
        }
        which -= kOften[k];
    }
    f.cost = (std::max)(0.15, s.costMs * (0.7 + 0.006 * spread) * kCosts[f.kind] / 1000.0);  // 70 to 130 %
}

static double ease(double from, double to, double u) {  // 0 before, 1 after, soft at both ends
    const double x = u <= from ? 0 : u >= to ? 1 : (u - from) / (to - from);
    return x * x * (3 - 2 * x);
}
// u: 0 to 1 through the fumble. How much of the push, and how much of the pull. Every kind ends at the edge.
struct Place { double push, pull; };
static Place placeAt(Kind kind, double u) {
    if (kind == kBump) return {ease(0, 0.2, u) - ease(0.2, 0.4, u), ease(0.35, 0.6, u) - ease(0.65, 0.95, u)};
    if (kind == kTwice)  // out, back, a push, out again a little less far, and back
        return {ease(0, 0.06, u) - ease(0.06, 0.12, u) + ease(0.49, 0.54, u) - ease(0.54, 0.6, u),
                ease(0.1, 0.27, u) - ease(0.33, 0.48, u) + 0.65 * (ease(0.58, 0.72, u) - ease(0.78, 0.95, u))};
    if (kind == kStruggle) {  // out and back, and then it has to be worked in
        const double s = u < 0.55 || u > 0.94 ? 0 : sin(3.14159 * 3 * (u - 0.55) / 0.39);
        return {ease(0, 0.07, u) - ease(0.07, 0.14, u) + s * s, ease(0.12, 0.3, u) - ease(0.36, 0.54, u)};
    }
    return {ease(0, 0.08, u) - ease(0.08, 0.16, u), ease(0.14, 0.40, u) - ease(0.66, 0.95, u)};
}
static void wristAt(Kind kind, double u, double pull, Move& m) {  // only while the magazine is out: turned inside the gun it would go through its side
    const double soft = ease(kind == kTwice ? 0.4 : 0.6, 1, pull) * (kind == kBump ? 0.5 : 1), turns = kind == kTwice ? 2 : 1;
    m.twist = kTwist * soft * sin(6.2832 * 3.4 * turns * (u - 0.30));
    m.bend = kBend * soft * sin(6.2832 * 2.3 * turns * (u - 0.30));
}

// One frame of the step: how much of it is done (0 to 1), how long it should take, how long it takes in the unchanged game, the
// length of the frame, how far back the hand may go, and where the hand was far enough out (below 0: not known).
static Move step(Fumble& f, const Settings& s, double done, double should, double own, double frame, double lowest, double outAt) {
    Move m;
    if (frame <= 0) return m;
    const double still = (should + f.cost) * kStill;
    if (f.stage == kPlanned) {
        double stop = 1.0 - s.earlyMs / 1000.0 / own;
        const double latest = 1.0 - 2 * frame / should;  // two frames before the end: at high speeds the step would be over
        stop = stop > latest ? latest : stop;
        stop = stop < 0.4 ? 0.4 : stop > 0.95 ? 0.95 : stop;
        if (done + frame * 0.5 / should < stop) return m;
        f.stage = kTrying;
        f.at = done;
        const double most = f.cost * kQuickest[f.kind] / own;  // a short fumble has no time for a long pull
        const double pull = (std::min)((outAt >= 0 ? done - outAt : kPull / own) * kPulls[f.kind], most), room = done - lowest - 0.01, on = (1 - done) * 0.25;
        f.pull = pull < room ? pull : room > 0 ? room : 0;
        f.push = kPush / own < on ? kPush / own : on;
    } else if (f.stage == kTrying) {
        f.waited += frame;
        if (f.waited >= f.cost - frame * 0.5) {
            f.stage = kGoingOn;
            m.time = should;
            return m;
        }
    } else {
        return m;
    }
    m.time = still;
    if (s.motion == kStopsShort) return m;
    double u = (f.waited + frame) / f.cost;  // where it should be when the next frame is drawn
    u = u > 1 ? 1 : u;
    // The game's own clock runs forwards for a frame even in the pull, and must not get to the end of the step.
    const Place to = placeAt(f.kind, u);
    const double pace = (f.at + f.push * to.push - f.pull * to.pull - done) / frame, most = (1 - done) / (2 * frame);
    const double size = (std::min)(pace < 0 ? -pace : pace, most);
    if (size > 1 / still) {
        m.time = 1 / size;
        m.back = pace < 0;
    }
    if (f.pull > 0) wristAt(f.kind, u, to.pull, m);
    return m;
}
}  // namespace fumble
