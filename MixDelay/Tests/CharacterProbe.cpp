#include "../Source/Engine.h"
#include <iostream>
#include <vector>
#include <cmath>
#include <stdexcept>
void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
int main(){try{
    // Measured installed EchoBoy Jr 5.5.5, EchoPlex, Normal, Mix 100%,
    // Saturation/LowCut/HighCut at zero; 48 kHz. Independent reference anchors.
    constexpr double frequencies[]{100,250,1000,3000,6000};
    constexpr double amplitudes[]{.02,.2,.8};
    constexpr double reference[3][5]{{-.558,1.001,1.761,2.536,-3.067},{-.842,.662,1.241,1.047,-4.657},{-2.570,-1.440,-2.497,-7.646,-12.992}};
    constexpr double tolerance[]{.7,1.0,1.5};
    for(int a=0;a<3;++a)for(int f=0;f<5;++f){
        mixdelay::Engine e;e.prepare(48000);mixdelay::Settings s;s.sync=false;s.timeL=100;s.feedback=0;s.mix=100;s.character=2;
        std::vector<float> l(48000*6),r(l.size());for(size_t i=0;i<l.size();++i)l[i]=r[i]=float(amplitudes[a]*std::sin(6.283185307179586*frequencies[f]*i/48000));
        e.process(l.data(),r.data(),int(l.size()),s);double energy=0;
        for(int i=48000*2;i<48000*5;++i)energy+=double(l[i])*l[i];
        const double gain=20*std::log10(std::sqrt(energy/(48000*3))/(amplitudes[a]/std::sqrt(2.)));
        std::cout<<"Plex amp="<<amplitudes[a]<<" f="<<frequencies[f]<<" gain="<<gain<<" reference="<<reference[a][f]<<"\n";
        require(std::isfinite(gain)&&std::abs(gain-reference[a][f])<tolerance[a],"Plex departs from measured gain/compression");
    }
    // Modulation and recirculation must give the same samples across host blocks.
    std::vector<float> source(96000);for(size_t i=0;i<source.size();++i)source[i]=i<48000?float(.15*std::sin(.123*i)+.04*std::sin(.341*i)):0;
    std::vector<float> previous;
    for(int block:{32,127,512}){
        mixdelay::Engine e;e.prepare(48000);mixdelay::Settings s;s.sync=false;s.timeL=17;s.mix=100;s.character=2;s.feedback=95;
        auto l=source,r=source;for(int i=0;i<int(l.size());i+=block)e.process(l.data()+i,r.data()+i,std::min(block,int(l.size())-i),s);
        for(size_t i=0;i<l.size();++i){require(std::isfinite(l[i])&&std::abs(l[i])<2,"Plex feedback bounded");if(!previous.empty())require(std::abs(l[i]-previous[i])<1.e-6f,"Plex depends on host block size");}
        previous=l;
    }
    std::cout<<"PASS: measured Plex frequency/level anchors and block invariance at Feedback 95%\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<"\n";return 1;}}
