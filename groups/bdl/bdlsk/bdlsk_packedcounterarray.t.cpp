// bdlsk_packedcounterarray.t.cpp                                     -*-C++-*-
#include <bdlsk_packedcounterarray.h>

#include <bdlc_packedintarray.h>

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

#include <bsl_cstdio.h>
#include <bsl_cstdlib.h>
#include <bsl_iostream.h>
#include <bsl_sstream.h>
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
// The component under test is a value-semantic, allocator-aware class
// template holding a fixed number of `BITS`-bit saturating counters packed
// into words.  The main concerns are that each counter is read and written
// independently of its neighbors (in particular at word boundaries, and in
// the unused high bits of words when `BITS` does not divide 64), that
// saturation and halving are exact for every width, and the usual allocator,
// exception-safety, and aliasing concerns.  Every test case is a static
// member function of the `TestDriver` class template and is run for widths
// covering every storage layout: 1 to 9, the byte-aligned widths (8, 16, 32,
// 64), and widths just below and above them.  A `bsl::vector<uint64_t>` is
// the model of the expected values.  Below, `Obj` is
// `bdlsk::PackedCounterArray<BITS>`.
//
// Primary Manipulators:
//  - `PackedCounterArray(size_t numCounters, const A& a)`
//  - `set(size_t index, uint64_t value)`
//
// Basic Accessors:
//  - `operator[](size_t index) const`
//  - `size`
//  - `get_allocator`
//
// Certain standard value-semantic-type test cases are omitted:
//  - Case 3 (gg/ggg): values are built with `set`; case 3 tests the
//    accessors.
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
// [ 3] static uint64_t maxValue();
//
// CREATORS
// [ 2] PackedCounterArray();
// [ 2] explicit PackedCounterArray(const A& a);
// [ 2] explicit PackedCounterArray(size_t numCounters, const A& a = {});
// [ 7] PackedCounterArray(const PackedCounterArray& o, const A& a = {});
// [10] PackedCounterArray(MovableRef<PackedCounterArray> original);
// [10] PackedCounterArray(MovableRef<PackedCounterArray> o, const A& a);
// [ 2] ~PackedCounterArray();
//
// MANIPULATORS
// [ 9] PackedCounterArray& operator=(const PackedCounterArray& rhs);
// [11] PackedCounterArray& operator=(MovableRef<PackedCounterArray> rhs);
// [ 4] uint64_t add(size_t index, uint64_t delta);
// [13] void addAll(const PackedCounterArray& other);
// [14] void halveAll();
// [12] bool raise(size_t index, uint64_t value);
// [12] void raiseAll(const PackedCounterArray& other);
// [14] void reset();
// [ 2] void set(size_t index, uint64_t value);
// [15] uint64_t subtract(size_t index, uint64_t delta);
// [ 8] void swap(PackedCounterArray& other);
// [15] word_type *data();
//
// ACCESSORS
// [ 2] uint64_t operator[](size_t index) const;
// [15] const word_type *data() const;
// [ 3] size_t numBytes() const;
// [15] size_t numWords() const;
// [ 3] size_t size() const;
// [ 3] allocator_type get_allocator() const;
// [ 5] ostream& print(ostream& stream, int level = 0, int sPL = 4) const;
//
// FREE OPERATORS
// [ 6] bool operator==(const Obj& lhs, const Obj& rhs);
// [ 6] bool operator!=(const Obj& lhs, const Obj& rhs);
// [ 5] ostream& operator<<(ostream&, const PackedCounterArray&);
//
// FREE FUNCTIONS
// [ 8] void swap(PackedCounterArray& a, PackedCounterArray& b);
//
// PRIVATE CLASS METHODS
// [14] static uint64_t halfMask();
// [ 3] static size_t numWordsFor(size_t numCounters);
// [ 2] static int shiftOf(size_t index);
// ----------------------------------------------------------------------------
// [ 1] BREATHING TEST
// [16] USAGE EXAMPLE
// [ 3] CONCERN: `PackedCounterArray_Word` selects the documented types.
// [ 2] CONCERN: Traits and nested constants are as documented.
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

typedef bsl::uint64_t         Uint64;
typedef bslmf::MovableRefUtil MoveUtil;

/// Sizes (numbers of counters) used throughout the test driver.
const bsl::size_t SIZES[]   = { 0, 1, 2, 3, 7, 10, 11, 64, 65, 130 };
const int         NUM_SIZES = sizeof SIZES / sizeof *SIZES;

/// Run the specified `FUNCTION` member of `TestDriver<BITS>` for every width
/// tested.
#define RUN_EACH_WIDTH(FUNCTION)                                              \
    TestDriver< 1>::FUNCTION();                                               \
    TestDriver< 2>::FUNCTION();                                               \
    TestDriver< 3>::FUNCTION();                                               \
    TestDriver< 4>::FUNCTION();                                               \
    TestDriver< 5>::FUNCTION();                                               \
    TestDriver< 6>::FUNCTION();                                               \
    TestDriver< 7>::FUNCTION();                                               \
    TestDriver< 8>::FUNCTION();                                               \
    TestDriver< 9>::FUNCTION();                                               \
    TestDriver<13>::FUNCTION();                                               \
    TestDriver<15>::FUNCTION();                                               \
    TestDriver<16>::FUNCTION();                                               \
    TestDriver<17>::FUNCTION();                                               \
    TestDriver<31>::FUNCTION();                                               \
    TestDriver<32>::FUNCTION();                                               \
    TestDriver<33>::FUNCTION();                                               \
    TestDriver<63>::FUNCTION();                                               \
    TestDriver<64>::FUNCTION()

// ============================================================================
//                     GLOBAL HELPER FUNCTIONS FOR TESTING
// ----------------------------------------------------------------------------

namespace {

bool verbose;
bool veryVerbose;
bool veryVeryVerbose;
bool veryVeryVeryVerbose;

bslma::Allocator *g_modelAllocator_p = 0;  // memory for models of values

/// Return a pseudo-random 64-bit value computed from the specified `state`,
/// which is advanced (a SplitMix64 generator).
Uint64 nextRandom(Uint64 *state)
{
    *state += 0x9e3779b97f4a7c15ULL;
    Uint64 value = *state;
    value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
    return value ^ (value >> 31);
}

                              // ================
                              // class TestDriver
                              // ================

/// This class template provides the test cases of this test driver, for
/// counters of the (template parameter) `BITS` bits.
template <int BITS>
class TestDriver {

    // PRIVATE TYPES
    typedef bdlsk::PackedCounterArray<BITS> Obj;
    typedef bsl::vector<Uint64>             Model;

    // PRIVATE CLASS METHODS

    /// Load into the specified `array` and `model` pseudo-random values
    /// computed from the specified `randomSeed`.  The behavior is undefined
    /// unless `model->size() == array->size()`.
    static void fill(Obj *array, Model *model, Uint64 randomSeed);

    /// Return `true` if the specified `array` holds the values of the
    /// specified `model`, and `false` otherwise.
    static bool matches(const Obj& array, const Model& model);

    /// Return a pseudo-random value in `[0 .. Obj::maxValue()]`, biased
    /// towards 0, 1, and the maximum, computed from the specified `state`.
    static Uint64 randomValue(Uint64 *state);

  public:
    // CLASS METHODS

    /// Test the breathing test.
    static void testCase1();

    /// Test the primary manipulators.
    static void testCase2();

    /// Test the basic accessors.
    static void testCase3();

    /// Test `add`.
    static void testCase4();

    /// Test `print` and `operator<<`.
    static void testCase5();

    /// Test the equality operators.
    static void testCase6();

    /// Test the copy constructor.
    static void testCase7();

    /// Test `swap`.
    static void testCase8();

    /// Test the copy-assignment operator.
    static void testCase9();

    /// Test the move constructors.
    static void testCase10();

    /// Test the move-assignment operator.
    static void testCase11();

    /// Test `raise` and `raiseAll`.
    static void testCase12();

    /// Test `addAll`.
    static void testCase13();

    /// Test `halveAll` and `reset`.
    static void testCase14();

    /// Test `subtract`, `data`, and `numWords`.
    static void testCase15();
};

                              // ----------------
                              // class TestDriver
                              // ----------------

template <int BITS>
void TestDriver<BITS>::fill(Obj *array, Model *model, Uint64 randomSeed)
{
    Uint64 state = randomSeed;
    for (bsl::size_t i = 0; i < array->size(); ++i) {
        const Uint64 v = randomValue(&state);
        array->set(i, v);
        (*model)[i] = v;
    }
}

template <int BITS>
bool TestDriver<BITS>::matches(const Obj& array, const Model& model)
{
    if (array.size() != model.size()) {
        return false;                                                 // RETURN
    }
    for (bsl::size_t i = 0; i < model.size(); ++i) {
        if (array[i] != model[i]) {
            return false;                                             // RETURN
        }
    }
    return true;
}

template <int BITS>
Uint64 TestDriver<BITS>::randomValue(Uint64 *state)
{
    const Uint64 r = nextRandom(state);
    switch (r % 4) {
      case 0: return 0;                                               // RETURN
      case 1: return Obj::maxValue();                                 // RETURN
      case 2: return 1 & Obj::maxValue();                             // RETURN
    }
    return (r >> 2) & Obj::maxValue();
}

template <int BITS>
void TestDriver<BITS>::testCase1()
{
    bslma::TestAllocator oa("object", veryVeryVeryVerbose);

    Obj mX(20, &oa);  const Obj& X = mX;
    ASSERTV(BITS, 20 == X.size());
    ASSERTV(BITS, 0 == X[19]);

    mX.set(3, 1);
    ASSERTV(BITS, 1 == X[3]);
    ASSERTV(BITS, Obj::maxValue() == mX.add(3, Obj::maxValue()));
    ASSERTV(BITS, Obj::maxValue() == X[3]);

    Obj mY(X, &oa);  const Obj& Y = mY;
    ASSERTV(BITS, X == Y);
    mY.halveAll();
    ASSERTV(BITS, Obj::maxValue() / 2 == Y[3]);
    ASSERTV(BITS, X != Y);
}

template <int BITS>
void TestDriver<BITS>::testCase2()
{
    BSLMF_ASSERT(bslma::UsesBslmaAllocator<Obj>::value);
    BSLMF_ASSERT(bslmf::IsBitwiseMoveable<Obj>::value);
    BSLMF_ASSERT((bsl::is_same<typename Obj::allocator_type,
                               bsl::allocator<> >::value));
    BSLMF_ASSERT(BITS == Obj::k_BITS);

    for (int ti = 0; ti < NUM_SIZES; ++ti) {
        const bsl::size_t N = SIZES[ti];

        for (char cfg = 'a'; cfg <= 'f'; ++cfg) {
            bslma::TestAllocator fa("footprint", veryVeryVeryVerbose);
            bslma::TestAllocator da("default",   veryVeryVeryVerbose);
            bslma::TestAllocator sa("supplied",  veryVeryVeryVerbose);

            bslma::DefaultAllocatorGuard dag(&da);

            Obj                  *objPtr          = 0;
            bslma::TestAllocator *objAllocatorPtr = 0;
            bsl::size_t           expSize         = N;

            switch (cfg) {
              case 'a': {
                objPtr = new (fa) Obj();
                objAllocatorPtr = &da;
                expSize = 0;
              } break;
              case 'b': {
                objPtr = new (fa) Obj(typename Obj::allocator_type());
                objAllocatorPtr = &da;
                expSize = 0;
              } break;
              case 'c': {
                objPtr = new (fa) Obj(&sa);
                objAllocatorPtr = &sa;
                expSize = 0;
              } break;
              case 'd': {
                objPtr = new (fa) Obj(N);
                objAllocatorPtr = &da;
              } break;
              case 'e': {
                objPtr = new (fa) Obj(N, typename Obj::allocator_type());
                objAllocatorPtr = &da;
              } break;
              case 'f': {
                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(sa) {
                    objPtr = new (fa) Obj(N, &sa);
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
                objAllocatorPtr = &sa;
              } break;
            }

            Obj&                  mX  = *objPtr;
            const Obj&            X   = mX;
            bslma::TestAllocator& oa  = *objAllocatorPtr;
            bslma::TestAllocator& noa = &da == &oa ? sa : da;

            ASSERTV(BITS, cfg, expSize == X.size());
            ASSERTV(BITS, cfg, &oa == X.get_allocator());
            ASSERTV(BITS, cfg, (0 < expSize) == oa.numBlocksInUse());
            ASSERTV(BITS, cfg, static_cast<bsls::Types::Int64>(X.numBytes())
                                                     == oa.numBytesInUse());
            ASSERTV(BITS, cfg, 0 == noa.numBlocksTotal());

            Model model(expSize, 0, g_modelAllocator_p);
            ASSERTV(BITS, cfg, matches(X, model));

            // `set` and `operator[]`, exercising `shiftOf`: set each counter
            // in turn, verifying that no other counter changes.

            bslma::TestAllocatorMonitor oam(&oa);

            Uint64 state = BITS * 1000 + N;
            for (bsl::size_t i = 0; i < expSize; ++i) {
                const Uint64 V = randomValue(&state);
                mX.set(i, V);
                model[i] = V;
                ASSERTV(BITS, cfg, i, matches(X, model));
            }

            // Overwrite every counter with its complement value.

            for (bsl::size_t i = 0; i < expSize; ++i) {
                const Uint64 V = Obj::maxValue() - model[i];
                mX.set(i, V);
                model[i] = V;
            }
            ASSERTV(BITS, cfg, matches(X, model));
            ASSERTV(BITS, cfg, oam.isTotalSame());

            fa.deleteObject(objPtr);
            ASSERTV(BITS, cfg, 0 == oa.numBlocksInUse());
        }
    }

    // Negative testing.
    {
        bsls::AssertTestHandlerGuard hG;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        Obj mX(5, &oa);

        ASSERT_SAFE_PASS(mX.set(4, Obj::maxValue()));
        ASSERT_SAFE_FAIL(mX.set(5, 0));
        if (BITS < 64) {
            ASSERT_SAFE_FAIL(mX.set(0, Obj::maxValue() + 1));
        }
        ASSERT_SAFE_PASS(mX[4]);
        ASSERT_SAFE_FAIL(mX[5]);
    }
}

template <int BITS>
void TestDriver<BITS>::testCase3()
{
    typedef typename bdlsk::PackedCounterArray_Word<BITS>::Type Word;

    const bool   BYTE_ALIGNED = 8 == BITS || 16 == BITS || 32 == BITS;
    const int    WORD_BITS    = BYTE_ALIGNED ? BITS : 64;
    const int    PER_WORD     = WORD_BITS / BITS;

    ASSERTV(BITS, WORD_BITS == static_cast<int>(sizeof(Word)) * 8);
    ASSERTV(BITS, PER_WORD  == Obj::k_COUNTERS_PER_WORD);

    const Uint64 MAX = 64 == BITS ? ~Uint64(0) : (Uint64(1) << BITS) - 1;
    ASSERTV(BITS, MAX == Obj::maxValue());

    bslma::TestAllocator oa("object", veryVeryVeryVerbose);

    for (int ti = 0; ti < NUM_SIZES; ++ti) {
        const bsl::size_t N = SIZES[ti];

        const Obj X(N, &oa);

        bslma::TestAllocatorMonitor oam(&oa);

        // `numBytes` exercises `numWordsFor`.

        const bsl::size_t EXP_WORDS = (N + PER_WORD - 1) / PER_WORD;
        ASSERTV(BITS, N, N == X.size());
        ASSERTV(BITS, N, EXP_WORDS * sizeof(Word) == X.numBytes());
        ASSERTV(BITS, N, &oa == X.get_allocator());
        ASSERTV(BITS, N, oam.isTotalSame());
    }
}

template <int BITS>
void TestDriver<BITS>::testCase4()
{
    bslma::TestAllocator oa("object", veryVeryVeryVerbose);

    const Uint64 MAX = Obj::maxValue();

    for (int ti = 0; ti < NUM_SIZES; ++ti) {
        const bsl::size_t N = SIZES[ti];

        Obj   mX(N, &oa);  const Obj& X = mX;
        Model model(N, 0, g_modelAllocator_p);
        fill(&mX, &model, N);

        bslma::TestAllocatorMonitor oam(&oa);

        Uint64 state = N + 77;
        for (int k = 0; k < 4 * static_cast<int>(N); ++k) {
            const bsl::size_t I     = nextRandom(&state) % N;
            const Uint64      DELTA = k % 3 == 0 ? randomValue(&state)
                                    : k % 3 == 1 ? ~Uint64(0)
                                    : nextRandom(&state) % 3;
            const Uint64      EXP   = DELTA >= MAX - model[I]
                                      ? MAX
                                      : model[I] + DELTA;

            ASSERTV(BITS, N, k, EXP == mX.add(I, DELTA));
            model[I] = EXP;
            ASSERTV(BITS, N, k, matches(X, model));
        }
        ASSERTV(BITS, N, oam.isTotalSame());
    }

    // Negative testing.
    {
        bsls::AssertTestHandlerGuard hG;

        Obj mX(5, &oa);

        ASSERT_SAFE_PASS(mX.add(4, 1));
        ASSERT_SAFE_FAIL(mX.add(5, 1));
    }
}

template <int BITS>
void TestDriver<BITS>::testCase5()
{
    // `ostringstream::str` returns a string using the default allocator.

    bslma::TestAllocator         sa("scratch", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&sa);

    bslma::TestAllocator oa("object", veryVeryVeryVerbose);

    Obj mX(3, &oa);  const Obj& X = mX;
    mX.set(0, 1);
    mX.set(2, Obj::maxValue());

    bsl::ostringstream exp(&oa);
    exp << "[ 1 0 " << Obj::maxValue() << " ]";

    bsl::ostringstream oss(&oa);
    bsl::ostream&      R = (oss << X);
    ASSERTV(BITS, &R == &oss);
    ASSERTV(BITS, oss.str(), exp.str() == oss.str());

    bsl::ostringstream exp2(&oa);
    exp2 << "  [\n    1\n    0\n    " << Obj::maxValue() << "\n  ]\n";

    bsl::ostringstream oss2(&oa);
    bsl::ostream&      R2 = X.print(oss2, 1, 2);
    ASSERTV(BITS, &R2 == &oss2);
    ASSERTV(BITS, oss2.str(), exp2.str() == oss2.str());

    bsl::ostringstream oss3(&oa);
    X.print(oss3);
    ASSERTV(BITS, oss3.str(), "[\n    1\n    0\n" == oss3.str().substr(0, 14));

    bsl::ostringstream bad(&oa);
    bad.setstate(bsl::ios::badbit);
    X.print(bad);
    bad << X;
    ASSERTV(BITS, bad.str().empty());
}

template <int BITS>
void TestDriver<BITS>::testCase6()
{
    bslma::TestAllocator oa("object", veryVeryVeryVerbose);
    bslma::TestAllocator za("other",  veryVeryVeryVerbose);

    typedef bool (*OperatorPtr)(const Obj&, const Obj&);

    // Verify that the signatures and return types are standard.

    const OperatorPtr operatorEq = bdlsk::operator==;
    (void)operatorEq;

    const OperatorPtr operatorNe = bdlsk::operator!=;
    (void)operatorNe;

    for (int ti = 0; ti < NUM_SIZES; ++ti) {
        const bsl::size_t N1 = SIZES[ti];

        Obj   mX(N1, &oa);  const Obj& X = mX;
        Model mx(N1, 0, g_modelAllocator_p);
        fill(&mX, &mx, ti);

        for (int tj = 0; tj < NUM_SIZES; ++tj) {
            const bsl::size_t N2 = SIZES[tj];

            Obj   mY(N2, &za);  const Obj& Y = mY;
            Model my(N2, 0, g_modelAllocator_p);
            fill(&mY, &my, tj);

            bslma::TestAllocatorMonitor oam(&oa), zam(&za);

            const bool EXP = ti == tj;
            ASSERTV(BITS, ti, tj, EXP == (X == Y));
            ASSERTV(BITS, ti, tj, EXP == (Y == X));
            ASSERTV(BITS, ti, tj, !EXP == (X != Y));
            ASSERTV(BITS, ti, tj, !EXP == (Y != X));

            ASSERTV(BITS, ti, tj, oam.isTotalSame());
            ASSERTV(BITS, ti, tj, zam.isTotalSame());
        }

        // Change each counter in turn.

        for (bsl::size_t i = 0; i < N1; ++i) {
            Obj mY(X, &za);  const Obj& Y = mY;
            ASSERTV(BITS, i, X == Y);
            mY.set(i, X[i] ^ 1);
            ASSERTV(BITS, i, X != Y);
            ASSERTV(BITS, i, Y != X);
        }
    }
}

template <int BITS>
void TestDriver<BITS>::testCase7()
{
    bslma::TestAllocator oa("object", veryVeryVeryVerbose);
    bslma::TestAllocator za("source", veryVeryVeryVerbose);

    for (int ti = 0; ti < NUM_SIZES; ++ti) {
        const bsl::size_t N = SIZES[ti];

        Obj   mZ(N, &za);  const Obj& Z = mZ;
        Model model(N, 0, g_modelAllocator_p);
        fill(&mZ, &model, N);

        for (char cfg = 'a'; cfg <= 'b'; ++cfg) {
            bslma::TestAllocator         da("default", veryVeryVeryVerbose);
            bslma::DefaultAllocatorGuard dag(&da);

            bslma::TestAllocator& xa = 'a' == cfg ? da : oa;

            bslma::TestAllocatorMonitor zam(&za);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(xa) {

                Obj       *objPtr = 'a' == cfg
                                      ? new (xa) Obj(Z)
                                      : new (xa) Obj(Z, &oa);
                const Obj& X      = *objPtr;

                ASSERTV(BITS, N, cfg, Z == X);
                ASSERTV(BITS, N, cfg, matches(X, model));
                ASSERTV(BITS, N, cfg, matches(Z, model));
                ASSERTV(BITS, N, cfg, &xa == X.get_allocator());

                xa.deleteObject(objPtr);
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(BITS, N, cfg, 0 == xa.numBlocksInUse());
            ASSERTV(BITS, N, cfg, zam.isTotalSame());
        }
    }
}

template <int BITS>
void TestDriver<BITS>::testCase8()
{
    bslma::TestAllocator oa("object", veryVeryVeryVerbose);
    bslma::TestAllocator za("other",  veryVeryVeryVerbose);

    for (int ti = 0; ti < NUM_SIZES; ++ti) {
        for (int tj = 0; tj < NUM_SIZES; ++tj) {
            Obj   mX(SIZES[ti], &oa);  const Obj& X = mX;
            Obj   mY(SIZES[tj], &oa);  const Obj& Y = mY;
            Model mx(SIZES[ti], 0, g_modelAllocator_p);
            Model my(SIZES[tj], 0, g_modelAllocator_p);
            fill(&mX, &mx, ti);
            fill(&mY, &my, tj + 100);

            {
                bslma::TestAllocatorMonitor oam(&oa);

                mX.swap(mY);
                ASSERTV(BITS, ti, tj, matches(X, my) && matches(Y, mx));
                swap(mX, mY);
                ASSERTV(BITS, ti, tj, matches(X, mx) && matches(Y, my));

                mX.swap(mX);
                ASSERTV(BITS, ti, tj, matches(X, mx));
                swap(mY, mY);
                ASSERTV(BITS, ti, tj, matches(Y, my));

                ASSERTV(BITS, ti, tj, oam.isTotalSame());
            }

            Obj   mZ(SIZES[tj], &za);  const Obj& Z = mZ;
            Model mz(SIZES[tj], 0, g_modelAllocator_p);
            fill(&mZ, &mz, tj + 200);

            swap(mX, mZ);
            ASSERTV(BITS, ti, tj, matches(X, mz) && matches(Z, mx));
            ASSERTV(BITS, ti, tj, &oa == X.get_allocator());
            ASSERTV(BITS, ti, tj, &za == Z.get_allocator());
        }
    }

    // Negative testing.
    {
        bsls::AssertTestHandlerGuard hG;

        Obj mA(3, &oa);
        Obj mB(3, &oa);
        Obj mZ(3, &za);

        ASSERT_PASS(mA.swap(mB));
        ASSERT_FAIL(mA.swap(mZ));
    }
}

template <int BITS>
void TestDriver<BITS>::testCase9()
{
    bslma::TestAllocator oa("object", veryVeryVeryVerbose);
    bslma::TestAllocator za("other",  veryVeryVeryVerbose);

    for (int ti = 0; ti < NUM_SIZES; ++ti) {
        for (int tj = 0; tj < NUM_SIZES; ++tj) {
            Obj   mZ(SIZES[tj], &za);  const Obj& Z = mZ;
            Model mz(SIZES[tj], 0, g_modelAllocator_p);
            fill(&mZ, &mz, tj);

            Obj   mX(SIZES[ti], &oa);  const Obj& X = mX;
            Model mx(SIZES[ti], 0, g_modelAllocator_p);
            fill(&mX, &mx, ti + 50);

            bslma::TestAllocatorMonitor oam(&oa), zam(&za);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                ASSERTV(BITS, ti, tj, matches(X, mx));

                Obj *mR = &(mX = Z);
                ASSERTV(BITS, ti, tj, mR == &mX);
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(BITS, ti, tj, matches(X, mz));
            ASSERTV(BITS, ti, tj, matches(Z, mz));
            ASSERTV(BITS, ti, tj, &oa == X.get_allocator());
            ASSERTV(BITS, ti, tj, zam.isTotalSame());
            if (ti == tj) {
                ASSERTV(BITS, ti, tj, oam.isTotalSame());
            }

            // Self-assignment.

            bslma::TestAllocatorMonitor oam2(&oa);

            Obj *mR = &(mX = X);
            ASSERTV(BITS, ti, tj, mR == &mX);
            ASSERTV(BITS, ti, tj, matches(X, mz));
            ASSERTV(BITS, ti, tj, oam2.isTotalSame());
        }
    }
}

template <int BITS>
void TestDriver<BITS>::testCase10()
{
    bslma::TestAllocator oa("object", veryVeryVeryVerbose);
    bslma::TestAllocator za("other",  veryVeryVeryVerbose);

    for (int ti = 0; ti < NUM_SIZES; ++ti) {
        const bsl::size_t N = SIZES[ti];

        for (char cfg = 'a'; cfg <= 'c'; ++cfg) {
            Obj   mS(N, &oa);  const Obj& S = mS;
            Model model(N, 0, g_modelAllocator_p);
            fill(&mS, &model, N);

            bslma::TestAllocatorMonitor oam(&oa);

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
                    ASSERTV(BITS, N, matches(S, model));
                    objPtr = new (za) Obj(MoveUtil::move(mS), &za);
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
              } break;
            }
            const Obj& X = *objPtr;

            ASSERTV(BITS, N, cfg, matches(X, model));
            ASSERTV(BITS, N, cfg, oam.isTotalSame());
            if ('c' == cfg) {
                ASSERTV(BITS, N, cfg, &za == X.get_allocator());
                ASSERTV(BITS, N, cfg, matches(S, model));
            }
            else {
                ASSERTV(BITS, N, cfg, &oa == X.get_allocator());
                ASSERTV(BITS, N, cfg, 0 == S.size());
                ASSERTV(BITS, N, cfg, 0 == S.numBytes());
                ASSERTV(BITS, N, cfg, &oa == S.get_allocator());
                ASSERTV(BITS, N, cfg, Obj(&za) == S);
            }

            za.deleteObject(objPtr);
        }
    }
}

template <int BITS>
void TestDriver<BITS>::testCase11()
{
    bslma::TestAllocator oa("object", veryVeryVeryVerbose);
    bslma::TestAllocator za("other",  veryVeryVeryVerbose);

    for (int ti = 0; ti < NUM_SIZES; ++ti) {
        for (int tj = 0; tj < NUM_SIZES; ++tj) {
            Model mz(SIZES[tj], 0, g_modelAllocator_p);

            // Same allocator.
            {
                Obj   mX(SIZES[ti], &oa);  const Obj& X = mX;
                Obj   mS(SIZES[tj], &oa);  const Obj& S = mS;
                fill(&mS, &mz, tj);

                bslma::TestAllocatorMonitor oam(&oa);

                Obj *mR = &(mX = MoveUtil::move(mS));
                ASSERTV(BITS, ti, tj, mR == &mX);
                ASSERTV(BITS, ti, tj, matches(X, mz));
                ASSERTV(BITS, ti, tj, oam.isTotalSame());
                ASSERTV(BITS, ti, tj, 0 == S.size());
            }

            // Different allocators.
            {
                Obj   mX(SIZES[ti], &oa);  const Obj& X = mX;
                Model mx(SIZES[ti], 0, g_modelAllocator_p);
                fill(&mX, &mx, ti + 7);
                Obj   mS(SIZES[tj], &za);  const Obj& S = mS;
                fill(&mS, &mz, tj);

                bslma::TestAllocatorMonitor zam(&za);

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    ASSERTV(BITS, ti, tj, matches(X, mx));

                    Obj *mR = &(mX = MoveUtil::move(mS));
                    ASSERTV(BITS, ti, tj, mR == &mX);
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                ASSERTV(BITS, ti, tj, matches(X, mz));
                ASSERTV(BITS, ti, tj, matches(S, mz));
                ASSERTV(BITS, ti, tj, &oa == X.get_allocator());
                ASSERTV(BITS, ti, tj, zam.isTotalSame());
            }
        }
    }

    // Self-assignment.
    {
        Obj   mX(9, &oa);  const Obj& X = mX;
        Model mx(9, 0, g_modelAllocator_p);
        fill(&mX, &mx, 3);

        bslma::TestAllocatorMonitor oam(&oa);

        Obj *mR = &(mX = MoveUtil::move(mX));
        ASSERTV(BITS, mR == &mX);
        ASSERTV(BITS, matches(X, mx));
        ASSERTV(BITS, oam.isTotalSame());
    }
}

template <int BITS>
void TestDriver<BITS>::testCase12()
{
    bslma::TestAllocator oa("object", veryVeryVeryVerbose);

    for (int ti = 0; ti < NUM_SIZES; ++ti) {
        const bsl::size_t N = SIZES[ti];

        Obj   mX(N, &oa);  const Obj& X = mX;
        Model mx(N, 0, g_modelAllocator_p);
        fill(&mX, &mx, N + 1);

        Obj   mY(N, &oa);  const Obj& Y = mY;
        Model my(N, 0, g_modelAllocator_p);
        fill(&mY, &my, N + 2);

        bslma::TestAllocatorMonitor oam(&oa);

        // `raise`

        Uint64 state = N + 5;
        for (int k = 0; k < 4 * static_cast<int>(N); ++k) {
            const bsl::size_t I   = nextRandom(&state) % N;
            const Uint64      V   = randomValue(&state);
            const bool        EXP = mx[I] < V;

            ASSERTV(BITS, N, k, EXP == mX.raise(I, V));
            if (EXP) {
                mx[I] = V;
            }
            ASSERTV(BITS, N, k, matches(X, mx));
        }

        // `raiseAll`, including aliasing.

        mX.raiseAll(Y);
        for (bsl::size_t i = 0; i < N; ++i) {
            if (mx[i] < my[i]) {
                mx[i] = my[i];
            }
        }
        ASSERTV(BITS, N, matches(X, mx));
        ASSERTV(BITS, N, matches(Y, my));

        mX.raiseAll(X);
        ASSERTV(BITS, N, matches(X, mx));
        ASSERTV(BITS, N, oam.isTotalSame());
    }

    // Negative testing.
    {
        bsls::AssertTestHandlerGuard hG;

        Obj       mX(5, &oa);
        const Obj Y5(5, &oa);
        const Obj Y6(6, &oa);

        ASSERT_SAFE_PASS(mX.raise(4, Obj::maxValue()));
        ASSERT_SAFE_FAIL(mX.raise(5, 0));
        if (BITS < 64) {
            ASSERT_SAFE_FAIL(mX.raise(0, Obj::maxValue() + 1));
        }
        ASSERT_PASS(mX.raiseAll(Y5));
        ASSERT_FAIL(mX.raiseAll(Y6));
    }
}

template <int BITS>
void TestDriver<BITS>::testCase13()
{
    bslma::TestAllocator oa("object", veryVeryVeryVerbose);

    const Uint64 MAX = Obj::maxValue();

    for (int ti = 0; ti < NUM_SIZES; ++ti) {
        const bsl::size_t N = SIZES[ti];

        Obj   mX(N, &oa);  const Obj& X = mX;
        Obj   mY(N, &oa);  const Obj& Y = mY;
        Model mx(N, 0, g_modelAllocator_p);
        Model my(N, 0, g_modelAllocator_p);
        fill(&mX, &mx, N + 11);
        fill(&mY, &my, N + 12);

        bslma::TestAllocatorMonitor oam(&oa);

        mX.addAll(Y);
        for (bsl::size_t i = 0; i < N; ++i) {
            mx[i] = my[i] >= MAX - mx[i] ? MAX : mx[i] + my[i];
        }
        ASSERTV(BITS, N, matches(X, mx));
        ASSERTV(BITS, N, matches(Y, my));

        // Aliasing: double every counter.

        mY.addAll(Y);
        for (bsl::size_t i = 0; i < N; ++i) {
            my[i] = my[i] >= MAX - my[i] ? MAX : 2 * my[i];
        }
        ASSERTV(BITS, N, matches(Y, my));
        ASSERTV(BITS, N, oam.isTotalSame());
    }

    // Negative testing.
    {
        bsls::AssertTestHandlerGuard hG;

        Obj       mX(5, &oa);
        const Obj Y5(5, &oa);
        const Obj Y4(4, &oa);

        ASSERT_PASS(mX.addAll(Y5));
        ASSERT_FAIL(mX.addAll(Y4));
    }
}

template <int BITS>
void TestDriver<BITS>::testCase14()
{
    bslma::TestAllocator oa("object", veryVeryVeryVerbose);

    for (int ti = 0; ti < NUM_SIZES; ++ti) {
        const bsl::size_t N = SIZES[ti];

        Obj   mX(N, &oa);  const Obj& X = mX;
        Model mx(N, 0, g_modelAllocator_p);
        fill(&mX, &mx, N + 21);

        bslma::TestAllocatorMonitor oam(&oa);

        // `halveAll` (exercising `halfMask`), repeatedly until all are 0.

        for (int k = 0; k <= BITS; ++k) {
            mX.halveAll();
            for (bsl::size_t i = 0; i < N; ++i) {
                mx[i] >>= 1;
            }
            ASSERTV(BITS, N, k, matches(X, mx));
        }
        ASSERTV(BITS, N, Obj(N, &oa) == X);

        // `reset`

        fill(&mX, &mx, N + 22);
        mX.reset();
        ASSERTV(BITS, N, N == X.size());
        ASSERTV(BITS, N, Obj(N, &oa) == X);
        ASSERTV(BITS, N, oam.isInUseSame());
    }
}

template <int BITS>
void TestDriver<BITS>::testCase15()
{
    typedef typename Obj::word_type Word;

    bslma::TestAllocator oa("object", veryVeryVeryVerbose);

    const Uint64 MAX = Obj::maxValue();

    for (int ti = 0; ti < NUM_SIZES; ++ti) {
        const bsl::size_t N = SIZES[ti];

        Obj   mX(N, &oa);  const Obj& X = mX;
        Model mx(N, 0, g_modelAllocator_p);
        fill(&mX, &mx, N + 31);

        Obj   mY(N, &oa);  const Obj& Y = mY;
        Model my(N, 0, g_modelAllocator_p);
        fill(&mY, &my, N + 33);

        bslma::TestAllocatorMonitor oam(&oa);

        // `subtract`: a saturated counter is unchanged; otherwise subtract
        // at most the current value.

        Uint64 state = N + 32;
        for (int k = 0; k < 4 * static_cast<int>(N); ++k) {
            const bsl::size_t I     = nextRandom(&state) % N;
            const Uint64      R     = nextRandom(&state);
            const Uint64      DELTA = MAX == mx[I] ? (k % 2 ? ~Uint64(0) : 1)
                                    : 0 == mx[I]   ? 0
                                    :                R % (mx[I] + 1);
            const Uint64      EXP   = MAX == mx[I] ? MAX : mx[I] - DELTA;

            ASSERTV(BITS, N, k, EXP == mX.subtract(I, DELTA));
            mx[I] = EXP;
            ASSERTV(BITS, N, k, matches(X, mx));
        }

        // `numWords`, `data` (const and non-const): the layout is as
        // documented.

        const int PER_WORD = Obj::k_COUNTERS_PER_WORD;

        ASSERTV(BITS, N, X.numWords() * sizeof(Word) == X.numBytes());
        ASSERTV(BITS, N, (N + PER_WORD - 1) / PER_WORD == X.numWords());
        ASSERTV(BITS, N, (0 == N) == (0 == X.data()));
        ASSERTV(BITS, N, X.data() == mX.data());

        for (bsl::size_t i = 0; i < N; ++i) {
            const int    SHIFT = static_cast<int>(i % PER_WORD) * BITS;
            const Uint64 WORD  = X.data()[i / PER_WORD];
            ASSERTV(BITS, N, i, mx[i] == ((WORD >> SHIFT) & MAX));
        }

        // Writing a word (here, the bitwise OR of a word with itself and
        // with the word of another array) is reflected by the accessors.

        for (bsl::size_t w = 0; w < X.numWords(); ++w) {
            mX.data()[w] = static_cast<Word>(X.data()[w] | Y.data()[w]);
        }
        for (bsl::size_t i = 0; i < N; ++i) {
            ASSERTV(BITS, N, i, (mx[i] | my[i]) == X[i]);
        }
        ASSERTV(BITS, N, oam.isTotalSame());
    }

    // Negative testing.
    {
        bsls::AssertTestHandlerGuard hG;

        Obj mX(5, &oa);
        mX.set(0, 1);
        mX.set(1, MAX);

        ASSERT_SAFE_PASS(mX.subtract(2, 0));
        ASSERT_SAFE_FAIL(mX.subtract(2, 1));
        ASSERT_SAFE_PASS(mX.subtract(0, 1));
        ASSERT_SAFE_PASS(mX.subtract(1, ~Uint64(0)));
        ASSERT_SAFE_FAIL(mX.subtract(5, 0));
    }
}

}  // close unnamed namespace

// ============================================================================
//                            MAIN PROGRAM
// ----------------------------------------------------------------------------

int main(int argc, char *argv[])
{
    int test            = argc > 1 ? bsl::atoi(argv[1]) : 0;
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

    bslma::TestAllocator modelAllocator("model", veryVeryVeryVerbose);
    g_modelAllocator_p = &modelAllocator;

    switch (test) { case 0:  // Zero is always the leading case.
      case 16: {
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
///Example 1: Counting Small Events Compactly
/// - - - - - - - - - - - - - - - - - - - - -
// Suppose we want to count, for each of one million slots, how many times
// the slot was hit, but only need to distinguish counts up to 15 (e.g., to
// estimate the popularity of cache entries), so 4 bits per slot suffice.
//
// First, we create an array of one million 4-bit counters, all 0:
// ```
        bslma::TestAllocator oa("object");

        bdlsk::PackedCounterArray<4> hits(1000000, &oa);

        ASSERT(1000000 == hits.size());
        ASSERT(15      == hits.maxValue());
        ASSERT(500000  == hits.numBytes());
// ```
// Then, we record some hits, observing that a counter saturates at 15:
// ```
        ASSERT(1  == hits.add(42, 1));
        ASSERT(11 == hits.add(42, 10));
        ASSERT(15 == hits.add(42, 10));
        ASSERT(15 == hits[42]);
        ASSERT(0  == hits[43]);
// ```
// Next, we raise another counter to at least 7, which has an effect only if
// the counter is smaller:
// ```
        ASSERT(true  == hits.raise(43, 7));
        ASSERT(false == hits.raise(43, 5));
        ASSERT(7     == hits[43]);
// ```
// Then, we subtract 1 from both counters, observing that the saturated
// counter is unchanged, because its true count is unknown:
// ```
        ASSERT(15 == hits.subtract(42, 1));
        ASSERT(6  == hits.subtract(43, 1));
// ```
// Finally, we age all the counts by halving them:
// ```
        hits.halveAll();
        ASSERT(7 == hits[42]);
        ASSERT(3 == hits[43]);
// ```
      } break;
      case 15: {
        // --------------------------------------------------------------------
        // SUBTRACT AND WORD ACCESS
        //
        // Concerns:
        // 1. `subtract` subtracts the delta from an unsaturated counter,
        //    leaves a saturated counter unchanged (for any delta), returns
        //    the new value, and leaves the other counters unchanged.
        //
        // 2. `numWords` is `ceil(size() / k_COUNTERS_PER_WORD)`, and `data`
        //    (both overloads) returns the storage words, laid out as
        //    documented, or 0 for an empty array.
        //
        // 3. Writing words through `data()` (e.g., a bitwise OR) is reflected
        //    by `operator[]`.
        //
        // 4. Nothing allocates.
        //
        // 5. Precondition violations (subtracting more than an unsaturated
        //    counter holds, an index out of range) are detected.
        //
        // Plan:
        // 1. For every width and size, apply pseudo-random subtractions and
        //    compare with a model.  (C-1,4)
        //
        // 2. Decode every counter from the words, and OR the words of two
        //    arrays.  (C-2..4)
        //
        // 3. Verify defensive checks with `bsls::AssertTestHandlerGuard`.
        //    (C-5)
        //
        // Testing:
        //   uint64_t subtract(size_t index, uint64_t delta);
        //   word_type *data();
        //   const word_type *data() const;
        //   size_t numWords() const;
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "SUBTRACT AND WORD ACCESS" << endl
                          << "========================" << endl;

        RUN_EACH_WIDTH(testCase15);
      } break;
      case 14: {
        // --------------------------------------------------------------------
        // HALVE ALL AND RESET
        //
        // Concerns:
        // 1. `halveAll` divides every counter by 2, rounding down, for every
        //    width (exercising `halfMask`), and repeated halving reaches 0.
        //
        // 2. `reset` sets every counter to 0 and keeps the size and memory.
        //
        // 3. Neither allocates.
        //
        // Plan:
        // 1. For each width and size, fill with pseudo-random values, halve
        //    `BITS + 1` times, and compare with a model.  (C-1,3)
        //
        // 2. Reset and compare with a fresh array.  (C-2,3)
        //
        // Testing:
        //   void halveAll();
        //   void reset();
        //   static uint64_t halfMask();
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "HALVE ALL AND RESET" << endl
                          << "===================" << endl;

        RUN_EACH_WIDTH(testCase14);
      } break;
      case 13: {
        // --------------------------------------------------------------------
        // ADD ALL
        //
        // Concerns:
        // 1. `addAll` adds the corresponding counters, saturating, and leaves
        //    the other array unchanged.
        //
        // 2. Aliasing: `x.addAll(x)` doubles every counter (saturating).
        //
        // 3. It does not allocate.
        //
        // 4. Arrays of different sizes are detected.
        //
        // Plan:
        // 1. Compare with a model for every width and size.  (C-1..3)
        //
        // 2. Verify defensive checks with `bsls::AssertTestHandlerGuard`.
        //    (C-4)
        //
        // Testing:
        //   void addAll(const PackedCounterArray& other);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "ADD ALL" << endl
                          << "=======" << endl;

        RUN_EACH_WIDTH(testCase13);
      } break;
      case 12: {
        // --------------------------------------------------------------------
        // RAISE AND RAISE ALL
        //
        // Concerns:
        // 1. `raise` sets the counter to the maximum of its value and the
        //    argument, returns `true` if and only if the counter changed, and
        //    leaves the other counters unchanged.
        //
        // 2. `raiseAll` takes the element-wise maximum; `x.raiseAll(x)`
        //    changes nothing.
        //
        // 3. Neither allocates.
        //
        // 4. Precondition violations are detected.
        //
        // Plan:
        // 1. Compare with a model for every width and size.  (C-1..3)
        //
        // 2. Verify defensive checks with `bsls::AssertTestHandlerGuard`.
        //    (C-4)
        //
        // Testing:
        //   bool raise(size_t index, uint64_t value);
        //   void raiseAll(const PackedCounterArray& other);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "RAISE AND RAISE ALL" << endl
                          << "===================" << endl;

        RUN_EACH_WIDTH(testCase12);
      } break;
      case 11: {
        // --------------------------------------------------------------------
        // MOVE-ASSIGNMENT OPERATOR
        //
        // Concerns:
        // 1. The target gets the value of the source and keeps its allocator.
        //
        // 2. With the same allocator, nothing is allocated and the source is
        //    left empty.
        //
        // 3. With different allocators, the source is unchanged and the
        //    operation is exception-neutral with the strong guarantee.
        //
        // 4. Self-assignment is a no-op; a reference to `*this` is returned.
        //
        // Plan:
        // 1. For every width and all pairs of sizes, move-assign in both
        //    configurations and verify.  (C-1..4)
        //
        // Testing:
        //   PackedCounterArray& operator=(MovableRef<PackedCounterArray> rhs);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "MOVE-ASSIGNMENT OPERATOR" << endl
                          << "========================" << endl;

        RUN_EACH_WIDTH(testCase11);
      } break;
      case 10: {
        // --------------------------------------------------------------------
        // MOVE CONSTRUCTORS
        //
        // Concerns:
        // 1. The new object has the value of the source.
        //
        // 2. Without an allocator, or with the same allocator, nothing is
        //    allocated and the source is left empty (like a
        //    default-constructed array).
        //
        // 3. With a different allocator, the source is unchanged and the
        //    operation is exception-neutral.
        //
        // Plan:
        // 1. For every width and size, move-construct in each configuration
        //    and verify.  (C-1..3)
        //
        // Testing:
        //   PackedCounterArray(MovableRef<PackedCounterArray> original);
        //   PackedCounterArray(MovableRef<PackedCounterArray> o, const A& a);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "MOVE CONSTRUCTORS" << endl
                          << "=================" << endl;

        RUN_EACH_WIDTH(testCase10);
      } break;
      case 9: {
        // --------------------------------------------------------------------
        // COPY-ASSIGNMENT OPERATOR
        //
        // Concerns:
        // 1. The target gets the value of the source, which is unchanged, and
        //    keeps its allocator.
        //
        // 2. Nothing is allocated if the sizes are equal; otherwise memory
        //    comes from the target's allocator, with the strong guarantee.
        //
        // 3. Self-assignment is a no-op; a reference to `*this` is returned.
        //
        // Plan:
        // 1. For every width and all pairs of sizes, assign inside
        //    `BSLMA_TESTALLOCATOR_EXCEPTION_TEST_*` and verify.  (C-1..3)
        //
        // Testing:
        //   PackedCounterArray& operator=(const PackedCounterArray& rhs);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "COPY-ASSIGNMENT OPERATOR" << endl
                          << "========================" << endl;

        RUN_EACH_WIDTH(testCase9);
      } break;
      case 8: {
        // --------------------------------------------------------------------
        // SWAP MEMBER AND FREE FUNCTIONS
        //
        // Concerns:
        // 1. Both functions exchange the values of two objects with the same
        //    allocator without allocating; self-swap is a no-op.
        //
        // 2. The free function works with different allocators.
        //
        // 3. The member function asserts that the allocators are the same.
        //
        // Plan:
        // 1. For every width and all pairs of sizes, swap and verify.
        //    (C-1,2)
        //
        // 2. Verify defensive checks with `bsls::AssertTestHandlerGuard`.
        //    (C-3)
        //
        // Testing:
        //   void swap(PackedCounterArray& other);
        //   void swap(PackedCounterArray& a, PackedCounterArray& b);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "SWAP MEMBER AND FREE FUNCTIONS" << endl
                          << "==============================" << endl;

        RUN_EACH_WIDTH(testCase8);
      } break;
      case 7: {
        // --------------------------------------------------------------------
        // COPY CONSTRUCTOR
        //
        // Concerns:
        // 1. The copy has the value of the source, which is unchanged.
        //
        // 2. The allocator is the one specified or the default allocator.
        //
        // 3. The constructor is exception-neutral.
        //
        // Plan:
        // 1. For every width and size, copy inside
        //    `BSLMA_TESTALLOCATOR_EXCEPTION_TEST_*` and verify.  (C-1..3)
        //
        // Testing:
        //   PackedCounterArray(const PackedCounterArray& o, const A& a = {});
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "COPY CONSTRUCTOR" << endl
                          << "================" << endl;

        RUN_EACH_WIDTH(testCase7);
      } break;
      case 6: {
        // --------------------------------------------------------------------
        // EQUALITY-COMPARISON OPERATORS
        //
        // Concerns:
        // 1. Two arrays are equal if and only if they have the same size and
        //    the same counters; the allocator is not salient.
        //
        // 2. A difference in any single counter is detected.
        //
        // 3. The operators are symmetric and do not allocate.
        //
        // Plan:
        // 1. Compare all pairs of arrays of distinct sizes and values, and
        //    copies differing in one counter, for every width.  (C-1..3)
        //
        // Testing:
        //   bool operator==(const Obj& lhs, const Obj& rhs);
        //   bool operator!=(const Obj& lhs, const Obj& rhs);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "EQUALITY-COMPARISON OPERATORS" << endl
                          << "=============================" << endl;

        RUN_EACH_WIDTH(testCase6);
      } break;
      case 5: {
        // --------------------------------------------------------------------
        // PRINT AND OUTPUT OPERATOR
        //
        // Concerns:
        // 1. `print` and `operator<<` write every counter, honoring the
        //    formatting arguments, and return the stream.
        //
        // 2. Nothing is written to a bad stream.
        //
        // Plan:
        // 1. Print a 3-counter array for every width and compare with the
        //    expected output.  (C-1,2)
        //
        // Testing:
        //   ostream& print(ostream& stream, int level = 0, int sPL = 4) const;
        //   ostream& operator<<(ostream&, const PackedCounterArray&);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "PRINT AND OUTPUT OPERATOR" << endl
                          << "=========================" << endl;

        RUN_EACH_WIDTH(testCase5);
      } break;
      case 4: {
        // --------------------------------------------------------------------
        // ADD
        //
        // Concerns:
        // 1. `add` adds the delta, saturating at `maxValue()` (including for
        //    deltas of `~0`), returns the new value, and leaves the other
        //    counters unchanged.
        //
        // 2. It does not allocate.
        //
        // 3. Precondition violations are detected.
        //
        // Plan:
        // 1. Apply pseudo-random additions and compare with a model, for every
        //    width and size.  (C-1,2)
        //
        // 2. Verify defensive checks with `bsls::AssertTestHandlerGuard`.
        //    (C-3)
        //
        // Testing:
        //   uint64_t add(size_t index, uint64_t delta);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "ADD" << endl
                          << "===" << endl;

        RUN_EACH_WIDTH(testCase4);
      } break;
      case 3: {
        // --------------------------------------------------------------------
        // BASIC ACCESSORS
        //
        // Concerns:
        // 1. `maxValue` is `2^BITS - 1`.
        //
        // 2. `PackedCounterArray_Word<BITS>::Type` has `BITS` bits for
        //    `BITS` in {8, 16, 32}, and 64 bits otherwise, and
        //    `k_COUNTERS_PER_WORD` is the number of counters per word.
        //
        // 3. `size`, `numBytes` (exercising `numWordsFor`), and
        //    `get_allocator` return the expected values without allocating.
        //
        // Plan:
        // 1. Compare with values computed independently, for every width and
        //    size.  (C-1..3)
        //
        // Testing:
        //   static uint64_t maxValue();
        //   size_t numBytes() const;
        //   size_t size() const;
        //   allocator_type get_allocator() const;
        //   static size_t numWordsFor(size_t numCounters);
        //   CONCERN: `PackedCounterArray_Word` selects the documented types.
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "BASIC ACCESSORS" << endl
                          << "===============" << endl;

        BSLMF_ASSERT((bsl::is_same<bdlsk::PackedCounterArray_Word<8>::Type,
                                   bsl::uint8_t>::value));
        BSLMF_ASSERT((bsl::is_same<bdlsk::PackedCounterArray_Word<16>::Type,
                                   bsl::uint16_t>::value));
        BSLMF_ASSERT((bsl::is_same<bdlsk::PackedCounterArray_Word<32>::Type,
                                   bsl::uint32_t>::value));
        BSLMF_ASSERT((bsl::is_same<bdlsk::PackedCounterArray_Word<64>::Type,
                                   bsl::uint64_t>::value));
        BSLMF_ASSERT((bsl::is_same<bdlsk::PackedCounterArray_Word<6>::Type,
                                   bsl::uint64_t>::value));

        RUN_EACH_WIDTH(testCase3);
      } break;
      case 2: {
        // --------------------------------------------------------------------
        // PRIMARY MANIPULATORS (BOOTSTRAP)
        //
        // Concerns:
        // 1. The constructors create an array of the specified size (0 by
        //    default), all counters 0, using the specified or the default
        //    allocator, and allocate exactly `numBytes()` bytes in one block
        //    (none for an empty array).
        //
        // 2. The sized constructor is exception-neutral.
        //
        // 3. `set` writes one counter (exercising `shiftOf`) without changing
        //    any other, including across word boundaries, and `operator[]`
        //    reads it back.
        //
        // 4. The destructor releases all memory.
        //
        // 5. Precondition violations are detected.
        //
        // 6. Traits and nested constants are as documented.
        //
        // Plan:
        // 1. For every width, size, and allocator configuration, create an
        //    array, verify it, set every counter in turn verifying all
        //    counters, then destroy it.  (C-1..4)
        //
        // 2. Verify defensive checks with `bsls::AssertTestHandlerGuard`.
        //    (C-5)
        //
        // 3. Use `BSLMF_ASSERT`.  (C-6)
        //
        // Testing:
        //   PackedCounterArray();
        //   explicit PackedCounterArray(const A& a);
        //   explicit PackedCounterArray(size_t numCounters, const A& a = {});
        //   ~PackedCounterArray();
        //   void set(size_t index, uint64_t value);
        //   uint64_t operator[](size_t index) const;
        //   static int shiftOf(size_t index);
        //   CONCERN: Traits and nested constants are as documented.
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "PRIMARY MANIPULATORS (BOOTSTRAP)" << endl
                          << "================================" << endl;

        RUN_EACH_WIDTH(testCase2);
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
        // 1. Create arrays, set, add, copy, compare, and halve, for every
        //    width.  (C-1)
        //
        // Testing:
        //   BREATHING TEST
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "BREATHING TEST" << endl
                          << "==============" << endl;

        RUN_EACH_WIDTH(testCase1);
      } break;
      case -1: {
        // --------------------------------------------------------------------
        // PERFORMANCE TEST
        //   Compare random reads and saturating additions of packed counters
        //   of several widths with a plain array and `bdlc::PackedIntArray`.
        //
        // Concerns:
        // 1. Report the time per read and per `add` for 4-, 6-, 8-, 16-, and
        //    32-bit counters, for arrays that fit in the cache and arrays
        //    that do not.
        //
        // Plan:
        // 1. For 2^14 and 2^24 counters, time 2^25 random reads and adds of
        //    each kind, and print the results.  (C-1)
        //
        // Testing:
        //   PERFORMANCE TEST
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "PERFORMANCE TEST" << endl
                          << "================" << endl;

        bslma::NewDeleteAllocator    nda;
        bslma::DefaultAllocatorGuard dag(&nda);

        const bsl::size_t NUM_OPS = 1 << 25;

        for (bsl::size_t n = 1 << 14; n <= (1 << 24); n <<= 10) {
            bsl::vector<bsl::size_t> indices(NUM_OPS);
            Uint64                   state = n;
            for (bsl::size_t i = 0; i < NUM_OPS; ++i) {
                indices[i] = nextRandom(&state) % n;
            }

            bsl::printf("n=%llu\n", static_cast<unsigned long long>(n));

#define BENCH_PACKED(B)                                                       \
            {                                                                 \
                bdlsk::PackedCounterArray<B> a(n);                            \
                bsls::Stopwatch              t;                               \
                t.start();                                                    \
                for (bsl::size_t i = 0; i < NUM_OPS; ++i) {                   \
                    a.add(indices[i], 1);                                     \
                }                                                             \
                t.stop();                                                     \
                const double addNs = t.elapsedTime() * 1e9 / NUM_OPS;         \
                Uint64       sum   = 0;                                       \
                t.reset();                                                    \
                t.start();                                                    \
                for (bsl::size_t i = 0; i < NUM_OPS; ++i) {                   \
                    sum += a[indices[i]];                                     \
                }                                                             \
                t.stop();                                                     \
                bsl::printf("    %2d-bit packed: add %5.2f ns,"            \
                            " read %5.2f ns, %llu bytes [%llu]\n",            \
                            B, addNs, t.elapsedTime() * 1e9 / NUM_OPS,        \
                            static_cast<unsigned long long>(a.numBytes()),    \
                            static_cast<unsigned long long>(sum % 10));       \
            }

            BENCH_PACKED(4)
            BENCH_PACKED(6)
            BENCH_PACKED(8)
            BENCH_PACKED(16)
            BENCH_PACKED(32)
#undef BENCH_PACKED

            {
                bsl::vector<bsl::uint32_t> a(n, 0);
                bsls::Stopwatch            t;
                t.start();
                for (bsl::size_t i = 0; i < NUM_OPS; ++i) {
                    bsl::uint32_t& c = a[indices[i]];
                    if (c != 0xffffffffU) {
                        ++c;
                    }
                }
                t.stop();
                const double addNs = t.elapsedTime() * 1e9 / NUM_OPS;
                Uint64       sum   = 0;
                t.reset();
                t.start();
                for (bsl::size_t i = 0; i < NUM_OPS; ++i) {
                    sum += a[indices[i]];
                }
                t.stop();
                bsl::printf("    vector<uint32_t>: add %5.2f ns,"
                            " read %5.2f ns [%llu]\n",
                            addNs, t.elapsedTime() * 1e9 / NUM_OPS,
                            static_cast<unsigned long long>(sum % 10));
            }
            {
                bdlc::PackedIntArray<bsl::uint64_t> a;
                a.resize(n);
                bsls::Stopwatch t;
                Uint64          sum = 0;
                t.start();
                for (bsl::size_t i = 0; i < NUM_OPS; ++i) {
                    sum += a[indices[i]];
                }
                t.stop();
                bsl::printf("    bdlc::PackedIntArray: read %5.2f ns [%llu]\n",
                            t.elapsedTime() * 1e9 / NUM_OPS,
                            static_cast<unsigned long long>(sum % 10));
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
