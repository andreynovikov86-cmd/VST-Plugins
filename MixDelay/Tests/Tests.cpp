#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <iostream>
#include <stdexcept>
void require(bool yes,const char* message){if(!yes)throw std::runtime_error(message);}
void near(float a,float b,float tol,const char* text){require(std::abs(a-b)<tol,text);}
void set(MixDelayProcessor& p,const char* id,float v){auto* param=p.parameters.getParameter(id);param->setValueNotifyingHost(param->convertTo0to1(v));}

juce::MouseEvent pointerEvent(juce::Component& c,juce::Point<float> point,juce::Point<float> down,bool moved){
    const auto time=juce::Time::getCurrentTime();
    return {juce::Desktop::getInstance().getMainMouseSource(),point,juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier),1,0,0,0,0,&c,&c,time,down,time,1,moved};
}
struct GestureProbe final:juce::AudioProcessorParameter::Listener {
    int starts=0,ends=0;
    void parameterValueChanged(int,float) override {}
    void parameterGestureChanged(int,bool begin) override {if(begin)++starts;else ++ends;}
};
juce::Label* valueLabel(juce::Slider& slider){for(int i=0;i<slider.getNumChildComponents();++i)if(auto* label=dynamic_cast<juce::Label*>(slider.getChildComponent(i)))return label;return nullptr;}

void testTapTempo(){
    mixdelay::TapTempo tap;
    require(!tap.tap(0),"first tap does not change interval");near(float(*tap.tap(120)),120,.001f,"rapid 120ms taps accepted");near(float(*tap.tap(240)),120,.001f,"rapid taps remain direct milliseconds");near(float(*tap.tap(361)),120.3333f,.001f,"tap averages human timing");require(!tap.tap(361),"duplicate timestamp ignored");require(!tap.tap(8000),"long pause starts a new tap sequence");near(float(*tap.tap(8150)),150,.001f,"new interval after pause");near(float(*tap.tap(8225)),75,.001f,"large interval change resets average");
    tap.reset();require(!tap.tap(0),"reset starts new series");near(float(*tap.tap(12000)),12000,.001f,"long whole-note taps are not limited to 20-300 BPM");near(float(*tap.tap(24000)),12000,.001f,"long-note series is retained");
    MixDelayProcessor p;p.tempo.store(100);set(p,"mix",72);set(p,"output",-3);const float manualBpm=p.value("bpm");
    for(auto division:std::array<std::array<float,3>,3>{{{{150,4,0}},{{225,4,1}},{{100,4,2}}}}){p.setTappedIntervalFromEditor(division[0]);near(p.value("noteL"),division[1],.001f,"synced tap selects sixteenth");near(p.value("rhythmL"),division[2],.001f,"synced tap selects note/dot/triplet");require(p.value("sync")==1,"synced tap keeps project Sync on");}
    for(double bpm:{20.,100.,137.,300.})for(int note=0;note<7;++note)for(int rhythm=0;rhythm<3;++rhythm){p.tempo.store(bpm);const double ms=mixdelay::timeMs(note,rhythm,bpm);p.setTappedIntervalFromEditor(ms*1.001>18000?ms:ms*1.001);near(p.value("noteL"),float(note),.001f,"all 21 note divisions selected by interval");near(p.value("rhythmL"),float(rhythm),.001f,"all straight/dotted/triplet rhythms selected");}
    p.tempo.store(100);p.setTappedIntervalFromEditor(222);near(p.value("noteL"),4,.001f,"inexact tap snaps to nearest note");near(p.value("rhythmL"),1,.001f,"inexact tap snaps to dotted sixteenth");
    set(p,"link",0);for(int mode:{0,1,2}){set(p,"mode",float(mode));p.setTappedIntervalFromEditor(100);near(p.value("noteR"),4,.001f,"global tap applies right note in all modes");near(p.value("rhythmR"),2,.001f,"global tap applies right triplet in all modes");}
    set(p,"sync",0);set(p,"noteL",0);for(float ms:{40.f,120.f,275.f,18000.f}){p.setTappedIntervalFromEditor(ms);near(p.value("timeL"),ms,.011f,"free tap uses interval directly, independent of stored note");near(p.value("timeR"),ms,.011f,"free tap updates both channels");require(p.value("sync")==0,"free tap keeps Sync off");}
    const float saved=p.value("timeL");p.setTappedIntervalFromEditor(0);p.setTappedIntervalFromEditor(std::numeric_limits<double>::quiet_NaN());near(p.value("timeL"),saved,.001f,"invalid tapped interval ignored");near(float(p.tempo.load()),100,.001f,"tap does not overwrite project BPM");near(p.value("bpm"),manualBpm,.001f,"tap does not overwrite fallback BPM");near(p.value("mix"),72,.001f,"tap preserves Mix");near(p.value("output"),-3,.001f,"tap preserves Output");
    p.setTappedIntervalFromEditor(120);juce::MemoryBlock state;p.getStateInformation(state);MixDelayProcessor restored;restored.setStateInformation(state.getData(),int(state.getSize()));near(restored.value("timeL"),120,.011f,"tapped milliseconds recalled in project");require(restored.value("sync")==0,"tapped free mode recalled");
    set(p,"sync",1);p.setTappedIntervalFromEditor(225);p.getStateInformation(state);restored.setStateInformation(state.getData(),int(state.getSize()));near(restored.value("noteL"),4,.001f,"tapped note recalled");near(restored.value("rhythmL"),1,.001f,"tapped dotted rhythm recalled");require(restored.value("sync")==1,"tapped synced mode recalled");
}

void testSyncAndPresets(){
    {MixDelayProcessor p;p.tempo.store(150);set(p,"link",0);set(p,"noteL",3);set(p,"rhythmL",1);set(p,"noteR",6);set(p,"rhythmR",2);
     p.setSyncFromEditor(false);near(p.value("timeL"),300,.011f,"Sync off converts dotted note at project tempo");near(p.value("timeR"),16.67f,.011f,"Sync off converts independent triplet right");
     p.setSyncFromEditor(true);near(p.value("noteL"),3,.001f,"Sync on roundtrip left note");near(p.value("rhythmL"),1,.001f,"Sync on roundtrip dotted rhythm");near(p.value("noteR"),6,.001f,"Sync on roundtrip 1/64 right");near(p.value("rhythmR"),2,.001f,"Sync on roundtrip triplet right");
     p.setSyncFromEditor(false);set(p,"timeL",260);set(p,"timeR",35);p.setSyncFromEditor(true);near(p.value("noteL"),2,.001f,"Sync on finds closest quarter triplet");near(p.value("rhythmL"),2,.001f,"closest rhythm includes triplets");near(p.value("noteR"),5,.001f,"Sync on independently quantizes right");
     p.setSyncFromEditor(false);set(p,"timeL",1);set(p,"timeR",18000);p.setSyncFromEditor(true);near(p.value("noteL"),6,.001f,"Sync on clamps short time to smallest note");near(p.value("rhythmL"),2,.001f,"smallest note is triplet");near(p.value("noteR"),0,.001f,"Sync on clamps long time to largest note");near(p.value("rhythmR"),1,.001f,"largest note is dotted");
     for(int mode:{0,1,2}){set(p,"mode",float(mode));set(p,"link",1);set(p,"noteL",3);set(p,"rhythmL",0);p.tempo.store(120);p.setSyncFromEditor(false);near(p.value("timeL"),250,.011f,"linked/mode Sync off uses actual left interval");near(p.value("timeR"),250,.011f,"linked/mode Sync off keeps right interval equal");p.setSyncFromEditor(true);}
    }
    {MixDelayProcessor p;near(p.value("mix"),100,.001f,"fresh Mix defaults to 100%");set(p,"mix",37);set(p,"output",-7);
     for(int i=0;i<p.getNumPrograms();++i){p.setCurrentProgram(i);near(p.value("mix"),37,.001f,"factory presets preserve Mix");near(p.value("output"),-7,.001f,"factory presets preserve Output");}
     juce::MemoryBlock preset;p.getStateInformation(preset);set(p,"mix",64);set(p,"output",-3);set(p,"feedback",71);require(p.loadUserPreset(preset),"valid user state loads");near(p.value("mix"),64,.001f,"user preset preserves Mix");near(p.value("output"),-3,.001f,"user preset preserves Output");require(p.value("feedback")!=71,"user preset restores effect settings");
     juce::MemoryBlock project;p.getStateInformation(project);set(p,"mix",1);set(p,"output",2);p.setStateInformation(project.getData(),int(project.getSize()));near(p.value("mix"),64,.001f,"project recall restores Mix");near(p.value("output"),-3,.001f,"project recall restores Output");
     const auto directory=juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("MixDelay-regression-"+juce::Uuid().toString());MixDelayUserPresets store(directory);juce::String id;
     require(store.save(juce::String::fromUTF8("Мой Tape"),preset,id).wasOk()&&id.isNotEmpty(),"save Unicode user preset");require(store.list().size()==1,"saved preset is listed");juce::MemoryBlock restored;require(store.load(id,restored).wasOk()&&restored==preset,"saved preset roundtrips");
     juce::String duplicate;require(store.save(juce::String::fromUTF8("Мой Tape"),preset,duplicate).failed(),"duplicate preset names rejected");require(store.rename(id,"Vocal Tape").wasOk(),"rename user preset");require(store.save("Vocal Tape",project,id).wasOk(),"overwrite user preset");require(store.load(id,restored).wasOk()&&restored==project,"overwrite stores new state");
     require(store.remove("../outside").failed(),"preset file IDs cannot escape directory");require(store.remove(id).wasOk()&&store.list().empty(),"delete user preset");directory.deleteRecursively();
    }
    {MixDelayProcessor p;auto editor=std::make_unique<MixDelayEditor>(p);auto* surface=editor->getChildComponent(0);juce::ComboBox* menu=nullptr;juce::ComboBox* mode=nullptr;juce::TextButton* sync=nullptr;
     for(int i=0;i<surface->getNumChildComponents();++i){auto* child=surface->getChildComponent(i);if(auto* combo=dynamic_cast<juce::ComboBox*>(child)){if(combo->getName()=="Presets")menu=combo;else if(combo->getProperties()["softRole"].toString()=="mode")mode=combo;}if(auto* button=dynamic_cast<juce::TextButton*>(child))if(button->getButtonText()=="Sync")sync=button;}
     juce::TextButton* tapButton=nullptr;for(int i=0;i<surface->getNumChildComponents();++i)if(auto* b=dynamic_cast<juce::TextButton*>(surface->getChildComponent(i)))if(b->getButtonText()=="Tap")tapButton=b;
     require(menu&&mode&&sync&&tapButton,"real editor preset, mode, Tap and Sync controls exist");require(tapButton->getRight()<sync->getX()&&mode->getRight()<tapButton->getX(),"Tap is before Sync without overlap");const float oldTime=p.value("timeL");tapButton->onClick();near(p.value("timeL"),oldTime,.001f,"first real Tap click leaves time unchanged");near(mode->getLookAndFeel().getPopupMenuFont().getHeight(),12,.001f,"mode popup uses smaller 12px font");require(menu->getLookAndFeel().getPopupMenuFont().getHeight()>12,"preset popup font is unchanged");
     set(p,"noteL",6);p.tempo.store(120);sync->setToggleState(false,juce::dontSendNotification);sync->onClick();near(p.value("timeL"),31.25f,.011f,"real Sync button converts 1/64 to ms");set(p,"timeL",375);sync->setToggleState(true,juce::dontSendNotification);sync->onClick();near(p.value("noteL"),3,.001f,"real Sync button quantizes milliseconds");near(p.value("rhythmL"),1,.001f,"real Sync button selects dotted rhythm");
     if(juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()==nullptr){std::cout<<"SKIP native preset dialogs: no display available; run the regression with desktop access for modal UI coverage\n";return;}
     const auto name="UI preset "+juce::Uuid().toString();auto finishDialog=[&](const juce::String& text,int answer){auto* dialog=dynamic_cast<juce::AlertWindow*>(juce::ModalComponentManager::getInstance()->getModalComponent(0));require(dialog!=nullptr,"preset action opens dialog");if(auto* field=dialog->getTextEditor("name"))field->setText(text);auto completed=std::make_shared<bool>(false);juce::ModalComponentManager::getInstance()->attachCallback(dialog,juce::ModalCallbackFunction::create([completed](int){*completed=true;}));dialog->exitModalState(answer);const double deadline=juce::Time::getMillisecondCounterHiRes()+3000;while(!*completed&&juce::Time::getMillisecondCounterHiRes()<deadline)juce::MessageManager::getInstance()->runDispatchLoopUntil(20);require(*completed,"preset modal callback completed before deadline");};
     auto choose=[&](int id){menu->setSelectedId(id,juce::sendNotificationSync);};
     set(p,"mix",31);set(p,"output",-8);set(p,"feedback",61);choose(100001);finishDialog(name,1);const auto identity=p.getUserPresetId();require(identity.isNotEmpty(),"Save as from factory creates a user preset");
     MixDelayUserPresets store;juce::MemoryBlock stored;require(store.load(identity,stored).wasOk(),"UI Save as writes user file");choose(1);near(p.value("mix"),31,.001f,"UI factory selection preserves Mix");near(p.value("output"),-8,.001f,"UI factory selection preserves Output");
     auto chooseName=[&](const juce::String& title){for(int i=0;i<menu->getNumItems();++i)if(menu->getItemText(i)==title){choose(menu->getItemId(i));return;}require(false,"user preset found in menu");};
     set(p,"mix",47);set(p,"output",-4);chooseName(name);near(p.value("feedback"),61,.001f,"UI user selection restores effect");near(p.value("mix"),47,.001f,"UI user selection preserves Mix");near(p.value("output"),-4,.001f,"UI user selection preserves Output");
     set(p,"feedback",72);choose(100002);choose(1);chooseName(name);near(p.value("feedback"),72,.001f,"UI Save overwrites current user preset");choose(100003);finishDialog(name+" renamed",1);require(p.getUserPresetId()==identity,"UI rename retains identity");choose(100004);finishDialog({},0);require(store.load(identity,stored).wasOk(),"UI Delete cancel preserves file");choose(100004);finishDialog({},1);require(store.load(identity,stored).failed(),"UI Delete removes user file");
    }
}

int main(){
    juce::ScopedJuceInitialiser_GUI init;
    try {
        testTapTempo();testSyncAndPresets();
        using namespace mixdelay;
        near(static_cast<float>(timeMs(2,0,120)),500,.001f,"quarter timing");
        near(static_cast<float>(timeMs(3,1,120)),375,.001f,"dotted eighth timing");
        near(static_cast<float>(timeMs(2,2,120)),333.3333f,.001f,"triplet timing");
        Engine e;Settings s;s.sync=false;s.timeL=100;s.timeR=200;s.feedback=0;s.mix=100;s.link=false;
        auto impulse=[&](Settings settings,int n=48000){e.prepare(48000);std::array<std::vector<float>,2> b{{std::vector<float>(n),std::vector<float>(n)}};b[0][0]=b[1][0]=1;e.process(b[0].data(),b[1].data(),n,settings);return b;};
        auto b=impulse(s);near(b[0][4800],1,.0001f,"left repeat time");near(b[1][9600],1,.0001f,"right repeat time");near(b[1][4800],0,.0001f,"right independence");
        s.link=true;b=impulse(s);near(b[1][4800],1,.0001f,"link timing");
        e.prepare(48000);std::vector<float> l(12000),r(12000);l[0]=1;e.process(l.data(),r.data(),12000,s);near(l[4800],1.f,.0001f,"linked stereo preserves left");near(r[4800],0.f,.0001f,"link does not mix audio channels");
        s.mode=1;b=impulse(s);near(b[0][4800],1,.0001f,"wide left");near(b[1][5424],1,.0001f,"wide 13ms offset");
        s.mode=2;s.feedback=50;b=impulse(s);near(b[0][4800],1,.0001f,"ping first left");near(b[1][4800],0,.0001f,"ping first right silent");near(b[1][9600],1,.0001f,"ping first pair right equals left");near(b[0][14400],.5f,.0001f,"ping next pair left");near(b[1][19200],.5f,.0001f,"ping next pair right equals left");
        s.feedback=0;b=impulse(s);near(b[0][4800],1,.0001f,"ping feedback zero left");near(b[1][9600],1,.0001f,"ping feedback zero right");near(b[0][14400],0,.0001f,"ping feedback zero no next pair");
        // Ducking must reduce only wet signal, hit 24dB cap and recover after silence.
        s.mode=0;s.duck=24;s.attack=5;s.release=250;s.feedback=0;e.prepare(48000);
        l.assign(48000,.5f);r=l;e.process(l.data(),r.data(),48000,s);near(e.reduction(),24,.02f,"duck reduction limit");near(l.back(),.5f*std::pow(10.f,-24.f/20),.001f,"duck applies to wet");
        l.assign(96000,0);r=l;e.process(l.data(),r.data(),96000,s);require(e.reduction()<.05,"duck release recovery");
        s.mix=0;e.prepare(48000);l.assign(48000,.5f);r=l;e.process(l.data(),r.data(),48000,s);near(l.back(),.5f,.0001f,"dry not ducked");
        for(int kind=0;kind<3;++kind)for(int mode=0;mode<3;++mode)for(int rev=0;rev<2;++rev){
            s=Settings{};s.sync=false;s.timeL=10;s.timeR=13;s.link=false;s.character=kind;s.mode=mode;s.reverbType=rev;s.reverb=60;s.feedback=95;s.mix=100;
            b=impulse(s,144000);double energy=0;for(auto& ch:b)for(float v:ch){require(std::isfinite(v)&&std::abs(v)<10,"finite stable feedback");energy+=v*v;}require(energy>.001,"audible tail");
        }
        // Both reverb networks must have a measurable, distinct response.
        s=Settings{};s.sync=false;s.timeL=10;s.feedback=0;s.reverb=100;s.mix=100;s.reverbType=0;auto hall=impulse(s);
        s.reverbType=1;auto plate=impulse(s);double diff=0;for(size_t i=0;i<hall[0].size();++i)diff+=std::abs(hall[0][i]-plate[0][i]);require(diff>.1,"hall/plate differ");
        {MixDelayProcessor tail;set(tail,"sync",0);set(tail,"timeL",500);set(tail,"feedback",0);set(tail,"mode",2);require(tail.getTailLengthSeconds()>=1.,"host tail includes complete zero-feedback Ping Pong pair");set(tail,"mode",1);require(tail.getTailLengthSeconds()>=.513,"host tail includes Wide offset");}
        MixDelayProcessor p;set(p,"noteL",3);set(p,"rhythmL",1);set(p,"timeR",271);set(p,"duck",19);set(p,"attack",17);set(p,"release",400);set(p,"link",0);
        juce::MemoryBlock state;p.getStateInformation(state);MixDelayProcessor restored;restored.setStateInformation(state.getData(),static_cast<int>(state.getSize()));
        for(const auto* id:{"noteL","rhythmL","timeR","duck","attack","release","link"})near(p.value(id),restored.value(id),.001f,"state round trip");
        p.setCurrentProgram(3);require(p.value("sync")==0&&p.value("timeL")==95,"slap preset");p.setCurrentProgram(2);require(p.value("mode")==2,"ping preset");
        p.prepareToPlay(48000,512);juce::AudioBuffer<float> block(2,512);block.clear();juce::MidiBuffer midi;p.processBlock(block,midi);require(!p.hostTempo.load(),"tempo fallback");near(static_cast<float>(p.tempo.load()),120,.001f,"manual BPM fallback");
        for(double sr:{44100.,96000.,192000.}){e.prepare(sr);s=Settings{};s.sync=false;s.timeL=1;s.mix=100;s.feedback=0;std::vector<float> mono(4096);mono[0]=1;e.process(mono.data(),nullptr,4096,s);for(float v:mono)require(std::isfinite(v),"mono sample rates");}
        {MixDelayProcessor ui;DelayTime left(ui,false),right(ui,true);
         require(left.isEnabled()&&right.isEnabled(),"Time controls always active");
         left.knob.setValue(3,juce::sendNotificationSync);near(ui.value("noteL"),3,.001f,"synced time knob selects eighth");
         right.knob.setValue(2,juce::sendNotificationSync);near(ui.value("noteL"),4,.001f,"linked right time updates common note");
         set(ui,"link",0);right.refresh();right.knob.setValue(5,juce::sendNotificationSync);near(ui.value("noteR"),1,.001f,"unlinked right time selects half");
         set(ui,"sync",0);left.refresh();left.knob.setValue(600,juce::sendNotificationSync);near(ui.value("timeL"),600,.11f,"free time knob edits milliseconds");}
        {MixDelayProcessor ui;DelayLook look;
         for(const char* id:{"feedback","mix","reverb"}){
             auto* parameter=ui.parameters.getParameter(id);require(parameter->getNormalisableRange().interval==1,"percentage parameters have whole-number steps");
             set(ui,id,50.4f);near(ui.value(id),50,.001f,"fractional percentage rounds to whole value");
             DelayControl field(ui,id,id,DelayControl::Style::amount);field.setLookAndFeel(&look);field.setBounds(0,0,210,60);
             field.knob.setValue(51.3,juce::sendNotificationSync);near(ui.value(id),51,.001f,"percentage UI uses whole-number steps");require(!field.knob.getTextFromValue(field.knob.getValue()).containsChar('.'),"percentage text has no decimal part");
         }
         DelayTime time(ui,false);time.setLookAndFeel(&look);time.setBounds(0,0,144,147);require(time.knob.isTextBoxEditable(),"Time enables manual entry");
         auto* text=valueLabel(time.knob);require(text!=nullptr,"Time numeric label exists");
         const auto start=text->getLocalBounds().getCentre().toFloat();const float old=ui.value("noteL");
         static_cast<juce::Component*>(text)->mouseDown(pointerEvent(*text,start,start,false));static_cast<juce::Component*>(text)->mouseDrag(pointerEvent(*text,start.translated(0,-40),start,true));static_cast<juce::Component*>(text)->mouseUp(pointerEvent(*text,start.translated(0,-40),start,true));
         require(ui.value("noteL")!=old&&!text->isBeingEdited(),"Time centre label forwards vertical drag without editing");
         static_cast<juce::Component*>(text)->mouseDown(pointerEvent(*text,start,start,false));static_cast<juce::Component*>(text)->mouseUp(pointerEvent(*text,start,start,false));require(!text->isBeingEdited(),"single click Time does not open entry");
         for(bool synced:{false,true}){
             set(ui,"sync",synced?1:0);time.refresh();text=valueLabel(time.knob);auto point=text->getLocalBounds().getCentre().toFloat();
             GestureProbe probe;auto* param=ui.parameters.getParameter(synced?"noteL":"timeL");param->addListener(&probe);
             static_cast<juce::Component*>(text)->mouseDoubleClick(pointerEvent(*text,point,point,false));require(text->isBeingEdited(),"Time double click opens editor");
             text->getCurrentTextEditor()->setText(synced?"1/16":"426,5 ms",false);time.refresh();require(text->isBeingEdited(),"timer refresh leaves typed Time intact");text->hideEditor(false);
             near(ui.value(synced?"noteL":"timeL"),synced?4:426.5f,.021f,"Time manual entry writes note/ms parameter");require(probe.starts==probe.ends&&probe.starts>0,"manual Time automation gestures balanced");param->removeListener(&probe);
             const double saved=time.knob.getValue();near(float(time.knob.getValueFromText("garbage")),float(saved),.001f,"invalid input preserves current Time");
             static_cast<juce::Component*>(text)->mouseDoubleClick(pointerEvent(*text,point,point,false));text->getCurrentTextEditor()->setText(synced?"1/2":"999",false);text->hideEditor(true);near(float(time.knob.getValue()),float(saved),.001f,"cancel leaves Time unchanged");
             if(!synced)near(float(time.knob.getValueFromText("1.25 s")),1250,.001f,"manual Time accepts seconds");
         }
         struct NumericCase {const char* id;DelayControl::Style style;float start,typed;const char* text;int width,height;};
         for(const auto& spec:std::initializer_list<NumericCase>{
             {"feedback",DelayControl::Style::amount,50,62,"62 %",210,72},
             {"mix",DelayControl::Style::amount,50,42,"42 %",210,58},
             {"duck",DelayControl::Style::smallAmount,12,8.5f,"8.5 dB",202,49},
             {"reverb",DelayControl::Style::smallAmount,50,31,"31 %",218,49},
             {"hpf",DelayControl::Style::filter,200,1200,"1.2 kHz",202,28},
             {"lpf",DelayControl::Style::filter,5000,2500,"2.5 kHz",202,28},
             {"output",DelayControl::Style::inlineValue,-6,-12.5f,"-12.5 dB",210,25},
             {"attack",DelayControl::Style::dragValue,5,7.2f,"7.2 ms",95,25},
             {"release",DelayControl::Style::dragValue,250,410,"410 ms",102,25},
             {"decay",DelayControl::Style::dragValue,2,3.4f,"3.4 s",92,25}}){
             const auto* id=spec.id;set(ui,id,spec.start);
             DelayControl field(ui,id,id,spec.style);field.setLookAndFeel(&look);field.setBounds(0,0,spec.width,spec.height);auto* label=valueLabel(field.knob);require(label!=nullptr,"numeric gesture label exists");
             auto* parameter=ui.parameters.getParameter(id);GestureProbe gestures;parameter->addListener(&gestures);
             auto point=label->getLocalBounds().getCentre().toFloat();float before=ui.value(id);const bool snaps=field.knob.getSliderSnapsToMousePosition();
             label->mouseDown(pointerEvent(*label,point,point,false));require(!label->isBeingEdited(),"numeric mouseDown does not start editor");near(ui.value(id),before,.001f,"numeric press does not jump value");
             label->mouseDrag(pointerEvent(*label,point.translated(0,-35),point,true));static_cast<juce::Component*>(label)->mouseUp(pointerEvent(*label,point.translated(0,-35),point,true));
             require(ui.value(id)>before&&!label->isBeingEdited(),"numeric upward drag increases value without editor");require(gestures.starts==1&&gestures.ends==1,"numeric drag is one balanced host gesture");
             require(field.knob.getSliderSnapsToMousePosition()==snaps,"numeric drag preserves track click behaviour");
             before=ui.value(id);label->mouseDown(pointerEvent(*label,point,point,false));label->mouseDrag(pointerEvent(*label,point.translated(0,35),point,true));static_cast<juce::Component*>(label)->mouseUp(pointerEvent(*label,point.translated(0,35),point,true));
             require(ui.value(id)<before&&!label->isBeingEdited(),"numeric downward drag decreases value without editor");
             const int starts=gestures.starts;label->mouseDown(pointerEvent(*label,point,point,false));static_cast<juce::Component*>(label)->mouseUp(pointerEvent(*label,point,point,false));require(label->isBeingEdited(),"simple click opens numeric entry on release");require(gestures.starts==starts,"simple click does not start automation before editing");
             label->getCurrentTextEditor()->setText(spec.text,false);label->hideEditor(false);
             near(ui.value(id),spec.typed,.021f,"numeric text entry writes audio parameter and parses units");require(gestures.starts==gestures.ends,"numeric editing balances automation gestures");
             juce::Label* title=nullptr;for(int i=0;i<field.getNumChildComponents();++i)if(auto* candidate=dynamic_cast<juce::Label*>(field.getChildComponent(i)))title=candidate;
             require(title&&title->getComponentAt(title->getLocalBounds().getCentre())==title,"parameter name receives double-clicks");
             static_cast<juce::Component*>(&field)->mouseDoubleClick(pointerEvent(*title,title->getLocalBounds().getCentre().toFloat(),{},false));
             near(ui.value(id),parameter->convertFrom0to1(parameter->getDefaultValue()),.021f,"double-click parameter name resets its default");require(gestures.starts==gestures.ends,"name reset balances automation gestures");parameter->removeListener(&gestures);
         }
         for(bool sync:{false,true}){set(ui,"sync",sync?1:0);time.refresh();time.knob.setValue(sync?1:1200,juce::sendNotificationSync);
             juce::Label* title=nullptr;for(int i=0;i<time.getNumChildComponents();++i)if(auto* candidate=dynamic_cast<juce::Label*>(time.getChildComponent(i)))title=candidate;
             require(title!=nullptr,"Time name exists");static_cast<juce::Component*>(&time)->mouseDoubleClick(pointerEvent(*title,title->getLocalBounds().getCentre().toFloat(),{},false));near(ui.value(sync?"noteL":"timeL"),sync?2:375,.021f,"double-click Time name resets current note or milliseconds");
         }
         DelayTime right(ui,true);right.setLookAndFeel(&look);right.setBounds(0,0,144,147);
         for(bool sync:{false,true})for(bool link:{false,true}){set(ui,"sync",sync?1:0);set(ui,"link",link?1:0);right.refresh();right.knob.setValue(sync?1:1200,juce::sendNotificationSync);
             juce::Label* title=nullptr;for(int i=0;i<right.getNumChildComponents();++i)if(auto* candidate=dynamic_cast<juce::Label*>(right.getChildComponent(i)))title=candidate;
             require(title!=nullptr,"Time R name exists");static_cast<juce::Component*>(&right)->mouseDoubleClick(pointerEvent(*title,title->getLocalBounds().getCentre().toFloat(),{},false));
             near(ui.value(sync?(link?"noteL":"noteR"):(link?"timeL":"timeR")),sync?2:link?375:500,.021f,"Time R name resets the active linked or independent parameter default");
         }

        }
        {p.setCurrentProgram(7);auto editor=std::make_unique<MixDelayEditor>(p);
         require(editor->getWidth()==mixdelay::ui::width&&editor->getHeight()==mixdelay::ui::height,"Soft Studio default size");
         auto* initialSurface=editor->getChildComponent(0);int numericFields=0;
         for(int i=0;i<initialSurface->getNumChildComponents();++i){auto* component=initialSurface->getChildComponent(i);
             if(auto* control=dynamic_cast<DelayControl*>(component)){++numericFields;auto& slider=control->knob;auto* text=valueLabel(slider);require(text!=nullptr,"real editor numeric label exists");
                 if(slider.getProperties()["softRole"].toString()=="amount")require(text->getFont().getHeight()>=26,"real editor amount uses the custom font");
                 const double saved=slider.getValue();slider.setValue(slider.proportionOfLengthToValue(.5),juce::sendNotificationSync);const double before=slider.getValue();auto point=text->getLocalBounds().getCentre().toFloat();
                 text->mouseDown(pointerEvent(*text,point,point,false));text->mouseDrag(pointerEvent(*text,point.translated(0,-20),point,true));static_cast<juce::Component*>(text)->mouseUp(pointerEvent(*text,point.translated(0,-20),point,true));
                 require(slider.getValue()>before&&!text->isBeingEdited(),"every real editor numeric value drags vertically");slider.setValue(saved,juce::sendNotificationSync);
             }
             if(auto* time=dynamic_cast<DelayTime*>(component))require(valueLabel(time->knob)->getFont().getHeight()>=27,"real editor Time uses the custom font");
         }require(numericFields==10,"all ten editable numeric fields verified in the real editor");
         const auto folder=juce::File(juce::String::fromUTF8(__FILE__)).getParentDirectory().getParentDirectory();
         auto preview=[&](const char* name){auto image=editor->createComponentSnapshot(editor->getLocalBounds());auto file=folder.getChildFile(name);file.deleteFile();auto stream=file.createOutputStream();require(stream!=nullptr,"preview output");juce::PNGImageFormat png;require(png.writeImageToStream(image,*stream),"preview encoding");};
         require(editor->getLookAndFeel().findColour(juce::Slider::thumbColourId)==juce::Colour(0xffff927f),"editor uses the dark palette");preview("preview-dark.png");preview("preview.png");
         editor.reset();editor=std::make_unique<MixDelayEditor>(p);require(editor->getLookAndFeel().findColour(juce::Slider::thumbColourId)==juce::Colour(0xffff927f),"reopened editor stays dark");
         p.setCurrentProgram(1);require(editor->getLookAndFeel().findColour(juce::Slider::thumbColourId)==juce::Colour(0xffff927f),"preset leaves dark palette");p.setCurrentProgram(7);
         editor->setSize(mixdelay::ui::minWidth,mixdelay::ui::minHeight);require(editor->getWidth()==mixdelay::ui::minWidth,"compact resizing");preview("preview-compact.png");
         // Parameter widgets remain attached and map to the existing host IDs.
         auto* surface=editor->getChildComponent(0);juce::Slider* fb=nullptr;bool hasThemeButton=false;
         for(int i=0;i<surface->getNumChildComponents();++i){auto* child=surface->getChildComponent(i);if(child->getName()=="Theme")hasThemeButton=true;
             for(int j=0;j<child->getNumChildComponents();++j)if(child->getChildComponent(j)->getName()=="feedback")fb=dynamic_cast<juce::Slider*>(child->getChildComponent(j));}
         require(fb&&!hasThemeButton,"find Feedback and no theme control");fb->setValue(62,juce::sendNotificationSync);near(p.value("feedback"),62,.001f,"Soft Studio feedback attachment");
         editor->setSize(mixdelay::ui::width,mixdelay::ui::height);set(p,"sync",0);set(p,"link",0);set(p,"timeL",18000);set(p,"timeR",1);
         for(int i=0;i<surface->getNumChildComponents();++i)if(auto* t=dynamic_cast<DelayTime*>(surface->getChildComponent(i)))t->refresh();
         preview("preview-free-time.png");
         p.setCurrentProgram(2);editor=std::make_unique<MixDelayEditor>(p);preview("preview-routing.png");p.setCurrentProgram(7);
        }
        std::cout<<"PASS: timing, dotted/triplets, stereo/link, wide, ping-pong, duck/GR/recovery, dry, feedback, Hall/Plate, state, presets, fallback, sample rates, Soft Studio dark-only editor/attachments, whole percentages, Time double-click entry/Tap, all numeric click/vertical drag/name reset\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<"\n";return 1;}
}
