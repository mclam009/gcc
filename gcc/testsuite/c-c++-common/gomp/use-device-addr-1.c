/* { dg-do compile } */
/* { dg-additional-options "-fdump-tree-original" } */

/* OpenMP 5.0: the list items of use_device_addr may be array sections.  A
   section of an array stands for the array; a pointer base is converted to the
   device address of its storage, as by use_device_ptr.  The device address is
   looked up for the first element of the section, at the offset "bias" from
   the array or the pointer.  */

#define N 8
int g[N];

void
f (int *p, int n)
{
  int array[N];
  int a2[4][N];

#pragma omp target data map(tofrom: array, p[0:n], a2, g)
  {
#pragma omp target data use_device_addr(array[ :N])
    array[0] = 1;
#pragma omp target data use_device_addr(array[ : ])
    array[0] = 1;
#pragma omp target data use_device_addr(array[0:4])
    array[0] = 1;
#pragma omp target data use_device_addr(a2[0:2][0:N])
    a2[0][0] = 1;
#pragma omp target data use_device_addr(g[ :N])
    g[0] = 1;
#pragma omp target data use_device_addr(p[0:n])
    p[0] = 1;
#pragma omp target data use_device_addr(p[ :n])
    p[0] = 1;
  }
}

void
h (int *p, int n, int lo)
{
  int array[N];
  int a2[4][N];
  int (*pa)[N] = a2;

#pragma omp target data map(tofrom: array, p[0:n], a2)
  {
#pragma omp target data use_device_addr(array[2:4])
    array[2] = 1;
#pragma omp target data use_device_addr(array[3])
    array[3] = 1;
#pragma omp target data use_device_addr(a2[1:2][0:N])
    a2[1][0] = 1;
#pragma omp target data use_device_addr(a2[2][1:4])
    a2[2][1] = 1;
#pragma omp target data use_device_addr(p[3:2])
    p[3] = 1;
#pragma omp target data use_device_addr(array[lo:2])
    array[lo] = 1;
#pragma omp target data use_device_addr(p[n:2])
    p[n] = 1;
#pragma omp target data use_device_addr(pa[1:2][0:N])
    pa[1][0] = 1;
    /* Not contiguous, which use_device_addr allows (OpenMP 5.2, 5.4.10).  */
#pragma omp target data use_device_addr(a2[1:2][1:4])
    a2[1][1] = 1;
  }
}

void
e (int *p, int **pp, int n)
{
  int *ap[4];

#pragma omp target data map(tofrom: p[0:n]) \
  use_device_addr(p[ : ]) /* { dg-error "for pointer type length expression must be specified" } */
  p[0] = 1;
  /* The base expressions are ap[1] and pp[1], which are not variables.  */
#pragma omp target data map(tofrom: ap) \
  use_device_addr(ap[1][0:2]) /* { dg-error "array section in 'use_device_addr' clause is not a variable" } */
  ap[1][0] = 1;
#pragma omp target data map(tofrom: pp[0:n]) \
  use_device_addr(pp[1:2][0:2]) /* { dg-error "base of an array section in 'use_device_addr' clause" } */
  pp[1][0] = 1;
}

/* { dg-final { scan-tree-dump-times "use_device_addr\\(array\\)" 3 "original" } } */
/* { dg-final { scan-tree-dump-times "use_device_addr\\(a2\\)" 1 "original" } } */
/* { dg-final { scan-tree-dump-times "use_device_addr\\(g\\)" 1 "original" } } */
/* { dg-final { scan-tree-dump-times "use_device_ptr\\(p\\)" 2 "original" } } */
/* { dg-final { scan-tree-dump-times "use_device_addr\\(array \\\[bias: 8\\\]\\)" 1 "original" } } */
/* { dg-final { scan-tree-dump-times "use_device_addr\\(array \\\[bias: 12\\\]\\)" 1 "original" } } */
/* { dg-final { scan-tree-dump-times "use_device_addr\\(a2 \\\[bias: 32\\\]\\)" 1 "original" } } */
/* { dg-final { scan-tree-dump-times "use_device_addr\\(a2 \\\[bias: 68\\\]\\)" 1 "original" } } */
/* { dg-final { scan-tree-dump-times "use_device_addr\\(a2 \\\[bias: 36\\\]\\)" 1 "original" } } */
/* { dg-final { scan-tree-dump-times "use_device_ptr\\(p \\\[bias: 12\\\]\\)" 1 "original" } } */
/* { dg-final { scan-tree-dump-times "use_device_addr\\(array \\\[bias: " 3 "original" } } */
/* { dg-final { scan-tree-dump-times "use_device_ptr\\(p \\\[bias: " 2 "original" } } */
/* { dg-final { scan-tree-dump-times "use_device_ptr\\(pa \\\[bias: " 1 "original" } } */
