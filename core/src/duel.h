#pragma once
#include "coo_d_etat.h"
#include "board.h"
#include <sodium.h>
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <thread>
#include <deque>
#include <cstring>

namespace coo_d_etat {

// Unranked matches never enter the claim or score pipeline. The player whose
// turn it is publishes a cumulative list of inputs. A lost update is repaired
// by the next one. The other side advances only by replaying those inputs.
// The other side waits for the finished turn and replays it as one recording at
// 1.5x speed: smooth playback however late the updates arrive, and no need to
// publish on every shot.
class Duel {
    using Json=nlohmann::json;
    using Bytes=std::vector<unsigned char>;
    using Clock=std::chrono::steady_clock;
    // Reserved control packet, outside the valid turn range.
    static constexpr int leaveTurn=27001;
    struct Packet {
        int turn=0;
        std::vector<int> keys;
        uint32_t hash=0;
        bool complete=false; // the turn has ended: the recording is whole
    };
    struct Mail {
        std::mutex mu;
        std::condition_variable wake;
        bool active=false, finalPending=false;
        bool stopping=false, connected=false, changed=true, leaving=false, peerLeft=false;
        Clock::time_point heard{}, expiry=Clock::now()+std::chrono::minutes(2);
        Packet tx,rx;
        uint64_t sent=0, received=0, acknowledged=0;
        uint64_t replySeq=0; // our first packet that answered the other side's
        Clock::time_point confirmedAt{};
        std::string status="Connecting to Logos Delivery";
        std::array<unsigned char,32> key{};
        int side=0;
        std::string topic;

        // Packets travel as text. Delivery can hand a payload back as a string, and bytes that are
        // not valid UTF-8 are altered on the way. A sealed box is random-looking bytes, so almost
        // every packet was altered, failed to open and was dropped without a word. Base64 (URL-safe,
        // no padding) after a two-letter tag only uses characters that pass through unchanged.
        static constexpr char textTag[2]={'C','2'};
        Bytes encode(const Packet& p,uint64_t seq,uint64_t ack) const {
            auto body=Json::to_cbor(Json::array({side,p.turn,p.hash,p.keys,seq,ack,p.complete}));
            Bytes wire(crypto_secretbox_NONCEBYTES+crypto_secretbox_MACBYTES+body.size());
            randombytes_buf(wire.data(),crypto_secretbox_NONCEBYTES);
            crypto_secretbox_easy(wire.data()+crypto_secretbox_NONCEBYTES,body.data(),body.size(),wire.data(),key.data());
            const int variant=sodium_base64_VARIANT_URLSAFE_NO_PADDING;
            std::string text(sodium_base64_ENCODED_LEN(wire.size(),variant),'\0');
            sodium_bin2base64(text.data(),text.size(),wire.data(),wire.size(),variant);
            text.resize(std::strlen(text.c_str()));
            Bytes out(textTag,textTag+2);
            out.insert(out.end(),text.begin(),text.end());
            return out;
        }
        void receive(const Bytes& packet){
            if(packet.size()<3 || packet[0]!=textTag[0] || packet[1]!=textTag[1] || packet.size()>3+16384*4/3)return;
            Bytes wire(packet.size());
            size_t len=0;
            if(sodium_base642bin(wire.data(),wire.size(),reinterpret_cast<const char*>(packet.data())+2,packet.size()-2,
                                 nullptr,&len,nullptr,sodium_base64_VARIANT_URLSAFE_NO_PADDING))return;
            wire.resize(len);
            constexpr size_t prefix=crypto_secretbox_NONCEBYTES+crypto_secretbox_MACBYTES;
            if(wire.size()<=prefix || wire.size()>16384)return;
            Bytes body(wire.size()-prefix);
            if(crypto_secretbox_open_easy(body.data(),wire.data()+crypto_secretbox_NONCEBYTES,
                    wire.size()-crypto_secretbox_NONCEBYTES,wire.data(),key.data()))return;
            auto j=Json::from_cbor(body,true,false);
            if(!j.is_array() || j.size()!=7 || !j[6].is_boolean() || !j[4].is_number_unsigned() || !j[5].is_number_unsigned() || j[0]!=1-side || !j[1].is_number_unsigned() ||
               j[1]>leaveTurn || !j[2].is_number_unsigned() || !j[3].is_array() || j[3].size()>4096)return;
            Packet incoming;
            incoming.turn=j[1].get<int>();
            incoming.hash=j[2].get<uint32_t>();
            incoming.complete=j[6].get<bool>();
            for(const auto& k:j[3]){
                if(!k.is_number_unsigned() || k>=kDropBase+2*kW+int(Weapon::Count))return;
                incoming.keys.push_back(k.get<int>());
            }
            std::lock_guard<std::mutex> l(mu);
            if(incoming.turn==leaveTurn){
                if(connected && incoming.keys.empty() && !incoming.hash)peerLeft=true;
                return;
            }
            if(peerLeft || incoming.turn<rx.turn || incoming.turn>tx.turn+1)return;
            if(incoming.turn==rx.turn && incoming.keys.size()<rx.keys.size())return;
            if(incoming.turn==rx.turn && !std::equal(rx.keys.begin(),rx.keys.end(),incoming.keys.begin()))return;
            if(incoming.turn==rx.turn && rx.complete)incoming.complete=true;
            auto seq=j[4].get<uint64_t>(), ack=j[5].get<uint64_t>();
            if(seq<=received || ack>sent)return;
            if(!connected || (!acknowledged && ack)){
                changed=true;
                wake.notify_one();
            }
            received=seq;
            if(ack>acknowledged){
                acknowledged=ack;
                confirmedAt=Clock::now();
            }
            rx=std::move(incoming);
            heard=Clock::now();
            connected=true;
        }
    };
    std::shared_ptr<Mail> mail=std::make_shared<Mail>();
    std::thread worker;
    std::mutex gameMutex;
    std::unique_ptr<CooDEtatGame> match;
    int side=0;
    bool shared=false;
    size_t consumed=0;
    unsigned replayFrame=0;
    std::string fault;

    static void run(std::shared_ptr<Mail> m,std::unique_ptr<gk::ScoreTransport> link){
        std::weak_ptr<Mail> weak=m;
        bool up=false;
        auto retry=Clock::time_point{};
        using namespace std::chrono_literals;
        // Share the rolling allowance across consecutive rooms in this process.
        static std::mutex budgetLock;
        static std::deque<Clock::time_point> attempts;
        Clock::time_point last{},lastRepair{};
        int lastTurn=-1;
        uint64_t finalSeq=0;
        while(true){
            std::string status;
            if(!up)up=link->up(m->topic,[weak](const std::string&,Bytes b){
                if(auto ptr=weak.lock())ptr->receive(b);
            },status);
            Packet packet;
            uint64_t seq,ack;
            bool repair=false;
            {
                std::lock_guard<std::mutex> l(m->mu);
                if(m->peerLeft || Clock::now()>=m->expiry || (m->stopping && !m->leaving))return;
                packet=m->leaving ? Packet{leaveTurn,{},0} : m->tx;
                ack=m->received;
                auto now=Clock::now();
                if(finalSeq && (m->acknowledged>=finalSeq || !m->finalPending)){
                    m->finalPending=false;
                    finalSeq=0;
                }
                if(up && !m->leaving){
                    if(!retry.time_since_epoch().count() || (!m->side && !ack))
                        retry=now+(m->side?12s:23s);
                    if(m->acknowledged)
                        retry=std::min(m->heard+(m->side?24s:34s),m->confirmedAt+(m->side?42s:52s));
                    if(m->confirmedAt>lastRepair)lastRepair={};
                    if(lastRepair.time_since_epoch().count())retry=std::max(retry,lastRepair+35s);
                    if(now>=retry){
                        repair=true;
                        lastRepair=now;
                        retry=now+35s;
                    }
                }
                if(m->active && packet.turn!=lastTurn){lastTurn=packet.turn;last=now;}
                // Quick retries until both sides know the other heard them: a lost handshake packet
                // costs 3 s, not a full routine interval. A host waiting for someone to join keeps
                // a slow pace so the wait costs little.
                const bool handshake=!m->acknowledged || !m->replySeq || m->acknowledged<m->replySeq;
                auto interval=handshake ? (m->connected||m->side?3s:8s)
                              : (m->finalPending ? 5s : m->active ? 7s : 18s);
                bool publish=up && !repair && (m->changed || now-last>=interval);
                if(publish){
                    std::lock_guard<std::mutex> guard(budgetLock);
                    while(!attempts.empty() && now-attempts.front()>=600s)attempts.pop_front();
                    const bool essential=m->finalPending || m->leaving || !m->acknowledged;
                    if(attempts.size()>=100 || (!essential && attempts.size()>=80 &&
                       (attempts.size()>=95 || now-last<18s)))publish=false;
                    if(publish){
                        attempts.push_back(now);
                        last=now;
                        seq=++m->sent;
                        if(ack && !m->replySeq)m->replySeq=seq;
                        if(m->finalPending && !finalSeq)finalSeq=seq;
                    }
                }
                if(!publish && !repair)seq=0;
                m->changed=false;
            }
            if(repair){
                link->reconnect();
                up=false;
                status="Reconnecting to Logos Delivery…";
            }else if(up && seq){
                std::string why;
                if(!link->send(m->topic,m->encode(packet,seq,ack),why)){
                    status="Delivery unavailable. Retrying…";
                }else if(ack)status="Checking the return connection…";
                else status=m->side?"Waiting for a reply from the host…":"Waiting for a player to join…";
            }
            if(packet.turn==leaveTurn)return;
            std::unique_lock<std::mutex> l(m->mu);
            if(!status.empty())m->status=status;
            m->wake.wait_for(l,std::chrono::milliseconds(100),[&]{return m->stopping || m->changed;});
            if((m->stopping && !m->leaving) || m->peerLeft || Clock::now()>=m->expiry)return;
        }
    }
    bool done() const {return match->over() || match->phase()==Phase::VictoryDigest;}
    void advance(int input){
        auto error=match->step(input,{});
        if(!error.empty())fault=error;
    }
public:
    std::string id,invite,seed;
    ~Duel(){
        if(!worker.joinable())return;
        {std::lock_guard<std::mutex> l(mail->mu);mail->stopping=true;}
        mail->wake.notify_all();
        // Never wait for the network thread here: it may be inside a Delivery call that takes
        // seconds, and this runs on the module's thread. It owns its link and shares the mailbox,
        // so it finishes (and sends a pending leave) on its own.
        worker.detach();
    }
    void leave(){
        if(shared)return;
        std::lock_guard<std::mutex> guard(gameMutex);
        std::lock_guard<std::mutex> l(mail->mu);
        if(!done() && mail->connected && !mail->peerLeft){
            mail->leaving=true;
            mail->changed=true;
            mail->wake.notify_one();
        }
    }
    const CooDEtatGame& game() const {return *match;}
    Json start(const std::string& mode,const std::string& code,Params params,
               const std::function<std::unique_ptr<gk::ScoreTransport>()>& transport){
        shared=mode=="local";
        side=mode=="join"?1:0;
        std::array<unsigned char,21> data{};
        data[0]=spec().rulesVersion ^ 0xC0; // Text packets (0x80 was the binary protocol)
        data[1]=params.playerPigeons;data[2]=params.turnSeconds;data[3]=params.env+1;
        data[4]=params.weather*4+params.wind+2*params.crates;
        randombytes_buf(data.data()+5,16);
        if(side){
            if(code.size()!=2*data.size() || sodium_hex2bin(data.data(),data.size(),code.c_str(),code.size(),nullptr,nullptr,nullptr) ||
               data[0]!=(spec().rulesVersion ^ 0xC0) || !data[1] || data[1]>6 || data[2]<10 || data[2]>60 || data[3]>3 || data[4]>=8)
                return {{"ok",false},{"error","Check the invite and game version."}};
        }
        params.pvp=true;
        params.playerPigeons=params.enemyPigeons=data[1];
        params.turnSeconds=data[2];params.env=int(data[3])-1;
        params.weather=data[4]/4;params.wind=data[4]&1;params.crates=data[4]&2;
        invite=gk::toHex(data.data(),data.size());
        crypto_generichash(mail->key.data(),32,data.data(),data.size(),nullptr,0);
        unsigned char digest[32];
        crypto_generichash(digest,32,mail->key.data(),32,nullptr,0);
        seed=gk::toHex(digest,32);
        id="duel-"+seed.substr(0,24);
        match=std::make_unique<CooDEtatGame>(seed,params);
        if(!shared){
            auto link=transport?transport():nullptr;
            if(!link)return {{"ok",false},{"error","Logos Delivery unavailable"}};
            mail->side=side;
            mail->topic="/gk-coo-d-etat/1/"+id+"/proto";
            worker=std::thread(run,mail,std::move(link));
        }
        return {{"ok",true},{"gameId",id},{"params",params.toJson()},{"duel",mode},{"side",side},
                {"nameSeed",seed.substr(0,7)},{"claimable",false},{"invite",mode=="host"?invite:""}};
    }
    Json frame(int input,const gk::HostConfig& cfg){
        std::lock_guard<std::mutex> lock(gameMutex);
        auto& g=*match;
        std::string waiting;
        bool rivalPlaying=false;
        if(!done() && fault.empty()){
            if(shared)advance(input);
            else{
                std::lock_guard<std::mutex> l(mail->mu);
                mail->expiry=Clock::now()+std::chrono::minutes(2);
                if(mail->peerLeft)fault="The other player left the match. Return to the menu to start another.";
                else if(!mail->acknowledged)waiting=mail->status.empty()?"Connecting to Logos Delivery…":mail->status;
                else if(Clock::now()-mail->confirmedAt>std::chrono::seconds(85))
                    fault="Connection lost. Return to the menu to start another match.";
                else if(Clock::now()-mail->heard>std::chrono::seconds(30) || Clock::now()-mail->confirmedAt>std::chrono::seconds(40))waiting="Waiting for the other player to reconnect…";
                else if(g.activeTeam()==side){
                    auto& packet=mail->tx;
                    if(packet.turn!=g.turnsPlayed()){
                        packet={g.turnsPlayed(),{},0};
                        mail->finalPending=false;
                        mail->active=true;
                    }
                    mail->active=true;
                    advance(input);
                    packet.keys.push_back(input);
                    packet.hash=g.stateHash32();
                    if(done() || packet.turn!=g.turnsPlayed()){
                        packet.complete=true;
                        mail->active=false;
                        mail->finalPending=true;
                        mail->changed=true;
                    }
                    if(mail->changed)mail->wake.notify_one();
                }else{
                    auto& packet=mail->rx;
                    rivalPlaying=!(packet.turn==g.turnsPlayed() && (packet.complete || consumed>0));
                    if(!rivalPlaying){
                        // Replay the finished turn at 1.5x: two steps on every other frame.
                        int steps=1+int(++replayFrame%2==0);
                        for(int n=0;n<steps && consumed<packet.keys.size() && !done() && g.activeTeam()!=side;++n)
                            advance(packet.keys[consumed++]);
                        if(consumed==packet.keys.size() && packet.hash!=g.stateHash32())
                            fault="Replay mismatch. Leave and start a new match.";
                        if(g.activeTeam()==side || g.turnsPlayed()!=packet.turn)consumed=0;
                    }
                }
                if(done() || !fault.empty())mail->expiry=Clock::now()+std::chrono::seconds(10);
            }
        }
        const bool firstWon=g.won() || g.phase()==Phase::VictoryDigest;
        const bool secondWon=g.why()=="defeated";
        Json out={{"ok",true},{"tick",g.tick()},{"seconds",g.tick()/kTickHz},{"over",done()},
                  {"won",shared?(firstWon||secondWon):(side?secondWon:firstWon)},{"winner",firstWon?0:secondWon?1:-1},
                  {"why",g.why()},{"closed",!fault.empty()},{"rivalPlaying",rivalPlaying && fault.empty() && waiting.empty()},{"waiting",fault.empty()?waiting:fault},{"check",{{"state","done"}}}};
        cfg.picture(g,out);
        return out;
    }
};
}
