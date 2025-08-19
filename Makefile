CXX = g++
CXXFLAGS = -std=c++17 -O2 -pthread -Wall -Wextra -Iinclude

SRC = $(wildcard src/*.cpp)
OBJ = $(SRC:.cpp=.o)

all: memfs_cli memfs_server

# CLI build (main.cpp + memfs.cpp)
memfs_cli: src/main.cpp src/memfs.cpp
	$(CXX) $(CXXFLAGS) $^ -o $@

# Server build (server.cpp + memfs.cpp)
memfs_server: src/server.cpp src/memfs.cpp
	$(CXX) $(CXXFLAGS) $^ -o $@

clean:
	rm -f memfs_cli memfs_server $(OBJ)
