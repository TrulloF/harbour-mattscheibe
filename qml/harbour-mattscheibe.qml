import QtQuick 2.0
import Sailfish.Silica 1.0
import io.github.trullof 1.0
import Nemo.Notifications 1.0
import "pages"
import "components"
import "util.js" as Util

ApplicationWindow {
    id: app

    // what the cover shows; set by the player page
    property string nowPlayingTitle: ""
    property string nowPlayingSubtitle: ""
    property var activePlayer: null

    // ~/.config/io.github.trullof/harbour-mattscheibe/harbour-mattscheibe.conf; dconf up to 0.3.4
    AppSettings {
        id: settings
        dconfPath: "/apps/harbour-mattscheibe"
        property string quality: "normal"          // hd, normal, low
        property string downloadQuality: "normal"
        property bool hideShortClips: false        // hide trailers and clips under 5 minutes
        property real volumeBoost: 9               // dB, applied by the player page (FFmpeg volume + limiter)
        property bool preferClearSpeech: false     // pick the "Klare Sprache" track of live streams if there is one
        property bool subtitles: false             // show subtitles (UT button in the player)
        property bool enhanceSpeech: false         // FFmpeg dialoguenhance: lift the centre (speech) of stereo sound
        property string favoriteChannels: ""       // channel ids, separated by spaces, in the order shown
        property bool keepNotchClear: true         // black bars beside the camera notch instead of video under it
    }

    FileActions { id: fileActions } // copy, move, delete

    Notification {
        id: notification
        appName: "Mattscheibe"
        appIcon: "harbour-mattscheibe"
        isTransient: true
    }

    Connections {
        target: downloads
        onFinished: {
            notification.previewSummary = "Download fertig"
            notification.previewBody = title
            notification.summary = "Download fertig"
            notification.body = title
            notification.publish()
        }
        onFailed: {
            notification.previewSummary = "Download fehlgeschlagen"
            notification.previewBody = title + " (" + error + ")"
            notification.summary = notification.previewSummary
            notification.body = notification.previewBody
            notification.publish()
        }
    }

    // Plays a Mediathek video: the downloaded file if there is one, otherwise the stream
    function playVideo(video, quality, fromStart) {
        var local = downloads.localFile(video.id)
        var source = local ? "file://" + local : Util.videoUrl(video, quality || settings.quality)
        if (!local && !/^https?:\/\//i.test(source)) return
        var start = fromStart ? 0 : library.position(video.id)
        pageStack.push(Qt.resolvedUrl("pages/PlayerPage.qml"), {
                           source: source,
                           title: video.title,
                           subtitle: video.topic + " · " + video.channel,
                           video: video,
                           subtitleUrl: video.url_subtitle || "",
                           subtitleFile: downloads.localSubtitle(video.id),
                           startPosition: start
                       })
    }

    function playLive(channel, url, show) {
        if (!/^https?:\/\//i.test(url)) return
        pageStack.push(Qt.resolvedUrl("pages/PlayerPage.qml"), {
                           source: url,
                           title: channel.name,
                           subtitle: show ? show.title : "",
                           live: true
                       })
    }

    function startDownload(video, quality) {
        var q = Util.qualityOf(video, quality || settings.downloadQuality)
        downloads.start(video, Util.videoUrl(video, q), q)
    }

    initialPage: Component { LivePage { } }
    cover: Qt.resolvedUrl("cover/CoverPage.qml")
    allowedOrientations: Orientation.All
    _defaultPageOrientations: Orientation.All // the about page is portrait only otherwise
}
