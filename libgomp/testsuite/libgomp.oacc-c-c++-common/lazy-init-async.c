/* The wait and test routines below must attach a host thread that has not
   used OpenACC yet to the device, as the wait directive does, instead of
   failing with "no device active".  Such a thread has initiated no
   asynchronous operations: the wait routines return and the test routines
   return nonzero.  Each one runs as the first OpenACC call of the program,
   in its own child process, and as the first OpenACC call of a new host
   thread, after the main thread initialized the device.  */

#include <openacc.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

enum
{
  WAIT, ASYNC_WAIT, WAIT_NOVAL,
  WAIT_ASYNC, WAIT_ALL_ASYNC,
  ASYNC_TEST, ASYNC_TEST_NOVAL, ASYNC_TEST_ALL,
  NOPS
};

static void *
call (void *arg)
{
  switch ((int) (intptr_t) arg)
    {
    case WAIT: acc_wait (1); break;
    case ASYNC_WAIT: acc_async_wait (1); break;
    case WAIT_NOVAL: acc_wait (acc_async_noval); break;
    case WAIT_ASYNC: acc_wait_async (1, 2); break;
    case WAIT_ALL_ASYNC: acc_wait_all_async (2); break;
    case ASYNC_TEST:
      if (!acc_async_test (1))
	abort ();
      break;
    case ASYNC_TEST_NOVAL:
      if (!acc_async_test (acc_async_noval))
	abort ();
      break;
    case ASYNC_TEST_ALL:
      if (!acc_async_test_all ())
	abort ();
      break;
    default: abort ();
    }

  /* The thread is attached to the device now, with nothing pending once the
     wait operations that the _async routines enqueued are done.  */
  acc_wait (2);
  if (!acc_async_test (1) || !acc_async_test (2) || !acc_async_test_all ())
    abort ();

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

int
main (void)
{
  int op;

  for (op = 0; op < NOPS; op++)
    {
      pid_t pid = fork ();
      if (pid < 0)
	abort ();
      if (pid == 0)
	{
	  call ((void *) (intptr_t) op);
	  exit (0);
	}

      int status;
      if (waitpid (pid, &status, 0) != pid
	  || !WIFEXITED (status) || WEXITSTATUS (status) != 0)
	abort ();
    }

  acc_init (acc_device_default);

  for (op = 0; op < NOPS; op++)
    run (op);

  return 0;
}
