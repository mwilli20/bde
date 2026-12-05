// bdlc_artkeyutil.h                                                  -*-C++-*-
#ifndef INCLUDED_BDLC_ARTKEYUTIL
#define INCLUDED_BDLC_ARTKEYUTIL

#include <bsls_ident.h>
BSLS_IDENT("$Id: $")

//@PURPOSE: Provide order-preserving byte-string encodings of numeric values.
//
//@CLASSES:
//  bdlc::ArtKeyUtil: namespace for order-preserving key encoding functions
//
//@SEE_ALSO: bdlc_adaptiveradixtree
//
//@DESCRIPTION: This component provides a utility `struct`,
// `bdlc::ArtKeyUtil`, containing functions that encode numeric values as
// fixed-length byte strings whose lexicographic order (comparing bytes as
// `unsigned char`, as `bsl::string_view::compare` does) is the same as the
// numeric order of the values, and functions that decode such byte strings.
// Such encodings allow numeric (or composite) keys to be used with a
// container keyed by byte strings, such as `bdlc::AdaptiveRadixTree` (see
// `bdlc_adaptiveradixtree`), while preserving the ordering of iteration and
// of range queries.
//
// The encodings are:
//
// * Unsigned integers: big-endian (most significant byte first).
// * Signed integers: big-endian two's complement with the sign bit flipped,
//   so that negative values sort before non-negative values.
// * `double`: the big-endian IEEE-754 bit pattern with the sign bit flipped
//   for non-negative values and all bits flipped for negative values.  Note
//   that `-0.0` sorts immediately before `+0.0`, and that NaN values sort
//   before all other values (negative NaN) or after them (positive NaN).
//
// Each `encode*` function writes exactly `sizeof` the value type bytes; the
// buffer need not be aligned.  Composite keys can be formed by concatenating
// encodings of fixed-length fields.
//
///Usage
///-----
// This section illustrates intended use of this component.
//
///Example 1: Comparing Signed Integers as Byte Strings
/// - - - - - - - - - - - - - - - - - - - - - - - - - -
// Suppose we want to compare signed integers by comparing byte strings.
//
// First, we encode two values:
// ```
// char negative[4];
// char positive[4];
// bdlc::ArtKeyUtil::encodeInt32(negative, -5);
// bdlc::ArtKeyUtil::encodeInt32(positive,  3);
// ```
// Then, we observe that the byte strings compare in numeric order:
// ```
// assert(bsl::string_view(negative, 4) < bsl::string_view(positive, 4));
// ```
// Finally, we decode the values:
// ```
// assert(-5 == bdlc::ArtKeyUtil::decodeInt32(negative));
// assert( 3 == bdlc::ArtKeyUtil::decodeInt32(positive));
// ```

#include <bdlscm_version.h>

#include <bsls_assert.h>

#include <bsl_cstdint.h>
#include <bsl_cstring.h>

namespace BloombergLP {
namespace bdlc {

                             // =================
                             // struct ArtKeyUtil
                             // =================

/// This `struct` provides a namespace for functions that encode numeric
/// values as byte strings whose lexicographic order matches the numeric
/// order of the values, and that decode such byte strings.
struct ArtKeyUtil {

  private:
    // PRIVATE CLASS METHODS

    /// Write the specified `numBytes` least-significant bytes of the
    /// specified `value` to the specified `buffer`, most significant first.
    static void storeBigEndian(char          *buffer,
                               bsl::uint64_t  value,
                               int            numBytes);

    /// Return the value of the specified `numBytes` bytes at the specified
    /// `buffer`, interpreted as a big-endian unsigned integer.
    static bsl::uint64_t loadBigEndian(const char *buffer, int numBytes);

  public:
    // CLASS METHODS

    /// Return the `double` value encoded in the 8 bytes at the specified
    /// `buffer` by `encodeDouble`.  The behavior is undefined unless
    /// `buffer` is not null.
    static double decodeDouble(const char *buffer);

    /// Return the value encoded in the 2 bytes at the specified `buffer` by
    /// `encodeInt16`.  The behavior is undefined unless `buffer` is not
    /// null.
    static bsl::int16_t decodeInt16(const char *buffer);

    /// Return the value encoded in the 4 bytes at the specified `buffer` by
    /// `encodeInt32`.  The behavior is undefined unless `buffer` is not
    /// null.
    static bsl::int32_t decodeInt32(const char *buffer);

    /// Return the value encoded in the 8 bytes at the specified `buffer` by
    /// `encodeInt64`.  The behavior is undefined unless `buffer` is not
    /// null.
    static bsl::int64_t decodeInt64(const char *buffer);

    /// Return the value encoded in the 2 bytes at the specified `buffer` by
    /// `encodeUint16`.  The behavior is undefined unless `buffer` is not
    /// null.
    static bsl::uint16_t decodeUint16(const char *buffer);

    /// Return the value encoded in the 4 bytes at the specified `buffer` by
    /// `encodeUint32`.  The behavior is undefined unless `buffer` is not
    /// null.
    static bsl::uint32_t decodeUint32(const char *buffer);

    /// Return the value encoded in the 8 bytes at the specified `buffer` by
    /// `encodeUint64`.  The behavior is undefined unless `buffer` is not
    /// null.
    static bsl::uint64_t decodeUint64(const char *buffer);

    /// Write to the specified `buffer` the 8-byte order-preserving encoding
    /// of the specified `value`.  The behavior is undefined unless `buffer`
    /// is not null and has room for 8 bytes.
    static void encodeDouble(char *buffer, double value);

    /// Write to the specified `buffer` the 2-byte order-preserving encoding
    /// of the specified `value`.  The behavior is undefined unless `buffer`
    /// is not null and has room for 2 bytes.
    static void encodeInt16(char *buffer, bsl::int16_t value);

    /// Write to the specified `buffer` the 4-byte order-preserving encoding
    /// of the specified `value`.  The behavior is undefined unless `buffer`
    /// is not null and has room for 4 bytes.
    static void encodeInt32(char *buffer, bsl::int32_t value);

    /// Write to the specified `buffer` the 8-byte order-preserving encoding
    /// of the specified `value`.  The behavior is undefined unless `buffer`
    /// is not null and has room for 8 bytes.
    static void encodeInt64(char *buffer, bsl::int64_t value);

    /// Write to the specified `buffer` the 2-byte order-preserving encoding
    /// of the specified `value`.  The behavior is undefined unless `buffer`
    /// is not null and has room for 2 bytes.
    static void encodeUint16(char *buffer, bsl::uint16_t value);

    /// Write to the specified `buffer` the 4-byte order-preserving encoding
    /// of the specified `value`.  The behavior is undefined unless `buffer`
    /// is not null and has room for 4 bytes.
    static void encodeUint32(char *buffer, bsl::uint32_t value);

    /// Write to the specified `buffer` the 8-byte order-preserving encoding
    /// of the specified `value`.  The behavior is undefined unless `buffer`
    /// is not null and has room for 8 bytes.
    static void encodeUint64(char *buffer, bsl::uint64_t value);
};

// ============================================================================
//                             INLINE DEFINITIONS
// ============================================================================

                             // -----------------
                             // struct ArtKeyUtil
                             // -----------------

// PRIVATE CLASS METHODS
inline
bsl::uint64_t ArtKeyUtil::loadBigEndian(const char *buffer, int numBytes)
{
    bsl::uint64_t result = 0;
    for (int i = 0; i < numBytes; ++i) {
        result = (result << 8) | static_cast<unsigned char>(buffer[i]);
    }
    return result;
}

inline
void ArtKeyUtil::storeBigEndian(char          *buffer,
                                bsl::uint64_t  value,
                                int            numBytes)
{
    for (int i = numBytes - 1; i >= 0; --i) {
        buffer[i] = static_cast<char>(value & 0xFF);
        value >>= 8;
    }
}

// CLASS METHODS
inline
double ArtKeyUtil::decodeDouble(const char *buffer)
{
    BSLS_ASSERT_SAFE(buffer);

    const bsl::uint64_t k_SIGN = 0x8000000000000000ULL;

    bsl::uint64_t bits = loadBigEndian(buffer, 8);
    bits = (bits & k_SIGN) ? (bits ^ k_SIGN) : ~bits;

    double result;
    bsl::memcpy(&result, &bits, sizeof result);
    return result;
}

inline
bsl::int16_t ArtKeyUtil::decodeInt16(const char *buffer)
{
    BSLS_ASSERT_SAFE(buffer);

    return static_cast<bsl::int16_t>(
          static_cast<bsl::uint16_t>(loadBigEndian(buffer, 2) ^ 0x8000U));
}

inline
bsl::int32_t ArtKeyUtil::decodeInt32(const char *buffer)
{
    BSLS_ASSERT_SAFE(buffer);

    return static_cast<bsl::int32_t>(static_cast<bsl::uint32_t>(
                                     loadBigEndian(buffer, 4) ^ 0x80000000UL));
}

inline
bsl::int64_t ArtKeyUtil::decodeInt64(const char *buffer)
{
    BSLS_ASSERT_SAFE(buffer);

    return static_cast<bsl::int64_t>(loadBigEndian(buffer, 8)
                                     ^ 0x8000000000000000ULL);
}

inline
bsl::uint16_t ArtKeyUtil::decodeUint16(const char *buffer)
{
    BSLS_ASSERT_SAFE(buffer);

    return static_cast<bsl::uint16_t>(loadBigEndian(buffer, 2));
}

inline
bsl::uint32_t ArtKeyUtil::decodeUint32(const char *buffer)
{
    BSLS_ASSERT_SAFE(buffer);

    return static_cast<bsl::uint32_t>(loadBigEndian(buffer, 4));
}

inline
bsl::uint64_t ArtKeyUtil::decodeUint64(const char *buffer)
{
    BSLS_ASSERT_SAFE(buffer);

    return loadBigEndian(buffer, 8);
}

inline
void ArtKeyUtil::encodeDouble(char *buffer, double value)
{
    BSLS_ASSERT_SAFE(buffer);

    const bsl::uint64_t k_SIGN = 0x8000000000000000ULL;

    bsl::uint64_t bits;
    bsl::memcpy(&bits, &value, sizeof bits);
    bits = (bits & k_SIGN) ? ~bits : (bits ^ k_SIGN);

    storeBigEndian(buffer, bits, 8);
}

inline
void ArtKeyUtil::encodeInt16(char *buffer, bsl::int16_t value)
{
    BSLS_ASSERT_SAFE(buffer);

    storeBigEndian(buffer,
                   static_cast<bsl::uint16_t>(value) ^ 0x8000U,
                   2);
}

inline
void ArtKeyUtil::encodeInt32(char *buffer, bsl::int32_t value)
{
    BSLS_ASSERT_SAFE(buffer);

    storeBigEndian(buffer,
                   static_cast<bsl::uint32_t>(value) ^ 0x80000000UL,
                   4);
}

inline
void ArtKeyUtil::encodeInt64(char *buffer, bsl::int64_t value)
{
    BSLS_ASSERT_SAFE(buffer);

    storeBigEndian(buffer,
                   static_cast<bsl::uint64_t>(value) ^ 0x8000000000000000ULL,
                   8);
}

inline
void ArtKeyUtil::encodeUint16(char *buffer, bsl::uint16_t value)
{
    BSLS_ASSERT_SAFE(buffer);

    storeBigEndian(buffer, value, 2);
}

inline
void ArtKeyUtil::encodeUint32(char *buffer, bsl::uint32_t value)
{
    BSLS_ASSERT_SAFE(buffer);

    storeBigEndian(buffer, value, 4);
}

inline
void ArtKeyUtil::encodeUint64(char *buffer, bsl::uint64_t value)
{
    BSLS_ASSERT_SAFE(buffer);

    storeBigEndian(buffer, value, 8);
}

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
