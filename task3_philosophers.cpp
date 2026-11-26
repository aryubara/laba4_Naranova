#include "task3_philosophers.h"
#include "input_utils.h"
#include "stopwatch.h"
#include "sync_primitives.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <random>
#include <sstream>
#include <thread>
#include <vector>

using namespace std;

namespace {

constexpr int MAX_PHILOSOPHERS = 20;

// Возможные состояния философа
enum class PhilState {
    Thinking, // Думает
    Hungry,   // Проголодался и ждёт вилки
    Eating    // Ест
};

// Стратегия 1: Монитор состояний (классический алгоритм Таненбаума)
class TanenbaumTable {
private:
    int count;
    mutex mtx;
    vector<PhilState> states;          // Состояния всех философов за столом
    vector<condition_variable> selfCv; // Персональный «будильник» для каждого философа

    int leftNeighbor(int i) const { return (i + count - 1) % count; }
    int rightNeighbor(int i) const { return (i + 1) % count; }

    // Если философ i голоден, а оба его соседа не едят — разрешаем ему есть и будим
    void testAndWake(int i) {
        if (states[static_cast<size_t>(i)] == PhilState::Hungry &&
            states[static_cast<size_t>(leftNeighbor(i))] != PhilState::Eating &&
            states[static_cast<size_t>(rightNeighbor(i))] != PhilState::Eating) {
            states[static_cast<size_t>(i)] = PhilState::Eating;
            selfCv[static_cast<size_t>(i)].notify_one();
        }
    }

public:
    explicit TanenbaumTable(int n)
        : count(n), states(static_cast<size_t>(n), PhilState::Thinking), selfCv(static_cast<size_t>(n)) {}

    // Взять обе вилки сразу (или уснуть, пока соседи не освободят их)
    void pickUpForks(int i) {
        unique_lock<mutex> ul(mtx);
        states[static_cast<size_t>(i)] = PhilState::Hungry;
        testAndWake(i);
        selfCv[static_cast<size_t>(i)].wait(ul, [this, i]() {
            return states[static_cast<size_t>(i)] == PhilState::Eating;
        });
    }

    // Положить вилки и разбудить голодных соседей, если им теперь хватает вилок
    void putDownForks(int i) {
        unique_lock<mutex> ul(mtx);
        states[static_cast<size_t>(i)] = PhilState::Thinking;
        testAndWake(leftNeighbor(i));
        testAndWake(rightNeighbor(i));
    }
};

// Стратегия 2: Иерархия ресурсов (упорядоченный захват вилок)
class HierarchyTable {
private:
    int count;
    vector<mutex> forks; // Каждая вилка — отдельный мьютекс

public:
    explicit HierarchyTable(int n) : count(n), forks(static_cast<size_t>(n)) {}

    // Всегда берём сначала вилку с меньшим номером, потом с большим (это исключает deadlock)
    void pickUpForks(int i) {
        int leftFork = i;
        int rightFork = (i + 1) % count;
        int firstFork = min(leftFork, rightFork);
        int secondFork = max(leftFork, rightFork);

        forks[static_cast<size_t>(firstFork)].lock();
        forks[static_cast<size_t>(secondFork)].lock();
    }

    // Освобождаем вилки в обратном порядке
    void putDownForks(int i) {
        int leftFork = i;
        int rightFork = (i + 1) % count;
        int firstFork = min(leftFork, rightFork);
        int secondFork = max(leftFork, rightFork);

        forks[static_cast<size_t>(secondFork)].unlock();
        forks[static_cast<size_t>(firstFork)].unlock();
    }
};

// Стратегия 3: Арбитр / Официант (POSIX-семафор допускает за стол не более N - 1 философов)
class WaiterTable {
private:
    int count;
    vector<mutex> forks;
    PosixSemaphore waiter; // Официант следит, чтобы за столом сидело максимум N-1 человек

public:
    explicit WaiterTable(int n)
        : count(n), forks(static_cast<size_t>(n)), waiter(static_cast<unsigned int>(n - 1)) {}

    void pickUpForks(int i) {
        int leftFork = i;
        int rightFork = (i + 1) % count;
        waiter.acquire(); // Просим разрешения сесть за стол
        forks[static_cast<size_t>(leftFork)].lock();
        forks[static_cast<size_t>(rightFork)].lock();
    }

    void putDownForks(int i) {
        int leftFork = i;
        int rightFork = (i + 1) % count;
        forks[static_cast<size_t>(rightFork)].unlock();
        forks[static_cast<size_t>(leftFork)].unlock();
        waiter.release(); // Встаём из-за стола, освобождая место
    }
};

// Статистика работы одного философа
struct PhilosopherStats {
    int mealsCompleted = 0;   // Сколько раз поел
    double totalWaitMs = 0.0; // Общее время ожидания вилок (мс)
    double maxWaitMs = 0.0;   // Максимальное ожидание за один подход (мс)
};

// Форматирование дробного числа в строку с нужной точностью
string formatDouble(double value, int precision) {
    ostringstream oss;
    oss << fixed << setprecision(precision) << value;
    return oss.str();
}

// Универсальный движок симуляции для любой из трёх стратегий
template <typename TableType>
void runDiningSimulation(int numPhilosophers, int mealsPerPhilosopher, int maxDelayMs, const string& strategyName) {
    cout << "\nСтратегия: " << strategyName << "\n";
    cout << "Философов: " << numPhilosophers
         << ", приёмов пищи на каждого: " << mealsPerPhilosopher
         << ", макс. задержка: " << maxDelayMs << " мс\n\n";

    TableType table(numPhilosophers);
    mutex logMtx;       // Мьютекс для красивого вывода в консоль (чтобы строки не перемешивались)
    mutex invariantMtx; // Мьютекс для проверки отсутствия конфликтов соседей
    vector<bool> currentlyEating(static_cast<size_t>(numPhilosophers), false);
    atomic<int> neighborConflicts{0}; // Счётчик ошибок (если двое соседей ели одновременно)
    vector<PhilosopherStats> stats(static_cast<size_t>(numPhilosophers));

    Latch readyGate(numPhilosophers); // Барьер готовности всех потоков
    Latch startGate(1);               // Стартовый выстрел для одновременного начала
    vector<thread> threads;
    threads.reserve(static_cast<size_t>(numPhilosophers));
    ThreadJoinGuard guard(threads);

    random_device rd;
    unsigned int baseSeed = rd();

    for (int id = 0; id < numPhilosophers; ++id) {
        threads.emplace_back([&, id]() {
            mt19937 rng(baseSeed ^ (static_cast<unsigned int>(id + 1) * 2654435761u));
            int minDelay = max(1, maxDelayMs / 3);
            uniform_int_distribution<int> delayDist(minDelay, maxDelayMs);

            int leftFork = id + 1;
            int rightFork = ((id + 1) % numPhilosophers) + 1;

            readyGate.countDown(); // Сообщаем о готовности
            startGate.wait();      // Ждём общего старта

            for (int meal = 1; meal <= mealsPerPhilosopher; ++meal) {
                // 1. Фаза размышлений
                {
                    lock_guard<mutex> lg(logMtx);
                    cout << "[Философ " << (id + 1) << "] размышляет (цикл " << meal << "/" << mealsPerPhilosopher << ")\n";
                }
                this_thread::sleep_for(chrono::milliseconds(delayDist(rng)));

                // 2. Попытка взять вилки и замер времени ожидания
                {
                    lock_guard<mutex> lg(logMtx);
                    cout << "[Философ " << (id + 1) << "] проголодался, пытается взять вилки #"
                         << leftFork << " и #" << rightFork << "\n";
                }

                Stopwatch waitSw;
                waitSw.start();
                table.pickUpForks(id);
                waitSw.stop();

                double waitMs = waitSw.elapsedMilliseconds();
                stats[static_cast<size_t>(id)].totalWaitMs += waitMs;
                stats[static_cast<size_t>(id)].maxWaitMs = max(stats[static_cast<size_t>(id)].maxWaitMs, waitMs);

                // 3. Проверка корректности: левый и правый соседи сейчас не должны есть
                {
                    lock_guard<mutex> lg(invariantMtx);
                    int leftIdx = (id + numPhilosophers - 1) % numPhilosophers;
                    int rightIdx = (id + 1) % numPhilosophers;
                    if (currentlyEating[static_cast<size_t>(leftIdx)] ||
                        currentlyEating[static_cast<size_t>(rightIdx)]) {
                        ++neighborConflicts;
                    }
                    currentlyEating[static_cast<size_t>(id)] = true;
                }

                // 4. Фаза приёма пищи
                {
                    lock_guard<mutex> lg(logMtx);
                    cout << ">>> [Философ " << (id + 1) << "] ЕСТ (приём " << meal << "/" << mealsPerPhilosopher
                         << ", ожидание " << formatDouble(waitMs, 2) << " мс)\n";
                }
                this_thread::sleep_for(chrono::milliseconds(delayDist(rng)));

                // 5. Завершение трапезы и возврат вилок на стол
                {
                    lock_guard<mutex> lg(invariantMtx);
                    currentlyEating[static_cast<size_t>(id)] = false;
                }

                table.putDownForks(id);
                ++stats[static_cast<size_t>(id)].mealsCompleted;

                {
                    lock_guard<mutex> lg(logMtx);
                    cout << "[Философ " << (id + 1) << "] положил вилки #"
                         << leftFork << " и #" << rightFork << "\n";
                }
            }
        });
    }

    readyGate.wait();      // Ждём создания всех потоков
    Stopwatch totalSw;
    totalSw.start();       // Засекаем общее время симуляции
    startGate.countDown(); // Запускаем всех одновременно

    guard.joinAll();       // Ждём завершения всех потоков
    totalSw.stop();

        
    cout << "\n--- Итоги симуляции («Обедающие философы») ---\n";
    cout << padRightUtf8("Философ", 12)
         << padLeftUtf8("Поел раз", 10)
         << padLeftUtf8("Ср.ожид(мс)", 14)
         << padLeftUtf8("Макс.ожид(мс)", 16) << "\n";
    cout << string(52, '-') << "\n";

    int totalMeals = 0;
    // Вывод строк статистики по каждому философу
    for (int id = 0; id < numPhilosophers; ++id) {
        const auto& st = stats[static_cast<size_t>(id)];
        totalMeals += st.mealsCompleted;
        double avgWait = (st.mealsCompleted > 0) ? (st.totalWaitMs / st.mealsCompleted) : 0.0;

        cout << padRightUtf8("Философ " + to_string(id + 1), 12)
             << padLeftUtf8(to_string(st.mealsCompleted), 10)
             << padLeftUtf8(formatDouble(avgWait, 2), 14)
             << padLeftUtf8(formatDouble(st.maxWaitMs, 2), 16) << "\n";
    }

    // Финальная проверка корректности работы симуляции
    int expectedMeals = numPhilosophers * mealsPerPhilosopher;
    cout << "\nОбщее время симуляции:     " << formatDouble(totalSw.elapsedMilliseconds(), 2) << " мс\n";
    cout << "Выполнено приёмов пищи:    " << totalMeals << " из " << expectedMeals
         << (totalMeals == expectedMeals ? " (Deadlock: НЕТ)" : " (ОШИБКА)") << "\n"; // Все ли успели поесть
    cout << "Конфликты соседних вилок:  " << neighborConflicts.load()
         << (neighborConflicts.load() == 0 ? " (OK)" : " (ОШИБКА)") << "\n"; // Не ели ли соседи одновременно
}

} // namespace

// --- Главная функция Задания 3: меню выбора стратегии и ввод параметров ---
void runTask3() {
    cout << "\n=== Задание 3 (Вариант 2): Задача «Обедающие философы» ===\n";
    cout << "Выберите стратегию предотвращения deadlock:\n";
    cout << "  1. Монитор состояний (алгоритм Таненбаума: THINKING/HUNGRY/EATING)\n";
    cout << "  2. Иерархия ресурсов (упорядоченный захват вилок)\n";
    cout << "  3. Официант / Арбитр (POSIX-семафор на N - 1 мест)\n";

    int strategy = 1;
    int n = 5;
    int meals = 3;
    int maxDelay = 80;

    // Безопасный ввод параметров от пользователя
    if (!readInt("Стратегия (1..3): ", 1, 3, strategy)) return;
    if (!readInt("Количество философов (2..20, классически 5): ", 2, MAX_PHILOSOPHERS, n)) return;
    if (!readInt("Количество приёмов пищи на философа (1..50, например 3): ", 1, 50, meals)) return;
    if (!readInt("Макс. длительность действия в мс (1..500, например 80): ", 1, 500, maxDelay)) return;

    // Запуск симуляции с выбранным классом стола (стратегией)
    switch (static_cast<PhilosopherStrategy>(strategy)) {
        case PhilosopherStrategy::MonitorTanenbaum:
            runDiningSimulation<TanenbaumTable>(n, meals, maxDelay, "Монитор состояний (Таненбаум)");
            break;
        case PhilosopherStrategy::ResourceHierarchy:
            runDiningSimulation<HierarchyTable>(n, meals, maxDelay, "Иерархия ресурсов (упорядочивание вилок)");
            break;
        case PhilosopherStrategy::WaiterSemaphore:
            runDiningSimulation<WaiterTable>(n, meals, maxDelay, "Официант / Арбитр (POSIX-семафор N - 1)");
            break;
    }
}
