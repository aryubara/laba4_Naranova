#include "input_utils.h"
#include "task1_sync.h"
#include "task2_geo.h"
#include "task3_philosophers.h"

#include <exception>
#include <iostream>

using namespace std;

int main() {
    while (true) {
        cout << "\n=============================================\n";
        cout << " Лабораторная работа №4 (Вариант 12, C++17)\n";
        cout << "=============================================\n";
        cout << "1. Задание 1: Гонка потоков (ASCII) и бенчмарк примитивов\n";
        cout << "2. Задание 2: Ближайшая географическая точка (1 vs N потоков)\n";
        cout << "3. Задание 3: Задача «Обедающие философы» (вариант 2)\n";
        cout << "0. Выход\n";

        int choice = 0;
        if (!readInt("Выберите пункт (0..3): ", 0, 3, choice)) {
            cout << "\nКонец входного потока (EOF). Завершение программы.\n";
            return 0;
        }

        try {
            switch (choice) {
                case 1:
                    runTask1();
                    break;
                case 2:
                    runTask2();
                    break;
                case 3:
                    runTask3();
                    break;
                case 0:
                    cout << "Завершение программы.\n";
                    return 0;
                default:
                    cout << "Пункт не найден.\n";
                    break;
            }
        } catch (const exception& ex) {
            cout << "\nПроизошла ошибка выполнения: " << ex.what() << "\n";
        }
    }
}
