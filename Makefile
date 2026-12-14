CXX = c++
CPPFLAGS += -Isrc
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra -Wpedantic

# параметры запуска
SERIES ?= 0
RUN ?= 1
OUT ?= results
SEED ?=
CSV ?= $(OUT)/runs.csv
BOARD ?= $(OUT)/series_$(SERIES)_run_$(RUN)_sol.txt
# широкие символы: ncursesw на linux, системная ncurses на macos
CURSES_LIBS ?= $(shell pkg-config --libs ncursesw 2>/dev/null || echo -lncurses)
CURSES_CPPFLAGS ?= $(shell pkg-config --cflags ncursesw 2>/dev/null)

.PHONY: all test run study plot visualize clean

all: build/life_ga build/life_tests build/fitness_tests build/operator_tests build/genetic_algorithm_tests build/board_io_tests build/experiment_tests build/plotter_tests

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

GA_HEADERS = src/genetic_algorithm.hpp src/selection.hpp src/crossover.hpp src/mutation.hpp src/fitness.hpp src/population.hpp src/genome.hpp

build/genetic_algorithm_tests: build/life.o build/fitness.o build/selection.o build/crossover.o build/mutation.o build/genetic_algorithm.o build/genetic_algorithm_tests.o
	$(CXX) $(CXXFLAGS) $^ -o $@

build/genetic_algorithm.o: src/genetic_algorithm.cpp $(GA_HEADERS) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

build/genetic_algorithm_tests.o: tests/genetic_algorithm_tests.cpp $(GA_HEADERS) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

build/life_ga: build/life.o build/fitness.o build/selection.o build/crossover.o build/mutation.o build/genetic_algorithm.o build/board_io.o build/experiment.o build/plotter.o build/visualizer.o build/main.o
	$(CXX) $(CXXFLAGS) $^ $(CURSES_LIBS) -o $@

build/main.o: src/main.cpp src/experiment.hpp src/plotter.hpp src/board_io.hpp src/visualizer.hpp $(GA_HEADERS) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

build/board_io.o: src/board_io.cpp src/board_io.hpp src/genome.hpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

build/board_io_tests: build/board_io.o build/board_io_tests.o
	$(CXX) $(CXXFLAGS) $^ -o $@

build/board_io_tests.o: tests/board_io_tests.cpp src/board_io.hpp src/genome.hpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

build/experiment.o: src/experiment.cpp src/experiment.hpp src/board_io.hpp src/life.hpp $(GA_HEADERS) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

build/experiment_tests: build/life.o build/fitness.o build/selection.o build/crossover.o build/mutation.o build/genetic_algorithm.o build/board_io.o build/experiment.o build/experiment_tests.o
	$(CXX) $(CXXFLAGS) $^ -o $@

build/experiment_tests.o: tests/experiment_tests.cpp src/experiment.hpp src/board_io.hpp src/life.hpp $(GA_HEADERS) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

build/plotter.o: src/plotter.cpp src/plotter.hpp src/experiment.hpp third_party/plot.h $(GA_HEADERS) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

build/plotter_tests: build/plotter.o build/plotter_tests.o
	$(CXX) $(CXXFLAGS) $^ -o $@

build/plotter_tests.o: tests/plotter_tests.cpp src/plotter.hpp src/experiment.hpp $(GA_HEADERS) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

build/visualizer.o: src/visualizer.cpp src/visualizer.hpp src/life.hpp src/genome.hpp | build
	$(CXX) $(CPPFLAGS) $(CURSES_CPPFLAGS) $(CXXFLAGS) -D_XOPEN_SOURCE_EXTENDED -c $< -o $@

build:
	mkdir -p build

# собирает программу и запускает один прогон
run: build/life_ga
	./build/life_ga --series "$(or $(word 1,$(RUN_ARGS)),$(SERIES))" --run "$(or $(word 2,$(RUN_ARGS)),$(RUN))" --out "$(or $(word 4,$(RUN_ARGS)),$(OUT))" $(if $(or $(word 3,$(RUN_ARGS)),$(SEED)),--seed "$(or $(word 3,$(RUN_ARGS)),$(SEED))")

# запускает все 100 прогонов исследования
study: build/life_ga
	./build/life_ga study --out "$(or $(word 2,$(STUDY_ARGS)),$(OUT))" $(if $(or $(word 1,$(STUDY_ARGS)),$(SEED)),--seed "$(or $(word 1,$(STUDY_ARGS)),$(SEED))")

# строит графики по готовому csv без новых прогонов
plot: build/life_ga
	./build/life_ga plot --csv "$(CSV)" --out "$(OUT)"

# показывает сохранённое начальное поле и 100 шагов жизни
visualize: build/life_ga
	./build/life_ga visualize --board "$(or $(word 1,$(VISUALIZE_ARGS)),$(BOARD))"

# удаляет всё содержимое results, сохраняя папку
clean:
	if [ -d results ]; then find results -mindepth 1 -delete; fi

test: all
	./build/life_tests
	./build/fitness_tests
	./build/operator_tests
	./build/genetic_algorithm_tests
	./build/board_io_tests
	./build/experiment_tests
	./build/plotter_tests

# после команды остальные слова считаются параметрами
COMMAND := $(firstword $(MAKECMDGOALS))
ifneq ($(filter run study visualize,$(COMMAND)),)
EXTRA_ARGS := $(wordlist 2,$(words $(MAKECMDGOALS)),$(MAKECMDGOALS))
ifeq ($(COMMAND),run)
RUN_ARGS := $(EXTRA_ARGS)
ifneq ($(word 5,$(RUN_ARGS)),)
$(error usage: make run [series] [run] [seed] [out])
endif
else ifeq ($(COMMAND),study)
STUDY_ARGS := $(EXTRA_ARGS)
ifneq ($(word 3,$(STUDY_ARGS)),)
$(error usage: make study [seed] [out])
endif
else
VISUALIZE_ARGS := $(EXTRA_ARGS)
ifneq ($(word 2,$(VISUALIZE_ARGS)),)
$(error usage: make visualize [board])
endif
endif
ifneq ($(filter all test run study plot visualize clean build build/%,$(EXTRA_ARGS)),)
$(error arguments must not match build targets; use OUT=path for these directories)
endif
ifneq ($(strip $(EXTRA_ARGS)),)
# make не должен искать отдельные правила для параметров
.PHONY: $(sort $(EXTRA_ARGS))
$(sort $(EXTRA_ARGS)):
	@:
endif
endif
