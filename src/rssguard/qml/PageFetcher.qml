import QtQuick
import QtWebEngine

// Loads, out of sight, an article of a site where the user is signed in, and hands its content over.
Item {
    id: root
    property int articleId: 0
    property string address
    visible: false
    width: 1200
    height: 1600

    function done(html) {
        const id = articleId
        articleId = 0
        settle.stop()
        limit.stop()
        front.pageLoaded(id, html)
    }
    function take() {
        settle.stop()
        if (!loader.item) return
        const id = articleId
        loader.item.runJavaScript("(function(){"
            // Messages the site keeps hidden (offers, sign-in panels) are not part of the article.
            + "const all=(document.body.textContent||'').length;const walk=e=>{for(const c of Array.from(e.children)){"
            + "if(/^(SCRIPT|NOSCRIPT|PICTURE|IMG|VIDEO|SOURCE|SVG)$/i.test(c.tagName))continue;const s=getComputedStyle(c);"
            + "if((s.display==='none'||s.visibility==='hidden')&&c.textContent.length<all/3)c.remove();else walk(c)}};walk(document.body);"
            + "const d=document.documentElement.cloneNode(true);"
            + "d.querySelectorAll('script:not([type=\"application/ld+json\"]),style,link[rel=stylesheet]').forEach(e=>e.remove());return d.outerHTML})()",
            WebEngineScript.ApplicationWorld, html => { if (id === root.articleId) root.done(html || "") })
    }

    Connections {
        target: front
        function onPageWanted(id, url) {
            root.articleId = 0
            root.address = url
            root.articleId = id
            settle.stop()
            limit.restart()
        }
    }
    // Subscribers often get the end of the text from a script, shortly after the page itself.
    Timer { id: settle; interval: 1500; onTriggered: root.take() }
    Timer { id: limit; interval: 20000; onTriggered: root.take() }

    Loader {
        id: loader
        anchors.fill: parent
        active: root.articleId > 0
        sourceComponent: WebEngineView {
            profile: front.webProfile
            url: root.address
            audioMuted: true
            settings.playbackRequiresUserGesture: true
            settings.javascriptCanOpenWindows: false
            onLoadingChanged: info => {
                if (info.status === WebEngineView.LoadSucceededStatus) settle.restart()
                else if (info.status === WebEngineView.LoadFailedStatus && info.errorCode !== -3) root.done("")
            }
            onRenderProcessTerminated: root.done("")
        }
    }
}
