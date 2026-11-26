/* { dg-do compile } */

/* Array sections in use_device_addr (OpenMP 5.0): what is accepted (contiguous or not, VLAs, three dimensions,
   run-time bounds, zero length) and what is still diagnosed: the contiguity rule of the other clauses (map, to,
   from, has_device_addr), use_device_ptr (which takes no sections), and the checks of the list items.  */

#define N 8
int g[4][N];

void
accepted (int n, int lo)
{
  int a2[4][N], a3[4][4][N], s = 0;
  int vla[n], vla2[n][N];

#pragma omp target data map(to: a2) use_device_addr(a2[1:2][1:4])
  s++;
#pragma omp target data map(to: a3) use_device_addr(a3[1:2][1:2][1:2])
  s++;
#pragma omp target data map(to: a3) use_device_addr(a3[0:4][1:2][0:N])
  s++;
#pragma omp target data map(to: vla) use_device_addr(vla[1:2])
  s++;
#pragma omp target data map(to: vla2) use_device_addr(vla2[1:2][1:4])
  s++;
#pragma omp target data map(to: g) use_device_addr(g[lo:2][lo:4])
  s++;
#pragma omp target data map(to: a2) use_device_addr(a2[1:0])
  s++;
#pragma omp target data map(to: a2, g) use_device_addr(a2[1:2][1:4], g[2:1][3:2])
  s++;
}

/* Sections that are not contiguous or are in clauses with another rule.  */

void
still_diagnosed (int *p, int n)
{
  int a2[4][N], s = 0;

#pragma omp target data map(to: a2[1:2][1:4]) use_device_addr(s) /* { dg-error "array section is not contiguous in 'map' clause" } */
  s++;
#pragma omp target update to(a2[1:2][1:4]) from(s) /* { dg-error "array section is not contiguous in 'to' clause" } */
#pragma omp target map(a2) has_device_addr(a2[1:2][1:4]) /* { dg-error "array section is not contiguous in 'has_device_addr' clause" } */
  s++; /* { dg-error "is not a variable in clause 'has_device_addr'" "" { target *-*-* } .-1 } */
#pragma omp target data map(to: p[0:n]) use_device_ptr(p[0:2]) /* { dg-error "expected '\\\)' before '\\\['" } */
  s++;
}

void
bad_items (int n)
{
  int a2[4][N], s = 0;

#pragma omp target data map(to: s) use_device_addr(s[0:1]) /* { dg-error "does not have pointer or array type" } */
  s++;
#pragma omp target data map(to: a2) use_device_addr(a2[-1:2][0:N]) /* { dg-error "negative low bound in array section in 'use_device_addr' clause" } */
  s++;
#pragma omp target data map(to: a2) use_device_addr(a2[1:2][1:4], a2[0:1][0:N]) /* { dg-error "'a2' appears more than once in data clauses" } */
  s++;
}
