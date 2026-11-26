// Copyright (C) 2026 Free Software Foundation, Inc.
//
// This file is part of the GNU ISO C++ Library.  This library is free
// software; you can redistribute it and/or modify it under the
// terms of the GNU General Public License as published by the
// Free Software Foundation; either version 3, or (at your option)
// any later version.

// This library is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.

// You should have received a copy of the GNU General Public License along
// with this library; see the file COPYING3.  If not see
// <http://www.gnu.org/licenses/>.

// { dg-do run { target c++17 } }
// { dg-options "-fopenmp -D_GLIBCXX_USE_OPENMP_PAR_BACKEND=1" }
// { dg-require-effective-target openmp_backend }
// { dg-timeout-factor 3 }

// std::vector<bool> packs its elements into words, which threads must not
// write at the same time (the standard does not make writes to distinct
// elements safe for it): the OpenMP backend cuts the pieces of a range that
// it sees written, that is, a range of std::vector<bool> iterators (or reverse
// iterators of them) that the loop runs over, at word boundaries.  The ranges
// here start and end at every offset into a word, run forwards and backwards,
// and go through the algorithms that write in place or into a range of the
// same alignment: fill, generate, transform and copy over the bits, replace,
// sort and partition.  Each result is compared with that of the sequential
// algorithm on a vector of char.  (An algorithm that writes bits that its loop
// does not run over is outside what the backend can see, as for any backend:
// transform from a vector<int> into a vector<bool>, or reverse, which writes
// the mirror position of each element.)

#include <algorithm>
#include <cstdlib>
#include <execution>
#include <numeric>
#include <random>
#include <vector>

namespace ex = std::execution;

#define CHECK(cond) do { if (!(cond)) std::abort (); } while (0)

static bool
same (const std::vector<bool>& a, const std::vector<char>& b)
{
  if (a.size () != b.size ())
    return false;
  for (std::size_t i = 0; i < a.size (); i++)
    if (a[i] != (b[i] != 0))
      return false;
  return true;
}

static void
run (std::size_t size, std::size_t lo, std::size_t hi, unsigned seed)
{
  std::mt19937 gen (seed);
  std::vector<char> ref (size);
  std::vector<bool> vb (size);
  for (std::size_t i = 0; i < size; i++)
    {
      bool b = gen () & 1;
      ref[i] = b;
      vb[i] = b;
    }
  CHECK (same (vb, ref));

  auto vf = vb.begin () + lo, vl = vb.begin () + hi;
  auto rf = ref.begin () + lo, rl = ref.begin () + hi;

  std::fill (ex::par, vf, vl, true);
  std::fill (rf, rl, 1);
  CHECK (same (vb, ref));

  std::generate (ex::par, vf, vl, [] { return false; });
  std::generate (rf, rl, [] { return 0; });
  CHECK (same (vb, ref));

  // In place: the loop runs over the bits that it writes.
  std::fill (ex::par, vf, vl, true);
  std::fill (rf, rl, 1);
  std::vector<bool> noise (size);
  for (std::size_t i = 0; i < size; i++)
    {
      bool b = gen () % 3 == 0;
      noise[i] = b;
      ref[i] = ref[i] && !b;
      vb[i] = vb[i] && !b;
    }
  std::transform (ex::par, vf, vl, vf, [] (bool b) { return !b; });
  std::transform (rf, rl, rf, [] (char b) { return char (!b); });
  CHECK (same (vb, ref));
  std::transform (ex::par, vf, vl, vf, [] (bool b) { return b; });
  CHECK (same (vb, ref));

  // Backwards: reverse iterators, whose elements run down from the one before
  // the base.
  std::fill (ex::par, std::make_reverse_iterator (vl), std::make_reverse_iterator (vf), false);
  std::fill (std::make_reverse_iterator (rl), std::make_reverse_iterator (rf), 0);
  CHECK (same (vb, ref));
  std::generate (ex::par, std::make_reverse_iterator (vl), std::make_reverse_iterator (vf), [] { return true; });
  std::generate (std::make_reverse_iterator (rl), std::make_reverse_iterator (rf), [] { return 1; });
  CHECK (same (vb, ref));
  std::transform (ex::par, std::make_reverse_iterator (vl), std::make_reverse_iterator (vf),
		  std::make_reverse_iterator (vl), [] (bool b) { return !b; });
  std::transform (std::make_reverse_iterator (rl), std::make_reverse_iterator (rf), std::make_reverse_iterator (rl),
		  [] (char b) { return char (!b); });
  CHECK (same (vb, ref));

  std::replace (ex::par, vf, vl, true, false);
  std::replace (rf, rl, 1, 0);
  CHECK (same (vb, ref));
  std::replace_if (ex::par, vf, vl, [] (bool b) { return !b; }, true);
  std::replace_if (rf, rl, [] (char b) { return !b; }, 1);
  CHECK (same (vb, ref));

  // Into another vector<bool> at the same offset into a word.
  std::vector<bool> out (size);
  std::vector<char> out_ref (size);
  std::copy (ex::par, vf, vl, out.begin () + lo);
  std::copy (rf, rl, out_ref.begin () + lo);
  CHECK (same (out, out_ref));

  // Reordering: the range holds some of each.
  for (std::size_t i = 0; i < size; i++)
    {
      bool b = gen () & 1;
      ref[i] = b;
      vb[i] = b;
    }
  std::vector<char> r2 (ref);
  std::vector<bool> v2 (vb);
  std::sort (ex::par, v2.begin () + lo, v2.begin () + hi);
  std::sort (r2.begin () + lo, r2.begin () + hi);
  CHECK (same (v2, r2));
  std::vector<char> r3 (ref);
  std::vector<bool> v3 (vb);
  auto pv = std::partition (ex::par, v3.begin () + lo, v3.begin () + hi, [] (bool b) { return b; });
  CHECK (std::all_of (v3.begin () + lo, pv, [] (bool b) { return b; }));
  CHECK (std::none_of (pv, v3.begin () + hi, [] (bool b) { return b; }));
  CHECK (pv - v3.begin () == std::partition (r3.begin () + lo, r3.begin () + hi, [] (char b) { return b != 0; })
			     - r3.begin ());
  CHECK (std::count (v3.begin () + lo, v3.begin () + hi, true) == std::count (r3.begin () + lo, r3.begin () + hi, 1));

  // Reads: the counts and searches.
  CHECK (std::count (ex::par, vf, vl, true) == std::count (rf, rl, 1));
  CHECK (std::find (ex::par, vf, vl, true) - vf == std::find (rf, rl, 1) - rf);
  CHECK (std::any_of (ex::par, vf, vl, [] (bool b) { return b; }) == std::any_of (rf, rl, [] (char b) { return b != 0; }));

  // The scans write integers, from reads of the bits.
  std::vector<int> scan (hi - lo), scan_ref (hi - lo);
  std::transform_inclusive_scan (ex::par, vf, vl, scan.begin (), std::plus<int> (), [] (bool b) { return int (b); });
  std::transform_inclusive_scan (rf, rl, scan_ref.begin (), std::plus<int> (), [] (char b) { return int (b != 0); });
  CHECK (scan == scan_ref);
}

int
main ()
{
  // Sizes around the words (64 bits on this library), and ranges that start and
  // end in every position of a word.
  const std::size_t sizes[] = { 1, 63, 64, 65, 1000, 70000, 300001 };
  unsigned seed = 1;
  for (std::size_t size : sizes)
    {
      // Few offsets for the large vectors, all for the small ones.
      const std::size_t step = size > 2000 ? 29 : 1;
      for (std::size_t lo = 0; lo < size && lo < 130; lo += step)
	for (std::size_t cut = 0; cut < size && cut < 130; cut += step)
	  {
	    std::size_t hi = size - cut;
	    if (lo < hi)
	      run (size, lo, hi, seed++);
	  }
    }
  run (200000, 3, 199990, 99);
  run (200000, 64, 128064, 100);
  return 0;
}
