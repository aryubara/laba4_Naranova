#ifndef STOPWATCH_H
#define STOPWATCH_H

#include <chrono>

using namespace std;

class Stopwatch {
private:
    chrono::steady_clock::time_point startTime; //момент старта
    chrono::steady_clock::time_point endTime;//момент стопа
    bool running; //работает ли таймер 
    bool hasStarted; //запускался ли он вообще 

public:
    Stopwatch();
    void start();
    void stop();
    double elapsedMicroseconds() const;
    double elapsedMilliseconds() const;
};

#endif
