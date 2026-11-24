// -*- C++ -*-
//===-- parallel_backend_omp.h --------------------------------------------===//
//
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

/// @file
/// @brief The libstdc++ backend: GCC's parallel algorithms (its PSTL) on OpenMP threads instead of TBB tasks.
///
/// libstdc++'s PSTL, inherited from LLVM's old PSTL, has the hooks for an OpenMP backend (`_PSTL_PAR_BACKEND_OPENMP`
/// in `pstl/parallel_backend.h`) but ships no header for them to include; this is that header, installed as
/// `<gcc>/include/c++/<major>/pstl/parallel_backend_omp.h`. A program selects it with `-fopenmp` and
/// `-D_GLIBCXX_USE_OPENMP_PAR_BACKEND=1`, the switch that `patches/c++config.h.patch` adds to `bits/c++config.h`; it
/// stops with an `#error` without `-fopenmp` or with an OpenMP older than 4.5. Without the macro libstdc++ keeps its
/// TBB or serial backend. The official GCC of the workspace has the header in its sources (the branch
/// `pstl-omp/gcc-<version>`), and `install.sh` copies it into other GCCs.
///
/// **What it implements.** The functions in `__pstl::__omp_backend` that the PSTL's algorithms call with the
/// `__openmp_backend_tag`, each given the PSTL's own functions for the pieces: `__parallel_for` (loops),
/// `__parallel_reduce` (the reductions behind `count`, `min_element`, the partitions and their relatives),
/// `__parallel_transform_reduce` (`reduce`, `transform_reduce`), `__parallel_strict_scan` and
/// `__parallel_transform_scan` (the scans), `__parallel_merge`, `__parallel_stable_sort` (every sort, `partial_sort`
/// too) and `__parallel_invoke` (the set operations).
///
/// **How it maps them onto OpenMP.** Every operation splits its range into pieces and runs each piece on some thread:
///
/// - *From serial code* (outside an active parallel region) a call opens a region with all the threads, even for a few
///   pieces, so that algorithms called from its element access functions can use them, and the threads take the pieces
///   in order from an `omp parallel for schedule(monotonic: dynamic, 1)` loop (so `find` and `any_of` skip the pieces
///   after a match). `__parallel_reduce` uses a plain `omp parallel` region whose threads take the pieces from a shared
///   counter. Sorts run their leaves, then each level of merges, in loops of their own. No task is created: libomp 23
///   can crash after a `std::thread` that created tasks exits.
/// - *Inside an active region* (user OpenMP code, or an element access function of another parallel algorithm) every
///   piece runs as a task of the current team, from a `taskloop`, instead of a nested region. No piece runs in the
///   calling task, except the only piece of a call that is not split, so a nested call waits for its own pieces only
///   and no element function starts inside another on the same thread. Each task takes the next piece when it starts,
///   and the pieces of tasks that a cancelled enclosing region or taskgroup discards run afterwards in the calling
///   task.
/// - *Splitting*: loops, scans, merges and sorts make at most 4 nearly equal pieces per thread (`__tasks_per_thread`),
///   partial sorts one leaf per thread, reductions up to 8 per thread by halving their ranges until no piece is
///   longer than a loop's grain (`__grain_size`). Sorts and merges split ranges longer than 500 and 2000 elements
///   (`__sort_cut_off`, `__merge_cut_off`), nested calls only ranges longer than 2000 (`__nested_grain`).
/// - *Reductions* combine their partial results in order, in the balanced binary tree that halving the range gives,
///   so a floating-point `reduce` gives the same bits whichever piece finishes first. Each combination runs on the
///   thread that completes the later operand, without barriers; in a call from serial code the calling thread posts
///   its combinations for the other threads, which belong to the runtime, and the loops that combinations call run
///   serially over ranges of up to 1.6 MB of elements (`__combination_cut_off`): the swaps of `partition`, which
///   exchange two such ranges, and the loops (`__parallel_for`, under `for_each`, `transform`, `find` and the like) of
///   the parallel algorithms called from the element access functions that a combination runs, such as
///   `min_element`'s comparator; those algorithms' reductions, scans, sorts and merges run as calls inside a region
///   do. *Scans* reduce tiles in parallel, combine the tile sums on the calling thread and then scan the tiles in
///   parallel.
/// - *Merges* split their output at matching positions of the two inputs, all found on the calling thread before any
///   piece starts, counted in the widest of the three difference types. *Sorts* sort leaves in parallel, then merge
///   pairs of runs level by level between the range and one buffer; `partial_sort` merges only the leaves' sorted
///   prefixes, and all at once on the calling thread for prefixes of at most 16000 elements (`__select_cut_off`).
/// - *`std::vector<bool>`*: the pieces of loops, sort leaves and merge outputs that the backend sees written hold
///   whole words (`__word_layout`), and reductions over bits run serially. libstdc++ does not show the backend the
///   output of `transform` or `copy`, which can still lose bits (README.md, Appendix F).
///
/// **Errors.** An exception escaping an element access function terminates the program, as the parallel policies
/// require: OpenMP terminates it in a region or task, and the work that a call does on the calling thread outside its
/// pieces (combining scan tiles, finding merge splits, operating on iterators) runs in `noexcept` functions. The
/// backend allocates its buffers before it opens a region or spawns a task, so their `std::bad_alloc` reaches the
/// caller, except a reduction's tree, which runs on the calling thread instead when memory runs out.
///
/// **Settings.** The backend reads no setting of its own: `OMP_NUM_THREADS`, `OMP_DYNAMIC`, `OMP_THREAD_LIMIT`,
/// `OMP_MAX_ACTIVE_LEVELS` and the runtime's wait policy apply as for any OpenMP code. With LLVM's libomp leave out
/// `OMP_WAIT_POLICY=active`, whose threads never stop spinning; GCC's libgomp on macOS waits on condition variables
/// whatever the setting.
///
/// README.md's Appendix C has the full design and Appendices D, E and G the measurements behind the constants. After
/// changing this header, comments included, run `patches/make_source_patches.sh` and rebuild the compiler
/// (Appendix G). Its tests: test.cpp, pieces_libstdcxx.cpp, nesting.cpp, allocations.cpp, exceptions.cpp and
/// merge_wide_index.cpp.

#ifndef _PSTL_PARALLEL_BACKEND_OMP_H
#define _PSTL_PARALLEL_BACKEND_OMP_H

#if !defined(_OPENMP)
#    error "The OpenMP parallel backend (_GLIBCXX_USE_OPENMP_PAR_BACKEND) requires compiling with -fopenmp"
#elif _OPENMP < 201511
#    error "The OpenMP parallel backend requires OpenMP 4.5 or later"
#endif

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <iterator>
#include <limits>
#include <memory>
#include <new>
#include <optional>
#include <thread>
#include <type_traits>
#include <utility>

#include <omp.h>

#include "parallel_backend_utils.h"

// Every operation splits its range into pieces and runs each piece on some thread:
// - A call made outside an active parallel region opens one, whose threads take the pieces in order from a
//   parallel for schedule(monotonic: dynamic, 1) loop. The region has all the threads even for a few pieces, so that
//   parallel algorithms called from the element access functions can use them all. Sorts run each level of merges in
//   a loop of its own. The backend creates no tasks for such calls: pstl-omp's bench/ompcost.cpp measured a region
//   with such a loop at 71 us on GCC's libgomp and 42 us on LLVM's libomp, and regions whose tasks a single thread
//   spawns at 77 to 120 us and about 1 ms (README.md, Appendix D), and libomp 23 can crash after a thread that created
//   tasks exits. libstdc++'s partition and nth_element, though, call the backend again from the combinations of a
//   reduction, inside its region, and so can the element access functions that a combination runs (the comparators of
//   min_element and minmax_element, the swaps and moves of partition and stable_partition) and the reduction of a
//   direct __parallel_reduce. Those calls run their loops (__parallel_for, under for_each, transform, find and the
//   like) serially over ranges of up to __combination_cut_off bytes of elements and their pieces as tasks beyond, and
//   their other operations as calls inside a region do, so the calling thread, which may be a short-lived one, leaves
//   its combinations to the runtime's threads.
// - A call made inside an active region (from user OpenMP code, or from an element access function of another parallel
//   algorithm) runs every piece as a task of the current team, from a taskloop, rather than nesting another region.
//   No piece runs in the calling task, and the call waits for its own tasks only, so that no invocation of an element
//   function starts inside another on the same thread. Whichever task runs first takes the next piece, so that pieces
//   start in order, and the pieces of tasks that a cancelled enclosing region or taskgroup discards run afterwards.
//
// A reduction combines the results of its pieces in a fixed binary tree, each combination on the thread that
// completes its second operand, or on another if that is the calling thread of a call from serial code. The pieces of
// a std::vector<bool> that the backend sees written, in loops, sorts and merges, hold whole words, as threads must not
// write the same word at the same time, and its reductions, which partition writes across their pieces, run serially.
//
// An exception escaping an OpenMP task or region terminates the program. That matches what the parallel policies
// require for exceptions thrown by element access functions. Those that a call runs on the calling thread outside its
// pieces, such as the combinations of a scan's tile sums, the searches that split merges and the operations on the
// iterators (their distances and copies, and moving a reduction's result, which can be an iterator), run inside
// noexcept functions, so that their exceptions terminate too, and so do calls that run serially, as they have a single
// thread or fit in one piece: libstdc++ terminates the program for other exceptions, but lets std::bad_alloc through,
// whether an element access function or the algorithm's own allocation threw it. Loops and reductions are noexcept
// as a whole, as they allocate nothing that may throw. The backend's own allocations all happen before any region
// opens or task is spawned, so std::bad_alloc from them still reaches the caller, except for a reduction's tree:
// libstdc++ calls reductions from noexcept functions, so without memory for the tree a reduction runs on the calling
// thread, in the same tree.

namespace __pstl
{
namespace __omp_backend
{

//! Raw memory buffer with automatic freeing.
template <typename _Tp>
class __buffer
{
    std::allocator<_Tp> _M_allocator;
    _Tp* _M_ptr;
    const std::size_t _M_buf_size;
    __buffer(const __buffer&) = delete;
    void
    operator=(const __buffer&) = delete;

  public:
    __buffer(std::size_t __n) : _M_allocator(), _M_ptr(_M_allocator.allocate(__n)), _M_buf_size(__n) {}
    //! A buffer that is false, without memory, if the memory runs out.
    __buffer(std::size_t __n, const std::nothrow_t&) noexcept : _M_allocator(), _M_ptr(nullptr), _M_buf_size(__n)
    {
        try
        {
            _M_ptr = _M_allocator.allocate(__n);
        }
        catch (const std::bad_alloc&)
        {
        }
    }
    operator bool() const { return _M_ptr != nullptr; }
    _Tp*
    get() const
    {
        return _M_ptr;
    }
    ~__buffer()
    {
        if (_M_ptr)
            _M_allocator.deallocate(_M_ptr, _M_buf_size);
    }
};

//! Destroys the objects that a function constructed at the start of a __buffer, however the function is left: __buffer
//! frees only the storage. Set the count once the objects exist.
template <typename _Tp>
class __destroy_guard
{
    _Tp* const _M_first;
    std::size_t _M_count = 0;

  public:
    explicit __destroy_guard(_Tp* __first) noexcept : _M_first(__first) {}
    __destroy_guard(const __destroy_guard&) = delete;
    __destroy_guard&
    operator=(const __destroy_guard&) = delete;
    void
    __constructed(std::size_t __count) noexcept
    {
        _M_count = __count;
    }
    ~__destroy_guard() { std::destroy(_M_first, _M_first + _M_count); }
};

// OpenMP cancellation only takes effect with OMP_CANCELLATION=true and a cancel directive lexically inside the task
// being cancelled, so this is a no-op: __parallel_or and __parallel_find already skip their remaining chunks once the
// result is known.
inline void
__cancel_execution()
{
}

//------------------------------------------------------------------------
// piece utilities
//------------------------------------------------------------------------

// Work is split into at most this many pieces per thread, as slack for threads that progress unevenly, such as those
// on efficiency cores.
inline constexpr int __tasks_per_thread = 4;

// Smallest sizes worth sorting or merging in parallel; the same cut-offs as the TBB backend.
inline constexpr std::size_t __sort_cut_off = 500;
inline constexpr std::size_t __merge_cut_off = 2000;

// The grain of a call made inside an active parallel region, where the rest of the team usually has work of its own,
// so that nested calls only split ranges longer than this.
inline constexpr std::size_t __nested_grain = 2000;

// The most bytes of elements in the range of a loop called from a combination of a reduction from serial code that the
// combining thread runs itself rather than in tasks: on LLVM's libomp those tasks made partition(par) of 100K elements
// on all the cores 3 to 4 times as slow (README.md, Appendices E and F). The loops are libstdc++'s partition's swaps,
// which exchange two such ranges, so up to twice as many bytes move, and those of the parallel algorithms called from
// the element access functions that a combination runs. The value was chosen by timing partition(par) of int
// elements with 12 threads on one 12-core M2 Max (Appendix E). It does not scale with the cost of an element, such as
// a swap or move that costs more than its bytes suggest, nor with the number of threads.
inline constexpr std::size_t __combination_cut_off = 1600000;

//! Number of threads that can run the pieces of a call made on the calling thread: those of the current team inside an
//! active parallel region, and otherwise those of the team that a new region would get.
inline int
__num_threads()
{
    return omp_in_parallel() ? omp_get_num_threads() : omp_get_max_threads();
}

//! A type at least as wide as long long for computing with sizes, as [iterator.traits] allows difference types narrower
//! than int, such as signed char.
template <typename _Size>
using __wide_t = std::common_type_t<_Size, long long>;

//! The type of the variable of an OpenMP loop over pieces: _Size, unless it is wider than long long, as integer-like
//! difference types such as __int128 can be ([iterator.concept.winc]), which OpenMP loops cannot count in (Clang
//! narrows them, with a warning). The pieces are few.
template <typename _Size>
using __loop_t = std::conditional_t<(sizeof(_Size) > sizeof(long long)), long long, _Size>;

//! The grain of __n elements: callers run ranges of at most this many elements serially, and split longer ones into the
//! fewest nearly equal pieces of at most this many, about __tasks_per_thread pieces per thread. It is at least __min,
//! and __nested_grain inside an active parallel region, and is capped at what _Size can hold, which is then more than
//! __n.
template <typename _Size>
_Size
__grain_size(_Size __n, int __nthreads, std::size_t __min = 1)
{
    using _Wide = __wide_t<_Size>;
    _Wide __grain = std::max(_Wide(__min), (_Wide(__n) - 1) / (_Wide(__nthreads) * __tasks_per_thread) + 1);
    if (omp_in_parallel())
        __grain = std::max(__grain, _Wide(__nested_grain));
    if constexpr (sizeof(_Size) < sizeof(int))
        __grain = std::min(__grain, _Wide(std::numeric_limits<_Size>::max()));
    return _Size(__grain);
}

//! __it advanced by __k, which may have a wider type than the iterator's difference_type.
template <typename _Iterator, typename _Size>
_Iterator
__at(_Iterator __it, _Size __k)
{
    return __it + typename std::iterator_traits<_Iterator>::difference_type(__k);
}

} // namespace __omp_backend
} // namespace __pstl

namespace std
{
// std::vector<bool>'s iterator, which <bits/stl_algobase.h> declares, by the name that libstdc++ itself uses: in debug
// mode it lies in namespace std::__cxx1998, which _GLIBCXX_STD_C names only inside namespace std.
using __pstl_omp_bit_iterator = _GLIBCXX_STD_C::_Bit_iterator;
} // namespace std

namespace __pstl
{
namespace __omp_backend
{

//! Where the elements of _Iterator lie in the words that they share: known for the iterators of std::vector<bool>,
//! their reverse iterators and debug mode's checked iterators around them, whose pieces must hold whole words when
//! they are written, as threads must not write the same word at the same time. The members are only used once
//! <vector> has defined the iterator.
template <typename _Iterator, typename = void>
struct __word_layout
{
    static constexpr bool __known = false;
};

template <typename _Iterator>
struct __word_layout<_Iterator, std::enable_if_t<std::is_same_v<_Iterator, std::__pstl_omp_bit_iterator>>>
{
    static constexpr bool __known = true;
    static constexpr unsigned __word = unsigned(__CHAR_BIT__ * sizeof(*std::declval<const _Iterator&>()._M_p));

    static unsigned
    __offset(const _Iterator& __it)
    {
        return __it._M_offset;
    }
};

//! A reverse iterator's elements run down from the one before base(): they reach a word boundary after as many
//! elements as base() lies into its word.
template <typename _Iterator>
struct __word_layout<std::reverse_iterator<_Iterator>, std::enable_if_t<__word_layout<_Iterator>::__known>>
{
    static constexpr bool __known = true;
    static constexpr unsigned __word = __word_layout<_Iterator>::__word;

    static unsigned
    __offset(const std::reverse_iterator<_Iterator>& __it)
    {
        return (__word - __word_layout<_Iterator>::__offset(__it.base())) % __word;
    }
};

//! A debug mode iterator's elements lie where those of the iterator that it checks do.
template <typename _Iterator, typename _Sequence, typename _Category>
struct __word_layout<__gnu_debug::_Safe_iterator<_Iterator, _Sequence, _Category>,
                     std::enable_if_t<__word_layout<_Iterator>::__known>>
{
    static constexpr bool __known = true;
    static constexpr unsigned __word = __word_layout<_Iterator>::__word;

    static unsigned
    __offset(const __gnu_debug::_Safe_iterator<_Iterator, _Sequence, _Category>& __it)
    {
        return __word_layout<_Iterator>::__offset(__it.base());
    }
};

//! Partition of [0, __n) into __count contiguous pieces whose sizes differ by at most one, the first __n % __count
//! one longer, and empty ones at the end if __count > __n. In a std::vector<bool>, whose first element lies __offset
//! elements into a word of __word elements, the pieces hold nearly equal numbers of whole words instead; __pieces_from
//! makes them no more than the words.
template <typename _Size>
struct __chunks
{
    _Size __n;
    _Size __count;
    _Size __offset = 0;
    _Size __word = 0; // 0 for elements that do not share words

    //! Where part __i starts when __total is split into __count nearly equal parts.
    _Size
    __share(_Size __total, _Size __i) const
    {
        return _Size(__i * (__total / __count) + std::min(__i, _Size(__total % __count)));
    }
    //! The number of words that the elements lie in, without overflowing for a range as long as _Size can count.
    _Size
    __words() const
    {
        return _Size(__n / __word + (__offset + __n % __word + __word - 1) / __word);
    }
    _Size
    __begin(_Size __i) const
    {
        if (__word == 0)
            return __share(__n, __i);
        if (__i == __count)
            return __n;
        const auto __b = __share(__words(), __i) * __word - __offset;
        return __b <= 0 ? _Size(0) : __b >= __n ? __n : _Size(__b);
    }
    _Size
    __end(_Size __i) const
    {
        return __begin(_Size(__i + 1));
    }
    //! __count pieces of the __len elements that start __lo elements into this partition's range.
    __chunks
    __part(_Size __lo, _Size __len, _Size __count_of_part) const
    {
        if (__word == 0)
            return {__len, __count_of_part};
        return {__len, __count_of_part, _Size((__offset + __lo % __word) % __word), __word};
    }
};

//! __count pieces of the __n elements from __first: in a std::vector<bool> no more than the words they lie in.
template <typename _Size, typename _Iterator>
__chunks<_Size>
__pieces_from(const _Iterator& __first, _Size __n, _Size __count)
{
    if constexpr (__word_layout<_Iterator>::__known)
    {
        using _Layout = __word_layout<_Iterator>;
        const __chunks<_Size> __all{__n, __count, _Size(_Layout::__offset(__first)), _Size(_Layout::__word)};
        return {__n, std::min(__count, __all.__words()), __all.__offset, __all.__word};
    }
    else
        return {__n, __count};
}

//! Return __f(), terminating the program if it throws, as an exception escaping an OpenMP region or task would: for the
//! element access functions that a call calls on the calling thread outside its pieces.
template <typename _Fp>
auto
__no_throw(_Fp&& __f) noexcept -> decltype(__f())
{
    return __f();
}

//! Call __body(__i) for each __i in [0, __count) as tasks of the current team, inside an active parallel region, and
//! wait for them. Each task takes the next piece when it starts, so that pieces start in order of __i whichever task
//! runs first, and searches skip those after a match. A cancelled enclosing parallel region or taskgroup discards the
//! tasks that have not started, which takes no piece, so those that remain run here afterwards. Each call is made on a
//! fresh copy of __body, as TBB copies bodies between threads, so bodies may have non-const call operators. The pieces
//! are counted in std::size_t, whatever _Size is: they are few, and std::atomic of a difference type such as __int128,
//! which [iterator.concept.winc] allows, has no fetch_add.
template <typename _Size, typename _Body>
void
__spawn_each(_Size __count, const _Body& __body)
{
    const std::size_t __pieces = static_cast<std::size_t>(__count);
    const __loop_t<_Size> __tasks = __loop_t<_Size>(__count);
    std::atomic<std::size_t> __next(0);
    // Clang computes the iterations of a taskloop in unsigned 64-bit bounds of its own, whatever type the iteration
    // variable has, and warns about its own comparisons and conversions of them at the loop (tests/clang_taskloop.cpp):
    // -Wsign-compare (in -Wextra) and -Wsign-conversion, and -Wshorten-64-to-32 for a variable of fewer than 64 bits.
    // The loop itself has none of these.
#if defined(__clang__)
#    pragma clang diagnostic push
#    pragma clang diagnostic ignored "-Wsign-compare"
#    pragma clang diagnostic ignored "-Wsign-conversion"
#    pragma clang diagnostic ignored "-Wshorten-64-to-32"
#endif
    _PSTL_PRAGMA(omp taskloop num_tasks(__tasks) shared(__body, __next))
    for (__loop_t<_Size> __t = 0; __t < __tasks; ++__t)
    {
        _Body __local(__body);
        __local(_Size(__next.fetch_add(1, std::memory_order_relaxed)));
    }
#if defined(__clang__)
#    pragma clang diagnostic pop
#endif
    __omp_backend::__no_throw(
        [&]
        {
            for (std::size_t __i = __next.fetch_add(1, std::memory_order_relaxed); __i < __pieces;
                 __i = __next.fetch_add(1, std::memory_order_relaxed))
            {
                _Body __local(__body);
                __local(_Size(__i));
            }
        });
}

//! Call __body(__i) for each __i in [0, __count) on the threads of a new team, for a call made outside an active
//! parallel region, and wait for all of them. The threads take the pieces in order, so that searches skip the pieces
//! after a match, and each call is made on a fresh copy of __body, as in __spawn_each.
template <typename _Size, typename _Body>
void
__parallel_loop(_Size __count, const _Body& __body)
{
    const __loop_t<_Size> __pieces = __loop_t<_Size>(__count);
    _PSTL_PRAGMA(omp parallel for schedule(monotonic : dynamic, 1))
    for (__loop_t<_Size> __i = 0; __i < __pieces; ++__i)
    {
        _Body __local(__body);
        __local(_Size(__i));
    }
}

//! Call __body(__i) for each __i in [0, __count) and wait for all of them: as tasks of the current team inside an
//! active parallel region, and otherwise in a loop of a new team.
template <typename _Size, typename _Body>
void
__for_each_piece(_Size __count, const _Body& __body)
{
    if (omp_in_parallel())
        __omp_backend::__spawn_each(__count, __body);
    else
        __omp_backend::__parallel_loop(__count, __body);
}

//! The binary tree in which a reduction combines the results of its leaves: __reduce_rec's halving of [0, __n) into
//! leaves of at most __grain elements, so that the partial results and their combinations are the same as there,
//! where a reduction without memory for the tree runs. Nodes are numbered in preorder, so that an inner node's left
//! child follows it. The leaves can be reduced anywhere and in any order: each combination runs as soon as both of its
//! operands are ready, on the thread that provides the second, without barriers.
template <typename _Size>
class __reduction_tree
{
    static constexpr std::size_t _S_none = std::size_t(-1);

    struct _Node
    {
        std::size_t _M_parent; // _S_none for the root
        std::size_t _M_right;  // the right child of an inner node
        std::atomic<int> _M_ready; // how many of the children's results are ready
    };
    struct _Leaf
    {
        _Size _M_begin;
        std::size_t _M_node;
    };

    std::size_t _M_leaves;
    __buffer<_Node> _M_nodes;
    __buffer<_Leaf> _M_leaf; // and one past the last leaf, whose _M_begin is the end of the range

    static std::size_t
    _S_count(_Size __n, _Size __grain)
    {
        return __n <= __grain ? 1 : _S_count(_Size(__n / 2), __grain) + _S_count(_Size(__n - __n / 2), __grain);
    }

    //! Lay out the subtree of the __n elements from __begin from node __v on, and return the node that follows it.
    std::size_t
    _M_build(std::size_t __v, std::size_t __parent, _Size __begin, _Size __n, _Size __grain, std::size_t& __leaf)
    {
        _Node* const __node = ::new (static_cast<void*>(_M_nodes.get() + __v)) _Node{__parent, 0, {0}};
        if (__n <= __grain)
        {
            ::new (static_cast<void*>(_M_leaf.get() + __leaf++)) _Leaf{__begin, __v};
            return __v + 1;
        }
        const _Size __half = __n / 2;
        __node->_M_right = _M_build(__v + 1, __v, __begin, __half, __grain, __leaf);
        return _M_build(__node->_M_right, __v, _Size(__begin + __half), _Size(__n - __half), __grain, __leaf);
    }

  public:
    //! A tree that is false, and unusable, if the memory for it runs out.
    __reduction_tree(_Size __n, _Size __grain)
        : _M_leaves(_S_count(__n, __grain)), _M_nodes(2 * _M_leaves - 1, std::nothrow),
          _M_leaf(_M_leaves + 1, std::nothrow)
    {
        if (!*this)
            return;
        std::size_t __leaf = 0;
        _M_build(0, _S_none, _Size(0), __n, __grain, __leaf);
        ::new (static_cast<void*>(_M_leaf.get() + _M_leaves)) _Leaf{__n, _S_none};
    }

    explicit operator bool() const { return _M_nodes && _M_leaf; }
    std::size_t
    __leaf_count() const
    {
        return _M_leaves;
    }
    std::size_t
    __node_count() const
    {
        return 2 * _M_leaves - 1;
    }
    //! The node of leaf __i, which covers [__leaf_begin(__i), __leaf_end(__i)).
    std::size_t
    __leaf_node(std::size_t __i) const
    {
        return _M_leaf.get()[__i]._M_node;
    }
    _Size
    __leaf_begin(std::size_t __i) const
    {
        return _M_leaf.get()[__i]._M_begin;
    }
    _Size
    __leaf_end(std::size_t __i) const
    {
        return _M_leaf.get()[__i + 1]._M_begin;
    }

    //! What __arrive returns when this thread has nothing to combine.
    static constexpr std::size_t __none = _S_none;

    //! Called once node __v's result is ready: __v's parent if the parent's other child's result is ready too, so that
    //! this thread combines the two, and __none at the root or if the thread that provides the other one combines them.
    std::size_t
    __arrive(std::size_t __v) const
    {
        const std::size_t __p = _M_nodes.get()[__v]._M_parent;
        // The release publishes this child's result to the thread that provides the other, and the acquire makes the
        // other child's result visible here.
        if (__p == _S_none || _M_nodes.get()[__p]._M_ready.fetch_add(1, std::memory_order_acq_rel) == 0)
            return _S_none;
        return __p;
    }

    //! Move the results of inner node __p's children into __p's, combined with __reduction.
    template <typename _Value, typename _Reduction>
    void
    __combine(std::size_t __p, _Value* __values, _Reduction& __reduction) const
    {
        _Value* const __left = __values + (__p + 1);
        _Value* const __right = __values + _M_nodes.get()[__p]._M_right;
        ::new (static_cast<void*>(__values + __p)) _Value(__reduction(std::move(*__left), std::move(*__right)));
        std::destroy_at(__left);
        std::destroy_at(__right);
    }

    //! Called once node __v's result is in __values[__v]: combine the results of the children of each ancestor into the
    //! ancestor's while the other child's result is ready too, stopping at the root or at an ancestor whose other child
    //! the thread that provides it combines.
    template <typename _Value, typename _Reduction>
    void
    __climb(std::size_t __v, _Value* __values, _Reduction& __reduction) const
    {
        for (std::size_t __p = __arrive(__v); __p != _S_none; __p = __arrive(__p))
            __combine(__p, __values, __reduction);
    }
};

//! Whether this thread is combining partial results in __reduce_in_region's team, where the loops that a combination
//! calls run serially over ranges of up to __combination_cut_off bytes of elements (__serial_in_combination). The mark
//! reaches the element access functions that the combination runs too, and the parallel algorithms that they call,
//! also on the primary thread of an OpenMP region that they open: their loops (__parallel_for) run serially the same
//! way, while their other operations run as calls inside a region do. Other threads and the leaves are not marked.
inline thread_local bool __in_combination = false;

//! Marks this thread as combining in __reduce_in_region's team while it lives.
class __combination_scope
{
    const bool _M_outer = __in_combination;

  public:
    __combination_scope() noexcept { __in_combination = true; }
    __combination_scope(const __combination_scope&) = delete;
    __combination_scope&
    operator=(const __combination_scope&) = delete;
    ~__combination_scope() { __in_combination = _M_outer; }
};

//! The combinations of __tree's nodes that the calling thread of __reduce_in_region left to the others, which it posts
//! in order and which the others take in order.
struct __left_combinations
{
    std::size_t* __nodes; // room for one per leaf, as the calling thread leaves at most one per leaf
    std::atomic<std::size_t> __posted{0};
    std::atomic<std::size_t> __taken{0};

    //! Called by the calling thread only.
    void
    __post(std::size_t __p)
    {
        const std::size_t __k = __posted.load(std::memory_order_relaxed);
        __nodes[__k] = __p;
        // Publishes the node and, through the calling thread's acquire in __arrive, both of its children's results.
        __posted.store(__k + 1, std::memory_order_release);
    }

    //! Combine every node posted so far that no other thread has taken, and climb from each.
    template <typename _Size, typename _Value, typename _Reduction>
    void
    __take(const __reduction_tree<_Size>& __tree, _Value* __values, _Reduction& __reduction)
    {
        std::size_t __t = __taken.load(std::memory_order_relaxed);
        while (__t < __posted.load(std::memory_order_acquire))
            if (__taken.compare_exchange_weak(__t, __t + 1, std::memory_order_relaxed))
            {
                const __combination_scope __scope;
                __tree.__combine(__nodes[__t], __values, __reduction);
                __tree.__climb(__nodes[__t], __values, __reduction);
                __t = __taken.load(std::memory_order_relaxed);
            }
    }
};

//! Reduce the leaves of __tree in a new team, for a call made outside an active parallel region, where __leaf(__i)
//! puts leaf __i's result in __values and returns its node. The threads take the leaves in order and climb from each,
//! except the calling thread, thread 0, which leaves each combination that falls to it to the others: a combination
//! can call the backend again, as libstdc++'s partition's do, and inside the region such a call can create tasks, while
//! libomp 23 can crash once a thread that created tasks exits (README.md, Appendix F). The calling thread may be a
//! short-lived std::thread; the others belong to the runtime. They take the combinations left to them before each leaf
//! and, once no leaf is left, until the calling thread has finished its last. They mark their combinations, not their
//! leaves, with __combination_scope, so that the loops that the combinations call, partition's swaps and those of the
//! parallel algorithms that the reduction's element access functions call there, run serially over ranges of up to
//! __combination_cut_off bytes of elements: as tasks they made partition(par) of 100K elements on all the cores 3 to 4
//! times as slow on libomp, whose threads queued for the locks of each other's task queues (README.md, Appendix F).
//! Compiled by Clang, the calling thread then waits until the others are done before it reaches the end of
//! the region, a task scheduling point, where it could take a task that creates others: a taskloop that Clang compiled
//! leaves creating part of its tasks to a task when they are many (KMP_TASKLOOP_MIN_TASKS, by default 10 per thread
//! but at most 256). GCC's taskloops create all their tasks on the encountering thread, on libgomp and on libomp alike
//! (GOMP_taskloop), and the wait cost a call 10 to 60 us on libgomp (README.md, Appendix E), presumably as the calling
//! thread then reaches the barrier last and wakes the others itself. A team of one thread does everything.
template <typename _Size, typename _Value, typename _Leaf, typename _Reduction>
void
__reduce_in_region(const __reduction_tree<_Size>& __tree, _Value* __values, std::size_t* __left, const _Leaf& __leaf,
                   const _Reduction& __reduction)
{
    const std::size_t __leaves = __tree.__leaf_count();
    std::atomic<std::size_t> __next(0);
    __left_combinations __combinations{__left};
    // Keep yielding: the atomic-wait variants gave no consistent gain with libgomp or libomp (README.md, Appendix E).
    std::atomic<bool> __caller_busy(true);
#if defined(__clang__)
    std::atomic<int> __others_done(0);
#endif
    _PSTL_PRAGMA(omp parallel)
    {
        const bool __first_thread = omp_get_thread_num() == 0;
        const int __threads = omp_get_num_threads();
        const bool __caller = __first_thread && __threads > 1;
        for (;;)
        {
            if (!__caller)
                __combinations.__take(__tree, __values, __reduction);
            const std::size_t __i = __next.fetch_add(1);
            if (__i >= __leaves)
                break;
            const std::size_t __v = __leaf(__i);
            if (!__caller)
            {
                const __combination_scope __scope;
                __tree.__climb(__v, __values, __reduction);
            }
            else if (const std::size_t __p = __tree.__arrive(__v); __p != __tree.__none)
                __combinations.__post(__p);
        }
        if (__first_thread)
        {
            __caller_busy.store(false);
#if defined(__clang__)
            // Every task of the others' combinations has finished once they are done, as a call waits for its tasks.
            while (__others_done.load() < __threads - 1)
                std::this_thread::yield();
#endif
        }
        else
        {
            for (;;)
            {
                // Once this reads false, the calling thread has posted all it leaves to the others.
                const bool __busy = __caller_busy.load();
                __combinations.__take(__tree, __values, __reduction);
                if (!__busy)
                    break;
                std::this_thread::yield();
            }
#if defined(__clang__)
            __others_done.fetch_add(1);
#endif
        }
    }
}

//------------------------------------------------------------------------
// parallel_for
//------------------------------------------------------------------------

//! The size of the elements of a loop over a range of _Index, for __combination_cut_off: that of the iterator's value
//! type, and a nominal 8 bytes for a loop over indices, as each index presumably reaches a word of data or more. Only
//! direct calls of the backend loop over indices: libstdc++'s algorithms pass it iterators.
template <typename _Index, typename = void>
inline constexpr std::size_t __element_size = 8;
template <typename _Index>
inline constexpr std::size_t
    __element_size<_Index, std::void_t<typename std::iterator_traits<_Index>::value_type>> =
        sizeof(typename std::iterator_traits<_Index>::value_type);

//! Whether a loop over __n elements of _Index, called by a combination of __reduce_in_region's team (__in_combination),
//! runs on the calling thread: when its range is no longer than __combination_cut_off bytes. In a team of one thread,
//! which is no active region, it runs as from serial code.
template <typename _Index, typename _Size>
bool
__serial_in_combination(_Size __n)
{
    using _Wide = __wide_t<_Size>;
    return __in_combination && _Wide(__n) <= _Wide(__combination_cut_off / __element_size<_Index>) && omp_in_parallel();
}

//! Evaluation of brick f[i,j) for each subrange [i,j) of [first,last). Noexcept, as it allocates nothing: what it runs
//! on the calling thread, the iterators' distance and copies and the brick of a call that is not split or that a
//! combination of a reduction from serial code makes (__serial_in_combination), terminates the program if it throws,
//! as the pieces do.
template <class _ExecutionPolicy, class _Index, class _Fp>
void
__parallel_for(__pstl::__internal::__openmp_backend_tag, _ExecutionPolicy&&, _Index __first, _Index __last,
               _Fp __f) noexcept
{
    using _Size = decltype(__last - __first);
    const _Size __n = __last - __first;
    const int __nthreads = __omp_backend::__num_threads();
    const _Size __grain = __omp_backend::__grain_size(__n, __nthreads);
    if (__nthreads < 2 || __n <= __grain || __omp_backend::__serial_in_combination<_Index>(__n))
    {
        if (__n > 0)
            __f(__first, __last);
        return;
    }
    // In a std::vector<bool>, pieces of whole words, as __f may write the range.
    const __chunks<_Size> __parts = __omp_backend::__pieces_from(__first, __n, _Size((__n - 1) / __grain + 1));
    if (__parts.__count < 2)
    {
        __f(__first, __last);
        return;
    }
    __omp_backend::__for_each_piece(__parts.__count,
                                    [__first, __f, __parts](_Size __i) mutable
                                    { __f(__first + __parts.__begin(__i), __first + __parts.__end(__i)); });
}

//------------------------------------------------------------------------
// parallel_reduce
//------------------------------------------------------------------------

//! The reduction of __reduction_tree's leaves in its tree, on the calling thread: for reductions without memory for
//! the tree.
template <class _Index, class _Size, class _Value, typename _RealBody, typename _Reduction>
_Value
__reduce_rec(_Index __first, _Index __last, _Size __grain, const _Value& __identity, const _RealBody& __real_body,
             const _Reduction& __reduction)
{
    const _Size __n = __last - __first;
    if (__n <= __grain)
        return __real_body(__first, __last, __identity);

    // Halving keeps the operands in order, since callers such as partition rely on associativity alone, and keeps the
    // tree balanced: a left-to-right chain would make stable_partition's rotations cost O(n) per chunk.
    const _Index __middle = __first + _Size(__n / 2);
    _Value __left = __omp_backend::__reduce_rec(__first, __middle, __grain, __identity, __real_body, __reduction);
    return __reduction(std::move(__left),
                       __omp_backend::__reduce_rec(__middle, __last, __grain, __identity, __real_body, __reduction));
}

//! Evaluation of brick f[i,j) for each subrange [i,j) of [first,last), combining the results with reduction. Noexcept,
//! as in __parallel_for: its buffers are optional, and moving the result, which for min_element and its relatives is
//! an iterator, terminates the program if it throws.
template <class _ExecutionPolicy, class _Value, class _Index, typename _RealBody, typename _Reduction>
_Value
__parallel_reduce(__pstl::__internal::__openmp_backend_tag, _ExecutionPolicy&&, _Index __first, _Index __last,
                  const _Value& __identity, const _RealBody& __real_body, const _Reduction& __reduction) noexcept
{
    using _Size = decltype(__last - __first);
    const _Size __n = __last - __first;
    const int __nthreads = __omp_backend::__num_threads();
    const _Size __grain = __omp_backend::__grain_size(__n, __nthreads);
    // The bits of a std::vector<bool> are reduced serially: partition's and stable_partition's reductions write the
    // range, in pieces that the halving does not cut at words and in combinations that span pieces.
    if (__nthreads < 2 || __n <= __grain || __word_layout<_Index>::__known)
    {
        if (__n < 1)
            return __identity;
        return __real_body(__first, __last, __identity);
    }
    const __reduction_tree<_Size> __tree(__n, __grain);
    __buffer<_Value> __buf(__tree.__node_count(), std::nothrow);
    __buffer<std::size_t> __left(__tree.__leaf_count(), std::nothrow);
    if (!__tree || !__buf || !__left)
        // Without memory for the tree, in the same tree on this thread: libstdc++ calls reductions from noexcept
        // functions, such as stable_partition and nth_element, where std::bad_alloc would terminate the program.
        return __omp_backend::__reduce_rec(__first, __last, __grain, __identity, __real_body, __reduction);
    _Value* const __values = __buf.get();
    const auto __leaf = [&](std::size_t __i)
    {
        const std::size_t __v = __tree.__leaf_node(__i);
        ::new (static_cast<void*>(__values + __v))
            _Value(__real_body(__first + __tree.__leaf_begin(__i), __first + __tree.__leaf_end(__i), __identity));
        return __v;
    };
    // partition's combinations call the backend again, so from serial code the calling thread leaves them to others.
    if (omp_in_parallel())
        __omp_backend::__spawn_each(__tree.__leaf_count(),
                                    [&](std::size_t __i) { __tree.__climb(__leaf(__i), __values, __reduction); });
    else
        __omp_backend::__reduce_in_region(__tree, __values, __left.get(), __leaf, __reduction);
    _Value __result(std::move(*__values));
    std::destroy_at(__values);
    return __result;
}

//------------------------------------------------------------------------
// parallel_transform_reduce
//
// Notation:
//      r(i,j,init) returns reduction of init with reduction over [i,j)
//      u(i) returns f(i,i+1,identity) for a hypothetical left identity element of r
//      c(x,y) combines values x and y that were the result of r or u
//------------------------------------------------------------------------

//! The transform-reduction of __reduction_tree's leaves in its tree, on the calling thread: for reductions without
//! memory for the tree.
template <class _Tp, class _Index, class _Size, class _Up, class _Cp, class _Rp>
_Tp
__transform_reduce_rec(_Index __first, _Index __last, _Size __grain, _Up __u, _Cp __combine, _Rp __brick_reduce)
{
    const _Size __n = __last - __first;
    if (__n <= __grain)
    {
        // With no identity element to start from, seed the sum with the leaf's first two elements: c(u(i), u(i+1))
        // is guaranteed to convert to _Tp even where u(i) alone is not.
        _Tp __init = __combine(__u(__first), __u(__first + 1));
        return __brick_reduce(__first + 2, __last, std::move(__init));
    }
    const _Index __middle = __first + _Size(__n / 2);
    _Tp __left =
        __omp_backend::__transform_reduce_rec<_Tp>(__first, __middle, __grain, __u, __combine, __brick_reduce);
    return __combine(std::move(__left), __omp_backend::__transform_reduce_rec<_Tp>(__middle, __last, __grain, __u,
                                                                                   __combine, __brick_reduce));
}

//! Noexcept, as __parallel_reduce.
template <class _ExecutionPolicy, class _Index, class _Up, class _Tp, class _Cp, class _Rp>
_Tp
__parallel_transform_reduce(__pstl::__internal::__openmp_backend_tag, _ExecutionPolicy&&, _Index __first, _Index __last,
                            _Up __u, _Tp __init, _Cp __combine, _Rp __brick_reduce) noexcept
{
    using _Size = decltype(__last - __first);
    const _Size __n = __last - __first;
    const int __nthreads = __omp_backend::__num_threads();
    // Only ranges longer than the grain are halved, so a grain of at least 3 gives every leaf at least two elements.
    const _Size __grain = __omp_backend::__grain_size(__n, __nthreads, 3);
    if (__nthreads < 2 || __n <= __grain)
        return __brick_reduce(__first, __last, std::move(__init));
    const __reduction_tree<_Size> __tree(__n, __grain);
    __buffer<_Tp> __buf(__tree.__node_count(), std::nothrow);
    if (!__tree || !__buf)
        // Without memory for the tree, in the same tree on this thread, as in __parallel_reduce.
        return __combine(std::move(__init), __omp_backend::__transform_reduce_rec<_Tp>(__first, __last, __grain, __u,
                                                                                       __combine, __brick_reduce));
    _Tp* const __values = __buf.get();
    __omp_backend::__for_each_piece(
        __tree.__leaf_count(),
        [&__tree, __values, __first, __u, __combine, __brick_reduce](std::size_t __i) mutable
        {
            // Seeded with the leaf's first two elements, as in __transform_reduce_rec.
            const _Index __b = __first + __tree.__leaf_begin(__i);
            _Tp __seed = __combine(__u(__b), __u(__b + 1));
            const std::size_t __v = __tree.__leaf_node(__i);
            ::new (static_cast<void*>(__values + __v))
                _Tp(__brick_reduce(__b + 2, __first + __tree.__leaf_end(__i), std::move(__seed)));
            __tree.__climb(__v, __values, __combine);
        });
    _Tp __result = __combine(std::move(__init), std::move(*__values));
    std::destroy_at(__values);
    return __result;
}

//------------------------------------------------------------------------
// parallel_strict_scan
//------------------------------------------------------------------------

// Let i:len denote a counted interval of length n starting at i.  s denotes a generalized-sum value.
// Expected actions of the functors are:
//     reduce(i,len) -> s  -- return reduction value of i:len.
//     combine(s1,s2) -> s -- return merged sum
//     apex(s) -- do any processing necessary between reduce and scan.
//     scan(i,len,initial) -- perform scan over i:len starting with initial.
// The initial range 0:n is partitioned into consecutive subranges.
// reduce and scan are each called exactly once per subrange, on the same subranges.
// Thus callers can rely upon side effects in reduce.
// combine must not throw an exception.
// apex is called exactly once, after all calls to reduce and before all calls to scan.
template <class _ExecutionPolicy, typename _Index, typename _Tp, typename _Rp, typename _Cp, typename _Sp, typename _Ap>
void
__parallel_strict_scan(__pstl::__internal::__openmp_backend_tag, _ExecutionPolicy&&, _Index __n, _Tp __initial,
                       _Rp __reduce, _Cp __combine, _Sp __scan, _Ap __apex)
{
    const int __nthreads = __omp_backend::__num_threads();
    const _Index __grain = __omp_backend::__grain_size(__n, __nthreads);
    if (__nthreads < 2 || __n <= __grain)
    {
        __omp_backend::__no_throw(
            [&]
            {
                _Tp __sum = __initial;
                if (__n)
                    __sum = __combine(__sum, __reduce(_Index(0), __n));
                __apex(__sum);
                if (__n)
                    __scan(_Index(0), __n, __initial);
            });
        return;
    }
    const _Index __ntiles = _Index((__n - 1) / __grain + 1);
    const __chunks<_Index> __tiles{__n, __ntiles};
    __buffer<_Tp> __buf(static_cast<std::size_t>(__ntiles));
    _Tp* __r = __buf.get();
    __destroy_guard<_Tp> __destroy_tiles(__r);
    // Only the allocation may throw. The copies of the functors that the loops' bodies hold, and of the iterators in
    // them, are made on this thread too, after the tiles' sums exist (std::bad_alloc from them reached the caller and
    // leaked the sums).
    __omp_backend::__no_throw(
        [&]
        {
            // Outside an active parallel region each of the two loops runs in a region of its own, and the calling
            // thread combines the tile results in between.
            __omp_backend::__for_each_piece(__ntiles,
                                            [__tiles, __r, __reduce](_Index __t) mutable
                                            {
                                                const _Index __i = __tiles.__begin(__t);
                                                ::new (static_cast<void*>(__r + __t))
                                                    _Tp(__reduce(__i, __tiles.__end(__t) - __i));
                                            });
            __destroy_tiles.__constructed(static_cast<std::size_t>(__ntiles));
            // With only a few tiles per thread, one serial pass is the cheapest way to replace each tile's sum by the
            // exclusive prefix that its scan starts from.
            _Tp __sum = __initial;
            for (_Index __t = 0; __t < __ntiles; ++__t)
            {
                _Tp __next = __combine(__sum, __r[__t]);
                __r[__t] = std::move(__sum);
                __sum = std::move(__next);
            }
            __apex(__sum);
            __omp_backend::__for_each_piece(__ntiles,
                                            [__tiles, __r, __scan](_Index __t) mutable
                                            {
                                                const _Index __i = __tiles.__begin(__t);
                                                __scan(__i, __tiles.__end(__t) - __i, __r[__t]);
                                            });
        });
}

//------------------------------------------------------------------------
// parallel_transform_scan
//
// Same notation as parallel_transform_reduce, plus
//      s(i,j,init) scans [i,j) starting from init and returns the sum of init with [i,j)
//------------------------------------------------------------------------

template <class _ExecutionPolicy, class _Index, class _Up, class _Tp, class _Cp, class _Rp, class _Sp>
_Tp
__parallel_transform_scan(__pstl::__internal::__openmp_backend_tag, _ExecutionPolicy&&, _Index __n, _Up __u,
                          _Tp __init, _Cp __combine, _Rp __brick_reduce, _Sp __scan)
{
    // Tiles after the first seed their sums with two elements, as in __transform_reduce_rec, so they need at least two.
    const int __nthreads = __omp_backend::__num_threads();
    const _Index __ntiles = _Index(__n / __omp_backend::__grain_size(__n, __nthreads, 2));
    if (__nthreads < 2 || __ntiles < 2)
        return __omp_backend::__no_throw([&]() -> _Tp { return __scan(_Index(0), __n, std::move(__init)); });

    const __chunks<_Index> __tiles{__n, __ntiles};
    // __r[__t] becomes the sum of __init and tiles [0, __t]; nothing depends on the last tile's sum.
    __buffer<_Tp> __buf(static_cast<std::size_t>(__ntiles - 1));
    _Tp* __r = __buf.get();
    __destroy_guard<_Tp> __destroy_tiles(__r);
    // Only the allocation may throw, as in __parallel_strict_scan.
    return __omp_backend::__no_throw(
        [&]() -> _Tp
        {
            std::optional<_Tp> __result;
            // Outside an active parallel region each of the two loops runs in a region of its own, as in
            // __parallel_strict_scan.
            __omp_backend::__for_each_piece(
                _Index(__ntiles - 1),
                [__tiles, __r, __u, __combine, __brick_reduce, &__init](_Index __t) mutable
                {
                    const _Index __i = __tiles.__begin(__t), __j = __tiles.__end(__t);
                    if (__t == 0)
                        ::new (static_cast<void*>(__r)) _Tp(__brick_reduce(__i, __j, __init));
                    else
                        ::new (static_cast<void*>(__r + __t))
                            _Tp(__brick_reduce(__i + 2, __j, __combine(__u(__i), __u(__i + 1))));
                });
            __destroy_tiles.__constructed(static_cast<std::size_t>(__ntiles - 1));
            for (_Index __t = 1; __t < __ntiles - 1; ++__t)
                __r[__t] = __combine(__r[__t - 1], __r[__t]);
            __omp_backend::__for_each_piece(
                __ntiles,
                [__tiles, __r, __scan, __ntiles, &__init, &__result](_Index __t) mutable
                {
                    _Tp __sum = __scan(__tiles.__begin(__t), __tiles.__end(__t), __t == 0 ? __init : __r[__t - 1]);
                    if (__t == __ntiles - 1)
                        __result.emplace(std::move(__sum));
                });
            return std::move(*__result);
        });
}

//------------------------------------------------------------------------
// parallel_merge
//------------------------------------------------------------------------

//! How many of the first __k elements of the stable merge of [__xs, __xs + __nx) and [__ys, __ys + __ny) come from the
//! first range, whose elements precede equivalent elements of the second.
template <typename _Iterator1, typename _Iterator2, typename _Size, typename _Compare>
_Size
__split(_Iterator1 __xs, _Size __nx, _Iterator2 __ys, _Size __ny, _Size __k, _Compare& __comp)
{
    _Size __lo = std::max(_Size(0), _Size(__k - __ny));
    _Size __hi = std::min(__k, __nx);
    while (__lo < __hi)
    {
        const _Size __mid = _Size(__lo + (__hi - __lo) / 2);
        if (__comp(*__omp_backend::__at(__ys, __k - __mid - 1), *__omp_backend::__at(__xs, __mid)))
            __hi = __mid;
        else
            __lo = _Size(__mid + 1);
    }
    return __lo;
}

//! Merge sorted [xs,xe) and [ys,ye) into zs in pieces of the output that are each merged by
//! leaf_merge(xs,xe,ys,ye,zs,comp), split at matching positions of the two ranges, which keeps the merge stable:
//! elements of [xs,xe) precede equivalent elements of [ys,ye). Everything but the allocation of the splits runs in
//! __no_throw, the iterators' distances and copies too, as libstdc++'s parallel __pattern_merge has no
//! __except_handler.
template <class _ExecutionPolicy, typename _RandomAccessIterator1, typename _RandomAccessIterator2,
          typename _RandomAccessIterator3, typename _Compare, typename _LeafMerge>
void
__parallel_merge(__pstl::__internal::__openmp_backend_tag, _ExecutionPolicy&&, _RandomAccessIterator1 __xs,
                 _RandomAccessIterator1 __xe, _RandomAccessIterator2 __ys, _RandomAccessIterator2 __ye,
                 _RandomAccessIterator3 __zs, _Compare __comp, _LeafMerge __leaf_merge)
{
    // The output's difference type counts the whole output, which those of the inputs may not.
    using _Size = std::common_type_t<typename std::iterator_traits<_RandomAccessIterator1>::difference_type,
                                     typename std::iterator_traits<_RandomAccessIterator2>::difference_type,
                                     typename std::iterator_traits<_RandomAccessIterator3>::difference_type>;
    const _Size __nx = __omp_backend::__no_throw([&] { return _Size(__xe - __xs); });
    const _Size __ny = __omp_backend::__no_throw([&] { return _Size(__ye - __ys); });
    const _Size __n = _Size(__nx + __ny);
    const int __nthreads = __omp_backend::__num_threads();
    const _Size __grain = __omp_backend::__grain_size(__n, __nthreads, __merge_cut_off);
    if (__nthreads < 2 || __n <= __grain)
    {
        __omp_backend::__no_throw([&] { __leaf_merge(__xs, __xe, __ys, __ye, __zs, __comp); });
        return;
    }
    // In a std::vector<bool>, pieces of whole words of the output.
    const __chunks<_Size> __parts = __omp_backend::__pieces_from(__zs, __n, _Size((__n - 1) / __grain + 1));
    if (__parts.__count < 2)
    {
        __omp_backend::__no_throw([&] { __leaf_merge(__xs, __xe, __ys, __ye, __zs, __comp); });
        return;
    }
    // All the splits are found before any piece merges, as the leaf merges of inplace_merge move elements out of the
    // ranges that the searches read. They run on this thread, where an exception terminates as in a piece.
    __buffer<_Size> __buf(static_cast<std::size_t>(__parts.__count) + 1);
    _Size* const __splits = __buf.get();
    __omp_backend::__no_throw(
        [&]
        {
            for (__wide_t<_Size> __i = 0; __i <= __parts.__count; ++__i)
                __splits[__i] = __omp_backend::__split(__xs, __nx, __ys, __ny, __parts.__begin(_Size(__i)), __comp);
            __omp_backend::__for_each_piece(
                __parts.__count,
                [__xs, __ys, __zs, __splits, __parts, __comp, __leaf_merge](_Size __i) mutable
                {
                    const _Size __k0 = __parts.__begin(__i), __k1 = __parts.__end(__i);
                    const _Size __i0 = __splits[__i], __i1 = __splits[__i + 1];
                    __leaf_merge(__omp_backend::__at(__xs, __i0), __omp_backend::__at(__xs, __i1),
                                 __omp_backend::__at(__ys, __k0 - __i0), __omp_backend::__at(__ys, __k1 - __i1),
                                 __omp_backend::__at(__zs, __k0), __comp);
                });
        });
}

//------------------------------------------------------------------------
// parallel_stable_sort
//------------------------------------------------------------------------

//! Move-construct *__from into the uninitialized storage *__to.
struct __move_construct_value
{
    template <typename _Iterator, typename _Pointer>
    void
    operator()(_Iterator __from, _Pointer __to) const
    {
        using _Tp = typename std::iterator_traits<_Pointer>::value_type;
        ::new (static_cast<void*>(std::addressof(*__to))) _Tp(std::move(*__from));
    }
};

//! Move-assign *__from to *__to, then destroy *__from.
struct __move_assign_destroy_value
{
    template <typename _Pointer, typename _Iterator>
    void
    operator()(_Pointer __from, _Iterator __to) const
    {
        using _Tp = typename std::iterator_traits<_Pointer>::value_type;
        *__to = std::move(*__from);
        (*__from).~_Tp();
    }
};

//! Stable merge of sorted [__xs, __xe) and [__ys, __ye) into __zs, moving every element with _MoveValue.
template <typename _MoveValue, typename _Iterator, typename _Out, typename _Compare>
void
__move_merge(_Iterator __xs, _Iterator __xe, _Iterator __ys, _Iterator __ye, _Out __zs, _Compare& __comp)
{
    for (; __xs != __xe; ++__zs)
    {
        if (__ys == __ye)
        {
            for (; __xs != __xe; ++__xs, (void)++__zs)
                _MoveValue()(__xs, __zs);
            return;
        }
        if (__comp(*__ys, *__xs))
        {
            _MoveValue()(__ys, __zs);
            ++__ys;
        }
        else
        {
            _MoveValue()(__xs, __zs);
            ++__xs;
        }
    }
    for (; __ys != __ye; ++__ys, (void)++__zs)
        _MoveValue()(__ys, __zs);
}

//! The runs of a level of merges, every __width leaves of a sort: run __r starts where its first leaf does, and
//! pairs of runs, the second of the last pair possibly empty, merge into __per_pair pieces each.
template <typename _Size>
struct __merge_level
{
    __chunks<_Size> __leaf;
    _Size __width;
    _Size __pairs;
    _Size __per_pair;

    // Leaf and run numbers are computed in a wide type, as twice the number of leaves may not fit in _Size.
    using _Wide = __wide_t<_Size>;

    __merge_level(const __chunks<_Size>& __leaves, _Size __w)
        : __leaf(__leaves), __width(__w), __pairs(_Size((_Wide(__leaves.__count) - 1) / (2 * _Wide(__w)) + 1)),
          __per_pair(std::max(_Size(1), _Size(__leaves.__count / __pairs)))
    {
    }
    _Size
    __run(_Wide __r) const
    {
        return __leaf.__begin(_Size(std::min(__r * __width, _Wide(__leaf.__count))));
    }
    _Size
    __lo(_Size __pair) const
    {
        return __run(2 * _Wide(__pair));
    }
    _Size
    __nx(_Size __pair) const
    {
        return _Size(__run(2 * _Wide(__pair) + 1) - __lo(__pair));
    }
    _Size
    __ny(_Size __pair) const
    {
        return _Size(__run(2 * _Wide(__pair) + 2) - __run(2 * _Wide(__pair) + 1));
    }
    _Size
    __right_offset(_Size __pair, _Size __diagonal, _Size __left_taken) const
    {
        return _Size(__lo(__pair) + __nx(__pair) + (__diagonal - __left_taken));
    }
    //! The pieces of the merge of the pair's runs, in a std::vector<bool> of whole words of the range.
    __chunks<_Size>
    __output(_Size __pair) const
    {
        return __leaf.__part(__lo(__pair), _Size(__nx(__pair) + __ny(__pair)), __per_pair);
    }
    _Size
    __pieces() const
    {
        return _Size(__pairs * __per_pair);
    }
};

//! The levels of merges of a full sort whose leaves are sorted: pairs of runs merge from the range into __buf and back,
//! each pair in pieces so that every level keeps all threads busy, and the result ends in the range. The buffer holds
//! objects only while it holds the elements. All the splits of a level are found before any piece moves elements out
//! of the runs, which the searches read beyond their own piece, on this thread, as in __parallel_merge.
template <typename _RandomAccessIterator, typename _Tp, typename _Size, typename _Compare>
void
__merge_levels(_RandomAccessIterator __xs, _Tp* __buf, _Size* __splits, const __chunks<_Size>& __leaf,
               _Compare& __comp)
{
    bool __in_buffer = false;
    for (__wide_t<_Size> __width = 1; __width < __leaf.__count; __width *= 2)
    {
        const __merge_level<_Size> __level(__leaf, _Size(__width));
        __omp_backend::__no_throw(
            [&]
            {
                for (_Size __p = 0; __p < __level.__pieces(); ++__p)
                {
                    const _Size __pair = _Size(__p / __level.__per_pair);
                    const _Size __lo = __level.__lo(__pair), __nx = __level.__nx(__pair), __ny = __level.__ny(__pair);
                    const _Size __k = __level.__output(__pair).__begin(_Size(__p % __level.__per_pair));
                    __splits[__p] = __in_buffer ? __omp_backend::__split(__buf + __lo, __nx, __buf + (__lo + __nx),
                                                                         __ny, __k, __comp)
                                                : __omp_backend::__split(__omp_backend::__at(__xs, __lo), __nx,
                                                                         __omp_backend::__at(__xs, __lo + __nx), __ny,
                                                                         __k, __comp);
                }
            });
        __omp_backend::__for_each_piece(
            __level.__pieces(),
            [&__level, __xs, __buf, __splits, __in_buffer, __comp](_Size __p) mutable
            {
                const _Size __pair = _Size(__p / __level.__per_pair), __j = _Size(__p % __level.__per_pair);
                const _Size __lo = __level.__lo(__pair), __nx = __level.__nx(__pair);
                const __chunks<_Size> __out = __level.__output(__pair);
                const _Size __k0 = __out.__begin(__j), __k1 = __out.__end(__j);
                const _Size __i0 = __splits[__p], __i1 = __j + 1 < __level.__per_pair ? __splits[__p + 1] : __nx;
                if (__in_buffer)
                    __omp_backend::__move_merge<__move_assign_destroy_value>(
                        __buf + (__lo + __i0), __buf + (__lo + __i1),
                        __buf + __level.__right_offset(__pair, __k0, __i0),
                        __buf + __level.__right_offset(__pair, __k1, __i1),
                        __omp_backend::__at(__xs, __lo + __k0), __comp);
                else
                    __omp_backend::__move_merge<__move_construct_value>(
                        __omp_backend::__at(__xs, __lo + __i0), __omp_backend::__at(__xs, __lo + __i1),
                        __omp_backend::__at(__xs, __level.__right_offset(__pair, __k0, __i0)),
                        __omp_backend::__at(__xs, __level.__right_offset(__pair, __k1, __i1)),
                        __buf + (__lo + __k0), __comp);
            });
        __in_buffer = !__in_buffer;
    }
    if (__in_buffer)
        __omp_backend::__for_each_piece(__leaf.__count,
                                        [&__leaf, __xs, __buf](_Size __i)
                                        {
                                            for (_Size __k = __leaf.__begin(__i); __k != __leaf.__end(__i); ++__k)
                                                __move_assign_destroy_value()(__buf + __k,
                                                                              __omp_backend::__at(__xs, __k));
                                        });
}

//! The levels of merges of a partial sort whose leaves have sorted their first __nsort elements, their prefixes. Only
//! the prefixes of a pair of runs can hold the first __nsort elements of the two, so only they are merged, into __buf
//! and then back into the places they came from. Those places start with __nsort contiguous ones, as when the first
//! prefix is shorter it is the whole first run, so every run starts with its prefix. In a std::vector<bool>, whose
//! leaves hold whole words, each pair moves back in one piece, as its places need not be whole words.
template <typename _RandomAccessIterator, typename _Tp, typename _Size, typename _Compare>
void
__partial_merge_levels(_RandomAccessIterator __xs, _Tp* __buf, _Size* __splits, const __chunks<_Size>& __leaf,
                       _Size __nsort, _Compare& __comp)
{
    for (__wide_t<_Size> __width = 1; __width < __leaf.__count; __width *= 2)
    {
        const __merge_level<_Size> __level(__leaf, _Size(__width));
        const auto __px = [&__level, __nsort](_Size __pair) { return std::min(__nsort, __level.__nx(__pair)); };
        const auto __py = [&__level, __nsort](_Size __pair) { return std::min(__nsort, __level.__ny(__pair)); };
        __omp_backend::__no_throw(
            [&]
            {
                for (_Size __p = 0; __p < __level.__pieces(); ++__p)
                {
                    const _Size __pair = _Size(__p / __level.__per_pair);
                    const _Size __lo = __level.__lo(__pair), __nx = __level.__nx(__pair);
                    const __chunks<_Size> __merged{_Size(__px(__pair) + __py(__pair)), __level.__per_pair};
                    __splits[__p] = __omp_backend::__split(
                        __omp_backend::__at(__xs, __lo), __px(__pair), __omp_backend::__at(__xs, __lo + __nx),
                        __py(__pair), __merged.__begin(_Size(__p % __level.__per_pair)), __comp);
                }
            });
        __omp_backend::__for_each_piece(
            __level.__pieces(),
            [&__level, __px, __py, __xs, __buf, __splits, __comp](_Size __p) mutable
            {
                const _Size __pair = _Size(__p / __level.__per_pair), __j = _Size(__p % __level.__per_pair);
                const _Size __lo = __level.__lo(__pair);
                const __chunks<_Size> __merged{_Size(__px(__pair) + __py(__pair)), __level.__per_pair};
                const _Size __k0 = __merged.__begin(__j), __k1 = __merged.__end(__j);
                const _Size __i0 = __splits[__p];
                const _Size __i1 = __j + 1 < __level.__per_pair ? __splits[__p + 1] : __px(__pair);
                __omp_backend::__move_merge<__move_construct_value>(
                    __omp_backend::__at(__xs, __lo + __i0), __omp_backend::__at(__xs, __lo + __i1),
                    __omp_backend::__at(__xs, __level.__right_offset(__pair, __k0, __i0)),
                    __omp_backend::__at(__xs, __level.__right_offset(__pair, __k1, __i1)),
                    __buf + (__lo + __k0), __comp);
            });
        const _Size __back = __word_layout<_RandomAccessIterator>::__known ? _Size(1) : __level.__per_pair;
        // By reference, as __back is a constant for a std::vector<bool>, which Clang would warn about capturing.
        __omp_backend::__for_each_piece(
            _Size(__level.__pairs * __back),
            [&](_Size __p)
            {
                const _Size __pair = _Size(__p / __back);
                const _Size __lo = __level.__lo(__pair), __nx = __level.__nx(__pair), __nprefix = __px(__pair);
                const __chunks<_Size> __moved{_Size(__nprefix + __py(__pair)), __back};
                for (_Size __k = __moved.__begin(_Size(__p % __back)); __k != __moved.__end(_Size(__p % __back)); ++__k)
                    __move_assign_destroy_value()(
                        __buf + (__lo + __k),
                        __omp_backend::__at(__xs, __k < __nprefix ? __lo + __k : __lo + __nx + (__k - __nprefix)));
            });
    }
}

// The longest prefix that a partial sort merges all at once, on the calling thread, which for short prefixes costs less
// than the two regions a level of merging pairs of prefixes in parallel takes (README.md, Appendix E).
inline constexpr std::size_t __select_cut_off = 8 * __merge_cut_off;

//! A partial sort whose leaves each hold at least __nsort elements and have sorted their first __nsort, their prefixes:
//! the first __nsort elements of the whole are the smallest __nsort of the prefixes. Merging all the leaves at once, on
//! this thread, moves those into __buf, in order, __taken[__i] of them from leaf __i, with a heap of the leaves in
//! __heap; then the elements of leaf 0's prefix that it did not take move into the places that those taken from the
//! other leaves left, in order of leaf, and the merge moves into the first __nsort places. All of it runs in a
//! noexcept function, so that exceptions terminate as in pieces.
template <typename _RandomAccessIterator, typename _Tp, typename _Size, typename _Compare>
void
__select_prefixes(_RandomAccessIterator __xs, _Tp* __buf, _Size* __splits, const __chunks<_Size>& __leaf,
                  _Size __nsort, _Compare& __comp)
{
    const _Size __leaves = __leaf.__count;
    _Size* const __taken = __splits;
    _Size* const __heap = __splits + __leaves;
    const auto __next = [__xs, &__leaf, __taken](_Size __i)
    { return __omp_backend::__at(__xs, __leaf.__begin(__i) + __taken[__i]); };
    __omp_backend::__no_throw(
        [&]
        {
            // A max-heap by "goes later", so that its top is the leaf whose next element goes first, ties by leaf.
            const auto __later = [&](_Size __a, _Size __b)
            {
                if (__comp(*__next(__b), *__next(__a)))
                    return true;
                return !__comp(*__next(__a), *__next(__b)) && __b < __a;
            };
            for (_Size __i = 0; __i < __leaves; ++__i)
            {
                __taken[__i] = 0;
                __heap[__i] = __i;
            }
            std::make_heap(__heap, __heap + __leaves, __later);
            _Size __live = __leaves;
            for (_Size __k = 0; __k < __nsort; ++__k)
            {
                std::pop_heap(__heap, __heap + __live, __later);
                const _Size __i = __heap[__live - 1];
                __move_construct_value()(__next(__i), __buf + __k);
                if (++__taken[__i] < __nsort)
                    std::push_heap(__heap, __heap + __live, __later);
                else
                    --__live;
            }
        });
    // __heap becomes the number of places that the leaves after leaf 0 left, up to and including each.
    for (_Size __i = 1, __sum = 0; __i < __leaves; ++__i)
        __heap[__i] = __sum = _Size(__sum + __taken[__i]);
    // Where the element at position __p of leaf 0's prefix goes, for __p from __taken[0] on.
    const auto __place = [__xs, &__leaf, __taken, __heap, __leaves](_Size __p)
    {
        const _Size __v = _Size(__p - __taken[0]);
        const _Size __i = _Size(std::upper_bound(__heap + 1, __heap + __leaves, __v) - __heap);
        return __omp_backend::__at(__xs, __leaf.__begin(__i) + (__v - (__i > 1 ? __heap[__i - 1] : _Size(0))));
    };
    __omp_backend::__no_throw(
        [&]
        {
            for (_Size __p = 0; __p < __nsort; ++__p)
            {
                if (__p >= __taken[0])
                    *__place(__p) = std::move(*__omp_backend::__at(__xs, __p));
                __move_assign_destroy_value()(__buf + __p, __omp_backend::__at(__xs, __p));
            }
        });
}

//! Everything but the allocation of the buffers runs in __no_throw, the iterators' distance and copies too, as in
//! __parallel_merge.
template <class _ExecutionPolicy, typename _RandomAccessIterator, typename _Compare, typename _LeafSort>
void
__parallel_stable_sort(__pstl::__internal::__openmp_backend_tag, _ExecutionPolicy&&, _RandomAccessIterator __xs,
                       _RandomAccessIterator __xe, _Compare __comp, _LeafSort __leaf_sort, std::size_t __nsort = 0)
{
    using _ValueType = typename std::iterator_traits<_RandomAccessIterator>::value_type;
    using _Size = typename std::iterator_traits<_RandomAccessIterator>::difference_type;
    const _Size __n = __omp_backend::__no_throw([&] { return _Size(__xe - __xs); });
    const int __nthreads = __omp_backend::__num_threads();
    // A partial sort of the whole range is a full sort.
    const _Size __nmerge = __nsort < std::size_t(__n) ? _Size(__nsort) : _Size(0);
    _Size __grain = __omp_backend::__grain_size(__n, __nthreads, __sort_cut_off);
    // The leaves of a partial sort do work the serial algorithm skips, on all but their first __nmerge elements, so
    // use only one leaf per thread.
    if (__nmerge > 0)
        __grain = std::max(__grain, _Size((__n - 1) / __nthreads + 1));
    if (__nthreads < 2 || __n <= __grain)
    {
        __omp_backend::__no_throw([&] { __leaf_sort(__xs, __xe, __comp); });
        return;
    }
    // In a std::vector<bool>, leaves of whole words.
    const __chunks<_Size> __leaf = __omp_backend::__pieces_from(__xs, __n, _Size((__n - 1) / __grain + 1));
    if (__leaf.__count < 2)
    {
        __omp_backend::__no_throw([&] { __leaf_sort(__xs, __xe, __comp); });
        return;
    }
    __buffer<_ValueType> __buf(static_cast<std::size_t>(__n));
    // A level of merges has no more pieces than the sort has leaves; __select_prefixes needs twice as many.
    __buffer<_Size> __splits(2 * static_cast<std::size_t>(__leaf.__count));
    __omp_backend::__no_throw(
        [&]
        {
            // Nothing touches an element before __leaf_sort has, as partial_sort_copy relies on __leaf_sort to fill
            // the range.
            __omp_backend::__for_each_piece(
                __leaf.__count, [__xs, &__leaf, __comp, __leaf_sort](_Size __i) mutable
                { __leaf_sort(__xs + __leaf.__begin(__i), __xs + __leaf.__end(__i), __comp); });
            if (__nmerge > 0)
            {
                bool __at_once = std::size_t(__nmerge) <= __select_cut_off;
                for (_Size __i = 0; __i < __leaf.__count; ++__i)
                    __at_once = __at_once && __leaf.__end(__i) - __leaf.__begin(__i) >= __nmerge;
                if (__at_once)
                    __omp_backend::__select_prefixes(__xs, __buf.get(), __splits.get(), __leaf, __nmerge, __comp);
                else
                    __omp_backend::__partial_merge_levels(__xs, __buf.get(), __splits.get(), __leaf, __nmerge,
                                                          __comp);
            }
            else
                __omp_backend::__merge_levels(__xs, __buf.get(), __splits.get(), __leaf, __comp);
        });
}

//------------------------------------------------------------------------
// parallel_invoke
//------------------------------------------------------------------------

//! libstdc++'s set operations pass __parallel_invoke functions that make parallel calls of their own. The two run one
//! after the other on the calling thread, and their parallel calls spread the work: outside an active parallel region
//! each opens a region of its own, as in the region of a piece those calls would create tasks, and inside one they run
//! their pieces as tasks of the team. Running the functions themselves as tasks would terminate the program where
//! std::bad_alloc must reach the caller: set_union's and set_symmetric_difference's second function allocates the
//! buffer of __parallel_set_op.
template <class _ExecutionPolicy, typename _F1, typename _F2>
void
__parallel_invoke(__pstl::__internal::__openmp_backend_tag, _ExecutionPolicy&&, _F1&& __f1, _F2&& __f2)
{
    std::forward<_F1>(__f1)();
    std::forward<_F2>(__f2)();
}

} // namespace __omp_backend
} // namespace __pstl

#endif /* _PSTL_PARALLEL_BACKEND_OMP_H */
