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

// The OpenMP backend of the parallel algorithms: where the element access
// functions run.  A call made outside a parallel region opens a team of its
// own (the elements run at nesting level 1); a call made inside an active
// parallel region, from user code or from an element access function, runs its
// pieces as tasks of the current team and opens no nested region (level 1
// again, with a team of the same size).

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <execution>
#include <numeric>
#include <omp.h>
#include <vector>

namespace ex = std::execution;

static const std::size_t n = std::size_t(1) << 20;

#define CHECK(cond) do { if (!(cond)) std::abort (); } while (0)

// Counts of elements by the nesting level and by the size of the team that
// they ran in.
struct census
{
  std::atomic<long> level0{0}, level1{0}, deeper{0}, size_changed{0};
  void
  note (int team_size_outside)
  {
    int level = omp_get_level ();
    if (level == 0)
      ++level0;
    else if (level == 1)
      ++level1;
    else
      ++deeper;
    if (level >= 1 && omp_get_num_threads () != team_size_outside)
      ++size_changed;
  }
};

int
main ()
{
  std::vector<int> v (n);
  std::iota (v.begin (), v.end (), 0);

  // From serial code: one region of the call's own, if there is more than one
  // thread to use; never nested.
  {
    census c;
    std::for_each (ex::par, v.begin (), v.end (), [&] (int&) { c.note (omp_get_max_threads ()); });
    CHECK (c.level0 + c.level1 == (long) n);
    CHECK (c.deeper == 0);
    if (omp_get_max_threads () > 1)
      CHECK (c.level1 == (long) n);
  }

  // From an active parallel region (user code): the pieces are tasks of that
  // team, so the elements run at level 1 in a team of the same size.
  if (omp_get_max_threads () > 1)
    {
      census c;
      int team = 0, active = 0;
#pragma omp parallel num_threads(4)
#pragma omp single
      {
	team = omp_get_num_threads ();
	active = omp_in_parallel ();
	std::for_each (ex::par, v.begin (), v.end (), [&] (int&) { c.note (team); });
      }
      if (active)
	{
	  CHECK (c.level1 == (long) n);
	  CHECK (c.level0 == 0 && c.deeper == 0 && c.size_changed == 0);
	}
      else
	CHECK (c.level0 + c.level1 + c.deeper == (long) n);
    }

  // From the element access function of another parallel algorithm: the inner
  // call is in the outer call's region, and uses its team as well.
  if (omp_get_max_threads () > 1)
    {
      census c;
      std::vector<long> sums (64);
      std::vector<int> idx (64);
      std::iota (idx.begin (), idx.end (), 0);
      std::transform (ex::par, idx.begin (), idx.end (), sums.begin (), [&] (int k)
	{
	  // Each inner call sums the first n / 2 + k elements.
	  return std::reduce (ex::par, v.begin (), v.begin () + n / 2 + k, 0L);
	});
      for (int k = 0; k < 64; k++)
	{
	  long m = n / 2 + k;
	  CHECK (sums[k] == m * (m - 1) / 2);
	}
      // And the elements of the inner calls run in that region too.
      std::for_each (ex::par, idx.begin (), idx.end (), [&] (int)
	{
	  std::for_each (ex::par, v.begin (), v.begin () + n / 2, [&] (int&) { c.note (0); });
	});
      CHECK (c.level0 == 0);
      CHECK (c.deeper == 0);
    }

  // The same results as the sequential algorithms from the three kinds of
  // call (serial code, user region, element function).
  {
    long expected = (long) n * ((long) n - 1) / 2;
    CHECK (std::reduce (ex::par, v.begin (), v.end (), 0L) == expected);
    long in_region = 0;
#pragma omp parallel num_threads(3)
#pragma omp single
    in_region = std::reduce (ex::par_unseq, v.begin (), v.end (), 0L);
    CHECK (in_region == expected);
    // Every thread of a user region calls the algorithm at once.
    std::atomic<int> good{0};
#pragma omp parallel num_threads(4)
    {
      if (std::transform_reduce (ex::par, v.begin (), v.end (), 0L, std::plus<long> (), [] (int x) { return (long) x; })
	  == expected)
	++good;
    }
    int team = 1;
#pragma omp parallel num_threads(4)
#pragma omp single
    team = omp_get_num_threads ();
    CHECK (good == team);
  }
  return 0;
}
