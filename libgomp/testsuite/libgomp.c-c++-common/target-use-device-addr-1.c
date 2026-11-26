/* { dg-do run } */

/* Array sections in use_device_addr (OpenMP 5.0): inside the region the
   array, or the base pointer, refers to the device copy.  The device address
   is that of the section's first element, which may be the only part of the
   array that is mapped.  */

#include <omp.h>
#include <stdlib.h>

#define N 8

static volatile int lo = 3;

int
main (void)
{
  int array[N], a2[4][N], *p = (int *) malloc (N * sizeof (int));
  int (*pa)[N] = a2;
  int dev = omp_get_default_device ();

  for (int i = 0; i < N; i++)
    {
      array[i] = p[i] = 0;
      for (int j = 0; j < 4; j++)
	a2[j][i] = 0;
    }

#pragma omp target data map(tofrom: array[:N], p[0:N])
  {
    void *array_dev = omp_get_mapped_ptr (array, dev);
    void *p_dev = omp_get_mapped_ptr (p, dev);
    if (array_dev == NULL || p_dev == NULL)
      abort ();

#pragma omp target data use_device_addr(array[:])
    {
      if ((void *) array != array_dev)
	abort ();
#pragma omp target has_device_addr(array[:N])
      for (int i = 0; i < N; i++)
	array[i] = 1;
    }

#pragma omp target data use_device_addr(p[0:N])
    {
      if ((void *) p != p_dev)
	abort ();
#pragma omp target is_device_ptr(p)
      for (int i = 0; i < N; i++)
	p[i] = 2;
    }
  }

  for (int i = 0; i < N; i++)
    if (array[i] != 1 || p[i] != 2)
      abort ();

  /* Only the sections are mapped: the device address of the array or of the
     pointer is found from that of the first element.  */
#pragma omp target data map(tofrom: array[2:4], p[lo:4], a2[1:2][0:N])
  {
    void *array_dev = omp_get_mapped_ptr (&array[2], dev);
    void *p_dev = omp_get_mapped_ptr (&p[lo], dev);
    void *a2_dev = omp_get_mapped_ptr (&a2[1][0], dev);
    if (array_dev == NULL || p_dev == NULL || a2_dev == NULL)
      abort ();

#pragma omp target data use_device_addr(array[2:4])
    {
      if ((void *) &array[2] != array_dev)
	abort ();
#pragma omp target has_device_addr(array[2:4])
      for (int i = 2; i < 6; i++)
	array[i] = 3;
    }

#pragma omp target data use_device_addr(p[lo:4])
    {
      if ((void *) &p[lo] != p_dev)
	abort ();
#pragma omp target is_device_ptr(p)
      for (int i = lo; i < lo + 4; i++)
	p[i] = 4;
    }

#pragma omp target data use_device_addr(a2[1:2][0:N])
    {
      if ((void *) &a2[1][0] != a2_dev || (void *) a2[2] != (char *) a2_dev
					      + N * sizeof (int))
	abort ();
    }

#pragma omp target data use_device_addr(pa[2][0:N])
    {
      if ((void *) pa[2] != (char *) a2_dev + N * sizeof (int))
	abort ();
    }

    /* A section that is not contiguous: the address of its first element.  */
#pragma omp target data use_device_addr(a2[1:2][1:4])
    {
      if ((void *) &a2[1][1] != (char *) a2_dev + sizeof (int)
	  || (void *) &a2[2][1] != (char *) a2_dev + (N + 1) * sizeof (int))
	abort ();
    }
  }

  for (int i = 0; i < N; i++)
    if (array[i] != (i >= 2 && i < 6 ? 3 : 1)
	|| p[i] != (i >= lo && i < lo + 4 ? 4 : 2))
      abort ();

  free (p);
  return 0;
}
