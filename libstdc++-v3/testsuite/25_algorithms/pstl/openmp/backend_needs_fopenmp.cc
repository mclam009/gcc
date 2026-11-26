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
// { dg-options "-D_GLIBCXX_USE_OPENMP_PAR_BACKEND=1" }
// { dg-add-options no_pch }
// { dg-prune-output "omp.h" }
// { dg-prune-output "compilation terminated" }

// The OpenMP backend of the parallel algorithms needs the program to be
// compiled with -fopenmp: -fopenmp-simd, or nothing, is an error that says so.

#include <execution>	// { dg-error "requires compiling with -fopenmp" "" { target *-*-* } 0 }
