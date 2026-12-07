/* { dg-do compile } */
/* { dg-options "-fopenmp -O2 -fdump-tree-omplower" } */

/* Constructs with iterators in parallel and task regions: the region that
   encloses the construct did not know the temporaries of the loops that
   expand the iterators (error marks in the lowered code, and a compiler
   crash for a pointer that the parallel region gets as firstprivate).  */

void
f1 (int *p)
{
#pragma omp parallel
#pragma omp target map(iterator(it = 1:8), tofrom: p[it])
  p[1] = 1;
}

void
f2 (int **x)
{
#pragma omp parallel
  {
#pragma omp target data map(iterator(it = 0:4), tofrom: x[it][0:2])
    ;
#pragma omp target update to(iterator(it = 0:4): x[it][0:2])
  }
}

void
f3 (int **x)
{
#pragma omp task
  {
#pragma omp target enter data map(iterator(it = 0:4), to: x[it][0:2])
#pragma omp target exit data map(iterator(it = 0:4), from: x[it][0:2])
  }
}

/* { dg-final { scan-tree-dump-not "<<< error >>>" "omplower" } } */
