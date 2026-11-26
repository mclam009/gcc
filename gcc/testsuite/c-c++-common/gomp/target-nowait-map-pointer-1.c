/* { dg-do compile } */
/* { dg-additional-options "-fdump-tree-omplower" } */

/* The GOMP_MAP_POINTER entry of a map through an element of an array of
   pointers (x[2][0:1]) holds the address of a pointer that holds the address
   of the array.  A deferred target task (nowait) may outlive the encountering
   function, so that pointer is static for an array with static storage, and
   a temporary of the function for an automatic array of the function, which
   the task cannot outlive.  Only for an array reached through the data of an
   enclosing region is the entry passed as a map with iterators of one
   iteration ({1, address, bias}), of which the task gets a copy: the libgomp
   of GCC 16.2 does not expand that for the host fallback.  */

#define DIM 4

int *gx[DIM];
int s;

void
file_scope (void)
{
#pragma omp target map(tofrom: gx[2][0:1]) nowait
  gx[2][0] += 1;
}

void
local_static (void)
{
  static int *lx[DIM];
#pragma omp target map(tofrom: lx[2][0:1]) nowait
  lx[2][0] += 1;
}

void
automatic (void)
{
  int *ax[DIM];
  for (int i = 0; i < DIM; i++)
    ax[i] = &s;
#pragma omp target map(tofrom: ax[2][0:1]) nowait
  ax[2][0] += 1;
#pragma omp taskwait
}

void
shared_in_parallel (void)
{
  int *px[DIM];
  for (int i = 0; i < DIM; i++)
    px[i] = &s;
#pragma omp parallel shared(px)
#pragma omp single nowait
  {
#pragma omp target map(tofrom: px[2][0:1]) nowait
    px[2][0] += 1;
  }
}

void
without_nowait (void)
{
#pragma omp target map(tofrom: gx[2][0:1])
  gx[2][0] += 1;
}

/* { dg-final { scan-tree-dump-times "omp_iter_data\\.\[0-9\]+\\\[0\\\] = 1B;" 1 "omplower" } } */
/* { dg-final { scan-tree-dump-times "\\.px = &omp_iter_data\\.\[0-9\]+;" 1 "omplower" } } */
/* { dg-final { scan-tree-dump-times "\\.gx = &\\.omp_array_addr\\.\[0-9\]+;" 1 "omplower" } } */
/* { dg-final { scan-tree-dump-times "\\.gx = &D\\.\[0-9\]+;" 1 "omplower" } } */
/* { dg-final { scan-tree-dump-times "\\.lx = &\\.omp_array_addr\\.\[0-9\]+;" 1 "omplower" } } */
/* { dg-final { scan-tree-dump-times "\\.ax = &D\\.\[0-9\]+;" 1 "omplower" } } */
/* { dg-final { scan-tree-dump-not "\\.(gx|lx|ax) = &omp_iter_data" "omplower" } } */
