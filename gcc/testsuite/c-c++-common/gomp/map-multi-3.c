/* { dg-do compile } */
/* { dg-additional-options "-fdump-tree-original" } */

/* Several map clauses for the same variable (OpenMP 5.0) in combination with
   map iterators.  This used to ICE in install_var_field (omp-low.cc) when
   the variable was an array of pointers mapped both as a whole and through an
   iterator, and a second map of the same variable in the same construct was
   rejected ("appears more than once in map clauses").  It needs no offload
   device.  (The sections are written [0:n]: C++26 reads '[:' as one token.)  */

#define DIM 16

int *x[DIM], *y[DIM];
int s;

/* The array mapped once through an iterator and once as a whole.  */

void
a1 (void)
{
#pragma omp target map (iterator(it = 0:DIM), tofrom: x[it][0:1]) map (to: x)
  s++;
}

/* The same variable twice as a whole (merged into tofrom), plus iterator.  */

void
a2 (void)
{
#pragma omp target data map (iterator(it = 0:DIM), to: x[it][0:1]) map (from: x) map (to: x)
  s++;
}

/* Two iterators over the same variable.  */

void
a3 (void)
{
#pragma omp target map (iterator(it = 0:DIM), to: x[it][0:1]) map (iterator(jt = 0:DIM), from: x[jt][0:1])
  s++;
}

/* Two variables, each mapped through its own iterator and as a whole.  */

void
a4 (void)
{
#pragma omp target map (iterator(it = 0:DIM), tofrom: x[it][0:1]) map (iterator(jt = 0:DIM), tofrom: y[jt][0:1]) \
		   map (to: x) map (from: y)
  s++;
}

/* The unstructured constructs.  */

void
a5 (void)
{
#pragma omp target enter data map (iterator(it = 0:DIM), to: x[it][0:1]) map (to: x)
#pragma omp target exit data map (iterator(it = 0:DIM), from: x[it][0:1])
}

/* A map with modifiers before the iterator maps, and the whole array twice.  */

void
a6 (void)
{
#pragma omp target map (to: x) map (from: x) map (always, to: x[0][0:1]) map (iterator(it = 0:DIM), tofrom: x[it][0:1])
  s++;
}

/* A pointer parameter and its section.  */

void
a7 (int *p[DIM])
{
#pragma omp target map (iterator(it = 0:DIM), tofrom: p[it][0:1]) map (to: p[0:DIM])
  s++;
}

/* { dg-final { scan-tree-dump-times "#pragma omp target map" 5 "original" } } */
/* { dg-final { scan-tree-dump-times "#pragma omp target data map" 1 "original" } } */
/* { dg-final { scan-tree-dump-times "#pragma omp target enter data map" 1 "original" } } */
/* { dg-final { scan-tree-dump-times "#pragma omp target exit data map" 1 "original" } } */
/* The two plain maps of a2 are one, tofrom.  */
/* { dg-final { scan-tree-dump-times "target data map\\(tofrom:x\\)" 1 "original" } } */
/* Iterator maps are kept (one expanded set per iterator and variable).  */
/* { dg-final { scan-tree-dump "map\\(iterator\\(int it=0:16:1\\):tofrom:" "original" } } */
