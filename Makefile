CXX      = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -Iinclude

SRC = src/grammar.cpp \
      src/lr1.cpp \
      src/parser.cpp \
      main/main.cpp

TARGET = build/lr1_parser

all: $(TARGET)

$(TARGET): $(SRC) | build
	$(CXX) $(CXXFLAGS) $(SRC) -o $(TARGET)

build:
	mkdir -p build

run: $(TARGET)
	./$(TARGET) "id = * id" lr1_data.json

clean:
	rm -rf build lr1_data.json