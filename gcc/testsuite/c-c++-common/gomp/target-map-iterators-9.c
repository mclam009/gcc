/* { dg-do compile } */
/* { dg-options "-fopenmp -fdump-tree-gimple" } */

/* The firstprivate pointer of a, whose bias uses i but not j (in f) or no
   iterator (in g), gets loops of its own (or none): it evaluates the
   SAVE_EXPR of the row itself.  It read the temporary of the one that the
   loops of the section evaluate, which run after it.  */

#define N 8

void
f (void)
{
  int a[N][N];
#pragma omp target map(iterator(i = 1:3, j = 1:3), tofrom: a[i][0:j])
  a[1][0] = 1;
}

void
g (int n)
{
  int a[N][N];
#pragma omp target map(iterator(j = 1:3), tofrom: a[n][0:j])
  a[2][1] = 1;
}

/* { dg-final { scan-tree-dump-times "i\\.\[0-9\]+ = i;" 2 "gimple" } } */
/* { dg-final { scan-tree-dump-times "n\\.\[0-9\]+ = n;" 2 "gimple" } } */
