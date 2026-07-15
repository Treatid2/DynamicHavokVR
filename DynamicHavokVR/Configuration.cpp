#include "pch.h"
#include "Configuration.h"

#include <algorithm>
#include <cwchar>
#include <filesystem>
#include <sstream>
#include <string>

namespace
{
    std::filesystem::path PluginDirectory()
    {
        static int moduleAnchor = 0;

        HMODULE module = nullptr;
        if (!GetModuleHandleExW(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                    GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                reinterpret_cast<LPCWSTR>(&moduleAnchor),
                &module))
        {
            return std::filesystem::current_path() /
                   L"Data" /
                   L"SKSE" /
                   L"Plugins";
        }

        std::wstring buffer(32768, L'\0');
        const DWORD length = GetModuleFileNameW(
            module,
            buffer.data(),
            static_cast<DWORD>(buffer.size()));

        if (length == 0 || length >= buffer.size())
        {
            return std::filesystem::current_path() /
                   L"Data" /
                   L"SKSE" /
                   L"Plugins";
        }

        buffer.resize(length);
        return std::filesystem::path(buffer).parent_path();
    }

    std::wstring ReadString(
        const std::filesystem::path& path,
        const wchar_t* section,
        const wchar_t* key,
        const wchar_t* defaultValue)
    {
        std::wstring buffer(256, L'\0');

        const DWORD length = GetPrivateProfileStringW(
            section,
            key,
            defaultValue,
            buffer.data(),
            static_cast<DWORD>(buffer.size()),
            path.c_str());

        buffer.resize(length);
        return buffer;
    }

    float ReadFloat(
        const std::filesystem::path& path,
        const wchar_t* section,
        const wchar_t* key,
        const float defaultValue)
    {
        wchar_t defaultBuffer[64]{};
        swprintf_s(defaultBuffer, 64, L"%.6f", defaultValue);

        const std::wstring value =
            ReadString(path, section, key, defaultBuffer);

        wchar_t* end = nullptr;
        const float parsed = std::wcstof(value.c_str(), &end);

        if (end == value.c_str())
        {
            return defaultValue;
        }

        return parsed;
    }

    bool ReadBool(
        const std::filesystem::path& path,
        const wchar_t* section,
        const wchar_t* key,
        const bool defaultValue)
    {
        return GetPrivateProfileIntW(
                   section,
                   key,
                   defaultValue ? 1 : 0,
                   path.c_str()) != 0;
    }
}

Configuration Configuration::Load()
{
    Configuration configuration;
    configuration.iniPath =
        PluginDirectory() / L"DynamicHavokVR.ini";

    configuration.enabled = ReadBool(
        configuration.iniPath,
        L"Runtime",
        L"Enabled",
        configuration.enabled);

    configuration.initialRetryMinutes =
        std::max<std::uint32_t>(
            1,
            GetPrivateProfileIntW(
                L"Runtime",
                L"InitialRetryMinutes",
                configuration.initialRetryMinutes,
                configuration.iniPath.c_str()));

    configuration.pollIntervalMinutes =
        std::max<std::uint32_t>(
            1,
            GetPrivateProfileIntW(
                L"Runtime",
                L"PollIntervalMinutes",
                configuration.pollIntervalMinutes,
                configuration.iniPath.c_str()));

    configuration.refreshChangeToleranceHz =
        std::clamp(
            ReadFloat(
                configuration.iniPath,
                L"Runtime",
                L"RefreshChangeToleranceHz",
                configuration.refreshChangeToleranceHz),
            0.01F,
            10.0F);

    configuration.minimumRefreshHz =
        std::clamp(
            ReadFloat(
                configuration.iniPath,
                L"Runtime",
                L"MinimumRefreshHz",
                configuration.minimumRefreshHz),
            1.0F,
            1000.0F);

    configuration.maximumRefreshHz =
        std::clamp(
            ReadFloat(
                configuration.iniPath,
                L"Runtime",
                L"MaximumRefreshHz",
                configuration.maximumRefreshHz),
            configuration.minimumRefreshHz,
            1000.0F);

    configuration.refreshRateOverrideHz =
        std::max(
            0.0F,
            ReadFloat(
                configuration.iniPath,
                L"Runtime",
                L"RefreshRateOverrideHz",
                configuration.refreshRateOverrideHz));

    configuration.maxTimeMultiplier =
        std::clamp(
            ReadFloat(
                configuration.iniPath,
                L"Havok",
                L"MaxTimeMultiplier",
                configuration.maxTimeMultiplier),
            0.01F,
            10.0F);

    configuration.complexTimeMultiplier =
        std::clamp(
            ReadFloat(
                configuration.iniPath,
                L"Havok",
                L"MaxTimeComplexMultiplier",
                configuration.complexTimeMultiplier),
            0.01F,
            10.0F);

    const std::wstring mode =
        ReadString(
            configuration.iniPath,
            L"Havok",
            L"PhysicsStepsMode",
            L"Preserve");

    configuration.physicsStepsMode =
        _wcsicmp(mode.c_str(), L"Fixed") == 0
            ? PhysicsStepsMode::Fixed
            : PhysicsStepsMode::Preserve;

    configuration.fixedPhysicsSteps =
        std::clamp<std::uint32_t>(
            GetPrivateProfileIntW(
                L"Havok",
                L"uMaxNumPhysicsStepsPerUpdate",
                configuration.fixedPhysicsSteps,
                configuration.iniPath.c_str()),
            1,
            16);

    return configuration;
}

std::string Configuration::Describe() const
{
    std::ostringstream stream;
    stream
        << "Configuration: enabled="
        << (enabled ? "true" : "false")
        << ", initial retry="
        << initialRetryMinutes
        << " minute(s), poll interval="
        << pollIntervalMinutes
        << " minute(s), tolerance="
        << refreshChangeToleranceHz
        << " Hz, accepted range="
        << minimumRefreshHz
        << '-'
        << maximumRefreshHz
        << " Hz, override="
        << refreshRateOverrideHz
        << " Hz, fMaxTime multiplier="
        << maxTimeMultiplier
        << ", fMaxTimeComplex multiplier="
        << complexTimeMultiplier
        << ", physics steps mode="
        << (physicsStepsMode == PhysicsStepsMode::Preserve
                ? "Preserve"
                : "Fixed");

    if (physicsStepsMode == PhysicsStepsMode::Fixed)
    {
        stream
            << ", uMaxNumPhysicsStepsPerUpdate="
            << fixedPhysicsSteps;
    }

    return stream.str();
}
