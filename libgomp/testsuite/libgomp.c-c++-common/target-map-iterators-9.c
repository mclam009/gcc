/* { dg-do run } */

/* Map iterators in target constructs that run on the host (there may be no
   offload device): with if(0), on the initial device, deferred with depend
   clauses, with several maps and several iterators in one construct, with a
   zero-trip iterator, a two-dimensional iterator and struct members.  The
   host fallback used to receive the iterator arrays in place of the mapped
   variables.  */

#include <omp.h>
#include <stdlib.h>

#define DIM 8

struct S { int v; int pad; };

int *x[DIM];
int *y[DIM];
struct S st[DIM];

static void
check_x (int k)
{
  for (int i = 0; i < DIM; i++)
    if (*x[i] != i + k)
      abort ();
}

int
main (void)
{
  int s = 1, t = 2;

  for (int i = 0; i < DIM; i++)
    {
      x[i] = (int *) malloc (sizeof (int));
      *x[i] = i;
      y[i] = (int *) malloc (sizeof (int));
      *y[i] = 100 + i;
      st[i].v = i;
      st[i].pad = -1;
    }

  /* if(0): the host fallback of GOMP_target_ext.  */
#pragma omp target if(0) map(iterator(it = 0:DIM), tofrom: x[it][:1])
  for (int i = 0; i < DIM; i++)
    x[i][0] += 1;
  check_x (1);

  /* The initial device.  */
#pragma omp target device(omp_initial_device) map(iterator(it = 0:DIM), tofrom: x[it][:1])
  for (int i = 0; i < DIM; i++)
    x[i][0] += 1;
  check_x (2);

  /* Other maps before and after the maps with iterators, two iterators.  */
#pragma omp target map(tofrom: s) map(iterator(i = 0:DIM), tofrom: x[i][:1]) \
		   map(iterator(j = 0:DIM), to: y[j][:1]) map(tofrom: t)
  {
    s += 10;
    t += 20;
    for (int k = 0; k < DIM; k++)
      x[k][0] += y[k][0];
  }
  if (s != 11 || t != 22)
    abort ();
  for (int i = 0; i < DIM; i++)
    if (*x[i] != i + 2 + 100 + i)
      abort ();
  for (int i = 0; i < DIM; i++)
    *x[i] = i;

  /* A zero-trip iterator (its size must be a constant here): nothing is
     mapped, the region still runs.  */
#pragma omp target map(iterator(i = 0:0), tofrom: x[i][:1]) map(tofrom: s) /* { dg-warning "iteration count is zero" } */
  s = 42;
  if (s != 42)
    abort ();

  /* A two-dimensional iterator.  */
#pragma omp target map(iterator(i = 0:2, j = 0:DIM / 2), tofrom: x[i * (DIM / 2) + j][:1])
  for (int k = 0; k < DIM; k++)
    x[k][0] += 5;
  check_x (5);

  /* Members of an array of structures.  */
#pragma omp target map(iterator(it = 0:DIM), tofrom: st[it].v)
  for (int i = 0; i < DIM; i++)
    st[i].v += 7;
  for (int i = 0; i < DIM; i++)
    if (st[i].v != i + 7 || st[i].pad != -1)
      abort ();

  /* Combined constructs have other outlined functions.  */
#pragma omp target teams distribute parallel for map(iterator(it = 0:DIM), tofrom: x[it][:1])
  for (int i = 0; i < DIM; i++)
    x[i][0] += 1;
  check_x (6);

  /* Dependences without nowait: wait first, then the fallback.  */
#pragma omp target depend(inout: x) map(iterator(it = 0:DIM), tofrom: x[it][:1])
  for (int i = 0; i < DIM; i++)
    x[i][0] += 1;
  check_x (7);

  /* Deferred target tasks that fall back to the host.  */
#pragma omp target nowait depend(out: x) map(iterator(it = 0:DIM), tofrom: x[it][:1])
  for (int i = 0; i < DIM; i++)
    x[i][0] += 1;
#pragma omp target nowait depend(inout: x) map(iterator(it = 0:DIM), tofrom: x[it][:1])
  for (int i = 0; i < DIM; i++)
    x[i][0] *= 2;
#pragma omp target nowait depend(in: x) map(iterator(it = 0:DIM), to: x[it][:1]) map(from: s)
  s = *x[3];
#pragma omp taskwait
  if (s != (3 + 8) * 2)
    abort ();
  for (int i = 0; i < DIM; i++)
    if (*x[i] != (i + 8) * 2)
      abort ();

  for (int i = 0; i < DIM; i++)
    {
      free (x[i]);
      free (y[i]);
    }
  return 0;
}
