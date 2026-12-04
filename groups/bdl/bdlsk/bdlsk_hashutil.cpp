// bdlsk_hashutil.cpp                                                 -*-C++-*-
#include <bdlsk_hashutil.h>

#include <bsls_ident.h>
BSLS_IDENT_RCSID(bdlsk_hashutil_cpp,"$Id$ $CSID$")

namespace BloombergLP {
namespace bdlsk {

                              // ---------------
                              // struct HashUtil
                              // ---------------

// CLASS METHODS
void HashUtil::expandSeed(char          *seedBuffer,
                          bsl::size_t    seedLength,
                          bsl::uint64_t  seed)
{
    BSLS_ASSERT(seedBuffer || 0 == seedLength);

    bsl::uint64_t state = seed;
    bsl::size_t   i     = 0;

    while (i < seedLength) {
        state += 0x9e3779b97f4a7c15ULL;
        bsl::uint64_t output = mix(state);

        for (int byte = 0; byte < 8 && i < seedLength; ++byte, ++i) {
            seedBuffer[i] = static_cast<char>(output & 0xff);
            output >>= 8;
        }
    }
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
