// bdlsk_seededhasher.h                                               -*-C++-*-
#ifndef INCLUDED_BDLSK_SEEDEDHASHER
#define INCLUDED_BDLSK_SEEDEDHASHER

#include <bsls_ident.h>
BSLS_IDENT("$Id: $")

//@PURPOSE: Provide a 64-bit hash functor seeded by a 64-bit integer.
//
//@CLASSES:
//  bdlsk::SeededHasher: functor applying a seeded `bslh` algorithm to keys
//
//@SEE_ALSO: bdlsk_hashutil, bslh_seededhash
//
//@DESCRIPTION: This component provides a value-semantic functor class
// template, `bdlsk::SeededHasher`, that computes 64-bit hash values of keys
// using the (template parameter) `HASH_ALGORITHM` (by default,
// `bslh::DefaultSeededHashAlgorithm`) seeded by a 64-bit integer, and the
// `hashAppend` customization point described in `bslh_hash`.  This class is
// the hashing building block of the probabilistic data structures of the
// `bdlsk` package (see {`bdlsk_hashutil`} for the package's hashing
// conventions).
//
// `bdlsk::SeededHasher` is similar to `bslh::SeededHash`, with these
// differences:
//
// * The seed is a 64-bit integer supplied at construction (rather than bytes
//   produced by a seed-generator object), and is available through the `seed`
//   accessor.  The `HASH_ALGORITHM::k_SEED_LENGTH` bytes of seed required by
//   the algorithm are derived from it by `bdlsk::HashUtil::expandSeed`, so
//   that objects constructed with the same seed hash every key identically
//   on every platform.
//
// * The seed is the (only) salient attribute of a `bdlsk::SeededHasher`:
//   two objects compare equal if and only if their seeds are equal.
//
// * The hash value returned is always 64 bits wide (`bslh::SeededHash`
//   returns `size_t`), so that several independent-looking indices can be
//   derived from it by double hashing (see `bdlsk::HashUtil::initProbe`).
//
///Choosing a Seed
///---------------
// When the keys being hashed may be chosen by an adversary, a fixed,
// well-known seed allows the adversary to craft keys that collide, degrading
// the behavior of a sketch (e.g., raising the false-positive rate of a Bloom
// filter).  In that case, use a random seed, e.g., one obtained from
// `bslh::SeedGenerator`.  Fixed seeds are appropriate when results must be
// reproducible (e.g., in tests), or when sketches built in different
// processes must be combined.  Note that the hash values produced by the
// default algorithm, `bslh::DefaultSeededHashAlgorithm`, may change between
// releases of BDE; specify a particular algorithm (e.g.,
// `bslh::SipHashAlgorithm`) if hash values must be stable across releases.
//
///Usage
///-----
// This section illustrates intended usage of this component.
//
///Example 1: Hashing Keys Reproducibly
/// - - - - - - - - - - - - - - - - - -
// Suppose we need to partition a set of user names into 16 shards, and want
// every process that uses the same configuration (a 64-bit seed) to compute
// the same shard for a given name.
//
// First, we create a hasher having the configured seed:
// ```
// const bsl::uint64_t       seed = 0x5eed;
// bdlsk::SeededHasher<>     hasher(seed);
// assert(seed == hasher.seed());
// ```
// Then, we compute the shard of a name:
// ```
// const bsl::string name("alice");
// const int         shard = static_cast<int>(hasher(name) % 16);
// assert(0 <= shard && shard < 16);
// ```
// Finally, we observe that a different hasher having the same seed computes
// the same hash value, and therefore the same shard:
// ```
// const bdlsk::SeededHasher<> otherHasher(seed);
// assert(hasher == otherHasher);
// assert(hasher(name) == otherHasher(name));
// ```

#include <bdlscm_version.h>

#include <bdlsk_hashutil.h>

#include <bslh_defaultseededhashalgorithm.h>

#include <bslmf_assert.h>

#include <bsl_cstdint.h>

namespace BloombergLP {
namespace bdlsk {

                            // ==================
                            // class SeededHasher
                            // ==================

/// This value-semantic functor class template computes 64-bit hash values
/// of keys using the (template parameter) `HASH_ALGORITHM` seeded by a
/// 64-bit integer.  `HASH_ALGORITHM` must meet the requirements of a seeded
/// `bslh` hashing algorithm (see `bslh_seededhash`).
template <class HASH_ALGORITHM = bslh::DefaultSeededHashAlgorithm>
class SeededHasher {

    BSLMF_ASSERT(0 < HASH_ALGORITHM::k_SEED_LENGTH);

    // DATA
    bsl::uint64_t d_seed;  // salient seed

    char          d_seedBuffer[HASH_ALGORITHM::k_SEED_LENGTH];
                           // seed bytes derived from `d_seed`

  public:
    // PUBLIC TYPES

    /// The type of the hash values returned by the function-call operator.
    typedef bsl::uint64_t result_type;

    // CREATORS

    /// Create a hasher having the optionally specified `seed`.  If `seed` is
    /// not specified, the seed is 0.
    explicit SeededHasher(bsl::uint64_t seed = 0);

    //! SeededHasher(const SeededHasher& original) = default;
        // Create a hasher having the same seed as the specified `original`.

    //! ~SeededHasher() = default;
        // Destroy this object.

    // MANIPULATORS

    //! SeededHasher& operator=(const SeededHasher& rhs) = default;
        // Assign to this object the seed of the specified `rhs`, and return a
        // non-`const` reference to this object.

    // ACCESSORS

    /// Return the hash value of the specified `key`, computed by the
    /// (template parameter) `HASH_ALGORITHM` seeded by the seed of this
    /// object.  A `hashAppend` overload accepting `HASH_ALGORITHM` must be
    /// available for the (template parameter) `KEY`.  Note that this method
    /// is equivalent to `HashUtil::computeHash<HASH_ALGORITHM>(key, s)`,
    /// where `s` holds the result of `HashUtil::expandSeed` applied to
    /// `seed()`.
    template <class KEY>
    result_type operator()(const KEY& key) const;

    /// Return the seed of this hasher.
    bsl::uint64_t seed() const;
};

// FREE OPERATORS

/// Return `true` if the specified `lhs` and `rhs` hashers have the same
/// value, and `false` otherwise.  Two `SeededHasher` objects have the same
/// value if they have the same seed.
template <class HASH_ALGORITHM>
bool operator==(const SeededHasher<HASH_ALGORITHM>& lhs,
                const SeededHasher<HASH_ALGORITHM>& rhs);

/// Return `true` if the specified `lhs` and `rhs` hashers do not have the
/// same value, and `false` otherwise.  Two `SeededHasher` objects do not
/// have the same value if they have different seeds.
template <class HASH_ALGORITHM>
bool operator!=(const SeededHasher<HASH_ALGORITHM>& lhs,
                const SeededHasher<HASH_ALGORITHM>& rhs);

// ============================================================================
//                             INLINE DEFINITIONS
// ============================================================================

                            // ------------------
                            // class SeededHasher
                            // ------------------

// CREATORS
template <class HASH_ALGORITHM>
inline
SeededHasher<HASH_ALGORITHM>::SeededHasher(bsl::uint64_t seed)
: d_seed(seed)
{
    HashUtil::expandSeed(d_seedBuffer, sizeof d_seedBuffer, seed);
}

// ACCESSORS
template <class HASH_ALGORITHM>
template <class KEY>
inline
typename SeededHasher<HASH_ALGORITHM>::result_type
SeededHasher<HASH_ALGORITHM>::operator()(const KEY& key) const
{
    return HashUtil::computeHash<HASH_ALGORITHM>(key, d_seedBuffer);
}

template <class HASH_ALGORITHM>
inline
bsl::uint64_t SeededHasher<HASH_ALGORITHM>::seed() const
{
    return d_seed;
}

}  // close package namespace

// FREE OPERATORS
template <class HASH_ALGORITHM>
inline
bool bdlsk::operator==(const SeededHasher<HASH_ALGORITHM>& lhs,
                       const SeededHasher<HASH_ALGORITHM>& rhs)
{
    return lhs.seed() == rhs.seed();
}

template <class HASH_ALGORITHM>
inline
bool bdlsk::operator!=(const SeededHasher<HASH_ALGORITHM>& lhs,
                       const SeededHasher<HASH_ALGORITHM>& rhs)
{
    return lhs.seed() != rhs.seed();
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
