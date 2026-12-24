/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HARTERMIST) */
/* HARTERMIST as a plugin (VST3, AU on the Mac) and a standalone app: the engine (dsp/Engine.h), its parameters for
 * the host (automation, saved with the project), the programs as the host's programs (HARTERMIST's own in bank A,
 * then the user's, SAVE: Documents/HARTERMIST/Programs). MIDI in (notes, velocity, poly and channel pressure, pitch
 * bend, the mod wheel, CC74, sustain; MPE), the host's tempo and position for the clock. The panel's buttons that act
 * on the engine (the transport, REC, the mod matrix) come through a small queue. */
#pragma once
#include <memory>
#include "../common/SwtdGlide.h"
#include "SwtdMidiLearn.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "Engine.h"
#include "Presets.h"
#include "SwtdRemote.h"

class HartermistProcessor : public juce::AudioProcessor, public swtd::MidiLearnHost
{
public:
    std::shared_ptr<void> uiKeep;   /* (the editor's drawn parts, see createEditor) */
private:
public:
    HartermistProcessor();
    ~HartermistProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;

    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "HARTERMIST"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    /* A VST3 host (Cubase, FL Studio) sizes its program parameter when the plugin opens: a patch saved later lay
     * past that size, so the host answered the save with another patch. The VST3 host is told a fixed number
     * of slots instead; the slots past the real patches are empty. */
    static constexpr int HOST_PROGRAMS = 1024;
    int getNumPrograms() override { return wrapperType == wrapperType_VST3 ? juce::jmax(HOST_PROGRAMS, programCount()) : programCount(); }
    int programCount() const { return hm::numFactory() + (int)userPrograms.size(); }
    int getCurrentProgram() override { return program; }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String &) override {}
    void getStateInformation(juce::MemoryBlock &destData) override;
    /* the plugin's own MIDI learn (a right click on a control: MIDI Learn, then the host's menu) */
    swtd::MidiLearn midiLearn;
    swtd::MidiLearn &getMidiLearn() override { return midiLearn; }
    void setStateInformation(const void *data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    juce::RangedAudioParameter *param(int p) const { return params[p]; }
    bool lfoBpmSync() const { int s = value(hm::P_LFO_SYNC); return s == hm::LS_BPM || s == hm::LS_BPMKEY; }
    int value(int p) const;
    void setValue(int p, int v);

    enum Cmd { C_PLAY, C_STOP, C_STOP2, C_REC, C_REST, C_TIE, C_SCROLL, C_PANIC, C_MOD, C_INIT };
    void command(Cmd c, int v = 0);

    /* the MOD MATRIX (the live program's) */
    int modAmount(int src, int dst) const;
    void setModAmount(int src, int dst, int amt);
    void clearMods(int src);                     /* (-1: all) */
    int routesOf(int src) const;

    /* what the engine shows */
    std::atomic<float> voiceLevel[hm::NV] = {};
    std::atomic<int> seqStepNow{-1}, recStepNow{0}, keysHeld{0};
    std::atomic<bool> recOn{false}, runningNow{false}, beatNow{false};
    std::atomic<float> bpmNow{120.0f}, lfoNow[2] = {};
    juce::MidiKeyboardState keyboardState;
    std::atomic<float> uiScale{0.8f};
    std::atomic<bool> uiScaleSet{false};
    /* the panel's state (kept while the editor is closed) */
    std::atomic<int> sliderPage{hm::FP_DIST};    /* the five sliders: 0..3 an effect page, 4 the arpeggiator, 5 the sequencer */
    std::atomic<int> screenPage{0};              /* 0 main, 1 the sliders' page, 2 REC */
    std::atomic<int> envPage{0};                 /* the ENV sliders: 0 the filter's, 1 the VCA's */

    juce::String programName() const;
    juce::String programPlace(int index) const;  /* "A01": its bank and slot */
    hm::Program currentProgram() const;
    hm::SeqData seqCopy() const;

    std::vector<hm::Program> userPrograms;
    std::vector<juce::String> userCategories;   /* the subfolder each one is in ("" = none) */
    static juce::File programFolder();
    void loadUserPrograms();
    void keepLegacyBank();
    /* the folder read again (after an import): the sound playing keeps its number */
    void rescanUser()
    {
        auto cur = getProgramName(program);
        loadUserPrograms();
        if (getProgramName(program) != cur)
            for (int i = programCount(); --i >= 0;)
                if (getProgramName(i) == cur) {
                    program = i;
                    break;
                }
        updateHostDisplay(ChangeDetails().withProgramChanged(true));
    }
    int writeProgram(const juce::String &name);
    void initialize();                           /* MENU > INITIALIZE */

private:
    hm::Engine engine;
    juce::RangedAudioParameter *params[hm::NPARAM] = {};
    int16_t sent[hm::NPARAM] = {};
    swtd::Glide glide;                       /* knobs on their way: no steps, no clicks */
    int program = 0;
    float lastGain = -1.0f;
    bool sentMpe = false;
    bool mpeAuto = false;   /* MPE switched on by the controller itself (not saved) */
    int mpeHeld[17] = {}, mpeRpn[17][2] = {};   /* (MPE detection) */
    int sentMpePb = -1;

    mutable juce::SpinLock progLock;
    hm::Program pending, live;
    std::atomic<bool> pendingSet{false};

    struct Command {
        int c, v;
    };
    juce::AbstractFifo fifo{512};
    std::array<Command, 512> cmds;
    int held = 0;

    const hm::Program &programAt(int index) const;
    void handleMidi(const juce::MidiMessage &m);
    void applyProgram(const hm::Program &p, bool toHost);
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static void programToXml(const hm::Program &p, juce::XmlElement &x);
    static bool programFromXml(const juce::XmlElement &x, hm::Program &p);

public:
    /* the phone remote (swtd-remote/): the main controls from a phone on the Wi-Fi */
    swtd::remote::Remote remote{"HARTERMIST", juce::Colour(0xff4fb3ff), this};

private:
    void setupRemote();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HartermistProcessor)
};
