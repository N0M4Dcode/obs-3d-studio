# 3D environment prototype

This is the first environment-authoring slice for OBS 3D Studio. It is a native libobs source, registered as **3D Environment (Prototype)**. It renders a room and three editable box objects directly into the existing OBS canvas. Dual canvases are not required.

## Try it

Launch the separate portable development build with the supplied `Launch-3D-Prototype.ps1` script. In Sources, choose **+ → 3D Environment (Prototype)**, or use the supplied demonstration scene. Double-click the source to open its controls.

- **Production camera:** move X/Y/Z, turn, tilt and adjust vertical field of view. At zero rotation the camera looks toward +Z; +Y is up.
- **Room:** change width, height, depth, wall colour and floor colour. The room has an open front and ceiling so the camera can look in from outside.
- **Lighting:** position a key light and adjust its intensity and ambient brightness.
- **Box objects 1–3:** enable/disable, reposition, resize, turn around the Y axis and recolour each box. Height positions refer to object centres; set centre Y to half the height to stand on the floor.

The preview updates as properties change. Use OK to keep edits or Cancel to discard property-dialog changes. OBS stores settings in the scene collection. The supplied portable development copy keeps its settings under `portable-3d/config`, separate from the baseline build and the user's installed OBS profiles.

## Implementation

`plugins/obs-3d-environment/environment.cpp` owns source lifecycle, defaults, editable properties and a mutex-protected configuration snapshot. Numeric values are clamped and non-finite inputs are rejected before reaching the renderer. GPU resources are created and destroyed in the OBS graphics context.

`data/environment.effect` casts a perspective ray per output pixel and analytically intersects room surfaces and rotated boxes. It chooses the nearest hit and shades the face using its world-space normal. Parallel slab rays and rays starting inside geometry are handled explicitly. This requires no hardware ray-tracing API. The source emits an opaque 1920×1080 SDR image; OBS can scale it like any other source.

The module is a first-party core module in this fork so it remains available in safe mode. The module is registered in `plugins/CMakeLists.txt`. The Interact dialog adds a transform toolbar for this source. See [current status and controls](STATUS.md). Files are GPL-2.0-or-later.

## Current limits

This is a primitive-authoring prototype, not a full 3D editor. It has three fixed box slots, Y-axis object rotation, direct diffuse/ambient lighting and a fixed source resolution. It does not yet provide imported meshes, textures, shadows, live video surfaces, mouse gizmos, an editor camera separate from the production camera, timeline/keyframes, fullscreen handoff, or environment export independent of OBS scene collections. HDR and other platforms/renderers have not been validated.

## Next feature slice

Build a Qt environment dock with a scene hierarchy and object selection, move/rotate/scale gizmos, and separate editor/production cameras. Replace fixed slots with a versioned object list while preserving this prototype's saved settings through migration. Then add bounded glTF/GLB asset loading and a shared OBS capture texture on a screen mesh; check source-reference lifetime and prevent recursive scene/source graphs. Keyframed and reversible production-camera moves follow the live-surface slice.

Keep the 3D renderer behind a module boundary so the prototype's analytic primitive renderer can be extended or replaced by a mesh renderer without changing the user's project model.

## Windows verification, 12 December 2026

From a recursive checkout, run Build-3D-Prototype.ps1 in this directory and then Launch-3D-Prototype.ps1. A fresh checkout starts with an empty scene. Add the environment via Sources. The preconfigured room exists in the local development copy only.

Two portable runs with bundled plugins recorded 241 frames each at 1920 by 1080, 30 fps, H.264 in MKV. Decoded frames showed the expected change in perspective and box orientation after editing the isolated scene file between runs. Camera X 1.2, yaw -8 and first box yaw 35 survived shutdown. The properties dialog was not exercised. OBS reported one memory leak on the first exit and zero on the second. The logs do not identify the allocation. Investigate before release.
