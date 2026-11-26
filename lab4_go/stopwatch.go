package main

import "time"

type Stopwatch struct {
	startTime  time.Time
	endTime    time.Time
	running    bool
	hasStarted bool
}

func NewStopwatch() *Stopwatch {
	return &Stopwatch{}
}

func (s *Stopwatch) Start() {
	s.hasStarted = true
	s.running = true
	s.startTime = time.Now()
}

func (s *Stopwatch) Stop() {
	if s.running {
		s.endTime = time.Now()
		s.running = false
	}
}

func (s *Stopwatch) ElapsedMicroseconds() float64 {
	if !s.hasStarted {
		return 0.0
	}
	finish := s.endTime
	if s.running {
		finish = time.Now()
	}
	return float64(finish.Sub(s.startTime).Nanoseconds()) / 1000.0
}

func (s *Stopwatch) ElapsedMilliseconds() float64 {
	return s.ElapsedMicroseconds() / 1000.0
}
