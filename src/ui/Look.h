/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HARTERMIST) */
/* The look of HARTERMIST: its own. A tobacco-brown panel in a fine powder coat, the sections set in it as darker inset
 * plates, cream legends in Barlow Condensed with amber marks; knobs with a dark knurled skirt under a champagne cap,
 * long slots with a printed scale beside them and square-shouldered slider caps, ivory buttons that light amber, an
 * amber screen. The screen's small text in Anonymous Pro (both fonts SIL OFL, fonts/). */
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <vector>

namespace hmui
{
namespace col
{
const juce::Colour panel{0xff2a2117}, legend{0xffeae0c6}, dim{0xff9a9480}, plate{0xff1e1811}, red{0xffe8963a},
    accent{0xffe8963a}, oledBg{0xff070502}, oled{0xffffb54a}, oledDim{0xff5e3f14}, modArc{0xff6fd0c8};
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

/* the panel's legends (Barlow Condensed, filled): h the capitals' height; centred on c, or c their left middle */
float legendWidth(const juce::String &text, float h, Face f = Face::bold, float tracking = 0.04f);
juce::Path legendPath(const juce::String &text, float h, Face f = Face::bold, float tracking = 0.04f);
void drawLegend(juce::Graphics &, const juce::String &text, juce::Point<float> c, float h, Face f = Face::bold, float tracking = 0.04f);
void drawLegendLeft(juce::Graphics &, const juce::String &text, juce::Point<float> c, float h, Face f = Face::bold,
                    float tracking = 0.04f);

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
void drawTag(juce::Graphics &, juce::Rectangle<float> r);
} // namespace hmui
