/* { dg-do compile } */
/* { dg-additional-options "-fdump-tree-gimple" } */

/* A map with iterators whose iterator has no iterations maps nothing.  A
   target region that uses the array of pointers of 'x[i][0:1]' reaches it
   through a pointer map, which then goes out of the iterator loops with a
   bias of 0, a plain GOMP_MAP_POINTER: on a device the array must be mapped,
   as it must be when the iterator has iterations or the list item has no
   iterator.  A region that does not use the array has no pointer map, only
   the maps with iterators of the section and its attach, which a device gets
   as null entries.  */

#define DIM 4

int *x[DIM];

void
f (void)
{
  int s = 0;

  /* x is not used: no pointer map.  */
#pragma omp target map(iterator(i = 0:0), tofrom: x[i][0:1]) map(tofrom: s) /* { dg-warning "iteration count is zero" } */
  s = 1;

  /* x is used: its pointer map goes out of the loops, with a bias of 0.  */
#pragma omp target map(iterator(i = 0:0), tofrom: x[i][0:1]) map(tofrom: s) /* { dg-warning "iteration count is zero" } */
  s = (x[1] != 0);

  /* With iterations, the pointer map stays in the loops.  */
#pragma omp target map(iterator(i = 0:2), tofrom: x[i][0:1]) map(tofrom: s)
  s = (x[1] != 0);
}

/* { dg-final { scan-tree-dump-times "pointer assign" 2 "gimple" } } */
/* { dg-final { scan-tree-dump-times "map\\(alloc:x \\\[pointer assign, bias: 0\\\]\\)" 1 "gimple" } } */
/* { dg-final { scan-tree-dump-times "map\\(iterator\\(int i=0:2:1, \[^)\]*\\):alloc:x \\\[pointer assign, bias: D\\.\[0-9\]+\\\]\\)" 1 "gimple" } } */
/* { dg-final { scan-tree-dump-times "map\\(iterator\\(int i=0:0:1, \[^)\]*\\):attach:x\\\[" 2 "gimple" } } */
