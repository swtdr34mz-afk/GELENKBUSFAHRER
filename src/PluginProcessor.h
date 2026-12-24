/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (GELENKBUSFAHRER) */
/* GELENKBUSFAHRER as a plugin (VST3, AU on the Mac, LV2 and CLAP) and a standalone app: the engine (dsp/Engine.h), its
 * parameters for the host (automation, saved with the project), the factory programs and the player's own as the host's
 * programs, MIDI in (notes on their channels, velocity, aftertouch, pitch bend, mod wheel, CC 74, sustain, MPE), the
 * audio input (EXT on the WAVE switch), the host's tempo and position (the LFOs' clock sync). Four extra mono outputs
 * carry each channel on its own, as the OUT jacks (off unless the host switches them on). The panel's TRIG buttons and
 * PANIC come through a small queue. */
#pragma once
#include <memory>
#include <juce_audio_utils/juce_audio_utils.h>
#include "../common/SwtdSlide.h"
#include <atomic>
#include "../common/SwtdGlide.h"
#include "Engine.h"
#include "SwtdMidiLearn.h"
#include "Presets.h"
#include "SwtdRemote.h"

class GelenkbusfahrerProcessor : public juce::AudioProcessor, public swtd::MidiLearnHost
{
public:
    std::shared_ptr<void> uiKeep;   /* (the editor's drawn parts, see createEditor) */
private:
public:
    swtd::MidiLearn midiLearn;                   /* the plugin's own MIDI learn (saved with the project) */
    swtd::MidiLearn &getMidiLearn() override { return midiLearn; }
    GelenkbusfahrerProcessor();
    ~GelenkbusfahrerProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;

    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "GELENKBUSFAHRER"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    static constexpr int HOST_PROGRAMS = 1024;
    int getNumPrograms() override { return wrapperType == wrapperType_VST3 ? juce::jmax(HOST_PROGRAMS, programCount()) : programCount(); }
    int programCount() const { return gb::NFACTORY + (int)userPrograms.size(); }
    int getCurrentProgram() override { return program; }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String &) override {}
    void getStateInformation(juce::MemoryBlock &destData) override;
    void setStateInformation(const void *data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    juce::RangedAudioParameter *param(int p) const { return params[p]; }
    int value(int p) const;
    void setValue(int p, int v);

    enum Cmd { C_TRIG_DOWN, C_TRIG_UP, C_PANIC, C_BUTTON, C_STEP, C_STEPVEL, C_ARPTRIG };
    /* the sequence as the panel and the saved program see it (the engine's copy is the one that plays) */
    std::atomic<int> stepMirror[gb::NSTEP] = {}, velMirror[gb::NSTEP] = {};
    std::atomic<int> arpTrigMirror{0xFFFF};
    void setStepVel(int i, int v) { if (i >= 0 && i < gb::NSTEP) { v = juce::jlimit(1, 127, v); velMirror[i].store(v); command(C_STEPVEL, i * 256 + v); } }
    void setArpTrig(int m) { arpTrigMirror.store(m & 0xFFFF); command(C_ARPTRIG, m & 0xFFFF); }
    std::atomic<bool> recOn{false};
    std::atomic<int> stepNow{-1};
    void setStep(int i, int v) { if (i >= 0 && i < gb::NSTEP) { stepMirror[i].store(v); command(C_STEP, i * 256 + v + 128); } }
    void command(Cmd c, int v = 0);

    /* what the engine shows (the panel's lights) */
    std::atomic<float> envLed[gb::NCH] = {}, lfoLed[gb::NCH] = {};
    std::atomic<bool> gateLed[gb::NCH] = {}, seqOn[gb::NCH] = {};
    std::atomic<bool> clockLed{false};
    std::atomic<float> meter{0.0f};
    std::atomic<int> keysHeld{0};
    juce::MidiKeyboardState keyboardState;
    juce::MidiMessageCollector uiMidi;
    std::atomic<float> uiScale{0.9f};
    std::atomic<int> uiView{0};
    std::atomic<bool> mpeOn{false};
    swtd::MpeSlide mpeSlide;                     /* MPE slide: UP ONLY / AROUND KNOB / OFF, its depth (saved with the project) */
    int mpeHeld[17] = {}, mpeRpn[17][2] = {};   /* (MPE detection) */
    std::atomic<bool> uiScaleSet{false};

    juce::String programName() const;
    void setProgramName(const juce::String &);

    std::vector<gb::Program> userPrograms;
    std::vector<juce::String> userCategories;
    std::vector<juce::File> userFiles;
    static juce::File programFolder();
    void loadUserPrograms();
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
    gb::Program currentProgram() const;
    bool compare = false;
    void setCompare(bool on);
    bool edited() const;
    void loadSound(const gb::Program &p);

private:
    gb::Engine engine;
    juce::RangedAudioParameter *params[gb::NPARAM] = {};
    int16_t sent[gb::NPARAM] = {};
    swtd::Glide glide;                       /* knobs on their way: no steps, no clicks */
    int program = 0;
    

    mutable juce::SpinLock progLock;
    gb::Program pending, live;
    std::atomic<bool> pendingSet{false};
    gb::Program editKept;

    struct Command {
        int c, v;
    };
    juce::AbstractFifo fifo{256};
    std::array<Command, 256> cmds;

    void handleMidi(const juce::MidiMessage &m);
    void applyProgram(const gb::Program &p, bool toHost);
    const gb::Program &storedProgram() const;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static void programToXml(const gb::Program &p, juce::XmlElement &x);
    static bool programFromXml(const juce::XmlElement &x, gb::Program &p);

public:
    swtd::remote::Remote remote{"GELENKBUSFAHRER", juce::Colour(0xffe9dfc8), this};

private:
    void setupRemote();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GelenkbusfahrerProcessor)
};
