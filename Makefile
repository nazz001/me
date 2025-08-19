CXX = g++
CXXFLAGS = -std=c++17 -O2 -pthread -Wall -Wextra -Iinclude
SRC = $(wildcard src/*.cpp)
OBJ = $(SRC:.cpp=.o)

all: memfs_cli

memfs_cli: $(SRC)
	$(CXX) $(CXXFLAGS) $^ -o $@

clean:
	rm -f memfs_cli $(OBJ)
