CXX        := g++
CXXFLAGS   := -std=c++17 -O2 -Wall -Wextra -Wpedantic -pthread
BENCHFLAGS := -std=c++17 -O2 -Wall -Wextra -pthread
DBGFLAGS   := -std=c++17 -g -O0 -Wall -Wextra -Wpedantic -fsanitize=address,undefined -pthread
TARGET     := lab4
BENCH_BIN  := lab4_bench

SRCS       := main.cpp input_utils.cpp stopwatch.cpp sync_primitives.cpp task1_sync.cpp task2_geo.cpp task3_philosophers.cpp
OBJS       := $(SRCS:.cpp=.o)
HEADERS    := input_utils.h stopwatch.h sync_primitives.h task1_sync.h task2_geo.h task3_philosophers.h

BENCH_SRCS := task1_benchmark.cpp input_utils.cpp stopwatch.cpp sync_primitives.cpp task1_sync.cpp

.PHONY: all bench run run-bench debug clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^

%.o: %.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) -c $< -o $@

bench: $(BENCH_BIN)

$(BENCH_BIN): $(BENCH_SRCS) task1_benchmark.h $(HEADERS)
	$(CXX) $(BENCHFLAGS) -o $@ $(BENCH_SRCS) -lbenchmark -pthread

run: $(TARGET)
	./$(TARGET)

run-bench: $(BENCH_BIN)
	./$(BENCH_BIN)

debug:
	$(CXX) $(DBGFLAGS) -o $(TARGET)_dbg $(SRCS)

clean:
	rm -f $(OBJS) $(TARGET) $(TARGET)_dbg $(BENCH_BIN)
