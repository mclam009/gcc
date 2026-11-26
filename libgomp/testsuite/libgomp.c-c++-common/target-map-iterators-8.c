/* { dg-do run } */

/* A deferred target task may run after the function that encountered the
   target construct has returned.  The expansion of a map with iterators is
   held in temporaries of that function (the iterator arrays, and the pointers
   that the compiler makes for an array base), so the task must have its own
   copies.  The mapped variables are file-scope: they are shared in the target
   task (OpenMP 5.2, 13.8).  */

#include <stdint.h>
#include <stdlib.h>

#define DIM 16

static int *x[DIM];
static int *y[DIM];

/* libgomp defers target enter data only with nowait and depend clauses, and
   only while a task that it depends on has not completed: launch_enter
   creates one first.  (Without a device a deferred data task does nothing
   with its maps, so only a device can show that the task needs the copies;
   here the copies are made for a data task.)  */

static void __attribute__ ((noinline))
launch (void)
{
#pragma omp target map(iterator(it = 0:DIM), tofrom: x[it][:1]) nowait depend(out: x)
  for (int i = 0; i < DIM; i++)
    x[i][0] += 100;
}

static void __attribute__ ((noinline))
launch_enter (void)
{
#pragma omp target nowait depend(out: y)
  ;
#pragma omp target enter data map(iterator(it = 0:DIM), to: y[it][:1]) nowait depend(inout: y)
}

/* Overwrites the stack where the frame of launch was.  */

static int __attribute__ ((noinline))
clobber (int depth)
{
  volatile uintptr_t junk[8 * DIM];
  for (int i = 0; i < 8 * DIM; i++)
    junk[i] = (uintptr_t) -1 / 3;
  return depth ? clobber (depth - 1) + (int) junk[1] : (int) junk[2];
}

int
main (void)
{
  for (int i = 0; i < DIM; i++)
    {
      x[i] = (int *) malloc (sizeof (int));
      *x[i] = i;
      y[i] = (int *) malloc (sizeof (int));
      *y[i] = -i;
    }

  launch ();
  clobber (4);
#pragma omp taskwait
  for (int i = 0; i < DIM; i++)
    if (*x[i] != i + 100)
      abort ();

  launch_enter ();
  clobber (4);
#pragma omp taskwait
#pragma omp target exit data map(iterator(it = 0:DIM), from: y[it][:1])
  for (int i = 0; i < DIM; i++)
    if (*y[i] != -i)
      abort ();

  for (int i = 0; i < DIM; i++)
    {
      free (x[i]);
      free (y[i]);
    }
  return 0;
}
