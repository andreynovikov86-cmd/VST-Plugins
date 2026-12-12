#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <iostream>
#include <random>
#include <chrono>
#include <limits>

#if JUCE_MAC
int resizeHostChecks(const juce::String&);
#endif
namespace {
int failures=0,checks=0;
void check(bool condition,const char* name){++checks;if(!condition){++failures;std::cerr<<"FAIL: "<<name<<'\n';}}
double difference(const std::vector<float>& a,const std::vector<float>& b){double d=0;for(size_t i=0;i<a.size();++i)d=std::max(d,std::abs(static_cast<double>(a[i]-b[i])));return d;}
struct Render { std::vector<float> left,right;mixcomp::Meter meter; };
Render render(mixcomp::Parameters p,double rate=48000,double seconds=2,float left=.5f,float right=.2f,float key=0){
    const auto count=static_cast<size_t>(rate*seconds);Render r;r.left.resize(count);r.right.resize(count);std::vector<float> side(count);
    for(size_t i=0;i<count;++i){const auto t=static_cast<double>(i)/rate;r.left[i]=left*static_cast<float>(std::sin(6.283185307179586*137*t));r.right[i]=right*static_cast<float>(std::sin(6.283185307179586*193*t));side[i]=key*static_cast<float>(std::sin(6.283185307179586*43*t));}
    mixcomp::Engine engine;engine.prepare(rate,p);
    const int sizes[]{1,17,64,511,4096,127};size_t offset=0;int block=0;
    while(offset<count){const int n=std::min(sizes[block++%6],static_cast<int>(count-offset));float* ptrs[]{r.left.data()+offset,r.right.data()+offset};const float* aux[]{side.data()+offset,side.data()+offset};engine.process(ptrs,2,n,aux,2);offset+=static_cast<size_t>(n);}
    r.meter=engine.getMeter();return r;
}
void engineChecks(){
    mixcomp::Channel c;c.threshold=-20;c.ratio=10;c.knee=0;check(std::abs(mixcomp::gainReduction(-10,c)-9)<1.e-10,"hard knee ratio");
    for(float knee:{0.0f,3.0f,12.0f,18.0f}){c.knee=knee;double last=-100;for(int i=-600;i<=0;++i){const double x=i*.1,y=x-mixcomp::gainReduction(x,c);if(y<last-1.e-7||!std::isfinite(y)){check(false,"soft knee monotonic");break;}last=y;}}
    for(double rate:{44100.0,48000.0,96000.0})for(int mode=0;mode<3;++mode){
        mixcomp::Parameters p;p.mode=static_cast<mixcomp::Mode>(mode);for(auto& b:p.channels)b.ratio=1;
        const auto clean=render(p,rate,.3);for(auto& b:p.channels){b.ratio=10;b.threshold=-40;b.mix=0;b.hpf=300;b.lpf=1500;}
        const auto dry=render(p,rate,.3);check(difference(clean.left,dry.left)<1.e-6&&difference(clean.right,dry.right)<1.e-6,"Mix 0 identity and M/S reconstruction");
        for(auto& b:p.channels){b.ratio=1;b.mix=100;}
        const auto filtered=render(p,rate,.3);check(difference(clean.left,filtered.left)<1.e-6&&difference(clean.right,filtered.right)<1.e-6,"detector filters never EQ main audio");
    }
    mixcomp::Parameters p;for(auto& b:p.channels){b.threshold=-24;b.ratio=6;b.attack=2;b.release=100;b.rms=0;b.knee=0;}
    auto linked=render(p,48000,2,.8f,.08f);check(std::abs(linked.meter.reduction[0]-linked.meter.reduction[1])<1.e-7,"Stereo shared GR");
    check(linked.meter.detectorDb[0]>-5&&linked.meter.detectorDb[0]==linked.meter.detectorDb[1],"stereo graph meters the shared key");
    p.mode=mixcomp::Mode::dualMono;auto dual=render(p,48000,2,.8f,.08f);check(dual.meter.reduction[0]-dual.meter.reduction[1]>8,"Dual Mono independent GR with identical settings");
    check(dual.meter.detectorDb[0]-dual.meter.detectorDb[1]>15,"dual-mono graph follows each key independently");
    p.mode=mixcomp::Mode::midSide;for(auto& b:p.channels)b.ratio=1;const auto msDry=render(p);p.channels[3].ratio=10;p.channels[3].threshold=-40;const auto msWet=render(p);
    double sideError=0;for(size_t i=0;i<msWet.left.size();++i)sideError=std::max(sideError,std::abs(static_cast<double>((msDry.left[i]-msDry.right[i])-(msWet.left[i]-msWet.right[i]))));
    check(sideError<1.e-6,"Mid compression preserves unprocessed Side");
    p={};for(auto& b:p.channels){b.threshold=-30;b.ratio=8;b.attack=1;b.rms=0;}
    p.external=true;auto silentKey=render(p,48000,1);check(silentKey.meter.reduction[0]<.0001f,"external silent key does not use main audio");
    auto key=render(p,48000,2,.2f,.1f,.7f);check(key.meter.reduction[0]>15,"external key drives compression");
    check(key.meter.detectorDb[0]>silentKey.meter.detectorDb[0]+100,"curve input follows the external key");
    for(auto& b:p.channels)b.hpf=400;auto keyFiltered=render(p,48000,2,.2f,.1f,.7f);check(key.meter.reduction[0]-keyFiltered.meter.reduction[0]>10,"HPF affects external detector");
    p={};for(auto& b:p.channels){b.threshold=-20;b.ratio=4;b.knee=0;b.rms=0;b.attack=10;b.release=100;}
    mixcomp::Engine step;step.prepare(48000,p);std::vector<float> a(480,1);float* ptr[]{a.data()};step.process(ptr,1,480);const auto at=step.getMeter().reduction[0];check(std::abs(at-15*(1-std::exp(-1.0)))<.02,"attack time constant");
    a.assign(4800,0);ptr[0]=a.data();step.process(ptr,1,4800);check(std::abs(step.getMeter().reduction[0]-at/std::exp(1.0))<.02,"release time constant");
    a.assign(1024,0);a[0]=std::numeric_limits<float>::quiet_NaN();a[1]=std::numeric_limits<float>::infinity();ptr[0]=a.data();step.process(ptr,1,1024);check(std::all_of(a.begin(),a.end(),[](float x){return std::isfinite(x);}),"nonfinite sample recovery");
    const auto tailRms=[](const std::vector<float>& v){double sum=0;const auto from=v.size()-48000;for(size_t i=from;i<v.size();++i)sum+=v[i]*v[i];return std::sqrt(sum/48000);};
    p={};p.mode=mixcomp::Mode::midSide;for(auto& b:p.channels)b.ratio=1;const auto neutral=render(p,48000,.5);p.channels[4].makeup=-6;const auto sideTrim=render(p,48000,.5);
    double midError=0,sideScaleError=0;for(size_t i=0;i<neutral.left.size();++i){midError=std::max(midError,std::abs(static_cast<double>((neutral.left[i]+neutral.right[i])-(sideTrim.left[i]+sideTrim.right[i]))));sideScaleError=std::max(sideScaleError,std::abs((neutral.left[i]-neutral.right[i])*mixcomp::toGain(-6)-(sideTrim.left[i]-sideTrim.right[i])));}
    check(midError<1.e-6&&sideScaleError<1.e-6,"Side Make Up changes Side without changing Mid");
    for(auto& b:p.channels){b.mix=0;b.makeup=24;}const auto dryBoost=render(p,48000,.5);check(difference(neutral.left,dryBoost.left)<1.e-6,"Make Up does not affect dry at Mix 0");
    p={};for(auto& b:p.channels){b.threshold=-35;b.ratio=10;}p.listen=true;const auto internalListen=render(p,48000,.5);p.listen=false;for(auto& b:p.channels)b.ratio=1;const auto listenReference=render(p,48000,.5);check(difference(internalListen.left,listenReference.left)<1.e-6,"Listen auditions filtered key rather than compressed audio");
    p.listen=true;p.mode=mixcomp::Mode::dualMono;p.listenBank=2;const auto rightListen=render(p,48000,.5);check(difference(rightListen.left,listenReference.right)<1.e-6&&difference(rightListen.right,listenReference.right)<1.e-6,"Listen follows selected right detector");
    p={};p.listen=true;p.external=true;const auto externalListen=render(p,48000,2,.2f,.1f,.7f);p.channels[0].hpf=400;const auto bandListen=render(p,48000,2,.2f,.1f,.7f);check(20*std::log10(tailRms(bandListen.left)/tailRms(externalListen.left))<-15,"Listen contains sidechain HPF filtering");
    p={};for(auto& b:p.channels)b.ratio=1;p.listen=true;p.external=true;mixcomp::Engine offline;offline.prepare(48000,p);std::vector<float> left(256,.25f),right(256,.125f),aux(256,.75f);float* main[]{left.data(),right.data()};const float* side[]{aux.data(),aux.data()};offline.process(main,2,256,side,2);p.rendering=true;offline.setParameters(p);std::fill(left.begin(),left.end(),.25f);std::fill(right.begin(),right.end(),.125f);offline.process(main,2,256,side,2);check(std::abs(left[0]-.25f)<1.e-6&&std::abs(right[0]-.125f)<1.e-6,"Listen is excluded from offline render immediately");
    p={};auto bypassSource=render(p,48000,.4);p.bypass=true;for(auto& b:p.channels){b.threshold=-40;b.ratio=20;}auto bypassed=render(p,48000,.4);for(auto& b:p.channels)b.ratio=1;auto unprocessed=render(p,48000,.4);check(difference(bypassed.left,unprocessed.left)<1.e-6,"bypass returns original audio");
}
void appendRetiredAutoGain(juce::ValueTree& legacy,const juce::String& id) {
    juce::ValueTree parameter("PARAM");
    parameter.setProperty("id",id,nullptr);
    parameter.setProperty("value",1.0f,nullptr);
    legacy.addChild(parameter,-1,nullptr);
}

void pluginChecks(){
    MixCompProcessor p;check(p.getNumPrograms()==0,"no factory presets");
    check(std::abs(p.readParameters().channels[0].ratio-mixcomp::Channel{}.ratio)<.001f,"new instances use parameter defaults");
    p.setActual("mode",1);p.setActual("l.ratio",7);check(p.parameters.getRawParameterValue("r.ratio")->load()==7,"Dual Mono parameter link");
    p.setActual("dualLink",0);p.setActual("l.ratio",2);check(p.parameters.getRawParameterValue("r.ratio")->load()==7,"Dual Mono unlink");p.selectedChannel.store(1);p.setActual("dualLink",1);check(p.parameters.getRawParameterValue("l.ratio")->load()==7,"relink copies selected channel");
    p.setActual("mode",2);p.setActual("m.threshold",-31);check(p.parameters.getRawParameterValue("s.threshold")->load()==-31,"Mid/Side parameter link");p.setActual("msLink",0);p.setActual("s.threshold",-12);check(p.parameters.getRawParameterValue("m.threshold")->load()==-31,"Mid/Side unlink");check(p.parameters.getRawParameterValue("dualLink")->load()==1,"separate Link flags");
    juce::MemoryBlock data;p.getStateInformation(data);MixCompProcessor restored;restored.setStateInformation(data.getData(),static_cast<int>(data.getSize()));check(std::abs(restored.parameters.getRawParameterValue("m.threshold")->load()+31)<.0001f&&std::abs(restored.parameters.getRawParameterValue("s.threshold")->load()+12)<.0001f,"state roundtrip independent M/S");check(restored.parameters.getRawParameterValue("msLink")->load()==0&&restored.selectedChannel.load()==1,"state roundtrip Link and editor selection");
    restored.setStateInformation("bad",3);check(std::abs(restored.parameters.getRawParameterValue("m.threshold")->load()+31)<.0001f,"reject malformed state");
    p.setActual("m.makeup",4);p.setActual("s.makeup",-3);p.listen.store(true);p.getStateInformation(data);restored.setStateInformation(data.getData(),static_cast<int>(data.getSize()));
    check(std::abs(restored.readParameters().channels[3].makeup-4)<.001f&&std::abs(restored.readParameters().channels[4].makeup+3)<.001f,"per-component Make Up roundtrip");check(!restored.listen.load(),"Listen not persisted");
    p.setActual("msLink",1);p.setActual("s.makeup",7);check(std::abs(p.readParameters().channels[3].makeup-7)<.001f,"M/S Link includes Make Up");p.setActual("dualLink",0);p.setActual("l.makeup",6);check(std::abs(p.readParameters().channels[2].makeup)<.001f,"unlinked left Make Up leaves right unchanged");
    MixCompProcessor old;old.setActual("mode",2);old.setActual("msLink",0);old.setActual("m.threshold",-31);old.setActual("s.threshold",-12);
    auto legacy=old.parameters.copyState();legacy.setProperty("schema",1,nullptr);for(int i=legacy.getNumChildren()-1;i>=0;--i){const auto id=legacy.getChild(i)["id"].toString();if(id.endsWith(".makeup"))legacy.removeChild(i,nullptr);}
    appendRetiredAutoGain(legacy,"autoGain");
    check(legacy.getNumChildren()==53,"v0.1 state fixture");juce::MemoryBlock legacyData;auto xml=legacy.createXml();juce::AudioProcessor::copyXmlToBinary(*xml,legacyData);MixCompProcessor migrated;migrated.setStateInformation(legacyData.getData(),static_cast<int>(legacyData.getSize()));const auto migratedValues=migrated.readParameters();
    check(std::abs(migratedValues.channels[3].threshold+31)<.001f&&std::abs(migratedValues.channels[4].threshold+12)<.001f,"v0.1 migration preserves separate thresholds");check(std::abs(migratedValues.channels[3].makeup)<.001f,"v0.1 migration creates neutral Make Up");
    p.prepareToPlay(48000,512);check(p.getLatencySamples()==0,"zero reported latency");
    constexpr int zoomWidth=mixcomp::editorWidth*3/2,zoomHeight=mixcomp::editorHeight*3/2;
    auto hasSize=[](const juce::Component& component,int width,int height) {
        return component.getWidth()==width&&component.getHeight()==height;
    };
    juce::SharedResourcePointer<MixCompUISettings> shared;
    shared->setWidth(mixcomp::editorWidth);
    shared->dispatchPendingMessages();
    auto editor=std::unique_ptr<juce::AudioProcessorEditor>(p.createEditor());
    check(hasSize(*editor,644,344),"compact editor geometry");
    auto* content=editor->getChildComponent(0);
    const auto child=[content](const juce::String& name) -> juce::Component* {
        for(auto* component:content->getChildren()) if(component->getName()==name) return component;
        return nullptr;
    };
    const auto textButton=[content](const juce::String& name) -> juce::TextButton* {
        for(auto* component:content->getChildren())
            if(auto* button=dynamic_cast<juce::TextButton*>(component); button!=nullptr&&button->getButtonText()==name)
                return button;
        return nullptr;
    };
    auto* input=dynamic_cast<juce::Slider*>(child("Input Gain"));
    auto* output=dynamic_cast<juce::Slider*>(child("Output Gain"));
    check(input!=nullptr&&output!=nullptr&&input->getY()==69&&output->getY()==69
          &&input->getBottom()==190&&output->getBottom()==190,
          "IN and OUT include the meter and upper gain readout");
    for (auto* fader : {input,output}) {
        if(fader==nullptr) continue;
        const auto track=fader->getLookAndFeel().getSliderLayout(*fader).sliderBounds;
        check(track.getY()==12&&track.getBottom()==fader->getHeight(),
              "gain readout reserves space above the track");
    }
    if(input!=nullptr) {
        input->setValue(4,juce::sendNotificationSync);
        check(std::abs(p.readParameters().input-4)<.01f,"IN meter drives the original input parameter");
        check(input->getTextFromValue(-24)=="-24.0"&&input->getTextFromValue(0)=="0.0"
              &&input->getTextFromValue(24)=="24.0","gain fader formats minimum, unity and maximum");
        check(std::abs(input->proportionOfLengthToValue(.5))<.001
              &&std::abs(input->proportionOfLengthToValue(.55))<1
              &&std::abs(input->proportionOfLengthToValue(.45))<1,"fader has fine control either side of unity");
        for (const auto position : {0.0,.25,.5,.75,1.0})
            check(std::abs(input->valueToProportionOfLength(input->proportionOfLengthToValue(position))-position)<.00001,
                  "displayed fader taper and drag conversion are inverse");
    }
    if(output!=nullptr) {
        p.setActual("output",-3);
        check(std::abs(output->getValue()+3)<.01,"original output parameter drives the OUT meter handle");
    }
    auto* preset=textButton("Presets");
    check(preset!=nullptr&&std::abs(preset->getLookAndFeel().getPopupMenuFont().getHeight()-10.25f)<.001f
          &&preset->getLookAndFeel().getPopupMenuFont().isBold(),"preset menu uses the selector's font height and weight");
    auto* listen=textButton("Listen");
    auto* bypass=textButton("Bypass");
    check(listen!=nullptr&&listen->getX()<200,"Listen appears before the filters");
    for(const auto smoothing:{.42f,.5f,.24f}) {
        const auto half=mixcomp::meterBlend(smoothing,1000.0/60);
        const auto full=mixcomp::meterBlend(smoothing,1000.0/30);
        check(std::abs(1-(1-half)*(1-half)-full)<1.e-6f,"higher refresh rate preserves meter response time");
    }
    const auto* stereoButton=textButton("Stereo");
    const auto* dualButton=textButton("Dual Mono");
    const auto* msButton=textButton("M/S");
    check(stereoButton!=nullptr&&dualButton!=nullptr&&msButton!=nullptr
          &&stereoButton->getX()>=430&&msButton->getRight()>=630
          &&stereoButton->getWidth()==dualButton->getWidth()&&dualButton->getWidth()==msButton->getWidth(),
          "mode buttons are equal width and aligned to the top right");
    check(textButton("Match Gain")==nullptr&&textButton("Calibrate")==nullptr,"automatic gain controls are absent");
    if(bypass!=nullptr) {
        check(bypass->getBounds()==juce::Rectangle<int>(529,303,96,23),"bypass uses the bottom-right slot");
        p.setActual("bypass",1);
        check(bypass->getToggleState(),"host bypass updates the editor");
        p.setActual("bypass",0);
    } else check(false,"bypass button exists");
    editor->setSize(zoomWidth,zoomHeight);
    check(std::abs(content->getTransform().mat00-1.5f)<.0001f,"whole interface scales proportionally");
    check(shared->getWidth()==zoomWidth,"editor zoom is a global preference");
    MixCompProcessor secondProcessor;
    auto second=std::unique_ptr<juce::AudioProcessorEditor>(secondProcessor.createEditor());
    check(hasSize(*second,zoomWidth,zoomHeight),"new instance inherits shared zoom");
    editor->setSize(816,mixcomp::heightForWidth(816));shared->dispatchPendingMessages();check(hasSize(*second,816,mixcomp::heightForWidth(816)),"open instances follow a resized instance");
    editor->setSize(900,500);juce::MessageManager::getInstance()->runDispatchLoopUntil(40);check(hasSize(*editor,900,mixcomp::heightForWidth(900)),"host mismatched size is corrected without letterbox");
    editor->setSize(900,zoomHeight);juce::MessageManager::getInstance()->runDispatchLoopUntil(40);check(hasSize(*editor,zoomWidth,zoomHeight),"host vertical-only resize stays proportional");
    {
        struct Frame final : juce::Component {
            bool hostResizing=false;int accepted=0;
            void childBoundsChanged(juce::Component* child) override {if(!hostResizing){++accepted;setSize(child->getWidth(),child->getHeight());}}
        } frame;
        frame.addAndMakeVisible(*editor);juce::MessageManager::getInstance()->runDispatchLoopUntil(20);
        frame.setSize(zoomWidth,550);frame.hostResizing=true;editor->setBoundsConstrained({0,0,zoomWidth,550});frame.hostResizing=false;
        juce::MessageManager::getInstance()->runDispatchLoopUntil(40);
        check(frame.getWidth()==editor->getWidth()&&frame.getHeight()==editor->getHeight(),"host frame follows constrained child after host callback");
        const int count=frame.accepted;juce::MessageManager::getInstance()->runDispatchLoopUntil(40);check(frame.accepted==count,"host resize synchronization has no feedback loop");
        frame.removeChildComponent(editor.get());
        editor->setSize(zoomWidth,zoomHeight);shared->dispatchPendingMessages();
    }
    p.getStateInformation(data);auto savedXml=juce::AudioProcessor::getXmlFromBinary(data.getData(),static_cast<int>(data.getSize()));check(savedXml&&!savedXml->hasAttribute("editorWidth"),"global zoom excluded from project/preset state");
    secondProcessor.setStateInformation(data.getData(),static_cast<int>(data.getSize()));check(shared->getWidth()==zoomWidth,"loading project cannot override global zoom");
    p.listen.store(true);editor.reset();check(!p.listen.load(),"closing editor exits Listen");second.reset();
    check(shared->save(),"global zoom can be persisted");MixCompUISettings reloaded;check(reloaded.getWidth()==zoomWidth,"global zoom survives a new settings object");
    auto settingsPath=MixCompUISettings::defaultFile();juce::XmlElement external("MixCompUI");external.setAttribute("width",996);settingsPath.replaceWithText(external.toString());shared->reload();check(shared->getWidth()==zoomWidth,"legacy window width retains the same zoom factor");
    external.setAttribute("width",884);external.setAttribute("baseWidth",mixcomp::editorWidth);settingsPath.replaceWithText(external.toString());shared->reload();check(shared->getWidth()==884,"another plugin process updates global zoom");
    shared->setWidth(mixcomp::editorWidth);shared->dispatchPendingMessages();shared->save();
}
void curveMarkerChecks() {
    MixCompProcessor processor;
    processor.setActual("st.threshold",-40);
    processor.setActual("st.ratio",8);
    processor.setActual("st.attack",200);
    processor.setActual("st.rms",0);
    processor.setActual("st.hpf",0);
    processor.setActual("st.lpf",20000);
    processor.prepareToPlay(48000,256);
    juce::SharedResourcePointer<MixCompUISettings> settings;
    settings->setWidth(mixcomp::editorWidth);

    auto snapshot=[&] {
        auto editor=std::unique_ptr<juce::AudioProcessorEditor>(processor.createEditor());
        return editor->createComponentSnapshot(editor->getLocalBounds());
    };
    const auto before=snapshot();
    juce::AudioBuffer<float> audio(2,256);
    for(int channel=0;channel<audio.getNumChannels();++channel)
        juce::FloatVectorOperations::fill(audio.getWritePointer(channel),.5011872f,audio.getNumSamples());
    juce::MidiBuffer midi;
    processor.processBlock(audio,midi);

    const auto key=processor.detectorMeter[0].load();
    const auto target=static_cast<float>(mixcomp::gainReduction(key,processor.readParameters().channels[0]));
    check(target-processor.reductionMeter[0].load()>20,"slow attack separates instantaneous GR from static curve");
    const auto after=snapshot();
    const auto x=juce::roundToInt(469.0f+(key+60.0f)/66.0f*102.0f)+3;
    const auto y=juce::roundToInt(185.0f-(key-target+60.0f)/66.0f*98.0f)+3;
    check(after.getPixelAt(x,y).getBlue()>before.getPixelAt(x,y).getBlue()+12,
          "curve dot stays on the static transfer curve during slow attack");
}

void modeChecks(){
    MixCompProcessor p;
    const std::array<float,mixcomp::channelParameterCount> custom{-27,5,7,333,8,12,43,123,7890,4};
    for(size_t k=0;k<custom.size();++k)p.setActual(MixCompProcessor::channelID(0,static_cast<int>(k)),custom[k]);
    p.setActual("input",2);p.setActual("output",-3);p.setActual("external",1);p.setActual("mode",1);
    auto same=[](const mixcomp::Channel& c,const std::array<float,mixcomp::channelParameterCount>& v){const auto a=mixcomp::values(c);for(size_t k=0;k<v.size();++k)if(std::abs(a[k]-v[k])>.002f)return false;return true;};
    auto v=p.readParameters();check(same(v.channels[1],custom)&&same(v.channels[2],custom),"Stereo to Dual Mono transfers all 10 settings to both channels");
    p.setActual("dualLink",0);p.setActual("r.threshold",-11);p.setActual("r.makeup",-5);p.selectedChannel.store(1);p.setActual("mode",2);v=p.readParameters();
    check(same(v.channels[3],custom)&&std::abs(v.channels[4].threshold+11)<.002f&&std::abs(v.channels[4].makeup+5)<.002f,"Dual Mono to M/S keeps independent L/Mid and R/Side settings");
    check(p.selectedChannel.load()==1&&p.parameters.getRawParameterValue("msLink")->load()==0,"split-mode switch preserves selection and parameter Link");
    p.setActual("mode",1);v=p.readParameters();check(same(v.channels[1],custom)&&std::abs(v.channels[2].threshold+11)<.002f,"M/S to Dual Mono preserves both settings");
    p.setActual("mode",0);v=p.readParameters();check(std::abs(v.channels[0].threshold+11)<.002f&&std::abs(v.channels[0].makeup+5)<.002f,"split mode to Stereo takes selected channel");
    check(std::abs(v.input-2)<.002f&&std::abs(v.output+3)<.002f&&v.external,"mode switches preserve global gains and key source");
    p.setActual("mode",2);v=p.readParameters();check(std::abs(v.channels[3].threshold+11)<.002f&&std::abs(v.channels[4].threshold+11)<.002f,"Stereo to M/S duplicates the current settings");
    juce::MemoryBlock state;p.getStateInformation(state);MixCompProcessor loaded;loaded.setStateInformation(state.getData(),static_cast<int>(state.getSize()));loaded.selectedChannel.store(0);loaded.setActual("m.attack",31);loaded.setActual("mode",0);check(std::abs(loaded.readParameters().channels[0].attack-31)<.002f,"mode tracking restored with project state");
}

void presetChecks() {
    MixCompProcessor processor;
    processor.setActual("st.ratio",4);
    processor.setActual("st.attack",1.4f);
    processor.setActual("st.release",54);
    processor.setActual("st.knee",10.7f);
    processor.setActual("st.rms",0);
    auto legacy=processor.parameters.copyState();
    legacy.setProperty("schema",2,nullptr);
    legacy.setProperty("program",28,nullptr);
    legacy.setProperty("programKey","classic_1176",nullptr);
    legacy.setProperty("matchGainMode",3,nullptr);
    legacy.setProperty("matchGainCalibrationDb",15.1f,nullptr);
    legacy.setProperty("matchGainApplied",true,nullptr);
    appendRetiredAutoGain(legacy,"autoGain");
    for(const auto* bank:mixcomp::banks) appendRetiredAutoGain(legacy,juce::String(bank)+".autoGain");
    juce::MemoryBlock state;
    juce::AudioProcessor::copyXmlToBinary(*legacy.createXml(),state);
    MixCompProcessor restored;
    restored.setStateInformation(state.getData(),static_cast<int>(state.getSize()));
    check(std::abs(restored.readParameters().channels[0].attack-1.4f)<.001f
          &&restored.readParameters().channels[0].release==54,"old factory-based sessions retain their actual settings");
    restored.getStateInformation(state);
    const auto migrated=juce::AudioProcessor::getXmlFromBinary(state.getData(),static_cast<int>(state.getSize()));
    check(restored.parameters.getParameter("autoGain")==nullptr
          &&restored.parameters.getParameter("st.autoGain")==nullptr
          &&migrated->getIntAttribute("schema")==3&&!migrated->hasAttribute("matchGainApplied")
          &&!migrated->hasAttribute("matchGainCalibrationDb"),"old automatic gain is discarded during migration");

    processor.setActual("mode",2);
    processor.setActual("msLink",0);
    processor.setActual("s.attack",22);
    processor.setActual("m.mix",63);
    processor.setActual("s.lpf",8600);
    processor.setActual("input",2);
    processor.setActual("output",-3);
    processor.setActual("external",1);
    processor.selectedChannel.store(1);
    processor.listen.store(true);

    juce::TemporaryFile preset(".mixcomp");
    check(processor.saveUserPreset(preset.getFile()),"save a standalone user preset");
    check(restored.loadUserPreset(preset.getFile()),"load the user preset in another instance");
    const auto values=restored.readParameters();
    check(values.mode==mixcomp::Mode::midSide&&restored.selectedChannel.load()==1
          &&restored.parameters.getRawParameterValue("msLink")->load()==0,"preset restores mode, selection and Link");
    check(std::abs(values.channels[3].attack-1.4f)<.001f&&std::abs(values.channels[4].attack-22)<.001f
          &&std::abs(values.channels[3].mix-63)<.001f&&std::abs(values.channels[4].lpf-8600)<.001f
          &&std::abs(values.input-2)<.001f&&std::abs(values.output+3)<.001f&&values.external&&!values.listen,
          "preset restores separate bank settings, trims and sidechain source without temporary Listen");

    processor.setActual("s.attack",40);
    check(processor.saveUserPreset(preset.getFile())&&restored.loadUserPreset(preset.getFile())
          &&std::abs(restored.readParameters().channels[4].attack-40)<.001f,"saving again replaces the previous file");
    restored.setActual("s.attack",19);
    juce::TemporaryFile importedDirectory(".presets");
    const auto folder=importedDirectory.getFile();
    check(restored.importUserPreset(preset.getFile(),folder),"import a preset into the user folder");
    check(restored.importUserPreset(preset.getFile(),folder),"import leaves existing files intact");
    const auto imported=folder.findChildFiles(juce::File::findFiles,false,"*.mixcomp");
    check(imported.size()==2&&std::abs(restored.readParameters().channels[4].attack-19)<.001f,
          "import creates separate files without applying settings");
    if(!imported.isEmpty()) {
        MixCompProcessor fromImport;
        check(fromImport.loadUserPreset(imported[0])
              &&std::abs(fromImport.readParameters().channels[4].attack-40)<.001f,"imported copy is loadable");
    }
    check(preset.getFile().replaceWithText("invalid")&&!restored.loadUserPreset(preset.getFile())
          &&std::abs(restored.readParameters().channels[4].attack-19)<.001f,"invalid preset leaves settings intact");
    check(!restored.importUserPreset(preset.getFile(),folder)
          &&folder.getNumberOfChildFiles(juce::File::findFiles,"*.mixcomp")==2,
          "invalid import does not create a file");
    if(imported.size()==2) {
        juce::File renamed;
        check(MixCompProcessor::renameUserPreset(imported[0],imported[1].getFileName(),renamed).failed()
              &&imported[0].existsAsFile()&&imported[1].existsAsFile(),"rename preserves both files on a name collision");
        check(MixCompProcessor::renameUserPreset(imported[0],"../Elsewhere",renamed).failed(),
              "rename rejects a destination outside the preset folder");
        const auto newName=juce::String::fromUTF8("Новый пресет.mixcomp");
        check(MixCompProcessor::renameUserPreset(imported[0],newName,renamed).wasOk()
              &&renamed==folder.getChildFile(newName)&&!imported[0].exists(),
              "rename moves the file to the requested name and keeps one extension");
        MixCompProcessor fromRename;
        check(fromRename.loadUserPreset(renamed)&&std::abs(fromRename.readParameters().channels[4].attack-40)<.001f,
              "renamed preset retains its data");
    }
    folder.deleteRecursively();
}

void gainAndBypassChecks() {
    const auto silence=-std::numeric_limits<float>::infinity();
    check(mixcomp::signalMeterFraction(silence)==0&&mixcomp::signalMeterFraction(-200)==0
          &&mixcomp::signalMeterFraction(24)==1&&mixcomp::signalMeterFraction(48)==1,
          "signal meter spans silence to +24 dB");
    check(mixcomp::signalMeterFraction(-110)>0&&mixcomp::signalMeterFraction(-110)<mixcomp::signalMeterFraction(-96),
          "very low levels remain below the working range without a -60 dB cutoff");
    check(mixcomp::signalMeterFraction(-30)>.7f&&mixcomp::signalMeterFraction(-18)>mixcomp::signalMeterFraction(-30),
          "representative RMS and peak levels appear above unity fader position");
    auto previousFraction=0.0f;
    for (auto db=-199; db<=24; ++db) {
        const auto fraction=mixcomp::signalMeterFraction(static_cast<float>(db));
        if(fraction<=previousFraction) {check(false,"signal meter scale is strictly increasing");break;}
        previousFraction=fraction;
    }

    mixcomp::Parameters values;
    values.channels[0].ratio=1;

    constexpr int sampleRate=48000, rmsSamples=sampleRate*3/10;
    mixcomp::Engine stepEngine;
    stepEngine.prepare(sampleRate,values);
    std::vector<float> step(rmsSamples,.5f);
    float* const stepChannels[]{step.data()};
    stepEngine.process(stepChannels,1,rmsSamples);
    const auto expectedStepRms=10.0*std::log10(.25*(-std::expm1(-1.0)));
    check(std::abs(stepEngine.getMeter().inputRms-expectedStepRms)<.001
          &&std::abs(stepEngine.getMeter().outputRms-expectedStepRms)<.001,
          "input and output RMS reach 63.2 percent of steady-state power after 300 ms");
    check(std::abs(stepEngine.getMeter().input-20.0*std::log10(.5))<.001
          &&std::abs(stepEngine.getMeter().output-20.0*std::log10(.5))<.001,
          "peak meters still respond fully to the signal step");

    values.channels[0].makeup=2;
    values.input=10;
    values.output=-6;

    const auto processed=render(values);
    check(std::abs(processed.meter.input-3.9794)<.1,
          "IN meter follows input trim before compression");
    check(std::abs(processed.meter.output-processed.meter.input+4)<.01f,
          "OUT meter includes manual Make Up and output trim");
    const auto expectedRms=10.0*std::log10((.5*.5+.2*.2)*.25)+10.0;
    check(std::abs(processed.meter.inputRms-expectedRms)<.01
          &&std::abs(processed.meter.outputRms-processed.meter.inputRms+4)<.01f,
          "RMS meters measure stereo mean power at the input and output trim points");
    values.bypass=true;
    const auto dry=render(values);
    check(std::abs(dry.meter.input-dry.meter.output)<.001f&&std::abs(dry.meter.input+6.0206)<.1f,
          "bypass meters follow the unchanged source and ignore both trims");
    check(std::abs(dry.meter.inputRms-dry.meter.outputRms)<.001f&&std::abs(dry.meter.inputRms-expectedRms+10)<.01,
          "bypass displays matching RMS levels from the original source");
    values.bypass=false;values.input=-24;values.output=-18;values.channels[0].makeup=0;
    const auto quiet=render(values);
    check(std::abs(quiet.meter.input+30.0206)<.1f&&std::abs(quiet.meter.output+48.0206)<.1f,
          "lowering IN and OUT lowers both meter bars by the corresponding trims");
    MixCompProcessor processor;
    for (const auto* id : {"input","output"}) {
        const auto* parameter=processor.parameters.getParameter(id);
        check(std::abs(parameter->convertFrom0to1(0)+24)<.001f&&std::abs(parameter->convertFrom0to1(1)-24)<.001f,
              "gain parameter spans -24 to +24 dB");
        check(parameter->convertTo0to1(0)==.5f&&std::abs(parameter->convertTo0to1(-12)-.25f)<.00001f,
              "unity remains centered and legacy automation retains ordinary gain levels");
    }
}

void hostChecks(const juce::String& path){
    juce::VST3PluginFormat format;juce::OwnedArray<juce::PluginDescription> types;format.findAllTypesForFile(types,path);
    check(types.size()==1,"VST3 scan");if(types.isEmpty())return;
    juce::String error;auto p=format.createInstanceFromDescription(*types[0],48000,512,error);
    check(p!=nullptr,"VST3 host instantiate");if(!p){std::cerr<<error<<'\n';return;}
    check(p->getNumPrograms()==0,"VST3 exposes no factory presets to host");
    p->prepareToPlay(48000,512);check(p->getLatencySamples()==0,"VST3 host latency");
    const auto parameter=[&](const char* name)->juce::AudioProcessorParameter*{for(auto* item:p->getParameters())if(item->getName(128)==name)return item;return nullptr;};
    auto* mode=parameter("Mode");check(mode!=nullptr,"VST3 mode parameter");
    juce::AudioBuffer<float> b(juce::jmax(2,p->getTotalNumInputChannels()),512);juce::MidiBuffer midi;
    for(int selected=0;selected<3;++selected){if(mode)mode->setValueNotifyingHost(selected*.5f);double energy=0;bool finite=true;
        for(int block=0;block<64;++block){b.clear();for(int ch=0;ch<2;++ch)for(int i=0;i<512;++i)b.setSample(ch,i,(ch==0?.6f:.2f)*std::sin((block*512+i)*.023f));p->processBlock(b,midi);for(int i=0;i<512;++i){finite=finite&&std::isfinite(b.getSample(0,i));energy+=b.getSample(0,i)*b.getSample(0,i);}}
        check(finite,"VST3 finite render");
        check(energy>1,"VST3 audible output in every mode");
    }
    juce::MemoryBlock saved;p->getStateInformation(saved);check(saved.getSize()>100,"VST3 state export");p->setStateInformation(saved.getData(),static_cast<int>(saved.getSize()));
    int sharedWidth=0;for(int i=0;i<3;++i){auto editor=std::unique_ptr<juce::AudioProcessorEditor>(p->createEditorIfNeeded());check(editor!=nullptr,"VST3 editor repeated open/close");if(editor){if(i==0)sharedWidth=editor->getWidth();check(editor->getWidth()==sharedWidth&&sharedWidth>=mixcomp::editorWidth&&sharedWidth<=2*mixcomp::editorWidth&&editor->getHeight()==mixcomp::heightForWidth(sharedWidth),"VST3 shared editor size remains proportional and stable");}}
    p->releaseResources();auto layout=p->getBusesLayout();
    if(layout.inputBuses.size()>1){layout.inputBuses.getReference(1)=juce::AudioChannelSet::stereo();check(p->setBusesLayout(layout),"VST3 external bus enabled");if(mode)mode->setValueNotifyingHost(0);auto* external=parameter("External Sidechain");check(external!=nullptr,"VST3 external sidechain parameter");if(external)external->setValueNotifyingHost(1);p->prepareToPlay(48000,512);b.setSize(p->getTotalNumInputChannels(),512);double outputEnergy=0;
        for(int block=0;block<64;++block){for(int i=0;i<512;++i){const auto s=std::sin((block*512+i)*.023f);b.setSample(0,i,.1f*s);b.setSample(1,i,.1f*s);b.setSample(2,i,.8f*s);b.setSample(3,i,.8f*s);}p->processBlock(b,midi);for(int i=0;i<512;++i)outputEnergy+=b.getSample(0,i)*b.getSample(0,i);}
        check(outputEnergy>0&&outputEnergy<120,"VST3 external-key render");
    }else check(false,"VST3 exposes auxiliary sidechain bus");
    p->releaseResources();
}
}
int main(int argc,char** argv){
    juce::ScopedJuceInitialiser_GUI gui;
   #if JUCE_MAC
    if(argc==3&&juce::String(argv[1])=="--resize-host") return resizeHostChecks(juce::String::fromUTF8(argv[2]));
   #endif
    if(argc==3&&juce::String(argv[1])=="--host"){hostChecks(juce::String::fromUTF8(argv[2]));std::cout<<checks<<" host checks, "<<failures<<" failures\n";return failures?1:0;}
    if((argc==3||argc==4)&&(juce::String(argv[1])=="--snapshot"||juce::String(argv[1])=="--snapshot-ms")){
        MixCompProcessor p;if(juce::String(argv[1])=="--snapshot-ms"){p.setActual("mode",2);p.setActual("msLink",0);p.setActual("m.threshold",-25);p.setActual("s.threshold",-12);p.setActual("m.ratio",4);p.setActual("s.ratio",2);}p.prepareToPlay(48000,512);juce::AudioBuffer<float> b(2,512);juce::MidiBuffer m;
        for(int n=0;n<50;++n){for(int ch=0;ch<2;++ch)for(int i=0;i<512;++i)b.setSample(ch,i,(ch==0?.5f:.22f)*std::sin((n*512+i)*(ch==0?.017f:.021f)));p.processBlock(b,m);}
        auto editor=std::unique_ptr<juce::AudioProcessorEditor>(p.createEditor());if(argc==4){const auto width=juce::jlimit(mixcomp::editorWidth,2*mixcomp::editorWidth,juce::String(argv[3]).getIntValue());editor->setSize(width,mixcomp::heightForWidth(width));}auto image=editor->createComponentSnapshot(editor->getLocalBounds(),true,2);juce::FileOutputStream out{juce::File(juce::String::fromUTF8(argv[2]))};juce::PNGImageFormat png;return png.writeImageToStream(image,out)?0:1;
    }
    const auto start=std::chrono::steady_clock::now();engineChecks();pluginChecks();curveMarkerChecks();gainAndBypassChecks();modeChecks();presetChecks();
    std::cout<<checks<<" checks, "<<failures<<" failures; "<<std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count()<<" s\n";return failures?1:0;
}
