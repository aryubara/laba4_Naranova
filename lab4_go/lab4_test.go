package main

import (
	"math"
	"strings"
	"testing"
)

func TestInputValidators(t *testing.T) {
	validInts := []struct {
		in   string
		want int
	}{
		{"0", 0},
		{"42", 42},
		{"-15", -15},
		{"+7", 7},
	}
	for _, tc := range validInts {
		got, ok := parseStrictInt(tc.in)
		if !ok || got != tc.want {
			t.Fatalf("parseStrictInt(%q) = (%d, %v), want (%d, true)", tc.in, got, ok, tc.want)
		}
	}

	invalidInts := []string{"", "+", "-", "abc", "12abc", "1.5", "99999999999999999999999"}
	for _, s := range invalidInts {
		if _, ok := parseStrictInt(s); ok {
			t.Fatalf("parseStrictInt(%q) unexpectedly succeeded", s)
		}
	}

	validFloats := []struct {
		in   string
		want float64
	}{
		{"37.6173", 37.6173},
		{"37,6173", 37.6173},
		{"-90", -90.0},
		{"1e-3", 0.001},
	}
	for _, tc := range validFloats {
		got, ok := parseStrictFloat(tc.in)
		if !ok || math.Abs(got-tc.want) > 1e-9 {
			t.Fatalf("parseStrictFloat(%q) = (%v, %v), want (%v, true)", tc.in, got, ok, tc.want)
		}
	}

	invalidFloats := []string{"", "nan", "NaN", "inf", "-inf", "1e500", "37,6,1", "0x1p4", "12abc"}
	for _, s := range invalidFloats {
		if _, ok := parseStrictFloat(s); ok {
			t.Fatalf("parseStrictFloat(%q) unexpectedly succeeded", s)
		}
	}
}

func TestTask1PrimitivesIntegrity(t *testing.T) {
	funcs := []struct {
		name string
		fn   func(int, int, int64) SingleRunOutput
	}{
		{"Mutex", runWithMutex},
		{"Semaphore", runWithSemaphore},
		{"Barrier", runWithBarrier},
		{"SpinLock", runWithSpinLock},
		{"SpinWait", runWithSpinWait},
		{"Monitor", runWithMonitor},
	}

	const workers = 4
	const iters = 500
	for _, f := range funcs {
		out := f.fn(workers, iters, 12345)
		if out.Count != workers*iters {
			t.Fatalf("%s: written %d, want %d", f.name, out.Count, workers*iters)
		}
		if len(out.Sample) != 24 {
			t.Fatalf("%s: sample len %d, want 24", f.name, len(out.Sample))
		}
	}
}

func TestTask2GeoNearest(t *testing.T) {
	points := []GeoPoint{
		{Longitude: 10.0, Latitude: 10.0},
		{Longitude: 0.0, Latitude: 1.0},
		{Longitude: -50.0, Latitude: 40.0},
	}
	target := GeoPoint{Longitude: 0.0, Latitude: 0.0}

	single, err := findNearestSingleThread(points, target)
	if err != nil {
		t.Fatalf("single error: %v", err)
	}
	multi, err := findNearestMultiThread(points, target, 8) // workers > len(points)
	if err != nil {
		t.Fatalf("multi error: %v", err)
	}

	if single.Index != 1 || multi.Index != 1 {
		t.Fatalf("unexpected index: single=%d, multi=%d", single.Index, multi.Index)
	}
	if math.Abs(single.DistKm-111.1949) > 0.01 {
		t.Fatalf("unexpected dist: %.4f", single.DistKm)
	}
	if math.Abs(single.DistKm-multi.DistKm) > 1e-9 {
		t.Fatalf("mismatch between single and multi: %f vs %f", single.DistKm, multi.DistKm)
	}
}

func TestTask3Philosophers(t *testing.T) {
	tables := []struct {
		name  string
		table DiningTable
	}{
		{"Tanenbaum", NewTanenbaumTable(5)},
		{"Hierarchy", NewHierarchyTable(5)},
		{"Waiter", NewWaiterTable(5)},
	}
	for _, tc := range tables {
		// Smoke run without deadlock
		runDiningSimulation(tc.table, 5, 2, 5, tc.name)
	}
	if !strings.Contains(padRightUTF8("Философ", 12), "Философ") {
		t.Fatal("padRightUTF8 failed")
	}
}
