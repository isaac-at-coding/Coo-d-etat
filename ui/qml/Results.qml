import QtQuick
Rectangle {
    id: result
    required property var game
    color:"#9b072842"
    readonly property var f: game.fr || ({})
    readonly property bool win: !!f.won
    readonly property bool draw: f.why==="draw"
    readonly property int seconds: f.seconds || 0
    readonly property int perspective:game.localDuel && f.winner>=0?f.winner:game.side
    readonly property bool eligible: game.claimEligible
    readonly property string status: game.claimSt.state || ""
    readonly property bool pending: game.claimPending
    readonly property color accent: win?"#ffd966":"#ff9468"
    readonly property string detail: {
        if(game.info?.duel)return "Multiplayer matches are unranked. Standard solo Play is required for a membership claim."
        if(!game.info?.claimable && !game.lastPractice) return "This match started offline. Membership claims need a verified online solo match."
        if(!game.info?.claimable) return "Practice matches can’t earn membership. Win a verified match through Play to qualify."
        if(!win) return "Win a verified match to claim a free membership for sending messages on Logos Delivery."
        if(!game.checkedWin) return "Replay verification failed. "+(game.check.result?.reason || "This match can’t be claimed.")
        if(!eligible) return "This replay exceeds the claim size limit."
        if(pending && game.claimSt.message)return game.claimSt.message
        if(status==="asking") return "The gifter is checking your replay and proofs. This may take a minute or two."
        if(status==="pending") return "Registration submitted. Waiting for confirmation…"
        if(status==="active") return "Membership active. Restart Basecamp to use it on Logos Delivery."
        if(status==="failed") return game.claimSt.message || "Claim failed. Try again."
        return "Your replay passed the local check. Submit it for membership verification on Logos Delivery."
    }
    MouseArea { anchors.fill:parent }
    component Action: Rectangle {
        required property string label
        property bool primary:false
        signal tapped()
        height:46; radius:14
        color:primary?(hit.containsMouse?"#ffdf81":"#ffbe40"):(hit.containsMouse?"#376383":"#214965")
        opacity: enabled?1:.65
        Text { anchors.centerIn:parent; font.bold:true; font.pixelSize:16; color:parent.primary?"#112f45":"#fffbec"; text:parent.label }
        MouseArea { id:hit;anchors.fill:parent; hoverEnabled:true;cursorShape:Qt.PointingHandCursor;onClicked:parent.tapped() }
    }
    Rectangle {
        anchors.centerIn:parent; width:490; height:content.height+54; radius:32
        scale:Math.min(1,(result.width-22)/width,(result.height-22)/height)
        color:"#102f48"; border.color:"#518097";border.width:2
        Column {
            id:content; anchors.centerIn:parent; width:434; spacing:15
            Item {
                width:parent.width; height:88
                Text {anchors.centerIn:parent; text:draw?"DRAW":win?"VICTORY":"DEFEAT";font.family:"Avenir Next";font.weight:Font.Black;font.pixelSize:53;color:accent}
                Repeater {
                    model:2
                    FlockBird {
                        x:index?367:-4; width:72;height:72;mirrored:!!index
                        dark:!result.win; flying:true
                        NumberAnimation on clock { from:0;to:110.23;duration:3674;loops:Animation.Infinite;running:result.visible }
                        SequentialAnimation on y {
                            running:result.visible;loops:Animation.Infinite
                            NumberAnimation { from:4;to:14;duration:590;easing.type:Easing.InOutSine }
                            NumberAnimation { from:14;to:4;duration:590;easing.type:Easing.InOutSine }
                        }
                    }
                }
            }
            Text {
                anchors.horizontalCenter:parent.horizontalCenter; color:"#fff6de";font.bold:true;font.pixelSize:18
                text:game.localDuel && win?(f.winner===1?"The Junta takes power.":"The Establishment holds on."):draw?"Nobody’s left to count the votes.":win?"The pecking order is settled.":game.message==="You gave up."?"You flew the coop.":"Your flock has been deposed."
            }
            Rectangle {
                width:parent.width; height:78; color:"#1e4864";radius:18
                Row {
                    anchors.centerIn:parent
                    Repeater {
                        model:[["TIME",Math.floor(seconds/60)+":"+String(seconds%60).padStart(2,"0")],
                               ["RIVALS OUT",(result.f.pigeons||[]).filter(p=>p.team!==result.perspective && !p.alive).length],
                               ["SURVIVORS",(result.perspective===1?result.f.stats?.p1Alive:result.f.stats?.p0Alive) || 0]]
                        Column {
                            width:140;spacing:4
                            Text {anchors.horizontalCenter:parent.horizontalCenter;color:"#fff7df";font.bold:true;font.pixelSize:24;text:modelData[1]}
                            Text {anchors.horizontalCenter:parent.horizontalCenter;color:"#a9d7e4";font.bold:true;font.letterSpacing:1;font.pixelSize:11;text:modelData[0]}
                        }
                    }
                }
            }
            Text {text:"RLN MEMBERSHIP";color:"#78dfd0";font.pixelSize:13;font.letterSpacing:1.4;font.bold:true}
            Text {width:parent.width;wrapMode:Text.Wrap;color:"#e4f3f9";font.pixelSize:15;textFormat:Text.PlainText;text:result.detail}
            Action {
                visible:eligible && status!=="active";enabled:!pending
                width:parent.width; primary:true; label:pending?"Claim in progress…":status==="failed"?"Retry claim":"Claim RLN membership"
                onTapped:game.claimMembership()
            }
            Action {
                width:parent.width;visible:game.hasBoard && game.checkedWin && !!game.info?.claimable
                label:game.posted==="posted"?"Score posted":game.posted==="posting"?"Posting…":game.posted?"Retry score upload":"Post score as "+(game.nickEdit.trim()||"anonymous")
                enabled:game.posted!=="posting" && game.posted!=="posted"; onTapped:game.postScore()
            }
            Row {
                spacing:10
                Action {width:212;label:"Main menu";onTapped:{game.screen="start"; game.message="";game.forceActiveFocus()}}
                Action {width:212;label:game.networkDuel?"New match":"Rematch";primary:!eligible || status==="active";onTapped:game.replay()}
            }
        }
    }
}
