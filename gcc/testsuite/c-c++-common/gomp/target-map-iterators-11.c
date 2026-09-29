/* { dg-do compile } */

/* Map clauses with an iterator whose number of iterations is not known at
   compile time are not implemented.  After the sorry the clauses kept their
   iterators without the array of the expanded values, which the gimplifier
   read (a segmentation fault), among other places to find whether the
   iterators of the GOMP_MAP_POINTER map of an array of pointers had any
   iterations.  */

int *x[8];
int a[8];

void
f (int n)
{
  #pragma omp target map(iterator(i = 0:n), tofrom: x[i][0:1]) /* { dg-message "sorry, unimplemented: dynamic iterator sizes not implemented yet" } */
  ;
}

void
g (int n)
{
  #pragma omp target map(iterator(i = 0:n), tofrom: a[i]) /* { dg-message "sorry, unimplemented: dynamic iterator sizes not implemented yet" } */
  a[0]++;
}

void
h (int s, int *p)
{
  #pragma omp target map(iterator(i = 0:4:s), to: p[i]) nowait /* { dg-message "sorry, unimplemented: dynamic iterator sizes not implemented yet" } */
  ;
}
