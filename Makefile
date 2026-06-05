# Build for the matmul exercise.
#
#   make            build ./matmul from your code in matmul_student.c
#   make run        build and run the test cases
#   make gen        regenerate the reference files in tests/
#   make clean      delete the binary
#
# To try different optimisation flags, override CFLAGS on the command line,
# for example:
#   make CFLAGS="-O3 -march=native -funroll-loops -std=c11 -Wall"   (x86, local)
#   make CFLAGS="-O3 -mcpu=native -funroll-loops -std=c11 -Wall"    (Isambard 3)

CC      ?= gcc
CFLAGS  ?= -O2 -std=c11 -Wall -Wextra
LDLIBS  ?= -lm

BIN  := matmul
SRCS := harness.c matmul_student.c
HDRS := matmul.h timer.h

.PHONY: all run gen clean

all: $(BIN)

$(BIN): $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) -o $(BIN) $(SRCS) $(LDLIBS)

run: $(BIN)
	./$(BIN)

gen: $(BIN)
	./$(BIN) gen

clean:
	rm -f $(BIN) $(BIN).exe
