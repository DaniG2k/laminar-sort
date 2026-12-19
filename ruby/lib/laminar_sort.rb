# frozen_string_literal: true

# =============================================================================
# Laminar Sort — Readable, Annotated Ruby Reference Implementation
# =============================================================================
# Educational reference implementation of Laminar Sort in pure Ruby.
#
# Note on performance:
#   Pure Ruby code interprets every comparison and array access in the VM, so
#   this file is written for clarity rather than raw throughput. For native
#   machine-code speedups (4.5x-6x on Array#sort), see the C99 CRuby PR #20921
#   and the Go implementation in ../go/laminar.go.
#
# Core idea:
#   Already-sorted stretches ("laminar runs") flow through untouched, while
#   only genuinely disordered pockets ("turbulent gaps") are quicksorted and
#   merged back in place.
# =============================================================================

module LaminarSort
  SMALL_THRESHOLD = 16 # Base case (scalars: sorting networks; sort_by pairs: stable insertion sort)
  KAPPA           = 3  # Merge-to-quicksort cost ratio (min_run ~= n^(2/3))

  KeyedValue = Struct.new(:key, :value) do
    def <(other)
      key < other.key
    end

    def ==(other)
      key == other.key
    end
  end
  private_constant :KeyedValue

  module_function

  # Returns a new sorted array without modifying +arr+.
  def sort(arr)
    sort!(arr.dup)
  end

  # Sorts +enum+ by the keys returned by the block (Schwartzian transform).
  # Matches CRuby PR #20921: inputs of 16 or fewer elements keep ties in input
  # order via stable insertion sort; larger inputs use the unstable Laminar Sort core.
  def sort_by(enum, &block)
    return enum.to_enum(:sort_by) unless block_given?

    pairs = enum.map do |v|
      k = yield v
      raise ArgumentError, "comparison of Float with #{k.class} failed" if k.is_a?(Float) && k.nan?

      KeyedValue.new(k, v)
    end
    sort!(pairs).map!(&:value)
  end

  # Sorts +arr+ in place in ascending order (unstable) and returns +arr+.
  # Raises ArgumentError if a Float::NAN is encountered (matching Array#sort).
  def sort!(arr)
    n = arr.length
    return arr if n <= 1

    # Match Ruby's Array#sort behavior on NaN before entering comparison loops.
    arr.each do |v|
      raise ArgumentError, "comparison of Float with #{v.class} failed" if v.is_a?(Float) && v.nan?
    end

    rng = Random.new(n)
    if n <= SMALL_THRESHOLD
      small_sort!(arr, 0, n)
      return arr
    end

    # Law 4.5 (docs/theory.md): merging only pays off for runs longer than ~n^(2/3).
    min_run = [32, (n**(1.0 / KAPPA)).floor**2].max

    # Powersort stack of pieces: [start, length, kind, pristine]
    #   kind     = :sorted | :unsorted
    #   pristine = true ONLY when produced untouched by the scanner (preserves O(n lg n))
    stack = []
    pos = 0

    # -------------------------------------------------------------------------
    # Pillar 3A: In-place Outlier-Tolerant Run Scanner
    # -------------------------------------------------------------------------
    while pos < n
      run_end, span_end, found_run = scan_run!(arr, pos, n, min_run)

      if found_run
        push_piece!(arr, stack, [pos, run_end - pos, :sorted, true], n, rng)
        if span_end > run_end
          push_piece!(arr, stack, [run_end, span_end - run_end, :unsorted, false], n, rng)
        end
        pos = span_end
      else
        # Skip min_run elements in disordered regions so random input only pays
        # O(n^(1/3)) total scanner overhead.
        u_end = [pos + min_run, span_end].max
        u_end = n if u_end > n
        push_piece!(arr, stack, [pos, u_end - pos, :unsorted, false], n, rng)
        pos = u_end
      end
    end

    collapse_all!(arr, stack, rng)
    arr
  end

  # ---------------------------------------------------------------------------
  # 1. In-Place Outlier-Tolerant Run Scanner (Theorems 4.1 & 4.4)
  # ---------------------------------------------------------------------------
  def scan_run!(arr, start, n, min_run)
    return [start, n, false] if n - start < 5

    # Prefilter: 4 adjacent pairs in 5 elements (rejects 59/60 random probes).
    asc = 0
    desc = 0
    4.times do |k|
      a = arr[start + k]
      b = arr[start + k + 1]
      desc += 1 if b < a
      asc  += 1 if a < b
    end
    return [start, start + 5, false] if asc > 0 && desc > 0

    # Strict weakly-monotone extension.
    is_desc = desc > 0 && asc == 0
    j = start + 1
    if asc == 0 && desc == 0
      j += 1 while j < n && arr[j] == arr[j - 1]
      is_desc = (j < n && arr[j] < arr[j - 1])
    end

    if is_desc
      j += 1 while j < n && !(arr[j - 1] < arr[j])
    else
      j += 1 while j < n && !(arr[j] < arr[j - 1])
    end

    # Tolerant extension: compacts a clean monotone chain in arr[start...w)
    # and gathers rejected outliers contiguously in arr[w...k).
    w = j
    k = j
    if (w - start) >= 8 && k < n
      consec_rejects = 0
      consec_non_accepts = 0
      while k < n
        x = arr[k]
        follows_last = is_desc ? !(arr[w - 1] < x) : !(x < arr[w - 1])
        if follows_last
          arr[w], arr[k] = arr[k], arr[w] if w != k
          w += 1
          k += 1
          consec_rejects = 0
          consec_non_accepts = 0
        else
          follows_prev = (w - start >= 2) &&
                         (is_desc ? !(arr[w - 2] < x) : !(x < arr[w - 2]))
          if follows_prev
            # Isolated peak/dip at arr[w - 1]: evict it into the outlier block.
            arr[w - 1], arr[k] = arr[k], arr[w - 1]
            k += 1
            consec_rejects = 0
            consec_non_accepts += 1
          else
            k += 1
            consec_rejects += 1
            consec_non_accepts += 1
          end

          chain_len = w - start
          outliers  = k - w
          if consec_rejects >= 8
            k -= consec_rejects
            break
          end
          break if outliers * 4 > chain_len || consec_non_accepts >= 32
        end
      end
    end

    if (w - start) >= min_run || (start == 0 && w == n)
      reverse_range!(arr, start, w) if is_desc
      [w, k, true]
    else
      [start, k, false]
    end
  end

  # ---------------------------------------------------------------------------
  # 2. Powersort Merge Stack + Pristine-Melt Rule (Theorem 4.2 & Law 4.5)
  # ---------------------------------------------------------------------------
  def push_piece!(arr, stack, piece, total_n, rng)
    if piece[2] == :unsorted && !stack.empty? && stack.last[2] == :unsorted
      stack.last[1] += piece[1]
      return
    end

    while stack.length >= 2
      p_prev = node_power(total_n, stack[-2][0], stack[-2][1], stack[-1][0], stack[-1][1])
      p_new  = node_power(total_n, stack[-1][0], stack[-1][1], piece[0], piece[1])
      break if p_prev < p_new

      right = stack.pop
      left  = stack.pop
      stack.push(merge_pieces!(arr, left, right, rng))
    end
    stack.push(piece)
  end

  def collapse_all!(arr, stack, rng)
    while stack.length >= 2
      right = stack.pop
      left  = stack.pop
      stack.push(merge_pieces!(arr, left, right, rng))
    end
    if stack.length == 1 && stack[0][2] == :unsorted
      s, len, = stack[0]
      quicksort_core!(arr, s, s + len, len.bit_length, false, rng)
    end
  end

  def merge_pieces!(arr, left, right, rng)
    l_pos, l_len, l_kind, l_pristine = left
    r_pos, r_len, r_kind, r_pristine = right
    total = l_len + r_len

    return [l_pos, total, :unsorted, false] if l_kind == :unsorted && r_kind == :unsorted

    # Pristine-melt rule: only untouched scanner runs may melt back into an
    # unsorted gap, guaranteeing every element is quicksorted at most once.
    if l_kind == :sorted && r_kind == :unsorted
      return [l_pos, total, :unsorted, false] if l_pristine && should_melt?(l_len, total)

      quicksort_core!(arr, r_pos, r_pos + r_len, r_len.bit_length, false, rng)
    elsif l_kind == :unsorted && r_kind == :sorted
      return [l_pos, total, :unsorted, false] if r_pristine && should_melt?(r_len, total)

      quicksort_core!(arr, l_pos, l_pos + l_len, l_len.bit_length, false, rng)
    end

    corank_merge!(arr, l_pos, l_pos + l_len, l_pos + total)
    [l_pos, total, :sorted, false]
  end

  def should_melt?(sorted_len, total_len)
    sorted_len * total_len.bit_length < KAPPA * total_len
  end

  # Munro & Wild Powersort boundary power (bit-by-bit).
  def node_power(n, s1, n1, s2, n2)
    a = 2 * s1 + n1
    b = 2 * s2 + n2
    two_n = 2 * n
    power = 0
    loop do
      power += 1
      if a >= two_n
        a -= two_n
        b -= two_n
      elsif b >= two_n
        return power
      end
      a <<= 1
      b <<= 1
    end
  end

  # ---------------------------------------------------------------------------
  # 3. Co-Rank Merge (Theorem 4.6)
  # ---------------------------------------------------------------------------
  def corank_merge!(arr, lo, mid, hi)
    return if !(arr[mid] < arr[mid - 1])

    left  = arr[lo...mid]
    right = arr[mid...hi]
    ln = left.length
    rn = right.length
    total = ln + rn
    half = total / 2

    # Binary search the midpoint co-rank (ci, cj) with ci + cj == half.
    bl = [0, half - rn].max
    br = [ln, half].min
    while bl < br
      mi = (bl + br) / 2
      if right[half - mi - 1] < left[mi]
        br = mi
      else
        bl = mi + 1
      end
    end
    ci = bl
    cj = half - bl

    merge_slice!(arr, lo,        left, 0,  ci, right, 0,  cj)
    merge_slice!(arr, lo + half, left, ci, ln, right, cj, rn)
  end

  def merge_slice!(out, dst, left, i, ie, right, j, je)
    while i < ie && j < je
      if right[j] < left[i]
        out[dst] = right[j]
        j += 1
      else
        out[dst] = left[i]
        i += 1
      end
      dst += 1
    end
    while i < ie
      out[dst] = left[i]
      i += 1
      dst += 1
    end
    while j < je
      out[dst] = right[j]
      j += 1
      dst += 1
    end
  end

  # ---------------------------------------------------------------------------
  # 4. Quicksort Core: Recursive Pseudomedian + Cyclic Lomuto + Rule C + Heap
  # ---------------------------------------------------------------------------
  def quicksort_core!(arr, lo, hi, bad_budget, has_left_ancestor, rng)
    while (size = hi - lo) > SMALL_THRESHOLD
      if bad_budget <= 0
        heapsort!(arr, lo, hi)
        return
      end

      h = optimal_sample_height(size)
      piv_idx = pseudomedian_idx(arr, lo, size, h, rng)
      arr[lo], arr[piv_idx] = arr[piv_idx], arr[lo]
      pivot = arr[lo]

      # Rule A (ancestor equality): if pivot equals the left boundary pivot,
      # every element in [lo...hi) is >= pivot, so strip all == pivot at once.
      if has_left_ancestor && !(arr[lo - 1] < pivot)
        lo = partition_equal_left!(arr, lo, hi, pivot)
        next
      end

      p = cyclic_lomuto_lt!(arr, lo, hi, pivot)
      left_size  = p - lo
      right_size = hi - (p + 1)

      # Rule C (fat-on-demand equal stripping, Theorem 3.6):
      # Only strip == pivot from the right when the left side is small (< n/8).
      right_lo = p + 1
      if left_size < (size / 8)
        right_lo = partition_equal_left!(arr, p, hi, pivot)
        right_size = hi - right_lo
      end

      bad_budget -= 1 if [left_size, right_size].max > size - (size / 8)

      # Always recurse on the smaller side -> O(lg n) stack depth.
      if left_size < right_size
        quicksort_core!(arr, lo, p, bad_budget, has_left_ancestor, rng)
        lo = right_lo
        has_left_ancestor = true
      else
        quicksort_core!(arr, right_lo, hi, bad_budget, true, rng)
        hi = p
      end
    end

    small_sort!(arr, lo, hi)
  end

  # Sample tree height thresholds (Theorem 3.4: k* = Theta(n^0.5753)).
  def optimal_sample_height(size)
    return 1 if size <= 154
    return 2 if size <= 850
    return 3 if size <= 5_178
    return 4 if size <= 33_294
    return 5 if size <= 219_786

    6
  end

  def pseudomedian_idx(arr, lo, size, height, rng)
    return lo + rng.rand(size) if height == 0

    a = pseudomedian_idx(arr, lo, size, height - 1, rng)
    b = pseudomedian_idx(arr, lo, size, height - 1, rng)
    c = pseudomedian_idx(arr, lo, size, height - 1, rng)
    a, b = b, a if arr[b] < arr[a]
    b = (arr[c] < arr[a] ? a : c) if arr[c] < arr[b]
    b
  end

  # Cyclic Lomuto partition: [< pivot] in [lo...p), pivot at p, [>= pivot] in (p...hi).
  def cyclic_lomuto_lt!(arr, lo, hi, pivot)
    write = lo
    (lo + 1...hi).each do |read|
      x = arr[read]
      if x < pivot
        arr[write] = x
        write += 1
        arr[read] = arr[write]
      end
    end
    arr[write] = pivot
    write
  end

  # Moves all elements equal to pivot (given all elements are >= pivot) to [lo...write).
  def partition_equal_left!(arr, lo, hi, pivot)
    write = lo + 1
    (lo + 1...hi).each do |read|
      unless pivot < arr[read]
        arr[write], arr[read] = arr[read], arr[write]
        write += 1
      end
    end
    write
  end

  # Base case for n <= 16 (C and Go implementations use branchless sorting networks).
  def small_sort!(arr, lo, hi)
    (lo + 1...hi).each do |i|
      x = arr[i]
      j = i
      while j > lo && x < arr[j - 1]
        arr[j] = arr[j - 1]
        j -= 1
      end
      arr[j] = x
    end
    arr
  end

  def heapsort!(arr, lo, hi)
    n = hi - lo
    (n / 2 - 1).downto(0) { |r| sift_down!(arr, lo, r, n) }
    (n - 1).downto(1) do |end_i|
      arr[lo], arr[lo + end_i] = arr[lo + end_i], arr[lo]
      sift_down!(arr, lo, 0, end_i)
    end
  end

  def sift_down!(arr, lo, root, n)
    loop do
      child = 2 * root + 1
      break if child >= n

      child += 1 if child + 1 < n && arr[lo + child] < arr[lo + child + 1]
      break unless arr[lo + root] < arr[lo + child]

      arr[lo + root], arr[lo + child] = arr[lo + child], arr[lo + root]
      root = child
    end
  end

  def reverse_range!(arr, lo, hi)
    l = lo
    r = hi - 1
    while l < r
      arr[l], arr[r] = arr[r], arr[l]
      l += 1
      r -= 1
    end
  end
end
