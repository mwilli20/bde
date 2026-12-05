// bdlc_sorteduniquetag.h                                             -*-C++-*-
#ifndef INCLUDED_BDLC_SORTEDUNIQUETAG
#define INCLUDED_BDLC_SORTEDUNIQUETAG

#include <bsls_ident.h>
BSLS_IDENT("$Id: $")

//@PURPOSE: Provide a tag type indicating sorted input without duplicates.
//
//@CLASSES:
//   bdlc::SortedUniqueTag: tag type indicating sorted, unique input
//
//@SEE_ALSO: bdlc_sortedvectorset, bdlc_sortedvectormap
//
//@DESCRIPTION: This component defines an empty tag type,
// `bdlc::SortedUniqueTag`, that is passed to the constructors and `insert`
// methods of the sorted-vector containers (`bdlc::SortedVectorSet` and
// `bdlc::SortedVectorMap`) to select overloads that require, as a
// precondition, that the supplied input is already sorted by the container's
// comparator and contains no two equivalent keys, so that no sorting or
// duplicate removal is performed.  It corresponds to the C++23
// `std::sorted_unique_t` type.
//
///Usage
///-----
// In this section we show intended use of this component.
//
///Example 1: Selecting an Overload with the Tag
///- - - - - - - - - - - - - - - - - - - - - - -
// Suppose a function can process its input faster if the caller promises
// that the input is sorted and unique.  We provide an overload selected by
// passing a `bdlc::SortedUniqueTag` object.
//
// First, we define the two overloads:
// ```
// /// Return the number of distinct values in the specified `values`.
// bsl::size_t countDistinct(const bsl::vector<int>& values)
// {
//     bsl::vector<int> sorted(values, values.get_allocator());
//     bsl::sort(sorted.begin(), sorted.end());
//     return bsl::unique(sorted.begin(), sorted.end()) - sorted.begin();
// }
//
// /// Return the number of distinct values in the specified `values`.  The
// /// behavior is undefined unless `values` is sorted and unique.
// bsl::size_t countDistinct(bdlc::SortedUniqueTag,
//                           const bsl::vector<int>& values)
// {
//     return values.size();
// }
// ```
// Then, we call each overload:
// ```
// bslma::TestAllocator ta("test", veryVeryVeryVerbose);
//
// bsl::vector<int> values(&ta);
// values.push_back(1);
// values.push_back(3);
// values.push_back(7);
//
// assert(3 == countDistinct(values));
// assert(3 == countDistinct(bdlc::SortedUniqueTag(), values));
// ```

#include <bdlscm_version.h>

#include <bslmf_istriviallycopyable.h>
#include <bslmf_nestedtraitdeclaration.h>

namespace BloombergLP {
namespace bdlc {

                           // ======================
                           // struct SortedUniqueTag
                           // ======================

/// This empty `struct` is a tag type used to select the overloads of
/// constructors and `insert` methods of the sorted-vector containers that
/// require (as a precondition) that the supplied input is sorted with
/// respect to the container's comparator and contains no two equivalent
/// keys.  It corresponds to the C++23 `std::sorted_unique_t` type.
struct SortedUniqueTag {

    // TRAITS
    BSLMF_NESTED_TRAIT_DECLARATION(SortedUniqueTag,
                                   bsl::is_trivially_copyable);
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
