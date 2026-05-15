/* { dg-do compile } */
/* { dg-additional-options "-fdump-tree-original" } */

/* Map clauses for the same variable with map types that 'target enter data'
   and 'target exit data' allow are merged, and the merged 'tofrom' becomes
   'to' and 'from' respectively.  The map types that these directives do not
   allow are in map-multi-6.c.  */

int x, y, z;

void
f (void)
{
  #pragma omp target enter data map(to: x) map(tofrom: x) map(alloc: x)
  #pragma omp target enter data map(alloc: y) map(to: y)
  #pragma omp target enter data map(present, alloc: z) map(present, tofrom: z)
  #pragma omp target exit data map(from: x) map(tofrom: x)
  #pragma omp target exit data map(always, tofrom: y) map(always, from: y)
  #pragma omp target exit data map(release: z) map(release: z)
}

/* { dg-final { scan-tree-dump-times "#pragma omp target enter data map\\(to:x\\)\[\r\n\]" 1 "original" } } */
/* { dg-final { scan-tree-dump-times "#pragma omp target enter data map\\(to:y\\)\[\r\n\]" 1 "original" } } */
/* { dg-final { scan-tree-dump-times "#pragma omp target enter data map\\(present,to:z\\)\[\r\n\]" 1 "original" } } */
/* { dg-final { scan-tree-dump-times "#pragma omp target exit data map\\(from:x\\)\[\r\n\]" 1 "original" } } */
/* { dg-final { scan-tree-dump-times "#pragma omp target exit data map\\(always,from:y\\)\[\r\n\]" 1 "original" } } */
/* { dg-final { scan-tree-dump-times "#pragma omp target exit data map\\(release:z\\)\[\r\n\]" 1 "original" } } */
