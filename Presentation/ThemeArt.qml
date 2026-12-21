import QtQuick

// The Tempest theme's background art (motif.svg) behind every page, moving like in the other
// Tempest apps. The art comes in parts (MotifArt.cpp): the still part, then one part per moving
// element. Each part is drawn sharp at the window's size by image://motif, and moved here with the
// animations of the motif library, the same timings and curves as TempestThemes' animations.css.
// The art covers the window like the web apps do (xMidYMid slice).
Item {
    id: art

    property bool running: true
    property var parts: TempestLook.motifParts
    property real time: 0   // ms the animations have run

    readonly property real scale: Math.max(width / 1280, height / 900)
    readonly property real offsetX: (width - 1280 * scale) / 2
    readonly property real offsetY: (height - 900 * scale) / 2
    // The size the parts are drawn at follows the window after a moment, not at every pixel of a resize.
    property real drawScale: 0

    opacity: TempestLook.motifOpacity * 0.6
    clip: true

    onScaleChanged: drawScale > 0 ? redraw.restart() : (drawScale = scale)
    Timer { id: redraw; interval: 250; onTriggered: art.drawScale = art.scale }

    FrameAnimation {
        running: art.running && art.visible && art.parts.length > 1
        onTriggered: art.time += frameTime * 1000
    }

    // ---- the motif library ----------------------------------------------------------------------
    function bezier(x1, y1, x2, y2) {
        const at = (a, b, u) => 3 * a * u * (1 - u) * (1 - u) + 3 * b * u * u * (1 - u) + u * u * u;
        return (t) => {
            let lo = 0, hi = 1, u = t;
            for (let i = 0; i < 24; ++i) {
                const x = at(x1, x2, u);
                if (Math.abs(x - t) < 1e-4) break;
                if (x < t) lo = u; else hi = u;
                u = (lo + hi) / 2;
            }
            return at(y1, y2, u);
        };
    }
    readonly property var linear: (t) => t
    readonly property var easeInOut: bezier(0.42, 0, 0.58, 1)
    readonly property var ease: bezier(0.25, 0.1, 0.25, 1)

    // Per class: duration and delay in ms, the curve of every keyframe step, keyframes per property
    // (ty: move down in art units, sx/sy: grow, rot: degrees, op: opacity) and where it turns.
    readonly property var kinds: ({
        "tm-spin": { duration: 30000, curve: linear, rot: [[0, 0], [1, 360]] },
        "tm-spin-ccw": { duration: 20000, curve: linear, rot: [[0, 360], [1, 0]] },
        "tm-shard": { duration: 4200, curve: easeInOut, ty: [[0, 0], [0.5, -16], [1, 0]],
                      sx: [[0, 0.95], [0.5, 1.08], [1, 0.95]], sy: [[0, 0.95], [0.5, 1.08], [1, 0.95]],
                      op: [[0, 0.45], [0.5, 0.9], [1, 0.45]] },
        "tm-wings": { duration: 3200, curve: easeInOut, sx: [[0, 1], [0.5, 1.04], [1, 1]], sy: [[0, 1], [0.5, 1.04], [1, 1]],
                      rot: [[0, 0], [0.5, 2], [1, 0]], op: [[0, 0.55], [0.5, 0.9], [1, 0.55]] },
        "tm-sun": { duration: 5000, curve: easeInOut, sx: [[0, 1], [0.5, 1.03], [1, 1]], sy: [[0, 1], [0.5, 1.03], [1, 1]],
                    op: [[0, 0.85], [0.5, 1], [1, 0.85]] },
        "tm-grid-line": { duration: 2400, curve: bezier(0.5, 0.02, 0.85, 0.3), ty: [[0, 0], [1, 345]],
                          op: [[0, 0.08], [0.25, 0.65], [0.85, 0.85], [1, 0]] },
        "tm-palm": { duration: 5500, curve: easeInOut, rot: [[0, -1.5], [0.5, 2], [1, -1.5]] },
        "tm-neon": { duration: 6000, curve: ease, op: [[0, 0.92], [0.19, 0.92], [0.2, 0.42], [0.21, 0.92], [0.23, 0.92],
                     [0.24, 0.42], [0.25, 0.92], [0.54, 0.92], [0.55, 0.42], [0.56, 0.92], [1, 0.92]] },
        "tm-scanline": { duration: 7000, curve: linear, ty: [[0, -20], [1, 900]] },
        "tm-car": { duration: 900, curve: easeInOut, ty: [[0, 0], [0.5, -2], [1, 0]] },
        "tm-trails": { duration: 250, curve: easeInOut, op: [[0, 0.72], [0.5, 1], [1, 0.72]], sy: [[0, 1], [0.5, 1.08], [1, 1]] },
        "tm-slime": { duration: 4400, curve: easeInOut, ty: [[0, 0], [0.45, -9], [0.75, 2], [1, 0]],
                      sx: [[0, 1], [0.45, 0.96], [0.75, 1.04], [1, 1]], sy: [[0, 1], [0.45, 1.05], [0.75, 0.95], [1, 1]] },
        "tm-slime-slow": { duration: 5200, delay: -1600, curve: easeInOut, ty: [[0, 0], [0.45, -9], [0.75, 2], [1, 0]],
                           sx: [[0, 1], [0.45, 0.96], [0.75, 1.04], [1, 1]], sy: [[0, 1], [0.45, 1.05], [0.75, 0.95], [1, 1]] }
    })

    function kindOf(classes) {
        for (const name of classes)
            if (kinds[name]) {
                const grid = classes.find((c) => /^tm-grid-d[1-7]$/.test(c));
                return { spec: kinds[name], delay: grid ? -300 * Number(grid.slice(-1)) : (kinds[name].delay ?? 0) };
            }
        return null;
    }
    function phaseOf(kind, now) {
        const p = ((now - kind.delay) / kind.spec.duration) % 1;
        return p < 0 ? p + 1 : p;
    }
    function valueOf(kind, track, p, fallback) {
        const frames = kind ? kind.spec[track] : undefined;
        if (!frames) return fallback;
        for (let i = 0; i + 1 < frames.length; ++i) {
            const [t0, v0] = frames[i], [t1, v1] = frames[i + 1];
            if (p <= t1) return v0 + (v1 - v0) * kind.spec.curve(t1 > t0 ? (p - t0) / (t1 - t0) : 1);
        }
        return frames[frames.length - 1][1];
    }

    // ---- the parts -------------------------------------------------------------------------------
    Repeater {
        model: art.parts
        delegate: Item {
            id: part
            required property var modelData
            required property int index
            readonly property var kind: art.kindOf(modelData.animations)
            readonly property real p: kind ? art.phaseOf(kind, art.time) : 0
            readonly property real originX: (modelData.originX - modelData.x) * art.scale
            readonly property real originY: (modelData.originY - modelData.y) * art.scale

            x: art.offsetX + modelData.x * art.scale
            y: art.offsetY + modelData.y * art.scale
            width: modelData.width * art.scale
            height: modelData.height * art.scale
            opacity: art.valueOf(kind, "op", p, 1)
            transform: [
                Rotation { origin.x: part.originX; origin.y: part.originY; angle: art.valueOf(part.kind, "rot", part.p, 0) },
                Scale {
                    origin.x: part.originX; origin.y: part.originY
                    xScale: art.valueOf(part.kind, "sx", part.p, 1); yScale: art.valueOf(part.kind, "sy", part.p, 1)
                },
                Translate { y: art.valueOf(part.kind, "ty", part.p, 0) * part.modelData.unit * art.scale }
            ]

            Image {
                anchors.fill: parent
                asynchronous: true
                cache: false
                smooth: true
                source: art.drawScale > 0 ? `image://motif/${TempestLook.motifKey}/${part.index}` : ""
                sourceSize: Qt.size(Math.ceil(part.modelData.width * art.drawScale * Screen.devicePixelRatio),
                                    Math.ceil(part.modelData.height * art.drawScale * Screen.devicePixelRatio))
            }
        }
    }
}
