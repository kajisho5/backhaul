pragma Singleton
import QtQuick

// Colours, text sizes and press sizes of the operator screen. Output pictures do not use
// the text size or the high-contrast colours: what goes to a monitor is the programme.
// Main.qml copies the three display settings in from `app`.
QtObject {
    // The display settings (see AppState).
    property real textScale: 1.0
    property bool highContrast: false
    property bool touch: false

    // A font size in pixels at the chosen text size.
    function px(base) { return Math.max(1, Math.round(base * textScale)) }
    // The height of something to press: as it is, or at least 48 px with big buttons on.
    function press(base) { return touch ? Math.max(base, 48) : base }

    // Each colour: high contrast first, usual second. In high contrast every text colour
    // has at least 7:1 against the backgrounds (tools/check_contrast.py checks this).
    readonly property color bg: highContrast ? "#000000" : "#0a0b0c"
    readonly property color panel: highContrast ? "#0b0c0d" : "#141618"
    readonly property color line: highContrast ? "#8d949c" : "#2a2d31"
    readonly property color ink: highContrast ? "#ffffff" : "#f2f2f0"
    readonly property color mute: highContrast ? "#d6dae0" : "#9a9fa6"
    readonly property color picture: "#050506"
    readonly property color control: highContrast ? "#2b3036" : "#1e2125"
    // Text on a picture that is not there yet, and the entry fields' ground.
    readonly property color dim: highContrast ? "#c3c8ce" : "#6f757d"
    readonly property color field: highContrast ? "#000000" : "#0f1113"
    // Text on a light (selected) tile.
    readonly property color onInkMute: highContrast ? "#16181b" : "#3a3d42"
    readonly property real dimOpacity: highContrast ? 0.65 : 0.4

    readonly property color ok: highContrast ? "#5cff9d" : "#3ddc84"
    readonly property color camoff: highContrast ? "#b9d0f5" : "#8fb0e0"
    readonly property color muted: highContrast ? "#ffdc6b" : "#ffc83d"
    readonly property color unstable: highContrast ? "#ffb590" : "#ff8552"
    readonly property color lost: highContrast ? "#ffa3ad" : "#ff4d5e"
    // The tally: this slot's picture is on an output. Deeper than "lost" so the two are not mixed up.
    readonly property color tally: "#d8222f"

    function stateColor(state) {
        switch (state) {
        case "ok": return ok
        case "camoff": return camoff
        case "mute": return muted
        case "unstable": return unstable
        case "lost": return lost
        default: return line
        }
    }
}
