// bdlc_sortedvectorimp.h                                             -*-C++-*-
#ifndef INCLUDED_BDLC_SORTEDVECTORIMP
#define INCLUDED_BDLC_SORTEDVECTORIMP

#include <bsls_ident.h>
BSLS_IDENT("$Id: $")

//@PURPOSE: Provide the implementation shared by the sorted-vector containers.
//
//@CLASSES:
//   bdlc::SortedVectorImp: sorted, unique sequence of entries in a vector
//
//@SEE_ALSO: bdlc_sortedvectorset, bdlc_sortedvectormap, bdlc_sorteduniquetag
//
//@DESCRIPTION: This component defines a class template,
// `bdlc::SortedVectorImp`, that maintains a sequence of entries, held in a
// single contiguous `bsl::vector`, that is sorted by key and contains no two
// entries having equivalent keys.  `bdlc::SortedVectorImp` is the common
// implementation of `bdlc::SortedVectorSet` and `bdlc::SortedVectorMap`, and
// is not intended to be used directly by clients.
//
// The methods taking a `bdlc::SortedUniqueTag` argument (see
// `bdlc_sorteduniquetag`) require, as a precondition, that their input is
// already sorted (by the comparator) and contains no equivalent keys, so that
// no sorting or duplicate removal is necessary.
//
// An instantiation of `bdlc::SortedVectorImp` is an allocator-aware,
// value-semantic type whose salient attribute is the sequence of entries it
// contains.  The comparator is not a salient attribute.
//
///Template Parameters
///-------------------
// `bdlc::SortedVectorImp` is parameterized on four types:
//
// * `KEY`: the type of the key by which entries are ordered.
// * `ENTRY`: the type of the stored entries.
// * `ENTRY_UTIL`: a utility type that provides a class method,
//   `static const KEY& key(const ENTRY& entry)`, returning the key of an
//   entry.
// * `COMPARATOR`: a functor providing a strict weak ordering on `KEY` values
//   through a `const` function-call operator.
//
// For a set, `ENTRY` and `KEY` are the same type and `ENTRY_UTIL::key`
// returns its argument; for a map, `ENTRY` is `bsl::pair<KEY, VALUE>` and
// `ENTRY_UTIL::key` returns the `first` member.
//
///Exception Safety
///----------------
// Inserting or erasing a single entry, other than at the end of the
// sequence, shifts the entries that follow the insertion or erasure point.
// If `ENTRY` provides a non-throwing move constructor and move-assignment
// operator (or is bitwise movable), no exception can be thrown while
// shifting, and such methods provide the strong exception guarantee.
// Otherwise, if an exception is thrown while entries are being shifted, the
// sequence would be left in a state that violates the class invariant (sorted
// and unique), and so the sequence is cleared before the exception is
// propagated: the basic guarantee is provided, and the object is left empty.
// Exceptions thrown while allocating memory, or while constructing the entry
// to be inserted, always leave the object unchanged.  Note that the entry to
// be inserted is first created using the allocator of the object, so that
// only entries having the same allocator are moved while entries are shifted.
//
// The range-insertion methods build the new sequence in separately allocated
// memory before installing it.  The original entries are moved into the new
// storage if `ENTRY` is nothrow move constructible (or not copy
// constructible), and copied otherwise.  Hence, these methods provide the
// strong guarantee unless `ENTRY` is not copy constructible and has a
// throwing move constructor, or the comparator throws after original entries
// have been moved; in those cases the object is left empty.
//
///Usage
///-----
// In this section we show intended use of this component.
//
///Example 1: Implementing a Simple Ordered Set
/// - - - - - - - - - - - - - - - - - - - - - -
// Suppose we want to build a minimal set of `int` values on top of
// `bdlc::SortedVectorImp`.
//
// First, we define the entry utility; for a set, the key of an entry is the
// entry itself:
// ```
// struct IntEntryUtil {
//     // CLASS METHODS
//
//     /// Return the specified `entry`.
//     static const int& key(const int& entry)
//     {
//         return entry;
//     }
// };
// ```
// Then, we define the implementation type:
// ```
// typedef bdlc::SortedVectorImp<int, int, IntEntryUtil, bsl::less<int> >
//                                                                    IntImp;
// ```
// Next, we create an object and insert some values, in no particular order:
// ```
// bslma::TestAllocator oa("object", veryVeryVeryVerbose);
//
// IntImp mX(bsl::less<int>(), &oa);  const IntImp& X = mX;
//
// mX.insert(5);
// mX.insert(1);
// mX.insert(3);
// bsl::pair<IntImp::iterator, bool> rc = mX.insert(3);
// assert(false == rc.second);
// ```
// Then, we insert a range of unsorted values containing duplicates:
// ```
// const int DATA[] = { 4, 2, 4, 1, 0 };
// mX.insert(DATA, DATA + sizeof DATA / sizeof *DATA);
// ```
// Finally, we observe that the values are stored in sorted order, without
// duplicates, and that lookup works as expected:
// ```
// assert(6 == X.size());
// for (int i = 0; i < 6; ++i) {
//     assert(i == X.begin()[i]);
// }
// assert(X.end()   != X.find(4));
// assert(X.end()   == X.find(9));
// assert(X.begin() == X.lower_bound(-1));
// ```

#include <bdlscm_version.h>

#include <bdlc_sorteduniquetag.h>

#include <bslalg_swaputil.h>

#include <bslma_bslallocator.h>
#include <bslma_constructionutil.h>
#include <bslma_destructorguard.h>
#include <bslma_usesbslmaallocator.h>

#include <bslmf_isbitwisemoveable.h>
#include <bslmf_iscopyconstructible.h>
#include <bslmf_isnothrowmoveconstructible.h>
#include <bslmf_istriviallycopyable.h>
#include <bslmf_movableref.h>
#include <bslmf_nestedtraitdeclaration.h>
#include <bslmf_util.h>    // 'forward(V)'

#include <bsls_assert.h>
#include <bsls_compilerfeatures.h>
#include <bsls_keyword.h>
#include <bsls_objectbuffer.h>
#include <bsls_util.h>     // 'forward<T>(V)'

#include <bslstl_stdexceptutil.h>

#include <bsl_algorithm.h>
#include <bsl_cstddef.h>
#include <bsl_utility.h>
#include <bsl_vector.h>

#if BSLS_COMPILERFEATURES_SIMULATE_CPP11_FEATURES
// clang-format off
// Include version that can be compiled with C++03
// Generated on Fri Dec 04 11:15:04 2026
// Command line: sim_cpp11_features bdlc_sortedvectorimp.h

# define COMPILING_BDLC_SORTEDVECTORIMP_H
# include <bdlc_sortedvectorimp_cpp03.h>
# undef COMPILING_BDLC_SORTEDVECTORIMP_H

// clang-format on
#else

namespace BloombergLP {
namespace bdlc {

                     // ================================
                     // class SortedVectorImp_ClearGuard
                     // ================================

/// This component-private class template implements a guard that clears
/// the (template parameter) `CONTAINER` object it manages upon destruction,
/// unless `release` has been called.  It is used to restore the class
/// invariant of `SortedVectorImp` (sorted and unique) if an exception is
/// thrown while elements are being shifted.
template <class CONTAINER>
class SortedVectorImp_ClearGuard {

    // DATA
    CONTAINER *d_container_p;  // managed container, or 0 if released

  private:
    // NOT IMPLEMENTED
    SortedVectorImp_ClearGuard(const SortedVectorImp_ClearGuard&);
    SortedVectorImp_ClearGuard& operator=(const SortedVectorImp_ClearGuard&);

  public:
    // CREATORS

    /// Create a guard managing the specified `container`.
    explicit SortedVectorImp_ClearGuard(CONTAINER *container);

    /// Destroy this guard and, unless `release` has been called, clear the
    /// managed container.
    ~SortedVectorImp_ClearGuard();

    // MANIPULATORS

    /// Release the managed container from management by this guard.
    void release();
};

                    // ==================================
                    // class SortedVectorImp_EntryPtrLess
                    // ==================================

/// This component-private class template provides a functor that orders
/// pointers to (template parameter) `ENTRY` objects by the keys of the
/// entries they address (as determined by the (template parameter)
/// `ENTRY_UTIL` and `COMPARATOR` types), and orders pointers to entries
/// having equivalent keys by address.  When used to sort pointers into a
/// single array, the first (lowest addressed) of a group of entries having
/// equivalent keys is ordered first.
template <class ENTRY, class ENTRY_UTIL, class COMPARATOR>
class SortedVectorImp_EntryPtrLess {

    // DATA
    const COMPARATOR *d_comparator_p;  // key comparator (held, not owned)

  public:
    // CREATORS

    /// Create a functor that uses the specified `comparator` to compare
    /// keys.  The behavior is undefined unless `comparator` outlives this
    /// object.
    explicit SortedVectorImp_EntryPtrLess(const COMPARATOR& comparator);

    //! SortedVectorImp_EntryPtrLess(
    //!                const SortedVectorImp_EntryPtrLess& original) = default;
    //! ~SortedVectorImp_EntryPtrLess() = default;

    // MANIPULATORS
    //! SortedVectorImp_EntryPtrLess& operator=(
    //!                     const SortedVectorImp_EntryPtrLess& rhs) = default;

    // ACCESSORS

    /// Return `true` if the key of the entry addressed by the specified
    /// `lhs` is ordered before the key of the entry addressed by the
    /// specified `rhs`, or if the keys are equivalent and `lhs < rhs`, and
    /// `false` otherwise.  The behavior is undefined unless `lhs` and `rhs`
    /// address elements of the same array.
    bool operator()(const ENTRY *lhs, const ENTRY *rhs) const;
};

                           // =====================
                           // class SortedVectorImp
                           // =====================

/// This class template implements a value-semantic, allocator-aware
/// sequence of (template parameter) `ENTRY` objects held in a
/// `bsl::vector`, sorted by key (as determined by the (template parameter)
/// `ENTRY_UTIL` and `COMPARATOR` types), and containing no two entries
/// having equivalent keys.  See {Template Parameters}.
template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
class SortedVectorImp {

  public:
    // PUBLIC TYPES
    typedef bsl::allocator<>                       allocator_type;
    typedef bsl::vector<ENTRY>                     ContainerType;
    typedef typename ContainerType::iterator       iterator;
    typedef typename ContainerType::const_iterator const_iterator;
    typedef bsl::size_t                            size_type;

  private:
    // PRIVATE TYPES
    typedef bslmf::MovableRefUtil                  MoveUtil;
    typedef SortedVectorImp_ClearGuard<ContainerType>
                                                   ClearGuard;
    typedef SortedVectorImp_EntryPtrLess<ENTRY, ENTRY_UTIL, COMPARATOR>
                                                   EntryPtrLess;

    enum {
        // Use a branchless binary search for trivially copyable keys, whose
        // comparisons are cheap and need no further memory access (see
        // `lowerBoundIndex`).

        k_BRANCHLESS = bsl::is_trivially_copyable<KEY>::value
    };

    // DATA
    ContainerType d_data;        // sorted, unique sequence of entries
    COMPARATOR    d_comparator;  // key comparator

    // PRIVATE MANIPULATORS

    /// Ensure that the capacity of the underlying vector is greater than
    /// its size, growing the capacity geometrically if necessary.  Throw
    /// `bsl::length_error` if `size() == max_size()`.  If an exception is
    /// thrown, this object is unchanged.
    void growIfFull();

    /// Insert the specified `entry`, which must use the allocator of this
    /// object (if `ENTRY` is allocator-aware), at the specified `index` by
    /// moving it, and return an iterator referring to the inserted entry.
    /// If an exception is thrown while entries are being shifted, this
    /// object is cleared.  The behavior is undefined unless inserting an
    /// entry having the key of `entry` at `index` preserves the class
    /// invariant.  Note that only entries having the same allocator are
    /// moved, so no exception is thrown while shifting if `ENTRY` has a
    /// non-throwing move constructor or is bitwise movable.
    iterator insertAtIndex(bsl::size_t index, bslmf::MovableRef<ENTRY> entry);

    /// Insert the entries in the range specified by `first` and `last`
    /// into this object, omitting those having a key equivalent to that of
    /// an entry already in this object or an earlier entry in the range.
    /// If the specified `inputIsSortedUnique` is `true`, the entries in
    /// the range are known to be sorted and unique.
    template <class INPUT_ITERATOR>
    void insertRange(INPUT_ITERATOR first,
                     INPUT_ITERATOR last,
                     bool           inputIsSortedUnique);

    // PRIVATE ACCESSORS

    /// Return the position before which an entry having the specified
    /// `key` should be inserted, and load into the specified `found`
    /// whether an entry having a key equivalent to `key` already exists at
    /// that position.  Use the specified `hint` as the position if it is
    /// correct; otherwise, perform a binary search.
    bsl::size_t findPosition(bool        *found,
                             const KEY&   key,
                             bsl::size_t  hint) const;

    /// Return `true` if the specified `index` is the position in the
    /// sequence before which an entry having the specified `key` can be
    /// inserted preserving the class invariant, and `false` otherwise.
    bool isInsertPosition(bsl::size_t index, const KEY& key) const;

    /// Return the index of the first entry whose key is not ordered before
    /// the specified `key`, or `size()` if there is no such entry.
    template <class LOOKUP_KEY>
    bsl::size_t lowerBoundIndex(const LOOKUP_KEY& key) const;

    /// Return the index of the first entry whose key is ordered after the
    /// specified `key`, or `size()` if there is no such entry.
    template <class LOOKUP_KEY>
    bsl::size_t upperBoundIndex(const LOOKUP_KEY& key) const;

  public:
    // TRAITS
    BSLMF_NESTED_TRAIT_DECLARATION(SortedVectorImp,
                                   bslma::UsesBslmaAllocator);

    // CLASS METHODS

    /// Return `true` if the keys of the entries of the specified
    /// `container` are strictly increasing according to the specified
    /// `comparator`, and `false` otherwise.
    static bool isSortedUnique(const ContainerType& container,
                               const COMPARATOR&    comparator);

    // CREATORS

    /// Create an empty object that uses the specified `comparator` to
    /// order keys and the specified `allocator` to supply memory.
    SortedVectorImp(const COMPARATOR&     comparator,
                    const allocator_type& allocator);

    /// Create an object whose sequence of entries is that of the specified
    /// `container`, using the specified `comparator` to order keys and the
    /// specified `allocator` to supply memory.  The contents of
    /// `container` are moved (in constant time) to this object if
    /// `container.get_allocator() == allocator`, and copied otherwise;
    /// `container` is left in a valid but unspecified state.  The behavior
    /// is undefined unless the keys of the entries of `container` are
    /// strictly increasing according to `comparator`.
    SortedVectorImp(SortedUniqueTag,
                    bslmf::MovableRef<ContainerType> container,
                    const COMPARATOR&                comparator,
                    const allocator_type&            allocator);

    /// Create an object having the same value and comparator as the
    /// specified `original` object, using the specified `allocator` to
    /// supply memory.
    SortedVectorImp(const SortedVectorImp& original,
                    const allocator_type&  allocator);

    /// Create an object having the same value, comparator, and allocator
    /// as the specified `original` object by moving (in constant time) the
    /// contents of `original` to the new object.  `original` is left in a
    /// valid but unspecified state.
    SortedVectorImp(bslmf::MovableRef<SortedVectorImp> original)
                                                         BSLS_KEYWORD_NOEXCEPT;

    /// Create an object having the same value and comparator as the
    /// specified `original` object, using the specified `allocator` to
    /// supply memory.  The contents of `original` are moved (in constant
    /// time) to the new object if `allocator == original.get_allocator()`,
    /// and are move-inserted (in linear time) otherwise.  `original` is
    /// left in a valid but unspecified state.
    SortedVectorImp(bslmf::MovableRef<SortedVectorImp> original,
                    const allocator_type&              allocator);

    //! ~SortedVectorImp() = default;

    // MANIPULATORS

    /// Assign to this object the value and comparator of the specified
    /// `rhs` object, and return a reference providing modifiable access to
    /// this object.  If an exception is thrown, this object is unchanged.
    SortedVectorImp& operator=(const SortedVectorImp& rhs);

    /// Assign to this object the value and comparator of the specified
    /// `rhs` object, and return a reference providing modifiable access to
    /// this object.  The contents of `rhs` are moved (in constant time) to
    /// this object if `get_allocator() == rhs.get_allocator()`, and are
    /// move-inserted (in linear time) otherwise.  `rhs` is left in a valid
    /// but unspecified state.  If an exception is thrown, this object is
    /// unchanged.
    SortedVectorImp& operator=(bslmf::MovableRef<SortedVectorImp> rhs);

    /// Return an iterator providing modifiable access to the first entry
    /// in this object, or the past-the-end iterator if this object is
    /// empty.
    iterator begin() BSLS_KEYWORD_NOEXCEPT;

    /// Remove all entries from this object.  Note that the capacity is not
    /// changed.
    void clear() BSLS_KEYWORD_NOEXCEPT;

#if !BSLS_COMPILERFEATURES_SIMULATE_CPP11_FEATURES
    /// Create an `ENTRY` object from the specified `args` (and this
    /// object's allocator, if `ENTRY` is allocator-aware) and insert it
    /// into this object if an entry having an equivalent key is not already
    /// present.  Return a pair whose `first` member is an iterator
    /// referring to the (possibly newly inserted) entry having a key
    /// equivalent to that of the created object, and whose `second` member
    /// is `true` if a new entry was inserted, and `false` otherwise.
    template <class... ARGS>
    bsl::pair<iterator, bool> emplace(ARGS&&... args);

    /// Create an `ENTRY` object from the specified `args` (and this
    /// object's allocator, if `ENTRY` is allocator-aware) and insert it
    /// into this object if an entry having an equivalent key is not already
    /// present, using the specified `hint` as a suggestion of the insertion
    /// position.  Return an iterator referring to the (possibly newly
    /// inserted) entry having a key equivalent to that of the created
    /// object.  The behavior is undefined unless `hint` is a valid iterator
    /// into this object.
    template <class... ARGS>
    iterator emplace_hint(const_iterator hint, ARGS&&... args);
#endif

    /// Return the past-the-end iterator providing modifiable access to
    /// this object.
    iterator end() BSLS_KEYWORD_NOEXCEPT;

    /// Return a pair of iterators providing modifiable access to the
    /// sequence of entries having a key equivalent to the specified `key`.
    template <class LOOKUP_KEY>
    bsl::pair<iterator, iterator> equal_range(const LOOKUP_KEY& key);

    /// Remove from this object the entry at the specified `position`, and
    /// return an iterator referring to the entry immediately following the
    /// removed entry, or the past-the-end iterator if the removed entry was
    /// the last.  The behavior is undefined unless `position` is a valid
    /// dereferenceable iterator into this object.
    iterator erase(const_iterator position);

    /// Remove from this object the entries in the range specified by
    /// `first` and `last`, and return an iterator referring to the entry
    /// that followed the last removed entry.  The behavior is undefined
    /// unless `[first .. last)` is a valid range of iterators into this
    /// object.
    iterator erase(const_iterator first, const_iterator last);

    /// Remove from this object the entry having a key equivalent to the
    /// specified `key`, if one exists, and return the number of removed
    /// entries (0 or 1).
    bsl::size_t eraseKey(const KEY& key);

    /// Return the sequence of entries held by this object, leaving this
    /// object empty.  The returned container uses the allocator of this
    /// object.
    ContainerType extract();

    /// Return an iterator providing modifiable access to the entry having
    /// a key equivalent to the specified `key`, or `end()` if no such entry
    /// exists.
    template <class LOOKUP_KEY>
    iterator find(const LOOKUP_KEY& key);

    /// Insert the specified `entry` into this object if an entry having an
    /// equivalent key is not already present.  Return a pair whose `first`
    /// member is an iterator referring to the (possibly newly inserted)
    /// entry having a key equivalent to that of `entry`, and whose `second`
    /// member is `true` if a new entry was inserted, and `false` otherwise.
    /// In the second overload, `entry` is left in a valid but unspecified
    /// state if it is inserted.
    bsl::pair<iterator, bool> insert(const ENTRY& entry);
    bsl::pair<iterator, bool> insert(bslmf::MovableRef<ENTRY> entry);

    /// Insert the specified `entry` into this object if an entry having an
    /// equivalent key is not already present, using the specified `hint`
    /// as a suggestion of the insertion position.  Return an iterator
    /// referring to the (possibly newly inserted) entry having a key
    /// equivalent to that of `entry`.  In the second overload, `entry` is
    /// left in a valid but unspecified state if it is inserted.  The
    /// behavior is undefined unless `hint` is a valid iterator into this
    /// object.
    iterator insert(const_iterator hint, const ENTRY& entry);
    iterator insert(const_iterator hint, bslmf::MovableRef<ENTRY> entry);

    /// Insert into this object the entries in the range specified by
    /// `first` and `last`, omitting each entry whose key is equivalent to
    /// that of an entry already present or of an earlier entry in the
    /// range.  The behavior is undefined unless `[first .. last)` is a
    /// valid range that does not refer to entries of this object.
    template <class INPUT_ITERATOR>
    void insert(INPUT_ITERATOR first, INPUT_ITERATOR last);

    /// Insert into this object the entries in the range specified by
    /// `first` and `last`, omitting each entry whose key is equivalent to
    /// that of an entry already present.  The behavior is undefined unless
    /// `[first .. last)` is a valid range that does not refer to entries of
    /// this object, and the keys of the entries in the range are strictly
    /// increasing according to the comparator of this object.
    template <class INPUT_ITERATOR>
    void insert(SortedUniqueTag, INPUT_ITERATOR first, INPUT_ITERATOR last);

    /// Insert the specified `entry` into this object before the specified
    /// `position`, and return an iterator referring to the newly inserted
    /// entry.  In the second overload, `entry` is left in a valid but
    /// unspecified state.  The behavior is undefined unless `position` is
    /// a valid iterator into this object, no entry having a key equivalent
    /// to that of `entry` is present, and inserting `entry` before
    /// `position` preserves the ordering of the sequence.
    iterator insertAt(const_iterator position, const ENTRY& entry);
    iterator insertAt(const_iterator           position,
                      bslmf::MovableRef<ENTRY> entry);

    /// Return an iterator providing modifiable access to the first entry
    /// whose key is not ordered before the specified `key`, or `end()` if
    /// no such entry exists.
    template <class LOOKUP_KEY>
    iterator lower_bound(const LOOKUP_KEY& key);

    /// Replace the sequence of entries of this object with that of the
    /// specified `container`.  The contents of `container` are moved (in
    /// constant time) to this object if
    /// `container.get_allocator() == get_allocator()`, and copied
    /// otherwise; `container` is left in a valid but unspecified state.
    /// The behavior is undefined unless the keys of the entries of
    /// `container` are strictly increasing according to the comparator of
    /// this object.
    void replace(bslmf::MovableRef<ContainerType> container);

    /// Change the capacity of this object to at least the specified
    /// `numEntries`.  If an exception is thrown, this object is unchanged.
    void reserve(bsl::size_t numEntries);

    /// Reduce the capacity of this object to its size.  If an exception is
    /// thrown, this object is unchanged.
    void shrink_to_fit();

    /// Exchange the value and comparator of this object with those of the
    /// specified `other` object.  This method provides the no-throw
    /// exception-safety guarantee if the comparator's swap does not throw.
    /// The behavior is undefined unless
    /// `get_allocator() == other.get_allocator()`.
    void swap(SortedVectorImp& other);

    /// Return an iterator providing modifiable access to the first entry
    /// whose key is ordered after the specified `key`, or `end()` if no
    /// such entry exists.
    template <class LOOKUP_KEY>
    iterator upper_bound(const LOOKUP_KEY& key);

    // ACCESSORS

    /// Return an iterator providing non-modifiable access to the first
    /// entry in this object, or the past-the-end iterator if this object is
    /// empty.
    const_iterator begin() const BSLS_KEYWORD_NOEXCEPT;

    /// Return the number of entries this object can hold without
    /// reallocation.
    bsl::size_t capacity() const BSLS_KEYWORD_NOEXCEPT;

    /// Return a reference providing non-modifiable access to the comparator
    /// of this object.
    const COMPARATOR& comparator() const BSLS_KEYWORD_NOEXCEPT;

    /// Return a reference providing non-modifiable access to the underlying
    /// sorted sequence of entries.
    const ContainerType& container() const BSLS_KEYWORD_NOEXCEPT;

    /// Return `true` if this object contains an entry having a key
    /// equivalent to the specified `key`, and `false` otherwise.
    template <class LOOKUP_KEY>
    bool contains(const LOOKUP_KEY& key) const;

    /// Return the number of entries (0 or 1) having a key equivalent to
    /// the specified `key`.
    template <class LOOKUP_KEY>
    bsl::size_t count(const LOOKUP_KEY& key) const;

    /// Return `true` if this object contains no entries, and `false`
    /// otherwise.
    bool empty() const BSLS_KEYWORD_NOEXCEPT;

    /// Return the past-the-end iterator providing non-modifiable access to
    /// this object.
    const_iterator end() const BSLS_KEYWORD_NOEXCEPT;

    /// Return a pair of iterators providing non-modifiable access to the
    /// sequence of entries having a key equivalent to the specified `key`.
    template <class LOOKUP_KEY>
    bsl::pair<const_iterator, const_iterator> equal_range(
                                                 const LOOKUP_KEY& key) const;

    /// Return an iterator providing non-modifiable access to the entry
    /// having a key equivalent to the specified `key`, or `end()` if no
    /// such entry exists.
    template <class LOOKUP_KEY>
    const_iterator find(const LOOKUP_KEY& key) const;

    /// Return the allocator used by this object to supply memory.
    allocator_type get_allocator() const BSLS_KEYWORD_NOEXCEPT;

    /// Return an iterator providing non-modifiable access to the first
    /// entry whose key is not ordered before the specified `key`, or
    /// `end()` if no such entry exists.
    template <class LOOKUP_KEY>
    const_iterator lower_bound(const LOOKUP_KEY& key) const;

    /// Return the maximum possible number of entries in this object.
    bsl::size_t max_size() const BSLS_KEYWORD_NOEXCEPT;

    /// Return the number of entries in this object.
    bsl::size_t size() const BSLS_KEYWORD_NOEXCEPT;

    /// Return an iterator providing non-modifiable access to the first
    /// entry whose key is ordered after the specified `key`, or `end()` if
    /// no such entry exists.
    template <class LOOKUP_KEY>
    const_iterator upper_bound(const LOOKUP_KEY& key) const;
};

// FREE OPERATORS

/// Return `true` if the specified `lhs` and `rhs` objects have the same
/// value, and `false` otherwise.  Two `SortedVectorImp` objects have the
/// same value if they have the same number of entries and corresponding
/// entries compare equal using `operator==`.
template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
bool operator==(
               const SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>& lhs,
               const SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>& rhs);

/// Return `true` if the specified `lhs` and `rhs` objects do not have the
/// same value, and `false` otherwise.  Two `SortedVectorImp` objects do not
/// have the same value if they do not have the same number of entries, or
/// some corresponding entries do not compare equal using `operator==`.
template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
bool operator!=(
               const SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>& lhs,
               const SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>& rhs);

// FREE FUNCTIONS

/// Exchange the values of the specified `a` and `b` objects.  If
/// `a.get_allocator() == b.get_allocator()`, this function provides the
/// no-throw exception-safety guarantee; otherwise, it provides the basic
/// guarantee, and each object retains its allocator.
template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
void swap(SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>& a,
          SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>& b);

// ============================================================================
//                             INLINE DEFINITIONS
// ============================================================================

                     // --------------------------------
                     // class SortedVectorImp_ClearGuard
                     // --------------------------------

// CREATORS
template <class CONTAINER>
inline
SortedVectorImp_ClearGuard<CONTAINER>::SortedVectorImp_ClearGuard(
                                                          CONTAINER *container)
: d_container_p(container)
{
}

template <class CONTAINER>
inline
SortedVectorImp_ClearGuard<CONTAINER>::~SortedVectorImp_ClearGuard()
{
    if (d_container_p) {
        d_container_p->clear();
    }
}

// MANIPULATORS
template <class CONTAINER>
inline
void SortedVectorImp_ClearGuard<CONTAINER>::release()
{
    d_container_p = 0;
}

                    // ----------------------------------
                    // class SortedVectorImp_EntryPtrLess
                    // ----------------------------------

// CREATORS
template <class ENTRY, class ENTRY_UTIL, class COMPARATOR>
inline
SortedVectorImp_EntryPtrLess<ENTRY, ENTRY_UTIL, COMPARATOR>::
                  SortedVectorImp_EntryPtrLess(const COMPARATOR& comparator)
: d_comparator_p(&comparator)
{
}

// ACCESSORS
template <class ENTRY, class ENTRY_UTIL, class COMPARATOR>
inline
bool SortedVectorImp_EntryPtrLess<ENTRY, ENTRY_UTIL, COMPARATOR>::operator()(
                                                    const ENTRY *lhs,
                                                    const ENTRY *rhs) const
{
    if ((*d_comparator_p)(ENTRY_UTIL::key(*lhs), ENTRY_UTIL::key(*rhs))) {
        return true;                                                  // RETURN
    }
    if ((*d_comparator_p)(ENTRY_UTIL::key(*rhs), ENTRY_UTIL::key(*lhs))) {
        return false;                                                 // RETURN
    }
    return lhs < rhs;
}

                           // ---------------------
                           // class SortedVectorImp
                           // ---------------------

// PRIVATE MANIPULATORS
template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
void SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::growIfFull()
{
    const bsl::size_t capacity = d_data.capacity();

    if (d_data.size() < capacity) {
        return;                                                       // RETURN
    }

    const bsl::size_t maxSize = d_data.max_size();

    if (d_data.size() >= maxSize) {
        bslstl::StdExceptUtil::throwLengthError(
                             "bdlc::SortedVectorImp: size exceeds max_size()");
    }

    bsl::size_t newCapacity = capacity < 4 ? 4 : capacity;
    newCapacity = newCapacity > maxSize / 2 ? maxSize : newCapacity * 2;

    d_data.reserve(newCapacity);
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
typename SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::iterator
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::insertAtIndex(
                                                bsl::size_t              index,
                                                bslmf::MovableRef<ENTRY> entry)
{
    BSLS_ASSERT_SAFE(index <= d_data.size());

    ENTRY& lvalue = entry;

    growIfFull();

    // Shifting bitwise-movable entries cannot throw, and `bsl::vector`
    // leaves its elements unaffected if creating the new element throws, so
    // the sequence need be cleared only for other types.

    ClearGuard guard(&d_data);
    if (bslmf::IsBitwiseMoveable<ENTRY>::value) {
        guard.release();
    }
    const iterator result = d_data.insert(d_data.cbegin() + index,
                                          MoveUtil::move(lvalue));
    guard.release();

    return result;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
template <class INPUT_ITERATOR>
void SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::insertRange(
                                            INPUT_ITERATOR first,
                                            INPUT_ITERATOR last,
                                            bool           inputIsSortedUnique)
{
    ///Implementation Note
    ///-------------------
    // The new entries are first copied (using this object's allocator) into
    // a temporary vector.  Pointers to the new entries are sorted (sorting
    // pointers neither allocates nor creates temporary entries), duplicates
    // and entries already present are discarded, and the surviving entries
    // are merged with the existing entries into newly allocated storage that
    // finally replaces the existing storage.

    if (first == last) {
        return;                                                       // RETURN
    }

    const allocator_type allocator = get_allocator();

    ContainerType newEntries(first, last, allocator);

    if (inputIsSortedUnique) {
        BSLS_ASSERT_SAFE(isSortedUnique(newEntries, d_comparator));

        if (d_data.empty()) {
            d_data.swap(newEntries);
            return;                                                   // RETURN
        }
    }

    bsl::vector<ENTRY *> sorted(allocator);
    sorted.reserve(newEntries.size());
    for (bsl::size_t i = 0; i < newEntries.size(); ++i) {
        sorted.push_back(&newEntries[i]);
    }

    if (!inputIsSortedUnique) {
        bsl::sort(sorted.begin(), sorted.end(), EntryPtrLess(d_comparator));
    }

    // Keep only the first of each group of equivalent new entries (the
    // earliest in the input), and only if not already present.

    bsl::size_t numKept = 0;
    for (bsl::size_t i = 0; i < sorted.size(); ++i) {
        const KEY& key = ENTRY_UTIL::key(*sorted[i]);

        if (0 < numKept &&
            !d_comparator(ENTRY_UTIL::key(*sorted[numKept - 1]), key)) {
            continue;                                               // CONTINUE
        }
        if (contains(key)) {
            continue;                                               // CONTINUE
        }
        sorted[numKept++] = sorted[i];
    }
    sorted.resize(numKept);

    if (0 == numKept) {
        return;                                                       // RETURN
    }

    ContainerType result(allocator);
    result.reserve(d_data.size() + numKept);

    // If existing entries are moved (rather than copied) into `result`, an
    // exception thrown during the merge may leave `d_data` holding
    // moved-from entries, so `d_data` must then be cleared.

    static const bool k_MOVES_EXISTING =
                              bsl::is_nothrow_move_constructible<ENTRY>::value
                          || !bsl::is_copy_constructible<ENTRY>::value;

    ClearGuard guard(&d_data);
    if (!k_MOVES_EXISTING) {
        guard.release();
    }

    bsl::size_t i = 0;
    bsl::size_t j = 0;
    while (i < d_data.size() && j < numKept) {
        if (d_comparator(ENTRY_UTIL::key(*sorted[j]),
                         ENTRY_UTIL::key(d_data[i]))) {
            result.push_back(MoveUtil::move(*sorted[j]));
            ++j;
        }
        else {
            result.push_back(MoveUtil::move_if_noexcept(d_data[i]));
            ++i;
        }
    }
    for (; i < d_data.size(); ++i) {
        result.push_back(MoveUtil::move_if_noexcept(d_data[i]));
    }
    for (; j < numKept; ++j) {
        result.push_back(MoveUtil::move(*sorted[j]));
    }

    d_data.swap(result);
    guard.release();
}

// PRIVATE ACCESSORS
template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
bsl::size_t SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::findPosition(
                                                      bool        *found,
                                                      const KEY&   key,
                                                      bsl::size_t  hint) const
{
    BSLS_ASSERT_SAFE(found);

    if (isInsertPosition(hint, key)) {
        *found = false;
        return hint;                                                  // RETURN
    }

    const bsl::size_t index = lowerBoundIndex(key);

    *found = index < d_data.size()
          && !d_comparator(key, ENTRY_UTIL::key(d_data[index]));

    return index;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
bool SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::isInsertPosition(
                                                 bsl::size_t index,
                                                 const KEY&  key) const
{
    if (index > d_data.size()) {
        return false;                                                 // RETURN
    }
    if (0 < index && !d_comparator(ENTRY_UTIL::key(d_data[index - 1]), key)) {
        return false;                                                 // RETURN
    }
    if (index < d_data.size() &&
        !d_comparator(key, ENTRY_UTIL::key(d_data[index]))) {
        return false;                                                 // RETURN
    }
    return true;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
template <class LOOKUP_KEY>
bsl::size_t
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::lowerBoundIndex(
                                                  const LOOKUP_KEY& key) const
{
    // Two searches are used.  For trivially copyable keys, the range is
    // halved on every step whatever the comparison result, so the compiler
    // can use a conditional move instead of a hard-to-predict branch.  For
    // other keys (e.g., strings), comparing usually reads memory outside the
    // vector, and a branching search, which lets the processor speculatively
    // start the next comparison, is faster (see the `///Performance` section
    // of `bdlc_sortedvectorset`).

    const ENTRY *const data  = d_data.data();
    const ENTRY       *first = data;
    bsl::size_t        count = d_data.size();

    if (k_BRANCHLESS) {
        if (0 == count) {
            return 0;                                                 // RETURN
        }
        while (1 < count) {
            const bsl::size_t half = count / 2;

            first  = d_comparator(ENTRY_UTIL::key(first[half - 1]), key)
                   ? first + half
                   : first;
            count -= half;
        }
        const bsl::size_t step =
                       d_comparator(ENTRY_UTIL::key(*first), key) ? 1 : 0;
        return (first - data) + step;                                 // RETURN
    }

    while (0 < count) {
        const bsl::size_t half = count / 2;

        if (d_comparator(ENTRY_UTIL::key(first[half]), key)) {
            first += half + 1;
            count -= half + 1;
        }
        else {
            count  = half;
        }
    }
    return first - data;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
template <class LOOKUP_KEY>
bsl::size_t
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::upperBoundIndex(
                                                  const LOOKUP_KEY& key) const
{
    // See `lowerBoundIndex`.

    const ENTRY *const data  = d_data.data();
    const ENTRY       *first = data;
    bsl::size_t        count = d_data.size();

    if (k_BRANCHLESS) {
        if (0 == count) {
            return 0;                                                 // RETURN
        }
        while (1 < count) {
            const bsl::size_t half = count / 2;

            first  = d_comparator(key, ENTRY_UTIL::key(first[half - 1]))
                   ? first
                   : first + half;
            count -= half;
        }
        const bsl::size_t step =
                       d_comparator(key, ENTRY_UTIL::key(*first)) ? 0 : 1;
        return (first - data) + step;                                 // RETURN
    }

    while (0 < count) {
        const bsl::size_t half = count / 2;

        if (d_comparator(key, ENTRY_UTIL::key(first[half]))) {
            count  = half;
        }
        else {
            first += half + 1;
            count -= half + 1;
        }
    }
    return first - data;
}

// CLASS METHODS
template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
bool SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::isSortedUnique(
                                           const ContainerType& container,
                                           const COMPARATOR&    comparator)
{
    for (bsl::size_t i = 1; i < container.size(); ++i) {
        if (!comparator(ENTRY_UTIL::key(container[i - 1]),
                        ENTRY_UTIL::key(container[i]))) {
            return false;                                             // RETURN
        }
    }
    return true;
}

// CREATORS
template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
inline
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::SortedVectorImp(
                                              const COMPARATOR&     comparator,
                                              const allocator_type& allocator)
: d_data(allocator)
, d_comparator(comparator)
{
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
inline
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::SortedVectorImp(
                                SortedUniqueTag,
                                bslmf::MovableRef<ContainerType> container,
                                const COMPARATOR&                comparator,
                                const allocator_type&            allocator)
: d_data(MoveUtil::move(MoveUtil::access(container)), allocator)
, d_comparator(comparator)
{
    BSLS_ASSERT_SAFE(isSortedUnique(d_data, d_comparator));
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
inline
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::SortedVectorImp(
                                       const SortedVectorImp& original,
                                       const allocator_type&  allocator)
: d_data(original.d_data, allocator)
, d_comparator(original.d_comparator)
{
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
inline
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::SortedVectorImp(
         bslmf::MovableRef<SortedVectorImp> original) BSLS_KEYWORD_NOEXCEPT
: d_data(MoveUtil::move(MoveUtil::access(original).d_data))
, d_comparator(MoveUtil::access(original).d_comparator)
{
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
inline
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::SortedVectorImp(
                                 bslmf::MovableRef<SortedVectorImp> original,
                                 const allocator_type&              allocator)
: d_data(MoveUtil::move(MoveUtil::access(original).d_data), allocator)
, d_comparator(MoveUtil::access(original).d_comparator)
{
}

// MANIPULATORS
template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>&
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::operator=(
                                                    const SortedVectorImp& rhs)
{
    if (this != &rhs) {
        SortedVectorImp tmp(rhs, get_allocator());
        swap(tmp);
    }
    return *this;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>&
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::operator=(
                                       bslmf::MovableRef<SortedVectorImp> rhs)
{
    SortedVectorImp& lvalue = rhs;

    if (this != &lvalue) {
        SortedVectorImp tmp(MoveUtil::move(lvalue), get_allocator());
        swap(tmp);
    }
    return *this;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
inline
typename SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::iterator
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::begin()
                                                          BSLS_KEYWORD_NOEXCEPT
{
    return d_data.begin();
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
inline
void SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::clear()
                                                          BSLS_KEYWORD_NOEXCEPT
{
    d_data.clear();
}

#if !BSLS_COMPILERFEATURES_SIMULATE_CPP11_FEATURES
template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
template <class... ARGS>
bsl::pair<typename SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::
                                                                     iterator,
          bool>
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::emplace(ARGS&&... args)
{
    bsls::ObjectBuffer<ENTRY> buffer;
    bslma::ConstructionUtil::construct(buffer.address(),
                                       d_data.get_allocator().mechanism(),
                                       BSLS_COMPILERFEATURES_FORWARD(ARGS,
                                                                     args)...);
    bslma::DestructorGuard<ENTRY> guard(buffer.address());

    bool              found;
    const bsl::size_t index = findPosition(&found,
                                           ENTRY_UTIL::key(buffer.object()),
                                           d_data.size());
    if (found) {
        return bsl::pair<iterator, bool>(d_data.begin() + index,
                                         false);                      // RETURN
    }
    return bsl::pair<iterator, bool>(
                       insertAtIndex(index, MoveUtil::move(buffer.object())),
                       true);
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
template <class... ARGS>
typename SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::iterator
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::emplace_hint(
                                                     const_iterator hint,
                                                     ARGS&&...      args)
{
    BSLS_ASSERT_SAFE(d_data.cbegin() <= hint);
    BSLS_ASSERT_SAFE(hint <= d_data.cend());

    bsls::ObjectBuffer<ENTRY> buffer;
    bslma::ConstructionUtil::construct(buffer.address(),
                                       d_data.get_allocator().mechanism(),
                                       BSLS_COMPILERFEATURES_FORWARD(ARGS,
                                                                     args)...);
    bslma::DestructorGuard<ENTRY> guard(buffer.address());

    bool              found;
    const bsl::size_t index = findPosition(&found,
                                           ENTRY_UTIL::key(buffer.object()),
                                           hint - d_data.cbegin());
    if (found) {
        return d_data.begin() + index;                                // RETURN
    }
    return insertAtIndex(index, MoveUtil::move(buffer.object()));
}
#endif

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
inline
typename SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::iterator
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::end()
                                                          BSLS_KEYWORD_NOEXCEPT
{
    return d_data.end();
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
template <class LOOKUP_KEY>
inline
bsl::pair<typename SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::
                                                                     iterator,
          typename SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::
                                                                     iterator>
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::equal_range(
                                                         const LOOKUP_KEY& key)
{
    const bsl::size_t index = lowerBoundIndex(key);
    const iterator    first = d_data.begin() + index;

    if (index < d_data.size() &&
        !d_comparator(key, ENTRY_UTIL::key(d_data[index]))) {
        return bsl::pair<iterator, iterator>(first, first + 1);       // RETURN
    }
    return bsl::pair<iterator, iterator>(first, first);
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
typename SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::iterator
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::erase(
                                                       const_iterator position)
{
    BSLS_ASSERT_SAFE(d_data.cbegin() <= position);
    BSLS_ASSERT_SAFE(position < d_data.cend());

    ClearGuard     guard(&d_data);
    const iterator result = d_data.erase(position);
    guard.release();

    return result;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
typename SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::iterator
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::erase(
                                                          const_iterator first,
                                                          const_iterator last)
{
    BSLS_ASSERT_SAFE(d_data.cbegin() <= first);
    BSLS_ASSERT_SAFE(first <= last);
    BSLS_ASSERT_SAFE(last <= d_data.cend());

    ClearGuard     guard(&d_data);
    const iterator result = d_data.erase(first, last);
    guard.release();

    return result;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
bsl::size_t SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::eraseKey(
                                                                const KEY& key)
{
    const const_iterator it = find(key);

    if (it == d_data.cend()) {
        return 0;                                                     // RETURN
    }
    erase(it);
    return 1;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
typename SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::ContainerType
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::extract()
{
    ContainerType result(MoveUtil::move(d_data));
    d_data.clear();
    return result;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
template <class LOOKUP_KEY>
inline
typename SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::iterator
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::find(
                                                         const LOOKUP_KEY& key)
{
    const bsl::size_t index = lowerBoundIndex(key);

    if (index < d_data.size() &&
        !d_comparator(key, ENTRY_UTIL::key(d_data[index]))) {
        return d_data.begin() + index;                                // RETURN
    }
    return d_data.end();
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
bsl::pair<typename SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::
                                                                     iterator,
          bool>
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::insert(
                                                            const ENTRY& entry)
{
    bool              found;
    const bsl::size_t index = findPosition(&found,
                                           ENTRY_UTIL::key(entry),
                                           d_data.size());
    if (found) {
        return bsl::pair<iterator, bool>(d_data.begin() + index,
                                         false);                      // RETURN
    }
    return bsl::pair<iterator, bool>(insertAt(d_data.cbegin() + index, entry),
                                     true);
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
bsl::pair<typename SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::
                                                                     iterator,
          bool>
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::insert(
                                                bslmf::MovableRef<ENTRY> entry)
{
    ENTRY&            lvalue = entry;
    bool              found;
    const bsl::size_t index = findPosition(&found,
                                           ENTRY_UTIL::key(lvalue),
                                           d_data.size());
    if (found) {
        return bsl::pair<iterator, bool>(d_data.begin() + index,
                                         false);                      // RETURN
    }
    return bsl::pair<iterator, bool>(insertAt(d_data.cbegin() + index,
                                              MoveUtil::move(lvalue)),
                                     true);
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
typename SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::iterator
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::insert(
                                                    const_iterator hint,
                                                    const ENTRY&   entry)
{
    BSLS_ASSERT_SAFE(d_data.cbegin() <= hint);
    BSLS_ASSERT_SAFE(hint <= d_data.cend());

    bool              found;
    const bsl::size_t index = findPosition(&found,
                                           ENTRY_UTIL::key(entry),
                                           hint - d_data.cbegin());
    if (found) {
        return d_data.begin() + index;                                // RETURN
    }
    return insertAt(d_data.cbegin() + index, entry);
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
typename SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::iterator
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::insert(
                                        const_iterator           hint,
                                        bslmf::MovableRef<ENTRY> entry)
{
    BSLS_ASSERT_SAFE(d_data.cbegin() <= hint);
    BSLS_ASSERT_SAFE(hint <= d_data.cend());

    ENTRY&            lvalue = entry;
    bool              found;
    const bsl::size_t index = findPosition(&found,
                                           ENTRY_UTIL::key(lvalue),
                                           hint - d_data.cbegin());
    if (found) {
        return d_data.begin() + index;                                // RETURN
    }
    return insertAt(d_data.cbegin() + index, MoveUtil::move(lvalue));
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
template <class INPUT_ITERATOR>
inline
void SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::insert(
                                                          INPUT_ITERATOR first,
                                                          INPUT_ITERATOR last)
{
    insertRange(first, last, false);
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
template <class INPUT_ITERATOR>
inline
void SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::insert(
                                                          SortedUniqueTag,
                                                          INPUT_ITERATOR first,
                                                          INPUT_ITERATOR last)
{
    insertRange(first, last, true);
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
typename SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::iterator
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::insertAt(
                                                    const_iterator position,
                                                    const ENTRY&   entry)
{
    BSLS_ASSERT_SAFE(d_data.cbegin() <= position);
    BSLS_ASSERT_SAFE(position <= d_data.cend());
    BSLS_ASSERT_SAFE(isInsertPosition(position - d_data.cbegin(),
                                      ENTRY_UTIL::key(entry)));

    // The new entry is created (using the allocator of this object) before
    // this object is modified, so that an exception thrown by the copy
    // leaves this object unchanged.  Note that `entry` cannot refer to an
    // element of this object (its key would be present).

    bsls::ObjectBuffer<ENTRY> buffer;
    bslma::ConstructionUtil::construct(buffer.address(),
                                       d_data.get_allocator().mechanism(),
                                       entry);
    bslma::DestructorGuard<ENTRY> guard(buffer.address());

    return insertAtIndex(position - d_data.cbegin(),
                         MoveUtil::move(buffer.object()));
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
typename SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::iterator
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::insertAt(
                                        const_iterator           position,
                                        bslmf::MovableRef<ENTRY> entry)
{
    ENTRY& lvalue = entry;

    BSLS_ASSERT_SAFE(d_data.cbegin() <= position);
    BSLS_ASSERT_SAFE(position <= d_data.cend());
    BSLS_ASSERT_SAFE(isInsertPosition(position - d_data.cbegin(),
                                      ENTRY_UTIL::key(lvalue)));

    const bsl::size_t index = position - d_data.cbegin();

    if (!bslma::UsesBslmaAllocator<ENTRY>::value) {
        return insertAtIndex(index, MoveUtil::move(lvalue));          // RETURN
    }

    // `entry` may use a different allocator, so it is first moved into a
    // new entry using the allocator of this object: a move between
    // allocators may allocate, and must not happen while entries are being
    // shifted.

    bsls::ObjectBuffer<ENTRY> buffer;
    bslma::ConstructionUtil::construct(buffer.address(),
                                       d_data.get_allocator().mechanism(),
                                       MoveUtil::move(lvalue));
    bslma::DestructorGuard<ENTRY> guard(buffer.address());

    return insertAtIndex(index, MoveUtil::move(buffer.object()));
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
template <class LOOKUP_KEY>
inline
typename SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::iterator
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::lower_bound(
                                                         const LOOKUP_KEY& key)
{
    return d_data.begin() + lowerBoundIndex(key);
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
inline
void SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::replace(
                                    bslmf::MovableRef<ContainerType> container)
{
    ContainerType& lvalue = container;

    BSLS_ASSERT_SAFE(isSortedUnique(lvalue, d_comparator));

    d_data = MoveUtil::move(lvalue);
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
inline
void SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::reserve(
                                                        bsl::size_t numEntries)
{
    d_data.reserve(numEntries);
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
inline
void SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::shrink_to_fit()
{
    d_data.shrink_to_fit();
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
inline
void SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::swap(
                                                        SortedVectorImp& other)
{
    BSLS_ASSERT_SAFE(get_allocator() == other.get_allocator());

    d_data.swap(other.d_data);
    bslalg::SwapUtil::swap(&d_comparator, &other.d_comparator);
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
template <class LOOKUP_KEY>
inline
typename SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::iterator
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::upper_bound(
                                                         const LOOKUP_KEY& key)
{
    return d_data.begin() + upperBoundIndex(key);
}

// ACCESSORS
template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
inline
typename SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::const_iterator
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::begin() const
                                                          BSLS_KEYWORD_NOEXCEPT
{
    return d_data.begin();
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
inline
bsl::size_t SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::capacity()
                                                    const BSLS_KEYWORD_NOEXCEPT
{
    return d_data.capacity();
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
inline
const COMPARATOR&
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::comparator() const
                                                          BSLS_KEYWORD_NOEXCEPT
{
    return d_comparator;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
inline
const typename SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::
                                                                 ContainerType&
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::container() const
                                                          BSLS_KEYWORD_NOEXCEPT
{
    return d_data;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
template <class LOOKUP_KEY>
inline
bool SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::contains(
                                                   const LOOKUP_KEY& key) const
{
    return find(key) != d_data.end();
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
template <class LOOKUP_KEY>
inline
bsl::size_t SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::count(
                                                   const LOOKUP_KEY& key) const
{
    return contains(key) ? 1 : 0;
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
inline
bool SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::empty() const
                                                          BSLS_KEYWORD_NOEXCEPT
{
    return d_data.empty();
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
inline
typename SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::const_iterator
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::end() const
                                                          BSLS_KEYWORD_NOEXCEPT
{
    return d_data.end();
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
template <class LOOKUP_KEY>
inline
bsl::pair<typename SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::
                                                               const_iterator,
          typename SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::
                                                               const_iterator>
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::equal_range(
                                                   const LOOKUP_KEY& key) const
{
    const bsl::size_t    index = lowerBoundIndex(key);
    const const_iterator first = d_data.begin() + index;

    if (index < d_data.size() &&
        !d_comparator(key, ENTRY_UTIL::key(d_data[index]))) {
        return bsl::pair<const_iterator, const_iterator>(first,
                                                         first + 1);  // RETURN
    }
    return bsl::pair<const_iterator, const_iterator>(first, first);
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
template <class LOOKUP_KEY>
inline
typename SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::const_iterator
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::find(
                                                   const LOOKUP_KEY& key) const
{
    const bsl::size_t index = lowerBoundIndex(key);

    if (index < d_data.size() &&
        !d_comparator(key, ENTRY_UTIL::key(d_data[index]))) {
        return d_data.begin() + index;                                // RETURN
    }
    return d_data.end();
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
inline
typename SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::allocator_type
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::get_allocator() const
                                                          BSLS_KEYWORD_NOEXCEPT
{
    return d_data.get_allocator();
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
template <class LOOKUP_KEY>
inline
typename SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::const_iterator
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::lower_bound(
                                                   const LOOKUP_KEY& key) const
{
    return d_data.begin() + lowerBoundIndex(key);
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
inline
bsl::size_t SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::max_size()
                                                    const BSLS_KEYWORD_NOEXCEPT
{
    return d_data.max_size();
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
inline
bsl::size_t SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::size() const
                                                          BSLS_KEYWORD_NOEXCEPT
{
    return d_data.size();
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
template <class LOOKUP_KEY>
inline
typename SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::const_iterator
SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>::upper_bound(
                                                   const LOOKUP_KEY& key) const
{
    return d_data.begin() + upperBoundIndex(key);
}

}  // close package namespace

// FREE OPERATORS
template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
inline
bool bdlc::operator==(
                const SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>& lhs,
                const SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>& rhs)
{
    return lhs.container() == rhs.container();
}

template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
inline
bool bdlc::operator!=(
                const SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>& lhs,
                const SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>& rhs)
{
    return !(lhs == rhs);
}

// FREE FUNCTIONS
template <class KEY, class ENTRY, class ENTRY_UTIL, class COMPARATOR>
void bdlc::swap(SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>& a,
                SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR>& b)
{
    typedef SortedVectorImp<KEY, ENTRY, ENTRY_UTIL, COMPARATOR> Imp;

    if (a.get_allocator() == b.get_allocator()) {
        a.swap(b);
        return;                                                       // RETURN
    }

    Imp futureA(b, a.get_allocator());
    Imp futureB(a, b.get_allocator());

    futureA.swap(a);
    futureB.swap(b);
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
