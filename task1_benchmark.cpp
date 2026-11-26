#include "task1_benchmark.h"
#include "task1_sync.h"

#include <cstdint>

using namespace std;

namespace {

// Универсальная функция замера времени для любого теста
template <typename Func>
void runGoogleBenchmark(benchmark::State& state, Func fn, unsigned int seedOffset) {
    int numThreads = static_cast<int>(state.range(0)); // Берём число потоков из настроек
    int iterations = static_cast<int>(state.range(1)); // Берём число повторений
    unsigned int seed = seedOffset;

    // Главный цикл замера (библиотека сама решает, сколько раз его прокрутить)
    for (auto _ : state) {
        (void)_;
        SingleRunOutput out = fn(numThreads, iterations, ++seed); // Запуск теста
        benchmark::DoNotOptimize(out.count); // Не даём компилятору вырезать вычисления
        benchmark::ClobberMemory();          // Сбрасываем кэш оптимизаций памяти
    }

    // Считаем общее число операций для вывода скорости в таблице
    int64_t totalItems = static_cast<int64_t>(state.iterations()) *
                         static_cast<int64_t>(numThreads) *
                         static_cast<int64_t>(iterations);
    state.SetItemsProcessed(totalItems);
}

} 

// Обёртки для запуска каждого конкретного примитива со своим seed
void BM_Mutex(benchmark::State& state)     { runGoogleBenchmark(state, runWithMutex, 1000u); }
void BM_Semaphore(benchmark::State& state) { runGoogleBenchmark(state, runWithSemaphore, 2000u); }
void BM_Barrier(benchmark::State& state)   { runGoogleBenchmark(state, runWithBarrier, 3000u); }
void BM_SpinLock(benchmark::State& state)  { runGoogleBenchmark(state, runWithSpinLock, 4000u); }
void BM_SpinWait(benchmark::State& state)  { runGoogleBenchmark(state, runWithSpinWait, 5000u); }
void BM_Monitor(benchmark::State& state)   { runGoogleBenchmark(state, runWithMonitor, 6000u); }

// Регистрация тестов: прогоняем на 2, 4 и 8 потоках по 2000 итераций, время в миллисекундах
BENCHMARK(BM_Mutex)
    ->Args({2, 2000})->Args({4, 2000})->Args({8, 2000})
    ->UseRealTime()->Unit(benchmark::kMillisecond);

BENCHMARK(BM_Semaphore)
    ->Args({2, 2000})->Args({4, 2000})->Args({8, 2000})
    ->UseRealTime()->Unit(benchmark::kMillisecond);

BENCHMARK(BM_Barrier)
    ->Args({2, 2000})->Args({4, 2000})->Args({8, 2000})
    ->UseRealTime()->Unit(benchmark::kMillisecond);

BENCHMARK(BM_SpinLock)
    ->Args({2, 2000})->Args({4, 2000})->Args({8, 2000})
    ->UseRealTime()->Unit(benchmark::kMillisecond);

BENCHMARK(BM_SpinWait)
    ->Args({2, 2000})->Args({4, 2000})->Args({8, 2000})
    ->UseRealTime()->Unit(benchmark::kMillisecond);

BENCHMARK(BM_Monitor)
    ->Args({2, 2000})->Args({4, 2000})->Args({8, 2000})
    ->UseRealTime()->Unit(benchmark::kMillisecond);

// Точка входа: заменяет main(), запускает все тесты и рисует таблицу результатов
BENCHMARK_MAIN();
