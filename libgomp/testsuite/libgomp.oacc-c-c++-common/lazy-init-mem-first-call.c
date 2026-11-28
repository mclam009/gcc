/* { dg-skip-if "" { *-*-* } { "-DACC_MEM_SHARED=0" } } */

/* The runtime routines below must initialize the device when they are the
   first OpenACC call of the program, as acc_malloc and acc_copyin do,
   instead of crashing on the missing device.  Each one runs in its own child
   process.  On shared memory their arguments need not be mapped: attach,
   detach, delete, copyout and unmap do nothing, acc_free frees and the
   copies copy.  */

#include <openacc.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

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
  DETACH, DETACH_ASYNC, DETACH_FINALIZE, DETACH_FINALIZE_ASYNC,
  NOPS
};

static int h1[N], h2[N];
static int *p = h2;

static void
call (int op)
{
  const size_t sz = sizeof h1;
  void **pp = (void **) &p;

  switch (op)
    {
    case FREE: acc_free (malloc (sz)); break;
    case MEMCPY_TO: acc_memcpy_to_device (h2, h1, sz); break;
    case MEMCPY_TO_ASYNC: acc_memcpy_to_device_async (h2, h1, sz, 1); break;
    case MEMCPY_FROM: acc_memcpy_from_device (h2, h1, sz); break;
    case MEMCPY_FROM_ASYNC: acc_memcpy_from_device_async (h2, h1, sz, 1); break;
    case MEMCPY_DEV: acc_memcpy_device (h2, h1, sz); break;
    case MEMCPY_DEV_ASYNC: acc_memcpy_device_async (h2, h1, sz, 1); break;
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
}

int
main (void)
{
  for (int op = 0; op < NOPS; op++)
    {
      for (int i = 0; i < N; i++)
	{
	  h1[i] = op * 100 + i;
	  h2[i] = 0;
	}

      pid_t pid = fork ();
      if (pid < 0)
	abort ();
      if (pid == 0)
	{
	  call (op);
	  for (int i = 0; i < N; i++)
	    if (h1[i] != op * 100 + i
		|| h2[i] != (op >= MEMCPY_TO && op <= MEMCPY_DEV_ASYNC
			     ? op * 100 + i : 0))
	      abort ();
	  if (p != h2)
	    abort ();
	  exit (0);
	}

      int status;
      if (waitpid (pid, &status, 0) != pid
	  || !WIFEXITED (status) || WEXITSTATUS (status) != 0)
	abort ();
    }

  return 0;
}
