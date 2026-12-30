import QtQuick
import "District.js" as District
import QtQuick.Controls
import QtQuick.Layouts
import Logos.Theme
import Logos.Controls

CooShell {
    id: root
    property int skyStyle: 1
    width: 1180
    height: 760
    coreName: "coo_d_etat_core"
    title: "Coo d'État"
    blurb: "Turn-based 2D pigeon artillery across destructible Islands, Canyons, and City skylines generated from the game seed. Account for gradual wind, flap-jump across ledges, dodge mines, and wipe out the rival flock."
    help: "←→/AD walk · ↑↓/WS aim · Z/Enter flap-jump (2x) · Space fire/charge · 1–9 select · X slap · B Fowlitzer · Q cycle · H guide · F fuse · +/- zoom · P pause"
    panelWidth: 260

    property real lastX: rw/2
    property real lastY: rh/2
    property var names: []
    readonly property int selected: st.weapon || 0
    property int targetSlot: -1
    readonly property bool targeting: myTurn && selected===5 && targetSlot<0 && !!st.airdropAmmo
    property bool reverseDrop: false
    property int dropX: -1
    property real oldZoom: 1
    onTargetingChanged: {
        if (targeting) {
            oldZoom=zoom; intro.stop(); manual=false; zoom=1; kFire=false
        } else { zoom=oldZoom; dropX=-1 }
    }
    property bool pulse: false
    property bool guide: false
    property bool manual: false
    property real panX: 0
    property real panY: 0
    // Clock the display independently of IPC callbacks. Two earlier snapshots
    // absorb jitter without extrapolating through terrain or sending extra inputs.
    property var prevFrame:null
    property var olderFrame:null
    property real renderTick:0
    property real strikeX:-1
    property real strikeY:0
    function animateMotion(dt){
        if(!fr)return
        const gap=fr.tick-renderTick
        if(gap<=0)return
        // Ease towards a one-tick buffer. Allow accelerated multiplayer replay.
        const rate=gap>2.5 ? Math.min(3,gap/1.6) : 1+.06*(gap-1.55)
        renderTick=Math.min(fr.tick,Math.max(olderFrame?.tick??0,renderTick+dt*30*rate))
    }
    function sample(value,prev,older){
        if(prev===undefined || !prevFrame || !fr)return value
        const t=prevFrame.tick
        if(older!==undefined && olderFrame && renderTick<t)
            return prev+(older-prev)*Math.min(1,(t-renderTick)/Math.max(1,t-olderFrame.tick))
        return prev+(value-prev)*Math.max(0,Math.min(1,(renderTick-t)/Math.max(1,fr.tick-t)))
    }
    function displayCoord(i,p,axis){
        const prev=prevFrame?.pigeons[i]
        if(!p || !prev || !p.alive || p.inRocket || prev.inRocket ||
           Math.abs(prev[axis]-p[axis])>32) return p?.[axis]||0
        const old=olderFrame?.pigeons[i]
        if(prev[axis]===p[axis] && old?.[axis]===p[axis])return p[axis]
        return sample(p[axis],prev[axis],old?.inRocket ? undefined : old?.[axis])
    }
    // Shots can change list index on impact. Cluster fragments share a launch
    // tick but each has a distinct fixed horizontal speed.
    function matchShot(frame,shot){
        if(!frame || !shot || !fr)return null
        const age=shot.age-(fr.tick-frame.tick)
        return frame.projectiles.find(p=>p.age===age && p.wep===shot.wep &&
            p.bomblet===shot.bomblet && (!p.bomblet || p.vx===shot.vx))
    }
    function updateStrike(f){
        const ad=f.airdrops?.[0]
        if(!ad && !f.projectiles?.some(p=>p.wep===5)){strikeX=-1;return}
        const centre=ad?.targetX ?? strikeX
        if(strikeX<0){
            strikeX=centre
            strikeY=rh/2
            let distance=100
            for(const p of f.pigeons) {
                const d=Math.abs(p.x-centre)
                if(p.alive && d<distance){distance=d;strikeY=p.y-12}
            }
        }
        // Hold on the latest victim even after the formation flies past.
        for(let i=0;i<f.pigeons.length;i++){
            const p=f.pigeons[i]
            if(p.hp<prevFrame?.pigeons[i]?.hp && Math.abs(p.x-centre)<160){
                strikeX=p.x;strikeY=p.y-12
            }
        }
    }
    property int sceneTick: 0
    property real sceneRemainder: 0
    property int clockTurn: -1
    property double rivalStarted: 0
    property int rivalSeconds: 0
    readonly property bool spectator: networkDuel && rivalTurn
    FrameAnimation {
        running: root.screen==="play" && root.activeNow && !root.paused
        onTriggered: {
            root.animateMotion(frameTime)
            worldLayer.glide(frameTime)
            root.sceneRemainder+=Math.min(frameTime,0.1)*30
            const ticks=Math.floor(root.sceneRemainder)
            if(!ticks)return
            root.sceneRemainder-=ticks
            root.sceneTick+=ticks
            if(root.spectator && !root.fr?.waiting && root.st.phase===0){
                const now=Date.now()
                if(root.clockTurn!==root.st.turns){
                    root.clockTurn=root.st.turns
                    root.rivalStarted=now
                    root.rivalSeconds=root.st.turnSec
                }
                const limit=root.info?.params?.turnSeconds || 20
                root.rivalSeconds=Math.max(0,Math.min(root.rivalSeconds,root.st.turnSec,limit-Math.floor((now-root.rivalStarted)/1000)))
            }
        }
    }
    readonly property bool rivalTurn: screen==="play" && !localDuel && st.activeTeam!==side
    readonly property bool myTurn: screen==="play" && !fr?.waiting && st.phase===0 && (localDuel || st.activeTeam===side)
    serialInput: localDuel || networkDuel || targetSlot>=0 || pulse
    function assignNames(birds) {
        const pools = [["Marie Antoinest", "Mikhail Gorbachirp", "Cleoflapper", "Liz Crust", "Cooligula", "Richard the Bird", "King Breadward", "Margaret Hatcher", "Boris Swanson", "King Owl-fonso", "Mitch McCawnell", "Nancy Peloafsi", "Cluck Schumer", "Ted Coos", "Gavin Coosom", "Scott Pheasant", "Emperor Birdinand", "John Flock"], ["Oliver Crumbwell", "Fidel Castcrow", "Joseph Starling", "Genghis Crumb", "Nayib Beak-ele", "Michael Coolins", "Captain Cawvalho", "Teddy Roostevelt", "Guy Hawkes", "Martin Coother", "Birdie Sanders", "Hal Wingey", "Julian Aswange", "Eric Coos", "Nick Szacrow", "Edward Crowden", "Heron Swartz"]]
        let seed=parseInt(info?.nameSeed||"0",16)
        names=birds.map(p=>{
            const pool=pools[p.team]
            seed=seed*16807%2147483647
            return pool.splice(Math.floor((info?.nameSeed?seed/2147483647:Math.random())*pool.length),1)[0]
        })
    }
    function choose(i) {
        if (!myTurn || paused || st.charging || kFire || i<0 || i>=weapons.length) return
        const key=weapons[i].ammoKey
        if (st.secondShot || (i===4 && st.planted) || (key && !st[key])) return
        targetSlot=i===selected ? -1 : i
    }
    function clearKeys() {
        kLeft=kRight=kAimUp=kAimDown=kJump=kFire=kNextWep=kAction=false
    }
    function changeZoom(d) {
        zoom=Math.max(1,Math.min(3,zoom+d))
        if (zoom===1) manual=false
    }
    onPausedChanged: if (!paused) { guide=false; forceActiveFocus() }
    onMyTurnChanged: { targetSlot=-1; manual=false }
    inputFn: function () {
        if(root.networkDuel && (!root.activeNow || root.paused || root.fr?.waiting || root.rivalTurn))return {}
        if (root.targeting && root.dropX>=0) {
            const x=root.dropX // Hold until the simulation acknowledges the action.
            return { dropX:x, reverse:root.reverseDrop }
        }
        const cycling=root.targetSlot>=0 && root.myTurn && root.targetSlot!==root.selected
        if(cycling) return {slot:root.targetSlot}
        root.pulse=!root.pulse && root.kNextWep
        if (root.pulse) root.kNextWep=false
        return {
            left: root.kLeft, right: root.kRight, aimUp: root.kAimUp, aimDown: root.kAimDown,
            jump: root.kJump, fire: (root.kFire || ((root.selected===7 || root.selected===8) && root.fr.tick<root.toolPressUntil)) && !cycling && root.selected!==5, nextWep: root.pulse, action: root.kAction
        }
    }
    keyFn: function (e, down) { return root.key(e, down) }
    whyText: function (f) {
        if (f.why === "defeated") return "Your flock was wiped out."
        if (f.why === "draw") return "Mutual feathering!"
        if (f.why === "timeout") return "Time is up."
        if (f.why === "you left") return "You left the match."
        return f.why
    }
    wonText: function (f) { return "Coo complete in " + f.seconds + " s" }

    prepareFn: function (info, done, fail) {
        prevFrame=null; olderFrame=null; renderTick=0; strikeX=-1; clockTurn=-1; sceneTick=0; toolPressUntil=-1; smoke=[]; reloadTimer.stop(); prior=null; lastPeck=-20; waterLosses=0; splashView.stop(); terrainCanvas.applied=-1; root.reverseDrop=false; root.lvl = null; root.drawnCraters = -1; root.zoom = 1.0; root.manual=false; root.names=[]; root.clearKeys(); root.targetSlot=-1; root.pulse=false; root.guide=false; intro.restart()
        root.call("level", [info.gameId], function (raw) {
            const t = root.parse(raw)
            if (!t || !t.ok) { fail("No map: " + ((t && t.error) || "no answer")); return }
            root.lvl = t
            terrainCanvas.requestPaint()
            done()
        })
    }
    property var smoke:[]
    Timer {id:reloadTimer;interval:480;onTriggered:if(root.audible)root.cue("reload")}
    Timer {id:attachTimer;interval:120;onTriggered:if(root.audible && root.st.hookX>=0)root.cue("hook")}
    readonly property bool resultVisible:screen==="over" && !showingSplash
    onResultVisibleChanged: if(resultVisible) cue(fr?.won?"victory":"defeat")
    property int waterLosses:0
    showingSplash:splashView.running && !!root.fr?.over
    Timer {id: splashView; interval:2100}
    onFrame: function (f) {
        if(root.localDuel && prior && prior.stats.activeTeam!==f.stats.activeTeam){
            root.clearKeys();root.toolPressUntil=-1;root.targetSlot=-1
        }
        const lost=f.pigeons.filter(p=>p.submerged).length
        if(lost>waterLosses){splashView.restart()}
        if (!prior || prior.tick!==f.tick) {
            const rocket=f.projectiles.find(shot=>shot.wep===0)
            if (rocket || smoke.length) {
                const trail=smoke.filter(point=>f.tick-point.tick<10)
                if (rocket && (!trail.length || f.tick-trail[trail.length-1].tick>=2)) trail.push({x:rocket.x,y:rocket.y,tick:f.tick})
                smoke=trail
            }
        }
        if(!prior || f.tick<prior.tick || f.tick-prior.tick>6){
            olderFrame=null; prevFrame=null; renderTick=f.tick
        } else if(f.tick>prior.tick){
            olderFrame=prevFrame
            prevFrame=prior
        }
        updateStrike(f)
        if(!prior){ worldLayer.followX=cameraFocusX(); worldLayer.followY=cameraFocusY() }
        audioFrame(f)
        waterLosses=lost
        if (root.names.length===0 && f.pigeons) root.assignNames(f.pigeons)
        if (root.selected===root.targetSlot || !root.myTurn) root.targetSlot=-1
        if (!root.rivalTurn || worldLayer.tracking) {
            root.lastX=root.cameraFocusX()
            root.lastY=root.cameraFocusY()
        }
        const cr = f.craters || []
        if (cr.length !== root.drawnCraters || terrainCanvas.edge!==(f.stats.edge||0)) {
            terrainCanvas.edge=f.stats.edge||0
            root.drawnCraters = cr.length
            terrainCanvas.requestPaint()
        }

    }

    Timer { id: intro; interval: 1050; onTriggered: if (root.screen==="play" && !root.manual && root.zoom===1 && !root.paused) root.zoom=1.72 }
    property var lvl: null
    property int drawnCraters: -1
    property real zoom: 1.0
    property bool kLeft: false; property bool kRight: false
    property bool kAimUp: false; property bool kAimDown: false
    property int toolPressUntil:-1
    property bool kJump: false; property bool kFire: false
    property bool kNextWep: false; property bool kAction: false

    readonly property var st: root.fr && root.fr.stats ? root.fr.stats : ({})
    readonly property int rw: root.lvl && root.lvl.w ? root.lvl.w : 448
    readonly property int rh: root.lvl && root.lvl.h ? root.lvl.h : 252
    readonly property int curEnv: root.lvl && root.lvl.env !== undefined ? root.lvl.env : 0
    readonly property real featherLimit:curEnv===0 ? waterLine : terrainCanvas.height+9
    property real waterLine:st.waterY ?? 408
    Behavior on waterLine {
        enabled:root.screen==="play" && root.curEnv===0 && !root.paused
        NumberAnimation { duration:40; easing.type:Easing.Linear }
    }
    readonly property int elapsed:(fr?.tick||0)-(st.suddenTick||9000)
    readonly property int quake:curEnv===2 && elapsed>=0 ? elapsed%240 : 240
    readonly property var envNames: ["ISLAND", "CANYON", "CITY SKYLINE"]

    readonly property var weapons: [
        { name: "POOZOOKA", icon: "", ammoKey: "" },
        { name: "GRENADE",   icon: "assets/hud/grenade.png",       ammoKey: "" },
        { name: "SHOTGUN",   icon: "assets/hud/shotgun.png",       ammoKey: "" },
        { name: "CLUSTER",   icon: "assets/hud/cluster.png",       ammoKey: "clusterAmmo" },
        { name: "MINE",      icon: "assets/hud/mine.png",          ammoKey: "mineAmmo" },
        { name: "AIRDROPPINGS",   icon: "",       ammoKey: "airdropAmmo" },
        { name: "KAMIKAZE", icon: "assets/hud/homing-pigeon.png", ammoKey: "kamikazeAmmo" },
        { name: "HOOK", icon:"",ammoKey:"" },
        { name: "PECK", icon:"",ammoKey:"" },
        { name: "WING SLAP", icon:"",ammoKey:"" },
        { name: "FOWLITZER", icon:"assets/hud/fowlitzer.png",ammoKey:"fowlitzerAmmo" }
    ]

    readonly property var blastScales: [0.8333, 0.6667, 0.4167, 0.1667, 1.0]
    readonly property real pigeonSpriteSize: 32

    function pad2(n) { return n < 10 ? "0" + n : String(n) }

    property bool music:true
    property bool sounds:true
    property var prior:null
    property var peaks:[]
    property int lastPeck:-20
    property var effects:({})
    property bool audioAvailable:true
    readonly property bool audible: activeNow && !paused && screen==="play" && !fr?.waiting
    readonly property string score: audible && music ? "march" : ""
    readonly property string ambience: audible && sounds && lvl ? ["coast","gust","city"][curEnv] : ""
    readonly property string flight: {
        if (!audible || !sounds || !fr) return ""
        for (const projectile of fr.projectiles || []) {
            switch(projectile.wep) {
            case 0: case 6: return "rocket"
            case 5: return "rainfall"
            case 10: if(projectile.vy>0 && projectile.impactIn>0) return "mortar"; break
            }
        }
        return ""
    }
    readonly property string chargingSound: audible && sounds && st.charging ? (selected===3 ? "clusterPin" : selected===1 ? "pin" : [0,10].includes(selected) ? "charge" : "") : ""
    property var playing:({})
    function clip(name,loops){
        if(!audioAvailable) return
        if(typeof logos!=="undefined" && typeof logos.clip==="function") {logos.clip(name,loops); return}
        if(engineAudio) { engineClip(name,loops); return }
        try {
            if(!effects[name]){
                if(loops===-2) return
                const sound=Qt.createQmlObject('import QtMultimedia; SoundEffect { volume:0.65 }',root)
                if(name==="victory" || name==="defeat") sound.volume=0.65*0.70
                if(name==="march") sound.volume=0.65*0.60
                sound.source=Qt.resolvedUrl("assets/sfx/"+name+".wav")
                effects[name]=sound
            }
            const effect=effects[name]
            if(loops===-2) effect.stop()
            else {
                effect.loops=loops===-1 ? -2 : 1 // QSoundEffect::Infinite
                effect.play()
            }
        } catch(err) { audioAvailable=false; console.warn("Audio unavailable",err) }
    }
    // Basecamp gives views no sound player, so the engine plays the clips.
    property bool engineAudio:typeof logos!=="undefined" && logos!==null && typeof logos.callModuleAsync==="function"
    readonly property string soundFolder: {
        const path=decodeURIComponent(String(Qt.resolvedUrl("assets/sfx")).replace(/^file:\/\//,""))
        return Qt.platform.os==="windows" && /^\/[A-Za-z]:\//.test(path) ? path.slice(1) : path
    }
    function engineClip(name,loops){
        const weapon=name==="mortar" ? 10 : name==="kamikaze" ? 6 : -1
        const remaining=weapon>=0 ? fr?.projectiles?.find(p=>p.wep===weapon)?.impactIn : 0
        const request={folder:soundFolder,name:name,loops:loops,impactTicks:remaining||0}
        // A delayed reply for one effect must not disable the native mixer.
        call("sound",[JSON.stringify(request)],function(raw){})

    }
    function channel(key,name,repeat){
        const old=playing[key]
        if(old===name) return
        if(old) clip(old,-2)
        playing[key]=name
        if(name) clip(name,repeat?-1:0)
    }
    onScoreChanged: channel("music",score,true)
    onAmbienceChanged: channel("ambient",ambience,true)
    readonly property string scream: audible && sounds && fr?.projectiles?.some(p=>p.wep===6) ? "kamikaze" : ""
    onScreamChanged: channel("scream",scream,true)
    onFlightChanged: channel("flight",flight,flight!=="mortar")
    onChargingSoundChanged: { channel("charge",chargingSound==="charge"?"charge":"",false); if(chargingSound==="pin" || chargingSound==="clusterPin")cue(chargingSound) }
    property var usedCues:({})
    function hush(){
        for(const name in usedCues) clip(name,-2)
        usedCues={}
    }
    onSoundsChanged: if(!sounds) hush()
    onAudibleChanged: if(!audible && screen!=="over") hush()
    Component.onDestruction: {
        for(const key in playing) if(playing[key]) clip(playing[key],-2)
        hush()
    }
    function cue(name){
        if(!sounds || paused || !activeNow) return
        usedCues[name]=true
        clip(name,0)
    }
    function audioFrame(f){
        const a=prior; prior=f
        let splash=-1, died=false
        for(let i=0;i<f.pigeons.length;i++){
            const b=f.pigeons[i], before=a?.pigeons[i]
            if(!before || b.grounded) peaks[i]=b.y
            else peaks[i]=Math.min(peaks[i],b.y)
            if(before?.alive && !b.alive) died=true
            if(b.submerged && !before?.submerged) splash=Math.max(splash,b.y-peaks[i])
        }
        if(splash>=0) cue(splash>70?"splashBig":splash>26?"splash":"splashSmall")
        if(a && f.stats.waterHits>a.stats.waterHits) cue("plop")
        if(died) cue("cry")
        else if(a && f.pigeons.some((b,i)=>b.hp<a.pigeons[i]?.hp)) cue("pain"+(1+Math.floor(Math.random()*3)))
        if(a && f.pigeons.some((b,i)=>b.alive && !b.grounded && !b.inRocket && b.y-peaks[i]>=42 && a.pigeons[i].y-peaks[i]<42))cue("fall")
        if(!a || !sounds) return
        const s=f.stats, old=a.stats, p=f.pigeons[s.activePigeon], q=a.pigeons[s.activePigeon]
        // A direct hit can spawn and consume the projectile between displayed frames.
        if(s.fireCount>old.fireCount){
            switch(s.firedWeapon){
            case 0: cue("fire"); break

            case 9: cue(s.slapHit ? "slap" : "missSlap"); break
            case 10: cue("mortarFire"); break
            case 1: case 3: cue("throwBird"); break
            case 2: cue("shotgun"); reloadTimer.restart(); break
            }
        }
        // Crossed tick thresholds survive skipped snapshots without stacking late beeps.
        if(f.mines?.some(m=>m.triggered && [50,40,31,23,16,10,6,3].some(
                n=>m.fuse<=n && m.fuse+f.tick-a.tick>n))) cue("mineBeep")
        if(s.hookX>=0 && old.hookX<0){cue("rope");attachTimer.restart()}
        if(s.hookX<0 && old.hookX>=0){clip("rope",-2);cue("release")}
        // Give every cluster fragment a separate mixer voice.
        const impacts=new Set()
        for(const blast of f.blasts){
            const [, , radius, ttl, duration, kind, , clusterShell]=blast
            if(duration-ttl>=f.tick-a.tick) continue
            if(kind===4) impacts.add("mortarBlast")
            else if(clusterShell) impacts.add("clusterBlast")
            else if(kind===2) impacts.add("mineBlast")
            else if(kind===3 && radius===11) cue("smallBang")
            else if(kind===0) impacts.add(radius===64?"mortarBlast":"pooBlast")
            else if(kind===1) impacts.add("grenadeBlast")
            else if(kind!==3 || radius!==8) impacts.add("blast")
        }
        impacts.forEach(name=>cue(name))
        if(s.pecking && f.tick-lastPeck>=6){cue("peck");lastPeck=f.tick}
        else if(s.weapon!==old.weapon && s.phase===0 && s.activePigeon===old.activePigeon) cue("select")
        else if(p && q && p.flaps<q.flaps) cue("flap")
        else if(f.pigeons.some((b,i)=>b.landedAt!==a.pigeons[i]?.landedAt)) cue("land")
    }

    function cameraFocusX() {
        const f = root.fr
        if (!f) return root.rw / 2
        const projs = f.projectiles || []
        if(strikeX>=0) return strikeX
        if (projs.length > 0) {
            const shot=projs[0]
            return sample(shot.x,matchShot(prevFrame,shot)?.x,matchShot(olderFrame,shot)?.x)
        }
        const pgs = f.pigeons || []
        const ap = root.st.activePigeon
        if (ap !== undefined && ap >= 0 && ap < pgs.length && pgs[ap].alive) return displayCoord(ap,pgs[ap],"x")
        return root.rw / 2
    }

    function cameraFocusY() {
        const f = root.fr
        if (!f) return root.rh / 2
        const projs = f.projectiles || []
        if(strikeX>=0) return strikeY
        if (projs.length > 0) {
            const shot=projs[0]
            return sample(shot.y,matchShot(prevFrame,shot)?.y,matchShot(olderFrame,shot)?.y)
        }
        const pgs = f.pigeons || []
        const ap = root.st.activePigeon
        if (ap !== undefined && ap >= 0 && ap < pgs.length && pgs[ap].alive) return displayCoord(ap,pgs[ap],"y") - 12
        return root.rh / 2
    }

    onActiveFocusChanged: if (!activeFocus) {
        kLeft = kRight = kAimUp = kAimDown = kJump = kFire = kNextWep = kAction = false
    }
    function key(e, down) {
        const k = e.key
        if (paused && down) {
            if (k===Qt.Key_Escape || k===Qt.Key_P || k===Qt.Key_H) paused=false
            return true
        }
        if(down && k===Qt.Key_Escape){ clearKeys(); guide=false; paused=true; return true }
        if((targeting || targetSlot===5) && down && k===Qt.Key_R){ reverseDrop=!reverseDrop; return true }
        if(down && k>=Qt.Key_1 && k<=Qt.Key_9) { choose(k-Qt.Key_1); return true }
        if(down && (k===Qt.Key_H || k===Qt.Key_Question)) {guide=true; paused=true; return true}
        if(down && (k===Qt.Key_X || k===Qt.Key_B)) { choose(k===Qt.Key_X?9:10);return true }
        if(down && k===Qt.Key_0) {intro.stop(); manual=false; zoom=1; return true}
        if(down && k===Qt.Key_C) {manual=false; zoom=1.72; return true}
        if (k === Qt.Key_Left || k === Qt.Key_A) root.kLeft = down
        else if (k === Qt.Key_Right || k === Qt.Key_D) root.kRight = down
        else if (k === Qt.Key_Up || k === Qt.Key_W) root.kAimUp = down
        else if (k === Qt.Key_Down || k === Qt.Key_S) root.kAimDown = down
        else if (k === Qt.Key_Z || k === Qt.Key_Return || k === Qt.Key_Enter) root.kJump = down
        else if (k === Qt.Key_Space) {
            root.kFire=down
            if(down && (selected===7 || selected===8)) toolPressUntil=(fr?.tick||0)+3
        }
        else if (k === Qt.Key_Tab || k === Qt.Key_Q) { if(down && myTurn && !st.charging) { targetSlot=-1; kNextWep=true } }
        else if (k === Qt.Key_F || k === Qt.Key_Shift) root.kAction = down
        else if (down && (k === Qt.Key_Equal || k === Qt.Key_Plus)) root.changeZoom(.2)
        else if (down && k === Qt.Key_Minus) root.changeZoom(-.2)
        else return false
        return true
    }

    function traceCrater(c, cx, cy, rad, scaleMult) {
        const segs = 36
        c.beginPath()
        for (let s = 0; s <= segs; s++) {
            const ang = (Math.PI * 2 * (s % segs)) / segs
            const jag = 1.0 + 0.014 * Math.sin(ang * 5 + cx * 0.13) + 0.009 * Math.cos(ang * 8 - cy * 0.11)
            const rr = (rad + 0.35) * jag * scaleMult
            const px = cx + 0.5 + Math.cos(ang) * rr
            const py = cy + 0.5 + Math.sin(ang) * rr
            if (s === 0) c.moveTo(px, py)
            else c.lineTo(px, py)
        }
        c.closePath()
    }

    function paintTerrain(c) {
        c.clearRect(0, 0, rw, rh)
        const t = root.lvl
        if (!t || !t.heightmap) return
        const hm = t.heightmap
        const env = t.env || 0

        if(env!==0){
            c.save();District.paint(c,t,terrainCanvas.height);c.restore()
            District.shade(c,t)
            return
        }

        District.shade(c,t)
        // Main terrain polygon
        c.save()
        c.beginPath()
        c.moveTo(0, rh)
        for (let x = 0; x < hm.length; x++) {
            if (x && Math.abs(hm[x]-hm[x-1])>6) c.lineTo(x,hm[x-1])
            c.lineTo(x,hm[x])
        }
        c.lineTo(rw,hm[hm.length-1])
        c.lineTo(rw, rh)
        c.closePath()

        const baseGrad = c.createLinearGradient(0, rh * 0.45, 0, rh)
        baseGrad.addColorStop(0, "#ce8045")
        baseGrad.addColorStop(0.55, "#a15532")
        baseGrad.addColorStop(1, "#522939")
        c.fillStyle = baseGrad
        c.fill()
        const texUrl = Qt.resolvedUrl("assets/terrain/earth.png").toString()
        if (terrainCanvas.isImageLoaded(texUrl)) {
            c.save()
            c.clip()
            c.globalAlpha = .39
            for(let ty=0;ty<rh;ty+=180)
                for(let tx=-((ty/180)*73%180);tx<rw;tx+=180)
                    c.drawImage(texUrl,tx,ty,180,180)
            c.restore()
        }

        if (env===0) {
            c.save()
            c.clip()
            let seed=173+hm[145]
            function rnd(){ seed=seed*16807%2147483647; return seed/2147483647 }
            // Small patches of gravel and larger stones break up the repeated earth tile.
            for(let i=0;i<180;i++) {
                let x=Math.floor(rnd()*rw), y=hm[x]+23+rnd()*185
                if(y>rh) continue
                let r=2+Math.pow(rnd(),3)*11
                for(let k=0;k<3;k++){
                    c.save(); c.translate(x,y); c.rotate(rnd()-.5); c.scale(r,r*.72)
                    c.fillStyle="rgba(79,37,38,.4)"
                    c.beginPath(); c.moveTo(-1,.3); c.lineTo(-.62,-.71); c.lineTo(.2,-1)
                    c.lineTo(.86,-.48); c.lineTo(1,.36); c.lineTo(.36,.82); c.lineTo(-.68,.72); c.closePath(); c.fill()
                    c.fillStyle=rnd()>.5?"#bb7551":"#995439"
                    c.translate(0,-.18); c.fill()
                    c.fillStyle="rgba(255,198,126,.38)"
                    c.beginPath(); c.moveTo(-.94,.04); c.lineTo(-.62,-.71); c.lineTo(.2,-1); c.lineTo(.7,-.59); c.lineTo(-.25,-.42); c.fill()
                    c.restore()
                    x+=r*1.5; y+=rnd()*10-5; r*=.52
                }
            }
            for(let x=0;x<hm.length;x++) {
                const y=hm[x], d=13+3*Math.sin(x*.19)+2*Math.cos(x*.51)+3*Math.cos(x*.088)
                const bank=Math.min(9,Math.abs(hm[Math.min(x+3,rw-1)]-y))
                c.fillStyle="rgba(87,37,28,.5)"; c.fillRect(x,y,1,d+bank+8+rnd()*3)
                c.fillStyle="#bd6939"; c.fillRect(x,y,1,d+bank+4)
                c.fillStyle="#477132"; c.fillRect(x,y,1,d+bank)
                c.fillStyle="#6ea22e"; c.fillRect(x,y,1,d*.78+bank*.8)
                c.fillStyle="#95c933"; c.fillRect(x,y,1,d*.49+bank*.4)
                c.fillStyle="#c5e64f"; c.fillRect(x,y,1,3+rnd()*2)
            }
            c.restore()
        }
        // Top surface rim & biome accents
        c.lineWidth = 3.5
        c.strokeStyle = "#c5e64f"
        c.beginPath()
        let drawing = false
        for (let x = 0; x < hm.length; x++) {
            if (hm[x] < rh - 2) {
                if (!drawing) { c.moveTo(x, hm[x] + 1); drawing = true }
                else c.lineTo(x, hm[x] + 1)
            } else {
                drawing = false
            }
        }
        c.stroke()

        if (env === 0) {
            c.strokeStyle = "#a6cc35"
            c.lineWidth = 1.1
            for (let x = 6; x < hm.length - 6; x += 5) {
                if (hm[x] < rh - 5) {
                    const h = hm[x]
                    if(x%7===0 && Math.abs(hm[x-3]-hm[x+3])<8){
                        for(let j=-3;j<=3;j++){
                            const len=4+Math.sin(j*51+x)*3+(x%4)
                            c.fillStyle=["#448e42","#72b332","#a2d33a"][(j+3)%3]
                            c.beginPath(); c.moveTo(x-2,h+2)
                            c.quadraticCurveTo(x+j,h-len,x+j*2.5,h-len+Math.abs(j))
                            c.quadraticCurveTo(x+j*1.4,h-len*.25,x+2,h+2); c.fill()
                        }
                    }
                    if(x%13===0 && Math.abs(hm[x-4]-hm[x+4])<6){
                        c.fillStyle="#fff5db"
                        for(let i=0;i<5;i++){
                            c.beginPath(); c.arc(x+Math.sin(i*1.257)*2,h-4+Math.cos(i*1.257)*2,1.6,0,6.29); c.fill()
                        }
                        c.fillStyle="#ffac21"; c.beginPath(); c.arc(x,h-4,1.5,0,6.29); c.fill()
                    }
                    c.beginPath()
                    c.moveTo(x, h + 1); c.lineTo(x - 1.5, h - 2)
                    c.moveTo(x + 2, h + 1); c.lineTo(x + 3.5, h - 1.5)
                    c.stroke()
                }
            }
        }
        c.restore()

    }

    function carve(c,first) {
        // Subpixel rim variation on the circular collision cut.
        const craters = (root.fr && root.fr.craters) ? root.fr.craters : []
        if (craters.length > 0) {
            c.save()
            c.globalCompositeOperation = "source-atop"
            c.strokeStyle = "rgba(25, 16, 12, 0.72)"
            c.lineWidth = 2.0
            for (let i = first; i < craters.length; i++) {
                const cr = craters[i]
                if(cr[3]){
                    c.fillStyle="rgba(255,254,234,.91)"
                    for(let j=0;j<26;j++){
                        const a=cr[0]+j*2.4,d=cr[2]+(j%5===0?4:0)
                        c.beginPath()
                        c.arc(cr[0]+Math.cos(a)*d,cr[1]+Math.sin(a)*d,1+(j%4)*.84,0,6.29)
                        c.fill()
                    }
                }
                traceCrater(c, cr[0], cr[1], cr[2], 1.04)
                c.stroke()
            }
            c.globalCompositeOperation = "destination-out"
            c.fillStyle = "#000000"
            for (let i = first; i < craters.length; i++) {
                const cr = craters[i]
                traceCrater(c, cr[0], cr[1], cr[2], 1.0)
                c.fill()
            }
            c.restore()
        }
    }

    // Main viewport stage
    Item {
        id: screenBox
        visible: root.lvl !== null
        anchors.fill: parent
        readonly property real baseK: Math.min(width/root.rw,height/root.rh)
        clip: true

        // Environment sky background
        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                GradientStop { position: 0.0; color: root.curEnv === 1 ? "#d67a45" : root.curEnv === 2 ? "#4b6285" : "#4b93c9" }
                GradientStop { position: 0.58; color: root.curEnv === 1 ? "#f2b879" : root.curEnv === 2 ? "#d9a77c" : "#a8d8f0" }
                GradientStop { position: 1.0; color: root.curEnv === 1 ? "#7a3b20" : root.curEnv === 2 ? "#2b3242" : "#e5f4fa" }
            }
        }

        Horizon {
            anchors.fill:parent; visible:root.curEnv!==0
            biome:root.curEnv; climate:root.st.weather||0
            variation:root.lvl?.heightmap?.[102]||0
        }
        Coast {
            styleIndex:root.skyStyle
            visible: root.curEnv===0
            width: parent.width
            height: parent.height
            y: Math.min(0,worldLayer.y + (root.lvl ? root.lvl.waterY : 408)*worldLayer.scale - height)
        }

        Rectangle {
            anchors.fill:parent
            visible:root.curEnv===0 && !!root.st.weather
            gradient:Gradient {
                GradientStop {position:0;color:root.st.weather===1?"#96192840":"#49ffad42"}
                GradientStop {position:.6;color:root.st.weather===1?"#50192840":"#23ffad42"}
                GradientStop {position:.8;color:root.st.weather===1?"#00192840":"#00ffad42"}
            }
        }
        // Camera-transformed world container (supports zoom out to see extra water/abyss and zoom in on action)
        Item {
            id: worldLayer
            width: root.rw
            height: root.rh
            readonly property bool rival: root.rivalTurn && root.st.phase===0
            readonly property bool tracking: !!(root.fr && ((root.fr.projectiles||[]).length || (root.fr.airdrops||[]).length))
            readonly property bool widen: rival && !tracking && (
                Math.abs(root.cameraFocusX()-root.lastX)*screenBox.baseK*root.zoom > screenBox.width*.41 ||
                Math.abs(root.cameraFocusY()-root.lastY)*screenBox.baseK*root.zoom > screenBox.height*.37)
            property real followX: 0
            property real followY: 0
            readonly property real goalX: rival && !tracking ? root.lastX : root.cameraFocusX()
            readonly property real goalY: rival && !tracking ? root.lastY : root.cameraFocusY()
            function glide(dt){
                const weight=1-Math.exp(-Math.min(dt,.08)*(root.st.phase===4?13:10))
                followX=Math.abs(goalX-followX)<.015 ? goalX : followX+(goalX-followX)*weight
                followY=Math.abs(goalY-followY)<.015 ? goalY : followY+(goalY-followY)*weight
            }
            scale: screenBox.baseK * (splashView.running || widen && !root.manual ? 1 : root.zoom)
            Behavior on scale { NumberAnimation { duration: 360; easing.type: Easing.OutCubic } }
            transformOrigin: Item.TopLeft
            function offset(size,span,focus) {
                return span<=size ? (size-span)/2 : Math.max(size-span,Math.min(0,size/2-focus*scale))
            }
            x: offset(screenBox.width,width*scale,root.manual ? root.panX : followX) + (root.quake<20?Math.sin(root.quake*2)*5*(1-root.quake/20):0)
            y: offset(screenBox.height,height*scale,root.manual ? root.panY : followY)
            Rectangle {
                visible:root.curEnv===0; x: -screenBox.width/parent.scale; y:root.waterLine
                width: parent.width+2*screenBox.width/parent.scale; height: screenBox.height/parent.scale
                gradient: Gradient {
                    GradientStop { position: 0; color: "#30bdc4" }
                    GradientStop { position: .2; color: "#1187ab" }
                }
            }
            // High-res terrain canvas with tiled textures & crater carving
            Canvas {
                id: terrainCanvas
                width:root.rw; height:root.rh+(root.curEnv===0?0:Math.max(0,Math.ceil((screenBox.height/Math.max(.01,screenBox.baseK)-root.rh)/2)+2))
                onHeightChanged:{applied=-1;requestPaint()}
                antialiasing: true
                renderStrategy: Canvas.Immediate
                Component.onCompleted: {
                    loadImage(Qt.resolvedUrl("assets/terrain/earth.png"))
                }
                property int applied: -1
                property int edge:0
                onAvailableChanged: if (available) { applied=-1; requestPaint() }
                onImageLoaded: { applied=-1; requestPaint() }
                onPaint: {
                    const c = getContext("2d")
                    const n=root.fr?.craters?.length || 0
                    if (!root.lvl) { applied=-1; return }
                    if (applied<0 || applied>n) {
                        c.reset()
                        root.paintTerrain(c)
                        applied=0
                    }
                    root.carve(c,applied)
                    if(edge>0){
                        c.clearRect(0,0,edge,height)
                        c.clearRect(width-edge,0,edge,height)
                    }
                    applied=n
                }
            }

            Surf {
                stopped:root.paused || !root.activeNow || root.screen==="over"
                visible: root.curEnv===0 && (root.screen==="play" || root.screen==="over")
                margin: Math.max(0, (screenBox.width/screenBox.baseK - root.rw)/2)+16
                x: -margin
                y:root.waterLine-6
                width: root.rw + 2*margin
                height: Math.max(215,screenBox.height/screenBox.baseK/2+408-root.waterLine)
                tick: root.sceneTick
            }

            Loader {
                id:supplyView
                active:!!root.fr?.crate
                readonly property var box: root.fr?.crate
                property real predictedY: 0
                onActiveChanged: predictedY=0
                onXChanged: predictedY=0
                x:box?.x||0
                readonly property var prev:root.prevFrame?.crate
                readonly property var older:root.olderFrame?.crate
                readonly property real descent:box && prev && box.x===prev.x && box.y>=prev.y ?
                    root.sample(box.y,prev.y,older?.x===box.x ? older.y : undefined) : (box?.y||0)
                y:root.spectator && box && !box.landed ? Math.max(descent,Math.min(box.floor??box.y,predictedY)) : descent
                FrameAnimation {
                    running: root.spectator && !!supplyView.box && !supplyView.box.landed && root.activeNow && !root.paused && !root.fr?.waiting
                    onTriggered: supplyView.predictedY=Math.min(supplyView.box.floor??supplyView.box.y,Math.max(supplyView.predictedY,supplyView.box.y)+60*Math.min(frameTime,.1))
                }
                sourceComponent: SupplyCrate {landed:supplyView.y>=supplyView.box?.floor;tick:root.sceneTick+root.sceneRemainder}
            }
            // Move small scene items without redrawing the battlefield.
            Item {
                id:aimMark
                readonly property var bird:root.fr?.pigeons?.[root.st.activePigeon]
                readonly property real rad:(bird?.aim||0)*Math.PI/180
                visible:!!bird?.alive && root.st.phase===0 && ![4,5,9].includes(root.selected)
                x:root.displayCoord(root.st.activePigeon,bird,"x")
                y:root.displayCoord(root.st.activePigeon,bird,"y")-9
                Rectangle {
                    visible:root.st.hookX>=0
                    readonly property real dx:(root.st.hookX||0)-aimMark.x
                    readonly property real dy:(root.st.hookY||0)-aimMark.y
                    width:visible?Math.hypot(dx,dy):0;height:2.4;y:-1.2
                    transformOrigin:Item.Left
                    rotation:Math.atan2(dy,dx)*180/Math.PI
                    color:"#172c43"
                    Rectangle {width:parent.width;height:1.1;anchors.centerIn:parent;color:"#f4c36b"}
                    Rectangle {x:parent.width-2.7;y:-1.5;width:5.4;height:width;radius:3;color:"#d6f5ff"}
                }
                Canvas {
                    width:40;height:40;scale:.5
                    x:Math.cos(aimMark.rad)*30*(aimMark.bird?.facing||1)*(root.selected===10?-1:1)-20
                    y:9-([7,8].includes(root.selected)?9:(root.st.aimHeight||11))-Math.sin(aimMark.rad)*30-20
                    onPaint:{
                        const c=getContext("2d"),cx=10,cy=10
                        c.reset();c.scale(2,2)
                        c.lineCap="round"
                        for(let layer=0;layer<2;layer++){
                            c.strokeStyle=layer?"#fffef2":"#11253e"
                            c.lineWidth=layer?1.25:2.95
                            c.beginPath(); c.arc(cx,cy,4.4,0,Math.PI*2); c.stroke()
                            c.beginPath()
                            for(const d of [-1,1]){
                                c.moveTo(cx+d*3.3,cy);c.lineTo(cx+d*7,cy)
                                c.moveTo(cx,cy+d*3.3);c.lineTo(cx,cy+d*7)
                            }
                            c.stroke()
                        }
                        c.beginPath();c.arc(cx,cy,1.2,0,Math.PI*2)
                        c.fillStyle="#ffd44a";c.fill();c.lineWidth=.65;c.strokeStyle="#142334";c.stroke()
                    }
                }
            }
            Repeater {
                model:root.fr?.mines?.length||0
                Item {
                    id:mine
                    scale:1.3
                    readonly property var dataMine:root.fr?.mines?.[index]
                    x:dataMine?.x||0;y:dataMine?.y||0
                    visible:!!dataMine
                    Canvas {
                        x:-4;y:-6;width:24;height:16;scale:.333333;transformOrigin:Item.TopLeft
                        onPaint:{
                            const c=getContext("2d")
                            c.reset();c.scale(3,3)
                            c.beginPath();c.arc(4,4.5,2.8,Math.PI,0);c.closePath()
                            c.fillStyle="#2b3038";c.fill();c.strokeStyle="#111";c.lineWidth=.7;c.stroke()
                        }
                    }
                    Rectangle {
                        x:-1.1;y:-4.4;width:2.2;height:width;radius:1.1
                        color:mine.dataMine?.triggered ? (root.frameNo&2?"#ffdd44":"#ff2a2a") :
                              mine.dataMine?.armed && !(root.frameNo&16)?"#ff3b3b":"#661a1a"
                    }
                }
            }

            // Pigeons (256x256 sprites anchored at groundAnchor [128, 244])
            Repeater {
                model: root.fr && root.fr.pigeons ? root.fr.pigeons.length : 0
                Item {
                    readonly property var entry: root.fr?.pigeons?.[index] || ({x:0,y:0,dir:1})
                    id:birdDelegate
                    property real fallOffset:0
                    readonly property bool belowStreet:root.curEnv!==0 && !entry.alive && entry.y>=root.rh
                    onBelowStreetChanged: {
                        if(belowStreet) fallOut.restart()
                        else {fallOut.stop(); fallOffset=0}
                    }
                    NumberAnimation {
                        id:fallOut;target:birdDelegate;property:"fallOffset";from:0
                        to:Math.max(45,terrainCanvas.height-root.rh+45)
                        duration:Math.min(850,120+2*(terrainCanvas.height-root.rh))
                        easing.type:Easing.InQuad;paused:running && root.paused
                    }
                    property int previousHp: -1
                    readonly property int hp: entry.hp ?? -1
                    onHpChanged: {
                        if(previousHp>hp && hp>=0 && root.screen==="play"){
                            damage.text="−"+(previousHp-hp); floatUp.restart()
                        }
                        previousHp=hp
                    }
                    Text {
                        id: damage; anchors.horizontalCenter: parent.horizontalCenter
                        opacity:0; z:3; color:"#ffdd72"; font.bold:true; font.pixelSize:15
                        style:Text.Outline; styleColor:"#832c23"
                        ParallelAnimation {
                            id:floatUp
                            NumberAnimation {target:damage;property:"y";from:-5;to:-39;duration:900}
                            NumberAnimation {target:damage;property:"opacity";from:1;to:0;duration:900;easing.type:Easing.InCubic}
                        }
                    }
                    visible: (entry.alive && !entry.inRocket) || fallOut.running || floatUp.running
                    x: root.displayCoord(index,entry,"x") - root.pigeonSpriteSize * 0.5
                    y: root.displayCoord(index,entry,"y") + fallOffset - root.pigeonSpriteSize * (244.0 / 256.0)
                    width: root.pigeonSpriteSize
                    height: root.pigeonSpriteSize

                    BirdPose {
                        anchors.fill:parent
                        visible: (!!entry.alive && !entry.inRocket) || fallOut.running
                        bird:entry; slot:index; tick:entry.anim===1 || !entry.grounded ? root.renderTick : (root.fr?.tick||0)
                        waiting:root.st.activePigeon!==index
                        tool: index===root.st.activePigeon && root.st.phase===0 ? root.selected : -1
                        drilling:index===root.st.activePigeon && !!root.st.pecking
                        charging:!!root.st.charging; aimHeight:root.st.aimHeight||11
                    }
                }
            }

            Repeater {
                model:root.fr?.pigeons?.length || 0
                Loader {
                    readonly property var lost:root.fr?.pigeons?.[index]
                    active:root.curEnv===0 && !!lost?.submerged
                    x:lost?.x || 0; y:root.waterLine
                    sourceComponent:WaterEntry {
                        bird:lost || ({}); tick:root.frameNo; stopped:root.paused
                    }
                }
            }

            Repeater {
                model:root.fr?.pigeons?.length || 0
                Loader {
                    readonly property var fallen:root.fr?.pigeons?.[index]
                    active:!!fallen?.burst
                    x:fallen?.x || 0; y:fallen?.y || 0
                    sourceComponent:FeatherBurst {game:root;fallenBird:fallen;dark:fallen?.team===1;stopped:root.paused}
                }
            }
            Repeater {
                model:root.smoke.length
                Rectangle {
                    readonly property var puff:root.smoke[index]
                    readonly property real age:Math.max(0,root.renderTick-(puff?.tick||0))
                    width:3+age*0.68; height:width; radius:width/2
                    x:(puff?.x||0)-radius
                    y:(puff?.y||0)-radius-age*0.45
                    color:"#e7e6df";opacity:Math.max(0,0.32-age*0.032)
                }
            }
            Repeater {
                model:root.fr?.projectiles?.length || 0
                Item {
                    readonly property var shot:root.fr?.projectiles?.[index]
                    visible:!!shot && shot.wep!==6
                    readonly property var prev:root.matchShot(root.prevFrame,shot)
                    readonly property var older:root.matchShot(root.olderFrame,shot)
                    x:root.sample(shot?.x||0,prev?.x,older?.x)
                    y:root.sample(shot?.y||0,prev?.y,older?.y)
                    readonly property bool dropping:shot?.wep===0 || shot?.wep===5 || shot?.wep===10
                    Image {
                        id: thrown
                        visible:shot?.wep===1 || (shot?.wep===3 && !shot.bomblet)
                        width:8;height:8;x:-4;y:-4
                        source:!visible?"":shot.wep===1?"assets/hud/grenade.png":"assets/hud/cluster.png"
                        rotation:root.sample(shot?.age||0,prev?.age,older?.age)*16;mipmap:true
                    }
                    Text {
                        visible:thrown.visible
                        anchors.horizontalCenter:parent.horizontalCenter
                        y:-13; font.pixelSize:6; font.bold:true; color:"white"
                        text:visible ? String(shot.fuse) : ""
                    }
                    Loader {
                        active:dropping
                        width:shot?.wep===10?18:10;height:width;anchors.centerIn:parent
                        rotation:Math.atan2(shot?.vy||0,shot?.vx||0)*180/Math.PI
                        sourceComponent:Dropping {}
                    }
                    Rectangle {
                        visible:!thrown.visible && !dropping
                        width:shot?.bomblet?4.2:5.8;height:width;radius:width/2
                        anchors.centerIn:parent;antialiasing:true
                        color:"#ff8822";border.width:0.6;border.pixelAligned:false;border.color:"#181818"
                    }
                }
            }
            // Decode small animation frames once, off the render path.
            Repeater {
                model:24
                Image {
                    visible:false; asynchronous:true
                    source:Qt.resolvedUrl("assets/explosions/explosion_"+root.pad2(index+1)+".png")
                }
            }
            // Decode the larger set only when the mortar is in use.
            Repeater {
                model:root.selected===10 || root.fr?.blasts?.some(b=>b[2]===64) ? 24 : 0
                Image {
                    visible:false; asynchronous:true
                    source:Qt.resolvedUrl("assets/fowlitzer/explosion_"+root.pad2(index+1)+".png")
                }
            }
            // Kamikaze rocket_flight sprites
            Repeater {
                model: root.fr && root.fr.projectiles ? root.fr.projectiles.length : 0
                Loader {
                    id: rider
                    readonly property var entry: root.fr?.projectiles?.[index] || ({x:0,y:0})
                    active:entry.wep===6
                    readonly property var prev:active ? root.matchShot(root.prevFrame,entry) : null
                    readonly property var older:active ? root.matchShot(root.olderFrame,entry) : null
                    x:root.sample(entry?.x||0,prev?.x,older?.x)
                    y:root.sample(entry?.y||0,prev?.y,older?.y)
                    // Undo the wind increment applied every second flight tick.
                    readonly property real launchX: (entry.vx||0)-Math.floor((entry.age||0)/2)*(root.fr?.wind||0)
                    readonly property int facing: launchX<0 ? -1 : 1
                    transformOrigin: Item.TopLeft
                    rotation:Math.atan2(entry.vy||0,Math.abs(launchX))*180/Math.PI*facing
                    sourceComponent: RocketBird { transform:Scale { xScale:rider.facing }
                        size:root.pigeonSpriteSize; dark:rider.entry.team===1; tick:root.renderTick }
                }
            }

            // The Airdrop flying squadron (5 flapping pigeons in formation)
            Repeater {
                model: root.fr && root.fr.airdrops ? root.fr.airdrops.length : 0
                Item {
                    readonly property var entry: root.fr?.airdrops?.[index] || ({x:0,y:0,dir:1})
                    x:root.sample(entry.x,root.prevFrame?.airdrops?.[index]?.x,root.olderFrame?.airdrops?.[index]?.x)
                    y: entry.y
                    Repeater {
                        model: 5
                        FlockBird {
                            width:root.pigeonSpriteSize; height:width
                            x:(index-2)*25*entry.dir-width/2
                            y:Math.abs(index-2)*5-height/2
                            flying:true; clock:root.renderTick+index*4; mirrored:entry.dir<0
                            dark:root.st.activeTeam===1
                        }
                    }
                }
            }

            WeatherEffects {
                anchors.fill:parent
                game:root
            }
            // Shared 24-frame V2 Explosions centered on impact
            Repeater {
                model: root.fr && root.fr.blasts ? root.fr.blasts.length : 0
                Image {
                    readonly property var entry: root.fr?.blasts?.[index] ||  [0,0,0,0]
                    readonly property int kind: entry.length > 5 ? entry[5] : 0
                    readonly property int ttl: entry[3]
                    readonly property int maxTtl: entry.length > 4 ? Math.max(1, entry[4]) : 20
                    readonly property int frameIdx: Math.min(24, Math.max(1, Math.floor(((maxTtl - ttl) / maxTtl) * 24) + 1))
                    readonly property real sz: entry[2]===64?212:72 * (root.blastScales[kind] || 0.8333)
                    width: sz; height: sz
                    x: entry[0] - sz * 0.5
                    y: entry[1] - sz * 0.5
                    smooth: true; mipmap: true
                    Repeater {
                        model:entry[6]?13:0
                        Rectangle {
                            required property int index
                            readonly property real t:1-ttl/maxTtl
                            readonly property real distance:sz*(.16+.39*t)*(1-index%3*.14)
                            width:sz*(.04+.013*(index%4));height:width*.73;radius:height/2
                            color:"#fffef1";opacity:Math.min(1,(1-t)*2)
                            x:sz*.5+distance*Math.cos(index*2.4)-width/2
                            y:sz*.5+distance*Math.sin(index*2.4)+sz*.19*t*t-height/2
                            rotation:index*137
                        }
                    }
                    source: Qt.resolvedUrl((entry[2]===64 ? "assets/fowlitzer/" : "assets/explosions/") +
                                           "explosion_" + root.pad2(frameIdx) + ".png")
                }
            }
        }

        FlightHud { visible:root.screen==="play"; anchors.fill: parent; game: root; world: worldLayer }
    }
}
