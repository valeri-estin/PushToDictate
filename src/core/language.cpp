#include "language.h"
#include <algorithm>
#include <cmath>
namespace ptd {
LanguageChoice chooseLanguage(const std::vector<std::string> &selected, bool all,
                              const std::map<std::string, float> &probabilities, double seconds) {
    if (!all && selected.size() == 1)
        return {selected.front(), false};
    std::string best, global;
    float bestValue = -1, runnerUp = -1, globalValue = -1;
    for (const auto &[code, value] : probabilities) {
        if (!std::isfinite(value) || value < 0 || value > 1)
            return {};
        if (value > globalValue) {
            globalValue = value;
            global = code;
        }
        if (!all && std::find(selected.begin(), selected.end(), code) == selected.end())
            continue;
        if (value > bestValue) {
            runnerUp = bestValue;
            bestValue = value;
            best = code;
        } else
            runnerUp = std::max(runnerUp, value);
    }
    if (best.empty())
        return {};
    // These provisional thresholds withhold ambiguous or very short language guesses.
    return {best, best != global || bestValue < 0.60f || bestValue - runnerUp < 0.20f || seconds < 1.0};
}
} // namespace ptd
