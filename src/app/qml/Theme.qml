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
    // The rule (DESIGN.md): what is working has no colour of its own, only the ground and
    // the text. Colour is kept for what needs a hand: "warn" (unsteady) and "stop" (stopped).
    readonly property color bg: highContrast ? "#000000" : "#17191c"
    readonly property color panel: highContrast ? "#16181b" : "#202327"
    readonly property color line: highContrast ? "#8d949c" : "#33373d"
    readonly property color ink: highContrast ? "#ffffff" : "#eceae5"
    readonly property color mute: highContrast ? "#d6dae0" : "#a3a8ae"
    readonly property color picture: "#0c0d0f"
    readonly property color control: highContrast ? "#24282d" : "#2b2f34"
    // The groove of a level meter.
    readonly property color groove: highContrast ? "#3a3f46" : "#2b2f34"
    // Text on a picture that is not there yet, and the entry fields' ground.
    readonly property color dim: highContrast ? "#c3c8ce" : "#7d838a"
    readonly property color field: highContrast ? "#000000" : "#121416"
    // Text on a light (selected) tile.
    readonly property color onInkMute: highContrast ? "#16181b" : "#3a3d42"
    // The ring of a step that is not the current one (the settings index, the steps of a
    // connection, a stage of the check).
    readonly property color ring: highContrast ? "#8d949c" : "#5a5f66"
    readonly property real dimOpacity: highContrast ? 0.65 : 0.4

    // Unsteady: works for now but may need a hand (shown with ▲).
    readonly property color warn: highContrast ? "#ffc861" : "#e8a33d"
    // Stopped: something does not arrive or does not go out (shown with ■).
    readonly property color stop: highContrast ? "#ff9e9e" : "#ef5b5b"

    // A slot state's colour: only a stopped or unsteady slot has one. Its own muting, a
    // camera switched off and the like are what the people meant, so they stay uncoloured.
    function stateColor(state) {
        switch (state) {
        case "lost": return stop
        case "unstable": return warn
        default: return line
        }
    }
    // The colour of a slot state's words: the same rule, the usual text colour otherwise.
    function stateInk(state) {
        switch (state) {
        case "lost": return stop
        case "unstable": return warn
        default: return mute
        }
    }
    // The shape that comes before the words, so the state does not rest on colour alone.
    function stateMark(state) {
        switch (state) {
        case "lost": return "■ "
        case "unstable": return "▲ "
        default: return ""
        }
    }
}
