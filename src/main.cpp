
#include <Geode/Geode.hpp>
#include <Geode/modify/FMODAudioEngine.hpp>

#include <cstdint>
#include <filesystem>
#include <string>

#include "audio_utils.h"

using namespace geode::prelude;

int getAudioDelayMs() {
    return Mod::get()->getSettingValue<int64_t>("audio-delay-ms");
}

class $modify(MyFMODAudioEngine, FMODAudioEngine) {
    FMOD::Sound* preloadMusic(std::string path, bool noRelease, int musicID) {
        const int delayMs = getAudioDelayMs();

        const std::string fullPath =
            CCFileUtils::sharedFileUtils()->fullPathForFilename(
                path.c_str(), false
            );

        if (fullPath.empty()) {
            log::error("Failed to resolve music path '{}'", path);
            return nullptr;
        }

        const std::string tmpPath = AudioConverter::generateOutputPath(
            path,
            fmt::format("gd_delayed_{}", delayMs)
        );

        if (tmpPath.empty()) {
            log::error("Failed to build temporary output path for '{}'", path);
            return nullptr;
        }

        const std::filesystem::path tmpFullPath(tmpPath);
        std::error_code ec;

        const bool delayedExists =
            std::filesystem::exists(tmpFullPath, ec);

        if (ec) {
            log::error("Failed to check delayed file existence: {}", ec.message());
            return nullptr;
        }

        if (!delayedExists) {
            auto result = AudioConverter::convert(
                this->m_system,
                fullPath,
                tmpFullPath.string(),
                static_cast<uint64_t>(delayMs)
            );

            if (!result.ok) {
                if (result.fmodCode != FMOD_OK) {
                    log::error(
                        "Failed to convert delayed audio: {} (FMOD={})",
                        result.message,
                        static_cast<int>(result.fmodCode)
                    );
                } else {
                    log::error("Failed to convert delayed audio: {}", result.message);
                }

                return nullptr;
            }
        }

        return FMODAudioEngine::preloadMusic(
            tmpFullPath.string(),
            noRelease,
            musicID
        );
    }
};
