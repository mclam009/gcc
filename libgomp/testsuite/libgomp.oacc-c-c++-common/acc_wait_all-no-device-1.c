/* Verify that 'acc_wait_all' and 'acc_async_wait_all' initialize lazily, as
   the wait directive does, instead of crashing or failing when they are the
   first OpenACC call of the program or of a new host thread.  */

#include <openacc.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>

static void *
wait_all (void *arg)
{
  if ((intptr_t) arg)
    acc_async_wait_all ();
  else
    acc_wait_all ();

  /* The thread is attached to the device now, with nothing pending.  */
  if (!acc_async_test_all ())
    abort ();

  return NULL;
}

static void
run (intptr_t op)
{
  pthread_t t;

  if (pthread_create (&t, NULL, wait_all, (void *) op) != 0
      || pthread_join (t, NULL) != 0)
    abort ();
}

int
main ()
{
  wait_all ((void *) 0);
  run (0);
  run (1);

  return 0;
}
