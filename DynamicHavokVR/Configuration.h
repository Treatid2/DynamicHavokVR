#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

enum class PhysicsStepsMode
{
    Preserve,
    Fixed
};

struct Configuration
{
    bool enabled = true;

    std::uint32_t initialRetryMinutes = 1;
    std::uint32_t pollIntervalMinutes = 5;
    float refreshChangeToleranceHz = 0.25F;
    float minimumRefreshHz = 50.0F;
    float maximumRefreshHz = 240.0F;
    float refreshRateOverrideHz = 0.0F;

    float maxTimeMultiplier = 1.0F;
    float complexTimeMultiplier = 2.0F;

    PhysicsStepsMode physicsStepsMode = PhysicsStepsMode::Preserve;
    std::uint32_t fixedPhysicsSteps = 3;

    std::filesystem::path iniPath;

    [[nodiscard]] static Configuration Load();
    [[nodiscard]] std::string Describe() const;
};
