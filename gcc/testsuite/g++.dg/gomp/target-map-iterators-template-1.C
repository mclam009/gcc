// { dg-do compile }
// { dg-additional-options "-fdump-tree-gimple" }

// The iterators of map and motion clauses in templates: their instantiation
// was an internal compiler error in tsubst_expr, which met the iterator
// variable in the list item before it was instantiated.  Only templates have
// target constructs here, so the dump has those of their instantiations.

template <typename T>
void
f1 (T *p)
{
  #pragma omp target map(iterator(i = 0:4), to: p[i:1])
    p[0] = 1;
  #pragma omp target update to(iterator(i = 0:4): p[i:1])
  #pragma omp target update from(iterator(i = 0:4:2): p[i:1])
  #pragma omp target enter data map(iterator(i = 0:4), to: p[i:1])
  #pragma omp target exit data map(iterator(i = 0:4), release: p[i:1])
}

template <typename I, typename T, int N>
void
f2 (T **x, T **y)
{
  #pragma omp target map(iterator(I i = 0:N), \
			 tofrom: x[i][0:N], y[i][0:sizeof (T)])
    x[0][0] = y[0][0];
  #pragma omp target update from(iterator(I i = 0:sizeof (T), I j = 0:N): \
				 x[i][j:1])
}

template <typename T>
struct S
{
  void
  g (T **x)
  {
    #pragma omp target map(iterator(i = 0:4), tofrom: x[i][0:4]) \
		       depend(iterator(k = 0:4), in: x[k][0])
      x[0][0]++;
  }
};

void
h (int *p, int **x, long **y)
{
  f1 (p);
  f2<short, int, 3> (x, x);
  f2<long, long, 2> (y, y);
  S<int> ().g (x);
#if __cplusplus >= 201402L
  auto l = [] (auto *q)
    {
      #pragma omp target map(iterator(i = 0:4), from: q[i:1])
	q[0] = 2;
    };
  l (p);
#endif
}

// { dg-final { scan-tree-dump "map\\(iterator\\(int i=0:4:1, loop_label=" "gimple" } }
// { dg-final { scan-tree-dump "map\\(iterator\\(short int i=0:3:1, loop_label=" "gimple" } }
// { dg-final { scan-tree-dump "map\\(iterator\\(long int i=0:2:1, loop_label=" "gimple" } }
// { dg-final { scan-tree-dump "update to\\(iterator\\(int i=0:4:1, loop_label=" "gimple" } }
// { dg-final { scan-tree-dump "update from\\(iterator\\(int i=0:4:2, loop_label=" "gimple" } }
// The bound sizeof (T) of f2<long, long, 2> is 8 where long has 8 bytes and 4
// where it has 4 (ILP32, LLP64).
// { dg-final { scan-tree-dump "update from\\(iterator\\(long int i=0:(8|4):1, long int j=0:2:1, loop_label=" "gimple" } }
