// bdlc_linkedhashtable.h                                             -*-C++-*-
#ifndef INCLUDED_BDLC_LINKEDHASHTABLE
#define INCLUDED_BDLC_LINKEDHASHTABLE

#include <bsls_ident.h>
BSLS_IDENT("$Id: $")

//@PURPOSE: Provide a chained hash table whose entries form an ordered list.
//
//@CLASSES:
//  bdlc::LinkedHashTable: hash table with a list giving the iteration order
//  bdlc::LinkedHashTableOrdering: namespace for the ordering-policy `enum`
//
//@SEE_ALSO: bdlc_linkedhashmap, bdlc_linkedhashset
//
//@DESCRIPTION: This component defines a class template,
// `bdlc::LinkedHashTable`, that implements a separately chained hash table in
// which every entry is also an element of a doubly-linked list.  The list
// defines the iteration order of the table, and can be changed without
// rehashing or moving any entry.  This component also defines an enumeration,
// `bdlc::LinkedHashTableOrdering`, whose enumerators name the policies that
// decide when an existing entry is moved to the back of the list.
//
// `bdlc::LinkedHashTable` is the implementation of `bdlc::LinkedHashMap` and
// `bdlc::LinkedHashSet`; those components should be used in preference to
// this one.  Its interface is intentionally low level: the policy-driven
// reordering is performed only by the `recordAccess` and `recordWrite`
// manipulators, which the containers call after a lookup.
//
// An instantiation of `bdlc::LinkedHashTable` is an allocator-aware,
// value-semantic type whose salient attributes are its size and the sequence
// of its entries in iteration order.  Note that the ordering policy, the hash
// and equality functors, the number of buckets, and the allocator are not
// salient attributes.
//
///Ordering Policies
///-----------------
// `bdlc::LinkedHashTableOrdering::Enum` has three enumerators:
//
//: `e_INSERTION_ORDER`: An entry is placed at the back of the list when it is
//:     inserted, and `recordAccess` and `recordWrite` have no effect.
//:
//: `e_WRITE_ORDER`: An entry is placed at the back of the list when it is
//:     inserted, and `recordWrite` moves an existing entry to the back.
//:     `recordAccess` has no effect.
//:
//: `e_ACCESS_ORDER`: An entry is placed at the back of the list when it is
//:     inserted, and both `recordAccess` and `recordWrite` move an existing
//:     entry to the back.  The front of the list is then the least recently
//:     used entry.
//
// `moveToBack` and `moveToFront` reorder an entry regardless of the policy.
//
///Data Structure
///--------------
// Each entry is stored in a node allocated from the table's allocator.  A node
// holds the entry, the links of the ordering list, a link to the next node in
// the same bucket, and the hash code of the entry's key.  The table keeps an
// array of buckets whose length is zero or a power of two (at least 8), and
// maps a hash code to a bucket using Fibonacci hashing (multiplication by
// 2^64 divided by the golden ratio and taking the high bits), so the
// low-quality identity hash used by `bsl::hash` for integral types does not
// cause clustering.  The ordering list is circular and anchored in a sentinel
// link that is a member of the table object; the sentinel is the past-the-end
// position.
//
// The maximum load factor is fixed at 1.0: inserting an entry that would make
// the size exceed the number of buckets first doubles the number of buckets.
// Because the hash code of each key is cached in its node, a rehash never
// calls the hash functor and never moves or copies an entry.
//
///Requirements on `KEY`, `ENTRY`, `ENTRY_UTIL`, `HASH`, and `EQUAL`
///-----------------------------------------------------------------
// `ENTRY_UTIL` must provide a static member function compatible with:
// ```
// static const KEY& key(const ENTRY& entry);
// ```
// that returns the key of `entry`.
//
// `HASH` must be a copy-constructible functor with a `const` function-call
// operator that takes a `KEY` and returns a `bsl::size_t`.  `EQUAL` must be a
// copy-constructible functor with a `const` function-call operator that takes
// two `KEY` objects and returns `bool`, and defines an equivalence relation.
// If `EQUAL` finds two keys equivalent, `HASH` must return the same value for
// both.  `ENTRY` must be constructible from the arguments supplied to the
// manipulator that creates it, and must be destructible.  `operator==` and
// `operator!=` additionally require `ENTRY` to be equality-comparable.
//
///Iterator, Pointer, and Reference Invalidation
///---------------------------------------------
// Entries never move in memory.  Inserting an entry, rehashing, and changing
// the position of an entry in the iteration order (`recordAccess`,
// `recordWrite`, `moveToBack`, `moveToFront`) do not invalidate any iterator,
// pointer, or reference.  Erasing an entry invalidates only iterators,
// pointers, and references to that entry.  `clear` and assignment invalidate
// all iterators, pointers, and references, and `swap` and move operations
// invalidate the past-the-end iterator.  Note that the position of an
// iterator in the iteration order changes when its entry is moved.
//
///Exception Safety
///----------------
// `bdlc::LinkedHashTable` is exception neutral.  Inserting a single entry,
// `rehash`, `reserve`, and copy assignment provide the strong exception
// safety guarantee (see {`bsldoc_glossary`|Strong Guarantee}).  An exception
// thrown by `HASH` or `EQUAL` leaves the table unchanged.  Erasure,
// reordering, `clear`, and `swap` of objects using the same allocator do not
// throw unless the hash or equality functors' copy or swap throws.
//
///Usage
///-----
// In this section we show intended use of this component.
//
///Example 1: A Most-Recently-Written Table of Prices
/// - - - - - - - - - - - - - - - - - - - - - - - - -
// Suppose we want to keep the last price of each of a number of securities,
// and to visit the securities ordered from the one updated least recently to
// the one updated most recently.  Most clients would use `bdlc::LinkedHashMap`
// for this; here we show the underlying table directly.
//
// First, we define the entry type and a utility to extract its key:
// ```
// typedef bsl::pair<const int, double> PriceEntry;
//
// struct PriceEntryUtil {
//     // CLASS METHODS
//
//     /// Return the key of the specified `entry`.
//     static const int& key(const PriceEntry& entry)
//     {
//         return entry.first;
//     }
// };
//
// typedef bdlc::LinkedHashTable<int,
//                               PriceEntry,
//                               PriceEntryUtil,
//                               bsl::hash<int>,
//                               bsl::equal_to<int> > PriceTable;
// ```
// Then, we create a table that uses the write-order policy:
// ```
// bslma::TestAllocator oa("object", veryVeryVeryVerbose);
//
// PriceTable prices(bdlc::LinkedHashTableOrdering::e_WRITE_ORDER,
//                   0,
//                   bsl::hash<int>(),
//                   bsl::equal_to<int>(),
//                   &oa);
// ```
// Next, we insert prices for three securities:
// ```
// prices.insert(PriceEntry(7, 10.5));
// prices.insert(PriceEntry(3, 22.0));
// prices.insert(PriceEntry(9, 99.25));
//
// assert(3 == prices.size());
// assert(7 == prices.begin()->first);
// ```
// Then, we update the price of security 7.  The update is a write, so we
// call `recordWrite` to tell the table:
// ```
// PriceTable::iterator it = prices.find(7);
// assert(prices.end() != it);
//
// it->second = 11.0;
// prices.recordWrite(it);
// ```
// Finally, we see that security 7 is now at the back of the iteration order:
// ```
// const int EXPECTED[] = { 3, 9, 7 };
//
// int i = 0;
// for (PriceTable::const_iterator iter  = prices.begin();
//                                 iter != prices.end();
//                               ++iter, ++i) {
//     assert(EXPECTED[i] == iter->first);
// }
// assert(3 == i);
// ```

#include <bdlscm_version.h>

#include <bslalg_bidirectionallink.h>
#include <bslalg_swaputil.h>

#include <bslma_allocatorutil.h>
#include <bslma_bslallocator.h>
#include <bslma_constructionutil.h>
#include <bslma_deallocateobjectproctor.h>
#include <bslma_destructionutil.h>
#include <bslma_usesbslmaallocator.h>

#include <bslmf_movableref.h>
#include <bslmf_nestedtraitdeclaration.h>
#include <bslmf_util.h>    // 'forward(V)'

#include <bsls_assert.h>
#include <bsls_compilerfeatures.h>
#include <bsls_exceptionutil.h>
#include <bsls_objectbuffer.h>
#include <bsls_types.h>
#include <bsls_util.h>     // 'forward<T>(V)'

#include <bslstl_bidirectionaliterator.h>

#include <bsl_cstddef.h>
#include <bsl_iosfwd.h>
#include <bsl_utility.h>

namespace BloombergLP {
namespace bdlc {

// FORWARD DECLARATIONS
template <class ENTRY>
class LinkedHashTable_IteratorImp;

template <class ENTRY>
bool operator==(const LinkedHashTable_IteratorImp<ENTRY>& lhs,
                const LinkedHashTable_IteratorImp<ENTRY>& rhs);

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
class LinkedHashTable;

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
bool operator==(
              const LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>& lhs,
              const LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>& rhs);

                       // ==============================
                       // struct LinkedHashTableOrdering
                       // ==============================

/// This `struct` provides a namespace for enumerating the policies that
/// decide when an existing entry of a `LinkedHashTable` (and of the
/// containers built on it) is moved to the back of its iteration order.
/// See {Ordering Policies}.
struct LinkedHashTableOrdering {

  public:
    // TYPES
    enum Enum {
        e_INSERTION_ORDER,  // order of first insertion; never reordered
        e_WRITE_ORDER,      // moved to the back when written
        e_ACCESS_ORDER      // moved to the back when accessed or written
                            // (least-recently-used order)
    };

    // CLASS METHODS

    /// Write the string representation of the specified enumeration
    /// `value` to the specified output `stream`, and return a reference to
    /// `stream`.  Optionally specify an initial indentation `level`, whose
    /// absolute value is incremented recursively for nested objects.  If
    /// `level` is specified, optionally specify `spacesPerLevel`, whose
    /// absolute value indicates the number of spaces per indentation level
    /// for this and all of its nested objects.  If `level` is negative,
    /// suppress indentation of the first line.  If `spacesPerLevel` is
    /// negative, format the entire output on one line, suppressing all but
    /// the initial indentation (as governed by `level`).  See `toAscii` for
    /// what constitutes the string representation of a
    /// `LinkedHashTableOrdering::Enum` value.
    static bsl::ostream& print(bsl::ostream& stream,
                               Enum          value,
                               int           level          = 0,
                               int           spacesPerLevel = 4);

    /// Return the non-modifiable string representation corresponding to
    /// the specified enumeration `value`, if it exists, and a unique (error)
    /// string otherwise.  The string representation of `value` matches its
    /// corresponding enumerator name with the "e_" prefix elided.  For
    /// example:
    /// ```
    /// bsl::cout << LinkedHashTableOrdering::toAscii(
    ///                          LinkedHashTableOrdering::e_ACCESS_ORDER);
    /// ```
    /// will print the following on standard output:
    /// ```
    /// ACCESS_ORDER
    /// ```
    /// Note that specifying a `value` that does not match any of the
    /// enumerators will result in a string representation that is distinct
    /// from any of those corresponding to the enumerators, but is otherwise
    /// unspecified.
    static const char *toAscii(Enum value);
};

// FREE OPERATORS

/// Write the string representation of the specified enumeration `value` to
/// the specified output `stream` in a single-line format, and return a
/// reference to `stream`.  See `toAscii` for what constitutes the string
/// representation of a `LinkedHashTableOrdering::Enum` value.  Note that
/// this method has the same behavior as
/// ```
/// bdlc::LinkedHashTableOrdering::print(stream, value, 0, -1);
/// ```
bsl::ostream& operator<<(bsl::ostream&                 stream,
                         LinkedHashTableOrdering::Enum value);

                        // ===========================
                        // class LinkedHashTable_Node
                        // ===========================

/// This class implements a node of a `LinkedHashTable`.  A node is a link
/// in the (doubly-linked) ordering list, holds a link to the next node in
/// the same bucket, caches the hash code of the key of its entry, and
/// provides storage for the entry.  The entry is neither constructed nor
/// destroyed by this class.  This class is used only by `LinkedHashTable`
/// and `LinkedHashTable_IteratorImp`.
template <class ENTRY>
class LinkedHashTable_Node : public bslalg::BidirectionalLink {

    // DATA
    LinkedHashTable_Node      *d_bucketNext_p;  // next node in the same
                                                // bucket, or 0

    bsl::size_t                d_hashCode;      // hash code of the key

    bsls::ObjectBuffer<ENTRY>  d_entry;         // storage for the entry

  private:
    // NOT IMPLEMENTED
    LinkedHashTable_Node();
    LinkedHashTable_Node(const LinkedHashTable_Node&);
    LinkedHashTable_Node& operator=(const LinkedHashTable_Node&);
    ~LinkedHashTable_Node();

  public:
    // MANIPULATORS

    /// Return the address of the next node in the same bucket as this
    /// node, or 0 if there is no such node.
    LinkedHashTable_Node *bucketNext();

    /// Return a reference providing modifiable access to the entry of this
    /// node.  The behavior is undefined unless the entry has been
    /// constructed.
    ENTRY& entry();

    /// Return the address of the (possibly unconstructed) entry of this
    /// node.
    ENTRY *entryAddress();

    /// Set the next node in the same bucket as this node to the specified
    /// `next`.
    void setBucketNext(LinkedHashTable_Node *next);

    /// Set the cached hash code of this node to the specified `hashCode`.
    void setHashCode(bsl::size_t hashCode);

    // ACCESSORS

    /// Return a reference providing non-modifiable access to the entry of
    /// this node.  The behavior is undefined unless the entry has been
    /// constructed.
    const ENTRY& entry() const;

    /// Return the cached hash code of the key of the entry of this node.
    bsl::size_t hashCode() const;
};

                     // =================================
                     // class LinkedHashTable_IteratorImp
                     // =================================

/// This class implements the methods required by
/// `bslstl::BidirectionalIterator` to provide bidirectional iterators over
/// the ordering list of a `LinkedHashTable`.  An object of this class holds
/// the address of a link in the list.  The past-the-end position is the
/// sentinel link of the table.
template <class ENTRY>
class LinkedHashTable_IteratorImp {

    // PRIVATE TYPES
    typedef LinkedHashTable_Node<ENTRY> Node;

    // DATA
    bslalg::BidirectionalLink *d_link_p;  // current position, or 0

    // FRIENDS
    friend bool operator==<>(const LinkedHashTable_IteratorImp&,
                             const LinkedHashTable_IteratorImp&);

  public:
    // CREATORS

    /// Create a `LinkedHashTable_IteratorImp` object that does not refer to
    /// any position.
    LinkedHashTable_IteratorImp();

    /// Create a `LinkedHashTable_IteratorImp` object referring to the
    /// specified `link`.
    explicit LinkedHashTable_IteratorImp(bslalg::BidirectionalLink *link);

    /// Create a `LinkedHashTable_IteratorImp` object having the same value
    /// as the specified `original` object.
    LinkedHashTable_IteratorImp(const LinkedHashTable_IteratorImp& original);

    //! ~LinkedHashTable_IteratorImp() = default;
        // Destroy this object.

    // MANIPULATORS

    /// Assign to this object the value of the specified `rhs` object, and
    /// return a reference providing modifiable access to this object.
    LinkedHashTable_IteratorImp& operator=(
                                       const LinkedHashTable_IteratorImp& rhs);

    /// Advance this object to the next position in the ordering list.  The
    /// behavior is undefined unless this object refers to an entry.
    void operator++();

    /// Move this object to the previous position in the ordering list.  The
    /// behavior is undefined unless this object refers to an entry other
    /// than the first, or to the past-the-end position of a non-empty
    /// table.
    void operator--();

    // ACCESSORS

    /// Return a reference providing modifiable access to the entry referred
    /// to by this object.  The behavior is undefined unless this object
    /// refers to an entry.
    ENTRY& operator*() const;

    /// Return the address of the link referred to by this object.
    bslalg::BidirectionalLink *link() const;
};

// FREE OPERATORS

/// Return `true` if the specified `lhs` and `rhs` objects refer to the same
/// position, and `false` otherwise.
template <class ENTRY>
bool operator==(const LinkedHashTable_IteratorImp<ENTRY>& lhs,
                const LinkedHashTable_IteratorImp<ENTRY>& rhs);

                           // =====================
                           // class LinkedHashTable
                           // =====================

/// This class template implements a value-semantic, separately chained
/// hash table of unique keys whose entries are also linked in a list that
/// defines the iteration order.  The (template parameter) type `ENTRY` is
/// the type of the stored entries, from which `ENTRY_UTIL::key` extracts a
/// `KEY`.  See {Requirements on `KEY`, `ENTRY`, `ENTRY_UTIL`, `HASH`, and
/// `EQUAL`}.
template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
class LinkedHashTable {

    // PRIVATE TYPES
    typedef LinkedHashTable_Node<ENTRY>        Node;
    typedef LinkedHashTable_IteratorImp<ENTRY> IteratorImp;
    typedef bslalg::BidirectionalLink          Link;
    typedef bslmf::MovableRefUtil              MoveUtil;

  public:
    // PUBLIC TYPES
    typedef KEY                                key_type;
    typedef ENTRY                              entry_type;
    typedef ENTRY_UTIL                         entry_util_type;
    typedef HASH                               hasher;
    typedef EQUAL                              key_equal;
    typedef bsl::allocator<>                   allocator_type;

    typedef bslstl::BidirectionalIterator<ENTRY, IteratorImp>
                                               iterator;
    typedef bslstl::BidirectionalIterator<const ENTRY, IteratorImp>
                                               const_iterator;

  private:
    // PRIVATE CONSTANTS
    enum {
        k_MIN_NUM_BUCKETS = 8  // smallest non-zero number of buckets
    };

    // DATA
    Link                           d_sentinel;     // anchor of the circular
                                                   // ordering list; the
                                                   // past-the-end position

    Node                         **d_buckets_p;    // array of bucket heads,
                                                   // or 0

    bsl::size_t                    d_numBuckets;   // length of `d_buckets_p`
                                                   // (0 or a power of 2)

    int                            d_bucketShift;  // right shift applied to
                                                   // the mixed hash code

    bsl::size_t                    d_size;         // number of entries

    LinkedHashTableOrdering::Enum  d_ordering;     // ordering policy

    HASH                           d_hasher;       // hash functor

    EQUAL                          d_equal;        // key-equality functor

    allocator_type                 d_allocator;    // memory source

    // FRIENDS
    friend bool operator==<>(const LinkedHashTable&, const LinkedHashTable&);

    // PRIVATE CLASS METHODS

    /// Make the specified `to` sentinel the anchor of the circular list
    /// currently anchored at the specified `from` sentinel, and leave
    /// `from` anchoring an empty list.
    static void adoptList(Link *to, Link *from);

    /// Insert the specified `link` into a circular list immediately before
    /// the specified `position`.  The behavior is undefined unless `link`
    /// is not currently in a list.
    static void linkBefore(Link *position, Link *link);

    /// Return the smallest valid number of buckets that can hold the
    /// specified `numEntries` without exceeding the maximum load factor.
    static bsl::size_t numBucketsFor(bsl::size_t numEntries);

    /// Remove the specified `link` from the circular list containing it.
    static void unlink(Link *link);

    // PRIVATE MANIPULATORS

    /// Allocate and construct a node from `get_allocator()` and link it at
    /// the back of the ordering list and into the bucket for the specified
    /// `hashCode`, after first growing the bucket array if needed.  The
    /// entry is constructed by calling `ConstructionUtil::construct` with
    /// the allocator of this table and the specified `arg1` (and, for the
    /// second overload, the specified `arg2`).  Return the address of the
    /// new node.
    template <class ARG1>
    Node *createNode(bsl::size_t                             hashCode,
                     BSLS_COMPILERFEATURES_FORWARD_REF(ARG1) arg1);
    template <class ARG1, class ARG2>
    Node *createNode(bsl::size_t                             hashCode,
                     BSLS_COMPILERFEATURES_FORWARD_REF(ARG1) arg1,
                     BSLS_COMPILERFEATURES_FORWARD_REF(ARG2) arg2);

    /// Destroy every entry and deallocate every node of this table, leaving
    /// the ordering list empty and every bucket (if any) empty.
    void destroyAllNodes();

    /// Grow the bucket array, if needed, so that it can hold one more entry
    /// without exceeding the maximum load factor.
    void growIfNeeded();

    /// Link the specified `node`, whose cached hash code has been set, at
    /// the head of its bucket.  The behavior is undefined unless the bucket
    /// array is non-empty.
    void linkIntoBucket(Node *node);

    /// Rebuild the bucket array with the specified `newNumBuckets` buckets.
    /// The behavior is undefined unless `newNumBuckets` is 0 (and the table
    /// is empty) or a power of two not less than `k_MIN_NUM_BUCKETS`.
    void rehashRaw(bsl::size_t newNumBuckets);

    /// Remove the specified `node` from its bucket chain.
    void unlinkFromBucket(Node *node);

    // PRIVATE ACCESSORS

    /// Return the index of the bucket for the specified `hashCode`.  The
    /// behavior is undefined unless the bucket array is non-empty.
    bsl::size_t bucketIndex(bsl::size_t hashCode) const;

    /// Return the address of the node holding an entry whose key is
    /// equivalent to the specified `key`, whose hash code is the specified
    /// `hashCode`, or 0 if there is no such node.
    Node *findNode(const KEY& key, bsl::size_t hashCode) const;

  public:
    // TRAITS
    BSLMF_NESTED_TRAIT_DECLARATION(LinkedHashTable,
                                   bslma::UsesBslmaAllocator);

    // CREATORS

    /// Create an empty table using the `e_INSERTION_ORDER` policy and
    /// default-constructed hash and equality functors.  Optionally specify
    /// an `allocator` (e.g., the address of a `bslma::Allocator` object) to
    /// supply memory; otherwise, the default allocator is used.  No memory
    /// is allocated.
    LinkedHashTable();
    explicit LinkedHashTable(const allocator_type& allocator);

    /// Create an empty table that uses the specified `ordering` policy, has
    /// enough buckets to hold the specified `capacity` entries without
    /// rehashing, and uses copies of the specified `hash` and `equal`
    /// functors.  Optionally specify an `allocator` (e.g., the address of a
    /// `bslma::Allocator` object) to supply memory; otherwise, the default
    /// allocator is used.  If `capacity` is 0, no memory is allocated.
    LinkedHashTable(
                LinkedHashTableOrdering::Enum ordering,
                bsl::size_t                   capacity,
                const HASH&                   hash,
                const EQUAL&                  equal,
                const allocator_type&         allocator = allocator_type());

    /// Create a table having the same value, ordering policy, and hash and
    /// equality functors as the specified `original` object.  Optionally
    /// specify an `allocator` (e.g., the address of a `bslma::Allocator`
    /// object) to supply memory; otherwise, the default allocator is used.
    LinkedHashTable(const LinkedHashTable& original,
                    const allocator_type&  allocator = allocator_type());

    /// Create a table having the same value, ordering policy, functors, and
    /// allocator as the specified `original` object by moving (in constant
    /// time) the contents of `original` to the new object.  `original` is
    /// left empty (with the same policy, functors, and allocator).  No
    /// exception is thrown unless copying a functor throws.
    LinkedHashTable(bslmf::MovableRef<LinkedHashTable> original);

    /// Create a table having the same value, ordering policy, and functors
    /// as the specified `original` object that uses the specified
    /// `allocator` (e.g., the address of a `bslma::Allocator` object) to
    /// supply memory.  If `allocator == original.get_allocator()`, the
    /// contents of `original` are moved (in constant time) to the new
    /// object and `original` is left empty; otherwise, each entry of
    /// `original` is move-inserted into the new object, and `original` is
    /// left in a valid but unspecified state.
    LinkedHashTable(bslmf::MovableRef<LinkedHashTable> original,
                    const allocator_type&              allocator);

    /// Destroy this object and each of its entries.
    ~LinkedHashTable();

    // MANIPULATORS

    /// Assign to this object the value, ordering policy, and functors of the
    /// specified `rhs` object, and return a reference providing modifiable
    /// access to this object.  The allocator of this object is unchanged.
    /// If an exception is thrown, this object is unchanged.
    LinkedHashTable& operator=(const LinkedHashTable& rhs);

    /// Assign to this object the value, ordering policy, and functors of the
    /// specified `rhs` object, and return a reference providing modifiable
    /// access to this object.  If `get_allocator() == rhs.get_allocator()`,
    /// the contents of `rhs` are moved (in constant time) and `rhs` is left
    /// empty; otherwise, each entry of `rhs` is move-inserted into this
    /// object and `rhs` is left in a valid but unspecified state.
    LinkedHashTable& operator=(bslmf::MovableRef<LinkedHashTable> rhs);

    /// Return an iterator referring to the first entry in the iteration
    /// order, or `end()` if this table is empty.
    iterator begin();

    /// Remove every entry from this table.  The bucket array is retained.
    void clear();

    /// Create an entry by calling `bslma::ConstructionUtil::construct` with
    /// the allocator of this table and the specified `arg1` (and, for the
    /// second overload, the specified `arg2`), insert it at the back of the
    /// iteration order, and return an iterator referring to it.  The
    /// specified `hashCode` is cached as the hash code of the new entry's
    /// key.  If an exception is thrown, this table is unchanged, except that
    /// its number of buckets may have grown.  The behavior is undefined
    /// unless `hashCode == hash_function()(ENTRY_UTIL::key(e))`, where `e`
    /// is the new entry, and this table contains no entry whose key is
    /// equivalent to that of `e`.
    template <class ARG1>
    iterator emplaceNew(bsl::size_t                             hashCode,
                        BSLS_COMPILERFEATURES_FORWARD_REF(ARG1) arg1);
    template <class ARG1, class ARG2>
    iterator emplaceNew(bsl::size_t                             hashCode,
                        BSLS_COMPILERFEATURES_FORWARD_REF(ARG1) arg1,
                        BSLS_COMPILERFEATURES_FORWARD_REF(ARG2) arg2);

    /// Return an iterator referring to the past-the-end position.
    iterator end();

    /// Remove from this table the entry whose key is equivalent to the
    /// specified `key`, if any.  Return the number of entries removed (0 or
    /// 1).
    bsl::size_t erase(const KEY& key);

    /// Remove from this table the entry at the specified `position`, and
    /// return an iterator referring to the entry that followed it in the
    /// iteration order (or `end()`).  The behavior is undefined unless
    /// `position` refers to an entry in this table.
    iterator erase(const_iterator position);

    /// Remove from this table the entries in the iteration range from the
    /// specified `first` up to, but not including, the specified `last`,
    /// and return an iterator referring to the position of `last`.  The
    /// behavior is undefined unless `[first, last)` is a valid range of
    /// this table.
    iterator erase(const_iterator first, const_iterator last);

    /// Return an iterator referring to the entry whose key is equivalent to
    /// the specified `key`, or `end()` if there is no such entry.
    /// Optionally specify `hashCode`, the hash code of `key`, to avoid
    /// computing it again.  This method never reorders the table.  The
    /// behavior is undefined unless `hashCode`, if specified, equals
    /// `hash_function()(key)`.
    iterator find(const KEY& key);
    iterator find(const KEY& key, bsl::size_t hashCode);

    /// Insert into this table a copy of the specified `entry` at the back
    /// of the iteration order, if the table contains no entry whose key is
    /// equivalent to `ENTRY_UTIL::key(entry)`.  Return a pair whose `first`
    /// member refers to the (possibly newly inserted) entry with that key
    /// and whose `second` member is `true` if an entry was inserted, and
    /// `false` otherwise.  This method does not reorder an existing entry.
    bsl::pair<iterator, bool> insert(const ENTRY& entry);

    /// Insert into this table the specified `entry`, moved, at the back of
    /// the iteration order, if the table contains no entry whose key is
    /// equivalent to `ENTRY_UTIL::key(entry)`; otherwise `entry` is
    /// unchanged.  Return a pair whose `first` member refers to the
    /// (possibly newly inserted) entry with that key and whose `second`
    /// member is `true` if an entry was inserted, and `false` otherwise.
    /// This method does not reorder an existing entry.
    bsl::pair<iterator, bool> insert(bslmf::MovableRef<ENTRY> entry);

    /// Move the entry at the specified `position` to the back of the
    /// iteration order, regardless of the ordering policy.  The behavior is
    /// undefined unless `position` refers to an entry in this table.
    void moveToBack(const_iterator position);

    /// Move the entry at the specified `position` to the front of the
    /// iteration order, regardless of the ordering policy.  The behavior is
    /// undefined unless `position` refers to an entry in this table.
    void moveToFront(const_iterator position);

    /// Record that the entry at the specified `position` has been accessed:
    /// if the ordering policy is `e_ACCESS_ORDER`, move the entry to the
    /// back of the iteration order; otherwise, do nothing.  The behavior is
    /// undefined unless `position` refers to an entry in this table.
    void recordAccess(const_iterator position);

    /// Record that the entry at the specified `position` has been written:
    /// if the ordering policy is `e_WRITE_ORDER` or `e_ACCESS_ORDER`, move
    /// the entry to the back of the iteration order; otherwise, do nothing.
    /// The behavior is undefined unless `position` refers to an entry in
    /// this table.
    void recordWrite(const_iterator position);

    /// Change the number of buckets of this table to the smallest valid
    /// number not less than the specified `minimumNumBuckets` that keeps
    /// `load_factor() <= max_load_factor()`.  If both `minimumNumBuckets`
    /// and `size()` are 0, release the bucket array.  No iterator, pointer,
    /// or reference is invalidated and the iteration order is unchanged.
    /// If an exception is thrown, this table is unchanged.
    void rehash(bsl::size_t minimumNumBuckets);

    /// Ensure that this table can hold at least the specified `numEntries`
    /// entries without rehashing.  If an exception is thrown, this table is
    /// unchanged.
    void reserve(bsl::size_t numEntries);

    /// Exchange the value, ordering policy, and functors of this object with
    /// those of the specified `other` object.  This method provides the
    /// no-throw guarantee unless swapping a functor throws.  The behavior is
    /// undefined unless `get_allocator() == other.get_allocator()`.
    void swap(LinkedHashTable& other);

    // ACCESSORS

    /// Return an iterator referring to the first entry in the iteration
    /// order, or `end()` if this table is empty.
    const_iterator begin() const;

    /// Return the number of buckets of this table.
    bsl::size_t bucket_count() const;

    /// Return an iterator referring to the past-the-end position.
    const_iterator end() const;

    /// Return an iterator referring to the entry whose key is equivalent to
    /// the specified `key`, or `end()` if there is no such entry.
    /// Optionally specify `hashCode`, the hash code of `key`, to avoid
    /// computing it again.  The behavior is undefined unless `hashCode`, if
    /// specified, equals `hash_function()(key)`.
    const_iterator find(const KEY& key) const;
    const_iterator find(const KEY& key, bsl::size_t hashCode) const;

    /// Return the allocator used by this table to supply memory.
    allocator_type get_allocator() const;

    /// Return the hash code of the specified `key` computed by the hash
    /// functor of this table.
    bsl::size_t hashCode(const KEY& key) const;

    /// Return the hash functor used by this table.
    HASH hash_function() const;

    /// Return the key-equality functor used by this table.
    EQUAL key_eq() const;

    /// Return the ratio of `size()` to `bucket_count()`, or 0 if
    /// `bucket_count()` is 0.
    float load_factor() const;

    /// Return the maximum load factor of this table, which is fixed at 1.0.
    float max_load_factor() const;

    /// Return the ordering policy of this table.
    LinkedHashTableOrdering::Enum orderingPolicy() const;

    /// Return the number of entries in this table.
    bsl::size_t size() const;
};

// FREE OPERATORS

/// Return `true` if the specified `lhs` and `rhs` objects have the same
/// value, and `false` otherwise.  Two `LinkedHashTable` objects have the
/// same value if they have the same size and the entries at each position of
/// their iteration orders compare equal using `ENTRY::operator==`.
template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
bool operator==(
              const LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>& lhs,
              const LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>& rhs);

/// Return `true` if the specified `lhs` and `rhs` objects do not have the
/// same value, and `false` otherwise.  Two `LinkedHashTable` objects do not
/// have the same value if they do not have the same size, or the entries at
/// some position of their iteration orders do not compare equal.
template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
bool operator!=(
              const LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>& lhs,
              const LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>& rhs);

// FREE FUNCTIONS

/// Exchange the values of the specified `a` and `b` objects.  If the two
/// objects use the same allocator, this function provides the no-throw
/// guarantee (unless swapping a functor throws); otherwise, it provides the
/// basic guarantee.
template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
void swap(LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>& a,
          LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>& b);

// ============================================================================
//                             INLINE DEFINITIONS
// ============================================================================

                        // ---------------------------
                        // class LinkedHashTable_Node
                        // ---------------------------

// MANIPULATORS
template <class ENTRY>
inline
LinkedHashTable_Node<ENTRY> *LinkedHashTable_Node<ENTRY>::bucketNext()
{
    return d_bucketNext_p;
}

template <class ENTRY>
inline
ENTRY& LinkedHashTable_Node<ENTRY>::entry()
{
    return d_entry.object();
}

template <class ENTRY>
inline
ENTRY *LinkedHashTable_Node<ENTRY>::entryAddress()
{
    return d_entry.address();
}

template <class ENTRY>
inline
void LinkedHashTable_Node<ENTRY>::setBucketNext(LinkedHashTable_Node *next)
{
    d_bucketNext_p = next;
}

template <class ENTRY>
inline
void LinkedHashTable_Node<ENTRY>::setHashCode(bsl::size_t hashCode)
{
    d_hashCode = hashCode;
}

// ACCESSORS
template <class ENTRY>
inline
const ENTRY& LinkedHashTable_Node<ENTRY>::entry() const
{
    return d_entry.object();
}

template <class ENTRY>
inline
bsl::size_t LinkedHashTable_Node<ENTRY>::hashCode() const
{
    return d_hashCode;
}

                     // ---------------------------------
                     // class LinkedHashTable_IteratorImp
                     // ---------------------------------

// CREATORS
template <class ENTRY>
inline
LinkedHashTable_IteratorImp<ENTRY>::LinkedHashTable_IteratorImp()
: d_link_p(0)
{
}

template <class ENTRY>
inline
LinkedHashTable_IteratorImp<ENTRY>::LinkedHashTable_IteratorImp(
                                               bslalg::BidirectionalLink *link)
: d_link_p(link)
{
}

template <class ENTRY>
inline
LinkedHashTable_IteratorImp<ENTRY>::LinkedHashTable_IteratorImp(
                                   const LinkedHashTable_IteratorImp& original)
: d_link_p(original.d_link_p)
{
}

// MANIPULATORS
template <class ENTRY>
inline
LinkedHashTable_IteratorImp<ENTRY>&
LinkedHashTable_IteratorImp<ENTRY>::operator=(
                                        const LinkedHashTable_IteratorImp& rhs)
{
    d_link_p = rhs.d_link_p;
    return *this;
}

template <class ENTRY>
inline
void LinkedHashTable_IteratorImp<ENTRY>::operator++()
{
    BSLS_ASSERT_SAFE(d_link_p);

    d_link_p = d_link_p->nextLink();
}

template <class ENTRY>
inline
void LinkedHashTable_IteratorImp<ENTRY>::operator--()
{
    BSLS_ASSERT_SAFE(d_link_p);

    d_link_p = d_link_p->previousLink();
}

// ACCESSORS
template <class ENTRY>
inline
ENTRY& LinkedHashTable_IteratorImp<ENTRY>::operator*() const
{
    BSLS_ASSERT_SAFE(d_link_p);

    return static_cast<Node *>(d_link_p)->entry();
}

template <class ENTRY>
inline
bslalg::BidirectionalLink *LinkedHashTable_IteratorImp<ENTRY>::link() const
{
    return d_link_p;
}

}  // close package namespace

// FREE OPERATORS
template <class ENTRY>
inline
bool bdlc::operator==(const LinkedHashTable_IteratorImp<ENTRY>& lhs,
                      const LinkedHashTable_IteratorImp<ENTRY>& rhs)
{
    return lhs.d_link_p == rhs.d_link_p;
}

namespace bdlc {

                           // ---------------------
                           // class LinkedHashTable
                           // ---------------------

// PRIVATE CLASS METHODS
template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
void LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::adoptList(
                                                                   Link *to,
                                                                   Link *from)
{
    Link *first = from->nextLink();
    Link *last  = from->previousLink();

    if (first == from) {
        to->setNextLink(to);
        to->setPreviousLink(to);
    }
    else {
        to->setNextLink(first);
        to->setPreviousLink(last);
        first->setPreviousLink(to);
        last->setNextLink(to);
    }

    from->setNextLink(from);
    from->setPreviousLink(from);
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
void LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::linkBefore(
                                                                Link *position,
                                                                Link *link)
{
    Link *previous = position->previousLink();

    link->setPreviousLink(previous);
    link->setNextLink(position);
    previous->setNextLink(link);
    position->setPreviousLink(link);
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
bsl::size_t
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::numBucketsFor(
                                                        bsl::size_t numEntries)
{
    if (0 == numEntries) {
        return 0;                                                     // RETURN
    }

    bsl::size_t result = k_MIN_NUM_BUCKETS;
    while (result < numEntries) {
        BSLS_ASSERT_OPT(result <= ~bsl::size_t() / 2);

        result *= 2;
    }
    return result;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
void LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::unlink(Link *link)
{
    link->previousLink()->setNextLink(link->nextLink());
    link->nextLink()->setPreviousLink(link->previousLink());
}

// PRIVATE MANIPULATORS
template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
template <class ARG1>
typename LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::Node *
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::createNode(
                              bsl::size_t                             hashCode,
                              BSLS_COMPILERFEATURES_FORWARD_REF(ARG1) arg1)
{
    growIfNeeded();

    Node *node = bslma::AllocatorUtil::allocateObject<Node>(d_allocator);

    bslma::DeallocateObjectProctor<allocator_type, Node> proctor(d_allocator,
                                                                 node);

    bslma::ConstructionUtil::construct(
                                   node->entryAddress(),
                                   d_allocator,
                                   BSLS_COMPILERFEATURES_FORWARD(ARG1, arg1));
    proctor.release();

    node->setHashCode(hashCode);
    linkIntoBucket(node);
    linkBefore(&d_sentinel, node);
    ++d_size;

    return node;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
template <class ARG1, class ARG2>
typename LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::Node *
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::createNode(
                              bsl::size_t                             hashCode,
                              BSLS_COMPILERFEATURES_FORWARD_REF(ARG1) arg1,
                              BSLS_COMPILERFEATURES_FORWARD_REF(ARG2) arg2)
{
    growIfNeeded();

    Node *node = bslma::AllocatorUtil::allocateObject<Node>(d_allocator);

    bslma::DeallocateObjectProctor<allocator_type, Node> proctor(d_allocator,
                                                                 node);

    bslma::ConstructionUtil::construct(
                                   node->entryAddress(),
                                   d_allocator,
                                   BSLS_COMPILERFEATURES_FORWARD(ARG1, arg1),
                                   BSLS_COMPILERFEATURES_FORWARD(ARG2, arg2));
    proctor.release();

    node->setHashCode(hashCode);
    linkIntoBucket(node);
    linkBefore(&d_sentinel, node);
    ++d_size;

    return node;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
void LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::destroyAllNodes()
{
    Link *link = d_sentinel.nextLink();
    while (link != &d_sentinel) {
        Node *node = static_cast<Node *>(link);
        link = link->nextLink();

        bslma::DestructionUtil::destroy(node->entryAddress());
        bslma::AllocatorUtil::deallocateObject(d_allocator, node);
    }

    d_sentinel.setNextLink(&d_sentinel);
    d_sentinel.setPreviousLink(&d_sentinel);
    d_size = 0;

    for (bsl::size_t i = 0; i < d_numBuckets; ++i) {
        d_buckets_p[i] = 0;
    }
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
void LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::growIfNeeded()
{
    if (d_size >= d_numBuckets) {
        rehashRaw(0 == d_numBuckets ? static_cast<bsl::size_t>(
                                                             k_MIN_NUM_BUCKETS)
                                    : 2 * d_numBuckets);
    }
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
void LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::linkIntoBucket(
                                                                    Node *node)
{
    BSLS_ASSERT_SAFE(d_buckets_p);

    Node **head = d_buckets_p + bucketIndex(node->hashCode());
    node->setBucketNext(*head);
    *head = node;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
void LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::rehashRaw(
                                                     bsl::size_t newNumBuckets)
{
    BSLS_ASSERT_SAFE(0 == newNumBuckets || k_MIN_NUM_BUCKETS <= newNumBuckets);
    BSLS_ASSERT_SAFE(0 == (newNumBuckets & (newNumBuckets - 1)));
    BSLS_ASSERT_SAFE(0 != newNumBuckets || 0 == d_size);

    Node **newBuckets = 0;
    int    newShift   = 0;

    if (newNumBuckets) {
        newBuckets = bslma::AllocatorUtil::allocateObject<Node *>(
                                                                d_allocator,
                                                                newNumBuckets);
        for (bsl::size_t i = 0; i < newNumBuckets; ++i) {
            newBuckets[i] = 0;
        }

        int log2 = 0;
        while ((static_cast<bsl::size_t>(1) << log2) < newNumBuckets) {
            ++log2;
        }
        newShift = 64 - log2;
    }

    if (d_buckets_p) {
        bslma::AllocatorUtil::deallocateObject(d_allocator,
                                               d_buckets_p,
                                               d_numBuckets);
    }

    d_buckets_p   = newBuckets;
    d_numBuckets  = newNumBuckets;
    d_bucketShift = newShift;

    for (Link *link = d_sentinel.nextLink();
         link != &d_sentinel;
         link = link->nextLink()) {
        linkIntoBucket(static_cast<Node *>(link));
    }
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
void LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::unlinkFromBucket(
                                                                    Node *node)
{
    Node **head = d_buckets_p + bucketIndex(node->hashCode());
    if (*head == node) {
        *head = node->bucketNext();
        return;                                                       // RETURN
    }

    Node *previous = *head;
    while (previous->bucketNext() != node) {
        BSLS_ASSERT_SAFE(previous->bucketNext());

        previous = previous->bucketNext();
    }
    previous->setBucketNext(node->bucketNext());
}

// PRIVATE ACCESSORS
template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
bsl::size_t LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::bucketIndex(
                                                    bsl::size_t hashCode) const
{
    BSLS_ASSERT_SAFE(d_numBuckets);

    // Fibonacci hashing: 0x9E3779B97F4A7C15 is 2^64 divided by the golden
    // ratio.

    const bsls::Types::Uint64 k_MULTIPLIER = 0x9E3779B97F4A7C15ULL;

    return static_cast<bsl::size_t>(
             (static_cast<bsls::Types::Uint64>(hashCode) * k_MULTIPLIER)
                                                             >> d_bucketShift);
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
typename LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::Node *
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::findNode(
                                                const KEY&  key,
                                                bsl::size_t hashCode) const
{
    if (0 == d_size) {
        return 0;                                                     // RETURN
    }

    for (Node *node = d_buckets_p[bucketIndex(hashCode)];
         node;
         node = node->bucketNext()) {
        if (node->hashCode() == hashCode
         && d_equal(ENTRY_UTIL::key(node->entry()), key)) {
            return node;                                              // RETURN
        }
    }
    return 0;
}

// CREATORS
template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::LinkedHashTable()
: d_buckets_p(0)
, d_numBuckets(0)
, d_bucketShift(0)
, d_size(0)
, d_ordering(LinkedHashTableOrdering::e_INSERTION_ORDER)
, d_hasher()
, d_equal()
, d_allocator()
{
    d_sentinel.setNextLink(&d_sentinel);
    d_sentinel.setPreviousLink(&d_sentinel);
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::LinkedHashTable(
                                               const allocator_type& allocator)
: d_buckets_p(0)
, d_numBuckets(0)
, d_bucketShift(0)
, d_size(0)
, d_ordering(LinkedHashTableOrdering::e_INSERTION_ORDER)
, d_hasher()
, d_equal()
, d_allocator(allocator)
{
    d_sentinel.setNextLink(&d_sentinel);
    d_sentinel.setPreviousLink(&d_sentinel);
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::LinkedHashTable(
                                LinkedHashTableOrdering::Enum ordering,
                                bsl::size_t                   capacity,
                                const HASH&                   hash,
                                const EQUAL&                  equal,
                                const allocator_type&         allocator)
: d_buckets_p(0)
, d_numBuckets(0)
, d_bucketShift(0)
, d_size(0)
, d_ordering(ordering)
, d_hasher(hash)
, d_equal(equal)
, d_allocator(allocator)
{
    BSLS_ASSERT_SAFE(LinkedHashTableOrdering::e_INSERTION_ORDER <= ordering);
    BSLS_ASSERT_SAFE(LinkedHashTableOrdering::e_ACCESS_ORDER    >= ordering);

    d_sentinel.setNextLink(&d_sentinel);
    d_sentinel.setPreviousLink(&d_sentinel);

    if (capacity) {
        rehashRaw(numBucketsFor(capacity));
    }
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::LinkedHashTable(
                                        const LinkedHashTable& original,
                                        const allocator_type&  allocator)
: d_buckets_p(0)
, d_numBuckets(0)
, d_bucketShift(0)
, d_size(0)
, d_ordering(original.d_ordering)
, d_hasher(original.d_hasher)
, d_equal(original.d_equal)
, d_allocator(allocator)
{
    d_sentinel.setNextLink(&d_sentinel);
    d_sentinel.setPreviousLink(&d_sentinel);

    if (0 == original.d_size) {
        return;                                                       // RETURN
    }

    rehashRaw(numBucketsFor(original.d_size));

    BSLS_TRY {
        for (const Link *link = original.d_sentinel.nextLink();
             link != &original.d_sentinel;
             link = link->nextLink()) {
            const Node *node = static_cast<const Node *>(link);
            createNode(node->hashCode(), node->entry());
        }
    }
    BSLS_CATCH(...) {
        destroyAllNodes();
        rehashRaw(0);
        BSLS_RETHROW;
    }
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::LinkedHashTable(
                                   bslmf::MovableRef<LinkedHashTable> original)
: d_buckets_p(MoveUtil::access(original).d_buckets_p)
, d_numBuckets(MoveUtil::access(original).d_numBuckets)
, d_bucketShift(MoveUtil::access(original).d_bucketShift)
, d_size(MoveUtil::access(original).d_size)
, d_ordering(MoveUtil::access(original).d_ordering)
, d_hasher(MoveUtil::access(original).d_hasher)
, d_equal(MoveUtil::access(original).d_equal)
, d_allocator(MoveUtil::access(original).d_allocator)
{
    LinkedHashTable& lvalue = original;

    adoptList(&d_sentinel, &lvalue.d_sentinel);

    lvalue.d_buckets_p   = 0;
    lvalue.d_numBuckets  = 0;
    lvalue.d_bucketShift = 0;
    lvalue.d_size        = 0;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::LinkedHashTable(
                               bslmf::MovableRef<LinkedHashTable> original,
                               const allocator_type&              allocator)
: d_buckets_p(0)
, d_numBuckets(0)
, d_bucketShift(0)
, d_size(0)
, d_ordering(MoveUtil::access(original).d_ordering)
, d_hasher(MoveUtil::access(original).d_hasher)
, d_equal(MoveUtil::access(original).d_equal)
, d_allocator(allocator)
{
    LinkedHashTable& lvalue = original;

    d_sentinel.setNextLink(&d_sentinel);
    d_sentinel.setPreviousLink(&d_sentinel);

    if (allocator == lvalue.d_allocator) {
        adoptList(&d_sentinel, &lvalue.d_sentinel);

        d_buckets_p   = lvalue.d_buckets_p;
        d_numBuckets  = lvalue.d_numBuckets;
        d_bucketShift = lvalue.d_bucketShift;
        d_size        = lvalue.d_size;

        lvalue.d_buckets_p   = 0;
        lvalue.d_numBuckets  = 0;
        lvalue.d_bucketShift = 0;
        lvalue.d_size        = 0;
        return;                                                       // RETURN
    }

    if (0 == lvalue.d_size) {
        return;                                                       // RETURN
    }

    rehashRaw(numBucketsFor(lvalue.d_size));

    BSLS_TRY {
        for (Link *link = lvalue.d_sentinel.nextLink();
             link != &lvalue.d_sentinel;
             link = link->nextLink()) {
            Node *node = static_cast<Node *>(link);
            createNode(node->hashCode(), MoveUtil::move(node->entry()));
        }
    }
    BSLS_CATCH(...) {
        destroyAllNodes();
        rehashRaw(0);
        BSLS_RETHROW;
    }
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::~LinkedHashTable()
{
    BSLS_ASSERT_SAFE(0 == d_numBuckets || d_size <= d_numBuckets);

    destroyAllNodes();
    rehashRaw(0);
}

// MANIPULATORS
template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>&
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::operator=(
                                                    const LinkedHashTable& rhs)
{
    if (this != &rhs) {
        LinkedHashTable other(rhs, d_allocator);
        swap(other);
    }
    return *this;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>&
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::operator=(
                                        bslmf::MovableRef<LinkedHashTable> rhs)
{
    LinkedHashTable& lvalue = rhs;

    if (this != &lvalue) {
        if (d_allocator == lvalue.d_allocator) {
            LinkedHashTable other(MoveUtil::move(lvalue));
            swap(other);
        }
        else {
            LinkedHashTable other(MoveUtil::move(lvalue), d_allocator);
            swap(other);
        }
    }
    return *this;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
typename LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::iterator
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::begin()
{
    return iterator(IteratorImp(d_sentinel.nextLink()));
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
void LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::clear()
{
    destroyAllNodes();
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
template <class ARG1>
inline
typename LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::iterator
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::emplaceNew(
                              bsl::size_t                             hashCode,
                              BSLS_COMPILERFEATURES_FORWARD_REF(ARG1) arg1)
{
    Node *node = createNode(hashCode,
                            BSLS_COMPILERFEATURES_FORWARD(ARG1, arg1));

    BSLS_ASSERT_SAFE(hashCode == d_hasher(ENTRY_UTIL::key(node->entry())));

    return iterator(IteratorImp(node));
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
template <class ARG1, class ARG2>
inline
typename LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::iterator
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::emplaceNew(
                              bsl::size_t                             hashCode,
                              BSLS_COMPILERFEATURES_FORWARD_REF(ARG1) arg1,
                              BSLS_COMPILERFEATURES_FORWARD_REF(ARG2) arg2)
{
    Node *node = createNode(hashCode,
                            BSLS_COMPILERFEATURES_FORWARD(ARG1, arg1),
                            BSLS_COMPILERFEATURES_FORWARD(ARG2, arg2));

    BSLS_ASSERT_SAFE(hashCode == d_hasher(ENTRY_UTIL::key(node->entry())));

    return iterator(IteratorImp(node));
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
typename LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::iterator
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::end()
{
    return iterator(IteratorImp(&d_sentinel));
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
bsl::size_t LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::erase(
                                                                const KEY& key)
{
    Node *node = findNode(key, d_hasher(key));
    if (!node) {
        return 0;                                                     // RETURN
    }

    erase(const_iterator(IteratorImp(node)));
    return 1;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
typename LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::iterator
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::erase(
                                                       const_iterator position)
{
    BSLS_ASSERT_SAFE(position.imp().link());
    BSLS_ASSERT_SAFE(position != end());
    BSLS_ASSERT_SAFE(0 < d_size);

    Node *node = static_cast<Node *>(position.imp().link());
    Link *next = node->nextLink();

    unlinkFromBucket(node);
    unlink(node);
    --d_size;

    bslma::DestructionUtil::destroy(node->entryAddress());
    bslma::AllocatorUtil::deallocateObject(d_allocator, node);

    return iterator(IteratorImp(next));
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
typename LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::iterator
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::erase(
                                                       const_iterator first,
                                                       const_iterator last)
{
    while (first != last) {
        first = erase(first);
    }
    return iterator(IteratorImp(last.imp().link()));
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
typename LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::iterator
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::find(const KEY& key)
{
    return find(key, d_hasher(key));
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
typename LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::iterator
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::find(
                                                  const KEY&  key,
                                                  bsl::size_t hashCode)
{
    BSLS_ASSERT_SAFE(hashCode == d_hasher(key));

    Node *node = findNode(key, hashCode);
    return node ? iterator(IteratorImp(node)) : end();
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
bsl::pair<
       typename LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::iterator,
       bool>
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::insert(
                                                            const ENTRY& entry)
{
    const KEY&  key      = ENTRY_UTIL::key(entry);
    bsl::size_t hashCode = d_hasher(key);

    Node *node = findNode(key, hashCode);
    if (node) {
        return bsl::pair<iterator, bool>(iterator(IteratorImp(node)),
                                         false);                      // RETURN
    }

    node = createNode(hashCode, entry);
    return bsl::pair<iterator, bool>(iterator(IteratorImp(node)), true);
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
bsl::pair<
       typename LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::iterator,
       bool>
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::insert(
                                                bslmf::MovableRef<ENTRY> entry)
{
    ENTRY&      lvalue   = entry;
    const KEY&  key      = ENTRY_UTIL::key(lvalue);
    bsl::size_t hashCode = d_hasher(key);

    Node *node = findNode(key, hashCode);
    if (node) {
        return bsl::pair<iterator, bool>(iterator(IteratorImp(node)),
                                         false);                      // RETURN
    }

    node = createNode(hashCode, MoveUtil::move(lvalue));
    return bsl::pair<iterator, bool>(iterator(IteratorImp(node)), true);
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
void LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::moveToBack(
                                                       const_iterator position)
{
    BSLS_ASSERT_SAFE(position.imp().link());
    BSLS_ASSERT_SAFE(position != end());

    Link *link = position.imp().link();
    unlink(link);
    linkBefore(&d_sentinel, link);
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
void LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::moveToFront(
                                                       const_iterator position)
{
    BSLS_ASSERT_SAFE(position.imp().link());
    BSLS_ASSERT_SAFE(position != end());

    Link *link = position.imp().link();
    unlink(link);
    linkBefore(d_sentinel.nextLink(), link);
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
void LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::recordAccess(
                                                       const_iterator position)
{
    BSLS_ASSERT_SAFE(position.imp().link());
    BSLS_ASSERT_SAFE(position != end());

    if (LinkedHashTableOrdering::e_ACCESS_ORDER == d_ordering) {
        moveToBack(position);
    }
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
void LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::recordWrite(
                                                       const_iterator position)
{
    BSLS_ASSERT_SAFE(position.imp().link());
    BSLS_ASSERT_SAFE(position != end());

    if (LinkedHashTableOrdering::e_INSERTION_ORDER != d_ordering) {
        moveToBack(position);
    }
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
void LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::rehash(
                                                 bsl::size_t minimumNumBuckets)
{
    bsl::size_t target = numBucketsFor(minimumNumBuckets < d_size
                                       ? d_size
                                       : minimumNumBuckets);
    if (target != d_numBuckets) {
        rehashRaw(target);
    }
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
void LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::reserve(
                                                        bsl::size_t numEntries)
{
    if (numEntries > d_numBuckets) {
        rehashRaw(numBucketsFor(numEntries));
    }
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
void LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::swap(
                                                        LinkedHashTable& other)
{
    BSLS_ASSERT_SAFE(d_allocator == other.d_allocator);

    if (this == &other) {
        return;                                                       // RETURN
    }

    bslalg::SwapUtil::swap(&d_hasher, &other.d_hasher);
    bslalg::SwapUtil::swap(&d_equal,  &other.d_equal);

    Link temp;
    adoptList(&temp,             &d_sentinel);
    adoptList(&d_sentinel,       &other.d_sentinel);
    adoptList(&other.d_sentinel, &temp);

    bslalg::SwapUtil::swap(&d_buckets_p,   &other.d_buckets_p);
    bslalg::SwapUtil::swap(&d_numBuckets,  &other.d_numBuckets);
    bslalg::SwapUtil::swap(&d_bucketShift, &other.d_bucketShift);
    bslalg::SwapUtil::swap(&d_size,        &other.d_size);
    bslalg::SwapUtil::swap(&d_ordering,    &other.d_ordering);
}

// ACCESSORS
template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
typename LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::const_iterator
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::begin() const
{
    return const_iterator(IteratorImp(d_sentinel.nextLink()));
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
bsl::size_t
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::bucket_count() const
{
    return d_numBuckets;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
typename LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::const_iterator
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::end() const
{
    return const_iterator(IteratorImp(const_cast<Link *>(&d_sentinel)));
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
typename LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::const_iterator
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::find(
                                                          const KEY& key) const
{
    return find(key, d_hasher(key));
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
typename LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::const_iterator
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::find(
                                            const KEY&  key,
                                            bsl::size_t hashCode) const
{
    BSLS_ASSERT_SAFE(hashCode == d_hasher(key));

    Node *node = findNode(key, hashCode);
    return node ? const_iterator(IteratorImp(node)) : end();
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
typename LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::allocator_type
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::get_allocator() const
{
    return d_allocator;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
bsl::size_t LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::hashCode(
                                                          const KEY& key) const
{
    return d_hasher(key);
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
HASH LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::hash_function()
                                                                          const
{
    return d_hasher;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
EQUAL LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::key_eq() const
{
    return d_equal;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
float LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::load_factor()
                                                                          const
{
    return 0 == d_numBuckets
           ? 0.0f
           : static_cast<float>(d_size) / static_cast<float>(d_numBuckets);
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
float LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::max_load_factor()
                                                                          const
{
    return 1.0f;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
LinkedHashTableOrdering::Enum
LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::orderingPolicy() const
{
    return d_ordering;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
bsl::size_t LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::size() const
{
    return d_size;
}

}  // close package namespace

// FREE OPERATORS
template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
bool bdlc::operator==(
              const LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>& lhs,
              const LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>& rhs)
{
    typedef LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL> Table;

    if (lhs.size() != rhs.size()) {
        return false;                                                 // RETURN
    }

    typename Table::const_iterator lhsIt = lhs.begin();
    typename Table::const_iterator rhsIt = rhs.begin();
    for (; lhsIt != lhs.end(); ++lhsIt, ++rhsIt) {
        if (!(*lhsIt == *rhsIt)) {
            return false;                                             // RETURN
        }
    }
    return true;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
bool bdlc::operator!=(
              const LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>& lhs,
              const LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>& rhs)
{
    return !(lhs == rhs);
}

// FREE FUNCTIONS
template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
void bdlc::swap(LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>& a,
                LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>& b)
{
    typedef LinkedHashTable<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL> Table;

    if (a.get_allocator() == b.get_allocator()) {
        a.swap(b);
        return;                                                       // RETURN
    }

    Table futureA(b, a.get_allocator());
    Table futureB(a, b.get_allocator());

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
