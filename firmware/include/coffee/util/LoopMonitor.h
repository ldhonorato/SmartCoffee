#pragma once
#include <cstdint>

namespace coffee {

// Maior intervalo entre iterações do laço (orçamento temporal, issue #33).
class LoopMonitor {
public:
    void record(uint32_t nowUs) {
        if (started_) {
            const uint32_t gap = nowUs - lastUs_;
            if (gap > maxGapUs_) maxGapUs_ = gap;
            totalUs_ += gap;
            ++samples_;
        }
        started_ = true;
        lastUs_ = nowUs;
    }
    uint32_t maxGapUs() const { return maxGapUs_; }
    uint32_t meanGapUs() const { return samples_ ? static_cast<uint32_t>(totalUs_ / samples_) : 0; }
    void resetStats() { maxGapUs_ = 0; totalUs_ = 0; samples_ = 0; }

private:
    bool started_ = false;
    uint32_t lastUs_ = 0;
    uint32_t maxGapUs_ = 0;
    uint64_t totalUs_ = 0;
    uint32_t samples_ = 0;
};

} // namespace coffee
