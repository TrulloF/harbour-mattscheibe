import QtQuick 2.0
import Sailfish.Silica 1.0
import harbour.mattscheibe 1.0
import Nemo.KeepAlive 1.2
import Nemo.Configuration 1.0
import "../components"
import "../util.js" as Util

Page {
    id: page

    property string source
    property string title
    property string subtitle
    property bool live: false
    property var video: null          // Mediathek video, for resume and watched state
    property real startPosition: 0    // seconds
    property string subtitleUrl: ""   // Mediathek subtitles (EBU-TT/TTML/WebVTT), converted by "subtitles"
    property string subtitleFile: ""  // SRT next to a downloaded video
    property bool subtitleRequested: false
    readonly property bool hasSubtitles: player.subtitleTracks.length > 0
                                         || (!live && (subtitleUrl.length > 0 || subtitleFile.length > 0))

    property bool controlsVisible: true
    property bool resumed: false
    readonly property int notchMargin: settings.keepNotchClear ? Screen.topCutout.height : 0
    // The system notch band (sfos-notchband) already blacks out the strip
    // beside the camera. Then only that side needs a margin, and the video
    // uses everything else, up to the opposite screen edge.
    readonly property int notchBand: (notchBandSetting.value && Screen.hasCutouts)
                                     ? Screen.topCutout.y + Screen.topCutout.height : 0
    // Margins of the video per side. The notch is at the physical top:
    // left in Landscape, right in LandscapeInverted, bottom in PortraitInverted.
    function videoMargin(side) {
        if (notchBand > 0)
            return side === notchSide ? notchBand : 0
        return (side === notchSide || side === oppositeSide) ? notchMargin : 0
    }
    // Controls only need to avoid the notch side (the band covers more of it).
    function controlMargin(side) {
        if (side !== notchSide || !Screen.hasCutouts) return 0
        return notchBand > 0 ? notchBand : Screen.topCutout.height
    }
    readonly property string notchSide: orientation === Orientation.Landscape ? "left"
                                      : orientation === Orientation.LandscapeInverted ? "right"
                                      : orientation === Orientation.PortraitInverted ? "bottom" : "top"
    readonly property string oppositeSide: ({ left: "right", right: "left", top: "bottom", bottom: "top" })[notchSide]

    ConfigurationValue {
        id: notchBandSetting
        key: "/desktop/lipstick-jolla-home/notchband/enabled"
        defaultValue: false
    }
    property string errorText: ""
    property var trackNames: []          // audio rendition names from the HLS playlist, in mpv's track order
    property bool trackChosen: false
    readonly property bool playing: player.loaded && !player.paused && !player.eof
    readonly property bool failed: errorText.length > 0
    readonly property bool buffering: !failed && (!player.loaded || player.buffering || player.seeking)

    allowedOrientations: Orientation.All
    // use the whole screen in landscape too, including the area beside the camera notch
    cutoutMode: CutoutMode.FullScreen
    showNavigationIndicator: false
    backNavigation: controlsVisible

    function savePosition(ended) {
        if (!video || live || player.duration <= 0) return
        library.savePosition(video, ended ? player.duration : player.position, player.duration)
    }

    function tryResume() {
        if (resumed || startPosition <= 0 || !player.seekable || player.duration <= 0) return
        resumed = true
        player.seek(startPosition, false)
    }

    // seconds, for the buttons and the double tap
    readonly property int skipBack: 10
    readonly property int skipForward: 30

    function skip(seconds) {
        player.seekRelative(seconds)
        showControls()
    }

    // TV sound is mixed to -23 LUFS; raise it and keep peaks below clipping.
    // Speech enhancement lifts the centre (dialogue) and folds it back into stereo.
    function applyBoost() {
        var f = []
        if (settings.enhanceSpeech)
            f.push("dialoguenhance=enhance=2", "pan=stereo|FL=FL+0.7*FC|FR=FR+0.7*FC")
        var db = settings.volumeBoost
        if (db > 0)
            f.push("volume=" + db + "dB:precision=float")
        if (f.length > 0)
            f.push("alimiter=limit=0.89:level=0")
        player.setOption("af", f.length > 0 ? "lavfi=[" + f.join(",") + "]" : "")
    }

    // Live streams carry their own subtitle track (WebVTT in the HLS stream);
    // Mediathek videos get an SRT file, fetched and converted on first use.
    function applySubtitles() {
        if (!settings.subtitles) {
            player.subtitleId = -1
            return
        }
        if (player.subtitleTracks.length > 0) {
            player.subtitleId = player.subtitleTracks[0].id
            return
        }
        if (live || subtitleRequested) return
        subtitleRequested = true
        if (subtitleFile) player.addSubtitle(subtitleFile)
        else if (subtitleUrl) subtitles.fetch(subtitleUrl, "")
    }

    function trackName(index) {
        var t = player.audioTracks[index]
        if (index < trackNames.length) return trackNames[index]
        if (t.title) return t.title
        return "Tonspur " + (index + 1) + (t.lang ? " (" + t.lang + ")" : "")
    }

    function currentTrackIndex() {
        for (var i = 0; i < player.audioTracks.length; i++)
            if (player.audioTracks[i].id === player.audioId) return i
        return -1
    }

    function nextTrack() {
        var n = player.audioTracks.length
        if (n < 2) return
        player.audioId = player.audioTracks[(currentTrackIndex() + 1) % n].id
        showControls()
    }

    // Live: pick "Klare Sprache" once names and tracks are known
    function chooseTrack() {
        if (trackChosen || !settings.preferClearSpeech || trackNames.length === 0
                || player.audioTracks.length < trackNames.length) return
        trackChosen = true
        for (var i = 0; i < trackNames.length; i++) {
            if (/klare sprache/i.test(trackNames[i])) {
                player.audioId = player.audioTracks[i].id
                return
            }
        }
    }

    // Names of the audio renditions (EXT-X-MEDIA) of the first audio group.
    // FFmpeg creates the audio streams in this order.
    Http { id: http }

    function loadTrackNames() {
        http.send("GET", page.source, null, function(status, text) {
            if (status !== 200) return
            var names = [], group = null
            var lines = text.split(/\r?\n/)
            for (var i = 0; i < lines.length; i++) {
                var l = lines[i]
                if (l.indexOf("#EXT-X-MEDIA:") !== 0 || !/TYPE=AUDIO/.test(l)) continue
                var g = /GROUP-ID="([^"]*)"/.exec(l), n = /NAME="([^"]*)"/.exec(l)
                if (!g || !n) continue
                if (group === null) group = g[1]
                if (g[1] === group) names.push(n[1])
            }
            page.trackNames = names
            chooseTrack()
        })
    }

    function showControls() {
        controlsVisible = true
        hideTimer.restart()
    }

    Rectangle {
        anchors.fill: parent
        color: "black"
    }

    MpvPlayer {
        id: player
        anchors {
            fill: parent
            // Keep the video clear of the camera notch: without the system
            // notch band the same margin on both sides keeps the picture
            // centred; with the band only the band's side is left out.
            // mpv letterboxes the rest with the black background behind.
            leftMargin: page.videoMargin("left")
            rightMargin: page.videoMargin("right")
            topMargin: page.videoMargin("top")
            bottomMargin: page.videoMargin("bottom")
        }
        onFileLoaded: { page.errorText = ""; tryResume(); applySubtitles() }
        onSeekableChanged: tryResume()
        onDurationChanged: tryResume()
        onEndReached: {
            savePosition(true)
            controlsVisible = true
        }
        onErrorOccurred: page.errorText = message
        onTracksChanged: chooseTrack()
    }

    Connections {
        target: Qt.application
        onActiveChanged: if (Qt.application.active) player.restoreVideo()
    }

    Connections {
        target: subtitles
        onReady: if (url === page.subtitleUrl && settings.subtitles) player.addSubtitle(file)
    }

    Connections {
        target: settings
        onSubtitlesChanged: applySubtitles()
        onVolumeBoostChanged: applyBoost()
        onEnhanceSpeechChanged: applyBoost()
    }

    DisplayBlanking {
        preventBlanking: page.playing
    }

    // Tap: controls on/off. Double tap: left third back, right third forward,
    // middle pause; further taps on the same side keep skipping. Live TV cannot
    // skip, so there every tap switches the controls at once. Horizontal swipe:
    // seek (not in live TV, and not while the controls show, when the swipe is
    // the page's back gesture).
    SwipeSeek {
        id: gestures
        anchors.fill: parent
        mpv: player
        seekEnabled: !page.live && !controlsVisible
        onClicked: {
            if (swiped) return
            if (page.live || !player.seekable) {
                toggleControls()
            } else if (tapTimer.running) {
                tapTimer.restart()
                doubleTap(mouse.x)
            } else {
                skipSum = 0
                doubleTapped = false
                tapTimer.start()
            }
        }

        property int skipSum: 0
        property bool doubleTapped: false

        function toggleControls() {
            if (controlsVisible) controlsVisible = false
            else showControls()
        }

        function doubleTap(x) {
            doubleTapped = true
            if (controlsVisible) hideTimer.restart()
            if (x >= width / 3 && x <= width * 2 / 3) {
                player.togglePause()
                return
            }
            var seconds = x < width / 3 ? -page.skipBack : page.skipForward
            // the other side starts a new count
            skipSum = skipSum * seconds > 0 ? skipSum + seconds : seconds
            player.seekRelative(seconds)
            skipHint.show(skipSum)
        }

        Timer {
            id: tapTimer
            interval: 300
            onTriggered: if (!gestures.doubleTapped) gestures.toggleControls()
        }
    }

    Timer {
        id: hideTimer
        interval: 4000
        running: controlsVisible && page.playing
        onTriggered: controlsVisible = false
    }

    // save the position regularly, so it survives a crash or a killed app
    Timer {
        interval: 15000
        repeat: true
        running: page.playing && video !== null && !live
        onTriggered: savePosition(false)
    }

    BusyIndicator {
        anchors.centerIn: parent
        size: BusyIndicatorSize.Large
        running: page.buffering
    }

    Label {
        anchors.centerIn: parent
        width: parent.width - 4 * Theme.horizontalPageMargin
        visible: page.failed
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        color: "white"
        text: "Wiedergabe nicht möglich\n" + page.errorText
    }

    Item {
        id: controls
        anchors {
            fill: parent
            // keep the controls clear of the camera cutout and the system notch band
            leftMargin: page.controlMargin("left")
            rightMargin: page.controlMargin("right")
            topMargin: page.controlMargin("top")
            bottomMargin: page.controlMargin("bottom")
        }
        opacity: controlsVisible ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { FadeAnimation { } }

        // --- top: title -----------------------------------------------------
        Rectangle {
            width: parent.width
            height: topColumn.height + 2 * Theme.paddingLarge
            gradient: Gradient {
                GradientStop { position: 0.0; color: Qt.rgba(0, 0, 0, 0.75) }
                GradientStop { position: 1.0; color: "transparent" }
            }
        }

        Column {
            id: topColumn
            x: Theme.horizontalPageMargin
            y: Theme.paddingLarge
            width: parent.width - 2 * x - closeButton.width - fillButton.width
            spacing: Theme.paddingSmall

            Label {
                width: parent.width
                color: "white"
                font.pixelSize: Theme.fontSizeMedium
                font.bold: true
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
                text: page.title
            }
            Label {
                width: parent.width
                visible: text.length > 0
                color: "white"
                opacity: 0.75
                font.pixelSize: Theme.fontSizeExtraSmall
                truncationMode: TruncationMode.Fade
                text: page.subtitle
            }
            Row {
                x: -Theme.paddingMedium
                // not trackButton.visible: a child of a hidden Row reports false and the Row would never show again
                visible: player.audioTracks.length > 1 || page.hasSubtitles
                BackgroundItem {
                    id: trackButton
                    visible: player.audioTracks.length > 1
                    width: trackLabel.width + 2 * Theme.paddingMedium
                    height: trackLabel.height + 2 * Theme.paddingSmall
                    onClicked: page.nextTrack()
                    Label {
                        id: trackLabel
                        anchors.centerIn: parent
                        color: "white"
                        font.pixelSize: Theme.fontSizeExtraSmall
                        text: "Ton: " + (page.currentTrackIndex() >= 0 ? page.trackName(page.currentTrackIndex()) : "aus") + "  ›"
                    }
                }
                BackgroundItem {
                    id: subtitleButton
                    visible: page.hasSubtitles
                    width: subtitleLabel.width + 2 * Theme.paddingMedium
                    height: subtitleLabel.height + 2 * Theme.paddingSmall
                    onClicked: {
                        settings.subtitles = !settings.subtitles
                        showControls()
                    }
                    Label {
                        id: subtitleLabel
                        anchors.centerIn: parent
                        color: "white"
                        font.pixelSize: Theme.fontSizeExtraSmall
                        font.bold: settings.subtitles
                        text: settings.subtitles ? "UT an" : "UT aus"
                    }
                }
            }
        }

        IconButton {
            id: closeButton
            anchors {
                right: parent.right
                rightMargin: Theme.paddingMedium
                top: parent.top
                topMargin: Theme.paddingMedium
            }
            icon.source: "image://theme/icon-m-dismiss?white"
            onClicked: pageStack.pop()
        }

        // Einpassen → Ausfüllen → Strecken
        IconButton {
            id: fillButton
            anchors {
                right: closeButton.left
                rightMargin: Theme.paddingLarge
                top: closeButton.top
            }
            // the icon shows the active mode
            icon.source: Qt.resolvedUrl("../icons/"
                + (player.fillMode === MpvPlayer.Crop ? "fill-crop"
                   : player.fillMode === MpvPlayer.Stretch ? "fill-stretch"
                   : "fill-fit") + ".svg")
            icon.sourceSize { width: Math.round(Theme.iconSizeMedium * 1.15); height: Math.round(Theme.iconSizeMedium * 1.15) }
            icon.color: "white"
            onClicked: {
                player.fillMode = (player.fillMode + 1) % 3
                fillHint.show()
                showControls()
            }
        }

        // --- centre: transport ----------------------------------------------
        Row {
            anchors.centerIn: parent
            spacing: Theme.paddingLarge * 2

            BackgroundItem {
                visible: !page.live && player.seekable
                width: Theme.itemSizeMedium
                height: width
                anchors.verticalCenter: parent.verticalCenter
                onClicked: page.skip(-page.skipBack)
                Label {
                    anchors.centerIn: parent
                    color: "white"
                    font.pixelSize: Theme.fontSizeMedium
                    text: "−" + page.skipBack
                }
            }

            IconButton {
                anchors.verticalCenter: parent.verticalCenter
                icon.source: (page.playing ? "image://theme/icon-l-pause" : "image://theme/icon-l-play") + "?white"
                onClicked: {
                    player.togglePause()
                    showControls()
                }
            }

            BackgroundItem {
                visible: !page.live && player.seekable
                width: Theme.itemSizeMedium
                height: width
                anchors.verticalCenter: parent.verticalCenter
                onClicked: page.skip(page.skipForward)
                Label {
                    anchors.centerIn: parent
                    color: "white"
                    font.pixelSize: Theme.fontSizeMedium
                    text: "+" + page.skipForward
                }
            }
        }

        // --- bottom: progress -----------------------------------------------
        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: bottomArea.height + 2 * Theme.paddingLarge
            gradient: Gradient {
                GradientStop { position: 0.0; color: "transparent" }
                GradientStop { position: 1.0; color: Qt.rgba(0, 0, 0, 0.75) }
            }
        }

        Item {
            id: bottomArea
            anchors {
                bottom: parent.bottom
                bottomMargin: Theme.paddingLarge
            }
            width: parent.width
            height: page.live ? liveLabel.height : seekSlider.height

            Label {
                id: liveLabel
                visible: page.live
                x: Theme.horizontalPageMargin
                color: "white"
                font.pixelSize: Theme.fontSizeSmall
                font.bold: true
                text: "<font color='#ff3b3b'>●</font> LIVE"
                textFormat: Text.StyledText
            }

            Label {
                id: elapsed
                visible: !page.live
                anchors.verticalCenter: seekSlider.verticalCenter
                x: Theme.horizontalPageMargin
                color: "white"
                font.pixelSize: Theme.fontSizeExtraSmall
                text: Util.clock(seekSlider.down ? seekSlider.value : player.position)
            }

            Slider {
                id: seekSlider
                visible: !page.live
                anchors {
                    left: elapsed.right
                    right: remaining.left
                }
                leftMargin: Theme.paddingMedium
                rightMargin: Theme.paddingMedium
                minimumValue: 0
                maximumValue: Math.max(1, player.duration)
                enabled: player.seekable
                stepSize: 0
                onReleased: {
                    player.seek(value, false)
                    showControls()
                }
                onDownChanged: if (down) hideTimer.stop()

                Binding on value {
                    when: !seekSlider.down
                    value: player.position
                }
            }

            Label {
                id: remaining
                visible: !page.live
                anchors.verticalCenter: seekSlider.verticalCenter
                anchors.right: parent.right
                anchors.rightMargin: Theme.horizontalPageMargin
                color: "white"
                font.pixelSize: Theme.fontSizeExtraSmall
                text: "−" + Util.clock(player.duration - (seekSlider.down ? seekSlider.value : player.position))
            }
        }
    }

    // how far the double taps skipped, on the side that was tapped
    Label {
        id: skipHint
        property bool back
        function show(seconds) {
            back = seconds < 0
            text = (back ? "−" : "+") + Math.abs(seconds) + " s"
            opacity = 1
            skipHintTimer.restart()
        }
        anchors {
            centerIn: parent
            horizontalCenterOffset: (back ? -1 : 1) * page.width / 3
            verticalCenterOffset: controlsVisible ? -Theme.itemSizeLarge : 0 // above the buttons
        }
        opacity: 0
        visible: opacity > 0
        color: "white"
        style: Text.Outline
        styleColor: "black"
        font.pixelSize: Theme.fontSizeExtraLarge
        font.bold: true
        Behavior on opacity { FadeAnimation { } }
        Timer {
            id: skipHintTimer
            interval: 700
            onTriggered: skipHint.opacity = 0
        }
    }

    Label {
        id: fillHint
        function show() {
            opacity = 1
            fillHintTimer.restart()
        }
        anchors {
            horizontalCenter: parent.horizontalCenter
            top: parent.top
            topMargin: parent.height / 4
        }
        opacity: 0
        visible: opacity > 0
        color: "white"
        style: Text.Outline
        styleColor: "black"
        font.pixelSize: Theme.fontSizeLarge
        text: player.fillMode === MpvPlayer.Crop ? "Ausfüllen"
            : player.fillMode === MpvPlayer.Stretch ? "Strecken"
            : "Einpassen"
        Behavior on opacity { FadeAnimation { } }
        Timer {
            id: fillHintTimer
            interval: 1200
            onTriggered: fillHint.opacity = 0
        }
    }

    onStatusChanged: {
        if (status === PageStatus.Deactivating)
            savePosition(player.eof)
    }

    Component.onCompleted: {
        applyBoost()
        player.load(page.source)
        if (live && /\.m3u8/.test(page.source))
            loadTrackNames()

        app.nowPlayingTitle = title
        app.nowPlayingSubtitle = live ? subtitle : (video ? video.channel : "")
        app.activePlayer = player
    }

    Component.onDestruction: {
        if (app.activePlayer === player) {
            app.activePlayer = null
            app.nowPlayingTitle = ""
            app.nowPlayingSubtitle = ""
        }
    }
}
