/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HARTERMIST) */
/* The CLASSIC skin's print: HARTERMIST's first panel (up to 1.4.3) - its squared stroke letters, the labels turned
 * inside out, the black screws, the rungs between the sliders, its colours. */
#include "LookClassic.h"
#include <map>

namespace hmui::cl
{
static const std::map<juce::juce_wchar, const char *> &glyphs()
{
    static const std::map<juce::juce_wchar, const char *> g = {
        {'A', "4:M0,6 L0,0 L4,0 L4,6 M0,3.3 L4,3.3"},
        {'B', "4:M0,6 L0,0 L3.4,0 L3.4,2.9 M0,2.9 L4,2.9 L4,6 L0,6"},
        {'C', "4:M4,0 L0,0 L0,6 L4,6"},
        {'D', "4:M0,0 L3,0 L4,1.1 L4,4.9 L3,6 L0,6 Z"},
        {'E', "4:M4,0 L0,0 L0,6 L4,6 M0,3 L3.2,3"},
        {'F', "4:M4,0 L0,0 L0,6 M0,3 L3.2,3"},
        {'G', "4:M4,0 L0,0 L0,6 L4,6 L4,3.2 L2.2,3.2"},
        {'H', "4:M0,0 L0,6 M4,0 L4,6 M0,3 L4,3"},
        {'I', "0:M0,0 L0,6"},
        {'J', "4:M4,0 L4,6 L0,6 L0,4.2"},
        {'K', "4:M0,0 L0,6 M4,0 L1.2,3 L4,6 M0,3 L1.2,3"},
        {'L', "4:M0,0 L0,6 L4,6"},
        {'M', "5:M0,6 L0,0 L5,0 L5,6 M2.5,0 L2.5,4.4"},
        {'N', "4:M0,6 L0,0 L4,6 L4,0"},
        {'O', "4:M0,0 L4,0 L4,6 L0,6 Z"},
        {'P', "4:M0,6 L0,0 L4,0 L4,3.2 L0,3.2"},
        {'Q', "4:M0,0 L4,0 L4,6 L0,6 Z M2.6,4.4 L4,6"},
        {'R', "4:M0,6 L0,0 L4,0 L4,3.2 L0,3.2 M2.2,3.2 L4,6"},
        {'S', "4:M4,0 L0,0 L0,3 L4,3 L4,6 L0,6"},
        {'T', "4:M0,0 L4,0 M2,0 L2,6"},
        {'U', "4:M0,0 L0,6 L4,6 L4,0"},
        {'V', "4:M0,0 L2,6 L4,0"},
        {'W', "5:M0,0 L0,6 L5,6 L5,0 M2.5,6 L2.5,1.6"},
        {'X', "4:M0,0 L4,6 M4,0 L0,6"},
        {'Y', "4:M0,0 L2,3 L4,0 M2,3 L2,6"},
        {'Z', "4:M0,0 L4,0 L0,6 L4,6"},
        {'0', "4:M0,0 L4,0 L4,6 L0,6 Z"},
        {'1', "2.4:M0,1.2 L1.6,0 L1.6,6"},
        {'2', "4:M0,0 L4,0 L4,3 L0,3 L0,6 L4,6"},
        {'3', "4:M0,0 L4,0 L4,6 L0,6 M1,3 L4,3"},
        {'4', "4:M0,0 L0,3.6 L4,3.6 M3,1.6 L3,6"},
        {'5', "4:M4,0 L0,0 L0,3 L4,3 L4,6 L0,6"},
        {'6', "4:M4,0 L0,0 L0,6 L4,6 L4,3 L0,3"},
        {'7', "4:M0,0 L4,0 L4,6"},
        {'8', "4:M0,0 L4,0 L4,6 L0,6 Z M0,3 L4,3"},
        {'9', "4:M4,3 L0,3 L0,0 L4,0 L4,6 L0,6"},
        {'/', "3:M0,6 L3,0"},
        {'.', "0:D0,6"},
        {'-', "3:M0,3 L3,3"},
        {'+', "4:M0,3 L4,3 M2,1 L2,5"},
        {'<', "3:M3,0.5 L0,3 L3,5.5"},
        {'>', "3:M0,0.5 L3,3 L0,5.5"},
        {' ', "2.4:"},
    };
    return g;
}

static void addGlyph(juce::Path &p, const char *def, float x0, float s, float &adv)
{
    const char *c = std::strchr(def, ':');
    adv = (float)std::atof(def);
    if (c == nullptr)
        return;
    c++;
    juce::Path q;
    bool open = false;
    while (*c) {
        char op = *c;
        if (op == ' ') {
            c++;
            continue;
        }
        if (op == 'Z') {
            q.closeSubPath();
            open = false;
            c++;
            continue;
        }
        float x = (float)std::atof(c + 1);
        const char *comma = std::strchr(c, ',');
        float y = (float)std::atof(comma + 1);
        const char *nx = comma + 1;
        while (*nx && *nx != ' ')
            nx++;
        c = nx;
        juce::Point<float> pt(x0 + x * s, y * s);
        if (op == 'M' || op == 'D') {
            q.startNewSubPath(pt);
            if (op == 'D')
                q.lineTo(pt.translated(0.01f, 0.0f));
            open = true;
        } else if (op == 'L' && open)
            q.lineTo(pt);
    }
    p.addPath(q.createPathWithRoundedCorners(s * 0.85f));
}

juce::Path technoPath(const juce::String &text, float h, float spacing)
{
    juce::Path p;
    const float s = h / 6.0f;
    float x = 0.0f;
    auto &G = glyphs();
    for (auto ch : text.toUpperCase()) {
        auto it = G.find(ch);
        if (it == G.end())
            it = G.find(' ');
        float adv = 0.0f;
        addGlyph(p, it->second, x, s, adv);
        x += (adv + 1.0f + spacing * 4.0f) * s;
    }
    return p;
}

float technoWidth(const juce::String &text, float h, float spacing)
{
    const float s = h / 6.0f;
    float x = 0.0f;
    auto &G = glyphs();
    for (auto ch : text.toUpperCase()) {
        auto it = G.find(ch);
        if (it == G.end())
            it = G.find(' ');
        x += ((float)std::atof(it->second) + 1.0f + spacing * 4.0f) * s;
    }
    return juce::jmax(0.0f, x - (1.0f + spacing * 4.0f) * s);
}

static void strokeTechno(juce::Graphics &g, juce::Path p, float h, float stroke)
{
    g.strokePath(p, juce::PathStrokeType(stroke > 0.0f ? stroke : h / 6.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
void drawTechno(juce::Graphics &g, const juce::String &text, juce::Point<float> c, float h, float stroke, float spacing)
{
    auto p = technoPath(text, h, spacing);
    p.applyTransform(juce::AffineTransform::translation(c.x - technoWidth(text, h, spacing) * 0.5f, c.y - h * 0.5f));
    strokeTechno(g, p, h, stroke);
}
void drawTechnoLeft(juce::Graphics &g, const juce::String &text, juce::Point<float> c, float h, float stroke, float spacing)
{
    auto p = technoPath(text, h, spacing);
    p.applyTransform(juce::AffineTransform::translation(c.x, c.y - h * 0.5f));
    strokeTechno(g, p, h, stroke);
}

/* ------------------------------------------------------------------------- the panel --- */

void drawScrew(juce::Graphics &g, juce::Point<float> c, float r, float angle)
{
    using namespace juce;
    g.setColour(Colours::black.withAlpha(0.6f));
    g.fillEllipse(Rectangle<float>(2.4f * r, 2.4f * r).withCentre(c.translated(0.5f, 0.9f)));
    /* a black pan head: domed, its light from the upper left */
    g.setGradientFill(ColourGradient(Colour(0xff4a4a4e), c.x - r * 0.5f, c.y - r * 0.6f, Colour(0xff060607), c.x + r * 0.7f, c.y + r * 0.8f, true));
    g.fillEllipse(Rectangle<float>(2 * r, 2 * r).withCentre(c));
    g.setColour(Colours::white.withAlpha(0.25f));
    g.fillEllipse(Rectangle<float>(r * 0.7f, r * 0.45f).withCentre(c.translated(-r * 0.35f, -r * 0.45f)));
    for (float a : {angle, angle + 1.5708f}) {
        auto p0 = c.getPointOnCircumference(r * 0.62f, a), p1 = c.getPointOnCircumference(r * 0.62f, a + MathConstants<float>::pi);
        g.setColour(Colours::white.withAlpha(0.18f));
        g.drawLine(Line<float>(p0, p1).withShortenedStart(0.0f), r * 0.3f);
        g.setColour(Colour(0xff020202));
        g.drawLine(Line<float>(p0.translated(-0.3f, -0.3f), p1.translated(-0.3f, -0.3f)), r * 0.26f);
    }
    g.setColour(Colours::black);
    g.drawEllipse(Rectangle<float>(2 * r, 2 * r).withCentre(c), 0.7f);
}

void drawInvLabel(juce::Graphics &g, juce::Rectangle<float> r, const juce::String &text, float h)
{
    g.setColour(col::plate);
    g.fillRoundedRectangle(r, 2.5f);
    g.setColour(juce::Colour(0xff141416));
    drawTechno(g, text, r.getCentre(), h);
}


void drawRungs(juce::Graphics &g, float x0, float x1, float top, float bottom, int n)
{
    g.setColour(col::legend.withAlpha(0.88f));
    for (int i = 0; i < n; i++) {
        float y = top + (bottom - top) * (float)i / (float)(n - 1);
        g.fillRect(juce::Rectangle<float>(x0, y - 1.1f, x1 - x0, 2.2f));
    }
}
} // namespace hmui::cl
