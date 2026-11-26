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

// The OpenMP backend of the parallel algorithms and exceptions: an exception
// that leaves an element access function of a parallel algorithm ends the
// program with std::terminate ([algorithms.parallel.exceptions]) whether the
// function ran in a region of the call's own, in a task of a user's region,
// serially (one element), or in a reduction or a sort; std::bad_alloc from an
// element access function is no exception to that.  A failure of the
// algorithm's own allocation, on the other hand, reaches the caller as
// std::bad_alloc (or the algorithm does without the memory).  Each case runs in
// a child process, as terminating ends it; the parent never runs OpenMP, so
// that the children start with no thread pool.  The child's terminate handler
// exits with status 42, an exception that reached the caller makes it exit
// with status 43, and one that completed, with status 1.

#include <algorithm>
#include <cstdlib>
#include <csignal>
#include <exception>
#include <execution>
#include <new>
#include <numeric>
#include <stdexcept>
#include <vector>
#include <sys/wait.h>
#include <unistd.h>

namespace ex = std::execution;

static const std::size_t n = std::size_t(1) << 20;

// Allocations of 4096 bytes or more fail while this is set.
static volatile bool fail_big_allocations = false;

void*
operator new (std::size_t size)
{
  if (fail_big_allocations && size >= 4096)
    throw std::bad_alloc ();
  if (void* p = std::malloc (size ? size : 1))
    return p;
  throw std::bad_alloc ();
}

void*
operator new (std::size_t size, const std::nothrow_t&) noexcept
{
  if (fail_big_allocations && size >= 4096)
    return nullptr;
  return std::malloc (size ? size : 1);
}

void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
void operator delete (void* p, const std::nothrow_t&) noexcept { std::free (p); }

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
      catch (const std::bad_alloc&)
	{
	  _exit (43);
	}
      catch (...)
	{
	  _exit (44);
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

#define EXPECT(what, expected)						\
  do {									\
    int st = in_child ([&] { what; });					\
    if (st != (expected))						\
      std::abort ();							\
  } while (0)

static std::vector<int> v (n);
static const int bad = n / 2 + 17;

// In a task of a user's region.  (A pragma cannot be in the argument of a
// macro: it would apply to the parent.)
static void
in_user_region ()
{
#pragma omp parallel num_threads(4)
#pragma omp single
  std::for_each (ex::par, v.begin (), v.end (), [] (int& x)
		 { if (x == bad) throw std::runtime_error ("x"); });
}

static void
in_nested_call ()
{
  std::for_each (ex::par, v.begin (), v.begin () + 1000, [] (int& x)
    {
      std::for_each (ex::par, v.begin (), v.end (), [&] (int& y)
	{ if (x == 500 && y == bad) throw std::runtime_error ("x"); });
    });
}

// The algorithms' own memory fails: a scan keeps sums of its tiles, a stable
// sort and a partition keep copies.
static void
no_memory ()
{
  std::vector<long> out (n);
  fail_big_allocations = true;
  std::inclusive_scan (ex::par, v.begin (), v.end (), out.begin (), std::plus<long> (), 0L);
  std::stable_sort (ex::par, v.begin (), v.end (), std::greater<int> ());
  std::stable_partition (ex::par, v.begin (), v.end (), [] (int x) { return x % 2 == 0; });
  fail_big_allocations = false;
}

int
main ()
{
  std::iota (v.begin (), v.end (), 0);

  // A region of the call's own.
  EXPECT (std::for_each (ex::par, v.begin (), v.end (), [] (int& x)
			 { if (x == bad) throw std::runtime_error ("x"); }), 42);
  EXPECT (std::transform_reduce (ex::par, v.begin (), v.end (), 0L, std::plus<long> (), [] (int x) -> long
			 { if (x == bad) throw std::runtime_error ("x"); return x; }), 42);
  EXPECT (std::sort (ex::par, v.begin (), v.end (), [] (int a, int b)
			 { if (a == bad) throw std::runtime_error ("x"); return a > b; }), 42);
  EXPECT (std::find_if (ex::par, v.begin (), v.end (), [] (int x)
			 { if (x == bad) throw std::runtime_error ("x"); return false; }), 42);
  EXPECT (std::for_each (ex::par_unseq, v.begin (), v.end (), [] (int& x)
			 { if (x == bad) throw 5; }), 42);
  EXPECT (std::for_each (ex::par, v.begin (), v.end (), [] (int& x)
			 { if (x == bad) throw std::bad_alloc (); }), 42);

  // Tasks of a user's region, and the call in the element access function of
  // another.
  EXPECT (in_user_region (), 42);
  EXPECT (in_nested_call (), 42);

  // One element: runs serially on the calling thread.
  EXPECT (std::for_each (ex::par, v.begin (), v.begin () + 1, [] (int&) { throw std::runtime_error ("x"); }), 42);
  EXPECT (std::for_each (ex::par, v.begin (), v.begin () + 1, [] (int&) { throw std::bad_alloc (); }), 42);

  // The algorithms' own allocations: the exception reaches the caller or the
  // algorithm does without, but the program does not end.
  {
    int st = in_child ([] { no_memory (); });
    if (st != 43 && st != 1)
      std::abort ();
  }

  // No exception: the child gets to its end.
  EXPECT (std::for_each (ex::par, v.begin (), v.end (), [] (int&) {}), 1);
  return 0;
}
