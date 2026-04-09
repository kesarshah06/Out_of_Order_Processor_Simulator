# Compiler and flags
CXX      = g++
CXXFLAGS = -std=c++17 -g

# Source files
SRCS = main.cpp Processor.cpp ExecutionUnit.cpp BranchPredictor.cpp LoadStoreQueue.cpp helpers.cpp


# make          →  build the simulator
all: main

main: $(SRCS)
	$(CXX) $(CXXFLAGS) $(SRCS) -o main
	@echo "Build successful — 'main' created."


# make compile FILE=<filename.cpp>

compile:
	@echo "Compiling simulator:"
	$(CXX) $(CXXFLAGS) $(SRCS) -o main
	@echo "Build successful — 'main' created."

# make run FILE=<filename.s>
run: main
	@echo "Running simulator on $(FILE)..."
	./main $(FILE)
	@echo "Done."
# make test     

test: main
	./main

# make clean    →  remove build artifacts
clean:
	rm -f main

.PHONY: all compile run test clean