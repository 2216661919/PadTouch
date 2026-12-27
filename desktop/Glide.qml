import QtQuick
import QtQuick.Window
MouseArea {
    id: pad
    signal tapped()
    signal held()
    property real sx
    property real sy
    property real origin: 0
    property real unit: 1
    property bool vertical
    property bool used
    property bool dragging
    property bool liftHandle: false
    property bool peek: false
    function clearPeek() {
        if(peek){bridge.abortMotion();peek=false}
    }
    preventStealing: true
    function distance() {
        const view = pad.Window.window
        return vertical ? Math.max(140, parent.height*4.5)
                        : Math.max(320, (view ? view.width : Screen.width)*.875)
    }
    onPressed: (m) => {
        const p = mapToItem(null,m.x,m.y)
        sx=p.x; sy=p.y; used=false
        const resume=bridge.markContact()
        dragging=resume!==0
        vertical=resume===2
        origin=dragging?bridge.offset:0
        unit=distance()
    }
    onPressAndHold: {clearPeek();if(!used&&!dragging){used=true;held()}}
    onPositionChanged: (m) => {
        if(!pressed||used)return
        const p=mapToItem(null,m.x,m.y)
        const dx=p.x-sx, dy=p.y-sy
        if(!dragging){
            // Only the overview handle may show an early upward preview.
            // A tap, hold or change of direction keeps the old decision rule.
            if(Math.max(Math.abs(dx),Math.abs(dy))<10){
                // Earlier feedback only for a straight lift on the dedicated handle.
                // Retain the wider angle at five pixels and the ten-pixel drag rule.
                if(liftHandle && ((dy<=-3 && -dy>2.5*Math.abs(dx)) ||
                                  (dy<=-5 && -dy>2*Math.abs(dx)))){
                    if(!peek)peek=bridge.startMotion(true)
                    if(peek)bridge.track(dy/Math.max(140,parent.height*4.5))
                } else clearPeek()
                return
            }
            vertical=Math.abs(dy)>Math.abs(dx)
            if(peek && vertical && dy<0)peek=false
            else {
                clearPeek()
                if((vertical&&dy>0)||!bridge.startMotion(vertical)){used=true;return}
            }
            unit=distance()
            dragging=true
        }
        bridge.track(origin+(vertical?dy:dx)/unit)
    }
    onReleased: (m) => {
        clearPeek()
        const p=mapToItem(null,m.x,m.y)
        if(dragging){
            bridge.track(origin+(vertical?p.y-sy:p.x-sx)/unit)
            bridge.finishMotion(false)
        }else if(!used&&m.x>=0&&m.y>=0&&m.x<width&&m.y<height&&
                 Math.abs(p.x-sx)<12&&Math.abs(p.y-sy)<12)tapped()
        dragging=false
    }
    onCanceled: {clearPeek();if(dragging)bridge.finishMotion(true);dragging=false}
    Timer {
        interval:1300;repeat:true;running:pad.dragging&&pad.pressed
        onTriggered:bridge.holdMotion()
    }
}
