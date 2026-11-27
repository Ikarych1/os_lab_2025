.PHONY: all clean

all: build/client build/server

build/client: src/client.c src/common.h build/liblab6.a
	gcc -pthread src/client.c build/liblab6.a -o build/client

build/server: src/server.c src/common.h build/liblab6.a
	gcc -pthread src/server.c build/liblab6.a -o build/server

build/liblab6.a: build/common.o
	rm -f build/liblab6.a
	ar rcs build/liblab6.a build/common.o

build/common.o: src/common.c src/common.h
	mkdir -p build
	gcc -c src/common.c -o build/common.o

clean:
	rm -rf build
