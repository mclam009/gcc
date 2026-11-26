/* { dg-do run } */

/* A map through an element of an array of pointers, x[2][0:1], has a
   GOMP_MAP_POINTER entry for the array, whose host address is that of a
   pointer that holds the address of the array.  A deferred target task may
   run after the encountering function has returned.  For an array with
   static storage the pointer is static; for an automatic array of the
   encountering function a temporary of that function lives as long as the
   array; for an array that the encountering task reaches through its data,
   the temporary dies with the task, and the target task gets a copy of it
   (target-map-iterators-14.c has the file-scope array).  */

#include <stdint.h>
#include <stdlib.h>

#define DIM 8

static int *gx[DIM];

static void __attribute__ ((noinline))
launch_static (void)
{
  static int *lx[DIM];
  for (int i = 0; i < DIM; i++)
    lx[i] = gx[i];
#pragma omp target map(tofrom: lx[3][0:1]) nowait
  lx[3][0] += 300;
}

/* Overwrites the stack where the frames of the launch functions and of the
   encountering task were.  */

static int __attribute__ ((noinline))
clobber (int depth)
{
  volatile uintptr_t junk[8 * DIM];
  for (int i = 0; i < 8 * DIM; i++)
    junk[i] = (uintptr_t) -1 / 3;
  return depth ? clobber (depth - 1) + (int) junk[1] : (int) junk[2];
}

static void __attribute__ ((noinline))
automatic (void)
{
  int *ax[DIM];
  for (int i = 0; i < DIM; i++)
    ax[i] = gx[i];
#pragma omp target map(tofrom: ax[4][0:1]) nowait
  ax[4][0] += 400;
  clobber (4);
#pragma omp taskwait
}

static void
check (int k3, int k4, int k5)
{
  for (int i = 0; i < DIM; i++)
    if (*gx[i] != (i == 3 ? k3 : i == 4 ? k4 : i == 5 ? k5 : i))
      abort ();
}

int
main (void)
{
  int *px[DIM];

  for (int i = 0; i < DIM; i++)
    {
      gx[i] = (int *) malloc (sizeof (int));
      *gx[i] = i;
      px[i] = gx[i];
    }

  launch_static ();
  clobber (4);
#pragma omp taskwait
  check (303, 4, 5);

  automatic ();
  check (303, 404, 5);

  /* The target task is a child of the explicit task, which can complete
     before it runs: the taskgroup waits for it.  The second task, queued
     before the target task, is likely to run in between and to overwrite
     the stack where the frame of the first one was.  */
#pragma omp taskgroup
  {
#pragma omp task shared(px)
    {
#pragma omp target map(tofrom: px[5][0:1]) nowait
      px[5][0] += 500;
    }
#pragma omp task
    clobber (4);
  }
  check (303, 404, 505);

  for (int i = 0; i < DIM; i++)
    free (gx[i]);
  return 0;
}
