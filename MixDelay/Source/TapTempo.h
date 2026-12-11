#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <optional>
namespace mixdelay {
// Measure the repeat interval, not a quarter-note BPM. Monotonic milliseconds.
class TapTempo {
public:
    void reset() noexcept {last=-1;previous=0;count=next=0;}
    std::optional<double> tap(double now) noexcept {
        if(!std::isfinite(now))return {};
        if(last<0){last=now;return {};}
        const double interval=now-last;
        if(interval<1)return {}; // Duplicate timestamps, not ordinary rapid taps.
        last=now;
        const double pause=count>0?std::min(18000.,std::max(3000.,previous*2.5)):18000.;
        if(interval>pause){count=next=0;previous=0;return {};}
        if(count>0&&std::abs(interval-previous)>previous*.25)count=next=0;
        previous=interval;intervals[size_t(next)]=interval;next=(next+1)%4;count=std::min(count+1,4);
        double sum=0;for(int i=0;i<count;++i)sum+=intervals[size_t(i)];
        return sum/count;
    }
private:
    std::array<double,4> intervals{};
    double last=-1,previous=0;
    int count=0,next=0;
};
}
