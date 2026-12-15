# Ferriit's Brainfuck Toolchain

This repository contains a compiler and an interpreter for brainfuck. 
The interpreter shows similar performance as [bfi](https://github.com/eriknyquist/bfi/tree/master) while the compiler gives faster results than [bfc](https://github.com/Kaamkiya/bfc) (tested with -O0 because otherwise it's no fair :c).

## Performance
The data for the following table was tested with [hanoi.bf](tests/hanoi.bf) on a PC running Arch Linux with a Ryzen 5 5600 (4.1GHz) and 16GB 3200MHz RAM.

| Tool | Time (s) | Target language (If any) | Implementation Language | Type | Command |
|:-----|:--------:|:------------------------:|:-----------------------:|:---:|:-------:|
| FBFC | 3.48 | x86_64 assembly | C | Compiler | fbfc hanoi.bf -o hanoi |
| BFC | 7.73 | C | C | Compiler | bfc hanoi.bf > hanoi.c && gcc hanoi.c -o hanoi -O0 |
| BFI | 25.47 | N/A | Python | Interpreter | bfi hanoi.bf |
| FBFI | 27.91 | N/A | C | Interpreter | fbfi hanoi.bf |

Although BFC finishes almost instantly with -O3, it takes far longer to compile and is using GCC for heavy lifting.

## Installation

`ld` and `nasm` as required on all platforms.

### POSIX
To install `fbfi` and `fbfc`, just clone the repository and run
`sudo make install`

### Windows/NT
Installation not properly automated. Just compile `src/comp.c` and `src/inter.c` separately. The executables are the compiler and interpreter.

## Arguments
### Interpreter
Just takes a single file name and runs it until completion.

### Compiler
 - --help - Shows a help message
 - -v - Shows version
 - -posix - Compiles specifically for posix. Not required when already on posix.
 - -nt - Compiles specifically for NT. Not required when already on NT.
 - -minstub - Uses a small stub. Requires another object file to define functions used by the assembled file. See specification below.
 - -o <file> - Sets the output file. Adds .s and .o to the assembly and object files.
 - -nl - Turns off the linking stage.
 - -na - Turns off the assembling stage, leaving only a compiled assembly file.
 - All other arguments are interpreted as file names.

## Stub specification

### Callee-saved registers
The following registers have to be restored by every function that touches them.
 - RAX - Has to contain the position on the tape at the start and end of all functions.
 - RBX - Contains a count when it's required.
 - R12 - Contains a pointer to the tape.

### Required functions
The following is a list of all functions that have to be defined outside the minstub in order for it to function. Assume RBX never goes below 1 for the functions that take it as an argument.

 - bf_read_char - Sets the current tape position [r12+rax] to one character of user input rbx times. Called on "," operations.
 - bf_print_char - Prints the character on the current tape position [r12+rax] rbx times. Called on "." operations.
 - bf_clamp_pos - Wraps the position if it's outside of the bounds (defined as 30000 8-bit cells). Called after the position gets moved in such a way that it could go outside bounds.
 - bf_exit - Exits the program. Always called at the end of the program.

#### Extra thigs required for fully custom stub
 - Must end with the entry point for brainfuck (usually \_start).
 - Must define the tape as `tape resb 30000` in .bss. Use another value if you've manually changed it in the compiler's source code.
 - Must initialize eax to zero.

### Last notes
Try to compile some of the test programs in [tests/](tests/). [examples/](examples/) contains a few example stubs. Use the commands specified in their own `compile.sh` files to do so.
