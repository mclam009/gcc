/* { dg-do run } */

/* A map with iterators whose iterator has no iterations maps nothing, but the
   region may still use the variable of its list item: an array of pointers
   (x[it][:1]), a pointer (p[it], p[2 * it:2]), an array (a[it][0:2], a[it],
   a variable-length array too) or, in C++, a reference to an array or to a
   pointer, which the region reaches through a pointer or reference that a
   map of its own assigns.  The region got a null pointer for the array of
   pointers (and crashed in the host fallback) and a wrong address for the
   others, also for an array whose pointer uses only some of the iterators
   of the section (a[i][0:j] where j has no iterations).  The array of
   pointers is mapped before (the region reaches it through its device
   copy); the region only compares the addresses of the others, which
   nothing maps.  */

#include <stdint.h>
#include <stdlib.h>

#define DIM 4

int *gx[DIM];
int ga[DIM][DIM];

int
main (void)
{
  int *x[DIM], a[DIM][DIM], *p = (int *) malloc (DIM * DIM * sizeof (int));
  uintptr_t x1, gx1, hp = (uintptr_t) p, ha = (uintptr_t) &a;
  uintptr_t hga = (uintptr_t) &ga;
  int s;

  for (int i = 0; i < DIM; i++)
    {
      x[i] = (int *) malloc (sizeof (int));
      gx[i] = (int *) malloc (sizeof (int));
      for (int j = 0; j < DIM; j++)
	a[i][j] = p[i * DIM + j] = ga[i][j] = 0;
    }
  x1 = (uintptr_t) x[1];
  gx1 = (uintptr_t) gx[1];

#pragma omp target enter data map(to: x, gx)

  s = 0;
#pragma omp target map(iterator(it = 0:0), tofrom: x[it][:1]) map(tofrom: s) /* { dg-warning "iteration count is zero" } */
  s = ((uintptr_t) x[1] == x1);
  if (s != 1)
    abort ();

  s = 0;
#pragma omp target map(iterator(it = 0:0), tofrom: gx[it][:1]) map(tofrom: s) /* { dg-warning "iteration count is zero" } */
  s = ((uintptr_t) gx[1] == gx1);
  if (s != 1)
    abort ();

  s = 0;
#pragma omp target map(iterator(it = 0:0), to: x[it][:1]) map(iterator(it = 0:0), from: x[it][1:1]) map(tofrom: s) /* { dg-warning "iteration count is zero" } */
  s = ((uintptr_t) x[1] == x1);
  if (s != 1)
    abort ();

  s = 0;
#pragma omp target map(iterator(it = 0:0), tofrom: x[it][:1]) map(tofrom: s) nowait /* { dg-warning "iteration count is zero" } */
  s = ((uintptr_t) x[1] == x1);
#pragma omp taskwait
  if (s != 1)
    abort ();

  s = 0;
#pragma omp target map(iterator(it = 0:0), tofrom: p[it]) map(tofrom: s) /* { dg-warning "iteration count is zero" } */
  s = ((uintptr_t) p == hp);
  if (s != 1)
    abort ();

  s = 0;
#pragma omp target map(iterator(it = 0:0), tofrom: p[2 * it:2]) map(tofrom: s) /* { dg-warning "iteration count is zero" } */
  s = ((uintptr_t) p == hp);
  if (s != 1)
    abort ();

  s = 0;
#pragma omp target map(iterator(it = 0:0), tofrom: a[it][0:2]) map(tofrom: s) /* { dg-warning "iteration count is zero" } */
  s = ((uintptr_t) &a == ha);
  if (s != 1)
    abort ();

  s = 0;
#pragma omp target map(iterator(it = 0:0), tofrom: a[it]) map(tofrom: s) /* { dg-warning "iteration count is zero" } */
  s = ((uintptr_t) &a[0] == ha);
  if (s != 1)
    abort ();

  s = 0;
#pragma omp target map(iterator(it = 1:1), tofrom: ga[it][0:2]) map(tofrom: s) /* { dg-warning "iteration count is zero" } */
  s = ((uintptr_t) &ga == hga);
  if (s != 1)
    abort ();

  /* The pointer of the array uses i, which has iterations, not j.  */
  s = 0;
#pragma omp target map(iterator(i = 0:2, j = 0:0), tofrom: a[i][0:j]) map(tofrom: s) /* { dg-warning "iteration count is zero" } */
  s = ((uintptr_t) &a == ha);
  if (s != 1)
    abort ();

  {
    int n = DIM;
    int v[n][DIM];
    uintptr_t hv = (uintptr_t) &v;

    s = 0;
#pragma omp target map(iterator(it = 0:0), tofrom: v[it][0:2]) map(tofrom: s) /* { dg-warning "iteration count is zero" } */
    s = ((uintptr_t) &v == hv);
    if (s != 1)
      abort ();
  }

#ifdef __cplusplus
  /* The tests in C would not see the warnings that these give.  */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wopenmp"
  int (&ra)[DIM][DIM] = a;
  int *&rp = p;

  s = 0;
#pragma omp target map(iterator(it = 0:0), tofrom: ra[it][0:2]) map(tofrom: s)
  s = ((uintptr_t) &ra == ha);
  if (s != 1)
    abort ();

  s = 0;
#pragma omp target map(iterator(it = 0:0), tofrom: rp[it]) map(tofrom: s)
  s = ((uintptr_t) rp == hp);
  if (s != 1)
    abort ();
#pragma GCC diagnostic pop
#endif

#pragma omp target exit data map(release: x, gx)

  for (int i = 0; i < DIM; i++)
    {
      free (x[i]);
      free (gx[i]);
    }
  free (p);
  return 0;
}
