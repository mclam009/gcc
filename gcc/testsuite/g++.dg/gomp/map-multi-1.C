// { dg-do compile { target c++11 } }
// { dg-additional-options "-fdump-tree-original" }

// Several map clauses for the same variable (OpenMP 5.0) in function and
// class templates: the duplicates are merged when the template is
// instantiated (the map clauses of the template itself cannot be compared
// before then).  (Left out because GCC 16 has an internal compiler error for
// them, with or without this change: map iterators in templates (tsubst_expr),
// captured variables of lambdas in map clauses, and several sections of the
// same pointer in one construct.)

template <typename T, int N>
void
f (T (&a)[N], T *p, int n)
{
#pragma omp target map (to: a) map (from: a) map (to: p[0:n]) map (from: p[0:n])
  a[0] = p[0];
#pragma omp target data map (to: a) map (from: a) map (alloc: a)
  a[0] = 2;
#pragma omp target map (to: a) map (from: a)
  a[1] = 3;
}

template <typename T>
struct S
{
  T v[8];
  void
  m (T *p, int n)
  {
    T (&r)[8] = v;
#pragma omp target map (to: r) map (from: r) map (tofrom: p[0:n]) map (to: p[0:n])
    r[0] = p[0];
  }
};

void
use ()
{
  int ai[4], ii[4];
  double ad[8], id[8];
  f (ai, ii, 4);
  f (ad, id, 8);
  S<float> s;
  float fl[4];
  s.m (fl, 4);
}

// Two instantiations of f (three constructs each) and one of S::m: merged
// maps are tofrom.
// { dg-final { scan-tree-dump-times "#pragma omp target map" 5 "original" } }
// { dg-final { scan-tree-dump-times "#pragma omp target data map" 2 "original" } }
// { dg-final { scan-tree-dump-times "map\\(tofrom:\\(\\*a\\)\\\[0\\\]" 6 "original" } }
// { dg-final { scan-tree-dump-times "map\\(tofrom:\\(\\*r\\)\\\[0\\\]" 1 "original" } }
// { dg-final { scan-tree-dump-times "map\\(tofrom:\\*NON_LVALUE_EXPR <p>" 3 "original" } }
// { dg-final { scan-tree-dump-not "map\\(to:" "original" } }
// { dg-final { scan-tree-dump-not "map\\(from:" "original" } }
// { dg-final { scan-tree-dump-not "appears more than once" "original" } }
