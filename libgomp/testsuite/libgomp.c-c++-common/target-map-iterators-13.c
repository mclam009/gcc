/* { dg-do run } */

/* The size of the attach or pointer entry of a map is the bias of the
   pointer, the distance from where the pointer points to the array section.
   A bias of -1 is SIZE_MAX, the size that marks a map with iterators, whose
   host address is its iterator array: such a map without iterators was taken
   for one, and the pointer for the iterator array, by a deferred target task
   (which crashed when it copied it) and by a device (when it expanded it).  */

#include <stdlib.h>

struct S { char *p; };

static struct S s;
static char buf[8];

static int __attribute__ ((noipa))
minus_one (void)
{
  return -1;
}

static void
check (int k)
{
  for (int i = 0; i < 8; i++)
    if (buf[i] != (i < 4 ? i + k : i))
      abort ();
}

int
main (void)
{
  int lo = minus_one ();

  for (int i = 0; i < 8; i++)
    buf[i] = i;
  s.p = buf + 1;

  /* A constant bias of -1.  */
#pragma omp target map(tofrom: s.p[-1:4])
  for (int i = -1; i < 3; i++)
    s.p[i] += 1;
  check (1);

#pragma omp target map(tofrom: s.p[-1:4]) nowait
  for (int i = -1; i < 3; i++)
    s.p[i] += 1;
#pragma omp taskwait
  check (2);

  /* A bias of -1 that is known only at run time.  */
#pragma omp target map(tofrom: s.p[lo:4])
  for (int i = lo; i < lo + 4; i++)
    s.p[i] += 1;
  check (3);

#pragma omp target map(tofrom: s.p[lo:4]) nowait
  for (int i = lo; i < lo + 4; i++)
    s.p[i] += 1;
#pragma omp taskwait
  check (4);

  if (s.p != buf + 1)
    abort ();
  return 0;
}
