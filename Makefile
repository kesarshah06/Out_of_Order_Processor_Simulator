# Compiler and flags
CXX      = g++
CXXFLAGS = -std=c++17 -g

# Source files
SRCS = main.cpp Processor.cpp ExecutionUnit.cpp BranchPredictor.cpp LoadStoreQueue.cpp helpers.cpp


# make          →  build the simulator
all: main

main: $(SRCS)
	$(CXX) $(CXXFLAGS) $(SRCS) -o main

# make compile FILE=<filename.cpp>

compile:

	$(CXX) $(CXXFLAGS) $(SRCS) -o main
	
# make run FILE=<filename.s>
run: main
	
	./main $(FILE)
	
# make test     

test: main
	./main

# make clean    →  remove build artifacts
clean:
	rm -f main

.PHONY: all compile run test clean