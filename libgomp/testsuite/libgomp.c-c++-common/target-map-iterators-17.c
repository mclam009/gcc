/* { dg-do run } */

/* The firstprivate pointer (or array) of a list item with iterators, such as
   p in 'map (iterator (it = 0:N), tofrom: p[it])': the region computes it
   from the address of the first map that the iterators expand to (in the
   host fallback and on a device) and the bias of the pointer, which was that
   of the last iteration, so that the region's pointer was off by the
   difference (and the host fallback wrote before the array).  Also for a
   reference to an array or to a pointer in C++, two iterators and a negative
   step.  A device can reach several sections through one pointer only if
   they are in one mapping, so the arrays are mapped as a whole before.  */

#include <stdlib.h>

#define N 8

int ga[N][N];

static void
check (const int *buf, int n, const int *expect)
{
  for (int i = 0; i < n; i++)
    if (buf[i] != expect[i])
      abort ();
}

int
main (void)
{
  int *buf = (int *) calloc (3 * N, sizeof (int));
  int *p = buf + N;
  int a[N][N], e[3 * N];

  for (int i = 0; i < N; i++)
    for (int j = 0; j < N; j++)
      a[i][j] = ga[i][j] = 0;

#pragma omp target enter data map(to: p[0:N], a, ga)

  /* An element in each iteration.  */
#pragma omp target map(iterator(it = 0:N), tofrom: p[it])
  for (int i = 0; i < N; i++)
    p[i] = i + 1;
#pragma omp target update from(p[0:N])
  for (int i = 0; i < 3 * N; i++)
    e[i] = (i >= N && i < 2 * N) ? i - N + 1 : 0;
  check (buf, 3 * N, e);

  /* Sections of two elements, from the third one on.  */
#pragma omp target map(iterator(it = 1:N / 2), tofrom: p[2 * it:2])
  for (int i = 2; i < N; i++)
    p[i] = 10 * i;
#pragma omp target update from(p[0:N])
  for (int i = 2; i < N; i++)
    e[N + i] = 10 * i;
  check (buf, 3 * N, e);

  /* Rows of two-dimensional arrays, a local and a global one.  */
#pragma omp target map(iterator(it = 0:N), tofrom: a[it][0:2])
  for (int i = 0; i < N; i++)
    a[i][1] = i + 100;
#pragma omp target map(iterator(it = 2:N), tofrom: ga[it])
  for (int i = 0; i < N; i++)
    ga[i][i] = i + 200;
#pragma omp target update from(a, ga)
  for (int i = 0; i < N; i++)
    for (int j = 0; j < N; j++)
      if (a[i][j] != (j == 1 ? i + 100 : 0)
	  || ga[i][j] != (i == j ? i + 200 : 0))
	abort ();

#ifdef __cplusplus
  /* A reference to an array: a firstprivate reference.  */
  int (&r)[N][N] = a;
#pragma omp target map(iterator(it = 1:N), tofrom: r[it][0:1])
  for (int i = 0; i < N; i++)
    r[i][0] = i + 300;
#pragma omp target update from(a)
  for (int i = 0; i < N; i++)
    if (a[i][0] != i + 300)
      abort ();

  /* A reference to a pointer: a firstprivate reference too.  */
  int *&rp = p;
#pragma omp target map(iterator(it = 1:N), tofrom: rp[it])
  for (int i = 1; i < N; i++)
    rp[i] = i + 400;
#pragma omp target update from(p[0:N])
  for (int i = 1; i < N; i++)
    e[N + i] = i + 400;
  check (buf, 3 * N, e);
#endif

  /* Two iterators, both of which the bias uses.  */
#pragma omp target map(iterator(i = 1:2, j = 1:N / 2), tofrom: p[i * (N / 2) + j])
  for (int i = 5; i < N; i++)
    p[i] = i + 500;
#pragma omp target update from(p[0:N])
  for (int i = 5; i < N; i++)
    e[N + i] = i + 500;
  check (buf, 3 * N, e);

  /* A negative step: the first iteration is the last element.  */
#pragma omp target map(iterator(it = N - 1:0:-1), tofrom: p[it])
  for (int i = 1; i < N; i++)
    p[i] = i + 600;
#pragma omp target update from(p[0:N])
  for (int i = 1; i < N; i++)
    e[N + i] = i + 600;
  check (buf, 3 * N, e);

#pragma omp target exit data map(release: p[0:N], a, ga)
  free (buf);
  return 0;
}
