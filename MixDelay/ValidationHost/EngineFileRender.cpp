// Interleaved stereo float32, 48kHz. Build against the matching Engine.h/.cpp.
#include "Engine.h"
#include <array>
#include <fstream>
#include <cstdlib>
int main(int argc,char** argv){if(argc!=7)return 1;std::ifstream input(argv[1],std::ios::binary|std::ios::ate);if(!input)return 2;const auto bytes=input.tellg();if(bytes<=0||bytes%8!=0)return 3;input.seekg(0);std::vector<std::array<float,2>> data(size_t(bytes)/8);input.read(reinterpret_cast<char*>(data.data()),bytes);
 std::vector<float> l(data.size()),r(data.size());for(size_t i=0;i<data.size();++i){l[i]=data[i][0];r[i]=data[i][1];}
 mixdelay::Settings s;s.sync=false;s.character=std::atoi(argv[3]);s.timeL=s.timeR=float(std::atof(argv[4]));s.feedback=float(std::atof(argv[5]));s.mode=std::atoi(argv[6]);s.mix=100;mixdelay::Engine engine;engine.prepare(48000);
 for(size_t i=0;i<data.size();i+=256)engine.process(l.data()+i,r.data()+i,int(std::min(size_t(256),data.size()-i)),s);
 std::ofstream output(argv[2],std::ios::binary);for(size_t i=0;i<data.size();++i){const float p[]{l[i],r[i]};output.write(reinterpret_cast<const char*>(p),sizeof(p));}return output?0:4;
}
