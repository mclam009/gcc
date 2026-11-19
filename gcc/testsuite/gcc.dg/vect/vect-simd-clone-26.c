/* { dg-require-effective-target vect_simd_clones } */
/* { dg-additional-options "-fopenmp-simd" } */
/* { dg-additional-options "-mavx2" { target avx2_runtime } } */

/* The linear arguments of simd clone calls in a vectorized epilogue start at
   the epilogue's first iteration (see vect-simd-clone-25.c): argument types
   of other widths and signedness than int, a step that is not 1 or 2, a
   negative step, a uniform argument next to the linear one, a wider argument
   than the parameter, and a pointer to double.  Every call is in a loop of its
   own: with several in one loop the vectorizer may not make an epilogue.  The
   long argument of f_long is an int converted to long: written as 2L * i, the
   multiplication becomes a widening one, which the vectorizer does not take
   for a linear argument in the loop of four lanes, and with only two lanes
   there is no vectorized epilogue on aarch64.  */

#include "tree-vect.h"

#define N 48

#pragma omp declare simd linear(s:3) notinbranch
__attribute__((noinline)) int
f_short (short s)
{
  return s;
}

#pragma omp declare simd linear(u) notinbranch
__attribute__((noinline)) int
f_uns (unsigned u)
{
  return (int) u;
}

#pragma omp declare simd linear(l:2) notinbranch
__attribute__((noinline)) long
f_long (long l)
{
  return l;
}

#pragma omp declare simd linear(i:-1) notinbranch
__attribute__((noinline)) int
f_neg (int i)
{
  return i;
}

#pragma omp declare simd linear(i) uniform(base) notinbranch
__attribute__((noinline)) int
f_uni (int i, int base)
{
  return i + base;
}

#pragma omp declare simd linear(i) notinbranch
__attribute__((noinline)) long
f_ll (long long i)
{
  return (long) i;
}

#pragma omp declare simd linear(p) notinbranch
__attribute__((noinline)) double
f_dptr (double *p)
{
  return *p;
}

int r[N + 8];
long rl[N + 8];
double dv[N + 8], dr[N + 8];

#define LOOP(NAME, ARRAY, EXPR, EXPECT)					\
__attribute__((noinline)) int						\
run_##NAME (int lo, int hi)						\
{									\
  _Pragma ("GCC novector")						\
  for (int i = lo; i < hi; i++)						\
    ARRAY[i] = -77;							\
  _Pragma ("omp simd")							\
  for (int i = lo; i < hi; i++)						\
    ARRAY[i] = EXPR;							\
  _Pragma ("GCC novector")						\
  for (int i = lo; i < hi; i++)						\
    if (ARRAY[i] != (EXPECT))						\
      return 1;								\
  return 0;								\
}

LOOP (short_, r, f_short (3 * i), 3 * i)
LOOP (uns, r, f_uns (i), i)
LOOP (long_, rl, f_long ((long) (2 * i)), 2L * i)
LOOP (neg, r, f_neg (-i), -i)
LOOP (uni, r, f_uni (i, 100), i + 100)
LOOP (ll, rl, f_ll (i), i)
LOOP (dptr, dr, f_dptr (&dv[i]), 5.0 * i)

int
main ()
{
  check_vect ();

#pragma GCC novector
  for (int i = 0; i < N + 8; i++)
    dv[i] = 5.0 * i;

  for (int lo = 0; lo < 7; lo += 3)
    for (int hi = lo + 1; hi <= lo + N; hi++)
      if (run_short_ (lo, hi) || run_uns (lo, hi) || run_long_ (lo, hi)
	  || run_neg (lo, hi) || run_uni (lo, hi) || run_ll (lo, hi)
	  || run_dptr (lo, hi))
	abort ();
  return 0;
}

/* Every loop has a vectorized epilogue, which calls the clone with the
   advanced base; a loop that loses it no longer tests anything.  */
/* { dg-final { scan-tree-dump-times "LOOP EPILOGUE VECTORIZED" 7 "vect" { target { aarch64*-*-* && { ! aarch64_sve } } } } } */
