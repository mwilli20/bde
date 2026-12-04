// bdlc_indexmap_table.h                                              -*-C++-*-
#ifndef INCLUDED_BDLC_INDEXMAP_TABLE
#define INCLUDED_BDLC_INDEXMAP_TABLE

#include <bsls_ident.h>
BSLS_IDENT("$Id: $")

//@PURPOSE: Provide an insertion-ordered hash table of entries and indices.
//
//@CLASSES:
//  bdlc::IndexMap_Table: dense entry array indexed by an open-addressed table
//
//@SEE_ALSO: bdlc_indexmap, bdlc_indexset, bdlc_flathashtable_groupcontrol
//
//@DESCRIPTION: This component provides a class template,
// `bdlc::IndexMap_Table`, that implements the storage and lookup logic shared
// by `bdlc::IndexMap` and `bdlc::IndexSet`.  It is not intended for direct
// client use.
//
// The design follows the Rust `indexmap` crate.  Entries are kept in a dense,
// contiguous array in insertion order, together with the hash value of each
// entry's key.  A separate open-addressed table of *slots* stores, for each
// entry, the position of that entry in the dense array.  Each slot has a
// one-byte control value (empty, erased, or a 7-bit fragment of the hash
// value), and the control values are probed one group at a time using
// `bdlc::FlatHashTable_GroupControl` (SIMD instructions on platforms that
// support them).
//
// The (template parameter) type `ENTRY` is the type stored in the dense
// array, and the (template parameter) type `ENTRY_UTIL` must provide the
// following static member function, which returns the key of an entry:
// ```
// static const KEY& key(const ENTRY& entry);
// ```
// The (template parameter) types `HASH` and `EQUAL` are the hash and equality
// functors applied to `KEY` objects.
//
// A table holds at most `k_MAX_SIZE` (2^32 - 1) entries, because the slots
// store entry positions as 32-bit unsigned integers.
//
///Invariants
///----------
// For an `IndexMap_Table` object having `n == size()`:
// 1. The entries at positions `[0 .. n)` of the dense array are constructed,
//    and their keys are unique (as determined by `EQUAL`).
// 2. The stored hash value at position `i` is the value of `HASH` applied to
//    the key of the entry at position `i`.
// 3. Exactly `n` slots are in use, and the in-use slots store the indices
//    `0 .. n - 1`, each exactly once.
// 4. Probing for the key of the entry at position `i` finds the slot storing
//    `i`.
//
// The `isConsistent` accessor verifies these invariants and is intended for
// use in test drivers.
//
///Exception Safety
///----------------
// Insertion, `reserve`, copy construction, and copy assignment provide the
// strong exception guarantee.  Operations that relocate entries within the
// dense array (`shiftRemove`, `swapRemove`, `swapIndices`, `sortBy`, and
// `sortByKey`) cannot throw if the move constructor of `ENTRY` cannot throw
// (in particular, if `ENTRY` is bitwise movable), except that `sortBy` and
// `sortByKey` allocate a temporary array of `size()` positions, and leave
// the table unchanged if that allocation fails.  Otherwise, those
// operations provide the basic guarantee: if the move constructor of an
// entry throws, the entries following the failed position are destroyed, so
// the table remains valid but loses some of its entries.
//
///Usage
///-----
// This section illustrates intended use of this component.  Note that the
// component is meant to be used only through `bdlc::IndexMap` and
// `bdlc::IndexSet`.
//
///Example 1: Basic Usage
/// - - - - - - - - - - -
// First, we define the utility that returns the key of an entry; here, each
// entry is its own key:
// ```
// /// This utility provides the key of an `int` entry, which is the entry.
// struct IntEntryUtil {
//
//     // CLASS METHODS
//
//     /// Return the specified `entry`.
//     static const int& key(const int& entry)
//     {
//         return entry;
//     }
// };
//
// typedef bdlc::IndexMap_Table<int,
//                              int,
//                              IntEntryUtil,
//                              bsl::hash<int>,
//                              bsl::equal_to<int> > IntTable;
// ```
// Then, we create a table, and append three entries, each with the hash value
// of its key, after checking that the key is not already present:
// ```
// bslma::TestAllocator oa("object", veryVeryVeryVerbose);
//
// IntTable table(0, bsl::hash<int>(), bsl::equal_to<int>(), &oa);
//
// const int values[] = { 30, 10, 20, 10 };
//
// for (int i = 0; i < 4; ++i) {
//     int               entry     = values[i];
//     const bsl::size_t hashValue = table.hashOf(entry);
//
//     if (table.size() == table.findIndex(entry, hashValue)) {
//         table.insertNew(&entry, hashValue);
//     }
// }
//
// assert(3  == table.size());
// assert(30 == table.begin()[0]);
// assert(1  == table.findIndex(10));
// ```
// Next, we remove the first entry in constant time; the last entry takes its
// position:
// ```
// table.swapRemove(0);
//
// assert(2  == table.size());
// assert(20 == table.begin()[0]);
// assert(0  == table.findIndex(20));
// assert(2  == table.findIndex(30));  // not found: `size()`
// ```
// Finally, we sort the entries by key:
// ```
// table.sortByKey();
//
// assert(10 == table.begin()[0]);
// assert(20 == table.begin()[1]);
// assert(table.isConsistent());
// ```

#include <bdlscm_version.h>

#include <bdlc_flathashtable_groupcontrol.h>

#include <bdlb_bitutil.h>

#include <bslalg_arrayprimitives.h>
#include <bslalg_swaputil.h>

#include <bslma_allocatorutil.h>
#include <bslma_bslallocator.h>
#include <bslma_constructionutil.h>
#include <bslma_deallocateobjectproctor.h>
#include <bslma_destructionutil.h>
#include <bslma_destructorproctor.h>
#include <bslma_usesbslmaallocator.h>

#include <bslmf_isbitwisemoveable.h>
#include <bslmf_movableref.h>
#include <bslmf_nestedtraitdeclaration.h>

#include <bsls_assert.h>
#include <bsls_objectbuffer.h>
#include <bsls_performancehint.h>

#include <bslstl_stdexceptutil.h>

#include <bsl_algorithm.h>
#include <bsl_cstddef.h>
#include <bsl_cstdint.h>
#include <bsl_cstring.h>
#include <bsl_vector.h>

namespace BloombergLP {
namespace bdlc {

                            // ====================
                            // class IndexMap_Table
                            // ====================

/// This class template implements an insertion-ordered hash table: a dense
/// array of `ENTRY` objects, kept in insertion order, together with an
/// open-addressed table of slots that maps the key of each entry (obtained
/// using `ENTRY_UTIL::key`) to the entry's position in the dense array.  See
/// {Invariants} for the relationship between the dense array and the slots.
template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
class IndexMap_Table {

  private:
    // PRIVATE TYPES
    typedef FlatHashTable_GroupControl GroupControl;

    /// This class implements a proctor that, unless released, restores the
    /// invariants of a table whose dense array contains a (possibly empty)
    /// range of unconstructed positions `[holeBegin .. tailBegin)` by
    /// destroying the entries at positions `[tailBegin .. size())`,
    /// reducing the size of the table to `holeBegin`, and rebuilding the
    /// slots.
    class HoleProctor {

        // DATA
        IndexMap_Table *d_table_p;    // managed table, or 0 if released
        bsl::size_t     d_holeBegin;  // first unconstructed position
        bsl::size_t     d_tailBegin;  // first constructed position after hole

      private:
        // NOT IMPLEMENTED
        HoleProctor(const HoleProctor&);
        HoleProctor& operator=(const HoleProctor&);

      public:
        // CREATORS

        /// Create a proctor managing the specified `table`, whose dense
        /// array has unconstructed positions in the range specified by
        /// `[holeBegin .. tailBegin)`.
        HoleProctor(IndexMap_Table *table,
                    bsl::size_t     holeBegin,
                    bsl::size_t     tailBegin);

        /// Unless released, restore the invariants of the managed table as
        /// described in the class documentation, and destroy this object.
        ~HoleProctor();

        // MANIPULATORS

        /// Release the managed table from management by this proctor.
        void release();

        /// Set the range of unconstructed positions of the managed table to
        /// the specified `[holeBegin .. tailBegin)`.
        void setHole(bsl::size_t holeBegin, bsl::size_t tailBegin);
    };

    /// This class implements a proctor that, unless released, calls
    /// `reset` on a table.
    class ResetProctor {

        // DATA
        IndexMap_Table *d_table_p;  // managed table, or 0 if released

      private:
        // NOT IMPLEMENTED
        ResetProctor(const ResetProctor&);
        ResetProctor& operator=(const ResetProctor&);

      public:
        // CREATORS

        /// Create a proctor managing the specified `table`.
        explicit ResetProctor(IndexMap_Table *table);

        /// Unless released, call `reset` on the managed table, and destroy
        /// this object.
        ~ResetProctor();

        // MANIPULATORS

        /// Release the managed table from management by this proctor.
        void release();
    };

    /// This class provides a strict weak ordering on positions in a dense
    /// array of entries, using a (template parameter) `COMPARATOR` applied
    /// to the entries at those positions and breaking ties by comparing
    /// the positions themselves, so that sorting positions with this
    /// ordering is stable with respect to `COMPARATOR`.
    template <class COMPARATOR>
    class IndexComparator {

        // DATA
        const ENTRY *d_entries_p;     // dense array of entries
        COMPARATOR  *d_comparator_p;  // entry comparator

      public:
        // CREATORS

        /// Create a comparator of positions in the specified `entries`
        /// using the specified `comparator`.
        IndexComparator(const ENTRY *entries, COMPARATOR *comparator);

        // ACCESSORS

        /// Return `true` if the entry at the specified `lhs` position is
        /// ordered before the entry at the specified `rhs` position, or if
        /// the two entries are equivalent and `lhs < rhs`, and `false`
        /// otherwise.
        bool operator()(bsl::size_t lhs, bsl::size_t rhs) const;
    };

    /// This class provides a comparator of entries that applies
    /// `operator<` to the keys of the entries.
    struct KeyLess {

        // ACCESSORS

        /// Return `true` if the key of the specified `lhs` is less than the
        /// key of the specified `rhs`, and `false` otherwise.
        bool operator()(const ENTRY& lhs, const ENTRY& rhs) const;
    };

    // DATA
    ENTRY          *d_entries_p;          // dense array of entries

    bsl::size_t    *d_hashes_p;           // hash value of each entry

    bsl::size_t     d_size;               // number of entries

    bsl::size_t     d_entryCapacity;      // capacity of the dense arrays

    bsl::uint8_t   *d_controls_p;         // control value of each slot

    bsl::uint32_t  *d_slots_p;            // entry position stored in slot

    bsl::size_t     d_numSlots;           // number of slots (0 or a power of
                                          // two at least `k_MIN_NUM_SLOTS`)

    bsl::size_t     d_numErased;          // number of erased slots

    int             d_groupControlShift;  // shift of a hash value to obtain
                                          // the index of its first group

    HASH            d_hasher;             // hasher

    EQUAL           d_equal;              // equality comparator

    bsl::allocator<char>
                    d_allocator;          // allocator for all memory

    // FRIENDS
    friend class HoleProctor;
    friend class ResetProctor;

    // PRIVATE CLASS METHODS

    /// Return the maximum number of in-use and erased slots permitted for
    /// a table having the specified `numSlots`.
    static bsl::size_t maxLoad(bsl::size_t numSlots);

    /// Return the minimum number of slots, 0 or a power of two at least
    /// `k_MIN_NUM_SLOTS`, that can accommodate the specified `numEntries`.
    static bsl::size_t numSlotsFor(bsl::size_t numEntries);

    // PRIVATE MANIPULATORS

    /// Destroy the entries at positions `[tailBegin .. size())`, set the
    /// size of this table to the specified `newSize`, and rebuild the
    /// slots.  The behavior is undefined unless the entries at positions
    /// `[newSize .. tailBegin)` are not constructed, and
    /// `newSize <= tailBegin <= size()`.
    void abandon(bsl::size_t newSize, bsl::size_t tailBegin);

    /// Mark the specified in-use `slot` as no longer in use.
    void eraseSlot(bsl::size_t slot);

    /// Grow the capacity of the dense arrays to at least the specified
    /// `minimumCapacity`.  This method provides the strong exception
    /// guarantee.
    void growEntries(bsl::size_t minimumCapacity);

    /// Store the specified `index` in an available slot for the specified
    /// `hashValue`.  The behavior is undefined unless an available slot
    /// exists.
    void insertSlot(bsl::size_t hashValue, bsl::size_t index);

    /// Reorder the entries of this table so that the entry at each position
    /// `i` is the entry previously at position `permutation[i]`, and
    /// rebuild the slots.  The specified `permutation` array is modified.
    /// The behavior is undefined unless `permutation` is a permutation of
    /// `0 .. size() - 1`.
    void permute(bsl::size_t *permutation);

    /// Ensure that this table has capacity for one more entry.  Throw
    /// `bsl::length_error` if `k_MAX_SIZE == size()`.  This method provides
    /// the strong exception guarantee.
    void prepareForInsert();

    /// Mark all slots as empty and store the indices of all entries in the
    /// slots.
    void rebuildSlots();

    /// Replace the slots of this table with the specified `numSlots` slots
    /// and rebuild them.  This method provides the strong exception
    /// guarantee.  The behavior is undefined unless `numSlots` is a power
    /// of two at least `k_MIN_NUM_SLOTS` and `size() <= maxLoad(numSlots)`.
    void resizeSlots(bsl::size_t numSlots);

    // PRIVATE ACCESSORS

    /// Return the slot storing the index of the entry having the specified
    /// `key`, whose hash value is the specified `hashValue`, or
    /// `d_numSlots` if there is no such entry.
    bsl::size_t findSlot(const KEY& key, bsl::size_t hashValue) const;

    /// Return the slot storing the specified `index`, whose entry has the
    /// specified `hashValue`.  The behavior is undefined unless
    /// `index < size()` and `hashValue` is the hash value of the entry at
    /// `index`.
    bsl::size_t findSlotOfIndex(bsl::size_t hashValue,
                                bsl::size_t index) const;

  public:
    // PUBLIC TYPES
    typedef bsl::allocator<char> allocator_type;

    // PUBLIC CLASS DATA
    static const bsl::size_t k_MIN_NUM_SLOTS = 2 * GroupControl::k_SIZE;

    /// The maximum number of entries of a table (the slots store entry
    /// positions as 32-bit unsigned integers).
    static const bsl::size_t k_MAX_SIZE = 0xFFFFFFFFu;

    // TRAITS
    BSLMF_NESTED_TRAIT_DECLARATION(IndexMap_Table, bslma::UsesBslmaAllocator);

    // CREATORS

    /// Create an empty table having capacity for at least the specified
    /// `capacity` entries, using the specified `hash` and `equal` functors.
    /// Optionally specify an `allocator` used to supply memory; otherwise,
    /// the default allocator is used.  If `0 == capacity`, no memory is
    /// allocated.
    IndexMap_Table(bsl::size_t           capacity,
                   const HASH&           hash,
                   const EQUAL&          equal,
                   const allocator_type& allocator = allocator_type());

    /// Create a table having the same entries, in the same order, and the
    /// same hasher and equality comparator as the specified `original`.
    /// Optionally specify an `allocator` used to supply memory; otherwise,
    /// the default allocator is used.
    IndexMap_Table(const IndexMap_Table& original,
                   const allocator_type& allocator = allocator_type());

    /// Create a table having the same entries, hasher, equality comparator,
    /// and allocator as the specified `original`.  The contents of
    /// `original` are moved (in constant time) to the new table, and
    /// `original` is left empty.  No exception is thrown.
    IndexMap_Table(bslmf::MovableRef<IndexMap_Table> original);

    /// Create a table having the same entries, hasher, and equality
    /// comparator as the specified `original`, using the specified
    /// `allocator` to supply memory.  If `allocator == original's
    /// allocator`, the contents of `original` are moved (in constant time);
    /// otherwise, each entry of `original` is move-constructed into memory
    /// supplied by `allocator`.  In either case, `original` is left empty.
    /// If an exception is thrown, `original` is left empty and all of its
    /// memory is released.
    IndexMap_Table(bslmf::MovableRef<IndexMap_Table> original,
                   const allocator_type&             allocator);

    /// Destroy this object and each of its entries.
    ~IndexMap_Table();

    // MANIPULATORS

    /// Assign to this object the entries, hasher, and equality comparator
    /// of the specified `rhs`, and return a reference providing modifiable
    /// access to this object.  This method provides the strong exception
    /// guarantee.
    IndexMap_Table& operator=(const IndexMap_Table& rhs);

    /// Assign to this object the entries, hasher, and equality comparator
    /// of the specified `rhs`, and return a reference providing modifiable
    /// access to this object.  If this object and `rhs` use the same
    /// allocator, the contents of `rhs` are moved (in constant time);
    /// otherwise, each entry of `rhs` is move-constructed into memory
    /// supplied by the allocator of this object.  In either case, `rhs` is
    /// left empty.  If an exception is thrown, this object is unchanged and
    /// `rhs` is left empty.
    IndexMap_Table& operator=(bslmf::MovableRef<IndexMap_Table> rhs);

    /// Return the address of the first entry of the dense array of this
    /// table.
    ENTRY *begin();

    /// Destroy all entries of this table, retaining allocated memory.
    void clear();

    /// Return the address one past the last entry of the dense array of
    /// this table.
    ENTRY *end();

    /// Append to this table an entry move-constructed from the specified
    /// `entry`, whose key has the specified `hashValue`, and destroy
    /// `*entry`.  If an exception is thrown, this table is unchanged and
    /// `*entry` is not destroyed.  Throw `bsl::length_error` if
    /// `k_MAX_SIZE == size()`.  The behavior is undefined unless
    /// `hashValue` is the hash value of the key of `*entry`, no entry
    /// having that key is in this table, and, if `ENTRY` uses an allocator,
    /// `*entry` uses the allocator of this table.
    void insertNew(ENTRY *entry, bsl::size_t hashValue);

    /// Ensure that this table can hold at least the specified `numEntries`
    /// entries without allocating.  Throw `bsl::length_error` if
    /// `k_MAX_SIZE < numEntries`.  This method provides the strong
    /// exception guarantee.
    void reserve(bsl::size_t numEntries);

    /// Destroy all entries of this table and release all memory.
    void reset();

    /// Remove the entries at positions `[first .. last)`, shifting the
    /// following entries down to fill the gap and preserving their order.
    /// The behavior is undefined unless `first <= last <= size()`.
    void shiftRemove(bsl::size_t first, bsl::size_t last);

    /// Stably sort the entries of this table using the specified
    /// `comparator`, which must provide a strict weak ordering on `ENTRY`
    /// objects via `bool comparator(const ENTRY&, const ENTRY&)`.
    template <class COMPARATOR>
    void sortBy(COMPARATOR comparator);

    /// Stably sort the entries of this table by applying `operator<` to
    /// their keys.
    void sortByKey();

    /// Exchange the contents, hasher, and equality comparator of this
    /// object with those of the specified `other`.  The behavior is
    /// undefined unless this object and `other` use the same allocator.
    void swap(IndexMap_Table& other);

    /// Exchange the positions of the entries at the specified `i` and `j`
    /// positions.  The behavior is undefined unless `i < size()` and
    /// `j < size()`.
    void swapIndices(bsl::size_t i, bsl::size_t j);

    /// Remove the entry at the specified `index`, moving the last entry
    /// into its position.  The behavior is undefined unless
    /// `index < size()`.
    void swapRemove(bsl::size_t index);

    /// Remove the entries at positions `[newSize .. size())`.  If
    /// `size() <= newSize`, this method has no effect.
    void truncate(bsl::size_t newSize);

    // ACCESSORS

    /// Return the address of the first entry of the dense array of this
    /// table.
    const ENTRY *begin() const;

    /// Return the number of entries this table can hold without
    /// allocating, assuming no entries are removed.
    bsl::size_t capacity() const;

    /// Return the address one past the last entry of the dense array of
    /// this table.
    const ENTRY *end() const;

    /// Return the position of the entry having the specified `key`, or
    /// `size()` if there is no such entry.
    bsl::size_t findIndex(const KEY& key) const;

    /// Return the position of the entry having the specified `key`, whose
    /// hash value is the specified `hashValue`, or `size()` if there is no
    /// such entry.  The behavior is undefined unless `hashValue` is the
    /// hash value of `key`.
    bsl::size_t findIndex(const KEY& key, bsl::size_t hashValue) const;

    /// Return the hash value of the specified `key`.
    bsl::size_t hashOf(const KEY& key) const;

    /// Return the stored hash value of the entry at the specified `index`.
    /// The behavior is undefined unless `index < size()`.
    bsl::size_t hashValueAt(bsl::size_t index) const;

    /// Return (a copy of) the hasher of this table.
    HASH hash_function() const;

    /// Return `true` if all of the {Invariants} of this table hold, and
    /// `false` otherwise.  Note that this method is intended for testing.
    bool isConsistent() const;

    /// Return (a copy of) the equality comparator of this table.
    EQUAL key_eq() const;

    /// Return the number of erased slots of this table.  Note that this
    /// method is intended for testing.
    bsl::size_t numErasedSlots() const;

    /// Return the number of slots of this table.  Note that this method is
    /// intended for testing.
    bsl::size_t numSlots() const;

    /// Return the number of entries in this table.
    bsl::size_t size() const;

                                  // Aspects

    /// Return the allocator used by this table to supply memory.
    allocator_type get_allocator() const;
};

// ============================================================================
//                             INLINE DEFINITIONS
// ============================================================================

                    // -----------------------------------
                    // class IndexMap_Table::HoleProctor
                    // -----------------------------------

// CREATORS
template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::HoleProctor::HoleProctor(
                                                  IndexMap_Table *table,
                                                  bsl::size_t     holeBegin,
                                                  bsl::size_t     tailBegin)
: d_table_p(table)
, d_holeBegin(holeBegin)
, d_tailBegin(tailBegin)
{
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::HoleProctor::
                                                                ~HoleProctor()
{
    if (d_table_p) {
        d_table_p->abandon(d_holeBegin, d_tailBegin);
    }
}

// MANIPULATORS
template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
void
IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::HoleProctor::release()
{
    d_table_p = 0;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
void IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::HoleProctor::setHole(
                                                     bsl::size_t holeBegin,
                                                     bsl::size_t tailBegin)
{
    d_holeBegin = holeBegin;
    d_tailBegin = tailBegin;
}

                    // ------------------------------------
                    // class IndexMap_Table::ResetProctor
                    // ------------------------------------

// CREATORS
template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::ResetProctor::
                                           ResetProctor(IndexMap_Table *table)
: d_table_p(table)
{
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::ResetProctor::
                                                               ~ResetProctor()
{
    if (d_table_p) {
        d_table_p->reset();
    }
}

// MANIPULATORS
template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
void
IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::ResetProctor::release()
{
    d_table_p = 0;
}

                  // ---------------------------------------
                  // class IndexMap_Table::IndexComparator
                  // ---------------------------------------

// CREATORS
template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
template <class COMPARATOR>
inline
IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::
    IndexComparator<COMPARATOR>::IndexComparator(const ENTRY *entries,
                                                 COMPARATOR  *comparator)
: d_entries_p(entries)
, d_comparator_p(comparator)
{
}

// ACCESSORS
template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
template <class COMPARATOR>
inline
bool IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::
     IndexComparator<COMPARATOR>::operator()(bsl::size_t lhs,
                                             bsl::size_t rhs) const
{
    if ((*d_comparator_p)(d_entries_p[lhs], d_entries_p[rhs])) {
        return true;                                                  // RETURN
    }
    if ((*d_comparator_p)(d_entries_p[rhs], d_entries_p[lhs])) {
        return false;                                                 // RETURN
    }
    return lhs < rhs;
}

                      // -------------------------------
                      // struct IndexMap_Table::KeyLess
                      // -------------------------------

// ACCESSORS
template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
bool IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::KeyLess::operator()(
                                                  const ENTRY& lhs,
                                                  const ENTRY& rhs) const
{
    return ENTRY_UTIL::key(lhs) < ENTRY_UTIL::key(rhs);
}

                            // --------------------
                            // class IndexMap_Table
                            // --------------------

// PRIVATE CLASS METHODS
template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
bsl::size_t IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::maxLoad(
                                                          bsl::size_t numSlots)
{
    return numSlots / 8 * 7;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
bsl::size_t IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::numSlotsFor(
                                                        bsl::size_t numEntries)
{
    if (0 == numEntries) {
        return 0;                                                     // RETURN
    }

    bsl::size_t numSlots = k_MIN_NUM_SLOTS;
    while (maxLoad(numSlots) < numEntries) {
        numSlots *= 2;
    }
    return numSlots;
}

// PRIVATE MANIPULATORS
template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
void IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::abandon(
                                                       bsl::size_t newSize,
                                                       bsl::size_t tailBegin)
{
    BSLS_ASSERT_SAFE(newSize   <= tailBegin);
    BSLS_ASSERT_SAFE(tailBegin <= d_size);

    for (bsl::size_t i = tailBegin; i < d_size; ++i) {
        bslma::DestructionUtil::destroy(d_entries_p + i);
    }
    d_size = newSize;
    rebuildSlots();
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
void IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::eraseSlot(
                                                              bsl::size_t slot)
{
    BSLS_ASSERT_SAFE(slot < d_numSlots);
    BSLS_ASSERT_SAFE(0 == (d_controls_p[slot] & GroupControl::k_EMPTY));

    // If the group containing `slot` has never been full, no probe sequence
    // has continued past it, so the slot can be marked empty instead of
    // erased.

    const bsl::size_t groupStart = slot - slot % GroupControl::k_SIZE;

    if (GroupControl(d_controls_p + groupStart).neverFull()) {
        d_controls_p[slot] = GroupControl::k_EMPTY;
    }
    else {
        d_controls_p[slot] = GroupControl::k_ERASED;
        ++d_numErased;
    }
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
void IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::growEntries(
                                                   bsl::size_t minimumCapacity)
{
    if (minimumCapacity <= d_entryCapacity) {
        return;                                                       // RETURN
    }

    bsl::size_t newCapacity = d_entryCapacity * 2;
    if (newCapacity < minimumCapacity) {
        newCapacity = minimumCapacity;
    }

    ENTRY *entries = bslma::AllocatorUtil::allocateObject<ENTRY>(d_allocator,
                                                                 newCapacity);

    bslma::DeallocateObjectProctor<bsl::allocator<char>, ENTRY>
                            entriesProctor(d_allocator, entries, newCapacity);

    bsl::size_t *hashes = bslma::AllocatorUtil::allocateObject<bsl::size_t>(
                                                                  d_allocator,
                                                                  newCapacity);

    bslma::DeallocateObjectProctor<bsl::allocator<char>, bsl::size_t>
                              hashesProctor(d_allocator, hashes, newCapacity);

    if (d_size) {
        bslalg::ArrayPrimitives::destructiveMove(entries,
                                                 d_entries_p,
                                                 d_entries_p + d_size,
                                                 bsl::allocator<ENTRY>(
                                                                d_allocator));
        bsl::memcpy(hashes, d_hashes_p, d_size * sizeof(bsl::size_t));
    }

    entriesProctor.release();
    hashesProctor.release();

    if (d_entries_p) {
        bslma::AllocatorUtil::deallocateObject(d_allocator,
                                               d_entries_p,
                                               d_entryCapacity);
        bslma::AllocatorUtil::deallocateObject(d_allocator,
                                               d_hashes_p,
                                               d_entryCapacity);
    }

    d_entries_p     = entries;
    d_hashes_p      = hashes;
    d_entryCapacity = newCapacity;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
void IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::insertSlot(
                                                        bsl::size_t hashValue,
                                                        bsl::size_t index)
{
    BSLS_ASSERT_SAFE(0 < d_numSlots);

    bsl::size_t slot = (hashValue >> d_groupControlShift)
                                                        * GroupControl::k_SIZE;

    for (bsl::size_t i = 0; i < d_numSlots; i += GroupControl::k_SIZE) {
        GroupControl  groupControl(d_controls_p + slot);
        bsl::uint32_t candidates = groupControl.available();

        if (candidates) {
            slot += bdlb::BitUtil::numTrailingUnsetBits(candidates);

            if (GroupControl::k_ERASED == d_controls_p[slot]) {
                --d_numErased;
            }
            d_controls_p[slot] = static_cast<bsl::uint8_t>(hashValue & 0x7F);
            d_slots_p[slot]    = static_cast<bsl::uint32_t>(index);
            return;                                                   // RETURN
        }

        slot = (slot + GroupControl::k_SIZE) & (d_numSlots - 1);
    }

    BSLS_ASSERT_OPT_UNREACHABLE("IndexMap_Table ran out of available slots");
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
void IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::permute(
                                                     bsl::size_t *permutation)
{
    // Apply the permutation one cycle at a time.  The proctor rebuilds the
    // slots if an exception is thrown; between cycles there is no hole.

    HoleProctor proctor(this, d_size, d_size);

    for (bsl::size_t i = 0; i < d_size; ++i) {
        if (permutation[i] == i) {
            continue;                                               // CONTINUE
        }

        bsls::ObjectBuffer<ENTRY> buffer;
        ENTRY                    *tmp     = buffer.address();
        const bsl::size_t         tmpHash = d_hashes_p[i];

        bslma::ConstructionUtil::destructiveMove(tmp,
                                                 d_allocator,
                                                 d_entries_p + i);
        bslma::DestructorProctor<ENTRY> tmpProctor(tmp);

        bsl::size_t j = i;
        proctor.setHole(j, j + 1);

        while (true) {
            const bsl::size_t k = permutation[j];
            permutation[j] = j;

            if (k == i) {
                bslma::ConstructionUtil::destructiveMove(d_entries_p + j,
                                                         d_allocator,
                                                         tmp);
                tmpProctor.release();
                d_hashes_p[j] = tmpHash;
                break;
            }

            bslma::ConstructionUtil::destructiveMove(d_entries_p + j,
                                                     d_allocator,
                                                     d_entries_p + k);
            d_hashes_p[j] = d_hashes_p[k];
            j = k;
            proctor.setHole(j, j + 1);
        }
        proctor.setHole(d_size, d_size);
    }

    proctor.release();
    rebuildSlots();
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
void IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::prepareForInsert()
{
    if (BSLS_PERFORMANCEHINT_PREDICT_UNLIKELY(d_size >= k_MAX_SIZE)) {
        BloombergLP::bslstl::StdExceptUtil::throwLengthError(
                                     "IndexMap_Table: maximum size exceeded");
    }

    if (d_size + d_numErased + 1 > maxLoad(d_numSlots)) {
        if (0 < d_numErased && (d_size + 1) * 2 <= maxLoad(d_numSlots)) {
            // Many of the unavailable slots are erased; reclaim them without
            // allocating.

            rebuildSlots();
        }
        else {
            resizeSlots(numSlotsFor(d_size + 1));
        }
    }

    if (d_size == d_entryCapacity) {
        // `growEntries` at least doubles the capacity; start with room for a
        // few entries.

        growEntries(d_size < 4 ? 4 : d_size + 1);
    }
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
void IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::rebuildSlots()
{
    if (0 == d_numSlots) {
        return;                                                       // RETURN
    }

    bsl::memset(d_controls_p, GroupControl::k_EMPTY, d_numSlots);
    d_numErased = 0;

    for (bsl::size_t i = 0; i < d_size; ++i) {
        insertSlot(d_hashes_p[i], i);
    }
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
void IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::resizeSlots(
                                                          bsl::size_t numSlots)
{
    BSLS_ASSERT_SAFE(k_MIN_NUM_SLOTS <= numSlots);
    BSLS_ASSERT_SAFE(0 == (numSlots & (numSlots - 1)));
    BSLS_ASSERT_SAFE(d_size <= maxLoad(numSlots));

    bsl::uint8_t *controls =
                bslma::AllocatorUtil::allocateObject<bsl::uint8_t>(d_allocator,
                                                                   numSlots);

    bslma::DeallocateObjectProctor<bsl::allocator<char>, bsl::uint8_t>
                              controlsProctor(d_allocator, controls, numSlots);

    bsl::uint32_t *slots =
               bslma::AllocatorUtil::allocateObject<bsl::uint32_t>(d_allocator,
                                                                   numSlots);

    controlsProctor.release();

    if (d_controls_p) {
        bslma::AllocatorUtil::deallocateObject(d_allocator,
                                               d_controls_p,
                                               d_numSlots);
        bslma::AllocatorUtil::deallocateObject(d_allocator,
                                               d_slots_p,
                                               d_numSlots);
    }

    d_controls_p        = controls;
    d_slots_p           = slots;
    d_numSlots          = numSlots;
    d_groupControlShift = static_cast<int>(
                                sizeof(bsl::size_t) * 8
                              - bdlb::BitUtil::log2(static_cast<bsl::uint64_t>(
                                            numSlots / GroupControl::k_SIZE)));

    rebuildSlots();
}

// PRIVATE ACCESSORS
template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
bsl::size_t IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::findSlot(
                                                 const KEY&  key,
                                                 bsl::size_t hashValue) const
{
    if (0 == d_numSlots) {
        return d_numSlots;                                            // RETURN
    }

    const bsl::uint8_t hashlet = static_cast<bsl::uint8_t>(hashValue & 0x7F);

    bsl::size_t slot = (hashValue >> d_groupControlShift)
                                                        * GroupControl::k_SIZE;

    for (bsl::size_t i = 0; i < d_numSlots; i += GroupControl::k_SIZE) {
        GroupControl  groupControl(d_controls_p + slot);
        bsl::uint32_t candidates = groupControl.match(hashlet);

        while (candidates) {
            const int         offset = bdlb::BitUtil::numTrailingUnsetBits(
                                                                   candidates);
            const bsl::size_t index  = d_slots_p[slot + offset];

            if (BSLS_PERFORMANCEHINT_PREDICT_LIKELY(
                               d_equal(ENTRY_UTIL::key(d_entries_p[index]),
                                       key))) {
                return slot + offset;                                 // RETURN
            }
            candidates = bdlb::BitUtil::withBitCleared(candidates, offset);
        }

        if (BSLS_PERFORMANCEHINT_PREDICT_LIKELY(groupControl.neverFull())) {
            break;
        }

        slot = (slot + GroupControl::k_SIZE) & (d_numSlots - 1);
    }

    return d_numSlots;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
bsl::size_t
IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::findSlotOfIndex(
                                                  bsl::size_t hashValue,
                                                  bsl::size_t index) const
{
    BSLS_ASSERT_SAFE(index < d_size);
    BSLS_ASSERT_SAFE(hashValue == d_hashes_p[index]);

    const bsl::uint8_t hashlet = static_cast<bsl::uint8_t>(hashValue & 0x7F);

    bsl::size_t slot = (hashValue >> d_groupControlShift)
                                                        * GroupControl::k_SIZE;

    for (bsl::size_t i = 0; i < d_numSlots; i += GroupControl::k_SIZE) {
        GroupControl  groupControl(d_controls_p + slot);
        bsl::uint32_t candidates = groupControl.match(hashlet);

        while (candidates) {
            const int offset = bdlb::BitUtil::numTrailingUnsetBits(candidates);

            if (d_slots_p[slot + offset] == index) {
                return slot + offset;                                 // RETURN
            }
            candidates = bdlb::BitUtil::withBitCleared(candidates, offset);
        }

        slot = (slot + GroupControl::k_SIZE) & (d_numSlots - 1);
    }

    BSLS_ASSERT_OPT_UNREACHABLE("IndexMap_Table index not found in slots");
    return d_numSlots;
}

// CREATORS
template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::IndexMap_Table(
                                              bsl::size_t           capacity,
                                              const HASH&           hash,
                                              const EQUAL&          equal,
                                              const allocator_type& allocator)
: d_entries_p(0)
, d_hashes_p(0)
, d_size(0)
, d_entryCapacity(0)
, d_controls_p(0)
, d_slots_p(0)
, d_numSlots(0)
, d_numErased(0)
, d_groupControlShift(0)
, d_hasher(hash)
, d_equal(equal)
, d_allocator(allocator)
{
    if (capacity) {
        ResetProctor proctor(this);
        reserve(capacity);
        proctor.release();
    }
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::IndexMap_Table(
                                         const IndexMap_Table& original,
                                         const allocator_type& allocator)
: d_entries_p(0)
, d_hashes_p(0)
, d_size(0)
, d_entryCapacity(0)
, d_controls_p(0)
, d_slots_p(0)
, d_numSlots(0)
, d_numErased(0)
, d_groupControlShift(0)
, d_hasher(original.d_hasher)
, d_equal(original.d_equal)
, d_allocator(allocator)
{
    if (original.d_size) {
        ResetProctor proctor(this);

        reserve(original.d_size);

        for (bsl::size_t i = 0; i < original.d_size; ++i) {
            bslma::ConstructionUtil::construct(d_entries_p + i,
                                               d_allocator,
                                               original.d_entries_p[i]);
            d_hashes_p[i] = original.d_hashes_p[i];
            ++d_size;
        }
        rebuildSlots();

        proctor.release();
    }
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::IndexMap_Table(
                                    bslmf::MovableRef<IndexMap_Table> original)
: d_entries_p(0)
, d_hashes_p(0)
, d_size(0)
, d_entryCapacity(0)
, d_controls_p(0)
, d_slots_p(0)
, d_numSlots(0)
, d_numErased(0)
, d_groupControlShift(0)
, d_hasher(bslmf::MovableRefUtil::access(original).d_hasher)
, d_equal(bslmf::MovableRefUtil::access(original).d_equal)
, d_allocator(bslmf::MovableRefUtil::access(original).d_allocator)
{
    swap(bslmf::MovableRefUtil::access(original));
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::IndexMap_Table(
                            bslmf::MovableRef<IndexMap_Table> original,
                            const allocator_type&             allocator)
: d_entries_p(0)
, d_hashes_p(0)
, d_size(0)
, d_entryCapacity(0)
, d_controls_p(0)
, d_slots_p(0)
, d_numSlots(0)
, d_numErased(0)
, d_groupControlShift(0)
, d_hasher(bslmf::MovableRefUtil::access(original).d_hasher)
, d_equal(bslmf::MovableRefUtil::access(original).d_equal)
, d_allocator(allocator)
{
    IndexMap_Table& reference = original;

    if (d_allocator == reference.d_allocator) {
        swap(reference);
    }
    else if (reference.d_size) {
        // The entries of `original` are moved one at a time.  If an exception
        // is thrown, both tables are reset, since `original` may then hold
        // moved-from entries whose stored hash values are stale.

        ResetProctor proctor(this);
        ResetProctor originalProctor(&reference);

        reserve(reference.d_size);

        for (bsl::size_t i = 0; i < reference.d_size; ++i) {
            bslma::ConstructionUtil::construct(
                             d_entries_p + i,
                             d_allocator,
                             bslmf::MovableRefUtil::move(
                                                 reference.d_entries_p[i]));
            d_hashes_p[i] = reference.d_hashes_p[i];
            ++d_size;
        }
        rebuildSlots();

        proctor.release();
        reference.clear();
        originalProctor.release();
    }
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::~IndexMap_Table()
{
    reset();
}

// MANIPULATORS
template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>&
IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::operator=(
                                                    const IndexMap_Table& rhs)
{
    if (this != &rhs) {
        IndexMap_Table tmp(rhs, d_allocator);
        swap(tmp);
    }
    return *this;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>&
IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::operator=(
                                         bslmf::MovableRef<IndexMap_Table> rhs)
{
    IndexMap_Table& reference = rhs;

    if (this != &reference) {
        IndexMap_Table tmp(bslmf::MovableRefUtil::move(reference),
                           d_allocator);
        swap(tmp);
    }
    return *this;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
ENTRY *IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::begin()
{
    return d_entries_p;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
void IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::clear()
{
    for (bsl::size_t i = 0; i < d_size; ++i) {
        bslma::DestructionUtil::destroy(d_entries_p + i);
    }
    d_size = 0;

    if (d_numSlots) {
        bsl::memset(d_controls_p, GroupControl::k_EMPTY, d_numSlots);
    }
    d_numErased = 0;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
ENTRY *IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::end()
{
    return d_entries_p + d_size;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
void IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::insertNew(
                                                       ENTRY       *entry,
                                                       bsl::size_t  hashValue)
{
    BSLS_ASSERT_SAFE(entry);
    BSLS_ASSERT_SAFE(hashValue == d_hasher(ENTRY_UTIL::key(*entry)));
    BSLS_ASSERT_SAFE(d_size == findIndex(ENTRY_UTIL::key(*entry),
                                         hashValue));

    prepareForInsert();

    bslma::ConstructionUtil::destructiveMove(d_entries_p + d_size,
                                             d_allocator,
                                             entry);
    d_hashes_p[d_size] = hashValue;
    insertSlot(hashValue, d_size);
    ++d_size;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
void IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::reserve(
                                                        bsl::size_t numEntries)
{
    if (numEntries > k_MAX_SIZE) {
        BloombergLP::bslstl::StdExceptUtil::throwLengthError(
                                     "IndexMap_Table: maximum size exceeded");
    }

    const bsl::size_t numSlots = numSlotsFor(numEntries);

    if (numSlots > d_numSlots) {
        resizeSlots(numSlots);
    }
    growEntries(numEntries);
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
void IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::reset()
{
    for (bsl::size_t i = 0; i < d_size; ++i) {
        bslma::DestructionUtil::destroy(d_entries_p + i);
    }
    d_size = 0;

    if (d_entries_p) {
        bslma::AllocatorUtil::deallocateObject(d_allocator,
                                               d_entries_p,
                                               d_entryCapacity);
        d_entries_p = 0;
    }
    if (d_hashes_p) {
        bslma::AllocatorUtil::deallocateObject(d_allocator,
                                               d_hashes_p,
                                               d_entryCapacity);
        d_hashes_p = 0;
    }
    d_entryCapacity = 0;

    if (d_controls_p) {
        bslma::AllocatorUtil::deallocateObject(d_allocator,
                                               d_controls_p,
                                               d_numSlots);
        d_controls_p = 0;
    }
    if (d_slots_p) {
        bslma::AllocatorUtil::deallocateObject(d_allocator,
                                               d_slots_p,
                                               d_numSlots);
        d_slots_p = 0;
    }
    d_numSlots          = 0;
    d_numErased         = 0;
    d_groupControlShift = 0;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
void IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::shiftRemove(
                                                           bsl::size_t first,
                                                           bsl::size_t last)
{
    BSLS_ASSERT_SAFE(first <= last);
    BSLS_ASSERT_SAFE(last  <= d_size);

    const bsl::size_t count = last - first;

    if (0 == count) {
        return;                                                       // RETURN
    }

    for (bsl::size_t i = first; i < last; ++i) {
        eraseSlot(findSlotOfIndex(d_hashes_p[i], i));
        bslma::DestructionUtil::destroy(d_entries_p + i);
    }

    // Shift the hash values first, so that if moving an entry throws, the
    // hash value at each position before the hole is that of its entry.

    bsl::memmove(d_hashes_p + first,
                 d_hashes_p + last,
                 (d_size - last) * sizeof(bsl::size_t));

    if (bslmf::IsBitwiseMoveable<ENTRY>::value) {
        bsl::memmove(static_cast<void *>(d_entries_p + first),
                     static_cast<const void *>(d_entries_p + last),
                     (d_size - last) * sizeof(ENTRY));
    }
    else {
        HoleProctor proctor(this, first, last);

        for (bsl::size_t i = last; i < d_size; ++i) {
            bslma::ConstructionUtil::destructiveMove(d_entries_p + i - count,
                                                     d_allocator,
                                                     d_entries_p + i);
            proctor.setHole(i - count + 1, i + 1);
        }

        proctor.release();
    }

    d_size -= count;

    // Renumber the slots storing positions of the shifted entries.

    for (bsl::size_t slot = 0; slot < d_numSlots; ++slot) {
        if (0 == (d_controls_p[slot] & GroupControl::k_EMPTY)
         && d_slots_p[slot] >= last) {
            d_slots_p[slot] -= static_cast<bsl::uint32_t>(count);
        }
    }
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
template <class COMPARATOR>
void IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::sortBy(
                                                         COMPARATOR comparator)
{
    if (d_size < 2) {
        return;                                                       // RETURN
    }

    bsl::vector<bsl::size_t> permutation(d_size, 0, d_allocator);
    for (bsl::size_t i = 0; i < d_size; ++i) {
        permutation[i] = i;
    }

    bsl::sort(permutation.begin(),
              permutation.end(),
              IndexComparator<COMPARATOR>(d_entries_p, &comparator));

    permute(permutation.data());
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
void IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::sortByKey()
{
    sortBy(KeyLess());
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
void IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::swap(
                                                        IndexMap_Table& other)
{
    BSLS_ASSERT_SAFE(d_allocator == other.d_allocator);

    bslalg::SwapUtil::swap(&d_entries_p,         &other.d_entries_p);
    bslalg::SwapUtil::swap(&d_hashes_p,          &other.d_hashes_p);
    bslalg::SwapUtil::swap(&d_size,              &other.d_size);
    bslalg::SwapUtil::swap(&d_entryCapacity,     &other.d_entryCapacity);
    bslalg::SwapUtil::swap(&d_controls_p,        &other.d_controls_p);
    bslalg::SwapUtil::swap(&d_slots_p,           &other.d_slots_p);
    bslalg::SwapUtil::swap(&d_numSlots,          &other.d_numSlots);
    bslalg::SwapUtil::swap(&d_numErased,         &other.d_numErased);
    bslalg::SwapUtil::swap(&d_groupControlShift, &other.d_groupControlShift);
    bslalg::SwapUtil::swap(&d_hasher,            &other.d_hasher);
    bslalg::SwapUtil::swap(&d_equal,             &other.d_equal);
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
void IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::swapIndices(
                                                               bsl::size_t i,
                                                               bsl::size_t j)
{
    BSLS_ASSERT_SAFE(i < d_size);
    BSLS_ASSERT_SAFE(j < d_size);

    if (i == j) {
        return;                                                       // RETURN
    }
    if (j < i) {
        bsl::size_t t = i;
        i = j;
        j = t;
    }

    const bsl::size_t slotI = findSlotOfIndex(d_hashes_p[i], i);
    const bsl::size_t slotJ = findSlotOfIndex(d_hashes_p[j], j);
    const bsl::size_t hashJ = d_hashes_p[j];

    bsls::ObjectBuffer<ENTRY> buffer;
    ENTRY                    *tmp = buffer.address();

    // Move the entry at `j` (the later position) out first, so that a
    // failure leaves the entries before the hole intact.

    bslma::ConstructionUtil::destructiveMove(tmp,
                                             d_allocator,
                                             d_entries_p + j);
    bslma::DestructorProctor<ENTRY> tmpProctor(tmp);
    HoleProctor                     proctor(this, j, j + 1);

    bslma::ConstructionUtil::destructiveMove(d_entries_p + j,
                                             d_allocator,
                                             d_entries_p + i);
    d_hashes_p[j] = d_hashes_p[i];
    proctor.setHole(i, i + 1);

    bslma::ConstructionUtil::destructiveMove(d_entries_p + i,
                                             d_allocator,
                                             tmp);
    tmpProctor.release();
    proctor.release();

    d_hashes_p[i]    = hashJ;
    d_slots_p[slotI] = static_cast<bsl::uint32_t>(j);
    d_slots_p[slotJ] = static_cast<bsl::uint32_t>(i);
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
void IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::swapRemove(
                                                             bsl::size_t index)
{
    BSLS_ASSERT_SAFE(index < d_size);

    const bsl::size_t last = d_size - 1;

    eraseSlot(findSlotOfIndex(d_hashes_p[index], index));
    bslma::DestructionUtil::destroy(d_entries_p + index);

    if (index != last) {
        const bsl::size_t lastSlot = findSlotOfIndex(d_hashes_p[last], last);

        HoleProctor proctor(this, index, index + 1);

        bslma::ConstructionUtil::destructiveMove(d_entries_p + index,
                                                 d_allocator,
                                                 d_entries_p + last);
        proctor.release();

        d_hashes_p[index]   = d_hashes_p[last];
        d_slots_p[lastSlot] = static_cast<bsl::uint32_t>(index);
    }

    --d_size;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
void IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::truncate(
                                                           bsl::size_t newSize)
{
    if (newSize >= d_size) {
        return;                                                       // RETURN
    }

    if (0 == newSize) {
        clear();
        return;                                                       // RETURN
    }

    while (d_size > newSize) {
        const bsl::size_t last = d_size - 1;

        eraseSlot(findSlotOfIndex(d_hashes_p[last], last));
        bslma::DestructionUtil::destroy(d_entries_p + last);
        --d_size;
    }
}

// ACCESSORS
template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
const ENTRY *IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::begin() const
{
    return d_entries_p;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
bsl::size_t IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::capacity()
                                                                          const
{
    const bsl::size_t slotCapacity = maxLoad(d_numSlots);

    return slotCapacity < d_entryCapacity ? slotCapacity : d_entryCapacity;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
const ENTRY *IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::end() const
{
    return d_entries_p + d_size;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
bsl::size_t IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::findIndex(
                                                          const KEY& key) const
{
    return findIndex(key, d_hasher(key));
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
bsl::size_t IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::findIndex(
                                                 const KEY&  key,
                                                 bsl::size_t hashValue) const
{
    const bsl::size_t slot = findSlot(key, hashValue);

    return slot == d_numSlots ? d_size : d_slots_p[slot];
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
bsl::size_t IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::hashOf(
                                                          const KEY& key) const
{
    return d_hasher(key);
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
bsl::size_t IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::hashValueAt(
                                                       bsl::size_t index) const
{
    BSLS_ASSERT_SAFE(index < d_size);

    return d_hashes_p[index];
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
HASH IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::hash_function() const
{
    return d_hasher;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
bool IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::isConsistent() const
{
    if (d_size > d_entryCapacity || d_size > maxLoad(d_numSlots)) {
        return false;                                                 // RETURN
    }

    bsl::size_t numInUse  = 0;
    bsl::size_t numErased = 0;
    for (bsl::size_t slot = 0; slot < d_numSlots; ++slot) {
        if (GroupControl::k_ERASED == d_controls_p[slot]) {
            ++numErased;
        }
        else if (0 == (d_controls_p[slot] & GroupControl::k_EMPTY)) {
            if (d_slots_p[slot] >= d_size) {
                return false;                                         // RETURN
            }
            ++numInUse;
        }
    }
    if (numInUse != d_size || numErased != d_numErased) {
        return false;                                                 // RETURN
    }

    for (bsl::size_t i = 0; i < d_size; ++i) {
        const KEY& key = ENTRY_UTIL::key(d_entries_p[i]);
        if (d_hashes_p[i] != d_hasher(key)) {
            return false;                                             // RETURN
        }
        const bsl::size_t slot = findSlot(key, d_hashes_p[i]);
        if (slot == d_numSlots || d_slots_p[slot] != i) {
            return false;                                             // RETURN
        }
    }

    return true;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
EQUAL IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::key_eq() const
{
    return d_equal;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
bsl::size_t
IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::numErasedSlots() const
{
    return d_numErased;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
bsl::size_t IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::numSlots()
                                                                          const
{
    return d_numSlots;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
bsl::size_t IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::size() const
{
    return d_size;
}

                                  // Aspects

template <class KEY, class ENTRY, class ENTRY_UTIL, class HASH, class EQUAL>
inline
typename IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::allocator_type
IndexMap_Table<KEY, ENTRY, ENTRY_UTIL, HASH, EQUAL>::get_allocator() const
{
    return d_allocator;
}

}  // close package namespace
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
