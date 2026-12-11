import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../channels.js" as Channels

Page {
    id: page
    allowedOrientations: Orientation.All

    readonly property string backend: "https://api.zapp.mediathekview.de/v1/"

    property var streamUrls: ({})   // channel id -> current stream URL
    property var programs: ({})     // channel id -> [shows]
    property real now: Date.now()

    function get(url, callback) {
        var xhr = new XMLHttpRequest()
        xhr.onreadystatechange = function() {
            if (xhr.readyState !== 4) return
            var data = null
            if (xhr.status === 200) {
                try { data = JSON.parse(xhr.responseText) } catch (e) { }
            }
            callback(data)
        }
        xhr.open("GET", url)
        xhr.send()
    }

    function loadStreams() {
        get(backend + "channelInfoList", function(data) {
            if (!data) return
            var urls = {}
            for (var id in data)
                if (data[id] && data[id].streamUrl) urls[id] = data[id].streamUrl
            streamUrls = urls
        })
    }

    function loadProgram(id) {
        get(backend + "shows/" + id, function(data) {
            var copy = {}
            for (var k in programs) copy[k] = programs[k]
            copy[id] = (data && data.shows) ? data.shows : []
            programs = copy
        })
    }

    function loadAllPrograms() {
        for (var i = 0; i < Channels.list.length; i++)
            loadProgram(Channels.list[i].id)
    }

    function currentShow(id) {
        var shows = programs[id]
        if (!shows) return null
        for (var i = 0; i < shows.length; i++) {
            var s = shows[i]
            if (new Date(s.startTime).getTime() <= now && now < new Date(s.endTime).getTime()) return s
        }
        return null
    }

    function progressOf(show) {
        if (!show) return 0
        var start = new Date(show.startTime).getTime(), end = new Date(show.endTime).getTime()
        return end > start ? (now - start) / (end - start) : 0
    }

    function streamUrl(channel) {
        return streamUrls[channel.id] || channel.streamUrl
    }

    // refresh the clock and reload channels whose show has ended
    Timer {
        interval: 30000
        repeat: true
        running: Qt.application.active
        triggeredOnStart: true
        onTriggered: {
            page.now = Date.now()
            for (var i = 0; i < Channels.list.length; i++) {
                var id = Channels.list[i].id
                if (programs[id] !== undefined && currentShow(id) === null) loadProgram(id)
            }
        }
    }

    SilicaGridView {
        id: grid
        anchors.fill: parent

        readonly property int columns: page.isPortrait ? 2 : 4
        cellWidth: Math.floor(width / columns)
        cellHeight: Math.round((cellWidth - 2 * Theme.paddingSmall) * 0.42) + 3 * Theme.paddingSmall
                    + Theme.fontSizeExtraSmall * 1.3 + Theme.fontSizeTiny * 1.3 + Theme.paddingMedium

        header: Item {
            width: grid.width
            height: header.height
            PageHeader {
                id: header
                width: parent.width
                title: "Live-TV"
                description: "Wischen für die Mediathek"
            }
        }

        model: Channels.list

        delegate: ChannelTile {
            width: grid.cellWidth
            height: grid.cellHeight
            channel: modelData
            show: page.currentShow(modelData.id)
            progress: page.progressOf(show)
            onClicked: app.playLive(modelData, page.streamUrl(modelData), show)
        }

        PullDownMenu {
            MenuItem {
                text: "Einstellungen"
                onClicked: pageStack.push(Qt.resolvedUrl("SettingsPage.qml"))
            }
            MenuItem {
                text: downloads.activeCount > 0 ? "Downloads (" + downloads.activeCount + " aktiv)" : "Downloads"
                onClicked: pageStack.push(Qt.resolvedUrl("DownloadsPage.qml"))
            }
            MenuItem {
                text: "Programm aktualisieren"
                onClicked: { loadStreams(); loadAllPrograms() }
            }
            MenuItem {
                text: "Mediathek durchsuchen"
                onClicked: pageStack.navigateForward()
            }
        }

        VerticalScrollDecorator { }
    }

    onStatusChanged: {
        if (status === PageStatus.Active && !canNavigateForward)
            pageStack.pushAttached(Qt.resolvedUrl("MediathekPage.qml"))
    }

    Component.onCompleted: {
        loadStreams()
        loadAllPrograms()
    }
}
