// { dg-do run }

// Map, motion and data clauses with iterators in templates: a function
// template with a dependent iterator type and bound, a member function of a
// class template, a generic lambda, and a map and a depend clause with their
// own iterators on one construct.  Their instantiation was an internal
// compiler error in tsubst_expr: the iterators of these clauses were not
// instantiated before the list items that use them.

#include <cstdlib>

#define DIM1 8
#define DIM2 15

template <typename T>
static void
mkarray (T *x[DIM1])
{
  for (int i = 0; i < DIM1; i++)
    {
      x[i] = new T[DIM2];
      for (int j = 0; j < DIM2; j++)
	x[i][j] = (T) (i * DIM2 + j);
    }
}

template <typename T>
static T
host_sum (T *x[DIM1], int n)
{
  T s = 0;
  for (int i = 0; i < n; i++)
    for (int j = 0; j < DIM2; j++)
      s += x[i][j];
  return s;
}

/* Two list items share the iterator, whose type and bound are dependent.  */

template <typename I, typename T, int N>
T
sum (T **x, T **y)
{
  T s;
  #pragma omp target map(iterator(I i = 0:N), to: x[i][0:DIM2], y[i][0:DIM2]) \
		     map(from: s)
    {
      s = 0;
      for (int i = 0; i < N; i++)
	for (int j = 0; j < DIM2; j++)
	  s += x[i][j] + 2 * y[i][j];
    }
  return s;
}

template <typename T>
struct A
{
  void
  scale (T **x, T f)
  {
    #pragma omp target map(iterator(i = 0:DIM1 * sizeof (T) / sizeof (T)), \
			   tofrom: x[i][0:DIM2])
      for (int i = 0; i < DIM1; i++)
	for (int j = 0; j < DIM2; j++)
	  x[i][j] *= f;
  }
};

template <typename T>
T
update (T **x)
{
  T s;
  #pragma omp target enter data map(to: x[0:DIM1])
  #pragma omp target enter data map(iterator(i = 0:DIM1), to: x[i][0:DIM2])
  for (int i = 0; i < DIM1; i++)
    x[i][0] = (T) (1000 + i);
  #pragma omp target update to(iterator(i = 0:DIM1): x[i][0:1])
  #pragma omp target map(from: s)
    {
      s = 0;
      for (int i = 0; i < DIM1; i++)
	{
	  x[i][1] = 2 * x[i][0];
	  for (int j = 0; j < DIM2; j++)
	    s += x[i][j];
	}
    }
  #pragma omp target update from(iterator(i = 0:DIM1): x[i][1:1])
  #pragma omp target exit data map(iterator(i = 0:DIM1), release: x[i][0:DIM2])
  #pragma omp target exit data map(release: x[0:DIM1])
  return s;
}

template <typename T>
void
decrement (T **x)
{
  #pragma omp target map(iterator(i = 0:DIM1), tofrom: x[i][0:1]) \
		     depend(iterator(k = 0:DIM1), inout: x[k][0])
    for (int i = 0; i < DIM1; i++)
      x[i][0] -= 1;
}

int
main ()
{
  int *x[DIM1], *y[DIM1];
  double *d[DIM1];
  mkarray (x);
  mkarray (y);
  mkarray (d);

  if (sum<short, int, DIM1> (x, y)
      != host_sum (x, DIM1) + 2 * host_sum (y, DIM1)
      || sum<long, int, DIM1 / 2> (x, y) != (host_sum (x, DIM1 / 2)
					      + 2 * host_sum (y, DIM1 / 2)))
    abort ();

  A<double> a;
  a.scale (d, 2.0);
  for (int i = 0; i < DIM1; i++)
    for (int j = 0; j < DIM2; j++)
      if (d[i][j] != 2.0 * (i * DIM2 + j))
	abort ();

  auto add = [] (auto **p, auto v)
    {
      #pragma omp target map(iterator(i = 0:DIM1), tofrom: p[i][0:DIM2])
	for (int i = 0; i < DIM1; i++)
	  for (int j = 0; j < DIM2; j++)
	    p[i][j] += v;
    };
  add (x, 3);
  for (int i = 0; i < DIM1; i++)
    for (int j = 0; j < DIM2; j++)
      if (x[i][j] != i * DIM2 + j + 3)
	abort ();

  int s = update (y);
  for (int i = 0; i < DIM1; i++)
    if (y[i][0] != 1000 + i || y[i][1] != 2 * (1000 + i))
      abort ();
  if (s != host_sum (y, DIM1))
    abort ();

  decrement (x);
  for (int i = 0; i < DIM1; i++)
    if (x[i][0] != i * DIM2 + 2)
      abort ();

  for (int i = 0; i < DIM1; i++)
    {
      delete[] x[i];
      delete[] y[i];
      delete[] d[i];
    }
  return 0;
}
