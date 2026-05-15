/* { dg-do compile } */

/* Several map clauses for the same variable (OpenMP 5.0) that map different
   sections of one pointer or array, or the same section or a whole VLA in
   clauses that are not merged, would give the variable two firstprivate
   pointers, which GCC does not support: an error in C and in C++.  In C++
   they used to get through after such clauses were allowed, and then the
   gimplifier reported "base pointer cycle detected" (an internal compiler
   error), looped forever (two mapping groups with the same section and
   pointer), crashed in lower_omp_target or make_decl_rtl, or gave a wrong
   error for a VLA; a whole VLA got through in C too.  The valid forms are in
   map-multi-5.c.  ('[ :' has a space: C++26 reads '[:' as one token.)  */

#define N 8

int g[N];

void
p1 (int *p)
{
  #pragma omp target map(to: p[0:2]) map(from: p[2:2]) /* { dg-error "'p' appears more than once in data clauses" } */
    p[1] = 3;
}

void
p2 (int *p, int n)
{
  #pragma omp target map(to: p[0:n]) map(from: p[n:n]) /* { dg-error "'p' appears more than once in data clauses" } */
    p[1] = 3;
}

void
p3 (int *p)
{
  #pragma omp target map(to: p[0:4]) map(from: p[1:2]) /* { dg-error "'p' appears more than once in data clauses" } */
    p[1] = 3;
}

/* The same section, written differently: was an endless loop.  */

void
p4 (int *p)
{
  #pragma omp target map(to: p[ :2]) map(from: p[0:2]) /* { dg-error "'p' appears more than once in data clauses" } */
    p[1] = 3;
}

/* An element and a section that starts with it: was an endless loop.  */

void
p5 (int *p)
{
  #pragma omp target map(to: p[0:2]) map(from: p[0]) /* { dg-error "'p' appears more than once in data clauses" } */
    p[1] = 3;
}

/* The same section with different modifiers is not merged: was an endless
   loop.  */

void
p6 (int *p)
{
  #pragma omp target map(to: p[0:2]) map(always, from: p[0:2])
    p[1] = 3; /* { dg-error "'p' appears more than once in data clauses" "" { target *-*-* } .-1 } */
}

/* The pointer itself and two sections: was an ICE in make_decl_rtl.  */

void
p7 (int *p)
{
  #pragma omp target map(to: p) map(to: p[0:2]) map(from: p[2:2])
    p[1] = 3; /* { dg-error "'p' appears more than once in data clauses" "" { target *-*-* } .-1 } */
}

void
p8 (int *p, int *q)
{
  #pragma omp target map(to: p[0:2]) map(from: q[0:2]) map(to: p[2:2]) map(from: q[2:2])
    p[1] = q[1]; /* { dg-error "'p' appears more than once in data clauses" "" { target *-*-* } .-1 } */
  /* { dg-error "'q' appears more than once in data clauses" "" { target *-*-* } .-2 } */
}

void
p9 (int *p)
{
  #pragma omp target teams distribute parallel for map(to: p[0:2]) map(from: p[2:2])
    for (int i = 0; i < 4; i++)
      p[i] = i; /* { dg-error "'p' appears more than once in data clauses" "" { target *-*-* } .-2 } */
}

/* Sections of arrays.  */

void
a1 (void)
{
  int a[N];
  #pragma omp target map(to: a[0:2]) map(from: a[2:2]) /* { dg-error "'a' appears more than once in data clauses" } */
    a[1] = 3;
}

void
a2 (void)
{
  int a[N];
  #pragma omp target map(to: a[ :2]) map(from: a[0:2]) /* { dg-error "'a' appears more than once in data clauses" } */
    a[1] = 3;
}

void
a3 (void)
{
  int a[N];
  #pragma omp target map(to: a[0:2]) map(from: a[0]) /* { dg-error "'a' appears more than once in data clauses" } */
    a[1] = 3;
}

void
a4 (void)
{
  int a[N];
  #pragma omp target map(to: a[0:2]) map(always, from: a[0:2])
    a[1] = 3; /* { dg-error "'a' appears more than once in data clauses" "" { target *-*-* } .-1 } */
}

/* The whole array and two sections: was an ICE in lower_omp_target.  */

void
a5 (void)
{
  int a[N];
  #pragma omp target map(to: a) map(to: a[0:2]) map(from: a[2:2])
    a[1] = 3; /* { dg-error "'a' appears more than once in data clauses" "" { target *-*-* } .-1 } */
}

/* A VLA: was "size of variable 'a' is too large".  */

void
a6 (int n)
{
  int a[n];
  #pragma omp target map(to: a[0:2]) map(from: a[2:2]) /* { dg-error "'a' appears more than once in data clauses" } */
    a[1] = 3;
}

void
a7 (void)
{
  #pragma omp target map(to: g[0:2]) map(always, from: g[2:2])
    g[1] = 3; /* { dg-error "'g' appears more than once in data clauses" "" { target *-*-* } .-1 } */
}

void
a8 (void)
{
  int a[N][N];
  #pragma omp target map(to: a[0][0:2]) map(from: a[1][0:2])
    a[1][1] = 3; /* { dg-error "'a' appears more than once in data clauses" "" { target *-*-* } .-1 } */
}

void
a9 (void)
{
  int a[N];
  #pragma omp target teams map(to: a[0:2]) map(from: a[2:2])
    a[1] = 3; /* { dg-error "'a' appears more than once in data clauses" "" { target *-*-* } .-1 } */
}

/* A whole VLA in clauses that are not merged: each gets a firstprivate pointer
   for the VLA from the gimplifier.  Was "size of variable 'a' is too
   large".  */

void
a10 (int n)
{
  int a[n];
  #pragma omp target map(to: a) map(always, from: a) /* { dg-error "'a' appears more than once in map clauses" } */
    a[1] = 3;
}

void
a11 (int n)
{
  int a[n];
  #pragma omp target map(to: a) map(present, alloc: a) /* { dg-error "'a' appears more than once in map clauses" } */
    a[1] = 3;
}

void
a12 (int n)
{
  int a[n][N];
  #pragma omp target map(to: a) map(always, from: a) /* { dg-error "'a' appears more than once in map clauses" } */
    a[1][1] = 3;
}

void
a13 (int n)
{
  int a[n];
  #pragma omp target teams map(to: a) map(always, from: a)
    a[1] = 3; /* { dg-error "'a' appears more than once in map clauses" "" { target *-*-* } .-1 } */
}
