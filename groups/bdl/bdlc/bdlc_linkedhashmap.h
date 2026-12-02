// bdlc_linkedhashmap.h                                               -*-C++-*-
#ifndef INCLUDED_BDLC_LINKEDHASHMAP
#define INCLUDED_BDLC_LINKEDHASHMAP

#include <bsls_ident.h>
BSLS_IDENT("$Id: $")

//@PURPOSE: Provide a hash map with a predictable, policy-driven element order.
//
//@CLASSES:
//   bdlc::LinkedHashMap: hash map whose iteration order is a linked list
//
//@SEE_ALSO: bdlc_linkedhashset, bdlc_linkedhashtable, bdlc_flathashmap
//
//@DESCRIPTION: This component defines a single class template,
// `bdlc::LinkedHashMap`, that implements an unordered map from unique keys to
// values whose iteration order is defined by a doubly-linked list through its
// elements (similar to Java's `LinkedHashMap`).  Lookup, insertion, and
// erasure take expected constant time, and iteration visits the elements in
// the order defined by an *ordering policy* selected at construction.  The
// policies are enumerated by `bdlc::LinkedHashTableOrdering::Enum`:
//
// ```
// Policy                Existing element moved to the back by ...
// --------------------  ---------------------------------------------------
// e_INSERTION_ORDER     nothing (the order is the order of first insertion)
// e_WRITE_ORDER         a *write*
// e_ACCESS_ORDER        a *write* or an *access* (LRU order)
// ```
// Regardless of the policy, a new element is placed at the back, and
// `moveToBack` and `moveToFront` explicitly reorder an element.  The
// operations on an *existing* element are classified as follows:
//
// ```
// Operation on an existing key       Classification
// ---------------------------------  ----------------------------------------
// insert_or_assign                   write
// operator[]                         write (it returns a reference offering
//                                    modifiable access and is normally used
//                                    to assign)
// insert (the key is present)        access (the value is not changed)
// find (non-`const`)                 access
// at (non-`const`)                   access
// peek, contains, count,             none (never reorders)
// equal_range, `const` find/at
// ```
//
// The front of the list is the oldest element (in the sense of the policy),
// available from `front()` and removed by `pop_front()`.  With
// `e_ACCESS_ORDER`, the front is the least recently used element, which makes
// the map a building block for LRU caches.  Note that the non-`const`
// overloads of `find` and `at` are *manipulators*: use `peek` (which returns
// a mutable iterator from a non-`const` map) to look up an element, and even
// modify its value, without reordering.
//
// An instantiation of `bdlc::LinkedHashMap` is an allocator-aware,
// value-semantic type whose salient attributes are its size and the sequence
// of its (key, value) pairs in iteration order.  Note that, unlike for
// `bsl::unordered_map`, two maps holding the same pairs in a different order
// do not have the same value.  The ordering policy, the hash and equality
// functors, the number of buckets, and the allocator are not salient
// attributes.  In particular, when comparing element values for equality
// between two different `bdlc::LinkedHashMap` objects, the elements are
// compared using `operator==`.
//
///Interface Differences with `bsl::unordered_map`
///-----------------------------------------------
// `bdlc::LinkedHashMap` provides most of the interface of
// `bsl::unordered_map`, with these differences:
//
//: o Iteration order is defined by the ordering policy (see above), and the
//:   iterators are bidirectional.  `find`, `at`, `insert`, and `operator[]`
//:   may reorder the map.
//:
//: o `operator==` compares the elements in order.
//:
//: o The maximum load factor is fixed at 1.0, and there is no bucket
//:   interface other than `bucket_count`.
//:
//: o There are no variadic `emplace` and `try_emplace` methods.
//:
//: o The extra members `front`, `back`, `pop_front`, `pop_back`,
//:   `moveToBack`, `moveToFront`, `peek`, and `orderingPolicy` are provided.
//:
//: o Allocator use follows the bsl-AA model (`bsl::allocator<>`); the
//:   allocator propagation traits are not present.
//
///Requirements on `KEY`, `VALUE`, `HASH`, and `EQUAL`
///---------------------------------------------------
// The template parameter types `KEY` and `VALUE` must be copy or move
// constructible.  `VALUE` must be default constructible to use
// `operator[]`, and assignable to use `insert_or_assign`.  Both must be
// equality-comparable to use `operator==` and `operator!=`.  `HASH` and
// `EQUAL` must be copy-constructible function objects (and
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
// `find`, `at`, `insert`, `insert_or_assign`, and `operator[]`) do not
// invalidate any iterator, pointer, or reference.  Erasing an element
// invalidates only iterators, pointers, and references to that element.
// `clear` and assignment invalidate all of them, and `swap` and the move
// operations invalidate the past-the-end iterator.  Note that reordering an
// element changes where its iterator is in the iteration sequence, so a loop
// that reorders the elements it visits may visit an element twice; use
// `peek` inside such a loop.
//
///Exception Safety
///----------------
// `bdlc::LinkedHashMap` is exception neutral.  Inserting a single element
// (including through `operator[]` and `insert_or_assign`), `rehash`,
// `reserve`, and copy assignment provide the strong exception safety
// guarantee (see {`bsldoc_glossary`|Strong Guarantee}), except that an
// exception thrown by the assignment of `VALUE` in `insert_or_assign` leaves
// the value in the state the assignment left it.  The other methods provide
// the basic guarantee.  Erasure, reordering, and `swap` of objects using the
// same allocator do not throw unless the hash or equality functor throws.
//
///Performance
///-----------
// `bdlc::LinkedHashMap` is meant for maps whose iteration order matters,
// and above all for LRU caches and other structures that repeatedly move an
// element to one end and remove elements from the other.  For that use it
// replaces the usual combination of a `bsl::unordered_map` and a `bsl::list`
// (the design of `bdlcc::Cache`): each element is one node holding the list
// links, the bucket link, the cached hash code, and the (key, value) pair,
// so it allocates once per element instead of twice, stores each key once,
// and moves an element to the back by relinking four pointers.  When the
// order of the elements does not matter, prefer `bsl::unordered_map` (or
// `bdlc::FlatHashMap`, which is faster and smaller still): a
// `bdlc::LinkedHashMap` element is about 5 to 7 bytes larger than a
// `bsl::unordered_map` element, and, unlike `bsl::unordered_map`, the map
// allocates each node separately rather than from a pool.
//
// The test driver's case -1 measures the map against `bsl::unordered_map`
// and against the `bsl::unordered_map` + `bsl::list` design, with
// `bsls::Types::Uint64` and 20-character `bsl::string` keys and `Uint64`
// values.  On an ARM64 machine (Qualcomm, 12 cores, Linux under WSL2, gcc
// 13.3 with `-O2`) the results, in nanoseconds per operation, were:
// ```
//                         Uint64 keys              string keys
// n = 100,000           Linked unordered  +list  Linked unordered  +list
// --------------------  ------ --------- ------  ------ --------- ------
// insert                    47       128    153      77       205    265
// find hit (no reorder)      9        12      -      67        40      -
// find hit, to back         12         -     14      75         -    164
// find miss                 19        17      -      53        47      -
// erase                     58        94    156     149       191    202
// LRU cache operation       35         -     86      84         -    178
// bytes per element         59        54     86      99        94    166
//
// n = 1,000,000         Linked unordered  +list  Linked unordered  +list
// --------------------  ------ --------- ------  ------ --------- ------
// insert                   121       271    405     239       469    729
// find hit (no reorder)     29        50      -     241       142      -
// find hit, to back         44         -     61     365         -    430
// find miss                 34        42      -     139       120      -
// erase                    132       225    283     244       445    393
// LRU cache operation      114         -    233     343         -    568
// bytes per element         56        50     82      96        90    162
// ```
// The "LRU cache operation" is a lookup that moves a hit to the back and,
// on a miss, evicts the front when the cache (of capacity `n / 2`) is full
// and inserts the key, with keys drawn so that about 60% of the lookups
// hit.  For this workload `bdlc::LinkedHashMap` was 1.7 to 2.8 times as
// fast as the `bsl::unordered_map` + `bsl::list` design at every size
// measured (1,000 to 1,000,000 elements), and used about 30% (`Uint64`
// keys) to 40% (`string` keys) less memory.  Insertion and erasure were
// also faster than with `bsl::unordered_map`, and iteration (which follows
// the list) was much faster in large maps.  Lookups of `string` keys that
// do not reorder were sometimes slower than with `bsl::unordered_map` (up to
// 1.7 times, at 100,000 and 1,000,000 elements); in a separate test with the
// two maps built at the same time they were 10-20% faster, so the
// difference depends on where the nodes are in memory rather than on the
// lookup itself.
//
///Usage
///-----
// In this section we show intended use of this component.
//
///Example 1: A Least-Recently-Used Cache
/// - - - - - - - - - - - - - - - - - - -
// Suppose we have an expensive function that maps a user identifier to a
// display name, and we want to cache its results for at most 3 users, evicting
// the least recently used entry when the cache is full.
//
// First, we define the expensive function (here, a trivial stand-in that
// counts its calls):
// ```
// static int numLookups = 0;
//
// /// Return the display name of the specified `userId`.
// bsl::string lookUpDisplayName(int userId)
// {
//     ++numLookups;
//     return bsl::string(static_cast<bsl::size_t>(userId % 26),
//                        static_cast<char>('a' + userId % 26));
// }
// ```
// Then, we define the cache type and a function that uses it.  `find` on a
// map using `e_ACCESS_ORDER` moves the found element to the back, and a new
// element is inserted at the back, so the front is always the least recently
// used element:
// ```
// typedef bdlc::LinkedHashMap<int, bsl::string> NameCache;
//
// /// Return the display name of the specified `userId`, using the specified
// /// `cache` (holding at most the specified `capacity` elements) to avoid
// /// calling `lookUpDisplayName` if possible.
// const bsl::string& displayName(NameCache   *cache,
//                                int          userId,
//                                bsl::size_t  capacity)
// {
//     NameCache::iterator it = cache->find(userId);
//     if (cache->end() != it) {
//         return it->second;                                        // RETURN
//     }
//
//     if (cache->size() == capacity) {
//         cache->pop_front();
//     }
//     return cache->insert(NameCache::value_type(
//                                                userId,
//                                                lookUpDisplayName(userId)))
//                                                           .first->second;
// }
// ```
// Next, we create a cache:
// ```
// bslma::TestAllocator oa("object", veryVeryVeryVerbose);
//
// NameCache cache(bdlc::LinkedHashTableOrdering::e_ACCESS_ORDER, &oa);
// ```
// Then, we look up some names:
// ```
// assert("b"   == displayName(&cache, 1, 3));
// assert("cc"  == displayName(&cache, 2, 3));
// assert("ddd" == displayName(&cache, 3, 3));
// assert(3     == numLookups);
//
// assert("b"   == displayName(&cache, 1, 3));   // hit; 1 is most recent
// assert(3     == numLookups);
//
// assert("eeee" == displayName(&cache, 4, 3));  // miss; evicts 2
// assert(4      == numLookups);
// ```
// Now, we verify the content of the cache, from least to most recently used,
// using `peek`, which (unlike `find`) does not change the order:
// ```
// assert(3 == cache.size());
// assert(3 == cache.front().first);
// assert(4 == cache.back().first);
// assert(cache.end() == cache.peek(2));
// assert(cache.end() != cache.peek(3));
// assert(3 == cache.front().first);             // `peek` did not reorder
// ```
//
///Example 2: Iterating in the Order of the Most Recent Update
/// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
// Suppose we keep the latest reading of each of several sensors, and want to
// report them from the one updated least recently to the one updated most
// recently.  Reading the values must not change the order, but updating them
// must.  The `e_WRITE_ORDER` policy provides exactly that.
//
// First, we create a map using the write-order policy:
// ```
// bdlc::LinkedHashMap<bsl::string, double> readings(
//                                bdlc::LinkedHashTableOrdering::e_WRITE_ORDER,
//                                &oa);
// ```
// Then, we record readings for three sensors:
// ```
// readings.insert_or_assign("north", 1.5);
// readings.insert_or_assign("south", 2.5);
// readings.insert_or_assign("east",  3.5);
// ```
// Next, we read a value with `find`, which, under `e_WRITE_ORDER`, does not
// reorder:
// ```
// assert(1.5 == readings.find("north")->second);
// assert("north" == readings.front().first);
// ```
// Then, we update the "north" sensor, which moves it to the back:
// ```
// readings.insert_or_assign("north", 1.75);
// ```
// Finally, we print the readings in update order:
// ```
// bsl::ostringstream os(&oa);
// for (bdlc::LinkedHashMap<bsl::string, double>::const_iterator
//                                                  it  = readings.begin();
//                                                  it != readings.end();
//                                                ++it) {
//     os << it->first << '=' << it->second << ' ';
// }
// assert("south=2.5 east=3.5 north=1.75 " == os.str());
// ```

#include <bdlscm_version.h>

#include <bdlc_linkedhashtable.h>

#include <bslalg_hasstliterators.h>

#include <bslim_printer.h>

#include <bslma_bslallocator.h>
#include <bslma_constructionutil.h>
#include <bslma_destructorguard.h>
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
#include <bslstl_iterator.h>
#include <bslstl_pair.h>
#include <bslstl_stdexceptutil.h>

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
          class HASH  = bsl::hash<KEY>,
          class EQUAL = bsl::equal_to<KEY> >
class LinkedHashMap;

template <class KEY, class VALUE, class HASH, class EQUAL>
bool operator==(const LinkedHashMap<KEY, VALUE, HASH, EQUAL>& lhs,
                const LinkedHashMap<KEY, VALUE, HASH, EQUAL>& rhs);

                      // =============================
                      // struct LinkedHashMap_EntryUtil
                      // =============================

/// This utility provides the key of a `LinkedHashMap` entry, which is the
/// `first` member of the entry.
template <class KEY, class ENTRY>
struct LinkedHashMap_EntryUtil {

    // CLASS METHODS

    /// Return the `first` member of the specified `entry`.
    static const KEY& key(const ENTRY& entry);
};

                           // ===================
                           // class LinkedHashMap
                           // ===================

/// This class template implements a value-semantic container mapping unique
/// keys of (template parameter) type `KEY` to values of (template parameter)
/// type `VALUE`, iterated in the order defined by an ordering policy.  The
/// (template parameter) type `HASH` is a functor providing the hash value
/// of a `KEY`, and the (template parameter) type `EQUAL` is a functor
/// providing the equivalence of two `KEY` objects.  See {Requirements on
/// `KEY`, `VALUE`, `HASH`, and `EQUAL`}.
template <class KEY, class VALUE, class HASH, class EQUAL>
class LinkedHashMap {

  public:
    // PUBLIC TYPES
    typedef bsl::pair<const KEY, VALUE>             value_type;

  private:
    // PRIVATE TYPES

    /// This is the underlying implementation class.
    typedef LinkedHashTable<KEY,
                            value_type,
                            LinkedHashMap_EntryUtil<KEY, value_type>,
                            HASH,
                            EQUAL> ImplType;

    typedef bslmf::MovableRefUtil  MoveUtil;

    // DATA
    ImplType d_impl;  // underlying linked hash table

    // FRIENDS
    friend bool operator==<>(const LinkedHashMap&, const LinkedHashMap&);

    // PRIVATE MANIPULATORS

    /// Return an iterator referring to the element having the specified
    /// `key` (whose hash code is the specified `hashCode`), inserting, at
    /// the back, an element having `key` (moved from the specified
    /// `keySource`) and a default-constructed value if there is no such
    /// element; if the element existed, record a write.
    template <class KEY_SOURCE>
    typename ImplType::iterator findOrInsertDefault(
                      const KEY&                                    key,
                      bsl::size_t                                   hashCode,
                      BSLS_COMPILERFEATURES_FORWARD_REF(KEY_SOURCE) keySource);

  public:
    // PUBLIC TYPES
    typedef KEY                                     key_type;
    typedef VALUE                                   mapped_type;
    typedef bsl::size_t                             size_type;
    typedef bsl::ptrdiff_t                          difference_type;
    typedef HASH                                    hasher;
    typedef EQUAL                                   key_equal;
    typedef bsl::allocator<>                        allocator_type;
    typedef value_type&                             reference;
    typedef const value_type&                       const_reference;
    typedef value_type                             *pointer;
    typedef const value_type                       *const_pointer;
    typedef typename ImplType::iterator             iterator;
    typedef typename ImplType::const_iterator       const_iterator;
    typedef bsl::reverse_iterator<iterator>         reverse_iterator;
    typedef bsl::reverse_iterator<const_iterator>   const_reverse_iterator;
    typedef LinkedHashTableOrdering::Enum           OrderingPolicy;

    // TRAITS
    BSLMF_NESTED_TRAIT_DECLARATION(LinkedHashMap, bslma::UsesBslmaAllocator);
    BSLMF_NESTED_TRAIT_DECLARATION(LinkedHashMap, bslalg::HasStlIterators);

    // CREATORS

    /// Create an empty map using the `e_INSERTION_ORDER` policy.
    /// Optionally specify an `allocator` (e.g., the address of a
    /// `bslma::Allocator` object) to supply memory; otherwise, the default
    /// allocator is used.  No memory is allocated.
    LinkedHashMap();
    explicit LinkedHashMap(const allocator_type& allocator);

    /// Create an empty map using the specified `ordering` policy.
    /// Optionally specify a `capacity` indicating the number of elements
    /// the map can hold without rehashing; if `capacity` is not supplied or
    /// is 0, no memory is allocated.  Optionally specify a `hash` functor;
    /// otherwise, a default-constructed `HASH` is used.  Optionally specify
    /// an `equal` functor; otherwise, a default-constructed `EQUAL` is
    /// used.  Optionally specify an `allocator` (e.g., the address of a
    /// `bslma::Allocator` object) to supply memory; otherwise, the default
    /// allocator is used.  The behavior is undefined unless `ordering` is a
    /// valid enumerator.
    explicit LinkedHashMap(
                    OrderingPolicy        ordering,
                    const allocator_type& allocator = allocator_type());
    LinkedHashMap(OrderingPolicy        ordering,
                  bsl::size_t           capacity,
                  const allocator_type& allocator = allocator_type());
    LinkedHashMap(OrderingPolicy        ordering,
                  bsl::size_t           capacity,
                  const HASH&           hash,
                  const allocator_type& allocator = allocator_type());
    LinkedHashMap(OrderingPolicy        ordering,
                  bsl::size_t           capacity,
                  const HASH&           hash,
                  const EQUAL&          equal,
                  const allocator_type& allocator = allocator_type());

    /// Create a map using the `e_INSERTION_ORDER` policy, or the optionally
    /// specified `ordering` policy, and insert the elements in the input
    /// iterator range specified by `first` through `last` (including
    /// `first`, excluding `last`), in order.  Optionally specify an
    /// `allocator` (e.g., the address of a `bslma::Allocator` object) to
    /// supply memory; otherwise, the default allocator is used.  The
    /// behavior is undefined unless `[first, last)` is a valid range.  Note
    /// that an element whose key is equivalent to that of an earlier element
    /// in the range is not inserted, and is treated as an access of the
    /// earlier element.
    template <class INPUT_ITERATOR>
    LinkedHashMap(INPUT_ITERATOR        first,
                  INPUT_ITERATOR        last,
                  const allocator_type& allocator = allocator_type());
    template <class INPUT_ITERATOR>
    LinkedHashMap(INPUT_ITERATOR        first,
                  INPUT_ITERATOR        last,
                  OrderingPolicy        ordering,
                  const allocator_type& allocator = allocator_type());

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
    /// Create a map using the `e_INSERTION_ORDER` policy, or the optionally
    /// specified `ordering` policy, and insert the specified `values` in
    /// order.  Optionally specify an `allocator` (e.g., the address of a
    /// `bslma::Allocator` object) to supply memory; otherwise, the default
    /// allocator is used.  Note that an element whose key is equivalent to
    /// that of an earlier element in `values` is not inserted, and is
    /// treated as an access of the earlier element.
    LinkedHashMap(
               bsl::initializer_list<value_type> values,
               const allocator_type&             allocator = allocator_type());
    LinkedHashMap(
               bsl::initializer_list<value_type> values,
               OrderingPolicy                    ordering,
               const allocator_type&             allocator = allocator_type());
#endif

    /// Create a map having the same value, ordering policy, and functors as
    /// the specified `original` object.  Optionally specify an `allocator`
    /// (e.g., the address of a `bslma::Allocator` object) to supply memory;
    /// otherwise, the default allocator is used.
    LinkedHashMap(const LinkedHashMap&  original,
                  const allocator_type& allocator = allocator_type());

    /// Create a map having the same value, ordering policy, functors, and
    /// allocator as the specified `original` object.  The contents of
    /// `original` are moved (in constant time) to the new map, and
    /// `original` is left empty.
    LinkedHashMap(bslmf::MovableRef<LinkedHashMap> original);

    /// Create a map having the same value, ordering policy, and functors as
    /// the specified `original` object that uses the specified `allocator`
    /// (e.g., the address of a `bslma::Allocator` object) to supply memory.
    /// If `allocator == original.get_allocator()`, the contents of
    /// `original` are moved (in constant time) and `original` is left
    /// empty; otherwise, the elements of `original` are moved one by one
    /// and `original` is left in a valid but unspecified state.
    LinkedHashMap(bslmf::MovableRef<LinkedHashMap> original,
                  const allocator_type&            allocator);

    /// Destroy this object and each of its elements.
    ~LinkedHashMap();

    // MANIPULATORS

    /// Assign to this object the value, ordering policy, and functors of the
    /// specified `rhs` object, and return a reference providing modifiable
    /// access to this object.  If an exception is thrown, this object is
    /// unchanged.
    LinkedHashMap& operator=(const LinkedHashMap& rhs);

    /// Assign to this object the value, ordering policy, and functors of the
    /// specified `rhs` object, and return a reference providing modifiable
    /// access to this object.  If `get_allocator() == rhs.get_allocator()`,
    /// the contents of `rhs` are moved (in constant time) and `rhs` is left
    /// empty; otherwise, the elements of `rhs` are moved one by one and
    /// `rhs` is left in a valid but unspecified state.
    LinkedHashMap& operator=(bslmf::MovableRef<LinkedHashMap> rhs);

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
    /// Assign to this object the value resulting from clearing this map and
    /// then inserting each element in the specified `values`, in order, and
    /// return a reference providing modifiable access to this object.
    LinkedHashMap& operator=(bsl::initializer_list<value_type> values);
#endif

    /// Return a reference providing modifiable access to the value of the
    /// element having the specified `key`.  If there is no such element,
    /// first insert, at the back, an element having `key` and a
    /// default-constructed `VALUE`; otherwise, treat the call as a *write*
    /// of the existing element (moving it to the back under `e_WRITE_ORDER`
    /// and `e_ACCESS_ORDER`).  If an exception is thrown, this map is
    /// unchanged.
    VALUE& operator[](const KEY& key);

    /// Return a reference providing modifiable access to the value of the
    /// element having the specified `key`.  If there is no such element,
    /// first insert, at the back, an element having `key` (moved) and a
    /// default-constructed `VALUE`; otherwise, leave `key` unchanged and
    /// treat the call as a *write* of the existing element (moving it to the
    /// back under `e_WRITE_ORDER` and `e_ACCESS_ORDER`).  If an exception is
    /// thrown, this map is unchanged.
    VALUE& operator[](bslmf::MovableRef<KEY> key);

    /// Return a reference providing modifiable access to the value of the
    /// element having the specified `key`, and treat the call as an
    /// *access* of the element (moving it to the back under
    /// `e_ACCESS_ORDER`).  Throw `std::out_of_range` if there is no such
    /// element.
    VALUE& at(const KEY& key);

    /// Return a reference providing modifiable access to the last element
    /// in the iteration order.  The behavior is undefined unless this map
    /// is not empty.
    value_type& back();

    /// Return an iterator referring to the first element in the iteration
    /// order, or `end()` if this map is empty.
    iterator begin();

    /// Remove all elements from this map.  Note that the bucket array is
    /// retained.
    void clear();

    /// Return an iterator referring to the past-the-end position.
    iterator end();

    /// Remove from this map the element whose key is equivalent to the
    /// specified `key`, if it exists, and return 1; otherwise, return 0
    /// with no other effect.
    bsl::size_t erase(const KEY& key);

    /// Remove from this map the element at the specified `position`, and
    /// return an iterator referring to the element that followed it in the
    /// iteration order (or `end()`).  The behavior is undefined unless
    /// `position` refers to an element in this map.
    iterator erase(const_iterator position);
    iterator erase(iterator position);

    /// Remove from this map the elements in the iteration range from the
    /// specified `first` up to, but not including, the specified `last`,
    /// and return an iterator referring to the position of `last`.  The
    /// behavior is undefined unless `[first, last)` is a valid range of
    /// this map.
    iterator erase(const_iterator first, const_iterator last);

    /// Return an iterator referring to the element whose key is equivalent
    /// to the specified `key`, or `end()` if there is no such element.  If
    /// the element exists, treat the call as an *access* (moving the
    /// element to the back under `e_ACCESS_ORDER`).  Use `peek` to look up
    /// an element without reordering.
    iterator find(const KEY& key);

    /// Return a reference providing modifiable access to the first element
    /// in the iteration order (the oldest, in the sense of the ordering
    /// policy).  The behavior is undefined unless this map is not empty.
    value_type& front();

    /// Insert a copy of the specified `value` into this map at the back of
    /// the iteration order, if no element with an equivalent key is
    /// present; otherwise, treat the call as an *access* of the existing
    /// element (moving it to the back under `e_ACCESS_ORDER`) and do not
    /// change its value.  Return a pair whose `first` member refers to the
    /// element having the key of `value` and whose `second` member is
    /// `true` if a new element was inserted, and `false` otherwise.  If an
    /// exception is thrown, this map is unchanged.
    bsl::pair<iterator, bool> insert(const value_type& value);

    /// Insert the specified `value`, moved, into this map at the back of
    /// the iteration order, if no element with an equivalent key is
    /// present; otherwise, leave `value` unchanged and treat the call as an
    /// *access* of the existing element (moving it to the back under
    /// `e_ACCESS_ORDER`).  Return a pair whose `first` member refers to the
    /// element having the key of `value` and whose `second` member is
    /// `true` if a new element was inserted, and `false` otherwise.  If an
    /// exception is thrown, this map is unchanged.
    bsl::pair<iterator, bool> insert(bslmf::MovableRef<value_type> value);

    /// Insert the specified `value` into this map as if by
    /// `insert(value).first`, and return an iterator referring to the
    /// element having the key of `value`.  The specified `hint` is ignored;
    /// this overload is provided for compatibility with `bsl::inserter`.
    iterator insert(const_iterator hint, const value_type& value);

    /// Insert the specified `value`, moved, into this map as if by
    /// `insert(MovableRef<value_type>)`, and return an iterator referring
    /// to the element having the key of `value`.  The specified `hint` is
    /// ignored.
    iterator insert(const_iterator                hint,
                    bslmf::MovableRef<value_type> value);

    /// Insert into this map, in order, each element in the input iterator
    /// range specified by `first` through `last` (including `first`,
    /// excluding `last`), as if by `insert(*it)`.  The behavior is undefined
    /// unless `[first, last)` is a valid range.
    template <class INPUT_ITERATOR>
    void insert(INPUT_ITERATOR first, INPUT_ITERATOR last);

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
    /// Insert into this map, in order, each element in the specified
    /// `values`, as if by `insert(element)`.
    void insert(bsl::initializer_list<value_type> values);
#endif

    /// If this map has an element whose key is equivalent to the specified
    /// `key`, assign the specified `obj` (forwarded) to its value and treat
    /// the call as a *write* (moving the element to the back under
    /// `e_WRITE_ORDER` and `e_ACCESS_ORDER`); otherwise, insert, at the
    /// back, an element constructed from `key` and `obj`.  Return a pair
    /// whose `first` member refers to the element having `key` and whose
    /// `second` member is `true` if a new element was inserted, and `false`
    /// otherwise.
    template <class OBJ>
    bsl::pair<iterator, bool> insert_or_assign(
                              const KEY&                             key,
                              BSLS_COMPILERFEATURES_FORWARD_REF(OBJ) obj);

    /// If this map has an element whose key is equivalent to the specified
    /// `key`, assign the specified `obj` (forwarded) to its value, leave
    /// `key` unchanged, and treat the call as a *write* (moving the element
    /// to the back under `e_WRITE_ORDER` and `e_ACCESS_ORDER`); otherwise,
    /// insert, at the back, an element constructed from `key` (moved) and
    /// `obj`.  Return a pair whose `first` member refers to the element
    /// having `key` and whose `second` member is `true` if a new element was
    /// inserted, and `false` otherwise.
    template <class OBJ>
    bsl::pair<iterator, bool> insert_or_assign(
                              bslmf::MovableRef<KEY>                 key,
                              BSLS_COMPILERFEATURES_FORWARD_REF(OBJ) obj);

    /// Move the element at the specified `position` to the back of the
    /// iteration order, regardless of the ordering policy.  The behavior is
    /// undefined unless `position` refers to an element in this map.
    void moveToBack(const_iterator position);

    /// Move the element at the specified `position` to the front of the
    /// iteration order, regardless of the ordering policy.  The behavior is
    /// undefined unless `position` refers to an element in this map.
    void moveToFront(const_iterator position);

    /// Return an iterator referring to the element whose key is equivalent
    /// to the specified `key`, or `end()` if there is no such element.
    /// This method never reorders the map, regardless of the ordering
    /// policy, even though the returned iterator provides modifiable access
    /// to the value.
    iterator peek(const KEY& key);

    /// Remove the last element in the iteration order.  The behavior is
    /// undefined unless this map is not empty.
    void pop_back();

    /// Remove the first element in the iteration order (the oldest, in the
    /// sense of the ordering policy).  The behavior is undefined unless this
    /// map is not empty.
    void pop_front();

    /// Return a reverse iterator referring to the last element in the
    /// iteration order, or `rend()` if this map is empty.
    reverse_iterator rbegin();

    /// Change the number of buckets of this map to the smallest valid value
    /// not less than the specified `minimumNumBuckets` and not less than
    /// `size()`.  If both `minimumNumBuckets` and `size()` are 0, release
    /// the bucket array.  No iterator is invalidated and the order is
    /// unchanged.  If an exception is thrown, this map is unchanged.
    void rehash(bsl::size_t minimumNumBuckets);

    /// Return a reverse iterator referring to the position before the first
    /// element in the iteration order.
    reverse_iterator rend();

    /// Ensure that this map can hold the specified `numElements` without
    /// rehashing.  If an exception is thrown, this map is unchanged.
    void reserve(bsl::size_t numElements);

                             // Aspects

    /// Exchange the value, ordering policy, and functors of this object with
    /// those of the specified `other` object.  The behavior is undefined
    /// unless `get_allocator() == other.get_allocator()`.
    void swap(LinkedHashMap& other);

    // ACCESSORS

    /// Return a reference providing non-modifiable access to the value of
    /// the element having the specified `key`.  Throw `std::out_of_range`
    /// if there is no such element.  This method never reorders the map.
    const VALUE& at(const KEY& key) const;

    /// Return a reference providing non-modifiable access to the last
    /// element in the iteration order.  The behavior is undefined unless
    /// this map is not empty.
    const value_type& back() const;

    /// Return an iterator referring to the first element in the iteration
    /// order, or `end()` if this map is empty.
    const_iterator begin() const;

    /// Return the number of buckets of this map.
    bsl::size_t bucket_count() const;

    /// Return an iterator referring to the first element in the iteration
    /// order, or `cend()` if this map is empty.
    const_iterator cbegin() const;

    /// Return an iterator referring to the past-the-end position.
    const_iterator cend() const;

    /// Return `true` if this map contains an element whose key is
    /// equivalent to the specified `key`, and `false` otherwise.  This
    /// method never reorders the map.
    bool contains(const KEY& key) const;

    /// Return the number of elements whose key is equivalent to the
    /// specified `key` (0 or 1).  This method never reorders the map.
    bsl::size_t count(const KEY& key) const;

    /// Return a reverse iterator referring to the last element in the
    /// iteration order, or `crend()` if this map is empty.
    const_reverse_iterator crbegin() const;

    /// Return a reverse iterator referring to the position before the first
    /// element in the iteration order.
    const_reverse_iterator crend() const;

    /// Return `true` if this map contains no elements, and `false`
    /// otherwise.
    bool empty() const;

    /// Return an iterator referring to the past-the-end position.
    const_iterator end() const;

    /// Return a pair of iterators delimiting the (zero or one) elements
    /// whose key is equivalent to the specified `key`.  This method never
    /// reorders the map.
    bsl::pair<const_iterator, const_iterator> equal_range(
                                                         const KEY& key) const;

    /// Return an iterator referring to the element whose key is equivalent
    /// to the specified `key`, or `end()` if there is no such element.
    /// This method never reorders the map.
    const_iterator find(const KEY& key) const;

    /// Return a reference providing non-modifiable access to the first
    /// element in the iteration order (the oldest, in the sense of the
    /// ordering policy).  The behavior is undefined unless this map is not
    /// empty.
    const value_type& front() const;

    /// Return the allocator used by this map to supply memory.
    allocator_type get_allocator() const;

    /// Return (a copy of) the hash functor used by this map.
    HASH hash_function() const;

    /// Return (a copy of) the key-equality functor used by this map.
    EQUAL key_eq() const;

    /// Return the ratio of `size()` to `bucket_count()`, or 0 if
    /// `bucket_count()` is 0.
    float load_factor() const;

    /// Return the maximum load factor of this map, which is fixed at 1.0.
    float max_load_factor() const;

    /// Return the ordering policy of this map.
    OrderingPolicy orderingPolicy() const;

    /// Return an iterator referring to the element whose key is equivalent
    /// to the specified `key`, or `end()` if there is no such element.
    /// This method never reorders the map.
    const_iterator peek(const KEY& key) const;

    /// Return a reverse iterator referring to the last element in the
    /// iteration order, or `rend()` if this map is empty.
    const_reverse_iterator rbegin() const;

    /// Return a reverse iterator referring to the position before the first
    /// element in the iteration order.
    const_reverse_iterator rend() const;

    /// Return the number of elements in this map.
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
/// value, and `false` otherwise.  Two `LinkedHashMap` objects have the same
/// value if they have the same size and the elements at each position of
/// their iteration orders compare equal using `operator==`.  Note that the
/// ordering policies and functors are not compared.
template <class KEY, class VALUE, class HASH, class EQUAL>
bool operator==(const LinkedHashMap<KEY, VALUE, HASH, EQUAL>& lhs,
                const LinkedHashMap<KEY, VALUE, HASH, EQUAL>& rhs);

/// Return `true` if the specified `lhs` and `rhs` objects do not have the
/// same value, and `false` otherwise.  Two `LinkedHashMap` objects do not
/// have the same value if they do not have the same size or the elements at
/// some position of their iteration orders do not compare equal.
template <class KEY, class VALUE, class HASH, class EQUAL>
bool operator!=(const LinkedHashMap<KEY, VALUE, HASH, EQUAL>& lhs,
                const LinkedHashMap<KEY, VALUE, HASH, EQUAL>& rhs);

/// Write the value of the specified `map` to the specified output `stream`
/// in a single-line format, and return a reference providing modifiable
/// access to `stream`.  If `stream` is not valid on entry, this operation
/// has no effect.  Note that this human-readable format is not fully
/// specified and can change without notice.
template <class KEY, class VALUE, class HASH, class EQUAL>
bsl::ostream& operator<<(bsl::ostream&                                 stream,
                         const LinkedHashMap<KEY, VALUE, HASH, EQUAL>& map);

// FREE FUNCTIONS

/// Exchange the values of the specified `a` and `b` objects.  This function
/// provides the no-throw exception-safety guarantee if the two objects were
/// created with the same allocator and the basic guarantee otherwise.
template <class KEY, class VALUE, class HASH, class EQUAL>
void swap(LinkedHashMap<KEY, VALUE, HASH, EQUAL>& a,
          LinkedHashMap<KEY, VALUE, HASH, EQUAL>& b);

// ============================================================================
//                             INLINE DEFINITIONS
// ============================================================================

                      // -----------------------------
                      // struct LinkedHashMap_EntryUtil
                      // -----------------------------

// CLASS METHODS
template <class KEY, class ENTRY>
inline
const KEY& LinkedHashMap_EntryUtil<KEY, ENTRY>::key(const ENTRY& entry)
{
    return entry.first;
}

                           // -------------------
                           // class LinkedHashMap
                           // -------------------

// PRIVATE MANIPULATORS
template <class KEY, class VALUE, class HASH, class EQUAL>
template <class KEY_SOURCE>
typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::iterator
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::findOrInsertDefault(
                       const KEY&                                    key,
                       bsl::size_t                                   hashCode,
                       BSLS_COMPILERFEATURES_FORWARD_REF(KEY_SOURCE) keySource)
{
    iterator it = d_impl.find(key, hashCode);
    if (it != d_impl.end()) {
        d_impl.recordWrite(it);
        return it;                                                    // RETURN
    }

    bsls::ObjectBuffer<VALUE> value;
    bslma::ConstructionUtil::construct(value.address(),
                                       d_impl.get_allocator());
    bslma::DestructorGuard<VALUE> guard(value.address());

    return d_impl.emplaceNew(
                         hashCode,
                         BSLS_COMPILERFEATURES_FORWARD(KEY_SOURCE, keySource),
                         MoveUtil::move(value.object()));
}

// CREATORS
template <class KEY, class VALUE, class HASH, class EQUAL>
inline
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::LinkedHashMap()
: d_impl()
{
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::LinkedHashMap(
                                               const allocator_type& allocator)
: d_impl(allocator)
{
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::LinkedHashMap(
                                       OrderingPolicy        ordering,
                                       const allocator_type& allocator)
: d_impl(ordering, 0, HASH(), EQUAL(), allocator)
{
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::LinkedHashMap(
                                       OrderingPolicy        ordering,
                                       bsl::size_t           capacity,
                                       const allocator_type& allocator)
: d_impl(ordering, capacity, HASH(), EQUAL(), allocator)
{
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::LinkedHashMap(
                                       OrderingPolicy        ordering,
                                       bsl::size_t           capacity,
                                       const HASH&           hash,
                                       const allocator_type& allocator)
: d_impl(ordering, capacity, hash, EQUAL(), allocator)
{
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::LinkedHashMap(
                                       OrderingPolicy        ordering,
                                       bsl::size_t           capacity,
                                       const HASH&           hash,
                                       const EQUAL&          equal,
                                       const allocator_type& allocator)
: d_impl(ordering, capacity, hash, equal, allocator)
{
}

template <class KEY, class VALUE, class HASH, class EQUAL>
template <class INPUT_ITERATOR>
inline
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::LinkedHashMap(
                                       INPUT_ITERATOR        first,
                                       INPUT_ITERATOR        last,
                                       const allocator_type& allocator)
: d_impl(allocator)
{
    insert(first, last);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
template <class INPUT_ITERATOR>
inline
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::LinkedHashMap(
                                       INPUT_ITERATOR        first,
                                       INPUT_ITERATOR        last,
                                       OrderingPolicy        ordering,
                                       const allocator_type& allocator)
: d_impl(ordering, 0, HASH(), EQUAL(), allocator)
{
    insert(first, last);
}

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
template <class KEY, class VALUE, class HASH, class EQUAL>
inline
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::LinkedHashMap(
                           bsl::initializer_list<value_type> values,
                           const allocator_type&             allocator)
: d_impl(allocator)
{
    insert(values.begin(), values.end());
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::LinkedHashMap(
                           bsl::initializer_list<value_type> values,
                           OrderingPolicy                    ordering,
                           const allocator_type&             allocator)
: d_impl(ordering, 0, HASH(), EQUAL(), allocator)
{
    insert(values.begin(), values.end());
}
#endif

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::LinkedHashMap(
                                       const LinkedHashMap&  original,
                                       const allocator_type& allocator)
: d_impl(original.d_impl, allocator)
{
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::LinkedHashMap(
                                     bslmf::MovableRef<LinkedHashMap> original)
: d_impl(MoveUtil::move(MoveUtil::access(original).d_impl))
{
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::LinkedHashMap(
                                bslmf::MovableRef<LinkedHashMap> original,
                                const allocator_type&            allocator)
: d_impl(MoveUtil::move(MoveUtil::access(original).d_impl), allocator)
{
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::~LinkedHashMap()
{
}

// MANIPULATORS
template <class KEY, class VALUE, class HASH, class EQUAL>
inline
LinkedHashMap<KEY, VALUE, HASH, EQUAL>&
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::operator=(const LinkedHashMap& rhs)
{
    d_impl = rhs.d_impl;
    return *this;
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
LinkedHashMap<KEY, VALUE, HASH, EQUAL>&
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::operator=(
                                          bslmf::MovableRef<LinkedHashMap> rhs)
{
    d_impl = MoveUtil::move(MoveUtil::access(rhs).d_impl);
    return *this;
}

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
template <class KEY, class VALUE, class HASH, class EQUAL>
inline
LinkedHashMap<KEY, VALUE, HASH, EQUAL>&
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::operator=(
                                      bsl::initializer_list<value_type> values)
{
    LinkedHashMap other(orderingPolicy(),
                        0,
                        hash_function(),
                        key_eq(),
                        get_allocator());
    other.insert(values.begin(), values.end());
    swap(other);
    return *this;
}
#endif

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
VALUE& LinkedHashMap<KEY, VALUE, HASH, EQUAL>::operator[](const KEY& key)
{
    return findOrInsertDefault(key, d_impl.hashCode(key), key)->second;
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
VALUE& LinkedHashMap<KEY, VALUE, HASH, EQUAL>::operator[](
                                                    bslmf::MovableRef<KEY> key)
{
    KEY& lvalue = key;
    return findOrInsertDefault(lvalue,
                               d_impl.hashCode(lvalue),
                               MoveUtil::move(lvalue))->second;
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
VALUE& LinkedHashMap<KEY, VALUE, HASH, EQUAL>::at(const KEY& key)
{
    iterator it = d_impl.find(key);
    if (it == d_impl.end()) {
        BloombergLP::bslstl::StdExceptUtil::throwOutOfRange(
                                        "LinkedHashMap::at: key not found");
    }
    d_impl.recordAccess(it);
    return it->second;
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::value_type&
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::back()
{
    BSLS_ASSERT_SAFE(!empty());

    return *--d_impl.end();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::iterator
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::begin()
{
    return d_impl.begin();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
void LinkedHashMap<KEY, VALUE, HASH, EQUAL>::clear()
{
    d_impl.clear();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::iterator
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::end()
{
    return d_impl.end();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
bsl::size_t LinkedHashMap<KEY, VALUE, HASH, EQUAL>::erase(const KEY& key)
{
    return d_impl.erase(key);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::iterator
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::erase(const_iterator position)
{
    BSLS_ASSERT_SAFE(position != end());

    return d_impl.erase(position);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::iterator
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::erase(iterator position)
{
    return erase(const_iterator(position));
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::iterator
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::erase(const_iterator first,
                                              const_iterator last)
{
    return d_impl.erase(first, last);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::iterator
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::find(const KEY& key)
{
    iterator it = d_impl.find(key);
    if (it != d_impl.end()) {
        d_impl.recordAccess(it);
    }
    return it;
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::value_type&
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::front()
{
    BSLS_ASSERT_SAFE(!empty());

    return *d_impl.begin();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
bsl::pair<typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::iterator, bool>
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::insert(const value_type& value)
{
    bsl::pair<iterator, bool> rc = d_impl.insert(value);
    if (!rc.second) {
        d_impl.recordAccess(rc.first);
    }
    return rc;
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
bsl::pair<typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::iterator, bool>
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::insert(
                                           bslmf::MovableRef<value_type> value)
{
    bsl::pair<iterator, bool> rc = d_impl.insert(MoveUtil::move(value));
    if (!rc.second) {
        d_impl.recordAccess(rc.first);
    }
    return rc;
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::iterator
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::insert(const_iterator,
                                               const value_type& value)
{
    return insert(value).first;
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::iterator
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::insert(
                                           const_iterator,
                                           bslmf::MovableRef<value_type> value)
{
    return insert(MoveUtil::move(value)).first;
}

template <class KEY, class VALUE, class HASH, class EQUAL>
template <class INPUT_ITERATOR>
inline
void LinkedHashMap<KEY, VALUE, HASH, EQUAL>::insert(INPUT_ITERATOR first,
                                                    INPUT_ITERATOR last)
{
    for (; first != last; ++first) {
        insert(*first);
    }
}

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
template <class KEY, class VALUE, class HASH, class EQUAL>
inline
void LinkedHashMap<KEY, VALUE, HASH, EQUAL>::insert(
                                      bsl::initializer_list<value_type> values)
{
    insert(values.begin(), values.end());
}
#endif

template <class KEY, class VALUE, class HASH, class EQUAL>
template <class OBJ>
bsl::pair<typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::iterator, bool>
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::insert_or_assign(
                                const KEY&                             key,
                                BSLS_COMPILERFEATURES_FORWARD_REF(OBJ) obj)
{
    const bsl::size_t hashCode = d_impl.hashCode(key);

    iterator it = d_impl.find(key, hashCode);
    if (it != d_impl.end()) {
        it->second = BSLS_COMPILERFEATURES_FORWARD(OBJ, obj);
        d_impl.recordWrite(it);
        return bsl::pair<iterator, bool>(it, false);                  // RETURN
    }

    return bsl::pair<iterator, bool>(
                     d_impl.emplaceNew(hashCode,
                                       key,
                                      BSLS_COMPILERFEATURES_FORWARD(OBJ, obj)),
                     true);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
template <class OBJ>
bsl::pair<typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::iterator, bool>
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::insert_or_assign(
                                bslmf::MovableRef<KEY>                 key,
                                BSLS_COMPILERFEATURES_FORWARD_REF(OBJ) obj)
{
    KEY&              lvalue   = key;
    const bsl::size_t hashCode = d_impl.hashCode(lvalue);

    iterator it = d_impl.find(lvalue, hashCode);
    if (it != d_impl.end()) {
        it->second = BSLS_COMPILERFEATURES_FORWARD(OBJ, obj);
        d_impl.recordWrite(it);
        return bsl::pair<iterator, bool>(it, false);                  // RETURN
    }

    return bsl::pair<iterator, bool>(
                     d_impl.emplaceNew(hashCode,
                                       MoveUtil::move(lvalue),
                                      BSLS_COMPILERFEATURES_FORWARD(OBJ, obj)),
                     true);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
void LinkedHashMap<KEY, VALUE, HASH, EQUAL>::moveToBack(
                                                       const_iterator position)
{
    BSLS_ASSERT_SAFE(position != end());

    d_impl.moveToBack(position);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
void LinkedHashMap<KEY, VALUE, HASH, EQUAL>::moveToFront(
                                                       const_iterator position)
{
    BSLS_ASSERT_SAFE(position != end());

    d_impl.moveToFront(position);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::iterator
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::peek(const KEY& key)
{
    return d_impl.find(key);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
void LinkedHashMap<KEY, VALUE, HASH, EQUAL>::pop_back()
{
    BSLS_ASSERT_SAFE(!empty());

    d_impl.erase(--d_impl.end());
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
void LinkedHashMap<KEY, VALUE, HASH, EQUAL>::pop_front()
{
    BSLS_ASSERT_SAFE(!empty());

    d_impl.erase(d_impl.begin());
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::reverse_iterator
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::rbegin()
{
    return reverse_iterator(end());
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
void LinkedHashMap<KEY, VALUE, HASH, EQUAL>::rehash(
                                                 bsl::size_t minimumNumBuckets)
{
    d_impl.rehash(minimumNumBuckets);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::reverse_iterator
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::rend()
{
    return reverse_iterator(begin());
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
void LinkedHashMap<KEY, VALUE, HASH, EQUAL>::reserve(bsl::size_t numElements)
{
    d_impl.reserve(numElements);
}

                             // Aspects

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
void LinkedHashMap<KEY, VALUE, HASH, EQUAL>::swap(LinkedHashMap& other)
{
    BSLS_ASSERT_SAFE(get_allocator() == other.get_allocator());

    d_impl.swap(other.d_impl);
}

// ACCESSORS
template <class KEY, class VALUE, class HASH, class EQUAL>
inline
const VALUE& LinkedHashMap<KEY, VALUE, HASH, EQUAL>::at(const KEY& key) const
{
    const_iterator it = d_impl.find(key);
    if (it == d_impl.end()) {
        BloombergLP::bslstl::StdExceptUtil::throwOutOfRange(
                                        "LinkedHashMap::at: key not found");
    }
    return it->second;
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
const typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::value_type&
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::back() const
{
    BSLS_ASSERT_SAFE(!empty());

    return *--d_impl.end();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::const_iterator
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::begin() const
{
    return d_impl.begin();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
bsl::size_t LinkedHashMap<KEY, VALUE, HASH, EQUAL>::bucket_count() const
{
    return d_impl.bucket_count();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::const_iterator
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::cbegin() const
{
    return d_impl.begin();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::const_iterator
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::cend() const
{
    return d_impl.end();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
bool LinkedHashMap<KEY, VALUE, HASH, EQUAL>::contains(const KEY& key) const
{
    return d_impl.find(key) != d_impl.end();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
bsl::size_t LinkedHashMap<KEY, VALUE, HASH, EQUAL>::count(const KEY& key) const
{
    return contains(key) ? 1 : 0;
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::const_reverse_iterator
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::crbegin() const
{
    return const_reverse_iterator(end());
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::const_reverse_iterator
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::crend() const
{
    return const_reverse_iterator(begin());
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
bool LinkedHashMap<KEY, VALUE, HASH, EQUAL>::empty() const
{
    return 0 == d_impl.size();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::const_iterator
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::end() const
{
    return d_impl.end();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
bsl::pair<typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::const_iterator,
          typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::const_iterator>
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::equal_range(const KEY& key) const
{
    const_iterator first = d_impl.find(key);
    const_iterator last  = first;
    if (last != end()) {
        ++last;
    }
    return bsl::pair<const_iterator, const_iterator>(first, last);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::const_iterator
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::find(const KEY& key) const
{
    return d_impl.find(key);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
const typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::value_type&
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::front() const
{
    BSLS_ASSERT_SAFE(!empty());

    return *d_impl.begin();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::allocator_type
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::get_allocator() const
{
    return d_impl.get_allocator();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
HASH LinkedHashMap<KEY, VALUE, HASH, EQUAL>::hash_function() const
{
    return d_impl.hash_function();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
EQUAL LinkedHashMap<KEY, VALUE, HASH, EQUAL>::key_eq() const
{
    return d_impl.key_eq();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
float LinkedHashMap<KEY, VALUE, HASH, EQUAL>::load_factor() const
{
    return d_impl.load_factor();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
float LinkedHashMap<KEY, VALUE, HASH, EQUAL>::max_load_factor() const
{
    return d_impl.max_load_factor();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::OrderingPolicy
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::orderingPolicy() const
{
    return d_impl.orderingPolicy();
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::const_iterator
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::peek(const KEY& key) const
{
    return d_impl.find(key);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::const_reverse_iterator
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::rbegin() const
{
    return const_reverse_iterator(end());
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
typename LinkedHashMap<KEY, VALUE, HASH, EQUAL>::const_reverse_iterator
LinkedHashMap<KEY, VALUE, HASH, EQUAL>::rend() const
{
    return const_reverse_iterator(begin());
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
bsl::size_t LinkedHashMap<KEY, VALUE, HASH, EQUAL>::size() const
{
    return d_impl.size();
}

                             // Aspects

template <class KEY, class VALUE, class HASH, class EQUAL>
bsl::ostream& LinkedHashMap<KEY, VALUE, HASH, EQUAL>::print(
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
template <class KEY, class VALUE, class HASH, class EQUAL>
inline
bool bdlc::operator==(const LinkedHashMap<KEY, VALUE, HASH, EQUAL>& lhs,
                      const LinkedHashMap<KEY, VALUE, HASH, EQUAL>& rhs)
{
    return lhs.d_impl == rhs.d_impl;
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
bool bdlc::operator!=(const LinkedHashMap<KEY, VALUE, HASH, EQUAL>& lhs,
                      const LinkedHashMap<KEY, VALUE, HASH, EQUAL>& rhs)
{
    return !(lhs == rhs);
}

template <class KEY, class VALUE, class HASH, class EQUAL>
inline
bsl::ostream& bdlc::operator<<(
                          bsl::ostream&                                 stream,
                          const LinkedHashMap<KEY, VALUE, HASH, EQUAL>& map)
{
    return map.print(stream, 0, -1);
}

// FREE FUNCTIONS
template <class KEY, class VALUE, class HASH, class EQUAL>
inline
void bdlc::swap(LinkedHashMap<KEY, VALUE, HASH, EQUAL>& a,
                LinkedHashMap<KEY, VALUE, HASH, EQUAL>& b)
{
    if (a.get_allocator() == b.get_allocator()) {
        a.swap(b);
        return;                                                       // RETURN
    }

    LinkedHashMap<KEY, VALUE, HASH, EQUAL> futureA(b, a.get_allocator());
    LinkedHashMap<KEY, VALUE, HASH, EQUAL> futureB(a, b.get_allocator());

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
