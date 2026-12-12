#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>

namespace mixcomp {
inline constexpr int editorWidth=644;
inline constexpr int editorHeight=344;
inline constexpr double editorAspect=static_cast<double>(editorWidth)/editorHeight;
inline int heightForWidth(int width) noexcept {return juce::roundToInt(width/editorAspect);}

inline float meterBlend(float blendAt30Hz,double elapsedMs) noexcept {
    return static_cast<float>(-std::expm1(std::log1p(-blendAt30Hz)*elapsedMs*.03));
}

inline float signalMeterFraction(float db) noexcept {
    constexpr float ceiling=24.0f;
    constexpr float quietLevel=-96.0f;
    constexpr float quietFraction=.12f;
    constexpr float shape=1.65f;
    constexpr float span=ceiling-quietLevel;
    constexpr float tailLength=quietFraction*span/((1.0f-quietFraction)*shape);
    // The engine reports -200 dB for digital silence. Expand the working levels above the quiet tail.
    if(std::isnan(db)||db<=-200.0f) return 0.0f;
    if(db<quietLevel) return quietFraction*std::exp((db-quietLevel)/tailLength);
    const auto distance=(ceiling-std::min(db,ceiling))/span;
    return 1.0f-(1.0f-quietFraction)*std::pow(distance,shape);
}

}

// UI-only preferences. Never called from the audio thread or stored in presets.
class MixCompUISettings final : public juce::ChangeBroadcaster, private juce::Timer {
public:
    explicit MixCompUISettings(juce::File file=defaultFile()):settingsFile(std::move(file)) { reload();startTimer(250); }
    ~MixCompUISettings() override {stopTimer();save();}
    int getWidth() const noexcept {return width;}
    void setWidth(int value) {
        value=juce::jlimit(mixcomp::editorWidth,2*mixcomp::editorWidth,value);if(width==value)return;
        width=value;dirty=true;lastEdit=juce::Time::getMillisecondCounterHiRes();sendChangeMessage();
    }
    bool save() {
        if(!dirty)return true;
        juce::XmlElement xml("MixCompUI");xml.setAttribute("width",width);
        xml.setAttribute("baseWidth",mixcomp::editorWidth);
        if(settingsFile.getParentDirectory().createDirectory().failed()||!settingsFile.replaceWithText(xml.toString()))return false;
        modified=settingsFile.getLastModificationTime();dirty=false;return true;
    }
    void reload() {
        if(dirty)return;
        if(auto xml=juce::XmlDocument::parse(settingsFile))if(xml->hasTagName("MixCompUI")){
            const auto baseWidth=std::max(1,xml->getIntAttribute("baseWidth",664));
            const auto zoom=juce::jlimit(1.0,2.0,static_cast<double>(xml->getIntAttribute("width",baseWidth))/baseWidth);
            const auto value=juce::roundToInt(mixcomp::editorWidth*zoom);
            if(value!=width){width=value;sendChangeMessage();}
        }
        modified=settingsFile.getLastModificationTime();
    }
    static juce::File defaultFile() {
       #if MIXCOMP_TESTING
        static const auto file=juce::File::createTempFile("-MixCompUI.xml");return file;
       #else
        auto folder=juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        folder=folder.getChildFile("Application Support");
       #endif
        return folder.getChildFile("Andrey Novikov/MixComp/ui.xml");
       #endif
    }
private:
    void timerCallback() override {
        if(dirty){if(juce::Time::getMillisecondCounterHiRes()-lastEdit>350)save();}
        else if(settingsFile.getLastModificationTime()!=modified)reload();
    }
    juce::File settingsFile;
    juce::Time modified;
    int width=mixcomp::editorWidth;
    bool dirty=false;
    double lastEdit=0;
};
