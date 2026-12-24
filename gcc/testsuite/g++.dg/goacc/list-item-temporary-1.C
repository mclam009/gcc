// { dg-do compile }
// { dg-additional-options "-fdump-tree-gimple" }

// A temporary with a non-trivial destructor in a subscript of a list item:
// its cleanup was left outside of every cleanup point, which verify_gimple
// rejected (or lower_stmt without checking).

struct S
{
  int v;
  S (int i) : v (i) {}
  S (const S &s) : v (s.v) {}
  ~S () {}
};

int a[8][8], b[8], *p = b;

void
f ()
{
  #pragma acc parallel copy(a[S (1).v][0:2])
  a[1][0] = 1;
  #pragma acc kernels copyout(b[0:S (2).v])
  b[1] = 1;
  #pragma acc serial present(p[S (1).v:2])
  p[1] = 1;
  #pragma acc enter data copyin(b[S (1).v:2])
  #pragma acc update host(b[S (1).v:2]) device(a[S (1).v][0:2])
  #pragma acc exit data delete(b[S (1).v:2])
  #pragma acc data copy(b[S (1).v])
  b[1] = 1;
  #pragma acc parallel loop
  for (int i = 0; i < 8; i++)
    {
      #pragma acc cache(b[S (1).v:2])
      b[i] = i;
    }
}

// { dg-final { scan-tree-dump-times "S::S \\(&D\\.\[0-9\]+, " 9 "gimple" } }
// { dg-final { scan-tree-dump-times "S::~S \\(&D\\.\[0-9\]+\\);" 9 "gimple" } }
