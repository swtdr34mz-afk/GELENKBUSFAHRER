/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (GELENKBUSFAHRER) */
/* The editor: a fader monosynth as it stands on a desk. A gloss-black top band (the name, the program keys, KEYS, EDIT,
 * PHONE, the ?), under it the charcoal body: GLIDE, MODULATOR, VCO, SOURCE MIXER, VCF, ENV 1, ENV 2, VCA - faders
 * whose black caps carry a green-lit window, slide switches with an orange stripe, black ribbed knobs. Below: VOLUME,
 * TEMPO, the transport keys (RUN, REC, TIE, REST, HOLD, SHIFT), SEQ / ARP, sixteen white step keys, the OLED with its
 * VALUE knob, MENU and BACK. KEYS folds out a translucent keyboard that snaps on underneath (32 keys with velocity,
 * BEND and MOD strips, OCT - / +, HOLD). 1900 x 540 (with the keyboard 1900 x 900), scaled to the window. */
#pragma once
#include "TipsText.h"
#include "ManualText.h"
#include "PluginProcessor.h"
#include "ui/Look.h"
#include "ui/Render.h"
#include "SectionZoom.h"
#include "SwtdWelcome.h"
#include "../common/SwtdPicture.h"

namespace swtdkeep { struct Face { juce::Image img; float scale = 0; }; }   /* the panel's picture, shared by the windows of this plugin */

class GelenkbusfahrerPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 1900, H = 540, KH = 360, HK = H + KH;   /* (KH: the keyboard's drawer) */
    explicit GelenkbusfahrerPanel(GelenkbusfahrerProcessor &);
    ~GelenkbusfahrerPanel() override;
    void paint(juce::Graphics &) override;
    GelenkbusfahrerProcessor &proc;
    szoom::Sharp sharp;
    std::vector<szoom::Section> zoomSections();

    int shownParam = -1;                        /* a parameter in hand (-1: none) */
    double shownAt = 0.0;
    juce::String message;
    double messageAt = 0.0;
    void touch(int p);
    void say(const juce::String &m);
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
    std::function<void(bool)> onKeys;            /* (the keyboard: folded out or in) */
    bool shift = false;                          /* SHIFT held (latched by a click) */
    int page = 0;                                /* the step keys' page (0..3) */
    int selStep = -1;                            /* the step last touched */
    double clearAt = 0.0;
    juce::Component *keyboard = nullptr;

private:
    void timerCallback() override;
    void build();
    void paintBackground(juce::Graphics &, float sc);
    rvui::Look look;
    std::vector<std::unique_ptr<juce::Component>> parts;
    std::vector<Live *> live;
    juce::Image background, coat;
    juce::SharedResourcePointer<swtdkeep::Face> keptFace;   /* (kept while the plugin is loaded) */
    bool keptTried = false;
    swtd::ParamWatch watch;
    float backgroundScale = 0.0f;
    juce::Component::SafePointer<juce::AlertWindow> dialog;

public:
    template <class T, class... A> T *add(A &&...a);
};

class GelenkbusfahrerEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit GelenkbusfahrerEditor(GelenkbusfahrerProcessor &);
    ~GelenkbusfahrerEditor() override;
    void resized() override;
    void paint(juce::Graphics &) override;
    void placeHelp();
    void showEdit(bool on);
    void showKeys(bool on);
    bool sized = false;

private:
    void timerCallback() override;
    GelenkbusfahrerProcessor &proc;
    juce::SharedResourcePointer<rvui::UiResources> resources;
    GelenkbusfahrerPanel panel;
    szoom::Driver zoom{*this, panel, (float)GelenkbusfahrerPanel::W, (float)GelenkbusfahrerPanel::H, rvui::col::legend, rvui::col::legend, &panel.sharp};
    swtd::Tips tips{this, "gelenkbusfahrer", kTips};
    swtd::ValueEntry values{this, tips};
    swtd::HelpButton help{"gelenkbusfahrer"};
    std::unique_ptr<juce::Component> edit;       /* the EDIT page, over the panel */
    std::unique_ptr<juce::Component> keys;       /* the keyboard's drawer, under it */
    std::unique_ptr<welcome::Card> welcomeCard;
    bool keysOpen = false;
    double slideFrom = 0.0;                      /* (the drawer's slide: when it began) */
    float scaleNow() const { return (float)getWidth() / (float)GelenkbusfahrerPanel::W; }
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GelenkbusfahrerEditor)
};
