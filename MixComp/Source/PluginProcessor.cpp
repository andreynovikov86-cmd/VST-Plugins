#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <filesystem>
#if JUCE_MAC
 #include <cerrno>
 #include <stdio.h>
#endif
#include <set>

namespace {
constexpr int maxStateBytes=1024*1024;
juce::MemoryBlock readPresetFile(const juce::File& file) {
    juce::FileInputStream stream(file);
    juce::MemoryBlock state;
    if(stream.openedOk()&&stream.getTotalLength()<=maxStateBytes)
        stream.readIntoMemoryBlock(state,maxStateBytes+1);
    return state;
}

bool writePresetFile(const juce::File& file,const juce::MemoryBlock& state,bool overwrite) {
    if(state.isEmpty()) return false;
    juce::TemporaryFile pending(file,juce::TemporaryFile::useHiddenFile);
    {
        juce::FileOutputStream stream(pending.getFile());
        if(!stream.openedOk()||!stream.write(state.getData(),state.getSize())) return false;
        stream.flush();
        if(stream.getStatus().failed()) return false;
    }
    if(overwrite) return pending.overwriteTargetFileWithTemporary();

    // Publish the complete file without replacing a preset added by another instance.
    std::error_code error;
    std::filesystem::create_hard_link(
        std::filesystem::u8path(pending.getFile().getFullPathName().toRawUTF8()),
        std::filesystem::u8path(file.getFullPathName().toRawUTF8()),error);
    return !error;
}

const std::array<const char*,7> globals{"input","output","mode","dualLink","msLink","external","bypass"};
juce::NormalisableRange<float> range(float lo,float hi,float step,float centre=0) {
    juce::NormalisableRange<float> r{lo,hi,step};if(centre>lo&&centre<hi)r.setSkewForCentre(centre);return r;
}

}
juce::String MixCompProcessor::channelID(int bank,int key) { return juce::String(mixcomp::banks[static_cast<size_t>(bank)])+"."+mixcomp::keys[static_cast<size_t>(key)]; }
juce::AudioProcessorValueTreeState::ParameterLayout MixCompProcessor::layout() {
    juce::AudioProcessorValueTreeState::ParameterLayout result;
    auto add=[&](const juce::String& id,const juce::String& name,juce::NormalisableRange<float> r,float v,const juce::String& unit){
        auto attributes=juce::AudioParameterFloatAttributes().withLabel(unit)
            .withStringFromValueFunction([id](float value,int){const auto key=id.fromFirstOccurrenceOf(".",false,false);if((key=="hpf"&&value<.5f)||(key=="lpf"&&value>=19999))return juce::String("Off");if(key=="ratio")return juce::String(value,1)+":1";if(key=="attack"||key=="rms")return juce::String(value,1)+" ms";if(key=="release")return juce::String(juce::roundToInt(value))+" ms";if(key=="mix")return juce::String(juce::roundToInt(value))+" %";if(key=="hpf"||key=="lpf")return value>=1000?juce::String(value/1000,1)+" k":juce::String(juce::roundToInt(value))+" Hz";return juce::String(value,1);})
            .withValueFromStringFunction([id](const juce::String& s){if(s.containsIgnoreCase("off"))return id.endsWith("lpf")?20000.0f:0.0f;return s.getFloatValue()*(s.containsIgnoreCase("k")?1000.0f:1.0f);});
        result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{id,1},name,r,v,attributes));
    };
    add("input","Input",range(-24,24,.1f),0,"dB");add("output","Output",range(-24,24,.1f),0,"dB");
    result.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"mode",1},"Mode",juce::StringArray{"Stereo","Dual Mono","M/S"},0));
    for(const auto& item:std::array<std::pair<const char*,const char*>,4>{{{"dualLink","Dual Mono Link"},{"msLink","M/S Link"},{"external","External Sidechain"},{"bypass","Bypass"}}})
        result.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{item.first,1},item.second,juce::String(item.first).endsWith("Link")));
    const std::array<juce::NormalisableRange<float>,9> ranges{range(-60,0,.1f),range(1,20,.1f,4),range(.1f,200,.1f,10),range(10,2000,1,150),range(0,18,.1f),range(0,50,.1f),range(0,100,.1f),range(0,500,1,100),range(1000,20000,10,6000)};
    const std::array<const char*,9> units{"dB",":1","ms","ms","dB","ms","%","Hz","Hz"};
    const auto defaults=mixcomp::values(mixcomp::Channel{});
    for(int bank=0;bank<5;++bank)for(int key=0;key<9;++key)add(channelID(bank,key),juce::String(mixcomp::banks[static_cast<size_t>(bank)]).toUpperCase()+" "+mixcomp::labels[static_cast<size_t>(key)],ranges[static_cast<size_t>(key)],defaults[static_cast<size_t>(key)],units[static_cast<size_t>(key)]);
    for(int bank=0;bank<5;++bank){
        add(channelID(bank,9),juce::String(mixcomp::banks[static_cast<size_t>(bank)]).toUpperCase()+" Make Up",range(-24,24,.1f),0,"dB");
    }
    return result;
}
MixCompProcessor::MixCompProcessor():AudioProcessor(BusesProperties().withInput("Input",juce::AudioChannelSet::stereo(),true).withOutput("Output",juce::AudioChannelSet::stereo(),true).withInput("Sidechain",juce::AudioChannelSet::stereo(),false)),parameters(*this,nullptr,"MixCompState",layout()) {
    for(size_t i=0;i<globals.size();++i){globalValues[i]=parameters.getRawParameterValue(globals[i]);parameters.addParameterListener(globals[i],this);}
    for(int bank=0;bank<5;++bank)for(int key=0;key<mixcomp::channelParameterCount;++key){auto& id=channelIDs[static_cast<size_t>(bank)][static_cast<size_t>(key)];id=channelID(bank,key);channelValues[static_cast<size_t>(bank)][static_cast<size_t>(key)]=parameters.getRawParameterValue(id);parameters.addParameterListener(id,this);}
}
MixCompProcessor::~MixCompProcessor(){for(const auto* id:globals)parameters.removeParameterListener(id,this);for(const auto& bank:channelIDs)for(const auto& id:bank)parameters.removeParameterListener(id,this);}
bool MixCompProcessor::isBusesLayoutSupported(const BusesLayout& b) const {
    const auto main=b.getMainInputChannelSet();if((main!=juce::AudioChannelSet::mono()&&main!=juce::AudioChannelSet::stereo())||b.getMainOutputChannelSet()!=main)return false;
    if(b.inputBuses.size()>1){const auto side=b.getChannelSet(true,1);if(!side.isDisabled()&&side!=juce::AudioChannelSet::mono()&&side!=juce::AudioChannelSet::stereo())return false;}return true;
}
mixcomp::Parameters MixCompProcessor::readParameters() const noexcept {
    mixcomp::Parameters p;
    for(size_t b=0;b<5;++b){std::array<float,mixcomp::channelParameterCount> values{};for(size_t k=0;k<mixcomp::channelParameterCount;++k)values[k]=channelValues[b][k]->load(std::memory_order_relaxed);p.channels[b]=mixcomp::fromValues(values);}
    p.input=globalValues[0]->load();p.output=globalValues[1]->load();p.mode=static_cast<mixcomp::Mode>(juce::jlimit(0,2,juce::roundToInt(globalValues[2]->load())));
    p.external=globalValues[5]->load()>.5f;p.bypass=globalValues[6]->load()>.5f;p.listen=listen.load();p.listenBank=selectedBank();p.rendering=isNonRealtime();return p;
}
int MixCompProcessor::selectedBank() const noexcept { const auto mode=juce::roundToInt(globalValues[2]->load());return mode==0?0:(mode==1?1:3)+juce::jlimit(0,1,selectedChannel.load()); }
void MixCompProcessor::prepareToPlay(double rate,int) {
    setLatencySamples(0);
    engine.prepare(std::isfinite(rate)?rate:44100.0,readParameters());
}
void MixCompProcessor::processBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer& m){process(b,m,false);}
void MixCompProcessor::processBlockBypassed(juce::AudioBuffer<float>& b,juce::MidiBuffer& m){process(b,m,true);}
void MixCompProcessor::process(juce::AudioBuffer<float>& buffer,juce::MidiBuffer& midi,bool forceBypass){
    juce::ScopedNoDenormals noDenormals;midi.clear();auto main=getBusBuffer(buffer,false,0);
    std::array<const float*,2> sidePointers{};int sideCount=0;
    if(getBusCount(true)>1&&getBus(true,1)->isEnabled()){auto side=getBusBuffer(buffer,true,1);sideCount=juce::jmin(2,side.getNumChannels());for(int i=0;i<sideCount;++i)sidePointers[static_cast<size_t>(i)]=side.getReadPointer(i);}
    engine.setParameters(readParameters());
    engine.process(main.getArrayOfWritePointers(),main.getNumChannels(),main.getNumSamples(),
                   sidePointers.data(),sideCount,forceBypass);
    const auto& meter=engine.getMeter();
    inputMeter.store(meter.input,std::memory_order_relaxed);
    outputMeter.store(meter.output,std::memory_order_relaxed);
    inputRmsMeter.store(meter.inputRms,std::memory_order_relaxed);
    outputRmsMeter.store(meter.outputRms,std::memory_order_relaxed);
    for(size_t channel=0;channel<2;++channel) {
        reductionMeter[channel].store(meter.reduction[channel],std::memory_order_relaxed);
        detectorMeter[channel].store(meter.detectorDb[channel],std::memory_order_relaxed);
    }
    if(main.getNumSamples()>0) meterBlockCount.fetch_add(1,std::memory_order_release);
}
void MixCompProcessor::setActual(const juce::String& id,float value){if(auto* p=parameters.getParameter(id))p->setValueNotifyingHost(p->convertTo0to1(value));}
void MixCompProcessor::copyLinked(int mode,int source){
    const auto first=mode==1?1:3,a=first+juce::jlimit(0,1,source),b=first+1-juce::jlimit(0,1,source);
    for(size_t k=0;k<mixcomp::channelParameterCount;++k)setActual(channelIDs[static_cast<size_t>(b)][k],channelValues[static_cast<size_t>(a)][k]->load());
}
void MixCompProcessor::transferModeSettings(int from,int to){
    if(from==to)return;
    const int selected=juce::jlimit(0,1,selectedChannel.load());
    const auto source=from==0?0:(from==1?1:3);
    const auto destination=to==0?0:(to==1?1:3);
    std::array<std::array<float,mixcomp::channelParameterCount>,2> snapshot{};
    for(int ch=0;ch<2;++ch)for(size_t k=0;k<mixcomp::channelParameterCount;++k)snapshot[static_cast<size_t>(ch)][k]=channelValues[static_cast<size_t>(source+(from==0?0:ch))][k]->load();
    if(to==0){for(size_t k=0;k<mixcomp::channelParameterCount;++k)setActual(channelIDs[0][k],snapshot[static_cast<size_t>(selected)][k]);selectedChannel.store(0);}
    else {
        for(int ch=0;ch<2;++ch)for(size_t k=0;k<mixcomp::channelParameterCount;++k)setActual(channelIDs[static_cast<size_t>(destination+ch)][k],snapshot[static_cast<size_t>(ch)][k]);
        if(from!=0)setActual(to==1?"dualLink":"msLink",globalValues[static_cast<size_t>(from==1?3:4)]->load());
    }
}
void MixCompProcessor::parameterChanged(const juce::String& id,float value){
    if(updating.exchange(true))return;
    if(id=="mode"){const int next=juce::jlimit(0,2,juce::roundToInt(value));transferModeSettings(previousMode.exchange(next),next);}
    else if((id=="dualLink"||id=="msLink")&&value>.5f)copyLinked(id=="dualLink"?1:2,selectedChannel.load());
    else {
        for(int b=1;b<5;++b){if(globalValues[static_cast<size_t>(b<3?3:4)]->load()<=.5f)continue;
            for(int k=0;k<mixcomp::channelParameterCount;++k)if(id==channelIDs[static_cast<size_t>(b)][static_cast<size_t>(k)]){const int partner=(b==1||b==3)?b+1:b-1;setActual(channelIDs[static_cast<size_t>(partner)][static_cast<size_t>(k)],value);}
        }
    }
    updating.store(false);
}
juce::AudioProcessorParameter* MixCompProcessor::getBypassParameter() const {return parameters.getParameter("bypass");}
void MixCompProcessor::getStateInformation(juce::MemoryBlock& dest) {
    auto state=parameters.copyState();
    state.setProperty("schema",3,nullptr);
    state.setProperty("selectedChannel",selectedChannel.load(),nullptr);
    state.removeProperty("editorWidth",nullptr);
    if(auto xml=state.createXml()) copyXmlToBinary(*xml,dest);
}
void MixCompProcessor::setStateInformation(const void* data,int size) {
    restoreState(data,size);
}

bool MixCompProcessor::saveUserPreset(const juce::File& file) {
    juce::MemoryBlock state;
    getStateInformation(state);
    return writePresetFile(file,state,true);
}

bool MixCompProcessor::loadUserPreset(const juce::File& file) {
    const auto state=readPresetFile(file);
    if(!restoreState(state.getData(),static_cast<int>(state.getSize()))) return false;
    updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
    return true;
}

bool MixCompProcessor::importUserPreset(const juce::File& source,const juce::File& directory) {
    const auto state=readPresetFile(source);
    if(!restoreState(state.getData(),static_cast<int>(state.getSize()),false)) return false;
    if(source.getParentDirectory()==directory&&source.hasFileExtension(".mixcomp")) return true;
    if(directory.createDirectory().failed()) return false;

    const auto target=directory.getNonexistentChildFile(source.getFileNameWithoutExtension(),".mixcomp");
    return writePresetFile(target,state,false);
}

juce::Result MixCompProcessor::renameUserPreset(const juce::File& source,const juce::String& name,juce::File& renamed) {
    constexpr auto extension=".mixcomp";
    auto stem=name.trim();
    if(stem.endsWithIgnoreCase(extension)) stem=stem.dropLastCharacters(8).trimEnd();
    if(stem.isEmpty()||stem.startsWithChar('.')||stem.containsAnyOf("/\\:"))
        return juce::Result::fail("Enter a valid preset name.");

    if(!source.existsAsFile()||!source.hasFileExtension(extension))
        return juce::Result::fail("The preset file is missing.");

    const auto target=source.getSiblingFile(stem+extension);
    if(source.getFullPathName()==target.getFullPathName()) {
        renamed=source;
        return juce::Result::ok();
    }
   #if JUCE_MAC
    if(::renamex_np(source.getFullPathName().toRawUTF8(),target.getFullPathName().toRawUTF8(),RENAME_EXCL)!=0)
        return juce::Result::fail(errno==EEXIST?"A preset with that name already exists.":"The preset could not be renamed.");
   #else
    std::error_code error;
    std::filesystem::create_hard_link(
        std::filesystem::u8path(source.getFullPathName().toRawUTF8()),
        std::filesystem::u8path(target.getFullPathName().toRawUTF8()),error);
    if(error)
        return juce::Result::fail(error==std::errc::file_exists?"A preset with that name already exists.":"The preset could not be renamed.");
    if(!source.deleteFile()) {
        target.deleteFile();
        return juce::Result::fail("The original preset name could not be removed.");
    }
   #endif
    renamed=target;
    return juce::Result::ok();
}

bool MixCompProcessor::restoreState(const void* data,int size,bool apply){
    if(!data||size<=0||size>maxStateBytes)return false;auto xml=getXmlFromBinary(data,size);
    if(!xml||!xml->hasTagName("MixCompState"))return false;auto state=juce::ValueTree::fromXml(*xml);
    const int schema=static_cast<int>(state.getProperty("schema",0));
    const auto parameterCount=static_cast<int>(globals.size()+mixcomp::banks.size()*mixcomp::channelParameterCount);
    const auto expectedCount=schema==1?53:schema==2?63:schema==3?parameterCount:0;
    if(expectedCount==0||state.getNumChildren()!=expectedCount) return false;

    std::set<juce::String> seen;
    const auto isRetiredAutoGain=[schema](const juce::String& id) {
        if(id=="autoGain") return schema<3;
        return schema==2&&std::any_of(mixcomp::banks.begin(),mixcomp::banks.end(),
            [&id](const char* bank){return id==juce::String(bank)+".autoGain";});
    };
    for(int index=state.getNumChildren()-1;index>=0;--index) {
        auto child=state.getChild(index);
        if(!child.hasType("PARAM")||!child.hasProperty("id")||!child.hasProperty("value")) return false;
        const auto id=child["id"].toString();
        const auto value=static_cast<float>(child["value"]);
        if(!std::isfinite(value)||!seen.insert(id).second) return false;
        if(isRetiredAutoGain(id)) {
            state.removeChild(index,nullptr);
        } else {
            auto* p=parameters.getParameter(id);
            if(p==nullptr|| (schema==1&&id.endsWith(".makeup"))) return false;
            child.setProperty("value",p->convertFrom0to1(p->convertTo0to1(value)),nullptr);
        }
    }
    if(schema==1) {
        for(int bank=0;bank<static_cast<int>(mixcomp::banks.size());++bank) {
            juce::ValueTree makeup("PARAM");
            makeup.setProperty("id",channelID(bank,9),nullptr);
            makeup.setProperty("value",0.0f,nullptr);
            state.addChild(makeup,-1,nullptr);
        }
    }
    if(state.getNumChildren()!=parameterCount) return false;
    if(!apply) return true;

    state.setProperty("schema",3,nullptr);
    for(const auto* property:{"program","programKey","matchGainMode","matchGainApplied","matchGainDb",
                              "matchGainCalibrationDb","matchGainReplacedLegacy"})
        state.removeProperty(property,nullptr);
    updating.store(true);parameters.replaceState(state);previousMode.store(juce::jlimit(0,2,juce::roundToInt(globalValues[2]->load())));selectedChannel.store(juce::jlimit(0,1,static_cast<int>(state.getProperty("selectedChannel",0))));
    if(globalValues[3]->load()>.5f)copyLinked(1,0);if(globalValues[4]->load()>.5f)copyLinked(2,0);updating.store(false);
    listen.store(false);
    return true;
}
juce::AudioProcessorEditor* MixCompProcessor::createEditor(){return new MixCompEditor(*this);}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new MixCompProcessor();}
