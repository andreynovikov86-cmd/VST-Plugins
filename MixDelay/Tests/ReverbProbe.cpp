#include "../Source/Engine.h"
#include <iostream>
#include <fstream>
#include <vector>
#include <cmath>
int main(){
 for(double rate:{44100.,48000.,96000.}){
  double early[2]{},brightness[2]{};
  for(int kind=0;kind<2;++kind){mixdelay::Engine e;e.prepare(rate);mixdelay::Settings s;s.sync=false;s.timeL=1;s.feedback=0;s.mix=s.reverb=100;s.decay=2;s.reverbType=kind;
   const int total=int(rate*5);std::vector<float> l(total),r(total);l[0]=r[0]=1;
   e.process(l.data(),r.data(),total,s);double energy=0,front=0,delta=0,late=0;int onset=-1;
   for(int i=0;i<total;++i){if(!std::isfinite(l[i])||!std::isfinite(r[i])||std::abs(l[i])>2||std::abs(r[i])>2)return 1;
    const double q=double(l[i])*l[i]+double(r[i])*r[i];energy+=q;if(i<rate*.04)front+=q;
    if(i>rate*.06&&i<rate*.6){late+=q;delta+=std::pow(l[i]-l[i-1],2)+std::pow(r[i]-r[i-1],2);}
    if(onset<0&&q>1e-12)onset=i;
   }
   if(energy<1e-6||late<1e-8)return 2;early[kind]=front/energy;brightness[kind]=delta/late;
   double end=0;for(int i=int(rate*4);i<total;++i)end+=double(l[i])*l[i]+double(r[i])*r[i];if(end/energy>.001)return 3;
   std::cout<<"rate="<<rate<<" mode="<<(kind==0?"Hall":"Plate")<<" onset_ms="<<onset*1000/rate<<" early_40ms="<<early[kind]<<" tail_HF="<<brightness[kind]<<" energy="<<energy<<"\n";
   if(rate==48000){std::ofstream f(kind==0?"hall-2s.f32":"plate-2s.f32",std::ios::binary);for(int i=0;i<total;++i){f.write(reinterpret_cast<char*>(&l[i]),4);f.write(reinterpret_cast<char*>(&r[i]),4);}}
  }
  if(std::abs(early[0]-early[1])<.05 || brightness[1]<brightness[0]*1.5)return 4;
 }
 std::cout<<"PASS: same 2s decay, distinct early structure and late brightness; finite and decaying\n";
}
