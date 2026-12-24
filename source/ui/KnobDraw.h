#pragma once

#include "ColorScheme.h"
#include "SkeuoDraw.h"

// A module's knob, in the look the scheme asks for: classic, flat, hardware or wireframe.
// The canvas draws all of its knobs here, and so can a host with knobs of its own to match.
struct KnobDraw
{
    float value = 0.5f;        // 0 at the left stop, 1 at the right
    float origin = 0.0f;       // where the arc of a flat knob starts
    int   morphGroup = -1;     // 0..3: the knob takes the group's colour
    float morphRange = 0.0f;   // -1..1: how far the morph takes it, from its value
    juce::Colour wireInk;      // of a wireframe knob
    float zoom = 1.0f;         // knurling is only drawn when it can be seen

    void draw(juce::Graphics& g, float centerX, float centerY, float radius, const ColorScheme& scheme) const
    {
        const bool hasMorph = morphGroup >= 0 && morphGroup < 4;
        const juce::Colour baseColor = hasMorph ? scheme.morphColor[morphGroup] : scheme.knobBase;
        const float pi  = juce::MathConstants<float>::pi;
        const float rSz = radius * 2.0f;
        const float rcx = centerX - radius;
        const float rcy = centerY - radius;

        // Knob angle: 270° range from 7 o'clock (-135°) to 5 o'clock (+135°)
        const float kRangedeg = 270.0f;
        const float kStartDeg = -135.0f;
        const float knobAngle = (kStartDeg + value * kRangedeg) * pi / 180.0f;

        // Background circle — morph group color if assigned, grey otherwise.
        // Wireframe: no fill — the ring (drawn below in baseColor) carries the
        // morph-group color so assignments stay readable.
        const bool skeuoOn = scheme.skeuomorphic && !scheme.wireframe;
        const bool flatKnob = scheme.flatKnobs && !skeuoOn && !scheme.wireframe;
        if (flatKnob)
        {
            skeuo::drawFlatKnob(g, centerX, centerY, radius, value, origin, hasMorph, baseColor,
                                skeuo::flatKnobColours(scheme.knobBase, scheme.knobBorder, scheme.knobGrip,
                                                       scheme.moduleText, scheme.gridBackground, scheme.knobArc));
        }
        else if (skeuoOn)
        {
            // The cap keeps the theme's knob colour; the morph group colours
            // the collar round it, so assignments stay as readable as before.
            skeuo::drawKnobBody(g, centerX, centerY, radius, scheme.knobStyle, radius * zoom,
                                scheme.knobBase, hasMorph, baseColor);
        }
        else if (!scheme.wireframe)
        {
            g.setColour(baseColor);
            g.fillEllipse(rcx, rcy, rSz, rSz);
        }

        // Morph wedge: starts at the knob's current position, sweeps by morphRange
        const float sweepRad = morphRange * kRangedeg * pi / 180.0f;
        if (hasMorph && std::abs(sweepRad) > 0.005f)
        {
            const float fromAngle = (sweepRad >= 0.0f) ? knobAngle : knobAngle + sweepRad;
            const float toAngle   = (sweepRad >= 0.0f) ? knobAngle + sweepRad : knobAngle;

            // Knurled knobs have a smaller top, so the sweep stays on it.
            const float r = radius * (flatKnob ? 0.78f : (skeuoOn && scheme.knobStyle > 0) ? 0.66f : 0.82f);
            juce::Path wedge;
            wedge.addPieSegment(centerX - r, centerY - r, r * 2.0f, r * 2.0f, fromAngle, toAngle, 0.0f);
            // Over a shaded cap the flat version's dark wedge would hide the
            // dome, so the skeuomorphic one is a translucent morph colour.
            g.setColour(skeuoOn ? baseColor.withAlpha(0.65f) : baseColor.darker(0.55f));
            g.fillPath(wedge);
        }

        // Outline — in wireframe a morph knob keeps its group hue, but a plain
        // knob uses the dark module ink (knobBase would vanish on a light-grey
        // canvas like Nord Classic); non-wireframe keeps the normal knob border.
        if (!skeuoOn && !flatKnob)
        {
            g.setColour(scheme.wireframe ? (hasMorph ? baseColor : wireInk)
                                         : (hasMorph ? baseColor.darker(0.4f) : scheme.knobBorder));
            g.drawEllipse(rcx, rcy, rSz, rSz, 1.0f);
        }

        drawLimitMarks(g, centerX, centerY, radius, scheme);

        // Grip line — drawn on top of everything so it's always visible
        const float innerR = radius * 0.3f;
        const float outerR = radius * 0.85f;
        if (flatKnob)
            return;   // drawFlatKnob already drew its pointer
        if (skeuoOn && scheme.knobStyle > 0)
        {
            skeuo::drawKnurledPointer(g, centerX, centerY, radius, knobAngle, scheme.knobStyle,
                                      scheme.knobBase, scheme.knobGrip);
        }
        else if (skeuoOn)
        {
            // Pointer on a shaded cap: ink chosen against the cap, over a soft
            // shadow so it still reads on the bright side of the dome.
            g.setColour(juce::Colours::black.withAlpha(0.25f));
            line(g, centerX, centerY, knobAngle, innerR, outerR, 2.0f, 0.6f, 0.8f);
            g.setColour(contrastingInk(scheme.knobBase));
            line(g, centerX, centerY, knobAngle, innerR, outerR, 1.8f);
        }
        else
        {
            // knobGrip is a dark fill detail that disappears on an unfilled
            // wireframe knob, so use the bright module text colour there.
            g.setColour(scheme.wireframe ? wireInk : hasMorph ? contrastingInk(baseColor) : scheme.knobGrip);
            line(g, centerX, centerY, knobAngle, innerR, outerR, 1.5f);
        }
    }

    // Travel-limit tick marks at -135° (7 o'clock) and +135° (5 o'clock)
    // Drawn OUTSIDE the knob circle, on the module background
    static void drawLimitMarks(juce::Graphics& g, float centerX, float centerY, float radius, const ColorScheme& scheme)
    {
        const float pi = juce::MathConstants<float>::pi;
        g.setColour(scheme.knobTickMark);
        for (const float a : { -135.0f * pi / 180.0f, 135.0f * pi / 180.0f })
            line(g, centerX, centerY, a, radius * 1.08f, radius * 1.45f, 1.5f);
    }

    static juce::Colour contrastingInk(juce::Colour background)
    {
        return background.getPerceivedBrightness() > 0.5f ? juce::Colours::black : juce::Colours::white;
    }

private:
    static void line(juce::Graphics& g, float cx, float cy, float angle, float from, float to, float width,
                     float dx = 0.0f, float dy = 0.0f)
    {
        const float s = std::sin(angle), c = std::cos(angle);
        g.drawLine(cx + s * from + dx, cy - c * from + dy, cx + s * to + dx, cy - c * to + dy, width);
    }
};
