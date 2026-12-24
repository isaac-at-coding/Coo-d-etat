// Game-specific shell derived from GameShell.qml. Keep the SDK copy unchanged.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Logos.Theme
import Logos.Controls

Item {
    id: shell
    focus: true

    property string coreName: ""
    property string title: ""
    property string blurb: ""
    property string help: ""
    property url icon: Qt.resolvedUrl("../icon.png")
    property string unitName: "chunks"      // what the proofs of work are for, in the game's words
    property var inputFn: function () { return ({}) }
    property var prepareFn: function (info, done, fail) { done() }
    property var keyFn: function (event, down) { return false }
    property var whyText: function (f) { return f.why === "time is up" ? "Time is up." : f.why }
    property var wonText: function (f) { return "You won in " + f.seconds + " s" }
    property real panelWidth: 300
    default property alias content: stage.data

    readonly property alias stage: stage

    function tok(v, fb) { return (v === undefined || v === null) ? fb : v }
    readonly property var pal: (typeof Theme !== "undefined" && Theme.palette) ? Theme.palette : ({})
    readonly property color cBg: tok(pal.background, "#121614")
    readonly property color cText: tok(pal.text, "#e8efe9")
    readonly property color cSub: tok(pal.textSecondary, "#a5b3a8")
    readonly property color cFaint: tok(pal.textTertiary, "#6f7d72")
    readonly property color cOk: tok(pal.success, "#5fbf7f")
    readonly property color cBad: tok(pal.error, "#ef6f6c")
    readonly property color cWarn: tok(pal.warning, "#e8b04a")

    // ── state
    property string screen: "start"      // start | starting | play | over
    property string message: ""
    property var info: null
    property var fr: null
    property bool paused: false
    property bool showFps: false
    property int displayFps: 0
    // 30 a second by the clock on the wall, whatever the match plays at: water, wings, lights.
    readonly property int frameNo: Math.floor(sceneTime*30)
    property real sceneTime: 0
    property int inFlight: 0
    property int seq: 0
    property int drawn: 0
    readonly property bool activeNow: shell.visible && (Qt.application.state === Qt.ApplicationActive || shell.Window.active)
    readonly property var proofs: shell.fr && shell.fr.proofs ? shell.fr.proofs : ({})
    readonly property var check: shell.fr && shell.fr.check ? shell.fr.check : ({})
    readonly property bool checkedWin: !!(shell.fr && shell.fr.won && shell.check.state === "done" && shell.check.result && shell.check.result.ok)
    signal frame(var f)
    signal started()

    // ── the leaderboard (games with scores): read every few seconds while it's on screen
    property var board: null             // leaderboard()
    property string posted: ""           // what happened to this game's score: "", "posting", "posted", or why not
    property string nickEdit: ""         // the name as typed
    property string savedNick: ""        // the name the core has (it signs this one into a post)
    property bool nickLoaded: false
    property string postedNick: ""       // the name this game's score was posted under
    readonly property bool hasBoard: !!(shell.board && shell.board.status && shell.board.status !== "none")
    function fmtScore(v) {
        if (!shell.board) return String(v)
        if (shell.board.unit === "ticks") return (v / (shell.info && shell.info.tickHz ? shell.info.tickHz : 30)).toFixed(1) + " s"
        return v + " " + shell.board.unit
    }
    function refreshBoard() {
        call("leaderboard", [], function (raw) {
            const b = shell.parse(raw)
            if (!b || !b.ok) return
            shell.board = b
            // Once: a name the player has since emptied must not come back.
            if (!shell.nickLoaded && b.nickname !== undefined) {
                shell.nickLoaded = true; shell.savedNick = b.nickname
                if (shell.nickEdit === "") shell.nickEdit = b.nickname
            }
        })
    }
    function postScore() {
        if (!shell.info) return
        const gameId = shell.info.gameId
        shell.posted = "posting"
        // The name first: what is typed is what gets posted, Save pressed or not. The same game posted
        // again under another name renames it on every board.
        shell.saveNick(function () {
            call("postScore", [gameId], function (raw) {
                if (!shell.info || shell.info.gameId !== gameId) return
                const r = shell.parse(raw)
                if (r && r.ok) shell.postedNick = r.name || ""
                shell.posted = r && r.ok ? "posted" : ((r && r.error) || "no answer")
                shell.refreshBoard()
            })
        })
    }
    // ── claiming an RLN membership with a win
    property var claimSt: ({ state: "" })
    readonly property bool claimFits: !fr?.maxClaimBytes || fr.claimBytes<=fr.maxClaimBytes
    readonly property bool claimEligible: screen==="over" && checkedWin && !info?.duel &&
                                          !lastPractice && !!info?.claimable && claimFits
    readonly property bool claimPending: claimSt.state==="asking" || claimSt.state==="pending"
    property int claimRequest:0
    property bool claimBusy:false
    function requestClaimStatus(submit) {
        if(claimBusy || !info || (submit ? (!claimEligible || claimPending || claimSt.state==="active") : !claimPending))return
        const match=info.gameId, serial=matchSerial, request=++claimRequest
        claimBusy=true
        if(submit)claimSt={state:"asking"}
        call(submit?"claim":"claimStatus",[match],function(raw){
            if(serial!==shell.matchSerial || request!==shell.claimRequest || shell.info?.gameId!==match)return
            shell.claimBusy=false
            const r=shell.parse(raw)
            if(r?.ok && r.state==="early"){
                // A match played fast is claimed once it is as old as its ticks.
                shell.claimSt={state:"early",at:Date.now()+r.waitMs,left:Math.ceil(r.waitMs/1000)}
            }else if(r?.ok && ["asking","pending","active","failed"].includes(r.state)){
                shell.claimSt=r
            }else if(submit && r?.error){
                shell.claimSt={state:"failed",message:r.error}
            }else if(!submit && r?.ok && r.state===""){
                shell.claimSt={state:"failed",message:"No claim was registered. You can retry."}
            }else{
                shell.claimSt={state:shell.claimSt.state,message:"Waiting for a reply from Basecamp…"}
            }
        })
    }
    function claimMembership(){requestClaimStatus(true)}
    Timer {
        interval:500;repeat:true
        running:shell.activeNow && shell.claimSt.state==="early"
        onTriggered:{
            const at=shell.claimSt.at, left=Math.ceil((at-Date.now())/1000)
            if(left<=0)shell.requestClaimStatus(true)
            else if(left!==shell.claimSt.left)shell.claimSt={state:"early",at:at,left:left}
        }
    }
    Timer {
        interval:3000;repeat:true
        running:shell.activeNow && !!shell.info && shell.claimPending
        onTriggered:shell.requestClaimStatus(false)
    }
    function saveNick(then) {
        const typed = shell.nickEdit
        call("setNickname", [typed], function (raw) {
            const r = shell.parse(raw)
            if (r && r.ok) {
                shell.nickLoaded = true; shell.savedNick = r.name
                if (shell.nickEdit === typed) shell.nickEdit = r.name   // not while the player types on
            }
            if (then) then(); else shell.refreshBoard()
        })
    }
    // The player's name. Enter and Esc stay in the field: neither may start or end a game.
    component NameField: TextField {
        id: nameField
        signal entered()
        Layout.fillWidth: true
        text: shell.nickEdit
        maximumLength: 24
        placeholderText: "anonymous"
        placeholderTextColor: shell.cFaint
        color: shell.cText
        font.pixelSize: 12
        background: Rectangle { color: "#1a201c"; border.color: nameField.activeFocus ? shell.cFaint : "#2a332d"; radius: 4 }
        onTextEdited: shell.nickEdit = text
        Keys.onReturnPressed: function (e) { e.accepted = true; nameField.entered() }
        Keys.onEnterPressed: function (e) { e.accepted = true; nameField.entered() }
        Keys.onEscapePressed: function (e) { e.accepted = true; shell.forceActiveFocus() }
        // Typing breaks the binding above: follow the name when it changes elsewhere.
        Connections { target: shell; function onNickEditChanged() { if (nameField.text !== shell.nickEdit) nameField.text = shell.nickEdit } }
    }
    Timer {
        interval: 4000; repeat: true; triggeredOnStart: true
        running: shell.activeNow && shell.coreName !== "" && shell.screen!=="play"
        onTriggered: shell.refreshBoard()
    }

    // The board: rank, name, score; this player's games marked.
    component BoardList: ColumnLayout {
        property int rows: 10
        spacing: 3
        // Delivery's light, next to the title; below it what is wrong and what to do, when something is.
        readonly property var net: shell.board && shell.board.net && shell.board.net.light ? shell.board.net : null
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Rectangle {
                visible: parent.parent.net !== null
                implicitWidth: 8; implicitHeight: 8; radius: 4
                color: !visible || parent.parent.net.light === "green" ? "#39d98a" : parent.parent.net.light === "red" ? "#ff5050" : "#ffa030"
            }
            Text {
                text: "Leaderboard" + (shell.board && shell.board.status !== "online" && (String(shell.board.status).indexOf("error") === 0 || !shell.board.net) ? "  (" + (shell.board.status || "") + ")" : "")
                color: shell.cText; font.pixelSize: 14; font.bold: true; wrapMode: Text.Wrap; Layout.fillWidth: true
            }
        }
        Text {
            visible: !!(parent.net && parent.net.light !== "green")
            text: visible ? "Delivery: " + parent.net.text + (parent.net.fix ? ". " + parent.net.fix.replace("press Reconnect", "press Reconnect in the Arcade") : "") : ""
            textFormat: Text.PlainText
            color: shell.cFaint; font.pixelSize: 11; wrapMode: Text.Wrap; Layout.fillWidth: true
        }
        Text {
            visible: !!(shell.board && shell.board.entries && shell.board.entries.length === 0)
            text: shell.board && shell.board.status === "online" ? "No scores yet: be the first." : "Scores arrive over Logos Delivery once it's up."
            color: shell.cFaint; font.pixelSize: 12; wrapMode: Text.Wrap; Layout.fillWidth: true
        }
        Repeater {
            model: shell.board && shell.board.entries ? Math.min(rows, shell.board.entries.length) : 0
            delegate: RowLayout {
                required property int index
                readonly property var e: shell.board.entries[index]
                Layout.fillWidth: true
                spacing: 8
                Text { text: "#" + e.rank; color: shell.cFaint; font.pixelSize: 12; Layout.preferredWidth: 30 }
                Text { text: (e.name || "anonymous") + (e.mine ? "  (you)" : ""); textFormat: Text.PlainText; elide: Text.ElideRight; color: e.mine ? shell.cOk : shell.cSub; font.pixelSize: 12; Layout.fillWidth: true }
                Text { text: shell.fmtScore(e.score); color: shell.cText; font.pixelSize: 12 }
            }
        }
        Text {
            visible: !!(shell.board && shell.board.myBest && shell.board.myBest.rank > rows)
            text: shell.board && shell.board.myBest ? "Your best: #" + shell.board.myBest.rank + ", " + shell.fmtScore(shell.board.myBest.score) : ""
            color: shell.cOk; font.pixelSize: 12
        }
    }

    // ── core bridge
    function call(method, args, cb) {
        if (typeof logos === "undefined" || logos === null || typeof logos.callModuleAsync !== "function") { if (cb) Qt.callLater(function () { cb("") }); return }
        try { logos.callModuleAsync(shell.coreName, method, args || [], function (res) { if (cb) { try { cb(res) } catch (e) { console.warn(shell.coreName + " view: " + e) } } }, 30000) }
        catch (e) { if (cb) Qt.callLater(function () { cb("") }) }
    }
    function parse(raw) {
        var v = raw
        for (var i = 0; i < 3 && typeof v === "string"; i++) {
            var s = v.trim(); if (s === "") return null
            try { v = JSON.parse(s) } catch (e) { return null }
        }
        return (v && typeof v === "object") ? v : null
    }

    readonly property bool configuring:setup.visible
    function configure(practice) {
        setup.training=practice
        setup.visible=true
        forceActiveFocus()
        // An online match that was cut off can go on.
        call("snapshot",[],function(raw){ if(setup.visible) setup.offer(shell.parse(raw)?.rejoin||"") })
    }
    property var lastSetup:null
    property string lastDuel:""
    property string lastCode:""
    readonly property bool localDuel:info?.duel==="local"
    readonly property bool networkDuel:info?.duel==="host" || info?.duel==="join"
    readonly property int side:info?.side || 0
    function replay(){
        if(networkDuel) askRematch(true)
        else start(lastPractice)
    }
    // Playing the same friend again needs no new invite: the last match carries it.
    property var again:({})
    function askRematch(want){
        if(!info || !networkDuel || screen!=="over")return
        const match=info.gameId
        call("rematch",[match,want?"ask":""],function(raw){
            if(shell.info?.gameId!==match || shell.screen!=="over")return
            const r=shell.parse(raw)
            if(!r?.ok)return
            shell.again=r
            if(r.asked && (r.host || r.offer)){lastDuel="rematch";lastCode="";start(true)}
        })
    }
    Timer {
        interval:1000;repeat:true;triggeredOnStart:true
        running:shell.screen==="over" && shell.networkDuel && shell.visible
        onTriggered:shell.askRematch(false)
    }
    property bool lastPractice: false
    property int matchSerial:0
    property int frameErrors:0
    function start(practice) {
        if(screen==="starting")return
        ++matchSerial
        claimBusy=false
        inFlight=0
        frameErrors=0
        sceneTime=0
        lastPractice=practice
        shell.forceActiveFocus()
        shell.screen = "starting"; shell.again = {}; shell.message = ""; shell.fr = null; shell.paused = false; shell.posted = ""; shell.postedNick = ""; shell.claimSt = { state: "" }
        if (shell.nickEdit !== shell.savedNick) shell.saveNick()   // typed, Save not pressed
        const options=practice ? {practice:true,setup:lastSetup||{}} : {}
        if(lastDuel){options.duel=lastDuel;options.invite=lastCode}
        call("newGame", [JSON.stringify(options)], function (raw) {
            const r = shell.parse(raw)
            if (!r || !r.ok) { shell.screen = "start"; shell.message = (r && r.error) || (shell.coreName + " did not answer."); return }
            shell.info = r
            shell.prepareFn(r, function () {
                // The terrain alone is not a playable match.
                shell.tick()
            }, function (why) { shell.screen = "start"; shell.message = why })
        })
    }
    function giveUp() {
        if (!shell.info || shell.screen !== "play") return
        call("abandon", [shell.info.gameId], null)
        if(shell.networkDuel && shell.fr?.waiting){shell.screen="start";shell.message="";return}
        shell.screen = "over"; shell.message = "You gave up."
    }
    property bool serialInput: false
    Timer {
        id:firstFrameRetry
        interval:150
        onTriggered:if(shell.screen==="starting")shell.tick()
    }
    Timer {
        id:frameDeadline
        interval:8000
        onTriggered:if(shell.screen==="starting")shell.frameFailed("The game did not respond. Please try again.")
    }
    function frameFailed(reason) {
        firstFrameRetry.stop()
        frameDeadline.stop()
        ++matchSerial
        call("abandon",[info.gameId],null)
        screen="start"
        message=reason
        forceActiveFocus()
    }
    // A key counts for one tick at least, however short the tap: a press stays on until a tick is seen
    // that came after the core had it. {base: the tick at which the core had it, -1 not yet}
    property var taps: ({})
    function press(name) { taps[name]={seq:0,base:-1} }
    function tapped(name) {
        const t=taps[name]
        return !!t && (t.base<0 || !fr || fr.tick<=t.base)
    }
    function tick() {
        if (!shell.info || shell.inFlight >= (shell.serialInput ? 1 : 2)) return
        const serial=matchSerial
        const opening=screen==="starting"
        if(opening && !frameDeadline.running)frameDeadline.start()
        const gameId=shell.info.gameId
        const n = ++shell.seq
        const keys=opening?{}:shell.inputFn()
        const before=shell.fr?.tick ?? 0
        if(!opening && !shell.info.duel && shell.fr) keys.seen=before
        for(const k in shell.taps) if(!shell.taps[k].seq) shell.taps[k].seq=n
        shell.inFlight++
        call("frame", [shell.info.gameId, JSON.stringify(keys)], function (raw) {
            if(serial!==shell.matchSerial)return
            shell.inFlight--
            const f = shell.parse(raw)
            for(const k in shell.taps) if(shell.taps[k].seq===n) shell.taps[k].base=shell.info?.duel || f?.same || !f?.ok ? before : f.tick
            if(n<shell.drawn || shell.info?.gameId!==gameId || shell.screen!==(opening?"starting":"play"))return
            if(f?.same){ shell.frameErrors=0; shell.drawn=n; return }
            if(!f?.ok || !f.stats || !f.pigeons?.length || (!f.pigeons[f.stats.activePigeon] && !f.over)){
                if(++shell.frameErrors>=6)shell.frameFailed(f?.error || "Couldn’t load the flock. Please start another match.")
                else if(opening)firstFrameRetry.restart()
                return
            }
            shell.frameErrors=0
            shell.drawn = n
            // Waiting for the next input batch does not change the scene.
            const prev=shell.fr
            if(!opening && shell.networkDuel && !f.over && !f.closed &&
               f.tick===prev?.tick && f.waiting===prev.waiting && f.status===prev.status && f.closed===prev.closed &&
               !f.settling && !prev.settling) return
            shell.fr = f
            if(opening){
                frameDeadline.stop()
                shell.screen="play"
                shell.started()
                shell.forceActiveFocus()
            }
            shell.frame(f)
            if (f.over && (!f.won || (f.check && f.check.state === "done"))) {
                shell.screen = "over"
                shell.message = f.won ? "" : shell.whyText(f)
            }
        })
    }
    // A shared or online match plays its ticks when asked, 30 times a second. Against the computer the
    // core keeps its own clock: asking once per drawn frame shows each tick when it happens.
    // Keep at most one missed step, so a stall never causes a burst of queued input requests.
    // The film of a rival's turn may run a tenth slower or faster: by asking so much less or more often.
    readonly property real askRate: info?.duel ? 30*(fr?.rate ?? 1) : 60
    readonly property bool advancing: screen==="play" && (networkDuel ? !fr?.closed : !paused && activeNow)
    FrameAnimation {
        running:shell.advancing && shell.activeNow
        property real pending:0
        onRunningChanged:pending=0
        onTriggered:{
            if(fpsMeter.visible) fpsMeter.samples++
            shell.sceneTime+=Math.min(.1,frameTime)
            pending=Math.min(2,pending+frameTime*shell.askRate)
            if(pending<0.999 || shell.inFlight >= (shell.serialInput ? 1 : 2))return
            pending-=1
            shell.tick()
        }
    }
    // The core would play on for 400 ms after the last question: stop it at once instead.
    readonly property bool held: screen==="play" && !advancing && !info?.duel
    onHeldChanged: if(held) call("frame",[info.gameId,'{"hold":true}'],null)
    Timer {
        interval:33;repeat:true
        running:shell.advancing && shell.networkDuel && !shell.activeNow
        onTriggered:shell.tick()
    }

    Keys.onPressed: function (e) {
        if (e.isAutoRepeat) { e.accepted = true; return }
        const k = e.key
        if (setup.visible) setup.key(k)
        else if (shell.screen==="start" || shell.screen==="starting") menu.handle(k)
        else if (shell.screen==="play" && shell.keyFn(e, true)) {}
        else if (k === Qt.Key_P && shell.screen === "play") shell.paused = !shell.paused
        else if (k === Qt.Key_Escape && shell.screen==="over") { shell.message=""; shell.screen="start" }
        else if (k === Qt.Key_Escape && shell.screen==="play") shell.paused=true
        else if ((k === Qt.Key_Return || k === Qt.Key_Enter) && (shell.screen === "start" || shell.screen === "over")) shell.replay()
        else return
        e.accepted = true
    }
    Keys.onReleased: function (e) { if (shell.screen==="play" && !e.isAutoRepeat && shell.keyFn(e, false)) e.accepted = true }

    Rectangle { anchors.fill: parent; color: shell.cBg }

    // ── the game's picture
    Item {
        id: stage
        visible: shell.screen === "play" || shell.screen === "over"
        width: shell.width
        height: shell.height
        clip: true
    }

    property bool showingSplash:false
    Results { anchors.fill:parent; game:shell; visible:shell.screen==="over" && !shell.showingSplash }

    Seaside {
        id: menu
        anchors.fill: parent; host: shell
        visible: shell.screen === "start" || shell.screen === "starting"
    }
    MatchSetup {
        id:setup
        visible:false
        anchors.fill:parent
        onLaunch:function(practice,settings,duel,code){
            shell.lastDuel=duel; shell.lastCode=code
            visible=false
            shell.lastSetup=settings
            shell.start(practice)
        }
    }
    Rectangle {
        visible: menu.visible && menu.options
        anchors.fill: parent; color: "#94112439"
        MouseArea { anchors.fill: parent; onClicked: { menu.options=false; shell.forceActiveFocus() } }
        Rectangle {
            anchors.centerIn: parent
            color: "#102942"; radius: 22
            width: Math.min(490, shell.width-28)
            height: Math.min(settings.implicitHeight+48,shell.height-30)
            MouseArea { anchors.fill: parent }
            Flickable {
                anchors.fill: parent; anchors.margins: 22
                clip: true; contentHeight: settings.implicitHeight; boundsBehavior: Flickable.StopAtBounds
                ColumnLayout {
                    id: settings; width: parent.width; spacing: 14
                    RowLayout {
                        Text { text: "Settings"; color: "#fff2d5"; font.pixelSize: 26; font.bold: true; Layout.fillWidth: true }
                        Text { text: "v0.8.0"; color: "#badced"; font.pixelSize: 15 }
                        LogosButton { text: "Done"; onClicked: { menu.options=false; shell.forceActiveFocus() } }
                    }
                    RowLayout {
                        Text { text: "Animate menu"; color: "white"; font.pixelSize: 16; Layout.fillWidth: true }
                        Switch { checked: menu.animateScene; onToggled: menu.animateScene=checked }
                    }
                    RowLayout {
                        Text { text: "Show FPS"; color: "white"; font.pixelSize: 16; Layout.fillWidth: true }
                        Switch { checked: shell.showFps; onToggled: shell.showFps=checked }
                    }
                    Text { text: "Custom matches use Practice. Only standard Play matches can qualify for RLN membership."; color: "#badced"; font.pixelSize: 14; Layout.fillWidth: true; wrapMode: Text.Wrap }
                    Text { text: shell.help; color: "#ffdc8c"; font.pixelSize: 14; Layout.fillWidth: true; wrapMode: Text.Wrap }
        ColumnLayout {
            visible: shell.hasBoard
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: Math.min(380, shell.width - 80)
            spacing: 8
            Item { height: 6 }
            BoardList { Layout.fillWidth: true; rows: 10 }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Text { text: "Your name"; color: shell.cSub; font.pixelSize: 12 }
                NameField { onEntered: { shell.saveNick(); shell.forceActiveFocus() } }
                LogosButton { text: "Save"; Layout.preferredWidth: 80; onClicked: { shell.saveNick(); shell.forceActiveFocus() } }
            }
        }

                }
            }
        }
    }

    Rectangle {
        id: fpsMeter
        visible: shell.showFps && shell.screen==="play" && shell.activeNow && !shell.paused
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.margins: 16
        width: 75; height: 26; radius: 9
        color: "#d4102942"
        property int samples: 0
        property double since: 0
        onVisibleChanged: {
            samples=0
            shell.displayFps=0
            since=Date.now()
        }
        Timer {
            interval: 500
            repeat: true
            running: fpsMeter.visible
            onTriggered: {
                const now=Date.now()
                const ms=now-fpsMeter.since
                if(ms>0) shell.displayFps=Math.round(1000*fpsMeter.samples/ms)
                fpsMeter.samples=0
                fpsMeter.since=now
            }
        }
        Text {
            anchors.centerIn: parent
            color: "white"
            font.pixelSize: 13
            font.bold: true
            text: shell.displayFps+" FPS"
        }
    }
}
