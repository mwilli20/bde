// bdlc_perfecthashmap.t.cpp                                          -*-C++-*-

#include <bdlc_perfecthashmap.h>

#include <bslalg_hasstliterators.h>

#include <bslh_defaultseededhashalgorithm.h>
#include <bslh_siphashalgorithm.h>
#include <bslh_wyhashincrementalalgorithm.h>

#include <bslim_testutil.h>

#include <bslma_default.h>
#include <bslma_newdeleteallocator.h>
#include <bslma_defaultallocatorguard.h>
#include <bslma_testallocator.h>
#include <bslma_testallocatormonitor.h>
#include <bslma_usesbslmaallocator.h>

#include <bslmf_movableref.h>

#include <bsls_assert.h>
#include <bsls_asserttest.h>
#include <bsls_buildtarget.h>
#include <bsls_stopwatch.h>
#include <bsls_types.h>

#include <bsltf_alloctesttype.h>
#include <bsltf_inputiterator.h>

#include <bsl_algorithm.h>
#include <bsl_cstddef.h>
#include <bsl_cstdio.h>
#include <bsl_cstdlib.h>
#include <bsl_cstring.h>
#include <bsl_functional.h>
#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
#include <bsl_initializer_list.h>
#endif
#include <bsl_iostream.h>
#include <bsl_limits.h>
#include <bsl_sstream.h>
#include <bsl_string.h>
#include <bsl_string_view.h>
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
// The component under test defines a value-semantic, allocator-aware,
// build-once associative container, `bdlc::PerfectHashMap`, whose keys are
// indexed by a minimal perfect hash function (MPHF) computed with the PTHash
// algorithm, and a component-private mechanism, `bdlc::PerfectHashMap_Imp`,
// that implements the MPHF over 64-bit hash codes.
//
// The concerns are that: every stored key is mapped to a distinct slot in
// `[0, size())` and is found; keys that are not stored are rejected;
// duplicate keys are reported (and leave the map unchanged); the build is
// deterministic, retries with a new seed on failure, and gives up after a
// bounded number of attempts; all memory comes from the object allocator;
// and every manipulator is exception neutral (and `build` provides the strong
// guarantee).  The standard value-semantic test sequence is followed, and the
// main behaviors are tested over several (`KEY`, `VALUE`) combinations,
// including allocating keys and values.
//
// Primary Manipulators:
//  - `build(INPUT_ITERATOR, INPUT_ITERATOR)`
//  - `clear`
//
// Basic Accessors:
//  - `begin`, `end`
//  - `find`
//  - `get_allocator`
//  - `size`
//
// Global Concerns:
//  - ACCESSOR methods are declared `const`.
//  - No memory is ever allocated from the global allocator.
//  - Any allocated memory is always from the object allocator.
//  - Injected exceptions are safely propagated during memory allocation.
//  - Precondition violations are detected in appropriate build modes.
// ----------------------------------------------------------------------------
// CLASS PerfectHashMap_Imp
// [17] static Uint64 bucket(Uint64, Uint64, Uint64);
// [17] static Uint64 mix(Uint64);
// [17] static Uint64 position(Uint64, Uint64, Uint64);
// [17] static Uint64 position(Uint64, Uint64, Uint64, Uint64);
// [17] static Uint64 bucket(Uint64, Uint64, Uint64, Uint64, Uint64);
// [17] static Uint64 fastMod(Uint64, Uint64, Uint64);
// [17] static Uint64 fastModMultiplier(Uint64);
// [17] static Uint64 multiplyHigh(Uint64, Uint64);
// [17] PerfectHashMap_Imp(const allocator_type& a = {});
// [17] PerfectHashMap_Imp(const PerfectHashMap_Imp&, const A& = {});
// [17] ~PerfectHashMap_Imp();
// [17] int build(bsl::vector<size_t> *, const Uint64 *, size_t);
// [17] void reset();
// [17] void swap(PerfectHashMap_Imp&);
// [17] allocator_type get_allocator() const;
// [17] Uint64 numBuckets() const;
// [17] Uint64 numKeys() const;
// [17] size_t slot(Uint64) const;
// [17] Uint64 tableSize() const;
//
// CLASS PerfectHashMap
//
// CREATORS
// [ 2] PerfectHashMap();
// [ 2] PerfectHashMap(const allocator_type& allocator);
// [14] PerfectHashMap(INPUT_ITERATOR, INPUT_ITERATOR, const A& = {});
// [14] PerfectHashMap(bsl::initializer_list<value_type>, const A& = {});
// [ 7] PerfectHashMap(const PerfectHashMap&, const A& = {});
// [11] PerfectHashMap(MovableRef<PerfectHashMap>);
// [11] PerfectHashMap(MovableRef<PerfectHashMap>, const A&);
// [ 2] ~PerfectHashMap();
//
// MANIPULATORS
// [ 9] PerfectHashMap& operator=(const PerfectHashMap&);
// [12] PerfectHashMap& operator=(MovableRef<PerfectHashMap>);
// [ 2] int build(INPUT_ITERATOR, INPUT_ITERATOR);
// [13] int build(INPUT_ITERATOR, INPUT_ITERATOR);
// [14] int build(bsl::initializer_list<value_type>);
// [ 2] void clear();
// [ 8] void swap(PerfectHashMap&);
//
// ACCESSORS
// [ 4] const_iterator begin() const;
// [ 4] const_iterator cbegin() const;
// [ 4] const_iterator end() const;
// [ 4] const_iterator cend() const;
// [ 4] bool contains(const KEY&) const;
// [ 4] size_type count(const KEY&) const;
// [ 4] bool empty() const;
// [ 4] const VALUE *find(const KEY&) const;
// [ 4] allocator_type get_allocator() const;
// [ 4] size_type indexOf(const KEY&) const;
// [ 4] EQUAL key_eq() const;
// [ 4] size_type size() const;
// [ 5] ostream& print(ostream&, int level = 0, int sPL = 4) const;
//
// FREE OPERATORS
// [ 6] bool operator==(const PerfectHashMap&, const PerfectHashMap&);
// [ 6] bool operator!=(const PerfectHashMap&, const PerfectHashMap&);
// [ 5] ostream& operator<<(ostream&, const PerfectHashMap&);
//
// FREE FUNCTIONS
// [ 8] void swap(PerfectHashMap&, PerfectHashMap&);
// ----------------------------------------------------------------------------
// [ 1] BREATHING TEST
// [ 3] PerfectHashMap& gg(PerfectHashMap *object, const char *spec);
// [ 3] int ggg(PerfectHashMap *object, const char *spec, bool verbose);
// [10] BDEX STREAMING: not applicable
// [15] CONCERN: stored keys map to distinct slots; non-members rejected
// [15] CONCERN: adversarial key sets build successfully
// [15] CONCERN: the build is deterministic and order independent
// [15] CONCERN: other seeded hash algorithms are supported
// [15] CONCERN: absent keys are usually rejected without a comparison
// [15] CONCERN: integral keys are hashed correctly by the fast path
// [16] CONCERN: the build retries with new seeds, then reports failure
// [18] CONCERN: `PerfectHashMap` has the necessary type traits
// [19] USAGE EXAMPLE
// [-1] PERFORMANCE TEST: comparison with `bsl::unordered_map`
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

typedef bsls::Types::Uint64      Uint64;
typedef bsls::Types::Int64       Int64;
typedef bdlc::PerfectHashMap_Imp Imp;

/// The characters that may appear in a specification string (see `gg`).
static const char k_ALPHABET[] =
            "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";

static const bsl::size_t k_ALPHABET_LENGTH = sizeof k_ALPHABET - 1;

/// A table of distinct, valid specifications used by several test cases.
static const struct {
    int         d_line;  // source line number
    const char *d_spec;  // specification string
} SPECS[] = {
    { L_, ""                                                              },
    { L_, "A"                                                             },
    { L_, "B"                                                             },
    { L_, "AB"                                                            },
    { L_, "BC"                                                            },
    { L_, "ABC"                                                           },
    { L_, "ABCD"                                                          },
    { L_, "abcde"                                                         },
    { L_, "ABCDEFGH"                                                      },
    { L_, "HGFEDCBA9"                                                     },
    { L_, "ABCDEFGHIJKLMNOP"                                              },
    { L_, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789"},
};

static const bsl::size_t NUM_SPECS = sizeof SPECS / sizeof *SPECS;

// ============================================================================
//                       HELPER FUNCTIONS AND CLASSES
// ----------------------------------------------------------------------------

namespace {

/// Return `true` if the specified `spec` contains the specified `c`, and
/// `false` otherwise.
bool specContains(const char *spec, char c)
{
    return 0 != bsl::strchr(spec, c);
}

/// Return the unsigned decimal representation of the specified `value`,
/// appended to the specified `prefix`, using the specified `allocator`.
bsl::string decorate(const char       *prefix,
                     Uint64            value,
                     bslma::Allocator *allocator)
{
    bsl::string result(prefix, allocator);
    char        digits[32];
    int         numDigits = 0;
    do {
        digits[numDigits++] = static_cast<char>('0' + value % 10);
        value /= 10;
    } while (value);
    while (numDigits) {
        result.push_back(digits[--numDigits]);
    }
    return result;
}

                            // ================
                            // struct TestValue
                            // ================

/// This utility provides a mapping from an integer (typically a character
/// of a specification string) to a distinct value of the (template
/// parameter) `TYPE`.
template <class TYPE>
struct TestValue;

template <>
struct TestValue<int> {
    static int make(Uint64 i, bslma::Allocator *)
    {
        return static_cast<int>(i * 1000 + 17);
    }
};

template <>
struct TestValue<Int64> {
    static Int64 make(Uint64 i, bslma::Allocator *)
    {
        return static_cast<Int64>(i * 1000 + 17);
    }
};

template <>
struct TestValue<bsl::string> {
    static bsl::string make(Uint64 i, bslma::Allocator *allocator)
    {
        // Long enough to defeat the short-string optimization.

        return decorate("a string that is long enough to allocate memory #",
                        i,
                        allocator);
    }
};

template <>
struct TestValue<bsltf::AllocTestType> {
    static bsltf::AllocTestType make(Uint64 i, bslma::Allocator *allocator)
    {
        return bsltf::AllocTestType(static_cast<int>(i), allocator);
    }
};

                       // ==============================
                       // class CollidingHashAlgorithm
                       // ==============================

/// This seeded hashing algorithm behaves like
/// `bslh::DefaultSeededHashAlgorithm`, except that, for each of the first
/// `s_numCollidingSeeds` distinct seeds with which it is created (since the
/// last call to `reset`), every input hashes to the same value.  It is used
/// to test the retry logic of `PerfectHashMap::build`.
class CollidingHashAlgorithm {

    // CLASS DATA
    static Uint64 s_seeds[64];          // distinct seeds seen, in order
    static int    s_numSeeds;           // number of distinct seeds seen
    static int    s_numCollidingSeeds;  // number of seeds that collide

    // DATA
    bslh::DefaultSeededHashAlgorithm d_imp;        // real algorithm
    bool                             d_colliding;  // `true` if colliding

  public:
    // TYPES
    typedef Uint64 result_type;

    enum { k_SEED_LENGTH = 8 };

    // CLASS METHODS

    /// Return the number of distinct seeds seen since the last `reset`.
    static int numSeeds() { return s_numSeeds; }

    /// Forget all seeds seen, and set the number of colliding seeds to the
    /// specified `numCollidingSeeds`.
    static void reset(int numCollidingSeeds)
    {
        s_numSeeds          = 0;
        s_numCollidingSeeds = numCollidingSeeds;
    }

    // CREATORS
    explicit CollidingHashAlgorithm(const char *seed)
    : d_imp(seed)
    , d_colliding(false)
    {
        Uint64 value;
        bsl::memcpy(&value, seed, sizeof value);

        int index = 0;
        while (index < s_numSeeds && s_seeds[index] != value) {
            ++index;
        }
        if (index == s_numSeeds && s_numSeeds < 64) {
            s_seeds[s_numSeeds++] = value;
        }
        d_colliding = index < s_numCollidingSeeds;
    }

    // MANIPULATORS
    void operator()(const void *data, bsl::size_t numBytes)
    {
        d_imp(data, numBytes);
    }

    result_type computeHash()
    {
        const result_type result = d_imp.computeHash();
        return d_colliding ? 42 : result;
    }
};

Uint64 CollidingHashAlgorithm::s_seeds[64];
int    CollidingHashAlgorithm::s_numSeeds          = 0;
int    CollidingHashAlgorithm::s_numCollidingSeeds = 0;

                            // ===================
                            // class CountingEqual
                            // ===================

/// This equality functor for `int` counts the number of times it is called,
/// so that tests can observe how many key comparisons a lookup makes.
class CountingEqual {

    // CLASS DATA
    static int s_numCalls;  // number of calls since last `resetNumCalls`

  public:
    // CLASS METHODS

    /// Return the number of calls since the last call to `resetNumCalls`.
    static int numCalls() { return s_numCalls; }

    /// Set the number of calls to 0.
    static void resetNumCalls() { s_numCalls = 0; }

    // ACCESSORS

    /// Return `lhs == rhs` for the specified `lhs` and `rhs`, and increment
    /// the number of calls.
    bool operator()(int lhs, int rhs) const
    {
        ++s_numCalls;
        return lhs == rhs;
    }
};

int CountingEqual::s_numCalls = 0;

/// Build a `bdlc::PerfectHashMap` (with the default hashing algorithm, so
/// that keys are hashed by the integral-key fast path) whose keys are the
/// extreme values of the (template parameter) integral type `INT` and up to
/// the specified `numConsecutive` consecutive values starting at the
/// specified `first`, using the specified `allocator`; check that every key
/// is found with its value, and that other values of `INT` near them are not
/// found.  Use the specified `line` to report errors.
template <class INT>
void testIntegralKeys(int                   line,
                      INT                   first,
                      int                   numConsecutive,
                      bslma::Allocator     *allocator)
{
    typedef bsl::numeric_limits<INT> Limits;

    bsl::vector<bsl::pair<INT, int> > values(allocator);
    bsl::vector<INT>                  keys(allocator);

    keys.push_back(Limits::min());
    keys.push_back(Limits::max());
    for (int i = 0; i < numConsecutive; ++i) {
        const INT key = static_cast<INT>(first + i);
        if (key == Limits::min() || key == Limits::max()) {
            continue;
        }
        keys.push_back(key);
        if (key == Limits::max() - 1) {
            break;
        }
    }
    for (bsl::size_t i = 0; i < keys.size(); ++i) {
        values.push_back(bsl::make_pair(keys[i], static_cast<int>(i)));
    }

    bdlc::PerfectHashMap<INT, int>        mX(allocator);
    const bdlc::PerfectHashMap<INT, int>& X = mX;
    ASSERTV(line, 0 == mX.build(values.begin(), values.end()));
    ASSERTV(line, keys.size() == X.size());

    for (bsl::size_t i = 0; i < keys.size(); ++i) {
        const int *value = X.find(keys[i]);
        ASSERTV(line, i, value && static_cast<int>(i) == *value);
    }

    // Values just outside the consecutive run are absent (unless they are
    // the extreme values, which are present).

    const INT below = static_cast<INT>(first - 1);
    if (first != Limits::min() && below != Limits::min()) {
        ASSERTV(line, 0 == X.find(below));
    }
    if (numConsecutive < 100 && first + numConsecutive < Limits::max()) {
        ASSERTV(line, 0 == X.find(static_cast<INT>(first + numConsecutive)));
    }
}

/// Return the inverse of `PerfectHashMap_Imp::mix` applied to the specified
/// `value`.
Uint64 unmix(Uint64 value)
{
    struct Local {
        static Uint64 inverse(Uint64 odd)
        {
            Uint64 result = odd;
            for (int i = 0; i < 6; ++i) {
                result *= 2 - odd * result;
            }
            return result;
        }
    };

    Uint64 z = value ^ (value >> 31) ^ (value >> 62);
    z *= Local::inverse(0x94D049BB133111EBULL);
    z  = z ^ (z >> 27) ^ (z >> 54);
    z *= Local::inverse(0xBF58476D1CE4E5B9ULL);
    z  = z ^ (z >> 30) ^ (z >> 60);
    return z - 0x9E3779B97F4A7C15ULL;
}

/// Return the next value of the linear congruential generator whose state
/// is at the specified `state`.
Uint64 nextRandom(Uint64 *state)
{
    *state = *state * 6364136223846793005ULL + 1442695040888963407ULL;
    return *state >> 11;
}

/// Return a pseudo-random value spanning the full 64-bit range (as a hash
/// code from a `bslh` hashing algorithm does), and advance the specified
/// `state`.  Note that `nextRandom` returns only 53-bit values, all of which
/// are below `PerfectHashMap_Imp::k_DENSE_THRESHOLD`, so hash codes made with
/// it would all be assigned to the dense buckets.
Uint64 nextRandom64(Uint64 *state)
{
    const Uint64 high = nextRandom(state);
    return (high << 11) ^ nextRandom(state);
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
    return value;
}

template <>
bsl::string makeBenchKey<bsl::string>(Uint64 value)
{
    char buffer[40];
    snprintf(buffer,
             sizeof buffer,
             "sym.%llx.field",
             static_cast<unsigned long long>(value));
    return buffer;
}

/// Return the address of the value of the specified `key` in the specified
/// `map`, or 0 if `key` is absent.
template <class KEY>
const int *benchFind(const bdlc::PerfectHashMap<KEY, int>& map,
                     const KEY&                            key)
{
    return map.find(key);
}

/// Return the address of the value of the specified `key` in the specified
/// `map`, or 0 if `key` is absent.
template <class KEY>
const int *benchFind(const bsl::unordered_map<KEY, int>& map,
                     const KEY&                          key)
{
    typename bsl::unordered_map<KEY, int>::const_iterator it = map.find(key);
    return map.end() == it ? 0 : &it->second;
}

/// Return the average time, in nanoseconds, of the specified
/// `numLookups` lookups in the specified `map` of the keys in the specified
/// `queries` (used cyclically), loading into the specified `checksum` a
/// value that depends on every result.
template <class MAP, class KEY>
double benchLookups(const MAP&              map,
                    const bsl::vector<KEY>& queries,
                    Uint64                  numLookups,
                    Uint64                 *checksum)
{
    bsls::Stopwatch timer;
    Uint64          sum = 0;

    timer.start();
    for (Uint64 i = 0; i < numLookups; ++i) {
        const int *value = benchFind(map, queries[i % queries.size()]);
        sum += value ? *value : 1;
    }
    timer.stop();

    *checksum = sum;
    return timer.elapsedTime() / static_cast<double>(numLookups) * 1e9;
}

/// Print the build time, the lookup times for present and absent keys, and
/// the memory per key of `bdlc::PerfectHashMap` and `bsl::unordered_map`
/// having `numKeys` keys of the (template parameter) type `KEY`, labelled
/// with the specified `keyName`, using the specified `numLookups` lookups.
/// The behavior is undefined unless `0 < numKeys` and `0 < numLookups`.
template <class KEY>
void benchmark(const char *keyName, Uint64 numKeys, Uint64 numLookups)
{
    BSLS_ASSERT_OPT(0 < numKeys);
    BSLS_ASSERT_OPT(0 < numLookups);

    typedef bdlc::PerfectHashMap<KEY, int> PerfectMap;
    typedef bsl::unordered_map<KEY, int>   UnorderedMap;

    bslma::NewDeleteAllocator nda;

    bsl::vector<bsl::pair<KEY, int> > values(&nda);
    bsl::vector<KEY>                  present(&nda);
    bsl::vector<KEY>                  absent(&nda);

    Uint64 state = numKeys * 7 + 1;
    for (Uint64 i = 0; i < numKeys; ++i) {
        const KEY key = makeBenchKey<KEY>(nextRandom64(&state));
        values.push_back(bsl::make_pair(key, static_cast<int>(i)));
    }
    for (int i = 0; i < (1 << 20); ++i) {
        present.push_back(values[nextRandom64(&state) % numKeys].first);
        absent.push_back(makeBenchKey<KEY>(nextRandom64(&state)));
    }

    bsls::Stopwatch timer;

    bslma::TestAllocator pa("perfect", false);
    timer.start();
    PerfectMap perfect(values.begin(), values.end(), &pa);
    timer.stop();
    const double perfectBuild = timer.elapsedTime() * 1e3;

    bslma::TestAllocator ua("unordered", false);
    timer.reset();
    timer.start();
    UnorderedMap unordered(values.begin(),
                           values.end(),
                           0,
                           bsl::hash<KEY>(),
                           bsl::equal_to<KEY>(),
                           &ua);
    timer.stop();
    const double unorderedBuild = timer.elapsedTime() * 1e3;

    Uint64 c1, c2, c3, c4;

    const double perfectHit     = benchLookups(perfect,   present,
                                               numLookups, &c1);
    const double unorderedHit   = benchLookups(unordered, present,
                                               numLookups, &c2);
    const double perfectMiss    = benchLookups(perfect,   absent,
                                               numLookups, &c3);
    const double unorderedMiss  = benchLookups(unordered, absent,
                                               numLookups, &c4);
    ASSERTV(keyName, numKeys, c1 == c2);
    ASSERTV(keyName, numKeys, c3 == c4);

    printf("%-6s %-8llu build(ms) %8.2f %8.2f  hit(ns) %6.1f %6.1f  "
           "miss(ns) %6.1f %6.1f  bytes/key %5.1f %5.1f\n",
           keyName,
           static_cast<unsigned long long>(numKeys),
           perfectBuild,
           unorderedBuild,
           perfectHit,
           unorderedHit,
           perfectMiss,
           unorderedMiss,
           static_cast<double>(pa.numBytesInUse()) /
                                               static_cast<double>(numKeys),
           static_cast<double>(ua.numBytesInUse()) /
                                               static_cast<double>(numKeys));
}

}  // close unnamed namespace

// ============================================================================
//                              TEST DRIVER
// ----------------------------------------------------------------------------

                             // ================
                             // class TestDriver
                             // ================

/// This class template provides a namespace for the test cases that are run
/// for several combinations of the (template parameter) types `KEY` and
/// `VALUE`, hashed with the (template parameter) `HASH_ALGORITHM`.
template <class KEY,
          class VALUE,
          class HASH_ALGORITHM = bslh::DefaultSeededHashAlgorithm>
struct TestDriver {

    // TYPES
    typedef bdlc::PerfectHashMap<KEY, VALUE, HASH_ALGORITHM> Obj;
    typedef typename Obj::value_type                         Entry;
    typedef typename Obj::const_iterator                     Iter;
    typedef typename Obj::allocator_type                     Alloc;
    typedef bsl::vector<Entry>                               Entries;

    // CLASS METHODS

    /// Return the key corresponding to the specified `c`, using the
    /// specified `allocator`.
    static KEY key(char c, bslma::Allocator *allocator)
    {
        return TestValue<KEY>::make(static_cast<unsigned char>(c), allocator);
    }

    /// Return the value corresponding to the specified `c`, using the
    /// specified `allocator`.
    static VALUE value(char c, bslma::Allocator *allocator)
    {
        return TestValue<VALUE>::make(static_cast<unsigned char>(c) + 1000,
                                      allocator);
    }

    /// Append to the specified `entries` the (key, value) pair for each
    /// character in the specified `spec`.
    static void loadEntries(Entries *entries, const char *spec)
    {
        bslma::Allocator *allocator = entries->get_allocator().mechanism();
        for (const char *c = spec; *c; ++c) {
            const KEY   k = key(*c, allocator);
            const VALUE v = value(*c, allocator);
            entries->push_back(Entry(k, v, allocator));
        }
    }

    /// Build the specified `object` from the (key, value) pairs described
    /// by the specified `spec`, in which each character (from `k_ALPHABET`)
    /// denotes the pair `(key(c), value(c))`.  Return 0 on success, the
    /// index of the first invalid character if `spec` contains a character
    /// not in `k_ALPHABET`, and `strlen(spec)` if the build failed (e.g., due
    /// to a duplicate key).  Optionally specify `verboseFlag` to report
    /// errors.  Note that `object` is unchanged if 0 is not returned.
    static int ggg(Obj *object, const char *spec, bool verboseFlag = true)
    {
        const bsl::size_t length = bsl::strlen(spec);
        for (bsl::size_t i = 0; i < length; ++i) {
            if (!specContains(k_ALPHABET, spec[i])) {
                if (verboseFlag) {
                    cout << "Error, bad character ('" << spec[i]
                         << "') in spec \"" << spec << "\" at position "
                         << i << '.' << endl;
                }
                return static_cast<int>(i);                           // RETURN
            }
        }

        bslma::TestAllocator scratch("scratch", veryVeryVeryVerbose);
        Entries              entries(&scratch);
        loadEntries(&entries, spec);

        if (0 != object->build(entries.begin(), entries.end())) {
            if (verboseFlag) {
                cout << "Error, build failed for spec \"" << spec << "\"."
                     << endl;
            }
            return static_cast<int>(length);                          // RETURN
        }
        return 0;
    }

    /// Return, by reference, the specified `object` with its value built
    /// from the specified `spec` (see `ggg`).
    static Obj& gg(Obj *object, const char *spec)
    {
        ASSERTV(spec, 0 == ggg(object, spec));
        return *object;
    }

    /// Return `true` if the specified `object` contains exactly the (key,
    /// value) pairs described by the specified `spec` (which must contain
    /// distinct characters), each at a distinct slot, and rejects every
    /// other key of the alphabet; return `false` otherwise.  Report errors
    /// using the specified `line`.
    static bool verify(const Obj& object, const char *spec, int line)
    {
        bslma::TestAllocator scratch("scratch", veryVeryVeryVerbose);

        const int         numErrors = testStatus;
        const bsl::size_t length    = bsl::strlen(spec);

        ASSERTV(line, length, object.size(),  length == object.size());
        ASSERTV(line, (0 == length) == object.empty());
        ASSERTV(line, length == static_cast<bsl::size_t>(object.end()
                                                         - object.begin()));

        bsl::vector<int> seen(length, 0, &scratch);

        for (bsl::size_t i = 0; i < k_ALPHABET_LENGTH; ++i) {
            const char         c     = k_ALPHABET[i];
            const KEY          k     = key(c, &scratch);
            const VALUE       *v     = object.find(k);
            const bsl::size_t  index = object.indexOf(k);

            if (specContains(spec, c)) {
                ASSERTV(line, c, v);
                ASSERTV(line, c, object.contains(k));
                ASSERTV(line, c, 1 == object.count(k));
                ASSERTV(line, c, index < length);
                if (v && index < length) {
                    ASSERTV(line, c, value(c, &scratch) == *v);
                    ASSERTV(line, c, (object.begin() + index)->first == k);
                    ASSERTV(line, c, &(object.begin() + index)->second == v);
                    ASSERTV(line, c, 0 == seen[index]);
                    seen[index] = 1;
                }
            }
            else {
                ASSERTV(line, c, 0 == v);
                ASSERTV(line, c, !object.contains(k));
                ASSERTV(line, c, 0 == object.count(k));
                ASSERTV(line, c, length == index);
            }
        }

        for (Iter it = object.begin(); it != object.end(); ++it) {
            bool found = false;
            for (const char *c = spec; *c; ++c) {
                if (key(*c, &scratch) == it->first) {
                    found = true;
                }
            }
            ASSERTV(line, found);
        }

        return numErrors == testStatus;
    }

    // TEST CASES
    static void testCase2();
    static void testCase3();
    static void testCase4();
    static void testCase6();
    static void testCase7();
    static void testCase8();
    static void testCase9();
    static void testCase11();
    static void testCase12();
    static void testCase13();
    static void testCase14();
    static void testCase15();
    static void testCase16();
};

template <class KEY, class VALUE, class HASH_ALGORITHM>
void TestDriver<KEY, VALUE, HASH_ALGORITHM>::testCase2()
{
    // See test case 2 in `main` for the concerns and plan.

    bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

    {
        bslma::TestAllocator         da("default", veryVeryVeryVerbose);
        bslma::DefaultAllocatorGuard dag(&da);

        const Obj X;
        ASSERT(X.empty());
        ASSERT(0 == X.size());
        ASSERT(&da == X.get_allocator().mechanism());
        ASSERT(0 == da.numBlocksTotal());
    }

    for (bsl::size_t ti = 0; ti < NUM_SPECS; ++ti) {
        const int   LINE = SPECS[ti].d_line;
        const char *SPEC = SPECS[ti].d_spec;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        Entries entries(&sa);
        loadEntries(&entries, SPEC);

        {
            Obj mX(&oa);  const Obj& X = mX;
            ASSERTV(LINE, 0 == oa.numBlocksTotal());
            ASSERTV(LINE, &oa == X.get_allocator().mechanism());
            ASSERTV(LINE, X.empty());

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                ASSERTV(LINE, X.empty());
                ASSERTV(LINE, 0 == mX.build(entries.begin(), entries.end()));
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(LINE, verify(X, SPEC, LINE));

            bslma::TestAllocatorMonitor oam(&oa);
            mX.clear();
            ASSERTV(LINE, oam.isTotalSame());
            ASSERTV(LINE, verify(X, "", LINE));

            ASSERTV(LINE, 0 == mX.build(entries.begin(), entries.end()));
            ASSERTV(LINE, verify(X, SPEC, LINE));
        }
        ASSERTV(LINE, 0 == oa.numBlocksInUse());
    }
}

template <class KEY, class VALUE, class HASH_ALGORITHM>
void TestDriver<KEY, VALUE, HASH_ALGORITHM>::testCase3()
{
    // See test case 3 in `main` for the concerns and plan.

    bslma::TestAllocator oa("object", veryVeryVeryVerbose);

    for (bsl::size_t ti = 0; ti < NUM_SPECS; ++ti) {
        const int   LINE = SPECS[ti].d_line;
        const char *SPEC = SPECS[ti].d_spec;

        Obj mX(&oa);  const Obj& X = mX;
        ASSERTV(LINE, &mX == &gg(&mX, SPEC));
        ASSERTV(LINE, verify(X, SPEC, LINE));
    }

    static const struct {
        int         d_line;
        const char *d_spec;
        int         d_index;
    } DATA[] = {
        { L_, "",     0  },
        { L_, "A",    0  },
        { L_, " ",    0  },
        { L_, "A ",   1  },
        { L_, "AB+",  2  },
        { L_, "AA",   2  },
        { L_, "ABCB", 4  },
    };
    const bsl::size_t NUM_DATA = sizeof DATA / sizeof *DATA;

    for (bsl::size_t ti = 0; ti < NUM_DATA; ++ti) {
        const int   LINE  = DATA[ti].d_line;
        const char *SPEC  = DATA[ti].d_spec;
        const int   INDEX = DATA[ti].d_index;

        Obj mX(&oa);  const Obj& X = mX;
        gg(&mX, "XYZ");

        const int rc = ggg(&mX, SPEC, veryVerbose);
        ASSERTV(LINE, rc, INDEX == rc);
        if (0 != rc) {
            ASSERTV(LINE, verify(X, "XYZ", LINE));
        }
    }
}

template <class KEY, class VALUE, class HASH_ALGORITHM>
void TestDriver<KEY, VALUE, HASH_ALGORITHM>::testCase4()
{
    // See test case 4 in `main` for the concerns and plan.

    bslma::TestAllocator oa("object", veryVeryVeryVerbose);
    bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

    for (bsl::size_t ti = 0; ti < NUM_SPECS; ++ti) {
        const int   LINE = SPECS[ti].d_line;
        const char *SPEC = SPECS[ti].d_spec;

        Obj mX(&oa);  const Obj& X = mX;  gg(&mX, SPEC);

        bslma::TestAllocatorMonitor oam(&oa);

        ASSERTV(LINE, verify(X, SPEC, LINE));
        ASSERTV(LINE, X.begin()  == X.cbegin());
        ASSERTV(LINE, X.end()    == X.cend());
        ASSERTV(LINE, &oa == X.get_allocator().mechanism());

        const KEY k = key('A', &sa);
        ASSERTV(LINE, X.key_eq()(k, k));

        ASSERTV(LINE, oam.isTotalSame());
    }
}

template <class KEY, class VALUE, class HASH_ALGORITHM>
void TestDriver<KEY, VALUE, HASH_ALGORITHM>::testCase6()
{
    // See test case 6 in `main` for the concerns and plan.

    bslma::TestAllocator oa("object", veryVeryVeryVerbose);
    bslma::TestAllocator za("other",  veryVeryVeryVerbose);

    for (bsl::size_t ti = 0; ti < NUM_SPECS; ++ti) {
        const int   LINE1 = SPECS[ti].d_line;
        const char *SPEC1 = SPECS[ti].d_spec;

        Obj mX(&oa);  const Obj& X = mX;  gg(&mX, SPEC1);

        {
            bsl::string reversed(SPEC1, &oa);
            bsl::reverse(reversed.begin(), reversed.end());
            Obj mR(&za);  const Obj& R = mR;  gg(&mR, reversed.c_str());
            ASSERTV(LINE1, X == R);
            ASSERTV(LINE1, !(X != R));
        }

        for (bsl::size_t tj = 0; tj < NUM_SPECS; ++tj) {
            const int   LINE2 = SPECS[tj].d_line;
            const char *SPEC2 = SPECS[tj].d_spec;

            Obj mY(&za);  const Obj& Y = mY;  gg(&mY, SPEC2);

            bslma::TestAllocatorMonitor oam(&oa), zam(&za);

            const bool EXP = ti == tj;
            ASSERTV(LINE1, LINE2, EXP == (X == Y));
            ASSERTV(LINE1, LINE2, EXP == (Y == X));
            ASSERTV(LINE1, LINE2, !EXP == (X != Y));
            ASSERTV(LINE1, LINE2, !EXP == (Y != X));

            ASSERTV(LINE1, LINE2, oam.isTotalSame());
            ASSERTV(LINE1, LINE2, zam.isTotalSame());
        }
    }

    if (verbose) cout << "\tDifferent values for the same keys." << endl;
    {
        Entries entries(&oa);
        loadEntries(&entries, "ABCDE");

        Obj mX(entries.begin(), entries.end(), &oa);  const Obj& X = mX;

        const VALUE Z = value('Z', &oa);
        Entries     modified(&oa);
        for (bsl::size_t i = 0; i < entries.size(); ++i) {
            modified.push_back(Entry(entries[i].first,
                                     i == 3 ? Z : entries[i].second,
                                     &oa));
        }
        Obj mY(modified.begin(), modified.end(), &oa);  const Obj& Y = mY;

        ASSERT(!(X == Y));
        ASSERT(  X != Y);
    }
}

template <class KEY, class VALUE, class HASH_ALGORITHM>
void TestDriver<KEY, VALUE, HASH_ALGORITHM>::testCase7()
{
    // See test case 7 in `main` for the concerns and plan.

    for (bsl::size_t ti = 0; ti < NUM_SPECS; ++ti) {
        const int   LINE = SPECS[ti].d_line;
        const char *SPEC = SPECS[ti].d_spec;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other",  veryVeryVeryVerbose);

        Obj mY(&oa);  const Obj& Y = mY;  gg(&mY, SPEC);

        BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(za) {
            const Obj X(Y, &za);
            ASSERTV(LINE, verify(X, SPEC, LINE));
            ASSERTV(LINE, X == Y);
            ASSERTV(LINE, &za == X.get_allocator().mechanism());
        } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

        {
            bslma::TestAllocator         da("default", veryVeryVeryVerbose);
            bslma::DefaultAllocatorGuard dag(&da);

            const Obj X(Y);
            ASSERTV(LINE, verify(X, SPEC, LINE));
            ASSERTV(LINE, &da == X.get_allocator().mechanism());
        }

        ASSERTV(LINE, verify(Y, SPEC, LINE));
        ASSERTV(LINE, 0 == za.numBlocksInUse());
    }
}

template <class KEY, class VALUE, class HASH_ALGORITHM>
void TestDriver<KEY, VALUE, HASH_ALGORITHM>::testCase8()
{
    // See test case 8 in `main` for the concerns and plan.

    for (bsl::size_t ti = 0; ti < NUM_SPECS; ++ti) {
        const int   LINE1 = SPECS[ti].d_line;
        const char *SPEC1 = SPECS[ti].d_spec;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other",  veryVeryVeryVerbose);

        {
            Obj mW(&oa);  const Obj& W = mW;  gg(&mW, SPEC1);

            bslma::TestAllocatorMonitor oam(&oa);
            mW.swap(mW);
            ASSERTV(LINE1, verify(W, SPEC1, LINE1));
            swap(mW, mW);
            ASSERTV(LINE1, verify(W, SPEC1, LINE1));
            ASSERTV(LINE1, oam.isTotalSame());
        }

        for (bsl::size_t tj = 0; tj < NUM_SPECS; ++tj) {
            const int   LINE2 = SPECS[tj].d_line;
            const char *SPEC2 = SPECS[tj].d_spec;

            {
                Obj mX(&oa);  const Obj& X = mX;  gg(&mX, SPEC1);
                Obj mY(&oa);  const Obj& Y = mY;  gg(&mY, SPEC2);

                bslma::TestAllocatorMonitor oam(&oa);

                mX.swap(mY);
                ASSERTV(LINE1, LINE2, verify(X, SPEC2, LINE2));
                ASSERTV(LINE1, LINE2, verify(Y, SPEC1, LINE1));

                swap(mX, mY);
                ASSERTV(LINE1, LINE2, verify(X, SPEC1, LINE1));
                ASSERTV(LINE1, LINE2, verify(Y, SPEC2, LINE2));
                ASSERTV(LINE1, LINE2, oam.isTotalSame());
            }
            {
                Obj mX(&oa);  const Obj& X = mX;  gg(&mX, SPEC1);
                Obj mY(&za);  const Obj& Y = mY;  gg(&mY, SPEC2);

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    ASSERTV(LINE1, LINE2, verify(X, SPEC1, LINE1));
                    ASSERTV(LINE1, LINE2, verify(Y, SPEC2, LINE2));

                    swap(mX, mY);
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                ASSERTV(LINE1, LINE2, verify(X, SPEC2, LINE2));
                ASSERTV(LINE1, LINE2, verify(Y, SPEC1, LINE1));
                ASSERTV(LINE1, LINE2, &oa == X.get_allocator().mechanism());
                ASSERTV(LINE1, LINE2, &za == Y.get_allocator().mechanism());
            }
        }
        ASSERTV(LINE1, 0 == oa.numBlocksInUse());
        ASSERTV(LINE1, 0 == za.numBlocksInUse());
    }

    if (verbose) cout << "\tNegative testing." << endl;
    {
        bsls::AssertTestHandlerGuard hG;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other",  veryVeryVeryVerbose);

        Obj mA(&oa);  Obj mB(&oa);  Obj mZ(&za);

        ASSERT_SAFE_PASS(mA.swap(mB));
        ASSERT_SAFE_FAIL(mA.swap(mZ));
    }
}

template <class KEY, class VALUE, class HASH_ALGORITHM>
void TestDriver<KEY, VALUE, HASH_ALGORITHM>::testCase9()
{
    // See test case 9 in `main` for the concerns and plan.

    for (bsl::size_t ti = 0; ti < NUM_SPECS; ++ti) {
        const int   LINE1 = SPECS[ti].d_line;
        const char *SPEC1 = SPECS[ti].d_spec;

        for (bsl::size_t tj = 0; tj < NUM_SPECS; ++tj) {
            const int   LINE2 = SPECS[tj].d_line;
            const char *SPEC2 = SPECS[tj].d_spec;

            bslma::TestAllocator oa("object", veryVeryVeryVerbose);
            bslma::TestAllocator za("other",  veryVeryVeryVerbose);

            Obj mX(&oa);  const Obj& X = mX;  gg(&mX, SPEC1);
            Obj mY(&za);  const Obj& Y = mY;  gg(&mY, SPEC2);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                ASSERTV(LINE1, LINE2, verify(X, SPEC1, LINE1));

                Obj *mR = &(mX = Y);
                ASSERTV(LINE1, LINE2, mR == &mX);
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(LINE1, LINE2, verify(X, SPEC2, LINE2));
            ASSERTV(LINE1, LINE2, verify(Y, SPEC2, LINE2));
            ASSERTV(LINE1, LINE2, X == Y);
            ASSERTV(LINE1, LINE2, &oa == X.get_allocator().mechanism());
        }

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        Obj mX(&oa);  const Obj& X = mX;  gg(&mX, SPEC1);

        bslma::TestAllocatorMonitor oam(&oa);

        Obj *mR = &(mX = X);
        ASSERTV(LINE1, mR == &mX);
        ASSERTV(LINE1, verify(X, SPEC1, LINE1));
        ASSERTV(LINE1, oam.isTotalSame());
    }
}

template <class KEY, class VALUE, class HASH_ALGORITHM>
void TestDriver<KEY, VALUE, HASH_ALGORITHM>::testCase11()
{
    // See test case 11 in `main` for the concerns and plan.

    typedef bslmf::MovableRefUtil MoveUtil;

    for (bsl::size_t ti = 0; ti < NUM_SPECS; ++ti) {
        const int   LINE = SPECS[ti].d_line;
        const char *SPEC = SPECS[ti].d_spec;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other",  veryVeryVeryVerbose);

        {
            Obj mY(&oa);  const Obj& Y = mY;  gg(&mY, SPEC);

            bslma::TestAllocatorMonitor oam(&oa);

            const Obj X(MoveUtil::move(mY));
            ASSERTV(LINE, verify(X, SPEC, LINE));
            ASSERTV(LINE, &oa == X.get_allocator().mechanism());
            ASSERTV(LINE, oam.isTotalSame());

            // The source is valid and reusable.

            ASSERTV(LINE, &oa == Y.get_allocator().mechanism());
            gg(&mY, "XYZ");
            ASSERTV(LINE, verify(Y, "XYZ", LINE));
        }
        {
            Obj mY(&oa);  gg(&mY, SPEC);

            bslma::TestAllocatorMonitor oam(&oa);

            const Obj X(MoveUtil::move(mY), &oa);
            ASSERTV(LINE, verify(X, SPEC, LINE));
            ASSERTV(LINE, &oa == X.get_allocator().mechanism());
            ASSERTV(LINE, oam.isTotalSame());
        }
        {
            Obj mY(&oa);  const Obj& Y = mY;  gg(&mY, SPEC);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(za) {
                const Obj X(MoveUtil::move(mY), &za);
                ASSERTV(LINE, verify(X, SPEC, LINE));
                ASSERTV(LINE, &za == X.get_allocator().mechanism());
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(LINE, verify(Y, SPEC, LINE));
        }

        ASSERTV(LINE, 0 == oa.numBlocksInUse());
        ASSERTV(LINE, 0 == za.numBlocksInUse());
    }
}

template <class KEY, class VALUE, class HASH_ALGORITHM>
void TestDriver<KEY, VALUE, HASH_ALGORITHM>::testCase12()
{
    // See test case 12 in `main` for the concerns and plan.

    typedef bslmf::MovableRefUtil MoveUtil;

    for (bsl::size_t ti = 0; ti < NUM_SPECS; ++ti) {
        const int   LINE1 = SPECS[ti].d_line;
        const char *SPEC1 = SPECS[ti].d_spec;

        for (bsl::size_t tj = 0; tj < NUM_SPECS; ++tj) {
            const int   LINE2 = SPECS[tj].d_line;
            const char *SPEC2 = SPECS[tj].d_spec;

            bslma::TestAllocator oa("object", veryVeryVeryVerbose);
            bslma::TestAllocator za("other",  veryVeryVeryVerbose);

            {
                Obj mX(&oa);  const Obj& X = mX;  gg(&mX, SPEC1);
                Obj mY(&oa);                      gg(&mY, SPEC2);

                bslma::TestAllocatorMonitor oam(&oa);

                Obj *mR = &(mX = MoveUtil::move(mY));
                ASSERTV(LINE1, LINE2, mR == &mX);
                ASSERTV(LINE1, LINE2, verify(X, SPEC2, LINE2));
                ASSERTV(LINE1, LINE2, oam.isTotalSame());
                ASSERTV(LINE1, LINE2, &oa == X.get_allocator().mechanism());
            }
            {
                Obj mX(&oa);  const Obj& X = mX;  gg(&mX, SPEC1);
                Obj mY(&za);  const Obj& Y = mY;  gg(&mY, SPEC2);

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    mX = MoveUtil::move(mY);
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                ASSERTV(LINE1, LINE2, verify(X, SPEC2, LINE2));
                ASSERTV(LINE1, LINE2, verify(Y, SPEC2, LINE2));
                ASSERTV(LINE1, LINE2, &oa == X.get_allocator().mechanism());
            }
            ASSERTV(LINE1, LINE2, 0 == oa.numBlocksInUse());
            ASSERTV(LINE1, LINE2, 0 == za.numBlocksInUse());
        }

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        Obj mX(&oa);  const Obj& X = mX;  gg(&mX, SPEC1);

        bslma::TestAllocatorMonitor oam(&oa);

        mX = MoveUtil::move(mX);
        ASSERTV(LINE1, verify(X, SPEC1, LINE1));
        ASSERTV(LINE1, oam.isTotalSame());
    }
}

template <class KEY, class VALUE, class HASH_ALGORITHM>
void TestDriver<KEY, VALUE, HASH_ALGORITHM>::testCase13()
{
    // See test case 13 in `main` for the concerns and plan.

    bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

    if (verbose) cout << "\tBuild over every prior value." << endl;
    for (bsl::size_t ti = 0; ti < NUM_SPECS; ++ti) {
        const int   LINE1 = SPECS[ti].d_line;
        const char *SPEC1 = SPECS[ti].d_spec;

        for (bsl::size_t tj = 0; tj < NUM_SPECS; ++tj) {
            const int   LINE2 = SPECS[tj].d_line;
            const char *SPEC2 = SPECS[tj].d_spec;

            bslma::TestAllocator oa("object", veryVeryVeryVerbose);

            Entries entries(&sa);
            loadEntries(&entries, SPEC2);

            Obj mX(&oa);  const Obj& X = mX;
            gg(&mX, SPEC1);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                ASSERTV(LINE1, LINE2, verify(X, SPEC1, LINE1));

                ASSERTV(LINE1, LINE2, Obj::e_SUCCESS ==
                                       mX.build(entries.begin(),
                                                entries.end()));
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(LINE1, LINE2, verify(X, SPEC2, LINE2));

            mX.clear();
            gg(&mX, SPEC1);
            ASSERTV(LINE1, LINE2, verify(X, SPEC1, LINE1));
        }
    }

    if (verbose) cout << "\tDuplicate keys." << endl;
    {
        static const struct {
            int         d_line;
            const char *d_spec;
        } DATA[] = {
            { L_, "AA"          },
            { L_, "ABA"         },
            { L_, "ABB"         },
            { L_, "AAA"         },
            { L_, "ABCDEFGHIJA" },
            { L_, "ABCDEFGHIJJ" },
            { L_, "ABCABC"      },
        };
        const bsl::size_t NUM_DATA = sizeof DATA / sizeof *DATA;

        for (bsl::size_t ti = 0; ti < NUM_DATA; ++ti) {
            const int   LINE = DATA[ti].d_line;
            const char *SPEC = DATA[ti].d_spec;

            bslma::TestAllocator oa("object", veryVeryVeryVerbose);

            Entries entries(&sa);
            loadEntries(&entries, SPEC);

            Obj mX(&oa);  const Obj& X = mX;
            gg(&mX, "XYZ");

            const bsls::Types::Int64 inUse = oa.numBlocksInUse();

            ASSERTV(LINE, Obj::e_DUPLICATE_KEY ==
                                     mX.build(entries.begin(), entries.end()));
            ASSERTV(LINE, inUse == oa.numBlocksInUse());
            ASSERTV(LINE, verify(X, "XYZ", LINE));

            ASSERTV(LINE, 0 != ggg(&mX, SPEC, false));
            ASSERTV(LINE, verify(X, "XYZ", LINE));
        }
    }

    if (verbose) cout << "\tInput iterators and conversions." << endl;
    {
        typedef bsltf::InputIterator<const Entry> InputIter;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        Entries entries(&sa);
        loadEntries(&entries, "QWERTY");

        Obj mX(&oa);  const Obj& X = mX;
        ASSERT(0 == mX.build(InputIter(&entries[0]),
                             InputIter(&entries[0] + entries.size())));
        ASSERT(verify(X, "QWERTY", L_));

        bsl::vector<bsl::pair<KEY, VALUE> > pairs(&sa);
        for (const char *c = "asdf"; *c; ++c) {
            pairs.push_back(bsl::pair<KEY, VALUE>(key(*c, &sa),
                                                  value(*c, &sa),
                                                  &sa));
        }
        ASSERT(0 == mX.build(pairs.begin(), pairs.end()));
        ASSERT(verify(X, "asdf", L_));

        // Empty input via input iterators.

        ASSERT(0 == mX.build(InputIter(0), InputIter(0)));
        ASSERT(verify(X, "", L_));
    }
}

template <class KEY, class VALUE, class HASH_ALGORITHM>
void TestDriver<KEY, VALUE, HASH_ALGORITHM>::testCase14()
{
    // See test case 14 in `main` for the concerns and plan.

    bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

    for (bsl::size_t ti = 0; ti < NUM_SPECS; ++ti) {
        const int   LINE = SPECS[ti].d_line;
        const char *SPEC = SPECS[ti].d_spec;

        Entries entries(&sa);
        loadEntries(&entries, SPEC);

        {
            bslma::TestAllocator         da("default", veryVeryVeryVerbose);
            bslma::DefaultAllocatorGuard dag(&da);

            const Obj X(entries.begin(), entries.end());
            ASSERTV(LINE, verify(X, SPEC, LINE));
            ASSERTV(LINE, &da == X.get_allocator().mechanism());
        }

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
            const Obj X(entries.begin(), entries.end(), &oa);
            ASSERTV(LINE, verify(X, SPEC, LINE));
            ASSERTV(LINE, &oa == X.get_allocator().mechanism());
        } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

        // Single-pass input iterators.

        {
            typedef bsltf::InputIterator<const Entry> InputIter;

            const Entry *BEGIN = entries.empty() ? 0 : &entries[0];

            const Obj X(InputIter(BEGIN),
                        InputIter(BEGIN + entries.size()),
                        &oa);
            ASSERTV(LINE, verify(X, SPEC, LINE));
        }

        ASSERTV(LINE, 0 == oa.numBlocksInUse());
    }

    if (verbose) cout << "\tNegative testing." << endl;
    {
        bsls::AssertTestHandlerGuard hG;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        Entries good(&sa);
        loadEntries(&good, "ABC");
        Entries bad(&sa);
        loadEntries(&bad, "ABCA");

        ASSERT_PASS(Obj(good.begin(), good.end(), &oa));
        ASSERT_FAIL(Obj(bad.begin(), bad.end(), &oa));
        ASSERT(0 == oa.numBlocksInUse());
    }

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
    if (verbose) cout << "\tInitializer lists." << endl;
    {
        // The elements of an initializer list are copied without an
        // allocator, so a test default allocator is installed.

        bslma::TestAllocator         da("default", veryVeryVeryVerbose);
        bslma::DefaultAllocatorGuard dag(&da);

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        const Entry A(key('A', &sa), value('A', &sa), &sa);
        const Entry B(key('B', &sa), value('B', &sa), &sa);
        const Entry C(key('C', &sa), value('C', &sa), &sa);

        const Obj X({ A, B, C }, &oa);
        ASSERT(verify(X, "ABC", L_));

        const Obj Y(bsl::initializer_list<Entry>(), &oa);
        ASSERT(verify(Y, "", L_));

        Obj mZ(&oa);  const Obj& Z = mZ;
        ASSERT(Obj::e_SUCCESS       == mZ.build({ C, A }));
        ASSERT(verify(Z, "AC", L_));
        ASSERT(Obj::e_DUPLICATE_KEY == mZ.build({ C, A, C }));
        ASSERT(verify(Z, "AC", L_));
        ASSERT(Obj::e_SUCCESS       ==
                                   mZ.build(bsl::initializer_list<Entry>()));
        ASSERT(verify(Z, "", L_));
    }
#endif
}

template <class KEY, class VALUE, class HASH_ALGORITHM>
void TestDriver<KEY, VALUE, HASH_ALGORITHM>::testCase15()
{
    // See test case 15 in `main` for the concerns and plan.

    bslma::TestAllocator oa("object", veryVeryVeryVerbose);
    bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

    static const bsl::size_t SIZES[] = {
        0, 1, 2, 3, 4, 5, 7, 8, 9, 15, 16, 17, 31, 32, 33, 63, 64, 65, 98, 99,
        100, 101, 127, 128, 129, 197, 198, 199, 255, 256, 257, 500, 1000, 2047,
        2048, 4321
    };

    const bsl::size_t NUM_SIZES = sizeof SIZES / sizeof *SIZES;

    for (bsl::size_t ti = 0; ti < NUM_SIZES; ++ti) {
        const bsl::size_t N = SIZES[ti];

        if (veryVerbose) { T_ P(N) }

        // Distinct random numbers: odd numbers are stored, even ones are
        // not.

        Uint64           state = 12345 + N;
        Entries          entries(&sa);
        bsl::vector<KEY> others(&sa);
        for (bsl::size_t i = 0; i < N; ++i) {
            const Uint64 r = (nextRandom(&state) & 0xFFFFFFFULL) * 1024 + i;
            entries.push_back(Entry(TestValue<KEY>::make(2 * r + 1, &sa),
                                    TestValue<VALUE>::make(i, &sa),
                                    &sa));
            others.push_back(TestValue<KEY>::make(2 * r, &sa));
        }

        Obj mX(&oa);  const Obj& X = mX;
        ASSERTV(N, 0 == mX.build(entries.begin(), entries.end()));
        ASSERTV(N, X.size(), N == X.size());

        bsl::vector<char> seen(N, 0, &sa);
        for (bsl::size_t i = 0; i < N; ++i) {
            const VALUE *v = X.find(entries[i].first);
            ASSERTV(N, i, v);
            if (v) {
                ASSERTV(N, i, entries[i].second == *v);
            }
            const bsl::size_t index = X.indexOf(entries[i].first);
            ASSERTV(N, i, index < N);
            if (index < N) {
                ASSERTV(N, i, 0 == seen[index]);
                seen[index] = 1;
            }
            ASSERTV(N, i, !X.contains(others[i]));
            ASSERTV(N, i, N == X.indexOf(others[i]));
        }

        Entries reversed(entries.rbegin(), entries.rend(), &sa);
        Obj     mY(&oa);  const Obj& Y = mY;
        ASSERTV(N, 0 == mY.build(reversed.begin(), reversed.end()));
        ASSERTV(N, X == Y);
        for (bsl::size_t i = 0; i < N; ++i) {
            ASSERTV(N, i, (X.begin() + i)->first == (Y.begin() + i)->first);
        }
    }

    ASSERT(0 == oa.numBlocksInUse());
}

template <class KEY, class VALUE, class HASH_ALGORITHM>
void TestDriver<KEY, VALUE, HASH_ALGORITHM>::testCase16()
{
    // See test case 16 in `main` for the concerns and plan.

    bslma::TestAllocator oa("object", veryVeryVeryVerbose);

    const char *SPEC = "ABCDEFGHIJ";

    if (verbose) cout << "\tSuccess after retries." << endl;
    for (int n = 0; n < Obj::k_MAX_BUILD_ATTEMPTS; ++n) {
        CollidingHashAlgorithm::reset(n);

        Obj mX(&oa);  const Obj& X = mX;
        ASSERTV(n, 0 == ggg(&mX, SPEC));
        ASSERTV(n, CollidingHashAlgorithm::numSeeds(),
                n + 1 == CollidingHashAlgorithm::numSeeds());
        ASSERTV(n, verify(X, SPEC, L_));
    }

    if (verbose) cout << "\tFailure after the maximum attempts." << endl;
    {
        CollidingHashAlgorithm::reset(1000);

        Obj mX(&oa);  const Obj& X = mX;
        gg(&mX, "A");  // single key: always succeeds

        CollidingHashAlgorithm::reset(1000);

        bslma::TestAllocator scratch("scratch", veryVeryVeryVerbose);
        Entries              entries(&scratch);
        loadEntries(&entries, SPEC);

        const bsls::Types::Int64 inUse = oa.numBlocksInUse();

        ASSERT(Obj::e_BUILD_FAILURE == mX.build(entries.begin(),
                                                 entries.end()));
        ASSERTV(CollidingHashAlgorithm::numSeeds(),
                Obj::k_MAX_BUILD_ATTEMPTS ==
                                         CollidingHashAlgorithm::numSeeds());
        ASSERT(inUse == oa.numBlocksInUse());
        ASSERT(verify(X, "A", L_));
    }

    if (verbose) cout << "\tDuplicates with colliding hashes." << endl;
    {
        static const char *DUPS[] = { "AA", "ABA", "BACDEFA", "ABCDEFGHIJA" };

        for (bsl::size_t i = 0; i < sizeof DUPS / sizeof *DUPS; ++i) {
            CollidingHashAlgorithm::reset(1000);

            bslma::TestAllocator scratch("scratch", veryVeryVeryVerbose);
            Entries              entries(&scratch);
            loadEntries(&entries, DUPS[i]);

            Obj mX(&oa);  const Obj& X = mX;
            ASSERTV(DUPS[i], Obj::e_DUPLICATE_KEY ==
                                     mX.build(entries.begin(), entries.end()));
            ASSERTV(DUPS[i], 1 == CollidingHashAlgorithm::numSeeds());
            ASSERTV(DUPS[i], X.empty());
        }
    }

    ASSERT(0 == oa.numBlocksInUse());
}

/// Run the specified test-case `FUNCTION` for each of the configurations
/// of `TestDriver` used by this test driver.
#define RUN_EACH_CONFIG(FUNCTION)                                             \
    TestDriver<int,         int>::FUNCTION();                                 \
    TestDriver<bsl::string, int>::FUNCTION();                                 \
    TestDriver<int,         bsl::string>::FUNCTION();                         \
    TestDriver<bsl::string, bsl::string>::FUNCTION();                         \
    TestDriver<bsl::string, bsltf::AllocTestType>::FUNCTION();                \
    TestDriver<Int64,       int, bslh::SipHashAlgorithm>::FUNCTION();         \
    TestDriver<bsl::string, int, bslh::WyHashIncrementalAlgorithm>::FUNCTION()

// ============================================================================
//                              USAGE EXAMPLE
// ----------------------------------------------------------------------------

namespace usage_example_1 {

///Example 1: A Static Table of Currency Attributes
/// - - - - - - - - - - - - - - - - - - - - - - - -
// Suppose we need to look up the number of decimal places (the "minor unit")
// of a currency given its three-letter ISO 4217 code.  The set of currencies
// that our application supports is fixed when the application starts, and is
// queried many times, so a `bdlc::PerfectHashMap` is a good fit.
//
// First, we define the data from which our table is built:
// ```
    struct CurrencyData {
        const char *d_code;        // ISO 4217 alphabetic code
        int         d_minorUnits;  // number of decimal places
    };

    static const CurrencyData currencyData[] = {
        { "USD", 2 }, { "EUR", 2 }, { "JPY", 0 }, { "GBP", 2 },
        { "CHF", 2 }, { "KWD", 3 }, { "BHD", 3 }, { "CLF", 4 },
        { "KRW", 0 }, { "INR", 2 }, { "CAD", 2 }, { "AUD", 2 },
    };

    const bsl::size_t numCurrencies = sizeof  currencyData
                                    / sizeof *currencyData;
// ```

}  // close namespace usage_example_1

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

        if (verbose) cout << "\nUSAGE EXAMPLE"
                             "\n=============" << endl;

        using namespace usage_example_1;

// Then, we define the type of our table.  As the currency codes are string
// literals having static storage duration, we can use `bsl::string_view` as
// the key type, so that neither the keys nor lookups allocate memory:
// ```
    typedef bdlc::PerfectHashMap<bsl::string_view, int> CurrencyTable;
// ```
// Next, we gather the data into a sequence of (key, value) pairs:
// ```
    bslma::TestAllocator oa("object", veryVeryVeryVerbose);

    bsl::vector<CurrencyTable::value_type> entries(&oa);
    for (bsl::size_t i = 0; i < numCurrencies; ++i) {
        entries.push_back(CurrencyTable::value_type(
                                                currencyData[i].d_code,
                                                currencyData[i].d_minorUnits));
    }
// ```
// Then, we create an empty table, and build it from the sequence.  `build`
// returns 0 on success; it would fail if, for example, the sequence contained
// the same currency code twice:
// ```
    CurrencyTable table(&oa);

    int rc = table.build(entries.begin(), entries.end());
    ASSERT(0             == rc);
    ASSERT(numCurrencies == table.size());
// ```
// Now, we look up the minor units of a few currencies.  `find` returns the
// address of the value associated with a key, or 0 if the key is not in the
// table:
// ```
    const int *minorUnits = table.find("KWD");
    ASSERT(minorUnits);
    ASSERT(3 == *minorUnits);

    ASSERT(0 == *table.find("JPY"));
    ASSERT(2 == *table.find("USD"));
// ```
// Notice that a code that is not in the table is reliably rejected, even
// though the perfect hash function maps it to *some* slot of the table:
// ```
    ASSERT(0 == table.find("XYZ"));
    ASSERT(false == table.contains("usd"));
// ```
// Finally, we observe that each currency occupies a distinct slot, and that
// iteration visits each of the (key, value) pairs exactly once, in slot
// order:
// ```
    int total = 0;
    for (CurrencyTable::const_iterator it  = table.begin();
                                       it != table.end();
                                       ++it) {
        ASSERT(&it->second == table.find(it->first));
        total += it->second;
    }
    ASSERT(24 == total);
// ```
      } break;
      case 18: {
        // --------------------------------------------------------------------
        // TYPE TRAITS
        //
        // Concerns:
        // 1. `PerfectHashMap` and `PerfectHashMap_Imp` declare the
        //    `bslma::UsesBslmaAllocator` trait, and `PerfectHashMap` the
        //    `bslalg::HasStlIterators` trait.
        //
        // 2. `allocator_type` is `bsl::allocator<>`.
        //
        // Plan:
        // 1. Assert the traits and the type.  (C-1,2)
        //
        // Testing:
        //   CONCERN: `PerfectHashMap` has the necessary type traits
        // --------------------------------------------------------------------

        if (verbose) cout << "\nTYPE TRAITS"
                             "\n===========" << endl;

        typedef bdlc::PerfectHashMap<int, int>         IntMap;
        typedef bdlc::PerfectHashMap<bsl::string, int> StringMap;

        ASSERT(bslma::UsesBslmaAllocator<IntMap>::value);
        ASSERT(bslma::UsesBslmaAllocator<StringMap>::value);
        ASSERT(bslma::UsesBslmaAllocator<Imp>::value);
        ASSERT(bslalg::HasStlIterators<IntMap>::value);
        ASSERT(bslalg::HasStlIterators<StringMap>::value);

        ASSERT((bsl::is_same<IntMap::allocator_type,
                             bsl::allocator<> >::value));
        ASSERT((bsl::is_same<IntMap::value_type,
                             bsl::pair<const int, int> >::value));
      } break;
      case 17: {
        // --------------------------------------------------------------------
        // COMPONENT-PRIVATE CLASS 'PerfectHashMap_Imp'
        //
        // Concerns:
        // 1. `mix` is a bijection (it has an inverse), and `bucket` and
        //    `position` return values in range.  `multiplyHigh` returns the
        //    high half of the 128-bit product, and `fastMod` returns
        //    `(value mod 2^32) mod divisor` for every divisor in
        //    `[1, 2^32)`, including the extremes.  The overloads of `bucket`
        //    and `position` that take multipliers agree with those that do
        //    not.
        //
        // 2. A function built from `n` distinct hash codes maps them to the
        //    `n` distinct slots in `[0, n)`, and has the documented table
        //    size (`(n + n / 99) | 1`) and number of buckets
        //    (`ceil(7 * n / max(1, floor(log2(n))))`).
        //
        // 3. Identical hash codes are reported as `e_HASH_COLLISION`, with
        //    every colliding index, grouped and sorted.
        //
        // 4. A bucket whose keys cannot be separated by any pilot is
        //    reported as `e_PILOT_SEARCH_FAILURE`.
        //
        // 5. A failed build leaves the object unchanged and leaks no memory;
        //    `build` is exception neutral with the strong guarantee.
        //
        // 6. `reset`, `swap`, the copy constructor, and `get_allocator` work
        //    as documented.
        //
        // 7. Preconditions are checked in appropriate build modes.
        //
        // Plan:
        // 1. Check `mix(unmix(x)) == x` for many `x`, and the ranges of
        //    `bucket` and `position`.  Check `multiplyHigh` against a
        //    product computed from 32-bit halves, and `fastMod` against `%`
        //    for many values and divisors, including 1, 2, and
        //    `2^32 - 1`.  (C-1)
        //
        // 2. Build from pseudo-random hash codes of many sizes, and from the
        //    mixed values of consecutive integers (as `PerfectHashMap` does);
        //    check the slot permutation and the parameters.  (C-2)
        //
        // 3. Build from hash codes with duplicates.  (C-3)
        //
        // 4. Using `unmix`, construct three hash codes in the same bucket
        //    whose mixed values differ only in their low bits, in a pattern
        //    that no pilot can map to three distinct positions modulo the
        //    table size of 3.  (C-4)
        //
        // 5. Build within the exception-test loop.  (C-5)
        //
        // 6. Exercise the remaining methods.  (C-6)
        //
        // 7. Use `ASSERT_SAFE_FAIL` / `ASSERT_FAIL`.  (C-7)
        //
        // Testing:
        //   static Uint64 bucket(Uint64, Uint64, Uint64);
        //   static Uint64 mix(Uint64);
        //   static Uint64 position(Uint64, Uint64, Uint64);
        //   static Uint64 position(Uint64, Uint64, Uint64, Uint64);
        //   static Uint64 bucket(Uint64, Uint64, Uint64, Uint64, Uint64);
        //   static Uint64 fastMod(Uint64, Uint64, Uint64);
        //   static Uint64 fastModMultiplier(Uint64);
        //   static Uint64 multiplyHigh(Uint64, Uint64);
        //   PerfectHashMap_Imp(const allocator_type& a = {});
        //   PerfectHashMap_Imp(const PerfectHashMap_Imp&, const A& = {});
        //   ~PerfectHashMap_Imp();
        //   int build(bsl::vector<size_t> *, const Uint64 *, size_t);
        //   void reset();
        //   void swap(PerfectHashMap_Imp&);
        //   allocator_type get_allocator() const;
        //   Uint64 numBuckets() const;
        //   Uint64 numKeys() const;
        //   size_t slot(Uint64) const;
        //   Uint64 tableSize() const;
        // --------------------------------------------------------------------

        if (verbose) cout << "\nCOMPONENT-PRIVATE CLASS 'PerfectHashMap_Imp'"
                             "\n============================================"
                          << endl;

        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        if (verbose) cout << "\tClass methods." << endl;
        {
            // `multiplyHigh`: special values, and a reference computed with
            // 32-bit halves (a schoolbook multiplication).

            const Uint64 MAX = ~static_cast<Uint64>(0);
            ASSERT(0         == Imp::multiplyHigh(0, MAX));
            ASSERT(0         == Imp::multiplyHigh(1, MAX));
            ASSERT(1         == Imp::multiplyHigh(MAX, 2));
            ASSERT(MAX - 1   == Imp::multiplyHigh(MAX, MAX));
            ASSERT(1         == Imp::multiplyHigh(1ULL << 32, 1ULL << 32));

            Uint64 state = 3;
            for (int i = 0; i < 100000; ++i) {
                const Uint64 a  = nextRandom64(&state);
                const Uint64 b  = nextRandom64(&state);
                const Uint64 a0 = a & 0xFFFFFFFFULL, a1 = a >> 32;
                const Uint64 b0 = b & 0xFFFFFFFFULL, b1 = b >> 32;
                const Uint64 m  = (a0 * b0 >> 32)
                                + (a1 * b0 & 0xFFFFFFFFULL)
                                + (a0 * b1 & 0xFFFFFFFFULL);
                const Uint64 EXP = a1 * b1 + (a1 * b0 >> 32)
                                 + (a0 * b1 >> 32) + (m >> 32);
                ASSERTV(i, EXP == Imp::multiplyHigh(a, b));
            }

            // `fastMod`: every small divisor, the largest divisors, and
            // random divisors, each with special and random values.

            bsl::vector<Uint64> divisors(&sa);
            for (Uint64 d = 1; d <= 300; ++d) {
                divisors.push_back(d);
            }
            divisors.push_back(0xFFFFFFFFULL);
            divisors.push_back(0xFFFFFFFEULL);
            divisors.push_back(0x80000000ULL);
            divisors.push_back(0x80000001ULL);
            divisors.push_back(0x7FFFFFFFULL);
            for (int i = 0; i < 300; ++i) {
                divisors.push_back(1 + nextRandom64(&state) % 0xFFFFFFFFULL);
            }

            for (bsl::size_t di = 0; di < divisors.size(); ++di) {
                const Uint64 D = divisors[di];
                const Uint64 M = Imp::fastModMultiplier(D);

                const Uint64 SPECIAL[] = { 0, 1, D - 1, D, D + 1,
                                           0xFFFFFFFFULL, 0x100000000ULL,
                                           MAX, MAX - D };
                for (bsl::size_t vi = 0;
                     vi < sizeof SPECIAL / sizeof *SPECIAL;
                     ++vi) {
                    const Uint64 V = SPECIAL[vi];
                    ASSERTV(D, V, (V & 0xFFFFFFFFULL) % D ==
                                                       Imp::fastMod(V, D, M));
                }
                for (int i = 0; i < 1000; ++i) {
                    const Uint64 V = nextRandom64(&state);
                    ASSERTV(D, V, (V & 0xFFFFFFFFULL) % D ==
                                                       Imp::fastMod(V, D, M));
                }
            }
        }
        {
            Uint64 state = 1;
            for (int i = 0; i < 100000; ++i) {
                const Uint64 x = i < 1000 ? static_cast<Uint64>(i)
                                          : nextRandom(&state) * 2047;
                ASSERTV(i, x == Imp::mix(unmix(x)));
                ASSERTV(i, x == unmix(Imp::mix(x)));

                const Uint64 B = 1 + i % 50;
                const Uint64 D = B * 3 / 10;
                ASSERTV(i, Imp::bucket(x, B, D) < B);
                if (0 < D) {
                    ASSERTV(i, (x < Imp::k_DENSE_THRESHOLD) ==
                                              (Imp::bucket(x, B, D) < D));
                }
                ASSERTV(i, Imp::position(x, i, B) < B);

                // The overloads taking multipliers agree.

                ASSERTV(i, Imp::bucket(x, B, D) ==
                           Imp::bucket(x,
                                       B,
                                       D,
                                       0 < D ? Imp::fastModMultiplier(D) : 0,
                                       Imp::fastModMultiplier(B - D)));
                ASSERTV(i, Imp::position(x, i, B) ==
                         Imp::position(x, i, B, Imp::fastModMultiplier(B)));
            }
        }

        if (verbose) cout << "\tSlots are a permutation." << endl;
        {
            static const bsl::size_t SIZES[] = {
                1, 2, 3, 4, 5, 8, 13, 50, 98, 99, 100, 198, 1000, 5000, 100000
            };
            for (bsl::size_t ti = 0; ti < sizeof SIZES / sizeof *SIZES; ++ti) {
                const bsl::size_t N = SIZES[ti];

                for (int kind = 0; kind < 2; ++kind) {
                    bsl::vector<Uint64> hashes(&sa);
                    Uint64              state = N;
                    for (bsl::size_t i = 0; i < N; ++i) {
                        hashes.push_back(0 == kind
                                         ? nextRandom64(&state)
                                         : Imp::mix(static_cast<Uint64>(i)));
                    }

                    Imp                      mX(&oa);  const Imp& X = mX;
                    bsl::vector<bsl::size_t> collisions(&sa);
                    ASSERTV(N, kind, Imp::e_SUCCESS ==
                                       mX.build(&collisions, &hashes[0], N));
                    ASSERTV(N, kind, collisions.empty());
                    ASSERTV(N, kind, N == X.numKeys());
                    ASSERTV(N, kind, ((N + N / 99) | 1) == X.tableSize());

                    Uint64 lg = 0;
                    for (Uint64 v = N; 1 < v; v >>= 1) {
                        ++lg;
                    }
                    if (0 == lg) {
                        lg = 1;
                    }
                    ASSERTV(N, kind, (7 * N + lg - 1) / lg == X.numBuckets());

                    bsl::vector<char> seen(N, 0, &sa);
                    for (bsl::size_t i = 0; i < N; ++i) {
                        const bsl::size_t s = X.slot(hashes[i]);
                        ASSERTV(N, kind, i, s < N);
                        if (s < N) {
                            ASSERTV(N, kind, i, 0 == seen[s]);
                            seen[s] = 1;
                        }
                    }

                    // Any hash code maps into range.

                    for (int i = 0; i < 100; ++i) {
                        ASSERTV(N, kind, X.slot(nextRandom(&state)) < N);
                    }
                }
            }
            ASSERT(0 == oa.numBlocksInUse());
        }

        if (verbose) cout << "\tCollisions." << endl;
        {
            const Uint64      H[] = { 5, 9, 5, 7, 9, 1, 5, 3 };
            const bsl::size_t N   = sizeof H / sizeof *H;

            Imp mX(&oa);  const Imp& X = mX;

            const Uint64             G[] = { 11, 22, 33 };
            bsl::vector<bsl::size_t> collisions(&sa);
            ASSERT(Imp::e_SUCCESS == mX.build(&collisions, G, 3));

            const bsls::Types::Int64 inUse = oa.numBlocksInUse();

            collisions.push_back(99);  // must be cleared
            ASSERT(Imp::e_HASH_COLLISION == mX.build(&collisions, H, N));

            const bsl::size_t EXP[] = { 0, 2, 6, 1, 4 };
            ASSERTV(collisions.size(), 5 == collisions.size());
            for (bsl::size_t i = 0; i < 5 && i < collisions.size(); ++i) {
                ASSERTV(i, EXP[i] == collisions[i]);
            }

            ASSERT(inUse == oa.numBlocksInUse());
            ASSERT(3 == X.numKeys());
            ASSERT(X.slot(11) != X.slot(22));
            ASSERT(X.slot(22) != X.slot(33));
            ASSERT(X.slot(11) != X.slot(33));
        }

        if (verbose) cout << "\tPilot search failure." << endl;
        {
            // With three keys the table size is 3 and there are 21 buckets
            // (6 dense).  Mixed values `64 * k`, `64 * k + 3`, and
            // `64 * k + 5` differ only in their low 6 bits, so modulo 3 their
            // positions `(v XOR g) % 3` differ by amounts that depend only on
            // the low 6 bits of the hashed pilot `g`, and an exhaustive check
            // of those 64 cases shows that the three positions are never
            // distinct.  Find a `k` for which all three are in one bucket.

            static const Uint64 LOW[] = { 0, 3, 5 };

            Uint64 h[3];
            for (Uint64 k = 1; ; ++k) {
                for (int i = 0; i < 3; ++i) {
                    h[i] = unmix(64 * k + LOW[i]);
                }
                const Uint64 b = Imp::bucket(h[0], 21, 6);
                if (b == Imp::bucket(h[1], 21, 6)
                 && b == Imp::bucket(h[2], 21, 6)) {
                    break;
                }
            }

            Imp mX(&oa);  const Imp& X = mX;

            bsl::vector<bsl::size_t> collisions(&sa);

            const Uint64 G[] = { 1, 2, 3, 4 };
            ASSERT(Imp::e_SUCCESS == mX.build(&collisions, G, 4));

            const bsls::Types::Int64 inUse = oa.numBlocksInUse();

            ASSERT(Imp::e_PILOT_SEARCH_FAILURE ==
                                               mX.build(&collisions, h, 3));
            ASSERT(collisions.empty());
            ASSERT(inUse == oa.numBlocksInUse());
            ASSERT(4 == X.numKeys());
        }

        if (verbose) cout << "\tException safety." << endl;
        {
            bsl::vector<Uint64> hashes(&sa);
            Uint64              state = 77;
            for (int i = 0; i < 300; ++i) {
                hashes.push_back(nextRandom64(&state));
            }
            const Uint64 G[] = { 1, 2, 3 };

            Imp mX(&oa);  const Imp& X = mX;

            bsl::vector<bsl::size_t> collisions(&sa);
            ASSERT(Imp::e_SUCCESS == mX.build(&collisions, G, 3));

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                ASSERT(3 == X.numKeys());
                ASSERT(Imp::e_SUCCESS == mX.build(&collisions,
                                                  &hashes[0],
                                                  hashes.size()));
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERT(300 == X.numKeys());
        }

        if (verbose) cout << "\tOther methods." << endl;
        {
            bslma::TestAllocator         da("default", veryVeryVeryVerbose);
            bslma::DefaultAllocatorGuard dag(&da);

            const Imp D;
            ASSERT(&da == D.get_allocator().mechanism());
            ASSERT(0 == D.numKeys());
            ASSERT(0 == D.tableSize());
            ASSERT(0 == D.numBuckets());

            const Uint64 G[] = { 10, 20, 30, 40, 50 };
            const Uint64 K[] = { 7 };

            Imp mX(&oa);  const Imp& X = mX;
            Imp mY(&oa);  const Imp& Y = mY;

            bsl::vector<bsl::size_t> collisions(&sa);
            ASSERT(&oa == X.get_allocator().mechanism());

            ASSERT(0 == mX.build(&collisions, G, 5));
            ASSERT(0 == mY.build(&collisions, K, 1));
            ASSERT(1 == Y.numKeys());
            ASSERT(0 == Y.slot(7));
            ASSERT(0 == Y.slot(12345));

            const Imp Z(X, &sa);
            ASSERT(&sa == Z.get_allocator().mechanism());
            ASSERT(5 == Z.numKeys());
            for (int i = 0; i < 5; ++i) {
                ASSERTV(i, X.slot(G[i]) == Z.slot(G[i]));
            }

            mX.swap(mY);
            ASSERT(1 == X.numKeys());
            ASSERT(5 == Y.numKeys());
            for (int i = 0; i < 5; ++i) {
                ASSERTV(i, Y.slot(G[i]) == Z.slot(G[i]));
            }

            mY.reset();
            ASSERT(0 == Y.numKeys());
            ASSERT(0 == Y.tableSize());
            ASSERT(0 == Y.numBuckets());

            ASSERT(0 == mY.build(&collisions, 0, 0));
            ASSERT(0 == Y.numKeys());
            ASSERT(0 == da.numBlocksTotal());
        }

        if (verbose) cout << "\tNegative testing." << endl;
        {
            bsls::AssertTestHandlerGuard hG;

            Imp                      mX(&oa);
            Imp                      mZ(&sa);
            bsl::vector<bsl::size_t> collisions(&sa);
            const Uint64             G[] = { 1, 2 };

            ASSERT_SAFE_FAIL(mX.slot(1));
            ASSERT_PASS(mX.build(&collisions, G, 2));
            ASSERT_SAFE_PASS(mX.slot(1));

            ASSERT_FAIL(mX.build(0, G, 2));
            ASSERT_FAIL(mX.build(&collisions, 0, 2));
            ASSERT_PASS(mX.build(&collisions, 0, 0));

            ASSERT_SAFE_FAIL(Imp::bucket(1, 1, 1));
            ASSERT_SAFE_PASS(Imp::bucket(1, 2, 1));
            ASSERT_SAFE_FAIL(Imp::position(1, 1, 0));
            ASSERT_SAFE_PASS(Imp::position(1, 1, 1));

            ASSERT_SAFE_FAIL(Imp::fastModMultiplier(0));
            ASSERT_SAFE_FAIL(Imp::fastModMultiplier(0x100000000ULL));
            ASSERT_SAFE_PASS(Imp::fastModMultiplier(0xFFFFFFFFULL));
            ASSERT_SAFE_PASS(Imp::fastMod(5, 3, Imp::fastModMultiplier(3)));
            ASSERT_SAFE_FAIL(Imp::fastMod(5, 3, Imp::fastModMultiplier(5)));
            ASSERT_SAFE_FAIL(Imp::position(1, 1, 3, 0));

            Imp mY(&oa);
            ASSERT_SAFE_PASS(mX.swap(mY));
            ASSERT_SAFE_FAIL(mX.swap(mZ));
        }
      } break;
      case 16: {
        // --------------------------------------------------------------------
        // SEED RETRY AND BUILD FAILURE
        //
        // Concerns:
        // 1. If the hash codes of distinct keys collide for some seeds,
        //    `build` retries with the next seed of a deterministic sequence,
        //    and succeeds as soon as a seed without collisions is found.
        //
        // 2. If no usable seed is found within `k_MAX_BUILD_ATTEMPTS`
        //    attempts, `build` returns `e_BUILD_FAILURE` and the map is
        //    unchanged.
        //
        // 3. Duplicate keys are reported as `e_DUPLICATE_KEY` (on the first
        //    attempt), even when the duplicates are not adjacent in the input
        //    and other (non-equivalent) keys share their hash code.
        //
        // 4. A single key (which cannot collide) is always accepted, and keys
        //    hashing to the same slot as the stored key are rejected.
        //
        // 5. No memory is leaked on a failed build.
        //
        // Plan:
        // 1. Use `CollidingHashAlgorithm`, which produces a constant hash for
        //    the first `N` distinct seeds it sees, for `N` in `[0, 31]`;
        //    verify that the build succeeds, that exactly `N + 1` seeds were
        //    tried, and that the result is correct.  (C-1)
        //
        // 2. Repeat with `N == k_MAX_BUILD_ATTEMPTS` and verify that
        //    `e_BUILD_FAILURE` is returned, exactly `k_MAX_BUILD_ATTEMPTS`
        //    seeds were tried, and the map is unchanged.  (C-2,5)
        //
        // 3. With every seed colliding, build from specs containing duplicate
        //    keys and verify `e_DUPLICATE_KEY` after a single seed.  (C-3)
        //
        // 4. With every seed colliding, build from a single key.  (C-4)
        //
        // Testing:
        //   CONCERN: the build retries with new seeds, then reports failure
        // --------------------------------------------------------------------

        if (verbose) cout << "\nSEED RETRY AND BUILD FAILURE"
                             "\n============================" << endl;

        TestDriver<int,         int,         CollidingHashAlgorithm>::
                                                                  testCase16();
        TestDriver<bsl::string, bsl::string, CollidingHashAlgorithm>::
                                                                  testCase16();
      } break;
      case 15: {
        // --------------------------------------------------------------------
        // MINIMAL PERFECT HASH PROPERTIES
        //
        // Concerns:
        // 1. For key sets of many sizes, every stored key is found, maps to a
        //    distinct slot in `[0, size())`, and has the right value.
        //
        // 2. Keys that are not stored are rejected.
        //
        // 3. The resulting iteration order depends only on the *set* of keys
        //    (not on the order of the input), and repeated builds are
        //    identical.
        //
        // 4. Other seeded hash algorithms are supported.
        //
        // 5. Adversarial key sets (long common prefixes or suffixes, keys
        //    differing in a single bit, arithmetic progressions with large
        //    power-of-two strides) build successfully, with every key found
        //    and non-members rejected.
        //
        // 6. A lookup of a stored key compares keys exactly once.  A lookup
        //    of an absent key is usually rejected by the one-byte tag of its
        //    slot, without comparing keys; when the tag matches (about once
        //    in 256 lookups), the key comparison rejects it.
        //
        // 7. Integral keys (hashed by the fast path that bypasses
        //    `HASH_ALGORITHM`) of every size, signed and unsigned, including
        //    the extreme values and long consecutive runs, are found, and
        //    nearby absent values are rejected.
        //
        // Plan:
        // 1. For each configuration (including ones using
        //    `bslh::SipHashAlgorithm` and `bslh::WyHashIncrementalAlgorithm`),
        //    and for sizes from 0 to several thousand, build from
        //    pseudo-random, distinct keys; check every key, the slot
        //    permutation, and the same number of keys not in the set.
        //    (C-1,2,4)
        //
        // 2. Build again from the reversed input, and verify the iteration
        //    sequences are identical.  (C-3)
        //
        // 3. Build maps from several adversarial key sets and check them.
        //    (C-5)
        //
        // 4. Using an `EQUAL` that counts its calls, look up every stored key
        //    and 100,000 absent keys.  Check the results and that the number
        //    of comparisons for absent keys is positive but far below the
        //    number of lookups.  (C-6)
        //
        // 5. Use `testIntegralKeys` for each integral type.  (C-7)
        //
        // Testing:
        //   CONCERN: stored keys map to distinct slots; non-members rejected
        //   CONCERN: adversarial key sets build successfully
        //   CONCERN: the build is deterministic and order independent
        //   CONCERN: other seeded hash algorithms are supported
        //   CONCERN: absent keys are usually rejected without a comparison
        //   CONCERN: integral keys are hashed correctly by the fast path
        // --------------------------------------------------------------------

        if (verbose) cout << "\nMINIMAL PERFECT HASH PROPERTIES"
                             "\n===============================" << endl;

        RUN_EACH_CONFIG(testCase15);

        if (verbose) cout << "\tIntegral keys (fast hash path)." << endl;
        {
            bslma::TestAllocator ia("integral", veryVeryVeryVerbose);

            testIntegralKeys<bool>(L_, false, 2, &ia);
            testIntegralKeys<char>(L_, 'a', 26, &ia);
            testIntegralKeys<signed char>(L_, -128, 256, &ia);
            testIntegralKeys<unsigned char>(L_, 0, 256, &ia);
            testIntegralKeys<short>(L_, -50, 99, &ia);
            testIntegralKeys<unsigned short>(L_, 0, 99, &ia);
            testIntegralKeys<int>(L_, -1, 99, &ia);
            testIntegralKeys<int>(L_, 0, 100000, &ia);
            testIntegralKeys<unsigned int>(L_, 0, 99, &ia);
            testIntegralKeys<long>(L_, -1, 99, &ia);
            testIntegralKeys<Int64>(L_, -50, 99, &ia);
            testIntegralKeys<Uint64>(L_, 0, 99, &ia);
            testIntegralKeys<Uint64>(L_, 1ULL << 63, 99, &ia);

            ASSERTV(ia.numBlocksInUse(), 0 == ia.numBlocksInUse());
        }

        if (verbose) cout << "\tTags reject most absent keys." << endl;
        {
            bslma::TestAllocator ta("tags", veryVeryVeryVerbose);

            typedef bdlc::PerfectHashMap<int,
                                         int,
                                         bslh::DefaultSeededHashAlgorithm,
                                         CountingEqual> Map;

            const int N = 1000;

            bsl::vector<bsl::pair<int, int> > values(&ta);
            for (int i = 0; i < N; ++i) {
                values.push_back(bsl::make_pair(2 * i, i));  // even keys
            }

            Map mX(&ta);  const Map& X = mX;
            ASSERT(0 == mX.build(values.begin(), values.end()));

            CountingEqual::resetNumCalls();
            for (int i = 0; i < N; ++i) {
                const int *value = X.find(2 * i);
                ASSERTV(i, value && i == *value);
            }
            ASSERTV(CountingEqual::numCalls(), N == CountingEqual::numCalls());

            const int NUM_ABSENT = 100000;

            CountingEqual::resetNumCalls();
            for (int i = 0; i < NUM_ABSENT; ++i) {
                ASSERTV(i, 0 == X.find(2 * i + 1));  // odd keys are absent
            }

            // About `NUM_ABSENT / 256` (390) comparisons are expected.

            if (veryVerbose) { P(CountingEqual::numCalls()); }
            ASSERTV(CountingEqual::numCalls(),
                    0 < CountingEqual::numCalls());
            ASSERTV(CountingEqual::numCalls(),
                    CountingEqual::numCalls() < NUM_ABSENT / 64);
        }

        if (verbose) cout << "\tAdversarial key sets." << endl;

        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        {
            typedef bdlc::PerfectHashMap<bsl::string, bsl::size_t> Obj;

            const bsl::string prefix(500, 'p', &sa);
            const bsl::size_t N = 3000;

            for (int kind = 0; kind < 4; ++kind) {
                bsl::vector<bsl::pair<bsl::string, bsl::size_t> > in(&sa);
                bsl::vector<bsl::string>                          out(&sa);
                for (bsl::size_t i = 0; i < 2 * N; ++i) {
                    bsl::string s(&sa);
                    switch (kind) {
                      case 0: {   // long common prefix
                        s = decorate(prefix.c_str(), i, &sa);
                      } break;
                      case 1: {   // long common suffix
                        s = decorate("", i, &sa);
                        s += prefix;
                      } break;
                      case 2: {   // differ in one bit of one byte
                        s.assign(65, '\0');
                        s[i / 8 % 64] = static_cast<char>(1 << (i % 8));
                        s[64]         = static_cast<char>(i / 512);
                      } break;
                      default: {  // lengths only
                        s.assign(i, 'x');
                      } break;
                    }
                    if (i % 2) {
                        in.push_back(bsl::pair<bsl::string, bsl::size_t>(
                                                                  s, i, &sa));
                    }
                    else {
                        out.push_back(s);
                    }
                }

                Obj mX(&oa);  const Obj& X = mX;
                ASSERTV(kind, 0 == mX.build(in.begin(), in.end()));
                ASSERTV(kind, N == X.size());

                bsl::vector<char> seen(N, 0, &sa);
                for (bsl::size_t i = 0; i < N; ++i) {
                    const bsl::size_t *v = X.find(in[i].first);
                    ASSERTV(kind, i, v && *v == in[i].second);
                    const bsl::size_t index = X.indexOf(in[i].first);
                    ASSERTV(kind, i, index < N && !seen[index]);
                    if (index < N) {
                        seen[index] = 1;
                    }
                    ASSERTV(kind, i, !X.contains(out[i]));
                }
            }
        }
        {
            typedef bdlc::PerfectHashMap<Int64, int> Obj;

            static const int SHIFTS[] = { 0, 1, 8, 16, 32, 40, 48, 53 };

            for (bsl::size_t si = 0; si < sizeof SHIFTS / sizeof *SHIFTS;
                                                                       ++si) {
                const int SHIFT = SHIFTS[si];
                const int N     = SHIFT >= 53 ? 1000 : 5000;

                bsl::vector<bsl::pair<Int64, int> > in(&sa);
                for (int i = 0; i < N; ++i) {
                    in.push_back(bsl::make_pair(
                              static_cast<Int64>(static_cast<Uint64>(i)
                                                                   << SHIFT),
                              i));
                }

                Obj mX(&oa);  const Obj& X = mX;
                ASSERTV(SHIFT, 0 == mX.build(in.begin(), in.end()));
                for (int i = 0; i < N; ++i) {
                    const int *v = X.find(in[i].first);
                    ASSERTV(SHIFT, i, v && *v == i);
                    ASSERTV(SHIFT, i, !X.contains(in[i].first + 1 +
                                                       (0 == SHIFT ? N : 0)));
                }
            }
        }
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 14: {
        // --------------------------------------------------------------------
        // RANGE AND INITIALIZER-LIST CONSTRUCTORS
        //
        // Concerns:
        // 1. The range constructor builds a map having the value of the input
        //    sequence, using the supplied (or default) allocator.
        //
        // 2. The range constructor is exception neutral and does not leak.
        //
        // 3. A sequence containing duplicate keys is detected (in appropriate
        //    build modes) as a precondition violation.
        //
        // 4. The initializer-list constructor and `build` overload behave like
        //    the corresponding range functions.
        //
        // Plan:
        // 1. For each spec in `SPECS`, construct from a range with and without
        //    an allocator (the default allocator being a test allocator
        //    installed with a guard); verify the value and allocator use.
        //    Construct within the exception-test loop.  (C-1,2)
        //
        // 2. Use `ASSERT_FAIL` to verify duplicate keys are detected.  (C-3)
        //
        // 3. Construct and build from initializer lists.  (C-4)
        //
        // Testing:
        //   PerfectHashMap(INPUT_ITERATOR, INPUT_ITERATOR, const A& = {});
        //   PerfectHashMap(bsl::initializer_list<value_type>, const A& = {});
        //   int build(bsl::initializer_list<value_type>);
        // --------------------------------------------------------------------

        if (verbose) cout << "\nRANGE AND INITIALIZER-LIST CONSTRUCTORS"
                             "\n=======================================\n";

        RUN_EACH_CONFIG(testCase14);
      } break;
      case 13: {
        // --------------------------------------------------------------------
        // BUILD
        //
        // Concerns:
        // 1. `build` replaces the value of the map with the value of the input
        //    sequence, whatever the prior value of the map, and returns 0.
        //
        // 2. A sequence with duplicate keys is rejected with
        //    `e_DUPLICATE_KEY`, and the map is unchanged.
        //
        // 3. An empty sequence yields an empty map; a single key yields a map
        //    of size one.
        //
        // 4. `build` accepts single-pass input iterators, and iterators to
        //    values convertible to `value_type`.
        //
        // 5. All memory is supplied by the object allocator, and none is
        //    leaked.
        //
        // 6. `build` provides the strong exception guarantee.
        //
        // Plan:
        // 1. For each pair of specs `(X, Y)` in `SPECS`, build `X`, then build
        //    `Y` within the exception-test loop; on an exception verify the
        //    map still has value `X`; afterwards verify it has value
        //    `Y`.  (C-1,3,5,6)
        //
        // 2. For a table of specs containing duplicates, verify the return
        //    value and that the map is unchanged.  (C-2)
        //
        // 3. Build from `bsltf::InputIterator`s and from a range of
        //    `bsl::pair<KEY, VALUE>`.  (C-4)
        //
        // Testing:
        //   int build(INPUT_ITERATOR, INPUT_ITERATOR);
        // --------------------------------------------------------------------

        if (verbose) cout << "\nBUILD"
                             "\n=====" << endl;

        RUN_EACH_CONFIG(testCase13);
      } break;
      case 12: {
        // --------------------------------------------------------------------
        // MOVE-ASSIGNMENT OPERATOR
        //
        // Concerns:
        // 1. The target gets the value of the source and keeps its allocator.
        //
        // 2. If the allocators are the same, no memory is allocated and the
        //    source's buffers are transferred; otherwise the source is
        //    unchanged.
        //
        // 3. Self-assignment has no effect.
        //
        // 4. The operation is exception neutral when allocators differ.
        //
        // Plan:
        // 1. For each pair of specs, move-assign with the same and with a
        //    different allocator, checking values and allocator use; the
        //    different-allocator case within the exception-test loop.
        //    (C-1,2,4)
        //
        // 2. Move-assign an object to itself.  (C-3)
        //
        // Testing:
        //   PerfectHashMap& operator=(MovableRef<PerfectHashMap>);
        // --------------------------------------------------------------------

        if (verbose) cout << "\nMOVE-ASSIGNMENT OPERATOR"
                             "\n========================" << endl;

        RUN_EACH_CONFIG(testCase12);
      } break;
      case 11: {
        // --------------------------------------------------------------------
        // MOVE CONSTRUCTORS
        //
        // Concerns:
        // 1. The new object has the value of the source.
        //
        // 2. The plain move constructor uses the source's allocator, allocates
        //    no memory, and leaves the source in a valid state.
        //
        // 3. The extended move constructor uses the supplied allocator; it
        //    moves without allocating if the allocators are the same, and
        //    copies (leaving the source unchanged) otherwise, in which case it
        //    is exception neutral.
        //
        // Plan:
        // 1. For each spec, move-construct with no allocator, with the same
        //    allocator, and with a different allocator (in the exception-test
        //    loop), verifying values and allocator use, and that the source
        //    can be reused.  (C-1..3)
        //
        // Testing:
        //   PerfectHashMap(MovableRef<PerfectHashMap>);
        //   PerfectHashMap(MovableRef<PerfectHashMap>, const A&);
        // --------------------------------------------------------------------

        if (verbose) cout << "\nMOVE CONSTRUCTORS"
                             "\n=================" << endl;

        RUN_EACH_CONFIG(testCase11);
      } break;
      case 10: {
        // --------------------------------------------------------------------
        // BDEX STREAMING
        //   `PerfectHashMap` does not support BDEX streaming.
        //
        // Concerns:
        // 1. None: `PerfectHashMap` does not provide BDEX streaming.
        //
        // Plan:
        // 1. None.  (C-1)
        //
        // Testing:
        //   BDEX STREAMING: not applicable
        // --------------------------------------------------------------------

        if (verbose) cout << "\nBDEX STREAMING"
                             "\n==============" << endl;
      } break;
      case 9: {
        // --------------------------------------------------------------------
        // COPY-ASSIGNMENT OPERATOR
        //
        // Concerns:
        // 1. The target gets the value of the source, which is unchanged; the
        //    target keeps its allocator, and a reference to it is returned.
        //
        // 2. Self-assignment has no effect.
        //
        // 3. The operation provides the strong exception guarantee.
        //
        // Plan:
        // 1. For each pair of specs, assign (within the exception-test loop,
        //    verifying the target value is unchanged on an
        //    exception).  (C-1,3)
        //
        // 2. Assign each object to itself.  (C-2)
        //
        // Testing:
        //   PerfectHashMap& operator=(const PerfectHashMap&);
        // --------------------------------------------------------------------

        if (verbose) cout << "\nCOPY-ASSIGNMENT OPERATOR"
                             "\n========================" << endl;

        RUN_EACH_CONFIG(testCase9);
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
        // 2. Swapping an object with itself has no effect.
        //
        // 3. The free function exchanges the values of objects having
        //    different allocators, and provides the strong guarantee.
        //
        // 4. The free function is found by ADL.
        //
        // 5. The member function asserts (in appropriate build modes) that the
        //    allocators are the same.
        //
        // Plan:
        // 1. For each pair of specs, swap with the member and the
        //    (unqualified) free function, with the same allocator and with
        //    different allocators (in the exception-test loop).  (C-1..4)
        //
        // 2. Use `ASSERT_SAFE_FAIL` for the member function with different
        //    allocators.  (C-5)
        //
        // Testing:
        //   void swap(PerfectHashMap&);
        //   void swap(PerfectHashMap&, PerfectHashMap&);
        // --------------------------------------------------------------------

        if (verbose) cout << "\nSWAP MEMBER AND FREE FUNCTIONS"
                             "\n==============================" << endl;

        RUN_EACH_CONFIG(testCase8);
      } break;
      case 7: {
        // --------------------------------------------------------------------
        // COPY CONSTRUCTOR
        //
        // Concerns:
        // 1. The new object has the value of the source, which is unchanged.
        //
        // 2. The new object uses the supplied allocator, or the default
        //    allocator if none is supplied.
        //
        // 3. The constructor is exception neutral.
        //
        // Plan:
        // 1. For each spec, copy-construct with and without an allocator (the
        //    latter with a guarded test default allocator), within the
        //    exception-test loop.  (C-1..3)
        //
        // Testing:
        //   PerfectHashMap(const PerfectHashMap&, const A& = {});
        // --------------------------------------------------------------------

        if (verbose) cout << "\nCOPY CONSTRUCTOR"
                             "\n================" << endl;

        RUN_EACH_CONFIG(testCase7);
      } break;
      case 6: {
        // --------------------------------------------------------------------
        // EQUALITY OPERATORS
        //
        // Concerns:
        // 1. Two maps compare equal if and only if they contain the same (key,
        //    value) pairs, regardless of allocator and input order.
        //
        // 2. Maps having the same keys but a different value compare unequal.
        //
        // 3. `operator!=` is the negation of `operator==`; both are symmetric
        //    and allocate no memory.
        //
        // Plan:
        // 1. For each pair of specs, compare objects (with different
        //    allocators), expecting equality only for the same spec; also
        //    compare a map built from the reversed spec.  (C-1,3)
        //
        // 2. Build two maps from the same keys, one with a modified value.
        //    (C-2)
        //
        // Testing:
        //   bool operator==(const PerfectHashMap&, const PerfectHashMap&);
        //   bool operator!=(const PerfectHashMap&, const PerfectHashMap&);
        // --------------------------------------------------------------------

        if (verbose) cout << "\nEQUALITY OPERATORS"
                             "\n==================" << endl;

        RUN_EACH_CONFIG(testCase6);
      } break;
      case 5: {
        // --------------------------------------------------------------------
        // PRINT AND OUTPUT OPERATOR
        //
        // Concerns:
        // 1. `print` writes each (key, value) pair, in slot order, honoring
        //    `level` and `spacesPerLevel`, and returns the stream.
        //
        // 2. `operator<<` writes the single-line format and returns the
        //    stream.
        //
        // 3. Nothing is written to a bad stream.
        //
        // Plan:
        // 1. Use a table of maps (built from a spec) and formatting
        //    arguments, and compare the output to the expected string.
        //    (C-1,2)
        //
        // 2. Print to a stream in a bad state.  (C-3)
        //
        // Testing:
        //   ostream& print(ostream&, int level = 0, int sPL = 4) const;
        //   ostream& operator<<(ostream&, const PerfectHashMap&);
        // --------------------------------------------------------------------

        if (verbose) cout << "\nPRINT AND OUTPUT OPERATOR"
                             "\n=========================" << endl;

        typedef bdlc::PerfectHashMap<int, int> Obj;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        // `bsl::ostringstream::str` returns a string that uses the default
        // allocator.

        bslma::TestAllocator         da("default", veryVeryVeryVerbose);
        bslma::DefaultAllocatorGuard dag(&da);

        const bsl::pair<int, int> ONE[] = { bsl::make_pair(1, 10) };
        const bsl::pair<int, int> TWO[] = { bsl::make_pair(1, 10),
                                            bsl::make_pair(2, 20) };

        Obj mE(&oa);                                  const Obj& E = mE;
        Obj mX(ONE, ONE + 1, &oa);                    const Obj& X = mX;
        Obj mY(TWO, TWO + 2, &oa);                    const Obj& Y = mY;

        // The order of the two entries of `Y` is the slot order.

        const bool oneFirst = 1 == Y.begin()->first;

        static const struct {
            int         d_line;
            int         d_map;    // 0: E, 1: X, 2: Y
            int         d_level;
            int         d_spl;
            const char *d_exp12;  // expected if `1` is in slot 0
            const char *d_exp21;  // expected if `2` is in slot 0
        } DATA[] = {
            { L_, 0,  0,  4, "[\n]\n", "[\n]\n" },
            { L_, 0,  0, -1, "[ ]",    "[ ]"    },
            { L_, 1,  0, -1, "[ [ 1 10 ] ]", "[ [ 1 10 ] ]" },
            { L_, 1,  1,  2, "  [\n    [\n      1\n      10\n    ]\n  ]\n",
                             "  [\n    [\n      1\n      10\n    ]\n  ]\n" },
            { L_, 1, -1,  2, "[\n    [\n      1\n      10\n    ]\n  ]\n",
                             "[\n    [\n      1\n      10\n    ]\n  ]\n" },
            { L_, 2,  0, -1, "[ [ 1 10 ] [ 2 20 ] ]",
                             "[ [ 2 20 ] [ 1 10 ] ]" },
        };
        const bsl::size_t NUM_DATA = sizeof DATA / sizeof *DATA;

        for (bsl::size_t ti = 0; ti < NUM_DATA; ++ti) {
            const int   LINE  = DATA[ti].d_line;
            const Obj&  OBJ   = 0 == DATA[ti].d_map ? E
                              : 1 == DATA[ti].d_map ? X
                              :                       Y;
            const char *EXP   = oneFirst ? DATA[ti].d_exp12
                                         : DATA[ti].d_exp21;

            bsl::ostringstream os(&oa);
            ASSERTV(LINE, &os == &OBJ.print(os,
                                            DATA[ti].d_level,
                                            DATA[ti].d_spl));
            ASSERTV(LINE, os.str(), EXP, EXP == os.str());

            if (0 == DATA[ti].d_level && -1 == DATA[ti].d_spl) {
                bsl::ostringstream os2(&oa);
                ASSERTV(LINE, &os2 == &(os2 << OBJ));
                ASSERTV(LINE, os2.str(), EXP, EXP == os2.str());
            }
        }

        {
            bsl::ostringstream os(&oa);
            os.setstate(bsl::ios::badbit);
            X.print(os);
            os << X;
            ASSERT(os.str().empty());
        }
      } break;
      case 4: {
        // --------------------------------------------------------------------
        // BASIC ACCESSORS
        //
        // Concerns:
        // 1. `size`, `empty`, `begin`, `end`, `cbegin`, `cend`, `find`,
        //    `contains`, `count`, and `indexOf` report the value of the map:
        //    stored keys are found at distinct slots (with their value) and
        //    all other keys are rejected.
        //
        // 2. `get_allocator` returns the object allocator, and `key_eq`
        //    returns the equality functor.
        //
        // 3. The accessors are `const` and allocate no memory.
        //
        // Plan:
        // 1. For each spec, build an object and use `verify` (through a
        //    `const` reference) to check the accessors, monitoring the
        //    allocator.  (C-1..3)
        //
        // Testing:
        //   const_iterator begin() const;
        //   const_iterator cbegin() const;
        //   const_iterator end() const;
        //   const_iterator cend() const;
        //   bool contains(const KEY&) const;
        //   size_type count(const KEY&) const;
        //   bool empty() const;
        //   const VALUE *find(const KEY&) const;
        //   allocator_type get_allocator() const;
        //   size_type indexOf(const KEY&) const;
        //   EQUAL key_eq() const;
        //   size_type size() const;
        // --------------------------------------------------------------------

        if (verbose) cout << "\nBASIC ACCESSORS"
                             "\n===============" << endl;

        RUN_EACH_CONFIG(testCase4);
      } break;
      case 3: {
        // --------------------------------------------------------------------
        // GENERATOR FUNCTIONS 'gg' AND 'ggg'
        //
        // Concerns:
        // 1. Valid specs produce the expected value; `gg` returns a reference
        //    to its argument.
        //
        // 2. Invalid characters are reported at the right index, and duplicate
        //    characters cause a build failure; in either case the object is
        //    unchanged.
        //
        // Plan:
        // 1. Use a table of valid and invalid specs.  (C-1,2)
        //
        // Testing:
        //   PerfectHashMap& gg(PerfectHashMap *object, const char *spec);
        //   int ggg(PerfectHashMap *object, const char *spec, bool verbose);
        // --------------------------------------------------------------------

        if (verbose) cout << "\nGENERATOR FUNCTIONS 'gg' AND 'ggg'"
                             "\n==================================" << endl;

        RUN_EACH_CONFIG(testCase3);
      } break;
      case 2: {
        // --------------------------------------------------------------------
        // DEFAULT CTOR, PRIMARY MANIPULATORS, AND DTOR
        //
        // Concerns:
        // 1. A default-constructed object is empty, uses the supplied (or the
        //    default) allocator, and allocates no memory.
        //
        // 2. `build` gives the object the value of the input, allocating
        //    memory only from the object allocator, and is exception neutral.
        //
        // 3. `clear` empties the object without allocating memory.
        //
        // 4. The destructor releases all memory.
        //
        // Plan:
        // 1. Construct with and without an allocator (the default allocator
        //    being a guarded test allocator), and check the allocator use.
        //    (C-1)
        //
        // 2. For each spec, `build` in the exception-test loop, verify the
        //    value, `clear`, and verify the object is empty; check all memory
        //    is released on destruction.  (C-2..4)
        //
        // Testing:
        //   PerfectHashMap();
        //   PerfectHashMap(const allocator_type& allocator);
        //   ~PerfectHashMap();
        //   int build(INPUT_ITERATOR, INPUT_ITERATOR);
        //   void clear();
        // --------------------------------------------------------------------

        if (verbose) cout << "\nDEFAULT CTOR, PRIMARY MANIPULATORS, AND DTOR"
                             "\n============================================"
                          << endl;

        RUN_EACH_CONFIG(testCase2);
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
        // 1. Build a map of strings, look up members and non-members, copy,
        //    compare, rebuild, and clear.  (C-1)
        //
        // Testing:
        //   BREATHING TEST
        // --------------------------------------------------------------------

        if (verbose) cout << "\nBREATHING TEST"
                             "\n==============" << endl;

        typedef bdlc::PerfectHashMap<bsl::string, int> Obj;
        typedef bsl::pair<bsl::string, int>            Pair;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        static const char *WORDS[] = {
            "alpha", "bravo", "charlie", "delta", "echo", "foxtrot", "golf",
            "hotel", "india", "juliett", "kilo", "lima", "mike", "november",
            "oscar", "papa", "quebec", "romeo", "sierra", "tango", "uniform",
            "victor", "whiskey", "xray", "yankee", "zulu"
        };

        const int NUM_WORDS = sizeof WORDS / sizeof *WORDS;

        bsl::vector<Pair> words(&oa);
        for (int i = 0; i < NUM_WORDS; ++i) {
            words.push_back(Pair(bsl::string(WORDS[i], &oa), i, &oa));
        }

        Obj mX(&oa);  const Obj& X = mX;
        ASSERT(X.empty());
        ASSERT(0 == X.find(words[0].first));

        ASSERT(0 == mX.build(words.begin(), words.end()));
        ASSERT(NUM_WORDS == static_cast<int>(X.size()));

        for (int i = 0; i < NUM_WORDS; ++i) {
            const int *v = X.find(words[i].first);
            ASSERTV(i, v && i == *v);
        }
        ASSERT(!X.contains(bsl::string("zebra", &oa)));
        ASSERT(!X.contains(bsl::string("", &oa)));

        if (veryVerbose) { P(X) }

        Obj mY(X, &oa);  const Obj& Y = mY;
        ASSERT(X == Y);

        words.push_back(Pair(bsl::string("alpha", &oa), 99, &oa));
        ASSERT(Obj::e_DUPLICATE_KEY == mY.build(words.begin(), words.end()));
        ASSERT(X == Y);

        words.pop_back();
        words.pop_back();
        ASSERT(0 == mY.build(words.begin(), words.end()));
        ASSERT(X != Y);
        ASSERT(!Y.contains(bsl::string("zulu", &oa)));

        mY.clear();
        ASSERT(Y.empty());
        ASSERT(0 == Y.find(words[0].first));
      } break;
      case -1: {
        // --------------------------------------------------------------------
        // PERFORMANCE TEST
        //   Compare `bdlc::PerfectHashMap` against `bsl::unordered_map`.
        //
        // Concerns:
        // 1. Report the build time, the lookup time for present and absent
        //    keys, and the memory per key, for `Uint64` and `bsl::string`
        //    keys and a range of sizes.
        //
        // 2. Both maps return the same results.
        //
        // Plan:
        // 1. For each key type and size (up to the optionally specified
        //    second argument, 1,000,000 by default), build both maps from
        //    the same values, time lookups of present and absent keys, and
        //    print the results (in the order perfect, unordered).  (C-1)
        //
        // 2. Compare checksums of the lookup results.  (C-2)
        //
        // Testing:
        //   PERFORMANCE TEST: comparison with `bsl::unordered_map`
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "PERFORMANCE TEST" << endl
                          << "================" << endl;

        bslma::NewDeleteAllocator    nda;
        bslma::DefaultAllocatorGuard dag(&nda);

        const Uint64 MAX         = argc > 2 ? atoi(argv[2]) : 1000000;
        const Uint64 NUM_LOOKUPS = 10000000;

        for (Uint64 n = 100; n <= MAX; n *= 100) {
            benchmark<Uint64>("uint64", n, NUM_LOOKUPS);
            benchmark<bsl::string>("string", n, NUM_LOOKUPS);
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
