#pragma once
#include "platform/interfaces/desktop.h"

namespace ptd {
// The executable links exactly one native factory. Tests inject services directly.
struct PlatformFactory {
    static std::unique_ptr<IPlatformServices> create();
    static int runOverlay(int argc, char **argv);
};
} // namespace ptd
