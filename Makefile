CXX = g++
CXXFLAGS = -std=c++17 -O2 -pthread -Wall -Wextra -Iinclude

BIN_DIR = build
CLI_BIN = $(BIN_DIR)/memfs_cli
SRV_BIN = $(BIN_DIR)/memfs_server
BCH_BIN = $(BIN_DIR)/bench_memfs

.PHONY: all clean dirs

all: dirs $(CLI_BIN) $(SRV_BIN) $(BCH_BIN)

dirs:
	mkdir -p $(BIN_DIR)

# CLI
$(CLI_BIN): src/main.cpp src/memfs.cpp
	$(CXX) $(CXXFLAGS) $^ -o $@

# Server (drop threadpool.cpp if unused)
$(SRV_BIN): src/server.cpp src/memfs.cpp
	$(CXX) $(CXXFLAGS) $^ -o $@

# Benchmark
$(BCH_BIN): bench/benchmark.cpp src/memfs.cpp
	$(CXX) $(CXXFLAGS) $^ -o $@

clean:
	rm -rf $(BIN_DIR)
