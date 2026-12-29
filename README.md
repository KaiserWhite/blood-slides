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
| `F` | Keep the film strip visible |
| F11 | Full screen |
| Delete | Move the file to the Recycle Bin |
| F7 | Copy the file to a folder |
| F8 | Move the file to a folder |
| `Ctrl+C` | Put the file on the clipboard |
| Escape | Close |

Move the mouse to see the toolbar and the film strip.
You can also drop a file on the window.
