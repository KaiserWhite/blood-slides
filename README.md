# Blood-slides

A small, fast viewer for pictures and GIFs on Windows. It does not play videos.
Open one picture, for example with the button in the empty window. Then move through its folder with the arrow keys or the mouse.

## Install
1. Build the program: `npm run build`
2. Install it for your Windows account: `powershell -ExecutionPolicy Bypass -File install.ps1`
3. Open Settings > Apps > Default apps > Blood-slides, and choose the file types.

The installer needs no administrator rights. It does not change the default viewer itself, because Windows lets only the user do this.
Run it again after a new build. Close the program first.

## Remove
`powershell -ExecutionPolicy Bypass -File uninstall.ps1`

This removes the program, its Start menu shortcut and its registry entries. Your pictures stay.

## File types
JPEG, PNG, GIF, BMP, WebP, TIFF, HEIC, QOI, PPM and the RAW files of many cameras (DNG, CR2, CR3, NEF, ARW, ORF, RW2, RAF).
Windows needs its own codecs for HEIC and RAW. The Microsoft Store has them: "HEIF Image Extensions" and "Raw Image Extension".

## Keys
| Key | Action |
|---|---|
| `Ctrl+O` | Open a file |
| Left, Right | Previous or next file |
| Home, End | First or last file |
| Mouse wheel | Zoom at the pointer |
| Double click | Change between fit and 100% |
| `0`, `1` | Fit, 100% |
| `R`, `Shift+R` | Turn the view right or left. The file does not change. |
| `E` | Edit a copy: turn, crop, resize, change the format |
| `F` | Keep the film strip visible |
| F5 | Start or end the slideshow |
| F11 | Full screen |
| Delete | Move the file to the Recycle Bin |
| F7 | Copy the file to a folder |
| F8 | Move the file to a folder |
| `Ctrl+C` | Put the file on the clipboard |
| Escape | Close the edit panel, or the program |

Move the mouse to see the toolbar and the film strip.
You can also drop a file on the window.

## Slideshow
Press F5 or the play button in the toolbar. The show starts at the open picture and fills the screen.
Each picture stays 5 seconds and fades into the next one. Space pauses and continues. Left and Right change the picture. Escape, F5 or a click ends the show.

## Edit a copy
Press `E` or the crop button in the toolbar. The panel works for still pictures only.
1. Turn or flip the picture.
2. Drag on the picture to crop it. Drag a corner, an edge or the middle to change the crop. The shapes are free, original, 1:1, 4:3 and 16:9.
3. Type a width, a height or a percent value. "Keep shape" calculates the other side.
4. Choose JPEG, PNG, BMP or WebP. JPEG has a quality from 1 to 100.
5. Press `Ctrl+S` or "Save copy". Press Escape or "Cancel" to stop without a copy.

The copy is a new file next to the original: `photo (edited).jpg`, then `photo (edited 2).jpg`. The original never changes, and a copy never replaces a file.
A JPEG copy keeps the camera data, the place and the color profile. PNG and WebP copies keep the color profile only. A BMP copy keeps neither.
JPEG and BMP cannot be transparent, so transparent parts become white.
