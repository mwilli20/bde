// bdlc_linkedhashtable.cpp                                           -*-C++-*-
#include <bdlc_linkedhashtable.h>

#include <bsls_ident.h>
BSLS_IDENT_RCSID(bdlc_linkedhashtable_cpp,"$Id$ $CSID$")

#include <bslim_printer.h>

#include <bsl_ostream.h>

namespace BloombergLP {
namespace bdlc {

                       // ------------------------------
                       // struct LinkedHashTableOrdering
                       // ------------------------------

// CLASS METHODS
bsl::ostream& LinkedHashTableOrdering::print(bsl::ostream& stream,
                                             Enum          value,
                                             int           level,
                                             int           spacesPerLevel)
{
    bslim::Printer printer(&stream, level, spacesPerLevel);
    printer.start(true);  // 'true' -> suppress '['
    stream << toAscii(value);
    printer.end(true);    // 'true' -> suppress ']'

    return stream;
}

const char *LinkedHashTableOrdering::toAscii(Enum value)
{
#define CASE(X) case(e_ ## X): return #X

    switch(value) {
        CASE(INSERTION_ORDER);                                        // RETURN
        CASE(WRITE_ORDER);                                            // RETURN
        CASE(ACCESS_ORDER);                                           // RETURN
      default: {
        return "(* UNKNOWN *)";                                       // RETURN
      } break;
    }

#undef CASE
}

}  // close package namespace

// FREE OPERATORS
bsl::ostream& bdlc::operator<<(bsl::ostream&                 stream,
                               LinkedHashTableOrdering::Enum value)
{
    return LinkedHashTableOrdering::print(stream, value, 0, -1);
}

}  // close enterprise namespace

// ----------------------------------------------------------------------------
// Copyright 2026 Bloomberg Finance L.P.
//
// Licensed under the Apache License, Version 2.0 (the "License"); you may not
// use this file except in compliance with the License.  You may obtain a copy
// of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS, WITHOUT
// WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.  See the
// License for the specific language governing permissions and limitations
// under the License.
// ----------------------------- END-OF-FILE ----------------------------------
