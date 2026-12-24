// The line's threads in real time: a slow or failing Delivery never holds up the game.
#include "coo_d_etat_host.h"
#include "duel.h"
#include <atomic>
#include <cstdio>
#include <mutex>
using namespace coo_d_etat;
using nlohmann::json;
using Clock = std::chrono::steady_clock;

static int fails = 0;
static void check(bool ok, const std::string& what) { if (!ok) fails++; printf("%s  %s\n", ok ? "ok  " : "FAIL", what.c_str()); fflush(stdout); }
static double msSince(Clock::time_point t) { return std::chrono::duration<double, std::milli>(Clock::now() - t).count(); }
static void nap(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

static std::recursive_mutex wire;           // the loopback is made for one thread
struct Trouble { std::atomic<int> sendMs{0}, historyMs{0}, refuse{0}, lose{0}, sent{0}, gone{0}; };
struct Slow final : gk::mp::Net {
    std::unique_ptr<gk::mp::Net> to; Trouble& t; std::atomic<int> n{0};
    Slow(std::unique_ptr<gk::mp::Net> x, Trouble& y) : to(std::move(x)), t(y) {}
    ~Slow() override { std::lock_guard<std::recursive_mutex> l(wire); to.reset(); t.gone++; }
    void subscribe(const std::string& topic, OnMessage on) override { std::lock_guard<std::recursive_mutex> l(wire); to->subscribe(topic, std::move(on)); }
    bool send(const std::string& topic, const std::string& bytes, std::string& why) override {
        nap(t.sendMs);
        if (t.refuse > 0) { t.refuse--; why = "Delivery is offline"; return false; }
        const int id = ++n;
        why = "m" + std::to_string(id);
        t.sent++;
        if (t.lose > 0) { t.lose--; why = "lost"; return true; }
        std::string ignore;
        std::lock_guard<std::recursive_mutex> l(wire);
        return to->send(topic, bytes, ignore);
    }
    bool history(const std::string& topic, int64_t since, OnMessage on) override {
        nap(t.historyMs);
        std::lock_guard<std::recursive_mutex> l(wire);
        return to->history(topic, since, std::move(on));
    }
};

int main() {
    auto hub = std::make_shared<gk::mp::LoopbackHub>();
    auto deliver = [&] { std::lock_guard<std::recursive_mutex> l(wire); hub->deliver(); };
    Trouble a, b;
    auto outcome = [](const std::string& id) { return id == "lost" ? "failed: no peers" : "sent"; };
    auto host = makeHost({}, {}, {}, [&] { return std::unique_ptr<gk::mp::Net>(std::make_unique<Slow>(gk::mp::loopback(hub), a)); }, outcome);
    auto guest = makeHost({}, {}, {}, [&] { return std::unique_ptr<gk::mp::Net>(std::make_unique<Slow>(gk::mp::loopback(hub), b)); }, outcome);
    const std::string setup = R"("setup":{"teamSize":1,"turnSeconds":10,"env":2,"crates":false,"wind":false})";
    std::string id, other;
    json x, y;
    double worst = 0;
    auto run = [&](int ms, const std::function<bool()>& until) {
        const auto from = Clock::now();
        while (msSince(from) < ms && !until()) {
            deliver();
            for (int i = 0; i < 2; i++) {
                const auto t = Clock::now();
                (i ? y : x) = json::parse((i ? guest : host)->frame(i ? other : id, i ? "{}" : R"({"done":true})"));
                worst = std::max(worst, msSince(t));
            }
            nap(5);
        }
        return until();
    };

    // Two sends refused, then one that Delivery took and lost: the match still starts, in seconds.
    a.refuse = 2;
    b.lose = 1;
    const auto opened = json::parse(host->newGame(R"({"practice":true,"duel":"host",)" + setup + "}"));
    id = opened["gameId"];
    const std::string invite = opened["invite"];
    other = json::parse(guest->newGame(json{{"practice", true}, {"duel", "join"}, {"invite", invite}}.dump()))["gameId"];
    const auto t0 = Clock::now();
    const bool started = run(15000, [&] { return !x.is_null() && x["waiting"] == "" && y["waiting"] == ""; });
    check(started, "refused and lost messages go out again: started after " + std::to_string((int)msSince(t0)) + " ms");

    // Every send takes 2 s, every Store query 4 s.
    a.sendMs = b.sendMs = 2000;
    a.historyMs = b.historyMs = 4000;
    worst = 0;
    const bool on = run(25000, [&] { return y["stats"]["turns"] >= 2 && y["tick"] > 60; });
    check(on, "the turn arrives at the other side");
    check(worst < 100, "no frame waits for the network: worst " + std::to_string(worst).substr(0, 5) + " ms");

    // The guest wants a rematch before the host has thought about it.
    a.sendMs = b.sendMs = a.historyMs = b.historyMs = 0;
    const auto t1 = Clock::now();
    host->call("abandon", {id});
    check(msSince(t1) < 100, "leaving takes " + std::to_string(msSince(t1)).substr(0, 5) + " ms");
    check(run(12000, [&] { return y["over"] == true; }) && y["won"] == true, "the goodbye gets out");
    auto ask = [&](gk::Host& h, const std::string& game, const char* want) { return json::parse(static_cast<MatchHost&>(h).call("rematch", {game, want})); };
    check(json::parse(guest->newGame(R"({"practice":true,"duel":"rematch"})"))["ok"] == false, "no rematch before the host has opened one");
    ask(*guest, other, "ask");
    json h = json::object(), g = json::object();
    for (int i = 0; i < 400 && !h.value("wanted", false); i++) { deliver(); nap(5); h = ask(*host, id, ""); }
    check(h["wanted"] == true && h["asked"] == false, "the host sees who asks");
    id = json::parse(host->newGame(R"({"practice":true,"duel":"rematch"})")).value("gameId", "");
    for (int i = 0; i < 400 && g.value("offer", "").empty(); i++) { deliver(); nap(5); g = ask(*guest, other, ""); }
    const auto joined = json::parse(guest->newGame(R"({"practice":true,"duel":"rematch"})"));
    other = joined.value("gameId", "");
    x = y = json();
    check(joined["ok"] == true && joined["side"] == 1 && joined["params"]["turnSeconds"] == 10, "a rematch needs no new invite and keeps the settings");
    check(run(15000, [&] { return x["waiting"] == "" && y["waiting"] == ""; }), "and it starts");

    a.sendMs = b.sendMs = 2000;
    a.historyMs = b.historyMs = 4000;
    const auto t4 = Clock::now();
    host->call("abandon", {id});
    const auto t2 = Clock::now();
    const bool again = json::parse(host->newGame(R"({"practice":true,"duel":"local"})"))["ok"];
    check(again && msSince(t4) < 300, "the next match starts after " + std::to_string(msSince(t2)).substr(0, 5) + " ms");
    const auto t3 = Clock::now();
    while (msSince(t3) < 12000 && y["over"] != true) { deliver(); y = json::parse(guest->frame(other, "{}")); nap(5); }
    check(y["over"] == true && y["won"] == true, "a goodbye gets out while the next match is on");
    // The module goes while a goodbye is still on its way out.
    static_cast<MatchHost&>(*guest).newGame(json{{"practice", true}, {"duel", "join"}, {"invite", invite}}.dump());
    for (int i = 0; i < 20; i++) { deliver(); nap(5); }
    const auto t5 = Clock::now();
    host.reset();
    guest.reset();
    check(msSince(t5) < 200, "unloading takes " + std::to_string((int)msSince(t5)) + " ms while a send takes 2 s");
    check(duel::Busy::wait(12000) && a.gone == 2 && b.gone == 3, "nothing is left running");
    printf(fails ? "%d FAILED\n" : "threads: ok\n", fails);
    return fails ? 1 : 0;
}
