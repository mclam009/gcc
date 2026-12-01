/* { dg-do run } */

/* A map with iterators has one entry in the target variables table, also when
   its iterator has no iterations: a device must keep the entry (the region
   gets NULL there), or the entries after it are out of place and the region
   reads the wrong variables.  */

#include <stdlib.h>

#define DIM 8

int *x[DIM];

int
main (void)
{
  int s = 0, t = 0;

  for (int i = 0; i < DIM; i++)
    {
      x[i] = (int *) malloc (sizeof (int));
      *x[i] = i;
    }

#pragma omp target map(tofrom: s) map(iterator(i = 0:0), tofrom: x[i][:1]) map(tofrom: t) /* { dg-warning "iteration count is zero" } */
  {
    s = 1;
    t = 2;
  }
  if (s != 1 || t != 2)
    abort ();

#pragma omp target map(tofrom: s) map(iterator(i = 0:0), tofrom: x[i][:1]) map(tofrom: t) nowait /* { dg-warning "iteration count is zero" } */
  {
    s += 10;
    t += 20;
  }
#pragma omp taskwait
  if (s != 11 || t != 22)
    abort ();

  for (int i = 0; i < DIM; i++)
    if (*x[i] != i)
      abort ();
  for (int i = 0; i < DIM; i++)
    free (x[i]);
  return 0;
}
