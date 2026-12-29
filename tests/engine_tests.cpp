/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HARTERMIST) */
/* The engine's tests: every program at three rates (sound, no NaN, a sane level, silence after), the oscillators in
 * tune, the filter singing in tune at full tracking (and never with NO OSC), every effect algorithm at its extremes,
 * the five play modes, the arpeggiator, the sequencer (recorded and played), MPE's per-note bend, the matrix, any
 * buffer size. Exit code: the failures. */
#include "Engine.h"
#include "Presets.h"
#include "stereo_check.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace hm;

static int fails = 0;
#define CHECK(c, ...)                                                                                                  \
    do {                                                                                                               \
        if (!(c)) {                                                                                                    \
            fails++;                                                                                                   \
            std::printf("FAIL: " __VA_ARGS__);                                                                          \
            std::printf("\n");                                                                                         \
        }                                                                                                              \
    } while (0)

struct Out {
    std::vector<float> L, R;
    float peak(size_t a, size_t b) const
    {
        float p = 0.0f;
        for (size_t i = a; i < b && i < L.size(); i++)
            p = std::max(p, std::max(std::fabs(L[i]), std::fabs(R[i])));
        return p;
    }
    float rms(size_t a, size_t b) const
    {
        double s = 0.0;
        size_t n = 0;
        for (size_t i = a; i < b && i < L.size(); i++, n++)
            s += 0.5 * ((double)L[i] * L[i] + (double)R[i] * R[i]);
        return n ? (float)std::sqrt(s / (double)n) : 0.0f;
    }
    bool finite() const
    {
        for (size_t i = 0; i < L.size(); i++)
            if (!std::isfinite(L[i]) || !std::isfinite(R[i]))
                return false;
        return true;
    }
};

static void render(Engine &e, Out &o, int n, int block = 256)
{
    size_t at = o.L.size();
    o.L.resize(at + (size_t)n);
    o.R.resize(at + (size_t)n);
    for (int i = 0; i < n; i += block) {
        int k = std::min(block, n - i);
        e.render(o.L.data() + at + i, o.R.data() + at + i, k);
    }
}

static float freqOf(const std::vector<float> &x, size_t a, size_t b, float sr)
{
    long first = -1, last = -1, n = 0;
    for (size_t i = a + 1; i < b; i++)
        if (x[i - 1] < 0.0f && x[i] >= 0.0f) {
            if (first < 0)
                first = (long)i;
            last = (long)i;
            n++;
        }
    return n > 1 ? (float)(n - 1) * sr / (float)(last - first) : 0.0f;
}

static void testPrograms()
{
    for (float sr : {44100.0f, 48000.0f, 96000.0f})
        for (int i = 0; i < numLegacy(); i++) {
            Program p = legacy(i);
            Engine e;
            e.prepare(sr);
            e.setProgram(p);
            if (p.p[P_SEQ_ON])
                e.play();
            Out o;
            e.noteOn(1, 48, 0.8f);
            e.noteOn(1, 55, 0.8f);
            e.noteOn(1, 60, 0.8f);
            render(e, o, (int)(sr * 2.0f));
            e.noteOff(1, 48);
            e.noteOff(1, 55);
            e.noteOff(1, 60);
            if (p.p[P_SEQ_ON])
                e.stopTwice();
            render(e, o, (int)(sr * (sr == 48000.0f ? 12.0f : 0.5f)), 333);
            size_t s2 = (size_t)(sr * 2.0f);
            float pk = o.peak(0, s2), r = o.rms(0, s2), tail = o.peak(o.L.size() - (size_t)(sr * 0.5f), o.L.size());
            CHECK(o.finite(), "%s at %.0f: not finite", p.name, sr);
            CHECK(pk > 0.05f && pk < 1.3f, "%s at %.0f: peak %.3f", p.name, sr, pk);
            CHECK(r > 0.01f, "%s at %.0f: rms %.4f", p.name, sr, r);
            if (sr == 48000.0f)
                CHECK(tail < 0.02f, "%s: still %.4f after 12 s (a note stuck?)", p.name, tail);
            if (sr == 48000.0f)
                std::printf("  %-22s peak %.2f rms %.3f\n", p.name, pk, r);
        }
}

static void testTuning()
{
    Program p;
    programInit(p);
    p.p[P_INSTAB] = 0;
    for (int note : {36, 60, 84}) {
        Engine e;
        e.prepare(48000.0);
        e.setProgram(p);
        e.noteOn(1, note, 0.9f);
        Out o;
        render(e, o, 48000);
        float f = freqOf(o.L, 24000, 48000, 48000.0f), want = 440.0f * std::exp2((float)(note - 69) / 12.0f);
        CHECK(std::fabs(f / want - 1.0f) < 0.006f, "osc at %d: %.2f Hz, want %.2f", note, f, want);
    }
    /* the filter singing, VCOs silenced (PW at its top), tracking full: an octave a twelve */
    p.p[P_PW] = 1000;
    p.p[P_RES] = 1000;
    p.p[P_TRACK] = TR_FULL;
    p.p[P_CUT] = 500;
    for (int lp12 = 0; lp12 < 2; lp12++) {
        p.p[P_LP12] = (int16_t)lp12;
        float f0 = 0.0f;
        for (int note : {48, 60, 72}) {
            Engine e;
            e.prepare(48000.0);
            e.setProgram(p);
            e.noteOn(1, note, 0.9f);
            Out o;
            render(e, o, 48000);
            float f = freqOf(o.L, 24000, 48000, 48000.0f);
            CHECK(o.peak(24000, 48000) > 0.03f, "filter (%s) at %d: not singing", lp12 ? "12" : "24", note);
            if (f0 > 0.0f)
                CHECK(std::fabs(f / f0 - 2.0f) < 0.08f, "filter tracking (%s): %.1f then %.1f", lp12 ? "12" : "24", f0, f);
            f0 = f;
        }
    }
    p.p[P_DRIVE] = DR_NOOSC;
    {
        Engine e;
        e.prepare(48000.0);
        e.setProgram(p);
        e.noteOn(1, 60, 0.9f);
        Out o;
        render(e, o, 48000);
        CHECK(o.peak(24000, 48000) < 0.01f, "NO OSC: the filter sings (%.4f)", o.peak(24000, 48000));
    }
}

static void testEffects()
{
    const int TY[4] = {P_DIST_TYPE, P_MOD_TYPE, P_DLY_TYPE, P_REV_TYPE}, N[4] = {NDIST, NMOD, NDELAY, NREV};
    for (int pg = 0; pg < 4; pg++)
        for (int t = 0; t < N[pg]; t++)
            for (int var = 0; var < 3; var++) {
                Program p;
                programInit(p);
                p.p[TY[pg]] = (int16_t)t;
                for (int s = 0; s < 4; s++)
                    p.p[TY[pg] + 1 + s] = (int16_t)(var * 500);
                p.p[TY[pg] + 5] = 1000;
                Engine e;
                e.prepare(48000.0);
                e.setProgram(p);
                Out o;
                e.noteOn(1, 48, 1.0f);
                e.noteOn(1, 55, 1.0f);
                render(e, o, 48000);
                e.noteOff(1, 48);
                e.noteOff(1, 55);
                render(e, o, 96000);
                CHECK(o.finite(), "effect %d/%d (%d): not finite", pg, t, var);
                CHECK(o.peak(0, o.L.size()) < 1.6f, "effect %d/%d (%d): peak %.2f", pg, t, var, o.peak(0, o.L.size()));
            }
}

static void testPlayModes()
{
    for (int m = 0; m < NPLAYMODE; m++) {
        Program p;
        programInit(p);
        p.p[P_PLAY_MODE] = (int16_t)m;
        Engine e;
        e.prepare(48000.0);
        e.setProgram(p);
        Out o;
        e.noteOn(1, 60, 0.8f);
        e.noteOn(1, 64, 0.8f);
        render(e, o, 24000);
        int want = m == PM_POLY ? 2 : m == PM_TRI ? 4 : m == PM_DUO ? 6 : m == PM_UNISON ? 6 : 1;
        CHECK(e.voicesSounding() == want, "play mode %s: %d voices, want %d", PLAYMODE_NAME[m], e.voicesSounding(), want);
        e.noteOff(1, 60);
        e.noteOff(1, 64);
        render(e, o, 48000);
        CHECK(e.voicesSounding() == 0, "play mode %s: still sounding", PLAYMODE_NAME[m]);
    }
}

static void testEightVoices()
{
    /* 8 voices: eight notes at once in POLY; UNISON stacks all eight; TRI four pairs */
    Program p;
    programInit(p);
    for (int m : {PM_POLY, PM_UNISON, PM_TRI, PM_DUO}) {
        p.p[P_PLAY_MODE] = (int16_t)m;
        Engine e;
        e.prepare(48000.0);
        e.setVoices(8);
        e.setProgram(p);
        Out o;
        for (int k = 0; k < 8; k++)
            e.noteOn(1, 48 + 3 * k, 0.8f);
        render(e, o, 12000);
        CHECK(e.voicesSounding() == 8, "8 voices, %s: %d sounding", PLAYMODE_NAME[m], e.voicesSounding());
        CHECK(o.finite() && o.peak(0, 12000) < 1.3f, "8 voices, %s: level %.2f", PLAYMODE_NAME[m], o.peak(0, 12000));
    }
}

static void testArpSeq()
{
    {
        Program p;
        programInit(p);
        p.p[P_ARP_ON] = 1;
        p.p[P_ARP_DIV] = 11;                     /* 1/16 */
        p.p[P_AE_S] = 0;
        p.p[P_AE_D] = 300;
        Engine e;
        e.prepare(48000.0);
        e.setProgram(p);
        e.noteOn(1, 60, 0.8f);
        e.noteOn(1, 64, 0.8f);
        e.noteOn(1, 67, 0.8f);
        Out o;
        int onsets = 0;
        float prev = 0.0f;
        for (int b = 0; b < 400; b++) {          /* 2 s at 120: 16 steps */
            render(e, o, 240);
            float l = e.voiceLevel(0) + e.voiceLevel(1) + e.voiceLevel(2) + e.voiceLevel(3) + e.voiceLevel(4) + e.voiceLevel(5);
            if (l > prev + 0.3f)
                onsets++;
            prev = l;
        }
        CHECK(onsets >= 12 && onsets <= 20, "arp: %d notes in 2 s, want 16", onsets);
        CHECK(o.finite(), "arp: not finite");
    }
    {
        /* the sequencer: three steps recorded (a note, a rest, a chord), then played by the transport */
        Program p;
        programInit(p);
        p.p[P_SEQ_ON] = 1;
        p.p[P_SEQ_STEPS] = 4;
        Engine e;
        e.prepare(48000.0);
        e.setProgram(p);
        e.rec(true);
        e.noteOn(1, 60, 0.8f);
        e.noteOff(1, 60);
        e.seqRest();
        e.noteOn(1, 64, 0.8f);
        e.noteOn(1, 67, 0.8f);
        e.noteOff(1, 64);
        e.noteOff(1, 67);
        CHECK(e.recStep() == 3, "seq: recording at step %d, want 3", e.recStep());
        e.rec(false);
        const Program &q = e.program();
        CHECK(q.seq.note[0][0] == 62 && q.seq.note[1][0] == PN_REST && q.seq.note[2][1] == 69, "seq: steps not as recorded");
        Out o;
        render(e, o, 4800);
        CHECK(o.peak(0, 4800) < 1e-3f, "seq: plays with the transport stopped");
        e.play();
        render(e, o, 96000);
        CHECK(o.peak(4800, 100800) > 0.05f, "seq: silent while playing");
        e.stopTwice();
        render(e, o, 96000);
        CHECK(o.peak(o.L.size() - 4800, o.L.size()) < 1e-3f, "seq: still sounding after STOP");
    }
}

static void testMpeAndMatrix()
{
    Program p;
    programInit(p);
    p.p[P_INSTAB] = 0;
    Engine e;
    e.prepare(48000.0);
    e.setMpe(true, 48);
    e.setProgram(p);
    e.noteOn(2, 60, 0.8f);
    e.bend(2, 12.0f / 48.0f);                    /* this note an octave up */
    Out o;
    render(e, o, 48000);
    float f = freqOf(o.L, 24000, 48000, 48000.0f);
    CHECK(std::fabs(f / 523.25f - 1.0f) < 0.01f, "MPE bend: %.1f Hz, want 523.3", f);

    /* a note-off on another channel than the note-on, a note begun on two channels: no note rings on; with MPE the same
       key on two channels stays two notes */
    for (int t = 0; t < 4; t++) {
        Engine w;
        w.prepare(48000.0);
        w.setMpe(t >= 2, 48);
        w.setProgram(p);
        w.noteOn(t == 0 ? 5 : t == 3 ? 2 : 1, 60, 0.8f);
        if (t == 1 || t == 3)
            w.noteOn(t == 3 ? 3 : 2, 60, 0.8f);
        Out h, r;
        render(w, h, 24000);
        w.noteOffAny(t == 3 ? 3 : t == 2 ? 7 : 1, 60);
        render(w, r, 480000);
        const float left = r.peak(r.L.size() - 4800, r.L.size());
        CHECK(h.peak(12000, 24000) > 0.01f && (t == 3 ? left > 0.01f : left < 1e-3f), "note-off on another channel, case %d: %f", t, left);
    }

    /* the matrix: the mod wheel opening the filter */
    Program q;
    programInit(q);
    q.p[P_CUT] = curveV1(P_CUT, 200);   /* (the old knob law's 200) */
    Engine a, b;
    a.prepare(48000.0);
    b.prepare(48000.0);
    a.setProgram(q);
    q.mod[MS_MW][P_CUT] = 80;
    b.setProgram(q);
    b.modWheel(1.0f);
    a.noteOn(1, 48, 0.8f);
    b.noteOn(1, 48, 0.8f);
    Out oa, ob;
    render(a, oa, 24000);
    render(b, ob, 24000);
    CHECK(ob.rms(12000, 24000) > oa.rms(12000, 24000) * 2.0f, "matrix: the wheel did not open the filter (%.4f / %.4f)",
          ob.rms(12000, 24000), oa.rms(12000, 24000));
}

static void testVcm()
{
    /* VCM: off, the sound exactly as before; on, the voices differ - and the same voice sounds the same again */
    Program p;
    programInit(p);
    p.p[P_INSTAB] = 0;
    auto run = [&](float amount) {
        Engine e;
        e.prepare(48000.0);
        e.setProgram(p);
        e.setVcm(amount);
        for (int n : {60, 64, 67})
            e.noteOn(1, n, 0.8f);
        Out o;
        render(e, o, 24000);
        return o;
    };
    Out a = run(0.0f), b = run(1.0f), c = run(1.0f);
    double on = 0, again = 0;
    for (size_t i = 0; i < a.L.size(); i++) {
        on += std::fabs((double)a.L[i] - b.L[i]);
        again += std::fabs((double)b.L[i] - c.L[i]);
    }
    std::printf("  VCM: off vs on %.3f, on vs on again %.6f\n", on, again);
    CHECK(on > 0.5, "VCM: turning it on changed nothing");
    CHECK(again < 1e-6, "VCM: the same voice sounded different the second time");
}

static void testCc74()
{
    /* CC74 on the cutoff through the matrix: at 64 nothing moves (the knob's sound exactly), under 64 it closes, over
     * it opens; CC121's 64 again */
    Program p;
    programInit(p);
    p.p[P_CUT] = curveV1(P_CUT, 450);
    p.p[P_INSTAB] = 0;
    auto run = [&](bool route, float cc) {
        Program q = p;
        if (route)
            q.mod[MS_CC74][P_CUT] = 40;
        Engine e;
        e.prepare(48000.0);
        e.setProgram(q);
        if (cc >= 0.0f)
            e.cc74(1, cc);
        e.noteOn(1, 48, 0.8f);
        Out o;
        render(e, o, 24000);
        return o.rms(12000, 24000);
    };
    float plain = run(false, -1.0f), mid = run(true, 64.0f / 127.0f), lo = run(true, 0.0f), hi = run(true, 1.0f),
          none = run(true, -1.0f);
    CHECK(std::fabs(mid / plain - 1.0f) < 0.02f, "CC74 at 64 moves the cutoff (%.4f / %.4f)", mid, plain);
    CHECK(std::fabs(none / plain - 1.0f) < 0.02f, "CC74 unsent moves the cutoff (%.4f / %.4f)", none, plain);
    CHECK(lo < plain * 0.8f && hi > plain * 1.2f, "CC74 does not move the cutoff both ways (%.4f %.4f %.4f)", lo, plain, hi);
}

static void testBlocks()
{
    /* any buffer size: the same sound */
    Program p = legacy(0);
    Out a, b;
    for (int pass = 0; pass < 2; pass++) {
        Engine e;
        e.prepare(48000.0);
        e.setProgram(p);
        e.noteOn(1, 57, 0.7f);
        render(e, pass ? b : a, 24000, pass ? 1 : 512);
    }
    float d = 0.0f;
    for (size_t i = 0; i < a.L.size(); i++)
        d = std::max(d, std::fabs(a.L[i] - b.L[i]));
    CHECK(d < 1e-5f, "block sizes differ by %.6f", d);
}

/* BALANCE: left against right (dB, + = left louder) over single notes and triads */
static double balance(Program p)
{
    Engine e;
    e.prepare(48000.0f);
    e.setProgram(p);
    std::vector<float> L(256), R(256);
    double l = 0, r = 0;
    auto run = [&](int f) {
        for (int d = 0; d < f; d += 256) {
            e.render(L.data(), R.data(), 256);
            for (int i = 0; i < 256; i++) { l += (double)L[(size_t)i] * L[(size_t)i]; r += (double)R[(size_t)i] * R[(size_t)i]; }
        }
    };
    const int notes[8] = {60, 62, 64, 65, 67, 69, 71, 72};
    for (int n : notes) { e.noteOn(1, n, 0.8f); run(12000); e.noteOff(1, n); run(4800); }
    for (int k = 0; k < 6; k++) {
        int b = 48 + 2 * k;
        e.noteOn(1, b, 0.8f); e.noteOn(1, b + 4, 0.8f); e.noteOn(1, b + 7, 0.8f);
        run(24000);
        e.noteOff(1, b); e.noteOff(1, b + 4); e.noteOff(1, b + 7);
        run(4800);
    }
    return 10.0 * std::log10((l + 1e-12) / (r + 1e-12));
}

/* SPREAD doesn't pull to one side: every factory program at full SPREAD in each play mode (a single note used to
 * sit left, a chord leaned left and wandered across; the effects as they are, so within 1.5 dB) */
static void testBalance()
{
    for (int i = 0; i < numLegacy(); i++)
        for (int m = 0; m < NPLAYMODE; m++) {
            Program p = legacy(i);
            if (p.p[P_ARP_ON] || p.p[P_SEQ_ON] || std::strcmp(p.name, "Resonator Tone") == 0)
                continue;                        /* (Resonator Tone's two sides ring at different pitches on purpose) */
            p.p[P_SPREAD] = 127;
            p.p[P_PLAY_MODE] = (int16_t)m;
            double b = balance(p);
            CHECK(std::fabs(b) < 1.5, "balance: %s, play mode %d, SPREAD 127: %+.2f dB (+ left)", p.name, m, b);
        }
}

int main()
{
    CHECK(hm::numFactory() == 4 && std::strcmp(hm::factory(0).name, "Init Patch") == 0, "factory: INIT + 3 SIGNATURE");
    std::printf("programs (%d):\n", numLegacy());
    testPrograms();
    testTuning();
    testEffects();
    testPlayModes();
    testEightVoices();
    testArpSeq();
    testMpeAndMatrix();
    testCc74();
    testVcm();
    testBlocks();
    testBalance();
    /* the amp envelope's RELEASE all the way up: the note still sounds a second after the key (a release cut short
       was a bug in SUPER GEMEIN - this keeps it from coming back) */
    {
        Engine e;
        e.prepare(44100.0);
        Program p;
        programInit(p);
        for (int k : {P_AE_S, P_AE_R}) p.p[k] = (int16_t)PARAMS[k].hi;
        e.setProgram(p);
        std::vector<float> bl(256), br(256);
        auto go = [&](int n, double *sum) { for (int d = 0; d < n; d += 256) { int m = std::min(256, n - d); e.render(bl.data(), br.data(), m); if (sum) for (int i = 0; i < m; i++) *sum += (double)bl[i] * bl[i] + (double)br[i] * br[i]; } };
        go(4410, nullptr);
        e.noteOn(0, 60, 0.8f);
        go(22050, nullptr);
        e.noteOff(0, 60);
        go(44100, nullptr);                              /* one second after the key */
        double s2 = 0;
        go(4410, &s2);
        double rms = std::sqrt(s2 / (2 * 4410));
        std::printf("  release max: rms %.4f a second after the key\n", rms);
        CHECK(rms > 0.001, "amp RELEASE at max: silent a second after the key (%.5f)", rms);
    }
    /* a patch change while keys are held: letting go ends every note (a bug SCH1T had - Phillix, Discord). Compared
       with the same keys on the new patch alone, so a patch that rings on by design does not count */
    {
        Engine e;
        e.prepare(48000.0);
        std::vector<float> bl(256), br(256);
        auto go = [&](int n) { for (int d = 0; d < n; d += 256) e.render(bl.data(), br.data(), std::min(256, n - d)); };
        const int N = numLegacy();
        for (int k = 0; k < N; k++) {
            e.panic(); go(256);
            e.setProgram(legacy(k));
            e.noteOn(0, 60, 0.8f); e.noteOn(0, 64, 0.8f);
            go(4800);
            e.setProgram(legacy((k + 1) % N));
            go(2400);
            e.noteOff(0, 60); e.noteOff(0, 64);
            go(48000 * 12);
            int a = e.voicesSounding();
            e.panic(); go(256);
            e.setProgram(legacy((k + 1) % N));
            e.noteOn(0, 60, 0.8f); e.noteOn(0, 64, 0.8f);
            go(7200);
            e.noteOff(0, 60); e.noteOff(0, 64);
            go(48000 * 12);
            int b = e.voicesSounding();
            CHECK(a <= b, "patch %d -> %d while keys are held: %d voices still sound (%d without the change)", k, (k + 1) % N, a, b);
        }
    }
#define PSET(p, k, v) (p).p[k] = (int16_t)(v)
#define ESET(e, k, v) (e).setParam(k, v)
#define NON(n) e.noteOn(0, n, 0.9f)
#define FACTI(i) legacy(i)

    /* crackle and NaN check (as pluginval does): every parameter at random, programs and automation; a NaN fails */
    {
        uint32_t seed = 0x1234567u;
        auto rnd = [&seed](int lo, int hi) { seed = seed * 1664525u + 1013904223u; return lo + (int)((seed >> 8) % (uint32_t)(hi - lo + 1)); };
        int nanAt = -1;
        std::vector<float> L(64), R(64);
        for (int it = 0; it < 120; it++) {
            Engine e;
            e.prepare(48000.0);
            Program p = FACTI(it % numLegacy());
            if (it >= 30)
                for (int k = 0; k < NPARAM; k++) PSET(p, k, rnd(PARAMS[k].lo, PARAMS[k].hi));
            e.setProgram(p);
            NON(48); NON(55); NON(60); NON(64);
            for (int b = 0; b < 48000 / 64; b++) {
                if (b > 100 && (b % 4) == 0) { int k = rnd(0, NPARAM - 1); ESET(e, k, rnd(PARAMS[k].lo, PARAMS[k].hi)); }
                e.render(L.data(), R.data(), 64);
                for (int i = 0; i < 64; i++)
                    if ((!std::isfinite(L[i]) || !std::isfinite(R[i])) && nanAt < 0) nanAt = it;
            }
        }
        CHECK(nanAt < 0, "fuzz: NaN or infinity (run %d)", nanAt);
    }
    /* clicks: a switch while a chord sounds (a wave, the effect on/off, its type, a cutoff jump). Measured as the
       hiss of the change (the 2nd difference's energy in 1.3 ms windows) in its first 15 ms against the sound's
       usual (the brighter of before and after: a glide from one to the other is no click) - a click is a burst */
    {
        struct Ev { const char *what; int p, from, to; };
        const Ev evs[] = {
            {"DRIVE", P_DRIVE, DR_OFF, DR_HIGH}, {"DIST MIX IN", P_DIST_5, 0, 1000},
            {"WAVE", P_WAVE, 0, 1000}, {"FX ON", P_MOD_5, 0, 700}, {"FX OFF", P_MOD_5, 700, 0},
                          {"FX TYPE", P_MOD_TYPE, MT_CHORUS, MT_FLANGER}, {"CUTOFF jump", P_CUT, 1000, 500}};
        float worst = 0.0f;
        const char *worstWhat = "";
        for (const auto &ev : evs) {
            Engine e;
            e.prepare(48000.0);
            Program p = FACTI(0);
            if (ev.p == P_MOD_TYPE) PSET(p, P_MOD_5, 1);
            if (ev.p == P_MOD_5 || ev.p == P_MOD_TYPE) { PSET(p, P_MOD_5, 700); PSET(p, P_MOD_TYPE, MT_CHORUS); }
            if (ev.p == P_MOD_TYPE) PSET(p, P_MOD_TYPE, ev.from);
            PSET(p, ev.p, ev.from);
            e.setProgram(p);
            NON(48); NON(55); NON(60);
            std::vector<float> L(48000), R(48000);
            const int W = 64;
            auto hf = [&](int w) { double s = 0; for (int i = w * W + 2; i < (w + 1) * W; i++) { float a = L[i] - 2 * L[i - 1] + L[i - 2], b = R[i] - 2 * R[i - 1] + R[i - 2]; s += a * a + b * b; } return s; };
            e.render(L.data(), R.data(), 24000);
            e.render(L.data(), R.data(), 1777);    /* (off the half second: not where an echo of the first notes lands) */
            std::vector<double> before;
            for (int w = 0; w < 1777 / W; w++) before.push_back(hf(w));
            double bmax = *std::max_element(before.begin(), before.end());
            std::nth_element(before.begin(), before.begin() + before.size() / 2, before.end());
            ESET(e, ev.p, ev.to);
            e.render(L.data(), R.data(), 4800);
            double burst = 0;
            for (int w = 0; w < 720 / W + 1; w++) burst = std::max(burst, hf(w));
            std::vector<double> later;
            for (int w = 1440 / W; w < 3840 / W; w++) later.push_back(hf(w));
            double lmax = *std::max_element(later.begin(), later.end());
            std::nth_element(later.begin(), later.begin() + later.size() / 2, later.end());
            double usual = std::max({later[later.size() / 2], before[before.size() / 2], bmax / 4, lmax / 4}) + 1e-9;   /* (a sharp or driven wave has a burst every period: a click must stand out of those) */
            float ratio = (float)(burst / usual);
            std::printf("  click %-12s %.1f x\n", ev.what, ratio);
            if (ratio > worst) { worst = ratio; worstWhat = ev.what; }
        }
        std::printf("  clicks: worst %s %.1f x the sound's usual hiss\n", worstWhat, worst);
        CHECK(worst < 20.0f, "a click: %s, %.1f x the sound's usual hiss", worstWhat, worst);
    }
#undef PSET
#undef ESET
#undef NON
#undef FACTI
    /* the BBD's echoes: left and right at the same time (a late right side combs in mono), and still wide */
    {
        Delay fx;
        fx.prepare(48000.0f);
        const float v[5] = {0.7f, 0.6f, 0.3f, 1.0f, 1.0f};
        std::vector<float> eL(96000), eR(96000);
        uint32_t sd = 1;
        for (int i = 24000; i < 26400; i++)      /* 50 ms of noise, once the time has settled */
            eL[(size_t)i] = eR[(size_t)i] = 0.3f * rndF(sd);
        for (int i = 0; i < 96000; i += 16) {
            fx.set(DL_BBD, v, 120.0f, false);
            fx.process(&eL[(size_t)i], &eR[(size_t)i], 16);
        }
        const double late = rightLateMs(eL, eR, 48000, 26400, 60000);
        const StereoCheck c = stereoCheck(eL, eR, 48000, 0, 26400);
        std::printf("  echoes: right %.2f ms late, correlation %.2f\n", late, c.corr);
        CHECK(std::fabs(late) < 0.05 && c.corr > 0.4 && c.corr < 0.97, "the echoes: %.2f ms apart, correlation %.2f", late, c.corr);
    }
    {   /* VOICE LIMIT: turned down while they sound, the voices above it go; then never more than that, and never silence */
        Engine e;
        e.prepare(48000);
        e.setVoices(8);
        std::vector<float> l(512), r(512);
        auto go = [&](float sec) {
            double e2 = 0;
            const int n = (int)(sec * 48000.0f / 512.0f);
            for (int i = 0; i < n; i++) {
                e.render(l.data(), r.data(), 512);
                for (float x : l) e2 += std::isfinite(x) ? (double)x * x : 1e9;
            }
            return (float)std::sqrt(e2 / std::max(1, n * 512));
        };
        for (int k = 0; k < NV; k++) e.noteOn(0, 36 + k * 2, 0.8f);
        go(0.3f);
        const int all = e.voicesSounding();
        (e.setVoiceLimit(3), e.setVoices(8));
        go(4.0f);
        const int few = e.voicesSounding();
        std::printf("  voice limit: %d voices, 3 with the limit at 3: %d\n", all, few);
        CHECK(all > 3 && few >= 1 && few <= 3, "voice limit 3 while NV keys sound");
        for (int k = 0; k < NV; k++) e.noteOff(0, 36 + k * 2);
        for (int cap = 1; cap <= 5; cap++) {
            (e.setVoiceLimit(cap), e.setVoices(8));
            for (int k = 0; k < 9; k++) {
                e.noteOn(0, 40 + k * 3, 0.8f);
                go(0.05f);
                if (k & 1) e.noteOff(0, 40 + k * 3);
            }
            go(1.0f);
            const int most = e.voicesSounding();
            const float lvl = go(0.2f);
            CHECK(most <= std::max(cap, 1), "voice limit: more voices than it allows");
            CHECK(lvl > 0.0005f && lvl < 2.0f, "voice limit: no sound");
            for (int k = 0; k < 9; k++) e.noteOff(0, 40 + k * 3);
        }
        go(3.0f);
        (e.setVoiceLimit(NV), e.setVoices(8));
        for (int k = 0; k < NV; k++) e.noteOn(0, 36 + k * 2, 0.8f);
        go(0.3f);
        CHECK(e.voicesSounding() == all, "voice limit off again: all the voices are back");
        /* the stacks (TRI, DUO, UNISON): a key always sounds, whatever the limit */
        for (int mode : {(int)PM_TRI, (int)PM_DUO, (int)PM_UNISON})
            for (int cap = 1; cap <= 5; cap++) {
                Engine x;
                x.prepare(48000);
                x.setParam(P_PLAY_MODE, (float)mode);
                x.setVoiceLimit(cap), x.setVoices(8);
                for (int k = 0; k < 4; k++) x.noteOn(0, 45 + 5 * k, 0.8f);
                float pk = 0;
                for (int i = 0; i < 60; i++) {
                    x.render(l.data(), r.data(), 512);
                    for (float s : l) pk = std::max(pk, std::isfinite(s) ? std::fabs(s) : 99.0f);
                }
                CHECK(pk > 0.005f && pk < 2.0f && x.voicesSounding() <= std::max(cap, mode == PM_TRI ? 2 : 1), "voice limit %d, play mode %d: %d voices, peak %.3f", cap, mode, x.voicesSounding(), pk);
            }
    }
    std::printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails;
}
