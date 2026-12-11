// Build with -I pointing to the Engine.h belonging to the tested Engine.cpp.
#include "Engine.h"
#include <array>
#include <vector>
#include <fstream>
#include <string>
int main(int argc,char** argv){if(argc!=2)return 1;
 for(int c=0;c<3;++c)for(int rev=0;rev<3;++rev){mixdelay::Engine e;e.prepare(48000);mixdelay::Settings s;s.sync=false;s.timeL=97;s.timeR=133;s.link=false;s.character=c;s.feedback=65;s.mix=100;s.duck=12;s.reverb=rev?25:0;s.reverbType=rev==2?1:0;
  std::array<std::vector<float>,2> audio{{std::vector<float>(96000),std::vector<float>(96000)}};for(size_t i=0;i<audio[0].size();++i){audio[0][i]=float(.18*std::sin(i*.153)+.04*std::sin(i*.751));audio[1][i]=float(.12*std::sin(i*.173)+.06*std::sin(i*.621));}
  for(size_t i=0;i<audio[0].size();i+=127)e.process(audio[0].data()+i,audio[1].data()+i,int(std::min(size_t(127),audio[0].size()-i)),s);
  std::ofstream f(std::string(argv[1])+"/c"+std::to_string(c)+"r"+std::to_string(rev)+".f32",std::ios::binary);for(size_t i=0;i<audio[0].size();++i){float pair[]{audio[0][i],audio[1][i]};f.write(reinterpret_cast<const char*>(pair),sizeof(pair));}
 }
}
