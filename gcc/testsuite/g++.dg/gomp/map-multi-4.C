// { dg-do compile }

// Several map clauses for the same reference (OpenMP 5.0) that GCC takes:
// clauses that are merged into one, data constructs, which give the
// reference no firstprivate reference, members of a structure through a
// reference, and the reference and a section through it.  The forms that are
// errors are in map-multi-3.C.

struct S { int a; int b[4]; };

void
v1 (int &r)
{
#pragma omp target map(to: r) map(from: r)
  r = 3;
#pragma omp target map(always, to: r) map(always, from: r)
  r = 4;
}

void
v2 (int &r)
{
#pragma omp target data map(to: r) map(always, from: r)
  r = 3;
#pragma omp target enter data map(to: r) map(always, to: r)
#pragma omp target exit data map(from: r) map(always, from: r)
}

void
v3 (S &s)
{
#pragma omp target map(tofrom: s) map(to: s.a)
  s.a = 3;
#pragma omp target map(to: s.a) map(from: s.b)
  s.a = 4;
}

void
v4 (int &r, int &q)
{
#pragma omp target map(to: r) map(always, from: q)
  r = q;
}

void
v5 (int *&rp)
{
#pragma omp target map(to: rp) map(from: rp[0:2])
  rp[0] = 3;
}

template <typename T>
void
t1 (T &r)
{
#pragma omp target map(to: r) map(from: r)
  r = 3;
}

void
use (int &r)
{
  t1 (r);
}
