#include "../Source/Engine.h"
#include <iostream>
#include <vector>
#include <stdexcept>
void require(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(){try{
    // Installed EchoBoy Jr 5.5.5, Studio Tape, Normal, 100% wet,
    // Saturation/LowCut/HighCut=0. Independent measured level anchors.
    constexpr double frequencies[]{100,250,1000,3000,6000},levels[]{.02,.2,.8};
    constexpr double reference[3][5]{{-2.800,-2.800,-2.800,-2.800,-2.801},{-2.803,-2.803,-2.803,-2.804,-2.807},{-2.822,-2.822,-2.823,-2.840,-3.781}};
    for(double rate:{44100.,48000.,96000.,192000.})for(int a=0;a<3;++a)for(int f=0;f<5;++f){
        mixdelay::Engine engine;engine.prepare(rate);mixdelay::Settings s;s.sync=false;s.timeL=20;s.character=1;s.feedback=0;s.mix=100;
        std::vector<float> l(size_t(rate*.5)),r(l.size());for(size_t i=0;i<l.size();++i)l[i]=r[i]=float(levels[a]*std::sin(6.283185307179586*frequencies[f]*i/rate));
        engine.process(l.data(),r.data(),int(l.size()),s);double power=0;for(size_t i=size_t(rate*.2);i<l.size();++i)power+=double(l[i])*l[i];
        const double gain=20*std::log10(std::sqrt(2*power/(l.size()-size_t(rate*.2)))/levels[a]);
        require(std::isfinite(gain)&&std::abs(gain-reference[a][f])<(rate==48000?.18:.65),"Tape frequency/level response departs from measured Studio Tape");
    }
    for(double rate:{44100.,48000.,96000.,192000.})for(int mode:{0,1,2}){
        mixdelay::Engine engine;engine.prepare(rate);mixdelay::Settings s;s.sync=false;s.timeL=13;s.character=1;s.feedback=95;s.mode=mode;s.mix=100;
        std::vector<float> l(size_t(rate*2)),r(l.size());for(size_t i=0;i<size_t(rate);++i)l[i]=r[i]=float(.6*std::sin(.153*i)+.2*std::sin(.751*i));
        for(size_t i=0;i<l.size();i+=127)engine.process(l.data()+i,r.data()+i,int(std::min(size_t(127),l.size()-i)),s);
        for(const auto& channel:{l,r})for(float v:channel)require(std::isfinite(v)&&std::abs(v)<4,"Tape high-feedback stability");
    }
    // Enabling an algorithm that was sleeping must not replay a frozen old tail.
    for(int type:{0,1}){mixdelay::Engine engine;engine.prepare(48000);mixdelay::Settings s;s.sync=false;s.timeL=10;s.feedback=0;s.reverb=100;s.reverbType=type;s.decay=8;s.mix=100;
        std::vector<float> l(48000),r(l.size());l[0]=r[0]=.5f;engine.process(l.data(),r.data(),int(l.size()),s);
        s.reverb=0;l.assign(96000,0);r=l;engine.process(l.data(),r.data(),int(l.size()),s);
        s.reverb=100;l.assign(48000,0);r=l;engine.process(l.data(),r.data(),int(l.size()),s);double power=0;for(float v:l)power+=double(v)*v;require(power<1.e-14,"re-enabling reverb must not replay a frozen tail");
    }
    {mixdelay::Engine engine;engine.prepare(48000);mixdelay::Settings s;s.sync=false;s.timeL=17;s.feedback=80;s.mix=100;std::vector<float> l(127),r(127);
        for(int block=0;block<1000;++block){s.character=(block/60)%3;s.reverbType=(block/90)%2;s.reverb=(block/110)%2?35:0;for(int i=0;i<127;++i)l[size_t(i)]=r[size_t(i)]=float(.2*std::sin((block*127+i)*.153));engine.process(l.data(),r.data(),127,s);for(float v:l)require(std::isfinite(v)&&std::abs(v)<4,"character/reverb switching remains finite and bounded");}
    }
    std::cout<<"PASS: Studio Tape measured level/frequency anchors at 44.1/48/96/192kHz, Feedback 95% stability, effect transitions and sleeping reverb tail reset\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
