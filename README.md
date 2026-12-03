# CRTSCC3

Random C app, does nothing except for a fake crash at the end and an image zooming in and out to the song.

## Warning

Clicking the button in the bottom center of the screen ("Play" in Arabic I think) triggers the fake crash, and the window stops responding afterward. To close it, press Ctrl+Shift+Esc and end `CRTSCC3.exe` in Task Manager.
(or try alt tabbing / the Win + Tab key to swap to a second desktop and open task manager from there)

## AI Usage
I made this partially with AI because I don't know everything about it, and mainly just asked it questions on how to use certain things in how C works or SDL2, for example:
"how do i make this image partially transparent `code block here`".

## Building

- Visual Studio 2026
- SDL2, SDL2_ttf and SDL2_mixer

Point the projects include and library directories at your SDL2 install, and keep the SDL DLLs next to the exe.

## Required files (not included)

The build needs to sound headers that aren't in the repo because the audio is copyrighted, create them yourself from audio files you have the right to use:

1. Convert each audio file to a C array with https://notisrac.github.io/FileToCArray/
2. Save the output in `FirstCApp/` folder (root) with these exact names:

| `FirstCApp/halo.h` | `static const unsigned char song[] = { ... };` |
| `FirstCApp/error.h` | `static const unsigned char Windows_95_error_QuickSounds_com[] = { ... };` |

Both files are in `.gitignore`, so they won't be commited. The project won't compile until they exist
## Credits

- Noto Sans Arabic, SIL Open Font License
- SDL2, SDL2_ttf and SDL2_mixer, zlib license
