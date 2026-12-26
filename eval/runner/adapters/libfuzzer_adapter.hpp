#pragma once

#include "fuzzer_adapter.hpp"

namespace fract::eval {

class LibFuzzerAdapter : public FuzzerAdapter {
public:
    std::string name() const override { return "libfuzzer"; }
    std::vector<std::string> build_argv(const TrialSpec& spec) const override;
    TrialSummary parse_result(const TrialSpec& spec,
                              int exit_code,
                              double wall_time_s) const override;
    std::vector<TimeSeriesPoint> parse_timeseries(
        const TrialSpec& spec) const override;
};

}  // namespace fract::eval
