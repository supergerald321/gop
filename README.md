# Offline English speech engine

This prototype embeds PocketSphinx 5.0.4, its generic US English models, CMUdict and WebRTC VAD. The wrapper uses C++98 and exposes a C ABI in [gop.h](gop.h). Audio stays in process. There are no downloads during build or execution.

## Ubuntu build and use

Build with CMake 3.15 or later and C and C++ compilers. Use a separate build directory with `-DGOP_SHARED=ON` for a shared library. The default static build installs both archives. Link both in order, followed by the platform math and dynamic loading libraries, using a C++ linker. CMake consumers can link the gop target directly.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
(cd build && ctest --output-on-failure)
cmake --install build --prefix "$PWD/dist"
dist/bin/speech dist/model/en-us speech.wav
dist/bin/speech dist/model/en-us speech.wav "Go forward ten meters."
dist/bin/speech dist/model/en-us mic ship sheep shop
```

The Linux binary archive includes bin, lib, include, model and licenses. Run the same examples from the extracted directory without the dist/ prefix. The Linux microphone path loads the system ALSA library libasound.so.2 at capture time. Systems without ALSA can feed PCM. WAV files must contain uncompressed signed 16-bit mono PCM at 16 kHz.

The CLI prints tab-separated status, message, choice index and recognition score. Success adds assessment confidence, pronunciation score and normalized text. Each following row contains type, zero-based word index, start and exclusive end in milliseconds, score and word or expected phone. Phone rows include the dominant detected phone, empty when absent. A rejected choice has index -1. Exit status matches the API status for processing calls.

## Integration

Use one handle serially. Create with gop_create, load a trusted model directory with gop_load and destroy with gop_destroy. Failed loads preserve the previous model. For reading and choice only, gop_load_compact allows omission of en-us.lm.bin, reducing model storage from about 36 to 10 MiB. The CLI chooses compact mode automatically for prompts.

Call gop_reset before each new stream, then gop_feed with native signed 16-bit samples in arbitrary chunks. Poll gop_vad after each feed. Six voiced 20 ms frames trigger speech and 600 ms of inactivity marks an endpoint. Stop feeding at the endpoint for a single exercise. gop_wav and desktop gop_record reset automatically. The 120-second limit applies per buffer. Split longer readings at pauses. VAD runs incrementally and decoding runs on the buffered utterance at assessment time.

Call gop_read with English text, gop_free_speech without a prompt or gop_choose with 1 to 128 candidates. Use alphabetic English words and apostrophes, spell out numbers, and keep each normalized prompt within 4096 characters. Unknown dictionary words return GOP_UNKNOWN. Copy any result data needed after the next mutation. Reuse the handle for further recordings.

gop_configure takes min_match, margin, min_asr and strictness in that order. Defaults are 0.50, 0.10, 0.35 and 1.0. Thresholds range from 0 to 1. Strictness ranges from 0.25 to 4, with larger values reducing partial credit. These are experimental settings.

## Scoring and evidence

Free speech uses an N-gram decoder and gates the inferred prompt on mean word posterior. Reading uses a supplied prompt. Both compare an independent phone sequence against two-pass word and state alignment. Phone scores combine transformed acoustic score per frame (60%) and matching phone overlap (40%), then apply strictness. The overall mean is discounted for detected speech outside aligned words. Assessment confidence measures temporal coverage, dominant phone overlap and available speech. All these estimates are uncalibrated. A phone disagreement can reflect decoder error.

Choice mode ranks candidates by 55% overall score and 45% weakest word, then checks the absolute threshold and runner-up margin. Cost grows with list length. Recognition reports the candidate match for choices and overall match for reading. A normalized duplicate rejects the list. Teacher grading, age or accent adjustments, reliable detection of insertions and deletions, and prosody metrics need further work. Test with held-out speakers before using scores for educational decisions.

## Other platform targets

Windows uses WinMM waveIn and a static MSVC runtime. An example configuration for an installed XP-capable toolset is below. Use the DLL and C header for cross-compiler integration. The decoder contains C code that may require a newer compiler than VS2010.

```sh
cmake -S . -B win -G "Visual Studio 15 2017" -A Win32 -T v141_xp -DGOP_SHARED=ON
cmake --build win --config Release
```

Android uses the NDK and [Speech.java](android/Speech.java) in package org.gop. Copy model files to an app-private readable directory, declare RECORD_AUDIO and obtain microphone permission, and call record on a worker thread. Supply zero, one or several prompts as with the CLI. Call close when finished. Java handles capture on Android. Example for an NDK supporting API 16 and ARMv7 follows. For arm64-v8a use API 21 or higher and a fresh build directory.

```sh
cmake -S . -B arm -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=armeabi-v7a -DANDROID_PLATFORM=android-16 -DANDROID_ARM_NEON=FALSE \
  -DANDROID_STL=c++_static -DGOP_SHARED=ON -DCMAKE_BUILD_TYPE=Release
cmake --build arm
```

## Verification and provenance

The C integration test uses the upstream goforward.raw recording. Static and shared builds were tested on Ubuntu 24.04 x86-64. Windows, Android, older Ubuntu, 32-bit platforms and physical microphones remain unverified. No representative child or ESL corpus or teacher labels were available. Recognition error rates, FAR/FRR, teacher correlation and subgroup performance remain unmeasured.

The wrapper is MIT licensed. The vendor directory contains the C library subset, model files and test recording from [PocketSphinx v5.0.4](https://github.com/cmusphinx/pocketsphinx/tree/v5.0.4). Its CMake files were trimmed for embedding and use project-relative includes. Preserve its license, source notices, WebRTC and CMUdict terms and the acoustic model README in distributions. Separate commercial clearance of the complete model bundle remains open.
