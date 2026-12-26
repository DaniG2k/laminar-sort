package laminar_test

import (
	"fmt"
	"math"
	"math/rand"
	"slices"
	"testing"

	laminar "github.com/DaniG2k/laminar-sort/go"
)

// fillInt fills x with one input of the named distribution.
func fillInt(x []int, dist string, r *rand.Rand) {
	n := len(x)
	sorted := func() {
		for i := range x {
			x[i] = i
		}
	}
	switch dist {
	case "random":
		for i := range x {
			x[i] = r.Int()
		}
	case "sorted":
		sorted()
	case "reversed":
		for i := range x {
			x[i] = n - i
		}
	case "pipe_organ":
		for i := range x {
			x[i] = min(i, n-1-i)
		}
	case "rotated":
		for i := range x {
			x[i] = (i + n/3) % n
		}
	case "swaps_1pct":
		sorted()
		for range max(1, n/100) {
			i, j := r.Intn(n), r.Intn(n)
			x[i], x[j] = x[j], x[i]
		}
	case "few_distinct":
		for i := range x {
			x[i] = r.Intn(16)
		}
	case "sorted_tail5":
		sorted()
		for i := n - max(1, n/20); i < n; i++ {
			x[i] = r.Intn(n)
		}
	case "overwrites_1pct":
		sorted()
		for range max(1, n/100) {
			x[r.Intn(n)] = r.Intn(n)
		}
	case "overwrites_5pct":
		sorted()
		for range max(1, n/20) {
			x[r.Intn(n)] = r.Intn(n)
		}
	case "outlier_bursts":
		// Bursts of up to 16 adjacent outliers, 2% of the input.
		sorted()
		for range max(1, n/400) {
			i := r.Intn(n)
			for j := i; j < min(n, i+1+r.Intn(16)); j++ {
				x[j] = r.Intn(n)
			}
		}
	case "saw_ascending":
		for i := range x {
			x[i] = i % max(1, n/8)
		}
	case "saw_few_distinct":
		// Eight ascending runs over four values: few runs and low
		// entropy at once.
		for i := range x {
			x[i] = i % max(1, n/8) * 4 / max(1, n/8)
		}
	default:
		panic("unknown distribution " + dist)
	}
}

// intInputs returns distinct inputs of length n laid out back to back,
// about a million elements in all. Sorting one input over and over lets
// the branch predictor learn it, which flatters branchy code on short
// slices.
func intInputs(n int, dist string) []int {
	r := rand.New(rand.NewSource(42))
	x := make([]int, n*min(max(1, 1<<20/n), 1<<14))
	for i := 0; i < len(x); i += n {
		fillInt(x[i:i+n], dist, r)
	}
	return x
}

// benchSort times sort on the inputs of length n in src. The copy that
// restores the inputs is not timed, and the timer is stopped only once
// for all of them: stopping it is expensive.
func benchSort[E any](b *testing.B, n int, src []E, sort func([]E)) {
	work := make([]E, len(src))
	b.ReportAllocs()
	b.ResetTimer()
	for i := 0; i < b.N; {
		b.StopTimer()
		copy(work, src)
		b.StartTimer()
		for k := 0; k < len(work) && i < b.N; k, i = k+n, i+1 {
			sort(work[k : k+n : k+n])
		}
	}
}

var intDists = []string{
	"random", "sorted", "reversed", "pipe_organ", "rotated", "few_distinct", "sorted_tail5",
	"swaps_1pct", "overwrites_1pct", "overwrites_5pct", "outlier_bursts", "saw_ascending", "saw_few_distinct",
}

func BenchmarkInt(b *testing.B) {
	for _, n := range []int{16, 48, 64, 1000, 100_000, 1_000_000} {
		for _, dist := range intDists {
			switch {
			case n < 100 && dist != "random" && dist != "sorted" && dist != "reversed",
				n == 1_000_000 && dist != "random" && dist != "swaps_1pct":
				continue
			}
			src := intInputs(n, dist)
			for _, impl := range []struct {
				name string
				fn   func([]int)
			}{
				{"slices.Sort", slices.Sort[[]int, int]},
				{"laminar.Sort", laminar.Sort[[]int, int]},
			} {
				b.Run(fmt.Sprintf("n=%d/%s/%s", n, dist, impl.name), func(b *testing.B) {
					benchSort(b, n, src, impl.fn)
				})
			}
		}
	}
}

func BenchmarkFloat64(b *testing.B) {
	for _, n := range []int{48, 64, 1000, 100_000} {
		for _, dist := range []string{"random", "random_nan", "swaps_1pct", "overwrites_5pct", "saw_ascending"} {
			if n < 100_000 && dist != "random" && dist != "random_nan" {
				continue
			}
			var src []float64
			if dist == "random" || dist == "random_nan" {
				r := rand.New(rand.NewSource(99))
				src = make([]float64, n*min(max(1, 1<<20/n), 1<<14))
				for i := range src {
					src[i] = r.NormFloat64() * 1e6
					if dist == "random_nan" && i%50 == 0 {
						src[i] = math.NaN()
					}
				}
			} else {
				for _, v := range intInputs(n, dist) {
					src = append(src, float64(v))
				}
			}
			for _, impl := range []struct {
				name string
				fn   func([]float64)
			}{
				{"slices.Sort", slices.Sort[[]float64, float64]},
				{"laminar.Sort", laminar.Sort[[]float64, float64]},
			} {
				b.Run(fmt.Sprintf("n=%d/%s/%s", n, dist, impl.name), func(b *testing.B) {
					benchSort(b, n, src, impl.fn)
				})
			}
		}
	}
}

// BenchmarkMixedLengths sorts short random slices whose lengths differ
// from one to the next, as they do in practice. With a single length
// every branch that depends on the length is predicted.
func BenchmarkMixedLengths(b *testing.B) {
	for _, c := range [][2]int{{1, 16}, {17, 32}, {33, 64}, {1, 64}} {
		r := rand.New(rand.NewSource(5))
		cuts := []int{0}
		for n := 0; n < 1<<19; {
			n += c[0] + r.Intn(c[1]-c[0]+1)
			cuts = append(cuts, n)
		}
		ints := make([]int, cuts[len(cuts)-1])
		floats := make([]float64, len(ints))
		for i := range ints {
			ints[i] = r.Int()
			floats[i] = r.NormFloat64()
		}
		name := fmt.Sprintf("len=%d-%d", c[0], c[1])
		b.Run(name+"/int/slices.Sort", func(b *testing.B) { benchCuts(b, cuts, ints, slices.Sort[[]int, int]) })
		b.Run(name+"/int/laminar.Sort", func(b *testing.B) { benchCuts(b, cuts, ints, laminar.Sort[[]int, int]) })
		b.Run(name+"/float64/slices.Sort", func(b *testing.B) { benchCuts(b, cuts, floats, slices.Sort[[]float64, float64]) })
		b.Run(name+"/float64/laminar.Sort", func(b *testing.B) { benchCuts(b, cuts, floats, laminar.Sort[[]float64, float64]) })
	}
}

// benchCuts is benchSort for inputs of unequal lengths: input i is
// src[cuts[i]:cuts[i+1]].
func benchCuts[E any](b *testing.B, cuts []int, src []E, sort func([]E)) {
	work := make([]E, len(src))
	b.ReportAllocs()
	b.ResetTimer()
	for i := 0; i < b.N; {
		b.StopTimer()
		copy(work, src)
		b.StartTimer()
		for k := 1; k < len(cuts) && i < b.N; k, i = k+1, i+1 {
			sort(work[cuts[k-1]:cuts[k]:cuts[k]])
		}
	}
}

// BenchmarkMerge times one merge of two sorted runs of random values:
// balanced, skewed and sparse, within the merge buffer and beyond it.
func BenchmarkMerge(b *testing.B) {
	for _, c := range [][2]int{
		{500, 500}, {800, 200}, {950, 50}, {50, 950},
		{5000, 5000}, {5000, 400}, {400, 5000},
		{50000, 50000}, {95000, 5000}, {5000, 95000},
	} {
		nl, n := c[0], c[0]+c[1]
		r := rand.New(rand.NewSource(7))
		src := make([]int, n*max(1, 1<<19/n))
		for i := 0; i < len(src); i += n {
			x := src[i : i+n]
			for j := range x {
				x[j] = r.Intn(4 * n)
			}
			slices.Sort(x[:nl])
			slices.Sort(x[nl:])
		}
		b.Run(fmt.Sprintf("%dx%d", nl, n-nl), func(b *testing.B) {
			benchSort(b, n, src, func(x []int) { laminar.LaminarMerge(x, nl) })
		})
	}
}
