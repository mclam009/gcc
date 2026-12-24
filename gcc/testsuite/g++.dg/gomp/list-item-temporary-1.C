// { dg-do compile }
// { dg-additional-options "-fdump-tree-gimple" }

// A temporary with a non-trivial destructor in a subscript of a list item:
// its cleanup was left outside of every cleanup point, which verify_gimple
// rejected (or lower_stmt without checking).  Each subscript now has a
// cleanup point of its own.

struct S
{
  int v;
  S (int i) : v (i) {}
  S (const S &s) : v (s.v) {}
  ~S () {}
};

int a[8][8], b[8], *p = b, *pp[8];

void
f1 ()
{
  #pragma omp target map(tofrom: a[S (1).v][0:2])
  a[1][0] = 1;
  #pragma omp target map(tofrom: b[S (1).v:2])
  b[1] = 1;
  #pragma omp target map(tofrom: b[0:S (2).v])
  b[1] = 1;
  #pragma omp target map(tofrom: b[S (1).v])
  b[1] = 1;
  #pragma omp target map(tofrom: p[S (1).v:2])
  p[1] = 1;
  #pragma omp target map(tofrom: pp[S (1).v][0:2])
  pp[1][0] = 1;
  #pragma omp target map(tofrom: *(p + S (1).v))
  p[1] = 1;
}

void
f2 ()
{
  #pragma omp target update to(a[S (1).v][0:2])
  #pragma omp target update from(b[S (1).v:2])
  #pragma omp target enter data map(to: a[S (1).v][0:2])
  #pragma omp target exit data map(from: b[0:S (2).v])
  #pragma omp target data map(tofrom: a[S (1).v][0:2])
  a[1][0] = 1;
  #pragma omp target data map(tofrom: b) use_device_addr(b[S (1).v:2])
  b[1] = 1;
  #pragma omp target has_device_addr(b[S (1).v:2])
  b[1] = 1;
}

void
f3 ()
{
  #pragma omp task depend(in: a[S (1).v][0:2])
  a[1][0] = 1;
  #pragma omp task depend(out: b[S (1).v:2])
  b[1] = 1;
  #pragma omp task depend(in: b[S (1).v])
  b[1] = 1;
  #pragma omp task depend(iterator(i = 0:2), in: b[S (i).v])
  b[1] = 1;
  #pragma omp task affinity(a[S (1).v][0:2])
  a[1][0] = 1;
}

void
f4 ()
{
  #pragma omp parallel reduction(+: b[S (0).v:2])
  b[0]++;
  #pragma omp taskgroup task_reduction(+: b[S (0).v:2])
  {
    #pragma omp task in_reduction(+: b[S (0).v:2])
    b[0]++;
  }
}

void
f5 ()
{
  #pragma omp target update to(iterator(i = 1:3): a[S (i).v][0:2])
  #pragma omp target map(iterator(i = 1:3), tofrom: a[S (i).v][0:2])
  a[1][0] = 1;
  #pragma omp target map(iterator(i = 1:3, j = 1:3), tofrom: a[S (i).v][0:j])
  a[1][0] = 1;
}

template <typename T>
void
f6 ()
{
  #pragma omp target map(tofrom: a[T (1).v][0:2])
  a[1][0] = 1;
  #pragma omp target map(tofrom: b[S (1).v:T (1).v])
  b[1] = 1;
}

template void f6<S> ();

// Each temporary is destroyed (in its own try/finally), except the one of
// has_device_addr, which evaluates nothing; the map with two iterators has
// two (patch gcc/0004b copies the index for the firstprivate pointer).
// { dg-final { scan-tree-dump-times "S::S \\(&D\\.\[0-9\]+, " 28 "gimple" } }
// { dg-final { scan-tree-dump-times "S::~S \\(&D\\.\[0-9\]+\\);" 28 "gimple" } }
