#include "platform-tools.h"

#include <fmt/format.h>
#include <whereami.h>

#include <boost/uuid/uuid.hpp>
#include <boost/uuid/uuid_generators.hpp>
#include <boost/uuid/uuid_io.hpp>
#include <exception>
#include <filesystem>

#include "file-tools.h"
#include "tools.h"

using std::string;
using std::filesystem::path;

path pathFromUtf8(std::string_view utf8) {
    return path(std::u8string(utf8.begin(), utf8.end()));
}

string pathToUtf8(const path& filePath) {
    const auto utf8 = filePath.u8string();
    return string(reinterpret_cast<const char*>(utf8.data()), utf8.size());
}

path _getBinPath() {
    try {
        // Determine path length
        const int pathLength = wai_getExecutablePath(nullptr, 0, nullptr);
        if (pathLength == -1) {
            throw std::runtime_error("Error determining path length.");
        }

        // Get path
        // Note: According to documentation, pathLength does *not* include the trailing zero.
        // Actually, it does.
        // In case there are situations where it doesn't, we allocate one character more.
        std::vector<char> buffer(pathLength + 1);
        if (wai_getExecutablePath(buffer.data(), static_cast<int>(buffer.size()), nullptr) == -1) {
            throw std::runtime_error("Error reading path.");
        }
        buffer[pathLength] = 0;

        // Convert to std::filesystem::path
        const string pathString(buffer.data());
        return path(std::filesystem::canonical(pathString).make_preferred());
    } catch (...) {
        std::throw_with_nested(std::runtime_error("Could not determine path of bin directory."));
    }
}

// Returns the path of the Rhubarb executable binary.
path getBinPath() {
    static const path result = _getBinPath();
    return result;
}

path _getBinDirectory() {
    path binPath = getBinPath();
    path binDirectory = binPath.parent_path();

    // Perform sanity checks on bin directory
    path testPath = binDirectory / "res" / "sphinx" / "cmudict-en-us.dict";
    if (!std::filesystem::exists(testPath)) {
        throw std::runtime_error(
            fmt::format(
                "Found Rhubarb executable at {}, but could not find resource file {}.",
                pathToUtf8(binPath),
                pathToUtf8(testPath)
            )
        );
    }
    try {
        throwIfNotReadable(testPath);
    } catch (...) {
        throw std::runtime_error(
            fmt::format(
                "Cannot read resource file {}. Please check file permissions.", pathToUtf8(testPath)
            )
        );
    }

    return binDirectory;
}

// Returns the directory containing the Rhubarb executable binary.
path getBinDirectory() {
    static const path result = _getBinDirectory();
    return result;
}

path getTempFilePath() {
    const path tempDirectory = std::filesystem::temp_directory_path();
    static boost::uuids::random_generator generateUuid;
    const string fileName = to_string(generateUuid());
    return tempDirectory / fileName;
}

std::tm getLocalTime(const time_t& time) {
    tm timeInfo{};
#if (__unix || __linux || __APPLE__)
    localtime_r(&time, &timeInfo);
#else
    localtime_s(&timeInfo, &time);
#endif
    return timeInfo;
}

std::string errorNumberToString(int errorNumber) {
    char message[256];
#if (__unix || __linux || __APPLE__)
    strerror_r(errorNumber, message, sizeof message);
#else
    strerror_s(message, sizeof message, errorNumber);
#endif
    return message;
}
