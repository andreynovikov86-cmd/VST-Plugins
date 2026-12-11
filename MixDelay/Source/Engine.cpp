#include "Engine.h"
namespace mixdelay {
constexpr double pi=3.14159265358979323846;
double timeMs(int note,int rhythm,double bpm) noexcept {
    const double mult=rhythm==1?1.5:rhythm==2?2.0/3:1;
    return 60000/std::clamp(bpm,20.0,300.0)*beats[static_cast<size_t>(std::clamp(note,0,6))]*mult;
}
float Ring::read(double samples) const noexcept {
    samples=std::clamp(samples,1.0,static_cast<double>(data.size()-2));
    double p=pos-samples;if(p<0)p+=static_cast<double>(data.size());
    const int a=static_cast<int>(p),b=(a+1)%static_cast<int>(data.size());
    const float f=static_cast<float>(p-a);
    return data[static_cast<size_t>(a)]*(1-f)+data[static_cast<size_t>(b)]*f;
}
// Four-point Lagrange interpolation avoids the extra high-frequency loss of
// a moving linear tap. Also used for the uncoloured Ping Pong copy and Wide offset.
float Ring::readCubic(double samples) const noexcept {
    samples=std::clamp(samples,2.0,static_cast<double>(data.size()-3));
    double p=pos-samples;if(p<0)p+=double(data.size());const int a=int(p);const double f=p-a;
    const auto at=[&](int index){index=(index+int(data.size()))%int(data.size());return double(data[size_t(index)]);};
    return float(-f*(f-1)*(f-2)/6*at(a-1)+(f+1)*(f-1)*(f-2)/2*at(a)-(f+1)*f*(f-2)/2*at(a+1)+(f+1)*f*(f-1)/6*at(a+2));
}
// RBJ biquads: HP, high shelf, peaking EQ, LP. Fixed colour coefficients are
// designed once at the current rate; no coefficient work in the audio loop.
void Engine::ColourFilter::configure(int kind,double hz,double q,double db,double sr) noexcept {
    const double w=2*pi*std::min(hz,sr*.45)/sr,c=std::cos(w),sn=std::sin(w),alpha=sn/(2*q),A=std::pow(10.,db/40.);
    double a0=1;
    if(kind==0){b0=(1+c)/2;b1=-1-c;b2=b0;a0=1+alpha;a1=-2*c;a2=1-alpha;}
    else if(kind==1){const double t=std::sqrt(2*A)*sn;
        b0=A*((A+1)+(A-1)*c+t);b1=-2*A*((A-1)+(A+1)*c);b2=A*((A+1)+(A-1)*c-t);
        a0=(A+1)-(A-1)*c+t;a1=2*((A-1)-(A+1)*c);a2=(A+1)-(A-1)*c-t;
    }else if(kind==2){b0=1+alpha*A;b1=-2*c;b2=1-alpha*A;a0=1+alpha/A;a1=-2*c;a2=1-alpha/A;}
    else if(kind==4){b0=1-alpha;b1=-2*c;b2=1+alpha;a0=1+alpha;a1=-2*c;a2=1-alpha;}
    else if(kind==5){const double k=std::tan(w/2);b0=b1=k/(1+k);b2=0;a0=1;a1=(k-1)/(k+1);a2=0;}
    else {b0=(1-c)/2;b1=1-c;b2=b0;a0=1+alpha;a1=-2*c;a2=1-alpha;}
    b0/=a0;b1/=a0;b2/=a0;a1/=a0;a2/=a0;reset();
}
void Engine::prepare(double sr){
    rate=sr;
    const auto pole=[&](double hz){return float(1-std::exp(-2*pi*std::min(hz,rate*.45)/rate));};
    tapeAsymPole=pole(1600);tapeDcPole=pole(2);dcPole=pole(8);hallDamping=pole(3400);plateDamping=pole(8500);plateHighpass=pole(160);
    smooth=float(1-std::exp(-1/(rate*.02)));peakRelease=float(std::exp(-1/(rate*.02)));
    for(auto& d:delays)d.prepare(static_cast<int>(std::ceil(rate*18.1))+8);
    for(auto& d:plexInputDelay)d.prepare(int(std::ceil(rate*.004))+8);
    for(auto* bank:{&plexOutputDelay,&plexLoopDelay,&tapeLoopDelay})for(auto& d:*bank)d.prepare(int(std::ceil(rate*.004))+8);
    for(auto& d:wide)d.prepare(static_cast<int>(std::ceil(rate*.02))+8);
    constexpr std::array<double,8> ht{{.0297,.0371,.0411,.0437,.0531,.0613,.0719,.0797}};
    constexpr std::array<double,8> pt{{.0225,.0313,.0601,.0839,.0271,.0353,.0719,.0917}};
    for(auto& d:hallInput)d.prepare(int(rate*.15)+4);
    constexpr std::array<double,4> diffuse{{.0037,.0051,.0073,.0119}};
    for(size_t c=0;c<2;++c)for(size_t k=0;k<4;++k)plateDiffusion[c][k].prepare(int(rate*diffuse[k]*(c==0?1:1.13))+4);
    for(size_t i=0;i<8;++i){hall[i].prepare(static_cast<int>(rate*ht[i])+3);plate[i].prepare(static_cast<int>(rate*pt[i])+3);}
    // Fitted to the installed EchoBoy Jr 5.5.5 / EchoPlex at minimum Saturation.
    // Independent pre/de-emphasis makes high frequencies saturate sooner while
    // preserving the measured small-signal curve.
    for(auto& filters:plexFilters){
        filters[0].configure(0,30.25,.5,0,rate);
        filters[1].configure(1,1350,1,12,rate);
        filters[2].configure(1,1350,1,-12,rate);
        filters[3].configure(1,247.1,1,2.925,rate);
        filters[4].configure(2,859,1.047,-1.428,rate);
        filters[5].configure(3,4608,.679,0,rate);
        filters[6].configure(3,6680,.995,0,rate);
        filters[7].configure(1,9000,1,2,rate);
    }
    for(auto& filters:tapeFilters){filters[0].configure(1,3000,1,18,rate);filters[1].configure(1,3000,1,-18,rate);}
    for(auto& f:tapeLoopLoss)f.configure(5,10000,1,0,rate);
    constexpr double phaseHz[]{185.2435,4253.8559,2332.8292,8845.8794,6417.0451,7791.7354,3665.7983};
    constexpr double phaseQ[]{.445,5,2.291,5,5,4.643,3.11};
    for(size_t c=0;c<2;++c){for(size_t k=0;k<14;++k){plexOutputPhase[k].configure(c,phaseHz[k%7],phaseQ[k%7],rate);plexLoopPhase[k].configure(c,phaseHz[k%7],phaseQ[k%7],rate);}for(size_t pass=0;pass<2;++pass){plexLoopLowpass[c][pass*2].configure(5,5654,1,0,rate);plexLoopLowpass[c][pass*2+1].configure(1,2765,1,1.816,rate);}}
    constexpr double rightHz[]{206.0216,2418.0988,5241.0504,7403.3080,10225.8932,3773.7880,21500};
    constexpr double rightQ[]{.4,2.99,10.27,10.275,2.11,4.88,10.225};
    for(size_t k=0;k<14;++k){leftPhaseCoeffs[k]={{plexOutputPhase[k].a1[0],plexOutputPhase[k].a2[0]}};PhaseFilter f;f.configure(rightHz[k%7],rightQ[k%7],rate);rightPhaseCoeffs[k]={{f.a1,f.a2}};}
    reset();
}
void Engine::reset() noexcept {
    for(auto* bank:{&delays,&wide,&plexInputDelay})for(auto& d:*bank)d.reset();
    for(auto* bank:{&hall,&plate})for(auto& d:*bank)d.reset();
    for(auto& d:hallInput)d.reset();for(auto& channel:plateDiffusion)for(auto& d:channel)d.reset();
    plateFeedback.fill(0);plateLow.fill(0);plateHigh.fill(0);
    hpState.fill(0);lpState.fill(0);colourState.fill(0);hallDamp.fill(0);plateDamp.fill(0);
    for(auto& filters:plexFilters)for(auto& f:filters)f.reset();
    for(auto& filters:tapeFilters)for(auto& f:filters)f.reset();
    for(auto& f:tapeLoopLoss)f.reset();
    for(auto* bank:{&plexOutputPhase,&plexLoopPhase})for(auto& f:*bank)f.reset();
    for(auto& filters:plexLoopLowpass)for(auto& f:filters)f.reset();
    for(auto* bank:{&plexOutputDelay,&plexLoopDelay,&tapeLoopDelay})for(auto& d:*bank)d.reset();
    taps={};colours={};tapeActive={};plexActive={};hallActive=plateActive=false;cachedDecay=-1;plexPhase=0;stereoPhaseBlend=0;detector=gr=0;loopPairMode=-1;first=true;
}
void Engine::setStereoPhase(float blend) noexcept {for(size_t k=0;k<14;++k){const float a1=leftPhaseCoeffs[k][0]+blend*(rightPhaseCoeffs[k][0]-leftPhaseCoeffs[k][0]),a2=leftPhaseCoeffs[k][1]+blend*(rightPhaseCoeffs[k][1]-leftPhaseCoeffs[k][1]);plexOutputPhase[k].a1[1]=plexLoopPhase[k].a1[1]=a1;plexOutputPhase[k].a2[1]=plexLoopPhase[k].a2[1]=a2;}}
std::array<double,2> Engine::times(const Settings& s) const noexcept {
    double l=s.sync?timeMs(s.noteL,s.rhythmL,s.bpm):s.timeL;
    double r=s.sync?timeMs(s.noteR,s.rhythmR,s.bpm):s.timeR;
    if(s.link || s.mode!=0)r=l;
    return {{std::clamp(l,1.0,18000.0),std::clamp(r,1.0,18000.0)}};
}
void Engine::resetHall() noexcept {for(auto& d:hall)d.reset();for(auto& d:hallInput)d.reset();hallDamp.fill(0);}
void Engine::resetPlate() noexcept {for(auto& d:plate)d.reset();for(auto& channel:plateDiffusion)for(auto& d:channel)d.reset();plateFeedback.fill(0);plateLow.fill(0);plateHigh.fill(0);}
std::array<float,2> Engine::reverberate(float l,float r,int) noexcept {
    const std::array<float,2> in{{l,r}};
    std::array<float,2> hallFeed{},early{};float hallL=0,hallR=0;std::array<float,2> plateOut{};
    const bool needHall=reverbBlend<1,needPlate=reverbBlend>0;
    if(needHall&&!hallActive)resetHall();if(needPlate&&!plateActive)resetPlate();hallActive=needHall;plateActive=needPlate;
    if(needHall){
    constexpr std::array<double,6> reflection{{.0137,.0239,.0371,.0517,.0731,.1039}};
    constexpr std::array<float,6> reflectionGain{{.18f,.14f,.11f,.085f,.06f,.04f}};
    for(size_t c=0;c<2;++c){
        hallInput[c].push(in[c]);hallFeed[c]=hallInput[c].read(rate*.018+1);
        for(size_t k=0;k<6;++k)early[c]+=hallInput[(c+k)%2].read(rate*reflection[k]*(c==0?1:1.09)+1)*reflectionGain[k];
    }
    // Hall: separated early reflections, predelay and long scattering paths.
    std::array<float,8> v{};
    for(size_t k=0;k<8;++k){const float x=hall[k].read(double(hall[k].data.size()-2));
        hallDamp[k]+=(x-hallDamp[k])*hallDamping;v[k]=hallDamp[k];
        hallL+=v[k]*(k%2==0?1.f:-1.f);hallR+=v[k]*(k%4<2?1.f:-1.f);
    }
    for(size_t stride=1;stride<8;stride*=2)for(size_t k=0;k<8;k+=stride*2)for(size_t j=0;j<stride;++j){const float a=v[k+j],b=v[k+j+stride];v[k+j]=a+b;v[k+j+stride]=a-b;}
    for(size_t k=0;k<8;++k)hall[k].push(hallFeed[k%2]*.25f+v[k]*.35355339f*hallGain[k]);
    }
    if(needPlate){
    // Plate: four input allpasses per side feed two cross-coupled, diffused tanks.
    auto allpass=[](Ring& d,float x,float g){const float delayed=d.read(double(d.data.size()-2));const float y=delayed-g*x;d.push(x+g*y);return y;};
    std::array<float,2> excitation{},next{};
    for(size_t c=0;c<2;++c){float x=in[c];plateHigh[c]+=(x-plateHigh[c])*plateHighpass;x-=plateHigh[c];
        for(auto& d:plateDiffusion[c])x=allpass(d,x,.67f);excitation[c]=x;
    }
    for(size_t c=0;c<2;++c){const size_t k=c*4;
        float x=excitation[c]*.35f+plateFeedback[1-c]*plateTankGain[c];
        x=allpass(plate[k],x,.62f);
        auto& firstDelay=plate[k+2];const float firstTap=firstDelay.read(double(firstDelay.data.size()-2));firstDelay.push(x);
        plateLow[c]+=(firstTap-plateLow[c])*plateDamping;
        x=allpass(plate[k+1],plateLow[c],.48f);
        auto& lastDelay=plate[k+3];next[c]=lastDelay.read(double(lastDelay.data.size()-2));lastDelay.push(x);
    }
    plateFeedback=next;
    // Opposite-polarity, independent taps build a dense stereo plate rather than room echoes.
    plateOut[0]=plate[2].read(rate*.0091)+plate[7].read(rate*.0253)-plate[3].read(rate*.0437)+plate[6].read(rate*.0611);
    plateOut[1]=plate[6].read(rate*.0113)+plate[3].read(rate*.0297)-plate[7].read(rate*.0511)+plate[2].read(rate*.0479);
    }
    const float blend=reverbBlend;
    return {{(hallL*.6f+early[0])*(1-blend)+plateOut[0]*.66f*blend,
             (hallR*.6f+early[1])*(1-blend)+plateOut[1]*.66f*blend}};
}
void Engine::process(float* left,float* right,int n,const Settings& s) noexcept {
    const auto ms=times(s);
    const float fb=std::clamp(s.feedback*.01f,0.f,.95f),mx=s.mix*.01f,gn=std::pow(10.f,s.output/20.f),rv=s.reverb*.01f;
    if(first){for(size_t c=0;c<2;++c)taps[c].current=taps[c].previous=ms[c]*rate*.001;
        characterMorph=float(s.character);reverbBlend=float(s.reverbType);feedback=fb;mix=mx;gain=gn;revMix=rv;bypass=s.bypass?1.f:0.f;stereoPhaseBlend=s.mode==0?1.f:0.f;setStereoPhase(stereoPhaseBlend);first=false;}
    const int pairMode=s.mode==2?1:0;if(pairMode!=loopPairMode){for(auto& f:plexLoopPhase)f.reset();for(auto& channel:plexLoopLowpass)for(auto& f:channel)f.reset();for(auto& d:plexLoopDelay)d.reset();loopPairMode=pairMode;}
    for(size_t c=0;c<2;++c)taps[c].target(ms[c]*rate*.001);
    const float hp=static_cast<float>(1-std::exp(-2*pi*std::min(static_cast<double>(s.hpf),rate*.45)/rate));
    const float lp=static_cast<float>(1-std::exp(-2*pi*std::min(static_cast<double>(s.lpf),rate*.45)/rate));
    if((rv>0||revMix>0)&&cachedDecay!=s.decay){
        for(size_t c=0;c<2;++c){double seconds=0;for(size_t k=c*4;k<c*4+4;++k)seconds+=(plate[k].data.size()-2)/rate;
            plateTankGain[c]=float(std::pow(.001,seconds/std::max(.3f,s.decay)));}
        for(size_t k=0;k<8;++k)hallGain[k]=float(std::pow(.001,(hall[k].data.size()-2)/(rate*std::max(.3f,s.decay))));
        cachedDecay=s.decay;
    }
    const float atk=static_cast<float>(std::exp(-1/(rate*std::max(.1f,s.attack)*.001)));
    const float rel=static_cast<float>(std::exp(-1/(rate*std::max(10.f,s.release)*.001)));
    for(int i=0;i<n;++i){
        float l=std::isfinite(left[i])?left[i]:0,r=right?(std::isfinite(right[i])?right[i]:0):l;
        const float mono=(l+r)*.5f;
        feedback+=(fb-feedback)*smooth;mix+=(mx-mix)*smooth;gain+=(gn-gain)*smooth;revMix+=(rv-revMix)*smooth;
        bypass+=((s.bypass?1.f:0.f)-bypass)*smooth;
        reverbBlend+=(float(s.reverbType)-reverbBlend)*smooth;
        characterMorph+=(float(s.character)-characterMorph)*smooth;
        const float nextStereo=s.mode==0?1.f:0.f;if(stereoPhaseBlend!=nextStereo){stereoPhaseBlend+=(nextStereo-stereoPhaseBlend)*smooth;if(std::abs(stereoPhaseBlend-nextStereo)<.0001f)stereoPhaseBlend=nextStereo;setStereoPhase(stereoPhaseBlend);}
        if(std::abs(characterMorph-float(s.character))<.0001f)characterMorph=float(s.character);
        if(std::abs(reverbBlend-float(s.reverbType))<.0001f)reverbBlend=float(s.reverbType);
        if(std::abs(revMix-rv)<.00001f)revMix=rv;
        const float tapeWeight=std::max(0.f,1-std::abs(characterMorph-1)),plexWeight=std::max(0.f,characterMorph-1),digitalWeight=std::max(0.f,1-characterMorph);
        std::array<float,2> wet{},feed{},raw{},loop{},plexOutput{},plexLoopInput{};
        plexPhase+=1/rate;if(plexPhase>=1000)plexPhase-=1000;
        // Link shares time and modulation, never the audio channels.
        const bool commonClock=s.link||s.mode!=0;
        const bool monoFeed=s.mode==2;
        double commonModulation=0;
        if(plexWeight>0){const double a=2*pi*plexPhase;commonModulation=rate*plexWeight*(std::sin(a*.09)*.00026+std::sin(a*1.03)*.00008+std::sin(a*2.07)*.00004+std::sin(a*6.111)*.00001);}
        for(size_t c=0;c<2;++c){
            const bool pairedCopy=s.mode==2&&c==1;
            double modulation=pairedCopy?0:commonModulation;
            if(plexWeight>0&&!pairedCopy&&!commonClock&&c==1){const double a=2*pi*plexPhase+.1;modulation=rate*plexWeight*(std::sin(a*.09)*.00026+std::sin(a*1.03)*.00008+std::sin(a*2.07)*.00004+std::sin(a*6.111)*.00001);}
            float x=taps[c].read(delays[c],modulation,static_cast<float>(1/(rate*.03)),pairedCopy?1.f:plexWeight);
            raw[c]=x;
            hpState[c]+=(x-hpState[c])*hp;if(s.hpf>20.01f)x-=hpState[c];
            lpState[c]+=(x-lpState[c])*lp;if(s.lpf<19999)x=lpState[c];
            plexLoopInput[c]=x;
            std::array<float,2> coloured{};
            const bool runTape=tapeWeight>0,runPlex=plexWeight>0;
            if(runTape&&!tapeActive[c]){for(auto& f:tapeFilters[c])f.reset();tapeLoopDelay[c].reset();tapeLoopLoss[c].reset();colours[c][0]={};}
            if(runPlex&&!plexActive[c]){for(auto& f:plexFilters[c])f.reset();for(auto& f:plexOutputPhase)f.reset(c);for(auto& f:plexLoopPhase)f.reset(c);for(auto& f:plexLoopLowpass[c])f.reset();plexOutputDelay[c].reset();plexLoopDelay[c].reset();colours[c][1]={};}
            tapeActive[c]=runTape;plexActive[c]=runPlex;
            if(runTape){
            auto& state=colours[c][0];
            // Studio Tape: essentially flat at small levels, with compression
            // concentrated in loud high frequencies rather than a fixed LPF.
            float pre=std::clamp(tapeFilters[c][0].tick(x)*.18f,-64.f,64.f);
            const float square=pre*pre;pre/=std::sqrt(std::sqrt(1+square*square));
            float tape=tapeFilters[c][1].tick(pre/.18f);tape=std::tanh(tape*.145f)/.145f;
            state.low1+=(x-state.low1)*tapeAsymPole;const float asym=std::tanh(state.low1*.5f)*2;
            tape-=.052f*asym*asym;state.dc+=(tape-state.dc)*tapeDcPole;coloured[0]=tape-state.dc;
            }
            if(runPlex){
            auto& filters=plexFilters[c];
            float plex=filters[1].tick(filters[0].tick(x));
            constexpr float drive=1.44f,bias=.12f;
            const float operatingPoint=std::tanh(bias);
            plex=(std::tanh(plex*drive+bias)-operatingPoint)/(drive*(1-operatingPoint*operatingPoint));
            for(size_t k=2;k<filters.size();++k)plex=filters[k].tick(plex);
            auto& dc=colours[c][1].dc;dc+=(plex-dc)*dcPole;plex-=dc;
            plexOutput[c]=plex;
            }
            wet[c]=x*digitalWeight+coloured[0]*tapeWeight;
            loop[c]+=x*digitalWeight;
            // A gentle fixed loss accumulates once per echo (once per pair in Ping Pong).
            // Output saturation remains outside this loop, preserving the first echo.
            if(runTape){tapeLoopDelay[c].push(tapeLoopLoss[c].tick(x));loop[c]+=tapeLoopDelay[c].readCubic(rate*.0003333333333*(s.mode==2?2:1)+1)*tapeWeight;}
            const float input=monoFeed?mono:(c==0?l:r);plexInputDelay[c].push(input);
            // Fixed colour-path delay belongs to the input, outside recirculation.
            feed[c]=input*(digitalWeight+plexWeight);
            if(!pairedCopy&&tapeWeight>0)feed[c]+=plexInputDelay[c].readCubic(rate*.0006041666667+1)*tapeWeight;
        }
        if(plexWeight>0){
            // Two independent channels share a SIMD operation, never audio data.
            for(auto& f:plexOutputPhase)plexOutput=f.tickStereo(plexOutput);
            for(size_t c=0;c<2;++c){const double d=.00035710838+(c==1?stereoPhaseBlend*.0002074:0);plexOutputDelay[c].push(plexOutput[c]);wet[c]+=plexOutputDelay[c].readCubic(rate*(d+.00017)+1)*plexWeight;}
            if(s.mode==2){
                float x=plexLoopInput[1];for(size_t pass=0;pass<2;++pass){for(size_t k=pass*7;k<pass*7+7;++k)x=plexLoopPhase[k].tick(1,x);x=plexLoopLowpass[1][pass*2+1].tick(plexLoopLowpass[1][pass*2].tick(x))*.9691701f;}
                plexLoopDelay[1].push(x);const double d=.00035710838+stereoPhaseBlend*.0002074;loop[1]+=plexLoopDelay[1].readCubic(rate*d+1)*plexWeight;
            }else{
                for(size_t k=0;k<7;++k)plexLoopInput=plexLoopPhase[k].tickStereo(plexLoopInput);
                for(size_t c=0;c<2;++c){const float x=plexLoopLowpass[c][1].tick(plexLoopLowpass[c][0].tick(plexLoopInput[c]))*.9691701f;plexLoopDelay[c].push(x);const double d=.00035710838+(c==1?stereoPhaseBlend*.0002074:0);loop[c]+=plexLoopDelay[c].readCubic(rate*d*.5+1)*plexWeight;}
            }
        }
        // Output colour and recirculation are separate. Presence EQ must not
        // accumulate on every pass; the measured loop tone controls that decay.
        const float loopFeedback=feedback;
        // Feed back only after the right repeat: L1,R1,L*fb,R*fb,...
        // The unity-gain L->R path keeps the first pair even at Feedback 0.
        if(s.mode==2){delays[0].push(feed[0]+loopFeedback*loop[1]);delays[1].push(raw[0]);}
        else {delays[0].push(feed[0]+loopFeedback*loop[0]);delays[1].push(feed[1]+loopFeedback*loop[1]);}
        // Reference Studio Tape's -2.8dB output trim is outside recirculation.
        for(auto& value:wet)value*=1-tapeWeight*(1-.72443596f);
        if(s.mode==1){wide[0].push(wet[1]);wet[1]=wide[0].readCubic(rate*.013+1);}
        if(revMix>0){const auto reverb=reverberate(wet[0],wet[1],s.reverbType);for(size_t c=0;c<2;++c)wet[c]=wet[c]*(1-revMix)+reverb[c]*revMix;}
        else hallActive=plateActive=false;
        detector=std::max(std::max(std::abs(l),std::abs(r)),detector*peakRelease);
        const float level=20*std::log10(std::max(1.e-9f,detector));
        const float target=std::clamp((level+48)/36.f,0.f,1.f)*s.duck;
        const float coeff=target>gr?atk:rel;gr=coeff*gr+(1-coeff)*target;
        if(gr<.00001f)gr=0;
        const float duckGain=gr>0?std::pow(10.f,-gr/20):1.f;
        const float wl=wet[0]*duckGain,wr=wet[1]*duckGain;
        const float outL=(l*(1-mix)+wl*mix)*gain,outR=(r*(1-mix)+wr*mix)*gain;
        if(right){left[i]=outL*(1-bypass)+l*bypass;right[i]=outR*(1-bypass)+r*bypass;}
        else left[i]=((outL+outR)*.5f)*(1-bypass)+l*bypass;
    }
}
}
