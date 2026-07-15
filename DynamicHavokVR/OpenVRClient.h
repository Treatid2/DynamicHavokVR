#pragma once

#include <string>

enum class VRReadStatus
{
    Success,
    ModuleNotLoaded,
    ExportNotFound,
    RuntimeNotInitialized,
    InterfaceUnavailable,
    PropertyUnavailable,
    InvalidFrequency
};

struct VRReadResult
{
    VRReadStatus status = VRReadStatus::InterfaceUnavailable;
    float frequencyHz = 0.0F;
    int runtimeError = 0;
    int propertyError = 0;
    std::string detail;

    [[nodiscard]] bool Succeeded() const
    {
        return status == VRReadStatus::Success;
    }
};

class OpenVRClient
{
public:
    [[nodiscard]] VRReadResult ReadDisplayFrequency() const;
};
