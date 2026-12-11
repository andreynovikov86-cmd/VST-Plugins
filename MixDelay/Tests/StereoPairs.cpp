#include "../Source/Engine.h"
#include <iostream>
#include <stdexcept>
#include <vector>
#include <array>
#include <cmath>
using Stereo=std::array<std::vector<float>,2>;
void require(bool b,const char* message){if(!b)throw std::runtime_error(message);}
Stereo impulse(double rate,int mode,int character,float feedback,int block,int input=0){
    mixdelay::Engine engine;engine.prepare(rate);mixdelay::Settings s;s.sync=false;s.timeL=100;s.timeR=173;s.mode=mode;s.link=false;s.character=character;s.feedback=feedback;s.mix=100;
    Stereo out{{std::vector<float>(size_t(rate*.85)),std::vector<float>(size_t(rate*.85))}};out[0][0]=.4f;out[1][0]=input==0?.4f:0;
    for(size_t i=0;i<out[0].size();i+=size_t(block))engine.process(out[0].data()+i,out[1].data()+i,int(std::min(size_t(block),out[0].size()-i)),s);
    for(const auto& channel:out)for(float v:channel)require(std::isfinite(v)&&std::abs(v)<2,"finite bounded stereo pair");
    return out;
}
int main(){try{
    for(double rate:{44100.,48000.,96000.,192000.})for(int character=0;character<3;++character)for(float fb:{0.f,50.f,95.f}){
        const int t=int(rate*.1);auto ping=impulse(rate,2,character,fb,127);double energy=0;
        // Independent contract: the entire right waveform is the previous left
        // waveform shifted one Time, including its colour and nonlinear tail.
        for(size_t i=0;i+size_t(t)<ping[0].size();++i){require(std::abs(ping[0][i]-ping[1][i+size_t(t)])<1.e-6,"Ping Pong L/R waveforms differ within a pair");energy+=double(ping[0][i])*ping[0][i];}
        require(energy>1.e-5,"audible pair at every feedback and character");
        if(character==0){
            float amplitude=.4f;for(int pair=0;pair<4;++pair){int l=(2*pair+1)*t,r=(2*pair+2)*t;require(std::abs(ping[0][l]-amplitude)<1.e-5&&std::abs(ping[1][r]-amplitude)<1.e-5,"Ping Pong pair envelope is 1,1,fb,fb,fb^2,fb^2");amplitude*=fb*.01f;}
        }
        auto wide=impulse(rate,1,character,fb,127);
        if(rate==48000||rate==96000||rate==192000){const int offset=int(rate*.013);for(size_t i=0;i+size_t(offset)<wide[0].size();++i)require(std::abs(wide[0][i]-wide[1][i+size_t(offset)])<1.e-6,"Wide pair differs after 13ms alignment");}
    }
    for(int character=0;character<3;++character){auto reference=impulse(48000,2,character,50,32,1);for(int block:{127,512,2048}){auto out=impulse(48000,2,character,50,block,1);for(int c=0;c<2;++c)for(size_t i=0;i<out[c].size();++i)require(std::abs(out[c][i]-reference[c][i])<1.e-6,"Ping Pong depends on host block size");}}
    // Link changes timing only. Test side-only material (L=-R), which a
    // mono fold-down would erase, and isolated inputs to detect crossfeed.
    for(double rate:{44100.,48000.,96000.,192000.})for(int mode:{0,1})for(bool link:{false,true})for(int character=0;character<3;++character){
        auto render=[&](float l,float r){mixdelay::Engine engine;engine.prepare(rate);mixdelay::Settings s;s.sync=false;s.timeL=s.timeR=100;s.mode=mode;s.link=link;s.character=character;s.feedback=50;s.mix=100;
            Stereo b{{std::vector<float>(size_t(rate*.6)),std::vector<float>(size_t(rate*.6))}};b[0][0]=l;b[1][0]=r;
            for(size_t i=0;i<b[0].size();i+=127)engine.process(b[0].data()+i,b[1].data()+i,int(std::min(size_t(127),b[0].size()-i)),s);return b;};
        auto left=render(.4f,0),right=render(0,-.4f),side=render(.4f,-.4f);double energy[2]{};
        for(size_t i=0;i<side[0].size();++i){require(std::abs(left[1][i])<1.e-8&&std::abs(right[0][i])<1.e-8,"Stereo/Wide must not mix channels, even with Link");
            require(std::abs(side[0][i]-left[0][i])<1.e-6&&std::abs(side[1][i]-right[1][i])<1.e-6,"Stereo/Wide preserve independent stereo components");
            for(int c=0;c<2;++c)energy[c]+=double(side[c][i])*side[c][i];}
        require(energy[0]>1.e-5&&energy[1]>1.e-5,"Anti-phase stereo must not disappear through a mono sum");
        if(mode==0&&character==0){const int t=int(rate*.1);require(std::abs(side[0][t]-.4f)<1.e-6&&std::abs(side[1][t]+.4f)<1.e-6,"Equal Stereo times preserve the original panorama and polarity");}
    }
    // Fractional Wide offset at 44.1kHz must not create a level imbalance.
    {mixdelay::Engine engine;engine.prepare(44100);mixdelay::Settings s;s.sync=false;s.timeL=100;s.mode=1;s.feedback=0;s.mix=100;
     Stereo b{{std::vector<float>(44100*2),std::vector<float>(44100*2)}};for(size_t i=0;i<b[0].size();++i)b[0][i]=b[1][i]=float(.2*std::sin(2*3.14159265358979323846*1000*i/44100));engine.process(b[0].data(),b[1].data(),int(b[0].size()),s);double e[2]{};for(int c=0;c<2;++c)for(size_t i=44100;i<b[c].size();++i)e[c]+=double(b[c][i])*b[c][i];require(std::abs(10*std::log10(e[0]/e[1]))<.01,"Wide fractional offset preserves tone level");}
    std::cout<<"PASS: complete equal Ping Pong pairs at Feedback 0/50/95, Digital/Tape/Plex, 44.1/48/96/192kHz; block invariance; mono input; Stereo/Wide isolation and anti-phase stereo with Link on/off; Wide aligned equality\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<"\n";return 1;}}
