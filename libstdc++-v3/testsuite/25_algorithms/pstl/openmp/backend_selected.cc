// Copyright (C) 2026 Free Software Foundation, Inc.
//
// This file is part of the GNU ISO C++ Library.  This library is free
// software; you can redistribute it and/or modify it under the
// terms of the GNU General Public License as published by the
// Free Software Foundation; either version 3, or (at your option)
// any later version.

// This library is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.

// You should have received a copy of the GNU General Public License along
// with this library; see the file COPYING3.  If not see
// <http://www.gnu.org/licenses/>.

// { dg-do preprocess { target c++17 } }
// { dg-options "-fopenmp -D_GLIBCXX_USE_OPENMP_PAR_BACKEND=1" }
// { dg-require-effective-target openmp_runtime }
// { dg-add-options no_pch }

// Defining _GLIBCXX_USE_OPENMP_PAR_BACKEND to 1 selects the OpenMP backend
// of the parallel algorithms, in preference to TBB, and only that one.  The
// other tests of the backend require openmp_backend, which is false if the
// macro does not select it: this one fails then.

#include <execution>

#ifndef _PSTL_PAR_BACKEND_OPENMP
# error "the OpenMP backend is not selected"
#endif

#if defined _PSTL_PAR_BACKEND_TBB || defined _PSTL_PAR_BACKEND_SERIAL
# error "another backend is selected as well"
#endif

#ifndef _OPENMP
# error "-fopenmp does not define _OPENMP"
#endif
