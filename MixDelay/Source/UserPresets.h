#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

// UI/file-thread only. Host programs stay the nine stable factory programs.
class MixDelayUserPresets {
public:
    struct Entry {juce::String id,name;};
    explicit MixDelayUserPresets(juce::File directory=defaultDirectory()):folder(std::move(directory)){}
    static juce::File defaultDirectory();
    std::vector<Entry> list() const;
    juce::Result save(const juce::String& name,const juce::MemoryBlock& state,juce::String& id);
    juce::Result load(const juce::String& id,juce::MemoryBlock& state) const;
    juce::Result rename(const juce::String& id,const juce::String& name);
    juce::Result remove(const juce::String& id);
private:
    bool validId(const juce::String&) const;
    juce::File file(const juce::String& id) const {return folder.getChildFile(id+".mixdelaypreset");}
    juce::Result write(const juce::String& id,const juce::String& name,const juce::MemoryBlock& state);
    juce::File folder;
};
