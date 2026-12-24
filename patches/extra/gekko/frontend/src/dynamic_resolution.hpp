#pragma once

namespace gcrt {
class ResolutionGovernor {
    unsigned slow_ = 0, recovered_ = 0;
    double restored_at_ = -1.0;
    double hold_half_until_ = 0.0;
public:
    // One non-overlapping, 5 second sample. Speed is emulated retraces / nominal
    // video-mode retraces, not presented frames per second.
    int observe(double now, double speed, int divisor) {
        if (now < 25.0 || !(speed > 0.05 && speed < 1.20)) {
            slow_ = recovered_ = 0;
            return divisor;
        }
        slow_ = speed < 0.985 ? slow_ + 1 : 0;
        recovered_ = speed >= 0.995 ? recovered_ + 1 : 0;
        if (divisor == 1 && slow_ >= 2) return 2;
        if (divisor == 2 && recovered_ >= 4 && now >= hold_half_until_) return 1;
        return divisor;
    }
    void changed(double now, int divisor) {
        slow_ = recovered_ = 0;
        if (divisor == 1) restored_at_ = now;
        else hold_half_until_ = now + (restored_at_ >= 0.0 && now - restored_at_ < 30.0 ? 60.0 : 20.0);
    }
};
} // namespace gcrt
