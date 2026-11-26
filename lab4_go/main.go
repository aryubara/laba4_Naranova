package main

import (
	"bufio"
	"fmt"
	"os"
)

func main() {
	reader := bufio.NewReader(os.Stdin)

	for {
		fmt.Println("\n=============================================")
		fmt.Println(" Лабораторная работа №4 (Вариант 12, Go)")
		fmt.Println("=============================================")
		fmt.Println("1. Задание 1: Гонка потоков (ASCII) и бенчмарк примитивов")
		fmt.Println("2. Задание 2: Ближайшая географическая точка (1 vs N потоков)")
		fmt.Println("3. Задание 3: Задача «Обедающие философы» (вариант 2)")
		fmt.Println("0. Выход")

		choice, ok := readInt(reader, "Выберите пункт (0..3): ", 0, 3)
		if !ok {
			fmt.Println("\nКонец входного потока (EOF). Завершение программы.")
			return
		}

		switch choice {
		case 1:
			runTask1(reader)
		case 2:
			runTask2(reader)
		case 3:
			runTask3(reader)
		case 0:
			fmt.Println("Завершение программы.")
			return
		default:
			fmt.Println("Пункт не найден.")
		}
	}
}
