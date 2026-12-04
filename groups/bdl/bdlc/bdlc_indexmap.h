// bdlc_indexmap.h                                                    -*-C++-*-
#ifndef INCLUDED_BDLC_INDEXMAP
#define INCLUDED_BDLC_INDEXMAP

#include <bsls_ident.h>
BSLS_IDENT("$Id: $")

//@PURPOSE: Provide an insertion-ordered hash map with positional access.
//
//@CLASSES:
//   bdlc::IndexMap: insertion-ordered hash map with positional access
//
//@SEE_ALSO: bdlc_indexset, bdlc_flathashmap
//
//@DESCRIPTION: This component defines a single class template,
// `bdlc::IndexMap`, that implements a hash map whose elements are kept in a
// dense, contiguous sequence in *insertion order*, and that supports access to
// elements by their position (index) in that sequence as well as by key.
// The semantics follow those of the Rust `indexmap` crate.
//
// Elements are stored in a contiguous array, so iteration is a linear scan in
// insertion order, and the element at a given position is accessed in
// constant time (`nth`, or `begin()[index]`).  A separate open-addressed hash
// table stores, for each key, the position of its element in the array, so
// lookup by key (`find`, `contains`, `getIndexOf`, `operator[]`) takes
// constant time on average.
//
// An instantiation of `bdlc::IndexMap` is an allocator-aware, value-semantic
// type whose salient attributes are its size and the *sequence* of key-value
// pairs it contains, in order.  Two maps holding the same key-value pairs in a
// different order do *not* have the same value.  (Note that this differs from
// the Rust `indexmap` crate, whose equality comparison ignores order; since
// order is observable through positional access, it is salient here.)  The
// hash and equality functors and the allocator are not salient attributes.
// When comparing two `bdlc::IndexMap` objects for equality, the elements are
// compared using `operator==` on `KEY` and `VALUE`.
//
// A map holds at most 2^32 - 1 (4,294,967,295) elements, because its hash
// table stores element positions as 32-bit integers.  Inserting an element
// into a full map, or calling `reserve` with a larger number, throws
// `bsl::length_error`.
//
///Removing Elements
///-----------------
// Two kinds of removal are provided:
//
// * `swapRemove` (and `swapRemoveIndex`) removes an element in constant time
//   by moving the *last* element of the map into the position of the removed
//   element.  This changes the position of the last element.
// * `shiftRemove` (and `shiftRemoveIndex`) removes an element and shifts all
//   following elements down by one position, preserving their relative
//   order.  This takes time linear in the size of the map.
//
// The standard `erase` methods behave like `shiftRemove`, so that the order of
// the elements is never changed silently; note that they therefore take
// linear time.
//
///Requirements on `KEY`, `VALUE`, `HASH`, and `EQUAL`
///---------------------------------------------------
// The template parameter type `KEY` must be copy constructible: the key of an
// element is `const`, so relocating an element within the contiguous array
// (on growth, removal, or reordering) copies its key.  The template parameter
// type `VALUE` must be copy or move constructible, and may be a move-only
// type when compiling for C++11 or later (in C++03, `value_type` is treated
// as copy constructible, so `VALUE` must be copy constructible).  `VALUE`
// must be default constructible to use `operator[]`.
// `KEY` must provide `operator<` to use `sortKeys`.  The template parameter
// types `HASH` and `EQUAL` must be default and copy constructible function
// objects.
//
// `HASH` must support a function-call operator compatible with the following
// statements for an object `key` of type `KEY`:
// ```
// HASH        hash;
// bsl::size_t result = hash(key);
// ```
//
// `EQUAL` must support a function-call operator compatible with the
// following statements for objects `key1` and `key2` of type `KEY`:
// ```
// EQUAL equal;
// bool  result = equal(key1, key2);
// ```
// where the definition of the called function defines an equivalence
// relationship on keys that is both reflexive and transitive.  If `EQUAL`
// determines that two keys are equal, `HASH` must produce the same hash value
// for each.
//
///Iterator, Pointer, and Reference Invalidation
///---------------------------------------------
// Iterators are pointers into the contiguous element array.  Any operation
// that increases the size of the map beyond `capacity()`, and `reserve` and
// `reset`, invalidates all iterators, pointers, and references.  An operation
// that removes or reorders elements invalidates iterators, pointers, and
// references to the removed elements and to all elements whose position
// changes (for `shiftRemove` and `erase`, all elements after the first
// removed element; for `swapRemove`, the last element; for `swapIndices`, the
// two swapped elements; for `sortBy` and `sortKeys`, all elements).
//
///Exception Safety
///----------------
// A `bdlc::IndexMap` is exception neutral.  Insertion methods, `reserve`, and
// copy assignment provide the strong exception guarantee.  Methods that
// relocate elements (`erase`, `shiftRemove`, `swapRemove`, `swapIndices`,
// `sortBy`, and `sortKeys`) do not throw if the move constructor of
// `value_type` does not throw, which is the case when `value_type` is bitwise
// movable, except that `sortBy` and `sortKeys` allocate a temporary array of
// `size()` positions and leave the map unchanged if that allocation fails;
// otherwise they provide the basic guarantee (see
// {`bsldoc_glossary`|Basic Guarantee}): if a move constructor throws, the
// elements following the position being filled are removed.
//
///Interface Differences with `bsl::unordered_map`
///-----------------------------------------------
// `bdlc::IndexMap` has no bucket interface and no hint-taking insertion
// methods.  Its iterators are random-access (raw pointers), and iteration
// follows insertion order.  The `emplace` and `try_emplace` methods and
// heterogeneous (transparent) lookup are not provided.  Allocator use follows
// the `bsl::allocator` model (see `bslma_bslallocator`), and the allocator is
// never propagated on assignment or swap.
//
///Performance
///-----------
// `bdlc::IndexMap` is meant for maps that need insertion order or access by
// position as well as lookup by key, where it replaces the usual
// combination of a `bsl::vector` of pairs and a `bsl::unordered_map` from
// key to position: each key is stored once, there is no per-element
// allocation, and removing an element (`swapRemove`) needs no second
// lookup to fix up the moved element.  Iteration is a scan of a contiguous
// array.  The price is one more indirection on lookup (index table, then
// element array), so a *successful* lookup in a large map is slower than in
// `bsl::unordered_map`, notably with keys, such as long strings, that must be
// dereferenced to compare.  When only lookup by key matters, prefer
// `bdlc::FlatHashMap` or `bsl::unordered_map`.
//
// The test driver's case -1 measures the map against `bsl::unordered_map`,
// `bdlc::LinkedHashMap`, and the `bsl::vector` + `bsl::unordered_map`
// combination, with `bsls::Types::Uint64` and 20-character
// `bsl::string` keys and `Uint64` values, using random keys and lookups at
// random.  On an ARM64 machine (Qualcomm, 12 cores, Linux under WSL2, gcc
// 13.3 with `-O2`) the results, in nanoseconds per operation, were:
// ```
//               Uint64 keys              string keys
// n = 100,000   Index unord Linked vecum  Index unord Linked vecum
// ------------  ----- ----- ------ -----  ----- ----- ------ -----
// insert           26   129     54   137     50   244     93   291
// find hit        9.0   9.4    8.3   9.6    100    71     86   335
// find miss        23    17     17    18     46    75     53    62
// nth             0.8     -      -   0.9    1.5     -      -   1.7
// iterate        0.46   7.9    1.7  0.46   0.72    12    2.9  0.76
// swapRemove       37   118     53   122     64   212     95   278
// bytes/elem       38    54     59    75     90    94     99   168
//
// n = 1,000,000 Index unord Linked vecum  Index unord Linked vecum
// ------------  ----- ----- ------ -----  ----- ----- ------ -----
// insert           58   243    175   348    140   497    264   522
// find hit         44    25     26    29    358   149    231   507
// find miss        13    41     36    38     37   174    120   117
// nth             3.8     -      -   4.2    4.8     -      -   5.0
// iterate        0.47    64    1.6  0.45    1.2    88    4.6   1.3
// swapRemove       77   273    104   316    119   321    173   431
// bytes/elem       36    50     56    67     78    90     96   149
// ```
// ("unord" is `bsl::unordered_map`, "Linked" is `bdlc::LinkedHashMap`, and
// "vecum" is the vector + unordered map combination; "nth" is access by a
// random position, and for "unord" and "Linked", "swapRemove" is `erase`.)
// Compared with the vector + unordered map combination, `bdlc::IndexMap` is 3
// to 6 times faster to build and to remove from, has the same positional
// access and iteration speed, has faster failed lookups in large maps and
// faster lookups of string keys, and uses about half the memory; its
// successful lookups of `Uint64` keys are slower in a map of 1,000,000
// elements.
//
///Usage
///-----
// In this section we show intended use of this component.
//
///Example 1: Counting Words in Order of First Appearance
/// - - - - - - - - - - - - - - - - - - - - - - - - - - -
// Suppose we want to count the occurrences of each word in a text, and to
// report the counts in the order in which the words first appear.
//
// First, we define the type of the map and the input text:
// ```
// typedef bdlc::IndexMap<bsl::string, int> WordCounts;
//
// const char *const text[] = {
//     "the", "quick", "brown", "fox", "jumps", "over", "the", "lazy", "dog",
//     "the", "fox"
// };
// const bsl::size_t numWords = sizeof text / sizeof *text;
// ```
// Then, we create a map and count each word using `operator[]`, which inserts
// a value-initialized count the first time a word is seen:
// ```
// bslma::TestAllocator oa("object", veryVeryVeryVerbose);
//
// WordCounts counts(&oa);
//
// for (bsl::size_t i = 0; i < numWords; ++i) {
//     ++counts[text[i]];
// }
//
// assert(8 == counts.size());
// ```
// Next, we observe that the elements are kept in order of first appearance,
// and can be accessed either by key or by position:
// ```
// assert("the"   == counts.nth(0)->first);
// assert(3       == counts.nth(0)->second);
// assert("quick" == counts.nth(1)->first);
// assert("dog"   == counts.nth(7)->first);
// assert(3       == counts.getIndexOf("fox"));
// assert(2       == counts["fox"]);
// ```
// Then, we remove "quick" with `shiftRemove`, which preserves the order of
// the remaining words:
// ```
// assert(1       == counts.shiftRemove("quick"));
// assert("brown" == counts.nth(1)->first);
// assert(2       == counts.getIndexOf("fox"));
// ```
// Next, we remove "the" with `swapRemove`, which runs in constant time by
// moving the last word, "dog", into the vacated position:
// ```
// assert(1     == counts.swapRemove("the"));
// assert("dog" == counts.nth(0)->first);
// assert(6     == counts.size());
// ```
// Finally, we sort the words alphabetically, and print them:
// ```
// counts.sortKeys();
//
// assert("brown" == counts.front().first);
// assert("over"  == counts.back().first);
//
// if (verbose) {
//     for (WordCounts::const_iterator it  = counts.begin();
//                                     it != counts.end();
//                                     ++it) {
//         bsl::cout << it->first << ": " << it->second << bsl::endl;
//     }
// }
// ```
// Standard output shows:
// ```
// brown: 1
// dog: 1
// fox: 2
// jumps: 1
// lazy: 1
// over: 1
// ```

#include <bdlscm_version.h>

#include <bdlc_indexmap_table.h>

#include <bslalg_hasstliterators.h>

#include <bslh_fibonaccibadhashwrapper.h>

#include <bslim_printer.h>

#include <bslma_bslallocator.h>
#include <bslma_constructionutil.h>
#include <bslma_destructorguard.h>
#include <bslma_destructorproctor.h>
#include <bslma_usesbslmaallocator.h>

#include <bslmf_movableref.h>
#include <bslmf_nestedtraitdeclaration.h>
#include <bslmf_util.h>    // 'forward(V)'

#include <bsls_assert.h>
#include <bsls_compilerfeatures.h>
#include <bsls_objectbuffer.h>
#include <bsls_util.h>     // 'forward<T>(V)'

#include <bslstl_equalto.h>
#include <bslstl_hash.h>
#include <bslstl_stdexceptutil.h>

#include <bsl_algorithm.h>
#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
#include <bsl_initializer_list.h>
#endif
#include <bsl_cstddef.h>
#include <bsl_ostream.h>
#include <bsl_utility.h>

namespace BloombergLP {
namespace bdlc {

// FORWARD DECLARATIONS
template <class KEY,
          class VALUE,
          class HASH  = bslh::FibonacciBadHashWrapper<bsl::hash<KEY> >,
          class EQUAL = bsl::equal_to<KEY> >
class IndexMap;

template <class KEY, class VALUE, class HASH, class EQUAL>
bool operator==(const IndexMap<KEY, VALUE, HASH, EQUAL>& lhs,
                const IndexMap<KEY, VALUE, HASH, EQUAL>& rhs);

template <class KEY, class VALUE, class HASH, class EQUAL>
bool operator!=(const IndexMap<KEY, VALUE, HASH, EQUAL>& lhs,
                const IndexMap<KEY, VALUE, HASH, EQUAL>& rhs);

template <class KEY, class VALUE, class HASH, class EQUAL>
void swap(IndexMap<KEY, VALUE, HASH, EQUAL>& a,
          IndexMap<KEY, VALUE, HASH, EQUAL>& b);

                         // =========================
                         // struct IndexMap_EntryUtil
                         // =========================

/// This utility provides the method used by `IndexMap_Table` to extract the
/// key from an entry of type `bsl::pair<const KEY, VALUE>`.
template <class KEY, class VALUE>
struct IndexMap_EntryUtil {

    // CLASS METHODS

    /// Return the key of the specified `entry`.
    static const KEY& key(const bsl::pair<const KEY, VALUE>& entry);
};

                               // ==============
                               // class IndexMap
                               // ==============

/// This class template implements a value-semantic container holding a
/// sequence, in insertion order, of key-value pairs having unique keys of
/// (template parameter) type `KEY` and values of (template parameter) type
/// `VALUE`.  The (template parameter) type `HASH` is a functor providing the
/// hash value of a `KEY`, and the (template parameter) type `EQUAL` is a
/// functor providing the equality function for two `KEY` values.  See
/// {Requirements on `KEY`, `VALUE`, `HASH`, and `EQUAL`}.
template <class KEY, class VALUE, class HASH, class EQUAL>
class IndexMap {

  public:
    // PUBLIC TYPES
    typedef KEY                                        key_type;
    typedef VALUE                                      mapped_type;
    typedef bsl::pair<const KEY, VALUE>                value_type;
    typedef bsl::size_t                                size_type;
    typedef bsl::ptrdiff_t                             difference_type;
    typedef HASH                                       hasher;
    typedef EQUAL                                      key_equal;
    typedef bsl::allocator<char>                       allocator_type;
    typedef value_type&                                reference;
    typedef const value_type&                          const_reference;
    typedef value_type*                                pointer;
    typedef const value_type*                          const_pointer;
    typedef value_type*                                iterator;
    typedef const value_type*                          const_iterator;

  private:
    // PRIVATE TYPES

    /// This is the underlying implementation class.
    typedef IndexMap_Table<KEY,
                           value_type,
                           IndexMap_EntryUtil<KEY, VALUE>,
                           HASH,
                           EQUAL> ImplType;

    // DATA
    ImplType d_impl;  // underlying insertion-ordered hash table

    // FRIENDS
    friend bool operator==<>(const IndexMap&, const IndexMap&);
    friend bool operator!=<>(const IndexMap&, const IndexMap&);

    // PRIVATE MANIPULATORS

    /// Append to this map the element at the specified `entry`, whose key
    /// has the specified `hashValue`, destroying `*entry`, and return an
    /// iterator referring to the appended element.  If an exception is
    /// thrown, `*entry` is destroyed and this map is unchanged.  The
    /// behavior is undefined unless the key of `*entry` is not in this map.
    iterator insertEntry(value_type *entry, bsl::size_t hashValue);

  public:
    // TRAITS
    BSLMF_NESTED_TRAIT_DECLARATION(IndexMap, bslma::UsesBslmaAllocator);
    BSLMF_NESTED_TRAIT_DECLARATION(IndexMap, bslalg::HasStlIterators);

    // CREATORS

    /// Create an empty `IndexMap` object.  Optionally specify a `capacity`
    /// indicating the minimum number of elements the map can hold without
    /// allocating.  If `capacity` is not supplied or is 0, no memory is
    /// allocated.  Optionally specify a `hash` functor used to generate the
    /// hash values of keys; if `hash` is not supplied, a default-constructed
    /// `HASH` is used.  Optionally specify an equality functor `equal` used
    /// to determine whether two keys are equivalent; if `equal` is not
    /// supplied, a default-constructed `EQUAL` is used.  Optionally specify
    /// an `allocator` used to supply memory; otherwise, the default
    /// allocator is used.
    IndexMap();
    explicit IndexMap(const allocator_type& allocator);
    explicit IndexMap(bsl::size_t           capacity,
                      const allocator_type& allocator = allocator_type());
    IndexMap(bsl::size_t           capacity,
             const HASH&           hash,
             const allocator_type& allocator = allocator_type());
    IndexMap(bsl::size_t           capacity,
             const HASH&           hash,
             const EQUAL&          equal,
             const allocator_type& allocator = allocator_type());

    /// Create an `IndexMap` object initialized by inserting, in order, the
    /// values from the input iterator range specified by `first` through
    /// `last` (including `first`, excluding `last`).  Optionally specify a
    /// `capacity`, `hash`, `equal`, and `allocator` having the same meaning
    /// as for the constructors above.  The behavior is undefined unless
    /// `first` and `last` refer to a sequence of valid values where `first`
    /// is at a position at or before `last`.  Note that if a member of the
    /// input sequence has a key equivalent to an earlier member, the later
    /// member is not inserted.
    template <class INPUT_ITERATOR>
    IndexMap(INPUT_ITERATOR        first,
             INPUT_ITERATOR        last,
             const allocator_type& allocator = allocator_type());
    template <class INPUT_ITERATOR>
    IndexMap(INPUT_ITERATOR        first,
             INPUT_ITERATOR        last,
             bsl::size_t           capacity,
             const allocator_type& allocator = allocator_type());
    template <class INPUT_ITERATOR>
    IndexMap(INPUT_ITERATOR        first,
             INPUT_ITERATOR        last,
             bsl::size_t           capacity,
             const HASH&           hash,
             const allocator_type& allocator = allocator_type());
    template <class INPUT_ITERATOR>
    IndexMap(INPUT_ITERATOR        first,
             INPUT_ITERATOR        last,
             bsl::size_t           capacity,
             const HASH&           hash,
             const EQUAL&          equal,
             const allocator_type& allocator = allocator_type());

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
    /// Create an `IndexMap` object initialized by inserting, in order, the
    /// specified `values`.  Optionally specify a `capacity`, `hash`,
    /// `equal`, and `allocator` having the same meaning as for the
    /// constructors above.  Note that if a member of `values` has a key
    /// equivalent to an earlier member, the later member is not inserted.
    IndexMap(bsl::initializer_list<value_type> values,
             const allocator_type&             allocator = allocator_type());
    IndexMap(bsl::initializer_list<value_type> values,
             bsl::size_t                       capacity,
             const allocator_type&             allocator = allocator_type());
    IndexMap(bsl::initializer_list<value_type> values,
             bsl::size_t                       capacity,
             const HASH&                       hash,
             const allocator_type&             allocator = allocator_type());
    IndexMap(bsl::initializer_list<value_type> values,
             bsl::size_t                       capacity,
             const HASH&                       hash,
             const EQUAL&                      equal,
             const allocator_type&             allocator = allocator_type());
#endif

    /// Create an `IndexMap` object having the same value, hasher, and
    /// equality comparator as the specified `original`.  Optionally specify
    /// an `allocator` used to supply memory; otherwise, the default
    /// allocator is used.
    IndexMap(const IndexMap&       original,
             const allocator_type& allocator = allocator_type());

    /// Create an `IndexMap` object having the same value, hasher, equality
    /// comparator, and allocator as the specified `original`.  The contents
    /// of `original` are moved (in constant time) to the new object,
    /// `original` is left empty, and no exception is thrown.
    IndexMap(bslmf::MovableRef<IndexMap> original);

    /// Create an `IndexMap` object having the same value, hasher, and
    /// equality comparator as the specified `original`, using the specified
    /// `allocator` to supply memory.  If `allocator` equals the allocator of
    /// `original`, the contents of `original` are moved (in constant time)
    /// to the new object, and no exception is thrown; otherwise, each
    /// element of `original` is move-inserted into the new object.  In
    /// either case, `original` is left empty.  If an exception is thrown,
    /// `original` is left empty.
    IndexMap(bslmf::MovableRef<IndexMap> original,
             const allocator_type&       allocator);

    /// Destroy this object and each of its elements.
    ~IndexMap();

    // MANIPULATORS

    /// Assign to this object the value, hasher, and equality comparator of
    /// the specified `rhs`, and return a reference providing modifiable
    /// access to this object.  This method provides the strong exception
    /// guarantee.
    IndexMap& operator=(const IndexMap& rhs);

    /// Assign to this object the value, hasher, and equality comparator of
    /// the specified `rhs`, and return a reference providing modifiable
    /// access to this object.  If this object and `rhs` use the same
    /// allocator, the contents of `rhs` are moved (in constant time);
    /// otherwise, each element of `rhs` is move-inserted into this object.
    /// In either case, `rhs` is left empty.  If an exception is thrown, this
    /// object is unchanged and `rhs` is left empty.
    IndexMap& operator=(bslmf::MovableRef<IndexMap> rhs);

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
    /// Assign to this object the value resulting from clearing this map and
    /// then inserting, in order, the specified `values`, and return a
    /// reference providing modifiable access to this object.
    IndexMap& operator=(bsl::initializer_list<value_type> values);
#endif

    /// Return a reference providing modifiable access to the mapped value
    /// of the element having the specified `key`; if there is no such
    /// element, first append an element having `key` and a
    /// value-initialized `VALUE`.
    VALUE& operator[](const KEY& key);

    /// Return a reference providing modifiable access to the mapped value
    /// of the element having the specified `key`; if there is no such
    /// element, first append an element having a key move-constructed from
    /// `key` and a value-initialized `VALUE`.
    VALUE& operator[](bslmf::MovableRef<KEY> key);

    /// Return a reference providing modifiable access to the mapped value
    /// of the element having the specified `key`.  Throw
    /// `bsl::out_of_range` if there is no such element.
    VALUE& at(const KEY& key);

    /// Return a reference providing modifiable access to the last element
    /// of this map.  The behavior is undefined unless `!empty()`.
    value_type& back();

    /// Return an iterator referring to the first element of this map, or
    /// `end()` if this map is empty.
    iterator begin();

    /// Remove all elements from this map, retaining allocated memory.
    void clear();

    /// Return the past-the-end iterator of this map.
    iterator end();

    /// Remove the element having the specified `key`, if any, shifting the
    /// following elements down to preserve their order, and return the
    /// number of elements removed (0 or 1).  This method is equivalent to
    /// `shiftRemove(key)` and takes time linear in `size()`.
    bsl::size_t erase(const KEY& key);

    /// Remove the element at the specified `position`, shifting the
    /// following elements down to preserve their order, and return an
    /// iterator referring to the element that follows the removed element
    /// (i.e., an iterator at the same position).  The behavior is undefined
    /// unless `position` refers to an element of this map.
    iterator erase(const_iterator position);

    /// Remove the elements in the range specified by `[first .. last)`,
    /// shifting the following elements down to preserve their order, and
    /// return an iterator at the position of `first`.  The behavior is
    /// undefined unless `[first .. last)` is a valid range of elements of
    /// this map.
    iterator erase(const_iterator first, const_iterator last);

    /// Return an iterator referring to the element having the specified
    /// `key`, or `end()` if there is no such element.
    iterator find(const KEY& key);

    /// Return a reference providing modifiable access to the first element
    /// of this map.  The behavior is undefined unless `!empty()`.
    value_type& front();

    /// Append the specified `value` to this map if its key is not already
    /// present; otherwise, this method has no effect.  Return a pair whose
    /// `first` member is an iterator referring to the element having the
    /// key of `value`, and whose `second` member is `true` if `value` was
    /// inserted and `false` otherwise.
    bsl::pair<iterator, bool> insert(const value_type& value);

    /// Append the specified `value` to this map, by moving it, if its key
    /// is not already present; otherwise, this method has no effect.
    /// Return a pair whose `first` member is an iterator referring to the
    /// element having the key of `value`, and whose `second` member is
    /// `true` if `value` was inserted and `false` otherwise.
    bsl::pair<iterator, bool> insert(bslmf::MovableRef<value_type> value);

    /// Append, in order, each value in the input iterator range specified
    /// by `first` through `last` whose key is not already present.  The
    /// behavior is undefined unless `first` and `last` refer to a sequence
    /// of valid values where `first` is at a position at or before `last`.
    template <class INPUT_ITERATOR>
    void insert(INPUT_ITERATOR first, INPUT_ITERATOR last);

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
    /// Append, in order, each value in the specified `values` whose key is
    /// not already present.
    void insert(bsl::initializer_list<value_type> values);
#endif

    /// If an element having the specified `key` exists, assign the
    /// specified `obj` to its mapped value (leaving its position
    /// unchanged); otherwise, append an element having `key` and a mapped
    /// value constructed from `obj`.  Return a pair whose `first` member is
    /// an iterator referring to the element having `key`, and whose
    /// `second` member is `true` if a new element was inserted and `false`
    /// otherwise.
    template <class MAPPED>
    bsl::pair<iterator, bool> insert_or_assign(
                                    const KEY&                           key,
                                    BSLS_COMPILERFEATURES_FORWARD_REF(MAPPED)
                                                                         obj);

    /// Return an iterator referring to the element at the specified
    /// `index`.  The behavior is undefined unless `index < size()`.
    iterator nth(bsl::size_t index);

    /// Remove the last element of this map.  The behavior is undefined
    /// unless `!empty()`.
    void pop_back();

    /// Ensure that this map can hold at least the specified `numEntries`
    /// elements without allocating.  This method invalidates all iterators
    /// if it allocates.  Throw `bsl::length_error` if `numEntries` exceeds
    /// the maximum size, 2^32 - 1.
    void reserve(bsl::size_t numEntries);

    /// Remove all elements from this map and release all memory, returning
    /// the map to the default-constructed state (but retaining its hasher,
    /// equality comparator, and allocator).
    void reset();

    /// Remove the element having the specified `key`, if any, shifting the
    /// following elements down to preserve their order, and return the
    /// number of elements removed (0 or 1).  This method takes time linear
    /// in `size()`.
    bsl::size_t shiftRemove(const KEY& key);

    /// Remove the element at the specified `index`, shifting the following
    /// elements down to preserve their order.  The behavior is undefined
    /// unless `index < size()`.
    void shiftRemoveIndex(bsl::size_t index);

    /// Stably sort the elements of this map using the specified
    /// `comparator`, which must provide a strict weak ordering on
    /// `value_type` objects via the expression
    /// `comparator(const value_type&, const value_type&)`.
    template <class COMPARATOR>
    void sortBy(COMPARATOR comparator);

    /// Sort the elements of this map by key, using `operator<` on `KEY`.
    void sortKeys();

    /// Exchange the elements at the specified positions `i` and `j`.  The
    /// behavior is undefined unless `i < size()` and `j < size()`.
    void swapIndices(bsl::size_t i, bsl::size_t j);

    /// Remove the element having the specified `key`, if any, by moving the
    /// last element into its position, and return the number of elements
    /// removed (0 or 1).  This method takes constant time but changes the
    /// position of the last element.
    bsl::size_t swapRemove(const KEY& key);

    /// Remove the element at the specified `index` by moving the last
    /// element into its position.  The behavior is undefined unless
    /// `index < size()`.
    void swapRemoveIndex(bsl::size_t index);

    /// Remove the elements at positions `[newSize .. size())`.  If
    /// `size() <= newSize`, this method has no effect.
    void truncate(bsl::size_t newSize);

                             // Aspects

    /// Exchange the value, hasher, and equality comparator of this object
    /// with those of the specified `other`.  This method provides the
    /// no-throw exception guarantee.  The behavior is undefined unless this
    /// object and `other` use the same allocator.
    void swap(IndexMap& other);

    // ACCESSORS

    /// Return a reference providing non-modifiable access to the mapped
    /// value of the element having the specified `key`.  Throw
    /// `bsl::out_of_range` if there is no such element.
    const VALUE& at(const KEY& key) const;

    /// Return a reference providing non-modifiable access to the last
    /// element of this map.  The behavior is undefined unless `!empty()`.
    const value_type& back() const;

    /// Return an iterator referring to the first element of this map, or
    /// `end()` if this map is empty.
    const_iterator begin() const;

    /// Return the number of elements this map can hold without allocating,
    /// assuming that no elements are removed.
    bsl::size_t capacity() const;

    /// Return an iterator referring to the first element of this map, or
    /// `cend()` if this map is empty.
    const_iterator cbegin() const;

    /// Return the past-the-end iterator of this map.
    const_iterator cend() const;

    /// Return `true` if this map contains an element having the specified
    /// `key`, and `false` otherwise.
    bool contains(const KEY& key) const;

    /// Return the number of elements having the specified `key` (0 or 1).
    bsl::size_t count(const KEY& key) const;

    /// Return `true` if this map has no elements, and `false` otherwise.
    bool empty() const;

    /// Return the past-the-end iterator of this map.
    const_iterator end() const;

    /// Return an iterator referring to the element having the specified
    /// `key`, or `end()` if there is no such element.
    const_iterator find(const KEY& key) const;

    /// Return a reference providing non-modifiable access to the first
    /// element of this map.  The behavior is undefined unless `!empty()`.
    const value_type& front() const;

    /// Return the position of the element having the specified `key`, or
    /// `size()` if there is no such element.  Note that
    /// `getIndexOf(key) == find(key) - begin()`.
    bsl::size_t getIndexOf(const KEY& key) const;

    /// Return (a copy of) the hasher of this map.
    HASH hash_function() const;

    /// Return (a copy of) the key-equality functor of this map.
    EQUAL key_eq() const;

    /// Return an iterator referring to the element at the specified
    /// `index`.  The behavior is undefined unless `index < size()`.
    const_iterator nth(bsl::size_t index) const;

    /// Return the number of elements in this map.
    bsl::size_t size() const;

                             // Aspects

    /// Return the allocator used by this map to supply memory.
    allocator_type get_allocator() const;

    /// Format this object to the specified output `stream` at the (absolute
    /// value of) the optionally specified indentation `level`, and return a
    /// reference to the modifiable `stream`.  If `level` is specified,
    /// optionally specify `spacesPerLevel`, the number of spaces per
    /// indentation level for this and all of its nested objects.  If
    /// `level` is negative, suppress indentation of the first line.  If
    /// `spacesPerLevel` is negative, format the entire output on one line,
    /// suppressing all but the initial indentation (as governed by
    /// `level`).  If `stream` is not valid on entry, this operation has no
    /// effect.
    bsl::ostream& print(bsl::ostream& stream,
                        int           level = 0,
                        int           spacesPerLevel = 4) const;
};

// FREE OPERATORS

/// Return `true` if the specified `lhs` and `rhs` objects have the same
/// value, and `false` otherwise.  Two `IndexMap` objects have the same value
/// if they have the same size and the elements at each position compare
/// equal.  Note that the order of the elements is salient.
template <class KEY, class VALUE, class HASH, class EQUAL>
bool operator==(const IndexMap<KEY, VALUE, HASH, EQUAL>& lhs,
                const IndexMap<KEY, VALUE, HASH, EQUAL>& rhs);

/// Return `true` if the specified `lhs` and `rhs` objects do not have the
/// same value, and `false` otherwise.  Two `IndexMap` objects do not have
/// the same value if they have different sizes or the elements at some
/// position do not compare equal.
template <class KEY, class VALUE, class HASH, class EQUAL>
bool operator!=(const IndexMap<KEY, VALUE, HASH, EQUAL>& lhs,
                const IndexMap<KEY, VALUE, HASH, EQUAL>& rhs);

/// Write the value of the specified `map` to the specified output `stream`
/// in a single-line format, and return a reference providing modifiable
/// access to `stream`.  If `stream` is not valid on entry, this operation
/// has no effect.  Note that this human-readable format is not fully
/// specified and can change without notice.
template <class KEY, class VALUE, class HASH, class EQUAL>
bsl::ostream& operator<<(bsl::ostream&                            stream,
                         const IndexMap<KEY, VALUE, HASH, EQUAL>& map);

// FREE FUNCTIONS

/// Exchange the value, hasher, and equality comparator of the specified `a`
/// and `b` objects.  This function provides the no-throw exception-safety
/// guarantee if the two objects use the same allocator, and the strong
/// guarantee otherwise.
template <class KEY, class VALUE, class HASH, class EQUAL>
void swap(IndexMap<KEY, VALUE, HASH, EQUAL>& a,
          IndexMap<KEY, VALUE, HASH, EQUAL>& b);

// ============================================================================
//                             INLINE DEFINITIONS
// ============================================================================

                         // -------------------------
                         // struct IndexMap_EntryUtil
                         // -------------------------

// CLASS METHODS
template <class KEY, class VALUE>
inline
const KEY& IndexMap_EntryUtil<KEY, VALUE>::key(
                                      const bsl::pair<const KEY, VALUE>& entry)
{
    return entry.first;
}

                               // --------------
                               // class IndexMap
                               // --------------

// PRIVATE MANIPULATORS
template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename IndexMap<KEY, VALUE, HASH, EQUAL>::iterator
IndexMap<KEY, VALUE, HASH, EQUAL>::insertEntry(value_type  *entry,
                                               bsl::size_t  hashValue)
{
    bslma::DestructorProctor<value_type> proctor(entry);

    d_impl.insertNew(entry, hashValue);
    proctor.release();

    return end() - 1;
}

// CREATORS
template <class KEY, class VALUE, class HASH, class EQUAL>
inline
IndexMap<KEY, VALUE, HASH, EQUAL>::IndexMap()
: d_impl(0, HASH(), EQUAL())
{
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
IndexMap<KEY, VALUE, HASH, EQUAL>::IndexMap(const allocator_type& allocator)
: d_impl(0, HASH(), EQUAL(), allocator)
{
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
IndexMap<KEY, VALUE, HASH, EQUAL>::IndexMap(bsl::size_t           capacity,
                                            const allocator_type& allocator)
: d_impl(capacity, HASH(), EQUAL(), allocator)
{
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
IndexMap<KEY, VALUE, HASH, EQUAL>::IndexMap(bsl::size_t           capacity,
                                            const HASH&           hash,
                                            const allocator_type& allocator)
: d_impl(capacity, hash, EQUAL(), allocator)
{
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
IndexMap<KEY, VALUE, HASH, EQUAL>::IndexMap(bsl::size_t           capacity,
                                            const HASH&           hash,
                                            const EQUAL&          equal,
                                            const allocator_type& allocator)
: d_impl(capacity, hash, equal, allocator)
{
}

template <class KEY, class VALUE, class HASH, class EQUAL>
template <class INPUT_ITERATOR>
inline
IndexMap<KEY, VALUE, HASH, EQUAL>::IndexMap(INPUT_ITERATOR        first,
                                            INPUT_ITERATOR        last,
                                            const allocator_type& allocator)
: d_impl(0, HASH(), EQUAL(), allocator)
{
    insert(first, last);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
template <class INPUT_ITERATOR>
inline
IndexMap<KEY, VALUE, HASH, EQUAL>::IndexMap(INPUT_ITERATOR        first,
                                            INPUT_ITERATOR        last,
                                            bsl::size_t           capacity,
                                            const allocator_type& allocator)
: d_impl(capacity, HASH(), EQUAL(), allocator)
{
    insert(first, last);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
template <class INPUT_ITERATOR>
inline
IndexMap<KEY, VALUE, HASH, EQUAL>::IndexMap(INPUT_ITERATOR        first,
                                            INPUT_ITERATOR        last,
                                            bsl::size_t           capacity,
                                            const HASH&           hash,
                                            const allocator_type& allocator)
: d_impl(capacity, hash, EQUAL(), allocator)
{
    insert(first, last);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
template <class INPUT_ITERATOR>
inline
IndexMap<KEY, VALUE, HASH, EQUAL>::IndexMap(INPUT_ITERATOR        first,
                                            INPUT_ITERATOR        last,
                                            bsl::size_t           capacity,
                                            const HASH&           hash,
                                            const EQUAL&          equal,
                                            const allocator_type& allocator)
: d_impl(capacity, hash, equal, allocator)
{
    insert(first, last);
}

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
template <class KEY, class VALUE, class HASH, class EQUAL>
inline
IndexMap<KEY, VALUE, HASH, EQUAL>::IndexMap(
                                   bsl::initializer_list<value_type> values,
                                   const allocator_type&             allocator)
: d_impl(0, HASH(), EQUAL(), allocator)
{
    insert(values.begin(), values.end());
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
IndexMap<KEY, VALUE, HASH, EQUAL>::IndexMap(
                                   bsl::initializer_list<value_type> values,
                                   bsl::size_t                       capacity,
                                   const allocator_type&             allocator)
: d_impl(capacity, HASH(), EQUAL(), allocator)
{
    insert(values.begin(), values.end());
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
IndexMap<KEY, VALUE, HASH, EQUAL>::IndexMap(
                                   bsl::initializer_list<value_type> values,
                                   bsl::size_t                       capacity,
                                   const HASH&                       hash,
                                   const allocator_type&             allocator)
: d_impl(capacity, hash, EQUAL(), allocator)
{
    insert(values.begin(), values.end());
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
IndexMap<KEY, VALUE, HASH, EQUAL>::IndexMap(
                                   bsl::initializer_list<value_type> values,
                                   bsl::size_t                       capacity,
                                   const HASH&                       hash,
                                   const EQUAL&                      equal,
                                   const allocator_type&             allocator)
: d_impl(capacity, hash, equal, allocator)
{
    insert(values.begin(), values.end());
}
#endif

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
IndexMap<KEY, VALUE, HASH, EQUAL>::IndexMap(const IndexMap&       original,
                                            const allocator_type& allocator)
: d_impl(original.d_impl, allocator)
{
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
IndexMap<KEY, VALUE, HASH, EQUAL>::IndexMap(
                                          bslmf::MovableRef<IndexMap> original)
: d_impl(bslmf::MovableRefUtil::move(
                               bslmf::MovableRefUtil::access(original).d_impl))
{
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
IndexMap<KEY, VALUE, HASH, EQUAL>::IndexMap(
                                       bslmf::MovableRef<IndexMap> original,
                                       const allocator_type&       allocator)
: d_impl(bslmf::MovableRefUtil::move(
                               bslmf::MovableRefUtil::access(original).d_impl),
         allocator)
{
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
IndexMap<KEY, VALUE, HASH, EQUAL>::~IndexMap()
{
}

// MANIPULATORS
template <class KEY, class VALUE, class HASH, class EQUAL>
inline
IndexMap<KEY, VALUE, HASH, EQUAL>&
IndexMap<KEY, VALUE, HASH, EQUAL>::operator=(const IndexMap& rhs)
{
    d_impl = rhs.d_impl;
    return *this;
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
IndexMap<KEY, VALUE, HASH, EQUAL>&
IndexMap<KEY, VALUE, HASH, EQUAL>::operator=(bslmf::MovableRef<IndexMap> rhs)
{
    IndexMap& lvalue = rhs;

    d_impl = bslmf::MovableRefUtil::move(lvalue.d_impl);
    return *this;
}

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
template <class KEY, class VALUE, class HASH, class EQUAL>
inline
IndexMap<KEY, VALUE, HASH, EQUAL>&
IndexMap<KEY, VALUE, HASH, EQUAL>::operator=(
                                      bsl::initializer_list<value_type> values)
{
    IndexMap tmp(values,
                 0,
                 d_impl.hash_function(),
                 d_impl.key_eq(),
                 d_impl.get_allocator());
    this->swap(tmp);
    return *this;
}
#endif

template <class KEY, class VALUE, class HASH, class EQUAL>
VALUE& IndexMap<KEY, VALUE, HASH, EQUAL>::operator[](const KEY& key)
{
    const bsl::size_t hashValue = d_impl.hashOf(key);
    const bsl::size_t index     = d_impl.findIndex(key, hashValue);

    if (index != d_impl.size()) {
        return d_impl.begin()[index].second;                          // RETURN
    }

    bsls::ObjectBuffer<VALUE> value;
    bslma::ConstructionUtil::construct(value.address(), get_allocator());
    bslma::DestructorGuard<VALUE> valueGuard(value.address());

    bsls::ObjectBuffer<value_type> entry;
    bslma::ConstructionUtil::construct(
                                  entry.address(),
                                  get_allocator(),
                                  key,
                                  bslmf::MovableRefUtil::move(value.object()));

    return insertEntry(entry.address(), hashValue)->second;
}

template <class KEY, class VALUE, class HASH, class EQUAL>
VALUE& IndexMap<KEY, VALUE, HASH, EQUAL>::operator[](
                                                   bslmf::MovableRef<KEY> key)
{
    KEY&              lvalue    = key;
    const bsl::size_t hashValue = d_impl.hashOf(lvalue);
    const bsl::size_t index     = d_impl.findIndex(lvalue, hashValue);

    if (index != d_impl.size()) {
        return d_impl.begin()[index].second;                          // RETURN
    }

    bsls::ObjectBuffer<VALUE> value;
    bslma::ConstructionUtil::construct(value.address(), get_allocator());
    bslma::DestructorGuard<VALUE> valueGuard(value.address());

    bsls::ObjectBuffer<value_type> entry;
    bslma::ConstructionUtil::construct(
                                  entry.address(),
                                  get_allocator(),
                                  bslmf::MovableRefUtil::move(lvalue),
                                  bslmf::MovableRefUtil::move(value.object()));

    return insertEntry(entry.address(), hashValue)->second;
}

template <class KEY, class VALUE, class HASH, class EQUAL>
VALUE& IndexMap<KEY, VALUE, HASH, EQUAL>::at(const KEY& key)
{
    const bsl::size_t index = d_impl.findIndex(key);

    if (index == d_impl.size()) {
        BloombergLP::bslstl::StdExceptUtil::throwOutOfRange(
                             "IndexMap<...>::at(key_type): invalid key value");
    }
    return d_impl.begin()[index].second;
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename IndexMap<KEY, VALUE, HASH, EQUAL>::value_type&
IndexMap<KEY, VALUE, HASH, EQUAL>::back()
{
    BSLS_ASSERT_SAFE(!empty());

    return d_impl.end()[-1];
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename IndexMap<KEY, VALUE, HASH, EQUAL>::iterator
IndexMap<KEY, VALUE, HASH, EQUAL>::begin()
{
    return d_impl.begin();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
void IndexMap<KEY, VALUE, HASH, EQUAL>::clear()
{
    d_impl.clear();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename IndexMap<KEY, VALUE, HASH, EQUAL>::iterator
IndexMap<KEY, VALUE, HASH, EQUAL>::end()
{
    return d_impl.end();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
bsl::size_t IndexMap<KEY, VALUE, HASH, EQUAL>::erase(const KEY& key)
{
    return shiftRemove(key);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename IndexMap<KEY, VALUE, HASH, EQUAL>::iterator
IndexMap<KEY, VALUE, HASH, EQUAL>::erase(const_iterator position)
{
    BSLS_ASSERT_SAFE(cbegin() <= position);
    BSLS_ASSERT_SAFE(position <  cend());

    const bsl::size_t index = position - cbegin();

    d_impl.shiftRemove(index, index + 1);
    return begin() + index;
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename IndexMap<KEY, VALUE, HASH, EQUAL>::iterator
IndexMap<KEY, VALUE, HASH, EQUAL>::erase(const_iterator first,
                                         const_iterator last)
{
    BSLS_ASSERT_SAFE(cbegin() <= first);
    BSLS_ASSERT_SAFE(first    <= last);
    BSLS_ASSERT_SAFE(last     <= cend());

    const bsl::size_t index = first - cbegin();

    d_impl.shiftRemove(index, last - cbegin());
    return begin() + index;
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename IndexMap<KEY, VALUE, HASH, EQUAL>::iterator
IndexMap<KEY, VALUE, HASH, EQUAL>::find(const KEY& key)
{
    return begin() + d_impl.findIndex(key);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename IndexMap<KEY, VALUE, HASH, EQUAL>::value_type&
IndexMap<KEY, VALUE, HASH, EQUAL>::front()
{
    BSLS_ASSERT_SAFE(!empty());

    return *d_impl.begin();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
bsl::pair<typename IndexMap<KEY, VALUE, HASH, EQUAL>::iterator, bool>
IndexMap<KEY, VALUE, HASH, EQUAL>::insert(const value_type& value)
{
    const bsl::size_t hashValue = d_impl.hashOf(value.first);
    const bsl::size_t index     = d_impl.findIndex(value.first, hashValue);

    if (index != d_impl.size()) {
        return bsl::pair<iterator, bool>(begin() + index, false);     // RETURN
    }

    bsls::ObjectBuffer<value_type> entry;
    bslma::ConstructionUtil::construct(entry.address(),
                                       get_allocator(),
                                       value);

    return bsl::pair<iterator, bool>(insertEntry(entry.address(), hashValue),
                                     true);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
bsl::pair<typename IndexMap<KEY, VALUE, HASH, EQUAL>::iterator, bool>
IndexMap<KEY, VALUE, HASH, EQUAL>::insert(bslmf::MovableRef<value_type> value)
{
    value_type&       lvalue    = value;
    const bsl::size_t hashValue = d_impl.hashOf(lvalue.first);
    const bsl::size_t index     = d_impl.findIndex(lvalue.first, hashValue);

    if (index != d_impl.size()) {
        return bsl::pair<iterator, bool>(begin() + index, false);     // RETURN
    }

    bsls::ObjectBuffer<value_type> entry;
    bslma::ConstructionUtil::construct(entry.address(),
                                       get_allocator(),
                                       bslmf::MovableRefUtil::move(lvalue));

    return bsl::pair<iterator, bool>(insertEntry(entry.address(), hashValue),
                                     true);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
template <class INPUT_ITERATOR>
void IndexMap<KEY, VALUE, HASH, EQUAL>::insert(INPUT_ITERATOR first,
                                               INPUT_ITERATOR last)
{
    for (; first != last; ++first) {
        insert(*first);
    }
}

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
template <class KEY, class VALUE, class HASH, class EQUAL>
inline
void IndexMap<KEY, VALUE, HASH, EQUAL>::insert(
                                      bsl::initializer_list<value_type> values)
{
    insert(values.begin(), values.end());
}
#endif

template <class KEY, class VALUE, class HASH, class EQUAL>
template <class MAPPED>
bsl::pair<typename IndexMap<KEY, VALUE, HASH, EQUAL>::iterator, bool>
IndexMap<KEY, VALUE, HASH, EQUAL>::insert_or_assign(
                                    const KEY&                           key,
                                    BSLS_COMPILERFEATURES_FORWARD_REF(MAPPED)
                                                                         obj)
{
    const bsl::size_t hashValue = d_impl.hashOf(key);
    const bsl::size_t index     = d_impl.findIndex(key, hashValue);

    if (index != d_impl.size()) {
        d_impl.begin()[index].second = BSLS_COMPILERFEATURES_FORWARD(MAPPED,
                                                                     obj);
        return bsl::pair<iterator, bool>(begin() + index, false);     // RETURN
    }

    bsls::ObjectBuffer<value_type> entry;
    bslma::ConstructionUtil::construct(
                                   entry.address(),
                                   get_allocator(),
                                   key,
                                   BSLS_COMPILERFEATURES_FORWARD(MAPPED, obj));

    return bsl::pair<iterator, bool>(insertEntry(entry.address(), hashValue),
                                     true);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename IndexMap<KEY, VALUE, HASH, EQUAL>::iterator
IndexMap<KEY, VALUE, HASH, EQUAL>::nth(bsl::size_t index)
{
    BSLS_ASSERT_SAFE(index < size());

    return begin() + index;
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
void IndexMap<KEY, VALUE, HASH, EQUAL>::pop_back()
{
    BSLS_ASSERT_SAFE(!empty());

    d_impl.truncate(d_impl.size() - 1);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
void IndexMap<KEY, VALUE, HASH, EQUAL>::reserve(bsl::size_t numEntries)
{
    d_impl.reserve(numEntries);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
void IndexMap<KEY, VALUE, HASH, EQUAL>::reset()
{
    d_impl.reset();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
bsl::size_t IndexMap<KEY, VALUE, HASH, EQUAL>::shiftRemove(const KEY& key)
{
    const bsl::size_t index = d_impl.findIndex(key);

    if (index == d_impl.size()) {
        return 0;                                                     // RETURN
    }
    d_impl.shiftRemove(index, index + 1);
    return 1;
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
void IndexMap<KEY, VALUE, HASH, EQUAL>::shiftRemoveIndex(bsl::size_t index)
{
    BSLS_ASSERT_SAFE(index < size());

    d_impl.shiftRemove(index, index + 1);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
template <class COMPARATOR>
inline
void IndexMap<KEY, VALUE, HASH, EQUAL>::sortBy(COMPARATOR comparator)
{
    d_impl.sortBy(comparator);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
void IndexMap<KEY, VALUE, HASH, EQUAL>::sortKeys()
{
    d_impl.sortByKey();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
void IndexMap<KEY, VALUE, HASH, EQUAL>::swapIndices(bsl::size_t i,
                                                    bsl::size_t j)
{
    BSLS_ASSERT_SAFE(i < size());
    BSLS_ASSERT_SAFE(j < size());

    d_impl.swapIndices(i, j);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
bsl::size_t IndexMap<KEY, VALUE, HASH, EQUAL>::swapRemove(const KEY& key)
{
    const bsl::size_t index = d_impl.findIndex(key);

    if (index == d_impl.size()) {
        return 0;                                                     // RETURN
    }
    d_impl.swapRemove(index);
    return 1;
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
void IndexMap<KEY, VALUE, HASH, EQUAL>::swapRemoveIndex(bsl::size_t index)
{
    BSLS_ASSERT_SAFE(index < size());

    d_impl.swapRemove(index);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
void IndexMap<KEY, VALUE, HASH, EQUAL>::truncate(bsl::size_t newSize)
{
    d_impl.truncate(newSize);
}

                             // Aspects

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
void IndexMap<KEY, VALUE, HASH, EQUAL>::swap(IndexMap& other)
{
    BSLS_ASSERT_SAFE(get_allocator() == other.get_allocator());

    d_impl.swap(other.d_impl);
}

// ACCESSORS
template <class KEY, class VALUE, class HASH, class EQUAL>
const VALUE& IndexMap<KEY, VALUE, HASH, EQUAL>::at(const KEY& key) const
{
    const bsl::size_t index = d_impl.findIndex(key);

    if (index == d_impl.size()) {
        BloombergLP::bslstl::StdExceptUtil::throwOutOfRange(
                       "IndexMap<...>::at(key_type) const: invalid key value");
    }
    return d_impl.begin()[index].second;
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
const typename IndexMap<KEY, VALUE, HASH, EQUAL>::value_type&
IndexMap<KEY, VALUE, HASH, EQUAL>::back() const
{
    BSLS_ASSERT_SAFE(!empty());

    return d_impl.end()[-1];
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename IndexMap<KEY, VALUE, HASH, EQUAL>::const_iterator
IndexMap<KEY, VALUE, HASH, EQUAL>::begin() const
{
    return d_impl.begin();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
bsl::size_t IndexMap<KEY, VALUE, HASH, EQUAL>::capacity() const
{
    return d_impl.capacity();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename IndexMap<KEY, VALUE, HASH, EQUAL>::const_iterator
IndexMap<KEY, VALUE, HASH, EQUAL>::cbegin() const
{
    return d_impl.begin();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename IndexMap<KEY, VALUE, HASH, EQUAL>::const_iterator
IndexMap<KEY, VALUE, HASH, EQUAL>::cend() const
{
    return d_impl.end();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
bool IndexMap<KEY, VALUE, HASH, EQUAL>::contains(const KEY& key) const
{
    return d_impl.findIndex(key) != d_impl.size();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
bsl::size_t IndexMap<KEY, VALUE, HASH, EQUAL>::count(const KEY& key) const
{
    return contains(key) ? 1 : 0;
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
bool IndexMap<KEY, VALUE, HASH, EQUAL>::empty() const
{
    return 0 == d_impl.size();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename IndexMap<KEY, VALUE, HASH, EQUAL>::const_iterator
IndexMap<KEY, VALUE, HASH, EQUAL>::end() const
{
    return d_impl.end();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename IndexMap<KEY, VALUE, HASH, EQUAL>::const_iterator
IndexMap<KEY, VALUE, HASH, EQUAL>::find(const KEY& key) const
{
    return begin() + d_impl.findIndex(key);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
const typename IndexMap<KEY, VALUE, HASH, EQUAL>::value_type&
IndexMap<KEY, VALUE, HASH, EQUAL>::front() const
{
    BSLS_ASSERT_SAFE(!empty());

    return *d_impl.begin();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
bsl::size_t IndexMap<KEY, VALUE, HASH, EQUAL>::getIndexOf(const KEY& key) const
{
    return d_impl.findIndex(key);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
HASH IndexMap<KEY, VALUE, HASH, EQUAL>::hash_function() const
{
    return d_impl.hash_function();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
EQUAL IndexMap<KEY, VALUE, HASH, EQUAL>::key_eq() const
{
    return d_impl.key_eq();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename IndexMap<KEY, VALUE, HASH, EQUAL>::const_iterator
IndexMap<KEY, VALUE, HASH, EQUAL>::nth(bsl::size_t index) const
{
    BSLS_ASSERT_SAFE(index < size());

    return begin() + index;
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
bsl::size_t IndexMap<KEY, VALUE, HASH, EQUAL>::size() const
{
    return d_impl.size();
}

                             // Aspects

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename IndexMap<KEY, VALUE, HASH, EQUAL>::allocator_type
IndexMap<KEY, VALUE, HASH, EQUAL>::get_allocator() const
{
    return d_impl.get_allocator();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
bsl::ostream& IndexMap<KEY, VALUE, HASH, EQUAL>::print(
                                            bsl::ostream& stream,
                                            int           level,
                                            int           spacesPerLevel) const
{
    if (stream.bad()) {
        return stream;                                                // RETURN
    }

    bslim::Printer printer(&stream, level, spacesPerLevel);

    printer.start();

    for (const_iterator iter = begin(); iter != end(); ++iter) {
        printer.printValue(*iter);
    }

    printer.end();

    return stream;
}

}  // close package namespace

// FREE OPERATORS
template <class KEY, class VALUE, class HASH, class EQUAL>
inline
bool bdlc::operator==(const IndexMap<KEY, VALUE, HASH, EQUAL>& lhs,
                      const IndexMap<KEY, VALUE, HASH, EQUAL>& rhs)
{
    return lhs.size() == rhs.size()
        && bsl::equal(lhs.begin(), lhs.end(), rhs.begin());
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
bool bdlc::operator!=(const IndexMap<KEY, VALUE, HASH, EQUAL>& lhs,
                      const IndexMap<KEY, VALUE, HASH, EQUAL>& rhs)
{
    return !(lhs == rhs);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
bsl::ostream& bdlc::operator<<(bsl::ostream&                            stream,
                               const IndexMap<KEY, VALUE, HASH, EQUAL>& map)
{
    return map.print(stream, 0, -1);
}

// FREE FUNCTIONS
template <class KEY, class VALUE, class HASH, class EQUAL>
void bdlc::swap(IndexMap<KEY, VALUE, HASH, EQUAL>& a,
                IndexMap<KEY, VALUE, HASH, EQUAL>& b)
{
    if (a.get_allocator() == b.get_allocator()) {
        a.swap(b);
        return;                                                       // RETURN
    }

    IndexMap<KEY, VALUE, HASH, EQUAL> futureA(b, a.get_allocator());
    IndexMap<KEY, VALUE, HASH, EQUAL> futureB(a, b.get_allocator());

    futureA.swap(a);
    futureB.swap(b);
}

}  // close enterprise namespace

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
