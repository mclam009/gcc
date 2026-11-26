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

// { dg-do run { target { c++17 && { *-*-linux* *-*-darwin* *-*-freebsd* *-*-netbsd* *-*-openbsd* *-*-solaris2* } } } }
// { dg-require-effective-target int128 }
// { dg-options "-fopenmp -D_GLIBCXX_USE_OPENMP_PAR_BACKEND=1" }
// { dg-require-effective-target openmp_backend }
// { dg-timeout-factor 3 }

// The OpenMP backend of the parallel algorithms with an iterator whose
// difference type is __int128, an integer-like type wider than ptrdiff_t
// ([iterator.concept.winc]): the backend counted the pieces that the tasks of
// a call inside a parallel region take in a std::atomic of the difference
// type, which for __int128 has no fetch_add, so that no algorithm compiled,
// also for calls from serial code.  (find and the algorithms built on it keep
// a position in such a std::atomic themselves, which needs libatomic, so they
// are left out.)

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <execution>
#include <iterator>
#include <numeric>
#include <vector>

namespace ex = std::execution;

__extension__ typedef __int128 wide;

template<typename T>
struct Iter
{
  using It = Iter;
  using iterator_category = std::random_access_iterator_tag;
  using value_type = T;
  using difference_type = wide;
  using pointer = T*;
  using reference = T&;

  T* p = nullptr;
  Iter () = default;
  explicit Iter (T* q) : p (q) { }
  T& operator* () const { return *p; }
  T& operator[] (wide k) const { return p[static_cast<std::ptrdiff_t> (k)]; }
  It& operator++ () { ++p; return *this; }
  It operator++ (int) { It it = *this; ++p; return it; }
  It& operator-- () { --p; return *this; }
  It operator-- (int) { It it = *this; --p; return it; }
  It& operator+= (wide k) { p += static_cast<std::ptrdiff_t> (k); return *this; }
  It& operator-= (wide k) { p -= static_cast<std::ptrdiff_t> (k); return *this; }
  friend It operator+ (It it, wide k) { return it += k; }
  friend It operator+ (wide k, It it) { return it += k; }
  friend It operator- (It it, wide k) { return it -= k; }
  friend wide operator- (It x, It y) { return x.p - y.p; }
  friend bool operator== (It x, It y) { return x.p == y.p; }
  friend bool operator!= (It x, It y) { return x.p != y.p; }
  friend bool operator< (It x, It y) { return x.p < y.p; }
  friend bool operator> (It x, It y) { return x.p > y.p; }
  friend bool operator<= (It x, It y) { return x.p <= y.p; }
  friend bool operator>= (It x, It y) { return x.p >= y.p; }
};

typedef Iter<int> It;
typedef Iter<long> LongIt;

#define VERIFY_OR_ABORT(c) do { if (!(c)) std::abort (); } while (0)

static void
test (long n)
{
  std::vector<int> x (n), y (n), z (2 * n), e (2 * n);
  for (long i = 0; i < n; ++i)
    x[i] = int (i * 7919 % n);
  const It xb (x.data ()), xe (x.data () + n), yb (y.data ()), ye (y.data () + n);
  std::for_each (ex::par, xb, xe, [] (int& v) { v += 1; });
  VERIFY_OR_ABORT (std::reduce (ex::par, xb, xe, 0L) == n * (n + 1) / 2);
  VERIFY_OR_ABORT (std::transform_reduce (ex::par, xb, xe, 0L, std::plus<long> (),
					  [] (int v) { return 2L * v; }) == n * (n + 1));
  std::transform (ex::par, xb, xe, yb, [] (int v) { return v; });
  VERIFY_OR_ABORT (y == x);
  VERIFY_OR_ABORT (*std::min_element (ex::par, xb, xe) == 1);
  VERIFY_OR_ABORT (std::count (ex::par, xb, xe, 5) == 1);
  std::sort (ex::par, xb, xe);
  VERIFY_OR_ABORT (std::is_sorted (x.begin (), x.end ()));
  const auto by_tens = [] (int a, int b) { return a / 10 < b / 10; };
  std::stable_sort (ex::par, yb, ye, by_tens);
  VERIFY_OR_ABORT (std::is_sorted (y.begin (), y.end (), by_tens));
  std::sort (y.begin (), y.end ());
  std::merge (x.begin (), x.end (), y.begin (), y.end (), e.begin ());
  VERIFY_OR_ABORT (std::merge (ex::par, xb, xe, yb, ye, It (z.data ())) == It (z.data () + 2 * n));
  VERIFY_OR_ABORT (z == e);
  std::reverse (x.begin (), x.end ());
  std::partial_sort (ex::par, xb, xb + n / 3, xe);
  VERIFY_OR_ABORT (std::is_sorted (x.begin (), x.begin () + n / 3) && x[0] == 1);
  std::nth_element (ex::par, xb, xb + n / 2, xe);
  VERIFY_OR_ABORT (x[n / 2] == n / 2 + 1);
  // The sums of the 100000 elements do not fit an int: add them as longs.
  std::vector<long> ls (n), le (n);
  std::inclusive_scan (ex::par, xb, xe, LongIt (ls.data ()), std::plus<long> (), 0L);
  long sum = 0;
  for (long i = 0; i < n; ++i)
    le[i] = sum += x[i];
  VERIFY_OR_ABORT (ls == le);
  VERIFY_OR_ABORT (std::copy_if (ex::par, xb, xe, yb, [] (int v) { return v % 2; }) - yb == (n + 1) / 2);
  VERIFY_OR_ABORT (std::partition (ex::par, xb, xe, [] (int v) { return v % 3 == 0; }) - xb == n / 3);
  std::sort (x.begin (), x.begin () + n / 2);
  std::sort (x.begin () + n / 2, x.end ());
  std::inplace_merge (ex::par, xb, xb + n / 2, xe);
  VERIFY_OR_ABORT (std::is_sorted (x.begin (), x.end ()));
}

// From a single construct of a region, where the pieces are tasks.
static void
test_in_region (long n)
{
#pragma omp parallel num_threads(4)
#pragma omp single
  test (n);
}

int
main ()
{
  for (long n : { 8000L, 100000L })
    {
      test (n);
      test_in_region (n);
    }
  return 0;
}
