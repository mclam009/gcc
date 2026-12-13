// { dg-do compile { target c++14 } }

// Target constructs in lambdas whose maps of captured variables GCC handles:
// none of them gets the sorry of target-lambda-capture-map-1.C.

struct S { int *q; int n; };

void
f1 (int *p, int &r, int **x, S s)
{
  auto l = [=] () mutable
    {
      #pragma omp target map(to: p[0:1])
	p[0] = 1;
      #pragma omp target map(tofrom: s.q[0:2])
	s.q[0] = 1;
      #pragma omp target map(to: x[1][0:1])
	x[1][0] = 1;
      #pragma omp target
	p[0] = 2;
    };
  l ();
  auto m = [&] ()
    {
      #pragma omp target map(tofrom: r)
	r = 1;
      #pragma omp target
	p[0] = r;
      int *lp = p;
      #pragma omp target map(to: lp[0:1])
	lp[0] = 1;
      #pragma omp target data map(to: p[0:1])
      {
	#pragma omp target
	  p[0] = 1;
      }
      #pragma omp target enter data map(to: p[0:1])
      #pragma omp target exit data map(release: p[0:1])
    };
  m ();
  auto n = [q = p] ()
    {
      #pragma omp target map(to: q[0:1])
	q[0] = 1;
    };
  n ();
}

struct T
{
  int *m;
  int arr[4];
  void
  f ()
  {
    auto l = [this] ()
      {
	#pragma omp target map(tofrom: m[0:2])
	  m[0] = 1;
	#pragma omp target map(tofrom: arr[0:2])
	  arr[0] = 1;
      };
    l ();
    auto k = [&] ()
      {
	#pragma omp target map(tofrom: m[0:2])
	  m[0] = 1;
      };
    k ();
  }
};

void
f2 (T &t)
{
  t.f ();
}

// The workaround of the note of target-lambda-capture-map-1.C: a local
// pointer to the captured array's elements or to the captured pointer.

void
f3 (int *p)
{
  int a[4];
  int b[2][4];
  auto l = [&] ()
    {
      int *la = a;
      #pragma omp target map(tofrom: la[0:2])
	la[0] = 1;
      int *lb = b[1];
      #pragma omp target map(tofrom: lb[0:2])
	lb[0] = 1;
      int **lp = &p;
      #pragma omp target map(from: lp[0:1])
	lp[0] = nullptr;
    };
  l ();
  auto m = [=] () mutable
    {
      int *la = a;
      #pragma omp target map(tofrom: la[0:2])
	la[0] = 1;
    };
  m ();
}
