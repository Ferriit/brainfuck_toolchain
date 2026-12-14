#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

#include "comp_commands.h"

#ifdef _WIN32
#define STD_PLATFORM NT
#define STD_ARCH "win64"
#else
#define STD_PLATFORM POSIX
#define STD_ARCH "elf64"
#endif

typedef enum {
    NT,
    POSIX
} Platform;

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

int compile(const char* code, size_t length, char** prog, Platform platform) {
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

        "print_char:\n"
        "    push rax\n"
        "    push rdi\n"
        "    push rsi\n"
        "    push rdx\n"
        "    mov r8b, [r10 + rax]\n"
        "    mov [rel char], r8b\n"
        "    test rbx, rbx\n"
        "    jz print_char_done\n"
        "print_char_loop:\n"
        "    mov eax, 1\n"
        "    mov edi, 1\n"
        "    lea rsi, [rel char]\n"
        "    mov edx, 1\n"
        "    syscall\n"
        "    dec rbx\n"
        "    jnz print_char_loop\n"
        "print_char_done:\n"
        "    pop rdx\n"
        "    pop rsi\n"
        "    pop rdi\n"
        "    pop rax\n"
        "    ret\n"

        "read_char:\n"
        "    push rax\n"
        "    push rbx\n"
        "    push rdi\n"
        "    push rsi\n"
        "    push rdx\n"
        "    mov r9, rax\n"
        "    mov r8, rbx\n"
        "read_char_loop:\n"
        "    test r8, r8\n"
        "    jz read_char_done\n"
        "    xor eax, eax\n"
        "    xor edi, edi\n"
        "    lea rsi, [rel char]\n"
        "    mov edx, 1\n"
        "    syscall\n"
        "    cmp rax, 1\n"
        "    jne read_char_done\n"
        "    mov al, [rel char]\n"
        "    mov [r10 + r9], al\n"
        "    dec r8\n"
        "    jmp read_char_loop\n"
        "read_char_done:\n"
        "    pop rdx\n"
        "    pop rsi\n"
        "    pop rdi\n"
        "    pop rbx\n"
        "    pop rax\n"
        "    ret\n"

        "clamp_pos:\n"
        "    test rax, rax\n"
        "    js clamp_pos_negative\n"
        "    xor rdx, rdx\n"
        "    mov rdi, " TAPE_LEN_STR "\n"
        "    div rdi\n"
        "    mov rax, rdx\n"
        "    ret\n"
        "clamp_pos_negative:\n"
        "    cqo\n"
        "    mov rdi, " TAPE_LEN_STR "\n"
        "    idiv rdi\n"
        "    test rdx, rdx\n"
        "    jz clamp_pos_done\n"
        "    add rdx, " TAPE_LEN_STR "\n"
        "clamp_pos_done:\n"
        "    mov rax, rdx\n"
        "    ret\n"

        "exit:\n"
        "    mov eax, 60\n"
        "    xor edi, edi\n"
        "    syscall\n"
        "    ud2\n"

        "_start:\n"
        "    lea r10, [rel tape]\n"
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

        "print_char:\n"
        "    push rbx\n"
        "    push rsi\n"
        "    sub rsp, 40\n"
        "    mov rsi, rax\n"
        "    mov r8b, [r10 + rsi]\n"
        "    mov [rel char], r8b\n"
        "    test rbx, rbx\n"
        "    jz print_char_done\n"
        "    mov rcx, -11\n"
        "    call GetStdHandle\n"
        "    mov rsi, rax\n"
        "print_char_loop:\n"
        "    mov rcx, rsi\n"
        "    lea rdx, [rel char]\n"
        "    mov r8d, 1\n"
        "    lea r9, [rel bytes_written]\n"
        "    mov qword [rsp + 32], 0\n"
        "    call WriteFile\n"
        "    test eax, eax\n"
        "    jz print_char_done\n"
        "    dec rbx\n"
        "    jnz print_char_loop\n"
        "print_char_done:\n"
        "    add rsp, 40\n"
        "    pop rsi\n"
        "    pop rbx\n"
        "    ret\n"

        "read_char:\n"
        "    push rbx\n"
        "    push rsi\n"
        "    push rdi\n"
        "    sub rsp, 40\n"
        "    mov rsi, rax\n"
        "    mov rdi, rbx\n"
        "    mov rcx, -10\n"
        "    call GetStdHandle\n"
        "    mov rbx, rax\n"
        "read_char_loop:\n"
        "    test rdi, rdi\n"
        "    jz read_char_done\n"
        "    mov rcx, rbx\n"
        "    lea rdx, [rel char]\n"
        "    mov r8d, 1\n"
        "    lea r9, [rel bytes_read]\n"
        "    mov qword [rsp + 32], 0\n"
        "    call ReadFile\n"
        "    test eax, eax\n"
        "    jz read_char_done\n"
        "    cmp dword [rel bytes_read], 1\n"
        "    jne read_char_done\n"
        "    mov al, [rel char]\n"
        "    mov [r10 + rsi], al\n"
        "    inc rsi\n"
        "    dec rdi\n"
        "    jmp read_char_loop\n"
        "read_char_done:\n"
        "    add rsp, 40\n"
        "    pop rdi\n"
        "    pop rsi\n"
        "    pop rbx\n"
        "    ret\n"

        "clamp_pos:\n"
        "    test rax, rax\n"
        "    js clamp_pos_negative\n"
        "    xor rdx, rdx\n"
        "    mov rdi, " TAPE_LEN_STR "\n"
        "    div rdi\n"
        "    mov rax, rdx\n"
        "    ret\n"
        "clamp_pos_negative:\n"
        "    cqo\n"
        "    mov rdi, " TAPE_LEN_STR "\n"
        "    idiv rdi\n"
        "    test rdx, rdx\n"
        "    jz clamp_pos_done\n"
        "    add rdx, " TAPE_LEN_STR "\n"
        "clamp_pos_done:\n"
        "    mov rax, rdx\n"
        "    ret\n"

        "exit:\n"
        "    xor ecx, ecx\n"
        "    sub rsp, 40\n"
        "    call ExitProcess\n"
        "    ud2\n"

        "_start:\n"
        "    lea r10, [rel tape]\n"
        "    xor eax, eax\n";

    char* out_data;

    if (platform == POSIX) {
        out_data = (char*)malloc(sizeof(start_posix));
        if (!out_data) {
            free(num_buf);
            return 1;
        }

        memcpy(out_data, start_posix, sizeof(start_posix));
    } else {
        out_data = (char*)malloc(sizeof(start_nt));
        if (!out_data) {
            free(num_buf);
            return 1;
        }

        memcpy(out_data, start_nt, sizeof(start_nt));
    }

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

            char buf[512];
            int id = 0;
            switch (code[i]) {
                case '>':
                    snprintf(buf, sizeof(buf),
                        "    add rax, %d\n"
                        "    call clamp_pos\n",
                        count);
                    append(&out_data, buf);
                    break;

                case '<':
                    snprintf(buf, sizeof(buf),
                        "    sub rax, %d\n"
                        "    call clamp_pos\n",
                        count);
                    append(&out_data, buf);
                    break;

                case '+':
                    snprintf(buf, sizeof(buf),
                        "    add byte [r10 + rax], %d\n",
                        count);
                    append(&out_data, buf);
                    break;

                case '-':
                    snprintf(buf, sizeof(buf),
                        "    sub byte [r10 + rax], %d\n",
                        count);
                    append(&out_data, buf);
                    break;

                case '.':
                    snprintf(buf, sizeof(buf),
                        "    mov rbx, %d\n"
                        "    call print_char\n",
                        count);
                    append(&out_data, buf);
                    break;

                case ',':
                    snprintf(buf, sizeof(buf),
                        "    mov rbx, %d\n"
                        "    call read_char\n",
                        count);
                    append(&out_data, buf);
                    break;

                case '[':
                    if (loop_depth >= MAX_LOOP_DEPTH)
                        return 1;

                    id = loop_id++;
                    loop_stack[loop_depth++] = id;

                    snprintf(buf, sizeof(buf),
                        "    cmp byte [r10 + rax], 0\n"
                        "    je .end_%d\n"
                        ".start_%d:\n",
                        id, id);

                    append(&out_data, buf);
                    break;

                case ']':
                    if (loop_depth == 0)
                        return 1;

                    id = loop_stack[--loop_depth];

                    snprintf(buf, sizeof(buf),
                        "    cmp byte [r10 + rax], 0\n"
                        "    jne .start_%d\n"
                        ".end_%d:\n",
                        id, id);

                    append(&out_data, buf);
                    break;
            }
        }
    }
    free(num_buf);

    append(&out_data, "    call exit\n");

    if (loop_depth != 0)
        return 1;

    *prog = out_data;
    return 0;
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

int parse_arguments(int argc, char** argv, char** file_name, char** out_name, Platform* platform, bool* linking, bool* assembling) {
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
        else if (!strcmp(argv[i], "--help")) {
            printf("\x1b[1mFBFC\n\t--help\x1b[0m - Show this help menu.\n\t\x1b[1m"
                    "-posix\x1b[0m - Compile specifically for POSIX targets (Linux, MacOS, BSD, etc).\n\t\x1b[1m"
                    "-nt\x1b[0m - Compile specifically for NT targets (Windows).\n\t\x1b[1m"
                    "-o\x1b[0m - Interpret next argument as output file name. \x1b[3mSTDOUT\x1b[0m will print it to the terminal instead and is also the default value.\n\t\x1b[1m"
                    "-nl\x1b[0m - Turns off linking. Standard with \x1b[3m-o STDOUT\x1b[0m.\n\t\x1b[1m"
                    "-na\x1b[0m - Turns off assembling and linking. Standard with \x1b[3m-o STDOUT\x1b[0m\n\t"
                    "Any other argument will be interpreted as a file name.\n");
            return 1;
        }
        else if (!strcmp(argv[i], "-o")) {
        }
        else if (!strcmp(argv[i], "-nl")) {
            *linking = false;
        }
        else if (!strcmp(argv[i], "-na")) {
            *assembling = false;
            *linking = false;
        }
        else {
            if (!strcmp(argv[i-1], "-o")) {
                *out_name = argv[i];
            }
            else {
                *file_name = argv[i];
            }
        }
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
    char* out_name = "STDOUT";
    Platform platform;

    bool linking = false;
    bool assembling = false;
    if (parse_arguments(argc, argv, &file_name, &out_name, &platform, &linking, &assembling)) {
        return 0;
    }

    FILE* file = fopen(file_name, "r");
    
    if (file == NULL) {
        fprintf(stderr, "Failed to open file \"%s\"\n", file_name);
        return 1;
    }

    char* comp_name;
    char* asm_name;
    get_names(out_name, &comp_name, &asm_name);

    if (comp_name == NULL) {
        fprintf(stderr, "Failed to allocate memory for a string...");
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

    char* compiled_code = NULL;
    if (compile(optimized, len, &compiled_code, platform) != 0) {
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
