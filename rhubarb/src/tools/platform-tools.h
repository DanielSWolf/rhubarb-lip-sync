#pragma once

#include <ctime>
#include <filesystem>
#include <string>

std::filesystem::path getBinPath();
std::filesystem::path getBinDirectory();
std::filesystem::path getTempFilePath();

std::tm getLocalTime(const time_t& time);
std::string errorNumberToString(int errorNumber);
