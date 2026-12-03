// Resto Raider - temporal smoothing of the measured scene brightness.
// Works on the *measured* percent (not on the output gamma), so every output parameter moves together.
#pragma once
#include <algorithm>
#include <cmath>

namespace rr {

// Scene-change filter with three stages:
//  1. 3-sample median in time: a single frame that is suddenly bright or dark (muzzle flash, a
//     passing light, a loading frame) cannot move the output on its own.
//  2. Asymmetric first-order (EMA) response: time constant riseSec when the scene gets brighter,
//     fallSec when it gets darker. Default rise is slower, so bright outdoor flashes do not
//     overreact, while entering a dark area is still followed reasonably quickly.
//  3. Rate limit: never move more than maxRatePerSec percent per second.
// The output deadband (Thresholds in rr_core.h) is applied on top, to the gamma/contrast values.
class SceneSmoother {
public:
    struct Config {
        double riseSec = 3.0;         // brightening response time constant (seconds)
        double fallSec = 1.5;         // darkening response time constant (seconds)
        double maxRatePerSec = 20.0;  // percent per second
    };

    SceneSmoother() = default;
    explicit SceneSmoother(const Config& c) : cfg_(c) {}
    void setConfig(const Config& c) { cfg_ = c; }
    const Config& config() const { return cfg_; }

    void reset() { n_ = 0; head_ = 0; init_ = false; value_ = 0; }
    bool initialized() const { return init_; }
    double value() const { return value_; }

    // raw: measured percent (0-100); dtSec: time since the previous sample.
    double update(double raw, double dtSec) {
        raw = std::clamp(raw, 0.0, 100.0);
        window_[head_] = raw;
        head_ = (head_ + 1) % kWindow;
        if (n_ < kWindow) ++n_;
        const double med = medianOfWindow();
        if (!init_) { value_ = med; init_ = true; return value_; }
        if (!(dtSec > 0)) return value_;   // ignore non-positive or NaN time steps
        const double tau = (med > value_) ? cfg_.riseSec : cfg_.fallSec;
        const double alpha = tau > 0 ? 1.0 - std::exp(-dtSec / tau) : 1.0;
        const double maxStep = cfg_.maxRatePerSec * dtSec;
        const double step = std::clamp((med - value_) * alpha, -maxStep, maxStep);
        value_ = std::clamp(value_ + step, 0.0, 100.0);
        return value_;
    }

private:
    static constexpr int kWindow = 3;
    double medianOfWindow() const {
        double tmp[kWindow];
        for (int i = 0; i < n_; ++i) tmp[i] = window_[i];
        std::sort(tmp, tmp + n_);   // n_ <= 3: trivial, no allocation
        return tmp[n_ / 2];
    }
    Config cfg_;
    double window_[kWindow] = {};
    int n_ = 0, head_ = 0;
    bool init_ = false;
    double value_ = 0;
};

}  // namespace rr
