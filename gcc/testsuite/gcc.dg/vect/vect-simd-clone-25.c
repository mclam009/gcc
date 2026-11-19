/* { dg-require-effective-target vect_simd_clones } */
/* { dg-additional-options "-fopenmp-simd" } */
/* { dg-additional-options "-mavx2" { target avx2_runtime } } */

/* The linear arguments of simd clone calls in a vectorized epilogue
   must start at the epilogue's first iteration, not at the initial
   value of the loop.  */

#include "tree-vect.h"

#define N 64

#pragma omp declare simd linear(i) notinbranch
__attribute__((noinline)) int
f1 (int i)
{
  return i;
}

#pragma omp declare simd linear(i:2) notinbranch
__attribute__((noinline)) int
f2 (int i)
{
  return i;
}

#pragma omp declare simd linear(p) notinbranch
__attribute__((noinline)) int
f3 (int *p)
{
  return *p;
}

int a[N + 7], b[N + 7], c[N + 7], d[N + 7], e[N + 7];

__attribute__((noinline)) void
foo (int lo, int hi)
{
#pragma omp simd
  for (int i = lo; i < hi; i++)
    {
      a[i] = f1 (i);
      b[i] = f2 (2 * i);
      c[i] = f3 (&e[i]);
    }
}

int
main ()
{
  check_vect ();

#pragma GCC novector
  for (int i = 0; i < N + 7; i++)
    e[i] = 3 * i + 1;

  for (int lo = 0; lo < 7; lo += 3)
    for (int hi = lo + 1; hi <= lo + N; hi++)
      {
#pragma GCC novector
	for (int i = 0; i < N + 7; i++)
	  a[i] = b[i] = c[i] = -1;
	foo (lo, hi);
#pragma GCC novector
	for (int i = lo; i < hi; i++)
	  if (a[i] != i || b[i] != 2 * i || c[i] != 3 * i + 1)
	    abort ();
      }
  return 0;
}

/* { dg-final { scan-tree-dump-times "LOOP EPILOGUE VECTORIZED" 1 "vect" { target { aarch64*-*-* && { ! aarch64_sve } } } } } */
