/* { dg-do run } */

/* The host fallback of the target entry points, called directly with a
   target variables table whose second entry is a map with iterators (host
   address: the iterator array, size SIZE_MAX, as the compiler lays it out).
   The region function must get the host address of the first map that the
   iterator expands to, NULL when the iterator has no iterations, and the
   other entries as they were.  GOMP_target is the old entry point,
   GOMP_target_ext the one that the compiler uses, and with
   GOMP_TARGET_FLAG_NOWAIT it creates a target task that falls back to the
   host when it runs (gomp_target_task_fn).  */

#include <stdint.h>
#include <stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif
extern void GOMP_target (int, void (*) (void *), const void *, size_t, void **, size_t *, unsigned char *);
extern void GOMP_target_ext (int, void (*) (void *), size_t, void **, size_t *, unsigned short *, unsigned int,
			     void **, void **);
#ifdef __cplusplus
}
#endif

#define GOMP_DEVICE_HOST_FALLBACK (-2)
#define GOMP_TARGET_FLAG_NOWAIT 1
#define MAP_TOFROM 3

static int a, b, c, d;
static int result_ok;
static void *expected[3];

/* The region function: HOSTADDRS is what the fallback passes.  */

static void
region (void *p)
{
  void **hostaddrs = (void **) p;
  result_ok = (hostaddrs[0] == expected[0] && hostaddrs[1] == expected[1] && hostaddrs[2] == expected[2]);
}

/* An iterator array: the count, then (address, size) pairs.  */

static uintptr_t iter2[1 + 2 * 2];
static uintptr_t iter0[1];

static void
setup (void)
{
  iter2[0] = 2;
  iter2[1] = (uintptr_t) &a;
  iter2[2] = sizeof (int);
  iter2[3] = (uintptr_t) &b;
  iter2[4] = sizeof (int);
  iter0[0] = 0;
}

int
main (void)
{
  void *hostaddrs[3];
  size_t sizes[3] = { sizeof (int), SIZE_MAX, sizeof (int) };
  unsigned char kinds_old[3] = { MAP_TOFROM, MAP_TOFROM, MAP_TOFROM };
  unsigned short kinds[3] = { MAP_TOFROM, MAP_TOFROM, MAP_TOFROM };
  void *args[1] = { NULL };

  setup ();

  /* Two iterations: the second entry becomes the address of A.  */
  hostaddrs[0] = &c;
  hostaddrs[1] = iter2;
  hostaddrs[2] = &d;
  expected[0] = &c;
  expected[1] = &a;
  expected[2] = &d;

  result_ok = 0;
  GOMP_target (GOMP_DEVICE_HOST_FALLBACK, region, NULL, 3, hostaddrs, sizes, kinds_old);
  if (!result_ok || hostaddrs[1] != iter2)
    abort ();

  result_ok = 0;
  GOMP_target_ext (GOMP_DEVICE_HOST_FALLBACK, region, 3, hostaddrs, sizes, kinds, 0, NULL, args);
  if (!result_ok || hostaddrs[1] != iter2)
    abort ();

  /* No iterations: the entry is NULL.  */
  hostaddrs[1] = iter0;
  expected[1] = NULL;
  result_ok = 0;
  GOMP_target (GOMP_DEVICE_HOST_FALLBACK, region, NULL, 3, hostaddrs, sizes, kinds_old);
  if (!result_ok || hostaddrs[1] != iter0)
    abort ();

  result_ok = 0;
  GOMP_target_ext (GOMP_DEVICE_HOST_FALLBACK, region, 3, hostaddrs, sizes, kinds, 0, NULL, args);
  if (!result_ok || hostaddrs[1] != iter0)
    abort ();

  /* Without any map with iterators nothing changes (the table is passed on
     as it is).  */
  sizes[1] = sizeof (int);
  hostaddrs[1] = &b;
  expected[1] = &b;
  result_ok = 0;
  GOMP_target_ext (GOMP_DEVICE_HOST_FALLBACK, region, 3, hostaddrs, sizes, kinds, 0, NULL, args);
  if (!result_ok)
    abort ();

  /* A deferred task: the table is copied into the task, and its iterator
     array too, so that the caller's may be overwritten at once.  */
  sizes[1] = SIZE_MAX;
  hostaddrs[1] = iter2;
  expected[1] = &a;
  result_ok = 0;
  GOMP_target_ext (GOMP_DEVICE_HOST_FALLBACK, region, 3, hostaddrs, sizes, kinds, GOMP_TARGET_FLAG_NOWAIT, NULL,
		   args);
#pragma omp taskwait
  if (!result_ok)
    abort ();

  sizes[1] = SIZE_MAX;
  hostaddrs[1] = iter0;
  expected[1] = NULL;
  result_ok = 0;
  GOMP_target_ext (GOMP_DEVICE_HOST_FALLBACK, region, 3, hostaddrs, sizes, kinds, GOMP_TARGET_FLAG_NOWAIT, NULL,
		   args);
#pragma omp taskwait
  if (!result_ok)
    abort ();

  return 0;
}
