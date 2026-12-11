#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>

namespace mixcomp {
inline constexpr int editorWidth=664;
inline constexpr int editorHeight=344;
inline constexpr double editorAspect=static_cast<double>(editorWidth)/editorHeight;
inline int heightForWidth(int width) noexcept {return juce::roundToInt(width/editorAspect);}

inline float meterBlend(float blendAt30Hz,double elapsedMs) noexcept {
    return static_cast<float>(-std::expm1(std::log1p(-blendAt30Hz)*elapsedMs*.03));
}

// A readable peak value for each 400 ms window; meter bars keep their fast ballistics.
struct MeterReadout {
    float value=-200.0f,pending=-200.0f;
    double elapsed=0;
    void reset(float db=-200.0f) noexcept {value=db;pending=-200.0f;elapsed=0;}
    void update(float db,double elapsedMs,bool active) noexcept {
        if(!active){reset();return;}
        pending=std::max(pending,std::isfinite(db)?db:-200.0f);
        elapsed+=std::max(0.0,elapsedMs);
        if(elapsed>=400.0){value=pending;pending=-200.0f;elapsed=std::fmod(elapsed,400.0);}
    }
};

inline juce::String meterText(float db) {return !std::isfinite(db)||db<=-140?juce::String::fromUTF8("−∞"):juce::String(db,1);}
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
        if(settingsFile.getParentDirectory().createDirectory().failed()||!settingsFile.replaceWithText(xml.toString()))return false;
        modified=settingsFile.getLastModificationTime();dirty=false;return true;
    }
    void reload() {
        if(dirty)return;
        if(auto xml=juce::XmlDocument::parse(settingsFile))if(xml->hasTagName("MixCompUI")){
            const auto value=juce::jlimit(mixcomp::editorWidth,2*mixcomp::editorWidth,xml->getIntAttribute("width",mixcomp::editorWidth));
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
