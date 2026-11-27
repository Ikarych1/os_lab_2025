.PHONY: all clean

all: build/tcpclient build/tcpserver build/udpclient build/udpserver

build/tcpclient: src/tcpclient.c
	mkdir -p build
	gcc src/tcpclient.c -o build/tcpclient

build/tcpserver: src/tcpserver.c
	mkdir -p build
	gcc src/tcpserver.c -o build/tcpserver

build/udpclient: src/udpclient.c
	mkdir -p build
	gcc src/udpclient.c -o build/udpclient

build/udpserver: src/udpserver.c
	mkdir -p build
	gcc src/udpserver.c -o build/udpserver

clean:
	rm -rf build
