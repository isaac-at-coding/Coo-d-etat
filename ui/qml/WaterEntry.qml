import QtQuick

Item {
    id: sink
    required property var bird
    required property int tick
    required property bool stopped
    readonly property int quarter: Math.round((bird.spinDeg||0)/90)
    readonly property bool head: Math.abs(quarter)%4===2
    readonly property bool side: Math.abs(quarter)%2===1
    readonly property int dir: bird.facing<0?-1:1
    readonly property bool front: side && Math.sin(quarter*Math.PI/2)*dir>0
    property real t:0
    NumberAnimation on t {from:0; to:1; duration:1900; paused:sink.stopped}
    FlockBird {
        width:32;height:32
        dark:sink.bird.team===1; mirrored:sink.dir<0;blink:true
        x:-16+sink.dir*(sink.front?13:sink.side?-9:4)*sink.t
        y:-30+Math.min(1,sink.t*6)*18+sink.t*(sink.head?56:sink.side?36:45)
        rotation:sink.quarter*90+sink.dir*(sink.front?27:sink.side?-25:sink.head?12:38)*sink.t
        opacity:Math.max(0,1-sink.t)*(.46+.54*Math.max(0,1-sink.t*6))
    }
    Repeater {
        model:sink.t<.38?14:0
        Rectangle {
            readonly property real u:Math.min(1,sink.t*(2.7+index%3*.36))
            width:index%3+1.3; height:width*(1.7-u); radius:width/2
            color:index%2?"#e5fffc":"#8cebe9"
            x:(index%2?1:-1)*(3+u*(7+index*1.5))
            y:-Math.sin(u*Math.PI)*(8+(index*7)%14)
            opacity:1-u*u; rotation:(index%2?1:-1)*u*70
        }
    }
    Repeater {
        model:6
        Item {
            readonly property real rise: Math.min(1,Math.max(0,(sink.t-.17-index*.04)*2.4))
            visible:rise>0
            x:(index-2.5)*3.6*rise+Math.sin(sink.tick*.043+index)*1.3
            y:12*(1-rise)+Math.sin(sink.tick*.08+index*.46)*1.3
            opacity:rise; rotation:(index%2?1:-1)*(20+index*4)+Math.sin(sink.tick*.058+index)*7
            Rectangle {x:-3;y:-1.3;width:6;height:2.6;radius:1.3;color:index%3===0?"#8f9eb7":"#f7fcff"}
            Rectangle {x:-4;y:-.26;width:6;height:.52;color:"#b2cedb"}
        }
    }
}
