# OBS 3D Studio • 12 December 2026

## Try the room

Run [Launch-3D-Prototype.ps1](Launch-3D-Prototype.ps1) from the staged local checkout. Select **3D Studio Room** in Sources and click **Interact**. On a fresh installation add a **3D Environment (Prototype)** source first.

Click a visible box in Interact. The selection persists when you change tools. Click empty space to clear it. Red controls X, green controls Y (vertical), and blue controls Z. The handles appear only in the editor. Object changes reach live output immediately. Close OBS normally to save.

| Tool | Gesture |
|---|---|
| Move | Drag an arrow along one room axis. Use green for height. |
| Rotate | Drag along a coloured ring. Properties also offers exact XYZ angles in degrees. |
| Scale | Drag a square to resize along one local axis about the centre. |

Windows uses a separate title row. Green minimises, amber maximises or restores and red closes. Hover over a circle for its symbol.

If a box goes behind a wall or below the floor, open source Properties and adjust its position. There is no drag undo yet.

## Done and tested

- Standalone OBS Studio 33.0.3 fork with a Windows portable demo and isolated configuration.
- Native perspective room with three editable boxes, camera, room dimensions, colours and lighting. Picking tests the nearest visible rotated box against the walls and floor.
- Tested in the running room. Moved purple deeper, confirmed saved X and Z coordinates for all three objects after normal shutdown and reopened the scene. With the toolbar, rotated gold, enlarged purple and lifted blue. These last three edits were verified visually.
- Earlier recording checks produced 241 frames per run at 1080p30. An isolated shutdown leak did not recur in two repeat recording checks or the first interaction shutdown. Cause unknown. Recording with the new toolbar still needs testing.

## Remaining work in priority order

1. Replace the three fixed slots with a saved object list. Add, duplicate, rename and delete objects. Migrate existing rooms.
2. Import custom GLB/glTF models. Render meshes with materials and textures, support mesh picking and handle missing files. Verify import, transform, save and reopen with a user model.
3. Add selection outlines, snapping, undo and redo, reset, and an independent orbit camera. Prevent accidental live edits. Test dragging near the horizon and outside the room.
4. Add live OBS sources on 3D surfaces, shadows and reversible keyframed camera paths. Measure GPU load while recording and switching scenes.
5. Later add independent horizontal and vertical canvases, recordings and replay buffers, then Twitch, YouTube and Kick multistream and chat.
6. Before distribution, retest shutdown, localise the toolbar, finish branding and ship matching GPL source, build instructions, notices and asset licences.

See [architecture](architecture.md) and [baseline checks](baseline-report.md).
