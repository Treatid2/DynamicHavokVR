#include "pch.h"
#include "Logger.h"

#include <ShlObj.h>

#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <mutex>
#include <sstream>

#pragma comment(lib, "Shell32.lib")
#pragma comment(lib, "Ole32.lib")

namespace
{
    std::filesystem::path g_logPath;
    std::mutex g_logMutex;

    std::filesystem::path ResolveLogPath()
    {
        PWSTR documents = nullptr;

        if (SUCCEEDED(SHGetKnownFolderPath(
                FOLDERID_Documents,
                KF_FLAG_DEFAULT,
                nullptr,
                &documents)) &&
            documents != nullptr)
        {
            std::filesystem::path path(documents);
            CoTaskMemFree(documents);

            path /= L"My Games";
            path /= L"Skyrim VR";
            path /= L"SKSE";
            path /= L"DynamicHavokVR.log";
            return path;
        }

        return std::filesystem::current_path() /
               L"Data" /
               L"SKSE" /
               L"Plugins" /
               L"DynamicHavokVR.log";
    }

    std::string Timestamp()
    {
        const auto now = std::chrono::system_clock::now();
        const std::time_t time = std::chrono::system_clock::to_time_t(now);

        std::tm local{};
        localtime_s(&local, &time);

        std::ostringstream stream;
        stream << std::put_time(&local, "%Y-%m-%d %H:%M:%S");
        return stream.str();
    }
}

bool Logger::Initialize()
{
    std::lock_guard lock(g_logMutex);

    g_logPath = ResolveLogPath();

    std::error_code error;
    std::filesystem::create_directories(g_logPath.parent_path(), error);

    std::ofstream log(g_logPath, std::ios::trunc);
    if (!log.is_open())
    {
        return false;
    }

    log << Timestamp() << " [INFO] DynamicHavokVR log started.\n";
    return true;
}

void Logger::Info(const std::string_view message)
{
    Write("INFO", message);
}

void Logger::Error(const std::string_view message)
{
    Write("ERROR", message);
}

const std::filesystem::path& Logger::Path()
{
    return g_logPath;
}

void Logger::Write(
    const std::string_view level,
    const std::string_view message)
{
    std::lock_guard lock(g_logMutex);

    if (g_logPath.empty())
    {
        g_logPath = ResolveLogPath();
    }

    std::error_code error;
    std::filesystem::create_directories(g_logPath.parent_path(), error);

    std::ofstream log(g_logPath, std::ios::app);
    if (log.is_open())
    {
        log << Timestamp()
            << " ["
            << level
            << "] "
            << message
            << '\n';
    }

    const std::string debug =
        "[DynamicHavokVR] [" +
        std::string(level) +
        "] " +
        std::string(message) +
        "\n";

    OutputDebugStringA(debug.c_str());
}
