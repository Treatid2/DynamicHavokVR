#pragma once

#include <filesystem>
#include <string>
#include <string_view>

class Logger
{
public:
    static bool Initialize();
    static void Info(std::string_view message);
    static void Error(std::string_view message);

    [[nodiscard]] static const std::filesystem::path& Path();

private:
    static void Write(std::string_view level, std::string_view message);
};
