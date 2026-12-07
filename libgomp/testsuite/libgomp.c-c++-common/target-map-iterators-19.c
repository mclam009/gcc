/* { dg-do run } */

/* Maps with iterators on target constructs in parallel and task regions and
   in a worksharing loop.  The temporaries of the loops that expand the
   iterators were declared in no region (the region that encloses the
   construct did not know them: nothing was written, or the compiler
   crashed), and the loops were not remapped into the enclosing region, so
   that they used the variables of the function in place of those of the
   region (a pointer that the parallel region gets as firstprivate, an array
   that it shares, the iteration variable of the loop).  The arrays are
   mapped as a whole before, so that a device can reach the sections through
   one pointer.  */

#include <stdlib.h>

#define N 8

static int a[N][N];

static void
check (const int *buf, int lo, int hi, int add)
{
  for (int i = 0; i < 3 * N; i++)
    if (buf[i] != (i >= lo && i < hi ? i + add : 0))
      abort ();
}

/* A pointer that the parallel region gets as firstprivate.  */

static void
in_parallel (int *p)
{
#pragma omp parallel num_threads(1)
#pragma omp target map(iterator(it = 1:N), tofrom: p[it])
  for (int i = 1; i < N; i++)
    p[i] = i;
}

int
main (void)
{
  int *buf = (int *) calloc (3 * N, sizeof (int));
  int *p = buf + N;
  int b[N][N];

  for (int i = 0; i < N; i++)
    for (int j = 0; j < N; j++)
      b[i][j] = 0;

#pragma omp target enter data map(to: p[0:N], a, b)

  /* A pointer of the parallel region.  */
#pragma omp parallel num_threads(1)
  {
    int *q = p;
#pragma omp target map(iterator(it = 1:N), tofrom: q[it])
    for (int i = 1; i < N; i++)
      q[i] = i + N;
  }
#pragma omp target update from(p[0:N])
  check (buf, N + 1, 2 * N, 0);

  in_parallel (p);
#pragma omp target update from(p[0:N])
  check (buf, N + 1, 2 * N, -N);

  /* A pointer of a task.  */
#pragma omp parallel num_threads(2)
#pragma omp single
  {
#pragma omp task
    {
      int *q = p;
#pragma omp target map(iterator(it = 2:N), tofrom: q[it])
      for (int i = 2; i < N; i++)
	q[i] = i + 2 * N;
    }
#pragma omp taskwait
  }
#pragma omp target update from(p[0:N])
  for (int i = 0; i < 3 * N; i++)
    if (buf[i] != (i == N + 1 ? 1 : i >= N + 2 && i < 2 * N ? i + N : 0))
      abort ();

  /* An array that the parallel region shares.  */
#pragma omp parallel num_threads(1) shared(b)
#pragma omp target map(iterator(it = 0:N), tofrom: b[it][0:2])
  for (int i = 0; i < N; i++)
    b[i][1] = i + 10;
#pragma omp target update from(b)
  for (int i = 0; i < N; i++)
    for (int j = 0; j < N; j++)
      if (b[i][j] != (j == 1 ? i + 10 : 0))
	abort ();

  /* The iteration variable of a worksharing loop, in the section.  */
#pragma omp parallel for num_threads(2)
  for (int i = 0; i < N; i++)
    {
#pragma omp target map(iterator(it = 0:2), tofrom: a[i][it * 2:2])
      for (int j = 0; j < 4; j++)
	a[i][j] = i * N + j;
    }
#pragma omp target update from(a)
  for (int i = 0; i < N; i++)
    for (int j = 0; j < N; j++)
      if (a[i][j] != (j < 4 ? i * N + j : 0))
	abort ();

#pragma omp target exit data map(release: p[0:N], a, b)
  free (buf);
  return 0;
}
