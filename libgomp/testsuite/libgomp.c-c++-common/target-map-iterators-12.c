/* { dg-do run } */

/* A deferred target task gets copies of the iterator arrays of its maps, and
   of the pointers that the compiler makes for the base of an array section
   (the iterator array of a GOMP_MAP_POINTER entry holds their addresses): the
   table is laid out by hand and overwritten after GOMP_target_ext returned.
   Outside a parallel region the task runs in the encountering thread at the
   taskwait, so the overwriting always comes first.  Every table has an
   ordinary map around the maps with iterators.  Without
   GOMP_TARGET_FLAG_ITERATOR_MAPS (a program of GCC 16.2 or earlier) an entry
   of size SIZE_MAX can be a pointer whose bias is -1, whose value is no
   iteration count: the task gets the table as it is.  */

#include <stdint.h>
#include <stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif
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

static int a, b, c, d, e, f;
static int result_ok;
static void *expected[3];
static void *seen_pointee[3];
static char buf[8];
static struct { char *p; } s = { buf + 1 };

/* The host fallback passes the table with the iterator entries replaced by
   the first expanded host address.  Entries 0 and 2 are plain.  */

static void
region_plain (void *p)
{
  void **hostaddrs = (void **) p;
  result_ok = (hostaddrs[0] == expected[0] && hostaddrs[1] == expected[1] && hostaddrs[2] == expected[2]);
}

/* For a GOMP_MAP_POINTER entry the first expanded address is that of a
   pointer, which must still hold what it held when the task was created.  */

static void
region_pointer (void *p)
{
  void **hostaddrs = (void **) p;
  result_ok = (hostaddrs[0] == expected[0] && hostaddrs[2] == expected[2] && hostaddrs[1] != NULL
	       && *(void **) hostaddrs[1] == expected[1]);
}

int
main (void)
{
  void *hostaddrs[3];
  size_t sizes[3] = { sizeof (int), SIZE_MAX, sizeof (int) };
  unsigned short kinds[3] = { MAP_TOFROM, MAP_TOFROM, MAP_TOFROM };
  void *args[1] = { NULL };
  uintptr_t iter[1 + 2 * 3];
  void *ptr[3];

  /* An iterator array of three maps; the first one is what the region gets.  */
  iter[0] = 3;
  iter[1] = (uintptr_t) &a;
  iter[2] = sizeof (int);
  iter[3] = (uintptr_t) &b;
  iter[4] = sizeof (int);
  iter[5] = (uintptr_t) &c;
  iter[6] = sizeof (int);
  hostaddrs[0] = &d;
  hostaddrs[1] = iter;
  hostaddrs[2] = &e;
  expected[0] = &d;
  expected[1] = &a;
  expected[2] = &e;

  result_ok = 0;
  GOMP_target_ext (GOMP_DEVICE_HOST_FALLBACK, region_plain, 3, hostaddrs, sizes, kinds,
		   GOMP_TARGET_FLAG_ITERATOR_MAPS | GOMP_TARGET_FLAG_NOWAIT, NULL, args);
  /* The task has not run yet; the caller's arrays are not the task's.  */
  iter[0] = 1;
  iter[1] = (uintptr_t) &f;
  hostaddrs[0] = &f;
  hostaddrs[1] = &f;
  hostaddrs[2] = &f;
#pragma omp taskwait
  if (!result_ok)
    abort ();

  /* The same with GOMP_MAP_POINTER: the iterator array holds addresses of
     pointers, and the pointers hold what they pointed to.  */
  ptr[0] = &a;
  ptr[1] = &b;
  ptr[2] = &c;
  iter[0] = 3;
  iter[1] = (uintptr_t) &ptr[0];
  iter[2] = sizeof (void *);
  iter[3] = (uintptr_t) &ptr[1];
  iter[4] = sizeof (void *);
  iter[5] = (uintptr_t) &ptr[2];
  iter[6] = sizeof (void *);
  hostaddrs[0] = &d;
  hostaddrs[1] = iter;
  hostaddrs[2] = &e;
  kinds[1] = MAP_POINTER;
  expected[0] = &d;
  expected[1] = &a;
  expected[2] = &e;

  result_ok = 0;
  GOMP_target_ext (GOMP_DEVICE_HOST_FALLBACK, region_pointer, 3, hostaddrs, sizes, kinds,
		   GOMP_TARGET_FLAG_ITERATOR_MAPS | GOMP_TARGET_FLAG_NOWAIT, NULL, args);
  ptr[0] = &f;
  ptr[1] = &f;
  ptr[2] = &f;
  iter[0] = 1;
  iter[1] = (uintptr_t) &f;
  hostaddrs[0] = &f;
  hostaddrs[1] = &f;
  hostaddrs[2] = &f;
#pragma omp taskwait
  if (!result_ok)
    abort ();

  /* Without the flag, a GOMP_MAP_POINTER entry of size SIZE_MAX is the
     pointer of an array section that starts one element before where it
     points: the region gets its address, from the task's copy of the
     table.  */
  hostaddrs[0] = &d;
  hostaddrs[1] = &s.p;
  hostaddrs[2] = &e;
  expected[0] = &d;
  expected[1] = &s.p;
  expected[2] = &e;

  result_ok = 0;
  GOMP_target_ext (GOMP_DEVICE_HOST_FALLBACK, region_plain, 3, hostaddrs, sizes, kinds, GOMP_TARGET_FLAG_NOWAIT, NULL,
		   args);
  hostaddrs[0] = &f;
  hostaddrs[1] = &f;
  hostaddrs[2] = &f;
#pragma omp taskwait
  if (!result_ok || s.p != buf + 1)
    abort ();

  return 0;
}
