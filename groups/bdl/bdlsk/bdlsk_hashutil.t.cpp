// bdlsk_hashutil.t.cpp                                               -*-C++-*-
#include <bdlsk_hashutil.h>

#include <bslh_defaultseededhashalgorithm.h>
#include <bslh_seededhash.h>
#include <bslh_siphashalgorithm.h>
#include <bslh_spookyhashalgorithm.h>
#include <bslh_wyhashincrementalalgorithm.h>

#include <bslim_testutil.h>

#include <bslma_default.h>
#include <bslma_defaultallocatorguard.h>
#include <bslma_testallocator.h>

#include <bsls_asserttest.h>

#include <bsl_cstdlib.h>
#include <bsl_cstring.h>
#include <bsl_iostream.h>
#include <bsl_set.h>
#include <bsl_string.h>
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
// The component under test is a utility `struct` of stateless functions.
// `mix` and `expandSeed` are verified against reference values of the
// SplitMix64 generator, `initProbe` and `advanceProbe` are verified against
// explicitly computed results (including at the extremes of the modulus
// range, where overflow could occur), and `computeHash` is verified to
// produce the same value as `bslh::SeededHash` for several seeded hashing
// algorithms and key types.
//
// Global Concerns:
//  - No memory is ever allocated from the global or default allocator.
//  - Precondition violations are detected in appropriate build modes.
// ----------------------------------------------------------------------------
// CLASS METHODS
// [ 4] void advanceProbe(uint64_t *index, uint64_t step, uint64_t mod);
// [ 5] uint64_t computeHash(const KEY& key, const char *seedBuffer);
// [ 3] void expandSeed(char *seedBuffer, size_t seedLength, uint64_t);
// [ 4] void initProbe(uint64_t *, uint64_t *, uint64_t hash, uint64_t);
// [ 2] uint64_t mix(uint64_t value);
// ----------------------------------------------------------------------------
// [ 1] BREATHING TEST
// [ 6] USAGE EXAMPLE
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

typedef bdlsk::HashUtil Util;
typedef bsl::uint64_t   Uint64;

/// The first outputs of the SplitMix64 generator whose initial state is 0
/// (reference values published with the generator by S. Vigna).
const Uint64 k_SPLITMIX_0[] = { 0xe220a8397b1dcdafULL,
                                0x6e789e6aa1b965f4ULL,
                                0x06c45d188009454fULL,
                                0xf88bb8a8724c81ecULL };

const Uint64 k_GOLDEN_GAMMA = 0x9e3779b97f4a7c15ULL;

// ============================================================================
//                     GLOBAL HELPER CLASSES FOR TESTING
// ----------------------------------------------------------------------------

namespace {

/// This seed generator, usable with `bslh::SeededHash`, copies the seed
/// bytes supplied at construction.
class CopyingSeedGenerator {

    // DATA
    const char *d_seed_p;  // seed bytes (held, not owned)

  public:
    // CREATORS

    /// Create a generator that copies seed bytes from the specified `seed`.
    explicit CopyingSeedGenerator(const char *seed)
    : d_seed_p(seed)
    {
    }

    // MANIPULATORS

    /// Load into the specified `seedLocation` the specified `seedLength`
    /// bytes of the seed supplied at construction.
    void generateSeed(char *seedLocation, bsl::size_t seedLength)
    {
        bsl::memcpy(seedLocation, d_seed_p, seedLength);
    }
};

/// This simple attribute class is hashable via `hashAppend`.
struct Point {

    // DATA
    int d_x;  // x coordinate
    int d_y;  // y coordinate
};

/// Pass the salient attributes of the specified `point` to the specified
/// `hashAlgorithm`.
template <class HASH_ALGORITHM>
void hashAppend(HASH_ALGORITHM& hashAlgorithm, const Point& point)
{
    using bslh::hashAppend;
    hashAppend(hashAlgorithm, point.d_x);
    hashAppend(hashAlgorithm, point.d_y);
}

/// Verify, for the (template parameter) `HASH_ALGORITHM`, that
/// `Util::computeHash` returns the value computed by `bslh::SeededHash`
/// (narrowed to `size_t`) and by a manually driven algorithm, for several
/// keys and seeds, and that different seeds give different hash values.
template <class HASH_ALGORITHM>
void testComputeHash(const char *algorithmName)
{
    enum { k_LEN = HASH_ALGORITHM::k_SEED_LENGTH };

    for (Uint64 seed = 0; seed < 8; ++seed) {
        char seedBuffer[k_LEN];
        Util::expandSeed(seedBuffer, k_LEN, seed);

        CopyingSeedGenerator                                   generator(
                                                                   seedBuffer);
        bslh::SeededHash<CopyingSeedGenerator, HASH_ALGORITHM> seeded(
                                                                    generator);

        for (int key = -50; key < 50; ++key) {
            const Uint64 H = Util::computeHash<HASH_ALGORITHM>(key,
                                                               seedBuffer);

            ASSERTV(algorithmName, seed, key,
                    static_cast<bsl::size_t>(H) == seeded(key));

            HASH_ALGORITHM manual(seedBuffer);
            bslh::hashAppend(manual, key);
            ASSERTV(algorithmName, seed, key,
                    H == static_cast<Uint64>(manual.computeHash()));
        }

        const bsl::string S("a string key");
        ASSERTV(algorithmName, seed,
                static_cast<bsl::size_t>(
                          Util::computeHash<HASH_ALGORITHM>(S, seedBuffer))
                == seeded(S));

        const Point PT = { 3, 4 };
        ASSERTV(algorithmName, seed,
                static_cast<bsl::size_t>(
                          Util::computeHash<HASH_ALGORITHM>(PT, seedBuffer))
                == seeded(PT));
    }

    // Different seeds give different hash values (with overwhelming
    // probability; the values are deterministic).

    bsl::set<Uint64> hashes;
    for (Uint64 seed = 0; seed < 100; ++seed) {
        char seedBuffer[k_LEN];
        Util::expandSeed(seedBuffer, k_LEN, seed);
        hashes.insert(Util::computeHash<HASH_ALGORITHM>(12345, seedBuffer));
    }
    ASSERTV(algorithmName, hashes.size(), 100 == hashes.size());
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

    switch (test) { case 0:  // Zero is always the leading case.
      case 6: {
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

        bslma::TestAllocator         sa("string", veryVeryVeryVerbose);
        bslma::DefaultAllocatorGuard dag(&sa);

///Usage
///-----
// This section illustrates intended usage of this component.
//
///Example 1: Computing the Indices of a Key in a Table
/// - - - - - - - - - - - - - - - - - - - - - - - - - -
// Suppose we are implementing a sketch that, for each key, touches 4 cells of
// a table having 1000 cells, and that we want the cells chosen for a key to
// be reproducible given a 64-bit seed.
//
// First, we expand the seed into the bytes required by the hashing
// algorithm:
// ```
    typedef bslh::DefaultSeededHashAlgorithm Algorithm;

    char seedBuffer[Algorithm::k_SEED_LENGTH];
    bdlsk::HashUtil::expandSeed(seedBuffer, sizeof seedBuffer, 12345);
// ```
// Then, we compute the single 64-bit hash value of a key:
// ```
    const bsl::uint64_t hash =
             bdlsk::HashUtil::computeHash<Algorithm>(bsl::string("key"),
                                                     seedBuffer);
// ```
// Next, we derive the 4 cell indices from that hash value:
// ```
    const bsl::uint64_t numCells = 1000;

    bsl::uint64_t indices[4];
    bsl::uint64_t index;
    bsl::uint64_t step;
    bdlsk::HashUtil::initProbe(&index, &step, hash, numCells);
    for (int i = 0; i < 4; ++i) {
        indices[i] = index;
        bdlsk::HashUtil::advanceProbe(&index, step, numCells);
    }
// ```
// Finally, we observe that each index is within range, that the first two
// indices differ, and that the computation is reproducible:
// ```
    for (int i = 0; i < 4; ++i) {
        ASSERT(indices[i] < numCells);
    }
    ASSERT(indices[0] != indices[1]);

    char otherSeedBuffer[Algorithm::k_SEED_LENGTH];
    bdlsk::HashUtil::expandSeed(otherSeedBuffer,
                                sizeof otherSeedBuffer,
                                12345);
    ASSERT(hash == bdlsk::HashUtil::computeHash<Algorithm>(
                                                          bsl::string("key"),
                                                          otherSeedBuffer));
// ```
      } break;
      case 5: {
        // --------------------------------------------------------------------
        // CLASS METHOD 'computeHash'
        //
        // Concerns:
        // 1. `computeHash` returns the value `bslh::SeededHash` would return
        //    for the same algorithm, seed bytes, and key (before narrowing to
        //    `size_t`).
        // 2. The full 64-bit value of `HASH_ALGORITHM::computeHash` is
        //    returned.
        // 3. `hashAppend` is found for fundamental types, `bsl::string`, and
        //    user-defined types (via ADL).
        // 4. Every seeded `bslh` algorithm is supported.
        // 5. Different seeds give different hash values.
        // 6. QoI: A null `seedBuffer` is detected in SAFE mode.
        //
        // Plan:
        // 1. For each seeded `bslh` algorithm, compare `computeHash` with
        //    `bslh::SeededHash` (driven by a seed generator copying the same
        //    bytes) and with the algorithm driven manually, for `int`,
        //    `bsl::string`, and a user-defined type.  (C-1..4)
        // 2. Compute the hash of one key under 100 seeds and verify that all
        //    are distinct.  (C-5)
        // 3. Verify that, on a platform having a 64-bit `size_t`, a hash
        //    value having a non-zero upper half is returned.  (C-2)
        // 4. Use `BSLS_ASSERTTEST_*` to verify a null `seedBuffer` is
        //    detected.  (C-6)
        //
        // Testing:
        //   uint64_t computeHash(const KEY& key, const char *seedBuffer);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "CLASS METHOD 'computeHash'" << endl
                          << "==========================" << endl;

        bslma::TestAllocator         sa("string", veryVeryVeryVerbose);
        bslma::DefaultAllocatorGuard dag(&sa);

        testComputeHash<bslh::DefaultSeededHashAlgorithm>("default");
        testComputeHash<bslh::SipHashAlgorithm>("siphash");
        testComputeHash<bslh::SpookyHashAlgorithm>("spooky");
        testComputeHash<bslh::WyHashIncrementalAlgorithm>("wyhash");

        {
            // Some of 64 keys have a non-zero upper half.

            char seedBuffer[bslh::SipHashAlgorithm::k_SEED_LENGTH];
            Util::expandSeed(seedBuffer, sizeof seedBuffer, 0);
            bool upperSeen = false;
            for (int key = 0; key < 64; ++key) {
                const Uint64 H = Util::computeHash<bslh::SipHashAlgorithm>(
                                                                   key,
                                                                   seedBuffer);
                upperSeen = upperSeen || 0 != (H >> 32);
            }
            ASSERT(upperSeen);
        }

        if (verbose) cout << "\nNegative Testing." << endl;
        {
            bsls::AssertTestHandlerGuard hG;

            char seedBuffer[bslh::DefaultSeededHashAlgorithm::k_SEED_LENGTH];
            Util::expandSeed(seedBuffer, sizeof seedBuffer, 0);

            ASSERT_SAFE_PASS(
                  Util::computeHash<bslh::DefaultSeededHashAlgorithm>(
                                                                  1,
                                                                  seedBuffer));
            ASSERT_SAFE_FAIL(
                  Util::computeHash<bslh::DefaultSeededHashAlgorithm>(1, 0));
        }
      } break;
      case 4: {
        // --------------------------------------------------------------------
        // CLASS METHODS 'initProbe' AND 'advanceProbe'
        //
        // Concerns:
        // 1. `initProbe` loads `hash % modulus` and
        //    `1 + mix(hash) % (modulus - 1)` (or 0 if `1 == modulus`).
        // 2. The step is never 0 when `1 < modulus`, and always less than
        //    `modulus`.
        // 3. `advanceProbe` loads `(index + step) % modulus`, without
        //    overflow even when `modulus` is close to `2^64`.
        // 4. For a prime modulus, the sequence visits every index exactly
        //    once in `modulus` steps.
        // 5. QoI: Precondition violations are detected in SAFE mode.
        //
        // Plan:
        // 1. Using a table of hash values and moduli, including 1, 2, powers
        //    of two, primes, and moduli near `2^64`, compare the results of
        //    `initProbe` with the expected expressions, and the results of
        //    `advanceProbe` with an independent oracle.  (C-1..3)
        // 2. Walk the sequence for prime moduli and verify full coverage.
        //    (C-4)
        // 3. Use `BSLS_ASSERTTEST_*` to verify that null pointers, a zero
        //    modulus, and out-of-range indices and steps are detected.  (C-5)
        //
        // Testing:
        //   void initProbe(uint64_t *, uint64_t *, uint64_t hash, uint64_t);
        //   void advanceProbe(uint64_t *index, uint64_t step, uint64_t mod);
        // --------------------------------------------------------------------

        if (verbose) cout
                    << endl
                    << "CLASS METHODS 'initProbe' AND 'advanceProbe'" << endl
                    << "============================================" << endl;

        bslma::TestAllocator         sa("scratch", veryVeryVeryVerbose);
        bslma::DefaultAllocatorGuard dag(&sa);

        const Uint64 MAX = ~Uint64(0);

        static const struct {
            int    d_line;
            Uint64 d_hash;
            Uint64 d_modulus;
        } DATA[] = {
            //LINE  HASH                     MODULUS
            //----  -----------------------  -----------------------
            { L_,   0,                       1                       },
            { L_,   12345,                   1                       },
            { L_,   0,                       2                       },
            { L_,   1,                       2                       },
            { L_,   0xdeadbeefULL,           3                       },
            { L_,   0xdeadbeefULL,           64                      },
            { L_,   0x123456789abcdefULL,    97                      },
            { L_,   0x123456789abcdefULL,    1024                    },
            { L_,   MAX,                     1000003                 },
            { L_,   MAX,                     MAX                     },
            { L_,   MAX - 1,                 MAX                     },
            { L_,   0x8000000000000000ULL,   MAX                     },
            { L_,   0x7fffffffffffffffULL,   0x8000000000000001ULL   },
            { L_,   42,                      MAX - 1                 },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int    LINE = DATA[ti].d_line;
            const Uint64 H    = DATA[ti].d_hash;
            const Uint64 M    = DATA[ti].d_modulus;

            if (veryVerbose) { T_ P_(LINE) P_(H) P(M) }

            Uint64 index = 99;
            Uint64 step  = 99;
            Util::initProbe(&index, &step, H, M);

            ASSERTV(LINE, index, H % M == index);
            if (1 == M) {
                ASSERTV(LINE, step, 0 == step);
            }
            else {
                ASSERTV(LINE, step, 1 + Util::mix(H) % (M - 1) == step);
                ASSERTV(LINE, step, 0 < step);
            }
            ASSERTV(LINE, step, step < M);

            for (int i = 0; i < 20; ++i) {
                // Oracle: compute `(index + step) % M` by cases.

                const Uint64 expected = index < M - step
                                      ? index + step
                                      : step - (M - index);

                Util::advanceProbe(&index, step, M);

                ASSERTV(LINE, i, index, expected, expected == index);
                ASSERTV(LINE, i, index, index < M);
            }
        }

        if (verbose) cout << "\nFull coverage for prime moduli." << endl;
        {
            const Uint64 PRIMES[] = { 2, 3, 5, 7, 11, 13, 97, 101, 1009 };
            const int    NUM_PRIMES = sizeof PRIMES / sizeof *PRIMES;

            for (int pi = 0; pi < NUM_PRIMES; ++pi) {
                const Uint64 M = PRIMES[pi];
                for (Uint64 h = 0; h < 50; ++h) {
                    Uint64 index;
                    Uint64 step;
                    Util::initProbe(&index, &step, h * 7919, M);

                    bsl::vector<char> seen(static_cast<bsl::size_t>(M), 0);
                    for (Uint64 i = 0; i < M; ++i) {
                        ASSERTV(M, h, i, !seen[static_cast<bsl::size_t>(
                                                                    index)]);
                        seen[static_cast<bsl::size_t>(index)] = 1;
                        Util::advanceProbe(&index, step, M);
                    }
                }
            }
        }

        if (verbose) cout << "\nNegative Testing." << endl;
        {
            bsls::AssertTestHandlerGuard hG;

            Uint64 index = 0;
            Uint64 step  = 0;

            ASSERT_SAFE_PASS(Util::initProbe(&index, &step, 7, 1));
            ASSERT_SAFE_FAIL(Util::initProbe(&index, &step, 7, 0));
            ASSERT_SAFE_FAIL(Util::initProbe(0,      &step, 7, 1));
            ASSERT_SAFE_FAIL(Util::initProbe(&index, 0,     7, 1));

            index = 9;
            ASSERT_SAFE_PASS(Util::advanceProbe(&index, 9, 10));
            index = 10;
            ASSERT_SAFE_FAIL(Util::advanceProbe(&index, 9, 10));
            index = 9;
            ASSERT_SAFE_FAIL(Util::advanceProbe(&index, 10, 10));
            ASSERT_SAFE_FAIL(Util::advanceProbe(0, 1, 10));
        }
      } break;
      case 3: {
        // --------------------------------------------------------------------
        // CLASS METHOD 'expandSeed'
        //
        // Concerns:
        // 1. The bytes produced are the successive SplitMix64 outputs for the
        //    seed, in little-endian byte order (platform independent).
        // 2. Exactly `seedLength` bytes are written, for lengths that are and
        //    are not multiples of 8, including 0.
        // 3. A shorter expansion is a prefix of a longer one.
        // 4. Different seeds produce different bytes.
        // 5. QoI: A null buffer with a non-zero length is detected.
        //
        // Plan:
        // 1. Expand seed 0 into 32 bytes and compare with the published
        //    reference outputs.  (C-1)
        // 2. For lengths 0 to 40, expand into a buffer filled with a guard
        //    byte and verify that the bytes past `seedLength` are untouched
        //    and the bytes written are a prefix of the 40-byte expansion.
        //    (C-2,3)
        // 3. Expand 1000 seeds into 8 bytes and verify all are distinct.
        //    (C-4)
        // 4. Use `BSLS_ASSERTTEST_*` to verify the precondition.  (C-5)
        //
        // Testing:
        //   void expandSeed(char *seedBuffer, size_t seedLength, uint64_t);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "CLASS METHOD 'expandSeed'" << endl
                          << "=========================" << endl;

        bslma::TestAllocator         sa("scratch", veryVeryVeryVerbose);
        bslma::DefaultAllocatorGuard dag(&sa);

        {
            char buffer[32];
            Util::expandSeed(buffer, sizeof buffer, 0);

            for (int w = 0; w < 4; ++w) {
                for (int b = 0; b < 8; ++b) {
                    const unsigned char EXP = static_cast<unsigned char>(
                                               k_SPLITMIX_0[w] >> (8 * b));
                    const unsigned char ACT = static_cast<unsigned char>(
                                                           buffer[8 * w + b]);
                    ASSERTV(w, b, int(EXP), int(ACT), EXP == ACT);
                }
            }
        }

        {
            char reference[40];
            Util::expandSeed(reference, sizeof reference, 0xabcdefULL);

            for (bsl::size_t len = 0; len <= 40; ++len) {
                char buffer[48];
                bsl::memset(buffer, 0x5a, sizeof buffer);

                Util::expandSeed(len ? buffer : 0, len, 0xabcdefULL);

                if (len) {
                    ASSERTV(len, 0 == bsl::memcmp(buffer, reference, len));
                }
                for (bsl::size_t i = len; i < sizeof buffer; ++i) {
                    ASSERTV(len, i, 0x5a == buffer[i]);
                }
            }
        }

        {
            bsl::set<Uint64> values;
            for (Uint64 seed = 0; seed < 1000; ++seed) {
                char buffer[8];
                Util::expandSeed(buffer, sizeof buffer, seed);
                Uint64 value = 0;
                for (int b = 7; b >= 0; --b) {
                    value = (value << 8)
                          | static_cast<unsigned char>(buffer[b]);
                }
                ASSERTV(seed, Util::mix(seed + k_GOLDEN_GAMMA) == value);
                values.insert(value);
            }
            ASSERTV(values.size(), 1000 == values.size());
        }

        if (verbose) cout << "\nNegative Testing." << endl;
        {
            bsls::AssertTestHandlerGuard hG;

            char buffer[8];
            ASSERT_PASS(Util::expandSeed(buffer, 8, 0));
            ASSERT_PASS(Util::expandSeed(0,      0, 0));
            ASSERT_FAIL(Util::expandSeed(0,      8, 0));
        }
      } break;
      case 2: {
        // --------------------------------------------------------------------
        // CLASS METHOD 'mix'
        //
        // Concerns:
        // 1. `mix` computes the SplitMix64 finalizer.
        // 2. `mix` is a bijection (no collisions on a sample of inputs).
        // 3. Flipping one input bit changes about half the output bits.
        //
        // Plan:
        // 1. Verify `mix(i * gamma)` for `i` in `[1 .. 4]` against the
        //    published SplitMix64 reference outputs, and `mix(0) == 0`.
        //    (C-1)
        // 2. Verify that `mix` has no collision on 10000 consecutive inputs.
        //    (C-2)
        // 3. For each of 64 single-bit flips of several inputs, verify that
        //    between 10 and 54 output bits change.  (C-3)
        //
        // Testing:
        //   uint64_t mix(uint64_t value);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "CLASS METHOD 'mix'" << endl
                          << "==================" << endl;

        bslma::TestAllocator         sa("scratch", veryVeryVeryVerbose);
        bslma::DefaultAllocatorGuard dag(&sa);

        ASSERT(0 == Util::mix(0));

        for (int i = 0; i < 4; ++i) {
            const Uint64 STATE = k_GOLDEN_GAMMA * Uint64(i + 1);
            ASSERTV(i, k_SPLITMIX_0[i] == Util::mix(STATE));
        }

        {
            bsl::set<Uint64> values;
            for (Uint64 i = 0; i < 10000; ++i) {
                values.insert(Util::mix(i));
            }
            ASSERTV(values.size(), 10000 == values.size());
        }

        {
            const Uint64 INPUTS[] = { 0, 1, 0x123456789ULL, ~Uint64(0) };
            for (int ii = 0; ii < 4; ++ii) {
                const Uint64 X = INPUTS[ii];
                for (int bit = 0; bit < 64; ++bit) {
                    Uint64 diff  = Util::mix(X) ^ Util::mix(X ^ (Uint64(1)
                                                                    << bit));
                    int    count = 0;
                    while (diff) {
                        count += static_cast<int>(diff & 1);
                        diff >>= 1;
                    }
                    ASSERTV(ii, bit, count, 10 <= count && count <= 54);
                }
            }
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
        // 1. Expand a seed, hash a few keys, and derive probe sequences.
        //    (C-1)
        //
        // Testing:
        //   BREATHING TEST
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "BREATHING TEST" << endl
                          << "==============" << endl;

        typedef bslh::DefaultSeededHashAlgorithm Alg;

        char seedA[Alg::k_SEED_LENGTH];
        char seedB[Alg::k_SEED_LENGTH];
        Util::expandSeed(seedA, sizeof seedA, 1);
        Util::expandSeed(seedB, sizeof seedB, 2);

        const Uint64 HA1 = Util::computeHash<Alg>(17, seedA);
        const Uint64 HA2 = Util::computeHash<Alg>(17, seedA);
        const Uint64 HB  = Util::computeHash<Alg>(17, seedB);
        const Uint64 HA3 = Util::computeHash<Alg>(18, seedA);

        if (veryVerbose) { P_(HA1) P_(HB) P(HA3) }

        ASSERT(HA1 == HA2);
        ASSERT(HA1 != HB);
        ASSERT(HA1 != HA3);

        Uint64 index;
        Uint64 step;
        Util::initProbe(&index, &step, HA1, 100);
        ASSERT(index < 100);
        ASSERT(0 < step && step < 100);

        const Uint64 FIRST = index;
        Util::advanceProbe(&index, step, 100);
        ASSERT(index < 100);
        ASSERT(FIRST != index);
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
