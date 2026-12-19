import QtQuick
import QtWebView
import Tempest.Video

// Shows YouTube's player. Covers everything that lies in its area.
WebView {
    id: root

    required property YouTubeEngine youtube

    url: youtube.page
    onUrlChanged: {
        // Links inside the player belong into the browser.
        const address = url.toString();
        if (address === "" || address === "about:blank" || address === youtube.page.toString())
            return;
        if (address.startsWith("https://"))
            Qt.openUrlExternally(url);
        url = Qt.binding(() => root.youtube.page);
    }

    Connections {
        target: root.youtube
        function onScriptRequested(script) { root.runJavaScript(script); }
    }
}
