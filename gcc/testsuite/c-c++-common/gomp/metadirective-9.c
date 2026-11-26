/* { dg-do compile } */
/* { dg-additional-options "-fdump-tree-original" } */

/* A metadirective whose 'when' clauses can all be discarded at parse time
   must still be replaced by its 'otherwise' directive, not by nothing.  */

#define N 100
int a[N];

void
f1 (void)
{
  int i;
  #pragma omp target
  {
    #pragma omp metadirective when (implementation={vendor(nvidia)}: teams) \
			      otherwise (teams)
    #pragma omp distribute
    for (i = 0; i < N; i++)
      a[i] = i;
  }
}

void
f2 (void)
{
  int i;
  #pragma omp metadirective when (implementation={vendor(nvidia)}: parallel) \
			    otherwise (parallel)
  #pragma omp for
  for (i = 0; i < N; i++)
    a[i] = i;
}

void
f3 (void)
{
  int i;
  #pragma omp metadirective otherwise (parallel for)
  for (i = 0; i < N; i++)
    a[i] = i;
}

/* Only an 'otherwise (nothing)' is dropped.  */

void
f4 (void)
{
  int i;
  #pragma omp metadirective when (implementation={vendor(nvidia)}: parallel for) \
			    otherwise (nothing)
  for (i = 0; i < N; i++)
    a[i] = i;
}

/* { dg-final { scan-tree-dump-times "#pragma omp teams" 1 "original" } } */
/* { dg-final { scan-tree-dump-times "#pragma omp distribute" 1 "original" } } */
/* { dg-final { scan-tree-dump-times "#pragma omp parallel" 2 "original" } } */
/* { dg-final { scan-tree-dump-times "#pragma omp for" 2 "original" } } */
