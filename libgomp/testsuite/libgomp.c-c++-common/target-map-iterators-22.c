/* { dg-do run } */

/* The firstprivate pointer of a, whose bias uses i but not j, gets loops of
   its own, which evaluate a copy of the index.  A variable that the index
   declares (the variable and the value of a statement expression, a class
   object in C++) is declared and initialized once for each copy.  A device
   can reach several sections through one pointer only if they are in one
   mapping, so the array is mapped as a whole before.  */

#include <stdlib.h>

#define N 8

#define ROW(i) ({ int t = (i); t; })

#ifdef __cplusplus
struct S
{
  int v;
  S (int i) : v (i) { }
};
#endif

static void
check (int (*a)[N], int v0, int v1)
{
  for (int i = 0; i < N; i++)
    for (int j = 0; j < N; j++)
      if (a[i][j] != (i == 1 && j == 0 ? v0 : i == 2 && j == 1 ? v1 : 0))
	abort ();
}

int
main (void)
{
  int a[N][N];

  for (int i = 0; i < N; i++)
    for (int j = 0; j < N; j++)
      a[i][j] = 0;

#pragma omp target enter data map(to: a)

#pragma omp target map(iterator(i = 1:3, j = 1:3), tofrom: a[ROW (i)][0:j])
  {
    a[1][0] = 1;
    a[2][1] = 2;
  }
#pragma omp target update from(a)
  check (a, 1, 2);

#ifdef __cplusplus
#pragma omp target map(iterator(i = 1:3, j = 1:3), tofrom: a[S (i).v][0:j])
  {
    a[1][0] = 3;
    a[2][1] = 4;
  }
#pragma omp target update from(a)
  check (a, 3, 4);
#endif

#pragma omp target exit data map(release: a)
  return 0;
}
