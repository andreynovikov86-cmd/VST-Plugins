// Offline measurement of the installed EchoBoy Jr and the current MixDelay engine.
// No audio device or plug-in installation. Raw files: interleaved stereo float32, 48 kHz.
#include <juce_audio_utils/juce_audio_utils.h>
#include "../Source/Engine.h"
#include <array>
#include <vector>
#include <iostream>
#include <stdexcept>
#include <random>
#include <fstream>
using Stereo=std::array<std::vector<float>,2>;
constexpr int rate=48000,block=256;
double referenceBpm=120;
struct Head:juce::AudioPlayHead { mutable int64_t position=0;juce::Optional<PositionInfo> getPosition() const override {PositionInfo p;p.setBpm(referenceBpm);p.setIsPlaying(true);p.setTimeInSamples(position);p.setTimeInSeconds(double(position)/rate);p.setPpqPosition(double(position)/rate*referenceBpm/60);p.setTimeSignature(TimeSignature{4,4});return p;}};
void require(bool ok,const std::string& message){if(!ok)throw std::runtime_error(message);}
void set(juce::AudioPluginInstance& p,const char* name,float value,bool choice=false){
 for(auto* v:p.getParameters())if(v->getName(256)==name){
  const float normal=choice?value/std::max(1,v->getNumSteps()-1):v->getValueForText(juce::String(value,6));
  v->setValueNotifyingHost(normal);std::cout<<name<<"="<<v->getCurrentValueAsText()<<" (normalized "<<normal<<")\n";return;
 }throw std::runtime_error(std::string("Missing ")+name);
}
void write(const juce::File& directory,const std::string& name,const Stereo& data){
 std::ofstream f(directory.getChildFile(name+".f32").getFullPathName().toStdString(),std::ios::binary);
 require(bool(f),"Output file");for(size_t i=0;i<data[0].size();++i){const float pair[]{data[0][i],data[1][i]};f.write(reinterpret_cast<const char*>(pair),sizeof(pair));}
}
Stereo render(juce::AudioPluginInstance& p,const Stereo& input,Head& head){
 Stereo output=input;juce::MidiBuffer midi;juce::AudioBuffer<float> b(2,block);
 // Warm silence flushes previous tails and lets normalized parameter changes settle.
 for(int i=0;i<rate*6;i+=block){b.clear();p.processBlock(b,midi);head.position+=block;if(i%(block*4)==0)juce::MessageManager::getInstance()->runDispatchLoopUntil(1);}
 for(size_t start=0;start<input[0].size();start+=block){const int n=std::min(size_t(block),input[0].size()-start);b.setSize(2,n,false,false,true);
  for(int c=0;c<2;++c)b.copyFrom(c,0,input[c].data()+start,n);p.processBlock(b,midi);head.position+=n;if(start%(block*16)==0)juce::MessageManager::getInstance()->runDispatchLoopUntil(1);
  for(int c=0;c<2;++c)for(int i=0;i<n;++i){float v=b.getSample(c,i);require(std::isfinite(v),"Nonfinite reference");output[c][start+i]=v;}
 }return output;
}
int main(int argc,char** argv){juce::ScopedJuceInitialiser_GUI init;try{
 require(argc>=4&&argc<=7,"Usage: PlexReferenceHost PLUGIN_PATH OUTPUT_DIRECTORY reference|engine [plex|tape] [repeats|loud|file WAV_PATH]");
 const bool studioTape=argc>=5&&std::string(argv[4])=="tape";
 if(argc>=5)require(studioTape||std::string(argv[4])=="plex","Unknown measurement style");
 const bool repeatStudy=argc>=6&&std::string(argv[5])=="repeats",loudStudy=argc>=6&&std::string(argv[5])=="loud",fileStudy=argc==7&&std::string(argv[5])=="file";
 if(argc>=6)require(repeatStudy||loudStudy||fileStudy,"Unknown measurement suite");
 referenceBpm=juce::SystemStats::getEnvironmentVariable("MIXDELAY_REFERENCE_BPM","120").getDoubleValue();require(referenceBpm>=20&&referenceBpm<=300,"Reference BPM");const bool syncStudy=juce::SystemStats::getEnvironmentVariable("MIXDELAY_REFERENCE_SYNC","0")=="1";
 const juce::File dir(juce::String::fromUTF8(argv[2]));require(dir.createDirectory().wasOk(),"Output directory");
 const bool diagnostic=std::string(argv[3])=="diagnostic";const bool reference=std::string(argv[3])!="engine";
 std::unique_ptr<juce::AudioProcessorEditor> editor;Head head;juce::VST3PluginFormat format;std::unique_ptr<juce::AudioPluginInstance> plugin;
 if(reference){juce::OwnedArray<juce::PluginDescription> types;format.findAllTypesForFile(types,argv[1]);require(types.size()==1,"EchoBoy Jr discovery");
  juce::String error;plugin=format.createInstanceFromDescription(*types[0],rate,block,error);require(bool(plugin),error.toStdString());
  require(plugin->getName().containsIgnoreCase("EchoBoy"),"Expected EchoBoy Jr");
  for(auto* v:plugin->getParameters()){std::cout<<v->getName(256).toStdString()<<" mapping: ";for(float t:{0.f,.25f,.5f,.75f,1.f})std::cout<<t<<"="<<v->getText(t,128)<<" ";std::cout<<std::endl;}
  editor.reset(plugin->createEditorAndMakeActive());juce::MessageManager::getInstance()->runDispatchLoopUntil(200);
  plugin->enableAllBuses();plugin->setPlayConfigDetails(2,2,rate,block);plugin->setPlayHead(&head);plugin->setNonRealtime(false);plugin->prepareToPlay(rate,block);
  std::cout<<"Buses "<<plugin->getBusCount(true)<<" / "<<plugin->getBusCount(false)<<" channels "<<plugin->getTotalNumInputChannels()<<" / "<<plugin->getTotalNumOutputChannels()<<" suspended "<<plugin->isSuspended()<<std::endl;
  if(diagnostic){
    Stereo probe{{std::vector<float>(rate*3),std::vector<float>(rate*3)}};probe[0][0]=probe[1][0]=.2f;
    auto report=[&](const char* name){auto out=render(*plugin,probe,head);write(dir,name,out);double total=0;float peak=0;int where=0;for(int i=1000;i<int(out[0].size());++i){total+=out[0][i]*out[0][i];if(std::abs(out[0][i])>peak){peak=std::abs(out[0][i]);where=i;}}std::cout<<"PROBE "<<name<<" peak "<<peak<<" at "<<where<<" energy "<<total<<std::endl;};
    report("default");set(*plugin,"Mix",100);report("mix100");set(*plugin,"Style",1,true);report("style");set(*plugin,"Mode",0,true);report("normal");set(*plugin,"Glide",0,true);report("glide");set(*plugin,"EchoMode",0,true);set(*plugin,"EchoTime",100);report("time");set(*plugin,"LowCut",0);report("lowcut");set(*plugin,"HighCut",1);report("highcut1");set(*plugin,"HighCut",0);report("highcut0");editor.reset();plugin->releaseResources();return 0;
  }
  set(*plugin,"Bypass",0,true);set(*plugin,"InputGain",0);set(*plugin,"OutputGain",0);set(*plugin,"Mix",100);set(*plugin,"Mode",0,true);
  set(*plugin,"Style",studioTape?0:1,true);set(*plugin,"Glide",0,true);set(*plugin,"EchoMode",0,true);set(*plugin,"Saturation",0);set(*plugin,"LowCut",0);set(*plugin,"HighCut",0);
  if(syncStudy){set(*plugin,"EchoMode",1,true);set(*plugin,"EchoNote",4,true);}
  juce::MessageManager::getInstance()->runDispatchLoopUntil(200);
 }
 const auto capture=[&](const std::string& name,const Stereo& source,float time,float feedback){
  Stereo out;
  if(reference){if(!syncStudy)set(*plugin,"EchoTime",time);set(*plugin,"Feedback",feedback*.01f);out=render(*plugin,source,head);}
  else {mixdelay::Engine e;e.prepare(rate);mixdelay::Settings s;s.sync=syncStudy;s.bpm=referenceBpm;s.noteL=s.noteR=4;s.timeL=time;s.feedback=feedback;s.mix=100;s.character=studioTape?1:2;out=source;
   for(size_t i=0;i<out[0].size();i+=block)e.process(out[0].data()+i,out[1].data()+i,int(std::min(size_t(block),out[0].size()-i)),s);
  }
  double measuredEnergy=0;for(float sample:out[0])measuredEnergy+=double(sample)*sample;
  require(measuredEnergy>1.e-12,"Silent capture rejected: "+name);
  if(reference&&name.rfind("impulse_",0)==0){
      double early=0,delayed=0;for(int i=0;i<rate/20;++i)early+=double(out[0][i])*out[0][i];
      for(int i=int(rate*.08);i<int(rate*.14);++i)delayed+=double(out[0][i])*out[0][i];
      require(delayed>1.e-10&&early<delayed*.01,"Missing delayed wet impulse: "+name);
  }
  write(dir,name,out);std::cout<<"CAPTURE "<<name<<std::endl;
 };
 if(fileStudy){
  juce::AudioFormatManager formats;formats.registerBasicFormats();std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(juce::File(juce::String::fromUTF8(argv[6]))));require(bool(reader),"Source WAV reader");
  const int inputCount=int(reader->lengthInSamples);require(inputCount>0&&inputCount<reader->sampleRate*60,"Source length");juce::AudioBuffer<float> source(2,inputCount+32);source.clear();reader->read(&source,0,inputCount,0,true,true);
  const int outputCount=int(std::ceil(inputCount*rate/reader->sampleRate));Stereo full{{std::vector<float>(std::max(rate*8,outputCount+rate*5)),std::vector<float>(std::max(rate*8,outputCount+rate*5))}};
  for(int c=0;c<2;++c){if(reader->sampleRate==rate)std::copy_n(source.getReadPointer(c),inputCount,full[c].data());else{juce::LagrangeInterpolator converter;converter.process(reader->sampleRate/rate,source.getReadPointer(c),full[c].data(),outputCount);}}
  if(reader->numChannels==1)full[1]=full[0];write(dir,"snare_full_dry",full);Stereo shortInput=full;
  for(auto& channel:shortInput)for(size_t i=0;i<channel.size();++i){if(i>=2880)channel[i]=0;else if(i>2688)channel[i]*=float(2880-i)/192;}
  write(dir,"snare_short_dry",shortInput);
  const float ms=syncStudy?float(60000/referenceBpm*.25):125;
  for(int fb:{0,20,40,60,85}){capture("snare_full_fb"+std::to_string(fb),full,ms,float(fb));capture("snare_short_fb"+std::to_string(fb),shortInput,ms,float(fb));}
  dir.getChildFile("capture-settings.json").replaceWithText("{\"rate\":48000,\"bpm\":"+juce::String(referenceBpm)+",\"sync\":"+juce::String(syncStudy?"true":"false")+",\"note\":\"1/16\",\"time_ms\":"+juce::String(ms)+",\"saturation\":0,\"cuts\":\"open\"}");
  std::cout<<"DONE source WAV: "<<(reference?"installed EchoBoy Jr ":"MixDelay ")<<(studioTape?"Studio Tape":"EchoPlex")<<" BPM "<<referenceBpm<<", sync "<<syncStudy<<", time "<<ms<<"ms, cuts open, Saturation0, source rate "<<reader->sampleRate<<"\n";editor.reset();if(plugin)plugin->releaseResources();return 0;
 }
 if(loudStudy){
  std::mt19937 rng(733);std::uniform_real_distribution<float> noise(-1,1);Stereo base{{std::vector<float>(rate*6),std::vector<float>(rate*6)}};float peak=0;
  for(int i=0;i<2400;++i){const double t=double(i)/rate;double v=0;for(int h=1;h<=24;++h)v+=std::sin(2*juce::MathConstants<double>::pi*330*h*t)/std::pow(h,1.05);
   base[0][i]=base[1][i]=float(v*(1-std::exp(-t*15000))*std::exp(-t*110)+.4*noise(rng)*std::exp(-t*1500));peak=std::max(peak,std::abs(base[0][i]));}
  for(int amplitude:{10,30,60,100,140})for(int fb:{0,40,60}){auto in=base;for(auto& channel:in)for(auto& v:channel)v*=amplitude*.01f/peak;const auto name="bright_a"+std::to_string(amplitude)+"_fb"+std::to_string(fb);write(dir,name+"_dry",in);capture(name,in,125,float(fb));}
  for(int amplitude:{20,60,100}){Stereo in{{std::vector<float>(rate*4),std::vector<float>(rate*4)}};in[0][0]=in[1][0]=-amplitude*.01f;capture("negative_a"+std::to_string(amplitude),in,125,0);}
  for(int amplitude:{30,80,140})for(int fb:{0,60}){
   Stereo in{{std::vector<float>(rate*5),std::vector<float>(rate*5)}};
   for(int i=0;i<960;++i){const double t=double(i)/rate,env=std::pow(std::sin(juce::MathConstants<double>::pi*i/960),2);in[0][i]=in[1][i]=float(amplitude*.005*env*(std::sin(2*juce::MathConstants<double>::pi*1000*t)+std::sin(2*juce::MathConstants<double>::pi*6000*t)));}
   const auto name="two_tone_a"+std::to_string(amplitude)+"_fb"+std::to_string(fb);write(dir,name+"_dry",in);capture(name,in,125,float(fb));
  }
  std::cout<<"DONE loud: "<<(reference?"installed EchoBoy Jr ":"MixDelay ")<<(studioTape?"Studio Tape":"EchoPlex")<<"\n";editor.reset();if(plugin)plugin->releaseResources();return 0;
 }
 if(repeatStudy){
  // 1/16 at 120 BPM; open cuts. Resolve every echo separately before fitting.
  for(int amplitude:{2,20,80})for(int fb:{0,20,40,60,85}){
   Stereo in{{std::vector<float>(rate*6),std::vector<float>(rate*6)}};in[0][0]=in[1][0]=amplitude*.01f;
   capture("repeat_impulse_a"+std::to_string(amplitude)+"_fb"+std::to_string(fb),in,125,float(fb));
  }
  for(int f:{1000,3000,6000,10000}){
   Stereo in{{std::vector<float>(rate*5),std::vector<float>(rate*5)}};
   for(int i=0;i<480;++i)in[0][i]=in[1][i]=float(.2*std::sin(2*juce::MathConstants<double>::pi*f*i/rate)*std::pow(std::sin(juce::MathConstants<double>::pi*i/480),2));
   write(dir,"burst_f"+std::to_string(f)+"_dry",in);capture("burst_f"+std::to_string(f),in,125,60);
  }
  for(int fb:{0,60,85}){
   std::mt19937 rng(733);std::uniform_real_distribution<float> noise(-1,1);Stereo in{{std::vector<float>(rate*6),std::vector<float>(rate*6)}};
   for(int i=0;i<2400;++i){const double t=double(i)/rate;double v=0;for(int h=1;h<=16;++h)v+=std::sin(2*juce::MathConstants<double>::pi*330*h*t)/std::pow(h,1.25);
    in[0][i]=in[1][i]=float(.3*(v*(1-std::exp(-t*15000))*std::exp(-t*100)+.25*noise(rng)*std::exp(-t*1500)));}
   write(dir,"attack_dry",in);capture("attack_fb"+std::to_string(fb),in,125,float(fb));
  }
  Stereo tone{{std::vector<float>(rate*16),std::vector<float>(rate*16)}};for(int i=0;i<rate*14;++i)tone[0][i]=tone[1][i]=float(.02*std::sin(2*juce::MathConstants<double>::pi*1000*i/rate));capture("repeat_wow",tone,125,0);
  std::cout<<"DONE repeats: "<<(reference?"installed EchoBoy Jr ":"MixDelay ")<<(studioTape?"Studio Tape":"EchoPlex")<<", 1/16 at 120 BPM, cuts open, Saturation=0\n";
  editor.reset();if(plugin)plugin->releaseResources();return 0;
 }
 for(int amplitude:{2,20,80})for(int fb:{0,50,80}){
  Stereo in{{std::vector<float>(rate*8),std::vector<float>(rate*8)}};in[0][0]=in[1][0]=amplitude*.01f;
  capture("impulse_a"+std::to_string(amplitude)+"_fb"+std::to_string(fb),in,100,float(fb));
 }
 for(int level:{1,20,200,600}){
  std::mt19937 rng(739);std::uniform_real_distribution<float> random(-1,1);
  Stereo in{{std::vector<float>(rate*8),std::vector<float>(rate*8)}};
  for(int i=0;i<rate*6;++i)in[0][i]=in[1][i]=random(rng)*level*.001f;
  write(dir,"noise_input_a"+std::to_string(level),in);capture("noise_a"+std::to_string(level),in,100,0);
 }
 for(int frequency:{100,250,1000,3000,6000})for(int level:{20,200,800}){
  Stereo in{{std::vector<float>(rate*8),std::vector<float>(rate*8)}};
  for(int i=0;i<rate*6;++i)in[0][i]=in[1][i]=float(level*.001*std::sin(2*juce::MathConstants<double>::pi*frequency*i/rate));
  capture("sine_f"+std::to_string(frequency)+"_a"+std::to_string(level),in,100,0);
 }
 for(int time:{100,375,1000}){
  Stereo in{{std::vector<float>(rate*16),std::vector<float>(rate*16)}};
  for(int i=0;i<rate*14;++i)in[0][i]=in[1][i]=float(.02*std::sin(2*juce::MathConstants<double>::pi*1000*i/rate));
  capture("wow_t"+std::to_string(time),in,float(time),0);
 }
 Stereo phrase{{std::vector<float>(rate*10),std::vector<float>(rate*10)}};
 const double notes[]{220,329.6276,261.6256,391.9954,293.6648,440,329.6276,261.6256};
 for(int note=0;note<8;++note)for(int i=0;i<rate/2;++i){double t=double(i)/rate,env=(1-std::exp(-t*650))*std::exp(-t*8),v=0;
  for(int h=1;h<=12;++h)v+=std::sin(2*juce::MathConstants<double>::pi*notes[note]*h*t)*env/(h*h);
  phrase[0][note*rate/2+i]=phrase[1][note*rate/2+i]=float(v*.35);
 }
 write(dir,"phrase_dry",phrase);capture("phrase_wet",phrase,375,45);
 if(studioTape){
  // Step levels reveal gain memory; isolated attacks expose clipping and HF compression.
  for(int frequency:{250,1000,6000}){
   Stereo in{{std::vector<float>(rate*5),std::vector<float>(rate*5)}};
   for(int i=0;i<rate*4;++i){const double t=double(i)/rate;const float amplitude=t<1?.02f:t<2?.8f:t<3?.02f:.2f;in[0][i]=in[1][i]=amplitude*float(std::sin(2*juce::MathConstants<double>::pi*frequency*t));}
   const auto name="step_f"+std::to_string(frequency);write(dir,name+"_dry",in);capture(name,in,100,0);
  }
  for(int level:{20,200,800}){
   Stereo in{{std::vector<float>(rate*6),std::vector<float>(rate*6)}};
   for(int hit=0;hit<8;++hit)for(int i=0;i<rate/4;++i){const double t=double(i)/rate,env=(1-std::exp(-t*12000))*std::exp(-t*65);const float v=float(level*.001*env*(.65*std::sin(2*juce::MathConstants<double>::pi*1000*t)+.35*std::sin(2*juce::MathConstants<double>::pi*6000*t)));in[0][hit*rate/2+i]=in[1][hit*rate/2+i]=v;}
   const auto name="attack_a"+std::to_string(level);write(dir,name+"_dry",in);capture(name,in,100,0);
  }
 }
 std::cout<<"DONE: "<<(reference?"installed EchoBoy Jr ":"MixDelay ")<<(studioTape?"Studio Tape":"EchoPlex")<<" 48kHz, float32 stereo, normal, 100% wet, LowCut=0 HighCut=0 Saturation=0\n";
 editor.reset();if(plugin)plugin->releaseResources();return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}}
