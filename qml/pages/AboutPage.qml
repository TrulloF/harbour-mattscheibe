import QtQuick 2.0
import Sailfish.Silica 1.0

// The same layout in all of our apps (github/CLAUDE.md, "About pages"): icon,
// name and version, what the app does, notes, then license and components.
Page {
    id: page

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingLarge

            PageHeader { title: "Über Mattscheibe" }

            Image {
                anchors.horizontalCenter: parent.horizontalCenter
                source: "/usr/share/icons/hicolor/172x172/apps/harbour-mattscheibe.png"
                width: Theme.iconSizeExtraLarge
                height: width
            }

            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Mattscheibe" + " " + appVersion
                font.pixelSize: Theme.fontSizeLarge
                color: Theme.highlightColor
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                color: Theme.highlightColor
                text: "Live-Fernsehen und die Mediatheken der öffentlich-rechtlichen Sender: Senderliste mit Programm, Suche in den Mediatheken, Downloads, Weiterschauen und Merkliste."
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryHighlightColor
                text: "Keine offizielle App der Sender. Alle Inhalte gehören den jeweiligen Sendern."
            }

            LinkedLabel {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryColor
                linkColor: Theme.secondaryHighlightColor
                text: "Lizenz: GPLv3<br>Suche: <a href='https://mediathekviewweb.de'>MediathekViewWeb</a>. Senderliste, Livestreams und Programminfos: <a href='https://github.com/mediathekview/zapp'>Zapp</a> (MIT-Lizenz).<br>Benutzt libmpv, FFmpeg und libssh (aus Flimmer)."
            }
        }

        VerticalScrollDecorator {}
    }
}
