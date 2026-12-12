#include "UserPresets.h"
juce::File MixDelayUserPresets::defaultDirectory(){
    const auto isolated=juce::SystemStats::getEnvironmentVariable("MIXDELAY_PRESETS_DIR",{});
    if(isolated.isNotEmpty())return juce::File(isolated);
    const auto appData=juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
   #if JUCE_WINDOWS
    return appData.getChildFile("MixDelay/Presets");
   #else
    return appData.getChildFile("Application Support/MixDelay/Presets");
   #endif
}
bool MixDelayUserPresets::validId(const juce::String& id) const {return id.length()==32&&id.containsOnly("0123456789abcdef");}
std::vector<MixDelayUserPresets::Entry> MixDelayUserPresets::list() const {
    std::vector<Entry> result;
    for(const auto& f:folder.findChildFiles(juce::File::findFiles,false,"*.mixdelaypreset")){
        const auto id=f.getFileNameWithoutExtension();if(!validId(id))continue;
        auto xml=juce::XmlDocument::parse(f);if(xml&&xml->hasTagName("MixDelayUserPreset")&&xml->getStringAttribute("name").isNotEmpty())result.push_back({id,xml->getStringAttribute("name")});
    }
    std::sort(result.begin(),result.end(),[](const auto& a,const auto& b){return a.name.compareNatural(b.name)<0;});return result;
}
juce::Result MixDelayUserPresets::write(const juce::String& id,const juce::String& name,const juce::MemoryBlock& state){
    if(!validId(id))return juce::Result::fail("Invalid preset ID");
    const auto title=name.trim();if(title.isEmpty()||title.length()>80)return juce::Result::fail("Enter a preset name (1–80 characters).");
    for(const auto& item:list())if(item.id!=id&&item.name.equalsIgnoreCase(title))return juce::Result::fail("A preset with this name already exists. Use Save to replace it.");
    if(state.getSize()==0||state.getSize()>1024*1024)return juce::Result::fail("Invalid preset state");
    auto stateXml=juce::AudioProcessor::getXmlFromBinary(state.getData(),int(state.getSize()));if(!stateXml||!stateXml->hasTagName("MixDelayState"))return juce::Result::fail("Invalid MixDelay preset state");
    auto directory=folder.createDirectory();if(directory.failed())return directory;
    juce::XmlElement xml("MixDelayUserPreset");xml.setAttribute("version",1);xml.setAttribute("name",title);xml.setAttribute("state",state.toBase64Encoding());
    juce::TemporaryFile temporary(file(id));if(!xml.writeTo(temporary.getFile())||!temporary.overwriteTargetFileWithTemporary())return juce::Result::fail("Could not write the preset file.");
    return juce::Result::ok();
}
juce::Result MixDelayUserPresets::save(const juce::String& name,const juce::MemoryBlock& state,juce::String& id){
    const auto next=id.isEmpty()?juce::Uuid().toString():id;auto result=write(next,name,state);if(result.wasOk())id=next;return result;
}
juce::Result MixDelayUserPresets::load(const juce::String& id,juce::MemoryBlock& state) const {
    if(!validId(id))return juce::Result::fail("Invalid preset ID");auto xml=juce::XmlDocument::parse(file(id));
    if(!xml||!xml->hasTagName("MixDelayUserPreset")||!state.fromBase64Encoding(xml->getStringAttribute("state")))return juce::Result::fail("Could not read the preset.");
    auto parsed=juce::AudioProcessor::getXmlFromBinary(state.getData(),int(state.getSize()));if(!parsed||!parsed->hasTagName("MixDelayState"))return juce::Result::fail("Invalid MixDelay preset state");return juce::Result::ok();
}
juce::Result MixDelayUserPresets::rename(const juce::String& id,const juce::String& name){juce::MemoryBlock state;auto result=load(id,state);return result.failed()?result:write(id,name,state);}
juce::Result MixDelayUserPresets::remove(const juce::String& id){if(!validId(id)||!file(id).existsAsFile())return juce::Result::fail("Preset not found");return file(id).deleteFile()?juce::Result::ok():juce::Result::fail("Could not delete the preset.");}
