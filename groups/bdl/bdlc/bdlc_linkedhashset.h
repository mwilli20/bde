// bdlc_linkedhashset.h                                               -*-C++-*-
#ifndef INCLUDED_BDLC_LINKEDHASHSET
#define INCLUDED_BDLC_LINKEDHASHSET

#include <bsls_ident.h>
BSLS_IDENT("$Id: $")

//@PURPOSE: Provide a hash set with a predictable, policy-driven element order.
//
//@CLASSES:
//   bdlc::LinkedHashSet: hash set whose iteration order is a linked list
//
//@SEE_ALSO: bdlc_linkedhashmap, bdlc_linkedhashtable, bdlc_flathashset
//
//@DESCRIPTION: This component defines a single class template,
// `bdlc::LinkedHashSet`, that implements an unordered set of unique keys
// whose iteration order is defined by a doubly-linked list through its
// elements (similar to Java's `LinkedHashSet`).  Lookup, insertion, and
// erasure take expected constant time, and iteration visits the elements in
// the order defined by an *ordering policy* selected at construction:
//
// ```
// Policy                Element moved to the back when ...
// --------------------  ---------------------------------------------------
// e_INSERTION_ORDER     never (the order is the order of first insertion)
// e_WRITE_ORDER         never (a set element cannot be written; see below)
// e_ACCESS_ORDER        it is looked up by `find`, or `insert` is called with
//                       a key that is already present (LRU order)
// ```
// The policies are enumerated by `bdlc::LinkedHashTableOrdering::Enum`.  A
// set has no mapped values, so no set operation is a *write*, and
// `e_WRITE_ORDER` behaves as `e_INSERTION_ORDER`; it is accepted so that
// code can be written uniformly for `bdlc::LinkedHashMap` and
// `bdlc::LinkedHashSet`.
// Regardless of the policy, a new element is placed at the back, and
// `moveToBack` and `moveToFront` explicitly reorder an element.
//
// The front of the list is the oldest element (in the sense of the policy),
// available from `front()` and removed by `pop_front()`.  With
// `e_ACCESS_ORDER`, the front is the least recently used element, which makes
// the set a building block for LRU caches.
//
// The non-`const` overload of `find` is a *manipulator*: under
// `e_ACCESS_ORDER` it reorders the set.  `peek`, `contains`, `count`,
// `equal_range`, and the `const` overload of `find` never reorder.
//
// An instantiation of `bdlc::LinkedHashSet` is an allocator-aware,
// value-semantic type whose salient attributes are its size and the sequence
// of its elements in iteration order.  Note that, unlike for
// `bsl::unordered_set`, two sets holding the same keys in a different order
// do not have the same value.  The ordering policy, the hash and equality
// functors, the number of buckets, and the allocator are not salient
// attributes.  In particular, when comparing element values for equality
// between two different `bdlc::LinkedHashSet` objects, the elements are
// compared using `operator==`.
//
///Interface Differences with `bsl::unordered_set`
///-----------------------------------------------
// `bdlc::LinkedHashSet` provides most of the interface of
// `bsl::unordered_set`, with these differences:
//
//: o Iteration order is defined by the ordering policy (see above), and the
//:   iterators are bidirectional.
//:
//: o `operator==` compares the elements in order.
//:
//: o The maximum load factor is fixed at 1.0, and there is no bucket
//:   interface other than `bucket_count`.
//:
//: o There is no variadic `emplace`.
//:
//: o The extra members `front`, `back`, `pop_front`, `pop_back`,
//:   `moveToBack`, `moveToFront`, `peek`, and `orderingPolicy` are provided.
//:
//: o Allocator use follows the bsl-AA model (`bsl::allocator<>`); the
//:   allocator propagation traits are not present.
//
///Requirements on `KEY`, `HASH`, and `EQUAL`
///------------------------------------------
// The template parameter type `KEY` must be copy or move constructible, and
// must be equality-comparable for `operator==` and `operator!=` to be used.
// `HASH` and `EQUAL` must be copy-constructible function objects (and
// default-constructible to use the constructors that do not take them).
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
// finds two keys equivalent, `HASH` must produce the same value for each.
//
///Iterator, Pointer, and Reference Invalidation
///---------------------------------------------
// Elements are stored in separately allocated nodes that never move.
// Insertion, rehashing, and reordering (including the reordering performed by
// `find` and `insert` under `e_ACCESS_ORDER`) do not invalidate any iterator,
// pointer, or reference.  Erasing an element invalidates only iterators,
// pointers, and references to that element.  `clear` and assignment
// invalidate all of them, and `swap` and the move operations invalidate the
// past-the-end iterator.  Note that reordering an element changes where its
// iterator is in the iteration sequence, so a loop that reorders the elements
// it visits may visit an element twice; use `peek` or the `const` `find`
// inside such a loop.
//
///Exception Safety
///----------------
// `bdlc::LinkedHashSet` is exception neutral.  Inserting a single element,
// `rehash`, `reserve`, and copy assignment provide the strong exception
// safety guarantee (see {`bsldoc_glossary`|Strong Guarantee}).  The other
// methods provide the basic guarantee.  Erasure, reordering, and `swap` of
// objects using the same allocator do not throw unless the hash or equality
// functor throws.
//
///Performance
///-----------
// `bdlc::LinkedHashSet` uses the same implementation as
// `bdlc::LinkedHashMap`; see {`bdlc_linkedhashmap`|Performance} for
// measurements.  Use it instead of a `bsl::unordered_set` combined with a
// `bsl::list` when the iteration order matters (for example to evict the
// least recently used key): it allocates once per element instead of twice,
// and stores each key once.  When the order does not matter, prefer
// `bsl::unordered_set` or `bdlc::FlatHashSet`.
//
///Usage
///-----
// In this section we show intended use of this component.
//
///Example 1: Remembering Recently Seen Request Identifiers
/// - - - - - - - - - - - - - - - - - - - - - - - - - - - -
// Suppose a server must drop duplicate requests, but has room to remember
// only the identifiers of the 3 most recently seen requests.  A
// `bdlc::LinkedHashSet` using the access-order policy keeps the least
// recently seen identifier at the front, so that it can be evicted.
//
// First, we define a function that returns `true` if a request identifier has
// been seen recently, and records it in either case:
// ```
// typedef bdlc::LinkedHashSet<int> RecentIds;
//
// /// Return `true` if the specified `id` is in the specified `recent` set,
// /// and `false` otherwise.  Make `id` the most recently seen identifier,
// /// and keep at most the specified `capacity` identifiers.
// bool isDuplicate(RecentIds *recent, int id, bsl::size_t capacity)
// {
//     // `insert` of a present key is an access, so it moves `id` to the back
//     // under the access-order policy.
//
//     bool isNew = recent->insert(id).second;
//
//     if (recent->size() > capacity) {
//         recent->pop_front();
//     }
//     return !isNew;
// }
// ```
// Then, we create the set:
// ```
// bslma::TestAllocator oa("object", veryVeryVeryVerbose);
//
// RecentIds recent(bdlc::LinkedHashTableOrdering::e_ACCESS_ORDER, &oa);
// ```
// Next, we process a sequence of requests:
// ```
// assert(false == isDuplicate(&recent, 101, 3));
// assert(false == isDuplicate(&recent, 102, 3));
// assert(true  == isDuplicate(&recent, 101, 3));   // 101 is now newest
// assert(false == isDuplicate(&recent, 103, 3));
// assert(false == isDuplicate(&recent, 104, 3));   // evicts 102
// ```
// Then, we see that the oldest remembered identifier is 101, because 102 was
// evicted:
// ```
// assert(3   == recent.size());
// assert(101 == recent.front());
// assert(104 == recent.back());
// assert(!recent.contains(102));
// ```
// Finally, we note that `contains` (like `peek`) never reorders the set, so
// checking for 101 does not save it from eviction:
// ```
// assert(recent.contains(101));
// assert(false == isDuplicate(&recent, 105, 3));   // evicts 101
// assert(!recent.contains(101));
// ```

#include <bdlscm_version.h>

#include <bdlc_linkedhashtable.h>

#include <bslalg_hasstliterators.h>

#include <bslim_printer.h>

#include <bslma_bslallocator.h>
#include <bslma_usesbslmaallocator.h>

#include <bslmf_movableref.h>
#include <bslmf_nestedtraitdeclaration.h>

#include <bsls_assert.h>
#include <bsls_compilerfeatures.h>

#include <bslstl_equalto.h>
#include <bslstl_hash.h>
#include <bslstl_iterator.h>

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
          class HASH  = bsl::hash<KEY>,
          class EQUAL = bsl::equal_to<KEY> >
class LinkedHashSet;

template <class KEY, class HASH, class EQUAL>
bool operator==(const LinkedHashSet<KEY, HASH, EQUAL>& lhs,
                const LinkedHashSet<KEY, HASH, EQUAL>& rhs);

                      // =============================
                      // struct LinkedHashSet_EntryUtil
                      // =============================

/// This utility provides the key of a `LinkedHashSet` entry, which is the
/// entry itself.
template <class KEY>
struct LinkedHashSet_EntryUtil {

    // CLASS METHODS

    /// Return the specified `entry`.
    static const KEY& key(const KEY& entry);
};

                           // ===================
                           // class LinkedHashSet
                           // ===================

/// This class template implements a value-semantic container holding a set
/// of unique keys of (template parameter) type `KEY`, iterated in the order
/// defined by an ordering policy.  The (template parameter) type `HASH` is a
/// functor providing the hash value of a `KEY`, and the (template parameter)
/// type `EQUAL` is a functor providing the equivalence of two `KEY` objects.
/// See {Requirements on `KEY`, `HASH`, and `EQUAL`}.
template <class KEY, class HASH, class EQUAL>
class LinkedHashSet {

    // PRIVATE TYPES

    /// This is the underlying implementation class.
    typedef LinkedHashTable<KEY,
                            KEY,
                            LinkedHashSet_EntryUtil<KEY>,
                            HASH,
                            EQUAL> ImplType;

    typedef bslmf::MovableRefUtil  MoveUtil;

    // FRIENDS
    friend bool operator==<>(const LinkedHashSet&, const LinkedHashSet&);

  public:
    // PUBLIC TYPES
    typedef KEY                                     key_type;
    typedef KEY                                     value_type;
    typedef bsl::size_t                             size_type;
    typedef bsl::ptrdiff_t                          difference_type;
    typedef HASH                                    hasher;
    typedef EQUAL                                   key_equal;
    typedef bsl::allocator<>                        allocator_type;
    typedef value_type&                             reference;
    typedef const value_type&                       const_reference;
    typedef value_type                             *pointer;
    typedef const value_type                       *const_pointer;
    typedef typename ImplType::const_iterator       iterator;
    typedef typename ImplType::const_iterator       const_iterator;
    typedef bsl::reverse_iterator<iterator>         reverse_iterator;
    typedef bsl::reverse_iterator<const_iterator>   const_reverse_iterator;
    typedef LinkedHashTableOrdering::Enum           OrderingPolicy;

  private:
    // DATA
    ImplType d_impl;  // underlying linked hash table

  public:
    // TRAITS
    BSLMF_NESTED_TRAIT_DECLARATION(LinkedHashSet, bslma::UsesBslmaAllocator);
    BSLMF_NESTED_TRAIT_DECLARATION(LinkedHashSet, bslalg::HasStlIterators);

    // CREATORS

    /// Create an empty set using the `e_INSERTION_ORDER` policy.
    /// Optionally specify an `allocator` (e.g., the address of a
    /// `bslma::Allocator` object) to supply memory; otherwise, the default
    /// allocator is used.  No memory is allocated.
    LinkedHashSet();
    explicit LinkedHashSet(const allocator_type& allocator);

    /// Create an empty set using the specified `ordering` policy.
    /// Optionally specify a `capacity` indicating the number of elements
    /// the set can hold without rehashing; if `capacity` is not supplied or
    /// is 0, no memory is allocated.  Optionally specify a `hash` functor;
    /// otherwise, a default-constructed `HASH` is used.  Optionally specify
    /// an `equal` functor; otherwise, a default-constructed `EQUAL` is
    /// used.  Optionally specify an `allocator` (e.g., the address of a
    /// `bslma::Allocator` object) to supply memory; otherwise, the default
    /// allocator is used.  The behavior is undefined unless `ordering` is a
    /// valid enumerator.
    explicit LinkedHashSet(
                    OrderingPolicy        ordering,
                    const allocator_type& allocator = allocator_type());
    LinkedHashSet(OrderingPolicy        ordering,
                  bsl::size_t           capacity,
                  const allocator_type& allocator = allocator_type());
    LinkedHashSet(OrderingPolicy        ordering,
                  bsl::size_t           capacity,
                  const HASH&           hash,
                  const allocator_type& allocator = allocator_type());
    LinkedHashSet(OrderingPolicy        ordering,
                  bsl::size_t           capacity,
                  const HASH&           hash,
                  const EQUAL&          equal,
                  const allocator_type& allocator = allocator_type());

    /// Create a set using the `e_INSERTION_ORDER` policy, or the optionally
    /// specified `ordering` policy, and insert the keys in the input
    /// iterator range specified by `first` through `last` (including
    /// `first`, excluding `last`), in order.  Optionally specify an
    /// `allocator` (e.g., the address of a `bslma::Allocator` object) to
    /// supply memory; otherwise, the default allocator is used.  The
    /// behavior is undefined unless `[first, last)` is a valid range.  Note
    /// that a key equivalent to an earlier key in the range is not
    /// inserted, and is treated as an access of the earlier key.
    template <class INPUT_ITERATOR>
    LinkedHashSet(INPUT_ITERATOR        first,
                  INPUT_ITERATOR        last,
                  const allocator_type& allocator = allocator_type());
    template <class INPUT_ITERATOR>
    LinkedHashSet(INPUT_ITERATOR        first,
                  INPUT_ITERATOR        last,
                  OrderingPolicy        ordering,
                  const allocator_type& allocator = allocator_type());

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
    /// Create a set using the `e_INSERTION_ORDER` policy, or the optionally
    /// specified `ordering` policy, and insert the specified `values` in
    /// order.  Optionally specify an `allocator` (e.g., the address of a
    /// `bslma::Allocator` object) to supply memory; otherwise, the default
    /// allocator is used.  Note that a key equivalent to an earlier key in
    /// `values` is not inserted, and is treated as an access of the earlier
    /// key.
    LinkedHashSet(bsl::initializer_list<KEY> values,
                  const allocator_type&      allocator = allocator_type());
    LinkedHashSet(bsl::initializer_list<KEY> values,
                  OrderingPolicy             ordering,
                  const allocator_type&      allocator = allocator_type());
#endif

    /// Create a set having the same value, ordering policy, and functors as
    /// the specified `original` object.  Optionally specify an `allocator`
    /// (e.g., the address of a `bslma::Allocator` object) to supply memory;
    /// otherwise, the default allocator is used.
    LinkedHashSet(const LinkedHashSet&  original,
                  const allocator_type& allocator = allocator_type());

    /// Create a set having the same value, ordering policy, functors, and
    /// allocator as the specified `original` object.  The contents of
    /// `original` are moved (in constant time) to the new set, and
    /// `original` is left empty.
    LinkedHashSet(bslmf::MovableRef<LinkedHashSet> original);

    /// Create a set having the same value, ordering policy, and functors as
    /// the specified `original` object that uses the specified `allocator`
    /// (e.g., the address of a `bslma::Allocator` object) to supply memory.
    /// If `allocator == original.get_allocator()`, the contents of
    /// `original` are moved (in constant time) and `original` is left
    /// empty; otherwise, the elements of `original` are moved one by one
    /// and `original` is left in a valid but unspecified state.
    LinkedHashSet(bslmf::MovableRef<LinkedHashSet> original,
                  const allocator_type&            allocator);

    /// Destroy this object and each of its elements.
    ~LinkedHashSet();

    // MANIPULATORS

    /// Assign to this object the value, ordering policy, and functors of the
    /// specified `rhs` object, and return a reference providing modifiable
    /// access to this object.  If an exception is thrown, this object is
    /// unchanged.
    LinkedHashSet& operator=(const LinkedHashSet& rhs);

    /// Assign to this object the value, ordering policy, and functors of the
    /// specified `rhs` object, and return a reference providing modifiable
    /// access to this object.  If `get_allocator() == rhs.get_allocator()`,
    /// the contents of `rhs` are moved (in constant time) and `rhs` is left
    /// empty; otherwise, the elements of `rhs` are moved one by one and
    /// `rhs` is left in a valid but unspecified state.
    LinkedHashSet& operator=(bslmf::MovableRef<LinkedHashSet> rhs);

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
    /// Assign to this object the value resulting from clearing this set and
    /// then inserting each key in the specified `values`, in order, and
    /// return a reference providing modifiable access to this object.
    LinkedHashSet& operator=(bsl::initializer_list<KEY> values);
#endif

    /// Remove all elements from this set.  Note that the bucket array is
    /// retained.
    void clear();

    /// Remove from this set the element equivalent to the specified `key`,
    /// if it exists, and return 1; otherwise, return 0 with no other
    /// effect.
    bsl::size_t erase(const KEY& key);

    /// Remove from this set the element at the specified `position`, and
    /// return an iterator referring to the element that followed it in the
    /// iteration order (or `end()`).  The behavior is undefined unless
    /// `position` refers to an element in this set.
    const_iterator erase(const_iterator position);

    /// Remove from this set the elements in the iteration range from the
    /// specified `first` up to, but not including, the specified `last`,
    /// and return `last`.  The behavior is undefined unless `[first, last)`
    /// is a valid range of this set.
    const_iterator erase(const_iterator first, const_iterator last);

    /// Return an iterator referring to the element equivalent to the
    /// specified `key`, or `end()` if there is no such element.  If the
    /// element exists and the ordering policy is `e_ACCESS_ORDER`, move it
    /// to the back of the iteration order.  Use `peek` to look up an
    /// element without reordering.
    const_iterator find(const KEY& key);

    /// Insert the specified `value` into this set at the back of the
    /// iteration order, if no equivalent key is present; otherwise, treat
    /// the call as an access of the existing element (moving it to the back
    /// under `e_ACCESS_ORDER`).  Return a pair whose `first` member refers
    /// to the element equivalent to `value` and whose `second` member is
    /// `true` if a new element was inserted, and `false` otherwise.  If an
    /// exception is thrown, this set is unchanged.
    bsl::pair<const_iterator, bool> insert(const KEY& value);

    /// Insert the specified `value`, moved, into this set at the back of
    /// the iteration order, if no equivalent key is present; otherwise,
    /// leave `value` unchanged and treat the call as an access of the
    /// existing element (moving it to the back under `e_ACCESS_ORDER`).
    /// Return a pair whose `first` member refers to the element equivalent
    /// to `value` and whose `second` member is `true` if a new element was
    /// inserted, and `false` otherwise.  If an exception is thrown, this set
    /// is unchanged.
    bsl::pair<const_iterator, bool> insert(bslmf::MovableRef<KEY> value);

    /// Insert the specified `value` into this set as if by
    /// `insert(value).first`, and return an iterator referring to the
    /// element equivalent to `value`.  The specified `hint` is ignored;
    /// this overload is provided for compatibility with `bsl::inserter`.
    const_iterator insert(const_iterator hint, const KEY& value);

    /// Insert the specified `value`, moved, into this set as if by
    /// `insert(MovableRef<KEY>)`, and return an iterator referring to the
    /// element equivalent to `value`.  The specified `hint` is ignored.
    const_iterator insert(const_iterator         hint,
                          bslmf::MovableRef<KEY> value);

    /// Insert into this set, in order, each key in the input iterator range
    /// specified by `first` through `last` (including `first`, excluding
    /// `last`), as if by `insert(*it)`.  The behavior is undefined unless
    /// `[first, last)` is a valid range.
    template <class INPUT_ITERATOR>
    void insert(INPUT_ITERATOR first, INPUT_ITERATOR last);

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
    /// Insert into this set, in order, each key in the specified `values`,
    /// as if by `insert(key)`.
    void insert(bsl::initializer_list<KEY> values);
#endif

    /// Move the element at the specified `position` to the back of the
    /// iteration order, regardless of the ordering policy.  The behavior is
    /// undefined unless `position` refers to an element in this set.
    void moveToBack(const_iterator position);

    /// Move the element at the specified `position` to the front of the
    /// iteration order, regardless of the ordering policy.  The behavior is
    /// undefined unless `position` refers to an element in this set.
    void moveToFront(const_iterator position);

    /// Remove the last element in the iteration order.  The behavior is
    /// undefined unless this set is not empty.
    void pop_back();

    /// Remove the first element in the iteration order (the oldest, in the
    /// sense of the ordering policy).  The behavior is undefined unless this
    /// set is not empty.
    void pop_front();

    /// Change the number of buckets of this set to the smallest valid value
    /// not less than the specified `minimumNumBuckets` and not less than
    /// `size()`.  If both `minimumNumBuckets` and `size()` are 0, release
    /// the bucket array.  No iterator is invalidated and the order is
    /// unchanged.  If an exception is thrown, this set is unchanged.
    void rehash(bsl::size_t minimumNumBuckets);

    /// Ensure that this set can hold the specified `numElements` without
    /// rehashing.  If an exception is thrown, this set is unchanged.
    void reserve(bsl::size_t numElements);

                             // Aspects

    /// Exchange the value, ordering policy, and functors of this object with
    /// those of the specified `other` object.  The behavior is undefined
    /// unless `get_allocator() == other.get_allocator()`.
    void swap(LinkedHashSet& other);

    // ACCESSORS

    /// Return a reference providing non-modifiable access to the last
    /// element in the iteration order.  The behavior is undefined unless
    /// this set is not empty.
    const KEY& back() const;

    /// Return an iterator referring to the first element in the iteration
    /// order, or `end()` if this set is empty.
    const_iterator begin() const;

    /// Return the number of buckets of this set.
    bsl::size_t bucket_count() const;

    /// Return an iterator referring to the first element in the iteration
    /// order, or `cend()` if this set is empty.
    const_iterator cbegin() const;

    /// Return an iterator referring to the past-the-end position.
    const_iterator cend() const;

    /// Return `true` if this set contains an element equivalent to the
    /// specified `key`, and `false` otherwise.  This method never reorders
    /// the set.
    bool contains(const KEY& key) const;

    /// Return the number of elements equivalent to the specified `key`
    /// (0 or 1).  This method never reorders the set.
    bsl::size_t count(const KEY& key) const;

    /// Return a reverse iterator referring to the last element in the
    /// iteration order, or `crend()` if this set is empty.
    const_reverse_iterator crbegin() const;

    /// Return a reverse iterator referring to the position before the first
    /// element in the iteration order.
    const_reverse_iterator crend() const;

    /// Return `true` if this set contains no elements, and `false`
    /// otherwise.
    bool empty() const;

    /// Return an iterator referring to the past-the-end position.
    const_iterator end() const;

    /// Return a pair of iterators delimiting the (zero or one) elements
    /// equivalent to the specified `key`.  This method never reorders the
    /// set.
    bsl::pair<const_iterator, const_iterator> equal_range(
                                                         const KEY& key) const;

    /// Return an iterator referring to the element equivalent to the
    /// specified `key`, or `end()` if there is no such element.  This
    /// method never reorders the set.
    const_iterator find(const KEY& key) const;

    /// Return a reference providing non-modifiable access to the first
    /// element in the iteration order (the oldest, in the sense of the
    /// ordering policy).  The behavior is undefined unless this set is not
    /// empty.
    const KEY& front() const;

    /// Return the allocator used by this set to supply memory.
    allocator_type get_allocator() const;

    /// Return (a copy of) the hash functor used by this set.
    HASH hash_function() const;

    /// Return (a copy of) the key-equality functor used by this set.
    EQUAL key_eq() const;

    /// Return the ratio of `size()` to `bucket_count()`, or 0 if
    /// `bucket_count()` is 0.
    float load_factor() const;

    /// Return the maximum load factor of this set, which is fixed at 1.0.
    float max_load_factor() const;

    /// Return the ordering policy of this set.
    OrderingPolicy orderingPolicy() const;

    /// Return an iterator referring to the element equivalent to the
    /// specified `key`, or `end()` if there is no such element.  This
    /// method never reorders the set, regardless of the ordering policy.
    const_iterator peek(const KEY& key) const;

    /// Return a reverse iterator referring to the last element in the
    /// iteration order, or `rend()` if this set is empty.
    const_reverse_iterator rbegin() const;

    /// Return a reverse iterator referring to the position before the first
    /// element in the iteration order.
    const_reverse_iterator rend() const;

    /// Return the number of elements in this set.
    bsl::size_t size() const;

                             // Aspects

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
    /// valid on entry, this operation has no effect.  Note that the
    /// elements are printed in iteration order, and the format is not fully
    /// specified and can change without notice.
    bsl::ostream& print(bsl::ostream& stream,
                        int           level          = 0,
                        int           spacesPerLevel = 4) const;
};

// FREE OPERATORS

/// Return `true` if the specified `lhs` and `rhs` objects have the same
/// value, and `false` otherwise.  Two `LinkedHashSet` objects have the same
/// value if they have the same size and the elements at each position of
/// their iteration orders compare equal using `operator==`.  Note that the
/// ordering policies and functors are not compared.
template <class KEY, class HASH, class EQUAL>
bool operator==(const LinkedHashSet<KEY, HASH, EQUAL>& lhs,
                const LinkedHashSet<KEY, HASH, EQUAL>& rhs);

/// Return `true` if the specified `lhs` and `rhs` objects do not have the
/// same value, and `false` otherwise.  Two `LinkedHashSet` objects do not
/// have the same value if they do not have the same size or the elements at
/// some position of their iteration orders do not compare equal.
template <class KEY, class HASH, class EQUAL>
bool operator!=(const LinkedHashSet<KEY, HASH, EQUAL>& lhs,
                const LinkedHashSet<KEY, HASH, EQUAL>& rhs);

/// Write the value of the specified `set` to the specified output `stream`
/// in a single-line format, and return a reference providing modifiable
/// access to `stream`.  If `stream` is not valid on entry, this operation
/// has no effect.  Note that this human-readable format is not fully
/// specified and can change without notice.
template <class KEY, class HASH, class EQUAL>
bsl::ostream& operator<<(bsl::ostream&                          stream,
                         const LinkedHashSet<KEY, HASH, EQUAL>& set);

// FREE FUNCTIONS

/// Exchange the values of the specified `a` and `b` objects.  This function
/// provides the no-throw exception-safety guarantee if the two objects were
/// created with the same allocator and the basic guarantee otherwise.
template <class KEY, class HASH, class EQUAL>
void swap(LinkedHashSet<KEY, HASH, EQUAL>& a,
          LinkedHashSet<KEY, HASH, EQUAL>& b);

// ============================================================================
//                             INLINE DEFINITIONS
// ============================================================================

                      // -----------------------------
                      // struct LinkedHashSet_EntryUtil
                      // -----------------------------

// CLASS METHODS
template <class KEY>
inline
const KEY& LinkedHashSet_EntryUtil<KEY>::key(const KEY& entry)
{
    return entry;
}

                           // -------------------
                           // class LinkedHashSet
                           // -------------------

// CREATORS
template <class KEY, class HASH, class EQUAL>
inline
LinkedHashSet<KEY, HASH, EQUAL>::LinkedHashSet()
: d_impl()
{
}

template <class KEY, class HASH, class EQUAL>
inline
LinkedHashSet<KEY, HASH, EQUAL>::LinkedHashSet(
                                               const allocator_type& allocator)
: d_impl(allocator)
{
}

template <class KEY, class HASH, class EQUAL>
inline
LinkedHashSet<KEY, HASH, EQUAL>::LinkedHashSet(
                                       OrderingPolicy        ordering,
                                       const allocator_type& allocator)
: d_impl(ordering, 0, HASH(), EQUAL(), allocator)
{
}

template <class KEY, class HASH, class EQUAL>
inline
LinkedHashSet<KEY, HASH, EQUAL>::LinkedHashSet(
                                       OrderingPolicy        ordering,
                                       bsl::size_t           capacity,
                                       const allocator_type& allocator)
: d_impl(ordering, capacity, HASH(), EQUAL(), allocator)
{
}

template <class KEY, class HASH, class EQUAL>
inline
LinkedHashSet<KEY, HASH, EQUAL>::LinkedHashSet(
                                       OrderingPolicy        ordering,
                                       bsl::size_t           capacity,
                                       const HASH&           hash,
                                       const allocator_type& allocator)
: d_impl(ordering, capacity, hash, EQUAL(), allocator)
{
}

template <class KEY, class HASH, class EQUAL>
inline
LinkedHashSet<KEY, HASH, EQUAL>::LinkedHashSet(
                                       OrderingPolicy        ordering,
                                       bsl::size_t           capacity,
                                       const HASH&           hash,
                                       const EQUAL&          equal,
                                       const allocator_type& allocator)
: d_impl(ordering, capacity, hash, equal, allocator)
{
}

template <class KEY, class HASH, class EQUAL>
template <class INPUT_ITERATOR>
inline
LinkedHashSet<KEY, HASH, EQUAL>::LinkedHashSet(
                                       INPUT_ITERATOR        first,
                                       INPUT_ITERATOR        last,
                                       const allocator_type& allocator)
: d_impl(allocator)
{
    insert(first, last);
}

template <class KEY, class HASH, class EQUAL>
template <class INPUT_ITERATOR>
inline
LinkedHashSet<KEY, HASH, EQUAL>::LinkedHashSet(
                                       INPUT_ITERATOR        first,
                                       INPUT_ITERATOR        last,
                                       OrderingPolicy        ordering,
                                       const allocator_type& allocator)
: d_impl(ordering, 0, HASH(), EQUAL(), allocator)
{
    insert(first, last);
}

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
template <class KEY, class HASH, class EQUAL>
inline
LinkedHashSet<KEY, HASH, EQUAL>::LinkedHashSet(
                                  bsl::initializer_list<KEY> values,
                                  const allocator_type&      allocator)
: d_impl(allocator)
{
    insert(values.begin(), values.end());
}

template <class KEY, class HASH, class EQUAL>
inline
LinkedHashSet<KEY, HASH, EQUAL>::LinkedHashSet(
                                  bsl::initializer_list<KEY> values,
                                  OrderingPolicy             ordering,
                                  const allocator_type&      allocator)
: d_impl(ordering, 0, HASH(), EQUAL(), allocator)
{
    insert(values.begin(), values.end());
}
#endif

template <class KEY, class HASH, class EQUAL>
inline
LinkedHashSet<KEY, HASH, EQUAL>::LinkedHashSet(
                                       const LinkedHashSet&  original,
                                       const allocator_type& allocator)
: d_impl(original.d_impl, allocator)
{
}

template <class KEY, class HASH, class EQUAL>
inline
LinkedHashSet<KEY, HASH, EQUAL>::LinkedHashSet(
                                     bslmf::MovableRef<LinkedHashSet> original)
: d_impl(MoveUtil::move(MoveUtil::access(original).d_impl))
{
}

template <class KEY, class HASH, class EQUAL>
inline
LinkedHashSet<KEY, HASH, EQUAL>::LinkedHashSet(
                                bslmf::MovableRef<LinkedHashSet> original,
                                const allocator_type&            allocator)
: d_impl(MoveUtil::move(MoveUtil::access(original).d_impl), allocator)
{
}

template <class KEY, class HASH, class EQUAL>
inline
LinkedHashSet<KEY, HASH, EQUAL>::~LinkedHashSet()
{
}

// MANIPULATORS
template <class KEY, class HASH, class EQUAL>
inline
LinkedHashSet<KEY, HASH, EQUAL>&
LinkedHashSet<KEY, HASH, EQUAL>::operator=(const LinkedHashSet& rhs)
{
    d_impl = rhs.d_impl;
    return *this;
}

template <class KEY, class HASH, class EQUAL>
inline
LinkedHashSet<KEY, HASH, EQUAL>&
LinkedHashSet<KEY, HASH, EQUAL>::operator=(
                                          bslmf::MovableRef<LinkedHashSet> rhs)
{
    d_impl = MoveUtil::move(MoveUtil::access(rhs).d_impl);
    return *this;
}

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
template <class KEY, class HASH, class EQUAL>
inline
LinkedHashSet<KEY, HASH, EQUAL>&
LinkedHashSet<KEY, HASH, EQUAL>::operator=(bsl::initializer_list<KEY> values)
{
    LinkedHashSet other(orderingPolicy(),
                        0,
                        hash_function(),
                        key_eq(),
                        get_allocator());
    other.insert(values.begin(), values.end());
    swap(other);
    return *this;
}
#endif

template <class KEY, class HASH, class EQUAL>
inline
void LinkedHashSet<KEY, HASH, EQUAL>::clear()
{
    d_impl.clear();
}

template <class KEY, class HASH, class EQUAL>
inline
bsl::size_t LinkedHashSet<KEY, HASH, EQUAL>::erase(const KEY& key)
{
    return d_impl.erase(key);
}

template <class KEY, class HASH, class EQUAL>
inline
typename LinkedHashSet<KEY, HASH, EQUAL>::const_iterator
LinkedHashSet<KEY, HASH, EQUAL>::erase(const_iterator position)
{
    BSLS_ASSERT_SAFE(position != end());

    return d_impl.erase(position);
}

template <class KEY, class HASH, class EQUAL>
inline
typename LinkedHashSet<KEY, HASH, EQUAL>::const_iterator
LinkedHashSet<KEY, HASH, EQUAL>::erase(const_iterator first,
                                       const_iterator last)
{
    return d_impl.erase(first, last);
}

template <class KEY, class HASH, class EQUAL>
inline
typename LinkedHashSet<KEY, HASH, EQUAL>::const_iterator
LinkedHashSet<KEY, HASH, EQUAL>::find(const KEY& key)
{
    typename ImplType::iterator it = d_impl.find(key);
    if (it != d_impl.end()) {
        d_impl.recordAccess(it);
    }
    return it;
}

template <class KEY, class HASH, class EQUAL>
inline
bsl::pair<typename LinkedHashSet<KEY, HASH, EQUAL>::const_iterator, bool>
LinkedHashSet<KEY, HASH, EQUAL>::insert(const KEY& value)
{
    bsl::pair<typename ImplType::iterator, bool> rc = d_impl.insert(value);
    if (!rc.second) {
        d_impl.recordAccess(rc.first);
    }
    return bsl::pair<const_iterator, bool>(rc.first, rc.second);
}

template <class KEY, class HASH, class EQUAL>
inline
bsl::pair<typename LinkedHashSet<KEY, HASH, EQUAL>::const_iterator, bool>
LinkedHashSet<KEY, HASH, EQUAL>::insert(bslmf::MovableRef<KEY> value)
{
    bsl::pair<typename ImplType::iterator, bool> rc =
                                         d_impl.insert(MoveUtil::move(value));
    if (!rc.second) {
        d_impl.recordAccess(rc.first);
    }
    return bsl::pair<const_iterator, bool>(rc.first, rc.second);
}

template <class KEY, class HASH, class EQUAL>
inline
typename LinkedHashSet<KEY, HASH, EQUAL>::const_iterator
LinkedHashSet<KEY, HASH, EQUAL>::insert(const_iterator, const KEY& value)
{
    return insert(value).first;
}

template <class KEY, class HASH, class EQUAL>
inline
typename LinkedHashSet<KEY, HASH, EQUAL>::const_iterator
LinkedHashSet<KEY, HASH, EQUAL>::insert(const_iterator,
                                        bslmf::MovableRef<KEY> value)
{
    return insert(MoveUtil::move(value)).first;
}

template <class KEY, class HASH, class EQUAL>
template <class INPUT_ITERATOR>
inline
void LinkedHashSet<KEY, HASH, EQUAL>::insert(INPUT_ITERATOR first,
                                             INPUT_ITERATOR last)
{
    for (; first != last; ++first) {
        insert(*first);
    }
}

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
template <class KEY, class HASH, class EQUAL>
inline
void LinkedHashSet<KEY, HASH, EQUAL>::insert(
                                             bsl::initializer_list<KEY> values)
{
    insert(values.begin(), values.end());
}
#endif

template <class KEY, class HASH, class EQUAL>
inline
void LinkedHashSet<KEY, HASH, EQUAL>::moveToBack(const_iterator position)
{
    BSLS_ASSERT_SAFE(position != end());

    d_impl.moveToBack(position);
}

template <class KEY, class HASH, class EQUAL>
inline
void LinkedHashSet<KEY, HASH, EQUAL>::moveToFront(const_iterator position)
{
    BSLS_ASSERT_SAFE(position != end());

    d_impl.moveToFront(position);
}

template <class KEY, class HASH, class EQUAL>
inline
void LinkedHashSet<KEY, HASH, EQUAL>::pop_back()
{
    BSLS_ASSERT_SAFE(!empty());

    d_impl.erase(--d_impl.end());
}

template <class KEY, class HASH, class EQUAL>
inline
void LinkedHashSet<KEY, HASH, EQUAL>::pop_front()
{
    BSLS_ASSERT_SAFE(!empty());

    d_impl.erase(d_impl.begin());
}

template <class KEY, class HASH, class EQUAL>
inline
void LinkedHashSet<KEY, HASH, EQUAL>::rehash(bsl::size_t minimumNumBuckets)
{
    d_impl.rehash(minimumNumBuckets);
}

template <class KEY, class HASH, class EQUAL>
inline
void LinkedHashSet<KEY, HASH, EQUAL>::reserve(bsl::size_t numElements)
{
    d_impl.reserve(numElements);
}

                             // Aspects

template <class KEY, class HASH, class EQUAL>
inline
void LinkedHashSet<KEY, HASH, EQUAL>::swap(LinkedHashSet& other)
{
    BSLS_ASSERT_SAFE(get_allocator() == other.get_allocator());

    d_impl.swap(other.d_impl);
}

// ACCESSORS
template <class KEY, class HASH, class EQUAL>
inline
const KEY& LinkedHashSet<KEY, HASH, EQUAL>::back() const
{
    BSLS_ASSERT_SAFE(!empty());

    return *--d_impl.end();
}

template <class KEY, class HASH, class EQUAL>
inline
typename LinkedHashSet<KEY, HASH, EQUAL>::const_iterator
LinkedHashSet<KEY, HASH, EQUAL>::begin() const
{
    return d_impl.begin();
}

template <class KEY, class HASH, class EQUAL>
inline
bsl::size_t LinkedHashSet<KEY, HASH, EQUAL>::bucket_count() const
{
    return d_impl.bucket_count();
}

template <class KEY, class HASH, class EQUAL>
inline
typename LinkedHashSet<KEY, HASH, EQUAL>::const_iterator
LinkedHashSet<KEY, HASH, EQUAL>::cbegin() const
{
    return d_impl.begin();
}

template <class KEY, class HASH, class EQUAL>
inline
typename LinkedHashSet<KEY, HASH, EQUAL>::const_iterator
LinkedHashSet<KEY, HASH, EQUAL>::cend() const
{
    return d_impl.end();
}

template <class KEY, class HASH, class EQUAL>
inline
bool LinkedHashSet<KEY, HASH, EQUAL>::contains(const KEY& key) const
{
    return d_impl.find(key) != d_impl.end();
}

template <class KEY, class HASH, class EQUAL>
inline
bsl::size_t LinkedHashSet<KEY, HASH, EQUAL>::count(const KEY& key) const
{
    return contains(key) ? 1 : 0;
}

template <class KEY, class HASH, class EQUAL>
inline
typename LinkedHashSet<KEY, HASH, EQUAL>::const_reverse_iterator
LinkedHashSet<KEY, HASH, EQUAL>::crbegin() const
{
    return const_reverse_iterator(end());
}

template <class KEY, class HASH, class EQUAL>
inline
typename LinkedHashSet<KEY, HASH, EQUAL>::const_reverse_iterator
LinkedHashSet<KEY, HASH, EQUAL>::crend() const
{
    return const_reverse_iterator(begin());
}

template <class KEY, class HASH, class EQUAL>
inline
bool LinkedHashSet<KEY, HASH, EQUAL>::empty() const
{
    return 0 == d_impl.size();
}

template <class KEY, class HASH, class EQUAL>
inline
typename LinkedHashSet<KEY, HASH, EQUAL>::const_iterator
LinkedHashSet<KEY, HASH, EQUAL>::end() const
{
    return d_impl.end();
}

template <class KEY, class HASH, class EQUAL>
inline
bsl::pair<typename LinkedHashSet<KEY, HASH, EQUAL>::const_iterator,
          typename LinkedHashSet<KEY, HASH, EQUAL>::const_iterator>
LinkedHashSet<KEY, HASH, EQUAL>::equal_range(const KEY& key) const
{
    const_iterator first = d_impl.find(key);
    const_iterator last  = first;
    if (last != end()) {
        ++last;
    }
    return bsl::pair<const_iterator, const_iterator>(first, last);
}

template <class KEY, class HASH, class EQUAL>
inline
typename LinkedHashSet<KEY, HASH, EQUAL>::const_iterator
LinkedHashSet<KEY, HASH, EQUAL>::find(const KEY& key) const
{
    return d_impl.find(key);
}

template <class KEY, class HASH, class EQUAL>
inline
const KEY& LinkedHashSet<KEY, HASH, EQUAL>::front() const
{
    BSLS_ASSERT_SAFE(!empty());

    return *d_impl.begin();
}

template <class KEY, class HASH, class EQUAL>
inline
typename LinkedHashSet<KEY, HASH, EQUAL>::allocator_type
LinkedHashSet<KEY, HASH, EQUAL>::get_allocator() const
{
    return d_impl.get_allocator();
}

template <class KEY, class HASH, class EQUAL>
inline
HASH LinkedHashSet<KEY, HASH, EQUAL>::hash_function() const
{
    return d_impl.hash_function();
}

template <class KEY, class HASH, class EQUAL>
inline
EQUAL LinkedHashSet<KEY, HASH, EQUAL>::key_eq() const
{
    return d_impl.key_eq();
}

template <class KEY, class HASH, class EQUAL>
inline
float LinkedHashSet<KEY, HASH, EQUAL>::load_factor() const
{
    return d_impl.load_factor();
}

template <class KEY, class HASH, class EQUAL>
inline
float LinkedHashSet<KEY, HASH, EQUAL>::max_load_factor() const
{
    return d_impl.max_load_factor();
}

template <class KEY, class HASH, class EQUAL>
inline
typename LinkedHashSet<KEY, HASH, EQUAL>::OrderingPolicy
LinkedHashSet<KEY, HASH, EQUAL>::orderingPolicy() const
{
    return d_impl.orderingPolicy();
}

template <class KEY, class HASH, class EQUAL>
inline
typename LinkedHashSet<KEY, HASH, EQUAL>::const_iterator
LinkedHashSet<KEY, HASH, EQUAL>::peek(const KEY& key) const
{
    return d_impl.find(key);
}

template <class KEY, class HASH, class EQUAL>
inline
typename LinkedHashSet<KEY, HASH, EQUAL>::const_reverse_iterator
LinkedHashSet<KEY, HASH, EQUAL>::rbegin() const
{
    return const_reverse_iterator(end());
}

template <class KEY, class HASH, class EQUAL>
inline
typename LinkedHashSet<KEY, HASH, EQUAL>::const_reverse_iterator
LinkedHashSet<KEY, HASH, EQUAL>::rend() const
{
    return const_reverse_iterator(begin());
}

template <class KEY, class HASH, class EQUAL>
inline
bsl::size_t LinkedHashSet<KEY, HASH, EQUAL>::size() const
{
    return d_impl.size();
}

                             // Aspects

template <class KEY, class HASH, class EQUAL>
bsl::ostream& LinkedHashSet<KEY, HASH, EQUAL>::print(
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

}  // close package namespace

// FREE OPERATORS
template <class KEY, class HASH, class EQUAL>
inline
bool bdlc::operator==(const LinkedHashSet<KEY, HASH, EQUAL>& lhs,
                      const LinkedHashSet<KEY, HASH, EQUAL>& rhs)
{
    return lhs.d_impl == rhs.d_impl;
}

template <class KEY, class HASH, class EQUAL>
inline
bool bdlc::operator!=(const LinkedHashSet<KEY, HASH, EQUAL>& lhs,
                      const LinkedHashSet<KEY, HASH, EQUAL>& rhs)
{
    return !(lhs == rhs);
}

template <class KEY, class HASH, class EQUAL>
inline
bsl::ostream& bdlc::operator<<(bsl::ostream&                          stream,
                               const LinkedHashSet<KEY, HASH, EQUAL>& set)
{
    return set.print(stream, 0, -1);
}

// FREE FUNCTIONS
template <class KEY, class HASH, class EQUAL>
inline
void bdlc::swap(LinkedHashSet<KEY, HASH, EQUAL>& a,
                LinkedHashSet<KEY, HASH, EQUAL>& b)
{
    if (a.get_allocator() == b.get_allocator()) {
        a.swap(b);
        return;                                                       // RETURN
    }

    LinkedHashSet<KEY, HASH, EQUAL> futureA(b, a.get_allocator());
    LinkedHashSet<KEY, HASH, EQUAL> futureB(a, b.get_allocator());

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
