// { dg-do compile }
// { dg-additional-options "-fdump-tree-original" }

// Array sections in use_device_addr in templates (checked when instantiated)
// and on references.

template <typename T, int L>
void
f (T *p, int n)
{
  T array[8];
  T a2[4][8];
#pragma omp target data map(tofrom: array, p[0:n], a2)
  {
#pragma omp target data use_device_addr(array[L:4])
    array[L] = 1;
    // Not contiguous, which use_device_addr allows.
#pragma omp target data use_device_addr(a2[L:2][L:4])
    a2[L][L] = 1;
#pragma omp target data use_device_addr(p[0:n])
    p[0] = 1;
#pragma omp target data use_device_addr(p[L:2])
    p[L] = 1;
  }
}

template void f<int, 0> (int *, int);
template void f<double, 1> (double *, int);

template <typename T>
void
t (T **pp)
{
#pragma omp target data map(tofrom: pp[0:2]) \
  use_device_addr(pp[1][0:2]) // { dg-error "base of an array section in 'use_device_addr' clause is not a variable" }
  pp[1][0] = 1;
}

template void t<int> (int **);

void
g (int (&r)[8], int *&q)
{
#pragma omp target data map(tofrom: r, q[0:8]) use_device_addr(r[0:8], q[0:8])
  r[0] = q[0];
#pragma omp target data map(tofrom: r, q[0:8]) use_device_addr(r[2:4], q[3:4])
  r[2] = q[3];
}

// { dg-final { scan-tree-dump-times "use_device_addr\\(array\\)" 1 "original" } }
// { dg-final { scan-tree-dump-times "use_device_addr\\(array \\\[bias: 8\\\]\\)" 1 "original" } }
// { dg-final { scan-tree-dump-times "use_device_addr\\(a2\\)" 1 "original" } }
// { dg-final { scan-tree-dump-times "use_device_addr\\(a2 \\\[bias: 72\\\]\\)" 1 "original" } }
// { dg-final { scan-tree-dump-times "use_device_ptr\\(p\\)" 3 "original" } }
// { dg-final { scan-tree-dump-times "use_device_ptr\\(p \\\[bias: 8\\\]\\)" 1 "original" } }
// { dg-final { scan-tree-dump-times "use_device_addr\\(r\\)" 1 "original" } }
// { dg-final { scan-tree-dump-times "use_device_addr\\(r \\\[bias: 8\\\]\\)" 1 "original" } }
// { dg-final { scan-tree-dump-times "use_device_ptr\\(q\\)" 1 "original" } }
// { dg-final { scan-tree-dump-times "use_device_ptr\\(q \\\[bias: 12\\\]\\)" 1 "original" } }
