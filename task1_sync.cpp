#include "task1_sync.h"
#include "input_utils.h"
#include "stopwatch.h"
#include "sync_primitives.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <mutex> //встроенный мьютекс
#include <random>
#include <sstream>
#include <thread>
#include <vector>

using namespace std;

namespace {

// Генерирует уникальное стартовое число (seed) для каждого потока на основе времени и номера потока
unsigned int makeThreadSeed(unsigned int baseSeed, int threadIdx) {
    auto nowTicks = static_cast<unsigned int>(
        chrono::steady_clock::now().time_since_epoch().count() & 0xFFFFFFFFu
    );
    return baseSeed ^ (static_cast<unsigned int>(threadIdx + 1) * 2654435761u) ^ nowTicks;
}

// Берёт первые 24 символа из общего буфера для превью результата
string extractSample(const vector<char>& buffer, size_t limit = 24) {
    size_t len = min(buffer.size(), limit);
    return string(buffer.begin(), buffer.begin() + static_cast<ptrdiff_t>(len));
}

// Форматирует дробное число в строку с нужным количеством знаков после точки
string formatDouble(double value, int precision) {
    ostringstream oss;
    oss << fixed << setprecision(precision) << value;
    return oss.str();
}

// Запускает тест несколько раз (runs) и считает статистику: среднее, мин, макс время и разброс
template <typename Func>
BenchmarkResult benchmarkPrimitive(const string& name, Func fn, int numThreads, int iterations, int runs) {
    random_device rd;
    unsigned int seed = rd();

    fn(numThreads, iterations, seed); // Холостой прогрев кэша процессора перед замерами

    vector<double> samples;
    samples.reserve(static_cast<size_t>(runs));

    double totalMs = 0.0;
    double minMs = numeric_limits<double>::max();
    double maxMs = 0.0;
    size_t lastCount = 0;
    string lastSample;

    // Серия боевых прогонов
    for (int r = 0; r < runs; ++r) {
        SingleRunOutput out = fn(numThreads, iterations, seed + static_cast<unsigned int>(r + 1));
        samples.push_back(out.elapsedMs);
        totalMs += out.elapsedMs;
        minMs = min(minMs, out.elapsedMs);
        maxMs = max(maxMs, out.elapsedMs);
        lastCount = out.count;
        lastSample = out.sample;
    }

    // Расчёт среднего времени и стандартного отклонения (стабильности работы)
    double avgMs = totalMs / static_cast<double>(runs);
    double variance = 0.0;
    for (double x : samples) {
        double diff = x - avgMs;
        variance += diff * diff;
    }
    double stdDevMs = (runs > 1) ? sqrt(variance / static_cast<double>(runs - 1)) : 0.0;

    return {name, avgMs, minMs, maxMs, stdDevMs, lastCount, lastSample};
}

} // namespace

// --- 1. Тест со стандартным Mutex ---
SingleRunOutput runWithMutex(int numThreads, int iterations, unsigned int baseSeed) {
    vector<char> sharedBuffer(static_cast<size_t>(numThreads) * static_cast<size_t>(iterations));
    size_t writePos = 0;
    mutex mtx; //МЬЮТЕКС примитив тут
    Latch readyGate(numThreads); // Ждём, пока все потоки создадутся
    Latch startGate(1);          // Стартовый пистолет для одновременного рывка
    vector<thread> threads;
    threads.reserve(static_cast<size_t>(numThreads));
    ThreadJoinGuard guard(threads);

    for (int t = 0; t < numThreads; ++t) {
        threads.emplace_back([&, t]() {
            mt19937 rng(makeThreadSeed(baseSeed, t));
            uniform_int_distribution<int> asciiDist(33, 126); // Печатные символы ASCII
            readyGate.countDown(); // Поток готов
            startGate.wait();      // Ждёт команды «Старт»

            for (int i = 0; i < iterations; ++i) {
                char ch = static_cast<char>(asciiDist(rng));
                lock_guard<mutex> lg(mtx);     // Захват мьютекса
                sharedBuffer[writePos++] = ch; // Безопасная запись в общий массив
            }
        });
    }

    readyGate.wait();      // Ждём готовности всех потоков
    Stopwatch sw;
    sw.start();            // Запускаем секундомер
    startGate.countDown(); // Даём общий старт
    guard.joinAll();       // Ждём финиша всех потоков
    sw.stop();             // Останавливаем секундомер

    return {sw.elapsedMilliseconds(), writePos, extractSample(sharedBuffer)};
}

// --- 2. Тест с POSIX-семафором (на 1 место) ---
SingleRunOutput runWithSemaphore(int numThreads, int iterations, unsigned int baseSeed) {
    vector<char> sharedBuffer(static_cast<size_t>(numThreads) * static_cast<size_t>(iterations));
    size_t writePos = 0;
    PosixSemaphore sem(1); // Двоичный семафор (работает как мьютекс)
    Latch readyGate(numThreads);
    Latch startGate(1);
    vector<thread> threads;
    threads.reserve(static_cast<size_t>(numThreads));
    ThreadJoinGuard guard(threads);

    for (int t = 0; t < numThreads; ++t) {
        threads.emplace_back([&, t]() {
            mt19937 rng(makeThreadSeed(baseSeed, t));
            uniform_int_distribution<int> asciiDist(33, 126);
            readyGate.countDown();
            startGate.wait();

            for (int i = 0; i < iterations; ++i) {
                char ch = static_cast<char>(asciiDist(rng));
                sem.acquire();                 // Занимаем место
                sharedBuffer[writePos++] = ch;
                sem.release();                 // Освобождаем место
            }
        });
    }

    readyGate.wait();
    Stopwatch sw;
    sw.start();
    startGate.countDown();
    guard.joinAll();
    sw.stop();

    return {sw.elapsedMilliseconds(), writePos, extractSample(sharedBuffer)};
}

// --- 3. Тест с многоразовым барьером (синхронизация раундами) ---
SingleRunOutput runWithBarrier(int numThreads, int iterations, unsigned int baseSeed) {
    vector<char> sharedBuffer(static_cast<size_t>(numThreads) * static_cast<size_t>(iterations));
    vector<char> slotChars(static_cast<size_t>(numThreads), ' '); // Личная ячейка для каждого потока
    size_t writePos = 0;

    // Когда все потоки сгенерировали по символу, последний сбрасывает их в общий буфер
    ReusableBarrier syncPoint(numThreads, [&]() {
        for (int i = 0; i < numThreads; ++i) {
            sharedBuffer[writePos++] = slotChars[static_cast<size_t>(i)];
        }
    });

    Latch readyGate(numThreads);
    Latch startGate(1);
    vector<thread> threads;
    threads.reserve(static_cast<size_t>(numThreads));
    ThreadJoinGuard guard(threads);

    for (int t = 0; t < numThreads; ++t) {
        threads.emplace_back([&, t]() {
            mt19937 rng(makeThreadSeed(baseSeed, t));
            uniform_int_distribution<int> asciiDist(33, 126);
            readyGate.countDown();
            startGate.wait();

            for (int i = 0; i < iterations; ++i) {
                slotChars[static_cast<size_t>(t)] = static_cast<char>(asciiDist(rng)); // Пишем в свой слот без блокировок
                syncPoint.arriveAndWait(); // Ждём остальных участников раунда
            }
        });
    }

    readyGate.wait();
    Stopwatch sw;
    sw.start();
    startGate.countDown();
    guard.joinAll();
    sw.stop();

    return {sw.elapsedMilliseconds(), writePos, extractSample(sharedBuffer)};
}

// --- 4. Тест со SpinLock (активное ожидание в цикле) ---
SingleRunOutput runWithSpinLock(int numThreads, int iterations, unsigned int baseSeed) {
    vector<char> sharedBuffer(static_cast<size_t>(numThreads) * static_cast<size_t>(iterations));
    size_t writePos = 0;
    SpinLock spin;
    Latch readyGate(numThreads);
    Latch startGate(1);
    vector<thread> threads;
    threads.reserve(static_cast<size_t>(numThreads));
    ThreadJoinGuard guard(threads);

    for (int t = 0; t < numThreads; ++t) {
        threads.emplace_back([&, t]() {
            mt19937 rng(makeThreadSeed(baseSeed, t));
            uniform_int_distribution<int> asciiDist(33, 126);
            readyGate.countDown();
            startGate.wait();

            for (int i = 0; i < iterations; ++i) {
                char ch = static_cast<char>(asciiDist(rng));
                spin.lock();
                sharedBuffer[writePos++] = ch;
                spin.unlock();
            }
        });
    }

    readyGate.wait();
    Stopwatch sw;
    sw.start();
    startGate.countDown();
    guard.joinAll();
    sw.stop();

    return {sw.elapsedMilliseconds(), writePos, extractSample(sharedBuffer)};
}

// --- 5. Тест со SpinWaitLock (адаптивное ожидание) ---
SingleRunOutput runWithSpinWait(int numThreads, int iterations, unsigned int baseSeed) {
    vector<char> sharedBuffer(static_cast<size_t>(numThreads) * static_cast<size_t>(iterations));
    size_t writePos = 0;
    SpinWaitLock spinWait;
    Latch readyGate(numThreads);
    Latch startGate(1);
    vector<thread> threads;
    threads.reserve(static_cast<size_t>(numThreads));
    ThreadJoinGuard guard(threads);

    for (int t = 0; t < numThreads; ++t) {
        threads.emplace_back([&, t]() {
            mt19937 rng(makeThreadSeed(baseSeed, t));
            uniform_int_distribution<int> asciiDist(33, 126);
            readyGate.countDown();
            startGate.wait();

            for (int i = 0; i < iterations; ++i) {
                char ch = static_cast<char>(asciiDist(rng));
                spinWait.lock();
                sharedBuffer[writePos++] = ch;
                spinWait.unlock();
            }
        });
    }

    readyGate.wait();
    Stopwatch sw;
    sw.start();
    startGate.countDown();
    guard.joinAll();
    sw.stop();

    return {sw.elapsedMilliseconds(), writePos, extractSample(sharedBuffer)};
}

// --- 6. Тест с Monitor (вход/выход по очереди) ---
SingleRunOutput runWithMonitor(int numThreads, int iterations, unsigned int baseSeed) {
    vector<char> sharedBuffer(static_cast<size_t>(numThreads) * static_cast<size_t>(iterations));
    size_t writePos = 0;
    Monitor monitor;
    Latch readyGate(numThreads); // Ждём готовности всех потоков
    Latch startGate(1);          // Общий старт
    vector<thread> threads;
    threads.reserve(static_cast<size_t>(numThreads));
    ThreadJoinGuard guard(threads);

    for (int t = 0; t < numThreads; ++t) {
        threads.emplace_back([&, t]() {
            mt19937 rng(makeThreadSeed(baseSeed, t));
            uniform_int_distribution<int> asciiDist(33, 126);
            readyGate.countDown();
            startGate.wait();

            for (int i = 0; i < iterations; ++i) {
                char ch = static_cast<char>(asciiDist(rng));
                monitor.enter(); // Заходим в критическую секцию (остальные ждут)
                sharedBuffer[writePos++] = ch;
                monitor.exit();  // Выходим и пропускаем следующего
            }
        });
    }

    readyGate.wait();
    Stopwatch sw;
    sw.start();
    startGate.countDown();
    guard.joinAll();
    sw.stop();

    return {sw.elapsedMilliseconds(), writePos, extractSample(sharedBuffer)};
}

// --- Главная функция Задания 1: диалог с пользователем, замеры и вывод таблицы ---
void runTask1() {
    cout << "\n=== Задание 1: Гонка потоков (ASCII) и бенчмарк примитивов (Stopwatch) ===\n";

    int numThreads = 0;
    int iterations = 0;
    int runs = 0;

    // 1. Безопасно запрашиваем параметры теста у пользователя
    if (!readInt("Введите количество потоков (1..32, например 4): ", 1, 32, numThreads)) {
        return;
    }

    // Ограничиваем число итераций, чтобы общий буфер не превысил 2 млн символов
    int maxIterations = min(200000, 2000000 / numThreads);
    string iterPrompt = "Введите число итераций на поток (1.." + to_string(maxIterations) + ", например 10000): ";
    if (!readInt(iterPrompt, 1, maxIterations, iterations)) {
        return;
    }

    if (!readInt("Введите число прогонов для бенчмарка (1..50, например 5): ", 1, 50, runs)) {
        return;
    }

    size_t expectedTotal = static_cast<size_t>(numThreads) * static_cast<size_t>(iterations);
    cout << "\nЗапуск бенчмарка (" << numThreads << " потоков x " << iterations
         << " символов = " << expectedTotal << " записей, прогрев + " << runs << " прогонов)...\n\n";

    // 2. По очереди тестируем все 6 примитивов и собираем результаты
    vector<BenchmarkResult> results;
    results.reserve(6);
    results.push_back(benchmarkPrimitive("Mutex", runWithMutex, numThreads, iterations, runs));
    results.push_back(benchmarkPrimitive("Semaphore", runWithSemaphore, numThreads, iterations, runs));
    results.push_back(benchmarkPrimitive("Barrier", runWithBarrier, numThreads, iterations, runs));
    results.push_back(benchmarkPrimitive("SpinLock", runWithSpinLock, numThreads, iterations, runs));
    results.push_back(benchmarkPrimitive("SpinWait", runWithSpinWait, numThreads, iterations, runs));
    results.push_back(benchmarkPrimitive("Monitor", runWithMonitor, numThreads, iterations, runs));

    // 3. Рисуем шапку таблицы с помощью UTF-8 выравнивания (чтобы кириллица не ломала столбцы)
    cout << padRightUtf8("Примитив", 12)
         << padLeftUtf8("Среднее(мс)", 13)
         << padLeftUtf8("Мин(мс)", 11)
         << padLeftUtf8("Макс(мс)", 11)
         << padLeftUtf8("StdDev", 10)
         << padLeftUtf8("Записей", 11)
         << "  Фрагмент ASCII\n";
    cout << string(96, '-') << "\n";

    bool allConsistent = true;
    const BenchmarkResult* fastest = &results[0];
    const BenchmarkResult* slowest = &results[0];

    // 4. Выводим строки таблицы, параллельно проверяя потери данных и ища лидера/аутсайдера
    for (const auto& r : results) {
        if (r.writtenChars != expectedTotal) {
            allConsistent = false; // Если записалось меньше символов, чем планировалось — была гонка данных
        }
        if (r.avgMs < fastest->avgMs) fastest = &r; // Запоминаем самый быстрый
        if (r.avgMs > slowest->avgMs) slowest = &r; // Запоминаем самый медленный

        cout << padRightUtf8(r.name, 12)
             << padLeftUtf8(formatDouble(r.avgMs, 3), 13)
             << padLeftUtf8(formatDouble(r.minMs, 3), 11)
             << padLeftUtf8(formatDouble(r.maxMs, 3), 11)
             << padLeftUtf8(formatDouble(r.stdDevMs, 3), 10)
             << padLeftUtf8(to_string(r.writtenChars), 11)
             << "  " << r.sample << "\n";
    }

    // 5. Выводим итоговое резюме
    cout << "\n--- Анализ результатов ---\n";
    cout << "Целостность данных: " << (allConsistent ? "OK (все записи сохранены без потерь)" : "ОШИБКА") << "\n";
    cout << "Самый быстрый примитив:   " << fastest->name << " (" << formatDouble(fastest->avgMs, 3) << " мс)\n";
    cout << "Самый медленный примитив: " << slowest->name << " (" << formatDouble(slowest->avgMs, 3) << " мс)\n";
    cout << "\nДля замера через Google Benchmark выполните: make run-bench\n";
}
