/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (GELENKBUSFAHRER) */
#include "PluginProcessor.h"
#include "SwtdGesture.h"
#include "SwtdPresets.h"
#include <algorithm>
#include <cmath>
#include "PanelDialog.h"
#include "SwtdWelcome.h"
#include "WindowSize.h"
#include "PluginEditor.h"
#include "BinaryData.h"
#include "SwtdFolder.h"
#include "../common/SwtdReachXml.h"
#include "../dsp/EnvReach.h"

/* the ENV AMOUNT knobs: a project or a preset from before their longer reach is converted when it is read */
static bool isEnvAmount(const juce::String &id) { return id == "fenv"; }

using namespace gb;

/* ------------------------------------------------------------------------------- parameters --- */
juce::AudioProcessorValueTreeState::ParameterLayout GelenkbusfahrerProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int p = 0; p < NPARAM; p++) {
        const ParamDef &d = PARAMS[p];
        layout.add(std::make_unique<juce::AudioParameterInt>(
            juce::ParameterID{d.id, 1}, d.name, d.lo, d.hi, d.def,
            juce::AudioParameterIntAttributes().withStringFromValueFunction([p](int v, int) {
                char t[32];
                paramText(p, v, t, sizeof t);
                return juce::String(t);
            })));
    }
    /* FINISH: the console at the end (on unless switched off) */
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"finish", 1}, "Finish", true));
    /* VCM: every channel its own small, fixed character (0: all alike) */
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"vcm", 1}, "VCM", juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f), 50.0f,
                                                           juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) { return v < 0.5f ? juce::String("OFF") : juce::String((int)v) + " %"; })));
    return layout;
}

GelenkbusfahrerProcessor::GelenkbusfahrerProcessor()
    : AudioProcessor(BusesProperties()
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "GELENKBUSFAHRER", createLayout())
{
    for (int p = 0; p < NPARAM; p++)
        params[p] = apvts.getParameter(PARAMS[p].id);
    welcome::firstRun("GELENKBUSFAHRER", winsize::file("GELENKBUSFAHRER").existsAsFile());
    loadUserPrograms();
    live = FACTORY[0];
    applyProgram(FACTORY[0], true);
    setupRemote();
}

void GelenkbusfahrerProcessor::loadSound(const Program &p)
{
    compare = false;
    applyProgram(p, true);
    setProgramName(juce::String(p.name));
    updateHostDisplay(ChangeDetails().withProgramChanged(true));
}

/* the phone remote: each channel's filter, its envelope's release and its volume; the master, PANIC, the programs */
void GelenkbusfahrerProcessor::setupRemote()
{
    remote.addParam("cut", "Cutoff", "VCF");
    remote.addParam("res", "Resonance", "VCF");
    remote.addParam("fenv", "Env", "VCF");
    remote.addParam("fmod", "Mod", "VCF");
    remote.addParam("pulse", "Pulse", "SOURCE");
    remote.addParam("saw", "Saw", "SOURCE");
    remote.addParam("sub", "Sub", "SOURCE");
    remote.addParam("pwm", "PW", "SOURCE");
    remote.addParam("d1", "Decay", "ENV");
    remote.addParam("r1", "Release", "ENV");
    remote.addParam("lrate", "LFO Rate", "PERFORM");
    remote.addParam("drive", "Drive", "PERFORM");
    remote.addParam("hall", "Tunnel", "PERFORM");
    remote.addParam("mvol", "Volume", "PERFORM");
    remote.addAction("run", "Run", "PERFORM", [this] { command(C_BUTTON, gb::Engine::B_RUN); }, swtd::remote::Kind::pad);
    remote.addAction("panic", "Panic", "PERFORM", [this] { command(C_PANIC); }, swtd::remote::Kind::pad);
    remote.setPresetHooks([this](int d) {
                              const int n = programCount();
                              if (n > 0)
                                  setCurrentProgram((juce::jlimit(0, n - 1, getCurrentProgram()) + d + n) % n);
                          },
                          [this] { return programName(); });
    remote.start();
}

int GelenkbusfahrerProcessor::value(int p) const { return (int)std::lround(params[p]->convertFrom0to1(params[p]->getValue())); }
void GelenkbusfahrerProcessor::setValue(int p, int v)
{
    auto *q = params[p];
    v = juce::jlimit(PARAMS[p].lo, PARAMS[p].hi, v);
    swtd::gestureBegin(q);
    q->setValueNotifyingHost(q->convertTo0to1((float)v));
    swtd::gestureEnd(q);
}

void GelenkbusfahrerProcessor::command(Cmd c, int v)
{
    int s1, n1, s2, n2;
    fifo.prepareToWrite(1, s1, n1, s2, n2);
    if (n1 > 0)
        cmds[(size_t)s1] = {(int)c, v};
    else if (n2 > 0)
        cmds[(size_t)s2] = {(int)c, v};
    fifo.finishedWrite(n1 + n2);
}

/* ------------------------------------------------------------------------------- programs --- */
void GelenkbusfahrerProcessor::applyProgram(const Program &p, bool toHost)
{
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        pending = p;
        live = p;
    }
    for (int i = 0; i < NSTEP; i++) { stepMirror[i].store(p.step[i]); velMirror[i].store(p.vel[i]); }
    arpTrigMirror.store(p.arpTrig);
    if (toHost)
        for (int i = 0; i < NPARAM; i++)
            params[i]->setValueNotifyingHost(params[i]->convertTo0to1((float)p.p[i]));
    /* (the parameters first, the flag last: no block takes the new program with the old values) */
    pendingSet.store(true);
}

const Program &GelenkbusfahrerProcessor::storedProgram() const
{
    return program < NFACTORY ? FACTORY[program] : userPrograms[(size_t)(program - NFACTORY)];
}

void GelenkbusfahrerProcessor::setCurrentProgram(int index)
{
    if (index < 0 || index >= programCount())
        return;
    program = index;
    compare = false;
    applyProgram(storedProgram(), true);
    updateHostDisplay(ChangeDetails().withProgramChanged(true));
}

const juce::String GelenkbusfahrerProcessor::getProgramName(int index)
{
    if (index >= 0 && index < NFACTORY)
        return juce::String(FACTORY[index].name);
    if (index >= NFACTORY && index < programCount())
        return juce::String(userPrograms[(size_t)(index - NFACTORY)].name);
    return {};
}

juce::String GelenkbusfahrerProcessor::programName() const
{
    juce::SpinLock::ScopedLockType lock(progLock);
    return juce::String(live.name);
}
void GelenkbusfahrerProcessor::setProgramName(const juce::String &n)
{
    juce::SpinLock::ScopedLockType lock(progLock);
    std::snprintf(live.name, NAME_LEN, "%s", n.substring(0, NAME_LEN - 1).toRawUTF8());
}

Program GelenkbusfahrerProcessor::currentProgram() const
{
    Program p;
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        p = live;
    }
    for (int i = 0; i < NPARAM; i++)
        p.p[i] = (int16_t)value(i);
    for (int i = 0; i < NSTEP; i++) {
        p.step[i] = (int8_t)stepMirror[i].load();
        p.vel[i] = (int8_t)velMirror[i].load();
    }
    p.arpTrig = (uint16_t)arpTrigMirror.load();
    return p;
}

bool GelenkbusfahrerProcessor::edited() const
{
    if (program < 0 || program >= programCount())
        return false;
    const Program &s = storedProgram();
    for (int i = 0; i < NPARAM; i++)
        if (value(i) != s.p[i])
            return true;
    for (int i = 0; i < NSTEP; i++)
        if (stepMirror[i].load() != s.step[i] || velMirror[i].load() != s.vel[i])
            return true;
    return arpTrigMirror.load() != (int)s.arpTrig;
}

void GelenkbusfahrerProcessor::setCompare(bool on)
{
    if (on == compare)
        return;
    if (on) {
        editKept = currentProgram();
        compare = true;
        applyProgram(storedProgram(), true);
    } else {
        compare = false;
        applyProgram(editKept, true);
    }
}

juce::File GelenkbusfahrerProcessor::programFolder() { return swtd::folder::of("GELENKBUSFAHRER").getChildFile("Programs"); }

void GelenkbusfahrerProcessor::programToXml(const Program &p, juce::XmlElement &x)
{
    x.setAttribute("name", juce::String(p.name));
    x.setAttribute("version", 1);
    swtd::reach::mark(x);
    for (int i = 0; i < NPARAM; i++)
        x.setAttribute(PARAMS[i].id, (int)p.p[i]);
    juce::StringArray s;
    for (int i = 0; i < NSTEP; i++) s.add(juce::String((int)p.step[i]));
    x.setAttribute("seq", s.joinIntoString(","));
    juce::StringArray v;
    for (int i = 0; i < NSTEP; i++) v.add(juce::String((int)p.vel[i]));
    x.setAttribute("vel", v.joinIntoString(","));
    x.setAttribute("arptrig", (int)p.arpTrig);
}

bool GelenkbusfahrerProcessor::programFromXml(const juce::XmlElement &x, Program &p)
{
    programInit(p);
    std::snprintf(p.name, NAME_LEN, "%s", x.getStringAttribute("name", "Program").substring(0, NAME_LEN - 1).toRawUTF8());
    for (int i = 0; i < NPARAM; i++)
        p.p[i] = (int16_t)juce::jlimit(PARAMS[i].lo, PARAMS[i].hi, x.getIntAttribute(PARAMS[i].id, PARAMS[i].def));
    if (x.hasAttribute("seq")) {
        auto s = juce::StringArray::fromTokens(x.getStringAttribute("seq"), ",", "");
        for (int i = 0; i < NSTEP; i++)
            p.step[i] = (int8_t)(i < s.size() ? juce::jlimit(-2, 127, s[i].getIntValue()) : ST_REST);
    }
    if (x.hasAttribute("vel")) {
        auto s = juce::StringArray::fromTokens(x.getStringAttribute("vel"), ",", "");
        for (int i = 0; i < NSTEP && i < s.size(); i++) p.vel[i] = (int8_t)juce::jlimit(1, 127, s[i].getIntValue());
    }
    p.arpTrig = (uint16_t)(x.getIntAttribute("arptrig", 0xFFFF) & 0xFFFF);
    return true;
}

void GelenkbusfahrerProcessor::loadUserPrograms()
{
    userPrograms.clear();
    userFiles.clear();
    userCategories.clear();
    for (auto &e : swtd::presets::scan(programFolder(), "*.gelenkbusfahrer"))
        if (auto &f = e.file; auto xml = swtd::reach::upgraded(juce::XmlDocument::parse(f), ENV_REACH, isEnvAmount))
            if (xml->hasTagName("GELENKBUSFAHRERPROGRAM")) {
                Program p;
                if (programFromXml(*xml, p)) {
                    userPrograms.push_back(p);
                    userFiles.push_back(f);
                    userCategories.push_back(e.category);
                }
            }
}

int GelenkbusfahrerProcessor::writeProgram(const juce::String &name)
{
    auto clean = name.trim().substring(0, NAME_LEN - 1);
    if (clean.isEmpty())
        return -1;
    Program p = currentProgram();
    std::snprintf(p.name, NAME_LEN, "%s", clean.toRawUTF8());
    juce::XmlElement xml("GELENKBUSFAHRERPROGRAM");
    programToXml(p, xml);
    auto folder = programFolder();
    folder.createDirectory();
    if (!xml.writeTo(folder.getChildFile(juce::File::createLegalFileName(clean) + ".gelenkbusfahrer")))
        return -1;
    setProgramName(clean);
    loadUserPrograms();
    for (size_t i = 0; i < userPrograms.size(); i++)
        if (juce::String(userPrograms[i].name) == clean) {
            program = NFACTORY + (int)i;
            updateHostDisplay(ChangeDetails().withProgramChanged(true));
            return program;
        }
    return -1;
}

/* ------------------------------------------------------------------------------- the block --- */
bool GelenkbusfahrerProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    auto in = layouts.getMainInputChannelSet();
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    if (!(in.isDisabled() || in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono()))
        return false;
    for (int b = 1; b < layouts.outputBuses.size(); b++) {
        auto s = layouts.outputBuses[b];
        if (!(s.isDisabled() || s == juce::AudioChannelSet::mono() || s == juce::AudioChannelSet::stereo()))
            return false;
    }
    return true;
}

void GelenkbusfahrerProcessor::prepareToPlay(double sampleRate, int)
{
    glide.prepare(sampleRate, params);
    uiMidi.reset(sampleRate);
    engine.prepare(sampleRate);
    Program cur = currentProgram();
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        pending = cur;
    }
    pendingSet.store(true);
    std::fill(std::begin(mpeHeld), std::end(mpeHeld), 0);   /* (a lost note-off must not switch MPE on later) */
}

void GelenkbusfahrerProcessor::handleMidi(const juce::MidiMessage &m)
{
    /* a learned CC comes first (the fixed CCs below skip it); an MPE note's own CCs stay the note's */
    if (midiLearn.handle(m, *this, mpeOn && m.getChannel() >= 2))
        return;
    const int ch = m.getChannel();
    /* MPE switches itself on: the controller's MPE message (RPN 6 on channel 1), or notes held on two member
       channels (2..16) at once */
    if (ch >= 1 && ch <= 16) {
        if (m.isController()) {
            const int c = m.getControllerNumber(), v = m.getControllerValue();
            if (c == 101) mpeRpn[ch][0] = v;
            else if (c == 100) mpeRpn[ch][1] = v;
            else if (c == 6 && ch == 1 && mpeRpn[1][0] == 0 && mpeRpn[1][1] == 6) mpeOn = v > 0;
        } else if (ch >= 2 && m.isNoteOn()) {
            for (int c = 2; c <= 16; c++) if (c != ch && mpeHeld[c] > 0) mpeOn = true;
            mpeHeld[ch]++;
        } else if (ch >= 2 && m.isNoteOff() && mpeHeld[ch] > 0) mpeHeld[ch]--;
    }
    engine.setMpe(mpeOn.load());
    if (m.isNoteOn())
        engine.noteOn(ch, m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())
        engine.noteOff(ch, m.getNoteNumber());
    else if (m.isPitchWheel())
        engine.bend(ch, (float)(m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isChannelPressure())
        engine.pressure(ch, (float)m.getChannelPressureValue() / 127.0f);
    else if (m.isAftertouch())
        engine.pressure(ch, (float)m.getAfterTouchValue() / 127.0f);
    else if (m.isSustainPedalOn() || m.isSustainPedalOff())
        engine.sustain(ch, m.isSustainPedalOn());
    else if (m.isController()) {
        const int cc = m.getControllerNumber();
        const float v = (float)m.getControllerValue() / 127.0f;
        switch (cc) {
        case 1: engine.modWheel(ch, v); break;
        case 74: engine.cutoffCC(ch, mpeOn.load() && ch >= 2 ? mpeSlide.map(v) : v); break;   /* (MPE: the slide as MPE SLIDE says) */   /* (the cutoff moved round its knob, never held) */
        case 120: engine.panic(); break;
        case 123: engine.allOff(); break;
        case 121:
            engine.bend(ch, 0.0f);
            engine.modWheel(ch, 0.0f);
            engine.pressure(ch, 0.0f);
            engine.cutoffCC(ch, 0.5f);
            engine.sustain(ch, false);
            break;
        default: break;
        }
    } else if (m.isAllNotesOff() || m.isAllSoundOff())
        engine.allOff();
        std::fill(std::begin(mpeHeld), std::end(mpeHeld), 0);   /* (a lost note-off must not switch MPE on later) */
}

void GelenkbusfahrerProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    auto main = getBusBuffer(buffer, false, 0);
    float *L = main.getWritePointer(0), *R = main.getWritePointer(main.getNumChannels() > 1 ? 1 : 0);

    if (pendingSet.exchange(false)) {
        Program p;
        bool got = false;
        {
            juce::SpinLock::ScopedTryLockType lock(progLock);   /* (never wait for the message thread here) */
            if (lock.isLocked()) {
                p = pending;
                got = true;
            }
        }
        if (!got)
            pendingSet.store(true);                              /* busy: the next block */
        else {
            engine.setProgram(p);
            for (int i = 0; i < NPARAM; i++) {
                sent[i] = p.p[i];
                glide.to(i, (float)p.p[i], true);      /* (a whole program: no gliding) */
            }
        }
    }
    for (int i = 0; i < NPARAM; i++) {
        int v = (int)std::lround(params[i]->convertFrom0to1(params[i]->getValue()));
        if (v != sent[i]) {
            if (!glide.to(i, (float)v))
                engine.setParam(i, (float)v);
            sent[i] = (int16_t)v;
        }
    }
    glide.settle([&](int i, float v) { engine.setParam(i, v); });
    engine.setVcm(apvts.getRawParameterValue("vcm")->load() / 100.0f);
    engine.setFinish(apvts.getRawParameterValue("finish")->load() > 0.5f);
    {
        int s1, n1, s2, n2;
        fifo.prepareToRead(fifo.getNumReady(), s1, n1, s2, n2);
        auto run = [&](const Command &c) {
            switch (c.c) {
            case C_TRIG_DOWN: engine.trig(c.v, true); break;
            case C_TRIG_UP: engine.trig(c.v, false); break;
            case C_BUTTON: engine.button(c.v); break;
            case C_STEP: engine.setStep(c.v >> 8, (c.v & 255) - 128); break;
            case C_STEPVEL: engine.setStepVel(c.v >> 8, c.v & 255); break;
            case C_ARPTRIG: engine.setArpTrig(c.v); break;
            case C_PANIC: engine.panic(); break;
            default: break;
            }
        };
        for (int i = 0; i < n1; i++) run(cmds[(size_t)(s1 + i)]);
        for (int i = 0; i < n2; i++) run(cmds[(size_t)(s2 + i)]);
        fifo.finishedRead(n1 + n2);
    }
    double bpm = 120.0, ppq = 0.0;
    bool playing = false;
    if (auto *ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            if (auto b = pos->getBpm()) bpm = *b;
            playing = pos->getIsPlaying() && wrapperType != wrapperType_Standalone;
            if (auto q = pos->getPpqPosition()) ppq = *q;
        }
    engine.host(playing, ppq, bpm);
    uiMidi.removeNextBlockOfMessages(midi, n);
    int done = 0;
    auto renderPart = [&](int a, int b) {
        engine.render(nullptr, nullptr, L + a, R + a, b - a, nullptr);
    };
    auto renderTo = [&](int from, int to) {
        glide.render(to - from, [&](int i, float v) { engine.setParam(i, v); },
                     [&](int at, int k) { renderPart(from + at, from + at + k); });
    };
    for (const auto meta : midi) {
        int at = juce::jlimit(0, n, meta.samplePosition);
        if (at > done) {
            renderTo(done, at);
            done = at;
        }
        handleMidi(meta.getMessage());
    }
    if (n > done)
        renderTo(done, n);
    for (int c = 0; c < NCH; c++) {
        envLed[c].store(engine.envLed(c), std::memory_order_relaxed);
        lfoLed[c].store(engine.lfoLed(c), std::memory_order_relaxed);
        gateLed[c].store(engine.gateLed(c), std::memory_order_relaxed);
        seqOn[c].store(engine.seqRunning(c), std::memory_order_relaxed);
    }
    clockLed.store(engine.clockLed(), std::memory_order_relaxed);
    recOn.store(engine.recording(), std::memory_order_relaxed);
    stepNow.store(engine.stepShown(), std::memory_order_relaxed);
    for (int v = 0, i; (i = engine.takeStepChange(v)) != -1;) {
        if (i >= 0 && i < NSTEP) stepMirror[i].store(v);
        else if (i == -2) for (auto &s : stepMirror) s.store(ST_REST);
        else if (i == NSTEP) params[P_SEQLEN]->setValueNotifyingHost(params[P_SEQLEN]->convertTo0to1((float)v));
    }
    keysHeld.store(engine.keysDown(), std::memory_order_relaxed);
    meter.store(juce::jmax(main.getMagnitude(0, 0, n), meter.load() * 0.8f), std::memory_order_relaxed);
}

/* ------------------------------------------------------------------------------ state --- */
void GelenkbusfahrerProcessor::getStateInformation(juce::MemoryBlock &destData)
{
    auto state = apvts.copyState();
    state.setProperty("program", program, nullptr);
    state.setProperty("programName", getProgramName(program), nullptr);   /* (found by name if the list changed) */
    state.setProperty("uiScale", (double)uiScale.load(), nullptr);
    state.setProperty("uiScaleSet", uiScaleSet.load(), nullptr);
    state.setProperty("mpe", mpeOn.load(), nullptr);
    mpeSlide.save(state);
    state.setProperty("uiView", uiView.load(), nullptr);
    midiLearn.save(state, *this);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    auto *pg = xml->createNewChildElement("GELENKBUSFAHRERPROGRAM");
    programToXml(currentProgram(), *pg);
    swtd::reach::mark(*xml);
    copyXmlToBinary(*xml, destData);
}

void GelenkbusfahrerProcessor::setStateInformation(const void *data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(swtd::reach::upgraded(getXmlFromBinary(data, sizeInBytes), ENV_REACH, isEnvAmount));
    if (!xml || !xml->hasTagName(apvts.state.getType()))
        return;
    Program p;
    bool hasProg = false;
    if (auto *pg = xml->getChildByName("GELENKBUSFAHRERPROGRAM")) {
        hasProg = programFromXml(*pg, p);
        xml->removeChildElement(pg, true);
    }
    auto state = juce::ValueTree::fromXml(*xml);
    program = juce::jlimit(0, juce::jmax(0, programCount() - 1), (int)state.getProperty("program", 0));
    if (state.hasProperty("programName")) {   /* (a preset added or removed keeps the right one) */
        const auto want = state.getProperty("programName").toString();
        if (getProgramName(program) != want)
            for (int i = 0; i < programCount(); i++)
                if (getProgramName(i) == want) {
                    program = i;
                    break;
                }
    }
    state.removeProperty("programName", nullptr);
    program = juce::jlimit(0, juce::jmax(0, programCount() - 1), program);   /* (never past the list: COMPARE reads it) */
    uiScale = (float)(double)state.getProperty("uiScale", 0.9);
    uiScaleSet = (bool)state.getProperty("uiScaleSet", false);
    mpeOn = (bool)state.getProperty("mpe", false);
    mpeSlide.load(state);
    uiView = (int)state.getProperty("uiView", 0);
    midiLearn.load(state, *this);
    apvts.replaceState(state);
    if (hasProg) {
        for (int i = 0; i < NPARAM; i++)
            p.p[i] = (int16_t)value(i);
        applyProgram(p, false);
    }
}

namespace { struct UiKeep {
    juce::SharedResourcePointer<swtdkeep::Face> r0;
    juce::SharedResourcePointer<rvui::UiResources> r1;
};

} // namespace

juce::AudioProcessorEditor *GelenkbusfahrerProcessor::createEditor() {
    /* the drawn panel (knobs, keys, textures) kept while the plugin is loaded, not only while a window is open:
       closing and opening the editor draws nothing again (freed with this instance, on the message thread) */
    if (!uiKeep) uiKeep = std::make_shared<UiKeep>(); return new GelenkbusfahrerEditor(*this); }
juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new GelenkbusfahrerProcessor(); }
