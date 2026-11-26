#include "task2_geo.h"
#include "input_utils.h"
#include "stopwatch.h"
#include "sync_primitives.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <random>
#include <stdexcept>
#include <thread>

using namespace std;
// Вычисляет расстояние в километрах между двумя точками на Земле 
double calcGeoDistanceKm(const GeoPoint& a, const GeoPoint& b) {
    constexpr double EARTH_RADIUS_KM = 6371.0;
    constexpr double DEG_TO_RAD = 3.14159265358979323846 / 180.0;
// Переводим градусы в радианы
    double lat1 = a.latitude * DEG_TO_RAD;
    double lat2 = b.latitude * DEG_TO_RAD;
    double dLat = (b.latitude - a.latitude) * DEG_TO_RAD;
    double dLon = (b.longitude - a.longitude) * DEG_TO_RAD;
// Формула гаверсинуса для сферы
    double sinDLat = sin(dLat / 2.0);
    double sinDLon = sin(dLon / 2.0);

    double h = sinDLat * sinDLat + cos(lat1) * cos(lat2) * sinDLon * sinDLon;
    h = clamp(h, 0.0, 1.0);// Защита от погрешностей округления

    return EARTH_RADIUS_KM * 2.0 * atan2(sqrt(h), sqrt(1.0 - h));
}
// Поиск ближайшей точки обычным перебором в 1 потоке
NearestResult findNearestSingleThread(const vector<GeoPoint>& points, const GeoPoint& target) {
    if (points.empty()) {
        throw invalid_argument("Массив географических точек не может быть пустым.");
    }

    NearestResult best{0, points[0], calcGeoDistanceKm(points[0], target)};// Берём первую точку за эталон
// Проверяем все остальные точки по очереди
    for (size_t i = 1; i < points.size(); ++i) {
        double d = calcGeoDistanceKm(points[i], target);
        if (d < best.distKm) {
            best = {i, points[i], d};
        }
    }
    return best;
}
// Многопоточный поиск: делим массив на куски, каждый поток ищет минимум в своём куске
NearestResult findNearestMultiThread(const vector<GeoPoint>& points, const GeoPoint& target, int numThreads) {
    if (points.empty()) {
        throw invalid_argument("Массив географических точек не может быть пустым.");
    }
    if (numThreads < 1) {
        throw invalid_argument("Количество потоков должно быть >= 1.");
    }
 // Потоков не может быть больше, чем самих точек
    size_t actualThreads = min(static_cast<size_t>(numThreads), points.size());
    vector<NearestResult> localResults(actualThreads);// Сюда каждый поток запишет свой лучший результат
    vector<thread> threads;
    threads.reserve(actualThreads);
    ThreadJoinGuard guard(threads);
// Делим массив поровну между потоками (остаток раскидываем по +1 элементу первым потокам)
    size_t baseChunk = points.size() / actualThreads;
    size_t remainder = points.size() % actualThreads;
    size_t startIdx = 0;

    for (size_t t = 0; t < actualThreads; ++t) {
        size_t chunkLen = baseChunk + (t < remainder ? 1 : 0);
        size_t endIdx = startIdx + chunkLen;
// Запускаем поток на свой диапазон [startIdx, endIdx)
        threads.emplace_back([&, t, startIdx, endIdx]() {
            NearestResult localBest{startIdx, points[startIdx], calcGeoDistanceKm(points[startIdx], target)};
            for (size_t i = startIdx + 1; i < endIdx; ++i) {
                double d = calcGeoDistanceKm(points[i], target);
                if (d < localBest.distKm) {
                    localBest = {i, points[i], d}; // Сохраняем локальный рекорд без мьютексов (у каждого своя ячейка)

                }
            }
            localResults[t] = localBest;
        });

        startIdx = endIdx;
    }

    guard.joinAll();// Ждём, пока все потоки закончат поиск

    // Выбираем лучшую точку среди победителей каждого потока
    NearestResult globalBest = localResults[0];
    for (size_t t = 1; t < actualThreads; ++t) {
        if (localResults[t].distKm < globalBest.distKm ||
            (localResults[t].distKm == globalBest.distKm && localResults[t].index < globalBest.index)) {
            globalBest = localResults[t];
        }
    }

    return globalBest;
}

void runTask2() {
    cout << "\n=== Задание 2 (Вариант 12): Поиск ближайшей географической точки ===\n";

    int arraySizeInput = 0;
    int numThreads = 0;
    int fillMode = 1;
    GeoPoint target{};

    if (!readInt("Введите размер массива точек (1..20000000, например 2000000): ", 1, 20000000, arraySizeInput)) {
        return;
    }
    if (!readInt("Введите количество параллельных потоков (1..64, например 4): ", 1, 64, numThreads)) {
        return;
    }

    cout << "Введите координаты целевой точки T:\n";
    if (!readDouble("  Долгота (от -180 до 180): ", -180.0, 180.0, target.longitude)) {
        return;
    }
    if (!readDouble("  Широта  (от -90 до 90):   ", -90.0, 90.0, target.latitude)) {
        return;
    }

    if (arraySizeInput <= 100) {
        if (!readInt("Способ заполнения массива (1 - случайная генерация, 2 - ввод вручную): ", 1, 2, fillMode)) {
            return;
        }
    } else {
        cout << "Размер массива > 100: используется автоматическая генерация координат.\n";
        fillMode = 1;
    }

    size_t arraySize = static_cast<size_t>(arraySizeInput);

    vector<GeoPoint> points;
    try {
        points.resize(arraySize);
    } catch (const bad_alloc&) {
        cout << "Ошибка: недостаточно оперативной памяти для выделения " << arraySize << " точек.\n";
        return;
    }

    if (fillMode == 2) {
        for (size_t i = 0; i < arraySize; ++i) {
            string pPrompt = "Точка [" + to_string(i) + "] (долгота широта): ";
            if (!readGeoPointPair(pPrompt, points[i].longitude, points[i].latitude)) {
                return;
            }
        }
    } else {
        mt19937_64 rng(42);
        uniform_real_distribution<double> lonDist(-180.0, 180.0);
        uniform_real_distribution<double> latDist(-90.0, 90.0);
        for (size_t i = 0; i < arraySize; ++i) {
            points[i] = {lonDist(rng), latDist(rng)};
        }
    }

    int effectiveThreads = static_cast<int>(min(static_cast<size_t>(numThreads), arraySize));
    if (effectiveThreads < numThreads) {
        cout << "Примечание: элементов меньше, чем потоков — фактически задействовано потоков: "
             << effectiveThreads << ".\n";
    }

    Stopwatch swSingle;
    swSingle.start();
    NearestResult singleRes = findNearestSingleThread(points, target);
    swSingle.stop();

    Stopwatch swMulti;
    swMulti.start();
    NearestResult multiRes = findNearestMultiThread(points, target, numThreads);
    swMulti.stop();

    double singleMs = swSingle.elapsedMilliseconds();
    double multiMs = swMulti.elapsedMilliseconds();
    double speedup = (multiMs > 1e-9) ? (singleMs / multiMs) : 0.0;

    ios::fmtflags savedFlags = cout.flags();
    streamsize savedPrecision = cout.precision();

    cout << fixed;
    cout << "\n--- Результаты обработки ---\n";
    cout << "Целевая точка T: (долгота = " << setprecision(6) << target.longitude
         << ", широта = " << target.latitude << ")\n\n";

    cout << "[Без многопоточности]\n";
    cout << "  Время обработки: " << setprecision(3) << singleMs << " мс\n";
    cout << "  Индекс точки:    " << singleRes.index << "\n";
    cout << "  Координаты:      (" << setprecision(6) << singleRes.point.longitude
         << ", " << singleRes.point.latitude << ")\n";
    cout << "  Расстояние:      " << setprecision(4) << singleRes.distKm << " км\n\n";

    cout << "[С многопоточностью (" << effectiveThreads << " потоков)]\n";
    cout << "  Время обработки: " << setprecision(3) << multiMs << " мс\n";
    cout << "  Индекс точки:    " << multiRes.index << "\n";
    cout << "  Координаты:      (" << setprecision(6) << multiRes.point.longitude
         << ", " << multiRes.point.latitude << ")\n";
    cout << "  Расстояние:      " << setprecision(4) << multiRes.distKm << " км\n\n";

    bool matched = (singleRes.index == multiRes.index) && (fabs(singleRes.distKm - multiRes.distKm) < 1e-9);
    cout << "Проверка совпадения: " << (matched ? "OK (результаты идентичны)" : "РАСХОЖДЕНИЕ") << "\n";
    cout << "Ускорение:           " << setprecision(2) << speedup << "x\n";

    cout.flags(savedFlags);
    cout.precision(savedPrecision);
}
