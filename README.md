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
dist/bin/speech --age 9 dist/model/en-us speech.wav "Go forward ten meters."
dist/bin/speech --strict dist/model/en-us speech.wav "Go forward ten meters."
dist/bin/speech dist/model/en-us mic ship sheep shop
```

The Linux binary archive includes bin, lib, include, model and licenses. Run the same examples from the extracted directory without the dist/ prefix. The Linux microphone path loads the system ALSA library libasound.so.2 at capture time. Systems without ALSA can feed PCM. WAV files must contain uncompressed signed 16-bit mono PCM at 16 kHz.

The CLI prints tab-separated status, message, choice index and recognition score. Success adds assessment confidence, pronunciation score and normalized text. Each following row contains type, zero-based word index, start and exclusive end in milliseconds, score and word or expected phone. Phone rows include the dominant detected phone, empty when absent. A rejected choice has index -1. Exit status matches the API status for processing calls.

## Integration

Use one handle serially. Create with gop_create, load a trusted model directory with gop_load and destroy with gop_destroy. Failed loads preserve the previous model. For reading and choice only, gop_load_compact allows omission of en-us.lm.bin, reducing model storage from about 36 to 10 MiB. The CLI chooses compact mode automatically for prompts.

Call gop_reset before each new stream, then gop_feed with native signed 16-bit samples in arbitrary chunks. Poll gop_vad after each feed. Six voiced 20 ms frames trigger speech and 600 ms of inactivity marks an endpoint. Stop feeding at the endpoint for a single exercise. gop_wav and desktop gop_record reset automatically. The 120-second limit applies per buffer. Split longer readings at pauses. VAD runs incrementally and decoding runs on the buffered utterance at assessment time.

Call gop_read with English text, gop_free_speech without a prompt or gop_choose with 1 to 128 candidates. Use alphabetic English words and apostrophes, spell out numbers, and keep each normalized prompt within 4096 characters. Unknown dictionary words return GOP_UNKNOWN. Copy any result data needed after the next mutation. Reuse the handle for further recordings.

gop_configure takes min_match, margin, min_asr and strictness in that order. Defaults are 0.50, 0.10, 0.35 and 1.0. Thresholds range from 0 to 1. Strictness ranges from 0.25 to 4, with larger values reducing partial credit. These are experimental settings.

## Strict grading

Standard grading is the default. Use `--strict` on the CLI, `gop_set_strict(engine, 1)` in C or `speech.setStrict(true)` on Android. Pass 0 or false to restore standard grading. The setting persists across resets. Set it for each learner when sharing a handle.

Strict grading squares each normalized sentence and phone score. A standard 70 becomes 49 and 90 becomes 81. Word scores average the adjusted phones. This preset combines with the numeric strictness exponent in gop_configure. Recognition, match thresholds and candidate ranking use the original settings in both modes. The preset applies a stricter grading policy to all learners, including those with high human ratings.

## Scoring and evidence

Free speech uses an N-gram decoder and checks the mean word posterior before assessing the inferred prompt. Reading uses the supplied prompt. Both run an independent phone search followed by word and state alignment. If the word search fails or omits words, a bounded second attempt aligns the dictionary phone sequence directly, with silence at each end. It skips overly large frame-by-state histories.

For each aligned phone, the engine compares the expected phone's best emitting state with the best competing phone state on each frame. It averages the signed log cost margins over the segment. A compact logistic regression fitted to expert phone grades combines this relative acoustic fit with alignment fit, independently decoded phone overlap, duration, neighboring sounds, position, utterance quality and phone identity. Word scores average the resulting phone grades. The detected phone is the dominant overlapping independent hypothesis. Decoder disagreement is weak evidence of a learner error. Scores cluster high. A 50-point phone cutoff missed 812 of 813 expert errors in standard mode. See the [phone evaluation](evaluation/README.md#phoneme-results) before interpreting individual grades.

The overall grade uses acoustic fit, competition, overlap, duration and coverage. It interpolates a calibration curve learned from human sentence accuracy ratings and caps the grade when acoustic evidence is weak. Reading checks the geometric mean of acoustic evidence and temporal confidence against min_match. Recognition reports that match for reading, mean word posterior for free speech and candidate match for choices. Assessment confidence measures temporal coverage, dominant phone overlap and available speech. These confidence values are heuristic.

Use gop_set_age(engine, years), --age YEARS or Speech.setAge(years) to select the under-18 or adult grade calibration. The default 0 uses pooled data. Age persists until changed and affects the overall grade only. Clear it between learners when reusing an engine. The acoustic model is generic US English. The grade mapping was fitted to Mandarin-speaking learners reading English. See [evaluation results](evaluation/README.md) for limitations.

Single-word choices use a stricter transform of phone evidence and temporal confidence and allow a direct alignment retry. Phrase choices retain the original weighting of 55% overall acoustic match and 45% weakest word. Both check min_match and the runner-up margin. Cost grows with list length. A normalized duplicate rejects the list.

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

The C integration test uses the upstream goforward.raw recording. Static and shared builds were tested on Ubuntu 24.04 x86-64. Windows, Android, older Ubuntu, 32-bit platforms and physical microphones remain unverified. The evaluation covers prompted speech and limited digit choices. Free-speech word error rate, classroom noise performance and teacher agreement across accents remain unmeasured.

The wrapper is MIT licensed. The vendor directory contains the C library subset, model files and test recording from [PocketSphinx v5.0.4](https://github.com/cmusphinx/pocketsphinx/tree/v5.0.4). Its CMake files were trimmed for embedding and use project-relative includes. Local decoder changes capture base-phone costs, support a constrained-memory alignment retry and release alignment resources. Preserve its license, source notices, WebRTC and CMUdict terms and the acoustic model README in distributions. Separate commercial clearance of the complete model bundle remains open.
