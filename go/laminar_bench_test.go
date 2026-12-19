package laminar_test

import (
	"fmt"
	"math"
	"math/rand"
	"slices"
	"testing"

	laminar "github.com/DaniG2k/laminar-sort/go"
)

func makeIntInput(n int, dist string) []int {
	r := rand.New(rand.NewSource(42))
	x := make([]int, n)
	switch dist {
	case "random":
		for i := range x {
			x[i] = r.Int()
		}
	case "sorted":
		for i := range x {
			x[i] = i
		}
	case "reversed":
		for i := range x {
			x[i] = n - i
		}
	case "organ_pipe":
		for i := range x {
			x[i] = min(i, n-1-i)
		}
	case "rotated":
		for i := range x {
			x[i] = (i + n/3) % n
		}
	case "swaps_1pct":
		for i := range x {
			x[i] = i
		}
		for range max(1, n/100) {
			i, j := r.Intn(n), r.Intn(n)
			x[i], x[j] = x[j], x[i]
		}
	case "few_distinct":
		for i := range x {
			x[i] = r.Intn(16)
		}
	case "sorted_tail5":
		for i := range x {
			x[i] = i
		}
		for i := n - max(1, n/20); i < n; i++ {
			x[i] = r.Intn(n)
		}
	}
	return x
}

func BenchmarkInt(b *testing.B) {
	sizes := []int{16, 1000, 100_000}
	dists := []string{"random", "sorted", "reversed", "organ_pipe", "rotated", "swaps_1pct", "few_distinct", "sorted_tail5"}
	for _, n := range sizes {
		for _, dist := range dists {
			if n < 100 && dist != "random" && dist != "sorted" && dist != "reversed" {
				continue
			}
			src := makeIntInput(n, dist)
			work := make([]int, n)
			for _, impl := range []struct {
				name string
				fn   func([]int)
			}{
				{"slices.Sort", slices.Sort[[]int, int]},
				{"laminar.Sort", laminar.Sort[[]int, int]},
			} {
				b.Run(fmt.Sprintf("n=%d/%s/%s", n, dist, impl.name), func(b *testing.B) {
					b.ReportAllocs()
					for b.Loop() {
						b.StopTimer()
						copy(work, src)
						b.StartTimer()
						impl.fn(work)
					}
				})
			}
		}
	}
}

func BenchmarkFloat64(b *testing.B) {
	const n = 100_000
	r := rand.New(rand.NewSource(99))
	random := make([]float64, n)
	randomNaN := make([]float64, n)
	for i := range n {
		v := r.NormFloat64() * 1e6
		random[i] = v
		if i%50 == 0 {
			randomNaN[i] = math.NaN()
		} else {
			randomNaN[i] = v
		}
	}
	work := make([]float64, n)
	for _, tc := range []struct {
		name string
		src  []float64
	}{
		{"random", random},
		{"random_nan", randomNaN},
	} {
		for _, impl := range []struct {
			name string
			fn   func([]float64)
		}{
			{"slices.Sort", slices.Sort[[]float64, float64]},
			{"laminar.Sort", laminar.Sort[[]float64, float64]},
		} {
			b.Run(fmt.Sprintf("n=%d/%s/%s", n, tc.name, impl.name), func(b *testing.B) {
				b.ReportAllocs()
				for b.Loop() {
					b.StopTimer()
					copy(work, tc.src)
					b.StartTimer()
					impl.fn(work)
				}
			})
		}
	}
}
