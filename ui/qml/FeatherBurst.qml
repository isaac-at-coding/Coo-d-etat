import QtQuick
Item {
    id: burst
    required property bool dark
    required property bool stopped
    required property var game
    required property var fallenBird
    readonly property int revision:game.drawnCraters+100000*(game.st.edge||0)
    // Use the same integer discs as the simulation, including any later tunnel cuts.
    function floorAt(column,from) {
        const hm=game.lvl?.heightmap
        if(!hm || column<0 || column>=hm.length) return Infinity
        const edge=game.st.edge||0
        if(column<edge || column>=hm.length-edge) return Infinity
        let y=Math.ceil(from)
        function surface(start){
            let best=Math.max(start,hm[column])
            for(const b of game.lvl.blocks||[])
                if(column>=b[0] && column<b[0]+b[2] && start<b[1]+b[3])best=Math.min(best,Math.max(start,b[1]))
            return best
        }
        y=surface(y)
        const cuts=game.fr?.craters || []
        for(let i=0;i<cuts.length;i++){
            const cr=cuts[i], dx=column-cr[0], dy=y-cr[1]
            const h2=cr[2]*cr[2]-dx*dx
            if(dy*dy<=h2){
                y=surface(cr[1]+Math.floor(Math.sqrt(h2))+1)
                i=-1
            }
        }
        return y>=game.rh ? Infinity : y
    }
    Repeater {
        model:13
        Item {
            id: feather
            readonly property real endX:Math.sin(index*12.78)*(8+index)
            property real vy:-2.5-(index%6)*.36
            property int age:0
            property bool resting:false
            property int lastRevision:-100
            property real floorY:0
            property real altitude:-10
            x:endX*Math.min(1,age/10)+Math.sin(age*.4+index)*Math.max(0,1-age/12)*2
            y:altitude
            rotation:resting?Math.sin(index*3.8)*32:age*(index%2?18:-21)
            visible:burst.fallenBird && burst.fallenBird.y+altitude < burst.game.featherLimit
            Timer {
                interval:23;repeat:true
                running:feather.visible && !burst.stopped && (!feather.resting || feather.lastRevision!==burst.revision)
                onTriggered:{
                    const bird=burst.fallenBird
                    if(feather.lastRevision!==burst.revision || feather.age<=12){
                        feather.floorY=burst.floorAt(Math.round(bird.x+feather.x),bird.y+feather.altitude)-bird.y-1.45
                        feather.lastRevision=burst.revision
                    }
                    feather.age++
                    feather.vy=Math.min(6,feather.vy+.29)
                    const next=feather.altitude+feather.vy
                    feather.resting=feather.vy>0 && next>=feather.floorY
                    feather.altitude=feather.resting?feather.floorY:next
                    if(feather.resting) feather.vy=0
                }
            }
            Rectangle {x:-3.7;y:-1.5;width:7.4;height:2.9;radius:1.45;color:index%3===0?"#fffdf0":burst.dark?"#585876":"#bcc6dc";antialiasing:true}
            Rectangle {x:-4.7;y:-.23;width:6.5;height:.46;color:"#f9f4e4"}
        }
    }
}
