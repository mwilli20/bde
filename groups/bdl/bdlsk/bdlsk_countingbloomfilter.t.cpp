// bdlsk_countingbloomfilter.t.cpp                                    -*-C++-*-
#include <bdlsk_countingbloomfilter.h>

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
#include <bslmf_nestedtraitdeclaration.h>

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
// template, `bdlsk::CountingBloomFilter`, whose salient attributes are its
// number of counters, number of hash functions, seed, and the values of its
// counters (the counter width, `BITS`, is part of the type).  Most cases use
// the default width of 4 bits; the cases for removal, saturation, and BDEX
// streaming also run over several other widths.  The counter positions of a
// key are computed independently in the test driver (with
// `bdlsk::SeededHasher` and `bdlsk::HashUtil`, which are tested in their own
// components), and an independent model of the counters (`Model`) is used to
// verify the effect of `insert` and `erase` exactly, including saturation.
// The standard value-semantic test sequence is followed; the remaining cases
// verify the queries, removal, saturation, the estimators, and (using fixed
// seeds, so that the results are deterministic) that the false-positive rate
// agrees with theory.
//
// Primary Manipulators:
//  - `CountingBloomFilter(size_t, int, uint64_t, const A&)`
//  - `insert`
//
// Basic Accessors:
//  - `counterValue`
//  - `get_allocator`
//  - `numCounters`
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
// [10] static size_t numStreamWords(uint64_t numCounters);
//
// CLASS METHODS
// [ 4] static uint64_t maxCounterValue();
// [10] static int maxSupportedBdexVersion(int versionSelector);
//
// CREATORS
// [ 2] CountingBloomFilter();
// [ 2] explicit CountingBloomFilter(const allocator_type& allocator);
// [ 2] CountingBloomFilter(size_t, int, const A& a = {});
// [ 2] CountingBloomFilter(size_t, int, uint64_t, const A& a = {});
// [ 7] CountingBloomFilter(const CountingBloomFilter&, const A& a = {});
// [11] CountingBloomFilter(MovableRef<CountingBloomFilter> original);
// [11] CountingBloomFilter(MovableRef<CountingBloomFilter>, const A&);
// [ 2] ~CountingBloomFilter();
//
// MANIPULATORS
// [ 9] CountingBloomFilter& operator=(const CountingBloomFilter& rhs);
// [12] CountingBloomFilter& operator=(MovableRef<CountingBloomFilter>);
// [13] void clear();
// [14] bool erase(const KEY& key);
// [ 2] bool insert(const KEY& key);
// [ 8] void swap(CountingBloomFilter& other);
// [10] STREAM& bdexStreamIn(STREAM& stream, int version);
//
// ACCESSORS
// [ 4] uint64_t counterValue(size_t index) const;
// [16] double estimatedFalsePositiveRate() const;
// [13] bool mayContain(const KEY& key) const;
// [ 4] size_t numCounters() const;
// [ 4] int numHashes() const;
// [16] size_t numNonzeroCounters() const;
// [15] size_t numSaturatedCounters() const;
// [ 4] uint64_t seed() const;
// [10] STREAM& bdexStreamOut(STREAM& stream, int version) const;
// [ 4] allocator_type get_allocator() const;
// [ 5] ostream& print(ostream& stream, int level = 0, int sPL = 4) const;
//
// FREE OPERATORS
// [ 6] bool operator==(const CountingBloomFilter&, const Counting...&);
// [ 6] bool operator!=(const CountingBloomFilter&, const Counting...&);
// [ 5] ostream& operator<<(ostream&, const CountingBloomFilter& filter);
//
// FREE FUNCTIONS
// [ 8] void swap(CountingBloomFilter& a, CountingBloomFilter& b);
// ----------------------------------------------------------------------------
// [ 1] BREATHING TEST
// [ 3] Obj& gg(Obj *object, const char *spec);
// [ 3] int ggg(Obj *object, const char *spec, bool verbose);
// [13] CONCERN: no false negatives, for several key types and algorithms
// [14] CONCERN: erasing an absent key has no effect (no underflow)
// [15] CONCERN: saturated counters are never incremented or decremented
// [17] CONCERN: the false-positive rate agrees with theory
// [18] CONCERN: `CountingBloomFilter` has the necessary type traits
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

typedef bsl::uint64_t                       Uint64;
typedef bdlsk::CountingBloomFilter<int>     Obj;
typedef Obj::allocator_type                 Alloc;
typedef bdlsk::BloomFilterUtil              Util;
typedef bslmf::MovableRefUtil               MoveUtil;

/// A table of distinct object values: each row gives the number of
/// counters, the number of hash functions, the seed, and a specification
/// (see `gg`) of the keys inserted and erased.  Every row has a different
/// value.
static const struct DefaultDataRow {
    int          d_line;         // source line number
    bsl::size_t  d_numCounters;  // number of counters
    int          d_numHashes;    // number of hash functions
    Uint64       d_seed;         // seed
    const char  *d_spec;         // keys inserted and erased (see `gg`)
} DEFAULT_DATA[] = {
    { L_,    0, 1,                     0, ""                     },
    { L_,    0, 2,                     0, ""                     },
    { L_,    0, 1,                     1, ""                     },
    { L_,    1, 1,                     0, ""                     },
    { L_,    1, 1,                     0, "A"                    },
    { L_,    1, 1,                     0, "AA"                   },
    { L_,    1, 1,                     0, "AAAA"                 },
    { L_,   10, 2,                     0, "AAAAAB"               },
    { L_,   15, 3,                     0, "AB"                   },
    { L_,   16, 3,                     0, "AB"                   },
    { L_,   17, 3,                     0, "AB"                   },
    { L_,   16, 3,                     0, "ABa"                  },
    { L_,   16, 3,                     5, "AB"                   },
    { L_,   16, 4,                     0, "AB"                   },
    { L_,  100, 5,                     7, "ABCDE"                },
    { L_,  100, 5,                     7, "ABCDEE"               },
    { L_, 1000, 7, 0xffffffffffffffffULL, "ABCDEFGHIJ"           },
    { L_, 1000, 7, 0xffffffffffffffffULL, "AAAAAAAAAAAAAAAAAAAA" },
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

                                // ===========
                                // class Model
                                // ===========

/// This mechanism models, independently of the component under test, the
/// counters of a `bdlsk::CountingBloomFilter<KEY, BITS, HASH_ALGORITHM>`.
template <class HASH_ALGORITHM>
class Model {

    // DATA
    bsl::vector<Uint64>                 d_counters;   // counter values
    bsl::vector<bsl::size_t>            d_positions;  // scratch positions
    int                                 d_numHashes;  // hash functions
    Uint64                              d_max;        // saturation value
    bdlsk::SeededHasher<HASH_ALGORITHM> d_hasher;     // hash functor

    // NOT IMPLEMENTED
    Model(const Model&);
    Model& operator=(const Model&);

    // PRIVATE MANIPULATORS

    /// Load into `d_positions` the counter positions, in probe order, of
    /// the specified `key`.  The behavior is undefined unless there is at
    /// least one counter.
    template <class KEY>
    void probe(const KEY& key)
    {
        const Uint64 m = d_counters.size();

        Uint64 index;
        Uint64 step;
        bdlsk::HashUtil::initProbe(&index, &step, d_hasher(key), m);
        d_positions.clear();
        for (int i = 0; i < d_numHashes; ++i) {
            d_positions.push_back(static_cast<bsl::size_t>(index));
            bdlsk::HashUtil::advanceProbe(&index, step, m);
        }
    }

  public:
    // TRAITS
    BSLMF_NESTED_TRAIT_DECLARATION(Model, bslma::UsesBslmaAllocator);

    // CREATORS

    /// Create a model of a filter having the specified `numCounters`
    /// counters of the specified `bitsPerCounter` bits, the specified
    /// `numHashes` hash functions, and the specified `seed`, using the
    /// specified `allocator` to supply memory.
    Model(bsl::size_t       numCounters,
          int               numHashes,
          int               bitsPerCounter,
          Uint64            seed,
          bslma::Allocator *allocator)
    : d_counters(numCounters, 0, allocator)
    , d_positions(allocator)
    , d_numHashes(numHashes)
    , d_max(~Uint64(0) >> (64 - bitsPerCounter))
    , d_hasher(seed)
    {
    }

    // MANIPULATORS

    /// Apply the documented effect of `erase(key)` for the specified `key`
    /// to the model, and return the documented result.
    template <class KEY>
    bool erase(const KEY& key)
    {
        if (!mayContain(key)) {
            return false;                                             // RETURN
        }
        if (d_counters.empty()) {
            return true;                                              // RETURN
        }
        probe(key);
        for (bsl::size_t i = 0; i < d_positions.size(); ++i) {
            Uint64& counter = d_counters[d_positions[i]];
            if (0 < counter && counter < d_max) {
                --counter;
            }
        }
        return true;
    }

    /// Apply the documented effect of `insert(key)` for the specified `key`
    /// to the model, and return the documented result.
    template <class KEY>
    bool insert(const KEY& key)
    {
        if (d_counters.empty()) {
            return false;                                             // RETURN
        }
        probe(key);
        bool wasAbsent = false;
        for (bsl::size_t i = 0; i < d_positions.size(); ++i) {
            Uint64& counter = d_counters[d_positions[i]];
            if (0 == counter) {
                wasAbsent = true;
            }
            if (counter < d_max) {
                ++counter;
            }
        }
        return wasAbsent;
    }

    /// Return the documented result of `mayContain(key)` for the specified
    /// `key`.
    template <class KEY>
    bool mayContain(const KEY& key)
    {
        if (d_counters.empty()) {
            return true;                                              // RETURN
        }
        probe(key);
        for (bsl::size_t i = 0; i < d_positions.size(); ++i) {
            if (0 == d_counters[d_positions[i]]) {
                return false;                                         // RETURN
            }
        }
        return true;
    }

    // ACCESSORS

    /// Return the modelled counter values.
    const bsl::vector<Uint64>& counters() const
    {
        return d_counters;
    }

    /// Return `true` if the counters of the specified `filter` have exactly
    /// the modelled values, and `false` otherwise.
    template <class FILTER>
    bool matches(const FILTER& filter) const
    {
        if (filter.numCounters() != d_counters.size()) {
            return false;                                             // RETURN
        }
        for (bsl::size_t i = 0; i < d_counters.size(); ++i) {
            if (filter.counterValue(i) != d_counters[i]) {
                return false;                                         // RETURN
            }
        }
        return true;
    }
};

typedef Model<bslh::DefaultSeededHashAlgorithm> DefaultModel;

/// Apply to the specified `model` the operations described by the
/// specified `spec` (see `gg`).
void applySpec(DefaultModel *model, const char *spec)
{
    for (const char *s = spec; *s; ++s) {
        if ('A' <= *s && *s <= 'Z') {
            model->insert(static_cast<int>(*s));
        }
        else {
            model->erase(static_cast<int>(*s - 'a' + 'A'));
        }
    }
}

/// Insert into, and erase from, the specified `object` the keys described
/// by the specified `spec`, and return the index of the first invalid
/// character of `spec`, or -1 if `spec` is valid.  Each upper-case letter
/// of `spec` denotes the insertion of the key whose value is the letter's
/// code, and each lower-case letter the erasure of the key whose value is
/// the code of the corresponding upper-case letter.  Print a diagnostic if
/// `spec` is invalid and the optionally specified `verboseFlag` is `true`.
template <class FILTER>
int ggg(FILTER *object, const char *spec, bool verboseFlag = true)
{
    for (int i = 0; spec[i]; ++i) {
        const char c = spec[i];
        if ('A' <= c && c <= 'Z') {
            object->insert(c);
        }
        else if ('a' <= c && c <= 'z') {
            object->erase(c - 'a' + 'A');
        }
        else {
            if (verboseFlag) {
                cout << "Error, bad character ('" << c << "') in spec \""
                     << spec << "\" at position " << i << '.' << endl;
            }
            return i;                                                 // RETURN
        }
    }
    return -1;
}

/// Insert into, and erase from, the specified `object` the keys described
/// by the specified `spec` (see `ggg`), and return a reference to
/// `*object`.
template <class FILTER>
FILTER& gg(FILTER *object, const char *spec)
{
    ASSERTV(spec, ggg(object, spec) < 0);
    return *object;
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

/// Verify, for the (template parameter) `KEY`, `HASH_ALGORITHM`, and
/// counter width `BITS`, that
/// `insert` and `erase` change exactly the modelled counters, that
/// `mayContain` reports every key inserted more times than it was erased
/// (no false negatives), that erasing every key restores an empty filter
/// unless a counter saturated, that `clear` sets every counter to 0, and
/// that none of these allocates memory.
template <class KEY, class HASH_ALGORITHM, int BITS>
void testNoFalseNegativesForWidth(const char *name)
{
    typedef bdlsk::CountingBloomFilter<KEY, BITS, HASH_ALGORITHM> Filter;

    bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
    bslma::TestAllocator oa("object",  veryVeryVeryVerbose);

    const bsl::size_t NUM_COUNTERS[] = { 1, 2, 15, 16, 17, 1000, 4099 };
    const int         NUM_SIZES = sizeof NUM_COUNTERS / sizeof *NUM_COUNTERS;
    const Uint64      SEEDS[] = { 0, 0xffffffffffffffffULL };

    for (int si = 0; si < NUM_SIZES; ++si) {
        for (int k = 1; k <= 7; k += 3) {
            for (int ei = 0; ei < 2; ++ei) {
                const bsl::size_t M    = NUM_COUNTERS[si];
                const int         W    = BITS;
                const Uint64      SEED = SEEDS[ei];
                const Uint64      N    = M / 4 + 1;

                Filter        mX(M, k, SEED, &oa);
                const Filter& X = mX;

                Model<HASH_ALGORITHM> model(M, k, W, SEED, &sa);

                bslma::TestAllocatorMonitor oam(&oa);

                // Insert keys `0 .. N - 1`, and keys `0 .. N / 2` again.

                for (Uint64 i = 0; i < N + N / 2 + 1; ++i) {
                    const KEY  key = KeyMaker<KEY>::make(i % N, &sa);
                    const bool EXP = model.insert(key);
                    ASSERTV(name, M, k, W, i, EXP == mX.insert(key));
                    ASSERTV(name, M, k, W, i, X.mayContain(key));
                }
                ASSERTV(name, M, k, W, SEED, model.matches(X));
                ASSERTV(name, M, k, W, SEED,
                        N == (countMayContain<Filter, KEY>(X, 0, N, &sa)));

                // Erase keys `0 .. N / 2` once: every key is still
                // present.

                for (Uint64 i = 0; i <= N / 2; ++i) {
                    const KEY  key = KeyMaker<KEY>::make(i, &sa);
                    const bool EXP = model.erase(key);
                    ASSERTV(name, M, k, W, i, EXP == mX.erase(key));
                }
                ASSERTV(name, M, k, W, SEED, model.matches(X));
                ASSERTV(name, M, k, W, SEED,
                        N == (countMayContain<Filter, KEY>(X, 0, N, &sa)));

                // Erase every key once more: the filter is empty, unless
                // a counter saturated.

                for (Uint64 i = 0; i < N; ++i) {
                    const KEY  key = KeyMaker<KEY>::make(i, &sa);
                    const bool EXP = model.erase(key);
                    ASSERTV(name, M, k, W, i, EXP == mX.erase(key));
                }
                ASSERTV(name, M, k, W, SEED, model.matches(X));
                if (0 == X.numSaturatedCounters()) {
                    ASSERTV(name, M, k, W, SEED,
                            0 == X.numNonzeroCounters());
                }

                ASSERTV(name, M, k, W, oam.isTotalSame());

                mX.insert(KeyMaker<KEY>::make(0, &sa));
                mX.clear();
                ASSERTV(name, M, k, W, 0    == X.numNonzeroCounters());
                ASSERTV(name, M, k, W, M    == X.numCounters());
                ASSERTV(name, M, k, W, k    == X.numHashes());
                ASSERTV(name, M, k, W, W    == Filter::k_BITS_PER_COUNTER);
                ASSERTV(name, M, k, W, SEED == X.seed());
                ASSERTV(name, M, k, W, oam.isTotalSame());
            }
        }
    }
}

/// Verify the properties checked by `testNoFalseNegativesForWidth` for the
/// (template parameter) `KEY` and `HASH_ALGORITHM`, for counters of 2, 3, 4,
/// 8, 16, and 32 bits.
template <class KEY, class HASH_ALGORITHM>
void testNoFalseNegatives(const char *name)
{
    testNoFalseNegativesForWidth<KEY, HASH_ALGORITHM,  2>(name);
    testNoFalseNegativesForWidth<KEY, HASH_ALGORITHM,  3>(name);
    testNoFalseNegativesForWidth<KEY, HASH_ALGORITHM,  4>(name);
    testNoFalseNegativesForWidth<KEY, HASH_ALGORITHM,  8>(name);
    testNoFalseNegativesForWidth<KEY, HASH_ALGORITHM, 16>(name);
    testNoFalseNegativesForWidth<KEY, HASH_ALGORITHM, 32>(name);
}

/// Verify, for counters of the (template parameter) `BITS` bits, that
/// `maxCounterValue` is `2^BITS - 1`, and that a counter that reaches it is
/// neither incremented by `insert` nor decremented by `erase`, for filters
/// of several sizes (so that the saturated counter is in every position of a
/// storage word).
template <int BITS>
void testSaturation()
{
    typedef bdlsk::CountingBloomFilter<int, BITS> Filter;

    bslma::TestAllocator oa("object", veryVeryVeryVerbose);

    const int    W   = BITS;
    const Uint64 MAX = (Uint64(1) << W) - 1;

    ASSERTV(W, MAX == Filter::maxCounterValue());

    const bsl::size_t PER_WORD = 64 / W;
    for (bsl::size_t m = 1; m <= PER_WORD + 1; m += (W < 8 ? 3 : 1)) {
        Filter        mX(m, 1, 0, &oa);
        const Filter& X = mX;

        // Find the counter of key 7.

        mX.insert(7);
        bsl::size_t pos = m;
        for (bsl::size_t i = 0; i < m; ++i) {
            if (X.counterValue(i)) {
                pos = i;
            }
        }
        ASSERTV(W, m, pos < m);
        ASSERTV(W, m, 1 == X.numNonzeroCounters());
        mX.clear();

        for (Uint64 i = 1; i <= MAX + 2; ++i) {
            mX.insert(7);
            const Uint64 EXP = i < MAX ? i : MAX;
            ASSERTV(W, m, i, EXP == X.counterValue(pos));
            ASSERTV(W, m, i, 1   == X.numNonzeroCounters());
            ASSERTV(W, m, i, (i >= MAX) == (1 == X.numSaturatedCounters()));
        }
        for (Uint64 i = 1; i <= MAX + 2; ++i) {
            ASSERTV(W, m, i, true == mX.erase(7));
            ASSERTV(W, m, i, MAX  == X.counterValue(pos));
            ASSERTV(W, m, i, X.mayContain(7));
        }
        ASSERTV(W, m, 1 == X.numSaturatedCounters());
        ASSERTV(W, m, 1 == X.numNonzeroCounters());
    }
}

/// Return the observed false-positive rate of a counting filter of keys of
/// the (template parameter) `KEY` hashed by the (template parameter)
/// `HASH_ALGORITHM`, sized by `BloomFilterUtil` for the specified `numKeys`
/// keys and the specified target `rate`, holding `numKeys` keys, and
/// querying the specified `numQueries` other keys.  If the specified
/// `churn` is `true`, insert `2 * numKeys` keys and erase the first
/// `numKeys` of them; otherwise insert `numKeys` keys.  Load into the
/// specified `theory` the theoretical rate and into the specified
/// `estimate` the estimate of the filter.
template <class KEY, class HASH_ALGORITHM>
double measureFalsePositiveRate(double     *theory,
                                double     *estimate,
                                Uint64      numKeys,
                                double      rate,
                                Uint64      numQueries,
                                Uint64      seed,
                                bool        churn)
{
    typedef bdlsk::CountingBloomFilter<KEY, 4, HASH_ALGORITHM> Filter;

    bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
    bslma::TestAllocator oa("object",  veryVeryVeryVerbose);

    const bsl::size_t M = Util::optimalNumBits(numKeys, rate);
    const int         K = Util::optimalNumHashes(M, numKeys);

    // Keys `numKeys .. 2 * numKeys - 1` are the ones held; queries use keys
    // from `2 * numKeys` on.

    Filter mX(M, K, seed, &oa);
    for (Uint64 i = churn ? 0 : numKeys; i < 2 * numKeys; ++i) {
        mX.insert(KeyMaker<KEY>::make(i, &sa));
    }
    if (churn) {
        for (Uint64 i = 0; i < numKeys; ++i) {
            mX.erase(KeyMaker<KEY>::make(i, &sa));
        }
    }

    const Uint64 numPositives = countMayContain<Filter, KEY>(
                                                   mX,
                                                   2 * numKeys,
                                                   2 * numKeys + numQueries,
                                                   &sa);

    *theory   = Util::falsePositiveRate(M, K, numKeys);
    *estimate = mX.estimatedFalsePositiveRate();
    return static_cast<double>(numPositives) / static_cast<double>(numQueries);
}

                           // ====================
                           // BDEX streaming tests
                           // ====================

/// The version selector passed to the BDEX output streams of the tests.
const int k_VERSION_SELECTOR = 20261204;

/// Load into the specified `values` one object of the (template parameter)
/// `FILTER` for each row of `DEFAULT_DATA`, using the specified `allocator`.
template <class FILTER>
void makeValues(bsl::vector<FILTER> *values, bslma::Allocator *allocator)
{
    for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
        const DefaultDataRow& ROW = DEFAULT_DATA[ti];

        FILTER mX(ROW.d_numCounters, ROW.d_numHashes, ROW.d_seed, allocator);
        values->push_back(gg(&mX, ROW.d_spec));
    }
}

/// Write to the specified `out` the version-1 BDEX representation of a
/// filter having the specified `numCounters`, `numHashes`,
/// `bitsPerCounter`, and `seed`, and the specified `words`, without using
/// the component under test (in arrays of at most 256 words), so that
/// invalid representations can be made.
template <class STREAM>
void putFilter(STREAM                    *out,
               Uint64                     numCounters,
               int                        numHashes,
               int                        bitsPerCounter,
               Uint64                     seed,
               const bsl::vector<Uint64>& words)
{
    out->putUint64(numCounters);
    out->putInt32(numHashes);
    out->putInt8(bitsPerCounter);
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

/// Return the streamed words of the specified `filter` (`64 / BITS`
/// counters per word, see {BDEX Streaming} in the component documentation),
/// computed with `counterValue`.
template <class FILTER>
bsl::vector<Uint64> wordsOf(const FILTER& filter, bslma::Allocator *allocator)
{
    const bsl::size_t perWord = 64 / FILTER::k_BITS_PER_COUNTER;

    bsl::vector<Uint64> words((filter.numCounters() + perWord - 1) / perWord,
                              0,
                              allocator);
    for (bsl::size_t i = 0; i < filter.numCounters(); ++i) {
        words[i / perWord] |= filter.counterValue(i)
                         << ((i % perWord) * FILTER::k_BITS_PER_COUNTER);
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

/// Verify, for counters of the (template parameter) `BITS` bits, that the
/// filters made from `DEFAULT_DATA` (and one filter of more than 256
/// streamed words) survive a round trip, that the streamed words are those
/// computed by `wordsOf`, and that representations having a different
/// counter width, or a bit set that does not belong to a counter, are
/// rejected.
template <int BITS>
void testBdexWidth()
{
    typedef bdlsk::CountingBloomFilter<int, BITS> Filter;

    bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
    bslma::TestAllocator oa("object",  veryVeryVeryVerbose);

    const int W = BITS;

    bsl::vector<Filter> values(&sa);
    makeValues(&values, &sa);
    testBdexRoundTrips(values, "width");

    const bsl::size_t perWord = 64 / W;

    // Words written by the component, and rejection of corruptions.

    for (bsl::size_t vi = 0; vi < values.size(); ++vi) {
        const Filter&             V = values[vi];
        const bsl::vector<Uint64> WORDS = wordsOf(V, &sa);

        bslx::TestOutStream exp(k_VERSION_SELECTOR, &sa);
        putFilter(&exp, V.numCounters(), V.numHashes(), W, V.seed(), WORDS);

        bslx::TestOutStream out(k_VERSION_SELECTOR, &sa);
        V.bdexStreamOut(out, 1);

        ASSERTV(W, vi, exp.length() == out.length());
        ASSERTV(W, vi, 0 == bsl::memcmp(exp.data(), out.data(),
                                        out.length()));

        Filter mX(&oa);
        ASSERTV(W, vi, streamsIn(&mX, exp.data(), exp.length()));
        ASSERTV(W, vi, V == mX);

        // A different width.

        const int OTHER_WIDTHS[] = { W - 1, W + 1, 0, -W };
        for (int oi = 0; oi < 4; ++oi) {
            bslx::TestOutStream bad(k_VERSION_SELECTOR, &sa);
            putFilter(&bad,
                      V.numCounters(),
                      V.numHashes(),
                      OTHER_WIDTHS[oi],
                      V.seed(),
                      WORDS);
            ASSERTV(W, vi, oi, !streamsIn(&mX, bad.data(), bad.length()));
        }

        // Each bit that does not belong to a counter.

        for (bsl::size_t w = 0; w < WORDS.size(); ++w) {
            const bsl::size_t first = w * perWord;
            const bsl::size_t used  = first + perWord <= V.numCounters()
                                    ? perWord * W
                                    : (V.numCounters() - first) * W;
            for (bsl::size_t b = used; b < 64; ++b) {
                bsl::vector<Uint64> words(WORDS, &sa);
                words[w] |= Uint64(1) << b;

                bslx::TestOutStream bad(k_VERSION_SELECTOR, &sa);
                putFilter(&bad,
                          V.numCounters(),
                          V.numHashes(),
                          W,
                          V.seed(),
                          words);
                ASSERTV(W, vi, w, b,
                        !streamsIn(&mX, bad.data(), bad.length()));
            }
        }
    }

    // A filter of more than one chunk (256 words) of streamed words.
    {
        const bsl::size_t M = perWord * 600 + 5;

        Filter        mX(M, 3, 77, &sa);
        const Filter& X = mX;
        for (int i = 0; i < 3000; ++i) {
            mX.insert(i);
            mX.insert(i % 7);
        }

        bslx::TestOutStream out(k_VERSION_SELECTOR, &sa);
        X.bdexStreamOut(out, 1);

        Filter mY(&oa);
        ASSERTV(W, streamsIn(&mY, out.data(), out.length()));
        ASSERTV(W, X == mY);
    }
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
template <class KEY>
bool benchQuery(const bdlsk::CountingBloomFilter<KEY>& filter,
                const KEY&                             key)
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

/// Erase each of the specified `keys` from the specified `container`, and
/// return the average time per erasure, in nanoseconds.
template <class CONTAINER, class KEY>
double benchErase(CONTAINER *container, const bsl::vector<KEY>& keys)
{
    bsls::Stopwatch timer;
    timer.start();
    for (bsl::size_t i = 0; i < keys.size(); ++i) {
        container->erase(keys[i]);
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

/// Print one line of benchmark results for the container labelled with the
/// specified `label`, holding the specified `numKeys` keys of the type
/// labelled with the specified `keyName`: the specified `ins`, `hit`,
/// `miss`, and `del` times, the specified `bytes` in use, and the specified
/// `numFalsePositives` (or nothing if negative).
void printResult(const char *keyName,
                 Uint64      numKeys,
                 const char *label,
                 double      ins,
                 double      hit,
                 double      miss,
                 double      del,
                 Uint64      bytes,
                 double      numFalsePositives)
{
    const double n = static_cast<double>(numKeys);
    bsl::printf("%-6s %8llu %-22s insert %6.1f  hit %6.1f  miss %6.1f  "
                "erase %6.1f  bytes/key %6.2f",
                keyName,
                static_cast<unsigned long long>(numKeys),
                label,
                ins,
                hit,
                miss,
                del,
                static_cast<double>(bytes) / n);
    if (0 <= numFalsePositives) {
        bsl::printf("  fpr %.5f", numFalsePositives / n);
    }
    bsl::printf("\n");
}

/// Print the insertion, query (present and absent keys), and erasure times,
/// the memory per key, and the measured false-positive rate of
/// `bdlsk::CountingBloomFilter` (4-bit counters, for several target
/// rates), `bdlc::FlatHashSet`, and `bsl::unordered_set` holding the
/// specified `numKeys` keys of the (template parameter) type `KEY`,
/// labelled with the specified `keyName`.
template <class KEY>
void benchmark(const char *keyName, Uint64 numKeys)
{
    bslma::NewDeleteAllocator nda;

    bsl::vector<KEY> present(&nda);
    bsl::vector<KEY> absent(&nda);
    for (Uint64 i = 0; i < numKeys; ++i) {
        present.push_back(makeBenchKey<KEY>(i));
        absent.push_back(makeBenchKey<KEY>(i + numKeys));
    }

    // Query and erase the present keys in a different order than they were
    // inserted.

    bsl::vector<KEY> queries(&nda);
    for (Uint64 i = 0; i < numKeys; ++i) {
        queries.push_back(present[(i * 7919) % numKeys]);
    }

    Uint64 found;

    const double RATES[] = { 0.1, 0.01, 0.001 };
    for (int ri = 0; ri < 3; ++ri) {
        const bsl::size_t M = Util::optimalNumBits(numKeys, RATES[ri]);
        const int         K = Util::optimalNumHashes(M, numKeys);

        bslma::TestAllocator              ca("counting", false);
        bdlsk::CountingBloomFilter<KEY>   filter(M, K, &ca);

        const double ins  = benchInsert(&filter, present);
        const double hit  = benchQueries(&found, filter, queries);
        ASSERTV(keyName, numKeys, found == numKeys);
        const double miss = benchQueries(&found, filter, absent);
        const Uint64 bytes = ca.numBytesInUse();
        const double del  = benchErase(&filter, queries);

        char label[32];
        bsl::snprintf(label, sizeof label, "counting(p=%5.3f,k=%2d)",
                      RATES[ri], K);
        printResult(keyName, numKeys, label, ins, hit, miss, del, bytes,
                    static_cast<double>(found));
    }
    {
        bslma::TestAllocator     fa("flat", false);
        bdlc::FlatHashSet<KEY>   flat(&fa);

        const double ins  = benchInsert(&flat, present);
        const double hit  = benchQueries(&found, flat, queries);
        ASSERTV(keyName, numKeys, found == numKeys);
        const double miss = benchQueries(&found, flat, absent);
        ASSERTV(keyName, numKeys, 0 == found);
        const Uint64 bytes = fa.numBytesInUse();
        const double del  = benchErase(&flat, queries);

        printResult(keyName, numKeys, "FlatHashSet", ins, hit, miss, del,
                    bytes, -1.0);
    }
    {
        bslma::TestAllocator      ua("unordered", false);
        bsl::unordered_set<KEY>   unordered(&ua);

        const double ins  = benchInsert(&unordered, present);
        const double hit  = benchQueries(&found, unordered, queries);
        ASSERTV(keyName, numKeys, found == numKeys);
        const double miss = benchQueries(&found, unordered, absent);
        ASSERTV(keyName, numKeys, 0 == found);
        const Uint64 bytes = ua.numBytesInUse();
        const double del  = benchErase(&unordered, queries);

        printResult(keyName, numKeys, "unordered_set", ins, hit, miss, del,
                    bytes, -1.0);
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
///Example 1: Tracking a Changing Set of Active Sessions
///- - - - - - - - - - - - - - - - - - - - - - - - - - -
// Suppose a front-end server must quickly reject requests that do not belong
// to an active session, where sessions are opened and closed continually, and
// the authoritative set of sessions is held by a (slow) remote service.  A
// counting Bloom filter of the active session identifiers lets the server
// reject most invalid requests locally, and, unlike a plain Bloom filter, it
// can forget closed sessions.
//
// First, we create a filter sized for 1000 concurrent sessions and a 1%
// false-positive rate:
// ```
    const bsl::size_t maxSessions = 1000;
    const bsl::size_t numCounters = bdlsk::BloomFilterUtil::optimalNumBits(
                                                                  maxSessions,
                                                                  0.01);
    const int         numHashes   = bdlsk::BloomFilterUtil::optimalNumHashes(
                                                                  numCounters,
                                                                  maxSessions);

    bslma::TestAllocator oa("object");

    bdlsk::CountingBloomFilter<bsl::uint64_t> sessions(numCounters,
                                                       numHashes,
                                                       &oa);
// ```
// Then, we open sessions 0 through 999:
// ```
    for (bsl::uint64_t id = 0; id < 1000; ++id) {
        sessions.insert(id);
    }
    ASSERT(sessions.mayContain(42));
// ```
// Next, we close the even-numbered sessions:
// ```
    for (bsl::uint64_t id = 0; id < 1000; id += 2) {
        sessions.erase(id);
    }
// ```
// Now, we observe that every open (odd-numbered) session is still reported
// as possibly present, and that most closed sessions are reported as absent:
// ```
    int numClosedReported = 0;
    for (bsl::uint64_t id = 0; id < 1000; ++id) {
        if (id % 2) {
            ASSERT(sessions.mayContain(id));
        }
        else if (sessions.mayContain(id)) {
            ++numClosedReported;
        }
    }
    ASSERT(numClosedReported < 25);
// ```
// Finally, we close the remaining sessions and observe that the filter is
// empty again:
// ```
    for (bsl::uint64_t id = 1; id < 1000; id += 2) {
        sessions.erase(id);
    }
    ASSERT(0 == sessions.numNonzeroCounters());
    ASSERT(!sessions.mayContain(42));
// ```

        if (veryVerbose) { P(numClosedReported) }
      } break;
      case 18: {
        // --------------------------------------------------------------------
        // TYPE TRAITS
        //
        // Concerns:
        // 1. `CountingBloomFilter` declares the `bslma::UsesBslmaAllocator`
        //    and `bslmf::IsBitwiseMoveable` traits, for several template
        //    arguments.
        //
        // 2. `CountingBloomFilter` does not declare
        //    `bslalg::HasStlIterators`.
        //
        // 3. `key_type` is `KEY`, `allocator_type` is `bsl::allocator<>`,
        //    and `k_BITS_PER_COUNTER` is `BITS`, which is 4 by default.
        //
        // Plan:
        // 1. Use `BSLMF_ASSERT` to verify each trait, type, and constant.
        //    (C-1..3)
        //
        // Testing:
        //   CONCERN: `CountingBloomFilter` has the necessary type traits
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "TYPE TRAITS" << endl
                          << "===========" << endl;

        typedef bdlsk::CountingBloomFilter<bsl::string,
                                           16,
                                           bslh::SipHashAlgorithm> SObj;

        BSLMF_ASSERT(bslma::UsesBslmaAllocator<Obj>::value);
        BSLMF_ASSERT(bslma::UsesBslmaAllocator<SObj>::value);
        BSLMF_ASSERT(bslmf::IsBitwiseMoveable<Obj>::value);
        BSLMF_ASSERT(bslmf::IsBitwiseMoveable<SObj>::value);
        BSLMF_ASSERT(!bslalg::HasStlIterators<Obj>::value);

        BSLMF_ASSERT((bsl::is_same<int,         Obj::key_type>::value));
        BSLMF_ASSERT((bsl::is_same<bsl::string, SObj::key_type>::value));
        BSLMF_ASSERT((bsl::is_same<bsl::allocator<>,
                                   Obj::allocator_type>::value));
        BSLMF_ASSERT(4  == Obj::k_BITS_PER_COUNTER);
        BSLMF_ASSERT(16 == SObj::k_BITS_PER_COUNTER);
      } break;
      case 17: {
        // --------------------------------------------------------------------
        // FALSE-POSITIVE RATE
        //
        // Concerns:
        // 1. The observed false-positive rate of a filter sized by
        //    `BloomFilterUtil` agrees with the theoretical rate (that of a
        //    Bloom filter), for several target rates, key types, and hashing
        //    algorithms.
        //
        // 2. A filter into which `2 n` keys were inserted and from which `n`
        //    of them were then erased has the false-positive rate of a filter
        //    holding `n` keys.
        //
        // 3. `estimatedFalsePositiveRate` agrees with the theoretical rate.
        //
        // Plan:
        // 1. For each (target rate, key type, algorithm, churn) in a table,
        //    hold 10000 keys and query 200000 other keys, and verify that the
        //    observed rate is within 25% of the theoretical rate.  With at
        //    least 200 expected false positives, 25% is more than 3.5
        //    standard deviations; moreover, the seed is fixed, so each result
        //    is deterministic, and the margins of the observed results
        //    (printed in very verbose mode) are large.  (C-1,2)
        //
        // 2. Verify that the filter's estimate is within 10% of the
        //    theoretical rate.  (C-3)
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
        const Uint64 SEED        = 0x123456789abcdefULL;

        const double RATES[] = { 0.1, 0.01, 0.001 };

        for (int ri = 0; ri < 3; ++ri) {
            for (int ci = 0; ci < 2; ++ci) {
                for (int ti = 0; ti < 3; ++ti) {
                    const double RATE  = RATES[ri];
                    const bool   CHURN = 1 == ci;

                    double theory;
                    double estimate;
                    double observed;

                    switch (ti) {
                      case 0: {
                        observed = measureFalsePositiveRate<Uint64, Default>(
                                    &theory, &estimate,
                                    NUM_KEYS, RATE, NUM_QUERIES, SEED, CHURN);
                      } break;
                      case 1: {
                        observed = measureFalsePositiveRate<Uint64, Sip>(
                                    &theory, &estimate,
                                    NUM_KEYS, RATE, NUM_QUERIES, SEED, CHURN);
                      } break;
                      default: {
                        observed =
                               measureFalsePositiveRate<bsl::string, Default>(
                                    &theory, &estimate,
                                    NUM_KEYS, RATE, NUM_QUERIES, SEED, CHURN);
                      } break;
                    }

                    if (veryVerbose) {
                        T_ P_(RATE) P_(CHURN) P_(ti) P_(theory) P_(estimate)
                        P(observed)
                    }

                    ASSERTV(RATE, CHURN, ti, theory, observed,
                            bsl::fabs(observed - theory) < 0.25 * theory);
                    ASSERTV(RATE, CHURN, ti, theory, estimate,
                            bsl::fabs(estimate - theory) < 0.10 * theory);
                }
            }
        }
      } break;
      case 16: {
        // --------------------------------------------------------------------
        // ESTIMATORS
        //
        // Concerns:
        // 1. `numNonzeroCounters` returns the number of counters for which
        //    `counterValue` is not 0.
        //
        // 2. `estimatedFalsePositiveRate` applies
        //    `BloomFilterUtil::falsePositiveRateFromFill` to `numCounters`,
        //    `numHashes`, and `numNonzeroCounters`, including for a filter
        //    having zero counters and for a filter all of whose counters are
        //    non-zero.
        //
        // 3. The accessors do not allocate memory.
        //
        // Plan:
        // 1. For each row of `DEFAULT_DATA`, compare the accessors with the
        //    values computed from the model.  (C-1..3)
        //
        // 2. Insert keys into small filters until every counter is non-zero,
        //    verifying the accessors.  (C-1,2)
        //
        // Testing:
        //   double estimatedFalsePositiveRate() const;
        //   size_t numNonzeroCounters() const;
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "ESTIMATORS" << endl
                          << "==========" << endl;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);

        for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
            const DefaultDataRow& ROW  = DEFAULT_DATA[ti];
            const int             LINE = ROW.d_line;
            const bsl::size_t     M    = ROW.d_numCounters;
            const int             K    = ROW.d_numHashes;
            const Uint64          S    = ROW.d_seed;

            DefaultModel model(M, K, Obj::k_BITS_PER_COUNTER, S, &sa);
            applySpec(&model, ROW.d_spec);
            bsl::size_t numNonzero = 0;
            for (bsl::size_t i = 0; i < M; ++i) {
                numNonzero += 0 != model.counters()[i];
            }

            Obj        mX(M, K, S, &oa);
            const Obj& X = gg(&mX, ROW.d_spec);

            bslma::TestAllocatorMonitor oam(&oa);

            ASSERTV(LINE, numNonzero == X.numNonzeroCounters());
            ASSERTV(LINE, Util::falsePositiveRateFromFill(M, K, numNonzero)
                                         == X.estimatedFalsePositiveRate());
            ASSERTV(LINE, oam.isTotalSame());
        }

        if (verbose) cout << "\tFilling filters completely." << endl;
        {
            const bsl::size_t SIZES[] = { 1, 7, 15, 16, 17, 33, 100 };
            for (int si = 0; si < 7; ++si) {
                const bsl::size_t M = SIZES[si];

                Obj        mX(M, 2, 0, &oa);
                const Obj& X = mX;

                int key = 0;
                while (X.numNonzeroCounters() < M) {
                    mX.insert(key++);
                    bsl::size_t count = 0;
                    for (bsl::size_t i = 0; i < M; ++i) {
                        count += 0 != X.counterValue(i);
                    }
                    ASSERTV(M, key, count == X.numNonzeroCounters());
                }
                ASSERTV(M, 1.0 == X.estimatedFalsePositiveRate());
            }

            const Obj Z(&oa);
            ASSERT(0   == Z.numNonzeroCounters());
            ASSERT(1.0 == Z.estimatedFalsePositiveRate());
        }
      } break;
      case 15: {
        // --------------------------------------------------------------------
        // SATURATION
        //
        // Concerns:
        // 1. `maxCounterValue` is `2^BITS - 1` for several counter widths.
        //
        // 2. A counter that reaches `maxCounterValue` is not incremented by
        //    `insert` (it does not wrap, nor overflow into the neighboring
        //    counter), and is not decremented by `erase`.
        //
        // 3. Hence a key whose counters saturate is never reported absent,
        //    however many times it is erased.
        //
        // 4. `numSaturatedCounters` returns the number of counters equal to
        //    `maxCounterValue`.
        //
        // Plan:
        // 1. For widths of 2, 3, 4, 5, 8, and 16 bits, use `testSaturation`
        //    to insert one key into a filter having one hash function more
        //    times than `maxCounterValue`, verifying the
        //    counter and its neighbors, then erase it as many times.  Use
        //    filters of several sizes, so that the saturated counter is in
        //    every position of a word, including the most significant.
        //    (C-1..4)
        //
        // 2. For each row of `DEFAULT_DATA`, compare `numSaturatedCounters`
        //    with the model.  (C-4)
        //
        // Testing:
        //   size_t numSaturatedCounters() const;
        //   CONCERN: saturated counters are never incremented or decremented
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "SATURATION" << endl
                          << "==========" << endl;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);

        testSaturation<2>();
        testSaturation<3>();
        testSaturation<4>();
        testSaturation<5>();
        testSaturation<8>();
        testSaturation<16>();

        if (verbose) cout << "\tAgainst the model." << endl;
        for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
            const DefaultDataRow& ROW  = DEFAULT_DATA[ti];
            const int             LINE = ROW.d_line;
            const bsl::size_t     M    = ROW.d_numCounters;
            const int             K    = ROW.d_numHashes;
            const Uint64          S    = ROW.d_seed;

            DefaultModel model(M, K, Obj::k_BITS_PER_COUNTER, S, &sa);
            applySpec(&model, ROW.d_spec);
            bsl::size_t numSaturated = 0;
            for (bsl::size_t i = 0; i < M; ++i) {
                numSaturated += Obj::maxCounterValue() == model.counters()[i];
            }

            Obj        mX(M, K, S, &oa);
            const Obj& X = gg(&mX, ROW.d_spec);

            if (veryVerbose) { T_ P_(LINE) P(numSaturated) }

            ASSERTV(LINE, numSaturated == X.numSaturatedCounters());
        }
      } break;
      case 14: {
        // --------------------------------------------------------------------
        // ERASE
        //
        // Concerns:
        // 1. `erase` of a key that may be present decrements each of its
        //    counters that is neither 0 nor saturated (once per occurrence
        //    of the counter in the key's probe sequence), and returns `true`.
        //
        // 2. `erase` of a key that is definitely absent (one of whose
        //    counters is 0) changes nothing and returns `false`; in
        //    particular, no counter underflows.
        //
        // 3. Inserting and then erasing the same keys (in any order)
        //    restores the original value, if no counter saturated.
        //
        // 4. As documented, erasing a false positive decrements counters of
        //    other keys (and can cause a later false negative).
        //
        // 5. `erase` on a filter having zero counters returns `true` and has
        //    no effect.
        //
        // 6. `erase` does not allocate memory.
        //
        // Plan:
        // 1. For each row of `DEFAULT_DATA`, erase each key `'A' .. 'Z'`
        //    (some present, some absent), comparing the result and the
        //    counters with the model.  (C-1,2,5,6)
        //
        // 2. Insert keys, then erase them in reverse order, and verify that
        //    the filter equals an empty filter.  (C-3)
        //
        // 3. In a filter having one counter, insert one key and erase a
        //    different key.  (C-4)
        //
        // Testing:
        //   bool erase(const KEY& key);
        //   CONCERN: erasing an absent key has no effect (no underflow)
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "ERASE" << endl
                          << "=====" << endl;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);

        for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
            const DefaultDataRow& ROW  = DEFAULT_DATA[ti];
            const int             LINE = ROW.d_line;
            const bsl::size_t     M    = ROW.d_numCounters;
            const int             K    = ROW.d_numHashes;
            const Uint64          S    = ROW.d_seed;

            DefaultModel model(M, K, Obj::k_BITS_PER_COUNTER, S, &sa);
            applySpec(&model, ROW.d_spec);

            Obj        mX(M, K, S, &oa);
            const Obj& X = gg(&mX, ROW.d_spec);

            bslma::TestAllocatorMonitor oam(&oa);

            int numAbsent = 0;
            for (int key = 'A'; key <= 'Z'; ++key) {
                const bool EXP = model.erase(key);
                numAbsent += !EXP;
                ASSERTV(LINE, key, EXP == mX.erase(key));
                ASSERTV(LINE, key, model.matches(X));
            }
            if (veryVerbose) { T_ P_(LINE) P(numAbsent) }
            if (100 <= M) {
                ASSERTV(LINE, numAbsent, 0 < numAbsent);
            }
            ASSERTV(LINE, oam.isTotalSame());
        }

        if (verbose) cout << "\tRound trips." << endl;
        {
            Obj        mX(500, 4, 9, &oa);
            const Obj& X = mX;
            const Obj  E(500, 4, 9, &sa);

            for (int i = 0; i < 50; ++i) {
                mX.insert(i);
            }
            ASSERTV(E != X);
            for (int i = 49; 0 <= i; --i) {
                ASSERTV(i, true == mX.erase(i));
            }
            ASSERTV(X.numSaturatedCounters(),
                    0 != X.numSaturatedCounters() || E == X);
        }

        if (verbose) cout << "\tErasing a false positive." << endl;
        {
            Obj        mX(1, 1, &oa);
            const Obj& X = mX;

            ASSERT(true  == mX.insert(1));
            ASSERT(true  == X.mayContain(2));  // a false positive
            ASSERT(true  == mX.erase(2));
            ASSERT(false == X.mayContain(1));  // a false negative
            ASSERT(false == mX.erase(1));
            ASSERT(0     == X.counterValue(0));
        }

        if (verbose) cout << "\tZero counters." << endl;
        {
            Obj        mX(&oa);
            const Obj& X = mX;
            const Obj  E(&oa);

            ASSERT(false == mX.insert(1));
            ASSERT(true  == mX.erase(1));
            ASSERT(E == X);
        }
      } break;
      case 13: {
        // --------------------------------------------------------------------
        // QUERIES, CLEAR, AND NO FALSE NEGATIVES
        //
        // Concerns:
        // 1. `insert` and `erase` change exactly the modelled counters, and
        //    `mayContain` returns `true` for every key inserted more times
        //    than it was erased, i.e., there are no false negatives, for keys
        //    of fundamental, allocating, and user-defined types, for several
        //    seeded hashing algorithms, counter widths, and numbers of
        //    counters.
        //
        // 2. `mayContain` returns `false` for a key one of whose counters is
        //    0, and returns `true` for every key if `0 == numCounters()`.
        //
        // 3. `clear` sets every counter to 0 and leaves the other attributes
        //    and the allocator unchanged.
        //
        // 4. Neither `insert`, `erase`, `mayContain`, nor `clear` allocates
        //    memory.
        //
        // 5. `mayContain` is `const`.
        //
        // Plan:
        // 1. For each key type in `{int, Uint64, bsl::string, Point}` and
        //    hashing algorithm in `{default, SipHash, SpookyHash}`, and a
        //    range of sizes, numbers of hash functions, widths, and seeds,
        //    insert and erase keys, comparing with the model and querying
        //    through a `const` reference, then `clear`.  (C-1,3..5)
        //
        // 2. For each row of `DEFAULT_DATA`, verify `mayContain` against the
        //    model for keys `0 .. 199`.  (C-2)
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

        if (verbose) cout << "\tQueries against the model." << endl;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);

        for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
            const DefaultDataRow& ROW  = DEFAULT_DATA[ti];
            const int             LINE = ROW.d_line;
            const bsl::size_t     M    = ROW.d_numCounters;
            const int             K    = ROW.d_numHashes;
            const Uint64          S    = ROW.d_seed;

            DefaultModel model(M, K, Obj::k_BITS_PER_COUNTER, S, &sa);
            applySpec(&model, ROW.d_spec);

            Obj        mX(M, K, S, &oa);
            const Obj& X = gg(&mX, ROW.d_spec);

            int numAbsent = 0;
            for (int key = 0; key < 200; ++key) {
                const bool EXP = model.mayContain(key);
                numAbsent += !EXP;
                ASSERTV(LINE, key, EXP == X.mayContain(key));
            }
            if (veryVerbose) { T_ P_(LINE) P(numAbsent) }
            if (15 <= M) {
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
        //    source is left in a valid state (having zero counters).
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
        //   CountingBloomFilter& operator=(MovableRef<CountingBloomFilter>);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "MOVE-ASSIGNMENT OPERATOR" << endl
                          << "========================" << endl;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator za("other",   veryVeryVeryVerbose);

        for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
            const DefaultDataRow& R1 = DEFAULT_DATA[ti];
            const bsl::size_t     M1 = R1.d_numCounters;
            const int             K1 = R1.d_numHashes;
            const Uint64          S1 = R1.d_seed;

            for (int tj = 0; tj < DEFAULT_NUM_DATA; ++tj) {
                const DefaultDataRow& R2 = DEFAULT_DATA[tj];
                const bsl::size_t     M2 = R2.d_numCounters;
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
                    ASSERTV(R1.d_line, R2.d_line, 0   == Y.numCounters());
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
        //    allocates no memory, and leaves the source having zero counters.
        //
        // 3. The extended move constructor uses the supplied allocator; if it
        //    is the source's allocator, no memory is allocated and the source
        //    is left having zero counters; otherwise the source is unchanged,
        //    and the constructor is exception neutral.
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
        //   CountingBloomFilter(MovableRef<CountingBloomFilter> original);
        //   CountingBloomFilter(MovableRef<CountingBloomFilter>, const A&);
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
            const bsl::size_t     M    = ROW.d_numCounters;
            const int             K    = ROW.d_numHashes;
            const Uint64          S    = ROW.d_seed;

            Obj        mW(M, K, S, &sa);
            const Obj& W = gg(&mW, ROW.d_spec);

            for (char cfg = 'a'; cfg <= 'c'; ++cfg) {
                Obj        mX(M, K, S, &oa);
                const Obj& X = gg(&mX, ROW.d_spec);

                bslma::TestAllocatorMonitor oam(&oa);

                switch (cfg) {
                  case 'a': {
                    const Obj Z(MoveUtil::move(mX));
                    ASSERTV(LINE, W == Z);
                    ASSERTV(LINE, Alloc(&oa) == Z.get_allocator());
                    ASSERTV(LINE, 0 == X.numCounters());
                    ASSERTV(LINE, oam.isTotalSame());
                  } break;
                  case 'b': {
                    const Obj Z(MoveUtil::move(mX), &oa);
                    ASSERTV(LINE, W == Z);
                    ASSERTV(LINE, Alloc(&oa) == Z.get_allocator());
                    ASSERTV(LINE, 0 == X.numCounters());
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
        //    whatever the initial value of the target, for several counter
        //    widths (including widths that do not divide 64).
        //
        // 4. Streaming in from an invalid, empty, or truncated stream, or
        //    with an unsupported version, invalidates the stream and leaves
        //    the target unchanged; streaming out with an unsupported version
        //    invalidates the stream.
        //
        // 5. Corrupted data (a number of hash functions less than 1, a
        //    different counter width, or a bit set that does not belong to a
        //    counter) invalidate the stream and leave the target unchanged.
        //
        // 6. The memory allocated by `bdexStreamIn` is bounded by the size of
        //    the data present, even if the number of counters is huge.
        //
        // 7. The wire format is as documented.
        //
        // 8. `bdexStreamIn` is exception neutral and provides the strong
        //    guarantee, and all memory comes from the object allocator.
        //
        // 9. Filters having more streamed words than one internal chunk (256
        //    words) are streamed correctly.
        //
        // Plan:
        // 1. Call `maxSupportedBdexVersion` with several selectors.  (C-1)
        //
        // 2. For every pair of values made from `DEFAULT_DATA`, stream the
        //    first out (through a `const` reference) and into a copy of the
        //    second, inside the `BSLMA_TESTALLOCATOR_EXCEPTION_TEST_*` and
        //    `BSLX_TESTINSTREAM_EXCEPTION_TEST_*` macros, verifying that the
        //    target is unchanged at the start of each attempt, and that the
        //    result equals the first value.  (C-2,3,8)
        //
        // 3. For each value, stream into a copy of another value from an
        //    invalid stream, an empty stream, every proper prefix of the
        //    data, and with versions 0, 2, and -1; stream out with those
        //    versions.  (C-4)
        //
        // 4. Write representations by hand (with `putFilter`) and verify
        //    that each corruption of the number of hash functions is
        //    rejected.  For a huge number of counters followed by 300 words,
        //    verify that the stream is invalidated and that the maximum
        //    memory in use is less than 8 KiB.  (C-5,6)
        //
        // 5. Stream a filter out with a `bslx::ByteOutStream` and compare the
        //    bytes with the documented format, built by hand.  (C-7)
        //
        // 6. Use `testBdexWidth` for widths of 2, 3, 4, 5, 8, 16, and 32
        //    bits: round trips, comparison of the streamed words with those
        //    computed independently by `wordsOf`, rejection of other widths
        //    and of every bit that does not belong to a counter, and a filter
        //    of 600 streamed words.  (C-3,5,7,9)
        //
        // Testing:
        //   static int maxSupportedBdexVersion(int versionSelector);
        //   static size_t numStreamWords(uint64_t numCounters);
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
            ASSERT(1 == Obj::maxSupportedBdexVersion(-1));
        }

        bsl::vector<Obj> values(&sa);
        makeValues(&values, &sa);

        if (verbose) cout << "\tTesting round trips." << endl;
        {
            testBdexRoundTrips(values, "default");
        }

        if (verbose) cout << "\tTesting invalid streams." << endl;
        {
            testBdexInvalidStreams(values, "default");
        }

        if (verbose) cout << "\tTesting corrupted data." << endl;
        {
            const Uint64 SEED = 0x0102030405060708ULL;

            bsl::vector<Uint64> words(&sa);
            words.push_back(0x0123456789abcdefULL);
            words.push_back(0x1ULL);

            // 17 4-bit counters: 2 words, the second having one counter.

            {
                bslx::TestOutStream out(k_VERSION_SELECTOR, &sa);
                putFilter(&out, 17, 3, 4, SEED, words);

                Obj mX(&oa);
                ASSERT(streamsIn(&mX, out.data(), out.length()));
                ASSERT(17   == mX.numCounters());
                ASSERT(3    == mX.numHashes());
                ASSERT(SEED == mX.seed());
                for (bsl::size_t i = 0; i < 16; ++i) {
                    ASSERTV(i, ((words[0] >> (4 * i)) & 15)
                                                       == mX.counterValue(i));
                }
                ASSERT(1 == mX.counterValue(16));
            }

            const int BAD_NUM_HASHES[] = { 0, -1, -1000 };
            for (int bi = 0; bi < 3; ++bi) {
                bslx::TestOutStream out(k_VERSION_SELECTOR, &sa);
                putFilter(&out, 17, BAD_NUM_HASHES[bi], 4, SEED, words);

                Obj mX(values[5], &oa);
                ASSERTV(bi, !streamsIn(&mX, out.data(), out.length()));
            }

            // A huge number of counters, but only 300 words of data.
            {
                bsl::vector<Uint64> few(300, 0, &sa);

                bslx::TestOutStream out(k_VERSION_SELECTOR, &sa);
                putFilter(&out, Uint64(1) << 60, 1, 4, SEED, few);

                bslma::TestAllocator ta("bounded", veryVeryVeryVerbose);

                Obj mX(&ta);
                ASSERT(!streamsIn(&mX, out.data(), out.length()));
                ASSERTV(ta.numBytesMax(), ta.numBytesMax() < 8192);
            }
        }

        if (verbose) cout << "\tTesting the wire format." << endl;
        {
            // Twenty 4-bit counters (two words), filled until every counter
            // is non-zero.

            Obj        mX(20, 2, 0x1122334455667788ULL, &sa);
            const Obj& X = mX;

            for (int key = 0; X.numNonzeroCounters() < 20; ++key) {
                mX.insert(key);
            }

            Uint64 w0 = 0;
            Uint64 w1 = 0;
            for (bsl::size_t i = 0; i < 20; ++i) {
                const Uint64 v = X.counterValue(i);
                if (i < 16) {
                    w0 |= v << (4 * i);
                }
                else {
                    w1 |= v << (4 * (i - 16));
                }
            }

            bslx::ByteOutStream exp(k_VERSION_SELECTOR, &sa);
            exp.putUint64(20);
            exp.putInt32(2);
            exp.putInt8(4);
            exp.putUint64(0x1122334455667788ULL);
            exp.putUint64(w0);
            exp.putUint64(w1);

            bslx::ByteOutStream out(k_VERSION_SELECTOR, &sa);
            X.bdexStreamOut(out, 1);

            ASSERTV(exp.length(), out.length(),
                    exp.length() == out.length());
            ASSERT(8 + 4 + 1 + 8 + 2 * 8 == out.length());
            ASSERT(0 == bsl::memcmp(exp.data(), out.data(), out.length()));

            bslx::ByteInStream in(out.data(), out.length());
            Obj                mZ(&oa);
            mZ.bdexStreamIn(in, 1);
            ASSERT(in);
            ASSERT(in.isEmpty());
            ASSERT(X == mZ);
        }

        if (verbose) cout << "\tTesting several counter widths." << endl;
        {
            testBdexWidth<2>();
            testBdexWidth<3>();
            testBdexWidth<4>();
            testBdexWidth<5>();
            testBdexWidth<8>();
            testBdexWidth<16>();
            testBdexWidth<32>();
        }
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
        // 2. No memory is allocated if the source and target have the same
        //    number of counters.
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
        //   CountingBloomFilter& operator=(const CountingBloomFilter& rhs);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "COPY-ASSIGNMENT OPERATOR" << endl
                          << "========================" << endl;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator za("other",   veryVeryVeryVerbose);

        for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
            const DefaultDataRow& R1 = DEFAULT_DATA[ti];
            const bsl::size_t     M1 = R1.d_numCounters;
            const int             K1 = R1.d_numHashes;
            const Uint64          S1 = R1.d_seed;

            for (int tj = 0; tj < DEFAULT_NUM_DATA; ++tj) {
                const DefaultDataRow& R2 = DEFAULT_DATA[tj];
                const bsl::size_t     M2 = R2.d_numCounters;
                const int             K2 = R2.d_numHashes;
                const Uint64          S2 = R2.d_seed;

                Obj        mX(M1, K1, S1, &oa);
                const Obj& X = gg(&mX, R1.d_spec);
                const Obj  XX(X, &sa);

                Obj        mY(M2, K2, S2, &za);
                const Obj& Y = gg(&mY, R2.d_spec);
                const Obj  YY(Y, &sa);

                const bool sameSize = M1 == M2;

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
                if (sameSize) {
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
        //   void swap(CountingBloomFilter& other);
        //   void swap(CountingBloomFilter& a, CountingBloomFilter& b);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "SWAP MEMBER AND FREE FUNCTIONS" << endl
                          << "==============================" << endl;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator za("other",   veryVeryVeryVerbose);

        for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
            const DefaultDataRow& R1 = DEFAULT_DATA[ti];
            const bsl::size_t     M1 = R1.d_numCounters;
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
                const bsl::size_t     M2 = R2.d_numCounters;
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

            Obj mA(10, 1, &oa);
            Obj mB(10, 1, &oa);
            Obj mZ(10, 1, &za);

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
        //   CountingBloomFilter(const CountingBloomFilter&, const A& a = {});
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "COPY CONSTRUCTOR" << endl
                          << "================" << endl;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        bslma::TestAllocator xa("source",  veryVeryVeryVerbose);

        for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
            const DefaultDataRow& ROW  = DEFAULT_DATA[ti];
            const int             LINE = ROW.d_line;
            const bsl::size_t     M    = ROW.d_numCounters;
            const int             K    = ROW.d_numHashes;
            const Uint64          S    = ROW.d_seed;

            Obj        mW(M, K, S, &sa);
            const Obj& W = gg(&mW, ROW.d_spec);

            Obj        mX(M, K, S, &xa);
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
                    ASSERTV(LINE, cfg, (0 < M) == (0 < ta.numBlocksInUse()));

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
        //    number of counters, number of hash functions, counter width,
        //    seed, and counter values.
        //
        // 2. The allocator is not salient, and the order of insertions does
        //    not matter.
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
        //    compare an object into which the inserted keys of the row were
        //    inserted in reverse order.  (C-1..4)
        //
        // Testing:
        //   bool operator==(const CountingBloomFilter&, const Counting...&);
        //   bool operator!=(const CountingBloomFilter&, const Counting...&);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "EQUALITY OPERATORS" << endl
                          << "==================" << endl;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator za("other",   veryVeryVeryVerbose);

        for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
            const DefaultDataRow& R1 = DEFAULT_DATA[ti];
            const bsl::size_t     M1 = R1.d_numCounters;
            const int             K1 = R1.d_numHashes;
            const Uint64          S1 = R1.d_seed;

            Obj        mX(M1, K1, S1, &oa);
            const Obj& X = gg(&mX, R1.d_spec);

            // Reversed specification (only for rows without erasures, whose
            // value does not depend on the order).

            bsl::string reversed(R1.d_spec, &sa);
            bool        hasErase = false;
            for (bsl::size_t i = 0; i < reversed.size(); ++i) {
                hasErase = hasErase || ('a' <= reversed[i]);
            }
            for (bsl::size_t i = 0; i < reversed.size() / 2; ++i) {
                const char c = reversed[i];
                reversed[i] = reversed[reversed.size() - 1 - i];
                reversed[reversed.size() - 1 - i] = c;
            }
            Obj        mR(M1, K1, S1, &za);
            const Obj& R = gg(&mR, hasErase ? R1.d_spec : reversed.c_str());

            bslma::TestAllocatorMonitor oam(&oa);
            bslma::TestAllocatorMonitor zam(&za);

            ASSERTV(R1.d_line,   X == X);
            ASSERTV(R1.d_line, !(X != X));
            ASSERTV(R1.d_line,   X == R);
            ASSERTV(R1.d_line,   R == X);
            ASSERTV(R1.d_line, !(X != R));

            for (int tj = 0; tj < DEFAULT_NUM_DATA; ++tj) {
                const DefaultDataRow& R2 = DEFAULT_DATA[tj];
                const bsl::size_t     M2 = R2.d_numCounters;
                const int             K2 = R2.d_numHashes;
                const Uint64          S2 = R2.d_seed;

                Obj        mY(M2, K2, S2, &sa);
                const Obj& Y = gg(&mY, R2.d_spec);

                // The rows have distinct values.

                bool sameValue = X.numCounters() == Y.numCounters()
                              && X.numHashes()   == Y.numHashes()
                              && X.seed()        == Y.seed();
                for (bsl::size_t i = 0;
                     sameValue && i < X.numCounters();
                     ++i) {
                    sameValue = X.counterValue(i) == Y.counterValue(i);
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
        // 1. `print` writes the number of counters, number of hash functions,
        //    counter width, seed, number of non-zero counters, and number of
        //    saturated counters, honoring `level` and `spacesPerLevel`, and
        //    returns the stream.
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
        //   ostream& operator<<(ostream&, const CountingBloomFilter& filter);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "PRINT AND OUTPUT OPERATOR" << endl
                          << "=========================" << endl;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator da("default", veryVeryVeryVerbose);

        bslma::DefaultAllocatorGuard dag(&da);

        static const struct {
            int          d_line;         // source line number
            bsl::size_t  d_numCounters;  // number of counters
            int          d_numHashes;    // number of hash functions
            Uint64       d_seed;         // seed
            const char  *d_spec;         // keys inserted
            int          d_level;        // `level` (-9 for `operator<<`)
            int          d_spl;          // `spacesPerLevel`
            const char  *d_expected;     // expected output
        } DATA[] = {
            { L_,  0, 1, 0, "",     0,  4,
              "[\n    numCounters = 0\n    numHashes = 1\n"
              "    bitsPerCounter = 4\n    seed = 0\n"
              "    numNonzeroCounters = 0\n    numSaturatedCounters = 0\n"
              "]\n"                                                        },
            { L_,  1, 1, 9, "AAAAAAAAAAAAAAA",  1,  2,
              "  [\n    numCounters = 1\n    numHashes = 1\n"
              "    bitsPerCounter = 4\n    seed = 9\n"
              "    numNonzeroCounters = 1\n    numSaturatedCounters = 1\n"
              "  ]\n"                                                      },
            { L_,  1, 1, 9, "AAAAAAAAAAAAAAA", -1,  2,
              "[\n    numCounters = 1\n    numHashes = 1\n"
              "    bitsPerCounter = 4\n    seed = 9\n"
              "    numNonzeroCounters = 1\n    numSaturatedCounters = 1\n"
              "  ]\n"                                                      },
            { L_,  1, 1, 9, "A",    0, -1,
              "[ numCounters = 1 numHashes = 1 bitsPerCounter = 4 seed = 9 "
              "numNonzeroCounters = 1 numSaturatedCounters = 0 ]"          },
            { L_,  1, 1, 9, "A",    2, -2,
              "    [ numCounters = 1 numHashes = 1 bitsPerCounter = 4 "
              "seed = 9 numNonzeroCounters = 1 numSaturatedCounters = 0 ]" },
            { L_, 200, 1, 0xffffffffffffffffULL, "", -9, -9,
              "[ numCounters = 200 numHashes = 1 bitsPerCounter = 4 "
              "seed = 18446744073709551615 numNonzeroCounters = 0 "
              "numSaturatedCounters = 0 ]"                                 },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int LINE = DATA[ti].d_line;
            const int L    = DATA[ti].d_level;
            const int SPL  = DATA[ti].d_spl;

            Obj        mX(DATA[ti].d_numCounters,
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
        // 1. `numCounters`, `numHashes`, `seed`, `counterValue`, and
        //    `get_allocator` return the corresponding attribute of the
        //    object, and `maxCounterValue` returns `2^BITS - 1` (15 for the
        //    default width of 4 bits).
        //
        // 2. Each accessor is `const` and does not allocate memory.
        //
        // 3. QoI: Asserted precondition violations (`numCounters() <= index`
        //    for `counterValue`) are detected when enabled.
        //
        // Plan:
        // 1. For each row of `DEFAULT_DATA`, create an object with the
        //    primary manipulators and verify each accessor, through a `const`
        //    reference, against the row and the model.  (C-1,2)
        //
        // 2. Use `ASSERT_SAFE_FAIL`/`ASSERT_SAFE_PASS` for `counterValue` at
        //    and below the boundary.  (C-3)
        //
        // Testing:
        //   static uint64_t maxCounterValue();
        //   uint64_t counterValue(size_t index) const;
        //   size_t numCounters() const;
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
            const bsl::size_t     M    = ROW.d_numCounters;
            const int             K    = ROW.d_numHashes;
            const Uint64          S    = ROW.d_seed;

            DefaultModel model(M, K, Obj::k_BITS_PER_COUNTER, S, &sa);
            applySpec(&model, ROW.d_spec);

            Obj        mX(M, K, S, &oa);
            const Obj& X = gg(&mX, ROW.d_spec);

            bslma::TestAllocatorMonitor oam(&oa);

            ASSERTV(LINE, M          == X.numCounters());
            ASSERTV(LINE, K          == X.numHashes());
            ASSERTV(LINE, S          == X.seed());
            ASSERTV(LINE, 15u        == X.maxCounterValue());
            ASSERTV(LINE, Alloc(&oa) == X.get_allocator());
            for (bsl::size_t i = 0; i < M; ++i) {
                ASSERTV(LINE, i, model.counters()[i] == X.counterValue(i));
            }
            ASSERTV(LINE, oam.isTotalSame());
        }

        if (verbose) cout << "\tNegative Testing." << endl;
        {
            bsls::AssertTestHandlerGuard hG;

            const Obj X(17, 2, &oa);
            const Obj Z(&oa);

            ASSERT_SAFE_PASS(X.counterValue(0));
            ASSERT_SAFE_PASS(X.counterValue(16));
            ASSERT_SAFE_FAIL(X.counterValue(17));
            ASSERT_SAFE_FAIL(Z.counterValue(0));
        }
      } break;
      case 3: {
        // --------------------------------------------------------------------
        // GENERATOR FUNCTIONS 'gg' AND 'ggg'
        //
        // Concerns:
        // 1. Valid specifications insert and erase the keys they describe,
        //    and `gg` returns a reference to its argument.
        //
        // 2. `ggg` returns the index of the first invalid character, or -1.
        //
        // Plan:
        // 1. For each row of `DEFAULT_DATA`, verify that `gg` produces the
        //    modelled counters and returns its argument.  (C-1)
        //
        // 2. Verify `ggg` on a table of invalid specifications.  (C-2)
        //
        // Testing:
        //   Obj& gg(Obj *object, const char *spec);
        //   int ggg(Obj *object, const char *spec, bool verbose);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "GENERATOR FUNCTIONS 'gg' AND 'ggg'" << endl
                          << "==================================" << endl;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);

        for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
            const DefaultDataRow& ROW  = DEFAULT_DATA[ti];
            const int             LINE = ROW.d_line;
            const bsl::size_t     M    = ROW.d_numCounters;
            const int             K    = ROW.d_numHashes;
            const Uint64          S    = ROW.d_seed;

            DefaultModel model(M, K, Obj::k_BITS_PER_COUNTER, S, &sa);
            applySpec(&model, ROW.d_spec);

            Obj        mX(M, K, S, &oa);
            const Obj& X = gg(&mX, ROW.d_spec);

            ASSERTV(LINE, &mX == &X);
            ASSERTV(LINE, model.matches(X));
        }

        static const struct {
            int         d_line;   // source line number
            const char *d_spec;   // specification
            int         d_index;  // expected result of `ggg`
        } DATA[] = {
            { L_, "",       -1 },
            { L_, "A",      -1 },
            { L_, "AZ",     -1 },
            { L_, "a",      -1 },
            { L_, "Aaz",    -1 },
            { L_, "A@",      1 },
            { L_, "AB[",     2 },
            { L_, "ABC ",    3 },
            { L_, "0",       0 },
            { L_, "a{",      1 },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            Obj mX(64, 2, &oa);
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
        //    allocator create a filter having zero counters, one hash
        //    function, and a seed of 0, and allocate no memory.
        //
        // 2. The value constructors create an empty filter having the
        //    specified number of counters, number of hash functions, and
        //    seed (0 if not specified), and allocate `ceil(numCounters / 16)`
        //    64-bit words (for the default 4-bit counters).
        //
        // 3. The object allocator is the specified allocator, or the default
        //    allocator if none (or a default-constructed one) is specified;
        //    all memory (one block, unless there are zero counters) comes
        //    from the object allocator, and the destructor releases it.
        //
        // 4. The value constructors are exception neutral.
        //
        // 5. `insert` increments exactly the (unsaturated) counters of the
        //    key, returns `true` if and only if at least one of them was 0,
        //    and does not allocate memory.
        //
        // 6. `insert` into a filter having zero counters has no effect and
        //    returns `false`.
        //
        // 7. QoI: Asserted precondition violations (`numHashes <= 0`) are
        //    detected when enabled.
        //
        // Plan:
        // 1. Default-construct objects, with a test allocator installed as the
        //    default, and verify the attributes and allocator use.  (C-1,3)
        //
        // 2. For each row of `DEFAULT_DATA` and each value constructor and way
        //    of passing the allocator, create an object within the
        //    exception-test loop, and verify the attributes, the number of
        //    bytes allocated, and allocator use; then insert the keys of the
        //    row (ignoring erasures), comparing each result and the counters
        //    with the model.  (C-2..6)
        //
        // 3. Use `ASSERT_FAIL`/`ASSERT_PASS` for invalid and valid `numHashes`
        //    values.  (C-7)
        //
        // Testing:
        //   CountingBloomFilter();
        //   explicit CountingBloomFilter(const allocator_type& allocator);
        //   CountingBloomFilter(size_t, int, const A& a = {});
        //   CountingBloomFilter(size_t, int, uint64_t, const A& a = {});
        //   ~CountingBloomFilter();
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

            ASSERT(0          == X.numCounters());
            ASSERT(1          == X.numHashes());
            ASSERT(0          == X.seed());
            ASSERT(Alloc(&da) == X.get_allocator());
            ASSERT(0          == Y.numCounters());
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
            const bsl::size_t     M    = ROW.d_numCounters;
            const int             K    = ROW.d_numHashes;
            const Uint64          SEED = ROW.d_seed;

            for (char cfg = 'a'; cfg <= 'f'; ++cfg) {
                // Configurations 'a'..'c' use the constructor not taking a
                // seed, and 'd'..'f' the one taking a seed.  'a' and 'd' omit
                // the allocator, 'b' and 'e' pass a default-constructed
                // allocator, and 'c' and 'f' pass an object allocator.

                const int    form = (cfg - 'a') / 3;
                const int    how  = (cfg - 'a') % 3;
                const Uint64 S    = 0 == form ? 0 : SEED;

                bslma::TestAllocator         da("default",
                                                veryVeryVeryVerbose);
                bslma::TestAllocator         oa("object",
                                                veryVeryVeryVerbose);
                bslma::DefaultAllocatorGuard dag(&da);

                bslma::TestAllocator& ta = 2 == how ? oa : da;
                bslma::TestAllocator& na = 2 == how ? da : oa;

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

                // Sixteen 4-bit counters per 64-bit word.

                const bsl::size_t numWords = (M + 15) / 16;

                ASSERTV(LINE, cfg, M          == X.numCounters());
                ASSERTV(LINE, cfg, K          == X.numHashes());
                ASSERTV(LINE, cfg, S          == X.seed());
                ASSERTV(LINE, cfg, Alloc(&ta) == X.get_allocator());
                ASSERTV(LINE, cfg, (0 < M ? 1 : 0) == ta.numBlocksInUse());
                const bsls::Types::Int64 numBytes = numWords * 8;
                ASSERTV(LINE, cfg, numBytes == ta.numBytesInUse());
                ASSERTV(LINE, cfg, 0 == na.numBlocksTotal());

                DefaultModel model(M, K, Obj::k_BITS_PER_COUNTER, S, &sa);
                ASSERTV(LINE, cfg, model.matches(X));

                bslma::TestAllocatorMonitor tam(&ta);

                for (const char *s = ROW.d_spec; *s; ++s) {
                    if ('a' <= *s) {
                        continue;
                    }
                    const int  key = *s;
                    const bool EXP = model.insert(key);

                    ASSERTV(LINE, cfg, key, EXP == mX.insert(key));
                    ASSERTV(LINE, cfg, key, model.matches(X));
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
            ASSERT_FAIL(Obj(10, -1, 5, &oa));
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
        // 1. Create filters, insert, query, and erase keys, copy, compare,
        //    clear, and swap them.  (C-1)
        //
        // Testing:
        //   BREATHING TEST
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "BREATHING TEST" << endl
                          << "==============" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        Obj mX(1000, 5, &oa);  const Obj& X = mX;
        ASSERT(1000 == X.numCounters());
        ASSERT(5    == X.numHashes());
        ASSERT(15   == X.maxCounterValue());
        ASSERT(0    == X.seed());
        ASSERT(0    == X.numNonzeroCounters());
        ASSERT(!X.mayContain(1));

        ASSERT(true  == mX.insert(1));
        ASSERT(false == mX.insert(1));
        ASSERT(X.mayContain(1));
        ASSERT(true  == mX.erase(1));
        ASSERT(X.mayContain(1));
        ASSERT(true  == mX.erase(1));
        ASSERT(!X.mayContain(1));
        ASSERT(false == mX.erase(1));
        ASSERT(0 == X.numNonzeroCounters());

        for (int i = 1; i <= 50; ++i) {
            mX.insert(i);
        }
        for (int i = 1; i <= 50; ++i) {
            ASSERTV(i, X.mayContain(i));
        }

        Obj mY(X, &oa);  const Obj& Y = mY;
        ASSERT(X == Y);
        mY.insert(1000);
        ASSERT(X != Y);
        mY.erase(1000);
        ASSERT(X == Y);

        mY.clear();
        ASSERT(0 == Y.numNonzeroCounters());
        ASSERT(X != Y);
        mX.swap(mY);
        ASSERT(0 == X.numNonzeroCounters());
        ASSERT(Y.mayContain(50));

        if (veryVerbose) { P(Y) }
      } break;
      case -1: {
        // --------------------------------------------------------------------
        // PERFORMANCE TEST
        //   Compare `bdlsk::CountingBloomFilter` against exact sets.
        //
        // Concerns:
        // 1. Report the insertion time, the query time for present and
        //    absent keys, the erasure time, the memory per key, and the
        //    measured false-positive rate of `bdlsk::CountingBloomFilter`
        //    (4-bit counters) sized for target rates of 10%, 1%, and 0.1%,
        //    and the same times and memory of `bdlc::FlatHashSet` and
        //    `bsl::unordered_set`, for `Uint64` and `bsl::string` keys.
        //
        // Plan:
        // 1. For each key type and number of keys (10000, and up to the
        //    optionally specified second argument, 1000000 by default),
        //    insert the same keys into each container, query them (in a
        //    different order) and as many absent keys, erase them, and print
        //    the results.  (C-1)
        //
        // Testing:
        //   PERFORMANCE TEST: comparison with exact sets
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "PERFORMANCE TEST" << endl
                          << "================" << endl;

        bslma::NewDeleteAllocator    nda;
        bslma::DefaultAllocatorGuard dag(&nda);

        const Uint64 MAX = argc > 2 ? bsl::atoi(argv[2]) : 1000000;

        bsl::printf("times in ns per operation; bytes/key = memory in use / "
                    "number of keys\n");
        for (Uint64 n = 10000; n <= MAX; n *= 100) {
            benchmark<Uint64>("uint64", n);
            benchmark<bsl::string>("string", n);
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
