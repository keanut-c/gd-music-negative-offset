#pragma once

#include <cstdint>
#include <string>

#include <fmod.hpp>

struct ConversionResult {
    bool ok = false;
    std::string outputPath;
    std::string message;
    FMOD_RESULT fmodCode = FMOD_OK;
};

class AudioConverter {
public:
    static std::string generateOutputPath(
        const std::string& inputPath,
        const std::string& prefix = "gd_delayed"
    ) noexcept;

    static ConversionResult convert(
        FMOD::System* system,
        const std::string& inputPath,
        const std::string& outputPath = "",
        uint64_t delayMs = 0
    ) noexcept;
};
