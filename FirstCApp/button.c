#include "button.h"

// Creation //
Button createButton(SDL_Window* window, int x, int y, int w, int h) {
    int screenW, screenH;
    SDL_GetWindowSize(window, &screenW, &screenH);

    Button button;
    button.rect.w = (w <= 0) ? 150 : w;
    button.rect.h = (h <= 0) ? 75 : h;
    button.rect.x = (x == buttonCenter) ? (screenW - button.rect.w) / 2 : x;
    button.rect.y = (y == buttonCenter) ? (screenH - button.rect.h) / 2 : y;
    button.held = 0;
    return button;
}

// Input //
int canClickButton(Button* button, SDL_Event* event) {
    if (event->button.x >= button->rect.x && event->button.x <= (button->rect.x + button->rect.w) &&
        event->button.y >= button->rect.y && event->button.y <= (button->rect.y + button->rect.h)) {
        return 1;
    }
    return 0;
}

// Drawing //
void drawButton(SDL_Renderer* renderer, Button* button) {
    int shade = button->held ? buttonHeldShade : 255;
    SDL_SetRenderDrawColor(renderer, shade, shade, shade, 180);
    SDL_RenderFillRect(renderer, &button->rect);
}

void drawButtonOutline(SDL_Renderer* renderer, Button* button) {
    int mx, my;
    SDL_GetMouseState(&mx, &my);
    SDL_Point mouse = { mx, my };

    if (SDL_PointInRect(&mouse, &button->rect)) {
        SDL_SetRenderDrawColor(renderer, 255, 0, 0, 255);
        for (int i = 0; i < 3; i++) {
            SDL_Rect r = {
                button->rect.x + i,
                button->rect.y + i,
                button->rect.w - i * 2,
                button->rect.h - i * 2
            };
            SDL_RenderDrawRect(renderer, &r);
        }
    }
}