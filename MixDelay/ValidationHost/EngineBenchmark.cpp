// Offline benchmark: processing only; allocation/prepare excluded. JSON stdout.
#include "Engine.h"
#include <chrono>
#include <iostream>
#include <vector>
#include <array>
#include <algorithm>
#include <iomanip>
int main(){
    constexpr int block=256;std::array<float,block> source{},left{},right{};double checksum=0;
    for(int i=0;i<block;++i)source[size_t(i)]=float(.18*std::sin(i*.153)+.04*std::sin(i*.751));
    std::cout<<"[\n";bool comma=false;
    for(int character=0;character<3;++character)for(int rev=0;rev<3;++rev){
        std::vector<double> samples;
        for(int trial=0;trial<5;++trial){mixdelay::Engine engine;engine.prepare(48000);mixdelay::Settings s;s.sync=false;s.timeL=375;s.feedback=50;s.mix=100;s.duck=12;s.character=character;s.reverb=rev?25:0;s.reverbType=rev==2?1:0;
            const auto start=std::chrono::steady_clock::now();
            for(int i=0;i<48000*4;i+=block){left=right=source;engine.process(left.data(),right.data(),block,s);checksum+=left[123];}
            const auto stop=std::chrono::steady_clock::now();samples.push_back(std::chrono::duration<double,std::nano>(stop-start).count()/(48000*4));
        }
        std::sort(samples.begin(),samples.end());if(comma)std::cout<<",\n";comma=true;
        std::cout<<"  {\"character\":\""<<std::array<const char*,3>{"Digital","Tape","Plex"}[size_t(character)]<<"\",\"reverb\":\""<<std::array<const char*,3>{"Off","Hall","Plate"}[size_t(rev)]<<"\",\"ns_per_frame\":"<<std::setprecision(8)<<samples[2]<<",\"one_core_percent_48k\":"<<samples[2]*48000/1.e7<<"}";
    }
    std::cout<<"\n]\n";std::cerr<<"checksum "<<checksum<<"\n";
}
