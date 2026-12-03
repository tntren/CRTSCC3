// Window //
#define windowWidth  740
#define windowHeight 480

// Text //
#define FONT_SIZE 28

// Audio //
#define AUDIO_FREQUENCY  44100
#define AUDIO_CHUNK_SIZE 512
#define BASS_CUTOFF_HZ   150.0f

// Zoom //
#define BASE_ZOOM     0.1f
#define ZOOM_MAX      2.6f
#define BACKDROP_ZOOM 1.5f      // always bigger than window

#define ZOOM_ATTACK_RATE  50.0f
#define ZOOM_RELEASE_RATE 12.0f

// Breathing //
#define BREATH_SMOOTH_RATE 1.2f
#define BREATH_SCALE       12.0f

// Beat spikes //
#define SPIKE_SENSITIVITY 1.15f
#define SPIKE_MIN_RISE    0.006f
#define SPIKE_KICK_SCALE  30.0f
#define SPIKE_DECAY_RATE  4.0f

// Freeze //
#define FREEZE_DELAY_MS     750
#define FREEZE_SLICE_FRAMES 1024
#define FREEZE_OFFSET_BYTES 221184  // loudest point found by scanLoudestSlice

// Arabic strings (UTF-8) //
#define PLAY_LABEL "\xD8\xA7\xD9\x84\xD8\xB9\xD8\xA8"
#define AR_I       "\xD8\xA3\xD9\x86\xD8\xA7"                          // أنا (I/am)
#define AR_OSFK    "\xD8\xA3\xD9\x88\xD8\xB3\xD9\x83\xD9\x81"          // أوسكف (osfk)
#define AR_OK      "\xD8\xA3\xD9\x88\xD9\x83\xD9\x8A"                  // أوكي (ok)
#define AR_YT      "\xD9\x8A\xD9\x88\xD8\xAA\xD9\x8A\xD9\x88\xD8\xA8"  // يوتيوب (youtube)

#define END_LABEL \
    AR_I " " AR_I " " AR_I " " AR_OSFK " " AR_OK " " AR_YT " " \
    AR_I " " AR_I " " AR_OSFK " " AR_OK " " AR_I " " AR_I " " AR_OSFK

// Includes //

#include <stdio.h>
#include <math.h>

#include <SDL.h>
#include <SDL_ttf.h>
#include <SDL_mixer.h>

#include "button.h"

#include "error.h"
#include "halo.h"
#include "arabic.h"
#include "osfk.h"
#include "canny.h"

// Types //

typedef struct {
    float  zoom;
    float  slowAvg;
    float  spikeEnergy;
    int    beatToggle;  // flips each new detected beat 1 = zoom in, -1 = zoom out
    Uint32 lastTicks;
} ZoomState;

// Globals //

static volatile float sharedBass = 0.0f;  // set by audio thread, read by main loop

Mix_Chunk* errorChunk = NULL;
Mix_Chunk* freezeChunk = NULL;
int errorChannel = -1;

Uint32 freezeAtTicks = 0;
int freezeArmed = 0;
int frozen = 0;

// Images //

SDL_Texture* createImageTexture(SDL_Renderer* renderer, const unsigned int* pixels,
    int width, int height) {
    SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormatFrom(
        (void*)pixels, width, height, 32, width * 4, SDL_PIXELFORMAT_RGB888);
    if (surface == NULL) {
        return NULL;
    }
    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_FreeSurface(surface);
    return texture;
}

#define loadImage(renderer, name) \
    createImageTexture(renderer, name##Pixels, name##Width, name##Height)

// Audio //

void postMix(void* udata, Uint8* stream, int len) {
    (void)udata;
    static float lowpass[2] = { 0.0f, 0.0f };

    const Sint16* samples = (const Sint16*)stream;
    int frames = len / 4;
    if (frames == 0) return;

    float alpha = 1.0f - expf(-6.2831853f * BASS_CUTOFF_HZ / AUDIO_FREQUENCY);
    double sum = 0.0;
    for (int i = 0; i < frames; i++) {
        for (int c = 0; c < 2; c++) {
            float s = samples[i * 2 + c] / 32768.0f;
            lowpass[c] += alpha * (s - lowpass[c]);
            sum += lowpass[c] * lowpass[c];
        }
    }
    sharedBass = sqrtf((float)(sum / (frames * 2)));
}

Mix_Chunk* loadErrorSound(void) {
    SDL_RWops* rw = SDL_RWFromConstMem(
        Windows_95_error_QuickSounds_com,
        sizeof(Windows_95_error_QuickSounds_com));
    Mix_Chunk* chunk = Mix_LoadWAV_RW(rw, 1);
    if (chunk == NULL) {
        printf("Error sound failed: %s\n", Mix_GetError());
    }
    return chunk;
}

Mix_Music* startMusic(void) {
    Mix_Init(MIX_INIT_MP3);
    Mix_OpenAudio(AUDIO_FREQUENCY, MIX_DEFAULT_FORMAT, 2, AUDIO_CHUNK_SIZE);
    Mix_SetPostMix(postMix, NULL);

    SDL_RWops* rw = SDL_RWFromConstMem(song, sizeof(song));
    Mix_Music* music = Mix_LoadMUSType_RW(rw, MUS_MP3, 1);
    errorChunk = loadErrorSound();

    if (music == NULL) {
        printf("Music failed: %s\n", Mix_GetError());
    }
    else {
        Mix_PlayMusic(music, -1);  // -1 loops forever
    }
    return music;
}

void triggerFreeze(void) {
    if (errorChunk == NULL) return;

    Uint32 offsetBytes = FREEZE_OFFSET_BYTES;
    Uint32 sliceBytes = FREEZE_SLICE_FRAMES * 4;

    if (offsetBytes + sliceBytes > errorChunk->alen) {
        offsetBytes = (errorChunk->alen > sliceBytes) ? errorChunk->alen - sliceBytes : 0;
    }

    Mix_HaltChannel(errorChannel);
    freezeChunk = Mix_QuickLoad_RAW(errorChunk->abuf + offsetBytes, sliceBytes);
    if (freezeChunk) {
        errorChannel = Mix_PlayChannel(-1, freezeChunk, -1);
    }
    frozen = 1;
}

// Zoom //

float updateZoom(ZoomState* z) {
    Uint32 now = SDL_GetTicks();
    float dt = (now - z->lastTicks) / 1000.0f;
    if (dt > 0.05f) dt = 0.05f;
    z->lastTicks = now;

    float bass = sharedBass;

    z->slowAvg += (bass - z->slowAvg) * BREATH_SMOOTH_RATE * dt;
    float breathTarget = BASE_ZOOM + BREATH_SCALE * z->slowAvg;

    float diff = bass - z->slowAvg;
    float spikeRaw = 0.0f;
    if (diff > SPIKE_MIN_RISE && bass > z->slowAvg * SPIKE_SENSITIVITY) {
        spikeRaw = diff * SPIKE_KICK_SCALE;
    }

    if (spikeRaw > z->spikeEnergy) {
        z->spikeEnergy = spikeRaw;       // new spike snaps straight up
        z->beatToggle = -z->beatToggle;  // flip direction on every new beat
    }
    else {
        z->spikeEnergy *= expf(-SPIKE_DECAY_RATE * dt);  // otherwise decay back out
    }

    float target = breathTarget + (z->beatToggle * z->spikeEnergy);
    if (target > ZOOM_MAX) target = ZOOM_MAX;

    float rate = (target > z->zoom) ? ZOOM_ATTACK_RATE : ZOOM_RELEASE_RATE;
    float t = 1.0f - expf(-rate * dt);
    z->zoom += (target - z->zoom) * t;

    if (z->zoom < 0.05f) z->zoom = 0.05f;
    return z->zoom;
}

// Drawing //

void drawBackground(SDL_Renderer* renderer, SDL_Texture* background, float zoom) {
    int w, h;
    SDL_GetRendererOutputSize(renderer, &w, &h);

    SDL_RenderClear(renderer);

    float bdw = w * BACKDROP_ZOOM;
    float bdh = h * BACKDROP_ZOOM;
    SDL_FRect backdropDst = { (w - bdw) / 2.0f, (h - bdh) / 2.0f, bdw, bdh };
    SDL_RenderCopyF(renderer, background, NULL, &backdropDst);

    float dw = w * zoom;
    float dh = h * zoom;
    SDL_FRect dst = { (w - dw) / 2.0f, (h - dh) / 2.0f, dw, dh };
    SDL_RenderCopyF(renderer, background, NULL, &dst);
}

void drawTextCentered(SDL_Renderer* renderer, TTF_Font* font, const char* text,
    const SDL_Rect* rect, SDL_Color color) {
    if (font == NULL) return;

    SDL_Surface* surface = TTF_RenderUTF8_Blended(font, text, color);
    if (surface == NULL) return;

    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_Rect dst = {
        rect->x + (rect->w - surface->w) / 2,
        rect->y + (rect->h - surface->h) / 2,
        surface->w,
        surface->h
    };
    SDL_FreeSurface(surface);

    if (texture != NULL) {
        SDL_RenderCopy(renderer, texture, NULL, &dst);
        SDL_DestroyTexture(texture);
    }
}

void drawWrappedTextCentered(SDL_Renderer* renderer, TTF_Font* font, const char* text,
    int windowW, int windowH, SDL_Color color) {
    if (font == NULL) return;

    SDL_Surface* surface = TTF_RenderUTF8_Blended_Wrapped(font, text, color, windowW - 40);
    if (surface == NULL) return;

    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_Rect dst = {
        (windowW - surface->w) / 2,
        (windowH - surface->h) / 2,
        surface->w,
        surface->h
    };
    SDL_FreeSurface(surface);

    if (texture != NULL) {
        SDL_RenderCopy(renderer, texture, NULL, &dst);
        SDL_DestroyTexture(texture);
    }
}

void drawUI(SDL_Renderer* renderer, TTF_Font* font, SDL_Texture* settingsIcon,
    Button* buttons, int count) {
    static const SDL_Color white = { 255, 255, 255, 255 };

    for (int i = 0; i < count; i++) {
        drawButton(renderer, &buttons[i]);
    }

    int shade = buttons[settingsButton].held ? buttonHeldShade : 255;
    SDL_SetTextureColorMod(settingsIcon, shade, shade, shade);
    SDL_RenderCopy(renderer, settingsIcon, NULL, &buttons[settingsButton].rect);

    for (int i = 0; i < count; i++) {
        drawButtonOutline(renderer, &buttons[i]);
    }

    drawTextCentered(renderer, font, PLAY_LABEL, &buttons[playButton].rect, white);
}

// Input //

void handleEvents(int* running, int* ended, Button* buttons, int count) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
        case SDL_QUIT:
            *running = 0;
            break;

        case SDL_KEYDOWN:
            if (event.key.keysym.sym == SDLK_ESCAPE) {
                *running = 0;
            }
            break;

        case SDL_MOUSEBUTTONDOWN:
            for (int i = 0; i < count; i++) {
                if (canClickButton(&buttons[i], &event)) {
                    buttons[i].held = 1;
                    if (i == playButton && !(*ended)) {
                        *ended = 1;
                        Mix_HaltMusic();
                        errorChannel = Mix_PlayChannel(-1, errorChunk, 0);
                        freezeAtTicks = SDL_GetTicks() + FREEZE_DELAY_MS;
                        freezeArmed = 1;
                    }
                }
            }
            break;

        case SDL_MOUSEBUTTONUP:
            for (int i = 0; i < count; i++) {
                buttons[i].held = 0;
            }
            break;
        }
    }
}

// Setup helpers //

TTF_Font* loadFont(void) {
    SDL_RWops* rw = SDL_RWFromConstMem(
        NotoSansArabic_VariableFont_wdth_wght,
        sizeof(NotoSansArabic_VariableFont_wdth_wght));
    TTF_Font* font = TTF_OpenFontRW(rw, 1, FONT_SIZE);
    if (font == NULL) {
        printf("Font failed: %s\n", TTF_GetError());
    }
    return font;
}

void createButtons(SDL_Window* window, Button* buttons) {
    buttons[playButton] = createButton(window, buttonCenter, buttonCenter, 200, 75);
    buttons[settingsButton] = createButton(window, buttonCenter, buttonCenter, 50, 50);

    buttons[playButton].rect.y += 160;
    buttons[settingsButton].rect.y -= 200;
    buttons[settingsButton].rect.x += 325;
}

// Main //

int main(int argc, char* argv[]) {
    (void)argc; (void)argv;

    // Init //
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO);
    TTF_Init();

    TTF_Font* font = loadFont();
    Mix_Music* music = startMusic();

    SDL_Window* window = SDL_CreateWindow("CRTSCC3.exe",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        windowWidth, windowHeight,
        SDL_WINDOW_FULLSCREEN);
    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, 0);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    SDL_Texture* osfkTexture = loadImage(renderer, osfk);
    SDL_Texture* cannyTexture = loadImage(renderer, canny);

    Button buttons[buttonCount];
    createButtons(window, buttons);

    // State //
    int running = 1;
    int ended = 0;

    ZoomState zoomState = { 0 };
    zoomState.zoom = BASE_ZOOM;
    zoomState.slowAvg = 0.03f;
    zoomState.beatToggle = 1;
    zoomState.lastTicks = SDL_GetTicks();

    // Main loop //
    while (running) {
        if (freezeArmed && SDL_GetTicks() >= freezeAtTicks) {
            freezeArmed = 0;
            triggerFreeze();
        }

        float zoom = updateZoom(&zoomState);

        if (!ended) {
            drawBackground(renderer, cannyTexture, zoom);
            drawUI(renderer, font, osfkTexture, buttons, buttonCount);
        }
        else {
            int w, h;
            SDL_GetRendererOutputSize(renderer, &w, &h);
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
            SDL_RenderClear(renderer);
            SDL_Color white = { 255, 255, 255, 255 };
            drawWrappedTextCentered(renderer, font, END_LABEL, w, h, white);
        }

        if (!frozen) {
            handleEvents(&running, &ended, buttons, buttonCount);
        }

        SDL_RenderPresent(renderer);
    }

    // Cleanup //
    SDL_DestroyTexture(cannyTexture);
    SDL_DestroyTexture(osfkTexture);

    Mix_SetPostMix(NULL, NULL);
    Mix_HaltMusic();
    if (music) Mix_FreeMusic(music);
    if (freezeChunk) Mix_FreeChunk(freezeChunk);
    if (errorChunk) Mix_FreeChunk(errorChunk);
    Mix_CloseAudio();
    Mix_Quit();

    if (font) TTF_CloseFont(font);
    TTF_Quit();

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();

    return 0;
}