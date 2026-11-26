#ifndef TASK3_PHILOSOPHERS_H
#define TASK3_PHILOSOPHERS_H

using namespace std;

enum class PhilosopherStrategy {
    MonitorTanenbaum = 1,
    ResourceHierarchy = 2,
    WaiterSemaphore = 3
};

void runTask3();

#endif
