// { dg-do compile { target c++11 } }
// { dg-additional-options "-fdump-tree-original" }

// The 'otherwise' directive of a metadirective whose 'when' clauses are all
// discarded at parse time, in a function and in a member function of a class,
// whose body is parsed at the end of the class (the C++ parser's metadirective
// code is separate from C's).  In templates and in a member function of a
// class template, the metadirective is resolved at the instantiation.

void
g (int *p, int n)
{
  #pragma omp metadirective when (implementation={vendor(nvidia)}: nothing) \
			    otherwise (parallel for)
  for (int i = 0; i < n; i++)
    p[i] = i;
}

struct R
{
  void
  m (int *p, int n)
  {
    #pragma omp metadirective when (implementation={vendor(nvidia)}: nothing) \
			      otherwise (single)
    p[0] = n;
  }
};

template <typename T>
void
f (T *p, int n)
{
  #pragma omp metadirective when (implementation={vendor(nvidia)}: nothing) \
			    otherwise (parallel for)
  for (int i = 0; i < n; i++)
    p[i] = i;
}

template <typename T>
struct S
{
  void
  m (T *p, int n)
  {
    #pragma omp metadirective when (implementation={vendor(nvidia)}: nothing) \
			      otherwise (single)
    p[0] = n;
  }
};

/* A condition that depends on the template parameter is decided at the
   instantiation: 'parallel for' for double, 'otherwise' for char.  */

template <typename T>
void
h (T *p, int n)
{
  #pragma omp metadirective when (user={condition(sizeof (T) > 4)}: parallel for) \
			    otherwise (single)
  for (int i = 0; i < n; i++)
    p[i] = i;
}

void
use ()
{
  int a[4];
  double d[4];
  long l[4];
  char c[4];
  g (a, 4);
  R r;
  r.m (a, 2);
  f (a, 4);
  f (d, 4);
  S<long> s;
  s.m (l, 3);
  h (c, 4);
  h (d, 4);
}

// { dg-final { scan-tree-dump-times "#pragma omp parallel" 4 "original" } }
// { dg-final { scan-tree-dump-times "#pragma omp for" 4 "original" } }
// { dg-final { scan-tree-dump-times "#pragma omp single" 3 "original" } }
