import QtQuick 2.0
import Sailfish.Silica 1.0

CoverBackground {
    readonly property bool hasPlayer: app.activePlayer !== null
    readonly property bool playing: hasPlayer && app.activePlayer.loaded && !app.activePlayer.paused

    Image {
        anchors.centerIn: parent
        anchors.verticalCenterOffset: hasPlayer ? -Theme.itemSizeMedium : 0
        width: parent.width * 0.45
        height: width
        sourceSize.width: width
        sourceSize.height: height
        opacity: hasPlayer ? 0.35 : 0.8
        source: "/usr/share/icons/hicolor/172x172/apps/harbour-mattscheibe.png"
    }

    Column {
        visible: hasPlayer
        anchors {
            left: parent.left
            right: parent.right
            margins: Theme.paddingLarge
            verticalCenter: parent.verticalCenter
            verticalCenterOffset: Theme.paddingLarge
        }
        spacing: Theme.paddingSmall

        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            maximumLineCount: 3
            elide: Text.ElideRight
            font.pixelSize: Theme.fontSizeSmall
            text: app.nowPlayingTitle
        }
        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            font.pixelSize: Theme.fontSizeExtraSmall
            color: Theme.secondaryColor
            truncationMode: TruncationMode.Fade
            text: app.nowPlayingSubtitle
        }
    }

    Label {
        visible: !hasPlayer
        anchors {
            horizontalCenter: parent.horizontalCenter
            bottom: parent.bottom
            bottomMargin: Theme.paddingLarge * 2
        }
        text: "Mattscheibe"
        color: Theme.secondaryColor
    }

    CoverActionList {
        enabled: hasPlayer
        CoverAction {
            iconSource: playing ? "image://theme/icon-cover-pause" : "image://theme/icon-cover-play"
            onTriggered: app.activePlayer.togglePause()
        }
    }

    // nothing open: go on with the last started video
    CoverActionList {
        enabled: !hasPlayer && library.continueWatching.length > 0
        CoverAction {
            iconSource: "image://theme/icon-cover-play"
            onTriggered: {
                app.activate()
                app.playVideo(library.continueWatching[0])
            }
        }
    }
}
