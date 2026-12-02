// SelfTest.h - automated check of every module (--test-modules)

#pragma once

#include <string>

namespace Fractal {

class Application;

// Returns the number of modules that failed to build or raised GL errors
int runModuleSelfTest(Application& app, const std::string& contactSheetPath);

} // namespace Fractal
