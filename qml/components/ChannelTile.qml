import QtQuick 2.0
import Sailfish.Silica 1.0
import "../util.js" as Util

// One live channel: coloured name plate, current show and its progress
GridItem {
    id: tile

    property var channel
    property bool favorite: false
    property var show: null      // current show from the Zapp backend, or null
    property real progress: 0    // 0..1 of the current show

    Rectangle {
        id: plate
        x: Theme.paddingSmall
        y: Theme.paddingSmall
        width: parent.width - 2 * x
        height: Math.round(width * 0.42)
        radius: Theme.paddingSmall
        color: channel ? channel.color : "#333333"

        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            gradient: Gradient {
                GradientStop { position: 0.0; color: Qt.rgba(1, 1, 1, 0.12) }
                GradientStop { position: 1.0; color: Qt.rgba(0, 0, 0, 0.25) }
            }
        }

        // white badge for logos in the channel's own colour (ZDF, arte, ZDFinfo)
        Rectangle {
            id: badge
            visible: channel && channel.logoBadge
            anchors.centerIn: logoImage
            width: logoImage.paintedWidth + 2 * Theme.paddingMedium
            height: logoImage.paintedHeight + Theme.paddingMedium
            radius: Theme.paddingSmall
            color: "white"
        }

        Image {
            id: logoImage
            anchors {
                horizontalCenter: parent.horizontalCenter
                verticalCenter: parent.verticalCenter
                verticalCenterOffset: hasRegion ? -regionLabel.height / 2 : 0
            }
            readonly property bool hasRegion: channel !== undefined && channel !== null && channel.region.length > 0
            readonly property real logoScale: channel && channel.logoBadge ? 0.5 : 0.62
            width: Math.round(parent.width * 0.7 * (channel && channel.logoBadge ? 0.8 : 1))
            height: Math.round((parent.height - (hasRegion ? regionLabel.height : 0)) * logoScale)
            sourceSize.width: width
            sourceSize.height: height
            fillMode: Image.PreserveAspectFit
            smooth: true
            source: channel && channel.logo ? Qt.resolvedUrl("../logos/" + channel.logo + ".svg") : ""
        }

        // channel name if the logo is missing
        Label {
            visible: logoImage.status !== Image.Ready
            anchors.centerIn: parent
            width: parent.width - 2 * Theme.paddingMedium
            height: parent.height - 2 * Theme.paddingSmall
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            wrapMode: Text.Wrap
            maximumLineCount: 2
            fontSizeMode: Text.Fit
            minimumPixelSize: Theme.fontSizeTiny
            font.pixelSize: Theme.fontSizeLarge
            font.bold: true
            color: "white"
            text: channel ? channel.name : ""
        }

        Icon {
            visible: tile.favorite
            anchors {
                top: parent.top
                right: parent.right
                margins: Theme.paddingSmall
            }
            source: "image://theme/icon-s-favorite"
            color: "white"
        }

        // region of channels that share a logo (BR Nord/Süd, NDR Hamburg, ...)
        Label {
            id: regionLabel
            visible: channel && channel.region.length > 0 && logoImage.status !== Image.Error
            anchors {
                bottom: parent.bottom
                bottomMargin: Theme.paddingSmall
                horizontalCenter: parent.horizontalCenter
            }
            width: parent.width - 2 * Theme.paddingSmall
            horizontalAlignment: Text.AlignHCenter
            truncationMode: TruncationMode.Fade
            font.pixelSize: Theme.fontSizeTiny
            color: "white"
            opacity: 0.85
            text: channel ? channel.region : ""
        }
    }

    Rectangle {
        id: track
        anchors.top: plate.bottom
        anchors.topMargin: Theme.paddingSmall
        x: plate.x
        width: plate.width
        height: Math.max(2, Math.round(Theme.paddingSmall / 2))
        radius: height / 2
        color: Theme.rgba(Theme.highlightBackgroundColor, 0.25)
        visible: tile.show !== null

        Rectangle {
            height: parent.height
            radius: parent.radius
            width: parent.width * Math.max(0, Math.min(1, tile.progress))
            color: Theme.highlightColor
        }
    }

    Label {
        id: showTitle
        anchors.top: track.bottom
        anchors.topMargin: Theme.paddingSmall
        x: plate.x
        width: plate.width
        font.pixelSize: Theme.fontSizeExtraSmall
        truncationMode: TruncationMode.Fade
        color: tile.highlighted ? Theme.highlightColor : Theme.primaryColor
        text: tile.show ? tile.show.title : "Live"
    }

    Label {
        anchors.top: showTitle.bottom
        x: plate.x
        width: plate.width
        font.pixelSize: Theme.fontSizeTiny
        truncationMode: TruncationMode.Fade
        color: tile.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor
        text: tile.show ? "bis " + Util.time(tile.show.endTime) + (tile.show.subtitle ? " · " + tile.show.subtitle : "")
                        : " "
    }
}
