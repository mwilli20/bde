// bdlsk_bloomfilter.h                                                -*-C++-*-
#ifndef INCLUDED_BDLSK_BLOOMFILTER
#define INCLUDED_BDLSK_BLOOMFILTER

#include <bsls_ident.h>
BSLS_IDENT("$Id: $")

//@PURPOSE: Provide a space-efficient probabilistic set-membership filter.
//
//@CLASSES:
//  bdlsk::BloomFilter: Bloom filter of keys with seeded double hashing
//
//@SEE_ALSO: bdlsk_countingbloomfilter, bdlsk_bloomfilterutil, bdlsk_hashutil
//
//@DESCRIPTION: This component defines a class template, `bdlsk::BloomFilter`,
// that implements a Bloom filter: a space-efficient, probabilistic
// representation of a set of keys of the (template parameter) type `KEY`,
// supporting insertion and approximate membership queries.  A query for a key
// that was inserted always reports the key as (possibly) present -- there are
// no false negatives -- whereas a query for a key that was not inserted
// reports it as absent with high probability, and as (possibly) present with
// a small, tunable probability, the *false-positive rate*.  Keys cannot be
// removed from a `bdlsk::BloomFilter` (see `bdlsk_countingbloomfilter` for a
// filter supporting removal), and the keys themselves are not stored.
//
// A Bloom filter consists of an array of `m` bits, initially all 0, and `k`
// hash functions, each mapping a key to one of the `m` bit positions.
// Inserting a key sets the `k` bits at the positions of the key; a key is
// reported as possibly present if and only if all `k` of its bits are set.
// A `bdlsk::BloomFilter` uses `m * (1 + epsilon)` bits of memory (the bits are
// stored in 64-bit words) regardless of the number of keys inserted, and
// `insert` and `mayContain` compute one hash value of the key and visit `k`
// bits: anywhere in the filter for the (default) standard layout, or within
// one 64-byte block for the blocked layout (see {Blocked Layout}).
//
// See: B. H. Bloom, "Space/Time Trade-offs in Hash Coding with Allowable
// Errors", Communications of the ACM 13(7), 1970.
//
///Attributes
///----------
// The salient attributes of a `bdlsk::BloomFilter` are:
//
// * `numBits`: the number, `m`, of bits of the filter.
// * `numHashes`: the number, `k`, of hash functions (bits per key).
// * `seed`: the 64-bit seed of the hash functions.
// * The bits of the filter (i.e., the result of `isBitSet` for each index in
//   `[0 .. numBits() - 1]`).
//
// The layout (the `LAYOUT` template parameter) is part of the type, not of
// the value, and the allocator of a filter is *not* a salient attribute.
// Note that two
// filters having the same `numBits`, `numHashes`, and `seed` into which the
// same set of keys has been inserted (in any order, any number of times) have
// the same value.
//
///False-Positive Rate and Choosing Parameters
///-------------------------------------------
// After `n` distinct keys have been inserted into a filter having `m` bits and
// `k` hash functions, the false-positive rate is approximately:
// ```
// p = (1 - exp(-k n / m))^k
// ```
// For a target false-positive rate `p` and an expected number of keys `n`,
// the rate is minimized by choosing `m = -n ln p / (ln 2)^2` bits (about 9.6
// bits per key for `p = 1%`, and 4.8 more bits per key for each further
// factor of 10) and `k = (m / n) ln 2` hash functions.  The functions of
// `bdlsk::BloomFilterUtil` compute these quantities, and the
// `estimatedFalsePositiveRate` and `estimatedNumItems` accessors estimate the
// false-positive rate and the number of distinct keys inserted from the
// number of bits that are set.  The false-positive rate increases quickly as
// more keys than planned are inserted, so a filter should be sized for the
// largest expected number of keys.  See {`bdlsk_bloomfilterutil`|Bloom Filter
// Mathematics}.
//
///Hashing
///-------
// A `bdlsk::BloomFilter` hashes a key by applying the (template parameter)
// `HASH_ALGORITHM` (by default, `bslh::DefaultSeededHashAlgorithm`), seeded by
// the `seed` of the filter, to the key through the `hashAppend` customization
// point described in `bslh_hash` (see `bdlsk_seededhasher`).  Hence `KEY` can
// be any type for which `hashAppend` is defined, including the fundamental
// types, `bsl::string`, and user-defined types that define a `hashAppend`
// free function for their salient attributes.  Note that keys that are equal
// must hash identically.
//
// The `k` bit positions of a key are derived from a single 64-bit hash value
// by double hashing: the `i`-th position is `(h1 + i * h2) mod m`, where `h1`
// and `h2` are derived from the hash value (see `bdlsk::HashUtil::initProbe`).
// Kirsch and Mitzenmacher proved that this technique does not increase the
// asymptotic false-positive rate compared to `k` independent hash functions.
//
// See: A. Kirsch, M. Mitzenmacher, "Less Hashing, Same Performance: Building
// a Better Bloom Filter", Proceedings of the 14th Annual European Symposium
// on Algorithms (ESA 2006).
//
// The seed of a filter defaults to 0; supply a randomly chosen seed if the
// keys can be chosen by an adversary (see {`bdlsk_seededhasher`|Choosing a
// Seed}).  Filters built with the same seed (and parameters) in different
// processes can be compared and combined.
//
///Blocked Layout
///--------------
// The (template parameter) `LAYOUT` selects how the bits of a key are placed:
//
// * `BloomFilterUtil::e_STANDARD` (the default): the `k` bits of a key are
//   anywhere in the filter, so a query of an absent key, or an insertion,
//   touches up to `k` cache lines.
// * `BloomFilterUtil::e_BLOCKED`: the filter is divided into blocks of
//   `BloomFilterUtil::k_BITS_PER_BLOCK` (512) bits, i.e., 64 bytes, and the
//   `k` bits of a key are all in one block chosen by the hash of the key (at
//   independent positions in the block), so an operation touches one block
//   (at most two cache lines, since the storage is not aligned on 64-byte
//   boundaries).  The number of bits is rounded up to a multiple of 512, and
//   `numHashes` may not exceed 512.
//
// A blocked filter is faster when the filter is much larger than the
// processor caches, at the cost of a higher false-positive rate for the same
// memory: use `BloomFilterUtil::optimalNumBitsBlocked` (rather than
// `optimalNumBits`) to size it, which requires about 3%, 9%, and 18% more
// bits for target rates of 1%, 0.1%, and 0.01%, respectively (see
// {`bdlsk_bloomfilterutil`|Blocked Bloom Filters} and {Performance}).
//
// The layout is a template parameter rather than a run-time option because
// it is a property of the stored data (filters having different layouts
// cannot be compared, combined, or streamed into each other), and because it
// keeps the layout test out of the per-key loop of `insert` and `mayContain`.
//
///BDEX Streaming
///--------------
// `bdlsk::BloomFilter` supports BDEX streaming (see the `bslx` package).
// Version 1 of the format is, in order: the number of bits (`Uint64`), the
// number of hash functions (`Int32`), the layout (`Int8`: 0 for standard, 1
// for blocked), the seed (`Uint64`), and the `ceil(numBits / 64)` 64-bit words
// of bits (`Uint64` each; bit `i` is bit `i % 64` of word `i / 64`).
// `bdexStreamIn` invalidates the stream, and leaves the filter unchanged, if
// the data are incomplete or describe an invalid filter: fewer than one hash
// function, a different layout, a number of bits that is not representable
// (or, for the blocked layout, not a multiple of 512), or a bit set at or
// above the number of bits.  The memory allocated while reading is bounded
// by the size of the data actually present in the stream.
//
// The streamed data contain the seed but not the hashing algorithm: a filter
// must be streamed in by a `BloomFilter` having the same `KEY`,
// `HASH_ALGORITHM`, and `LAYOUT` as the one that streamed it out.  Since the
// hash values of `bslh::DefaultSeededHashAlgorithm` may change between
// releases of BDE, use a stable algorithm (e.g., `bslh::SipHashAlgorithm`)
// for filters that are stored or sent between processes built separately.
//
///Union
///-----
// The union (`operator|=`) of two filters having the same `numBits`,
// `numHashes`, and `seed` is the bitwise OR of their bits, and is identical
// to the filter that would result from inserting into one filter all the keys
// inserted into the other.  Filters having different parameters cannot be
// combined.
//
///Filters Having Zero Bits
///------------------------
// A filter may have zero bits; such a filter is produced by the default
// constructor and is the state of a filter after it has been the source of a
// move operation.  A filter having zero bits reports every key as possibly
// present (its false-positive rate is 1), and inserting a key into it has no
// effect.  Assign to such a filter to make it useful.
//
///Exception Safety
///----------------
// Only the constructors, the copy- and move-assignment operators,
// `bdexStreamIn`, and the free `swap` function (when the two filters have
// different allocators) allocate memory.  These operations provide the strong
// exception-safety guarantee, and all other operations provide the no-throw
// guarantee (see
// {`bsldoc_glossary`|Exception Safety}), unless `hashAppend` or
// `HASH_ALGORITHM` throws.
//
///Thread Safety
///-------------
// `bdlsk::BloomFilter` is *const* *thread-safe*: accessors may be invoked
// concurrently from multiple threads on the same object, but a manipulator
// may not be invoked concurrently with any other method on the same object.
//
///Performance
///-----------
// The following were measured with the case -1 benchmark of the test driver
// (built with `-O2`, without safe mode) on an ARM64 (Qualcomm, 12 cores,
// 12 MiB L2 cache per core) machine running Linux under WSL2, for 1,000,000
// keys that are either 64-bit integers or 26-character strings (times in
// nanoseconds per operation, the median of three runs; "bytes/key" is the
// memory in use divided by the number of keys; "FPR" is the measured
// false-positive rate on absent keys; "std" is the standard layout and "blk"
// the blocked layout, each sized for the rate `p` with `optimalNumBits` or
// `optimalNumBitsBlocked`):
// ```
//  key     container           k  insert  hit  miss  bytes/key  FPR
//  ------  ------------------  --  ------  ---  ----  ---------  -------
//  uint64  std p=10%            3      14   12    27       0.60  0.101
//  uint64  std p=1%             7      26   21    47       1.20  0.0101
//  uint64  std p=0.1%          10      34   24    35       1.80  0.00097
//  uint64  blk p=1%             7      25   17    33       1.24  0.0102
//  uint64  blk p=0.1%          11      28   20    31       1.95  0.00102
//  uint64  bdlc::FlatHashSet    -      47   18    10      18.9   0
//  uint64  bsl::unordered_set   -     241   24    30      41.8   0
//  string  std p=10%            3      48   41    44       0.60  0.101
//  string  std p=1%             7      59   47    50       1.20  0.0101
//  string  std p=0.1%          10      60   57    69       1.80  0.00103
//  string  blk p=1%             7      42   36    48       1.24  0.0103
//  string  blk p=0.1%          11      50   39    47       1.95  0.00103
//  string  bdlc::FlatHashSet    -     844  508    66     130     0
//  string  bsl::unordered_set   -     818  607   381     109     0
// ```
// With 10,000,000 integer keys (filters of 7 to 18 MB, larger than the cache
// of one core):
// ```
//  container   k  insert  hit  miss  bytes/key  FPR
//  ----------  --  ------  ---  ----  ---------  -------
//  std p=10%    3      22   17    36       0.60  0.101
//  std p=1%     7      50   46    49       1.20  0.0100
//  std p=0.1%  10     107   90    75       1.80  0.00100
//  blk p=10%    3      20   15    33       0.60  0.100
//  blk p=1%     7      48   37    52       1.24  0.0101
//  blk p=0.1%  11      69   67    65       1.95  0.00102
// ```
// A blocked filter having the same number of bits as a standard filter sized
// for 1% (0.1%) had a measured rate of 1.17% (0.16%).  With 10,000 keys (all
// data in cache), a standard 1% filter took about 15 ns per insertion and
// 14 ns (hit) / 24 ns (miss) per query for integer keys, against 36, 4, and
// 7 ns for `bdlc::FlatHashSet`.
//
// The measured false-positive rates agree with the theoretical rates (for the
// blocked layout, with `BloomFilterUtil::blockedFalsePositiveRate`).  A
// Bloom filter is 10 to 70 times smaller than an exact hash set of the same
// integer keys, and its size does not depend on the size of the keys, so
// for string keys it is 60 to 180 times smaller and (because it neither
// copies nor compares keys) more than 10 times faster to build and to query
// for present keys (queries for absent keys take about the same time).
// For small integer keys whose set fits in cache, `bdlc::FlatHashSet` answers
// queries faster (and exactly).  Use a `bdlsk::BloomFilter` when memory is the
// constraint (e.g., a filter in front of a slower store, or a set to be
// shipped between processes) and an occasional false positive is acceptable;
// use `bdlc::FlatHashSet` when exact answers are required, or when keys must
// be enumerated or removed (see also `bdlsk_countingbloomfilter`).
//
// The blocked layout pays off for filters larger than the cache and for
// larger numbers of hash functions: at 10,000,000 keys and `p = 0.1%`, it
// was about 35% faster for insertions and 25% faster for queries of present
// keys, and at `p = 1%` about 20% faster for queries of present keys, for
// 3% to 9% more memory.  Queries of absent keys take about the same time in
// both layouts (a standard filter usually rejects an absent key after one or
// two probes), and for filters that fit in cache the difference is within
// the noise of the measurements.  Use the standard layout by default, and the
// blocked layout for large filters that are mostly queried for present keys
// or built often.
//
///Usage
///-----
// This section illustrates intended usage of this component.
//
///Example 1: Avoiding Expensive Lookups of Absent Keys
/// - - - - - - - - - - - - - - - - - - - - - - - - - -
// Suppose we have a large table of user accounts that is stored on disk, and
// that most of the user names we look up are not in the table.  We can avoid
// most of the (expensive) disk reads for absent names by first querying a
// Bloom filter of the names in the table, which is small enough to be kept in
// memory.
//
// First, we choose the parameters of the filter for the number of accounts we
// expect and the fraction of lookups of absent names that we can tolerate
// reaching the disk:
// ```
// const bsl::size_t expectedNumAccounts = 10000;
// const double      falsePositiveRate   = 0.01;
//
// const bsl::size_t numBits   = bdlsk::BloomFilterUtil::optimalNumBits(
//                                                       expectedNumAccounts,
//                                                       falsePositiveRate);
// const int         numHashes = bdlsk::BloomFilterUtil::optimalNumHashes(
//                                                       numBits,
//                                                       expectedNumAccounts);
// ```
// Then, we create the filter and insert the name of every account:
// ```
// bslma::TestAllocator oa("object");
//
// bdlsk::BloomFilter<bsl::string> accounts(numBits, numHashes, &oa);
//
// for (bsl::size_t i = 0; i < expectedNumAccounts; ++i) {
//     bsl::ostringstream name;
//     name << "user" << i;
//     accounts.insert(name.str());
// }
// ```
// Next, we observe that every inserted name is reported as possibly present
// (a Bloom filter never reports a false negative):
// ```
// assert(accounts.mayContain("user0"));
// assert(accounts.mayContain("user9999"));
// ```
// Then, we count how many of 10000 names that are not in the table are
// (falsely) reported as possibly present:
// ```
// int numFalsePositives = 0;
// for (int i = 0; i < 10000; ++i) {
//     bsl::ostringstream name;
//     name << "guest" << i;
//     if (accounts.mayContain(name.str())) {
//         ++numFalsePositives;  // A disk read would be needed.
//     }
// }
// ```
// Now, we observe that about 1% of the absent names reach the disk, as
// planned, and that the filter's own estimate agrees:
// ```
// assert(50 < numFalsePositives && numFalsePositives < 200);
//
// const double estimate = accounts.estimatedFalsePositiveRate();
// assert(0.005 < estimate && estimate < 0.02);
// ```
// Finally, we observe that the filter uses about 1.2 bytes of memory per
// account:
// ```
// assert(oa.numBytesInUse() < 13000);
// ```
//
///Example 2: Combining Filters Built Separately
///- - - - - - - - - - - - - - - - - - - - - - -
// Suppose that two servers each record the identifiers of the requests they
// have seen in a Bloom filter, and that we want a single filter of all the
// requests seen by either server.  Because the filters have the same
// parameters (including the seed), we can combine them with `operator|=`.
//
// First, we create two filters having the same parameters, and insert into
// each the identifiers seen by one server:
// ```
// const bsl::uint64_t seed = 0xfeedULL;
//
// bdlsk::BloomFilter<int> serverA(4096, 5, seed, &oa);
// bdlsk::BloomFilter<int> serverB(4096, 5, seed, &oa);
//
// for (int id = 0; id < 200; ++id) {
//     serverA.insert(id);
// }
// for (int id = 100; id < 300; ++id) {
//     serverB.insert(id);
// }
// ```
// Then, we combine the filters:
// ```
// bdlsk::BloomFilter<int> combined(serverA, &oa);
// combined |= serverB;
// ```
// Next, we observe that the combined filter reports every identifier seen by
// either server:
// ```
// for (int id = 0; id < 300; ++id) {
//     assert(combined.mayContain(id));
// }
// ```
// Finally, we observe that the combined filter has the same value as a filter
// into which every identifier was inserted directly:
// ```
// bdlsk::BloomFilter<int> direct(4096, 5, seed, &oa);
// for (int id = 0; id < 300; ++id) {
//     direct.insert(id);
// }
// assert(direct == combined);
// ```
//
///Example 3: Sending a Blocked Filter to Another Process
/// - - - - - - - - - - - - - - - - - - - - - - - - - - -
// Suppose that a server builds a large filter of the keys it stores, and
// sends it to its clients, which query it often.  We choose the blocked
// layout, whose queries touch one 64-byte block, and a hashing algorithm
// whose values are stable across releases, since the filter is sent to other
// processes.
//
// First, we size the filter for the blocked layout, which needs slightly more
// bits than a standard filter for the same false-positive rate:
// ```
// typedef bdlsk::BloomFilterUtil Util;
// typedef bdlsk::BloomFilter<int, bslh::SipHashAlgorithm, Util::e_BLOCKED>
//                                                              BlockedFilter;
//
// const bsl::size_t numKeys   = 10000;
// const bsl::size_t blockBits = Util::optimalNumBitsBlocked(numKeys, 0.01);
// const int         blockK    = Util::optimalNumHashes(blockBits, numKeys);
//
// assert(0 == blockBits % Util::k_BITS_PER_BLOCK);
// assert(blockBits > Util::optimalNumBits(numKeys, 0.01));
// ```
// Then, the server creates the filter and inserts its keys:
// ```
// BlockedFilter serverFilter(blockBits, blockK, 0x5eedULL, &oa);
// for (int key = 0; key < static_cast<int>(numKeys); ++key) {
//     serverFilter.insert(key);
// }
// ```
// Next, the server externalizes the filter using BDEX:
// ```
// const int version = BlockedFilter::maxSupportedBdexVersion(20261204);
//
// bslx::ByteOutStream out(20261204, &oa);
// serverFilter.bdexStreamOut(out, version);
// assert(out);
// ```
// Then, a client, having received the bytes, streams them into its own
// filter:
// ```
// BlockedFilter      clientFilter(&oa);
// bslx::ByteInStream in(out.data(), out.length());
//
// clientFilter.bdexStreamIn(in, version);
// assert(in);
// assert(serverFilter == clientFilter);
// ```
// Finally, the client observes that every key of the server is reported as
// possibly present:
// ```
// for (int key = 0; key < static_cast<int>(numKeys); ++key) {
//     assert(clientFilter.mayContain(key));
// }
// ```

#include <bdlscm_version.h>

#include <bdlsk_bloomfilterutil.h>
#include <bdlsk_hashutil.h>
#include <bdlsk_seededhasher.h>

#include <bdlb_bitutil.h>

#include <bslalg_swaputil.h>

#include <bslh_defaultseededhashalgorithm.h>

#include <bslim_printer.h>

#include <bslma_bslallocator.h>
#include <bslma_usesbslmaallocator.h>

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

template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
class BloomFilter;

template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
bool operator==(const BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>& lhs,
                const BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>& rhs);

                             // =================
                             // class BloomFilter
                             // =================

/// This value-semantic class template implements a Bloom filter of keys of
/// the (template parameter) type `KEY`, hashed by the (template parameter)
/// `HASH_ALGORITHM` (which must meet the requirements of a seeded `bslh`
/// hashing algorithm; see `bslh_seededhash`), whose bits are laid out as
/// specified by the (template parameter) `LAYOUT`.  A `hashAppend` overload
/// accepting `HASH_ALGORITHM` must be available for `KEY`.  See
/// {`bdlsk_bloomfilter`}.
template <class                   KEY,
          class                   HASH_ALGORITHM =
                                              bslh::DefaultSeededHashAlgorithm,
          BloomFilterUtil::Layout LAYOUT = BloomFilterUtil::e_STANDARD>
class BloomFilter {

    // PRIVATE TYPES
    typedef bsl::vector<bsl::uint64_t>    WordArray;
    typedef SeededHasher<HASH_ALGORITHM>  Hasher;
    typedef bslmf::MovableRefUtil         MoveUtil;

    enum {
        k_BITS_PER_WORD   = 64,
        k_BITS_PER_BLOCK  = BloomFilterUtil::k_BITS_PER_BLOCK,
        k_WORDS_PER_BLOCK = k_BITS_PER_BLOCK / k_BITS_PER_WORD,
        k_POSITION_BITS   = 9,   // bits per position in a block (2^9 = 512)
        k_POSITIONS_PER_DRAW = 64 / k_POSITION_BITS,
                                 // positions taken from one 64-bit draw
        k_STREAM_CHUNK    = 256  // words per BDEX array operation
    };

    // DATA
    WordArray   d_words;      // bits of the filter, `k_BITS_PER_WORD` per
                              // word; the bits at and above `d_numBits` are
                              // always 0

    bsl::size_t d_numBits;    // number of bits of the filter (a multiple of
                              // `k_BITS_PER_BLOCK` for the blocked layout)

    int         d_numHashes;  // number of hash functions (bits per key)

    Hasher      d_hasher;     // seeded hash functor

    // FRIENDS
    friend bool operator==<>(const BloomFilter&, const BloomFilter&);

    // PRIVATE CLASS METHODS

    /// Return the specified `numBits` rounded up to a multiple of
    /// `k_BITS_PER_BLOCK` if `LAYOUT` is `BloomFilterUtil::e_BLOCKED`, and
    /// `numBits` otherwise.  The behavior is undefined unless the result is
    /// representable as `bsl::size_t`.
    static bsl::size_t adjustNumBits(bsl::size_t numBits);

    /// Return the next position (in its block) of a bit of a key, drawn from
    /// the specified `bits`, the specified `numLeft` positions remaining in
    /// `bits`, and the specified `state`, all of which are updated.  Each
    /// position is taken from `k_POSITION_BITS` bits of a draw of a
    /// SplitMix64 generator, so the positions are (pseudo-)independent and
    /// uniform.  The behavior is undefined unless `bits`, `numLeft`, and
    /// `state` were initialized as in `insert`.
    static unsigned nextPosition(bsl::uint64_t *bits,
                                 int           *numLeft,
                                 bsl::uint64_t *state);

    /// Return the number of words needed to hold the specified `numBits`
    /// bits.
    static bsl::size_t numWordsFor(bsl::uint64_t numBits);

    // PRIVATE ACCESSORS

    /// Return the index of the first word of the block of a key having the
    /// specified `hash`, and load into the specified `state` the initial
    /// state of the generator of the positions (in the block) of the bits of
    /// the key (see `nextPosition`).  The behavior is undefined unless
    /// `LAYOUT` is `BloomFilterUtil::e_BLOCKED` and `0 < numBits()`.
    bsl::size_t blockProbe(bsl::uint64_t *state, bsl::uint64_t hash) const;

  public:
    // PUBLIC TYPES
    typedef KEY              key_type;
    typedef bsl::allocator<> allocator_type;

    // TRAITS
    BSLMF_NESTED_TRAIT_DECLARATION(BloomFilter, bslma::UsesBslmaAllocator);
    BSLMF_NESTED_TRAIT_DECLARATION(BloomFilter, bslmf::IsBitwiseMoveable);

    // CLASS METHODS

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

    /// Create a filter having zero bits, one hash function, and a seed of 0.
    /// Optionally specify an `allocator` (e.g., the address of a
    /// `bslma::Allocator` object) to supply memory; otherwise, the default
    /// allocator is used.  Note that a filter having zero bits reports every
    /// key as possibly present (see {Filters Having Zero Bits}).
    BloomFilter();
    explicit BloomFilter(const allocator_type& allocator);

    /// Create an empty filter having the specified `numBits` bits (rounded
    /// up to a multiple of `BloomFilterUtil::k_BITS_PER_BLOCK` for the
    /// blocked layout), the specified `numHashes` hash functions, and a seed
    /// of 0.  Optionally specify an `allocator` (e.g., the address of a
    /// `bslma::Allocator` object) to supply memory; otherwise, the default
    /// allocator is used.  The behavior is undefined unless `0 < numHashes`,
    /// and, for the blocked layout,
    /// `numHashes <= BloomFilterUtil::k_BITS_PER_BLOCK`.  Note that
    /// `bdlsk::BloomFilterUtil` provides functions to choose `numBits` and
    /// `numHashes`.
    BloomFilter(bsl::size_t           numBits,
                int                   numHashes,
                const allocator_type& allocator = allocator_type());

    /// Create an empty filter having the specified `numBits` bits (rounded
    /// up to a multiple of `BloomFilterUtil::k_BITS_PER_BLOCK` for the
    /// blocked layout), the specified `numHashes` hash functions, and the
    /// specified `seed`.  Optionally specify an `allocator` (e.g., the
    /// address of a `bslma::Allocator` object) to supply memory; otherwise,
    /// the default allocator is used.  The behavior is undefined unless
    /// `0 < numHashes`, and, for the blocked layout,
    /// `numHashes <= BloomFilterUtil::k_BITS_PER_BLOCK`.
    BloomFilter(bsl::size_t           numBits,
                int                   numHashes,
                bsl::uint64_t         seed,
                const allocator_type& allocator = allocator_type());

    /// Create a filter having the same value as the specified `original`
    /// filter.  Optionally specify an `allocator` (e.g., the address of a
    /// `bslma::Allocator` object) to supply memory; otherwise, the default
    /// allocator is used.
    BloomFilter(const BloomFilter&    original,
                const allocator_type& allocator = allocator_type());

    /// Create a filter having the same value and the same allocator as the
    /// specified `original` filter.  `original` is left in a valid but
    /// unspecified state (currently, having zero bits).
    BloomFilter(bslmf::MovableRef<BloomFilter> original)
                                                         BSLS_KEYWORD_NOEXCEPT;

    /// Create a filter having the same value as the specified `original`
    /// filter, using the specified `allocator` (e.g., the address of a
    /// `bslma::Allocator` object) to supply memory.  If `original` and the
    /// newly created object have the same allocator, `original` is left in a
    /// valid but unspecified state (currently, having zero bits) and no
    /// exception is thrown; otherwise, `original` is unchanged (and an
    /// exception may be thrown).
    BloomFilter(bslmf::MovableRef<BloomFilter> original,
                const allocator_type&          allocator);

    //! ~BloomFilter() = default;
        // Destroy this object.

    // MANIPULATORS

    /// Assign to this object the value of the specified `rhs` filter, and
    /// return a non-`const` reference to this object.  This operation
    /// provides the strong exception-safety guarantee, and does not allocate
    /// memory if this object and `rhs` have the same number of words of
    /// storage.
    BloomFilter& operator=(const BloomFilter& rhs);

    /// Assign to this object the value of the specified `rhs` filter, and
    /// return a non-`const` reference to this object.  The allocators of
    /// this object and `rhs` both remain unchanged.  If `rhs` and this object
    /// have the same allocator, `rhs` is left in a valid but unspecified
    /// state and no exception is thrown; otherwise, `rhs` is unchanged (and
    /// an exception may be thrown).
    BloomFilter& operator=(bslmf::MovableRef<BloomFilter> rhs);

    /// Set every bit of this filter that is set in the specified `other`
    /// filter, so that this filter reports as possibly present every key
    /// that either filter reported as possibly present, and return a
    /// non-`const` reference to this object.  The behavior is undefined
    /// unless `other` has the same `numBits`, `numHashes`, and `seed` as this
    /// filter.  Note that `other` may be this object.
    BloomFilter& operator|=(const BloomFilter& other);

    /// Remove all keys from this filter (i.e., unset all of its bits).  The
    /// number of bits, number of hash functions, and seed are unchanged.
    void clear();

    /// Insert the specified `key` into this filter.  Return `true` if at
    /// least one of the bits of `key` was not already set (in which case
    /// `key` had definitely not been inserted before), and `false` otherwise
    /// (i.e., if `mayContain(key)` was already `true`).  Inserting a key into
    /// a filter having zero bits has no effect and returns `false`.
    bool insert(const KEY& key);

    /// Efficiently exchange the value of this object with the value of the
    /// specified `other` object.  This method provides the no-throw
    /// exception-safety guarantee.  The behavior is undefined unless this
    /// object was created with the same allocator as `other`.
    void swap(BloomFilter& other);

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

    /// Return the probability that a key that was not inserted into this
    /// filter is reported as possibly present, computed from the bits that
    /// are set, or 1 if `0 == numBits()`.  For the standard layout, the
    /// result is `(numBitsSet() / numBits())^numHashes()`; for the blocked
    /// layout, it is the average, over the blocks, of
    /// `(x / BloomFilterUtil::k_BITS_PER_BLOCK)^numHashes()`, where `x` is
    /// the number of bits of the block that are set.
    /// Note that this method visits every word of the filter.
    double estimatedFalsePositiveRate() const;

    /// Return an estimate of the number of distinct keys inserted into this
    /// filter, computed from the number of bits that are set (see
    /// `BloomFilterUtil::estimateNumItems`).  Return positive infinity if
    /// every bit is set (and `0 < numBits()`).  Note that this method visits
    /// every word of the filter.
    double estimatedNumItems() const;

    /// Return `true` if the bit at the specified `index` of this filter is
    /// set, and `false` otherwise.  The behavior is undefined unless
    /// `index < numBits()`.
    bool isBitSet(bsl::size_t index) const;

    /// Return `true` if the specified `key` may have been inserted into this
    /// filter, and `false` if `key` has definitely not been inserted.  Note
    /// that this method returns `true` for every key that was inserted (and
    /// for every key if `0 == numBits()`), and for a key that was not
    /// inserted with a probability equal to the false-positive rate of the
    /// filter.
    bool mayContain(const KEY& key) const;

    /// Return the number of bits of this filter.
    bsl::size_t numBits() const;

    /// Return the number of bits of this filter that are set.  Note that this
    /// method visits every word of the filter.
    bsl::size_t numBitsSet() const;

    /// Return the number of hash functions of this filter, i.e., the number
    /// of bits set by the insertion of a key.
    int numHashes() const;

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
    /// individual bits are not printed (only their number and the number of
    /// bits set), and that the format is not fully specified and can change
    /// without notice.
    bsl::ostream& print(bsl::ostream& stream,
                        int           level          = 0,
                        int           spacesPerLevel = 4) const;
};

// FREE OPERATORS

/// Return `true` if the specified `lhs` and `rhs` filters have the same
/// value, and `false` otherwise.  Two `BloomFilter` objects have the same
/// value if they have the same number of bits, number of hash functions,
/// and seed, and the same bits are set in both.
template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
bool operator==(const BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>& lhs,
                const BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>& rhs);

/// Return `true` if the specified `lhs` and `rhs` filters do not have the
/// same value, and `false` otherwise.  Two `BloomFilter` objects do not have
/// the same value if they differ in number of bits, number of hash
/// functions, or seed, or if a bit is set in one but not in the other.
template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
bool operator!=(const BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>& lhs,
                const BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>& rhs);

/// Write the value of the specified `filter` to the specified output
/// `stream` in a single-line format, and return a non-`const` reference to
/// `stream`.  If `stream` is not valid on entry, this operation has no
/// effect.  Note that this human-readable format is not fully specified and
/// can change without notice.
template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
bsl::ostream& operator<<(
                      bsl::ostream&                                   stream,
                      const BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>& filter);

// FREE FUNCTIONS

/// Exchange the values of the specified `a` and `b` objects.  This function
/// provides the no-throw exception-safety guarantee if the two objects were
/// created with the same allocator and the strong guarantee otherwise.
template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
void swap(BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>& a,
          BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>& b);

// ============================================================================
//                             INLINE DEFINITIONS
// ============================================================================

                             // -----------------
                             // class BloomFilter
                             // -----------------

// PRIVATE CLASS METHODS
template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
inline
bsl::size_t BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::adjustNumBits(
                                                          bsl::size_t numBits)
{
    if (BloomFilterUtil::e_BLOCKED != LAYOUT) {
        return numBits;                                               // RETURN
    }

    const bsl::size_t remainder = numBits % k_BITS_PER_BLOCK;
    if (0 == remainder) {
        return numBits;                                               // RETURN
    }

    const bsl::size_t padding = k_BITS_PER_BLOCK - remainder;

    BSLS_ASSERT(numBits <= bsl::numeric_limits<bsl::size_t>::max() - padding);

    return numBits + padding;
}

template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
inline
unsigned BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::nextPosition(
                                                       bsl::uint64_t *bits,
                                                       int           *numLeft,
                                                       bsl::uint64_t *state)
{
    if (0 == *numLeft) {
        *state  += 0x9e3779b97f4a7c15ULL;  // SplitMix64 increment
        *bits    = HashUtil::mix(*state);
        *numLeft = k_POSITIONS_PER_DRAW;
    }

    const unsigned position = static_cast<unsigned>(*bits)
                            & (k_BITS_PER_BLOCK - 1);
    *bits >>= k_POSITION_BITS;
    --*numLeft;

    return position;
}

template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
inline
bsl::size_t BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::numWordsFor(
                                                        bsl::uint64_t numBits)
{
    return static_cast<bsl::size_t>(numBits / k_BITS_PER_WORD
                                        + (0 != numBits % k_BITS_PER_WORD));
}

// PRIVATE ACCESSORS
template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
inline
bsl::size_t BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::blockProbe(
                                                  bsl::uint64_t *state,
                                                  bsl::uint64_t  hash) const
{
    BSLS_ASSERT_SAFE(state);
    BSLS_ASSERT_SAFE(0 < d_numBits);

    // The block is chosen by the hash value, and the positions in the block
    // by a generator seeded by its (bijective) mix.

    const bsl::uint64_t numBlocks = d_numBits / k_BITS_PER_BLOCK;

    *state = HashUtil::mix(hash);

    return static_cast<bsl::size_t>(hash % numBlocks) * k_WORDS_PER_BLOCK;
}

// CLASS METHODS

                                // Aspects

template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
inline
int BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::maxSupportedBdexVersion(int)
{
    return 1;
}

// CREATORS
template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
inline
BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::BloomFilter()
: d_words()
, d_numBits(0)
, d_numHashes(1)
, d_hasher(0)
{
}

template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
inline
BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::BloomFilter(
                                             const allocator_type& allocator)
: d_words(allocator)
, d_numBits(0)
, d_numHashes(1)
, d_hasher(0)
{
}

template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
inline
BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::BloomFilter(
                                             bsl::size_t           numBits,
                                             int                   numHashes,
                                             const allocator_type& allocator)
: d_words(numWordsFor(adjustNumBits(numBits)), 0, allocator)
, d_numBits(adjustNumBits(numBits))
, d_numHashes(numHashes)
, d_hasher(0)
{
    BSLS_ASSERT(0 < numHashes);
    BSLS_ASSERT(BloomFilterUtil::e_BLOCKED != LAYOUT
             || numHashes <= k_BITS_PER_BLOCK);
}

template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
inline
BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::BloomFilter(
                                             bsl::size_t           numBits,
                                             int                   numHashes,
                                             bsl::uint64_t         seed,
                                             const allocator_type& allocator)
: d_words(numWordsFor(adjustNumBits(numBits)), 0, allocator)
, d_numBits(adjustNumBits(numBits))
, d_numHashes(numHashes)
, d_hasher(seed)
{
    BSLS_ASSERT(0 < numHashes);
    BSLS_ASSERT(BloomFilterUtil::e_BLOCKED != LAYOUT
             || numHashes <= k_BITS_PER_BLOCK);
}

template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
inline
BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::BloomFilter(
                                             const BloomFilter&    original,
                                             const allocator_type& allocator)
: d_words(original.d_words, allocator)
, d_numBits(original.d_numBits)
, d_numHashes(original.d_numHashes)
, d_hasher(original.d_hasher)
{
}

template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
inline
BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::BloomFilter(
                bslmf::MovableRef<BloomFilter> original) BSLS_KEYWORD_NOEXCEPT
: d_words(MoveUtil::move(MoveUtil::access(original).d_words))
, d_numBits(MoveUtil::access(original).d_numBits)
, d_numHashes(MoveUtil::access(original).d_numHashes)
, d_hasher(MoveUtil::access(original).d_hasher)
{
    BloomFilter& lvalue = original;

    lvalue.d_words.clear();
    lvalue.d_numBits = 0;
}

template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
inline
BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::BloomFilter(
                                    bslmf::MovableRef<BloomFilter> original,
                                    const allocator_type&          allocator)
: d_words(MoveUtil::move(MoveUtil::access(original).d_words), allocator)
, d_numBits(MoveUtil::access(original).d_numBits)
, d_numHashes(MoveUtil::access(original).d_numHashes)
, d_hasher(MoveUtil::access(original).d_hasher)
{
    BloomFilter& lvalue = original;

    if (lvalue.get_allocator() == allocator) {
        lvalue.d_words.clear();
        lvalue.d_numBits = 0;
    }
}

// MANIPULATORS
template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>&
BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::operator=(const BloomFilter& rhs)
{
    if (this != &rhs) {
        if (d_words.size() == rhs.d_words.size()) {
            // No allocation is needed, so no exception can be thrown.

            d_words     = rhs.d_words;
            d_numBits   = rhs.d_numBits;
            d_numHashes = rhs.d_numHashes;
            d_hasher    = rhs.d_hasher;
        }
        else {
            BloomFilter copy(rhs, get_allocator());
            swap(copy);
        }
    }
    return *this;
}

template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>&
BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::operator=(
                                         bslmf::MovableRef<BloomFilter> rhs)
{
    BloomFilter& lvalue = rhs;

    if (this != &lvalue) {
        if (get_allocator() == lvalue.get_allocator()) {
            BloomFilter other(MoveUtil::move(lvalue));
            swap(other);
        }
        else {
            BloomFilter other(lvalue, get_allocator());
            swap(other);
        }
    }
    return *this;
}

template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>&
BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::operator|=(const BloomFilter& other)
{
    BSLS_ASSERT(d_numBits   == other.d_numBits);
    BSLS_ASSERT(d_numHashes == other.d_numHashes);
    BSLS_ASSERT(d_hasher    == other.d_hasher);

    const bsl::size_t numWords = d_words.size();
    for (bsl::size_t i = 0; i < numWords; ++i) {
        d_words[i] |= other.d_words[i];
    }
    return *this;
}

template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
inline
void BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::clear()
{
    const bsl::size_t numWords = d_words.size();
    for (bsl::size_t i = 0; i < numWords; ++i) {
        d_words[i] = 0;
    }
}

template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
bool BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::insert(const KEY& key)
{
    if (0 == d_numBits) {
        return false;                                                 // RETURN
    }

    const bsl::uint64_t hash    = d_hasher(key);
    bsl::uint64_t       newBits = 0;

    if (BloomFilterUtil::e_BLOCKED == LAYOUT) {
        bsl::uint64_t  state;
        bsl::uint64_t *block   = &d_words[blockProbe(&state, hash)];
        bsl::uint64_t  bits    = state;
        int            numLeft = k_POSITIONS_PER_DRAW;

        for (int i = 0; i < d_numHashes; ++i) {
            const unsigned      position = nextPosition(&bits,
                                                        &numLeft,
                                                        &state);
            bsl::uint64_t&      word     = block[position / k_BITS_PER_WORD];
            const bsl::uint64_t mask     =
                            bsl::uint64_t(1) << (position % k_BITS_PER_WORD);

            newBits |= ~word & mask;
            word    |= mask;
        }
        return 0 != newBits;                                          // RETURN
    }

    bsl::uint64_t index;
    bsl::uint64_t step;
    HashUtil::initProbe(&index, &step, hash, d_numBits);

    for (int i = 0; i < d_numHashes; ++i) {
        bsl::uint64_t&      word =
                         d_words[static_cast<bsl::size_t>(index
                                                          / k_BITS_PER_WORD)];
        const bsl::uint64_t mask =
                               bsl::uint64_t(1) << (index % k_BITS_PER_WORD);

        newBits |= ~word & mask;
        word    |= mask;

        HashUtil::advanceProbe(&index, step, d_numBits);
    }
    return 0 != newBits;
}

template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
inline
void BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::swap(BloomFilter& other)
{
    BSLS_ASSERT(get_allocator() == other.get_allocator());

    d_words.swap(other.d_words);
    bslalg::SwapUtil::swap(&d_numBits,   &other.d_numBits);
    bslalg::SwapUtil::swap(&d_numHashes, &other.d_numHashes);
    bslalg::SwapUtil::swap(&d_hasher,    &other.d_hasher);
}

                                // Aspects

template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
template <class STREAM>
STREAM& BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::bdexStreamIn(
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

    bsls::Types::Uint64 numBits;
    int                 numHashes;
    char                layout;
    bsls::Types::Uint64 seed;

    stream.getUint64(numBits);
    stream.getInt32(numHashes);
    stream.getInt8(layout);
    stream.getUint64(seed);
    if (!stream) {
        return stream;                                                // RETURN
    }

    const bool isBlocked = BloomFilterUtil::e_BLOCKED == LAYOUT;

    if (numHashes < 1
     || static_cast<int>(LAYOUT) != layout
     || numBits > bsl::numeric_limits<bsl::size_t>::max()
     || (isBlocked && 0 != numBits % k_BITS_PER_BLOCK)
     || (isBlocked && numHashes > k_BITS_PER_BLOCK)) {
        stream.invalidate();
        return stream;                                                // RETURN
    }

    // Read the words in chunks, so that the memory allocated is bounded by
    // the size of the data actually present in `stream`, even if `numBits`
    // is corrupt.

    const bsl::size_t   numWords = numWordsFor(numBits);
    WordArray           words(get_allocator());
    bsls::Types::Uint64 buffer[k_STREAM_CHUNK];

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

    const unsigned usedInLastWord = static_cast<unsigned>(numBits
                                                          % k_BITS_PER_WORD);
    if (0 != usedInLastWord
     && 0 != (words.back() >> usedInLastWord)) {
        stream.invalidate();  // bits at and above `numBits` are set
        return stream;                                                // RETURN
    }

    BloomFilter result(static_cast<bsl::size_t>(numBits),
                       numHashes,
                       seed,
                       get_allocator());
    for (bsl::size_t i = 0; i < numWords; ++i) {
        result.d_words[i] = words[i];
    }
    swap(result);

    return stream;
}

// ACCESSORS
template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
double
BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::estimatedFalsePositiveRate() const
{
    if (BloomFilterUtil::e_BLOCKED != LAYOUT || 0 == d_numBits) {
        return BloomFilterUtil::falsePositiveRateFromFill(d_numBits,
                                                          d_numHashes,
                                                          numBitsSet());
                                                                      // RETURN
    }

    // For each block, the probability that `d_numHashes` positions chosen
    // independently at random are all set is `(x / k_BITS_PER_BLOCK)^k`,
    // where `x` is the number of bits of the block that are set.

    const bsl::size_t numBlocks = d_numBits / k_BITS_PER_BLOCK;
    double            sum       = 0.0;

    for (bsl::size_t b = 0; b < numBlocks; ++b) {
        int x = 0;
        for (int w = 0; w < k_WORDS_PER_BLOCK; ++w) {
            x += bdlb::BitUtil::numBitsSet(d_words[b * k_WORDS_PER_BLOCK + w]);
        }

        sum += BloomFilterUtil::falsePositiveRateFromFill(k_BITS_PER_BLOCK,
                                                          d_numHashes,
                                                          x);
    }
    return sum / static_cast<double>(numBlocks);
}

template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
inline
double BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::estimatedNumItems() const
{
    return BloomFilterUtil::estimateNumItems(d_numBits,
                                             d_numHashes,
                                             numBitsSet());
}

template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
inline
bool BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::isBitSet(
                                                       bsl::size_t index) const
{
    BSLS_ASSERT_SAFE(index < d_numBits);

    return 0 != ((d_words[index / k_BITS_PER_WORD]
                                    >> (index % k_BITS_PER_WORD)) & 1);
}

template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
bool BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::mayContain(
                                                          const KEY& key) const
{
    if (0 == d_numBits) {
        return true;                                                  // RETURN
    }

    const bsl::uint64_t hash = d_hasher(key);

    if (BloomFilterUtil::e_BLOCKED == LAYOUT) {
        bsl::uint64_t        state;
        const bsl::uint64_t *block   = &d_words[blockProbe(&state, hash)];
        bsl::uint64_t        bits    = state;
        int                  numLeft = k_POSITIONS_PER_DRAW;

        for (int i = 0; i < d_numHashes; ++i) {
            const unsigned      position = nextPosition(&bits,
                                                        &numLeft,
                                                        &state);
            const bsl::uint64_t word     = block[position / k_BITS_PER_WORD];

            if (0 == ((word >> (position % k_BITS_PER_WORD)) & 1)) {
                return false;                                         // RETURN
            }
        }
        return true;                                                  // RETURN
    }

    bsl::uint64_t index;
    bsl::uint64_t step;
    HashUtil::initProbe(&index, &step, hash, d_numBits);

    for (int i = 0; i < d_numHashes; ++i) {
        const bsl::uint64_t word =
                         d_words[static_cast<bsl::size_t>(index
                                                          / k_BITS_PER_WORD)];

        if (0 == ((word >> (index % k_BITS_PER_WORD)) & 1)) {
            return false;                                             // RETURN
        }

        HashUtil::advanceProbe(&index, step, d_numBits);
    }
    return true;
}

template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
inline
bsl::size_t BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::numBits() const
{
    return d_numBits;
}

template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
bsl::size_t BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::numBitsSet() const
{
    bsl::size_t       count    = 0;
    const bsl::size_t numWords = d_words.size();
    for (bsl::size_t i = 0; i < numWords; ++i) {
        count += bdlb::BitUtil::numBitsSet(d_words[i]);
    }
    return count;
}

template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
inline
int BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::numHashes() const
{
    return d_numHashes;
}

template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
inline
bsl::uint64_t BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::seed() const
{
    return d_hasher.seed();
}

                                  // Aspects

template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
template <class STREAM>
STREAM& BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::bdexStreamOut(
                                                  STREAM& stream,
                                                  int     version) const
{
    switch (version) {
      case 1: {
        stream.putUint64(d_numBits);
        stream.putInt32(d_numHashes);
        stream.putInt8(static_cast<int>(LAYOUT));
        stream.putUint64(d_hasher.seed());

        bsls::Types::Uint64 buffer[k_STREAM_CHUNK];
        const bsl::size_t   numWords = d_words.size();

        for (bsl::size_t done = 0; done < numWords; ) {
            const bsl::size_t remaining = numWords - done;
            const int         chunk     = remaining < k_STREAM_CHUNK
                                        ? static_cast<int>(remaining)
                                        : static_cast<int>(k_STREAM_CHUNK);

            for (int i = 0; i < chunk; ++i) {
                buffer[i] = d_words[done + i];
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

template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
inline
typename BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::allocator_type
BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::get_allocator() const
{
    return d_words.get_allocator();
}

template <class KEY, class HASH_ALGORITHM, BloomFilterUtil::Layout LAYOUT>
bsl::ostream& BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>::print(
                                            bsl::ostream& stream,
                                            int           level,
                                            int           spacesPerLevel) const
{
    if (stream.bad()) {
        return stream;                                                // RETURN
    }

    bslim::Printer printer(&stream, level, spacesPerLevel);
    printer.start();
    printer.printAttribute("numBits",    d_numBits);
    printer.printAttribute("numHashes",  d_numHashes);
    printer.printAttribute("seed",       d_hasher.seed());
    printer.printAttribute("numBitsSet", numBitsSet());
    printer.end();

    return stream;
}

}  // close package namespace

// FREE OPERATORS
template <class                          KEY,
          class                          HASH_ALGORITHM,
          bdlsk::BloomFilterUtil::Layout LAYOUT>
inline
bool bdlsk::operator==(const BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>& lhs,
                       const BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>& rhs)
{
    return lhs.d_numBits   == rhs.d_numBits
        && lhs.d_numHashes == rhs.d_numHashes
        && lhs.d_hasher    == rhs.d_hasher
        && lhs.d_words     == rhs.d_words;
}

template <class                          KEY,
          class                          HASH_ALGORITHM,
          bdlsk::BloomFilterUtil::Layout LAYOUT>
inline
bool bdlsk::operator!=(const BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>& lhs,
                       const BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>& rhs)
{
    return !(lhs == rhs);
}

template <class                          KEY,
          class                          HASH_ALGORITHM,
          bdlsk::BloomFilterUtil::Layout LAYOUT>
inline
bsl::ostream& bdlsk::operator<<(
                      bsl::ostream&                                   stream,
                      const BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>& filter)
{
    return filter.print(stream, 0, -1);
}

// FREE FUNCTIONS
template <class                          KEY,
          class                          HASH_ALGORITHM,
          bdlsk::BloomFilterUtil::Layout LAYOUT>
void bdlsk::swap(BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>& a,
                 BloomFilter<KEY, HASH_ALGORITHM, LAYOUT>& b)
{
    typedef BloomFilter<KEY, HASH_ALGORITHM, LAYOUT> Filter;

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
