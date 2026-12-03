# CRTSCC3

Random C app, does nothing except for a fake crash at the end and an image zooming in and out to the song.

## Warning

Clicking the button in the bottom center of the screen ("Play" in Arabic I think) triggers the fake crash, and the window stops responding afterward. To close it, press Ctrl+Shift+Esc and end `CRTSCC3.exe` in Task Manager.
(or try alt tabbing / the Win + Tab key to swap to a second desktop and open task manager from there)

## Building

- Visual Studio 2026
- SDL2, SDL2_ttf and SDL2_mixer

Point the projects include and library directories at your SDL2 install, and keep the SDL DLLs next to the exe.


## Credits

- Noto Sans Arabic, SIL Open Font License
- SDL2, SDL2_ttf and SDL2_mixer, zlib license
