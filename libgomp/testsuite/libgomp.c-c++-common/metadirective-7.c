/* { dg-do run } */

/* When every 'when' clause of a metadirective is discarded at parse time, its
   'otherwise' directive is the one that runs, whatever the directive is
   (it was dropped, so that the body ran as if there were no directive).  */

#include <omp.h>
#include <stdlib.h>

#define N 256
#define NOTHING_MATCHES when (implementation={vendor(nvidia)}: nothing)

int a[N], level[N], data[8];

int
main (void)
{
  int i, cnt, in_final, nthr = 1, sum, expected;

  /* masked and single: the body runs once in a team of several threads (a
     dropped directive made every thread run it).  */
  cnt = 0;
  #pragma omp parallel num_threads(4)
  {
    #pragma omp single
    nthr = omp_get_num_threads ();
    #pragma omp metadirective NOTHING_MATCHES otherwise (masked)
    cnt++;
  }
  if (cnt != 1)
    abort ();

  cnt = 0;
  #pragma omp parallel num_threads(4)
  {
    #pragma omp metadirective NOTHING_MATCHES otherwise (single)
    cnt++;
  }
  if (cnt != 1)
    abort ();

  /* task final(1): the body is a final task, which omp_in_final sees.  */
  in_final = -1;
  #pragma omp metadirective NOTHING_MATCHES otherwise (task final(1) shared(in_final))
  in_final = omp_in_final ();
  #pragma omp taskwait
  if (in_final != 1)
    abort ();

  /* barrier: after it every thread's data is visible.  */
  for (i = 0; i < 8; i++)
    data[i] = 0;
  sum = 0;
  #pragma omp parallel num_threads(4)
  {
    int me = omp_get_thread_num (), j, s = 0;
    data[me] = me + 1;
    #pragma omp metadirective NOTHING_MATCHES otherwise (barrier)
    ;
    for (j = 0; j < omp_get_num_threads (); j++)
      s += data[j];
    #pragma omp critical
    sum += s;
  }
  expected = 0;
  for (i = 1; i <= nthr; i++)
    expected += i;
  if (sum != nthr * expected)
    abort ();

  /* parallel for: a team is made (omp_get_level), and the loop is shared.  */
  #pragma omp metadirective NOTHING_MATCHES otherwise (parallel for num_threads(4))
  for (i = 0; i < N; i++)
    {
      a[i] = i;
      level[i] = omp_get_level ();
    }
  for (i = 0; i < N; i++)
    if (a[i] != i || level[i] != 1)
      abort ();

  /* In a loop; a combined construct that falls back to the host.  */
  for (i = 0; i < N; i++)
    a[i] = 0;
  for (i = 0; i < N; i++)
    {
      #pragma omp metadirective NOTHING_MATCHES otherwise (task shared(a) firstprivate(i))
      a[i] = i + 1;
    }
  #pragma omp taskwait
  for (i = 0; i < N; i++)
    if (a[i] != i + 1)
      abort ();

  #pragma omp metadirective NOTHING_MATCHES otherwise (target teams distribute parallel for map(from: a))
  for (i = 0; i < N; i++)
    a[i] = 2 * i;
  for (i = 0; i < N; i++)
    if (a[i] != 2 * i)
      abort ();

  /* A matching 'when' of a directive that is not 'nothing' is not affected
     (the control case), and 'otherwise (nothing)' still leaves the body
     alone.  */
  cnt = 0;
  #pragma omp parallel num_threads(4)
  {
    #pragma omp metadirective when (user={condition(1)}: masked) otherwise (nothing)
    cnt++;
  }
  if (cnt != 1)
    abort ();
  cnt = 0;
  #pragma omp metadirective NOTHING_MATCHES otherwise (nothing)
  cnt++;
  if (cnt != 1)
    abort ();

  return 0;
}
