#include <Geode/loader/Log.hpp>
#include <Geode/Geode.hpp>
#include <string>
#include <filesystem>
#include <ctime>
#include <stdexcept>

#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"


using namespace geode::prelude;
namespace fs = std::filesystem;


/**
* RAII wrapper for ma_decoder
*/
class AudioDecoder {
private:
    ma_decoder decoder_;
    bool initialized_ = false;

public:
    AudioDecoder() = default;

    ~AudioDecoder() {
        if (initialized_) {
            ma_decoder_uninit(&decoder_);
        }
    }

    // Delete copy operations
    AudioDecoder(const AudioDecoder&) = delete;
    AudioDecoder& operator=(const AudioDecoder&) = delete;

    // Allow move operations
    AudioDecoder(AudioDecoder&& other) noexcept
        : decoder_(other.decoder_), initialized_(other.initialized_) {
        other.initialized_ = false;
    }

    AudioDecoder& operator=(AudioDecoder&& other) noexcept {
        if (this != &other) {
            if (initialized_) {
                ma_decoder_uninit(&decoder_);
            }
            decoder_ = other.decoder_;
            initialized_ = other.initialized_;
            other.initialized_ = false;
        }
        return *this;
    }

    /**
    * Initialize decoder from file
    */
    bool init(const std::string& filename) {
        if (initialized_) {
            ma_decoder_uninit(&decoder_);
            initialized_ = false;
        }

        ma_result result = ma_decoder_init_file(filename.c_str(), nullptr, &decoder_);
        if (result != MA_SUCCESS) {
            log::error("Failed to initialize decoder: {}", static_cast<int>(result));
            return false;
        }

        initialized_ = true;
        return true;
    }

    ma_decoder* get() { return &decoder_; }
    const ma_decoder* get() const { return &decoder_; }
    bool isInitialized() const { return initialized_; }
};

/**
* RAII wrapper for ma_encoder
*/
class AudioEncoder {
private:
    ma_encoder encoder_;
    bool initialized_ = false;

public:
    AudioEncoder() = default;

    ~AudioEncoder() {
        if (initialized_) {
            ma_encoder_uninit(&encoder_);
        }
    }

    // Delete copy operations
    AudioEncoder(const AudioEncoder&) = delete;
    AudioEncoder& operator=(const AudioEncoder&) = delete;

    // Allow move operations
    AudioEncoder(AudioEncoder&& other) noexcept
        : encoder_(other.encoder_), initialized_(other.initialized_) {
        other.initialized_ = false;
    }

    AudioEncoder& operator=(AudioEncoder&& other) noexcept {
        if (this != &other) {
            if (initialized_) {
                ma_encoder_uninit(&encoder_);
            }
            encoder_ = other.encoder_;
            initialized_ = other.initialized_;
            other.initialized_ = false;
        }
        return *this;
    }

    /**
    * Initialize encoder for WAV output
    */
    bool init(
        const std::string& filename,
        ma_format format,
        ma_uint32 channels,
        ma_uint32 sampleRate
    ) {
        if (initialized_) {
            ma_encoder_uninit(&encoder_);
            initialized_ = false;
        }

        ma_encoder_config config = ma_encoder_config_init(
            ma_encoding_format_wav, format, channels, sampleRate);

        ma_result result = ma_encoder_init_file(filename.c_str(), &config, &encoder_);
        if (result != MA_SUCCESS) {
            log::error("Failed to initialize encoder: {}", static_cast<int>(result));
            return false;
        }

        initialized_ = true;
        return true;
    }

    ma_encoder* get() { return &encoder_; }
    const ma_encoder* get() const { return &encoder_; }
    bool isInitialized() const { return initialized_; }
};

/**
* Audio conversion class
*/
class AudioConverter {
private:
    static constexpr size_t BUFFER_SIZE = 4096;

    // Generate a unique random session ID that stays the same for the whole runtime
    static std::string getSessionId() {
        static std::string sessionId = []() {
            // Create a random string of 16 hex characters
            std::string chars = "0123456789abcdef";
            std::string result;
            result.reserve(16);
            srand(static_cast<unsigned int>(time(nullptr))); // Seed once at startup

            for (int i = 0; i < 16; ++i) {
                result.push_back(chars[rand() % chars.size()]);
            }
            return result;
        }();
        return sessionId;
    }

public:
    /**
    * Generate output directory based on some parameters and sessionId
    */
    static fs::path getOutputDirectory(const std::string& prefix = "gd_delayed") {
        std::string sessionId = getSessionId();
        auto outDir = fs::temp_directory_path() / fmt::format("{}_{}", prefix, sessionId);
        if (!fs::exists(outDir)) {
            fs::create_directories(outDir);
        }
        return outDir;
    }

    /**
    * Generate an output file path for a given input audio file and prefix.
    * The function places the file into a session-based temporary directory.
    * The output is always a .wav file and maintains the original stem of the input name.
    *
    * @param inputPath Path to the input audio file.
    * @param prefix Optional subdirectory or filename prefix (default: "gd_delayed").
    * @return The full path to the output .wav file.
    */
    static std::string generateOutputPath(
        const std::string& inputPath,
        const std::string& prefix = "gd_delayed"
    ) {
        fs::path input(inputPath);
        fs::path outDir = getOutputDirectory(prefix);

        // Create output path
        std::string stem = input.stem().string();
        fs::path outputPath = outDir / (stem + ".wav");

        return outputPath.string();
    }

    /**
    * Convert audio file to disk, optionally modifying it.
    *
    * @param inputPath Path to input audio file (MP3, OGG, etc.)
    * @param outputPath Optional output path. If empty, generates deterministic path
    * @param delayMs Length of audio silence (in milliseconds) to prepend at the start
    * @return Output file path on success, empty string on failure
    */
    static std::string convert(
        const std::string& inputPath,
        const std::string& outputPath = "",
        uint64_t delayMs = 0
    ) {
        // Verify input file exists
        if (!fs::exists(inputPath)) {
            throw std::runtime_error("Input file does not exist: " + inputPath);
        }

        // Generate output path if not provided
        std::string finalOutputPath = outputPath.empty()
            ? generateOutputPath(inputPath)
            : outputPath;

        log::info("Converting: {}", inputPath);
        log::info("Output to: {}", finalOutputPath);

        // Initialize decoder
        AudioDecoder decoder;
        if (!decoder.init(inputPath)) {
            throw std::runtime_error("Failed to initialize decoder for: " + inputPath);
        }

        // Get audio format from decoder
        ma_format format = decoder.get()->outputFormat;
        ma_uint32 channels = decoder.get()->outputChannels;
        ma_uint32 sampleRate = decoder.get()->outputSampleRate;
        log::info("Input format: Format={}, Channels={}, SampleRate={}Hz", static_cast<int>(format), channels, sampleRate);

        // Initialize encoder
        AudioEncoder encoder;
        if (!encoder.init(finalOutputPath, format, channels, sampleRate)) {
            throw std::runtime_error("Failed to initialize encoder for: " + finalOutputPath);
        }

        // Calculate number of silence frames needed
        if (delayMs > 10000) {
            log::error("delayMs={} exceeds maximum allowed (10000 ms)", delayMs);
            throw std::invalid_argument("delayMs is too large (maximum is 10000 ms)");
        }
        ma_uint64 silenceFrames = static_cast<ma_uint64>(delayMs * sampleRate) / 1000;
        size_t bytesPerSample = ma_get_bytes_per_sample(format);
        size_t bytesPerFrame = bytesPerSample * channels;

        // Write chunks of silence
        std::vector<ma_uint8> silenceBuffer;
        const size_t maxFramesPerChunk = BUFFER_SIZE / std::max<size_t>(1, bytesPerFrame);
        ma_uint64 framesToWrite = silenceFrames;
        silenceBuffer.resize(maxFramesPerChunk * bytesPerFrame, 0);

        while (framesToWrite > 0) {
            ma_uint64 chunkFrames = std::min<ma_uint64>(framesToWrite, maxFramesPerChunk);
            ma_uint64 framesWritten = 0;
            ma_result writeResult = ma_encoder_write_pcm_frames(
                encoder.get(),
                silenceBuffer.data(),
                chunkFrames,
                &framesWritten
            );
            if (writeResult != MA_SUCCESS) {
                log::error("Write silence to wav encoder result={}", static_cast<int>(writeResult));
                throw std::runtime_error("Failed to write silence frames to encoder");
            }
            if (framesWritten != chunkFrames) {
                throw std::runtime_error("Failed to write all silence frames to encoder");
            }
            if (framesWritten > framesToWrite) {
                log::error(
                    "Attempted to write more silence frames ({}) than expected remaining ({}): wrote {}, expected at most {}.",
                    framesWritten, framesToWrite, framesWritten, framesToWrite
                );
                throw std::runtime_error("Encoder wrote more silence frames than expected");
            }
            framesToWrite -= framesWritten;
        }
        log::info("Prepended {}ms ({}) of silence", delayMs, silenceFrames);

        // Decode and encode audio data as usual
        std::vector<ma_uint8> buffer(BUFFER_SIZE);
        ma_uint64 totalFramesRead = 0;

        while (true) {
            ma_uint64 framesRead;
            ma_result readResult = ma_decoder_read_pcm_frames(
                decoder.get(),
                buffer.data(),
                BUFFER_SIZE / ma_get_bytes_per_frame(format, channels),
                &framesRead
            );
            if (readResult != MA_SUCCESS && readResult != MA_AT_END) {
                log::error("Read from decoder result={}", static_cast<int>(readResult));
                throw std::runtime_error("Failed to read frames from decoder");
            }

            if (framesRead == 0) {
                break;
            }

            totalFramesRead += framesRead;

            ma_uint64 framesWritten;
            ma_result writeResult = ma_encoder_write_pcm_frames(
                encoder.get(),
                buffer.data(),
                framesRead,
                &framesWritten
            );
            if (writeResult != MA_SUCCESS) {
                log::error("Write to wav encoder result={}", static_cast<int>(writeResult));
                throw std::runtime_error("Failed to write WAV frames to encoder");
            }

            if (framesWritten != framesRead) {
                throw std::runtime_error("Failed to write all frames to encoder");
            }
        }

        double durationSeconds = static_cast<double>(totalFramesRead + (delayMs * sampleRate / 1000.0)) / sampleRate;
        log::info("Conversion complete!");
        log::info("Total frames: {} (incl. silence)", totalFramesRead + static_cast<ma_uint64>((delayMs * sampleRate) / 1000));
        log::info("Duration: {:.2f} seconds", durationSeconds);

        return finalOutputPath;
    }

    /**
    * Get information about current session temp directory
    */
    static std::string getSessionInfo() {
        return "Session temp directory: " + getOutputDirectory().string();
    }
};
