/* { dg-do run } */

/* The host fallback of the target entry points, called directly with a
   target variables table whose second entry has size SIZE_MAX.  In a call
   with GOMP_TARGET_FLAG_ITERATOR_MAPS, as the compiler makes it, that entry
   is a map with iterators (host address: the iterator array), and the region
   function must get the host address of the first map that the iterator
   expands to, NULL when the iterator has no iterations, and the other entries
   as they were.  In a call without it (from GCC 16.2 or earlier, and through
   GOMP_target, the old entry point) the entry can also be a pointer whose
   bias is -1 (host address: that of the pointer), and the region must get the
   table as it is.  With GOMP_TARGET_FLAG_NOWAIT, GOMP_target_ext creates a
   target task that falls back to the host when it runs
   (gomp_target_task_fn).  */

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
#define GOMP_TARGET_FLAG_ITERATOR_MAPS (1U << 30)
#define MAP_TOFROM 3
#define MAP_POINTER 4

static int a, b, c, d;
static int result_ok;
static void *expected[3];

/* A pointer whose bias is -1, followed by what the host fallback took for
   the address of the first map when it took the pointer for an iterator
   array.  */
static char buf[8];
static struct { char *p; void *next; } s = { buf + 1, &c };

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
  unsigned char kinds_old[3] = { MAP_TOFROM, MAP_POINTER, MAP_TOFROM };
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
  GOMP_target_ext (GOMP_DEVICE_HOST_FALLBACK, region, 3, hostaddrs, sizes, kinds, GOMP_TARGET_FLAG_ITERATOR_MAPS,
		   NULL, args);
  if (!result_ok || hostaddrs[1] != iter2)
    abort ();

  /* No iterations: the entry is NULL.  */
  hostaddrs[1] = iter0;
  expected[1] = NULL;
  result_ok = 0;
  GOMP_target_ext (GOMP_DEVICE_HOST_FALLBACK, region, 3, hostaddrs, sizes, kinds, GOMP_TARGET_FLAG_ITERATOR_MAPS,
		   NULL, args);
  if (!result_ok || hostaddrs[1] != iter0)
    abort ();

  /* Without any map with iterators nothing changes (the table is passed on
     as it is).  */
  sizes[1] = sizeof (int);
  hostaddrs[1] = &b;
  expected[1] = &b;
  result_ok = 0;
  GOMP_target_ext (GOMP_DEVICE_HOST_FALLBACK, region, 3, hostaddrs, sizes, kinds, GOMP_TARGET_FLAG_ITERATOR_MAPS,
		   NULL, args);
  if (!result_ok)
    abort ();

  /* A deferred task, with its own copy of the table, which falls back to the
     host when it runs at the taskwait.  */
  sizes[1] = SIZE_MAX;
  hostaddrs[1] = iter2;
  expected[1] = &a;
  result_ok = 0;
  GOMP_target_ext (GOMP_DEVICE_HOST_FALLBACK, region, 3, hostaddrs, sizes, kinds,
		   GOMP_TARGET_FLAG_ITERATOR_MAPS | GOMP_TARGET_FLAG_NOWAIT, NULL, args);
#pragma omp taskwait
  if (!result_ok)
    abort ();

  hostaddrs[1] = iter0;
  expected[1] = NULL;
  result_ok = 0;
  GOMP_target_ext (GOMP_DEVICE_HOST_FALLBACK, region, 3, hostaddrs, sizes, kinds,
		   GOMP_TARGET_FLAG_ITERATOR_MAPS | GOMP_TARGET_FLAG_NOWAIT, NULL, args);
#pragma omp taskwait
  if (!result_ok)
    abort ();

  /* Without the flag, the second entry is the pointer of an array section
     that starts one element before where it points: the region gets its
     address, through both entry points and from a deferred task.  */
  kinds[1] = MAP_POINTER;
  hostaddrs[1] = &s.p;
  expected[1] = &s.p;
  result_ok = 0;
  GOMP_target (GOMP_DEVICE_HOST_FALLBACK, region, NULL, 3, hostaddrs, sizes, kinds_old);
  if (!result_ok)
    abort ();

  result_ok = 0;
  GOMP_target_ext (GOMP_DEVICE_HOST_FALLBACK, region, 3, hostaddrs, sizes, kinds, 0, NULL, args);
  if (!result_ok)
    abort ();

  result_ok = 0;
  GOMP_target_ext (GOMP_DEVICE_HOST_FALLBACK, region, 3, hostaddrs, sizes, kinds, GOMP_TARGET_FLAG_NOWAIT, NULL,
		   args);
#pragma omp taskwait
  if (!result_ok || s.p != buf + 1)
    abort ();

  return 0;
}
