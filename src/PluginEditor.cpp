/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HARTERMIST) */
#include "PluginEditor.h"
#include "SwtdGesture.h"
#include "SwtdPresets.h"
#include "PanelDialog.h"
#include "PatchFolderIO.h"
#include "WindowSize.h"
#include "ui/Render.h"
#include "ui/LookClassic.h"
#include "../common/SwtdPicture.h"

using namespace hmui;
using namespace hm;
using Panel = HartermistPanel;

namespace
{
constexpr int P_MASTER = -2;                     /* (the MASTER knob: the global volume, not the program's) */
/* the sliders' travel: the cap's centre at the top and at the bottom */
constexpr float FT = 497.0f, FB = 711.0f;
inline float capD() { return hmui::classicSkin ? 36.0f : 40.0f; }   /* (the slider cap: round in CLASSIC) */
/* HARTERMIST's own order, left to right: the control block (screen, transport, the five sliders), LFO, VCO, VCF, then
 * OUTPUT over ENV. (The parts are placed by their x within their section: nx() moves a section to its place.) */
inline bool classic() { return hmui::classicSkin; }
inline float nx(float x) { return classic() ? x : x >= 1370.0f ? x - 1359.0f : x + 395.0f; }
/* the sections' plates, set into the panel */
struct Plate {
    float x0, y0, x1, y1;
    const char *title;
};
const Plate PLATES[] = {{18, 60, 403, 770, nullptr}, {413, 60, 730, 770, "LFO 1"}, {740, 60, 1122, 770, "VCO"},
                        {1132, 60, 1440, 770, "VCF"}, {1450, 60, 1745, 395, "OUTPUT"}, {1450, 405, 1745, 770, "ENV"}};
/* the sliders' slots, where they now stand */
const float SLOTS_OLD[] = {67, 133, 205, 280, 385, 458, 530, 603, 677, 783, 857, 930, 1002, 1103, 1180, 1255, 1328, 1435, 1508, 1580, 1655, 1727};
constexpr float TITLE_H = 17.0f;

juce::RangedAudioParameter *paramOf(HartermistProcessor &proc, int p)
{
    if (p == P_MASTER)
        return proc.apvts.getParameter("volume");
    return p >= 0 ? proc.param(p) : nullptr;
}

/* a right click: the plugin's own MIDI Learn / Forget MIDI, then the host's items (automation, its MIDI learn ...) in
 * one menu at the mouse (SwtdMidiLearn.h; the host's own native menu landed off to the side in FL Studio). It never
 * changes the value. */
void hostMenu(juce::Component &c, const juce::MouseEvent &e, juce::RangedAudioParameter *p)
{
    if (juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() == nullptr)
        return;                                  /* (no screen at all: the headless picture tool) */
    swtd::MidiLearn::showMenu(c, e, p);
}

/* ------------------------------------------------------------------- what a control does when moved --- */
/* (the value, or with the matrix being set, that source's amount on it) */
struct Mover {
    Panel &panel;
    std::function<int()> which;
    float startV = 0.0f;
    int startAmt = 0;
    bool modding = false;

    bool canMod(int p) const { return panel.modSrc >= 0 && p >= 0 && PARAMS[p].mod; }
    void begin()
    {
        int p = which();
        modding = canMod(p);
        if (modding) {
            startAmt = panel.proc.modAmount(panel.modSrc, p);
            panel.modDst = p;
            panel.touch(p);
            return;
        }
        if (auto *q = paramOf(panel.proc, p)) {
            startV = q->getValue();
            swtd::gestureBegin(q);
            panel.touch(p);
        }
    }
    /* d: how far moved, in the control's whole travel (1 = all of it) */
    void move(float d)
    {
        int p = which();
        if (modding) {
            panel.proc.setModAmount(panel.modSrc, p, juce::jlimit(-100, 100, startAmt + (int)std::lround(d * 200.0f)));
            panel.modDst = p;
            panel.touch(p);
            return;
        }
        if (auto *q = paramOf(panel.proc, p)) {
            q->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, startV + d));
            panel.touch(p);
        }
    }
    void end()
    {
        if (modding)
            return;
        if (auto *q = paramOf(panel.proc, which()))
            swtd::gestureEnd(q);
    }
    void reset()
    {
        int p = which();
        if (canMod(p)) {
            panel.proc.setModAmount(panel.modSrc, p, 0);
            panel.touch(p);
            return;
        }
        if (auto *q = paramOf(panel.proc, p)) {
            swtd::gestureBegin(q);
            q->setValueNotifyingHost(q->getDefaultValue());
            swtd::gestureEnd(q);
            panel.touch(p);
        }
    }
    void step(int d)
    {
        int p = which();
        if (canMod(p)) {
            panel.proc.setModAmount(panel.modSrc, p, juce::jlimit(-100, 100, panel.proc.modAmount(panel.modSrc, p) + d));
            panel.modDst = p;
            panel.touch(p);
            return;
        }
        auto *q = paramOf(panel.proc, p);
        if (q == nullptr)
            return;
        swtd::gestureBegin(q);
        if (auto *ip = dynamic_cast<juce::AudioParameterInt *>(q)) {
            int range = ip->getRange().getLength(), st = range > 200 ? range / 100 : 1;
            q->setValueNotifyingHost(q->convertTo0to1((float)juce::jlimit(ip->getRange().getStart(), ip->getRange().getEnd(), ip->get() + d * st)));
        } else
            q->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, q->getValue() + 0.01f * (float)d));
        swtd::gestureEnd(q);
        panel.touch(p);
    }
    float pos() const
    {
        auto *q = paramOf(panel.proc, which());
        return q ? q->getValue() : 0.0f;
    }
    float amt() const
    {
        int p = which();
        return canMod(p) ? (float)panel.proc.modAmount(panel.modSrc, p) / 100.0f : 0.0f;
    }
};

/* ------------------------------------------------------------------------------- a knob --- */
class Knob : public juce::Component, public Panel::Live
{
public:
    Knob(Panel &p, std::function<int()> which, int kind, float d, uint32_t seed)
        : mv{p, std::move(which)}, kind(kind), d(d), seed(seed), angleOff(jitter(seed, 3) * 0.035f),
          paint_(0.82f + 0.14f * (0.5f + 0.5f * jitter(seed, 4)))
    {
    }
    bool hitTest(int x, int y) override
    {
        auto c = getLocalBounds().toFloat().getCentre();
        return c.getDistanceFrom({(float)x, (float)y}) <= d * 0.5f + 3.0f;
    }
    void paint(juce::Graphics &g) override
    {
        float sc = g.getInternalContext().getPhysicalPixelScaleFactor();
        auto full = getLocalBounds().toFloat();
        if (body.isNull() || std::fabs(sc - bodyScale) > 0.01f) {
            bodyScale = sc;
            body = classic() ? cl::renderKnob(d, kind, seed, sc) : renderKnob(d, kind, seed, sc);
        }
        g.drawImage(body, full, juce::RectanglePlacement::stretchToFit);
        auto r = juce::Rectangle<float>(d, d).withCentre(full.getCentre());
        pointer(g, r, kind == 2 ? turns : shown);
        if (shownAmt != 0.0f)
            drawModArc(g, r, shown, shownAmt);
    }
    void poll() override
    {
        if (kind == 2)
            return;
        float p = mv.pos(), a = mv.amt();
        if (p != shown || a != shownAmt) {
            shown = p;
            shownAmt = a;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        rightClick = e.mods.isPopupMenu();
        if (rightClick) {
            if (kind != 2)
                hostMenu(*this, e, paramOf(mv.panel.proc, mv.which()));
            return;
        }
        startY = e.position.y;
        acc = 0.0f;
        if (kind == 2)
            return;
        mv.begin();
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (rightClick || e.mods.isPopupMenu())
            return;
        float dy = startY - e.position.y;
        if (kind == 2) {                         /* the encoder: a detent every 14 px */
            while (dy - acc >= 14.0f) {
                acc += 14.0f;
                turn(1);
            }
            while (dy - acc <= -14.0f) {
                acc -= 14.0f;
                turn(-1);
            }
            return;
        }
        mv.move(dy / (e.mods.isShiftDown() ? 900.0f : 230.0f));
    }
    void mouseUp(const juce::MouseEvent &e) override
    {
        if (rightClick) {
            rightClick = false;
            return;
        }
        if (kind == 2) {
            if (e.getDistanceFromDragStart() < 4 && onPress)
                onPress(e);
            return;
        }
        mv.end();
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        int d = swtd::wheelSteps(this, w);
        if (d == 0)
            return;
        if (kind == 2)
            turn(d);
        else
            mv.step(d);
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (kind != 2 && !e.mods.isPopupMenu())
            mv.reset();
    }
    std::function<void(int)> onTurn;
    std::function<void(const juce::MouseEvent &)> onPress;

private:
    void turn(int d)
    {
        turns += (float)d / 24.0f;
        turns -= std::floor(turns);
        repaint();
        if (onTurn)
            onTurn(d);
    }
    /* the white line painted on the skirt (each a little its own: its print, its angle on the shaft); the
     * encoder: a small dimple in its cap, turning */
    void pointer(juce::Graphics &g, juce::Rectangle<float> r, float pos)
    {
        using namespace juce;
        const Point<float> c = r.getCentre();
        const float R = d * 0.5f;
        if (kind == 2) {
            float a = pos * MathConstants<float>::twoPi;
            auto p = c.getPointOnCircumference(R * 0.56f, a);
            g.setColour(Colours::black.withAlpha(0.45f));
            g.fillEllipse(Rectangle<float>(R * 0.11f, R * 0.11f).withCentre(p));
            g.setColour(Colours::white.withAlpha(0.35f));
            g.drawEllipse(Rectangle<float>(R * 0.11f, R * 0.11f).withCentre(p.translated(0.4f, 0.5f)), 0.5f);
            return;
        }
        float a = -2.42f + pos * 4.84f + angleOff;
        if (classic()) {                         /* (CLASSIC: the white line on the skirt) */
            auto p0 = c.getPointOnCircumference(R * 0.71f, a), p1 = c.getPointOnCircumference(R * 0.965f, a);
            g.setColour(Colours::black.withAlpha(0.5f));
            g.drawLine(juce::Line<float>(p0, p1).withShortenedStart(-0.3f), jmax(1.8f, d * 0.058f));
            g.setColour(Colour::fromFloatRGBA(0.95f, 0.95f, 0.93f, paint_));
            g.drawLine(juce::Line<float>(p0, p1), jmax(1.4f, d * 0.045f));
            return;
        }
        /* an orange line on the black cap, lit from inside (its glow round it) */
        auto p0 = c.getPointOnCircumference(R * 0.26f, a), p1 = c.getPointOnCircumference(R * 0.56f, a);
        float lw = jmax(1.5f, d * 0.05f);
        g.setColour(Colour::fromFloatRGBA(1.0f, 0.45f, 0.08f, 0.25f * paint_));
        g.drawLine(juce::Line<float>(p0, p1), lw * 2.6f);
        g.setColour(Colour::fromFloatRGBA(1.0f, 0.55f + 0.1f * paint_, 0.15f, 1.0f));
        g.drawLine(juce::Line<float>(p0, p1), lw);
    }
    Mover mv;
    int kind;
    bool rightClick = false;
    float d;
    uint32_t seed;
    float angleOff, paint_;
    float shown = -1.0f, shownAmt = 0.0f, startY = 0.0f, acc = 0.0f, turns = 0.6f, bodyScale = 0.0f;
    juce::Image body;
public:
    /* the tooltip's parameter (SwtdHelp.h): as the host's right-click menu has it */
    swtd::Found tip() { swtd::Found f; f.param = paramOf(mv.panel.proc, mv.which()); return f; }
};

/* ------------------------------------------------------------------------------ a slider --- */
class Fader : public juce::Component, public Panel::Live
{
public:
    Fader(Panel &p, std::function<int()> which, uint32_t seed) : mv{p, std::move(which)}, seed(seed), jx(jitter(seed, 5) * 0.6f) {}
    bool hitTest(int x, int y) override
    {
        return std::fabs((float)x - (float)getWidth() * 0.5f) <= 22.0f && (float)y >= FT - 30.0f - top0 && (float)y <= FB + 30.0f - top0;
    }
    void paint(juce::Graphics &g) override
    {
        float cx = (float)getWidth() * 0.5f + jx;
        float y = capY(shown);
        if (shownAmt != 0.0f) {                  /* the matrix's amount: a blue bar beside the slot */
            float y1 = capY(juce::jlimit(0.0f, 1.0f, shown + shownAmt));
            auto bar = juce::Rectangle<float>(cx + 9.0f, juce::jmin(y, y1), 4.0f, std::fabs(y1 - y));
            g.setColour(col::modArc.withAlpha(0.35f));
            g.fillRect(bar.expanded(2.0f, 0.0f));
            g.setColour(col::modArc);
            g.fillRect(bar);
        }
        float sc = g.getInternalContext().getPhysicalPixelScaleFactor();
        if (cap.isNull() || std::fabs(sc - capScale) > 0.01f) {
            capScale = sc;
            cap = classic() ? cl::renderFaderCap(capD(), seed, sc) : renderFaderCap(capD(), seed, sc);
        }
        float full = (float)cap.getWidth() / sc;
        g.drawImage(cap, juce::Rectangle<float>(full, full).withCentre({cx, y}), juce::RectanglePlacement::stretchToFit);
    }
    void poll() override
    {
        float p = mv.pos(), a = mv.amt();
        if (p != shown || a != shownAmt) {
            shown = p;
            shownAmt = a;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        rightClick = e.mods.isPopupMenu();
        if (rightClick) {
            hostMenu(*this, e, paramOf(mv.panel.proc, mv.which()));
            return;
        }
        startY = e.position.y;
        mv.begin();
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (rightClick || e.mods.isPopupMenu())
            return;                              /* (a right drag moves nothing) */
        mv.move((startY - e.position.y) / ((FB - FT) * (e.mods.isShiftDown() ? 4.0f : 1.0f)));
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (rightClick) {
            rightClick = false;
            return;
        }
        mv.end();
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu())
            mv.reset();
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        int d = swtd::wheelSteps(this, w);
        if (d)
            mv.step(d);
    }

private:
    float capY(float v) const { return (FB - (FB - FT) * v) - (float)getY() * 0.0f - top0; }
    Mover mv;
    bool rightClick = false;
    uint32_t seed;
    float jx;
    juce::Image cap;
    float capScale = 0.0f;
    float shown = -1.0f, shownAmt = 0.0f, startY = 0.0f;

public:
    float top0 = 0.0f;                           /* (the component's top in panel units) */
public:
    /* the tooltip's parameter (SwtdHelp.h): as the host's right-click menu has it */
    swtd::Found tip() { swtd::Found f; f.param = paramOf(mv.panel.proc, mv.which()); return f; }
};

/* ------------------------------------------------------------------------------ a button --- */
class Btn : public juce::Component, public Panel::Live
{
public:
    Btn(std::function<void()> press, std::function<float()> lit, uint32_t seed = 1) : onPress(std::move(press)), isLit(std::move(lit)), seed(seed) {}
    bool hitTest(int x, int y) override
    {
        auto c = getLocalBounds().toFloat().getCentre();
        if (classic())                           /* (CLASSIC: a round dome) */
            return c.getDistanceFrom({(float)x, (float)y}) <= 19.0f;
        return std::fabs((float)x - c.x) <= KW * 0.5f + 3.0f && std::fabs((float)y - c.y) <= KH * 0.5f + 3.0f;
    }
    static constexpr float KW = 48.0f, KH = 26.0f;
    std::function<void()> onLong;
    juce::RangedAudioParameter *param = nullptr;   /* (its parameter: a right click opens the host's menu for it) */
    void setPress(std::function<void()> f) { onPress = std::move(f); }
    void paint(juce::Graphics &g) override
    {
        auto c = getLocalBounds().toFloat().getCentre().translated(0.0f, down ? 0.7f : 0.0f);
        float sc = g.getInternalContext().getPhysicalPixelScaleFactor();
        if (off.isNull() || std::fabs(sc - imgScale) > 0.01f) {
            imgScale = sc;
            off = classic() ? cl::renderButton(30.0f, seed, sc, false) : renderKey(KW, KH, seed, sc, false);
            on = classic() ? cl::renderButton(30.0f, seed, sc, true) : renderKey(KW, KH, seed, sc, true);
        }
        auto place = [&](const juce::Image &im) {
            return juce::Rectangle<float>((float)im.getWidth() / sc, (float)im.getHeight() / sc).withCentre(c);
        };
        if (shown < 0.999f)
            g.drawImage(off, place(off), juce::RectanglePlacement::stretchToFit);
        if (shown > 0.001f) {
            g.setOpacity(shown);
            g.drawImage(on, place(on), juce::RectanglePlacement::stretchToFit);
            g.setOpacity(1.0f);
        }
    }
    void poll() override
    {
        float l = isLit ? juce::jlimit(0.0f, 1.0f, isLit()) : 0.0f;
        l = std::round(l * 12.0f) / 12.0f;
        if (l != shown) {
            shown = l;
            repaint();
        }
        if (down && onLong && !longDone && Panel::now() - downAt > 700.0) {
            longDone = true;
            onLong();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) {
            hostMenu(*this, e, param);
            return;                              /* (a right click never presses it) */
        }
        down = true;
        downAt = Panel::now();
        longDone = false;
        repaint();
        if (!onLong && onPress)
            onPress();
    }
    void mouseUp(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu() && !down)
            return;
        if (down && onLong && !longDone && onPress)
            onPress();
        down = false;
        repaint();
    }

private:
    std::function<void()> onPress;
    std::function<float()> isLit;
    uint32_t seed;
    juce::Image off, on;
    float imgScale = 0.0f;
    float shown = -1.0f;
    bool down = false, longDone = false;
    double downAt = 0.0;
public:
    /* the tooltip's parameter (SwtdHelp.h): as the host's right-click menu has it */
    swtd::Found tip() { swtd::Found f; f.param = param; return f; }
};

/* ------------------------------------------------------------------------------ the screen --- */
/* SKIN, top right: switches the look between the car stereo and CLASSIC (the first panel). Drawn in the look it is in:
 * a small rubber key with an orange slit, or a label turned inside out */
class SkinKey : public juce::Component
{
public:
    std::function<void()> onClick;
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat().reduced(1.0f);
        if (classic()) {
            g.setColour(cl::col::plate.withAlpha(over ? 1.0f : 0.88f));
            g.fillRoundedRectangle(r, 2.5f);
            g.setColour(Colour(0xff141416));
            cl::drawTechno(g, "SKIN", r.getCentre(), 9.0f);
            return;
        }
        g.setColour(Colours::black.withAlpha(0.7f));
        g.fillRoundedRectangle(r.translated(0.0f, 1.5f), 4.0f);
        g.setGradientFill(ColourGradient(Colour(over ? 0xff34343a : 0xff2a2a2f), r.getX(), r.getY(), Colour(0xff121215), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle(r, 4.0f);
        g.setColour(Colours::white.withAlpha(0.10f));
        g.drawRoundedRectangle(r.reduced(0.5f), 4.0f, 1.0f);
        g.setColour(col::accent);
        g.fillRoundedRectangle(r.getCentreX() - 9.0f, r.getY() + 3.0f, 18.0f, 2.0f, 1.0f);
        g.setColour(col::legend);
        drawLegend(g, "SKIN", {r.getCentreX(), r.getCentreY() + 2.5f}, 8.5f, Face::heavy, 0.12f);
    }
    void mouseEnter(const juce::MouseEvent &) override { over = true; repaint(); }
    void mouseExit(const juce::MouseEvent &) override { over = false; repaint(); }
    void mouseUp(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()) && onClick)
            juce::MessageManager::callAsync([f = onClick] { f(); });   /* (after this key is gone: the panel builds anew) */
    }

private:
    bool over = false;
};

class Oled : public juce::Component, public Panel::Live
{
public:
    explicit Oled(Panel &p) : panel(p) {}
    std::function<void(const juce::MouseEvent &)> onClick;
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (onClick && !e.mods.isPopupMenu())     /* (no parameter of its own: a right click does nothing) */
            onClick(e);
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        int d = swtd::wheelSteps(this, w);
        if (d)
            panel.encoderTurn(d);
    }
    void poll() override
    {
        juce::StringArray s = compose();
        bool moved = false;
        for (int v = 0; v < 8; v++) {
            float lv = v < hm::NV ? juce::jlimit(0.0f, 1.0f, std::sqrt(panel.proc.voiceLevel[v].load()) * 1.6f) : 0.0f;
            /* (quick up, slow down, as such analysers fall) */
            float nv = lv > levels[(size_t)v] ? lv : levels[(size_t)v] * 0.86f;
            if (std::fabs(nv - levels[(size_t)v]) > 0.01f) {
                levels[(size_t)v] = nv;
                moved = true;
            }
        }
        if (s != lines || moved) {
            lines = s;
            repaint();
        }
    }
    std::array<float, 8> levels{};
    /* CLASSIC: the first panel's OLED (white-blue, the squared letters) */
    void paintClassic(juce::Graphics &g)
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat();
        g.setColour(Colour(0xff0a0a0c));
        g.fillRoundedRectangle(r, 4.0f);
        auto glass = r.reduced(5.0f);
        g.setColour(cl::col::oledBg);
        g.fillRect(glass);
        if (lines.size() < 1)
            return;
        auto in = glass.reduced(7.0f, 5.0f);
        const String kind = lines[0];
        auto txt = [&](const String &s, Rectangle<float> a, float h, Justification j, Colour c = cl::col::oled) {
            g.setColour(c);
            g.setFont(font(Face::mono, h));
            g.drawText(s, a, j, true);
        };
        struct Glass {
            Oled &o;
            Graphics &g;
            Rectangle<float> r;
            ~Glass() { o.glass(g, r); }
        } glassOver{*this, g, glass};
        if (kind == "COLS") {
            auto top = in.removeFromTop(17.0f);
            txt(lines[1], top, 14.0f, Justification::centredLeft);
            txt(lines[2], top, 12.0f, Justification::centredRight, cl::col::oledDim.brighter(0.6f));
            g.setColour(cl::col::oledDim);
            g.drawHorizontalLine((int)(top.getBottom() + 2.0f), in.getX(), in.getRight());
            in.removeFromTop(5.0f);
            float cw = in.getWidth() / 5.0f;
            for (int i = 0; i < 5; i++) {
                auto c = Rectangle<float>(in.getX() + cw * (float)i, in.getY(), cw, in.getHeight());
                bool hi = lines[13] == String(i);
                if (hi) {
                    g.setColour(cl::col::oled.withAlpha(0.18f));
                    g.fillRect(c.reduced(1.0f, 0.0f));
                }
                txt(lines[3 + i], c.removeFromTop(c.getHeight() * 0.5f), 11.5f, Justification::centred, hi ? cl::col::oled : cl::col::oled.withAlpha(0.75f));
                txt(lines[8 + i], c, 11.5f, Justification::centred);
            }
            return;
        }
        if (kind == "BIG") {
            /* (the car stereo's PRESET lines, in the first screen's order: place big, name and tempo under it) */
            String l1 = lines[1], l2 = lines[2], big = lines[3], b1 = lines[4], b2 = lines.size() > 5 ? lines[5] : String();
            if (l1 == "PRESET") {
                big = lines[4].upToFirstOccurrenceOf(" ", false, false);
                b1 = lines[3];
                b2 = lines[4].fromFirstOccurrenceOf(" ", false, false).replace("BPM", " BPM");
            }
            auto top = in.removeFromTop(15.0f);
            txt(l1, top, 12.0f, Justification::centredLeft, cl::col::oledDim.brighter(0.7f));
            txt(l2, top, 12.0f, Justification::centredRight, cl::col::oledDim.brighter(0.7f));
            auto bot = in.removeFromBottom(15.0f);
            g.setColour(cl::col::oledDim);
            g.drawHorizontalLine((int)(bot.getY() - 1.0f), in.getX(), in.getRight());
            txt(b1, bot, 12.0f, Justification::centredLeft);
            txt(b2, bot, 12.0f, Justification::centredRight);
            auto mid = in;
            float h = juce::jmin(mid.getHeight() * 0.62f, 30.0f);
            float w = cl::technoWidth(big, h, 0.2f);
            if (w > mid.getWidth() - 6.0f)
                h *= (mid.getWidth() - 6.0f) / w;
            g.setColour(cl::col::oled);
            cl::drawTechno(g, big, mid.getCentre(), h, juce::jmax(1.6f, h / 6.0f), 0.2f);
        }
    }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        if (classic()) {
            paintClassic(g);
            return;
        }
        auto r = getLocalBounds().toFloat();
        /* the window: a chrome-edged bezel, the smoked glass, the backlit LCD under it */
        g.setColour(Colours::black);
        g.fillRoundedRectangle(r, 8.0f);
        {
            ColourGradient cg(Colour(0xffd8dbe0), r.getX(), r.getY(), Colour(0xff3a3d42), r.getX(), r.getBottom(), false);
            cg.addColour(0.5, Colour(0xff7d8188));
            g.setGradientFill(cg);
            g.drawRoundedRectangle(r.reduced(1.0f), 8.0f, 1.6f);
        }
        auto glass = r.reduced(6.0f);
        g.setGradientFill(ColourGradient(Colour(0xff061214), glass.getX(), glass.getY(), col::oledBg, glass.getX(), glass.getBottom(), false));
        g.fillRoundedRectangle(glass, 5.0f);
        if (lines.size() < 1)
            return;
        auto in = glass.reduced(10.0f, 7.0f);
        const String kind = lines[0];
        const Colour on = col::oled, ghost = col::oledDim, icon = col::lcdIcon;
        /* (the small print in the glass: fixed icons, as such displays had them) */
        auto txt = [&](const String &s, Rectangle<float> a, float h, Justification j, Colour c = col::oled) {
            g.setColour(c);
            g.setFont(font(Face::bold, h));
            g.drawText(s, a, j, true);
        };
        /* segment text in a, left or right, at most a.getWidth() (narrowed by height if it must) */
        auto seg = [&](const String &s, Rectangle<float> a, float h, bool right = false, int cells = -1) {
            float w = segWidth(cells > 0 ? String::repeatedString("8", cells) : s, h);
            if (w > a.getWidth() && w > 0.0f) {
                h *= a.getWidth() / w;
                w = a.getWidth();
            }
            float x = right ? a.getRight() - w : a.getX();
            drawSeg(g, s, {x, a.getCentreY() - h * 0.5f}, h, on, ghost, cells);
        };
        struct Glass {
            Oled &o;
            Graphics &g;
            Rectangle<float> r;
            ~Glass() { o.glass(g, r); }
        } glassOver{*this, g, glass};
        if (kind == "COLS") {
            /* an effect page / the arp / the sequencer: its title, then five columns over the sliders */
            auto top = in.removeFromTop(24.0f);
            seg(lines[1], top.withTrimmedRight(70.0f), 15.0f);
            txt(lines[2], top, 12.0f, Justification::centredRight, icon);
            in.removeFromTop(6.0f);
            float cw = in.getWidth() / 5.0f;
            for (int i = 0; i < 5; i++) {
                auto c = Rectangle<float>(in.getX() + cw * (float)i, in.getY(), cw, in.getHeight()).reduced(2.0f, 0.0f);
                bool hi = lines[13] == String(i);
                g.setColour(hi ? icon : icon.withAlpha(0.35f));
                g.drawRoundedRectangle(c.reduced(0.0f, 1.0f), 3.0f, 1.0f);
                txt(lines[3 + i], c.removeFromTop(c.getHeight() * 0.42f), 11.0f, Justification::centred, hi ? icon : icon.withAlpha(0.8f));
                auto v = c.reduced(4.0f, 6.0f);
                float h = juce::jmin(16.0f, v.getHeight());
                float w = segWidth(lines[8 + i], h);
                if (w > v.getWidth())
                    h *= v.getWidth() / w;
                w = segWidth(lines[8 + i], h);
                drawSeg(g, lines[8 + i], {v.getCentreX() - w * 0.5f, v.getCentreY() - h * 0.5f}, h, on, ghost);
            }
            return;
        }
        if (kind == "BIG") {
            /* the icons' row; the big line; the second line; the voices' analyser */
            auto top = in.removeFromTop(16.0f);
            auto iconBox = [&](const String &t, Rectangle<float> a, bool lit) {
                g.setColour(lit ? icon : ghost.brighter(0.4f));
                g.drawRoundedRectangle(a.reduced(0.5f), 2.5f, 1.0f);
                txt(t, a, 10.5f, Justification::centred, lit ? icon : ghost.brighter(0.4f));
            };
            float ix = top.getX();
            for (auto *t : {"ARP", "SEQ", "REC", "PLAY"}) {
                const String ts(t);
                bool lit = (ts == "ARP" && panel.proc.value(P_ARP_ON)) || (ts == "SEQ" && panel.proc.value(P_SEQ_ON)) || (ts == "REC" && panel.proc.recOn.load()) ||
                           (ts == "PLAY" && panel.proc.runningNow.load());
                float w = ts.length() * 8.0f + 10.0f;
                iconBox(ts, {ix, top.getY(), w, 15.0f}, lit);
                ix += w + 5.0f;
            }
            txt(lines[1] + "  " + lines[2], top.withTrimmedLeft(ix - top.getX() + 4.0f), 11.0f, Justification::centredRight, icon);
            in.removeFromTop(9.0f);
            auto big = in.removeFromTop(44.0f);
            seg(lines[3], big, 36.0f, false, 12);
            in.removeFromTop(9.0f);
            auto second = in.removeFromTop(22.0f);
            /* the analyser: eight bars, one per voice (the right of the second line) */
            auto an = second.removeFromRight(100.0f);
            for (int v = 0; v < 8; v++) {
                float lv = levels[(size_t)v];
                auto bar = Rectangle<float>(an.getX() + (float)v * 12.5f, an.getY(), 9.0f, an.getHeight());
                for (int k = 0; k < 6; k++) {
                    auto cell = Rectangle<float>(bar.getX(), bar.getBottom() - (float)(k + 1) * 3.4f, bar.getWidth(), 2.4f);
                    bool lit = lv * 6.0f > (float)k + 0.25f;
                    g.setColour(lit ? (k >= 4 ? icon : on) : ghost);
                    g.fillRect(cell);
                }
            }
            seg(lines[4], second.withTrimmedRight(14.0f), 15.0f, false, 15);
            if (lines.size() > 5 && lines[5].isNotEmpty())
                txt(lines[5], in, 11.0f, Justification::centredLeft, icon);
            return;
        }
    }

    /* the screen's glass over it: its pixels' grid, a reflection, a smudge */
    void glass(juce::Graphics &g, juce::Rectangle<float> r)
    {
        using namespace juce;
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.09f), r.getX(), r.getY(), Colours::transparentWhite, r.getX() + r.getWidth() * 0.45f,
                                         r.getBottom(), false));
        g.fillRect(r);
        float sc = g.getInternalContext().getPhysicalPixelScaleFactor();
        if (smudge.isNull() || std::fabs(sc - smScale) > 0.01f) {
            smScale = sc;
            smudge = hmui::renderSmudge(r.getWidth(), r.getHeight(), sc, 0x0E1Du);
        }
        g.drawImage(smudge, r, RectanglePlacement::stretchToFit);
    }

private:
    juce::StringArray compose() const;
    Panel &panel;
    juce::StringArray lines;
    juce::Image smudge;
    float smScale = 0.0f;
};

juce::StringArray Oled::compose() const
{
    using juce::String;
    auto &proc = panel.proc;
    juce::StringArray s;
    const bool val = panel.showingValue();
    if (panel.modSrc >= 0) {
        s.add("BIG");
        s.add("MOD MATRIX");
        s.add(String(proc.routesOf(panel.modSrc)) + " SET");
        s.add(String(MODSRC_NAME[panel.modSrc]).toUpperCase());
        int d = panel.modDst;
        if (d >= 0) {
            int a = proc.modAmount(panel.modSrc, d);
            s.add(String(PARAMS[d].name).toUpperCase());
            s.add((a > 0 ? "+" : "") + String(a));
        } else {
            s.add("MOVE A CONTROL");
            s.add("MENU: DONE");
        }
        return s;
    }
    if (proc.screenPage.load() == 2 && proc.recOn.load() && proc.value(P_SEQ_ON)) {
        /* REC: the step, its notes */
        int st = proc.recStepNow.load(), n = juce::jmax(1, proc.value(P_SEQ_STEPS));
        auto seq = proc.seqCopy();
        String notes;
        static const char *NN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
        for (int k = 0; k < PSEQ_NOTES; k++) {
            int v = seq.note[st % PSEQ_STEPS][k];
            if (v == PN_TIE)
                notes = "TIE";
            else if (v >= 2)
                notes += String(NN[(v - 2) % 12]) + String((v - 2) / 12 - 2) + " ";
        }
        s.add("BIG");
        s.add("REC");
        s.add("STEP " + String(st + 1) + "/" + String(n));
        s.add(String(st + 1).paddedLeft('0', 2));
        s.add(notes.isEmpty() ? String("REST") : notes.trim());
        s.add("ENC: REST/TIE");
        return s;
    }
    const int page = proc.sliderPage.load();
    const bool pageShown = proc.screenPage.load() >= 1;
    if (pageShown && !(val && panel.shownParam != -1 && [&] {
            for (int i = 0; i < 5; i++)
                if (panel.sliderParam(i) == panel.shownParam)
                    return false;
            return true;
        }())) {
        s.add("COLS");
        if (page < 4) {
            static const char *T[4] = {"DIST", "MOD", "DELAY", "REV"};
            int tp = fxTypeParam(page), t = proc.value(tp);
            const char *const *nm = page == FP_DIST ? DIST_NAME : page == FP_MOD ? MOD_NAME : page == FP_DELAY ? DELAY_NAME : REV_NAME;
            s.add(String(T[page]) + " " + String(nm[t]).toUpperCase());
            s.add(page == FP_DELAY && proc.value(P_DLY_SYNC) ? String((int)std::lround(proc.bpmNow.load())) + " BPM" : String());
            bool synced = page == FP_DELAY && proc.value(P_DLY_SYNC);
            for (int i = 0; i < 5; i++)
                s.add(fxSliderName(page, t, i));
            for (int i = 0; i < 5; i++) {
                char t2[24];
                fxSliderText(page, t, i, proc.value(tp + 1 + i), synced, t2, sizeof t2);
                s.add(t2);
            }
        } else {
            bool arp = page == 4;
            s.add(String(arp ? "ARP " : "SEQ ") + (proc.value(arp ? P_ARP_ON : P_SEQ_ON) ? "ON" : "OFF"));
            s.add(String((int)std::lround(proc.bpmNow.load())) + " BPM");
            for (int i = 0; i < 5; i++)
                s.add(PARAMS[panel.sliderParam(i)].label);
            for (int i = 0; i < 5; i++) {
                char t2[24];
                int p = panel.sliderParam(i);
                paramText(p, proc.value(p), t2, sizeof t2, proc.lfoBpmSync());
                s.add(String(t2).toUpperCase());
            }
        }
        int hi = -1;
        for (int i = 0; i < 5; i++)
            if (val && panel.sliderParam(i) == panel.shownParam)
                hi = i;
        s.add(String(hi));
        return s;
    }
    s.add("BIG");
    if (Panel::now() - panel.messageAt < 2500.0 && panel.message.isNotEmpty()) {
        s.add("");
        s.add("");
        s.add(panel.message.toUpperCase());
        s.add(proc.programName().toUpperCase());
        s.add("");
        return s;
    }
    if (val && panel.shownParam != -1) {
        int p = panel.shownParam;
        String name, v;
        if (p == P_MASTER) {
            name = "MASTER";
            v = proc.apvts.getParameter("volume")->getCurrentValueAsText();
        } else {
            char t[40];
            paramText(p, proc.value(p), t, sizeof t, proc.lfoBpmSync());
            name = PARAMS[p].name;
            v = t;
        }
        s.add("VALUE");
        s.add(proc.programPlace(proc.getCurrentProgram()));
        s.add(v.toUpperCase());
        s.add(name.toUpperCase());
        s.add("");
        return s;
    }
    s.add("PRESET");
    s.add(String(PLAYMODE_NAME[proc.value(P_PLAY_MODE)]).toUpperCase() +
          (proc.apvts.getParameter("voices")->getValue() > 0.5f ? " 8V" : " 6V"));
    /* (as a car radio shows a station: the name big, the place and the tempo under it) */
    s.add(proc.programName().toUpperCase());
    s.add(proc.programPlace(proc.getCurrentProgram()) + " " + String((int)std::lround(proc.bpmNow.load())) + "BPM");
    s.add("");
    return s;
}
} // namespace

/* ================================================================================= the panel === */
template <class T, class... A> T *Panel::add(A &&...a)
{
    auto c = std::make_unique<T>(std::forward<A>(a)...);
    T *raw = c.get();
    addAndMakeVisible(raw);
    if (auto *l = dynamic_cast<Live *>(raw))
        live.push_back(l);
    parts.push_back(std::move(c));
    return raw;
}

Panel::HartermistPanel(HartermistProcessor &p) : proc(p)
{
    setOpaque(true);
    setLookAndFeel(&look);
    build();
    startTimerHz(30);
}
Panel::~HartermistPanel()
{
    stopTimer();
    if (dialog)
        dialog->exitModalState(0);
    delete dialog.getComponent();
    setLookAndFeel(nullptr);
}

void Panel::touch(int p)
{
    shownParam = p;
    shownAt = now();
}
void Panel::say(const juce::String &m)
{
    message = m;
    messageAt = now();
}
bool Panel::showingValue() const { return shownParam != -1 && now() - shownAt < 2000.0; }
float Panel::blink(double period, float duty) { return std::fmod(now(), period) < period * (double)duty ? 1.0f : 0.0f; }

int Panel::sliderParam(int i) const
{
    static const int ARP[5] = {P_ARP_MODE, P_ARP_DIV, P_ARP_PROB, P_ARP_SWING, P_ARP_GATE};
    static const int SEQ[5] = {P_SEQ_STEPS, P_SEQ_DIV, P_SEQ_PROB, P_SEQ_SWING, P_SEQ_GATE};
    int page = proc.sliderPage.load();
    if (page == 4)
        return ARP[i];
    if (page == 5)
        return SEQ[i];
    return fxTypeParam(page) + 1 + i;
}

/* ------------------------------------------------------------------------------ the encoder --- */
void Panel::encoderTurn(int d)
{
    if (proc.screenPage.load() == 2 && proc.recOn.load() && proc.value(P_SEQ_ON)) {
        proc.command(HartermistProcessor::C_SCROLL, d);
        return;
    }
    if (proc.screenPage.load() >= 1 && modSrc < 0) {
        int page = proc.sliderPage.load();
        if (page < 4) {                          /* the algorithm */
            int tp = fxTypeParam(page);
            int n = PARAMS[tp].hi + 1;
            proc.setValue(tp, (proc.value(tp) + d + n) % n);
        } else {                                 /* the tempo */
            proc.setValue(P_BPM, proc.value(P_BPM) + d);
            touch(P_BPM);
        }
        return;
    }
    /* the programs */
    int n = proc.programCount();
    proc.setCurrentProgram(((proc.getCurrentProgram() + d) % n + n) % n);
    shownParam = -1;
}

void Panel::encoderPress(const juce::MouseEvent &e)
{
    if (proc.screenPage.load() == 2 && proc.recOn.load() && proc.value(P_SEQ_ON)) {
        proc.command(proc.keysHeld.load() > 0 ? HartermistProcessor::C_TIE : HartermistProcessor::C_REST);
        return;
    }
    if (proc.screenPage.load() >= 1 && proc.sliderPage.load() >= 4) {
        bool arp = proc.sliderPage.load() == 4;
        int p = arp ? P_ARP_ON : P_SEQ_ON;
        bool on = !proc.value(p);
        proc.setValue(p, on ? 1 : 0);
        if (on)
            proc.setValue(arp ? P_SEQ_ON : P_ARP_ON, 0);   /* (the one or the other, as on the Artemis) */
        return;
    }
    programMenu(e.eventComponent->getScreenBounds());
}

void Panel::pagePressed(int page)
{
    if (page < 4) {
        if (proc.sliderPage.load() == page && proc.screenPage.load() == 1)
            proc.screenPage = 0;
        else {
            proc.sliderPage = page;
            proc.screenPage = 1;
        }
        return;
    }
    /* SEQ: the one on first, then the other, then back to the main page */
    int cur = proc.sliderPage.load();
    bool shown = proc.screenPage.load() >= 1 && cur >= 4;
    int first = proc.value(P_SEQ_ON) ? 5 : 4, second = first == 4 ? 5 : 4;
    if (!shown) {
        proc.sliderPage = first;
        proc.screenPage = 1;
    } else if (cur == first) {
        proc.sliderPage = second;
        proc.screenPage = 1;
    } else
        proc.screenPage = 0;
}

/* ------------------------------------------------------------------------------ the menus --- */
void Panel::programMenu(juce::Rectangle<int> screen)
{
    juce::PopupMenu m;
    m.addSectionHeader("HARTERMIST");
    for (int i = 0; i < numFactory(); i++)
        m.addItem(i + 1, proc.getProgramName(i), true, i == proc.getCurrentProgram());
    m.addSectionHeader("YOUR PROGRAMS");
    swtd::presets::addGrouped(m, proc.userCategories, proc.getCurrentProgram() - numFactory(), [this](juce::PopupMenu &t, int u) {
        int i = numFactory() + u;
        t.addItem(i + 1, proc.getProgramName(i), true, i == proc.getCurrentProgram());
    });
    if (proc.userPrograms.empty())
        m.addItem(-1, "(SAVE keeps the sound as a program of your own)", false, false);
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen).withMinimumWidth(260), [self](int r) {
        if (self && r > 0) {
            self->proc.setCurrentProgram(r - 1);
            self->shownParam = -1;
        }
    });
}

void Panel::menu(juce::Rectangle<int> screen)
{
    using juce::PopupMenu;
    PopupMenu m;
    auto v = [this](int p) { return proc.value(p); };
    auto choices = [&](int p, int base) {
        PopupMenu s;
        for (int i = PARAMS[p].lo; i <= PARAMS[p].hi; i++) {
            char t[32];
            paramText(p, i, t, sizeof t);
            s.addItem(base + i - PARAMS[p].lo, t, true, v(p) == i);
        }
        return s;
    };
    auto stepped = [&](int p, int base, int step) {
        PopupMenu s;
        for (int i = PARAMS[p].lo; i <= PARAMS[p].hi; i += step) {
            char t[32];
            paramText(p, i, t, sizeof t);
            s.addItem(base + i - PARAMS[p].lo, t, true, v(p) == i);
        }
        return s;
    };
    m.addSectionHeader("MENU");
    m.addSubMenu("Play Mode", choices(P_PLAY_MODE, 1000));
    m.addSubMenu("VCO 1 Tune", choices(P_VCO1_TUNE, 2000));
    m.addSubMenu("Drive", choices(P_DRIVE, 3000));
    m.addItem(10, "Legato", true, v(P_LEGATO) != 0);
    m.addSubMenu("Glide", choices(P_GLIDE_AUTO, 4000));
    m.addSubMenu("Preset Level", stepped(P_LEVEL, 5000, 10));
    m.addSubMenu("Instability", stepped(P_INSTAB, 6000, 5));
    m.addItem(11, "Delays BPM Sync", true, v(P_DLY_SYNC) != 0);
    m.addSubMenu("Amp Velocity", stepped(P_AMP_VEL, 7000, 10));
    m.addSubMenu("Pitch Wheel", choices(P_PB_RANGE, 8000));
    m.addSeparator();
    {
        PopupMenu mm;
        for (int s = 0; s < NMODSRC; s++) {
            int n = proc.routesOf(s);
            mm.addItem(100 + s, juce::String(MODSRC_NAME[s]) + (n ? "   (" + juce::String(n) + ")" : juce::String()));
        }
        mm.addSeparator();
        PopupMenu list;
        int k = 0;
        for (int s = 0; s < NMODSRC; s++)
            for (int d = 0; d < NPARAM; d++) {
                int a = proc.modAmount(s, d);
                if (a)
                    list.addItem(-1, juce::String(MODSRC_NAME[s]) + "  >  " + PARAMS[d].name + "   " + (a > 0 ? "+" : "") + juce::String(a), false, false), k++;
            }
        if (k == 0)
            list.addItem(-1, "(none)", false, false);
        mm.addSubMenu("Routings", list);
        mm.addItem(120, "Clear all", proc.routesOf(-1) > 0);
        m.addSubMenu("Mod Matrix", mm);
    }
    {
        PopupMenu gl;
        auto glob = [this](const char *id) { return proc.apvts.getParameter(id); };
        bool mpe = glob("mpe")->getValue() > 0.5f;
        bool eight = glob("voices")->getValue() > 0.5f;
        gl.addItem(220, "6 voices (classic)", true, !eight);
        gl.addItem(221, "8 voices", true, eight);
        {   /* VOICE LIMIT: the instrument's (kept with the project), not a sound's */
            PopupMenu vl;
            const int cap = (int)std::lround(proc.apvts.getRawParameterValue("voice_limit")->load());
            vl.addItem(230 + NV, "Off", true, cap >= NV);
            for (int k = NV - 1; k >= 1; k--)
                vl.addItem(230 + k, juce::String(k) + (k == 1 ? " voice" : " voices"), true, cap == k);
            gl.addSubMenu("Voice limit (less CPU)", vl);
        }
        gl.addSeparator();
        gl.addItem(200, "MIDI: Omni", true, !mpe);
        gl.addItem(201, "MIDI: MPE", true, mpe);
        PopupMenu pb;
        int cur = (int)std::lround(glob("mpe_pb")->convertFrom0to1(glob("mpe_pb")->getValue()));
        for (int r : {2, 12, 24, 48, 96})
            pb.addItem(300 + r, juce::String(r) + " semitones", true, cur == r);
        gl.addSubMenu("MPE Pitch Wheel", pb, mpe);
        gl.addSeparator();
        gl.addItem(210, "Clock follows the host", true, glob("host_sync")->getValue() > 0.5f);
        bool high = glob("quality")->getValue() > 0.5f;
        gl.addItem(211, "Quality HIGH (4x)", true, high);
        gl.addItem(212, "Quality ECO (2x, less CPU)", true, !high);
        gl.addSeparator();
        gl.addItem(213, "Show the HARTERMIST folder");
        m.addSubMenu("Global", gl);
    }
    m.addSeparator();
    m.addItem(20, "Initialize");
    m.addItem(21, "Panic (all sound off)");
    juce::Component::SafePointer<Panel> self(this);
    {   /* VCM: each voice its own small, fixed character, as on an instrument built from voice cards */
        juce::PopupMenu vm;
        const float vcur = proc.apvts.getRawParameterValue("vcm")->load();
        for (int k = 0; k <= 4; k++)
            vm.addItem(900100 + k, k == 0 ? juce::String("OFF") : juce::String(k * 25) + " %", true, std::abs(vcur - (float)(k * 25)) < 12.5f);
        m.addSubMenu("VCM (each voice its own character)", vm);
    }
    m.showMenuAsync(PopupMenu::Options().withTargetScreenArea(screen).withMinimumWidth(220), [self](int r) {
        if (!self || r == 0)
            return;
        if (r >= 900100 && r <= 900104) {
            if (auto *vp = self->proc.apvts.getParameter("vcm")) vp->setValueNotifyingHost(vp->convertTo0to1((float)((r - 900100) * 25)));
            return;
        }
        auto &pr = self->proc;
        auto setG = [&](const char *id, float x) {
            auto *q = pr.apvts.getParameter(id);
            swtd::gestureBegin(q);
            q->setValueNotifyingHost(x);
            swtd::gestureEnd(q);
        };
        auto pick = [&](int base, int p) {
            if (r >= base && r < base + 1000) {
                pr.setValue(p, PARAMS[p].lo + r - base);
                self->touch(p);
                return true;
            }
            return false;
        };
        if (pick(1000, P_PLAY_MODE) || pick(2000, P_VCO1_TUNE) || pick(3000, P_DRIVE) || pick(4000, P_GLIDE_AUTO) ||
            pick(5000, P_LEVEL) || pick(6000, P_INSTAB) || pick(7000, P_AMP_VEL) || pick(8000, P_PB_RANGE))
            return;
        if (r > 230 && r <= 230 + NV) {
            auto *q = pr.apvts.getParameter("voice_limit");
            setG("voice_limit", q->convertTo0to1((float)(r - 230)));
            self->say("Voice limit " + (r - 230 >= NV ? juce::String("off") : juce::String(r - 230)));
            return;
        }
        switch (r) {
        case 10: pr.setValue(P_LEGATO, pr.value(P_LEGATO) ? 0 : 1); self->touch(P_LEGATO); break;
        case 11: pr.setValue(P_DLY_SYNC, pr.value(P_DLY_SYNC) ? 0 : 1); self->touch(P_DLY_SYNC); break;
        case 120: pr.clearMods(-1); self->say("Matrix cleared"); break;
        case 220: setG("voices", 0.0f); self->say("6 voices"); break;
        case 221: setG("voices", 1.0f); self->say("8 voices"); break;
        case 200: setG("mpe", 0.0f); break;
        case 201: setG("mpe", 1.0f); break;
        case 210: setG("host_sync", pr.apvts.getParameter("host_sync")->getValue() > 0.5f ? 0.0f : 1.0f); break;
        case 211: setG("quality", 1.0f); break;
        case 212: setG("quality", 0.0f); break;
        case 213: {
            auto f = HartermistProcessor::programFolder().getParentDirectory();
            f.createDirectory();
            f.startAsProcess();
            break;
        }
        case 20: pr.initialize(); self->say("Initialized"); break;
        case 21: pr.command(HartermistProcessor::C_PANIC); break;
        default:
            if (r >= 100 && r < 100 + NMODSRC) {
                self->modSrc = r - 100;
                self->modDst = -1;
            } else if (r >= 300 && r <= 396) {
                auto *q = pr.apvts.getParameter("mpe_pb");
                setG("mpe_pb", q->convertTo0to1((float)(r - 300)));
            }
        }
    });
}

void Panel::saveDialog()
{
    auto *w = new juce::AlertWindow("SAVE", "Keep the sound as a program of your own:", juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel(&look);
    w->addTextEditor("name", proc.programName(), "Name");
    w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    pfio::addButtons(*w);   /* Folder, Import... */
    juce::Component::SafePointer<Panel> self(this);
    dialog = w;
    pdlg::showInside(*this, w);
    w->enterModalState(true, juce::ModalCallbackFunction::create([self, w](int r) {
                           if (self && pfio::handle(r, *self, HartermistProcessor::programFolder(), ".hartermist", "program", [self] { if (self) { self->proc.rescanUser(); self->repaint(); } }))
                               return;
                           if (self && r == 1 && pdlg::checked(self->proc.writeProgram(w->getTextEditorContents("name")), *self) >= 0)
                               self->say("Saved");
                       }),
                       true);
}

/* ------------------------------------------------------------------------------- the build --- */
/* the skin changed: every part made again in the new look and place */
void Panel::rebuild()
{
    live.clear();
    parts.clear();
    phone.reset();
    hot.clear();
    background = {};
    backgroundScale = 0.0f;
    build();
    for (auto *l : live)                         /* (shown at once, not at the next tick) */
        l->poll();
    repaint();
}

void Panel::build()
{
    using juce::Rectangle;
    auto P = [](int p) { return [p] { return p; }; };
    /* (each part its own seed: its tolerances, its dust; placed a hair off where it should be, as parts are) */
    uint32_t seed = 0x51u;
    auto knob = [&](float x, float y, std::function<int()> which, float d, int kind = 0) {
        seed += 7919u;
        auto *k = add<Knob>(*this, std::move(which), kind, d, seed);
        x = nx(x);
        float m = shadowMargin(d), f = d + 2.0f * m;
        k->setBounds(Rectangle<float>(f, f).withCentre({x + jitter(seed, 1) * 0.7f, y + jitter(seed, 2) * 0.7f}).toNearestInt());
        hot.push_back({x, y});
        return k;
    };
    auto fader = [&](float x, std::function<int()> which) {
        seed += 7919u;
        auto *f = add<Fader>(*this, std::move(which), seed);
        x = nx(x);
        f->setBounds(Rectangle<float>(x - 45.0f, FT - 50.0f, 90.0f, FB - FT + 100.0f).toNearestInt());
        f->top0 = FT - 50.0f;
        hot.push_back({x, FB - 30.0f});
        hot.push_back({x, (FT + FB) * 0.5f});
    };
    auto button = [&](float x, float y, std::function<void()> press, std::function<float()> lit) {
        seed += 7919u;
        auto *b = add<Btn>(std::move(press), std::move(lit), seed);
        x = nx(x);
        b->setBounds(Rectangle<float>(100.0f, 100.0f).withCentre({x + jitter(seed, 1) * 0.5f, y + jitter(seed, 2) * 0.5f}).toNearestInt());
        hot.push_back({x, y});
        return b;
    };
    auto pbutton = [&](int p, float x, float y, std::function<void()> press, std::function<float()> lit) {
        auto *b = button(x, y, std::move(press), std::move(lit));
        b->param = proc.param(p);
        return b;
    };
    auto cycle = [this](int p) {
        return [this, p] {
            int n = PARAMS[p].hi - PARAMS[p].lo + 1;
            proc.setValue(p, PARAMS[p].lo + (proc.value(p) - PARAMS[p].lo + 1) % n);
            touch(p);
        };
    };
    auto onOff = [this](int p) { return [this, p] { return proc.value(p) ? 1.0f : 0.0f; }; };

    /* LFO 1, LFO 2 */
    knob(95, 157, P(P_L1_FADE), 60);
    knob(95, 312, P(P_L1_RATE), 60);
    knob(240, 157, P(P_L2_XMOD), 60);
    knob(240, 312, P(P_L2_RATE), 60);
    /* 1/2: VCO 1 (lit), VCO 2 (flashing), both (off) */
    pbutton(P_L1_TGT, 67, 424, cycle(P_L1_TGT), [this] {
        int t = proc.value(P_L1_TGT);
        return t == LT_VCO1 ? 1.0f : t == LT_VCO2 ? blink(400.0) : 0.0f;
    });
    /* WAV: the LFO's shape, the button showing it move */
    pbutton(P_L1_WAV, 140, 424, cycle(P_L1_WAV), [this] { return 0.15f + 0.85f * (0.5f + 0.5f * proc.lfoNow[0].load()); });
    pbutton(P_L2_WAV, 212, 424, cycle(P_L2_WAV), [this] { return 0.15f + 0.85f * (0.5f + 0.5f * proc.lfoNow[1].load()); });
    /* SYNC: free (off), key (flashing), BPM (lit), BPM + key (flashing, mostly on) */
    pbutton(P_LFO_SYNC, 284, 424, cycle(P_LFO_SYNC), [this] {
        int s = proc.value(P_LFO_SYNC);
        return s == LS_KEY ? blink(500.0) : s == LS_BPM ? 1.0f : s == LS_BPMKEY ? blink(500.0, 0.75f) : 0.0f;
    });
    fader(67, P(P_L1_VCO));
    fader(133, P(P_L1_VCF));
    fader(205, P(P_L2_WAVE));
    fader(280, P(P_L2_PW));

    /* VCO */
    knob(404, 158, P(P_SUBNOISE), 48);
    knob(655, 155, P(P_VCOMIX), 48);
    knob(530, 297, P(P_WAVE), 86, 1);
    pbutton(P_SYNC, 390, 424, [this] { proc.setValue(P_SYNC, proc.value(P_SYNC) ? 0 : 1); touch(P_SYNC); }, onOff(P_SYNC));
    pbutton(P_FM_ENV, 678, 424, [this] { proc.setValue(P_FM_ENV, proc.value(P_FM_ENV) ? 0 : 1); touch(P_FM_ENV); }, onOff(P_FM_ENV));
    fader(385, P(P_VCO2));
    fader(458, P(P_DTN));
    fader(530, P(P_GLD));
    fader(603, P(P_PW));
    fader(677, P(P_FM));

    /* VCF */
    knob(830, 180, P(P_CUT), 88, 1);
    knob(968, 280, P(P_RES), 58);
    pbutton(P_LP12, 785, 336, [this] { proc.setValue(P_LP12, proc.value(P_LP12) ? 0 : 1); touch(P_LP12); }, onOff(P_LP12));
    pbutton(P_TRACK, 855, 336, cycle(P_TRACK), [this] {
        int t = proc.value(P_TRACK);
        return t == TR_FULL ? 1.0f : t == TR_HALF ? blink(400.0) : 0.0f;
    });
    pbutton(P_FFM_NOISE, 1000, 424, [this] { proc.setValue(P_FFM_NOISE, proc.value(P_FFM_NOISE) ? 0 : 1); touch(P_FFM_NOISE); }, onOff(P_FFM_NOISE));
    fader(783, P(P_HP_CUT));
    fader(857, P(P_HP_RES));
    fader(930, P(P_F_ENV));
    fader(1002, P(P_FFM));

    /* OUTPUT: MASTER, SPREAD */
    if (classic()) {                             /* (CLASSIC: on their plate under the name) */
        knob(1150, 262, P(P_MASTER), 58);
        knob(1293, 262, P(P_SPREAD), 58);
    } else {
        knob(1130, 196, P(P_MASTER), 66);
        knob(1270, 196, P(P_SPREAD), 66);
    }

    /* ENV: the sliders the filter's, or (VCA lit) the VCA's; held: one shared (flashing) */
    {
        auto *b = button(1323, 424, [this] { proc.envPage = proc.envPage.load() ? 0 : 1; }, [this] {
            if (proc.value(P_ENV_SHARED))
                return blink(600.0);
            return proc.envPage.load() ? 1.0f : 0.0f;
        });
        b->onLong = [this] {
            proc.setValue(P_ENV_SHARED, proc.value(P_ENV_SHARED) ? 0 : 1);
            touch(P_ENV_SHARED);
        };
        b->param = proc.param(P_ENV_SHARED);
        const int fe[4] = {P_FE_A, P_FE_D, P_FE_S, P_FE_R}, ae[4] = {P_AE_A, P_AE_D, P_AE_S, P_AE_R};
        const float xs[4] = {1103, 1180, 1255, 1328};
        for (int i = 0; i < 4; i++)
            fader(xs[i], [this, i, fe, ae] { return proc.envPage.load() && !proc.value(P_ENV_SHARED) ? ae[i] : fe[i]; });
    }

    /* the screen, the encoder */
    {
        auto *o = add<Oled>(*this);
        if (classic())
        o->setBounds(1405, 198, 212, 112);
    else
        o->setBounds(30, 72, 362, 138);
        o->onClick = [this, o](const juce::MouseEvent &) {
            if (modSrc >= 0) {
                modSrc = -1;
                return;
            }
            if (proc.screenPage.load() != 0)
                proc.screenPage = 0;
            else
                programMenu(o->getScreenBounds());
        };
        auto *enc = classic() ? knob(1698, 252, [] { return -1; }, 92, 2) : knob(1569, 276, [] { return -1; }, 80, 2);
        enc->onTurn = [this](int d) { encoderTurn(d); };
        enc->onPress = [this](const juce::MouseEvent &e) { encoderPress(e); };
    }
    /* PLAY, STOP (twice: back to the start, all notes off), REC, MENU, SAVE */
    const float bx[5] = {1428, 1500, 1573, 1646, 1718};
    button(bx[0], 368, [this] { proc.command(HartermistProcessor::C_PLAY); }, [this] {
        return proc.runningNow.load() ? (proc.beatNow.load() ? 1.0f : 0.25f) : 0.0f;
    });
    button(bx[1], 368, [this] {
        double t = now();
        proc.command(t - lastStop < 450.0 ? HartermistProcessor::C_STOP2 : HartermistProcessor::C_STOP);
        lastStop = t;
    }, [this] { return proc.runningNow.load() ? 0.0f : 1.0f; });
    button(bx[2], 368, [this] {
        bool on = !proc.recOn.load();
        proc.command(HartermistProcessor::C_REC, on ? 1 : 0);
        if (proc.value(P_SEQ_ON))
            proc.screenPage = on ? 2 : 0;
        else if (!proc.value(P_ARP_ON))
            say("Rec: arp or seq on first");
    }, [this] { return proc.recOn.load() ? 1.0f : 0.0f; });
    {
        /* MENU: opened where it is (with the matrix being set: done) */
        auto *mb = button(bx[3], 368, nullptr, [this] { return modSrc >= 0 ? blink(500.0) : 0.0f; });
        juce::Component::SafePointer<juce::Component> sp(mb);
        mb->setPress([this, sp] {
            if (modSrc >= 0) {
                modSrc = -1;
                say("Matrix: done");
            } else if (sp)
                menu(sp->getScreenBounds());
        });
    }
    button(bx[4], 368, [this] { saveDialog(); }, [] { return 0.0f; });
    /* DIST, MOD, DELAY, REV, SEQ */
    for (int k = 0; k < 5; k++)
        button(bx[k], 424, [this, k] { pagePressed(k); }, [this, k] {
            int pg = proc.sliderPage.load();
            bool sel = k < 4 ? pg == k : pg >= 4;
            if (!sel)
                return k == 4 && (proc.value(P_ARP_ON) || proc.value(P_SEQ_ON)) ? 0.25f : 0.0f;
            return proc.screenPage.load() >= 1 ? 1.0f : 0.45f;
        });
    const float sx[5] = {1435, 1508, 1580, 1655, 1727};
    for (int i = 0; i < 5; i++)
        fader(sx[i], [this, i] { return sliderParam(i); });

    /* PHONE: the phone remote's QR code (car stereo: in OUTPUT under its knobs; CLASSIC: beside the box under the name) */
    if (classic()) {
        phone = proc.remote.makeButton(juce::Colour(0xffe6e6e2), juce::Colour(0xff121212), swtd::remote::Remote::Style::flat);
        phone->setBounds(1074, 190, 90, 24);
    } else {
        phone = proc.remote.makeButton(hmui::col::legend, juce::Colour(0xff1f1912), swtd::remote::Remote::Style::flat);
        phone->setBounds(1553, 330, 90, 24);
    }
    addAndMakeVisible(*phone);
    auto *skin = add<SkinKey>();
    skin->setBounds(classic() ? juce::Rectangle<int>(1690, 17, 58, 22) : juce::Rectangle<int>(1687, 19, 58, 24));
    skin->onClick = [sp = juce::Component::SafePointer<Panel>(this)] {
        if (sp != nullptr && sp->onSkin)
            sp->onSkin();
    };
}

/* ---------------------------------------------------------------------------- the background --- */
/* CLASSIC: the first panel's silk-screen (as it was up to 1.4.3) */
void Panel::paintPrintClassic(juce::Graphics &g)
{
    using namespace juce;
    const float LW = 2.4f, RR = 14.0f;
    g.setColour(cl::col::legend);
    /* the sections' lines: a left side, the top, a right side, rounded where they meet */
    auto frame = [&](float x0, float y0, float x1, float yb, bool left, bool right) {
        Path p;
        if (left) {
            p.startNewSubPath(x0, yb);
            p.lineTo(x0, y0 + RR);
            p.quadraticTo(x0, y0, x0 + RR, y0);
        } else
            p.startNewSubPath(x0, y0);
        if (right) {
            p.lineTo(x1 - RR, y0);
            p.quadraticTo(x1, y0, x1, y0 + RR);
            p.lineTo(x1, yb);
        } else
            p.lineTo(x1, y0);
        g.strokePath(p, PathStrokeType(LW, PathStrokeType::curved, PathStrokeType::rounded));
    };
    auto dashed = [&](Point<float> a, Point<float> b) {
        Path p;
        p.startNewSubPath(a);
        p.lineTo(b);
        const float d[2] = {10.0f, 7.0f};
        PathStrokeType(LW).createDashedStroke(p, p, d, 2);
        g.fillPath(p);
    };
    frame(18, 60, 335, 770, true, true);
    frame(345, 60, 727, 770, true, true);
    frame(738, 60, 1045, 770, true, false);
    frame(1055, 405, 1350, 770, true, false);
    g.drawLine(1377, 212, 1377, 770, LW);
    g.drawLine(1762, 212, 1762, 770, LW);
    dashed({178, 72}, {178, 382});
    /* HIGH PASS: dashed, its corner rounded */
    {
        Path p;
        p.startNewSubPath(745, 428);
        p.lineTo(880, 428);
        p.quadraticTo(895, 428, 895, 443);
        p.lineTo(895, 770);
        const float d[2] = {10.0f, 7.0f};
        PathStrokeType(LW).createDashedStroke(p, p, d, 2);
        g.fillPath(p);
    }
    /* the bottom: two long lines (the swtdr34mz tag where the maker's name would be) */
    g.drawLine(445, 813, 1762, 813, LW);
    g.drawLine(445, 836, 1762, 836, LW);
    drawTag(g, {24.0f, 790.0f, 400.0f, 48.0f}, true);

    /* titles and legends */
    const float LH = 11.5f, TH = 17.0f;
    auto L = [&](const String &t, float x, float y, float h = 11.5f) {
        g.setColour(cl::col::legend);
        cl::drawTechno(g, t, {x, y}, h);
    };
    L("LFO 1", 97, 84, TH);
    L("LFO 2", 245, 84, TH);
    L("VCO", 535, 84, TH);
    L("VCF", 900, 84, TH);
    L("ENV", 1180, 430, TH);
    L("FADE IN", 95, 222);
    L("XMOD", 240, 222);
    L("RATE", 95, 374);
    L("RATE", 240, 374);
    cl::drawInvLabel(g, {38.0f, 447.0f, 58.0f, 22.0f}, "1/2", LH);
    L("WAV", 140, 458);
    L("WAV", 212, 458);
    L("SYNC", 284, 458);
    /* the VCO's knobs */
    L("OFF", 404, 101, 9.5f);
    g.setColour(cl::col::legend);
    g.drawLine(404, 110, 404, 120, 2.0f);
    {
        Path p = cl::technoPath("SUB", 9.5f);
        p.applyTransform(AffineTransform::translation(-cl::technoWidth("SUB", 9.5f) * 0.5f, -4.75f).rotated(-1.0f).translated(368, 128));
        g.strokePath(p, PathStrokeType(1.5f, PathStrokeType::curved, PathStrokeType::rounded));
        Path q = cl::technoPath("NOISE", 9.5f);
        q.applyTransform(AffineTransform::translation(-cl::technoWidth("NOISE", 9.5f) * 0.5f, -4.75f).rotated(1.0f).translated(446, 131));
        g.strokePath(q, PathStrokeType(1.5f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    L("1/2", 655, 98, 9.5f);
    g.setColour(cl::col::legend);
    g.drawLine(655, 107, 655, 117, 2.0f);
    {
        Path p = cl::technoPath("VCO1", 9.5f);
        p.applyTransform(AffineTransform::translation(-cl::technoWidth("VCO1", 9.5f) * 0.5f, -4.75f).rotated(-1.45f).translated(617, 150));
        g.strokePath(p, PathStrokeType(1.5f, PathStrokeType::curved, PathStrokeType::rounded));
        Path q = cl::technoPath("VCO2", 9.5f);
        q.applyTransform(AffineTransform::translation(-cl::technoWidth("VCO2", 9.5f) * 0.5f, -4.75f).rotated(1.45f).translated(693, 150));
        g.strokePath(q, PathStrokeType(1.5f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    /* the WAVE ring: two arcs (VCO 1 outside, VCO 2 inside), the waves along them: saw, square, triangle */
    {
        g.setColour(cl::col::legend);
        const Point<float> c(530, 300);
        const float a0 = -2.45f, a1 = 2.45f;
        for (float rr : {112.0f, 88.0f}) {
            Path p;
            p.addCentredArc(c.x, c.y, rr, rr, 0.0f, a0, a1, true);
            g.strokePath(p, PathStrokeType(2.2f));
        }
        /* the ends cut toward the knob */
        for (float a : {a0, a1})
            g.drawLine(juce::Line<float>(c.getPointOnCircumference(112.0f, a), c.getPointOnCircumference(62.0f, a)), 2.2f);
        auto wave = [&](int kind, Point<float> at, float s) {
            Path w;
            if (kind == 0) {                     /* the saw (falling) */
                w.startNewSubPath(at.x - s, at.y + s * 0.6f);
                w.lineTo(at.x - s, at.y - s * 0.6f);
                w.lineTo(at.x + s, at.y + s * 0.6f);
            } else if (kind == 1) {              /* the square */
                w.startNewSubPath(at.x - s, at.y + s * 0.6f);
                w.lineTo(at.x - s * 0.4f, at.y + s * 0.6f);
                w.lineTo(at.x - s * 0.4f, at.y - s * 0.6f);
                w.lineTo(at.x + s * 0.4f, at.y - s * 0.6f);
                w.lineTo(at.x + s * 0.4f, at.y + s * 0.6f);
                w.lineTo(at.x + s, at.y + s * 0.6f);
            } else {                             /* the triangle */
                w.startNewSubPath(at.x - s, at.y + s * 0.6f);
                w.lineTo(at.x, at.y - s * 0.6f);
                w.lineTo(at.x + s, at.y + s * 0.6f);
            }
            g.strokePath(w, PathStrokeType(1.7f, PathStrokeType::curved, PathStrokeType::rounded));
        };
        for (int ring = 0; ring < 2; ring++) {
            float rr = ring ? 76.0f : 100.0f;
            wave(0, c.getPointOnCircumference(rr, -2.05f), 7.0f);
            wave(1, c.getPointOnCircumference(rr, 0.0f).translated(ring ? 0.0f : 12.0f, 0.0f), 7.0f);
            wave(2, c.getPointOnCircumference(rr, 2.05f), 7.0f);
        }
        /* VCO1, VCO2 along their rings */
        for (int ring = 0; ring < 2; ring++) {
            const String t = ring ? "VCO2" : "VCO1";
            float rr = ring ? 76.0f : 100.0f, a = ring ? -0.62f : -0.5f;
            Path p = cl::technoPath(t, 8.5f);
            p.applyTransform(AffineTransform::translation(-cl::technoWidth(t, 8.5f) * 0.5f, -4.25f).rotated(a).translated(c.getPointOnCircumference(rr, a)));
            g.strokePath(p, PathStrokeType(1.4f, PathStrokeType::curved, PathStrokeType::rounded));
        }
        L("WAVE", 535, 404);
    }
    cl::drawInvLabel(g, {358.0f, 447.0f, 66.0f, 22.0f}, "SYNC", LH);
    cl::drawInvLabel(g, {648.0f, 447.0f, 66.0f, 22.0f}, "ENV", LH);
    const char *vl[5] = {"VCO2", "DTN", "GLD", "PW", "FM"};
    const float vx[5] = {385, 458, 530, 603, 677};
    for (int i = 0; i < 5; i++)
        L(vl[i], vx[i], 755);
    L("VCO", 67, 755);
    L("VCF", 133, 755);
    L("WAVE", 205, 755);
    L("PW", 280, 755);
    /* VCF */
    L("CUT", 830, 262);
    L("RES", 968, 341);
    L("12DB", 785, 370);
    L("TRK", 855, 370);
    L("HIGH PASS", 820, 458);
    cl::drawInvLabel(g, {963.0f, 447.0f, 76.0f, 22.0f}, "NOISE", LH);
    L("CUT", 783, 755);
    L("RES", 857, 755);
    L("ENV", 930, 755);
    L("FFM", 1002, 755);
    /* the name, as a maker sets its own, and under it what it is */
    {
        g.setColour(cl::col::legend);
        const String name = "HARTERMIST";
        float h = 64.0f, w = cl::technoWidth(name, h, 0.18f);
        Path p = cl::technoPath(name, h, 0.18f);
        p.applyTransform(AffineTransform::translation(1412.0f - w * 0.5f, 72.0f));
        g.strokePath(p, PathStrokeType(9.5f, PathStrokeType::curved, PathStrokeType::rounded));
        cl::drawTechno(g, "6 VOICE ANALOG SYNTHESIZER", {1412.0f, 175.0f}, 12.0f, 2.0f, 1.25f);
    }
    /* MASTER, SPREAD: their plate */
    {
        auto plate = Rectangle<float>(1073.0f, 272.0f, 287.0f, 103.0f);
        g.setColour(Colours::black.withAlpha(0.5f));
        g.fillRoundedRectangle(plate.translated(0.0f, 2.0f), 5.0f);
        g.setColour(cl::col::plate);
        g.fillRoundedRectangle(plate, 5.0f);
        g.setColour(Colour(0xff1a1a1c));
        cl::drawTechno(g, "MASTER", {1150.0f, 327.0f}, LH);
        cl::drawTechno(g, "SPREAD", {1293.0f, 327.0f}, LH);
        g.fillRoundedRectangle(1198.0f, 304.0f, 10.0f, 4.0f, 1.5f);
        g.fillRoundedRectangle(1212.0f, 304.0f, 10.0f, 4.0f, 1.5f);
        g.setColour(Colour(0xff6a6a6a));
        g.fillRoundedRectangle(1210.0f, 232.0f, 10.0f, 4.0f, 1.5f);
        g.fillRoundedRectangle(1224.0f, 232.0f, 10.0f, 4.0f, 1.5f);
    }
    /* ENV */
    g.setColour(cl::col::legend);
    L("VCA", 1323, 458);
    const char *el[4] = {"A", "D", "S", "R"};
    const float ex[4] = {1103, 1180, 1255, 1328};
    for (int i = 0; i < 4; i++)
        L(el[i], ex[i], 755);
    /* the right: the transport's symbols, MENU, SAVE; the pages' strip */
    {
        const float bx[5] = {1428, 1500, 1573, 1646, 1718};
        Path play;
        play.addTriangle(bx[0] - 5, 332, bx[0] - 5, 344, bx[0] + 6, 338);
        g.fillPath(play);
        g.fillRect(bx[1] - 5.0f, 333.0f, 10.0f, 10.0f);
        g.fillEllipse(bx[2] - 5.0f, 333.0f, 10.0f, 10.0f);
        L("MENU", bx[3], 338);
        L("SAVE", bx[4], 338);
        cl::drawInvLabel(g, {1393.0f, 447.0f, 287.0f, 22.0f}, "", LH);
        g.setColour(Colour(0xff141416));
        const char *pl[4] = {"DIST", "MOD", "DELAY", "REV"};
        for (int i = 0; i < 4; i++)
            cl::drawTechno(g, pl[i], {bx[i], 458.0f}, LH);
        cl::drawInvLabel(g, {1693.0f, 447.0f, 50.0f, 22.0f}, "SEQ", LH);
        g.setColour(cl::col::legend);
        const float sx[5] = {1435, 1508, 1580, 1655, 1727};
        for (int i = 0; i < 5; i++)
            L(String(i + 1), sx[i], 755);
    }
    /* the sliders' slots and the rungs between the pairs */
    {
        const float xs[] = {67, 133, 205, 280, 385, 458, 530, 603, 677, 783, 857, 930, 1002, 1103, 1180, 1255, 1328, 1435, 1508, 1580, 1655, 1727};
        (void)xs;
        const float pairs[][2] = {{67, 133}, {205, 280}, {385, 458}, {530, 603}, {603, 677}, {783, 857}, {930, 1002},
                                  {1103, 1180}, {1180, 1255}, {1255, 1328}, {1435, 1508}, {1508, 1580}, {1580, 1655}, {1655, 1727}};
        for (auto &pr : pairs)
            cl::drawRungs(g, pr[0] + 11.0f, pr[1] - 11.0f, FT - 2.0f, FB + 2.0f, 9);
    }
}

void Panel::paintPrint(juce::Graphics &g)
{
    if (classic()) {
        paintPrintClassic(g);
        return;
    }
    using namespace juce;
    /* (x in a section's own place: N(); legends Barlow, white; marks orange) */
    auto N = [](float x) { return nx(x); };
    const float LH = 12.0f, SH = 10.0f;
    auto L = [&](const String &t, float x, float y, float h = 12.0f) {
        g.setColour(col::legend);
        drawLegend(g, t, {N(x), y}, h, Face::bold, 0.06f);
    };
    /* a section's title: white italic, three orange speed stripes before it */
    auto title = [&](const String &t, float x, float y) {
        g.setColour(col::accent);
        for (int k = 0; k < 3; k++) {
            Path st;
            float x0 = x - 18.0f + (float)k * 5.0f;
            st.addQuadrilateral(x0 + 3.5f, y - 7.0f, x0 + 6.0f, y - 7.0f, x0 + 2.5f, y + 7.0f, x0, y + 7.0f);
            g.fillPath(st);
        }
        g.setColour(col::legend);
        drawLegendLeft(g, t, {x + 4.0f, y}, TITLE_H - 2.0f, Face::heavy, 0.06f);
    };
    /* the sections' titles: on the left of each plate, an amber mark before them */
    title("LFO 1", 435, 84);
    title("LFO 2", 589, 84);
    title("VCO", 762, 84);
    title("VCF", 1154, 84);
    title("OUTPUT", 1472, 84);
    title("ENV", 1472, 429);
    /* LFO 1 | LFO 2: a fine line between them */
    g.setColour(col::legend.withAlpha(0.35f));
    g.fillRect(N(178) - 0.75f, 70.0f, 1.5f, 400.0f);

    /* LFO */
    L("FADE IN", 95, 222);
    L("XMOD", 240, 222);
    L("RATE", 95, 374);
    L("RATE", 240, 374);
    L("1/2", 67, 458);
    L("WAV", 140, 458);
    L("WAV", 212, 458);
    L("SYNC", 284, 458);
    L("VCO", 67, 755);
    L("VCF", 133, 755);
    L("WAVE", 205, 755);
    L("PW", 280, 755);

    /* VCO: SUB | OFF | NOISE, VCO1 | 1/2 | VCO2 around the two small knobs (a tick at the middle) */
    {
        auto around = [&](float kx, float ky, const char *left, const char *top, const char *right) {
            g.setColour(col::legend);
            float x = N(kx);
            drawLegend(g, top, {x, ky - 47.0f}, SH, Face::bold, 0.06f);
            g.fillRect(x - 0.9f, ky - 39.0f, 1.8f, 7.0f);
            float wl = legendWidth(left, SH, Face::bold, 0.06f), wr = legendWidth(right, SH, Face::bold, 0.06f);
            drawLegend(g, left, {x - 33.0f - wl * 0.5f, ky + 8.0f}, SH, Face::bold, 0.06f);
            drawLegend(g, right, {x + 33.0f + wr * 0.5f, ky + 8.0f}, SH, Face::bold, 0.06f);
        };
        around(404, 158, "SUB", "OFF", "NOISE");
        around(655, 155, "VCO1", "1/2", "VCO2");
    }
    /* WAVE: a scale of dots round the big knob, the three waves at its ends and its middle */
    {
        const Point<float> c(N(530), 297);
        const float a0 = -2.42f, a1 = 2.42f;
        g.setColour(col::legend);
        for (int i = 0; i <= 12; i++) {
            float a = a0 + (a1 - a0) * (float)i / 12.0f;
            float r = (i % 6 == 0) ? 2.6f : 1.6f;
            g.fillEllipse(Rectangle<float>(2 * r, 2 * r).withCentre(c.getPointOnCircumference(66.0f, a)));
        }
        auto wave = [&](int kind, Point<float> at, float s) {
            Path w;
            if (kind == 0) {                     /* the saw (falling) */
                w.startNewSubPath(at.x - s, at.y + s * 0.6f);
                w.lineTo(at.x - s, at.y - s * 0.6f);
                w.lineTo(at.x + s, at.y + s * 0.6f);
            } else if (kind == 1) {              /* the square */
                w.startNewSubPath(at.x - s, at.y + s * 0.6f);
                w.lineTo(at.x - s * 0.4f, at.y + s * 0.6f);
                w.lineTo(at.x - s * 0.4f, at.y - s * 0.6f);
                w.lineTo(at.x + s * 0.4f, at.y - s * 0.6f);
                w.lineTo(at.x + s * 0.4f, at.y + s * 0.6f);
                w.lineTo(at.x + s, at.y + s * 0.6f);
            } else {                             /* the triangle */
                w.startNewSubPath(at.x - s, at.y + s * 0.6f);
                w.lineTo(at.x, at.y - s * 0.6f);
                w.lineTo(at.x + s, at.y + s * 0.6f);
            }
            g.strokePath(w, PathStrokeType(2.0f, PathStrokeType::curved, PathStrokeType::rounded));
        };
        wave(0, c.getPointOnCircumference(86.0f, a0), 9.0f);
        wave(1, c.getPointOnCircumference(84.0f, 0.0f), 9.0f);
        wave(2, c.getPointOnCircumference(86.0f, a1), 9.0f);
        L("WAVE", 530, 384);
    }
    L("SYNC", 390, 458);
    L("ENV", 678, 458);
    const char *vl[5] = {"VCO2", "DTN", "GLD", "PW", "FM"};
    const float vx[5] = {385, 458, 530, 603, 677};
    for (int i = 0; i < 5; i++)
        L(vl[i], vx[i], 755);

    /* VCF */
    L("CUT", 830, 262);
    L("RES", 968, 341);
    L("12DB", 785, 370);
    L("TRK", 855, 370);
    L("NOISE", 1000, 458);
    L("CUT", 783, 755);
    L("RES", 857, 755);
    L("ENV", 930, 755);
    L("FFM", 1002, 755);
    /* HIGH PASS: its own small plate inside VCF */
    {
        g.setColour(col::legend.withAlpha(0.35f));
        g.drawRoundedRectangle(Rectangle<float>(N(748), 436.0f, 144.0f, 330.0f), 6.0f, 1.5f);
        g.setColour(col::accent);
        drawLegend(g, "HIGH PASS", {N(820), 458.0f}, LH, Face::bold, 0.08f);
    }

    /* OUTPUT */
    L("MASTER", 1130, 254);
    L("SPREAD", 1270, 254);
    /* ENV */
    L("VCA", 1323, 458);
    const char *el[4] = {"A", "D", "S", "R"};
    const float ex[4] = {1103, 1180, 1255, 1328};
    for (int i = 0; i < 4; i++)
        L(el[i], ex[i], 755);

    /* the name: chrome letters at the top left, what it is after them; the badges at the top right */
    {
        const float lx = 30.0f, ly = 30.0f, lh = 24.0f;
        auto p = legendPath("HARTERMIST", lh, Face::heavy, 0.04f);
        p.applyTransform(AffineTransform::translation(lx, ly - lh * 0.5f));
        auto pb = p.getBounds();
        g.setColour(Colours::black.withAlpha(0.7f));
        g.fillPath(p, AffineTransform::translation(0.0f, 1.2f));
        ColourGradient chrome(Colour(0xfff4f6f8), 0.0f, pb.getY(), Colour(0xff6c7076), 0.0f, pb.getBottom(), false);
        chrome.addColour(0.48, Colour(0xffc9ccd2));
        chrome.addColour(0.52, Colour(0xff3c3f44));
        chrome.addColour(0.75, Colour(0xff9da1a8));
        g.setGradientFill(chrome);
        g.fillPath(p);
        g.setColour(col::accent);
        drawLegendLeft(g, "ANALOG POLY SYNTHESIZER", {pb.getRight() + 16.0f, ly + 3.0f}, 9.5f, Face::bold, 0.22f);
        /* the badges, as such a face had them (left of the SKIN key) */
        float bx = 1745.0f - 70.0f;
        for (auto *t : {"MULTI FX", "ARP / SEQ", "6 / 8 VOICE"}) {
            float w = legendWidth(t, 9.5f, Face::heavy, 0.12f) + 16.0f;
            bx -= w;
            auto r = Rectangle<float>(bx, ly - 10.0f, w, 20.0f);
            g.setColour(col::legend.withAlpha(0.75f));
            g.drawRoundedRectangle(r, 3.0f, 1.2f);
            g.setColour(col::legend);
            drawLegend(g, t, r.getCentre(), 9.5f, Face::heavy, 0.12f);
            bx -= 10.0f;
        }
    }
    /* the control block: round the knob, the transport's symbols, MENU, SAVE, the pages */
    {
        g.setColour(col::legend);
        Path l, r;
        const float ex = 210.0f, ey = 276.0f;
        for (int k = 0; k < 2; k++) {
            l.addTriangle(ex - 66.0f - (float)k * 9.0f, ey, ex - 58.0f - (float)k * 9.0f, ey - 6.0f, ex - 58.0f - (float)k * 9.0f, ey + 6.0f);
            r.addTriangle(ex + 66.0f + (float)k * 9.0f, ey, ex + 58.0f + (float)k * 9.0f, ey - 6.0f, ex + 58.0f + (float)k * 9.0f, ey + 6.0f);
        }
        g.fillPath(l);
        g.fillPath(r);
        drawLegend(g, "PROG", {ex - 108.0f, ey}, 10.0f, Face::bold, 0.1f);
        drawLegend(g, "DATA", {ex + 108.0f, ey}, 10.0f, Face::bold, 0.1f);
        g.setColour(col::accent);
        drawLegend(g, "PUSH SEL", {ex + 108.0f, ey + 16.0f}, 8.5f, Face::bold, 0.12f);
        g.setColour(col::legend);
        const float bx[5] = {1428, 1500, 1573, 1646, 1718};
        Path play;
        play.addTriangle(N(bx[0]) - 5, 332, N(bx[0]) - 5, 344, N(bx[0]) + 6, 338);
        g.fillPath(play);
        g.fillRect(N(bx[1]) - 5.0f, 333.0f, 10.0f, 10.0f);
        g.fillEllipse(N(bx[2]) - 5.0f, 333.0f, 10.0f, 10.0f);
        L("MENU", bx[3], 338);
        L("SAVE", bx[4], 338);
        const char *pl[4] = {"DIST", "MOD", "DELAY", "REV"};
        for (int i = 0; i < 4; i++)
            L(pl[i], bx[i], 458);
        g.setColour(col::accent);
        drawLegend(g, "SEQ", {N(bx[4]), 458.0f}, LH, Face::bold, 0.06f);
        const float sx[5] = {1435, 1508, 1580, 1655, 1727};
        for (int i = 0; i < 5; i++)
            L(String(i + 1), sx[i], 755);
    }
    /* every slot's scale: ticks on its left, long at 0, 5 and 10 */
    g.setColour(col::legend.withAlpha(0.8f));
    for (float xo : SLOTS_OLD) {
        float x = N(xo);
        for (int i = 0; i <= 10; i++) {
            float y = FB - (FB - FT) * (float)i / 10.0f;
            bool big = i % 5 == 0;
            g.fillRect(x - (big ? 22.0f : 18.0f), y - 0.75f, big ? 10.0f : 6.0f, 1.5f);
        }
    }
    /* the foot: what it is on the left, the maker's tag on the right */
    g.setColour(col::dim);
    drawLegendLeft(g, "HM-68", {32.0f, 826.0f}, 13.0f, Face::heavy, 0.08f);
    drawLegendLeft(g, "ANALOG POLYPHONIC SYNTHESIZER  /  HIGH POWER VCF  /  MULTI EFFECT", {112.0f, 826.0f}, 9.0f, Face::bold, 0.2f);
    drawTag(g, {1345.0f, 802.0f, 400.0f, 48.0f});
}

void Panel::paint(juce::Graphics &g)
{
    using namespace juce;
    /* (under the section zoom: the picture at most about 16 megapixels; the controls on it stay sharp) */
    float sc = sharp.fullCapped(g.getInternalContext().getPhysicalPixelScaleFactor(), (float)W, (float)H, 16.0f);
    if (sharp.remake(background, backgroundScale, sc)) {
        backgroundScale = sc;
        const auto T = AffineTransform::scale(sc);
        const Rectangle<float> all(0.0f, 0.0f, (float)W, (float)H);
        /* the anodised face, its slots cut in it */
        background = classic() ? cl::renderPanelFace((float)W, (float)H, sc, hot) : renderPanelFace((float)W, (float)H, sc, hot);
        if (!classic()) {
            Graphics bg(background);
            bg.addTransform(T);
            /* the sections: fields moulded a hair lower, a fine groove round each (its lower lip catching the light) */
            for (auto &p : PLATES) {
                auto r = Rectangle<float>(p.x0, p.y0, p.x1 - p.x0, p.y1 - p.y0);
                bg.setColour(Colours::black.withAlpha(0.22f));
                bg.fillRoundedRectangle(r, 6.0f);
                bg.setGradientFill(ColourGradient(Colours::black.withAlpha(0.45f), r.getX(), r.getY(), Colours::transparentBlack, r.getX(), r.getY() + 10.0f, false));
                bg.fillRoundedRectangle(r.reduced(0.5f), 6.0f);
                bg.setColour(Colours::white.withAlpha(0.09f));
                bg.drawRoundedRectangle(r.translated(0.0f, 1.0f), 6.0f, 1.0f);
                bg.setColour(Colours::black.withAlpha(0.85f));
                bg.drawRoundedRectangle(r, 6.0f, 1.3f);
            }
            /* the chrome trim along the foot */
            {
                auto t = Rectangle<float>(18.0f, 784.0f, 1727.0f, 4.0f);
                ColourGradient cg(Colour(0xfff0f2f5), 0.0f, t.getY(), Colour(0xff45484d), 0.0f, t.getBottom(), false);
                cg.addColour(0.5, Colour(0xff9ca0a6));
                bg.setGradientFill(cg);
                bg.fillRoundedRectangle(t, 2.0f);
            }
        }
        {
            Graphics bg(background);
            bg.addTransform(T);
            for (float x : SLOTS_OLD)
                drawSlotReal(bg, nx(x), FT, FB);
        }
        /* the print, worn where hands go */
        Image layer = swtd::picture(Image::ARGB, background.getWidth(), background.getHeight(), true);
        {
            Graphics lg(layer);
            lg.addTransform(T);
            paintPrint(lg);
        }
        wearPrint(layer, sc, hot, 0xA17E5u);
        {
            Graphics bg(background);
            bg.drawImageAt(layer, 0, 0);
            bg.addTransform(T);
            if (classic()) {                     /* (CLASSIC: its screws, each turned its own way) */
                int k = 0;
                for (auto c : {Point<float>(18, 28), Point<float>(888, 28), Point<float>(1765, 28), Point<float>(18, 872), Point<float>(888, 872),
                               Point<float>(1765, 872)})
                    cl::drawScrew(bg, c, 6.0f, jitter(0x5C3u, k++) * 1.5f);
            }
            drawScratches(bg, all.reduced(20.0f), 70, 0x5C7A7u);
        }
        /* finger grease: near what is played most, and a few anywhere */
        {
            std::vector<Point<float>> fp;
            for (size_t i = 0; i < hot.size(); i += 5)
                fp.push_back(hot[i] + Point<float>(jitter(0xF1u, (int)i) * 40.0f, 30.0f + jitter(0xF2u, (int)i) * 30.0f));
            for (auto q : {Point<float>(1240.0f, 600.0f), Point<float>(300.0f, 240.0f), Point<float>(1550.0f, 560.0f)})
                fp.push_back({nx(q.x), q.y});
            addFingerprints(background, sc, fp, 0xF1A6u);
        }
        {
            Graphics bg(background);
            bg.addTransform(T);
            drawDust(bg, all.reduced(12.0f), 420, 0xD057u, sc);
        }
    }
    g.drawImage(background, getLocalBounds().toFloat(), RectanglePlacement::stretchToFit);
}

void Panel::timerCallback()
{
    for (auto *l : live)
        l->poll();
}

/* ============================================================================== the editor === */
/* the skin chosen last, before the panel builds (the same for every window) */
static HartermistProcessor &withSkin(HartermistProcessor &p)
{
    hmui::classicSkin = winsize::lastSkin("HARTERMIST") == 1;
    return p;
}

/* SKIN: the car stereo <-> CLASSIC, in every open HARTERMIST window (they share the look) */
void HartermistEditor::switchSkin()
{
    hmui::classicSkin = !hmui::classicSkin;
    winsize::rememberSkin("HARTERMIST", hmui::classicSkin ? 1 : 0);
    auto &dt = juce::Desktop::getInstance();
    std::function<void(juce::Component &)> walk = [&](juce::Component &c) {
        if (auto *e = dynamic_cast<HartermistEditor *>(&c)) {
            e->applySkin();
            return;
        }
        for (auto *k : c.getChildren())
            walk(*k);
    };
    for (int i = 0; i < dt.getNumComponents(); i++)
        if (auto *c = dt.getComponent(i))
            walk(*c);
    if (!isShowing())   /* (not on the desktop yet, or headless: this one at least) */
        applySkin();
}
void HartermistEditor::applySkin()
{
    zoom.setPanelSize((float)HartermistPanel::W, (float)HartermistPanel::H);   /* (a zoomed section: back to the panel) */
    panel.rebuild();
    zoom.setSections(panel.zoomSections());
    zoom.resized();
    help.toFront(false);
    if (welcomeCard != nullptr)
        welcomeCard->toFront(false);
}

HartermistEditor::HartermistEditor(HartermistProcessor &p) : AudioProcessorEditor(&p), proc(p), panel(withSkin(p))
{
    panel.onSkin = [this] { switchSkin(); };
    addAndMakeVisible(panel);
    panel.setBounds(0, 0, HartermistPanel::W, HartermistPanel::H);
    zoom.setSections(panel.zoomSections());   /* (the section zoom: a click on a section's name) */
    const double W = HartermistPanel::W, H = HartermistPanel::H;
    auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        area = d->userArea;
    double fit = juce::jmin((area.getWidth() - 40) / W, (area.getHeight() - 90) / H);
    fit = juce::jlimit(0.35, 1.6, fit);
    /* the size it was left at, read before the limits below resize the empty window (that resize would otherwise
     * overwrite it with the smallest size); a new instance: the size last used anywhere */
    const double keptScale = (double)proc.uiScale.load();
    const bool keptSet = proc.uiScaleSet;
    setResizable(true, true);
    setResizeLimits((int)(W * 0.35), (int)(H * 0.35), (int)(W * juce::jmax(0.5, fit)), (int)(H * juce::jmax(0.5, fit)));
    getConstrainer()->setFixedAspectRatio(W / H);
    double s = keptSet ? keptScale : winsize::last("HARTERMIST", juce::jmin(0.9, 0.7 * area.getWidth() / W, 0.7 * area.getHeight() / H));
    s = juce::jlimit(0.35, fit, s);
    sized = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
    help.withManual(kManual, juce::String::fromUTF8("HARTERMIST"));
    addAndMakeVisible(help);
    help.place(0.64f, 0.03f, 0.012f);
    swtd::fitToScreen(*this);   /* never larger than the screen it opens on */
    tips.setFinder([this](juce::Component &c, juce::Point<int> pt) -> swtd::Found {
        juce::ignoreUnused(c, pt);
        swtd::Found f;
        if (auto *k = dynamic_cast<Knob *>(&c)) f = k->tip(); else if (auto *k = dynamic_cast<Fader *>(&c)) f = k->tip(); else if (auto *k = dynamic_cast<Btn *>(&c)) f = k->tip();
        return f;
    });
    if (welcome::pending("HARTERMIST")) {
        welcome::Card::Info wi;
        wi.plugin = "HARTERMIST";
        wi.title = "HARTERMIST";
        wi.glow = hmui::col::accent;
        for (int i = 1; i < hm::numFactory() && i <= 3; i++)
            { juce::String n(hm::factory(i).name); wi.signature.add(n.startsWith("SIG ") ? n.substring(4) : n); }
        welcomeCard = std::make_unique<welcome::Card>(wi);
        welcomeCard->onClose = [sp = juce::Component::SafePointer<HartermistEditor>(this)] {
            if (sp != nullptr)
                sp->welcomeCard.reset();
        };
        addAndMakeVisible(*welcomeCard);
        welcomeCard->setBounds(getLocalBounds());
    }
}

void HartermistEditor::resized()
{
    if (welcomeCard != nullptr)
        welcomeCard->setBounds(getLocalBounds());
    help.place(0.64f, 0.03f, 0.012f);
    float s = (float)getWidth() / (float)HartermistPanel::W;
    zoom.resized();                          /* (the panel\'s scale, or the zoomed section\'s) */
    if (!sized)
        return;
    proc.uiScale = s;
    proc.uiScaleSet = true;
    winsize::remember("HARTERMIST", (double)s);
}

/* the section zoom's sections: each frame and its name, as the panel's picture draws them */
std::vector<szoom::Section> HartermistPanel::zoomSections()
{
    if (classic()) {                             /* CLASSIC: the first panel's frames, their names drawn centred */
        struct S {
            float x0, y0, x1, y1;
            const char *t;
            float tx, ty;
        };
        const S secs[] = {{18, 60, 335, 770, "LFO 1", 97, 84},   {18, 60, 335, 770, "LFO 2", 245, 84}, {345, 60, 727, 770, "VCO", 535, 84},
                          {738, 60, 1045, 770, "VCF", 900, 84},  {1055, 405, 1350, 770, "ENV", 1180, 430}};
        std::vector<szoom::Section> v;
        for (auto &s : secs) {
            float w = cl::technoWidth(s.t, 17.0f);
            v.push_back({{s.x0, s.y0, s.x1 - s.x0, s.y1 - s.y0}, {s.tx - w * 0.5f - 4.0f, s.ty - 12.0f, w + 8.0f + 16.0f, 24.0f}});
        }
        return v;
    }
    /* the plates (paintPrint) and their titles (left on each, TITLE_H high) */
    struct S {
        float x0, y0, x1, y1;
        const char *t;
        float tx, ty;
    };
    const S secs[] = {{413, 60, 730, 770, "LFO 1", 435, 84},   {413, 60, 730, 770, "LFO 2", 589, 84}, {740, 60, 1122, 770, "VCO", 762, 84},
                      {1132, 60, 1440, 770, "VCF", 1154, 84},  {1450, 405, 1745, 770, "ENV", 1472, 429}, {1450, 60, 1745, 395, "OUTPUT", 1472, 84}};
    std::vector<szoom::Section> v;
    for (auto &s : secs) {
        float w = legendWidth(s.t, TITLE_H - 2.0f, Face::heavy, 0.06f);
        v.push_back({{s.x0, s.y0, s.x1 - s.x0, s.y1 - s.y0}, {s.tx - 22.0f, s.ty - 13.0f, w + 34.0f, 26.0f}});
    }
    return v;
}
