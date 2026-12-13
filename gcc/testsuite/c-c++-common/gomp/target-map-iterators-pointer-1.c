/* { dg-do compile } */
/* { dg-additional-options "-fdump-tree-gimple" } */

/* A pointer iterator that several list items of a map, to or from clause
   share is finished once.  Finishing it for each of the clauses that the
   list makes converted its step to bytes again, so the clause visited a
   fraction of the iterations (a step of 32 bytes instead of 8 here).  */

int a[8], b[8];

void
f (void)
{
  #pragma omp target map(iterator(int *it = &a[0]:&a[8]:2), \
			 tofrom: it[0:1], b[it - a])
    a[0]++;
  #pragma omp target update to(iterator(int *it = &a[1]:&a[8]:2): \
			       it[0:1], b[it - a])
  #pragma omp target update from(iterator(int *it = &a[0]:&a[8]:4): \
				 it[0:1], b[it - a], b[it - a + 1])
}

/* { dg-final { scan-tree-dump-times "map\\(iterator\\(int \\* it=&a.0.:&a.8.:8, " 2 "gimple" } } */
/* { dg-final { scan-tree-dump-times "to\\(iterator\\(int \\* it=&a.1.:&a.8.:8, " 2 "gimple" } } */
/* { dg-final { scan-tree-dump-times "from\\(iterator\\(int \\* it=&a.0.:&a.8.:16, " 3 "gimple" } } */
/* { dg-final { scan-tree-dump-times "it = it \\+ 8;" 2 "gimple" } } */
/* { dg-final { scan-tree-dump-times "it = it \\+ 16;" 1 "gimple" } } */
