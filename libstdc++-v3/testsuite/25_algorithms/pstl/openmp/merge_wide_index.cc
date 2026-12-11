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
// { dg-additional-options "-fsanitize=signed-integer-overflow" }
// { dg-additional-options "-fsanitize-undefined-trap-on-error" }
// { dg-require-effective-target openmp_backend }

// The right-run offset of a merge piece is lo + nx + (diagonal - left_taken).
// Adding the diagonal before subtracting left_taken can overflow even when
// the final offset is representable. Cover a nonzero pair base and the largest
// possible endpoint without allocating or traversing ranges of that size.
// In two's complement the overflow wraps back to the right offset, so the
// comparisons alone cannot see it: the test traps on a signed overflow, which
// needs no run-time library. It checks the helper, not that the merges of a
// sort use it.

#include <cstdlib>
#include <cstdint>
#include <execution>
#include <limits>
#include <pstl/parallel_backend_omp.h>

namespace omp_backend = __pstl::__omp_backend;
using Size = std::int32_t;
using Level = omp_backend::__merge_level<Size>;

static void
check (const Level& level, Size pair)
{
  const Size diagonal = level.__nx (pair) + level.__ny (pair);
  const Size expected = level.__lo (pair) + diagonal;
  if (level.__right_offset (pair, diagonal, level.__nx (pair)) != expected)
    std::abort ();

  const Size first = level.__lo (pair) + level.__nx (pair);
  if (level.__right_offset (pair, 0, 0) != first)
    std::abort ();
}

int
main ()
{
  const Level levels[] = {
    {{1600000000, 2}, 1},
    {{2000000000, 4}, 1},
    {{std::numeric_limits<Size>::max (), 2}, 2},
  };
  const Size pairs[] = {0, 1, 0};
  for (int i = 0; i < 3; ++i)
    check (levels[i], pairs[i]);
}
