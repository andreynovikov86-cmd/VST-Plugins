#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
class MixDelayProcessor final : public juce::AudioProcessor {
public:
    MixDelayProcessor();
    juce::AudioProcessorValueTreeState parameters;
    float value(const char* id) const {return parameters.getRawParameterValue(id)->load();}
    mixdelay::Settings settings() const;
    void setSyncFromEditor(bool);
    void setTappedIntervalFromEditor(double milliseconds);
    bool loadUserPreset(const juce::MemoryBlock&);
    juce::String getUserPresetId() const {const juce::ScopedLock lock(presetIdLock);return activeUserPresetId;}
    void setUserPresetId(const juce::String& id){const juce::ScopedLock lock(presetIdLock);activeUserPresetId=id;}
    void prepareToPlay(double,int) override;
    void releaseResources() override {}
    void reset() override {engine.reset();}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&,juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override {return true;}
    const juce::String getName() const override {return "MixDelay";}
    bool acceptsMidi() const override {return false;}
    bool producesMidi() const override {return false;}
    double getTailLengthSeconds() const override;
    int getNumPrograms() override {return 9;}
    int getCurrentProgram() override {return currentProgram.load();}
    void setCurrentProgram(int) override;
    const juce::String getProgramName(int) override;
    void changeProgramName(int,const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*,int) override;
    juce::AudioProcessorParameter* getBypassParameter() const override {return parameters.getParameter("bypass");}
    std::atomic<float> reduction{0};
    std::atomic<double> tempo{120};
    std::atomic<bool> hostTempo{false};
private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    void process(juce::AudioBuffer<float>&,bool);
    mixdelay::Engine engine;
    std::atomic<int> currentProgram{0};
    mutable juce::CriticalSection presetIdLock;
    juce::String activeUserPresetId;
};
