/* { dg-do compile } */
/* { dg-additional-options "-fdump-tree-original" } */

/* When every 'when' clause of a metadirective can be discarded at parse time,
   the 'otherwise' (or 'default') clause is the only candidate left, and its
   directive must be applied whatever the directive is; only 'nothing' is
   dropped.  The selector of 'otherwise' is null, which the parser used to
   take for "the remaining candidate is nothing".  The device selectors are
   kind(fpga): with offloading enabled, kind(gpu) might match in an offloaded
   region, so it is not discarded at parse time.  */

void g (void);
int a[64];

/* Stand-alone directives.  */

void
standalone (void)
{
  #pragma omp metadirective when (implementation={vendor(nvidia)}: nothing) \
			    otherwise (barrier)
  ;
  #pragma omp metadirective when (implementation={vendor(nvidia)}: nothing) \
			    otherwise (taskwait)
  ;
  #pragma omp metadirective when (implementation={vendor(nvidia)}: nothing) \
			    otherwise (flush)
  ;
}

/* Directives with a body: each of them once.  */

void
with_body (void)
{
  #pragma omp metadirective when (implementation={vendor(nvidia)}: nothing) \
			    otherwise (task)
  g ();
  #pragma omp metadirective when (implementation={vendor(nvidia)}: nothing) \
			    otherwise (single)
  g ();
  #pragma omp metadirective when (user={condition(0)}: nothing) \
			    otherwise (critical)
  g ();
  #pragma omp metadirective when (device={kind(fpga)}: nothing) \
			    otherwise (taskgroup)
  g ();
  #pragma omp metadirective when (implementation={vendor(nvidia)}: nothing) \
			    otherwise (masked)
  g ();
}

/* Several 'when' clauses that are all discarded at parse time, and the
   deprecated spelling 'default'.  */

void
many_when (void)
{
  int i;
  #pragma omp metadirective when (user={condition(0)}: parallel)	\
			    when (device={kind(fpga)}: teams)		\
			    when (implementation={vendor(nvidia)}: target) \
			    otherwise (parallel for)
  for (i = 0; i < 64; i++)
    a[i] = i;
}

void
deprecated_default (void)
{
  #pragma omp metadirective when (implementation={vendor(nvidia)}: nothing) default (target) /* { dg-warning "deprecated" } */
  g ();
}

/* Inside a loop, and a combined construct.  */

void
in_loop (int n)
{
  int i, j;
  for (i = 0; i < n; i++)
    {
      #pragma omp metadirective when (implementation={vendor(nvidia)}: nothing) \
				otherwise (task)
      a[i] = i;
    }
  #pragma omp metadirective when (implementation={vendor(nvidia)}: nothing) \
			    otherwise (target teams distribute parallel for)
  for (j = 0; j < 64; j++)
    a[j] = j;
}

/* 'otherwise (nothing)' is still dropped: the statement stays, and no
   directive is added.  */

void
dropped (void)
{
  #pragma omp metadirective when (implementation={vendor(nvidia)}: parallel) \
			    otherwise (nothing)
  g ();
  #pragma omp metadirective otherwise (nothing)
  g ();
}

/* { dg-final { scan-tree-dump-times "__builtin_GOMP_barrier \\(\\)" 1 "original" } } */
/* { dg-final { scan-tree-dump-times "__builtin_GOMP_taskwait \\(\\)" 1 "original" } } */
/* { dg-final { scan-tree-dump-times "__sync_synchronize \\(\\)" 1 "original" } } */
/* { dg-final { scan-tree-dump-times "#pragma omp task\[^g\]" 2 "original" } } */
/* { dg-final { scan-tree-dump-times "#pragma omp single" 1 "original" } } */
/* { dg-final { scan-tree-dump-times "#pragma omp critical" 1 "original" } } */
/* { dg-final { scan-tree-dump-times "#pragma omp taskgroup" 1 "original" } } */
/* { dg-final { scan-tree-dump-times "#pragma omp masked" 1 "original" } } */
/* { dg-final { scan-tree-dump-times "#pragma omp target" 2 "original" } } */
/* { dg-final { scan-tree-dump-times "#pragma omp teams" 1 "original" } } */
/* { dg-final { scan-tree-dump-times "#pragma omp distribute" 1 "original" } } */
/* { dg-final { scan-tree-dump-times "#pragma omp parallel" 2 "original" } } */
/* { dg-final { scan-tree-dump-times "#pragma omp for" 2 "original" } } */
