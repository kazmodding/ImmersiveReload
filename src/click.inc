// ---------------------------------------------------------------------------
// The click of an empty gun
// ---------------------------------------------------------------------------
// The sound is worked out here, so there is no sound file: a hammer that falls on nothing, and the trigger that comes back. It is
// played by Windows, beside the game's own sounds, so the game's volume doesn't count.
namespace click {
constexpr int kRate = 44100, kSamples = kRate * 90 / 1000;
#pragma pack(push, 1)
struct Wave {
    char riff[4] = {'R', 'I', 'F', 'F'};
    uint32_t size = 36 + kSamples * 2;
    char kind[8] = {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '};
    uint32_t head = 16;
    uint16_t pcm = 1, channels = 1;
    uint32_t rate = kRate, bytes = kRate * 2;
    uint16_t block = 2, bits = 16;
    char data[4] = {'d', 'a', 't', 'a'};
    uint32_t length = kSamples * 2;
    int16_t sample[kSamples] = {};
};
#pragma pack(pop)
static_assert(sizeof(Wave) == 44 + kSamples * 2, "a wave file's layout");
static Wave g_wave;
static int g_made = 0;  // for this volume
using PlaySoundFn = BOOL(WINAPI*)(LPCSTR, HMODULE, DWORD);
static PlaySoundFn g_play = nullptr;
constexpr DWORD kFlags = 0x0001 | 0x0002 | 0x0004;  // doesn't wait, no beep if it fails, from memory

static void make(int percent) {
    uint32_t x = 2463534242u;
    double low = 0;
    for (int i = 0; i < kSamples; ++i) {
        const double t = static_cast<double>(i) / kRate;
        x ^= x << 13, x ^= x >> 17, x ^= x << 5;
        const double noise = static_cast<double>(x) / 2147483648.0 - 1;
        low += (noise - low) * 0.45;  // softer
        const auto hit = [&](double from, double loud, double ring, double lasts) {
            const double s = t - from;
            return s < 0 ? 0.0 : loud * exp(-s / lasts) * (0.55 * low + 0.3 * sin(6.2832 * ring * s) + 0.15 * sin(6.2832 * ring * 2.37 * s));
        };
        const double v = hit(0, 1, 2100, 0.0045) + hit(0.011, 0.45, 3300, 0.003) + hit(0.052, 0.22, 2700, 0.003);
        g_wave.sample[i] = static_cast<int16_t>((std::max)(-32767.0, (std::min)(32767.0, v * 30000 * percent / 100)));
    }
}
static void stop() {  // the sound is in this plugin's memory: nobody may play it after it is unloaded
    if (g_play) g_play(nullptr, nullptr, 0);
}
static void play(int percent) {
    static bool looked = false;
    if (!looked) {
        looked = true;
        if (const HMODULE h = LoadLibraryExW(L"winmm.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)) g_play = reinterpret_cast<PlaySoundFn>(GetProcAddress(h, "PlaySoundA"));
        logf(g_play ? "an empty gun clicks" : "an empty gun can't click: Windows' sound function wasn't found");
    }
    if (!g_play) return;
    if (g_made != percent) {
        stop();  // not while it is played
        make(g_made = percent);
    }
    g_play(reinterpret_cast<LPCSTR>(&g_wave), nullptr, kFlags);
}
}  // namespace click
