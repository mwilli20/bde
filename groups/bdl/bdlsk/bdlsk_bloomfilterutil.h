// bdlsk_bloomfilterutil.h                                            -*-C++-*-
#ifndef INCLUDED_BDLSK_BLOOMFILTERUTIL
#define INCLUDED_BDLSK_BLOOMFILTERUTIL

#include <bsls_ident.h>
BSLS_IDENT("$Id: $")

//@PURPOSE: Provide sizing and estimation functions for Bloom filters.
//
//@CLASSES:
//  bdlsk::BloomFilterUtil: namespace for Bloom filter parameter math
//
//@SEE_ALSO: bdlsk_bloomfilter, bdlsk_countingbloomfilter
//
//@DESCRIPTION: This component provides a utility `struct`,
// `bdlsk::BloomFilterUtil`, that is a namespace for functions that choose the
// parameters of a Bloom filter (the number of bits, `m`, and the number of
// hash functions, `k`) for a given number of items, `n`, and target
// false-positive rate, `p`, and that estimate the false-positive rate and the
// number of items of a Bloom filter.  These functions apply equally to
// `bdlsk::BloomFilter` and to `bdlsk::CountingBloomFilter` (for which `m` is
// the number of counters, and a "set bit" is a non-zero counter).
//
///Bloom Filter Mathematics
///------------------------
// After `n` distinct items have been inserted into a Bloom filter having `m`
// bits and `k` (independent, uniform) hash functions, the probability that a
// given bit is still 0 is `(1 - 1/m)^(k n)`, which is approximately
// `exp(-k n / m)`.  A key that was not inserted is reported as (possibly)
// present only if all of its `k` bits are set, so the false-positive rate is
// approximately:
// ```
// p = (1 - exp(-k n / m))^k
// ```
// For given `m` and `n`, `p` is minimized when `k = (m / n) ln 2`, giving
// `p = 2^-k`; conversely, for given `n` and `p`, the number of bits required
// is:
// ```
// m = -n ln p / (ln 2)^2      (about 9.6 bits per item for p = 1%)
// ```
// Given the number, `X`, of bits actually set in a filter, the probability
// that a non-inserted key is reported as present is `(X / m)^k`, and the
// number of distinct items inserted can be estimated (Swamidass and Baldi,
// 2007) as:
// ```
// n* = -(m / k) ln(1 - X / m)
// ```
// See: B. H. Bloom, "Space/Time Trade-offs in Hash Coding with Allowable
// Errors", Communications of the ACM 13(7), 1970; and S. J. Swamidass,
// P. Baldi, "Mathematical Correction for Fingerprint Similarity Measures to
// Improve Chemical Retrieval", Journal of Chemical Information and Modeling
// 47(3), 2007.
//
///Blocked Bloom Filters
///---------------------
// A *blocked* Bloom filter (`BloomFilterUtil::e_BLOCKED` layout) divides its
// `m` bits into blocks of `k_BITS_PER_BLOCK` (512) bits, i.e., one 64-byte
// cache line, and sets (or tests) all `k` bits of a key in a single block
// chosen by the hash of the key, so that an operation touches one block of
// memory instead of `k` random locations.  Because the keys are not spread
// evenly over the blocks (the number of keys in a block follows,
// approximately, a Poisson distribution with mean `n * 512 / m`), a blocked
// filter has a higher false-positive rate than a standard filter having the
// same `m`, `k`, and `n`:
// ```
// p = sum over i >= 0 of Poisson(i; n * 512 / m) * (1 - (1 - 1/512)^(k i))^k
// ```
// (the `k` bits of a key are at independent positions of its block).
// `blockedFalsePositiveRate` evaluates this expression, and
// `optimalNumBitsBlocked` returns the number of bits (a multiple of 512) for
// which a blocked filter achieves a target rate; for rates of 1%, 0.1%, and
// 0.01%, it is about 3%, 9%, and 18% larger, respectively, than the number
// returned by `optimalNumBits`.
//
// See: F. Putze, P. Sanders, J. Singler, "Cache-, Hash- and Space-Efficient
// Bloom Filters", Proceedings of the 6th Workshop on Experimental Algorithms
// (WEA 2007).
//
///Usage
///-----
// This section illustrates intended usage of this component.
//
///Example 1: Sizing a Bloom Filter
/// - - - - - - - - - - - - - - - -
// Suppose we expect to insert one million items into a Bloom filter, and can
// tolerate a false-positive rate of 1%.
//
// First, we compute the number of bits and the number of hash functions
// required:
// ```
// const bsl::size_t numItems = 1000000;
// const double      fpRate   = 0.01;
//
// const bsl::size_t numBits   = bdlsk::BloomFilterUtil::optimalNumBits(
//                                                                  numItems,
//                                                                  fpRate);
// const int         numHashes = bdlsk::BloomFilterUtil::optimalNumHashes(
//                                                                  numBits,
//                                                                  numItems);
// assert(9585059 == numBits);  // about 1.2 MB
// assert(7       == numHashes);
// ```
// Then, we compute the false-positive rate that a filter having those
// parameters achieves, and observe that it is very close to our target
// (slightly above it, because the optimal number of hash functions, 6.64, was
// rounded to 7):
// ```
// const double rate = bdlsk::BloomFilterUtil::falsePositiveRate(numBits,
//                                                               numHashes,
//                                                               numItems);
// assert(0.0099 < rate && rate < 0.0101);
// ```
// Finally, we observe how quickly the false-positive rate degrades if twice
// as many items as expected are inserted:
// ```
// const double overloadedRate = bdlsk::BloomFilterUtil::falsePositiveRate(
//                                                              numBits,
//                                                              numHashes,
//                                                              2 * numItems);
// assert(0.15 < overloadedRate && overloadedRate < 0.16);
// ```

#include <bdlscm_version.h>

#include <bsl_cstddef.h>

namespace BloombergLP {
namespace bdlsk {

                           // ======================
                           // struct BloomFilterUtil
                           // ======================

/// This utility `struct` provides a namespace for functions that choose the
/// parameters of Bloom filters and estimate their properties.  See {Bloom
/// Filter Mathematics}.
struct BloomFilterUtil {

    // PUBLIC TYPES

    /// Enumerate the layouts of the bits of a Bloom filter.  See {Blocked
    /// Bloom Filters}.
    enum Layout {
        e_STANDARD = 0,  // the bits of a key are anywhere in the filter
        e_BLOCKED  = 1   // the bits of a key are in one block of
                         // `k_BITS_PER_BLOCK` bits
    };

    // PUBLIC CONSTANTS
    enum {
        k_MAX_OPTIMAL_NUM_HASHES = 64,  // upper bound on `optimalNumHashes`

        k_BITS_PER_BLOCK         = 512  // bits per block (one 64-byte cache
                                        // line) of the `e_BLOCKED` layout
    };

    // CLASS METHODS

    /// Return the approximate false-positive rate of a blocked Bloom filter
    /// (see {Blocked Bloom Filters}) having the specified `numBits` bits and
    /// `numHashes` hash functions after the specified `numItems` distinct
    /// items have been inserted.  Return 1 if `0 == numBits`, and 0 if
    /// `0 < numBits` and `0 == numItems`.  The behavior is undefined unless
    /// `0 < numHashes <= k_BITS_PER_BLOCK` and `numBits` is a multiple of
    /// `k_BITS_PER_BLOCK`.  Note that this computation takes time
    /// proportional to the square root of the mean number of items per
    /// block.
    static double blockedFalsePositiveRate(bsl::size_t numBits,
                                           int         numHashes,
                                           bsl::size_t numItems);

    /// Return the estimated number of distinct items inserted into a Bloom
    /// filter having the specified `numBits` bits, of which the specified
    /// `numBitsSet` are set, and the specified `numHashes` hash functions,
    /// computed as `-(numBits / numHashes) * ln(1 - numBitsSet / numBits)`.
    /// Return 0 if `0 == numBitsSet`, and positive infinity if
    /// `0 < numBitsSet` and `numBitsSet == numBits`.  The behavior is
    /// undefined unless `0 < numHashes` and `numBitsSet <= numBits`.
    static double estimateNumItems(bsl::size_t numBits,
                                   int         numHashes,
                                   bsl::size_t numBitsSet);

    /// Return the approximate false-positive rate of a Bloom filter having
    /// the specified `numBits` bits and `numHashes` hash functions after the
    /// specified `numItems` distinct items have been inserted, computed as
    /// `(1 - exp(-numHashes * numItems / numBits))^numHashes`.  Return 1 if
    /// `0 == numBits`.  The behavior is undefined unless `0 < numHashes`.
    static double falsePositiveRate(bsl::size_t numBits,
                                    int         numHashes,
                                    bsl::size_t numItems);

    /// Return the probability that a key that was not inserted into a Bloom
    /// filter having the specified `numBits` bits, of which the specified
    /// `numBitsSet` are set, and the specified `numHashes` hash functions is
    /// reported as present, computed as `(numBitsSet / numBits)^numHashes`.
    /// Return 1 if `0 == numBits`.  The behavior is undefined unless
    /// `0 < numHashes` and `numBitsSet <= numBits`.
    static double falsePositiveRateFromFill(bsl::size_t numBits,
                                            int         numHashes,
                                            bsl::size_t numBitsSet);

    /// Return the number of bits, `m`, a Bloom filter requires to have the
    /// specified `falsePositiveRate` after the specified `expectedNumItems`
    /// distinct items have been inserted, when used with the optimal
    /// (real-valued) number of hash functions.  The result is
    /// `ceil(-n * ln(falsePositiveRate) / (ln 2)^2)`, where `n` is
    /// `expectedNumItems`, or 1 if `0 == expectedNumItems`.  The behavior is
    /// undefined unless `0 < falsePositiveRate < 1` and the result is
    /// representable as `bsl::size_t`.  Note that, because
    /// `optimalNumHashes(m, expectedNumItems)` rounds the number of hash
    /// functions to an integer, the false-positive rate actually achieved
    /// can be slightly (typically less than 10%) above or below
    /// `falsePositiveRate`; it can be checked with `falsePositiveRate`.
    static bsl::size_t optimalNumBits(bsl::size_t expectedNumItems,
                                      double      falsePositiveRate);

    /// Return a multiple of `k_BITS_PER_BLOCK`, `m`, such that a blocked
    /// Bloom filter (see {Blocked Bloom Filters}) having `m` bits and
    /// `optimalNumHashes(m, expectedNumItems)` hash functions has a
    /// false-positive rate (as computed by `blockedFalsePositiveRate`) of at
    /// most the specified `falsePositiveRate` after the specified
    /// `expectedNumItems` distinct items have been inserted, and a blocked
    /// filter having `m - k_BITS_PER_BLOCK` bits (and its optimal number of
    /// hash functions) does not; return `k_BITS_PER_BLOCK` if
    /// `0 == expectedNumItems`.  The behavior is undefined unless
    /// `0 < falsePositiveRate < 1` and the result is representable as
    /// `bsl::size_t`.  Note that `m` is found by a search that evaluates
    /// `blockedFalsePositiveRate` a few dozen times.
    static bsl::size_t optimalNumBitsBlocked(bsl::size_t expectedNumItems,
                                             double      falsePositiveRate);

    /// Return the number of hash functions that minimizes the false-positive
    /// rate of a Bloom filter having the specified `numBits` bits after the
    /// specified `expectedNumItems` distinct items have been inserted:
    /// `(numBits / n) * ln 2` rounded to the nearest integer, where `n` is
    /// `expectedNumItems`, or 1 if `0 == expectedNumItems`, and the result is
    /// clamped to the range `[1 .. k_MAX_OPTIMAL_NUM_HASHES]`.
    static int optimalNumHashes(bsl::size_t numBits,
                                bsl::size_t expectedNumItems);
};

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
