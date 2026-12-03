# obs-auto-subtitle
Auto Subtitle for OBS! Show the subtitle as long as you speak.

Currently only support Chinese Mandarin.

[简体中文](./README-zh.md)

## Feature
- **Autosub Filter** : transcode audio and send to Cloud provider.
- **Aliyun NLS**: Support for Aliyun real-time transcript.
- **Xunfei RTASR**: Support for Xunfei AI Cloud real-time transcript.
- **Huawei Cloud RASR**: Support for Huawei Cloud real-time transcript.

## Downloads
Binaries for Windows, and macOS are available in the [Releases](https://github.com/summershrimp/obs-auto-subtitle/releases) section.

## OBS Studio 33.0.3 installation

This version is built against OBS Studio 33.0.3. Close OBS before installing.

- **Windows x64:** Run the installer, or extract the ZIP's `plugins` folder into
  `%ProgramData%\obs-studio`. In OBS portable mode, extract it into the portable
  OBS root instead. The DLL and the `data` directory are both directly under
  `plugins/obs-auto-subtitle/`.
- **macOS:** Place `obs-auto-subtitle.plugin` under
  `~/Library/Application Support/obs-studio/plugins/`.
- **Ubuntu 26.04 x86_64:** Install the package built for the official OBS
  33.0.3 `.deb` runtime. This package is not intended for Flatpak.

See the [OBS plugin layout documentation](https://obsproject.com/kb/legacy-plugin-locations)
for migration behavior.

### Build and smoke test

Windows uses CMake 4.2+ and Visual Studio 2026 with the v143 14.44 toolset
and Windows SDK 10.0.26100.0. Install the matching C++ ATL component
(`Microsoft.VisualStudio.Component.VC.14.44.17.14.ATL`) for the Speech API. Run the `windows-x64` configure/build preset.
The CI packaging step checks that the staged module initializes and registers
`autosub_filter` in the official OBS runtime.

On Ubuntu with the matching OBS SDK, Qt 6, and the build dependencies installed:

```sh
cmake --preset linux-x86_64 -DAUTOSUB_BUILD_TESTS=ON
cmake --build --preset linux-x86_64
xvfb-run -a ctest --test-dir build_x86_64 --output-on-failure
```

The smoke test sends synthetic audio to a loopback FunASR mock and checks that a
versioned OBS Text source receives the response. It uses no cloud credentials.

## Usage
Please read Chinese README.

## Users group

Discord(English only): https://discord.gg/uFpTbh3AVC

QQ(Chinese only):

![QQ](./images/qq-group.png)


## Automated Builds
[![Build Status](https://github.com/summershrimp/obs-auto-subtitle/actions/workflows/push.yaml/badge.svg)](https://github.com/summershrimp/obs-auto-subtitle/actions/workflows/push.yaml)