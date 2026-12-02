// bdlc_perfecthashmap.h                                              -*-C++-*-
#ifndef INCLUDED_BDLC_PERFECTHASHMAP
#define INCLUDED_BDLC_PERFECTHASHMAP

#include <bsls_ident.h>
BSLS_IDENT("$Id: $")

//@PURPOSE: Provide a static map indexed by a minimal perfect hash function.
//
//@CLASSES:
//  bdlc::PerfectHashMap: build-once map using a minimal perfect hash function
//
//@SEE_ALSO: bdlc_flathashmap, bdlc_hashtable, bslh_seededhash
//
//@DESCRIPTION: This component defines a single class template,
// `bdlc::PerfectHashMap`, a read-only associative container that is built
// *once* from a fixed set of unique keys (and their associated values), and
// that thereafter supports lookup by key in guaranteed constant time.  Unlike
// an ordinary hash table, a `bdlc::PerfectHashMap` never has collisions: the
// map computes, when it is built, a *minimal* *perfect* *hash* *function*
// (MPHF) that maps each of the `n` stored keys to a distinct slot in the range
// `[0, n)`.  A lookup therefore costs one hash of the key, one read of a
// small, compact table of per-bucket "pilot" values, the computation of the
// slot, a comparison of a one-byte tag stored for the slot, and (unless the
// tag differs) one key comparison.  The stored keys are retained, so that a
// lookup of a key that is *not* in the map is reliably rejected (an MPHF, by
// itself, maps every possible key to *some* slot).
//
// Because the slots are exactly `[0, n)`, `indexOf` gives each stored key a
// dense, stable index (for the lifetime of the built map), which can be used
// to index parallel arrays of additional per-key data.
//
///When to Use `bdlc::PerfectHashMap`
///----------------------------------
// Use a `bdlc::PerfectHashMap` when the set of keys is fixed (built once,
// e.g., at startup) and then looked up many times, and one or more of the
// following matter:
//
// * Memory: it uses about half the memory of `bdlc::FlatHashMap` and a third
//   of `bsl::unordered_map` for small entries (see {Performance}).
// * Lookup speed for keys that are costly to hash or compare (e.g., strings):
//   it is within about 25% of `bdlc::FlatHashMap` for both present and
//   absent keys, and faster than both it and `bsl::unordered_map` for hits
//   in large maps.
// * A dense index for each key (see `indexOf`).
//
// Prefer `bdlc::FlatHashMap` if the set of keys changes after it is built
// (a `bdlc::PerfectHashMap` can only be rebuilt from scratch, which is
// several times slower than inserting the keys into a `bdlc::FlatHashMap`),
// or if the fastest possible lookup of small integral keys is required
// (`bdlc::FlatHashMap` is about 2 times faster for those).
//
// Typical uses of `bdlc::PerfectHashMap` are static lookup tables, such as
// symbol and enumerator name tables, and configuration keys that are loaded
// once and then queried many times.
//
// An instantiation of `bdlc::PerfectHashMap` is an allocator-aware,
// value-semantic type whose salient attributes are the set of (key, value)
// pairs it contains, without regard to order.  The hashing seed, the internal
// tables, the order of iteration, and the allocator are not salient
// attributes.  In particular, when comparing two `bdlc::PerfectHashMap`
// objects for equality, keys are compared with the (template parameter)
// `EQUAL` functor and values are compared with `operator==`.
//
///The PTHash Algorithm
///--------------------
// The minimal perfect hash function is computed using the PTHash algorithm,
// described in:
//
// * G. E. Pibiri, R. Trani, "PTHash: Revisiting FCH Minimal Perfect
//   Hashing", Proceedings of the 44th International ACM SIGIR Conference on
//   Research and Development in Information Retrieval (SIGIR '21), 2021.
//
// PTHash is a refinement of the FCH algorithm (E. A. Fox, Q. F. Chen, L. S.
// Heath, "A Faster Algorithm for Constructing Minimal Perfect Hash Functions",
// SIGIR '92).  Each key `x` is first hashed (with a seeded `bslh` hashing
// algorithm, see {Seeding and Build Failure}) to a 64-bit hash code `h(x)`.
// The build then proceeds as follows:
//
// 1. The keys are distributed among `B = ceil(c * n / log2(n))` buckets
//    (where `c == 7`) using a *skewed* bucket assignment: approximately 60% of
//    the keys are mapped to the first 30% of the buckets ("dense" buckets),
//    and the remaining keys to the other 70% ("sparse" buckets).
// 2. The buckets are processed in order of non-increasing size.  For each
//    bucket, a *pilot* value `k` (an integer `0, 1, 2, ...`) is searched for
//    such that the positions `p(x) = (h2(x) XOR hash(k)) mod m` of all keys
//    `x` in the bucket are distinct and not yet taken by a key of a
//    previously processed bucket, where `h2` is a second hash code derived
//    from `h` and `m` is the table size.  The first such `k` is recorded as
//    the bucket's pilot, and the positions are marked as taken.
//    The remainder `mod m` is computed without a division instruction, from
//    the low 32 bits of `h2(x) XOR hash(k)` (D. Lemire et al., "Faster
//    Remainder by Direct Computation", 2019), so `n` is limited to about
//    `4.25 * 10^9` keys.
// 3. The table size, `m`, is `n / alpha` (rounded down, then rounded up to
//    an odd number), with a load factor `alpha == 0.99`; a small amount of
//    slack greatly speeds up the search for the pilots of the last (small)
//    buckets.  (Unlike PTHash, the table size is never a power of two: with
//    `m == 2^k`, two keys of a bucket whose hash codes agree in their low `k`
//    bits would collide for every pilot.)  To make the function
//    *minimal*, each of the (at most `m - n`) taken positions `p >= n` is
//    remapped to one of the positions in `[0, n)` that was left free, using
//    a small remapping table (PTHash encodes this table with Elias-Fano; this
//    implementation uses a `bdlc::PackedIntArray`).
//
// The pilot values (most of which are small) are stored in a
// `bdlc::PackedIntArray`, so the function itself typically occupies only a
// few bits per key in addition to the stored (key, value) pairs.  Evaluating
// the function for a key `x` requires: computing `h(x)`, computing the bucket
// of `x`, reading that bucket's pilot `k`, computing `p(x)`, and (only if
// `p(x) >= n`) one read of the remapping table.
//
// The keys are stored contiguously, in *slot* order: the key that the MPHF
// maps to slot `i` is the `i`th element of the iteration sequence.
//
///Seeding and Build Failure
///-------------------------
// The keys are hashed with the (template parameter) `HASH_ALGORITHM`, which
// must be a *seeded* `bslh` hashing algorithm (see `bslh_seededhash`), by
// default `bslh::DefaultSeededHashAlgorithm`.  For reproducibility, the seeds
// are *not* random: a build attempt is made using the first seed of a fixed,
// deterministic sequence of seeds, and the build is retried with the next
// seed of the sequence if the attempt fails.  Hence, building a
// `PerfectHashMap` from the same sequence of keys always produces the same
// function and the same iteration order (for a given `HASH_ALGORITHM`, on a
// given platform).
//
// An attempt can fail only if two distinct keys have identical 64-bit hash
// codes, or if the pilot search for some bucket is unsuccessful (the search
// is abandoned after `2^20` candidate pilots), both of which are
// extraordinarily improbable for a well-behaved hashing algorithm.  After 32
// unsuccessful attempts, `build` gives up and reports failure.  Two keys
// that compare equal (using `EQUAL`) always have the same hash code; a build
// from a sequence of keys containing such duplicates is rejected immediately,
// without retrying.
//
// Note that, as the seeds are deterministic, an adversary that controls the
// set of keys could, in principle, choose keys that defeat every seed of the
// sequence.  As a `PerfectHashMap` is built from a static, trusted set of
// keys, and a failed build is reported (and has no effect on the map), this
// is not considered a concern.
//
///Hashing Integral Keys
///---------------------
// As an optimization, if `KEY` is an integral type of at most 8 bytes and
// `HASH_ALGORITHM` is the default, `bslh::DefaultSeededHashAlgorithm`, keys
// are not hashed with `HASH_ALGORITHM`.  Instead, the hash code of a key `k`
// is `mix(k ^ s)`, where `s` is a 64-bit word of the seed and `mix` is the
// bijective `splitmix64` finalizer.  This has about half the latency of
// `bslh::DefaultSeededHashAlgorithm` for such keys, and, as `mix` is a
// bijection, distinct keys never have identical hash codes.  The behavior of
// the map is otherwise unchanged.  To hash integral keys with
// `bslh::DefaultSeededHashAlgorithm` (or any other algorithm), specify a
// different `HASH_ALGORITHM` (e.g., `bslh::WyHashIncrementalAlgorithm`).
//
///Requirements on `KEY`, `VALUE`, `HASH_ALGORITHM`, and `EQUAL`
///-------------------------------------------------------------
// The (template parameter) types `KEY` and `VALUE` must be copy-constructible.
// `operator==` (for `PerfectHashMap`) additionally requires that `VALUE` be
// equality-comparable, and `print` and `operator<<` require that both `KEY`
// and `VALUE` be printable by `bslim::Printer`.
//
// `HASH_ALGORITHM` must meet the requirements of a seeded hashing algorithm
// (see {`bslh_seededhash`}): it must declare a `k_SEED_LENGTH` enumerator
// and a constructor taking a `const char *` addressing `k_SEED_LENGTH` bytes
// of seed, and it must support the `bslh` protocol (`operator()(const void
// *, size_t)` and `computeHash()`) such that `hashAppend(algorithm, key)` is
// well-formed for a `key` of type `KEY` (found either by argument-dependent
// lookup or in namespace `bslh`).  `computeHash` must return an unsigned
// integral type of at most 64 bits.
//
// `EQUAL` must be a default- and copy-constructible functor such that the
// following is well-formed for objects `key1` and `key2` of type `KEY`:
// ```
// EQUAL equal;
// bool  result = equal(key1, key2);
// ```
// where `equal` defines an equivalence relation on keys.  Two keys that are
// equivalent according to `EQUAL` must produce identical hash codes (i.e.,
// `EQUAL` and `hashAppend` must be consistent).
//
///Iterator, Pointer, and Reference Invalidation
///---------------------------------------------
// A successful `build`, `clear`, assignment, or `swap` invalidates all
// iterators, pointers, and references into a `PerfectHashMap`.  A `build`
// that fails does not invalidate them.  No other operation invalidates them.
//
///Exception Safety
///----------------
// A `bdlc::PerfectHashMap` is exception neutral.  The `build` manipulators,
// copy assignment, and the free `swap` function (when the two maps have
// different allocators) provide the strong exception guarantee (see
// {`bsldoc_glossary`|Strong Guarantee}): if an exception is thrown, the map
// is left unchanged.  `clear`, the member `swap`, and all accessors do not
// throw.
//
///Thread Safety
///-------------
// `bdlc::PerfectHashMap` is *const* *thread-safe*: once a map is built, it is
// safe to look up keys (and to otherwise access the map through `const`
// methods) concurrently from multiple threads, provided no thread modifies
// the map.  It is not safe to access or modify a map in one thread while
// another thread modifies the same map.
//
///Performance
///-----------
// A `bdlc::PerfectHashMap` is intended for a set of keys that is built once
// and then looked up many times.  Compared to `bdlc::FlatHashMap` and
// `bsl::unordered_map`, it uses the least memory: there are no empty slots,
// and the function and the per-slot tags add only about 1 to 2 bytes per key
// (e.g., 18 bytes per `(Uint64, int)` entry, against 22 to 36 for
// `bdlc::FlatHashMap` and 50 to 62 for `bsl::unordered_map`).  Building is
// several times slower than inserting the same keys into a
// `bdlc::FlatHashMap`.
//
// A lookup computes one seeded hash of the key, selects a bucket, reads that
// bucket's pilot, computes the slot (using multiplications, not divisions),
// compares a one-byte tag, and only then compares the key in the slot.  Each
// step depends on the one before it, so lookup time is dominated by the
// latency of this chain, of which the seeded hash is the largest part.
// Consequently, the relative speed depends on the cost of hashing the key.
// Measured with `-O2` on an ARM64 machine, with 100 to 1,000,000 keys
// (lookup times in nanoseconds, for `bdlc::PerfectHashMap`,
// `bdlc::FlatHashMap`, and `bsl::unordered_map`, respectively):
//
// * For `bsl::string` keys, whose hash is expensive relative to the rest of
//   the lookup, hits take 56/44/40 ns with 100 keys, 64/53/64 ns with
//   10,000 keys, and 390/433/592 ns with 1,000,000 keys.  Most misses are
//   rejected by the tag without accessing the stored key, so they take
//   about as long as with `bdlc::FlatHashMap` (42/36/49 ns with 10,000
//   keys, and 59/52/377 ns with 1,000,000 keys).
// * For `Uint64` keys (hashed with a fast path, see {Hashing Integral
//   Keys}), hits are about 2 times slower than with `bdlc::FlatHashMap`,
//   which hashes such keys with a single multiplication, and 1.3 to 1.8
//   times slower than with `bsl::unordered_map` (15/7/8 ns with 100 keys,
//   and 40/21/32 ns with 1,000,000 keys).  Misses take 16/17/17 ns with
//   100 keys, and 15/8/38 ns with 1,000,000 keys.
//
// The test driver's case -1 compares `bdlc::PerfectHashMap` with
// `bsl::unordered_map`.  Use a `bdlc::PerfectHashMap` for a fixed set of
// keys when memory matters, or when its keys are expensive to hash and
// compare (such as strings); prefer `bdlc::FlatHashMap` for integral keys
// when lookup speed matters most.
//
///Usage
///-----
// In this section we show intended use of this component.
//
///Example 1: A Static Table of Currency Attributes
/// - - - - - - - - - - - - - - - - - - - - - - - -
// Suppose we need to look up the number of decimal places (the "minor unit")
// of a currency given its three-letter ISO 4217 code.  The set of currencies
// that our application supports is fixed when the application starts, and is
// queried many times, so a `bdlc::PerfectHashMap` is a good fit.
//
// First, we define the data from which our table is built:
// ```
// struct CurrencyData {
//     const char *d_code;        // ISO 4217 alphabetic code
//     int         d_minorUnits;  // number of decimal places
// };
//
// static const CurrencyData currencyData[] = {
//     { "USD", 2 }, { "EUR", 2 }, { "JPY", 0 }, { "GBP", 2 },
//     { "CHF", 2 }, { "KWD", 3 }, { "BHD", 3 }, { "CLF", 4 },
//     { "KRW", 0 }, { "INR", 2 }, { "CAD", 2 }, { "AUD", 2 },
// };
//
// const bsl::size_t numCurrencies = sizeof  currencyData
//                                 / sizeof *currencyData;
// ```
// Then, we define the type of our table.  As the currency codes are string
// literals having static storage duration, we can use `bsl::string_view` as
// the key type, so that neither the keys nor lookups allocate memory:
// ```
// typedef bdlc::PerfectHashMap<bsl::string_view, int> CurrencyTable;
// ```
// Next, we gather the data into a sequence of (key, value) pairs:
// ```
// bslma::TestAllocator oa("object", veryVeryVeryVerbose);
//
// bsl::vector<CurrencyTable::value_type> entries(&oa);
// for (bsl::size_t i = 0; i < numCurrencies; ++i) {
//     entries.push_back(CurrencyTable::value_type(
//                                             currencyData[i].d_code,
//                                             currencyData[i].d_minorUnits));
// }
// ```
// Then, we create an empty table, and build it from the sequence.  `build`
// returns 0 on success; it would fail if, for example, the sequence contained
// the same currency code twice:
// ```
// CurrencyTable table(&oa);
//
// int rc = table.build(entries.begin(), entries.end());
// assert(0             == rc);
// assert(numCurrencies == table.size());
// ```
// Now, we look up the minor units of a few currencies.  `find` returns the
// address of the value associated with a key, or 0 if the key is not in the
// table:
// ```
// const int *minorUnits = table.find("KWD");
// assert(minorUnits);
// assert(3 == *minorUnits);
//
// assert(0 == *table.find("JPY"));
// assert(2 == *table.find("USD"));
// ```
// Notice that a code that is not in the table is reliably rejected, even
// though the perfect hash function maps it to *some* slot of the table:
// ```
// assert(0 == table.find("XYZ"));
// assert(false == table.contains("usd"));
// ```
// Finally, we observe that each currency occupies a distinct slot, and that
// iteration visits each of the (key, value) pairs exactly once, in slot
// order:
// ```
// int total = 0;
// for (CurrencyTable::const_iterator it  = table.begin();
//                                    it != table.end();
//                                    ++it) {
//     assert(&it->second == table.find(it->first));
//     total += it->second;
// }
// assert(25 == total);
// ```

#include <bdlscm_version.h>

#include <bdlc_packedintarray.h>

#include <bslalg_hasstliterators.h>
#include <bslalg_swaputil.h>

#include <bslh_defaultseededhashalgorithm.h>
#include <bslh_hash.h>

#include <bslim_printer.h>

#include <bslma_bslallocator.h>
#include <bslma_usesbslmaallocator.h>

#include <bslmf_integralconstant.h>
#include <bslmf_isintegral.h>
#include <bslmf_issame.h>
#include <bslmf_movableref.h>
#include <bslmf_nestedtraitdeclaration.h>

#include <bsls_assert.h>
#include <bsls_compilerfeatures.h>
#include <bsls_keyword.h>
#include <bsls_platform.h>
#include <bsls_types.h>

#include <bslstl_equalto.h>

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
#include <bsl_initializer_list.h>
#endif
#include <bsl_cstddef.h>
#include <bsl_cstring.h>
#include <bsl_ostream.h>
#include <bsl_utility.h>
#include <bsl_vector.h>

#if defined(BSLS_PLATFORM_CMP_MSVC) && defined(BSLS_PLATFORM_CPU_64_BIT)
#include <intrin.h>  // `__umulh`
#endif

namespace BloombergLP {
namespace bdlc {

// FORWARD DECLARATIONS
template <class KEY,
          class VALUE,
          class HASH_ALGORITHM = bslh::DefaultSeededHashAlgorithm,
          class EQUAL          = bsl::equal_to<KEY> >
class PerfectHashMap;

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
bool operator==(const PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>& lhs,
                const PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>& rhs);

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
bool operator!=(const PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>& lhs,
                const PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>& rhs);

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
void swap(PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>& a,
          PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>& b);

                         // ========================
                         // class PerfectHashMap_Imp
                         // ========================

/// This component-private, allocator-aware mechanism implements a minimal
/// perfect hash function (MPHF), computed with the PTHash algorithm, over a
/// set of distinct 64-bit hash codes.  Once built from `n` distinct hash
/// codes, `slot` maps each of those hash codes to a distinct value in
/// `[0, n)`.  `slot` maps any other hash code to an unspecified value in
/// `[0, n)`.  The hash codes are used directly to select buckets, so they
/// must be uniformly distributed (e.g., the output of `mix`) for the build
/// to succeed with high probability.  This class is not intended for direct
/// use by clients.
class PerfectHashMap_Imp {

    // PRIVATE TYPES
    typedef bsls::Types::Uint64 Uint64;

    // DATA
    PackedIntArray<Uint64> d_pilots;           // pilot value for each bucket

    PackedIntArray<Uint64> d_remap;            // for each position
                                               // `p >= d_numKeys`, the free
                                               // slot `< d_numKeys` to which
                                               // `p` is remapped

    Uint64                 d_numKeys;          // number of hash codes, `n`

    Uint64                 d_tableSize;        // number of positions, `m`

    Uint64                 d_numBuckets;       // number of buckets, `B`

    Uint64                 d_numDenseBuckets;  // number of dense buckets

    Uint64                 d_tableSizeMultiplier;
                                               // `fastModMultiplier` of
                                               // `d_tableSize`

    Uint64                 d_denseMultiplier;  // `fastModMultiplier` of
                                               // `d_numDenseBuckets`

    Uint64                 d_sparseMultiplier; // `fastModMultiplier` of the
                                               // number of sparse buckets

    // NOT IMPLEMENTED
    PerfectHashMap_Imp& operator=(const PerfectHashMap_Imp&);

  public:
    // PUBLIC TYPES
    typedef bsl::allocator<> allocator_type;

    /// Enumerate the status values returned by `build`.
    enum BuildStatus {
        e_SUCCESS              = 0,  // the function was built
        e_HASH_COLLISION       = 1,  // two hash codes are identical
        e_PILOT_SEARCH_FAILURE = 2   // no pilot found for some bucket
    };

    // PUBLIC CLASS DATA

    /// The number of buckets per `log2(n)` keys (the PTHash `c` parameter).
    static const Uint64 k_BUCKETS_FACTOR = 7;

    /// The (exclusive) upper bound on the pilot values searched for each
    /// bucket before a build attempt is abandoned.
    static const Uint64 k_MAX_PILOT = 1u << 20;

    /// Hash codes less than this threshold (approximately `0.6 * 2^64`) are
    /// mapped to the dense buckets.
    static const Uint64 k_DENSE_THRESHOLD = 0x9999999999999999ULL;

    /// The maximum number of hash codes from which a function can be built:
    /// the largest `n` for which the table size is less than `2^32`, as
    /// required by `fastMod`.
    static const Uint64 k_MAX_NUM_KEYS = 4252017623ULL;

    // TRAITS
    BSLMF_NESTED_TRAIT_DECLARATION(PerfectHashMap_Imp,
                                   bslma::UsesBslmaAllocator);

    // CLASS METHODS

    /// Return the bucket, in `[0, numBuckets)`, of the specified `hash`
    /// using the PTHash skewed bucket assignment, where the specified
    /// `numBuckets` is the total number of buckets and the specified
    /// `numDenseBuckets` is the number of dense buckets.  The bucket is
    /// selected by the low 32 bits of `hash` (see `fastMod`); whether it is
    /// dense depends on the high bits.  The behavior is undefined unless
    /// `numDenseBuckets < numBuckets` and `numBuckets < 2^32`.
    static Uint64 bucket(Uint64 hash,
                         Uint64 numBuckets,
                         Uint64 numDenseBuckets);

    /// Return `bucket(hash, numBuckets, numDenseBuckets)` for the specified
    /// `hash`, `numBuckets`, and `numDenseBuckets`, using the specified
    /// `denseMultiplier` and `sparseMultiplier`.  The behavior is undefined
    /// unless `numDenseBuckets < numBuckets`, `numBuckets < 2^32`,
    /// `denseMultiplier == fastModMultiplier(numDenseBuckets)` (or
    /// `0 == numDenseBuckets`), and
    /// `sparseMultiplier == fastModMultiplier(numBuckets - numDenseBuckets)`.
    static Uint64 bucket(Uint64 hash,
                         Uint64 numBuckets,
                         Uint64 numDenseBuckets,
                         Uint64 denseMultiplier,
                         Uint64 sparseMultiplier);

    /// Return `(value mod 2^32) mod divisor` for the specified `value` and
    /// `divisor`, computed without a division instruction using the
    /// specified `multiplier` (D. Lemire, O. Kaser, N. Kurz, "Faster
    /// Remainder by Direct Computation", Software: Practice and Experience
    /// 49(6), 2019).  The behavior is undefined unless `0 < divisor`,
    /// `divisor < 2^32`, and `multiplier == fastModMultiplier(divisor)`.
    static Uint64 fastMod(Uint64 value, Uint64 divisor, Uint64 multiplier);

    /// Return the multiplier to pass to `fastMod` for the specified
    /// `divisor`.  The behavior is undefined unless `0 < divisor` and
    /// `divisor < 2^32`.
    static Uint64 fastModMultiplier(Uint64 divisor);

    /// Return the result of applying a bijective, avalanching mixing
    /// function (the `splitmix64` finalizer) to the specified `value`.
    static Uint64 mix(Uint64 value);

    /// Return the position, in `[0, tableSize)`, of a key having the
    /// specified `mixedHash` (i.e., `mix(h)` for the key's hash code `h`)
    /// in a bucket having the specified `pilot`, where the specified
    /// `tableSize` is the number of positions.  Only the low 32 bits of the
    /// combination of `mixedHash` and `pilot` are used (see `fastMod`).  The
    /// behavior is undefined unless `0 < tableSize` and `tableSize < 2^32`.
    static Uint64 position(Uint64 mixedHash, Uint64 pilot, Uint64 tableSize);

    /// Return `position(mixedHash, pilot, tableSize)` for the specified
    /// `mixedHash`, `pilot`, and `tableSize`, using the specified
    /// `tableSizeMultiplier`.  The behavior is undefined unless
    /// `0 < tableSize`, `tableSize < 2^32`, and
    /// `tableSizeMultiplier == fastModMultiplier(tableSize)`.
    static Uint64 position(Uint64 mixedHash,
                           Uint64 pilot,
                           Uint64 tableSize,
                           Uint64 tableSizeMultiplier);

    /// Return the high 64 bits of the 128-bit product of the specified `a`
    /// and `b`.
    static Uint64 multiplyHigh(Uint64 a, Uint64 b);

    // CREATORS

    /// Create an empty function (for which `numKeys() == 0`).  Optionally
    /// specify an `allocator` used to supply memory.  If `allocator` is not
    /// specified, the currently installed default allocator is used.
    explicit PerfectHashMap_Imp(
                           const allocator_type& allocator = allocator_type());

    /// Create a function having the same value as the specified `original`
    /// function.  Optionally specify an `allocator` used to supply memory.
    /// If `allocator` is not specified, the currently installed default
    /// allocator is used.
    PerfectHashMap_Imp(const PerfectHashMap_Imp& original,
                       const allocator_type&     allocator = allocator_type());

    /// Destroy this object.
    ~PerfectHashMap_Imp();

    // MANIPULATORS

    /// Build into this object a minimal perfect hash function over the
    /// specified `numHashes` hash codes in the array at the specified
    /// `hashes`.  Return `e_SUCCESS` on success.  If two or more of the hash
    /// codes are identical, return `e_HASH_COLLISION` and load into the
    /// specified `collisions` the indices (into `hashes`) of every hash code
    /// that is identical to some other hash code, sorted by hash code (so
    /// that the indices of identical hash codes are adjacent) and, within a
    /// group of identical hash codes, by index.  Otherwise, if the pilot
    /// search fails for some bucket, return `e_PILOT_SEARCH_FAILURE`.  If
    /// the build is unsuccessful (or an exception is thrown) this object is
    /// unchanged.  The behavior is undefined unless `hashes` refers to an
    /// array of at least `numHashes` elements (`hashes` may be 0 if
    /// `numHashes` is 0), and `numHashes <= k_MAX_NUM_KEYS`.
    int build(bsl::vector<bsl::size_t> *collisions,
              const Uint64             *hashes,
              bsl::size_t               numHashes);

    /// Reset this object to the empty function (for which `numKeys() ==
    /// 0`).
    void reset();

    /// Efficiently exchange the value of this object with the value of the
    /// specified `other` object.  This method provides the no-throw
    /// exception-safety guarantee.  The behavior is undefined unless this
    /// object was created with the same allocator as `other`.
    void swap(PerfectHashMap_Imp& other);

    // ACCESSORS

    /// Return the allocator used by this object to supply memory.
    allocator_type get_allocator() const;

    /// Return the number of buckets of this function.
    Uint64 numBuckets() const;

    /// Return the number of hash codes from which this function was built.
    Uint64 numKeys() const;

    /// Return the slot in `[0, numKeys())` to which this function maps the
    /// specified `hash`.  The behavior is undefined unless
    /// `0 < numKeys()`.
    bsl::size_t slot(Uint64 hash) const;

    /// Return the number of positions (before remapping) of this function.
    Uint64 tableSize() const;
};

                            // ====================
                            // class PerfectHashMap
                            // ====================

/// This class template implements a value-semantic, read-only associative
/// container, built once from a sequence of (key, value) pairs having
/// unique keys of (template parameter) type `KEY` and values of (template
/// parameter) type `VALUE`, in which the keys are indexed by a minimal
/// perfect hash function computed with the PTHash algorithm.  The
/// (template parameter) type `HASH_ALGORITHM` is the seeded `bslh` hashing
/// algorithm used to hash keys, and the (template parameter) type `EQUAL`
/// is a functor providing the equivalence relation on keys.  See
/// {Requirements on `KEY`, `VALUE`, `HASH_ALGORITHM`, and `EQUAL`}.
template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
class PerfectHashMap {

  public:
    // PUBLIC TYPES
    typedef KEY                                   key_type;
    typedef VALUE                                 mapped_type;
    typedef bsl::pair<const KEY, VALUE>           value_type;
    typedef bsl::size_t                           size_type;
    typedef bsl::ptrdiff_t                        difference_type;
    typedef EQUAL                                 key_equal;
    typedef const value_type&                     reference;
    typedef const value_type&                     const_reference;
    typedef const value_type                     *pointer;
    typedef const value_type                     *const_pointer;
    typedef bsl::allocator<>                      allocator_type;

  private:
    // PRIVATE TYPES
    typedef bsls::Types::Uint64                   Uint64;
    typedef bsl::vector<value_type>               Entries;

  public:
    // PUBLIC TYPES
    typedef typename Entries::const_iterator      iterator;
    typedef typename Entries::const_iterator      const_iterator;

    /// Enumerate the status values returned by `build`.
    enum BuildStatus {
        e_SUCCESS       = 0,  // the map was built
        e_DUPLICATE_KEY = 1,  // the input contains two equivalent keys
        e_BUILD_FAILURE = 2   // no perfect hash function could be found
    };

    // PUBLIC CLASS DATA

    /// The maximum number of seeds that `build` tries before reporting
    /// `e_BUILD_FAILURE`.
    static const int k_MAX_BUILD_ATTEMPTS = 32;

  private:
    // PRIVATE CLASS DATA

    /// The length, in bytes, of the seed of `HASH_ALGORITHM`.
    static const bsl::size_t k_SEED_LENGTH = HASH_ALGORITHM::k_SEED_LENGTH;

    /// `true` if keys are hashed with `mix(key ^ seed)` instead of with
    /// `HASH_ALGORITHM` (see {Hashing Integral Keys}).
    static const bool k_USE_INTEGER_HASH =
               bsl::is_integral<KEY>::value
            && sizeof(KEY) <= sizeof(Uint64)
            && bsl::is_same<HASH_ALGORITHM,
                            bslh::DefaultSeededHashAlgorithm>::value
            && sizeof(Uint64) <= k_SEED_LENGTH;

    // DATA
    Entries            d_entries;               // (key, value) pairs, in
                                                // slot order

    bsl::vector<unsigned char>
                       d_tags;                  // `tagOf` the hash code of
                                                // the key in each slot

    PerfectHashMap_Imp d_function;              // minimal perfect hash
                                                // function over the hash
                                                // codes of the keys

    char               d_seed[k_SEED_LENGTH];   // seed for `HASH_ALGORITHM`

    EQUAL              d_equal;                 // key equivalence functor

    // FRIENDS
    friend bool operator==<>(const PerfectHashMap&, const PerfectHashMap&);

    // PRIVATE CLASS METHODS

    /// Load into the specified `seed` the `k_SEED_LENGTH` bytes of the seed
    /// for the specified (zero-based) build `attempt`.
    static void loadSeed(char *seed, int attempt);

    /// Return the hash code of the specified `key` computed using the
    /// specified `seed` (an array of `k_SEED_LENGTH` bytes).
    static Uint64 hashKey(const KEY& key, const char *seed);

    /// Return the hash code of the specified `key` computed with
    /// `HASH_ALGORITHM` using the specified `seed`.
    static Uint64 hashKeyImp(const KEY&       key,
                             const char      *seed,
                             bsl::false_type);

    /// Return `mix(k ^ s)`, where `k` is the value of the specified integral
    /// `key` converted to `Uint64` and `s` is the first 8 bytes of the
    /// specified `seed`.
    static Uint64 hashKeyImp(const KEY&       key,
                             const char      *seed,
                             bsl::true_type);

    /// Return the one-byte tag of the specified `hash`, which is compared
    /// before the key in a slot so that most lookups of absent keys don't
    /// access the key.  The tag uses bits 32 to 39 of `hash`, which are not
    /// used to select the slot.
    static unsigned char tagOf(Uint64 hash);

    // PRIVATE ACCESSORS

    /// Return the address of the entry of this map whose key is equivalent
    /// to the specified `key`, or 0 if there is no such entry.
    const value_type *findEntry(const KEY& key) const;

  public:
    // TRAITS
    BSLMF_NESTED_TRAIT_DECLARATION(PerfectHashMap, bslma::UsesBslmaAllocator);
    BSLMF_NESTED_TRAIT_DECLARATION(PerfectHashMap, bslalg::HasStlIterators);

    // CREATORS

    /// Create an empty `PerfectHashMap` object.  Optionally specify an
    /// `allocator` used to supply memory.  If `allocator` is not specified,
    /// the currently installed default allocator is used.
    PerfectHashMap();
    explicit PerfectHashMap(const allocator_type& allocator);

    /// Create a `PerfectHashMap` object built from the (key, value) pairs in
    /// the input iterator range specified by `first` through `last`
    /// (including `first`, excluding `last`).  Optionally specify an
    /// `allocator` used to supply memory.  If `allocator` is not specified,
    /// the currently installed default allocator is used.  The behavior is
    /// undefined unless `first` and `last` refer to a sequence of valid
    /// values where `first` is at a position at or before `last`, the
    /// referenced values are convertible to `value_type`, no two of the
    /// keys in the sequence are equivalent, and a perfect hash function can
    /// be found for the keys (see {Seeding and Build Failure}).  Note that
    /// `build` should be used instead of this constructor if the keys are
    /// not known to be unique.
    template <class INPUT_ITERATOR>
    PerfectHashMap(INPUT_ITERATOR        first,
                   INPUT_ITERATOR        last,
                   const allocator_type& allocator = allocator_type());

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
    /// Create a `PerfectHashMap` object built from the (key, value) pairs in
    /// the specified `values`.  Optionally specify an `allocator` used to
    /// supply memory.  If `allocator` is not specified, the currently
    /// installed default allocator is used.  The behavior is undefined
    /// unless no two of the keys in `values` are equivalent, and a perfect
    /// hash function can be found for the keys (see {Seeding and Build
    /// Failure}).
    PerfectHashMap(bsl::initializer_list<value_type> values,
                   const allocator_type&             allocator =
                                                            allocator_type());
#endif

    /// Create a `PerfectHashMap` object having the same value as the
    /// specified `original` object.  Optionally specify an `allocator` used
    /// to supply memory.  If `allocator` is not specified, the currently
    /// installed default allocator is used.
    PerfectHashMap(const PerfectHashMap& original,
                   const allocator_type& allocator = allocator_type());

    /// Create a `PerfectHashMap` object having the same value and allocator
    /// as the specified `original` object.  The contents of `original` are
    /// moved (in constant time) to this object, `original` is left in a
    /// valid but unspecified state, and no exceptions will be thrown.
    PerfectHashMap(bslmf::MovableRef<PerfectHashMap> original)
                                                         BSLS_KEYWORD_NOEXCEPT;

    /// Create a `PerfectHashMap` object having the same value as the
    /// specified `original` object, using the specified `allocator` to
    /// supply memory.  If `original` and the newly created object have the
    /// same allocator, then the contents of `original` are moved (in
    /// constant time) to this object, `original` is left in a valid but
    /// unspecified state, and no exceptions will be thrown; otherwise
    /// `original` is unchanged (and an exception may be thrown).
    PerfectHashMap(bslmf::MovableRef<PerfectHashMap> original,
                   const allocator_type&             allocator);

    /// Destroy this object.
    ~PerfectHashMap();

    // MANIPULATORS

    /// Assign to this object the value of the specified `rhs` object, and
    /// return a reference providing modifiable access to this object.  If
    /// an exception is thrown, this object is unchanged.
    PerfectHashMap& operator=(const PerfectHashMap& rhs);

    /// Assign to this object the value of the specified `rhs` object, and
    /// return a reference providing modifiable access to this object.  If
    /// this object and `rhs` use the same allocator, the contents of `rhs`
    /// are moved (in constant time) to this object and `rhs` is left in a
    /// valid but unspecified state; otherwise, `rhs` is unchanged.
    PerfectHashMap& operator=(bslmf::MovableRef<PerfectHashMap> rhs);

    /// Replace the contents of this map with the (key, value) pairs in the
    /// input iterator range specified by `first` through `last` (including
    /// `first`, excluding `last`), and compute a new minimal perfect hash
    /// function for their keys.  Return `e_SUCCESS` (i.e., 0) on success,
    /// `e_DUPLICATE_KEY` if two keys in the sequence are equivalent, and
    /// `e_BUILD_FAILURE` if no perfect hash function was found within
    /// `k_MAX_BUILD_ATTEMPTS` attempts (see {Seeding and Build Failure}).
    /// If the build is unsuccessful, or if an exception is thrown, this map
    /// is unchanged.  The behavior is undefined unless `first` and `last`
    /// refer to a sequence of valid values where `first` is at a position
    /// at or before `last`, and the referenced values are convertible to
    /// `value_type`.  Note that building from an empty sequence always
    /// succeeds, and results in an empty map.
    template <class INPUT_ITERATOR>
    int build(INPUT_ITERATOR first, INPUT_ITERATOR last);

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
    /// Replace the contents of this map with the (key, value) pairs in the
    /// specified `values`, and compute a new minimal perfect hash function
    /// for their keys.  Return `e_SUCCESS` (i.e., 0) on success,
    /// `e_DUPLICATE_KEY` if two keys in `values` are equivalent, and
    /// `e_BUILD_FAILURE` if no perfect hash function was found within
    /// `k_MAX_BUILD_ATTEMPTS` attempts (see {Seeding and Build Failure}).
    /// If the build is unsuccessful, or if an exception is thrown, this map
    /// is unchanged.
    int build(bsl::initializer_list<value_type> values);
#endif

    /// Remove all (key, value) pairs from this map, leaving it empty.
    void clear() BSLS_KEYWORD_NOEXCEPT;

    /// Efficiently exchange the value of this object with the value of the
    /// specified `other` object.  This method provides the no-throw
    /// exception-safety guarantee.  The behavior is undefined unless this
    /// object was created with the same allocator as `other`.
    void swap(PerfectHashMap& other);

    // ACCESSORS

    /// Return an iterator referring to the first (key, value) pair (in slot
    /// order) of this map, or the past-the-end iterator if this map is
    /// empty.
    const_iterator begin() const BSLS_KEYWORD_NOEXCEPT;
    const_iterator cbegin() const BSLS_KEYWORD_NOEXCEPT;

    /// Return the past-the-end iterator of this map.
    const_iterator cend() const BSLS_KEYWORD_NOEXCEPT;
    const_iterator end() const BSLS_KEYWORD_NOEXCEPT;

    /// Return `true` if this map contains a key equivalent to the specified
    /// `key`, and `false` otherwise.
    bool contains(const KEY& key) const;

    /// Return 1 if this map contains a key equivalent to the specified
    /// `key`, and 0 otherwise.
    size_type count(const KEY& key) const;

    /// Return `true` if this map contains no (key, value) pairs, and
    /// `false` otherwise.
    bool empty() const BSLS_KEYWORD_NOEXCEPT;

    /// Return the address of the (non-modifiable) value associated with the
    /// key equivalent to the specified `key` in this map, or 0 if this map
    /// does not contain such a key.  Note that the returned address remains
    /// valid until this map is modified or destroyed.
    const VALUE *find(const KEY& key) const;

    /// Return the allocator used by this map to supply memory.
    allocator_type get_allocator() const BSLS_KEYWORD_NOEXCEPT;

    /// Return the slot (in `[0, size())`) of the key equivalent to the
    /// specified `key` in this map, or `size()` if this map does not
    /// contain such a key.  Note that `*(begin() + slot(key))` is the (key,
    /// value) pair having `key` if `slot(key) < size()`.
    size_type indexOf(const KEY& key) const;

    /// Return (a copy of) the key-equivalence functor used by this map.
    EQUAL key_eq() const;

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
    /// valid on entry, this operation has no effect.  Note that the format
    /// is not fully specified, and can change without notice.
    bsl::ostream& print(bsl::ostream& stream,
                        int           level          = 0,
                        int           spacesPerLevel = 4) const;

    /// Return the number of (key, value) pairs in this map.
    size_type size() const BSLS_KEYWORD_NOEXCEPT;
};

// FREE OPERATORS

/// Return `true` if the specified `lhs` and `rhs` objects have the same
/// value, and `false` otherwise.  Two `PerfectHashMap` objects have the same
/// value if they have the same number of (key, value) pairs, and for each
/// pair in `lhs` there is a pair in `rhs` having an equivalent key (using
/// `EQUAL`) and a value that compares equal (using `operator==`).
template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
bool operator==(const PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>& lhs,
                const PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>& rhs);

/// Return `true` if the specified `lhs` and `rhs` objects do not have the
/// same value, and `false` otherwise.  Two `PerfectHashMap` objects do not
/// have the same value if they do not have the same number of (key, value)
/// pairs, or if some pair in `lhs` has no pair in `rhs` having an
/// equivalent key and an equal value.
template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
bool operator!=(const PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>& lhs,
                const PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>& rhs);

/// Write the value of the specified `map` to the specified output `stream`
/// in a single-line format, and return a reference providing modifiable
/// access to `stream`.  If `stream` is not valid on entry, this operation
/// has no effect.  Note that this human-readable format is not fully
/// specified and can change without notice.
template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
bsl::ostream& operator<<(
               bsl::ostream&                                            stream,
               const PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>& map);

// FREE FUNCTIONS

/// Exchange the values of the specified `a` and `b` objects.  This function
/// provides the no-throw exception-safety guarantee if the two objects were
/// created with the same allocator, and the strong guarantee otherwise.
template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
void swap(PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>& a,
          PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>& b);

// ============================================================================
//                             INLINE DEFINITIONS
// ============================================================================

                         // ------------------------
                         // class PerfectHashMap_Imp
                         // ------------------------

// CLASS METHODS
inline
bsls::Types::Uint64 PerfectHashMap_Imp::bucket(Uint64 hash,
                                               Uint64 numBuckets,
                                               Uint64 numDenseBuckets)
{
    BSLS_ASSERT_SAFE(numDenseBuckets < numBuckets);

    return bucket(hash,
                  numBuckets,
                  numDenseBuckets,
                  0 < numDenseBuckets ? fastModMultiplier(numDenseBuckets)
                                      : 0,
                  fastModMultiplier(numBuckets - numDenseBuckets));
}

inline
bsls::Types::Uint64 PerfectHashMap_Imp::bucket(Uint64 hash,
                                               Uint64 numBuckets,
                                               Uint64 numDenseBuckets,
                                               Uint64 denseMultiplier,
                                               Uint64 sparseMultiplier)
{
    BSLS_ASSERT_SAFE(numDenseBuckets < numBuckets);

    return hash < k_DENSE_THRESHOLD && 0 < numDenseBuckets
           ? fastMod(hash, numDenseBuckets, denseMultiplier)
           : numDenseBuckets + fastMod(hash,
                                       numBuckets - numDenseBuckets,
                                       sparseMultiplier);
}

inline
bsls::Types::Uint64 PerfectHashMap_Imp::fastMod(Uint64 value,
                                                Uint64 divisor,
                                                Uint64 multiplier)
{
    BSLS_ASSERT_SAFE(0 < divisor);
    BSLS_ASSERT_SAFE(divisor <= 0xFFFFFFFFULL);
    BSLS_ASSERT_SAFE(multiplier == fastModMultiplier(divisor));

    // `multiplier * (value mod 2^32)`, modulo `2^64`, is the fractional part
    // of `(value mod 2^32) / divisor` as a 64-bit fixed-point number;
    // multiplying it by `divisor` yields the remainder in the high 64 bits.

    return multiplyHigh(multiplier * (value & 0xFFFFFFFFULL), divisor);
}

inline
bsls::Types::Uint64 PerfectHashMap_Imp::fastModMultiplier(Uint64 divisor)
{
    BSLS_ASSERT_SAFE(0 < divisor);
    BSLS_ASSERT_SAFE(divisor <= 0xFFFFFFFFULL);

    // `ceil(2^64 / divisor)`, which wraps to 0 when `divisor` is 1 (for which
    // `fastMod` correctly returns 0).

    return 0xFFFFFFFFFFFFFFFFULL / divisor + 1;
}

inline
bsls::Types::Uint64 PerfectHashMap_Imp::mix(Uint64 value)
{
    value += 0x9E3779B97F4A7C15ULL;
    value  = (value ^ (value >> 30)) * 0xBF58476D1CE4E5B9ULL;
    value  = (value ^ (value >> 27)) * 0x94D049BB133111EBULL;
    return value ^ (value >> 31);
}

inline
bsls::Types::Uint64 PerfectHashMap_Imp::position(Uint64 mixedHash,
                                                 Uint64 pilot,
                                                 Uint64 tableSize)
{
    BSLS_ASSERT_SAFE(0 < tableSize);

    // The pilot is complemented so that the hashed pilots are not simply
    // `mix` applied to the (small) integers `0, 1, 2, ...`, which is also how
    // `mixedHash` is derived from the hash code.

    return position(mixedHash, pilot, tableSize, fastModMultiplier(tableSize));
}

inline
bsls::Types::Uint64 PerfectHashMap_Imp::position(Uint64 mixedHash,
                                                 Uint64 pilot,
                                                 Uint64 tableSize,
                                                 Uint64 tableSizeMultiplier)
{
    BSLS_ASSERT_SAFE(0 < tableSize);

    // The pilot is hashed with a single multiplication (by the 64-bit
    // golden-ratio constant, so successive pilots yield well-spread values),
    // rather than with `mix`, since this computation depends on the loaded
    // pilot and so is on the critical path of every lookup.  `pilot + 1` is
    // used so that pilot 0 does not yield 0 (which would leave `mixedHash`
    // unchanged).

    return fastMod(mixedHash ^ ((pilot + 1) * 0x9E3779B97F4A7C15ULL),
                   tableSize,
                   tableSizeMultiplier);
}

inline
bsls::Types::Uint64 PerfectHashMap_Imp::multiplyHigh(Uint64 a, Uint64 b)
{
#if defined(__SIZEOF_INT128__)
    return static_cast<Uint64>((static_cast<__uint128_t>(a) * b) >> 64);
#elif defined(BSLS_PLATFORM_CMP_MSVC) && defined(BSLS_PLATFORM_CPU_64_BIT)
    return __umulh(a, b);
#else
    const Uint64 aLow  = a & 0xFFFFFFFFULL;
    const Uint64 aHigh = a >> 32;
    const Uint64 bLow  = b & 0xFFFFFFFFULL;
    const Uint64 bHigh = b >> 32;

    const Uint64 lowLow   = aLow  * bLow;
    const Uint64 lowHigh  = aLow  * bHigh;
    const Uint64 highLow  = aHigh * bLow;
    const Uint64 highHigh = aHigh * bHigh;

    const Uint64 middle = (lowLow >> 32)
                        + (lowHigh & 0xFFFFFFFFULL)
                        + (highLow & 0xFFFFFFFFULL);

    return highHigh + (lowHigh >> 32) + (highLow >> 32) + (middle >> 32);
#endif
}

// MANIPULATORS
inline
void PerfectHashMap_Imp::swap(PerfectHashMap_Imp& other)
{
    BSLS_ASSERT_SAFE(get_allocator() == other.get_allocator());

    d_pilots.swap(other.d_pilots);
    d_remap.swap(other.d_remap);
    bslalg::SwapUtil::swap(&d_numKeys,         &other.d_numKeys);
    bslalg::SwapUtil::swap(&d_tableSize,       &other.d_tableSize);
    bslalg::SwapUtil::swap(&d_numBuckets,      &other.d_numBuckets);
    bslalg::SwapUtil::swap(&d_numDenseBuckets, &other.d_numDenseBuckets);
    bslalg::SwapUtil::swap(&d_tableSizeMultiplier,
                           &other.d_tableSizeMultiplier);
    bslalg::SwapUtil::swap(&d_denseMultiplier, &other.d_denseMultiplier);
    bslalg::SwapUtil::swap(&d_sparseMultiplier, &other.d_sparseMultiplier);
}

// ACCESSORS
inline
PerfectHashMap_Imp::allocator_type PerfectHashMap_Imp::get_allocator() const
{
    return allocator_type(d_pilots.allocator());
}

inline
bsls::Types::Uint64 PerfectHashMap_Imp::numBuckets() const
{
    return d_numBuckets;
}

inline
bsls::Types::Uint64 PerfectHashMap_Imp::numKeys() const
{
    return d_numKeys;
}

inline
bsl::size_t PerfectHashMap_Imp::slot(Uint64 hash) const
{
    BSLS_ASSERT_SAFE(0 < d_numKeys);

    const Uint64 b = bucket(hash,
                            d_numBuckets,
                            d_numDenseBuckets,
                            d_denseMultiplier,
                            d_sparseMultiplier);
    const Uint64 p = position(mix(hash),
                              d_pilots[static_cast<bsl::size_t>(b)],
                              d_tableSize,
                              d_tableSizeMultiplier);

    return static_cast<bsl::size_t>(
                    p < d_numKeys
                    ? p
                    : d_remap[static_cast<bsl::size_t>(p - d_numKeys)]);
}

inline
bsls::Types::Uint64 PerfectHashMap_Imp::tableSize() const
{
    return d_tableSize;
}

                            // --------------------
                            // class PerfectHashMap
                            // --------------------

// PUBLIC CLASS DATA
template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
const int PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::
                                                         k_MAX_BUILD_ATTEMPTS;

// PRIVATE CLASS DATA
template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
const bsl::size_t PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::
                                                                k_SEED_LENGTH;

// PRIVATE CLASS METHODS
template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
void PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::loadSeed(char *seed,
                                                                 int   attempt)
{
    BSLS_ASSERT_SAFE(seed);
    BSLS_ASSERT_SAFE(0 <= attempt);

    // The seed bytes are drawn from a `splitmix64` sequence whose starting
    // point is determined by `attempt`.

    Uint64 state = PerfectHashMap_Imp::mix(
                                       0x5045524645435448ULL  // "PERFECTH"
                                       + static_cast<Uint64>(attempt));
    for (bsl::size_t i = 0; i < k_SEED_LENGTH; i += sizeof(Uint64)) {
        const Uint64      word   = PerfectHashMap_Imp::mix(state++);
        const bsl::size_t length = k_SEED_LENGTH - i < sizeof(Uint64)
                                 ? k_SEED_LENGTH - i
                                 : sizeof(Uint64);
        bsl::memcpy(seed + i, &word, length);
    }
}

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
inline
bsls::Types::Uint64
PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::hashKey(const KEY&  key,
                                                           const char *seed)
{
    return hashKeyImp(key,
                      seed,
                      bsl::integral_constant<bool, k_USE_INTEGER_HASH>());
}

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
inline
bsls::Types::Uint64
PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::hashKeyImp(
                                                   const KEY&       key,
                                                   const char      *seed,
                                                   bsl::false_type)
{
    using bslh::hashAppend;

    HASH_ALGORITHM algorithm(seed);
    hashAppend(algorithm, key);

    const Uint64 hash = static_cast<Uint64>(algorithm.computeHash());

    // A hash code of fewer than 64 bits is mixed so that every bit of the
    // result is usable.  A 64-bit hash code from a seeded `bslh` algorithm is
    // already uniformly distributed, and is used directly: `mix` would add
    // to the latency of every lookup (see {Performance}).

    return sizeof(algorithm.computeHash()) < sizeof(Uint64)
           ? PerfectHashMap_Imp::mix(hash)
           : hash;
}

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
inline
bsls::Types::Uint64
PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::hashKeyImp(
                                                   const KEY&       key,
                                                   const char      *seed,
                                                   bsl::true_type)
{
    // `mix` is a bijection, so distinct keys always have distinct hash codes,
    // and a different `seed` yields an unrelated function.

    Uint64 seedWord;
    bsl::memcpy(&seedWord, seed, sizeof seedWord);

    return PerfectHashMap_Imp::mix(static_cast<Uint64>(key) ^ seedWord);
}

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
inline
unsigned char
PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::tagOf(Uint64 hash)
{
    return static_cast<unsigned char>(hash >> 32);
}

// PRIVATE ACCESSORS
template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
inline
const typename PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::value_type *
PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::findEntry(
                                                          const KEY& key) const
{
    if (d_entries.empty()) {
        return 0;                                                     // RETURN
    }

    const Uint64      hash = hashKey(key, d_seed);
    const bsl::size_t slot = d_function.slot(hash);

    if (d_tags[slot] != tagOf(hash)) {
        return 0;                                                     // RETURN
    }

    const value_type& entry = d_entries[slot];

    return d_equal(entry.first, key) ? &entry : 0;
}

// CREATORS
template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::PerfectHashMap()
: d_entries()
, d_tags()
, d_function()
, d_equal()
{
    loadSeed(d_seed, 0);
}

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::PerfectHashMap(
                                               const allocator_type& allocator)
: d_entries(allocator)
, d_tags(allocator)
, d_function(allocator)
, d_equal()
{
    loadSeed(d_seed, 0);
}

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
template <class INPUT_ITERATOR>
PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::PerfectHashMap(
                                           INPUT_ITERATOR        first,
                                           INPUT_ITERATOR        last,
                                           const allocator_type& allocator)
: d_entries(allocator)
, d_tags(allocator)
, d_function(allocator)
, d_equal()
{
    loadSeed(d_seed, 0);

    const int rc = build(first, last);
    BSLS_ASSERT(e_SUCCESS == rc);
    (void)rc;
}

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::PerfectHashMap(
                                 bsl::initializer_list<value_type> values,
                                 const allocator_type&             allocator)
: d_entries(allocator)
, d_tags(allocator)
, d_function(allocator)
, d_equal()
{
    loadSeed(d_seed, 0);

    const int rc = build(values.begin(), values.end());
    BSLS_ASSERT(e_SUCCESS == rc);
    (void)rc;
}
#endif

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::PerfectHashMap(
                                           const PerfectHashMap& original,
                                           const allocator_type& allocator)
: d_entries(original.d_entries, allocator)
, d_tags(original.d_tags, allocator)
, d_function(original.d_function, allocator)
, d_equal(original.d_equal)
{
    bsl::memcpy(d_seed, original.d_seed, k_SEED_LENGTH);
}

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::PerfectHashMap(
                bslmf::MovableRef<PerfectHashMap> original)
                                                          BSLS_KEYWORD_NOEXCEPT
: d_entries(bslmf::MovableRefUtil::access(original).get_allocator())
, d_tags(bslmf::MovableRefUtil::access(original).get_allocator())
, d_function(bslmf::MovableRefUtil::access(original).get_allocator())
, d_equal(bslmf::MovableRefUtil::access(original).d_equal)
{
    loadSeed(d_seed, 0);
    swap(bslmf::MovableRefUtil::access(original));
}

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::PerfectHashMap(
                               bslmf::MovableRef<PerfectHashMap> original,
                               const allocator_type&             allocator)
: d_entries(allocator)
, d_tags(allocator)
, d_function(allocator)
, d_equal(bslmf::MovableRefUtil::access(original).d_equal)
{
    PerfectHashMap& lvalue = original;

    loadSeed(d_seed, 0);

    if (allocator == lvalue.get_allocator()) {
        swap(lvalue);
    }
    else {
        PerfectHashMap other(lvalue, allocator);
        swap(other);
    }
}

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::~PerfectHashMap()
{
    BSLS_ASSERT_SAFE(d_entries.size() == d_function.numKeys());
    BSLS_ASSERT_SAFE(d_entries.size() == d_tags.size());
}

// MANIPULATORS
template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>&
PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::operator=(
                                                     const PerfectHashMap& rhs)
{
    if (this != &rhs) {
        PerfectHashMap other(rhs, get_allocator());
        swap(other);
    }
    return *this;
}

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>&
PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::operator=(
                                         bslmf::MovableRef<PerfectHashMap> rhs)
{
    PerfectHashMap& lvalue = rhs;

    if (this != &lvalue) {
        if (get_allocator() == lvalue.get_allocator()) {
            PerfectHashMap other(bslmf::MovableRefUtil::move(lvalue));
            swap(other);
        }
        else {
            PerfectHashMap other(lvalue, get_allocator());
            swap(other);
        }
    }
    return *this;
}

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
template <class INPUT_ITERATOR>
int PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::build(
                                                         INPUT_ITERATOR first,
                                                         INPUT_ITERATOR last)
{
    const allocator_type allocator = get_allocator();

    // Copy the input, which may be a single-pass sequence, so that the keys
    // can be hashed several times and the entries reordered.

    Entries input(first, last, allocator);

    const bsl::size_t numKeys = input.size();

    bsl::vector<Uint64>      hashes(numKeys, 0, allocator);
    bsl::vector<bsl::size_t> collisions(allocator);
    PerfectHashMap_Imp       function(allocator);
    char                     seed[k_SEED_LENGTH];

    int attempt = 0;
    for (; attempt < k_MAX_BUILD_ATTEMPTS; ++attempt) {
        loadSeed(seed, attempt);

        for (bsl::size_t i = 0; i < numKeys; ++i) {
            hashes[i] = hashKey(input[i].first, seed);
        }

        const int rc = function.build(&collisions,
                                      hashes.empty() ? 0 : &hashes[0],
                                      numKeys);

        if (PerfectHashMap_Imp::e_SUCCESS == rc) {
            break;
        }

        if (PerfectHashMap_Imp::e_HASH_COLLISION == rc) {
            // Equivalent keys have identical hash codes for every seed, so
            // check each group of identical hash codes for equivalent keys.

            bsl::size_t groupBegin = 0;
            while (groupBegin < collisions.size()) {
                bsl::size_t groupEnd = groupBegin + 1;
                while (groupEnd < collisions.size()
                    && hashes[collisions[groupEnd]] ==
                                              hashes[collisions[groupBegin]]) {
                    ++groupEnd;
                }

                for (bsl::size_t i = groupBegin; i < groupEnd; ++i) {
                    for (bsl::size_t j = i + 1; j < groupEnd; ++j) {
                        if (d_equal(input[collisions[i]].first,
                                    input[collisions[j]].first)) {
                            return e_DUPLICATE_KEY;                   // RETURN
                        }
                    }
                }
                groupBegin = groupEnd;
            }
        }
    }

    if (k_MAX_BUILD_ATTEMPTS == attempt) {
        return e_BUILD_FAILURE;                                       // RETURN
    }

    // Place each entry in the slot assigned to its key.

    bsl::vector<bsl::size_t>   order(numKeys, 0, allocator);
    bsl::vector<unsigned char> tags(numKeys, 0, allocator);
    for (bsl::size_t i = 0; i < numKeys; ++i) {
        const bsl::size_t slot = function.slot(hashes[i]);

        order[slot] = i;
        tags[slot]  = tagOf(hashes[i]);
    }

    Entries entries(allocator);
    entries.reserve(numKeys);
    for (bsl::size_t i = 0; i < numKeys; ++i) {
        entries.push_back(input[order[i]]);
    }

    // Commit (no exceptions can be thrown from here on).

    d_entries.swap(entries);
    d_tags.swap(tags);
    d_function.swap(function);
    bsl::memcpy(d_seed, seed, k_SEED_LENGTH);

    return e_SUCCESS;
}

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
inline
int PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::build(
                                      bsl::initializer_list<value_type> values)
{
    return build(values.begin(), values.end());
}
#endif

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
inline
void PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::clear()
                                                          BSLS_KEYWORD_NOEXCEPT
{
    d_entries.clear();
    d_tags.clear();
    d_function.reset();
}

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
inline
void PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::swap(
                                                         PerfectHashMap& other)
{
    BSLS_ASSERT_SAFE(get_allocator() == other.get_allocator());

    d_entries.swap(other.d_entries);
    d_tags.swap(other.d_tags);
    d_function.swap(other.d_function);

    char seed[k_SEED_LENGTH];
    bsl::memcpy(seed,          d_seed,       k_SEED_LENGTH);
    bsl::memcpy(d_seed,        other.d_seed, k_SEED_LENGTH);
    bsl::memcpy(other.d_seed,  seed,         k_SEED_LENGTH);

    bslalg::SwapUtil::swap(&d_equal, &other.d_equal);
}

// ACCESSORS
template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
inline
typename PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::const_iterator
PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::begin() const
                                                          BSLS_KEYWORD_NOEXCEPT
{
    return d_entries.begin();
}

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
inline
typename PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::const_iterator
PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::cbegin() const
                                                          BSLS_KEYWORD_NOEXCEPT
{
    return d_entries.begin();
}

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
inline
typename PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::const_iterator
PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::cend() const
                                                          BSLS_KEYWORD_NOEXCEPT
{
    return d_entries.end();
}

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
inline
bool PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::contains(
                                                          const KEY& key) const
{
    return 0 != findEntry(key);
}

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
inline
typename PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::size_type
PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::count(const KEY& key) const
{
    return 0 != findEntry(key) ? 1 : 0;
}

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
inline
bool PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::empty() const
                                                          BSLS_KEYWORD_NOEXCEPT
{
    return d_entries.empty();
}

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
inline
typename PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::const_iterator
PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::end() const
                                                          BSLS_KEYWORD_NOEXCEPT
{
    return d_entries.end();
}

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
inline
const VALUE *
PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::find(const KEY& key) const
{
    const value_type *entry = findEntry(key);

    return entry ? &entry->second : 0;
}

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
inline
typename PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::allocator_type
PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::get_allocator() const
                                                          BSLS_KEYWORD_NOEXCEPT
{
    return d_entries.get_allocator();
}

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
inline
typename PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::size_type
PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::indexOf(
                                                          const KEY& key) const
{
    const value_type *entry = findEntry(key);

    return entry ? static_cast<size_type>(entry - &d_entries[0])
                 : d_entries.size();
}

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
inline
EQUAL PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::key_eq() const
{
    return d_equal;
}

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
bsl::ostream& PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::print(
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

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
inline
typename PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::size_type
PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::size() const
                                                          BSLS_KEYWORD_NOEXCEPT
{
    return d_entries.size();
}

}  // close package namespace

// FREE OPERATORS
template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
bool bdlc::operator==(
                 const PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>& lhs,
                 const PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>& rhs)
{
    typedef typename PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::
                                                    const_iterator Iterator;
    typedef typename PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>::
                                                    value_type     Entry;

    if (lhs.size() != rhs.size()) {
        return false;                                                 // RETURN
    }

    for (Iterator iter = lhs.begin(); iter != lhs.end(); ++iter) {
        const Entry *entry = rhs.findEntry(iter->first);
        if (0 == entry || !(entry->second == iter->second)) {
            return false;                                             // RETURN
        }
    }
    return true;
}

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
inline
bool bdlc::operator!=(
                 const PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>& lhs,
                 const PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>& rhs)
{
    return !(lhs == rhs);
}

template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
inline
bsl::ostream& bdlc::operator<<(
               bsl::ostream&                                            stream,
               const PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>& map)
{
    return map.print(stream, 0, -1);
}

// FREE FUNCTIONS
template <class KEY, class VALUE, class HASH_ALGORITHM, class EQUAL>
void bdlc::swap(PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>& a,
                PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL>& b)
{
    typedef PerfectHashMap<KEY, VALUE, HASH_ALGORITHM, EQUAL> Map;

    if (a.get_allocator() == b.get_allocator()) {
        a.swap(b);
        return;                                                       // RETURN
    }

    Map futureA(b, a.get_allocator());
    Map futureB(a, b.get_allocator());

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
