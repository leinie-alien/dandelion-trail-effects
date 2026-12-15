#pragma once

#include <algorithm>
#include <cmath>

// C 侧 Trail 时钟：渲染帧提供经过时间，A/B 只接收固定步长。
// 此时钟独立于 Scene 的物理模拟时间。
class TrailFixedStepClock
{
public:
    static constexpr double fixed_dt = 1.0 / 60.0;
    static constexpr double max_frame_dt = 0.25;
    static constexpr int max_substeps_per_frame = 8;

    template <typename Step>
    int advance(double frame_dt, bool running, Step&& step)
    {
        if (!running || !std::isfinite(frame_dt) || frame_dt <= 0.0) return 0;

        accumulator_ += std::min(frame_dt, max_frame_dt);
        int substeps = 0;
        while (accumulator_ + epsilon >= fixed_dt && substeps < max_substeps_per_frame) {
            step(static_cast<float>(fixed_dt));
            accumulator_ = std::max(0.0, accumulator_ - fixed_dt);
            simulation_time_ += fixed_dt;
            ++substeps;
        }

        // 一帧处理上限已到时只保留小数余量，避免下一帧补算大量旧步骤。
        if (substeps == max_substeps_per_frame && accumulator_ + epsilon >= fixed_dt) {
            accumulator_ = std::fmod(accumulator_, fixed_dt);
            if (accumulator_ + epsilon >= fixed_dt) accumulator_ = 0.0;
        }
        return substeps;
    }

    void reset()
    {
        accumulator_ = 0.0;
        simulation_time_ = 0.0;
    }

    double simulation_time() const { return simulation_time_; }
    double accumulator() const { return accumulator_; }

private:
    static constexpr double epsilon = fixed_dt * 1e-9;
    double accumulator_ = 0.0;
    double simulation_time_ = 0.0;
};
