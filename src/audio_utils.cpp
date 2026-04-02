#include "audio_utils.h"

#include <Geode/loader/Log.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <limits>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include <fmod_errors.h>

#define DR_WAV_IMPLEMENTATION
#include "dr_wav.h"

namespace fs = std::filesystem;
using namespace geode::prelude;

namespace {

constexpr uint64_t kMaxDelayMs = 1001;
constexpr size_t kReadBufferSize = 1024 * 1024; // ~6s of 44.1kHz 2ch 16-bit audio

ConversionResult makeError(std::string message, FMOD_RESULT fmodCode = FMOD_OK) {
    ConversionResult result;
    result.ok = false;
    result.message = std::move(message);
    result.fmodCode = fmodCode;
    return result;
}

ConversionResult makeSuccess(std::string outputPath) {
    ConversionResult result;
    result.ok = true;
    result.outputPath = std::move(outputPath);
    return result;
}

ConversionResult makeFsError(std::string_view where, const std::error_code& ec) {
    return makeError(fmt::format("{}: {}", where, ec.message()));
}

ConversionResult makeFmodError(std::string_view where, FMOD_RESULT code) {
    return makeError(fmt::format("{}: {}", where, FMOD_ErrorString(code)), code);
}

class ScopedSound final {
public:
    ScopedSound() = default;
    ~ScopedSound() {
        if (m_sound != nullptr) {
            m_sound->release();
        }
    }

    FMOD::Sound** outPtr() {
        return &m_sound;
    }

    FMOD::Sound* get() const {
        return m_sound;
    }

private:
    FMOD::Sound* m_sound = nullptr;
};

class ScopedWavWriter final {
public:
    ScopedWavWriter() = default;
    ~ScopedWavWriter() {
        if (m_initialized) {
            drwav_uninit(&m_wav);
        }
    }

    bool init(const std::string& outputPath, uint32_t channels, uint32_t sampleRate) {
        drwav_data_format format {};
        format.container = drwav_container_riff;
        format.format = DR_WAVE_FORMAT_PCM;
        format.channels = channels;
        format.sampleRate = sampleRate;
        format.bitsPerSample = 16;

        if (!drwav_init_file_write(&m_wav, outputPath.c_str(), &format, nullptr)) {
            return false;
        }

        m_initialized = true;
        return true;
    }

    bool writeFrames(const std::vector<int16_t>& pcmFrames, uint64_t frameCount) {
        if (!m_initialized) {
            return false;
        }
        if (frameCount == 0) {
            return true;
        }

        const auto written = drwav_write_pcm_frames(&m_wav, frameCount, pcmFrames.data());
        return written == frameCount;
    }

private:
    drwav m_wav {};
    bool m_initialized = false;
};

/**
 * @brief Returns a persistent random session ID for the current process.
 *
 * Generates a 16-character hexadecimal string the first time it is called and
 * returns the same value for subsequent calls. The ID is generated using
 * std::rand seeded with the current time.
 *
 * @return A randomly generated 16-character session ID, unique per process invocation.
 */
std::string getSessionId() {
    static std::string sessionId = [] {
        static constexpr char kHex[] = "0123456789abcdef";
        std::string id;
        id.reserve(16);

        std::srand(static_cast<unsigned int>(std::time(nullptr)));
        for (int i = 0; i < 16; ++i) {
            id.push_back(kHex[std::rand() % 16]);
        }

        return id;
    }();
    return sessionId;
}

fs::path getOutputDirectory(const std::string& prefix, std::error_code& ec) {
    const fs::path tempDir = fs::temp_directory_path(ec);
    if (ec) {
        return {};
    }

    const fs::path outDir = tempDir / (prefix + "_" + getSessionId());
    const bool exists = fs::exists(outDir, ec);
    if (ec) {
        return {};
    }
    if (!exists) {
        fs::create_directories(outDir, ec);
        if (ec) {
            return {};
        }
    }
    return outDir;
}

bool getBytesPerFrame(FMOD_SOUND_FORMAT format, int channels, size_t& bytesPerFrame) {
    if (channels <= 0) {
        return false;
    }

    size_t bytesPerSample = 0;
    switch (format) {
        case FMOD_SOUND_FORMAT_PCM8: bytesPerSample = 1; break;
        case FMOD_SOUND_FORMAT_PCM16: bytesPerSample = 2; break;
        case FMOD_SOUND_FORMAT_PCM24: bytesPerSample = 3; break;
        case FMOD_SOUND_FORMAT_PCM32: bytesPerSample = 4; break;
        case FMOD_SOUND_FORMAT_PCMFLOAT: bytesPerSample = 4; break;
        default: return false;
    }

    bytesPerFrame = bytesPerSample * static_cast<size_t>(channels);
    return true;
}

const char* soundTypeName(FMOD_SOUND_TYPE type) {
    switch (type) {
        case FMOD_SOUND_TYPE_UNKNOWN: return "unknown";
        case FMOD_SOUND_TYPE_AIFF: return "aiff";
        case FMOD_SOUND_TYPE_ASF: return "asf";
        case FMOD_SOUND_TYPE_DLS: return "dls";
        case FMOD_SOUND_TYPE_FLAC: return "flac";
        case FMOD_SOUND_TYPE_FSB: return "fsb";
        case FMOD_SOUND_TYPE_IT: return "it";
        case FMOD_SOUND_TYPE_MIDI: return "midi";
        case FMOD_SOUND_TYPE_MOD: return "mod";
        case FMOD_SOUND_TYPE_MPEG: return "mpeg";
        case FMOD_SOUND_TYPE_OGGVORBIS: return "oggvorbis";
        case FMOD_SOUND_TYPE_PLAYLIST: return "playlist";
        case FMOD_SOUND_TYPE_RAW: return "raw";
        case FMOD_SOUND_TYPE_S3M: return "s3m";
        case FMOD_SOUND_TYPE_USER: return "user";
        case FMOD_SOUND_TYPE_WAV: return "wav";
        case FMOD_SOUND_TYPE_XM: return "xm";
        case FMOD_SOUND_TYPE_XMA: return "xma";
        case FMOD_SOUND_TYPE_AUDIOQUEUE: return "audioqueue";
        case FMOD_SOUND_TYPE_AT9: return "at9";
        case FMOD_SOUND_TYPE_VORBIS: return "vorbis";
        case FMOD_SOUND_TYPE_MEDIA_FOUNDATION: return "media_foundation";
        case FMOD_SOUND_TYPE_MEDIACODEC: return "mediacodec";
        case FMOD_SOUND_TYPE_FADPCM: return "fadpcm";
        case FMOD_SOUND_TYPE_OPUS: return "opus";
        default: return "other";
    }
}

const char* soundFormatName(FMOD_SOUND_FORMAT format) {
    switch (format) {
        case FMOD_SOUND_FORMAT_NONE: return "none";
        case FMOD_SOUND_FORMAT_PCM8: return "pcm8";
        case FMOD_SOUND_FORMAT_PCM16: return "pcm16";
        case FMOD_SOUND_FORMAT_PCM24: return "pcm24";
        case FMOD_SOUND_FORMAT_PCM32: return "pcm32";
        case FMOD_SOUND_FORMAT_PCMFLOAT: return "pcmfloat";
        case FMOD_SOUND_FORMAT_BITSTREAM: return "bitstream";
        default: return "other";
    }
}

int16_t floatToPcm16(float sample) {
    const float clamped = std::clamp(sample, -1.0f, 1.0f);
    const int32_t scaled = static_cast<int32_t>(std::lrintf(clamped * 32767.0f));
    return static_cast<int16_t>(std::clamp(scaled, -32768, 32767));
}

bool convertToPcm16(
    const uint8_t* input,
    size_t frameCount,
    int channels,
    FMOD_SOUND_FORMAT format,
    std::vector<int16_t>& output
) {
    const size_t sampleCount = frameCount * static_cast<size_t>(channels);
    output.resize(sampleCount);

    switch (format) {
        case FMOD_SOUND_FORMAT_PCM8: {
            for (size_t i = 0; i < sampleCount; ++i) {
                const int32_t centered = static_cast<int32_t>(input[i]) - 128;
                output[i] = static_cast<int16_t>(centered << 8);
            }
            return true;
        }

        case FMOD_SOUND_FORMAT_PCM16: {
            std::memcpy(output.data(), input, sampleCount * sizeof(int16_t));
            return true;
        }

        case FMOD_SOUND_FORMAT_PCM24: {
            for (size_t i = 0; i < sampleCount; ++i) {
                const uint8_t* p = input + (i * 3);
                int32_t sample = (static_cast<int32_t>(p[0]) << 0) |
                    (static_cast<int32_t>(p[1]) << 8) |
                    (static_cast<int32_t>(p[2]) << 16);
                if ((sample & 0x00800000) != 0) {
                    sample |= ~0x00FFFFFF;
                }
                output[i] = static_cast<int16_t>(sample >> 8);
            }
            return true;
        }

        case FMOD_SOUND_FORMAT_PCM32: {
            for (size_t i = 0; i < sampleCount; ++i) {
                int32_t sample = 0;
                std::memcpy(&sample, input + (i * 4), sizeof(int32_t));
                output[i] = static_cast<int16_t>(sample >> 16);
            }
            return true;
        }

        case FMOD_SOUND_FORMAT_PCMFLOAT: {
            for (size_t i = 0; i < sampleCount; ++i) {
                float sample = 0.0f;
                std::memcpy(&sample, input + (i * 4), sizeof(float));
                output[i] = floatToPcm16(sample);
            }
            return true;
        }

        default:
            return false;
    }
}

ConversionResult writeDecodedSoundToWav(
    FMOD::Sound* sound,
    const std::string& outputPath,
    uint64_t delayMs,
    FMOD_SOUND_FORMAT soundFormat,
    int channels,
    uint32_t sampleRate,
    size_t bytesPerFrame
) {
    if (sound == nullptr) {
        return makeError("Internal error: sound is null");
    }

    // Prepare reader and writer
    FMOD_RESULT fmodResult = sound->seekData(0);
    if (fmodResult != FMOD_OK) {
        return makeFmodError("FMOD seekData(0) failed", fmodResult);
    }

    ScopedWavWriter writer;
    if (!writer.init(
        outputPath,
        static_cast<uint32_t>(channels),
        sampleRate
    )) {
        return makeError("Failed to initialize WAV writer");
    }

    // Write silence frames to the output WAV file
    const uint64_t silenceFrames = (delayMs * sampleRate) / 1000;
    if (silenceFrames > 0) {
        const size_t channelCount = static_cast<size_t>(channels);
        if (silenceFrames > (std::numeric_limits<size_t>::max() / channelCount)) {
            return makeError("Silence buffer is too large");
        }

        std::vector<int16_t> silenceSamples(silenceFrames * channelCount, 0);
        if (!writer.writeFrames(silenceSamples, silenceFrames)) {
            return makeError("Failed to write silence into WAV output");
        }
    }

    // Read and convert audio data by chunks
    std::vector<uint8_t> readBuffer(kReadBufferSize);
    std::vector<int16_t> pcm16Buffer;
    while (true) {
        unsigned int bytesRead = 0;
        fmodResult = sound->readData(
            readBuffer.data(),
            static_cast<unsigned int>(readBuffer.size()),
            &bytesRead
        );

        if (fmodResult != FMOD_OK && fmodResult != FMOD_ERR_FILE_EOF) {
            return makeFmodError("FMOD readData failed", fmodResult);
        }
        if (bytesRead == 0) {
            break;
        }

        const size_t alignedBytes = bytesRead - (bytesRead % bytesPerFrame);
        if (alignedBytes == 0) {
            return makeError("FMOD readData returned non-frame-aligned data");
        }

        const size_t frameCount = alignedBytes / bytesPerFrame;
        if (!convertToPcm16(
            readBuffer.data(),
            frameCount,
            channels,
            soundFormat,
            pcm16Buffer
        )) {
            return makeError("Failed to convert decoded data to PCM16");
        }

        if (!writer.writeFrames(pcm16Buffer, static_cast<uint64_t>(frameCount))) {
            return makeError("Failed to write PCM frames into WAV output");
        }

        if (fmodResult == FMOD_ERR_FILE_EOF) {
            break;
        }
    }

    return makeSuccess(outputPath);
}

} // namespace


std::string AudioConverter::generateOutputPath(
    const std::string& inputPath,
    const std::string& prefix
) noexcept {
    try {
        std::error_code ec;
        const fs::path outDir = getOutputDirectory(prefix, ec);
        if (ec) {
            log::error("Failed to resolve output directory: {}", ec.message());
            return {};
        }

        fs::path input(inputPath);
        std::string stem = input.stem().string();
        if (stem.empty()) {
            stem = "audio";
        }

        return (outDir / (stem + ".wav")).string();
    } catch (...) {
        log::error("Failed to generate output path due to unexpected exception");
        return {};
    }
}

ConversionResult AudioConverter::convert(
    FMOD::System* system,
    const std::string& inputPath,
    const std::string& outputPath,
    uint64_t delayMs
) noexcept {
    try {
        if (system == nullptr) {
            return makeError("FMOD system is null");
        }

        if (delayMs > kMaxDelayMs) {
            return makeError(fmt::format("delayMs={} exceeds maximum {}ms", delayMs, kMaxDelayMs));
        }

        std::error_code ec;
        const bool inputExists = fs::exists(inputPath, ec);
        if (ec) {
            return makeFsError("Failed to verify input path", ec);
        }
        if (!inputExists) {
            return makeError("Input file does not exist: " + inputPath);
        }

        std::string finalOutputPath = outputPath.empty() ? generateOutputPath(inputPath) : outputPath;
        if (finalOutputPath.empty()) {
            return makeError("Could not build output path");
        }

        const fs::path finalPath(finalOutputPath);
        if (!finalPath.parent_path().empty()) {
            fs::create_directories(finalPath.parent_path(), ec);
            if (ec) {
                return makeFsError("Failed to create output directory", ec);
            }
        }

        ScopedSound sound;
        const FMOD_MODE decodeMode = FMOD_OPENONLY | FMOD_CREATESAMPLE;
        FMOD_RESULT fmodResult = system->createSound(
            inputPath.c_str(),
            decodeMode,
            nullptr,
            sound.outPtr()
        );
        if (fmodResult != FMOD_OK) {
            return makeFmodError("FMOD createSound failed", fmodResult);
        }

        FMOD_SOUND_TYPE soundType = FMOD_SOUND_TYPE_UNKNOWN;
        FMOD_SOUND_FORMAT soundFormat = FMOD_SOUND_FORMAT_NONE;
        int channels = 0;
        int bitsPerSample = 0;
        fmodResult = sound.get()->getFormat(&soundType, &soundFormat, &channels, &bitsPerSample);
        if (fmodResult != FMOD_OK) {
            return makeFmodError("FMOD getFormat failed", fmodResult);
        }
        log::info(
            "Input file '{}' type={} format={} channels={} bits={}",
            inputPath,
            soundTypeName(soundType),
            soundFormatName(soundFormat),
            channels,
            bitsPerSample
        );

        if (soundFormat == FMOD_SOUND_FORMAT_BITSTREAM || channels <= 0 || bitsPerSample <= 0) {
            return makeError(fmt::format(
                "Unsupported sound format={} channels={} bits={}",
                static_cast<int>(soundFormat),
                channels,
                bitsPerSample
            ));
        }

        float defaultFrequency = 0.0f;
        int ignoredPriority = 0;
        fmodResult = sound.get()->getDefaults(&defaultFrequency, &ignoredPriority);
        if (fmodResult != FMOD_OK) {
            return makeFmodError("FMOD getDefaults failed", fmodResult);
        }

        if (!(defaultFrequency > 0.0f)) {
            return makeError(fmt::format("Invalid sample rate {}", defaultFrequency));
        }

        const uint32_t sampleRate = static_cast<uint32_t>(defaultFrequency + 0.5f);
        size_t bytesPerFrame = 0;
        if (!getBytesPerFrame(soundFormat, channels, bytesPerFrame)) {
            return makeError(fmt::format(
                "Unsupported sound format for PCM16 conversion: {}",
                static_cast<int>(soundFormat)
            ));
        }

        log::info(
            "Converting to '{}' channels={} sampleRate={}Hz delay={}ms",
            finalOutputPath,
            channels,
            sampleRate,
            delayMs
        );
        auto writeResult = writeDecodedSoundToWav(
            sound.get(),
            finalOutputPath,
            delayMs,
            soundFormat,
            channels,
            sampleRate,
            bytesPerFrame
        );
        if (!writeResult.ok) {
            return writeResult;
        }

        return makeSuccess(finalOutputPath);
    } catch (const std::exception& e) {
        return makeError(std::string("Unexpected exception: ") + e.what());
    } catch (...) {
        return makeError("Unexpected non-standard exception");
    }
}
