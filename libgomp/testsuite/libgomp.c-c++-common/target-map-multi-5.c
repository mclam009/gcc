/* { dg-do run } */

/* Several map clauses for the same variable on one construct (OpenMP 5.0),
   also together with map iterators, in the regions that run on the host
   (there may be no offload device): the maps are merged and the region
   computes with the variable.  The array of pointers mapped as a whole and
   through an iterator used to ICE.  (Sections are written [0:n]: in C++26
   '[:' is one token.)  */

#include <stdlib.h>

#define DIM 8

struct S { int a; int b; };

int *x[DIM];
int arr[DIM];

int
main (void)
{
  int s = 1, t = 2;
  int a[DIM], *p = (int *) malloc (DIM * sizeof (int));
  struct S st = { 3, 4 };

  for (int i = 0; i < DIM; i++)
    {
      a[i] = i;
      p[i] = 10 * i;
      arr[i] = 100 + i;
      x[i] = (int *) malloc (sizeof (int));
      *x[i] = i;
    }

  /* A variable named twice with different map types (merged to tofrom).  */
#pragma omp target map (to: s) map (from: s) map (to: a) map (from: a)
  {
    s += 10;
    for (int i = 0; i < DIM; i++)
      a[i] += s;
  }
  if (s != 11)
    abort ();
  for (int i = 0; i < DIM; i++)
    if (a[i] != i + 11)
      abort ();

  /* The same, with modifiers, and on target data.  */
#pragma omp target data map (to: a) map (always, from: a) map (alloc: a)
  {
#pragma omp target map (tofrom: a) map (to: a)
    for (int i = 0; i < DIM; i++)
      a[i] = -a[i];
  }
  for (int i = 0; i < DIM; i++)
    if (a[i] != -(i + 11))
      abort ();

  /* The same section twice, of a pointer (identical sections).  */
#pragma omp target map (to: p[0:DIM]) map (from: p[0:DIM])
  for (int i = 0; i < DIM; i++)
    p[i] += 1;
  for (int i = 0; i < DIM; i++)
    if (p[i] != 10 * i + 1)
      abort ();

  /* Different members of one structure.  */
#pragma omp target map (to: st.a) map (from: st.b) map (tofrom: t)
  {
    st.b = st.a * 2;
    t += st.a;
  }
  if (st.b != 6 || t != 5)
    abort ();

  /* Map iterators with the whole array of pointers mapped too.  */
#pragma omp target map (iterator(it = 0:DIM), tofrom: x[it][0:1]) map (to: x)
  for (int i = 0; i < DIM; i++)
    x[i][0] = -x[i][0] - 1;
  for (int i = 0; i < DIM; i++)
    if (*x[i] != -i - 1)
      abort ();

  /* Two iterators over the same variable, and the variable as a whole twice.  */
#pragma omp target map (iterator(it = 0:DIM), to: x[it][0:1]) map (iterator(jt = 0:DIM), from: x[jt][0:1]) \
		   map (from: x) map (to: x)
  for (int i = 0; i < DIM; i++)
    x[i][0] = 2 * x[i][0];
  for (int i = 0; i < DIM; i++)
    if (*x[i] != 2 * (-i - 1))
      abort ();

  /* A global array: named in two clauses of a combined construct.  */
#pragma omp target teams distribute parallel for map (to: arr) map (from: arr)
  for (int i = 0; i < DIM; i++)
    arr[i] += i;
  for (int i = 0; i < DIM; i++)
    if (arr[i] != 100 + 2 * i)
      abort ();

  for (int i = 0; i < DIM; i++)
    free (x[i]);
  free (p);
  return 0;
}
