package main

import (
	"runtime"
	"sync"
	"sync/atomic"
	"time"
)

// Latch — одноразовый стартовый барьер
type Latch struct {
	mu      sync.Mutex
	cond    *sync.Cond
	counter int
}

func NewLatch(initialCount int) *Latch {
	l := &Latch{counter: initialCount}
	l.cond = sync.NewCond(&l.mu)
	return l
}

func (l *Latch) CountDown() {
	l.mu.Lock()
	shouldNotify := false
	if l.counter > 0 {
		l.counter--
		if l.counter == 0 {
			shouldNotify = true
		}
	}
	l.mu.Unlock()
	if shouldNotify {
		l.cond.Broadcast()
	}
}

func (l *Latch) Wait() {
	l.mu.Lock()
	for l.counter > 0 {
		l.cond.Wait()
	}
	l.mu.Unlock()
}

// CountingSemaphore — счётный семафор
type CountingSemaphore struct {
	mu    sync.Mutex
	cond  *sync.Cond
	count int
}

func NewCountingSemaphore(initialCount int) *CountingSemaphore {
	s := &CountingSemaphore{count: initialCount}
	s.cond = sync.NewCond(&s.mu)
	return s
}

func (s *CountingSemaphore) Acquire() {
	s.mu.Lock()
	for s.count == 0 {
		s.cond.Wait()
	}
	s.count--
	s.mu.Unlock()
}

func (s *CountingSemaphore) Release() {
	s.mu.Lock()
	s.count++
	s.mu.Unlock()
	s.cond.Signal()
}

// ReusableBarrier — многоразовый барьер с функцией завершения фазы
type ReusableBarrier struct {
	mu           sync.Mutex
	cond         *sync.Cond
	participants int
	arrived      int
	generation   uint64
	onCompletion func()
}

func NewReusableBarrier(numParticipants int, completionFn func()) *ReusableBarrier {
	b := &ReusableBarrier{
		participants: numParticipants,
		onCompletion: completionFn,
	}
	b.cond = sync.NewCond(&b.mu)
	return b
}

func (b *ReusableBarrier) ArriveAndWait() {
	b.mu.Lock()
	myGen := b.generation
	b.arrived++

	if b.arrived == b.participants {
		if b.onCompletion != nil {
			b.onCompletion()
		}
		b.arrived = 0
		b.generation++
		b.mu.Unlock()
		b.cond.Broadcast()
	} else {
		for b.generation == myGen {
			b.cond.Wait()
		}
		b.mu.Unlock()
	}
}

// SpinLock — активное ожидание на атомарном флаге.
type SpinLock struct {
	flag atomic.Bool
}

func (s *SpinLock) Lock() {
	for !s.flag.CompareAndSwap(false, true) {
		// активное ожидание
	}
}

func (s *SpinLock) Unlock() {
	s.flag.Store(false)
}

// SpinWaitLock — адаптивное ожидание (активные циклы -> runtime.Gosched() -> короткий Sleep).
type SpinWaitLock struct {
	flag atomic.Bool
}

func (s *SpinWaitLock) Lock() {
	spinCount := 0
	for !s.flag.CompareAndSwap(false, true) {
		if spinCount < 10 {
			spinCount++
		} else if spinCount < 20 {
			spinCount++
			runtime.Gosched()
		} else {
			time.Sleep(time.Microsecond)
		}
	}
}

func (s *SpinWaitLock) Unlock() {
	s.flag.Store(false)
}

// Monitor — классический монитор (Mutex + Cond + флаг состояния).
type Monitor struct {
	mu     sync.Mutex
	cond   *sync.Cond
	locked bool
}

func NewMonitor() *Monitor {
	m := &Monitor{}
	m.cond = sync.NewCond(&m.mu)
	return m
}

func (m *Monitor) Enter() {
	m.mu.Lock()
	for m.locked {
		m.cond.Wait()
	}
	m.locked = true
	m.mu.Unlock()
}

func (m *Monitor) Exit() {
	m.mu.Lock()
	m.locked = false
	m.mu.Unlock()
	m.cond.Signal()
}
