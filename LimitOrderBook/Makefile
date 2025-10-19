# Production Makefile - Order Book Library Only

CXX := g++
AR := ar

CXXFLAGS := -std=c++17 -O3 -DNDEBUG -march=native -mtune=native -flto=auto -fuse-linker-plugin \
            -pipe -ffast-math -funroll-loops -finline-functions -fomit-frame-pointer \
            -Wall -Wextra -pedantic
ARFLAGS := rcs

SRC := Order_Book.cpp
HDR := order_book.h types.h fast_hash_map.h memory_pool.h
OBJ := Order_Book.o
LIB := liborderbook.a

.PHONY: all clean help

all: $(LIB)

$(OBJ): $(SRC) $(HDR)
	$(CXX) $(CXXFLAGS) -c $(SRC) -o $(OBJ)

$(LIB): $(OBJ)
	$(AR) $(ARFLAGS) $(LIB) $(OBJ)

clean:
	@echo Cleaning production build artifacts...
	-@del /Q /F $(OBJ) 2> NUL
	-@del /Q /F $(LIB) 2> NUL
	-@del /Q /F *.o 2> NUL
	-@del /Q /F *.a 2> NUL
	-@del /Q /F *.exe 2> NUL
	@echo ✓ Clean complete!

help:
	@echo Order Book - Production Build System
	@echo
	@echo Targets:
	@echo   all    - Build static library $(LIB)
	@echo   clean  - Remove build artifacts
	@echo   help   - Show this help message
