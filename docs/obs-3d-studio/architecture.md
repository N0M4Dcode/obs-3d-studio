# OBS 3D Studio — architecture and delivery roadmap

Project decision, 10 December 2026. Independent community fork of OBS Studio; not an official OBS release and not based on proprietary SE.Live code. The initial executable deliberately remains an unmodified OBS baseline. Product branding and isolation changes follow baseline validation.

## Foundation

Repository: https://github.com/N0M4Dcode/obs-3d-studio

Upstream: https://github.com/obsproject/obs-studio

Baseline: tag `33.0.3`, commit `f2aa9ce69caa7239ef26660b5889de4f53d9880e`. Development branch: `dev/obs-3d-studio-33.0.3`. Keep upstream history and pinned recursive submodules. Keep upstream master separate from development; the GitHub fork's initial master is newer than the chosen stable baseline.

Retain C/C++, Qt, libobs, its capture modules, audio engine, encoders, output modules and D3D11 renderer. Build a modular native frontend; a WPF rewrite and an external commercial game engine are not prerequisites. Preserve the upstream directory structure so updates remain mergeable.

## Proposed module boundaries

| Module | Responsibilities and integration |
|---|---|
| Studio frontend | Qt docks, two previews, output controls, undo/redo and project migration. User operations produce commands rather than directly manipulating render-thread state. |
| Canvas manager | One landscape and one portrait canvas, independent scene graphs/transforms/cameras, shared capture references. Use 33.0.3 `obs_canvas_create`, `obs_canvas_scene_create`, `obs_canvas_get_video`, `obs_canvas_render` and explicit reference ownership. |
| Output manager | Own each stream, recording and replay output separately; bind encoder video to the chosen canvas with `obs_encoder_set_video`. Maintain explicit idle/starting/running/stopping/error states and serialize resource transitions. |
| Service adapters | Independent Twitch, YouTube and Kick ingest/account/chat adapters. Common message model retains platform, channel and native message ID. Each platform has independent reconnect, rate-limit handling and errors. |
| 3D environment source | A libobs source/plugin rendering a persistent scene to GPU textures, using live OBS sources on surfaces. Begin with simple meshes and one lit material; add glTF/GLB loading with bounded resource budgets and licensed assets. |
| Animation system | Deterministic timeline sampling for camera position, quaternion orientation and field of view; editable keyframes, easing, preview, reverse and interruption handling. |
| Project/assets | Versioned project schema, stable IDs, relative asset paths, migration backups, missing-asset handling and license inventory. Keep tokens out of project files and logs. |

Capture once, compose twice. Referencing one camera/game source from two layouts must not create two capture devices. Audit libobs activation and audio mixing: sharing a source must not duplicate its audio. Begin with a common frame rate; independent rates are a later performance/compatibility experiment. Reject canvas video resets while that canvas has active consumers.

## Independent recording and replay

Each canvas owns recording settings, path, codec, quality, audio tracks and replay duration/memory budget. Horizontal only, vertical only and both must work while streams remain active. A failed destination must not stop unrelated outputs. Record-both is a coordinated command with explicit partial-failure reporting, not a single inseparable output.

Share encoded packets only when codec, dimensions, frame rate, colour format, rate control, keyframe interval and audio are compatible. Otherwise allocate separate encoders and check hardware session capacity. Size replay memory from bitrate and retention time plus overhead; enforce a total budget. Prefer crash-resilient containers, with optional post-recording remux. Include disk-full handling, unique filenames, async stop/flush and save-replay completion signals. Source-only recordings are a later extension.

## Multistream and chat

Route either canvas to any configured destination supported by that platform/account. First implement manual stream-key ingest using the existing service/output infrastructure; then implement independent account integrations with our own registered application credentials. Never reuse OBS's OAuth secrets or IDs as our application's identity.

Local multistream consumes the sum of destination bitrates plus audio/protocol overhead. Preflight upload bandwidth, GPU/encoder load and recording I/O; do not promise arbitrary concurrent sessions. Chat failures must never block rendering or streaming. Store credentials through an OS credential facility and redact logs. Unified chat is initially a private operator dock; on-stream aggregation and cross-posting need separate platform-policy review. No automatic cross-posting.

Before implementation, verify current official Twitch, YouTube and Kick APIs, scopes, quotas, native-app authentication options, ingest constraints and simulcasting rules. These are unresolved integration requirements, not guaranteed capabilities. TikTok is out of scope.

## Reversible cinematic transition

One persistent environment contains webcam and gameplay surfaces. A camera track advances from the studio viewpoint to a viewpoint aligned with the gameplay surface. At the endpoint, hand off to direct game capture without a colour, crop, scale or time discontinuity. Returning uses the same track backwards. Keep the 3D scene alive during direct capture so the return frame matches.

Represent progress as a normalized timeline parameter. Reversal mid-flight changes travel direction from the current sample without snapping to an endpoint; preserve velocity continuity where the chosen easing permits it. Define repeat-click, interruption, manual seek, missing-source and GPU-reset behavior. Use quaternion interpolation for orientation and a single monotonic production clock; do not integrate motion by UI frame count. Landscape and portrait have independent camera framing over a shared environment simulation. Test endpoints, reverse paths, pauses and interrupted moves numerically and visually.

## Milestones and acceptance gates

The primary product is a native 3D environment editor for live production. Dual canvases are secondary and must not delay the 3D prototype. Priority corrected explicitly by the user on 10 December 2026.

1. **0.0.0.1 baseline:** stable recursive checkout, unmodified compile, isolated portable launch and blank recording smoke test, with unchanged existing OBS profiles and scenes. Completed; replay save remains unverified.
2. **3D vertical slice:** minimal OBS 3D Studio identity/config isolation, then one persistent 3D environment source and editor dock. Create a room from simple primitives, select/place/rotate/scale objects, and map a live webcam and game source onto surfaces. Support an editor camera and a production camera. First acceptance: edit an environment and render it into the existing single OBS canvas while recording.
3. **Camera animation:** keyframe camera position, quaternion orientation and field of view; scrub a timeline; move toward a gameplay surface and hand off to fullscreen capture; reverse the same path smoothly, including mid-transition reversal. Verify matching crop, colour and frame timing at the handoff.
4. **Environment authoring:** glTF/GLB import, asset browser, scene hierarchy, transform gizmos, lights/materials, undo/redo, save/load, missing-asset recovery and resource budgets. Independent reusable environment files and camera tracks. Verify persistence and performance under live capture/encoding load.
5. **Production hardening:** independent branded configuration/plugin/update namespaces, crash recovery, packaging, source/license bundles, plugin compatibility and GPU performance tests. No installer or updater may overwrite existing OBS settings.
6. **Secondary production features:** independent recordings/replay buffers, Twitch/YouTube/Kick multistream and chat, then optional horizontal/vertical canvases and independent camera framing. Validate each integration and output state independently. These are later milestones, not prerequisites for the 3D editor.

## GPL and release discipline

Keep upstream COPYING, copyright notices, SPDX headers and third-party licenses. OBS describes itself as GPL-2.0-or-later; preserve the applicable per-file terms. Record modifications and dates. Distribute the derivative under compatible GPL terms, with complete corresponding source, submodule revisions and build/install scripts matching every binary release. Audit bundled dependencies and 3D assets separately; do not import proprietary SE.Live components. A link to unrelated upstream source is not the corresponding source for our modified binaries.

Maintain an attribution/third-party manifest and a source archive alongside releases. Branding must clearly identify this as an independent fork; project naming does not imply OBS endorsement. License/trademark review is a release gate. Keep upstream security updates flowing through a dedicated integration branch and rerun portable baseline plus output/transition tests after merges.

## Source references

- Stable release: https://github.com/obsproject/obs-studio/releases/tag/33.0.3
- Tag-specific presets: https://github.com/obsproject/obs-studio/blob/33.0.3/CMakePresets.json
- Canvas and encoder API: https://github.com/obsproject/obs-studio/blob/33.0.3/libobs/obs.h
- License: https://github.com/obsproject/obs-studio/blob/33.0.3/COPYING
- VS 2026 generator (CMake 4.2+): https://cmake.org/cmake/help/latest/generator/Visual%20Studio%2018%202026.html

