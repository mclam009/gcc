/* { dg-do run } */

/* A map of an array section through an element of an array of pointers,
   x[2][:1], has a GOMP_MAP_POINTER entry for the array, whose host address is
   that of a temporary of the encountering function that holds the address of
   the array.  A deferred target task may run after that function has returned,
   so it must have its own copy of the temporary, which it gets as for a map
   with iterators (target-map-iterators-8.c).  The mapped variables are
   file-scope: they are shared in the target task (OpenMP 5.2, 13.8).  */

#include <stdint.h>
#include <stdlib.h>

#define DIM 16

static int *x[DIM];

static void __attribute__ ((noinline))
launch (void)
{
#pragma omp target map(tofrom: x[2][:1]) nowait
  x[2][0] += 100;
}

static void __attribute__ ((noinline))
launch_depend (void)
{
#pragma omp target map(tofrom: x[5][:1]) nowait depend(out: x)
  x[5][0] += 200;
#pragma omp target map(tofrom: x[5][:1]) nowait depend(inout: x)
  x[5][0] *= 2;
}

/* Overwrites the stack where the frames of the launch functions were.  */

static int __attribute__ ((noinline))
clobber (int depth)
{
  volatile uintptr_t junk[8 * DIM];
  for (int i = 0; i < 8 * DIM; i++)
    junk[i] = (uintptr_t) -1 / 3;
  return depth ? clobber (depth - 1) + (int) junk[1] : (int) junk[2];
}

static void
check (int k2, int k5)
{
  for (int i = 0; i < DIM; i++)
    if (*x[i] != (i == 2 ? k2 : i == 5 ? k5 : i))
      abort ();
}

int
main (void)
{
  for (int i = 0; i < DIM; i++)
    {
      x[i] = (int *) malloc (sizeof (int));
      *x[i] = i;
    }

  /* Without nowait, as before.  */
#pragma omp target map(tofrom: x[2][:1])
  x[2][0] += 1;
  check (3, 5);

  launch ();
  clobber (4);
#pragma omp taskwait
  check (103, 5);

  launch_depend ();
  clobber (4);
#pragma omp taskwait
  check (103, 410);

  for (int i = 0; i < DIM; i++)
    free (x[i]);
  return 0;
}
