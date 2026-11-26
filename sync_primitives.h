#ifndef SYNC_PRIMITIVES_H
#define SYNC_PRIMITIVES_H

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <functional>
#include <mutex>
#include <semaphore.h>
#include <thread>
#include <vector>

using namespace std;

// (гарантирует join даже при исключениях)
class ThreadJoinGuard {
private:
    vector<thread>& threads;

public:
    explicit ThreadJoinGuard(vector<thread>& t);
    ~ThreadJoinGuard();
    ThreadJoinGuard(const ThreadJoinGuard&) = delete;
    ThreadJoinGuard& operator=(const ThreadJoinGuard&) = delete;
    void joinAll();
};

/*Позволяет одному или нескольким потокам ждать,
 пока другие потоки не выполнят заданное количество операций (initialCount).
  После обнуления счётчика барьер открывается навсегда (повторно использовать нельзя)*/
class Latch {
private:
    mutex mtx;
    condition_variable cv;
    int counter;

public:
    explicit Latch(int initialCount);
    Latch(const Latch&) = delete;
    Latch& operator=(const Latch&) = delete;
    void countDown();
    void wait();
};

/*семафор разрешает доступ определенному кол потоков одновременно
остальные ждут пока не освобится место */
class PosixSemaphore {
private:
    sem_t sem;

public:
    explicit PosixSemaphore(unsigned int initialCount);
    ~PosixSemaphore();
    PosixSemaphore(const PosixSemaphore&) = delete;
    PosixSemaphore& operator=(const PosixSemaphore&) = delete;
    void acquire();
    void release();
};

/*потоки выполняют свои задачи с разной скоростью но дойдя
до барьера ждут пока остальные потоки не закончат*/
class ReusableBarrier {
private:
    mutex mtx;
    condition_variable cv;
    int participants;
    int arrived;
    size_t generation;
    function<void()> onCompletion;

public:
    explicit ReusableBarrier(int numParticipants, function<void()> completionFn = nullptr);
    ReusableBarrier(const ReusableBarrier&) = delete;
    ReusableBarrier& operator=(const ReusableBarrier&) = delete;
    void arriveAndWait();
};

// если ресурс занят поток постоянно проверяет не осводился ли ресурс(бесконечн цикл)
class SpinLock {
private:
    atomic_flag flag = ATOMIC_FLAG_INIT;

public:
    SpinLock() = default;
    SpinLock(const SpinLock&) = delete;
    SpinLock& operator=(const SpinLock&) = delete;
    void lock();
    void unlock();
};

// если ресурс занят поток пару раз проверит а потом ждет пока осводится
class SpinWaitLock {
private:
    atomic_flag flag = ATOMIC_FLAG_INIT;

public:
    SpinWaitLock() = default;
    SpinWaitLock(const SpinWaitLock&) = delete;
    SpinWaitLock& operator=(const SpinWaitLock&) = delete;
    void lock();
    void unlock();
};

// поток проверяет условие если данных нет то он выключается чтобы не мешать другим потокам
class Monitor {
private:
    mutex mtx;
    condition_variable cv;
    bool locked;

public:
    Monitor();
    Monitor(const Monitor&) = delete;
    Monitor& operator=(const Monitor&) = delete;
    void enter();
    void exit();
};

#endif
