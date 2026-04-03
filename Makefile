# Compiler and flags
CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wno-sign-compare -Wno-unused-variable -Wno-unused-but-set-variable

# Source files (everything except a standalone main)
SRCS = Processor.cpp ExecutionUnit.cpp LoadStoreQueue.cpp BranchPredictor.cpp helpers.cpp
OBJS = $(SRCS:.cpp=.o)

# ==========================================
# make compile FILE=<filename.cpp>
# ==========================================
# Compiles your main + all simulator sources.
compile:
	@echo "Compiling simulator..."
	$(CXX) $(CXXFLAGS) $(FILE) $(SRCS) -o main
	@echo "Build successful, 'main' created."

# ==========================================
# make run FILE=<filename.s>
# ==========================================
# Preprocesses an assembly file (resolves labels, etc.)
run:
	@echo "Preprocessing $(FILE)..."
	python3 compiler.py $(FILE)
	@echo "Preprocessing complete."

# ==========================================
# make build
# ==========================================
# Compiles the test-runner main (main.cpp) with all sources.
build:
	@echo "Building test runner..."
	$(CXX) $(CXXFLAGS) main.cpp $(SRCS) -o main
	@echo "Build successful, 'main' created."

# ==========================================
# make test
# ==========================================
# Builds and runs all 5 test cases.
test: build
	@echo "Running all tests..."
	./main

# ==========================================
# make test-one N=<1-5>
# ==========================================
# Builds and runs a single test case.
# Usage: make test-one N=3
test-one: build
	@echo "Running test $(N)..."
	./main -test $(N)

# ==========================================
# make sim FILE=<filename.s>
# ==========================================
# Compile with a one-off custom main and run a single .s file directly.
# Usage: make sim FILE=programs/code1.txt
sim: build
	@echo "Running simulator on $(FILE)..."
	./main $(FILE)

# ==========================================
# make clean
# ==========================================
clean:
	@echo "Cleaning up..."
	rm -f main $(OBJS)
	@echo "Done."

.PHONY: compile run build test test-one sim clean