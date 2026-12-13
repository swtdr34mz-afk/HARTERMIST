/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HARTERMIST) */
/* The CLASSIC skin (HARTERMIST's first panel, as it was up to 1.4.3): its letters, screws, inverted labels, rungs and
 * colours, and its renderers (RenderClassic.cpp). The panel picks them when the skin is CLASSIC. */
#pragma once
#include "Look.h"

namespace hmui::cl
{
namespace col
{
const juce::Colour panel{0xff141416}, legend{0xffe9e9e6}, dim{0xff8c8c88}, plate{0xffd9d9d6}, red{0xffff2f45},
    oledBg{0xff02040a}, oled{0xffd6ecff}, oledDim{0xff3b5268}, modArc{0xff39c6ff};
}
/* the squared stroke letters. h: the capitals' height; stroke 0: h / 7 */
juce::Path technoPath(const juce::String &text, float h, float spacing = 0.32f);
float technoWidth(const juce::String &text, float h, float spacing = 0.32f);
void drawTechno(juce::Graphics &, const juce::String &text, juce::Point<float> centre, float h, float stroke = 0.0f,
                float spacing = 0.32f);
void drawTechnoLeft(juce::Graphics &, const juce::String &text, juce::Point<float> leftCentre, float h, float stroke = 0.0f,
                    float spacing = 0.32f);
void drawScrew(juce::Graphics &, juce::Point<float> c, float r, float angle = 0.0f);
/* a label turned inside out: a white plate, the letters cut out of it */
void drawInvLabel(juce::Graphics &, juce::Rectangle<float> r, const juce::String &text, float h);
void drawRungs(juce::Graphics &, float x0, float x1, float top, float bottom, int n);

/* the renderers as they were (RenderClassic.cpp): the brushed black face, aluminium caps, round slider caps, white
 * domed buttons that light red */
juce::Image renderPanelFace(float w, float h, float sc, const std::vector<juce::Point<float>> &hot);
juce::Image renderKnob(float d, int kind, uint32_t seed, float sc);
juce::Image renderFaderCap(float d, uint32_t seed, float sc);
juce::Image renderButton(float d, uint32_t seed, float sc, bool lit);
} // namespace hmui::cl
