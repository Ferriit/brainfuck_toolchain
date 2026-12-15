#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <limits.h>

#include "comp_commands.h"

#ifdef _WIN32
#define STD_PLATFORM NT
#define STD_ARCH "win64"
#else
#define STD_PLATFORM POSIX
#define STD_ARCH "elf64"
#endif

#define VERSION    "0.2.0"
#define AUTHOR     "Ferriit"
#define NAME_SHORT "FBFC"
#define NAME       "Ferriit's Brainfuck Compiler"

#ifndef DATE
#define DATE "Unknown"
#endif

typedef enum {
    NT,
    POSIX,
    MIN_STUB,
    CUSTOM_STUB
} Platform;

typedef struct {
    int net;
    int min;
    int max;
} PointerAnalysis;

typedef struct {
    size_t start;
    size_t end;
    PointerAnalysis pointer;
} LoopInfo;

#define TAPE_LEN 30000
#define MAX_LOOP_DEPTH 1024

#define STRINGIFY_IMPL(x) #x
#define STRINGIFY(x) STRINGIFY_IMPL(x)
#define TAPE_LEN_STR STRINGIFY(TAPE_LEN)

int loop_stack[MAX_LOOP_DEPTH];
int loop_depth = 0;
int loop_id = 0;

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

int append(char** array, const char* data) {
    size_t arr_len = strlen(*array);
    size_t dat_len = strlen(data);

    size_t full_len = arr_len + dat_len;

    char* new_arr = (char*)malloc(full_len * sizeof(char) + 1);
    if (!new_arr)
        return 1;

    memcpy(new_arr, *array, arr_len);
    memcpy(new_arr + arr_len, data, dat_len);

    new_arr[full_len] = '\0';

    free(*array);
    *array = new_arr;

    return 0;
}


typedef struct {
    char op;
    int count;
} BFInstruction;

bool parse_instruction(
    const char* code,
    size_t end,
    size_t* pos,
    BFInstruction* instruction
) {
    size_t i = *pos;
    int count = 0;
    bool has_count = false;

    while (i < end && c_isnum(code[i])) {
        int digit = code[i] - '0';

        if (count > (INT_MAX - digit) / 10)
            return false;

        count = count * 10 + digit;
        has_count = true;
        i++;
    }

    if (i >= end)
        return false;

    char op = code[i++];

    switch (op) {
        case '>':
        case '<':
        case '+':
        case '-':
        case '.':
        case ',':
            break;

        case '[':
        case ']':
            if (has_count)
                return false;
            count = 1;
            break;

        default:
            return false;
    }

    if (!has_count)
        count = 1;

    if (count == 0)
        return false;

    instruction->op = op;
    instruction->count = count;
    *pos = i;

    return true;
}

bool analyze_pointer(
    const char* code,
    size_t start,
    size_t end,
    const size_t* matches,
    PointerAnalysis* result
) {
    *result = (PointerAnalysis){0};

    size_t i = start;

    while (i < end) {
        BFInstruction instruction;

        if (!parse_instruction(code, end, &i, &instruction))
            return false;

        switch (instruction.op) {
            case '>':
                result->net += instruction.count;
                break;

            case '<':
                result->net -= instruction.count;
                break;

            case '[': {
                size_t close = matches[i - 1];

                PointerAnalysis nested;

                if (!analyze_pointer(
                    code, i, close, matches, &nested
                ))
                    return false;

                if (nested.net != 0)
                    return false;

                int min = result->net + nested.min;
                int max = result->net + nested.max;

                if (min < result->min)
                    result->min = min;

                if (max > result->max)
                    result->max = max;

                i = close + 1;
                continue;
            }
        }

        if (result->net < result->min)
            result->min = result->net;

        if (result->net > result->max)
            result->max = result->net;
    }

    return true;
}

bool pointer_is_safe(
    int position,
    PointerAnalysis analysis
) {
    return position + analysis.min >= 0 &&
           position + analysis.max < TAPE_LEN;
}

int compile(const char* code, size_t length, char** prog, Platform platform, const char* custom_stub, size_t custom_stub_len) {
    // Assume there will always be less than a googol of one character after one another
    char* num_buf = calloc(128, sizeof(char));

    if (!num_buf)
        return 1;

    const char start_posix[] =
        "global _start\n"
        "section .bss\n"
        "tape resb " TAPE_LEN_STR "\n"
        "char resb 1\n"
        "section .text\n"

        "bf_print_char:\n"
        "    push rax\n"
        "    push rdi\n"
        "    push rsi\n"
        "    push rdx\n"
        "    mov r8b, [r12 + rax]\n"
        "    mov [rel char], r8b\n"
        "    test rbx, rbx\n"
        "    jz bf_print_char_done\n"
        "bf_print_char_loop:\n"
        "    mov eax, 1\n"
        "    mov edi, 1\n"
        "    lea rsi, [rel char]\n"
        "    mov edx, 1\n"
        "    syscall\n"
        "    dec rbx\n"
        "    jnz bf_print_char_loop\n"
        "bf_print_char_done:\n"
        "    pop rdx\n"
        "    pop rsi\n"
        "    pop rdi\n"
        "    pop rax\n"
        "    ret\n"

        "bf_read_char:\n"
        "    push rax\n"
        "    push rbx\n"
        "    push rdi\n"
        "    push rsi\n"
        "    push rdx\n"
        "    mov r9, rax\n"
        "    mov r8, rbx\n"
        "bf_read_char_loop:\n"
        "    test r8, r8\n"
        "    jz bf_read_char_done\n"
        "    xor eax, eax\n"
        "    xor edi, edi\n"
        "    lea rsi, [rel char]\n"
        "    mov edx, 1\n"
        "    syscall\n"
        "    cmp rax, 1\n"
        "    jne bf_read_char_done\n"
        "    mov al, [rel char]\n"
        "    mov [r12 + r9], al\n"
        "    dec r8\n"
        "    jmp bf_read_char_loop\n"
        "bf_read_char_done:\n"
        "    pop rdx\n"
        "    pop rsi\n"
        "    pop rdi\n"
        "    pop rbx\n"
        "    pop rax\n"
        "    ret\n"

        "bf_clamp_pos:\n"
        "    test rax, rax\n"
        "    js bf_clamp_pos_negative\n"
        "    xor rdx, rdx\n"
        "    mov rdi, " TAPE_LEN_STR "\n"
        "    div rdi\n"
        "    mov rax, rdx\n"
        "    ret\n"
        "bf_clamp_pos_negative:\n"
        "    cqo\n"
        "    mov rdi, " TAPE_LEN_STR "\n"
        "    idiv rdi\n"
        "    test rdx, rdx\n"
        "    jz bf_clamp_pos_done\n"
        "    add rdx, " TAPE_LEN_STR "\n"
        "bf_clamp_pos_done:\n"
        "    mov rax, rdx\n"
        "    ret\n"

        "bf_exit:\n"
        "    mov eax, 60\n"
        "    xor edi, edi\n"
        "    syscall\n"
        "    ud2\n"

        "_start:\n"
        "    lea r12, [rel tape]\n"
        "    xor eax, eax\n";


    const char start_nt[] =
        "extern GetStdHandle\n"
        "extern ReadFile\n"
        "extern WriteFile\n"
        "extern ExitProcess\n"

        "section .bss\n"
        "tape resb " TAPE_LEN_STR "\n"
        "char resb 1\n"
        "bytes_read resd 1\n"
        "bytes_written resd 1\n"

        "section .text\n"

        "bf_print_char:\n"
        "    push rax\n"
        "    push rbx\n"
        "    push rsi\n"
        "    sub rsp, 48\n"
        "    mov r8b, [r12 + rax]\n"
        "    mov [rel char], r8b\n"
        "    test rbx, rbx\n"
        "    jz bf_print_char_done\n"
        "    mov ecx, -11\n"
        "    call GetStdHandle\n"
        "    mov rsi, rax\n"
        "bf_print_char_loop:\n"
        "    mov rcx, rsi\n"
        "    lea rdx, [rel char]\n"
        "    mov r8d, 1\n"
        "    lea r9, [rel bytes_written]\n"
        "    mov qword [rsp + 32], 0\n"
        "    call WriteFile\n"
        "    test eax, eax\n"
        "    jz bf_print_char_done\n"
        "    cmp dword [rel bytes_written], 1\n"
        "    jne bf_print_char_done\n"
        "    dec rbx\n"
        "    jnz bf_print_char_loop\n"
        "bf_print_char_done:\n"
        "    add rsp, 48\n"
        "    pop rsi\n"
        "    pop rbx\n"
        "    pop rax\n"
        "    ret\n"

        "bf_read_char:\n"
        "    push rax\n"
        "    push rbx\n"
        "    push rsi\n"
        "    push rdi\n"
        "    sub rsp, 40\n"
        "    mov rsi, rax\n"
        "    mov rdi, rbx\n"
        "    mov ecx, -10\n"
        "    call GetStdHandle\n"
        "    mov rbx, rax\n"
        "bf_read_char_loop:\n"
        "    test rdi, rdi\n"
        "    jz bf_read_char_done\n"
        "    mov rcx, rbx\n"
        "    lea rdx, [rel char]\n"
        "    mov r8d, 1\n"
        "    lea r9, [rel bytes_read]\n"
        "    mov qword [rsp + 32], 0\n"
        "    call ReadFile\n"
        "    test eax, eax\n"
        "    jz bf_read_char_done\n"
        "    cmp dword [rel bytes_read], 1\n"
        "    jne bf_read_char_done\n"
        "    mov al, [rel char]\n"
        "    mov [r12 + rsi], al\n"
        "    dec rdi\n"
        "    jmp bf_read_char_loop\n"
        "bf_read_char_done:\n"
        "    add rsp, 40\n"
        "    pop rdi\n"
        "    pop rsi\n"
        "    pop rbx\n"
        "    pop rax\n"
        "    ret\n"

        "bf_clamp_pos:\n"
        "    test rax, rax\n"
        "    js bf_clamp_pos_negative\n"
        "    xor rdx, rdx\n"
        "    mov rdi, " TAPE_LEN_STR "\n"
        "    div rdi\n"
        "    mov rax, rdx\n"
        "    ret\n"
        "bf_clamp_pos_negative:\n"
        "    cqo\n"
        "    mov rdi, " TAPE_LEN_STR "\n"
        "    idiv rdi\n"
        "    test rdx, rdx\n"
        "    jz bf_clamp_pos_done\n"
        "    add rdx, " TAPE_LEN_STR "\n"
        "bf_clamp_pos_done:\n"
        "    mov rax, rdx\n"
        "    ret\n"

        "bf_exit:\n"
        "    xor ecx, ecx\n"
        "    sub rsp, 40\n"
        "    call ExitProcess\n"
        "    ud2\n"

        "_start:\n"
        "    lea r12, [rel tape]\n"
        "    xor eax, eax\n";


    const char start_min[] =
        "global _start\n"
        "extern bf_print_char\n"
        "extern bf_read_char\n"
        "extern bf_clamp_pos\n"
        "extern bf_exit\n"
        "section .bss\n"
        "tape resb " TAPE_LEN_STR "\n"
        "section .text\n"
        "_start:\n"
        "    lea r12, [rel tape]\n"
        "    xor eax, eax\n";

    char* out_data;

    switch (platform) {
        case POSIX:
            out_data = (char*)malloc(sizeof(start_posix));
            if (!out_data) {
                free(num_buf);
                return 1;
            }

            memcpy(out_data, start_posix, sizeof(start_posix));
            break;
        case NT:
            out_data = (char*)malloc(sizeof(start_nt));
            if (!out_data) {
                free(num_buf);
                return 1;
            }

            memcpy(out_data, start_nt, sizeof(start_nt));
            break;
        case MIN_STUB:
            out_data = (char*)malloc(sizeof(start_min));
            if (!out_data) {
                free(num_buf);
                return 1;
            }

            memcpy(out_data, start_min, sizeof(start_min));
            break;
        case CUSTOM_STUB:
            out_data = (char*)malloc(custom_stub_len);
            if (!out_data) {
                free(num_buf);
                return 1;
            }

            memcpy(out_data, custom_stub, custom_stub_len);
            out_data[custom_stub_len] = '\0';
            break;
    }

    size_t* matches = malloc(length * sizeof(size_t));
    size_t stack[MAX_LOOP_DEPTH];
    size_t depth = 0;

    if (!matches) {
        free(out_data);
        return 1;
    }

    for (size_t i = 0; i < length; i++) {
        if (code[i] == '[') {
            if (depth >= MAX_LOOP_DEPTH) {
                free(matches);
                return 1;
            }

            stack[depth++] = i;
        }
        else if (code[i] == ']') {
            if (depth == 0) {
                free(matches);
                return 1;
            }

            size_t open = stack[--depth];

            matches[open] = i;
            matches[i] = open;
        }
    }

    if (depth != 0) {
        free(matches);
        return 1;
    }

    int pointer_pos = 0;
    bool pointer_known = true;

    bool skip_clamp[MAX_LOOP_DEPTH] = {0};
    int loop_net[MAX_LOOP_DEPTH] = {0};

    int loop_entry_pos[MAX_LOOP_DEPTH] = {0};
    bool loop_entry_known[MAX_LOOP_DEPTH] = {0};

    size_t i = 0;

    while (i < length) {
        BFInstruction instruction;

        if (!parse_instruction(code, length, &i, &instruction))
            goto compile_error;

        int count = instruction.count;

        char buf[512];
        int id = 0;

        switch (instruction.op) {
            case '>':
            case '<': {
                int delta = instruction.op == '>' ? count : -count;
                bool safe = false;

                if (pointer_known) {
                    int next = pointer_pos + delta;

                    safe = next >= 0 && next < TAPE_LEN;

                    pointer_pos = ((next % TAPE_LEN) + TAPE_LEN) % TAPE_LEN;
                }

                bool omit_clamp = safe;

                for (size_t j = 0; j < loop_depth; j++) {
                    if (skip_clamp[j]) {
                        omit_clamp = true;
                        break;
                    }
                }

                snprintf(buf, sizeof(buf),
                    instruction.op == '>'
                        ? "    add rax, %d\n%s"
                        : "    sub rax, %d\n%s",
                    count,
                    omit_clamp ? "" : "    call bf_clamp_pos\n"
                );

                append(&out_data, buf);
                break;
            }

            case '+':
                snprintf(buf, sizeof(buf),
                    "    add byte [r12 + rax], %d\n",
                    count);
                append(&out_data, buf);
                break;

            case '-':
                snprintf(buf, sizeof(buf),
                    "    sub byte [r12 + rax], %d\n",
                    count);
                append(&out_data, buf);
                break;

            case '.':
                snprintf(buf, sizeof(buf),
                    "    mov rbx, %d\n"
                    "    call bf_print_char\n",
                    count);
                append(&out_data, buf);
                break;

            case ',':
                snprintf(buf, sizeof(buf),
                    "    mov rbx, %d\n"
                    "    call bf_read_char\n",
                    count);
                append(&out_data, buf);
                break;

            case '[': {
                if (loop_depth >= MAX_LOOP_DEPTH)
                    goto compile_error;

                id = loop_id++;

                loop_entry_pos[loop_depth] = pointer_pos;
                loop_entry_known[loop_depth] = pointer_known;

                PointerAnalysis analysis;

                bool bounded = analyze_pointer(
                    code,
                    i,
                    matches[i - 1],
                    matches,
                    &analysis
                );

                bool safe = bounded &&
                            analysis.net == 0 &&
                            pointer_known &&
                            pointer_pos + analysis.min >= 0 &&
                            pointer_pos + analysis.max < TAPE_LEN;

                skip_clamp[loop_depth] = safe;
                loop_net[loop_depth] = bounded ? analysis.net : -1;

                if (!safe)
                    pointer_known = false;

                loop_stack[loop_depth++] = id;

                snprintf(buf, sizeof(buf),
                    "    cmp byte [r12 + rax], 0\n"
                    "    je .end_%d\n"
                    ".start_%d:\n",
                    id, id);

                append(&out_data, buf);
                break;
            }

            case ']': {
                if (loop_depth == 0)
                    goto compile_error;

                id = loop_stack[--loop_depth];

                snprintf(buf, sizeof(buf),
                    "    cmp byte [r12 + rax], 0\n"
                    "    jne .start_%d\n"
                    ".end_%d:\n",
                    id, id);

                append(&out_data, buf);

                if (loop_net[loop_depth] == 0) {
                    pointer_pos = loop_entry_pos[loop_depth];
                    pointer_known = loop_entry_known[loop_depth];
                }

                break;
            }
        }
    }

    if (loop_depth != 0)
        goto compile_error;

    free(num_buf);
    free(matches);

    append(&out_data, "    call bf_exit\nret    \n");

    *prog = out_data;
    return 0;

    compile_error:
    free(num_buf);
    free(matches);
    free(out_data);
    return 1;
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

int parse_arguments(int argc, char** argv, char** file_name, char** out_name, char** stub_name, Platform* platform, bool* linking, bool* assembling) {
    if (argc == 1) {
        fprintf(stderr, "Invalid argument count. File name required at least. Run \x1b[3mfbfc --help\x1b[0m for more information.\n");
        return 1;
    }

    *platform = STD_PLATFORM;

    *assembling = true;
    *linking = true;

    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-posix")) {
            *platform = POSIX;
        }
        else if (!strcmp(argv[i], "-nt")) {
            *platform = NT;
        }
        else if (!strcmp(argv[i], "-minstub")) {
            *platform = MIN_STUB;
        }
        else if (!strcmp(argv[i], "--help")) {
            printf("\x1b[1m%s - %s\n\t--help\x1b[0m - Show this help menu.\n\t\x1b[1m"
                    "-v\x1b[0m - Shows version.\n\t\x1b[1m"
                    "-posix\x1b[0m - Compile specifically for POSIX targets (Linux, MacOS, BSD, etc).\n\t\x1b[1m"
                    "-nt\x1b[0m - Compile specifically for NT targets (Windows).\n\t\x1b[1m"
                    "-minstub\x1b[0m - Only uses a small stub. Has to be linked with an object file that defines print_char, read_char, clamp_pos and exit, according to the README's spec.\n\t\x1b[1m"
                    "-o\x1b[0m - Interpret next argument as output file name. \x1b[3mSTDOUT\x1b[0m will print it to the terminal instead and is also the default value.\n\t\x1b[1m"
                    "-stub\x1b[0m - Takes in the next argument as the stub. Must define the functions listed in the README's spec.\n\t\x1b[1m"
                    "-nl\x1b[0m - Turns off linking. Standard with \x1b[3m-o STDOUT\x1b[0m.\n\t\x1b[1m"
                    "-na\x1b[0m - Turns off assembling and linking. Standard with \x1b[3m-o STDOUT\x1b[0m\n\t"
                    "Any other argument will be interpreted as a file name.\n", NAME_SHORT, VERSION);
            return 1;
        }
        else if (!strcmp(argv[i], "-o")) {
            if (i + 1 >= argc || argv[i + 1][0] == '-') {
                fprintf(stderr, "Missing output file name after -o.\n");
                return 1;
            }

            if (*out_name != NULL) {
                fprintf(stderr, "Output file specified multiple times.\n");
                return 1;
            }

            *out_name = argv[++i];
        }
        else if (!strcmp(argv[i], "-stub")) {
            if (i + 1 >= argc || argv[i + 1][0] == '-') {
                fprintf(stderr, "Missing stub file name after -stub.\n");
                return 1;
            }

            if (*stub_name != NULL) {
                fprintf(stderr, "Stub file specified multiple times.\n");
                return 1;
            }

            *stub_name = argv[++i];
            *platform = CUSTOM_STUB;
        }
        else if (!strcmp(argv[i], "-v")) {
            printf("\x1b[1m%s - v%s\x1b[0m\nName:       %s (%s)\nComp. Date: %s\nAuthor:     %s\n", NAME_SHORT, VERSION, NAME_SHORT, NAME, DATE, AUTHOR);
            return 1;
        }
        else if (!strcmp(argv[i], "-nl")) {
            *linking = false;
        }
        else if (!strcmp(argv[i], "-na")) {
            *assembling = false;
            *linking = false;
        }
        else {
            if (*file_name != NULL) {
                fprintf(stderr, "Multiple input files specified.\n");
                return 1;
            }

            *file_name = argv[i];
        }
    }

    if (*out_name == NULL) {
        *out_name = "STDOUT";
    }

    return 0;
}

void get_names(const char* out_name, char** comp_name, char** asm_name) {
    size_t len = strlen(out_name);
    size_t base_len = len;

    if (len >= 2 && out_name[len - 2] == '.') {
        base_len = len - 2;
    }

    *comp_name = malloc(base_len + 3);
    *asm_name = malloc(base_len + 3);

    if (!*comp_name || !*asm_name) {
        free(*comp_name);
        free(*asm_name);
        *comp_name = NULL;
        *asm_name = NULL;
        return;
    }

    memcpy(*comp_name, out_name, base_len);
    memcpy(*asm_name, out_name, base_len);

    (*comp_name)[base_len] = '.';
    (*comp_name)[base_len + 1] = 's';
    (*comp_name)[base_len + 2] = '\0';

    (*asm_name)[base_len] = '.';
    (*asm_name)[base_len + 1] = 'o';
    (*asm_name)[base_len + 2] = '\0';
}

int main(int argc, char** argv) {
    char* file_name = NULL;
    char* out_name = NULL;
    char* stub_name = NULL;
    Platform platform;

    bool linking = false;
    bool assembling = false;
    if (parse_arguments(argc, argv, &file_name, &out_name, &stub_name, &platform, &linking, &assembling)) {
        return 0;
    }

    char* comp_name;
    char* asm_name;
    get_names(out_name, &comp_name, &asm_name);

    if (comp_name == NULL) {
        fprintf(stderr, "Failed to allocate memory for a string...");
        return 1;
    }

    FILE* file = fopen(file_name, "r");
    
    if (file == NULL) {
        fprintf(stderr, "Failed to open file \"%s\"\n", file_name);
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

    
    char* stub_buffer = "";
    if (platform == CUSTOM_STUB) {
        FILE* stub_file = fopen(stub_name, "rb");

        if (stub_file == NULL) {
            perror("Failed to open file");
            return 1;
        }

        fseek(stub_file, 0, SEEK_END);
        long stub_size = ftell(stub_file);
        rewind(stub_file);

        stub_buffer = malloc(stub_size + 1);

        if (stub_buffer == NULL) {
            perror("malloc");
            fclose(file);
            return 1;
        }

        size_t bytes_read = fread(stub_buffer, 1, stub_size, stub_file);
        stub_buffer[bytes_read] = '\0';

        fclose(stub_file);
    }

    char* optimized = (char*)malloc(i + 1);
    size_t len = optimize_bf(file_buf, i, optimized);

    char* compiled_code = NULL;
    if (compile(optimized, len, &compiled_code, platform, stub_buffer, strlen(stub_buffer)) != 0) {
        fprintf(stderr, "Compilation failed\n");
        free(optimized);
        free(file_buf);
        return 1;
    }

    if (!strcmp(out_name, "STDOUT")) {
        printf("%s\n", compiled_code);
    }
    else {
        FILE* out_file = fopen(comp_name, "w");
        if (out_file == NULL) {
            fprintf(stderr, "Failed to create output file.");
        }
        else {
            fwrite(compiled_code, 1, strlen(compiled_code), out_file);
            fclose(out_file);
        }
    }
    
    // Assemble if possible
    if (assembling && command_exists("nasm")) {
        char* nasm_args[] = {
            "nasm",
            "-f", STD_ARCH,
            comp_name,
            "-o", asm_name,
            NULL
        };

        if (run_command(nasm_args) != 0) {
            fprintf(stderr, "NASM Failed!\n");
        }
    }
    else if (assembling) {
        fprintf(stderr, "NASM not found. Failed to assemble!\n");
        linking = false;
    }

    // Link if possible
    if (linking && command_exists("ld")) {
        char* ld_args[] = {
            "ld",
            asm_name,
            "-o", out_name,
            NULL
        };
        if (run_command(ld_args) != 0) {
            fprintf(stderr, "Linking failed!\n");
            return 1;
        }
   }
    else if (linking) {
        fprintf(stderr, "LD not found. Failed to link!\n");
    }

    free(optimized);
    free(file_buf);
    free(compiled_code);

    return 0;
}
