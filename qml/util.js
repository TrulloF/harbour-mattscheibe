.pragma library

// Channel names as MediathekViewWeb uses them (for the search filter)
var mediathekChannels = ["ARD", "ZDF", "ARTE.DE", "3Sat", "KiKA", "PHOENIX", "tagesschau24", "ONE",
                         "ARD-alpha", "ZDFinfo", "ZDFneo", "ZDF-tivi", "BR", "HR", "MDR", "NDR", "RBB",
                         "Radio Bremen TV", "SR", "SWR", "WDR", "DW", "Funk.net", "ORF", "SRF"]

function pad(n) { return n < 10 ? "0" + n : "" + n }

// 5025 -> "1:23:45", 300 -> "5:00"
function clock(seconds) {
    seconds = Math.max(0, Math.floor(seconds || 0))
    var h = Math.floor(seconds / 3600), m = Math.floor(seconds / 60) % 60, s = seconds % 60
    return (h > 0 ? h + ":" + pad(m) : m) + ":" + pad(s)
}

// 5025 -> "1 Std. 24 Min.", 300 -> "5 Min."
function minutes(seconds) {
    var total = Math.round((seconds || 0) / 60)
    if (total < 1) return Math.max(0, Math.round(seconds || 0)) + " Sek."
    var h = Math.floor(total / 60), m = total % 60
    return h > 0 ? h + " Std." + (m > 0 ? " " + m + " Min." : "") : m + " Min."
}

// unix seconds -> "Do., 11.12.2026"
function date(timestamp) {
    if (!timestamp) return ""
    var d = new Date(timestamp * 1000)
    var days = ["So.", "Mo.", "Di.", "Mi.", "Do.", "Fr.", "Sa."]
    return days[d.getDay()] + ", " + pad(d.getDate()) + "." + pad(d.getMonth() + 1) + "." + d.getFullYear()
}

// ISO time string -> "20:15"
function time(iso) {
    var d = new Date(iso)
    return pad(d.getHours()) + ":" + pad(d.getMinutes())
}

function size(bytes) {
    if (!bytes || bytes <= 0) return ""
    if (bytes >= 1073741824) return (bytes / 1073741824).toFixed(1).replace(".", ",") + " GB"
    return Math.round(bytes / 1048576) + " MB"
}

// available qualities of a MediathekViewWeb video, best first
function qualities(video) {
    var q = []
    if (video && video.url_video_hd) q.push("hd")
    if (video && video.url_video) q.push("normal")
    if (video && video.url_video_low) q.push("low")
    return q
}

function qualityName(q) {
    return q === "hd" ? "HD" : (q === "low" ? "Niedrig" : "Normal")
}

// URL for the wanted quality, falling back to the nearest available one
function videoUrl(video, quality) {
    if (!video) return ""
    var order = quality === "hd" ? ["url_video_hd", "url_video", "url_video_low"]
              : quality === "low" ? ["url_video_low", "url_video", "url_video_hd"]
              : ["url_video", "url_video_hd", "url_video_low"]
    for (var i = 0; i < order.length; i++)
        if (video[order[i]]) return video[order[i]]
    return ""
}

function qualityOf(video, quality) {
    var url = videoUrl(video, quality)
    return url === video.url_video_hd ? "hd" : (url === video.url_video_low ? "low" : "normal")
}

// Turn the search text into MediathekViewWeb queries:
// "!ard" filters by channel, "#tatort" by topic, everything else searches title and topic.
function buildQueries(text, channel) {
    var queries = []
    var rest = []
    var words = (text || "").trim().split(/\s+/)
    for (var i = 0; i < words.length; i++) {
        var w = words[i]
        if (!w) continue
        if (w.charAt(0) === "!" && w.length > 1)
            queries.push({ fields: ["channel"], query: w.substring(1) })
        else if (w.charAt(0) === "#" && w.length > 1)
            queries.push({ fields: ["topic"], query: w.substring(1) })
        else
            rest.push(w)
    }
    if (rest.length > 0)
        queries.push({ fields: ["title", "topic"], query: rest.join(" ") })
    if (channel)
        queries.push({ fields: ["channel"], query: channel })
    return queries
}
