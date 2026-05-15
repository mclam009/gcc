/* { dg-do compile } */
/* { dg-additional-options "-fdump-tree-original" } */

/* Several map clauses for the same variable (OpenMP 5.0) that GCC supports
   for sections of pointers and arrays: clauses for the same section that are
   merged into one, sections on data constructs, which give the variable no
   firstprivate pointer, and whole variables with different modifiers.  The
   forms that are errors are in map-multi-4.c.  */

#define N 8

int g[N];

void
v1 (int *p)
{
  #pragma omp target map(to: p[0:2]) map(from: p[0:2])
    p[1] = 3;
}

void
v2 (int *p, int n)
{
  #pragma omp target map(always, to: p[0:n]) map(always, from: p[0:n])
    p[1] = 3;
}

void
v3 (void)
{
  int a[N];
  #pragma omp target map(to: a[0:2]) map(tofrom: a[0:2]) map(from: a[0:2])
    a[1] = 3;
}

void
v4 (void)
{
  #pragma omp target map(alloc: g[2:4]) map(to: g[2:4])
    g[3] = 3;
}

void
v5 (int *p)
{
  #pragma omp target data map(to: p[0:2]) map(from: p[2:2])
    p[1] = 3;
}

void
v6 (int *p)
{
  #pragma omp target enter data map(to: p[0:2]) map(to: p[2:2])
  #pragma omp target exit data map(from: p[0:2]) map(release: p[2:2])
}

void
v7 (void)
{
  int a[N];
  #pragma omp target map(always, to: a) map(tofrom: a) map(present, alloc: a)
    a[1] = 3;
}

/* A whole VLA: clauses that are merged, and data constructs, which give it no
   firstprivate pointer.  */

void
v8 (int n)
{
  int a[n];
  #pragma omp target map(to: a) map(from: a)
    a[1] = 3;
  #pragma omp target data map(to: a) map(always, from: a)
    a[1] = 4;
  #pragma omp target enter data map(to: a) map(always, to: a)
  #pragma omp target exit data map(from: a) map(always, from: a)
}
