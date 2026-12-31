import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../util.js" as Util

Page {
    id: page
    allowedOrientations: Orientation.All

    // Not inside the context menu: it is gone when the countdown ends, and with
    // it everything the function refers to.
    function removeLater(entry) {
        var id = entry.id
        fileActions.remove(page, entry.file, entry.title, function() { downloads.remove(id) })
    }

    // named only for videos moved out of the download folder
    function movedTo(file) {
        var folder = file.substring(0, file.lastIndexOf("/"))
        return folder === downloads.folder ? "" : " · " + folder.substring(folder.lastIndexOf("/") + 1)
    }

    SilicaListView {
        id: list
        anchors.fill: parent
        model: downloads.items

        header: PageHeader {
            title: "Downloads"
            description: "Videos/Mattscheibe"
        }

        delegate: ListItem {
            id: item
            readonly property var entry: modelData
            readonly property bool active: entry.state === 0 || entry.state === 1
            // the numbers of a running download change without a new model
            readonly property real received: downloads.progressTick >= 0 ? downloads.received(entry.id) : 0
            readonly property real total: downloads.progressTick >= 0 ? downloads.total(entry.id) : 0
            readonly property real progress: total > 0 ? received / total : 0
            contentHeight: column.height + 2 * Theme.paddingMedium

            CountdownRow {
                countdowns: fileActions.countdowns
                owner: page
                path: entry.file
                target: item.contentItem
            }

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
                    text: (entry.topic || "") + " · " + entry.channel + " · " + Util.qualityName(entry.quality)
                }
                Label {
                    width: parent.width
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                    color: item.highlighted ? Theme.highlightColor : Theme.primaryColor
                    text: entry.title
                }
                Label {
                    width: parent.width
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: entry.state === 3 ? Theme.errorColor
                                             : (item.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor)
                    truncationMode: TruncationMode.Fade
                    text: {
                        var amount = Util.size(item.received) + (item.total > 0 ? " von " + Util.size(item.total) : "")
                        switch (entry.state) {
                        case 0: return "Wartet"
                        case 1: return Math.round(item.progress * 100) + " % · " + amount
                        case 2: return "Fertig · " + Util.size(entry.total) + page.movedTo(entry.file)
                        case 3: return "Fehler: " + entry.error + " · zum Fortsetzen tippen"
                        case 4: return "Angehalten · " + amount + " · zum Fortsetzen tippen"
                        }
                        return ""
                    }
                }
                Rectangle {
                    visible: entry.state !== 2 && item.total > 0
                    width: parent.width
                    height: Math.max(2, Math.round(Theme.paddingSmall / 2))
                    radius: height / 2
                    color: Theme.rgba(Theme.highlightBackgroundColor, 0.25)
                    Rectangle {
                        height: parent.height
                        radius: parent.radius
                        width: parent.width * Math.min(1, item.progress)
                        color: entry.state === 3 ? Theme.errorColor : Theme.highlightColor
                    }
                }
            }

            onClicked: {
                if (entry.state === 2) app.playVideo(entry.video)
                else if (item.active) downloads.pause(entry.id)
                else downloads.resume(entry.id)
            }

            menu: Component {
                ContextMenu {
                    MenuItem {
                        visible: entry.state === 2
                        text: "Abspielen"
                        onClicked: app.playVideo(entry.video)
                    }
                    MenuItem {
                        visible: item.active
                        text: "Anhalten"
                        onClicked: downloads.pause(entry.id)
                    }
                    MenuItem {
                        visible: entry.state === 3 || entry.state === 4
                        text: "Fortsetzen"
                        onClicked: downloads.resume(entry.id)
                    }
                    MenuItem {
                        visible: entry.state === 2
                        text: "Kopieren"
                        onClicked: fileActions.transfer(entry.file, false, entry.subtitleFile ? [entry.subtitleFile] : [])
                    }
                    MenuItem {
                        visible: entry.state === 2
                        text: "Verschieben"
                        onClicked: fileActions.transfer(entry.file, true, entry.subtitleFile ? [entry.subtitleFile] : [])
                    }
                    MenuItem {
                        text: entry.state === 2 ? "Löschen" : "Abbrechen"
                        onClicked: page.removeLater(entry)
                    }
                }
            }
        }

        ViewPlaceholder {
            enabled: list.count === 0
            text: "Keine Downloads"
            hintText: "Videos aus der Mediathek lassen sich über ihr Kontextmenü oder ihre Detailseite herunterladen."
        }

        VerticalScrollDecorator { }
    }
}
