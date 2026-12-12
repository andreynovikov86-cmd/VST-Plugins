// Loads the built VST3. No audio device, DAW project, or plug-in installation is changed.
#include <juce_audio_utils/juce_audio_utils.h>
#include <iostream>
#include <stdexcept>
#include <vector>
#include <array>
#include <cmath>

void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
void near(float x,float y,float tol,const char* message){require(std::abs(x-y)<tol,message);}
juce::AudioProcessorParameter* parameter(juce::AudioPluginInstance& p,const char* name){
    for(auto* v:p.getParameters())if(v->getName(256)==name)return v;
    throw std::runtime_error(std::string("Parameter not found: ")+name);
}
void numeric(juce::AudioPluginInstance& p,const char* name,float value){auto* v=parameter(p,name);v->setValueNotifyingHost(v->getValueForText(juce::String(value,4)));}
void choice(juce::AudioPluginInstance& p,const char* name,int index){auto* v=parameter(p,name);v->setValueNotifyingHost(static_cast<float>(index)/std::max(1,v->getNumSteps()-1));}
struct Head final:juce::AudioPlayHead {
    double bpm=120;bool available=true;
    juce::Optional<PositionInfo> getPosition() const override {PositionInfo p;if(available)p.setBpm(bpm);p.setIsPlaying(true);return p;}
};
using Stereo=std::array<std::vector<float>,2>;
Stereo render(juce::AudioPluginInstance& p,const Stereo& source,double rate,int block){
    p.releaseResources();p.setRateAndBufferSizeDetails(rate,block);p.prepareToPlay(rate,block);p.reset();
    Stereo out{{std::vector<float>(source[0].size()),std::vector<float>(source[0].size())}};
    juce::MidiBuffer midi;juce::AudioBuffer<float> buffer(2,block);
    for(int start=0;start<static_cast<int>(out[0].size());start+=block){
        const int n=std::min(block,static_cast<int>(out[0].size())-start);buffer.setSize(2,n,false,false,true);
        for(int ch=0;ch<2;++ch)buffer.copyFrom(ch,0,source[static_cast<size_t>(ch)].data()+start,n);
        p.processBlock(buffer,midi);
        for(int ch=0;ch<2;++ch)for(int i=0;i<n;++i){const float v=buffer.getSample(ch,i);require(std::isfinite(v),"non-finite hosted output");out[static_cast<size_t>(ch)][static_cast<size_t>(start+i)]=v;}
    }
    return out;
}
Stereo impulse(int n){Stereo s{{std::vector<float>(n),std::vector<float>(n)}};s[0][0]=s[1][0]=1;return s;}
void base(juce::AudioPluginInstance& p){
    p.setCurrentProgram(0);choice(p,"Character",0);choice(p,"Stereo mode",0);choice(p,"Sync",0);choice(p,"Link L/R",1);choice(p,"Bypass",0);
    numeric(p,"Time L",100);numeric(p,"Time R",200);numeric(p,"Feedback",0);numeric(p,"Mix",100);numeric(p,"Level",0);numeric(p,"Reverb",0);numeric(p,"Ducking",0);
}
void writeWav(const juce::File& file,const Stereo& data){
    file.deleteFile();juce::WavAudioFormat format;auto stream=file.createOutputStream();require(stream!=nullptr,"WAV file output");
    std::unique_ptr<juce::AudioFormatWriter> writer(format.createWriterFor(stream.release(),48000,2,24,{},0));require(writer!=nullptr,"WAV writer");
    const float* channels[]{data[0].data(),data[1].data()};require(writer->writeFromFloatArrays(channels,2,static_cast<int>(data[0].size())),"WAV write");
}
#if JUCE_MAC
int resizeHostChecks(const juce::String&);
juce::AudioProcessorEditor* nativePluginEditor(juce::AudioProcessorEditor&);
#endif
int main(int argc,char** argv){
    juce::ScopedJuceInitialiser_GUI init;
    try {
        require(argc==3,"Usage: MixDelayHost ABSOLUTE_VST3_PATH OUTPUT_DIRECTORY");
        const auto pluginPath=juce::String::fromUTF8(argv[1]);
#if JUCE_MAC
        if(juce::String::fromUTF8(argv[2])=="--resize")return resizeHostChecks(pluginPath);
#endif
        juce::VST3PluginFormat format;juce::OwnedArray<juce::PluginDescription> types;
        format.findAllTypesForFile(types,pluginPath);require(types.size()==1,"VST3 discovery must return one processor");
        juce::String error;auto plugin=format.createInstanceFromDescription(*types[0],48000,512,error);
        if(!plugin)throw std::runtime_error(error.toStdString());auto& p=*plugin;
        std::cout<<"Loaded binary: "<<p.getName()<<"; parameters "<<p.getParameters().size()<<"; presets "<<p.getNumPrograms()<<"\n";
        if(p.getName().containsIgnoreCase("EchoBoy")){
            for(auto* v:p.getParameters()){
                std::cout<<v->getName(256)<<" = "<<v->getCurrentValueAsText()<<" steps="<<v->getNumSteps()<<"\n";
                if(v->getNumSteps()<50)for(int i=0;i<v->getNumSteps();++i)std::cout<<"  "<<i<<": "<<v->getText(static_cast<float>(i)/std::max(1,v->getNumSteps()-1),128)<<"\n";
            }
            return 0;
        }
        require(p.getName()=="MixDelay","plugin name");require(p.getNumPrograms()==9,"nine exposed presets");
        Head head;p.setPlayHead(&head);
        near(parameter(p,"Mix")->getValue(),parameter(p,"Mix")->getValueForText("100"),.0001f,"hosted Mix defaults to 100%");
        numeric(p,"Mix",37);numeric(p,"Level",-7);
        for(int program=0;program<p.getNumPrograms();++program){p.setCurrentProgram(program);render(p,impulse(512),48000,512);near(parameter(p,"Mix")->getValue(),parameter(p,"Mix")->getValueForText("37"),.0001f,"hosted factory programs preserve Mix");near(parameter(p,"Level")->getValue(),parameter(p,"Level")->getValueForText("-7"),.0001f,"hosted factory programs preserve Output");}
        for(double rate:{44100.,48000.,96000.,192000.})for(int block:{32,127,512,2048}){
            base(p);auto source=impulse(static_cast<int>(rate*.7));auto out=render(p,source,rate,block);int t=static_cast<int>(rate*.1);
            near(out[0][t],1,.0001f,"hosted left delay time");near(out[1][t],1,.0001f,"hosted linked right time");
            for(int mode:{0,1})for(int link:{0,1}){choice(p,"Stereo mode",mode);choice(p,"Link L/R",link);numeric(p,"Time R",100);
                auto side=source;side[1][0]=-1;out=render(p,side,rate,block);near(out[0][t],1,.0001f,"hosted Stereo/Wide left preserves side-only input");
                if(mode==0)near(out[1][t],-1,.0001f,"hosted equal Stereo times retain polarity with either Link setting");
                else {double energy=0;for(float v:out[1])energy+=double(v)*v;require(energy>.1,"hosted Wide retains right side-only content");}
                side[1][0]=0;out=render(p,side,rate,block);for(float v:out[1])near(v,0,.0001f,"hosted Stereo/Wide no left-to-right crossfeed");
            }
            choice(p,"Stereo mode",2);numeric(p,"Feedback",50);out=render(p,source,rate,block);
            near(out[0][t],1,.0001f,"hosted ping first left");near(out[1][t],0,.0001f,"hosted ping first right silent");near(out[1][t*2],1,.0001f,"hosted ping first pair right");near(out[0][t*3],.5f,.0001f,"hosted ping next pair left");near(out[1][t*4],.5f,.0001f,"hosted ping next pair right");
            numeric(p,"Feedback",0);out=render(p,source,rate,block);near(out[0][t],1,.0001f,"hosted zero-feedback ping left");near(out[1][t*2],1,.0001f,"hosted zero-feedback ping right");near(out[0][t*3],0,.0001f,"hosted zero-feedback ping stops after pair");
            choice(p,"Character",2);choice(p,"Stereo mode",0);numeric(p,"Feedback",0);
            Stereo tone{{std::vector<float>(size_t(rate*.6)),std::vector<float>(size_t(rate*.6))}};
            for(size_t i=0;i<tone[0].size();++i)tone[0][i]=tone[1][i]=float(.2*std::sin(2*juce::MathConstants<double>::pi*1000*i/rate));
            auto coloured=render(p,tone,rate,block);double power=0;const int begin=int(rate*.3);
            for(size_t i=size_t(begin);i<coloured[0].size();++i)power+=double(coloured[0][i])*coloured[0][i];
            const double colourGain=20*std::log10(std::sqrt(power/(coloured[0].size()-size_t(begin)))/(.2/std::sqrt(2.)));
            require(colourGain>0&&colourGain<2.5,"hosted Plex gain matches measured operating point across sample rates");
            std::cout<<"PASS VST3 audio + Plex colour "<<rate<<" Hz / "<<block<<" frames; Plex 1kHz gain "<<colourGain<<" dB\n";
        }
        base(p);choice(p,"Sync",1);head.bpm=150;
        auto out=render(p,impulse(48000),48000,127);near(out[0][19200],1,.0001f,"host tempo quarter at 150 BPM");
        choice(p,"Note L",3);choice(p,"Rhythm L",1);out=render(p,impulse(48000),48000,127);near(out[0][14400],1,.0001f,"host tempo dotted eighth");
        choice(p,"Note L",2);choice(p,"Rhythm L",2);out=render(p,impulse(48000),48000,127);near(out[0][12800],1,.0001f,"host tempo quarter triplet");
        choice(p,"Rhythm L",0);head.available=false;numeric(p,"Manual tempo",100);out=render(p,impulse(48000),48000,127);near(out[0][28800],1,.0001f,"manual BPM when host has no tempo");head.available=true;
        base(p);choice(p,"Link L/R",0);numeric(p,"Time R",200);numeric(p,"Ducking",17);numeric(p,"Duck attack",13);numeric(p,"Duck release",390);
        render(p,impulse(24000),48000,127);
        juce::MemoryBlock saved;p.getStateInformation(saved);numeric(p,"Ducking",0);p.setStateInformation(saved.getData(),static_cast<int>(saved.getSize()));
        near(parameter(p,"Ducking")->getValue(),parameter(p,"Ducking")->getValueForText("17"),.0001f,"VST3 state restores ducking");
        numeric(p,"Ducking",0);
        out=render(p,impulse(24000),48000,127);near(out[0][4800],1,.0002f,"VST3 state restores left time");near(out[1][9600],1,.0002f,"VST3 state restores right time");
        base(p);numeric(p,"Mix",0);numeric(p,"Level",-6);Stereo constant{{std::vector<float>(48000,.25f),std::vector<float>(48000,-.25f)}};
        out=render(p,constant,48000,512);near(out[0].back(),.25f*std::pow(10.f,-6.f/20),.0001f,"hosted output gain");near(out[1].back(),-out[0].back(),.0001f,"dry stereo preserved");
        choice(p,"Bypass",1);out=render(p,constant,48000,512);near(out[0].back(),.25f,.0001f,"hosted bypass unity");
        const juce::File output(juce::String::fromUTF8(argv[2]));output.createDirectory();
        // A generated plucked phrase, identical for each render. No third-party recording.
        Stereo phrase{{std::vector<float>(48000*8),std::vector<float>(48000*8)}};
        const std::array<double,8> pitches{{220,329.6276,261.6256,391.9954,293.6648,440,329.6276,261.6256}};
        for(size_t note=0;note<pitches.size();++note)for(int i=0;i<24000;++i){
            const double t=i/48000.,f=pitches[note],env=(1-std::exp(-t*650))*std::exp(-t*8);
            float v=0;for(int h=1;h<=9;++h)v+=static_cast<float>(std::sin(2*juce::MathConstants<double>::pi*f*h*t)*env/(h*h));
            v*=.35f;const size_t k=note*24000+static_cast<size_t>(i);phrase[0][k]=phrase[1][k]=v;
        }
        writeWav(output.getChildFile("00_Dry.wav"),phrase);
        for(int kind=0;kind<3;++kind){base(p);choice(p,"Sync",1);head.bpm=120;choice(p,"Note L",3);choice(p,"Rhythm L",1);numeric(p,"Mix",35);numeric(p,"Feedback",45);choice(p,"Character",kind);
            out=render(p,phrase,48000,512);writeWav(output.getChildFile(juce::String(kind+1).paddedLeft('0',2)+"_"+juce::StringArray{"Digital","Tape","Plex"}[kind]+".wav"),out);
        }
        for(int rev=0;rev<2;++rev){base(p);numeric(p,"Time L",250);numeric(p,"Feedback",35);numeric(p,"Mix",100);numeric(p,"Reverb",100);numeric(p,"Reverb decay",2);choice(p,"Reverb type",rev);out=render(p,phrase,48000,512);writeWav(output.getChildFile(rev==0?"06_Hall_2s.wav":"07_Plate_2s.wav"),out);}
        for(int duck:{0,12}){base(p);numeric(p,"Time L",250);numeric(p,"Feedback",60);numeric(p,"Mix",45);numeric(p,"Ducking",static_cast<float>(duck));numeric(p,"Reverb",25);out=render(p,phrase,48000,512);writeWav(output.getChildFile(duck==0?"04_Duck_Off.wav":"05_Duck_12dB.wav"),out);}
        // Isolated pluck: make pair levels easy to hear without overlapping notes.
        Stereo pairSource{{std::vector<float>(48000*6),std::vector<float>(48000*6)}};
        for(int i=0;i<5760;++i){const double t=i/48000.;const float v=float(.35*(std::sin(2*juce::MathConstants<double>::pi*220*t)+.25*std::sin(2*juce::MathConstants<double>::pi*440*t))*(1-std::exp(-1200*t))*std::exp(-55*t));pairSource[0][i]=pairSource[1][i]=v;}
        writeWav(output.getChildFile("08_Pair_Dry.wav"),pairSource);
        for(int mode:{2,1})for(int fb:{0,50}){base(p);numeric(p,"Time L",300);numeric(p,"Feedback",float(fb));choice(p,"Stereo mode",mode);out=render(p,pairSource,48000,127);writeWav(output.getChildFile(juce::String(mode==2?"09_PingPong_FB":"10_Wide_FB")+juce::String(fb)+".wav"),out);}
        base(p);numeric(p,"Time L",300);numeric(p,"Feedback",50);choice(p,"Stereo mode",2);choice(p,"Character",2);out=render(p,pairSource,48000,127);writeWav(output.getChildFile("11_PingPong_Plex_FB50.wav"),out);
        {base(p);head.bpm=150;choice(p,"Sync",1);choice(p,"Note L",3);choice(p,"Rhythm L",1);render(p,impulse(512),48000,512);
         auto editor=std::unique_ptr<juce::AudioProcessorEditor>(p.createEditorAndMakeActive());require(editor!=nullptr,"VST3 editor opens");editor->setSize(760,460);
#if JUCE_MAC
         if(juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()!=nullptr){auto* inner=nativePluginEditor(*editor);require(inner!=nullptr,"native plugin editor attached");auto* surface=inner->getChildComponent(0);require(surface!=nullptr,"native editor canvas exists");juce::TextButton* sync=nullptr;
         for(int i=0;i<surface->getNumChildComponents();++i)if(auto* button=dynamic_cast<juce::TextButton*>(surface->getChildComponent(i)))if(button->getButtonText()=="Sync")sync=button;
         require(sync!=nullptr,"hosted Sync button exists");sync->setToggleState(false,juce::dontSendNotification);sync->onClick();render(p,impulse(512),48000,512);near(parameter(p,"Time L")->getValue(),parameter(p,"Time L")->getValueForText("300"),.0001f,"hosted Sync off retains dotted note at actual project tempo");
         numeric(p,"Time L",200);render(p,impulse(512),48000,512);sync->setToggleState(true,juce::dontSendNotification);sync->onClick();render(p,impulse(512),48000,512);near(parameter(p,"Note L")->getValue(),3.f/6,.0001f,"hosted Sync on finds eighth note");near(parameter(p,"Rhythm L")->getValue(),0,.0001f,"hosted Sync on restores straight rhythm");
         juce::TextButton* tap=nullptr;juce::Slider* time=nullptr;
         for(int i=0;i<surface->getNumChildComponents();++i){auto* c=surface->getChildComponent(i);if(auto* b=dynamic_cast<juce::TextButton*>(c))if(b->getButtonText()=="Tap")tap=b;for(int j=0;j<c->getNumChildComponents();++j)if(auto* slider=dynamic_cast<juce::Slider*>(c->getChildComponent(j)))if(slider->getName()=="Time L")time=slider;}
         require(tap&&time,"hosted Tap and Time L exist");
         const auto edit=[&](const char* text){juce::MessageManager::getInstance()->runDispatchLoopUntil(70);juce::Label* label=nullptr;for(int i=0;i<time->getNumChildComponents();++i)if(auto* l=dynamic_cast<juce::Label*>(time->getChildComponent(i)))label=l;require(label!=nullptr,"hosted Time numeric label");const auto point=label->getLocalBounds().getCentre().toFloat();const auto now=juce::Time::getCurrentTime();juce::MouseEvent event(juce::Desktop::getInstance().getMainMouseSource(),point,juce::ModifierKeys::leftButtonModifier,1,0,0,0,0,label,label,now,point,now,2,false);static_cast<juce::Component*>(label)->mouseDoubleClick(event);require(label->isBeingEdited(),"hosted Time double-click opens entry");label->getCurrentTextEditor()->setText(text,false);juce::MessageManager::getInstance()->runDispatchLoopUntil(70);require(label->isBeingEdited(),"hosted editor survives timer refresh");label->hideEditor(false);};
         sync->setToggleState(false,juce::dontSendNotification);sync->onClick();edit("426.5 ms");near(parameter(p,"Time L")->getCurrentValueAsText().getFloatValue(),426.5f,.11f,"hosted Time millisecond entry");
         sync->setToggleState(true,juce::dontSendNotification);sync->onClick();edit("1/16");near(parameter(p,"Note L")->getValue(),4.f/6,.0001f,"hosted Time note entry");
         sync->setToggleState(false,juce::dontSendNotification);sync->onClick();tap->onClick();juce::MessageManager::getInstance()->runDispatchLoopUntil(80);tap->onClick();render(p,impulse(512),48000,512);require(parameter(p,"Sync")->getValue()<.5f,"hosted free Tap keeps Sync off");near(parameter(p,"Time L")->getCurrentValueAsText().getFloatValue(),80,12,"hosted rapid free Tap below 200ms");
         sync->setToggleState(true,juce::dontSendNotification);sync->onClick();tap->onClick();juce::MessageManager::getInstance()->runDispatchLoopUntil(200);tap->onClick();render(p,impulse(512),48000,512);require(parameter(p,"Sync")->getValue()>.5f,"hosted synced Tap keeps Sync on");near(parameter(p,"Note L")->getValue(),3.f/6,.0001f,"hosted Tap snaps to eighth at 150 BPM");near(parameter(p,"Rhythm L")->getValue(),0,.0001f,"hosted Tap selects straight rhythm");
         std::cout<<"PASS hosted Time double-click ms/note entry, rapid free Tap and synced division Tap at 150 BPM\n";}

         else std::cout<<"SKIP native wrapper control audit: no desktop display; rerun with desktop access\n";
#endif
        }
        p.setPlayHead(nullptr);p.releaseResources();
        std::cout<<"PASS: VST3 binary discovery, audio, host BPM, dotted/triplet, manual fallback, state, output, bypass, editor; comparison WAV files written\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<"\n";return 1;}
}
