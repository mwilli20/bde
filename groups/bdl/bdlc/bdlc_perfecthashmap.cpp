// bdlc_perfecthashmap.cpp                                            -*-C++-*-
#include <bdlc_perfecthashmap.h>

#include <bsls_ident.h>
BSLS_IDENT_RCSID(bdlc_perfecthashmap_cpp,"$Id$ $CSID$")

#include <bslma_allocator.h>

#include <bsl_algorithm.h>

///Implementation Notes
///--------------------
// `PerfectHashMap_Imp::build` follows Section 3 of Pibiri and Trani, "PTHash:
// Revisiting FCH Minimal Perfect Hashing" (SIGIR 2021):
//
// 1. Identical hash codes are detected up front (by sorting), since no pilot
//    can separate two keys whose hash codes are identical.
// 2. The keys are distributed among `B` buckets using the skewed mapping of
//    Section 3.1 (approximately 60% of the keys into 30% of the buckets),
//    and grouped by bucket with a counting sort.
// 3. The buckets are ordered by non-increasing size (ties broken by bucket
//    index, so that the result is deterministic) with a counting sort.
// 4. For each bucket in that order, the smallest pilot `k` for which the
//    positions of all keys in the bucket are free (and mutually distinct) is
//    found by linear search (Section 3.2).
// 5. Positions `p >= n` that were taken are remapped to the free positions
//    in `[0, n)`, in increasing order (Section 3.4, "minimality").
//
// All temporary memory is obtained from the object's allocator, and the
// object is modified only after all memory has been allocated, which
// provides the strong exception-safety guarantee.

namespace BloombergLP {
namespace bdlc {

                         // ------------------------
                         // class PerfectHashMap_Imp
                         // ------------------------

// PUBLIC CLASS DATA
const bsls::Types::Uint64 PerfectHashMap_Imp::k_BUCKETS_FACTOR;
const bsls::Types::Uint64 PerfectHashMap_Imp::k_MAX_PILOT;
const bsls::Types::Uint64 PerfectHashMap_Imp::k_DENSE_THRESHOLD;
const bsls::Types::Uint64 PerfectHashMap_Imp::k_MAX_NUM_KEYS;

// CREATORS
PerfectHashMap_Imp::PerfectHashMap_Imp(const allocator_type& allocator)
: d_pilots(allocator.mechanism())
, d_remap(allocator.mechanism())
, d_numKeys(0)
, d_tableSize(0)
, d_numBuckets(0)
, d_numDenseBuckets(0)
, d_tableSizeMultiplier(0)
, d_denseMultiplier(0)
, d_sparseMultiplier(0)
{
}

PerfectHashMap_Imp::PerfectHashMap_Imp(const PerfectHashMap_Imp& original,
                                       const allocator_type&     allocator)
: d_pilots(original.d_pilots, allocator.mechanism())
, d_remap(original.d_remap, allocator.mechanism())
, d_numKeys(original.d_numKeys)
, d_tableSize(original.d_tableSize)
, d_numBuckets(original.d_numBuckets)
, d_numDenseBuckets(original.d_numDenseBuckets)
, d_tableSizeMultiplier(original.d_tableSizeMultiplier)
, d_denseMultiplier(original.d_denseMultiplier)
, d_sparseMultiplier(original.d_sparseMultiplier)
{
}

PerfectHashMap_Imp::~PerfectHashMap_Imp()
{
    BSLS_ASSERT_SAFE(d_numKeys <= d_tableSize);
    BSLS_ASSERT_SAFE(d_numBuckets == d_pilots.length());
    BSLS_ASSERT_SAFE(d_tableSize - d_numKeys == d_remap.length());
}

// MANIPULATORS
int PerfectHashMap_Imp::build(bsl::vector<bsl::size_t> *collisions,
                              const Uint64             *hashes,
                              bsl::size_t               numHashes)
{
    BSLS_ASSERT(collisions);
    BSLS_ASSERT(hashes || 0 == numHashes);
    BSLS_ASSERT(numHashes <= k_MAX_NUM_KEYS);

    collisions->clear();

    if (0 == numHashes) {
        reset();
        return e_SUCCESS;                                             // RETURN
    }

    const allocator_type allocator = get_allocator();

    // Step 1: detect identical hash codes.

    {
        typedef bsl::pair<Uint64, bsl::size_t> HashAndIndex;

        bsl::vector<HashAndIndex> sorted(allocator);
        sorted.reserve(numHashes);
        for (bsl::size_t i = 0; i < numHashes; ++i) {
            sorted.push_back(HashAndIndex(hashes[i], i));
        }
        bsl::sort(sorted.begin(), sorted.end());

        bsl::size_t begin = 0;
        while (begin < numHashes) {
            bsl::size_t end = begin + 1;
            while (end < numHashes
                && sorted[end].first == sorted[begin].first) {
                ++end;
            }
            if (1 < end - begin) {
                for (bsl::size_t i = begin; i < end; ++i) {
                    collisions->push_back(sorted[i].second);
                }
            }
            begin = end;
        }

        if (!collisions->empty()) {
            return e_HASH_COLLISION;                                  // RETURN
        }
    }

    // Step 2: compute the parameters of the function, and distribute the
    // keys among the buckets.  The table size is `n / alpha`, rounded down
    // (where `alpha == 0.99`), then rounded up to an odd number.  An odd
    // table size is essential: if the table size were a power of two, `2^k`,
    // two keys of a bucket whose mixed hash codes agree in their low `k` bits
    // would be at the same position for *every* pilot (as XOR with the
    // hashed pilot preserves that agreement), and the pilot search would
    // fail.  With an odd table size, no such fixed set of bits exists, and
    // any two keys are separated by some pilot.

    const Uint64 numKeys   = numHashes;
    const Uint64 tableSize = (numKeys + numKeys / 99) | 1;

    Uint64 log2NumKeys = 0;
    for (Uint64 value = numKeys; 1 < value; value >>= 1) {
        ++log2NumKeys;
    }
    if (0 == log2NumKeys) {
        log2NumKeys = 1;
    }

    const Uint64 numBuckets      = (k_BUCKETS_FACTOR * numKeys
                                                            + log2NumKeys - 1)
                                 / log2NumKeys;
    const Uint64 numDenseBuckets = numBuckets * 3 / 10;

    const Uint64 tableSizeMultiplier = fastModMultiplier(tableSize);
    const Uint64 denseMultiplier     = 0 < numDenseBuckets
                                       ? fastModMultiplier(numDenseBuckets)
                                       : 0;
    const Uint64 sparseMultiplier    = fastModMultiplier(numBuckets
                                                         - numDenseBuckets);

    const bsl::size_t numBucketsSz = static_cast<bsl::size_t>(numBuckets);

    // `bucketBegin[b]` is the index (in `mixedHashes`) of the first key of
    // bucket `b`; the keys of bucket `b` are at
    // `[bucketBegin[b], bucketBegin[b + 1])`.

    bsl::vector<bsl::size_t> bucketBegin(numBucketsSz + 1, 0, allocator);
    bsl::vector<bsl::size_t> keyBucket(numHashes, 0, allocator);

    for (bsl::size_t i = 0; i < numHashes; ++i) {
        const bsl::size_t b = static_cast<bsl::size_t>(
                              bucket(hashes[i],
                                     numBuckets,
                                     numDenseBuckets,
                                     denseMultiplier,
                                     sparseMultiplier));
        keyBucket[i] = b;
        ++bucketBegin[b + 1];
    }

    bsl::size_t maxBucketSize = 0;
    for (bsl::size_t b = 0; b < numBucketsSz; ++b) {
        if (maxBucketSize < bucketBegin[b + 1]) {
            maxBucketSize = bucketBegin[b + 1];
        }
        bucketBegin[b + 1] += bucketBegin[b];
    }

    bsl::vector<Uint64> mixedHashes(numHashes, 0, allocator);
    {
        bsl::vector<bsl::size_t> next(bucketBegin.begin(),
                                      bucketBegin.end() - 1,
                                      allocator);
        for (bsl::size_t i = 0; i < numHashes; ++i) {
            mixedHashes[next[keyBucket[i]]++] = mix(hashes[i]);
        }
    }

    // Step 3: order the buckets by non-increasing size, and by increasing
    // index among buckets of the same size.  Empty buckets are omitted.

    bsl::vector<bsl::size_t> bucketOrder(allocator);
    {
        bsl::vector<bsl::size_t> sizeBegin(maxBucketSize + 2, 0, allocator);
        for (bsl::size_t b = 0; b < numBucketsSz; ++b) {
            const bsl::size_t size = bucketBegin[b + 1] - bucketBegin[b];
            ++sizeBegin[maxBucketSize - size + 1];
        }
        for (bsl::size_t s = 0; s <= maxBucketSize; ++s) {
            sizeBegin[s + 1] += sizeBegin[s];
        }
        bucketOrder.resize(numBucketsSz);
        for (bsl::size_t b = 0; b < numBucketsSz; ++b) {
            const bsl::size_t size = bucketBegin[b + 1] - bucketBegin[b];
            bucketOrder[sizeBegin[maxBucketSize - size]++] = b;
        }
        bucketOrder.resize(numBucketsSz
                           - (sizeBegin[maxBucketSize]
                              - sizeBegin[maxBucketSize - 1]));
    }

    // Step 4: search for the pilot of each bucket.

    const bsl::size_t   tableSizeSz = static_cast<bsl::size_t>(tableSize);
    bsl::vector<char>   taken(tableSizeSz, 0, allocator);
    bsl::vector<Uint64> pilots(numBucketsSz, 0, allocator);
    bsl::vector<Uint64> positions(maxBucketSize, 0, allocator);
    Uint64              maxPilot = 0;

    for (bsl::size_t i = 0; i < bucketOrder.size(); ++i) {
        const bsl::size_t b     = bucketOrder[i];
        const bsl::size_t begin = bucketBegin[b];
        const bsl::size_t end   = bucketBegin[b + 1];

        Uint64 pilot = 0;
        for (; pilot < k_MAX_PILOT; ++pilot) {
            bsl::size_t numPlaced = 0;
            for (bsl::size_t k = begin; k < end; ++k) {
                const Uint64 p = position(mixedHashes[k],
                                          pilot,
                                          tableSize,
                                          tableSizeMultiplier);
                if (taken[static_cast<bsl::size_t>(p)]) {
                    break;
                }
                taken[static_cast<bsl::size_t>(p)] = 1;
                positions[numPlaced++]             = p;
            }

            if (end - begin == numPlaced) {
                break;
            }

            // Undo the partial placement before trying the next pilot.

            for (bsl::size_t k = 0; k < numPlaced; ++k) {
                taken[static_cast<bsl::size_t>(positions[k])] = 0;
            }
        }

        if (k_MAX_PILOT == pilot) {
            return e_PILOT_SEARCH_FAILURE;                            // RETURN
        }

        pilots[b] = pilot;
        if (maxPilot < pilot) {
            maxPilot = pilot;
        }
    }

    // Step 5: remap the taken positions `p >= n` to the free positions in
    // `[0, n)`.

    const bsl::size_t   numKeysSz = static_cast<bsl::size_t>(numKeys);
    bsl::vector<Uint64> remap(tableSizeSz - numKeysSz, 0, allocator);
    Uint64              maxRemap  = 0;
    {
        bsl::size_t freeSlot = 0;
        for (bsl::size_t p = numKeysSz; p < tableSizeSz; ++p) {
            if (taken[p]) {
                while (taken[freeSlot]) {
                    ++freeSlot;
                }
                BSLS_ASSERT(freeSlot < numKeysSz);

                remap[p - numKeysSz] = freeSlot;
                maxRemap             = freeSlot;
                ++freeSlot;
            }
        }
    }

    // Compactly store the pilots and the remapping table.

    PackedIntArray<Uint64> newPilots(allocator.mechanism());
    newPilots.reserveCapacity(numBucketsSz, maxPilot);
    for (bsl::size_t b = 0; b < numBucketsSz; ++b) {
        newPilots.push_back(pilots[b]);
    }

    PackedIntArray<Uint64> newRemap(allocator.mechanism());
    newRemap.reserveCapacity(remap.size(), maxRemap);
    for (bsl::size_t k = 0; k < remap.size(); ++k) {
        newRemap.push_back(remap[k]);
    }

    // Commit (no exceptions can be thrown from here on).

    d_pilots.swap(newPilots);
    d_remap.swap(newRemap);
    d_numKeys         = numKeys;
    d_tableSize       = tableSize;
    d_numBuckets      = numBuckets;
    d_numDenseBuckets = numDenseBuckets;

    d_tableSizeMultiplier = tableSizeMultiplier;
    d_denseMultiplier     = denseMultiplier;
    d_sparseMultiplier    = sparseMultiplier;

    return e_SUCCESS;
}

void PerfectHashMap_Imp::reset()
{
    d_pilots.removeAll();
    d_remap.removeAll();
    d_numKeys         = 0;
    d_tableSize       = 0;
    d_numBuckets      = 0;
    d_numDenseBuckets = 0;

    d_tableSizeMultiplier = 0;
    d_denseMultiplier     = 0;
    d_sparseMultiplier    = 0;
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
