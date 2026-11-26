package main

import (
	"bufio"
	"fmt"
	"math"
	"math/rand"
	"sync"
	"time"
)

type SingleRunOutput struct {
	ElapsedMs float64
	Count     int
	Sample    string
}

type BenchmarkResult struct {
	Name         string
	AvgMs        float64
	MinMs        float64
	MaxMs        float64
	StdDevMs     float64
	WrittenChars int
	Sample       string
}

func makeGoroutineSeed(baseSeed int64, workerIdx int) int64 {
	nowTicks := time.Now().UnixNano()
	return baseSeed ^ (int64(workerIdx+1) * 2654435761) ^ nowTicks
}

func extractSample(buffer []byte, limit int) string {
	if len(buffer) < limit {
		limit = len(buffer)
	}
	return string(buffer[:limit])
}

func formatFloat(value float64, precision int) string {
	return fmt.Sprintf("%.*f", precision, value)
}

func benchmarkPrimitive(
	name string,
	fn func(numWorkers, iterations int, baseSeed int64) SingleRunOutput,
	numWorkers, iterations, runs int,
) BenchmarkResult {
	seed := time.Now().UnixNano()

	// Прогревочный прогон
	fn(numWorkers, iterations, seed)

	samples := make([]float64, 0, runs)
	totalMs := 0.0
	minMs := math.MaxFloat64
	maxMs := 0.0
	lastCount := 0
	lastSample := ""

	for r := 0; r < runs; r++ {
		out := fn(numWorkers, iterations, seed+int64(r+1))
		samples = append(samples, out.ElapsedMs)
		totalMs += out.ElapsedMs
		if out.ElapsedMs < minMs {
			minMs = out.ElapsedMs
		}
		if out.ElapsedMs > maxMs {
			maxMs = out.ElapsedMs
		}
		lastCount = out.Count
		lastSample = out.Sample
	}

	avgMs := totalMs / float64(runs)
	variance := 0.0
	for _, x := range samples {
		diff := x - avgMs
		variance += diff * diff
	}
	stdDevMs := 0.0
	if runs > 1 {
		stdDevMs = math.Sqrt(variance / float64(runs-1))
	}

	return BenchmarkResult{
		Name:         name,
		AvgMs:        avgMs,
		MinMs:        minMs,
		MaxMs:        maxMs,
		StdDevMs:     stdDevMs,
		WrittenChars: lastCount,
		Sample:       lastSample,
	}
}

func runWithMutex(numWorkers, iterations int, baseSeed int64) SingleRunOutput {
	sharedBuffer := make([]byte, numWorkers*iterations)
	writePos := 0
	var mtx sync.Mutex

	readyGate := NewLatch(numWorkers)
	startGate := NewLatch(1)
	var wg sync.WaitGroup
	wg.Add(numWorkers)

	for t := 0; t < numWorkers; t++ {
		go func(workerID int) {
			defer wg.Done()
			rng := rand.New(rand.NewSource(makeGoroutineSeed(baseSeed, workerID)))
			readyGate.CountDown()
			startGate.Wait()

			for i := 0; i < iterations; i++ {
				ch := byte(33 + rng.Intn(94)) // печатные ASCII 33..126
				mtx.Lock()
				sharedBuffer[writePos] = ch
				writePos++
				mtx.Unlock()
			}
		}(t)
	}

	readyGate.Wait()
	sw := NewStopwatch()
	sw.Start()
	startGate.CountDown()

	wg.Wait()
	sw.Stop()

	return SingleRunOutput{
		ElapsedMs: sw.ElapsedMilliseconds(),
		Count:     writePos,
		Sample:    extractSample(sharedBuffer, 24),
	}
}

func runWithSemaphore(numWorkers, iterations int, baseSeed int64) SingleRunOutput {
	sharedBuffer := make([]byte, numWorkers*iterations)
	writePos := 0
	sem := NewCountingSemaphore(1)

	readyGate := NewLatch(numWorkers)
	startGate := NewLatch(1)
	var wg sync.WaitGroup
	wg.Add(numWorkers)

	for t := 0; t < numWorkers; t++ {
		go func(workerID int) {
			defer wg.Done()
			rng := rand.New(rand.NewSource(makeGoroutineSeed(baseSeed, workerID)))
			readyGate.CountDown()
			startGate.Wait()

			for i := 0; i < iterations; i++ {
				ch := byte(33 + rng.Intn(94))
				sem.Acquire()
				sharedBuffer[writePos] = ch
				writePos++
				sem.Release()
			}
		}(t)
	}

	readyGate.Wait()
	sw := NewStopwatch()
	sw.Start()
	startGate.CountDown()

	wg.Wait()
	sw.Stop()

	return SingleRunOutput{
		ElapsedMs: sw.ElapsedMilliseconds(),
		Count:     writePos,
		Sample:    extractSample(sharedBuffer, 24),
	}
}

func runWithBarrier(numWorkers, iterations int, baseSeed int64) SingleRunOutput {
	sharedBuffer := make([]byte, numWorkers*iterations)
	slotChars := make([]byte, numWorkers)
	writePos := 0

	syncPoint := NewReusableBarrier(numWorkers, func() {
		for i := 0; i < numWorkers; i++ {
			sharedBuffer[writePos] = slotChars[i]
			writePos++
		}
	})

	readyGate := NewLatch(numWorkers)
	startGate := NewLatch(1)
	var wg sync.WaitGroup
	wg.Add(numWorkers)

	for t := 0; t < numWorkers; t++ {
		go func(workerID int) {
			defer wg.Done()
			rng := rand.New(rand.NewSource(makeGoroutineSeed(baseSeed, workerID)))
			readyGate.CountDown()
			startGate.Wait()

			for i := 0; i < iterations; i++ {
				slotChars[workerID] = byte(33 + rng.Intn(94))
				syncPoint.ArriveAndWait()
			}
		}(t)
	}

	readyGate.Wait()
	sw := NewStopwatch()
	sw.Start()
	startGate.CountDown()

	wg.Wait()
	sw.Stop()

	return SingleRunOutput{
		ElapsedMs: sw.ElapsedMilliseconds(),
		Count:     writePos,
		Sample:    extractSample(sharedBuffer, 24),
	}
}

func runWithSpinLock(numWorkers, iterations int, baseSeed int64) SingleRunOutput {
	sharedBuffer := make([]byte, numWorkers*iterations)
	writePos := 0
	var spin SpinLock

	readyGate := NewLatch(numWorkers)
	startGate := NewLatch(1)
	var wg sync.WaitGroup
	wg.Add(numWorkers)

	for t := 0; t < numWorkers; t++ {
		go func(workerID int) {
			defer wg.Done()
			rng := rand.New(rand.NewSource(makeGoroutineSeed(baseSeed, workerID)))
			readyGate.CountDown()
			startGate.Wait()

			for i := 0; i < iterations; i++ {
				ch := byte(33 + rng.Intn(94))
				spin.Lock()
				sharedBuffer[writePos] = ch
				writePos++
				spin.Unlock()
			}
		}(t)
	}

	readyGate.Wait()
	sw := NewStopwatch()
	sw.Start()
	startGate.CountDown()

	wg.Wait()
	sw.Stop()

	return SingleRunOutput{
		ElapsedMs: sw.ElapsedMilliseconds(),
		Count:     writePos,
		Sample:    extractSample(sharedBuffer, 24),
	}
}

func runWithSpinWait(numWorkers, iterations int, baseSeed int64) SingleRunOutput {
	sharedBuffer := make([]byte, numWorkers*iterations)
	writePos := 0
	var spinWait SpinWaitLock

	readyGate := NewLatch(numWorkers)
	startGate := NewLatch(1)
	var wg sync.WaitGroup
	wg.Add(numWorkers)

	for t := 0; t < numWorkers; t++ {
		go func(workerID int) {
			defer wg.Done()
			rng := rand.New(rand.NewSource(makeGoroutineSeed(baseSeed, workerID)))
			readyGate.CountDown()
			startGate.Wait()

			for i := 0; i < iterations; i++ {
				ch := byte(33 + rng.Intn(94))
				spinWait.Lock()
				sharedBuffer[writePos] = ch
				writePos++
				spinWait.Unlock()
			}
		}(t)
	}

	readyGate.Wait()
	sw := NewStopwatch()
	sw.Start()
	startGate.CountDown()

	wg.Wait()
	sw.Stop()

	return SingleRunOutput{
		ElapsedMs: sw.ElapsedMilliseconds(),
		Count:     writePos,
		Sample:    extractSample(sharedBuffer, 24),
	}
}

func runWithMonitor(numWorkers, iterations int, baseSeed int64) SingleRunOutput {
	sharedBuffer := make([]byte, numWorkers*iterations)
	writePos := 0
	monitor := NewMonitor()

	readyGate := NewLatch(numWorkers)
	startGate := NewLatch(1)
	var wg sync.WaitGroup
	wg.Add(numWorkers)

	for t := 0; t < numWorkers; t++ {
		go func(workerID int) {
			defer wg.Done()
			rng := rand.New(rand.NewSource(makeGoroutineSeed(baseSeed, workerID)))
			readyGate.CountDown()
			startGate.Wait()

			for i := 0; i < iterations; i++ {
				ch := byte(33 + rng.Intn(94))
				monitor.Enter()
				sharedBuffer[writePos] = ch
				writePos++
				monitor.Exit()
			}
		}(t)
	}

	readyGate.Wait()
	sw := NewStopwatch()
	sw.Start()
	startGate.CountDown()

	wg.Wait()
	sw.Stop()

	return SingleRunOutput{
		ElapsedMs: sw.ElapsedMilliseconds(),
		Count:     writePos,
		Sample:    extractSample(sharedBuffer, 24),
	}
}

func runTask1(reader *bufio.Reader) {
	fmt.Println("\n=== Задание 1: Гонка потоков (ASCII) и бенчмарк примитивов (Stopwatch) ===")

	numWorkers, ok := readInt(reader, "Введите количество потоков (1..32, например 4): ", 1, 32)
	if !ok {
		return
	}

	maxIterations := 2000000 / numWorkers
	if maxIterations > 200000 {
		maxIterations = 200000
	}
	iterPrompt := fmt.Sprintf("Введите число итераций на поток (1..%d, например 10000): ", maxIterations)
	iterations, ok := readInt(reader, iterPrompt, 1, maxIterations)
	if !ok {
		return
	}

	runs, ok := readInt(reader, "Введите число прогонов для бенчмарка (1..50, например 5): ", 1, 50)
	if !ok {
		return
	}

	expectedTotal := numWorkers * iterations
	fmt.Printf("\nЗапуск бенчмарка (%d потоков x %d символов = %d записей, прогрев + %d прогонов)...\n\n",
		numWorkers, iterations, expectedTotal, runs)

	results := []BenchmarkResult{
		benchmarkPrimitive("Mutex", runWithMutex, numWorkers, iterations, runs),
		benchmarkPrimitive("Semaphore", runWithSemaphore, numWorkers, iterations, runs),
		benchmarkPrimitive("Barrier", runWithBarrier, numWorkers, iterations, runs),
		benchmarkPrimitive("SpinLock", runWithSpinLock, numWorkers, iterations, runs),
		benchmarkPrimitive("SpinWait", runWithSpinWait, numWorkers, iterations, runs),
		benchmarkPrimitive("Monitor", runWithMonitor, numWorkers, iterations, runs),
	}

	fmt.Println(
		padRightUTF8("Примитив", 12) +
			padLeftUTF8("Среднее(мс)", 13) +
			padLeftUTF8("Мин(мс)", 11) +
			padLeftUTF8("Макс(мс)", 11) +
			padLeftUTF8("StdDev", 10) +
			padLeftUTF8("Записей", 11) +
			"  Фрагмент ASCII",
	)
	fmt.Println("------------------------------------------------------------------------------------------------")

	allConsistent := true
	fastest := results[0]
	slowest := results[0]

	for _, r := range results {
		if r.WrittenChars != expectedTotal {
			allConsistent = false
		}
		if r.AvgMs < fastest.AvgMs {
			fastest = r
		}
		if r.AvgMs > slowest.AvgMs {
			slowest = r
		}

		fmt.Printf("%s%s%s%s%s%s  %s\n",
			padRightUTF8(r.Name, 12),
			padLeftUTF8(formatFloat(r.AvgMs, 3), 13),
			padLeftUTF8(formatFloat(r.MinMs, 3), 11),
			padLeftUTF8(formatFloat(r.MaxMs, 3), 11),
			padLeftUTF8(formatFloat(r.StdDevMs, 3), 10),
			padLeftUTF8(fmt.Sprintf("%d", r.WrittenChars), 11),
			r.Sample,
		)
	}

	fmt.Println("\n--- Анализ результатов ---")
	if allConsistent {
		fmt.Println("Целостность данных: OK (все записи сохранены без потерь)")
	} else {
		fmt.Println("Целостность данных: ОШИБКА")
	}
	fmt.Printf("Самый быстрый примитив:   %s (%s мс)\n", fastest.Name, formatFloat(fastest.AvgMs, 3))
	fmt.Printf("Самый медленный примитив: %s (%s мс)\n", slowest.Name, formatFloat(slowest.AvgMs, 3))
	fmt.Println("\nДля замера через встроенный Go Benchmark выполните: make bench")
}
