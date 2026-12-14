#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

#define TAPE_LEN 30000

#define VERSION    "0.1.0"
#define AUTHOR     "Ferriit"
#define NAME_SHORT "FBFI"
#define NAME       "Ferriit's Brainfuck Interpreter"

#ifndef DATE
#define DATE "Unknown"
#endif


// Helpers
bool c_isnum(char c) {
    switch (c) {
        case '0':
        case '1':
        case '2':
        case '3':
        case '4':
        case '5':
        case '6':
        case '7':
        case '8':
        case '9':
            return true;
        default:
            return false;
    }
}

void interpret(const char* code, size_t length) {
    uint8_t* tape = calloc(sizeof(uint8_t), TAPE_LEN);
    int pos = 0;

    // Assume there will always be less than a googol of one character after one another
    char* num_buf = calloc(128, sizeof(char));

    if (!tape || !num_buf)
        return;

    size_t num_buf_pos = 0;

    for (size_t i = 0; i < length; i++) {
        if (c_isnum(code[i])) {
            num_buf[num_buf_pos] = code[i];
            num_buf_pos++;
        }
        else {
            num_buf_pos = 0;
            int count = atoi(num_buf);
            memset(num_buf, 0, 128);

            if (count == 0)
                count = 1;

            switch (code[i]) {
                case '>':
                    pos = (pos + count) % TAPE_LEN;
                    break;
                case '<':
                    pos = (pos + TAPE_LEN - (count % TAPE_LEN)) % TAPE_LEN;
                    break;
                case '+':
                    tape[pos] += count;
                    break;
                case '-':
                    tape[pos] -= count;
                    break;
                case '.':
                    for (int i = 0; i < count; i++) {
                        putchar(tape[pos]);
                    }
                    break;
                case ',':
                    for (int i = 0; i < count; i++) {
                        tape[pos] = getchar();
                    }
                    break;
                case '[':
                    if (tape[pos] == 0) {
                        size_t depth = 1;

                        while (depth > 0) {
                            i++;

                            if (i >= length)
                                return;

                            if (code[i] == '[')
                                depth++;
                            else if (code[i] == ']')
                                depth--;
                        }
                        num_buf_pos = 0;
                        memset(num_buf, 0, 128);
                    }
                    break;
                case ']':
                    if (tape[pos] != 0) {
                        size_t depth = 1;

                        while (depth > 0) {
                            if (i == 0)
                                return;

                            i--;

                            if (code[i] == ']')
                                depth++;
                            else if (code[i] == '[')
                                depth--;
                        }
                        num_buf_pos = 0;
                        memset(num_buf, 0, 128);
                    }
                    break;
            }
        }
    }
    free(tape);
    free(num_buf);
}

size_t optimize_bf(const char* code, size_t len, char* out_code) {
    size_t c_pos = 0;
    size_t o_pos = 0;

    char* cleaned_code = malloc(len + 1);
    if (!cleaned_code)
        return 0;

    while (c_pos < len) {
        switch (code[c_pos]) {
            case '+':
            case '-':
            case '>':
            case '<':
            case '.':
            case ',':
            case '[':
            case ']':
                cleaned_code[o_pos++] = code[c_pos];
                break;
        }
        c_pos++;
    }

    size_t pos = 0;
    char counted_char = '\0';
    size_t char_count = 0;

    for (size_t i = 0; i <= o_pos; i++) {
        char c = (i < o_pos) ? cleaned_code[i] : '\0';

        if (c == counted_char && c != '[' && c != ']') {
            char_count++;
            continue;
        }

        if (counted_char != '\0') {
            if (char_count > 1) {
                int written = snprintf(
                    out_code + pos,
                    len + 1 - pos,
                    "%zu%c",
                    char_count,
                    counted_char
                );
                if (written < 0 || (size_t)written >= len + 1 - pos) {
                    free(cleaned_code);
                    return 0;
                }
                pos += (size_t)written;
            } else {
                out_code[pos++] = counted_char;
            }
        }

        counted_char = c;
        char_count = (c != '\0') ? 1 : 0;
    }

    out_code[pos] = '\0';

    free(cleaned_code);
    return pos;
}

int main(int argc, char** argv) {
    if (argc != 2) {
        fprintf(stderr, "Only one argument required!");
        return 1;
    }

    FILE* file = fopen(argv[1], "r");
    
    if (file == NULL) {
        fprintf(stderr, "Failed to open file");
        return 1;
    }

    fseek(file, 0L, SEEK_END);
    long size = ftell(file);
    rewind(file);

    char* file_buf = (char*)malloc(size + 1);

    int ch;
    size_t i = 0;
    while ((ch = fgetc(file)) != EOF) {
        file_buf[i] = ch;
        i++;
    }
    file_buf[i] = 0;

    fclose(file);

    char* optimized = (char*)malloc(i + 1);
    size_t len = optimize_bf(file_buf, i, optimized);

    interpret(optimized, len);
    
    free(optimized);
    free(file_buf);

    return 0;
}
