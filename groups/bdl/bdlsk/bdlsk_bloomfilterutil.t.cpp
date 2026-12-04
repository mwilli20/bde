// bdlsk_bloomfilterutil.t.cpp                                        -*-C++-*-
#include <bdlsk_bloomfilterutil.h>

#include <bslim_testutil.h>

#include <bslma_default.h>
#include <bslma_testallocator.h>

#include <bsls_asserttest.h>

#include <bsl_cmath.h>
#include <bsl_cstdlib.h>
#include <bsl_iostream.h>
#include <bsl_limits.h>

using namespace BloombergLP;
using bsl::cout;
using bsl::cerr;
using bsl::endl;

// ============================================================================
//                             TEST PLAN
// ----------------------------------------------------------------------------
//                              Overview
//                              --------
// The component under test is a utility `struct` of stateless mathematical
// functions.  Each function is verified, using table-driven tests, against
// values computed independently in the test driver (or by hand), including
// the boundary cases documented in the contracts (zero bits, zero items, a
// full filter, clamping of the number of hash functions).  Documented
// preconditions are verified with negative tests.
//
// Global Concerns:
//  - No memory is ever allocated from the global or default allocator.
//  - Precondition violations are detected in appropriate build modes.
// ----------------------------------------------------------------------------
// CLASS METHODS
// [ 7] double blockedFalsePositiveRate(size_t numBits, int k, size_t n);
// [ 6] double estimateNumItems(size_t numBits, int k, size_t numBitsSet);
// [ 4] double falsePositiveRate(size_t numBits, int k, size_t numItems);
// [ 5] double falsePositiveRateFromFill(size_t, int, size_t numBitsSet);
// [ 2] size_t optimalNumBits(size_t expectedNumItems, double fpRate);
// [ 8] size_t optimalNumBitsBlocked(size_t expectedNumItems, double p);
// [ 3] int optimalNumHashes(size_t numBits, size_t expectedNumItems);
// ----------------------------------------------------------------------------
// [ 1] BREATHING TEST
// [ 9] USAGE EXAMPLE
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

typedef bdlsk::BloomFilterUtil Util;

const double LN2 = 0.69314718055994530942;

// ============================================================================
//                     GLOBAL HELPER FUNCTIONS FOR TESTING
// ----------------------------------------------------------------------------

namespace {

/// Return `true` if the specified `actual` is within a relative tolerance
/// of `1e-12` of the specified `expected` (or both are 0), and `false`
/// otherwise.
bool near(double actual, double expected)
{
    if (expected == actual) {
        return true;                                                  // RETURN
    }
    return bsl::fabs(actual - expected)
                                     <= 1e-12 * bsl::fabs(expected) + 1e-300;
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
      case 9: {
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
///Example 1: Sizing a Bloom Filter
/// - - - - - - - - - - - - - - - -
// Suppose we expect to insert one million items into a Bloom filter, and can
// tolerate a false-positive rate of 1%.
//
// First, we compute the number of bits and the number of hash functions
// required:
// ```
    const bsl::size_t numItems = 1000000;
    const double      fpRate   = 0.01;

    const bsl::size_t numBits   = bdlsk::BloomFilterUtil::optimalNumBits(
                                                                     numItems,
                                                                     fpRate);
    const int         numHashes = bdlsk::BloomFilterUtil::optimalNumHashes(
                                                                     numBits,
                                                                     numItems);
    ASSERT(9585059 == numBits);  // about 1.2 MB
    ASSERT(7       == numHashes);
// ```
// Then, we compute the false-positive rate that a filter having those
// parameters achieves, and observe that it is very close to our target
// (slightly above it, because the optimal number of hash functions, 6.64, was
// rounded to 7):
// ```
    const double rate = bdlsk::BloomFilterUtil::falsePositiveRate(numBits,
                                                                  numHashes,
                                                                  numItems);
    ASSERT(0.0099 < rate && rate < 0.0101);
// ```
// Finally, we observe how quickly the false-positive rate degrades if twice
// as many items as expected are inserted:
// ```
    const double overloadedRate = bdlsk::BloomFilterUtil::falsePositiveRate(
                                                                 numBits,
                                                                 numHashes,
                                                                 2 * numItems);
    ASSERT(0.15 < overloadedRate && overloadedRate < 0.16);
// ```
      } break;
      case 8: {
        // --------------------------------------------------------------------
        // CLASS METHOD 'optimalNumBitsBlocked'
        //
        // Concerns:
        // 1. The result, `m`, is a multiple of 512, a blocked filter having
        //    `m` bits and `optimalNumHashes(m, n)` hash functions meets the
        //    target rate, and one having `m - 512` bits does not.
        // 2. The result is 512 when `0 == n`.
        // 3. The result is at least `optimalNumBits(n, p)` (rounded up to a
        //    multiple of 512), and exceeds it by about 3%, 9%, and 18% for
        //    target rates of 1%, 0.1%, and 0.01%, as documented.
        // 4. QoI: A rate outside `(0, 1)` is detected.
        //
        // Plan:
        // 1. For a table of numbers of items and target rates, verify the
        //    properties of the result.  (C-1,3)
        // 2. Verify the result for `0 == n`.  (C-2)
        // 3. For one million items, verify the ratio to `optimalNumBits` for
        //    the documented target rates.  (C-3)
        // 4. Use `BSLS_ASSERTTEST_*` for rates of 0 and 1.  (C-4)
        //
        // Testing:
        //   size_t optimalNumBitsBlocked(size_t expectedNumItems, double p);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "CLASS METHOD 'optimalNumBitsBlocked'" << endl
                          << "====================================" << endl;

        static const struct {
            int         d_line;
            bsl::size_t d_numItems;
            double      d_rate;
        } DATA[] = {
            //LINE  N         P
            //----  --------  ------
            { L_,   1,        0.5    },
            { L_,   1,        0.01   },
            { L_,   10,       0.1    },
            { L_,   100,      0.01   },
            { L_,   1000,     0.01   },
            { L_,   1000,     0.001  },
            { L_,   12345,    0.05   },
            { L_,   100000,   0.0001 },
            { L_,   1000000,  0.01   },
            { L_,   1000000,  0.3    },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int         LINE = DATA[ti].d_line;
            const bsl::size_t N    = DATA[ti].d_numItems;
            const double      P    = DATA[ti].d_rate;

            const bsl::size_t M = Util::optimalNumBitsBlocked(N, P);
            const int         K = Util::optimalNumHashes(M, N);
            const double      R = Util::blockedFalsePositiveRate(M, K, N);

            if (veryVerbose) { T_ P_(LINE) P_(M) P_(K) P(R) }

            ASSERTV(LINE, M, 0 == M % 512);
            ASSERTV(LINE, M, 512 <= M);
            ASSERTV(LINE, R, P, R <= P);

            const bsl::size_t M2 = M - 512;
            if (0 < M2) {
                const int    K2 = Util::optimalNumHashes(M2, N);
                const double R2 = Util::blockedFalsePositiveRate(M2, K2, N);
                ASSERTV(LINE, R2, P, P < R2);
            }

            const bsl::size_t S = Util::optimalNumBits(N, P);
            ASSERTV(LINE, M, S, (S + 511) / 512 * 512 <= M);
        }

        ASSERT(512 == Util::optimalNumBitsBlocked(0, 0.01));
        ASSERT(512 == Util::optimalNumBitsBlocked(0, 0.5));

        {
            static const struct {
                int    d_line;
                double d_rate;
                double d_minRatio;
                double d_maxRatio;
            } RATIOS[] = {
                //LINE  P       MIN    MAX
                //----  ------  -----  -----
                { L_,   0.01,   1.02,  1.04  },
                { L_,   0.001,  1.08,  1.10  },
                { L_,   0.0001, 1.17,  1.19  },
            };
            const int NUM_RATIOS = sizeof RATIOS / sizeof *RATIOS;

            for (int ti = 0; ti < NUM_RATIOS; ++ti) {
                const int    LINE = RATIOS[ti].d_line;
                const double P    = RATIOS[ti].d_rate;

                const double B = static_cast<double>(
                                     Util::optimalNumBitsBlocked(1000000, P));
                const double S = static_cast<double>(
                                     Util::optimalNumBits(1000000, P));

                if (veryVerbose) { T_ P_(LINE) P(B / S) }

                ASSERTV(LINE, B / S, RATIOS[ti].d_minRatio <= B / S);
                ASSERTV(LINE, B / S, B / S <= RATIOS[ti].d_maxRatio);
            }
        }

        if (verbose) cout << "\nNegative Testing." << endl;
        {
            bsls::AssertTestHandlerGuard hG;

            ASSERT_PASS(Util::optimalNumBitsBlocked(10, 0.5));
            ASSERT_FAIL(Util::optimalNumBitsBlocked(10, 0.0));
            ASSERT_FAIL(Util::optimalNumBitsBlocked(10, 1.0));
            ASSERT_FAIL(Util::optimalNumBitsBlocked(10, -0.1));
        }
      } break;
      case 7: {
        // --------------------------------------------------------------------
        // CLASS METHOD 'blockedFalsePositiveRate'
        //
        // Concerns:
        // 1. The result is the sum, over the Poisson distribution of the
        //    number of keys in a block, of the false-positive rate of a block
        //    holding that many keys, `(1 - (1 - 1/512)^(k i))^k`.
        // 2. The result is 1 when `0 == m`, and 0 when `0 == n < m`.
        // 3. The result is accurate for large mean numbers of keys per block
        //    (where the terms far from the mean are omitted) and is at most
        //    1.
        // 4. The result is larger than the rate of a standard filter having
        //    the same parameters (unless `k` is 1, or the filter is
        //    overloaded), increases with `n`, and decreases with `m`.
        // 5. QoI: A number of hash functions outside `[1 .. 512]`, and a
        //    number of bits that is not a multiple of 512, are detected.
        //
        // Plan:
        // 1. For a table of parameters (with means from 0.001 to 2000 keys
        //    per block), compare the result with a reference sum over all
        //    the terms, computed with the recurrence of the Poisson
        //    probabilities in the log domain.  (C-1,3)
        // 2. Verify the boundary values.  (C-2)
        // 3. Compare with `falsePositiveRate`, and verify monotonicity over
        //    ranges of `n` and `m`.  (C-4)
        // 4. Use `BSLS_ASSERTTEST_*` for invalid arguments.  (C-5)
        //
        // Testing:
        //   double blockedFalsePositiveRate(size_t numBits, int k, size_t n);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "CLASS METHOD 'blockedFalsePositiveRate'" << endl
                          << "=======================================" << endl;

        static const struct {
            int         d_line;
            bsl::size_t d_numBits;
            int         d_numHashes;
            bsl::size_t d_numItems;
        } DATA[] = {
            //LINE  M          K    N
            //----  ---------  ---  ---------
            { L_,   512,       1,   1         },
            { L_,   512,       7,   10        },
            { L_,   512,       512, 1         },
            { L_,   512000,    1,   1         },
            { L_,   512 * 100, 7,   5000      },
            { L_,   512 * 100, 10,  4000      },
            { L_,   512 * 100, 14,  2500      },
            { L_,   512000,    3,   2000000   },
            { L_,   512 * 10,  20,  700       },
            { L_,   512,       64,  2000      },
            { L_,   9585152,   7,   1000000   },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int         LINE = DATA[ti].d_line;
            const bsl::size_t M    = DATA[ti].d_numBits;
            const int         K    = DATA[ti].d_numHashes;
            const bsl::size_t N    = DATA[ti].d_numItems;

            const double lambda   = double(N) / (double(M) / 512.0);
            const double logLam   = bsl::log(lambda);
            const double unsetOne = bsl::pow(1.0 - 1.0 / 512.0, double(K));
            const double last     = lambda + 40.0 * bsl::sqrt(lambda) + 40.0;

            double EXP    = 0.0;
            double logPmf = -lambda;
            for (int i = 0; i <= static_cast<int>(last); ++i) {
                if (0 < i) {
                    logPmf += logLam - bsl::log(double(i));
                }
                EXP += bsl::exp(logPmf)
                     * bsl::pow(1.0 - bsl::pow(unsetOne, double(i)),
                                double(K));
            }
            if (EXP > 1.0) {
                EXP = 1.0;
            }

            const double ACT = Util::blockedFalsePositiveRate(M, K, N);

            if (veryVerbose) { T_ P_(LINE) P_(EXP) P(ACT) }

            ASSERTV(LINE, EXP, ACT,
                    bsl::fabs(ACT - EXP) <= 1e-9 * EXP + 1e-300);
            ASSERTV(LINE, ACT, 0.0 < ACT && ACT <= 1.0);
        }

        ASSERT(1.0 == Util::blockedFalsePositiveRate(0,    1,  0));
        ASSERT(1.0 == Util::blockedFalsePositiveRate(0,    7,  100));
        ASSERT(0.0 == Util::blockedFalsePositiveRate(512,  3,  0));
        ASSERT(0.0 == Util::blockedFalsePositiveRate(5120, 512, 0));

        {
            for (int k = 2; k <= 20; k += 3) {
                for (bsl::size_t n = 100; n < 100000; n *= 3) {
                    const double B = Util::blockedFalsePositiveRate(512 * 100,
                                                                    k,
                                                                    n);
                    const double S = Util::falsePositiveRate(512 * 100, k, n);
                    if (S < 0.1) {
                        // Not overloaded (where the comparison can reverse).

                        ASSERTV(k, n, B, S, S < B);
                    }
                }
            }

            double prev = 0.0;
            for (bsl::size_t n = 1; n < 10000; n += 97) {
                const double r = Util::blockedFalsePositiveRate(10240, 5, n);
                ASSERTV(n, prev < r);
                prev = r;
            }
            prev = 1.0;
            for (bsl::size_t m = 2048; m < 100000; m += 1024) {
                const double r = Util::blockedFalsePositiveRate(m, 5, 1000);
                ASSERTV(m, r < prev);
                prev = r;
            }
        }

        if (verbose) cout << "\nNegative Testing." << endl;
        {
            bsls::AssertTestHandlerGuard hG;

            ASSERT_PASS(Util::blockedFalsePositiveRate(512,     1, 5));
            ASSERT_PASS(Util::blockedFalsePositiveRate(1024,  512, 5));
            ASSERT_PASS(Util::blockedFalsePositiveRate(0,       1, 5));
            ASSERT_FAIL(Util::blockedFalsePositiveRate(512,     0, 5));
            ASSERT_FAIL(Util::blockedFalsePositiveRate(512,    -1, 5));
            ASSERT_FAIL(Util::blockedFalsePositiveRate(512,   513, 5));
            ASSERT_FAIL(Util::blockedFalsePositiveRate(513,     1, 5));
            ASSERT_FAIL(Util::blockedFalsePositiveRate(1000,    1, 5));
        }
      } break;
      case 6: {
        // --------------------------------------------------------------------
        // CLASS METHOD 'estimateNumItems'
        //
        // Concerns:
        // 1. The result is `-(m / k) ln(1 - X / m)`.
        // 2. The result is 0 when no bit is set (including `0 == m`).
        // 3. The result is positive infinity when every bit is set.
        // 4. The estimate inverts the expected fill of a filter: when
        //    `X = m (1 - exp(-k n / m))`, the estimate is `n`.
        // 5. QoI: Precondition violations are detected.
        //
        // Plan:
        // 1. Table-driven comparison with the formula and boundary values.
        //    (C-1..3)
        // 2. Verify the round trip for several `(m, k, n)`.  (C-4)
        // 3. Use `BSLS_ASSERTTEST_*` for `k <= 0` and `X > m`.  (C-5)
        //
        // Testing:
        //   double estimateNumItems(size_t numBits, int k, size_t numBitsSet);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "CLASS METHOD 'estimateNumItems'" << endl
                          << "===============================" << endl;

        static const struct {
            int         d_line;
            bsl::size_t d_numBits;
            int         d_numHashes;
            bsl::size_t d_numBitsSet;
        } DATA[] = {
            //LINE  M        K   X
            //----  -------  --  -------
            { L_,   1,       1,  0       },
            { L_,   100,     1,  1       },
            { L_,   100,     3,  50      },
            { L_,   100,     7,  99      },
            { L_,   1000000, 7,  123456  },
            { L_,   1000000, 1,  999999  },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int         LINE = DATA[ti].d_line;
            const bsl::size_t M    = DATA[ti].d_numBits;
            const int         K    = DATA[ti].d_numHashes;
            const bsl::size_t X    = DATA[ti].d_numBitsSet;

            const double EXP = 0 == X
                             ? 0.0
                             : -(double(M) / K) * bsl::log(1.0 - double(X)
                                                                 / double(M));
            const double ACT = Util::estimateNumItems(M, K, X);

            if (veryVerbose) { T_ P_(LINE) P_(EXP) P(ACT) }

            ASSERTV(LINE, EXP, ACT, near(ACT, EXP));
        }

        ASSERT(0.0 == Util::estimateNumItems(0, 3, 0));
        ASSERT(0.0 == Util::estimateNumItems(10, 3, 0));
        const double INF = bsl::numeric_limits<double>::infinity();
        ASSERT(INF == Util::estimateNumItems(10, 3, 10));
        ASSERT(INF == Util::estimateNumItems(1,  1, 1));

        {
            const bsl::size_t M = 1000000;
            for (int k = 1; k <= 10; ++k) {
                for (bsl::size_t n = 1000; n <= 200000; n *= 10) {
                    const double      fill = 1.0 - bsl::exp(-double(k)
                                                        * double(n)
                                                        / double(M));
                    const bsl::size_t X    = static_cast<bsl::size_t>(
                                         bsl::floor(fill * double(M) + 0.5));
                    const double      EST  = Util::estimateNumItems(M, k, X);
                    ASSERTV(k, n, EST,
                            bsl::fabs(EST - double(n)) < 0.01 * double(n));
                }
            }
        }

        if (verbose) cout << "\nNegative Testing." << endl;
        {
            bsls::AssertTestHandlerGuard hG;

            ASSERT_PASS(Util::estimateNumItems(10, 1, 10));
            ASSERT_FAIL(Util::estimateNumItems(10, 0, 5));
            ASSERT_FAIL(Util::estimateNumItems(10, 1, 11));
        }
      } break;
      case 5: {
        // --------------------------------------------------------------------
        // CLASS METHOD 'falsePositiveRateFromFill'
        //
        // Concerns:
        // 1. The result is `(X / m)^k`.
        // 2. The result is 1 when `0 == m`, 0 when `0 == X < m`, and 1 when
        //    `X == m`.
        // 3. QoI: Precondition violations are detected.
        //
        // Plan:
        // 1. Table-driven comparison with `pow`, and boundary values.
        //    (C-1,2)
        // 2. Use `BSLS_ASSERTTEST_*` for `k <= 0` and `X > m`.  (C-3)
        //
        // Testing:
        //   double falsePositiveRateFromFill(size_t, int, size_t numBitsSet);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                         << "CLASS METHOD 'falsePositiveRateFromFill'" << endl
                         << "========================================" << endl;

        static const struct {
            int         d_line;
            bsl::size_t d_numBits;
            int         d_numHashes;
            bsl::size_t d_numBitsSet;
            double      d_expected;
        } DATA[] = {
            //LINE  M     K   X     EXPECTED
            //----  ----  --  ----  ---------------
            { L_,   0,    1,  0,    1.0             },
            { L_,   0,    7,  0,    1.0             },
            { L_,   10,   3,  0,    0.0             },
            { L_,   10,   3,  10,   1.0             },
            { L_,   10,   1,  5,    0.5             },
            { L_,   10,   2,  5,    0.25            },
            { L_,   100,  3,  10,   0.001           },
            { L_,   1024, 10, 512,  1.0 / 1024.0    },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int         LINE = DATA[ti].d_line;
            const bsl::size_t M    = DATA[ti].d_numBits;
            const int         K    = DATA[ti].d_numHashes;
            const bsl::size_t X    = DATA[ti].d_numBitsSet;
            const double      EXP  = DATA[ti].d_expected;

            const double ACT = Util::falsePositiveRateFromFill(M, K, X);

            if (veryVerbose) { T_ P_(LINE) P_(EXP) P(ACT) }

            ASSERTV(LINE, EXP, ACT, near(ACT, EXP));
        }

        if (verbose) cout << "\nNegative Testing." << endl;
        {
            bsls::AssertTestHandlerGuard hG;

            ASSERT_PASS(Util::falsePositiveRateFromFill(10, 1, 10));
            ASSERT_FAIL(Util::falsePositiveRateFromFill(10, 0, 5));
            ASSERT_FAIL(Util::falsePositiveRateFromFill(10, 1, 11));
        }
      } break;
      case 4: {
        // --------------------------------------------------------------------
        // CLASS METHOD 'falsePositiveRate'
        //
        // Concerns:
        // 1. The result is `(1 - exp(-k n / m))^k`.
        // 2. The result is 1 when `0 == m`, and 0 when `0 == n < m`.
        // 3. The result increases with `n` and decreases with `m`.
        // 4. At the optimal `k`, the result is about `2^-k`.
        // 5. QoI: A non-positive `k` is detected.
        //
        // Plan:
        // 1. Table-driven comparison with the formula and boundary values.
        //    (C-1,2)
        // 2. Verify monotonicity over ranges of `n` and `m`.  (C-3)
        // 3. Verify that `falsePositiveRate(m, k, m ln 2 / k)` is within 1%
        //    of `2^-k` for `k` in `[1 .. 20]`.  (C-4)
        // 4. Use `BSLS_ASSERTTEST_*` for `k <= 0`.  (C-5)
        //
        // Testing:
        //   double falsePositiveRate(size_t numBits, int k, size_t numItems);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "CLASS METHOD 'falsePositiveRate'" << endl
                          << "================================" << endl;

        static const struct {
            int         d_line;
            bsl::size_t d_numBits;
            int         d_numHashes;
            bsl::size_t d_numItems;
        } DATA[] = {
            //LINE  M         K   N
            //----  --------  --  --------
            { L_,   1,        1,  1        },
            { L_,   100,      1,  10       },
            { L_,   1000,     7,  100      },
            { L_,   9585059,  7,  1000000  },
            { L_,   1000,     3,  100000   },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int         LINE = DATA[ti].d_line;
            const bsl::size_t M    = DATA[ti].d_numBits;
            const int         K    = DATA[ti].d_numHashes;
            const bsl::size_t N    = DATA[ti].d_numItems;

            const double EXP = bsl::pow(1.0 - bsl::exp(-double(K) * double(N)
                                                                  / double(M)),
                                        double(K));
            const double ACT = Util::falsePositiveRate(M, K, N);

            if (veryVerbose) { T_ P_(LINE) P_(EXP) P(ACT) }

            ASSERTV(LINE, EXP, ACT, near(ACT, EXP));
        }

        ASSERT(1.0 == Util::falsePositiveRate(0,  1, 0));
        ASSERT(1.0 == Util::falsePositiveRate(0,  5, 100));
        ASSERT(0.0 == Util::falsePositiveRate(10, 3, 0));

        {
            double prev = 0.0;
            for (bsl::size_t n = 1; n < 10000; n += 97) {
                const double r = Util::falsePositiveRate(10000, 5, n);
                ASSERTV(n, prev < r);
                prev = r;
            }
            prev = 1.0;
            for (bsl::size_t m = 2000; m < 100000; m += 997) {
                const double r = Util::falsePositiveRate(m, 5, 1000);
                ASSERTV(m, r < prev);
                prev = r;
            }
        }

        for (int k = 1; k <= 20; ++k) {
            const bsl::size_t M = 10000000;
            const bsl::size_t N = static_cast<bsl::size_t>(
                                    bsl::floor(double(M) * LN2 / k + 0.5));
            const double      R = Util::falsePositiveRate(M, k, N);
            const double      E = bsl::pow(0.5, double(k));
            ASSERTV(k, R, E, bsl::fabs(R - E) < 0.01 * E);
        }

        if (verbose) cout << "\nNegative Testing." << endl;
        {
            bsls::AssertTestHandlerGuard hG;

            ASSERT_PASS(Util::falsePositiveRate(10,  1, 5));
            ASSERT_FAIL(Util::falsePositiveRate(10,  0, 5));
            ASSERT_FAIL(Util::falsePositiveRate(10, -1, 5));
        }
      } break;
      case 3: {
        // --------------------------------------------------------------------
        // CLASS METHOD 'optimalNumHashes'
        //
        // Concerns:
        // 1. The result is `(m / n) ln 2` rounded to the nearest integer.
        // 2. `0 == n` is treated as `1 == n`.
        // 3. The result is at least 1 (e.g., `0 == m`, or `m` much smaller
        //    than `n`).
        // 4. The result is at most `k_MAX_OPTIMAL_NUM_HASHES`.
        // 5. The result minimizes `falsePositiveRate` among integers (away
        //    from the clamping bounds).
        //
        // Plan:
        // 1. Table-driven comparison with hand-computed values, including
        //    the boundaries.  (C-1..4)
        // 2. For several `(m, n)`, verify that the rate at the result is no
        //    greater than at the result plus or minus one.  (C-5)
        //
        // Testing:
        //   int optimalNumHashes(size_t numBits, size_t expectedNumItems);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "CLASS METHOD 'optimalNumHashes'" << endl
                          << "===============================" << endl;

        const bsl::size_t MAX_SIZE = bsl::numeric_limits<bsl::size_t>::max();

        static const struct {
            int         d_line;
            bsl::size_t d_numBits;
            bsl::size_t d_numItems;
            int         d_expected;
        } DATA[] = {
            //LINE  M         N        EXP
            //----  --------  -------  ---
            { L_,   0,        0,       1   },
            { L_,   0,        100,     1   },
            { L_,   1,        100,     1   },
            { L_,   1,        0,       1   },  // 0.69 -> 1
            { L_,   2,        1,       1   },  // 1.39 -> 1
            { L_,   3,        1,       2   },  // 2.08 -> 2
            { L_,   10,       1,       7   },  // 6.93 -> 7
            { L_,   10,       0,       7   },
            { L_,   100,      10,      7   },
            { L_,   1000,     100,     7   },
            { L_,   9585059,  1000000, 7   },  // 6.64 -> 7
            { L_,   1440,     100,     10  },  // 9.98 -> 10
            { L_,   92,       1,       64  },  // 63.8 -> 64
            { L_,   94,       1,       64  },  // 65.2 -> clamped
            { L_,   MAX_SIZE, 1,       64  },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        ASSERT(64 == Util::k_MAX_OPTIMAL_NUM_HASHES);

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int         LINE = DATA[ti].d_line;
            const bsl::size_t M    = DATA[ti].d_numBits;
            const bsl::size_t N    = DATA[ti].d_numItems;
            const int         EXP  = DATA[ti].d_expected;

            const int ACT = Util::optimalNumHashes(M, N);

            if (veryVerbose) { T_ P_(LINE) P_(EXP) P(ACT) }

            ASSERTV(LINE, EXP, ACT, EXP == ACT);
        }

        for (bsl::size_t n = 10; n <= 10000; n *= 10) {
            for (bsl::size_t bitsPerItem = 2;
                 bitsPerItem <= 40;
                 bitsPerItem += 3) {
                const bsl::size_t M = n * bitsPerItem;
                const int         K = Util::optimalNumHashes(M, n);
                const double      R = Util::falsePositiveRate(M, K, n);

                ASSERTV(n, bitsPerItem, K,
                        R <= Util::falsePositiveRate(M, K + 1, n));
                if (1 < K) {
                    ASSERTV(n, bitsPerItem, K,
                            R <= Util::falsePositiveRate(M, K - 1, n));
                }
            }
        }
      } break;
      case 2: {
        // --------------------------------------------------------------------
        // CLASS METHOD 'optimalNumBits'
        //
        // Concerns:
        // 1. The result is `ceil(-n ln p / (ln 2)^2)`.
        // 2. `0 == n` is treated as `1 == n`.
        // 3. The result is at least 1.
        // 4. A filter sized by `optimalNumBits` and `optimalNumHashes` has a
        //    false-positive rate close to (within 15% of) the target.
        // 5. QoI: Precondition violations are detected.
        //
        // Plan:
        // 1. Table-driven comparison with hand-computed values.  (C-1..3)
        // 2. For several `(n, p)`, compute the rate of the resulting filter.
        //    (C-4)
        // 3. Use `BSLS_ASSERTTEST_*` to verify that `p <= 0`, `p >= 1`, NaN,
        //    and an unrepresentable result are detected.  (C-5)
        //
        // Testing:
        //   size_t optimalNumBits(size_t expectedNumItems, double fpRate);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "CLASS METHOD 'optimalNumBits'" << endl
                          << "=============================" << endl;

        static const struct {
            int         d_line;
            bsl::size_t d_numItems;
            double      d_rate;
            bsl::size_t d_expected;
        } DATA[] = {
            //LINE  N         P       EXP
            //----  --------  ------  ---------
            { L_,   0,        0.5,    2         },  // 1.44 -> 2
            { L_,   1,        0.5,    2         },
            { L_,   1,        0.99,   1         },  // 0.02 -> 1
            { L_,   100,      0.01,   959       },  // 958.5 -> 959
            { L_,   1000,     0.01,   9586      },  // 9585.06 -> 9586
            { L_,   1000000,  0.01,   9585059   },
            { L_,   1000000,  0.001,  14377588  },
            { L_,   1000,     1e-9,   43133     },  // 43132.4
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int         LINE = DATA[ti].d_line;
            const bsl::size_t N    = DATA[ti].d_numItems;
            const double      P    = DATA[ti].d_rate;
            const bsl::size_t EXP  = DATA[ti].d_expected;

            const bsl::size_t ACT = Util::optimalNumBits(N, P);

            if (veryVerbose) { T_ P_(LINE) P_(EXP) P(ACT) }

            ASSERTV(LINE, EXP, ACT, EXP == ACT);
        }

        {
            const double RATES[] = { 0.1, 0.05, 0.01, 0.001, 1e-4, 1e-6 };
            for (int ri = 0; ri < 6; ++ri) {
                for (bsl::size_t n = 100; n <= 1000000; n *= 100) {
                    const bsl::size_t M = Util::optimalNumBits(n, RATES[ri]);
                    const int         K = Util::optimalNumHashes(M, n);
                    const double      R = Util::falsePositiveRate(M, K, n);

                    if (veryVerbose) {
                        T_ P_(RATES[ri]) P_(n) P_(M) P_(K) P(R)
                    }

                    ASSERTV(ri, n, R, R < RATES[ri] * 1.15);
                }
            }
        }

        if (verbose) cout << "\nNegative Testing." << endl;
        {
            bsls::AssertTestHandlerGuard hG;

            const double NaN = bsl::numeric_limits<double>::quiet_NaN();

            ASSERT_PASS(Util::optimalNumBits(10, 0.5));
            ASSERT_FAIL(Util::optimalNumBits(10, 0.0));
            ASSERT_FAIL(Util::optimalNumBits(10, -0.5));
            ASSERT_FAIL(Util::optimalNumBits(10, 1.0));
            ASSERT_FAIL(Util::optimalNumBits(10, NaN));
            ASSERT_FAIL(Util::optimalNumBits(
                                   bsl::numeric_limits<bsl::size_t>::max(),
                                   1e-300));
        }
      } break;
      case 1: {
        // --------------------------------------------------------------------
        // BREATHING TEST
        //   This case exercises (but does not fully test) basic functionality.
        //
        // Concerns:
        // 1. The functions are sufficiently functional to enable
        //    comprehensive testing in subsequent test cases.
        //
        // Plan:
        // 1. Size a filter and evaluate its estimated properties.  (C-1)
        //
        // Testing:
        //   BREATHING TEST
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "BREATHING TEST" << endl
                          << "==============" << endl;

        const bsl::size_t M = Util::optimalNumBits(1000, 0.01);
        const int         K = Util::optimalNumHashes(M, 1000);
        const double      R = Util::falsePositiveRate(M, K, 1000);

        if (veryVerbose) { P_(M) P_(K) P(R) }

        ASSERT(9000 < M && M < 10000);
        ASSERT(7 == K);
        ASSERT(0.009 < R && R < 0.011);

        ASSERT(0.0 == Util::estimateNumItems(M, K, 0));
        ASSERT(0.0 == Util::falsePositiveRateFromFill(M, K, 0));
        ASSERT(1.0 == Util::falsePositiveRateFromFill(M, K, M));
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
