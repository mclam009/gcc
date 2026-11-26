/* { dg-do compile } */
/* { dg-additional-options "-fdump-tree-omplower" } */

/* Array sections in use_device_addr (OpenMP 5.0): the lowering.  The device address is looked up for the section's
   first element, so the bias of that element (its offset from the array, or from the value of the pointer) is added
   to the address before the construct and subtracted from the device address that comes back; nothing is added for a
   section that starts at the beginning.  */

#define N 8

void
bias_int (void)
{
  int arr_i[N];
#pragma omp target data map(tofrom: arr_i) use_device_addr(arr_i[2:4])
  arr_i[2] = 1;
}

void
bias_double (void)
{
  double arr_d[N];
#pragma omp target data map(tofrom: arr_d) use_device_addr(arr_d[3:2])
  arr_d[3] = 1;
}

void
bias_char (void)
{
  char arr_c[N];
#pragma omp target data map(tofrom: arr_c) use_device_addr(arr_c[5:2])
  arr_c[5] = 1;
}

void
bias_2d (void)
{
  int arr_2[4][N];
#pragma omp target data map(tofrom: arr_2) use_device_addr(arr_2[1:2][1:4])
  arr_2[1][1] = 1;
}

void
bias_ptr (int *ptr_p)
{
#pragma omp target data map(tofrom: ptr_p[0:N]) use_device_addr(ptr_p[3:4])
  ptr_p[0] = 1;
}

void
no_bias (void)
{
  int arr_z[N];
#pragma omp target data map(tofrom: arr_z) use_device_addr(arr_z[0:4])
  arr_z[0] = 1;
}

/* { dg-final { scan-tree-dump-times "use_device_addr\\(arr_i \\\[bias: 8\\\]\\)" 1 "omplower" } } */
/* { dg-final { scan-tree-dump-times "= &arr_i \\+ 8;" 1 "omplower" } } */
/* { dg-final { scan-tree-dump-times "= &arr_d \\+ 24;" 1 "omplower" } } */
/* { dg-final { scan-tree-dump-times "= &arr_c \\+ 5;" 1 "omplower" } } */
/* { dg-final { scan-tree-dump-times "= &arr_2 \\+ 36;" 1 "omplower" } } */
/* { dg-final { scan-tree-dump-times "= ptr_p.\[0-9\]+ \\+ 12;" 1 "omplower" } } */
/* { dg-final { scan-tree-dump-times "use_device_addr\\(arr_z\\)" 1 "omplower" } } */
/* { dg-final { scan-tree-dump-not "= &arr_z \\+" "omplower" } } */
/* The device address that comes back is moved back by the bias.  */
/* { dg-final { scan-tree-dump-times "\\+ 18446744073709551608;" 1 "omplower" { target lp64 } } } */
/* { dg-final { scan-tree-dump-times "\\+ 18446744073709551592;" 1 "omplower" { target lp64 } } } */
/* { dg-final { scan-tree-dump-times "\\+ 18446744073709551611;" 1 "omplower" { target lp64 } } } */
/* { dg-final { scan-tree-dump-times "\\+ 18446744073709551580;" 1 "omplower" { target lp64 } } } */
/* { dg-final { scan-tree-dump-times "\\+ 18446744073709551604;" 1 "omplower" { target lp64 } } } */
