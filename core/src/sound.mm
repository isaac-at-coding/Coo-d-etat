#include "sound.h"
#import <AVFoundation/AVFoundation.h>
#include <atomic>
#include <chrono>
#include <set>

namespace coo_d_etat::sound {
namespace {

const std::set<std::string> kClips = {
    "blast", "charge", "city", "coast", "cry", "fire", "flap", "gust", "hook", "land", "march",
    "mortar", "peck", "rainfall", "release", "rocket", "select", "shotgun", "splash", "splashBig",
    "splashSmall"};
constexpr float kVolume = 0.65f, kMusicVolume = 0.39f;
constexpr long long kSilentAfterMs = 1500;

std::atomic<long long> lastBeat{0};
std::atomic<bool> suspended{false};

long long nowMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

// Everything below runs on this queue only, so opening the sound device never holds up a frame.
dispatch_queue_t queue() {
    static dispatch_queue_t q = dispatch_queue_create("coo-d-etat.sound", DISPATCH_QUEUE_SERIAL);
    return q;
}
NSMutableDictionary<NSString*, AVAudioPlayer*>* players() {
    static NSMutableDictionary* all = [[NSMutableDictionary alloc] init];
    return all;
}
NSMutableSet<NSString*>* held() {
    static NSMutableSet* names = [[NSMutableSet alloc] init];
    return names;
}

void suspend() {
    suspended = true;
    for (NSString* key in players()) {
        AVAudioPlayer* p = players()[key];
        if (!p.playing) continue;
        if (p.numberOfLoops < 0) [held() addObject:key];
        [p stop];   // keeps its place, and unlike pause lets go of the speaker
    }
}

void resume() {
    if (!suspended) return;
    suspended = false;
    for (NSString* key in held()) [players()[key] play];
    [held() removeAllObjects];
}

void watch() {
    static dispatch_source_t timer = nullptr;
    if (timer) return;
    timer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, queue());
    dispatch_source_set_timer(timer, dispatch_time(DISPATCH_TIME_NOW, 0), 500 * NSEC_PER_MSEC, 100 * NSEC_PER_MSEC);
    dispatch_source_set_event_handler(timer, ^{
        @autoreleasepool { if (!suspended && nowMs() - lastBeat > kSilentAfterMs) suspend(); }
    });
    dispatch_resume(timer);
}

}

bool clip(const std::string& folder, const std::string& name, int loops) {
    if (!kClips.count(name) || loops < -2 || loops > 0) return false;
    @autoreleasepool {
        NSString* key = [NSString stringWithUTF8String:name.c_str()];
        NSString* dir = [NSString stringWithUTF8String:folder.c_str()];
        if (!dir) return false;
        NSString* path = [[dir stringByAppendingPathComponent:key] stringByAppendingPathExtension:@"wav"];
        if (loops != -2 && ![[NSFileManager defaultManager] isReadableFileAtPath:path]) return false;
        if (loops != -2) alive();
        // Plain captures: this file builds without ARC, and the block retains what it uses.
        dispatch_async(queue(), ^{
            @autoreleasepool {
                AVAudioPlayer* p = players()[key];
                if (loops == -2) { [held() removeObject:key]; [p stop]; return; }
                if (!p) {
                    p = [[[AVAudioPlayer alloc] initWithContentsOfURL:[NSURL fileURLWithPath:path] error:nil] autorelease];
                    if (!p) return;
                    players()[key] = p;
                }
                watch();
                p.volume = [key isEqualToString:@"march"] ? kMusicVolume : kVolume;
                p.numberOfLoops = loops;
                p.currentTime = 0;
                [p play];
            }
        });
    }
    return true;
}

void alive() {
    lastBeat = nowMs();
    if (suspended) dispatch_async(queue(), ^{ @autoreleasepool { resume(); } });
}

void stopAll() {
    dispatch_sync(queue(), ^{
        @autoreleasepool {
            for (NSString* key in players()) [players()[key] stop];
            [players() removeAllObjects];
            [held() removeAllObjects];
        }
    });
}

}
