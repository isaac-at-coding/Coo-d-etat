#include "sound.h"

// Linux and Windows player for the game's clips, matching sound.mm: same clips, trims, voices, fades and
// the "view stopped drawing" silence. miniaudio loads PulseAudio, PipeWire (through its Pulse
// server) or ALSA at run time, so the package gains no library dependencies, and a machine
// with no sound device simply stays silent.
#define MINIAUDIO_IMPLEMENTATION
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_FLAC
#define MA_NO_JACK
#include "../third_party/miniaudio/miniaudio.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <thread>
#include <filesystem>

namespace coo_d_etat::sound {
namespace {

const std::set<std::string> kClips = {
    "blast", "charge", "city", "coast", "cry", "fire", "flap", "gust", "hook", "land", "march",
    "mortar", "peck", "rainfall", "release", "rocket", "select", "shotgun", "splash", "splashBig",
    "splashSmall", "plop", "reload", "pain1", "pain2", "pain3", "fall", "rope", "slap",
    "kamikaze", "victory", "defeat", "pin", "throwBird", "grenadeBlast", "pooBlast", "mortarBlast",
    "mineBeep", "mineBlast", "missSlap", "mortarFire", "clusterPin", "clusterBlast", "smallBang"};
constexpr float kVolume = 0.65f, kMusicVolume = 0.39f;
// Same trims as sound.mm.
float clipVolume(const std::string& key) {
    if (key == "victory" || key == "defeat") return kVolume * 0.70f;
    if (key == "mineBeep") return kVolume * 0.52f;
    if (key == "gust") return 0.075f;
    if (key == "coast" || key == "city") return 0.16f;
    if (key == "fire") return kVolume * 0.5f;
    if (key == "plop") return kVolume * 0.18f;
    if (key == "rope" || key == "hook" || key == "release") return kVolume * 0.50f;
    if (key == "march") return kMusicVolume;
    if (key == "mortar") return kVolume * 0.501f;
    if (key.rfind("pain", 0) == 0 || key == "smallBang") return kVolume * 0.708f;
    if (key == "cry") return kVolume * 0.794f;
    return kVolume;
}
constexpr long long kSilentAfterMs = 1500;

long long nowMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

std::atomic<long long> lastBeat{0};

struct Voice {
    ma_sound s{};
    int loops = 0;
    ~Voice() { ma_sound_uninit(&s); }
};

// Everything that touches the device runs on this one thread, so opening the device never
// holds up a frame.
class Player {
public:
    static Player& get() {
        static Player* p = new Player();   // never destroyed: the plugin may unload in any order
        return *p;
    }
    void post(std::function<void()> f) {
        { std::lock_guard<std::mutex> l(mu_); jobs_.push_back(std::move(f)); }
        wake_.notify_one();
    }
    void sync(std::function<void()> f) {
        std::mutex m; std::condition_variable cv; bool done = false;
        post([&] { f(); std::lock_guard<std::mutex> l(m); done = true; cv.notify_one(); });
        std::unique_lock<std::mutex> l(m);
        cv.wait_for(l, std::chrono::seconds(2), [&] { return done; });
    }

    // Worker thread only.
    bool ready() {
        if (state_ == 0) state_ = ma_engine_init(nullptr, &engine_) == MA_SUCCESS ? 1 : -1;
        return state_ == 1;
    }
    std::map<std::string, std::unique_ptr<Voice>> voices;
    std::set<std::string> held;
    std::atomic<bool> suspended{false};
    ma_engine engine_{};

private:
    Player() { std::thread([this] { loop(); }).detach(); }
    void loop() {
        std::unique_lock<std::mutex> l(mu_);
        while (true) {
            wake_.wait_for(l, std::chrono::milliseconds(500), [&] { return !jobs_.empty(); });
            while (!jobs_.empty()) {
                auto f = std::move(jobs_.front());
                jobs_.pop_front();
                l.unlock();
                f();
                l.lock();
            }
            l.unlock();
            if (!suspended && state_ == 1 && nowMs() - lastBeat > kSilentAfterMs) suspend();
            l.lock();
        }
    }
    void suspend() {
        suspended = true;
        for (auto& [key, v] : voices) {
            if (!ma_sound_is_playing(&v->s) || key == "victory" || key == "defeat") continue;
            if (v->loops < 0) held.insert(key);
            ma_sound_stop(&v->s);   // keeps its place
        }
    }
    std::mutex mu_;
    std::condition_variable wake_;
    std::deque<std::function<void()>> jobs_;
    int state_ = 0;
};

bool readable(const std::filesystem::path& p) {
    std::error_code ec;
    return std::filesystem::is_regular_file(p, ec);
}

}  // namespace

bool clip(const std::string& folder, const std::string& name, int loops, int impactTicks) {
    if (!kClips.count(name) || loops < -2 || loops > 0 || folder.empty()) return false;
    const std::string base = folder + "/" + (name == "plop" ? "splashSmall" : name);
    auto path = std::filesystem::u8path(base + ".mp3");
    if (!readable(path)) path = std::filesystem::u8path(base + ".wav");
    if (loops != -2 && !readable(path)) return false;
    if (loops != -2) alive();
    Player::get().post([name, path, loops, impactTicks] {
        auto& P = Player::get();
        if (!P.ready()) return;
        if (loops == -2) {
            P.held.erase(name);
            for (int i = 0; i < 4; i++) {
                auto it = P.voices.find(i ? name + "-" + std::to_string(i) : name);
                if (it != P.voices.end()) ma_sound_stop(&it->second->s);
            }
            return;
        }
        // Independent voices let successive shots and simultaneous fragments overlap.
        int count = name == "smallBang" ? 4 : 1;
        if (loops == 0 && name != "mortar" && count == 1) count = 3;
        std::string slot = name;
        for (int i = 1; i < count; i++) {
            auto it = P.voices.find(slot);
            if (it == P.voices.end() || !ma_sound_is_playing(&it->second->s)) break;
            slot = name + "-" + std::to_string(i);
        }
        auto& v = P.voices[slot];
        if (!v) {
            auto nv = std::make_unique<Voice>();
            // Short effects are decoded once; looping beds and music stream from disk.
            ma_uint32 flags = loops == 0 ? MA_SOUND_FLAG_DECODE : MA_SOUND_FLAG_STREAM;
#ifdef _WIN32
            const auto open = ma_sound_init_from_file_w;
#else
            const auto open = ma_sound_init_from_file;
#endif
            if (open(&P.engine_, path.c_str(), flags, nullptr, nullptr, &nv->s) != MA_SUCCESS) {
                P.voices.erase(slot);
                return;
            }
            v = std::move(nv);
        }
        ma_sound* s = &v->s;
        ma_sound_stop(s);
        v->loops = loops;
        ma_sound_set_looping(s, loops == -1);
        ma_sound_set_volume(s, clipVolume(name));
        ma_uint32 rate = 0;
        ma_sound_get_data_format(s, nullptr, nullptr, &rate, nullptr, 0);
        if (!rate) rate = ma_engine_get_sample_rate(&P.engine_);
        if (name == "mortar") {
            // The whistle is timed to land on impact: start late in the clip and fade in.
            const double remaining = std::clamp(impactTicks, 1, 40) / 30.0;
            ma_sound_seek_to_pcm_frame(s, ma_uint64(std::max(0.0, 1.33 - remaining) * rate));
            ma_sound_set_fade_in_milliseconds(s, 0, 1, ma_uint64(std::max(0.01, remaining - 0.08) * 1000));
        } else {
            ma_sound_seek_to_pcm_frame(s, 0);
            const bool ambient = loops == -1 && (name == "city" || name == "coast" || name == "gust");
            if (name == "kamikaze")
                ma_sound_set_fade_in_milliseconds(s, 1, 0.8f, std::clamp(impactTicks, 1, 151)*1000/30);
            else if (ambient) ma_sound_set_fade_in_milliseconds(s, 0, 1, 2500);
            else ma_sound_set_fade_in_milliseconds(s, 1, 1, 0);
        }
        ma_sound_start(s);
    });
    return true;
}

void alive() {
    lastBeat = nowMs();
    if (!Player::get().suspended) return;   // called every frame: post only to wake up
    Player::get().post([] {
        auto& P = Player::get();
        if (!P.suspended) return;
        P.suspended = false;
        for (auto& key : P.held) {
            auto it = P.voices.find(key);
            if (it != P.voices.end()) ma_sound_start(&it->second->s);
        }
        P.held.clear();
    });
}

void stopAll() {
    Player::get().sync([] {
        auto& P = Player::get();
        P.voices.clear();
        P.held.clear();
    });
}

}  // namespace coo_d_etat::sound
