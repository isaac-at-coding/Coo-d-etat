// Two independent QML engines and game hosts on a private GameKit bus.
#include <QGuiApplication>
#include <QQuickView>
#include <QQuickItem>
#include <QQmlContext>
#include <QQmlExpression>
#include <QTimer>
#include <QJSValue>
#include "coo_d_etat_host.h"
#include "mp.h"

struct Bridge:QObject{
    Q_OBJECT
public:
    std::unique_ptr<coo_d_etat::MatchHost> host;
    int submits=0;
    QJSValue reply;
    void respond(QString state){
        auto cb=reply;reply=QJSValue{};
        cb.call({QString("{\"ok\":true,\"state\":\"%1\"}").arg(state)});
    }
    // Online matches run on gk::mp; both hosts share one loopback hub, pumped on this (the only) thread.
    explicit Bridge(std::shared_ptr<gk::mp::LoopbackHub> hub)
        :host(coo_d_etat::makeHost({},{},{},[hub]{return gk::mp::loopback(hub);})){}
    Q_INVOKABLE void callModuleAsync(QString,QString method,QVariantList args,QJSValue cb,int){
        if(method=="claim" || method=="claimStatus"){
            if(method=="claim")++submits;
            reply=cb;
            return;
        }
        std::vector<std::string> a;
        for(const auto& x:args)a.push_back(x.toString().toStdString());
        auto result=QString::fromStdString(host->call(method.toStdString(),a));
        QTimer::singleShot(1,this,[cb,result]()mutable{cb.call({result});});
    }
};
static QVariant evaluate(QQuickView& view,QString js){
    QQmlExpression e(qmlContext(view.rootObject()),view.rootObject(),js);
    auto v=e.evaluate();
    if(e.hasError())qFatal("%s",qPrintable(e.error().toString()));
    return v;
}
int main(int argc,char** argv){
    QGuiApplication app(argc,argv);
    auto hub=std::make_shared<gk::mp::LoopbackHub>();
    Bridge a(hub),b(hub);
    QTimer pump;
    QObject::connect(&pump,&QTimer::timeout,[hub]{hub->deliver();});
    pump.start(5);
    QQuickView left,right;
    for(auto v:{&left,&right}){
        v->rootContext()->setContextProperty("logos",v==&left?&a:&b);
        v->setSource(QUrl::fromLocalFile(argv[1]));
        if(!v->rootObject())return 2;
        v->show();
        evaluate(*v,"audioAvailable=false");
        if(!qEnvironmentVariableIsSet("COO_TEST_CLAIMS"))
            evaluate(*v,qEnvironmentVariableIsSet("COO_TEST_SOLO")?"configure(true)":"configure(false)");
    }
    if(qEnvironmentVariableIsSet("COO_TEST_CLAIMS")){
        auto run=[&](const QString& expression){return evaluate(left,expression).toBool();};
        run("screen='over';lastPractice=false;info={gameId:'first',claimable:true};"
            "fr={won:true,over:true,claimBytes:3584,maxClaimBytes:3584,check:{state:'done',result:{ok:true}}}");
        if(!run("claimEligible"))return 11;
        run("fr=Object.assign({},fr,{claimBytes:3585});claimMembership()");
        if(a.submits || run("claimEligible"))return 12;
        run("fr=Object.assign({},fr,{claimBytes:3584});lastPractice=true;claimMembership()");
        run("lastPractice=false;info={gameId:'first',claimable:true,duel:'host'};claimMembership()");
        run("info={gameId:'first',claimable:true};fr=Object.assign({},fr,{won:false});claimMembership()");
        if(a.submits)return 13;
        run("fr=Object.assign({},fr,{won:true});claimMembership();claimMembership()");
        if(a.submits!=1)return 14;
        a.respond("failed");
        run("claimMembership()");
        if(a.submits!=2)return 15;
        a.respond("pending");
        run("requestClaimStatus(false)");
        a.respond("active");
        run("claimMembership()");
        if(a.submits!=2 || !run("claimSt.state==='active'"))return 16;
        run("claimSt={state:'pending'};requestClaimStatus(false);matchSerial++;info={gameId:'second'};claimSt={state:''}");
        a.respond("active");
        if(!run("claimSt.state===''"))return 17;
        qInfo()<<"Claim size, eligibility, duplicate, retry, confirmation and delayed reply tests passed";
        return 0;
    }
    auto key=[](QQuickView& v,int k){
        QKeyEvent press(QEvent::KeyPress,k,Qt::NoModifier);
        QGuiApplication::sendEvent(&v,&press);
    };
    auto click=[](QQuickView& v,int x,int y){
        QPointF xy(x,y);
        for(auto kind:{QEvent::MouseButtonPress,QEvent::MouseButtonRelease}){
            QMouseEvent e(kind,xy,xy,Qt::LeftButton,kind==QEvent::MouseButtonPress?Qt::LeftButton:Qt::NoButton,Qt::NoModifier);
            QGuiApplication::sendEvent(&v,&e);
        }
    };
    if(qEnvironmentVariableIsSet("COO_TEST_STRIKE")){
        evaluate(left,"configure(true)");
        QTimer monitor;
        bool aimed=false, held=false;
        QObject::connect(&monitor,&QTimer::timeout,[&]{
            if(!evaluate(left,"!!fr && screen==='play'").toBool())return;
            if(!aimed && evaluate(left,"myTurn").toBool()){
                evaluate(left,"choose(5)");
                aimed=true;
            }
            if(evaluate(left,"targeting").toBool())evaluate(left,"dropX=576");
            if(evaluate(left,"fr.airdrops?.length && fr.airdrops[0].x<200 && cameraFocusX()===576").toBool())held=true;
            if(evaluate(left,"st.phase===4").toBool()){
                bool back=evaluate(left,"cameraFocusX()===fr.pigeons[st.activePigeon].x && st.turnTicks<=45").toBool();
                qInfo()<<"Held strike target and returned to shooter"<<held<<back;
                app.exit(held && back?0:25);
            }
        });
        monitor.start(15);
        QTimer::singleShot(15000,[&]{app.exit(26);});
        return app.exec();
    }
    if(qEnvironmentVariableIsSet("COO_TEST_SOLO")){
        QTimer::singleShot(200,[&]{
            evaluate(left,"showFps=true");
        });
        QTimer::singleShot(2000,[&]{
            qInfo()<<evaluate(left,"JSON.stringify([screen,lastDuel,fr?.tick,fr?.pigeons?.length,displayFps,message])");
            app.exit(evaluate(left,"screen==='play' && lastDuel==='' && displayFps>0 && fr.tick>0 && lastPractice && !configuring && fr.pigeons.length===6 && lastSetup.env===-1").toBool()?0:19);
        });
        return app.exec();
    }
    QTimer::singleShot(200,[&]{
        click(left,657,176);click(left,590,631);
    });
    QTimer::singleShot(800,[&]{
        qInfo()<<evaluate(left,"JSON.stringify([screen,configuring,message,width,height,info?.duel])");
        auto invite=evaluate(left,"info?.invite").toString();
        if(invite.size()!=74)return app.exit(3);
        click(right,747,176);
        auto input=right.activeFocusItem();
        if(!input || !input->setProperty("text",invite))return app.exit(4);
        key(right,Qt::Key_Return);
    });
    int fired=0;
    bool sawCountdown=false, sawPreview=false;
    QTimer poll;
    QObject::connect(&poll,&QTimer::timeout,[&]{
        if(!evaluate(right,"!!fr").toBool())return;
        if(evaluate(left,"info.gameId").toString()!=evaluate(right,"info.gameId").toString())return app.exit(5);
        // Hold the opening shot so the spectator sees both local time and a partial turn.
        if(evaluate(left,"myTurn && st.turns===1 && fr.tick<175").toBool()){
            if(evaluate(right,"rivalTurn && rivalSeconds>0 && rivalSeconds<20 && sceneTick>20 && fr.tick===0").toBool()) sawCountdown=true;
            if(evaluate(right,"rivalTurn && fr.tick>0 && st.turns===1").toBool()) sawPreview=true;
            return;
        }
        for(auto v:{&left,&right}){
            if(evaluate(*v,"myTurn && st.turns<3").toBool()){
                if(!v->isActive()){v->requestActivate();continue;}
                if(evaluate(*v,"selected").toInt()!=9)key(*v,Qt::Key_X);
                else { key(*v,Qt::Key_Space);fired|=v==&left?1:2;}
            }else evaluate(*v,"kFire=false");
        }
        if(evaluate(left,"myTurn && st.turns>=3").toBool() && evaluate(right,"rivalTurn && st.turns>=3").toBool()){
            qInfo()<<"Countdown and partial turn"<<sawCountdown<<sawPreview;
            if(!sawCountdown || !sawPreview)return app.exit(22);
            if(fired!=3)return app.exit(8);
            if(evaluate(left,"JSON.stringify(names)")!=evaluate(right,"JSON.stringify(names)"))return app.exit(6);
            qInfo()<<"Host and Join agreed on names and completed both turns";
            app.exit(0);
        }
    });
    poll.start(75);
    QTimer::singleShot(35000,[&]{
        for(auto v:{&left,&right})qInfo()<<evaluate(*v,"JSON.stringify([screen,message,fr?.waiting,fr?.tick,st.turns,st.phase,myTurn])");
        app.exit(7);
    });
    return app.exec();
}
#include "duel_ui.moc"
