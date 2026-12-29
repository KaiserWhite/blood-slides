# Changelog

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
