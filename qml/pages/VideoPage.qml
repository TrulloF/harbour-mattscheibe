import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../util.js" as Util

Page {
    id: page
    allowedOrientations: Orientation.All

    property var video

    readonly property var qualities: Util.qualities(video)
    property string quality: Util.qualityOf(video, settings.quality)

    readonly property real position: library.revision >= 0 ? library.position(video.id) : 0
    readonly property bool watched: library.revision >= 0 && library.isWatched(video.id)
    readonly property bool bookmarked: library.revision >= 0 && library.isBookmarked(video.id)
    // re-evaluated whenever the download list changes
    readonly property int downloadState: downloads.items.length >= 0 ? downloads.state(video.id) : -1
    readonly property real downloadProgress: downloads.items.length >= 0 && downloads.progressTick >= 0
                                              ? downloads.progress(video.id) : 0

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        PullDownMenu {
            MenuItem {
                visible: /^https?:\/\//i.test(video.url_website || "")
                text: "Webseite öffnen"
                onClicked: Qt.openUrlExternally(video.url_website)
            }
            MenuItem {
                text: page.watched ? "Als ungesehen markieren" : "Als gesehen markieren"
                onClicked: library.setWatched(video, !page.watched)
            }
            MenuItem {
                text: page.bookmarked ? "Nicht mehr merken" : "Merken"
                onClicked: library.setBookmarked(video, !page.bookmarked)
            }
        }

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader {
                title: video.topic || video.channel
                description: video.channel
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeLarge
                color: Theme.highlightColor
                text: video.title
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryHighlightColor
                text: {
                    var parts = [Util.date(video.timestamp), Util.minutes(video.duration)]
                    if (page.watched) parts.push("gesehen")
                    if (page.bookmarked) parts.push("gemerkt")
                    return parts.filter(function(p) { return p }).join(" · ")
                }
            }

            Item { width: 1; height: Theme.paddingSmall }

            // --- play ------------------------------------------------------------
            ButtonLayout {
                Button {
                    text: page.position > 0 ? "Weiterschauen ab " + Util.clock(page.position) : "Abspielen"
                    onClicked: app.playVideo(video, page.quality, false)
                }
                Button {
                    visible: page.position > 0
                    text: "Von vorn"
                    onClicked: app.playVideo(video, page.quality, true)
                }
            }

            ComboBox {
                visible: page.qualities.length > 1 && page.downloadState !== 2
                label: "Qualität"
                currentIndex: Math.max(0, page.qualities.indexOf(page.quality))
                menu: ContextMenu {
                    Repeater {
                        model: page.qualities
                        MenuItem { text: Util.qualityName(modelData) }
                    }
                }
                onCurrentIndexChanged: page.quality = page.qualities[currentIndex] || page.quality
            }

            // --- download --------------------------------------------------------
            Item {
                width: parent.width
                height: downloadColumn.height

                Column {
                    id: downloadColumn
                    width: parent.width
                    spacing: Theme.paddingSmall

                    // the countdown of a deletion covers the button
                    Item {
                        width: parent.width
                        height: Math.max(downloadButton.height, Theme.itemSizeSmall)

                        Item {
                            id: downloadArea
                            anchors.fill: parent

                                ButtonLayout {
                                    id: downloadButton
                                    Button {
                                        text: {
                                            switch (page.downloadState) {
                                            case 0:
                                            case 1: return "Download anhalten"
                                            case 2: return "Download löschen"
                                            case 3:
                                            case 4: return "Download fortsetzen"
                                            default: return "Herunterladen" + (video.size ? " (" + Util.size(video.size) + ")" : "")
                                            }
                                        }
                                        onClicked: {
                                            switch (page.downloadState) {
                                            case 0:
                                            case 1: downloads.pause(video.id); break
                                            case 2: fileActions.remove(page, video.id, video.title,
                                                                      function() { downloads.remove(video.id) }); break
                                            case 3:
                                            case 4: downloads.resume(video.id); break
                                            default: app.startDownload(video, page.quality)
                                            }
                                        }
                                    }
                                }
                        }
                        CountdownRow {
                            countdowns: fileActions.countdowns
                            owner: page
                            path: video.id
                            target: downloadArea
                        }
                    }

                    ProgressBar {
                        width: parent.width
                        visible: page.downloadState === 0 || page.downloadState === 1
                                 || page.downloadState === 3 || page.downloadState === 4
                        minimumValue: 0
                        maximumValue: 1
                        value: page.downloadProgress
                        label: page.downloadState === 3 ? "Fehler, zum Fortsetzen tippen"
                             : page.downloadState === 4 ? "Angehalten"
                             : Math.round(page.downloadProgress * 100) + " %"
                    }

                    Label {
                        x: Theme.horizontalPageMargin
                        width: parent.width - 2 * x
                        visible: page.downloadState === 2
                        wrapMode: Text.Wrap
                        font.pixelSize: Theme.fontSizeExtraSmall
                        color: Theme.secondaryColor
                        text: "Heruntergeladen, wird ohne Internet abgespielt."
                    }
                }
            }

            SectionHeader { text: "Beschreibung"; visible: !!video.description }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: !!video.description
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.highlightColor
                text: video.description || ""
            }
        }

        VerticalScrollDecorator { }
    }
}
