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
// { dg-options "-fopenmp" }
// { dg-require-effective-target openmp_runtime }
// { dg-add-options no_pch }

// The OpenMP backend of the parallel algorithms is selected by defining
// _GLIBCXX_USE_OPENMP_PAR_BACKEND to 1 and is off otherwise, even when the
// program is compiled with -fopenmp: the default backend is TBB (if its
// header is there) or the serial one.

#include <execution>

#if _GLIBCXX_USE_OPENMP_PAR_BACKEND
# error "the OpenMP backend is on by default"
#endif

#ifdef _PSTL_PAR_BACKEND_OPENMP
# error "the OpenMP backend is selected without being asked for"
#endif

#if !defined _PSTL_PAR_BACKEND_TBB && !defined _PSTL_PAR_BACKEND_SERIAL
# error "no parallel backend is selected by default"
#endif
