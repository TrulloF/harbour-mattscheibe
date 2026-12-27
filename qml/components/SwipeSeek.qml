import QtQuick 2.6
import Sailfish.Silica 1.0

// Gesture area of the player: a horizontal swipe seeks, as in most Android
// players. The whole width stands for `range` seconds. While the finger moves,
// mpv does fast keyframe seeks; on release it seeks exactly to the shown time.
// Taps still arrive as clicked(); after a swipe `swiped` is true, so ignore that
// click. The same file is in Flimmer and Mattscheibe: keep both copies equal.
MouseArea {
    id: area

    property var mpv
    // e.g. off while the controls show: then the swipe is the page's back gesture
    property bool seekEnabled: true
    property real range: Math.min(120, Math.max(30, mpv ? mpv.duration : 0))
    property bool swiped: false
    readonly property bool swiping: _active

    property bool _active: false
    property real _startX: 0
    property real _startY: 0
    property real _startPos: 0
    property real _target: 0

    function _canSeek() {
        return seekEnabled && mpv && mpv.seekable && mpv.duration > 0
    }

    function _time(s) {
        s = Math.max(0, Math.round(s))
        var h = Math.floor(s / 3600), m = Math.floor(s % 3600 / 60), sec = s % 60
        var mm = (h > 0 && m < 10 ? "0" : "") + m
        return (h > 0 ? h + ":" : "") + mm + ":" + (sec < 10 ? "0" : "") + sec
    }

    function _finish(apply) {
        if (!_active)
            return
        if (apply)
            mpv.seek(_target, false)
        _active = false
        preventStealing = false
        throttle.stop()
        fadeTimer.restart()     // keep the result on screen for a moment
    }

    onPressed: {
        swiped = false
        _active = false
        _startX = mouse.x
        _startY = mouse.y
    }

    onPositionChanged: {
        var dx = mouse.x - _startX
        var dy = mouse.y - _startY
        if (!_active) {
            if (!_canSeek())
                return
            if (Math.abs(dx) < Theme.startDragDistance || Math.abs(dx) < 2 * Math.abs(dy))
                return
            _active = true
            swiped = true
            preventStealing = true
            _startX = mouse.x       // count from here, so the time does not jump
            _startPos = mpv.position
            dx = 0
        }
        _target = Math.max(0, Math.min(mpv.duration - 1, _startPos + dx / width * range))
        if (!throttle.running) {
            mpv.seek(_target, true)
            throttle.start()
        }
    }

    onReleased: _finish(true)
    onCanceled: _finish(false)

    Timer {
        id: throttle
        interval: 150
        onTriggered: if (area._active) area.mpv.seek(area._target, true)
    }

    Column {
        id: indicator
        anchors.centerIn: parent
        opacity: area._active ? 1 : (fadeTimer.running ? 1 : 0)
        visible: opacity > 0
        Behavior on opacity { FadeAnimation { } }

        Label {
            anchors.horizontalCenter: parent.horizontalCenter
            property real delta: area._target - area._startPos
            text: (delta < 0 ? "−" : "+") + area._time(Math.abs(delta))
            font.pixelSize: Theme.fontSizeHuge
            font.bold: true
            color: "white"
            style: Text.Outline
            styleColor: "black"
        }
        Label {
            anchors.horizontalCenter: parent.horizontalCenter
            text: area._time(area._target) + " / " + area._time(area.mpv ? area.mpv.duration : 0)
            font.pixelSize: Theme.fontSizeLarge
            color: "white"
            style: Text.Outline
            styleColor: "black"
        }
    }

    Timer {
        id: fadeTimer
        interval: 600
    }
}
