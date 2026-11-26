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

// { dg-do run { target c++17 } }
// { dg-options "-fopenmp -D_GLIBCXX_USE_OPENMP_PAR_BACKEND=1" }
// { dg-require-effective-target openmp_backend }
// { dg-timeout-factor 3 }
// { dg-timeout-factor 5 { target debug_mode } }

// The test of the same name, with the OpenMP backend of the parallel algorithms instead of
// TBB (the directives of the test itself apply to its own file only).

#include "../alg_modifying_operations/transform_binary.cc"
