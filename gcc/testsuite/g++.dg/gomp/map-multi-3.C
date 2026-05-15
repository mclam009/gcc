// { dg-do compile }

// Several map clauses for the same reference (OpenMP 5.0) on a target
// construct that are not merged give it a firstprivate reference each, which
// the gimplifier cannot take: an error, as two firstprivate pointers are
// (c-c++-common/gomp/map-multi-4.c).  For a reference that the clauses map
// whole, as before OpenMP 5.0 was supported; they used to make it loop
// forever in omp_get_nonfirstprivate_group or report "base pointer cycle
// detected" (an internal compiler error).  For array sections through the
// reference, as for those of a pointer; they were that internal compiler
// error in GCC 16 already.  The valid forms are in map-multi-4.C.

struct S { int a; int b[4]; };

void
f1 (int &r)
{
#pragma omp target map(to: r) map(always, from: r) // { dg-error "'r' appears more than once in map clauses" }
  r = 3;
}

void
f2 (S &s)
{
#pragma omp target map(tofrom: s) map(present, alloc: s) // { dg-error "'s' appears more than once in map clauses" }
  s.a = 3;
}

void
f3 (int &r)
{
#pragma omp target map(present, to: r) map(from: r) // { dg-error "'r' appears more than once in map clauses" }
  r = 3;
}

void
f4 (int (&ra)[8])
{
#pragma omp target map(to: ra) map(always, from: ra) // { dg-error "'ra' appears more than once in map clauses" }
  ra[0] = 3;
}

void
f5 (int &r)
{
#pragma omp target teams distribute map(to: r) map(always, from: r)
  for (int i = 0; i < 4; i++) // { dg-error "'r' appears more than once in map clauses" "" { target *-*-* } .-1 }
    r = i;
}

void
f6 (int &r)
{
#pragma omp target map(to: r) map(from: r) map(always, tofrom: r) // { dg-error "'r' appears more than once in map clauses" }
  r = 3;
}

void
s1 (int (&ra)[8])
{
#pragma omp target map(to: ra[0:2]) map(from: ra[4:2]) // { dg-error "'ra' appears more than once in data clauses" }
  ra[1] = 3;
}

void
s2 (int *&rp)
{
#pragma omp target map(to: rp[0:2]) map(always, from: rp[0:2]) // { dg-error "'rp' appears more than once in data clauses" }
  rp[1] = 3;
}

void
s3 (int (&ra)[8])
{
#pragma omp target map(from: ra[2:2]) map(to: ra) // { dg-error "'ra' appears more than once in data clauses" }
  ra[1] = 3;
}

template <typename T>
void
t1 (T &r)
{
#pragma omp target map(to: r) map(always, from: r) // { dg-error "'r' appears more than once in map clauses" }
  r = 3;
}

template <typename T, int N>
void
t2 (T (&ra)[N])
{
#pragma omp target map(to: ra) map(present, alloc: ra) // { dg-error "'ra' appears more than once in map clauses" }
  ra[0] = 3;
}

void
use (int &r, int (&ra)[8])
{
  t1 (r);
  t2 (ra);
}
