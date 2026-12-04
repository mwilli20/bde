// bdlsk_seededhasher.t.cpp                                           -*-C++-*-
#include <bdlsk_seededhasher.h>

#include <bdlsk_hashutil.h>

#include <bslh_siphashalgorithm.h>
#include <bslh_spookyhashalgorithm.h>

#include <bslim_testutil.h>

#include <bslma_default.h>
#include <bslma_defaultallocatorguard.h>
#include <bslma_testallocator.h>

#include <bslmf_assert.h>
#include <bslmf_issame.h>
#include <bslmf_istriviallycopyable.h>

#include <bsls_asserttest.h>
#include <bsls_compilerfeatures.h>

#include <bsl_cstdlib.h>
#include <bsl_iostream.h>
#include <bsl_set.h>
#include <bsl_string.h>

using namespace BloombergLP;
using bsl::cout;
using bsl::cerr;
using bsl::endl;

// ============================================================================
//                             TEST PLAN
// ----------------------------------------------------------------------------
//                              Overview
//                              --------
// The component under test is a small value-semantic functor whose only
// salient attribute is its seed.  We verify construction, the `seed`
// accessor, equality, copying and assignment, and that the function-call
// operator is equivalent to `bdlsk::HashUtil::computeHash` applied with the
// expanded seed, for several algorithms and key types.
//
// Primary Manipulators:
//  - `SeededHasher(uint64_t seed)`
//
// Basic Accessors:
//  - `seed`
//
// Certain standard value-semantic-type test cases are omitted:
//  - gg/ggg (case 3): the value is a single integer.
//  - print, operator<< (case 5): not provided by this functor.
//  - swap (case 8): not provided (the type is trivially copyable).
//  - BDEX (case 10): not provided.
//
// Global Concerns:
//  - No memory is ever allocated from the global or default allocator.
// ----------------------------------------------------------------------------
// CREATORS
// [ 2] explicit SeededHasher(uint64_t seed = 0);
// [ 4] SeededHasher(const SeededHasher& original);
//
// MANIPULATORS
// [ 4] SeededHasher& operator=(const SeededHasher& rhs);
//
// ACCESSORS
// [ 5] result_type operator()(const KEY& key) const;
// [ 2] uint64_t seed() const;
//
// FREE OPERATORS
// [ 3] bool operator==(const SeededHasher&, const SeededHasher&);
// [ 3] bool operator!=(const SeededHasher&, const SeededHasher&);
// ----------------------------------------------------------------------------
// [ 1] BREATHING TEST
// [ 6] USAGE EXAMPLE
// [ 5] CONCERN: `result_type` is `bsl::uint64_t`
// [ 4] CONCERN: The type is trivially copyable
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

typedef bdlsk::SeededHasher<> Obj;
typedef bsl::uint64_t         Uint64;

/// Seeds used throughout the test driver, including extreme values.
const Uint64 SEEDS[] = { 0, 1, 2, 0xffULL, 0x5eedULL, 0x8000000000000000ULL,
                         0xfedcba9876543210ULL, ~Uint64(0) };
const int    NUM_SEEDS = sizeof SEEDS / sizeof *SEEDS;

// ============================================================================
//                     GLOBAL HELPER FUNCTIONS FOR TESTING
// ----------------------------------------------------------------------------

namespace {

/// Verify, for the (template parameter) `HASH_ALGORITHM`, that the
/// function-call operator of `bdlsk::SeededHasher<HASH_ALGORITHM>` matches
/// `bdlsk::HashUtil::computeHash` for every seed in `SEEDS` and several
/// keys.
template <class HASH_ALGORITHM>
void testFunctionCall(const char *algorithmName)
{
    typedef bdlsk::SeededHasher<HASH_ALGORITHM> Hasher;

    for (int si = 0; si < NUM_SEEDS; ++si) {
        const Uint64 SEED = SEEDS[si];

        char buffer[HASH_ALGORITHM::k_SEED_LENGTH];
        bdlsk::HashUtil::expandSeed(buffer, sizeof buffer, SEED);

        const Hasher X(SEED);

        for (int key = -20; key < 20; ++key) {
            ASSERTV(algorithmName, si, key,
                    bdlsk::HashUtil::computeHash<HASH_ALGORITHM>(key, buffer)
                    == X(key));
        }

        const bsl::string S("some key");
        ASSERTV(algorithmName, si,
                bdlsk::HashUtil::computeHash<HASH_ALGORITHM>(S, buffer)
                == X(S));
    }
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

    (void)veryVerbose;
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
///Example 1: Hashing Keys Reproducibly
/// - - - - - - - - - - - - - - - - - -
// Suppose we need to partition a set of user names into 16 shards, and want
// every process that uses the same configuration (a 64-bit seed) to compute
// the same shard for a given name.
//
// First, we create a hasher having the configured seed:
// ```
    const bsl::uint64_t       seed = 0x5eed;
    bdlsk::SeededHasher<>     hasher(seed);
    ASSERT(seed == hasher.seed());
// ```
// Then, we compute the shard of a name:
// ```
    const bsl::string name("alice");
    const int         shard = static_cast<int>(hasher(name) % 16);
    ASSERT(0 <= shard && shard < 16);
// ```
// Finally, we observe that a different hasher having the same seed computes
// the same hash value, and therefore the same shard:
// ```
    const bdlsk::SeededHasher<> otherHasher(seed);
    ASSERT(hasher == otherHasher);
    ASSERT(hasher(name) == otherHasher(name));
// ```
      } break;
      case 5: {
        // --------------------------------------------------------------------
        // FUNCTION-CALL OPERATOR
        //
        // Concerns:
        // 1. `operator()` returns `HashUtil::computeHash<HASH_ALGORITHM>`
        //    applied to the key and the expanded seed.
        // 2. The default and non-default algorithms are supported.
        // 3. `operator()` is `const`.
        // 4. `result_type` is `bsl::uint64_t`.
        // 5. Hashers having different seeds hash a key differently.
        //
        // Plan:
        // 1. For three algorithms, every seed in `SEEDS`, and several `int`
        //    and `bsl::string` keys, compare `operator()` on a `const` object
        //    with `HashUtil::computeHash`.  (C-1..3)
        // 2. Use `BSLMF_ASSERT` to verify `result_type`.  (C-4)
        // 3. Hash one key with every seed in `SEEDS` and verify the results
        //    are distinct.  (C-5)
        //
        // Testing:
        //   result_type operator()(const KEY& key) const;
        //   CONCERN: `result_type` is `bsl::uint64_t`
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "FUNCTION-CALL OPERATOR" << endl
                          << "======================" << endl;

        bslma::TestAllocator         sa("scratch", veryVeryVeryVerbose);
        bslma::DefaultAllocatorGuard dag(&sa);

        BSLMF_ASSERT((bsl::is_same<Obj::result_type, bsl::uint64_t>::value));

        testFunctionCall<bslh::DefaultSeededHashAlgorithm>("default");
        testFunctionCall<bslh::SipHashAlgorithm>("siphash");
        testFunctionCall<bslh::SpookyHashAlgorithm>("spooky");

        bsl::set<Uint64> hashes;
        for (int si = 0; si < NUM_SEEDS; ++si) {
            hashes.insert(Obj(SEEDS[si])(42));
        }
        ASSERTV(hashes.size(), NUM_SEEDS == static_cast<int>(hashes.size()));
      } break;
      case 4: {
        // --------------------------------------------------------------------
        // COPY CONSTRUCTOR AND COPY-ASSIGNMENT OPERATOR
        //
        // Concerns:
        // 1. A copy has the same value as the original, and hashes every key
        //    identically.
        // 2. Assignment gives the target the value of the source, for every
        //    pair of values, and returns a reference to the target.
        // 3. Self-assignment has no effect.
        // 4. The type is trivially copyable.
        //
        // Plan:
        // 1. For each seed in `SEEDS`, copy-construct an object and verify
        //    the value and hash of a key.  (C-1)
        // 2. For each pair of seeds, assign and verify the value, the hash of
        //    a key, and the returned address; also self-assign.  (C-2,3)
        // 3. Verify `bsl::is_trivially_copyable`.  (C-4)
        //
        // Testing:
        //   SeededHasher(const SeededHasher& original);
        //   SeededHasher& operator=(const SeededHasher& rhs);
        //   CONCERN: The type is trivially copyable
        // --------------------------------------------------------------------

        if (verbose) cout
                   << endl
                   << "COPY CONSTRUCTOR AND COPY-ASSIGNMENT OPERATOR" << endl
                   << "=============================================" << endl;

#if defined(BSLS_COMPILERFEATURES_SUPPORT_TRAITS_HEADER)
        // `bsl::is_trivially_copyable` can detect a trivially copyable class
        // type only when the native `<type_traits>` is available.

        BSLMF_ASSERT(bsl::is_trivially_copyable<Obj>::value);
#endif

        for (int i = 0; i < NUM_SEEDS; ++i) {
            const Obj X(SEEDS[i]);
            const Obj Y(X);
            ASSERTV(i, X == Y);
            ASSERTV(i, SEEDS[i] == Y.seed());
            ASSERTV(i, X(7) == Y(7));

            for (int j = 0; j < NUM_SEEDS; ++j) {
                Obj        mZ(SEEDS[j]);
                const Obj& Z = mZ;

                Obj *mR = &(mZ = X);
                ASSERTV(i, j, mR == &mZ);
                ASSERTV(i, j, X == Z);
                ASSERTV(i, j, X(7) == Z(7));
            }

            Obj        mW(SEEDS[i]);
            const Obj& W = mW;
            mW = W;
            ASSERTV(i, SEEDS[i] == mW.seed());
        }
      } break;
      case 3: {
        // --------------------------------------------------------------------
        // EQUALITY-COMPARISON OPERATORS
        //
        // Concerns:
        // 1. Two objects compare equal if and only if their seeds are equal.
        // 2. `!=` is the inverse of `==`.
        // 3. The operators are symmetric and accept `const` operands.
        //
        // Plan:
        // 1. For each pair of seeds in `SEEDS`, compare both ways with both
        //    operators.  (C-1..3)
        //
        // Testing:
        //   bool operator==(const SeededHasher&, const SeededHasher&);
        //   bool operator!=(const SeededHasher&, const SeededHasher&);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "EQUALITY-COMPARISON OPERATORS" << endl
                          << "=============================" << endl;

        for (int i = 0; i < NUM_SEEDS; ++i) {
            const Obj X(SEEDS[i]);
            for (int j = 0; j < NUM_SEEDS; ++j) {
                const Obj  Y(SEEDS[j]);
                const bool EXP = i == j;

                ASSERTV(i, j, EXP == (X == Y));
                ASSERTV(i, j, EXP == (Y == X));
                ASSERTV(i, j, EXP != (X != Y));
                ASSERTV(i, j, EXP != (Y != X));
            }
        }
      } break;
      case 2: {
        // --------------------------------------------------------------------
        // VALUE CONSTRUCTOR AND 'seed'
        //
        // Concerns:
        // 1. The default seed is 0.
        // 2. The seed supplied at construction is returned by `seed`, for
        //    every 64-bit value including extremes.
        // 3. `seed` is `const`.
        //
        // Plan:
        // 1. Default-construct an object and verify its seed.  (C-1)
        // 2. Construct objects from each seed in `SEEDS` and verify `seed`
        //    through a `const` reference.  (C-2,3)
        //
        // Testing:
        //   explicit SeededHasher(uint64_t seed = 0);
        //   uint64_t seed() const;
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "VALUE CONSTRUCTOR AND 'seed'" << endl
                          << "============================" << endl;

        const Obj D;
        ASSERT(0 == D.seed());
        ASSERT(Obj(0) == D);
        ASSERT(Obj(0)(99) == D(99));

        for (int i = 0; i < NUM_SEEDS; ++i) {
            const Obj X(SEEDS[i]);
            ASSERTV(i, SEEDS[i] == X.seed());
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
        // 1. Create hashers with different seeds, hash keys, copy, and
        //    compare.  (C-1)
        //
        // Testing:
        //   BREATHING TEST
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "BREATHING TEST" << endl
                          << "==============" << endl;

        Obj mA(1);  const Obj& A = mA;
        Obj mB(2);  const Obj& B = mB;

        ASSERT(A != B);
        ASSERT(A(5) == A(5));
        ASSERT(A(5) != B(5));
        ASSERT(A(5) != A(6));

        mB = A;
        ASSERT(A == B);
        ASSERT(A(5) == B(5));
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
