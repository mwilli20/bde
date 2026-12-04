// bdlc_indexset.h                                                    -*-C++-*-
#ifndef INCLUDED_BDLC_INDEXSET
#define INCLUDED_BDLC_INDEXSET

#include <bsls_ident.h>
BSLS_IDENT("$Id: $")

//@PURPOSE: Provide an insertion-ordered hash set with positional access.
//
//@CLASSES:
//   bdlc::IndexSet: insertion-ordered hash set with positional access
//
//@SEE_ALSO: bdlc_indexmap, bdlc_flathashset
//
//@DESCRIPTION: This component defines a single class template,
// `bdlc::IndexSet`, that implements a hash set whose elements are kept in a
// dense, contiguous sequence in *insertion order*, and that supports access to
// elements by their position (index) in that sequence as well as by value.
// The semantics follow those of `IndexSet` in the Rust `indexmap` crate.
//
// Elements are stored in a contiguous array, so iteration is a linear scan in
// insertion order, and the element at a given position is accessed in
// constant time (`nth`, or `begin()[index]`).  A separate open-addressed hash
// table stores, for each element, its position in the array, so lookup by
// value (`find`, `contains`, `getIndexOf`) takes constant time on average.
//
// An instantiation of `bdlc::IndexSet` is an allocator-aware, value-semantic
// type whose salient attributes are its size and the *sequence* of elements
// it contains, in order.  Two sets holding the same elements in a different
// order do *not* have the same value.  (Note that this differs from the Rust
// `indexmap` crate, whose equality comparison ignores order; since order is
// observable through positional access, it is salient here.)  The hash and
// equality functors and the allocator are not salient attributes.  When
// comparing two `bdlc::IndexSet` objects for equality, the elements are
// compared using `operator==` on `KEY`.
//
// A set holds at most 2^32 - 1 (4,294,967,295) elements, because its hash
// table stores element positions as 32-bit integers.  Inserting an element
// into a full set, or calling `reserve` with a larger number, throws
// `bsl::length_error`.
//
///Removing Elements
///-----------------
// Two kinds of removal are provided:
//
// * `swapRemove` (and `swapRemoveIndex`) removes an element in constant time
//   by moving the *last* element of the set into the position of the removed
//   element.  This changes the position of the last element.
// * `shiftRemove` (and `shiftRemoveIndex`) removes an element and shifts all
//   following elements down by one position, preserving their relative
//   order.  This takes time linear in the size of the set.
//
// The standard `erase` methods behave like `shiftRemove`, so that the order of
// the elements is never changed silently; note that they therefore take
// linear time.
//
///Requirements on `KEY`, `HASH`, and `EQUAL`
///------------------------------------------
// The template parameter type `KEY` must be copy or move constructible.  `KEY`
// must provide `operator<` to use `sort`.  The template parameter types
// `HASH` and `EQUAL` must be default and copy constructible function objects.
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
// that increases the size of the set beyond `capacity()`, and `reserve` and
// `reset`, invalidates all iterators, pointers, and references.  An operation
// that removes or reorders elements invalidates iterators, pointers, and
// references to the removed elements and to all elements whose position
// changes (for `shiftRemove` and `erase`, all elements after the first
// removed element; for `swapRemove`, the last element; for `swapIndices`, the
// two swapped elements; for `sort` and `sortBy`, all elements).
//
///Exception Safety
///----------------
// A `bdlc::IndexSet` is exception neutral.  Insertion methods, `reserve`, and
// copy assignment provide the strong exception guarantee.  Methods that
// relocate elements (`erase`, `shiftRemove`, `swapRemove`, `swapIndices`,
// `sort`, and `sortBy`) do not throw if the move constructor of `KEY` does
// not throw, which is the case when `KEY` is bitwise movable, except that
// `sort` and `sortBy` allocate a temporary array of `size()` positions and
// leave the set unchanged if that allocation fails; otherwise they provide
// the basic guarantee (see {`bsldoc_glossary`|Basic Guarantee}): if a move
// constructor throws, the elements following the position being filled are
// removed.
//
///Interface Differences with `bsl::unordered_set`
///-----------------------------------------------
// `bdlc::IndexSet` has no bucket interface and no hint-taking insertion
// methods.  Its iterators are random-access (raw pointers to `const KEY`),
// and iteration follows insertion order.  The `emplace` method and
// heterogeneous (transparent) lookup are not provided.  Allocator use follows
// the `bsl::allocator` model (see `bslma_bslallocator`), and the allocator is
// never propagated on assignment or swap.
//
///Performance
///-----------
// `bdlc::IndexSet` is meant for sets that need insertion order or access by
// position as well as lookup by value.  Iteration is a scan of a contiguous
// array, insertion and `swapRemove` are several times faster than in
// `bsl::unordered_set`, and the set uses less memory.  The price is one more
// indirection on lookup (index table, then element array), so a
// *successful* lookup in a large set is slower than in `bsl::unordered_set`,
// notably with keys, such as long strings, that must be dereferenced to
// compare.  When only lookup matters, prefer `bdlc::FlatHashSet` or
// `bsl::unordered_set`.
//
// The test driver's case -1 measures the set against `bsl::unordered_set`
// and `bdlc::LinkedHashSet`, with `bsls::Types::Uint64` and 20-character
// `bsl::string` keys, using random keys and lookups at random.  On an ARM64
// machine (Qualcomm, 12 cores, Linux under WSL2, gcc 13.3 with `-O2`) the
// results, in nanoseconds per operation, were:
// ```
//                           Uint64 keys            string keys
// n = 100,000             Index unordered Linked  Index unordered Linked
// ----------------------  ----- --------- ------  ----- --------- ------
// insert                     24       155     56     53       223     87
// find hit                  7.0       9.5    7.8     60        48     61
// find miss                  20        16     13     38        48     42
// nth (random position)     0.8         -      -    1.3         -      -
// iterate, per element     0.50       7.8    1.9   0.61       9.1    2.3
// erase (swapRemove)         37       123     54     60       156     82
// bytes per element          28        46     51     80        86     91
//
// n = 1,000,000           Index unordered Linked  Index unordered Linked
// ----------------------  ----- --------- ------  ----- --------- ------
// insert                     49       239    138    149       381    348
// find hit                   29        27     32    202       141    188
// find miss                  11        34     30     31       120    129
// nth (random position)     1.9         -      -    5.9         -      -
// iterate, per element     0.43        59    1.5   0.90        85    2.0
// erase (swapRemove)         60       232    104    116       446    173
// bytes per element          27        42     48     69        82     88
// ```
// (For `bsl::unordered_set` and `bdlc::LinkedHashSet`, "erase" is `erase`,
// and "nth" is a lookup by position.)
//
///Usage
///-----
// In this section we show intended use of this component.
//
///Example 1: Maintaining a List of Recently Opened Files
/// - - - - - - - - - - - - - - - - - - - - - - - - - - -
// Suppose an editor keeps a list of the files a user has opened, without
// duplicates, in the order in which they were first opened, and must be able
// to display the list by position.
//
// First, we define the type of the list, and create an object:
// ```
// typedef bdlc::IndexSet<bsl::string> FileList;
//
// bslma::TestAllocator oa("object", veryVeryVeryVerbose);
//
// FileList files(&oa);
// ```
// Then, we record each opened file.  Opening a file a second time does not
// change the list:
// ```
// assert(true  == files.insert("main.cpp").second);
// assert(true  == files.insert("util.h").second);
// assert(true  == files.insert("util.cpp").second);
// assert(false == files.insert("main.cpp").second);
// assert(true  == files.insert("README").second);
//
// assert(4 == files.size());
// ```
// Next, we observe that the files can be accessed by position, and that the
// position of a file can be found from its name:
// ```
// assert("main.cpp" == *files.nth(0));
// assert("util.cpp" == *files.nth(2));
// assert(1          == files.getIndexOf("util.h"));
// assert(4          == files.getIndexOf("missing.h"));  // `size()`
// ```
// Then, the user closes "util.h", and we remove it while keeping the order of
// the remaining files:
// ```
// assert(1          == files.shiftRemove("util.h"));
// assert("util.cpp" == *files.nth(1));
// assert("README"   == files.back());
// ```
// Finally, we sort the list by name for display:
// ```
// files.sort();
//
// assert("README"   == *files.nth(0));
// assert("main.cpp" == *files.nth(1));
// assert("util.cpp" == *files.nth(2));
//
// if (verbose) {
//     files.print(bsl::cout, 0, -1) << bsl::endl;
// }
// ```

#include <bdlscm_version.h>

#include <bdlc_indexmap_table.h>

#include <bslalg_hasstliterators.h>

#include <bslh_fibonaccibadhashwrapper.h>

#include <bslim_printer.h>

#include <bslma_bslallocator.h>
#include <bslma_constructionutil.h>
#include <bslma_destructorproctor.h>
#include <bslma_usesbslmaallocator.h>

#include <bslmf_movableref.h>
#include <bslmf_nestedtraitdeclaration.h>

#include <bsls_assert.h>
#include <bsls_compilerfeatures.h>
#include <bsls_objectbuffer.h>

#include <bslstl_equalto.h>
#include <bslstl_hash.h>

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
          class HASH  = bslh::FibonacciBadHashWrapper<bsl::hash<KEY> >,
          class EQUAL = bsl::equal_to<KEY> >
class IndexSet;

template <class KEY, class HASH, class EQUAL>
bool operator==(const IndexSet<KEY, HASH, EQUAL>& lhs,
                const IndexSet<KEY, HASH, EQUAL>& rhs);

template <class KEY, class HASH, class EQUAL>
bool operator!=(const IndexSet<KEY, HASH, EQUAL>& lhs,
                const IndexSet<KEY, HASH, EQUAL>& rhs);

template <class KEY, class HASH, class EQUAL>
void swap(IndexSet<KEY, HASH, EQUAL>& a, IndexSet<KEY, HASH, EQUAL>& b);

                         // =========================
                         // struct IndexSet_EntryUtil
                         // =========================

/// This utility provides the method used by `IndexMap_Table` to extract the
/// key from an entry of type `KEY` (which is, identically, the entry).
template <class KEY>
struct IndexSet_EntryUtil {

    // CLASS METHODS

    /// Return the specified `entry`.
    static const KEY& key(const KEY& entry);
};

                               // ==============
                               // class IndexSet
                               // ==============

/// This class template implements a value-semantic container holding a
/// sequence, in insertion order, of unique values of (template parameter)
/// type `KEY`.  The (template parameter) type `HASH` is a functor providing
/// the hash value of a `KEY`, and the (template parameter) type `EQUAL` is a
/// functor providing the equality function for two `KEY` values.  See
/// {Requirements on `KEY`, `HASH`, and `EQUAL`}.
template <class KEY, class HASH, class EQUAL>
class IndexSet {

  public:
    // PUBLIC TYPES
    typedef KEY                  key_type;
    typedef KEY                  value_type;
    typedef bsl::size_t          size_type;
    typedef bsl::ptrdiff_t       difference_type;
    typedef HASH                 hasher;
    typedef EQUAL                key_equal;
    typedef bsl::allocator<char> allocator_type;
    typedef const value_type&    reference;
    typedef const value_type&    const_reference;
    typedef const value_type*    pointer;
    typedef const value_type*    const_pointer;
    typedef const value_type*    iterator;
    typedef const value_type*    const_iterator;

  private:
    // PRIVATE TYPES

    /// This is the underlying implementation class.
    typedef IndexMap_Table<KEY,
                           KEY,
                           IndexSet_EntryUtil<KEY>,
                           HASH,
                           EQUAL> ImplType;

    // DATA
    ImplType d_impl;  // underlying insertion-ordered hash table

    // FRIENDS
    friend bool operator==<>(const IndexSet&, const IndexSet&);
    friend bool operator!=<>(const IndexSet&, const IndexSet&);

  public:
    // TRAITS
    BSLMF_NESTED_TRAIT_DECLARATION(IndexSet, bslma::UsesBslmaAllocator);
    BSLMF_NESTED_TRAIT_DECLARATION(IndexSet, bslalg::HasStlIterators);

    // CREATORS

    /// Create an empty `IndexSet` object.  Optionally specify a `capacity`
    /// indicating the minimum number of elements the set can hold without
    /// allocating.  If `capacity` is not supplied or is 0, no memory is
    /// allocated.  Optionally specify a `hash` functor used to generate the
    /// hash values of elements; if `hash` is not supplied, a
    /// default-constructed `HASH` is used.  Optionally specify an equality
    /// functor `equal` used to determine whether two elements are
    /// equivalent; if `equal` is not supplied, a default-constructed `EQUAL`
    /// is used.  Optionally specify an `allocator` used to supply memory;
    /// otherwise, the default allocator is used.
    IndexSet();
    explicit IndexSet(const allocator_type& allocator);
    explicit IndexSet(bsl::size_t           capacity,
                      const allocator_type& allocator = allocator_type());
    IndexSet(bsl::size_t           capacity,
             const HASH&           hash,
             const allocator_type& allocator = allocator_type());
    IndexSet(bsl::size_t           capacity,
             const HASH&           hash,
             const EQUAL&          equal,
             const allocator_type& allocator = allocator_type());

    /// Create an `IndexSet` object initialized by inserting, in order, the
    /// values from the input iterator range specified by `first` through
    /// `last` (including `first`, excluding `last`).  Optionally specify a
    /// `capacity`, `hash`, `equal`, and `allocator` having the same meaning
    /// as for the constructors above.  The behavior is undefined unless
    /// `first` and `last` refer to a sequence of valid values where `first`
    /// is at a position at or before `last`.  Note that if a member of the
    /// input sequence is equivalent to an earlier member, the later member
    /// is not inserted.
    template <class INPUT_ITERATOR>
    IndexSet(INPUT_ITERATOR        first,
             INPUT_ITERATOR        last,
             const allocator_type& allocator = allocator_type());
    template <class INPUT_ITERATOR>
    IndexSet(INPUT_ITERATOR        first,
             INPUT_ITERATOR        last,
             bsl::size_t           capacity,
             const allocator_type& allocator = allocator_type());
    template <class INPUT_ITERATOR>
    IndexSet(INPUT_ITERATOR        first,
             INPUT_ITERATOR        last,
             bsl::size_t           capacity,
             const HASH&           hash,
             const allocator_type& allocator = allocator_type());
    template <class INPUT_ITERATOR>
    IndexSet(INPUT_ITERATOR        first,
             INPUT_ITERATOR        last,
             bsl::size_t           capacity,
             const HASH&           hash,
             const EQUAL&          equal,
             const allocator_type& allocator = allocator_type());

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
    /// Create an `IndexSet` object initialized by inserting, in order, the
    /// specified `values`.  Optionally specify a `capacity`, `hash`,
    /// `equal`, and `allocator` having the same meaning as for the
    /// constructors above.  Note that if a member of `values` is equivalent
    /// to an earlier member, the later member is not inserted.
    IndexSet(bsl::initializer_list<KEY> values,
             const allocator_type&      allocator = allocator_type());
    IndexSet(bsl::initializer_list<KEY> values,
             bsl::size_t                capacity,
             const allocator_type&      allocator = allocator_type());
    IndexSet(bsl::initializer_list<KEY> values,
             bsl::size_t                capacity,
             const HASH&                hash,
             const allocator_type&      allocator = allocator_type());
    IndexSet(bsl::initializer_list<KEY> values,
             bsl::size_t                capacity,
             const HASH&                hash,
             const EQUAL&               equal,
             const allocator_type&      allocator = allocator_type());
#endif

    /// Create an `IndexSet` object having the same value, hasher, and
    /// equality comparator as the specified `original`.  Optionally specify
    /// an `allocator` used to supply memory; otherwise, the default
    /// allocator is used.
    IndexSet(const IndexSet&       original,
             const allocator_type& allocator = allocator_type());

    /// Create an `IndexSet` object having the same value, hasher, equality
    /// comparator, and allocator as the specified `original`.  The contents
    /// of `original` are moved (in constant time) to the new object,
    /// `original` is left empty, and no exception is thrown.
    IndexSet(bslmf::MovableRef<IndexSet> original);

    /// Create an `IndexSet` object having the same value, hasher, and
    /// equality comparator as the specified `original`, using the specified
    /// `allocator` to supply memory.  If `allocator` equals the allocator of
    /// `original`, the contents of `original` are moved (in constant time)
    /// to the new object, and no exception is thrown; otherwise, each
    /// element of `original` is move-inserted into the new object.  In
    /// either case, `original` is left empty.  If an exception is thrown,
    /// `original` is left empty.
    IndexSet(bslmf::MovableRef<IndexSet> original,
             const allocator_type&       allocator);

    /// Destroy this object and each of its elements.
    ~IndexSet();

    // MANIPULATORS

    /// Assign to this object the value, hasher, and equality comparator of
    /// the specified `rhs`, and return a reference providing modifiable
    /// access to this object.  This method provides the strong exception
    /// guarantee.
    IndexSet& operator=(const IndexSet& rhs);

    /// Assign to this object the value, hasher, and equality comparator of
    /// the specified `rhs`, and return a reference providing modifiable
    /// access to this object.  If this object and `rhs` use the same
    /// allocator, the contents of `rhs` are moved (in constant time);
    /// otherwise, each element of `rhs` is move-inserted into this object.
    /// In either case, `rhs` is left empty.  If an exception is thrown, this
    /// object is unchanged and `rhs` is left empty.
    IndexSet& operator=(bslmf::MovableRef<IndexSet> rhs);

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
    /// Assign to this object the value resulting from clearing this set and
    /// then inserting, in order, the specified `values`, and return a
    /// reference providing modifiable access to this object.
    IndexSet& operator=(bsl::initializer_list<KEY> values);
#endif

    /// Remove all elements from this set, retaining allocated memory.
    void clear();

    /// Remove the element equivalent to the specified `key`, if any,
    /// shifting the following elements down to preserve their order, and
    /// return the number of elements removed (0 or 1).  This method is
    /// equivalent to `shiftRemove(key)` and takes time linear in `size()`.
    bsl::size_t erase(const KEY& key);

    /// Remove the element at the specified `position`, shifting the
    /// following elements down to preserve their order, and return an
    /// iterator referring to the element that follows the removed element
    /// (i.e., an iterator at the same position).  The behavior is undefined
    /// unless `position` refers to an element of this set.
    const_iterator erase(const_iterator position);

    /// Remove the elements in the range specified by `[first .. last)`,
    /// shifting the following elements down to preserve their order, and
    /// return an iterator at the position of `first`.  The behavior is
    /// undefined unless `[first .. last)` is a valid range of elements of
    /// this set.
    const_iterator erase(const_iterator first, const_iterator last);

    /// Append the specified `value` to this set if an equivalent element is
    /// not already present; otherwise, this method has no effect.  Return a
    /// pair whose `first` member is an iterator referring to the element
    /// equivalent to `value`, and whose `second` member is `true` if
    /// `value` was inserted and `false` otherwise.
    bsl::pair<const_iterator, bool> insert(const KEY& value);

    /// Append the specified `value` to this set, by moving it, if an
    /// equivalent element is not already present; otherwise, this method
    /// has no effect.  Return a pair whose `first` member is an iterator
    /// referring to the element equivalent to `value`, and whose `second`
    /// member is `true` if `value` was inserted and `false` otherwise.
    bsl::pair<const_iterator, bool> insert(bslmf::MovableRef<KEY> value);

    /// Append, in order, each value in the input iterator range specified
    /// by `first` through `last` for which an equivalent element is not
    /// already present.  The behavior is undefined unless `first` and
    /// `last` refer to a sequence of valid values where `first` is at a
    /// position at or before `last`.
    template <class INPUT_ITERATOR>
    void insert(INPUT_ITERATOR first, INPUT_ITERATOR last);

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
    /// Append, in order, each value in the specified `values` for which an
    /// equivalent element is not already present.
    void insert(bsl::initializer_list<KEY> values);
#endif

    /// Remove the last element of this set.  The behavior is undefined
    /// unless `!empty()`.
    void pop_back();

    /// Ensure that this set can hold at least the specified `numEntries`
    /// elements without allocating.  This method invalidates all iterators
    /// if it allocates.  Throw `bsl::length_error` if `numEntries` exceeds
    /// the maximum size, 2^32 - 1.
    void reserve(bsl::size_t numEntries);

    /// Remove all elements from this set and release all memory, returning
    /// the set to the default-constructed state (but retaining its hasher,
    /// equality comparator, and allocator).
    void reset();

    /// Remove the element equivalent to the specified `key`, if any,
    /// shifting the following elements down to preserve their order, and
    /// return the number of elements removed (0 or 1).  This method takes
    /// time linear in `size()`.
    bsl::size_t shiftRemove(const KEY& key);

    /// Remove the element at the specified `index`, shifting the following
    /// elements down to preserve their order.  The behavior is undefined
    /// unless `index < size()`.
    void shiftRemoveIndex(bsl::size_t index);

    /// Sort the elements of this set using `operator<` on `KEY`.
    void sort();

    /// Stably sort the elements of this set using the specified
    /// `comparator`, which must provide a strict weak ordering on `KEY`
    /// objects via the expression `comparator(const KEY&, const KEY&)`.
    template <class COMPARATOR>
    void sortBy(COMPARATOR comparator);

    /// Exchange the elements at the specified positions `i` and `j`.  The
    /// behavior is undefined unless `i < size()` and `j < size()`.
    void swapIndices(bsl::size_t i, bsl::size_t j);

    /// Remove the element equivalent to the specified `key`, if any, by
    /// moving the last element into its position, and return the number of
    /// elements removed (0 or 1).  This method takes constant time but
    /// changes the position of the last element.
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
    void swap(IndexSet& other);

    // ACCESSORS

    /// Return a reference providing non-modifiable access to the last
    /// element of this set.  The behavior is undefined unless `!empty()`.
    const KEY& back() const;

    /// Return an iterator referring to the first element of this set, or
    /// `end()` if this set is empty.
    const_iterator begin() const;

    /// Return the number of elements this set can hold without allocating,
    /// assuming that no elements are removed.
    bsl::size_t capacity() const;

    /// Return an iterator referring to the first element of this set, or
    /// `cend()` if this set is empty.
    const_iterator cbegin() const;

    /// Return the past-the-end iterator of this set.
    const_iterator cend() const;

    /// Return `true` if this set contains an element equivalent to the
    /// specified `key`, and `false` otherwise.
    bool contains(const KEY& key) const;

    /// Return the number of elements equivalent to the specified `key` (0
    /// or 1).
    bsl::size_t count(const KEY& key) const;

    /// Return `true` if this set has no elements, and `false` otherwise.
    bool empty() const;

    /// Return the past-the-end iterator of this set.
    const_iterator end() const;

    /// Return an iterator referring to the element equivalent to the
    /// specified `key`, or `end()` if there is no such element.
    const_iterator find(const KEY& key) const;

    /// Return a reference providing non-modifiable access to the first
    /// element of this set.  The behavior is undefined unless `!empty()`.
    const KEY& front() const;

    /// Return the position of the element equivalent to the specified
    /// `key`, or `size()` if there is no such element.  Note that
    /// `getIndexOf(key) == find(key) - begin()`.
    bsl::size_t getIndexOf(const KEY& key) const;

    /// Return (a copy of) the hasher of this set.
    HASH hash_function() const;

    /// Return (a copy of) the key-equality functor of this set.
    EQUAL key_eq() const;

    /// Return an iterator referring to the element at the specified
    /// `index`.  The behavior is undefined unless `index < size()`.
    const_iterator nth(bsl::size_t index) const;

    /// Return the number of elements in this set.
    bsl::size_t size() const;

                             // Aspects

    /// Return the allocator used by this set to supply memory.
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
/// value, and `false` otherwise.  Two `IndexSet` objects have the same value
/// if they have the same size and the elements at each position compare
/// equal.  Note that the order of the elements is salient.
template <class KEY, class HASH, class EQUAL>
bool operator==(const IndexSet<KEY, HASH, EQUAL>& lhs,
                const IndexSet<KEY, HASH, EQUAL>& rhs);

/// Return `true` if the specified `lhs` and `rhs` objects do not have the
/// same value, and `false` otherwise.  Two `IndexSet` objects do not have
/// the same value if they have different sizes or the elements at some
/// position do not compare equal.
template <class KEY, class HASH, class EQUAL>
bool operator!=(const IndexSet<KEY, HASH, EQUAL>& lhs,
                const IndexSet<KEY, HASH, EQUAL>& rhs);

/// Write the value of the specified `set` to the specified output `stream`
/// in a single-line format, and return a reference providing modifiable
/// access to `stream`.  If `stream` is not valid on entry, this operation
/// has no effect.  Note that this human-readable format is not fully
/// specified and can change without notice.
template <class KEY, class HASH, class EQUAL>
bsl::ostream& operator<<(bsl::ostream&                     stream,
                         const IndexSet<KEY, HASH, EQUAL>& set);

// FREE FUNCTIONS

/// Exchange the value, hasher, and equality comparator of the specified `a`
/// and `b` objects.  This function provides the no-throw exception-safety
/// guarantee if the two objects use the same allocator, and the strong
/// guarantee otherwise.
template <class KEY, class HASH, class EQUAL>
void swap(IndexSet<KEY, HASH, EQUAL>& a, IndexSet<KEY, HASH, EQUAL>& b);

// ============================================================================
//                             INLINE DEFINITIONS
// ============================================================================

                         // -------------------------
                         // struct IndexSet_EntryUtil
                         // -------------------------

// CLASS METHODS
template <class KEY>
inline
const KEY& IndexSet_EntryUtil<KEY>::key(const KEY& entry)
{
    return entry;
}

                               // --------------
                               // class IndexSet
                               // --------------

// CREATORS
template <class KEY, class HASH, class EQUAL>
inline
IndexSet<KEY, HASH, EQUAL>::IndexSet()
: d_impl(0, HASH(), EQUAL())
{
}

template <class KEY, class HASH, class EQUAL>
inline
IndexSet<KEY, HASH, EQUAL>::IndexSet(const allocator_type& allocator)
: d_impl(0, HASH(), EQUAL(), allocator)
{
}

template <class KEY, class HASH, class EQUAL>
inline
IndexSet<KEY, HASH, EQUAL>::IndexSet(bsl::size_t           capacity,
                                     const allocator_type& allocator)
: d_impl(capacity, HASH(), EQUAL(), allocator)
{
}

template <class KEY, class HASH, class EQUAL>
inline
IndexSet<KEY, HASH, EQUAL>::IndexSet(bsl::size_t           capacity,
                                     const HASH&           hash,
                                     const allocator_type& allocator)
: d_impl(capacity, hash, EQUAL(), allocator)
{
}

template <class KEY, class HASH, class EQUAL>
inline
IndexSet<KEY, HASH, EQUAL>::IndexSet(bsl::size_t           capacity,
                                     const HASH&           hash,
                                     const EQUAL&          equal,
                                     const allocator_type& allocator)
: d_impl(capacity, hash, equal, allocator)
{
}

template <class KEY, class HASH, class EQUAL>
template <class INPUT_ITERATOR>
inline
IndexSet<KEY, HASH, EQUAL>::IndexSet(INPUT_ITERATOR        first,
                                     INPUT_ITERATOR        last,
                                     const allocator_type& allocator)
: d_impl(0, HASH(), EQUAL(), allocator)
{
    insert(first, last);
}

template <class KEY, class HASH, class EQUAL>
template <class INPUT_ITERATOR>
inline
IndexSet<KEY, HASH, EQUAL>::IndexSet(INPUT_ITERATOR        first,
                                     INPUT_ITERATOR        last,
                                     bsl::size_t           capacity,
                                     const allocator_type& allocator)
: d_impl(capacity, HASH(), EQUAL(), allocator)
{
    insert(first, last);
}

template <class KEY, class HASH, class EQUAL>
template <class INPUT_ITERATOR>
inline
IndexSet<KEY, HASH, EQUAL>::IndexSet(INPUT_ITERATOR        first,
                                     INPUT_ITERATOR        last,
                                     bsl::size_t           capacity,
                                     const HASH&           hash,
                                     const allocator_type& allocator)
: d_impl(capacity, hash, EQUAL(), allocator)
{
    insert(first, last);
}

template <class KEY, class HASH, class EQUAL>
template <class INPUT_ITERATOR>
inline
IndexSet<KEY, HASH, EQUAL>::IndexSet(INPUT_ITERATOR        first,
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
template <class KEY, class HASH, class EQUAL>
inline
IndexSet<KEY, HASH, EQUAL>::IndexSet(
                                    bsl::initializer_list<KEY> values,
                                    const allocator_type&      allocator)
: d_impl(0, HASH(), EQUAL(), allocator)
{
    insert(values.begin(), values.end());
}

template <class KEY, class HASH, class EQUAL>
inline
IndexSet<KEY, HASH, EQUAL>::IndexSet(
                                    bsl::initializer_list<KEY> values,
                                    bsl::size_t                capacity,
                                    const allocator_type&      allocator)
: d_impl(capacity, HASH(), EQUAL(), allocator)
{
    insert(values.begin(), values.end());
}

template <class KEY, class HASH, class EQUAL>
inline
IndexSet<KEY, HASH, EQUAL>::IndexSet(
                                    bsl::initializer_list<KEY> values,
                                    bsl::size_t                capacity,
                                    const HASH&                hash,
                                    const allocator_type&      allocator)
: d_impl(capacity, hash, EQUAL(), allocator)
{
    insert(values.begin(), values.end());
}

template <class KEY, class HASH, class EQUAL>
inline
IndexSet<KEY, HASH, EQUAL>::IndexSet(
                                    bsl::initializer_list<KEY> values,
                                    bsl::size_t                capacity,
                                    const HASH&                hash,
                                    const EQUAL&               equal,
                                    const allocator_type&      allocator)
: d_impl(capacity, hash, equal, allocator)
{
    insert(values.begin(), values.end());
}
#endif

template <class KEY, class HASH, class EQUAL>
inline
IndexSet<KEY, HASH, EQUAL>::IndexSet(const IndexSet&       original,
                                     const allocator_type& allocator)
: d_impl(original.d_impl, allocator)
{
}

template <class KEY, class HASH, class EQUAL>
inline
IndexSet<KEY, HASH, EQUAL>::IndexSet(bslmf::MovableRef<IndexSet> original)
: d_impl(bslmf::MovableRefUtil::move(
                               bslmf::MovableRefUtil::access(original).d_impl))
{
}

template <class KEY, class HASH, class EQUAL>
inline
IndexSet<KEY, HASH, EQUAL>::IndexSet(bslmf::MovableRef<IndexSet> original,
                                     const allocator_type&       allocator)
: d_impl(bslmf::MovableRefUtil::move(
                               bslmf::MovableRefUtil::access(original).d_impl),
         allocator)
{
}

template <class KEY, class HASH, class EQUAL>
inline
IndexSet<KEY, HASH, EQUAL>::~IndexSet()
{
}

// MANIPULATORS
template <class KEY, class HASH, class EQUAL>
inline
IndexSet<KEY, HASH, EQUAL>&
IndexSet<KEY, HASH, EQUAL>::operator=(const IndexSet& rhs)
{
    d_impl = rhs.d_impl;
    return *this;
}

template <class KEY, class HASH, class EQUAL>
inline
IndexSet<KEY, HASH, EQUAL>&
IndexSet<KEY, HASH, EQUAL>::operator=(bslmf::MovableRef<IndexSet> rhs)
{
    IndexSet& lvalue = rhs;

    d_impl = bslmf::MovableRefUtil::move(lvalue.d_impl);
    return *this;
}

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
template <class KEY, class HASH, class EQUAL>
inline
IndexSet<KEY, HASH, EQUAL>&
IndexSet<KEY, HASH, EQUAL>::operator=(bsl::initializer_list<KEY> values)
{
    IndexSet tmp(values,
                 0,
                 d_impl.hash_function(),
                 d_impl.key_eq(),
                 d_impl.get_allocator());
    this->swap(tmp);
    return *this;
}
#endif

template <class KEY, class HASH, class EQUAL>
inline
void IndexSet<KEY, HASH, EQUAL>::clear()
{
    d_impl.clear();
}

template <class KEY, class HASH, class EQUAL>
inline
bsl::size_t IndexSet<KEY, HASH, EQUAL>::erase(const KEY& key)
{
    return shiftRemove(key);
}

template <class KEY, class HASH, class EQUAL>
inline
typename IndexSet<KEY, HASH, EQUAL>::const_iterator
IndexSet<KEY, HASH, EQUAL>::erase(const_iterator position)
{
    BSLS_ASSERT_SAFE(cbegin() <= position);
    BSLS_ASSERT_SAFE(position <  cend());

    const bsl::size_t index = position - cbegin();

    d_impl.shiftRemove(index, index + 1);
    return begin() + index;
}

template <class KEY, class HASH, class EQUAL>
inline
typename IndexSet<KEY, HASH, EQUAL>::const_iterator
IndexSet<KEY, HASH, EQUAL>::erase(const_iterator first, const_iterator last)
{
    BSLS_ASSERT_SAFE(cbegin() <= first);
    BSLS_ASSERT_SAFE(first    <= last);
    BSLS_ASSERT_SAFE(last     <= cend());

    const bsl::size_t index = first - cbegin();

    d_impl.shiftRemove(index, last - cbegin());
    return begin() + index;
}

template <class KEY, class HASH, class EQUAL>
bsl::pair<typename IndexSet<KEY, HASH, EQUAL>::const_iterator, bool>
IndexSet<KEY, HASH, EQUAL>::insert(const KEY& value)
{
    const bsl::size_t hashValue = d_impl.hashOf(value);
    const bsl::size_t index     = d_impl.findIndex(value, hashValue);

    if (index != d_impl.size()) {
        return bsl::pair<const_iterator, bool>(begin() + index,
                                               false);                // RETURN
    }

    bsls::ObjectBuffer<KEY> entry;
    bslma::ConstructionUtil::construct(entry.address(),
                                       get_allocator(),
                                       value);
    bslma::DestructorProctor<KEY> proctor(entry.address());

    d_impl.insertNew(entry.address(), hashValue);
    proctor.release();

    return bsl::pair<const_iterator, bool>(end() - 1, true);
}

template <class KEY, class HASH, class EQUAL>
bsl::pair<typename IndexSet<KEY, HASH, EQUAL>::const_iterator, bool>
IndexSet<KEY, HASH, EQUAL>::insert(bslmf::MovableRef<KEY> value)
{
    KEY&              lvalue    = value;
    const bsl::size_t hashValue = d_impl.hashOf(lvalue);
    const bsl::size_t index     = d_impl.findIndex(lvalue, hashValue);

    if (index != d_impl.size()) {
        return bsl::pair<const_iterator, bool>(begin() + index,
                                               false);                // RETURN
    }

    bsls::ObjectBuffer<KEY> entry;
    bslma::ConstructionUtil::construct(entry.address(),
                                       get_allocator(),
                                       bslmf::MovableRefUtil::move(lvalue));
    bslma::DestructorProctor<KEY> proctor(entry.address());

    d_impl.insertNew(entry.address(), hashValue);
    proctor.release();

    return bsl::pair<const_iterator, bool>(end() - 1, true);
}

template <class KEY, class HASH, class EQUAL>
template <class INPUT_ITERATOR>
void IndexSet<KEY, HASH, EQUAL>::insert(INPUT_ITERATOR first,
                                        INPUT_ITERATOR last)
{
    for (; first != last; ++first) {
        insert(*first);
    }
}

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
template <class KEY, class HASH, class EQUAL>
inline
void IndexSet<KEY, HASH, EQUAL>::insert(bsl::initializer_list<KEY> values)
{
    insert(values.begin(), values.end());
}
#endif

template <class KEY, class HASH, class EQUAL>
inline
void IndexSet<KEY, HASH, EQUAL>::pop_back()
{
    BSLS_ASSERT_SAFE(!empty());

    d_impl.truncate(d_impl.size() - 1);
}

template <class KEY, class HASH, class EQUAL>
inline
void IndexSet<KEY, HASH, EQUAL>::reserve(bsl::size_t numEntries)
{
    d_impl.reserve(numEntries);
}

template <class KEY, class HASH, class EQUAL>
inline
void IndexSet<KEY, HASH, EQUAL>::reset()
{
    d_impl.reset();
}

template <class KEY, class HASH, class EQUAL>
inline
bsl::size_t IndexSet<KEY, HASH, EQUAL>::shiftRemove(const KEY& key)
{
    const bsl::size_t index = d_impl.findIndex(key);

    if (index == d_impl.size()) {
        return 0;                                                     // RETURN
    }
    d_impl.shiftRemove(index, index + 1);
    return 1;
}

template <class KEY, class HASH, class EQUAL>
inline
void IndexSet<KEY, HASH, EQUAL>::shiftRemoveIndex(bsl::size_t index)
{
    BSLS_ASSERT_SAFE(index < size());

    d_impl.shiftRemove(index, index + 1);
}

template <class KEY, class HASH, class EQUAL>
inline
void IndexSet<KEY, HASH, EQUAL>::sort()
{
    d_impl.sortByKey();
}

template <class KEY, class HASH, class EQUAL>
template <class COMPARATOR>
inline
void IndexSet<KEY, HASH, EQUAL>::sortBy(COMPARATOR comparator)
{
    d_impl.sortBy(comparator);
}

template <class KEY, class HASH, class EQUAL>
inline
void IndexSet<KEY, HASH, EQUAL>::swapIndices(bsl::size_t i, bsl::size_t j)
{
    BSLS_ASSERT_SAFE(i < size());
    BSLS_ASSERT_SAFE(j < size());

    d_impl.swapIndices(i, j);
}

template <class KEY, class HASH, class EQUAL>
inline
bsl::size_t IndexSet<KEY, HASH, EQUAL>::swapRemove(const KEY& key)
{
    const bsl::size_t index = d_impl.findIndex(key);

    if (index == d_impl.size()) {
        return 0;                                                     // RETURN
    }
    d_impl.swapRemove(index);
    return 1;
}

template <class KEY, class HASH, class EQUAL>
inline
void IndexSet<KEY, HASH, EQUAL>::swapRemoveIndex(bsl::size_t index)
{
    BSLS_ASSERT_SAFE(index < size());

    d_impl.swapRemove(index);
}

template <class KEY, class HASH, class EQUAL>
inline
void IndexSet<KEY, HASH, EQUAL>::truncate(bsl::size_t newSize)
{
    d_impl.truncate(newSize);
}

                             // Aspects

template <class KEY, class HASH, class EQUAL>
inline
void IndexSet<KEY, HASH, EQUAL>::swap(IndexSet& other)
{
    BSLS_ASSERT_SAFE(get_allocator() == other.get_allocator());

    d_impl.swap(other.d_impl);
}

// ACCESSORS
template <class KEY, class HASH, class EQUAL>
inline
const KEY& IndexSet<KEY, HASH, EQUAL>::back() const
{
    BSLS_ASSERT_SAFE(!empty());

    return d_impl.end()[-1];
}

template <class KEY, class HASH, class EQUAL>
inline
typename IndexSet<KEY, HASH, EQUAL>::const_iterator
IndexSet<KEY, HASH, EQUAL>::begin() const
{
    return d_impl.begin();
}

template <class KEY, class HASH, class EQUAL>
inline
bsl::size_t IndexSet<KEY, HASH, EQUAL>::capacity() const
{
    return d_impl.capacity();
}

template <class KEY, class HASH, class EQUAL>
inline
typename IndexSet<KEY, HASH, EQUAL>::const_iterator
IndexSet<KEY, HASH, EQUAL>::cbegin() const
{
    return d_impl.begin();
}

template <class KEY, class HASH, class EQUAL>
inline
typename IndexSet<KEY, HASH, EQUAL>::const_iterator
IndexSet<KEY, HASH, EQUAL>::cend() const
{
    return d_impl.end();
}

template <class KEY, class HASH, class EQUAL>
inline
bool IndexSet<KEY, HASH, EQUAL>::contains(const KEY& key) const
{
    return d_impl.findIndex(key) != d_impl.size();
}

template <class KEY, class HASH, class EQUAL>
inline
bsl::size_t IndexSet<KEY, HASH, EQUAL>::count(const KEY& key) const
{
    return contains(key) ? 1 : 0;
}

template <class KEY, class HASH, class EQUAL>
inline
bool IndexSet<KEY, HASH, EQUAL>::empty() const
{
    return 0 == d_impl.size();
}

template <class KEY, class HASH, class EQUAL>
inline
typename IndexSet<KEY, HASH, EQUAL>::const_iterator
IndexSet<KEY, HASH, EQUAL>::end() const
{
    return d_impl.end();
}

template <class KEY, class HASH, class EQUAL>
inline
typename IndexSet<KEY, HASH, EQUAL>::const_iterator
IndexSet<KEY, HASH, EQUAL>::find(const KEY& key) const
{
    return begin() + d_impl.findIndex(key);
}

template <class KEY, class HASH, class EQUAL>
inline
const KEY& IndexSet<KEY, HASH, EQUAL>::front() const
{
    BSLS_ASSERT_SAFE(!empty());

    return *d_impl.begin();
}

template <class KEY, class HASH, class EQUAL>
inline
bsl::size_t IndexSet<KEY, HASH, EQUAL>::getIndexOf(const KEY& key) const
{
    return d_impl.findIndex(key);
}

template <class KEY, class HASH, class EQUAL>
inline
HASH IndexSet<KEY, HASH, EQUAL>::hash_function() const
{
    return d_impl.hash_function();
}

template <class KEY, class HASH, class EQUAL>
inline
EQUAL IndexSet<KEY, HASH, EQUAL>::key_eq() const
{
    return d_impl.key_eq();
}

template <class KEY, class HASH, class EQUAL>
inline
typename IndexSet<KEY, HASH, EQUAL>::const_iterator
IndexSet<KEY, HASH, EQUAL>::nth(bsl::size_t index) const
{
    BSLS_ASSERT_SAFE(index < size());

    return begin() + index;
}

template <class KEY, class HASH, class EQUAL>
inline
bsl::size_t IndexSet<KEY, HASH, EQUAL>::size() const
{
    return d_impl.size();
}

                             // Aspects

template <class KEY, class HASH, class EQUAL>
inline
typename IndexSet<KEY, HASH, EQUAL>::allocator_type
IndexSet<KEY, HASH, EQUAL>::get_allocator() const
{
    return d_impl.get_allocator();
}

template <class KEY, class HASH, class EQUAL>
bsl::ostream& IndexSet<KEY, HASH, EQUAL>::print(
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
template <class KEY, class HASH, class EQUAL>
inline
bool bdlc::operator==(const IndexSet<KEY, HASH, EQUAL>& lhs,
                      const IndexSet<KEY, HASH, EQUAL>& rhs)
{
    return lhs.size() == rhs.size()
        && bsl::equal(lhs.begin(), lhs.end(), rhs.begin());
}

template <class KEY, class HASH, class EQUAL>
inline
bool bdlc::operator!=(const IndexSet<KEY, HASH, EQUAL>& lhs,
                      const IndexSet<KEY, HASH, EQUAL>& rhs)
{
    return !(lhs == rhs);
}

template <class KEY, class HASH, class EQUAL>
inline
bsl::ostream& bdlc::operator<<(bsl::ostream&                     stream,
                               const IndexSet<KEY, HASH, EQUAL>& set)
{
    return set.print(stream, 0, -1);
}

// FREE FUNCTIONS
template <class KEY, class HASH, class EQUAL>
void bdlc::swap(IndexSet<KEY, HASH, EQUAL>& a, IndexSet<KEY, HASH, EQUAL>& b)
{
    if (a.get_allocator() == b.get_allocator()) {
        a.swap(b);
        return;                                                       // RETURN
    }

    IndexSet<KEY, HASH, EQUAL> futureA(b, a.get_allocator());
    IndexSet<KEY, HASH, EQUAL> futureB(a, b.get_allocator());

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
