import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../util.js" as Util

Page {
    id: page
    allowedOrientations: Orientation.All

    property string query: ""
    property string channelFilter: ""
    property int offset: 0
    property int total: 0
    property bool loading: false
    property int requestId: 0
    readonly property bool searching: query.trim().length > 0 || channelFilter.length > 0
    readonly property bool more: searching && offset < total

    // one model for both views: search results, or "Weiterschauen" and "Merkliste"
    ListModel { id: entries }

    function showHome() {
        entries.clear()
        var cont = library.continueWatching
        for (var i = 0; i < cont.length; i++)
            entries.append({ section: "Weiterschauen", json: JSON.stringify(cont[i]) })
        var marks = library.bookmarks
        for (var j = 0; j < marks.length; j++)
            entries.append({ section: "Merkliste", json: JSON.stringify(marks[j]) })
    }

    function search(append) {
        if (!searching) {
            requestId++
            loading = false
            showHome()
            return
        }
        if (!append) {
            offset = 0
            total = 0
            entries.clear()
        }
        var rid = ++requestId
        loading = true
        var body = {
            queries: Util.buildQueries(query, channelFilter),
            sortBy: "timestamp",
            sortOrder: "desc",
            future: false,
            offset: offset,
            size: 30
        }
        if (settings.hideShortClips) body.duration_min = 300

        var xhr = new XMLHttpRequest()
        xhr.onreadystatechange = function() {
            if (xhr.readyState !== 4 || rid !== requestId) return
            loading = false
            var data = null
            try { data = JSON.parse(xhr.responseText) } catch (e) { }
            if (!data || !data.result) {
                errorText = "Suche fehlgeschlagen" + (xhr.status ? " (HTTP " + xhr.status + ")" : "")
                return
            }
            errorText = ""
            var results = data.result.results || []
            for (var i = 0; i < results.length; i++)
                entries.append({ section: "", json: JSON.stringify(results[i]) })
            offset += results.length
            total = results.length > 0 ? data.result.queryInfo.totalResults : offset
        }
        xhr.open("POST", "https://mediathekviewweb.de/api/query")
        xhr.setRequestHeader("Content-Type", "text/plain")
        xhr.send(JSON.stringify(body))
    }

    property string errorText: ""

    Timer {
        id: debounce
        interval: 700
        onTriggered: search(false)
    }

    Connections {
        target: library
        onChanged: if (!page.searching) showHome()
    }

    Connections {
        target: settings
        onHideShortClipsChanged: if (page.searching) search(false)
    }

    SilicaListView {
        id: list
        anchors.fill: parent
        model: entries

        header: Column {
            width: list.width

            PageHeader {
                title: "Mediathek"
                description: page.searching && page.total > 0
                             ? page.total.toLocaleString(Qt.locale("de_DE"), "f", 0) + " Treffer" : ""
            }

            SearchField {
                id: searchField
                width: parent.width
                placeholderText: "Sendung, Thema oder Titel"
                inputMethodHints: Qt.ImhNoPredictiveText
                onTextChanged: {
                    page.query = text
                    debounce.restart()
                }
                EnterKey.iconSource: "image://theme/icon-m-enter-close"
                EnterKey.onClicked: {
                    debounce.stop()
                    page.search(false)
                    focus = false
                }
            }

            ComboBox {
                width: parent.width
                label: "Sender"
                menu: ContextMenu {
                    MenuItem { text: "Alle" }
                    Repeater {
                        model: Util.mediathekChannels
                        MenuItem { text: modelData }
                    }
                }
                onCurrentIndexChanged: {
                    page.channelFilter = currentIndex > 0 ? Util.mediathekChannels[currentIndex - 1] : ""
                    debounce.stop()
                    page.search(false)
                }
            }
        }

        section.property: "section"
        section.delegate: SectionHeader {
            text: section
            height: section.length > 0 ? implicitHeight : 0
            visible: section.length > 0
        }

        delegate: VideoItem {
            video: JSON.parse(model.json)
        }

        footer: Item {
            width: list.width
            height: Theme.itemSizeLarge
            BusyIndicator {
                anchors.centerIn: parent
                running: page.loading && entries.count > 0
                size: BusyIndicatorSize.Medium
            }
        }

        onAtYEndChanged: {
            if (atYEnd && page.more && !page.loading && entries.count > 0)
                page.search(true)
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
        }

        BusyIndicator {
            anchors.centerIn: parent
            size: BusyIndicatorSize.Large
            running: page.loading && entries.count === 0
        }

        ViewPlaceholder {
            enabled: !page.loading && entries.count === 0
            text: page.errorText ? page.errorText
                                 : (page.searching ? "Nichts gefunden" : "Alle Mediatheken durchsuchen")
            hintText: page.searching || page.errorText ? ""
                     : "„!arte“ filtert nach Sender, „#tatort“ nach Thema. Angefangene und gemerkte Sendungen erscheinen hier."
        }

        VerticalScrollDecorator { }
    }

    Component.onCompleted: showHome()
}
