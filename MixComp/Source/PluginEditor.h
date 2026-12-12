#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "UISettings.h"

class MixCompLook final : public juce::LookAndFeel_V4 {
public:
    MixCompLook();
    void drawRotarySlider(juce::Graphics&,int,int,int,int,float,float,float,juce::Slider&) override;
    void drawLinearSlider(juce::Graphics&,int,int,int,int,float,float,float,juce::Slider::SliderStyle,juce::Slider&) override;
    void drawButtonBackground(juce::Graphics&,juce::Button&,const juce::Colour&,bool,bool) override;
    void drawButtonText(juce::Graphics&,juce::TextButton&,bool,bool) override;
    void drawComboBox(juce::Graphics&,int,int,bool,int,int,int,int,juce::ComboBox&) override;
    juce::Slider::SliderLayout getSliderLayout(juce::Slider&) override;
    juce::Label* createSliderTextBox(juce::Slider&) override;
    void drawLabel(juce::Graphics&,juce::Label&) override;
    juce::Font getLabelFont(juce::Label&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
};

class MixCompControl final : public juce::Component {
public:
    MixCompControl(const juce::String& name,bool small=false);
    void bind(MixCompProcessor&,const juce::String& id);
    void resized() override;
private:
    bool mini;
    juce::Label label;
    juce::Slider knob;
    juce::String attachedID;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

class MixCompEditor final : public juce::AudioProcessorEditor, private juce::Timer, private juce::AsyncUpdater, private juce::ChangeListener {
public:
    explicit MixCompEditor(MixCompProcessor&);
    ~MixCompEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
private:
    class Bounds final : public juce::ComponentBoundsConstrainer {
    public:
        explicit Bounds(MixCompEditor&);
        void checkBounds(juce::Rectangle<int>&,const juce::Rectangle<int>&,const juce::Rectangle<int>&,bool,bool,bool,bool) override;
    private:
        MixCompEditor& editor;
    } bounds{*this};

    friend class MixCompLook;
    class GainSlider final : public juce::Slider {
    public:
        explicit GainSlider(bool leftMeter) : juce::Slider(juce::Slider::LinearVertical,juce::Slider::NoTextBox),isLeftMeter(leftMeter) {}
        double proportionOfLengthToValue(double position) override;
        double valueToProportionOfLength(double value) override;
        const bool isLeftMeter;
        float peak=-200,rms=-200;
    };

    void handleAsyncUpdate() override;
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void updateControls();
    void showPresetMenu();
    enum class PresetAction { save=1,load,exportFile,importFile };
    void chooseUserPreset(PresetAction);
    void useUserPreset(const juce::File&,PresetAction);
    void renamePreset(const juce::File&);
    void deletePreset(const juce::File&);
    void setDisplayedPreset(const juce::File&);
    void drawNeedle(juce::Graphics&,juce::Rectangle<float>,float,const juce::String&) const;
    void drawCurve(juce::Graphics&,const mixcomp::Channel&,int lane) const;
    MixCompProcessor& comp;
    juce::SharedResourcePointer<MixCompUISettings> settings;
    MixCompLook look;
    juce::Component content;
    std::array<std::unique_ptr<MixCompControl>,10> knobs;
    std::array<juce::TextButton,3> modeButtons;
    std::array<juce::TextButton,2> channelButtons;
    juce::TextButton presetButton{"Presets"},linkButton{"Link"},listenButton{"Listen"},bypassButton{"Bypass"};
    juce::ComboBox sidechain;
    std::unique_ptr<juce::FileChooser> presetChooser;
    std::unique_ptr<juce::AlertWindow> renameDialog;
    juce::File displayedPreset;
    GainSlider input{true},output{false};
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inputAttachment,outputAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;
    std::array<float,2> needles{}, detectorLevels{-200,-200};
    uint32_t lastMeterBlock=0;
    double lastMeterFrameMs=0,lastMeterActivityMs=0;
    int displayedBank=-1;
    float contentScale=1;
    int appliedWidth=mixcomp::editorWidth;
    bool ready=false,applyingSharedSize=false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MixCompEditor)
};
