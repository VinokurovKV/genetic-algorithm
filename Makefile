CXX = c++
CPPFLAGS += -Isrc
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra -Wpedantic

.PHONY: all test

all: build/life_tests build/fitness_tests build/operator_tests

build/life_tests: build/life.o build/life_tests.o
	$(CXX) $(CXXFLAGS) $^ -o $@

build/life.o: src/life.cpp src/life.hpp src/genome.hpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

build/life_tests.o: tests/life_tests.cpp src/life.hpp src/genome.hpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

build/fitness_tests: build/life.o build/fitness.o build/fitness_tests.o
	$(CXX) $(CXXFLAGS) $^ -o $@

build/fitness.o: src/fitness.cpp src/fitness.hpp src/population.hpp src/life.hpp src/genome.hpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

build/fitness_tests.o: tests/fitness_tests.cpp src/fitness.hpp src/population.hpp src/genome.hpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

build/operator_tests: build/selection.o build/crossover.o build/mutation.o build/operator_tests.o
	$(CXX) $(CXXFLAGS) $^ -o $@

build/selection.o: src/selection.cpp src/selection.hpp src/population.hpp src/genome.hpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

build/crossover.o: src/crossover.cpp src/crossover.hpp src/genome.hpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

build/mutation.o: src/mutation.cpp src/mutation.hpp src/genome.hpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

build/operator_tests.o: tests/operator_tests.cpp src/selection.hpp src/crossover.hpp src/mutation.hpp src/population.hpp src/genome.hpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

build:
	mkdir -p build

test: all
	./build/life_tests
	./build/fitness_tests
	./build/operator_tests
