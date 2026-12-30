#pragma once

#include <ctime>
#include <filesystem>
#include <string>
#include <string_view>

std::filesystem::path pathFromUtf8(std::string_view utf8);
std::string pathToUtf8(const std::filesystem::path& filePath);

std::filesystem::path getBinPath();
std::filesystem::path getBinDirectory();
std::filesystem::path getTempFilePath();

std::tm getLocalTime(const time_t& time);
std::string errorNumberToString(int errorNumber);
