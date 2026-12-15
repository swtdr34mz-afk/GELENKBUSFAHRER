/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (GELENKBUSFAHRER) */
/* The editor: the voice on top, left to right as the classic one-oscillator monosynth lays it out (LFO, VCO, the source
 * mixer, VCF, the two envelopes, the output), the performance strip below (arpeggio and sequence: MODE, ARP, OCTAVES,
 * RATE, GATE, HOLD / RUN / REC / REST / TIE / CLEAR and the 64 steps as a grid to edit). Above: the name, the program's
 * window and keys, EDIT (the settings not on the panel), PHONE and the ?. 1768 x 830, scaled to the window. */
#pragma once
#include "TipsText.h"
#include "ManualText.h"
#include "PluginProcessor.h"
#include "ui/Look.h"
#include "ui/Render.h"
#include "SectionZoom.h"
#include "SwtdWelcome.h"

class GelenkbusfahrerPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 1768, H = 830;
    double clearAt = 0.0;
    explicit GelenkbusfahrerPanel(GelenkbusfahrerProcessor &);
    ~GelenkbusfahrerPanel() override;
    void paint(juce::Graphics &) override;
    void paintOverChildren(juce::Graphics &) override;
    GelenkbusfahrerProcessor &proc;
    szoom::Sharp sharp;
    std::vector<szoom::Section> zoomSections();

    int shownParam = -1;                        /* a parameter in hand (-1: none) */
    double shownAt = 0.0;
    juce::String message;
    double messageAt = 0.0;
    void touch(int p);
    void say(const juce::String &m);
    juce::String windowText() const;
    void programMenu(juce::Rectangle<int> screen);
    void writeDialog();
    void stepProgram(int d);
    void showEdit(bool on);
    struct Live {
        virtual ~Live() = default;
        virtual void poll() = 0;
    };
    void redrawPanel()
    {
        background = juce::Image();
        repaint();
    }
    std::function<void(bool)> onEdit;            /* (the EDIT page: shown or hidden by the editor) */
    juce::Rectangle<float> phoneArea() const { return phoneR; }

private:
    void timerCallback() override;
    void build();
    void paintBackground(juce::Graphics &, float sc);
    rvui::Look look;
    std::vector<std::unique_ptr<juce::Component>> parts;
    std::vector<Live *> live;
    juce::Image background;
    swtd::ParamWatch watch;
    float backgroundScale = 0.0f;
    juce::Component::SafePointer<juce::AlertWindow> dialog;
    juce::Rectangle<float> phoneR;
    juce::Image nightMap;                        /* (the desk lamp's light over everything: see paintOverChildren) */
    std::vector<juce::Component *> leds;
    juce::Component *window = nullptr;
public:
    void setNight(bool on);
    void applyLight();
    template <class T, class... A> T *add(A &&...a);
};

class GelenkbusfahrerEditor : public juce::AudioProcessorEditor
{
public:
    explicit GelenkbusfahrerEditor(GelenkbusfahrerProcessor &);
    ~GelenkbusfahrerEditor() override;
    void resized() override;
    void placeHelp();
    void showEdit(bool on);
    bool sized = false;

private:
    GelenkbusfahrerProcessor &proc;
    juce::SharedResourcePointer<rvui::UiResources> resources;
    GelenkbusfahrerPanel panel;
    szoom::Driver zoom{*this, panel, (float)GelenkbusfahrerPanel::W, (float)GelenkbusfahrerPanel::H, rvui::col::legend, rvui::col::legend, &panel.sharp};
    swtd::Tips tips{this, "gelenkbusfahrer", kTips};
    swtd::ValueEntry values{this, tips};
    swtd::HelpButton help{"gelenkbusfahrer"};
    std::unique_ptr<juce::Component> edit;       /* the EDIT page, over the panel */
    std::unique_ptr<welcome::Card> welcomeCard;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GelenkbusfahrerEditor)
};
