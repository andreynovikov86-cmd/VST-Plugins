#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "CompressorEngine.h"
#include "ChannelParameters.h"

class MixCompProcessor final : public juce::AudioProcessor, private juce::AudioProcessorValueTreeState::Listener {
public:
    MixCompProcessor();
    ~MixCompProcessor() override;
    void prepareToPlay(double,int) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&,juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "MixComp"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 0; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int,const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*,int) override;
    bool saveUserPreset(const juce::File&);
    bool loadUserPreset(const juce::File&);
    bool importUserPreset(const juce::File& source,const juce::File& directory);
    static juce::Result renameUserPreset(const juce::File& source,const juce::String& name,juce::File& renamed);
    juce::AudioProcessorParameter* getBypassParameter() const override;
    juce::AudioProcessorValueTreeState parameters;
    std::atomic<int> selectedChannel{0};
    std::atomic<bool> listen{false};
    std::atomic<float> inputMeter{-200},outputMeter{-200};
    std::atomic<float> inputRmsMeter{-200},outputRmsMeter{-200};
    std::array<std::atomic<float>,2> reductionMeter{};
    std::array<std::atomic<float>,2> detectorMeter{-200.0f,-200.0f};
    std::atomic<uint32_t> meterBlockCount{0};
    mixcomp::Parameters readParameters() const noexcept;
    int selectedBank() const noexcept;
    void setActual(const juce::String& id,float value);
    void copyLinked(int mode,int source);
    static juce::String channelID(int bank,int key);
private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    bool restoreState(const void*,int,bool apply=true);
    void parameterChanged(const juce::String&,float) override;
    void process(juce::AudioBuffer<float>&,juce::MidiBuffer&,bool);
    void transferModeSettings(int from,int to);
    mixcomp::Engine engine;
    std::array<std::array<std::atomic<float>*,mixcomp::channelParameterCount>,5> channelValues{};
    std::array<std::array<juce::String,mixcomp::channelParameterCount>,5> channelIDs;
    std::array<std::atomic<float>*,7> globalValues{};
    std::atomic<int> previousMode{0};
    std::atomic<bool> updating{false};
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MixCompProcessor)
};
