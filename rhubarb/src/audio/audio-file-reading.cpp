#include "audio-file-reading.h"

#include <fmt/format.h>

#include <exception>

#include "ogg-vorbis-file-reader.h"
#include "tools/platform-tools.h"
#include "tools/string-tools.h"
#include "wave-file-reader.h"

using std::runtime_error;
using std::string;
using std::filesystem::path;

std::unique_ptr<AudioClip> createAudioFileClip(path filePath) {
    try {
        const string extension = toLowerCase(pathToUtf8(filePath.extension()));
        if (extension == ".wav") {
            return std::make_unique<WaveFileReader>(filePath);
        }
        if (extension == ".ogg") {
            return std::make_unique<OggVorbisFileReader>(filePath);
        }
        throw runtime_error(
            fmt::format(
                "Unsupported file extension '{}'. Supported extensions are '.wav' and '.ogg'.",
                extension
            )
        );
    } catch (...) {
        std::throw_with_nested(
            runtime_error(fmt::format("Could not open sound file {}.", pathToUtf8(filePath)))
        );
    }
}
