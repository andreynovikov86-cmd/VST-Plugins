#pragma once
#include <array>
#include <cstdint>
#include <vector>
#include <cmath>
#include <algorithm>

namespace mixcomp {
enum class Mode { stereo, dualMono, midSide };
struct Channel {
    float threshold=-18, ratio=3, attack=10, release=120, knee=6, rms=5, mix=100, hpf=0, lpf=20000;
    float makeup=0;
};
struct Parameters {
    std::array<Channel,5> channels{}; // Stereo, L, R, Mid, Side.
    float input=0, output=0;
    Mode mode=Mode::stereo;
    bool external=false, bypass=false, listen=false, rendering=false;
    int listenBank=0;
};
struct Meter {
    float input=-200, output=-200;
    float inputRms=-200, outputRms=-200;
    std::array<float,2> reduction{};
    std::array<float,2> detectorDb{-200,-200};
};
double gainReduction(double inputDb, const Channel&) noexcept;
double toGain(double db) noexcept;

class Engine {
public:
    void prepare(double sampleRate, const Parameters&);
    void reset() noexcept;
    void setParameters(const Parameters&) noexcept;
    void process(float* const* audio, int channels, int samples,
                 const float* const* sidechain=nullptr, int sidechainChannels=0,
                 bool forceBypass=false) noexcept;
    const Meter& getMeter() const noexcept { return meter; }
private:
    struct Smooth {
        double value=0,target=0;
        void set(double v) noexcept { target=v; }
        double next(double coefficient) noexcept { value=target+coefficient*(value-target); return value; }
    };
    struct Detector {
        std::vector<double> ring;
        int position=0, window=1;
        double sum=0, previous=0,hp=0,lp=0,hpCoefficient=1,lpCoefficient=0;
        double filtered=0;
        void prepare(int maximumWindow);
        void reset() noexcept;
        void setWindow(int n) noexcept;
        double process(double x, const Channel&, double hpTarget, double lpTarget, double smoothing) noexcept;
    };
    struct Branch {
        Channel target{},smoothed{};
        std::array<Detector,2> detector;
        double reduction=0,attackCoefficient=0,releaseCoefficient=0,hpTarget=1,lpTarget=0;
        double detectorPeak=0, detectorMeterRelease=0;
        std::array<double,2> listenSignal{};
        void prepare(double rate, const Channel&);
        void set(const Channel&, double rate) noexcept;
        double process(double a,double b,bool pair,double rate,double smoothing) noexcept;
        double mixGain(double compressedGain) const noexcept;
        void reset() noexcept;
    };
    Parameters parameters;
    std::array<Branch,5> branches;
    std::array<Smooth,3> modeWeight;
    Smooth inputGain,outputGain,bypass,listenMix;
    Meter meter;
    double rate=44100, parameterSmoothing=0, modeSmoothing=0, bypassSmoothing=0;
    double inputMeter=0,outputMeter=0,meterRelease=0;
    double inputMeanSquare=0,outputMeanSquare=0,rmsWeight=0;
    bool ready=false;
};
}
