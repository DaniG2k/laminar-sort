# frozen_string_literal: true

require "minitest/autorun"
require_relative "../lib/laminar_sort"

class LaminarSortTest < Minitest::Test
  def assert_sorted_matches_stdlib(input, msg = nil)
    expected = input.sort
    copy = input.dup
    actual = LaminarSort.sort!(copy)
    assert_same copy, actual
    assert_equal expected, actual, msg
  end

  def test_empty_and_small_sizes
    rng = Random.new(1)
    (0..64).each do |n|
      assert_sorted_matches_stdlib([], "n=0") if n == 0
      assert_sorted_matches_stdlib((0...n).to_a, "sorted n=#{n}")
      assert_sorted_matches_stdlib((0...n).to_a.reverse, "reversed n=#{n}")
      assert_sorted_matches_stdlib(Array.new(n, 7), "equal n=#{n}")
      assert_sorted_matches_stdlib(Array.new(n) { rng.rand(-50..50) }, "random n=#{n}")
      assert_sorted_matches_stdlib(Array.new(n) { rng.rand(4) }, "few distinct n=#{n}")
    end
  end

  def test_non_mutating_sort
    original = [5, 1, 4, 2, 3]
    snapshot = original.dup
    result = LaminarSort.sort(original)
    assert_equal [1, 2, 3, 4, 5], result
    assert_equal snapshot, original
  end

  def test_structured_and_adversarial_distributions
    rng = Random.new(42)
    [128, 1_000, 10_000].each do |n|
      distributions = {
        "random"         => Array.new(n) { rng.rand(-1_000_000..1_000_000) },
        "sorted"         => (0...n).to_a,
        "reversed"       => (0...n).to_a.reverse,
        "organ_pipe"     => Array.new(n) { |i| [i, n - 1 - i].min },
        "rotated"        => Array.new(n) { |i| (i + n / 3) % n },
        "sawtooth_8"     => Array.new(n) { |i| i % [1, n / 8].max },
        "few_distinct_8" => Array.new(n) { rng.rand(8) },
        "all_equal"      => Array.new(n, 42),
        "sorted_swaps_1pct" => (0...n).to_a.tap do |a|
          [1, n / 100].max.times do
            i = rng.rand(n)
            j = rng.rand(n)
            a[i], a[j] = a[j], a[i]
          end
        end,
        "sorted_tail_5pct" => (0...n).to_a.tap do |a|
          ((n - [1, n / 20].max)...n).each { |i| a[i] = rng.rand(n) }
        end,
        "clustered_outliers" => (0...n).to_a.tap do |a|
          (100...n).step(200) { |i| 5.times { |k| a[i + k] = -1000 - k if i + k < n } }
        end,
      }

      distributions.each do |name, arr|
        assert_sorted_matches_stdlib(arr, "#{name} n=#{n}")
      end
    end
  end

  def test_musser_median_of_three_killer
    [16, 64, 512, 4096].each do |n|
      arr = Array.new(n)
      (0...(n / 2)).step(2) do |i|
        arr[i] = i + 1
        arr[i + 1] = n / 2 + i + 1
      end
      (0...(n / 2)).each { |i| arr[n / 2 + i] = 2 * i + 2 }
      assert_sorted_matches_stdlib(arr, "Musser killer n=#{n}")
    end
  end

  def test_floats_and_mixed_numbers
    arr = [3.5, -0.0, 0.0, Float::INFINITY, -Float::INFINITY, -1.25, 0, 2, -2]
    assert_sorted_matches_stdlib(arr, "mixed floats and ints")

    assert_raises(ArgumentError) { LaminarSort.sort!([1.0, Float::NAN, 2.0]) }
    assert_raises(ArgumentError) { LaminarSort.sort([Float::NAN, 1.0]) }
  end

  def test_large_bignum_and_float_boundary
    base = 1 << 53
    arr = [base + 2, base.to_f, base + 1, base - 1, base, (base + 2).to_f]
    assert_sorted_matches_stdlib(arr, "2^53 boundary")
  end

  def test_strings
    rng = Random.new(99)
    arr = Array.new(500) { "key_%04d" % rng.rand(200) }
    assert_sorted_matches_stdlib(arr, "strings")
  end

  def test_sort_by_and_small_tie_order
    assert_equal %w[c b a],
                 LaminarSort.sort_by([["b", 1], ["a", 1], ["c", 0]], &:last).map(&:first)
    assert_equal %w[fig pear kiwi plum date apple],
                 LaminarSort.sort_by(%w[pear fig apple kiwi plum date], &:size)

    rng = Random.new(20_921)
    (2..16).each do |n|
      [
        Array.new(n) { |i| [i, rng.rand(-2..2)] },
        Array.new(n) { |i| [i, rng.rand(-2..2).to_f] },
        Array.new(n) { |i| [i, i.even? ? rng.rand(-2..2) : rng.rand(-2..2).to_f] },
      ].each do |pairs|
        expected = pairs.sort_by { |idx, key| [key, idx] }
        assert_equal expected, LaminarSort.sort_by(pairs, &:last)
      end
    end

    # Larger sort_by with non-comparable payloads
    items = Array.new(1_000) { |i| { id: i, key: rng.rand(-50..50) } }
    sorted = LaminarSort.sort_by(items) { |h| h[:key] }
    assert_equal items.map { |h| h[:key] }.sort, sorted.map { |h| h[:key] }

    assert_raises(ArgumentError) { LaminarSort.sort_by([1, 2]) { |x| x == 2 ? Float::NAN : x } }
  end
end
