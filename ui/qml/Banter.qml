import QtQuick

// While everybody waits, now and then a bird says something, and sometimes the other flock answers. Drawn over the
// board, never part of the match. Online only the own flock talks, so that no line can pass for a message.
Item {
    id: banter
    required property var game
    required property var world
    property var tags: []
    readonly property int now: game.frameNo-game.frameNo%6 // five times a second will do
    readonly property int calmFor: game.calmFrom>=0 ? now-game.calmFrom : -1
    // Not while a player is walking or aiming either.
    readonly property var active: game.fr?.pigeons?.[game.st.activePigeon]
    readonly property string doing: active ? active.x+" "+active.aim+" "+game.selected : ""
    onDoingChanged: { busyAt=now; hush() }
    property int busyAt: 0
    readonly property bool allowed: calmFor>=0 && !game.fr?.waiting && now-busyAt>100 && !game.targeting && !game.guide
    onAllowedChanged: if(!allowed) hush()
    property int speaker: -1
    property string line: ""
    property string answer: ""
    property int since: 0
    property int nextAt: 0
    property int last: -1
    readonly property var said: [
        // THE ESTABLISHMENT
        [["Let us form a committee.","We already have one!"],["This statue is protected.","So was the last one."],["I was elected. By me.","Unanimously?"],
         ["Order! Crumbs come later.","Crumbs come NOW."],["The minutes are in order.","The hours are ours."],["Status quo? Status coo.",""],
         ["Kindly queue for the coup.","We ARE the queue."],["My term has no limits.",""],["We have always sat here.","Not after lunch."],
         ["I propose a pause.","Seconded!"],["The bread is in good wings.","Whose wings?"],["This hill has a dress code.",""]],
        // THE JUNTA
        [["Power to the pigeons!","In triplicate, please."],["Long live the bread!","It is a week old."],["Revolution after lunch.","Lunch is adjourned."],
         ["Who brought the drums?",""],["We seized the wrong roof.","Do keep it."],["Down with pigeonholes!","I rather like mine."],
         ["All crumbs to the people!","People throw them."],["The plan is secret. Which plan?",""],["Resign!","After the holidays."],
         ["The statue is with us!","It has not moved."],["Berets on!","How very informal."],["Tomorrow, the fountain!","It is being cleaned."]]
    ]
    // No line comes back in a match before its flock has used all the others.
    property var unsaid: [[],[]]
    function sayNext(team) {
        if(!unsaid[team].length) unsaid[team]=said[team].map((_,i)=>i).sort(()=>Math.random()-.5)
        // The first one there is room for: a long line waits for a better moment.
        for(let k=0;k<unsaid[team].length;++k) {
            const pair=said[team][unsaid[team][k]]
            if(!speak(team,pair[0])) continue
            unsaid[team].splice(k,1)
            answer=game.networkDuel ? "" : pair[1]
            return
        }
    }
    function hush() { speaker=-1; line=""; answer="" }
    // Where a bubble over that bird would be: null if it covered a bird, a name, a mine, the crate or the controls.
    function place(i,text) {
        const tag=tags[i]
        if(!tag?.show) return null
        const w=Math.ceil(words.advanceWidth(text))+22, h=26
        const x=Math.max(6,Math.min(width-w-6,tag.x+tag.w/2-w/2)), y=tag.y-h-8
        if(y<96 || y+h>height-150) return null
        const hits=(a,b,c,d)=>x-4<a+c && a<x+w+4 && y-4<b+d && b<y+h+12
        for(let j=0;j<tags.length;++j) if(j!==i && tags[j].show && hits(tags[j].x,tags[j].y,tags[j].w,18)) return null
        const k=world.scale, thing=p=>hits(world.x+(p.x-18)*k,world.y+(p.y-36)*k,36*k,40*k)
        if((game.fr.pigeons||[]).some(p=>p.alive && thing(p)) || (game.fr.mines||[]).some(thing) || game.fr.crate && thing(game.fr.crate)) return null
        return {x:x,y:y,w:w,h:h,foot:tag.x+tag.w/2-x}
    }
    function speak(team,text) {
        const birds=game.fr.pigeons, able=[]
        for(let i=0;i<birds.length;++i)
            if(birds[i].alive && birds[i].team===team && i!==game.st.activePigeon && i!==last && place(i,text)) able.push(i)
        if(!able.length) return false
        speaker=last=able[Math.floor(Math.random()*able.length)]; line=text; since=now
        return true
    }
    onNowChanged: {
        if(!allowed) return
        if(speaker>=0) {
            if(now-since<85) return
            const team=1-(game.fr.pigeons[speaker]?.team||0), reply=answer
            hush()
            if(reply) speak(team,reply)
            nextAt=now+200+Math.floor(Math.random()*240)
        } else if(calmFor>120 && now>=nextAt) {
            sayNext(game.networkDuel ? game.side : Math.random()<.5?0:1)
            nextAt=now+90
        }
    }
    // A new match starts its clock again.
    Connections { target:banter.game; function onStarted() { banter.hush(); banter.nextAt=banter.busyAt=0; banter.unsaid=[[],[]] } }
    FontMetrics { id: words; font.bold:true; font.pixelSize:12 }
    Item {
        readonly property var at: banter.speaker>=0 ? banter.place(banter.speaker,banter.line) : null
        visible: !!at
        x: at?.x||0; y: at?.y||0; width: at?.w||0; height: at?.h||0
        opacity: at ? 1 : 0
        Behavior on opacity { NumberAnimation { duration:120 } }
        Rectangle { x:(parent.at?.foot||0)-5; y:parent.height-7; width:10; height:10; rotation:45; color:"#fffdf2"; border.color:"#33304a"; border.width:1.5 }
        Rectangle { anchors.fill:parent; radius:9; color:"#fffdf2"; border.color:"#33304a"; border.width:1.5 }
        Rectangle { x:(parent.at?.foot||0)-6; y:parent.height-8; width:12; height:6; color:"#fffdf2" }
        Text { anchors.centerIn:parent; text:banter.line; font:words.font; color:"#2b2740" }
    }
}
