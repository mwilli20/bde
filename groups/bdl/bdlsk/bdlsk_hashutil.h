// bdlsk_hashutil.h                                                   -*-C++-*-
#ifndef INCLUDED_BDLSK_HASHUTIL
#define INCLUDED_BDLSK_HASHUTIL

#include <bsls_ident.h>
BSLS_IDENT("$Id: $")

//@PURPOSE: Provide hashing primitives shared by probabilistic data structures.
//
//@CLASSES:
//  bdlsk::HashUtil: namespace for seeded hashing and double-hashing functions
//
//@SEE_ALSO: bdlsk_seededhasher, bslh_seededhash, bslh_hash
//
//@DESCRIPTION: This component provides a utility `struct`, `bdlsk::HashUtil`,
// that is a namespace for the low-level hashing primitives used by the
// probabilistic data structures (sketches and filters) of the `bdlsk`
// package.  These primitives define the hashing conventions of the package:
//
// 1. A key is hashed by a *seeded* `bslh` hashing algorithm (one meeting the
//    requirements described in {`bslh_seededhash`|Requirements for Seeded
//    `bslh` Hashing Algorithms}, e.g., `bslh::DefaultSeededHashAlgorithm`),
//    through the `hashAppend` customization point described in `bslh_hash`.
//    `computeHash` performs exactly the steps of
//    `bslh::SeededHash::operator()`, except that the full 64-bit result is
//    returned (`bslh::SeededHash`
//    narrows its result to `size_t`, which is 32 bits wide on some
//    platforms).
//
// 2. The seed of a data structure is a single 64-bit integer, which is a
//    salient attribute of the data structure.  `expandSeed` derives the
//    `HASH_ALGORITHM::k_SEED_LENGTH` bytes of seed required by the algorithm
//    from that integer, deterministically and identically on every platform.
//    Two data structures having the same seed (and hashing algorithm) hash
//    every key identically, so they can be compared and merged.
//
// 3. A data structure requiring several hash values per key (e.g., the `k`
//    bit positions of a Bloom filter, or one column per row of a Count-Min
//    sketch) computes *one* 64-bit hash value per key, and derives the
//    successive indices from it by *double hashing*: the `i`-th index is
//    `(h1 + i * h2) mod m`, where `h1` and `h2` are derived from the single
//    hash value.  Kirsch and Mitzenmacher showed that this technique does not
//    increase the asymptotic false-positive probability of a Bloom filter
//    (see {Double Hashing}).  `initProbe` computes `h1 mod m` and
//    `h2 mod m`, and `advanceProbe` steps to the next index.
//
// `mix`, a fast bijective 64-bit mixing function (the finalizer of the
// SplitMix64 generator), is also provided.
//
///Double Hashing
///--------------
// Given a 64-bit hash value `h` and a modulus `m`, `initProbe` computes the
// first index `h1 = h mod m` and the step `h2 = 1 + (mix(h) mod (m - 1))`
// (or 0 if `m == 1`).  The step is never 0 (for `m > 1`), so the first two
// indices of a sequence always differ.  `advanceProbe` adds the step modulo
// `m` without any risk of overflow, so the indices
// `h1, h1 + h2, h1 + 2 * h2, ...` (modulo `m`) are generated using one
// addition and one comparison each.
//
// When `h2` and `m` are not relatively prime, the sequence repeats after
// `m / gcd(h2, m)` indices; for the moduli and sequence lengths used by
// sketches (sequences much shorter than `m`) this happens with negligible
// probability, and only reduces the effective number of hash functions for
// the affected key.
//
// See: A. Kirsch, M. Mitzenmacher, "Less Hashing, Same Performance: Building
// a Better Bloom Filter", Proceedings of the 14th Annual European Symposium
// on Algorithms (ESA 2006).
//
///Usage
///-----
// This section illustrates intended usage of this component.
//
///Example 1: Computing the Indices of a Key in a Table
/// - - - - - - - - - - - - - - - - - - - - - - - - - -
// Suppose we are implementing a sketch that, for each key, touches 4 cells of
// a table having 1000 cells, and that we want the cells chosen for a key to
// be reproducible given a 64-bit seed.
//
// First, we expand the seed into the bytes required by the hashing
// algorithm:
// ```
// typedef bslh::DefaultSeededHashAlgorithm Algorithm;
//
// char seedBuffer[Algorithm::k_SEED_LENGTH];
// bdlsk::HashUtil::expandSeed(seedBuffer, sizeof seedBuffer, 12345);
// ```
// Then, we compute the single 64-bit hash value of a key:
// ```
// const bsl::uint64_t hash =
//          bdlsk::HashUtil::computeHash<Algorithm>(bsl::string("key"),
//                                                  seedBuffer);
// ```
// Next, we derive the 4 cell indices from that hash value:
// ```
// const bsl::uint64_t numCells = 1000;
//
// bsl::uint64_t indices[4];
// bsl::uint64_t index;
// bsl::uint64_t step;
// bdlsk::HashUtil::initProbe(&index, &step, hash, numCells);
// for (int i = 0; i < 4; ++i) {
//     indices[i] = index;
//     bdlsk::HashUtil::advanceProbe(&index, step, numCells);
// }
// ```
// Finally, we observe that each index is within range, that the first two
// indices differ, and that the computation is reproducible:
// ```
// for (int i = 0; i < 4; ++i) {
//     assert(indices[i] < numCells);
// }
// assert(indices[0] != indices[1]);
//
// char otherSeedBuffer[Algorithm::k_SEED_LENGTH];
// bdlsk::HashUtil::expandSeed(otherSeedBuffer,
//                             sizeof otherSeedBuffer,
//                             12345);
// assert(hash == bdlsk::HashUtil::computeHash<Algorithm>(
//                                                       bsl::string("key"),
//                                                       otherSeedBuffer));
// ```

#include <bdlscm_version.h>

#include <bslh_hash.h>

#include <bsls_assert.h>
#include <bsls_review.h>

#include <bsl_cstddef.h>
#include <bsl_cstdint.h>

namespace BloombergLP {
namespace bdlsk {

                              // ===============
                              // struct HashUtil
                              // ===============

/// This utility `struct` provides a namespace for the seeded-hashing and
/// double-hashing primitives shared by the components of the `bdlsk`
/// package.
struct HashUtil {

    // CLASS METHODS

    /// Advance the specified `index` to the next index of the double-hashing
    /// sequence having the specified `step` and `modulus`, i.e., load
    /// `(*index + step) % modulus` into `*index`.  The behavior is undefined
    /// unless `*index < modulus` and `step < modulus`.  Note that this
    /// computation cannot overflow.
    static void advanceProbe(bsl::uint64_t *index,
                             bsl::uint64_t  step,
                             bsl::uint64_t  modulus);

    /// Return the hash value of the specified `key` computed by the (template
    /// parameter) `HASH_ALGORITHM` seeded with the specified `seedBuffer`,
    /// converted to `bsl::uint64_t`.  The hash value is computed by
    /// constructing `HASH_ALGORITHM` from `seedBuffer`, passing it and `key`
    /// to the `hashAppend` free function, and calling `computeHash` on the
    /// algorithm.  `HASH_ALGORITHM` must meet the requirements of a seeded
    /// `bslh` hashing algorithm (see `bslh_seededhash`), and a `hashAppend`
    /// overload accepting `HASH_ALGORITHM` must be available for the (template
    /// parameter) `KEY`.  The behavior is undefined unless `seedBuffer` refers
    /// to at least `HASH_ALGORITHM::k_SEED_LENGTH` bytes of initialized
    /// memory.
    template <class HASH_ALGORITHM, class KEY>
    static bsl::uint64_t computeHash(const KEY& key, const char *seedBuffer);

    /// Load into the specified `seedBuffer` the specified `seedLength` bytes
    /// derived deterministically from the specified `seed`.  The bytes are
    /// the successive outputs of a SplitMix64 generator whose initial state
    /// is `seed`, each output contributing its bytes in little-endian order,
    /// so that the resulting bytes are identical on all platforms.  The
    /// behavior is undefined unless `seedBuffer` refers to at least
    /// `seedLength` bytes of writable memory or `0 == seedLength`.
    static void expandSeed(char          *seedBuffer,
                           bsl::size_t    seedLength,
                           bsl::uint64_t  seed);

    /// Load into the specified `index` and `step`, respectively, the first
    /// index and the step of the double-hashing sequence of indices in the
    /// range `[0 .. modulus - 1]` derived from the specified `hash`.  `*index`
    /// is `hash % modulus`, and `*step` is
    /// `1 + mix(hash) % (modulus - 1)` if `1 < modulus`, and 0 otherwise.
    /// The behavior is undefined unless `0 < modulus`.  See {Double
    /// Hashing}.
    static void initProbe(bsl::uint64_t *index,
                          bsl::uint64_t *step,
                          bsl::uint64_t  hash,
                          bsl::uint64_t  modulus);

    /// Return the result of applying a fast, bijective mixing function (the
    /// finalizer of the SplitMix64 generator) to the specified `value`.  Note
    /// that every bit of the result depends on every bit of `value`.
    static bsl::uint64_t mix(bsl::uint64_t value);
};

// ============================================================================
//                             INLINE DEFINITIONS
// ============================================================================

                              // ---------------
                              // struct HashUtil
                              // ---------------

// CLASS METHODS
inline
void HashUtil::advanceProbe(bsl::uint64_t *index,
                            bsl::uint64_t  step,
                            bsl::uint64_t  modulus)
{
    BSLS_ASSERT_SAFE(index);
    BSLS_ASSERT_SAFE(*index < modulus);
    BSLS_ASSERT_SAFE(step   < modulus);

    const bsl::uint64_t room = modulus - step;

    if (*index >= room) {
        *index -= room;
    }
    else {
        *index += step;
    }
}

template <class HASH_ALGORITHM, class KEY>
inline
bsl::uint64_t HashUtil::computeHash(const KEY& key, const char *seedBuffer)
{
    BSLS_ASSERT_SAFE(seedBuffer);

    using bslh::hashAppend;

    HASH_ALGORITHM algorithm(seedBuffer);
    hashAppend(algorithm, key);
    return static_cast<bsl::uint64_t>(algorithm.computeHash());
}

inline
void HashUtil::initProbe(bsl::uint64_t *index,
                         bsl::uint64_t *step,
                         bsl::uint64_t  hash,
                         bsl::uint64_t  modulus)
{
    BSLS_ASSERT_SAFE(index);
    BSLS_ASSERT_SAFE(step);
    BSLS_ASSERT_SAFE(0 < modulus);

    *index = hash % modulus;
    *step  = 1 < modulus ? 1 + mix(hash) % (modulus - 1) : 0;
}

inline
bsl::uint64_t HashUtil::mix(bsl::uint64_t value)
{
    value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
    return value ^ (value >> 31);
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
