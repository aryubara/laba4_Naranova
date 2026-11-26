#include "stopwatch.h"

using namespace std;

Stopwatch::Stopwatch() : running(false), hasStarted(false) {} //выкл

void Stopwatch::start() {
    hasStarted = true;
    running = true;
    startTime = chrono::steady_clock::now(); //текущ время
}
//останавл 
void Stopwatch::stop() {
    if (running) {
        endTime = chrono::steady_clock::now();//текущ время
        running = false; 
    }
}

double Stopwatch::elapsedMicroseconds() const { //если таймер не запуск 0
    if (!hasStarted) {
        return 0.0;
    }
    auto finish = running ? chrono::steady_clock::now() : endTime; //если тикает то текущ и конечн
    return chrono::duration<double, micro>(finish - startTime).count(); //перевод в дробн микросекунды
}

double Stopwatch::elapsedMilliseconds() const {
    return elapsedMicroseconds() / 1000.0;
}
