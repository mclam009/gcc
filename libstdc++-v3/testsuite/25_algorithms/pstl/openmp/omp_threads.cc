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
// { dg-require-gthreads "" }
// { dg-timeout-factor 3 }

// The OpenMP backend of the parallel algorithms called from threads that
// OpenMP did not create: several at once, repeatedly (the threads end after
// the calls, as the libomp that the backend must run on can crash after a
// thread that created tasks exits), and from the element access function of
// another algorithm in such a thread.  Every result is compared with that of
// the sequential algorithm.

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <execution>
#include <functional>
#include <numeric>
#include <random>
#include <thread>
#include <vector>

namespace ex = std::execution;

#define CHECK(cond) do { if (!(cond)) std::abort (); } while (0)

static void
work (unsigned seed, std::size_t size)
{
  std::mt19937 gen (seed);
  std::vector<int> v (size);
  for (int& x : v)
    x = gen () % 100000;

  std::vector<int> sorted (v), stable (v), ref (v);
  std::sort (ref.begin (), ref.end ());
  std::sort (ex::par, sorted.begin (), sorted.end ());
  CHECK (sorted == ref);
  std::stable_sort (ex::par_unseq, stable.begin (), stable.end (), std::greater<int> ());
  std::reverse (ref.begin (), ref.end ());
  CHECK (stable == ref);

  long expected = std::accumulate (v.begin (), v.end (), 0L);
  CHECK (std::reduce (ex::par, v.begin (), v.end (), 0L) == expected);
  CHECK (std::transform_reduce (ex::par, v.begin (), v.end (), 0L, std::plus<long> (),
				[] (int x) { return (long) x; }) == expected);

  std::vector<long> scan (size), scan_ref (size);
  std::inclusive_scan (v.begin (), v.end (), scan_ref.begin (), std::plus<long> (), 0L);
  std::inclusive_scan (ex::par, v.begin (), v.end (), scan.begin (), std::plus<long> (), 0L);
  CHECK (scan == scan_ref);

  std::vector<int> w (size);
  std::transform (ex::par, v.begin (), v.end (), w.begin (), [] (int x) { return 2 * x + 1; });
  for (std::size_t i = 0; i < size; i++)
    CHECK (w[i] == 2 * v[i] + 1);

  auto it = std::find (ex::par, v.begin (), v.end (), v[size / 2]);
  CHECK (it - v.begin () <= (std::ptrdiff_t) (size / 2));
  CHECK (std::count_if (ex::par, v.begin (), v.end (), [] (int x) { return x % 2 == 0; })
	 == std::count_if (v.begin (), v.end (), [] (int x) { return x % 2 == 0; }));

  // An algorithm in the element access function of another.
  std::vector<int> idx (16);
  std::iota (idx.begin (), idx.end (), 0);
  std::vector<long> part (16);
  std::transform (ex::par, idx.begin (), idx.end (), part.begin (),
		  [&] (int k) { return std::reduce (ex::par, v.begin (), v.begin () + size / 2 + k, 0L); });
  for (int k = 0; k < 16; k++)
    CHECK (part[k] == std::accumulate (v.begin (), v.begin () + size / 2 + k, 0L));
}

int
main ()
{
  // Several threads at once, new ones each round: the previous ones have
  // ended.
  for (int round = 0; round < 4; round++)
    {
      std::vector<std::thread> threads;
      for (unsigned t = 0; t < 6; t++)
	threads.emplace_back (work, 1000 * round + t, t % 2 ? 200000 : 30000);
      for (std::thread& th : threads)
	th.join ();
    }

  // One thread that ends right after a call.
  for (int i = 0; i < 20; i++)
    std::thread (work, 77 + i, 50000).join ();

  // And the main thread afterwards.
  work (5, 100000);
  return 0;
}
