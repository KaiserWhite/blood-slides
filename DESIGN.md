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
- Keep the current image and its two neighbors. Release all others. Decode the neighbors at the size of the window.
- Do not decode a video or a GIF in advance.
- Draw only the visible thumbnails. Keep at most 200 textures. `pkg/ui` allows 256.
- A video keeps only the frames it is showing. Its frames have the size that the screen needs.
- Send video frames to an external slot (`Window.upload_external`). `Window.replace_image` also keeps a second copy in memory.
- Load Media Foundation only for a video. Keep it loaded after that, because a new start takes 0.2 seconds.
- Load library code and data only in library mode.
- Do not draw text in the plain picture view. The first text costs about 49 MB.

## Viewing rules
- A picture opens fitted to the window. A small picture stays at 100% and does not grow.
- The wheel zooms at the pointer. One notch changes the size by 26%. The limit is 16 screen pixels for one picture pixel.
- The smallest zoom is the fitted size. The picture then follows the window size again.
- A GIF repeats without end. A frame time of 10 ms or less becomes 100 ms, as in web browsers.
- F11 switches full screen. Escape closes the program.
- Left and Right show the previous and the next file. Home and End show the first and the last file. The list wraps at both ends.
- The list has the order of File Explorer: symbols, numbers by value, letters. Accents and capital letters do not change the place. Hidden files, folders and other files are not in the list.
- The open file is always in the list, also when it is damaged or missing.
- A left drag moves a zoomed picture. The picture stops at its edges.
- A double click changes between fit and 100% at the pointer. `0` fits. `1` shows 100% at the center of the window.
- Each file shows upright. `R` turns the view right and `Shift+R` turns it left. A turn fits the picture again. The next file starts without a turn.
- The window title shows the file name and the position: `img2.jpg (2 of 7)`.
- A video starts at once, with sound. Space pauses it. It stops at its last frame, and Space then starts it again.
- A dropped file replaces the current file, and its folder becomes the list. The view starts fitted again. With many files, the program opens the first one.
- The Blood `image` package decodes a picture when it can. The Windows codecs decode the other kinds, such as HEIC and RAW.

## Measured numbers
Release build, 2026-12-28, 1280 x 800 window at 100% display scale. Middle value of 5 runs.
Measure again with `node tools/measure.mjs --runs 5 --wait 2 empty <files>`.

| Case | Private bytes | Working set | Window open | First picture |
|---|---|---|---|---|
| Empty window | 87 MB | 73 MB | 164 ms | - |
| 24 MP JPEG, 1 MB file | 118 MB | 105 MB | 162 ms | 248 ms |
| 24 MP JPEG, 10 MB file | 123 MB | 102 MB | 164 ms | 394 ms |
| Animated GIF, 320 x 240 | 98 MB | 90 MB | 157 ms | 162 ms |
| HEIC, 1280 x 854 | 115 MB | 99 MB | 244 ms | 323 ms |
| Video, 1280 x 720 H.264 with sound | 217 MB | 204 MB | 188 ms | 198 ms |
| Text message (3 runs) | 135 MB | 106 MB | 170 ms | - |

The memory includes the two neighbors in the folder of the file.
The time starts before Windows creates the process. It ends when the program gives the frame to Windows.

Video memory does not grow: it is 208 MB after 2 seconds and 207 MB after 7 seconds.
Playback uses 14% to 35% of one processor core. A paused video uses 0%.
About 120 MB of the video number is above the empty window. The decoder of Windows runs without the graphics card here.

### Steps through a folder
Measure again with `node tools/browse.mjs steps <file> <count>`. The time starts at the Right key. It ends when the program gives the new picture to Windows.

| Step to | Time | Remark |
|---|---|---|
| 24 MP JPEG, 10 MB file, decoded in advance | 8 ms | 235 ms without the second thread |
| The same photo with an EXIF turn | 14 ms | |
| The same photo, 0.07 seconds after the last step | 166 ms | the step waits for the running decode |
| Video, 1280 x 720 | 60 ms | the first video takes 0.2 seconds |

| Folder | Private bytes at the start | After 200 steps |
|---|---|---|
| Five 24 MP JPEG files | 124.3 MB | 124.4 MB |
| Two videos | 208.4 MB | 211.3 MB |
| Seven files of all kinds, at the same photo | 133.6 MB | 169.2 MB. It was 176.4 MB after 637 steps. |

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
