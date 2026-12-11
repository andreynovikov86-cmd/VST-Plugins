#pragma once
#include "CompressorEngine.h"
#include <array>
namespace mixcomp {
inline constexpr int channelParameterCount=10;
inline constexpr std::array<const char*,channelParameterCount> keys{"threshold","ratio","attack","release","knee","rms","mix","hpf","lpf","makeup"};
inline constexpr std::array<const char*,channelParameterCount> labels{"Threshold","Ratio","Attack","Release","Knee","RMS","Mix","HPF","LPF","Make Up"};
inline constexpr std::array<const char*,5> banks{"st","l","r","m","s"};
inline std::array<float,channelParameterCount> values(const Channel& c) { return {c.threshold,c.ratio,c.attack,c.release,c.knee,c.rms,c.mix,c.hpf,c.lpf,c.makeup}; }
inline Channel fromValues(const std::array<float,channelParameterCount>& v) { return {v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],v[8],v[9]}; }
}
