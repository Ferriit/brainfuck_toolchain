This example is one that uses SDL for the main implementation. It's not included by standard, and so it's defined separately.

To make this work, some Brainfuck commands have been remapped.
- First 256 cells - 16x16 screen displayed using RGB332. (3 Red, 3 Green, 2 Blue)
- . - Tell SDL to re-render the screen. Also waits so it runs at a fixed speed (Default=30. Change the target with the compilation option -DTARGET_FPS=[fps])
- , - Still gets a key input, as usual.

To compile it, simply run the compile.sh script in the root of the repository.

