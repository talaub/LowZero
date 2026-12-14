#include "LowUtilLogger.h"
#include <gtest/gtest.h>

class LodeTestEnvironment : public ::testing::Environment
{
  void SetUp() override
  {
    Low::Util::Log::initialize();
    setvbuf(stdout, nullptr, _IONBF, 0);
  }
};

static auto *const g_Environment =
    ::testing::AddGlobalTestEnvironment(new LodeTestEnvironment);