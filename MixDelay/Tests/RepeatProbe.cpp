#include "../Source/Engine.h"
#include <iostream>
#include <vector>
#include <random>
#include <stdexcept>
#include <complex>
void require(bool b,const char* s){if(!b)throw std::runtime_error(s);}
constexpr double pi=3.14159265358979323846;
double magnitude(const std::vector<float>& x,int echo,double hz){std::complex<double> sum{};const int start=echo*6000-720;for(int i=0;i<4320;++i){const double phase=-2*pi*hz*i/48000;sum+=double(x[size_t(start+i)])*std::complex<double>(std::cos(phase),std::sin(phase));}return std::max(std::abs(sum),1.e-30);}
int main(){try{
    mixdelay::Settings s;s.sync=false;s.timeL=125;s.feedback=60;s.mix=100;s.character=2;
    mixdelay::Engine e;e.prepare(48000);std::vector<float> l(96000),r(l.size());l[0]=r[0]=.2f;e.process(l.data(),r.data(),int(l.size()),s);
    // Independently measured EchoBoy Jr / EchoPlex / 1/16 at 120 BPM,
    // all cuts open, Saturation 0; odd echoes avoid the reference's two-tap alternation.
    constexpr double hf6[]{-3.95,-7.57,-10.62,-13.52},hf10[]{-20.21,-32.32,-44.19,-55.33};
    for(int i=0;i<4;++i){const int echo=1+2*i;const double mid=magnitude(l,echo,1000),g6=20*std::log10(magnitude(l,echo,6000)/mid),g10=20*std::log10(magnitude(l,echo,10000)/mid);std::cout<<"Plex echo "<<echo<<" HF6 "<<g6<<" HF10 "<<g10<<'\n';require(std::abs(g6-hf6[i])<3,"Plex feedback darkens too quickly or too slowly at 6kHz");require(std::abs(g10-hf10[i])<4,"Plex feedback departs from measured 10kHz decay");}
    e.prepare(48000);l.assign(96000,0);r=l;std::mt19937 rng(733);std::uniform_real_distribution<float> noise(-1,1);
    for(int i=0;i<2400;++i){const double t=i/48000.;double value=0;for(int h=1;h<=16;++h)value+=std::sin(2*pi*330*h*t)/std::pow(h,1.25);l[size_t(i)]=r[size_t(i)]=float(.3*(value*(1-std::exp(-t*15000))*std::exp(-t*100)+.25*noise(rng)*std::exp(-t*1500)));}
    e.process(l.data(),r.data(),int(l.size()),s);double peak=0,energy=0;for(int i=5280;i<9600;++i){peak=std::max(peak,double(std::abs(l[size_t(i)])));energy+=double(l[size_t(i)])*l[size_t(i)];}const double crest=20*std::log10(peak/std::sqrt(energy/4320));std::cout<<"Plex first attack crest "<<crest<<" dB, reference 16.84\n";require(std::abs(crest-16.84)<1.2,"Plex first repeat loses the measured attack");
    s.character=1;e.prepare(48000);l.assign(96000,0);r=l;
    for(int i=0;i<960;++i){const double t=i/48000.,envelope=std::pow(std::sin(pi*i/960),2);l[size_t(i)]=r[size_t(i)]=float(.7*envelope*(std::sin(2*pi*1000*t)+std::sin(2*pi*6000*t)));}
    e.process(l.data(),r.data(),int(l.size()),s);
    // First-repeat anchor still comes from EchoBoy Jr. Subsequent darkening is
    // the requested r8 voicing, not a claim of a matched reference decay curve.
    double previous=100,firstBalance=0;
    for(int echo=1;echo<=6;++echo){const double balance=20*std::log10(magnitude(l,echo,6000)/magnitude(l,echo,1000));std::cout<<"Tape echo "<<echo<<" HF balance "<<balance<<" dB\n";if(echo==1){firstBalance=balance;require(std::abs(balance-.663)<.25,"Tape first echo colour changed");}else require(balance<previous-.5,"Tape tail must progressively lose brightness");previous=balance;}
    require(previous<firstBalance-4,"Tape tail darkening must remain audible across six echoes");
    std::cout<<"PASS: Plex attack/spectral evolution and Tape first-echo reference anchor plus requested progressive darkening\n";return 0;
}catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}}
