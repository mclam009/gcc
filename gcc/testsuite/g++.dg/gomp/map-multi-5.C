// { dg-do compile }

// The map types of clauses for the same variable on 'target enter data' and
// 'target exit data' in templates (c-c++-common/gomp/map-multi-6.c): each
// clause as written is checked when the template is defined, before the
// clauses are merged.  Sections through a pointer of a dependent type, and
// sections that are the same only in the instantiation, are merged when the
// template is instantiated.

template <typename T>
void
f (T &r, T *p)
{
  T v;
#pragma omp target enter data map(to: v) map(from: v) // { dg-error "52:'#pragma omp target enter data' with map-type" }
#pragma omp target exit data map(from: r) map(to: r) // { dg-error "51:'#pragma omp target exit data' with map-type" }
#pragma omp target enter data map(from: p[0:2]) map(to: p[0:2]) // { dg-error "41:'#pragma omp target enter data' with map-type" }
#pragma omp target exit data map(to: v) map(tofrom: v) // { dg-error "38:'#pragma omp target exit data' with map-type" }
#pragma omp target enter data map(to: v) map(tofrom: v)
#pragma omp target exit data map(from: r) map(tofrom: r)
}

// Sections that are the same only in the instantiation.

template <int N>
void
g (int *p)
{
#pragma omp target enter data map(to: p[N:2]) map(from: p[1:2]) // { dg-error "57:'#pragma omp target enter data' with map-type" }
#pragma omp target exit data map(from: p[N:2]) map(tofrom: p[1:2])
}

void
h (int &r, int *p)
{
  f (r, p);
  g<1> (p);
}
