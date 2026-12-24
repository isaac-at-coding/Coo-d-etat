import QtQuick

Item {
    id: pose
    required property var bird
    required property int tick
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
    // The wall clock moves the living bird, the match only what happens to it: online the match can stand still for long.
    required property int clock
    property int calmFrom:-1               // frame since when nothing happens on the board, -1: something does
    property bool pondering:false          // the active bird of a rival who is making up their mind
    property int calledAt:-1000            // frame at which this flock's turn began
    // A landing goes on by the wall clock when the match stands still in the middle of it, and never starts over.
    property int stalled:0                 // pictures since the last tick, up to 40
    readonly property int landedAt:bird.landedAt ?? -100
    property int over:0
    onLandedAtChanged: over=0
    onStalledChanged: if(stalled>over) over=stalled
    readonly property bool lying:!!bird.knocked && over<30
    readonly property int age: tick-landedAt+over
    // The same for a walk: when the match stops in the middle of a step, the bird puts its foot down and stands.
    readonly property real gait:bird.anim===1 ? Math.max(0,1-stalled/5) : 0
    readonly property bool standing:bird.anim===0 || bird.anim===1 && !gait
    readonly property bool impact: !!bird.grounded && age>=0 && age<22 && bird.anim===0
    readonly property int quarter: Math.round((bird.landingAngle||0)/90)
    readonly property bool head: Math.abs(quarter)%4===2
    readonly property bool side: Math.abs(quarter)%2===1
    readonly property bool front: side && Math.sin(quarter*Math.PI/2)*bird.facing>0
    readonly property real release: Math.min(1,Math.max(0,(age-(head?10:6))/(head?9:10)))
    readonly property real pop: impact ? Math.sin(release*Math.PI) : 0
    readonly property real squash: impact ? (head?.12:side?.35:.27)*Math.max(0,1-age/(side?10:6)) : 0
    readonly property bool idle: waiting && standing && bird.grounded && !impact && !lying
    // Independent local rhythms avoid a wave of synchronised gestures.
    readonly property int seed: Math.floor(Math.random()*100000)
    readonly property int span:149+seed%109
    readonly property int beat:(now+seed)%span
    readonly property int cycle:Math.floor((now+seed)/span)
    readonly property int glanceBeat:(clock+Math.floor(seed/7))%(80+seed%147)
    readonly property bool resting:(waiting || !charging && !drilling) && standing && bird.grounded && !impact && !lying
    // Small scenes, each bird at its own time. They begin only once it has been calm. When the calm ends the scene
    // stops where it is and the pose goes back to normal within four frames, so nothing jumps.
    // 1 peck, 2 preen, 3 ruffle, 4 stretch, 5 look up, 6 look round, 7 hop, 8 wing to the chin, 9 look along the aim,
    // 10 tap a foot, 11 doze
    readonly property bool free:calmFrom>=0 && (pondering ? resting : idle)
    property int begun:0
    property int leftAt:-1000
    property bool ponders:false
    onFreeChanged: { if(free) { begun=Math.max(calmFrom,pondering?clock:0); ponders=pondering } else leftAt=clock }
    onCalmFromChanged: if(calmFrom>=0) begun=calmFrom
    readonly property int now:free ? clock : leftAt
    readonly property real fade:free ? 1 : Math.max(0,1-(clock-leftAt)/4)
    readonly property int lasts:ponders?66:56
    // Every third bird nods off after a long wait, at the start of one of its rounds and never in the middle of a scene.
    readonly property int drowsy:seed%3===0 ? now-(Math.ceil((begun+270+seed)/span)*span-seed) : -1
    property int scene:!fade ? 0 : ponders ? 8+Math.floor(Math.max(0,now-begun)/lasts)%3 :
        drowsy>=0 ? 11 : beat<lasts && now-begun>beat+20 ? 1+(cycle*5+seed)%7 : 0
    property real part:!scene ? 0 : ponders ? Math.max(0,now-begun)%lasts/lasts : beat/lasts
    readonly property bool dozing:scene===11 && free
    readonly property real hold:scene ? fade*Math.min(1,part*6,(1-part)*6) : 0
    readonly property real wave:scene ? fade*Math.sin(part*Math.PI*6) : 0
    property bool dozed:false
    onDozingChanged: if(dozing) dozed=true
    readonly property int called:clock-calledAt
    readonly property real snap:called>=0 && called<14 && bird.grounded && bird.anim===0 && !impact ? Math.sin(called/14*Math.PI) : 0
    onCalledChanged: if(called===14 || called<0) dozed=false
    readonly property real bob:(scene===7?6*fade*Math.abs(Math.sin(part*Math.PI*3)):0)+snap*(dozed?8:4)
    readonly property real posture:scene===1?46*Math.max(0,wave):scene===2?-11*hold:scene===4?-15*hold:scene===5?-23*hold:
        scene===8?9*hold:scene===9?-Math.max(-30,Math.min(34,(bird.aim||0)*.45))*hold:scene===11?fade*Math.min(1,drowsy/12)*(13+2*Math.sin(now*.06)):0
    readonly property real shiver:scene===3?hold*Math.sin(clock*2.1):0
    readonly property real shuffle:idle && free && !scene && beat>=lasts && beat<lasts+18 && (cycle+seed)%4!==0 ? Math.sin((beat-lasts)*Math.PI/18)*((cycle+seed)%2?1:-1) : 0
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
            x:pose.shuffle*1.5+pose.shiver*.7
            y:parent.height-height*244/256 + (pose.impact ?
                (pose.head?14:pose.side?(pose.front?6:4):0)*(1-pose.release)-pose.pop*(pose.head?9:4) :
                0)-pose.shuffle-pose.bob
            transform: Scale {
                origin.x:pose.width/2; origin.y:pose.height*244/256
                xScale:1+pose.squash*.65+.09*Math.abs(pose.shiver)
                yScale:1-pose.squash+pose.pop*.09+pose.snap*.1+(pose.resting?(pose.dozing?.045:.03)*Math.sin((pose.clock+pose.seed)*(pose.dozing?.05:.078+pose.seed%40*.001)):0)
            }
            FlockBird {
                anchors.fill:parent
                dark:pose.bird.team===1; mirrored:pose.bird.facing<0!==(pose.scene===6 && pose.part>.2 && pose.part<.8)
                clock:pose.tick+pose.seed%19
                walking:pose.gait>0; stride:pose.gait
                flying:pose.bird.anim===2 && !pose.bird.knocked && !pose.drilling
                blink:pose.dozing || pose.scene===2 && pose.wave>.3 || pose.scene===3 || pose.resting && (pose.clock+pose.seed)%(74+pose.seed%108)<4
                glance:pose.scene===2 ? -6*pose.hold : pose.resting && pose.glanceBeat<21 ? -5*Math.min(1,pose.glanceBeat/3,(21-pose.glanceBeat)/4) : 0
                slap:pose.bird.anim===8?Math.sin(Math.PI*pose.bird.animTick/15):0
                preen:pose.scene===2?pose.hold*(.6+.4*pose.wave):pose.scene===4?-1.5*pose.hold:pose.scene===8?pose.hold*(3+.12*Math.sin(pose.clock*.35)):pose.scene===7?pose.fade*Math.abs(Math.sin(pose.part*Math.PI*6)):Math.abs(pose.shiver)*.5
                leg:pose.scene===10?26*pose.hold*Math.abs(pose.wave):0
                lean:pose.tool===10?(pose.charging?43:28):pose.bird.anim===9?42*(1-pose.bird.animTick/15):pose.firing?-(pose.bird.anim===5?20:16)*pose.kick:pose.tossing?15*Math.sin(pose.bird.animTick*.31):pose.drilling?19+Math.sin(pose.tick*1.57)*16:pose.shuffle*5+pose.posture
                gripping:pose.shown>=0 && pose.shown<=3 && pose.scene!==8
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
        model:pose.dozing?2:0
        Text {
            required property int index
            readonly property real rise:((pose.clock+index*34)%68)/68
            x:pose.width*(pose.bird.facing<0?.12:.72)+4*Math.sin(rise*5); y:pose.height*(.16-.62*rise)
            text:"z"; font.bold:true; font.pixelSize:7+4*rise; color:"white"; style:Text.Outline; styleColor:"#40405a"
            opacity:Math.sin(rise*Math.PI)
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
