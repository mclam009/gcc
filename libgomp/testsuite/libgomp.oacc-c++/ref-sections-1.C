/* { dg-do run } */

/* Array sections through a reference in several data clauses of a compute
   construct, which the C++ front end rejected ("appears more than once in
   data clauses") once OpenMP target constructs got that diagnostic.  */

#include <stdlib.h>

#define N 8

static void __attribute__((noinline))
parallel_array (int (&ra)[N])
{
#pragma acc parallel copyin(ra[0:2]) copyout(ra[4:2])
  {
    ra[4] = ra[0] + 1;
    ra[5] = ra[1] + 1;
  }
}

static void __attribute__((noinline))
parallel_pointer (int *&rp)
{
#pragma acc parallel copyin(rp[0:2]) copyout(rp[4:2])
  {
    rp[4] = rp[0] + 2;
    rp[5] = rp[1] + 2;
  }
}

static void __attribute__((noinline))
kernels_array (int (&ra)[N])
{
#pragma acc kernels copyin(ra[0:2]) copyout(ra[4:2])
  {
    ra[4] = ra[0] + 3;
    ra[5] = ra[1] + 3;
  }
}

static void __attribute__((noinline))
parallel_loop_array (int (&ra)[N])
{
#pragma acc parallel loop copyin(ra[0:2]) copyout(ra[4:2])
  for (int i = 0; i < 2; i++)
    ra[4 + i] = ra[i] + 4;
}

static void
check (const int *a, int add)
{
  for (int i = 0; i < N; i++)
    if (a[i] != (i < 2 ? i + 10 : i == 4 || i == 5 ? i + 6 + add : 0))
      abort ();
}

int
main ()
{
  int a[N] = { 10, 11 };
  int *p = a;

  parallel_array (a);
  check (a, 1);
  parallel_pointer (p);
  check (a, 2);
  kernels_array (a);
  check (a, 3);
  parallel_loop_array (a);
  check (a, 4);
  return 0;
}
