#pragma once
#include "PluginProcessor.h"
#include "UserPresets.h"
#include "TapTempo.h"

namespace mixdelay::ui {
constexpr int width=760,height=460,minWidth=608,minHeight=368,maxWidth=1140,maxHeight=690;
}
class DelayPresetSelector final : public juce::ComboBox {
public:
    std::function<void()> onOpen;
    void showPopup() override {if(onOpen)onOpen();juce::ComboBox::showPopup();}
};
class DelayLook final : public juce::LookAndFeel_V4 {
public:
    struct Palette {juce::Colour background,surface,ink,muted,line,track,accent,tint,accentInk,chromeSurface,chromeInk,chromeMuted,dialSurface,dialInk,dialTrack,dialAccent;};
    explicit DelayLook(float popupFontSize=0);
    const Palette& palette() const noexcept {return colours;}
    void drawRotarySlider(juce::Graphics&,int,int,int,int,float,float,float,juce::Slider&) override;
    void drawLinearSlider(juce::Graphics&,int,int,int,int,float,float,float,juce::Slider::SliderStyle,juce::Slider&) override;
    juce::Slider::SliderLayout getSliderLayout(juce::Slider&) override;
    juce::Label* createSliderTextBox(juce::Slider&) override;
    void drawButtonBackground(juce::Graphics&,juce::Button&,const juce::Colour&,bool,bool) override;
    void drawButtonText(juce::Graphics&,juce::TextButton&,bool,bool) override;
    void drawComboBox(juce::Graphics&,int,int,bool,int,int,int,int,juce::ComboBox&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
private:
    Palette colours;
    float popupSize=0;
};
class DelayControl final : public juce::Component {
public:
    enum class Style {amount,smallAmount,filter,inlineValue,dragValue};
    DelayControl(MixDelayProcessor&,const char*,const char*,Style);
    void resized() override;
    void lookAndFeelChanged() override;
    juce::Slider knob;
private:
    void mouseDoubleClick(const juce::MouseEvent&) override;
    Style style;
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};
class DelayTime final : public juce::Component {
public:
    DelayTime(MixDelayProcessor&,bool);
    void refresh();
    void resized() override;
    void lookAndFeelChanged() override;
    juce::Slider knob;
private:
    void mouseDoubleClick(const juce::MouseEvent&) override;
    juce::String id(bool rhythm=false) const;
    MixDelayProcessor& processor; bool right,sync=false,initial=true;
    juce::Label label;
    std::array<juce::TextButton,3> rhythms;
    juce::RangedAudioParameter* dragging=nullptr;
};
class MixDelayEditor final : public juce::AudioProcessorEditor,private juce::Timer {
public:
    explicit MixDelayEditor(MixDelayProcessor&);
    ~MixDelayEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    void refreshPresets();
    void selectCurrentPreset();
    void presetChanged();
    void presetNameDialog(bool rename);
    void deletePresetDialog();
    void presetError(const juce::Result&);
    MixDelayProcessor& processor;
    DelayLook look,modeLook{12};
    juce::Component canvas;
    DelayPresetSelector preset;
    juce::ComboBox mode;
    MixDelayUserPresets userPresets;
    std::vector<MixDelayUserPresets::Entry> userEntries;
    float lastReduction=-1;
    std::array<juce::TextButton,3> characterButtons;
    std::array<juce::TextButton,2> reverbButtons;
    std::unique_ptr<juce::ParameterAttachment> characterAttachment,reverbAttachment,syncAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAttachment;
    mixdelay::TapTempo tapTempo;
    double tapFlashUntil=0;
    bool tapWasSynced=false;
    juce::TextButton tap{"Tap"},sync{"Sync"},link{"Link"},bypass{"Bypass"};
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttons;
    DelayTime timeL,timeR;
    DelayControl feedback,hpf,lpf,duck,reverb,decay,mix,output,attack,release;
};
