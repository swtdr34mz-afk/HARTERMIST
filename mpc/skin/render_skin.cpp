/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HARTERMIST) */
/* HARTERMIST's MPC skin, drawn with the VST3's own art (src/ui/Render.cpp: the anodised panel, the knurled knobs with
 * their spun caps, the slider caps, the domed keys; src/ui/Look.cpp: the legends, the section titles with their orange
 * stripes, the slots, the pointers): each page laid out as sections side by side, then cut up: its background (the
 * panel, the titles and legends, the knobs' bodies, the slots, the maker's tag) and every control at every value (a
 * knob's pointer or a slider's cap as a film strip; a key a look a value; a choice of up to four a key each, longer
 * ones a key that steps). The effect pages' slider names follow their algorithm: a legend strip for each, shown while
 * that algorithm is chosen. manifest.json says what each picture is, where it goes and which MPC parameter it shows,
 * for make_skin.py. With --preview, a picture of each page as the MPC shows it, with the function keys under it.
 *
 *   OSC       VCO;  again: LFO (LFO 1, LFO 2, sync)                                 (function key 1)
 *   VCF       the filters;  again: ENV (both envelopes, output)                     (2)
 *   FX        distortion, modulation;  again: SPACE (delay, reverb)                 (3)
 *   ARP       arpeggiator, sequencer, clock                                         (4)
 *   MENU      voice, output, INIT                                                   (5)
 *
 *   hartermist_skin_render <out folder> [--preview] [factory sound]                                           */
#include "../../src/ui/Look.h"
#include "../../src/ui/Render.h"
#include "../../dsp/Params.h"
#include "../../dsp/Presets.h"
#include <vector>

using juce::Colour;
using juce::Rectangle;
using namespace hm;
using namespace hmui;
namespace {
constexpr int TW = 1280, TH = 628;
constexpr float S = 1.5f, W = TW / S, H = TH / S;
constexpr int P_INIT = -2, P_VOICES = -3, P_QUALITY = -4;   /* the MPC plugin's own */

int mpcIndex(int p)                      /* (mpc/plugin/src/HartermistMpc.cpp) */
{
    if (p == P_VOICES) return NPARAM;
    if (p == P_QUALITY) return NPARAM + 1;
    if (p == P_INIT) return NPARAM + 2;
    return p == P_LEVEL ? 0 : p < P_LEVEL ? p + 1 : p;
}

enum Kind { KNOB, FADER, TOGGLE, RADIO, CYCLE, PRESS };
struct Ctl { int p; Kind k; const char *label; };
struct Sec { const char *title; std::vector<Ctl> c; int cols = 2; int fxPage = -1; bool keysTop = false; };   /* keysTop: the keys in a row over the knobs */
struct Page { const char *name; int key, sub; std::vector<Sec> s; std::vector<std::vector<int>> q; };

const char *KEYS[6] = { "OSC", "VCF", "FX", "ARP", "MENU", "" };
const char *SUBS[6] = { "LFO", "ENV", "SPACE", "", "", "" };

std::vector<Page> pages()
{
    return {
        { "OSC", 0, 0, {
            { "VCO", { { P_SUBNOISE, KNOB, "SUB / NOISE" }, { P_VCOMIX, KNOB, "VCO1 / VCO2" }, { P_WAVE, KNOB, "WAVE" },
                       { P_PW, KNOB, "PW" }, { P_VCO2, KNOB, "VCO2" }, { P_DTN, KNOB, "DETUNE" }, { P_GLD, KNOB, "GLIDE" },
                       { P_FM, KNOB, "FM" }, { P_SYNC, TOGGLE, "SYNC" }, { P_FM_ENV, CYCLE, "FM MODE" } }, 4 } },
          { { P_SUBNOISE, P_VCOMIX, P_WAVE, P_PW }, { P_VCO2, P_DTN, P_GLD, P_FM } } },
        { "LFO", 0, 1, {
            { "LFO 1", { { P_L1_RATE, KNOB, "RATE" }, { P_L1_FADE, KNOB, "FADE IN" }, { P_L1_VCO, KNOB, "VCO" },
                         { P_L1_VCF, KNOB, "VCF" }, { P_L1_WAV, CYCLE, "WAVE" } }, 2, -1, true },
            { "LFO 2", { { P_L2_RATE, KNOB, "RATE" }, { P_L2_XMOD, KNOB, "XMOD" }, { P_L2_WAVE, KNOB, "WAVE" },
                         { P_L2_PW, KNOB, "PW" }, { P_L2_WAV, CYCLE, "WAVE" } }, 2, -1, true },
            { "ROUTING", { { P_L1_TGT, RADIO, "LFO 1 > VCO" }, { P_LFO_SYNC, RADIO, "SYNC (BOTH)" } } } },
          { { P_L1_RATE, P_L1_FADE, P_L1_VCO, P_L1_VCF }, { P_L2_RATE, P_L2_XMOD, P_L2_WAVE, P_L2_PW } } },
        { "VCF", 1, 0, {
            { "VCF", { { P_CUT, KNOB, "CUTOFF" }, { P_RES, KNOB, "RESONANCE" }, { P_F_ENV, KNOB, "ENV" },
                       { P_FFM, KNOB, "FFM" }, { P_LP12, CYCLE, "POLES" }, { P_TRACK, RADIO, "TRACK" },
                       { P_FFM_NOISE, CYCLE, "FFM SOURCE" } }, 2 },
            { "HIGH PASS", { { P_HP_CUT, KNOB, "CUTOFF" }, { P_HP_RES, KNOB, "RESONANCE" } }, 1 } },
          { { P_CUT, P_RES, P_F_ENV, P_FFM }, { P_HP_CUT, P_HP_RES, -1, -1 } } },
        { "ENV", 1, 1, {
            { "FILTER ENV", { { P_FE_A, FADER, "A" }, { P_FE_D, FADER, "D" }, { P_FE_S, FADER, "S" }, { P_FE_R, FADER, "R" } } },
            { "AMP ENV", { { P_AE_A, FADER, "A" }, { P_AE_D, FADER, "D" }, { P_AE_S, FADER, "S" }, { P_AE_R, FADER, "R" },
                           { P_ENV_SHARED, TOGGLE, "SHARED" } } },
            { "OUTPUT", { { P_SPREAD, KNOB, "SPREAD" }, { P_LEVEL, KNOB, "LEVEL" } }, 1 } },
          { { P_FE_A, P_FE_D, P_FE_S, P_FE_R }, { P_AE_A, P_AE_D, P_AE_S, P_AE_R }, { P_SPREAD, P_LEVEL, -1, -1 } } },
        { "FX", 2, 0, {
            { "DISTORTION", { { P_DIST_1, KNOB, "" }, { P_DIST_2, KNOB, "" }, { P_DIST_3, KNOB, "" }, { P_DIST_4, KNOB, "" },
                              { P_DIST_5, KNOB, "" }, { P_DIST_TYPE, CYCLE, "TYPE" } }, 3, FP_DIST, true },
            { "MODULATION", { { P_MOD_1, KNOB, "" }, { P_MOD_2, KNOB, "" }, { P_MOD_3, KNOB, "" }, { P_MOD_4, KNOB, "" },
                              { P_MOD_5, KNOB, "" }, { P_MOD_TYPE, CYCLE, "TYPE" } }, 3, FP_MOD, true } },
          { { P_DIST_1, P_DIST_2, P_DIST_3, P_DIST_4 }, { P_DIST_5, -1, -1, -1 }, { P_MOD_1, P_MOD_2, P_MOD_3, P_MOD_4 }, { P_MOD_5, -1, -1, -1 } } },
        { "SPACE", 2, 1, {
            { "DELAY", { { P_DLY_1, KNOB, "" }, { P_DLY_2, KNOB, "" }, { P_DLY_3, KNOB, "" }, { P_DLY_4, KNOB, "" },
                         { P_DLY_5, KNOB, "" }, { P_DLY_TYPE, CYCLE, "TYPE" }, { P_DLY_SYNC, TOGGLE, "BPM SYNC" } }, 3, FP_DELAY, true },
            { "REVERB", { { P_REV_1, KNOB, "" }, { P_REV_2, KNOB, "" }, { P_REV_3, KNOB, "" }, { P_REV_4, KNOB, "" },
                          { P_REV_5, KNOB, "" }, { P_REV_TYPE, CYCLE, "TYPE" } }, 3, FP_REV, true } },
          { { P_DLY_1, P_DLY_2, P_DLY_3, P_DLY_4 }, { P_DLY_5, -1, -1, -1 }, { P_REV_1, P_REV_2, P_REV_3, P_REV_4 }, { P_REV_5, -1, -1, -1 } } },
        { "ARP", 3, 0, {
            { "ARPEGGIATOR", { { P_ARP_PROB, KNOB, "PROB" }, { P_ARP_SWING, KNOB, "SWING" }, { P_ARP_GATE, KNOB, "GATE" },
                               { P_ARP_ON, TOGGLE, "ARP" }, { P_ARP_MODE, CYCLE, "MODE" }, { P_ARP_DIV, CYCLE, "DIV" } }, 3, -1, true },
            { "SEQUENCER", { { P_SEQ_STEPS, KNOB, "STEPS" }, { P_SEQ_PROB, KNOB, "PROB" }, { P_SEQ_SWING, KNOB, "SWING" },
                             { P_SEQ_GATE, KNOB, "GATE" }, { P_SEQ_ON, TOGGLE, "SEQ" }, { P_SEQ_DIV, CYCLE, "DIV" } }, 2, -1, true },
            { "CLOCK", { { P_BPM, KNOB, "BPM" } }, 1 } },
          { { P_ARP_PROB, P_ARP_SWING, P_ARP_GATE, -1 }, { P_SEQ_STEPS, P_SEQ_PROB, P_SEQ_SWING, P_SEQ_GATE }, { P_BPM, -1, -1, -1 } } },
        { "MENU", 4, 0, {
            { "VOICE", { { P_VCO1_TUNE, KNOB, "VCO1 TUNE" }, { P_PB_RANGE, KNOB, "BEND RANGE" }, { P_AMP_VEL, KNOB, "AMP VEL" },
                         { P_INSTAB, KNOB, "INSTABILITY" }, { P_PLAY_MODE, CYCLE, "PLAY MODE" }, { P_LEGATO, TOGGLE, "LEGATO" },
                         { P_GLIDE_AUTO, CYCLE, "GLIDE" } }, 2 },
            { "ENGINE", { { P_VOICES, CYCLE, "VOICES" }, { P_QUALITY, RADIO, "QUALITY" } } },
            { "OUTPUT", { { P_LEVEL, KNOB, "PRESET LEVEL" }, { P_DRIVE, CYCLE, "DRIVE" }, { P_INIT, PRESS, "INIT" } }, 1 } },
          { { P_VCO1_TUNE, P_PB_RANGE, P_AMP_VEL, P_INSTAB }, { P_LEVEL, -1, -1, -1 } } },
    };
}

/* ------------------------------------------------------------------------------ the values --- */
int V[NPARAM + 3];
int &val(int p) { return V[p == P_VOICES ? NPARAM : p == P_QUALITY ? NPARAM + 1 : p == P_INIT ? NPARAM + 2 : p]; }
int lo(int p) { return p < 0 ? 0 : PARAMS[p].lo; }
int hi(int p) { return p < 0 ? 1 : PARAMS[p].hi; }
bool listed(int p) { return p < 0 || PARAMS[p].kind == K_CHOICE || PARAMS[p].kind == K_ONOFF; }
int steps(int p) { return hi(p) - lo(p) + 1; }
int fxPageOf(int p) { return p < P_MOD_TYPE ? FP_DIST : p < P_DLY_TYPE ? FP_MOD : p < P_REV_TYPE ? FP_DELAY : FP_REV; }
bool bipolar(int p)
{
    if (p < 0) return false;
    if (PARAMS[p].kind == K_FX) { int pg = fxPageOf(p); return fxSliderBipolar(pg, V[fxTypeParam(pg)], p - fxTypeParam(pg) - 1); }
    return PARAMS[p].kind == K_BIP || PARAMS[p].lo < 0;
}
juce::String vtext(int p, int v)
{
    if (p == P_VOICES) return v ? "8" : "6";
    if (p == P_QUALITY) return v ? "HIGH" : "ECO";
    if (p < 0) return v ? "ON" : "OFF";
    char t[64];
    paramText(p, v, t, (int)sizeof t);
    return juce::String(t).toUpperCase();
}
juce::uint32 seedOf(int p, int salt) { return (juce::uint32)(p * 2654435761u) ^ (juce::uint32)(salt * 40503u); }

/* --------------------------------------------------------------------------- the geometry --- */
constexpr float KW = 78.0f, FW = 54.0f, BCOL = 132.0f, CELL_H = 60.0f, GROUP_GAP = 14.0f, GROUP_LABEL = 16.0f;
constexpr float FADER_Y = 104.0f, FADER_LEN = 206.0f, CAP = 38.0f;

struct Item {
    enum IK { IKNOB, IFADER, ITOGGLE, IRADIO, ICYCLE, IPRESS } k;
    int p, choice = 0;
    juce::String label;
    Rectangle<float> r;                  /* knob: its cap (the pointer's room); fader: the cap's travel and width; a key */
    float d = 56.0f, cx = 0;
};
struct Txt { juce::Point<float> c; juce::String s; float h; };
struct Sect { Rectangle<float> r; juce::String title; };
struct Lamp { int typeParam, page, slider; juce::Point<float> c; };   /* an effect knob's legend, by algorithm */
struct Layout { std::vector<Item> items; std::vector<Sect> secs; std::vector<Txt> texts; std::vector<Lamp> lamps; };

/* a section's width: its knobs' and sliders' columns (they grow with the room) and its keys' column (fixed) */
float flexWidth(const Sec &s)
{
    int nk = 0, nf = 0;
    for (auto &c : s.c) { if (c.k == KNOB) nk++; else if (c.k == FADER) nf++; }
    return (float)nf * FW + (float)(nk ? juce::jmin(s.cols, nk) : 0) * KW;
}
float fixedWidth(const Sec &s)
{
    bool keys = false;
    for (auto &c : s.c) keys |= c.k != KNOB && c.k != FADER;
    return (keys && !s.keysTop ? BCOL : 0.0f) + 24.0f;
}

Layout layout(const Page &pg)
{
    Layout L;
    /* the whole width: the knobs' and sliders' columns take what the keys leave (room for fingers) */
    float flex = 0, fixed = 0;
    for (auto &s : pg.s) { flex += flexWidth(s); fixed += fixedWidth(s); }
    const float gap = 10.0f, avail = W - 20.0f - gap * (float)(pg.s.size() - 1);
    float grow = flex > 0 ? juce::jmax(0.85f, (avail - fixed) / flex) : 1.0f;
    float spare = juce::jmax(0.0f, avail - fixed - flex * grow);
    float x = 10.0f + spare * 0.5f;
    const float ptop = 10.0f, pbot = H - 26.0f, top = ptop + 46.0f, bottom = pbot - 10.0f;
    for (auto &s : pg.s) {
        float w = flexWidth(s) * grow + fixedWidth(s);
        L.secs.push_back({ { x, ptop, w, pbot - ptop }, s.title });
        float cx = x + 12.0f;
        std::vector<const Ctl *> kn, bt;
        for (auto &c : s.c) {
            if (c.k == FADER) {
                Item it{ Item::IFADER, c.p };
                it.cx = cx + FW * grow * 0.5f;
                it.r = { it.cx - 30.0f, FADER_Y - 32.0f, 60.0f, FADER_LEN + 64.0f };
                L.items.push_back(it);
                L.texts.push_back({ { it.cx, FADER_Y - 46.0f }, c.label, 13.0f });
                cx += FW * grow;
            } else if (c.k == KNOB) kn.push_back(&c);
            else bt.push_back(&c);
        }
        if (!kn.empty()) {
            int cols = juce::jmin(s.cols, (int)kn.size()), rows = ((int)kn.size() + cols - 1) / cols;
            /* the knobs as large as their cell allows (on a 7" screen a finger needs ~1 cm): the rows spread over the
             * whole height, the columns over the section's width */
            const float ktop = s.keysTop ? top + (s.fxPage >= 0 ? 52.0f : 60.0f) : top;
            float kw = KW * grow, cellH = (bottom - ktop) / (float)rows;
            float d = juce::jlimit(50.0f, 100.0f, juce::jmin(kw * 0.9f, (cellH - 22.0f) / 1.15f));
            float y0 = ktop + (cellH - (d + 24.0f + shadowMargin(d) * 0.5f)) * 0.5f;
            for (size_t i = 0; i < kn.size(); i++) {
                int col = (int)i % cols, row = (int)i / cols;
                int inRow = row == rows - 1 ? (int)kn.size() - row * cols : cols;
                float rowX = cx + (float)(cols - inRow) * kw * 0.5f;
                float kx = rowX + kw * ((float)col + 0.5f), ky = y0 + cellH * (float)row + 24.0f + d * 0.5f;
                Item it{ Item::IKNOB, kn[i]->p };
                it.d = d;
                it.r = Rectangle<float>(d, d).withCentre({ kx, ky });
                L.items.push_back(it);
                juce::Point<float> lc(kx, ky - d * 0.5f - 15.0f);
                if (s.fxPage >= 0) L.lamps.push_back({ fxTypeParam(s.fxPage), s.fxPage, kn[i]->p - fxTypeParam(s.fxPage) - 1, lc });
                else L.texts.push_back({ lc, kn[i]->label, 12.0f });
            }
            cx += (float)cols * kw;
        }
        if (!bt.empty() && s.keysTop) {   /* a row of keys under the title (a choice of up to four: a key each), the knobs below */
            std::vector<Item> row;
            for (auto *c : bt) {
                if (c->k == RADIO && steps(c->p) <= 4) {
                    for (int k = 0; k < steps(c->p); k++) {
                        Item it{ Item::IRADIO, c->p, k };
                        it.label = vtext(c->p, lo(c->p) + k);
                        row.push_back(it);
                    }
                    continue;
                }
                Item it{ c->k == TOGGLE ? Item::ITOGGLE : c->k == PRESS ? Item::IPRESS : Item::ICYCLE, c->p };
                it.label = c->label;
                row.push_back(it);
            }
            float n = (float)row.size(), room = w - 28.0f;
            float bw = juce::jmin(BCOL - 6.0f, (room - 8.0f * (n - 1.0f)) / n), total = bw * n + 8.0f * (n - 1.0f);
            float bx = s.fxPage >= 0 ? x + w - 14.0f - total : x + (w - total) * 0.5f, by = s.fxPage >= 0 ? ptop + 4.0f : top - 10.0f;
            for (auto &it : row) {
                it.r = { bx, by, bw, 48.0f };
                L.items.push_back(it);
                bx += bw + 8.0f;
            }
        } else if (!bt.empty()) {
            float bw = BCOL - 6.0f;
            float bx = bt.size() == s.c.size() ? x + (w - bw) * 0.5f : (cx + x + w - bw) * 0.5f;
            int cells = 0;
            float extra = 0;
            for (size_t i = 0; i < bt.size(); i++) {
                bool radio = bt[i]->k == RADIO && steps(bt[i]->p) <= 4;
                cells += radio ? steps(bt[i]->p) : 1;
                if (radio || bt[i]->k == CYCLE) extra += GROUP_LABEL;
                if (i) extra += GROUP_GAP;
            }
            float pitch = juce::jmin(CELL_H + 8.0f, (bottom - top - extra) / (float)juce::jmax(1, cells));
            float by = top + (bottom - top - (pitch * (float)cells + extra)) * 0.5f;
            bool first = true;
            for (auto *c : bt) {
                if (!first) by += GROUP_GAP;
                first = false;
                bool radio = c->k == RADIO && steps(c->p) <= 4;
                if (radio || c->k == CYCLE) { L.texts.push_back({ { bx + bw * 0.5f, by + 6.0f }, c->label, 10.5f }); by += GROUP_LABEL; }
                if (radio) {
                    for (int k = 0; k < steps(c->p); k++) {
                        Item it{ Item::IRADIO, c->p, k };
                        it.label = vtext(c->p, lo(c->p) + k);
                        it.r = { bx, by, bw, pitch - 4.0f };
                        L.items.push_back(it);
                        by += pitch;
                    }
                    continue;
                }
                Item it{ c->k == TOGGLE ? Item::ITOGGLE : c->k == PRESS ? Item::IPRESS : Item::ICYCLE, c->p };
                it.label = c->label;
                it.r = { bx, by, bw, pitch - 4.0f };
                L.items.push_back(it);
                by += pitch;
            }
        }
        x += w + gap;
    }
    return L;
}

/* --------------------------------------------------------------------------------- the looks --- */
float posOf(int p) { return (float)(val(p) - lo(p)) / (float)juce::jmax(1, hi(p) - lo(p)); }
float faderY(const Item &it) { return FADER_Y + FADER_LEN * (1.0f - posOf(it.p)); }

/* a domed key (the VST's, larger), its text on it; lit: its red light through the dome */
void key(juce::Graphics &g, Rectangle<float> r, bool lit, const juce::String &text, juce::uint32 seed)
{
    auto k = r.reduced(9.0f, 7.0f);
    auto img = renderKey(k.getWidth(), k.getHeight(), seed, S * 2.0f, lit);
    float iw = (float)img.getWidth() / (S * 2.0f), ih = (float)img.getHeight() / (S * 2.0f);
    {
        juce::Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(r.toNearestInt());
        g.setOpacity(1.0f);
        g.drawImage(img, Rectangle<float>(iw, ih).withCentre(k.getCentre()), juce::RectanglePlacement::stretchToFit);
    }
    /* the text always on the key: smaller when it would run over its edges */
    float th = juce::jmin(13.0f, k.getHeight() * 0.42f);
    while (th > 7.0f && legendWidth(text, th, Face::bold, 0.06f) > k.getWidth() - 14.0f) th -= 0.5f;
    g.setColour(juce::Colours::black.withAlpha(0.7f));
    drawLegend(g, text, k.getCentre().translated(0.6f, 0.8f), th, Face::bold, 0.06f);
    g.setColour(lit ? Colour(0xfffff3ea) : col::legend.withAlpha(0.9f));
    drawLegend(g, text, k.getCentre(), th, Face::bold, 0.06f);
}

/* the knob's pointer: an orange line on the black cap, lit from inside, its glow round it (the VST's) */
void pointer(juce::Graphics &g, Rectangle<float> r, float pos, juce::uint32 seed)
{
    const juce::Point<float> c = r.getCentre();
    const float d = r.getWidth(), R = d * 0.5f, paint_ = 0.82f + 0.14f * (0.5f + 0.5f * jitter(seed, 4));
    float a = -2.42f + pos * 4.84f + jitter(seed, 3) * 0.035f;
    auto p0 = c.getPointOnCircumference(R * 0.26f, a), p1 = c.getPointOnCircumference(R * 0.56f, a);
    float lw = juce::jmax(1.5f, d * 0.05f);
    g.setColour(Colour::fromFloatRGBA(1.0f, 0.45f, 0.08f, 0.25f * paint_));
    g.drawLine(juce::Line<float>(p0, p1), lw * 2.6f);
    g.setColour(Colour::fromFloatRGBA(1.0f, 0.55f + 0.1f * paint_, 0.15f, 1.0f));
    g.drawLine(juce::Line<float>(p0, p1), lw);
}

void drawItem(juce::Graphics &g, const Item &it)
{
    switch (it.k) {
    case Item::IKNOB: pointer(g, it.r, posOf(it.p), seedOf(it.p, 1)); break;
    case Item::IFADER: {
        auto cap = renderFaderCap(CAP, seedOf(it.p, 2), S * 2.0f);
        float full = (float)cap.getWidth() / (S * 2.0f);
        juce::Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(it.r.toNearestInt());
        g.setOpacity(1.0f);
        g.drawImage(cap, Rectangle<float>(full, full).withCentre({ it.cx, faderY(it) }), juce::RectanglePlacement::stretchToFit);
        break;
    }
    case Item::ITOGGLE: key(g, it.r, val(it.p) > 0, it.label, seedOf(it.p, 3)); break;
    case Item::IPRESS: key(g, it.r, val(it.p) > 0, it.label, seedOf(it.p, 3)); break;
    case Item::IRADIO: key(g, it.r, val(it.p) - lo(it.p) == it.choice, it.label, seedOf(it.p, it.choice)); break;
    case Item::ICYCLE: key(g, it.r, false, vtext(it.p, val(it.p)), seedOf(it.p, 5)); break;
    }
}

/* a section's title: white italic, three orange speed stripes before it (the VST's) */
void title(juce::Graphics &g, const juce::String &t, float x, float y)
{
    g.setColour(col::accent);
    for (int k = 0; k < 3; k++) {
        juce::Path st;
        float x0 = x - 18.0f + (float)k * 5.0f;
        st.addQuadrilateral(x0 + 3.5f, y - 7.0f, x0 + 6.0f, y - 7.0f, x0 + 2.5f, y + 7.0f, x0, y + 7.0f);
        g.fillPath(st);
    }
    g.setColour(col::legend);
    drawLegendLeft(g, t, { x + 4.0f, y }, 14.0f, Face::heavy, 0.06f);
}

juce::Image background(const Layout &L, int pageNo)
{
    juce::Image bg(juce::Image::ARGB, TW, TH, true);
    juce::Graphics g(bg);
    std::vector<juce::Point<float>> hot = { { 120.0f + 50.0f * (float)pageNo, 300.0f }, { 600.0f, 150.0f } };
    auto face = renderPanelFace(std::ceil(W), std::ceil(H), S, hot);
    g.drawImage(face, Rectangle<float>(0, 0, (float)TW, (float)TH), juce::RectanglePlacement::stretchToFit);
    g.addTransform(juce::AffineTransform::scale(S));
    for (size_t i = 0; i < L.secs.size(); i++) {
        auto &s = L.secs[i];
        title(g, s.title, s.r.getX() + 26.0f, s.r.getY() + 16.0f);
        if (i) {                         /* a fine line between the sections */
            g.setColour(col::legend.withAlpha(0.3f));
            g.fillRect(s.r.getX() - 5.75f, s.r.getY() + 4.0f, 1.5f, s.r.getHeight() - 8.0f);
        }
    }
    for (auto &t : L.texts) { g.setColour(col::legend); drawLegend(g, t.s, t.c, t.h, Face::bold, 0.06f); }
    for (auto &it : L.items) {
        if (it.k == Item::IKNOB) {       /* the knob's body (its pointer is the control's) */
            float m = shadowMargin(it.d);
            auto body = renderKnob(it.d, 0, seedOf(it.p, 1), S * 2.0f);
            g.setOpacity(1.0f);          /* (a picture takes the colour's alpha: the line before it was 30 %) */
            g.drawImage(body, it.r.expanded(m), juce::RectanglePlacement::stretchToFit);
        } else if (it.k == Item::IFADER) {
            drawSlot(g, it.cx, FADER_Y, FADER_Y + FADER_LEN);
            drawRungs(g, it.cx - 22.0f, it.cx - 13.0f, FADER_Y, FADER_Y + FADER_LEN, 11);
        }
    }
    g.setColour(col::legend.withAlpha(0.85f));
    drawLegendLeft(g, "HARTERMIST", { 16.0f, H - 13.0f }, 12.0f, Face::heavy, 0.08f);
    drawTag(g, Rectangle<float>(W - 150.0f, H - 20.0f, 136.0f, 14.0f));
    drawDust(g, Rectangle<float>(0, 0, W, H), 60, 0x5D0u + (juce::uint32)pageNo, S);
    return bg;
}
/* an effect knob's legend for an algorithm (on the panel's black, so it covers the other algorithms' names) */
juce::Image lampImage(const juce::Image &bg, const Lamp &l, int type, Rectangle<int> R)
{
    juce::Image im(juce::Image::ARGB, R.getWidth(), R.getHeight(), true);
    juce::Graphics g(im);
    g.drawImageAt(bg.getClippedImage(R), 0, 0);
    g.addTransform(juce::AffineTransform::scale(S).translated((float)-R.getX(), (float)-R.getY()));
    g.setColour(col::legend);
    drawLegend(g, juce::String(fxSliderName(l.page, type, l.slider)).toUpperCase(), l.c, 12.0f, Face::bold, 0.06f);
    return im;
}

/* ---------------------------------------------------------------------------- cutting a page up --- */
Rectangle<int> toMpc(Rectangle<float> r)
{
    int x0 = juce::jlimit(0, TW, (int)std::lround(r.getX() * S)), y0 = juce::jlimit(0, TH, (int)std::lround(r.getY() * S));
    int x1 = juce::jlimit(0, TW, (int)std::lround(r.getRight() * S)), y1 = juce::jlimit(0, TH, (int)std::lround(r.getBottom() * S));
    return { x0, y0, x1 - x0, y1 - y0 };
}
juce::Image piece(const juce::Image &bg, const Item &it, Rectangle<int> R)
{
    juce::Image im(juce::Image::ARGB, R.getWidth(), R.getHeight(), true);
    juce::Graphics g(im);
    g.drawImageAt(bg.getClippedImage(R), 0, 0);
    g.reduceClipRegion(0, 0, R.getWidth(), R.getHeight());
    g.addTransform(juce::AffineTransform::scale(S).translated((float)-R.getX(), (float)-R.getY()));
    drawItem(g, it);
    return im;
}
bool writePng(const juce::Image &img, const juce::File &f)
{
    f.deleteFile();
    juce::FileOutputStream out(f);
    return out.openedOk() && juce::PNGImageFormat().writeImageToStream(img, out);
}
juce::var rectVar(Rectangle<int> r) { return juce::Array<juce::var>{ r.getX(), r.getY(), r.getWidth(), r.getHeight() }; }
int framesOf(int p, int h)
{
    int most = juce::jmax(2, juce::jmin(128, 9800 / juce::jmax(1, h)));
    return juce::jmin(steps(p), most);
}

juce::var cutPage(const Page &pg, int pageNo, const juce::File &dir)
{
    Layout L = layout(pg);
    juce::String name = juce::String(pg.name).toLowerCase();
    juce::Image bg = background(L, pageNo);
    int n = 0;
    auto save = [&](const juce::Image &img, const juce::String &what) {
        juce::String f = name + "_" + juce::String(n++).paddedLeft('0', 3) + "_" + what + ".png";
        writePng(img, dir.getChildFile(f));
        return f;
    };
    juce::String bgName = name + "_panel.png";
    writePng(bg, dir.getChildFile(bgName));
    juce::Array<juce::var> list;
    std::vector<bool> radioDone(L.items.size(), false);
    for (size_t i = 0; i < L.items.size(); i++) {
        auto it = L.items[i];
        int p = it.p, mpc = mpcIndex(p);
        int keep = val(p);
        auto *o = new juce::DynamicObject();
        o->setProperty("mpc", mpc);
        juce::Array<juce::var> names;
        if (listed(p))
            for (int v = lo(p); v <= hi(p); v++) names.add(vtext(p, v));
        o->setProperty("names", names);
        auto R = toMpc(it.r);
        if (it.k == Item::IKNOB || it.k == Item::IFADER) {
            int frames = framesOf(p, R.getHeight());
            juce::Image strip(juce::Image::ARGB, R.getWidth(), R.getHeight() * frames, true);
            {
                juce::Graphics g(strip);
                for (int f = 0; f < frames; f++) {
                    float t = (float)f / (float)(frames - 1);
                    val(p) = lo(p) + (int)std::lround(t * (float)(hi(p) - lo(p)));
                    g.drawImageAt(piece(bg, it, R), 0, f * R.getHeight());
                }
            }
            o->setProperty("kind", "knob");
            o->setProperty("fader", it.k == Item::IFADER);
            o->setProperty("bipolar", bipolar(p));
            o->setProperty("steps", listed(p) ? steps(p) : 128);
            o->setProperty("frames", frames);
            o->setProperty("rect", rectVar(R));
            o->setProperty("strip", save(strip, (it.k == Item::IFADER ? "fader_p" : "knob_p") + juce::String(mpc)));
        } else if (it.k == Item::IRADIO) {
            if (radioDone[i]) { delete o; continue; }
            o->setProperty("kind", "leds");
            o->setProperty("steps", steps(p));
            juce::Array<juce::var> rows;
            for (size_t j = i; j < L.items.size(); j++) {
                auto &jt = L.items[j];
                if (jt.k != Item::IRADIO || jt.p != p) continue;
                radioDone[j] = true;
                auto RJ = toMpc(jt.r);
                auto *ro = new juce::DynamicObject();
                ro->setProperty("rect", rectVar(RJ));
                val(p) = lo(p) + jt.choice;
                ro->setProperty("on", save(piece(bg, jt, RJ), "radio_p" + juce::String(mpc) + "_" + juce::String(jt.choice) + "_on"));
                val(p) = lo(p) + (jt.choice + 1) % steps(p);
                ro->setProperty("off", save(piece(bg, jt, RJ), "radio_p" + juce::String(mpc) + "_" + juce::String(jt.choice) + "_off"));
                rows.add(juce::var(ro));
            }
            o->setProperty("rows", rows);
        } else {
            int st = it.k == Item::ICYCLE ? steps(p) : 2;
            o->setProperty("kind", "button");
            o->setProperty("steps", st);
            o->setProperty("rect", rectVar(R));
            juce::Array<juce::var> rs;
            for (int v = 0; v < st; v++) {
                val(p) = lo(p) + v;
                auto *ro = new juce::DynamicObject();
                ro->setProperty("a", v);
                ro->setProperty("b", v);
                ro->setProperty("next", (v + 1) % st);
                ro->setProperty("image", save(piece(bg, it, R), "button_p" + juce::String(mpc) + "_" + juce::String(v)));
                rs.add(juce::var(ro));
            }
            o->setProperty("ranges", rs);
        }
        val(p) = keep;
        list.add(juce::var(o));
    }
    /* the effect knobs' legends: for each algorithm a picture of all of them, shown while it is chosen */
    std::vector<int> typeParams;
    for (auto &l : L.lamps) if (std::find(typeParams.begin(), typeParams.end(), l.typeParam) == typeParams.end()) typeParams.push_back(l.typeParam);
    for (int tp : typeParams) {
        juce::Array<juce::var> rows;
        for (auto &l : L.lamps) {
            if (l.typeParam != tp) continue;
            auto R = toMpc(Rectangle<float>(KW - 4.0f, 16.0f).withCentre(l.c));
            for (int type = 0; type < steps(tp); type++) {
                auto *ro = new juce::DynamicObject();
                ro->setProperty("rect", rectVar(R));
                ro->setProperty("a", type);
                ro->setProperty("image", save(lampImage(bg, l, type, R), "legend_p" + juce::String(mpcIndex(tp)) + "_" + juce::String(l.slider) + "_" + juce::String(type)));
                rows.add(juce::var(ro));
            }
        }
        auto *o = new juce::DynamicObject();
        o->setProperty("mpc", mpcIndex(tp));
        o->setProperty("names", juce::Array<juce::var>());
        o->setProperty("kind", "lamps");
        o->setProperty("steps", steps(tp));
        o->setProperty("rows", rows);
        list.add(juce::var(o));
    }
    auto *po = new juce::DynamicObject();
    po->setProperty("name", juce::String(pg.name));
    po->setProperty("key", pg.key);
    po->setProperty("sub", pg.sub);
    po->setProperty("background", bgName);
    po->setProperty("controls", list);
    juce::Array<juce::var> q;
    for (auto &grp : pg.q) {
        juce::Array<juce::var> gi;
        for (int p : grp) gi.add(p == -1 ? -1 : mpcIndex(p));
        q.add(gi);
    }
    po->setProperty("qlinks", q);
    std::printf("%-6s %d controls, %d pictures\n", pg.name, list.size(), n + 1);
    return juce::var(po);
}

void drawKeys(juce::Graphics &g, const Page &pg, float y)
{
    g.setColour(Colour(0xff0b0b0c)); g.fillRect(0.0f, y, (float)TW, 72.0f);
    float kw = (float)TW / 6.0f;
    for (int k = 0; k < 6; k++) {
        if (juce::String(KEYS[k]).isEmpty()) continue;
        Rectangle<float> r(kw * (float)k + 6, y + 10, kw - 12, 52);
        bool on = k == pg.key;
        g.setColour(on ? Colour(0xffff5b2e) : Colour(0xff26272b)); g.fillRoundedRectangle(r, 6.0f);
        juce::String t = on && pg.sub ? SUBS[k] : KEYS[k];
        g.setColour(on ? Colour(0xff1a0a05) : Colour(0xffc9cacc)); g.setFont(font(Face::bold, 21.0f));
        g.drawText(t, r.withTrimmedBottom(14), juce::Justification::centred);
        if (juce::String(SUBS[k]).isNotEmpty()) {
            juce::String alt = juce::String::fromUTF8("2\xc3\x97: ") + (on && pg.sub ? KEYS[k] : SUBS[k]);
            g.setColour(on ? Colour(0xff4a1a0a) : Colour(0xff8c8e92)); g.setFont(font(Face::label, 14.0f));
            g.drawText(alt, r.withTrimmedTop(30), juce::Justification::centred);
        }
    }
}
} // namespace

int main(int argc, char **argv)
{
    if (argc < 2) {
        std::fprintf(stderr, "usage: hartermist_skin_render <out folder> [--preview] [factory sound]\n");
        return 2;
    }
    juce::ScopedJuceInitialiser_GUI init;
    juce::SharedResourcePointer<UiResources> res;
    juce::File dir = juce::File::getCurrentWorkingDirectory().getChildFile(argv[1]);
    dir.createDirectory();
    bool preview = argc > 2 && juce::String(argv[2]) == "--preview";
    int prog = argc > (preview ? 3 : 2) ? atoi(argv[preview ? 3 : 2]) : 0;
    const Program &pr = factory(prog);
    for (int p = 0; p < NPARAM; p++) V[p] = pr.p[p];
    V[NPARAM] = 1; V[NPARAM + 1] = 0; V[NPARAM + 2] = 0;
    auto all = pages();
    if (preview) {
        int i = 0;
        for (auto &pg : all) {
            Layout L = layout(pg);
            juce::Image img(juce::Image::ARGB, TW, TH + 72, true);
            juce::Graphics g(img);
            g.drawImageAt(background(L, i), 0, 0);
            {
                juce::Graphics::ScopedSaveState ss(g);
                g.addTransform(juce::AffineTransform::scale(S));
                for (auto &it : L.items) drawItem(g, it);
                for (auto &l : L.lamps) {
                    g.setColour(col::legend);
                    drawLegend(g, juce::String(fxSliderName(l.page, V[l.typeParam], l.slider)).toUpperCase(), l.c, 12.0f, Face::bold, 0.06f);
                }
            }
            drawKeys(g, pg, (float)TH);
            writePng(img, dir.getChildFile(juce::String(++i) + "-" + pg.name + ".png"));
        }
        return 0;
    }
    juce::Array<juce::var> list;
    int i = 0;
    for (auto &pg : all) list.add(cutPage(pg, i++, dir));
    auto *root = new juce::DynamicObject();
    root->setProperty("pages", list);
    juce::Array<juce::var> prog16;
    for (int p : std::initializer_list<int>{ P_CUT, P_RES, P_F_ENV, P_FFM, P_WAVE, P_PW, P_DTN, P_VCOMIX,
                                             P_FE_A, P_FE_D, P_AE_A, P_AE_R, P_L1_RATE, P_L1_VCF, P_GLD, P_LEVEL })
        prog16.add(mpcIndex(p));
    root->setProperty("program", prog16);
    dir.getChildFile("manifest.json").replaceWithText(juce::JSON::toString(juce::var(root)));
    return 0;
}
