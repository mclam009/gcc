/* The runtime routines below must attach a host thread that has not used
   OpenACC yet to the device, as acc_malloc and acc_copyin do, instead of
   crashing on its missing device.  Each one is the first OpenACC call of a
   new thread here, on data that the main thread mapped.  */

#include <openacc.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define N 32

enum
{
  FREE,
  MEMCPY_TO, MEMCPY_TO_ASYNC,
  MEMCPY_FROM, MEMCPY_FROM_ASYNC,
  MEMCPY_DEV, MEMCPY_DEV_ASYNC,
  DELETE, DELETE_ASYNC, DELETE_FINALIZE, DELETE_FINALIZE_ASYNC,
  COPYOUT, COPYOUT_ASYNC, COPYOUT_FINALIZE, COPYOUT_FINALIZE_ASYNC,
  UNMAP,
  ATTACH, ATTACH_ASYNC,
  DETACH, DETACH_ASYNC, DETACH_FINALIZE, DETACH_FINALIZE_ASYNC
};

struct s
{
  int *p;
};

static int h1[N], h2[N];
static void *d1, *d2;
static struct s st;

static void *
call (void *arg)
{
  const size_t sz = sizeof h1;
  void **pp = (void **) &st.p;

  switch ((int) (intptr_t) arg)
    {
    case FREE: acc_free (d1); break;
    case MEMCPY_TO: acc_memcpy_to_device (d1, h1, sz); break;
    case MEMCPY_TO_ASYNC: acc_memcpy_to_device_async (d1, h1, sz, 1); break;
    case MEMCPY_FROM: acc_memcpy_from_device (h1, d1, sz); break;
    case MEMCPY_FROM_ASYNC: acc_memcpy_from_device_async (h1, d1, sz, 1); break;
    case MEMCPY_DEV: acc_memcpy_device (d2, d1, sz); break;
    case MEMCPY_DEV_ASYNC: acc_memcpy_device_async (d2, d1, sz, 1); break;
    case DELETE: acc_delete (h1, sz); break;
    case DELETE_ASYNC: acc_delete_async (h1, sz, 1); break;
    case DELETE_FINALIZE: acc_delete_finalize (h1, sz); break;
    case DELETE_FINALIZE_ASYNC: acc_delete_finalize_async (h1, sz, 1); break;
    case COPYOUT: acc_copyout (h1, sz); break;
    case COPYOUT_ASYNC: acc_copyout_async (h1, sz, 1); break;
    case COPYOUT_FINALIZE: acc_copyout_finalize (h1, sz); break;
    case COPYOUT_FINALIZE_ASYNC: acc_copyout_finalize_async (h1, sz, 1); break;
    case UNMAP: acc_unmap_data (h1); break;
    case ATTACH: acc_attach (pp); break;
    case ATTACH_ASYNC: acc_attach_async (pp, 1); break;
    case DETACH: acc_detach (pp); break;
    case DETACH_ASYNC: acc_detach_async (pp, 1); break;
    case DETACH_FINALIZE: acc_detach_finalize (pp); break;
    case DETACH_FINALIZE_ASYNC: acc_detach_finalize_async (pp, 1); break;
    default: abort ();
    }
  acc_wait (1);

  return NULL;
}

static void
run (int op)
{
  pthread_t t;

  if (pthread_create (&t, NULL, call, (void *) (intptr_t) op) != 0
      || pthread_join (t, NULL) != 0)
    abort ();
}

static void
fill (int *a, int v)
{
  for (int i = 0; i < N; i++)
    a[i] = v + i;
}

static void
check (const int *a, int v)
{
  for (int i = 0; i < N; i++)
    if (a[i] != v + i)
      abort ();
}

/* The device's copy of ST.P.  */

static void *
device_p (void)
{
  struct s tmp;

  acc_memcpy_from_device (&tmp, acc_deviceptr (&st), sizeof st);
  return tmp.p;
}

static void
check_present (void *h, size_t s, int present)
{
#if !ACC_MEM_SHARED
  if (acc_is_present (h, s) != present)
    abort ();
#endif
}

int
main (void)
{
  const size_t sz = sizeof h1;
  int op;

  d1 = acc_malloc (sz);
  if (!d1)
    abort ();
  run (FREE);

  for (op = MEMCPY_TO; op <= MEMCPY_TO_ASYNC; op++)
    {
      d1 = acc_malloc (sz);
      fill (h1, op * 100);
      run (op);
      memset (h2, 0, sz);
      acc_memcpy_from_device (h2, d1, sz);
      check (h2, op * 100);
      acc_free (d1);
    }

  for (op = MEMCPY_FROM; op <= MEMCPY_FROM_ASYNC; op++)
    {
      d1 = acc_malloc (sz);
      fill (h2, op * 100);
      acc_memcpy_to_device (d1, h2, sz);
      memset (h1, 0, sz);
      run (op);
      check (h1, op * 100);
      acc_free (d1);
    }

  for (op = MEMCPY_DEV; op <= MEMCPY_DEV_ASYNC; op++)
    {
      d1 = acc_malloc (sz);
      d2 = acc_malloc (sz);
      fill (h1, op * 100);
      acc_memcpy_to_device (d1, h1, sz);
      run (op);
      memset (h2, 0, sz);
      acc_memcpy_from_device (h2, d2, sz);
      check (h2, op * 100);
      acc_free (d1);
      acc_free (d2);
    }

  for (op = DELETE; op <= DELETE_FINALIZE_ASYNC; op++)
    {
      acc_copyin (h1, sz);
      if (op >= DELETE_FINALIZE)
	acc_copyin (h1, sz);
      check_present (h1, sz, 1);
      run (op);
      check_present (h1, sz, 0);
    }

  for (op = COPYOUT; op <= COPYOUT_FINALIZE_ASYNC; op++)
    {
      fill (h1, 0);
      acc_copyin (h1, sz);
      if (op >= COPYOUT_FINALIZE)
	acc_copyin (h1, sz);
      fill (h2, op * 100);
      acc_memcpy_to_device (acc_deviceptr (h1), h2, sz);
      run (op);
      check (h1, op * 100);
      check_present (h1, sz, 0);
    }

  d1 = acc_malloc (sz);
#if ACC_MEM_SHARED
  acc_map_data (h1, h1, sz);
#else
  acc_map_data (h1, d1, sz);
#endif
  check_present (h1, sz, 1);
  run (UNMAP);
  check_present (h1, sz, 0);
  acc_free (d1);

  for (op = ATTACH; op <= ATTACH_ASYNC; op++)
    {
      st.p = h2;
      acc_copyin (h2, sz);
      acc_copyin (&st, sizeof st);
      run (op);
      if (device_p () != acc_deviceptr (h2))
	abort ();
      acc_detach ((void **) &st.p);
      acc_delete (&st, sizeof st);
      acc_delete (h2, sz);
    }

  for (op = DETACH; op <= DETACH_FINALIZE_ASYNC; op++)
    {
      st.p = h2;
      acc_copyin (h2, sz);
      acc_copyin (&st, sizeof st);
      acc_attach ((void **) &st.p);
      if (op >= DETACH_FINALIZE)
	acc_attach ((void **) &st.p);
      if (device_p () != acc_deviceptr (h2))
	abort ();
      run (op);
      if (device_p () != (void *) h2)
	abort ();
      acc_delete (&st, sizeof st);
      acc_delete (h2, sz);
    }

  return 0;
}
