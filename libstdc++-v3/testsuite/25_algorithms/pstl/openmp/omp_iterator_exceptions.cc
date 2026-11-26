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
// { dg-options "-fopenmp -D_GLIBCXX_USE_OPENMP_PAR_BACKEND=1" }
// { dg-require-effective-target openmp_backend }
// { dg-timeout-factor 3 }

// The OpenMP backend of the parallel algorithms and the exceptions of
// iterators' operations, which are element access functions
// ([algorithms.parallel.defns]): an exception from the distance of two
// iterators, which the backend takes on the calling thread, ends the program
// with std::terminate, a std::bad_alloc too, which __except_handler passes on,
// and so does one in merge, which calls the backend without that handler; and
// so does a std::bad_alloc from moving the iterator that min_element's
// reduction returns.  Ranges of 4 elements and of 100000, from serial code and
// from a user's region; from serial code with at least two threads, for_each,
// count and transform_reduce split even the 4 elements, while sort,
// stable_sort and merge run them serially, and so does every call in a region.
// So does a std::bad_alloc from copying the output iterator of a scan of 100000
// elements on the calling thread, between the backend's two loops, where it
// combines the sums of the tiles: with sums that own memory, which the backend
// constructs in a buffer of its own (a transform scan), and with doubles (a
// scan whose loops differ); it takes at least two threads.
// Each case runs in a child process: its terminate handler exits with status
// 42, an exception that reached the caller makes it exit with status 43, and
// one that completed, with status 1.  In a region the caller is the single
// construct, which catches the exception itself: one that left the structured
// block would end the program with std::terminate whatever the backend did.

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <csignal>
#include <exception>
#include <execution>
#include <iterator>
#include <memory>
#include <new>
#include <numeric>
#include <stdexcept>
#include <vector>
#include <omp.h>
#include <sys/wait.h>
#include <unistd.h>

namespace ex = std::execution;

static bool distance_throws = false;
static bool distance_throws_bad_alloc = false;
static const int* moving_throws_at = nullptr;
// The next copy of an iterator outside a parallel region throws (once).
static bool copying_throws = false;

struct It
{
  using iterator_category = std::random_access_iterator_tag;
  using value_type = int;
  using difference_type = std::ptrdiff_t;
  using pointer = int*;
  using reference = int&;

  int* p = nullptr;
  It () = default;
  explicit It (int* q) : p (q) { }
  It (const It& it) : p (it.p)
  {
    if (copying_throws && !omp_in_parallel ())
      {
	copying_throws = false;
	throw std::bad_alloc ();
      }
  }
  It (It&& it) : p (it.p)
  {
    if (p == moving_throws_at && !omp_in_parallel ())
      throw std::bad_alloc ();
  }
  It& operator= (const It&) = default;
  It& operator= (It&&) = default;
  int& operator* () const { return *p; }
  int& operator[] (std::ptrdiff_t k) const { return p[k]; }
  It& operator++ () { ++p; return *this; }
  It operator++ (int) { It it = *this; ++p; return it; }
  It& operator-- () { --p; return *this; }
  It operator-- (int) { It it = *this; --p; return it; }
  It& operator+= (std::ptrdiff_t k) { p += k; return *this; }
  It& operator-= (std::ptrdiff_t k) { p -= k; return *this; }
  friend It operator+ (It it, std::ptrdiff_t k) { return it += k; }
  friend It operator+ (std::ptrdiff_t k, It it) { return it += k; }
  friend It operator- (It it, std::ptrdiff_t k) { return it -= k; }
  friend std::ptrdiff_t operator- (const It& x, const It& y)
  {
    if (distance_throws_bad_alloc)
      throw std::bad_alloc ();
    if (distance_throws)
      throw std::runtime_error ("distance");
    return x.p - y.p;
  }
  friend bool operator== (const It& x, const It& y) { return x.p == y.p; }
  friend bool operator!= (const It& x, const It& y) { return x.p != y.p; }
  friend bool operator< (const It& x, const It& y) { return x.p < y.p; }
  friend bool operator> (const It& x, const It& y) { return x.p > y.p; }
  friend bool operator<= (const It& x, const It& y) { return x.p <= y.p; }
  friend bool operator>= (const It& x, const It& y) { return x.p >= y.p; }
};

// A sum that owns memory, written to ints.
struct OwningSum
{
  std::unique_ptr<long> value;

  explicit OwningSum (long x) : value (new long (x)) { }
  OwningSum (const OwningSum& s) : value (new long (*s.value)) { }
  OwningSum& operator= (const OwningSum& s) { *value = *s.value; return *this; }
  operator int () const { return int (*value); }
};

// Makes the next copy of an iterator throw, if called on the calling thread:
// from a scan's operation, where the backend combines the sums of its tiles.
static void
arm_on_calling_thread ()
{
  if (!omp_in_parallel ())
    copying_throws = true;
}

static void
terminated ()
{
  _exit (42);
}

// Runs F in a child: its exit status, or -3 if it takes more than 30 seconds
// (the child is then killed).
template<typename F>
static int
in_child (F f)
{
  pid_t pid = fork ();
  if (pid < 0)
    std::abort ();
  if (pid == 0)
    {
      std::set_terminate (terminated);
      try
	{
	  f ();
	}
      catch (...)
	{
	  _exit (43);
	}
      _exit (1);
    }
  int status = 0;
  for (int i = 0; i < 300; i++)
    {
      if (waitpid (pid, &status, WNOHANG) == pid)
	return WIFEXITED (status) ? WEXITSTATUS (status) : -2;
      usleep (100000);
    }
  kill (pid, SIGKILL);
  waitpid (pid, &status, 0);
  return -3;
}

static std::vector<int> v;

// Calls the algorithm numbered ALGORITHM on v, whose two halves are each
// sorted.
static void
call (int algorithm)
{
  const It first (v.data ()), last (v.data () + v.size ());
  const It middle (v.data () + v.size () / 2);
  std::vector<int> out (v.size ());
  switch (algorithm)
    {
    case 0:
      std::for_each (ex::par, first, last, [] (int&) { });
      break;
    case 1:
      (void) std::transform_reduce (ex::par, first, last, 0L, std::plus<long> (),
				    [] (int x) { return long (x); });
      break;
    case 2:
      (void) std::count (ex::par, first, last, 3);
      break;
    case 3:
      std::sort (ex::par, first, last);
      break;
    case 4:
      std::stable_sort (ex::par, first, last);
      break;
    case 5:
      std::merge (ex::par, first, middle, middle, last, It (out.data ()));
      break;
    }
}

static const int algorithms = 6;

// The same from a single construct of a user's region, which exits with status
// 43 if the exception reaches it.  (A pragma cannot be in the argument of a
// lambda's call: it would apply to the parent.)
static void
call_in_region (int algorithm)
{
#pragma omp parallel num_threads(4)
#pragma omp single
  {
    try
      {
	call (algorithm);
      }
    catch (...)
      {
	_exit (43);
      }
  }
}

static void
fill (std::size_t n)
{
  v.resize (n);
  for (std::size_t i = 0; i < n; ++i)
    v[i] = int (i % (n / 2));
}

int
main ()
{
  for (std::size_t n : { std::size_t (4), std::size_t (100000) })
    {
      fill (n);
      for (int a = 0; a < algorithms; ++a)
	{
	  if (in_child ([a] { call (a); }) != 1)
	    std::abort ();
	  for (bool bad_alloc : { false, true })
	    {
	      if (in_child ([=] {
		    distance_throws = !bad_alloc;
		    distance_throws_bad_alloc = bad_alloc;
		    call (a);
		  }) != 42)
		std::abort ();
	      if (in_child ([=] {
		    distance_throws = !bad_alloc;
		    distance_throws_bad_alloc = bad_alloc;
		    call_in_region (a);
		  }) != 42)
		std::abort ();
	    }
	}
      // The result of min_element, an iterator to the -1 in the middle.
      std::iota (v.begin (), v.end (), 0);
      v[n / 2] = -1;
      if (in_child ([] {
	    if (*std::min_element (ex::par, It (v.data ()), It (v.data () + v.size ())) != -1)
	      std::abort ();
	  }) != 1)
	std::abort ();
      if (in_child ([] {
	    moving_throws_at = v.data () + v.size () / 2;
	    (void) std::min_element (ex::par, It (v.data ()), It (v.data () + v.size ()));
	  }) != 42)
	std::abort ();
    }
  // On one thread a scan runs serially, and libstdc++'s own copy of the
  // output iterator after it would throw.
  if (omp_get_max_threads () >= 2)
    {
      if (in_child ([] {
	    std::vector<int> in (100000, 1), out (in.size ());
	    std::transform_inclusive_scan (ex::par, in.begin (), in.end (),
					   It (out.data ()),
					   [] (const OwningSum& x,
					       const OwningSum& y)
					   {
					     arm_on_calling_thread ();
					     return OwningSum (*x.value + *y.value);
					   },
					   [] (int x) { return OwningSum (x); },
					   OwningSum (0));
	  }) != 42)
	std::abort ();
      if (in_child ([] {
	    std::vector<int> in (100000, 1), out (in.size ());
	    std::exclusive_scan (ex::par, in.begin (), in.end (), It (out.data ()),
				 0.5, [] (double x, double y)
				 {
				   arm_on_calling_thread ();
				   return x + y;
				 });
	  }) != 42)
	std::abort ();
    }
  return 0;
}
