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

    Http { id: http }

    function get(url, callback) {
        http.send("GET", url, null, function(status, text) {
            var data = null
            if (status === 200) {
                try { data = JSON.parse(text) } catch (e) { }
            }
            callback(data)
        })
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

    // Favourites first, in the order they were added, then the others in the
    // usual order. The model holds indexes into Channels.list.
    ListModel { id: channelModel }

    function favorites() {
        return settings.favoriteChannels.split(" ").filter(function(id) { return id.length > 0 })
    }

    function sortChannels() {
        var ids = favorites(), order = []
        for (var f = 0; f < ids.length; f++)
            for (var i = 0; i < Channels.list.length; i++)
                if (Channels.list[i].id === ids[f]) order.push({ channelIndex: i, favorite: true })
        for (i = 0; i < Channels.list.length; i++)
            if (ids.indexOf(Channels.list[i].id) < 0) order.push({ channelIndex: i, favorite: false })

        // move the tiles instead of building the list again: it keeps its place
        for (var to = 0; to < order.length; to++) {
            var from = to
            while (from < channelModel.count && channelModel.get(from).channelIndex !== order[to].channelIndex) from++
            if (from >= channelModel.count) {
                channelModel.insert(to, order[to])
                continue
            }
            if (from !== to) channelModel.move(from, to, 1)
            channelModel.setProperty(to, "favorite", order[to].favorite)
        }
    }

    // position in the favourites, -1 removes
    function setFavorite(id, position) {
        var ids = favorites().filter(function(other) { return other !== id })
        if (position >= 0) ids.splice(position, 0, id)
        settings.favoriteChannels = ids.join(" ")
        sortChannels()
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

        model: channelModel

        move: Transition { NumberAnimation { properties: "x,y"; duration: 200; easing.type: Easing.InOutQuad } }
        moveDisplaced: Transition { NumberAnimation { properties: "x,y"; duration: 200; easing.type: Easing.InOutQuad } }

        delegate: ChannelTile {
            id: tile
            channel: Channels.list[channelIndex]
            favorite: model.favorite
            show: page.currentShow(channel.id)
            progress: page.progressOf(show)
            onClicked: app.playLive(channel, page.streamUrl(channel), show)

            // delayed: the tiles move when the menu has closed
            menu: Component {
                ContextMenu {
                    MenuItem {
                        visible: !tile.favorite
                        text: "Zu den Favoriten"
                        onDelayedClick: page.setFavorite(tile.channel.id, page.favorites().length)
                    }
                    MenuItem {
                        visible: tile.favorite && model.index > 0
                        text: "Ganz nach vorn"
                        onDelayedClick: page.setFavorite(tile.channel.id, 0)
                    }
                    MenuItem {
                        visible: tile.favorite
                        text: "Aus den Favoriten entfernen"
                        onDelayedClick: page.setFavorite(tile.channel.id, -1)
                    }
                }
            }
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
        sortChannels()
        loadStreams()
        loadAllPrograms()
    }
}
