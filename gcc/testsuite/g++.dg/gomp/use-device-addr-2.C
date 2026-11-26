// { dg-do compile { target c++11 } }

// Array sections in use_device_addr (OpenMP 5.0) in C++: references to arrays
// and to pointers, pointers to arrays, dependent lengths and lower bounds,
// captured variables of a lambda, and the base of the section, which must be
// a variable (a member of a class is not).

template <typename T, int N>
void
refs (T (&r)[N], T *&q, T (*pa)[N], int n)
{
#pragma omp target data map(tofrom: r) use_device_addr(r[1:N-2])
  r[1] = 1;
#pragma omp target data map(tofrom: q[0:n]) use_device_addr(q[1:n-1])
  q[1] = 1;
  // Not contiguous.
#pragma omp target data map(tofrom: pa[0:2]) use_device_addr(pa[0:2][1:N-2])
  pa[0][1] = 1;
#pragma omp target data map(tofrom: pa[0:2]) use_device_addr(pa[1:1][N-2:2])
  pa[1][N-2] = 1;
}

template void refs<int, 8> (int (&)[8], int *&, int (*)[8], int);
template void refs<double, 4> (double (&)[4], double *&, double (*)[4], int);

void
lambdas (int *p, int n)
{
  int a[8], a2[4][8];
  auto l = [&] ()
  {
#pragma omp target data map(tofrom: a) use_device_addr(a[1:4])
    a[1] = 1;
#pragma omp target data map(tofrom: a2) use_device_addr(a2[1:2][1:4])
    a2[1][1] = 1;
#pragma omp target data map(tofrom: p[0:n]) use_device_addr(p[1:2])
    p[1] = 1;
  };
  l ();
}

template <typename T, int N>
struct W
{
  T arr[N];
  T *p;
  void
  m (int n)
  {
    /* The base of the section is a member, not a variable.  */
#pragma omp target data map(tofrom: arr) use_device_addr(arr[1:2]) // { dg-error "base of an array section in 'use_device_addr' clause is not a variable" }
    arr[1] = 1;
#pragma omp target data map(tofrom: p[0:n]) use_device_addr(p[1:2]) // { dg-error "base of an array section in 'use_device_addr' clause is not a variable" }
    p[1] = 1;
  }
};

template struct W<int, 8>;

// A section with a lower bound or a length that is not an integer.

template <typename T>
void
bad (T *p, T n)
{
#pragma omp target data map(tofrom: p[0:4]) use_device_addr(p[n:2]) // { dg-error "low bound .* of array section does not have integral type" }
  p[0] = 1;
}

template void bad<double> (double *, double);
