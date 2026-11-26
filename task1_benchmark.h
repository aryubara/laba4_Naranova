#ifndef TASK1_BENCHMARK_H
#define TASK1_BENCHMARK_H

#include <benchmark/benchmark.h>

using namespace std;

void BM_Mutex(benchmark::State& state);
void BM_Semaphore(benchmark::State& state);
void BM_Barrier(benchmark::State& state);
void BM_SpinLock(benchmark::State& state);
void BM_SpinWait(benchmark::State& state);
void BM_Monitor(benchmark::State& state);

#endif
