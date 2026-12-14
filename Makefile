CC = gcc
CFLAGS = -O3 -march=native -flto -DDATE='"$(shell date +%Y-%m-%d)"'

dist_dir = dist/

COMP_TARGET = dist/fbfc
INTER_TARGET = dist/fbfi

COMP_SRC = src/comp.c
INTER_SRC = src/inter.c

INSTALL_DIR = /bin/

.PHONY: all

all: $(COMP_TARGET) $(INTER_TARGET) build

$(dist_dir):
	@mkdir -p $(dist_dir)

$(COMP_TARGET): $(dist_dir)
	$(CC) $(COMP_SRC) -o $(COMP_TARGET) $(CFLAGS)

$(INTER_TARGET): $(dist_dir)
	$(CC) $(INTER_SRC) -o $(INTER_TARGET) $(CFLAGS)

build: $(COMP_TARGET) $(INTER_TARGET)

install: build
	@echo "==== Installing Ferriit's Brainfuck Compiler and Interpreter ===="
	mv $(COMP_TARGET) $(INTER_TARGET) $(INSTALL_DIR)

clean:
	rm -rf dist/
