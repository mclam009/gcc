/* { dg-require-effective-target omp_usm } */
#pragma omp requires unified_shared_memory self_maps

/* A shared-memory device runs the region on the target variables table as it
   is: it got the iterator arrays in place of the mapped variables, as the host
   fallback did.  */

#include "target-map-iterators-7.c"
