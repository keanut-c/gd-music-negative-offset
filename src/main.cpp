
#include <Geode/Geode.hpp>
#include <Geode/modify/FMODAudioEngine.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <string>

#include "audio_utils.h"

using namespace geode::prelude;

namespace {
    int g_audioDelayMs = 0;
}

class $modify(NegativeOffsetPlayLayer, PlayLayer) {
    void prepareMusic(bool dontWait) {
        if (!m_levelSettings) {
            PlayLayer::prepareMusic(dontWait);
            return;
        }

        const float originalOffset = m_levelSettings->m_songOffset;

        if (originalOffset >= -0.04.f) {
            PlayLayer::prepareMusic(dontWait);
            return;
        }

        const int delayMs = static_cast<int>(
            std::ceil(-originalOffset * 1000.f)
        );

        if (delayMs <= 0) {
            PlayLayer::prepareMusic(dontWait);
            return;
        }

        const int previousDelay = g_audioDelayMs;

        g_audioDelayMs = delayMs;
        m_levelSettings->m_songOffset = -2.f * originalOffset;

        PlayLayer::prepareMusic(dontWait);

        m_levelSettings->m_songOffset = originalOffset;
        g_audioDelayMs = previousDelay;
    }
};

class $modify(MyFMODAudioEngine, FMODAudioEngine) {
    FMOD::Sound* preloadMusic(
        std::string path,
        bool noRelease,
        int musicID
    ) {
        if (g_audioDelayMs <= 0) {
            return FMODAudioEngine::preloadMusic(
                path, noRelease, musicID
            );
        }

        const std::string fullPath =
            CCFileUtils::sharedFileUtils()->fullPathForFilename(
                path.c_str(), false
            );

        if (fullPath.empty()) {
            log::error("Failed to resolve music path '{}'", path);
            return FMODAudioEngine::preloadMusic(
                path, noRelease, musicID
            );
        }

        const std::string tmpPath = AudioConverter::generateOutputPath(
            path,
            fmt::format("gd_delayed_{}", g_audioDelayMs)
        );

        if (tmpPath.empty()) {
            log::error("Failed to generate padded music path");
            return FMODAudioEngine::preloadMusic(
                path, noRelease, musicID
            );
        }

        const std::filesystem::path tmpFullPath(tmpPath);
        std::error_code ec;

        const bool paddedExists =
            std::filesystem::exists(tmpFullPath, ec);

        if (ec) {
            log::error("Failed to check padded music file: {}", ec.message());
            return FMODAudioEngine::preloadMusic(
                path, noRelease, musicID
            );
        }

        if (!paddedExists) {
            auto result = AudioConverter::convert(
                this->m_system,
                fullPath,
                tmpFullPath.string(),
                static_cast<uint64_t>(g_audioDelayMs)
            );

           
        if (!result.ok) {
            log::error(
                "Failed to pad level music: {}",
                result.message
            );

            return FMODAudioEngine::preloadMusic(
                path,
                noRelease,
                musicID
            );
        }
    }

    return FMODAudioEngine::preloadMusic(
        tmpFullPath.string(),
        noRelease,
        musicID
    );
}
};
