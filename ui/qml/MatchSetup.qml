import QtQuick

Rectangle {
    id: setup
    color:"#81112840"
    property bool training:false
    property int birds:4
    property int timeIndex:2
    property int terrain:0
    property bool windy:true
    property bool supplies:true
    property int weather:0
    property int row:0
    property int mode:0
    readonly property bool offline:typeof logos==="undefined" || typeof logos.clip==="function"
    readonly property bool soloBuild:false
    readonly property var modes:soloBuild?["Single player  •  vs AI"]:offline?["AI","Pass & play"]:["AI","Pass & play","Host","Join"]
    readonly property bool joining:mode===3
    readonly property var seconds:[10,15,20,30,45,60]
    readonly property var maps:["Random","Island","Canyon","City"]
    readonly property bool custom:weather!==0 || birds!==4 || timeIndex!==2 || terrain!==0 || !windy || !supplies
    readonly property int inviteLength:106
    property string unfinished:""          // the invite of a match that was cut off
    readonly property bool rejoining:joining && unfinished!=="" && code.text.trim()===unfinished
    function offer(invite){
        if(!invite && unfinished && code.text===unfinished) code.text=""
        if(invite && invite!==unfinished){code.text=invite;mode=3}
        unfinished=invite
    }
    signal launch(bool practice,var settings,string duel,string code)
    onVisibleChanged:if(visible) row=0
    function adjust(i,d){
        row=i
        switch(i){
        case 0: birds=Math.min(6,Math.max(1,birds+d));break
        case 1: timeIndex=Math.min(seconds.length-1,Math.max(0,timeIndex+d));break
        case 2: terrain=(terrain+maps.length+d)%maps.length;break
        case 5: weather=1-weather;break
        case 3: windy=!windy;break
        case 4: supplies=!supplies;break
        }
    }
    function go(){
        if(soloBuild) mode=0
        if(joining && code.text.trim().length!==inviteLength){code.forceActiveFocus();return}
        launch(training||custom||mode!==0,custom?{teamSize:birds,turnSeconds:seconds[timeIndex],wind:windy,crates:supplies,weather:weather,env:terrain-1}:null,["","local","host","join"][mode],code.text.trim())
    }
    function key(k){
        if(k===Qt.Key_M && !code.activeFocus) mode=(mode+1)%modes.length
        if(k===Qt.Key_Escape) visible=false
        if(k===Qt.Key_Return || k===Qt.Key_Enter || k===Qt.Key_Space) go()
        if(k===Qt.Key_Up || k===Qt.Key_Down) row=(row+(k===Qt.Key_Up?5:1))%6
        if(k===Qt.Key_Left || k===Qt.Key_Right) adjust(row,k===Qt.Key_Left?-1:1)
    }
    MouseArea {anchors.fill:parent;onClicked:setup.visible=false}
    component Chip: Rectangle {
        property string label
        property bool primary:false
        signal tapped()
        height:34;width:36;radius:height/2
        color:primary?(pointer.containsMouse?"#ffcc55":"#ffa227"):(pointer.containsMouse?"#366587":"#214866")
        border.color:primary?"#ffe9a3":"#467496"
        Text {anchors.centerIn:parent;font.bold:true;font.pixelSize:parent.primary?19:16;color:parent.primary?"#132c46":"#f5faff";text:parent.label}
        MouseArea {id:pointer;anchors.fill:parent;hoverEnabled:true;cursorShape:Qt.PointingHandCursor;onClicked:parent.tapped()}
    }
    Rectangle {
        anchors.centerIn:parent
        width:460;height:setup.joining?326:606;scale:Math.min(1,(setup.height-20)/height,(setup.width-20)/width)
        color:"#102c47";radius:26;border.color:"#6599b4";border.width:2
        MouseArea {anchors.fill:parent}
        Text {x:29;y:22;text:setup.training?"Practice":"Match setup";font.pixelSize:29;font.bold:true;color:"#fff2ce"}
        Chip {x:396;y:23;label:"×";onTapped:setup.visible=false}
        Row {
            x:23;y:69;spacing:6
            Repeater {
                model:setup.modes
                Chip {
                    required property int index
                    required property string modelData
                    label:modelData
                    width:setup.soloBuild?414:setup.offline?204:[75,132,94,95][index]
                    color:setup.mode===index?"#157d78":"#203e59"
                    border.color:setup.mode===index?"#6ae2c8":"#45657e"
                    onTapped:{setup.mode=index;setup.parent.forceActiveFocus();if(setup.joining)code.forceActiveFocus()}
                }
            }
        }
        Rectangle {
            visible:setup.joining;x:23;y:126;width:414;height:48;radius:11;color:"#f4f7fb"
            TextInput {
                id:code;anchors.fill:parent;anchors.margins:12;verticalAlignment:TextInput.AlignVCenter
                color:"#122c47";font.pixelSize:15;clip:true;selectByMouse:true;maximumLength:setup.inviteLength+6
                onAccepted:setup.go()
                Text {visible:!code.text;text:"Paste your match invite";color:"#557083";anchors.verticalCenter:parent.verticalCenter}
            }
        }
        Column {
            visible:!setup.joining
            x:22;y:137;spacing:5
            Repeater {
                model:["Flock size","Turn timer","Map","Wind","Supply crates","Weather"]
                Rectangle {
                    id: line
                    required property int index
                    required property string modelData
                    width:416;height:48;radius:13;color:setup.row===index?"#21425f":"#163650"
                    Text {x:14;anchors.verticalCenter:parent.verticalCenter;color:"white";font.bold:true;font.pixelSize:16;text:line.modelData}
                    Chip {visible:line.index<3 || line.index===5;x:206;y:7;label:"−";onTapped:setup.adjust(line.index,-1)}
                    Text {
                        visible:line.index<3 || line.index===5;x:242;width:130;anchors.verticalCenter:parent.verticalCenter
                        horizontalAlignment:Text.AlignHCenter;color:"#ffe3a2";font.bold:true;font.pixelSize:17
                        fontSizeMode:Text.HorizontalFit;minimumPixelSize:12
                        text:line.index===5?["Clear","Thunderstorm"][setup.weather]:[setup.birds+" v "+setup.birds,setup.seconds[setup.timeIndex]+" sec",setup.maps[setup.terrain]][line.index] || ""
                    }
                    Chip {visible:line.index<3 || line.index===5;x:372;y:7;label:"+";onTapped:setup.adjust(line.index,1)}
                    Chip {
                        visible:line.index===3 || line.index===4;x:326;y:7;width:82
                        property bool on:line.index===3?setup.windy:setup.supplies
                        label:on?"On":"Off";color:on?"#117c77":"#294965"
                        onTapped:setup.adjust(line.index,1)
                    }
                }
            }
        }
        Text {x:30;y:setup.joining?192:465;width:setup.joining?400:290;wrapMode:Text.Wrap;color:"#bcd8ea";font.pixelSize:14
            text:setup.rejoining?"Your last match is still open. Go back to your seat, or paste another invite.":setup.joining?"Join an unranked match on Logos Delivery. The host chooses the rules.":setup.mode===2?"Invite a friend through Logos Delivery. Unranked, no RLN claim.":setup.mode===1?"Two players, one keyboard. Swap when the flock changes.":setup.weather===1?"Lightning hits every 10s. Avoid the flash zone and nearby mines.":setup.custom?"Custom rules use Practice. No RLN claim.":setup.training?"Unranked match against the AI. No RLN claim.":"Standard rules against the AI. RLN claims require a live connection."}
        Chip {visible:!setup.joining;x:338;y:465;width:92;label:"Reset";onTapped:{setup.weather=0;setup.birds=4;setup.setup.timeIndex=setup.mode===2?4:2;setup.terrain=0;setup.windy=setup.supplies=true}}
        MenuAction {x:25;y:setup.joining?248:528;width:410;height:53;primary:true;label:setup.mode===1?"Start pass & play":setup.mode===2?"Create invite":setup.rejoining?"Rejoin match":setup.joining?"Join match":setup.custom||setup.training?"Start practice":"Play";onTapped:setup.go()}
    }
}
