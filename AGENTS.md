# Blood-slides

A Windows preview app for images, GIFs and videos, written in the Blood language.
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

## Rules
- One writer works in this repo at a time.
- Do not commit, push or delete without Dillon's word.
- Comment each section for a novice programmer and another AI agent. Use short subject, verb, object sentences.
- Functions stay at cyclomatic complexity 10 or lower.
- Do not patch Blood or `pkg/ui`. Report a fault in them.
