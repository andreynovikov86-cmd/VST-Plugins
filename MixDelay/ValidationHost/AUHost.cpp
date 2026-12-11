// Tests the built AU through Apple's render/state APIs using process-local registration.
#include <AudioToolbox/AudioToolbox.h>
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <map>
#include <string>
#include <vector>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <algorithm>
void require(bool v,const char* m){if(!v)throw std::runtime_error(m);}
void check(OSStatus v,const char* m){if(v)throw std::runtime_error(std::string(m)+": "+std::to_string(v));}
std::string text(CFStringRef s){if(!s)return {};std::vector<char> b(static_cast<size_t>(CFStringGetMaximumSizeForEncoding(CFStringGetLength(s),kCFStringEncodingUTF8)+1));CFStringGetCString(s,b.data(),static_cast<CFIndex>(b.size()),kCFStringEncodingUTF8);return b.data();}
struct Signal {unsigned long long sample=0;float gain[2]{1,1};};
OSStatus input(void* ref,AudioUnitRenderActionFlags*,const AudioTimeStamp*,UInt32,UInt32 n,AudioBufferList* list){auto& s=*static_cast<Signal*>(ref);for(UInt32 c=0;c<list->mNumberBuffers;++c){auto* p=static_cast<float*>(list->mBuffers[c].mData);if(!p)return kAudioUnitErr_InvalidPropertyValue;for(UInt32 i=0;i<n;++i)p[i]=s.sample+i==0?s.gain[std::min(c,1u)]:0.f;}return noErr;}
struct Host {
    AudioUnit unit=nullptr;Signal signal;UInt32 block;double rate;
    std::map<std::string,AudioUnitParameterID> ids;std::map<std::string,bool> continuous;
    Host(AudioComponent component,double sr,UInt32 b):block(b),rate(sr){
        check(AudioComponentInstanceNew(component,&unit),"Instantiate AU");AudioStreamBasicDescription f{};f.mSampleRate=sr;f.mFormatID=kAudioFormatLinearPCM;f.mFormatFlags=kAudioFormatFlagsNativeFloatPacked|kAudioFormatFlagIsNonInterleaved;f.mBytesPerPacket=4;f.mFramesPerPacket=1;f.mBytesPerFrame=4;f.mChannelsPerFrame=2;f.mBitsPerChannel=32;
        for(auto scope:{kAudioUnitScope_Input,kAudioUnitScope_Output})check(AudioUnitSetProperty(unit,kAudioUnitProperty_StreamFormat,scope,0,&f,sizeof(f)),"Stereo format");
        check(AudioUnitSetProperty(unit,kAudioUnitProperty_MaximumFramesPerSlice,kAudioUnitScope_Global,0,&block,sizeof(block)),"Block size");
        AURenderCallbackStruct cb{input,&signal};check(AudioUnitSetProperty(unit,kAudioUnitProperty_SetRenderCallback,kAudioUnitScope_Input,0,&cb,sizeof(cb)),"Input callback");
        check(AudioUnitInitialize(unit),"Initialize AU");UInt32 size=0;Boolean writable=false;
        check(AudioUnitGetPropertyInfo(unit,kAudioUnitProperty_ParameterList,kAudioUnitScope_Global,0,&size,&writable),"Parameter list size");std::vector<AudioUnitParameterID> list(size/sizeof(AudioUnitParameterID));check(AudioUnitGetProperty(unit,kAudioUnitProperty_ParameterList,kAudioUnitScope_Global,0,list.data(),&size),"Parameter list");
        for(auto id:list){AudioUnitParameterInfo info{};size=sizeof(info);check(AudioUnitGetProperty(unit,kAudioUnitProperty_ParameterInfo,kAudioUnitScope_Global,id,&info,&size),"Parameter info");auto name=info.flags&kAudioUnitParameterFlag_HasCFNameString?text(info.cfNameString):std::string(info.name);ids[name]=id;continuous[name]=info.unit==kAudioUnitParameterUnit_Generic;if(info.flags&kAudioUnitParameterFlag_CFNameRelease)CFRelease(info.cfNameString);}
        require(ids.size()>=23,"AU exposes expected controls");
    }
    ~Host(){if(unit){AudioUnitUninitialize(unit);AudioComponentInstanceDispose(unit);}}
    void set(const std::string& name,float v){require(ids.count(name)>0,name.c_str());if(continuous.at(name)){auto t=CFStringCreateWithCString(nullptr,std::to_string(v).c_str(),kCFStringEncodingUTF8);AudioUnitParameterValueFromString p{ids.at(name),t,0};UInt32 size=sizeof(p);check(AudioUnitGetProperty(unit,kAudioUnitProperty_ParameterValueFromString,kAudioUnitScope_Global,0,&p,&size),"Parse parameter");CFRelease(t);v=p.outValue;}check(AudioUnitSetParameter(unit,ids.at(name),kAudioUnitScope_Global,0,v,0),"Set parameter");}
    float get(const std::string& name){float v=0;check(AudioUnitGetParameter(unit,ids.at(name),kAudioUnitScope_Global,0,&v),"Read parameter");return v;}
    std::vector<std::vector<float>> render(){
        signal.sample=0;check(AudioUnitReset(unit,kAudioUnitScope_Global,0),"Reset AU");const int total=static_cast<int>(rate*.5);std::vector<std::vector<float>> out(2,std::vector<float>(total));std::vector<float> l(block),r(block);
        for(int start=0;start<total;start+=static_cast<int>(block)){const UInt32 n=static_cast<UInt32>(std::min(static_cast<int>(block),total-start));struct {UInt32 count;AudioBuffer b[2];} storage{2,{{1,n*4,l.data()},{1,n*4,r.data()}}};AudioTimeStamp stamp{};stamp.mFlags=kAudioTimeStampSampleTimeValid;stamp.mSampleTime=static_cast<double>(signal.sample);AudioUnitRenderActionFlags flags=0;check(AudioUnitRender(unit,&flags,&stamp,0,n,reinterpret_cast<AudioBufferList*>(&storage)),"AU render");for(UInt32 i=0;i<n;++i){require(std::isfinite(l[i])&&std::isfinite(r[i]),"Finite AU samples");out[0][start+i]=l[i];out[1][start+i]=r[i];}signal.sample+=n;}return out;
    }
};
int main(int argc,char** argv){try{
    require(argc==2,"Usage: AUHost COMPONENT_BINARY");auto* binary=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);if(!binary)throw std::runtime_error(dlerror());
    auto factory=reinterpret_cast<AudioComponentFactoryFunction>(dlsym(binary,"MixDelayAUFactory"));require(factory!=nullptr,"AU factory");
    AudioComponentDescription d{'aufx','MxDl','AnNv',kAudioComponentFlag_SandboxSafe,0};auto component=AudioComponentRegister(&d,CFSTR("Andrey Novikov: MixDelay Validation"),0x00000100,factory);
    if(!component){std::puts("SKIP: process-local AU registration unavailable; audio/state tests were not run. No installation attempted.");return 77;}
    for(double rate:{44100.,48000.,96000.,192000.})for(UInt32 block:{32u,127u,512u,2048u}){
        Host h(component,rate,block);h.set("Sync",0);h.set("Time L",100);h.set("Time R",200);h.set("Mix",100);h.set("Feedback",0);h.set("Link L/R",0);
        auto out=h.render();int t=static_cast<int>(rate*.1);require(std::abs(out[0][t]-1)<.0001f,"AU left time");require(std::abs(out[1][t*2]-1)<.0001f,"AU right time");
        h.set("Ducking",17);float duck=h.get("Ducking");CFPropertyListRef state=nullptr;UInt32 size=sizeof(state);check(AudioUnitGetProperty(h.unit,kAudioUnitProperty_ClassInfo,kAudioUnitScope_Global,0,&state,&size),"Save AU state");require(state!=nullptr,"AU state exists");h.set("Ducking",0);check(AudioUnitSetProperty(h.unit,kAudioUnitProperty_ClassInfo,kAudioUnitScope_Global,0,&state,sizeof(state)),"Restore AU state");CFRelease(state);require(std::abs(h.get("Ducking")-duck)<.0001f,"AU restores ducking");h.set("Ducking",0);
        for(int mode:{0,1})for(int link:{0,1}){h.set("Stereo mode",float(mode));h.set("Link L/R",float(link));h.set("Time R",100);h.signal.gain[1]=-1;out=h.render();
            require(std::abs(out[0][t]-1)<.0001f,"AU Stereo/Wide side-only left preserved");
            if(mode==0)require(std::abs(out[1][t]+1)<.0001f,"AU equal Stereo times preserve polarity");
            else {double energy=0;for(float v:out[1])energy+=double(v)*v;require(energy>.1,"AU Wide side-only right preserved");}
            h.signal.gain[1]=0;out=h.render();for(float v:out[1])require(std::abs(v)<.0001f,"AU Stereo/Wide no crossfeed");
        }h.signal.gain[1]=1;
        h.set("Stereo mode",2);h.set("Feedback",50);out=h.render();require(std::abs(out[0][t]-1)<.0001f&&std::abs(out[1][t])<.0001f,"AU ping first left");require(std::abs(out[1][t*2]-1)<.0001f,"AU ping first pair right");require(std::abs(out[0][t*3]-.5f)<.0001f&&std::abs(out[1][t*4]-.5f)<.0001f,"AU next pair equals on both sides");
        h.set("Feedback",0);out=h.render();require(std::abs(out[0][t]-1)<.0001f&&std::abs(out[1][t*2]-1)<.0001f&&std::abs(out[0][t*3])<.0001f,"AU zero feedback keeps exactly one complete pair");
        std::printf("PASS AU %.0f Hz / %u frames: stereo time, state, ping-pong\n",rate,block);
    }
    std::puts("PASS: built Audio Unit registration, render, parameter conversion and state; no installation");return 0;
}catch(const std::exception& e){std::fprintf(stderr,"FAIL: %s\n",e.what());return 1;}}
