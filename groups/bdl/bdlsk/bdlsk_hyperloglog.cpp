// bdlsk_hyperloglog.cpp                                              -*-C++-*-
#include <bdlsk_hyperloglog.h>

#include <bsls_ident.h>
BSLS_IDENT_RCSID(bdlsk_hyperloglog_cpp,"$Id$ $CSID$")

#include <bsl_limits.h>

namespace BloombergLP {
namespace bdlsk {

                          // ----------------------
                          // struct HyperLogLog_Imp
                          // ----------------------

// CLASS METHODS
double HyperLogLog_Imp::estimate(const bsl::uint64_t *histogram,
                                 int                  q,
                                 bsl::uint64_t        numRegisters)
{
    BSLS_ASSERT(histogram);
    BSLS_ASSERT(1 <= q);
    BSLS_ASSERT(1 <= numRegisters);

    // See O. Ertl, "New cardinality estimation algorithms for HyperLogLog
    // sketches", arXiv:1702.01284, 2017, Algorithm 6 (improved raw
    // estimator).  With `q` hash bits per rank, a register holds a value in
    // `[0 .. q + 1]`; `histogram[k]` is the number of registers holding `k`.

#ifdef BSLS_ASSERT_SAFE_IS_ACTIVE
    bsl::uint64_t sum = 0;
    for (int k = 0; k <= q + 1; ++k) {
        sum += histogram[k];
    }
    BSLS_ASSERT_SAFE(numRegisters == sum);
#endif

    if (numRegisters == histogram[0]) {
        return 0;                                                     // RETURN
    }

    const double m = static_cast<double>(numRegisters);

    double z = m * tau(1.0 - static_cast<double>(histogram[q + 1]) / m);
    for (int k = q; 1 <= k; --k) {
        z = 0.5 * (z + static_cast<double>(histogram[k]));
    }
    z += m * sigma(static_cast<double>(histogram[0]) / m);

    // `alpha_inf = 1 / (2 ln 2)`

    const double alphaInfinity = 0.72134752044448170367996234050095;

    return alphaInfinity * m * m / z;
}

double HyperLogLog_Imp::sigma(double x)
{
    BSLS_ASSERT(0 <= x);
    BSLS_ASSERT(x <= 1);

    if (1 == x) {
        return bsl::numeric_limits<double>::infinity();               // RETURN
    }

    // Sum the terms `x^(2^k) 2^(k-1)` until the sum stops changing.

    double y = 1;
    double z = x;
    double previous;
    do {
        x        *= x;
        previous  = z;
        z        += x * y;
        y        += y;
    } while (z != previous);

    return z;
}

double HyperLogLog_Imp::tau(double x)
{
    BSLS_ASSERT(0 <= x);
    BSLS_ASSERT(x <= 1);

    if (0 == x || 1 == x) {
        return 0;                                                     // RETURN
    }

    // Subtract the terms `(1 - x^(2^-k))^2 2^-k` until the result stops
    // changing.

    double y = 1;
    double z = 1 - x;
    double previous;
    do {
        x         = bsl::sqrt(x);
        previous  = z;
        y        *= 0.5;
        z        -= (1 - x) * (1 - x) * y;
    } while (z != previous);

    return z / 3;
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
