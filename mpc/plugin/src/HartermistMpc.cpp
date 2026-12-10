// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2026 swtdr34mz (HARTERMIST)
//
// HARTERMIST for the MPC: the same engine as the VST3 (dsp/), hosted by the MPC Plugin SDK's framework (mpc_plugin.h).
// mpc/build.py copies the engine beside this file before the SDK builds it.
//
// Parameters (their ids never change; new ones only at the end):
//   0        PRESET LEVEL (the host nudges parameter 0 on every prepare: harmless)
//   1..      every other parameter of the program, in the engine's order (dsp/Params.h), each in its own range
//            (0..1000 for the continuous ones, as the VST3's), ids as the VST3's
//   then     VOICES (6 / 8), QUALITY (ECO / HIGH), INIT (a press: the basic program)
//
// A program brings its MOD MATRIX and its sequence with it (the factory's, as on the VST3).
// MIDI in: notes and velocity, pitch bend, channel and poly pressure, CC 1 mod wheel, CC 64 sustain, CC 74, CC 120
// all sound off, CC 121 reset controllers, CC 123 all notes off. Tempo and position: the MPC's.

#include "mpc_plugin.h"
#include "Engine.h"
#include "Presets.h"

#include <atomic>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

using namespace hm;
int mpcCount() { return numFactory() + numLegacy(); }
const Program &mpcProgram(int k) { return k < numFactory() ? factory(k) : legacy(k - numFactory()); }

namespace {

const int VOL = P_LEVEL;
inline int mpcIndex(int p) { return p == VOL ? 0 : p < VOL ? p + 1 : p; }
inline int engineIndex(int i) { return i == 0 ? VOL : i <= VOL ? i - 1 : i; }
constexpr int kVoices = NPARAM, kQuality = NPARAM + 1, kInit = NPARAM + 2, kNumParams = NPARAM + 3;

/* the MPC's names: 12 characters at most, each its own */
const char *const SHORT[NPARAM] = {
    "LFO1 Rate", "LFO1 Fade", "LFO1 > VCO", "LFO1 > VCF", "LFO1 Target", "LFO1 Wave",
    "LFO2 Rate", "LFO2 XMod", "LFO2 > Wave", "LFO2 > PW", "LFO2 Wave", "LFO Sync",
    "Sub/Noise", "VCO1/VCO2", "Wave", "VCO2 Sync", "FM Env", "VCO2 Tune", "Detune", "Glide", "Pulse Width", "VCO FM",
    "Cutoff", "Resonance", "LPF 12dB", "LPF Track", "HPF Cutoff", "HPF Reso", "Filter Env", "Filter FM", "FFM Noise",
    "F.Env A", "F.Env D", "F.Env S", "F.Env R", "A.Env A", "A.Env D", "A.Env S", "A.Env R", "Shared EG",
    "Spread",
    "Play Mode", "VCO1 Tune", "Drive", "Legato", "Glide Auto", "Level", "Instability", "Delay Sync", "Amp Vel",
    "Bend Range",
    "Dist Type", "Dist 1", "Dist 2", "Dist 3", "Dist 4", "Dist 5",
    "Mod Type", "Mod 1", "Mod 2", "Mod 3", "Mod 4", "Mod 5",
    "Delay Type", "Delay 1", "Delay 2", "Delay 3", "Delay 4", "Delay 5",
    "Reverb Type", "Reverb 1", "Reverb 2", "Reverb 3", "Reverb 4", "Reverb 5",
    "Arp", "Arp Mode", "Arp Div", "Arp Prob", "Arp Swing", "Arp Gate",
    "Seq", "Seq Steps", "Seq Div", "Seq Prob", "Seq Swing", "Seq Gate",
    "BPM" };
static_assert(sizeof SHORT / sizeof SHORT[0] == NPARAM, "a name for every parameter");

std::string fit(std::string s)
{
    if (s.size() > 12) s.resize(12);
    while (!s.empty() && s.back() == ' ') s.pop_back();
    return s;
}
bool listed(int p) { return PARAMS[p].kind == K_CHOICE || PARAMS[p].kind == K_ONOFF; }

class HartermistMpc : public mpc::Plugin
{
public:
    HartermistMpc() : mpc::Plugin(makeInfo())
    {
        for (int i = 0; i < NPARAM; i++) {
            int p = engineIndex(i);
            const ParamDef &d = PARAMS[p];
            if (d.kind == K_ONOFF) addParam(mpc::boolParam(d.id, SHORT[p], d.def > 0));
            else if (d.kind == K_CHOICE) {
                std::vector<std::string> ch;
                for (int v = d.lo; v <= d.hi; v++) { char t[64]; paramText(p, v, t, (int)sizeof t); ch.push_back(fit(t)); }
                addParam(mpc::choiceParam(d.id, SHORT[p], ch, d.def - d.lo));
            } else addParam(mpc::intParam(d.id, SHORT[p], d.lo, d.hi, d.def));
        }
        addParam(mpc::choiceParam("voices", "Voices", { "6", "8" }, defaultVoices()));
        addParam(mpc::choiceParam("quality", "Quality", { "ECO", "HIGH" }, defaultQuality()));
        addParam(mpc::boolParam("init", "Init", false));

        for (int k = 0; k < mpcCount(); k++) {   /* the factory, then the old bank (the MPC keeps no folder) */
            const Program &pr = mpcProgram(k);
            std::vector<float> pv((size_t)kNumParams, 0.0f);
            for (int p = 0; p < NPARAM; p++) pv[(size_t)mpcIndex(p)] = plainOf(p, pr.p[p]);
            pv[(size_t)kVoices] = (float)defaultVoices();
            pv[(size_t)kQuality] = (float)defaultQuality();
            addProgram(pr.name, pv);
        }
        engine = std::make_unique<Engine>();
        engine->prepare(44100.0);
        rate = 44100.0;
        for (int p = 0; p < NPARAM; p++) sent[p] = -100000;
        setProgram(0);
    }

    void parameterChanged(int index, float plain) override
    {
        if (plain < 0.5f || busy || index != kInit) return;
        busy = true;                     /* INIT: the basic program (its matrix and sequence empty) */
        programInit(initProg);
        initRequest = true;
        for (int q = 0; q < NPARAM; q++) setAndTell(mpcIndex(q), plainOf(q, initProg.p[q]));
        busy = false;
    }

    void prepare(double sampleRate, int) override
    {
        if (sampleRate != rate) {
            engine->prepare(sampleRate);
            rate = sampleRate;
            loaded = -1;
        }
    }

    void reset() override { engine->panic(); loaded = -1; }

    void process(mpc::ProcessContext &ctx) override
    {
        const int n = ctx.numFrames;
        float *L = ctx.outputs[0], *R = ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0];
        /* a program chosen (or the project opened): its matrix and sequence; then the MPC's values over it */
        if (initRequest.exchange(false)) { engine->setProgram(initProg); loaded = currentProgram(); for (int p = 0; p < NPARAM; p++) sent[p] = initProg.p[p]; }
        else if (currentProgram() != loaded) {
            const Program &pr = mpcProgram(currentProgram());
            engine->setProgram(pr);
            for (int p = 0; p < NPARAM; p++) sent[p] = pr.p[p];
            loaded = currentProgram();
        }
        for (int p = 0; p < NPARAM; p++) {
            int v = engineValue(p, get(mpcIndex(p)));
            if (v != sent[p]) { engine->setParam(p, v); sent[p] = v; }
        }
        engine->setVoices(get(kVoices) > 0.5f ? 8 : 6);
        engine->setQuality(get(kQuality) > 0.5f ? 1 : 0);
        if (getBool(kInit)) { busy = true; set(kInit, 0.0f); busy = false; notifyHostParameterChanged(kInit); }
        const auto &t = ctx.transport;
        double bpm = t.valid && t.tempoValid ? t.bpm : 0.0;
        engine->host(t.valid && t.playing, t.valid && t.ppqValid ? t.ppqPos : 0.0, bpm > 1.0 ? bpm : 0.0, bpm > 1.0);
        int done = 0;
        for (int i = 0; i < ctx.numMidiEvents; i++) {
            const mpc::MidiEvent &e = ctx.midi[i];
            int at = mpc::clamp(e.sampleOffset, 0, n);
            if (at > done) { render(L, R, done, at - done); done = at; }
            midi(e);
        }
        if (n > done) render(L, R, done, n - done);
    }

    bool formatValue(int index, float plain, std::string &out) override
    {
        if (index >= NPARAM) return false;
        int p = engineIndex(index), v = engineValue(p, plain);
        char t[64];
        if (PARAMS[p].kind == K_FX) {    /* an effect slider: its meaning as its page's algorithm has it */
            int page = p < P_MOD_TYPE ? FP_DIST : p < P_DLY_TYPE ? FP_MOD : p < P_REV_TYPE ? FP_DELAY : FP_REV;
            int type = engineValue(fxTypeParam(page), get(mpcIndex(fxTypeParam(page))));
            fxSliderText(page, type, p - fxTypeParam(page) - 1, v, get(mpcIndex(P_DLY_SYNC)) > 0.5f, t, (int)sizeof t);
        } else paramText(p, v, t, (int)sizeof t);
        out = fit(t);
        return true;
    }

private:
    static int defaultQuality() { return 0; }   /* ECO on every MPC: HIGH only when the CPU meter has room */
    static int defaultVoices()
    {
#if defined(__arm__)
        return 0;                        /* 6 voices on the 32-bit MPCs */
#else
        return 1;
#endif
    }
    static float plainOf(int p, int v) { return (float)(listed(p) ? v - PARAMS[p].lo : v); }
    static int engineValue(int p, float plain)
    {
        int v = (int)(plain < 0 ? plain - 0.5f : plain + 0.5f) + (listed(p) ? PARAMS[p].lo : 0);
        return mpc::clamp(v, PARAMS[p].lo, PARAMS[p].hi);
    }

    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "HARTERMIST";
        i.vendor = "swtdr34mz";
        i.uniqueId = MPC_FOURCC('H', 'r', 't', 'm');
        i.version = 1000;
        i.isInstrument = true;
        i.numInputs = 0;
        i.numOutputs = 2;
        i.tailSamples = 44100 * 10;   /* (the delays' and the reverbs' tails, about) */
        return i;
    }

    void setAndTell(int i, float plain) { set(i, plain); notifyHostParameterChanged(i); }

    void render(float *L, float *R, int at, int count)
    {
        if (R == L) {
            float tmp[256];
            while (count > 0) {
                int m = count < 256 ? count : 256;
                engine->render(L + at, tmp, m);
                for (int s = 0; s < m; s++) L[at + s] = 0.5f * (L[at + s] + tmp[s]);
                at += m; count -= m;
            }
            return;
        }
        engine->render(L + at, R + at, count);
    }

    void midi(const mpc::MidiEvent &e)
    {
        const int ch = e.channel() + 1;
        const uint8_t st = e.status();
        if (e.isNoteOn()) engine->noteOn(ch, e.note(), (float)e.velocity() / 127.0f);
        else if (e.isNoteOff()) engine->noteOff(ch, e.note());
        else if (e.isPitchBend()) engine->bend(ch, (float)e.pitchBend() / 8192.0f);
        else if (st == 0xA0) engine->polyPressure(ch, e.data[1], (float)e.data[2] / 127.0f);
        else if (e.isAftertouch()) engine->chanPressure(ch, (float)e.data[1] / 127.0f);
        else if (e.isController()) {
            int cc = e.controller(), x = e.controllerValue();
            if (cc == 1) engine->modWheel((float)x / 127.0f);
            else if (cc == 64) engine->sustain(x >= 64);
            else if (cc == 74) engine->cc74(ch, x <= 64 ? (float)x / 128.0f : 0.5f + (float)(x - 64) / 126.0f);
            else if (cc == 120) engine->panic();
            else if (cc == 123) engine->allOff();
            else if (cc == 121) { engine->bend(ch, 0.0f); engine->modWheel(0.0f); engine->chanPressure(ch, 0.0f); engine->cc74(ch, 0.5f); engine->sustain(false); }
        }
    }

    std::unique_ptr<Engine> engine;
    Program initProg;
    double rate = 0.0;
    int sent[NPARAM];
    int loaded = -1;
    bool busy = false;
    std::atomic<bool> initRequest{false};
};

} // namespace

MPC_PLUGIN_ENTRY(HartermistMpc)
