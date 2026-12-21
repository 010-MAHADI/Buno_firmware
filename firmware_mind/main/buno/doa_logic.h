#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace buno {

enum class Direction : int8_t {
    kUnknown = -1,
    kCenter = 0,
    kLeft = 1,
    kRight = 2,
};

struct DirectionEstimate {
    Direction direction = Direction::kUnknown;
    int8_t delay_samples = 0;
    float confidence = 0.0f;
};

constexpr int kDoaMaxLagSamples = 8;
constexpr float kDoaMinimumCorrelation = 0.55f;
constexpr uint8_t kDoaStableFrames = 2;

inline DirectionEstimate EstimateDirection(const int16_t* left,
                                           const int16_t* right,
                                           size_t sample_count) {
    if (left == nullptr || right == nullptr ||
        sample_count < static_cast<size_t>(2 * kDoaMaxLagSamples + 2)) {
        return {};
    }

    double best_correlation = 0.0;
    int best_lag = 0;

    for (int lag = -kDoaMaxLagSamples; lag <= kDoaMaxLagSamples; ++lag) {
        const size_t left_offset = lag < 0 ? static_cast<size_t>(-lag) : 0;
        const size_t right_offset = lag > 0 ? static_cast<size_t>(lag) : 0;
        const size_t count = sample_count -
                             static_cast<size_t>(lag < 0 ? -lag : lag);

        double left_sum = 0.0;
        double right_sum = 0.0;
        for (size_t i = 0; i < count; ++i) {
            left_sum += left[left_offset + i];
            right_sum += right[right_offset + i];
        }

        const double left_mean = left_sum / static_cast<double>(count);
        const double right_mean = right_sum / static_cast<double>(count);
        double covariance = 0.0;
        double left_variance = 0.0;
        double right_variance = 0.0;
        for (size_t i = 0; i < count; ++i) {
            const double left_sample = left[left_offset + i] - left_mean;
            const double right_sample = right[right_offset + i] - right_mean;
            covariance += left_sample * right_sample;
            left_variance += left_sample * left_sample;
            right_variance += right_sample * right_sample;
        }
        if (left_variance == 0.0 || right_variance == 0.0) {
            continue;
        }

        const double correlation =
            std::fabs(covariance / std::sqrt(left_variance * right_variance));
        if (correlation > best_correlation) {
            best_correlation = correlation;
            best_lag = lag;
        }
    }

    if (best_correlation < kDoaMinimumCorrelation ||
        best_lag == -kDoaMaxLagSamples || best_lag == kDoaMaxLagSamples) {
        return {Direction::kUnknown, 0, static_cast<float>(best_correlation)};
    }
    if (best_lag == 0) {
        return {Direction::kCenter, 0, static_cast<float>(best_correlation)};
    }
    return {
        best_lag > 0 ? Direction::kLeft : Direction::kRight,
        static_cast<int8_t>(best_lag),
        static_cast<float>(best_correlation),
    };
}

class DirectionTracker {
public:
    bool Update(Direction observed, Direction* changed_direction) {
        if (changed_direction == nullptr) {
            return false;
        }
        if (observed == Direction::kUnknown) {
            candidate_ = Direction::kUnknown;
            candidate_frames_ = 0;
            return false;
        }
        if (observed == stable_) {
            candidate_ = Direction::kUnknown;
            candidate_frames_ = 0;
            return false;
        }
        if (observed != candidate_) {
            candidate_ = observed;
            candidate_frames_ = 1;
            return false;
        }
        if (candidate_frames_ < kDoaStableFrames) {
            ++candidate_frames_;
        }
        if (candidate_frames_ < kDoaStableFrames) {
            return false;
        }
        stable_ = candidate_;
        candidate_ = Direction::kUnknown;
        candidate_frames_ = 0;
        *changed_direction = stable_;
        return true;
    }

private:
    Direction stable_ = Direction::kUnknown;
    Direction candidate_ = Direction::kUnknown;
    uint8_t candidate_frames_ = 0;
};

inline int8_t GazeXForDirection(Direction direction) {
    switch (direction) {
        case Direction::kLeft:
            return -10;
        case Direction::kRight:
            return 10;
        case Direction::kCenter:
        case Direction::kUnknown:
        default:
            return 0;
    }
}

}  // namespace buno
