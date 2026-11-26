package main

import (
	"bufio"
	"fmt"
	"io"
	"math"
	"strconv"
	"strings"
	"unicode/utf8"
)

func parseStrictInt(token string) (int, bool) {
	if token == "" {
		return 0, false
	}
	idx := 0
	if token[0] == '+' || token[0] == '-' {
		idx = 1
	}
	if idx == len(token) {
		return 0, false
	}
	for i := idx; i < len(token); i++ {
		if token[i] < '0' || token[i] > '9' {
			return 0, false
		}
	}
	val, err := strconv.Atoi(token)
	if err != nil {
		return 0, false
	}
	return val, true
}

func parseStrictFloat(rawToken string) (float64, bool) {
	if rawToken == "" {
		return 0, false
	}
	token := rawToken
	commaCount := strings.Count(token, ",")
	dotCount := strings.Count(token, ".")
	if commaCount == 1 && dotCount == 0 {
		token = strings.Replace(token, ",", ".", 1)
	} else if commaCount > 0 {
		return 0, false
	}

	for i := 0; i < len(token); i++ {
		ch := token[i]
		isDigit := ch >= '0' && ch <= '9'
		if !(isDigit || ch == '.' || ch == '+' || ch == '-' || ch == 'e' || ch == 'E') {
			return 0, false
		}
	}

	val, err := strconv.ParseFloat(token, 64)
	if err != nil || math.IsNaN(val) || math.IsInf(val, 0) {
		return 0, false
	}
	return val, true
}

func readInt(reader *bufio.Reader, prompt string, minVal, maxVal int) (int, bool) {
	for {
		fmt.Print(prompt)
		line, err := reader.ReadString('\n')
		if err != nil && err != io.EOF {
			return 0, false
		}
		if err == io.EOF && len(line) == 0 {
			return 0, false
		}

		trimmed := strings.TrimSpace(line)
		val, ok := parseStrictInt(trimmed)
		if !ok {
			fmt.Printf("Ошибка ввода: введите целое число от %d до %d.\n", minVal, maxVal)
			if err == io.EOF {
				return 0, false
			}
			continue
		}
		if val < minVal || val > maxVal {
			fmt.Printf("Ошибка диапазона: допустимы значения от %d до %d.\n", minVal, maxVal)
			if err == io.EOF {
				return 0, false
			}
			continue
		}
		return val, true
	}
}

func readFloat(reader *bufio.Reader, prompt string, minVal, maxVal float64) (float64, bool) {
	for {
		fmt.Print(prompt)
		line, err := reader.ReadString('\n')
		if err != nil && err != io.EOF {
			return 0, false
		}
		if err == io.EOF && len(line) == 0 {
			return 0, false
		}

		trimmed := strings.TrimSpace(line)
		val, ok := parseStrictFloat(trimmed)
		if !ok {
			fmt.Printf("Ошибка ввода: введите вещественное число от %g до %g.\n", minVal, maxVal)
			if err == io.EOF {
				return 0, false
			}
			continue
		}
		if val < minVal || val > maxVal {
			fmt.Printf("Ошибка диапазона: допустимы значения от %g до %g.\n", minVal, maxVal)
			if err == io.EOF {
				return 0, false
			}
			continue
		}
		return val, true
	}
}

func readGeoPointPair(reader *bufio.Reader, prompt string) (float64, float64, bool) {
	for {
		fmt.Print(prompt)
		line, err := reader.ReadString('\n')
		if err != nil && err != io.EOF {
			return 0, 0, false
		}
		if err == io.EOF && len(line) == 0 {
			return 0, 0, false
		}

		fields := strings.Fields(line)
		if len(fields) != 2 {
			fmt.Println("Ошибка ввода: введите ровно два числа через пробел (долгота широта).")
			if err == io.EOF {
				return 0, 0, false
			}
			continue
		}

		lon, ok1 := parseStrictFloat(fields[0])
		lat, ok2 := parseStrictFloat(fields[1])
		if !ok1 || !ok2 {
			fmt.Println("Ошибка ввода: координаты должны быть конечными числами.")
			if err == io.EOF {
				return 0, 0, false
			}
			continue
		}
		if lon < -180.0 || lon > 180.0 || lat < -90.0 || lat > 90.0 {
			fmt.Println("Ошибка диапазона: долгота должна быть в [-180; 180], широта в [-90; 90].")
			if err == io.EOF {
				return 0, 0, false
			}
			continue
		}
		return lon, lat, true
	}
}

func padRightUTF8(str string, width int) string {
	length := utf8.RuneCountInString(str)
	if length >= width {
		return str
	}
	return str + strings.Repeat(" ", width-length)
}

func padLeftUTF8(str string, width int) string {
	length := utf8.RuneCountInString(str)
	if length >= width {
		return str
	}
	return strings.Repeat(" ", width-length) + str
}
