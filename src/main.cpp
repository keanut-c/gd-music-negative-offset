/**
 * Include the Geode headers.
 */
#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/MoreOptionsLayer.hpp>
#include <Geode/ui/GeodeUI.hpp>
#include <Geode/modify/FMODAudioEngine.hpp>
#include <cstdint>
#include <filesystem>
#include <exception>

#include "audio_utils.h"

/**
 * Brings cocos2d and all Geode namespaces to the current scope.
 */
using namespace geode::prelude;


/**
 * Get the configured audio delay in milliseconds from mod settings
 */
int getAudioDelayMs() {
    return Mod::get()->getSettingValue<int64_t>("audio-delay-ms");
}

/**
 * Hook MoreOptionsLayer to add audio delay display on page 5 (audio settings)
 */
class $modify(AudioDelayMoreOptionsLayer, MoreOptionsLayer) {
    struct Fields {
        CCMenuItemSpriteExtra* delayDisplay = nullptr;
    };

    bool init() {
        if (!MoreOptionsLayer::init()) {
            return false;
        }

        // After base layer initialized, try to add CCLabelBMFont as child of "music-offset-label"
        m_fields->delayDisplay = CCMenuItemSpriteExtra::create(
            CCLabelBMFont::create(fmt::format("Mod Added Offset: -{}ms", getAudioDelayMs()).c_str(), "chatFont.fnt"),
            this,
            nullptr
        );
        m_fields->delayDisplay->setID("audio-delay-label"_spr);
        m_fields->delayDisplay->setAnchorPoint({0.0f, 0.0f});
        m_fields->delayDisplay->setVisible(false);

        // Remove any previous info label if it exists
        if (auto* prev = getChildByIDRecursive("audio-delay-label"_spr)) {
            prev->removeFromParent();
        }

        if (auto* label = getChildByIDRecursive("music-offset-label")) {
            log::info("Found music-offset-label for audio delay display");
            // Position above the label
            m_fields->delayDisplay->setPosition(
                label->getPositionX() - label->getScaledContentWidth() / 2.0f, // left side
                label->getPositionY() + label->getScaledContentHeight() / 2.0f // upper side, one line above offset label
            );
        } else {
            // If "music-offset-label" not found, just add to this layer at bottom with padding
            log::info("Did not find music-offset-label, placing audio delay display at bottom of layer");
            CCSize mySize = this->getContentSize();
            m_fields->delayDisplay->setPosition(100.0f, 16.f + mySize.height * 0.3f);
        }

        getChildByID("main-layer")->addChild(m_fields->delayDisplay);
        // this->updateLayout();

        return true;
    }


    void goToPage(int page) {
        MoreOptionsLayer::goToPage(page);

        if (!m_fields->delayDisplay) return;

        // Show the delay display only on page 5 (audio settings)
        if (page == 5) {
            m_fields->delayDisplay->setVisible(true);
        } else {
            m_fields->delayDisplay->setVisible(false);
        }
    }
};

class $modify(MyFMODAudioEngine, FMODAudioEngine) {

    FMOD::Sound* preloadMusic(gd::string path, bool noRelease, int musicID) {
        // Get the audio delay to apply
        const int delayMs = getAudioDelayMs();

        // Resolve full file path for the given filename
        const gd::string fullPath = CCFileUtils::sharedFileUtils()->fullPathForFilename(path.c_str(), false);
        if (fullPath.empty()) {
            log::error("Failed to resolve music path '{}'", path);
            return nullptr;
        }

        // Resolve output path for delayed audio
        const std::string tmpPath = AudioConverter::generateOutputPath(
            path,
            fmt::format("gd_delayed_{}", delayMs)
        );
        if (tmpPath.empty()) {
            log::error("Failed to build temporary output path for '{}'", path);
            return nullptr;
        }

        // Check if the delayed version already exists for use, else create it by convertion
        const std::filesystem::path tmpFullPath(tmpPath);
        std::error_code ec;
        const bool delayedExists = std::filesystem::exists(tmpFullPath, ec);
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

        // Load the delayed audio file as music
        return FMODAudioEngine::preloadMusic(
            gd::string(tmpFullPath.string()),
            noRelease,
            musicID
        );
    }
};

// /**
//  * Modify the "Song Offset (MS)" setting cell to display the fixed audio delay
//  */
// class $nodeModify(AudioDelaySettingCell, SettingCell) {
//     void modify() {
//         log::info("AudioDelaySettingCell::modify '{}' '{}'", this->getID(), getID());

//         // Only modify the "Song Offset (MS)" setting cell
//         if (getID() != "Song Offset (MS)") return;

//         // Get current audio delay value
//         int delayMs = getAudioDelayMs();

//         // Remove any previous info label if it exists
//         if (auto* prev = getChildByIDRecursive("audio-delay-label"_spr)) {
//             prev->removeFromParent();
//         }
//         // Create and add a CCLabelBMFont displaying the mod offset
//         auto* delayLabel = CCLabelBMFont::create(
//             fmt::format("Mod Added Offset: -{}ms", delayMs).c_str(),
//             "goldFont.fnt"
//         );
//         delayLabel->setID("audio-delay-label"_spr);
//         delayLabel->setAnchorPoint({0.5f, 0.5f});
//         delayLabel->setPosition({-90.f, 0});
//         getChildByID("button-menu")->addChild(delayLabel);
//     }
// };
