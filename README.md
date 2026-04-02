# Negative Offset (Music Audio Delay) mod for Geometry Dash

A Geode mod that adds a configurable constant delay to level music playback in Geometry Dash.
You would like to use it if **you feel your clicks performed too early (like when predicting music)**.

"Audio Offset" mode is recommended to be used in pair.

<img src="logo.png" width="150" alt="Audio Offset Mod Logo" />

## How It Works

The delay is applied by generating a delayed copy of the level music (prepends silence) and preloading that delayed audio for playback. Additionally, popup actions inside `OffsetCalcPopup` are delayed to keep the UI flow consistent with the configured offset.

Main hooks (Geode modify):

```cpp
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
  - read by chunks via FMOD
  - convert to PCM16
  - save on disk with dr_wav.h
- **Additionally updates OffsetCalcPopup mod:**
Delays actions inside `OffsetCalcPopup` via `CCDelayTime` based on the configured offset.

**Notes:**
- on-the-fly prepend a silence to FMOD::Sound is almost impossible approach: either
  1) slow to read whole sound,
  2) no way to persist such prepended audio as SoundGroup,
  3) DSP Delay loses part of audio if played in the middle
- Tried `miniaudio.h`, `AudioFile.h`, preferred `dr_wav.h` to make it simple enough;
- Decided to perform PCM16 convertion, but without it code could be a little simplier.

## Build Instructions

Prerequisites:

- [Geode SDK](https://geode-sdk.org/) installed and configured (see it on how to manage project in IDE)
- [Geode CLI](https://github.com/geode-sdk/cli) installed
- CMake 3.21 or higher
- C++23 compatible compiler

Then:

```
geode build
# or
cmake -B build -G Ninja
cmake --build build --config RelWithDebInfo
```

---

> things below written with AI probably or not i don't remember

## Resources

- [Geode SDK Documentation](https://docs.geode-sdk.org/), [github](https://github.com/geode-sdk/geode/)
- [Geode CLI](https://github.com/geode-sdk/cli)
- Mod [kingminer7/AudioOffsetCalculator](https://github.com/kingminer7/audiooffsetcalculator)

## License

This mod is provided as-is for educational and personal use with Geometry Dash.

## Contributing

Feel free to fork and submit pull requests for improvements!

## Credits

- **Developer**: asdalion
- **Framework**: Geode SDK Team
- **Game**: Geometry Dash by RobTop Games
