// { dg-do run }

// A temporary with a non-trivial destructor in a subscript of a list item is
// destroyed once it has been evaluated, and the list item is the one that the
// subscript designates.

#include <stdlib.h>

#define N 8

static int live, made;

struct S
{
  int v;
  S (int i) : v (i) { live++; made++; }
  S (const S &s) : v (s.v) { live++; made++; }
  ~S () { live--; }
};

/* Every temporary made since the last check is destroyed, and there were
   EXPECTED of them.  */

static void
check (int expected)
{
  if (live != 0 || made != expected)
    abort ();
  made = 0;
}

int a[N][N], b[N];

template <typename T>
void
f ()
{
  #pragma omp target map(tofrom: a[T (6).v][1:T (2).v])
  {
    a[6][1] = 61;
    a[6][2] = 62;
  }
}

int
main ()
{
  #pragma omp target map(tofrom: b[S (1).v:2])
  {
    b[1] = 1;
    b[2] = 2;
  }
  check (1);
  if (b[0] != 0 || b[1] != 1 || b[2] != 2 || b[3] != 0)
    abort ();

  #pragma omp target map(tofrom: a[S (2).v][0:S (3).v])
  {
    a[2][0] = 20;
    a[2][1] = 21;
    a[2][2] = 22;
  }
  check (2);
  if (a[2][0] != 20 || a[2][1] != 21 || a[2][2] != 22 || a[2][3] != 0)
    abort ();

  #pragma omp target map(tofrom: b[S (4).v])
  b[4] = 4;
  check (1);
  if (b[4] != 4 || b[5] != 0)
    abort ();

  #pragma omp target enter data map(to: b[S (5).v:2])
  check (1);
  #pragma omp target map(tofrom: b[S (5).v:2])
  {
    b[5] = 5;
    b[6] = 6;
  }
  check (1);
  #pragma omp target exit data map(from: b[S (5).v:2])
  check (1);
  if (b[5] != 5 || b[6] != 6 || b[7] != 0)
    abort ();

  #pragma omp target data map(tofrom: a[3][0:4])
  {
    a[3][1] = 30;
    #pragma omp target update to(a[S (3).v][S (1).v:1])
    check (2);
    #pragma omp target map(tofrom: a[3][0:4])
    a[3][1]++;
    #pragma omp target update from(a[S (3).v][1:1])
    check (1);
    if (a[3][1] != 31)
      abort ();
  }

  #pragma omp target map(iterator(i = 4:6), tofrom: a[S (i).v][0:2])
  {
    a[4][0] = 40;
    a[5][1] = 51;
  }
  check (2);
  if (a[4][0] != 40 || a[5][1] != 51 || a[4][2] != 0)
    abort ();

  f<S> ();
  check (2);
  if (a[6][1] != 61 || a[6][2] != 62 || a[6][3] != 0)
    abort ();

  int x = 0;
  #pragma omp parallel
  #pragma omp single
  {
    #pragma omp task depend(out: b[S (7).v]) shared(x)
    x = 1;
    #pragma omp task depend(in: b[S (7).v]) shared(x)
    if (x != 1)
      abort ();
  }
  check (2);

  int c[4] = { 0, 0, 0, 0 };
  #pragma omp parallel num_threads(2) reduction(+: c[S (1).v:2])
  {
    c[1] += 1;
    c[2] += 2;
  }
  check (1);
  if (c[0] != 0 || c[1] < 1 || c[2] != 2 * c[1] || c[3] != 0)
    abort ();

  return 0;
}
