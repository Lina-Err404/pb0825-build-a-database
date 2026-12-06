CXX      := clang++
CXXFLAGS := -std=c++17 -Wall -Wextra -O2 -Isrc
SRC      := $(wildcard src/*.cpp)
OBJ      := $(SRC:src/%.cpp=build/%.o)
LIB_OBJ  := $(filter-out build/main.o,$(OBJ))
HEADERS  := $(wildcard src/*.h)
TARGET   := build/kvstore

TEST_SRC := $(wildcard tests/test_*.cpp)
TEST_BIN := $(TEST_SRC:tests/%.cpp=build/%)

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CXX) $(CXXFLAGS) -o $@ $^

build/%.o: src/%.cpp $(HEADERS)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/test_%: tests/test_%.cpp $(LIB_OBJ) $(HEADERS)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -o $@ $< $(LIB_OBJ)

test: $(TEST_BIN)
	@for t in $(TEST_BIN); do ./$$t || exit 1; done

clean:
	rm -rf build

.PHONY: all clean test