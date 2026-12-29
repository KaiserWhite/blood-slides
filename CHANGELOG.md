# Changelog

## 0.2.2 (2026-12-29)
Purpose: install the program with one file, and get a new version without a manual build or copy.

### Added
- Setup program (`installer/blood-slides.iss`, `tools/installer.mjs`). `npm run installer` builds one `.exe` file. It installs for the current user and needs no administrator rights.
- Check for a new version (`src/update.blood`, `src/updater.blood`, `win/update.c`, `win/https.c`). An installed copy checks GitHub once a day and asks before it installs. `Ctrl+U` and a toolbar button check now.
- SHA-256 check of the downloaded setup file. The program deletes a file that does not match.
- `tools/release.mjs`. Purpose: publish the setup file. Without `--yes`, it only prints what it would do.
- `tests/update_check.blood` and `tools/update.py`. Purpose: check the download, the dialogs and the daily check on a hidden desktop. `npm test` does not run them.

### Changed
- The version number is in `package.blood` and in `src/update.blood`. `tools/installer.mjs` stops when they differ.
- The toolbar has one more button. A window narrower than 616 units hides it first, so the file buttons stay as before.

### Decisions
- Releases are in a separate public repo. Purpose: the program needs no password, and the source code stays private.
- The public text of a release is the "Purpose:" line of its section here. The rest names files of the private repo.
- WinHTTP and BCrypt of Windows do the network and the SHA-256. Windows loads them at the first check.
- The program looks at the clock each hour while it is open. Purpose: a window that stays open for days also finds a new version.

### Measured
- Private bytes of an empty window: 91 MB without a check, 93 MB after a silent check. A check with `Ctrl+U` and its message also adds about 2 MB.

### Known limits
- The setup file has no signature. Windows shows a warning after a download with a web browser.
- After an update, the program starts with an empty window. It does not open the last picture again.
- The setup file of a finished update stays in the folder for temporary files.
- An update closes all open Blood-slides windows. An edit that is not saved in a different window is lost.

## 0.2.1 (2026-12-29)
Purpose: watch the pictures of a folder without a key press for each one.

### Added
- Slideshow (`src/slideshow.blood`, `src/show.blood`). `F5` or a toolbar button starts it at the open picture. Each picture stays 5 seconds and changes with a soft cross-fade of 1 second. The list starts again after the last picture. Space pauses, Left and Right change the picture, and Escape, `F5` or a click ends it.
- Full screen, a hidden mouse pointer and a PC that stays awake during the show (`win/show.c`). A pause lets the PC sleep. The window gets its old size and state back.
- A GIF or an animated WebP moves during the show and finishes its loop when the rest is shorter than 30 seconds (`src/loops.blood`).
- `tests/show_check.blood` and `tools/show.py`. Purpose: check the show in the real window. `npm test` does not run them.

### Fixed
- PNG and WebP copies keep the color profile (`src/profile.blood`). Before, a wide-color photo could look paler in these copies.

### Measured
- 24 megapixel photos on a 3440 x 1440 screen: 128 MB private bytes in the window, at most 300 MB during the show, 157 MB after the first show. Later shows leave 207 MB, and more shows do not increase it. Full screen alone, without a show, gives 196 MB.
- Processor time for a still picture between two fades: less than 3 ms in 3 seconds. One fade: 75 to 85 ms.
- Program file: 3.5 MB.

### Known limits
- Memory stays higher after a show than before it.
- The check of the sleep setting reads a flag that all programs share. `tools/show.py` prints `skip` when a different program holds it.

## 0.2.0 (2026-12-29)
Purpose: make a small change to a picture without a different program, and never risk the original.

### Added
- Edit panel (`src/tools.blood`, `src/edit.blood`). Purpose: turn, flip, crop and resize a picture, and choose the format. The key `E` and a toolbar button open it for a still picture. Escape closes it and changes nothing.
- Crop with the mouse (`src/crop.blood`). The shapes are free, original, 1:1, 4:3 and 16:9.
- Save a copy (`src/export.blood`). The copy is a new file next to the original. The new file then shows in the window and in the list.
- Photo data in JPEG copies (`src/exif.blood`, `win/exif.c`). Purpose: a copy keeps the camera, the time, the exposure, the place and the color profile. The orientation becomes 1 and the size becomes the new size. The old preview picture is removed, because it shows the picture before the edit.
- `tests/edit_check.blood` and `tools/edit.py`. Purpose: use the panel in the real window, and compare each copy with the result of Pillow. `npm test` does not run them.

### Changed
- The program turns the pixels on the screen by a pose, which can also flip them. Before, it knew only the four turns.
- A held Escape key counts one time. Purpose: the key press that closes the panel must not also close the program.

### Decisions
- The preview uses the photo that is already on the screen. The full picture loads only during a save.
- A save runs on its own thread. Purpose: the window still moves and draws. The thread exists only during the save.
- Windows creates the new file only when its name is free. So the program cannot replace a file, also when a different program makes the same name at the same time. After a failure, the program removes the incomplete file.
- The crop runs before the turn in memory. The result is the same, and the turn needs less memory.
- A copy of `photo (edited).jpg` gets the name `photo (edited 2).jpg`, not `photo (edited) (edited).jpg`.
- A color profile for gray or CMYK pictures does not go to the copy, because the copy always has RGB pixels.

### Measured
- 24 megapixel photo: 120 MB private bytes before the panel, 166 MB with the panel, 187 MB after the panel closes. 8 more uses do not increase it.
- Save of 24 megapixels with a turn: at most 288 MB as JPEG, 380 MB as PNG, 461 MB as WebP. The save needs 0.3, 1.1 and 0.7 seconds.
- All PNG, BMP and WebP copies without a new size have a difference of 0. The JPEG copies lose no more detail than those of Pillow at the same quality.
- Program file: 3.5 MB (3.1 MB before).

### Known limits
- The panel shows the size of the result in pixels. It does not calculate the size of the file.
- PNG, BMP and WebP copies have no photo data and no color profile. A photo with a wide color profile can show paler colors in these formats.
- A JPEG copy is encoded again, so it loses a little detail.
- WebP copies have no loss, so their files are large.

## 0.1.1 (2026-12-29)
Purpose: open a picture with the mouse when the window is empty, and give the program its own icon.

### Added
- Open button (`src/panel.blood`, `src/main.blood`). Purpose: load a picture without drag and drop. It shows in the middle of an empty window and below a message. The toolbar has it too. `Ctrl+O` does the same.
- File dialog of Windows (`win/files.c`). It lists the picture types of `src/folder.blood`, or all files. It starts at the folder of the open file. The folder dialog uses the same code.
- Icon (`assets/blood-slides.ico`). `tools/make_icon.py` draws it, and `package.blood` puts it in the program. The title bar, the taskbar and the installed file types show it.
- `tests/open_check.blood` and `tools/open.py`. Purpose: check the button, the dialog and the icon in the real window. `npm test` does not run them.

### Changed
- The window ignores all keys and clicks while a file dialog or a folder dialog is open. Purpose: a second key press must not open a second dialog or close the program.

### Decisions
- `pkg/ui` loads the icon from the program file. So `win/` needs no code for the icon.
- The project uses Blood 0.0.26, because the PC moved to it. `package.lock` has the new packages.
- TIFF files and camera RAW files stay with the Windows codecs (`src/picture.blood`, `is_tiff`). The `image` package of 0.0.26 reads TIFF, but it gives a RAW file as a plain TIFF and does not turn it.

### Measured on Blood 0.0.26
- Empty window: 89 MB private bytes (87 MB before).
- 24 megapixel photo: 122 MB private bytes.
- Program file: 3.1 MB (2.9 MB before).
- Turned JPEG, TIFF and DNG files show upright. Transparent and animated files have a difference of 0.

## 0.1.0 (2026-12-29)
Purpose: use Blood-slides as the default picture viewer of Windows.

### Added
- File actions (`src/actions.blood`, `win/files.c`). Purpose: clean up a folder while you look at it. Delete moves the file to the Recycle Bin. F7 copies and F8 moves the file to a folder. `Ctrl+C` puts the file on the clipboard.
- Toolbar buttons for copy, move and delete. The delete button has a space before it. Purpose: a click on an arrow button must not delete a file.
- `install.ps1` and `uninstall.ps1`. Purpose: show the program in "Open with" and in Settings > Default apps. The installer records each registry key and folder that it makes, so the uninstaller removes only those.
- `README.md`. Purpose: explain the keys and the installation.
- QOI and PPM files are in the folder list.
- `tests/files_check.blood` and `tests/mix_check.blood`. Purpose: check the file actions and the colors in the real window. `npm test` does not run them.

### Changed
- Transparent pixels are mixed with the stage color before the upload (`src/mix.blood`). Purpose: soft edges and shadows look the same as in a web browser. The largest difference in the test pictures is 0.

### Fixed
- After a delete or a move, the program releases the picture and the thumbnail of the file. A deleted file cannot show again.

### Decisions
- The Windows shell does each file action. Purpose: the questions, the progress and Undo are the same as in File Explorer. Windows asks before it replaces a file, and it warns before it deletes a file that cannot go to the Recycle Bin.
- `win/files.c` opens the folder dialog itself. `ui.desktop` of Blood has this function, but a program with `ui.desktop` does not link on Windows. The compiler refuses `win/desktop_win.c`: "inline assembly keyword `__asm__` is not allowed on MSVC x86 targets".
- The window ignores the delete, copy and move commands and mouse clicks while Windows asks a question about a file. Purpose: a late key press must not delete the next file.

### Known limits
- The RAW types except DNG were not tested with a camera file. Windows reports a codec for each type.
- The program has no icon. Its files show the picture icon of Windows. Version 0.1.1 fixes this.

## 0.0.5 (in progress, 2026-12-28)
Purpose: an animated WebP moves, as a GIF does.

### Added
- Animated WebP (`src/webp.blood`). Purpose: show the correct frames at the correct times. The program finds the frames in the file and applies the blend, the clear and the transparency. The `image` package decodes each frame as a still WebP.
- The animation repeats as the file says. After the last play, the last frame stays and the timer stops.
- `tests/webp_check.blood`. Purpose: compare the frames of a file with reference pictures. `npm test` does not run it.

### Changed
- GIF and animated WebP use the same playback code (`Movie` in `src/picture.blood`).

### Decisions
- The parser is in Blood and does not use the Windows codec (WIC). Purpose: no new C code, and the same result on each PC. WIC needs a WebP codec from Windows, and the program would still have to draw the frames on a canvas.

### Known limits
- The program ignores the background color of the file, as web browsers do.
- A file that ends too early shows the message for a damaged file. It does not show its first frames.
- Damage in a later frame stops the animation at the last good frame. No message shows.
- `pkg/ui` mixes half-transparent pixels in linear light. Web browsers do not. Soft edges and shadows of a PNG or WebP look brighter than in other viewers. Version 0.1.0 fixes this.

## 0.0.4 (in progress, 2026-12-28)
Purpose: a picture and GIF viewer that is as small and efficient as possible, with controls for the mouse.

### Removed
- Video: playback, sound, pause, the Media Foundation code (`win/video.c`), its libraries and its file name endings. Purpose: less code and less memory. The program shows pictures and GIFs only.
- The Space key. It only paused videos.

### Added
- Toolbar (`src/panel.blood`, `src/controls.blood`, `src/icons.blood`). Purpose: use the program with the mouse only. It has previous, next, fit, 100%, turn left, turn right and full screen.
- Film strip (`src/strip.blood`, `win/thumb.c`). Purpose: see the files around the open file and open one with a click. Windows makes the thumbnails on a separate thread, so the window does not wait.
- `F` keeps the film strip visible.
- `tests/controls_check.blood` and `tools/controls.mjs`. Purpose: check the buttons, the film strip, the memory and the processor time in the real window. `npm test` does not run them.
- `THIRD_PARTY.md`. Purpose: list the work of other people.

### Changed
- The folder list skips videos. A video that the user opens shows the message for an unsupported file.
- The program reads the first 64 bytes of a file before it reads all of it. Purpose: a large video or RAW file does not enter memory.

### Fixed
- Memory no longer rises by 40 MB in a mixed folder. It stays near 136 MB for 300 steps. Only folders with videos showed this rise.

### Known limits
- Windows also stores the thumbnails in its own cache on the disk, as it does for File Explorer.
- An animated WebP shows its first frame only.

## 0.0.3 (in progress, 2026-12-28)
Purpose: open one file, then move through its folder with the keyboard. Show each photo and video upright.

### Added
- Folder list (`src/folder.blood`). Purpose: Left, Right, Home and End show the other files in the order of File Explorer. The list wraps. A dropped file makes its folder the new list.
- Window title with the position, for example `img2.jpg (2 of 7)`.
- Pan and zoom (`src/browse.blood`). Purpose: a left drag moves a zoomed picture. A double click changes between fit and 100%. `0` fits. `1` shows 100%.
- Upright pictures (`src/orient.blood`). Purpose: apply all eight EXIF orientations of a JPEG. The parser never reads past the data.
- Orientation of RAW and TIFF (`win/wic.c`). Purpose: the Windows codecs for these files do not turn the picture. The HEIF codec turns it, so the program does not turn a HEIC file again.
- View turns. `R` turns right and `Shift+R` turns left. The file does not change.
- Decode in advance (`src/neighbors.blood`). Purpose: a detailed 24 megapixel JPEG needed 235 ms for one step. A second thread now decodes the next and the previous file. One step then takes 8 ms.
- `tests/browse_check.blood` and `tools/browse.mjs`. Purpose: check the keys, the mouse, the orientation, the step time and the memory in the real window. `npm test` does not run them.

### Changed
- Media Foundation starts at the first video and stays until the program ends. Purpose: the step from a video to a photo took 220 ms. It now takes 16 ms.
- `src/native.blood` has two groups of C functions. Purpose: the second thread can call the picture codecs only.
- `--probe-wic` also prints the orientation.

### Checked
- Windows already applies the rotation tag of a video. The program does not turn a video itself.

### Known limits
- Memory rises by about 40 MB in a folder that mixes videos and photos. It stops near 175 MB. Folders with only photos, or with only videos, do not show this. The cause is not known.
- RAW was tested with a DNG file made for the test, not with a camera file.
- The program does not read the orientation of PNG and WebP files.
- The list does not change when another program adds or removes a file. Open the file again to read the folder again.
- The first step after a fast key press can wait for the decode that runs at that time.
- A file that another program deleted can still show once, from the picture that was decoded in advance. The delete command of version 0.1.0 releases that picture.

## 0.0.2 (in progress, 2026-12-28)
Purpose: play videos, open HEIC and RAW, and open a file that the user drops on the window.

### Added
- Video with sound (`win/video.c`). Purpose: play a video in the same window as pictures. It uses `IMFMediaEngine` from Windows Media Foundation in frame-server mode. Space pauses.
- Windows picture codecs (`win/wic.c`). Purpose: open files that the `image` package cannot read. `--probe-wic <file>` prints the size.
- Drag and drop (`win/drop.c`). Purpose: open a file without a restart. `pkg/ui` has no drag and drop on Windows, so the program adds its own window message function.
- `src/native.blood`. Purpose: keep all calls to C code in one file.
- `tests/native_tests.blood`. Purpose: test the C code with the real Windows codecs.

### Fixed
- ASF and MPEG files now open as videos. Purpose: Dillon's list of video types includes ASF.

### Changed
- The complexity check uses exactly `lizard` 1.26.2. This version counts each `match` arm after the first. Each run checks this count with a sample. The check also covers the C files.

### Known limits
- RAW has no test with a real camera file. Windows must have a codec for the camera.
- The program does not handle the rotation tag of a video. No test covers a rotated video.
- A video has no position bar and no volume control.
- An animated WebP shows its first frame only. The `image` package does not animate WebP. Version 0.1.0 must fix this.
- The program recognizes a video by the end of its file name.
- `blood test` does not store results between runs. It does not accept `/DELAYLOAD` in its cache, but the build does.

## 0.0.1 (2026-12-28)
Purpose: prove that Blood can make a light Windows preview app for images, GIFs and videos.

### Added
- Image window (`src/main.blood`). Purpose: show one picture with fit, wheel zoom, F11 and Escape. It opens no console window.
- Fit and zoom math (`src/view.blood`) and decoding (`src/picture.blood`). Purpose: keep the logic in pure functions that tests can check.
- Reduced-size JPEG decode. Purpose: a large photo uses only the memory that the window needs. The program decodes again when a zoom or a larger window needs more detail.
- GIF playback. Purpose: play a GIF with one frame in memory.
- `npm run build` and `npm test`. The test command runs the type check, lint, the tests and the complexity check.
- `tools/complexity.mjs`. Purpose: refuse a function with complexity above 10. It also fails when `lizard` misses a function.
- `tools/measure.mjs`. Purpose: report memory use and open time. DESIGN.md has the numbers.
- `tests/window_check.blood`. Purpose: open the real window, send input and save screenshots. Run it by hand. `npm test` does not run it.

### Fixed
- A damaged picture now shows its message. Before, the window stayed black because nothing redrew it.

### Known limits
- The program ignores the rotation tag of a photo. The `image` package does not apply it.
- The largest picture is 67 million pixels. This is a limit of the `image` package.
- A decode stops the window until it ends. This is visible when a zoom needs the full size of a large photo.
