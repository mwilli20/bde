// bdlsk_hyperloglog.t.cpp                                            -*-C++-*-
#include <bdlsk_hyperloglog.h>

#include <bdlsk_hashutil.h>

#include <bdlc_flathashset.h>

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

#include <bslx_byteinstream.h>
#include <bslx_byteoutstream.h>
#include <bslx_testinstream.h>
#include <bslx_testinstreamexception.h>
#include <bslx_testoutstream.h>

#include <bsl_cmath.h>
#include <bsl_cstdio.h>
#include <bsl_cstdlib.h>
#include <bsl_cstring.h>
#include <bsl_iostream.h>
#include <bsl_limits.h>
#include <bsl_set.h>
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
// The component under test is a value-semantic, allocator-aware class
// template implementing a HyperLogLog sketch, and a component-private utility
// implementing Ertl's improved cardinality estimator and the computation of
// the register index, rank, and sparse entry of a hash value.  The value of a
// sketch is its precision, seed, representation (dense or sparse), and
// registers or entries.  The registers of a dense sketch are allocated by
// the constructor, so the concerns include that construction is
// exception-neutral and that no insertion into a dense sketch allocates; a
// sparse sketch allocates as it grows, so the concerns include the strong
// guarantee of its insertions and merges, that it never uses more memory than
// a dense sketch, and that it converts to a dense sketch equal to one into
// which the same keys were inserted.
//
// The register update is tested exactly using a test hashing algorithm whose
// hash value is the key itself, so that the register index and rank (and the
// sparse entry) of each key are known.  The estimator is tested against a
// direct (slow) evaluation of its formula, and the accuracy of the estimate
// against the documented standard error, for fixed seeds and inputs (so the
// tests are deterministic).
//
// Primary Manipulators:
//  - `HyperLogLog(int p, uint64_t seed, Representation r, const A& a)`
//  - `insert(const KEY& key)`
//
// Basic Accessors:
//  - `precision`
//  - `seed`
//  - `isSparse`
//  - `registerValue`
//  - `get_allocator`
//
// Certain standard value-semantic-type test cases are omitted:
//  - Case 3 (gg/ggg): values are built with `insert`; case 3 tests the
//    accessors.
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
// [16] static int precisionForStandardError(double standardError);
// [10] static int maxSupportedBdexVersion(int versionSelector);
// [ 4] double HyperLogLog_Imp::estimate(const uint64_t *, int, uint64_t);
// [ 4] double HyperLogLog_Imp::sigma(double x);
// [ 4] double HyperLogLog_Imp::tau(double x);
// [ 2] size_t HyperLogLog_Imp::denseIndex(uint64_t hash, int p);
// [ 2] int HyperLogLog_Imp::denseRank(uint64_t hash, int p);
// [13] size_t HyperLogLog_Imp::denseIndexOfEntry(uint32_t entry, int p);
// [13] int HyperLogLog_Imp::denseRankOfEntry(uint32_t entry, int p);
// [13] uint32_t HyperLogLog_Imp::sparseEntry(uint64_t hash);
//
// CREATORS
// [ 2] explicit HyperLogLog(int precision, const A& a = {});
// [ 2] HyperLogLog(int precision, uint64_t seed, const A& a = {});
// [ 2] HyperLogLog(int p, uint64_t s, Representation r, const A& = {});
// [ 7] HyperLogLog(const HyperLogLog& original, const A& a = {});
// [11] HyperLogLog(MovableRef<HyperLogLog> original);
// [11] HyperLogLog(MovableRef<HyperLogLog> original, const A& a);
// [ 2] ~HyperLogLog();
//
// MANIPULATORS
// [ 9] HyperLogLog& operator=(const HyperLogLog& rhs);
// [12] HyperLogLog& operator=(MovableRef<HyperLogLog> rhs);
// [15] void clear();
// [ 2] bool insert(const KEY& key);
// [14] void merge(const HyperLogLog& other);
// [ 8] void swap(HyperLogLog& other);
// [10] STREAM& bdexStreamIn(STREAM& stream, int version);
//
// ACCESSORS
// [ 4] double estimate() const;
// [ 3] bool isSparse() const;
// [ 3] size_t numBytes() const;
// [ 3] size_t numRegisters() const;
// [ 3] int precision() const;
// [ 3] int registerValue(size_t index) const;
// [ 3] uint64_t seed() const;
// [ 3] double standardError() const;
// [10] STREAM& bdexStreamOut(STREAM& stream, int version) const;
// [ 3] allocator_type get_allocator() const;
// [ 5] ostream& print(ostream& stream, int level = 0, int sPL = 4) const;
//
// FREE OPERATORS
// [ 6] bool operator==(const HyperLogLog&, const HyperLogLog&);
// [ 6] bool operator!=(const HyperLogLog&, const HyperLogLog&);
// [ 5] ostream& operator<<(ostream&, const HyperLogLog&);
//
// FREE FUNCTIONS
// [ 8] void swap(HyperLogLog& a, HyperLogLog& b);
//
// PRIVATE CLASS METHODS
// [13] static void foldEntries(RegisterArray *, const EntryArray&, int);
// [ 3] static size_t numDenseBytes(int precision);
//
// PRIVATE MANIPULATORS
// [13] void convertToDense();
// [13] bool insertEntry(uint32_t entry);
//
// PRIVATE ACCESSORS
// [13] size_t maxNumEntries() const;
// ----------------------------------------------------------------------------
// [ 1] BREATHING TEST
// [18] USAGE EXAMPLE
// [ 2] CONCERN: The registers are allocated by the constructor only.
// [ 2] CONCERN: Traits and nested types are as documented.
// [ 2] CONCERN: The register index and rank are computed from the hash.
// [13] CONCERN: A converted sparse sketch equals a dense one.
// [13] CONCERN: A sparse sketch never uses more memory than a dense one.
// [17] CONCERN: The estimate is within the documented standard error.
// [17] CONCERN: Duplicate insertions do not change the sketch.
// [17] CONCERN: The sketch works with other key types and algorithms.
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

typedef bsl::uint64_t           Uint64;
typedef bsl::uint32_t           Uint32;
typedef bslmf::MovableRefUtil   MoveUtil;
typedef bdlsk::HyperLogLog_Imp  Imp;

/// This class is a seeded `bslh` hashing algorithm whose hash value is the
/// last 8 bytes passed to it (in native byte order), so that the hash value
/// of a `bsl::uint64_t` key is the key itself.  The seed is ignored.
class IdentityHashAlgorithm {

    // DATA
    Uint64 d_value;  // last 8 bytes passed to `operator()`

  public:
    // TYPES
    typedef Uint64 result_type;

    enum { k_SEED_LENGTH = 1 };

    // CREATORS

    /// Create an algorithm object, ignoring the specified `seed`.
    explicit IdentityHashAlgorithm(const char *seed)
    : d_value(0)
    {
        (void)seed;
    }

    // MANIPULATORS

    /// Load the specified `numBytes` bytes at the specified `data` into the
    /// hash value if `8 == numBytes`, and ignore them otherwise.
    void operator()(const void *data, bsl::size_t numBytes)
    {
        if (sizeof d_value == numBytes) {
            bsl::memcpy(&d_value, data, sizeof d_value);
        }
    }

    /// Return the hash value.
    result_type computeHash()
    {
        return d_value;
    }
};

typedef bdlsk::HyperLogLog<int>                              Obj;
typedef bdlsk::HyperLogLog<int, 7>                           Obj7;
typedef bdlsk::HyperLogLog<int, 8>                           Obj8;
typedef bdlsk::HyperLogLog<Uint64, 6, IdentityHashAlgorithm> IObj;
typedef bdlsk::HyperLogLog<Uint64, 8, IdentityHashAlgorithm> IObj8;

const Obj::Representation DENSE  = Obj::e_DENSE;
const Obj::Representation SPARSE = Obj::e_SPARSE;

/// Seeds used throughout the test driver, including extreme values.
const Uint64 SEEDS[] = { 0, 1, 0x5eedULL, 0xfedcba9876543210ULL, ~Uint64(0) };
const int    NUM_SEEDS = sizeof SEEDS / sizeof *SEEDS;

/// Precisions used throughout the test driver.
const int PRECISIONS[]   = { 4, 5, 8, 11, 14, 18 };
const int NUM_PRECISIONS = sizeof PRECISIONS / sizeof *PRECISIONS;

const int k_VERSION_SELECTOR = 20261204;

bool             verbose = false;
bool         veryVerbose = false;
bool     veryVeryVerbose = false;
bool veryVeryVeryVerbose = false;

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

/// Return a hash value whose register index in a dense sketch having the
/// specified `precision` is the specified `index`, and whose rank is the
/// specified `rank`.  The behavior is undefined unless
/// `index < 2^precision` and `1 <= rank <= 65 - precision`.
Uint64 hashFor(Uint64 index, int rank, int precision)
{
    const Uint64 high = index << (64 - precision);
    return 65 - precision == rank ? high
                                  : high | (Uint64(1) << (64 - precision
                                                             - rank));
}

/// Insert into the specified `sketch` the integer keys in
/// `[first .. first + numKeys - 1]`.
template <class SKETCH>
void insertRange(SKETCH *sketch, int first, int numKeys)
{
    for (int i = 0; i < numKeys; ++i) {
        sketch->insert(first + i);
    }
}

/// Return `true` if every register of the specified `sketch` is 0, and
/// `false` otherwise.
template <class SKETCH>
bool allRegistersZero(const SKETCH& sketch)
{
    for (bsl::size_t i = 0; i < sketch.numRegisters(); ++i) {
        if (0 != sketch.registerValue(i)) {
            return false;                                             // RETURN
        }
    }
    return true;
}

/// Return `true` if the specified sketches `a` and `b` have the same
/// register values, and `false` otherwise.
template <class SKETCH_A, class SKETCH_B>
bool sameRegisters(const SKETCH_A& a, const SKETCH_B& b)
{
    if (a.numRegisters() != b.numRegisters()) {
        return false;                                                 // RETURN
    }
    for (bsl::size_t i = 0; i < a.numRegisters(); ++i) {
        if (a.registerValue(i) != b.registerValue(i)) {
            return false;                                             // RETURN
        }
    }
    return true;
}

/// Return `true` if the specified `estimate` is within 4% of 1 (the estimate
/// of a sketch holding one key, which is not exactly 1), and `false`
/// otherwise.
bool isAboutOne(double estimate)
{
    return 0.96 < estimate && estimate < 1.04;
}

/// Return the value of Ertl's `sigma` function at the specified `x`,
/// computed by direct summation of 64 terms.
double referenceSigma(double x)
{
    double sum = x;
    for (int k = 1; k < 64; ++k) {
        sum += bsl::pow(x, bsl::pow(2.0, k)) * bsl::pow(2.0, k - 1);
    }
    return sum;
}

/// Return the value of Ertl's `tau` function at the specified `x`, computed
/// by direct summation of 64 terms.
double referenceTau(double x)
{
    double sum = 1 - x;
    for (int k = 1; k < 64; ++k) {
        const double t = 1 - bsl::pow(x, bsl::pow(2.0, -k));
        sum -= t * t * bsl::pow(2.0, -k);
    }
    return sum / 3;
}

/// Return the estimate of Ertl's improved estimator for the specified
/// `histogram` of the register values (in `[0 .. q + 1]`) of a sketch having
/// the specified `numRegisters` registers and the specified `q`, evaluating
/// the formula directly, or 0 if all registers are 0.
double referenceEstimate(const Uint64 *histogram, int q, double numRegisters)
{
    const double m = numRegisters;

    if (m == static_cast<double>(histogram[0])) {
        return 0;                                                     // RETURN
    }

    double z = m * referenceTau(1 - static_cast<double>(histogram[q + 1]) / m)
                 * bsl::pow(2.0, -q);
    for (int k = 1; k <= q; ++k) {
        z += static_cast<double>(histogram[k]) * bsl::pow(2.0, -k);
    }
    z += m * referenceSigma(static_cast<double>(histogram[0]) / m);

    return m * m / (2 * bsl::log(2.0)) / z;
}

/// Return the reference estimate (see `referenceEstimate`) computed from
/// the registers of the specified dense `sketch`.
template <class SKETCH>
double referenceDenseEstimate(const SKETCH& sketch)
{
    Uint64 histogram[66] = { 0 };
    for (bsl::size_t i = 0; i < sketch.numRegisters(); ++i) {
        ++histogram[sketch.registerValue(i)];
    }
    return referenceEstimate(histogram,
                             64 - sketch.precision(),
                             static_cast<double>(sketch.numRegisters()));
}

/// Return the reference estimate (see `referenceEstimate`) of a sketch of
/// precision 25 having the specified sparse `entries` (in any order, one per
/// index).
double referenceSparseEstimate(const bsl::set<Uint32>& entries)
{
    Uint64 histogram[66] = { 0 };
    for (bsl::set<Uint32>::const_iterator it = entries.begin();
                                          it != entries.end();
                                          ++it) {
        ++histogram[*it & 63];
    }
    histogram[0] = (Uint64(1) << 25) - entries.size();
    return referenceEstimate(histogram, 39, 33554432.0);
}

/// Return `true` if streaming in the specified `length` bytes at the
/// specified `data` into the specified `object` with version 1 succeeds,
/// consuming all the data, and `false` otherwise, in which case verify that
/// `object` is unchanged.
template <class SKETCH>
bool streamsIn(SKETCH *object, const char *data, bsl::size_t length)
{
    bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
    const SKETCH         ORIGINAL(*object, &sa);

    bslx::TestInStream in(data, length);
    object->bdexStreamIn(in, 1);
    if (!in) {
        ASSERT(ORIGINAL == *object);
        return false;                                                 // RETURN
    }
    return in.isEmpty();
}

/// Write to the specified `out` the version 1 header of a sketch having the
/// specified `precision`, `representation`, and `seed`, then the specified
/// `registers` (as `Uint8` arrays of at most 256 elements) if
/// `0 == representation`, or the specified `numEntries` and `entries` (as
/// `Uint32` arrays of at most 256 elements) otherwise, without validation,
/// so that invalid representations can be made.
template <class STREAM>
void putSketch(STREAM                           *out,
               int                               precision,
               int                               representation,
               Uint64                            seed,
               const bsl::vector<unsigned char>& registers,
               unsigned int                      numEntries,
               const bsl::vector<unsigned int>&  entries)
{
    out->putInt32(precision);
    out->putInt8(representation);
    out->putUint64(seed);

    if (0 == representation) {
        for (bsl::size_t done = 0; done < registers.size(); done += 256) {
            const bsl::size_t left = registers.size() - done;
            const int         n    = static_cast<int>(left < 256 ? left : 256);
            out->putArrayUint8(&registers[done], n);
        }
    }
    else {
        out->putUint32(numEntries);
        for (bsl::size_t done = 0; done < entries.size(); done += 256) {
            const bsl::size_t left = entries.size() - done;
            const int         n    = static_cast<int>(left < 256 ? left : 256);
            out->putArrayUint32(&entries[done], n);
        }
    }
}

/// Load into the specified `values` a set of sketches having distinct
/// values (dense and sparse, empty and not, several precisions and seeds,
/// and a sparse sketch converted to the dense representation), using the
/// specified `allocator`.
template <class SKETCH>
void makeValues(bsl::vector<SKETCH> *values, bslma::Allocator *allocator)
{
    for (int rep = 0; rep < 2; ++rep) {
        const typename SKETCH::Representation R =
                     static_cast<typename SKETCH::Representation>(rep);

        values->push_back(SKETCH(4, 0, R, allocator));
        values->push_back(SKETCH(4, 1, R, allocator));
        values->push_back(SKETCH(5, 0, R, allocator));

        SKETCH a(4, 0, R, allocator);
        a.insert(1);
        values->push_back(a);

        SKETCH b(4, 0, R, allocator);
        b.insert(1);
        b.insert(2);
        values->push_back(b);

        SKETCH c(10, 7, R, allocator);
        insertRange(&c, 0, 50);
        values->push_back(c);

        SKETCH d(11, 7, R, allocator);
        insertRange(&d, 0, 400);
        values->push_back(d);
    }

    // A dense sketch having more registers than one chunk (256), and a
    // sparse one having more entries than one chunk.

    SKETCH e(10, 3, SKETCH::e_DENSE, allocator);
    insertRange(&e, 0, 1000);
    values->push_back(e);

    SKETCH f(12, 3, SKETCH::e_SPARSE, allocator);
    insertRange(&f, 0, 600);
    ASSERT(f.isSparse());
    values->push_back(f);

    // A converted sketch.

    SKETCH g(4, 0, SKETCH::e_SPARSE, allocator);
    insertRange(&g, 0, 100);
    ASSERT(!g.isSparse());
    values->push_back(g);

    for (bsl::size_t i = 0; i < values->size(); ++i) {
        for (bsl::size_t j = 0; j < i; ++j) {
            ASSERTV(i, j, (*values)[i] != (*values)[j]);
        }
    }
}

/// Verify, for every pair `(u, v)` of the specified `values`, that
/// streaming `u` out and then into an object having the value `v` gives an
/// object having the value `u`, that each method returns its stream, and
/// that `bdexStreamIn` is exception neutral and provides the strong
/// guarantee, for both allocation and stream exceptions.  Use the specified
/// `name` in diagnostics.
template <class SKETCH>
void testBdexRoundTrips(const bsl::vector<SKETCH>& values, const char *name)
{
    bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
    bslma::TestAllocator oa("object",  veryVeryVeryVerbose);

    const int VERSION = SKETCH::maxSupportedBdexVersion(k_VERSION_SELECTOR);

    for (bsl::size_t ui = 0; ui < values.size(); ++ui) {
        const SKETCH& U = values[ui];

        bslx::TestOutStream out(k_VERSION_SELECTOR, &sa);
        ASSERTV(name, ui, &out == &U.bdexStreamOut(out, VERSION));
        ASSERTV(name, ui, out);

        const char *const OD  = out.data();
        const bsl::size_t LOD = out.length();

        for (bsl::size_t vi = 0; vi < values.size(); ++vi) {
            const SKETCH& V = values[vi];

            bslx::TestInStream in(OD, LOD);
            SKETCH             mX(V, &oa);
            const SKETCH&      X = mX;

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
            ASSERTV(name, ui, vi, &oa == X.get_allocator());
        }
    }
}

/// Verify, for each of the specified `values`, that streaming it into an
/// object having another value from an invalid stream, an empty stream, or
/// any truncation of its representation, or with an unsupported version,
/// invalidates the stream and leaves the object unchanged, and that
/// streaming it out with an unsupported version invalidates the stream.
/// Use the specified `name` in diagnostics.
template <class SKETCH>
void testBdexInvalidStreams(const bsl::vector<SKETCH>& values,
                            const char                *name)
{
    bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
    bslma::TestAllocator oa("object",  veryVeryVeryVerbose);

    const int VERSION = SKETCH::maxSupportedBdexVersion(k_VERSION_SELECTOR);

    const bsl::size_t N = values.size();

    for (bsl::size_t ui = 0; ui < N; ++ui) {
        const SKETCH& U = values[ui];
        const SKETCH& V = values[(ui + 1) % N];

        bslx::TestOutStream out(k_VERSION_SELECTOR, &sa);
        U.bdexStreamOut(out, VERSION);

        const char *const OD  = out.data();
        const bsl::size_t LOD = out.length();

        // Invalid stream.
        {
            bslx::TestInStream in(OD, LOD);
            in.invalidate();

            SKETCH mX(V, &oa);
            ASSERTV(name, ui, &in == &mX.bdexStreamIn(in, VERSION));
            ASSERTV(name, ui, !in);
            ASSERTV(name, ui, V == mX);
        }

        // Empty stream.
        {
            bslx::TestInStream in("", 0);

            SKETCH mX(V, &oa);
            ASSERTV(name, ui, &in == &mX.bdexStreamIn(in, VERSION));
            ASSERTV(name, ui, !in);
            ASSERTV(name, ui, V == mX);
        }

        // Every truncation (sampled for long representations).

        const bsl::size_t STEP = LOD > 4096 ? 97 : 1;
        for (bsl::size_t len = 0; len < LOD; len += STEP) {
            bslx::TestInStream in(OD, len);

            SKETCH mX(V, &oa);
            mX.bdexStreamIn(in, VERSION);
            ASSERTV(name, ui, len, !in);
            ASSERTV(name, ui, len, V == mX);
        }

        // Unsupported versions.

        static const int BAD_VERSIONS[] = { 0, 2, -1 };
        for (int bi = 0; bi < 3; ++bi) {
            const int BAD = BAD_VERSIONS[bi];
            {
                bslx::TestInStream in(OD, LOD);

                SKETCH mX(V, &oa);
                mX.bdexStreamIn(in, BAD);
                ASSERTV(name, ui, BAD, !in);
                ASSERTV(name, ui, BAD, V == mX);
            }
            {
                bslx::TestOutStream bad(k_VERSION_SELECTOR, &sa);
                ASSERTV(name, ui, BAD, &bad == &U.bdexStreamOut(bad, BAD));
                ASSERTV(name, ui, BAD, !bad);
            }
        }
    }
}

/// Verify the sparse representation for sketches having registers of the
/// (template parameter) `BITS` bits: for several precisions, insert random
/// hash values into a sparse sketch and a dense sketch, verifying after each
/// insertion that the return values agree with a model of the sparse
/// entries, that the sparse sketch converts exactly when it would have more
/// than `numBytes()` of the dense sketch divided by 4 entries, that it never
/// uses more memory than the dense sketch, that its registers are those of
/// the dense sketch, that its estimate matches the reference estimate of its
/// entries, and that, once converted, it equals the dense sketch.
template <int BITS>
void testSparse()
{
    typedef bdlsk::HyperLogLog<Uint64, BITS, IdentityHashAlgorithm> Sketch;

    bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
    bslma::TestAllocator oa("object",  veryVeryVeryVerbose);

    static const int PREC[] = { 4, 5, 7, 10, 13 };

    for (int pi = 0; pi < 5; ++pi) {
        const int P = PREC[pi];

        Sketch mD(P, 0, Sketch::e_DENSE,  &oa);  const Sketch& D = mD;
        Sketch mS(P, 0, Sketch::e_SPARSE, &oa);  const Sketch& S = mS;

        const bsl::size_t MAX_ENTRIES = D.numBytes() / 4;

        bsl::set<Uint32> entries(&sa);       // model of the sparse entries
        bsl::set<Uint32> indices(&sa);       // their indices
        Uint64           state = BITS * 100 + P;
        bool             converted = false;

        for (bsl::size_t i = 0; !converted || i < 3 * MAX_ENTRIES; ++i) {
            // Draw hash values from few sparse indices, so that entries are
            // also raised, not only added.

            Uint64 hash = nextRandom(&state);
            if (0 == i % 3 && !indices.empty()) {
                const Uint32 index = *indices.begin();
                hash = (Uint64(index) << 39) | (hash >> 25 >> (i % 40));
            }
            if (0 == i % 101) {
                hash &= ~((Uint64(1) << 39) - 1);  // maximum sparse rank
            }

            const Uint32 ENTRY = Imp::sparseEntry(hash);
            const Uint32 INDEX = ENTRY >> 6;

            const bool DENSE_CHANGED  = mD.insert(hash);
            const bool WAS_SPARSE     = S.isSparse();
            const bool SPARSE_CHANGED = mS.insert(hash);

            if (WAS_SPARSE) {
                // The model: one entry per index, holding the maximum rank.

                bool expChanged = true;
                if (indices.count(INDEX)) {
                    bsl::set<Uint32>::iterator it =
                                               entries.lower_bound(INDEX << 6);
                    if (*it < ENTRY) {
                        entries.erase(it);
                        entries.insert(ENTRY);
                    }
                    else {
                        expChanged = false;
                    }
                }
                else {
                    indices.insert(INDEX);
                    entries.insert(ENTRY);
                }

                ASSERTV(BITS, P, i, expChanged == SPARSE_CHANGED);
                ASSERTV(BITS, P, i, entries.size(), MAX_ENTRIES,
                        S.isSparse() == (entries.size() <= MAX_ENTRIES));
                if (!S.isSparse()) {
                    converted = true;
                    ASSERTV(BITS, P, i, D == S);
                    ASSERTV(BITS, P, i, D.numBytes() == S.numBytes());
                }
                else {
                    ASSERTV(BITS, P, i, S.numBytes() <= D.numBytes());
                    ASSERTV(BITS, P, i,
                            entries.size() * 4 <= S.numBytes());
                    if (i < 50 || 0 == i % 37) {
                        ASSERTV(BITS, P, i, sameRegisters(D, S));
                        const double EXP = referenceSparseEstimate(entries);
                        const double EST = S.estimate();
                        ASSERTV(BITS, P, i, EXP, EST,
                                bsl::fabs(EXP - EST) <= 1e-9 * EXP);
                        ASSERTV(BITS, P, i, D != S);
                    }
                }
            }
            else {
                ASSERTV(BITS, P, i, DENSE_CHANGED == SPARSE_CHANGED);
                ASSERTV(BITS, P, i, D == S);
            }
        }
        ASSERTV(BITS, P, converted);
        ASSERTV(BITS, P, D == S);
    }
}

                       // ===========================
                       // Benchmark support (case -1)
                       // ===========================

/// Insert the specified `stream` into a sketch of the (template parameter)
/// type `SKETCH` having the specified `precision` and `representation`,
/// and print the insertion and estimation times, the memory used, and the
/// relative error with respect to the specified `exact` count.
template <class SKETCH>
void benchmarkSketch(const bsl::vector<Uint64>&      stream,
                     int                             precision,
                     typename SKETCH::Representation representation,
                     double                          exact)
{
    const double N = static_cast<double>(stream.size());

    bsls::Stopwatch      timer;
    bslma::TestAllocator sa("sketch");
    SKETCH               sketch(precision, 0, representation, &sa);

    timer.start();
    for (bsl::size_t i = 0; i < stream.size(); ++i) {
        sketch.insert(stream[i]);
    }
    timer.stop();
    const double insertTime = timer.elapsedTime() * 1e9 / N;

    const int numEstimates = 100;
    double    estimate     = 0;
    timer.reset();
    timer.start();
    for (int i = 0; i < numEstimates; ++i) {
        estimate += sketch.estimate();
    }
    timer.stop();
    estimate /= numEstimates;
    const double estimateTime = timer.elapsedTime() * 1e6 / numEstimates;

    bsl::printf("    BITS=%d p=%2d %s insert ns %5.1f | estimate us %7.1f |"
                " bytes %6lld | error %+.3f%% (std err %.2f%%)\n",
                static_cast<int>(SKETCH::k_BITS),
                precision,
                SKETCH::e_SPARSE == representation ? "sparse" : "dense ",
                insertTime,
                estimateTime,
                static_cast<long long>(sa.numBytesInUse()),
                100.0 * (estimate - exact) / exact,
                100.0 * sketch.standardError());
}

/// Run the benchmark on the specified `stream` (having keys drawn from the
/// specified `numKeys` values), printing the insertion time and memory of
/// the exact sets, and the results of `benchmarkSketch` for several
/// precisions and register widths.
void benchmark(const bsl::vector<Uint64>& stream, Uint64 numKeys)
{
    typedef bsl::unordered_set<Uint64>  USet;
    typedef bdlc::FlatHashSet<Uint64>   FSet;

    const double N = static_cast<double>(stream.size());

    bsls::Stopwatch timer;

    bslma::TestAllocator ua("uset"), fa("fset");
    USet                 uset(&ua);
    FSet                 fset(&fa);

    timer.start();
    for (bsl::size_t i = 0; i < stream.size(); ++i) {
        uset.insert(stream[i]);
    }
    timer.stop();
    const double usetInsert = timer.elapsedTime() * 1e9 / N;

    timer.reset();
    timer.start();
    for (bsl::size_t i = 0; i < stream.size(); ++i) {
        fset.insert(stream[i]);
    }
    timer.stop();
    const double fsetInsert = timer.elapsedTime() * 1e9 / N;

    const double exact = static_cast<double>(fset.size());
    ASSERT(uset.size() == fset.size());

    bsl::printf("U=%-10llu distinct=%-9llu"
                " insert ns: uset %5.1f fset %5.1f |"
                " bytes: uset %lld fset %lld\n",
                static_cast<unsigned long long>(numKeys),
                static_cast<unsigned long long>(fset.size()),
                usetInsert,
                fsetInsert,
                static_cast<long long>(ua.numBytesInUse()),
                static_cast<long long>(fa.numBytesInUse()));

    typedef bdlsk::HyperLogLog<Uint64, 6> Sketch6;
    typedef bdlsk::HyperLogLog<Uint64, 8> Sketch8;

    static const int PREC[] = { 10, 14, 16 };
    for (int pi = 0; pi < 3; ++pi) {
        benchmarkSketch<Sketch6>(stream, PREC[pi], Sketch6::e_DENSE, exact);
        benchmarkSketch<Sketch8>(stream, PREC[pi], Sketch8::e_DENSE, exact);
    }
    benchmarkSketch<Sketch6>(stream, 14, Sketch6::e_SPARSE, exact);
}

/// Print the time per key (insertions and one estimate) and the memory of
/// sparse and dense sketches of precision 14, and of `bdlc::FlatHashSet`,
/// each holding the specified `numKeys` distinct keys, averaged over enough
/// objects to insert about 10,000,000 keys, using new and delete for the
/// timed objects.
void benchmarkSmall(int numKeys)
{
    typedef bdlsk::HyperLogLog<Uint64> Sketch;
    typedef bdlc::FlatHashSet<Uint64>  FSet;

    const int numObjects = 10000000 / numKeys;

    bslma::NewDeleteAllocator nda;
    bsls::Stopwatch           timer;
    double                    times[3] = { 0, 0, 0 };
    double                    bytes[3] = { 0, 0, 0 };
    double                    error    = 0;

    for (int kind = 0; kind < 3; ++kind) {
        Uint64 state = numKeys;
        double sum   = 0;

        timer.reset();
        timer.start();
        for (int s = 0; s < numObjects; ++s) {
            if (2 == kind) {
                FSet set(&nda);
                for (int i = 0; i < numKeys; ++i) {
                    set.insert(nextRandom(&state));
                }
                sum += static_cast<double>(set.size());
            }
            else {
                Sketch sketch(14,
                              0,
                              0 == kind ? Sketch::e_SPARSE : Sketch::e_DENSE,
                              &nda);
                for (int i = 0; i < numKeys; ++i) {
                    sketch.insert(nextRandom(&state));
                }
                sum += sketch.estimate();
            }
        }
        timer.stop();
        times[kind] = timer.elapsedTime() * 1e9 / numObjects / numKeys;
        if (0 == kind) {
            error = sum / numObjects / numKeys - 1;
        }

        // Memory, measured on one object.

        bslma::TestAllocator ta("small");
        state = numKeys;
        if (2 == kind) {
            FSet set(&ta);
            for (int i = 0; i < numKeys; ++i) {
                set.insert(nextRandom(&state));
            }
            bytes[kind] = static_cast<double>(ta.numBytesInUse());
        }
        else {
            Sketch sketch(14,
                          0,
                          0 == kind ? Sketch::e_SPARSE : Sketch::e_DENSE,
                          &ta);
            for (int i = 0; i < numKeys; ++i) {
                sketch.insert(nextRandom(&state));
            }
            bytes[kind] = static_cast<double>(ta.numBytesInUse());
        }
    }

    bsl::printf("n=%-6d per key ns (insert + estimate): sparse %6.1f"
                " dense %6.1f fset %6.1f | bytes: sparse %6.0f dense %6.0f"
                " fset %6.0f | sparse mean error %+.4f%%\n",
                numKeys,
                times[0],
                times[1],
                times[2],
                bytes[0],
                bytes[1],
                bytes[2],
                100.0 * error);
}

}  // close unnamed namespace

// ============================================================================
//                            MAIN PROGRAM
// ----------------------------------------------------------------------------

int main(int argc, char *argv[])
{
    int test = argc > 1 ? bsl::atoi(argv[1]) : 0;

    verbose             = argc > 2;
    veryVerbose         = argc > 3;
    veryVeryVerbose     = argc > 4;
    veryVeryVeryVerbose = argc > 5;

    cout << "TEST " << __FILE__ << " CASE " << test << endl;

    // CONCERN: In no case does memory come from the global allocator.

    bslma::TestAllocator globalAllocator("global", veryVeryVeryVerbose);
    bslma::Default::setGlobalAllocator(&globalAllocator);

    bslma::TestAllocator defaultAllocator("default", veryVeryVeryVerbose);
    bslma::Default::setDefaultAllocatorRaw(&defaultAllocator);

    // Memory for test scaffolding (models, scratch strings).

    bslma::TestAllocator scratch("scratch", veryVeryVeryVerbose);

    switch (test) { case 0:  // Zero is always the leading case.
      case 18: {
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

        // `ostringstream::str` returns a string using the default allocator.

        bslma::DefaultAllocatorGuard dag(&scratch);

///Usage
///-----
// This section illustrates intended usage of this component.
//
///Example 1: Counting Unique Visitors
///- - - - - - - - - - - - - - - - - -
// Suppose that we want to count the unique visitors of a web site, each
// identified by an integer, without storing the identifiers of all the
// visitors.
//
// First, we choose a precision giving a standard error of at most 1%:
// ```
        typedef bdlsk::HyperLogLog<int> Sketch;

        const int precision = Sketch::precisionForStandardError(0.01);
        ASSERT(14 == precision);
// ```
// Then, we create a sketch, and insert the identifiers of 200,000 visits made
// by 50,000 distinct visitors (each visiting 4 times):
// ```
        bslma::TestAllocator oa("object");

        Sketch visitors(precision, &oa);

        for (int i = 0; i < 200000; ++i) {
            visitors.insert(i % 50000);
        }
// ```
// Next, we observe that the estimated number of unique visitors is within 4%
// (about 4 standard errors) of 50,000:
// ```
        const double estimate = visitors.estimate();
        ASSERT(48000 < estimate && estimate < 52000);
        ASSERT(visitors.standardError() < 0.01);
// ```
// Finally, we observe that the sketch uses about 13 KiB (16,384 registers of
// 6 bits), whatever the number of visitors:
// ```
        ASSERT(13112 == visitors.numBytes());
        ASSERT(13112 == oa.numBytesInUse());
// ```
//
///Example 2: Counting the Union of Several Streams
/// - - - - - - - - - - - - - - - - - - - - - - - -
// Suppose that two servers each count the distinct user names they see, and
// that we want the number of distinct user names seen by either server.  We
// cannot add the two estimates, because some users were seen by both servers,
// but we can merge the sketches, which have the same precision and seed.
//
// First, we create a sketch for each server, and insert the names it sees:
// 3,000 names are seen by the first server, 2,000 by the second, and 1,000 of
// them by both:
// ```
        const bsl::uint64_t seed = 0x5eedULL;

        bdlsk::HyperLogLog<bsl::string> serverA(12, seed, &oa);
        bdlsk::HyperLogLog<bsl::string> serverB(12, seed, &oa);

        for (int i = 0; i < 4000; ++i) {
            bsl::ostringstream name;
            name << "user" << i;
            if (i < 3000) {
                serverA.insert(name.str());
            }
            if (i >= 2000) {
                serverB.insert(name.str());
            }
        }
// ```
// Then, we merge the second sketch into a copy of the first:
// ```
        bdlsk::HyperLogLog<bsl::string> both(serverA, &oa);
        both.merge(serverB);
// ```
// Finally, we observe that the estimate of the union is close to 4,000, the
// number of distinct names, whereas the sum of the two estimates is close to
// 5,000:
// ```
        ASSERT(3800 < both.estimate() && both.estimate() < 4200);
        ASSERT(4800 < serverA.estimate() + serverB.estimate());
// ```
//
///Example 3: Many Small Sketches
/// - - - - - - - - - - - - - - -
// Suppose that we count the distinct visitors of each of many pages of a web
// site, and that most pages have few visitors.  Sparse sketches use memory in
// proportion to the number of visitors of each page, and are nearly exact
// for small counts.
//
// First, we create a sparse sketch of precision 14 for a page, and insert 100
// distinct visitors:
// ```
        Sketch page(14, 0, Sketch::e_SPARSE, &oa);
        for (int i = 0; i < 100; ++i) {
            page.insert(i);
        }
// ```
// Then, we observe that the sketch is still sparse, uses much less memory
// than the 13 KiB of a dense sketch, and that its estimate is nearly exact:
// ```
        ASSERT(page.isSparse());
        ASSERT(page.numBytes() <= 4 * 128);
        ASSERT(99.5 < page.estimate() && page.estimate() < 100.5);
// ```
// Finally, we observe that, after many more insertions, the sketch converts
// itself to the dense representation, using no more memory than a dense
// sketch:
// ```
        for (int i = 100; i < 100000; ++i) {
            page.insert(i);
        }
        ASSERT(!page.isSparse());
        ASSERT(13112 == page.numBytes());
// ```
      } break;
      case 17: {
        // --------------------------------------------------------------------
        // ACCURACY
        //
        // Concerns:
        // 1. For fixed seeds and inputs, the relative error of the estimate
        //    is within 4 standard errors (`4 * standardError()`), and the
        //    root-mean-square relative error over all seeds and
        //    cardinalities of a precision is within 1.25 standard errors.
        //
        // 2. Small cardinalities (much smaller than the number of registers)
        //    are estimated almost exactly, by dense and sparse sketches.
        //
        // 3. Inserting keys again does not change the sketch.
        //
        // 4. The sketch works with other key types and hashing algorithms
        //    (`bsl::string`, `bslh::SipHashAlgorithm`).
        //
        // 5. Large cardinalities (10^7) are estimated within the bound.
        //
        // 6. Sparse sketches estimate within 0.2% up to 10,000 keys.
        //
        // Plan:
        // 1. For each precision in [4, 16] (step 2), each seed, and
        //    cardinalities 100 to 100,000, insert distinct keys and check the
        //    relative error (with 6-bit and 8-bit registers, which must give
        //    the same estimate).  (C-1)
        //
        // 2. For cardinalities 0 to 40 and precision 14, check that the
        //    estimate rounds to the cardinality.  (C-2)
        //
        // 3. Insert every key a second time and compare with a copy.  (C-3)
        //
        // 4. Repeat C-1 for `HyperLogLog<bsl::string, 6, SipHashAlgorithm>`.
        //    (C-4)
        //
        // 5. Insert 10,000,000 distinct keys into a sketch of precision 14.
        //    (C-5)
        //
        // 6. Insert up to 10,000 keys into sparse sketches of precision 18.
        //    (C-6)
        //
        // Testing:
        //   CONCERN: The estimate is within the documented standard error.
        //   CONCERN: Duplicate insertions do not change the sketch.
        //   CONCERN: The sketch works with other key types and algorithms.
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "ACCURACY" << endl
                          << "========" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        static const int CARDINALITIES[] = { 100, 1000, 3000, 10000, 100000 };
        const int        NUM_CARDINALITIES = sizeof CARDINALITIES
                                           / sizeof *CARDINALITIES;

        double maxRatio = 0;  // worst `RMSE / sigma` over the precisions

        for (int p = 4; p <= 16; p += 2) {
            double sumSquares = 0;
            int    numRuns    = 0;
            double sigma      = 0;

            for (int si = 0; si < NUM_SEEDS; ++si) {
                for (int ci = 0; ci < NUM_CARDINALITIES; ++ci) {
                    const int N = CARDINALITIES[ci];

                    Obj  mX(p, SEEDS[si], &oa);  const Obj&  X = mX;
                    Obj8 mY(p, SEEDS[si], &oa);  const Obj8& Y = mY;
                    insertRange(&mX, si * 1000000, N);
                    insertRange(&mY, si * 1000000, N);

                    sigma = X.standardError();

                    const double EST = X.estimate();
                    const double ERR = (EST - N) / N;

                    if (veryVerbose) {
                        P_(p) P_(si) P_(N) P_(EST) P(ERR / sigma)
                    }
                    ASSERTV(p, si, N, EST, bsl::fabs(ERR) <= 4 * sigma);
                    ASSERTV(p, si, N, EST == Y.estimate());

                    sumSquares += ERR * ERR;
                    ++numRuns;

                    // Duplicates do not change the sketch.

                    if (N <= 10000) {
                        const Obj Z(X, &oa);
                        insertRange(&mX, si * 1000000, N);
                        ASSERTV(p, si, N, Z == X);
                    }
                }
            }
            const double RMSE = bsl::sqrt(sumSquares / numRuns);
            if (veryVerbose) {
                P_(p) P_(RMSE) P(sigma)
            }
            if (RMSE / sigma > maxRatio) {
                maxRatio = RMSE / sigma;
            }
            ASSERTV(p, RMSE, sigma, RMSE <= 1.25 * sigma);
        }
        if (verbose) {
            P(maxRatio)
        }

        if (verbose) cout << "\tSmall cardinalities." << endl;
        {
            for (int si = 0; si < NUM_SEEDS; ++si) {
                Obj mX(14, SEEDS[si], DENSE,  &oa);  const Obj& X = mX;
                Obj mS(14, SEEDS[si], SPARSE, &oa);  const Obj& S = mS;

                for (int n = 0; n <= 40; ++n) {
                    if (n) {
                        mX.insert(n * 7919);
                        mS.insert(n * 7919);
                    }
                    ASSERTV(si, n, X.estimate(),
                            bsl::fabs(X.estimate() - n) < 0.5);
                    ASSERTV(si, n, S.estimate(),
                            bsl::fabs(S.estimate() - n) < 0.5);
                }
            }
        }

        if (verbose) cout << "\tSparse sketches." << endl;
        {
            double maxError = 0;
            for (int si = 0; si < NUM_SEEDS; ++si) {
                Obj mS(18, SEEDS[si], SPARSE, &oa);  const Obj& S = mS;

                for (int n = 1; n <= 10000; ++n) {
                    mS.insert(si * 1000000 + n);
                    if (0 == n % 500) {
                        const double ERR = bsl::fabs(S.estimate() - n) / n;
                        if (ERR > maxError) {
                            maxError = ERR;
                        }
                        ASSERTV(si, n, S.estimate(), ERR < 0.002);
                    }
                }
                ASSERTV(si, S.isSparse());
            }
            if (verbose) {
                P(maxError)
            }
        }

        if (verbose) cout << "\tOther key types and algorithms." << endl;
        {
            typedef bdlsk::HyperLogLog<bsl::string,
                                       6,
                                       bslh::SipHashAlgorithm> SObj;

            for (int si = 0; si < NUM_SEEDS; ++si) {
                SObj mX(12, SEEDS[si], &oa);  const SObj& X = mX;

                bsl::string key(&scratch);
                for (int i = 0; i < 20000; ++i) {
                    key.assign("key");
                    key.append(1, static_cast<char>('a' + i % 26));
                    key.append(1, static_cast<char>('a' + i / 26 % 26));
                    key.append(1, static_cast<char>('a' + i / 676 % 26));
                    key.append(1, static_cast<char>('a' + i / 17576));
                    mX.insert(key);
                }
                const double ERR = (X.estimate() - 20000) / 20000;
                ASSERTV(si, ERR, bsl::fabs(ERR) <= 4 * X.standardError());
            }
        }

        if (verbose) cout << "\tLarge cardinality." << endl;
        {
            Obj mX(14, 1234, &oa);  const Obj& X = mX;
            insertRange(&mX, -5000000, 10000000);

            const double ERR = (X.estimate() - 1e7) / 1e7;
            if (veryVerbose) {
                P_(X.estimate()) P(ERR / X.standardError())
            }
            ASSERTV(ERR, bsl::fabs(ERR) <= 4 * X.standardError());
        }
      } break;
      case 16: {
        // --------------------------------------------------------------------
        // CLASS METHODS
        //
        // Concerns:
        // 1. `precisionForStandardError(e)` returns the smallest precision in
        //    `[4 .. 18]` whose standard error is at most `e`, or 18.
        //
        // 2. A sketch of that precision reports a `standardError()` at most
        //    `e` (unless the precision is 18).
        //
        // 3. Precondition violations are detected.
        //
        // Plan:
        // 1. Use a table of inputs and expected results.  (C-1,2)
        //
        // 2. Verify defensive checks with `bsls::AssertTestHandlerGuard`.
        //    (C-3)
        //
        // Testing:
        //   static int precisionForStandardError(double standardError);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "CLASS METHODS" << endl
                          << "=============" << endl;

        static const struct {
            int    d_line;
            double d_error;
            int    d_precision;
        } DATA[] = {
            { L_, 10.0,    4 },
            { L_, 0.26,    4 },
            { L_, 0.2599,  5 },
            { L_, 0.1,     7 },
            { L_, 0.065,   8 },
            { L_, 0.0325, 10 },
            { L_, 0.01,   14 },
            { L_, 0.0081, 15 },
            { L_, 0.0041, 16 },
            { L_, 0.0021, 18 },
            { L_, 0.002,  18 },
            { L_, 1e-9,   18 },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int    LINE = DATA[ti].d_line;
            const double E    = DATA[ti].d_error;
            const int    EXP  = DATA[ti].d_precision;

            const int P = Obj::precisionForStandardError(E);
            ASSERTV(LINE, P, EXP, EXP == P);
            ASSERTV(LINE, EXP == Obj8::precisionForStandardError(E));

            const Obj X(P, 0, SPARSE, &oa);
            ASSERTV(LINE, 18 == P || X.standardError() <= E);
            if (P > 4) {
                const Obj Y(P - 1, 0, SPARSE, &oa);
                ASSERTV(LINE, Y.standardError() > E);
            }
        }

        if (verbose) cout << "\tNegative testing." << endl;
        {
            bsls::AssertTestHandlerGuard hG;

            ASSERT_FAIL(Obj::precisionForStandardError(0));
            ASSERT_FAIL(Obj::precisionForStandardError(-0.1));
            ASSERT_PASS(Obj::precisionForStandardError(0.1));
        }
      } break;
      case 15: {
        // --------------------------------------------------------------------
        // CLEAR
        //
        // Concerns:
        // 1. `clear` empties the sketch (every register 0, estimate 0), and
        //    keeps the precision, seed, representation, and memory.
        //
        // 2. A cleared sketch equals a new sketch of the same representation
        //    (a converted sketch stays dense).
        //
        // 3. `clear` does not allocate.
        //
        // Plan:
        // 1. For each precision and representation, insert keys, clear the
        //    sketch, and verify its attributes, memory, and value, monitoring
        //    the allocator.  (C-1..3)
        //
        // Testing:
        //   void clear();
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "CLEAR" << endl
                          << "=====" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        for (int pi = 0; pi < NUM_PRECISIONS; ++pi) {
            const int P = PRECISIONS[pi];

            for (int rep = 0; rep < 2; ++rep) {
                for (int n = 0; n <= 2000; n += 1000) {
                    const Obj::Representation R =
                                       static_cast<Obj::Representation>(rep);

                    Obj mX(P, 5, R, &oa);  const Obj& X = mX;
                    insertRange(&mX, 0, n);

                    const bool SPARSE_BEFORE = X.isSparse();
                    const Obj  EMPTY(P,
                                     5,
                                     SPARSE_BEFORE ? SPARSE : DENSE,
                                     &oa);

                    bslma::TestAllocatorMonitor oam(&oa);
                    const bsl::size_t           BYTES = X.numBytes();

                    mX.clear();

                    ASSERTV(P, rep, n, oam.isTotalSame());
                    ASSERTV(P, rep, n, BYTES == X.numBytes());
                    ASSERTV(P, rep, n, P == X.precision());
                    ASSERTV(P, rep, n, 5 == X.seed());
                    ASSERTV(P, rep, n, SPARSE_BEFORE == X.isSparse());
                    ASSERTV(P, rep, n, allRegistersZero(X));
                    ASSERTV(P, rep, n, 0 == X.estimate());
                    ASSERTV(P, rep, n, EMPTY == X);

                    mX.insert(3);
                    ASSERTV(P, rep, n, isAboutOne(X.estimate()));
                }
            }
        }
      } break;
      case 14: {
        // --------------------------------------------------------------------
        // MERGE
        //
        // Concerns:
        // 1. Merging two sketches gives a sketch having the registers of one
        //    sketch into which the keys of both were inserted, for every
        //    combination of representations: dense into dense and sparse
        //    into dense (no allocation), dense into sparse (converts), and
        //    sparse into sparse (stays sparse if the union has at most
        //    `maxNumEntries()` entries, and is then equal to one sparse
        //    sketch of both streams; converts otherwise).
        //
        // 2. The merged-in sketch is unchanged.
        //
        // 3. Merging a sketch with itself (aliasing) changes nothing and does
        //    not allocate.
        //
        // 4. Merging into a sparse sketch is exception-neutral with the
        //    strong guarantee, and allocates from the object allocator only.
        //
        // 5. Merging sketches having different precisions or seeds is
        //    detected in appropriate build modes.
        //
        // Plan:
        // 1. For each precision and each pair of representations and sizes
        //    of two streams (overlapping), merge, inside
        //    `BSLMA_TESTALLOCATOR_EXCEPTION_TEST_*`, and compare with sketches
        //    that saw both streams.  (C-1,2,4)
        //
        // 2. Merge each sketch with itself, monitoring the allocator.  (C-3)
        //
        // 3. Verify defensive checks with `bsls::AssertTestHandlerGuard`.
        //    (C-5)
        //
        // Testing:
        //   void merge(const HyperLogLog& other);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "MERGE" << endl
                          << "=====" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other",  veryVeryVeryVerbose);

        static const int SIZES[] = { 0, 1, 3, 30, 300, 3000 };
        const int        NUM_SIZES = sizeof SIZES / sizeof *SIZES;

        for (int pi = 0; pi < NUM_PRECISIONS; ++pi) {
            const int P = PRECISIONS[pi];

            for (int ai = 0; ai < NUM_SIZES; ++ai) {
                for (int bi = 0; bi < NUM_SIZES; ++bi) {
                    const int NA = SIZES[ai];
                    const int NB = SIZES[bi];

                    // Stream A is `[0 .. NA - 1]`, stream B is
                    // `[NA / 2 .. NA / 2 + NB - 1]`.

                    Obj mED(P, 9, DENSE, &oa);  const Obj& ED = mED;
                    insertRange(&mED, 0, NA);
                    insertRange(&mED, NA / 2, NB);

                    Obj mES(P, 9, SPARSE, &oa);  const Obj& ES = mES;
                    insertRange(&mES, 0, NA);
                    insertRange(&mES, NA / 2, NB);

                    for (int cfg = 0; cfg < 4; ++cfg) {
                        const Obj::Representation RA = cfg & 1 ? SPARSE
                                                               : DENSE;
                        const Obj::Representation RB = cfg & 2 ? SPARSE
                                                               : DENSE;

                        Obj mA(P, 9, RA, &oa);  const Obj& A = mA;
                        Obj mB(P, 9, RB, &za);  const Obj& B = mB;
                        insertRange(&mA, 0, NA);
                        insertRange(&mB, NA / 2, NB);

                        const Obj AA(A, &oa);
                        const Obj BB(B, &za);

                        bslma::TestAllocatorMonitor zam(&za);

                        BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                            ASSERTV(P, NA, NB, cfg, AA == A);

                            mA.merge(B);
                        } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                        ASSERTV(P, NA, NB, cfg, BB == B);
                        ASSERTV(P, NA, NB, cfg, zam.isTotalSame());
                        ASSERTV(P, NA, NB, cfg, sameRegisters(ED, A));

                        if (!AA.isSparse()) {
                            ASSERTV(P, NA, NB, cfg, ED == A);
                        }
                        else if (!B.isSparse()) {
                            ASSERTV(P, NA, NB, cfg, !A.isSparse());
                            ASSERTV(P, NA, NB, cfg, ED == A);
                        }
                        else if (A.isSparse()) {
                            ASSERTV(P, NA, NB, cfg, ES == A);
                        }
                        else {
                            ASSERTV(P, NA, NB, cfg, !ES.isSparse());
                            ASSERTV(P, NA, NB, cfg, ED == A);
                        }

                        // Aliasing.

                        const Obj CC(A, &oa);

                        bslma::TestAllocatorMonitor oam(&oa);
                        mA.merge(A);
                        ASSERTV(P, NA, NB, cfg, CC == A);
                        ASSERTV(P, NA, NB, cfg, oam.isTotalSame());
                    }
                }
            }
        }

        if (verbose) cout << "\tNo allocation into dense sketches." << endl;
        {
            Obj mX(10, 1, DENSE,  &oa);
            Obj mS(10, 1, SPARSE, &za);
            Obj mD(10, 1, DENSE,  &za);
            insertRange(&mS, 0, 50);
            insertRange(&mD, 100, 50);

            bslma::TestAllocatorMonitor oam(&oa);
            mX.merge(mS);
            mX.merge(mD);
            ASSERT(oam.isTotalSame());
        }

        if (verbose) cout << "\tNegative testing." << endl;
        {
            bsls::AssertTestHandlerGuard hG;

            Obj mX(10, 1, &oa);

            const Obj SAME(10, 1, SPARSE, &oa);
            const Obj P2(11, 1, &oa);
            const Obj S2(10, 2, &oa);

            ASSERT_PASS(mX.merge(SAME));
            ASSERT_FAIL(mX.merge(P2));
            ASSERT_FAIL(mX.merge(S2));
        }
      } break;
      case 13: {
        // --------------------------------------------------------------------
        // SPARSE REPRESENTATION
        //
        // Concerns:
        // 1. `HyperLogLog_Imp::sparseEntry` holds the first 25 bits of the
        //    hash value and the rank of the remaining 39 bits (40 if they are
        //    all 0), and `denseIndexOfEntry` and `denseRankOfEntry` give the
        //    register index and rank of the hash value in a dense sketch, for
        //    every precision.
        //
        // 2. A sparse sketch keeps one entry per index with the maximum rank
        //    (`insertEntry`), and `insert` returns `true` exactly when an
        //    entry is added or raised.
        //
        // 3. A sparse sketch converts to the dense representation
        //    (`convertToDense`) exactly when it would have more than
        //    `maxNumEntries()`, i.e., the number of bytes of a dense sketch
        //    divided by 4, entries; it never uses more memory than a dense
        //    sketch; and the converted sketch equals a dense sketch into which
        //    the same keys were inserted (`foldEntries`), for every register
        //    width.
        //
        // 4. Before conversion, `registerValue` returns the registers of the
        //    dense sketch, and `estimate` is the estimate of a sketch of
        //    precision 25.
        //
        // 5. Insertion into a sparse sketch, including the conversion, is
        //    exception-neutral with the strong guarantee, and allocates only
        //    from the object allocator.
        //
        // Plan:
        // 1. For random hash values (and edge cases) and every precision,
        //    compare the `HyperLogLog_Imp` functions with `denseIndex` and
        //    `denseRank`.  (C-1)
        //
        // 2. Using the identity hash, insert random hash values into a sparse
        //    and a dense sketch, comparing with a `bsl::set` model of the
        //    entries, for 6-, 7-, and 8-bit registers.  (C-2..4)
        //
        // 3. Insert keys into sparse sketches inside
        //    `BSLMA_TESTALLOCATOR_EXCEPTION_TEST_*`, through the growths of
        //    the entries and the conversion.  (C-5)
        //
        // Testing:
        //   size_t HyperLogLog_Imp::denseIndexOfEntry(uint32_t entry, int p);
        //   int HyperLogLog_Imp::denseRankOfEntry(uint32_t entry, int p);
        //   uint32_t HyperLogLog_Imp::sparseEntry(uint64_t hash);
        //   static void foldEntries(RegisterArray *, const EntryArray&, int);
        //   void convertToDense();
        //   bool insertEntry(uint32_t entry);
        //   size_t maxNumEntries() const;
        //   CONCERN: A converted sparse sketch equals a dense one.
        //   CONCERN: A sparse sketch never uses more memory than a dense one.
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "SPARSE REPRESENTATION" << endl
                          << "=====================" << endl;

        if (verbose) cout << "\tSparse entries." << endl;
        {
            Uint64 state = 77;
            for (int i = 0; i < 20000; ++i) {
                Uint64 hash = nextRandom(&state);
                switch (i % 8) {
                  case 0: hash >>= i % 64;                             break;
                  case 1: hash &= ~((Uint64(1) << (i % 64)) - 1);      break;
                  case 2: hash &= 0xffffff8000000000ULL;               break;
                  case 3: hash = 0;                                    break;
                  default:                                             break;
                }

                const Uint32 ENTRY = Imp::sparseEntry(hash);
                ASSERTV(i, (hash >> 39) == (ENTRY >> 6));
                ASSERTV(i, Imp::denseRank(hash, 25) == (int)(ENTRY & 63));
                ASSERTV(i, 1 <= (ENTRY & 63) && (ENTRY & 63) <= 40);
                ASSERTV(i, 0 != (hash << 25) || 40 == (ENTRY & 63));

                for (int p = 4; p <= 18; ++p) {
                    ASSERTV(i, p, Imp::denseIndex(hash, p)
                                          == Imp::denseIndexOfEntry(ENTRY, p));
                    ASSERTV(i, p, Imp::denseRank(hash, p)
                                           == Imp::denseRankOfEntry(ENTRY, p));
                }
            }
        }

        if (verbose) cout << "\tConversion, for every register width."
                          << endl;
        {
            testSparse<6>();
            testSparse<7>();
            testSparse<8>();
        }

        if (verbose) cout << "\tException safety." << endl;
        {
            bslma::TestAllocator oa("object", veryVeryVeryVerbose);

            for (int pi = 0; pi < 3; ++pi) {
                const int P = PRECISIONS[pi];

                Obj mX(P, 3, SPARSE, &oa);  const Obj& X = mX;
                Obj mD(P, 3, DENSE,  &oa);  const Obj& D = mD;

                for (int k = 0; k < 200; ++k) {
                    const Obj XX(X, &oa);

                    bool result = false;
                    BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                        ASSERTV(P, k, XX == X);

                        result = mX.insert(k);
                    } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                    if (XX.isSparse()) {
                        ASSERTV(P, k, result);
                        ASSERTV(P, k, XX != X);
                    }
                    mD.insert(k);
                    ASSERTV(P, k, sameRegisters(D, X));
                }
                ASSERTV(P, !X.isSparse());
                ASSERTV(P, D == X);
            }
        }
      } break;
      case 12: {
        // --------------------------------------------------------------------
        // MOVE-ASSIGNMENT OPERATOR
        //
        // Concerns:
        // 1. The assigned-to object gets the value of the source, and keeps
        //    its allocator.
        //
        // 2. If the allocators are the same, no memory is allocated, and the
        //    source is left an empty, sparse sketch having the same precision
        //    and seed, and no memory.
        //
        // 3. If the allocators differ, the source is unchanged, and the
        //    operation is exception-neutral with the strong guarantee.
        //
        // 4. Self-assignment is a no-op.
        //
        // 5. The operator returns a reference to `*this`.
        //
        // Plan:
        // 1. For all pairs of values from `makeValues`, move-assign with the
        //    same and with different allocators, and verify.  (C-1..3,5)
        //
        // 2. Move-assign an object to itself.  (C-4)
        //
        // Testing:
        //   HyperLogLog& operator=(MovableRef<HyperLogLog> rhs);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "MOVE-ASSIGNMENT OPERATOR" << endl
                          << "========================" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other",  veryVeryVeryVerbose);

        bsl::vector<Obj> values(&scratch);
        makeValues(&values, &scratch);

        for (bsl::size_t ti = 0; ti < values.size(); ++ti) {
            for (bsl::size_t tj = 0; tj < values.size(); ++tj) {
                const Obj& Z = values[tj];

                // Same allocator.
                {
                    Obj       mX(values[ti], &oa);  const Obj& X = mX;
                    Obj       mS(Z, &oa);           const Obj& S = mS;
                    const Obj EMPTY(Z.precision(), Z.seed(), SPARSE, &oa);

                    bslma::TestAllocatorMonitor oam(&oa);

                    Obj *mR = &(mX = MoveUtil::move(mS));
                    ASSERTV(ti, tj, mR == &mX);
                    ASSERTV(ti, tj, Z == X);
                    ASSERTV(ti, tj, &oa == X.get_allocator());
                    ASSERTV(ti, tj, oam.isTotalSame());
                    ASSERTV(ti, tj, EMPTY == S);
                    ASSERTV(ti, tj, 0 == S.numBytes());
                }

                // Different allocators.
                {
                    Obj       mX(values[ti], &oa);  const Obj& X = mX;
                    const Obj XX(X, &oa);
                    Obj       mS(Z, &za);           const Obj& S = mS;

                    bslma::TestAllocatorMonitor zam(&za);

                    BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                        ASSERTV(ti, tj, XX == X);

                        Obj *mR = &(mX = MoveUtil::move(mS));
                        ASSERTV(ti, tj, mR == &mX);
                    } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                    ASSERTV(ti, tj, Z == X);
                    ASSERTV(ti, tj, Z == S);
                    ASSERTV(ti, tj, &oa == X.get_allocator());
                    ASSERTV(ti, tj, zam.isTotalSame());
                }
            }
        }

        if (verbose) cout << "\tSelf-assignment." << endl;
        {
            for (bsl::size_t ti = 0; ti < values.size(); ++ti) {
                Obj       mX(values[ti], &oa);  const Obj& X = mX;
                const Obj XX(X, &oa);

                bslma::TestAllocatorMonitor oam(&oa);

                Obj *mR = &(mX = MoveUtil::move(mX));
                ASSERTV(ti, mR == &mX);
                ASSERTV(ti, XX == X);
                ASSERTV(ti, oam.isTotalSame());
            }
        }
      } break;
      case 11: {
        // --------------------------------------------------------------------
        // MOVE CONSTRUCTORS
        //
        // Concerns:
        // 1. The new object has the value of the source.
        //
        // 2. The move constructor without an allocator uses the source's
        //    allocator, allocates nothing, and leaves the source an empty,
        //    sparse sketch having the same precision and seed, and no memory.
        //
        // 3. The extended move constructor with the same allocator behaves as
        //    in C-2; with a different allocator, the source is unchanged, the
        //    new object allocates from its own allocator only, and the
        //    operation is exception-neutral.
        //
        // 4. The moved-from object is usable.
        //
        // Plan:
        // 1. For each value from `makeValues`, move-construct in each
        //    configuration and verify value, allocators, and memory.
        //    (C-1..3)
        //
        // 2. Insert into, merge into, assign to, and compare the moved-from
        //    object.  (C-4)
        //
        // Testing:
        //   HyperLogLog(MovableRef<HyperLogLog> original);
        //   HyperLogLog(MovableRef<HyperLogLog> original, const A& a);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "MOVE CONSTRUCTORS" << endl
                          << "=================" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other",  veryVeryVeryVerbose);

        bsl::vector<Obj> values(&scratch);
        makeValues(&values, &scratch);

        for (bsl::size_t ti = 0; ti < values.size(); ++ti) {
            for (char cfg = 'a'; cfg <= 'c'; ++cfg) {
                Obj       mS(values[ti], &oa);  const Obj& S = mS;
                const Obj SS(S, &za);
                const Obj EMPTY(S.precision(), S.seed(), SPARSE, &za);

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
                        ASSERTV(ti, SS == S);
                        objPtr = new (za) Obj(MoveUtil::move(mS), &za);
                    } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
                  } break;
                }
                const Obj& X = *objPtr;

                ASSERTV(ti, cfg, SS == X);
                if ('c' == cfg) {
                    ASSERTV(ti, cfg, &za == X.get_allocator());
                    ASSERTV(ti, cfg, SS == S);
                    ASSERTV(ti, cfg, oam.isTotalSame());
                }
                else {
                    ASSERTV(ti, cfg, &oa == X.get_allocator());
                    ASSERTV(ti, cfg, oam.isTotalSame());
                    ASSERTV(ti, cfg, EMPTY == S);
                    ASSERTV(ti, cfg, 0 == S.numBytes());
                    ASSERTV(ti, cfg, &oa == S.get_allocator());

                    // The moved-from object is usable.

                    mS.insert(4);
                    ASSERTV(ti, cfg, S.isSparse());
                    ASSERTV(ti, cfg, isAboutOne(S.estimate()));
                    mS.merge(X);

                    Obj mE(X, &za);
                    mE.insert(4);
                    ASSERTV(ti, cfg, sameRegisters(mE, S));
                    mS = SS;
                    ASSERTV(ti, cfg, SS == S);
                }

                za.deleteObject(objPtr);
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
        //    for dense and sparse sketches and every register width, whatever
        //    the initial value of the target.
        //
        // 4. Streaming in from an invalid, empty, or truncated stream, or
        //    with an unsupported version, invalidates the stream and leaves
        //    the target unchanged; streaming out with an unsupported version
        //    invalidates the stream.
        //
        // 5. Corrupted data (a precision outside `[4 .. 18]`, an unknown
        //    representation, a register value above `65 - precision`, more
        //    than `2^25` entries, entries out of order or having the same
        //    index, an index of 25 bits or more, a rank outside `[1 .. 40]`)
        //    invalidate the stream and leave the target unchanged; a sparse
        //    representation having too many entries for the target is
        //    converted to the dense representation.
        //
        // 6. The memory allocated by `bdexStreamIn` is bounded by the size of
        //    the data present, even if the number of entries is huge.
        //
        // 7. The wire format is as documented, and does not depend on the
        //    register width.
        //
        // 8. `bdexStreamIn` is exception neutral and provides the strong
        //    guarantee, and all memory comes from the object allocator.
        //
        // Plan:
        // 1. Call `maxSupportedBdexVersion` with several selectors.  (C-1)
        //
        // 2. For every pair of values made by `makeValues` (for 6- and 8-bit
        //    registers), stream the first out (through a `const` reference)
        //    and into a copy of the second, inside the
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
        // 4. Write representations by hand (with `putSketch`), verify that a
        //    control representation is accepted, and that each corruption is
        //    rejected.  For a huge number of entries followed by 300 entries,
        //    verify that the stream is invalidated and that the maximum
        //    memory in use is less than 8 KiB.  (C-5,6)
        //
        // 5. Stream sketches out with a `bslx::ByteOutStream` and compare the
        //    bytes with the documented format, built by hand; stream a 6-bit
        //    sketch into an 8-bit one and back.  (C-7)
        //
        // Testing:
        //   static int maxSupportedBdexVersion(int versionSelector);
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
            ASSERT(1 == Obj8::maxSupportedBdexVersion(0));
            ASSERT(1 == Obj8::maxSupportedBdexVersion(k_VERSION_SELECTOR));
        }

        bsl::vector<Obj>  values(&sa);
        bsl::vector<Obj8> values8(&sa);
        makeValues(&values,  &sa);
        makeValues(&values8, &sa);

        if (verbose) cout << "\tTesting round trips." << endl;
        {
            testBdexRoundTrips(values,  "6-bit");
            testBdexRoundTrips(values8, "8-bit");
        }

        if (verbose) cout << "\tTesting invalid streams." << endl;
        {
            testBdexInvalidStreams(values,  "6-bit");
            testBdexInvalidStreams(values8, "8-bit");
        }

        if (verbose) cout << "\tTesting corrupted data." << endl;
        {
            const Uint64 SEED = 0x0102030405060708ULL;

            // Dense: 16 registers of precision 4 (maximum value 61).

            const struct {
                int  d_line;       // source line number
                int  d_precision;  // precision
                int  d_rep;        // representation
                int  d_last;       // value of the last register
                int  d_size;       // number of registers, if not `2^p`
                bool d_valid;      // `true` if the data are valid
            } DDATA[] = {
                { L_,  4, 0, 61,  0, true  },
                { L_,  4, 0,  0,  0, true  },
                { L_,  4, 0, 62,  0, false },
                { L_,  4, 0, 255, 0, false },
                { L_,  3, 0,  1,  8, false },
                { L_, 19, 0,  1, 16, false },
                { L_, -1, 0,  1, 16, false },
                { L_,  4, 2,  1,  0, false },
                { L_,  4, -1, 1,  0, false },
                { L_,  4, 0,  1, 15, false },  // too few registers
                { L_,  5, 0, 60,  0, true  },
                { L_,  5, 0, 61,  0, false },
                { L_, 18, 0, 47,  0, true  },
                { L_, 18, 0, 48,  0, false },
            };
            const int NUM_DDATA = sizeof DDATA / sizeof *DDATA;

            for (int ti = 0; ti < NUM_DDATA; ++ti) {
                const int  LINE  = DDATA[ti].d_line;
                const int  PREC  = DDATA[ti].d_precision;
                const int  REP   = DDATA[ti].d_rep;
                const bool VALID = DDATA[ti].d_valid;

                bsl::size_t size = DDATA[ti].d_size;
                if (0 == size) {
                    size = bsl::size_t(1) << PREC;
                }
                bsl::vector<unsigned char> r(size, 0, &sa);
                r[0]     = 1;
                r.back() = static_cast<unsigned char>(DDATA[ti].d_last);

                bslx::TestOutStream out(k_VERSION_SELECTOR, &sa);
                putSketch(&out,
                          PREC,
                          REP,
                          SEED,
                          r,
                          0,
                          bsl::vector<unsigned int>(&sa));

                Obj mX(6, 7, SPARSE, &oa);  const Obj& X = mX;
                mX.insert(1);

                ASSERTV(LINE, VALID == streamsIn(&mX,
                                                 out.data(),
                                                 out.length()));
                if (VALID) {
                    ASSERTV(LINE, PREC == X.precision());
                    ASSERTV(LINE, SEED == X.seed());
                    ASSERTV(LINE, !X.isSparse());
                    ASSERTV(LINE, 1    == X.registerValue(0));
                    ASSERTV(LINE, DDATA[ti].d_last ==
                                         X.registerValue(size - 1));
                }
            }

            // Sparse, precision 4: at most 4 entries for 6-bit registers.

            const unsigned int E1 = (5u << 6) | 1;    // index 5,    rank 1
            const unsigned int E2 = (9u << 6) | 40;   // index 9,    rank 40
            const unsigned int MX = ((1u << 25) - 1) << 6 | 3;

            const struct {
                int          d_line;   // source line number
                unsigned int d_count;  // number of entries in the header
                unsigned int d_e0;     // first entry
                unsigned int d_e1;     // second entry
                bool         d_valid;  // `true` if the data are valid
            } SDATA[] = {
                { L_, 2, E1,       E2,               true  },
                { L_, 2, E1,       MX,               true  },
                { L_, 2, E2,       E1,               false },  // order
                { L_, 2, E1,       E1,               false },  // same entry
                { L_, 2, E1,       (5u << 6) | 2,    false },  // same index
                { L_, 2, E1,       (9u << 6),        false },  // rank 0
                { L_, 2, E1,       (9u << 6) | 41,   false },  // rank 41
                { L_, 2, E1,       (9u << 6) | 63,   false },  // rank 63
                { L_, 2, E1,       (1u << 31) | 1,   false },  // index 2^25
                { L_, 3, E1,       E2,               false },  // truncated
            };
            const int NUM_SDATA = sizeof SDATA / sizeof *SDATA;

            for (int ti = 0; ti < NUM_SDATA; ++ti) {
                const int  LINE  = SDATA[ti].d_line;
                const bool VALID = SDATA[ti].d_valid;

                bsl::vector<unsigned int> e(&sa);
                e.push_back(SDATA[ti].d_e0);
                e.push_back(SDATA[ti].d_e1);

                bslx::TestOutStream out(k_VERSION_SELECTOR, &sa);
                putSketch(&out,
                          4,
                          1,
                          SEED,
                          bsl::vector<unsigned char>(&sa),
                          SDATA[ti].d_count,
                          e);

                Obj mX(6, 7, DENSE, &oa);  const Obj& X = mX;
                mX.insert(1);

                ASSERTV(LINE, VALID == streamsIn(&mX,
                                                 out.data(),
                                                 out.length()));
                if (VALID) {
                    ASSERTV(LINE, 4    == X.precision());
                    ASSERTV(LINE, SEED == X.seed());
                    ASSERTV(LINE, X.isSparse());
                    ASSERTV(LINE, 8 == X.numBytes());
                    for (int i = 0; i < 2; ++i) {
                        const unsigned int E = 0 == i ? SDATA[ti].d_e0
                                                      : SDATA[ti].d_e1;
                        ASSERTV(LINE, i, Imp::denseRankOfEntry(E, 4)
                                <= X.registerValue(
                                           Imp::denseIndexOfEntry(E, 4)));
                    }
                    ASSERTV(LINE, 19 == X.registerValue(0));
                }
            }

            // Too many entries for the target: converted.

            {
                bsl::vector<unsigned int> e(&sa);
                for (unsigned int i = 0; i < 5; ++i) {
                    e.push_back((i * 1000u) << 6 | (1 + i));
                }

                bslx::TestOutStream out(k_VERSION_SELECTOR, &sa);
                putSketch(&out,
                          4,
                          1,
                          SEED,
                          bsl::vector<unsigned char>(&sa),
                          5,
                          e);

                Obj  mX(6, 7, SPARSE, &oa);
                Obj8 mY(6, 7, Obj8::e_SPARSE, &oa);
                ASSERT(streamsIn(&mX, out.data(), out.length()));
                ASSERT(streamsIn(&mY, out.data(), out.length()));
                ASSERT(!mX.isSparse());
                ASSERT(!mY.isSparse());

                Obj mE(4, SEED, SPARSE, &oa);
                for (unsigned int i = 0; i < 4; ++i) {
                    bslx::TestOutStream       o(k_VERSION_SELECTOR, &sa);
                    bsl::vector<unsigned int> one(1, e[i], &sa);
                    putSketch(&o,
                              4,
                              1,
                              SEED,
                              bsl::vector<unsigned char>(&sa),
                              1,
                              one);
                    Obj mO(4, SEED, SPARSE, &oa);
                    ASSERT(streamsIn(&mO, o.data(), o.length()));
                    mE.merge(mO);
                }
                ASSERT(mE.isSparse());
                for (bsl::size_t i = 0; i < 16; ++i) {
                    const int EXP = i == Imp::denseIndexOfEntry(e[4], 4)
                                    ? bsl::max(mE.registerValue(i),
                                               Imp::denseRankOfEntry(e[4], 4))
                                    : mE.registerValue(i);
                    ASSERTV(i, EXP == mX.registerValue(i));
                    ASSERTV(i, EXP == mY.registerValue(i));
                }
            }

            // A huge number of entries: the memory allocated is bounded by
            // the data present.

            {
                bsl::vector<unsigned int> e(&sa);
                for (unsigned int i = 0; i < 300; ++i) {
                    e.push_back(i << 6 | 1);
                }

                for (int ci = 0; ci < 2; ++ci) {
                    const unsigned int COUNT = 0 == ci ? 1u << 25
                                                       : (1u << 25) + 1;

                    bslx::TestOutStream out(k_VERSION_SELECTOR, &sa);
                    putSketch(&out,
                              18,
                              1,
                              SEED,
                              bsl::vector<unsigned char>(&sa),
                              COUNT,
                              e);

                    bslma::TestAllocator ha("huge", veryVeryVeryVerbose);
                    Obj                  mX(4, 0, SPARSE, &ha);
                    ASSERTV(ci, !streamsIn(&mX, out.data(), out.length()));
                    ASSERTV(ci, ha.numBytesMax(),
                            ha.numBytesMax() < 8 * 1024);
                }
            }
        }

        if (verbose) cout << "\tTesting the wire format." << endl;
        {
            const Uint64 SEED = 0x0102030405060708ULL;

            for (int rep = 0; rep < 2; ++rep) {
                bslx::ByteOutStream out(k_VERSION_SELECTOR, &sa);
                bslx::ByteOutStream out8(k_VERSION_SELECTOR, &sa);

                const IObj::Representation  R  =
                                       static_cast<IObj::Representation>(rep);
                const IObj8::Representation R8 =
                                      static_cast<IObj8::Representation>(rep);

                IObj         mX(4, SEED, R, &sa);
                IObj8        mX8(4, SEED, R8, &sa);
                const IObj&  X  = mX;
                const IObj8& X8 = mX8;

                const Uint64 H1 = hashFor(3, 2, 4);
                const Uint64 H2 = hashFor(15, 61, 4);
                mX.insert(H1);
                mX.insert(H2);
                mX8.insert(H1);
                mX8.insert(H2);

                ASSERT(&out  == &X.bdexStreamOut(out, 1));
                ASSERT(&out8 == &X8.bdexStreamOut(out8, 1));
                ASSERTV(rep, out);

                // Build the expected bytes: big-endian integers.

                bsl::vector<unsigned char> expected(&sa);
                const unsigned char        P_BYTES[] = { 0, 0, 0, 4 };
                expected.insert(expected.end(), P_BYTES, P_BYTES + 4);
                expected.push_back(static_cast<unsigned char>(rep));
                for (int i = 7; i >= 0; --i) {
                    expected.push_back(
                                 static_cast<unsigned char>(SEED >> (8 * i)));
                }
                if (0 == rep) {
                    for (int i = 0; i < 16; ++i) {
                        expected.push_back(3 == i ? 2 : 15 == i ? 61 : 0);
                    }
                }
                else {
                    const unsigned char N_BYTES[] = { 0, 0, 0, 2 };
                    expected.insert(expected.end(), N_BYTES, N_BYTES + 4);
                    const Uint32 ENTRIES[] = { Imp::sparseEntry(H1),
                                               Imp::sparseEntry(H2) };
                    for (int j = 0; j < 2; ++j) {
                        for (int i = 3; i >= 0; --i) {
                            expected.push_back(static_cast<unsigned char>(
                                                    ENTRIES[j] >> (8 * i)));
                        }
                    }
                }

                ASSERTV(rep, out.length(), expected.size(),
                        expected.size() == out.length());
                ASSERTV(rep, expected.size() == out.length()
                          && 0 == bsl::memcmp(expected.data(),
                                              out.data(),
                                              expected.size()));
                ASSERTV(rep, out.length() == out8.length()
                          && 0 == bsl::memcmp(out8.data(),
                                              out.data(),
                                              out.length()));

                // And back, into each register width.

                bslx::ByteInStream in(out.data(), out.length());
                IObj8              mY(10, 0, &oa);
                mY.bdexStreamIn(in, 1);
                ASSERT(in);
                ASSERT(in.isEmpty());
                ASSERT(X8 == mY);
                ASSERT(sameRegisters(X, mY));
            }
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
        // 2. No memory is allocated when both objects are dense and have the
        //    same precision; otherwise memory comes from the object allocator
        //    only.
        //
        // 3. The operation is exception-neutral with the strong guarantee.
        //
        // 4. Self-assignment is a no-op.
        //
        // 5. The operator returns a reference to `*this`.
        //
        // Plan:
        // 1. For all pairs of values from `makeValues`, assign and verify the
        //    value, the allocators, and memory use, inside
        //    `BSLMA_TESTALLOCATOR_EXCEPTION_TEST_*`.  (C-1..3,5)
        //
        // 2. Assign each value to itself.  (C-4)
        //
        // Testing:
        //   HyperLogLog& operator=(const HyperLogLog& rhs);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "COPY-ASSIGNMENT OPERATOR" << endl
                          << "========================" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other",  veryVeryVeryVerbose);

        bsl::vector<Obj> values(&scratch);
        makeValues(&values, &scratch);

        for (bsl::size_t ti = 0; ti < values.size(); ++ti) {
            for (bsl::size_t tj = 0; tj < values.size(); ++tj) {
                const Obj Z(values[tj], &za);
                const Obj ZZ(Z, &za);

                Obj       mX(values[ti], &oa);  const Obj& X = mX;
                const Obj XX(X, &za);

                const bool NO_ALLOC = !X.isSparse() && !Z.isSparse()
                                   && X.precision() == Z.precision();

                bslma::TestAllocatorMonitor oam(&oa), zam(&za);

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    ASSERTV(ti, tj, XX == X);

                    Obj *mR = &(mX = Z);
                    ASSERTV(ti, tj, mR == &mX);
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                ASSERTV(ti, tj, ZZ == X);
                ASSERTV(ti, tj, ZZ == Z);
                ASSERTV(ti, tj, &oa == X.get_allocator());
                ASSERTV(ti, tj, &za == Z.get_allocator());
                ASSERTV(ti, tj, zam.isTotalSame());
                if (NO_ALLOC) {
                    ASSERTV(ti, tj, oam.isTotalSame());
                }
            }
        }

        if (verbose) cout << "\tSelf-assignment." << endl;
        {
            for (bsl::size_t ti = 0; ti < values.size(); ++ti) {
                Obj       mX(values[ti], &oa);  const Obj& X = mX;
                const Obj XX(X, &oa);

                bslma::TestAllocatorMonitor oam(&oa);

                Obj *mR = &(mX = X);
                ASSERTV(ti, mR == &mX);
                ASSERTV(ti, XX == X);
                ASSERTV(ti, oam.isTotalSame());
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
        // 1. For all pairs of values from `makeValues`, swap with the member
        //    and the free function, and verify.  (C-1..3)
        //
        // 2. Verify defensive checks with `bsls::AssertTestHandlerGuard`.
        //    (C-4)
        //
        // Testing:
        //   void swap(HyperLogLog& other);
        //   void swap(HyperLogLog& a, HyperLogLog& b);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "SWAP MEMBER AND FREE FUNCTIONS" << endl
                          << "==============================" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other",  veryVeryVeryVerbose);

        bsl::vector<Obj> values(&scratch);
        makeValues(&values, &scratch);

        for (bsl::size_t ti = 0; ti < values.size(); ++ti) {
            for (bsl::size_t tj = 0; tj < values.size(); ++tj) {
                Obj       mX(values[ti], &oa);  const Obj& X = mX;
                Obj       mY(values[tj], &oa);  const Obj& Y = mY;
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

                Obj       mZ(values[tj], &za);  const Obj& Z = mZ;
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

            Obj mA(10, &oa);
            Obj mB(10, &oa);
            Obj mZ(10, &za);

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
        //    source is an empty sparse sketch.
        //
        // 3. The constructor is exception-neutral.
        //
        // Plan:
        // 1. For each value from `makeValues`, copy-construct in each
        //    allocator configuration inside
        //    `BSLMA_TESTALLOCATOR_EXCEPTION_TEST_*`, and verify.  (C-1..3)
        //
        // Testing:
        //   HyperLogLog(const HyperLogLog& original, const A& a = {});
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "COPY CONSTRUCTOR" << endl
                          << "================" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("source", veryVeryVeryVerbose);

        bsl::vector<Obj> values(&scratch);
        makeValues(&values, &scratch);

        for (bsl::size_t ti = 0; ti < values.size(); ++ti) {
            const Obj Z(values[ti], &za);
            const Obj ZZ(Z, &za);

            for (char cfg = 'a'; cfg <= 'b'; ++cfg) {
                bslma::TestAllocator         da("default",
                                                veryVeryVeryVerbose);
                bslma::DefaultAllocatorGuard dag(&da);

                bslma::TestAllocator& xa = 'a' == cfg ? da : oa;

                bslma::TestAllocatorMonitor zam(&za);

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(xa) {
                    Obj       *objPtr = 'a' == cfg ? new (xa) Obj(Z)
                                                   : new (xa) Obj(Z, &oa);
                    const Obj& X      = *objPtr;

                    ASSERTV(ti, cfg, ZZ == X);
                    ASSERTV(ti, cfg, ZZ == Z);
                    ASSERTV(ti, cfg, &xa == X.get_allocator());
                    ASSERTV(ti, cfg, 0 == Z.numBytes()
                                   ? 1 == xa.numBlocksInUse()
                                   : 2 == xa.numBlocksInUse());

                    xa.deleteObject(objPtr);
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                ASSERTV(ti, cfg, 0 == xa.numBlocksInUse());
                ASSERTV(ti, cfg, zam.isTotalSame());
            }
        }
      } break;
      case 6: {
        // --------------------------------------------------------------------
        // EQUALITY-COMPARISON OPERATORS
        //
        // Concerns:
        // 1. Two objects compare equal if and only if their precision, seed,
        //    representation, and registers (dense) or entries (sparse) are
        //    equal.
        //
        // 2. A sparse sketch never equals a dense one, even if they have the
        //    same registers.
        //
        // 3. The allocator and the register width are not salient.
        //
        // 4. Comparison is symmetric and reflexive, and `!=` is the inverse
        //    of `==`.
        //
        // 5. The operators do not allocate, and take `const` arguments.
        //
        // Plan:
        // 1. Compare all pairs of values from `makeValues`, the second of
        //    each pair having another allocator, monitoring the allocators.
        //    (C-1,3..5)
        //
        // 2. Compare sparse and dense sketches having the same registers,
        //    and sketches differing in a single register or entry (using the
        //    identity hash), or the seed only.  (C-1,2)
        //
        // Testing:
        //   bool operator==(const HyperLogLog&, const HyperLogLog&);
        //   bool operator!=(const HyperLogLog&, const HyperLogLog&);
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

        bsl::vector<Obj> values(&oa);
        makeValues(&values, &oa);

        bsl::vector<Obj> others(&za);
        for (bsl::size_t i = 0; i < values.size(); ++i) {
            others.push_back(Obj(values[i], &za));
        }

        {
            bslma::TestAllocatorMonitor oam(&oa), zam(&za);

            for (bsl::size_t i = 0; i < values.size(); ++i) {
                const Obj& X = values[i];
                ASSERTV(i, X == X);
                ASSERTV(i, !(X != X));

                for (bsl::size_t j = 0; j < values.size(); ++j) {
                    const Obj&  Y   = others[j];
                    const bool  EXP = i == j;

                    ASSERTV(i, j, EXP == (X == Y));
                    ASSERTV(i, j, EXP == (Y == X));
                    ASSERTV(i, j, !EXP == (X != Y));
                    ASSERTV(i, j, !EXP == (Y != X));
                }
            }

            ASSERT(oam.isTotalSame());
            ASSERT(zam.isTotalSame());
        }

        if (verbose) cout << "\tSingle registers and entries." << endl;
        {
            for (int pi = 0; pi < NUM_PRECISIONS; ++pi) {
                const int P = PRECISIONS[pi];

                const Uint64 H[] = { hashFor(0, 1, P),
                                     hashFor(0, 2, P),
                                     hashFor(1, 1, P),
                                     hashFor((Uint64(1) << P) - 1, 65 - P, P),
                };

                for (int i = 0; i < 4; ++i) {
                    IObj mD(P, 0, IObj::e_DENSE,  &oa);
                    IObj mS(P, 0, IObj::e_SPARSE, &oa);
                    IObj mT(P, 1, IObj::e_SPARSE, &oa);
                    mD.insert(H[i]);
                    mS.insert(H[i]);
                    mT.insert(H[i]);

                    ASSERTV(P, i, sameRegisters(mD, mS));
                    ASSERTV(P, i, mD != mS);
                    ASSERTV(P, i, mS != mT);

                    for (int j = 0; j < 4; ++j) {
                        IObj mE(P, 0, IObj::e_DENSE,  &oa);
                        IObj mF(P, 0, IObj::e_SPARSE, &oa);
                        mE.insert(H[j]);
                        mF.insert(H[j]);

                        ASSERTV(P, i, j, (i == j) == (mD == mE));
                        ASSERTV(P, i, j, (i == j) == (mS == mF));
                    }
                }

                // Sparse entries differing beyond the dense registers.

                IObj mA(P, 0, IObj::e_SPARSE, &oa);
                IObj mB(P, 0, IObj::e_SPARSE, &oa);
                mA.insert(Uint64(3) << 39);              // sparse index 3
                mB.insert(Uint64(2) << 39);              // sparse index 2
                ASSERTV(P, sameRegisters(mA, mB));
                ASSERTV(P, mA != mB);
            }
        }
      } break;
      case 5: {
        // --------------------------------------------------------------------
        // PRINT AND OUTPUT OPERATOR
        //
        // Concerns:
        // 1. `print` writes the precision, seed, representation, and
        //    estimate, honoring `level` and `spacesPerLevel`, and returns the
        //    stream.
        //
        // 2. `operator<<` writes the single-line format and returns the
        //    stream.
        //
        // 3. Nothing is written to a bad stream.
        //
        // Plan:
        // 1. Use a table of `level`, `spacesPerLevel`, and expected outputs,
        //    for an empty sketch (whose estimate, 0, prints exactly).
        //    (C-1,2)
        //
        // 2. Print a non-empty sparse sketch, and verify the printed
        //    estimate.  (C-1)
        //
        // 3. Print to a stream in a bad state.  (C-3)
        //
        // Testing:
        //   ostream& print(ostream& stream, int level = 0, int sPL = 4) const;
        //   ostream& operator<<(ostream&, const HyperLogLog&);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "PRINT AND OUTPUT OPERATOR" << endl
                          << "=========================" << endl;

        // `ostringstream::str` returns a string using the default allocator.

        bslma::DefaultAllocatorGuard dag(&scratch);

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        const Obj X(12, 42, &oa);

        static const struct {
            int         d_line;
            int         d_level;
            int         d_spacesPerLevel;
            const char *d_expected;
        } DATA[] = {
            { L_,  0,  0, "[\nprecision = 12\nseed = 42\nisSparse = false\n"
                          "estimate = 0\n]\n" },
            { L_,  1,  2, "  [\n    precision = 12\n    seed = 42\n"
                          "    isSparse = false\n    estimate = 0\n  ]\n" },
            { L_, -1,  2, "[\n    precision = 12\n    seed = 42\n"
                          "    isSparse = false\n    estimate = 0\n  ]\n" },
            { L_,  0, -1, "[ precision = 12 seed = 42 isSparse = false "
                          "estimate = 0 ]" },
            { L_,  2, -1, "  [ precision = 12 seed = 42 isSparse = false "
                          "estimate = 0 ]" },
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
                    "[ precision = 12 seed = 42 isSparse = false "
                    "estimate = 0 ]" == oss.str());
        }

        {
            Obj mS(12, 42, SPARSE, &oa);
            insertRange(&mS, 0, 10);

            bsl::ostringstream oss(&oa);
            oss << mS;

            bsl::ostringstream exp(&oa);
            exp << "[ precision = 12 seed = 42 isSparse = true estimate = "
                << mS.estimate() << " ]";
            ASSERTV(oss.str(), exp.str(), exp.str() == oss.str());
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
        // ESTIMATOR
        //
        // Concerns:
        // 1. `HyperLogLog_Imp::sigma` and `tau` match direct summations of
        //    their defining series, and their special values (`sigma(0)`,
        //    `sigma(1)`, `tau(0)`, `tau(1)`).
        //
        // 2. `HyperLogLog_Imp::estimate` matches a direct evaluation of the
        //    formula of Ertl's improved estimator, for histograms including
        //    all registers 0 (estimate 0), all at the maximum value (the
        //    estimate is then infinite), and mixtures, for every `q` used
        //    (`64 - p` for every supported precision `p`, and 39).
        //
        // 3. `estimate` of a dense sketch is the estimate of the histogram of
        //    its registers, for every register width; it is 0 for an empty
        //    sketch, and does not allocate.
        //
        // 4. With one key inserted, the estimate is close to 1.
        //
        // 5. Precondition violations are detected.
        //
        // Plan:
        // 1. Compare `sigma` and `tau` with `referenceSigma` and
        //    `referenceTau` on a grid of points.  (C-1)
        //
        // 2. Compare `HyperLogLog_Imp::estimate` with `referenceEstimate` for
        //    pseudo-random histograms and the edge cases.  (C-2)
        //
        // 3. Insert pseudo-random hash values (identity hash) into sketches
        //    of each precision and register width, comparing `estimate` with
        //    `referenceDenseEstimate`, monitoring the allocator.  (C-3,4)
        //
        // 4. Verify defensive checks with `bsls::AssertTestHandlerGuard`.
        //    (C-5)
        //
        // Testing:
        //   double HyperLogLog_Imp::estimate(const uint64_t *, int, uint64_t);
        //   double HyperLogLog_Imp::sigma(double x);
        //   double HyperLogLog_Imp::tau(double x);
        //   double estimate() const;
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "ESTIMATOR" << endl
                          << "=========" << endl;

        if (verbose) cout << "\tsigma and tau." << endl;
        {
            ASSERT(0 == Imp::sigma(0));
            ASSERT(bsl::numeric_limits<double>::infinity() == Imp::sigma(1));
            ASSERT(0 == Imp::tau(0));
            ASSERT(0 == Imp::tau(1));

            for (int i = 1; i < 1000; ++i) {
                const double X = i / 1000.0;

                const double S  = Imp::sigma(X);
                const double RS = referenceSigma(X);
                ASSERTV(X, S, RS, bsl::fabs(S - RS) <= 1e-12 * RS);

                const double T  = Imp::tau(X);
                const double RT = referenceTau(X);
                ASSERTV(X, T, RT, bsl::fabs(T - RT) <= 1e-12);
            }
        }

        if (verbose) cout << "\tHistograms." << endl;
        {
            Uint64 state = 5;
            for (int p = 4; p <= 25; ++p) {
                const int    Q = 64 - p;
                const Uint64 M = Uint64(1) << p;

                for (int t = 0; t < 40; ++t) {
                    Uint64 histogram[66] = { 0 };
                    Uint64 left          = M;

                    switch (t) {
                      case 0: {
                        histogram[0] = M;                       // all 0
                      } break;
                      case 1: {
                        histogram[Q + 1] = M;                   // all max
                      } break;
                      case 2: {
                        histogram[0] = M - 1;                   // one key
                        histogram[1] = 1;
                      } break;
                      default: {
                        // Pseudo-random histograms, concentrated around a
                        // random rank.

                        const int center = static_cast<int>(
                                                nextRandom(&state) % (Q + 2));
                        while (left) {
                            int k = center
                                  + static_cast<int>(nextRandom(&state) % 7)
                                  - 3;
                            k = k < 0 ? 0 : k > Q + 1 ? Q + 1 : k;
                            const Uint64 n = 1 + nextRandom(&state)
                                                                 % (M / 8 + 1);
                            const Uint64 take = n < left ? n : left;
                            histogram[k] += take;
                            left         -= take;
                        }
                      } break;
                    }

                    const double EST = Imp::estimate(histogram, Q, M);
                    const double EXP = referenceEstimate(
                                                 histogram,
                                                 Q,
                                                 static_cast<double>(M));
                    if (1 == t) {
                        ASSERTV(p, EST,
                              bsl::numeric_limits<double>::infinity() == EST);
                    }
                    else {
                        ASSERTV(p, t, EST, EXP,
                                bsl::fabs(EST - EXP) <= 1e-9 * EXP);
                    }
                    if (0 == t) {
                        ASSERTV(p, 0 == EST);
                    }
                    if (2 == t) {
                        ASSERTV(p, EST, isAboutOne(EST));
                    }
                }
            }
        }

        if (verbose) cout << "\tSketches." << endl;
        {
            bslma::TestAllocator oa("object", veryVeryVeryVerbose);

            for (int pi = 0; pi < NUM_PRECISIONS; ++pi) {
                const int P = PRECISIONS[pi];

                IObj  mX(P, &oa);  const IObj&  X = mX;
                IObj8 mY(P, &oa);  const IObj8& Y = mY;

                bslma::TestAllocatorMonitor oam(&oa);

                ASSERTV(P, 0 == X.estimate());
                ASSERTV(P, 0 == Y.estimate());

                Uint64 state = P;
                for (int n = 1; n <= 30000; n = n * 3 / 2 + 1) {
                    while (true) {
                        const Uint64 H = nextRandom(&state);
                        mX.insert(H);
                        mY.insert(H);
                        if (n == 1) {
                            break;
                        }
                        if (0 == nextRandom(&state) % 64) {
                            break;
                        }
                    }
                    const double EST = X.estimate();
                    const double EXP = referenceDenseEstimate(X);
                    ASSERTV(P, n, EST, EXP,
                            bsl::fabs(EST - EXP) <= 1e-9 * EXP);
                    ASSERTV(P, n, EST == Y.estimate());
                    if (1 == n) {
                        ASSERTV(P, EST, isAboutOne(EST));
                    }
                }

                ASSERTV(P, oam.isTotalSame());
            }
        }

        if (verbose) cout << "\tNegative testing." << endl;
        {
            bsls::AssertTestHandlerGuard hG;

            Uint64 histogram[66] = { 0 };
            histogram[0] = 16;

            ASSERT_PASS(Imp::estimate(histogram, 60, 16));
            ASSERT_FAIL(Imp::estimate(0, 60, 16));
            ASSERT_FAIL(Imp::estimate(histogram, 0, 16));
            ASSERT_FAIL(Imp::estimate(histogram, 60, 0));
            ASSERT_SAFE_FAIL(Imp::estimate(histogram, 60, 17));

            ASSERT_PASS(Imp::sigma(0.5));
            ASSERT_FAIL(Imp::sigma(-0.1));
            ASSERT_FAIL(Imp::sigma(1.1));
            ASSERT_PASS(Imp::tau(0.5));
            ASSERT_FAIL(Imp::tau(-0.1));
            ASSERT_FAIL(Imp::tau(1.1));
        }
      } break;
      case 3: {
        // --------------------------------------------------------------------
        // BASIC ACCESSORS
        //
        // Concerns:
        // 1. `precision`, `seed`, `isSparse`, and `get_allocator` return the
        //    values given at construction.
        //
        // 2. `numRegisters` is `2^precision()`, and `standardError` is
        //    `1.04 / sqrt(numRegisters())`.
        //
        // 3. `numBytes` is the size of the packed registers of a dense sketch
        //    (`numDenseBytes`), for every register width, and 4 bytes per
        //    allocated entry of a sparse sketch.
        //
        // 4. `registerValue` returns the registers of a dense sketch, and
        //    the registers a dense sketch would have for a sparse sketch.
        //
        // 5. The accessors are `const` and do not allocate.
        //
        // 6. `registerValue` asserts its precondition.
        //
        // Plan:
        // 1. For each precision, seed, representation, and register width,
        //    create a sketch, and verify the accessors through a `const`
        //    reference, monitoring the allocator.  (C-1..3,5)
        //
        // 2. Insert hash values of known index and rank (identity hash) and
        //    verify `registerValue` for every register.  (C-4)
        //
        // 3. Verify defensive checks with `bsls::AssertTestHandlerGuard`.
        //    (C-6)
        //
        // Testing:
        //   bool isSparse() const;
        //   size_t numBytes() const;
        //   size_t numRegisters() const;
        //   int precision() const;
        //   int registerValue(size_t index) const;
        //   uint64_t seed() const;
        //   double standardError() const;
        //   allocator_type get_allocator() const;
        //   static size_t numDenseBytes(int precision);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "BASIC ACCESSORS" << endl
                          << "===============" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        for (int p = 4; p <= 18; ++p) {
            const bsl::size_t M = bsl::size_t(1) << p;

            for (int si = 0; si < NUM_SEEDS; ++si) {
                const Uint64 SEED = SEEDS[si];

                for (int rep = 0; rep < 2; ++rep) {
                    const Obj::Representation R =
                                       static_cast<Obj::Representation>(rep);

                    Obj        mX(p, SEED, R, &oa);  const Obj&  X = mX;
                    const Obj7 X7(p, SEED, static_cast<Obj7::Representation>(
                                                                    rep), &oa);
                    const Obj8 X8(p, SEED, static_cast<Obj8::Representation>(
                                                                    rep), &oa);

                    bslma::TestAllocatorMonitor oam(&oa);

                    ASSERTV(p, si, rep, p    == X.precision());
                    ASSERTV(p, si, rep, SEED == X.seed());
                    ASSERTV(p, si, rep, (1 == rep) == X.isSparse());
                    ASSERTV(p, si, rep, M    == X.numRegisters());
                    ASSERTV(p, si, rep, &oa  == X.get_allocator());
                    ASSERTV(p, si, rep, 1.04 / bsl::sqrt(double(M))
                                                       == X.standardError());
                    if (rep) {
                        ASSERTV(p, si, 0 == X.numBytes());
                        ASSERTV(p, si, 0 == X7.numBytes());
                        ASSERTV(p, si, 0 == X8.numBytes());
                    }
                    else {
                        ASSERTV(p, si, (M + 9) / 10 * 8 == X.numBytes());
                        ASSERTV(p, si, (M + 8) / 9  * 8 == X7.numBytes());
                        ASSERTV(p, si, M                == X8.numBytes());
                    }
                    if (si < 2) {
                        ASSERTV(p, si, rep, allRegistersZero(X));
                    }
                    ASSERTV(p, si, rep, oam.isTotalSame());

                    if (0 == si && rep) {
                        // Entries: grow to 4, 8, ... entries.

                        mX.insert(1);
                        ASSERTV(p, 16 == X.numBytes());
                    }
                }
            }
        }

        if (verbose) cout << "\tRegister values." << endl;
        {
            for (int pi = 0; pi < NUM_PRECISIONS; ++pi) {
                const int P = PRECISIONS[pi];
                const int M = 1 << P;

                for (int rep = 0; rep < 2; ++rep) {
                    const IObj::Representation R =
                                       static_cast<IObj::Representation>(rep);

                    IObj        mX(P, 0, R, &oa);
                    const IObj& X = mX;

                    // Register `i` gets rank `1 + i % (65 - P)`, for a sample
                    // of the registers.

                    bsl::vector<int> expected(M, 0, &scratch);
                    const int        STEP = M > 64 ? M / 64 + 1 : 1;
                    for (int i = 0; i < M; i += STEP) {
                        const int RANK = 1 + i % (65 - P);
                        mX.insert(hashFor(i, RANK, P));
                        expected[i] = RANK;
                    }

                    bslma::TestAllocatorMonitor oam(&oa);
                    for (int i = 0; i < M; ++i) {
                        ASSERTV(P, rep, i, expected[i] == X.registerValue(i));
                    }
                    ASSERTV(P, rep, oam.isTotalSame());
                }
            }
        }

        if (verbose) cout << "\tNegative testing." << endl;
        {
            bsls::AssertTestHandlerGuard hG;

            const Obj X(4, &oa);
            const Obj S(4, 0, SPARSE, &oa);

            ASSERT_SAFE_PASS(X.registerValue(15));
            ASSERT_SAFE_FAIL(X.registerValue(16));
            ASSERT_SAFE_PASS(S.registerValue(15));
            ASSERT_SAFE_FAIL(S.registerValue(16));
        }
      } break;
      case 2: {
        // --------------------------------------------------------------------
        // PRIMARY MANIPULATORS (BOOTSTRAP)
        //
        // Concerns:
        // 1. The constructors create an empty sketch having the specified
        //    precision, seed (0 if not specified), and representation (dense
        //    if not specified).
        //
        // 2. The allocator is the one specified, or the default allocator if
        //    none (or a default-constructed `allocator_type`) is specified.
        //
        // 3. A dense constructor allocates exactly one block of
        //    `numBytes()` bytes from the object allocator, and is
        //    exception-neutral; a sparse constructor allocates nothing.
        //
        // 4. `insert` into a dense sketch never allocates, and sets the
        //    register selected by the first `p` bits of the hash value
        //    (`HyperLogLog_Imp::denseIndex`) to the maximum of its value and
        //    the rank of the remaining bits (`denseRank`), returning `true`
        //    exactly if the register changed.
        //
        // 5. The destructor releases all memory.
        //
        // 6. Precondition violations are detected.
        //
        // 7. The traits and nested types are as documented.
        //
        // Plan:
        // 1. For each precision, seed, and allocator configuration, create a
        //    sketch inside `BSLMA_TESTALLOCATOR_EXCEPTION_TEST_*`, and verify
        //    its attributes, the allocators, and the memory used.  (C-1..3)
        //
        // 2. Insert hash values of known index and rank (identity hash), in
        //    random order and with repetitions, comparing with a model of the
        //    registers, monitoring the allocator.  (C-4)
        //
        // 3. Destroy the sketches and verify that all memory is released.
        //    (C-5)
        //
        // 4. Verify defensive checks with `bsls::AssertTestHandlerGuard`.
        //    (C-6)
        //
        // 5. Use `BSLMF_ASSERT` on the traits and nested types.  (C-7)
        //
        // Testing:
        //   explicit HyperLogLog(int precision, const A& a = {});
        //   HyperLogLog(int precision, uint64_t seed, const A& a = {});
        //   HyperLogLog(int p, uint64_t s, Representation r, const A& = {});
        //   ~HyperLogLog();
        //   bool insert(const KEY& key);
        //   size_t HyperLogLog_Imp::denseIndex(uint64_t hash, int p);
        //   int HyperLogLog_Imp::denseRank(uint64_t hash, int p);
        //   CONCERN: The registers are allocated by the constructor only.
        //   CONCERN: Traits and nested types are as documented.
        //   CONCERN: The register index and rank are computed from the hash.
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "PRIMARY MANIPULATORS (BOOTSTRAP)" << endl
                          << "================================" << endl;

        BSLMF_ASSERT(bslma::UsesBslmaAllocator<Obj>::value);
        BSLMF_ASSERT(bslmf::IsBitwiseMoveable<Obj>::value);
        BSLMF_ASSERT((bsl::is_same<Obj::key_type, int>::value));
        BSLMF_ASSERT((bsl::is_same<Obj::allocator_type,
                                   bsl::allocator<> >::value));
        BSLMF_ASSERT(6  == Obj::k_BITS);
        BSLMF_ASSERT(8  == Obj8::k_BITS);
        BSLMF_ASSERT(4  == Obj::k_MIN_PRECISION);
        BSLMF_ASSERT(18 == Obj::k_MAX_PRECISION);
        BSLMF_ASSERT(0  == Obj::e_DENSE);
        BSLMF_ASSERT(1  == Obj::e_SPARSE);

        for (int pi = 0; pi < NUM_PRECISIONS; ++pi) {
            const int         P = PRECISIONS[pi];
            const bsl::size_t M = bsl::size_t(1) << P;

            for (int si = 0; si < NUM_SEEDS; ++si) {
                const Uint64 SEED = SEEDS[si];

                for (char cfg = 'a'; cfg <= 'i'; ++cfg) {
                    bslma::TestAllocator fa("footprint", veryVeryVeryVerbose);
                    bslma::TestAllocator da("default",   veryVeryVeryVerbose);
                    bslma::TestAllocator sa("supplied",  veryVeryVeryVerbose);

                    bslma::DefaultAllocatorGuard dag(&da);

                    const bool SUPPLIED = 'c' == cfg || 'f' == cfg
                                       || 'i' == cfg;
                    const bool IS_SPARSE = 'g' <= cfg;

                    bslma::TestAllocator& oa       = SUPPLIED ? sa : da;
                    bslma::TestAllocator& noa      = SUPPLIED ? da : sa;
                    const Uint64          EXP_SEED = 'd' <= cfg && cfg <= 'f'
                                                     ? 0
                                                     : SEED;

                    IObj *objPtr = 0;

                    int numPasses = 0;
                    BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                        ++numPasses;
                        ASSERTV(P, cfg, 0 == oa.numBlocksInUse());

                        switch (cfg) {
                          case 'a': {
                            objPtr = new (fa) IObj(P, SEED);
                          } break;
                          case 'b': {
                            objPtr = new (fa) IObj(P, SEED,
                                                   IObj::allocator_type());
                          } break;
                          case 'c': {
                            objPtr = new (fa) IObj(P, SEED, &sa);
                          } break;
                          case 'd': {
                            objPtr = new (fa) IObj(P);
                          } break;
                          case 'e': {
                            objPtr = new (fa) IObj(P,
                                                   IObj::allocator_type());
                          } break;
                          case 'f': {
                            objPtr = new (fa) IObj(P, &sa);
                          } break;
                          case 'g': {
                            objPtr = new (fa) IObj(P, SEED, IObj::e_SPARSE);
                          } break;
                          case 'h': {
                            objPtr = new (fa) IObj(P, SEED, IObj::e_SPARSE,
                                                   IObj::allocator_type());
                          } break;
                          case 'i': {
                            objPtr = new (fa) IObj(P, SEED, IObj::e_SPARSE,
                                                   &sa);
                          } break;
                        }
                    } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                    ASSERTV(P, cfg, numPasses,
                            (IS_SPARSE ? 1 : 2) == numPasses);

                    IObj& mX = *objPtr;  const IObj& X = mX;

                    ASSERTV(P, cfg, P         == X.precision());
                    ASSERTV(P, cfg, EXP_SEED  == X.seed());
                    ASSERTV(P, cfg, IS_SPARSE == X.isSparse());
                    ASSERTV(P, cfg, &oa       == X.get_allocator());
                    ASSERTV(P, cfg, allRegistersZero(X));
                    ASSERTV(P, cfg, 0 == X.estimate());
                    ASSERTV(P, cfg, (IS_SPARSE ? 0 : 1)
                                                     == oa.numBlocksInUse());
                    ASSERTV(P, cfg, static_cast<bsls::Types::Int64>(
                                         X.numBytes()) == oa.numBytesInUse());
                    ASSERTV(P, cfg, 0 == noa.numBlocksTotal());

                    if (!IS_SPARSE) {
                        // Insert hash values of known index and rank, and
                        // compare with a model of the registers.

                        bsl::vector<int> model(M, 0, &scratch);
                        Uint64           state = SEED + cfg;

                        bslma::TestAllocatorMonitor oam(&oa);

                        for (int i = 0; i < 300; ++i) {
                            const Uint64 INDEX = nextRandom(&state) % M;
                            const int    RANK  = 1 + static_cast<int>(
                                               nextRandom(&state) % (65 - P));

                            Uint64 hash = hashFor(INDEX, RANK, P);
                            if (RANK < 64 - P) {
                                // Random bits after the first 1 bit.

                                hash |= nextRandom(&state)
                                     & ((Uint64(1) << (64 - P - RANK)) - 1);
                            }

                            ASSERTV(P, i, INDEX == Imp::denseIndex(hash, P));
                            ASSERTV(P, i, RANK  == Imp::denseRank(hash, P));

                            const bool EXP = RANK > model[INDEX];
                            if (EXP) {
                                model[INDEX] = RANK;
                            }
                            ASSERTV(P, cfg, i, EXP == mX.insert(hash));
                            ASSERTV(P, cfg, i, false == mX.insert(hash));
                        }
                        for (bsl::size_t r = 0; r < M; ++r) {
                            ASSERTV(P, cfg, r,
                                    model[r] == X.registerValue(r));
                        }
                        ASSERTV(P, cfg, oam.isTotalSame());
                    }
                    else {
                        ASSERTV(P, cfg, mX.insert(5));
                        ASSERTV(P, cfg, !mX.insert(5));
                        ASSERTV(P, cfg, 1 == oa.numBlocksInUse());
                    }

                    fa.deleteObject(objPtr);

                    ASSERTV(P, cfg, 0 == fa.numBlocksInUse());
                    ASSERTV(P, cfg, 0 == oa.numBlocksInUse());
                }
            }
        }

        if (verbose) cout << "\tEdge hash values." << endl;
        {
            for (int p = 4; p <= 18; ++p) {
                ASSERTV(p, 0 == Imp::denseIndex(0, p));
                ASSERTV(p, 65 - p == Imp::denseRank(0, p));
                ASSERTV(p, (Uint64(1) << p) - 1 ==
                                             Imp::denseIndex(~Uint64(0), p));
                ASSERTV(p, 1 == Imp::denseRank(~Uint64(0), p));
                ASSERTV(p, 64 - p == Imp::denseRank(1, p));
                ASSERTV(p, 1 == Imp::denseRank(Uint64(1) << (63 - p), p));
            }
        }

        if (verbose) cout << "\tNegative testing." << endl;
        {
            bsls::AssertTestHandlerGuard hG;

            bslma::TestAllocator oa("object", veryVeryVeryVerbose);

            ASSERT_FAIL(Obj(3, &oa));
            ASSERT_PASS(Obj(4, &oa));
            ASSERT_PASS(Obj(18, &oa));
            ASSERT_FAIL(Obj(19, &oa));
            ASSERT_FAIL(Obj(3, 1, &oa));
            ASSERT_FAIL(Obj(19, 1, &oa));
            ASSERT_FAIL(Obj(3, 1, SPARSE, &oa));
            ASSERT_PASS(Obj(4, 1, SPARSE, &oa));
            ASSERT_FAIL(Obj(19, 1, SPARSE, &oa));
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
        // 1. Create dense and sparse sketches, insert keys, estimate, copy,
        //    compare, merge, and clear.  (C-1)
        //
        // Testing:
        //   BREATHING TEST
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "BREATHING TEST" << endl
                          << "==============" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        Obj mX(10, &oa);  const Obj& X = mX;
        ASSERT(10   == X.precision());
        ASSERT(1024 == X.numRegisters());
        ASSERT(0    == X.estimate());
        ASSERT(!X.isSparse());

        ASSERT(mX.insert(1));
        ASSERT(!mX.insert(1));
        ASSERT(isAboutOne(X.estimate()));

        insertRange(&mX, 0, 1000);
        ASSERTV(X.estimate(), 900 < X.estimate() && X.estimate() < 1100);

        Obj mY(X, &oa);  const Obj& Y = mY;
        ASSERT(X == Y);

        insertRange(&mY, 1000, 1000);
        ASSERT(X != Y);

        mX.merge(Y);
        ASSERT(X == Y);

        Obj mS(10, 0, SPARSE, &oa);  const Obj& S = mS;
        insertRange(&mS, 0, 100);
        ASSERT(S.isSparse());
        ASSERTV(S.estimate(), 99 < S.estimate() && S.estimate() < 101);
        insertRange(&mS, 100, 1900);
        ASSERT(!S.isSparse());
        ASSERT(X == S);

        mX.clear();
        ASSERT(0 == X.estimate());

        if (veryVerbose) {
            P(Y);
        }
      } break;
      case -1: {
        // --------------------------------------------------------------------
        // PERFORMANCE TEST
        //   Compare `bdlsk::HyperLogLog` with exact counting of distinct keys
        //   in `bsl::unordered_set` and `bdlc::FlatHashSet`.
        //
        // Concerns:
        // 1. Report the insertion and estimation times, the memory used, and
        //    the error of sketches of several precisions and register widths,
        //    and the insertion time and memory of the exact sets.
        //
        // 2. Report the time and memory of many small sparse and dense
        //    sketches, and of small exact sets.
        //
        // Plan:
        // 1. For each universe size (`10^4`, `10^6`, `10^8`), generate a
        //    stream of 10,000,000 keys (or the optionally specified second
        //    argument) uniformly drawn from the universe, count the distinct
        //    keys with each container, and print the results.  (C-1)
        //
        // 2. Build sketches and sets of 10 to 3,000 keys.  (C-2)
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
            Uint64 state = u;
            stream.resize(LENGTH);
            for (bsl::size_t i = 0; i < LENGTH; ++i) {
                stream[i] = bdlsk::HashUtil::mix(nextRandom(&state) % u);
            }
            benchmark(stream, u);
        }

        static const int SMALL[] = { 10, 100, 1000, 3000 };
        for (int i = 0; i < 4; ++i) {
            benchmarkSmall(SMALL[i]);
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
