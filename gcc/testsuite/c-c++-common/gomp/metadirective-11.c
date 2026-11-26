/* { dg-do compile } */

/* The 'otherwise' directive of a metadirective whose 'when' clauses are all
   discarded at parse time is diagnosed like any other directive: the
   'error' directive with at(compilation) is an error, and a directive that
   needs a loop still checks for it.  (Both used to vanish without a word.)  */

int a[64];

void
f1 (void)
{
  #pragma omp metadirective when (implementation={vendor(nvidia)}: nothing) \
			    otherwise (error at(compilation) message ("stop")) /* { dg-error "'pragma omp error' encountered: stop" } */
  ;
}

void
f2 (void)
{
  #pragma omp metadirective when (implementation={vendor(nvidia)}: nothing) \
			    otherwise (parallel for)
  a[0] = 1; /* { dg-error "loop nest expected before" } */
}
