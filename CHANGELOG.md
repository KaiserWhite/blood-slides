# Changelog

## 0.0.1 (in progress, 2026-12-28)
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
- The complexity check counts a `match` as one branch.
