import QtQuick

// Carries an item from one picture of the match to the next, so 30 ticks a second look like 60 frames.
// The place itself comes from the rules; only the way there is drawn here.
Item {
    id: glide
    property point goal
    property int age: 0         // of what is shown: a younger one is another shot in the same slot
    property real reach: 70     // farther than this is not a movement
    property bool still: false  // paused: go there at once
    property int before: 0
    Component.onCompleted: { x=goal.x; y=goal.y; before=age }
    onGoalChanged: {
        const other=age<before || Math.abs(goal.x-x)+Math.abs(goal.y-y)>reach
        before=age
        if (other || still) { way.stop(); x=goal.x; y=goal.y; return }
        way.restart()
    }
    ParallelAnimation {
        id: way
        NumberAnimation { target:glide; property:"x"; to:glide.goal.x; duration:36 }
        NumberAnimation { target:glide; property:"y"; to:glide.goal.y; duration:36 }
    }
}
