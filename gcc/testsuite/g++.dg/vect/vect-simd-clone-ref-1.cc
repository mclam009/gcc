// { dg-require-effective-target vect_simd_clones }
// { dg-additional-options "-fopenmp-simd" }
// { dg-additional-options "-mavx2" { target avx2_runtime } }

// The linear reference arguments of simd clone calls in a vectorized
// epilogue start at the epilogue's first iteration, as the linear value
// arguments do (gcc.dg/vect/vect-simd-clone-25.c): a reference with the
// default and with another step, and a double reference.  Every call is in a
// loop of its own, as the vectorizer may not make an epilogue for several.
// The reference that walks backwards (f_refn) is not vectorized: the
// vectorizer takes the address it passes for an induction with a step of
// sizetype, which does not fit a signed step when it is negative, so the
// argument is not linear and no clone fits.  It checks the scalar loop only.

#include "../../gcc.dg/vect/tree-vect.h"

#define N 48

#pragma omp declare simd linear(x: ref) notinbranch
__attribute__((noinline)) int
f_ref (int &x)
{
  return x;
}

#pragma omp declare simd linear(x: ref, step(2)) notinbranch
__attribute__((noinline)) int
f_ref2 (int &x)
{
  return x;
}

#pragma omp declare simd linear(x: ref, step(-1)) notinbranch
__attribute__((noinline)) int
f_refn (int &x)
{
  return x;
}

#pragma omp declare simd linear(x: ref) notinbranch
__attribute__((noinline)) double
f_refd (double &x)
{
  return x;
}

int r[N + 8], src[2 * N + 16], rev[N + 8];
double dr[N + 8], dsrc[N + 8];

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

LOOP (ref, r, f_ref (src[i]), 4 * i)
LOOP (ref2, r, f_ref2 (src[2 * i]), 8 * i)
LOOP (refn, r, f_refn (rev[N + 7 - i]), 4 * (N + 7 - i))
LOOP (refd, dr, f_refd (dsrc[i]), 3.0 * i)

int
main ()
{
  check_vect ();

#pragma GCC novector
  for (int i = 0; i < 2 * N + 16; i++)
    src[i] = 4 * i;
#pragma GCC novector
  for (int i = 0; i < N + 8; i++)
    {
      rev[i] = 4 * i;
      dsrc[i] = 3.0 * i;
    }

  for (int lo = 0; lo < 7; lo += 3)
    for (int hi = lo + 1; hi <= lo + N; hi++)
      if (run_ref (lo, hi) || run_ref2 (lo, hi) || run_refn (lo, hi)
	  || run_refd (lo, hi))
	abort ();
  return 0;
}

// The loops of f_ref, f_ref2 and f_refd have a vectorized epilogue.
// { dg-final { scan-tree-dump-times "LOOP EPILOGUE VECTORIZED" 3 "vect" { target { aarch64*-*-* && { ! aarch64_sve } } } } }
