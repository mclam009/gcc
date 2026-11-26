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

// { dg-do compile { target c++17 } }
// { dg-options "-fopenmp -D_GLIBCXX_USE_OPENMP_PAR_BACKEND=1" }
// { dg-require-effective-target openmp_backend }
// { dg-add-options no_pch }

// The headers of the OpenMP backend of the parallel algorithms use no name
// that a program may define as a macro: the test of the same list of names as
// 17_intro/names_pstl.cc (which includes the parallel algorithms' headers
// with the macros defined), with the OpenMP backend selected.

#include "../../../17_intro/names_pstl.cc"
