// { dg-do compile { target c++17 } }

// A target construct of a lambda that captures *this by copy, whose body uses
// this: this is the address of the copy, a member of the closure object,
// which GCC cannot map yet.  A sorry, not an internal compiler error (the
// gimplifier's "gimplification failed" on the address).  With this captured
// as a pointer, or with the workaround of the note, it compiles.  Then maps
// through captures that the body does not use.

struct A
{
  int a[4];

  void
  f1 ()
  {
    auto l = [*this] () mutable
      {
	#pragma omp target map(tofrom: a[0:2]) // { dg-message "sorry, unimplemented: 'this' of a lambda that captures '\\*this' in a 'target' construct of the lambda" }
	  a[0]++;			       // { dg-message "note: map the data through a local pointer made before the construct instead of through 'this'" "" { target *-*-* } .-1 }
      };
    l ();
  }

  void
  f2 ()
  {
    auto l = [*this] () mutable
      {
	#pragma omp target // { dg-message "sorry, unimplemented: 'this' of a lambda that captures '\\*this'" }
	  a[1]++;	   // { dg-message "note: map the data through a local pointer" "" { target *-*-* } .-1 }
      };
    l ();
  }

  void
  f3 ()
  {
    auto l = [this] ()
      {
	#pragma omp target
	  a[2]++;
      };
    l ();
  }

  void
  f4 ()
  {
    auto l = [*this] () mutable
      {
	A *self = this;
	#pragma omp target map(tofrom: self->a[0:2])
	  self->a[0]++;
      };
    l ();
  }
};

void
g (A &x)
{
  x.f1 ();
  x.f2 ();
  x.f3 ();
  x.f4 ();
}

// Maps through a capture that the body of the construct does not use: the
// sorry of target-lambda-capture-map-1.C, not an internal compiler error in
// lower_omp_target.

void
h1 (int *p)
{
  auto l = [&] ()
    {
      #pragma omp target map(to: p[0:1]) // { dg-message "sorry, unimplemented: 'map' clause through 'p', which the lambda captures" }
	;				   // { dg-message "note: map the data through a local pointer" "" { target *-*-* } .-1 }
    };
  l ();
}

void
h2 (int *p)
{
  auto l = [=] ()
    {
      #pragma omp target map(to: p[0:1]) // { dg-message "sorry, unimplemented: 'map' clause through 'p', which the lambda captures" }
	;				   // { dg-message "note: map the data through a local pointer" "" { target *-*-* } .-1 }
    };
  l ();
}
