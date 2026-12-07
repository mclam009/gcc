/* { dg-do compile } */
/* { dg-options "-fopenmp -O2" } */

/* The bias of a firstprivate pointer with iterators is a temporary that is
   assigned before the iterator loops: in a parallel or task region the
   region did not know it, and the compiler crashed.  */

void
f (int *buf)
{
#pragma omp parallel
  {
    int *p = buf;
#pragma omp target map(iterator(it = 1:8), tofrom: p[it])
    p[1] = 1;
  }
}

void
g (int *buf)
{
#pragma omp task
  {
    int *p = buf;
#pragma omp target map(iterator(it = 1:8), tofrom: p[it])
    p[1] = 1;
  }
}
