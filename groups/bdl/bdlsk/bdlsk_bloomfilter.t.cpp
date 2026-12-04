// bdlsk_bloomfilter.t.cpp                                            -*-C++-*-
#include <bdlsk_bloomfilter.h>

#include <bdlsk_bloomfilterutil.h>
#include <bdlsk_hashutil.h>
#include <bdlsk_seededhasher.h>

#include <bdlc_flathashset.h>

#include <bslalg_hasstliterators.h>

#include <bslh_defaultseededhashalgorithm.h>
#include <bslh_hash.h>
#include <bslh_siphashalgorithm.h>
#include <bslh_spookyhashalgorithm.h>

#include <bslim_testutil.h>

#include <bslma_default.h>
#include <bslma_defaultallocatorguard.h>
#include <bslma_newdeleteallocator.h>
#include <bslma_testallocator.h>
#include <bslma_testallocatormonitor.h>
#include <bslma_usesbslmaallocator.h>

#include <bslmf_assert.h>
#include <bslmf_isbitwisemoveable.h>
#include <bslmf_issame.h>
#include <bslmf_movableref.h>

#include <bsls_asserttest.h>
#include <bsls_stopwatch.h>
#include <bsls_types.h>

#include <bslx_byteinstream.h>
#include <bslx_byteoutstream.h>
#include <bslx_testinstream.h>
#include <bslx_testinstreamexception.h>
#include <bslx_testoutstream.h>

#include <bsl_cmath.h>
#include <bsl_cstddef.h>
#include <bsl_cstdint.h>
#include <bsl_cstdio.h>
#include <bsl_cstdlib.h>
#include <bsl_cstring.h>
#include <bsl_iostream.h>
#include <bsl_limits.h>
#include <bsl_sstream.h>
#include <bsl_string.h>
#include <bsl_unordered_set.h>
#include <bsl_vector.h>

using namespace BloombergLP;
using bsl::cout;
using bsl::cerr;
using bsl::endl;

// ============================================================================
//                             TEST PLAN
// ----------------------------------------------------------------------------
//                              Overview
//                              --------
// The component under test defines a value-semantic, allocator-aware class
// template, `bdlsk::BloomFilter`, whose salient attributes are its number of
// bits, number of hash functions, seed, and the values of its bits.  The bit
// positions of a key are computed independently in the test driver (with
// `bdlsk::SeededHasher` and `bdlsk::HashUtil`, which are tested in their own
// components), so that the effect of `insert` can be verified exactly.  The
// standard value-semantic test sequence is followed; the remaining cases
// verify the queries, the union, the estimators, and (using fixed seeds, so
// that the results are deterministic) that the false-positive rate agrees
// with theory.
//
// Primary Manipulators:
//  - `BloomFilter(size_t, int, uint64_t, const A&)`
//  - `insert`
//
// Basic Accessors:
//  - `get_allocator`
//  - `isBitSet`
//  - `numBits`
//  - `numHashes`
//  - `seed`
//
// Global Concerns:
//  - ACCESSOR methods are declared `const`.
//  - No memory is ever allocated from the global allocator.
//  - Any allocated memory is always from the object allocator.
//  - Injected exceptions are safely propagated during memory allocation.
//  - Precondition violations are detected in appropriate build modes.
// ----------------------------------------------------------------------------
// PRIVATE CLASS METHODS
// [18] static size_t adjustNumBits(size_t numBits);
// [18] static unsigned nextPosition(uint64_t *, int *, uint64_t *);
// [10] static size_t numWordsFor(uint64_t numBits);
//
// PRIVATE ACCESSORS
// [18] size_t blockProbe(uint64_t *state, uint64_t hash) const;
//
// CLASS METHODS
// [10] static int maxSupportedBdexVersion(int versionSelector);
//
// CREATORS
// [ 2] BloomFilter();
// [ 2] explicit BloomFilter(const allocator_type& allocator);
// [ 2] BloomFilter(size_t numBits, int numHashes, const A& a = {});
// [ 2] BloomFilter(size_t, int, uint64_t seed, const A& a = {});
// [ 7] BloomFilter(const BloomFilter& original, const A& a = {});
// [11] BloomFilter(MovableRef<BloomFilter> original);
// [11] BloomFilter(MovableRef<BloomFilter> original, const A& a);
// [ 2] ~BloomFilter();
//
// MANIPULATORS
// [ 9] BloomFilter& operator=(const BloomFilter& rhs);
// [12] BloomFilter& operator=(MovableRef<BloomFilter> rhs);
// [14] BloomFilter& operator|=(const BloomFilter& other);
// [13] void clear();
// [ 2] bool insert(const KEY& key);
// [ 8] void swap(BloomFilter& other);
// [10] STREAM& bdexStreamIn(STREAM& stream, int version);
//
// ACCESSORS
// [15] double estimatedFalsePositiveRate() const;
// [15] double estimatedNumItems() const;
// [ 4] bool isBitSet(size_t index) const;
// [13] bool mayContain(const KEY& key) const;
// [ 4] size_t numBits() const;
// [15] size_t numBitsSet() const;
// [ 4] int numHashes() const;
// [ 4] uint64_t seed() const;
// [10] STREAM& bdexStreamOut(STREAM& stream, int version) const;
// [ 4] allocator_type get_allocator() const;
// [ 5] ostream& print(ostream& stream, int level = 0, int sPL = 4) const;
//
// FREE OPERATORS
// [ 6] bool operator==(const BloomFilter& lhs, const BloomFilter& rhs);
// [ 6] bool operator!=(const BloomFilter& lhs, const BloomFilter& rhs);
// [ 5] ostream& operator<<(ostream& stream, const BloomFilter& filter);
//
// FREE FUNCTIONS
// [ 8] void swap(BloomFilter& a, BloomFilter& b);
// ----------------------------------------------------------------------------
// [ 1] BREATHING TEST
// [ 3] BloomFilter& gg(BloomFilter *object, const char *spec);
// [ 3] int ggg(BloomFilter *object, const char *spec, bool verbose);
// [13] CONCERN: no false negatives, for several key types and algorithms
// [16] CONCERN: the false-positive rate agrees with theory
// [17] CONCERN: `BloomFilter` has the necessary type traits
// [18] CONCERN: the blocked layout sets the documented bits
// [19] USAGE EXAMPLE
// [-1] PERFORMANCE TEST: comparison with exact sets
// ----------------------------------------------------------------------------

// ============================================================================
//                     STANDARD BDE ASSERT TEST FUNCTION
// ----------------------------------------------------------------------------

namespace {

int testStatus = 0;

void aSsErT(bool condition, const char *message, int line)
{
    if (condition) {
        cout << "Error " __FILE__ "(" << line << "): " << message
             << "    (failed)" << endl;

        if (0 <= testStatus && testStatus <= 100) {
            ++testStatus;
        }
    }
}

}  // close unnamed namespace

// ============================================================================
//               STANDARD BDE TEST DRIVER MACRO ABBREVIATIONS
// ----------------------------------------------------------------------------

#define ASSERT  BSLIM_TESTUTIL_ASSERT
#define ASSERTV BSLIM_TESTUTIL_ASSERTV

#define LOOP_ASSERT  BSLIM_TESTUTIL_LOOP_ASSERT
#define LOOP0_ASSERT BSLIM_TESTUTIL_LOOP0_ASSERT
#define LOOP1_ASSERT BSLIM_TESTUTIL_LOOP1_ASSERT
#define LOOP2_ASSERT BSLIM_TESTUTIL_LOOP2_ASSERT
#define LOOP3_ASSERT BSLIM_TESTUTIL_LOOP3_ASSERT
#define LOOP4_ASSERT BSLIM_TESTUTIL_LOOP4_ASSERT
#define LOOP5_ASSERT BSLIM_TESTUTIL_LOOP5_ASSERT
#define LOOP6_ASSERT BSLIM_TESTUTIL_LOOP6_ASSERT

#define Q  BSLIM_TESTUTIL_Q   // Quote identifier literally.
#define P  BSLIM_TESTUTIL_P   // Print identifier and value.
#define P_ BSLIM_TESTUTIL_P_  // P(X) without '\n'.
#define T_ BSLIM_TESTUTIL_T_  // Print a tab (w/o newline).
#define L_ BSLIM_TESTUTIL_L_  // current Line number

// ============================================================================
//                  NEGATIVE-TEST MACRO ABBREVIATIONS
// ----------------------------------------------------------------------------

#define ASSERT_SAFE_PASS(EXPR) BSLS_ASSERTTEST_ASSERT_SAFE_PASS(EXPR)
#define ASSERT_SAFE_FAIL(EXPR) BSLS_ASSERTTEST_ASSERT_SAFE_FAIL(EXPR)
#define ASSERT_PASS(EXPR)      BSLS_ASSERTTEST_ASSERT_PASS(EXPR)
#define ASSERT_FAIL(EXPR)      BSLS_ASSERTTEST_ASSERT_FAIL(EXPR)
#define ASSERT_OPT_PASS(EXPR)  BSLS_ASSERTTEST_ASSERT_OPT_PASS(EXPR)
#define ASSERT_OPT_FAIL(EXPR)  BSLS_ASSERTTEST_ASSERT_OPT_FAIL(EXPR)

// ============================================================================
//                     GLOBAL VARIABLES FOR TESTING
// ----------------------------------------------------------------------------

bool verbose;
bool veryVerbose;
bool veryVeryVerbose;
bool veryVeryVeryVerbose;

// ============================================================================
//                  GLOBAL TYPEDEFS/CONSTANTS FOR TESTING
// ----------------------------------------------------------------------------

typedef bsl::uint64_t               Uint64;
typedef bdlsk::BloomFilter<int>     Obj;
typedef Obj::allocator_type         Alloc;
typedef bdlsk::BloomFilterUtil      Util;
typedef bdlsk::BloomFilter<int,
                           bslh::DefaultSeededHashAlgorithm,
                           Util::e_BLOCKED>
                                    BObj;
typedef bslmf::MovableRefUtil       MoveUtil;

/// A table of distinct object values: each row gives the number of bits,
/// the number of hash functions, the seed, and a specification (see `gg`)
/// of the keys inserted.  Every row has a different value.
static const struct DefaultDataRow {
    int          d_line;       // source line number
    bsl::size_t  d_numBits;    // number of bits
    int          d_numHashes;  // number of hash functions
    Uint64       d_seed;       // seed
    const char  *d_spec;       // keys inserted (see `gg`)
} DEFAULT_DATA[] = {
    { L_,    0, 1,                     0, ""                           },
    { L_,    0, 2,                     0, ""                           },
    { L_,    0, 1,                     1, ""                           },
    { L_,    1, 1,                     0, ""                           },
    { L_,    1, 1,                     0, "A"                          },
    { L_,   63, 3,                     0, ""                           },
    { L_,   64, 3,                     0, ""                           },
    { L_,   64, 3,                     0, "A"                          },
    { L_,   64, 3,                     0, "B"                          },
    { L_,   64, 3,                     0, "AB"                         },
    { L_,   64, 3,                     5, "AB"                         },
    { L_,   64, 4,                     0, "AB"                         },
    { L_,   65, 3,                     0, "AB"                         },
    { L_,  100, 5,                     7, "ABCDE"                      },
    { L_,  100, 5,                     7, "ABCDEF"                     },
    { L_, 1000, 7, 0xffffffffffffffffULL, "ABCDEFGHIJ"                 },
    { L_, 1000, 7, 0xffffffffffffffffULL, "ABCDEFGHIJKLMNOPQRSTUVWXYZ" },
};

static const int DEFAULT_NUM_DATA = sizeof DEFAULT_DATA / sizeof *DEFAULT_DATA;

// ============================================================================
//                       HELPER FUNCTIONS AND CLASSES
// ----------------------------------------------------------------------------

namespace {

                               // ============
                               // struct Point
                               // ============

/// This simple attribute class is a user-defined key type that is hashable
/// through a `hashAppend` free function.
struct Point {
    // DATA
    int d_x;  // abscissa
    int d_y;  // ordinate
};

/// Pass the salient attributes of the specified `point` to the specified
/// `hashAlg`.
template <class HASHALG>
void hashAppend(HASHALG& hashAlg, const Point& point)
{
    using bslh::hashAppend;
    hashAppend(hashAlg, point.d_x);
    hashAppend(hashAlg, point.d_y);
}

                             // ===============
                             // struct KeyMaker
                             // ===============

/// This utility provides a mapping from an integer to a distinct value of
/// the (template parameter) `KEY`.
template <class KEY>
struct KeyMaker;

template <>
struct KeyMaker<int> {
    static int make(Uint64 i, bslma::Allocator *)
    {
        return static_cast<int>(i * 2654435761ULL);
    }
};

template <>
struct KeyMaker<Uint64> {
    static Uint64 make(Uint64 i, bslma::Allocator *)
    {
        return i * 0x9e3779b97f4a7c15ULL;
    }
};

template <>
struct KeyMaker<bsl::string> {
    static bsl::string make(Uint64 i, bslma::Allocator *allocator)
    {
        // The keys are longer than the short-string buffer, so that creating
        // them allocates memory.

        char buffer[64];
        bsl::snprintf(buffer,
                      sizeof buffer,
                      "a key that is longer than a short string #%llu",
                      static_cast<unsigned long long>(i));
        return bsl::string(buffer, allocator);
    }
};

template <>
struct KeyMaker<Point> {
    static Point make(Uint64 i, bslma::Allocator *)
    {
        Point point = { static_cast<int>(i), -static_cast<int>(i / 3) };
        return point;
    }
};

/// Load into the specified `bits`, which must have `numBits` elements, a
/// non-zero value at each of the positions that the insertion of the
/// specified `key` into a `BloomFilter<KEY, HASH_ALGORITHM>` having the
/// specified `numBits`, `numHashes`, and `seed` sets, computed
/// independently of the component under test.  The behavior is undefined
/// unless `0 < numBits`.
template <class HASH_ALGORITHM, class KEY>
void markBits(bsl::vector<char> *bits,
              const KEY&         key,
              bsl::size_t        numBits,
              int                numHashes,
              Uint64             seed)
{
    const bdlsk::SeededHasher<HASH_ALGORITHM> hasher(seed);

    Uint64 index;
    Uint64 step;
    bdlsk::HashUtil::initProbe(&index, &step, hasher(key), numBits);
    for (int i = 0; i < numHashes; ++i) {
        (*bits)[static_cast<bsl::size_t>(index)] = 1;
        bdlsk::HashUtil::advanceProbe(&index, step, numBits);
    }
}

/// Return `true` if the bits of the specified `filter` are exactly the
/// non-zero elements of the specified `bits`, and `false` otherwise.
template <class FILTER>
bool hasBits(const FILTER& filter, const bsl::vector<char>& bits)
{
    if (filter.numBits() != bits.size()) {
        return false;                                                 // RETURN
    }
    for (bsl::size_t i = 0; i < bits.size(); ++i) {
        if (filter.isBitSet(i) != (0 != bits[i])) {
            return false;                                             // RETURN
        }
    }
    return true;
}

/// Insert into the specified `object` the keys described by the specified
/// `spec`, and return the index of the first invalid character of `spec`,
/// or -1 if `spec` is valid.  Each character of `spec` must be an
/// upper-case letter, and denotes the key whose value is the character's
/// code.  Print a diagnostic if `spec` is invalid and the optionally
/// specified `verboseFlag` is `true`.
template <class FILTER>
int ggg(FILTER *object, const char *spec, bool verboseFlag = true)
{
    for (int i = 0; spec[i]; ++i) {
        if (spec[i] < 'A' || 'Z' < spec[i]) {
            if (verboseFlag) {
                cout << "Error, bad character ('" << spec[i]
                     << "') in spec \"" << spec << "\" at position " << i
                     << '.' << endl;
            }
            return i;                                                 // RETURN
        }
        object->insert(spec[i]);
    }
    return -1;
}

/// Insert into the specified `object` the keys described by the specified
/// `spec` (see `ggg`), and return a reference to `*object`.
template <class FILTER>
FILTER& gg(FILTER *object, const char *spec)
{
    ASSERTV(spec, ggg(object, spec) < 0);
    return *object;
}

/// Load into the specified `bits` (resized to `row.d_numBits` elements)
/// the bits that a `bdlsk::BloomFilter<int>` having the value described by
/// the specified `row` has set, computed independently of the component
/// under test.
void expectedBits(bsl::vector<char> *bits, const DefaultDataRow& row)
{
    bits->assign(row.d_numBits, 0);
    if (0 == row.d_numBits) {
        return;                                                       // RETURN
    }
    for (const char *s = row.d_spec; *s; ++s) {
        markBits<bslh::DefaultSeededHashAlgorithm>(bits,
                                                   static_cast<int>(*s),
                                                   row.d_numBits,
                                                   row.d_numHashes,
                                                   row.d_seed);
    }
}

/// Return the number of keys `i`, for `i` in `[begin .. end)`, that the
/// specified `filter` reports as possibly present, where the keys are made
/// by `KeyMaker<KEY>::make` using the specified `allocator`.
template <class FILTER, class KEY>
Uint64 countMayContain(const FILTER&     filter,
                       Uint64            begin,
                       Uint64            end,
                       bslma::Allocator *allocator)
{
    Uint64 count = 0;
    for (Uint64 i = begin; i < end; ++i) {
        if (filter.mayContain(KeyMaker<KEY>::make(i, allocator))) {
            ++count;
        }
    }
    return count;
}

/// Verify, for the (template parameter) `KEY` and `HASH_ALGORITHM`, that
/// `insert` sets exactly the computed bits of each key, that `mayContain`
/// reports every inserted key (no false negatives), that neither `insert`
/// nor `mayContain` allocates memory, and that `clear` unsets every bit.
template <class KEY, class HASH_ALGORITHM>
void testNoFalseNegatives(const char *name)
{
    typedef bdlsk::BloomFilter<KEY, HASH_ALGORITHM> Filter;

    bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
    bslma::TestAllocator oa("object",  veryVeryVeryVerbose);

    const bsl::size_t NUM_BITS[] = { 1, 2, 63, 64, 65, 1000, 4099 };
    const int         NUM_SIZES = sizeof NUM_BITS / sizeof *NUM_BITS;
    const Uint64      SEEDS[] = { 0, 1, 0xffffffffffffffffULL };
    const int         NUM_SEEDS = sizeof SEEDS / sizeof *SEEDS;

    for (int si = 0; si < NUM_SIZES; ++si) {
        for (int k = 1; k <= 8; k += 3) {
            for (int ei = 0; ei < NUM_SEEDS; ++ei) {
                const bsl::size_t M    = NUM_BITS[si];
                const Uint64      SEED = SEEDS[ei];
                const Uint64      N    = M / 4 + 1;

                Filter        mX(M, k, SEED, &oa);
                const Filter& X = mX;

                bsl::vector<char> bits(M, 0, &sa);

                bslma::TestAllocatorMonitor oam(&oa);

                for (Uint64 i = 0; i < N; ++i) {
                    const KEY key = KeyMaker<KEY>::make(i, &sa);
                    markBits<HASH_ALGORITHM>(&bits, key, M, k, SEED);
                    mX.insert(key);
                    ASSERTV(name, M, k, i, X.mayContain(key));
                }
                ASSERTV(name, M, k, SEED, hasBits(X, bits));

                // No false negatives.

                ASSERTV(name, M, k, SEED,
                        N == (countMayContain<Filter, KEY>(X, 0, N, &sa)));

                ASSERTV(name, M, k, oam.isTotalSame());

                mX.clear();
                ASSERTV(name, M, k, 0 == X.numBitsSet());
                ASSERTV(name, M, k, M    == X.numBits());
                ASSERTV(name, M, k, k    == X.numHashes());
                ASSERTV(name, M, k, SEED == X.seed());
                ASSERTV(name, M, k, oam.isTotalSame());
            }
        }
    }
}

/// Return the observed false-positive rate of a filter of keys of the
/// (template parameter) `KEY` hashed by the (template parameter)
/// `HASH_ALGORITHM`, sized by `BloomFilterUtil` for the specified `numKeys`
/// keys and the specified target `rate`, after inserting `numKeys` keys
/// and querying the specified `numQueries` other keys.  Load into the
/// specified `theory` the theoretical rate and into the specified
/// `estimate` the estimate of the filter.
template <class KEY, class HASH_ALGORITHM>
double measureFalsePositiveRate(double     *theory,
                                double     *estimate,
                                Uint64      numKeys,
                                double      rate,
                                Uint64      numQueries,
                                Uint64      seed)
{
    typedef bdlsk::BloomFilter<KEY, HASH_ALGORITHM> Filter;

    bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
    bslma::TestAllocator oa("object",  veryVeryVeryVerbose);

    const bsl::size_t M = Util::optimalNumBits(numKeys, rate);
    const int         K = Util::optimalNumHashes(M, numKeys);

    Filter mX(M, K, seed, &oa);
    for (Uint64 i = 0; i < numKeys; ++i) {
        mX.insert(KeyMaker<KEY>::make(i, &sa));
    }

    const Uint64 numPositives = countMayContain<Filter, KEY>(
                                                       mX,
                                                       numKeys,
                                                       numKeys + numQueries,
                                                       &sa);

    *theory   = Util::falsePositiveRate(M, K, numKeys);
    *estimate = mX.estimatedFalsePositiveRate();
    return static_cast<double>(numPositives) / static_cast<double>(numQueries);
}

                          // ======================
                          // BDEX streaming helpers
                          // ======================

/// The version selector passed to the BDEX output streams of the tests.
const int k_VERSION_SELECTOR = 20261204;

/// Load into the specified `values` one object of the (template parameter)
/// `FILTER` for each row of `DEFAULT_DATA`, using the specified `allocator`.
template <class FILTER>
void makeValues(bsl::vector<FILTER> *values, bslma::Allocator *allocator)
{
    for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
        const DefaultDataRow& ROW = DEFAULT_DATA[ti];

        FILTER mX(ROW.d_numBits, ROW.d_numHashes, ROW.d_seed, allocator);
        values->push_back(gg(&mX, ROW.d_spec));
    }
}

/// Write to the specified `out` the version-1 BDEX representation of a
/// filter having the specified `numBits`, `numHashes`, `layout`, and
/// `seed`, and the specified `words`, without using the component under
/// test (in arrays of at most 256 words), so that invalid representations
/// can be made.
template <class STREAM>
void putFilter(STREAM                    *out,
               Uint64                     numBits,
               int                        numHashes,
               int                        layout,
               Uint64                     seed,
               const bsl::vector<Uint64>& words)
{
    out->putUint64(numBits);
    out->putInt32(numHashes);
    out->putInt8(layout);
    out->putUint64(seed);

    // Write the words in arrays of at most 256 elements, as the component
    // does (a `bslx::TestOutStream` records the array lengths).

    for (bsl::size_t done = 0; done < words.size(); done += 256) {
        const bsl::size_t left = words.size() - done;
        const int         n    = static_cast<int>(left < 256 ? left : 256);

        bsls::Types::Uint64 buffer[256];
        for (int i = 0; i < n; ++i) {
            buffer[i] = words[done + i];
        }
        out->putArrayUint64(buffer, n);
    }
}

/// Return the words of the specified `filter`, computed with `isBitSet`.
template <class FILTER>
bsl::vector<Uint64> wordsOf(const FILTER& filter, bslma::Allocator *allocator)
{
    bsl::vector<Uint64> words((filter.numBits() + 63) / 64, 0, allocator);
    for (bsl::size_t i = 0; i < filter.numBits(); ++i) {
        if (filter.isBitSet(i)) {
            words[i / 64] |= Uint64(1) << (i % 64);
        }
    }
    return words;
}

/// Verify, for every pair `(u, v)` of the specified `values`, that
/// streaming `u` out and then into an object having the value `v` gives an
/// object having the value `u`, that each method returns its stream, and
/// that `bdexStreamIn` is exception neutral and provides the strong
/// guarantee, for both allocation and stream exceptions.  Use the specified
/// `name` in diagnostics.
template <class FILTER>
void testBdexRoundTrips(const bsl::vector<FILTER>& values, const char *name)
{
    bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
    bslma::TestAllocator oa("object",  veryVeryVeryVerbose);

    const int VERSION = FILTER::maxSupportedBdexVersion(k_VERSION_SELECTOR);

    for (bsl::size_t ui = 0; ui < values.size(); ++ui) {
        const FILTER& U = values[ui];

        bslx::TestOutStream out(k_VERSION_SELECTOR, &sa);
        ASSERTV(name, ui, &out == &U.bdexStreamOut(out, VERSION));
        ASSERTV(name, ui, out);

        const char *const OD  = out.data();
        const bsl::size_t LOD = out.length();

        for (bsl::size_t vi = 0; vi < values.size(); ++vi) {
            const FILTER& V = values[vi];

            bslx::TestInStream in(OD, LOD);
            FILTER             mX(V, &oa);
            const FILTER&      X = mX;

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
            BSLX_TESTINSTREAM_EXCEPTION_TEST_BEGIN(in) {
                in.reset();

                // Strong guarantee: an earlier, failed attempt left `X`
                // unchanged.

                ASSERTV(name, ui, vi, V == X);

                ASSERTV(name, ui, vi, &in == &mX.bdexStreamIn(in, VERSION));
            } BSLX_TESTINSTREAM_EXCEPTION_TEST_END
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(name, ui, vi, in);
            ASSERTV(name, ui, vi, in.isEmpty());
            ASSERTV(name, ui, vi, U == X);
            ASSERTV(name, ui, vi, Alloc(&oa) == X.get_allocator());
        }
    }
}

/// Verify, for each of the specified `values`, that streaming it into an
/// object having another value from an invalid stream, an empty stream, or
/// any truncation of its representation, or with an unsupported version,
/// invalidates the stream and leaves the object unchanged, and that
/// streaming it out with an unsupported version invalidates the stream.
/// Use the specified `name` in diagnostics.
template <class FILTER>
void testBdexInvalidStreams(const bsl::vector<FILTER>& values,
                            const char                *name)
{
    bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
    bslma::TestAllocator oa("object",  veryVeryVeryVerbose);

    const int VERSION = FILTER::maxSupportedBdexVersion(k_VERSION_SELECTOR);

    const bsl::size_t N = values.size();

    for (bsl::size_t ui = 0; ui < N; ++ui) {
        const FILTER& U = values[ui];
        const FILTER& V = values[(ui + 1) % N];

        bslx::TestOutStream out(k_VERSION_SELECTOR, &sa);
        U.bdexStreamOut(out, VERSION);

        const char *const OD  = out.data();
        const bsl::size_t LOD = out.length();

        // Invalid stream.
        {
            bslx::TestInStream in(OD, LOD);
            in.invalidate();

            FILTER mX(V, &oa);
            ASSERTV(name, ui, &in == &mX.bdexStreamIn(in, VERSION));
            ASSERTV(name, ui, !in);
            ASSERTV(name, ui, V == mX);
        }

        // Empty stream.
        {
            bslx::TestInStream in("", 0);

            FILTER mX(V, &oa);
            ASSERTV(name, ui, &in == &mX.bdexStreamIn(in, VERSION));
            ASSERTV(name, ui, !in);
            ASSERTV(name, ui, V == mX);
        }

        // Every truncation.

        for (bsl::size_t len = 0; len < LOD; ++len) {
            bslx::TestInStream in(OD, len);

            FILTER mX(V, &oa);
            mX.bdexStreamIn(in, VERSION);
            ASSERTV(name, ui, len, !in);
            ASSERTV(name, ui, len, V == mX);
        }

        // Unsupported versions.

        const int BAD_VERSIONS[] = { 0, 2, -1 };
        for (int bi = 0; bi < 3; ++bi) {
            const int BAD = BAD_VERSIONS[bi];

            bslx::TestInStream in(OD, LOD);

            FILTER mX(V, &oa);
            ASSERTV(name, ui, BAD, &in == &mX.bdexStreamIn(in, BAD));
            ASSERTV(name, ui, BAD, !in);
            ASSERTV(name, ui, BAD, V == mX);

            bslx::TestOutStream badOut(k_VERSION_SELECTOR, &sa);
            ASSERTV(name, ui, BAD, &badOut == &U.bdexStreamOut(badOut, BAD));
            ASSERTV(name, ui, BAD, !badOut);
        }

        ASSERTV(name, ui, 0 == oa.numBytesInUse());
    }
}

/// Return `true` if streaming into a filter of the (template parameter)
/// `FILTER` from the specified `data` of the specified `length`, created by
/// a `bslx::TestOutStream`, succeeds and consumes all the data, and `false`
/// otherwise.  Verify that a failure leaves the filter unchanged.  If
/// successful, load the result into the specified `result`.
template <class FILTER>
bool streamsIn(FILTER *result, const char *data, bsl::size_t length)
{
    const FILTER original(*result, result->get_allocator());

    bslx::TestInStream in(data, length);
    result->bdexStreamIn(in, 1);
    if (!in) {
        ASSERT(original == *result);
        return false;                                                 // RETURN
    }
    return in.isEmpty();
}

                         // =========================
                         // Blocked layout test model
                         // =========================

/// Load into the specified `bits`, which must have `numBits` elements, a
/// non-zero value at each of the positions that the insertion of the
/// specified `key` into a blocked `BloomFilter<KEY, HASH_ALGORITHM>` having
/// the specified `numBits`, `numHashes`, and `seed` sets, computed
/// independently of the component under test: the block is the hash value
/// modulo the number of 512-bit blocks, and the positions in the block are
/// successive 9-bit slices (7 per draw) of the draws of a SplitMix64
/// generator whose first draw is the mix of the hash value.  The behavior is
/// undefined unless `numBits` is a positive multiple of 512.
template <class HASH_ALGORITHM, class KEY>
void markBlockedBits(bsl::vector<char> *bits,
                     const KEY&         key,
                     bsl::size_t        numBits,
                     int                numHashes,
                     Uint64             seed)
{
    const bdlsk::SeededHasher<HASH_ALGORITHM> hasher(seed);

    const Uint64      hash  = hasher(key);
    const bsl::size_t base  = static_cast<bsl::size_t>(hash % (numBits / 512))
                            * 512;
    Uint64            state = bdlsk::HashUtil::mix(hash);
    Uint64            draw  = state;
    int               slice = 0;

    for (int i = 0; i < numHashes; ++i) {
        if (7 == slice) {
            state += 0x9e3779b97f4a7c15ULL;
            draw   = bdlsk::HashUtil::mix(state);
            slice  = 0;
        }
        (*bits)[base + static_cast<bsl::size_t>((draw >> (9 * slice)) & 511)]
                                                                         = 1;
        ++slice;
    }
}

/// Verify, for the (template parameter) `KEY` and `HASH_ALGORITHM`, that
/// `insert` into a blocked filter sets exactly the bits computed by
/// `markBlockedBits` and returns `true` if and only if it sets a bit that
/// was not set, that `mayContain` reports every inserted key, and that
/// neither `insert` nor `mayContain` allocates memory.  Use the specified
/// `name` in diagnostics.
template <class KEY, class HASH_ALGORITHM>
void testBlockedBits(const char *name)
{
    typedef bdlsk::BloomFilter<KEY, HASH_ALGORITHM, Util::e_BLOCKED> Filter;

    bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
    bslma::TestAllocator oa("object",  veryVeryVeryVerbose);

    const bsl::size_t NUM_BITS[]  = { 1, 512, 513, 1000, 4096, 5000 };
    const int         NUM_SIZES   = sizeof NUM_BITS / sizeof *NUM_BITS;
    const int         NUM_HASHES[] = { 1, 4, 7, 8, 15, 64, 512 };
    const int         NUM_KS      = sizeof NUM_HASHES / sizeof *NUM_HASHES;
    const Uint64      SEEDS[]     = { 0, 1, 0xffffffffffffffffULL };
    const int         NUM_SEEDS   = sizeof SEEDS / sizeof *SEEDS;

    for (int si = 0; si < NUM_SIZES; ++si) {
        for (int ki = 0; ki < NUM_KS; ++ki) {
            for (int ei = 0; ei < NUM_SEEDS; ++ei) {
                const bsl::size_t M    = NUM_BITS[si];
                const int         K    = NUM_HASHES[ki];
                const Uint64      SEED = SEEDS[ei];
                const bsl::size_t EM   = (M + 511) / 512 * 512;
                const Uint64      N    = 512 == K ? 3 : EM / 16 + 1;

                Filter        mX(M, K, SEED, &oa);
                const Filter& X = mX;

                ASSERTV(name, M, EM == X.numBits());

                bsl::vector<char> bits(EM, 0, &sa);
                bsl::vector<char> before(&sa);

                bslma::TestAllocatorMonitor oam(&oa);

                for (Uint64 i = 0; i < N; ++i) {
                    const KEY key = KeyMaker<KEY>::make(i, &sa);

                    before = bits;
                    markBlockedBits<HASH_ALGORITHM>(&bits, key, EM, K, SEED);

                    const bool isNew = before != bits;

                    ASSERTV(name, M, K, i, isNew == mX.insert(key));
                    ASSERTV(name, M, K, i, X.mayContain(key));
                    ASSERTV(name, M, K, i, !mX.insert(key));
                }
                ASSERTV(name, M, K, SEED, hasBits(X, bits));
                ASSERTV(name, M, K, SEED,
                        N == (countMayContain<Filter, KEY>(X, 0, N, &sa)));
                ASSERTV(name, M, K, oam.isTotalSame());
            }
        }
    }
}

/// Return the observed false-positive rate of a blocked filter of keys of
/// the (template parameter) `KEY` hashed by the (template parameter)
/// `HASH_ALGORITHM`, sized by `optimalNumBitsBlocked` for the specified
/// `numKeys` keys and the specified target `rate`, after inserting
/// `numKeys` keys and querying the specified `numQueries` other keys.  Use
/// the specified `seed`.  Load into the specified `theory` the theoretical
/// rate (`blockedFalsePositiveRate`) and into the specified `estimate` the
/// estimate of the filter.
template <class KEY, class HASH_ALGORITHM>
double measureBlockedFalsePositiveRate(double *theory,
                                       double *estimate,
                                       Uint64  numKeys,
                                       double  rate,
                                       Uint64  numQueries,
                                       Uint64  seed)
{
    typedef bdlsk::BloomFilter<KEY, HASH_ALGORITHM, Util::e_BLOCKED> Filter;

    bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
    bslma::TestAllocator oa("object",  veryVeryVeryVerbose);

    const bsl::size_t M = Util::optimalNumBitsBlocked(numKeys, rate);
    const int         K = Util::optimalNumHashes(M, numKeys);

    Filter mX(M, K, seed, &oa);
    for (Uint64 i = 0; i < numKeys; ++i) {
        mX.insert(KeyMaker<KEY>::make(i, &sa));
    }

    const Uint64 numPositives = countMayContain<Filter, KEY>(
                                                       mX,
                                                       numKeys,
                                                       numKeys + numQueries,
                                                       &sa);

    *theory   = Util::blockedFalsePositiveRate(M, K, numKeys);
    *estimate = mX.estimatedFalsePositiveRate();
    return static_cast<double>(numPositives) / static_cast<double>(numQueries);
}

                       // ===========================
                       // Benchmark support (case -1)
                       // ===========================

/// Return a benchmark key of the (template parameter) type `KEY` made from
/// the specified `value`.
template <class KEY>
KEY makeBenchKey(Uint64 value);

template <>
Uint64 makeBenchKey<Uint64>(Uint64 value)
{
    return bdlsk::HashUtil::mix(value);
}

template <>
bsl::string makeBenchKey<bsl::string>(Uint64 value)
{
    char buffer[40];
    bsl::snprintf(buffer,
                  sizeof buffer,
                  "sym.%llx.field",
                  static_cast<unsigned long long>(
                                              bdlsk::HashUtil::mix(value)));
    return buffer;
}

/// Return `true` if the specified `key` may be in the specified `filter`.
template <class KEY, class HASH, bdlsk::BloomFilterUtil::Layout LAYOUT>
bool benchQuery(const bdlsk::BloomFilter<KEY, HASH, LAYOUT>& filter,
                const KEY&                                   key)
{
    return filter.mayContain(key);
}

/// Return `true` if the specified `key` is in the specified `set`.
template <class KEY>
bool benchQuery(const bdlc::FlatHashSet<KEY>& set, const KEY& key)
{
    return set.contains(key);
}

/// Return `true` if the specified `key` is in the specified `set`.
template <class KEY>
bool benchQuery(const bsl::unordered_set<KEY>& set, const KEY& key)
{
    return set.end() != set.find(key);
}

/// Insert each of the specified `keys` into the specified `container`, and
/// return the average time per insertion, in nanoseconds.
template <class CONTAINER, class KEY>
double benchInsert(CONTAINER *container, const bsl::vector<KEY>& keys)
{
    bsls::Stopwatch timer;
    timer.start();
    for (bsl::size_t i = 0; i < keys.size(); ++i) {
        container->insert(keys[i]);
    }
    timer.stop();
    return timer.elapsedTime() / static_cast<double>(keys.size()) * 1e9;
}

/// Query the specified `container` for each of the specified `keys`, load
/// into the specified `numFound` the number of keys reported present, and
/// return the average time per query, in nanoseconds.
template <class CONTAINER, class KEY>
double benchQueries(Uint64                  *numFound,
                    const CONTAINER&         container,
                    const bsl::vector<KEY>&  keys)
{
    bsls::Stopwatch timer;
    Uint64          found = 0;
    timer.start();
    for (bsl::size_t i = 0; i < keys.size(); ++i) {
        found += benchQuery(container, keys[i]);
    }
    timer.stop();
    *numFound = found;
    return timer.elapsedTime() / static_cast<double>(keys.size()) * 1e9;
}

/// Print one line of benchmark results, labelled with the specified
/// `keyName`, `numKeys`, and `label`: the specified `ins`, `hit`, and
/// `miss` times, the memory per key computed from the specified `bytes`,
/// and, unless the specified `numFalsePositives` is negative, the measured
/// false-positive rate.
void printResult(const char *keyName,
                 Uint64      numKeys,
                 const char *label,
                 double      ins,
                 double      hit,
                 double      miss,
                 Uint64      bytes,
                 double      numFalsePositives)
{
    const double n = static_cast<double>(numKeys);
    bsl::printf("%-6s %8llu %-24s insert %6.1f  hit %6.1f  miss %6.1f  "
                "bytes/key %6.2f",
                keyName,
                static_cast<unsigned long long>(numKeys),
                label,
                ins,
                hit,
                miss,
                static_cast<double>(bytes) / n);
    if (0 <= numFalsePositives) {
        bsl::printf("  fpr %.5f", numFalsePositives / n);
    }
    bsl::printf("\n");
}

/// Build a `bdlsk::BloomFilter` of the (template parameter) `LAYOUT`
/// having the specified `numBits` and `numHashes`, insert the specified
/// `present` keys, query the specified `queries` (all present) and
/// `absent` keys, and print the results with the specified `keyName` and
/// `label`.
template <bdlsk::BloomFilterUtil::Layout LAYOUT, class KEY>
void benchFilter(const char              *keyName,
                 const char              *label,
                 bsl::size_t              numBits,
                 int                      numHashes,
                 const bsl::vector<KEY>&  present,
                 const bsl::vector<KEY>&  queries,
                 const bsl::vector<KEY>&  absent)
{
    typedef bdlsk::BloomFilter<KEY,
                               bslh::DefaultSeededHashAlgorithm,
                               LAYOUT> Filter;

    bslma::TestAllocator ba("bloom", false);
    Filter               bloom(numBits, numHashes, &ba);
    Uint64               found;

    const double ins  = benchInsert(&bloom, present);
    const double hit  = benchQueries(&found, bloom, queries);
    ASSERTV(keyName, label, found == queries.size());
    const double miss = benchQueries(&found, bloom, absent);

    char fullLabel[40];
    bsl::snprintf(fullLabel, sizeof fullLabel, "%s,k=%d", label, numHashes);
    printResult(keyName, present.size(), fullLabel, ins, hit, miss,
                ba.numBytesInUse(), static_cast<double>(found));
}

/// Print the insertion time, query times for present and absent keys, the
/// memory per key, and the measured false-positive rate of
/// `bdlsk::BloomFilter` for several target rates, in the standard layout,
/// in the blocked layout sized for the same rate, and in the blocked layout
/// having the same memory as the standard one; and, if the specified
/// `exactSets` is `true`, of `bdlc::FlatHashSet` and `bsl::unordered_set`;
/// holding the specified `numKeys` keys of the (template parameter) type
/// `KEY`, labelled with the specified `keyName`.
template <class KEY>
void benchmark(const char *keyName, Uint64 numKeys, bool exactSets)
{
    typedef bdlsk::BloomFilterUtil U;

    bslma::NewDeleteAllocator nda;

    bsl::vector<KEY> present(&nda);
    bsl::vector<KEY> absent(&nda);
    for (Uint64 i = 0; i < numKeys; ++i) {
        present.push_back(makeBenchKey<KEY>(i));
        absent.push_back(makeBenchKey<KEY>(i + numKeys));
    }

    // Query the present keys in a different order than they were inserted.

    bsl::vector<KEY> queries(&nda);
    for (Uint64 i = 0; i < numKeys; ++i) {
        queries.push_back(present[(i * 7919) % numKeys]);
    }

    const double RATES[] = { 0.1, 0.01, 0.001 };
    for (int ri = 0; ri < 3; ++ri) {
        const bsl::size_t M  = U::optimalNumBits(numKeys, RATES[ri]);
        const int         K  = U::optimalNumHashes(M, numKeys);
        const bsl::size_t MB = U::optimalNumBitsBlocked(numKeys, RATES[ri]);
        const int         KB = U::optimalNumHashes(MB, numKeys);

        char label[32];
        bsl::snprintf(label, sizeof label, "std(p=%g)", RATES[ri]);
        benchFilter<U::e_STANDARD>(keyName, label, M, K,
                                   present, queries, absent);
        bsl::snprintf(label, sizeof label, "blk(p=%g)", RATES[ri]);
        benchFilter<U::e_BLOCKED>(keyName, label, MB, KB,
                                  present, queries, absent);
        bsl::snprintf(label, sizeof label, "blk(same m)");
        benchFilter<U::e_BLOCKED>(keyName, label, M, K,
                                  present, queries, absent);
    }

    if (!exactSets) {
        return;                                                       // RETURN
    }

    Uint64 found;
    {
        bslma::TestAllocator     fa("flat", false);
        bdlc::FlatHashSet<KEY>   flat(&fa);

        const double ins = benchInsert(&flat, present);
        const double hit = benchQueries(&found, flat, queries);
        ASSERTV(keyName, numKeys, found == numKeys);
        const double miss = benchQueries(&found, flat, absent);
        ASSERTV(keyName, numKeys, 0 == found);

        printResult(keyName, numKeys, "FlatHashSet", ins, hit, miss,
                    fa.numBytesInUse(), -1.0);
    }
    {
        bslma::TestAllocator      ua("unordered", false);
        bsl::unordered_set<KEY>   unordered(&ua);

        const double ins = benchInsert(&unordered, present);
        const double hit = benchQueries(&found, unordered, queries);
        ASSERTV(keyName, numKeys, found == numKeys);
        const double miss = benchQueries(&found, unordered, absent);
        ASSERTV(keyName, numKeys, 0 == found);

        printResult(keyName, numKeys, "unordered_set", ins, hit, miss,
                    ua.numBytesInUse(), -1.0);
    }
}

}  // close unnamed namespace

// ============================================================================
//                            MAIN PROGRAM
// ----------------------------------------------------------------------------

int main(int argc, char *argv[])
{
    int            test = argc > 1 ? bsl::atoi(argv[1]) : 0;
                verbose = argc > 2;
            veryVerbose = argc > 3;
        veryVeryVerbose = argc > 4;
    veryVeryVeryVerbose = argc > 5;

    cout << "TEST " << __FILE__ << " CASE " << test << endl;

    // CONCERN: In no case does memory come from the global allocator.

    bslma::TestAllocator globalAllocator("global", veryVeryVeryVerbose);
    bslma::Default::setGlobalAllocator(&globalAllocator);

    bslma::TestAllocator defaultAllocator("default", veryVeryVeryVerbose);
    bslma::Default::setDefaultAllocatorRaw(&defaultAllocator);

    switch (test) { case 0:  // Zero is always the leading case.
      case 19: {
        // --------------------------------------------------------------------
        // USAGE EXAMPLE
        //
        // Concerns:
        // 1. The usage example provided in the component header file compiles,
        //    links, and runs as shown.
        //
        // Plan:
        // 1. Incorporate usage example from header into test driver, remove
        //    leading comment characters, and replace `assert` with `ASSERT`.
        //    (C-1)
        //
        // Testing:
        //   USAGE EXAMPLE
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "USAGE EXAMPLE" << endl
                          << "=============" << endl;

///Usage
///-----
// This section illustrates intended usage of this component.
//
///Example 1: Avoiding Expensive Lookups of Absent Keys
/// - - - - - - - - - - - - - - - - - - - - - - - - - -
// Suppose we have a large table of user accounts that is stored on disk, and
// that most of the user names we look up are not in the table.  We can avoid
// most of the (expensive) disk reads for absent names by first querying a
// Bloom filter of the names in the table, which is small enough to be kept in
// memory.
//
// First, we choose the parameters of the filter for the number of accounts we
// expect and the fraction of lookups of absent names that we can tolerate
// reaching the disk:
// ```
    const bsl::size_t expectedNumAccounts = 10000;
    const double      falsePositiveRate   = 0.01;

    const bsl::size_t numBits   = bdlsk::BloomFilterUtil::optimalNumBits(
                                                          expectedNumAccounts,
                                                          falsePositiveRate);
    const int         numHashes = bdlsk::BloomFilterUtil::optimalNumHashes(
                                                          numBits,
                                                          expectedNumAccounts);
// ```
// Then, we create the filter and insert the name of every account:
// ```
    bslma::TestAllocator oa("object");

    bdlsk::BloomFilter<bsl::string> accounts(numBits, numHashes, &oa);

    for (bsl::size_t i = 0; i < expectedNumAccounts; ++i) {
        bsl::ostringstream name;
        name << "user" << i;
        accounts.insert(name.str());
    }
// ```
// Next, we observe that every inserted name is reported as possibly present
// (a Bloom filter never reports a false negative):
// ```
    ASSERT(accounts.mayContain("user0"));
    ASSERT(accounts.mayContain("user9999"));
// ```
// Then, we count how many of 10000 names that are not in the table are
// (falsely) reported as possibly present:
// ```
    int numFalsePositives = 0;
    for (int i = 0; i < 10000; ++i) {
        bsl::ostringstream name;
        name << "guest" << i;
        if (accounts.mayContain(name.str())) {
            ++numFalsePositives;  // A disk read would be needed.
        }
    }
// ```
// Now, we observe that about 1% of the absent names reach the disk, as
// planned, and that the filter's own estimate agrees:
// ```
    ASSERT(50 < numFalsePositives && numFalsePositives < 200);

    const double estimate = accounts.estimatedFalsePositiveRate();
    ASSERT(0.005 < estimate && estimate < 0.02);
// ```
// Finally, we observe that the filter uses about 1.2 bytes of memory per
// account:
// ```
    ASSERT(oa.numBytesInUse() < 13000);
// ```
//
///Example 2: Combining Filters Built Separately
///- - - - - - - - - - - - - - - - - - - - - - -
// Suppose that two servers each record the identifiers of the requests they
// have seen in a Bloom filter, and that we want a single filter of all the
// requests seen by either server.  Because the filters have the same
// parameters (including the seed), we can combine them with `operator|=`.
//
// First, we create two filters having the same parameters, and insert into
// each the identifiers seen by one server:
// ```
    const bsl::uint64_t seed = 0xfeedULL;

    bdlsk::BloomFilter<int> serverA(4096, 5, seed, &oa);
    bdlsk::BloomFilter<int> serverB(4096, 5, seed, &oa);

    for (int id = 0; id < 200; ++id) {
        serverA.insert(id);
    }
    for (int id = 100; id < 300; ++id) {
        serverB.insert(id);
    }
// ```
// Then, we combine the filters:
// ```
    bdlsk::BloomFilter<int> combined(serverA, &oa);
    combined |= serverB;
// ```
// Next, we observe that the combined filter reports every identifier seen by
// either server:
// ```
    for (int id = 0; id < 300; ++id) {
        ASSERT(combined.mayContain(id));
    }
// ```
// Finally, we observe that the combined filter has the same value as a filter
// into which every identifier was inserted directly:
// ```
    bdlsk::BloomFilter<int> direct(4096, 5, seed, &oa);
    for (int id = 0; id < 300; ++id) {
        direct.insert(id);
    }
    ASSERT(direct == combined);
// ```
//
///Example 3: Sending a Blocked Filter to Another Process
/// - - - - - - - - - - - - - - - - - - - - - - - - - - -
// Suppose that a server builds a large filter of the keys it stores, and
// sends it to its clients, which query it often.  We choose the blocked
// layout, whose queries touch one 64-byte block, and a hashing algorithm
// whose values are stable across releases, since the filter is sent to other
// processes.
//
// First, we size the filter for the blocked layout, which needs slightly more
// bits than a standard filter for the same false-positive rate:
// ```
    typedef bdlsk::BloomFilterUtil Util;
    typedef bdlsk::BloomFilter<int, bslh::SipHashAlgorithm, Util::e_BLOCKED>
                                                                 BlockedFilter;

    const bsl::size_t numKeys   = 10000;
    const bsl::size_t blockBits = Util::optimalNumBitsBlocked(numKeys, 0.01);
    const int         blockK    = Util::optimalNumHashes(blockBits, numKeys);

    ASSERT(0 == blockBits % Util::k_BITS_PER_BLOCK);
    ASSERT(blockBits > Util::optimalNumBits(numKeys, 0.01));
// ```
// Then, the server creates the filter and inserts its keys:
// ```
    BlockedFilter serverFilter(blockBits, blockK, 0x5eedULL, &oa);
    for (int key = 0; key < static_cast<int>(numKeys); ++key) {
        serverFilter.insert(key);
    }
// ```
// Next, the server externalizes the filter using BDEX:
// ```
    const int version = BlockedFilter::maxSupportedBdexVersion(20261204);

    bslx::ByteOutStream out(20261204, &oa);
    serverFilter.bdexStreamOut(out, version);
    ASSERT(out);
// ```
// Then, a client, having received the bytes, streams them into its own
// filter:
// ```
    BlockedFilter      clientFilter(&oa);
    bslx::ByteInStream in(out.data(), out.length());

    clientFilter.bdexStreamIn(in, version);
    ASSERT(in);
    ASSERT(serverFilter == clientFilter);
// ```
// Finally, the client observes that every key of the server is reported as
// possibly present:
// ```
    for (int key = 0; key < static_cast<int>(numKeys); ++key) {
        ASSERT(clientFilter.mayContain(key));
    }
// ```

        if (veryVerbose) { P_(numFalsePositives) P(estimate) }
      } break;
      case 18: {
        // --------------------------------------------------------------------
        // BLOCKED LAYOUT
        //
        // Concerns:
        // 1. A blocked filter's number of bits is the requested number
        //    rounded up to a multiple of 512 (0 stays 0).
        //
        // 2. `insert` sets exactly the bits of the documented scheme (one
        //    block chosen by the hash value, independent positions in it),
        //    for several key types, algorithms, sizes, numbers of hash
        //    functions (including more than one generator draw, and 512),
        //    and seeds, and returns `true` if and only if it sets a new bit.
        //
        // 3. There are no false negatives, and neither `insert` nor
        //    `mayContain` allocates memory.
        //
        // 4. `estimatedFalsePositiveRate` is the mean, over the blocks, of
        //    `(x / 512)^k`, where `x` is the number of bits set in the block,
        //    and is 1 for a filter having zero bits.
        //
        // 5. The observed false-positive rate of a filter sized by
        //    `optimalNumBitsBlocked` agrees with `blockedFalsePositiveRate`,
        //    and is at most the target rate (within sampling error).
        //
        // 6. The value operations (copy, equality, union, swap, `clear`,
        //    `estimatedNumItems`) work for the blocked layout, and the union
        //    equals the filter of all the keys.
        //
        // 7. More than 512 hash functions are rejected for the blocked layout
        //    (but not for the standard layout).
        //
        // Plan:
        // 1. Create blocked filters of several sizes and check `numBits`.
        //    (C-1)
        //
        // 2. Use `testBlockedBits`, which compares the bits of the filter with
        //    an independent model (`markBlockedBits`), for `int`, `Uint64`,
        //    `bsl::string`, and `Point` keys and the default and SipHash
        //    algorithms.  (C-2,3)
        //
        // 3. Fill a filter, compute the expected estimate from `isBitSet`
        //    block by block, and compare.  (C-4)
        //
        // 4. For each (target rate, key type, algorithm, seed), insert 10000
        //    keys, query 200000 other keys, and verify that the observed rate
        //    is within 25% of the theoretical rate (at least 200 expected
        //    false positives, so more than 3.5 standard deviations; the seeds
        //    are fixed, so the results are deterministic) and that the
        //    estimate is within 20% (the false-positive rate of one blocked
        //    filter varies more than that of a standard filter, because the
        //    loads of the blocks vary; the largest deviation observed is
        //    13%).  (C-5)
        //
        // 5. Exercise the value operations on blocked filters.  (C-6)
        //
        // 6. Use `bsls::AssertTestHandlerGuard` to verify that a blocked
        //    filter rejects 513 hash functions and accepts 512.  (C-7)
        //
        // Testing:
        //   CONCERN: the blocked layout sets the documented bits
        //   static size_t adjustNumBits(size_t numBits);
        //   static unsigned nextPosition(uint64_t *, int *, uint64_t *);
        //   size_t blockProbe(uint64_t *state, uint64_t hash) const;
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "BLOCKED LAYOUT" << endl
                          << "==============" << endl;

        typedef bslh::DefaultSeededHashAlgorithm Default;
        typedef bslh::SipHashAlgorithm           Sip;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);

        if (verbose) cout << "\tRounding of the number of bits." << endl;
        {
            const struct {
                int         d_line;      // source line number
                bsl::size_t d_numBits;   // requested number of bits
                bsl::size_t d_expected;  // expected number of bits
            } DATA[] = {
                { L_,    0,    0 },
                { L_,    1,  512 },
                { L_,  511,  512 },
                { L_,  512,  512 },
                { L_,  513, 1024 },
                { L_, 1024, 1024 },
                { L_, 5000, 5120 },
            };
            const int NUM_DATA = sizeof DATA / sizeof *DATA;

            for (int ti = 0; ti < NUM_DATA; ++ti) {
                const int         LINE = DATA[ti].d_line;
                const bsl::size_t M    = DATA[ti].d_numBits;
                const bsl::size_t EXP  = DATA[ti].d_expected;

                const BObj X(M, 3, &oa);
                ASSERTV(LINE, EXP == X.numBits());
                ASSERTV(LINE, 0   == X.numBitsSet());

                const BObj Y(M, 3, 5, &oa);
                ASSERTV(LINE, EXP == Y.numBits());
                ASSERTV(LINE, 5   == Y.seed());
                ASSERTV(LINE, 2 * EXP / 8 ==
                                static_cast<bsl::size_t>(oa.numBytesInUse()));
            }
        }

        if (verbose) cout << "\tExact bits." << endl;
        {
            testBlockedBits<int,         Default>("int");
            testBlockedBits<int,         Sip    >("int, SipHash");
            testBlockedBits<Uint64,      Default>("Uint64");
            testBlockedBits<bsl::string, Default>("string");
            testBlockedBits<bsl::string, Sip    >("string, SipHash");
            testBlockedBits<Point,       Default>("Point");
        }

        if (verbose) cout << "\tEstimated false-positive rate." << endl;
        {
            const BObj Z(&oa);
            ASSERT(1.0 == Z.estimatedFalsePositiveRate());

            for (int k = 1; k <= 9; k += 4) {
                BObj        mX(4096, k, 17, &oa);
                const BObj& X = mX;

                ASSERTV(k, 0.0 == X.estimatedFalsePositiveRate());

                for (int i = 0; i < 300; ++i) {
                    mX.insert(i * 7919);
                }

                double sum = 0.0;
                for (bsl::size_t b = 0; b < X.numBits() / 512; ++b) {
                    int x = 0;
                    for (bsl::size_t j = 0; j < 512; ++j) {
                        x += X.isBitSet(b * 512 + j);
                    }
                    sum += bsl::pow(x / 512.0, k);
                }
                const bsl::size_t NUM_BLOCKS = X.numBits() / 512;
                const double      EXP        = sum
                                           / static_cast<double>(NUM_BLOCKS);
                const double      EST        =
                                             X.estimatedFalsePositiveRate();

                if (veryVerbose) { T_ P_(k) P_(EXP) P(EST) }

                ASSERTV(k, EXP, EST, bsl::fabs(EXP - EST) <= 1e-12 * EXP);
                ASSERTV(k, 0.0 < EST);
            }
        }

        if (verbose) cout << "\tFalse-positive rate." << endl;
        {
            const Uint64 NUM_KEYS    = 10000;
            const Uint64 NUM_QUERIES = 200000;

            const double RATES[] = { 0.1, 0.01, 0.001 };
            const Uint64 SEEDS[] = { 0, 0x123456789abcdefULL };

            for (int ri = 0; ri < 3; ++ri) {
                for (int si = 0; si < 2; ++si) {
                    for (int ti = 0; ti < 3; ++ti) {
                        const double RATE = RATES[ri];
                        const Uint64 SEED = SEEDS[si];

                        double theory;
                        double estimate;
                        double observed;

                        switch (ti) {
                          case 0: {
                            observed =
                                 measureBlockedFalsePositiveRate<Uint64,
                                                                 Default>(
                                        &theory, &estimate,
                                        NUM_KEYS, RATE, NUM_QUERIES, SEED);
                          } break;
                          case 1: {
                            observed =
                                 measureBlockedFalsePositiveRate<Uint64, Sip>(
                                        &theory, &estimate,
                                        NUM_KEYS, RATE, NUM_QUERIES, SEED);
                          } break;
                          default: {
                            observed =
                                 measureBlockedFalsePositiveRate<bsl::string,
                                                                 Default>(
                                        &theory, &estimate,
                                        NUM_KEYS, RATE, NUM_QUERIES, SEED);
                          } break;
                        }

                        if (veryVerbose) {
                            T_ P_(RATE) P_(SEED) P_(ti) P_(theory)
                            P_(estimate) P(observed)
                        }

                        ASSERTV(RATE, SEED, ti, theory, theory <= RATE);
                        ASSERTV(RATE, SEED, ti, theory, observed,
                                bsl::fabs(observed - theory) < 0.25 * theory);
                        ASSERTV(RATE, SEED, ti, theory, estimate,
                                bsl::fabs(estimate - theory) < 0.20 * theory);
                    }
                }
            }
        }

        if (verbose) cout << "\tValue operations." << endl;
        {
            BObj mA(2048, 5, 3, &oa);  const BObj& A = mA;
            BObj mB(2048, 5, 3, &oa);  const BObj& B = mB;
            BObj mD(2048, 5, 3, &oa);  const BObj& D = mD;

            for (int i = 0; i < 100; ++i) {
                mA.insert(i);
                mD.insert(i);
            }
            for (int i = 100; i < 200; ++i) {
                mB.insert(i);
                mD.insert(i);
            }
            ASSERT(A != B);

            BObj mC(A, &oa);  const BObj& C = mC;
            ASSERT(A == C);

            mC |= B;
            ASSERT(D == C);
            ASSERT(A != C);
            for (int i = 0; i < 200; ++i) {
                ASSERTV(i, C.mayContain(i));
            }

            const double N = C.estimatedNumItems();
            ASSERTV(N, 170.0 < N && N < 230.0);

            mA.swap(mC);
            ASSERT(D == A);
            swap(mA, mC);
            ASSERT(D == C);

            BObj mE(&oa);
            mE = C;
            ASSERT(D == mE);

            mC.clear();
            ASSERT(0    == C.numBitsSet());
            ASSERT(2048 == C.numBits());
            ASSERT(D    != C);

            BObj mF(MoveUtil::move(mE));
            ASSERT(D == mF);
            ASSERT(0 == mE.numBits());
        }

        if (verbose) cout << "\tNegative testing." << endl;
        {
            bsls::AssertTestHandlerGuard hG;

            ASSERT_FAIL(BObj(512, 513, &oa));
            ASSERT_FAIL(BObj(512, 513, 0, &oa));
            ASSERT_PASS(BObj(512, 512, &oa));
            ASSERT_PASS(BObj(512, 512, 0, &oa));
            ASSERT_PASS(Obj(512, 513, 0, &oa));
        }

        ASSERT(0 == oa.numBytesInUse());
      } break;
      case 17: {
        // --------------------------------------------------------------------
        // TYPE TRAITS
        //
        // Concerns:
        // 1. `BloomFilter` declares the `bslma::UsesBslmaAllocator` and
        //    `bslmf::IsBitwiseMoveable` traits, for several template
        //    arguments.
        //
        // 2. `BloomFilter` does not declare `bslalg::HasStlIterators`.
        //
        // 3. `key_type` is `KEY`, and `allocator_type` is `bsl::allocator<>`.
        //
        // Plan:
        // 1. Use `BSLMF_ASSERT` to verify each trait and type.  (C-1..3)
        //
        // Testing:
        //   CONCERN: `BloomFilter` has the necessary type traits
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "TYPE TRAITS" << endl
                          << "===========" << endl;

        typedef bdlsk::BloomFilter<bsl::string, bslh::SipHashAlgorithm> SObj;

        BSLMF_ASSERT(bslma::UsesBslmaAllocator<Obj>::value);
        BSLMF_ASSERT(bslma::UsesBslmaAllocator<SObj>::value);
        BSLMF_ASSERT(bslmf::IsBitwiseMoveable<Obj>::value);
        BSLMF_ASSERT(bslmf::IsBitwiseMoveable<SObj>::value);
        BSLMF_ASSERT(!bslalg::HasStlIterators<Obj>::value);

        BSLMF_ASSERT((bsl::is_same<int,         Obj::key_type>::value));
        BSLMF_ASSERT((bsl::is_same<bsl::string, SObj::key_type>::value));
        BSLMF_ASSERT((bsl::is_same<bsl::allocator<>,
                                   Obj::allocator_type>::value));
      } break;
      case 16: {
        // --------------------------------------------------------------------
        // FALSE-POSITIVE RATE
        //
        // Concerns:
        // 1. The observed false-positive rate of a filter sized by
        //    `BloomFilterUtil` agrees with the theoretical rate, for several
        //    target rates, key types, and hashing algorithms (i.e., double
        //    hashing does not degrade the rate).
        //
        // 2. `estimatedFalsePositiveRate` agrees with the theoretical rate.
        //
        // Plan:
        // 1. For each (target rate, key type, algorithm, seed) in a table,
        //    insert 10000 keys and query 200000 other keys, and verify that
        //    the observed rate is within 25% of the theoretical rate.  With
        //    at least 200 expected false positives, 25% is more than 3.5
        //    standard deviations; moreover, the seeds are fixed, so each
        //    result is deterministic, and the margins of the observed
        //    results (printed in very verbose mode) are large.  (C-1)
        //
        // 2. Verify that the filter's estimate is within 10% of the
        //    theoretical rate.  (C-2)
        //
        // Testing:
        //   CONCERN: the false-positive rate agrees with theory
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "FALSE-POSITIVE RATE" << endl
                          << "===================" << endl;

        typedef bslh::DefaultSeededHashAlgorithm Default;
        typedef bslh::SipHashAlgorithm           Sip;

        const Uint64 NUM_KEYS    = 10000;
        const Uint64 NUM_QUERIES = 200000;

        const double RATES[] = { 0.1, 0.01, 0.001 };
        const Uint64 SEEDS[] = { 0, 0x123456789abcdefULL };

        for (int ri = 0; ri < 3; ++ri) {
            for (int si = 0; si < 2; ++si) {
                for (int ti = 0; ti < 4; ++ti) {
                    const double RATE = RATES[ri];
                    const Uint64 SEED = SEEDS[si];

                    double theory;
                    double estimate;
                    double observed;

                    switch (ti) {
                      case 0: {
                        observed = measureFalsePositiveRate<Uint64, Default>(
                                    &theory, &estimate,
                                    NUM_KEYS, RATE, NUM_QUERIES, SEED);
                      } break;
                      case 1: {
                        observed = measureFalsePositiveRate<Uint64, Sip>(
                                    &theory, &estimate,
                                    NUM_KEYS, RATE, NUM_QUERIES, SEED);
                      } break;
                      case 2: {
                        observed = measureFalsePositiveRate<Point, Default>(
                                    &theory, &estimate,
                                    NUM_KEYS, RATE, NUM_QUERIES, SEED);
                      } break;
                      default: {
                        observed =
                               measureFalsePositiveRate<bsl::string, Default>(
                                    &theory, &estimate,
                                    NUM_KEYS, RATE, NUM_QUERIES, SEED);
                      } break;
                    }

                    if (veryVerbose) {
                        T_ P_(RATE) P_(SEED) P_(ti) P_(theory) P_(estimate)
                        P(observed)
                    }

                    ASSERTV(RATE, SEED, ti, theory, observed,
                            bsl::fabs(observed - theory) < 0.25 * theory);
                    ASSERTV(RATE, SEED, ti, theory, estimate,
                            bsl::fabs(estimate - theory) < 0.10 * theory);
                }
            }
        }
      } break;
      case 15: {
        // --------------------------------------------------------------------
        // ESTIMATORS
        //
        // Concerns:
        // 1. `numBitsSet` returns the number of bits for which `isBitSet` is
        //    `true`, including bits in the last, partially used, word.
        //
        // 2. `estimatedFalsePositiveRate` and `estimatedNumItems` apply the
        //    `BloomFilterUtil` formulas to `numBits`, `numHashes`, and
        //    `numBitsSet`, including for a filter having zero bits and for a
        //    filter all of whose bits are set.
        //
        // 3. `estimatedNumItems` is close to the number of distinct keys
        //    inserted.
        //
        // 4. The accessors do not allocate memory.
        //
        // Plan:
        // 1. For each row of `DEFAULT_DATA`, compare the three accessors with
        //    the expected values computed from the expected bits.  (C-1,2,4)
        //
        // 2. Insert keys into small filters (of sizes that are not multiples
        //    of 64) until every bit is set, and verify the accessors, in
        //    particular that `numBitsSet() == numBits()`.  (C-1,2)
        //
        // 3. Insert 1000 distinct keys, each twice, into a filter having
        //    10000 bits and 5 hash functions, and verify that the estimate is
        //    within 5% of 1000.  (C-3)
        //
        // Testing:
        //   double estimatedFalsePositiveRate() const;
        //   double estimatedNumItems() const;
        //   size_t numBitsSet() const;
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "ESTIMATORS" << endl
                          << "==========" << endl;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);

        for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
            const DefaultDataRow& ROW  = DEFAULT_DATA[ti];
            const int             LINE = ROW.d_line;

            bsl::vector<char> bits(&sa);
            expectedBits(&bits, ROW);
            bsl::size_t numSet = 0;
            for (bsl::size_t i = 0; i < bits.size(); ++i) {
                numSet += bits[i];
            }

            Obj        mX(ROW.d_numBits, ROW.d_numHashes, ROW.d_seed, &oa);
            const Obj& X = gg(&mX, ROW.d_spec);

            bslma::TestAllocatorMonitor oam(&oa);

            ASSERTV(LINE, numSet, X.numBitsSet(), numSet == X.numBitsSet());
            ASSERTV(LINE, Util::falsePositiveRateFromFill(ROW.d_numBits,
                                                          ROW.d_numHashes,
                                                          numSet)
                                         == X.estimatedFalsePositiveRate());
            ASSERTV(LINE, Util::estimateNumItems(ROW.d_numBits,
                                                 ROW.d_numHashes,
                                                 numSet)
                                                  == X.estimatedNumItems());
            ASSERTV(LINE, oam.isTotalSame());
        }

        if (verbose) cout << "\tFilling filters completely." << endl;
        {
            const bsl::size_t SIZES[] = { 1, 7, 63, 64, 65, 127, 129, 200 };
            for (int si = 0; si < 8; ++si) {
                const bsl::size_t M = SIZES[si];

                Obj        mX(M, 2, &oa);
                const Obj& X = mX;

                int key = 0;
                while (X.numBitsSet() < M) {
                    mX.insert(key++);
                    bsl::size_t count = 0;
                    for (bsl::size_t i = 0; i < M; ++i) {
                        count += X.isBitSet(i);
                    }
                    ASSERTV(M, key, count == X.numBitsSet());
                    ASSERTV(M, key, X.numBitsSet() <= M);
                }
                ASSERTV(M, M == X.numBitsSet());
                ASSERTV(M, 1.0 == X.estimatedFalsePositiveRate());
                ASSERTV(M, bsl::numeric_limits<double>::infinity()
                                                    == X.estimatedNumItems());
            }

            const Obj Z(&oa);
            ASSERT(0   == Z.numBitsSet());
            ASSERT(1.0 == Z.estimatedFalsePositiveRate());
            ASSERT(0.0 == Z.estimatedNumItems());
        }

        if (verbose) cout << "\tEstimating the number of items." << endl;
        {
            Obj        mX(10000, 5, &oa);  const Obj& X = mX;
            for (int i = 0; i < 1000; ++i) {
                mX.insert(i);
                mX.insert(i);
            }
            const double N = X.estimatedNumItems();
            if (veryVerbose) { T_ P(N) }
            ASSERTV(N, 950.0 < N && N < 1050.0);
        }
      } break;
      case 14: {
        // --------------------------------------------------------------------
        // UNION OPERATOR
        //
        // Concerns:
        // 1. `x |= y` gives `x` the value of a filter into which the keys of
        //    both `x` and `y` were inserted, leaves `y` unchanged, and returns
        //    a reference to `x`.
        //
        // 2. `x |= x` has no effect (aliasing).
        //
        // 3. The operation does not allocate memory.
        //
        // 4. QoI: Asserted precondition violations (different number of bits,
        //    number of hash functions, or seed) are detected when enabled.
        //
        // Plan:
        // 1. For each pair of rows of `DEFAULT_DATA` having the same number of
        //    bits, number of hash functions, and seed, verify that the union
        //    equals the filter built from the concatenated specifications.
        //    (C-1,3)
        //
        // 2. Apply `|=` to each object with itself.  (C-2)
        //
        // 3. Use `ASSERT_FAIL`/`ASSERT_PASS` with filters differing in one
        //    parameter.  (C-4)
        //
        // Testing:
        //   BloomFilter& operator|=(const BloomFilter& other);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "UNION OPERATOR" << endl
                          << "==============" << endl;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);

        int numUnions = 0;
        for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
            const DefaultDataRow& R1 = DEFAULT_DATA[ti];
            const bsl::size_t     M1 = R1.d_numBits;
            const int             K1 = R1.d_numHashes;
            const Uint64          S1 = R1.d_seed;


            for (int tj = 0; tj < DEFAULT_NUM_DATA; ++tj) {
                const DefaultDataRow& R2 = DEFAULT_DATA[tj];
                const bsl::size_t     M2 = R2.d_numBits;
                const int             K2 = R2.d_numHashes;
                const Uint64          S2 = R2.d_seed;


                if (R1.d_numBits   != R2.d_numBits   ||
                    R1.d_numHashes != R2.d_numHashes ||
                    R1.d_seed      != R2.d_seed) {
                    continue;
                }

                Obj        mX(M1, K1, S1, &oa);
                const Obj& X = gg(&mX, R1.d_spec);
                Obj        mY(M2, K2, S2, &oa);
                const Obj& Y = gg(&mY, R2.d_spec);
                const Obj  YY(Y, &sa);

                Obj        mE(M1, K1, S1, &sa);
                gg(&mE, R1.d_spec);
                const Obj& E = gg(&mE, R2.d_spec);

                bslma::TestAllocatorMonitor oam(&oa);

                Obj *mR = &(mX |= Y);
                ASSERTV(R1.d_line, R2.d_line, &mX == mR);
                ASSERTV(R1.d_line, R2.d_line, E   == X);
                ASSERTV(R1.d_line, R2.d_line, YY  == Y);
                ASSERTV(R1.d_line, R2.d_line, oam.isTotalSame());
                ++numUnions;
            }
        }
        ASSERTV(numUnions, DEFAULT_NUM_DATA < numUnions);

        if (verbose) cout << "\tAliasing." << endl;
        for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
            const DefaultDataRow& ROW = DEFAULT_DATA[ti];

            Obj        mX(ROW.d_numBits, ROW.d_numHashes, ROW.d_seed, &oa);
            const Obj& X = gg(&mX, ROW.d_spec);
            const Obj  W(X, &sa);

            Obj *mR = &(mX |= X);
            ASSERTV(ROW.d_line, &mX == mR);
            ASSERTV(ROW.d_line, W   == X);
        }

        if (verbose) cout << "\tNegative Testing." << endl;
        {
            bsls::AssertTestHandlerGuard hG;

            Obj       mX(100, 3, 7, &oa);
            const Obj A(100, 3, 7, &oa);
            const Obj B(101, 3, 7, &oa);
            const Obj C(100, 4, 7, &oa);
            const Obj D(100, 3, 8, &oa);

            ASSERT_PASS(mX |= A);
            ASSERT_FAIL(mX |= B);
            ASSERT_FAIL(mX |= C);
            ASSERT_FAIL(mX |= D);
        }
      } break;
      case 13: {
        // --------------------------------------------------------------------
        // QUERIES, CLEAR, AND NO FALSE NEGATIVES
        //
        // Concerns:
        // 1. `insert` sets exactly the bits computed (independently) for the
        //    key, and `mayContain` returns `true` for every key inserted,
        //    i.e., there are no false negatives, for keys of fundamental,
        //    allocating, and user-defined types, for several seeded hashing
        //    algorithms, and for every number of bits (including those for
        //    which the step of the probe sequence and the number of bits are
        //    not relatively prime).
        //
        // 2. `mayContain` returns `false` for a key one of whose bits is not
        //    set, and returns `true` for every key if `0 == numBits()`.
        //
        // 3. `clear` unsets every bit and leaves the number of bits, number
        //    of hash functions, seed, and allocator unchanged.
        //
        // 4. Neither `insert`, `mayContain`, nor `clear` allocates memory.
        //
        // 5. `mayContain` is `const`.
        //
        // Plan:
        // 1. For each key type in `{int, Uint64, bsl::string, Point}` and
        //    hashing algorithm in `{default, SipHash, SpookyHash}`, and a
        //    range of filter sizes, numbers of hash functions, and seeds,
        //    insert keys, verify the bits and that every inserted key is
        //    reported present (through a `const` reference), then `clear`.
        //    (C-1,3..5)
        //
        // 2. For each row of `DEFAULT_DATA`, verify `mayContain` against the
        //    expected bits for keys `0 .. 199`.  (C-2)
        //
        // Testing:
        //   bool mayContain(const KEY& key) const;
        //   void clear();
        //   CONCERN: no false negatives, for several key types and algorithms
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "QUERIES, CLEAR, AND NO FALSE NEGATIVES" << endl
                          << "======================================" << endl;

        typedef bslh::DefaultSeededHashAlgorithm Default;
        typedef bslh::SipHashAlgorithm           Sip;
        typedef bslh::SpookyHashAlgorithm        Spooky;

        testNoFalseNegatives<int,         Default>("int/default");
        testNoFalseNegatives<Uint64,      Default>("Uint64/default");
        testNoFalseNegatives<bsl::string, Default>("string/default");
        testNoFalseNegatives<Point,       Default>("Point/default");
        testNoFalseNegatives<int,         Sip>("int/sip");
        testNoFalseNegatives<bsl::string, Sip>("string/sip");
        testNoFalseNegatives<Uint64,      Spooky>("Uint64/spooky");
        testNoFalseNegatives<bsl::string, Spooky>("string/spooky");

        if (verbose) cout << "\tQueries against the expected bits." << endl;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);

        for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
            const DefaultDataRow& ROW  = DEFAULT_DATA[ti];
            const int             LINE = ROW.d_line;

            bsl::vector<char> bits(&sa);
            expectedBits(&bits, ROW);

            Obj        mX(ROW.d_numBits, ROW.d_numHashes, ROW.d_seed, &oa);
            const Obj& X = gg(&mX, ROW.d_spec);

            int numAbsent = 0;
            for (int key = 0; key < 200; ++key) {
                bool expected = true;
                if (0 < ROW.d_numBits) {
                    bsl::vector<char> keyBits(ROW.d_numBits, 0, &sa);
                    markBits<bslh::DefaultSeededHashAlgorithm>(
                                                            &keyBits,
                                                            key,
                                                            ROW.d_numBits,
                                                            ROW.d_numHashes,
                                                            ROW.d_seed);
                    for (bsl::size_t i = 0; i < ROW.d_numBits; ++i) {
                        if (keyBits[i] && !bits[i]) {
                            expected = false;
                        }
                    }
                }
                numAbsent += !expected;
                ASSERTV(LINE, key, expected == X.mayContain(key));
            }
            if (veryVerbose) { T_ P_(LINE) P(numAbsent) }
            if (64 <= ROW.d_numBits) {
                ASSERTV(LINE, numAbsent, 100 < numAbsent);
            }
        }
      } break;
      case 12: {
        // --------------------------------------------------------------------
        // MOVE-ASSIGNMENT OPERATOR
        //
        // Concerns:
        // 1. The target gets the value of the source, keeps its allocator,
        //    and a reference to the target is returned.
        //
        // 2. If the allocators are the same, no memory is allocated, and the
        //    source is left in a valid state (having zero bits).
        //
        // 3. If the allocators differ, the source is unchanged, and the
        //    operation is exception neutral and leaves the target unchanged
        //    if an exception is thrown.
        //
        // 4. Self-assignment has no effect.
        //
        // 5. The source can be reused after the move.
        //
        // Plan:
        // 1. For each pair of rows of `DEFAULT_DATA`, move-assign with the
        //    same allocator, verifying the values and allocator use, then
        //    assign to and insert into the source.  (C-1,2,5)
        //
        // 2. Repeat with different allocators, within the exception-test
        //    loop.  (C-1,3)
        //
        // 3. Move-assign each object to itself.  (C-4)
        //
        // Testing:
        //   BloomFilter& operator=(MovableRef<BloomFilter> rhs);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "MOVE-ASSIGNMENT OPERATOR" << endl
                          << "========================" << endl;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator za("other",   veryVeryVeryVerbose);

        for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
            const DefaultDataRow& R1 = DEFAULT_DATA[ti];
            const bsl::size_t     M1 = R1.d_numBits;
            const int             K1 = R1.d_numHashes;
            const Uint64          S1 = R1.d_seed;


            for (int tj = 0; tj < DEFAULT_NUM_DATA; ++tj) {
                const DefaultDataRow& R2 = DEFAULT_DATA[tj];
                const bsl::size_t     M2 = R2.d_numBits;
                const int             K2 = R2.d_numHashes;
                const Uint64          S2 = R2.d_seed;


                Obj        mW(M2, K2, S2, &sa);
                const Obj& W = gg(&mW, R2.d_spec);

                // Same allocator.
                {
                    Obj        mX(M1, K1, S1, &oa);
                    const Obj& X = gg(&mX, R1.d_spec);
                    Obj        mY(M2, K2, S2, &oa);
                    const Obj& Y = gg(&mY, R2.d_spec);

                    bslma::TestAllocatorMonitor oam(&oa);

                    Obj *mR = &(mX = MoveUtil::move(mY));
                    ASSERTV(R1.d_line, R2.d_line, &mX == mR);
                    ASSERTV(R1.d_line, R2.d_line, W   == X);
                    ASSERTV(R1.d_line, R2.d_line, 0   == Y.numBits());
                    ASSERTV(R1.d_line, R2.d_line, Alloc(&oa) ==
                                                         X.get_allocator());
                    ASSERTV(R1.d_line, R2.d_line, Alloc(&oa) ==
                                                         Y.get_allocator());
                    ASSERTV(R1.d_line, R2.d_line, oam.isTotalSame());

                    // Reuse the source.

                    mY = W;
                    ASSERTV(R1.d_line, R2.d_line, W == Y);
                    mY.insert(1);
                    ASSERTV(R1.d_line, R2.d_line, Y.mayContain(1));
                }

                // Different allocators.
                {
                    Obj        mX(M1, K1, S1, &oa);
                    const Obj& X = gg(&mX, R1.d_spec);
                    const Obj  XX(X, &sa);
                    Obj        mY(M2, K2, S2, &za);
                    const Obj& Y = gg(&mY, R2.d_spec);

                    BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                        if (veryVeryVerbose) {
                            T_ T_ Q(ExceptionTestBody)
                        }
                        ASSERTV(R1.d_line, R2.d_line, XX == X);

                        Obj *mR = &(mX = MoveUtil::move(mY));
                        ASSERTV(R1.d_line, R2.d_line, &mX == mR);
                    } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                    ASSERTV(R1.d_line, R2.d_line, W == X);
                    ASSERTV(R1.d_line, R2.d_line, W == Y);
                    ASSERTV(R1.d_line, R2.d_line, Alloc(&oa) ==
                                                         X.get_allocator());
                    ASSERTV(R1.d_line, R2.d_line, Alloc(&za) ==
                                                         Y.get_allocator());
                }
            }

            // Self-assignment.
            {
                Obj        mX(M1, K1, S1, &oa);
                const Obj& X = gg(&mX, R1.d_spec);
                const Obj  XX(X, &sa);

                bslma::TestAllocatorMonitor oam(&oa);

                Obj *mR = &(mX = MoveUtil::move(mX));
                ASSERTV(R1.d_line, &mX == mR);
                ASSERTV(R1.d_line, XX  == X);
                ASSERTV(R1.d_line, oam.isTotalSame());
            }
        }
      } break;
      case 11: {
        // --------------------------------------------------------------------
        // MOVE CONSTRUCTORS
        //
        // Concerns:
        // 1. The new object has the value the source had.
        //
        // 2. The plain move constructor uses the source's allocator,
        //    allocates no memory, and leaves the source having zero bits.
        //
        // 3. The extended move constructor uses the supplied allocator; if it
        //    is the source's allocator, no memory is allocated and the source
        //    is left having zero bits; otherwise the source is unchanged, and
        //    the constructor is exception neutral.
        //
        // 4. The source can be reused after the move.
        //
        // Plan:
        // 1. For each row of `DEFAULT_DATA`, move-construct with no
        //    allocator, with the same allocator, and with a different
        //    allocator (in the exception-test loop), verifying the values,
        //    allocators, and allocator use, then reuse the source.  (C-1..4)
        //
        // Testing:
        //   BloomFilter(MovableRef<BloomFilter> original);
        //   BloomFilter(MovableRef<BloomFilter> original, const A& a);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "MOVE CONSTRUCTORS" << endl
                          << "=================" << endl;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator za("other",   veryVeryVeryVerbose);

        for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
            const DefaultDataRow& ROW  = DEFAULT_DATA[ti];
            const int             LINE = ROW.d_line;

            Obj        mW(ROW.d_numBits, ROW.d_numHashes, ROW.d_seed, &sa);
            const Obj& W = gg(&mW, ROW.d_spec);

            for (char cfg = 'a'; cfg <= 'c'; ++cfg) {
                Obj        mX(ROW.d_numBits, ROW.d_numHashes, ROW.d_seed, &oa);
                const Obj& X = gg(&mX, ROW.d_spec);

                bslma::TestAllocatorMonitor oam(&oa);
                bslma::TestAllocatorMonitor zam(&za);

                switch (cfg) {
                  case 'a': {
                    const Obj Z(MoveUtil::move(mX));
                    ASSERTV(LINE, W == Z);
                    ASSERTV(LINE, Alloc(&oa) == Z.get_allocator());
                    ASSERTV(LINE, 0 == X.numBits());
                    ASSERTV(LINE, oam.isTotalSame());
                  } break;
                  case 'b': {
                    const Obj Z(MoveUtil::move(mX), &oa);
                    ASSERTV(LINE, W == Z);
                    ASSERTV(LINE, Alloc(&oa) == Z.get_allocator());
                    ASSERTV(LINE, 0 == X.numBits());
                    ASSERTV(LINE, oam.isTotalSame());
                  } break;
                  default: {
                    BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(za) {
                        if (veryVeryVerbose) {
                            T_ T_ Q(ExceptionTestBody)
                        }
                        const Obj Z(MoveUtil::move(mX), &za);
                        ASSERTV(LINE, W == Z);
                        ASSERTV(LINE, Alloc(&za) == Z.get_allocator());
                    } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
                    ASSERTV(LINE, W == X);
                    ASSERTV(LINE, oam.isTotalSame());
                    ASSERTV(LINE, 0 == za.numBytesInUse());
                  } break;
                }

                // Reuse the source.

                mX = W;
                ASSERTV(LINE, cfg, W == X);
                mX.insert(1);
                ASSERTV(LINE, cfg, X.mayContain(1));
            }
        }
      } break;
      case 10: {
        // --------------------------------------------------------------------
        // BDEX STREAMING
        //
        // Concerns:
        // 1. `maxSupportedBdexVersion` returns 1 for any version selector.
        //
        // 2. `bdexStreamOut` is a `const` method, and both methods return a
        //    reference to the stream.
        //
        // 3. For valid streams, streaming out and in are inverse operations,
        //    for both layouts, whatever the initial value of the target.
        //
        // 4. Streaming in from an invalid, empty, or truncated stream, or
        //    with an unsupported version, invalidates the stream and leaves
        //    the target unchanged; streaming out with an unsupported version
        //    invalidates the stream.
        //
        // 5. Corrupted data (a number of hash functions less than 1, a
        //    different layout, a bit set at or above the number of bits, and,
        //    for the blocked layout, a number of bits that is not a multiple
        //    of 512 or more than 512 hash functions) invalidate the stream
        //    and leave the target unchanged.
        //
        // 6. The memory allocated by `bdexStreamIn` is bounded by the size of
        //    the data present, even if the number of bits is huge.
        //
        // 7. The wire format is as documented.
        //
        // 8. `bdexStreamIn` is exception neutral and provides the strong
        //    guarantee, and all memory comes from the object allocator.
        //
        // 9. Filters having more words than one internal chunk (256 words)
        //    are streamed correctly.
        //
        // Plan:
        // 1. Call `maxSupportedBdexVersion` with several selectors.  (C-1)
        //
        // 2. For every pair of values made from `DEFAULT_DATA` (for each
        //    layout), stream the first out (through a `const` reference) and
        //    into a copy of the second, inside the
        //    `BSLMA_TESTALLOCATOR_EXCEPTION_TEST_*` and
        //    `BSLX_TESTINSTREAM_EXCEPTION_TEST_*` macros, verifying that the
        //    target is unchanged at the start of each attempt, and that the
        //    result equals the first value.  (C-2,3,8)
        //
        // 3. For each value, stream into a copy of another value from an
        //    invalid stream, an empty stream, every proper prefix of the
        //    data, and with versions 0, 2, and -1; stream out with those
        //    versions.  (C-4)
        //
        // 4. Write representations by hand (with `putFilter`), verify that a
        //    control representation is accepted, and that each corruption is
        //    rejected.  For a huge number of bits followed by 300 words,
        //    verify that the stream is invalidated and that the maximum
        //    memory in use is less than 8 KiB.  (C-5,6)
        //
        // 5. Stream a filter out with a `bslx::ByteOutStream` and compare the
        //    bytes with the documented format, built by hand.  (C-7)
        //
        // 6. Round-trip filters of 64 * 600 + 5 bits (both layouts).  (C-9)
        //
        // Testing:
        //   static int maxSupportedBdexVersion(int versionSelector);
        //   static size_t numWordsFor(uint64_t numBits);
        //   STREAM& bdexStreamIn(STREAM& stream, int version);
        //   STREAM& bdexStreamOut(STREAM& stream, int version) const;
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "BDEX STREAMING" << endl
                          << "==============" << endl;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);

        if (verbose) cout << "\tTesting `maxSupportedBdexVersion`." << endl;
        {
            ASSERT(1 == Obj::maxSupportedBdexVersion(0));
            ASSERT(1 == Obj::maxSupportedBdexVersion(k_VERSION_SELECTOR));
            ASSERT(1 == BObj::maxSupportedBdexVersion(0));
            ASSERT(1 == BObj::maxSupportedBdexVersion(k_VERSION_SELECTOR));
        }

        bsl::vector<Obj>  values(&sa);
        bsl::vector<BObj> blockedValues(&sa);
        makeValues(&values,        &sa);
        makeValues(&blockedValues, &sa);

        if (verbose) cout << "\tTesting round trips." << endl;
        {
            testBdexRoundTrips(values,        "standard");
            testBdexRoundTrips(blockedValues, "blocked");
        }

        if (verbose) cout << "\tTesting invalid streams." << endl;
        {
            testBdexInvalidStreams(values,        "standard");
            testBdexInvalidStreams(blockedValues, "blocked");
        }

        if (verbose) cout << "\tTesting corrupted data." << endl;
        {
            const Uint64 SEED = 0x0102030405060708ULL;

            bsl::vector<Uint64> words(&sa);
            words.push_back(0x8000000000000001ULL);
            words.push_back(0x1ULL);

            // Standard layout, 65 bits.

            const Uint64 M = 65;

            const struct {
                int    d_line;       // source line number
                Uint64 d_numBits;    // number of bits
                int    d_numHashes;  // number of hash functions
                int    d_layout;     // layout
                Uint64 d_lastWord;   // value of the last word
                bool   d_valid;      // `true` if the data are valid
            } DATA[] = {
                { L_, M,       3, 0, 0x1ULL, true  },
                { L_, M,       1, 0, 0x1ULL, true  },
                { L_, M,     600, 0, 0x1ULL, true  },
                { L_, M,       0, 0, 0x1ULL, false },
                { L_, M,      -1, 0, 0x1ULL, false },
                { L_, M,       3, 1, 0x1ULL, false },
                { L_, M,       3, 2, 0x1ULL, false },
                { L_, M,       3, 0, 0x2ULL, false },
                { L_, M,       3, 0, 0x8000000000000000ULL, false },
                { L_, M - 1,   3, 0, 0x1ULL, true  },  // 64 bits, 1 word
                { L_, M + 63,  3, 0, 0x1ULL, true  },
                { L_, M + 64,  3, 0, 0x1ULL, false },  // too few words
            };
            const int NUM_DATA = sizeof DATA / sizeof *DATA;

            for (int ti = 0; ti < NUM_DATA; ++ti) {
                const int    LINE  = DATA[ti].d_line;
                const Uint64 NB    = DATA[ti].d_numBits;
                const int    K     = DATA[ti].d_numHashes;
                const int    LAY   = DATA[ti].d_layout;
                const bool   VALID = DATA[ti].d_valid;

                bsl::vector<Uint64> w(words, &sa);
                if (64 == NB) {
                    w.pop_back();
                }
                else {
                    w.back() = DATA[ti].d_lastWord;
                }

                bslx::TestOutStream out(k_VERSION_SELECTOR, &sa);
                putFilter(&out, NB, K, LAY, SEED, w);

                Obj mX(10, 2, 7, &oa);  const Obj& X = gg(&mX, "AB");

                ASSERTV(LINE, VALID == streamsIn(&mX,
                                                 out.data(),
                                                 out.length()));
                if (VALID) {
                    ASSERTV(LINE, NB   == X.numBits());
                    ASSERTV(LINE, K    == X.numHashes());
                    ASSERTV(LINE, SEED == X.seed());
                    ASSERTV(LINE, X.isBitSet(0));
                    ASSERTV(LINE, X.isBitSet(63));
                    if (64 < NB) {
                        ASSERTV(LINE, X.isBitSet(64));
                    }
                    ASSERTV(LINE, (64 == NB ? 2u : 3u) == X.numBitsSet());
                }
            }

            // Blocked layout.

            const struct {
                int    d_line;       // source line number
                Uint64 d_numBits;    // number of bits
                int    d_numHashes;  // number of hash functions
                int    d_layout;     // layout
                bool   d_valid;      // `true` if the data are valid
            } BDATA[] = {
                { L_,  512,   3, 1, true  },
                { L_, 1024,   3, 1, true  },
                { L_,  512, 512, 1, true  },
                { L_,  512, 513, 1, false },
                { L_,  512,   0, 1, false },
                { L_,  512,   3, 0, false },
                { L_,  511,   3, 1, false },
                { L_,  513,   3, 1, false },
                { L_,    0,   3, 1, true  },
            };
            const int NUM_BDATA = sizeof BDATA / sizeof *BDATA;

            for (int ti = 0; ti < NUM_BDATA; ++ti) {
                const int    LINE  = BDATA[ti].d_line;
                const Uint64 NB    = BDATA[ti].d_numBits;
                const int    K     = BDATA[ti].d_numHashes;
                const int    LAY   = BDATA[ti].d_layout;
                const bool   VALID = BDATA[ti].d_valid;

                bsl::vector<Uint64> w(static_cast<bsl::size_t>((NB + 63) / 64),
                                      0x5ULL,
                                      &sa);

                bslx::TestOutStream out(k_VERSION_SELECTOR, &sa);
                putFilter(&out, NB, K, LAY, SEED, w);

                BObj mX(512, 2, 7, &oa);  const BObj& X = gg(&mX, "AB");

                ASSERTV(LINE, VALID == streamsIn(&mX,
                                                 out.data(),
                                                 out.length()));
                if (VALID) {
                    ASSERTV(LINE, NB     == X.numBits());
                    ASSERTV(LINE, K      == X.numHashes());
                    ASSERTV(LINE, SEED   == X.seed());
                    ASSERTV(LINE, NB / 32 == X.numBitsSet());
                }
            }

            // A standard filter streamed into a blocked one, and vice versa.

            {
                bslx::TestOutStream out(k_VERSION_SELECTOR, &sa);
                const Obj           X(512, 3, SEED, &sa);
                X.bdexStreamOut(out, 1);

                BObj mY(&oa);
                ASSERT(!streamsIn(&mY, out.data(), out.length()));
            }
            {
                bslx::TestOutStream out(k_VERSION_SELECTOR, &sa);
                const BObj          X(512, 3, SEED, &sa);
                X.bdexStreamOut(out, 1);

                Obj mY(&oa);
                ASSERT(!streamsIn(&mY, out.data(), out.length()));
            }

            // A huge number of bits: the memory allocated is bounded by the
            // data present.

            {
                const bsl::vector<Uint64> w(300, 0x1ULL, &sa);

                bslx::TestOutStream out(k_VERSION_SELECTOR, &sa);
                putFilter(&out, Uint64(1) << 62, 3, 0, SEED, w);

                bslma::TestAllocator ha("huge", veryVeryVeryVerbose);
                Obj                  mX(&ha);
                ASSERT(!streamsIn(&mX, out.data(), out.length()));
                ASSERTV(ha.numBytesMax(), ha.numBytesMax() < 8 * 1024);
                ASSERT(0 == mX.numBits());
            }
        }

        if (verbose) cout << "\tTesting the wire format." << endl;
        {
            const Uint64 SEED = 0x0102030405060708ULL;

            for (int layout = 0; layout < 2; ++layout) {
                bslx::ByteOutStream out(k_VERSION_SELECTOR, &sa);
                bsl::vector<Uint64> w(&sa);
                Uint64              numBits;

                if (0 == layout) {
                    Obj mX(65, 3, SEED, &sa);  const Obj& X = gg(&mX, "AB");
                    ASSERT(&out == &X.bdexStreamOut(out, 1));
                    w       = wordsOf(X, &sa);
                    numBits = 65;
                }
                else {
                    BObj mX(500, 3, SEED, &sa);  const BObj& X = gg(&mX, "AB");
                    ASSERT(&out == &X.bdexStreamOut(out, 1));
                    w       = wordsOf(X, &sa);
                    numBits = 512;
                }
                ASSERTV(layout, out);

                // Build the expected bytes: big-endian integers.

                bsl::vector<unsigned char> expected(&sa);
                for (int i = 7; i >= 0; --i) {
                    expected.push_back(
                              static_cast<unsigned char>(numBits >> (8 * i)));
                }
                const unsigned char K_BYTES[] = { 0, 0, 0, 3 };
                expected.insert(expected.end(), K_BYTES, K_BYTES + 4);
                expected.push_back(static_cast<unsigned char>(layout));
                for (int i = 7; i >= 0; --i) {
                    expected.push_back(
                                 static_cast<unsigned char>(SEED >> (8 * i)));
                }
                for (bsl::size_t j = 0; j < w.size(); ++j) {
                    for (int i = 7; i >= 0; --i) {
                        expected.push_back(
                                 static_cast<unsigned char>(w[j] >> (8 * i)));
                    }
                }

                ASSERTV(layout, out.length(), expected.size(),
                        expected.size() == out.length());
                ASSERTV(layout, expected.size() == out.length()
                     && 0 == bsl::memcmp(expected.data(),
                                         out.data(),
                                         expected.size()));

                // And back.

                bslx::ByteInStream in(out.data(), out.length());
                if (0 == layout) {
                    Obj mY(&oa);
                    mY.bdexStreamIn(in, 1);
                    ASSERT(in);
                    ASSERT(in.isEmpty());
                    ASSERT(numBits == mY.numBits());
                    ASSERT(w == wordsOf(mY, &sa));
                }
                else {
                    BObj mY(&oa);
                    mY.bdexStreamIn(in, 1);
                    ASSERT(in);
                    ASSERT(in.isEmpty());
                    ASSERT(numBits == mY.numBits());
                    ASSERT(w == wordsOf(mY, &sa));
                }
            }
        }

        if (verbose) cout << "\tTesting filters of several chunks." << endl;
        {
            const bsl::size_t M = 64 * 600 + 5;

            Obj  mX(M, 4, 99, &sa);
            BObj mB(M, 4, 99, &sa);
            for (int i = 0; i < 3000; ++i) {
                mX.insert(i);
                mB.insert(i);
            }

            bsl::vector<Obj>  big(&sa);
            bsl::vector<BObj> bigBlocked(&sa);
            big.push_back(mX);
            big.push_back(values[3]);
            bigBlocked.push_back(mB);
            bigBlocked.push_back(blockedValues[3]);

            testBdexRoundTrips(big,        "standard, large");
            testBdexRoundTrips(bigBlocked, "blocked, large");

            if (veryVerbose) {
                P_(mX.numBits()) P(mB.numBits())
            }
        }

        ASSERT(0 == oa.numBytesInUse());
      } break;
      case 9: {
        // --------------------------------------------------------------------
        // COPY-ASSIGNMENT OPERATOR
        //
        // Concerns:
        // 1. The target gets the value of the source, the source is
        //    unchanged, the target keeps its allocator, and a reference to the
        //    target is returned.
        //
        // 2. No memory is allocated if the source and target use the same
        //    number of words.
        //
        // 3. The operation provides the strong exception guarantee.
        //
        // 4. Self-assignment has no effect and does not allocate.
        //
        // Plan:
        // 1. For each pair of rows of `DEFAULT_DATA`, copy-assign within the
        //    exception-test loop, verifying that an exception leaves the
        //    target unchanged.  (C-1,3)
        //
        // 2. Verify the allocator use when the numbers of words are equal.
        //    (C-2)
        //
        // 3. Assign each object to itself.  (C-4)
        //
        // Testing:
        //   BloomFilter& operator=(const BloomFilter& rhs);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "COPY-ASSIGNMENT OPERATOR" << endl
                          << "========================" << endl;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator za("other",   veryVeryVeryVerbose);

        for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
            const DefaultDataRow& R1 = DEFAULT_DATA[ti];
            const bsl::size_t     M1 = R1.d_numBits;
            const int             K1 = R1.d_numHashes;
            const Uint64          S1 = R1.d_seed;


            for (int tj = 0; tj < DEFAULT_NUM_DATA; ++tj) {
                const DefaultDataRow& R2 = DEFAULT_DATA[tj];
                const bsl::size_t     M2 = R2.d_numBits;
                const int             K2 = R2.d_numHashes;
                const Uint64          S2 = R2.d_seed;


                Obj        mX(M1, K1, S1, &oa);
                const Obj& X = gg(&mX, R1.d_spec);
                const Obj  XX(X, &sa);

                Obj        mY(M2, K2, S2, &za);
                const Obj& Y = gg(&mY, R2.d_spec);
                const Obj  YY(Y, &sa);

                const bool sameWords = (R1.d_numBits + 63) / 64
                                    == (R2.d_numBits + 63) / 64;

                bslma::TestAllocatorMonitor oam(&oa);

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    if (veryVeryVerbose) { T_ T_ Q(ExceptionTestBody) }

                    ASSERTV(R1.d_line, R2.d_line, XX == X);

                    Obj *mR = &(mX = Y);
                    ASSERTV(R1.d_line, R2.d_line, &mX == mR);
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                ASSERTV(R1.d_line, R2.d_line, YY == X);
                ASSERTV(R1.d_line, R2.d_line, YY == Y);
                ASSERTV(R1.d_line, R2.d_line, Alloc(&oa) == X.get_allocator());
                ASSERTV(R1.d_line, R2.d_line, Alloc(&za) == Y.get_allocator());
                if (sameWords) {
                    ASSERTV(R1.d_line, R2.d_line, oam.isTotalSame());
                }
            }

            // Self-assignment.
            {
                Obj        mX(M1, K1, S1, &oa);
                const Obj& X = gg(&mX, R1.d_spec);
                const Obj  XX(X, &sa);

                bslma::TestAllocatorMonitor oam(&oa);

                Obj *mR = &(mX = X);
                ASSERTV(R1.d_line, &mX == mR);
                ASSERTV(R1.d_line, XX  == X);
                ASSERTV(R1.d_line, oam.isTotalSame());
            }
        }
      } break;
      case 8: {
        // --------------------------------------------------------------------
        // SWAP MEMBER AND FREE FUNCTIONS
        //
        // Concerns:
        // 1. Both functions exchange the values of two objects having the same
        //    allocator without allocating memory, and each object keeps its
        //    allocator.
        //
        // 2. Swapping an object with itself has no effect (aliasing).
        //
        // 3. The free function exchanges the values of objects having
        //    different allocators, keeping the allocators, and is exception
        //    neutral, leaving both objects unchanged if an exception is
        //    thrown.
        //
        // 4. The free function is found by ADL.
        //
        // 5. QoI: The member function asserts that the allocators are the
        //    same.
        //
        // Plan:
        // 1. For each pair of rows of `DEFAULT_DATA`, swap with the member
        //    and with the (unqualified) free function, using the same
        //    allocator; then with different allocators within the
        //    exception-test loop.  (C-1,3,4)
        //
        // 2. Swap each object with itself.  (C-2)
        //
        // 3. Use `ASSERT_FAIL` for the member function with different
        //    allocators.  (C-5)
        //
        // Testing:
        //   void swap(BloomFilter& other);
        //   void swap(BloomFilter& a, BloomFilter& b);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "SWAP MEMBER AND FREE FUNCTIONS" << endl
                          << "==============================" << endl;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator za("other",   veryVeryVeryVerbose);

        for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
            const DefaultDataRow& R1 = DEFAULT_DATA[ti];
            const bsl::size_t     M1 = R1.d_numBits;
            const int             K1 = R1.d_numHashes;
            const Uint64          S1 = R1.d_seed;


            Obj        mW(M1, K1, S1, &sa);
            const Obj& W = gg(&mW, R1.d_spec);

            // Aliasing.
            {
                Obj        mX(M1, K1, S1, &oa);
                const Obj& X = gg(&mX, R1.d_spec);

                bslma::TestAllocatorMonitor oam(&oa);

                mX.swap(mX);
                ASSERTV(R1.d_line, W == X);
                swap(mX, mX);
                ASSERTV(R1.d_line, W == X);
                ASSERTV(R1.d_line, oam.isTotalSame());
            }

            for (int tj = 0; tj < DEFAULT_NUM_DATA; ++tj) {
                const DefaultDataRow& R2 = DEFAULT_DATA[tj];
                const bsl::size_t     M2 = R2.d_numBits;
                const int             K2 = R2.d_numHashes;
                const Uint64          S2 = R2.d_seed;


                Obj        mV(M2, K2, S2, &sa);
                const Obj& V = gg(&mV, R2.d_spec);

                // Same allocator.
                {
                    Obj        mX(M1, K1, S1, &oa);
                    const Obj& X = gg(&mX, R1.d_spec);
                    Obj        mY(M2, K2, S2, &oa);
                    const Obj& Y = gg(&mY, R2.d_spec);

                    bslma::TestAllocatorMonitor oam(&oa);

                    mX.swap(mY);
                    ASSERTV(R1.d_line, R2.d_line, V == X);
                    ASSERTV(R1.d_line, R2.d_line, W == Y);

                    swap(mX, mY);
                    ASSERTV(R1.d_line, R2.d_line, W == X);
                    ASSERTV(R1.d_line, R2.d_line, V == Y);

                    ASSERTV(R1.d_line, R2.d_line, Alloc(&oa) ==
                                                         X.get_allocator());
                    ASSERTV(R1.d_line, R2.d_line, Alloc(&oa) ==
                                                         Y.get_allocator());
                    ASSERTV(R1.d_line, R2.d_line, oam.isTotalSame());
                }

                // Different allocators.
                {
                    Obj        mX(M1, K1, S1, &oa);
                    const Obj& X = gg(&mX, R1.d_spec);
                    Obj        mY(M2, K2, S2, &za);
                    const Obj& Y = gg(&mY, R2.d_spec);

                    BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                        if (veryVeryVerbose) {
                            T_ T_ Q(ExceptionTestBody)
                        }
                        ASSERTV(R1.d_line, R2.d_line, W == X);
                        ASSERTV(R1.d_line, R2.d_line, V == Y);

                        swap(mX, mY);
                    } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                    ASSERTV(R1.d_line, R2.d_line, V == X);
                    ASSERTV(R1.d_line, R2.d_line, W == Y);
                    ASSERTV(R1.d_line, R2.d_line, Alloc(&oa) ==
                                                         X.get_allocator());
                    ASSERTV(R1.d_line, R2.d_line, Alloc(&za) ==
                                                         Y.get_allocator());
                }
            }
        }

        if (verbose) cout << "\tNegative Testing." << endl;
        {
            bsls::AssertTestHandlerGuard hG;

            Obj        mA(10, 1, &oa);
            Obj        mB(10, 1, &oa);
            Obj        mZ(10, 1, &za);

            ASSERT_PASS(mA.swap(mB));
            ASSERT_FAIL(mA.swap(mZ));
        }
      } break;
      case 7: {
        // --------------------------------------------------------------------
        // COPY CONSTRUCTOR
        //
        // Concerns:
        // 1. The new object has the value of the source, which is unchanged.
        //
        // 2. The new object uses the supplied allocator, or the default
        //    allocator if none is supplied, and the source's allocator is not
        //    used.
        //
        // 3. The constructor is exception neutral.
        //
        // Plan:
        // 1. For each row of `DEFAULT_DATA`, copy-construct with no
        //    allocator, a default-constructed allocator, and an explicit
        //    allocator, within the exception-test loop, with a test allocator
        //    installed as the default.  (C-1..3)
        //
        // Testing:
        //   BloomFilter(const BloomFilter& original, const A& a = {});
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "COPY CONSTRUCTOR" << endl
                          << "================" << endl;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        bslma::TestAllocator xa("source",  veryVeryVeryVerbose);

        for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
            const DefaultDataRow& ROW  = DEFAULT_DATA[ti];
            const int             LINE = ROW.d_line;

            Obj        mW(ROW.d_numBits, ROW.d_numHashes, ROW.d_seed, &sa);
            const Obj& W = gg(&mW, ROW.d_spec);

            Obj        mX(ROW.d_numBits, ROW.d_numHashes, ROW.d_seed, &xa);
            const Obj& X = gg(&mX, ROW.d_spec);

            for (char cfg = 'a'; cfg <= 'c'; ++cfg) {
                bslma::TestAllocator         da("default",
                                                veryVeryVeryVerbose);
                bslma::TestAllocator         oa("object",
                                                veryVeryVeryVerbose);
                bslma::DefaultAllocatorGuard dag(&da);

                bslma::TestAllocator&       ta = 'c' == cfg ? oa : da;
                bslma::TestAllocatorMonitor xam(&xa);

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(ta) {
                    if (veryVeryVerbose) { T_ T_ Q(ExceptionTestBody) }

                    Obj *objPtr = 0;
                    switch (cfg) {
                      case 'a': {
                        objPtr = new (sa) Obj(X);
                      } break;
                      case 'b': {
                        objPtr = new (sa) Obj(X, Alloc());
                      } break;
                      default: {
                        objPtr = new (sa) Obj(X, &oa);
                      } break;
                    }
                    const Obj& Z = *objPtr;

                    ASSERTV(LINE, cfg, W == Z);
                    ASSERTV(LINE, cfg, W == X);
                    ASSERTV(LINE, cfg, Alloc(&ta) == Z.get_allocator());
                    ASSERTV(LINE, cfg,
                            (0 < ROW.d_numBits) == (0 < ta.numBlocksInUse()));

                    sa.deleteObject(objPtr);
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                ASSERTV(LINE, cfg, xam.isTotalSame());
                ASSERTV(LINE, cfg, 0 == da.numBytesInUse());
                ASSERTV(LINE, cfg, 0 == oa.numBytesInUse());
                if ('c' == cfg) {
                    ASSERTV(LINE, 0 == da.numBlocksTotal());
                }
            }
        }
      } break;
      case 6: {
        // --------------------------------------------------------------------
        // EQUALITY OPERATORS
        //
        // Concerns:
        // 1. Two objects compare equal if and only if they have the same
        //    number of bits, number of hash functions, seed, and bits.
        //
        // 2. The allocator is not salient, and the order in which keys were
        //    inserted (and repeated insertions) do not matter.
        //
        // 3. `operator!=` is the negation of `operator==`; both are
        //    symmetric, reflexive (for `==`), and take `const` arguments.
        //
        // 4. Neither operator allocates memory.
        //
        // Plan:
        // 1. Verify that the rows of `DEFAULT_DATA` have distinct values,
        //    using the (tested) basic accessors.  (C-1)
        //
        // 2. For each pair of rows, compare objects created with different
        //    allocators, expecting equality only for the same row; also
        //    compare an object built from the reversed and repeated
        //    specification.  (C-1..4)
        //
        // Testing:
        //   bool operator==(const BloomFilter& lhs, const BloomFilter& rhs);
        //   bool operator!=(const BloomFilter& lhs, const BloomFilter& rhs);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "EQUALITY OPERATORS" << endl
                          << "==================" << endl;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator za("other",   veryVeryVeryVerbose);

        for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
            const DefaultDataRow& R1 = DEFAULT_DATA[ti];
            const bsl::size_t     M1 = R1.d_numBits;
            const int             K1 = R1.d_numHashes;
            const Uint64          S1 = R1.d_seed;


            Obj        mX(M1, K1, S1, &oa);
            const Obj& X = gg(&mX, R1.d_spec);

            // Reversed, repeated specification.

            bsl::string reversed(R1.d_spec, &sa);
            reversed.append(R1.d_spec);
            for (bsl::size_t i = 0; i < reversed.size() / 2; ++i) {
                const char c = reversed[i];
                reversed[i] = reversed[reversed.size() - 1 - i];
                reversed[reversed.size() - 1 - i] = c;
            }
            Obj        mR(M1, K1, S1, &za);
            const Obj& R = gg(&mR, reversed.c_str());

            bslma::TestAllocatorMonitor oam(&oa);
            bslma::TestAllocatorMonitor zam(&za);

            ASSERTV(R1.d_line,   X == X);
            ASSERTV(R1.d_line, !(X != X));
            ASSERTV(R1.d_line,   X == R);
            ASSERTV(R1.d_line,   R == X);
            ASSERTV(R1.d_line, !(X != R));

            for (int tj = 0; tj < DEFAULT_NUM_DATA; ++tj) {
                const DefaultDataRow& R2 = DEFAULT_DATA[tj];
                const bsl::size_t     M2 = R2.d_numBits;
                const int             K2 = R2.d_numHashes;
                const Uint64          S2 = R2.d_seed;


                Obj        mY(M2, K2, S2, &sa);
                const Obj& Y = gg(&mY, R2.d_spec);

                // The rows have distinct values.

                bool sameValue = X.numBits()   == Y.numBits()
                              && X.numHashes() == Y.numHashes()
                              && X.seed()      == Y.seed();
                for (bsl::size_t i = 0; sameValue && i < X.numBits(); ++i) {
                    sameValue = X.isBitSet(i) == Y.isBitSet(i);
                }
                ASSERTV(R1.d_line, R2.d_line, (ti == tj) == sameValue);

                const bool EXP = ti == tj;

                ASSERTV(R1.d_line, R2.d_line,  EXP == (X == Y));
                ASSERTV(R1.d_line, R2.d_line,  EXP == (Y == X));
                ASSERTV(R1.d_line, R2.d_line, !EXP == (X != Y));
                ASSERTV(R1.d_line, R2.d_line, !EXP == (Y != X));
            }

            ASSERTV(R1.d_line, oam.isTotalSame());
            ASSERTV(R1.d_line, zam.isTotalSame());
        }
      } break;
      case 5: {
        // --------------------------------------------------------------------
        // PRINT AND OUTPUT OPERATOR
        //
        // Concerns:
        // 1. `print` writes the number of bits, number of hash functions,
        //    seed, and number of bits set, honoring `level` and
        //    `spacesPerLevel`, and returns the stream.
        //
        // 2. `operator<<` writes the single-line format and returns the
        //    stream.
        //
        // 3. Nothing is written to a bad stream.
        //
        // 4. Neither function allocates memory.
        //
        // Plan:
        // 1. Use a table of objects and formatting parameters, comparing the
        //    output with the expected text.  Install a test allocator as the
        //    default (`ostringstream::str` uses it), and verify that it is
        //    not used by the functions under test.  (C-1,2,4)
        //
        // 2. Print to a stream in a bad state.  (C-3)
        //
        // Testing:
        //   ostream& print(ostream& stream, int level = 0, int sPL = 4) const;
        //   ostream& operator<<(ostream& stream, const BloomFilter& filter);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "PRINT AND OUTPUT OPERATOR" << endl
                          << "=========================" << endl;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator da("default", veryVeryVeryVerbose);

        bslma::DefaultAllocatorGuard dag(&da);

        static const struct {
            int          d_line;       // source line number
            bsl::size_t  d_numBits;    // number of bits
            int          d_numHashes;  // number of hash functions
            Uint64       d_seed;       // seed
            const char  *d_spec;       // keys inserted
            int          d_level;      // `level` (-9 for `operator<<`)
            int          d_spl;        // `spacesPerLevel`
            const char  *d_expected;   // expected output
        } DATA[] = {
            { L_,  0, 1, 0, "",    0,  4,
              "[\n    numBits = 0\n    numHashes = 1\n    seed = 0\n"
              "    numBitsSet = 0\n]\n"                                    },
            { L_, 64, 3, 9, "A",   1,  2,
              "  [\n    numBits = 64\n    numHashes = 3\n    seed = 9\n"
              "    numBitsSet = 3\n  ]\n"                                  },
            { L_, 64, 3, 9, "A",  -1,  2,
              "[\n    numBits = 64\n    numHashes = 3\n    seed = 9\n"
              "    numBitsSet = 3\n  ]\n"                                  },
            { L_, 64, 3, 9, "A",   0, -1,
              "[ numBits = 64 numHashes = 3 seed = 9 numBitsSet = 3 ]"     },
            { L_, 64, 3, 9, "A",   2, -2,
              "    [ numBits = 64 numHashes = 3 seed = 9 numBitsSet = 3 ]" },
            { L_, 64, 3, 9, "A",  -9, -9,
              "[ numBits = 64 numHashes = 3 seed = 9 numBitsSet = 3 ]"     },
            { L_, 200, 1, 0xffffffffffffffffULL, "", -9, -9,
              "[ numBits = 200 numHashes = 1 seed = 18446744073709551615 "
              "numBitsSet = 0 ]"                                           },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int LINE = DATA[ti].d_line;
            const int L    = DATA[ti].d_level;
            const int SPL  = DATA[ti].d_spl;

            Obj        mX(DATA[ti].d_numBits,
                   DATA[ti].d_numHashes,
                   DATA[ti].d_seed,
                   &oa);
            const Obj& X = gg(&mX, DATA[ti].d_spec);

            bsl::ostringstream os(&sa);

            bslma::TestAllocatorMonitor oam(&oa);
            bslma::TestAllocatorMonitor dam(&da);

            bsl::ostream *rc;
            if (-9 == L) {
                rc = &(os << X);
            }
            else {
                rc = &X.print(os, L, SPL);
            }
            ASSERTV(LINE, &os == rc);
            ASSERTV(LINE, dam.isTotalSame());
            ASSERTV(LINE, os.str(), DATA[ti].d_expected,
                    DATA[ti].d_expected == os.str());
            ASSERTV(LINE, oam.isTotalSame());
        }

        if (verbose) cout << "\tBad stream." << endl;
        {
            const Obj X(64, 3, &oa);

            bsl::ostringstream os(&sa);
            os.setstate(bsl::ios::badbit);
            ASSERT(&os == &X.print(os));
            ASSERT(&os == &(os << X));
            ASSERT(os.str().empty());
        }
      } break;
      case 4: {
        // --------------------------------------------------------------------
        // BASIC ACCESSORS
        //
        // Concerns:
        // 1. `numBits`, `numHashes`, `seed`, `isBitSet`, and `get_allocator`
        //    return the corresponding attribute of the object.
        //
        // 2. Each accessor is `const` and does not allocate memory.
        //
        // 3. QoI: Asserted precondition violations (`numBits() <= index` for
        //    `isBitSet`) are detected when enabled.
        //
        // Plan:
        // 1. For each row of `DEFAULT_DATA`, create an object with the
        //    primary manipulators and verify each accessor, through a `const`
        //    reference, against the row and the expected bits.  (C-1,2)
        //
        // 2. Use `ASSERT_SAFE_FAIL`/`ASSERT_SAFE_PASS` for `isBitSet` at and
        //    below the boundary.  (C-3)
        //
        // Testing:
        //   bool isBitSet(size_t index) const;
        //   size_t numBits() const;
        //   int numHashes() const;
        //   uint64_t seed() const;
        //   allocator_type get_allocator() const;
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "BASIC ACCESSORS" << endl
                          << "===============" << endl;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);

        for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
            const DefaultDataRow& ROW  = DEFAULT_DATA[ti];
            const int             LINE = ROW.d_line;

            bsl::vector<char> bits(&sa);
            expectedBits(&bits, ROW);

            Obj        mX(ROW.d_numBits, ROW.d_numHashes, ROW.d_seed, &oa);
            const Obj& X = gg(&mX, ROW.d_spec);

            bslma::TestAllocatorMonitor oam(&oa);

            ASSERTV(LINE, ROW.d_numBits   == X.numBits());
            ASSERTV(LINE, ROW.d_numHashes == X.numHashes());
            ASSERTV(LINE, ROW.d_seed      == X.seed());
            ASSERTV(LINE, Alloc(&oa)      == X.get_allocator());
            for (bsl::size_t i = 0; i < ROW.d_numBits; ++i) {
                ASSERTV(LINE, i, (0 != bits[i]) == X.isBitSet(i));
            }
            ASSERTV(LINE, oam.isTotalSame());
        }

        if (verbose) cout << "\tNegative Testing." << endl;
        {
            bsls::AssertTestHandlerGuard hG;

            const Obj X(65, 2, &oa);
            const Obj Z(&oa);

            ASSERT_SAFE_PASS(X.isBitSet(0));
            ASSERT_SAFE_PASS(X.isBitSet(64));
            ASSERT_SAFE_FAIL(X.isBitSet(65));
            ASSERT_SAFE_FAIL(Z.isBitSet(0));
        }
      } break;
      case 3: {
        // --------------------------------------------------------------------
        // GENERATOR FUNCTIONS 'gg' AND 'ggg'
        //
        // Concerns:
        // 1. Valid specifications insert the keys they describe, and `gg`
        //    returns a reference to its argument.
        //
        // 2. `ggg` returns the index of the first invalid character, or -1.
        //
        // Plan:
        // 1. For each row of `DEFAULT_DATA`, verify that `gg` produces the
        //    expected bits and returns its argument.  (C-1)
        //
        // 2. Verify `ggg` on a table of invalid specifications.  (C-2)
        //
        // Testing:
        //   BloomFilter& gg(BloomFilter *object, const char *spec);
        //   int ggg(BloomFilter *object, const char *spec, bool verbose);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "GENERATOR FUNCTIONS 'gg' AND 'ggg'" << endl
                          << "==================================" << endl;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);

        for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
            const DefaultDataRow& ROW  = DEFAULT_DATA[ti];
            const int             LINE = ROW.d_line;

            bsl::vector<char> bits(&sa);
            expectedBits(&bits, ROW);

            Obj        mX(ROW.d_numBits, ROW.d_numHashes, ROW.d_seed, &oa);
            const Obj& X = gg(&mX, ROW.d_spec);

            ASSERTV(LINE, &mX == &X);
            ASSERTV(LINE, hasBits(X, bits));
        }

        static const struct {
            int         d_line;   // source line number
            const char *d_spec;   // specification
            int         d_index;  // expected result of `ggg`
        } DATA[] = {
            { L_, "",       -1 },
            { L_, "A",      -1 },
            { L_, "AZ",     -1 },
            { L_, "a",       0 },
            { L_, "A@",      1 },
            { L_, "AB[",     2 },
            { L_, "ABC ",    3 },
            { L_, "0",       0 },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            Obj        mX(64, 2, &oa);
            ASSERTV(DATA[ti].d_line,
                    DATA[ti].d_index == ggg(&mX, DATA[ti].d_spec, false));
        }
      } break;
      case 2: {
        // --------------------------------------------------------------------
        // CONSTRUCTORS, PRIMARY MANIPULATORS, AND DESTRUCTOR
        //
        // Concerns:
        // 1. The default constructor and the constructor taking only an
        //    allocator create a filter having zero bits, one hash function,
        //    and a seed of 0, and allocate no memory.
        //
        // 2. The value constructors create an empty filter having the
        //    specified number of bits, number of hash functions, and seed (0
        //    if not specified).
        //
        // 3. The object allocator is the specified allocator, or the default
        //    allocator if none (or a default-constructed one) is specified;
        //    all memory (one block, unless there are zero bits) comes from
        //    the object allocator, and the destructor releases it.
        //
        // 4. The value constructors are exception neutral.
        //
        // 5. `insert` sets exactly the bits of the key (computed
        //    independently), returns `true` if and only if at least one of
        //    them was not set, and does not allocate memory.
        //
        // 6. `insert` into a filter having zero bits has no effect and
        //    returns `false`.
        //
        // 7. QoI: Asserted precondition violations (`numHashes <= 0`) are
        //    detected when enabled.
        //
        // Plan:
        // 1. Default-construct objects, with a test allocator installed as the
        //    default, and verify the attributes and allocator use.  (C-1,3)
        //
        // 2. For each row of `DEFAULT_DATA` and each way of passing the
        //    allocator, create an object with each value constructor within
        //    the exception-test loop, and verify the attributes and allocator
        //    use; then insert the keys of the row, verifying the bits after
        //    each insertion and the return value of `insert`.  (C-2..6)
        //
        // 3. Use `ASSERT_FAIL`/`ASSERT_PASS` for `numHashes` values 0, -1,
        //    and 1.  (C-7)
        //
        // Testing:
        //   BloomFilter();
        //   explicit BloomFilter(const allocator_type& allocator);
        //   BloomFilter(size_t numBits, int numHashes, const A& a = {});
        //   BloomFilter(size_t, int, uint64_t seed, const A& a = {});
        //   ~BloomFilter();
        //   bool insert(const KEY& key);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                     << "CONSTRUCTORS, PRIMARY MANIPULATORS, AND DESTRUCTOR"
                     << endl
                     << "=================================================="
                     << endl;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        if (verbose) cout << "\tDefault constructors." << endl;
        {
            bslma::TestAllocator         da("default", veryVeryVeryVerbose);
            bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
            bslma::DefaultAllocatorGuard dag(&da);

            const Obj X;
            const Obj Y(&oa);
            const Obj Z((Alloc()));

            ASSERT(0          == X.numBits());
            ASSERT(1          == X.numHashes());
            ASSERT(0          == X.seed());
            ASSERT(Alloc(&da) == X.get_allocator());
            ASSERT(0          == Y.numBits());
            ASSERT(1          == Y.numHashes());
            ASSERT(0          == Y.seed());
            ASSERT(Alloc(&oa) == Y.get_allocator());
            ASSERT(Alloc(&da) == Z.get_allocator());
            ASSERT(X.mayContain(0));

            ASSERT(0 == da.numBlocksTotal());
            ASSERT(0 == oa.numBlocksTotal());
        }

        if (verbose) cout << "\tValue constructors and 'insert'." << endl;

        for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
            const DefaultDataRow& ROW  = DEFAULT_DATA[ti];
            const int             LINE = ROW.d_line;
            const bsl::size_t     M    = ROW.d_numBits;
            const int             K    = ROW.d_numHashes;
            const Uint64          SEED = ROW.d_seed;

            for (char cfg = 'a'; cfg <= 'f'; ++cfg) {
                // Configurations 'a'..'c' use the constructor without a seed
                // (with a seed of 0), and 'd'..'f' the one with a seed.  'a'
                // and 'd' omit the allocator, 'b' and 'e' pass a
                // default-constructed allocator, and 'c' and 'f' pass an
                // object allocator.

                const bool   withSeed = 'd' <= cfg;
                const Uint64 S        = withSeed ? SEED : 0;

                bslma::TestAllocator         da("default",
                                                veryVeryVeryVerbose);
                bslma::TestAllocator         oa("object",
                                                veryVeryVeryVerbose);
                bslma::DefaultAllocatorGuard dag(&da);

                bslma::TestAllocator& ta = 'c' == cfg || 'f' == cfg ? oa : da;
                bslma::TestAllocator& na = 'c' == cfg || 'f' == cfg ? da : oa;

                Obj *objPtr = 0;

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(ta) {
                    if (veryVeryVerbose) { T_ T_ Q(ExceptionTestBody) }

                    switch (cfg) {
                      case 'a': {
                        objPtr = new (sa) Obj(M, K);
                      } break;
                      case 'b': {
                        objPtr = new (sa) Obj(M, K, Alloc());
                      } break;
                      case 'c': {
                        objPtr = new (sa) Obj(M, K, &oa);
                      } break;
                      case 'd': {
                        objPtr = new (sa) Obj(M, K, SEED);
                      } break;
                      case 'e': {
                        objPtr = new (sa) Obj(M, K, SEED, Alloc());
                      } break;
                      default: {
                        objPtr = new (sa) Obj(M, K, SEED, &oa);
                      } break;
                    }
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                Obj&       mX = *objPtr;
                const Obj& X  = mX;

                ASSERTV(LINE, cfg, M          == X.numBits());
                ASSERTV(LINE, cfg, K          == X.numHashes());
                ASSERTV(LINE, cfg, S          == X.seed());
                ASSERTV(LINE, cfg, Alloc(&ta) == X.get_allocator());
                ASSERTV(LINE, cfg, (0 < M ? 1 : 0) == ta.numBlocksInUse());
                ASSERTV(LINE, cfg, 0 == na.numBlocksTotal());

                bsl::vector<char> bits(M, 0, &sa);
                ASSERTV(LINE, cfg, hasBits(X, bits));

                bslma::TestAllocatorMonitor tam(&ta);

                for (const char *s = ROW.d_spec; *s; ++s) {
                    const int key = *s;

                    bsl::vector<char> before(bits, &sa);
                    if (0 < M) {
                        markBits<bslh::DefaultSeededHashAlgorithm>(&bits,
                                                                   key,
                                                                   M,
                                                                   K,
                                                                   S);
                    }
                    const bool EXP = before != bits;

                    ASSERTV(LINE, cfg, key, EXP == mX.insert(key));
                    ASSERTV(LINE, cfg, key, hasBits(X, bits));

                    // A repeated insertion sets no new bit.

                    ASSERTV(LINE, cfg, key, false == mX.insert(key));
                    ASSERTV(LINE, cfg, key, hasBits(X, bits));
                }
                if (0 < M && *ROW.d_spec) {
                    ASSERTV(LINE, cfg, bits != bsl::vector<char>(M, 0, &sa));
                }
                ASSERTV(LINE, cfg, tam.isTotalSame());

                sa.deleteObject(objPtr);

                ASSERTV(LINE, cfg, 0 == ta.numBlocksInUse());
                ASSERTV(LINE, cfg, 0 == na.numBlocksTotal());
            }
        }

        if (verbose) cout << "\tNegative Testing." << endl;
        {
            bsls::AssertTestHandlerGuard hG;

            bslma::TestAllocator oa("object", veryVeryVeryVerbose);

            ASSERT_PASS(Obj(10, 1, &oa));
            ASSERT_FAIL(Obj(10, 0, &oa));
            ASSERT_FAIL(Obj(10, -1, &oa));
            ASSERT_PASS(Obj(10, 1, 5, &oa));
            ASSERT_FAIL(Obj(10, 0, 5, &oa));
            ASSERT_FAIL(Obj(0, 0, 5, &oa));
        }
      } break;
      case 1: {
        // --------------------------------------------------------------------
        // BREATHING TEST
        //   This case exercises (but does not fully test) basic functionality.
        //
        // Concerns:
        // 1. The class is sufficiently functional to enable comprehensive
        //    testing in subsequent test cases.
        //
        // Plan:
        // 1. Create filters, insert and query keys, copy, compare, combine,
        //    clear, and swap them.  (C-1)
        //
        // Testing:
        //   BREATHING TEST
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "BREATHING TEST" << endl
                          << "==============" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        Obj        mX(1000, 5, &oa);  const Obj& X = mX;
        ASSERT(1000 == X.numBits());
        ASSERT(5    == X.numHashes());
        ASSERT(0    == X.seed());
        ASSERT(0    == X.numBitsSet());
        ASSERT(!X.mayContain(1));

        ASSERT(true  == mX.insert(1));
        ASSERT(false == mX.insert(1));
        ASSERT(X.mayContain(1));
        ASSERT(0 < X.numBitsSet() && X.numBitsSet() <= 5);

        for (int i = 2; i <= 50; ++i) {
            mX.insert(i);
        }
        for (int i = 1; i <= 50; ++i) {
            ASSERTV(i, X.mayContain(i));
        }

        Obj        mY(X, &oa);  const Obj& Y = mY;
        ASSERT(X == Y);
        mY.insert(1000);
        ASSERT(X != Y);
        mX |= Y;
        ASSERT(X == Y);

        mY.clear();
        ASSERT(0 == Y.numBitsSet());
        ASSERT(X != Y);
        mX.swap(mY);
        ASSERT(0 == X.numBitsSet());
        ASSERT(Y.mayContain(1000));

        if (veryVerbose) { P(Y) }
      } break;
      case -1: {
        // --------------------------------------------------------------------
        // PERFORMANCE TEST
        //   Compare `bdlsk::BloomFilter` against exact sets.
        //
        // Concerns:
        // 1. Report the insertion time, the query time for present and
        //    absent keys, the memory per key, and the measured false-positive
        //    rate of `bdlsk::BloomFilter` sized for target rates of 10%, 1%,
        //    and 0.1%, and the insertion time, query times, and memory per
        //    key of `bdlc::FlatHashSet` and `bsl::unordered_set`, for
        //    `Uint64` and `bsl::string` keys.
        //
        // Plan:
        // 1. For each key type and number of keys (10000, and up to the
        //    optionally specified second argument, 1000000 by default),
        //    insert the same keys into each container, query them (in a
        //    different order) and as many absent keys, and print the
        //    results.  (C-1)
        //
        // Testing:
        //   PERFORMANCE TEST: comparison with exact sets
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "PERFORMANCE TEST" << endl
                          << "================" << endl;

        bslma::NewDeleteAllocator    nda;
        bslma::DefaultAllocatorGuard dag(&nda);

        const Uint64 MAX = argc > 2 ? bsl::atoi(argv[2]) : 10000000;

        bsl::printf("times in ns per operation; bytes/key = memory in use / "
                    "number of keys\n");
        for (Uint64 n = 10000; n <= MAX; n *= 10) {
            if (100000 == n) {
                continue;
            }
            benchmark<Uint64>("uint64", n, n <= 1000000);
            if (n <= 1000000) {
                benchmark<bsl::string>("string", n, true);
            }
        }
      } break;
      default: {
        cerr << "WARNING: CASE `" << test << "' NOT FOUND." << endl;
        testStatus = -1;
      }
    }

    // CONCERN: In no case does memory come from the global allocator.

    LOOP_ASSERT(globalAllocator.numBlocksTotal(),
                0 == globalAllocator.numBlocksTotal());

    // CONCERN: In no case does memory come from the default allocator.

    LOOP_ASSERT(defaultAllocator.numBlocksTotal(),
                0 == defaultAllocator.numBlocksTotal());

    if (testStatus > 0) {
        cerr << "Error, non-zero test status = " << testStatus << "." << endl;
    }
    return testStatus;
}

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
