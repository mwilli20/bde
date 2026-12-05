// bdlc_artkeyutil.t.cpp                                              -*-C++-*-
#include <bdlc_artkeyutil.h>

#include <bslim_testutil.h>

#include <bsls_asserttest.h>
#include <bsls_types.h>

#include <bsl_cstdio.h>
#include <bsl_cstdlib.h>
#include <bsl_cstring.h>
#include <bsl_iostream.h>
#include <bsl_limits.h>
#include <bsl_string_view.h>

using namespace BloombergLP;
using namespace bsl;

// ============================================================================
//                             TEST PLAN
// ----------------------------------------------------------------------------
//                              Overview
//                              --------
// The component under test is a utility of pure functions that encode
// numeric values as fixed-length byte strings whose lexicographic order
// (comparing bytes as `unsigned char`, as `memcmp` does) is the numeric order
// of the values, and that decode them.  For each type we verify (1) the exact
// bytes produced for a table of values, including the extreme values of the
// type, (2) that decoding inverts encoding, and (3) that `memcmp` of two
// encodings has the sign of the numeric comparison of the values, for every
// pair in a table and over long runs of consecutive values.
//
// The private `storeBigEndian` and `loadBigEndian` functions are tested
// through the unsigned encodings, which use them directly.
// ----------------------------------------------------------------------------
// PRIVATE CLASS METHODS
// [ 2] void storeBigEndian(char *buffer, uint64_t value, int numBytes);
// [ 2] uint64_t loadBigEndian(const char *buffer, int numBytes);
//
// CLASS METHODS
// [ 4] double decodeDouble(const char *buffer);
// [ 3] int16_t decodeInt16(const char *buffer);
// [ 3] int32_t decodeInt32(const char *buffer);
// [ 3] int64_t decodeInt64(const char *buffer);
// [ 2] uint16_t decodeUint16(const char *buffer);
// [ 2] uint32_t decodeUint32(const char *buffer);
// [ 2] uint64_t decodeUint64(const char *buffer);
// [ 4] void encodeDouble(char *buffer, double value);
// [ 3] void encodeInt16(char *buffer, int16_t value);
// [ 3] void encodeInt32(char *buffer, int32_t value);
// [ 3] void encodeInt64(char *buffer, int64_t value);
// [ 2] void encodeUint16(char *buffer, uint16_t value);
// [ 2] void encodeUint32(char *buffer, uint32_t value);
// [ 2] void encodeUint64(char *buffer, uint64_t value);
// ----------------------------------------------------------------------------
// [ 1] BREATHING TEST
// [ 5] CONCERN: precondition violations are detected
// [ 6] USAGE EXAMPLE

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

#define ASSERT       BSLIM_TESTUTIL_ASSERT
#define ASSERTV      BSLIM_TESTUTIL_ASSERTV

#define LOOP_ASSERT  BSLIM_TESTUTIL_LOOP_ASSERT
#define LOOP0_ASSERT BSLIM_TESTUTIL_LOOP0_ASSERT
#define LOOP1_ASSERT BSLIM_TESTUTIL_LOOP1_ASSERT
#define LOOP2_ASSERT BSLIM_TESTUTIL_LOOP2_ASSERT
#define LOOP3_ASSERT BSLIM_TESTUTIL_LOOP3_ASSERT
#define LOOP4_ASSERT BSLIM_TESTUTIL_LOOP4_ASSERT
#define LOOP5_ASSERT BSLIM_TESTUTIL_LOOP5_ASSERT
#define LOOP6_ASSERT BSLIM_TESTUTIL_LOOP6_ASSERT

#define Q            BSLIM_TESTUTIL_Q   // Quote identifier literally.
#define P            BSLIM_TESTUTIL_P   // Print identifier and value.
#define P_           BSLIM_TESTUTIL_P_  // P(X) without '\n'.
#define T_           BSLIM_TESTUTIL_T_  // Print a tab (w/o newline).
#define L_           BSLIM_TESTUTIL_L_  // current Line number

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

typedef bdlc::ArtKeyUtil    Util;
typedef bsls::Types::Int64  Int64;
typedef bsls::Types::Uint64 Uint64;

// ============================================================================
//                       HELPER FUNCTIONS FOR TESTING
// ----------------------------------------------------------------------------

namespace {

/// Return -1, 0, or 1 according to whether the specified `numBytes` bytes
/// at the specified `a` compare (as `unsigned char`) less than, equal to,
/// or greater than those at the specified `b`.
int byteCompare(const char *a, const char *b, int numBytes)
{
    const int r = bsl::memcmp(a, b, numBytes);
    return r < 0 ? -1 : r > 0 ? 1 : 0;
}

/// Return -1, 0, or 1 according to whether the specified `a` is less than,
/// equal to, or greater than the specified `b`.
template <class TYPE>
int numericCompare(TYPE a, TYPE b)
{
    return a < b ? -1 : b < a ? 1 : 0;
}

/// Return `true` if the specified `numBytes` bytes at the specified
/// `buffer` are the big-endian representation of the specified `expected`
/// value, and `false` otherwise.
bool bytesAre(const char *buffer, Uint64 expected, int numBytes)
{
    for (int i = numBytes - 1; i >= 0; --i) {
        if (static_cast<unsigned char>(buffer[i]) != (expected & 0xFF)) {
            return false;                                             // RETURN
        }
        expected >>= 8;
    }
    return true;
}

/// Return the bit pattern of the specified `value`.
Uint64 bitsOf(double value)
{
    Uint64 bits;
    bsl::memcpy(&bits, &value, sizeof bits);
    return bits;
}

}  // close unnamed namespace

// ============================================================================
//                            MAIN PROGRAM
// ----------------------------------------------------------------------------

int main(int argc, char *argv[])
{
    const int  test        = argc > 1 ? atoi(argv[1]) : 0;
    const bool verbose     = argc > 2;
    const bool veryVerbose = argc > 3;

    cout << "TEST " << __FILE__ << " CASE " << test << endl;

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

        if (verbose) printf("\nUSAGE EXAMPLE"
                            "\n=============\n");

///Example 1: Comparing Signed Integers as Byte Strings
/// - - - - - - - - - - - - - - - - - - - - - - - - - -
// Suppose we want to compare signed integers by comparing byte strings.
//
// First, we encode two values:
// ```
    char negative[4];
    char positive[4];
    bdlc::ArtKeyUtil::encodeInt32(negative, -5);
    bdlc::ArtKeyUtil::encodeInt32(positive,  3);
// ```
// Then, we observe that the byte strings compare in numeric order:
// ```
    ASSERT(bsl::string_view(negative, 4) < bsl::string_view(positive, 4));
// ```
// Finally, we decode the values:
// ```
    ASSERT(-5 == bdlc::ArtKeyUtil::decodeInt32(negative));
    ASSERT( 3 == bdlc::ArtKeyUtil::decodeInt32(positive));
// ```
      } break;
      case 5: {
        // --------------------------------------------------------------------
        // TESTING PRECONDITIONS
        //
        // Concerns:
        // 1. Each function asserts (in safe mode) that `buffer` is not null.
        //
        // Plan:
        // 1. Call each function with a null and a valid buffer, using
        //    `ASSERT_SAFE_FAIL` and `ASSERT_SAFE_PASS`.  (C-1)
        //
        // Testing:
        //   CONCERN: precondition violations are detected
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING PRECONDITIONS"
                            "\n=====================\n");

        bsls::AssertTestHandlerGuard hG;

        char  buffer[8] = { 0 };
        char *null      = 0;

        ASSERT_SAFE_PASS(Util::encodeUint16(buffer, 1));
        ASSERT_SAFE_FAIL(Util::encodeUint16(null,   1));
        ASSERT_SAFE_PASS(Util::encodeUint32(buffer, 1));
        ASSERT_SAFE_FAIL(Util::encodeUint32(null,   1));
        ASSERT_SAFE_PASS(Util::encodeUint64(buffer, 1));
        ASSERT_SAFE_FAIL(Util::encodeUint64(null,   1));
        ASSERT_SAFE_PASS(Util::encodeInt16(buffer, 1));
        ASSERT_SAFE_FAIL(Util::encodeInt16(null,   1));
        ASSERT_SAFE_PASS(Util::encodeInt32(buffer, 1));
        ASSERT_SAFE_FAIL(Util::encodeInt32(null,   1));
        ASSERT_SAFE_PASS(Util::encodeInt64(buffer, 1));
        ASSERT_SAFE_FAIL(Util::encodeInt64(null,   1));
        ASSERT_SAFE_PASS(Util::encodeDouble(buffer, 1.0));
        ASSERT_SAFE_FAIL(Util::encodeDouble(null,   1.0));

        ASSERT_SAFE_PASS(Util::decodeUint16(buffer));
        ASSERT_SAFE_FAIL(Util::decodeUint16(null));
        ASSERT_SAFE_PASS(Util::decodeUint32(buffer));
        ASSERT_SAFE_FAIL(Util::decodeUint32(null));
        ASSERT_SAFE_PASS(Util::decodeUint64(buffer));
        ASSERT_SAFE_FAIL(Util::decodeUint64(null));
        ASSERT_SAFE_PASS(Util::decodeInt16(buffer));
        ASSERT_SAFE_FAIL(Util::decodeInt16(null));
        ASSERT_SAFE_PASS(Util::decodeInt32(buffer));
        ASSERT_SAFE_FAIL(Util::decodeInt32(null));
        ASSERT_SAFE_PASS(Util::decodeInt64(buffer));
        ASSERT_SAFE_FAIL(Util::decodeInt64(null));
        ASSERT_SAFE_PASS(Util::decodeDouble(buffer));
        ASSERT_SAFE_FAIL(Util::decodeDouble(null));
      } break;
      case 4: {
        // --------------------------------------------------------------------
        // TESTING DOUBLE ENCODING
        //
        // Concerns:
        // 1. The encoding of a non-negative value is its big-endian bit
        //    pattern with the sign bit flipped; that of a negative value is
        //    its complemented big-endian bit pattern.
        //
        // 2. Decoding restores the exact bit pattern of every value,
        //    including `-0.0`, subnormals, infinities, and NaNs.
        //
        // 3. The encodings of non-NaN values compare as the values do, except
        //    that `-0.0` sorts immediately before `+0.0`; a negative NaN sorts
        //    before, and a positive NaN after, all other values.
        //
        // 4. The buffer need not be aligned.
        //
        // Plan:
        // 1. For a table of values in ascending order (from negative NaN to
        //    positive NaN), check the bytes of each encoding, the round trip,
        //    and that the encodings of every pair compare as their table
        //    positions do.  Encode at every offset of a buffer.  (C-1..4)
        //
        // Testing:
        //   void encodeDouble(char *buffer, double value);
        //   double decodeDouble(const char *buffer);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING DOUBLE ENCODING"
                            "\n=======================\n");

        typedef bsl::numeric_limits<double> Lim;

        const double NAN_POS = Lim::quiet_NaN();
        const double NAN_NEG = -Lim::quiet_NaN();

        // Values in ascending order of encoding.

        const double VALUES[] = {
            bitsOf(NAN_NEG) >> 63 ? NAN_NEG : -NAN_NEG,
            -Lim::infinity(),
            -Lim::max(),
            -1.0e100,
            -2.0,
            -1.5,
            -1.0,
            -Lim::min(),
            -Lim::denorm_min(),
            -0.0,
            0.0,
            Lim::denorm_min(),
            Lim::min(),
            1.0,
            1.5,
            2.0,
            1.0e100,
            Lim::max(),
            Lim::infinity(),
            bitsOf(NAN_POS) >> 63 ? -NAN_POS : NAN_POS,
        };
        const int    NUM_VALUES = sizeof VALUES / sizeof *VALUES;

        ASSERT(1 == bitsOf(VALUES[0]) >> 63);
        ASSERT(0 == bitsOf(VALUES[NUM_VALUES - 1]) >> 63);

        for (int i = 0; i < NUM_VALUES; ++i) {
            const double V    = VALUES[i];
            const Uint64 BITS = bitsOf(V);

            if (veryVerbose) { T_ P_(i) P(V) }

            char buffer[16];
            for (int offset = 0; offset < 8; ++offset) {
                char *p = buffer + offset;
                Util::encodeDouble(p, V);

                const Uint64 EXP = BITS >> 63 ? ~BITS
                                              : BITS ^ 0x8000000000000000ULL;
                ASSERTV(i, offset, bytesAre(p, EXP, 8));
                ASSERTV(i, offset, BITS == bitsOf(Util::decodeDouble(p)));
            }

            for (int j = 0; j < NUM_VALUES; ++j) {
                char a[8];
                char b[8];
                Util::encodeDouble(a, V);
                Util::encodeDouble(b, VALUES[j]);
                ASSERTV(i, j, numericCompare(i, j) == byteCompare(a, b, 8));
            }
        }

        if (verbose) printf("\tconsecutive representable values\n");
        {
            // Successive bit patterns of non-negative values are successive
            // doubles; check that their encodings ascend across the
            // boundaries between subnormal and normal values and around 1.

            const Uint64 STARTS[] = { 0ULL,
                                      0x000FFFFFFFFFF000ULL,
                                      0x3FEFFFFFFFFFF000ULL };
            for (int s = 0; s < 3; ++s) {
                for (Uint64 k = STARTS[s]; k < STARTS[s] + 8192; ++k) {
                    const Uint64 kk = k + 1;
                    double       x;
                    double       y;
                    bsl::memcpy(&x, &k,  8);
                    bsl::memcpy(&y, &kk, 8);

                    char a[8];
                    char b[8];
                    Util::encodeDouble(a, x);
                    Util::encodeDouble(b, y);
                    ASSERTV(k, -1 == byteCompare(a, b, 8));
                    Util::encodeDouble(a, -y);
                    Util::encodeDouble(b, -x);
                    ASSERTV(k, -1 == byteCompare(a, b, 8));
                }
            }
        }
      } break;
      case 3: {
        // --------------------------------------------------------------------
        // TESTING SIGNED ENCODINGS
        //
        // Concerns:
        // 1. The encoding of a signed value is the big-endian representation
        //    of its two's complement with the sign bit flipped.
        //
        // 2. Decoding inverts encoding for every value, including the
        //    extreme values of each type, 0, and -1.
        //
        // 3. The encodings of two values compare as the values do, for every
        //    pair of a table of values and over long runs of consecutive
        //    values (including across 0 and at the ends of the range).
        //
        // 4. The buffer need not be aligned.
        //
        // Plan:
        // 1. For a table of values, check the encoded bytes at every offset
        //    of a buffer, the round trip, and the comparison of every pair.
        //    (C-1, 2, 4)
        //
        // 2. Every `int16_t` value, and runs of 100,000 consecutive values at
        //    each end of the range and across 0 for `int32_t` and `int64_t`:
        //    check the round trip and that each encoding sorts before the
        //    encoding of the next value.  (C-2, 3)
        //
        // Testing:
        //   void encodeInt16(char *buffer, int16_t value);
        //   void encodeInt32(char *buffer, int32_t value);
        //   void encodeInt64(char *buffer, int64_t value);
        //   int16_t decodeInt16(const char *buffer);
        //   int32_t decodeInt32(const char *buffer);
        //   int64_t decodeInt64(const char *buffer);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING SIGNED ENCODINGS"
                            "\n========================\n");

        static const Int64 VALUES[] = {
            bsl::numeric_limits<Int64>::min(),
            bsl::numeric_limits<Int64>::min() + 1,
            -0x100000000LL,
            static_cast<Int64>(bsl::numeric_limits<bsl::int32_t>::min()),
            -0x10000LL,
            static_cast<Int64>(bsl::numeric_limits<bsl::int16_t>::min()),
            -256,
            -255,
            -2,
            -1,
            0,
            1,
            2,
            127,
            128,
            255,
            256,
            static_cast<Int64>(bsl::numeric_limits<bsl::int16_t>::max()),
            0x10000LL,
            static_cast<Int64>(bsl::numeric_limits<bsl::int32_t>::max()),
            0x100000000LL,
            0x0102030405060708LL,
            bsl::numeric_limits<Int64>::max() - 1,
            bsl::numeric_limits<Int64>::max(),
        };
        const int          NUM_VALUES = sizeof VALUES / sizeof *VALUES;

        if (verbose) printf("\ttable of values\n");

        for (int i = 0; i < NUM_VALUES; ++i) {
            const Int64 V = VALUES[i];

            if (veryVerbose) { T_ P_(i) P(V) }

            char buffer[16];
            for (int offset = 0; offset < 8; ++offset) {
                char *p = buffer + offset;

                Util::encodeInt64(p, V);
                ASSERTV(i, offset, bytesAre(p,
                                            static_cast<Uint64>(V)
                                                ^ 0x8000000000000000ULL,
                                            8));
                ASSERTV(i, offset, V == Util::decodeInt64(p));

                if (V >= bsl::numeric_limits<bsl::int32_t>::min()
                 && V <= bsl::numeric_limits<bsl::int32_t>::max()) {
                    const bsl::int32_t V32 = static_cast<bsl::int32_t>(V);
                    Util::encodeInt32(p, V32);
                    ASSERTV(i, offset, bytesAre(p,
                                                (static_cast<Uint64>(V)
                                                    ^ 0x80000000ULL)
                                                & 0xFFFFFFFFULL,
                                                4));
                    ASSERTV(i, offset, V32 == Util::decodeInt32(p));
                }
                if (V >= bsl::numeric_limits<bsl::int16_t>::min()
                 && V <= bsl::numeric_limits<bsl::int16_t>::max()) {
                    const bsl::int16_t V16 = static_cast<bsl::int16_t>(V);
                    Util::encodeInt16(p, V16);
                    ASSERTV(i, offset, bytesAre(p,
                                                (static_cast<Uint64>(V)
                                                    ^ 0x8000ULL)
                                                & 0xFFFFULL,
                                                2));
                    ASSERTV(i, offset, V16 == Util::decodeInt16(p));
                }
            }

            for (int j = 0; j < NUM_VALUES; ++j) {
                const Int64 W = VALUES[j];
                char        a[8];
                char        b[8];

                Util::encodeInt64(a, V);
                Util::encodeInt64(b, W);
                ASSERTV(i, j, numericCompare(V, W) == byteCompare(a, b, 8));
            }
        }

        if (verbose) printf("\tall `int16_t` values\n");
        {
            for (int v = -32768; v <= 32767; ++v) {
                char a[2];
                Util::encodeInt16(a, static_cast<bsl::int16_t>(v));
                ASSERTV(v, v == Util::decodeInt16(a));
                if (v < 32767) {
                    char b[2];
                    Util::encodeInt16(b, static_cast<bsl::int16_t>(v + 1));
                    ASSERTV(v, -1 == byteCompare(a, b, 2));
                }
            }
        }

        if (verbose) printf("\truns of consecutive values\n");
        {
            const Int64 RUN = 100000;

            const Int64 MIN32 = bsl::numeric_limits<bsl::int32_t>::min();
            const Int64 MAX32 = bsl::numeric_limits<bsl::int32_t>::max();
            const Int64 STARTS32[] = { MIN32, -RUN / 2, MAX32 - RUN };
            for (int s = 0; s < 3; ++s) {
                for (Int64 v = STARTS32[s]; v < STARTS32[s] + RUN; ++v) {
                    const bsl::int32_t x = static_cast<bsl::int32_t>(v);
                    const bsl::int32_t y = static_cast<bsl::int32_t>(v + 1);
                    char               a[4];
                    char               b[4];
                    Util::encodeInt32(a, x);
                    Util::encodeInt32(b, y);
                    ASSERTV(v, x == Util::decodeInt32(a));
                    ASSERTV(v, y == Util::decodeInt32(b));
                    ASSERTV(v, -1 == byteCompare(a, b, 4));
                }
            }

            const Int64 MIN64 = bsl::numeric_limits<Int64>::min();
            const Int64 MAX64 = bsl::numeric_limits<Int64>::max();
            const Int64 STARTS64[] = { MIN64, -RUN / 2, MAX64 - RUN };
            for (int s = 0; s < 3; ++s) {
                for (Int64 v = STARTS64[s]; v < STARTS64[s] + RUN; ++v) {
                    char a[8];
                    char b[8];
                    Util::encodeInt64(a, v);
                    Util::encodeInt64(b, v + 1);
                    ASSERTV(v, v     == Util::decodeInt64(a));
                    ASSERTV(v, v + 1 == Util::decodeInt64(b));
                    ASSERTV(v, -1 == byteCompare(a, b, 8));
                }
            }
        }
      } break;
      case 2: {
        // --------------------------------------------------------------------
        // TESTING UNSIGNED ENCODINGS
        //
        // Concerns:
        // 1. The encoding of an unsigned value is its big-endian
        //    representation, written to exactly `sizeof` the type bytes.
        //
        // 2. Decoding inverts encoding for every value, including 0 and the
        //    maximum value of each type.
        //
        // 3. The encodings of two values compare as the values do.
        //
        // 4. The buffer need not be aligned, and no byte outside the
        //    encoding is written.
        //
        // Plan:
        // 1. For a table of values, encode into a buffer filled with a
        //    sentinel at every offset, and check the bytes written, that the
        //    sentinel is intact on both sides, and the round trip.
        //    (C-1, 2, 4)
        //
        // 2. Compare the encodings of every pair of table values, every
        //    `uint16_t` value with its successor, and runs of consecutive
        //    values at both ends of the range for `uint32_t` and `uint64_t`.
        //    (C-3)
        //
        // Testing:
        //   void encodeUint16(char *buffer, uint16_t value);
        //   void encodeUint32(char *buffer, uint32_t value);
        //   void encodeUint64(char *buffer, uint64_t value);
        //   uint16_t decodeUint16(const char *buffer);
        //   uint32_t decodeUint32(const char *buffer);
        //   uint64_t decodeUint64(const char *buffer);
        //   void storeBigEndian(char *buffer, uint64_t value, int numBytes);
        //   uint64_t loadBigEndian(const char *buffer, int numBytes);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING UNSIGNED ENCODINGS"
                            "\n==========================\n");

        static const Uint64 VALUES[] = {
            0ULL,
            1ULL,
            0x7FULL,
            0x80ULL,
            0xFFULL,
            0x100ULL,
            0x7FFFULL,
            0x8000ULL,
            0xFFFFULL,
            0x10000ULL,
            0x01020304ULL,
            0x7FFFFFFFULL,
            0x80000000ULL,
            0xFFFFFFFFULL,
            0x100000000ULL,
            0x0102030405060708ULL,
            0x7FFFFFFFFFFFFFFFULL,
            0x8000000000000000ULL,
            0xFFFFFFFFFFFFFFFEULL,
            0xFFFFFFFFFFFFFFFFULL,
        };
        const int           NUM_VALUES = sizeof VALUES / sizeof *VALUES;

        const char SENTINEL = '\x5A';

        for (int i = 0; i < NUM_VALUES; ++i) {
            const Uint64 V = VALUES[i];

            if (veryVerbose) { T_ P_(i) P(V) }

            for (int offset = 0; offset < 8; ++offset) {
                char buffer[24];
                bsl::memset(buffer, SENTINEL, sizeof buffer);
                char *p = buffer + 8 + offset;

                Util::encodeUint64(p, V);
                ASSERTV(i, offset, bytesAre(p, V, 8));
                ASSERTV(i, offset, V == Util::decodeUint64(p));
                ASSERTV(i, offset, SENTINEL == p[-1] && SENTINEL == p[8]);

                if (V <= 0xFFFFFFFFULL) {
                    bsl::memset(buffer, SENTINEL, sizeof buffer);
                    const bsl::uint32_t V32 = static_cast<bsl::uint32_t>(V);
                    Util::encodeUint32(p, V32);
                    ASSERTV(i, offset, bytesAre(p, V, 4));
                    ASSERTV(i, offset, V32 == Util::decodeUint32(p));
                    ASSERTV(i, offset, SENTINEL == p[-1] && SENTINEL == p[4]);
                }
                if (V <= 0xFFFFULL) {
                    bsl::memset(buffer, SENTINEL, sizeof buffer);
                    const bsl::uint16_t V16 = static_cast<bsl::uint16_t>(V);
                    Util::encodeUint16(p, V16);
                    ASSERTV(i, offset, bytesAre(p, V, 2));
                    ASSERTV(i, offset, V16 == Util::decodeUint16(p));
                    ASSERTV(i, offset, SENTINEL == p[-1] && SENTINEL == p[2]);
                }
            }

            for (int j = 0; j < NUM_VALUES; ++j) {
                const Uint64 W = VALUES[j];
                char         a[8];
                char         b[8];

                Util::encodeUint64(a, V);
                Util::encodeUint64(b, W);
                ASSERTV(i, j, numericCompare(V, W) == byteCompare(a, b, 8));
            }
        }

        if (verbose) printf("\tconsecutive values\n");
        {
            for (unsigned v = 0; v < 65535; ++v) {
                char a[2];
                char b[2];
                Util::encodeUint16(a, static_cast<bsl::uint16_t>(v));
                Util::encodeUint16(b, static_cast<bsl::uint16_t>(v + 1));
                ASSERTV(v, v == Util::decodeUint16(a));
                ASSERTV(v, -1 == byteCompare(a, b, 2));
            }

            const Uint64 RUN = 100000;
            const Uint64 STARTS32[] = { 0, 0xFFFFFFFFULL - RUN };
            for (int s = 0; s < 2; ++s) {
                for (Uint64 v = STARTS32[s]; v < STARTS32[s] + RUN; ++v) {
                    char a[4];
                    char b[4];
                    Util::encodeUint32(a, static_cast<bsl::uint32_t>(v));
                    Util::encodeUint32(b, static_cast<bsl::uint32_t>(v + 1));
                    ASSERTV(v, v == Util::decodeUint32(a));
                    ASSERTV(v, -1 == byteCompare(a, b, 4));
                }
            }
            const Uint64 STARTS64[] = { 0, 0xFFFFFFFFFFFFFFFFULL - RUN };
            for (int s = 0; s < 2; ++s) {
                for (Uint64 v = STARTS64[s]; v < STARTS64[s] + RUN; ++v) {
                    char a[8];
                    char b[8];
                    Util::encodeUint64(a, v);
                    Util::encodeUint64(b, v + 1);
                    ASSERTV(v, v == Util::decodeUint64(a));
                    ASSERTV(v, -1 == byteCompare(a, b, 8));
                }
            }
        }
      } break;
      case 1: {
        // --------------------------------------------------------------------
        // BREATHING TEST
        //   This case exercises (but does not fully test) basic
        //   functionality.
        //
        // Concerns:
        // 1. The class is sufficiently functional to enable comprehensive
        //    testing in subsequent test cases.
        //
        // Plan:
        // 1. Encode and decode a few values of each type, and check that
        //    the encodings compare as the values do.  (C-1)
        //
        // Testing:
        //   BREATHING TEST
        // --------------------------------------------------------------------

        if (verbose) printf("\nBREATHING TEST"
                            "\n==============\n");

        char a[8];
        char b[8];

        Util::encodeUint32(a, 1);
        Util::encodeUint32(b, 256);
        ASSERT(-1 == byteCompare(a, b, 4));
        ASSERT(  1 == Util::decodeUint32(a));
        ASSERT(256 == Util::decodeUint32(b));

        Util::encodeInt64(a, -1);
        Util::encodeInt64(b,  0);
        ASSERT(-1 == byteCompare(a, b, 8));
        ASSERT(-1 == Util::decodeInt64(a));
        ASSERT( 0 == Util::decodeInt64(b));

        Util::encodeDouble(a, -0.5);
        Util::encodeDouble(b,  0.25);
        ASSERT(-1 == byteCompare(a, b, 8));
        ASSERT(-0.5  == Util::decodeDouble(a));
        ASSERT(0.25 == Util::decodeDouble(b));
      } break;
      default: {
        cerr << "WARNING: CASE `" << test << "' NOT FOUND." << endl;
        testStatus = -1;
      }
    }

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
