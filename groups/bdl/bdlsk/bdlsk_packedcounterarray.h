// bdlsk_packedcounterarray.h                                         -*-C++-*-
#ifndef INCLUDED_BDLSK_PACKEDCOUNTERARRAY
#define INCLUDED_BDLSK_PACKEDCOUNTERARRAY

#include <bsls_ident.h>
BSLS_IDENT("$Id: $")

//@PURPOSE: Provide a fixed-size array of saturating counters of any width.
//
//@CLASSES:
//  bdlsk::PackedCounterArray: array of `BITS`-bit unsigned saturating counters
//  bdlsk::PackedCounterArray_Word: (component-private) storage word selector
//
//@SEE_ALSO: bdlsk_countminsketch, bdlsk_hyperloglog, bdlc_packedintarray
//
//@DESCRIPTION: This component defines a value-semantic class template,
// `bdlsk::PackedCounterArray`, holding a fixed number of unsigned counters,
// each `BITS` bits wide (the template parameter `BITS` is in `[1 .. 64]`), so
// that each counter holds a value in `[0 .. maxValue()]`, where
// `maxValue() == 2^BITS - 1`.  The counters are packed into machine words, and
// the operations needed by the counter tables, register arrays, and counting
// filters of the `bdlsk` package are provided as inline, branch-light
// functions: reading and writing a counter, *saturating* addition (a counter
// never wraps around: an addition that would exceed `maxValue()` sets the
// counter to `maxValue()`), *sticky* subtraction (see {Saturation}), raising a
// counter to a value (`raise`, i.e., `counter = max(counter, value)`), halving
// every counter, resetting every counter to 0, and the element-wise saturating
// sum and maximum of two arrays.  The storage words are accessible through
// `data` and `numWords` for bulk operations (e.g., a bitwise OR of two arrays
// of 1-bit counters).
//
///Saturation
///----------
// A counter that reaches `maxValue()` by `add` is *saturated*: its true value
// is no longer known, so `subtract` leaves a saturated counter unchanged
// (decrementing it could make it smaller than the true count, which, e.g.,
// would cause false negatives in a counting Bloom filter).  Only `set`,
// `halveAll`, and `reset` change a saturated counter.  Subtracting more than
// the value of an unsaturated counter is a precondition violation (checked in
// safe builds); in other builds the counter is set to 0 rather than wrapping
// around.
//
// The number of counters is set at construction, and all the memory of an
// array is allocated by its constructor: no other manipulator allocates
// memory, except assignment and the free `swap` function of two arrays having
// different allocators.
//
///Storage
///-------
// If `BITS` is 8, 16, 32, or 64, each counter is stored in its own
// `bsl::uint8_t`, `bsl::uint16_t`, `bsl::uint32_t`, or `bsl::uint64_t`
// (`PackedCounterArray_Word<BITS>::Type`), so access is as fast as for a plain
// array of that type.  Otherwise, `64 / BITS` (rounded down) counters are
// packed into each 64-bit word, and no counter straddles two words; for widths
// that do not divide 64 the high `64 % BITS` bits of each word are unused
// (e.g., for 6-bit counters, 10 counters use 60 of the 64 bits of a word,
// i.e., 6.4 bits per counter).  Hence an array of `n` counters uses
// `ceil(n / k_COUNTERS_PER_WORD) * sizeof(Word)` bytes, which `numBytes`
// returns.  Reading a counter takes one load, one shift, and one mask; the
// index computations divide by constants known at compile time.
//
// Compared with `bdlc::PackedIntArray` (whose element width adapts to the
// values stored, at the price of out-of-line element access), the width of a
// `bdlsk::PackedCounterArray` is fixed at compile time and every operation is
// inline.
//
///Performance
///-----------
// Test case -1 of the test driver times 2^25 random `add(i, 1)` calls, and
// 2^25 random reads, for arrays of 2^14 counters (which fit in the level-1
// and level-2 caches) and 2^24 counters (which do not), compared with a
// `bsl::vector<bsl::uint32_t>` (incremented with a saturation check) and, for
// reads, `bdlc::PackedIntArray<bsl::uint64_t>`.  Built with `g++ -O2` and run
// on an ARM64 (Qualcomm, 12 cores, WSL2) machine, three runs gave (median, in
// nanoseconds per operation; the spread between runs was up to 30% for the
// large arrays):
//
// ```
//                        2^14 counters        2^24 counters
//  type                  add     read         add     read    bytes (2^24)
//  ------------------    -----   -----        -----   -----   ------------
//   4-bit packed         1.3     1.0          5.0     3.0       8 MiB
//   6-bit packed         1.7     1.3          7.3     4.9      12.8 MiB
//   8-bit packed         0.7     0.5          5.6     2.7      16 MiB
//  16-bit packed         0.7     0.5          6.6     3.9      32 MiB
//  32-bit packed         0.6     0.6          6.3     5.1      64 MiB
//  vector<uint32_t>      0.7     0.4          6.6     5.2      64 MiB
//  PackedIntArray        -       3.1          -      15.2      -
// ```
//
// Counters of 8, 16, and 32 bits cost the same as a plain array when the
// array fits in the cache; widths that are not a power of two (e.g., 6) pay
// for a division by a constant (about 1 ns), and 4-bit counters for the
// extraction of a sub-byte field.  When the array does not fit in the cache,
// memory traffic dominates, and narrower counters are as fast as or faster
// than a plain array (reads of 4- and 8-bit counters are about 1.8 times as
// fast as those of 32-bit ones) while using a fraction of the memory.  Every
// width is several times faster than `bdlc::PackedIntArray`, whose element
// access is out of line.  Use `bdlsk::PackedCounterArray` for saturating
// counters whose width is known at compile time; use `bdlc::PackedIntArray`
// when the range of the stored values is not known in advance, and
// `bsl::vector` when the counters need not saturate or be compact.
//
///Attributes
///----------
// The salient attributes of a `bdlsk::PackedCounterArray` are its size (the
// number of counters) and the values of its counters.  The allocator is not
// salient.
//
///Exception Safety
///----------------
// The constructors, the copy- and move-assignment operators, and the free
// `swap` function (when the two arrays have different allocators) allocate
// memory, and provide the strong exception-safety guarantee (the basic
// guarantee for `swap`).  All other operations provide the no-throw guarantee
// (see {`bsldoc_glossary`|Exception Safety}).
//
///Thread Safety
///-------------
// `bdlsk::PackedCounterArray` is *const* *thread-safe*: accessors may be
// invoked concurrently from multiple threads on the same object, but a
// manipulator may not be invoked concurrently with any other method on the
// same object.
//
///Usage
///-----
// This section illustrates intended usage of this component.
//
///Example 1: Counting Small Events Compactly
/// - - - - - - - - - - - - - - - - - - - - -
// Suppose we want to count, for each of one million slots, how many times
// the slot was hit, but only need to distinguish counts up to 15 (e.g., to
// estimate the popularity of cache entries), so 4 bits per slot suffice.
//
// First, we create an array of one million 4-bit counters, all 0:
// ```
// bslma::TestAllocator oa("object");
//
// bdlsk::PackedCounterArray<4> hits(1000000, &oa);
//
// assert(1000000 == hits.size());
// assert(15      == hits.maxValue());
// assert(500000  == hits.numBytes());
// ```
// Then, we record some hits, observing that a counter saturates at 15:
// ```
// assert(1  == hits.add(42, 1));
// assert(11 == hits.add(42, 10));
// assert(15 == hits.add(42, 10));
// assert(15 == hits[42]);
// assert(0  == hits[43]);
// ```
// Next, we raise another counter to at least 7, which has an effect only if
// the counter is smaller:
// ```
// assert(true  == hits.raise(43, 7));
// assert(false == hits.raise(43, 5));
// assert(7     == hits[43]);
// ```
// Then, we subtract 1 from both counters, observing that the saturated
// counter is unchanged, because its true count is unknown:
// ```
// assert(15 == hits.subtract(42, 1));
// assert(6  == hits.subtract(43, 1));
// ```
// Finally, we age all the counts by halving them:
// ```
// hits.halveAll();
// assert(7 == hits[42]);
// assert(3 == hits[43]);
// ```

#include <bdlscm_version.h>

#include <bslalg_swaputil.h>

#include <bslim_printer.h>

#include <bslma_bslallocator.h>
#include <bslma_usesbslmaallocator.h>

#include <bslmf_assert.h>
#include <bslmf_isbitwisemoveable.h>
#include <bslmf_movableref.h>
#include <bslmf_nestedtraitdeclaration.h>

#include <bsls_assert.h>
#include <bsls_keyword.h>
#include <bsls_review.h>

#include <bsl_cstddef.h>
#include <bsl_cstdint.h>
#include <bsl_ostream.h>
#include <bsl_vector.h>

namespace BloombergLP {
namespace bdlsk {

template <int BITS>
class PackedCounterArray;

template <int BITS>
bool operator==(const PackedCounterArray<BITS>& lhs,
                const PackedCounterArray<BITS>& rhs);

                       // ==============================
                       // struct PackedCounterArray_Word
                       // ==============================

/// This component-private metafunction selects the storage word of a
/// `PackedCounterArray<BITS>`: the unsigned integral type having exactly
/// `BITS` bits if `BITS` is 8, 16, or 32, and `bsl::uint64_t` otherwise.
template <int BITS>
struct PackedCounterArray_Word {

    // TYPES
    typedef bsl::uint64_t Type;
};

/// This specialization selects `bsl::uint8_t` for 8-bit counters.
template <>
struct PackedCounterArray_Word<8> {

    // TYPES
    typedef bsl::uint8_t Type;
};

/// This specialization selects `bsl::uint16_t` for 16-bit counters.
template <>
struct PackedCounterArray_Word<16> {

    // TYPES
    typedef bsl::uint16_t Type;
};

/// This specialization selects `bsl::uint32_t` for 32-bit counters.
template <>
struct PackedCounterArray_Word<32> {

    // TYPES
    typedef bsl::uint32_t Type;
};

                          // ========================
                          // class PackedCounterArray
                          // ========================

/// This value-semantic class template implements a fixed-size array of
/// unsigned saturating counters, each the (template parameter) `BITS` bits
/// wide.  See {`bdlsk_packedcounterarray`}.
template <int BITS>
class PackedCounterArray {

    BSLMF_ASSERT(1 <= BITS && BITS <= 64);

    // PRIVATE TYPES
    typedef typename PackedCounterArray_Word<BITS>::Type Word;
    typedef bsl::vector<Word>                            WordArray;
    typedef bslmf::MovableRefUtil                        MoveUtil;

    enum {
        k_WORD_BITS = static_cast<int>(sizeof(Word)) * 8,
        k_PER_WORD  = k_WORD_BITS / BITS
    };

    // DATA
    WordArray   d_words;  // storage; the bits not belonging to one of the
                          // `d_size` counters are always 0

    bsl::size_t d_size;   // number of counters

    // FRIENDS
    friend bool operator==<>(const PackedCounterArray&,
                             const PackedCounterArray&);

    // PRIVATE CLASS METHODS

    /// Return a word having, in the field of each counter, the value
    /// `maxValue() >> 1`.
    static bsl::uint64_t halfMask();

    /// Return the number of words needed to store the specified
    /// `numCounters` counters.
    static bsl::size_t numWordsFor(bsl::size_t numCounters);

    /// Return the bit position, within its word, of the counter at the
    /// specified `index`.
    static int shiftOf(bsl::size_t index);

  public:
    // PUBLIC TYPES
    typedef bsl::allocator<> allocator_type;

    /// The type of the words in which the counters are stored.
    typedef Word word_type;

    enum {
        k_BITS              = BITS,       // width of a counter, in bits
        k_COUNTERS_PER_WORD = k_PER_WORD  // counters per storage word
    };

    // TRAITS
    BSLMF_NESTED_TRAIT_DECLARATION(PackedCounterArray,
                                   bslma::UsesBslmaAllocator);
    BSLMF_NESTED_TRAIT_DECLARATION(PackedCounterArray,
                                   bslmf::IsBitwiseMoveable);

    // CLASS METHODS

    /// Return the largest value a counter can hold, `2^BITS - 1`.
    static bsl::uint64_t maxValue();

    // CREATORS

    /// Create an empty array (having no counters).  Optionally specify an
    /// `allocator` (e.g., the address of a `bslma::Allocator` object) to
    /// supply memory; otherwise, the default allocator is used.
    PackedCounterArray();
    explicit PackedCounterArray(const allocator_type& allocator);

    /// Create an array of the specified `numCounters` counters, all 0.
    /// Optionally specify an `allocator` (e.g., the address of a
    /// `bslma::Allocator` object) to supply memory; otherwise, the default
    /// allocator is used.  Exactly `numBytes()` bytes are allocated (in one
    /// block if `0 < numCounters`).
    explicit PackedCounterArray(
                         bsl::size_t           numCounters,
                         const allocator_type& allocator = allocator_type());

    /// Create an array having the same value as the specified `original`
    /// array.  Optionally specify an `allocator` (e.g., the address of a
    /// `bslma::Allocator` object) to supply memory; otherwise, the default
    /// allocator is used.
    PackedCounterArray(const PackedCounterArray& original,
                       const allocator_type&     allocator = allocator_type());

    /// Create an array having the same value and the same allocator as the
    /// specified `original` array.  `original` is left empty (having no
    /// counters, like a default-constructed array).
    PackedCounterArray(bslmf::MovableRef<PackedCounterArray> original)
                                                         BSLS_KEYWORD_NOEXCEPT;

    /// Create an array having the same value as the specified `original`
    /// array, using the specified `allocator` (e.g., the address of a
    /// `bslma::Allocator` object) to supply memory.  If `original` and the
    /// newly created object have the same allocator, `original` is left
    /// empty and no exception is thrown; otherwise, `original` is unchanged
    /// (and an exception may be thrown).
    PackedCounterArray(bslmf::MovableRef<PackedCounterArray> original,
                       const allocator_type&                 allocator);

    //! ~PackedCounterArray() = default;
        // Destroy this object.

    // MANIPULATORS

    /// Assign to this object the value of the specified `rhs` array, and
    /// return a non-`const` reference to this object.  This operation
    /// provides the strong exception-safety guarantee, and does not allocate
    /// memory if both arrays have the same size.
    PackedCounterArray& operator=(const PackedCounterArray& rhs);

    /// Assign to this object the value of the specified `rhs` array, and
    /// return a non-`const` reference to this object.  The allocators of
    /// this object and `rhs` both remain unchanged.  If `rhs` and this object
    /// have the same allocator, `rhs` is left empty and no exception is
    /// thrown; otherwise, `rhs` is unchanged (and an exception may be
    /// thrown).
    PackedCounterArray& operator=(bslmf::MovableRef<PackedCounterArray> rhs);

    /// Add the specified `delta` to the counter at the specified `index`,
    /// saturating at `maxValue()`, and return the new value of the counter.
    /// The behavior is undefined unless `index < size()`.
    bsl::uint64_t add(bsl::size_t index, bsl::uint64_t delta);

    /// Add to each counter of this array the corresponding counter of the
    /// specified `other` array, saturating at `maxValue()`.  The behavior is
    /// undefined unless `other.size() == size()`.  Note that `other` may be
    /// this object.
    void addAll(const PackedCounterArray& other);

    /// Return the address of the first of the `numWords()` storage words of
    /// this array, or 0 if `0 == numWords()`.  Counter `i` occupies bits
    /// `[s .. s + BITS - 1]` of word `i / k_COUNTERS_PER_WORD`, where
    /// `s == (i % k_COUNTERS_PER_WORD) * BITS`.  The behavior is undefined if
    /// a bit not belonging to a counter (see {Storage}) is set through the
    /// returned address.
    word_type *data();

    /// Divide every counter of this array by 2, rounding down.
    void halveAll();

    /// Set the counter at the specified `index` to the maximum of its value
    /// and the specified `value`.  Return `true` if the counter changed (i.e.,
    /// if it was less than `value`), and `false` otherwise.  The behavior is
    /// undefined unless `index < size()` and `value <= maxValue()`.
    bool raise(bsl::size_t index, bsl::uint64_t value);

    /// Set each counter of this array to the maximum of its value and the
    /// value of the corresponding counter of the specified `other` array.
    /// The behavior is undefined unless `other.size() == size()`.  Note that
    /// `other` may be this object.
    void raiseAll(const PackedCounterArray& other);

    /// Set every counter of this array to 0.  The size is unchanged.
    void reset();

    /// Set the counter at the specified `index` to the specified `value`.
    /// The behavior is undefined unless `index < size()` and
    /// `value <= maxValue()`.
    void set(bsl::size_t index, bsl::uint64_t value);

    /// Subtract the specified `delta` from the counter at the specified
    /// `index`, unless the counter is saturated (i.e., equal to
    /// `maxValue()`), in which case it is unchanged, and return the new value
    /// of the counter.  The behavior is undefined unless `index < size()`,
    /// and `delta <= (*this)[index]` or the counter is saturated.  Note that,
    /// if `(*this)[index] < delta` and the counter is not saturated, the
    /// counter is set to 0 in builds in which the precondition is not
    /// checked.  See {Saturation}.
    bsl::uint64_t subtract(bsl::size_t index, bsl::uint64_t delta);

    /// Efficiently exchange the value of this object with the value of the
    /// specified `other` object.  This method provides the no-throw
    /// exception-safety guarantee.  The behavior is undefined unless this
    /// object was created with the same allocator as `other`.
    void swap(PackedCounterArray& other);

    // ACCESSORS

    /// Return the value of the counter at the specified `index`.  The
    /// behavior is undefined unless `index < size()`.
    bsl::uint64_t operator[](bsl::size_t index) const;

    /// Return the address of the first of the `numWords()` storage words of
    /// this array, or 0 if `0 == numWords()`.  See `data()` for the layout.
    const word_type *data() const;

    /// Return the number of bytes of storage used by the counters of this
    /// array, i.e., `numWords() * sizeof(word_type)`.
    bsl::size_t numBytes() const;

    /// Return the number of storage words of this array, i.e.,
    /// `ceil(size() / k_COUNTERS_PER_WORD)`.
    bsl::size_t numWords() const;

    /// Return the number of counters of this array.
    bsl::size_t size() const;

                                  // Aspects

    /// Return the allocator used by this object to supply memory.
    allocator_type get_allocator() const;

    /// Write the value of this object to the specified output `stream` in a
    /// human-readable format, and return a non-`const` reference to
    /// `stream`.  Optionally specify an initial indentation `level`, whose
    /// absolute value is incremented recursively for nested objects.  If
    /// `level` is specified, optionally specify `spacesPerLevel`, whose
    /// absolute value indicates the number of spaces per indentation level
    /// for this and all of its nested objects.  If `level` is negative,
    /// suppress indentation of the first line.  If `spacesPerLevel` is
    /// negative, format the entire output on one line, suppressing all but
    /// the initial indentation (as governed by `level`).  If `stream` is not
    /// valid on entry, this operation has no effect.  Note that every
    /// counter is printed, and that the format is not fully specified and
    /// can change without notice.
    bsl::ostream& print(bsl::ostream& stream,
                        int           level          = 0,
                        int           spacesPerLevel = 4) const;
};

// FREE OPERATORS

/// Return `true` if the specified `lhs` and `rhs` arrays have the same value,
/// and `false` otherwise.  Two `PackedCounterArray` objects have the same
/// value if they have the same size and their corresponding counters have
/// the same values.
template <int BITS>
bool operator==(const PackedCounterArray<BITS>& lhs,
                const PackedCounterArray<BITS>& rhs);

/// Return `true` if the specified `lhs` and `rhs` arrays do not have the
/// same value, and `false` otherwise.  Two `PackedCounterArray` objects do
/// not have the same value if they differ in size or if any of their
/// corresponding counters have different values.
template <int BITS>
bool operator!=(const PackedCounterArray<BITS>& lhs,
                const PackedCounterArray<BITS>& rhs);

/// Write the value of the specified `array` to the specified output `stream`
/// in a single-line format, and return a non-`const` reference to `stream`.
/// If `stream` is not valid on entry, this operation has no effect.  Note
/// that this human-readable format is not fully specified and can change
/// without notice.
template <int BITS>
bsl::ostream& operator<<(bsl::ostream&                   stream,
                         const PackedCounterArray<BITS>& array);

// FREE FUNCTIONS

/// Exchange the values of the specified `a` and `b` objects.  This function
/// provides the no-throw exception-safety guarantee if the two objects were
/// created with the same allocator and the basic guarantee otherwise.
template <int BITS>
void swap(PackedCounterArray<BITS>& a, PackedCounterArray<BITS>& b);

// ============================================================================
//                             INLINE DEFINITIONS
// ============================================================================

                          // ------------------------
                          // class PackedCounterArray
                          // ------------------------

// PRIVATE CLASS METHODS
template <int BITS>
inline
bsl::uint64_t PackedCounterArray<BITS>::halfMask()
{
    bsl::uint64_t mask = 0;
    for (int i = 0; i < k_PER_WORD; ++i) {
        mask |= (maxValue() >> 1) << (i * BITS);
    }
    return mask;
}

template <int BITS>
inline
bsl::size_t PackedCounterArray<BITS>::numWordsFor(bsl::size_t numCounters)
{
    return numCounters / k_PER_WORD + (0 != numCounters % k_PER_WORD);
}

template <int BITS>
inline
int PackedCounterArray<BITS>::shiftOf(bsl::size_t index)
{
    return static_cast<int>(index % k_PER_WORD) * BITS;
}

// CLASS METHODS
template <int BITS>
inline
bsl::uint64_t PackedCounterArray<BITS>::maxValue()
{
    return ~bsl::uint64_t(0) >> (64 - BITS);
}

// CREATORS
template <int BITS>
inline
PackedCounterArray<BITS>::PackedCounterArray()
: d_words()
, d_size(0)
{
}

template <int BITS>
inline
PackedCounterArray<BITS>::PackedCounterArray(const allocator_type& allocator)
: d_words(allocator)
, d_size(0)
{
}

template <int BITS>
inline
PackedCounterArray<BITS>::PackedCounterArray(
                                         bsl::size_t           numCounters,
                                         const allocator_type& allocator)
: d_words(numWordsFor(numCounters), Word(0), allocator)
, d_size(numCounters)
{
}

template <int BITS>
inline
PackedCounterArray<BITS>::PackedCounterArray(
                                      const PackedCounterArray& original,
                                      const allocator_type&     allocator)
: d_words(original.d_words, allocator)
, d_size(original.d_size)
{
}

template <int BITS>
inline
PackedCounterArray<BITS>::PackedCounterArray(
         bslmf::MovableRef<PackedCounterArray> original) BSLS_KEYWORD_NOEXCEPT
: d_words(MoveUtil::move(MoveUtil::access(original).d_words))
, d_size(MoveUtil::access(original).d_size)
{
    PackedCounterArray& lvalue = original;

    WordArray(lvalue.get_allocator()).swap(lvalue.d_words);
    lvalue.d_size = 0;
}

template <int BITS>
inline
PackedCounterArray<BITS>::PackedCounterArray(
                          bslmf::MovableRef<PackedCounterArray> original,
                          const allocator_type&                 allocator)
: d_words(MoveUtil::move(MoveUtil::access(original).d_words), allocator)
, d_size(MoveUtil::access(original).d_size)
{
    PackedCounterArray& lvalue = original;

    if (lvalue.get_allocator() == allocator) {
        WordArray(allocator).swap(lvalue.d_words);
        lvalue.d_size = 0;
    }
}

// MANIPULATORS
template <int BITS>
PackedCounterArray<BITS>&
PackedCounterArray<BITS>::operator=(const PackedCounterArray& rhs)
{
    if (this != &rhs) {
        if (d_size == rhs.d_size) {
            // No allocation is needed, so no exception can be thrown.

            d_words = rhs.d_words;
        }
        else {
            PackedCounterArray copy(rhs, get_allocator());
            swap(copy);
        }
    }
    return *this;
}

template <int BITS>
PackedCounterArray<BITS>&
PackedCounterArray<BITS>::operator=(
                                  bslmf::MovableRef<PackedCounterArray> rhs)
{
    PackedCounterArray& lvalue = rhs;

    if (this != &lvalue) {
        if (get_allocator() == lvalue.get_allocator()) {
            PackedCounterArray other(MoveUtil::move(lvalue));
            swap(other);
        }
        else {
            PackedCounterArray other(lvalue, get_allocator());
            swap(other);
        }
    }
    return *this;
}

template <int BITS>
inline
bsl::uint64_t PackedCounterArray<BITS>::add(bsl::size_t   index,
                                            bsl::uint64_t delta)
{
    BSLS_ASSERT_SAFE(index < d_size);

    Word&               word    = d_words[index / k_PER_WORD];
    const int           shift   = shiftOf(index);
    const bsl::uint64_t current = (static_cast<bsl::uint64_t>(word) >> shift)
                                & maxValue();
    const bsl::uint64_t result  = delta >= maxValue() - current
                                  ? maxValue()
                                  : current + delta;

    word = static_cast<Word>(
               (static_cast<bsl::uint64_t>(word) & ~(maxValue() << shift))
             | (result << shift));
    return result;
}

template <int BITS>
void PackedCounterArray<BITS>::addAll(const PackedCounterArray& other)
{
    BSLS_ASSERT(other.d_size == d_size);

    for (bsl::size_t i = 0; i < d_size; ++i) {
        add(i, other[i]);
    }
}

template <int BITS>
inline
typename PackedCounterArray<BITS>::word_type *PackedCounterArray<BITS>::data()
{
    return d_words.empty() ? 0 : d_words.data();
}

template <int BITS>
void PackedCounterArray<BITS>::halveAll()
{
    const bsl::uint64_t mask     = halfMask();
    const bsl::size_t   numWords = d_words.size();
    for (bsl::size_t i = 0; i < numWords; ++i) {
        d_words[i] = static_cast<Word>(
                         (static_cast<bsl::uint64_t>(d_words[i]) >> 1) & mask);
    }
}

template <int BITS>
inline
bool PackedCounterArray<BITS>::raise(bsl::size_t index, bsl::uint64_t value)
{
    BSLS_ASSERT_SAFE(index < d_size);
    BSLS_ASSERT_SAFE(value <= maxValue());

    Word&               word    = d_words[index / k_PER_WORD];
    const int           shift   = shiftOf(index);
    const bsl::uint64_t current = (static_cast<bsl::uint64_t>(word) >> shift)
                                & maxValue();
    if (current < value) {
        word = static_cast<Word>(
                   (static_cast<bsl::uint64_t>(word) & ~(maxValue() << shift))
                 | (value << shift));
        return true;                                                  // RETURN
    }
    return false;
}

template <int BITS>
void PackedCounterArray<BITS>::raiseAll(const PackedCounterArray& other)
{
    BSLS_ASSERT(other.d_size == d_size);

    for (bsl::size_t i = 0; i < d_size; ++i) {
        raise(i, other[i]);
    }
}

template <int BITS>
void PackedCounterArray<BITS>::reset()
{
    const bsl::size_t numWords = d_words.size();
    for (bsl::size_t i = 0; i < numWords; ++i) {
        d_words[i] = 0;
    }
}

template <int BITS>
inline
void PackedCounterArray<BITS>::set(bsl::size_t index, bsl::uint64_t value)
{
    BSLS_ASSERT_SAFE(index < d_size);
    BSLS_ASSERT_SAFE(value <= maxValue());

    Word&     word  = d_words[index / k_PER_WORD];
    const int shift = shiftOf(index);

    word = static_cast<Word>(
               (static_cast<bsl::uint64_t>(word) & ~(maxValue() << shift))
             | (value << shift));
}

template <int BITS>
inline
bsl::uint64_t PackedCounterArray<BITS>::subtract(bsl::size_t   index,
                                                 bsl::uint64_t delta)
{
    BSLS_ASSERT_SAFE(index < d_size);

    Word&               word    = d_words[index / k_PER_WORD];
    const int           shift   = shiftOf(index);
    const bsl::uint64_t current = (static_cast<bsl::uint64_t>(word) >> shift)
                                & maxValue();

    BSLS_ASSERT_SAFE(delta <= current || maxValue() == current);

    const bsl::uint64_t result  = maxValue() == current ? current
                                : delta >= current      ? 0
                                :                         current - delta;

    word = static_cast<Word>(
               (static_cast<bsl::uint64_t>(word) & ~(maxValue() << shift))
             | (result << shift));
    return result;
}

template <int BITS>
inline
void PackedCounterArray<BITS>::swap(PackedCounterArray& other)
{
    BSLS_ASSERT(get_allocator() == other.get_allocator());

    d_words.swap(other.d_words);
    bslalg::SwapUtil::swap(&d_size, &other.d_size);
}

// ACCESSORS
template <int BITS>
inline
bsl::uint64_t PackedCounterArray<BITS>::operator[](bsl::size_t index) const
{
    BSLS_ASSERT_SAFE(index < d_size);

    return (static_cast<bsl::uint64_t>(d_words[index / k_PER_WORD])
                                                          >> shiftOf(index))
         & maxValue();
}

template <int BITS>
inline
const typename PackedCounterArray<BITS>::word_type *
PackedCounterArray<BITS>::data() const
{
    return d_words.empty() ? 0 : d_words.data();
}

template <int BITS>
inline
bsl::size_t PackedCounterArray<BITS>::numBytes() const
{
    return d_words.size() * sizeof(Word);
}

template <int BITS>
inline
bsl::size_t PackedCounterArray<BITS>::numWords() const
{
    return d_words.size();
}

template <int BITS>
inline
bsl::size_t PackedCounterArray<BITS>::size() const
{
    return d_size;
}

                                  // Aspects

template <int BITS>
inline
typename PackedCounterArray<BITS>::allocator_type
PackedCounterArray<BITS>::get_allocator() const
{
    return d_words.get_allocator();
}

template <int BITS>
bsl::ostream& PackedCounterArray<BITS>::print(
                                            bsl::ostream& stream,
                                            int           level,
                                            int           spacesPerLevel) const
{
    if (stream.bad()) {
        return stream;                                                // RETURN
    }

    bslim::Printer printer(&stream, level, spacesPerLevel);
    printer.start();
    for (bsl::size_t i = 0; i < d_size; ++i) {
        printer.printValue((*this)[i]);
    }
    printer.end();

    return stream;
}

}  // close package namespace

// FREE OPERATORS
template <int BITS>
inline
bool bdlsk::operator==(const PackedCounterArray<BITS>& lhs,
                       const PackedCounterArray<BITS>& rhs)
{
    return lhs.d_size == rhs.d_size && lhs.d_words == rhs.d_words;
}

template <int BITS>
inline
bool bdlsk::operator!=(const PackedCounterArray<BITS>& lhs,
                       const PackedCounterArray<BITS>& rhs)
{
    return !(lhs == rhs);
}

template <int BITS>
inline
bsl::ostream& bdlsk::operator<<(bsl::ostream&                   stream,
                                const PackedCounterArray<BITS>& array)
{
    return array.print(stream, 0, -1);
}

// FREE FUNCTIONS
template <int BITS>
void bdlsk::swap(PackedCounterArray<BITS>& a, PackedCounterArray<BITS>& b)
{
    if (a.get_allocator() == b.get_allocator()) {
        a.swap(b);
        return;                                                       // RETURN
    }

    PackedCounterArray<BITS> futureA(b, a.get_allocator());
    PackedCounterArray<BITS> futureB(a, b.get_allocator());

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
