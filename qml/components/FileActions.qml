import QtQuick 2.0
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0

// Copy, move and delete for the file lists of an app. One instance (id
// fileActions) lives in the ApplicationWindow; the work is done by the
// context property fileJobs (src/filejobs.*).
// Shared by several apps, see "File actions" in harbour-flimmer/CLAUDE.md.
Item {
    id: actions

    property var bars: []          // deletions still counting down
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
    // before it. Every deletion has its own bar and time; the bars stack from top to
    // bottom. action replaces the plain deletion where the app has more to clean up.
    function remove(page, path, name, action) {
        var mine = bars.filter(function(b) { return b.owner === page })
        var slot = 0
        for (var i = 0; i < mine.length; ++i) {
            if (path === mine[i].path || path.indexOf(mine[i].path + "/") === 0) {
                Notices.show("Wird schon gelöscht", Notice.Short, Notice.Bottom)
                return
            }
            slot = Math.max(slot, mine[i].slot + 1)
        }
        var bar = barComponent.createObject(page, {
            owner: page, path: path, slot: slot,
            action: action || function() { fileJobs.remove(path) }
        })
        bars = bars.concat([bar])
        bar.execute("Lösche „%1“".arg(name || nameOf(path)))
    }

    // The bars move up when one above them is gone, but never under a finger:
    // the tap that saves a file would miss its bar.
    function restack() {
        if (bars.some(function(b) { return b.down }))
            return // onDownChanged comes back here
        for (var i = 0; i < bars.length; ++i)
            bars[i].slot = i
    }

    function pushWhenIdle(component, properties) {
        pendingPages = pendingPages.concat([{ component: component, properties: properties || {} }])
        idleTimer.start()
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
        id: barComponent
        RemorsePopup {
            id: bar
            property Item owner
            property string path
            property var action
            property int slot
            property real place: slot
            property bool started
            property bool due

            // Silica calls this when the time is up or the bar is swiped away. When the
            // page is left or the app closes it executes without it: that must not delete.
            function _trigger() {
                due = true
                trigger()
            }

            function forget() {
                actions.bars = actions.bars.filter(function(b) { return b !== bar })
                actions.restack()
            }

            Behavior on place { NumberAnimation { duration: 200; easing.type: Easing.InOutQuad } }
            transform: Translate { y: bar.place * (bar.height + Theme.paddingSmall) }
            opacity: state === "inactive" ? 0 : 1
            Behavior on opacity { FadeAnimation { duration: 150 } }

            onDownChanged: if (!down) actions.restack()
            onTriggered: {
                if (due)
                    action()
                else if (owner && actions.bars[0] === bar)
                    Notices.show("Löschen abgebrochen", Notice.Short, Notice.Bottom)
            }
            onStateChanged: {
                if (state === "active") {
                    started = true
                } else if (state === "" && started) {
                    forget()
                    destroy()
                }
            }
            Component.onDestruction: {
                forget()
                // overlapping bars each remember it as hidden
                if (owner && actions.bars.length === 0)
                    owner.showNavigationIndicator = true
            }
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
