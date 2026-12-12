import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page
    allowedOrientations: Orientation.All

    readonly property var values: ["hd", "normal", "low"]

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width

            PageHeader { title: "Einstellungen" }

            SectionHeader { text: "Ton" }

            Slider {
                width: parent.width
                label: "Lautstärke-Anhebung"
                minimumValue: 0
                maximumValue: 18
                stepSize: 3
                value: settings.volumeBoost
                valueText: value > 0 ? "+" + value + " dB" : "aus"
                onReleased: settings.volumeBoost = value
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeExtraSmall
                color: Theme.secondaryHighlightColor
                text: "Fernsehton ist leiser abgemischt als Musik und andere Apps (−23 LUFS). Die Anhebung gleicht das aus, ein Begrenzer verhindert Verzerrungen. Gilt sofort, auch während der Wiedergabe."
            }

            TextSwitch {
                text: "Klare Sprache bevorzugen"
                description: "ARD, ZDF, ONE und weitere Sender bieten eine Tonspur mit leiserer Musik und lauterer Sprache. Im Player lässt sich die Tonspur jederzeit wechseln (Ton: … antippen)."
                checked: settings.preferClearSpeech
                onClicked: settings.preferClearSpeech = !settings.preferClearSpeech
            }

            TextSwitch {
                text: "Sprache hervorheben"
                description: "Verstärkt Stimmen aus der Mitte des Stereobilds gegenüber Musik und Geräuschen. Gilt sofort."
                checked: settings.enhanceSpeech
                onClicked: settings.enhanceSpeech = !settings.enhanceSpeech
            }

            SectionHeader { text: "Bild" }

            TextSwitch {
                text: "Kamera-Aussparung freihalten"
                description: "Lässt neben der Kamera einen schwarzen Rand frei, links und rechts gleich breit, damit die Kamera nichts vom Bild verdeckt. Aus: das Bild nutzt den ganzen Bildschirm. Gilt sofort."
                checked: settings.keepNotchClear
                onClicked: settings.keepNotchClear = !settings.keepNotchClear
            }

            SectionHeader { text: "Mediathek" }

            ComboBox {
                label: "Wiedergabequalität"
                description: "Für Videos aus der Mediathek. Live-TV passt die Qualität selbst an."
                currentIndex: Math.max(0, page.values.indexOf(settings.quality))
                menu: ContextMenu {
                    MenuItem { text: "HD" }
                    MenuItem { text: "Normal" }
                    MenuItem { text: "Niedrig (spart Datenvolumen)" }
                }
                onCurrentIndexChanged: settings.quality = page.values[currentIndex]
            }

            ComboBox {
                label: "Downloadqualität"
                currentIndex: Math.max(0, page.values.indexOf(settings.downloadQuality))
                menu: ContextMenu {
                    MenuItem { text: "HD" }
                    MenuItem { text: "Normal" }
                    MenuItem { text: "Niedrig" }
                }
                onCurrentIndexChanged: settings.downloadQuality = page.values[currentIndex]
            }

            TextSwitch {
                text: "Kurze Clips ausblenden"
                description: "Trailer und Ausschnitte unter 5 Minuten erscheinen nicht in der Suche."
                checked: settings.hideShortClips
                onCheckedChanged: settings.hideShortClips = checked
            }

            SectionHeader { text: "Über" }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeExtraSmall
                color: Theme.secondaryHighlightColor
                textFormat: Text.StyledText
                linkColor: Theme.highlightColor
                onLinkActivated: Qt.openUrlExternally(link)
                text: "Mattscheibe zeigt Live-TV und die Mediatheken der öffentlich-rechtlichen Sender.<br><br>"
                      + "Suche: <a href='https://mediathekviewweb.de'>MediathekViewWeb</a>. "
                      + "Senderliste, Livestreams und Programminfos: "
                      + "<a href='https://github.com/mediathekview/zapp'>Zapp</a> (MIT-Lizenz). "
                      + "Alle Inhalte gehören den jeweiligen Sendern."
            }
        }

        VerticalScrollDecorator { }
    }
}
