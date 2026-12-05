// bdlc_sortedvectorset.h                                             -*-C++-*-
#ifndef INCLUDED_BDLC_SORTEDVECTORSET
#define INCLUDED_BDLC_SORTEDVECTORSET

#include <bsls_ident.h>
BSLS_IDENT("$Id: $")

//@PURPOSE: Provide an ordered set container stored in a sorted vector.
//
//@CLASSES:
//   bdlc::SortedVectorSet: ordered set held in a contiguous sorted vector
//
//@SEE_ALSO: bdlc_sortedvectormap, bdlc_sortedvectorimp, bslstl_set
//
//@DESCRIPTION: This component defines a single class template,
// `bdlc::SortedVectorSet`, that implements an ordered set of unique keys
// stored in a single contiguous, sorted `bsl::vector` (the "flat set" idea of
// the C++23 `std::flat_set`).  Lookup is performed by binary search in
// `O[log(n)]` time, and iteration is fast and cache-friendly; inserting or
// erasing a single element, however, takes `O[n]` time, because the elements
// that follow the insertion or erasure point must be shifted.  A
// `bdlc::SortedVectorSet` is therefore best suited to sets that are built
// once (or in bulk) and then mostly read.
//
// An instantiation of `bdlc::SortedVectorSet` is an allocator-aware,
// value-semantic type whose salient attribute is the ordered sequence of keys
// it contains.  The comparator and the capacity are not salient attributes.
// In particular, when comparing keys for equality between two different
// `bdlc::SortedVectorSet` objects, the keys are compared using `operator==`.
//
// `bdlc::SortedVectorSet` follows the "bsl" allocator-aware model (see
// `bslma_aamodel`): its `allocator_type` is `bsl::allocator<>`, and its
// allocator is supplied at construction and never changes.
//
///Interface Differences with `bsl::set`
///-------------------------------------
// `bdlc::SortedVectorSet` provides most of the interface of `bsl::set`, with
// these differences:
//
// * Iterators are random-access iterators, and are invalidated by every
//   insertion and erasure (see {Iterator, Pointer, and Reference
//   Invalidation}).
// * `reserve`, `capacity`, and `shrink_to_fit` are provided to manage the
//   capacity of the underlying vector.
// * Overloads of the constructors and `insert` taking a
//   `bdlc::SortedUniqueTag` argument accept input that the caller guarantees
//   is already sorted and unique, so that no sorting or duplicate removal is
//   performed.  In particular, the constructor taking a `SortedUniqueTag` and
//   a `bslmf::MovableRef<container_type>` adopts an existing vector in
//   constant time (when the allocators match).
// * `extract` and `replace` move the whole underlying vector out of, or into,
//   the set.
// * Node handles, `merge`, the relational operators (`<`, etc.), and
//   allocator propagation traits are not provided.
//
///Requirements on `KEY` and `COMPARATOR`
///--------------------------------------
// The template parameter type `KEY` must be copy or move constructible, and
// copy or move assignable (elements are shifted by assignment).  The template
// parameter type `COMPARATOR` must be copy constructible, and must provide a
// `const` function-call operator defining a strict weak ordering on `KEY`
// values:
// ```
// const COMPARATOR comparator;
// bool             result = comparator(key1, key2);
// ```
//
///Iterator, Pointer, and Reference Invalidation
///---------------------------------------------
// Any insertion or erasure of an element invalidates all iterators, pointers,
// and references to elements at or after the insertion or erasure point; an
// insertion that changes the capacity invalidates all iterators, pointers,
// and references.  Bulk insertion (`insert(first, last)`), `replace`,
// `extract`, `reserve`, and `shrink_to_fit` invalidate all iterators,
// pointers, and references.
//
///Exception Safety
///----------------
// A `bdlc::SortedVectorSet` is exception neutral.  Inserting or erasing a
// single element provides the strong exception guarantee if `KEY` has a
// non-throwing move constructor and move-assignment operator (or is bitwise
// movable).  Otherwise, if an exception is thrown while elements are being
// shifted, the set is cleared (to preserve its invariant) before the
// exception propagates: the basic guarantee.  Exceptions thrown while
// allocating, or while creating the element to be inserted, always leave the
// set unchanged.  Bulk insertion provides the strong guarantee unless `KEY`
// is move-only with a throwing move constructor, or the comparator throws, in
// which case the set may be cleared.  See `bdlc_sortedvectorimp` for details.
//
///C++03 Restrictions
///------------------
// On platforms that do not support variadic templates, `emplace` and
// `emplace_hint` are simulated (by the generated `bdlc_sortedvectorset_cpp03`
// component) and accept at most 10 arguments.  On platforms that do not
// support rvalue references (i.e., where
// `BSLMF_MOVABLEREF_USES_RVALUE_REFERENCES` is not defined), a move-only
// `KEY` type can be inserted (by `bslmf::MovableRef`) and emplaced, but
// `extract`, which returns a `container_type` by value, requires `KEY` to be
// copy constructible.
//
///Performance
///-----------
// Test case -1 of the test driver compares `bdlc::SortedVectorSet` with
// `bsl::set` for `n` random `int` keys and `n` random 26-character
// `bsl::string` keys (too long for the short-string buffer, so every key
// comparison reads memory outside the container).  The following times were
// measured with `-O2` on an ARM64 (Qualcomm, `aarch64`) machine running Linux
// under WSL2.  Times are in nanoseconds per element (building, iterating,
// and inserting) or per lookup; memory is the number of bytes allocated per
// element, including the memory of the keys:
// ```
//  Operation        Key      n = 100        n = 10,000      n = 1,000,000
//                           svset    set    svset    set    svset     set
//  --------------   ------  -----  -----  -------  -----  -------  ------
//  build unsorted   int        16    165       57    242       95     684
//  build sorted     int         1    215     0.1     231        1     255
//  lookup (hit)     int         6      7       14     71       43     488
//  lookup (miss)    int         8      6       13     79       44     595
//  iterate          int       0.4     26      0.4     35      0.6     150
//  single inserts   int        61    175      361    226        -       -
//  bytes/element    int         4     32        4     32        4      32
//  build unsorted   string     97    241      218    391      964    2239
//  build sorted     string     37    259       37    303      238     411
//  lookup (hit)     string     27     32      150    152      856    1253
//  lookup (miss)    string     25     20      147    178      973    1547
//  iterate          string    0.5     27      0.4     38      1.0     169
//  single inserts   string    123    252     2434    429        -       -
//  bytes/element    string     75     99       75     99       75      99
// ```
// ("build sorted" uses the `SortedUniqueTag` constructor for the sorted
// vector set and the range constructor for `bsl::set`; "single inserts"
// builds the container by inserting the keys one at a time, in random order,
// and was measured only up to 100,000 elements.)
//
// Lookup uses a branch-free binary search for trivially copyable keys (such
// as `int`), which is 5 to 11 times faster than `bsl::set` from 10,000 keys
// up, and a conventional binary search for other keys, which is about as fast
// as `bsl::set` up to 10,000 keys and about 1.5 times faster at 1,000,000
// keys.  Iteration is 50 to 250 times faster, building from sorted input is a
// copy, and the memory overhead per element is zero (`bsl::set` uses 28 more
// bytes per `int` key).
//
// Prefer `bdlc::SortedVectorSet` to `bsl::set` for sets that are built once
// (or in bulk) and then mostly read.  Prefer `bsl::set` when a large set is
// modified often by single insertions or erasures (each of which is `O[n]`
// here: building a 10,000-element string set by single insertions is almost
// 6 times slower than with `bsl::set`), or when iterators and references
// must remain valid across insertions and erasures.
//
///Usage
///-----
// In this section we show intended use of this component.
//
///Example 1: Building a Read-Mostly Set of Identifiers
/// - - - - - - - - - - - - - - - - - - - - - - - - - -
// Suppose we receive a batch of (possibly repeated) security identifiers and
// want a compact, sorted set of the distinct identifiers against which we
// will perform many membership tests.
//
// First, we define the input data:
// ```
// const int         IDS[]   = { 1042, 17, 386, 17, 99,
//                               1042, 5, 386, 250 };
// const bsl::size_t NUM_IDS = sizeof IDS / sizeof *IDS;
// ```
// Then, we create the set from the unsorted batch in a single (bulk)
// operation, which sorts the input and removes duplicates:
// ```
// bslma::TestAllocator oa("object", veryVeryVeryVerbose);
//
// typedef bdlc::SortedVectorSet<int> IdSet;
//
// IdSet ids(IDS, IDS + NUM_IDS, &oa);
//
// assert(6 == ids.size());
// ```
// Next, we perform membership tests and range queries:
// ```
// assert( ids.contains(386));
// assert(!ids.contains(387));
//
// IdSet::const_iterator it = ids.lower_bound(100);
// assert(250 == *it);
// assert(3   == ids.end() - it);   // random-access iterators
// ```
// Finally, we observe that the identifiers are stored contiguously in
// increasing order:
// ```
// const int EXPECTED[] = { 5, 17, 99, 250, 386, 1042 };
// assert(bsl::equal(ids.begin(), ids.end(), EXPECTED));
// ```

#include <bdlscm_version.h>

#include <bdlc_sortedvectorimp.h>

#include <bslalg_hasstliterators.h>

#include <bslim_printer.h>

#include <bslma_bslallocator.h>
#include <bslma_usesbslmaallocator.h>

#include <bslmf_enableif.h>
#include <bslmf_istransparentpredicate.h>
#include <bslmf_movableref.h>
#include <bslmf_nestedtraitdeclaration.h>
#include <bslmf_util.h>    // 'forward(V)'

#include <bsls_assert.h>
#include <bsls_compilerfeatures.h>
#include <bsls_keyword.h>
#include <bsls_util.h>     // 'forward<T>(V)'

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
#include <bsl_initializer_list.h>
#endif
#include <bsl_cstddef.h>
#include <bsl_functional.h>
#include <bsl_iterator.h>
#include <bsl_ostream.h>
#include <bsl_utility.h>
#include <bsl_vector.h>

#if BSLS_COMPILERFEATURES_SIMULATE_CPP11_FEATURES
// clang-format off
// Include version that can be compiled with C++03
// Generated on Fri Dec 04 11:15:04 2026
// Command line: sim_cpp11_features bdlc_sortedvectorset.h

# define COMPILING_BDLC_SORTEDVECTORSET_H
# include <bdlc_sortedvectorset_cpp03.h>
# undef COMPILING_BDLC_SORTEDVECTORSET_H

// clang-format on
#else

namespace BloombergLP {
namespace bdlc {

// FORWARD DECLARATIONS
template <class KEY, class COMPARATOR = bsl::less<KEY> >
class SortedVectorSet;

template <class KEY, class COMPARATOR>
bool operator==(const SortedVectorSet<KEY, COMPARATOR>& lhs,
                const SortedVectorSet<KEY, COMPARATOR>& rhs);

template <class KEY, class COMPARATOR>
bool operator!=(const SortedVectorSet<KEY, COMPARATOR>& lhs,
                const SortedVectorSet<KEY, COMPARATOR>& rhs);

template <class KEY, class COMPARATOR>
void swap(SortedVectorSet<KEY, COMPARATOR>& a,
          SortedVectorSet<KEY, COMPARATOR>& b);

                       // ================================
                       // struct SortedVectorSet_EntryUtil
                       // ================================

/// This component-private utility provides a method to extract the key from
/// an entry of a `SortedVectorSet`, which is, identically, the entry.
template <class KEY>
struct SortedVectorSet_EntryUtil {

    // CLASS METHODS

    /// Return the specified `entry`.
    static const KEY& key(const KEY& entry);
};

                           // =====================
                           // class SortedVectorSet
                           // =====================

/// This class template implements a value-semantic container type holding
/// an ordered set of unique values of (template parameter) type `KEY`,
/// stored in a contiguous sorted vector, and ordered by the (template
/// parameter) type `COMPARATOR`.  See {Requirements on `KEY` and
/// `COMPARATOR`}.
template <class KEY, class COMPARATOR>
class SortedVectorSet {

    // PRIVATE TYPES
    typedef SortedVectorImp<KEY,
                            KEY,
                            SortedVectorSet_EntryUtil<KEY>,
                            COMPARATOR>     ImpType;

    typedef bslmf::MovableRefUtil           MoveUtil;

    // DATA
    ImpType d_impl;  // underlying sorted-vector implementation

    // FRIENDS
    friend bool operator==<>(const SortedVectorSet&, const SortedVectorSet&);
    friend bool operator!=<>(const SortedVectorSet&, const SortedVectorSet&);

    template <class KEY2, class COMPARATOR2>
    friend void swap(SortedVectorSet<KEY2, COMPARATOR2>&,
                     SortedVectorSet<KEY2, COMPARATOR2>&);

  public:
    // PUBLIC TYPES
    typedef KEY                                     key_type;
    typedef KEY                                     value_type;
    typedef COMPARATOR                              key_compare;
    typedef COMPARATOR                              value_compare;
    typedef bsl::allocator<>                        allocator_type;
    typedef bsl::vector<KEY>                        container_type;
    typedef bsl::size_t                             size_type;
    typedef bsl::ptrdiff_t                          difference_type;
    typedef value_type&                             reference;
    typedef const value_type&                       const_reference;
    typedef value_type                             *pointer;
    typedef const value_type                       *const_pointer;
    typedef typename ImpType::const_iterator        iterator;
    typedef typename ImpType::const_iterator        const_iterator;
    typedef bsl::reverse_iterator<const_iterator>   reverse_iterator;
    typedef bsl::reverse_iterator<const_iterator>   const_reverse_iterator;

    // TRAITS
    BSLMF_NESTED_TRAIT_DECLARATION(SortedVectorSet,
                                   bslma::UsesBslmaAllocator);
    BSLMF_NESTED_TRAIT_DECLARATION(SortedVectorSet,
                                   bslalg::HasStlIterators);

    // CREATORS

    /// Create an empty set.  Optionally specify a `comparator` used to
    /// order keys; if `comparator` is not supplied, a default-constructed
    /// object of the (template parameter) type `COMPARATOR` is used.
    /// Optionally specify an `allocator` (e.g., the address of a
    /// `bslma::Allocator` object) used to supply memory; if `allocator` is
    /// not supplied, the currently installed default allocator is used.
    /// No memory is allocated.
    SortedVectorSet();
    explicit SortedVectorSet(const allocator_type& allocator);
    explicit SortedVectorSet(
                      const COMPARATOR&     comparator,
                      const allocator_type& allocator = allocator_type());

    /// Create a set initialized by inserting the values in the range
    /// specified by `first` and `last`, ignoring each value equivalent to
    /// an earlier value in the range.  Optionally specify a `comparator`
    /// used to order keys; if `comparator` is not supplied, a
    /// default-constructed object of the (template parameter) type
    /// `COMPARATOR` is used.  Optionally specify an `allocator` (e.g., the
    /// address of a `bslma::Allocator` object) used to supply memory; if
    /// `allocator` is not supplied, the currently installed default
    /// allocator is used.  The behavior is undefined unless
    /// `[first .. last)` is a valid range.  Note that this operation takes
    /// `O[N * log(N)]` time, where `N` is `distance(first, last)`.
    template <class INPUT_ITERATOR>
    SortedVectorSet(INPUT_ITERATOR        first,
                    INPUT_ITERATOR        last,
                    const allocator_type& allocator);
    template <class INPUT_ITERATOR>
    SortedVectorSet(INPUT_ITERATOR        first,
                    INPUT_ITERATOR        last,
                    const COMPARATOR&     comparator = COMPARATOR(),
                    const allocator_type& allocator  = allocator_type());

    /// Create a set holding the values in the range specified by `first`
    /// and `last`.  Optionally specify a `comparator` used to order keys;
    /// if `comparator` is not supplied, a default-constructed object of the
    /// (template parameter) type `COMPARATOR` is used.  Optionally specify
    /// an `allocator` (e.g., the address of a `bslma::Allocator` object)
    /// used to supply memory; if `allocator` is not supplied, the currently
    /// installed default allocator is used.  The behavior is undefined
    /// unless `[first .. last)` is a valid range whose values are strictly
    /// increasing according to the comparator.  Note that this operation
    /// takes `O[distance(first, last)]` time.
    template <class INPUT_ITERATOR>
    SortedVectorSet(SortedUniqueTag,
                    INPUT_ITERATOR        first,
                    INPUT_ITERATOR        last,
                    const allocator_type& allocator);
    template <class INPUT_ITERATOR>
    SortedVectorSet(SortedUniqueTag,
                    INPUT_ITERATOR        first,
                    INPUT_ITERATOR        last,
                    const COMPARATOR&     comparator = COMPARATOR(),
                    const allocator_type& allocator  = allocator_type());

    /// Create a set holding the values of the specified `container`.
    /// Optionally specify a `comparator` used to order keys; if
    /// `comparator` is not supplied, a default-constructed object of the
    /// (template parameter) type `COMPARATOR` is used.  Optionally specify
    /// an `allocator` (e.g., the address of a `bslma::Allocator` object)
    /// used to supply memory; if `allocator` is not supplied, the currently
    /// installed default allocator is used.  The contents of `container`
    /// are moved (in constant time) to the new set if
    /// `container.get_allocator() == allocator`, and are copied otherwise;
    /// `container` is left in a valid but unspecified state.  The behavior
    /// is undefined unless the values of `container` are strictly
    /// increasing according to the comparator.
    SortedVectorSet(SortedUniqueTag,
                    bslmf::MovableRef<container_type> container,
                    const allocator_type&             allocator =
                                                             allocator_type());
    SortedVectorSet(SortedUniqueTag,
                    bslmf::MovableRef<container_type> container,
                    const COMPARATOR&                 comparator,
                    const allocator_type&             allocator  =
                                                             allocator_type());

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
    /// Create a set initialized by inserting the specified `values`,
    /// ignoring each value equivalent to an earlier value in the list.
    /// Optionally specify a `comparator` used to order keys; if
    /// `comparator` is not supplied, a default-constructed object of the
    /// (template parameter) type `COMPARATOR` is used.  Optionally specify
    /// an `allocator` (e.g., the address of a `bslma::Allocator` object)
    /// used to supply memory; if `allocator` is not supplied, the currently
    /// installed default allocator is used.
    SortedVectorSet(bsl::initializer_list<KEY> values,
                    const allocator_type&      allocator);
    SortedVectorSet(bsl::initializer_list<KEY> values,
                    const COMPARATOR&          comparator = COMPARATOR(),
                    const allocator_type&      allocator  = allocator_type());
#endif

    /// Create a set having the same value and comparator as the specified
    /// `original` object.  Optionally specify an `allocator` (e.g., the
    /// address of a `bslma::Allocator` object) used to supply memory; if
    /// `allocator` is not supplied, the currently installed default
    /// allocator is used.
    SortedVectorSet(const SortedVectorSet& original,
                    const allocator_type&  allocator = allocator_type());

    /// Create a set having the same value, comparator, and allocator as the
    /// specified `original` object.  The contents of `original` are moved
    /// (in constant time) to the new set, `original` is left in a valid but
    /// unspecified state, and no exceptions are thrown.
    SortedVectorSet(bslmf::MovableRef<SortedVectorSet> original)
                                                         BSLS_KEYWORD_NOEXCEPT;

    /// Create a set having the same value and comparator as the specified
    /// `original` object, using the specified `allocator` (e.g., the
    /// address of a `bslma::Allocator` object) to supply memory.  If
    /// `allocator == original.get_allocator()`, the contents of `original`
    /// are moved (in constant time) to the new set and no exceptions are
    /// thrown; otherwise, the values of `original` are move-inserted (in
    /// linear time).  `original` is left in a valid but unspecified state.
    SortedVectorSet(bslmf::MovableRef<SortedVectorSet> original,
                    const allocator_type&              allocator);

    /// Destroy this object and each of its elements.
    ~SortedVectorSet();

    // MANIPULATORS

    /// Assign to this object the value and comparator of the specified
    /// `rhs` object, and return a reference providing modifiable access to
    /// this object.  If an exception is thrown, this object is unchanged.
    SortedVectorSet& operator=(const SortedVectorSet& rhs);

    /// Assign to this object the value and comparator of the specified
    /// `rhs` object, and return a reference providing modifiable access to
    /// this object.  If `get_allocator() == rhs.get_allocator()`, the
    /// contents of `rhs` are moved (in constant time) to this object;
    /// otherwise, they are move-inserted (in linear time).  `rhs` is left
    /// in a valid but unspecified state.  If an exception is thrown, this
    /// object is unchanged.
    SortedVectorSet& operator=(bslmf::MovableRef<SortedVectorSet> rhs);

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
    /// Assign to this object the value resulting from clearing this set and
    /// inserting each of the specified `values`, ignoring each value
    /// equivalent to an earlier value in the list, and return a reference
    /// providing modifiable access to this object.
    SortedVectorSet& operator=(bsl::initializer_list<KEY> values);
#endif

    /// Remove all elements from this set.  Note that the capacity is not
    /// changed.
    void clear() BSLS_KEYWORD_NOEXCEPT;

#if !BSLS_COMPILERFEATURES_SIMULATE_CPP11_FEATURES
    /// Create a `value_type` object from the specified `args` (and this
    /// set's allocator, if `KEY` is allocator-aware), and insert it into
    /// this set if an equivalent value is not already present.  Return a
    /// pair whose `first` member is an iterator referring to the (possibly
    /// newly inserted) element equivalent to the created value, and whose
    /// `second` member is `true` if a new element was inserted, and `false`
    /// otherwise.
    template <class... ARGS>
    bsl::pair<iterator, bool> emplace(ARGS&&... args);

    /// Create a `value_type` object from the specified `args` (and this
    /// set's allocator, if `KEY` is allocator-aware), and insert it into
    /// this set if an equivalent value is not already present, using the
    /// specified `hint` as a suggestion of the insertion position.  Return
    /// an iterator referring to the (possibly newly inserted) element
    /// equivalent to the created value.  The behavior is undefined unless
    /// `hint` is a valid iterator into this set.
    template <class... ARGS>
    iterator emplace_hint(const_iterator hint, ARGS&&... args);
#endif

    /// Remove from this set the element at the specified `position`, and
    /// return an iterator referring to the element immediately following
    /// the removed element, or `end()` if the removed element was the last.
    /// The behavior is undefined unless `position` is a valid
    /// dereferenceable iterator into this set.
    iterator erase(const_iterator position);

    /// Remove from this set the element equivalent to the specified `key`,
    /// if one exists, and return the number of elements removed (0 or 1).
    size_type erase(const key_type& key);

    /// Remove from this set the elements in the range specified by `first`
    /// and `last`, and return an iterator referring to the element that
    /// followed the last removed element.  The behavior is undefined unless
    /// `[first .. last)` is a valid range of iterators into this set.
    iterator erase(const_iterator first, const_iterator last);

    /// Return the underlying sorted vector of values, leaving this set
    /// empty.  The returned vector uses the allocator of this set.
    container_type extract();

    /// Insert the specified `value` into this set if an equivalent value is
    /// not already present.  Return a pair whose `first` member is an
    /// iterator referring to the (possibly newly inserted) element
    /// equivalent to `value`, and whose `second` member is `true` if a new
    /// element was inserted, and `false` otherwise.  In the second
    /// overload, `value` is left in a valid but unspecified state if it is
    /// inserted.
    bsl::pair<iterator, bool> insert(const value_type& value);
    bsl::pair<iterator, bool> insert(bslmf::MovableRef<value_type> value);

    /// Insert the specified `value` into this set if an equivalent value is
    /// not already present, using the specified `hint` as a suggestion of
    /// the insertion position: if `value` belongs immediately before
    /// `hint`, no search is performed.  Return an iterator referring to the
    /// (possibly newly inserted) element equivalent to `value`.  In the
    /// second overload, `value` is left in a valid but unspecified state if
    /// it is inserted.  The behavior is undefined unless `hint` is a valid
    /// iterator into this set.
    iterator insert(const_iterator hint, const value_type& value);
    iterator insert(const_iterator                hint,
                    bslmf::MovableRef<value_type> value);

    /// Insert into this set the values in the range specified by `first`
    /// and `last`, ignoring each value equivalent to a value already in
    /// this set or to an earlier value in the range.  The behavior is
    /// undefined unless `[first .. last)` is a valid range that does not
    /// refer to elements of this set.  Note that this operation takes
    /// `O[size() + N * log(N)]` time, where `N` is `distance(first, last)`.
    template <class INPUT_ITERATOR>
    void insert(INPUT_ITERATOR first, INPUT_ITERATOR last);

    /// Insert into this set the values in the range specified by `first`
    /// and `last`, ignoring each value equivalent to a value already in
    /// this set.  The behavior is undefined unless `[first .. last)` is a
    /// valid range that does not refer to elements of this set, and whose
    /// values are strictly increasing according to the comparator.
    template <class INPUT_ITERATOR>
    void insert(SortedUniqueTag, INPUT_ITERATOR first, INPUT_ITERATOR last);

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
    /// Insert into this set the specified `values`, ignoring each value
    /// equivalent to a value already in this set or to an earlier value in
    /// the list.
    void insert(bsl::initializer_list<KEY> values);
#endif

    /// Replace the contents of this set with the values of the specified
    /// `container`.  The contents of `container` are moved (in constant
    /// time) to this set if `container.get_allocator() == get_allocator()`,
    /// and copied otherwise; `container` is left in a valid but unspecified
    /// state.  The behavior is undefined unless the values of `container`
    /// are strictly increasing according to the comparator of this set.
    void replace(bslmf::MovableRef<container_type> container);

    /// Change the capacity of this set to at least the specified
    /// `numElements`.  If an exception is thrown, this set is unchanged.
    void reserve(size_type numElements);

    /// Reduce the capacity of this set to its size.  If an exception is
    /// thrown, this set is unchanged.
    void shrink_to_fit();

    /// Exchange the value and comparator of this object with those of the
    /// specified `other` object.  This method provides the no-throw
    /// exception-safety guarantee (if the comparator's swap does not
    /// throw).  The behavior is undefined unless
    /// `get_allocator() == other.get_allocator()`.
    void swap(SortedVectorSet& other);

    // ACCESSORS

    /// Return an iterator providing non-modifiable access to the first
    /// element of this set, or `end()` if this set is empty.
    const_iterator begin() const BSLS_KEYWORD_NOEXCEPT;

    /// Return the number of elements this set can hold without
    /// reallocating its underlying vector.
    size_type capacity() const BSLS_KEYWORD_NOEXCEPT;

    /// Return an iterator providing non-modifiable access to the first
    /// element of this set, or `end()` if this set is empty.
    const_iterator cbegin() const BSLS_KEYWORD_NOEXCEPT;

    /// Return the past-the-end iterator of this set.
    const_iterator cend() const BSLS_KEYWORD_NOEXCEPT;

    /// Return `true` if this set contains an element equivalent to the
    /// specified `key`, and `false` otherwise.
    bool contains(const key_type& key) const;

    /// Return `true` if this set contains an element equivalent to the
    /// specified `key`, and `false` otherwise.  This overload participates
    /// in overload resolution only if `COMPARATOR` is transparent.
    ///
    /// Note: implemented inline due to Sun CC compilation error.
    template <class LOOKUP_KEY>
    typename bsl::enable_if<
        bslmf::IsTransparentPredicate<COMPARATOR, LOOKUP_KEY>::value,
        bool>::type
    contains(const LOOKUP_KEY& key) const
    {
        return d_impl.contains(key);
    }

    /// Return the number of elements (0 or 1) equivalent to the specified
    /// `key`.
    size_type count(const key_type& key) const;

    /// Return the number of elements (0 or 1) equivalent to the specified
    /// `key`.  This overload participates in overload resolution only if
    /// `COMPARATOR` is transparent.
    ///
    /// Note: implemented inline due to Sun CC compilation error.
    template <class LOOKUP_KEY>
    typename bsl::enable_if<
        bslmf::IsTransparentPredicate<COMPARATOR, LOOKUP_KEY>::value,
        size_type>::type
    count(const LOOKUP_KEY& key) const
    {
        return d_impl.count(key);
    }

    /// Return a reverse iterator providing non-modifiable access to the
    /// last element of this set, or `rend()` if this set is empty.
    const_reverse_iterator crbegin() const BSLS_KEYWORD_NOEXCEPT;

    /// Return the past-the-end reverse iterator of this set.
    const_reverse_iterator crend() const BSLS_KEYWORD_NOEXCEPT;

    /// Return `true` if this set contains no elements, and `false`
    /// otherwise.
    bool empty() const BSLS_KEYWORD_NOEXCEPT;

    /// Return the past-the-end iterator of this set.
    const_iterator end() const BSLS_KEYWORD_NOEXCEPT;

    /// Return a pair of iterators delimiting the (zero or one) elements of
    /// this set equivalent to the specified `key`.
    bsl::pair<const_iterator, const_iterator> equal_range(
                                                   const key_type& key) const;

    /// Return a pair of iterators delimiting the (zero or one) elements of
    /// this set equivalent to the specified `key`.  This overload
    /// participates in overload resolution only if `COMPARATOR` is
    /// transparent.
    ///
    /// Note: implemented inline due to Sun CC compilation error.
    template <class LOOKUP_KEY>
    typename bsl::enable_if<
        bslmf::IsTransparentPredicate<COMPARATOR, LOOKUP_KEY>::value,
        bsl::pair<const_iterator, const_iterator> >::type
    equal_range(const LOOKUP_KEY& key) const
    {
        return d_impl.equal_range(key);
    }

    /// Return an iterator referring to the element of this set equivalent
    /// to the specified `key`, or `end()` if no such element exists.
    const_iterator find(const key_type& key) const;

    /// Return an iterator referring to the element of this set equivalent
    /// to the specified `key`, or `end()` if no such element exists.  This
    /// overload participates in overload resolution only if `COMPARATOR` is
    /// transparent.
    ///
    /// Note: implemented inline due to Sun CC compilation error.
    template <class LOOKUP_KEY>
    typename bsl::enable_if<
        bslmf::IsTransparentPredicate<COMPARATOR, LOOKUP_KEY>::value,
        const_iterator>::type
    find(const LOOKUP_KEY& key) const
    {
        return d_impl.find(key);
    }

    /// Return the allocator used by this set to supply memory.
    allocator_type get_allocator() const BSLS_KEYWORD_NOEXCEPT;

    /// Return a copy of the comparator used by this set to order keys.
    key_compare key_comp() const;

    /// Return an iterator referring to the first element of this set not
    /// ordered before the specified `key`, or `end()` if no such element
    /// exists.
    const_iterator lower_bound(const key_type& key) const;

    /// Return an iterator referring to the first element of this set not
    /// ordered before the specified `key`, or `end()` if no such element
    /// exists.  This overload participates in overload resolution only if
    /// `COMPARATOR` is transparent.
    ///
    /// Note: implemented inline due to Sun CC compilation error.
    template <class LOOKUP_KEY>
    typename bsl::enable_if<
        bslmf::IsTransparentPredicate<COMPARATOR, LOOKUP_KEY>::value,
        const_iterator>::type
    lower_bound(const LOOKUP_KEY& key) const
    {
        return d_impl.lower_bound(key);
    }

    /// Return the maximum possible number of elements in this set.
    size_type max_size() const BSLS_KEYWORD_NOEXCEPT;

    /// Write the value of this object to the specified output `stream` in a
    /// human-readable format, and return a reference to `stream`.
    /// Optionally specify an initial indentation `level`, whose absolute
    /// value is incremented recursively for nested objects.  If `level` is
    /// specified, optionally specify `spacesPerLevel`, whose absolute value
    /// indicates the number of spaces per indentation level for this and
    /// all of its nested objects.  If `level` is negative, suppress
    /// indentation of the first line.  If `spacesPerLevel` is negative,
    /// format the entire output on one line, suppressing all but the
    /// initial indentation (as governed by `level`).  If `stream` is not
    /// valid on entry, this operation has no effect.  Note that the format
    /// is not fully specified, and can change without notice.
    bsl::ostream& print(bsl::ostream& stream,
                        int           level          = 0,
                        int           spacesPerLevel = 4) const;

    /// Return a reverse iterator providing non-modifiable access to the
    /// last element of this set, or `rend()` if this set is empty.
    const_reverse_iterator rbegin() const BSLS_KEYWORD_NOEXCEPT;

    /// Return the past-the-end reverse iterator of this set.
    const_reverse_iterator rend() const BSLS_KEYWORD_NOEXCEPT;

    /// Return the underlying sorted vector of values of this set.
    const container_type& sequence() const BSLS_KEYWORD_NOEXCEPT;

    /// Return the number of elements in this set.
    size_type size() const BSLS_KEYWORD_NOEXCEPT;

    /// Return an iterator referring to the first element of this set
    /// ordered after the specified `key`, or `end()` if no such element
    /// exists.
    const_iterator upper_bound(const key_type& key) const;

    /// Return an iterator referring to the first element of this set
    /// ordered after the specified `key`, or `end()` if no such element
    /// exists.  This overload participates in overload resolution only if
    /// `COMPARATOR` is transparent.
    ///
    /// Note: implemented inline due to Sun CC compilation error.
    template <class LOOKUP_KEY>
    typename bsl::enable_if<
        bslmf::IsTransparentPredicate<COMPARATOR, LOOKUP_KEY>::value,
        const_iterator>::type
    upper_bound(const LOOKUP_KEY& key) const
    {
        return d_impl.upper_bound(key);
    }

    /// Return a copy of the comparator used by this set to order values.
    value_compare value_comp() const;
};

// FREE OPERATORS

/// Return `true` if the specified `lhs` and `rhs` objects have the same
/// value, and `false` otherwise.  Two `SortedVectorSet` objects have the
/// same value if they have the same number of elements, and each element of
/// one compares equal (using `operator==`) to the element at the
/// corresponding position of the other.
template <class KEY, class COMPARATOR>
bool operator==(const SortedVectorSet<KEY, COMPARATOR>& lhs,
                const SortedVectorSet<KEY, COMPARATOR>& rhs);

/// Return `true` if the specified `lhs` and `rhs` objects do not have the
/// same value, and `false` otherwise.  Two `SortedVectorSet` objects do not
/// have the same value if they do not have the same number of elements, or
/// some element of one does not compare equal (using `operator==`) to the
/// element at the corresponding position of the other.
template <class KEY, class COMPARATOR>
bool operator!=(const SortedVectorSet<KEY, COMPARATOR>& lhs,
                const SortedVectorSet<KEY, COMPARATOR>& rhs);

/// Write the value of the specified `set` to the specified output `stream`
/// in a single-line format, and return a reference to `stream`.  If
/// `stream` is not valid on entry, this operation has no effect.  Note that
/// this human-readable format is not fully specified and can change without
/// notice.  Also note that this method has the same behavior as
/// `set.print(stream, 0, -1)`.
template <class KEY, class COMPARATOR>
bsl::ostream& operator<<(bsl::ostream&                           stream,
                         const SortedVectorSet<KEY, COMPARATOR>& set);

// FREE FUNCTIONS

/// Exchange the values of the specified `a` and `b` objects.  If
/// `a.get_allocator() == b.get_allocator()`, this function provides the
/// no-throw exception-safety guarantee; otherwise, it provides the basic
/// guarantee, and each object retains its allocator.
template <class KEY, class COMPARATOR>
void swap(SortedVectorSet<KEY, COMPARATOR>& a,
          SortedVectorSet<KEY, COMPARATOR>& b);

// ============================================================================
//                             INLINE DEFINITIONS
// ============================================================================

                       // --------------------------------
                       // struct SortedVectorSet_EntryUtil
                       // --------------------------------

// CLASS METHODS
template <class KEY>
inline
const KEY& SortedVectorSet_EntryUtil<KEY>::key(const KEY& entry)
{
    return entry;
}

                           // ---------------------
                           // class SortedVectorSet
                           // ---------------------

// CREATORS
template <class KEY, class COMPARATOR>
inline
SortedVectorSet<KEY, COMPARATOR>::SortedVectorSet()
: d_impl(COMPARATOR(), allocator_type())
{
}

template <class KEY, class COMPARATOR>
inline
SortedVectorSet<KEY, COMPARATOR>::SortedVectorSet(
                                              const allocator_type& allocator)
: d_impl(COMPARATOR(), allocator)
{
}

template <class KEY, class COMPARATOR>
inline
SortedVectorSet<KEY, COMPARATOR>::SortedVectorSet(
                                              const COMPARATOR&     comparator,
                                              const allocator_type& allocator)
: d_impl(comparator, allocator)
{
}

template <class KEY, class COMPARATOR>
template <class INPUT_ITERATOR>
inline
SortedVectorSet<KEY, COMPARATOR>::SortedVectorSet(
                                              INPUT_ITERATOR        first,
                                              INPUT_ITERATOR        last,
                                              const allocator_type& allocator)
: d_impl(COMPARATOR(), allocator)
{
    d_impl.insert(first, last);
}

template <class KEY, class COMPARATOR>
template <class INPUT_ITERATOR>
inline
SortedVectorSet<KEY, COMPARATOR>::SortedVectorSet(
                                              INPUT_ITERATOR        first,
                                              INPUT_ITERATOR        last,
                                              const COMPARATOR&     comparator,
                                              const allocator_type& allocator)
: d_impl(comparator, allocator)
{
    d_impl.insert(first, last);
}

template <class KEY, class COMPARATOR>
template <class INPUT_ITERATOR>
inline
SortedVectorSet<KEY, COMPARATOR>::SortedVectorSet(
                                              SortedUniqueTag       tag,
                                              INPUT_ITERATOR        first,
                                              INPUT_ITERATOR        last,
                                              const allocator_type& allocator)
: d_impl(COMPARATOR(), allocator)
{
    d_impl.insert(tag, first, last);
}

template <class KEY, class COMPARATOR>
template <class INPUT_ITERATOR>
inline
SortedVectorSet<KEY, COMPARATOR>::SortedVectorSet(
                                              SortedUniqueTag       tag,
                                              INPUT_ITERATOR        first,
                                              INPUT_ITERATOR        last,
                                              const COMPARATOR&     comparator,
                                              const allocator_type& allocator)
: d_impl(comparator, allocator)
{
    d_impl.insert(tag, first, last);
}

template <class KEY, class COMPARATOR>
inline
SortedVectorSet<KEY, COMPARATOR>::SortedVectorSet(
                                  SortedUniqueTag                   tag,
                                  bslmf::MovableRef<container_type> container,
                                  const allocator_type&             allocator)
: d_impl(tag, MoveUtil::move(container), COMPARATOR(), allocator)
{
}

template <class KEY, class COMPARATOR>
inline
SortedVectorSet<KEY, COMPARATOR>::SortedVectorSet(
                                  SortedUniqueTag                   tag,
                                  bslmf::MovableRef<container_type> container,
                                  const COMPARATOR&                 comparator,
                                  const allocator_type&             allocator)
: d_impl(tag, MoveUtil::move(container), comparator, allocator)
{
}

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
template <class KEY, class COMPARATOR>
inline
SortedVectorSet<KEY, COMPARATOR>::SortedVectorSet(
                                         bsl::initializer_list<KEY> values,
                                         const allocator_type&      allocator)
: d_impl(COMPARATOR(), allocator)
{
    d_impl.insert(values.begin(), values.end());
}

template <class KEY, class COMPARATOR>
inline
SortedVectorSet<KEY, COMPARATOR>::SortedVectorSet(
                                         bsl::initializer_list<KEY> values,
                                         const COMPARATOR&          comparator,
                                         const allocator_type&      allocator)
: d_impl(comparator, allocator)
{
    d_impl.insert(values.begin(), values.end());
}
#endif

template <class KEY, class COMPARATOR>
inline
SortedVectorSet<KEY, COMPARATOR>::SortedVectorSet(
                                       const SortedVectorSet& original,
                                       const allocator_type&  allocator)
: d_impl(original.d_impl, allocator)
{
}

template <class KEY, class COMPARATOR>
inline
SortedVectorSet<KEY, COMPARATOR>::SortedVectorSet(
         bslmf::MovableRef<SortedVectorSet> original) BSLS_KEYWORD_NOEXCEPT
: d_impl(MoveUtil::move(MoveUtil::access(original).d_impl))
{
}

template <class KEY, class COMPARATOR>
inline
SortedVectorSet<KEY, COMPARATOR>::SortedVectorSet(
                                 bslmf::MovableRef<SortedVectorSet> original,
                                 const allocator_type&              allocator)
: d_impl(MoveUtil::move(MoveUtil::access(original).d_impl), allocator)
{
}

template <class KEY, class COMPARATOR>
inline
SortedVectorSet<KEY, COMPARATOR>::~SortedVectorSet()
{
}

// MANIPULATORS
template <class KEY, class COMPARATOR>
inline
SortedVectorSet<KEY, COMPARATOR>&
SortedVectorSet<KEY, COMPARATOR>::operator=(const SortedVectorSet& rhs)
{
    d_impl = rhs.d_impl;
    return *this;
}

template <class KEY, class COMPARATOR>
inline
SortedVectorSet<KEY, COMPARATOR>&
SortedVectorSet<KEY, COMPARATOR>::operator=(
                                       bslmf::MovableRef<SortedVectorSet> rhs)
{
    d_impl = MoveUtil::move(MoveUtil::access(rhs).d_impl);
    return *this;
}

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
template <class KEY, class COMPARATOR>
inline
SortedVectorSet<KEY, COMPARATOR>&
SortedVectorSet<KEY, COMPARATOR>::operator=(bsl::initializer_list<KEY> values)
{
    SortedVectorSet tmp(values, key_comp(), get_allocator());
    swap(tmp);
    return *this;
}
#endif

template <class KEY, class COMPARATOR>
inline
void SortedVectorSet<KEY, COMPARATOR>::clear() BSLS_KEYWORD_NOEXCEPT
{
    d_impl.clear();
}

#if !BSLS_COMPILERFEATURES_SIMULATE_CPP11_FEATURES
template <class KEY, class COMPARATOR>
template <class... ARGS>
inline
bsl::pair<typename SortedVectorSet<KEY, COMPARATOR>::iterator, bool>
SortedVectorSet<KEY, COMPARATOR>::emplace(ARGS&&... args)
{
    return d_impl.emplace(BSLS_COMPILERFEATURES_FORWARD(ARGS, args)...);
}

template <class KEY, class COMPARATOR>
template <class... ARGS>
inline
typename SortedVectorSet<KEY, COMPARATOR>::iterator
SortedVectorSet<KEY, COMPARATOR>::emplace_hint(const_iterator hint,
                                               ARGS&&...      args)
{
    return d_impl.emplace_hint(hint,
                               BSLS_COMPILERFEATURES_FORWARD(ARGS, args)...);
}
#endif

template <class KEY, class COMPARATOR>
inline
typename SortedVectorSet<KEY, COMPARATOR>::iterator
SortedVectorSet<KEY, COMPARATOR>::erase(const_iterator position)
{
    return d_impl.erase(position);
}

template <class KEY, class COMPARATOR>
inline
typename SortedVectorSet<KEY, COMPARATOR>::size_type
SortedVectorSet<KEY, COMPARATOR>::erase(const key_type& key)
{
    return d_impl.eraseKey(key);
}

template <class KEY, class COMPARATOR>
inline
typename SortedVectorSet<KEY, COMPARATOR>::iterator
SortedVectorSet<KEY, COMPARATOR>::erase(const_iterator first,
                                        const_iterator last)
{
    return d_impl.erase(first, last);
}

template <class KEY, class COMPARATOR>
inline
typename SortedVectorSet<KEY, COMPARATOR>::container_type
SortedVectorSet<KEY, COMPARATOR>::extract()
{
    return d_impl.extract();
}

template <class KEY, class COMPARATOR>
inline
bsl::pair<typename SortedVectorSet<KEY, COMPARATOR>::iterator, bool>
SortedVectorSet<KEY, COMPARATOR>::insert(const value_type& value)
{
    return d_impl.insert(value);
}

template <class KEY, class COMPARATOR>
inline
bsl::pair<typename SortedVectorSet<KEY, COMPARATOR>::iterator, bool>
SortedVectorSet<KEY, COMPARATOR>::insert(bslmf::MovableRef<value_type> value)
{
    return d_impl.insert(MoveUtil::move(MoveUtil::access(value)));
}

template <class KEY, class COMPARATOR>
inline
typename SortedVectorSet<KEY, COMPARATOR>::iterator
SortedVectorSet<KEY, COMPARATOR>::insert(const_iterator    hint,
                                         const value_type& value)
{
    return d_impl.insert(hint, value);
}

template <class KEY, class COMPARATOR>
inline
typename SortedVectorSet<KEY, COMPARATOR>::iterator
SortedVectorSet<KEY, COMPARATOR>::insert(const_iterator                hint,
                                         bslmf::MovableRef<value_type> value)
{
    return d_impl.insert(hint, MoveUtil::move(MoveUtil::access(value)));
}

template <class KEY, class COMPARATOR>
template <class INPUT_ITERATOR>
inline
void SortedVectorSet<KEY, COMPARATOR>::insert(INPUT_ITERATOR first,
                                              INPUT_ITERATOR last)
{
    d_impl.insert(first, last);
}

template <class KEY, class COMPARATOR>
template <class INPUT_ITERATOR>
inline
void SortedVectorSet<KEY, COMPARATOR>::insert(SortedUniqueTag tag,
                                              INPUT_ITERATOR  first,
                                              INPUT_ITERATOR  last)
{
    d_impl.insert(tag, first, last);
}

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
template <class KEY, class COMPARATOR>
inline
void SortedVectorSet<KEY, COMPARATOR>::insert(
                                             bsl::initializer_list<KEY> values)
{
    d_impl.insert(values.begin(), values.end());
}
#endif

template <class KEY, class COMPARATOR>
inline
void SortedVectorSet<KEY, COMPARATOR>::replace(
                                   bslmf::MovableRef<container_type> container)
{
    d_impl.replace(MoveUtil::move(MoveUtil::access(container)));
}

template <class KEY, class COMPARATOR>
inline
void SortedVectorSet<KEY, COMPARATOR>::reserve(size_type numElements)
{
    d_impl.reserve(numElements);
}

template <class KEY, class COMPARATOR>
inline
void SortedVectorSet<KEY, COMPARATOR>::shrink_to_fit()
{
    d_impl.shrink_to_fit();
}

template <class KEY, class COMPARATOR>
inline
void SortedVectorSet<KEY, COMPARATOR>::swap(SortedVectorSet& other)
{
    BSLS_ASSERT_SAFE(get_allocator() == other.get_allocator());

    d_impl.swap(other.d_impl);
}

// ACCESSORS
template <class KEY, class COMPARATOR>
inline
typename SortedVectorSet<KEY, COMPARATOR>::const_iterator
SortedVectorSet<KEY, COMPARATOR>::begin() const BSLS_KEYWORD_NOEXCEPT
{
    return d_impl.begin();
}

template <class KEY, class COMPARATOR>
inline
typename SortedVectorSet<KEY, COMPARATOR>::size_type
SortedVectorSet<KEY, COMPARATOR>::capacity() const BSLS_KEYWORD_NOEXCEPT
{
    return d_impl.capacity();
}

template <class KEY, class COMPARATOR>
inline
typename SortedVectorSet<KEY, COMPARATOR>::const_iterator
SortedVectorSet<KEY, COMPARATOR>::cbegin() const BSLS_KEYWORD_NOEXCEPT
{
    return d_impl.begin();
}

template <class KEY, class COMPARATOR>
inline
typename SortedVectorSet<KEY, COMPARATOR>::const_iterator
SortedVectorSet<KEY, COMPARATOR>::cend() const BSLS_KEYWORD_NOEXCEPT
{
    return d_impl.end();
}

template <class KEY, class COMPARATOR>
inline
bool SortedVectorSet<KEY, COMPARATOR>::contains(const key_type& key) const
{
    return d_impl.contains(key);
}

template <class KEY, class COMPARATOR>
inline
typename SortedVectorSet<KEY, COMPARATOR>::size_type
SortedVectorSet<KEY, COMPARATOR>::count(const key_type& key) const
{
    return d_impl.count(key);
}

template <class KEY, class COMPARATOR>
inline
typename SortedVectorSet<KEY, COMPARATOR>::const_reverse_iterator
SortedVectorSet<KEY, COMPARATOR>::crbegin() const BSLS_KEYWORD_NOEXCEPT
{
    return const_reverse_iterator(end());
}

template <class KEY, class COMPARATOR>
inline
typename SortedVectorSet<KEY, COMPARATOR>::const_reverse_iterator
SortedVectorSet<KEY, COMPARATOR>::crend() const BSLS_KEYWORD_NOEXCEPT
{
    return const_reverse_iterator(begin());
}

template <class KEY, class COMPARATOR>
inline
bool SortedVectorSet<KEY, COMPARATOR>::empty() const BSLS_KEYWORD_NOEXCEPT
{
    return d_impl.empty();
}

template <class KEY, class COMPARATOR>
inline
typename SortedVectorSet<KEY, COMPARATOR>::const_iterator
SortedVectorSet<KEY, COMPARATOR>::end() const BSLS_KEYWORD_NOEXCEPT
{
    return d_impl.end();
}

template <class KEY, class COMPARATOR>
inline
bsl::pair<typename SortedVectorSet<KEY, COMPARATOR>::const_iterator,
          typename SortedVectorSet<KEY, COMPARATOR>::const_iterator>
SortedVectorSet<KEY, COMPARATOR>::equal_range(const key_type& key) const
{
    return d_impl.equal_range(key);
}

template <class KEY, class COMPARATOR>
inline
typename SortedVectorSet<KEY, COMPARATOR>::const_iterator
SortedVectorSet<KEY, COMPARATOR>::find(const key_type& key) const
{
    return d_impl.find(key);
}

template <class KEY, class COMPARATOR>
inline
typename SortedVectorSet<KEY, COMPARATOR>::allocator_type
SortedVectorSet<KEY, COMPARATOR>::get_allocator() const BSLS_KEYWORD_NOEXCEPT
{
    return d_impl.get_allocator();
}

template <class KEY, class COMPARATOR>
inline
typename SortedVectorSet<KEY, COMPARATOR>::key_compare
SortedVectorSet<KEY, COMPARATOR>::key_comp() const
{
    return d_impl.comparator();
}

template <class KEY, class COMPARATOR>
inline
typename SortedVectorSet<KEY, COMPARATOR>::const_iterator
SortedVectorSet<KEY, COMPARATOR>::lower_bound(const key_type& key) const
{
    return d_impl.lower_bound(key);
}

template <class KEY, class COMPARATOR>
inline
typename SortedVectorSet<KEY, COMPARATOR>::size_type
SortedVectorSet<KEY, COMPARATOR>::max_size() const BSLS_KEYWORD_NOEXCEPT
{
    return d_impl.max_size();
}

template <class KEY, class COMPARATOR>
bsl::ostream& SortedVectorSet<KEY, COMPARATOR>::print(
                                            bsl::ostream& stream,
                                            int           level,
                                            int           spacesPerLevel) const
{
    if (stream.bad()) {
        return stream;                                                // RETURN
    }

    bslim::Printer printer(&stream, level, spacesPerLevel);

    printer.start();
    for (const_iterator it = begin(); it != end(); ++it) {
        printer.printValue(*it);
    }
    printer.end();

    return stream;
}

template <class KEY, class COMPARATOR>
inline
typename SortedVectorSet<KEY, COMPARATOR>::const_reverse_iterator
SortedVectorSet<KEY, COMPARATOR>::rbegin() const BSLS_KEYWORD_NOEXCEPT
{
    return const_reverse_iterator(end());
}

template <class KEY, class COMPARATOR>
inline
typename SortedVectorSet<KEY, COMPARATOR>::const_reverse_iterator
SortedVectorSet<KEY, COMPARATOR>::rend() const BSLS_KEYWORD_NOEXCEPT
{
    return const_reverse_iterator(begin());
}

template <class KEY, class COMPARATOR>
inline
const typename SortedVectorSet<KEY, COMPARATOR>::container_type&
SortedVectorSet<KEY, COMPARATOR>::sequence() const BSLS_KEYWORD_NOEXCEPT
{
    return d_impl.container();
}

template <class KEY, class COMPARATOR>
inline
typename SortedVectorSet<KEY, COMPARATOR>::size_type
SortedVectorSet<KEY, COMPARATOR>::size() const BSLS_KEYWORD_NOEXCEPT
{
    return d_impl.size();
}

template <class KEY, class COMPARATOR>
inline
typename SortedVectorSet<KEY, COMPARATOR>::const_iterator
SortedVectorSet<KEY, COMPARATOR>::upper_bound(const key_type& key) const
{
    return d_impl.upper_bound(key);
}

template <class KEY, class COMPARATOR>
inline
typename SortedVectorSet<KEY, COMPARATOR>::value_compare
SortedVectorSet<KEY, COMPARATOR>::value_comp() const
{
    return d_impl.comparator();
}

}  // close package namespace

// FREE OPERATORS
template <class KEY, class COMPARATOR>
inline
bool bdlc::operator==(const SortedVectorSet<KEY, COMPARATOR>& lhs,
                      const SortedVectorSet<KEY, COMPARATOR>& rhs)
{
    return lhs.d_impl == rhs.d_impl;
}

template <class KEY, class COMPARATOR>
inline
bool bdlc::operator!=(const SortedVectorSet<KEY, COMPARATOR>& lhs,
                      const SortedVectorSet<KEY, COMPARATOR>& rhs)
{
    return lhs.d_impl != rhs.d_impl;
}

template <class KEY, class COMPARATOR>
inline
bsl::ostream& bdlc::operator<<(bsl::ostream&                           stream,
                               const SortedVectorSet<KEY, COMPARATOR>& set)
{
    return set.print(stream, 0, -1);
}

// FREE FUNCTIONS
template <class KEY, class COMPARATOR>
inline
void bdlc::swap(SortedVectorSet<KEY, COMPARATOR>& a,
                SortedVectorSet<KEY, COMPARATOR>& b)
{
    bdlc::swap(a.d_impl, b.d_impl);
}

}  // close enterprise namespace

#endif // End C++11 code

#endif

// ----------------------------------------------------------------------------
// Copyright 2026 Bloomberg Finance L.P.
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
// ----------------------------- END-OF-FILE ----------------------------------
