/* { dg-do run } */

/* The firstprivate pointer (here of an array) of a list item with iterators
   whose bias uses only some of the iterators, or none, such as a in
   'map (iterator (i = 1:3, j = 1:3), tofrom: a[i][0:j])': it gets loops of
   its own (or none), but it shared the SAVE_EXPRs of the list item with the
   section, which the loops of the section evaluated, so that its bias read
   their temporary before they ran, and the region got a wrong address.  A
   device can reach several sections through one pointer only if they are
   in one mapping, so the arrays are mapped as a whole before.  */

#include <stdlib.h>

#define N 8

int b[N][N][N];

static void
check (int (*a)[N], int i0, int j0, int v0, int i1, int j1, int v1)
{
  for (int i = 0; i < N; i++)
    for (int j = 0; j < N; j++)
      if (a[i][j] != (i == i0 && j == j0 ? v0 : i == i1 && j == j1 ? v1 : 0))
	abort ();
}

int
main (void)
{
  int a[N][N];
  int n = 2;

  for (int i = 0; i < N; i++)
    for (int j = 0; j < N; j++)
      a[i][j] = 0;

#pragma omp target enter data map(to: a, b)

  /* The bias of the array uses i, not j.  */
#pragma omp target map(iterator(i = 1:3, j = 1:3), tofrom: a[i][0:j])
  {
    a[1][0] = 1;
    a[2][1] = 2;
  }
#pragma omp target update from(a)
  check (a, 1, 0, 1, 2, 1, 2);

  /* The bias uses i and k, not j.  */
#pragma omp target map(iterator(i = 1:3, k = 2:4, j = 1:3), tofrom: b[i][k][0:j])
  {
    b[1][2][0] = 3;
    b[2][3][1] = 4;
  }
#pragma omp target update from(b)
  for (int i = 0; i < N; i++)
    check (b[i], i == 1 ? 2 : -1, 0, 3, i == 2 ? 3 : -1, 1, 4);

  /* The bias uses no iterator, but the index of the row.  */
  a[1][0] = a[2][1] = 0;
#pragma omp target update to(a)
#pragma omp target map(iterator(j = 1:3), tofrom: a[n][0:j])
  a[2][1] = 5;
#pragma omp target update from(a)
  check (a, 2, 1, 5, -1, -1, 0);

#pragma omp target exit data map(release: a, b)
  return 0;
}
