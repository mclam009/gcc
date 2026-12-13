// { dg-do compile { target c++14 } }

// Map clauses through a variable that the lambda captures, in a target
// construct of the lambda, which GCC cannot map yet: a sorry, not an
// internal compiler error (in finish_omp_target_clauses or in
// lower_omp_target).  target-lambda-capture-map-2.C has the forms that work,
// among them the workaround of the note (a local copy of an array or of a
// pointer mapped from the device would not get the device's results).

struct S { int *q; int n; };

void
f1 (int **x)
{
  auto l = [&] ()
    {
      #pragma omp target map(to: x[1][0:1]) // { dg-message "sorry, unimplemented: 'map' clause through 'x', which the lambda captures" }
	x[1][0] = 1;			      // { dg-message "note: map the data through a local pointer made before the construct instead of through 'x'" "" { target *-*-* } .-1 }
    };
  l ();
}

void
f2 (int *p)
{
  auto l = [&] ()
    {
      #pragma omp target map(to: p[0:1]) // { dg-message "sorry, unimplemented: 'map' clause through 'p'" }
	p[0] = 1;			   // { dg-message "note: map the data through a local pointer made before the construct instead of through 'p'" "" { target *-*-* } .-1 }
    };
  l ();
}

void
f3 ()
{
  int a[4];
  auto l = [&] ()
    {
      #pragma omp target map(tofrom: a[0:2]) // { dg-message "sorry, unimplemented: 'map' clause through 'a'" }
	a[0] = 1;			       // { dg-message "note: map the data through a local pointer" "" { target *-*-* } .-1 }
    };
  l ();
}

void
f4 (S s)
{
  auto l = [&] ()
    {
      #pragma omp target map(tofrom: s.q[0:2]) // { dg-message "sorry, unimplemented: 'map' clause through 's'" }
	s.q[0] = 1;			         // { dg-message "note: map the data through a local pointer" "" { target *-*-* } .-1 }
    };
  l ();
}

void
f5 (S *s)
{
  auto l = [&] ()
    {
      #pragma omp target map(tofrom: s->q[0:2]) // { dg-message "sorry, unimplemented: 'map' clause through 's'" }
	s->q[0] = 1;			          // { dg-message "note: map the data through a local pointer" "" { target *-*-* } .-1 }
    };
  l ();
}

void
f6 (int *p)
{
  auto l = [&] ()
    {
      #pragma omp target map(to: p) // { dg-message "sorry, unimplemented: 'map' clause through 'p'" }
	p[0] = 1;		      // { dg-message "note: map the data through a local pointer" "" { target *-*-* } .-1 }
    };
  l ();
}

void
f7 (int *p)
{
  auto l = [&] ()
    {
      #pragma omp target map(iterator(i = 0:2), to: p[i:1]) // { dg-message "sorry, unimplemented: 'map' clause through 'p'" }
	p[0] = 1;					      // { dg-message "note: map the data through a local pointer" "" { target *-*-* } .-1 }
    };
  l ();
}

void
f8 ()
{
  int a[4];
  auto l = [=] () mutable
    {
      #pragma omp target map(tofrom: a[0:2]) // { dg-message "sorry, unimplemented: 'map' clause through 'a'" }
	a[0] = 1;			       // { dg-message "note: map the data through a local pointer" "" { target *-*-* } .-1 }
    };
  l ();
}

void
f9 (S *s)
{
  auto l = [=] ()
    {
      #pragma omp target map(tofrom: s->q[0:2]) // { dg-message "sorry, unimplemented: 'map' clause through 's'" }
	s->q[0] = 1;			          // { dg-message "note: map the data through a local pointer" "" { target *-*-* } .-1 }
    };
  l ();
}

void
f10 (int *p)
{
  auto l = [=] ()
    {
      #pragma omp target map(iterator(i = 0:2), to: p[i:1]) // { dg-message "sorry, unimplemented: 'map' clause through 'p'" }
	p[0] = 1;					      // { dg-message "note: map the data through a local pointer" "" { target *-*-* } .-1 }
    };
  l ();
}

void
f11 (int *p)
{
  auto l = [=] ()
    {
      #pragma omp target map(to: p[1:2]) // { dg-message "sorry, unimplemented: 'map' clause through 'p'" }
	p[1] = 1;			   // { dg-message "note: map the data through a local pointer" "" { target *-*-* } .-1 }
    };
  l ();
}

void
f12 (int *p)
{
  auto l = [&] (auto n)
    {
      #pragma omp target map(to: p[0:n]) // { dg-message "sorry, unimplemented: 'map' clause through 'p'" }
	p[0] = 1;			   // { dg-message "note: map the data through a local pointer" "" { target *-*-* } .-1 }
    };
  l (3);
}

void
f13 (int *p)
{
  auto l = [&] ()
    {
      #pragma omp target teams distribute parallel for map(tofrom: p[0:4]) // { dg-message "sorry, unimplemented: 'map' clause through 'p'" }
      for (int i = 0; i < 4; i++)  // { dg-message "note: map the data through a local pointer" "" { target *-*-* } .-1 }
	p[i] = i;
    };
  l ();
}

template <typename T>
void
f14 (T *p)
{
  auto l = [&] ()
    {
      #pragma omp target map(to: p[0:1]) // { dg-message "sorry, unimplemented: 'map' clause through 'p'" }
	p[0] = 1;			   // { dg-message "note: map the data through a local pointer" "" { target *-*-* } .-1 }
    };
  l ();
}

template void f14<int> (int *);
