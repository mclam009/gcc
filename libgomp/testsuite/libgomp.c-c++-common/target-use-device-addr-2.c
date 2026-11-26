/* { dg-do run } */

/* Array sections in use_device_addr (OpenMP 5.0): inside the construct the
   array, or the base pointer, refers to the device copy of the section's
   first element, found at the bias of that element.  The bias is added to the
   host address that is looked up and subtracted from what comes back, so
   these tests catch a bias that is applied on one side only.  A wrong value
   cancels like a right one: on a host device (as here, without an offload
   device) the lookup returns its argument, and on a device too while the
   address that it gives lies in the mapping, so only a section mapped alone
   (below) can show one there.  The dump tests (c-c++-common/gomp
   use-device-addr-1.c and -3.c, g++.dg/gomp/use-device-addr-1.C) check the
   values.  Element types of several sizes, one to three dimensions, sections
   that are not contiguous, pointers, variable-length arrays, bounds that are
   known only at run time, and zero length.  On a host device the address
   must come back unchanged.  */

#include <omp.h>
#include <stdlib.h>

#define N 8

struct elem { char c[5]; };

static volatile int lo = 3, len = 2;

#define CHECK(cond) do { if (!(cond)) abort (); } while (0)

int
main (void)
{
  int dev = omp_get_default_device ();
  char ac[N];
  short as[N];
  int ai[N];
  double ad[N];
  struct elem ae[N];
  int a2[4][N], a3[3][4][N];
  int *p = (int *) malloc (N * sizeof (int));
  double *pd = (double *) malloc (N * sizeof (double));
  int (*pa)[N] = a2;
  int n = lo + len;
  int vla[n + 4], vla2[n][N + 1];
  volatile int s = 0;

  /* One dimension, element sizes 1, 2, 4, 8 and 5, lower bounds 0 to 5.  */
#pragma omp target data map(tofrom: ac, as, ai, ad, ae)
  {
    void *dc = omp_get_mapped_ptr (&ac[5], dev), *ds = omp_get_mapped_ptr (&as[2], dev);
    void *di = omp_get_mapped_ptr (&ai[1], dev), *dd = omp_get_mapped_ptr (&ad[3], dev);
    void *de = omp_get_mapped_ptr (&ae[4], dev);
    CHECK (dc && ds && di && dd && de);
#pragma omp target data use_device_addr(ac[5:2])
    CHECK ((void *) &ac[5] == dc);
#pragma omp target data use_device_addr(as[2:4])
    CHECK ((void *) &as[2] == ds);
#pragma omp target data use_device_addr(ai[1:6])
    CHECK ((void *) &ai[1] == di);
#pragma omp target data use_device_addr(ad[3:2])
    CHECK ((void *) &ad[3] == dd);
#pragma omp target data use_device_addr(ae[4:3])
    CHECK ((void *) &ae[4] == de);
    /* Sections that start at the beginning have no bias.  */
#pragma omp target data use_device_addr(ai[0:4])
    CHECK ((void *) &ai[0] == omp_get_mapped_ptr (&ai[0], dev));
  }

  /* Only the sections are mapped: the first element's device address is
     what the bias is added to.  */
#pragma omp target data map(tofrom: ai[2:4], ad[lo:len], ae[1:2])
  {
    void *di = omp_get_mapped_ptr (&ai[2], dev), *dd = omp_get_mapped_ptr (&ad[lo], dev);
    void *de = omp_get_mapped_ptr (&ae[1], dev);
    CHECK (di && dd && de);
#pragma omp target data use_device_addr(ai[2:4])
    CHECK ((void *) &ai[2] == di);
#pragma omp target data use_device_addr(ad[lo:len])
    CHECK ((void *) &ad[lo] == dd);
#pragma omp target data use_device_addr(ae[1:2])
    CHECK ((void *) &ae[1] == de);
  }

  /* Two and three dimensions, contiguous and not.  */
#pragma omp target data map(tofrom: a2, a3)
  {
    void *d2 = omp_get_mapped_ptr (&a2[1][1], dev), *d3 = omp_get_mapped_ptr (&a3[1][2][3], dev);
    void *d2r = omp_get_mapped_ptr (&a2[2][0], dev);
    CHECK (d2 && d3 && d2r);
#pragma omp target data use_device_addr(a2[1:2][1:4])
    CHECK ((void *) &a2[1][1] == d2 && (void *) &a2[2][1] == (char *) d2 + N * sizeof (int));
#pragma omp target data use_device_addr(a2[2:2][0:N])
    CHECK ((void *) &a2[2][0] == d2r);
#pragma omp target data use_device_addr(a3[1:2][2:2][3:4])
    CHECK ((void *) &a3[1][2][3] == d3);
#pragma omp target data use_device_addr(a2[lo - 2:2][lo - 2:len])
    CHECK ((void *) &a2[1][1] == d2);
  }

  /* Pointers: the pointer itself becomes the device address of its
     storage's element, and a pointer to arrays.  */
#pragma omp target data map(tofrom: p[0:N], pd[2:5], a2)
  {
    int *p0 = p;
    void *dp = omp_get_mapped_ptr (&p[lo], dev), *dpd = omp_get_mapped_ptr (&pd[2], dev);
    void *dpa = omp_get_mapped_ptr (&a2[1][0], dev);
    CHECK (dp && dpd && dpa);
#pragma omp target data use_device_addr(p[lo:len])
    CHECK ((void *) &p[lo] == dp);
    CHECK (p == p0);
#pragma omp target data use_device_addr(pd[2:5])
    CHECK ((void *) &pd[2] == dpd);
#pragma omp target data use_device_addr(pa[1:2][0:N])
    CHECK ((void *) &pa[1][0] == dpa);
#pragma omp target data use_device_addr(pa[1:2][1:4])
    CHECK ((void *) &pa[1][1] == (char *) dpa + sizeof (int));
  }

  /* Variable-length arrays, and bounds known only at run time.  */
#pragma omp target data map(tofrom: vla, vla2)
  {
    void *dv = omp_get_mapped_ptr (&vla[lo], dev), *dv2 = omp_get_mapped_ptr (&vla2[1][1], dev);
    CHECK (dv && dv2);
#pragma omp target data use_device_addr(vla[lo:len])
    CHECK ((void *) &vla[lo] == dv);
#pragma omp target data use_device_addr(vla2[1:2][1:4])
    CHECK ((void *) &vla2[1][1] == dv2);
#pragma omp target data use_device_addr(vla2[lo - 2:len][lo - 2:len])
    CHECK ((void *) &vla2[1][1] == dv2);
  }

  /* Zero length: nothing to look up, and nothing breaks.  */
#pragma omp target data map(tofrom: ai) use_device_addr(ai[2:0])
  s = s + 1;

  /* The same section in the clause and used in the region: the values are
     those of the array.  */
  for (int i = 0; i < N; i++)
    ai[i] = i;
#pragma omp target data map(tofrom: ai) use_device_addr(ai[2:4])
  {
    int sum = 0;
#pragma omp target has_device_addr(ai[2:4]) map(tofrom: sum)
    for (int i = 2; i < 6; i++)
      sum += ai[i];
    CHECK (sum == 2 + 3 + 4 + 5);
  }

  free (p);
  free (pd);
  return 0;
}
