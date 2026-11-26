#ifndef TASK1_SYNC_H // Защита от повторного подключения файла
#define TASK1_SYNC_H

#include <cstddef>
#include <string>

using namespace std;

// Результат одного одиночного прогона
struct SingleRunOutput {
    double elapsedMs; // Затраченное время в миллисекундах
    size_t count;     // Сколько всего символов записали потоки
    string sample;    // Первые 24 символа результата (для примера)
};

// Итоговая статистика по серии прогонов для одного примитива
struct BenchmarkResult {
    string name;         // Название примитива
    double avgMs;        // Среднее время выполнения (
    double minMs;        // Минимальное (лучшее) время 
    double maxMs;        // Максимальное (худшее) время 
    double stdDevMs;     // Стандартное отклонение
    size_t writtenChars; // Сколько символов записалось в последнем прогоне
    string sample;       // Пример сгенерированной строки
};

// Объявления функций одиночных тестов для каждого способа синхронизации
SingleRunOutput runWithMutex(int numThreads, int iterations, unsigned int baseSeed);
SingleRunOutput runWithSemaphore(int numThreads, int iterations, unsigned int baseSeed);
SingleRunOutput runWithBarrier(int numThreads, int iterations, unsigned int baseSeed);
SingleRunOutput runWithSpinLock(int numThreads, int iterations, unsigned int baseSeed);
SingleRunOutput runWithSpinWait(int numThreads, int iterations, unsigned int baseSeed);
SingleRunOutput runWithMonitor(int numThreads, int iterations, unsigned int baseSeed);


void runTask1();

#endif
