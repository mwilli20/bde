// bdlsk_bloomfilterutil.cpp                                          -*-C++-*-
#include <bdlsk_bloomfilterutil.h>

#include <bsls_ident.h>
BSLS_IDENT_RCSID(bdlsk_bloomfilterutil_cpp,"$Id$ $CSID$")

#include <bsls_assert.h>
#include <bsls_review.h>

#include <bsl_cmath.h>
#include <bsl_limits.h>

namespace BloombergLP {
namespace bdlsk {

namespace {

/// The natural logarithm of 2.
const double k_LN2 = 0.693147180559945309417232121458176568;

/// Return the natural logarithm of the factorial of the specified `n`.
double logFactorial(double n)
{
    if (n < 16.0) {
        double result = 0.0;
        for (double i = 2.0; i <= n; i += 1.0) {
            result += bsl::log(i);
        }
        return result;                                                // RETURN
    }

    // Stirling's series, accurate to better than 1e-12 for `16 <= n`.

    const double k_LN_2PI = 1.83787706640934548356065947281123527;
    const double n2       = n * n;
    return n * bsl::log(n) - n + 0.5 * (k_LN_2PI + bsl::log(n))
         + 1.0 / (12.0 * n) - 1.0 / (360.0 * n * n2)
         + 1.0 / (1260.0 * n * n2 * n2);
}

}  // close unnamed namespace

                           // ----------------------
                           // struct BloomFilterUtil
                           // ----------------------

// CLASS METHODS
double BloomFilterUtil::blockedFalsePositiveRate(bsl::size_t numBits,
                                                 int         numHashes,
                                                 bsl::size_t numItems)
{
    BSLS_ASSERT(0 < numHashes);
    BSLS_ASSERT(numHashes <= k_BITS_PER_BLOCK);
    BSLS_ASSERT(0 == numBits % k_BITS_PER_BLOCK);

    if (0 == numBits) {
        return 1.0;                                                   // RETURN
    }
    if (0 == numItems) {
        return 0.0;                                                   // RETURN
    }

    const double k      = static_cast<double>(numHashes);
    const double lambda = static_cast<double>(numItems)
                        / static_cast<double>(numBits / k_BITS_PER_BLOCK);
    const double logLambda = bsl::log(lambda);

    // Probability that a given bit of a block is not set by one key (whose
    // `k` bits are at independent positions).

    const double unsetByOne = bsl::pow(
                          1.0 - 1.0 / static_cast<double>(k_BITS_PER_BLOCK),
                          k);

    // Sum the terms within 12 standard deviations (plus a margin for small
    // means) of the mean of the Poisson distribution; the omitted terms are
    // negligible.

    const double spread = 12.0 * bsl::sqrt(lambda) + 12.0;
    const double first  = lambda > spread ? bsl::floor(lambda - spread) : 0.0;
    const double last   = bsl::ceil(lambda + spread);

    double result = 0.0;
    for (double i = first; i <= last; i += 1.0) {
        const double pmf  = bsl::exp(-lambda + i * logLambda
                                                         - logFactorial(i));
        const double fill = 1.0 - bsl::pow(unsetByOne, i);
        result += pmf * bsl::pow(fill, k);
    }
    return result < 1.0 ? result : 1.0;
}

double BloomFilterUtil::estimateNumItems(bsl::size_t numBits,
                                         int         numHashes,
                                         bsl::size_t numBitsSet)
{
    BSLS_ASSERT(0 < numHashes);
    BSLS_ASSERT(numBitsSet <= numBits);

    if (0 == numBitsSet) {
        return 0.0;                                                   // RETURN
    }

    if (numBitsSet == numBits) {
        return bsl::numeric_limits<double>::infinity();               // RETURN
    }

    const double m = static_cast<double>(numBits);
    const double x = static_cast<double>(numBitsSet);

    return -(m / numHashes) * bsl::log(1.0 - x / m);
}

double BloomFilterUtil::falsePositiveRate(bsl::size_t numBits,
                                          int         numHashes,
                                          bsl::size_t numItems)
{
    BSLS_ASSERT(0 < numHashes);

    if (0 == numBits) {
        return 1.0;                                                   // RETURN
    }

    const double k = static_cast<double>(numHashes);
    const double m = static_cast<double>(numBits);
    const double n = static_cast<double>(numItems);

    return bsl::pow(1.0 - bsl::exp(-k * n / m), k);
}

double BloomFilterUtil::falsePositiveRateFromFill(bsl::size_t numBits,
                                                  int         numHashes,
                                                  bsl::size_t numBitsSet)
{
    BSLS_ASSERT(0 < numHashes);
    BSLS_ASSERT(numBitsSet <= numBits);

    if (0 == numBits) {
        return 1.0;                                                   // RETURN
    }

    const double fill = static_cast<double>(numBitsSet)
                      / static_cast<double>(numBits);

    return bsl::pow(fill, static_cast<double>(numHashes));
}

bsl::size_t BloomFilterUtil::optimalNumBits(bsl::size_t expectedNumItems,
                                            double      falsePositiveRate)
{
    BSLS_ASSERT(0.0 < falsePositiveRate);
    BSLS_ASSERT(      falsePositiveRate < 1.0);

    const double n    = 0 == expectedNumItems
                      ? 1.0
                      : static_cast<double>(expectedNumItems);
    const double bits = bsl::ceil(-n * bsl::log(falsePositiveRate)
                                  / (k_LN2 * k_LN2));

    BSLS_ASSERT(bits < static_cast<double>(
                                     bsl::numeric_limits<bsl::size_t>::max()));

    return bits < 1.0 ? 1 : static_cast<bsl::size_t>(bits);
}

bsl::size_t BloomFilterUtil::optimalNumBitsBlocked(
                                                bsl::size_t expectedNumItems,
                                                double      falsePositiveRate)
{
    BSLS_ASSERT(0.0 < falsePositiveRate);
    BSLS_ASSERT(      falsePositiveRate < 1.0);

    if (0 == expectedNumItems) {
        return k_BITS_PER_BLOCK;                                      // RETURN
    }

    const bsl::size_t n         = expectedNumItems;
    const bsl::size_t blockBits = k_BITS_PER_BLOCK;

    // Work in units of blocks.  `lo` blocks are known to be too few (or are
    // the lower bound 0), and `hi` blocks are known to suffice.

    const bsl::size_t maxBlocks = bsl::numeric_limits<bsl::size_t>::max()
                                                                 / blockBits;

    bsl::size_t lo = 0;
    bsl::size_t hi = (optimalNumBits(n, falsePositiveRate) + blockBits - 1)
                                                                 / blockBits;
    for (;;) {
        const int k = optimalNumHashes(hi * blockBits, n);
        if (blockedFalsePositiveRate(hi * blockBits, k, n)
                                                       <= falsePositiveRate) {
            break;
        }
        lo = hi;
        BSLS_ASSERT(hi <= maxBlocks - hi / 8 - 1);
        hi += hi / 8 + 1;
    }

    while (lo + 1 < hi) {
        const bsl::size_t mid = lo + (hi - lo) / 2;
        const int         k   = optimalNumHashes(mid * blockBits, n);
        if (blockedFalsePositiveRate(mid * blockBits, k, n)
                                                       <= falsePositiveRate) {
            hi = mid;
        }
        else {
            lo = mid;
        }
    }
    return hi * blockBits;
}

int BloomFilterUtil::optimalNumHashes(bsl::size_t numBits,
                                      bsl::size_t expectedNumItems)
{
    const double n = 0 == expectedNumItems
                   ? 1.0
                   : static_cast<double>(expectedNumItems);
    const double k = bsl::floor(static_cast<double>(numBits) / n * k_LN2
                                                                       + 0.5);

    if (k < 1.0) {
        return 1;                                                     // RETURN
    }

    if (k > static_cast<double>(k_MAX_OPTIMAL_NUM_HASHES)) {
        return k_MAX_OPTIMAL_NUM_HASHES;                              // RETURN
    }

    return static_cast<int>(k);
}

}  // close package namespace
}  // close enterprise namespace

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
