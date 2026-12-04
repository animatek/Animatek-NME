#include "ThemeRegistry.h"
#include "ThemeFile.h"

#include <vector>

namespace
{
// Canonical colors of a third-party palette, mapped onto the editor.
// bg0 = darkest (canvas), bg2 = module/panel body, bg4 = borders/active.
struct PaletteSpec
{
    juce::Colour bg0, bg1, bg2, bg3, bg4;
    juce::Colour fg0, fg1, fg2;            // primary, secondary, muted text
    juce::Colour red, green, yellow, blue, orange, purple;
};

AppThemePalette makeApp(const PaletteSpec& p)
{
    return {
        p.bg1,                  // backgroundMain
        p.bg1,                  // backgroundPanel
        p.bg0,                  // backgroundSecondary
        p.bg3,                  // backgroundElevated
        p.bg0,                  // inputBackground
        p.bg3,                  // buttonBackground
        p.bg4,                  // buttonHover
        p.bg4.brighter(0.25f),  // buttonActive
        p.bg4,                  // borderColor
        p.bg2,                  // gridLine
        p.bg3,                  // gridLineStrong
        p.fg0,                  // textPrimary
        p.fg1,                  // textSecondary
        p.fg2,                  // textMuted
        p.yellow,               // accentActive
        p.orange,               // accentWarning
        p.green,                // accentSuccess
        p.blue,                 // accentInfo
    };
}

ColorScheme makeCanvas(const PaletteSpec& p)
{
    // Baseline carries the structural choices (LED colors, alphas, icon styles);
    // it must run after AppTheme::setPalette so palette-derived fields match.
    ColorScheme s = createDarkTheme();

    s.gridBackground   = p.bg0;
    s.gridLines        = p.bg1;
    s.moduleBg         = p.bg2;   // opaque = override the G1 XML module colors
    s.moduleText       = p.fg0.withAlpha(0.87f);
    s.groupBoxBorder   = p.bg4;

    s.knobArc          = p.blue;
    s.knobBase         = p.fg1;
    s.knobBorder       = p.bg4;
    s.knobGrip         = p.bg1;
    s.knobTickMark     = p.bg4;
    s.morphColor[0]    = p.red;
    s.morphColor[1]    = p.green;
    s.morphColor[2]    = p.blue;
    s.morphColor[3]    = p.yellow;

    s.connOutline      = p.bg0;
    s.connectorLine    = p.bg0;

    s.displayBg        = p.bg0;
    s.displayBorder    = p.bg4;
    s.displayText      = p.orange;

    s.buttonText       = p.fg1;
    s.buttonTextActive = p.fg0;
    s.buttonBorder     = p.bg4;
    s.resetBg          = p.bg1;
    s.resetBorder      = p.bg3;
    s.resetText        = p.fg1;

    s.cableAudio       = p.red;
    s.cableControl     = p.blue;
    s.cableLogic       = p.yellow;
    s.cableMasterSlave = p.fg2;
    s.cableUser1       = p.green;
    s.cableUser2       = p.purple;

    s.meterTrack       = p.bg3;
    s.meterBg          = p.bg0;

    s.displayCurveGreen  = p.green;
    s.displayCurveBlue   = p.blue;
    s.displayCurveWarm   = p.orange;
    s.displayCurvePurple = p.purple;
    s.displayCurveYellow = p.yellow;
    s.displayCurveRed    = p.red;

    s.iconFg           = p.fg0;
    s.snapHighlight    = p.yellow;
    s.selectionRect    = p.yellow;
    s.incrementBg      = p.bg1;
    s.incrementBorder  = p.bg4;
    s.incrementFg      = p.fg1;
    s.muteActive       = p.red;
    s.vocoderRouting   = p.green;
    s.bracketRouting   = p.fg2;
    s.slotIconActive   = p.red;
    s.slotIconInactive = p.bg4;

    return s;
}

const PaletteSpec kTokyoNight = {
    juce::Colour(0xff16161e), juce::Colour(0xff1a1b26), juce::Colour(0xff24283b),
    juce::Colour(0xff292e42), juce::Colour(0xff414868),
    juce::Colour(0xffc0caf5), juce::Colour(0xffa9b1d6), juce::Colour(0xff565f89),
    juce::Colour(0xfff7768e), juce::Colour(0xff9ece6a), juce::Colour(0xffe0af68),
    juce::Colour(0xff7aa2f7), juce::Colour(0xffff9e64), juce::Colour(0xffbb9af7),
};

const PaletteSpec kGruvboxDark = {
    juce::Colour(0xff1d2021), juce::Colour(0xff282828), juce::Colour(0xff3c3836),
    juce::Colour(0xff504945), juce::Colour(0xff665c54),
    juce::Colour(0xffebdbb2), juce::Colour(0xffbdae93), juce::Colour(0xff928374),
    juce::Colour(0xfffb4934), juce::Colour(0xffb8bb26), juce::Colour(0xfffabd2f),
    juce::Colour(0xff83a598), juce::Colour(0xfffe8019), juce::Colour(0xffd3869b),
};

const PaletteSpec kDracula = {
    juce::Colour(0xff191a21), juce::Colour(0xff21222c), juce::Colour(0xff282a36),
    juce::Colour(0xff343746), juce::Colour(0xff44475a),
    juce::Colour(0xfff8f8f2), juce::Colour(0xffbfc3d1), juce::Colour(0xff6272a4),
    juce::Colour(0xffff5555), juce::Colour(0xff50fa7b), juce::Colour(0xfff1fa8c),
    juce::Colour(0xff8be9fd), juce::Colour(0xffffb86c), juce::Colour(0xffbd93f9),
};

const PaletteSpec kNord = {
    juce::Colour(0xff242933), juce::Colour(0xff2e3440), juce::Colour(0xff3b4252),
    juce::Colour(0xff434c5e), juce::Colour(0xff4c566a),
    juce::Colour(0xffeceff4), juce::Colour(0xffd8dee9), juce::Colour(0xff7b88a1),
    juce::Colour(0xffbf616a), juce::Colour(0xffa3be8c), juce::Colour(0xffebcb8b),
    juce::Colour(0xff81a1c1), juce::Colour(0xffd08770), juce::Colour(0xffb48ead),
};

// --- Bitwig community themes (Berikai/awesome-bitwig-themes) -----------------
// Palettes distilled from each theme's Bitwig Theme Editor file: the window
// background seeds a synthetic 5-step ramp (preserving the tint), and the
// "Panel Red/Green/Yellow/Blue/Orange/Purple" slots map onto our accents.

const PaletteSpec kGhosty = {
    juce::Colour(0xff121212), juce::Colour(0xff202020), juce::Colour(0xff323232),
    juce::Colour(0xff444444), juce::Colour(0xff636363),
    juce::Colour(0xffffffff), juce::Colour(0xffc1c1c1), juce::Colour(0xff8b8b8b),
    juce::Colour(0xfff590b2), juce::Colour(0xffc4f0a2), juce::Colour(0xffffe7b4),
    juce::Colour(0xff92deff), juce::Colour(0xfffec0ed), juce::Colour(0xffd4c0fe),
};

const PaletteSpec kMagneticRevival = {
    juce::Colour(0xff131313), juce::Colour(0xff222222), juce::Colour(0xff343434),
    juce::Colour(0xff454545), juce::Colour(0xff646464),
    juce::Colour(0xffe0e0e0), juce::Colour(0xffababab), juce::Colour(0xff7d7d7d),
    juce::Colour(0xffc0392b), juce::Colour(0xff27ae60), juce::Colour(0xfff1c40f),
    juce::Colour(0xff809bce), juce::Colour(0xffff6361), juce::Colour(0xffbc5090),
};

// MothWig: teal-night base; "Light Text" is a pale moth-yellow by design.
const PaletteSpec kMothWig = {
    juce::Colour(0xff07171e), juce::Colour(0xff0d2937), juce::Colour(0xff203a47),
    juce::Colour(0xff344b57), juce::Colour(0xff566973),
    juce::Colour(0xfffff68f), juce::Colour(0xffbbbd76), juce::Colour(0xff818b61),
    juce::Colour(0xffdc322f), juce::Colour(0xff859900), juce::Colour(0xfffff68f),
    juce::Colour(0xff268bd2), juce::Colour(0xffcb4b16), juce::Colour(0xff6c71c4),
};

// Macchiato: the Catppuccin Macchiato variant (warmer/lighter than the original Mocha).
const PaletteSpec kMacchiato = {
    juce::Colour(0xff141520), juce::Colour(0xff24273a), juce::Colour(0xff36384a),
    juce::Colour(0xff474a5a), juce::Colour(0xff666875),
    juce::Colour(0xffcad3f5), juce::Colour(0xff9ca3c1), juce::Colour(0xff747a94),
    juce::Colour(0xffed8796), juce::Colour(0xffa6da95), juce::Colour(0xffeed49f),
    juce::Colour(0xff8aadf4), juce::Colour(0xfff5a97f), juce::Colour(0xffc6a0f6),
};

const PaletteSpec kCubitwig = {
    juce::Colour(0xff202223), juce::Colour(0xff3a3d3f), juce::Colour(0xff4a4d4e),
    juce::Colour(0xff5a5c5e), juce::Colour(0xff757779),
    juce::Colour(0xffdddddd), juce::Colour(0xffafb0b1), juce::Colour(0xff888a8b),
    juce::Colour(0xffff1c40), juce::Colour(0xff4abc00), juce::Colour(0xffffde42),
    juce::Colour(0xff5ca8ee), juce::Colour(0xffff7f17), juce::Colour(0xffc36eff),
};

// "Nord Classic": the light warm-grey look of the original Clavia Nord Modular
// editor. It is a LIGHT theme (like kFrost above) — flat, no 3D bevels — with
// black text on grey module bodies, dark knobs, and the classic signal cable
// colours (from docs/RESEARCH.md). makeCanvas gives the grey base; makeNordClassic
// then overrides the LCD-blue value displays and the master-slave cable grey that
// the generic mapping doesn't capture.
const PaletteSpec kNordClassic = {
    // bg0 = canvas: cool/lavender mid-grey sampled from the original editor's
    // textured background (avg ~#80808b), deliberately darker than the modules.
    juce::Colour(0xff80808b), juce::Colour(0xffaeaeae), juce::Colour(0xffbfbfbf),
    juce::Colour(0xff8a8a8a), juce::Colour(0xff5a5a5a),
    // Text: dark across the board — on a LIGHT theme even "muted" must stay
    // readable, so fg1/fg2 are dark greys, not the mid-greys a dark theme uses.
    juce::Colour(0xff151515), juce::Colour(0xff2a2a2a), juce::Colour(0xff4c4c4c),
    juce::Colour(0xffcb4f4f), juce::Colour(0xff3f9b3f), juce::Colour(0xffe5de45),
    juce::Colour(0xff5a5fb3), juce::Colour(0xffcf7a3a), juce::Colour(0xff9a5fb3),
};

// "Animatek": the theme of the Animatek Bitwig mods (Bitwig-Mods/themes/animatek,
// animatek/animatek-bitwig), itself drawn from the website and the Animatek
// modules for VCV Rack: slate greys from #0D0F13 to the #33384A of the Rack
// panels, #E2E8F0 text, brand blue #2C7FFF as the accent, amber #FD9A00 for
// what moves (morphs, warnings), green #24B979, red #E5484D, yellow #FFC93C and
// purple #8B6CFF. It was "Animatek Rack" until 0.29: kRenamedThemes carries
// the old name over.
const PaletteSpec kAnimatek = {
    juce::Colour(0xff0d0f13), juce::Colour(0xff1a1d25), juce::Colour(0xff33384a),
    juce::Colour(0xff3d4357), juce::Colour(0xff4a5168),
    // Muted text is #8A95A8, not Bitwig's subtle #5A6375: small labels have to stay readable.
    juce::Colour(0xffe2e8f0), juce::Colour(0xff9aa2b5), juce::Colour(0xff8a95a8),
    juce::Colour(0xffe5484d), juce::Colour(0xff24b979), juce::Colour(0xffffc93c),
    juce::Colour(0xff2c7fff), juce::Colour(0xfffd9a00), juce::Colour(0xff8b6cff),
};

AppThemePalette makeAnimatekApp()
{
    AppThemePalette a = makeApp(kAnimatek);
    a.backgroundElevated = juce::Colour(0xff1f232c);   // Grey 3: headers, popups
    a.buttonBackground   = juce::Colour(0xff262b36);   // Grey 4: fields and buttons
    a.buttonHover        = juce::Colour(0xff3d4357);
    a.buttonActive       = juce::Colour(0xff1c63d9);   // pressed: the web's darker blue
    a.accentActive       = juce::Colour(0xff2c7fff);   // the brand blue is the accent, as in Bitwig
    a.accentInfo         = juce::Colour(0xff5c9dff);
    return a;
}

ColorScheme makeAnimatek()
{
    ColorScheme s = makeCanvas(kAnimatek);
    s.gridLines     = juce::Colour(0xff14161c);   // Grey 1: just there on the canvas
    s.knobArc       = juce::Colour(0xff2c7fff);   // "Knob Value Color"
    s.knobBase      = juce::Colour(0xff7e879c);   // "Knob Body Lighter"
    s.knobBorder    = juce::Colour(0xff2e3340);
    s.knobGrip      = juce::Colour(0xff1a1d25);
    s.displayText   = juce::Colour(0xff22d3ee);   // "Accent (hitech)": the transport display cyan
    s.morphColor[0] = juce::Colour(0xfffd9a00);   // amber is modulation in the Bitwig theme
    s.morphColor[1] = juce::Colour(0xff24b979);
    s.morphColor[2] = juce::Colour(0xff2c7fff);
    s.morphColor[3] = juce::Colour(0xffe36ba8);
    s.cableMasterSlave = juce::Colour(0xff8a95a8);
    s.snapHighlight = juce::Colour(0xff5c9dff);   // "Drop Indicator"
    s.selectionRect = juce::Colour(0xff5c9dff);
    return s;
}

// "Mono": black, white and greys, with one blue for what is chosen or on. Drawn after the plugin
// look being made with Antonio Blanca (near-black ground, hairlines, warm light-grey fills), with
// the Animatek blue where that one has green. Modules carry no colour of their own.
const PaletteSpec kMono = {
    juce::Colour(0xff0d0d0d), juce::Colour(0xff141414), juce::Colour(0xff1d1d1d),
    juce::Colour(0xff292929), juce::Colour(0xff343434),
    juce::Colour(0xffe6e6e6), juce::Colour(0xffb3b3b3), juce::Colour(0xff8a8a8a),
    // red, green, yellow, blue, orange, purple: greys and the one blue
    juce::Colour(0xffcfcbc8), juce::Colour(0xff9a9a9a), juce::Colour(0xff6a6a6a),
    juce::Colour(0xff2c7fff), juce::Colour(0xffcfcbc8), juce::Colour(0xff5c9dff),
};

AppThemePalette makeMonoApp()
{
    AppThemePalette a = makeApp(kMono);
    a.backgroundElevated = juce::Colour(0xff1d1d1d);
    a.buttonBackground   = juce::Colour(0xff202020);
    a.buttonHover        = juce::Colour(0xff292929);
    a.buttonActive       = juce::Colour(0xff1c63d9);
    a.borderColor        = juce::Colour(0xff343434);
    a.accentActive       = juce::Colour(0xff2c7fff);
    a.accentInfo         = juce::Colour(0xff5c9dff);
    a.accentSuccess      = juce::Colour(0xff5c9dff);   // connected, load: the blue, not green
    a.accentWarning      = juce::Colour(0xffcfcbc8);   // load getting high: the light grey, then red
    return a;
}

ColorScheme makeMono()
{
    ColorScheme s = makeCanvas(kMono);
    s.gridBackground = juce::Colour(0xff0d0d0d);
    s.gridLines      = juce::Colour(0xff151515);
    s.moduleBg       = juce::Colour(0xff1a1a1a);   // opaque: no per-module colours
    s.moduleBorder   = juce::Colour(0xff333333);   // a faint grey edge: on the near-black the modules ran together
    s.moduleText     = juce::Colour(0xffe6e6e6);
    s.groupBoxBorder = juce::Colour(0xff343434);
    s.groupBoxFill   = false;
    s.jacksFromTheme = true;

    s.knobArc      = juce::Colour(0xffcfcbc8);     // the light grey of the sliders over there
    s.knobBase     = juce::Colour(0xff6a6a6a);
    s.knobBorder   = juce::Colour(0xff343434);
    s.knobGrip     = juce::Colour(0xffe6e6e6);
    s.knobTickMark = juce::Colour(0xff4a4a4a);
    s.morphColor[0] = juce::Colour(0xff2c7fff);
    s.morphColor[1] = juce::Colour(0xffe6e6e6);
    s.morphColor[2] = juce::Colour(0xff8a8a8a);
    s.morphColor[3] = juce::Colour(0xff7fb0ff);

    s.displayBg     = juce::Colour(0xff0d0d0d);
    s.displayBorder = juce::Colour(0xff343434);
    s.displayText   = juce::Colour(0xffe6e6e6);
    s.displayBgCustom     = juce::Colour(0xff0d0d0d);
    s.displayBorderCustom = juce::Colour(0xff343434);
    s.displayGrid         = juce::Colour(0xff1f1f1f);
    s.displayCurveGreen = s.displayCurveWarm = s.displayCurvePurple = s.displayCurveYellow
                        = s.displayCurveRed = juce::Colour(0xffcfcbc8);
    s.displayCurveBlue  = juce::Colour(0xff2c7fff);

    s.buttonText       = juce::Colour(0xff8a8a8a);
    s.buttonTextActive = juce::Colour(0xff141414);
    s.buttonOff        = juce::Colour(0xff202020);
    s.buttonOn         = juce::Colour(0xffcfcbc8);
    s.stepOn           = juce::Colour(0xffcfcbc8);

    // Cables keep telling their signals apart, in greys and the blue: audio white, control blue,
    // logic mid grey
    s.cableAudio       = juce::Colour(0xffd8d8d8);
    s.cableControl     = juce::Colour(0xff2c7fff);
    s.cableLogic       = juce::Colour(0xff8a8a8a);
    s.cableMasterSlave = juce::Colour(0xff5b5b5b);
    s.cableUser1       = juce::Colour(0xffb3b3b3);
    s.cableUser2       = juce::Colour(0xff7fb0ff);

    s.ledOn = s.ledAudioOn = juce::Colour(0xff2c7fff);
    s.ledYellow = juce::Colour(0xffcfcbc8);
    s.ledOff    = juce::Colour(0xff2a2a2a);
    s.ledStep   = juce::Colour(0xff2c7fff);
    s.meterLow  = juce::Colour(0xffcfcbc8);
    s.meterMid  = juce::Colour(0xffe6e6e6);
    s.meterHigh = juce::Colour(0xff2c7fff);

    s.muteActive     = juce::Colour(0xff2c7fff);
    s.vocoderRouting = juce::Colour(0xff8a8a8a);
    s.slotIconActive = juce::Colour(0xff2c7fff);
    s.snapHighlight  = juce::Colour(0xff5c9dff);
    s.selectionRect  = juce::Colour(0xff5c9dff);
    s.iconFg         = juce::Colour(0xffcfcbc8);
    return s;
}

ColorScheme makeNordClassic()
{
    ColorScheme s = makeCanvas(kNordClassic);

    // The original has no grid on its desktop, only the stucco: the lines are the canvas colour.
    s.gridLines = juce::Colour(0xff80808b);

    // Knobs: medium-dark grey dial like the original — NOT tied to the (now very
    // dark) text colour, which turned the knobs near-black. Light grip for contrast.
    s.knobArc    = juce::Colour(0xff4a3fb0);   // indigo, as the LCD readouts
    s.knobBase   = juce::Colour(0xff999999);   // the original's knob disc
    s.knobBorder = juce::Colour(0xff4a4a4a);
    s.knobGrip   = juce::Colour(0xff202020);
    s.knobTickMark = juce::Colour(0xff4a4a4a);

    // Blue LCD-style value readouts (e.g. "327.0Hz"): deep indigo #392f7d
    // sampled from the original editor.
    s.displayBg     = juce::Colour(0xff392f7d);
    s.displayBorder = juce::Colour(0xff211a52);
    s.displayText   = juce::Colour(0xffe8ecff);

    // Envelope/LFO/filter/clip graphs: the original's teal screen with a pale green curve (the
    // clip and overdrive ones are bright green).
    s.displayBgCustom     = juce::Colour(0xff008080);
    s.displayBorderCustom = juce::Colour(0xff404040);
    s.displayGrid         = juce::Colour(0xff1a9a9a);
    s.displayCurveGreen   = juce::Colour(0xff00ff00);
    s.displayCurveBlue    = juce::Colour(0xffc0dcc0);
    s.displayCurveWarm    = juce::Colour(0xffc0dcc0);
    s.displayCurvePurple  = juce::Colour(0xffc0dcc0);
    s.displayCurveYellow  = juce::Colour(0xffffff80);

    // Module buttons as in the original: off a darker grey, on a pale blue with blue words
    // (HP/BP/LP, Sym...); group boxes only their outline.
    s.buttonOff        = juce::Colour(0xffa5a5a5);
    s.buttonOn         = juce::Colour(0xffc6ccde);
    s.stepOn           = juce::Colour(0xffc6ccde);
    s.buttonTextActive = juce::Colour(0xff2862b2);
    s.buttonText       = juce::Colour(0xff151515);
    s.groupBoxFill     = false;
    s.ledStep          = juce::Colour(0xff4a7fd0);   // lamps blue too: green fights the grey

    // Waveform icon boxes: dark glyph on light ground.
    s.iconBg = juce::Colour(0xffc4c4c4);
    s.iconFg = juce::Colour(0xff222222);

    // Master-slave cable is a neutral grey in the original (RESEARCH.md).
    s.cableMasterSlave = juce::Colour(0xffa8a8a8);

    // Faint stucco grain over the canvas, like the original editor's desktop.
    s.canvasTexture = true;

    return s;
}

// App chrome for Nord Classic: the light Win-grey (#bfbfbf) sampled from the
// original editor's toolbar/panels — same as the module bodies, so the chrome
// reads as a distinct light band against the darker lavender canvas between them.
AppThemePalette makeNordClassicApp()
{
    AppThemePalette a = makeApp(kNordClassic);
    const auto chromeGrey = juce::Colour(0xffbfbfbf);
    a.backgroundMain       = chromeGrey;
    a.backgroundPanel      = chromeGrey;
    a.backgroundSecondary  = chromeGrey;
    // Accents that stay legible on the light chrome. The canvas keeps the bright
    // cable colours; as UI accents (status text, mutator highlights, ticks) the
    // bright yellow/green wash out on light grey, so use deeper shades here.
    // Blue, the original editor's own (its pressed buttons): amber and green read muddy on the grey
    // (Javier, 2026-12-04). Success (connected, load meters, slot LEDs) is a lighter blue of the same.
    a.accentActive  = juce::Colour(0xff2862b2);
    a.accentInfo    = juce::Colour(0xff3f6fb5);
    a.accentSuccess = juce::Colour(0xff4a7fd0);
    a.accentWarning = juce::Colour(0xffc8621c);
    return a;
}

// Theme menu items use IDs 200+ in MainComponent's View menu (see getMenuForIndex
// / menuItemSelected), so the registry can grow freely.
std::vector<EditorTheme>& builtinList()
{
    static std::vector<EditorTheme> list = {
        { "Nomad",            AppTheme::palette(AppThemeId::SoftDarkGrey), createClassicTheme, {}, false },
        { "Dark",             AppTheme::palette(AppThemeId::SoftDarkGrey), createDarkTheme, {}, false },
        { "Deep Dark",        AppTheme::palette(AppThemeId::DeepDarkGrey), createDarkTheme, {}, false },
        { "Tokyo Night",      makeApp(kTokyoNight),      []{ return makeCanvas(kTokyoNight); }, {}, false },
        { "Gruvbox Dark",     makeApp(kGruvboxDark),     []{ return makeCanvas(kGruvboxDark); }, {}, false },
        { "Dracula",          makeApp(kDracula),         []{ return makeCanvas(kDracula); }, {}, false },
        { "Nord",             makeApp(kNord),            []{ return makeCanvas(kNord); }, {}, false },
        { "Ghosty",           makeApp(kGhosty),          []{ return makeCanvas(kGhosty); }, {}, false },
        { "Magnetic Revival", makeApp(kMagneticRevival), []{ return makeCanvas(kMagneticRevival); }, {}, false },
        { "MothWig",          makeApp(kMothWig),         []{ return makeCanvas(kMothWig); }, {}, false },
        { "Macchiato",        makeApp(kMacchiato),       []{ return makeCanvas(kMacchiato); }, {}, false },
        { "Cubitwig",         makeApp(kCubitwig),        []{ return makeCanvas(kCubitwig); }, {}, false },
        // The original editor had plain knobs, no value arc: it turns Flat knobs off when chosen.
        { "Nord Classic",     makeNordClassicApp(),      makeNordClassic, ThemeRender { {}, {}, false, {} }, false },
        // Drawn for flat knobs, as on the Rack modules, so it turns them on when chosen.
        { "Animatek",         makeAnimatekApp(),         makeAnimatek,
          ThemeRender { {}, {}, true, {} }, false },
        // Flat knobs too: no shading, as the rest of it.
        { "Mono",             makeMonoApp(),             makeMono,
          ThemeRender { {}, {}, true, {} }, false },
    };
    return list;
}

// Built-in themes that changed name: what a setting or a theme file may still say.
struct RenamedTheme { const char* from; const char* to; };
constexpr RenamedTheme kRenamedThemes[] = {
    { "Animatek Rack", "Animatek" },   // 0.29: it follows the Bitwig theme now
};

// Built-ins first, then the user's: a name that is already taken gets " (user)".
std::vector<EditorTheme>& allThemes()
{
    static std::vector<EditorTheme> all = [] {
        auto v = builtinList();
        const auto base = v[1];   // "Dark"
        ThemeRegistry::mergeUserThemes(v, ThemeFile::loadFolder(ThemeFile::userFolder(), base));
        return v;
    }();
    return all;
}

const std::vector<EditorTheme>& themes() { return allThemes(); }
}

int ThemeRegistry::builtinCount()
{
    return static_cast<int>(builtinList().size());
}

void ThemeRegistry::reloadUserThemes()
{
    auto& all = allThemes();
    all.resize(static_cast<size_t>(builtinCount()));
    for (size_t i = 0; i < all.size(); ++i)   // put back built-ins an official file replaced
        all[i] = builtinList()[i];
    const auto base = all[1];
    mergeUserThemes(all, ThemeFile::loadFolder(ThemeFile::userFolder(), base));
}

void ThemeRegistry::mergeUserThemes(std::vector<EditorTheme>& all, std::vector<EditorTheme> user)
{
    const auto builtins = static_cast<size_t>(builtinCount());
    for (auto& t : user)
    {
        // An official file under a built-in's old name is the old theme: the built-in
        // replaces it, so it must not come back as a user theme with the old colours.
        if (t.official && ThemeRegistry::currentName(t.name) != t.name)
            continue;
        bool placed = false;
        if (t.official)
            for (size_t i = 0; i < builtins && i < all.size(); ++i)
                if (all[i].name == t.name) { all[i] = std::move(t); placed = true; break; }
        if (placed)
            continue;
        for (const auto& other : all)
            if (other.name.equalsIgnoreCase(t.name)) { t.name += " (user)"; break; }
        all.push_back(std::move(t));
    }
}

juce::String ThemeRegistry::currentName(const juce::String& name)
{
    for (const auto& r : kRenamedThemes)
        if (name == r.from)
            return r.to;
    return name;
}

int ThemeRegistry::indexOfName(const juce::String& requested)
{
    const auto& list = themes();
    for (size_t i = 0; i < list.size(); ++i)
        if (list[i].name == requested)
            return static_cast<int>(i);
    const auto name = currentName(requested);
    for (size_t i = 0; i < list.size(); ++i)
        if (list[i].name == name)
            return static_cast<int>(i);
    return -1;
}

const EditorTheme* ThemeRegistry::findBuiltin(const juce::String& requested)
{
    const auto name = currentName(requested);
    for (const auto& t : builtinList())
        if (t.name == name)
            return &t;
    return nullptr;
}

int ThemeRegistry::count()
{
    return static_cast<int>(themes().size());
}

const EditorTheme& ThemeRegistry::get(int index)
{
    const auto& list = themes();
    if (index < 0 || index >= static_cast<int>(list.size()))
        index = 1;
    return list[static_cast<size_t>(index)];
}

juce::StringArray ThemeRegistry::names()
{
    juce::StringArray out;
    for (const auto& t : themes())
        out.add(t.name);
    return out;
}

RenderStyle ThemeRegistry::switchRender(const RenderStyle& current, std::optional<RenderStyle>& saved,
                                        const ThemeRender& next)
{
    if (next.any())
    {
        if (!saved)
            saved = current;
        // Over the user's own style, so one theme's keys never carry into the next.
        return next.over(*saved);
    }
    if (saved)
    {
        const auto mine = *saved;
        saved.reset();
        return mine;
    }
    return current;
}
