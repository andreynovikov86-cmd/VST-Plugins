#include "PluginProcessor.h"
#include "PluginEditor.h"
namespace {
std::array<int,2> closestDivision(double ms,double bpm,int oldNote,int oldRhythm){
    std::array<int,2> result{{oldNote,oldRhythm}};double error=std::abs(mixdelay::timeMs(oldNote,oldRhythm,bpm)-ms);
    for(int note=0;note<7;++note)for(int rhythm=0;rhythm<3;++rhythm){const double candidate=std::abs(mixdelay::timeMs(note,rhythm,bpm)-ms);if(candidate+1.e-7<error){error=candidate;result={{note,rhythm}};}}
    return result;
}
}
juce::AudioProcessorValueTreeState::ParameterLayout MixDelayProcessor::layout(){
    juce::AudioProcessorValueTreeState::ParameterLayout p;
    auto choice=[&](const char* id,const char* name,juce::StringArray items,int v){p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{id,1},name,items,v));};
    choice("character","Character",{"Digital","Tape","Plex"},0);
    choice("mode","Stereo mode",{"Stereo","Wide","Ping Pong"},0);
    choice("reverbType","Reverb type",{"Hall","Plate"},0);
    for(const auto* side:{"L","R"}){
        choice((juce::String("note")+side).toRawUTF8(),(juce::String("Note ")+side).toRawUTF8(),{"1/1","1/2","1/4","1/8","1/16","1/32","1/64"},2);
        choice((juce::String("rhythm")+side).toRawUTF8(),(juce::String("Rhythm ")+side).toRawUTF8(),{"Straight","Dotted","Triplet"},0);
    }
    p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"sync",1},"Sync",true));
    p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"link",1},"Link L/R",true));
    p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"bypass",1},"Bypass",false));
    auto add=[&](const char* id,const char* name,float a,float b,float v,const char* unit,float centre=0.f,float step=.01f){
        juce::NormalisableRange<float> range(a,b,step);if(centre>a&&centre<b)range.setSkewForCentre(centre);
        p.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{id,1},name,range,v,
            juce::AudioParameterFloatAttributes().withLabel(unit)));
    };
    add("timeL","Time L",1,18000,375,"ms",500);add("timeR","Time R",1,18000,500,"ms",500);
    add("bpm","Manual tempo",20,300,120,"BPM");
    add("feedback","Feedback",0,95,35,"%",0,1);add("hpf","HPF",20,2000,20,"Hz",200);add("lpf","LPF",500,20000,20000,"Hz",5000);
    add("duck","Ducking",0,24,0,"dB");add("attack","Duck attack",.1f,100,5,"ms",10);add("release","Duck release",10,2000,250,"ms",250);
    add("reverb","Reverb",0,100,0,"%",0,1);add("decay","Reverb decay",.3f,8,2,"s",2);
    add("mix","Mix",0,100,100,"%",0,1);add("output","Level",-60,12,0,"dB");
    return p;
}
MixDelayProcessor::MixDelayProcessor():AudioProcessor(BusesProperties().withInput("Input",juce::AudioChannelSet::stereo(),true).withOutput("Output",juce::AudioChannelSet::stereo(),true)),parameters(*this,nullptr,"MixDelayState",layout()){}
bool MixDelayProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    const auto out=l.getMainOutputChannelSet(),in=l.getMainInputChannelSet();
    return (in==juce::AudioChannelSet::mono()&&(out==in||out==juce::AudioChannelSet::stereo())) || (in==juce::AudioChannelSet::stereo()&&out==in);
}
mixdelay::Settings MixDelayProcessor::settings() const {
    mixdelay::Settings s;
    s.character=static_cast<int>(value("character"));s.mode=static_cast<int>(value("mode"));s.reverbType=static_cast<int>(value("reverbType"));
    s.noteL=static_cast<int>(value("noteL"));s.noteR=static_cast<int>(value("noteR"));s.rhythmL=static_cast<int>(value("rhythmL"));s.rhythmR=static_cast<int>(value("rhythmR"));
    s.sync=value("sync")>.5f;s.link=value("link")>.5f;s.bypass=value("bypass")>.5f;
    s.timeL=value("timeL");s.timeR=value("timeR");s.feedback=value("feedback");s.hpf=value("hpf");s.lpf=value("lpf");
    s.duck=value("duck");s.attack=value("attack");s.release=value("release");s.reverb=value("reverb");s.decay=value("decay");s.mix=value("mix");s.output=value("output");s.bpm=tempo.load();return s;
}
void MixDelayProcessor::prepareToPlay(double rate,int){engine.prepare(rate);setLatencySamples(0);}
void MixDelayProcessor::setSyncFromEditor(bool enabled){
    const auto s=settings();if(s.sync==enabled)return;
    const auto set=[this](const char* id,float value){auto* p=parameters.getParameter(id);const float next=p->convertTo0to1(value);if(std::abs(next-p->getValue())<1.e-7f)return;p->beginChangeGesture();p->setValueNotifyingHost(next);p->endChangeGesture();};
    if(!enabled){const auto ms=engine.times(s);set("timeL",float(ms[0]));set("timeR",float(ms[1]));}
    else {
        const auto l=closestDivision(s.timeL,s.bpm,s.noteL,s.rhythmL),r=(s.link||s.mode!=0)?l:closestDivision(s.timeR,s.bpm,s.noteR,s.rhythmR);
        set("noteL",float(l[0]));set("rhythmL",float(l[1]));set("noteR",float(r[0]));set("rhythmR",float(r[1]));
    }
    set("sync",enabled?1.f:0.f);
}
void MixDelayProcessor::setTappedIntervalFromEditor(double ms){
    if(!std::isfinite(ms)||ms<1||ms>18000)return;
    const auto s=settings();
    const auto set=[this](const char* id,float value){auto* p=parameters.getParameter(id);const float next=p->convertTo0to1(value);if(std::abs(next-p->getValue())<1.e-7f)return;p->beginChangeGesture();p->setValueNotifyingHost(next);p->endChangeGesture();};
    if(s.sync){
        const auto l=closestDivision(ms,s.bpm,s.noteL,s.rhythmL),r=(s.link||s.mode!=0)?l:closestDivision(ms,s.bpm,s.noteR,s.rhythmR);
        set("noteL",float(l[0]));set("rhythmL",float(l[1]));set("noteR",float(r[0]));set("rhythmR",float(r[1]));
    }else {set("timeL",float(ms));set("timeR",float(ms));}
}
double MixDelayProcessor::getTailLengthSeconds() const {
    const auto s=settings();const auto t=engine.times(s);
    const double repeats=s.feedback>0?1+std::ceil(std::log(.001)/std::log(std::clamp(s.feedback*.01,0.0001,.95))):1;
    const double colourCycle=s.character==2?.003:s.character==1?.0003333333333:0;
    const double cycle=(std::max(t[0],t[1])*.001+colourCycle)*(s.mode==2?2:1);
    return cycle*repeats+(s.mode==1?.013:0)+(s.reverb>0?s.decay:0)+.02;
}
void MixDelayProcessor::processBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer&){process(b,false);}
void MixDelayProcessor::processBlockBypassed(juce::AudioBuffer<float>& b,juce::MidiBuffer&){process(b,true);}
void MixDelayProcessor::process(juce::AudioBuffer<float>& b,bool bypassed){
    juce::ScopedNoDenormals noDenormals;
    double bpm=value("bpm");bool valid=false;
    if(auto* playHead=getPlayHead())if(auto pos=playHead->getPosition())if(auto t=pos->getBpm())if(std::isfinite(*t)&&*t>=20&&*t<=300){bpm=*t;valid=true;}
    tempo.store(bpm);hostTempo.store(valid);
    if(b.getNumChannels()==0)return;
    if(getTotalNumInputChannels()==1&&b.getNumChannels()>1)b.copyFrom(1,0,b,0,0,b.getNumSamples());
    auto s=settings();s.bypass=s.bypass||bypassed;
    engine.process(b.getWritePointer(0),b.getNumChannels()>1?b.getWritePointer(1):nullptr,b.getNumSamples(),s);
    reduction.store(engine.reduction());
}
const juce::String MixDelayProcessor::getProgramName(int i){
    static const juce::StringArray names{"Quarter","Dotted Eighth","Ping Pong","Slap","Wide Vocal","Dual Quarter + Eighth","Tape Echo","Plex Echo","Washed Hall"};
    return names[juce::jlimit(0,8,i)];
}
void MixDelayProcessor::setCurrentProgram(int i){
    i=juce::jlimit(0,8,i);currentProgram.store(i);setUserPresetId({});
    auto set=[&](const char* id,float v){auto* p=parameters.getParameter(id);p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(v));p->endChangeGesture();};
    set("character",0);set("mode",0);set("sync",1);set("link",1);set("noteL",2);set("noteR",2);set("rhythmL",0);set("rhythmR",0);
    set("timeL",375);set("timeR",500);set("feedback",35);set("hpf",20);set("lpf",20000);set("duck",0);set("attack",5);set("release",250);
    set("reverb",0);set("reverbType",0);set("decay",2);set("bypass",0);
    if(i==1){set("noteL",3);set("rhythmL",1);}
    if(i==2){set("mode",2);set("feedback",50);}
    if(i==3){set("sync",0);set("timeL",95);set("feedback",8);set("lpf",7000);}
    if(i==4){set("mode",1);set("noteL",3);set("duck",8);set("hpf",180);set("lpf",6500);set("reverb",15);}
    if(i==5){set("link",0);set("noteR",3);set("feedback",30);}
    if(i==6){set("character",1);set("feedback",48);set("lpf",9000);}
    if(i==7){set("character",2);set("feedback",50);set("hpf",100);}
    if(i==8){set("mode",1);set("reverb",60);set("decay",4.5f);set("feedback",55);set("duck",12);set("lpf",6500);}
}
bool MixDelayProcessor::loadUserPreset(const juce::MemoryBlock& b){
    auto xml=getXmlFromBinary(b.getData(),int(b.getSize()));if(!xml||!xml->hasTagName(parameters.state.getType()))return false;
    auto state=juce::ValueTree::fromXml(*xml);
    for(const auto* id:{"mix","output"}){auto node=state.getChildWithProperty("id",id);if(!node.isValid())return false;node.setProperty("value",value(id),nullptr);}
    currentProgram.store(juce::jlimit(0,8,int(state.getProperty("program",0))));parameters.replaceState(state);return true;
}
void MixDelayProcessor::getStateInformation(juce::MemoryBlock& b){auto state=parameters.copyState();state.setProperty("program",currentProgram.load(),nullptr);state.setProperty("userPreset",getUserPresetId(),nullptr);copyXmlToBinary(*state.createXml(),b);}
void MixDelayProcessor::setStateInformation(const void* data,int n){if(auto xml=getXmlFromBinary(data,n))if(xml->hasTagName(parameters.state.getType())){auto state=juce::ValueTree::fromXml(*xml);currentProgram.store(juce::jlimit(0,8,static_cast<int>(state.getProperty("program",0))));setUserPresetId(state.getProperty("userPreset").toString());parameters.replaceState(state);}}
juce::AudioProcessorEditor* MixDelayProcessor::createEditor(){return new MixDelayEditor(*this);}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new MixDelayProcessor;}
