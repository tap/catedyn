// Copyright 2026 Timothy Place
// Offline finite search. Each candidate starts at rest and holds one design.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

extern "C" void score(const double* input, std::size_t count, int delay, double g,
                      double drive, double* out) noexcept {
    std::array<double,112> ring{};
    int at = 0;
    double peak = 0., energy = 0., reduction = 0.;
    const double release = std::exp(-1./800.);
    // Monotone queue for the last 33 values of limiter demand (natural logs).
    std::array<double,64> value{};
    std::array<std::size_t,64> time{};
    unsigned front=0, end=0;
    for (std::size_t i=0; i<count; ++i) {
        double y=input[i];
        if (delay) {
            y=g*input[i]+ring[at];
            ring[at]=input[i]-g*y;
            if (++at==delay) at=0;
        }
        peak=std::max(peak,std::abs(y));
        y*=drive;
        if (front!=end && i-time[front]>32) front=(front+1)%64;
        if (std::abs(y)>1.) {
            const double demand=std::log(std::abs(y));
            while (end!=front && value[(end+63)%64]<=demand) end=(end+63)%64;
            value[end]=demand;
            time[end]=i;
            end=(end+1)%64;
        }
        reduction=std::max(release*reduction,front==end ? 0. : value[front]);
        if (reduction>0.) y*=std::exp(-reduction);
        energy+=y*y;
    }
    out[0]=peak;
    out[1]=std::sqrt(energy/static_cast<double>(count));
}
