/* { dg-do run } */
/* { dg-require-effective-target offload_device_nonshared_as } */

/* A pointer iterator that two list items of a map clause share: each of its
   iterations is mapped.  The step of the iterator used to be converted to
   bytes for each of the list items, and only the first iteration was
   mapped.  */

#include <stdlib.h>

#define DIM1 8
#define DIM2 15

int
main (void)
{
  int *x[DIM1], *y[DIM1];
  int expected = 0, sum;

  for (int i = 0; i < DIM1; i++)
    {
      x[i] = (int *) malloc (DIM2 * sizeof (int));
      y[i] = (int *) malloc (DIM2 * sizeof (int));
      for (int j = 0; j < DIM2; j++)
	{
	  x[i][j] = i * DIM2 + j;
	  y[i][j] = 2 * (i * DIM2 + j);
	  if (i % 2 == 0)
	    expected += x[i][j] + y[i][j];
	}
    }

  #pragma omp target enter data map(to: x, y)
  #pragma omp target map(iterator(int **it = &x[0]:&x[DIM1]:2), \
			 to: x[it - x][ :DIM2], y[it - x][ :DIM2]) \
		     map(from: sum)
    {
      sum = 0;
      for (int i = 0; i < DIM1; i += 2)
	for (int j = 0; j < DIM2; j++)
	  sum += x[i][j] + y[i][j];
    }
  #pragma omp target exit data map(release: x, y)

  for (int i = 0; i < DIM1; i++)
    {
      free (x[i]);
      free (y[i]);
    }
  return sum != expected;
}
