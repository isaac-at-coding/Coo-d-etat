import QtQuick

Item {
    id: pose
    required property var bird
    required property real tick
    required property int slot
    property int tool:-1
    property bool charging:false
    property real aimHeight:11
    readonly property bool firing: (bird.anim===3 || bird.anim===5) && bird.animTick<9
    readonly property bool tossing: bird.anim===4 && bird.animTick<10
    readonly property real kick:firing?Math.pow(1-bird.animTick/9,2):0
    readonly property real tilt:bird.grounded?Math.max(-34,Math.min(34,Math.atan((bird.slope||0)/8)*57.29578)):0
    readonly property int shown:tool>=0?tool:firing?(bird.anim===5?2:0):tossing?1:-1
    property bool drilling:false
    required property bool waiting
    readonly property int age: tick-(bird.landedAt ?? -100)
    readonly property bool impact: !!bird.grounded && age>=0 && age<22 && bird.anim===0
    readonly property int quarter: Math.round((bird.landingAngle||0)/90)
    readonly property bool head: Math.abs(quarter)%4===2
    readonly property bool side: Math.abs(quarter)%2===1
    readonly property bool front: side && Math.sin(quarter*Math.PI/2)*bird.facing>0
    readonly property real release: Math.min(1,Math.max(0,(age-(head?10:6))/(head?9:10)))
    readonly property real pop: impact ? Math.sin(release*Math.PI) : 0
    readonly property real squash: impact ? (head?.12:side?.35:.27)*Math.max(0,1-age/(side?10:6)) : 0
    readonly property bool idle: waiting && bird.anim===0 && bird.grounded && !impact && !bird.knocked
    // Independent local rhythms avoid a wave of synchronised gestures.
    readonly property int seed: Math.floor(Math.random()*100000)
    readonly property int beat:(tick+seed)%(149+seed%189)
    readonly property int cycle:Math.floor((tick+seed)/(149+seed%189))
    readonly property int glanceBeat:(tick+Math.floor(seed/7))%(80+seed%147)
    readonly property real shuffle:idle && beat<18 && (cycle+seed)%4!==0 ? Math.sin(beat*Math.PI/18)*((cycle+seed)%2?1:-1) : 0
    readonly property int angle: ((quarter*90+540)%360)-180
    Item {
        visible:pose.tool===10 || pose.bird.anim===9
        x:pose.width/2-pose.bird.facing*6; y:pose.height*244/256-9
        transform:Scale {xScale:pose.bird.facing}
        Item {
            rotation:pose.bird.aim||0
            Rectangle {x:-10;y:-2.5;width:12;height:5;radius:1;color:"#535969";border.color:"#242435";border.width:.65}
            Rectangle {x:-11;y:-3.4;width:3;height:6.8;radius:.8;color:"#ac8250";border.color:"#272338";border.width:.65}
        }
    }
    // The ground clips the head during the hold. Give the recovery arc room above it.
    Item {
        y:-height+parent.height*244/256
        width:parent.width; height:parent.height*1.7
        clip:pose.impact
        transform:Rotation {origin.x:pose.width/2;origin.y:pose.height*1.7;angle:pose.tilt}
        Item {
            width:pose.width; height:pose.height
            x:pose.shuffle*1.5
            y:parent.height-height*244/256 + (pose.impact ?
                (pose.head?14:pose.side?(pose.front?6:4):0)*(1-pose.release)-pose.pop*(pose.head?9:4) :
                0)-pose.shuffle
            transform: Scale {
                origin.x:pose.width/2; origin.y:pose.height*244/256
                xScale:1+pose.squash*.65
                yScale:1-pose.squash+pose.pop*.09+(pose.idle?.018*Math.sin((pose.tick+pose.seed)*(.078+pose.seed%40*.001)):0)
            }
            FlockBird {
                anchors.fill:parent
                dark:pose.bird.team===1; mirrored:pose.bird.facing<0
                clock:pose.tick+pose.seed%19
                walking:pose.bird.anim===1
                flying:pose.bird.anim===2 && !pose.bird.knocked && !pose.drilling
                blink:pose.idle && (pose.tick+pose.seed)%(74+pose.seed%108)<4
                glance:pose.idle && pose.glanceBeat<21 ? -5*Math.min(1,pose.glanceBeat/3,(21-pose.glanceBeat)/4) : 0
                slap:pose.bird.anim===8?Math.sin(Math.PI*pose.bird.animTick/15):0
                lean:pose.tool===10?(pose.charging?43:28):pose.bird.anim===9?42*(1-pose.bird.animTick/15):pose.firing?-(pose.bird.anim===5?20:16)*pose.kick:pose.tossing?15*Math.sin(pose.bird.animTick*.31):pose.drilling?19+Math.sin(pose.tick*1.57)*16:pose.shuffle*5
                gripping:pose.shown>=0 && pose.shown<=3
                rotation:pose.impact ? pose.angle*(1-pose.release*pose.release) + (pose.bird.tumble||0)*360*Math.min(1,pose.age/14) :
                    pose.bird.grounded && pose.bird.knocked ? 0 : (pose.bird.spinDeg||0)
            }
        }
    }
    Loader {
        active:pose.shown>=0 && pose.shown<=3 && !pose.bird.inRocket
        x:pose.width/2; y:pose.height*244/256-pose.aimHeight
        transform:Scale {xScale:pose.bird.facing<0?-1:1}
        sourceComponent:HandItem {
            kind:pose.shown;dark:pose.bird.team===1; raised:pose.charging
            rotation:-pose.bird.aim
            recoil:pose.kick; follow:pose.tossing?Math.max(.01,1-pose.bird.animTick/10):0
        }
    }
    Repeater {
        model:pose.impact && pose.age<11?6:0
        Rectangle {
            width:1.6+index%3; height:width*.73; radius:height/2
            x:pose.width/2+(index%2?1:-1)*(4+pose.age*(.58+.16*index))
            y:pose.height-3-Math.sin(pose.age*.29)*(4+index)
            opacity:1-pose.age/11; color:index%2?"#f7db9f":"#b47745"
        }
    }
}
