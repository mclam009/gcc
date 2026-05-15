! { dg-do compile }
! gfc_trans_omp_clauses merges the map clauses for the same variable, so that
! 'map (to: x) map (from: x)' becomes 'map (tofrom: x)', which TARGET ENTER
! DATA and TARGET EXIT DATA allow.  resolve_omp_clauses checks the map type of
! each clause as written before: the invalid one is diagnosed in either order
! and with the modifiers (c-c++-common/gomp/map-multi-6.c for C and C++).  One
! invalid clause alone is in target-data-2.f90.

subroutine enter (x, y, z)
  integer :: x, y, z(4)
  !$omp target enter data map(to: x) map(from: x) ! { dg-error "48: TARGET ENTER DATA with map-type other than TO, TOFROM or ALLOC on MAP clause" }
  !$omp target enter data map(from: x) map(to: x) ! { dg-error "37: TARGET ENTER DATA with map-type other than TO, TOFROM or ALLOC on MAP clause" }
  !$omp target enter data map(tofrom: y) map(from: y) ! { dg-error "52: TARGET ENTER DATA with map-type" }
  !$omp target enter data map(always, to: z) map(always, from: z) ! { dg-error "64: TARGET ENTER DATA with map-type" }
  !$omp target enter data map(to: z(1:2)) map(from: z(1:2)) ! { dg-error "53: TARGET ENTER DATA with map-type" }
  !$omp target enter data map(to: x) map(tofrom: x) map(alloc: x)
end subroutine

subroutine exit_ (x, y, z)
  integer :: x, y, z(4)
  !$omp target exit data map(from: x) map(to: x) ! { dg-error "47: TARGET EXIT DATA with map-type other than FROM, TOFROM, RELEASE, or DELETE on MAP clause" }
  !$omp target exit data map(to: x) map(from: x) ! { dg-error "34: TARGET EXIT DATA with map-type other than FROM, TOFROM, RELEASE, or DELETE on MAP clause" }
  !$omp target exit data map(alloc: y) map(from: y) ! { dg-error "37: TARGET EXIT DATA with map-type" }
  !$omp target exit data map(always, from: z) map(always, to: z) ! { dg-error "63: TARGET EXIT DATA with map-type" }
  !$omp target exit data map(from: x) map(tofrom: x) map(release: y)
end subroutine
