CXX      := clang++
CXXFLAGS := -std=c++17 -Wall -Wextra -O2 -Isrc
SRC      := $(wildcard src/*.cpp)
OBJ      := $(SRC:src/%.cpp=build/%.o)
TARGET   := build/kvstore

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CXX) $(CXXFLAGS) -o $@ $^

build/%.o: src/%.cpp
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/test_hashTable: tests/test_hashTable.cpp src/hashTable.h
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -o $@ tests/test_hashTable.cpp

test: build/test_hashTable
	./build/test_hashTable

clean:
	rm -rf build

.PHONY: all clean test