// bdlc_sortedvectormap.h                                             -*-C++-*-
#ifndef INCLUDED_BDLC_SORTEDVECTORMAP
#define INCLUDED_BDLC_SORTEDVECTORMAP

#include <bsls_ident.h>
BSLS_IDENT("$Id: $")

//@PURPOSE: Provide an ordered map container stored in a sorted vector.
//
//@CLASSES:
//   bdlc::SortedVectorMap: ordered map held in a contiguous sorted vector
//
//@SEE_ALSO: bdlc_sortedvectorset, bdlc_sortedvectorimp, bslstl_map
//
//@DESCRIPTION: This component defines a single class template,
// `bdlc::SortedVectorMap`, that implements an ordered map from unique keys to
// values, stored as a single contiguous `bsl::vector` of key-value pairs
// sorted by key (the "flat map" idea of the C++23 `std::flat_map`).  Lookup is
// performed by binary search in `O[log(n)]` time, and iteration is fast and
// cache-friendly; inserting or erasing a single element, however, takes
// `O[n]` time, because the elements that follow the insertion or erasure
// point must be shifted.  A `bdlc::SortedVectorMap` is therefore best suited
// to maps that are built once (or in bulk) and then mostly read, such as the
// immutable sorted runs of a log-structured merge tree.
//
// An instantiation of `bdlc::SortedVectorMap` is an allocator-aware,
// value-semantic type whose salient attribute is the ordered sequence of
// key-value pairs it contains.  The comparator and the capacity are not
// salient attributes.  In particular, when comparing elements for equality
// between two different `bdlc::SortedVectorMap` objects, both the keys and
// the mapped values are compared using `operator==`.
//
// `bdlc::SortedVectorMap` follows the "bsl" allocator-aware model (see
// `bslma_aamodel`): its `allocator_type` is `bsl::allocator<>`, and its
// allocator is supplied at construction and never changes.
//
///The `value_type` of `bdlc::SortedVectorMap`
///-------------------------------------------
// Unlike `bsl::map`, whose `value_type` is `bsl::pair<const KEY, VALUE>`, the
// `value_type` of `bdlc::SortedVectorMap` is `bsl::pair<KEY, VALUE>`: the key
// is *not* `const`.  The elements of a sorted vector must be moved (by
// assignment) whenever an element is inserted or erased before them, which is
// impossible for a pair having a `const` member.  Two alternatives were
// rejected:
//
// * Storing `bsl::pair<KEY, VALUE>` objects while handing out references of
//   type `bsl::pair<const KEY, VALUE>&` (by casting) would have undefined
//   behavior, since those are distinct, unrelated types; accessing an object
//   through a reference to a different class type violates the C++ aliasing
//   rules.
// * Proxy iterators (as in C++23 `std::flat_map`), whose `reference` type is
//   a pair of references, are well-defined, but are not "real" iterators
//   (e.g., `&*it` is not the address of an element, and `operator->` must
//   return a proxy), and would complicate the interface and the many
//   algorithms that use the map as a sorted range.
//
// Hence, the elements are genuine `bsl::pair<KEY, VALUE>` objects and
// iterators are genuine random-access iterators into the underlying vector,
// which is well-defined.  The price is that the type system does not prevent
// modification of a key through an `iterator` or a non-`const` reference.
// **The behavior is undefined if the `first` member of an element of a
// `bdlc::SortedVectorMap` is modified**, except through the methods of
// `bdlc::SortedVectorMap` itself.  (This is the same choice made by
// Chromium's `base::flat_map`.)  The mapped value (`second`) may be freely
// modified.
//
///Interface Differences with `bsl::map`
///-------------------------------------
// Besides the `value_type` difference described above,
// `bdlc::SortedVectorMap` differs from `bsl::map` as follows:
//
// * Iterators are random-access iterators, and are invalidated by every
//   insertion and erasure (see {Iterator, Pointer, and Reference
//   Invalidation}).
// * `reserve`, `capacity`, and `shrink_to_fit` are provided to manage the
//   capacity of the underlying vector.
// * Overloads of the constructors and `insert` taking a
//   `bdlc::SortedUniqueTag` argument accept input that the caller guarantees
//   is already sorted by key and contains no equivalent keys, so that no
//   sorting or duplicate removal is performed.  In particular, the
//   constructor taking a `SortedUniqueTag` and a
//   `bslmf::MovableRef<container_type>` adopts an existing vector of pairs in
//   constant time (when the allocators match); this is the intended way to
//   build a map from data that is already sorted.
// * `extract` and `replace` move the whole underlying vector out of, or into,
//   the map.
// * Node handles, `merge`, the templated `insert(ALT_VALUE_TYPE&&)`, the
//   relational operators (`<`, etc.), and allocator propagation traits are
//   not provided.
//
///Requirements on `KEY`, `VALUE`, and `COMPARATOR`
///------------------------------------------------
// The template parameter types `KEY` and `VALUE` must be copy or move
// constructible, and copy or move assignable (elements are shifted by
// assignment).  `operator[]` additionally requires `VALUE` to be default
// constructible.  The template parameter type `COMPARATOR` must be copy
// constructible, and must provide a `const` function-call operator defining a
// strict weak ordering on `KEY` values:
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
// A `bdlc::SortedVectorMap` is exception neutral.  Inserting or erasing a
// single element provides the strong exception guarantee if
// `bsl::pair<KEY, VALUE>` has a non-throwing move constructor and
// move-assignment operator (or is bitwise movable).  Otherwise, if an
// exception is thrown while elements are being shifted, the map is cleared
// (to preserve its invariant) before the exception propagates: the basic
// guarantee.  Exceptions thrown while allocating, or while creating the
// element to be inserted, always leave the map unchanged.  Bulk insertion
// provides the strong guarantee unless the element type is move-only with a
// throwing move constructor, or the comparator throws, in which case the map
// may be cleared.  See `bdlc_sortedvectorimp` for details.
//
///C++03 Restrictions
///------------------
// On platforms that do not support variadic templates, `emplace`,
// `emplace_hint`, and `try_emplace` are simulated (by the generated
// `bdlc_sortedvectormap_cpp03` component) and accept at most 10 arguments
// (after the key, for `try_emplace`).  Move-only `KEY` and `VALUE` types are
// supported only where `BSLMF_MOVABLEREF_USES_RVALUE_REFERENCES` is defined,
// because the C++03 `bsl::pair` cannot be moved.
//
///Performance
///-----------
// Test case -1 of the test driver compares `bdlc::SortedVectorMap` with
// `bsl::map` for `n` random `int` keys and `n` random 26-character
// `bsl::string` keys (too long for the short-string buffer, so every key
// comparison reads memory outside the container), each mapped to an `int`.
// The following times were measured with `-O2` on an ARM64 (Qualcomm,
// `aarch64`) machine running Linux under WSL2.  Times are in nanoseconds per
// element (building, iterating, and inserting) or per lookup; memory is the
// number of bytes allocated per element, including the memory of the keys:
// ```
//  Operation        Key      n = 100        n = 10,000      n = 1,000,000
//                           svmap    map    svmap    map    svmap     map
//  --------------   ------  -----  -----  -------  -----  -------  ------
//  build unsorted   int        13    164       64    228      110     710
//  build sorted     int       0.7    198      0.2    251        3     265
//  lookup (hit)     int         6      6       15     73       44     429
//  lookup (miss)    int         7      7       15     87       51     525
//  iterate          int       0.4     26      0.3     36      0.4     152
//  single inserts   int        36    191      579    285        -       -
//  bytes/element    int         8     32        8     32        8      32
//  build unsorted   string    117    256      216    379     1032    2562
//  build sorted     string     55    324       37    357      184     366
//  lookup (hit)     string     28     22      140    162      951    1391
//  lookup (miss)    string     26     22      159    156     1058    1714
//  iterate          string    0.5     27      0.4     37      1.3     179
//  single inserts   string     99    248     4307    438        -       -
//  bytes/element    string     83    107       83    107       83     107
// ```
// ("build sorted" uses the `SortedUniqueTag` constructor for the sorted
// vector map and the range constructor for `bsl::map`; "single inserts"
// builds the container with `operator[]`, one random key at a time, and was
// measured only up to 100,000 elements.)
//
// Lookup uses a branch-free binary search for trivially copyable keys (such
// as `int`), which is 5 to 10 times faster than `bsl::map` from 10,000 keys
// up, and a conventional binary search for other keys, which is about as fast
// as `bsl::map` up to 10,000 keys (slightly slower at 100) and about 1.5 times
// faster at 1,000,000 keys.  Iteration is 60 to 400 times faster, building
// from sorted input is a copy, and the memory overhead per element is zero
// (`bsl::map` uses 24 more bytes per `int`-to-`int` element).
//
// Prefer `bdlc::SortedVectorMap` to `bsl::map` for maps that are built once
// (or in bulk) and then mostly read.  Prefer `bsl::map` when a large map is
// modified often by single insertions or erasures (each of which is `O[n]`
// here: building a 10,000-element string map by single insertions is almost
// 10 times slower than with `bsl::map`), when iterators and references must
// remain valid across insertions and erasures, or when the key must be
// protected from modification by the type system (see
// {The `value_type` of `bdlc::SortedVectorMap`}).
//
///Usage
///-----
// In this section we show intended use of this component.
//
///Example 1: Building a Map from Sorted Data
/// - - - - - - - - - - - - - - - - - - - - -
// Suppose we have a vector of (symbol, price) pairs, already sorted by symbol
// (e.g., produced by merging other sorted sources), and we want to provide
// fast lookup of the price of a symbol without copying or re-sorting the
// data.
//
// First, we create the sorted data, using the same allocator that the map
// will use:
// ```
// bslma::TestAllocator oa("object", veryVeryVeryVerbose);
//
// typedef bdlc::SortedVectorMap<bsl::string, double> PriceMap;
//
// PriceMap::container_type data(&oa);
// data.push_back(PriceMap::value_type("AAPL", 189.5));
// data.push_back(PriceMap::value_type("IBM",  171.0));
// data.push_back(PriceMap::value_type("MSFT", 410.25));
// ```
// Then, we create the map by adopting the vector.  Because the data is known
// to be sorted and unique, we pass a `bdlc::SortedUniqueTag`; and because the
// allocators match, no element is copied and no memory is allocated:
// ```
// bslma::TestAllocatorMonitor oam(&oa);
//
// PriceMap prices(bdlc::SortedUniqueTag(),
//                 bslmf::MovableRefUtil::move(data),
//                 &oa);
//
// assert(oam.isTotalSame());
// assert(3 == prices.size());
// ```
// Next, we look up prices:
// ```
// assert(171.0 == prices.at("IBM"));
// assert(prices.end() == prices.find("GOOG"));
// ```
// Then, we update an existing price and add a new symbol; `operator[]`
// inserts a default-constructed value for a new key:
// ```
// prices["IBM"]  = 172.5;
// prices["GOOG"] = 140.0;
// assert(4 == prices.size());
// ```
// Finally, we iterate over the map, observing that the symbols are in sorted
// order:
// ```
// const char *EXPECTED[] = { "AAPL", "GOOG", "IBM", "MSFT" };
// int         i          = 0;
// for (PriceMap::const_iterator it  = prices.begin();
//                               it != prices.end();
//                             ++it, ++i) {
//     assert(EXPECTED[i] == it->first);
// }
// assert(172.5 == prices.begin()[2].second);
// ```

#include <bdlscm_version.h>

#include <bdlc_sortedvectorimp.h>

#include <bslalg_hasstliterators.h>

#include <bslim_printer.h>

#include <bslma_bslallocator.h>
#include <bslma_constructionutil.h>
#include <bslma_destructorguard.h>
#include <bslma_usesbslmaallocator.h>

#include <bslmf_enableif.h>
#include <bslmf_istransparentpredicate.h>
#include <bslmf_movableref.h>
#include <bslmf_nestedtraitdeclaration.h>
#include <bslmf_util.h>    // 'forward(V)'

#include <bsls_assert.h>
#include <bsls_compilerfeatures.h>
#include <bsls_keyword.h>
#include <bsls_objectbuffer.h>
#include <bsls_util.h>     // 'forward<T>(V)'

#include <bslstl_stdexceptutil.h>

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
// Generated on Fri Dec 04 11:15:05 2026
// Command line: sim_cpp11_features bdlc_sortedvectormap.h

# define COMPILING_BDLC_SORTEDVECTORMAP_H
# include <bdlc_sortedvectormap_cpp03.h>
# undef COMPILING_BDLC_SORTEDVECTORMAP_H

// clang-format on
#else

namespace BloombergLP {
namespace bdlc {

// FORWARD DECLARATIONS
template <class KEY, class VALUE, class COMPARATOR = bsl::less<KEY> >
class SortedVectorMap;

template <class KEY, class VALUE, class COMPARATOR>
bool operator==(const SortedVectorMap<KEY, VALUE, COMPARATOR>& lhs,
                const SortedVectorMap<KEY, VALUE, COMPARATOR>& rhs);

template <class KEY, class VALUE, class COMPARATOR>
bool operator!=(const SortedVectorMap<KEY, VALUE, COMPARATOR>& lhs,
                const SortedVectorMap<KEY, VALUE, COMPARATOR>& rhs);

template <class KEY, class VALUE, class COMPARATOR>
void swap(SortedVectorMap<KEY, VALUE, COMPARATOR>& a,
          SortedVectorMap<KEY, VALUE, COMPARATOR>& b);

                       // ================================
                       // struct SortedVectorMap_EntryUtil
                       // ================================

/// This component-private utility provides a method to extract the key from
/// an entry (a `bsl::pair<KEY, VALUE>`) of a `SortedVectorMap`.
template <class KEY, class VALUE>
struct SortedVectorMap_EntryUtil {

    // CLASS METHODS

    /// Return the `first` member of the specified `entry`.
    static const KEY& key(const bsl::pair<KEY, VALUE>& entry);
};

                           // =====================
                           // class SortedVectorMap
                           // =====================

/// This class template implements a value-semantic container type holding
/// an ordered map from unique keys of (template parameter) type `KEY` to
/// values of (template parameter) type `VALUE`, stored in a contiguous
/// vector of `bsl::pair<KEY, VALUE>` sorted by key, and ordered by the
/// (template parameter) type `COMPARATOR`.  See {Requirements on `KEY`,
/// `VALUE`, and `COMPARATOR`}.  The behavior is undefined if the key of an
/// element is modified other than through the methods of this class (see
/// {The `value_type` of `bdlc::SortedVectorMap`}).
template <class KEY, class VALUE, class COMPARATOR>
class SortedVectorMap {

  public:
    // PUBLIC TYPES
    typedef KEY                                     key_type;
    typedef VALUE                                   mapped_type;
    typedef bsl::pair<KEY, VALUE>                   value_type;
    typedef COMPARATOR                              key_compare;
    typedef bsl::allocator<>                        allocator_type;
    typedef bsl::vector<value_type>                 container_type;
    typedef bsl::size_t                             size_type;
    typedef bsl::ptrdiff_t                          difference_type;
    typedef value_type&                             reference;
    typedef const value_type&                       const_reference;
    typedef value_type                             *pointer;
    typedef const value_type                       *const_pointer;
    typedef typename container_type::iterator       iterator;
    typedef typename container_type::const_iterator const_iterator;
    typedef bsl::reverse_iterator<iterator>         reverse_iterator;
    typedef bsl::reverse_iterator<const_iterator>   const_reverse_iterator;

                            // ===================
                            // class value_compare
                            // ===================

    /// This nested class provides a functor that orders `value_type`
    /// objects by key, using the comparator of the map.
    class value_compare {

        // DATA
        COMPARATOR d_comparator;  // key comparator

      public:
        // PUBLIC TYPES
        typedef bool       result_type;
        typedef value_type first_argument_type;
        typedef value_type second_argument_type;

        // CREATORS

        /// Create a functor that orders values by key using the specified
        /// `comparator`.
        explicit value_compare(const COMPARATOR& comparator);

        //! value_compare(const value_compare& original) = default;
        //! ~value_compare() = default;

        // MANIPULATORS
        //! value_compare& operator=(const value_compare& rhs) = default;

        // ACCESSORS

        /// Return `true` if the key of the specified `lhs` is ordered
        /// before the key of the specified `rhs`, and `false` otherwise.
        bool operator()(const value_type& lhs, const value_type& rhs) const;
    };

  private:
    // PRIVATE TYPES
    typedef SortedVectorImp<KEY,
                            value_type,
                            SortedVectorMap_EntryUtil<KEY, VALUE>,
                            COMPARATOR>     ImpType;

    typedef bslmf::MovableRefUtil           MoveUtil;

    // DATA
    ImpType d_impl;  // underlying sorted-vector implementation

    // FRIENDS
    friend bool operator==<>(const SortedVectorMap&, const SortedVectorMap&);
    friend bool operator!=<>(const SortedVectorMap&, const SortedVectorMap&);

    template <class KEY2, class VALUE2, class COMPARATOR2>
    friend void swap(SortedVectorMap<KEY2, VALUE2, COMPARATOR2>&,
                     SortedVectorMap<KEY2, VALUE2, COMPARATOR2>&);

    // PRIVATE MANIPULATORS

    /// Create a `value_type` object from the specified `key` and `value`
    /// (and this map's allocator), and insert it before the specified
    /// `position`.  Return an iterator referring to the inserted element.
    /// The behavior is undefined unless `position` is the position of
    /// `lower_bound(key)` and no element having a key equivalent to `key`
    /// is present.
    template <class KEY_ARG, class VALUE_ARG>
    iterator insertNew(const_iterator                               position,
                       BSLS_COMPILERFEATURES_FORWARD_REF(KEY_ARG)   key,
                       BSLS_COMPILERFEATURES_FORWARD_REF(VALUE_ARG) value);

    // PRIVATE ACCESSORS

    /// Return `true` if the specified `position` refers to an element
    /// having a key equivalent to the specified `key`, and `false`
    /// otherwise.  The behavior is undefined unless `position` is
    /// `lower_bound(key)`.
    bool isKeyAt(const_iterator position, const KEY& key) const;

  public:
    // TRAITS
    BSLMF_NESTED_TRAIT_DECLARATION(SortedVectorMap,
                                   bslma::UsesBslmaAllocator);
    BSLMF_NESTED_TRAIT_DECLARATION(SortedVectorMap,
                                   bslalg::HasStlIterators);

    // CREATORS

    /// Create an empty map.  Optionally specify a `comparator` used to
    /// order keys; if `comparator` is not supplied, a default-constructed
    /// object of the (template parameter) type `COMPARATOR` is used.
    /// Optionally specify an `allocator` (e.g., the address of a
    /// `bslma::Allocator` object) used to supply memory; if `allocator` is
    /// not supplied, the currently installed default allocator is used.
    /// No memory is allocated.
    SortedVectorMap();
    explicit SortedVectorMap(const allocator_type& allocator);
    explicit SortedVectorMap(
                      const COMPARATOR&     comparator,
                      const allocator_type& allocator = allocator_type());

    /// Create a map initialized by inserting the elements in the range
    /// specified by `first` and `last`, ignoring each element whose key is
    /// equivalent to that of an earlier element in the range.  Optionally
    /// specify a `comparator` used to order keys; if `comparator` is not
    /// supplied, a default-constructed object of the (template parameter)
    /// type `COMPARATOR` is used.  Optionally specify an `allocator` (e.g.,
    /// the address of a `bslma::Allocator` object) used to supply memory;
    /// if `allocator` is not supplied, the currently installed default
    /// allocator is used.  The behavior is undefined unless
    /// `[first .. last)` is a valid range.  Note that this operation takes
    /// `O[N * log(N)]` time, where `N` is `distance(first, last)`.
    template <class INPUT_ITERATOR>
    SortedVectorMap(INPUT_ITERATOR        first,
                    INPUT_ITERATOR        last,
                    const allocator_type& allocator);
    template <class INPUT_ITERATOR>
    SortedVectorMap(INPUT_ITERATOR        first,
                    INPUT_ITERATOR        last,
                    const COMPARATOR&     comparator = COMPARATOR(),
                    const allocator_type& allocator  = allocator_type());

    /// Create a map holding the elements in the range specified by `first`
    /// and `last`.  Optionally specify a `comparator` used to order keys;
    /// if `comparator` is not supplied, a default-constructed object of the
    /// (template parameter) type `COMPARATOR` is used.  Optionally specify
    /// an `allocator` (e.g., the address of a `bslma::Allocator` object)
    /// used to supply memory; if `allocator` is not supplied, the currently
    /// installed default allocator is used.  The behavior is undefined
    /// unless `[first .. last)` is a valid range whose keys are strictly
    /// increasing according to the comparator.  Note that this operation
    /// takes `O[distance(first, last)]` time.
    template <class INPUT_ITERATOR>
    SortedVectorMap(SortedUniqueTag,
                    INPUT_ITERATOR        first,
                    INPUT_ITERATOR        last,
                    const allocator_type& allocator);
    template <class INPUT_ITERATOR>
    SortedVectorMap(SortedUniqueTag,
                    INPUT_ITERATOR        first,
                    INPUT_ITERATOR        last,
                    const COMPARATOR&     comparator = COMPARATOR(),
                    const allocator_type& allocator  = allocator_type());

    /// Create a map holding the elements of the specified `container`.
    /// Optionally specify a `comparator` used to order keys; if
    /// `comparator` is not supplied, a default-constructed object of the
    /// (template parameter) type `COMPARATOR` is used.  Optionally specify
    /// an `allocator` (e.g., the address of a `bslma::Allocator` object)
    /// used to supply memory; if `allocator` is not supplied, the currently
    /// installed default allocator is used.  The contents of `container`
    /// are moved (in constant time) to the new map if
    /// `container.get_allocator() == allocator`, and are copied otherwise;
    /// `container` is left in a valid but unspecified state.  The behavior
    /// is undefined unless the keys of `container` are strictly increasing
    /// according to the comparator.
    SortedVectorMap(SortedUniqueTag,
                    bslmf::MovableRef<container_type> container,
                    const allocator_type&             allocator =
                                                             allocator_type());
    SortedVectorMap(SortedUniqueTag,
                    bslmf::MovableRef<container_type> container,
                    const COMPARATOR&                 comparator,
                    const allocator_type&             allocator =
                                                             allocator_type());

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
    /// Create a map initialized by inserting the specified `values`,
    /// ignoring each element whose key is equivalent to that of an earlier
    /// element in the list.  Optionally specify a `comparator` used to
    /// order keys; if `comparator` is not supplied, a default-constructed
    /// object of the (template parameter) type `COMPARATOR` is used.
    /// Optionally specify an `allocator` (e.g., the address of a
    /// `bslma::Allocator` object) used to supply memory; if `allocator` is
    /// not supplied, the currently installed default allocator is used.
    SortedVectorMap(bsl::initializer_list<value_type> values,
                    const allocator_type&             allocator);
    SortedVectorMap(bsl::initializer_list<value_type> values,
                    const COMPARATOR&                 comparator =
                                                                  COMPARATOR(),
                    const allocator_type&             allocator  =
                                                             allocator_type());
#endif

    /// Create a map having the same value and comparator as the specified
    /// `original` object.  Optionally specify an `allocator` (e.g., the
    /// address of a `bslma::Allocator` object) used to supply memory; if
    /// `allocator` is not supplied, the currently installed default
    /// allocator is used.
    SortedVectorMap(const SortedVectorMap& original,
                    const allocator_type&  allocator = allocator_type());

    /// Create a map having the same value, comparator, and allocator as the
    /// specified `original` object.  The contents of `original` are moved
    /// (in constant time) to the new map, `original` is left in a valid but
    /// unspecified state, and no exceptions are thrown.
    SortedVectorMap(bslmf::MovableRef<SortedVectorMap> original)
                                                         BSLS_KEYWORD_NOEXCEPT;

    /// Create a map having the same value and comparator as the specified
    /// `original` object, using the specified `allocator` (e.g., the
    /// address of a `bslma::Allocator` object) to supply memory.  If
    /// `allocator == original.get_allocator()`, the contents of `original`
    /// are moved (in constant time) to the new map and no exceptions are
    /// thrown; otherwise, the elements of `original` are move-inserted (in
    /// linear time).  `original` is left in a valid but unspecified state.
    SortedVectorMap(bslmf::MovableRef<SortedVectorMap> original,
                    const allocator_type&              allocator);

    /// Destroy this object and each of its elements.
    ~SortedVectorMap();

    // MANIPULATORS

    /// Assign to this object the value and comparator of the specified
    /// `rhs` object, and return a reference providing modifiable access to
    /// this object.  If an exception is thrown, this object is unchanged.
    SortedVectorMap& operator=(const SortedVectorMap& rhs);

    /// Assign to this object the value and comparator of the specified
    /// `rhs` object, and return a reference providing modifiable access to
    /// this object.  If `get_allocator() == rhs.get_allocator()`, the
    /// contents of `rhs` are moved (in constant time) to this object;
    /// otherwise, they are move-inserted (in linear time).  `rhs` is left
    /// in a valid but unspecified state.  If an exception is thrown, this
    /// object is unchanged.
    SortedVectorMap& operator=(bslmf::MovableRef<SortedVectorMap> rhs);

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
    /// Assign to this object the value resulting from clearing this map and
    /// inserting each of the specified `values`, ignoring each element
    /// whose key is equivalent to that of an earlier element in the list,
    /// and return a reference providing modifiable access to this object.
    SortedVectorMap& operator=(bsl::initializer_list<value_type> values);
#endif

    /// Return a reference providing modifiable access to the mapped value
    /// associated with the specified `key` in this map, first inserting an
    /// element having `key` and a default-constructed `VALUE` (created
    /// using this map's allocator) if no element having an equivalent key
    /// is present.  In the second overload, `key` is left in a valid but
    /// unspecified state if an element is inserted.  This method requires
    /// that `VALUE` be default constructible.
    VALUE& operator[](const key_type& key);
    VALUE& operator[](bslmf::MovableRef<key_type> key);

    /// Return a reference providing modifiable access to the mapped value
    /// associated with the specified `key` in this map.  Throw
    /// `std::out_of_range` if no element having a key equivalent to `key`
    /// is present.
    VALUE& at(const key_type& key);

    /// Return an iterator providing modifiable access to the first element
    /// of this map, or `end()` if this map is empty.
    iterator begin() BSLS_KEYWORD_NOEXCEPT;

    /// Remove all elements from this map.  Note that the capacity is not
    /// changed.
    void clear() BSLS_KEYWORD_NOEXCEPT;

#if !BSLS_COMPILERFEATURES_SIMULATE_CPP11_FEATURES
    /// Create a `value_type` object from the specified `args` (and this
    /// map's allocator), and insert it into this map if an element having
    /// an equivalent key is not already present.  Return a pair whose
    /// `first` member is an iterator referring to the (possibly newly
    /// inserted) element having a key equivalent to that of the created
    /// object, and whose `second` member is `true` if a new element was
    /// inserted, and `false` otherwise.
    template <class... ARGS>
    bsl::pair<iterator, bool> emplace(ARGS&&... args);

    /// Create a `value_type` object from the specified `args` (and this
    /// map's allocator), and insert it into this map if an element having
    /// an equivalent key is not already present, using the specified `hint`
    /// as a suggestion of the insertion position.  Return an iterator
    /// referring to the (possibly newly inserted) element having a key
    /// equivalent to that of the created object.  The behavior is undefined
    /// unless `hint` is a valid iterator into this map.
    template <class... ARGS>
    iterator emplace_hint(const_iterator hint, ARGS&&... args);
#endif

    /// Return the past-the-end iterator providing modifiable access to this
    /// map.
    iterator end() BSLS_KEYWORD_NOEXCEPT;

    /// Return a pair of iterators providing modifiable access to the (zero
    /// or one) elements of this map having a key equivalent to the
    /// specified `key`.
    bsl::pair<iterator, iterator> equal_range(const key_type& key);

    /// Return a pair of iterators providing modifiable access to the (zero
    /// or one) elements of this map having a key equivalent to the
    /// specified `key`.  This overload participates in overload resolution
    /// only if `COMPARATOR` is transparent.
    ///
    /// Note: implemented inline due to Sun CC compilation error.
    template <class LOOKUP_KEY>
    typename bsl::enable_if<
        bslmf::IsTransparentPredicate<COMPARATOR, LOOKUP_KEY>::value,
        bsl::pair<iterator, iterator> >::type
    equal_range(const LOOKUP_KEY& key)
    {
        return d_impl.equal_range(key);
    }

    /// Remove from this map the element at the specified `position`, and
    /// return an iterator referring to the element immediately following
    /// the removed element, or `end()` if the removed element was the last.
    /// The behavior is undefined unless `position` is a valid
    /// dereferenceable iterator into this map.
    iterator erase(const_iterator position);
    iterator erase(iterator position);

    /// Remove from this map the element having a key equivalent to the
    /// specified `key`, if one exists, and return the number of elements
    /// removed (0 or 1).
    size_type erase(const key_type& key);

    /// Remove from this map the elements in the range specified by `first`
    /// and `last`, and return an iterator referring to the element that
    /// followed the last removed element.  The behavior is undefined unless
    /// `[first .. last)` is a valid range of iterators into this map.
    iterator erase(const_iterator first, const_iterator last);

    /// Return the underlying sorted vector of elements, leaving this map
    /// empty.  The returned vector uses the allocator of this map.
    container_type extract();

    /// Return an iterator providing modifiable access to the element of
    /// this map having a key equivalent to the specified `key`, or `end()`
    /// if no such element exists.
    iterator find(const key_type& key);

    /// Return an iterator providing modifiable access to the element of
    /// this map having a key equivalent to the specified `key`, or `end()`
    /// if no such element exists.  This overload participates in overload
    /// resolution only if `COMPARATOR` is transparent.
    ///
    /// Note: implemented inline due to Sun CC compilation error.
    template <class LOOKUP_KEY>
    typename bsl::enable_if<
        bslmf::IsTransparentPredicate<COMPARATOR, LOOKUP_KEY>::value,
        iterator>::type
    find(const LOOKUP_KEY& key)
    {
        return d_impl.find(key);
    }

    /// Insert the specified `value` into this map if an element having a
    /// key equivalent to that of `value` is not already present.  Return a
    /// pair whose `first` member is an iterator referring to the (possibly
    /// newly inserted) element having a key equivalent to that of `value`,
    /// and whose `second` member is `true` if a new element was inserted,
    /// and `false` otherwise.  In the second overload, `value` is left in a
    /// valid but unspecified state if it is inserted.
    bsl::pair<iterator, bool> insert(const value_type& value);
    bsl::pair<iterator, bool> insert(bslmf::MovableRef<value_type> value);

    /// Insert the specified `value` into this map if an element having a
    /// key equivalent to that of `value` is not already present, using the
    /// specified `hint` as a suggestion of the insertion position: if
    /// `value` belongs immediately before `hint`, no search is performed.
    /// Return an iterator referring to the (possibly newly inserted)
    /// element having a key equivalent to that of `value`.  In the second
    /// overload, `value` is left in a valid but unspecified state if it is
    /// inserted.  The behavior is undefined unless `hint` is a valid
    /// iterator into this map.
    iterator insert(const_iterator hint, const value_type& value);
    iterator insert(const_iterator                hint,
                    bslmf::MovableRef<value_type> value);

    /// Insert into this map the elements in the range specified by `first`
    /// and `last`, ignoring each element whose key is equivalent to that of
    /// an element already in this map or of an earlier element in the
    /// range.  The behavior is undefined unless `[first .. last)` is a
    /// valid range that does not refer to elements of this map.  Note that
    /// this operation takes `O[size() + N * log(N)]` time, where `N` is
    /// `distance(first, last)`.
    template <class INPUT_ITERATOR>
    void insert(INPUT_ITERATOR first, INPUT_ITERATOR last);

    /// Insert into this map the elements in the range specified by `first`
    /// and `last`, ignoring each element whose key is equivalent to that of
    /// an element already in this map.  The behavior is undefined unless
    /// `[first .. last)` is a valid range that does not refer to elements
    /// of this map, and whose keys are strictly increasing according to the
    /// comparator.
    template <class INPUT_ITERATOR>
    void insert(SortedUniqueTag, INPUT_ITERATOR first, INPUT_ITERATOR last);

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
    /// Insert into this map the specified `values`, ignoring each element
    /// whose key is equivalent to that of an element already in this map
    /// or of an earlier element in the list.
    void insert(bsl::initializer_list<value_type> values);
#endif

    /// If an element having a key equivalent to the specified `key` is
    /// present, assign the specified `obj` to its mapped value; otherwise,
    /// insert an element created from `key` and `obj` (and this map's
    /// allocator).  Return a pair whose `first` member is an iterator
    /// referring to the element having a key equivalent to `key`, and whose
    /// `second` member is `true` if a new element was inserted, and `false`
    /// if an existing mapped value was assigned.  In the second overload,
    /// `key` is left in a valid but unspecified state if an element is
    /// inserted.
    template <class OTHER_VALUE>
    bsl::pair<iterator, bool> insert_or_assign(
                         const key_type&                                key,
                         BSLS_COMPILERFEATURES_FORWARD_REF(OTHER_VALUE) obj);
    template <class OTHER_VALUE>
    bsl::pair<iterator, bool> insert_or_assign(
                         bslmf::MovableRef<key_type>                    key,
                         BSLS_COMPILERFEATURES_FORWARD_REF(OTHER_VALUE) obj);

    /// Return an iterator providing modifiable access to the first element
    /// of this map whose key is not ordered before the specified `key`, or
    /// `end()` if no such element exists.
    iterator lower_bound(const key_type& key);

    /// Return an iterator providing modifiable access to the first element
    /// of this map whose key is not ordered before the specified `key`, or
    /// `end()` if no such element exists.  This overload participates in
    /// overload resolution only if `COMPARATOR` is transparent.
    ///
    /// Note: implemented inline due to Sun CC compilation error.
    template <class LOOKUP_KEY>
    typename bsl::enable_if<
        bslmf::IsTransparentPredicate<COMPARATOR, LOOKUP_KEY>::value,
        iterator>::type
    lower_bound(const LOOKUP_KEY& key)
    {
        return d_impl.lower_bound(key);
    }

    /// Return a reverse iterator providing modifiable access to the last
    /// element of this map, or `rend()` if this map is empty.
    reverse_iterator rbegin() BSLS_KEYWORD_NOEXCEPT;

    /// Return the past-the-end reverse iterator providing modifiable access
    /// to this map.
    reverse_iterator rend() BSLS_KEYWORD_NOEXCEPT;

    /// Replace the contents of this map with the elements of the specified
    /// `container`.  The contents of `container` are moved (in constant
    /// time) to this map if `container.get_allocator() == get_allocator()`,
    /// and copied otherwise; `container` is left in a valid but unspecified
    /// state.  The behavior is undefined unless the keys of `container` are
    /// strictly increasing according to the comparator of this map.
    void replace(bslmf::MovableRef<container_type> container);

    /// Change the capacity of this map to at least the specified
    /// `numElements`.  If an exception is thrown, this map is unchanged.
    void reserve(size_type numElements);

    /// Reduce the capacity of this map to its size.  If an exception is
    /// thrown, this map is unchanged.
    void shrink_to_fit();

    /// Exchange the value and comparator of this object with those of the
    /// specified `other` object.  This method provides the no-throw
    /// exception-safety guarantee (if the comparator's swap does not
    /// throw).  The behavior is undefined unless
    /// `get_allocator() == other.get_allocator()`.
    void swap(SortedVectorMap& other);

#if !BSLS_COMPILERFEATURES_SIMULATE_CPP11_FEATURES
    /// If no element having a key equivalent to the specified `key` is
    /// present, insert an element whose key is a copy of `key` (in the
    /// second overload, moved from `key`) and whose mapped value is created
    /// from the specified `args` (and this map's allocator); otherwise,
    /// this method has no effect (in particular, no `VALUE` object is
    /// created and `key` is not moved from).  Return a pair whose `first`
    /// member is an iterator referring to the element having a key
    /// equivalent to `key`, and whose `second` member is `true` if a new
    /// element was inserted, and `false` otherwise.
    template <class... ARGS>
    bsl::pair<iterator, bool> try_emplace(const key_type& key,
                                          ARGS&&...       args);
    template <class... ARGS>
    bsl::pair<iterator, bool> try_emplace(bslmf::MovableRef<key_type> key,
                                          ARGS&&...                   args);
#endif

    /// Return an iterator providing modifiable access to the first element
    /// of this map whose key is ordered after the specified `key`, or
    /// `end()` if no such element exists.
    iterator upper_bound(const key_type& key);

    /// Return an iterator providing modifiable access to the first element
    /// of this map whose key is ordered after the specified `key`, or
    /// `end()` if no such element exists.  This overload participates in
    /// overload resolution only if `COMPARATOR` is transparent.
    ///
    /// Note: implemented inline due to Sun CC compilation error.
    template <class LOOKUP_KEY>
    typename bsl::enable_if<
        bslmf::IsTransparentPredicate<COMPARATOR, LOOKUP_KEY>::value,
        iterator>::type
    upper_bound(const LOOKUP_KEY& key)
    {
        return d_impl.upper_bound(key);
    }

    // ACCESSORS

    /// Return a reference providing non-modifiable access to the mapped
    /// value associated with the specified `key` in this map.  Throw
    /// `std::out_of_range` if no element having a key equivalent to `key`
    /// is present.
    const VALUE& at(const key_type& key) const;

    /// Return an iterator providing non-modifiable access to the first
    /// element of this map, or `end()` if this map is empty.
    const_iterator begin() const BSLS_KEYWORD_NOEXCEPT;

    /// Return the number of elements this map can hold without
    /// reallocating its underlying vector.
    size_type capacity() const BSLS_KEYWORD_NOEXCEPT;

    /// Return an iterator providing non-modifiable access to the first
    /// element of this map, or `end()` if this map is empty.
    const_iterator cbegin() const BSLS_KEYWORD_NOEXCEPT;

    /// Return the past-the-end iterator providing non-modifiable access to
    /// this map.
    const_iterator cend() const BSLS_KEYWORD_NOEXCEPT;

    /// Return `true` if this map contains an element having a key
    /// equivalent to the specified `key`, and `false` otherwise.
    bool contains(const key_type& key) const;

    /// Return `true` if this map contains an element having a key
    /// equivalent to the specified `key`, and `false` otherwise.  This
    /// overload participates in overload resolution only if `COMPARATOR`
    /// is transparent.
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

    /// Return the number of elements (0 or 1) having a key equivalent to
    /// the specified `key`.
    size_type count(const key_type& key) const;

    /// Return the number of elements (0 or 1) having a key equivalent to
    /// the specified `key`.  This overload participates in overload
    /// resolution only if `COMPARATOR` is transparent.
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
    /// last element of this map, or `rend()` if this map is empty.
    const_reverse_iterator crbegin() const BSLS_KEYWORD_NOEXCEPT;

    /// Return the past-the-end reverse iterator providing non-modifiable
    /// access to this map.
    const_reverse_iterator crend() const BSLS_KEYWORD_NOEXCEPT;

    /// Return `true` if this map contains no elements, and `false`
    /// otherwise.
    bool empty() const BSLS_KEYWORD_NOEXCEPT;

    /// Return the past-the-end iterator providing non-modifiable access to
    /// this map.
    const_iterator end() const BSLS_KEYWORD_NOEXCEPT;

    /// Return a pair of iterators providing non-modifiable access to the
    /// (zero or one) elements of this map having a key equivalent to the
    /// specified `key`.
    bsl::pair<const_iterator, const_iterator> equal_range(
                                                   const key_type& key) const;

    /// Return a pair of iterators providing non-modifiable access to the
    /// (zero or one) elements of this map having a key equivalent to the
    /// specified `key`.  This overload participates in overload resolution
    /// only if `COMPARATOR` is transparent.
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

    /// Return an iterator providing non-modifiable access to the element of
    /// this map having a key equivalent to the specified `key`, or `end()`
    /// if no such element exists.
    const_iterator find(const key_type& key) const;

    /// Return an iterator providing non-modifiable access to the element of
    /// this map having a key equivalent to the specified `key`, or `end()`
    /// if no such element exists.  This overload participates in overload
    /// resolution only if `COMPARATOR` is transparent.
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

    /// Return the allocator used by this map to supply memory.
    allocator_type get_allocator() const BSLS_KEYWORD_NOEXCEPT;

    /// Return a copy of the comparator used by this map to order keys.
    key_compare key_comp() const;

    /// Return an iterator providing non-modifiable access to the first
    /// element of this map whose key is not ordered before the specified
    /// `key`, or `end()` if no such element exists.
    const_iterator lower_bound(const key_type& key) const;

    /// Return an iterator providing non-modifiable access to the first
    /// element of this map whose key is not ordered before the specified
    /// `key`, or `end()` if no such element exists.  This overload
    /// participates in overload resolution only if `COMPARATOR` is
    /// transparent.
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

    /// Return the maximum possible number of elements in this map.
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
    /// last element of this map, or `rend()` if this map is empty.
    const_reverse_iterator rbegin() const BSLS_KEYWORD_NOEXCEPT;

    /// Return the past-the-end reverse iterator providing non-modifiable
    /// access to this map.
    const_reverse_iterator rend() const BSLS_KEYWORD_NOEXCEPT;

    /// Return a reference providing non-modifiable access to the underlying
    /// sorted vector of elements of this map.
    const container_type& sequence() const BSLS_KEYWORD_NOEXCEPT;

    /// Return the number of elements in this map.
    size_type size() const BSLS_KEYWORD_NOEXCEPT;

    /// Return an iterator providing non-modifiable access to the first
    /// element of this map whose key is ordered after the specified `key`,
    /// or `end()` if no such element exists.
    const_iterator upper_bound(const key_type& key) const;

    /// Return an iterator providing non-modifiable access to the first
    /// element of this map whose key is ordered after the specified `key`,
    /// or `end()` if no such element exists.  This overload participates in
    /// overload resolution only if `COMPARATOR` is transparent.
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

    /// Return a functor that orders `value_type` objects by key using the
    /// comparator of this map.
    value_compare value_comp() const;
};

// FREE OPERATORS

/// Return `true` if the specified `lhs` and `rhs` objects have the same
/// value, and `false` otherwise.  Two `SortedVectorMap` objects have the
/// same value if they have the same number of elements, and each element of
/// one compares equal (using `operator==` on both the key and the mapped
/// value) to the element at the corresponding position of the other.
template <class KEY, class VALUE, class COMPARATOR>
bool operator==(const SortedVectorMap<KEY, VALUE, COMPARATOR>& lhs,
                const SortedVectorMap<KEY, VALUE, COMPARATOR>& rhs);

/// Return `true` if the specified `lhs` and `rhs` objects do not have the
/// same value, and `false` otherwise.  Two `SortedVectorMap` objects do not
/// have the same value if they do not have the same number of elements, or
/// some element of one does not compare equal (using `operator==` on both
/// the key and the mapped value) to the element at the corresponding
/// position of the other.
template <class KEY, class VALUE, class COMPARATOR>
bool operator!=(const SortedVectorMap<KEY, VALUE, COMPARATOR>& lhs,
                const SortedVectorMap<KEY, VALUE, COMPARATOR>& rhs);

/// Write the value of the specified `map` to the specified output `stream`
/// in a single-line format, and return a reference to `stream`.  If
/// `stream` is not valid on entry, this operation has no effect.  Note that
/// this human-readable format is not fully specified and can change without
/// notice.  Also note that this method has the same behavior as
/// `map.print(stream, 0, -1)`.
template <class KEY, class VALUE, class COMPARATOR>
bsl::ostream& operator<<(bsl::ostream&                                  stream,
                         const SortedVectorMap<KEY, VALUE, COMPARATOR>& map);

// FREE FUNCTIONS

/// Exchange the values of the specified `a` and `b` objects.  If
/// `a.get_allocator() == b.get_allocator()`, this function provides the
/// no-throw exception-safety guarantee; otherwise, it provides the basic
/// guarantee, and each object retains its allocator.
template <class KEY, class VALUE, class COMPARATOR>
void swap(SortedVectorMap<KEY, VALUE, COMPARATOR>& a,
          SortedVectorMap<KEY, VALUE, COMPARATOR>& b);

// ============================================================================
//                             INLINE DEFINITIONS
// ============================================================================

                       // --------------------------------
                       // struct SortedVectorMap_EntryUtil
                       // --------------------------------

// CLASS METHODS
template <class KEY, class VALUE>
inline
const KEY& SortedVectorMap_EntryUtil<KEY, VALUE>::key(
                                            const bsl::pair<KEY, VALUE>& entry)
{
    return entry.first;
}

                    // ------------------------------------
                    // class SortedVectorMap::value_compare
                    // ------------------------------------

// CREATORS
template <class KEY, class VALUE, class COMPARATOR>
inline
SortedVectorMap<KEY, VALUE, COMPARATOR>::value_compare::value_compare(
                                                  const COMPARATOR& comparator)
: d_comparator(comparator)
{
}

// ACCESSORS
template <class KEY, class VALUE, class COMPARATOR>
inline
bool SortedVectorMap<KEY, VALUE, COMPARATOR>::value_compare::operator()(
                                                  const value_type& lhs,
                                                  const value_type& rhs) const
{
    return d_comparator(lhs.first, rhs.first);
}

                           // ---------------------
                           // class SortedVectorMap
                           // ---------------------

// PRIVATE MANIPULATORS
template <class KEY, class VALUE, class COMPARATOR>
template <class KEY_ARG, class VALUE_ARG>
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::iterator
SortedVectorMap<KEY, VALUE, COMPARATOR>::insertNew(
                         const_iterator                               position,
                         BSLS_COMPILERFEATURES_FORWARD_REF(KEY_ARG)   key,
                         BSLS_COMPILERFEATURES_FORWARD_REF(VALUE_ARG) value)
{
    // The new element is fully created before the map is modified, so that
    // `key` and `value` may refer to (parts of) elements of this map.

    bsls::ObjectBuffer<value_type> buffer;
    bslma::ConstructionUtil::construct(
                              buffer.address(),
                              get_allocator().mechanism(),
                              BSLS_COMPILERFEATURES_FORWARD(KEY_ARG, key),
                              BSLS_COMPILERFEATURES_FORWARD(VALUE_ARG, value));
    bslma::DestructorGuard<value_type> guard(buffer.address());

    return d_impl.insertAt(position, MoveUtil::move(buffer.object()));
}

// PRIVATE ACCESSORS
template <class KEY, class VALUE, class COMPARATOR>
inline
bool SortedVectorMap<KEY, VALUE, COMPARATOR>::isKeyAt(
                                                const_iterator  position,
                                                const KEY&      key) const
{
    return position != d_impl.end()
        && !d_impl.comparator()(key, position->first);
}

// CREATORS
template <class KEY, class VALUE, class COMPARATOR>
inline
SortedVectorMap<KEY, VALUE, COMPARATOR>::SortedVectorMap()
: d_impl(COMPARATOR(), allocator_type())
{
}

template <class KEY, class VALUE, class COMPARATOR>
inline
SortedVectorMap<KEY, VALUE, COMPARATOR>::SortedVectorMap(
                                              const allocator_type& allocator)
: d_impl(COMPARATOR(), allocator)
{
}

template <class KEY, class VALUE, class COMPARATOR>
inline
SortedVectorMap<KEY, VALUE, COMPARATOR>::SortedVectorMap(
                                              const COMPARATOR&     comparator,
                                              const allocator_type& allocator)
: d_impl(comparator, allocator)
{
}

template <class KEY, class VALUE, class COMPARATOR>
template <class INPUT_ITERATOR>
inline
SortedVectorMap<KEY, VALUE, COMPARATOR>::SortedVectorMap(
                                              INPUT_ITERATOR        first,
                                              INPUT_ITERATOR        last,
                                              const allocator_type& allocator)
: d_impl(COMPARATOR(), allocator)
{
    d_impl.insert(first, last);
}

template <class KEY, class VALUE, class COMPARATOR>
template <class INPUT_ITERATOR>
inline
SortedVectorMap<KEY, VALUE, COMPARATOR>::SortedVectorMap(
                                              INPUT_ITERATOR        first,
                                              INPUT_ITERATOR        last,
                                              const COMPARATOR&     comparator,
                                              const allocator_type& allocator)
: d_impl(comparator, allocator)
{
    d_impl.insert(first, last);
}

template <class KEY, class VALUE, class COMPARATOR>
template <class INPUT_ITERATOR>
inline
SortedVectorMap<KEY, VALUE, COMPARATOR>::SortedVectorMap(
                                              SortedUniqueTag       tag,
                                              INPUT_ITERATOR        first,
                                              INPUT_ITERATOR        last,
                                              const allocator_type& allocator)
: d_impl(COMPARATOR(), allocator)
{
    d_impl.insert(tag, first, last);
}

template <class KEY, class VALUE, class COMPARATOR>
template <class INPUT_ITERATOR>
inline
SortedVectorMap<KEY, VALUE, COMPARATOR>::SortedVectorMap(
                                              SortedUniqueTag       tag,
                                              INPUT_ITERATOR        first,
                                              INPUT_ITERATOR        last,
                                              const COMPARATOR&     comparator,
                                              const allocator_type& allocator)
: d_impl(comparator, allocator)
{
    d_impl.insert(tag, first, last);
}

template <class KEY, class VALUE, class COMPARATOR>
inline
SortedVectorMap<KEY, VALUE, COMPARATOR>::SortedVectorMap(
                                  SortedUniqueTag                   tag,
                                  bslmf::MovableRef<container_type> container,
                                  const allocator_type&             allocator)
: d_impl(tag, MoveUtil::move(container), COMPARATOR(), allocator)
{
}

template <class KEY, class VALUE, class COMPARATOR>
inline
SortedVectorMap<KEY, VALUE, COMPARATOR>::SortedVectorMap(
                                  SortedUniqueTag                   tag,
                                  bslmf::MovableRef<container_type> container,
                                  const COMPARATOR&                 comparator,
                                  const allocator_type&             allocator)
: d_impl(tag, MoveUtil::move(container), comparator, allocator)
{
}

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
template <class KEY, class VALUE, class COMPARATOR>
inline
SortedVectorMap<KEY, VALUE, COMPARATOR>::SortedVectorMap(
                                  bsl::initializer_list<value_type> values,
                                  const allocator_type&             allocator)
: d_impl(COMPARATOR(), allocator)
{
    d_impl.insert(values.begin(), values.end());
}

template <class KEY, class VALUE, class COMPARATOR>
inline
SortedVectorMap<KEY, VALUE, COMPARATOR>::SortedVectorMap(
                                  bsl::initializer_list<value_type> values,
                                  const COMPARATOR&                 comparator,
                                  const allocator_type&             allocator)
: d_impl(comparator, allocator)
{
    d_impl.insert(values.begin(), values.end());
}
#endif

template <class KEY, class VALUE, class COMPARATOR>
inline
SortedVectorMap<KEY, VALUE, COMPARATOR>::SortedVectorMap(
                                       const SortedVectorMap& original,
                                       const allocator_type&  allocator)
: d_impl(original.d_impl, allocator)
{
}

template <class KEY, class VALUE, class COMPARATOR>
inline
SortedVectorMap<KEY, VALUE, COMPARATOR>::SortedVectorMap(
         bslmf::MovableRef<SortedVectorMap> original) BSLS_KEYWORD_NOEXCEPT
: d_impl(MoveUtil::move(MoveUtil::access(original).d_impl))
{
}

template <class KEY, class VALUE, class COMPARATOR>
inline
SortedVectorMap<KEY, VALUE, COMPARATOR>::SortedVectorMap(
                                 bslmf::MovableRef<SortedVectorMap> original,
                                 const allocator_type&              allocator)
: d_impl(MoveUtil::move(MoveUtil::access(original).d_impl), allocator)
{
}

template <class KEY, class VALUE, class COMPARATOR>
inline
SortedVectorMap<KEY, VALUE, COMPARATOR>::~SortedVectorMap()
{
}

// MANIPULATORS
template <class KEY, class VALUE, class COMPARATOR>
inline
SortedVectorMap<KEY, VALUE, COMPARATOR>&
SortedVectorMap<KEY, VALUE, COMPARATOR>::operator=(const SortedVectorMap& rhs)
{
    d_impl = rhs.d_impl;
    return *this;
}

template <class KEY, class VALUE, class COMPARATOR>
inline
SortedVectorMap<KEY, VALUE, COMPARATOR>&
SortedVectorMap<KEY, VALUE, COMPARATOR>::operator=(
                                       bslmf::MovableRef<SortedVectorMap> rhs)
{
    d_impl = MoveUtil::move(MoveUtil::access(rhs).d_impl);
    return *this;
}

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
template <class KEY, class VALUE, class COMPARATOR>
inline
SortedVectorMap<KEY, VALUE, COMPARATOR>&
SortedVectorMap<KEY, VALUE, COMPARATOR>::operator=(
                                      bsl::initializer_list<value_type> values)
{
    SortedVectorMap tmp(values, key_comp(), get_allocator());
    swap(tmp);
    return *this;
}
#endif

template <class KEY, class VALUE, class COMPARATOR>
VALUE& SortedVectorMap<KEY, VALUE, COMPARATOR>::operator[](
                                                           const key_type& key)
{
    iterator it = d_impl.lower_bound(key);

    if (isKeyAt(it, key)) {
        return it->second;                                            // RETURN
    }

    bsls::ObjectBuffer<VALUE> value;
    bslma::ConstructionUtil::construct(value.address(),
                                       get_allocator().mechanism());
    bslma::DestructorGuard<VALUE> guard(value.address());

    return insertNew(it, key, MoveUtil::move(value.object()))->second;
}

template <class KEY, class VALUE, class COMPARATOR>
VALUE& SortedVectorMap<KEY, VALUE, COMPARATOR>::operator[](
                                               bslmf::MovableRef<key_type> key)
{
    key_type& lvalue = key;
    iterator  it     = d_impl.lower_bound(lvalue);

    if (isKeyAt(it, lvalue)) {
        return it->second;                                            // RETURN
    }

    bsls::ObjectBuffer<VALUE> value;
    bslma::ConstructionUtil::construct(value.address(),
                                       get_allocator().mechanism());
    bslma::DestructorGuard<VALUE> guard(value.address());

    return insertNew(it,
                     MoveUtil::move(lvalue),
                     MoveUtil::move(value.object()))->second;
}

template <class KEY, class VALUE, class COMPARATOR>
VALUE& SortedVectorMap<KEY, VALUE, COMPARATOR>::at(const key_type& key)
{
    iterator it = d_impl.find(key);

    if (it == d_impl.end()) {
        bslstl::StdExceptUtil::throwOutOfRange(
                            "bdlc::SortedVectorMap<...>::at(key_type): "
                            "invalid key value");
    }
    return it->second;
}

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::iterator
SortedVectorMap<KEY, VALUE, COMPARATOR>::begin() BSLS_KEYWORD_NOEXCEPT
{
    return d_impl.begin();
}

template <class KEY, class VALUE, class COMPARATOR>
inline
void SortedVectorMap<KEY, VALUE, COMPARATOR>::clear() BSLS_KEYWORD_NOEXCEPT
{
    d_impl.clear();
}

#if !BSLS_COMPILERFEATURES_SIMULATE_CPP11_FEATURES
template <class KEY, class VALUE, class COMPARATOR>
template <class... ARGS>
inline
bsl::pair<typename SortedVectorMap<KEY, VALUE, COMPARATOR>::iterator, bool>
SortedVectorMap<KEY, VALUE, COMPARATOR>::emplace(ARGS&&... args)
{
    return d_impl.emplace(BSLS_COMPILERFEATURES_FORWARD(ARGS, args)...);
}

template <class KEY, class VALUE, class COMPARATOR>
template <class... ARGS>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::iterator
SortedVectorMap<KEY, VALUE, COMPARATOR>::emplace_hint(const_iterator hint,
                                                      ARGS&&...      args)
{
    return d_impl.emplace_hint(hint,
                               BSLS_COMPILERFEATURES_FORWARD(ARGS, args)...);
}
#endif

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::iterator
SortedVectorMap<KEY, VALUE, COMPARATOR>::end() BSLS_KEYWORD_NOEXCEPT
{
    return d_impl.end();
}

template <class KEY, class VALUE, class COMPARATOR>
inline
bsl::pair<typename SortedVectorMap<KEY, VALUE, COMPARATOR>::iterator,
          typename SortedVectorMap<KEY, VALUE, COMPARATOR>::iterator>
SortedVectorMap<KEY, VALUE, COMPARATOR>::equal_range(const key_type& key)
{
    return d_impl.equal_range(key);
}

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::iterator
SortedVectorMap<KEY, VALUE, COMPARATOR>::erase(const_iterator position)
{
    return d_impl.erase(position);
}

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::iterator
SortedVectorMap<KEY, VALUE, COMPARATOR>::erase(iterator position)
{
    return d_impl.erase(const_iterator(position));
}

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::size_type
SortedVectorMap<KEY, VALUE, COMPARATOR>::erase(const key_type& key)
{
    return d_impl.eraseKey(key);
}

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::iterator
SortedVectorMap<KEY, VALUE, COMPARATOR>::erase(const_iterator first,
                                               const_iterator last)
{
    return d_impl.erase(first, last);
}

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::container_type
SortedVectorMap<KEY, VALUE, COMPARATOR>::extract()
{
    return d_impl.extract();
}

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::iterator
SortedVectorMap<KEY, VALUE, COMPARATOR>::find(const key_type& key)
{
    return d_impl.find(key);
}

template <class KEY, class VALUE, class COMPARATOR>
inline
bsl::pair<typename SortedVectorMap<KEY, VALUE, COMPARATOR>::iterator, bool>
SortedVectorMap<KEY, VALUE, COMPARATOR>::insert(const value_type& value)
{
    return d_impl.insert(value);
}

template <class KEY, class VALUE, class COMPARATOR>
inline
bsl::pair<typename SortedVectorMap<KEY, VALUE, COMPARATOR>::iterator, bool>
SortedVectorMap<KEY, VALUE, COMPARATOR>::insert(
                                           bslmf::MovableRef<value_type> value)
{
    return d_impl.insert(MoveUtil::move(MoveUtil::access(value)));
}

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::iterator
SortedVectorMap<KEY, VALUE, COMPARATOR>::insert(const_iterator    hint,
                                                const value_type& value)
{
    return d_impl.insert(hint, value);
}

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::iterator
SortedVectorMap<KEY, VALUE, COMPARATOR>::insert(
                                           const_iterator                hint,
                                           bslmf::MovableRef<value_type> value)
{
    return d_impl.insert(hint, MoveUtil::move(MoveUtil::access(value)));
}

template <class KEY, class VALUE, class COMPARATOR>
template <class INPUT_ITERATOR>
inline
void SortedVectorMap<KEY, VALUE, COMPARATOR>::insert(INPUT_ITERATOR first,
                                                     INPUT_ITERATOR last)
{
    d_impl.insert(first, last);
}

template <class KEY, class VALUE, class COMPARATOR>
template <class INPUT_ITERATOR>
inline
void SortedVectorMap<KEY, VALUE, COMPARATOR>::insert(SortedUniqueTag tag,
                                                     INPUT_ITERATOR  first,
                                                     INPUT_ITERATOR  last)
{
    d_impl.insert(tag, first, last);
}

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
template <class KEY, class VALUE, class COMPARATOR>
inline
void SortedVectorMap<KEY, VALUE, COMPARATOR>::insert(
                                      bsl::initializer_list<value_type> values)
{
    d_impl.insert(values.begin(), values.end());
}
#endif

template <class KEY, class VALUE, class COMPARATOR>
template <class OTHER_VALUE>
bsl::pair<typename SortedVectorMap<KEY, VALUE, COMPARATOR>::iterator, bool>
SortedVectorMap<KEY, VALUE, COMPARATOR>::insert_or_assign(
                          const key_type&                                key,
                          BSLS_COMPILERFEATURES_FORWARD_REF(OTHER_VALUE) obj)
{
    iterator it = d_impl.lower_bound(key);

    if (isKeyAt(it, key)) {
        it->second = BSLS_COMPILERFEATURES_FORWARD(OTHER_VALUE, obj);
        return bsl::pair<iterator, bool>(it, false);                  // RETURN
    }
    return bsl::pair<iterator, bool>(
                    insertNew(it,
                              key,
                              BSLS_COMPILERFEATURES_FORWARD(OTHER_VALUE, obj)),
                    true);
}

template <class KEY, class VALUE, class COMPARATOR>
template <class OTHER_VALUE>
bsl::pair<typename SortedVectorMap<KEY, VALUE, COMPARATOR>::iterator, bool>
SortedVectorMap<KEY, VALUE, COMPARATOR>::insert_or_assign(
                          bslmf::MovableRef<key_type>                    key,
                          BSLS_COMPILERFEATURES_FORWARD_REF(OTHER_VALUE) obj)
{
    key_type& lvalue = key;
    iterator  it     = d_impl.lower_bound(lvalue);

    if (isKeyAt(it, lvalue)) {
        it->second = BSLS_COMPILERFEATURES_FORWARD(OTHER_VALUE, obj);
        return bsl::pair<iterator, bool>(it, false);                  // RETURN
    }
    return bsl::pair<iterator, bool>(
                    insertNew(it,
                              MoveUtil::move(lvalue),
                              BSLS_COMPILERFEATURES_FORWARD(OTHER_VALUE, obj)),
                    true);
}

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::iterator
SortedVectorMap<KEY, VALUE, COMPARATOR>::lower_bound(const key_type& key)
{
    return d_impl.lower_bound(key);
}

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::reverse_iterator
SortedVectorMap<KEY, VALUE, COMPARATOR>::rbegin() BSLS_KEYWORD_NOEXCEPT
{
    return reverse_iterator(end());
}

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::reverse_iterator
SortedVectorMap<KEY, VALUE, COMPARATOR>::rend() BSLS_KEYWORD_NOEXCEPT
{
    return reverse_iterator(begin());
}

template <class KEY, class VALUE, class COMPARATOR>
inline
void SortedVectorMap<KEY, VALUE, COMPARATOR>::replace(
                                   bslmf::MovableRef<container_type> container)
{
    d_impl.replace(MoveUtil::move(MoveUtil::access(container)));
}

template <class KEY, class VALUE, class COMPARATOR>
inline
void SortedVectorMap<KEY, VALUE, COMPARATOR>::reserve(size_type numElements)
{
    d_impl.reserve(numElements);
}

template <class KEY, class VALUE, class COMPARATOR>
inline
void SortedVectorMap<KEY, VALUE, COMPARATOR>::shrink_to_fit()
{
    d_impl.shrink_to_fit();
}

template <class KEY, class VALUE, class COMPARATOR>
inline
void SortedVectorMap<KEY, VALUE, COMPARATOR>::swap(SortedVectorMap& other)
{
    BSLS_ASSERT_SAFE(get_allocator() == other.get_allocator());

    d_impl.swap(other.d_impl);
}

#if !BSLS_COMPILERFEATURES_SIMULATE_CPP11_FEATURES
template <class KEY, class VALUE, class COMPARATOR>
template <class... ARGS>
bsl::pair<typename SortedVectorMap<KEY, VALUE, COMPARATOR>::iterator, bool>
SortedVectorMap<KEY, VALUE, COMPARATOR>::try_emplace(const key_type& key,
                                                     ARGS&&...       args)
{
    iterator it = d_impl.lower_bound(key);

    if (isKeyAt(it, key)) {
        return bsl::pair<iterator, bool>(it, false);                  // RETURN
    }

    bsls::ObjectBuffer<VALUE> value;
    bslma::ConstructionUtil::construct(
                                 value.address(),
                                 get_allocator().mechanism(),
                                 BSLS_COMPILERFEATURES_FORWARD(ARGS, args)...);
    bslma::DestructorGuard<VALUE> guard(value.address());

    return bsl::pair<iterator, bool>(
                          insertNew(it, key, MoveUtil::move(value.object())),
                          true);
}

template <class KEY, class VALUE, class COMPARATOR>
template <class... ARGS>
bsl::pair<typename SortedVectorMap<KEY, VALUE, COMPARATOR>::iterator, bool>
SortedVectorMap<KEY, VALUE, COMPARATOR>::try_emplace(
                                       bslmf::MovableRef<key_type> key,
                                       ARGS&&...                   args)
{
    key_type& lvalue = key;
    iterator  it     = d_impl.lower_bound(lvalue);

    if (isKeyAt(it, lvalue)) {
        return bsl::pair<iterator, bool>(it, false);                  // RETURN
    }

    bsls::ObjectBuffer<VALUE> value;
    bslma::ConstructionUtil::construct(
                                 value.address(),
                                 get_allocator().mechanism(),
                                 BSLS_COMPILERFEATURES_FORWARD(ARGS, args)...);
    bslma::DestructorGuard<VALUE> guard(value.address());

    return bsl::pair<iterator, bool>(insertNew(it,
                                               MoveUtil::move(lvalue),
                                               MoveUtil::move(value.object())),
                                     true);
}
#endif

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::iterator
SortedVectorMap<KEY, VALUE, COMPARATOR>::upper_bound(const key_type& key)
{
    return d_impl.upper_bound(key);
}

// ACCESSORS
template <class KEY, class VALUE, class COMPARATOR>
const VALUE& SortedVectorMap<KEY, VALUE, COMPARATOR>::at(
                                                     const key_type& key) const
{
    const_iterator it = d_impl.find(key);

    if (it == d_impl.end()) {
        bslstl::StdExceptUtil::throwOutOfRange(
                            "bdlc::SortedVectorMap<...>::at(key_type): "
                            "invalid key value");
    }
    return it->second;
}

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::const_iterator
SortedVectorMap<KEY, VALUE, COMPARATOR>::begin() const BSLS_KEYWORD_NOEXCEPT
{
    return d_impl.begin();
}

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::size_type
SortedVectorMap<KEY, VALUE, COMPARATOR>::capacity() const BSLS_KEYWORD_NOEXCEPT
{
    return d_impl.capacity();
}

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::const_iterator
SortedVectorMap<KEY, VALUE, COMPARATOR>::cbegin() const BSLS_KEYWORD_NOEXCEPT
{
    return d_impl.begin();
}

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::const_iterator
SortedVectorMap<KEY, VALUE, COMPARATOR>::cend() const BSLS_KEYWORD_NOEXCEPT
{
    return d_impl.end();
}

template <class KEY, class VALUE, class COMPARATOR>
inline
bool SortedVectorMap<KEY, VALUE, COMPARATOR>::contains(
                                                     const key_type& key) const
{
    return d_impl.contains(key);
}

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::size_type
SortedVectorMap<KEY, VALUE, COMPARATOR>::count(const key_type& key) const
{
    return d_impl.count(key);
}

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::const_reverse_iterator
SortedVectorMap<KEY, VALUE, COMPARATOR>::crbegin() const BSLS_KEYWORD_NOEXCEPT
{
    return const_reverse_iterator(end());
}

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::const_reverse_iterator
SortedVectorMap<KEY, VALUE, COMPARATOR>::crend() const BSLS_KEYWORD_NOEXCEPT
{
    return const_reverse_iterator(begin());
}

template <class KEY, class VALUE, class COMPARATOR>
inline
bool SortedVectorMap<KEY, VALUE, COMPARATOR>::empty() const
                                                          BSLS_KEYWORD_NOEXCEPT
{
    return d_impl.empty();
}

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::const_iterator
SortedVectorMap<KEY, VALUE, COMPARATOR>::end() const BSLS_KEYWORD_NOEXCEPT
{
    return d_impl.end();
}

template <class KEY, class VALUE, class COMPARATOR>
inline
bsl::pair<typename SortedVectorMap<KEY, VALUE, COMPARATOR>::const_iterator,
          typename SortedVectorMap<KEY, VALUE, COMPARATOR>::const_iterator>
SortedVectorMap<KEY, VALUE, COMPARATOR>::equal_range(
                                                     const key_type& key) const
{
    return d_impl.equal_range(key);
}

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::const_iterator
SortedVectorMap<KEY, VALUE, COMPARATOR>::find(const key_type& key) const
{
    return d_impl.find(key);
}

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::allocator_type
SortedVectorMap<KEY, VALUE, COMPARATOR>::get_allocator() const
                                                          BSLS_KEYWORD_NOEXCEPT
{
    return d_impl.get_allocator();
}

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::key_compare
SortedVectorMap<KEY, VALUE, COMPARATOR>::key_comp() const
{
    return d_impl.comparator();
}

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::const_iterator
SortedVectorMap<KEY, VALUE, COMPARATOR>::lower_bound(
                                                     const key_type& key) const
{
    return d_impl.lower_bound(key);
}

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::size_type
SortedVectorMap<KEY, VALUE, COMPARATOR>::max_size() const BSLS_KEYWORD_NOEXCEPT
{
    return d_impl.max_size();
}

template <class KEY, class VALUE, class COMPARATOR>
bsl::ostream& SortedVectorMap<KEY, VALUE, COMPARATOR>::print(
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

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::const_reverse_iterator
SortedVectorMap<KEY, VALUE, COMPARATOR>::rbegin() const BSLS_KEYWORD_NOEXCEPT
{
    return const_reverse_iterator(end());
}

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::const_reverse_iterator
SortedVectorMap<KEY, VALUE, COMPARATOR>::rend() const BSLS_KEYWORD_NOEXCEPT
{
    return const_reverse_iterator(begin());
}

template <class KEY, class VALUE, class COMPARATOR>
inline
const typename SortedVectorMap<KEY, VALUE, COMPARATOR>::container_type&
SortedVectorMap<KEY, VALUE, COMPARATOR>::sequence() const BSLS_KEYWORD_NOEXCEPT
{
    return d_impl.container();
}

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::size_type
SortedVectorMap<KEY, VALUE, COMPARATOR>::size() const BSLS_KEYWORD_NOEXCEPT
{
    return d_impl.size();
}

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::const_iterator
SortedVectorMap<KEY, VALUE, COMPARATOR>::upper_bound(
                                                     const key_type& key) const
{
    return d_impl.upper_bound(key);
}

template <class KEY, class VALUE, class COMPARATOR>
inline
typename SortedVectorMap<KEY, VALUE, COMPARATOR>::value_compare
SortedVectorMap<KEY, VALUE, COMPARATOR>::value_comp() const
{
    return value_compare(d_impl.comparator());
}

}  // close package namespace

// FREE OPERATORS
template <class KEY, class VALUE, class COMPARATOR>
inline
bool bdlc::operator==(const SortedVectorMap<KEY, VALUE, COMPARATOR>& lhs,
                      const SortedVectorMap<KEY, VALUE, COMPARATOR>& rhs)
{
    return lhs.d_impl == rhs.d_impl;
}

template <class KEY, class VALUE, class COMPARATOR>
inline
bool bdlc::operator!=(const SortedVectorMap<KEY, VALUE, COMPARATOR>& lhs,
                      const SortedVectorMap<KEY, VALUE, COMPARATOR>& rhs)
{
    return lhs.d_impl != rhs.d_impl;
}

template <class KEY, class VALUE, class COMPARATOR>
inline
bsl::ostream& bdlc::operator<<(
                        bsl::ostream&                                  stream,
                        const SortedVectorMap<KEY, VALUE, COMPARATOR>& map)
{
    return map.print(stream, 0, -1);
}

// FREE FUNCTIONS
template <class KEY, class VALUE, class COMPARATOR>
inline
void bdlc::swap(SortedVectorMap<KEY, VALUE, COMPARATOR>& a,
                SortedVectorMap<KEY, VALUE, COMPARATOR>& b)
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
