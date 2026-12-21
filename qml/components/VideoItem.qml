import QtQuick 2.0
import Sailfish.Silica 1.0
import "../util.js" as Util

// A Mediathek video in a list: topic and channel, title, date and length,
// progress of a started video and the download state
ListItem {
    id: item

    property var video
    property bool resumeOnTap: false // "Weiterschauen": a tap plays, the menu has the details

    readonly property real position: library.revision >= 0 ? library.position(video.id) : 0
    readonly property bool watched: library.revision >= 0 && library.isWatched(video.id)
    readonly property bool bookmarked: library.revision >= 0 && library.isBookmarked(video.id)
    readonly property int downloadState: downloads.items.length >= 0 ? downloads.state(video.id) : -1

    contentHeight: column.height + 2 * Theme.paddingMedium

    Column {
        id: column
        x: Theme.horizontalPageMargin
        y: Theme.paddingMedium
        width: parent.width - 2 * x
        spacing: Theme.paddingSmall / 2

        Label {
            width: parent.width
            font.pixelSize: Theme.fontSizeExtraSmall
            color: item.highlighted ? Theme.highlightColor : Theme.secondaryHighlightColor
            truncationMode: TruncationMode.Fade
            text: (video.topic || "") + " · " + video.channel
        }

        Label {
            width: parent.width
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
            color: item.highlighted ? Theme.highlightColor
                                    : (item.watched ? Theme.secondaryColor : Theme.primaryColor)
            text: video.title
        }

        Label {
            width: parent.width
            font.pixelSize: Theme.fontSizeExtraSmall
            color: item.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor
            truncationMode: TruncationMode.Fade
            text: {
                var parts = [Util.date(video.timestamp), Util.minutes(video.duration)]
                if (item.watched) parts.push("gesehen")
                if (item.bookmarked) parts.push("gemerkt")
                if (item.downloadState === 2) parts.push("heruntergeladen")
                else if (item.downloadState === 0 || item.downloadState === 1) parts.push("wird geladen")
                return parts.filter(function(p) { return p }).join(" · ")
            }
        }

        Rectangle {
            visible: item.position > 0 && video.duration > 0
            width: parent.width
            height: Math.max(2, Math.round(Theme.paddingSmall / 2))
            radius: height / 2
            color: Theme.rgba(Theme.highlightBackgroundColor, 0.25)

            Rectangle {
                height: parent.height
                radius: parent.radius
                width: parent.width * Math.min(1, item.position / video.duration)
                color: Theme.highlightColor
            }
        }
    }

    function showDetails() {
        pageStack.push(Qt.resolvedUrl("../pages/VideoPage.qml"), { video: video })
    }

    onClicked: resumeOnTap ? app.playVideo(video) : showDetails()

    menu: Component {
        ContextMenu {
            MenuItem {
                visible: item.resumeOnTap
                text: "Details"
                onClicked: item.showDetails()
            }
            MenuItem {
                visible: !item.resumeOnTap
                text: item.position > 0 ? "Weiterschauen (" + Util.clock(item.position) + ")" : "Abspielen"
                onClicked: app.playVideo(video)
            }
            MenuItem {
                text: item.bookmarked ? "Nicht mehr merken" : "Merken"
                onClicked: library.setBookmarked(video, !item.bookmarked)
            }
            MenuItem {
                visible: item.downloadState < 0
                text: "Herunterladen"
                onClicked: app.startDownload(video)
            }
            MenuItem {
                visible: item.position > 0
                text: "Aus „Weiterschauen“ entfernen"
                onClicked: library.forgetProgress(video.id)
            }
        }
    }
}
