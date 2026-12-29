# Design

## Name and theme
Blood-slides. A blood slide is a thin glass plate that you view under a microscope.
The app is the microscope: the picture is the specimen, and the app stays out of its way.

## Look
- Stage: near-black background. The picture gets all the space.
- Slides: a thumbnail looks like a glass slide, with a thin light edge and a label strip at one end.
- Accent: one deep red, used for the selected item and the focus ring only.
- Controls: hidden until the pointer moves. They fade out again.
- Control colors: plate `rgb(16, 16, 19)` at 92%, edge and hover `rgb(39, 39, 42)`, pressed `rgb(64, 64, 67)`, icons `rgb(250, 250, 250)`. The red accent is `rgb(178, 24, 36)`.
- Icons: lines on a grid of 24 x 24 units, 2 units wide, with round ends. `src/icons.blood` draws them.
- Open button: a circle of 72 units in the middle of a window without a picture. Its color is the hover color of the controls, and its icon has 32 units. It stays visible. A message shows 20 units above it.
- App icon: a glass slide with a drop of blood. `tools/make_icon.py` draws it.
- The controls show no text and no tooltips. Each button has a name for screen readers. Only the edit panel has words and numbers.
- Edit panel: 272 units wide, at the right side, in the plate color with a radius of 10. The space inside is 16 units, and 10 units separate the rows. Buttons and fields are 30 units high with a radius of 6. The text has 12 points.
- A chosen button of the panel is red. "Save copy" is not red, because the accent is for chosen items only.
- Crop rectangle: white lines, a thick mark at each corner, and thin lines at each third. The removed parts are dark, `rgb(10, 10, 12)` at 66%.
- Font: the Windows UI font. Numbers use tabular digits.

## Memory rules
- Decode an image at the size the screen needs. Decode full size only for 100% zoom or export.
- Keep the current image and its two neighbors. Release all others. Decode the neighbors at the size of the window.
- Do not decode a GIF or an animated WebP in advance.
- Keep one canvas for an animation, not all frames. An animated WebP can need one more buffer, for a frame that covers a part of the canvas.
- Read the first 64 bytes of a file first. Read all of it only when the `image` package knows the kind.
- Load only the visible thumbnails and 4 more on each side. Keep at most 64 thumbnails. `pkg/ui` allows 256 images.
- Start the thread of the film strip when the strip shows for the first time.
- Load library code and data only in library mode.
- Do not draw text in the plain picture view or in an empty window. The first text costs about 49 MB. `pkg/ui` keeps this memory until the program ends, also after the edit panel closes.
- The edit panel uses the photo on the screen for its preview. It loads the full picture only for a save and releases it after the save.

## Viewing rules
- A picture opens fitted to the window. A small picture stays at 100% and does not grow.
- The wheel zooms at the pointer. One notch changes the size by 26%. The limit is 16 screen pixels for one picture pixel.
- The smallest zoom is the fitted size. The picture then follows the window size again.
- A GIF repeats without end. An animated WebP repeats as the file says, and then its last frame stays.
- A frame time of 10 ms or less becomes 100 ms, as in web browsers.
- F11 switches full screen. Escape closes the program. When the edit panel is open, Escape closes only the panel.
- Left and Right show the previous and the next file. Home and End show the first and the last file. The list wraps at both ends.
- The list has the order of File Explorer: symbols, numbers by value, letters. Accents and capital letters do not change the place. Hidden files, folders and other files are not in the list.
- The open file is always in the list, also when it is damaged or missing.
- A left drag moves a zoomed picture. The picture stops at its edges.
- A double click changes between fit and 100% at the pointer. `0` fits. `1` shows 100% at the center of the window.
- Each file shows upright. `R` turns the view right and `Shift+R` turns it left. A turn fits the picture again. The next file starts without a turn.
- The window title shows the file name and the position: `img2.jpg (2 of 7)`.
- The program does not play videos. The list skips them. A video that the user opens shows the message for an unsupported file.
- A pointer movement shows the toolbar and the film strip. They hide after 2.5 seconds without movement. They stay while the pointer is on them and while the user drags the picture.
- The toolbar has these buttons: previous, next, fit, 100%, turn left, turn right, full screen, open, edit, slideshow, update, copy, move, delete. The edit button is gray when the panel cannot open. An empty space of 12 units separates the delete button. A window narrower than 616 units hides the update button. A window narrower than 576 units also hides the last three.
- The film strip shows the files around the open file. A click opens a file. The wheel over the strip scrolls it and does not zoom. When another file opens, the strip moves to it.
- `F` keeps the film strip visible. `F` again lets it hide. A folder with one file has no strip.
- A dropped file replaces the current file, and its folder becomes the list. The view starts fitted again. With many files, the program opens the first one.
- The open button and `Ctrl+O` show the file dialog of Windows. It starts at the folder of the open file. The chosen file opens as a dropped file does. A cancel changes nothing.
- The open button does not show while a file still loads.
- The Blood `image` package decodes a picture when it can. The Windows codecs decode the other kinds, such as HEIC and RAW.

## Slideshow rules
- `F5` or the play button starts the show at the open picture. The order is the order of the folder, and it starts again at the end.
- The show fills the screen with the stage color and one picture. It draws no text and no controls. The pointer hides after 1 second without movement.
- Each picture stays 5 seconds. A cross-fade of 1 second follows. Each picture has its own fit and its own turn.
- Space pauses. Left and Right change the picture at once. Escape, `F5` and a click end the show. All other keys do nothing.
- The PC and the screen stay awake while the show runs, not during a pause.
- A damaged or missing file is skipped. The show ends when no file can be shown.
- Hold at most two decoded pictures. Use no processor time between two fades for a still picture.
- After the show, the window has its old size and state, and the last picture stays open.

## File action rules
- Delete moves the file to the Recycle Bin. F7 copies it to a folder. F8 moves it to a folder. `Ctrl+C` puts it on the clipboard.
- The Windows shell does the work and asks its own questions. The program never replaces or permanently deletes a file without a question from Windows.
- After a delete or a move, the next file shows. After the last file, the first file shows. An empty list gives an empty window.
- A cancel changes nothing. A failure changes nothing and shows a message.
- An action applies only to the file on the screen. A held Delete key deletes one file only. The window ignores new actions while Windows asks a question. It ignores all keys and clicks while a dialog for a folder or a file is open.
- The folder dialog starts at the last chosen folder until the program ends.
- Load the code for these actions at the first use.

## Update rules
- An installed copy checks once a day, 1 second after the first picture or the empty window shows. An open program looks at the clock each hour. Other copies check only after `Ctrl+U` or the button.
- A check never blocks the window. The automatic check shows nothing when there is no update, no network or an error.
- A manual check always gives a message. The window title shows a manual check and a download.
- The program never installs without a question. "Later" is the first choice, because the question can come while the user presses keys.
- A question waits for the end of the slideshow, the edit panel, a dialog, a file action and a drag.
- Windows draws the question and the messages, so they need no text memory of `pkg/ui`.
- The program accepts only a newer version, only from the fixed release address, only over HTTPS, and only with a correct SHA-256. No option or variable changes the address.
- The program holds the checked file open until the setup starts, so no other program can change it.
- The largest API answer is 1 MB. The largest setup file is 64 MB.
- The SHA-256 comes from GitHub, the same place as the file. It finds a damaged download. It does not protect against a stolen GitHub account.

## Edit rules
- The original file never changes. A save always makes a new file next to it, with the first free name: `photo (edited).jpg`, `photo (edited 2).jpg`.
- The panel opens for a still picture only. While it is open, the other keys, the toolbar and the film strip do not work.
- The order is always: turn, crop, resize. The crop and the size move with a later turn.
- The turn of the view is the first turn of the copy.
- The panel shows the size of the result before the save. A number that is not legal shows a message and stops the save.
- The first format is the format of the original. A file that the program cannot write becomes a JPEG. The first quality is 90.
- A JPEG copy keeps the photo data and the RGB color profile. Its orientation is 1. PNG and WebP copies keep the RGB color profile.
- Transparent parts become white in JPEG and BMP. PNG and WebP keep them.
- A failure shows a message, keeps the panel open and leaves no file.
- After a save, the new file is in the list and on the screen.

## Transparency
- Mix transparent pixels with the stage color before the upload. Use the stored sRGB values, as web browsers do. `pkg/ui` mixes in linear light, which makes soft edges too bright.
- Do not copy an opaque picture for this.

## Measured numbers
Version 0.1.1 on Blood 0.0.26: 89 MB private bytes and 76 MB working set for the empty window, 122 MB private bytes for a 24 megapixel photo, 3.1 MB program file. The table shows version 0.1.0.

Release build, 2026-12-29, 1280 x 800 window at 100% display scale. Middle value of 5 runs.
Measure again with `node tools/measure.mjs --runs 5 --wait 2 empty <files>`.

| Case | Private bytes | Working set | Window open | First picture |
|---|---|---|---|---|
| Empty window | 87 MB | 74 MB | 172 ms | - |
| 24 MP JPEG, 1 MB file | 120 MB | 106 MB | 164 ms | 258 ms |
| 24 MP JPEG, 10 MB file | 123 MB | 102 MB | 186 ms | 421 ms |
| Animated GIF, 320 x 240 | 105 MB | 96 MB | 165 ms | 169 ms |
| HEIC, 1280 x 854 | 115 MB | 103 MB | 256 ms | 349 ms |
| Text message for an unsupported file (2026-12-28) | 144 MB | 113 MB | 187 ms | - |

The memory includes the two neighbors in the folder of the file. One neighbor of the GIF is the 24 MP JPEG.
The time starts before Windows creates the process. It ends when the program gives the frame to Windows.

### Animated WebP
File with 120 frames of 1920 x 1080, 25 frames per second. One run.

| Value | Number |
|---|---|
| Private bytes 2 seconds after the start | 130.6 MB |
| Private bytes after 3 plays, and after 5 plays | 130.6 MB |
| Processor time for one second | 90 ms |
| Decode time for one frame | 0.9 ms |

### Controls
Folder with 300 photos and one GIF. Measure again with `node tools/controls.mjs memory <file>` and `node tools/controls.mjs rest <file>`.

| Case | Private bytes |
|---|---|
| Controls never shown | 134.7 MB |
| Controls shown | 136.9 MB |
| Film strip scrolled through all files, 64 thumbnails | 138.7 MB |
| The same scroll 3 more times | 139.1 MB |

A still picture with hidden controls uses 16 ms of processor time in 20 seconds. The window wakes about every 2 seconds. `pkg/ui` sets this limit.

### Edit panel
Version 0.2.0, 6000 x 4000 JPEG with an EXIF turn. Measure again with `uvx --with pillow python tools/edit.py`.

| Case | Private bytes |
|---|---|
| Before the panel | 120 MB |
| Panel open | 166 MB |
| Panel closed | 187 MB |
| Panel closed after 8 more uses | 186 MB |
| Largest value in a save with a turn, JPEG | 288 MB |
| The same, PNG | 380 MB |
| The same, WebP | 461 MB |
| Photo on the screen after 8 saves | 180 MB |

About 49 MB of the difference after the panel is the text. The program releases the full picture after each save.

### Steps through a folder
Measure again with `node tools/browse.mjs steps <file> <count>`. The time starts at the Right key. It ends when the program gives the new picture to Windows.

| Step to | Time | Remark |
|---|---|---|
| 24 MP JPEG, 10 MB file, decoded in advance | 8 ms | 235 ms without the second thread |
| The same photo with an EXIF turn | 14 ms | |
| The same photo, 0.07 seconds after the last step | 166 ms | the step waits for the running decode |

| Folder | Private bytes at the start | After 200 steps |
|---|---|---|
| Five 24 MP JPEG files | 124.3 MB | 124.4 MB |
| 300 photos and one GIF | 133.6 MB | 135.6 MB. It was also 135.6 MB after 300 steps. |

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
