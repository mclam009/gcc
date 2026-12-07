/* { dg-do compile } */
/* { dg-options "-fopenmp -fdump-tree-gimple" } */

/* The firstprivate pointer of a, whose bias uses i but not j, gets loops of
   its own, which evaluate a copy of the index.  The variables that the index
   declares (the variable and the value, a TARGET_EXPR, of a statement
   expression, a class object in C++) are declared and initialized once for
   each copy: the copy shared them, so that the second declaration of a
   temporary was an internal compiler error, and the copy of the statement
   expression read its variable uninitialized.  */

#define N 8

#ifdef __cplusplus
struct S
{
  int v;
  S (int i) : v (i) { }
};
#endif

#define ROW(i) ({ int t = (i); t; })

void
f (void)
{
  int a[N][N];
#pragma omp target map(iterator(i = 1:3, j = 1:3), tofrom: a[ROW (i)][0:j])
  a[1][0] = 1;
}

#ifdef __cplusplus
void
g (void)
{
  int a[N][N];
#pragma omp target map(iterator(i = 1:3, j = 1:3), tofrom: a[S (i).v][0:j])
  a[1][0] = 1;
}
#endif

/* { dg-final { scan-tree-dump-times "t = i;" 2 "gimple" } } */
/* { dg-final { scan-tree-dump-times "S::S \\(&D\\.\[0-9\]+, i\\);" 2 "gimple" { target c++ } } } */
