import QtQuick

// Playing with a friend: small notices about the line, and planning the next turn while the other
// flock plays. The plan stays on this computer; it is played as ordinary keys once the turn begins.
Item {
    id: online
    required property var game
    required property var world
    readonly property bool watching: game.networkDuel && game.rivalTurn && !game.fr?.waiting && !game.paused
    // Ours that comes next. Only a bird of our flock: the frame that ends the turn already names one of theirs.
    readonly property int bird: { const i=game.fr?.next?.bird ?? -1; return watching && game.fr.pigeons[i]?.team===game.side ? i : -1 }
    readonly property var next: bird>=0 ? game.fr.pigeons[bird] : null
    readonly property color navy: "#ee102d49"
    readonly property color gold: "#ffcb51"

    // ── the plan: an item (-1 = none) and an angle, for one bird
    property int item: -1
    property real angle: 0
    property bool aimed: false
    readonly property bool planned: item>=0 || aimed
    readonly property bool thinking: watching && still && (game.st.phase===0 || game.st.phase===4)
    property int turning: 0                // +1 / -1 while a key is down
    property var goal: null                // the angle to be taken in the own turn
    property int planner: -1               // the bird it was made for: it may die before its turn
    onBirdChanged: if(bird>=0 && bird!==planner) { clear(); planner=bird }
    function clear() { item=-1; aimed=false; turning=0; goal=null }
    function plan(i) {
        const kind=game.weapons[i]
        if(!next || !kind || (kind.ammoKey && !game.fr.next.ammo[kind.ammoKey])) return
        item=i===item ? -1 : i
    }
    function key(k,down) {
        const d=k===Qt.Key_Up || k===Qt.Key_W ? 1 : k===Qt.Key_Down || k===Qt.Key_S ? -1 : 0
        if(!watching) { if(down) goal=null; return false }
        if(!d) return false
        if(!down) { if(turning===d) turning=0 }
        else if(next) {
            if(!aimed) { angle=next.aim; aimed=true }
            turning=d; held=0; turn()
        }
        return true
    }
    // As in the own turn: a tap is one degree, holding the key turns on.
    property int held: 0
    function turn() { ++held; angle=Math.max(-75,Math.min(80,angle+turning*(held===1?1:held<6?0:held<16?2:4))) }
    Timer { interval:33; repeat:true; running:online.turning!==0 && online.watching; onTriggered:online.turn() }

    // The own turn begins with what was planned, unless the player does something else.
    Connections {
        target: online.game
        function onMyTurnChanged() {
            if(!online.game.networkDuel) return
            if(!online.game.myTurn) { online.clear(); return }
            const mine=online.planner===online.game.st.activePigeon
            const slot=mine ? online.item : -1, aim=mine && online.aimed ? online.angle : null
            online.turning=0
            Qt.callLater(function() {
                if(!online.game.myTurn) return
                if(slot>0) online.game.choose(slot)
                online.goal=aim
            })
        }
        function onScreenChanged() { online.clear() }
    }
    function input() {
        if(goal===null || !game.networkDuel || !game.myTurn) return null
        if((game.fr.pigeons[game.st.activePigeon]?.aim ?? goal)===goal) { goal=null; return null }
        return {aim:goal}
    }

    // ── drawn over the battlefield: where the next bird would aim
    Repeater {
        model: online.next && online.planned && ![4,5,9].includes(online.item) ? 7 : 0
        Rectangle {
            required property int index
            readonly property real rad: (online.aimed?online.angle:online.next?.aim||0)*Math.PI/180
            readonly property real reach: 20+index*9
            readonly property real side: (online.next?.facing||1)*(online.item===10?-1:1)
            width: Math.max(5,3.4*online.world.scale)*(1-index*.06); height: width; radius: width/2
            x: online.world.x+((online.next?.x||0)+Math.cos(rad)*reach*side)*online.world.scale-width/2
            y: online.world.y+((online.next?.y||0)-11-Math.sin(rad)*reach)*online.world.scale-height/2
            color: online.gold; opacity: 1-index*.08
            border.color: online.navy; border.width: 1
        }
    }
    component Pill: Rectangle {
        property alias text: label.text
        property alias tint: label.color
        anchors.horizontalCenter: parent.horizontalCenter
        height: 28; radius: 14; width: Math.min(label.implicitWidth+28,parent.width-24); color: online.navy
        Text { id: label; anchors.centerIn: parent; width: Math.min(implicitWidth,parent.width-20); elide: Text.ElideRight; color: "white"; font.bold: true; font.pixelSize: 13; textFormat: Text.PlainText }
    }
    Pill {
        visible: online.watching && !!online.next
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Math.max(26,Math.min(50,(online.width-126)/online.game.weapons.length))+62
        border.color: online.planned?online.gold:"#66ffffff"
        text: "NEXT   "+(online.game.names[online.bird]||"")+"   •   "+(online.planned?
              online.game.weapons[Math.max(0,online.item)].name+(online.aimed?"   •   "+Math.round(online.angle)+"°":""):"plan ahead with 1–9 and W / S")
        tint: online.planned?online.gold:"#dcebf4"
    }

    // ── the line: said once, in passing
    property bool still: false
    readonly property int tick: game.fr?.tick ?? 0
    onTickChanged: { still=false; if(watching) quiet.restart() }
    onWatchingChanged: { still=false; if(watching) quiet.restart(); else quiet.stop() }
    Timer { id: quiet; interval: 700; onTriggered: online.still=true }
    Pill {
        readonly property string notice: online.game.fr?.status||""
        visible: online.game.screen==="play" && online.game.networkDuel && !online.game.fr?.waiting && (notice!=="" || (online.watching && online.still))
        y: 100
        text: notice || (online.thinking ? (online.game.names[online.game.st.activePigeon]||"The rival")+(online.game.st.phase===4?" takes cover…":" is thinking…") : "Waiting for their move…")
        tint: notice ? "#ffc86a" : "white"
        SequentialAnimation on opacity {
            running: online.still && online.watching; loops: Animation.Infinite; alwaysRunToEnd: true
            NumberAnimation { to:.55; duration:900; easing.type:Easing.InOutSine }
            NumberAnimation { to:1; duration:900; easing.type:Easing.InOutSine }
        }
    }
}
