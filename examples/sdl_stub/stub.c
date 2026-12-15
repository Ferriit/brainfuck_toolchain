#include <SDL2/SDL.h>
#include <SDL2/SDL_render.h>
#include <stdint.h>
#include <stdbool.h>
#include <time.h>

#define SCR_WIDTH  400
#define SCR_HEIGHT 400

#define BUF_WIDTH  16
#define BUF_HEIGHT 16

#define PIX_WIDTH  SCR_WIDTH / BUF_WIDTH
#define PIX_HEIGHT SCR_HEIGHT / BUF_HEIGHT

#define BUF_SIZE BUF_WIDTH * BUF_HEIGHT

volatile bool running = true;

// Default
#ifndef TARGET_FPS
#define TARGET_FPS 3
#endif

const int FRAME_DELAY = 1000 / TARGET_FPS;

// Assume tape_ptr is initialized after bf_main
uint8_t* tape_ptr;

extern void bf_main(void);

SDL_Renderer* renderer;
SDL_Window* window;

uint64_t prev_time = 0;

uint64_t get_time_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);

    return (uint64_t)ts.tv_sec * 1000
         + (uint64_t)ts.tv_nsec / 1000000;
}

void c_bf_read_char(char* pos_ptr, int count) {
    if (!running)
        exit(0);

    SDL_Event event;
    for (int i = 0; i < count; i++) {
        if (!SDL_PollEvent(&event))
            break;
        if (event.type == SDL_TEXTINPUT) {
            *pos_ptr = event.text.text[0];
        }
        else if (event.type == SDL_QUIT)
            running = false;
    }
}

void c_bf_print_char(char* pos_ptr, int count) {
    // Kindly ignore pos_ptr and count as they don't make any difference in this case but are required for formality.
    if (!running)
        exit(0);

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);

    for (int y = 0; y < BUF_HEIGHT; y++) {
        for (int x = 0; x < BUF_WIDTH; x++) {
            uint8_t pixel = tape_ptr[y * BUF_WIDTH + x];

            uint8_t r = ((pixel >> 5) & 0x07) * 255 / 7;
            uint8_t g = ((pixel >> 2) & 0x07) * 255 / 7;
            uint8_t b = (pixel & 0x03) * 255 / 3;

            SDL_SetRenderDrawColor(renderer, r, g, b, 255);

            SDL_Rect rect = {
                x * PIX_WIDTH,
                y * PIX_HEIGHT,
                PIX_WIDTH,
                PIX_HEIGHT
            };

            SDL_RenderFillRect(renderer, &rect);
        }
    }

    SDL_RenderPresent(renderer);

    uint64_t curr_time = get_time_ms();
    uint64_t elapsed = curr_time - prev_time;

    if (elapsed < FRAME_DELAY) {
        SDL_Delay(FRAME_DELAY - elapsed);
    }

    prev_time = get_time_ms();
}

int c_bf_clamp_pos(int pos) {
    if (!running)
        exit(0);
    if (pos >= 30000) {
        return pos - 30000;
    }
    if (pos < 0) {
        return 30000 + pos;
    }

    return pos;
}

void c_bf_exit(void) {
    SDL_StopTextInput();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    exit(0);
}

int main() {
    running = true;

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }

    window = SDL_CreateWindow(
        "Brainfuck Visualizer",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        SCR_WIDTH, SCR_HEIGHT,
        SDL_WINDOW_SHOWN
    );

    if (!window) {
        fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    renderer = SDL_CreateRenderer(
        window,
        -1,
        SDL_RENDERER_ACCELERATED
    );

    if (!renderer) {
        fprintf(stderr, "SDL_CreateRenderer, %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    SDL_StartTextInput();

    prev_time = get_time_ms();

    bf_main();
    return 0;
}
