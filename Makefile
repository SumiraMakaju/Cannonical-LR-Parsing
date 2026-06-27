CXX      = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -Iinclude
RFLAGS   = -O2 -DNDEBUG

# Source files — main/ and src/ are separate folders
SRC_MAIN = main/main.cpp
SRC_LIB  = src/grammar.cpp \
            src/lr1.cpp     \
            src/parser.cpp

SRC_ALL  = $(SRC_MAIN) $(SRC_LIB)

TARGET   = build/lr1_parser
INSTALL  = /usr/local/bin/lr1_parser

# Default: debug build
all: $(TARGET)

$(TARGET): $(SRC_ALL) | build
	$(CXX) $(CXXFLAGS) $(SRC_ALL) -o $(TARGET)

# Optimised release build
release: $(SRC_ALL) | build
	$(CXX) $(CXXFLAGS) $(RFLAGS) $(SRC_ALL) -o $(TARGET)

build:
	mkdir -p build

# Run the canonical test string
run: $(TARGET)
	./$(TARGET) "id = * id"

# Run all test cases
test: $(TARGET)
	@echo "--- id = * id   (expect ACCEPTED) ---" && ./$(TARGET) -q "id = * id"     && echo PASS || echo FAIL
	@echo "--- id          (expect ACCEPTED) ---" && ./$(TARGET) -q "id"             && echo PASS || echo FAIL
	@echo "--- * id        (expect ACCEPTED) ---" && ./$(TARGET) -q "* id"           && echo PASS || echo FAIL
	@echo "--- id = id     (expect ACCEPTED) ---" && ./$(TARGET) -q "id = id"        && echo PASS || echo FAIL
	@echo "--- * * id      (expect ACCEPTED) ---" && ./$(TARGET) -q "* * id"         && echo PASS || echo FAIL
	@echo "--- id = * * id (expect ACCEPTED) ---" && ./$(TARGET) -q "id = * * id"    && echo PASS || echo FAIL
	@echo "--- id = x      (expect REJECTED) ---" && ./$(TARGET) -q "id = x" 2>/dev/null && echo FAIL || echo PASS

# Print full report
report: $(TARGET)
	./$(TARGET) --report "id = * id"

# Print trace only
trace: $(TARGET)
	./$(TARGET) --trace "id = * id"

# Print JSON to stdout
json: $(TARGET)
	./$(TARGET) --json --quiet "id = * id"

# Install to system path (requires sudo)
install: release
	cp $(TARGET) $(INSTALL)
	@echo "Installed to $(INSTALL)"

clean:
	rm -rf build lr1_data.json

.PHONY: all release run test report trace json install clean