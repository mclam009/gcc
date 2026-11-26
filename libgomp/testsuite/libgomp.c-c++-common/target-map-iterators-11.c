/* { dg-do run } */

/* Deferred target tasks with map iterators whose creating function returns
   before they run: depend chains, several maps and several iterators in one
   construct, members of structures, target update and enter/exit data with
   iterators, and a taskgroup around them.  The expansion of a map with
   iterators is held in temporaries of the creating function (the iterator
   arrays, and the pointers that the compiler makes for the base of an array
   section), which a deferred task must not read after the function returned:
   each function below is followed by a call that overwrites its stack.  The
   mapped variables are file-scope, so they are shared in the target tasks
   (OpenMP 5.2, 13.8).  */

#include <omp.h>
#include <stdint.h>
#include <stdlib.h>

#define DIM 16

static int *x[DIM];
static int *y[DIM];
static int *z[DIM];
static struct { int v; int pad; } st[DIM];
static int sum;

/* Overwrites the stack where the frames of the launch functions were.  */

static int __attribute__ ((noinline))
clobber (int depth)
{
  volatile uintptr_t junk[8 * DIM];
  for (int i = 0; i < 8 * DIM; i++)
    junk[i] = (uintptr_t) -1 / 3;
  return depth ? clobber (depth - 1) + (int) junk[1] : (int) junk[2];
}

static void __attribute__ ((noinline))
launch_depend (void)
{
#pragma omp target map(iterator(it = 0:DIM), tofrom: x[it][:1]) nowait depend(out: x)
  for (int i = 0; i < DIM; i++)
    x[i][0] += 100;
#pragma omp target map(iterator(it = 0:DIM), tofrom: x[it][:1]) nowait depend(inout: x)
  for (int i = 0; i < DIM; i++)
    x[i][0] *= 2;
}

static void __attribute__ ((noinline))
launch_two_iterators (void)
{
#pragma omp target map(iterator(i = 0:DIM), tofrom: x[i][:1]) map(iterator(j = 0:DIM), to: y[j][:1]) \
		   map(iterator(k = 0:DIM), from: z[k][:1]) nowait depend(in: x)
  for (int i = 0; i < DIM; i++)
    z[i][0] = x[i][0] + y[i][0];
}

static void __attribute__ ((noinline))
launch_members (void)
{
#pragma omp target map(iterator(it = 0:DIM), tofrom: st[it].v) map(tofrom: sum) nowait
  {
    for (int i = 0; i < DIM; i++)
      st[i].v += 3;
    sum += 5;
  }
}

/* libgomp defers target update, enter data and exit data only with nowait and
   depend clauses, and only while a task that they depend on has not
   completed: each function creates one first, and the exit data depends on
   the enter data.  */

static void __attribute__ ((noinline))
launch_update (void)
{
#pragma omp target nowait depend(out: y, z)
  ;
#pragma omp target update to(iterator(it = 0:DIM): y[it][:1]) nowait depend(inout: y)
#pragma omp target update from(iterator(it = 0:DIM): z[it][:1]) nowait depend(inout: z)
}

static void __attribute__ ((noinline))
launch_enter_exit (void)
{
#pragma omp target nowait depend(out: y)
  ;
#pragma omp target enter data map(iterator(it = 0:DIM), to: y[it][:1]) nowait depend(inout: y)
#pragma omp target exit data map(iterator(it = 0:DIM), from: y[it][:1]) nowait depend(inout: y)
}

static void __attribute__ ((noinline))
launch_if0 (void)
{
#pragma omp target map(iterator(it = 0:DIM), tofrom: x[it][:1]) nowait if(0)
  for (int i = 0; i < DIM; i++)
    x[i][0] += 1;
}

static void __attribute__ ((noinline))
launch_zero (void)
{
#pragma omp target map(iterator(it = 0:0), tofrom: x[it][:1]) map(tofrom: sum) nowait /* { dg-warning "iteration count is zero" } */
  sum += 7;
}

int
main (void)
{
  for (int i = 0; i < DIM; i++)
    {
      x[i] = (int *) malloc (sizeof (int));
      *x[i] = i;
      y[i] = (int *) malloc (sizeof (int));
      *y[i] = 1000 + i;
      z[i] = (int *) malloc (sizeof (int));
      *z[i] = -1;
      st[i].v = i;
      st[i].pad = -9;
    }

  /* A chain of dependent tasks.  */
  launch_depend ();
  clobber (4);
#pragma omp taskwait
  for (int i = 0; i < DIM; i++)
    if (*x[i] != (i + 100) * 2)
      abort ();

  /* Three maps with iterators, in a task that depends on nothing pending.  */
  launch_two_iterators ();
  clobber (4);
#pragma omp taskwait
  for (int i = 0; i < DIM; i++)
    if (*z[i] != (i + 100) * 2 + 1000 + i)
      abort ();

  /* Structure members and an ordinary map.  */
  launch_members ();
  clobber (4);
#pragma omp taskwait
  for (int i = 0; i < DIM; i++)
    if (st[i].v != i + 3 || st[i].pad != -9)
      abort ();
  if (sum != 5)
    abort ();

  /* Deferred updates and enter/exit data: they get copies of their maps, but
     without a device they do nothing with them, so only a device can show
     that they need the copies.  */
  launch_update ();
  clobber (4);
#pragma omp taskwait
  launch_enter_exit ();
  clobber (4);
#pragma omp taskwait
  for (int i = 0; i < DIM; i++)
    if (*y[i] != 1000 + i || *z[i] != (i + 100) * 2 + 1000 + i)
      abort ();

  /* if(0).  */
  launch_if0 ();
  clobber (4);
#pragma omp taskwait
  for (int i = 0; i < DIM; i++)
    if (*x[i] != (i + 100) * 2 + 1)
      abort ();

  /* No iterations at all.  */
  launch_zero ();
  clobber (4);
#pragma omp taskwait
  if (sum != 12)
    abort ();

  /* Several deferred tasks of different functions at once, waited for by a
     taskgroup (and one by one on the way: depend only inside each).  */
#pragma omp taskgroup
  {
    launch_depend ();
    launch_members ();
    clobber (4);
  }
  for (int i = 0; i < DIM; i++)
    if (*x[i] != ((i + 100) * 2 + 1 + 100) * 2 || st[i].v != i + 6)
      abort ();
  if (sum != 17)
    abort ();

  for (int i = 0; i < DIM; i++)
    {
      free (x[i]);
      free (y[i]);
      free (z[i]);
    }
  return 0;
}
