#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

struct ColorScheme
{
    // Canvas
    juce::Colour gridBackground;
    juce::Colour gridLines;

    // Module panels
    juce::Colour moduleBorder;
    juce::Colour moduleText;
    juce::Colour groupBoxBorder;
    juce::Colour moduleBg;  // if opaque: overrides descriptor background; if transparent: use XML color

    // Knobs
    juce::Colour knobBase;           // fill color for non-morph knobs
    juce::Colour knobBorder;         // outline when no morph
    juce::Colour knobGrip;           // position indicator line
    juce::Colour knobTickMark;       // limit tick marks at +-135 degrees
    juce::Colour morphColor[4];      // morph group colors [0]=red [1]=green [2]=blue [3]=yellow
    juce::Colour lockBody;           // padlock body
    juce::Colour lockShackle;        // padlock shackle arc

    // Connectors
    juce::Colour connHole;           // dark hole inside connector
    juce::Colour connOutline;        // connector ring outline

    // Text displays
    juce::Colour displayBg;
    juce::Colour displayBorder;
    juce::Colour displayText;

    // Buttons (cyclic / toggle)
    juce::Colour buttonText;
    juce::Colour buttonTextActive;
    juce::Colour buttonBorder;
    // Their fill, off and on (radio choices like HP/BP/LP). Transparent = worked out from the module
    // colour, as every theme has done; Nord Classic sets the original editor's (grey, pale blue).
    // Not in theme files: a file takes them from its base theme.
    juce::Colour buttonOff, buttonOn;
    // Group boxes (OSC, Noise Filter...) filled a shade darker than the module, or only their outline,
    // as in the original editor.
    bool groupBoxFill = true;

    // Reset buttons
    juce::Colour resetBg;
    juce::Colour resetBorder;
    juce::Colour resetText;

    // Reset dot (default indicator)
    juce::Colour resetDotOn;
    juce::Colour resetDotOff;

    // Cable / connector signal colors (same both themes)
    juce::Colour cableAudio;
    juce::Colour cableControl;
    juce::Colour cableLogic;
    juce::Colour cableMasterSlave;
    juce::Colour cableUser1;
    juce::Colour cableUser2;

    // LED/meter states
    juce::Colour ledOn;
    juce::Colour ledOff;
    juce::Colour ledAudioOn;
    juce::Colour ledYellow;
    juce::Colour meterLow;
    juce::Colour meterMid;
    juce::Colour meterHigh;
    juce::Colour meterTrack;
    juce::Colour meterBg;        // meter track background (dark fill behind bars)
    juce::Colour ledStep { 0xff3fe64a };   // hardware look: lit step and activity LEDs (green)

    // Custom displays (envelopes, LFO, filter curves)
    juce::Colour displayBgCustom;
    juce::Colour displayBorderCustom;
    juce::Colour displayGrid;
    juce::Colour displayCurveGreen;
    juce::Colour displayCurveBlue;
    juce::Colour displayCurveWarm;
    juce::Colour displayCurvePurple;
    juce::Colour displayCurveYellow;
    juce::Colour displayCurveRed;

    // Static waveform icon boxes
    juce::Colour iconBg;
    juce::Colour iconFg;

    // Snap highlight (parameter snap indicator)
    juce::Colour snapHighlight;

    // Rubber-band selection rect
    juce::Colour selectionRect;
    juce::Colour selectionFill;

    // Connector/knob linking lines
    juce::Colour connectorLine;

    // Increment buttons (▲▼ spinners)
    juce::Colour incrementBg;
    juce::Colour incrementBorder;
    juce::Colour incrementFg;

    // Sequencer colours. Transparent (the default) keeps the derived look: the grip in the
    // reset text colour, a lit EventSeq step from the module colour, notes in the display curves.
    juce::Colour sliderGrip;         // grip of the vertical sliders (NoteSeqA, CtrlSeq...)
    juce::Colour stepOn;             // a lit step toggle (EventSeq)
    juce::Colour seqNote;            // NoteSeqB note blocks
    juce::Colour seqNoteActive;      // NoteSeqB note under the playhead

    // Mute button active state
    juce::Colour muteActive;

    // Vocoder routing display
    juce::Colour vocoderRouting;

    // Filter bracket routing lines
    juce::Colour bracketRouting;

    // SlotBar synth icon
    juce::Colour slotIconActive;
    juce::Colour slotIconInactive;

    // Subtle grain texture over the canvas background (Nord Classic emulates the
    // original editor's stucco-like desktop). Drawn as a faint tiled overlay.
    bool canvasTexture = false;

    // Wireframe mode: when true, structural fills (module body, group boxes, knob
    // bodies, displays, icon boxes) are drawn as outlines only — set independently
    // of the theme palette (Editor Options toggle), not by the theme factories.
    bool wireframe = false;
    // Skeuomorphic rendering: knobs and jacks drawn as hardware (recessed wells,
    // domed caps, metal nuts) instead of flat discs. Like wireframe, a render
    // style rather than a palette, so the theme factories leave it alone.
    // Ignored while wireframe is on.
    bool skeuomorphic = false;

    // Knob look when skeuomorphic is on: 0 = domed cap in the theme's knob
    // colour, 1 = black knurled, 2 = aluminium knurled.
    int knobStyle = 2;   // set from EditorOptions by MainComponent

    // Flat knobs, as on the Animatek Rack modules (dark disc, value arc on the rim).
    // A render style like the two above; ignored with skeuomorphic or wireframe on.
    bool flatKnobs = false;
    juce::Colour knobArc { 0xff2c7fff };   // the value arc of a flat knob: the theme's secondary colour

    // Jacks in the theme's cable colours, not the G1's fixed signal colours (red, blue, yellow...).
    // Off in every theme but Mono, whose whole point is to have none of those.
    bool jacksFromTheme = false;

    // The scheme on the canvas now, for the parts outside it that show the same colours (the
    // header's morph dials and cable filter, the inspector's macros). MainComponent sets it
    // with the canvas.
    static ColorScheme& shown() { static ColorScheme s; return s; }
};

extern const ColorScheme kClassicTheme;
extern const ColorScheme kDarkTheme;

ColorScheme createClassicTheme();
ColorScheme createDarkTheme();

enum class ThemeId { Classic, Dark };
