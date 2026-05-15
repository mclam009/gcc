/* { dg-do compile } */

/* Finishing the clauses merges the map clauses for the same variable:
   'map (to: x) map (from: x)' becomes 'map (tofrom: x)', which 'target enter
   data' and 'target exit data' allow.  The map type of each clause as written
   is checked nevertheless: the invalid one is diagnosed in either order and
   with the modifiers, and the valid ones are merged (map-multi-7.c).  One
   invalid clause alone is in target-data-3.c.  */

int x, y, z, a[4];

void
enter (int *p)
{
  #pragma omp target enter data map(to: x) map(from: x) /* { dg-error "54:'#pragma omp target enter data' with map-type other than 'to', 'tofrom' or 'alloc' on 'map' clause" } */
  #pragma omp target enter data map(from: x) map(to: x) /* { dg-error "43:'#pragma omp target enter data' with map-type other than 'to', 'tofrom' or 'alloc' on 'map' clause" } */
  #pragma omp target enter data map(tofrom: y) map(from: y) /* { dg-error "58:'#pragma omp target enter data' with map-type" } */
  #pragma omp target enter data map(from: y) map(tofrom: y) /* { dg-error "43:'#pragma omp target enter data' with map-type" } */
  #pragma omp target enter data map(always, to: z) map(always, from: z) /* { dg-error "70:'#pragma omp target enter data' with map-type" } */
  #pragma omp target enter data map(present, from: z) map(present, to: z) /* { dg-error "52:'#pragma omp target enter data' with map-type" } */
  #pragma omp target enter data map(always, present, to: z) map(always, present, from: z) /* { dg-error "88:'#pragma omp target enter data' with map-type" } */
  #pragma omp target enter data map(to: a[0:2]) map(from: a[0:2]) /* { dg-error "59:'#pragma omp target enter data' with map-type" } */
  #pragma omp target enter data map(from: p[0:2]) map(to: p[0:2]) /* { dg-error "43:'#pragma omp target enter data' with map-type" } */
  #pragma omp target enter data map(to: x) map(from: x) map(to: y) /* { dg-error "54:'#pragma omp target enter data' with map-type" } */
  /* Merged, this one kept the invalid map type, but at the valid clause.  */
  #pragma omp target enter data map(alloc: x) map(from: x) /* { dg-error "57:'#pragma omp target enter data' with map-type" } */
  #pragma omp target enter data map(to: x) map(tofrom: x) map(alloc: x)
  #pragma omp target enter data map(present, alloc: y) map(present, tofrom: y)
}

void
exit_ (int *p)
{
  #pragma omp target exit data map(from: x) map(to: x) /* { dg-error "53:'#pragma omp target exit data' with map-type other than 'from', 'tofrom', 'release' or 'delete' on 'map' clause" } */
  #pragma omp target exit data map(to: x) map(from: x) /* { dg-error "40:'#pragma omp target exit data' with map-type other than 'from', 'tofrom', 'release' or 'delete' on 'map' clause" } */
  #pragma omp target exit data map(tofrom: y) map(to: y) /* { dg-error "55:'#pragma omp target exit data' with map-type" } */
  #pragma omp target exit data map(alloc: y) map(from: y) /* { dg-error "43:'#pragma omp target exit data' with map-type" } */
  #pragma omp target exit data map(from: y) map(alloc: y) /* { dg-error "56:'#pragma omp target exit data' with map-type" } */
  #pragma omp target exit data map(always, from: z) map(always, to: z) /* { dg-error "69:'#pragma omp target exit data' with map-type" } */
  #pragma omp target exit data map(present, to: z) map(present, from: z) /* { dg-error "49:'#pragma omp target exit data' with map-type" } */
  #pragma omp target exit data map(present, alloc: z) map(present, from: z) /* { dg-error "52:'#pragma omp target exit data' with map-type" } */
  #pragma omp target exit data map(always, present, from: z) map(always, present, to: z) /* { dg-error "87:'#pragma omp target exit data' with map-type" } */
  #pragma omp target exit data map(always, present, to: z) map(always, present, from: z) /* { dg-error "57:'#pragma omp target exit data' with map-type" } */
  #pragma omp target exit data map(from: a[0:2]) map(to: a[0:2]) /* { dg-error "58:'#pragma omp target exit data' with map-type" } */
  #pragma omp target exit data map(to: p[0:2]) map(from: p[0:2]) /* { dg-error "40:'#pragma omp target exit data' with map-type" } */
  /* Merged, both invalid clauses became one, diagnosed once.  */
  #pragma omp target exit data map(to: y) map(alloc: y) /* { dg-error "40:'#pragma omp target exit data' with map-type" } */
  /* { dg-error "54:'#pragma omp target exit data' with map-type" "" { target *-*-* } .-1 } */
  #pragma omp target exit data map(from: x) map(tofrom: x) map(release: y)
  #pragma omp target exit data map(always, tofrom: z) map(always, from: z)
}
