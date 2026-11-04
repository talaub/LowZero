#pragma once

#include "LowUtilContainers.h"

namespace Lowder {
  namespace CrashHandler {
    // p_ProjectPath: project root, the same path Util::initialize gets
    void initialize(const Low::Util::String &p_ProjectPath);
    void shutdown();
  } // namespace CrashHandler
} // namespace Lowder
