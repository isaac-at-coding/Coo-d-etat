#pragma once
// What sits between gk::mp and the network in an online match.
//  - Sealed: every message is encrypted with a secret that travels only in the invite. The room's topic is
//    public, so without this anybody listening could read the match, take the free seat or flood the room.
//  - Off the caller's thread: a send can take Delivery seconds (a proof, a node that reconnects). It waits
//    here in order and is tried again until the network takes it, while the game goes on.
//  - look() asks the Store for what live delivery missed. A Store query is not a message: it costs no RLN.
//  - Notes between the two players that aren't moves of the match, signed with the same keys: a rematch.
//  - Bounded: oversized messages are dropped before anybody parses them, and a room holds kMaxKept at most.
#include "game.h"
#include "record.h"
#include "mp.h"
#include <dlfcn.h>
#include <sodium.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <utility>

namespace coo_d_etat::duel {

constexpr size_t kSecretBytes = 16;
constexpr size_t kSealBytes = crypto_secretbox_NONCEBYTES + crypto_secretbox_MACBYTES;
constexpr size_t kMaxKept = 1200;      // different messages taken into one room; a long match needs a few hundred
constexpr size_t kMaxUnsent = 64;

// Threads of matches that are over but still saying goodbye. Nobody waits for them: a send can take 30 s. They
// hold what they use, and this keeps the code they run in memory should the module be unloaded meanwhile.
inline void stayLoaded() {
    static const bool once = [] {
        Dl_info here{};
        if (::dladdr(reinterpret_cast<const void*>(&stayLoaded), &here) && here.dli_fname) ::dlopen(here.dli_fname, RTLD_LAZY | RTLD_NOLOAD | RTLD_NODELETE);
        return true;
    }();
    (void)once;
}
class Busy {
    struct Count { std::mutex m; std::condition_variable cv; int n = 0; };
    static Count& all() { static auto* c = new Count; return *c; }   // outlives every thread
public:
    Busy() { std::lock_guard<std::mutex> l(all().m); all().n++; }
    Busy(const Busy&) : Busy() {}
    ~Busy() { std::lock_guard<std::mutex> l(all().m); all().n--; all().cv.notify_all(); }
    static bool wait(int64_t ms) {
        std::unique_lock<std::mutex> l(all().m);
        return all().cv.wait_for(l, std::chrono::milliseconds(ms), [] { return all().n == 0; });
    }
};

// What went out in the last ten minutes. RLN counts every message, also one that is sent again.
class Sent {
    std::mutex m;
    std::deque<int64_t> at;
    static int64_t nowMs() {
        using namespace std::chrono;
        return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
    }
public:
    void add() { std::lock_guard<std::mutex> l(m); at.push_back(nowMs()); }
    int count() {
        std::lock_guard<std::mutex> l(m);
        const int64_t now = nowMs();
        while (!at.empty() && (now - at.front() > 600000 || at.front() > now + 1000)) at.pop_front();   // or the clock was set back
        return (int)at.size();
    }
};

struct Wire {
    std::mutex m;
    std::condition_variable cv;
    std::array<unsigned char, crypto_secretbox_KEYBYTES> key{};
    std::unique_ptr<gk::mp::Net> net;
    // Whether a message the network took got out: "" = not known, "sent", or what went wrong. Optional.
    std::function<std::string(const std::string& id)> outcome;
    std::string topic;
    gk::mp::Net::OnMessage on;
    bool threads = true, closing = false, looking = true;
    struct Out { std::string bytes, id; int64_t at = 0; int again = 0; };
    std::deque<Out> out, watched;          // not taken by the network yet; taken, not known to be out
    std::shared_ptr<Sent> sent = std::make_shared<Sent>();   // shared by all matches of this player
    std::string trouble;                   // why the first of them isn't out ("" = no trouble)
    int64_t lookSince = -1;                // a Store query asked for (-1 = none)
    std::set<std::string> kept;            // hashes of the messages let through
    std::string friendKey;                 // the other player's public key, once seated: whose notes count
    bool wanted = false;                   // they asked for a rematch, or
    std::string offer;                     // sent the invite to one
    int late = 0;                          // the turn of ours they stopped waiting for
    int64_t aheadMs = 0;                   // the other side's clock, when it is too far ahead to play with

    static int64_t steadyMs() {
        using namespace std::chrono;
        return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
    }

    std::string seal(const std::string& plain) const {
        std::string sealed(kSealBytes + plain.size(), '\0');
        auto* p = reinterpret_cast<unsigned char*>(sealed.data());
        randombytes_buf(p, crypto_secretbox_NONCEBYTES);
        crypto_secretbox_easy(p + crypto_secretbox_NONCEBYTES, reinterpret_cast<const unsigned char*>(plain.data()), plain.size(), p, key.data());
        return sealed;
    }
    bool open(const std::string& sealed, std::string& plain) const {
        if (sealed.size() <= kSealBytes || sealed.size() > kSealBytes + gk::mp::kMaxBytes) return false;
        plain.resize(sealed.size() - kSealBytes);
        const auto* p = reinterpret_cast<const unsigned char*>(sealed.data());
        return crypto_secretbox_open_easy(reinterpret_cast<unsigned char*>(plain.data()), p + crypto_secretbox_NONCEBYTES,
                                          sealed.size() - crypto_secretbox_NONCEBYTES, p, key.data()) == 0;
    }
    static std::string noteText(const std::string& topic, const std::string& kind, const std::string& says) { return kind + "|" + topic + "|" + says; }
    // {"note":"rematch","invite":"" to ask | the invite,"sig"}, {"note":"late","invite":the turn,"sig"}. Under the lock.
    void read(const nlohmann::json& msg) {
        if ((msg["note"] != "rematch" && msg["note"] != "late") || !msg.contains("invite") || !msg["invite"].is_string() || !msg.contains("sig") || !msg["sig"].is_string()) return;
        const std::string kind = msg["note"], invite = msg["invite"], sig = msg["sig"];
        unsigned char s[crypto_sign_BYTES], pk[crypto_sign_PUBLICKEYBYTES];
        const std::string text = noteText(topic, kind, invite);
        if (friendKey.size() != 2 * sizeof pk || sig.size() != 2 * sizeof s || invite.size() > 512 ||
            sodium_hex2bin(s, sizeof s, sig.data(), sig.size(), nullptr, nullptr, nullptr) ||
            sodium_hex2bin(pk, sizeof pk, friendKey.data(), friendKey.size(), nullptr, nullptr, nullptr) ||
            crypto_sign_verify_detached(s, reinterpret_cast<const unsigned char*>(text.data()), text.size(), pk)) return;
        if (kind == "late") late = invite.empty() || invite.size() > 6 || invite.find_first_not_of("0123456789") != std::string::npos ? 0 : std::stoi(invite);
        else if (invite.empty()) wanted = true;
        else offer = invite;
    }
    // Off the network: only what was sealed with our secret gets on.
    void take(const std::string& sealed) {
        std::string plain;
        if (!open(sealed, plain)) return;
        const auto msg = nlohmann::json::parse(plain, nullptr, false);
        if (!msg.is_object()) return;
        gk::mp::Net::OnMessage pass;
        {
            std::lock_guard<std::mutex> l(m);
            if (closing) return;
            if (msg.contains("note")) { read(msg); return; }
            if (!gk::mp::Player::isNeed(msg)) {
                std::string h(16, '\0');
                crypto_generichash(reinterpret_cast<unsigned char*>(h.data()), h.size(), reinterpret_cast<const unsigned char*>(plain.data()), plain.size(), nullptr, 0);
                if (!kept.count(h)) {
                    if (kept.size() >= kMaxKept) return;
                    kept.insert(h);
                }
                if (msg.contains("when") && msg["when"].is_number_integer()) {
                    using namespace std::chrono;
                    const int64_t now = duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
                    // Another year is no clock that is wrong, and too large to count with.
                    const int64_t when = msg["when"].get<int64_t>(), year = 366LL * 24 * 3600 * 1000;
                    if (msg["when"].get<double>() > (double)(now + year) || when < 0) return;
                    aheadMs = when - now > gk::mp::kSkewMs ? when - now : 0;
                }
            }
            pass = on;
        }
        if (pass) pass(plain);
    }
};

// The Net handed to gk::mp. Without threads (tests in simulated time) everything passes straight through.
class Line final : public gk::mp::Net {
    std::shared_ptr<Wire> w;

    static void sendAll(std::shared_ptr<Wire> w) {
        int64_t closeBy = 0, waitMs = 1000;
        std::unique_lock<std::mutex> l(w->m);
        for (;;) {
            w->cv.wait_for(l, std::chrono::milliseconds(1000), [&] { return w->closing || !w->out.empty(); });
            if (w->closing && !closeBy) closeBy = Wire::steadyMs() + 20000;   // the goodbye still goes out
            if (w->closing && (w->out.empty() || Wire::steadyMs() > closeBy)) break;
            if (w->out.empty()) continue;
            Wire::Out o = w->out.front();
            l.unlock();
            std::string why;
            const bool ok = w->net->send(w->topic, o.bytes, why);
            l.lock();
            if (ok) {
                w->sent->add();
                w->out.pop_front();
                w->trouble.clear();
                waitMs = 1000;
                if (w->outcome && !why.empty() && o.again < 2) { o.id = why; o.at = Wire::steadyMs(); w->watched.push_back(std::move(o)); }
            } else {
                w->trouble = why.empty() ? "no answer" : why;
                const bool was = w->closing;
                w->cv.wait_for(l, std::chrono::milliseconds(waitMs), [&] { return w->closing != was; });
                waitMs = std::min<int64_t>(waitMs * 2, 5000);
            }
        }
        // The net goes here, not in one of its own callbacks: leaving a topic waits for those.
        w->cv.wait(l, [&] { return !w->looking; });
        auto net = std::move(w->net);
        l.unlock();
        net.reset();
    }
    static void lookAll(std::shared_ptr<Wire> w) {
        std::unique_lock<std::mutex> l(w->m);
        for (;;) {
            w->cv.wait_for(l, std::chrono::milliseconds(1000), [&] { return w->closing || w->lookSince >= 0; });
            if (w->closing) { w->looking = false; w->cv.notify_all(); return; }
            // Taken by the node, but it never got out: once more, instead of the minutes gk::mp would wait.
            while (!w->watched.empty() && Wire::steadyMs() - w->watched.front().at > 4000) {
                Wire::Out o = std::move(w->watched.front());
                w->watched.pop_front();
                l.unlock();
                const std::string said = w->outcome(o.id);
                l.lock();
                if (said.empty()) { if (Wire::steadyMs() - o.at < 60000) { w->watched.push_back(std::move(o)); break; } }
                else if (said != "sent" && w->out.size() < kMaxUnsent) { o.again++; w->out.push_back(std::move(o)); w->cv.notify_all(); }
            }
            if (w->lookSince < 0) continue;
            const int64_t since = std::exchange(w->lookSince, -1);
            l.unlock();
            std::weak_ptr<Wire> back = w;
            w->net->history(w->topic, since, [back](const std::string& b) { if (auto x = back.lock()) x->take(b); });
            l.lock();
        }
    }

public:
    Line(std::unique_ptr<gk::mp::Net> net, const std::array<unsigned char, crypto_secretbox_KEYBYTES>& key, bool threads,
         std::function<std::string(const std::string&)> outcome = {}) : w(std::make_shared<Wire>()) {
        w->net = std::move(net);
        w->key = key;
        w->threads = threads;
        w->outcome = std::move(outcome);
        if (!threads) return;
        // They end soon after this object does.
        stayLoaded();
        std::thread([w = w, busy = Busy()]() mutable { sendAll(std::move(w)); }).detach();
        std::thread([w = w, busy = Busy()]() mutable { lookAll(std::move(w)); }).detach();
    }
    ~Line() override {
        std::lock_guard<std::mutex> l(w->m);
        w->closing = true;
        w->on = {};
        w->cv.notify_all();
    }
    std::shared_ptr<Wire> wire() const { return w; }

    void subscribe(const std::string& topic, OnMessage on) override {
        { std::lock_guard<std::mutex> l(w->m); w->topic = topic; w->on = std::move(on); }
        std::weak_ptr<Wire> back = w;
        w->net->subscribe(topic, [back](const std::string& b) { if (auto x = back.lock()) x->take(b); });
    }
    bool send(const std::string& topic, const std::string& bytes, std::string& why) override {
        if (!w->threads) { const bool ok = w->net->send(topic, w->seal(bytes), why); if (ok) w->sent->add(); return ok; }
        std::lock_guard<std::mutex> l(w->m);
        if (w->out.size() >= kMaxUnsent) { why = "too many messages are waiting"; return false; }
        w->out.push_back({w->seal(bytes), "", 0, 0});
        w->cv.notify_all();
        return true;
    }
    bool history(const std::string& topic, int64_t sinceMs, OnMessage) override {
        std::weak_ptr<Wire> back = w;
        return w->net->history(topic, sinceMs, [back](const std::string& b) { if (auto x = back.lock()) x->take(b); });
    }
};

// Ask the Store for everything since then, on the line's own thread. One question at a time.
inline void look(const std::shared_ptr<Wire>& w, int64_t sinceMs) {
    if (!w->threads) {
        std::weak_ptr<Wire> back = w;
        w->net->history(w->topic, sinceMs, [back](const std::string& b) { if (auto x = back.lock()) x->take(b); });
        return;
    }
    std::lock_guard<std::mutex> l(w->m);
    w->lookSince = w->lookSince < 0 ? sinceMs : std::min(w->lookSince, sinceMs);
    w->cv.notify_all();
}

// Tells the other player something the match's own messages can't. One message. "rematch": asks for one, or brings the
// invite to it. "late": we don't wait for that turn any longer.
inline void note(const std::shared_ptr<Wire>& w, const gk::mp::Key& key, const std::string& kind, const std::string& invite) {
    unsigned char s[crypto_sign_BYTES];
    std::unique_lock<std::mutex> l(w->m);
    const std::string text = Wire::noteText(w->topic, kind, invite);
    crypto_sign_detached(s, nullptr, reinterpret_cast<const unsigned char*>(text.data()), text.size(), key.sk.data());
    std::string bytes = w->seal(nlohmann::json{{"note", kind}, {"invite", invite}, {"sig", gk::toHex(s, sizeof s)}}.dump()), why;
    if (w->threads) { w->out.push_back({std::move(bytes), "", 0, 0}); w->cv.notify_all(); return; }
    l.unlock();
    if (w->net->send(w->topic, bytes, why)) w->sent->add();
}

// Our messages of the last ten minutes, with those that wait for the network.
inline int spent(const std::shared_ptr<Wire>& w) {
    std::lock_guard<std::mutex> l(w->m);
    return (int)w->out.size() + w->sent->count();
}

inline int late(const std::shared_ptr<Wire>& w) { std::lock_guard<std::mutex> l(w->m); return w->late; }

// Why our last message isn't out yet ("" = it is), and by how much the other clock is ahead (0 = fine).
inline std::string trouble(const std::shared_ptr<Wire>& w, int64_t& aheadMs) {
    std::lock_guard<std::mutex> l(w->m);
    aheadMs = w->aheadMs;
    return w->trouble;
}

inline std::array<unsigned char, crypto_secretbox_KEYBYTES> lineKey(const unsigned char* secret) {
    std::array<unsigned char, crypto_secretbox_KEYBYTES> k;
    crypto_generichash(k.data(), k.size(), secret, kSecretBytes, nullptr, 0);
    return k;
}

}  // namespace coo_d_etat::duel
