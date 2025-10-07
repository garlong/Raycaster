libs_include := -I./SDL2/include/SDL2
libs_path := -L./SDL2/lib

all:
	gcc main.c -Wl,-subsystem,windows ${libs_include} ${libs_path} -Wall -lmingw32 -lSDL2main -lSDL2 -o main