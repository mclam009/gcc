/* { dg-do compile } */

/* An array section whose base is a pointer in a has_device_addr clause is not
   implemented.  The C front end read the INDIRECT_REF of the section as a
   decl (a tree check failure, or a wrong "not a variable" error), and the C++
   one said that the base was not a variable.  */

int *q[4];
int a[4];

void
f (int *p)
{
  #pragma omp target has_device_addr(p[0:2]) /* { dg-message "sorry, unimplemented: array section with a pointer base in 'has_device_addr' clause" } */
  p[0] = 1;
  #pragma omp target has_device_addr(p[1:2]) /* { dg-message "sorry, unimplemented: array section with a pointer base in 'has_device_addr' clause" } */
  p[1] = 1;
  #pragma omp target has_device_addr(q[1][0:2]) /* { dg-message "sorry, unimplemented: array section with a pointer base in 'has_device_addr' clause" } */
  q[1][0] = 1;
  #pragma omp target has_device_addr(a[1:2])
  a[1] = 1;
}

#ifdef __cplusplus
template <typename T>
void
g (T *p, T (&r)[4])
{
  #pragma omp target has_device_addr(p[1:2]) /* { dg-message "sorry, unimplemented: array section with a pointer base in 'has_device_addr' clause" "" { target c++ } } */
  p[1] = 1;
  #pragma omp target has_device_addr(r[1:2])
  r[1] = 1;
}

void
h (int *p)
{
  g (p, a);
}
#endif
