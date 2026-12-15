#include <SDL2/SDL.h>
#include <SDL2/SDL_render.h>

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#define SCR_WIDTH  400
#define SCR_HEIGHT 400

#define BUF_WIDTH  16
#define BUF_HEIGHT 16

#define PIX_WIDTH  (SCR_WIDTH / BUF_WIDTH)
#define PIX_HEIGHT (SCR_HEIGHT / BUF_HEIGHT)

#define BUF_SIZE (BUF_WIDTH * BUF_HEIGHT)

#define SAMPLE_RATE 48000
#define AMPLITUDE   28000

#define TAPE_SIZE 30000

#ifndef TARGET_FPS
#define TARGET_FPS 60
#endif

#define FRAME_DELAY (1000 / TARGET_FPS)

volatile bool running = true;

uint8_t *tape_ptr;
uint8_t current_note = 0;

extern void bf_main(void);

SDL_Renderer *renderer;
SDL_Window *window;
SDL_AudioDeviceID audio_dev;

uint32_t frame_start = 0;

// Plays a sine wave generated from a MIDI pitch number.
//
// 69 = A4 = 440Hz.
// Duration is approximately 166ms, with a 20ms attack/release.
void play_note(SDL_AudioDeviceID dev, uint8_t pitch) {
    SDL_ClearQueuedAudio(dev);

    double freq = 440.0 * pow(2.0, ((int)pitch - 69.0) / 12.0);

    int samples = SAMPLE_RATE / 6;
    int16_t *buf = malloc(samples * sizeof(int16_t));

    if (!buf)
        return;

    for (int i = 0; i < samples; i++) {
        double t = (double)i / SAMPLE_RATE;
        double envelope = 1.0;

        if (i < SAMPLE_RATE / 50) {
            envelope = (double)i / (SAMPLE_RATE / 50);
        }
        else if (i > samples - SAMPLE_RATE / 50) {
            envelope = (double)(samples - i) / (SAMPLE_RATE / 50);
        }

        buf[i] = (int16_t)(
            AMPLITUDE * envelope * sin(2.0 * M_PI * freq * t)
        );
    }

    SDL_QueueAudio(dev, buf, samples * sizeof(int16_t));
    free(buf);
}

// Processes pending SDL events.
void process_events(void) {
    SDL_Event event;

    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT)
            running = false;
    }

    if (!running)
        exit(0);
}

// Draws the first 256 tape cells as a 16x16 RGB332 framebuffer.
void draw_frame(void) {
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);

    for (int i = 0; i < BUF_SIZE; i++) {
        uint8_t pixel = tape_ptr[i];

        uint8_t r = ((pixel >> 5) & 0x07) * 255 / 7;
        uint8_t g = ((pixel >> 2) & 0x07) * 255 / 7;
        uint8_t b = (pixel & 0x03) * 255 / 3;

        SDL_SetRenderDrawColor(renderer, r, g, b, 255);

        SDL_Rect rect = {
            (i % BUF_WIDTH) * PIX_WIDTH,
            (i / BUF_WIDTH) * PIX_HEIGHT,
            PIX_WIDTH,
            PIX_HEIGHT
        };

        SDL_RenderFillRect(renderer, &rect);
    }
}

// Maintains the frame rate and advances to the next frame.
//
// Called whenever the Brainfuck program executes '.'.
void next_frame(char *pos_ptr) {
    // Play a note if the current cell has changed.
    uint8_t note = (uint8_t)*pos_ptr;

    if (note != current_note) {
        current_note = note;

        if (note)
            play_note(audio_dev, note);
    }

    // Present the framebuffer drawn before this frame's execution.
    SDL_RenderPresent(renderer);

    // Maintain approximately TARGET_FPS.
    uint32_t elapsed = SDL_GetTicks() - frame_start;

    if (elapsed < FRAME_DELAY)
        SDL_Delay(FRAME_DELAY - elapsed);

    frame_start = SDL_GetTicks();

    // Handle events before executing the next frame.
    process_events();

    // Prepare the framebuffer for the next execution segment.
    draw_frame();
}

// Reads BF16-style controller input.
//
// Z, X, Enter, Space, Up, Down, Left, Right
// map to bits 7 through 0, respectively.
void c_bf_read_char(char *pos_ptr, int count) {
    for (int i = 0; i < count; i++) {
        if (!running)
            exit(0);

        process_events();

        const uint8_t *keys = SDL_GetKeyboardState(NULL);

        uint8_t key = 0;

        if (keys[SDL_SCANCODE_Z])      key |= 0x80;
        if (keys[SDL_SCANCODE_X])      key |= 0x40;
        if (keys[SDL_SCANCODE_RETURN]) key |= 0x20;
        if (keys[SDL_SCANCODE_SPACE])  key |= 0x10;
        if (keys[SDL_SCANCODE_UP])     key |= 0x08;
        if (keys[SDL_SCANCODE_DOWN])   key |= 0x04;
        if (keys[SDL_SCANCODE_LEFT])   key |= 0x02;
        if (keys[SDL_SCANCODE_RIGHT])  key |= 0x01;

        *pos_ptr = key;
    }
}

// Handles the Brainfuck '.' instruction.
//
// The compiler may combine consecutive dots, so count
// determines how many frames must be presented.
void c_bf_print_char(char *pos_ptr, int count) {
    for (int i = 0; i < count; i++) {
        if (!running)
            exit(0);

        next_frame(pos_ptr);
    }
}

// Wraps the tape pointer around the 30000-cell tape.
int c_bf_clamp_pos(int pos) {
    if (!running)
        exit(0);

    pos %= TAPE_SIZE;

    if (pos < 0)
        pos += TAPE_SIZE;

    return pos;
}

// Keeps the final framebuffer visible after the program ends,
// just like BF16's outer SDL loop.
void c_bf_exit(void) {
    // Draw and present the final state.
    draw_frame();
    SDL_RenderPresent(renderer);

    while (running) {
        process_events();

        SDL_RenderPresent(renderer);
        SDL_Delay(FRAME_DELAY);
    }

    SDL_CloseAudioDevice(audio_dev);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();

    exit(0);
}

int main(void) {
    running = true;

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }

    window = SDL_CreateWindow(
        "Brainfuck Visualizer",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        SCR_WIDTH,
        SCR_HEIGHT,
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
        fprintf(stderr, "SDL_CreateRenderer: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    SDL_AudioSpec want, have;
    SDL_zero(want);

    want.freq = SAMPLE_RATE;
    want.format = AUDIO_S16SYS;
    want.channels = 1;
    want.samples = 1024;

    audio_dev = SDL_OpenAudioDevice(
        NULL, 0, &want, &have, 0
    );

    if (!audio_dev) {
        fprintf(stderr, "SDL_OpenAudioDevice: %s\n", SDL_GetError());
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    SDL_PauseAudioDevice(audio_dev, 0);

    // Initialize the first frame.
    frame_start = SDL_GetTicks();

    // Initialize the framebuffer before executing Brainfuck.
    // The assembly runtime initializes tape_ptr in bf_main.
    bf_main();

    // Unreachable
    return 0;
}
