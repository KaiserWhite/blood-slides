# Blood-slides

A small Windows viewer for pictures and GIFs, written in the Blood language. It does not play videos.
It replaces the default viewer. A photo library like Picasa comes later.

## Read first
- `DESIGN.md` for the look and the memory rules.
- `CHANGELOG.md` for what changed and why.
- `blood guide`, `blood guide ui`, `blood guide ffi`, `blood guide packages`.

## Build on this PC
Blood needs these settings. `tools/blood.mjs` sets them, so run Blood as `node tools/blood.mjs <arguments>`, or use `npm test` and `npm run build`.
- `blood.exe`: `%LOCALAPPDATA%\Programs\Blood\bin`
- `BLOOD_CC`: `%USERPROFILE%\scoop\apps\llvm\current\bin\clang.exe`
- The Windows SDK in `C:\Program Files (x86)` is too old for `pkg/ui`. Set `INCLUDE` and `LIB` to the MSVC 14.29.30133 folders and to `%USERPROFILE%\Tools\winsdk-10.0.26100`.

## Code map
- `src/main.blood`: window, input, main loop. `src/view.blood`: fit and zoom math. `src/picture.blood`: decoding in Blood.
- `src/webp.blood`: the frames of an animated WebP. `src/picture.blood` plays GIF and WebP with the same code.
- `tests/webp_check.blood`: compares the frames of a WebP file with reference pictures. Its first lines show the command.
- `src/browse.blood`: arrow keys, mouse drag, zoom keys and turns. It has the same namespace as `src/main.blood`.
- `src/folder.blood`: the file list and the natural order. `src/orient.blood`: the EXIF tag and the turn of pixels.
- `src/panel.blood`: draws the toolbar and the film strip, and handles their messages. It has the same namespace as `src/main.blood`.
- `src/controls.blood`: when the controls show, and where they are. `src/icons.blood`: the drawn icons.
- `src/strip.blood`: the film strip, its thumbnails and its thread.
- `src/neighbors.blood`: picture headers, decoding, and the second thread that decodes the two neighbors.
- `src/actions.blood`: open, delete, copy, move and clipboard. It has the same namespace as `src/main.blood`. `win/files.c` calls the Windows shell.
- `src/tools.blood`: the edit panel: its drawing, its messages, and the start of a save. It has the same namespace as `src/main.blood`.
- `src/edit.blood`: the settings of the panel, the size of the result and the name of the copy. `src/crop.blood`: the crop math.
- `src/export.blood`: makes the copy on its own thread. `src/exif.blood`: the photo data of a JPEG copy. `src/profile.blood`: the color profile of a PNG or WebP copy.
- `src/slideshow.blood`: the slideshow in the window. It has the same namespace as `src/main.blood`. `src/show.blood`: its order, time and fade rules. `src/loops.blood`: the loop time of an animation. `win/show.c`: the pointer, the window place and the sleep setting.
- `tools/show.py`: builds and runs `tests/show_check.blood`, then checks the window states and the cost of a show. Run it with `uvx --with pillow python tools/show.py`. It opens full screen windows.
- `tools/edit.py`: builds and runs `tests/edit_check.blood`. It checks the edit panel in the real window, compares the copies with Pillow and measures memory. Run it with `uvx --with pillow python tools/edit.py`.
- `src/update.blood`: the version number, the release address, and the rules for a new version. `src/updater.blood`: the check, the question and the installation in the main loop. It has the same namespace as `src/main.blood`.
- `win/https.c`: gets a file over HTTPS. `win/update.c`: the thread of a request, the SHA-256, the dialogs, the start of the setup and the time of the last check.
- `tools/update.py`: checks the download, the dialogs and the daily check on a hidden desktop. It uses the network. Its first lines show the commands.
- `installer/blood-slides.iss` and `tools/installer.mjs`: build the setup file. `tools/version.mjs`: reads the version and compares its two places. `tools/release.mjs`: publishes a release.
- `src/mix.blood`: mixes transparent pixels with the stage color. It also has the stage color.
- `tests/files_check.blood`: checks the file actions in the real window. It puts its own small files in the Recycle Bin. Its first lines show the command.
- `tools/open.py`: builds and runs `tests/open_check.blood`, and answers its dialogs. It checks the open button, `Ctrl+O`, the file dialog and the icon in the real window. Run it with `uvx python tools/open.py`.
- `tools/make_icon.py`: draws `assets/blood-slides.ico`. `package.blood` puts the icon in the program.
- `tests/mix_check.blood`: compares transparent pictures in the real window with the mix of a web browser.
- `install.ps1`, `uninstall.ps1`: install and remove the program for the current user. Both have the same list of file types. For a test, give all three parameters.
- `tools/browse.mjs`: builds and runs `tests/browse_check.blood`. It checks keys, orientation, step time and memory in the real window.
- `tools/controls.mjs`: builds and runs `tests/controls_check.blood`. It checks the buttons, the film strip, memory and processor time in the real window.
- `src/native.blood`: the bridge to the C code in `win/`. `win/native.h` describes each C function.
- `win/wic.c`: Windows picture codecs. `win/exif.c`: photo data of HEIC, RAW and TIFF. `win/wic.h`: what these two files share. `win/thumb.c`: Windows thumbnails. `win/drop.c`: drag and drop, and the block on keys during a file action or a dialog. `win/files.c`: file actions, and the dialog for a folder or a file.
- The second thread, the thread of the film strip and the thread of a save can call only the functions in the `Codec` group of `src/native.blood`. These C functions must not use shared data.
- A new C function needs a line in `win/native.h` and in `src/native.blood`. A new C file needs a line in `package.blood`.

## Make a release
Releases are in this repo, `KaiserWhite/blood-slides`. The repo is public, so commit no secret and no personal file.
1. Set the same new version in `package.blood`, `VERSION` in `src/update.blood`, and `package.json`. Write the first section of `CHANGELOG.md`. It becomes the public release notes.
2. Run `npm test`, `npm run build` and `npm run installer`. Install [Inno Setup](https://jrsoftware.org/isinfo.php) once with `scoop install inno-setup`.
3. Run `node tools/release.mjs`. It checks the setup file and prints what it would do.
4. Run `node tools/release.mjs --yes` only with Dillon's word. It publishes the release with `gh`.

## Rules
- One writer works in this repo at a time.
- Do not commit, push or delete without Dillon's word.
- Comment each section for a novice programmer and another AI agent. Use short subject, verb, object sentences.
- Functions stay at cyclomatic complexity 10 or lower.
- Do not patch Blood or `pkg/ui`. Report a fault in them.
