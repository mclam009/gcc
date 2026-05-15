! { dg-do compile }
! Several map clauses for the same variable (OpenMP 5.0) that GCC supports,
! where each clause maps the pointer through which the variable is mapped:
! clauses for the same part of the variable that are merged into one; for an
! allocatable or pointer array, clauses that map the whole array and agree in
! 'always' (a pointer array is always mapped as with 'always'), any number;
! for another variable that is mapped through a pointer, two clauses for the
! whole variable and any for array sections; anything on 'target exit data';
! for other variables, anything.  Also components, where the gimplifier used
! to remove the pointer set of the component from all but the last clause and
! then failed in omp_group_base (an internal compiler error) for three of
! them.  They must compile (the gimplifier sees them all).  The forms that are
! errors are in map-multi-3.f90.

module map_multi_4_mod
  integer :: mv, ma(8)
end module

subroutine v1 (a)
  integer, allocatable :: a(:)
  !$omp target map(to: a) map(from: a)
  a(1) = 3
  !$omp end target
  !$omp target map(to: a(1:2)) map(from: a(1:2)) map(alloc: a(1:2))
  a(1) = 3
  !$omp end target
  !$omp target map(always, to: a) map(always, from: a)
  a(1) = 3
  !$omp end target
end

subroutine v2 (a)
  integer, allocatable :: a(:)
  !$omp target map(to: a) map(present, alloc: a)
  a(1) = 3
  !$omp end target
  !$omp target map(to: a) map(present, to: a) map(from: a) map(present, from: a)
  a(1) = 3
  !$omp end target
  !$omp target data map(present, to: a) map(from: a)
  a(1) = 3
  !$omp end target data
  !$omp target enter data map(alloc: a) map(to: a)
end

subroutine v3 (a, s)
  integer, allocatable :: a(:,:), s
  !$omp target exit data map(release: a) map(from: a)
  !$omp target exit data map(delete: a) map(release: a)
  !$omp target exit data map(release: a) map(release: a)
  !$omp target exit data map(always, from: a) map(release: a)
  !$omp target exit data map(release: a(1:2,1)) map(from: a(1:2,1))
  !$omp target exit data map(from: a(1:2,1)) map(from: a(1:2,2)) map(delete: a)
  !$omp target exit data map(release: s) map(always, from: s) map(delete: s)
end

subroutine v4 (p)
  integer, pointer :: p(:)
  !$omp target map(to: p) map(present, alloc: p)
  p(1) = 3
  !$omp end target
  !$omp target map(to: p) map(always, from: p) map(present, alloc: p) map(always, present, to: p)
  p(1) = 3
  !$omp end target
  !$omp target data map(to: p) map(always, from: p)
  p(1) = 3
  !$omp end target data
  !$omp target exit data map(always, from: p(1:2)) map(from: p(3:4))
end

! Arrays and scalars that are dummy arguments or automatic.

subroutine v5 (a, b, x, n)
  integer :: n, x
  integer :: a(8), b(:), c(n)
  !$omp target map(to: a(1:2)) map(from: a(3:4)) map(to: b(1:2)) map(from: b(3:4)) map(to: c(1:2)) map(from: c(3:4))
  a(1) = b(1) + c(1)
  !$omp end target
  !$omp target map(to: a(1:2)) map(always, from: a(3:4)) map(present, alloc: a(5:6)) map(to: a)
  a(1) = 3
  !$omp end target
  !$omp target map(to: b) map(from: b(1:2)) map(always, to: b(3:4)) map(present, alloc: b(5:6))
  b(1) = 3
  !$omp end target
  !$omp target map(to: a) map(always, from: a) map(to: b) map(always, from: b) map(to: c) map(always, from: c)
  a(1) = b(1) + c(1)
  !$omp end target
  !$omp target map(to: x) map(always, from: x) map(to: x) map(from: x)
  x = 3
  !$omp end target
end

! Allocatable, pointer and character scalars.

subroutine v6 (s, q, t, c)
  type tt
    integer :: x(4)
  end type
  integer, allocatable :: s
  integer, pointer :: q
  type(tt), allocatable :: t
  character(len=:), allocatable :: c
  !$omp target map(to: s) map(always, from: s) map(to: q) map(always, from: q)
  s = q
  !$omp end target
  !$omp target map(to: s) map(present, alloc: s) map(to: q) map(present, alloc: q)
  s = q
  !$omp end target
  !$omp target map(to: t) map(always, from: t) map(to: c) map(always, from: c)
  t%x(1) = 3
  c(1:1) = "a"
  !$omp end target
end

! Variables that are mapped directly.

subroutine v7 (vd)
  use map_multi_4_mod
  type tt
    integer :: v
  end type
  integer, value :: vd
  integer :: x, b(8), cv
  common /cb/ cv
  type(tt) :: lt, lta(4)
  !$omp target map(to: x) map(always, from: x) map(present, alloc: x) map(always, present, to: x)
  x = 3
  !$omp end target
  !$omp target map(to: b) map(always, from: b) map(present, alloc: b) map(always, present, to: b)
  b(1) = 3
  !$omp end target
  !$omp target map(to: mv) map(always, from: mv) map(present, alloc: mv) &
  !$omp& map(to: ma) map(always, from: ma) map(present, alloc: ma)
  mv = ma(1)
  !$omp end target
  !$omp target map(to: cv) map(always, from: cv) map(present, alloc: cv) &
  !$omp& map(to: vd) map(always, from: vd) map(present, alloc: vd)
  cv = vd
  !$omp end target
  !$omp target map(to: lt) map(always, from: lt) map(present, alloc: lt) &
  !$omp& map(to: lta) map(always, from: lta) map(present, alloc: lta)
  lt%v = lta(1)%v
  !$omp end target
end

! Allocatable components.

subroutine v8 (t, u)
  type tt
    integer :: v
    integer, allocatable :: w(:)
  end type
  type(tt), allocatable :: t
  type(tt) :: u
  !$omp target map(to: t%w) map(always, from: t%w) map(present, alloc: t%w)
  t%v = 3
  !$omp end target
  !$omp target map(to: u%w) map(always, from: u%w) map(present, alloc: u%w)
  u%v = 3
  !$omp end target
  !$omp target map(to: u%w) map(always, from: u%w)
  u%v = 3
  !$omp end target
  !$omp target map(to: u%w) map(present, alloc: u%w) map(to: t%w) map(from: t%w)
  u%v = 3
  !$omp end target
end
