/* { dg-do run } */

/* Map iterators over the elements that a pointer points to in data
   constructs, and over those of a declare target pointer in a target region:
   the compiler makes an attach (or detach) map of the pointer with the
   iterators of the list item, and passed the address of the pointer in place
   of its iterator array, whose size marks a map with iterators.  A deferred
   'target enter data' or 'target exit data', whose target task copies the
   iterator arrays, crashed on it, and a device reads the address as an
   iterator array.  The storage is mapped whole first, so that the regions
   can reach all of it through one pointer on a device too.  */

#include <stdlib.h>

#define DIM 16

int *p;
int *q;
#pragma omp declare target(q)

int
main (void)
{
  p = (int *) malloc (DIM * sizeof (int));
  for (int i = 0; i < DIM; i++)
    p[i] = i;

#pragma omp target enter data map(to: p[0:DIM])

  /* libgomp defers a data construct with nowait only while a task that it
     depends on has not completed.  */
#pragma omp target nowait depend(out: p)
  ;
#pragma omp target enter data map(iterator(it = 0:DIM), to: p[it]) \
			      nowait depend(inout: p)
#pragma omp target map(tofrom: p[0:DIM]) nowait depend(inout: p)
  for (int i = 0; i < DIM; i++)
    p[i] *= 2;
#pragma omp target exit data map(iterator(it = 0:DIM), release: p[it]) \
			     nowait depend(inout: p)
#pragma omp taskwait

  q = p;
#pragma omp target update to(q)
#pragma omp target map(iterator(it = 0:DIM), tofrom: q[it])
  for (int i = 0; i < DIM; i++)
    q[i] += 1;

#pragma omp target exit data map(from: p[0:DIM])

  for (int i = 0; i < DIM; i++)
    if (p[i] != 2 * i + 1)
      abort ();

  free (p);
  return 0;
}
