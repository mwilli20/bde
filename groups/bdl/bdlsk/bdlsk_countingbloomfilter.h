// bdlsk_countingbloomfilter.h                                        -*-C++-*-
#ifndef INCLUDED_BDLSK_COUNTINGBLOOMFILTER
#define INCLUDED_BDLSK_COUNTINGBLOOMFILTER

#include <bsls_ident.h>
BSLS_IDENT("$Id: $")

//@PURPOSE: Provide a probabilistic set-membership filter supporting removal.
//
//@CLASSES:
//  bdlsk::CountingBloomFilter: Bloom filter of small counters with removal
//
//@SEE_ALSO: bdlsk_bloomfilter, bdlsk_bloomfilterutil, bdlsk_hashutil
//
//@DESCRIPTION: This component defines a class template,
// `bdlsk::CountingBloomFilter`, that implements a counting Bloom filter: a
// space-efficient, probabilistic representation of a multiset of keys of the
// (template parameter) type `KEY`, supporting insertion, removal, and
// approximate membership queries.  A counting Bloom filter replaces each bit
// of a Bloom filter (see `bdlsk_bloomfilter`) with a small counter: inserting
// a key increments the `k` counters of the key, removing a key decrements
// them, and a key is reported as possibly present if and only if all `k` of
// its counters are non-zero.  As for a Bloom filter, a query for a key that
// was inserted (and not removed) always reports the key as possibly present,
// whereas a query for any other key reports it as possibly present with a
// small probability, the *false-positive rate*.
//
// Each counter has `BITS` bits (a template parameter in `[2 .. 32]`, 4 by
// default), and the counters are stored in a `bdlsk::PackedCounterArray`, so
// a counting filter uses `BITS` times the memory of a Bloom filter having the
// same false-positive rate (see {Counter Width}).
//
// See: L. Fan, P. Cao, J. Almeida, A. Z. Broder, "Summary Cache: A Scalable
// Wide-Area Web Cache Sharing Protocol", IEEE/ACM Transactions on Networking
// 8(3), 2000.
//
///Attributes
///----------
// The salient attributes of a `bdlsk::CountingBloomFilter` are:
//
// * `numCounters`: the number, `m`, of counters of the filter.
// * `numHashes`: the number, `k`, of hash functions (counters per key).
// * `seed`: the 64-bit seed of the hash functions.
// * The values of the counters (i.e., the result of `counterValue` for each
//   index in `[0 .. numCounters() - 1]`).
//
// The allocator of a filter is *not* a salient attribute.  The width of the
// counters, `BITS`, is part of the type.
//
///Counter Width
///-------------
// The width of the counters is the (template parameter) `BITS`, rather than
// a run-time option, so that the position of a counter in its storage word
// is computed with divisions by constants known at compile time.  Four bits
// suffice for almost all uses (see {Saturation}); wider counters are useful
// only if keys are inserted many times each (e.g., a multiset in which a key
// can occur more than 15 times) and saturated counters are not acceptable.
//
// Unlike `bdlsk::BloomFilter`, a counting filter has no blocked (one cache
// line per key) layout: a 512-bit block holds only 128 4-bit counters, which
// behaves like a blocked Bloom filter having 128-bit blocks.  At the same
// memory as a standard filter sized for 1% (0.1%), the theoretical
// false-positive rate of such a filter is 1.6% (0.39%), against 1.16%
// (0.16%) for 512-bit blocks, and the uneven load of the blocks makes
// saturated counters more likely.
//
///Saturation
///----------
// A counter that reaches `maxCounterValue()` (`2^BITS - 1`, e.g., 15 for
// 4-bit counters) is
// *saturated*: it is no longer incremented by `insert` and, because its true
// count is unknown, it is never decremented by `erase`.  Hence saturation can
// never cause a false negative; its only cost is that the counter (and so a
// small part of the filter) can no longer be cleared by removals.  Fan et al.
// showed that, when the number of hash functions is chosen optimally, the
// probability that any 4-bit counter of a filter having `m` counters
// saturates is at most `1.37e-15 * m`.  `numSaturatedCounters` reports the
// number of saturated counters.
//
///Removing Keys
///-------------
// `erase` must be called only for a key that was inserted (and not yet
// removed as many times as it was inserted).  `erase` detects, and ignores,
// a key that is definitely absent (one of whose counters is 0), but it cannot
// distinguish a key that was inserted from a *false positive*; removing a
// false positive decrements counters belonging to other keys, which can
// cause later false negatives for those keys.
//
///False-Positive Rate and Choosing Parameters
///-------------------------------------------
// The false-positive rate of a counting Bloom filter having `m` counters and
// `k` hash functions, holding `n` distinct keys, is that of a Bloom filter
// having `m` bits and `k` hash functions holding the same keys:
// ```
// p = (1 - exp(-k n / m))^k
// ```
// so the parameters can be chosen with the functions of
// `bdlsk::BloomFilterUtil` (using the number of counters as the number of
// bits).  See {`bdlsk_bloomfilterutil`|Bloom Filter Mathematics}.
//
///Hashing
///-------
// A `bdlsk::CountingBloomFilter` hashes keys exactly as `bdlsk::BloomFilter`
// does (see {`bdlsk_bloomfilter`|Hashing}): one 64-bit hash value is computed
// per key by the (template parameter) `HASH_ALGORITHM`, seeded by the `seed`
// of the filter, through `hashAppend`, and the `k` counter positions are
// derived from it by Kirsch-Mitzenmacher double hashing.
//
// See: A. Kirsch, M. Mitzenmacher, "Less Hashing, Same Performance: Building
// a Better Bloom Filter", Proceedings of the 14th Annual European Symposium
// on Algorithms (ESA 2006).
//
///Filters Having Zero Counters
///----------------------------
// A filter may have zero counters; such a filter is produced by the default
// constructor and is the state of a filter after it has been the source of a
// move operation.  A filter having zero counters reports every key as
// possibly present, and inserting or erasing a key has no effect.
//
///BDEX Streaming
///--------------
// `bdlsk::CountingBloomFilter` supports BDEX streaming (see the `bslx`
// package).  Version 1 of the format is, in order: the number of counters
// (`Uint64`), the number of hash functions (`Int32`), the width of the
// counters, `BITS` (`Int8`), the seed (`Uint64`), and the counters, packed
// into `ceil(numCounters / (64 / BITS))` 64-bit words (`Uint64` each): counter
// `i` is bits `[s .. s + BITS - 1]` of word `i / (64 / BITS)`, where
// `s == (i % (64 / BITS)) * BITS`, and all other bits are 0.  (The format does
// not depend on how a `bdlsk::PackedCounterArray` stores the counters.)
// `bdexStreamIn` invalidates the stream, and leaves the filter unchanged, if
// the data are incomplete or describe an invalid filter: fewer than one hash
// function, a different counter width, a number of counters that is not
// representable, or a bit set that does not belong to a counter.  The memory
// allocated while reading is bounded by the size of the data actually present
// in the stream.
//
// As for `bdlsk::BloomFilter` (see {`bdlsk_bloomfilter`|BDEX Streaming}), the
// streamed data contain the seed but not the hashing algorithm: use a stable
// algorithm (e.g., `bslh::SipHashAlgorithm`) for filters that are stored or
// sent between processes built separately.
//
///Exception Safety
///----------------
// Only the constructors, the copy- and move-assignment operators,
// `bdexStreamIn`, and the free `swap` function (when the two filters have
// different allocators) allocate memory.  The constructors, assignment
// operators, and `bdexStreamIn` provide the strong exception-safety
// guarantee, the free `swap` function provides the basic guarantee when the
// two filters have different allocators, and all other operations provide
// the no-throw guarantee (see {`bsldoc_glossary`|Exception Safety}), unless
// `hashAppend` or `HASH_ALGORITHM` throws.
//
///Thread Safety
///-------------
// `bdlsk::CountingBloomFilter` is *const* *thread-safe*: accessors may be
// invoked concurrently from multiple threads on the same object, but a
// manipulator may not be invoked concurrently with any other method on the
// same object.
//
///Performance
///-----------
// The following were measured with the case -1 benchmark of the test driver
// (built with `-O2`, without safe mode) on an ARM64 (Qualcomm, 12 cores)
// machine running Linux under WSL2, for 1,000,000 keys that are either 64-bit
// integers or 26-character strings, using 4-bit counters (times in
// nanoseconds per operation, the median of three runs, between which times
// varied by up to 40%; "bytes/key" is the memory in use divided by the number
// of keys; "FPR" is the measured false-positive rate on 1,000,000 absent
// keys):
// ```
//  key     container        k  insert  hit  miss  erase  bytes/key  FPR
//  ------  ---------------  --  ------  ---  ----  -----  ---------  -------
//  uint64  Counting p=10%    3      36   23    33     38       2.40  0.101
//  uint64  Counting p=1%     7      40   19    43     61       4.79  0.0101
//  uint64  Counting p=0.1%  10      52   28    44     84       7.19  0.00097
//  uint64  FlatHashSet       -      47   16     8     18      18.9   0
//  uint64  unordered_set     -     224   25    28    246      41.8   0
//  string  Counting p=10%    3      58   44    50     90       2.40  0.101
//  string  Counting p=1%     7      73   48    57    129       4.79  0.0101
//  string  Counting p=0.1%  10     115   64    67    157       7.19  0.00103
//  string  FlatHashSet       -     802  512    54    816     130     0
//  string  unordered_set     -     854  616   382   1116     109     0
// ```
// A counting Bloom filter uses `BITS` (by default 4) times the
// memory of a `bdlsk::BloomFilter` having the same false-positive rate, and
// is somewhat slower; use it only if keys must be removed.  For integer keys
// it is still 2.5 to 8 times smaller than `bdlc::FlatHashSet`, which is
// faster for queries and removals and gives exact answers; for string keys it
// is 15 to 45 times smaller, and (because it neither copies nor compares
// keys) also faster to build, to query for present keys, and to remove keys
// from.  Prefer `bdlc::FlatHashSet` when exact answers are needed or
// memory is not the constraint.
//
///Usage
///-----
// This section illustrates intended usage of this component.
//
///Example 1: Tracking a Changing Set of Active Sessions
///- - - - - - - - - - - - - - - - - - - - - - - - - - -
// Suppose a front-end server must quickly reject requests that do not belong
// to an active session, where sessions are opened and closed continually, and
// the authoritative set of sessions is held by a (slow) remote service.  A
// counting Bloom filter of the active session identifiers lets the server
// reject most invalid requests locally, and, unlike a plain Bloom filter, it
// can forget closed sessions.
//
// First, we create a filter sized for 1000 concurrent sessions and a 1%
// false-positive rate:
// ```
// const bsl::size_t maxSessions = 1000;
// const bsl::size_t numCounters = bdlsk::BloomFilterUtil::optimalNumBits(
//                                                               maxSessions,
//                                                               0.01);
// const int         numHashes   = bdlsk::BloomFilterUtil::optimalNumHashes(
//                                                               numCounters,
//                                                               maxSessions);
//
// bslma::TestAllocator oa("object");
//
// bdlsk::CountingBloomFilter<bsl::uint64_t> sessions(numCounters,
//                                                    numHashes,
//                                                    &oa);
// ```
// Then, we open sessions 0 through 999:
// ```
// for (bsl::uint64_t id = 0; id < 1000; ++id) {
//     sessions.insert(id);
// }
// assert(sessions.mayContain(42));
// ```
// Next, we close the even-numbered sessions:
// ```
// for (bsl::uint64_t id = 0; id < 1000; id += 2) {
//     sessions.erase(id);
// }
// ```
// Now, we observe that every open (odd-numbered) session is still reported
// as possibly present, and that most closed sessions are reported as absent:
// ```
// int numClosedReported = 0;
// for (bsl::uint64_t id = 0; id < 1000; ++id) {
//     if (id % 2) {
//         assert(sessions.mayContain(id));
//     }
//     else if (sessions.mayContain(id)) {
//         ++numClosedReported;
//     }
// }
// assert(numClosedReported < 25);
// ```
// Finally, we close the remaining sessions and observe that the filter is
// empty again:
// ```
// for (bsl::uint64_t id = 1; id < 1000; id += 2) {
//     sessions.erase(id);
// }
// assert(0 == sessions.numNonzeroCounters());
// assert(!sessions.mayContain(42));
// ```

#include <bdlscm_version.h>

#include <bdlsk_bloomfilterutil.h>
#include <bdlsk_hashutil.h>
#include <bdlsk_packedcounterarray.h>
#include <bdlsk_seededhasher.h>

#include <bslalg_swaputil.h>

#include <bslh_defaultseededhashalgorithm.h>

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
#include <bsls_types.h>

#include <bsl_cstddef.h>
#include <bsl_cstdint.h>
#include <bsl_limits.h>
#include <bsl_ostream.h>
#include <bsl_vector.h>

namespace BloombergLP {
namespace bdlsk {

template <class KEY, int BITS, class HASH_ALGORITHM>
class CountingBloomFilter;

template <class KEY, int BITS, class HASH_ALGORITHM>
bool operator==(const CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>& lhs,
                const CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>& rhs);

                         // =========================
                         // class CountingBloomFilter
                         // =========================

/// This value-semantic class template implements a counting Bloom filter of
/// keys of the (template parameter) type `KEY`, having counters of the
/// (template parameter) `BITS` bits, hashed by the (template parameter)
/// `HASH_ALGORITHM` (which must meet the requirements of a seeded `bslh`
/// hashing algorithm; see `bslh_seededhash`).  A `hashAppend` overload
/// accepting `HASH_ALGORITHM` must be available for `KEY`.  See
/// {`bdlsk_countingbloomfilter`}.
template <class KEY,
          int   BITS           = 4,
          class HASH_ALGORITHM = bslh::DefaultSeededHashAlgorithm>
class CountingBloomFilter {

    BSLMF_ASSERT(2 <= BITS && BITS <= 32);

    // PRIVATE TYPES
    typedef PackedCounterArray<BITS>      Counters;
    typedef SeededHasher<HASH_ALGORITHM>  Hasher;
    typedef bslmf::MovableRefUtil         MoveUtil;

    enum {
        k_BITS_PER_WORD   = 64,          // bits per streamed word

        k_PER_STREAM_WORD = 64 / BITS,   // counters per streamed word

        k_STREAM_CHUNK    = 256          // words per BDEX array operation
    };

    // DATA
    Counters d_counters;   // counters of the filter

    int      d_numHashes;  // number of hash functions (counters per key)

    Hasher   d_hasher;     // seeded hash functor

    // FRIENDS
    friend bool operator==<>(const CountingBloomFilter&,
                             const CountingBloomFilter&);

    // PRIVATE CLASS METHODS

    /// Return the number of 64-bit words holding the specified
    /// `numCounters` counters in the BDEX format (see {BDEX Streaming}).
    static bsl::size_t numStreamWords(bsl::uint64_t numCounters);

  public:
    // PUBLIC TYPES
    typedef KEY              key_type;
    typedef bsl::allocator<> allocator_type;

    // PUBLIC CONSTANTS
    enum {
        k_BITS_PER_COUNTER = BITS  // width of each counter, in bits
    };

    // TRAITS
    BSLMF_NESTED_TRAIT_DECLARATION(CountingBloomFilter,
                                   bslma::UsesBslmaAllocator);
    BSLMF_NESTED_TRAIT_DECLARATION(CountingBloomFilter,
                                   bslmf::IsBitwiseMoveable);

    // CLASS METHODS

    /// Return the value at which a counter of this type of filter
    /// saturates, i.e., `2^BITS - 1`.
    static bsl::uint64_t maxCounterValue();

                                // Aspects

    /// Return the maximum valid BDEX format version, as indicated by the
    /// specified `versionSelector`, to be passed to the `bdexStreamOut`
    /// method.  Note that it is highly recommended that `versionSelector`
    /// be formatted as "YYYYMMDD", a date representation.  Also note that
    /// `versionSelector` should be a *compile*-time-chosen value that
    /// selects a format version supported by both externalizer and
    /// unexternalizer.  See the `bslx` package-level documentation for more
    /// information on BDEX streaming of value-semantic types and
    /// containers.
    static int maxSupportedBdexVersion(int versionSelector);

    // CREATORS

    /// Create a filter having zero counters, one hash function, and a seed
    /// of 0.  Optionally specify an `allocator` (e.g., the address of a
    /// `bslma::Allocator` object) to supply memory; otherwise, the default
    /// allocator is used.  Note that a filter having zero counters reports
    /// every key as possibly present (see {Filters Having Zero Counters}).
    CountingBloomFilter();
    explicit CountingBloomFilter(const allocator_type& allocator);

    /// Create an empty filter having the specified `numCounters` counters,
    /// the specified `numHashes` hash functions, and a seed of 0.
    /// Optionally specify an `allocator` (e.g., the address of a
    /// `bslma::Allocator` object) to supply memory; otherwise, the default
    /// allocator is used.  The behavior is undefined unless `0 < numHashes`.
    CountingBloomFilter(bsl::size_t           numCounters,
                        int                   numHashes,
                        const allocator_type& allocator = allocator_type());

    /// Create an empty filter having the specified `numCounters` counters,
    /// the specified `numHashes` hash functions, and the specified `seed`.
    /// Optionally specify an `allocator` (e.g., the address of a
    /// `bslma::Allocator` object) to supply memory; otherwise, the default
    /// allocator is used.  The behavior is undefined unless `0 < numHashes`.
    CountingBloomFilter(bsl::size_t           numCounters,
                        int                   numHashes,
                        bsl::uint64_t         seed,
                        const allocator_type& allocator = allocator_type());

    /// Create a filter having the same value as the specified `original`
    /// filter.  Optionally specify an `allocator` (e.g., the address of a
    /// `bslma::Allocator` object) to supply memory; otherwise, the default
    /// allocator is used.
    CountingBloomFilter(
                     const CountingBloomFilter& original,
                     const allocator_type&      allocator = allocator_type());

    /// Create a filter having the same value and the same allocator as the
    /// specified `original` filter.  `original` is left in a valid but
    /// unspecified state (currently, having zero counters).
    CountingBloomFilter(bslmf::MovableRef<CountingBloomFilter> original)
                                                         BSLS_KEYWORD_NOEXCEPT;

    /// Create a filter having the same value as the specified `original`
    /// filter, using the specified `allocator` (e.g., the address of a
    /// `bslma::Allocator` object) to supply memory.  If `original` and the
    /// newly created object have the same allocator, `original` is left in a
    /// valid but unspecified state (currently, having zero counters) and no
    /// exception is thrown; otherwise, `original` is unchanged (and an
    /// exception may be thrown).
    CountingBloomFilter(bslmf::MovableRef<CountingBloomFilter> original,
                        const allocator_type&                  allocator);

    //! ~CountingBloomFilter() = default;
        // Destroy this object.

    // MANIPULATORS

    /// Assign to this object the value of the specified `rhs` filter, and
    /// return a non-`const` reference to this object.  This operation
    /// provides the strong exception-safety guarantee, and does not allocate
    /// memory if this object and `rhs` have the same number of counters.
    CountingBloomFilter& operator=(const CountingBloomFilter& rhs);

    /// Assign to this object the value of the specified `rhs` filter, and
    /// return a non-`const` reference to this object.  The allocators of
    /// this object and `rhs` both remain unchanged.  If `rhs` and this object
    /// have the same allocator, `rhs` is left in a valid but unspecified
    /// state and no exception is thrown; otherwise, `rhs` is unchanged (and
    /// an exception may be thrown).
    CountingBloomFilter& operator=(bslmf::MovableRef<CountingBloomFilter> rhs);

    /// Remove all keys from this filter (i.e., set all of its counters to
    /// 0).  The number of counters, number of hash functions, and seed are
    /// unchanged.
    void clear();

    /// Remove one occurrence of the specified `key` from this filter if
    /// `mayContain(key)` is `true`, by decrementing each of the counters of
    /// `key` that is neither 0 nor saturated; otherwise, do nothing.  Return
    /// `mayContain(key)` as computed before the removal.  The behavior is
    /// undefined (in the sense that later queries may report false
    /// negatives) unless `key` was inserted into this filter more times than
    /// it was removed, or `mayContain(key)` is `false`.  See {Removing Keys}.
    bool erase(const KEY& key);

    /// Insert one occurrence of the specified `key` into this filter, by
    /// incrementing each of the counters of `key` that is not saturated.
    /// Return `true` if at least one of the counters of `key` was 0 (in
    /// which case `key` was definitely not present), and `false` otherwise.
    /// Inserting a key into a filter having zero counters has no effect and
    /// returns `false`.
    bool insert(const KEY& key);

    /// Efficiently exchange the value of this object with the value of the
    /// specified `other` object.  This method provides the no-throw
    /// exception-safety guarantee.  The behavior is undefined unless this
    /// object was created with the same allocator as `other`.
    void swap(CountingBloomFilter& other);

                                  // Aspects

    /// Assign to this object the value read from the specified input
    /// `stream` using the specified `version` format, and return a
    /// reference to `stream`.  If `stream` is initially invalid, this
    /// operation has no effect.  If `version` is not supported, or if the
    /// data read are incomplete or do not describe a valid filter of this
    /// type (see {BDEX Streaming}), this object is unaltered and `stream` is
    /// invalidated.  This operation provides the strong exception-safety
    /// guarantee.  Note that no version is read from `stream`.  See the
    /// `bslx` package-level documentation for more information on BDEX
    /// streaming of value-semantic types and containers.
    template <class STREAM>
    STREAM& bdexStreamIn(STREAM& stream, int version);

    // ACCESSORS

    /// Return the value of the counter at the specified `index` of this
    /// filter.  The behavior is undefined unless `index < numCounters()`.
    bsl::uint64_t counterValue(bsl::size_t index) const;

    /// Return the probability that a key that is not present in this filter
    /// is reported as possibly present, computed from the fraction of
    /// non-zero counters:
    /// `(numNonzeroCounters() / numCounters())^numHashes()`, or 1 if
    /// `0 == numCounters()`.  Note that this method visits every counter of
    /// the filter.
    double estimatedFalsePositiveRate() const;

    /// Return `true` if the specified `key` may be present in this filter,
    /// and `false` if `key` is definitely not present.  Note that this
    /// method returns `true` for every key that was inserted more times than
    /// it was removed (and for every key if `0 == numCounters()`), and for
    /// any other key with a probability equal to the false-positive rate of
    /// the filter.
    bool mayContain(const KEY& key) const;

    /// Return the number of counters of this filter.
    bsl::size_t numCounters() const;

    /// Return the number of hash functions of this filter, i.e., the number
    /// of counters incremented by the insertion of a key.
    int numHashes() const;

    /// Return the number of counters of this filter that are not 0.  Note
    /// that this method visits every counter of the filter.
    bsl::size_t numNonzeroCounters() const;

    /// Return the number of counters of this filter that are saturated
    /// (i.e., equal to `maxCounterValue()`).  Note that this method visits
    /// every counter of the filter.
    bsl::size_t numSaturatedCounters() const;

    /// Return the seed of the hash functions of this filter.
    bsl::uint64_t seed() const;

                                  // Aspects

    /// Write the value of this object, using the specified `version`
    /// format, to the specified output `stream`, and return a reference to
    /// `stream`.  If `stream` is initially invalid, this operation has no
    /// effect.  If `version` is not supported, `stream` is invalidated, but
    /// otherwise unmodified.  Note that `version` is not written to
    /// `stream`.  See {BDEX Streaming} for the format, and the `bslx`
    /// package-level documentation for more information on BDEX streaming of
    /// value-semantic types and containers.
    template <class STREAM>
    STREAM& bdexStreamOut(STREAM& stream, int version) const;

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
    /// valid on entry, this operation has no effect.  Note that the
    /// individual counters are not printed, and that the format is not fully
    /// specified and can change without notice.
    bsl::ostream& print(bsl::ostream& stream,
                        int           level          = 0,
                        int           spacesPerLevel = 4) const;
};

// FREE OPERATORS

/// Return `true` if the specified `lhs` and `rhs` filters have the same
/// value, and `false` otherwise.  Two `CountingBloomFilter` objects have the
/// same value if they have the same number of counters, number of hash
/// functions, and seed, and their corresponding counters have the same
/// values.
template <class KEY, int BITS, class HASH_ALGORITHM>
bool operator==(const CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>& lhs,
                const CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>& rhs);

/// Return `true` if the specified `lhs` and `rhs` filters do not have the
/// same value, and `false` otherwise.  Two `CountingBloomFilter` objects do
/// not have the same value if they differ in number of counters, number of
/// hash functions, or seed, or if any of their corresponding counters have
/// different values.
template <class KEY, int BITS, class HASH_ALGORITHM>
bool operator!=(const CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>& lhs,
                const CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>& rhs);

/// Write the value of the specified `filter` to the specified output
/// `stream` in a single-line format, and return a non-`const` reference to
/// `stream`.  If `stream` is not valid on entry, this operation has no
/// effect.  Note that this human-readable format is not fully specified and
/// can change without notice.
template <class KEY, int BITS, class HASH_ALGORITHM>
bsl::ostream& operator<<(
                 bsl::ostream&                                         stream,
                 const CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>& filter);

// FREE FUNCTIONS

/// Exchange the values of the specified `a` and `b` objects.  This function
/// provides the no-throw exception-safety guarantee if the two objects were
/// created with the same allocator and the basic guarantee otherwise.
template <class KEY, int BITS, class HASH_ALGORITHM>
void swap(CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>& a,
          CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>& b);

// ============================================================================
//                             INLINE DEFINITIONS
// ============================================================================

                         // -------------------------
                         // class CountingBloomFilter
                         // -------------------------

// PRIVATE CLASS METHODS
template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bsl::size_t CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>::numStreamWords(
                                                    bsl::uint64_t numCounters)
{
    return static_cast<bsl::size_t>(numCounters / k_PER_STREAM_WORD
                                     + (0 != numCounters % k_PER_STREAM_WORD));
}

// CLASS METHODS
template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bsl::uint64_t CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>::maxCounterValue()
{
    return Counters::maxValue();
}

                                // Aspects

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
int CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>::maxSupportedBdexVersion(
                                                                           int)
{
    return 1;
}

// CREATORS
template <class KEY, int BITS, class HASH_ALGORITHM>
inline
CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>::CountingBloomFilter()
: d_counters()
, d_numHashes(1)
, d_hasher(0)
{
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>::CountingBloomFilter(
                                             const allocator_type& allocator)
: d_counters(allocator)
, d_numHashes(1)
, d_hasher(0)
{
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>::CountingBloomFilter(
                                             bsl::size_t           numCounters,
                                             int                   numHashes,
                                             const allocator_type& allocator)
: d_counters(numCounters, allocator)
, d_numHashes(numHashes)
, d_hasher(0)
{
    BSLS_ASSERT(0 < numHashes);
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>::CountingBloomFilter(
                                             bsl::size_t           numCounters,
                                             int                   numHashes,
                                             bsl::uint64_t         seed,
                                             const allocator_type& allocator)
: d_counters(numCounters, allocator)
, d_numHashes(numHashes)
, d_hasher(seed)
{
    BSLS_ASSERT(0 < numHashes);
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>::CountingBloomFilter(
                                     const CountingBloomFilter& original,
                                     const allocator_type&      allocator)
: d_counters(original.d_counters, allocator)
, d_numHashes(original.d_numHashes)
, d_hasher(original.d_hasher)
{
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>::CountingBloomFilter(
        bslmf::MovableRef<CountingBloomFilter> original) BSLS_KEYWORD_NOEXCEPT
: d_counters(MoveUtil::move(MoveUtil::access(original).d_counters))
, d_numHashes(MoveUtil::access(original).d_numHashes)
, d_hasher(MoveUtil::access(original).d_hasher)
{
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>::CountingBloomFilter(
                            bslmf::MovableRef<CountingBloomFilter> original,
                            const allocator_type&                  allocator)
: d_counters(MoveUtil::move(MoveUtil::access(original).d_counters), allocator)
, d_numHashes(MoveUtil::access(original).d_numHashes)
, d_hasher(MoveUtil::access(original).d_hasher)
{
}

// MANIPULATORS
template <class KEY, int BITS, class HASH_ALGORITHM>
CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>&
CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>::operator=(
                                                const CountingBloomFilter& rhs)
{
    // Only the assignment of the counters can throw, and it provides the
    // strong guarantee (and does not allocate if the sizes are equal).

    d_counters  = rhs.d_counters;
    d_numHashes = rhs.d_numHashes;
    d_hasher    = rhs.d_hasher;

    return *this;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>&
CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>::operator=(
                                    bslmf::MovableRef<CountingBloomFilter> rhs)
{
    CountingBloomFilter& lvalue = rhs;

    d_counters  = MoveUtil::move(lvalue.d_counters);
    d_numHashes = lvalue.d_numHashes;
    d_hasher    = lvalue.d_hasher;

    return *this;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
void CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>::clear()
{
    d_counters.reset();
}

template <class KEY, int BITS, class HASH_ALGORITHM>
bool CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>::erase(const KEY& key)
{
    if (!mayContain(key)) {
        return false;                                                 // RETURN
    }

    const bsl::size_t numCounters = d_counters.size();
    if (0 == numCounters) {
        return true;                                                  // RETURN
    }

    bsl::uint64_t index;
    bsl::uint64_t step;
    HashUtil::initProbe(&index, &step, d_hasher(key), numCounters);

    for (int i = 0; i < d_numHashes; ++i) {
        const bsl::size_t position = static_cast<bsl::size_t>(index);

        // A counter can be 0 here only if it occurs more than once among the
        // counters of `key` (and was decremented to 0 by this loop).

        if (0 != d_counters[position]) {
            d_counters.subtract(position, 1);  // sticky if saturated
        }

        HashUtil::advanceProbe(&index, step, numCounters);
    }
    return true;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
bool CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>::insert(const KEY& key)
{
    const bsl::size_t numCounters = d_counters.size();
    if (0 == numCounters) {
        return false;                                                 // RETURN
    }

    bsl::uint64_t index;
    bsl::uint64_t step;
    HashUtil::initProbe(&index, &step, d_hasher(key), numCounters);

    bool wasAbsent = false;
    for (int i = 0; i < d_numHashes; ++i) {
        const bsl::size_t position = static_cast<bsl::size_t>(index);

        if (1 == d_counters.add(position, 1)) {
            wasAbsent = true;
        }

        HashUtil::advanceProbe(&index, step, numCounters);
    }
    return wasAbsent;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
void CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>::swap(
                                                    CountingBloomFilter& other)
{
    BSLS_ASSERT(get_allocator() == other.get_allocator());

    d_counters.swap(other.d_counters);
    bslalg::SwapUtil::swap(&d_numHashes, &other.d_numHashes);
    bslalg::SwapUtil::swap(&d_hasher,    &other.d_hasher);
}

                                  // Aspects

template <class KEY, int BITS, class HASH_ALGORITHM>
template <class STREAM>
STREAM& CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>::bdexStreamIn(
                                                       STREAM& stream,
                                                       int     version)
{
    if (!stream) {
        return stream;                                                // RETURN
    }

    if (1 != version) {
        stream.invalidate();
        return stream;                                                // RETURN
    }

    bsls::Types::Uint64 numCounters;
    int                 numHashes;
    char                bitsPerCounter;
    bsls::Types::Uint64 seed;

    stream.getUint64(numCounters);
    stream.getInt32(numHashes);
    stream.getInt8(bitsPerCounter);
    stream.getUint64(seed);
    if (!stream) {
        return stream;                                                // RETURN
    }

    if (numHashes < 1
     || BITS != bitsPerCounter
     || numCounters > bsl::numeric_limits<bsl::size_t>::max()) {
        stream.invalidate();
        return stream;                                                // RETURN
    }

    // Read the words in chunks, so that the memory allocated is bounded by
    // the size of the data actually present in `stream`, even if
    // `numCounters` is corrupt.

    const bsl::size_t                numWords = numStreamWords(numCounters);
    bsl::vector<bsls::Types::Uint64> words(get_allocator());
    bsls::Types::Uint64              buffer[k_STREAM_CHUNK];

    for (bsl::size_t done = 0; done < numWords; ) {
        const bsl::size_t remaining = numWords - done;
        const int         chunk     = remaining < k_STREAM_CHUNK
                                    ? static_cast<int>(remaining)
                                    : static_cast<int>(k_STREAM_CHUNK);

        stream.getArrayUint64(buffer, chunk);
        if (!stream) {
            return stream;                                            // RETURN
        }
        words.insert(words.end(), buffer, buffer + chunk);
        done += chunk;
    }

    // The bits that do not belong to a counter must be 0.

    const unsigned usedPerWord = k_PER_STREAM_WORD * BITS;
    const unsigned usedInLast  = static_cast<unsigned>(
                                     numCounters % k_PER_STREAM_WORD) * BITS;
    for (bsl::size_t w = 0; w < numWords; ++w) {
        const unsigned used = w + 1 == numWords && 0 != usedInLast
                            ? usedInLast
                            : usedPerWord;
        if (used < k_BITS_PER_WORD && 0 != (words[w] >> used)) {
            stream.invalidate();
            return stream;                                            // RETURN
        }
    }

    CountingBloomFilter result(static_cast<bsl::size_t>(numCounters),
                               numHashes,
                               seed,
                               get_allocator());

    const bsl::uint64_t mask = maxCounterValue();
    for (bsl::size_t i = 0; i < result.d_counters.size(); ++i) {
        const int shift = static_cast<int>(i % k_PER_STREAM_WORD) * BITS;
        result.d_counters.set(i, (words[i / k_PER_STREAM_WORD] >> shift)
                                                                      & mask);
    }
    swap(result);

    return stream;
}

// ACCESSORS
template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bsl::uint64_t CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>::counterValue(
                                                       bsl::size_t index) const
{
    BSLS_ASSERT_SAFE(index < d_counters.size());

    return d_counters[index];
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
double CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>::
                                             estimatedFalsePositiveRate() const
{
    return BloomFilterUtil::falsePositiveRateFromFill(d_counters.size(),
                                                      d_numHashes,
                                                      numNonzeroCounters());
}

template <class KEY, int BITS, class HASH_ALGORITHM>
bool CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>::mayContain(
                                                         const KEY& key) const
{
    const bsl::size_t numCounters = d_counters.size();
    if (0 == numCounters) {
        return true;                                                  // RETURN
    }

    bsl::uint64_t index;
    bsl::uint64_t step;
    HashUtil::initProbe(&index, &step, d_hasher(key), numCounters);

    for (int i = 0; i < d_numHashes; ++i) {
        if (0 == d_counters[static_cast<bsl::size_t>(index)]) {
            return false;                                             // RETURN
        }

        HashUtil::advanceProbe(&index, step, numCounters);
    }
    return true;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bsl::size_t CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>::numCounters() const
{
    return d_counters.size();
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
int CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>::numHashes() const
{
    return d_numHashes;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
bsl::size_t
CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>::numNonzeroCounters() const
{
    const bsl::size_t numCounters = d_counters.size();
    bsl::size_t       count       = 0;
    for (bsl::size_t i = 0; i < numCounters; ++i) {
        count += 0 != d_counters[i];
    }
    return count;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
bsl::size_t
CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>::numSaturatedCounters() const
{
    const bsl::uint64_t max         = maxCounterValue();
    const bsl::size_t   numCounters = d_counters.size();
    bsl::size_t         count       = 0;
    for (bsl::size_t i = 0; i < numCounters; ++i) {
        count += max == d_counters[i];
    }
    return count;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bsl::uint64_t CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>::seed() const
{
    return d_hasher.seed();
}

                                  // Aspects

template <class KEY, int BITS, class HASH_ALGORITHM>
template <class STREAM>
STREAM& CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>::bdexStreamOut(
                                                  STREAM& stream,
                                                  int     version) const
{
    switch (version) {
      case 1: {
        const bsl::size_t numCounters = d_counters.size();

        stream.putUint64(numCounters);
        stream.putInt32(d_numHashes);
        stream.putInt8(BITS);
        stream.putUint64(d_hasher.seed());

        bsls::Types::Uint64 buffer[k_STREAM_CHUNK];
        const bsl::size_t   numWords = numStreamWords(numCounters);

        for (bsl::size_t done = 0; done < numWords; ) {
            const bsl::size_t remaining = numWords - done;
            const int         chunk     = remaining < k_STREAM_CHUNK
                                        ? static_cast<int>(remaining)
                                        : static_cast<int>(k_STREAM_CHUNK);

            for (int w = 0; w < chunk; ++w) {
                const bsl::size_t   first = (done + w) * k_PER_STREAM_WORD;
                const bsl::size_t   end   =
                                    first + k_PER_STREAM_WORD < numCounters
                                    ? first + k_PER_STREAM_WORD
                                    : numCounters;
                bsls::Types::Uint64 word  = 0;
                for (bsl::size_t i = first; i < end; ++i) {
                    word |= d_counters[i]
                         << static_cast<int>((i - first) * BITS);
                }
                buffer[w] = word;
            }
            stream.putArrayUint64(buffer, chunk);
            done += chunk;
        }
      } break;
      default: {
        stream.invalidate();
      }
    }
    return stream;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
typename CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>::allocator_type
CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>::get_allocator() const
{
    return d_counters.get_allocator();
}

template <class KEY, int BITS, class HASH_ALGORITHM>
bsl::ostream& CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>::print(
                                            bsl::ostream& stream,
                                            int           level,
                                            int           spacesPerLevel) const
{
    if (stream.bad()) {
        return stream;                                                // RETURN
    }

    bslim::Printer printer(&stream, level, spacesPerLevel);
    printer.start();
    printer.printAttribute("numCounters",          d_counters.size());
    printer.printAttribute("numHashes",            d_numHashes);
    printer.printAttribute("bitsPerCounter",       static_cast<int>(BITS));
    printer.printAttribute("seed",                 d_hasher.seed());
    printer.printAttribute("numNonzeroCounters",   numNonzeroCounters());
    printer.printAttribute("numSaturatedCounters", numSaturatedCounters());
    printer.end();

    return stream;
}

}  // close package namespace

// FREE OPERATORS
template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bool bdlsk::operator==(
                    const CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>& lhs,
                    const CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>& rhs)
{
    return lhs.d_numHashes == rhs.d_numHashes
        && lhs.d_hasher    == rhs.d_hasher
        && lhs.d_counters  == rhs.d_counters;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bool bdlsk::operator!=(
                    const CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>& lhs,
                    const CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>& rhs)
{
    return !(lhs == rhs);
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bsl::ostream& bdlsk::operator<<(
                  bsl::ostream&                                         stream,
                  const CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>& filter)
{
    return filter.print(stream, 0, -1);
}

// FREE FUNCTIONS
template <class KEY, int BITS, class HASH_ALGORITHM>
void bdlsk::swap(CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>& a,
                 CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>& b)
{
    typedef CountingBloomFilter<KEY, BITS, HASH_ALGORITHM> Filter;

    if (a.get_allocator() == b.get_allocator()) {
        a.swap(b);
        return;                                                       // RETURN
    }

    Filter futureA(b, a.get_allocator());
    Filter futureB(a, b.get_allocator());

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
