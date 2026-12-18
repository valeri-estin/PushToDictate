#pragma once
#include <map>
#include <string>
#include <vector>
namespace ptd {
struct LanguageChoice {
    std::string code;
    bool uncertain = true;
};
LanguageChoice chooseLanguage(const std::vector<std::string> &selected, bool all,
                              const std::map<std::string, float> &probabilities, double seconds);
} // namespace ptd
