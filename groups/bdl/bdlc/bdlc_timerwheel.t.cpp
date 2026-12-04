// bdlc_timerwheel.t.cpp                                              -*-C++-*-

#include <bdlc_timerwheel.h>

#include <bslim_testutil.h>

#include <bdlb_bitutil.h>

#include <bslma_allocator.h>
#include <bslma_default.h>
#include <bslma_defaultallocatorguard.h>
#include <bslma_destructionutil.h>
#include <bslma_destructorguard.h>
#include <bslma_newdeleteallocator.h>
#include <bslma_testallocator.h>
#include <bslma_testallocatormonitor.h>
#include <bslma_usesbslmaallocator.h>

#include <bslmf_assert.h>
#include <bslmf_movableref.h>

#include <bsls_asserttest.h>
#include <bsls_exceptionutil.h>
#include <bsls_nameof.h>
#include <bsls_objectbuffer.h>
#include <bsls_stopwatch.h>
#include <bsls_timeinterval.h>
#include <bsls_types.h>

#include <bsltf_moveonlyalloctesttype.h>
#include <bsltf_nonassignabletesttype.h>
#include <bsltf_nondefaultconstructibletesttype.h>
#include <bsltf_templatetestfacility.h>
#include <bsltf_wellbehavedmoveonlyalloctesttype.h>

#include <bsl_cstdio.h>
#include <bsl_cstdlib.h>
#include <bsl_exception.h>
#include <bsl_functional.h>
#include <bsl_iostream.h>
#include <bsl_iterator.h>
#include <bsl_map.h>
#include <bsl_queue.h>
#include <bsl_stdexcept.h>
#include <bsl_utility.h>
#include <bsl_vector.h>

using namespace BloombergLP;
using namespace bsl;

// ============================================================================
//                             TEST PLAN
// ----------------------------------------------------------------------------
//                              Overview
//                              --------
// The component under test defines an allocator-aware mechanism,
// `bdlc::TimerWheel`, a hierarchical timing wheel holding values keyed by
// an integer expiry tick and identified by handles.  The concerns are that
// timers expire at exactly their tick, in expiry order and in scheduling
// order within a tick, through cascades at every level boundary and over
// arbitrary jumps of the clock (including near the top of the 64-bit tick
// range); that handles are invalidated exactly when their timers leave the
// wheel and that stale handles are detected; that every value is destroyed
// exactly once; that all memory comes from the object allocator and that
// cancelling, rescheduling, advancing, and cascading never allocate; that
// the documented exception-safety guarantees hold; and that preconditions
// are checked in the appropriate build modes.  A randomized model check
// compares the wheel with a `bsl::multimap` reference.
//
// Primary Manipulators:
//  - `TimerWheel(const allocator_type& allocator)`
//  - `Handle schedule(Tick expiry, const VALUE& value)`
//  - `size_type advance(Tick now, OUTPUT_ITERATOR output)`
//
// Basic Accessors:
//  - `currentTick`, `empty`, `expiry`, `get_allocator`, `isScheduled`,
//    `size`, `value`
// ----------------------------------------------------------------------------
// CLASS METHODS
// [ 5] Tick bestTickInRange(Tick earliest, Tick latest);
//
// CREATORS
// [ 2] TimerWheel();
// [ 2] TimerWheel(const allocator_type& allocator);
// [ 3] TimerWheel(Tick startTick, const allocator_type& allocator = {});
// [ 9] TimerWheel(MovableRef<TimerWheel> original);
// [ 9] TimerWheel(MovableRef<TimerWheel>, const allocator_type&);
// [ 2] ~TimerWheel();
//
// MANIPULATORS
// [ 9] TimerWheel& operator=(MovableRef<TimerWheel> rhs);
// [ 2] size_type advance(Tick now, OUTPUT_ITERATOR output);
// [ 7] int advance(Tick now, size_type max, OUTPUT_ITERATOR output);
// [ 4] int cancel(Handle handle);
// [ 4] int cancel(Handle handle, VALUE *removedValue);
// [10] void clear();
// [11] Handle emplaceSchedule(Tick expiry, ARGS&&... arguments);
// [ 5] int reschedule(Handle handle, Tick newExpiry);
// [ 5] int rescheduleInRange(Handle handle, Tick earliest, Tick latest);
// [10] void reserve(size_type numTimers);
// [ 2] Handle schedule(Tick expiry, const VALUE& value);
// [11] Handle schedule(Tick expiry, MovableRef<VALUE> value);
// [ 9] void swap(TimerWheel& other);
// [ 3] VALUE& value(Handle handle);
//
// ACCESSORS
// [ 3] Tick currentTick() const;
// [ 3] bool empty() const;
// [ 3] Tick expiry(Handle handle) const;
// [ 3] allocator_type get_allocator() const;
// [ 3] bool isScheduled(Handle handle) const;
// [ 3] size_type size() const;
// [ 8] Tick ticksToNextExpiry(Tick maxTicks) const;
// [ 3] const VALUE& value(Handle handle) const;
//
// FREE FUNCTIONS
// [ 9] void swap(TimerWheel& a, TimerWheel& b);
//
// TimerWheelTimeAdapter
// [14] TimerWheelTimeAdapter(const TimeInterval&, const alloc& = {});
// [14] TimerWheelTimeAdapter(const TI&, const TI&, const alloc& = {});
// [14] TimerWheelTimeAdapter(MovableRef<TimerWheelTimeAdapter>);
// [14] TimerWheelTimeAdapter(MovableRef<TWTA>, const alloc&);
// [14] TWTA& operator=(MovableRef<TimerWheelTimeAdapter> rhs);
// [14] size_type advance(const TimeInterval& now, OUTPUT_ITERATOR out);
// [14] int advance(const TimeInterval&, size_type, OUTPUT_ITERATOR);
// [14] int cancel(Handle handle);
// [14] Handle emplaceSchedule(const TimeInterval&, ARGS&&...);
// [14] int reschedule(Handle handle, const TimeInterval& time);
// [14] Handle schedule(const TimeInterval& time, const VALUE& value);
// [14] Handle schedule(const TimeInterval&, MovableRef<VALUE>);
// [14] void swap(TimerWheelTimeAdapter& other);
// [14] Wheel& wheel();
// [14] TimeInterval currentTime() const;
// [14] TimeInterval expiryTime(Handle handle) const;
// [14] allocator_type get_allocator() const;
// [14] TimeInterval origin() const;
// [14] TimeInterval resolution() const;
// [14] TimeInterval timeToNextExpiry(const TimeInterval&) const;
// [14] Tick toTickCeil(const TimeInterval& time) const;
// [14] Tick toTickFloor(const TimeInterval& time) const;
// [14] TimeInterval toTime(Tick tick) const;
// [14] const Wheel& wheel() const;
// [14] void swap(TimerWheelTimeAdapter& a, TimerWheelTimeAdapter& b);
//
// TimerWheel_TimeUtil
// [14] int durationToTicks(Uint64 *, const TimeInterval&, Int64, bool);
// [14] int ticksToDuration(TimeInterval *, Uint64, Int64);
//
// PRIVATE (tested through the public functions that use them)
// [ 2] Proctor::Proctor(TimerWheel *wheel);
// [ 2] Proctor::~Proctor();
// [ 9] void Proctor::release();
// [ 2] Handle makeHandle(const Node *node);
// [ 2] Node *acquireNode();
// [ 2] int advanceImp(Tick, size_type, OUTPUT_ITERATOR&, size_type *);
// [ 6] void cascade(int level, unsigned slot);
// [ 2] Handle claimNode(Node *node, Tick expiry);
// [ 4] void clearSlotBit(unsigned slotIndex);
// [ 2] void destroyAll();
// [ 2] void insertNode(Node *node);
// [ 9] void moveFromOther(TimerWheel *original);
// [ 4] void releaseNode(Node *node);
// [ 4] void removeNode(Node *node);
// [ 2] void resetToEmpty();
// [ 9] void stealFrom(TimerWheel *original);
// [ 4] Node *findNode(Handle handle) const;
// [ 6] bool nextSlot(int *level, unsigned *slot, Tick *tick) const;
// [10] Node *nodeAt(Uint32 index) const;
// ----------------------------------------------------------------------------
// [ 1] BREATHING TEST
// [15] USAGE EXAMPLE
// [ 3] CONCERN: `TimerWheel` declares `bslma::UsesBslmaAllocator`
// [ 4] CONCERN: stale handles (cancelled, expired, reused node) detected
// [ 4] CONCERN: every value is destroyed exactly once
// [ 5] CONCERN: cancel/reschedule never allocate
// [ 6] CONCERN: cascading at every level boundary, exact expiry
// [ 6] CONCERN: large jumps and ticks near the 64-bit limit
// [ 6] CONCERN: FIFO order within a tick, through cascades
// [ 6] CONCERN: expiry before `currentTick()` fires on the next advance
// [ 7] CONCERN: `advance` gives the basic guarantee if `output` throws
// [11] CONCERN: `bsltf` value types, including move-only and allocating
// [11] CONCERN: `schedule` is exception neutral with the strong guarantee
// [11] CONCERN: scheduling a value of the wheel itself (aliasing)
// [12] CONCERN: randomized model check against `bsl::multimap`
// [13] CONCERN: precondition violations are detected
// [-1] PERFORMANCE TEST: comparison with `multimap` and `priority_queue`
// ============================================================================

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

typedef bdlc::TimerWheel<int>        Obj;
typedef Obj::Tick                    Tick;
typedef Obj::Handle                  Handle;
typedef bsls::Types::Uint64          Uint64;
typedef bslmf::MovableRefUtil        MoveUtil;
typedef bsltf::TemplateTestFacility  TTF;

const Tick k_MAX_TICK = ~static_cast<Tick>(0);

/// Value types that are copy-insertable.
#define TEST_TYPES_COPYABLE                                                   \
        BSLTF_TEMPLATETESTFACILITY_TEST_TYPES_REGULAR,                        \
        bsltf::NonAssignableTestType,                                         \
        bsltf::NonDefaultConstructibleTestType

/// Value types that are move-insertable, including move-only types.
#define TEST_TYPES_MOVABLE                                                    \
        TEST_TYPES_COPYABLE,                                                  \
        bsltf::MoveOnlyAllocTestType,                                         \
        bsltf::WellBehavedMoveOnlyAllocTestType

BSLMF_ASSERT(bslma::UsesBslmaAllocator<Obj>::value);

// ============================================================================
//                     GLOBAL CLASSES FOR TESTING
// ----------------------------------------------------------------------------

namespace {

                            // ==================
                            // class CountedValue
                            // ==================

/// This class is a value type that counts its live objects.
class CountedValue {

    // CLASS DATA
    static int s_numLive;  // number of live objects

    // DATA
    int        d_id;       // identifier (-1 once destroyed)

  public:
    // CLASS METHODS

    /// Return the number of live objects of this class.
    static int numLive()
    {
        return s_numLive;
    }

    // CREATORS

    /// Create an object having the specified `id`.
    explicit CountedValue(int id)
    : d_id(id)
    {
        ++s_numLive;
    }

    /// Create an object having the same value as the specified `original`.
    CountedValue(const CountedValue& original)
    : d_id(original.d_id)
    {
        ASSERT(-1 != original.d_id);
        ++s_numLive;
    }

    /// Destroy this object.
    ~CountedValue()
    {
        ASSERT(-1 != d_id);
        d_id = -1;
        --s_numLive;
    }

    // MANIPULATORS

    /// Assign to this object the value of the specified `rhs`, and return a
    /// reference providing modifiable access to this object.
    CountedValue& operator=(const CountedValue& rhs)
    {
        d_id = rhs.d_id;
        return *this;
    }

    // ACCESSORS

    /// Return the identifier of this object.
    int id() const
    {
        return d_id;
    }
};

int CountedValue::s_numLive = 0;

                            // ====================
                            // class MoveOutputIter
                            // ====================

/// This class is an output iterator that move-inserts each value assigned
/// through it at the end of a `bsl::vector`, so that it works with
/// move-only types in C++03 as well.
template <class TYPE>
class MoveOutputIter {

    // DATA
    bsl::vector<TYPE> *d_vector_p;  // destination (held, not owned)

  public:
    // CREATORS

    /// Create an iterator that appends to the specified `vector`.
    explicit MoveOutputIter(bsl::vector<TYPE> *vector)
    : d_vector_p(vector)
    {
    }

    // MANIPULATORS

    /// Return a reference to this object.
    MoveOutputIter& operator*()
    {
        return *this;
    }

    /// Return a reference to this object.
    MoveOutputIter& operator++()
    {
        return *this;
    }

    /// Move-insert the specified `value` at the end of the vector, and
    /// return a reference to this object.
    MoveOutputIter& operator=(bslmf::MovableRef<TYPE> value)
    {
        d_vector_p->push_back(MoveUtil::move(value));
        return *this;
    }
};

                            // ========================
                            // class ThrowingOutputIter
                            // ========================

/// This `struct` is the exception thrown by `ThrowingOutputIter`.
struct OutputError : bsl::exception {
};

/// This class is an output iterator of `int` that appends to a vector and
/// throws an `OutputError` exception on the assignment numbered `failAt`
/// (counting from 0) instead of appending.
class ThrowingOutputIter {

    // DATA
    bsl::vector<int> *d_vector_p;  // destination (held, not owned)
    int              *d_count_p;   // number of assignments so far
    int               d_failAt;    // assignment that throws

  public:
    // CREATORS

    /// Create an iterator that appends to the specified `vector`, counting
    /// assignments in the specified `count`, and throwing on the
    /// assignment numbered the specified `failAt`.
    ThrowingOutputIter(bsl::vector<int> *vector, int *count, int failAt)
    : d_vector_p(vector)
    , d_count_p(count)
    , d_failAt(failAt)
    {
    }

    // MANIPULATORS

    /// Return a reference to this object.
    ThrowingOutputIter& operator*()
    {
        return *this;
    }

    /// Return a reference to this object.
    ThrowingOutputIter& operator++()
    {
        return *this;
    }

    /// Append the specified `value`, or throw if this is the failing
    /// assignment; return a reference to this object.
    ThrowingOutputIter& operator=(int value)
    {
        if ((*d_count_p)++ == d_failAt) {
            BSLS_THROW(OutputError());
        }
        d_vector_p->push_back(value);
        return *this;
    }
};

/// Return the next value of the pseudo-random sequence having the
/// specified `state` (SplitMix64), updating `state`.
Uint64 nextRandom(Uint64 *state)
{
    Uint64 z = (*state += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

/// Advance the specified `wheel` to the specified `now`, and return the
/// values that expire, in order, using the specified `allocator` for the
/// returned vector.
bsl::vector<int> advanceTo(Obj *wheel, Tick now, bslma::Allocator *allocator)
{
    bsl::vector<int> result(allocator);
    wheel->advance(now, bsl::back_inserter(result));
    return result;
}

}  // close unnamed namespace

// ============================================================================
//                       TEMPLATIZED TEST DRIVER
// ----------------------------------------------------------------------------

/// This `struct` holds the test cases run for each value type.
template <class TYPE>
struct TestDriver {

    typedef bdlc::TimerWheel<TYPE> Wheel;

    /// Test schedule (both overloads where applicable), `emplaceSchedule`,
    /// and `advance` with the value type, with exception injection.
    static void testCase11Movable();

    /// Test `schedule(const VALUE&)`, aliasing, and the copy path.
    static void testCase11Copyable();
};

template <class TYPE>
void TestDriver<TYPE>::testCase11Movable()
{
    if (veryVerbose) {
        printf("\t%s\n", bsls::NameOf<TYPE>().name());
    }

    bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
    bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

    const int N = 40;
    {
        Wheel mX(&oa);  const Wheel& X = mX;

        bsl::vector<Handle> handles(&sa);
        for (int i = 0; i < N; ++i) {
            const Tick expiry = static_cast<Tick>((i * 7919) % 70000);

            Handle h = 0;

            bsls::ObjectBuffer<TYPE> buffer;
            TTF::emplace(buffer.address(), i, &sa);
            bslma::DestructorGuard<TYPE> guard(buffer.address());

            const bsl::size_t N0 = X.size();
            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                ASSERTV(i, N0 == X.size());
                h = i % 2
                  ? mX.schedule(expiry, MoveUtil::move(buffer.object()))
                  : mX.emplaceSchedule(expiry,
                                       MoveUtil::move(buffer.object()));
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            ASSERTV(i, X.isScheduled(h));
            ASSERTV(i, i == TTF::getIdentifier(X.value(h)));
            ASSERTV(i, expiry == X.expiry(h));
            handles.push_back(h);
        }
        ASSERTV(N == static_cast<int>(X.size()));

        // Advance through everything; values come back in expiry order.

        bsl::vector<TYPE>           out(&sa);
        bslma::TestAllocatorMonitor oam(&oa);
        const bsl::size_t           numExpired =
                        mX.advance(70000, MoveOutputIter<TYPE>(&out));
        ASSERTV(oam.isTotalSame());
        ASSERTV(N == static_cast<int>(numExpired));
        ASSERTV(N == static_cast<int>(out.size()));
        ASSERTV(X.empty());

        Tick previous = 0;
        for (int j = 0; j < N; ++j) {
            const int  id     = TTF::getIdentifier(out[j]);
            const Tick expiry = static_cast<Tick>((id * 7919) % 70000);
            ASSERTV(j, previous <= expiry);
            previous = expiry;
            ASSERTV(j, !X.isScheduled(handles[id]));
        }
    }
    ASSERTV(0 == oa.numBlocksInUse());
}

template <class TYPE>
void TestDriver<TYPE>::testCase11Copyable()
{
    if (veryVerbose) {
        printf("\t%s\n", bsls::NameOf<TYPE>().name());
    }

    bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
    bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
    {
        Wheel mX(&oa);  const Wheel& X = mX;

        bsls::ObjectBuffer<TYPE> buffer;
        TTF::emplace(buffer.address(), 7, &sa);
        bslma::DestructorGuard<TYPE> guard(buffer.address());

        Handle h = 0;
        BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
            ASSERT(0 == X.size());
            h = mX.schedule(100, buffer.object());
        } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
        ASSERT(7 == TTF::getIdentifier(X.value(h)));
        ASSERT(7 == TTF::getIdentifier(buffer.object()));

        // Aliasing: schedule copies of the value of a timer of this wheel,
        // across the growth of the node storage.

        bsl::vector<Handle> handles(&sa);
        for (int i = 0; i < 100; ++i) {
            handles.push_back(i % 2 ? mX.schedule(200 + i, X.value(h))
                                    : mX.emplaceSchedule(200 + i,
                                                         X.value(h)));
        }
        for (int i = 0; i < 100; ++i) {
            ASSERTV(i, 7 == TTF::getIdentifier(X.value(handles[i])));
        }
        ASSERT(7 == TTF::getIdentifier(X.value(h)));
    }
    ASSERTV(0 == oa.numBlocksInUse());
}

// ============================================================================
//                         PERFORMANCE TEST HELPERS
// ----------------------------------------------------------------------------

namespace {

const Tick k_TIMEOUT = 30000;  // workload timeout, in ticks

                            // ==================
                            // class WheelAdapter
                            // ==================

/// This class adapts `bdlc::TimerWheel<int>` to the benchmark: one timer
/// per connection, whose value is the connection id.
class WheelAdapter {

    // DATA
    Obj                 d_wheel;     // the timers
    bsl::vector<Handle> d_handles;   // handle of each connection's timer
    bool                d_useRange;  // use `rescheduleInRange`

  private:
    // NOT IMPLEMENTED
    WheelAdapter(const WheelAdapter&);
    WheelAdapter& operator=(const WheelAdapter&);

  public:
    // TRAITS
    BSLMF_NESTED_TRAIT_DECLARATION(WheelAdapter, bslma::UsesBslmaAllocator);

    // CREATORS

    /// Create an adapter for the specified `n` connections that, if the
    /// specified `useRange` is `true`, reschedules with 1000 ticks of
    /// slack, using the specified `allocator`.
    WheelAdapter(int n, bool useRange, bslma::Allocator *allocator)
    : d_wheel(allocator)
    , d_handles(n, 0, allocator)
    , d_useRange(useRange)
    {
    }

    // MANIPULATORS

    /// Append to the specified `fired` the connections whose timers are
    /// due at the specified `now`.
    void advance(Tick now, bsl::vector<int> *fired)
    {
        d_wheel.advance(now, bsl::back_inserter(*fired));
    }

    /// Cancel the timer of the specified connection `c`.
    void cancel(int c)
    {
        d_wheel.cancel(d_handles[c]);
    }

    /// Reschedule the timer of the specified connection `c` to the
    /// specified `expiry`.
    void reschedule(int c, Tick expiry)
    {
        if (d_useRange) {
            d_wheel.rescheduleInRange(d_handles[c], expiry, expiry + 1000);
        }
        else {
            d_wheel.reschedule(d_handles[c], expiry);
        }
    }

    /// Schedule a timer for the specified connection `c` at the specified
    /// `expiry`.
    void schedule(int c, Tick expiry)
    {
        d_handles[c] = d_wheel.schedule(expiry, c);
    }
};

                             // ================
                             // class MapAdapter
                             // ================

/// This class adapts a `bsl::multimap` with iterator handles.
class MapAdapter {

    // PRIVATE TYPES
    typedef bsl::multimap<Tick, int> Map;

    // DATA
    Map                        d_map;      // the timers
    bsl::vector<Map::iterator> d_handles;  // each connection's timer

  private:
    // NOT IMPLEMENTED
    MapAdapter(const MapAdapter&);
    MapAdapter& operator=(const MapAdapter&);

  public:
    // TRAITS
    BSLMF_NESTED_TRAIT_DECLARATION(MapAdapter, bslma::UsesBslmaAllocator);

    // CREATORS

    /// Create an adapter for the specified `n` connections, using the
    /// specified `allocator`.  The `bool` argument is ignored.
    MapAdapter(int n, bool, bslma::Allocator *allocator)
    : d_map(allocator)
    , d_handles(n, Map::iterator(), allocator)
    {
    }

    // MANIPULATORS

    /// Append to the specified `fired` the connections whose timers are
    /// due at the specified `now`.
    void advance(Tick now, bsl::vector<int> *fired)
    {
        Map::iterator it = d_map.begin();
        while (it != d_map.end() && it->first <= now) {
            fired->push_back(it->second);
            ++it;
        }
        d_map.erase(d_map.begin(), it);
    }

    /// Cancel the timer of the specified connection `c`.
    void cancel(int c)
    {
        d_map.erase(d_handles[c]);
    }

    /// Reschedule the timer of the specified connection `c` to the
    /// specified `expiry`.
    void reschedule(int c, Tick expiry)
    {
        d_map.erase(d_handles[c]);
        schedule(c, expiry);
    }

    /// Schedule a timer for the specified connection `c` at the specified
    /// `expiry`.
    void schedule(int c, Tick expiry)
    {
        d_handles[c] = d_map.insert(bsl::make_pair(expiry, c));
    }
};

                            // =================
                            // class HeapAdapter
                            // =================

/// This class adapts a `bsl::priority_queue` with lazy cancellation: a
/// generation per connection, and a reschedule pushes a new entry.
class HeapAdapter {

    // PRIVATE TYPES

    /// An entry of the heap.
    struct Entry {
        // DATA
        Tick     d_expiry;      // expiry tick
        int      d_id;          // connection
        unsigned d_generation;  // generation of the connection's timer

        // ACCESSORS

        /// Return `true` if this entry expires after the specified `rhs`.
        bool operator<(const Entry& rhs) const
        {
            return d_expiry > rhs.d_expiry;
        }
    };

    // DATA
    bsl::priority_queue<Entry> d_heap;         // the entries
    bsl::vector<unsigned>      d_generations;  // current generations

  private:
    // NOT IMPLEMENTED
    HeapAdapter(const HeapAdapter&);
    HeapAdapter& operator=(const HeapAdapter&);

  public:
    // TRAITS
    BSLMF_NESTED_TRAIT_DECLARATION(HeapAdapter, bslma::UsesBslmaAllocator);

    // CREATORS

    /// Create an adapter for the specified `n` connections, using the
    /// specified `allocator`.  The `bool` argument is ignored.
    HeapAdapter(int n, bool, bslma::Allocator *allocator)
    : d_heap(bsl::less<Entry>(), allocator)
    , d_generations(n, 0, allocator)
    {
    }

    // MANIPULATORS

    /// Append to the specified `fired` the connections whose timers are
    /// due at the specified `now`.
    void advance(Tick now, bsl::vector<int> *fired)
    {
        while (!d_heap.empty() && d_heap.top().d_expiry <= now) {
            const Entry e = d_heap.top();
            d_heap.pop();
            if (e.d_generation == d_generations[e.d_id]) {
                fired->push_back(e.d_id);
                ++d_generations[e.d_id];
            }
        }
    }

    /// Cancel the timer of the specified connection `c`.
    void cancel(int c)
    {
        ++d_generations[c];
    }

    /// Reschedule the timer of the specified connection `c` to the
    /// specified `expiry`.
    void reschedule(int c, Tick expiry)
    {
        schedule(c, expiry);
    }

    /// Schedule a timer for the specified connection `c` at the specified
    /// `expiry`.
    void schedule(int c, Tick expiry)
    {
        Entry e = { expiry, c, ++d_generations[c] };
        d_heap.push(e);
    }
};

/// Run the timeout workload (each of the specified `n` connections is
/// active about ten times per timeout period; each activity reschedules
/// its timer, 1% cancel and schedule anew) on the specified `ADAPTER`
/// named by the specified `name`, and print ns per activity and bytes per
/// timer (peak, from a test allocator in a separate run).
template <class ADAPTER>
void benchTimeouts(const char *name, int n, bool useRange = false)
{
    bslma::TestAllocator ta("bench", false);

    Uint64 events = 4000000;
    if (events < 12 * static_cast<Uint64>(n)) {
        events = 12 * static_cast<Uint64>(n);
    }
    const double rate = 10.0 * n / static_cast<double>(k_TIMEOUT);

    double nsPerEvent = 0;
    double bytesPerTimer = 0;
    for (int pass = 0; pass < 2; ++pass) {
        bslma::Allocator *alloc = pass
                                ? static_cast<bslma::Allocator *>(&ta)
                                : bslma::Default::defaultAllocator();

        Uint64           seed = 12345 + n;
        ADAPTER          a(n, useRange, alloc);
        bsl::vector<int> fired(alloc);
        Tick             now = 0;

        for (int i = 0; i < n; ++i) {
            a.schedule(i, 1 + nextRandom(&seed) % k_TIMEOUT);
        }
        double          acc = 0;
        Uint64          ev  = 0;
        bsls::Stopwatch sw;
        sw.start();
        while (ev < events) {
            ++now;
            fired.clear();
            a.advance(now, &fired);
            for (bsl::size_t i = 0; i < fired.size(); ++i) {
                a.schedule(fired[i], now + k_TIMEOUT);
            }
            acc += rate;
            while (acc >= 1) {
                acc -= 1;
                ++ev;
                const Uint64 r = nextRandom(&seed);
                const int    c = static_cast<int>(r % n);
                if ((r >> 40) % 100 < 99) {
                    a.reschedule(c, now + k_TIMEOUT);
                }
                else {
                    a.cancel(c);
                    a.schedule(c, now + k_TIMEOUT);
                }
            }
        }
        sw.stop();
        if (0 == pass) {
            nsPerEvent = sw.elapsedTime() * 1e9 / static_cast<double>(ev);
        }
        else {
            bytesPerTimer = static_cast<double>(ta.numBytesMax()) / n;
        }
    }
    printf("  %-22s n=%-8d %8.1f ns/event %8.1f B/timer\n",
           name, n, nsPerEvent, bytesPerTimer);
}

/// Schedule the specified `n` timers with delays uniform in `[1, horizon]`
/// on the specified `ADAPTER` named by the specified `name`, advance one
/// tick at a time until all fire, and print ns per timer (best of three
/// runs).
template <class ADAPTER>
void benchFireAll(const char *name, int n, Tick horizon)
{
    double best = 0;
    for (int rep = 0; rep < 3; ++rep) {
        Uint64           seed = 99;
        ADAPTER          a(n, false, bslma::Default::defaultAllocator());
        bsl::vector<int> fired;
        fired.reserve(n);

        bsls::Stopwatch sw;
        sw.start();
        for (int i = 0; i < n; ++i) {
            a.schedule(i, 1 + nextRandom(&seed) % horizon);
        }
        for (Tick now = 1; now <= horizon; ++now) {
            a.advance(now, &fired);
        }
        sw.stop();
        ASSERTV(name, n == static_cast<int>(fired.size()));

        const double ns = sw.elapsedTime() * 1e9 / n;
        if (0 == rep || ns < best) {
            best = ns;
        }
    }
    printf("  %-22s n=%-8d %8.1f ns/timer (best of 3)\n", name, n, best);
}

}  // close unnamed namespace

// ============================================================================
//                            USAGE EXAMPLE HELPERS
// ----------------------------------------------------------------------------

namespace {

struct Record {
    bsl::vector<int> *d_log_p;  // where to record (held, not owned)
    int               d_id;     // what to record

    void operator()() const
    {
        d_log_p->push_back(d_id);
    }
};

}  // close unnamed namespace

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
      case 15: {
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
        //    Install a test allocator as the default allocator, as the
        //    example uses it.  (C-1)
        //
        // Testing:
        //   USAGE EXAMPLE
        // --------------------------------------------------------------------

        if (verbose) printf("\nUSAGE EXAMPLE"
                            "\n=============\n");

        bslma::TestAllocator         da("example", veryVeryVeryVerbose);
        bslma::DefaultAllocatorGuard dag(&da);

///Example 1: Timing Out Idle Connections
/// - - - - - - - - - - - - - - - - - - -
// Suppose an event loop keeps a number of connections open, and wants to
// close a connection that has been idle for 30 seconds.  Each message on a
// connection pushes its deadline back.  We count time in milliseconds.
//
// First, we create a wheel whose values are connection ids, and a table of
// the handle of the timer of each connection:
// ```
        {
        typedef bdlc::TimerWheel<int> Wheel;

        const Wheel::Tick k_TIMEOUT = 30000;  // 30 s, in 1 ms ticks

        Wheel                      wheel;
        bsl::vector<Wheel::Handle> timerOf(3);
// ```
// Then, three connections open at time 0 and each gets a timer:
// ```
        for (int id = 0; id < 3; ++id) {
            timerOf[id] = wheel.schedule(k_TIMEOUT, id);
        }
        ASSERT(3 == wheel.size());
// ```
// Next, a message arrives on connection 1 at time 20000 ms and on connection
// 2 at time 25000 ms; each reschedules the timer of its connection:
// ```
        bsl::vector<int> idle;
        wheel.advance(20000, bsl::back_inserter(idle));
        ASSERT(idle.empty());

        int rc = wheel.reschedule(timerOf[1], 20000 + k_TIMEOUT);
        ASSERT(0 == rc);

        wheel.advance(25000, bsl::back_inserter(idle));
        rc = wheel.reschedule(timerOf[2], 25000 + k_TIMEOUT);
        ASSERT(0 == rc);
// ```
// Then, when the event loop next wakes up, it can ask how long it may sleep
// before a timer is due, capped at one second:
// ```
        ASSERT(5000 == wheel.ticksToNextExpiry(1000000));
        ASSERT(1000 == wheel.ticksToNextExpiry(1000));
// ```
// Now, at time 30000 ms, connection 0 has been idle for 30 seconds and its
// timer expires:
// ```
        bsl::size_t numExpired = wheel.advance(30000,
                                               bsl::back_inserter(idle));
        ASSERT(1 == numExpired);
        ASSERT(1 == idle.size());
        ASSERT(0 == idle[0]);
        ASSERT(!wheel.isScheduled(timerOf[0]));
// ```
// Finally, connection 2 closes cleanly, so its timer is cancelled; a stale
// handle is detected rather than misused:
// ```
        rc = wheel.cancel(timerOf[2]);
        ASSERT(0 == rc);
        rc = wheel.cancel(timerOf[2]);
        ASSERT(0 != rc);
        rc = wheel.cancel(timerOf[0]);  // already expired
        ASSERT(0 != rc);
        ASSERT(1 == wheel.size());
        }
// ```
//
///Example 2: A Simple Callback Scheduler
/// - - - - - - - - - - - - - - - - - - -
// A wheel of `bsl::function<void()>` objects is a simple single-threaded
// callback scheduler.  The wheel never calls the functions itself: the
// client calls those that `advance` hands back.
//
// First, we define a function object that records that it was called (see
// `Record` above `main`).
//
// Then, we schedule three callbacks, two of them due at the same tick, by
// constructing each `bsl::function` in place:
// ```
        {
        typedef bdlc::TimerWheel<bsl::function<void()> > Scheduler;

        bsl::vector<int> log;
        Scheduler        scheduler;

        const Record first  = { &log, 1 };
        const Record second = { &log, 2 };
        const Record third  = { &log, 3 };

        scheduler.emplaceSchedule(10, first);
        scheduler.emplaceSchedule( 5, second);
        scheduler.emplaceSchedule(10, third);
// ```
// Finally, we advance to tick 10 and call the callbacks that are due, which
// come back by expiry tick, and in scheduling order within a tick:
// ```
        bsl::vector<bsl::function<void()> > due;
        scheduler.advance(10, bsl::back_inserter(due));
        for (bsl::size_t i = 0; i < due.size(); ++i) {
            due[i]();
        }
        ASSERT(3 == log.size());
        ASSERT(2 == log[0]);
        ASSERT(1 == log[1]);
        ASSERT(3 == log[2]);
        }
// ```
//
///Example 3: Timeouts Measured in `bsls::TimeInterval`
/// - - - - - - - - - - - - - - - - - - - - - - - - - -
// Suppose the event loop of Example 1 reads its clock as a
// `bsls::TimeInterval` and wants 10 ms timer resolution.
//
// First, we create a wheel whose tick 0 is the current time:
// ```
        {
        typedef bdlc::TimerWheelTimeAdapter<int> TimeWheel;

        const bsls::TimeInterval k_RESOLUTION(0, 10 * 1000 * 1000);  // 10 ms
        const bsls::TimeInterval start(1000, 0);                      // now

        TimeWheel timeWheel(k_RESOLUTION, start);
// ```
// Then, we schedule a timer for 1.005 seconds from now; its expiry is
// rounded up to the next 10 ms tick:
// ```
        const bsls::TimeInterval due = start + bsls::TimeInterval(1, 5000000);
        const TimeWheel::Handle  h   = timeWheel.schedule(due, 7);
        ASSERT(bsls::TimeInterval(1001, 10000000) == timeWheel.expiryTime(h));

        const bsls::TimeInterval maxDelay(5, 0);
        ASSERT(bsls::TimeInterval(1, 10000000) ==
                                     timeWheel.timeToNextExpiry(maxDelay));
// ```
// Next, advancing to 1.009 seconds from now hands back nothing, as that
// time is rounded down to a tick:
// ```
        bsl::vector<int> fired;
        timeWheel.advance(bsls::TimeInterval(1001, 9000000),
                          bsl::back_inserter(fired));
        ASSERT(fired.empty());
        ASSERT(bsls::TimeInterval(0, 1000000) ==
                                     timeWheel.timeToNextExpiry(maxDelay));
// ```
// Finally, advancing to the expiry time hands back the timer:
// ```
        timeWheel.advance(bsls::TimeInterval(1001, 10000000),
                          bsl::back_inserter(fired));
        ASSERT(1 == fired.size());
        ASSERT(7 == fired[0]);
        }
// ```
      } break;
      case 14: {
        // --------------------------------------------------------------------
        // TIME INTERVAL ADAPTER
        //
        // Concerns:
        // 1. `TimerWheel_TimeUtil` converts durations to ticks exactly,
        //    rounding up or down as asked, for exact multiples, one
        //    nanosecond over, resolutions of 1 ns, of seconds, and of odd
        //    lengths, and over the whole range of `bsls::TimeInterval`,
        //    reporting (not wrapping) results that do not fit; and converts
        //    ticks back to durations, reporting results that do not fit.
        // 2. The adapter keeps its resolution, origin, and current time, and
        //    uses its allocator (not the default one).
        // 3. Expiries are rounded up and `advance` rounds down, so no timer
        //    is handed back before its requested time, and each is handed
        //    back by the first `advance` at or after its `expiryTime`.
        // 4. `reschedule`, `cancel`, `emplaceSchedule`, the bounded
        //    `advance`, and `timeToNextExpiry` (with caps) work in time
        //    terms.
        // 5. Far-future times whose tick is at or near the largest `Tick`
        //    work.
        // 6. Move construction, move assignment, and both `swap`s carry the
        //    resolution, origin, and current time with the timers.
        // 7. Precondition violations are detected.
        //
        // Plan:
        // 1. Table-driven tests of both conversions, and a randomized
        //    cross-check against 128-bit arithmetic where the compiler has
        //    it.  (C-1)
        // 2. Check the accessors and allocator use of adapters created with
        //    and without an origin.  (C-2)
        // 3. For several resolutions, schedule timers at random times and
        //    advance by random steps, checking each value handed back against
        //    its requested time and expiry time.  (C-3,4)
        // 4. Schedule at the time of the largest tick for a 1 ns resolution
        //    and advance to it.  (C-5)
        // 5. Move and swap adapters with different settings.  (C-6)
        // 6. Use `bsls::AssertTestHandlerGuard`.  (C-7)
        //
        // Testing:
        //   int durationToTicks(Uint64 *, const TimeInterval&, Int64, bool);
        //   int ticksToDuration(TimeInterval *, Uint64, Int64);
        //   TimerWheelTimeAdapter(const TimeInterval&, const alloc& = {});
        //   TimerWheelTimeAdapter(const TI&, const TI&, const alloc& = {});
        //   TimerWheelTimeAdapter(MovableRef<TimerWheelTimeAdapter>);
        //   TimerWheelTimeAdapter(MovableRef<TWTA>, const alloc&);
        //   TWTA& operator=(MovableRef<TimerWheelTimeAdapter> rhs);
        //   size_type advance(const TimeInterval& now, OUTPUT_ITERATOR out);
        //   int advance(const TimeInterval&, size_type, OUTPUT_ITERATOR);
        //   int cancel(Handle handle);
        //   Handle emplaceSchedule(const TimeInterval&, ARGS&&...);
        //   int reschedule(Handle handle, const TimeInterval& time);
        //   Handle schedule(const TimeInterval& time, const VALUE& value);
        //   Handle schedule(const TimeInterval&, MovableRef<VALUE>);
        //   void swap(TimerWheelTimeAdapter& other);
        //   Wheel& wheel();
        //   TimeInterval currentTime() const;
        //   TimeInterval expiryTime(Handle handle) const;
        //   allocator_type get_allocator() const;
        //   TimeInterval origin() const;
        //   TimeInterval resolution() const;
        //   TimeInterval timeToNextExpiry(const TimeInterval&) const;
        //   Tick toTickCeil(const TimeInterval& time) const;
        //   Tick toTickFloor(const TimeInterval& time) const;
        //   TimeInterval toTime(Tick tick) const;
        //   const Wheel& wheel() const;
        //   void swap(TimerWheelTimeAdapter& a, TimerWheelTimeAdapter& b);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTIME INTERVAL ADAPTER"
                            "\n=====================\n");

        typedef bsls::TimeInterval                TI;
        typedef bdlc::TimerWheel_TimeUtil         Util;
        typedef bdlc::TimerWheelTimeAdapter<int> TObj;
        typedef bsls::Types::Int64                Int64;

        const Int64 k_NS = 1000000000;
        const Int64 k_MAX_SECONDS = static_cast<Int64>(k_MAX_TICK >> 1);

        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator za("other",   veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        if (verbose) printf("\tdurationToTicks\n");
        {
            static const struct {
                int    d_line;
                Int64  d_seconds;
                int    d_nanoseconds;
                Int64  d_resolution;
                int    d_rcFloor;     // 0 if the floor fits
                Uint64 d_floor;
                int    d_rcCeil;      // 0 if the ceiling fits
                Uint64 d_ceil;
            } DATA[] = {
              { L_, 0,             0,         1,       0, 0,  0, 0 },
              { L_, 0,             1,         1,       0, 1,  0, 1 },
              { L_, 0,            10,        10,       0, 1,  0, 1 },
              { L_, 0,            11,        10,       0, 1,  0, 2 },
              { L_, 0,             9,        10,       0, 0,  0, 1 },
              { L_, 1,             0,      k_NS,       0, 1,  0, 1 },
              { L_, 1,             1,      k_NS,       0, 1,  0, 2 },
              { L_, 0,     999999999,      k_NS,       0, 0,  0, 1 },
              { L_, 7,             0,  7 * k_NS,       0, 1,  0, 1 },
              { L_, 7,             1,  7 * k_NS,       0, 1,  0, 2 },
              { L_, 13,            0,  7 * k_NS,       0, 1,  0, 2 },
              { L_, 1,     500000000,   3 * k_NS / 2,  0, 1,  0, 1 },
              // largest tick at 1 ns: 2^64 - 1 ns
              { L_, 18446744073, 709551615, 1,         0, k_MAX_TICK,
                                                       0, k_MAX_TICK },
              { L_, 18446744073, 709551614, 1,         0, k_MAX_TICK - 1,
                                                       0, k_MAX_TICK - 1 },
              { L_, 18446744073, 709551616, 1,         1, 0,  1, 0 },
              // just under 2^64 ticks of 10 ns, rounding up past the end
              { L_, 184467440737, 95516150, 10,        0, k_MAX_TICK,
                                                       0, k_MAX_TICK },
              { L_, 184467440737, 95516151, 10,        0, k_MAX_TICK,
                                                       1, 0 },
              // whole range of `TimeInterval`
              { L_, k_MAX_SECONDS, 999999999, 1,       1, 0,  1, 0 },
              { L_, k_MAX_SECONDS, 999999999, k_NS,    0,
                    static_cast<Uint64>(k_MAX_SECONDS),
                                                       0,
                    static_cast<Uint64>(k_MAX_SECONDS) + 1 },
              { L_, k_MAX_SECONDS, 0,         k_NS,    0,
                    static_cast<Uint64>(k_MAX_SECONDS),
                                                       0,
                    static_cast<Uint64>(k_MAX_SECONDS) },
              { L_, k_MAX_SECONDS, 999999999, k_MAX_SECONDS,
                                                       0, 1000000000,
                                                       0, 1000000001 },
            };
            const int NUM_DATA = sizeof DATA / sizeof *DATA;

            for (int ti = 0; ti < NUM_DATA; ++ti) {
                const int   LINE = DATA[ti].d_line;
                const TI    D(DATA[ti].d_seconds, DATA[ti].d_nanoseconds);
                const Int64 R = DATA[ti].d_resolution;

                Uint64 result = 42;
                int    rc = Util::durationToTicks(&result, D, R, false);
                ASSERTV(LINE, DATA[ti].d_rcFloor == (0 != rc));
                ASSERTV(LINE, result, rc ? 42 == result
                                         : DATA[ti].d_floor == result);

                result = 42;
                rc     = Util::durationToTicks(&result, D, R, true);
                ASSERTV(LINE, DATA[ti].d_rcCeil == (0 != rc));
                ASSERTV(LINE, result, rc ? 42 == result
                                         : DATA[ti].d_ceil == result);
            }
        }

        if (verbose) printf("\tticksToDuration\n");
        {
            static const struct {
                int    d_line;
                Uint64 d_ticks;
                Int64  d_resolution;
                int    d_rc;
                Int64  d_seconds;
                int    d_nanoseconds;
            } DATA[] = {
              { L_, 0,                  1,     0, 0,           0         },
              { L_, 1,                  1,     0, 0,           1         },
              { L_, 1000000000,         1,     0, 1,           0         },
              { L_, 3,                  k_NS / 2, 0, 1,        500000000 },
              { L_, k_MAX_TICK,         1,     0, 18446744073, 709551615 },
              { L_, k_MAX_TICK,         10,    0, 184467440737, 95516150 },
              { L_, k_MAX_TICK >> 1,    k_NS,  0, k_MAX_SECONDS, 0       },
              { L_, (k_MAX_TICK >> 1) + 1, k_NS, 1, 0,         0         },
              { L_, k_MAX_TICK,         k_NS,  1, 0,           0         },
              { L_, k_MAX_TICK,  k_MAX_SECONDS, 1, 0,          0         },
            };
            const int NUM_DATA = sizeof DATA / sizeof *DATA;

            for (int ti = 0; ti < NUM_DATA; ++ti) {
                const int LINE = DATA[ti].d_line;

                TI        result(5, 5);
                const int rc = Util::ticksToDuration(&result,
                                                     DATA[ti].d_ticks,
                                                     DATA[ti].d_resolution);
                ASSERTV(LINE, DATA[ti].d_rc == (0 != rc));
                ASSERTV(LINE, rc ? TI(5, 5) == result
                                 : TI(DATA[ti].d_seconds,
                                      DATA[ti].d_nanoseconds) == result);
            }
        }

#ifdef __SIZEOF_INT128__
        if (verbose) printf("\trandomized cross-check\n");
        {
            typedef unsigned __int128 U128;

            Uint64 seed = 77;
            for (int i = 0; i < 100000; ++i) {
                const int   sShift = 1 + static_cast<int>(
                                                  nextRandom(&seed) % 63);
                const int   rShift = 1 + static_cast<int>(
                                                  nextRandom(&seed) % 63);
                const Int64 s = static_cast<Int64>(
                                              nextRandom(&seed) >> sShift);
                const int   n = static_cast<int>(nextRandom(&seed) % k_NS);
                Int64       r = static_cast<Int64>(
                                              nextRandom(&seed) >> rShift);
                if (0 == r) {
                    r = 1;
                }
                const U128 total = static_cast<U128>(s) * k_NS + n;
                const U128 fl    = total / r;
                const U128 cl    = fl + (0 != total % r);

                Uint64 result;

                int rc = Util::durationToTicks(&result, TI(s, n), r, false);
                ASSERTV(i, (fl > k_MAX_TICK) == (0 != rc));
                ASSERTV(i, rc || fl == result);
                rc = Util::durationToTicks(&result, TI(s, n), r, true);
                ASSERTV(i, (cl > k_MAX_TICK) == (0 != rc));
                ASSERTV(i, rc || cl == result);

                const Uint64 t = nextRandom(&seed)
                                     >> (nextRandom(&seed) % 64);
                const U128   d = static_cast<U128>(t) * r;
                TI           back;
                rc = Util::ticksToDuration(&back, t, r);
                ASSERTV(i, (d / k_NS > static_cast<U128>(k_MAX_SECONDS))
                                                               == (0 != rc));
                if (0 == rc) {
                    ASSERTV(i, static_cast<U128>(back.seconds()) * k_NS
                                                + back.nanoseconds() == d);
                }
            }
        }
#endif

        if (verbose) printf("\tconstruction and accessors\n");
        {
            const TI R(0, 10000000);
            {
                TObj mX(R, &oa);  const TObj& X = mX;
                ASSERT(R    == X.resolution());
                ASSERT(TI() == X.origin());
                ASSERT(TI() == X.currentTime());
                ASSERT(&oa  == X.get_allocator().mechanism());
                ASSERT(X.wheel().empty());
                ASSERT(0 == oa.numBlocksTotal());
            }
            {
                const TI O(-50, 0);

                TObj mX(R, O, &oa);  const TObj& X = mX;
                ASSERT(O == X.origin());
                ASSERT(O == X.currentTime());
                ASSERT(0 == X.toTickCeil(O));
                ASSERT(1 == X.toTickCeil(O + TI(0, 1)));
                ASSERT(0 == X.toTickFloor(O + TI(0, 9999999)));
                ASSERT(TI(-49, -990000000) == X.toTime(1));

                const Handle h = mX.schedule(TI(1, 0), 5);
                ASSERT(5100 == X.wheel().expiry(h));
                ASSERT(TI(1, 0) == X.expiryTime(h));
                ASSERT(0 < oa.numBlocksInUse());
                ASSERT(5 == mX.wheel().value(h));
            }
            ASSERT(0 == oa.numBlocksInUse());
        }

        if (verbose) printf("\tnever early, first advance at or after\n");
        {
            const TI RESOLUTIONS[] = { TI(0, 1), TI(0, 7), TI(0, 1000000),
                                       TI(1, 0), TI(3, 500000000) };
            for (int ri = 0; ri < 5; ++ri) {
                const TI R = RESOLUTIONS[ri];
                const TI O(12345, 678);

                TObj mX(R, O, &oa);  const TObj& X = mX;

                bsl::vector<TI>     requested(&sa);
                bsl::vector<Handle> handles(&sa);
                Uint64              seed = 1000 + ri;
                const Int64         span = 50 * R.totalNanoseconds();

                for (int i = 0; i < 200; ++i) {
                    TI t;
                    t.setTotalNanoseconds(static_cast<Int64>(
                                   nextRandom(&seed)
                                 % static_cast<Uint64>(span)));
                    t += O;
                    requested.push_back(t);
                    handles.push_back(i % 2 ? mX.schedule(t, i)
                                            : mX.emplaceSchedule(t, i));
                    ASSERTV(ri, i, t <= X.expiryTime(handles[i]));
                    ASSERTV(ri, i, X.expiryTime(handles[i]) < t + R);
                }

                // Reschedule some, cancel some.

                for (int i = 0; i < 200; i += 7) {
                    TI t = requested[i] + TI(0, 3);
                    ASSERTV(ri, i, 0 == mX.reschedule(handles[i], t));
                    requested[i] = t;
                }
                for (int i = 3; i < 200; i += 11) {
                    ASSERTV(ri, i, 0 == mX.cancel(handles[i]));
                    ASSERTV(ri, i, 0 != mX.cancel(handles[i]));
                }

                TI               now = O;
                bool             advanced = false;
                bsl::vector<int> out(&sa);
                while (!X.wheel().empty()) {
                    TI step;
                    step.setTotalNanoseconds(static_cast<Int64>(
                                   nextRandom(&seed)
                                 % static_cast<Uint64>(span / 20 + 1)));
                    const TI next = now + step;

                    const TI wait = X.timeToNextExpiry(TI(1000, 0));
                    out.clear();
                    if (nextRandom(&seed) % 2) {
                        mX.advance(next, bsl::back_inserter(out));
                    }
                    else {
                        while (0 != mX.advance(next,
                                               2,
                                               bsl::back_inserter(out))) {
                        }
                    }
                    ASSERTV(ri, next == X.currentTime());
                    if (!out.empty()) {
                        ASSERTV(ri, now + wait <= next);
                    }
                    for (bsl::size_t j = 0; j < out.size(); ++j) {
                        const int id = out[j];
                        ASSERTV(ri, id, requested[id] <= next);
                        ASSERTV(ri, id, 0 != (id - 3) % 11 || id < 3);

                        // It was not due at the previous advance.

                        ASSERTV(ri, id, !advanced ||
                                        now < X.toTime(X.toTickCeil(
                                                          requested[id])));
                        ASSERTV(ri, id, X.toTime(X.toTickCeil(
                                                   requested[id])) <= next);
                    }
                    now      = next;
                    advanced = true;
                }
            }
            ASSERT(0 == oa.numBlocksInUse());
        }

        if (verbose) printf("\ttimeToNextExpiry\n");
        {
            const TI R(0, 1000000);  // 1 ms

            TObj mX(R, TI(100, 0), &oa);  const TObj& X = mX;

            ASSERT(TI(7, 0) == X.timeToNextExpiry(TI(7, 0)));
            ASSERT(TI()     == X.timeToNextExpiry(TI()));

            mX.schedule(TI(101, 500000), 1);  // rounds up to 101.001
            ASSERT(TI(1, 1000000) == X.timeToNextExpiry(TI(7, 0)));
            ASSERT(TI(1, 1000000) == X.timeToNextExpiry(TI(1, 1000000)));
            ASSERT(TI(1, 0)       == X.timeToNextExpiry(TI(1, 0)));
            ASSERT(TI()           == X.timeToNextExpiry(TI()));

            bsl::vector<int> out(&sa);
            mX.advance(TI(101, 700000), bsl::back_inserter(out));
            ASSERT(out.empty());
            ASSERT(TI(0, 300000) == X.timeToNextExpiry(TI(7, 0)));

            // A timer due at the current tick but after the current time is
            // not yet due.

            mX.schedule(TI(101, 900000), 2);
            ASSERT(TI(0, 300000) == X.timeToNextExpiry(TI(7, 0)));

            // A far-away timer with a large cap.

            TObj mY(R, &oa);  const TObj& Y = mY;
            mY.schedule(TI(1000000, 1), 3);
            ASSERT(TI(1000000, 1000000) == Y.timeToNextExpiry(TI(2000000)));
            ASSERT(TI(999999, 0) == Y.timeToNextExpiry(TI(999999)));
            ASSERT(TI(1000000, 1000000) == Y.timeToNextExpiry(
                                                 TI(k_MAX_SECONDS - 1, 0)));
        }

        if (verbose) printf("\tnear the tick limit\n");
        {
            TObj mX(TI(0, 1), &oa);  const TObj& X = mX;

            const TI LAST(18446744073, 709551615);   // tick 2^64 - 1

            ASSERT(k_MAX_TICK == X.toTickCeil(LAST));
            ASSERT(LAST == X.toTime(k_MAX_TICK));

            const Handle h = mX.schedule(LAST, 1);
            const Handle g = mX.schedule(LAST - TI(0, 1), 2);
            ASSERT(LAST == X.expiryTime(h));

            bsl::vector<int> out(&sa);
            mX.advance(LAST - TI(0, 1), bsl::back_inserter(out));
            ASSERT(1 == out.size() && 2 == out[0]);
            ASSERT(!X.wheel().isScheduled(g));
            ASSERT(TI(0, 1) == X.timeToNextExpiry(TI(1, 0)));
            mX.advance(LAST, bsl::back_inserter(out));
            ASSERT(2 == out.size() && 1 == out[1]);

            // A coarse resolution reaches the end of `TimeInterval`.

            TObj mY(TI(1, 0), &oa);  const TObj& Y = mY;

            const TI END(k_MAX_SECONDS, 999999999);
            ASSERT(static_cast<Uint64>(k_MAX_SECONDS) == Y.toTickFloor(END));
            const Handle e = mY.schedule(TI(k_MAX_SECONDS, 0), 3);
            ASSERT(TI(k_MAX_SECONDS, 0) == Y.expiryTime(e));
            mY.advance(END, bsl::back_inserter(out));
            ASSERT(3 == out.size() && 3 == out[2]);
        }
        ASSERT(0 == oa.numBlocksInUse());

        if (verbose) printf("\tmove and swap\n");
        {
            TObj mX(TI(0, 1000), TI(10, 0), &oa);

            const Handle h = mX.schedule(TI(11, 0), 1);

            bsl::vector<int> out(&sa);
            mX.advance(TI(10, 5), bsl::back_inserter(out));

            TObj mY(MoveUtil::move(mX));  const TObj& Y = mY;
            ASSERT(TI(0, 1000) == Y.resolution());
            ASSERT(TI(10, 0)   == Y.origin());
            ASSERT(TI(10, 5)   == Y.currentTime());
            ASSERT(Y.wheel().isScheduled(h));
            ASSERT(mX.wheel().empty());

            TObj mZ(MoveUtil::move(mY), &za);  const TObj& Z = mZ;
            ASSERT(&za == Z.get_allocator().mechanism());
            ASSERT(TI(10, 5) == Z.currentTime());
            ASSERT(Z.wheel().isScheduled(h));

            TObj mW(TI(2, 0), &oa);  const TObj& W = mW;
            mW = MoveUtil::move(mZ);
            ASSERT(TI(0, 1000) == W.resolution());
            ASSERT(TI(10, 5)   == W.currentTime());
            ASSERT(W.wheel().isScheduled(h));
            ASSERT(&oa == W.get_allocator().mechanism());

            TObj mV(TI(3, 0), TI(1, 0), &oa);  const TObj& V = mV;
            mV.swap(mW);
            ASSERT(TI(0, 1000) == V.resolution());
            ASSERT(TI(3, 0)    == W.resolution());
            ASSERT(V.wheel().isScheduled(h));

            TObj mU(TI(4, 0), &za);  const TObj& U = mU;
            swap(mU, mV);
            ASSERT(TI(0, 1000) == U.resolution());
            ASSERT(TI(4, 0)    == V.resolution());
            ASSERT(U.wheel().isScheduled(h));
            ASSERT(&za == U.get_allocator().mechanism());

            out.clear();
            mU.advance(TI(11, 0), bsl::back_inserter(out));
            ASSERT(1 == out.size() && 1 == out[0]);
        }
        ASSERT(0 == oa.numBlocksInUse());
        ASSERT(0 == za.numBlocksInUse());

        if (verbose) printf("\tnegative tests\n");
        {
            bsls::AssertTestHandlerGuard hG;

            ASSERT_FAIL(TObj(TI(), &oa));
            ASSERT_FAIL(TObj(TI(0, -1), &oa));
            ASSERT_PASS(TObj(TI(0, 1), &oa));

            TObj mX(TI(0, 1), TI(10, 0), &oa);  const TObj& X = mX;

            bsl::vector<int> out(&sa);

            ASSERT_FAIL(mX.schedule(TI(9, 0), 1));
            ASSERT_PASS(mX.schedule(TI(10, 0), 1));
            ASSERT_FAIL(mX.schedule(TI(k_MAX_SECONDS, 0), 1));
            ASSERT_FAIL(X.toTickCeil(TI(9, 999999999)));
            ASSERT_FAIL(X.toTickFloor(TI(9, 999999999)));
            ASSERT_FAIL(X.toTickFloor(TI(k_MAX_SECONDS, 0)));

            mX.advance(TI(11, 0), bsl::back_inserter(out));
            ASSERT_FAIL(mX.advance(TI(10, 0), bsl::back_inserter(out)));
            ASSERT_FAIL(mX.advance(TI(10, 0), 1, bsl::back_inserter(out)));
            ASSERT_PASS(mX.advance(TI(11, 0), bsl::back_inserter(out)));
            ASSERT_FAIL(X.timeToNextExpiry(TI(0, -1)));
            ASSERT_PASS(X.timeToNextExpiry(TI()));

            TObj mC(TI(1, 0), TI(10, 0), &oa);  const TObj& C = mC;
            ASSERT_FAIL(C.toTime(k_MAX_TICK));
            ASSERT_PASS(C.toTime(1000));

            TObj mZ(TI(0, 1), &za);
            ASSERT_FAIL(mX.swap(mZ));
            ASSERT_PASS(swap(mX, mZ));

            Uint64 ticks;
            ASSERT_FAIL(Util::durationToTicks(&ticks, TI(0, 1), 0, true));
            ASSERT_FAIL(Util::durationToTicks(&ticks, TI(0, -1), 1, true));
            TI d;
            ASSERT_FAIL(Util::ticksToDuration(&d, 1, 0));
            ASSERT_PASS(Util::ticksToDuration(&d, 1, 1));
        }
      } break;
      case 13: {
        // --------------------------------------------------------------------
        // NEGATIVE TESTS (PRECONDITIONS)
        //
        // Concerns:
        // 1. Each checkable precondition is detected in the appropriate build
        //    mode: `advance` to an earlier tick, `value` and `expiry` of a
        //    stale handle, a null `removedValue`, an empty range, and a
        //    member `swap` of wheels with different allocators.
        //
        // Plan:
        // 1. Use `bsls::AssertTestHandlerGuard` and `ASSERT_FAIL` /
        //    `ASSERT_PASS` for each precondition, with valid and invalid
        //    arguments.  (C-1)
        //
        // Testing:
        //   CONCERN: precondition violations are detected
        // --------------------------------------------------------------------

        if (verbose) printf("\nNEGATIVE TESTS (PRECONDITIONS)"
                            "\n==============================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other",  veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        bsls::AssertTestHandlerGuard hG;

        Obj          mX(100, &oa);  const Obj& X = mX;
        const Handle h = mX.schedule(200, 1);
        const Handle g = mX.schedule(300, 2);
        ASSERT(0 == mX.cancel(g));

        bsl::vector<int> out(&sa);

        ASSERT_FAIL(mX.advance(99, bsl::back_inserter(out)));
        ASSERT_FAIL(mX.advance(99, 1, bsl::back_inserter(out)));
        ASSERT_PASS(mX.advance(100, bsl::back_inserter(out)));
        ASSERT_PASS(mX.advance(100, 1, bsl::back_inserter(out)));

        ASSERT_FAIL(mX.value(g));
        ASSERT_FAIL(X.value(g));
        ASSERT_FAIL(X.expiry(g));
        ASSERT_PASS(mX.value(h));
        ASSERT_PASS(X.value(h));
        ASSERT_PASS(X.expiry(h));

        int removed = 0;
        ASSERT_FAIL(mX.cancel(h, 0));
        ASSERT_PASS(mX.cancel(g, &removed));

        ASSERT_FAIL(mX.rescheduleInRange(h, 500, 499));
        ASSERT_PASS(mX.rescheduleInRange(h, 500, 500));
        ASSERT_FAIL(Obj::bestTickInRange(5, 4));
        ASSERT_PASS(Obj::bestTickInRange(5, 5));

        Obj mY(&oa);
        Obj mZ(&za);
        ASSERT_FAIL(mX.swap(mZ));
        ASSERT_PASS(mX.swap(mY));
        ASSERT_PASS(swap(mX, mZ));
      } break;
      case 12: {
        // --------------------------------------------------------------------
        // RANDOMIZED MODEL CHECK
        //
        // Concerns:
        // 1. Over random sequences of `schedule`, `emplaceSchedule`,
        //    `cancel`, `reschedule`, `rescheduleInRange`, `advance` (bounded
        //    and unbounded), and `clear`, with expiries and jumps spanning
        //    the whole 64-bit range, the wheel hands back the same values in
        //    the same order as a reference model: a `bsl::multimap` keyed by
        //    (effective expiry, scheduling sequence number).
        // 2. `size`, `isScheduled`, `expiry`, and `ticksToNextExpiry` agree
        //    with the model throughout.
        //
        // Plan:
        // 1. For 300 fixed seeds and several start ticks (including ones
        //    near the 64-bit limit), run 1500 random operations on 64 timer
        //    slots, checking each result and the accessors against the
        //    model.  (C-1,2)
        //
        // Testing:
        //   CONCERN: randomized model check against `bsl::multimap`
        // --------------------------------------------------------------------

        if (verbose) printf("\nRANDOMIZED MODEL CHECK"
                            "\n======================\n");

        typedef bsl::pair<Tick, Uint64>       Key;
        typedef bsl::multimap<Key, int>       Model;

        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        const Tick STARTS[] = { 0, 1000, k_MAX_TICK - 100000,
                                (static_cast<Tick>(1) << 40) - 3 };
        const int  NUM_STARTS = sizeof STARTS / sizeof *STARTS;
        const int  K = 64;

        for (Uint64 seed0 = 1; seed0 <= 300; ++seed0) {
            Uint64     seed = seed0;
            const Tick START = STARTS[seed0 % NUM_STARTS];

            Obj    mX(START, &oa);  const Obj& X = mX;
            Model  model(&sa);
            Uint64 seq = 0;

            bsl::vector<Handle>          handles(K, 0, &sa);
            bsl::vector<Model::iterator> its(K, model.end(), &sa);
            bsl::vector<char>            live(K, 0, &sa);

            for (int step = 0; step < 1500; ++step) {
                const Uint64 r  = nextRandom(&seed);
                const int    c  = static_cast<int>(r % K);
                const int    op = static_cast<int>((r >> 8) % 20);
                const Tick   now = X.currentTick();

                const Uint64 span = static_cast<Uint64>(1) << ((r >> 16) % 64);
                Tick         e    = now + nextRandom(&seed) % span;
                if (e < now) {
                    e = k_MAX_TICK - nextRandom(&seed) % 1000;
                }
                if (0 == (r >> 30) % 16 && now > 0) {
                    e = now - 1 - nextRandom(&seed) % (now < 50 ? now : 50);
                }
                const Tick eff = e < now ? now : e;

                if (op < 7) {
                    if (live[c]) {
                        ASSERTV(seed0, step, 0 == mX.cancel(handles[c]));
                        model.erase(its[c]);
                    }
                    handles[c] = op % 2 ? mX.schedule(e, c)
                                        : mX.emplaceSchedule(e, c);
                    its[c]     = model.insert(
                                   bsl::make_pair(Key(eff, seq++), c));
                    live[c]    = 1;
                }
                else if (op < 10) {
                    const int rc = mX.reschedule(handles[c], e);
                    ASSERTV(seed0, step, live[c] == (0 == rc));
                    if (live[c]) {
                        model.erase(its[c]);
                        its[c] = model.insert(
                                   bsl::make_pair(Key(eff, seq++), c));
                    }
                }
                else if (op < 12) {
                    const Tick lo = e;
                    const Tick d  = nextRandom(&seed) % 5000;
                    const Tick hi = e + d < e ? k_MAX_TICK : e + d;
                    const int  rc = mX.rescheduleInRange(handles[c], lo, hi);
                    ASSERTV(seed0, step, live[c] == (0 == rc));
                    if (live[c]) {
                        const Tick old = its[c]->first.first;
                        if (old < lo || hi < old) {
                            const Tick b  = Obj::bestTickInRange(lo, hi);
                            const Tick be = b < now ? now : b;
                            model.erase(its[c]);
                            its[c] = model.insert(
                                   bsl::make_pair(Key(be, seq++), c));
                        }
                        ASSERTV(seed0, step,
                                its[c]->first.first == X.expiry(handles[c]));
                    }
                }
                else if (op < 13) {
                    const int rc = mX.cancel(handles[c]);
                    ASSERTV(seed0, step, live[c] == (0 == rc));
                    if (live[c]) {
                        model.erase(its[c]);
                        live[c] = 0;
                    }
                }
                else if (op < 19) {
                    const Uint64 jump =
                              nextRandom(&seed)
                            % (static_cast<Uint64>(1) << ((r >> 24) % 48));
                    const Tick   to   = now + jump < now ? k_MAX_TICK
                                                         : now + jump;

                    bsl::vector<int> out(&sa);
                    if (op == 18) {
                        // bounded, in small batches
                        const bsl::size_t max = 1 + (r >> 40) % 3;
                        while (0 != mX.advance(to,
                                               max,
                                               bsl::back_inserter(out))) {
                        }
                    }
                    else {
                        mX.advance(to, bsl::back_inserter(out));
                    }
                    ASSERTV(seed0, step, to == X.currentTick());
                    bsl::vector<int> expected(&sa);
                    while (!model.empty() &&
                           model.begin()->first.first <= to) {
                        expected.push_back(model.begin()->second);
                        live[model.begin()->second] = 0;
                        model.erase(model.begin());
                    }
                    ASSERTV(seed0, step, expected == out);
                }
                else {
                    if (0 == (r >> 50) % 8) {
                        mX.clear();
                        model.clear();
                        for (int i = 0; i < K; ++i) {
                            live[i] = 0;
                        }
                    }
                }

                ASSERTV(seed0, step, model.size() == X.size());
                for (int i = 0; i < K; ++i) {
                    ASSERTV(seed0, step, i,
                            (0 != live[i]) == X.isScheduled(handles[i]));
                    if (live[i]) {
                        ASSERTV(seed0, step, i,
                                its[i]->first.first ==
                                                     X.expiry(handles[i]));
                    }
                }
                const Tick cap = nextRandom(&seed)
                               % (static_cast<Uint64>(1) << ((r >> 34) % 40));
                Tick       exp = cap;
                if (!model.empty()) {
                    const Tick d = model.begin()->first.first
                                 - X.currentTick();
                    exp = d < cap ? d : cap;
                }
                ASSERTV(seed0, step, exp == X.ticksToNextExpiry(cap));
            }
        }
        ASSERTV(0 == oa.numBlocksInUse());
      } break;
      case 11: {
        // --------------------------------------------------------------------
        // VALUE TYPES AND EMPLACE
        //
        // Concerns:
        // 1. `schedule(MovableRef)` and `emplaceSchedule` work for every
        //    `bsltf` value type, including move-only and allocating ones,
        //    and values are handed back by `advance` (moved) in order.
        // 2. If allocating storage or constructing the value throws,
        //    `schedule` and `emplaceSchedule` leave the wheel unchanged
        //    (strong guarantee), and nothing leaks.
        // 3. Allocator-aware values use the wheel's allocator.
        // 4. Scheduling a copy of a value of the wheel itself works, even
        //    when the node storage grows.
        //
        // Plan:
        // 1. For each type in `TEST_TYPES_MOVABLE`, schedule 40 values (half
        //    moved, half emplaced) in `BSLMA_TESTALLOCATOR_EXCEPTION_TEST`
        //    loops, checking the size at the start of each attempt; then
        //    advance through all of them with a move-inserting output
        //    iterator.  (C-1..3)
        // 2. For each type in `TEST_TYPES_COPYABLE`, schedule a copy with
        //    exception injection, then 100 copies of the value of a timer
        //    of the wheel, with `schedule` and `emplaceSchedule`.  (C-2,4)
        //
        // Testing:
        //   Handle emplaceSchedule(Tick expiry, ARGS&&... arguments);
        //   Handle schedule(Tick expiry, MovableRef<VALUE> value);
        //   CONCERN: `bsltf` value types, including move-only and allocating
        //   CONCERN: `schedule` is exception neutral with the strong guarantee
        //   CONCERN: scheduling a value of the wheel itself (aliasing)
        // --------------------------------------------------------------------

        if (verbose) printf("\nVALUE TYPES AND EMPLACE"
                            "\n=======================\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase11Movable,
                                                 TEST_TYPES_MOVABLE);
        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase11Copyable,
                                                 TEST_TYPES_COPYABLE);
      } break;
      case 10: {
        // --------------------------------------------------------------------
        // CLEAR AND RESERVE
        //
        // Concerns:
        // 1. `clear` destroys every value, makes every handle stale, keeps
        //    the current tick and the memory, and the wheel stays usable.
        // 2. After `reserve(n)`, scheduling up to `n` timers allocates
        //    nothing; `reserve` of a smaller number does nothing.
        // 3. `reserve` of more than `2^32 - 16` timers throws
        //    `bsl::length_error` without changing the wheel.
        // 4. Node storage spans several chunks, and node addresses (and so
        //    references from `value`) never change.
        //
        // Plan:
        // 1. Schedule `CountedValue`s across all levels, `clear`, and check
        //    counts, handles, current tick, and memory.  (C-1)
        // 2. `reserve` then schedule with a `TestAllocatorMonitor`.  (C-2)
        // 3. Call `reserve` with a too-large count.  (C-3)
        // 4. Keep the addresses of values while scheduling 5000 timers and
        //    check that they do not change.  (C-4)
        //
        // Testing:
        //   void clear();
        //   void reserve(size_type numTimers);
        //   Node *nodeAt(Uint32 index) const;
        // --------------------------------------------------------------------

        if (verbose) printf("\nCLEAR AND RESERVE"
                            "\n=================\n");

        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        if (verbose) printf("\tclear\n");
        {
            bdlc::TimerWheel<CountedValue>        mX(5, &oa);
            const bdlc::TimerWheel<CountedValue>& X = mX;

            mX.clear();  // no memory yet
            ASSERT(0 == oa.numBlocksTotal());

            bsl::vector<Handle> handles(&sa);
            for (int i = 0; i < 64; ++i) {
                handles.push_back(mX.schedule(
                                5 + (static_cast<Tick>(1) << i % 64) - 1,
                                CountedValue(i)));
            }
            ASSERT(64 == CountedValue::numLive());

            const bsls::Types::Int64 inUse = oa.numBytesInUse();
            mX.clear();
            ASSERT(0 == CountedValue::numLive());
            ASSERT(X.empty());
            ASSERT(5 == X.currentTick());
            ASSERT(inUse == oa.numBytesInUse());
            for (int i = 0; i < 64; ++i) {
                ASSERTV(i, !X.isScheduled(handles[i]));
            }
            ASSERT(X.ticksToNextExpiry(77) == 77);

            const Handle h = mX.schedule(9, CountedValue(9));

            bsl::vector<CountedValue> out(&sa);
            ASSERT(1 == mX.advance(100, bsl::back_inserter(out)));
            ASSERT(9 == out[0].id());
            ASSERT(!X.isScheduled(h));
            ASSERT(inUse == oa.numBytesInUse());
        }
        ASSERT(0 == CountedValue::numLive());
        ASSERT(0 == oa.numBlocksInUse());

        if (verbose) printf("\treserve\n");
        {
            const bsls::Types::Int64 blocks0 = oa.numBlocksTotal();

            Obj mX(&oa);  const Obj& X = mX;
            mX.reserve(0);
            ASSERT(blocks0 == oa.numBlocksTotal());

            mX.reserve(1000);
            const bsls::Types::Int64 blocks = oa.numBlocksTotal();
            ASSERT(blocks0 < blocks);

            mX.reserve(10);
            ASSERT(blocks == oa.numBlocksTotal());

            bslma::TestAllocatorMonitor oam(&oa);
            for (int i = 0; i < 1000; ++i) {
                mX.schedule(i * 997, i);
            }
            ASSERT(oam.isTotalSame());
            ASSERT(1000 == X.size());

            // Cancelling and scheduling again reuses nodes.

            for (Handle h = 0; h < 1000; ++h) {
                // A handle of a node never in use is rejected.
                ASSERT(!X.isScheduled(h));
            }
            mX.clear();
            for (int i = 0; i < 1000; ++i) {
                mX.schedule(i, i);
            }
            ASSERT(oam.isTotalSame());

#ifdef BDE_BUILD_TARGET_EXC
            bool caught = false;
            try {
                mX.reserve(static_cast<bsl::size_t>(1) << 33);
            }
            catch (const bsl::length_error&) {
                caught = true;
            }
            ASSERT(caught);
            ASSERT(oam.isTotalSame());
            ASSERT(1000 == X.size());
#endif
        }
        ASSERT(0 == oa.numBlocksInUse());

        if (verbose) printf("\tstable addresses across chunks\n");
        {
            Obj mX(&oa);  const Obj& X = mX;

            bsl::vector<Handle>      handles(&sa);
            bsl::vector<const int *> addresses(&sa);
            for (int i = 0; i < 5000; ++i) {
                handles.push_back(mX.schedule(i % 300, i));
                addresses.push_back(&X.value(handles.back()));
            }
            ASSERT(1 < oa.numBlocksInUse());
            for (int i = 0; i < 5000; ++i) {
                ASSERTV(i, addresses[i] == &X.value(handles[i]));
                ASSERTV(i, i == X.value(handles[i]));
            }
        }
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 9: {
        // --------------------------------------------------------------------
        // MOVE AND SWAP
        //
        // Concerns:
        // 1. The move constructor transfers the timers, current tick, and
        //    allocator in constant time without allocating; handles of the
        //    original identify the same timers in the new wheel; the
        //    original is left empty, without memory, and usable.
        // 2. The extended move constructor with the same allocator behaves
        //    as (1); with a different allocator it move-inserts the values
        //    using the new allocator, keeping handles (including stale ones
        //    staying stale) and the order of timers within a tick, and is
        //    exception neutral.
        // 3. Move assignment does the same, destroys the previous timers of
        //    the target, and handles self-assignment.
        // 4. Member and free `swap` exchange timers and current ticks with
        //    handles following their timers; the free `swap` works for
        //    different allocators; self-swap has no effect.
        //
        // Plan:
        // 1. Build a source wheel with timers at several levels, a free
        //    list, and some same-tick timers; apply each operation and
        //    compare the expiry sequences and handle states.  (C-1..4)
        // 2. Run the different-allocator extended move in an exception
        //    test loop.  (C-2)
        //
        // Testing:
        //   TimerWheel(MovableRef<TimerWheel> original);
        //   TimerWheel(MovableRef<TimerWheel>, const allocator_type&);
        //   TimerWheel& operator=(MovableRef<TimerWheel> rhs);
        //   void swap(TimerWheel& other);
        //   void swap(TimerWheel& a, TimerWheel& b);
        //   void Proctor::release();
        //   void moveFromOther(TimerWheel *original);
        //   void stealFrom(TimerWheel *original);
        // --------------------------------------------------------------------

        if (verbose) printf("\nMOVE AND SWAP"
                            "\n=============\n");

        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator za("other",   veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        const int N = 50;

        // Expected sequence of values after advancing to `k_MAX_TICK` is
        // computed from a reference wheel built the same way.

        struct Build {
            static void run(Obj *w, bsl::vector<Handle> *handles)
            {
                for (int i = 0; i < N; ++i) {
                    const Tick e = 1000 + (static_cast<Tick>(1) << (i % 60))
                                 + (i % 3);
                    handles->push_back(w->schedule(e, i));
                }
                for (int i = 0; i < N; i += 5) {
                    w->cancel((*handles)[i]);
                }
            }
        };

        Obj ref(1000, &sa);

        bsl::vector<Handle> refHandles(&sa);
        Build::run(&ref, &refHandles);
        const bsl::vector<int> EXP = advanceTo(&ref, k_MAX_TICK, &sa);
        ASSERT(N - N / 5 == static_cast<int>(EXP.size()));

        if (verbose) printf("\tmove constructor\n");
        {
            Obj mX(1000, &oa);  const Obj& X = mX;

            bsl::vector<Handle> handles(&sa);
            Build::run(&mX, &handles);

            bslma::TestAllocatorMonitor oam(&oa);

            Obj mY(MoveUtil::move(mX));  const Obj& Y = mY;
            ASSERT(oam.isTotalSame());
            ASSERT(X.empty());
            ASSERT(1000 == X.currentTick());
            ASSERT(oam.isInUseSame());
            ASSERT(Y.get_allocator() == X.get_allocator());
            for (int i = 0; i < N; ++i) {
                ASSERTV(i, !X.isScheduled(handles[i]));
                ASSERTV(i, (0 != i % 5) == Y.isScheduled(handles[i]));
            }
            ASSERT(EXP == advanceTo(&mY, k_MAX_TICK, &sa));

            // The moved-from wheel is usable.

            mX.schedule(1001, 7);
            ASSERT(1 == advanceTo(&mX, 2000, &sa).size());
        }
        ASSERT(0 == oa.numBlocksInUse());

        if (verbose) printf("\textended move constructor\n");
        {
            Obj mX(1000, &oa);

            bsl::vector<Handle> handles(&sa);
            Build::run(&mX, &handles);

            bslma::TestAllocatorMonitor oam(&oa);

            Obj mY(MoveUtil::move(mX), &oa);  const Obj& Y = mY;
            ASSERT(oam.isTotalSame());
            ASSERT(mX.empty());
            for (int i = 0; i < N; ++i) {
                ASSERTV(i, (0 != i % 5) == Y.isScheduled(handles[i]));
            }
            ASSERT(EXP == advanceTo(&mY, k_MAX_TICK, &sa));
        }
        {
            bslma::TestAllocator xa("source", veryVeryVeryVerbose);

            Obj mX(1000, &xa);

            bsl::vector<Handle> handles(&sa);
            Build::run(&mX, &handles);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(za) {
                Obj mY(MoveUtil::move(mX), &za);  const Obj& Y = mY;
                ASSERT(&za == Y.get_allocator().mechanism());
                ASSERT(1000 == Y.currentTick());
                for (int i = 0; i < N; ++i) {
                    ASSERTV(i, (0 != i % 5) == Y.isScheduled(handles[i]));
                    if (i % 5) {
                        ASSERTV(i, i == Y.value(handles[i]));
                        ASSERTV(i, &Y.value(handles[i]) !=
                                                     &mX.value(handles[i]));
                    }
                }
                ASSERT(EXP == advanceTo(&mY, k_MAX_TICK, &sa));

            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            ASSERT(0 == za.numBlocksInUse());
        }

        if (verbose) printf("\tmove assignment\n");
        {
            Obj mX(1000, &oa);

            bsl::vector<Handle> handles(&sa);
            Build::run(&mX, &handles);

            Obj          mY(&oa);  const Obj& Y = mY;
            const Handle old = mY.schedule(5, 5);

            bslma::TestAllocatorMonitor oam(&oa);
            mY = MoveUtil::move(mX);
            ASSERT(oam.isTotalSame());
            ASSERT(1000 == Y.currentTick());
            ASSERT(EXP == advanceTo(&mY, k_MAX_TICK, &sa));
            (void)old;

            // self-assignment

            const Handle h = mY.schedule(k_MAX_TICK, 3);
            mY = MoveUtil::move(mY);
            ASSERT(Y.isScheduled(h));
            ASSERT(3 == Y.value(h));
        }
        {
            Obj mX(1000, &za);

            bsl::vector<Handle> handles(&sa);
            Build::run(&mX, &handles);

            Obj mY(&oa);  const Obj& Y = mY;
            mY.schedule(5, 5);

            mY = MoveUtil::move(mX);
            ASSERT(&oa == Y.get_allocator().mechanism());
            for (int i = 0; i < N; ++i) {
                ASSERTV(i, (0 != i % 5) == Y.isScheduled(handles[i]));
            }
            ASSERT(EXP == advanceTo(&mY, k_MAX_TICK, &sa));
        }
        ASSERT(0 == oa.numBlocksInUse());
        ASSERT(0 == za.numBlocksInUse());

        if (verbose) printf("\tswap\n");
        {
            Obj mX(1000, &oa);  const Obj& X = mX;

            bsl::vector<Handle> handles(&sa);
            Build::run(&mX, &handles);

            Obj          mY(7, &oa);  const Obj& Y = mY;
            const Handle h = mY.schedule(9, 9);

            bslma::TestAllocatorMonitor oam(&oa);
            mX.swap(mY);
            ASSERT(oam.isTotalSame());
            ASSERT(7 == X.currentTick());
            ASSERT(1000 == Y.currentTick());
            ASSERT(X.isScheduled(h));
            ASSERT(9 == X.value(h));

            swap(mX, mY);
            ASSERT(oam.isTotalSame());
            ASSERT(1000 == X.currentTick());
            ASSERT(Y.isScheduled(h));

            mX.swap(mX);
            swap(mY, mY);
            ASSERT(oam.isTotalSame());
            ASSERT(EXP == advanceTo(&mX, k_MAX_TICK, &sa));

            Obj          mZ(3, &za);  const Obj& Z = mZ;
            const Handle g = mZ.schedule(4, 4);
            swap(mY, mZ);
            ASSERT(&oa == Y.get_allocator().mechanism());
            ASSERT(&za == Z.get_allocator().mechanism());
            ASSERT(Y.isScheduled(g));
            ASSERT(Z.isScheduled(h));
            ASSERT(3 == Y.currentTick());
            ASSERT(7 == Z.currentTick());
        }
        ASSERT(0 == oa.numBlocksInUse());
        ASSERT(0 == za.numBlocksInUse());
      } break;
      case 8: {
        // --------------------------------------------------------------------
        // TICKS TO NEXT EXPIRY
        //
        // Concerns:
        // 1. `ticksToNextExpiry(max)` returns `max` for an empty wheel, the
        //    exact distance to the earliest expiry otherwise (0 if a timer
        //    is due), capped at `max`, whatever level the earliest timer is
        //    in, and whatever order the timers of its slot are in.
        //
        // Plan:
        // 1. For a table of (start, delays) rows, schedule the delays and
        //    compare against the minimum, for several caps.  (C-1)
        //
        // Testing:
        //   Tick ticksToNextExpiry(Tick maxTicks) const;
        // --------------------------------------------------------------------

        if (verbose) printf("\nTICKS TO NEXT EXPIRY"
                            "\n====================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        static const struct {
            int  d_line;
            Tick d_start;
            Tick d_delays[4];   // 0 terminates (except as first)
            int  d_num;
        } DATA[] = {
            { L_,          0, {    0                  }, 0 },
            { L_,          0, {    0                  }, 1 },
            { L_,          0, {    5                  }, 1 },
            { L_,        250, {   10                  }, 1 },
            { L_,          0, {  300,   290,   600    }, 3 },
            { L_,         17, { 70000, 65600, 65537   }, 3 },
            { L_, k_MAX_TICK - 70000, { 70000, 69999  }, 2 },
            { L_,          3, { 1ULL << 50, (1ULL << 50) - 1 }, 2 },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        const Tick CAPS[] = { 0, 1, 4, 5, 6, 100, 65536, 1ULL << 62,
                              k_MAX_TICK };
        const int  NUM_CAPS = sizeof CAPS / sizeof *CAPS;

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int  LINE  = DATA[ti].d_line;
            const Tick START = DATA[ti].d_start;

            Obj  mX(START, &oa);  const Obj& X = mX;
            Tick minDelay = k_MAX_TICK;
            for (int j = 0; j < DATA[ti].d_num; ++j) {
                mX.schedule(START + DATA[ti].d_delays[j], j);
                if (DATA[ti].d_delays[j] < minDelay) {
                    minDelay = DATA[ti].d_delays[j];
                }
            }
            for (int k = 0; k < NUM_CAPS; ++k) {
                const Tick CAP = CAPS[k];
                const Tick EXP = minDelay < CAP ? minDelay : CAP;
                ASSERTV(LINE, CAP, EXP == X.ticksToNextExpiry(CAP));
            }
        }
      } break;
      case 7: {
        // --------------------------------------------------------------------
        // BOUNDED ADVANCE AND THROWING OUTPUT
        //
        // Concerns:
        // 1. `advance(now, max, output)` hands back at most `max` values, in
        //    order; returns 0 (and sets the current tick to `now`) if all due
        //    timers were handed back, and non-zero otherwise, with the
        //    current tick at the expiry of the next timer due; a later call
        //    resumes; `max == 0` hands back nothing.
        // 2. The concatenation of bounded calls equals one unbounded call.
        // 3. If assigning to `output` throws, the values already handed back
        //    are gone, the rest (including the one being assigned) stay
        //    scheduled, the current tick is that timer's expiry, and nothing
        //    leaks.
        //
        // Plan:
        // 1. Schedule timers on several ticks (some same-tick) and drain them
        //    with each `max` in `[0, 6]`, checking return values, current
        //    tick, and order against an unbounded run.  (C-1,2)
        // 2. Drain with a throwing output iterator failing at each position,
        //    then finish with a normal iterator and compare.  (C-3)
        //
        // Testing:
        //   int advance(Tick now, size_type max, OUTPUT_ITERATOR output);
        //   CONCERN: `advance` gives the basic guarantee if `output` throws
        // --------------------------------------------------------------------

        if (verbose) printf("\nBOUNDED ADVANCE AND THROWING OUTPUT"
                            "\n===================================\n");

        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        const Tick EXPIRIES[] = { 10, 3, 10, 70000, 3, 300, 10, 70000, 1 };
        const int  N = sizeof EXPIRIES / sizeof *EXPIRIES;

        Obj ref(&sa);
        for (int i = 0; i < N; ++i) {
            ref.schedule(EXPIRIES[i], i);
        }
        const bsl::vector<int> EXP = advanceTo(&ref, 100000, &sa);
        ASSERT(N == static_cast<int>(EXP.size()));

        for (bsl::size_t max = 0; max <= 6; ++max) {
            Obj mX(&oa);  const Obj& X = mX;
            for (int i = 0; i < N; ++i) {
                mX.schedule(EXPIRIES[i], i);
            }
            bsl::vector<int> out(&sa);

            int calls = 0;
            if (0 == max) {
                ASSERT(0 != mX.advance(100000, 0, bsl::back_inserter(out)));
                ASSERT(out.empty());
                ASSERT(1 == X.currentTick());
                ASSERT(N == static_cast<int>(X.size()));
                continue;
            }
            for (;;) {
                const bsl::size_t before = out.size();
                const int         rc = mX.advance(100000,
                                          max,
                                          bsl::back_inserter(out));
                ++calls;
                ASSERTV(max, out.size() - before <= max);
                if (0 == rc) {
                    ASSERTV(max, 100000 == X.currentTick());
                    break;
                }
                ASSERTV(max, out.size() - before == max);
                ASSERTV(max, X.currentTick() <= 100000);
                ASSERTV(max, ref.currentTick() >= X.currentTick());
                ASSERTV(max, calls < 100);
                if (calls >= 100) {
                    break;
                }
            }
            ASSERTV(max, EXP == out);
            ASSERTV(max, X.empty());
        }

#ifdef BDE_BUILD_TARGET_EXC
        for (int failAt = 0; failAt < N; ++failAt) {
            Obj mX(&oa);  const Obj& X = mX;

            bsl::vector<Handle> handles(&sa);
            for (int i = 0; i < N; ++i) {
                handles.push_back(mX.schedule(EXPIRIES[i], i));
            }
            bsl::vector<int> out(&sa);

            int count  = 0;

            bool caught = false;
            try {
                mX.advance(100000, ThrowingOutputIter(&out, &count, failAt));
            }
            catch (const OutputError&) {
                caught = true;
            }
            ASSERTV(failAt, caught);
            ASSERTV(failAt, failAt == static_cast<int>(out.size()));
            ASSERTV(failAt, N - failAt == static_cast<int>(X.size()));
            ASSERTV(failAt, X.isScheduled(handles[EXP[failAt]]));
            ASSERTV(failAt, EXPIRIES[EXP[failAt]] == X.currentTick());

            mX.advance(100000, bsl::back_inserter(out));
            ASSERTV(failAt, EXP == out);
        }
        ASSERT(0 == oa.numBlocksInUse());
#endif
      } break;
      case 6: {
        // --------------------------------------------------------------------
        // ADVANCE: ORDER, CASCADING, AND JUMPS
        //
        // Concerns:
        // 1. A timer expires at exactly its tick, for delays at, just below,
        //    and just above every level boundary (`256^k`), from start ticks
        //    with various low bits, whether the clock advances one tick at a
        //    time around the expiry or jumps over it.
        // 2. Cascading moves timers between levels without allocating.
        // 3. Large jumps (up to the whole 64-bit range) skip idle ticks and
        //    expire everything due, in order.
        // 4. Ticks near `2^64 - 1` work, including an expiry of
        //    `2^64 - 1` and advancing to it.
        // 5. Timers with the same expiry come back in scheduling order,
        //    including after cascading and after rescheduling.
        // 6. An expiry before the current tick is treated as the current
        //    tick and fires on the next `advance` (even to the same tick).
        // 7. Advancing in many small steps or one jump gives the same
        //    sequence.
        //
        // Plan:
        // 1. For each level `k` and offsets -1, 0, +1 around `256^k`, and
        //    several start ticks, schedule a timer, advance to one tick
        //    before its expiry (checking it is still scheduled) and then to
        //    its expiry.  (C-1)
        // 2. Use a `TestAllocatorMonitor` around the advances.  (C-2)
        // 3. Schedule timers at every power of two and jump to the maximum
        //    tick.  (C-3,7)
        // 4. Start near the maximum tick.  (C-4)
        // 5. Schedule several timers per tick at different times (so they
        //    sit in different levels when scheduled) and check order.  (C-5)
        // 6. Schedule in the past.  (C-6)
        //
        // Testing:
        //   void cascade(int level, unsigned slot);
        //   bool nextSlot(int *level, unsigned *slot, Tick *tick) const;
        //   CONCERN: cascading at every level boundary, exact expiry
        //   CONCERN: large jumps and ticks near the 64-bit limit
        //   CONCERN: FIFO order within a tick, through cascades
        //   CONCERN: expiry before `currentTick()` fires on the next advance
        // --------------------------------------------------------------------

        if (verbose) printf("\nADVANCE: ORDER, CASCADING, AND JUMPS"
                            "\n====================================\n");

        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        if (verbose) printf("\tlevel boundaries\n");
        {
            const Tick STARTS[] = { 0, 1, 255, 256, 12345, 0xFFFFFF,
                                    0x123456789ABCDEFULL,
                                    k_MAX_TICK / 2 };
            const int  NUM_STARTS = sizeof STARTS / sizeof *STARTS;

            for (int si = 0; si < NUM_STARTS; ++si) {
                const Tick START = STARTS[si];
                for (int k = 0; k < 8; ++k) {
                    for (int off = -1; off <= 1; ++off) {
                        const Tick delay =
                             (static_cast<Tick>(1) << (8 * k)) + off;
                        if (0 == delay) {
                            continue;
                        }
                        if (START > k_MAX_TICK - delay) {
                            continue;
                        }
                        const Tick EXPIRY = START + delay;

                        for (int mode = 0; mode < 2; ++mode) {
                            Obj          mX(START, &oa);  const Obj& X = mX;
                            const Handle h = mX.schedule(EXPIRY, 42);
                            const Handle g = mX.schedule(EXPIRY + 1 == 0
                                                         ? EXPIRY
                                                         : EXPIRY + 1,
                                                         43);

                            bslma::TestAllocatorMonitor oam(&oa);

                            bsl::vector<int> out(&sa);
                            if (0 == mode) {
                                mX.advance(EXPIRY - 1,
                                           bsl::back_inserter(out));
                            }
                            else {
                                // step through the last 300 ticks
                                Tick t = EXPIRY - 1 > START + 300
                                       ? EXPIRY - 300
                                       : START;
                                mX.advance(t, bsl::back_inserter(out));
                                while (t < EXPIRY - 1) {
                                    ++t;
                                    mX.advance(t, bsl::back_inserter(out));
                                }
                            }
                            ASSERTV(START, k, off, mode, out.empty());
                            ASSERTV(START, k, off, mode, X.isScheduled(h));
                            ASSERTV(START, k, off, mode,
                                    1 == X.ticksToNextExpiry(1000));

                            mX.advance(EXPIRY, bsl::back_inserter(out));
                            ASSERTV(START, k, off, mode, 1 == out.size());
                            ASSERTV(START, k, off, mode,
                                    !out.empty() && 42 == out[0]);
                            ASSERTV(START, k, off, mode, !X.isScheduled(h));
                            ASSERTV(START, k, off, mode, X.isScheduled(g)
                                                 || EXPIRY == k_MAX_TICK);
                            ASSERTV(START, k, off, mode,
                                    oam.isTotalSame());
                        }
                    }
                }
            }
        }

        if (verbose) printf("\tjumps and order\n");
        {
            Obj mX(&oa);  const Obj& X = mX;

            bsl::vector<int> EXP(&sa);
            for (int i = 63; i >= 0; --i) {
                mX.schedule(static_cast<Tick>(1) << i, i);
            }
            mX.schedule(k_MAX_TICK, 64);
            for (int i = 0; i <= 64; ++i) {
                EXP.push_back(i);
            }
            ASSERT(EXP == advanceTo(&mX, k_MAX_TICK, &sa));
            ASSERT(X.empty());
            ASSERT(k_MAX_TICK == X.currentTick());

            // At the maximum tick, a new timer is due immediately.

            const Handle h = mX.schedule(0, 99);
            ASSERT(k_MAX_TICK == X.expiry(h));
            ASSERT(0 == X.ticksToNextExpiry(10));
            ASSERT(1 == advanceTo(&mX, k_MAX_TICK, &sa).size());
        }

        if (verbose) printf("\tnear the 64-bit limit\n");
        {
            const Tick START = k_MAX_TICK - 100000;

            Obj mX(START, &oa);  const Obj& X = mX;

            Obj mY(START, &oa);

            bsl::vector<int> EXP(&sa);

            Uint64 seed = 5;

            bsl::multimap<Tick, int> model(&sa);
            for (int i = 0; i < 500; ++i) {
                const Tick e = START + nextRandom(&seed) % 100001;
                mX.schedule(e, i);
                mY.schedule(e, i);
                model.insert(bsl::make_pair(e, i));
            }
            for (bsl::multimap<Tick, int>::const_iterator it = model.begin();
                 it != model.end();
                 ++it) {
                EXP.push_back(it->second);
            }

            bsl::vector<int> stepped(&sa);
            for (Tick t = START; t != k_MAX_TICK; t += 7) {
                if (t > k_MAX_TICK - 7) {
                    break;
                }
                mX.advance(t, bsl::back_inserter(stepped));
            }
            mX.advance(k_MAX_TICK, bsl::back_inserter(stepped));
            ASSERT(EXP == stepped);
            ASSERT(EXP == advanceTo(&mY, k_MAX_TICK, &sa));
            ASSERT(X.empty());
        }

        if (verbose) printf("\tFIFO within a tick\n");
        {
            // Timers for tick `E` are scheduled at different current ticks,
            // so that they are first placed in different levels; they must
            // come back in scheduling order.

            const Tick E = 0x1020304;

            Obj mX(&oa);

            bsl::vector<int> out(&sa);

            int id = 0;

            const Tick NOWS[] = { 0, 0x1000000, 0x1020000, 0x1020300,
                                  0x1020303 };
            for (int i = 0; i < 5; ++i) {
                mX.advance(NOWS[i], bsl::back_inserter(out));
                mX.schedule(E, id++);
                mX.schedule(E + 1, 100 + id);
                mX.schedule(E, id++);
            }

            // A reschedule counts as scheduling anew.

            const Handle h = mX.schedule(E, 50);
            mX.schedule(E, id++);
            ASSERT(0 == mX.reschedule(h, E));
            ASSERT(out.empty());
            mX.advance(E, bsl::back_inserter(out));
            ASSERT(id + 1 == static_cast<int>(out.size()));
            for (int i = 0; i < id; ++i) {
                ASSERTV(i, i == out[i]);
            }
            ASSERT(50 == out.back());
        }

        if (verbose) printf("\texpiry in the past\n");
        {
            Obj          mX(1000, &oa);  const Obj& X = mX;
            const Handle a = mX.schedule(1000, 1);
            const Handle b = mX.schedule(3, 2);
            const Handle c = mX.schedule(999, 3);
            ASSERT(1000 == X.expiry(b));
            ASSERT(1000 == X.expiry(c));
            ASSERT(0 == X.ticksToNextExpiry(5));

            bsl::vector<int> out = advanceTo(&mX, 1000, &sa);
            ASSERT(3 == out.size());
            ASSERT(1 == out[0] && 2 == out[1] && 3 == out[2]);
            ASSERT(!X.isScheduled(a) && !X.isScheduled(b)
                                     && !X.isScheduled(c));

            const Handle d = mX.schedule(0, 4);
            ASSERT(0 == mX.reschedule(d, 1));
            ASSERT(1000 == X.expiry(d));
            ASSERT(1 == advanceTo(&mX, 1000, &sa).size());
        }
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 5: {
        // --------------------------------------------------------------------
        // RESCHEDULE AND RANGES
        //
        // Concerns:
        // 1. `reschedule` moves a timer to its new expiry (earlier or later,
        //    across levels), keeps its handle and value (not copied), and
        //    returns non-zero for a stale handle.
        // 2. `bestTickInRange` returns the tick in the range with the most
        //    trailing zero bits.
        // 3. `rescheduleInRange` does nothing if the expiry is already in
        //    the range, and otherwise reschedules to `bestTickInRange`.
        // 4. Neither allocates.
        //
        // Plan:
        // 1. Reschedule timers between levels, and check expiry order.  (C-1)
        // 2. Table-driven test of `bestTickInRange`, cross-checked by brute
        //    force on small ranges.  (C-2)
        // 3. Call `rescheduleInRange` with ranges containing and not
        //    containing the expiry.  (C-3)
        // 4. Use a `TestAllocatorMonitor`.  (C-4)
        //
        // Testing:
        //   int reschedule(Handle handle, Tick newExpiry);
        //   int rescheduleInRange(Handle handle, Tick earliest, Tick latest);
        //   Tick bestTickInRange(Tick earliest, Tick latest);
        //   CONCERN: cancel/reschedule never allocate
        // --------------------------------------------------------------------

        if (verbose) printf("\nRESCHEDULE AND RANGES"
                            "\n=====================\n");

        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        if (verbose) printf("\tbestTickInRange\n");
        {
            static const struct {
                int  d_line;
                Tick d_earliest;
                Tick d_latest;
                Tick d_expected;
            } DATA[] = {
                { L_,     0,     0,     0 },
                { L_,     0,   100,     0 },
                { L_,     1,     1,     1 },
                { L_,     1,     2,     2 },
                { L_,     3,     3,     3 },
                { L_,     3,     7,     4 },
                { L_,     5,     7,     6 },
                { L_,   300,   511,   384 },
                { L_,   300,   512,   512 },
                { L_, 30000, 31000, 30720 },
                { L_, k_MAX_TICK, k_MAX_TICK, k_MAX_TICK },
                { L_, 1, k_MAX_TICK, 1ULL << 63 },
                { L_, (1ULL << 63) + 1, k_MAX_TICK, (3ULL << 62) },
            };
            const int NUM_DATA = sizeof DATA / sizeof *DATA;
            for (int ti = 0; ti < NUM_DATA; ++ti) {
                ASSERTV(DATA[ti].d_line,
                        DATA[ti].d_expected ==
                        Obj::bestTickInRange(DATA[ti].d_earliest,
                                             DATA[ti].d_latest));
            }

            for (Tick lo = 0; lo < 70; ++lo) {
                for (Tick hi = lo; hi < 70; ++hi) {
                    Tick best = lo;
                    for (Tick t = lo; t <= hi; ++t) {
                        // `0` has the most trailing zero bits of all.
                        const int tz = 0 == t ? 64
                                     : bdlb::BitUtil::numTrailingUnsetBits(t);
                        const int bz = 0 == best ? 64
                                  : bdlb::BitUtil::numTrailingUnsetBits(best);
                        if (tz > bz) {
                            best = t;
                        }
                    }
                    ASSERTV(lo, hi, best == Obj::bestTickInRange(lo, hi));
                }
            }
        }

        if (verbose) printf("\treschedule\n");
        {
            Obj          mX(10, &oa);  const Obj& X = mX;
            const Handle a = mX.schedule(100000, 1);
            const Handle b = mX.schedule(20, 2);
            const Handle c = mX.schedule(300, 3);
            const int   *address = &X.value(a);

            bslma::TestAllocatorMonitor oam(&oa);
            ASSERT(0 == mX.reschedule(a, 15));       // level 2 -> 0
            ASSERT(0 == mX.reschedule(b, 1ULL << 40));  // level 0 -> 4
            ASSERT(0 == mX.reschedule(c, 300));      // same expiry
            ASSERT(15 == X.expiry(a));
            ASSERT(address == &X.value(a));
            ASSERT(oam.isTotalSame());

            bsl::vector<int> out = advanceTo(&mX, 1ULL << 41, &sa);
            ASSERT(3 == out.size());
            ASSERT(1 == out[0] && 3 == out[1] && 2 == out[2]);
            ASSERT(0 != mX.reschedule(a, 5));
            ASSERT(0 != mX.reschedule(0, 5));
        }

        if (verbose) printf("\trescheduleInRange\n");
        {
            Obj mX(&oa);  const Obj& X = mX;

            const Handle h = mX.schedule(30500, 1);

            bslma::TestAllocatorMonitor oam(&oa);

            ASSERT(0 == mX.rescheduleInRange(h, 30000, 31000));
            ASSERT(30500 == X.expiry(h));
            ASSERT(0 == mX.rescheduleInRange(h, 30500, 30500));
            ASSERT(30500 == X.expiry(h));
            ASSERT(0 == mX.rescheduleInRange(h, 40000, 41000));
            ASSERT(40960 == X.expiry(h));
            ASSERT(0 == mX.rescheduleInRange(h, 0, 5));
            ASSERT(0 == X.expiry(h));
            ASSERT(oam.isTotalSame());

            ASSERT(0 == mX.cancel(h));
            ASSERT(0 != mX.rescheduleInRange(h, 0, 5));

        }
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 4: {
        // --------------------------------------------------------------------
        // CANCEL AND STALE HANDLES
        //
        // Concerns:
        // 1. `cancel(handle)` removes the timer, destroys its value once, and
        //    returns 0; it returns non-zero (with no effect) for a handle
        //    that was cancelled, expired, removed by `clear`, never issued,
        //    or is 0.
        // 2. `cancel(handle, &v)` moves the value out first.
        // 3. A node reused by a new timer gives a different handle, and the
        //    old handle stays stale.
        // 4. Cancelling the last timer of a slot clears the occupancy, so
        //    `advance` does not visit it (observable via
        //    `ticksToNextExpiry`).
        // 5. `cancel` never allocates.
        //
        // Plan:
        // 1. Schedule `CountedValue`s and cancel in various orders, checking
        //    counts, return values, and handle states.  (C-1..3,5)
        // 2. Cancel the only timer of a slot and check
        //    `ticksToNextExpiry`.  (C-4)
        //
        // Testing:
        //   int cancel(Handle handle);
        //   int cancel(Handle handle, VALUE *removedValue);
        //   void clearSlotBit(unsigned slotIndex);
        //   void releaseNode(Node *node);
        //   void removeNode(Node *node);
        //   Node *findNode(Handle handle) const;
        //   CONCERN: stale handles (cancelled, expired, reused node) detected
        //   CONCERN: every value is destroyed exactly once
        // --------------------------------------------------------------------

        if (verbose) printf("\nCANCEL AND STALE HANDLES"
                            "\n========================\n");

        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        {
            typedef bdlc::TimerWheel<CountedValue> CObj;
            CObj mX(&oa);  const CObj& X = mX;

            ASSERT(0 != mX.cancel(0));
            ASSERT(0 != mX.cancel(12345));

            const Handle a = mX.schedule(10,     CountedValue(1));
            const Handle b = mX.schedule(10,     CountedValue(2));
            const Handle c = mX.schedule(100000, CountedValue(3));
            ASSERT(3 == CountedValue::numLive());
            ASSERT(0 != a && 0 != b && 0 != c);
            ASSERT(a != b && b != c && a != c);

            bslma::TestAllocatorMonitor oam(&oa);
            ASSERT(0 == mX.cancel(b));
            ASSERT(2 == CountedValue::numLive());
            ASSERT(0 != mX.cancel(b));
            ASSERT(!X.isScheduled(b));
            ASSERT(2 == X.size());

            CountedValue removed(0);
            ASSERT(0 == mX.cancel(c, &removed));
            ASSERT(3 == removed.id());
            ASSERT(2 == CountedValue::numLive());  // `removed` and `a`
            ASSERT(0 != mX.cancel(c, &removed));
            ASSERT(10 == X.ticksToNextExpiry(1000000));
            ASSERT(oam.isTotalSame());

            // Reuse of a node: new handle differs, old stays stale.

            const Handle d = mX.schedule(20, CountedValue(4));
            ASSERT(d != b && d != c);
            ASSERT(!X.isScheduled(b) && !X.isScheduled(c));
            ASSERT(X.isScheduled(d));

            // Expiry makes handles stale.

            bsl::vector<CountedValue> out(&sa);
            mX.advance(10, bsl::back_inserter(out));
            ASSERT(1 == out.size() && 1 == out[0].id());
            ASSERT(!X.isScheduled(a));
            ASSERT(0 != mX.cancel(a));
            ASSERT(10 == X.ticksToNextExpiry(1000));

            // Cancel the only timer of a slot: the wheel is then empty for
            // `advance`.

            ASSERT(0 == mX.cancel(d));
            ASSERT(1000 == X.ticksToNextExpiry(1000));
            ASSERT(X.empty());

            // Many generations of one node.

            Handle last = 0;
            for (int i = 0; i < 1000; ++i) {
                const Handle h = mX.schedule(50, CountedValue(i));
                ASSERTV(i, h != last);
                ASSERTV(i, !X.isScheduled(last));
                ASSERTV(i, 0 == mX.cancel(h));
                last = h;
            }
            ASSERT(1 + 1 == CountedValue::numLive());  // `removed`, `out[0]`
            mX.schedule(60, CountedValue(9));
            mX.schedule(1ULL << 50, CountedValue(9));
        }
        ASSERT(0 == CountedValue::numLive());
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 3: {
        // --------------------------------------------------------------------
        // BASIC ACCESSORS
        //
        // Concerns:
        // 1. `currentTick`, `empty`, `size`, `expiry`, `value` (both),
        //    `isScheduled`, and `get_allocator` report the state, and are
        //    `const` (except the modifiable `value`).
        // 2. The constructor taking a start tick sets the current tick and
        //    allocates nothing.
        // 3. `value(handle)` gives modifiable access to the value.
        // 4. The wheel declares the `bslma::UsesBslmaAllocator` trait.
        //
        // Plan:
        // 1. Create wheels with several start ticks and allocators, schedule
        //    timers, and check each accessor through a `const` reference.
        //    (C-1..3)
        // 2. Check the trait with `BSLMF_ASSERT` (at file scope).  (C-4)
        //
        // Testing:
        //   TimerWheel(Tick startTick, const allocator_type& allocator = {});
        //   VALUE& value(Handle handle);
        //   Tick currentTick() const;
        //   bool empty() const;
        //   Tick expiry(Handle handle) const;
        //   allocator_type get_allocator() const;
        //   bool isScheduled(Handle handle) const;
        //   size_type size() const;
        //   const VALUE& value(Handle handle) const;
        //   CONCERN: `TimerWheel` declares `bslma::UsesBslmaAllocator`
        // --------------------------------------------------------------------

        if (verbose) printf("\nBASIC ACCESSORS"
                            "\n===============\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        const Tick STARTS[] = { 0, 1, 1000, k_MAX_TICK - 5, k_MAX_TICK };
        for (int i = 0; i < 5; ++i) {
            const Tick START = STARTS[i];
            {
                bslma::TestAllocatorMonitor oam(&oa);

                Obj mX(START, &oa);  const Obj& X = mX;
                ASSERTV(i, oam.isTotalSame());
                ASSERTV(i, START == X.currentTick());
                ASSERTV(i, X.empty());
                ASSERTV(i, 0 == X.size());
                ASSERTV(i, &oa == X.get_allocator().mechanism());

                const Handle h = mX.schedule(START + 3 < START ? START
                                                               : START + 3,
                                             17);
                ASSERTV(i, !X.empty());
                ASSERTV(i, 1 == X.size());
                ASSERTV(i, X.isScheduled(h));
                ASSERTV(i, 17 == X.value(h));
                ASSERTV(i, (START + 3 < START ? START : START + 3) ==
                                                              X.expiry(h));
                mX.value(h) = 18;
                ASSERTV(i, 18 == X.value(h));
                ASSERTV(i, START == X.currentTick());
            }
            {
                Obj mX(START);  const Obj& X = mX;
                ASSERTV(i, &defaultAllocator ==
                                              X.get_allocator().mechanism());
            }
        }
        ASSERT(0 == oa.numBlocksInUse());
        ASSERT(0 == defaultAllocator.numBlocksTotal());
      } break;
      case 2: {
        // --------------------------------------------------------------------
        // PRIMARY MANIPULATORS
        //
        // Concerns:
        // 1. The default constructor and the allocator constructor create an
        //    empty wheel at tick 0 that uses the right allocator and
        //    allocates nothing.
        // 2. `schedule` allocates the slot heads on first use and node
        //    chunks as needed, all from the object allocator, and returns
        //    distinct non-zero handles.
        // 3. `advance` hands back exactly the due values, in order, and
        //    moves the current tick.
        // 4. The destructor destroys every value once and releases all
        //    memory.
        //
        // Plan:
        // 1. Create wheels both ways with default-allocator guards, schedule
        //    `CountedValue`s at various ticks, advance in steps, and check
        //    output, allocation counts, and live counts.  (C-1..4)
        //
        // Testing:
        //   TimerWheel();
        //   TimerWheel(const allocator_type& allocator);
        //   ~TimerWheel();
        //   size_type advance(Tick now, OUTPUT_ITERATOR output);
        //   Handle schedule(Tick expiry, const VALUE& value);
        //   Proctor::Proctor(TimerWheel *wheel);
        //   Proctor::~Proctor();
        //   Handle makeHandle(const Node *node);
        //   Node *acquireNode();
        //   int advanceImp(Tick, size_type, OUTPUT_ITERATOR&, size_type *);
        //   Handle claimNode(Node *node, Tick expiry);
        //   void destroyAll();
        //   void insertNode(Node *node);
        //   void resetToEmpty();
        // --------------------------------------------------------------------

        if (verbose) printf("\nPRIMARY MANIPULATORS"
                            "\n====================\n");

        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator da("default", veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        typedef bdlc::TimerWheel<CountedValue> CObj;

        for (int cfg = 0; cfg < 2; ++cfg) {
            bslma::DefaultAllocatorGuard dag(&da);

            bslma::TestAllocator& xa = cfg ? oa : da;

            bslma::TestAllocator& ya = cfg ? da : oa;  // must stay unused

            const bsls::Types::Int64 yBlocks = ya.numBlocksTotal();

            CObj *p = cfg ? new (sa) CObj(&oa) : new (sa) CObj();
            CObj& mX = *p;  const CObj& X = mX;

            ASSERTV(cfg, &xa == X.get_allocator().mechanism());
            ASSERTV(cfg, 0 == X.currentTick());
            ASSERTV(cfg, X.empty());
            ASSERTV(cfg, 0 == xa.numBlocksInUse());

            bsl::vector<CountedValue> out(&sa);
            ASSERTV(cfg, 0 == mX.advance(1000, bsl::back_inserter(out)));
            ASSERTV(cfg, 1000 == X.currentTick());
            ASSERTV(cfg, 0 == xa.numBlocksInUse());

            bsl::vector<Handle> handles(&sa);
            const int           N = 100;
            for (int i = 0; i < N; ++i) {
                const Handle h = mX.schedule(1000 + (i * 37) % 600,
                                             CountedValue(i));
                ASSERTV(cfg, i, 0 != h);
                for (bsl::size_t j = 0; j < handles.size(); ++j) {
                    ASSERTV(cfg, i, j, h != handles[j]);
                }
                handles.push_back(h);
            }
            ASSERTV(cfg, N == CountedValue::numLive());
            ASSERTV(cfg, N == static_cast<int>(X.size()));
            ASSERTV(cfg, 0 < xa.numBlocksInUse());
            ASSERTV(cfg, yBlocks == ya.numBlocksTotal());

            for (Tick now = 1000; now < 1600; now += 50) {
                out.clear();
                const bsl::size_t n = mX.advance(now,
                                                 bsl::back_inserter(out));
                ASSERTV(cfg, now, n == out.size());
                ASSERTV(cfg, now, now == X.currentTick());
                for (bsl::size_t j = 0; j < out.size(); ++j) {
                    const Tick e = 1000 + (out[j].id() * 37) % 600;
                    ASSERTV(cfg, now, j, e <= now);
                    ASSERTV(cfg, now, j, now < 50 + e || 1000 == now);
                    if (j) {
                        const Tick e0 = 1000 + (out[j - 1].id() * 37) % 600;
                        ASSERTV(cfg, now, j, e0 <= e);
                    }
                    ASSERTV(cfg, now, j, !X.isScheduled(
                                                     handles[out[j].id()]));
                }
            }
            out.clear();
            ASSERTV(cfg, 0 < X.size());  // the destructor destroys the rest

            sa.deleteObject(p);
            ASSERTV(cfg, 0 == CountedValue::numLive());
            ASSERTV(cfg, 0 == xa.numBlocksInUse());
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
        // 1. Schedule, cancel, reschedule, and advance a few timers.  (C-1)
        //
        // Testing:
        //   BREATHING TEST
        // --------------------------------------------------------------------

        if (verbose) printf("\nBREATHING TEST"
                            "\n==============\n");

        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        {
            Obj          mX(&oa);  const Obj& X = mX;
            const Handle a = mX.schedule(5, 1);
            const Handle b = mX.schedule(300, 2);
            const Handle c = mX.schedule(70000, 3);
            ASSERT(3 == X.size());
            ASSERT(0 == mX.cancel(b));
            ASSERT(0 == mX.reschedule(c, 6));
            bsl::vector<int> out = advanceTo(&mX, 10, &sa);
            ASSERT(2 == out.size());
            ASSERT(1 == out[0] && 3 == out[1]);
            ASSERT(!X.isScheduled(a));
            ASSERT(X.empty());
            ASSERT(10 == X.currentTick());
        }
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case -1: {
        // --------------------------------------------------------------------
        // PERFORMANCE TEST
        //
        // Concerns:
        // 1. Measure the wheel against `bsl::multimap` (iterator handles)
        //    and `bsl::priority_queue` (lazy cancellation) on the timeout
        //    workload it is built for, and on a workload where every timer
        //    fires.  Build with `-O2` (`bench.sh`), never in safe mode.
        //
        // Plan:
        // 1. Run the timeout workload (also with `rescheduleInRange`, 1000
        //    ticks of slack) and the fire-all workload for 10K, 100K, and 1M
        //    timers (an optional second argument limits `n`).  (C-1)
        //
        // Testing:
        //   PERFORMANCE TEST: comparison with `multimap` and `priority_queue`
        // --------------------------------------------------------------------

        if (verbose) printf("\nPERFORMANCE TEST"
                            "\n================\n");

        // The default allocator is used deliberately here.

        bslma::Default::setDefaultAllocatorRaw(
                                    &bslma::NewDeleteAllocator::singleton());

        const int maxN = argc > 2 ? atoi(argv[2]) : 1000000;

        printf("Timeouts (30000-tick timeout, ~10 activities per period)\n");
        for (int n = 10000; n <= maxN; n *= 10) {
            benchTimeouts<WheelAdapter>("TimerWheel", n);
            benchTimeouts<WheelAdapter>("TimerWheel (in range)", n, true);
            benchTimeouts<HeapAdapter>("priority_queue (lazy)", n);
            benchTimeouts<MapAdapter>("multimap", n);
        }
        printf("Fire-all (delays uniform in [1, 1024])\n");
        for (int n = 10000; n <= maxN; n *= 10) {
            benchFireAll<WheelAdapter>("TimerWheel", n, 1024);
            benchFireAll<HeapAdapter>("priority_queue (lazy)",
                                              n,
                                              1024);
            benchFireAll<MapAdapter>("multimap", n, 1024);
        }
        printf("Fire-all (delays uniform in [1, 2^20])\n");
        for (int n = 10000; n <= maxN; n *= 10) {
            benchFireAll<WheelAdapter>("TimerWheel", n, 1 << 20);
            benchFireAll<HeapAdapter>("priority_queue (lazy)",
                                              n,
                                              1 << 20);
            benchFireAll<MapAdapter>("multimap", n, 1 << 20);
        }

        bslma::Default::setDefaultAllocatorRaw(&defaultAllocator);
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
