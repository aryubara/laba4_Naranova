package main

import (
	"bufio"
	"fmt"
	"math/rand"
	"sync"
	"sync/atomic"
	"time"
)

const maxPhilosophers = 20

type PhilosopherStrategy int

const (
	StrategyMonitorTanenbaum  PhilosopherStrategy = 1
	StrategyResourceHierarchy PhilosopherStrategy = 2
	StrategyWaiterSemaphore   PhilosopherStrategy = 3
)

type DiningTable interface {
	PickUpForks(i int)
	PutDownForks(i int)
}

type PhilState int

const (
	StateThinking PhilState = iota
	StateHungry
	StateEating
)

// Стратегия 1: Монитор состояний (классический алгоритм Таненбаума)
type TanenbaumTable struct {
	count  int
	mu     sync.Mutex
	states []PhilState
	selfCv []*sync.Cond
}

func NewTanenbaumTable(n int) *TanenbaumTable {
	t := &TanenbaumTable{
		count:  n,
		states: make([]PhilState, n),
		selfCv: make([]*sync.Cond, n),
	}
	for i := 0; i < n; i++ {
		t.states[i] = StateThinking
		t.selfCv[i] = sync.NewCond(&t.mu)
	}
	return t
}

func (t *TanenbaumTable) leftNeighbor(i int) int  { return (i + t.count - 1) % t.count }
func (t *TanenbaumTable) rightNeighbor(i int) int { return (i + 1) % t.count }

func (t *TanenbaumTable) testAndWake(i int) {
	if t.states[i] == StateHungry &&
		t.states[t.leftNeighbor(i)] != StateEating &&
		t.states[t.rightNeighbor(i)] != StateEating {
		t.states[i] = StateEating
		t.selfCv[i].Signal()
	}
}

func (t *TanenbaumTable) PickUpForks(i int) {
	t.mu.Lock()
	t.states[i] = StateHungry
	t.testAndWake(i)
	for t.states[i] != StateEating {
		t.selfCv[i].Wait()
	}
	t.mu.Unlock()
}

func (t *TanenbaumTable) PutDownForks(i int) {
	t.mu.Lock()
	t.states[i] = StateThinking
	t.testAndWake(t.leftNeighbor(i))
	t.testAndWake(t.rightNeighbor(i))
	t.mu.Unlock()
}

// Стратегия 2: Иерархия ресурсов (упорядоченный захват вилок)
type HierarchyTable struct {
	count int
	forks []sync.Mutex
}

func NewHierarchyTable(n int) *HierarchyTable {
	return &HierarchyTable{
		count: n,
		forks: make([]sync.Mutex, n),
	}
}

func (t *HierarchyTable) PickUpForks(i int) {
	leftFork := i
	rightFork := (i + 1) % t.count
	firstFork := leftFork
	secondFork := rightFork
	if rightFork < leftFork {
		firstFork = rightFork
		secondFork = leftFork
	}
	t.forks[firstFork].Lock()
	t.forks[secondFork].Lock()
}

func (t *HierarchyTable) PutDownForks(i int) {
	leftFork := i
	rightFork := (i + 1) % t.count
	firstFork := leftFork
	secondFork := rightFork
	if rightFork < leftFork {
		firstFork = rightFork
		secondFork = leftFork
	}
	t.forks[secondFork].Unlock()
	t.forks[firstFork].Unlock()
}

// Стратегия 3: Арбитр / Официант (семафор допускает за стол не более N - 1 философов)
type WaiterTable struct {
	count  int
	forks  []sync.Mutex
	waiter *CountingSemaphore
}

func NewWaiterTable(n int) *WaiterTable {
	return &WaiterTable{
		count:  n,
		forks:  make([]sync.Mutex, n),
		waiter: NewCountingSemaphore(n - 1),
	}
}

func (t *WaiterTable) PickUpForks(i int) {
	leftFork := i
	rightFork := (i + 1) % t.count
	t.waiter.Acquire()
	t.forks[leftFork].Lock()
	t.forks[rightFork].Lock()
}

func (t *WaiterTable) PutDownForks(i int) {
	leftFork := i
	rightFork := (i + 1) % t.count
	t.forks[rightFork].Unlock()
	t.forks[leftFork].Unlock()
	t.waiter.Release()
}

type PhilosopherStats struct {
	MealsCompleted int
	TotalWaitMs    float64
	MaxWaitMs      float64
}

func runDiningSimulation(table DiningTable, numPhilosophers, mealsPerPhilosopher, maxDelayMs int, strategyName string) {
	fmt.Printf("\nСтратегия: %s\n", strategyName)
	fmt.Printf("Философов: %d, приёмов пищи на каждого: %d, макс. задержка: %d мс\n\n",
		numPhilosophers, mealsPerPhilosopher, maxDelayMs)

	var logMu sync.Mutex
	var invariantMu sync.Mutex
	currentlyEating := make([]bool, numPhilosophers)
	var neighborConflicts atomic.Int32
	stats := make([]PhilosopherStats, numPhilosophers)

	readyGate := NewLatch(numPhilosophers)
	startGate := NewLatch(1)
	var wg sync.WaitGroup
	wg.Add(numPhilosophers)

	baseSeed := time.Now().UnixNano()

	for id := 0; id < numPhilosophers; id++ {
		go func(philID int) {
			defer wg.Done()
			rng := rand.New(rand.NewSource(baseSeed ^ (int64(philID+1) * 2654435761)))
			minDelay := maxDelayMs / 3
			if minDelay < 1 {
				minDelay = 1
			}
			span := maxDelayMs - minDelay + 1

			leftFork := philID + 1
			rightFork := ((philID + 1) % numPhilosophers) + 1

			readyGate.CountDown()
			startGate.Wait()

			for meal := 1; meal <= mealsPerPhilosopher; meal++ {
				logMu.Lock()
				fmt.Printf("[Философ %d] размышляет (цикл %d/%d)\n", philID+1, meal, mealsPerPhilosopher)
				logMu.Unlock()

				time.Sleep(time.Duration(minDelay+rng.Intn(span)) * time.Millisecond)

				logMu.Lock()
				fmt.Printf("[Философ %d] проголодался, пытается взять вилки #%d и #%d\n",
					philID+1, leftFork, rightFork)
				logMu.Unlock()

				waitSw := NewStopwatch()
				waitSw.Start()
				table.PickUpForks(philID)
				waitSw.Stop()

				waitMs := waitSw.ElapsedMilliseconds()
				stats[philID].TotalWaitMs += waitMs
				if waitMs > stats[philID].MaxWaitMs {
					stats[philID].MaxWaitMs = waitMs
				}

				// Проверка инварианта: соседи не должны есть одновременно
				invariantMu.Lock()
				leftIdx := (philID + numPhilosophers - 1) % numPhilosophers
				rightIdx := (philID + 1) % numPhilosophers
				if currentlyEating[leftIdx] || currentlyEating[rightIdx] {
					neighborConflicts.Add(1)
				}
				currentlyEating[philID] = true
				invariantMu.Unlock()

				logMu.Lock()
				fmt.Printf(">>> [Философ %d] ЕСТ (приём %d/%d, ожидание %.2f мс)\n",
					philID+1, meal, mealsPerPhilosopher, waitMs)
				logMu.Unlock()

				time.Sleep(time.Duration(minDelay+rng.Intn(span)) * time.Millisecond)

				invariantMu.Lock()
				currentlyEating[philID] = false
				invariantMu.Unlock()

				table.PutDownForks(philID)
				stats[philID].MealsCompleted++

				logMu.Lock()
				fmt.Printf("[Философ %d] положил вилки #%d и #%d\n", philID+1, leftFork, rightFork)
				logMu.Unlock()
			}
		}(id)
	}

	readyGate.Wait()
	totalSw := NewStopwatch()
	totalSw.Start()
	startGate.CountDown()

	wg.Wait()
	totalSw.Stop()

	fmt.Println("\n--- Итоги симуляции («Обедающие философы») ---")
	fmt.Println(
		padRightUTF8("Философ", 12) +
			padLeftUTF8("Поел раз", 10) +
			padLeftUTF8("Ср.ожид(мс)", 14) +
			padLeftUTF8("Макс.ожид(мс)", 16),
	)
	fmt.Println("----------------------------------------------------")

	totalMeals := 0
	for id := 0; id < numPhilosophers; id++ {
		st := stats[id]
		totalMeals += st.MealsCompleted
		avgWait := 0.0
		if st.MealsCompleted > 0 {
			avgWait = st.TotalWaitMs / float64(st.MealsCompleted)
		}

		fmt.Printf("%s%s%s%s\n",
			padRightUTF8(fmt.Sprintf("Философ %d", id+1), 12),
			padLeftUTF8(fmt.Sprintf("%d", st.MealsCompleted), 10),
			padLeftUTF8(formatFloat(avgWait, 2), 14),
			padLeftUTF8(formatFloat(st.MaxWaitMs, 2), 16),
		)
	}

	expectedMeals := numPhilosophers * mealsPerPhilosopher
	deadlockStatus := "(ОШИБКА)"
	if totalMeals == expectedMeals {
		deadlockStatus = "(Deadlock: НЕТ)"
	}
	conflictStatus := "(ОШИБКА)"
	if neighborConflicts.Load() == 0 {
		conflictStatus = "(OK)"
	}

	fmt.Printf("\nОбщее время симуляции:     %.2f мс\n", totalSw.ElapsedMilliseconds())
	fmt.Printf("Выполнено приёмов пищи:    %d из %d %s\n", totalMeals, expectedMeals, deadlockStatus)
	fmt.Printf("Конфликты соседних вилок:  %d %s\n", neighborConflicts.Load(), conflictStatus)
}

func runTask3(reader *bufio.Reader) {
	fmt.Println("\n=== Задание 3 (Вариант 2): Задача «Обедающие философы» ===")
	fmt.Println("Выберите стратегию предотвращения deadlock:")
	fmt.Println("  1. Монитор состояний (алгоритм Таненбаума: THINKING/HUNGRY/EATING)")
	fmt.Println("  2. Иерархия ресурсов (упорядоченный захват вилок)")
	fmt.Println("  3. Официант / Арбитр (семафор на N - 1 мест)")

	strategy, ok := readInt(reader, "Стратегия (1..3): ", 1, 3)
	if !ok {
		return
	}
	n, ok := readInt(reader, "Количество философов (2..20, классически 5): ", 2, maxPhilosophers)
	if !ok {
		return
	}
	meals, ok := readInt(reader, "Количество приёмов пищи на философа (1..50, например 3): ", 1, 50)
	if !ok {
		return
	}
	maxDelay, ok := readInt(reader, "Макс. длительность действия в мс (1..500, например 80): ", 1, 500)
	if !ok {
		return
	}

	switch PhilosopherStrategy(strategy) {
	case StrategyMonitorTanenbaum:
		runDiningSimulation(NewTanenbaumTable(n), n, meals, maxDelay, "Монитор состояний (Таненбаум)")
	case StrategyResourceHierarchy:
		runDiningSimulation(NewHierarchyTable(n), n, meals, maxDelay, "Иерархия ресурсов (упорядочивание вилок)")
	case StrategyWaiterSemaphore:
		runDiningSimulation(NewWaiterTable(n), n, meals, maxDelay, "Официант / Арбитр (семафор N - 1)")
	}
}
