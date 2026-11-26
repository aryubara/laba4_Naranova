package main

import (
	"bufio"
	"errors"
	"fmt"
	"math"
	"math/rand"
	"sync"
)

type GeoPoint struct {
	Longitude float64 // долгота [-180; 180]
	Latitude  float64 // широта  [-90; 90]
}

type NearestResult struct {
	Index  int
	Point  GeoPoint
	DistKm float64
}

func calcGeoDistanceKm(a, b GeoPoint) float64 {
	const earthRadiusKm = 6371.0
	const degToRad = math.Pi / 180.0

	lat1 := a.Latitude * degToRad
	lat2 := b.Latitude * degToRad
	dLat := (b.Latitude - a.Latitude) * degToRad
	dLon := (b.Longitude - a.Longitude) * degToRad

	sinDLat := math.Sin(dLat / 2.0)
	sinDLon := math.Sin(dLon / 2.0)

	h := sinDLat*sinDLat + math.Cos(lat1)*math.Cos(lat2)*sinDLon*sinDLon
	if h < 0.0 {
		h = 0.0
	} else if h > 1.0 {
		h = 1.0
	}

	return earthRadiusKm * 2.0 * math.Atan2(math.Sqrt(h), math.Sqrt(1.0-h))
}

func findNearestSingleThread(points []GeoPoint, target GeoPoint) (NearestResult, error) {
	if len(points) == 0 {
		return NearestResult{}, errors.New("массив географических точек не может быть пустым")
	}

	best := NearestResult{
		Index:  0,
		Point:  points[0],
		DistKm: calcGeoDistanceKm(points[0], target),
	}

	for i := 1; i < len(points); i++ {
		d := calcGeoDistanceKm(points[i], target)
		if d < best.DistKm {
			best = NearestResult{
				Index:  i,
				Point:  points[i],
				DistKm: d,
			}
		}
	}
	return best, nil
}

func findNearestMultiThread(points []GeoPoint, target GeoPoint, numWorkers int) (NearestResult, error) {
	if len(points) == 0 {
		return NearestResult{}, errors.New("массив географических точек не может быть пустым")
	}
	if numWorkers < 1 {
		return NearestResult{}, errors.New("количество потоков должно быть >= 1")
	}

	actualWorkers := numWorkers
	if actualWorkers > len(points) {
		actualWorkers = len(points)
	}

	localResults := make([]NearestResult, actualWorkers)
	var wg sync.WaitGroup
	wg.Add(actualWorkers)

	baseChunk := len(points) / actualWorkers
	remainder := len(points) % actualWorkers
	startIdx := 0

	for t := 0; t < actualWorkers; t++ {
		chunkLen := baseChunk
		if t < remainder {
			chunkLen++
		}
		endIdx := startIdx + chunkLen

		go func(workerIdx, sIdx, eIdx int) {
			defer wg.Done()
			localBest := NearestResult{
				Index:  sIdx,
				Point:  points[sIdx],
				DistKm: calcGeoDistanceKm(points[sIdx], target),
			}
			for i := sIdx + 1; i < eIdx; i++ {
				d := calcGeoDistanceKm(points[i], target)
				if d < localBest.DistKm {
					localBest = NearestResult{
						Index:  i,
						Point:  points[i],
						DistKm: d,
					}
				}
			}
			localResults[workerIdx] = localBest
		}(t, startIdx, endIdx)

		startIdx = endIdx
	}

	wg.Wait()

	globalBest := localResults[0]
	for t := 1; t < actualWorkers; t++ {
		if localResults[t].DistKm < globalBest.DistKm ||
			(localResults[t].DistKm == globalBest.DistKm && localResults[t].Index < globalBest.Index) {
			globalBest = localResults[t]
		}
	}

	return globalBest, nil
}

func runTask2(reader *bufio.Reader) {
	fmt.Println("\n=== Задание 2 (Вариант 12): Поиск ближайшей географической точки ===")

	arraySize, ok := readInt(reader, "Введите размер массива точек (1..20000000, например 2000000): ", 1, 20000000)
	if !ok {
		return
	}
	numWorkers, ok := readInt(reader, "Введите количество параллельных потоков (1..64, например 4): ", 1, 64)
	if !ok {
		return
	}

	fmt.Println("Введите координаты целевой точки T:")
	targetLon, ok := readFloat(reader, "  Долгота (от -180 до 180): ", -180.0, 180.0)
	if !ok {
		return
	}
	targetLat, ok := readFloat(reader, "  Широта  (от -90 до 90):   ", -90.0, 90.0)
	if !ok {
		return
	}
	target := GeoPoint{Longitude: targetLon, Latitude: targetLat}

	fillMode := 1
	if arraySize <= 100 {
		fillMode, ok = readInt(reader, "Способ заполнения массива (1 - случайная генерация, 2 - ввод вручную): ", 1, 2)
		if !ok {
			return
		}
	} else {
		fmt.Println("Размер массива > 100: используется автоматическая генерация координат.")
	}

	points := make([]GeoPoint, arraySize)
	if fillMode == 2 {
		for i := 0; i < arraySize; i++ {
			prompt := fmt.Sprintf("Точка [%d] (долгота широта): ", i)
			lon, lat, ok := readGeoPointPair(reader, prompt)
			if !ok {
				return
			}
			points[i] = GeoPoint{Longitude: lon, Latitude: lat}
		}
	} else {
		rng := rand.New(rand.NewSource(42))
		for i := 0; i < arraySize; i++ {
			lon := -180.0 + rng.Float64()*360.0
			lat := -90.0 + rng.Float64()*180.0
			points[i] = GeoPoint{Longitude: lon, Latitude: lat}
		}
	}

	effectiveWorkers := numWorkers
	if effectiveWorkers > arraySize {
		effectiveWorkers = arraySize
		fmt.Printf("Примечание: элементов меньше, чем потоков — фактически задействовано потоков: %d.\n", effectiveWorkers)
	}

	swSingle := NewStopwatch()
	swSingle.Start()
	singleRes, err := findNearestSingleThread(points, target)
	swSingle.Stop()
	if err != nil {
		fmt.Println("Ошибка:", err)
		return
	}

	swMulti := NewStopwatch()
	swMulti.Start()
	multiRes, err := findNearestMultiThread(points, target, numWorkers)
	swMulti.Stop()
	if err != nil {
		fmt.Println("Ошибка:", err)
		return
	}

	singleMs := swSingle.ElapsedMilliseconds()
	multiMs := swMulti.ElapsedMilliseconds()
	speedup := 0.0
	if multiMs > 1e-9 {
		speedup = singleMs / multiMs
	}

	fmt.Println("\n--- Результаты обработки ---")
	fmt.Printf("Целевая точка T: (долгота = %.6f, широта = %.6f)\n\n", target.Longitude, target.Latitude)

	fmt.Println("[Без многопоточности]")
	fmt.Printf("  Время обработки: %.3f мс\n", singleMs)
	fmt.Printf("  Индекс точки:    %d\n", singleRes.Index)
	fmt.Printf("  Координаты:      (%.6f, %.6f)\n", singleRes.Point.Longitude, singleRes.Point.Latitude)
	fmt.Printf("  Расстояние:      %.4f км\n\n", singleRes.DistKm)

	fmt.Printf("[С многопоточностью (%d потоков)]\n", effectiveWorkers)
	fmt.Printf("  Время обработки: %.3f мс\n", multiMs)
	fmt.Printf("  Индекс точки:    %d\n", multiRes.Index)
	fmt.Printf("  Координаты:      (%.6f, %.6f)\n", multiRes.Point.Longitude, multiRes.Point.Latitude)
	fmt.Printf("  Расстояние:      %.4f км\n\n", multiRes.DistKm)

	matched := (singleRes.Index == multiRes.Index) && (math.Abs(singleRes.DistKm-multiRes.DistKm) < 1e-9)
	if matched {
		fmt.Println("Проверка совпадения: OK (результаты идентичны)")
	} else {
		fmt.Println("Проверка совпадения: РАСХОЖДЕНИЕ")
	}
	fmt.Printf("Ускорение:           %.2fx\n", speedup)
}
