! { dg-do compile }
! Several map clauses for the same variable (OpenMP 5.0) that are not merged
! into one, in the forms that GCC does not support, as each clause maps the
! pointer through which the variable is mapped with a bias or kind of its own:
! for an allocatable or pointer array, when one of them maps an array section
! or, for an allocatable array, only some have the 'always' modifier; for a
! dummy argument, an allocatable or pointer scalar, an automatic array or a
! character variable of non-constant length, a third clause that maps the
! whole variable.  They are an error (but not on 'target exit data').  They
! used to get through after such clauses were allowed, and then failed an
! assertion in omp_accumulate_sibling_list or made the gimplifier report "base
! pointer cycle detected" (internal compiler errors).  Also an array element
! in two clauses that are not merged, for any array and construct: the
! gimplifier looped forever on them (s19 to s21).  The forms that remain
! valid are in map-multi-4.f90.

subroutine s1 (a)
  integer, allocatable :: a(:)
  !$omp target map(to: a) map(always, from: a) ! { dg-error "Symbol 'a' present on multiple clauses" }
  a(1) = 3
  !$omp end target
end

subroutine s2 (a)
  integer, allocatable :: a(:)
  !$omp target map(always, to: a) map(tofrom: a) ! { dg-error "Symbol 'a' present on multiple clauses" }
  a(1) = 3
  !$omp end target
end

subroutine s3 (a)
  integer, allocatable :: a(:)
  !$omp target map(to: a(1:2)) map(from: a(3:4)) ! { dg-error "Symbol 'a' present on multiple clauses" }
  a(1) = 3
  !$omp end target
end

subroutine s4 (a)
  integer, allocatable :: a(:)
  !$omp target map(to: a) map(from: a(1:2)) ! { dg-error "Symbol 'a' present on multiple clauses" }
  a(1) = 3
  !$omp end target
end

subroutine s5 (a)
  integer, allocatable :: a(:,:)
  !$omp target map(to: a(1:2,1)) map(from: a(1:2,2)) ! { dg-error "Symbol 'a' present on multiple clauses" }
  a(1,1) = 3
  !$omp end target
end

subroutine s6 (p)
  integer, pointer :: p(:)
  !$omp target map(to: p(1:2)) map(always, from: p(1:2)) ! { dg-error "Symbol 'p' present on multiple clauses" }
  p(1) = 3
  !$omp end target
end

subroutine s7 (p)
  integer, pointer :: p(:)
  !$omp target map(to: p(1:2)) map(from: p(3:4)) ! { dg-error "Symbol 'p' present on multiple clauses" }
  p(1) = 3
  !$omp end target
end

subroutine s8 (p)
  integer, pointer, contiguous :: p(:)
  !$omp target map(to: p(1:2)) map(from: p(3:4)) ! { dg-error "Symbol 'p' present on multiple clauses" }
  p(1) = 3
  !$omp end target
end

subroutine s9 (a)
  integer, allocatable :: a(:)
  !$omp target data map(to: a) map(always, from: a) ! { dg-error "Symbol 'a' present on multiple clauses" }
  a(1) = 3
  !$omp end target data
end

subroutine s10 (a)
  integer, allocatable :: a(:)
  !$omp target enter data map(to: a) map(always, to: a) ! { dg-error "Symbol 'a' present on multiple clauses" }
end

subroutine s11 (a)
  integer, allocatable :: a(:)
  !$omp target enter data map(to: a(1:2)) map(to: a(3:4)) ! { dg-error "Symbol 'a' present on multiple clauses" }
end

subroutine s12 (a)
  integer, allocatable :: a(:)
  !$omp target data map(to: a(1:2)) map(from: a(3:4)) ! { dg-error "Symbol 'a' present on multiple clauses" }
  a(1) = 3
  !$omp end target data
end

subroutine s13 (a)
  integer, allocatable :: a(:)
  !$omp target enter data map(alloc: a) map(to: a(1:2)) ! { dg-error "Symbol 'a' present on multiple clauses" }
end

subroutine s14 (p)
  integer, pointer :: p(:)
  !$omp target enter data map(to: p(1:2)) map(to: p(3:4)) ! { dg-error "Symbol 'p' present on multiple clauses" }
end

! The first two are merged, the third is not.

subroutine s15 (a)
  integer, allocatable :: a(:)
  !$omp target map(to: a(1:2)) map(from: a(1:2)) map(always, to: a(1:2))
  a(1) = 3 ! { dg-error "Symbol 'a' present on multiple clauses" "" { target *-*-* } .-1 }
  !$omp end target
end

subroutine s16 (a)
  type t
    integer :: x
  end type
  type(t), allocatable :: a(:)
  !$omp target map(to: a(1:2)) map(from: a(3:4)) ! { dg-error "Symbol 'a' present on multiple clauses" }
  a(1)%x = 3
  !$omp end target
end

! A third clause for the whole of a variable that is mapped through a pointer.

subroutine s17 (x, b, c, n, od, ch, ta)
  type t
    integer :: v
  end type
  integer :: x, b(8), c(:), n
  integer, optional :: od
  character(len=*) :: ch
  type(t) :: ta(4)
  integer :: ca(n)
  !$omp target map(to: x) map(always, from: x) map(present, alloc: x)
  x = 3 ! { dg-error "Symbol 'x' present on multiple clauses" "" { target *-*-* } .-1 }
  !$omp end target
  !$omp target map(to: b) map(always, from: b) map(present, alloc: b)
  b(1) = 3 ! { dg-error "Symbol 'b' present on multiple clauses" "" { target *-*-* } .-1 }
  !$omp end target
  !$omp target map(to: c) map(always, from: c) map(present, alloc: c)
  c(1) = 3 ! { dg-error "Symbol 'c' present on multiple clauses" "" { target *-*-* } .-1 }
  !$omp end target
  !$omp target map(to: od) map(always, from: od) map(present, alloc: od)
  od = 3 ! { dg-error "Symbol 'od' present on multiple clauses" "" { target *-*-* } .-1 }
  !$omp end target
  !$omp target map(to: ch) map(always, from: ch) map(present, alloc: ch)
  ch(1:1) = "a" ! { dg-error "Symbol 'ch' present on multiple clauses" "" { target *-*-* } .-1 }
  !$omp end target
  !$omp target map(to: ta) map(always, from: ta) map(present, alloc: ta)
  ta(1)%v = 3 ! { dg-error "Symbol 'ta' present on multiple clauses" "" { target *-*-* } .-1 }
  !$omp end target
  !$omp target map(to: ca) map(always, from: ca) map(present, alloc: ca)
  ca(1) = 3 ! { dg-error "Symbol 'ca' present on multiple clauses" "" { target *-*-* } .-1 }
  !$omp end target
end

subroutine s18 (s, q, t)
  type tt
    integer :: v
  end type
  integer, allocatable :: s
  integer, pointer :: q
  type(tt), allocatable :: t
  !$omp target map(to: s) map(present, alloc: s) map(always, from: s)
  s = 3 ! { dg-error "Symbol 's' present on multiple clauses" "" { target *-*-* } .-1 }
  !$omp end target
  !$omp target map(to: q) map(always, from: q) map(present, alloc: q)
  q = 3 ! { dg-error "Symbol 'q' present on multiple clauses" "" { target *-*-* } .-1 }
  !$omp end target
  !$omp target map(to: t) map(always, from: t) map(present, alloc: t)
  t%v = 3 ! { dg-error "Symbol 't' present on multiple clauses" "" { target *-*-* } .-1 }
  !$omp end target
  !$omp target data map(to: s) map(always, from: s) map(present, to: s)
  s = 3 ! { dg-error "Symbol 's' present on multiple clauses" "" { target *-*-* } .-1 }
  !$omp end target data
end

! The same array element in two clauses that are not merged: a local array,
! an explicit-shape, an assumed-shape and an automatic array.

subroutine s19 (a, c, n, i)
  integer :: n, i
  integer :: a(8), b(8), c(:), d(n)
  !$omp target map(to: b(2)) map(always, from: b(2)) ! { dg-error "Symbol 'b' present on multiple clauses" }
  b(2) = 3
  !$omp end target
  !$omp target map(to: a(2)) map(present, alloc: a(2)) ! { dg-error "Symbol 'a' present on multiple clauses" }
  a(2) = 3
  !$omp end target
  !$omp target map(to: c(2)) map(always, from: c(2)) ! { dg-error "Symbol 'c' present on multiple clauses" }
  c(2) = 3
  !$omp end target
  !$omp target map(to: d(2)) map(always, from: d(2)) ! { dg-error "Symbol 'd' present on multiple clauses" }
  d(2) = 3
  !$omp end target
  !$omp target map(to: b(i)) map(always, from: b(i)) ! { dg-error "Symbol 'b' present on multiple clauses" }
  b(i) = 3
  !$omp end target
end

! The first two are merged, the third is not.

subroutine s20 (a)
  integer :: a(8), b(8)
  !$omp target map(to: b(2)) map(from: b(2)) map(always, to: b(2))
  b(2) = 3 ! { dg-error "Symbol 'b' present on multiple clauses" "" { target *-*-* } .-1 }
  !$omp end target
  !$omp target map(to: a(2)) map(from: a(2)) map(present, alloc: a(2))
  a(2) = 3 ! { dg-error "Symbol 'a' present on multiple clauses" "" { target *-*-* } .-1 }
  !$omp end target
end

! On the constructs without a region too, 'target exit data' included.

subroutine s21 (a)
  integer :: a(8), b(8)
  !$omp target data map(to: b(2)) map(always, from: b(2)) ! { dg-error "Symbol 'b' present on multiple clauses" }
  b(2) = 3
  !$omp end target data
  !$omp target enter data map(to: a(2)) map(always, to: a(2)) ! { dg-error "Symbol 'a' present on multiple clauses" }
  !$omp target exit data map(from: b(2)) map(release: b(2)) ! { dg-error "Symbol 'b' present on multiple clauses" }
end
