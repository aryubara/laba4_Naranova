#include "sync_primitives.h"

#include <cerrno>
#include <chrono>
#include <stdexcept>

using namespace std;

//примитив Мьютекс встроен в с++ поэтому тут не реализовывается

//  ThreadJoinGuard (гарантирует join даже при исключениях)


ThreadJoinGuard::ThreadJoinGuard(vector<thread>& t) : threads(t) {}

ThreadJoinGuard::~ThreadJoinGuard() {
    joinAll();
}

void ThreadJoinGuard::joinAll() {
    for (auto& th : threads) {
        if (th.joinable()) {
            th.join();
        }
    }
}

//  Latch 
/*Позволяет одному или нескольким потокам ждать,
 пока другие потоки не выполнят заданное количество операций (initialCount).
  После обнуления счётчика барьер открывается навсегда (повторно использовать нельзя)*/


Latch::Latch(int initialCount) : counter(initialCount) {
    if (initialCount < 0) {
        throw invalid_argument("Начальное значение Latch не может быть отрицательным.");
    }
}

void Latch::countDown() {
    bool shouldNotify = false;
    {
        lock_guard<mutex> lg(mtx);
        if (counter > 0) {
            --counter;
            if (counter == 0) {
                shouldNotify = true;
            }
        }
    }
    if (shouldNotify) {
        cv.notify_all();
    }
}

void Latch::wait() {
    unique_lock<mutex> ul(mtx);
    cv.wait(ul, [this]() { return counter == 0; });
}

// PosixSemaphore 
/*семафор разрешает доступ определенному кол потоков одновременно
остальные ждут пока не освобится место */


PosixSemaphore::PosixSemaphore(unsigned int initialCount) {
    if (sem_init(&sem, 0, initialCount) != 0) {
        throw runtime_error("Не удалось инициализировать POSIX-семафор (sem_init).");
    }
}

PosixSemaphore::~PosixSemaphore() {
    sem_destroy(&sem);
}

void PosixSemaphore::acquire() {
    while (sem_wait(&sem) != 0) {
        if (errno != EINTR) {
            throw runtime_error("Ошибка ожидания POSIX-семафора (sem_wait).");
        }
    }
}

void PosixSemaphore::release() {
    if (sem_post(&sem) != 0) {
        throw runtime_error("Ошибка освобождения POSIX-семафора (sem_post).");
    }
}

// ReusableBarrier
/*потоки выполняют свои задачи с разной скоростью но дойдя
до барьера ждут пока остальные потоки не закончат*/


ReusableBarrier::ReusableBarrier(int numParticipants, function<void()> completionFn)
    : participants(numParticipants), arrived(0), generation(0), onCompletion(move(completionFn)) {
    if (numParticipants < 1) {
        throw invalid_argument("Число участников барьера должно быть >= 1.");
    }
}

void ReusableBarrier::arriveAndWait() {
    unique_lock<mutex> ul(mtx);
    size_t myGen = generation;
    ++arrived;

    if (arrived == participants) {
        if (onCompletion) {
            onCompletion();
        }
        arrived = 0;
        ++generation;
        ul.unlock();
        cv.notify_all();
    } else {
        cv.wait(ul, [this, myGen]() { return generation != myGen; });
    }
}

// SpinLock 
// если ресурс занят поток постоянно проверяет не осводился ли ресурс(бесконечн цикл)


void SpinLock::lock() {
    while (flag.test_and_set(memory_order_acquire)) {
        // активное ожидание
    }
}

void SpinLock::unlock() {
    flag.clear(memory_order_release);
}

// SpinWaitLock
// если ресурс занят поток пару раз проверит а потом ждет пока осводится


void SpinWaitLock::lock() {
    int spinCount = 0;
    while (flag.test_and_set(memory_order_acquire)) {
        if (spinCount < 10) {
            ++spinCount;
        } else if (spinCount < 20) {
            ++spinCount;
            this_thread::yield();
        } else {
            this_thread::sleep_for(chrono::microseconds(1));
        }
    }
}

void SpinWaitLock::unlock() {
    flag.clear(memory_order_release);
}

//  Monitor 
// поток проверяет условие если данных нет то он выключается чтобы не мешать другим потокам


Monitor::Monitor() : locked(false) {}

void Monitor::enter() {
    unique_lock<mutex> ul(mtx);
    cv.wait(ul, [this]() { return !locked; });
    locked = true;
}

void Monitor::exit() {
    {
        lock_guard<mutex> lg(mtx);
        locked = false;
    }
    cv.notify_one();
}
