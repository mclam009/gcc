/* { dg-do run } */

/* Map iterators over the elements of an array of pointers, which must also
   work when the region runs on the host: the host fallback used to receive
   the iterator arrays in place of the mapped variables.  */

#include <stdlib.h>

#define DIM 16

int
main (void)
{
  int *x[DIM];

  for (int i = 0; i < DIM; i++)
    {
      x[i] = (int *) malloc (sizeof (int));
      *x[i] = i;
    }

#pragma omp target map(iterator(it = 0:DIM), tofrom: x[it][:1])
  for (int i = 0; i < DIM; i++)
    x[i][0] = -x[i][0];

  for (int i = 0; i < DIM; i++)
    if (*x[i] != -i)
      abort ();

#pragma omp target map(iterator(it = 0:DIM), tofrom: x[it][:1]) map(to: x)
  for (int i = 0; i < DIM; i++)
    x[i][0] = 2 * x[i][0];

  for (int i = 0; i < DIM; i++)
    if (*x[i] != -2 * i)
      abort ();

#pragma omp target map(iterator(it = 0:DIM), tofrom: x[it][:1]) nowait
  for (int i = 0; i < DIM; i++)
    x[i][0] = x[i][0] + 1;
#pragma omp taskwait

  for (int i = 0; i < DIM; i++)
    if (*x[i] != 1 - 2 * i)
      abort ();

  for (int i = 0; i < DIM; i++)
    free (x[i]);
  return 0;
}
