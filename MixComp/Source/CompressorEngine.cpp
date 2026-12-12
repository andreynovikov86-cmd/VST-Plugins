#include "CompressorEngine.h"

namespace mixcomp {
namespace {
constexpr double pi=3.14159265358979323846;
double finite(double x) noexcept { return std::isfinite(x) ? x : 0.0; }
double db(double x) noexcept { return 20.0*std::log10(std::max(1.e-10,x)); }
Channel sanitise(Channel p) noexcept {
    const auto clip=[](float v,float lo,float hi,float fallback){return std::isfinite(v)?std::clamp(v,lo,hi):fallback;};
    p.threshold=clip(p.threshold,-60,0,-18);p.ratio=clip(p.ratio,1,20,3);
    p.attack=clip(p.attack,.1f,200,10);p.release=clip(p.release,10,2000,120);
    p.knee=clip(p.knee,0,18,6);p.rms=clip(p.rms,0,50,5);p.mix=clip(p.mix,0,100,100);
    p.hpf=clip(p.hpf,0,500,0);p.lpf=clip(p.lpf,1000,20000,20000);p.makeup=clip(p.makeup,-24,24,0);return p;
}
}
double toGain(double x) noexcept { return std::pow(10.0,x*.05); }
double gainReduction(double inputDb,const Channel& p) noexcept {
    const auto x=inputDb-p.threshold,slope=1.0-1.0/p.ratio,k=static_cast<double>(p.knee);
    if(k<=0)return std::max(0.0,x)*slope;
    if(x<=-k*.5)return 0;
    if(x>=k*.5)return x*slope;
    return slope*(x+k*.5)*(x+k*.5)/(2*k);
}
void Engine::Detector::prepare(int maximumWindow) { ring.assign(static_cast<size_t>(maximumWindow),0);reset(); }
void Engine::Detector::reset() noexcept { std::fill(ring.begin(),ring.end(),0);position=0;sum=0;previous=hp=lp=filtered=0; }
void Engine::Detector::setWindow(int n) noexcept {
    if(ring.empty())return;
    n=std::clamp(n,1,static_cast<int>(ring.size()));if(n==window)return;
    window=n;sum=0;
    for(int i=1;i<=window;++i)sum+=ring[static_cast<size_t>((position-i+static_cast<int>(ring.size()))%static_cast<int>(ring.size()))];
}
double Engine::Detector::process(double x,const Channel& p,double hc,double lc,double smooth) noexcept {
    hpCoefficient=hc+smooth*(hpCoefficient-hc);lpCoefficient=lc+smooth*(lpCoefficient-lc);
    hp=hpCoefficient*(hp+x-previous);previous=x;
    lp=(1-lpCoefficient)*hp+lpCoefficient*lp;
    filtered=lp;
    const auto sq=lp*lp;const auto old=(position-window+static_cast<int>(ring.size()))%static_cast<int>(ring.size());
    sum=std::max(0.0,sum+sq-ring[static_cast<size_t>(old)]);
    ring[static_cast<size_t>(position)]=sq;position=(position+1)%static_cast<int>(ring.size());
    return p.rms<=0?std::abs(lp):std::sqrt(sum/static_cast<double>(window));
}
void Engine::Branch::prepare(double sampleRate,const Channel& p) {
    for(auto& d:detector)d.prepare(static_cast<int>(std::ceil(sampleRate*.05))+2);
    detectorMeterRelease=std::exp(-1.0/(.045*sampleRate));
    target=smoothed=sanitise(p);set(target,sampleRate);reset();
}
void Engine::Branch::reset() noexcept {
    reduction=detectorPeak=0;listenSignal={};
    for(auto& d:detector){d.reset();d.hpCoefficient=hpTarget;d.lpCoefficient=lpTarget;}
    smoothed=target;
}
void Engine::Branch::set(const Channel& p,double sampleRate) noexcept {
    target=sanitise(p);attackCoefficient=std::exp(-1.0/(target.attack*.001*sampleRate));releaseCoefficient=std::exp(-1.0/(target.release*.001*sampleRate));
    hpTarget=target.hpf<=0?1.0:std::exp(-2*pi*std::min<double>(target.hpf,sampleRate*.45)/sampleRate);
    lpTarget=target.lpf>=20000?0.0:std::exp(-2*pi*std::min<double>(target.lpf,sampleRate*.45)/sampleRate);
    const auto window=std::max(1,static_cast<int>(std::lround(target.rms*.001*sampleRate)));
    for(auto& d:detector)d.setWindow(window);
}
double Engine::Branch::process(double a,double b,bool pair,double /*sampleRate*/,double smoothing) noexcept {
    const auto follow=[smoothing](float& value,float goal){value=static_cast<float>(goal+smoothing*(value-goal));};
    follow(smoothed.threshold,target.threshold);follow(smoothed.ratio,target.ratio);follow(smoothed.knee,target.knee);follow(smoothed.mix,target.mix);
    follow(smoothed.makeup,target.makeup);
    // HPF and LPF affect the detector only; both signed channels are filtered before linking.
    const auto l=detector[0].process(a,target,hpTarget,lpTarget,smoothing);
    const auto r=detector[1].process(pair?b:a,target,hpTarget,lpTarget,smoothing);
    listenSignal={detector[0].filtered,detector[1].filtered};
    const auto detectorLevel=std::max(l,r);
    detectorPeak=std::max(detectorLevel,detectorPeak*detectorMeterRelease);
    const auto demand=gainReduction(db(detectorLevel),smoothed);
    const auto coefficient=demand>reduction?attackCoefficient:releaseCoefficient;
    reduction=demand+coefficient*(reduction-demand);
    return toGain(-reduction);
}
double Engine::Branch::mixGain(double compressedGain) const noexcept {
    const auto wetGain=compressedGain*toGain(smoothed.makeup);
    return 1.0-smoothed.mix*.01+smoothed.mix*.01*wetGain;
}
void Engine::prepare(double sampleRate,const Parameters& p) {
    rate=std::clamp(sampleRate,8000.0,768000.0);parameters=p;
    parameterSmoothing=std::exp(-1.0/(.01*rate));modeSmoothing=std::exp(-1.0/(.01*rate));bypassSmoothing=std::exp(-1.0/(.005*rate));
    meterRelease=std::exp(-1.0/(.35*rate));
    constexpr double meterRmsSeconds=.3;
    rmsWeight=-std::expm1(-1.0/(meterRmsSeconds*rate));
    for(size_t i=0;i<branches.size();++i)branches[i].prepare(rate,p.channels[i]);
    setParameters(p);reset();ready=true;
}
void Engine::setParameters(const Parameters& p) noexcept {
    parameters=p;parameters.input=static_cast<float>(std::clamp(finite(p.input),-24.0,24.0));parameters.output=static_cast<float>(std::clamp(finite(p.output),-24.0,24.0));
    const auto mode=std::clamp(static_cast<int>(p.mode),0,2);parameters.mode=static_cast<Mode>(mode);
    for(size_t i=0;i<branches.size();++i)branches[i].set(p.channels[i],rate);
    inputGain.set(parameters.input);outputGain.set(parameters.output);bypass.set(p.bypass?1:0);listenMix.set(p.listen&&!p.rendering?1:0);
    if(p.rendering)listenMix.value=0;
    for(size_t i=0;i<modeWeight.size();++i)modeWeight[i].set(static_cast<int>(i)==mode?1:0);
}
void Engine::reset() noexcept {
    for(auto& b:branches)b.reset();
    for(auto& w:modeWeight)w.value=w.target;
    inputGain.value=inputGain.target;outputGain.value=outputGain.target;bypass.value=bypass.target;listenMix.value=listenMix.target;
    inputMeter=outputMeter=inputMeanSquare=outputMeanSquare=0;meter={};
}
void Engine::process(float* const* audio,int channelCount,int samples,const float* const* side,int sideCount,bool forceBypass) noexcept {
    if(!ready||channelCount<1||audio==nullptr||samples<=0)return;
    const bool stereo=channelCount>1,hasSide=parameters.external&&side&&sideCount>0;
    const auto desiredBypass=forceBypass||parameters.bypass?1.0:0.0;bypass.set(desiredBypass);
    for(int i=0;i<samples;++i){
        const auto originalL=finite(audio[0][i]),originalR=stereo?finite(audio[1][i]):originalL;
        const auto inGain=toGain(inputGain.next(parameterSmoothing)),l=originalL*inGain,r=originalR*inGain;
        const auto m=(l+r)*.5,s=(l-r)*.5;
        const auto auxL=hasSide?finite(side[0][i]):0.0,auxR=hasSide?(sideCount>1?finite(side[1][i]):auxL):0.0;
        // Selecting External without an active bus means silence at the detector, never fallback.
        const bool ext=parameters.external;
        const auto linked=branches[0].mixGain(branches[0].process(ext?auxL:l,ext?auxR:r,true,rate,parameterSmoothing));
        const auto dl=branches[1].mixGain(branches[1].process(ext?auxL:l,0,false,rate,parameterSmoothing)),dr=branches[2].mixGain(branches[2].process(ext?auxR:r,0,false,rate,parameterSmoothing));
        // An external key can drive either Mid or Side, including a mono vocal key.
        const auto gm=branches[3].mixGain(branches[3].process(ext?auxL:m,ext?auxR:0,ext,rate,parameterSmoothing)),gs=branches[4].mixGain(branches[4].process(ext?auxL:s,ext?auxR:0,ext,rate,parameterSmoothing));
        const auto w0=modeWeight[0].next(modeSmoothing),w1=modeWeight[1].next(modeSmoothing),w2=modeWeight[2].next(modeSmoothing);
        const auto wetL=w0*l*linked+w1*l*dl+w2*(m*gm+s*gs),wetR=w0*r*linked+w1*r*dr+w2*(m*gm-s*gs);
        const auto outGain=toGain(outputGain.next(parameterSmoothing)),audition=listenMix.next(bypassSmoothing);
        const auto& keySignal=branches[static_cast<size_t>(std::clamp(parameters.listenBank,0,4))].listenSignal;
        const auto routedL=(wetL+(keySignal[0]-wetL)*audition)*outGain;
        const auto routedR=(wetR+(keySignal[1]-wetR)*audition)*outGain;
        const auto bypassMix=bypass.next(bypassSmoothing);
        const auto outL=routedL*(1-bypassMix)+originalL*bypassMix,outR=routedR*(1-bypassMix)+originalR*bypassMix;
        audio[0][i]=static_cast<float>(finite(outL));if(stereo)audio[1][i]=static_cast<float>(finite(outR));
        // IN follows its trim during processing and the untouched source in bypass.
        const auto meteredL=l*(1-bypassMix)+originalL*bypassMix;
        const auto meteredR=r*(1-bypassMix)+originalR*bypassMix;
        inputMeter=std::max(std::max(std::abs(meteredL),std::abs(meteredR)),inputMeter*meterRelease);outputMeter=std::max(std::max(std::abs(outL),std::abs(outR)),outputMeter*meterRelease);
        inputMeanSquare+=rmsWeight*(.5*(meteredL*meteredL+meteredR*meteredR)-inputMeanSquare);
        outputMeanSquare+=rmsWeight*(.5*(outL*outL+outR*outR)-outputMeanSquare);
    }
    if(desiredBypass>0&&bypass.value>0.99999) {
        outputMeter=inputMeter;
        outputMeanSquare=inputMeanSquare;
    }
    meter.input=static_cast<float>(db(inputMeter));meter.output=static_cast<float>(db(outputMeter));
    meter.inputRms=static_cast<float>(db(std::sqrt(inputMeanSquare)));
    meter.outputRms=static_cast<float>(db(std::sqrt(outputMeanSquare)));
    const auto mode=static_cast<int>(parameters.mode);const auto first=mode==0?0:mode==1?1:3;
    for(size_t channel=0;channel<2;++channel) {
        const auto& branch=branches[static_cast<size_t>(first)+(mode==0?0:channel)];
        meter.reduction[channel]=static_cast<float>(branch.reduction*(1-bypass.value));
        meter.detectorDb[channel]=static_cast<float>(db(branch.detectorPeak));
    }
}
}
