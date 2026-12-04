// bdlc_timerwheel.cpp                                                -*-C++-*-
#include <bdlc_timerwheel.h>

#include <bsls_ident.h>
BSLS_IDENT_RCSID(bdlc_timerwheel_cpp,"$Id$ $CSID$")

#include <bsls_assert.h>

namespace BloombergLP {
namespace bdlc {
namespace {

typedef bsls::Types::Uint64 Uint64;

const Uint64 k_NANOSECONDS_PER_SECOND = 1000000000;

/// Load into the specified `high` and `low` the high and low 64 bits of
/// the 128-bit product of the specified `a` and `b`, plus the specified
/// `addend`.
void multiplyAdd(Uint64 *high, Uint64 *low, Uint64 a, Uint64 b, Uint64 addend)
{
    const Uint64 mask = 0xFFFFFFFFULL;
    const Uint64 a0   = a & mask;
    const Uint64 a1   = a >> 32;
    const Uint64 b0   = b & mask;
    const Uint64 b1   = b >> 32;

    const Uint64 p00 = a0 * b0;
    const Uint64 p01 = a0 * b1;
    const Uint64 p10 = a1 * b0;
    const Uint64 p11 = a1 * b1;

    const Uint64 middle = (p00 >> 32) + (p01 & mask) + (p10 & mask);

    Uint64 lo = (middle << 32) | (p00 & mask);
    Uint64 hi = p11 + (p01 >> 32) + (p10 >> 32) + (middle >> 32);

    lo += addend;
    if (lo < addend) {
        ++hi;
    }
    *high = hi;
    *low  = lo;
}

/// Load into the specified `quotient` and `remainder` the quotient and
/// remainder of the 128-bit value having the specified `high` and `low` 64
/// bits divided by the specified `divisor`.  Return 0 on success, and a
/// non-zero value (with no effect) if the quotient does not fit in 64 bits.
/// The behavior is undefined unless `0 < divisor`.
int divide(Uint64 *quotient,
           Uint64 *remainder,
           Uint64  high,
           Uint64  low,
           Uint64  divisor)
{
    BSLS_ASSERT(0 < divisor);

    if (0 == high) {
        *quotient  = low / divisor;
        *remainder = low % divisor;
        return 0;                                                     // RETURN
    }
    if (high >= divisor) {
        return 1;                                                     // RETURN
    }

    // Shift-subtract long division; the running remainder stays below
    // `divisor`, so its shifted value fits in 65 bits (`carry` holds the
    // 65th).

    Uint64 rem = high;
    Uint64 quo = 0;
    for (int i = 63; i >= 0; --i) {
        const bool carry = 0 != (rem >> 63);
        rem = (rem << 1) | ((low >> i) & 1);
        quo <<= 1;
        if (carry || rem >= divisor) {
            rem -= divisor;
            quo |= 1;
        }
    }
    *quotient  = quo;
    *remainder = rem;
    return 0;
}

}  // close unnamed namespace

                        // --------------------------
                        // struct TimerWheel_TimeUtil
                        // --------------------------

// CLASS METHODS
int TimerWheel_TimeUtil::durationToTicks(Uint64                    *result,
                                         const bsls::TimeInterval&  duration,
                                         bsls::Types::Int64         resolution,
                                         bool                       roundUp)
{
    BSLS_ASSERT(result);
    BSLS_ASSERT(bsls::TimeInterval() <= duration);
    BSLS_ASSERT(0 < resolution);

    Uint64 high;
    Uint64 low;
    multiplyAdd(&high,
                &low,
                static_cast<Uint64>(duration.seconds()),
                k_NANOSECONDS_PER_SECOND,
                static_cast<Uint64>(duration.nanoseconds()));

    Uint64 quotient;
    Uint64 remainder;
    if (0 != divide(&quotient,
                    &remainder,
                    high,
                    low,
                    static_cast<Uint64>(resolution))) {
        return 1;                                                     // RETURN
    }
    if (roundUp && 0 != remainder) {
        if (~static_cast<Uint64>(0) == quotient) {
            return 1;                                                 // RETURN
        }
        ++quotient;
    }
    *result = quotient;
    return 0;
}

int TimerWheel_TimeUtil::ticksToDuration(bsls::TimeInterval *result,
                                         Uint64              ticks,
                                         bsls::Types::Int64  resolution)
{
    BSLS_ASSERT(result);
    BSLS_ASSERT(0 < resolution);

    Uint64 high;
    Uint64 low;
    multiplyAdd(&high, &low, ticks, static_cast<Uint64>(resolution), 0);

    Uint64 seconds;
    Uint64 nanoseconds;
    if (0 != divide(&seconds,
                    &nanoseconds,
                    high,
                    low,
                    k_NANOSECONDS_PER_SECOND)
     || seconds > static_cast<Uint64>(~static_cast<Uint64>(0) >> 1)) {
        return 1;                                                     // RETURN
    }
    *result = bsls::TimeInterval(static_cast<bsls::Types::Int64>(seconds),
                                 static_cast<int>(nanoseconds));
    return 0;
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
