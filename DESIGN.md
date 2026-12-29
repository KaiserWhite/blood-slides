# Design

## Name and theme
Blood-slides. A blood slide is a thin glass plate that you view under a microscope.
The app is the microscope: the picture is the specimen, and the app stays out of its way.

## Look
- Stage: near-black background. The picture gets all the space.
- Slides: a thumbnail looks like a glass slide, with a thin light edge and a label strip at one end.
- Accent: one deep red, used for the selected item and the focus ring only.
- Controls: hidden until the pointer moves. They fade out again.
- Font: the Windows UI font. Numbers use tabular digits.

## Memory rules
- Decode an image at the size the screen needs. Decode full size only for 100% zoom or export.
- Keep the current image and its two neighbors. Release all others.
- Draw only the visible thumbnails. Keep at most 200 textures. `pkg/ui` allows 256.
- A video keeps only the frames it is showing.
- Load library code and data only in library mode.
- Do not draw text in the plain picture view. The first text costs about 49 MB.

## Viewing rules
- A picture opens fitted to the window. A small picture stays at 100% and does not grow.
- The wheel zooms at the pointer. One notch changes the size by 26%. The limit is 16 screen pixels for one picture pixel.
- The smallest zoom is the fitted size. The picture then follows the window size again.
- A GIF repeats without end. A frame time of 10 ms or less becomes 100 ms, as in web browsers.
- F11 switches full screen. Escape closes the program.

## Measured numbers
Release build, 2026-12-28, 1280 x 800 window at 100% display scale. Middle value of 5 runs.
Measure again with `node tools/measure.mjs --runs 5 --wait 2 empty <files>`.

| Case | Private bytes | Working set | Window open | First picture |
|---|---|---|---|---|
| Empty window | 86 MB | 73 MB | 167 ms | - |
| 24 MP JPEG | 103 MB | 84 MB | 163 ms | 245 ms |
| Animated GIF, 320 x 240 | 89 MB | 74 MB | 161 ms | 166 ms |
| Text message (3 runs) | 135 MB | 106 MB | 170 ms | - |

The time starts before Windows creates the process. It ends when the program gives the frame to Windows.

### Parts of the empty window
| Part | Private bytes | Source of the number | Who can reduce it |
|---|---|---|---|
| Program before the window | 1.5 MB | measured | our code |
| Direct3D 12 device and graphics driver | 43 MB | measured with a device and no window | `pkg/ui`, with a different graphics API |
| Fixed draw buffers and the gray text atlas | 17 MB | calculated from the C source | `pkg/ui` |
| Window, swap chain, shaders and other | about 24 MB | the remainder | `pkg/ui` |

Our code cannot reduce the empty window by a useful amount. Our code controls these parts:
- Text: color text smoothing uses two atlases of 16 MB. They stay in memory after the first text.
- Pictures: the decode size. A 24 MP JPEG in this window decodes to 1500 x 1000, which is 6 MB. Full size is 96 MB.
- `pkg/ui` keeps a second copy of uploaded pictures, up to 64 MB for each window. It restores them after a graphics driver reset.
