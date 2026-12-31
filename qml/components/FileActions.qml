import QtQuick 2.0
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0

// Copy, move and delete for the file lists of an app. One instance (id
// fileActions) lives in the ApplicationWindow; the work is done by the
// context property fileJobs (src/filejobs.*).
// Shared by several apps, see "File actions" in harbour-flimmer/CLAUDE.md.
Item {
    id: actions

    property alias countdowns: countdowns // deletions still counting down
    property var pendingPages: []  // pushed once the page stack is idle

    // op: copy, move, delete; target: the new path after copy and move
    signal done(string op, string path, string target)

    function nameOf(path) {
        return path.substring(path.lastIndexOf("/") + 1)
    }

    // asks for the destination folder, then copies or moves
    function transfer(path, move, companions) {
        pageStack.push(pickerComponent, { source: path, move: move, companions: companions || [] })
    }

    // Deletes path after the remorse time, the only safety net: there is no dialog
    // before it. A CountdownRow in the row of the file shows the time. action
    // replaces the plain deletion where the app has more to clean up.
    function remove(page, path, name, action) {
        if (countdowns.covers(path)) {
            Notices.show("Wird schon gelöscht", Notice.Short, Notice.Bottom)
            return
        }
        countdowns.start(page, path, "Lösche „%1“".arg(name || nameOf(path)),
                         action || function() { fileJobs.remove(path) }, !action)
    }

    function pushWhenIdle(component, properties) {
        pendingPages = pendingPages.concat([{ component: component, properties: properties || {} }])
        idleTimer.start()
    }

    Countdowns {
        id: countdowns
        onAborted: Notices.show("Löschen abgebrochen", Notice.Short, Notice.Bottom)
    }

    Timer {
        id: idleTimer
        interval: 50
        repeat: true
        onTriggered: {
            if (pageStack.busy)
                return
            if (pendingPages.length === 0) {
                stop()
                return
            }
            var p = pendingPages[0]
            pendingPages = pendingPages.slice(1)
            pageStack.push(p.component, p.properties)
        }
    }

    // Longer copying gets a page with progress; deleting does not, since leaving
    // the list would cancel the other deletions that still count down.
    Timer {
        id: progressTimer
        interval: 400
        onTriggered: if (fileJobs.busy && fileJobs.op !== "delete") actions.pushWhenIdle(progressComponent)
    }

    Connections {
        target: fileJobs
        onChanged: if (fileJobs.busy && fileJobs.op && fileJobs.op !== "delete") progressTimer.restart()
        onFinished: {
            if (op === "delete")
                countdowns.finish(path)
            if (!ok) {
                actions.pushWhenIdle(messageComponent, { title: "Fehler", message: error })
                return
            }
            var name = actions.nameOf(path)
            var text = op === "copy" ? "„%1“ kopiert".arg(name)
                     : op === "move" ? "„%1“ verschoben".arg(name)
                     : "„%1“ gelöscht".arg(name)
            if (target && actions.nameOf(target) !== name)
                text += ", neuer Name: „%1“".arg(actions.nameOf(target))
            Notices.show(text, Notice.Long, Notice.Bottom)
            actions.done(op, path, target)
            if (error)
                actions.pushWhenIdle(messageComponent, { title: "Hinweis", message: error })
        }
    }

    Component {
        id: pickerComponent
        FolderPickerPage {
            property string source
            property bool move
            property var companions: []
            title: move ? "Verschieben nach" : "Kopieren nach"
            dialogTitle: move ? "Verschieben" : "Kopieren"
            onSelectedPathChanged: if (selectedPath) fileJobs.transfer(source, selectedPath, move, companions)
        }
    }

    Component {
        id: progressComponent
        Page {
            id: progressPage
            objectName: "fileProgressPage"
            backNavigation: false

            // closes itself once the work is done
            Timer {
                interval: 100
                repeat: true
                running: true
                onTriggered: {
                    if (!fileJobs.busy && !pageStack.busy && progressPage.status === PageStatus.Active) {
                        stop()
                        pageStack.pop()
                    }
                }
            }

            Column {
                anchors.centerIn: parent
                width: parent.width - 2 * Theme.horizontalPageMargin
                spacing: Theme.paddingLarge

                Label {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    font.pixelSize: Theme.fontSizeLarge
                    color: Theme.highlightColor
                    text: fileJobs.op === "move" ? "Verschiebe „%1“ …".arg(fileJobs.name)
                                                 : "Kopiere „%1“ …".arg(fileJobs.name)
                }
                ProgressBar {
                    width: parent.width
                    minimumValue: 0
                    maximumValue: 1
                    value: fileJobs.progress
                    valueText: Math.round(fileJobs.progress * 100) + " %"
                }
                Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "Abbrechen"
                    onClicked: fileJobs.cancel()
                }
            }
        }
    }

    Component {
        id: messageComponent
        Page {
            objectName: "fileMessagePage"
            property string title
            property string message

            SilicaFlickable {
                anchors.fill: parent
                contentHeight: column.height + Theme.paddingLarge

                Column {
                    id: column
                    width: parent.width
                    PageHeader { title: title }
                    Label {
                        x: Theme.horizontalPageMargin
                        width: parent.width - 2 * x
                        wrapMode: Text.Wrap
                        color: Theme.highlightColor
                        text: message
                    }
                }
                VerticalScrollDecorator { }
            }
        }
    }
}
