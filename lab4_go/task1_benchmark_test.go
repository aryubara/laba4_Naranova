package main

import (
	"fmt"
	"testing"
)

func runGoBenchmark(
	b *testing.B,
	fn func(numWorkers, iterations int, baseSeed int64) SingleRunOutput,
	numWorkers, iterations int,
	seedOffset int64,
) {
	seed := seedOffset
	b.ResetTimer()
	for i := 0; i < b.N; i++ {
		seed++
		out := fn(numWorkers, iterations, seed)
		if out.Count != numWorkers*iterations {
			b.Fatalf("ожидалось %d записей, получено %d", numWorkers*iterations, out.Count)
		}
	}
}

func BenchmarkPrimitives(b *testing.B) {
	benchmarks := []struct {
		name string
		fn   func(int, int, int64) SingleRunOutput
		seed int64
	}{
		{"Mutex", runWithMutex, 1000},
		{"Semaphore", runWithSemaphore, 2000},
		{"Barrier", runWithBarrier, 3000},
		{"SpinLock", runWithSpinLock, 4000},
		{"SpinWait", runWithSpinWait, 5000},
		{"Monitor", runWithMonitor, 6000},
	}

	workerCounts := []int{2, 4, 8}
	const iterations = 2000

	for _, bm := range benchmarks {
		for _, workers := range workerCounts {
			subName := fmt.Sprintf("%s/Workers_%d/Iters_%d", bm.name, workers, iterations)
			b.Run(subName, func(b *testing.B) {
				runGoBenchmark(b, bm.fn, workers, iterations, bm.seed)
			})
		}
	}
}
