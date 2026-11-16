#pragma once
#include <string>
#include <vector>

namespace tutorial
{
// Empty values mean the corresponding simulation has not supplied data yet.
struct TownState
{
    std::string atmosphere;
    std::string alignment;
    std::vector<std::string> rumors;
    bool rumorsKnown = false;
};
} // namespace tutorial
