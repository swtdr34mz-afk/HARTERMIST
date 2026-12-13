/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HARTERMIST) */
/* The look of HARTERMIST: a 90s car stereo. A matte black textured faceplate, the sections parted by fine grooves,
 * small white print with orange marks, a chrome-lettered name; a wide backlit LCD (14-segment letters, the unlit ones
 * faintly there, a voice analyser), black rubber keys with orange backlight, black knobs with a chrome rim and an
 * orange line. Legends in Barlow, the screen's small text in Anonymous Pro (both SIL OFL, fonts/). */
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <vector>

namespace hmui
{
/* the skin: false the car stereo (the panel's own look), true CLASSIC (HARTERMIST's first panel, LookClassic.h); set
 * before a panel builds, and the same for every open window */
inline bool classicSkin = false;

namespace col
{
const juce::Colour panel{0xff141416}, legend{0xffe8e8ea}, dim{0xff8a8a90}, plate{0xff1a1a1d}, red{0xffff7a1a},
    accent{0xffff7a1a}, oledBg{0xff03080a}, oled{0xff7dfce6}, oledDim{0xff0f2a2a}, lcdIcon{0xffff8a2a}, modArc{0xffff4fa3};
}

enum class Face { label, bold, heavy, mono };

/* the fonts and the tag: they live while an editor is open (a SharedResourcePointer in each) */
struct UiResources
{
    UiResources() = default;
    ~UiResources();
};
juce::Font font(Face f, float height);

class Look : public juce::LookAndFeel_V4
{
public:
    Look();
    juce::Typeface::Ptr getTypefaceForFont(const juce::Font &) override;
    juce::Font getPopupMenuFont() override { return font(Face::label, 15.0f); }
    void drawPopupMenuBackground(juce::Graphics &, int w, int h) override;
};

/* the panel's legends (Barlow, filled): h the capitals' height; centred on c, or c their left middle */
float legendWidth(const juce::String &text, float h, Face f = Face::bold, float tracking = 0.04f);
juce::Path legendPath(const juce::String &text, float h, Face f = Face::bold, float tracking = 0.04f);
void drawLegend(juce::Graphics &, const juce::String &text, juce::Point<float> c, float h, Face f = Face::bold, float tracking = 0.04f);
void drawLegendLeft(juce::Graphics &, const juce::String &text, juce::Point<float> c, float h, Face f = Face::bold,
                    float tracking = 0.04f);

/* the LCD's 14-segment letters: h high, from leftTop; ghost: the unlit segments; cells: pad to this many (-1: as many
 * as the text) */
float segWidth(const juce::String &text, float h);
void drawSeg(juce::Graphics &, const juce::String &text, juce::Point<float> leftTop, float h, juce::Colour on, juce::Colour ghost, int cells = -1);

void drawPanel(juce::Graphics &, juce::Rectangle<float> r, float sc);
void drawScrew(juce::Graphics &, juce::Point<float> c, float r, float angle = 0.0f);

/* a knob in r (square): pos 0..1; kinds: 0 small, 1 big, 2 the encoder (endless) */
void drawKnobBody(juce::Graphics &, juce::Rectangle<float> r, int kind);
void drawKnobPointer(juce::Graphics &, juce::Rectangle<float> r, float pos, int kind);
/* the matrix's amount around a knob (-1..1 from pos) */
void drawModArc(juce::Graphics &, juce::Rectangle<float> r, float pos, float amt);

/* a slider: its slot (x, top..bottom of the cap's travel), its cap */
void drawSlot(juce::Graphics &, float x, float top, float bottom);
void drawRungs(juce::Graphics &, float x0, float x1, float top, float bottom, int n);
void drawFaderCap(juce::Graphics &, juce::Point<float> c, float d);

/* a domed button: lit 0..1 (red) */
void drawButton(juce::Graphics &, juce::Point<float> c, float d, float lit, bool down);
void drawTag(juce::Graphics &, juce::Rectangle<float> r, bool left = false);
} // namespace hmui
