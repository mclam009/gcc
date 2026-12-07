/* { dg-do run } */

/* Map iterators over the elements of a variable-length array of pointers
   (target-map-iterators-7.c has an array of constant size).  The compiler
   passed the address of the array's pointer in place of the iterator array
   of its map, whose size marks a map with iterators: the host fallback, which
   expands the iterator arrays, crashed, and a device reads the address as an
   iterator array.  Also with an iterator that does not start at 0, in a
   parallel region, in a task and with nowait.  */

#include <omp.h>
#include <stdlib.h>

#define DIM 16

/* N is DIM: the bounds of an iterator must be constants.  */

static void __attribute__ ((noinline))
run (int n)
{
  int *x[n];

  for (int i = 0; i < n; i++)
    {
      x[i] = (int *) malloc (sizeof (int));
      *x[i] = i;
    }

#pragma omp target map(iterator(it = 0:DIM), tofrom: x[it][:1])
  for (int i = 0; i < n; i++)
    x[i][0] = -x[i][0];

  for (int i = 0; i < n; i++)
    if (*x[i] != -i)
      abort ();

#pragma omp target map(iterator(it = 2:DIM), tofrom: x[it][:1])
  for (int i = 2; i < n; i++)
    x[i][0] = 2 * x[i][0];

  for (int i = 0; i < n; i++)
    if (*x[i] != (i < 2 ? -i : -2 * i))
      abort ();

  /* Each iteration maps and writes its own pair of elements.  */
#pragma omp parallel for num_threads(2) shared(x)
  for (int t = 0; t < 4; t += 2)
#pragma omp target map(iterator(it = 0:2), tofrom: x[t + it][:1])
    {
      x[t][0] += 100;
      x[t + 1][0] += 100;
    }

#pragma omp task shared(x)
#pragma omp target map(iterator(it = 0:DIM), tofrom: x[it][:1])
  for (int i = 0; i < n; i++)
    x[i][0] += 1;
#pragma omp taskwait

#pragma omp target map(iterator(it = 0:DIM), tofrom: x[it][:1]) nowait
  for (int i = 0; i < n; i++)
    x[i][0] += 1;
#pragma omp taskwait

  for (int i = 0; i < n; i++)
    if (*x[i] != (i < 2 ? -i : -2 * i) + (i < 4 ? 100 : 0) + 2)
      abort ();

  for (int i = 0; i < n; i++)
    free (x[i]);
}

int
main (void)
{
  run (DIM);
  return 0;
}
