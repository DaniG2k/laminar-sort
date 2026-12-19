#!/usr/bin/env ruby
# frozen_string_literal: true

require_relative "../lib/laminar_sort"

rng = Random.new(42)
cases = {
  "random (10,000)"     => Array.new(10_000) { rng.rand(100_000) },
  "organ pipe (10,000)" => Array.new(10_000) { |i| [i, 9_999 - i].min },
  "sorted + 1% noise"   => (0...10_000).to_a.tap { |a| 100.times { a[rng.rand(10_000)] = rng.rand(10_000) } },
  "few distinct (8)"    => Array.new(10_000) { rng.rand(8) },
  "reversed + dups"     => Array.new(10_000) { |i| (10_000 - i) / 5 },
}

cases.each do |name, input|
  expected = input.sort
  actual = LaminarSort.sort(input)
  raise "Mismatch on #{name}" unless actual == expected

  puts "PASS: #{name}"
end
