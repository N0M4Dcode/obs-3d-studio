# OBS 3D Studio — baseline build report

Checked on 10 December 2026 on the user's Windows PC through local command execution and browser access.

## Environment

| Check | Observed result |
|---|---|
| Git | 2.56.0.windows.2 |
| Git Bash | GNU Bash 5.3.15; works outside the restricted command environment |
| Visual Studio | Community 2026, 18.12.1 (installation 18.12.12412.261) |
| C++ toolsets | MSVC 14.44.35207 and 14.52.37025 installed; baseline x64 compiler reports 19.44.35230.0 |
| Windows SDK | 10.0.26100.0, confirmed by successful CMake compiler/link probes |
| CMake | 4.3.1-msvc1, bundled with Visual Studio; not on the initial shell PATH |
| ATL | Initially missing for 14.44; installed Microsoft.VisualStudio.Component.VC.14.44.17.14.ATL after user approved Windows elevation |
| GitHub access | Browser authenticated as N0M4Dcode; existing Git authentication successfully pushed the development branch; GitHub CLI was not on PATH |

The first restricted Git Bash launch failed with an access error and shell network resolution failed. Approved execution with the required access resolved both; these were execution-environment limitations, not missing Git or broken internet.

## Stable release and exact requirements

GitHub's official latest-release endpoint and release page both identified **33.0.3**, published 22 November 2026. The annotated tag resolves to `f2aa9ce69caa7239ef26660b5889de4f53d9880e`.

The tag's `windows-x64` preset uses Visual Studio 18 2026, `v143,version=14.44`, SDK `10.0.26100.0`, and RelWithDebInfo. The root project declares CMake 3.28, but the selected VS 2026 generator requires CMake 4.2 or newer. The bundled 4.3.1 satisfies this. Native C++ tooling and the matching ATL libraries are required. OBS also builds x86 capture/virtual-camera helpers; its nested x86 configuration selected installed MSVC 14.52.

The tag pins prebuilt obs-deps and Qt packages to `2026-10-23`, plus CEF `7871` revision 2, with SHA256 hashes in CMakePresets.json. CMake downloaded/extracted these packages. Configuration found FFmpeg 8.1 and CEF 150.0.30. Browser panels and normal core modules were enabled. Twitch, YouTube and Restream API account integrations were disabled because no application credentials were supplied. Manual ingest and account-login integration are separate capabilities.

## Repository changes

- Created public GitHub fork: https://github.com/N0M4Dcode/obs-3d-studio
- Recursively cloned official OBS and all nested submodules, then attached the personal fork as `origin` and preserved official OBS as `upstream`.
- Created and pushed `dev/obs-3d-studio-33.0.3` from the stable tag.
- Renamed the initial local `BroadcastStudio` directory to `D:\Creations\AppCreation\OBS3DStudio` after the user's naming correction.
- Preserved initial generated build folders as `build_x64_before_rename` and `build_x86_before_rename`; regenerated fresh build folders for the new absolute path.
- Added project documentation and repeatable baseline build/portable launch scripts under `docs/obs-3d-studio`. No baseline C/C++ code changes were made.
- Left upstream COPYING and attribution intact. GPL release requirements are documented in architecture.md.

## Build evidence

Official configure command: `cmake --preset windows-x64`.

Build command: `cmake --build --preset windows-x64 --parallel 4 -- /nodeReuse:false`.

Initial compilation failed with C1083 for `atlbase.h`, `atlcomcli.h` and `atlstr.h` in virtual-camera/capture support, QSV and frontend captions. The first installer invocation failed with 5007 (not elevated). An elevated attempt was blocked by VSProcessesRunning (8006). Idle MSBuild/compiler helpers from this task were identified by path and creation time and stopped; the approved ATL installation then succeeded and the header was verified on disk. Compilation was resumed.

Nonfatal configuration warnings included missing version metadata in some dependency finders and CMake CMP0175/PRE_BUILD warnings in scripting generation. Do not interpret the feature checks for pthread libraries on Windows as build failures.

Final compilation and portable staging succeeded (exit code 0). Qt package version was 6.11.1. The native window showed OBS 33.0.3 (SAFE MODE) - Portable Mode, and the log confirmed Portable mode: true and successful D3D11 initialization on the RTX 4060 Ti. Clean shutdown reported zero memory leaks.

A blank-scene recording with desktop/microphone source entries removed produced a valid 10.10-second MKV. ffprobe confirmed H.264 1280x720 at 30 fps and an AAC track; OBS reported 301 output frames and automatic timer stop. This is a basic encode/mux smoke test, not capture quality, A/V synchronization or performance certification. Replay was requested on the command line but no replay-start/save evidence was found; replay validation remains pending.

The original global.ini, user.ini and profile/scene files were checked: all 14 pre-test hashes matched afterward and the basic directory still contained 12 files. This verification covers core settings/profiles/scenes, not every plugin cache or OS-level side effect. A broader hash scan was cancelled before testing because it was slow.

Optional AJA/DeckLink and NVIDIA Audio Effects components logged initialization/availability warnings. The unmodified win-capture module also attempted to update the shared ProgramData graphics hook; one 32-bit hook update reported failure. Portable mode isolates application settings, but does not guarantee that upstream modules have no shared OS-level effects. No virtual-camera registration was run.

One hidden smoke-test process was explicitly terminated because its UI prompt was inaccessible, producing the expected unclean-shutdown prompt on restart. A subsequent run completed recording and clean shutdown. No spontaneous crash is established by that prompt. Live streaming, hardware-encoder load, replay save, browser rendering, game capture and 3D functionality have not been validated.

## Reproduction and safety

Use `docs/obs-3d-studio/Build-Baseline.ps1` to configure, compile and stage into `portable-baseline`. Use `Launch-Portable.ps1` for an isolated safe-mode launch. It supplies `--portable --safe-mode --disable-updater`, sets the executable working directory, and checks a portable marker. No installer or virtual-camera registration is run.

The upstream executable still identifies itself as OBS Studio during this unmodified baseline. Product branding, separate installed configuration paths, updater identity and virtual-camera IDs belong to the next milestone. No streaming accounts, stream keys or existing profiles are imported for testing.

## References

- https://github.com/obsproject/obs-studio/releases/tag/33.0.3
- https://github.com/obsproject/obs-studio/blob/33.0.3/CMakePresets.json
- https://github.com/obsproject/obs-studio/blob/33.0.3/CMakeLists.txt
- https://cmake.org/cmake/help/latest/generator/Visual%20Studio%2018%202026.html
- https://learn.microsoft.com/en-us/visualstudio/install/workload-component-id-vs-build-tools?view=visualstudio

