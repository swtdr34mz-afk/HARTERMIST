/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HARTERMIST) */
/* The editor: HARTERMIST's own panel (1780 x 900, scaled to the window: drag the corner). Left to right: the control
 * block (the name, the screen and its encoder, the transport, MENU and SAVE, the
 * effect pages and SEQ over the five sliders that work whichever page is chosen), LFO 1 and 2, the VCO round its
 * WAVE knob, the VCF with HIGH PASS, OUTPUT (MASTER, SPREAD) over ENV (its sliders the filter's, or with VCA the VCA's).
 *
 * The screen as on the Artemis: the program, the value of a control while it moves, an effect page's algorithm and
 * its five sliders, the arpeggiator's and the sequencer's, REC's steps. The encoder turns through what the screen
 * shows (programs, algorithms, the tempo, the steps) and presses (the list, on / off, a rest or a tie).
 *
 * The MOD MATRIX the Artemis' way: MENU > MOD MATRIX, a source; then each knob and slider moved sets that source's
 * amount on it (a blue arc shows it), until MENU again. */
#pragma once
#include "TipsText.h"
#include "ManualText.h"
#include "PluginProcessor.h"
#include "ui/Look.h"
#include "SectionZoom.h"
#include "SwtdWelcome.h"
#include "../common/SwtdPicture.h"

class HartermistPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 1780, H = 900;
    explicit HartermistPanel(HartermistProcessor &);
    ~HartermistPanel() override;
    void paint(juce::Graphics &) override;

    HartermistProcessor &proc;
    std::unique_ptr<juce::Component> phone;
    szoom::Sharp sharp;                      /* (the section zoom: the shown section drawn sharp) */
    std::vector<szoom::Section> zoomSections();

    /* what the screen shows */
    int shownParam = -1;                        /* a control in hand (-1: none; -2 MASTER) */
    double shownAt = 0.0;
    juce::String message;
    double messageAt = 0.0;
    int modSrc = -1;                            /* the matrix being set: its source (-1: no) */
    int modDst = -1;
    void touch(int p);
    void say(const juce::String &m);
    bool showingValue() const;
    static double now() { return juce::Time::getMillisecondCounterHiRes(); }
    static float blink(double period = 500.0, float duty = 0.5f);

    /* the five sliders' parameters for the page chosen */
    int sliderParam(int i) const;
    void encoderTurn(int d);
    void encoderPress(const juce::MouseEvent &);
    void programMenu(juce::Rectangle<int> screen);
    void menu(juce::Rectangle<int> screen);
    void saveDialog();
    void pagePressed(int page);                 /* DIST, MOD, DELAY, REV (0..3), SEQ (4) */

    struct Live {
        virtual ~Live() = default;
        virtual void poll() = 0;
    };

    void rebuild();                             /* (the skin changed: the parts made again) */
    std::function<void()> onSkin;               /* (the SKIN key: the editor switches the look) */

private:
    void timerCallback() override;
    void build();
    void paintPrint(juce::Graphics &);
    void paintPrintClassic(juce::Graphics &);     /* (the CLASSIC skin's) */           /* the silk-screen: lines, legends, rungs, the plates */
    std::vector<juce::Point<float>> hot;        /* where hands go: the wear */

    hmui::Look look;
    std::vector<std::unique_ptr<juce::Component>> parts;
    std::vector<Live *> live;
    juce::Image background;
    float backgroundScale = 0.0f;
    juce::Component::SafePointer<juce::AlertWindow> dialog;
    double lastStop = 0.0;
    template <class T, class... A> T *add(A &&...a);
};

class HartermistEditor : public juce::AudioProcessorEditor
{
public:
    explicit HartermistEditor(HartermistProcessor &);
    void resized() override;
    bool sized = false;
    void switchSkin();                       /* SKIN: the car stereo <-> CLASSIC (every open window) */
    void applySkin();                      /* (resizes during the constructor keep nothing) */

private:
    HartermistProcessor &proc;
    juce::SharedResourcePointer<hmui::UiResources> resources;
    HartermistPanel panel;
    szoom::Driver zoom{*this, panel, (float)HartermistPanel::W, (float)HartermistPanel::H, hmui::col::red, hmui::col::legend, &panel.sharp};   /* (the section zoom) */
    /* tooltips (the control under the mouse: its name and the manual's line) and the ? button (SwtdHelp.h) */
    swtd::Tips tips { this, "hartermist", kTips };
    swtd::ValueEntry values { this, tips };     /* Cmd/Ctrl-click a control: type its value */
    swtd::HelpButton help { "hartermist" };
    std::unique_ptr<welcome::Card> welcomeCard;   /* the first start of a new player (SwtdWelcome.h) */
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HartermistEditor)
};
