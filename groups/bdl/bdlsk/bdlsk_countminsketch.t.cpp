// bdlsk_countminsketch.t.cpp                                         -*-C++-*-
#include <bdlsk_countminsketch.h>

#include <bdlsk_hashutil.h>

#include <bdlc_flathashmap.h>

#include <bslh_siphashalgorithm.h>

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

#include <bsl_cmath.h>
#include <bsl_cstdio.h>
#include <bsl_cstdlib.h>
#include <bsl_iostream.h>
#include <bsl_limits.h>
#include <bsl_map.h>
#include <bsl_sstream.h>
#include <bsl_string.h>
#include <bsl_unordered_map.h>
#include <bsl_utility.h>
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
// The component under test is a value-semantic, allocator-aware class
// template implementing a Count-Min sketch.  Its value is its width, depth,
// seed, total count, and counters.  The counters are allocated, in one block,
// by the value constructors, so the concerns include that construction is
// exception-neutral and that no update allocates; that a sketch having no
// counters (default-constructed or moved-from) still gives upper bounds; and
// that counters of every width (`BITS` in `[1 .. 64]`) saturate without
// affecting the counters packed next to them.  The probabilistic concerns
// are that an estimate never undercounts (verified against an exact
// `bsl::map` model), never exceeds the total count, and exceeds the true
// count by more than `epsilon * totalCount` for at most a `delta` fraction
// of the keys, for fixed seeds and inputs (so the tests are deterministic).
//
// Primary Manipulators:
//  - `CountMinSketch(size_t width, int depth, uint64_t seed, const A& a)`
//  - `increment(const KEY& key, uint64_t count)`
//
// Basic Accessors:
//  - `width`
//  - `depth`
//  - `seed`
//  - `totalCount`
//  - `counter`
//  - `get_allocator`
//
// Certain standard value-semantic-type test cases are omitted:
//  - Case 3 (gg/ggg): values are built with `increment` (a spec language
//    would have to describe hash collisions); case 3 tests the accessors.
//  - Case 10 (BDEX): not provided; case 10 tests the move constructors.
//
// Global Concerns:
//  - ACCESSOR methods are declared `const`.
//  - No memory is ever allocated from the global allocator.
//  - Any allocated memory is always from the object allocator.
//  - An object's value is independent of the allocator used to supply memory.
//  - Injected exceptions are safely propagated during memory allocation.
//  - Precondition violations are detected in appropriate build modes.
// ----------------------------------------------------------------------------
// CLASS METHODS
// [15] static int depthForDelta(double delta);
// [15] static uint64_t maxValue();
// [15] static size_t widthForEpsilon(double epsilon);
//
// CREATORS
// [ 2] CountMinSketch();
// [ 2] explicit CountMinSketch(const A& a);
// [ 2] CountMinSketch(size_t w, int d, const A& a = {});
// [ 2] CountMinSketch(size_t w, int d, uint64_t seed, const A& a = {});
// [ 7] CountMinSketch(const CountMinSketch& original, const A& a = {});
// [10] CountMinSketch(MovableRef<CountMinSketch> original);
// [10] CountMinSketch(MovableRef<CountMinSketch> original, const A& a);
// [ 2] ~CountMinSketch();
//
// MANIPULATORS
// [ 9] CountMinSketch& operator=(const CountMinSketch& rhs);
// [11] CountMinSketch& operator=(MovableRef<CountMinSketch> rhs);
// [14] void clear();
// [14] void halve();
// [ 2] uint64_t increment(const KEY& key, uint64_t count = 1);
// [12] uint64_t incrementConservative(const KEY& key, uint64_t c = 1);
// [13] void merge(const CountMinSketch& other);
// [ 8] void swap(CountMinSketch& other);
//
// ACCESSORS
// [ 3] uint64_t counter(int row, size_t column) const;
// [ 3] double delta() const;
// [ 3] int depth() const;
// [ 3] double epsilon() const;
// [ 4] uint64_t estimate(const KEY& key) const;
// [ 2] size_t numBytes() const;
// [ 3] uint64_t seed() const;
// [ 3] uint64_t totalCount() const;
// [ 3] size_t width() const;
// [ 3] allocator_type get_allocator() const;
// [ 5] ostream& print(ostream& stream, int level = 0, int sPL = 4) const;
//
// FREE OPERATORS
// [ 6] bool operator==(const CountMinSketch&, const CountMinSketch&);
// [ 6] bool operator!=(const CountMinSketch&, const CountMinSketch&);
// [ 5] ostream& operator<<(ostream&, const CountMinSketch&);
//
// FREE FUNCTIONS
// [ 8] void swap(CountMinSketch& a, CountMinSketch& b);
//
// PRIVATE CLASS METHODS
// [ 4] static uint64_t saturatingAdd(uint64_t value, uint64_t count);
// [ 2] static size_t numCounters(size_t width, int depth);
//
// PRIVATE ACCESSORS
// [ 4] uint64_t estimateBound() const;
// ----------------------------------------------------------------------------
// [ 1] BREATHING TEST
// [17] USAGE EXAMPLE
// [ 2] CONCERN: The counters are allocated by the constructor only.
// [ 2] CONCERN: Traits and nested types are as documented.
// [ 4] CONCERN: Counters of every width saturate independently.
// [ 4] CONCERN: Estimates never undercount and never exceed `totalCount`.
// [ 4] CONCERN: Counters and the total count saturate.
// [16] CONCERN: The error bound holds for fixed seeds and inputs.
// [16] CONCERN: The sketch works with other counter types and algorithms.
// [-1] PERFORMANCE TEST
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
//                  GLOBAL TYPEDEFS/CONSTANTS FOR TESTING
// ----------------------------------------------------------------------------

typedef bdlsk::CountMinSketch<int>     Obj;
typedef bdlsk::CountMinSketch<int, 4>  Obj4;
typedef bdlsk::CountMinSketch<int, 8>  Obj8;
typedef bdlsk::CountMinSketch<int, 64> Obj64;
typedef bsl::uint64_t                  Uint64;
typedef bsl::uint32_t                  Uint32;
typedef bslmf::MovableRefUtil          MoveUtil;

/// Seeds used throughout the test driver, including extreme values.
const Uint64 SEEDS[] = { 0, 1, 0x5eedULL, 0xfedcba9876543210ULL, ~Uint64(0) };
const int    NUM_SEEDS = sizeof SEEDS / sizeof *SEEDS;

/// A (width, depth) shape of a sketch.
struct Shape {
    int         d_line;   // source line number
    bsl::size_t d_width;  // width of the sketch
    int         d_depth;  // depth of the sketch
};

/// Table of shapes used throughout the test driver.
const Shape SHAPES[] = {
    { L_,    1, 1 },
    { L_,    1, 4 },
    { L_,    2, 1 },
    { L_,    3, 3 },
    { L_,   17, 2 },
    { L_,   64, 5 },
    { L_, 1000, 7 },
};

const int NUM_SHAPES = sizeof SHAPES / sizeof *SHAPES;

// ============================================================================
//                     GLOBAL HELPER FUNCTIONS FOR TESTING
// ----------------------------------------------------------------------------

namespace {

/// Return a pseudo-random 64-bit value computed from the specified `state`,
/// which is advanced (a SplitMix64 generator).
Uint64 nextRandom(Uint64 *state)
{
    *state += 0x9e3779b97f4a7c15ULL;
    return bdlsk::HashUtil::mix(*state);
}

/// Apply to the specified `sketch` the specified `numUpdates` pseudo-random
/// increments (of keys in `[0 .. numKeys - 1]`, each by a count in
/// `[1 .. maxCount]`) generated from the specified `randomSeed`, using
/// `incrementConservative` if the specified `conservative` is `true`, and
/// add the counts to the optionally specified `model`.
template <class SKETCH>
void applyUpdates(SKETCH                 *sketch,
                  int                     numUpdates,
                  int                     numKeys,
                  int                     maxCount,
                  Uint64                  randomSeed,
                  bool                    conservative = false,
                  bsl::map<int, Uint64>  *model        = 0)
{
    Uint64 state = randomSeed;
    for (int i = 0; i < numUpdates; ++i) {
        const int key   = static_cast<int>(nextRandom(&state) % numKeys);
        const int count = 1 + static_cast<int>(nextRandom(&state) % maxCount);
        if (conservative) {
            sketch->incrementConservative(key, count);
        }
        else {
            sketch->increment(key, count);
        }
        if (model) {
            (*model)[key] += count;
        }
    }
}

/// Return `true` if every counter of the specified `sketch` is 0, and
/// `false` otherwise.
template <class SKETCH>
bool allCountersZero(const SKETCH& sketch)
{
    for (int r = 0; r < sketch.depth(); ++r) {
        for (bsl::size_t c = 0; c < sketch.width(); ++c) {
            if (0 != sketch.counter(r, c)) {
                return false;                                         // RETURN
            }
        }
    }
    return true;
}

/// Return the sum of the counters in the specified `row` of the specified
/// `sketch`.
template <class SKETCH>
Uint64 rowSum(const SKETCH& sketch, int row)
{
    Uint64 sum = 0;
    for (bsl::size_t c = 0; c < sketch.width(); ++c) {
        sum += sketch.counter(row, c);
    }
    return sum;
}

/// Verify that, for every key of the specified `model`, the estimate of the
/// specified `sketch` is at least the count in `model` and at most the
/// total count of `sketch`, and that `sketch` is no less than the
/// optionally specified `reference` counter by counter.  Use the specified
/// `line` in diagnostics.
template <class SKETCH>
void verifyNoUndercount(int                          line,
                        const SKETCH&                sketch,
                        const bsl::map<int, Uint64>& model)
{
    for (bsl::map<int, Uint64>::const_iterator it = model.begin();
                                               it != model.end();
                                               ++it) {
        const Uint64 EST = sketch.estimate(it->first);
        ASSERTV(line, it->first, it->second, EST, it->second <= EST);
        ASSERTV(line, it->first, EST, EST <= sketch.totalCount());
    }
}

/// Return the sum of the specified `value` and `count`, or the specified
/// `maxValue` if the sum exceeds it.
Uint64 saturatedSum(Uint64 value, Uint64 count, Uint64 maxValue)
{
    return count >= maxValue - value ? maxValue : value + count;
}

/// Verify, for sketches having counters of the (template parameter) `BITS`
/// bits and widths 1 to 17 (so that several counters may share a word), that
/// after updates by counts up to (and beyond) `maxValue()`, every counter is
/// the saturated sum of the counts of the keys mapped to it, every estimate
/// is the minimum of these, and `halve` halves every counter.  Use the
/// specified `allocator` to supply memory.
template <int BITS>
void testSaturation(bslma::Allocator *allocator)
{
    typedef bdlsk::CountMinSketch<int, BITS> Sketch;

    const Uint64 MAX = Sketch::maxValue();
    ASSERTV(BITS, (64 == BITS ? ~Uint64(0) : (Uint64(1) << BITS) - 1) == MAX);
    ASSERTV(BITS, BITS == Sketch::k_BITS);

    const int NUM_KEYS = 6;
    const int D        = 3;

    for (bsl::size_t w = 1; w <= 17; ++w) {
        Sketch mX(w, D, w, allocator);  const Sketch& X = mX;

        // Find the column of each key in each row.

        bsl::vector<bsl::size_t> column(NUM_KEYS * D, 0, allocator);
        for (int k = 0; k < NUM_KEYS; ++k) {
            Sketch mK(w, D, w, allocator);  const Sketch& K = mK;
            mK.increment(k);
            for (int r = 0; r < D; ++r) {
                int numSet = 0;
                for (bsl::size_t c = 0; c < w; ++c) {
                    if (K.counter(r, c)) {
                        ASSERTV(BITS, w, k, r, c, 1 == K.counter(r, c));
                        column[k * D + r] = c;
                        ++numSet;
                    }
                }
                ASSERTV(BITS, w, k, r, 1 == numSet);
            }
        }

        bsl::vector<Uint64> expected(w * D, 0, allocator);
        bsl::vector<Uint64> trueCount(NUM_KEYS, 0, allocator);
        Uint64              expTotal = 0;
        Uint64              state    = BITS * 100 + w;

        for (int i = 0; i < 40; ++i) {
            const int    KEY = static_cast<int>(nextRandom(&state) % NUM_KEYS);
            const Uint64 R   = nextRandom(&state);
            Uint64       COUNT;
            switch (nextRandom(&state) % 4) {
              case 0:  COUNT = 1;                          break;
              case 1:  COUNT = 1 + R % (MAX / 3 + 1);      break;
              case 2:  COUNT = MAX;                        break;
              default: COUNT = R ? R : 1;                  break;
            }

            const Uint64 RESULT = mX.increment(KEY, COUNT);

            expTotal       = saturatedSum(expTotal, COUNT, ~Uint64(0));
            trueCount[KEY] = saturatedSum(trueCount[KEY], COUNT, ~Uint64(0));

            Uint64 expEstimate = MAX;
            for (int r = 0; r < D; ++r) {
                Uint64& cell = expected[r * w + column[KEY * D + r]];
                cell = saturatedSum(cell, COUNT, MAX);
                if (cell < expEstimate) {
                    expEstimate = cell;
                }
            }
            ASSERTV(BITS, w, i, expEstimate, RESULT, expEstimate == RESULT);
            ASSERTV(BITS, w, i, expTotal == X.totalCount());

            for (int r = 0; r < D; ++r) {
                for (bsl::size_t c = 0; c < w; ++c) {
                    ASSERTV(BITS, w, i, r, c, X.counter(r, c),
                            expected[r * w + c],
                            expected[r * w + c] == X.counter(r, c));
                }
            }
        }

        for (int k = 0; k < NUM_KEYS; ++k) {
            const Uint64 EST = X.estimate(k);
            const Uint64 LOW = trueCount[k] < MAX ? trueCount[k] : MAX;
            ASSERTV(BITS, w, k, EST, LOW, LOW <= EST);
            ASSERTV(BITS, w, k, EST <= X.totalCount());
        }

        mX.halve();
        ASSERTV(BITS, w, expTotal / 2 == X.totalCount());
        for (int r = 0; r < D; ++r) {
            for (bsl::size_t c = 0; c < w; ++c) {
                ASSERTV(BITS, w, r, c,
                        expected[r * w + c] / 2 == X.counter(r, c));
            }
        }
    }
}

                       // ===========================
                       // Benchmark support (case -1)
                       // ===========================

/// Load into the specified `stream` the specified `length` keys drawn from
/// an approximately Zipf(1)-distributed rank in `[1 .. numKeys]` (the rank
/// is mixed into a 64-bit key), using the specified `randomSeed`.
void makeZipfStream(bsl::vector<Uint64> *stream,
                    bsl::size_t          length,
                    Uint64               numKeys,
                    Uint64               randomSeed)
{
    // For Zipf(1), the CDF of rank `r` is approximately
    // `(ln r + g) / (ln numKeys + g)`, where `g` is the Euler-Mascheroni
    // constant; invert it.

    const double g     = 0.5772156649015329;
    const double total = bsl::log(static_cast<double>(numKeys)) + g;

    Uint64 state = randomSeed;
    stream->resize(length);
    for (bsl::size_t i = 0; i < length; ++i) {
        const double u = static_cast<double>(nextRandom(&state) >> 11)
                                                    / 9007199254740992.0;
        Uint64       rank = static_cast<Uint64>(bsl::exp(u * total - g));
        if (rank < 1) {
            rank = 1;
        }
        if (rank > numKeys) {
            rank = numKeys;
        }
        (*stream)[i] = bdlsk::HashUtil::mix(rank);
    }
}

/// Increment the count of the specified `key` in the specified `map`.
template <class MAP>
void countInMap(MAP *map, Uint64 key)
{
    ++(*map)[key];
}

/// Return the count of the specified `key` in the specified `map`, or 0.
template <class MAP>
Uint32 findInMap(const MAP& map, Uint64 key)
{
    typename MAP::const_iterator it = map.find(key);
    return map.end() == it ? 0 : it->second;
}

/// Print the update and query times (in ns) and the memory used (in bytes)
/// of a sketch having counters of the (template parameter) `BITS` bits and
/// `epsilon = 0.001` and `delta = 0.01`, on the specified `stream`.
template <int BITS>
void benchmarkBits(const bsl::vector<Uint64>& stream)
{
    typedef bdlsk::CountMinSketch<Uint64, BITS> Sketch;

    const bsl::size_t W = Sketch::widthForEpsilon(0.001);
    const int         D = Sketch::depthForDelta(0.01);
    const double      N = static_cast<double>(stream.size());

    bslma::TestAllocator sa("sketch");
    Sketch               sketch(W, D, &sa);
    bsls::Stopwatch      timer;
    Uint64               checksum = 0;

    timer.start();
    for (bsl::size_t i = 0; i < stream.size(); ++i) {
        sketch.increment(stream[i]);
    }
    timer.stop();
    const double update = timer.elapsedTime() * 1e9 / N;

    timer.reset();
    timer.start();
    for (bsl::size_t i = 0; i < stream.size(); ++i) {
        checksum += sketch.estimate(stream[i]);
    }
    timer.stop();
    const double query = timer.elapsedTime() * 1e9 / N;

    timer.reset();
    timer.start();
    for (bsl::size_t i = 0; i < stream.size(); ++i) {
        sketch.incrementConservative(stream[i]);
    }
    timer.stop();
    const double conservative = timer.elapsedTime() * 1e9 / N;

    bsl::printf("    BITS=%2d: update %5.1f ns, conservative %5.1f ns,"
                " query %5.1f ns, bytes %lld  [%llu]\n",
                BITS,
                update,
                conservative,
                query,
                static_cast<long long>(sa.numBytesInUse()),
                static_cast<unsigned long long>(checksum % 10));
}

/// Run the benchmark of the specified `numKeys` key universe on the
/// specified `stream`, printing the update and query times (in ns), the
/// memory used (in bytes), and the measured error of the sketch.
void benchmark(const bsl::vector<Uint64>& stream, Uint64 numKeys)
{
    typedef bdlsk::CountMinSketch<Uint64>                    Sketch;
    typedef bsl::unordered_map<Uint64, Uint32>               UMap;
    typedef bdlc::FlatHashMap<Uint64, Uint32>                FMap;

    const bsl::size_t W = Sketch::widthForEpsilon(0.001);
    const int         D = Sketch::depthForDelta(0.01);
    const double      N = static_cast<double>(stream.size());

    bslma::TestAllocator sa("sketch"), ua("umap"), fa("fmap");

    Sketch sketch(W, D, &sa);
    UMap   umap(&ua);
    FMap   fmap(&fa);

    bsls::Stopwatch timer;
    Uint64          checksum = 0;

    // Updates.

    timer.start();
    for (bsl::size_t i = 0; i < stream.size(); ++i) {
        sketch.increment(stream[i]);
    }
    timer.stop();
    const double sketchUpdate = timer.elapsedTime() * 1e9 / N;

    timer.reset();
    timer.start();
    for (bsl::size_t i = 0; i < stream.size(); ++i) {
        countInMap(&umap, stream[i]);
    }
    timer.stop();
    const double umapUpdate = timer.elapsedTime() * 1e9 / N;

    timer.reset();
    timer.start();
    for (bsl::size_t i = 0; i < stream.size(); ++i) {
        countInMap(&fmap, stream[i]);
    }
    timer.stop();
    const double fmapUpdate = timer.elapsedTime() * 1e9 / N;

    // Queries (of the keys of the stream, in stream order).

    timer.reset();
    timer.start();
    for (bsl::size_t i = 0; i < stream.size(); ++i) {
        checksum += sketch.estimate(stream[i]);
    }
    timer.stop();
    const double sketchQuery = timer.elapsedTime() * 1e9 / N;

    timer.reset();
    timer.start();
    for (bsl::size_t i = 0; i < stream.size(); ++i) {
        checksum += findInMap(umap, stream[i]);
    }
    timer.stop();
    const double umapQuery = timer.elapsedTime() * 1e9 / N;

    timer.reset();
    timer.start();
    for (bsl::size_t i = 0; i < stream.size(); ++i) {
        checksum += findInMap(fmap, stream[i]);
    }
    timer.stop();
    const double fmapQuery = timer.elapsedTime() * 1e9 / N;

    // Error, over the distinct keys.

    double       sumError  = 0;
    Uint64       maxError  = 0;
    Uint64       numOver   = 0;
    const double bound     = sketch.epsilon() * N;
    for (FMap::const_iterator it = fmap.begin(); it != fmap.end(); ++it) {
        const Uint64 est = sketch.estimate(it->first);
        ASSERTV(est, it->second, est >= it->second);
        const Uint64 error = est - it->second;
        sumError += static_cast<double>(error);
        if (error > maxError) {
            maxError = error;
        }
        if (static_cast<double>(error) > bound) {
            ++numOver;
        }
    }
    const double numDistinct = static_cast<double>(fmap.size());

    bsl::printf("U=%-10llu distinct=%-9llu"
                " update ns: cms %5.1f umap %5.1f fmap %5.1f |"
                " query ns: cms %5.1f umap %5.1f fmap %5.1f\n",
                static_cast<unsigned long long>(numKeys),
                static_cast<unsigned long long>(fmap.size()),
                sketchUpdate, umapUpdate, fmapUpdate,
                sketchQuery, umapQuery, fmapQuery);
    bsl::printf("    bytes: cms %lld umap %lld fmap %lld |"
                " error: mean %.2f max %llu (bound eps*N = %.0f),"
                " over bound %.4f%% (delta = %.2f%%)  [%llu]\n",
                static_cast<long long>(sa.numBytesInUse()),
                static_cast<long long>(ua.numBytesInUse()),
                static_cast<long long>(fa.numBytesInUse()),
                sumError / numDistinct,
                static_cast<unsigned long long>(maxError),
                bound,
                100.0 * static_cast<double>(numOver) / numDistinct,
                100.0 * sketch.delta(),
                static_cast<unsigned long long>(checksum % 10));
}

}  // close unnamed namespace

// ============================================================================
//                            MAIN PROGRAM
// ----------------------------------------------------------------------------

int main(int argc, char *argv[])
{
    int                 test = argc > 1 ? bsl::atoi(argv[1]) : 0;
    bool             verbose = argc > 2;
    bool         veryVerbose = argc > 3;
    bool     veryVeryVerbose = argc > 4;
    bool veryVeryVeryVerbose = argc > 5;

    (void)veryVeryVerbose;

    cout << "TEST " << __FILE__ << " CASE " << test << endl;

    // CONCERN: In no case does memory come from the global allocator.

    bslma::TestAllocator globalAllocator("global", veryVeryVeryVerbose);
    bslma::Default::setGlobalAllocator(&globalAllocator);

    bslma::TestAllocator defaultAllocator("default", veryVeryVeryVerbose);
    bslma::Default::setDefaultAllocatorRaw(&defaultAllocator);

    // Memory for test scaffolding (models, scratch strings).

    bslma::TestAllocator scratch("scratch", veryVeryVeryVerbose);

    switch (test) { case 0:  // Zero is always the leading case.
      case 17: {
        // --------------------------------------------------------------------
        // USAGE EXAMPLE
        //   Extracted from component header file.
        //
        // Concerns:
        // 1. The usage example provided in the component header file compiles,
        //    links, and runs as shown.
        //
        // Plan:
        // 1. Incorporate the usage example from the header file into the test
        //    driver, remove leading comment characters, and replace `assert`
        //    with `ASSERT`.  (C-1)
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
///Example 1: Finding the Most Frequent Clients
/// - - - - - - - - - - - - - - - - - - - - - -
// Suppose that a server receives requests from a very large number of
// clients, and that we want to detect the clients sending a large fraction of
// the requests, without keeping a counter for every client.
//
// First, we choose the parameters of the sketch: we want each estimate to be
// within 0.1% of the total number of requests with probability 99%:
// ```
        const bsl::size_t width = bdlsk::CountMinSketch<int>::widthForEpsilon(
                                                                        0.001);
        const int         depth = bdlsk::CountMinSketch<int>::depthForDelta(
                                                                         0.01);

        ASSERT(2719 == width);
        ASSERT(5    == depth);
// ```
// Then, we create the sketch, and record a stream of 100,000 requests, in
// which client 7 sends 10% of the requests, client 42 sends 5%, and the other
// requests come from 20,000 other clients, each sending about 4 requests:
// ```
        bslma::TestAllocator oa("object");

        bdlsk::CountMinSketch<int> requests(width, depth, &oa);

        for (int i = 0; i < 100000; ++i) {
            const int client = 0 == i % 10 ? 7
                             : 1 == i % 20 ? 42
                             : 1000 + i % 20000;
            requests.increment(client);
        }
        ASSERT(100000 == requests.totalCount());
// ```
// Next, we observe that the estimated counts of the two heavy clients are at
// least their true counts, and within 0.1% of the total of their true counts
// (100 requests):
// ```
        ASSERT(10000 <= requests.estimate(7));
        ASSERT(10100 >= requests.estimate(7));
        ASSERT( 5000 <= requests.estimate(42));
        ASSERT( 5100 >= requests.estimate(42));
// ```
// Now, we observe that the estimated count of a client that sent no request
// is small:
// ```
        ASSERT(100 >= requests.estimate(999));
// ```
// Finally, we observe that the sketch uses about 53 KiB (32-bit counters),
// whatever the number of clients:
// ```
        ASSERT(width * depth * sizeof(bsl::uint32_t) == requests.numBytes());
        ASSERT(requests.numBytes() ==
                                 static_cast<bsl::size_t>(oa.numBytesInUse()));
// ```
//
///Example 2: Combining and Aging Sketches
///- - - - - - - - - - - - - - - - - - - -
// Suppose that two threads each count the words of half of a document in
// their own sketch, and that we want the counts for the whole document.
// Because the sketches have the same parameters (including the seed), we can
// merge them.
//
// First, we create two sketches having the same parameters, using 16-bit
// counters, and count the words of each half:
// ```
        typedef bdlsk::CountMinSketch<bsl::string, 16> WordSketch;

        const bsl::uint64_t seed = 0x5eedULL;

        WordSketch firstHalf(1024, 4, seed, &oa);
        WordSketch secondHalf(1024, 4, seed, &oa);

        firstHalf.increment("the", 3);
        firstHalf.increment("sketch");
        secondHalf.increment("the", 2);
        secondHalf.increment("counter", 4);
// ```
// Then, we merge the second sketch into the first:
// ```
        firstHalf.merge(secondHalf);
        ASSERT(10 == firstHalf.totalCount());
// ```
// Next, we observe that the merged sketch has the same value as a sketch that
// counted the whole document:
// ```
        WordSketch whole(1024, 4, seed, &oa);
        whole.increment("the", 5);
        whole.increment("sketch");
        whole.increment("counter", 4);

        ASSERT(whole == firstHalf);
        ASSERT(5 <= whole.estimate("the"));
// ```
// Finally, we age the counts, so that older words count half as much as new
// ones:
// ```
        whole.halve();
        ASSERT(5 == whole.totalCount());
        ASSERT(2 <= whole.estimate("the"));
        ASSERT(2 <= whole.estimate("counter"));
// ```
      } break;
      case 16: {
        // --------------------------------------------------------------------
        // ERROR BOUND
        //
        // Concerns:
        // 1. For fixed seeds and inputs, the fraction of keys whose estimate
        //    exceeds the true count by more than `epsilon() * totalCount()`
        //    is at most `delta()`.
        //
        // 2. Conservative update never gives larger estimates than the
        //    standard update for the same stream.
        //
        // 3. The sketch works with other counter types and hashing
        //    algorithms (e.g., `bslh::SipHashAlgorithm`, `bsl::string`
        //    keys).
        //
        // Plan:
        // 1. For several shapes and seeds, apply a fixed pseudo-random stream
        //    to a sketch, compare every estimate with an exact `bsl::map`
        //    model, and count the keys over the bound.  (C-1)
        //
        // 2. Apply the same stream with `incrementConservative` to another
        //    sketch, and compare estimates.  (C-2)
        //
        // 3. Repeat with `CountMinSketch<bsl::string, 16,
        //    bslh::SipHashAlgorithm>`.  (C-3)
        //
        // Testing:
        //   CONCERN: The error bound holds for fixed seeds and inputs.
        //   CONCERN: The sketch works with other counter types and algorithms.
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "ERROR BOUND" << endl
                          << "===========" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        static const struct {
            int         d_line;
            bsl::size_t d_width;
            int         d_depth;
            int         d_numKeys;
        } DATA[] = {
            { L_,   50, 1,  2000 },
            { L_,  100, 2,  5000 },
            { L_,  272, 3, 10000 },
            { L_, 1000, 5, 20000 },
            { L_, 2719, 5,  1000 },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int         LINE     = DATA[ti].d_line;
            const bsl::size_t W        = DATA[ti].d_width;
            const int         D        = DATA[ti].d_depth;
            const int         NUM_KEYS = DATA[ti].d_numKeys;

            for (int si = 0; si < NUM_SEEDS; ++si) {
                const Uint64 SEED = SEEDS[si];

                Obj                   mX(W, D, SEED, &oa);
                const Obj&            X = mX;
                Obj                   mC(W, D, SEED, &oa);
                const Obj&            C = mC;
                bsl::map<int, Uint64> model(&scratch);

                applyUpdates(&mX, 50000, NUM_KEYS, 3, SEED + 1, false, &model);
                applyUpdates(&mC, 50000, NUM_KEYS, 3, SEED + 1, true);

                ASSERTV(LINE, X.totalCount() == C.totalCount());

                const double BOUND = X.epsilon()
                                   * static_cast<double>(X.totalCount());
                int          numOver = 0;
                double       sumErr  = 0;
                double       sumErrC = 0;
                for (bsl::map<int, Uint64>::const_iterator it = model.begin();
                                                           it != model.end();
                                                           ++it) {
                    const Uint64 EST  = X.estimate(it->first);
                    const Uint64 ESTC = C.estimate(it->first);

                    ASSERTV(LINE, si, it->first, it->second <= EST);
                    ASSERTV(LINE, si, it->first, it->second <= ESTC);
                    ASSERTV(LINE, si, it->first, ESTC <= EST);

                    if (static_cast<double>(EST - it->second) > BOUND) {
                        ++numOver;
                    }
                    sumErr  += static_cast<double>(EST  - it->second);
                    sumErrC += static_cast<double>(ESTC - it->second);
                }
                const double FRACTION = static_cast<double>(numOver)
                                      / static_cast<double>(model.size());

                if (veryVerbose) {
                    P_(LINE) P_(si) P_(FRACTION) P_(X.delta())
                    P_(sumErr / static_cast<double>(model.size()))
                    P(sumErrC / static_cast<double>(model.size()))
                }
                ASSERTV(LINE, si, FRACTION, X.delta(), FRACTION <= X.delta());
                ASSERTV(LINE, si, sumErrC <= sumErr);
            }
        }

        if (verbose) cout << "\tOther counter types and algorithms." << endl;
        {
            typedef bdlsk::CountMinSketch<bsl::string,
                                          16,
                                          bslh::SipHashAlgorithm> SObj;

            SObj mX(500, 4, 77, &oa);  const SObj& X = mX;

            bsl::map<bsl::string, Uint64> model(&scratch);
            Uint64                        state = 9;
            for (int i = 0; i < 20000; ++i) {
                bsl::ostringstream oss(&scratch);
                oss << "key" << (nextRandom(&state) % 3000);
                mX.increment(oss.str());
                ++model[oss.str()];
            }
            ASSERT(20000 == X.totalCount());

            int numOver = 0;
            for (bsl::map<bsl::string, Uint64>::const_iterator it =
                                                                model.begin();
                                                           it != model.end();
                                                           ++it) {
                const Uint64 EST = X.estimate(it->first);
                ASSERTV(it->first, it->second <= EST);
                if (static_cast<double>(EST - it->second)
                                > X.epsilon() * 20000.0) {
                    ++numOver;
                }
            }
            ASSERTV(numOver, numOver <= X.delta() * 3000);
        }
      } break;
      case 15: {
        // --------------------------------------------------------------------
        // CLASS METHODS
        //
        // Concerns:
        // 1. `widthForEpsilon(e)` returns `ceil(e / epsilon)`.
        //
        // 2. `depthForDelta(d)` returns `ceil(ln(1 / delta))`, and at least
        //    1.
        //
        // 3. A sketch created with these parameters reports an `epsilon()`
        //    and `delta()` no greater than the requested values.
        //
        // 4. Precondition violations are detected.
        //
        // 5. `maxValue()` returns `2^BITS - 1` for every counter width.
        //
        // Plan:
        // 1. Use a table of inputs and expected results.  (C-1..3)
        //
        // 2. Verify defensive checks with `bsls::AssertTestHandlerGuard`.
        //    (C-4)
        //
        // 3. Check `maxValue()` for widths 1, 4, 6, 8, 16, 32, 63, and 64.
        //    (C-5)
        //
        // Testing:
        //   static int depthForDelta(double delta);
        //   static uint64_t maxValue();
        //   static size_t widthForEpsilon(double epsilon);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "CLASS METHODS" << endl
                          << "=============" << endl;

        static const struct {
            int         d_line;
            double      d_epsilon;
            bsl::size_t d_width;
        } WDATA[] = {
            { L_, 100.0,          1 },
            { L_,   3.0,          1 },
            { L_,   2.7,          2 },
            { L_,   1.0,          3 },
            { L_,   0.1,         28 },
            { L_,   0.01,       272 },
            { L_,   0.001,     2719 },
            { L_,   0.0001,   27183 },
            { L_,   1e-6,   2718282 },
        };
        const int NUM_WDATA = sizeof WDATA / sizeof *WDATA;

        for (int ti = 0; ti < NUM_WDATA; ++ti) {
            const int         LINE = WDATA[ti].d_line;
            const double      EPS  = WDATA[ti].d_epsilon;
            const bsl::size_t EXP  = WDATA[ti].d_width;

            const bsl::size_t W = Obj::widthForEpsilon(EPS);
            ASSERTV(LINE, W, EXP, EXP == W);

            const Obj X(W, 1, &scratch);
            ASSERTV(LINE, X.epsilon() <= EPS);
        }

        static const struct {
            int    d_line;
            double d_delta;
            int    d_depth;
        } DDATA[] = {
            { L_, 0.999,   1 },
            { L_, 0.5,     1 },
            { L_, 0.3,     2 },
            { L_, 0.1,     3 },
            { L_, 0.05,    3 },
            { L_, 0.01,    5 },
            { L_, 0.001,   7 },
            { L_, 1e-6,   14 },
            { L_, 1e-300, 691 },
        };
        const int NUM_DDATA = sizeof DDATA / sizeof *DDATA;

        for (int ti = 0; ti < NUM_DDATA; ++ti) {
            const int    LINE  = DDATA[ti].d_line;
            const double DELTA = DDATA[ti].d_delta;
            const int    EXP   = DDATA[ti].d_depth;

            const int D = Obj::depthForDelta(DELTA);
            ASSERTV(LINE, D, EXP, EXP == D);

            const Obj X(1, D, &scratch);
            ASSERTV(LINE, X.delta() <= DELTA);
        }

        if (verbose) cout << "\tMaximum counter values." << endl;
        {
            ASSERT(1 == (bdlsk::CountMinSketch<int, 1>::maxValue()));
            ASSERT(15 == Obj4::maxValue());
            ASSERT(63 == (bdlsk::CountMinSketch<int, 6>::maxValue()));
            ASSERT(255 == Obj8::maxValue());
            ASSERT(65535 == (bdlsk::CountMinSketch<int, 16>::maxValue()));
            ASSERT(0xffffffffULL == Obj::maxValue());
            ASSERT(0x7fffffffffffffffULL ==
                              (bdlsk::CountMinSketch<int, 63>::maxValue()));
            ASSERT(~Uint64(0) == Obj64::maxValue());
        }

        if (verbose) cout << "\tNegative testing." << endl;
        {
            bsls::AssertTestHandlerGuard hG;

            ASSERT_FAIL(Obj::widthForEpsilon(0));
            ASSERT_FAIL(Obj::widthForEpsilon(-1));
            ASSERT_FAIL(Obj::widthForEpsilon(1e-300));
            ASSERT_PASS(Obj::widthForEpsilon(1e-9));

            ASSERT_FAIL(Obj::depthForDelta(0));
            ASSERT_FAIL(Obj::depthForDelta(1));
            ASSERT_FAIL(Obj::depthForDelta(-0.5));
            ASSERT_PASS(Obj::depthForDelta(0.5));
        }
      } break;
      case 14: {
        // --------------------------------------------------------------------
        // HALVE AND CLEAR
        //
        // Concerns:
        // 1. `halve` divides every counter and the total count by 2,
        //    rounding down, and estimates of halved true counts remain
        //    lower bounds.
        //
        // 2. `clear` sets every counter and the total count to 0, keeps the
        //    width, depth, seed, and allocated memory.
        //
        // 3. Neither allocates, and both work on a sketch having no
        //    counters.
        //
        // 4. A saturated counter is halved like any other.
        //
        // Plan:
        // 1. For several shapes, apply pseudo-random updates, copy the
        //    sketch, halve it, and compare every counter with the copy.
        //    Verify against a halved model.  (C-1)
        //
        // 2. Clear the sketch and verify its counters, attributes, and
        //    memory use.  (C-2)
        //
        // 3. Apply both to sketches with and without counters, monitoring
        //    the allocator.  (C-3)
        //
        // 4. Saturate a counter of an 8-bit sketch and halve it.  (C-4)
        //
        // Testing:
        //   void clear();
        //   void halve();
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "HALVE AND CLEAR" << endl
                          << "===============" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        for (int ti = 0; ti < NUM_SHAPES; ++ti) {
            const int         LINE = SHAPES[ti].d_line;
            const bsl::size_t W    = SHAPES[ti].d_width;
            const int         D    = SHAPES[ti].d_depth;

            Obj mX(W, D, 3, &oa);  const Obj& X = mX;

            bsl::map<int, Uint64> model(&scratch);
            applyUpdates(&mX, 300, 50, 7, 11, false, &model);

            const Obj Y(X, &oa);
            mX.halve();

            ASSERTV(LINE, Y.totalCount() / 2 == X.totalCount());
            for (int r = 0; r < D; ++r) {
                for (bsl::size_t c = 0; c < W; ++c) {
                    ASSERTV(LINE, r, c,
                            Y.counter(r, c) / 2 == X.counter(r, c));
                }
            }
            for (bsl::map<int, Uint64>::iterator it = model.begin();
                                                 it != model.end();
                                                 ++it) {
                it->second /= 2;
            }
            verifyNoUndercount(LINE, X, model);

            const bsls::Types::Int64 BYTES = oa.numBytesInUse();

            mX.clear();
            ASSERTV(LINE, 0 == X.totalCount());
            ASSERTV(LINE, W == X.width());
            ASSERTV(LINE, D == X.depth());
            ASSERTV(LINE, 3 == X.seed());
            ASSERTV(LINE, allCountersZero(X));
            ASSERTV(LINE, BYTES == oa.numBytesInUse());
            ASSERTV(LINE, 0 == X.estimate(1));

            const Obj Z(W, D, 3, &oa);
            ASSERTV(LINE, Z == X);
        }

        if (verbose) cout << "\tNo allocation; no counters." << endl;
        {
            Obj mX(10, 3, &oa);  const Obj& X = mX;
            Obj mN(&oa);         const Obj& N = mN;

            const Obj EX(10, 3, &oa);
            const Obj EN(&oa);

            mX.increment(4, 9);
            mN.increment(4, 9);

            bslma::TestAllocatorMonitor oam(&oa);

            mX.halve();
            ASSERT(4 == X.totalCount());
            ASSERT(4 == X.estimate(4));
            mX.clear();
            ASSERT(0 == X.totalCount());
            ASSERT(EX == X);

            mN.halve();
            ASSERT(4 == N.totalCount());
            ASSERT(4 == N.estimate(4));
            mN.clear();
            ASSERT(0 == N.totalCount());
            ASSERT(EN == N);

            ASSERT(oam.isTotalSame());
        }

        if (verbose) cout << "\tSaturated counters." << endl;
        {
            Obj8 mX(4, 2, &oa);  const Obj8& X = mX;

            ASSERT(255 == mX.increment(1, 1000));
            ASSERT(1000 == X.totalCount());
            mX.halve();
            ASSERT(127 == X.estimate(1));
            ASSERT(500 == X.totalCount());
            mX.increment(1, 1);
            ASSERT(128 == X.estimate(1));
        }
      } break;
      case 13: {
        // --------------------------------------------------------------------
        // MERGE
        //
        // Concerns:
        // 1. Merging two sketches built by `increment` gives the same value
        //    as one sketch that received both streams.
        //
        // 2. Merging allocates no memory, whatever the allocators of the
        //    two sketches.
        //
        // 3. Two sketches having no counters can be merged: the total
        //    counts are added.
        //
        // 4. A sketch can be merged with itself (aliasing): every counter and
        //    the total count double.
        //
        // 5. Counters and the total count saturate.
        //
        // 6. Merging sketches having different width, depth, or seed is
        //    detected in appropriate build modes.
        //
        // Plan:
        // 1. For several shapes and seeds, split a stream between two
        //    sketches, merge, and compare with a sketch that saw it all.
        //    (C-1)
        //
        // 2. Merge sketches having different allocators, monitoring both.
        //    (C-2)
        //
        // 3. Merge default-constructed sketches.  (C-3)
        //
        // 4. Merge a sketch with itself and compare with a merge of a copy.
        //    (C-4)
        //
        // 5. Merge 8-bit sketches with large counts, and 64-bit sketches with
        //    total counts near the maximum.  (C-5)
        //
        // 6. Verify defensive checks with `bsls::AssertTestHandlerGuard`.
        //    (C-6)
        //
        // Testing:
        //   void merge(const CountMinSketch& other);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "MERGE" << endl
                          << "=====" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        for (int ti = 0; ti < NUM_SHAPES; ++ti) {
            const int         LINE = SHAPES[ti].d_line;
            const bsl::size_t W    = SHAPES[ti].d_width;
            const int         D    = SHAPES[ti].d_depth;

            for (int si = 0; si < NUM_SEEDS; ++si) {
                const Uint64 SEED = SEEDS[si];

                Obj mA(W, D, SEED, &oa);  const Obj& A = mA;
                Obj mB(W, D, SEED, &oa);  const Obj& B = mB;
                Obj mE(W, D, SEED, &oa);  const Obj& E = mE;

                applyUpdates(&mA, 100, 40, 5, 21);
                applyUpdates(&mB, 150, 40, 5, 22);
                applyUpdates(&mE, 100, 40, 5, 21);
                applyUpdates(&mE, 150, 40, 5, 22);

                const Obj BB(B, &oa);

                mA.merge(B);
                ASSERTV(LINE, si, E == A);
                ASSERTV(LINE, si, BB == B);

                // Aliasing.

                Obj mF(E, &oa);  const Obj& F = mF;
                mF.merge(E);
                mE.merge(E);
                ASSERTV(LINE, si, F == E);
                ASSERTV(LINE, si, 500 <= E.totalCount());
                for (int r = 0; r < D; ++r) {
                    ASSERTV(LINE, si, 2 * rowSum(A, r) == rowSum(E, r));
                }
            }
        }

        if (verbose) cout << "\tAllocators; no counters." << endl;
        {
            bslma::TestAllocator za("other", veryVeryVeryVerbose);

            Obj mX(20, 3, 5, &oa);  const Obj& X = mX;
            Obj mY(20, 3, 5, &za);  const Obj& Y = mY;

            mY.increment(3, 4);
            mY.increment(9, 2);
            {
                bslma::TestAllocatorMonitor oam(&oa), zam(&za);

                mX.merge(Y);
                ASSERT(Y == X);
                mX.merge(X);                                     // aliased
                ASSERT(12 == X.totalCount());
                ASSERT(oam.isTotalSame());
                ASSERT(zam.isTotalSame());
            }

            Obj mN(&oa);  const Obj& N = mN;
            Obj mM(&za);  const Obj& M = mM;

            mN.increment(1, 3);
            mM.increment(2, 4);
            {
                bslma::TestAllocatorMonitor oam(&oa), zam(&za);

                mN.merge(M);
                ASSERT(7 == N.totalCount());
                ASSERT(7 == N.estimate(5));
                mN.merge(N);                                     // aliased
                ASSERT(14 == N.totalCount());
                ASSERT(oam.isTotalSame());
                ASSERT(zam.isTotalSame());
            }
        }

        if (verbose) cout << "\tSaturation." << endl;
        {
            Obj8 mX(4, 2, &oa);  const Obj8& X = mX;
            Obj8 mY(4, 2, &oa);  const Obj8& Y = mY;

            mX.increment(1, 200);
            mY.increment(1, 100);
            mX.merge(Y);
            ASSERT(255 == X.estimate(1));
            ASSERT(300 == X.totalCount());

            Obj64 mA(4, 2, &oa);  const Obj64& A = mA;
            mA.increment(1, ~Uint64(0) - 5);
            mA.merge(A);
            ASSERT(~Uint64(0) == A.totalCount());
            ASSERT(~Uint64(0) == A.estimate(1));
        }

        if (verbose) cout << "\tNegative testing." << endl;
        {
            bsls::AssertTestHandlerGuard hG;

            Obj mX(10, 3, 1, &oa);

            const Obj SAME(10, 3, 1, &oa);
            const Obj W2(11, 3, 1, &oa);
            const Obj D2(10, 4, 1, &oa);
            const Obj S2(10, 3, 2, &oa);

            ASSERT_PASS(mX.merge(SAME));
            ASSERT_FAIL(mX.merge(W2));
            ASSERT_FAIL(mX.merge(D2));
            ASSERT_FAIL(mX.merge(S2));
            ASSERT_FAIL(mX.merge(Obj(&oa)));

            Obj mN(&oa);
            ASSERT_PASS(mN.merge(Obj(&oa)));
            ASSERT_FAIL(mN.merge(SAME));
        }
      } break;
      case 12: {
        // --------------------------------------------------------------------
        // INCREMENT CONSERVATIVE
        //
        // Concerns:
        // 1. `incrementConservative` adds the count to the total count,
        //    and sets each counter of the key to the maximum of its value and
        //    the previous estimate plus the count; other counters are
        //    unchanged.
        //
        // 2. It returns the new estimate of the key, which is the previous
        //    estimate plus the count.
        //
        // 3. Estimates never undercount, including when conservative and
        //    standard updates are mixed.
        //
        // 4. A count of 0 changes nothing, and no update allocates memory.
        //
        // 5. On a sketch having no counters, only the total count changes,
        //    and the estimate is `min(totalCount(), maxValue())`.
        //
        // 6. Counters saturate.
        //
        // Plan:
        // 1. For several shapes, apply pseudo-random conservative updates,
        //    verifying each against the previous state counter by counter.
        //    (C-1,2)
        //
        // 2. Mix both kinds of update and compare with a `bsl::map` model.
        //    (C-3)
        //
        // 3. Monitor the allocator while updating sketches with and without
        //    counters.  (C-4,5)
        //
        // 4. Saturate 4-, 8-, and 64-bit sketches.  (C-6)
        //
        // Testing:
        //   uint64_t incrementConservative(const KEY& key, uint64_t c = 1);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "INCREMENT CONSERVATIVE" << endl
                          << "======================" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        for (int ti = 0; ti < NUM_SHAPES; ++ti) {
            const int         LINE = SHAPES[ti].d_line;
            const bsl::size_t W    = SHAPES[ti].d_width;
            const int         D    = SHAPES[ti].d_depth;

            Obj mX(W, D, 8, &oa);  const Obj& X = mX;

            Uint64 state = 1;
            for (int i = 0; i < 200; ++i) {
                const int    KEY   = static_cast<int>(nextRandom(&state) % 30);
                const Uint64 COUNT = 1 + nextRandom(&state) % 4;

                const Obj    Y(X, &oa);
                const Uint64 OLD = Y.estimate(KEY);

                const Uint64 RESULT = mX.incrementConservative(KEY, COUNT);
                ASSERTV(LINE, i, OLD + COUNT == RESULT);
                ASSERTV(LINE, i, RESULT == X.estimate(KEY));
                ASSERTV(LINE, i, Y.totalCount() + COUNT == X.totalCount());

                // Exactly the counters of `KEY` below the target change, and
                // they become the target.  A key's counters are the cells
                // whose value changes under a standard increment.

                Obj mZ(Y, &oa);  const Obj& Z = mZ;
                mZ.increment(KEY, 1);
                for (int r = 0; r < D; ++r) {
                    for (bsl::size_t c = 0; c < W; ++c) {
                        const bool   OF_KEY = Z.counter(r, c)
                                                         != Y.counter(r, c);
                        const Uint64 BEFORE = Y.counter(r, c);
                        const Uint64 AFTER  = X.counter(r, c);
                        if (OF_KEY) {
                            ASSERTV(LINE, i, r, c,
                                    (BEFORE < RESULT ? RESULT : BEFORE)
                                                                   == AFTER);
                        }
                        else {
                            ASSERTV(LINE, i, r, c, BEFORE == AFTER);
                        }
                    }
                }
            }
        }

        if (verbose) cout << "\tMixed updates." << endl;
        {
            for (int ti = 0; ti < NUM_SHAPES; ++ti) {
                const int         LINE = SHAPES[ti].d_line;
                const bsl::size_t W    = SHAPES[ti].d_width;
                const int         D    = SHAPES[ti].d_depth;

                Obj mX(W, D, &oa);  const Obj& X = mX;

                bsl::map<int, Uint64> model(&scratch);
                applyUpdates(&mX, 200, 60, 9, 31, true,  &model);
                applyUpdates(&mX, 200, 60, 9, 32, false, &model);
                applyUpdates(&mX, 200, 60, 9, 33, true,  &model);
                verifyNoUndercount(LINE, X, model);
                ASSERTV(LINE, 600 <= X.totalCount());
            }
        }

        if (verbose) cout << "\tNo allocation; no counters." << endl;
        {
            Obj  mX(30, 4, &oa);  const Obj&  X = mX;
            Obj  mN(&oa);         const Obj&  N = mN;
            Obj4 mF(&oa);         const Obj4& F = mF;

            bslma::TestAllocatorMonitor oam(&oa);

            ASSERT(0 == mX.incrementConservative(5, 0));
            ASSERT(0 == X.totalCount());
            ASSERT(3 == mX.incrementConservative(5, 3));
            ASSERT(3 == X.totalCount());
            ASSERT(3 == mX.incrementConservative(5, 0));
            ASSERT(5 == mX.incrementConservative(5, 2));

            ASSERT(0 == mN.incrementConservative(5, 0));
            ASSERT(3 == mN.incrementConservative(5, 3));
            ASSERT(5 == mN.incrementConservative(6, 2));
            ASSERT(5 == N.estimate(7));
            ASSERT(5 == N.totalCount());

            ASSERT(10 == mF.incrementConservative(5, 10));
            ASSERT(15 == mF.incrementConservative(5, 10));
            ASSERT(15 == F.estimate(7));
            ASSERT(20 == F.totalCount());

            ASSERT(oam.isTotalSame());
        }

        if (verbose) cout << "\tSaturation." << endl;
        {
            Obj8 mX(4, 2, &oa);  const Obj8& X = mX;
            ASSERT(200 == mX.incrementConservative(1, 200));
            ASSERT(255 == mX.incrementConservative(1, 200));
            ASSERT(255 == X.estimate(1));
            ASSERT(400 == X.totalCount());

            Obj4 mF(4, 2, &oa);  const Obj4& F = mF;
            ASSERT(14 == mF.incrementConservative(1, 14));
            ASSERT(15 == mF.incrementConservative(1, 1));
            ASSERT(15 == mF.incrementConservative(1, 1));
            ASSERT(15 == F.estimate(1));
            ASSERT(16 == F.totalCount());
            ASSERT(15 == mF.incrementConservative(2, ~Uint64(0)));
            ASSERT(~Uint64(0) == F.totalCount());

            Obj64 mY(4, 2, &oa);  const Obj64& Y = mY;
            mY.incrementConservative(1, ~Uint64(0) - 1);
            ASSERT(~Uint64(0) == mY.incrementConservative(1, 2));
            ASSERT(~Uint64(0) == Y.totalCount());
        }
      } break;
      case 11: {
        // --------------------------------------------------------------------
        // MOVE-ASSIGNMENT OPERATOR
        //
        // Concerns:
        // 1. The assigned-to object gets the value of the source, and keeps
        //    its allocator.
        //
        // 2. If the allocators are the same, no memory is allocated, and the
        //    source is left having no counters (width and depth 0), a total
        //    count of 0, the same seed, and no memory.
        //
        // 3. If the allocators differ, the source is unchanged, and the
        //    operation is exception-neutral with the strong guarantee.
        //
        // 4. Self-assignment is a no-op.
        //
        // 5. The operator returns a reference to `*this`.
        //
        // Plan:
        // 1. For all pairs of shapes (and filled/unfilled states), move-assign
        //    with the same and with different allocators, and verify.
        //    (C-1..3,5)
        //
        // 2. Move-assign an object to itself.  (C-4)
        //
        // Testing:
        //   CountMinSketch& operator=(MovableRef<CountMinSketch> rhs);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "MOVE-ASSIGNMENT OPERATOR" << endl
                          << "========================" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other",  veryVeryVeryVerbose);

        for (int ti = 0; ti < NUM_SHAPES; ++ti) {
            const bsl::size_t W1 = SHAPES[ti].d_width;
            const int         D1 = SHAPES[ti].d_depth;

            for (int tj = 0; tj < NUM_SHAPES; ++tj) {
                const bsl::size_t W2 = SHAPES[tj].d_width;
                const int         D2 = SHAPES[tj].d_depth;

                for (int fill = 0; fill < 4; ++fill) {
                    Obj mZ(W2, D2, 7, &oa);  const Obj& Z = mZ;
                    if (fill & 1) {
                        applyUpdates(&mZ, 20, 10, 3, tj);
                    }

                    // Same allocator.
                    {
                        Obj mX(W1, D1, 1, &oa);  const Obj& X = mX;
                        if (fill & 2) {
                            applyUpdates(&mX, 20, 10, 3, ti);
                        }
                        Obj mS(Z, &oa);  const Obj& S = mS;

                        bslma::TestAllocatorMonitor oam(&oa);

                        Obj *mR = &(mX = MoveUtil::move(mS));
                        ASSERTV(ti, tj, fill, mR == &mX);
                        ASSERTV(ti, tj, fill, Z == X);
                        ASSERTV(ti, tj, fill, &oa == X.get_allocator());
                        ASSERTV(ti, tj, fill, oam.isTotalSame());
                        ASSERTV(ti, tj, fill, 0 == S.width());
                        ASSERTV(ti, tj, fill, 0 == S.depth());
                        ASSERTV(ti, tj, fill, 7 == S.seed());
                        ASSERTV(ti, tj, fill, 0 == S.totalCount());
                        ASSERTV(ti, tj, fill, 0 == S.numBytes());
                        ASSERTV(ti, tj, fill, Obj(&oa) != S);
                    }

                    // Different allocators.
                    {
                        Obj mX(W1, D1, 1, &oa);  const Obj& X = mX;
                        if (fill & 2) {
                            applyUpdates(&mX, 20, 10, 3, ti);
                        }
                        const Obj XX(X, &oa);
                        Obj       mS(Z, &za);  const Obj& S = mS;

                        bslma::TestAllocatorMonitor zam(&za);

                        BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                            ASSERTV(ti, tj, fill, XX == X);

                            Obj *mR = &(mX = MoveUtil::move(mS));
                            ASSERTV(ti, tj, fill, mR == &mX);
                        } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                        ASSERTV(ti, tj, fill, Z == X);
                        ASSERTV(ti, tj, fill, Z == S);
                        ASSERTV(ti, tj, fill, &oa == X.get_allocator());
                        ASSERTV(ti, tj, fill, zam.isTotalSame());
                    }
                }
            }
        }

        if (verbose) cout << "\tSelf-assignment." << endl;
        {
            Obj mX(10, 3, 2, &oa);  const Obj& X = mX;
            applyUpdates(&mX, 30, 10, 3, 5);
            const Obj XX(X, &oa);

            bslma::TestAllocatorMonitor oam(&oa);

            Obj *mR = &(mX = MoveUtil::move(mX));
            ASSERT(mR == &mX);
            ASSERT(XX == X);
            ASSERT(oam.isTotalSame());
        }
      } break;
      case 10: {
        // --------------------------------------------------------------------
        // MOVE CONSTRUCTORS
        //
        // Concerns:
        // 1. The new object has the value of the source.
        //
        // 2. The move constructor without an allocator uses the source's
        //    allocator, allocates nothing, and leaves the source having no
        //    counters (width and depth 0), a total count of 0, the same
        //    seed, and no memory.
        //
        // 3. The extended move constructor with the same allocator behaves as
        //    in C-2; with a different allocator, the source is unchanged, the
        //    new object allocates from its own allocator only, and the
        //    operation is exception-neutral.
        //
        // 4. The moved-from object is usable.
        //
        // Plan:
        // 1. For each shape, filled and unfilled, move-construct in each
        //    configuration and verify value, allocators, and memory.
        //    (C-1..3)
        //
        // 2. Update, assign to, and compare the moved-from object.  (C-4)
        //
        // Testing:
        //   CountMinSketch(MovableRef<CountMinSketch> original);
        //   CountMinSketch(MovableRef<CountMinSketch> original, const A& a);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "MOVE CONSTRUCTORS" << endl
                          << "=================" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other",  veryVeryVeryVerbose);

        for (int ti = 0; ti < NUM_SHAPES; ++ti) {
            const int         LINE = SHAPES[ti].d_line;
            const bsl::size_t W    = SHAPES[ti].d_width;
            const int         D    = SHAPES[ti].d_depth;

            for (int fill = 0; fill < 2; ++fill) {
                for (char cfg = 'a'; cfg <= 'c'; ++cfg) {
                    Obj mS(W, D, 9, &oa);  const Obj& S = mS;
                    if (fill) {
                        applyUpdates(&mS, 30, 10, 3, ti);
                    }
                    const Obj SS(S, &za);

                    bslma::TestAllocatorMonitor oam(&oa), zam(&za);

                    Obj *objPtr = 0;
                    switch (cfg) {
                      case 'a': {
                        objPtr = new (za) Obj(MoveUtil::move(mS));
                      } break;
                      case 'b': {
                        objPtr = new (za) Obj(MoveUtil::move(mS), &oa);
                      } break;
                      case 'c': {
                        BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(za) {
                            ASSERTV(LINE, SS == S);
                            objPtr = new (za) Obj(MoveUtil::move(mS), &za);
                        } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
                      } break;
                    }
                    const Obj& X = *objPtr;

                    ASSERTV(LINE, cfg, SS == X);
                    if ('c' == cfg) {
                        ASSERTV(LINE, cfg, &za == X.get_allocator());
                        ASSERTV(LINE, cfg, SS == S);
                        ASSERTV(LINE, cfg, oam.isTotalSame());
                    }
                    else {
                        ASSERTV(LINE, cfg, &oa == X.get_allocator());
                        ASSERTV(LINE, cfg, oam.isTotalSame());
                        ASSERTV(LINE, cfg, 0 == S.totalCount());
                        ASSERTV(LINE, cfg, 0 == S.width());
                        ASSERTV(LINE, cfg, 0 == S.depth());
                        ASSERTV(LINE, cfg, 9 == S.seed());
                        ASSERTV(LINE, cfg, 0 == S.numBytes());
                        ASSERTV(LINE, cfg, &oa == S.get_allocator());

                        // The moved-from object is usable.

                        mS.increment(4, 2);
                        ASSERTV(LINE, cfg, 2 == S.estimate(4));
                        ASSERTV(LINE, cfg, 2 == S.estimate(5));
                        ASSERTV(LINE, cfg, 2 == S.totalCount());
                        mS = SS;
                        ASSERTV(LINE, cfg, SS == S);
                    }

                    za.deleteObject(objPtr);
                }
            }
        }

        if (verbose) cout << "\tNo memory is held by the source." << endl;
        {
            Obj mS(100, 5, &oa);
            mS.increment(1);
            ASSERT(1 == oa.numBlocksInUse());

            Obj mX(MoveUtil::move(mS));
            ASSERT(1 == oa.numBlocksInUse());
            ASSERT(0 == mS.numBytes());

            Obj mY(MoveUtil::move(mX), &oa);
            ASSERT(1 == oa.numBlocksInUse());
            ASSERT(0 == mX.numBytes());
            ASSERT(1 == mY.estimate(1));
        }
      } break;
      case 9: {
        // --------------------------------------------------------------------
        // COPY-ASSIGNMENT OPERATOR
        //
        // Concerns:
        // 1. The assigned-to object gets the value of the source, which is
        //    unchanged, and keeps its allocator.
        //
        // 2. No memory is allocated when both objects have the same number
        //    of counters; otherwise memory comes from the object allocator
        //    only.
        //
        // 3. The operation is exception-neutral with the strong guarantee.
        //
        // 4. Self-assignment is a no-op.
        //
        // 5. The operator returns a reference to `*this`.
        //
        // Plan:
        // 1. For all pairs of shapes, filled and unfilled, assign and verify
        //    the value, the allocators, and memory use, inside
        //    `BSLMA_TESTALLOCATOR_EXCEPTION_TEST_*`.  (C-1..3,5)
        //
        // 2. Assign an object to itself.  (C-4)
        //
        // 3. Assign sketches having no counters to sketches having counters,
        //    and vice versa.  (C-1,2)
        //
        // Testing:
        //   CountMinSketch& operator=(const CountMinSketch& rhs);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "COPY-ASSIGNMENT OPERATOR" << endl
                          << "========================" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other",  veryVeryVeryVerbose);

        for (int ti = 0; ti < NUM_SHAPES; ++ti) {
            const bsl::size_t W1 = SHAPES[ti].d_width;
            const int         D1 = SHAPES[ti].d_depth;

            for (int tj = 0; tj < NUM_SHAPES; ++tj) {
                const bsl::size_t W2 = SHAPES[tj].d_width;
                const int         D2 = SHAPES[tj].d_depth;

                for (int fill = 0; fill < 4; ++fill) {
                    Obj mZ(W2, D2, 7, &za);  const Obj& Z = mZ;
                    if (fill & 1) {
                        applyUpdates(&mZ, 20, 10, 3, tj);
                    }
                    const Obj ZZ(Z, &za);

                    Obj mX(W1, D1, 1, &oa);  const Obj& X = mX;
                    if (fill & 2) {
                        applyUpdates(&mX, 20, 10, 3, ti);
                    }
                    const Obj XX(X, &za);

                    const bool SAME_SIZE = W1 * D1 == W2 * D2;

                    bslma::TestAllocatorMonitor oam(&oa), zam(&za);

                    BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                        ASSERTV(ti, tj, fill, XX == X);

                        Obj *mR = &(mX = Z);
                        ASSERTV(ti, tj, fill, mR == &mX);
                    } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                    ASSERTV(ti, tj, fill, ZZ == X);
                    ASSERTV(ti, tj, fill, ZZ == Z);
                    ASSERTV(ti, tj, fill, &oa == X.get_allocator());
                    ASSERTV(ti, tj, fill, &za == Z.get_allocator());
                    ASSERTV(ti, tj, fill, zam.isTotalSame());
                    if (SAME_SIZE) {
                        ASSERTV(ti, tj, fill, oam.isTotalSame());
                    }
                }
            }
        }

        if (verbose) cout << "\tSelf-assignment." << endl;
        {
            Obj mX(10, 3, 2, &oa);  const Obj& X = mX;
            applyUpdates(&mX, 30, 10, 3, 5);
            const Obj XX(X, &oa);

            bslma::TestAllocatorMonitor oam(&oa);

            Obj *mR = &(mX = X);
            ASSERT(mR == &mX);
            ASSERT(XX == X);
            ASSERT(oam.isTotalSame());
        }

        if (verbose) cout << "\tNo counters." << endl;
        {
            Obj mX(10, 3, 2, &oa);  const Obj& X = mX;
            applyUpdates(&mX, 30, 10, 3, 5);
            const Obj XX(X, &za);

            Obj mN(&oa);  const Obj& N = mN;
            mN.increment(1, 4);
            const Obj NN(N, &za);
            ASSERT(0 == NN.numBytes());

            {
                bslma::TestAllocatorMonitor oam(&oa);
                mX = NN;
                ASSERT(NN == X);
                ASSERT(0 == X.numBytes());
                ASSERT(oam.isInUseDown());
            }
            {
                bslma::TestAllocatorMonitor oam(&oa);
                mN = XX;
                ASSERT(XX == N);
                ASSERT(oam.isInUseUp());
            }
        }
      } break;
      case 8: {
        // --------------------------------------------------------------------
        // SWAP MEMBER AND FREE FUNCTIONS
        //
        // Concerns:
        // 1. Both functions exchange the values of two objects with the same
        //    allocator, without allocating, and keep the allocators.
        //
        // 2. Swapping an object with itself is a no-op.
        //
        // 3. The free function exchanges values when the allocators differ,
        //    allocating from each object's allocator only.
        //
        // 4. The member function asserts that the allocators are the same.
        //
        // Plan:
        // 1. For all pairs of shapes, filled and unfilled, swap with the
        //    member and the free function, and verify.  (C-1..3)
        //
        // 2. Verify defensive checks with `bsls::AssertTestHandlerGuard`.
        //    (C-4)
        //
        // Testing:
        //   void swap(CountMinSketch& other);
        //   void swap(CountMinSketch& a, CountMinSketch& b);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "SWAP MEMBER AND FREE FUNCTIONS" << endl
                          << "==============================" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other",  veryVeryVeryVerbose);

        for (int ti = 0; ti < NUM_SHAPES; ++ti) {
            const bsl::size_t W1 = SHAPES[ti].d_width;
            const int         D1 = SHAPES[ti].d_depth;

            for (int tj = 0; tj < NUM_SHAPES; ++tj) {
                const bsl::size_t W2 = SHAPES[tj].d_width;
                const int         D2 = SHAPES[tj].d_depth;

                Obj mX(W1, D1, 1, &oa);  const Obj& X = mX;
                Obj mY(W2, D2, 2, &oa);  const Obj& Y = mY;
                applyUpdates(&mX, 20, 10, 3, ti);
                if (tj & 1) {
                    applyUpdates(&mY, 20, 10, 3, tj);
                }
                const Obj XX(X, &za);
                const Obj YY(Y, &za);

                {
                    bslma::TestAllocatorMonitor oam(&oa);

                    mX.swap(mY);
                    ASSERTV(ti, tj, YY == X && XX == Y);
                    swap(mX, mY);
                    ASSERTV(ti, tj, XX == X && YY == Y);

                    mX.swap(mX);
                    ASSERTV(ti, tj, XX == X);
                    swap(mY, mY);
                    ASSERTV(ti, tj, YY == Y);

                    ASSERTV(ti, tj, oam.isTotalSame());
                    ASSERTV(ti, tj, &oa == X.get_allocator());
                    ASSERTV(ti, tj, &oa == Y.get_allocator());
                }

                Obj mZ(W2, D2, 3, &za);  const Obj& Z = mZ;
                applyUpdates(&mZ, 20, 10, 3, tj + 100);
                const Obj ZZ(Z, &oa);

                swap(mX, mZ);
                ASSERTV(ti, tj, ZZ == X && XX == Z);
                ASSERTV(ti, tj, &oa == X.get_allocator());
                ASSERTV(ti, tj, &za == Z.get_allocator());
            }
        }

        if (verbose) cout << "\tNegative testing." << endl;
        {
            bsls::AssertTestHandlerGuard hG;

            Obj mA(10, 2, &oa);
            Obj mB(10, 2, &oa);
            Obj mZ(10, 2, &za);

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
        // 2. The allocator is the one specified, or the default allocator,
        //    and all memory comes from it; nothing is allocated if the
        //    source has no counters.
        //
        // 3. The constructor is exception-neutral.
        //
        // Plan:
        // 1. For each shape and seed, filled and unfilled, copy-construct in
        //    each allocator configuration inside
        //    `BSLMA_TESTALLOCATOR_EXCEPTION_TEST_*`, and verify.  (C-1..3)
        //
        // 2. Copy a sketch having no counters, monitoring the allocator.
        //    (C-1,2)
        //
        // Testing:
        //   CountMinSketch(const CountMinSketch& original, const A& a = {});
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "COPY CONSTRUCTOR" << endl
                          << "================" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("source", veryVeryVeryVerbose);

        for (int ti = 0; ti < NUM_SHAPES; ++ti) {
            const int         LINE = SHAPES[ti].d_line;
            const bsl::size_t W    = SHAPES[ti].d_width;
            const int         D    = SHAPES[ti].d_depth;

            for (int fill = 0; fill < 2; ++fill) {
                Obj mZ(W, D, SEEDS[ti % NUM_SEEDS], &za);  const Obj& Z = mZ;
                if (fill) {
                    applyUpdates(&mZ, 40, 10, 3, ti);
                }
                const Obj ZZ(Z, &za);

                for (char cfg = 'a'; cfg <= 'b'; ++cfg) {
                    bslma::TestAllocator         da("default",
                                                    veryVeryVeryVerbose);
                    bslma::DefaultAllocatorGuard dag(&da);

                    bslma::TestAllocator& xa = 'a' == cfg ? da : oa;

                    bslma::TestAllocatorMonitor zam(&za);

                    BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(xa) {

                        Obj       *objPtr = 'a' == cfg
                                              ? new (xa) Obj(Z)
                                              : new (xa) Obj(Z, &oa);
                        const Obj& X      = *objPtr;

                        ASSERTV(LINE, cfg, ZZ == X);
                        ASSERTV(LINE, cfg, ZZ == Z);
                        ASSERTV(LINE, cfg, &xa == X.get_allocator());
                        ASSERTV(LINE, cfg, 2 == xa.numBlocksInUse());

                        xa.deleteObject(objPtr);
                    } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                    ASSERTV(LINE, cfg, 0 == xa.numBlocksInUse());
                    ASSERTV(LINE, cfg, zam.isTotalSame());
                }
            }
        }

        if (verbose) cout << "\tNo counters." << endl;
        {
            Obj mZ(&za);  const Obj& Z = mZ;
            mZ.increment(3, 5);

            bslma::TestAllocatorMonitor oam(&oa), zam(&za);

            const Obj X(Z, &oa);
            ASSERT(Z == X);
            ASSERT(5 == X.totalCount());
            ASSERT(5 == X.estimate(9));
            ASSERT(&oa == X.get_allocator());
            ASSERT(oam.isTotalSame());
            ASSERT(zam.isTotalSame());
        }
      } break;
      case 6: {
        // --------------------------------------------------------------------
        // EQUALITY-COMPARISON OPERATORS
        //
        // Concerns:
        // 1. Two objects compare equal if and only if their width, depth,
        //    seed, total count, and counters are equal.
        //
        // 2. Sketches having no counters compare equal if and only if their
        //    seeds and total counts are equal, and differ from every sketch
        //    having counters; a cleared (or fully halved) sketch compares
        //    equal to a new one.
        //
        // 3. The allocator is not salient.
        //
        // 4. Comparison is symmetric and reflexive, and `!=` is the inverse
        //    of `==`.
        //
        // 5. The operators do not allocate, and take `const` arguments.
        //
        // Plan:
        // 1. Create objects differing in exactly one attribute (including a
        //    single counter, or the total count only) and compare all pairs.
        //    (C-1,3..5)
        //
        // 2. Include sketches having no counters in the table of P-1, and
        //    compare cleared and halved sketches with new ones.  (C-2)
        //
        // Testing:
        //   bool operator==(const CountMinSketch&, const CountMinSketch&);
        //   bool operator!=(const CountMinSketch&, const CountMinSketch&);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "EQUALITY-COMPARISON OPERATORS" << endl
                          << "=============================" << endl;

        typedef bool (*OperatorPtr)(const Obj&, const Obj&);

        // Verify that the signatures and return types are standard.

        const OperatorPtr operatorEq = bdlsk::operator==;
        (void)operatorEq;

        const OperatorPtr operatorNe = bdlsk::operator!=;
        (void)operatorNe;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other",  veryVeryVeryVerbose);

        // Build a set of objects, each differing from the first in one way.

        bsl::vector<Obj *> objs(&scratch);
        objs.push_back(new (oa) Obj(10, 3, 1, &oa));            // empty
        objs.push_back(new (oa) Obj(11, 3, 1, &oa));            // width
        objs.push_back(new (oa) Obj(10, 4, 1, &oa));            // depth
        objs.push_back(new (oa) Obj(10, 3, 2, &oa));            // seed
        objs.push_back(new (oa) Obj(10, 3, 1, &oa));
        objs.back()->increment(5);                              // one key
        objs.push_back(new (oa) Obj(10, 3, 1, &oa));
        objs.back()->increment(6);                              // other key
        objs.push_back(new (oa) Obj(10, 3, 1, &oa));
        objs.back()->increment(5);
        objs.back()->increment(5);                              // count 2
        objs.push_back(new (oa) Obj(10, 3, 1, &oa));
        objs.back()->increment(5, 0xffffffffULL);               // saturated
        objs.push_back(new (oa) Obj(10, 3, 1, &oa));
        objs.back()->increment(5, 0x100000000ULL);              // same
                                                                // counters,
                                                                // other total
        objs.push_back(new (oa) Obj(10, 3, 1, &oa));
        objs.back()->incrementConservative(5);
        objs.back()->incrementConservative(6);                  // conservative
        objs.push_back(new (oa) Obj(&oa));                      // no counters
        objs.push_back(new (oa) Obj(&oa));
        objs.back()->increment(5);                              // no counters,
                                                                // total 1
        objs.push_back(new (oa) Obj(1, 1, &oa));                // 1 x 1
        {
            Obj mS(10, 3, 1, &oa);
            objs.push_back(new (oa) Obj(MoveUtil::move(mS), &oa));
            objs.push_back(new (oa) Obj(MoveUtil::move(mS), &oa));
        }                                                       // moved-from,
                                                                // seed 1
        ASSERT(Obj(10, 3, 1, &oa) == *objs[objs.size() - 2]);
        oa.deleteObject(objs[objs.size() - 2]);
        objs.erase(objs.end() - 2);

        // Objects having the same value as `objs[i]` but another allocator.

        bsl::vector<Obj *> others(&scratch);
        for (bsl::size_t i = 0; i < objs.size(); ++i) {
            others.push_back(new (za) Obj(*objs[i], &za));
        }

        bslma::TestAllocatorMonitor oam(&oa), zam(&za);

        for (bsl::size_t i = 0; i < objs.size(); ++i) {
            const Obj& X = *objs[i];
            ASSERTV(i, X == X);
            ASSERTV(i, !(X != X));

            for (bsl::size_t j = 0; j < objs.size(); ++j) {
                const Obj&  Y   = *others[j];
                const bool  EXP = i == j;

                ASSERTV(i, j, EXP == (X == Y));
                ASSERTV(i, j, EXP == (Y == X));
                ASSERTV(i, j, !EXP == (X != Y));
                ASSERTV(i, j, !EXP == (Y != X));
            }
        }

        // Objects 7 and 8 differ in their total count only.

        ASSERT(objs[7]->estimate(5) == objs[8]->estimate(5));
        ASSERT(objs[7]->totalCount() != objs[8]->totalCount());

        ASSERT(oam.isTotalSame());
        ASSERT(zam.isTotalSame());

        for (bsl::size_t i = 0; i < objs.size(); ++i) {
            oa.deleteObject(objs[i]);
            za.deleteObject(others[i]);
        }

        if (verbose) cout << "\tCleared and halved sketches." << endl;
        {
            Obj mX(10, 3, 1, &oa);  const Obj& X = mX;
            Obj mY(10, 3, 1, &za);  const Obj& Y = mY;
            mY.increment(1);
            ASSERT(X != Y);
            ASSERT(Y != X);
            mY.clear();
            ASSERT(X == Y);
            ASSERT(Y == X);

            mY.increment(1);
            mY.halve();                       // counters 0 again, total 0
            ASSERT(X == Y);
            ASSERT(Y == X);
        }
      } break;
      case 5: {
        // --------------------------------------------------------------------
        // PRINT AND OUTPUT OPERATOR
        //
        // Concerns:
        // 1. `print` writes the width, depth, seed, and total count, honoring
        //    `level` and `spacesPerLevel`, and returns the stream.
        //
        // 2. `operator<<` writes the single-line format and returns the
        //    stream.
        //
        // 3. Nothing is written to a bad stream.
        //
        // Plan:
        // 1. Use a table of `level`, `spacesPerLevel`, and expected outputs.
        //    (C-1,2)
        //
        // 2. Print to a stream in a bad state.  (C-3)
        //
        // Testing:
        //   ostream& print(ostream& stream, int level = 0, int sPL = 4) const;
        //   ostream& operator<<(ostream&, const CountMinSketch&);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "PRINT AND OUTPUT OPERATOR" << endl
                          << "=========================" << endl;

        // `ostringstream::str` returns a string using the default allocator.

        bslma::DefaultAllocatorGuard dag(&scratch);

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        Obj mX(17, 3, 42, &oa);  const Obj& X = mX;
        mX.increment(1, 5);

        static const struct {
            int         d_line;
            int         d_level;
            int         d_spacesPerLevel;
            const char *d_expected;
        } DATA[] = {
            { L_,  0,  0, "[\nwidth = 17\ndepth = 3\nseed = 42\n"
                          "totalCount = 5\n]\n" },
            { L_,  1,  2, "  [\n    width = 17\n    depth = 3\n"
                          "    seed = 42\n    totalCount = 5\n  ]\n" },
            { L_, -1,  2, "[\n    width = 17\n    depth = 3\n"
                          "    seed = 42\n    totalCount = 5\n  ]\n" },
            { L_,  0, -1, "[ width = 17 depth = 3 seed = 42 "
                          "totalCount = 5 ]" },
            { L_,  2, -1, "  [ width = 17 depth = 3 seed = 42 "
                          "totalCount = 5 ]" },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int         LINE = DATA[ti].d_line;
            const int         L    = DATA[ti].d_level;
            const int         SPL  = DATA[ti].d_spacesPerLevel;
            const char *const EXP  = DATA[ti].d_expected;

            bsl::ostringstream oss(&oa);
            bsl::ostream&      R = X.print(oss, L, SPL);
            ASSERTV(LINE, &R == &oss);

            const bsl::string exp(EXP, &oa);
            ASSERTV(LINE, oss.str(), exp, exp == oss.str());
        }

        {
            bsl::ostringstream oss(&oa);
            bsl::ostream&      R = (oss << X);
            ASSERT(&R == &oss);
            ASSERTV(oss.str(),
                    "[ width = 17 depth = 3 seed = 42 totalCount = 5 ]"
                    == oss.str());
        }

        {
            bsl::ostringstream oss(&oa);
            oss.setstate(bsl::ios::badbit);
            X.print(oss);
            oss << X;
            ASSERT(oss.str().empty());
        }
      } break;
      case 4: {
        // --------------------------------------------------------------------
        // ESTIMATE
        //
        // Concerns:
        // 1. `estimate` is the minimum of the counters of the key, so it is
        //    never less than the true count and never more than the total
        //    count.
        //
        // 2. With few keys and a large width, estimates are exact.
        //
        // 3. `increment` returns the new estimate.
        //
        // 4. A new sketch estimates 0 for every key, without allocating; a
        //    sketch having no counters estimates `min(totalCount(),
        //    maxValue())` (`estimateBound`).
        //
        // 5. Counters and the total count saturate at the maximum value of
        //    their types (exercising `saturatingAdd`), for every counter
        //    width.
        //
        // 6. A saturated counter does not affect the counters packed in the
        //    same word.
        //
        // Plan:
        // 1. For each shape and seed, apply pseudo-random updates and verify
        //    the estimates against a `bsl::map` model.  (C-1)
        //
        // 2. Use a width of 100000 and 20 keys.  (C-2)
        //
        // 3. Compare return values with `estimate`.  (C-3)
        //
        // 4. Estimate on new sketches and on sketches having no counters,
        //    monitoring the allocator.  (C-4)
        //
        // 5. Increment by large counts sketches with 8-, 16-, 32-, and 64-bit
        //    counters.  For every counter width in a table of `BITS` from 1
        //    to 64, and for widths 1 to 17 (so that several counters share a
        //    word), apply updates with counts up to `maxValue()` to a few
        //    keys, and verify every counter against the saturated sum of the
        //    counts of the keys mapped to it (found by incrementing each key
        //    alone in an empty sketch).  (C-5,6)
        //
        // Testing:
        //   uint64_t estimate(const KEY& key) const;
        //   static uint64_t saturatingAdd(uint64_t value, uint64_t count);
        //   uint64_t estimateBound() const;
        //   CONCERN: Estimates never undercount and never exceed `totalCount`.
        //   CONCERN: Counters and the total count saturate.
        //   CONCERN: Counters of every width saturate independently.
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "ESTIMATE" << endl
                          << "========" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        for (int ti = 0; ti < NUM_SHAPES; ++ti) {
            const int         LINE = SHAPES[ti].d_line;
            const bsl::size_t W    = SHAPES[ti].d_width;
            const int         D    = SHAPES[ti].d_depth;

            for (int si = 0; si < NUM_SEEDS; ++si) {
                Obj mX(W, D, SEEDS[si], &oa);  const Obj& X = mX;

                bsl::map<int, Uint64> model(&scratch);
                Uint64                state = si;
                for (int i = 0; i < 300; ++i) {
                    const int    KEY   =
                                     static_cast<int>(nextRandom(&state) % 70);
                    const Uint64 COUNT = 1 + nextRandom(&state) % 5;

                    const Uint64 RESULT = mX.increment(KEY, COUNT);
                    model[KEY] += COUNT;

                    ASSERTV(LINE, si, i, RESULT == X.estimate(KEY));
                }
                verifyNoUndercount(LINE, X, model);

                // The estimate is the minimum over rows of the key's
                // counters: verify with a width-1 sketch (every key maps to
                // the only counter of each row).

                if (1 == W) {
                    ASSERTV(LINE, si, X.totalCount() == X.estimate(-1));
                }
            }
        }

        if (verbose) cout << "\tExact estimates." << endl;
        {
            Obj mX(100000, 4, &oa);  const Obj& X = mX;
            for (int k = 0; k < 20; ++k) {
                mX.increment(k, k + 1);
            }
            for (int k = 0; k < 20; ++k) {
                ASSERTV(k, static_cast<Uint64>(k + 1) == X.estimate(k));
            }
            ASSERT(0 == X.estimate(100));
            ASSERT(210 == X.totalCount());
        }

        if (verbose) cout << "\tNew sketches; no counters." << endl;
        {
            const Obj X(50, 3, &oa);
            Obj       mN(&oa);  const Obj&  N = mN;
            Obj4      mF(&oa);  const Obj4& F = mF;

            bslma::TestAllocatorMonitor oam(&oa);
            for (int k = -5; k < 5; ++k) {
                ASSERTV(k, 0 == X.estimate(k));
                ASSERTV(k, 0 == N.estimate(k));
            }
            ASSERT(3  == mN.increment(1, 3));
            ASSERT(3  == N.estimate(2));
            ASSERT(10 == mF.increment(1, 10));
            ASSERT(15 == mF.increment(1, 10));
            ASSERT(15 == F.estimate(2));
            ASSERT(20 == F.totalCount());
            mF.halve();
            ASSERT(10 == F.estimate(2));
            ASSERT(oam.isTotalSame());
        }

        if (verbose) cout << "\tSaturation." << endl;
        {
            Obj8 mA(3, 2, &oa);  const Obj8& A = mA;
            ASSERT(254 == mA.increment(1, 254));
            ASSERT(255 == mA.increment(1, 1));
            ASSERT(255 == mA.increment(1, 1));
            ASSERT(255 == mA.increment(2, 300));
            ASSERT(255 == A.estimate(1));
            ASSERT(556 == A.totalCount());

            typedef bdlsk::CountMinSketch<int, 16> Obj16;
            Obj16 mB(3, 2, &oa);  const Obj16& B = mB;
            ASSERT(65535 == mB.increment(1, 70000));
            ASSERT(65535 == B.estimate(1));

            Obj mC(3, 2, &oa);  const Obj& C = mC;
            ASSERT(0xffffffffU == mC.increment(1, 0x100000000ULL));
            ASSERT(0xffffffffU == C.estimate(1));
            ASSERT(0x100000000ULL == C.totalCount());

            Obj64 mD(3, 2, &oa);  const Obj64& D = mD;
            ASSERT(~Uint64(0) - 1 == mD.increment(1, ~Uint64(0) - 1));
            ASSERT(~Uint64(0) == mD.increment(1, 1));
            ASSERT(~Uint64(0) == mD.increment(1, ~Uint64(0)));
            ASSERT(~Uint64(0) == D.estimate(1));
            ASSERT(~Uint64(0) == D.totalCount());
        }

        if (verbose) cout << "\tEvery counter width." << endl;
        {
            testSaturation< 1>(&oa);
            testSaturation< 2>(&oa);
            testSaturation< 3>(&oa);
            testSaturation< 4>(&oa);
            testSaturation< 5>(&oa);
            testSaturation< 7>(&oa);
            testSaturation< 8>(&oa);
            testSaturation< 9>(&oa);
            testSaturation<12>(&oa);
            testSaturation<16>(&oa);
            testSaturation<21>(&oa);
            testSaturation<31>(&oa);
            testSaturation<32>(&oa);
            testSaturation<33>(&oa);
            testSaturation<48>(&oa);
            testSaturation<63>(&oa);
            testSaturation<64>(&oa);
        }
      } break;
      case 3: {
        // --------------------------------------------------------------------
        // BASIC ACCESSORS
        //
        // Concerns:
        // 1. `width`, `depth`, `seed`, and `get_allocator` return the values
        //    given at construction.
        //
        // 2. `totalCount` returns the sum of the counts.
        //
        // 3. `counter` returns the counters: after incrementing one key, each
        //    row has exactly one non-zero counter, equal to the count, and
        //    the sum of each row is the total count; a new sketch has all
        //    counters 0.
        //
        // 4. `epsilon` is `e / width` and `delta` is `exp(-depth)`.
        //
        // 5. The accessors are `const` and do not allocate.
        //
        // 6. `counter` asserts its preconditions.
        //
        // Plan:
        // 1. For each shape and seed, create a sketch, verify the accessors,
        //    increment a key, and verify again, through a `const`
        //    reference, monitoring the allocator.  (C-1..5)
        //
        // 2. Verify defensive checks with `bsls::AssertTestHandlerGuard`.
        //    (C-6)
        //
        // Testing:
        //   uint64_t counter(int row, size_t column) const;
        //   double delta() const;
        //   int depth() const;
        //   double epsilon() const;
        //   uint64_t seed() const;
        //   uint64_t totalCount() const;
        //   size_t width() const;
        //   allocator_type get_allocator() const;
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "BASIC ACCESSORS" << endl
                          << "===============" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        for (int ti = 0; ti < NUM_SHAPES; ++ti) {
            const int         LINE = SHAPES[ti].d_line;
            const bsl::size_t W    = SHAPES[ti].d_width;
            const int         D    = SHAPES[ti].d_depth;

            for (int si = 0; si < NUM_SEEDS; ++si) {
                const Uint64 SEED = SEEDS[si];

                Obj mX(W, D, SEED, &oa);  const Obj& X = mX;

                {
                    bslma::TestAllocatorMonitor oam(&oa);

                    ASSERTV(LINE, W    == X.width());
                    ASSERTV(LINE, D    == X.depth());
                    ASSERTV(LINE, SEED == X.seed());
                    ASSERTV(LINE, 0    == X.totalCount());
                    ASSERTV(LINE, &oa  == X.get_allocator());
                    ASSERTV(LINE, allCountersZero(X));
                    ASSERTV(LINE, bsl::fabs(X.epsilon()
                                            - 2.718281828459045 / W) < 1e-12);
                    ASSERTV(LINE, bsl::fabs(X.delta()
                                            - bsl::exp(-1.0 * D)) < 1e-15);
                    ASSERTV(LINE, oam.isTotalSame());
                }

                mX.increment(si, 3);
                mX.increment(si, 4);

                bslma::TestAllocatorMonitor oam(&oa);

                ASSERTV(LINE, 7 == X.totalCount());
                for (int r = 0; r < D; ++r) {
                    int numNonZero = 0;
                    for (bsl::size_t c = 0; c < W; ++c) {
                        const Uint64 V = X.counter(r, c);
                        if (V) {
                            ++numNonZero;
                            ASSERTV(LINE, r, c, 7 == V);
                        }
                    }
                    ASSERTV(LINE, r, 1 == numNonZero);
                    ASSERTV(LINE, r, 7 == rowSum(X, r));
                }
                ASSERTV(LINE, oam.isTotalSame());
            }
        }

        if (verbose) cout << "\tNegative testing." << endl;
        {
            bsls::AssertTestHandlerGuard hG;

            Obj mX(10, 3, &oa);  const Obj& X = mX;

            ASSERT_SAFE_PASS(X.counter(0, 0));
            ASSERT_SAFE_PASS(X.counter(2, 9));
            ASSERT_SAFE_FAIL(X.counter(-1, 0));
            ASSERT_SAFE_FAIL(X.counter(3, 0));
            ASSERT_SAFE_FAIL(X.counter(0, 10));

            mX.increment(1);

            ASSERT_SAFE_PASS(X.counter(2, 9));
            ASSERT_SAFE_FAIL(X.counter(3, 0));
            ASSERT_SAFE_FAIL(X.counter(0, 10));

            const Obj N(&oa);

            ASSERT_SAFE_PASS(X.epsilon());
            ASSERT_SAFE_PASS(X.delta());
            ASSERT_SAFE_FAIL(N.counter(0, 0));
            ASSERT_SAFE_FAIL(N.epsilon());
            ASSERT_SAFE_FAIL(N.delta());
        }
      } break;
      case 2: {
        // --------------------------------------------------------------------
        // PRIMARY MANIPULATORS (BOOTSTRAP)
        //
        // Concerns:
        // 1. The value constructors create a sketch having the specified
        //    width, depth, and seed (0 if not specified), a total count of
        //    0, and all counters 0.
        //
        // 2. The allocator is the one specified, or the default allocator if
        //    none (or a default-constructed `allocator_type`) is specified.
        //
        // 3. A value constructor allocates exactly one block of `numBytes()`
        //    bytes (`width * depth` counters, packed) from the object
        //    allocator, and is exception-neutral.
        //
        // 4. `increment` never allocates; with a count of 0 it changes
        //    nothing.
        //
        // 5. `increment` adds the count to the total count and to one
        //    counter per row.
        //
        // 6. The default constructors create a sketch having no counters
        //    (width and depth 0, `numBytes()` 0), a total count of 0, and a
        //    seed of 0, without allocating; `increment` then changes only
        //    the total count.
        //
        // 7. The destructor releases all memory.
        //
        // 8. Precondition violations are detected.
        //
        // 9. The traits and nested types are as documented.
        //
        // Plan:
        // 1. For each shape and seed and allocator configuration, create a
        //    sketch inside `BSLMA_TESTALLOCATOR_EXCEPTION_TEST_*`, and verify
        //    its attributes, the allocators, and the memory used, for
        //    counters of 32, 8, and 5 bits.  (C-1..3)
        //
        // 2. Increment the sketch, monitoring the allocator, and verify the
        //    total count and the row sums.  (C-4,5)
        //
        // 3. Default-construct sketches in each allocator configuration and
        //    increment them.  (C-2,6)
        //
        // 4. Destroy the sketches and verify that all memory is released.
        //    (C-7)
        //
        // 5. Verify defensive checks with `bsls::AssertTestHandlerGuard`.
        //    (C-8)
        //
        // 6. Use `BSLMF_ASSERT` on the traits and nested types.  (C-9)
        //
        // Testing:
        //   CountMinSketch();
        //   explicit CountMinSketch(const A& a);
        //   CountMinSketch(size_t w, int d, const A& a = {});
        //   CountMinSketch(size_t w, int d, uint64_t seed, const A& a = {});
        //   ~CountMinSketch();
        //   uint64_t increment(const KEY& key, uint64_t count = 1);
        //   size_t numBytes() const;
        //   static size_t numCounters(size_t width, int depth);
        //   CONCERN: The counters are allocated by the constructor only.
        //   CONCERN: Traits and nested types are as documented.
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "PRIMARY MANIPULATORS (BOOTSTRAP)" << endl
                          << "================================" << endl;

        BSLMF_ASSERT(bslma::UsesBslmaAllocator<Obj>::value);
        BSLMF_ASSERT(bslmf::IsBitwiseMoveable<Obj>::value);
        BSLMF_ASSERT((bsl::is_same<Obj::key_type, int>::value));
        BSLMF_ASSERT(32 == Obj::k_BITS);
        BSLMF_ASSERT( 8 == Obj8::k_BITS);
        BSLMF_ASSERT((bsl::is_same<Obj::allocator_type,
                                   bsl::allocator<> >::value));

        for (int ti = 0; ti < NUM_SHAPES; ++ti) {
            const int         LINE = SHAPES[ti].d_line;
            const bsl::size_t W    = SHAPES[ti].d_width;
            const int         D    = SHAPES[ti].d_depth;
            const bsl::size_t N    = W * D;

            for (int si = 0; si < NUM_SEEDS; ++si) {
                const Uint64 SEED = SEEDS[si];

                for (char cfg = 'a'; cfg <= 'f'; ++cfg) {
                    bslma::TestAllocator fa("footprint", veryVeryVeryVerbose);
                    bslma::TestAllocator da("default",   veryVeryVeryVerbose);
                    bslma::TestAllocator sa("supplied",  veryVeryVeryVerbose);

                    bslma::DefaultAllocatorGuard dag(&da);

                    const bool            SUPPLIED = 'c' == cfg || 'f' == cfg;
                    bslma::TestAllocator& oa       = SUPPLIED ? sa : da;
                    bslma::TestAllocator& noa      = SUPPLIED ? da : sa;
                    const Uint64          EXP_SEED = cfg <= 'c' ? SEED : 0;

                    typedef bdlsk::CountMinSketch<int, 5> Obj5;

                    Obj  *objPtr  = 0;
                    Obj8 *obj8Ptr = 0;
                    Obj5 *obj5Ptr = 0;

                    int numPasses = 0;
                    BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                        ++numPasses;
                        ASSERTV(LINE, cfg, 0 == oa.numBlocksInUse());

                        switch (cfg) {
                          case 'a': {
                            objPtr = new (fa) Obj(W, D, SEED);
                          } break;
                          case 'b': {
                            objPtr = new (fa) Obj(W, D, SEED,
                                                  Obj::allocator_type());
                          } break;
                          case 'c': {
                            objPtr = new (fa) Obj(W, D, SEED, &sa);
                          } break;
                          case 'd': {
                            objPtr = new (fa) Obj(W, D);
                          } break;
                          case 'e': {
                            objPtr = new (fa) Obj(W, D,
                                                  Obj::allocator_type());
                          } break;
                          case 'f': {
                            objPtr = new (fa) Obj(W, D, &sa);
                          } break;
                        }
                    } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                    ASSERTV(LINE, cfg, numPasses, 2 == numPasses);

                    Obj& mX = *objPtr;  const Obj& X = mX;

                    ASSERTV(LINE, cfg, W        == X.width());
                    ASSERTV(LINE, cfg, D        == X.depth());
                    ASSERTV(LINE, cfg, EXP_SEED == X.seed());
                    ASSERTV(LINE, cfg, 0        == X.totalCount());
                    ASSERTV(LINE, cfg, &oa      == X.get_allocator());
                    ASSERTV(LINE, cfg, allCountersZero(X));
                    ASSERTV(LINE, cfg, 1 == oa.numBlocksInUse());
                    ASSERTV(LINE, cfg, N * sizeof(Uint32) == X.numBytes());
                    ASSERTV(LINE, cfg,
                            static_cast<bsls::Types::Int64>(X.numBytes())
                                                      == oa.numBytesInUse());

                    // Packed counters: 8 bits use one byte each, 5 bits
                    // are packed 12 to a 64-bit word.

                    obj8Ptr = SUPPLIED ? new (fa) Obj8(W, D, SEED, &sa)
                                       : new (fa) Obj8(W, D, SEED);
                    obj5Ptr = SUPPLIED ? new (fa) Obj5(W, D, SEED, &sa)
                                       : new (fa) Obj5(W, D, SEED);
                    ASSERTV(LINE, cfg, N == obj8Ptr->numBytes());
                    ASSERTV(LINE, cfg,
                            (N + 11) / 12 * 8 == obj5Ptr->numBytes());
                    ASSERTV(LINE, cfg, 3 == oa.numBlocksInUse());
                    ASSERTV(LINE, cfg,
                            static_cast<bsls::Types::Int64>(
                                X.numBytes() + obj8Ptr->numBytes()
                                             + obj5Ptr->numBytes())
                                                      == oa.numBytesInUse());

                    // Updates do not allocate.

                    bslma::TestAllocatorMonitor oam(&oa);

                    ASSERTV(LINE, cfg, 0 == mX.increment(1, 0));
                    ASSERTV(LINE, cfg, 0 == X.totalCount());
                    ASSERTV(LINE, cfg, allCountersZero(X));

                    ASSERTV(LINE, cfg, 2 == mX.increment(1, 2));
                    ASSERTV(LINE, cfg, 2 == X.totalCount());
                    for (int r = 0; r < D; ++r) {
                        ASSERTV(LINE, cfg, r, 2 == rowSum(X, r));
                    }

                    for (int k = 0; k < 20; ++k) {
                        mX.increment(k);
                        obj8Ptr->increment(k);
                        obj5Ptr->increment(k);
                    }
                    ASSERTV(LINE, cfg, oam.isTotalSame());
                    ASSERTV(LINE, cfg, 22 == X.totalCount());
                    ASSERTV(LINE, cfg, 20 == obj8Ptr->totalCount());
                    ASSERTV(LINE, cfg, 20 == obj5Ptr->totalCount());
                    for (int r = 0; r < D; ++r) {
                        ASSERTV(LINE, cfg, r, 22 == rowSum(X, r));
                        ASSERTV(LINE, cfg, r, 20 == rowSum(*obj8Ptr, r));
                        ASSERTV(LINE, cfg, r, 20 == rowSum(*obj5Ptr, r));
                    }
                    ASSERTV(LINE, cfg, 0 == noa.numBlocksTotal());

                    fa.deleteObject(objPtr);
                    fa.deleteObject(obj8Ptr);
                    fa.deleteObject(obj5Ptr);

                    ASSERTV(LINE, cfg, 0 == fa.numBlocksInUse());
                    ASSERTV(LINE, cfg, 0 == oa.numBlocksInUse());
                }
            }
        }

        if (verbose) cout << "\tDefault constructors." << endl;
        {
            for (char cfg = 'a'; cfg <= 'c'; ++cfg) {
                bslma::TestAllocator fa("footprint", veryVeryVeryVerbose);
                bslma::TestAllocator da("default",   veryVeryVeryVerbose);
                bslma::TestAllocator sa("supplied",  veryVeryVeryVerbose);

                bslma::DefaultAllocatorGuard dag(&da);

                Obj *objPtr = 0;
                switch (cfg) {
                  case 'a': objPtr = new (fa) Obj();                    break;
                  case 'b': objPtr = new (fa) Obj(Obj::allocator_type());
                                                                        break;
                  case 'c': objPtr = new (fa) Obj(&sa);                 break;
                }
                Obj& mX = *objPtr;  const Obj& X = mX;

                bslma::TestAllocator& oa = 'c' == cfg ? sa : da;

                ASSERTV(cfg, 0   == X.width());
                ASSERTV(cfg, 0   == X.depth());
                ASSERTV(cfg, 0   == X.seed());
                ASSERTV(cfg, 0   == X.totalCount());
                ASSERTV(cfg, 0   == X.numBytes());
                ASSERTV(cfg, &oa == X.get_allocator());

                ASSERTV(cfg, 0 == mX.increment(3, 0));
                ASSERTV(cfg, 4 == mX.increment(3, 4));
                ASSERTV(cfg, 9 == mX.increment(5, 5));
                ASSERTV(cfg, 9 == X.totalCount());
                ASSERTV(cfg, 9 == X.estimate(7));
                ASSERTV(cfg, 0 == X.width());

                ASSERTV(cfg, 0 == da.numBlocksTotal());
                ASSERTV(cfg, 0 == sa.numBlocksTotal());

                fa.deleteObject(objPtr);
            }
        }

        if (verbose) cout << "\tNegative testing." << endl;
        {
            bsls::AssertTestHandlerGuard hG;

            bslma::TestAllocator oa("object", veryVeryVeryVerbose);

            ASSERT_FAIL(Obj(0, 1, &oa));
            ASSERT_FAIL(Obj(1, 0, &oa));
            ASSERT_FAIL(Obj(1, -1, &oa));
            ASSERT_PASS(Obj(1, 1, &oa));
            ASSERT_FAIL(Obj(0, 1, 5, &oa));
            ASSERT_FAIL(Obj(1, 0, 5, &oa));
            ASSERT_PASS(Obj(1, 1, 5, &oa));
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
        // 1. Create sketches, increment keys, estimate, copy, compare, merge,
        //    and halve.  (C-1)
        //
        // Testing:
        //   BREATHING TEST
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "BREATHING TEST" << endl
                          << "==============" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        Obj mX(100, 4, &oa);  const Obj& X = mX;
        ASSERT(100 == X.width());
        ASSERT(4   == X.depth());
        ASSERT(0   == X.estimate(1));

        mX.increment(1);
        mX.increment(1);
        mX.increment(2, 5);
        ASSERT(2 <= X.estimate(1));
        ASSERT(5 <= X.estimate(2));
        ASSERT(7 == X.totalCount());

        Obj mY(X, &oa);  const Obj& Y = mY;
        ASSERT(X == Y);

        mY.increment(3);
        ASSERT(X != Y);

        mX.merge(Y);
        ASSERT(15 == X.totalCount());
        ASSERT(4 <= X.estimate(1));

        mX.halve();
        ASSERT(7 == X.totalCount());
        ASSERT(2 <= X.estimate(1));

        if (veryVerbose) {
            P(X);
        }
      } break;
      case -1: {
        // --------------------------------------------------------------------
        // PERFORMANCE TEST
        //   Compare `bdlsk::CountMinSketch` with exact counting in
        //   `bsl::unordered_map` and `bdlc::FlatHashMap`.
        //
        // Concerns:
        // 1. Report the update and query times, the memory used, and the
        //    measured error of a sketch with `epsilon = 0.001` and
        //    `delta = 0.01`, on Zipf(1) streams over several key universes.
        //
        // 2. Report the times and memory of the same sketch with 4-, 8-,
        //    16-, and 32-bit counters, and of conservative updates.
        //
        // Plan:
        // 1. For each universe size (`10^4`, `10^6`, `10^8`), generate a
        //    stream of 10,000,000 keys (or the optionally specified second
        //    argument), count it with each container, and print the results.
        //    (C-1)
        //
        // 2. Repeat the sketch measurements for each counter width.  (C-2)
        //
        // Testing:
        //   PERFORMANCE TEST
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "PERFORMANCE TEST" << endl
                          << "================" << endl;

        bslma::NewDeleteAllocator    nda;
        bslma::DefaultAllocatorGuard dag(&nda);

        const bsl::size_t LENGTH = argc > 2 ? bsl::atoi(argv[2]) : 10000000;

        bsl::vector<Uint64> stream;
        for (Uint64 u = 10000; u <= 100000000; u *= 100) {
            makeZipfStream(&stream, LENGTH, u, u + 1);
            benchmark(stream, u);
            benchmarkBits< 4>(stream);
            benchmarkBits< 8>(stream);
            benchmarkBits<16>(stream);
            benchmarkBits<32>(stream);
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
