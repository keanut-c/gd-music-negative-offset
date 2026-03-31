# Negative Offset (Music Audio Delay) mod for Geometry Dash

A Geode mod that adds a configurable constant delay to level music playback in Geometry Dash.
You would like to use it if **you feel your clicks performed too early (like when predicting music)**.

"Audio Offset" mode is recommended to be used in pair.

<img src="logo.png" width="150" alt="Audio Offset Mod Logo" />

**Notes:**

- The delay **ONLY** affects level music during gameplay
- It does **NOT** affect:
  - Editor music
  - Sound effects (SFX)
  - Menu music
- The delay is applied once when the level starts and persists until you quit or reset

## How It Works

The delay is applied by generating a delayed copy of the level music (prepends silence) and preloading that delayed audio for playback. Additionally, popup actions inside `OffsetCalcPopup` are delayed to keep the UI flow consistent with the configured offset.

```cpp
// Main hooks (Geode modify):
// - AudioDelayMoreOptionsLayer::init/goToPage
//   (show/hide label on audio settings page 5)
// - MyFMODAudioEngine::preloadMusic
//   (generate+preload delayed WAV)
// - MyCCNode::runAction
//   (if OffsetCalcPopup actions, delay them via CCDelayTime)
```

Key points:
- `audio-delay-ms` settings parameter
- Adds a delay label on audio options page 5 next to "Song Offset (MS)".
- Generates a delayed WAV version of the level song (prepends silence) and preloads it for playback. Saves it to `tmp` system location
- **Additionally updates OffsetCalcPopup mod:**
Delays actions inside `OffsetCalcPopup` via `CCDelayTime` based on the configured offset.


## Build Instructions

### Prerequisites

- [Geode SDK](https://geode-sdk.org/) installed and configured (see it on how to manage project in IDE)
- [Geode CLI](https://github.com/geode-sdk/cli) installed
- CMake 3.21 or higher
- C++23 compatible compiler

## Troubleshooting

### The delay isn't working
- Make sure the delay value is set above 0ms in settings
- Check that you're testing in a level, not the editor
- Verify the mod is enabled in the Geode mods list

### Build errors
- Ensure `GEODE_SDK` environment variable is set correctly
- Verify you have the correct Geode SDK version (5.0.0+)
- Make sure CMake can find the Geode SDK

## Resources

- [Geode SDK Documentation](https://docs.geode-sdk.org/)
- [Geode SDK Source Code](https://github.com/geode-sdk/geode/)
- [Geode CLI](https://github.com/geode-sdk/cli)
- [GD Bindings](https://github.com/geode-sdk/bindings/)
- [DevTools Mod](https://github.com/geode-sdk/DevTools)

## License

This mod is provided as-is for educational and personal use with Geometry Dash.

## Contributing

Feel free to fork and submit pull requests for improvements!

## Credits

- **Developer**: asdalion
- **Framework**: Geode SDK Team
- **Game**: Geometry Dash by RobTop Games
