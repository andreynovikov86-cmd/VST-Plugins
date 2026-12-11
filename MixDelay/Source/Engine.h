#pragma once
#include <array>
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstring>

namespace mixdelay {
struct Settings {
    int character=0, mode=0, noteL=2, noteR=2, rhythmL=0, rhythmR=0, reverbType=0;
    bool sync=true, link=true, bypass=false;
    float timeL=375, timeR=500, feedback=35, hpf=20, lpf=20000;
    float duck=0, attack=5, release=250, reverb=0, decay=2, mix=100, output=0;
    double bpm=120;
};
constexpr std::array<double,7> beats{{4,2,1,.5,.25,.125,.0625}};
double timeMs(int note,int rhythm,double bpm) noexcept;
struct Ring {
    std::vector<float> data; int pos=0;
    void prepare(int n){data.assign(static_cast<size_t>(n),0);pos=0;}
    void reset(){std::fill(data.begin(),data.end(),0);pos=0;}
    float read(double samples) const noexcept;
    float readCubic(double samples) const noexcept;
    void push(float x) noexcept {data[static_cast<size_t>(pos)]=x;pos=(pos+1)%static_cast<int>(data.size());}
};
class Engine {
public:
    void prepare(double sampleRate);
    void reset() noexcept;
    void process(float* left,float* right,int samples,const Settings&) noexcept;
    float reduction() const noexcept {return gr;}
    std::array<double,2> times(const Settings&) const noexcept;
private:
    struct Tap {
        double current=1,previous=1;float fade=1;
        void target(double t) noexcept {if(std::abs(t-current)>.01 && fade>=1){previous=current;current=t;fade=0;}}
        float read(const Ring& ring,double mod,float step,float quality=0) noexcept {
            const auto at=[&](double t){if(quality>=.9999f)return ring.readCubic(t);const float linear=ring.read(t);return quality>0?linear+(ring.readCubic(t)-linear)*quality:linear;};
            float y=at(current+mod);
            if(fade<1){y=at(previous+mod)*(1-fade)+y*fade;fade=std::min(1.f,fade+step);}return y;
        }
    };
    std::array<Ring,2> delays,wide,plexInputDelay;
    std::array<Tap,2> taps;
    std::array<Ring,8> hall,plate;
    std::array<float,8> hallDamp{},plateDamp{};
    std::array<float,8> hallGain{},plateGain{};
    std::array<Ring,2> hallInput;
    std::array<std::array<Ring,4>,2> plateDiffusion;
    std::array<float,2> plateFeedback{},plateLow{},plateHigh{},plateTankGain{};
    float hallDamping=0,plateDamping=0,plateHighpass=0,reverbBlend=0;
    std::array<float,2> hpState{},lpState{},colourState{};
    struct ColourState {float high=0,low1=0,low2=0,dc=0;};
    std::array<std::array<ColourState,2>,2> colours{};
    struct ColourFilter {
        double b0=1,b1=0,b2=0,a1=0,a2=0,z1=0,z2=0;
        void configure(int kind,double hz,double q,double db,double sampleRate) noexcept;
        float tick(float x) noexcept {const double y=b0*x+z1;z1=b1*x-a1*y+z2;z2=b2*x-a2*y;return float(y);}
        void reset() noexcept {z1=z2=0;}
    };
    struct PhaseFilter {
        float a1=0,a2=0,z1=0,z2=0;
        void configure(double hz,double q,double sr) noexcept {const double w=2*3.14159265358979323846*std::min(hz,sr*.45)/sr,alpha=std::sin(w)/(2*q);a1=float(-2*std::cos(w)/(1+alpha));a2=float((1-alpha)/(1+alpha));reset();}
        float tick(float x) noexcept {const float y=a2*x+z1;z1=a1*(x-y)+z2;z2=x-a2*y;return y;}
        void reset() noexcept {z1=z2=0;}
    };
    struct StereoPhaseFilter {
        std::array<float,2> a1{},a2{},z1{},z2{};
        void configure(size_t c,double hz,double q,double sr) noexcept {PhaseFilter f;f.configure(hz,q,sr);a1[c]=f.a1;a2[c]=f.a2;reset(c);}
        float tick(size_t c,float x) noexcept {const float y=a2[c]*x+z1[c];z1[c]=a1[c]*(x-y)+z2[c];z2[c]=x-a2[c]*y;return y;}
        std::array<float,2> tickStereo(const std::array<float,2>& x) noexcept {
#if defined(__clang__) || defined(__GNUC__)
            typedef float Pair __attribute__((vector_size(8)));
            const auto load=[](const std::array<float,2>& v){Pair p;std::memcpy(&p,v.data(),sizeof(p));return p;};
            const auto store=[](std::array<float,2>& v,Pair p){std::memcpy(v.data(),&p,sizeof(p));};
            const Pair input=load(x),c1=load(a1),c2=load(a2),y=c2*input+load(z1);store(z1,c1*(input-y)+load(z2));store(z2,input-c2*y);std::array<float,2> out;store(out,y);return out;
#else
            return {{tick(0,x[0]),tick(1,x[1])}};
#endif
        }
        void reset(size_t c) noexcept {z1[c]=z2[c]=0;}
        void reset() noexcept {z1={};z2={};}
    };
    std::array<std::array<ColourFilter,8>,2> plexFilters{};
    std::array<std::array<ColourFilter,2>,2> tapeFilters{};
    std::array<ColourFilter,2> tapeLoopLoss{};
    std::array<StereoPhaseFilter,14> plexOutputPhase{},plexLoopPhase{};
    std::array<std::array<ColourFilter,4>,2> plexLoopLowpass{};
    std::array<Ring,2> plexOutputDelay,plexLoopDelay,tapeLoopDelay;
    std::array<std::array<float,2>,14> leftPhaseCoeffs{},rightPhaseCoeffs{};
    std::array<bool,2> tapeActive{},plexActive{};
    bool hallActive=false,plateActive=false;
    float cachedDecay=-1,tapeAsymPole=0,tapeDcPole=0,dcPole=0,smooth=0,peakRelease=0;
    double rate=48000,plexPhase=0;
    float characterMorph=0,stereoPhaseBlend=0;
    float feedback=0,mix=0,gain=1,revMix=0,bypass=0,detector=0,gr=0;
    bool first=true;
    int loopPairMode=-1;
    std::array<float,2> reverberate(float,float,int) noexcept;
    void resetHall() noexcept;
    void resetPlate() noexcept;
    void setStereoPhase(float) noexcept;
};
}
