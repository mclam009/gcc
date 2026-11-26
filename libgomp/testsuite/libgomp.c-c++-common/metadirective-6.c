/* { dg-do run } */

/* A metadirective whose 'when' clauses can all be discarded at parse time
   executes its 'otherwise' directive.  */

#include <omp.h>
#include <stdlib.h>

#define N 64

int
main (void)
{
  int a[N], level = -1, i;

  #pragma omp metadirective when (implementation={vendor(nvidia)}: nothing) \
			    otherwise (parallel num_threads(2))
  {
    #pragma omp masked
    level = omp_get_level ();
  }
  if (level != 1)
    abort ();

  #pragma omp target map(from: a)
  {
    #pragma omp metadirective when (implementation={vendor(nvidia)}: teams) \
			      otherwise (teams)
    #pragma omp distribute
    for (i = 0; i < N; i++)
      a[i] = i;
  }
  for (i = 0; i < N; i++)
    if (a[i] != i)
      abort ();

  return 0;
}
