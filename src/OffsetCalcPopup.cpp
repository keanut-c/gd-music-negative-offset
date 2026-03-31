#include <Geode/Geode.hpp>
#include <Geode/modify/CCNode.hpp>

using namespace geode::prelude;

class $modify(MyCCNode, CCNode) {
    CCAction* runAction(CCAction* action) {
        auto className = std::string(typeid(*this).name());

        // Only modify once for OffsetCalcPopup which is defined in mod "km7dev.audio-offset"
        if (className.find("OffsetCalcPopup") != std::string::npos) {
            float delaySec = Mod::get()->getSettingValue<int>("audio-delay-ms") / 1000.f;

            // Wrap original action
            action = CCSequence::create(
                CCDelayTime::create(delaySec),
                action,
                nullptr
            );
        }

        return CCNode::runAction(action);
    }
};
