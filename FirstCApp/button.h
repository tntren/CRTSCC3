#ifndef buttonH
#define buttonH

#include <SDL.h>

// Config //
#define buttonCenter    -1
#define buttonHeldShade 211

// Types //
enum buttonId {
    playButton,
    settingsButton,
    buttonCount
};

typedef struct {
    SDL_Rect rect;
    int held;
} Button;

// Functions //
Button createButton(SDL_Window* window, int x, int y, int w, int h);
int canClickButton(Button* button, SDL_Event* event);
void drawButton(SDL_Renderer* renderer, Button* button);
void drawButtonOutline(SDL_Renderer* renderer, Button* button);

#endif