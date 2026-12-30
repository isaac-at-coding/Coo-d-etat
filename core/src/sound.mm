#include "sound.h"
#import <AVFoundation/AVFoundation.h>
#include <atomic>
#include <algorithm>
#include <chrono>
#include <set>

namespace coo_d_etat::sound {
namespace {

const std::set<std::string> kClips = {
    "kamikaze", "blast", "charge", "city", "coast", "cry", "fire", "flap", "gust", "hook", "land", "march",
    "mortar", "peck", "rainfall", "release", "rocket", "select", "shotgun", "splash", "splashBig",
    "splashSmall", "plop", "reload", "pain1", "pain2", "pain3", "fall", "rope", "slap",
    "victory", "defeat", "pin", "throwBird", "grenadeBlast", "pooBlast", "mortarBlast",
    "mineBeep", "mineBlast", "missSlap", "mortarFire", "clusterPin", "clusterBlast", "smallBang"};
constexpr float kVolume = 0.65f, kMusicVolume = 0.39f;
// Relative trims from the loudest 400 ms of each clip, before the SFX master.
float clipVolume(NSString* key) {
    if ([key isEqualToString:@"victory"] || [key isEqualToString:@"defeat"]) return kVolume * 0.70f;
    if ([key isEqualToString:@"mineBeep"]) return kVolume * 0.52f;
    if ([key isEqualToString:@"gust"]) return 0.075f;
    if ([key isEqualToString:@"coast"] || [key isEqualToString:@"city"]) return 0.16f;
    if ([key isEqualToString:@"fire"]) return kVolume * 0.5f;
    if ([key isEqualToString:@"plop"]) return kVolume * 0.18f;
    if ([key isEqualToString:@"rope"] || [key isEqualToString:@"hook"] ||
        [key isEqualToString:@"release"]) return kVolume * 0.50f;
    if ([key isEqualToString:@"march"]) return kMusicVolume;
    if ([key isEqualToString:@"mortar"]) return kVolume * 0.501f; // -6 dB
    if ([key hasPrefix:@"pain"] || [key isEqualToString:@"smallBang"])
        return kVolume * 0.708f; // -3 dB
    if ([key isEqualToString:@"cry"]) return kVolume * 0.794f; // -2 dB
    return kVolume;
}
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
        if (!p.playing || [key isEqualToString:@"victory"] || [key isEqualToString:@"defeat"]) continue;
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

bool clip(const std::string& folder, const std::string& name, int loops, int impactTicks) {
    if (!kClips.count(name) || loops < -2 || loops > 0) return false;
    @autoreleasepool {
        NSString* key = [NSString stringWithUTF8String:name.c_str()];
        NSString* dir = [NSString stringWithUTF8String:folder.c_str()];
        if (!dir) return false;
        NSString* base = [dir stringByAppendingPathComponent:([key isEqualToString:@"plop"] ? @"splashSmall" : key)];
        NSString* path = [base stringByAppendingPathExtension:@"mp3"];
        if (![[NSFileManager defaultManager] isReadableFileAtPath:path])
            path = [base stringByAppendingPathExtension:@"wav"];
        if (loops != -2 && ![[NSFileManager defaultManager] isReadableFileAtPath:path]) return false;
        if (loops != -2) alive();
        // Plain captures: this file builds without ARC, and the block retains what it uses.
        dispatch_async(queue(), ^{
            @autoreleasepool {
                // Independent voices let successive shots and simultaneous fragments overlap.
                int voices = [key isEqualToString:@"smallBang"] ? 4 : 1;
                if (loops==0 && ![key isEqualToString:@"mortar"] && voices==1) voices=3;
                NSString* slot=key;
                if (loops==-2) {
                    [held() removeObject:key];
                    [players()[key] stop];
                    for(int i=1;i<4;i++) [players()[[key stringByAppendingFormat:@"-%d",i]] stop];
                    return;
                }
                for(int i=1;i<voices && players()[slot].playing;i++)
                    slot=[key stringByAppendingFormat:@"-%d",i];
                AVAudioPlayer* p = players()[slot];
                if (!p) {
                    p = [[[AVAudioPlayer alloc] initWithContentsOfURL:[NSURL fileURLWithPath:path] error:nil] autorelease];
                    if (!p) return;
                    players()[slot] = p;
                }
                watch();
                [p stop];
                p.numberOfLoops = loops;
                if ([key isEqualToString:@"mortar"]) {
                    double remaining=std::clamp(impactTicks,1,40)/30.0;
                    p.currentTime=std::max(0.0,1.33-remaining);
                    p.volume=0;
                    [p play];
                    [p setVolume:clipVolume(key) fadeDuration:std::max(0.01,remaining-0.08)];
                } else {
                    p.currentTime=0;
                    const bool ambient = loops == -1 && ([key isEqualToString:@"city"] ||
                        [key isEqualToString:@"coast"] || [key isEqualToString:@"gust"]);
                    p.volume=ambient ? 0 : clipVolume(key);
                    [p play];
                    if ([key isEqualToString:@"kamikaze"])
                        [p setVolume:clipVolume(key)*0.80f fadeDuration:std::clamp(impactTicks,1,151)/30.0];
                    else if (ambient) [p setVolume:clipVolume(key) fadeDuration:2.5];
                }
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
