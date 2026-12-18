import QtQuick 2.0

// Web requests that end: XMLHttpRequest has no timeout in Qt 5.6, so a
// connection that hangs would never call back.
Item {
    id: http
    property int timeout: 20000

    // callback(status, text) is called exactly once; status 0 = no answer
    function send(method, url, body, callback) {
        var xhr = new XMLHttpRequest()
        var timer = timerComponent.createObject(http)
        var done = false
        function finish(status, text) {
            if (done) return
            done = true
            timer.destroy()
            callback(status, text)
        }
        timer.triggered.connect(function() {
            finish(0, "")
            xhr.abort()
        })
        xhr.onreadystatechange = function() {
            if (!done && xhr.readyState === 4) finish(xhr.status, xhr.responseText)
        }
        xhr.open(method, url)
        if (body !== null) xhr.setRequestHeader("Content-Type", "text/plain")
        xhr.send(body === null ? undefined : body)
    }

    Component {
        id: timerComponent
        Timer {
            interval: http.timeout
            running: true
        }
    }
}
