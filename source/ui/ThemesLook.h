#pragma once

#include <juce_graphics/juce_graphics.h>
#include "AppTheme.h"

// The colours of the Themes window: a copy of the theme in use, taken when the window opens (and again
// when another theme is chosen, which reopens it). Not read live: while a theme is being edited on the
// Colours page the palette moves under the mouse, and a window that changes colour as you drag its
// swatches is not one you can read.
namespace ThemesLook
{
inline juce::Colour ground    { 0xff1b1f26 };
inline juce::Colour panel     { 0xff222730 };
inline juce::Colour field     { 0xff15181e };
inline juce::Colour border    { 0xff353c47 };
inline juce::Colour text      { 0xffe4e8ee };
inline juce::Colour secondary { 0xffaab2be };
inline juce::Colour muted     { 0xff7f8896 };
inline juce::Colour accent    { 0xffe2b765 };
inline juce::Colour button    { 0xff2d343f };

inline void follow(const AppThemePalette& p)
{
    ground = p.backgroundMain;  panel = p.backgroundPanel;  field = p.inputBackground;
    border = p.borderColor;     text = p.textPrimary;       secondary = p.textSecondary;
    muted = p.textMuted;        accent = p.accentActive;    button = p.buttonBackground;
}
}
