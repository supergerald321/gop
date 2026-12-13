# Offline build with Visual Studio 2019

Extract the entire ZIP to a writable directory such as C:\gop. Keep the windows folder next to vendor and the C++ files. The archive includes the decoder source, model data, calibration coefficients, microphone code, license notices and test recording. Visual Studio and the Windows SDK are installed separately.

## Prerequisites on the offline PC

Use Visual Studio 2019 with Desktop development with C++, MSVC v142 x86/x64 build tools, and a Windows 10 SDK. The native solution builds directly with MSBuild. It uses no NuGet packages, CMake, Git, Python or network downloads. If components are missing, install them from a matching Visual Studio 2019 offline layout before building.

## Build and test

In Developer Command Prompt for VS 2019, run the following commands.

```bat
cd /d C:\gop\windows
build.cmd x86
```

The script builds Release and runs the integration test. Success prints "Speech test passed" and the output path. Use `build.cmd x64` for 64-bit Windows.

Alternatively, open gop.sln in Visual Studio 2019, choose Release and x86, and select Build > Build Solution. Run the test manually from the windows folder.

```bat
cd out\Win32\Release
test_gop.exe model\en-us goforward.raw
echo %ERRORLEVEL%
```

Exit code 0 indicates success. The test reads the bundled recording of "go forward ten meters" and exercises recognition, grading, strict mode, choice rejection and model reloading. The raw fixture is for test_gop.exe. For x64 use out\x64\Release.

## Run

From the output directory, run one of these examples.

```bat
speech.exe model\en-us mic "Hello world"
speech.exe --strict --age 9 model\en-us mic "Hello world"
speech.exe model\en-us mic ship sheep shop
speech.exe model\en-us C:\audio\sample.wav
```

Use a 16 kHz, mono, signed 16-bit PCM WAV. For microphone input, grant microphone access to desktop applications in Windows settings.

For a rejected reading, use `speech.exe --diagnostic model\en-us sample.wav "Bill likes yellow"`. A match below 0.50 returns status 6. When the engine can align the reference, diagnostic mode prints provisional results to standard error. The original rejection status is preserved. Strict mode changes grading only.

## Deploy

Copy speech.exe, gop.dll, model and licenses together. The DLL links the decoder and uses the static Release CRT (/MT). For C or C++ integration, include gop.h, link the matching architecture's gop.lib import library and deploy gop.dll with model and licenses. The Win32 build targets 32-bit applications. The v142 configuration targets modern Windows. Windows XP requires a separate compatible toolset and validation.

If MSBuild reports MSB8020, check that the v142 toolset is installed. For MSB8036, use Retarget Solution to select the installed Windows 10 SDK. Keep the platform toolset at v142.
