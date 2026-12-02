// bdlc_ringbuffer.t.cpp                                              -*-C++-*-

#include <bdlc_ringbuffer.h>

#include <bslalg_hasstliterators.h>

#include <bslim_testutil.h>

#include <bslma_allocator.h>
#include <bslma_default.h>
#include <bslma_defaultallocatorguard.h>
#include <bslma_destructionutil.h>
#include <bslma_newdeleteallocator.h>
#include <bslma_testallocator.h>
#include <bslma_testallocatormonitor.h>
#include <bslma_usesbslmaallocator.h>

#include <bslmf_assert.h>
#include <bslmf_isbitwisemoveable.h>
#include <bslmf_issame.h>
#include <bslmf_movableref.h>

#include <bsls_asserttest.h>
#include <bsls_objectbuffer.h>
#include <bsls_stopwatch.h>
#include <bsls_types.h>
#include <bsls_util.h>

#include <bsltf_alloctesttype.h>
#include <bsltf_argumenttype.h>
#include <bsltf_copymovestate.h>
#include <bsltf_emplacabletesttype.h>
#include <bsltf_moveonlyalloctesttype.h>
#include <bsltf_nonassignabletesttype.h>
#include <bsltf_nondefaultconstructibletesttype.h>
#include <bsltf_templatetestfacility.h>
#include <bsltf_wellbehavedmoveonlyalloctesttype.h>

#include <bsl_cstdio.h>
#include <bsl_cstdlib.h>
#include <bsl_cstring.h>
#include <bsl_deque.h>
#include <bsl_iostream.h>
#include <bsl_iterator.h>
#include <bsl_sstream.h>
#include <bsl_string.h>
#include <bsl_vector.h>

using namespace BloombergLP;
using namespace bsl;

// ============================================================================
//                             TEST PLAN
// ----------------------------------------------------------------------------
//                              Overview
//                              --------
// The component under test defines a value-semantic, allocator-aware
// container, `bdlc::RingBuffer`, implementing a circular buffer with a
// run-time overflow policy, and an enumeration namespace,
// `bdlc::RingBufferOverflowPolicy`.  The general concerns are correctness of
// the circular indexing (in particular when the elements wrap around the end
// of the storage), the behavior of each overflow policy, allocator use,
// exception safety, and aliasing.
//
// Most test cases are implemented as static member functions of the
// `TestDriver` class template and are run over a large set of `bsltf` element
// types (allocating, bitwise-movable, non-assignable,
// non-default-constructible, and (where applicable) move-only types).  A
// simple model of the container (a string of element identifiers plus a
// capacity) is used to compute expected results.
//
// Primary Manipulators:
//  - `push_back(MovableRef<VALUE>)`
//  - `push_front(MovableRef<VALUE>)`
//  - `pop_back`
//  - `pop_front`
//  - `clear`
//
// Basic Accessors:
//  - `operator[](size_type) const`
//  - `size`
//  - `capacity`
//  - `overflowPolicy`
//  - `get_allocator`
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
// [ 5] const char *RingBufferOverflowPolicy::toAscii(Enum value);
//
// CREATORS
// [ 2] RingBuffer();
// [ 2] RingBuffer(const allocator_type& allocator);
// [ 2] RingBuffer(size_type, Policy::Enum, const allocator_type& = {});
// [ 7] RingBuffer(const RingBuffer&, const allocator_type& = {});
// [11] RingBuffer(MovableRef<RingBuffer> original);
// [12] RingBuffer(MovableRef<RingBuffer>, const allocator_type&);
// [19] RingBuffer(initializer_list<VALUE>, const allocator_type& = {});
// [ 2] ~RingBuffer();
//
// MANIPULATORS
// [ 9] RingBuffer& operator=(const RingBuffer& rhs);
// [13] RingBuffer& operator=(MovableRef<RingBuffer> rhs);
// [16] reference operator[](size_type index);
// [16] reference back();
// [18] iterator begin();
// [ 2] void clear();
// [21] int emplace_back(ARGS&&... arguments);
// [21] int emplace_front(ARGS&&... arguments);
// [18] iterator end();
// [16] reference front();
// [ 2] void pop_back();
// [ 2] void pop_front();
// [14] int push_back(const VALUE& value);
// [ 2] int push_back(MovableRef<VALUE> value);
// [14] int push_front(const VALUE& value);
// [ 2] int push_front(MovableRef<VALUE> value);
// [18] reverse_iterator rbegin();
// [18] reverse_iterator rend();
// [17] void reserve(size_type newCapacity);
// [ 8] void swap(RingBuffer& other);
//
// ACCESSORS
// [ 4] const_reference operator[](size_type index) const;
// [ 4] const_reference back() const;
// [18] const_iterator begin() const;
// [18] const_iterator cbegin() const;
// [ 4] size_type capacity() const;
// [18] const_iterator end() const;
// [18] const_iterator cend() const;
// [18] const_reverse_iterator crbegin() const;
// [18] const_reverse_iterator rbegin() const;
// [18] const_reverse_iterator crend() const;
// [18] const_reverse_iterator rend() const;
// [ 4] bool empty() const;
// [ 4] const_reference front() const;
// [ 4] bool full() const;
// [ 4] allocator_type get_allocator() const;
// [ 4] RingBufferOverflowPolicy::Enum overflowPolicy() const;
// [ 5] ostream& print(ostream& s, int level = 0, int sPL = 4) const;
// [ 4] size_type size() const;
//
// FREE OPERATORS
// [ 6] bool operator==(const RingBuffer&, const RingBuffer&);
// [ 6] bool operator!=(const RingBuffer&, const RingBuffer&);
// [ 5] ostream& operator<<(ostream&, const RingBuffer&);
//
// FREE FUNCTIONS
// [ 8] void swap(RingBuffer&, RingBuffer&);
// ----------------------------------------------------------------------------
// [ 1] BREATHING TEST
// [22] USAGE EXAMPLE
// [ 3] RingBuffer& gg(RingBuffer *object, const char *spec);
// [ 3] int ggg(RingBuffer *object, const char *spec, bool verbose);
// [10] BDEX STREAMING (not applicable)
// [14] CONCERN: wrap-around at every offset for each policy
// [14] CONCERN: an evicted element is destroyed exactly once
// [14] CONCERN: pushing an element of the buffer itself (aliasing)
// [15] CONCERN: `push_*(MovableRef)` supports move-only types
// [17] CONCERN: growth while wrapped is exception neutral
// [20] CONCERN: `RingBuffer` has the necessary type traits
// [21] CONCERN: emplacing an element of the buffer itself (aliasing)
// [-1] PERFORMANCE TEST: comparison with `bsl::deque`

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

typedef bdlc::RingBufferOverflowPolicy Policy;
typedef bslmf::MovableRefUtil          MoveUtil;
typedef bsltf::TemplateTestFacility    TTF;

const Policy::Enum GROW      = Policy::e_GROW;
const Policy::Enum SATURATE  = Policy::e_SATURATE;
const Policy::Enum OVERWRITE = Policy::e_OVERWRITE;

const Policy::Enum POLICIES[] = { GROW, SATURATE, OVERWRITE };
const int          NUM_POLICIES = sizeof POLICIES / sizeof *POLICIES;

/// Element types that are copy-insertable.
#define TEST_TYPES_COPYABLE                                                   \
        BSLTF_TEMPLATETESTFACILITY_TEST_TYPES_REGULAR,                        \
        bsltf::NonAssignableTestType,                                         \
        bsltf::NonDefaultConstructibleTestType

/// Element types that are move-insertable, including move-only types.
#define TEST_TYPES_MOVABLE                                                    \
        TEST_TYPES_COPYABLE,                                                  \
        bsltf::MoveOnlyAllocTestType,                                         \
        bsltf::WellBehavedMoveOnlyAllocTestType

/// This `struct` describes a row of the default test table: a ring buffer
/// created with `d_capacity` and `d_policy`, to which `d_spec` is applied
/// using `gg`, has the value `d_result` and capacity `d_expCapacity`.
struct DefaultDataRow {
    int           d_line;         // source line number
    bsl::size_t   d_capacity;     // capacity at construction
    Policy::Enum  d_policy;       // overflow policy
    const char   *d_spec;         // `gg` specification
    const char   *d_result;       // expected element identifiers
    bsl::size_t   d_expCapacity;  // expected capacity after `gg`
};

static const DefaultDataRow DEFAULT_DATA[] = {
    //LINE CAP  POLICY      SPEC              RESULT    EXP_CAP
    //---- ---  ---------   ---------------   --------  -------
    { L_,  0,   GROW,       "",               "",       0 },
    { L_,  0,   SATURATE,   "AB",             "",       0 },
    { L_,  0,   GROW,       "A",              "A",      1 },
    { L_,  1,   SATURATE,   "A",              "A",      1 },
    { L_,  1,   OVERWRITE,  "ABC",            "C",      1 },
    { L_,  2,   OVERWRITE,  "ABC",            "BC",     2 },
    { L_,  3,   GROW,       "AB<CD",          "BCD",    3 },
    { L_,  3,   SATURATE,   "ABCD",           "ABC",    3 },
    { L_,  4,   OVERWRITE,  "ABCDEF",         "CDEF",   4 },
    { L_,  5,   GROW,       "abc",            "CBA",    5 },
    { L_,  4,   GROW,       "ABCDE",          "ABCDE",  8 },
    { L_,  5,   SATURATE,   "AB<<CDEFG",      "CDEFG",  5 },
    { L_,  3,   OVERWRITE,  "ABCDEFGH>",      "FG",     3 },
    { L_,  6,   GROW,       "ABCDEF<<<GHI",   "DEFGHI", 6 },
    { L_,  2,   GROW,       "AB~CD",          "CD",     2 },
    { L_,  4,   OVERWRITE,  "ABabcd",         "DCBA",   4 },
    { L_,  3,   GROW,       "AB<<CDe",        "ECD",    3 },
};

const int DEFAULT_NUM_DATA = sizeof DEFAULT_DATA / sizeof *DEFAULT_DATA;

// ============================================================================
//                       GLOBAL HELPER FUNCTIONS
// ----------------------------------------------------------------------------

/// Apply to the specified `model` (a string of element identifiers, front
/// first) of a ring buffer having the specified `capacity` and `policy` the
/// addition of an element having the specified `id` at the back if the
/// specified `atBack` is `true`, and at the front otherwise.  Return the
/// status that the corresponding `push_back` or `push_front` must return.
int modelPush(bsl::string  *model,
              bsl::size_t  *capacity,
              Policy::Enum  policy,
              char          id,
              bool          atBack)
{
    if (model->size() == *capacity) {
        switch (policy) {
          case Policy::e_GROW: {
            *capacity = 0 == *capacity ? 1 : 2 * *capacity;
          } break;
          case Policy::e_SATURATE: {
            return 1;                                                 // RETURN
          }
          case Policy::e_OVERWRITE: {
            if (0 == *capacity) {
                return 1;                                             // RETURN
            }
            if (atBack) {
                model->erase(0, 1);
            }
            else {
                model->erase(model->size() - 1);
            }
          } break;
        }
    }
    if (atBack) {
        model->push_back(id);
    }
    else {
        model->insert(model->begin(), id);
    }
    return 0;
}

/// Apply the specified `spec` (in the `gg` language) to the specified
/// `model` of a ring buffer having the specified `capacity` and `policy`.
void modelApply(bsl::string  *model,
                bsl::size_t  *capacity,
                Policy::Enum  policy,
                const char   *spec)
{
    for (; *spec; ++spec) {
        const char c = *spec;
        if ('A' <= c && c <= 'Z') {
            modelPush(model, capacity, policy, c, true);
        }
        else if ('a' <= c && c <= 'z') {
            modelPush(model, capacity, policy, char(c - 'a' + 'A'), false);
        }
        else if ('<' == c) {
            model->erase(0, 1);
        }
        else if ('>' == c) {
            model->erase(model->size() - 1);
        }
        else if ('~' == c) {
            model->clear();
        }
    }
}

// ============================================================================
//                     GLOBAL CLASSES FOR TESTING
// ----------------------------------------------------------------------------

                            // ===============
                            // class TestValue
                            // ===============

/// This class holds a single object of the (template parameter) `TYPE`,
/// created with `bsltf::TemplateTestFacility::emplace` from an integer
/// identifier using a supplied allocator, so that test values can be
/// created without using the default allocator (and for move-only types).
template <class TYPE>
class TestValue {

    // DATA
    bsls::ObjectBuffer<TYPE> d_buffer;  // the held object

  private:
    // NOT IMPLEMENTED
    TestValue(const TestValue&);
    TestValue& operator=(const TestValue&);

  public:
    // CREATORS

    /// Create an object holding a `TYPE` object created from the specified
    /// `id`, using the specified `allocator` to supply memory.
    TestValue(int id, bslma::Allocator *allocator)
    {
        TTF::emplace(d_buffer.address(), id, allocator);
    }

    /// Destroy this object.
    ~TestValue()
    {
        bslma::DestructionUtil::destroy(d_buffer.address());
    }

    // MANIPULATORS

    /// Return a reference providing modifiable access to the held object.
    TYPE& object()
    {
        return d_buffer.object();
    }
};

                            // ==================
                            // class CountedValue
                            // ==================

/// This class is a value type that counts the number of its objects
/// created and destroyed.
class CountedValue {

    // CLASS DATA
    static int s_numCreated;    // number of objects created
    static int s_numDestroyed;  // number of objects destroyed

    // DATA
    int        d_id;            // identifier (-1 once destroyed)

  public:
    // CLASS METHODS

    /// Return the number of objects of this class created since the last
    /// call to `resetCounts`.
    static int numCreated()
    {
        return s_numCreated;
    }

    /// Return the number of objects of this class destroyed since the last
    /// call to `resetCounts`.
    static int numDestroyed()
    {
        return s_numDestroyed;
    }

    /// Reset the counts of objects of this class created and destroyed to
    /// 0.
    static void resetCounts()
    {
        s_numCreated   = 0;
        s_numDestroyed = 0;
    }

    // CREATORS

    /// Create an object having the specified `id`.
    explicit CountedValue(int id)
    : d_id(id)
    {
        ++s_numCreated;
    }

    /// Create an object having the same value as the specified `original`.
    CountedValue(const CountedValue& original)
    : d_id(original.d_id)
    {
        ASSERT(-1 != original.d_id);
        ++s_numCreated;
    }

    /// Destroy this object.
    ~CountedValue()
    {
        ASSERT(-1 != d_id);
        d_id = -1;
        ++s_numDestroyed;
    }

    // ACCESSORS

    /// Return the identifier of this object.
    int id() const
    {
        return d_id;
    }
};

int CountedValue::s_numCreated   = 0;
int CountedValue::s_numDestroyed = 0;

                            // ================
                            // class TestDriver
                            // ================

/// This class template provides a namespace for the test cases that are run
/// over a set of element types, `TYPE`.
template <class TYPE>
class TestDriver {

    // PRIVATE TYPES
    typedef bdlc::RingBuffer<TYPE>         Obj;
    typedef typename Obj::iterator         Iter;
    typedef typename Obj::const_iterator   CIter;

    enum { k_TYPE_ALLOC = bslma::UsesBslmaAllocator<TYPE>::value };

  public:
    // CLASS METHODS

    /// Configure the specified `object` according to the specified `spec`,
    /// using only the primary manipulators.  Optionally specify a `false`
    /// `verboseFlag` to suppress `spec` syntax error messages.  Return the
    /// index of the first invalid character, and a negative value
    /// otherwise.  The `spec` language is:
    /// ```
    /// 'A' .. 'Z'  `push_back` the value having that identifier
    /// 'a' .. 'z'  `push_front` the value having the corresponding
    ///             upper-case identifier
    /// '<'         `pop_front`
    /// '>'         `pop_back`
    /// '~'         `clear`
    /// ```
    static int ggg(Obj *object, const char *spec, bool verboseFlag = true);

    /// Return, by reference, the specified `object` with its value adjusted
    /// according to the specified `spec`.
    static Obj& gg(Obj *object, const char *spec);

    /// Return `true` if the identifiers of the elements of the specified
    /// `object`, from front to back, are the characters of the specified
    /// `expected` string, and `false` otherwise.
    static bool matches(const Obj& object, const char *expected);

    /// Return the number of blocks the specified `object` is expected to
    /// have in use from its allocator.
    static bsls::Types::Int64 expectedBlocks(const Obj& object);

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
    static void testCase17();
    static void testCase18();
    static void testCase21();
    static void testCase21Aliasing();
};

template <class TYPE>
bsls::Types::Int64 TestDriver<TYPE>::expectedBlocks(const Obj& object)
{
    return (object.capacity() ? 1 : 0)
         + (k_TYPE_ALLOC ? static_cast<bsls::Types::Int64>(object.size())
                         : 0);
}

template <class TYPE>
bdlc::RingBuffer<TYPE>& TestDriver<TYPE>::gg(Obj *object, const char *spec)
{
    ASSERTV(spec, ggg(object, spec) < 0);
    return *object;
}

template <class TYPE>
int TestDriver<TYPE>::ggg(Obj *object, const char *spec, bool verboseFlag)
{
    bslma::TestAllocator scratch("ggg scratch", veryVeryVeryVerbose);

    for (int i = 0; spec[i]; ++i) {
        const char c = spec[i];
        if ('A' <= c && c <= 'Z') {
            TestValue<TYPE> value(c, &scratch);
            object->push_back(MoveUtil::move(value.object()));
        }
        else if ('a' <= c && c <= 'z') {
            TestValue<TYPE> value(c - 'a' + 'A', &scratch);
            object->push_front(MoveUtil::move(value.object()));
        }
        else if ('<' == c) {
            object->pop_front();
        }
        else if ('>' == c) {
            object->pop_back();
        }
        else if ('~' == c) {
            object->clear();
        }
        else {
            if (verboseFlag) {
                printf("Error, bad character ('%c') "
                       "in spec \"%s\" at position %d.\n", c, spec, i);
            }
            return i;                                                 // RETURN
        }
    }
    return -1;
}

template <class TYPE>
bool TestDriver<TYPE>::matches(const Obj& object, const char *expected)
{
    const bsl::size_t len = bsl::strlen(expected);
    if (object.size() != len) {
        return false;                                                 // RETURN
    }
    for (bsl::size_t i = 0; i < len; ++i) {
        if (TTF::getIdentifier(object[i]) != expected[i]) {
            return false;                                             // RETURN
        }
    }
    return true;
}

template <class TYPE>
void TestDriver<TYPE>::testCase2()
{
    // See test case 2 in `main` for the concerns and plan.

    const bsl::size_t CAPS[] = { 0, 1, 2, 3, 5 };
    const int         NUM_CAPS = sizeof CAPS / sizeof *CAPS;

    for (char cfg = 'a'; cfg <= 'd'; ++cfg) {
        for (int ci = 0; ci < NUM_CAPS; ++ci) {
            for (int pi = 0; pi < NUM_POLICIES; ++pi) {
                const bsl::size_t  CAP    = CAPS[ci];
                const Policy::Enum POLICY = POLICIES[pi];

                if (('a' == cfg || 'b' == cfg) && (0 != CAP
                                                   || GROW != POLICY)) {
                    continue;
                }

                bslma::TestAllocator da("default",   veryVeryVeryVerbose);
                bslma::TestAllocator fa("footprint", veryVeryVeryVerbose);
                bslma::TestAllocator sa("supplied",  veryVeryVeryVerbose);
                bslma::TestAllocator scratch("scratch",
                                             veryVeryVeryVerbose);

                bslma::DefaultAllocatorGuard dag(&da);

                Obj                  *objPtr = 0;
                bslma::TestAllocator *objAllocatorPtr = 0;

                switch (cfg) {
                  case 'a': {
                    objPtr = new (fa) Obj();
                    objAllocatorPtr = &da;
                  } break;
                  case 'b': {
                    objPtr = new (fa) Obj(typename Obj::allocator_type(&sa));
                    objAllocatorPtr = &sa;
                  } break;
                  case 'c': {
                    objPtr = new (fa) Obj(CAP, POLICY);
                    objAllocatorPtr = &da;
                  } break;
                  case 'd': {
                    objPtr = new (fa) Obj(CAP, POLICY, &sa);
                    objAllocatorPtr = &sa;
                  } break;
                }

                Obj&                  mX  = *objPtr;  const Obj& X = mX;
                bslma::TestAllocator& oa  = *objAllocatorPtr;
                bslma::TestAllocator& noa = &da == &oa ? sa : da;

                ASSERTV(cfg, CAP, POLICY, 0 == X.size());
                ASSERTV(cfg, CAP, POLICY, X.empty());
                ASSERTV(cfg, CAP, POLICY, CAP == X.capacity());
                ASSERTV(cfg, CAP, POLICY, POLICY == X.overflowPolicy());
                ASSERTV(cfg, CAP, POLICY,
                        &oa == X.get_allocator().mechanism());
                ASSERTV(cfg, CAP, POLICY,
                        (CAP ? 1 : 0) == oa.numBlocksTotal());
                ASSERTV(cfg, CAP, POLICY, 0 == noa.numBlocksTotal());

                bsl::string model(&scratch);
                bsl::size_t modelCap = CAP;

                for (bsl::size_t k = 0; k < CAP + 3; ++k) {
                    const char ID      = static_cast<char>('A' + k);
                    const bool AT_BACK = 0 != k % 3;
                    const int  EXP_RC  = modelPush(&model,
                                                   &modelCap,
                                                   POLICY,
                                                   ID,
                                                   AT_BACK);

                    int rc = -1;
                    BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                        TestValue<TYPE> value(ID, &scratch);

                        rc = AT_BACK
                           ? mX.push_back(MoveUtil::move(value.object()))
                           : mX.push_front(MoveUtil::move(value.object()));
                    } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                    ASSERTV(cfg, CAP, POLICY, k, EXP_RC == rc);
                    ASSERTV(cfg, CAP, POLICY, k, model,
                            matches(X, model.c_str()));
                    ASSERTV(cfg, CAP, POLICY, k, modelCap == X.capacity());
                    ASSERTV(cfg, CAP, POLICY, k,
                            expectedBlocks(X) == oa.numBlocksInUse());
                }

                // Wrap around in both directions.

                for (bsl::size_t k = 0; k < 2 * X.capacity() + 1; ++k) {
                    if (X.empty()) {
                        break;
                    }
                    const char ID = static_cast<char>('a' + k % 26);
                    const char UP = static_cast<char>('A' + k % 26);

                    bslma::TestAllocatorMonitor oam(&oa);

                    mX.pop_front();
                    model.erase(0, 1);
                    {
                        TestValue<TYPE> value(UP, &scratch);
                        ASSERTV(0 == mX.push_back(
                                             MoveUtil::move(value.object())));
                        model.push_back(UP);
                    }
                    ASSERTV(cfg, CAP, POLICY, k, model,
                            matches(X, model.c_str()));

                    mX.pop_back();
                    model.erase(model.size() - 1);
                    {
                        TestValue<TYPE> value(UP, &scratch);
                        ASSERTV(0 == mX.push_front(
                                             MoveUtil::move(value.object())));
                        model.insert(model.begin(), UP);
                    }
                    ASSERTV(cfg, CAP, POLICY, k, ID, model,
                            matches(X, model.c_str()));
                    ASSERTV(cfg, CAP, POLICY, k, oam.isInUseSame());
                }

                const bsl::size_t CAPACITY = X.capacity();

                mX.clear();

                ASSERTV(cfg, CAP, POLICY, X.empty());
                ASSERTV(cfg, CAP, POLICY, CAPACITY == X.capacity());
                ASSERTV(cfg, CAP, POLICY,
                        (CAPACITY ? 1 : 0) == oa.numBlocksInUse());

                fa.deleteObject(objPtr);

                ASSERTV(cfg, CAP, POLICY, 0 == fa.numBlocksInUse());
                ASSERTV(cfg, CAP, POLICY, 0 == oa.numBlocksInUse());
                ASSERTV(cfg, CAP, POLICY, 0 == noa.numBlocksTotal());
            }
        }
    }
}

template <class TYPE>
void TestDriver<TYPE>::testCase3()
{
    // See test case 3 in `main` for the concerns and plan.

    bslma::TestAllocator oa("object", veryVeryVeryVerbose);

    for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
        const int           LINE    = DEFAULT_DATA[ti].d_line;
        const bsl::size_t   CAP     = DEFAULT_DATA[ti].d_capacity;
        const Policy::Enum  POLICY  = DEFAULT_DATA[ti].d_policy;
        const char *const   SPEC    = DEFAULT_DATA[ti].d_spec;
        const char *const   RESULT  = DEFAULT_DATA[ti].d_result;
        const bsl::size_t   EXP_CAP = DEFAULT_DATA[ti].d_expCapacity;

        bsl::string model(&oa);
        bsl::size_t modelCap = CAP;
        modelApply(&model, &modelCap, POLICY, SPEC);

        ASSERTV(LINE, model, RESULT == model);
        ASSERTV(LINE, EXP_CAP == modelCap);

        Obj mX(CAP, POLICY, &oa);  const Obj& X = mX;

        ASSERTV(LINE, -1 == ggg(&mX, SPEC));
        ASSERTV(LINE, matches(X, RESULT));
        ASSERTV(LINE, EXP_CAP == X.capacity());

        Obj mY(CAP, POLICY, &oa);

        ASSERTV(LINE, &mY == &gg(&mY, SPEC));
        ASSERTV(LINE, matches(mY, RESULT));
    }

    static const struct {
        int         d_line;
        const char *d_spec;
        int         d_index;
    } DATA[] = {
        { L_,  "",       -1 },
        { L_,  "A",      -1 },
        { L_,  " ",       0 },
        { L_,  "A1",      1 },
        { L_,  "AB$",     2 },
        { L_,  "Ab<>~.",  5 },
    };
    const int NUM_DATA = sizeof DATA / sizeof *DATA;

    for (int ti = 0; ti < NUM_DATA; ++ti) {
        const int         LINE  = DATA[ti].d_line;
        const char *const SPEC  = DATA[ti].d_spec;
        const int         INDEX = DATA[ti].d_index;

        Obj mX(&oa);

        const int result = ggg(&mX, SPEC, veryVerbose);
        ASSERTV(LINE, result, INDEX == result);
    }
}

template <class TYPE>
void TestDriver<TYPE>::testCase4()
{
    // See test case 4 in `main` for the concerns and plan.

    bslma::TestAllocator oa("object", veryVeryVeryVerbose);

    for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
        const int           LINE    = DEFAULT_DATA[ti].d_line;
        const bsl::size_t   CAP     = DEFAULT_DATA[ti].d_capacity;
        const Policy::Enum  POLICY  = DEFAULT_DATA[ti].d_policy;
        const char *const   SPEC    = DEFAULT_DATA[ti].d_spec;
        const char *const   RESULT  = DEFAULT_DATA[ti].d_result;
        const bsl::size_t   EXP_CAP = DEFAULT_DATA[ti].d_expCapacity;
        const bsl::size_t   LEN     = bsl::strlen(RESULT);

        Obj mX(CAP, POLICY, &oa);  const Obj& X = gg(&mX, SPEC);

        bslma::TestAllocatorMonitor oam(&oa);

        ASSERTV(LINE, LEN     == X.size());
        ASSERTV(LINE, EXP_CAP == X.capacity());
        ASSERTV(LINE, (0 == LEN) == X.empty());
        ASSERTV(LINE, (EXP_CAP == LEN) == X.full());
        ASSERTV(LINE, POLICY  == X.overflowPolicy());
        ASSERTV(LINE, &oa     == X.get_allocator().mechanism());

        for (bsl::size_t i = 0; i < LEN; ++i) {
            ASSERTV(LINE, i, RESULT[i] == TTF::getIdentifier(X[i]));
        }
        if (LEN) {
            ASSERTV(LINE, RESULT[0] == TTF::getIdentifier(X.front()));
            ASSERTV(LINE, RESULT[LEN - 1] == TTF::getIdentifier(X.back()));
        }

        ASSERTV(LINE, oam.isTotalSame());
    }

    if (verbose) printf("\tNegative testing.\n");
    {
        bsls::AssertTestHandlerGuard hG;

        Obj mX(3, GROW, &oa);  const Obj& X = mX;

        ASSERT_SAFE_FAIL(X[0]);
        ASSERT_SAFE_FAIL(X.front());
        ASSERT_SAFE_FAIL(X.back());

        gg(&mX, "ABC<D");

        ASSERT_SAFE_PASS(X[0]);
        ASSERT_SAFE_PASS(X[2]);
        ASSERT_SAFE_FAIL(X[3]);
        ASSERT_SAFE_PASS(X.front());
        ASSERT_SAFE_PASS(X.back());
    }
}

template <class TYPE>
void TestDriver<TYPE>::testCase6()
{
    // See test case 6 in `main` for the concerns and plan.

    bslma::TestAllocator oa("object", veryVeryVeryVerbose);
    bslma::TestAllocator za("other",  veryVeryVeryVerbose);

    for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
        const int           LINE1   = DEFAULT_DATA[ti].d_line;
        const bsl::size_t   CAP1    = DEFAULT_DATA[ti].d_capacity;
        const Policy::Enum  POLICY1 = DEFAULT_DATA[ti].d_policy;
        const char *const   SPEC1   = DEFAULT_DATA[ti].d_spec;
        const char *const   RESULT1 = DEFAULT_DATA[ti].d_result;

        Obj mX(CAP1, POLICY1, &oa);  const Obj& X = gg(&mX, SPEC1);

        ASSERTV(LINE1, X == X);
        ASSERTV(LINE1, !(X != X));

        for (int tj = 0; tj < DEFAULT_NUM_DATA; ++tj) {
            const int           LINE2   = DEFAULT_DATA[tj].d_line;
            const bsl::size_t   CAP2    = DEFAULT_DATA[tj].d_capacity;
            const Policy::Enum  POLICY2 = DEFAULT_DATA[tj].d_policy;
            const char *const   SPEC2   = DEFAULT_DATA[tj].d_spec;
            const char *const   RESULT2 = DEFAULT_DATA[tj].d_result;

            const bool EXP = 0 == bsl::strcmp(RESULT1, RESULT2);

            Obj mY(CAP2, POLICY2, &za);  const Obj& Y = gg(&mY, SPEC2);

            bslma::TestAllocatorMonitor oam(&oa), zam(&za);

            ASSERTV(LINE1, LINE2,  EXP == (X == Y));
            ASSERTV(LINE1, LINE2,  EXP == (Y == X));
            ASSERTV(LINE1, LINE2, !EXP == (X != Y));
            ASSERTV(LINE1, LINE2, !EXP == (Y != X));

            ASSERTV(LINE1, LINE2, oam.isTotalSame());
            ASSERTV(LINE1, LINE2, zam.isTotalSame());
        }
    }
}

template <class TYPE>
void TestDriver<TYPE>::testCase7()
{
    // See test case 7 in `main` for the concerns and plan.

    bslma::TestAllocator oa("object",   veryVeryVeryVerbose);
    bslma::TestAllocator sa("supplied", veryVeryVeryVerbose);
    bslma::TestAllocator da("default",  veryVeryVeryVerbose);

    bslma::DefaultAllocatorGuard dag(&da);

    for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
        const int           LINE    = DEFAULT_DATA[ti].d_line;
        const bsl::size_t   CAP     = DEFAULT_DATA[ti].d_capacity;
        const Policy::Enum  POLICY  = DEFAULT_DATA[ti].d_policy;
        const char *const   SPEC    = DEFAULT_DATA[ti].d_spec;
        const char *const   RESULT  = DEFAULT_DATA[ti].d_result;
        const bsl::size_t   EXP_CAP = DEFAULT_DATA[ti].d_expCapacity;

        Obj mZ(CAP, POLICY, &oa);  const Obj& Z = gg(&mZ, SPEC);

        bslma::TestAllocatorMonitor oam(&oa);

        {
            const Obj X(Z);

            ASSERTV(LINE, matches(X, RESULT));
            ASSERTV(LINE, EXP_CAP == X.capacity());
            ASSERTV(LINE, POLICY == X.overflowPolicy());
            ASSERTV(LINE, &da == X.get_allocator().mechanism());
            ASSERTV(LINE, expectedBlocks(X) == da.numBlocksInUse());
        }
        ASSERTV(LINE, 0 == da.numBlocksInUse());

        BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(sa) {
            Obj mX(Z, &sa);  const Obj& X = mX;

            ASSERTV(LINE, matches(X, RESULT));
            ASSERTV(LINE, EXP_CAP == X.capacity());
            ASSERTV(LINE, POLICY == X.overflowPolicy());
            ASSERTV(LINE, &sa == X.get_allocator().mechanism());
            ASSERTV(LINE, expectedBlocks(X) == sa.numBlocksInUse());
            ASSERTV(LINE, X == Z);
        } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

        ASSERTV(LINE, 0 == sa.numBlocksInUse());
        ASSERTV(LINE, matches(Z, RESULT));
        ASSERTV(LINE, oam.isTotalSame());

        // The copy behaves identically to the original under further
        // manipulation (although its elements start at slot 0).

        {
            Obj mX(Z, &sa);  const Obj& X = mX;

            Obj mY(CAP, POLICY, &sa);  const Obj& Y = gg(&mY, SPEC);

            gg(&mX, "XYz");
            gg(&mY, "XYz");
            ASSERTV(LINE, X == Y);
            ASSERTV(LINE, X.capacity() == Y.capacity());
        }
        ASSERTV(LINE, 0 == sa.numBlocksInUse());
    }
}

template <class TYPE>
void TestDriver<TYPE>::testCase8()
{
    // See test case 8 in `main` for the concerns and plan.

    bslma::TestAllocator oa("object", veryVeryVeryVerbose);
    bslma::TestAllocator za("other",  veryVeryVeryVerbose);

    for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
        const int           LINE1    = DEFAULT_DATA[ti].d_line;
        const bsl::size_t   CAP1     = DEFAULT_DATA[ti].d_capacity;
        const Policy::Enum  POLICY1  = DEFAULT_DATA[ti].d_policy;
        const char *const   SPEC1    = DEFAULT_DATA[ti].d_spec;
        const char *const   RESULT1  = DEFAULT_DATA[ti].d_result;
        const bsl::size_t   EXP_CAP1 = DEFAULT_DATA[ti].d_expCapacity;

        {
            Obj mW(CAP1, POLICY1, &oa);  const Obj& W = gg(&mW, SPEC1);

            bslma::TestAllocatorMonitor oam(&oa);

            mW.swap(mW);
            ASSERTV(LINE1, matches(W, RESULT1));
            ASSERTV(LINE1, EXP_CAP1 == W.capacity());

            swap(mW, mW);
            ASSERTV(LINE1, matches(W, RESULT1));
            ASSERTV(LINE1, oam.isTotalSame());
        }

        for (int tj = 0; tj < DEFAULT_NUM_DATA; ++tj) {
            const int           LINE2    = DEFAULT_DATA[tj].d_line;
            const bsl::size_t   CAP2     = DEFAULT_DATA[tj].d_capacity;
            const Policy::Enum  POLICY2  = DEFAULT_DATA[tj].d_policy;
            const char *const   SPEC2    = DEFAULT_DATA[tj].d_spec;
            const char *const   RESULT2  = DEFAULT_DATA[tj].d_result;
            const bsl::size_t   EXP_CAP2 = DEFAULT_DATA[tj].d_expCapacity;

            {
                Obj mX(CAP1, POLICY1, &oa);  const Obj& X = gg(&mX, SPEC1);
                Obj mY(CAP2, POLICY2, &oa);  const Obj& Y = gg(&mY, SPEC2);

                bslma::TestAllocatorMonitor oam(&oa);

                mX.swap(mY);

                ASSERTV(LINE1, LINE2, matches(X, RESULT2));
                ASSERTV(LINE1, LINE2, EXP_CAP2 == X.capacity());
                ASSERTV(LINE1, LINE2, POLICY2 == X.overflowPolicy());
                ASSERTV(LINE1, LINE2, matches(Y, RESULT1));
                ASSERTV(LINE1, LINE2, EXP_CAP1 == Y.capacity());
                ASSERTV(LINE1, LINE2, POLICY1 == Y.overflowPolicy());

                using bsl::swap;
                swap(mX, mY);

                ASSERTV(LINE1, LINE2, matches(X, RESULT1));
                ASSERTV(LINE1, LINE2, EXP_CAP1 == X.capacity());
                ASSERTV(LINE1, LINE2, POLICY1 == X.overflowPolicy());
                ASSERTV(LINE1, LINE2, matches(Y, RESULT2));
                ASSERTV(LINE1, LINE2, oam.isTotalSame());
            }
            {
                Obj mX(CAP1, POLICY1, &oa);  const Obj& X = gg(&mX, SPEC1);
                Obj mZ(CAP2, POLICY2, &za);  const Obj& Z = gg(&mZ, SPEC2);

                bdlc::swap(mX, mZ);

                ASSERTV(LINE1, LINE2, matches(X, RESULT2));
                ASSERTV(LINE1, LINE2, EXP_CAP2 == X.capacity());
                ASSERTV(LINE1, LINE2, POLICY2 == X.overflowPolicy());
                ASSERTV(LINE1, LINE2, &oa == X.get_allocator().mechanism());
                ASSERTV(LINE1, LINE2, matches(Z, RESULT1));
                ASSERTV(LINE1, LINE2, EXP_CAP1 == Z.capacity());
                ASSERTV(LINE1, LINE2, POLICY1 == Z.overflowPolicy());
                ASSERTV(LINE1, LINE2, &za == Z.get_allocator().mechanism());
                ASSERTV(LINE1, LINE2,
                        expectedBlocks(X) == oa.numBlocksInUse());
                ASSERTV(LINE1, LINE2,
                        expectedBlocks(Z) == za.numBlocksInUse());
            }
        }
    }

    if (verbose) printf("\tNegative testing.\n");
    {
        bsls::AssertTestHandlerGuard hG;

        Obj mX(&oa), mY(&oa), mZ(&za);

        ASSERT_SAFE_PASS(mX.swap(mY));
        ASSERT_SAFE_FAIL(mX.swap(mZ));
    }
}

template <class TYPE>
void TestDriver<TYPE>::testCase9()
{
    // See test case 9 in `main` for the concerns and plan.

    bslma::TestAllocator oa("object", veryVeryVeryVerbose);
    bslma::TestAllocator za("other",  veryVeryVeryVerbose);

    for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
        const int           LINE1   = DEFAULT_DATA[ti].d_line;
        const bsl::size_t   CAP1    = DEFAULT_DATA[ti].d_capacity;
        const Policy::Enum  POLICY1 = DEFAULT_DATA[ti].d_policy;
        const char *const   SPEC1   = DEFAULT_DATA[ti].d_spec;
        const char *const   RESULT1 = DEFAULT_DATA[ti].d_result;

        for (int tj = 0; tj < DEFAULT_NUM_DATA; ++tj) {
            const int           LINE2    = DEFAULT_DATA[tj].d_line;
            const bsl::size_t   CAP2     = DEFAULT_DATA[tj].d_capacity;
            const Policy::Enum  POLICY2  = DEFAULT_DATA[tj].d_policy;
            const char *const   SPEC2    = DEFAULT_DATA[tj].d_spec;
            const char *const   RESULT2  = DEFAULT_DATA[tj].d_result;
            const bsl::size_t   EXP_CAP2 = DEFAULT_DATA[tj].d_expCapacity;

            Obj mX(CAP1, POLICY1, &oa);  const Obj& X = gg(&mX, SPEC1);
            Obj mZ(CAP2, POLICY2, &za);  const Obj& Z = gg(&mZ, SPEC2);

            bslma::TestAllocatorMonitor zam(&za);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                ASSERTV(LINE1, LINE2, matches(X, RESULT1));

                Obj *mR = &(mX = Z);
                ASSERTV(LINE1, LINE2, mR == &mX);
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(LINE1, LINE2, matches(X, RESULT2));
            ASSERTV(LINE1, LINE2, X == Z);
            ASSERTV(LINE1, LINE2, EXP_CAP2 == X.capacity());
            ASSERTV(LINE1, LINE2, POLICY2 == X.overflowPolicy());
            ASSERTV(LINE1, LINE2, &oa == X.get_allocator().mechanism());
            ASSERTV(LINE1, LINE2, expectedBlocks(X) == oa.numBlocksInUse());
            ASSERTV(LINE1, LINE2, matches(Z, RESULT2));
            ASSERTV(LINE1, LINE2, zam.isTotalSame());
        }

        // self-assignment

        Obj mX(CAP1, POLICY1, &oa);  const Obj& X = gg(&mX, SPEC1);

        bslma::TestAllocatorMonitor oam(&oa);

        Obj *mR = &(mX = X);

        ASSERTV(LINE1, mR == &mX);
        ASSERTV(LINE1, matches(X, RESULT1));
        ASSERTV(LINE1, oam.isTotalSame());
    }
    ASSERTV(oa.numBlocksInUse(), 0 == oa.numBlocksInUse());
}

template <class TYPE>
void TestDriver<TYPE>::testCase11()
{
    // See test case 11 in `main` for the concerns and plan.

    bslma::TestAllocator oa("object",    veryVeryVeryVerbose);
    bslma::TestAllocator fa("footprint", veryVeryVeryVerbose);

    for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
        const int           LINE    = DEFAULT_DATA[ti].d_line;
        const bsl::size_t   CAP     = DEFAULT_DATA[ti].d_capacity;
        const Policy::Enum  POLICY  = DEFAULT_DATA[ti].d_policy;
        const char *const   SPEC    = DEFAULT_DATA[ti].d_spec;
        const char *const   RESULT  = DEFAULT_DATA[ti].d_result;
        const bsl::size_t   EXP_CAP = DEFAULT_DATA[ti].d_expCapacity;

        Obj *fromPtr = new (fa) Obj(CAP, POLICY, &oa);
        Obj& mZ = *fromPtr;  const Obj& Z = gg(&mZ, SPEC);

        bslma::TestAllocatorMonitor oam(&oa);

        Obj mX(MoveUtil::move(mZ));  const Obj& X = mX;

        ASSERTV(LINE, oam.isTotalSame());
        ASSERTV(LINE, matches(X, RESULT));
        ASSERTV(LINE, EXP_CAP == X.capacity());
        ASSERTV(LINE, POLICY == X.overflowPolicy());
        ASSERTV(LINE, &oa == X.get_allocator().mechanism());
        ASSERTV(LINE, Z.empty());
        ASSERTV(LINE, 0 == Z.capacity());
        ASSERTV(LINE, POLICY == Z.overflowPolicy());
        ASSERTV(LINE, &oa == Z.get_allocator().mechanism());

        gg(&mZ, "ABC");
        ASSERTV(LINE, matches(Z, SATURATE  == POLICY ? ""
                               : OVERWRITE == POLICY ? ""
                               :                       "ABC"));

        fa.deleteObject(fromPtr);

        ASSERTV(LINE, matches(X, RESULT));
        ASSERTV(LINE, expectedBlocks(X) == oa.numBlocksInUse());
    }
    ASSERTV(oa.numBlocksInUse(), 0 == oa.numBlocksInUse());
}

template <class TYPE>
void TestDriver<TYPE>::testCase12()
{
    // See test case 12 in `main` for the concerns and plan.

    bslma::TestAllocator oa("object", veryVeryVeryVerbose);
    bslma::TestAllocator za("other",  veryVeryVeryVerbose);

    for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
        const int           LINE    = DEFAULT_DATA[ti].d_line;
        const bsl::size_t   CAP     = DEFAULT_DATA[ti].d_capacity;
        const Policy::Enum  POLICY  = DEFAULT_DATA[ti].d_policy;
        const char *const   SPEC    = DEFAULT_DATA[ti].d_spec;
        const char *const   RESULT  = DEFAULT_DATA[ti].d_result;
        const bsl::size_t   EXP_CAP = DEFAULT_DATA[ti].d_expCapacity;

        {
            Obj mZ(CAP, POLICY, &oa);  const Obj& Z = gg(&mZ, SPEC);

            bslma::TestAllocatorMonitor oam(&oa);

            Obj mX(MoveUtil::move(mZ), &oa);  const Obj& X = mX;

            ASSERTV(LINE, oam.isTotalSame());
            ASSERTV(LINE, matches(X, RESULT));
            ASSERTV(LINE, EXP_CAP == X.capacity());
            ASSERTV(LINE, POLICY == X.overflowPolicy());
            ASSERTV(LINE, &oa == X.get_allocator().mechanism());
            ASSERTV(LINE, Z.empty());
            ASSERTV(LINE, 0 == Z.capacity());
            ASSERTV(LINE, POLICY == Z.overflowPolicy());
            ASSERTV(LINE, &oa == Z.get_allocator().mechanism());
        }
        {
            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                Obj mZ(CAP, POLICY, &za);  const Obj& Z = gg(&mZ, SPEC);

                bslma::TestAllocatorMonitor zam(&za);

                Obj mX(MoveUtil::move(mZ), &oa);  const Obj& X = mX;

                ASSERTV(LINE, matches(X, RESULT));
                ASSERTV(LINE, EXP_CAP == X.capacity());
                ASSERTV(LINE, POLICY == X.overflowPolicy());
                ASSERTV(LINE, &oa == X.get_allocator().mechanism());
                ASSERTV(LINE, expectedBlocks(X) == oa.numBlocksInUse());
                ASSERTV(LINE, bsl::strlen(RESULT) == Z.size());
                ASSERTV(LINE, EXP_CAP == Z.capacity());
                ASSERTV(LINE, &za == Z.get_allocator().mechanism());
                ASSERTV(LINE, zam.isTotalSame());
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(LINE, 0 == oa.numBlocksInUse());
            ASSERTV(LINE, 0 == za.numBlocksInUse());
        }
    }
}

template <class TYPE>
void TestDriver<TYPE>::testCase13()
{
    // See test case 13 in `main` for the concerns and plan.

    bslma::TestAllocator oa("object", veryVeryVeryVerbose);
    bslma::TestAllocator za("other",  veryVeryVeryVerbose);

    for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
        const int           LINE1   = DEFAULT_DATA[ti].d_line;
        const bsl::size_t   CAP1    = DEFAULT_DATA[ti].d_capacity;
        const Policy::Enum  POLICY1 = DEFAULT_DATA[ti].d_policy;
        const char *const   SPEC1   = DEFAULT_DATA[ti].d_spec;
        const char *const   RESULT1 = DEFAULT_DATA[ti].d_result;

        for (int tj = 0; tj < DEFAULT_NUM_DATA; ++tj) {
            const int           LINE2   = DEFAULT_DATA[tj].d_line;
            const bsl::size_t   CAP2    = DEFAULT_DATA[tj].d_capacity;
            const Policy::Enum  POLICY2 = DEFAULT_DATA[tj].d_policy;
            const char *const   SPEC2   = DEFAULT_DATA[tj].d_spec;
            const char *const   RESULT2 = DEFAULT_DATA[tj].d_result;
            const bsl::size_t   EXP_CAP2 = DEFAULT_DATA[tj].d_expCapacity;

            {
                // same allocator

                Obj mX(CAP1, POLICY1, &oa);  const Obj& X = gg(&mX, SPEC1);
                Obj mZ(CAP2, POLICY2, &oa);  const Obj& Z = gg(&mZ, SPEC2);

                bslma::TestAllocatorMonitor oam(&oa);

                Obj *mR = &(mX = MoveUtil::move(mZ));

                ASSERTV(LINE1, LINE2, mR == &mX);
                ASSERTV(LINE1, LINE2, matches(X, RESULT2));
                ASSERTV(LINE1, LINE2, EXP_CAP2 == X.capacity());
                ASSERTV(LINE1, LINE2, POLICY2 == X.overflowPolicy());
                ASSERTV(LINE1, LINE2, &oa == X.get_allocator().mechanism());
                ASSERTV(LINE1, LINE2, Z.empty());
                ASSERTV(LINE1, LINE2, 0 == Z.capacity());
                ASSERTV(LINE1, LINE2, oam.isTotalSame());
                ASSERTV(LINE1, LINE2,
                        expectedBlocks(X) == oa.numBlocksInUse());
            }
            {
                // different allocators

                Obj mX(CAP1, POLICY1, &oa);  const Obj& X = gg(&mX, SPEC1);

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    ASSERTV(LINE1, LINE2, matches(X, RESULT1));

                    Obj mZ(CAP2, POLICY2, &za);  const Obj& Z = gg(&mZ,
                                                                   SPEC2);

                    mX = MoveUtil::move(mZ);

                    ASSERTV(LINE1, LINE2,
                            bsl::strlen(RESULT2) == Z.size());
                    ASSERTV(LINE1, LINE2, EXP_CAP2 == Z.capacity());
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                ASSERTV(LINE1, LINE2, matches(X, RESULT2));
                ASSERTV(LINE1, LINE2, EXP_CAP2 == X.capacity());
                ASSERTV(LINE1, LINE2, POLICY2 == X.overflowPolicy());
                ASSERTV(LINE1, LINE2, &oa == X.get_allocator().mechanism());
                ASSERTV(LINE1, LINE2,
                        expectedBlocks(X) == oa.numBlocksInUse());
                ASSERTV(LINE1, LINE2, 0 == za.numBlocksInUse());
            }
        }

        // self-assignment

        Obj mX(CAP1, POLICY1, &oa);  const Obj& X = gg(&mX, SPEC1);

        bslma::TestAllocatorMonitor oam(&oa);

        Obj *mR = &(mX = MoveUtil::move(mX));

        ASSERTV(LINE1, mR == &mX);
        ASSERTV(LINE1, matches(X, RESULT1));
        ASSERTV(LINE1, POLICY1 == X.overflowPolicy());
        ASSERTV(LINE1, oam.isTotalSame());
    }
    ASSERTV(oa.numBlocksInUse(), 0 == oa.numBlocksInUse());
}

template <class TYPE>
void TestDriver<TYPE>::testCase14()
{
    // See test case 14 in `main` for the concerns and plan.

    bslma::TestAllocator oa("object", veryVeryVeryVerbose);
    bslma::TestAllocator scratch("scratch", veryVeryVeryVerbose);

    for (int pi = 0; pi < NUM_POLICIES; ++pi) {
        const Policy::Enum POLICY = POLICIES[pi];

        for (bsl::size_t cap = 0; cap <= 4; ++cap) {
            const bsl::size_t NUM_OFFSETS = cap ? cap : 1;

            for (bsl::size_t offset = 0; offset < NUM_OFFSETS; ++offset) {
                char        spec[32];
                bsl::size_t n = 0;
                for (bsl::size_t k = 0; k < cap; ++k) {
                    spec[n++] = static_cast<char>('A' + k);
                }
                for (bsl::size_t k = 0; k < offset; ++k) {
                    spec[n++] = '<';
                }
                for (bsl::size_t k = 0; k < offset; ++k) {
                    spec[n++] = static_cast<char>('F' + k);
                }
                spec[n] = '\0';

                bsl::string model(&scratch);
                bsl::size_t modelCap = cap;
                modelApply(&model, &modelCap, POLICY, spec);

                Obj mX(cap, POLICY, &oa);  const Obj& X = gg(&mX, spec);

                ASSERTV(POLICY, cap, offset, matches(X, model.c_str()));

                for (bsl::size_t k = 0; k < cap + 3; ++k) {
                    const char ID      = static_cast<char>('P' + k);
                    const bool AT_BACK = 0 == k % 2;

                    const bsl::string PRE(model, &scratch);
                    const bsl::size_t PRE_CAP = modelCap;
                    const int         EXP_RC  = modelPush(&model,
                                                          &modelCap,
                                                          POLICY,
                                                          ID,
                                                          AT_BACK);

                    TestValue<TYPE> value(ID, &scratch);
                    const TYPE&     V = value.object();

                    int rc = -1;
                    BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                        if (GROW == POLICY) {
                            // strong guarantee

                            ASSERTV(PRE, matches(X, PRE.c_str()));
                            ASSERTV(PRE_CAP == X.capacity());
                        }
                        rc = AT_BACK ? mX.push_back(V) : mX.push_front(V);
                    } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                    ASSERTV(POLICY, cap, offset, k, EXP_RC == rc);
                    ASSERTV(POLICY, cap, offset, k, model,
                            matches(X, model.c_str()));
                    ASSERTV(POLICY, cap, offset, k,
                            modelCap == X.capacity());
                    ASSERTV(POLICY, cap, offset, k,
                            ID == TTF::getIdentifier(V));
                    ASSERTV(POLICY, cap, offset, k,
                            expectedBlocks(X) == oa.numBlocksInUse());
                }
            }
        }
    }

    if (verbose) printf("\tAliasing.\n");

    for (int pi = 0; pi < NUM_POLICIES; ++pi) {
        const Policy::Enum POLICY = POLICIES[pi];

        for (bsl::size_t cap = 1; cap <= 4; ++cap) {
            for (bsl::size_t offset = 0; offset < cap; ++offset) {
                for (bsl::size_t idx = 0; idx < cap; ++idx) {
                    for (int back = 0; back < 2; ++back) {
                        char        spec[32];
                        bsl::size_t n = 0;
                        for (bsl::size_t k = 0; k < cap; ++k) {
                            spec[n++] = static_cast<char>('A' + k);
                        }
                        for (bsl::size_t k = 0; k < offset; ++k) {
                            spec[n++] = '<';
                        }
                        for (bsl::size_t k = 0; k < offset; ++k) {
                            spec[n++] = static_cast<char>('F' + k);
                        }
                        spec[n] = '\0';

                        bsl::string model(&scratch);
                        bsl::size_t modelCap = cap;
                        modelApply(&model, &modelCap, POLICY, spec);

                        Obj        mX(cap, POLICY, &oa);
                        const Obj& X = gg(&mX, spec);

                        ASSERTV(X.full());

                        const char ID = model[idx];
                        const int  EXP_RC = modelPush(&model,
                                                      &modelCap,
                                                      POLICY,
                                                      ID,
                                                      back);

                        const int rc = back ? mX.push_back(X[idx])
                                            : mX.push_front(X[idx]);

                        ASSERTV(POLICY, cap, offset, idx, back,
                                EXP_RC == rc);
                        ASSERTV(POLICY, cap, offset, idx, back, model,
                                matches(X, model.c_str()));
                        ASSERTV(POLICY, cap, offset, idx, back,
                                modelCap == X.capacity());
                        ASSERTV(POLICY, cap, offset, idx, back,
                                expectedBlocks(X) == oa.numBlocksInUse());
                    }
                }
            }
        }
    }
    ASSERTV(oa.numBlocksInUse(), 0 == oa.numBlocksInUse());
}

template <class TYPE>
void TestDriver<TYPE>::testCase15()
{
    // See test case 15 in `main` for the concerns and plan.

    bslma::TestAllocator oa("object", veryVeryVeryVerbose);
    bslma::TestAllocator scratch("scratch", veryVeryVeryVerbose);

    for (int pi = 0; pi < NUM_POLICIES; ++pi) {
        const Policy::Enum POLICY = POLICIES[pi];

        for (bsl::size_t cap = 0; cap <= 4; ++cap) {
            const bsl::size_t NUM_OFFSETS = cap ? cap : 1;

            for (bsl::size_t offset = 0; offset < NUM_OFFSETS; ++offset) {
                char        spec[32];
                bsl::size_t n = 0;
                for (bsl::size_t k = 0; k < cap; ++k) {
                    spec[n++] = static_cast<char>('A' + k);
                }
                for (bsl::size_t k = 0; k < offset; ++k) {
                    spec[n++] = '<';
                }
                for (bsl::size_t k = 0; k < offset; ++k) {
                    spec[n++] = static_cast<char>('F' + k);
                }
                spec[n] = '\0';

                bsl::string model(&scratch);
                bsl::size_t modelCap = cap;
                modelApply(&model, &modelCap, POLICY, spec);

                Obj mX(cap, POLICY, &oa);  const Obj& X = gg(&mX, spec);

                ASSERTV(POLICY, cap, offset, matches(X, model.c_str()));

                for (bsl::size_t k = 0; k < cap + 3; ++k) {
                    const char ID     = static_cast<char>('P' + k);
                    const bool AT_BACK = 0 == k % 2;

                    const int EXP_RC = modelPush(&model,
                                                 &modelCap,
                                                 POLICY,
                                                 ID,
                                                 AT_BACK);

                    int rc = -1;
                    BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                        TestValue<TYPE> value(ID, &scratch);

                        rc = AT_BACK
                           ? mX.push_back(MoveUtil::move(value.object()))
                           : mX.push_front(MoveUtil::move(value.object()));

                        if (rc) {
                            ASSERTV(ID == TTF::getIdentifier(value.object()));
                        }
                    } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                    ASSERTV(POLICY, cap, offset, k, EXP_RC == rc);
                    ASSERTV(POLICY, cap, offset, k, model,
                            matches(X, model.c_str()));
                    ASSERTV(POLICY, cap, offset, k,
                            modelCap == X.capacity());
                    ASSERTV(POLICY, cap, offset, k,
                            expectedBlocks(X) == oa.numBlocksInUse());
                }
            }
        }
    }

    if (verbose) printf("\tAliasing under `e_OVERWRITE`.\n");

    for (bsl::size_t cap = 1; cap <= 4; ++cap) {
        for (bsl::size_t offset = 0; offset < cap; ++offset) {
            char        spec[32];
            bsl::size_t n = 0;
            for (bsl::size_t k = 0; k < cap; ++k) {
                spec[n++] = static_cast<char>('A' + k);
            }
            for (bsl::size_t k = 0; k < offset; ++k) {
                spec[n++] = static_cast<char>('F' + k);
            }
            spec[n] = '\0';

            bsl::string model(&scratch);
            bsl::size_t modelCap = cap;
            modelApply(&model, &modelCap, OVERWRITE, spec);

            Obj mX(cap, OVERWRITE, &oa);  const Obj& X = gg(&mX, spec);

            bslma::TestAllocatorMonitor oam(&oa);

            // Move the front to the back.

            ASSERTV(cap, offset,
                    0 == mX.push_back(MoveUtil::move(mX.front())));
            model = model.substr(1) + model[0];
            ASSERTV(cap, offset, model, matches(X, model.c_str()));

            // Move the back to the front.

            ASSERTV(cap, offset,
                    0 == mX.push_front(MoveUtil::move(mX.back())));
            model = model[model.size() - 1]
                  + model.substr(0, model.size() - 1);
            ASSERTV(cap, offset, model, matches(X, model.c_str()));

            ASSERTV(cap, offset, oam.isTotalSame());
        }
    }
    ASSERTV(oa.numBlocksInUse(), 0 == oa.numBlocksInUse());
}

template <class TYPE>
void TestDriver<TYPE>::testCase16()
{
    // See test case 16 in `main` for the concerns and plan.

    bslma::TestAllocator oa("object", veryVeryVeryVerbose);

    for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
        const int           LINE   = DEFAULT_DATA[ti].d_line;
        const bsl::size_t   CAP    = DEFAULT_DATA[ti].d_capacity;
        const Policy::Enum  POLICY = DEFAULT_DATA[ti].d_policy;
        const char *const   SPEC   = DEFAULT_DATA[ti].d_spec;
        const char *const   RESULT = DEFAULT_DATA[ti].d_result;
        const bsl::size_t   LEN    = bsl::strlen(RESULT);

        {
            Obj mX(CAP, POLICY, &oa);  const Obj& X = gg(&mX, SPEC);

            bslma::TestAllocatorMonitor oam(&oa);

            for (bsl::size_t i = 0; i < LEN; ++i) {
                ASSERTV(LINE, i, bsls::Util::addressOf(mX[i])
                                            == bsls::Util::addressOf(X[i]));
            }
            if (LEN) {
                ASSERTV(LINE, bsls::Util::addressOf(mX.front())
                                         == bsls::Util::addressOf(X.front()));
                ASSERTV(LINE, bsls::Util::addressOf(mX.back())
                                          == bsls::Util::addressOf(X.back()));
                ASSERTV(LINE, bsls::Util::addressOf(mX.front())
                                            == bsls::Util::addressOf(X[0]));
                ASSERTV(LINE, bsls::Util::addressOf(mX.back())
                                      == bsls::Util::addressOf(X[LEN - 1]));
            }
            ASSERTV(LINE, oam.isTotalSame());

            // Remove from alternating ends.

            bsl::string       model(RESULT);
            const bsl::size_t CAPACITY = X.capacity();
            bool              front    = true;

            while (!X.empty()) {
                if (front) {
                    mX.pop_front();
                    model.erase(0, 1);
                }
                else {
                    mX.pop_back();
                    model.erase(model.size() - 1);
                }
                front = !front;
                ASSERTV(LINE, model, matches(X, model.c_str()));
                ASSERTV(LINE, expectedBlocks(X) == oa.numBlocksInUse());
                ASSERTV(LINE, CAPACITY == X.capacity());
            }
            ASSERTV(LINE, oam.isTotalSame());
        }
        {
            Obj mX(CAP, POLICY, &oa);  const Obj& X = gg(&mX, SPEC);

            const bsl::size_t CAPACITY = X.capacity();

            bslma::TestAllocatorMonitor oam(&oa);

            mX.clear();

            ASSERTV(LINE, X.empty());
            ASSERTV(LINE, CAPACITY == X.capacity());
            ASSERTV(LINE, POLICY == X.overflowPolicy());
            ASSERTV(LINE, oam.isTotalSame());
            ASSERTV(LINE, expectedBlocks(X) == oa.numBlocksInUse());

            mX.clear();
            ASSERTV(LINE, X.empty());

            gg(&mX, "AB");
            ASSERTV(LINE, matches(X, POLICY == SATURATE && 0 == CAPACITY
                                     ? "" : CAPACITY == 1 && POLICY != GROW
                                     ? (POLICY == SATURATE ? "A" : "B")
                                     : "AB"));
        }
    }

    if (verbose) printf("\tNegative testing.\n");
    {
        bsls::AssertTestHandlerGuard hG;

        Obj mX(2, OVERWRITE, &oa);  const Obj& X = mX;

        ASSERT_SAFE_FAIL(mX.pop_back());
        ASSERT_SAFE_FAIL(mX.pop_front());
        ASSERT_SAFE_FAIL(mX.front());
        ASSERT_SAFE_FAIL(mX.back());
        ASSERT_SAFE_FAIL(X.front());
        ASSERT_SAFE_FAIL(X.back());
        ASSERT_SAFE_FAIL(mX[0]);
        ASSERT_SAFE_FAIL(X[0]);

        gg(&mX, "ABC");  // wrapped: head is at slot 1

        ASSERT_SAFE_PASS(mX[1]);
        ASSERT_SAFE_PASS(X[1]);
        ASSERT_SAFE_FAIL(mX[2]);
        ASSERT_SAFE_FAIL(X[2]);
        ASSERT_SAFE_PASS(mX.front());
        ASSERT_SAFE_PASS(mX.back());
        ASSERT_SAFE_PASS(mX.pop_back());
        ASSERT_SAFE_PASS(mX.pop_front());
        ASSERT_SAFE_FAIL(mX.pop_front());
    }
}

template <class TYPE>
void TestDriver<TYPE>::testCase17()
{
    // See test case 17 in `main` for the concerns and plan.

    bslma::TestAllocator oa("object", veryVeryVeryVerbose);

    for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
        const int           LINE    = DEFAULT_DATA[ti].d_line;
        const bsl::size_t   CAP     = DEFAULT_DATA[ti].d_capacity;
        const Policy::Enum  POLICY  = DEFAULT_DATA[ti].d_policy;
        const char *const   SPEC    = DEFAULT_DATA[ti].d_spec;
        const char *const   RESULT  = DEFAULT_DATA[ti].d_result;
        const bsl::size_t   EXP_CAP = DEFAULT_DATA[ti].d_expCapacity;
        const bsl::size_t   LEN     = bsl::strlen(RESULT);

        const bsl::size_t NEW_CAPS[] = { 0, LEN, EXP_CAP, EXP_CAP + 1,
                                         2 * EXP_CAP + 3 };

        const int NUM_NEW_CAPS = sizeof NEW_CAPS / sizeof *NEW_CAPS;

        for (int ni = 0; ni < NUM_NEW_CAPS; ++ni) {
            const bsl::size_t NEW_CAP = NEW_CAPS[ni];

            Obj mX(CAP, POLICY, &oa);  const Obj& X = gg(&mX, SPEC);

            ASSERTV(LINE, EXP_CAP == X.capacity());

            bslma::TestAllocatorMonitor oam(&oa);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                ASSERTV(LINE, NEW_CAP, matches(X, RESULT));
                ASSERTV(LINE, NEW_CAP, EXP_CAP == X.capacity());

                mX.reserve(NEW_CAP);
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            const bsl::size_t EXP = NEW_CAP > EXP_CAP ? NEW_CAP : EXP_CAP;

            ASSERTV(LINE, NEW_CAP, matches(X, RESULT));
            ASSERTV(LINE, NEW_CAP, EXP == X.capacity());
            ASSERTV(LINE, NEW_CAP, POLICY == X.overflowPolicy());
            ASSERTV(LINE, NEW_CAP, expectedBlocks(X) == oa.numBlocksInUse());
            if (NEW_CAP <= EXP_CAP) {
                ASSERTV(LINE, NEW_CAP, oam.isTotalSame());
            }

            // Fill up to the new capacity: no storage reallocation.

            bslma::TestAllocator scratch("scratch", veryVeryVeryVerbose);
            bsl::string          model(RESULT, &scratch);
            bsl::size_t          modelCap = EXP;
            const bsl::size_t    BEFORE   = X.size();

            for (bsl::size_t k = BEFORE; k < EXP; ++k) {
                const char      ID = static_cast<char>('A' + k % 26);
                TestValue<TYPE> value(ID, &scratch);

                ASSERTV(LINE, 0 == mX.push_back(value.object()));
                modelPush(&model, &modelCap, POLICY, ID, true);
            }
            ASSERTV(LINE, NEW_CAP, matches(X, model.c_str()));
            ASSERTV(LINE, NEW_CAP, EXP == X.capacity());
            ASSERTV(LINE, NEW_CAP, X.full());
            ASSERTV(LINE, NEW_CAP, expectedBlocks(X) == oa.numBlocksInUse());
        }
    }
    ASSERTV(oa.numBlocksInUse(), 0 == oa.numBlocksInUse());

    if (verbose) printf("\tNegative testing: no preconditions.\n");
}

template <class TYPE>
void TestDriver<TYPE>::testCase18()
{
    // See test case 18 in `main` for the concerns and plan.

    BSLMF_ASSERT((bsl::is_same<
                  typename bsl::iterator_traits<Iter>::iterator_category,
                  bsl::random_access_iterator_tag>::value));
    BSLMF_ASSERT((bsl::is_same<
                  typename bsl::iterator_traits<CIter>::iterator_category,
                  bsl::random_access_iterator_tag>::value));

    bslma::TestAllocator oa("object", veryVeryVeryVerbose);

    for (int ti = 0; ti < DEFAULT_NUM_DATA; ++ti) {
        const int           LINE   = DEFAULT_DATA[ti].d_line;
        const bsl::size_t   CAP    = DEFAULT_DATA[ti].d_capacity;
        const Policy::Enum  POLICY = DEFAULT_DATA[ti].d_policy;
        const char *const   SPEC   = DEFAULT_DATA[ti].d_spec;
        const char *const   RESULT = DEFAULT_DATA[ti].d_result;
        const int           LEN    = static_cast<int>(bsl::strlen(RESULT));

        Obj mX(CAP, POLICY, &oa);  const Obj& X = gg(&mX, SPEC);

        bslma::TestAllocatorMonitor oam(&oa);

        ASSERTV(LINE, LEN == X.end() - X.begin());
        ASSERTV(LINE, LEN == mX.end() - mX.begin());
        ASSERTV(LINE, LEN == X.cend() - X.cbegin());
        ASSERTV(LINE, LEN == bsl::distance(X.rbegin(), X.rend()));
        ASSERTV(LINE, LEN == bsl::distance(mX.rbegin(), mX.rend()));
        ASSERTV(LINE, LEN == bsl::distance(X.crbegin(), X.crend()));
        ASSERTV(LINE, (0 == LEN) == (X.begin() == X.end()));

        int i = 0;
        for (Iter it = mX.begin(); it != mX.end(); ++it, ++i) {
            ASSERTV(LINE, i, bsls::Util::addressOf(*it)
                                           == bsls::Util::addressOf(mX[i]));
        }
        ASSERTV(LINE, LEN == i);

        i = 0;
        for (CIter it = X.cbegin(); it != X.cend(); ++it, ++i) {
            ASSERTV(LINE, i, RESULT[i] == TTF::getIdentifier(*it));
        }
        ASSERTV(LINE, LEN == i);

        i = 0;
        for (CIter it = X.begin(); it != X.end(); it++, ++i) {
            ASSERTV(LINE, i, RESULT[i] == TTF::getIdentifier(*it));
        }

        i = LEN;
        for (typename Obj::const_reverse_iterator it  = X.crbegin();
                                                  it != X.crend();
                                                ++it) {
            --i;
            ASSERTV(LINE, i, RESULT[i] == TTF::getIdentifier(*it));
        }
        ASSERTV(LINE, 0 == i);

        i = LEN;
        for (typename Obj::reverse_iterator it = mX.rbegin(); it != mX.rend();
                                                                        ++it) {
            --i;
            ASSERTV(LINE, i, bsls::Util::addressOf(*it)
                                           == bsls::Util::addressOf(mX[i]));
        }
        ASSERTV(LINE, 0 == i);

        i = LEN;
        for (typename Obj::const_reverse_iterator it = X.rbegin();
                                                  it != X.rend(); ++it) {
            --i;
            ASSERTV(LINE, i, RESULT[i] == TTF::getIdentifier(*it));
        }

        // Backward iteration with `--`.

        i = LEN;
        for (CIter it = X.end(); it != X.begin(); ) {
            --it;
            --i;
            ASSERTV(LINE, i, RESULT[i] == TTF::getIdentifier(*it));
        }

        // Random access.

        const CIter B = X.begin();
        for (int j = 0; j < LEN; ++j) {
            const CIter J = B + j;
            ASSERTV(LINE, j, RESULT[j] == TTF::getIdentifier(*J));
            ASSERTV(LINE, j, RESULT[j] == TTF::getIdentifier(B[j]));
            ASSERTV(LINE, j, j == J - B);
            ASSERTV(LINE, j, B <= J);
            ASSERTV(LINE, j, J < X.end());
            ASSERTV(LINE, j, J == X.end() - (LEN - j));

            CIter K = X.end();
            K -= LEN - j;
            ASSERTV(LINE, j, J == K);

            CIter M = B;
            M += j;
            ASSERTV(LINE, j, J == M);

            const Iter  MJ  = mX.begin() + j;
            const CIter CMJ = MJ;  // conversion
            ASSERTV(LINE, j, CMJ == J);
        }

        ASSERTV(LINE, oam.isTotalSame());
    }
}

template <class TYPE>
void TestDriver<TYPE>::testCase21()
{
    // See test case 21 in `main` for the concerns and plan.

    bslma::TestAllocator oa("object", veryVeryVeryVerbose);
    bslma::TestAllocator scratch("scratch", veryVeryVeryVerbose);

    if (verbose) printf("\tWrap-around at every offset for each policy.\n");

    for (int pi = 0; pi < NUM_POLICIES; ++pi) {
        const Policy::Enum POLICY = POLICIES[pi];

        for (bsl::size_t cap = 0; cap <= 4; ++cap) {
            const bsl::size_t NUM_OFFSETS = cap ? cap : 1;

            for (bsl::size_t offset = 0; offset < NUM_OFFSETS; ++offset) {
                char        spec[32];
                bsl::size_t n = 0;
                for (bsl::size_t k = 0; k < cap; ++k) {
                    spec[n++] = static_cast<char>('A' + k);
                }
                for (bsl::size_t k = 0; k < offset; ++k) {
                    spec[n++] = '<';
                }
                for (bsl::size_t k = 0; k < offset; ++k) {
                    spec[n++] = static_cast<char>('F' + k);
                }
                spec[n] = '\0';

                bsl::string model(&scratch);
                bsl::size_t modelCap = cap;
                modelApply(&model, &modelCap, POLICY, spec);

                Obj mX(cap, POLICY, &oa);  const Obj& X = gg(&mX, spec);

                ASSERTV(POLICY, cap, offset, matches(X, model.c_str()));

                for (bsl::size_t k = 0; k < cap + 3; ++k) {
                    const char ID      = static_cast<char>('P' + k);
                    const bool AT_BACK = 0 == k % 2;

                    const bsl::string PRE(model, &scratch);
                    const bsl::size_t PRE_CAP = modelCap;
                    const int         EXP_RC  = modelPush(&model,
                                                          &modelCap,
                                                          POLICY,
                                                          ID,
                                                          AT_BACK);

                    int rc = -1;
                    BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                        if (OVERWRITE != POLICY) {
                            // strong guarantee

                            ASSERTV(PRE, matches(X, PRE.c_str()));
                            ASSERTV(PRE_CAP == X.capacity());
                        }

                        TestValue<TYPE> value(ID, &scratch);

                        rc = AT_BACK
                           ? mX.emplace_back(MoveUtil::move(value.object()))
                           : mX.emplace_front(MoveUtil::move(value.object()));

                        if (rc) {
                            ASSERTV(ID == TTF::getIdentifier(value.object()));
                        }
                    } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                    ASSERTV(POLICY, cap, offset, k, EXP_RC == rc);
                    ASSERTV(POLICY, cap, offset, k, model,
                            matches(X, model.c_str()));
                    ASSERTV(POLICY, cap, offset, k,
                            modelCap == X.capacity());
                    ASSERTV(POLICY, cap, offset, k,
                            expectedBlocks(X) == oa.numBlocksInUse());
                }
            }
        }
    }

    if (verbose) printf("\tMoving the element to be evicted.\n");

    for (bsl::size_t cap = 1; cap <= 4; ++cap) {
        for (bsl::size_t offset = 0; offset < cap; ++offset) {
            char        spec[32];
            bsl::size_t n = 0;
            for (bsl::size_t k = 0; k < cap; ++k) {
                spec[n++] = static_cast<char>('A' + k);
            }
            for (bsl::size_t k = 0; k < offset; ++k) {
                spec[n++] = static_cast<char>('F' + k);
            }
            spec[n] = '\0';

            bsl::string model(&scratch);
            bsl::size_t modelCap = cap;
            modelApply(&model, &modelCap, OVERWRITE, spec);

            Obj mX(cap, OVERWRITE, &oa);  const Obj& X = gg(&mX, spec);

            // Move the front (to be evicted) to the back.

            ASSERTV(cap, offset,
                    0 == mX.emplace_back(MoveUtil::move(mX.front())));
            model = model.substr(1) + model[0];
            ASSERTV(cap, offset, model, matches(X, model.c_str()));
            ASSERTV(cap, offset, expectedBlocks(X) == oa.numBlocksInUse());

            // Move the back (to be evicted) to the front.

            ASSERTV(cap, offset,
                    0 == mX.emplace_front(MoveUtil::move(mX.back())));
            model = model[model.size() - 1]
                  + model.substr(0, model.size() - 1);
            ASSERTV(cap, offset, model, matches(X, model.c_str()));
            ASSERTV(cap, offset, expectedBlocks(X) == oa.numBlocksInUse());
        }
    }
    ASSERTV(oa.numBlocksInUse(), 0 == oa.numBlocksInUse());
}

template <class TYPE>
void TestDriver<TYPE>::testCase21Aliasing()
{
    // See test case 21 in `main` for the concerns and plan.

    bslma::TestAllocator oa("object", veryVeryVeryVerbose);
    bslma::TestAllocator scratch("scratch", veryVeryVeryVerbose);

    for (int pi = 0; pi < NUM_POLICIES; ++pi) {
        const Policy::Enum POLICY = POLICIES[pi];

        for (bsl::size_t cap = 1; cap <= 4; ++cap) {
            for (bsl::size_t offset = 0; offset < cap; ++offset) {
                for (bsl::size_t idx = 0; idx < cap; ++idx) {
                    for (int back = 0; back < 2; ++back) {
                        char        spec[32];
                        bsl::size_t n = 0;
                        for (bsl::size_t k = 0; k < cap; ++k) {
                            spec[n++] = static_cast<char>('A' + k);
                        }
                        for (bsl::size_t k = 0; k < offset; ++k) {
                            spec[n++] = '<';
                        }
                        for (bsl::size_t k = 0; k < offset; ++k) {
                            spec[n++] = static_cast<char>('F' + k);
                        }
                        spec[n] = '\0';

                        bsl::string model(&scratch);
                        bsl::size_t modelCap = cap;
                        modelApply(&model, &modelCap, POLICY, spec);

                        Obj        mX(cap, POLICY, &oa);
                        const Obj& X = gg(&mX, spec);

                        ASSERTV(X.full());

                        const char ID     = model[idx];
                        const int  EXP_RC = modelPush(&model,
                                                      &modelCap,
                                                      POLICY,
                                                      ID,
                                                      back);

                        const int rc = back ? mX.emplace_back(X[idx])
                                            : mX.emplace_front(X[idx]);

                        ASSERTV(POLICY, cap, offset, idx, back,
                                EXP_RC == rc);
                        ASSERTV(POLICY, cap, offset, idx, back, model,
                                matches(X, model.c_str()));
                        ASSERTV(POLICY, cap, offset, idx, back,
                                modelCap == X.capacity());
                        ASSERTV(POLICY, cap, offset, idx, back,
                                expectedBlocks(X) == oa.numBlocksInUse());
                    }
                }
            }
        }
    }
    ASSERTV(oa.numBlocksInUse(), 0 == oa.numBlocksInUse());
}

                       // ===========================
                       // Benchmark support (case -1)
                       // ===========================

/// Return a benchmark value of the (template parameter) type `VALUE` made
/// from the specified `i`.
template <class VALUE>
VALUE makeBenchValue(bsl::size_t i);

template <>
int makeBenchValue<int>(bsl::size_t i)
{
    return static_cast<int>(i);
}

template <>
bsl::string makeBenchValue<bsl::string>(bsl::size_t i)
{
    return bsl::string(1 + i % 15, static_cast<char>('a' + i % 26));
}

/// Return a number that depends on the specified `value`.
inline
bsl::size_t benchChecksum(int value)
{
    return static_cast<bsl::size_t>(value);
}

/// Return a number that depends on the specified `value`.
inline
bsl::size_t benchChecksum(const bsl::string& value)
{
    return value.size();
}

/// Add the specified `value` to the back of the specified `window`, first
/// removing the front element if `window` already holds the specified
/// `windowSize` elements.  Note that the overflow policy of a ring buffer
/// does this for `e_OVERWRITE`.
template <class VALUE>
inline
void benchWindowPush(bdlc::RingBuffer<VALUE> *window,
                     bsl::size_t              windowSize,
                     const VALUE&             value)
{
    (void)windowSize;
    window->push_back(value);
}

template <class VALUE>
inline
void benchWindowPush(bsl::deque<VALUE> *window,
                     bsl::size_t        windowSize,
                     const VALUE&       value)
{
    if (window->size() == windowSize) {
        window->pop_front();
    }
    window->push_back(value);
}

/// Time the specified `numOps` operations on the specified `queue`, which
/// holds the specified `queueSize` elements, as a FIFO queue in a steady
/// state (each operation pushes a value at the back and pops the front),
/// using the specified `values` (cyclically), and return the average time
/// of an operation in nanoseconds.  Add to the specified `checksum` a value
/// that depends on every popped element.
template <class QUEUE, class VALUE>
double benchFifo(QUEUE                     *queue,
                 bsl::size_t                queueSize,
                 const bsl::vector<VALUE>&  values,
                 bsl::size_t                numOps,
                 bsl::size_t               *checksum)
{
    for (bsl::size_t i = 0; i < queueSize; ++i) {
        queue->push_back(values[i % values.size()]);
    }

    bsls::Stopwatch timer;
    bsl::size_t     sum = 0;

    timer.start();
    for (bsl::size_t i = 0; i < numOps; ++i) {
        queue->push_back(values[i % values.size()]);
        sum += benchChecksum(queue->front());
        queue->pop_front();
    }
    timer.stop();

    *checksum += sum;
    return timer.accumulatedWallTime() * 1e9 / static_cast<double>(numOps);
}

/// Time the specified `numPasses` passes of reading every element of the
/// specified `queue` by index, and return the average time per element in
/// nanoseconds.  Add to the specified `checksum` a value that depends on
/// every element read.
template <class QUEUE>
double benchIndex(const QUEUE&  queue,
                  bsl::size_t   numPasses,
                  bsl::size_t  *checksum)
{
    bsls::Stopwatch   timer;
    bsl::size_t       sum = 0;
    const bsl::size_t n   = queue.size();

    timer.start();
    for (bsl::size_t pass = 0; pass < numPasses; ++pass) {
        for (bsl::size_t i = 0; i < n; ++i) {
            sum += benchChecksum(queue[i]);
        }
    }
    timer.stop();

    *checksum += sum;
    return timer.accumulatedWallTime() * 1e9
         / static_cast<double>(numPasses * n);
}

/// Time the specified `numOps` additions to the specified `window`, which
/// keeps the most recent specified `windowSize` elements, using the
/// specified `values` (cyclically), and return the average time of an
/// addition in nanoseconds.  Add to the specified `checksum` a value that
/// depends on the final contents of `window`.
template <class WINDOW, class VALUE>
double benchWindow(WINDOW                    *window,
                   bsl::size_t                windowSize,
                   const bsl::vector<VALUE>&  values,
                   bsl::size_t                numOps,
                   bsl::size_t               *checksum)
{
    bsls::Stopwatch timer;

    timer.start();
    for (bsl::size_t i = 0; i < numOps; ++i) {
        benchWindowPush(window, windowSize, values[i % values.size()]);
    }
    timer.stop();

    *checksum += window->size() + benchChecksum(window->front());
    return timer.accumulatedWallTime() * 1e9 / static_cast<double>(numOps);
}

/// Run the benchmarks of case -1 for elements of the (template parameter)
/// type `VALUE`, named by the specified `typeName`, holding the specified
/// `size` elements, and print one line of results: the times (in
/// nanoseconds) of a steady-state FIFO operation, of an addition to a
/// sliding window, and of a read by index, and the number of bytes
/// allocated to hold `size` elements, each for `bdlc::RingBuffer` and then
/// `bsl::deque`.
template <class VALUE>
void benchmark(const char *typeName, bsl::size_t size)
{
    const bsl::size_t k_TOTAL_OPS = 20000000;

    bslma::NewDeleteAllocator nda;
    bsl::vector<VALUE>        values(&nda);
    for (bsl::size_t i = 0; i < 1024; ++i) {
        values.push_back(makeBenchValue<VALUE>(i));
    }

    const bsl::size_t numPasses = k_TOTAL_OPS / size;
    bsl::size_t       ringSum   = 0;
    bsl::size_t       dequeSum  = 0;

    double ringFifo, dequeFifo, ringWindow, dequeWindow, ringIndex, dequeIndex;
    {
        bdlc::RingBuffer<VALUE> ring(size, Policy::e_GROW, &nda);
        bsl::deque<VALUE>       deque(&nda);

        ringFifo  = benchFifo(&ring,  size, values, k_TOTAL_OPS, &ringSum);
        dequeFifo = benchFifo(&deque, size, values, k_TOTAL_OPS, &dequeSum);

        ringIndex  = benchIndex(ring,  numPasses, &ringSum);
        dequeIndex = benchIndex(deque, numPasses, &dequeSum);
    }
    {
        bdlc::RingBuffer<VALUE> ring(size, Policy::e_OVERWRITE, &nda);
        bsl::deque<VALUE>       deque(&nda);

        ringWindow  = benchWindow(&ring,  size, values, k_TOTAL_OPS, &ringSum);
        dequeWindow = benchWindow(&deque, size, values, k_TOTAL_OPS,
                                  &dequeSum);
    }

    bsls::Types::Int64 ringBytes, dequeBytes;
    {
        bslma::TestAllocator    ta;
        bdlc::RingBuffer<VALUE> ring(size, Policy::e_SATURATE, &ta);
        for (bsl::size_t i = 0; i < size; ++i) {
            ring.push_back(values[0]);
        }
        ringBytes = ta.numBytesInUse();
    }
    {
        bslma::TestAllocator ta;
        bsl::deque<VALUE>    deque(&ta);
        for (bsl::size_t i = 0; i < size; ++i) {
            deque.push_back(values[0]);
        }
        dequeBytes = ta.numBytesInUse();
    }

    ASSERTV(typeName, size, ringSum, dequeSum, ringSum == dequeSum);

    printf("%-6s %8d | fifo %6.2f %6.2f | window %6.2f %6.2f | "
           "index %5.2f %5.2f | bytes %9lld %9lld\n",
           typeName,
           static_cast<int>(size),
           ringFifo,
           dequeFifo,
           ringWindow,
           dequeWindow,
           ringIndex,
           dequeIndex,
           static_cast<long long>(ringBytes),
           static_cast<long long>(dequeBytes));
}

// ============================================================================
//                               USAGE EXAMPLE
// ----------------------------------------------------------------------------

// ============================================================================
//                            MAIN PROGRAM
// ----------------------------------------------------------------------------

int main(int argc, char *argv[])
{
    int            test = argc > 1 ? atoi(argv[1]) : 0;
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
      case 22: {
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

///Usage
///-----
// In this section we show intended use of this component.
//
///Example 1: Tracking the Most Recent Measurements
/// - - - - - - - - - - - - - - - - - - - - - - - -
// Suppose we are monitoring the latency of a service, and we want to report
// the average of the most recent few measurements (a "moving average")
// without the memory used growing over time.  A ring buffer with the
// `e_OVERWRITE` policy retains exactly the most recent `capacity()`
// measurements.
//
// First, we create a ring buffer that retains the 4 most recent latencies
// (in milliseconds):
// ```
    bslma::TestAllocator oa("object", veryVeryVeryVerbose);

    bdlc::RingBuffer<int> latencies(
                                   4,
                                   bdlc::RingBufferOverflowPolicy::e_OVERWRITE,
                                   &oa);

    ASSERT(0 == latencies.size());
    ASSERT(4 == latencies.capacity());
// ```
// Then, we record six measurements.  Once the buffer is full, each new
// measurement evicts the oldest one:
// ```
    const int measurements[] = { 10, 20, 30, 40, 50, 60 };

    for (int i = 0; i < 6; ++i) {
        int rc = latencies.push_back(measurements[i]);
        ASSERT(0 == rc);
    }

    ASSERT(4 == latencies.size());
    ASSERT(latencies.full());
    ASSERT(30 == latencies.front());
    ASSERT(60 == latencies.back());
// ```
// Next, we compute the moving average of the retained measurements:
// ```
    int sum = 0;
    for (bdlc::RingBuffer<int>::const_iterator it  = latencies.cbegin();
                                               it != latencies.cend();
                                             ++it) {
        sum += *it;
    }

    ASSERT(45 == sum / static_cast<int>(latencies.size()));
// ```
// Finally, note that no memory was allocated after the buffer was created:
// ```
    ASSERT(1 == oa.numAllocations());
// ```
//
///Example 2: A Bounded Queue of Pending Requests
/// - - - - - - - - - - - - - - - - - - - - - - -
// Suppose we want to accept at most 2 pending requests, and turn away any
// further requests until a pending request has been handled.  A ring buffer
// with the `e_SATURATE` policy rejects new elements when it is full.
//
// First, we create a ring buffer with room for 2 requests:
// ```
    bdlc::RingBuffer<bsl::string> pending(
                                    2,
                                    bdlc::RingBufferOverflowPolicy::e_SATURATE,
                                    &oa);
// ```
// Then, we add three requests and observe that the third is rejected:
// ```
    ASSERT(0 == pending.push_back("first"));
    ASSERT(0 == pending.push_back("second"));
    ASSERT(0 != pending.push_back("third"));

    ASSERT(2 == pending.size());
// ```
// Finally, we handle the oldest request, which makes room for another one:
// ```
    ASSERT("first" == pending.front());
    pending.pop_front();

    ASSERT(0 == pending.push_back("third"));
    ASSERT("second" == pending[0]);
    ASSERT("third"  == pending[1]);
// ```
      } break;
      case 21: {
        // --------------------------------------------------------------------
        // EMPLACE_BACK AND EMPLACE_FRONT
        //
        // Concerns:
        // 1. `emplace_back` and `emplace_front` apply the overflow policy
        //    correctly when the elements wrap at every offset, returning the
        //    same status as the corresponding `push_*` method.
        //
        // 2. Any number of arguments (0 .. 3 tested) is forwarded to the
        //    constructor of `VALUE` with its value category preserved.
        //
        // 3. The allocator of the buffer is passed to the constructor of an
        //    allocator-aware `VALUE` (for both the legacy and the bsl
        //    allocator models), and no memory comes from the default
        //    allocator.
        //
        // 4. A rejected element is not constructed, and its arguments are not
        //    moved from.
        //
        // 5. The operations are exception neutral: under `e_GROW` and
        //    `e_SATURATE` the buffer is unchanged if an exception is thrown,
        //    and under `e_OVERWRITE` the buffer is unchanged if constructing
        //    the new element throws.
        //
        // 6. Emplacing an element of the buffer itself (aliasing), or an
        //    object derived from one, works for every element position and
        //    policy, including when the operation grows the buffer or evicts
        //    that very element.
        //
        // 7. Move-only and allocating `bsltf` types are supported.
        //
        // Plan:
        // 1. For each policy, each capacity in [0 .. 4], and each wrap
        //    offset, emplace several more elements than the capacity at
        //    alternating ends by moving a test value, in an
        //    exception-injection loop, comparing against a model, for every
        //    move-insertable `bsltf` type.  Check the value at the start of
        //    each iteration for `e_GROW` and `e_SATURATE`, and check that a
        //    rejected value is not moved from.  (C-1,4,5,7)
        //
        // 2. Under `e_OVERWRITE`, move the element to be evicted into
        //    `emplace_*` of a full buffer.  (C-6)
        //
        // 3. For each copy-insertable `bsltf` type, policy, full buffer, and
        //    element position, emplace a copy of that element at each end
        //    and compare against the model.  (C-6)
        //
        // 4. Emplace `bsltf::EmplacableTestType` objects from 0 .. 3
        //    `bsltf::ArgumentType` arguments, some moved, and check the value
        //    of the new element and the move state of each argument,
        //    including for a rejected element.  (C-2,4)
        //
        // 5. Emplace `bsltf::AllocTestType` and `bsl::string` objects from
        //    non-`VALUE` arguments and check the allocator of each element
        //    and that the default allocator is unused.  (C-3)
        //
        // 6. Emplace into a full `e_OVERWRITE` buffer of
        //    `bsltf::MoveOnlyAllocTestType` in an exception-injection loop,
        //    checking that the value is unchanged at the start of each
        //    iteration.  (C-5)
        //
        // 7. Emplace a `bsl::string` built from the iterators or the
        //    characters of the element to be evicted.  (C-6)
        //
        // Testing:
        //   int emplace_back(ARGS&&... arguments);
        //   int emplace_front(ARGS&&... arguments);
        //   CONCERN: emplacing an element of the buffer itself (aliasing)
        // --------------------------------------------------------------------

        if (verbose) printf("\nEMPLACE_BACK AND EMPLACE_FRONT"
                            "\n==============================\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase21,
                                                 TEST_TYPES_MOVABLE);

        if (verbose) printf("\tAliasing.\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase21Aliasing,
                                                 TEST_TYPES_COPYABLE);

        if (verbose) printf("\tForwarding of 0 to 3 arguments.\n");
        {
            typedef bsltf::EmplacableTestType ET;
            typedef bsltf::ArgumentType<1>    A1;
            typedef bsltf::ArgumentType<2>    A2;
            typedef bsltf::ArgumentType<3>    A3;
            typedef bsltf::CopyMoveState      CMS;
            typedef bdlc::RingBuffer<ET>      EObj;

            bslma::TestAllocator oa("object", veryVeryVeryVerbose);

            for (int pi = 0; pi < NUM_POLICIES; ++pi) {
                const Policy::Enum POLICY = POLICIES[pi];

                EObj mX(2, POLICY, &oa);  const EObj& X = mX;

                ASSERTV(POLICY, 0 == mX.emplace_back());
                ASSERTV(POLICY, ET() == X.back());

                {
                    A1 a1(1);
                    A2 a2(2);

                    ASSERTV(POLICY,
                            0 == mX.emplace_front(MoveUtil::move(a1), a2));
                    ASSERTV(POLICY, ET(A1(1), A2(2)) == X.front());
                    ASSERTV(POLICY,  CMS::isMovedFrom(a1));
                    ASSERTV(POLICY, !CMS::isMovedFrom(a2));
                }

                // `X` is now full.

                {
                    A1 a1(4);
                    A2 a2(5);
                    A3 a3(6);

                    const int EXP_RC = SATURATE == POLICY ? 1 : 0;
                    const int rc = mX.emplace_back(a1,
                                                   MoveUtil::move(a2),
                                                   MoveUtil::move(a3));

                    ASSERTV(POLICY, rc, EXP_RC == !!rc);
                    ASSERTV(POLICY, !CMS::isMovedFrom(a1));
                    ASSERTV(POLICY, !rc == CMS::isMovedFrom(a2));
                    ASSERTV(POLICY, !rc == CMS::isMovedFrom(a3));

                    const ET EXP_NEW(A1(4), A2(5), A3(6));
                    const ET EXP_OLD(A1(1), A2(2));

                    switch (POLICY) {
                      case Policy::e_GROW: {
                        ASSERTV(3 == X.size() && 4 == X.capacity());
                        ASSERTV(EXP_OLD == X[0] && ET() == X[1]);
                        ASSERTV(EXP_NEW == X[2]);
                      } break;
                      case Policy::e_SATURATE: {
                        ASSERTV(2 == X.size());
                        ASSERTV(EXP_OLD == X[0] && ET() == X[1]);
                      } break;
                      case Policy::e_OVERWRITE: {
                        ASSERTV(2 == X.size());
                        ASSERTV(ET() == X[0] && EXP_NEW == X[1]);
                      } break;
                    }
                }
            }
            ASSERTV(0 == oa.numBlocksInUse());
        }

        if (verbose) printf("\tAllocator propagation.\n");
        {
            typedef bdlc::RingBuffer<bsltf::AllocTestType> AObj;
            typedef bdlc::RingBuffer<bsl::string>          SObj;

            bslma::TestAllocator oa("object", veryVeryVeryVerbose);

            for (int pi = 0; pi < NUM_POLICIES; ++pi) {
                const Policy::Enum POLICY = POLICIES[pi];
                const int          EXP_RC = SATURATE == POLICY ? 1 : 0;

                AObj mX(1, POLICY, &oa);  const AObj& X = mX;

                ASSERTV(POLICY, 0 == mX.emplace_back(7));
                ASSERTV(POLICY, 7 == X.back().data());
                ASSERTV(POLICY, &oa == X.back().allocator());

                ASSERTV(POLICY, EXP_RC == mX.emplace_front(8));
                ASSERTV(POLICY, (EXP_RC ? 7 : 8) == X.front().data());
                for (bsl::size_t i = 0; i < X.size(); ++i) {
                    ASSERTV(POLICY, i, &oa == X[i].allocator());
                }

                SObj mY(1, POLICY, &oa);  const SObj& Y = mY;

                ASSERTV(POLICY, 0 == mY.emplace_back(40, 'x'));
                ASSERTV(POLICY, bsl::string(40, 'x', &oa) == Y.back());

                ASSERTV(POLICY, EXP_RC == mY.emplace_front(50, 'y'));
                ASSERTV(POLICY,
                        (EXP_RC ? 40u : 50u) == Y.front().size());
                for (bsl::size_t i = 0; i < Y.size(); ++i) {
                    ASSERTV(POLICY, i,
                            &oa == Y[i].get_allocator().mechanism());
                }
            }
            ASSERTV(0 == oa.numBlocksInUse());
        }

        if (verbose) printf("\tException safety under `e_OVERWRITE`.\n");
        {
            typedef bsltf::MoveOnlyAllocTestType MT;

            bslma::TestAllocator oa("object", veryVeryVeryVerbose);

            bdlc::RingBuffer<MT>        mX(2, OVERWRITE, &oa);
            const bdlc::RingBuffer<MT>& X = mX;

            ASSERT(0 == mX.emplace_back(1));
            ASSERT(0 == mX.emplace_back(2));

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                ASSERTV(X.size(), 2 == X.size());
                ASSERTV(X[0].data(), 1 == X[0].data());
                ASSERTV(X[1].data(), 2 == X[1].data());

                ASSERT(0 == mX.emplace_back(3));
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(2 == X.size() && 2 == X[0].data() && 3 == X[1].data());

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                ASSERTV(X.size(), 2 == X.size());
                ASSERTV(X[0].data(), 2 == X[0].data());
                ASSERTV(X[1].data(), 3 == X[1].data());

                ASSERT(0 == mX.emplace_front(4));
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(2 == X.size() && 4 == X[0].data() && 2 == X[1].data());
            ASSERTV(oa.numBlocksInUse(), 3 == oa.numBlocksInUse());
        }

        if (verbose) printf("\tAliasing with non-`VALUE` arguments.\n");
        {
            bslma::TestAllocator oa("object", veryVeryVeryVerbose);

            const char *const LONG1 = "a string too long for the short buffer";
            const char *const LONG2 = "another string that has to allocate";

            typedef bdlc::RingBuffer<bsl::string> SObj;

            SObj mX(2, OVERWRITE, &oa);  const SObj& X = mX;

            ASSERT(0 == mX.emplace_back(LONG1));
            ASSERT(0 == mX.emplace_back(LONG2));

            ASSERT(0 == mX.emplace_back(X.front().begin(), X.front().end()));
            ASSERT(2 == X.size() && LONG2 == X[0] && LONG1 == X[1]);

            ASSERT(0 == mX.emplace_front(X.back().c_str()));
            ASSERT(2 == X.size() && LONG1 == X[0] && LONG2 == X[1]);

            ASSERT(3 == oa.numBlocksInUse());
        }
      } break;
      case 20: {
        // --------------------------------------------------------------------
        // TYPE TRAITS
        //
        // Concerns:
        // 1. `RingBuffer` declares `bslma::UsesBslmaAllocator`,
        //    `bslmf::IsBitwiseMoveable`, and `bslalg::HasStlIterators` for
        //    any element type.
        //
        // 2. `allocator_type` is `bsl::allocator<>`.
        //
        // Plan:
        // 1. Use `BSLMF_ASSERT` for several element types.  (C-1,2)
        //
        // Testing:
        //   CONCERN: `RingBuffer` has the necessary type traits
        // --------------------------------------------------------------------

        if (verbose) printf("\nTYPE TRAITS"
                            "\n===========\n");

#define TEST_TRAITS(TYPE)                                                     \
        BSLMF_ASSERT(                                                         \
                   bslma::UsesBslmaAllocator<bdlc::RingBuffer<TYPE> >::value);\
        BSLMF_ASSERT(                                                         \
                    bslmf::IsBitwiseMoveable<bdlc::RingBuffer<TYPE> >::value);\
        BSLMF_ASSERT(                                                         \
                     bslalg::HasStlIterators<bdlc::RingBuffer<TYPE> >::value);\
        BSLMF_ASSERT((bsl::is_same<                                           \
                            bdlc::RingBuffer<TYPE>::allocator_type,           \
                            bsl::allocator<> >::value));

        TEST_TRAITS(int);
        TEST_TRAITS(bsl::string);
        TEST_TRAITS(bsltf::AllocTestType);
        TEST_TRAITS(bsltf::MoveOnlyAllocTestType);

#undef TEST_TRAITS
      } break;
      case 19: {
        // --------------------------------------------------------------------
        // INITIALIZER-LIST CONSTRUCTOR
        //
        // Concerns:
        // 1. The object holds the listed values in order, has capacity equal
        //    to their number, and has the `e_GROW` policy.
        //
        // 2. The supplied (or default) allocator is used.
        //
        // 3. The constructor is exception neutral.
        //
        // Plan:
        // 1. Construct from lists of length 0 .. 3 with and without an
        //    allocator, in an exception-injection loop.  (C-1..3)
        //
        // Testing:
        //   RingBuffer(initializer_list<VALUE>, const allocator_type& = {});
        // --------------------------------------------------------------------

        if (verbose) printf("\nINITIALIZER-LIST CONSTRUCTOR"
                            "\n============================\n");

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
        typedef bdlc::RingBuffer<int> Obj;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        {
            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                const Obj X({ 1, 2, 3 }, &oa);

                ASSERT(3 == X.size());
                ASSERT(3 == X.capacity());
                ASSERT(X.full());
                ASSERT(GROW == X.overflowPolicy());
                ASSERT(1 == X[0] && 2 == X[1] && 3 == X[2]);
                ASSERT(&oa == X.get_allocator().mechanism());
                ASSERT(1 == oa.numBlocksInUse());
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
        }
        {
            const Obj X({}, &oa);

            ASSERT(0 == X.size());
            ASSERT(0 == X.capacity());
            ASSERT(0 == oa.numBlocksInUse());
        }
        {
            bslma::TestAllocator         da("default", veryVeryVeryVerbose);
            bslma::DefaultAllocatorGuard dag(&da);

            Obj mX = { 7 };  const Obj& X = mX;

            ASSERT(1 == X.size());
            ASSERT(7 == X.front());
            ASSERT(&da == X.get_allocator().mechanism());
            ASSERT(1 == da.numBlocksInUse());

            ASSERT(0 == mX.push_back(8));
            ASSERT(2 == X.capacity());
        }
        {
            typedef bdlc::RingBuffer<bsl::string> SObj;

            bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

            const bsl::string A("a string long enough to allocate memory",
                                &sa);
            const bsl::string B("b", &sa);

            // The elements of the `initializer_list` itself are copies made
            // with the default allocator.

            bslma::TestAllocator         da("default", veryVeryVeryVerbose);
            bslma::DefaultAllocatorGuard dag(&da);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                const SObj X({ A, B }, &oa);

                ASSERT(2 == X.size());
                ASSERT(A == X[0]);
                ASSERT(B == X[1]);
                ASSERT(&oa == X[0].get_allocator().mechanism());
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERT(0 == oa.numBlocksInUse());
        }
#else
        if (verbose) printf("\tNot supported on this platform.\n");
#endif
      } break;
      case 18: {
        // --------------------------------------------------------------------
        // ITERATORS
        //
        // Concerns:
        // 1. `begin`/`end` (and their `const` and `c` variants) delimit the
        //    elements in order from front to back, including when the elements
        //    wrap around the end of the storage.
        //
        // 2. The reverse iterators visit the elements from back to front.
        //
        // 3. The iterators are random access: `+`, `-`, `+=`, `[]`, `<`, and
        //    the difference of two iterators behave as for a contiguous array.
        //
        // 4. `iterator` converts to `const_iterator`, and dereferencing a
        //    modifiable iterator gives the address of the element.
        //
        // 5. The iterator types have random-access iterator category.
        //
        // Plan:
        // 1. For each row of the default table, create the object and compare
        //    the sequence obtained by each iteration method with the expected
        //    result.  (C-1,2)
        //
        // 2. For each position, compare random-access operations with
        //    `operator[]`.  (C-3,4)
        //
        // 3. Use `bsl::is_same` on the iterator category.  (C-5)
        //
        // Testing:
        //   iterator begin();
        //   iterator end();
        //   reverse_iterator rbegin();
        //   reverse_iterator rend();
        //   const_iterator begin() const;
        //   const_iterator cbegin() const;
        //   const_iterator end() const;
        //   const_iterator cend() const;
        //   const_reverse_iterator crbegin() const;
        //   const_reverse_iterator rbegin() const;
        //   const_reverse_iterator crend() const;
        //   const_reverse_iterator rend() const;
        // --------------------------------------------------------------------

        if (verbose) printf("\nITERATORS"
                            "\n=========\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase18,
                                                 TEST_TYPES_MOVABLE);
      } break;
      case 17: {
        // --------------------------------------------------------------------
        // RESERVE
        //
        // Concerns:
        // 1. `reserve(n)` with `n > capacity()` sets the capacity to exactly
        //    `n` and preserves the value, including for wrapped buffers.
        //
        // 2. `reserve(n)` with `n <= capacity()` has no effect and allocates
        //    no memory.
        //
        // 3. The storage is allocated from the object allocator, and the old
        //    storage is released.
        //
        // 4. `reserve` provides the strong exception-safety guarantee.
        //
        // 5. After `reserve`, elements can be added up to the new capacity
        //    without allocating storage (for every policy).
        //
        // Plan:
        // 1. For each row of the default table and for several new capacities,
        //    call `reserve` inside an exception-injection loop, verifying at
        //    the start of each iteration that the value is unchanged.
        //    (C-1..4)
        //
        // 2. Fill the buffer up to the new capacity and check that no storage
        //    is allocated (other than by the elements).  (C-5)
        //
        // Testing:
        //   void reserve(size_type newCapacity);
        //   CONCERN: growth while wrapped is exception neutral
        // --------------------------------------------------------------------

        if (verbose) printf("\nRESERVE"
                            "\n=======\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase17,
                                                 TEST_TYPES_COPYABLE);
      } break;
      case 16: {
        // --------------------------------------------------------------------
        // ELEMENT ACCESS AND REMOVAL
        //
        // Concerns:
        // 1. The modifiable `operator[]`, `front`, and `back` return
        //    references to the same elements as their `const` counterparts.
        //
        // 2. `pop_front` and `pop_back` remove the correct element and release
        //    any memory the element held, including at the wrap point.
        //
        // 3. `clear` removes all elements, releasing their memory but not the
        //    storage; the capacity and policy are unchanged.
        //
        // 4. Precondition violations are detected in SAFE mode.
        //
        // Plan:
        // 1. For each row of the default table, compare addresses obtained
        //    from the modifiable and `const` accessors.  (C-1)
        //
        // 2. Remove elements from alternating ends, verifying the remaining
        //    value and allocator usage after each removal.  (C-2)
        //
        // 3. `clear` a copy of each object and verify.  (C-3)
        //
        // 4. Use `ASSERT_SAFE_FAIL` on an empty object.  (C-4)
        //
        // Testing:
        //   reference operator[](size_type index);
        //   reference back();
        //   reference front();
        // --------------------------------------------------------------------

        if (verbose) printf("\nELEMENT ACCESS AND REMOVAL"
                            "\n==========================\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase16,
                                                 TEST_TYPES_MOVABLE);
      } break;
      case 15: {
        // --------------------------------------------------------------------
        // PUSH_BACK AND PUSH_FRONT (MOVE)
        //
        // Concerns:
        // 1. `push_back(MovableRef)` and `push_front(MovableRef)` apply the
        //    overflow policy correctly when the elements wrap at every offset.
        //
        // 2. A rejected element is not moved from.
        //
        // 3. Moving the element that would be evicted (aliasing) under
        //    `e_OVERWRITE` leaves the buffer with that element at the other
        //    end.
        //
        // 4. Move-only types are supported.
        //
        // 5. The operations are exception neutral.
        //
        // Plan:
        // 1. For each policy, each capacity in [0 .. 4], and each wrap offset,
        //    push several more elements than the capacity at alternating ends,
        //    in an exception-injection loop, comparing against a model.
        //    (C-1,4,5)
        //
        // 2. For `e_SATURATE`, verify the identifier of a rejected value.
        //    (C-2)
        //
        // 3. For `e_OVERWRITE`, move the front into `push_back` and the back
        //    into `push_front` of a full buffer.  (C-3)
        //
        // Testing:
        //   CONCERN: `push_*(MovableRef)` supports move-only types
        // --------------------------------------------------------------------

        if (verbose) printf("\nPUSH_BACK AND PUSH_FRONT (MOVE)"
                            "\n===============================\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase15,
                                                 TEST_TYPES_MOVABLE);
      } break;
      case 14: {
        // --------------------------------------------------------------------
        // PUSH_BACK AND PUSH_FRONT (COPY)
        //
        // Concerns:
        // 1. `push_back(const VALUE&)` and `push_front(const VALUE&)` apply
        //    the overflow policy correctly when the elements wrap at every
        //    offset: `e_GROW` reallocates (doubling), `e_SATURATE` rejects
        //    with a non-zero status, and `e_OVERWRITE` evicts the opposite
        //    end.
        //
        // 2. The source value is unchanged.
        //
        // 3. The operations are exception neutral; growth while wrapped
        //    preserves the value if an exception is thrown.
        //
        // 4. Pushing an element of the buffer itself (aliasing) works for
        //    every element position and policy, including when it triggers
        //    growth or eviction of that very element.
        //
        // 5. All memory comes from the object allocator.
        //
        // 6. Under `e_OVERWRITE`, each evicted element is destroyed exactly
        //    once, and the remaining elements are destroyed with the buffer.
        //
        // Plan:
        // 1. For each policy, each capacity in [0 .. 4], and each wrap offset,
        //    push several more elements than the capacity at alternating ends,
        //    in an exception-injection loop, comparing against a model.
        //    (C-1,2,3,5)
        //
        // 2. For each policy, full buffer, and element position, push a copy
        //    of that element at each end and compare against the model.  (C-4)
        //
        // 3. Push more elements than the capacity into an `e_OVERWRITE`
        //    buffer of a type that counts its live objects, and check the
        //    count after each push and after the buffer is destroyed.  (C-6)
        //
        // Testing:
        //   int push_back(const VALUE& value);
        //   int push_front(const VALUE& value);
        //   CONCERN: wrap-around at every offset for each policy
        //   CONCERN: an evicted element is destroyed exactly once
        //   CONCERN: pushing an element of the buffer itself (aliasing)
        // --------------------------------------------------------------------

        if (verbose) printf("\nPUSH_BACK AND PUSH_FRONT (COPY)"
                            "\n===============================\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase14,
                                                 TEST_TYPES_COPYABLE);

        if (verbose) printf("\tAn evicted element is destroyed once.\n");
        {
            // Concern: under `e_OVERWRITE`, each evicted element is destroyed
            // exactly once, and every element is destroyed when the buffer
            // is destroyed.

            CountedValue::resetCounts();

            bslma::TestAllocator oa("object", veryVeryVeryVerbose);
            {
                bdlc::RingBuffer<CountedValue> mX(3, OVERWRITE, &oa);

                for (int i = 0; i < 10; ++i) {
                    const CountedValue V(i);  // live: 1 + buffer

                    ASSERT(0 == mX.push_back(V));

                    const int live = CountedValue::numCreated()
                                   - CountedValue::numDestroyed();
                    const int expSize = i < 3 ? i + 1 : 3;

                    ASSERTV(i, live, 1 + expSize == live);
                    ASSERTV(i, expSize == static_cast<int>(mX.size()));
                    ASSERTV(i, (i < 3 ? 0 : i - 2) == mX.front().id());
                    ASSERTV(i, i == mX.back().id());
                }
                for (int i = 0; i < 4; ++i) {
                    const CountedValue V(100 + i);

                    ASSERT(0 == mX.push_front(V));

                    const int live = CountedValue::numCreated()
                                   - CountedValue::numDestroyed();
                    ASSERTV(i, live, 4 == live);
                    ASSERTV(i, 100 + i == mX.front().id());
                }
            }
            ASSERTV(CountedValue::numCreated(),
                    CountedValue::numDestroyed(),
                    CountedValue::numCreated()
                                            == CountedValue::numDestroyed());
            ASSERT(0 == oa.numBlocksInUse());
        }
      } break;
      case 13: {
        // --------------------------------------------------------------------
        // MOVE-ASSIGNMENT OPERATOR
        //
        // Concerns:
        // 1. The target gets the value, capacity, and policy of the source;
        //    its allocator is unchanged.
        //
        // 2. With equal allocators, no memory is allocated and the source is
        //    left empty with a capacity of 0.
        //
        // 3. With different allocators, the source keeps its size, the memory
        //    comes from the target's allocator, and the operation is exception
        //    neutral with the strong guarantee.
        //
        // 4. Self-move-assignment has no effect.
        //
        // 5. The return value is a reference to the target.
        //
        // Plan:
        // 1. For each pair of rows of the default table, move-assign with the
        //    same and with a different allocator, in an exception-injection
        //    loop, checking the target's value at the start of each iteration.
        //    (C-1..3,5)
        //
        // 2. Move-assign each object to itself.  (C-4)
        //
        // Testing:
        //   RingBuffer& operator=(MovableRef<RingBuffer> rhs);
        // --------------------------------------------------------------------

        if (verbose) printf("\nMOVE-ASSIGNMENT OPERATOR"
                            "\n========================\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase13,
                                                 TEST_TYPES_MOVABLE);
      } break;
      case 12: {
        // --------------------------------------------------------------------
        // EXTENDED MOVE CONSTRUCTOR
        //
        // Concerns:
        // 1. The new object has the value, capacity, and policy of the
        //    original and uses the supplied allocator.
        //
        // 2. With the same allocator as the original, no memory is allocated
        //    and the original is left empty with a capacity of 0.
        //
        // 3. With a different allocator, all memory comes from the supplied
        //    allocator, the original keeps its size and capacity, and the
        //    constructor is exception neutral.
        //
        // Plan:
        // 1. For each row of the default table, move-construct with the same
        //    allocator and verify.  (C-1,2)
        //
        // 2. Move-construct with a different allocator in an
        //    exception-injection loop (recreating the original in each
        //    iteration) and verify.  (C-1,3)
        //
        // Testing:
        //   RingBuffer(MovableRef<RingBuffer>, const allocator_type&);
        // --------------------------------------------------------------------

        if (verbose) printf("\nEXTENDED MOVE CONSTRUCTOR"
                            "\n=========================\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase12,
                                                 TEST_TYPES_MOVABLE);
      } break;
      case 11: {
        // --------------------------------------------------------------------
        // MOVE CONSTRUCTOR
        //
        // Concerns:
        // 1. The new object has the value, capacity, policy, and allocator of
        //    the original.
        //
        // 2. No memory is allocated, and the original is left empty with a
        //    capacity of 0 and its policy and allocator unchanged.
        //
        // 3. The original remains usable, and destroying it does not affect
        //    the new object.
        //
        // Plan:
        // 1. For each row of the default table, move-construct from a
        //    heap-allocated original, verify both objects, then add to and
        //    destroy the original and verify the new object again.  (C-1..3)
        //
        // Testing:
        //   RingBuffer(MovableRef<RingBuffer> original);
        // --------------------------------------------------------------------

        if (verbose) printf("\nMOVE CONSTRUCTOR"
                            "\n================\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase11,
                                                 TEST_TYPES_MOVABLE);
      } break;
      case 10: {
        // --------------------------------------------------------------------
        // BDEX STREAMING
        //   `RingBuffer` does not support BDEX streaming.
        //
        // Concerns:
        // 1. None: `RingBuffer` does not provide BDEX streaming.
        //
        // Plan:
        // 1. None.  (C-1)
        //
        // Testing:
        //   BDEX STREAMING (not applicable)
        // --------------------------------------------------------------------

        if (verbose) printf("\nBDEX STREAMING"
                            "\n==============\n");
      } break;
      case 9: {
        // --------------------------------------------------------------------
        // COPY-ASSIGNMENT OPERATOR
        //
        // Concerns:
        // 1. The target gets the value, capacity, and policy of the source;
        //    its allocator is unchanged; the source is unchanged.
        //
        // 2. All memory comes from the target's allocator, and the operation
        //    provides the strong exception-safety guarantee.
        //
        // 3. Self-assignment has no effect and allocates no memory.
        //
        // 4. The return value is a reference to the target.
        //
        // Plan:
        // 1. For each pair of rows of the default table, assign in an
        //    exception-injection loop, checking the target's value at the
        //    start of each iteration.  (C-1,2,4)
        //
        // 2. Assign each object to itself.  (C-3)
        //
        // Testing:
        //   RingBuffer& operator=(const RingBuffer& rhs);
        // --------------------------------------------------------------------

        if (verbose) printf("\nCOPY-ASSIGNMENT OPERATOR"
                            "\n========================\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase9,
                                                 TEST_TYPES_COPYABLE);
      } break;
      case 8: {
        // --------------------------------------------------------------------
        // SWAP MEMBER AND FREE FUNCTIONS
        //
        // Concerns:
        // 1. The member and free `swap` exchange the value, capacity, and
        //    policy of two objects with the same allocator, allocating no
        //    memory.
        //
        // 2. Swapping an object with itself has no effect.
        //
        // 3. The free `swap` works for objects with different allocators,
        //    leaving each allocator unchanged.
        //
        // 4. The free `swap` is found by ADL alongside `using bsl::swap`.
        //
        // 5. The member `swap` asserts that the allocators are equal.
        //
        // Plan:
        // 1. For each pair of rows of the default table, swap with the member
        //    and free functions and verify.  (C-1,4)
        //
        // 2. Swap each object with itself.  (C-2)
        //
        // 3. Use the free swap with different allocators.  (C-3)
        //
        // 4. Use `ASSERT_SAFE_FAIL`.  (C-5)
        //
        // Testing:
        //   void swap(RingBuffer& other);
        //   void swap(RingBuffer&, RingBuffer&);
        // --------------------------------------------------------------------

        if (verbose) printf("\nSWAP MEMBER AND FREE FUNCTIONS"
                            "\n==============================\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase8,
                                                 TEST_TYPES_COPYABLE);
      } break;
      case 7: {
        // --------------------------------------------------------------------
        // COPY CONSTRUCTOR
        //
        // Concerns:
        // 1. The new object has the value, capacity, and policy of the
        //    original, and the original is unchanged.
        //
        // 2. The new object uses the supplied allocator, or the default
        //    allocator if none is supplied; no memory comes from the
        //    original's allocator.
        //
        // 3. The constructor is exception neutral and leaks no memory.
        //
        // 4. The value of the new object is laid out from slot 0 (i.e., a copy
        //    of a wrapped buffer behaves identically).
        //
        // Plan:
        // 1. For each row of the default table, copy-construct with no
        //    allocator (with a guarded default allocator) and with a supplied
        //    allocator in an exception-injection loop, and verify.  (C-1..3)
        //
        // 2. Add elements to both copy and original and compare.  (C-4)
        //
        // Testing:
        //   RingBuffer(const RingBuffer&, const allocator_type& = {});
        // --------------------------------------------------------------------

        if (verbose) printf("\nCOPY CONSTRUCTOR"
                            "\n================\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase7,
                                                 TEST_TYPES_COPYABLE);
      } break;
      case 6: {
        // --------------------------------------------------------------------
        // EQUALITY-COMPARISON OPERATORS
        //
        // Concerns:
        // 1. Two objects compare equal if and only if they have the same
        //    sequence of element values, regardless of capacity, overflow
        //    policy, allocator, and where the elements are physically stored.
        //
        // 2. `operator!=` is the inverse of `operator==`.
        //
        // 3. Comparison is symmetric and reflexive, and allocates no memory.
        //
        // Plan:
        // 1. For each pair of rows of the default table, using different
        //    allocators, compare the result of `==` and `!=` with the result
        //    of comparing the expected-value strings.  (C-1..3)
        //
        // Testing:
        //   bool operator==(const RingBuffer&, const RingBuffer&);
        //   bool operator!=(const RingBuffer&, const RingBuffer&);
        // --------------------------------------------------------------------

        if (verbose) printf("\nEQUALITY-COMPARISON OPERATORS"
                            "\n=============================\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase6,
                                                 TEST_TYPES_MOVABLE);
      } break;
      case 5: {
        // --------------------------------------------------------------------
        // PRINT, OUTPUT OPERATOR, AND POLICY NAMES
        //   Test `print`, `operator<<`, and
        //   `RingBufferOverflowPolicy::toAscii`.
        //
        //
        // Concerns:
        // 1. `print` writes the elements in order from front to back, using
        //    the `bslim::Printer` format, honoring `level` and
        //    `spacesPerLevel`, including for wrapped buffers.
        //
        // 2. `operator<<` matches `print(stream, 0, -1)`.
        //
        // 3. `print` and `operator<<` return the stream and have no effect
        //    on a bad stream.
        //
        // 4. `toAscii` returns the enumerator name without the "e_" prefix,
        //    and a distinct string for an out-of-range value.
        //
        // Plan:
        // 1. Use a table of (spec, level, spacesPerLevel, expected output)
        //    with `RingBuffer<int>`.  (C-1..3)
        //
        // 2. Call `toAscii` for each enumerator and an invalid value.  (C-4)
        //
        // Testing:
        //   const char *RingBufferOverflowPolicy::toAscii(Enum value);
        //   ostream& print(ostream& s, int level = 0, int sPL = 4) const;
        //   ostream& operator<<(ostream&, const RingBuffer&);
        // --------------------------------------------------------------------

        if (verbose) printf("\nPRINT, OUTPUT OPERATOR, AND POLICY NAMES"
                            "\n========================================\n");

        ASSERT(0 == bsl::strcmp("GROW",      Policy::toAscii(GROW)));
        ASSERT(0 == bsl::strcmp("SATURATE",  Policy::toAscii(SATURATE)));
        ASSERT(0 == bsl::strcmp("OVERWRITE", Policy::toAscii(OVERWRITE)));
        ASSERT(0 == bsl::strcmp("(* UNKNOWN *)",
                                Policy::toAscii(Policy::Enum(42))));

        typedef bdlc::RingBuffer<int> Obj;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        // `ostringstream::str()` returns a string that uses the default
        // allocator.

        bslma::TestAllocator         da("default", veryVeryVeryVerbose);
        bslma::DefaultAllocatorGuard dag(&da);

        static const struct {
            int         d_line;
            int         d_level;
            int         d_spl;
            bool        d_wrapped;  // use a wrapped buffer holding 1 2 3
            const char *d_expected;
        } DATA[] = {
            { L_,  0,  4, false, "[\n]\n"                              },
            { L_,  0, -1, false, "[ ]"                                 },
            { L_,  0,  4, true,  "[\n    1\n    2\n    3\n]\n"         },
            { L_,  1,  2, true,  "  [\n    1\n    2\n    3\n  ]\n"     },
            { L_, -1,  2, true,  "[\n    1\n    2\n    3\n  ]\n"       },
            { L_,  0, -1, true,  "[ 1 2 3 ]"                           },
            { L_,  2, -1, true,  "  [ 1 2 3 ]"                         },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int         LINE  = DATA[ti].d_line;
            const int         L     = DATA[ti].d_level;
            const int         SPL   = DATA[ti].d_spl;
            const bool        WRAP  = DATA[ti].d_wrapped;
            const char *const EXP   = DATA[ti].d_expected;

            Obj mX(3, OVERWRITE, &oa);  const Obj& X = mX;
            if (WRAP) {
                mX.push_back(0);
                mX.push_back(0);
                mX.push_back(1);
                mX.push_back(2);
                mX.push_back(3);
            }

            bsl::ostringstream os(&oa);
            ASSERTV(LINE, &os == &X.print(os, L, SPL));
            ASSERTV(LINE, os.str(), EXP, EXP == os.str());

            if (0 == L && -1 == SPL) {
                bsl::ostringstream os2(&oa);
                ASSERTV(LINE, &os2 == &(os2 << X));
                ASSERTV(LINE, os2.str(), EXP == os2.str());
            }

            bsl::ostringstream bad(&oa);
            bad.setstate(bsl::ios::badbit);
            X.print(bad, L, SPL);
            ASSERTV(LINE, bad.str().empty());
        }
      } break;
      case 4: {
        // --------------------------------------------------------------------
        // BASIC ACCESSORS
        //
        // Concerns:
        // 1. Each accessor returns the expected value, including for wrapped
        //    buffers.
        //
        // 2. Each accessor is `const` and allocates no memory.
        //
        // 3. Precondition violations are detected in SAFE mode.
        //
        // Plan:
        // 1. For each row of the default table, create an object with `gg` and
        //    verify each accessor through a `const` reference, monitoring the
        //    object allocator.  (C-1,2)
        //
        // 2. Use `ASSERT_SAFE_FAIL` with out-of-range indices and on an empty
        //    object.  (C-3)
        //
        // Testing:
        //   const_reference operator[](size_type index) const;
        //   const_reference back() const;
        //   size_type capacity() const;
        //   bool empty() const;
        //   const_reference front() const;
        //   bool full() const;
        //   allocator_type get_allocator() const;
        //   RingBufferOverflowPolicy::Enum overflowPolicy() const;
        //   size_type size() const;
        // --------------------------------------------------------------------

        if (verbose) printf("\nBASIC ACCESSORS"
                            "\n===============\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase4,
                                                 TEST_TYPES_MOVABLE);
      } break;
      case 3: {
        // --------------------------------------------------------------------
        // GENERATOR FUNCTIONS
        //   Test the generator functions `gg` and `ggg`.
        //
        // Concerns:
        // 1. Valid specs produce the expected values (as computed
        //    independently by the model), including wrapped layouts.
        //
        // 2. Invalid characters are detected at the correct position.
        //
        // 3. `gg` returns a reference to its argument.
        //
        // Plan:
        // 1. For each row of the default table, apply `ggg` and compare with
        //    the expected result and the model.  (C-1,3)
        //
        // 2. Apply `ggg` to a table of invalid specs.  (C-2)
        //
        // Testing:
        //   RingBuffer& gg(RingBuffer *object, const char *spec);
        //   int ggg(RingBuffer *object, const char *spec, bool verbose);
        // --------------------------------------------------------------------

        if (verbose) printf("\nGENERATOR FUNCTIONS"
                            "\n===================\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase3,
                                                 TEST_TYPES_MOVABLE);
      } break;
      case 2: {
        // --------------------------------------------------------------------
        // DEFAULT CTOR, PRIMARY MANIPULATORS, AND DTOR
        //
        // Concerns:
        // 1. Each constructor creates an empty object having the requested
        //    capacity and policy (`e_GROW` and 0 by default), installing the
        //    supplied allocator or the default allocator.
        //
        // 2. The storage (one block, only if the capacity is not 0) comes from
        //    the object allocator, and no other allocator is used.
        //
        // 3. `push_back(MovableRef)` and `push_front(MovableRef)` add elements
        //    at the correct end and apply the overflow policy.
        //
        // 4. `pop_front` and `pop_back` remove elements at the correct end,
        //    and the elements can wrap around the end of the storage.
        //
        // 5. `clear` removes all elements, keeping the capacity.
        //
        // 6. The manipulators are exception neutral.
        //
        // 7. The destructor releases all memory.
        //
        // Plan:
        // 1. For each constructor configuration ('a': default, 'b': allocator,
        //    'c': capacity and policy, 'd': capacity, policy, and allocator),
        //    and for several capacities and each policy, create an object on
        //    the heap and verify its initial state and allocator use.  (C-1,2)
        //
        // 2. Add elements past the capacity at alternating ends in an
        //    exception-injection loop, comparing with the model.  (C-3,6)
        //
        // 3. Repeatedly `pop_front` and `push_back` (and `pop_back` and
        //    `push_front`) to wrap around, comparing with the model.  (C-4)
        //
        // 4. `clear` and verify; destroy and verify all memory is released.
        //    (C-5,7)
        //
        // Testing:
        //   RingBuffer();
        //   RingBuffer(const allocator_type& allocator);
        //   RingBuffer(size_type, Policy::Enum, const allocator_type& = {});
        //   ~RingBuffer();
        //   void clear();
        //   void pop_back();
        //   void pop_front();
        //   int push_back(MovableRef<VALUE> value);
        //   int push_front(MovableRef<VALUE> value);
        // --------------------------------------------------------------------

        if (verbose) printf(
                           "\nDEFAULT CTOR, PRIMARY MANIPULATORS, AND DTOR"
                           "\n============================================\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase2,
                                                 TEST_TYPES_MOVABLE);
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
        // 1. Create objects with each policy, add and remove elements, copy,
        //    compare, and assign.  (C-1)
        //
        // Testing:
        //   BREATHING TEST
        // --------------------------------------------------------------------

        if (verbose) printf("\nBREATHING TEST"
                            "\n==============\n");

        typedef bdlc::RingBuffer<int> Obj;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        Obj mX(&oa);  const Obj& X = mX;
        ASSERT(0 == X.size());
        ASSERT(0 == X.capacity());
        ASSERT(GROW == X.overflowPolicy());

        for (int i = 0; i < 10; ++i) {
            ASSERT(0 == mX.push_back(i));
        }
        ASSERT(10 == X.size());
        ASSERT(16 == X.capacity());
        ASSERT(0 == X.front());
        ASSERT(9 == X.back());

        ASSERT(0 == mX.push_front(-1));
        ASSERT(-1 == X.front());
        mX.pop_front();
        mX.pop_back();
        ASSERT(0 == X.front());
        ASSERT(8 == X.back());

        Obj mY(3, SATURATE, &oa);  const Obj& Y = mY;
        ASSERT(0 == mY.push_back(1));
        ASSERT(0 == mY.push_back(2));
        ASSERT(0 == mY.push_back(3));
        ASSERT(0 != mY.push_back(4));
        ASSERT(3 == Y.size());
        ASSERT(Y.full());

        Obj mZ(3, OVERWRITE, &oa);  const Obj& Z = mZ;
        for (int i = 1; i <= 5; ++i) {
            ASSERT(0 == mZ.push_back(i));
        }
        ASSERT(3 == Z[0] && 4 == Z[1] && 5 == Z[2]);

        Obj mW(Z, &oa);  const Obj& W = mW;
        ASSERT(W == Z);
        ASSERT(W != Y);
        mW = Y;
        ASSERT(W == Y);
        ASSERT(SATURATE == W.overflowPolicy());

        mZ.pop_front();
        mZ.pop_front();
        ASSERT(0 == mZ.push_front(4));
        ASSERT(0 == mZ.push_front(3));
        ASSERT(3 == Z[0] && 4 == Z[1] && 5 == Z[2]);

        mX.clear();
        ASSERT(X.empty());
        ASSERT(16 == X.capacity());
      } break;
      case -1: {
        // --------------------------------------------------------------------
        // PERFORMANCE TEST
        //   Compare `bdlc::RingBuffer` against `bsl::deque`.
        //
        // Concerns:
        // 1. Report, for `int` and `bsl::string` elements and a range of
        //    sizes, the time of a steady-state FIFO operation (push at the
        //    back, pop at the front), of an addition to a fixed-size sliding
        //    window (`e_OVERWRITE` against an explicit `pop_front` for
        //    `bsl::deque`), and of a read by index, and the memory allocated
        //    to hold the elements.
        //
        // 2. Both containers see the same elements.
        //
        // Plan:
        // 1. For each element type and size, run each operation on both
        //    containers using the same values, and print the results (in the
        //    order ring buffer, deque).  (C-1)
        //
        // 2. Compare checksums of the elements read.  (C-2)
        //
        // Testing:
        //   PERFORMANCE TEST: comparison with `bsl::deque`
        // --------------------------------------------------------------------

        if (verbose) printf("\nPERFORMANCE TEST"
                            "\n================\n");

        for (bsl::size_t n = 16; n <= 1048576; n *= 16) {
            benchmark<int>("int", n);
        }
        for (bsl::size_t n = 16; n <= 1048576; n *= 16) {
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
