// { dg-do compile }

// Several map clauses for the same variable (OpenMP 5.0) in templates: two
// sections of one pointer or array, or one section in two clauses that are
// not merged, are an error when the template is instantiated, as outside
// templates and as in C.  They used to get through and then made the
// gimplifier report "base pointer cycle detected" (an internal compiler
// error) or loop forever.  The merged forms are in map-multi-1.C, the forms
// outside templates in c-c++-common/gomp/map-multi-4.c.

template <typename T>
void
f1 (T *p)
{
#pragma omp target map (to: p[0:2]) map (from: p[2:2]) // { dg-error "'p' appears more than once in data clauses" }
  p[1] = 3;
}

template <typename T, int N>
void
f2 (T *p)
{
#pragma omp target map (to: p[0:N]) map (from: p[N:N]) // { dg-error "'p' appears more than once in data clauses" }
  p[1] = 3;
}

template <typename T, int N>
void
f3 ()
{
  T a[2 * N];
#pragma omp target map (to: a[0:N]) map (from: a[N:N]) // { dg-error "'a' appears more than once in data clauses" }
  a[1] = 3;
}

template <typename T>
struct S
{
  T v;
  void
  m (T *p)
  {
#pragma omp target map (to: p[0:2]) map (always, from: p[0:2]) map (to: v)
    p[1] = v; // { dg-error "'p' appears more than once in data clauses" "" { target *-*-* } .-1 }
  }
};

template <typename T>
void
f4 (T *p)
{
#pragma omp target teams distribute parallel for map (to: p[0:2]) map (from: p[0])
  for (int i = 0; i < 2; i++)
    p[i] = i; // { dg-error "'p' appears more than once in data clauses" "" { target *-*-* } .-2 }
}

void
use (int *ip, double *dp, float *fp, long *lp)
{
  f1 (ip);
  f2<double, 4> (dp);
  f3<float, 2> ();
  S<long> s;
  s.m (lp);
  f4 (fp);
}
