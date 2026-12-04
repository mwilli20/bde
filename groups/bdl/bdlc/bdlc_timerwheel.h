// bdlc_timerwheel.h                                                  -*-C++-*-
#ifndef INCLUDED_BDLC_TIMERWHEEL
#define INCLUDED_BDLC_TIMERWHEEL

#include <bsls_ident.h>
BSLS_IDENT("$Id: $")

//@PURPOSE: Provide a hierarchical timer wheel holding values by expiry tick.
//
//@CLASSES:
//   bdlc::TimerWheel: single-threaded container of timers keyed by tick
//   bdlc::TimerWheelTimeAdapter: `TimerWheel` keyed by `bsls::TimeInterval`
//
//@SEE_ALSO: bdlcc_timequeue, bdlmt_eventscheduler
//
//@DESCRIPTION: This component defines a class template, `bdlc::TimerWheel`,
// that implements a *hierarchical timing wheel* (G. Varghese and T. Lauck,
// "Hashed and Hierarchical Timing Wheels", SOSP 1987): a container of
// *timers*, each of which is an object of the (template parameter) type
// `VALUE` paired with an integer *expiry tick*.  Scheduling, cancelling, and
// rescheduling a timer take constant time, and advancing the clock of the
// wheel hands back the values of the timers that have expired, in order of
// expiry.  Time is measured in *ticks* (`bsls::Types::Uint64`), whose length
// is chosen by the client: the wheel never reads a clock, and its current
// tick changes only when the client calls `advance`.
//
// Each timer is identified by a `Handle`, returned when it is scheduled, by
// which it can later be cancelled, rescheduled, or inspected.  A handle stays
// valid until its timer expires (is handed back by `advance`), is cancelled,
// or is removed by `clear`; after that, every operation taking the handle
// reports that the timer is not scheduled (a *stale* handle is detected, not
// undefined behavior).  The value 0 is never a valid handle, so clients can
// use it to mean "no timer".
//
// A `bdlc::TimerWheel` is an allocator-aware *mechanism*: it is movable and
// swappable but not copyable, and it has no equality operators, because the
// handles of its timers identify them only within one wheel.
//
// The companion class template `bdlc::TimerWheelTimeAdapter` adapts a
// `bdlc::TimerWheel` to `bsls::TimeInterval` times (see {Time Intervals}).
//
// The intended use is an event loop that already owns a thread and a clock,
// and keeps many timers of which most are cancelled or rescheduled before
// they fire: connection and session timeouts, retransmission timers, idle
// detection, and lease expiry.  See {Performance} for when to prefer a heap.
//
///Levels, Slots, and Cascading
///----------------------------
// The wheel has 8 *levels* of 256 *slots*.  A slot of level `k` covers
// `256^k` consecutive ticks, so level 0 has one slot per tick, and the 8
// levels together cover the whole range of `bsls::Types::Uint64` (there is no
// overflow list).  Each slot holds a doubly linked list of timers, and each
// level has a bitmap of its non-empty slots, so that `advance` skips idle
// ticks in a few machine instructions instead of visiting them one by one.
//
// A timer is placed in the level of the highest group of 8 bits in which its
// expiry tick differs from the current tick of the wheel, and, within that
// level, in the slot given by those 8 bits.  When the current tick reaches
// the first tick covered by a slot of a level above 0, the timers in that
// slot are *cascaded*: each is placed again, by its exact expiry tick, into a
// lower level.  Every timer therefore expires at exactly its tick, and a
// timer is moved at most 7 times in its life (in practice, a timer due
// within 256 ticks is never moved, and one due within 65536 ticks is moved
// at most once).
//
///Expiry Order
///------------
// `advance(now, output)` hands back the values of all timers whose expiry
// tick is at most `now`, in increasing order of expiry tick and, among
// timers with the same expiry tick, in the order in which they were
// scheduled (a call to `reschedule` or `rescheduleInRange` that changes the
// expiry of a timer counts as scheduling it again).  A timer scheduled with
// an expiry tick before `currentTick()` is treated as if it had been
// scheduled for `currentTick()` (and `expiry` reports `currentTick()` for
// it): it expires on the next call to `advance`.
//
// `advance` also has a bounded form, `advance(now, maxTimers, output)`, that
// hands back at most `maxTimers` values; if it stops early, `currentTick()`
// is the expiry tick of the next timer due, and a later call resumes where
// it stopped.  Note that the bound applies to expired timers only: the
// cascading of a slot, which moves timers without handing them back, is
// never split.
//
///Choosing a Tick in a Range
///--------------------------
// A timeout often tolerates some slack ("between 30 and 31 seconds from
// now").  `rescheduleInRange(handle, earliest, latest)` does nothing if the
// timer is already due in `[earliest, latest]`, which makes "push back the
// timeout on every message" nearly free, and otherwise reschedules it to
// `bestTickInRange(earliest, latest)`, the tick in the range with the most
// trailing zero bits, which needs the fewest cascades.  This idea is taken
// from the Ratas timer wheel by J. Snellman (2016); no code was copied from
// it.
//
///Time Intervals
///--------------
// `bdlc::TimerWheelTimeAdapter` adapts a `bdlc::TimerWheel` to times
// expressed as `bsls::TimeInterval` objects.  It is created with a tick
// *resolution* (the length of a tick, from 1 nanosecond to about 292
// years) and an *origin* (the time of tick 0, which is also its initial
// current time): tick `t` stands for the time `origin + t * resolution`.
//
// The time of a timer is rounded *up* to a tick (`toTickCeil`), and the
// time passed to `advance` is rounded *down* (`toTickFloor`), so a timer is
// never handed back before its requested time: it is handed back by the
// first call to `advance` whose time is at or after its requested time
// rounded up to a tick boundary (`expiryTime(handle)`), which is less than
// one resolution after the requested time.  Times before the origin, a
// non-positive resolution, an `advance` to an earlier time, and times whose
// tick does not fit in `bsls::Types::Uint64` are precondition violations
// (checked with `BSLS_ASSERT`), not rounded or saturated.  Conversions use
// 128-bit intermediate values, so they are exact over the whole range of
// `bsls::TimeInterval`.
//
// The adapter forwards scheduling, rescheduling, cancelling, and advancing
// in time terms; the other operations taking a handle (`value`,
// `rescheduleInRange`, `isScheduled`, ...) are reached through `wheel()`.
//
///Requirements on `VALUE`
///-----------------------
// The (template parameter) type `VALUE` must be destructible.  `schedule`
// requires that `VALUE` be copy-insertable (or move-insertable, for the
// overload taking a `bslmf::MovableRef`), `emplaceSchedule` requires that it
// be emplace-constructible from the given arguments, and `advance` and
// `cancel(handle, removedValue)` require that it be move-assignable to the
// destination.  Move-only types are supported.  No comparison, hashing, or
// default construction is needed.  If `VALUE` is allocator-aware, each value
// is constructed using the allocator of the wheel.
//
///Exception Safety
///----------------
// Unless stated otherwise in the function-level documentation, the methods
// of `bdlc::TimerWheel` provide the strong exception-safety guarantee (see
// {`bsldoc_glossary`|Exception Safety}).  In particular, `schedule` and
// `emplaceSchedule` leave the wheel unchanged if allocating storage or
// constructing the value throws.  `cancel`, `reschedule`, and
// `rescheduleInRange` never throw (provided the destructor of `VALUE` does
// not throw), and cascading never allocates.  `advance` provides the basic
// guarantee: if assigning a value to `output` throws, the values already
// handed back are gone, the timer whose value was being assigned and all
// later ones remain scheduled, and `currentTick()` is the expiry tick of
// that timer.
//
///Handle, Pointer, and Reference Invalidation
///-------------------------------------------
// A handle is invalidated only when its timer expires, is cancelled, or is
// removed by `clear` or by the destruction of the wheel.  Timers are stored
// in nodes that never move in memory, so a reference obtained from
// `value(handle)` stays valid for as long as the handle does: in particular,
// scheduling other timers, `reserve`, and cascading do not invalidate it.
// Moving or swapping a wheel transfers its timers, and their handles stay
// valid for the wheel that now holds them.
//
///Memory Use
///----------
// The 2048 slot heads (32 KB on 64-bit platforms) are allocated when the
// first timer is scheduled (or by `reserve`).  Each timer then takes one
// node of 32 bytes plus the size of `VALUE` (rounded up for alignment, on
// 64-bit platforms).  Nodes are allocated in chunks that double in size, so
// the storage for nodes is at most about twice what the largest number of
// timers ever held at once requires.  Storage is reused, never released,
// until the wheel is destroyed.
//
///Thread Safety
///-------------
// `bdlc::TimerWheel` is *const* *thread-safe*: distinct objects may be used
// concurrently from different threads, and a single object may be accessed
// concurrently through `const` methods, but not modified while it is being
// accessed by another thread.  See `bdlcc_timequeue` and
// `bdlmt_eventscheduler` for thread-safe schedulers.
//
///Comparison with Other Timer Facilities
///--------------------------------------
// `bdlcc::TimeQueue` and `bdlmt::EventScheduler` are thread-safe, keyed by
// `bsls::TimeInterval`, and take time logarithmic in the number of timers to
// add or reschedule one (`EventScheduler` also owns a dispatcher thread).
// `bdlc::TimerWheel` is a single-threaded building block: it takes integer
// ticks, takes no lock, owns no thread, and calls no callbacks (to schedule
// callbacks, use `bsl::function<void()>` as `VALUE` and call the values that
// `advance` hands back).  A `bsl::priority_queue` (binary heap) has no
// cancellation, so cancelling and rescheduling must be done lazily, by
// leaving stale entries in the heap until they reach the top.
//
///Performance
///-----------
// The test driver's case -1 compares `bdlc::TimerWheel<int>` with a
// `bsl::multimap<Uint64, int>` (cancelling by iterator) and with a
// `bsl::priority_queue` using lazy cancellation (a generation number per
// timer; a reschedule pushes a new entry), built with `-O2` on an ARM64
// (Qualcomm) machine under WSL2.  In the first workload, `n` connections
// each have a timeout of 30000 ticks, every connection is active about ten
// times per timeout period (each activity reschedules its timer, and 1% of
// them cancel it and schedule a new one), and the clock advances one tick
// at a time, so that fewer than 0.1% of the timers ever fire.  Times are in
// nanoseconds per activity, including the per-tick `advance` (the range of
// two runs), and memory is the peak number of bytes allocated per
// connection:
// ```
//  n          TimerWheel      priority_queue    multimap
//  10,000     10-11  (77 B)   62-69  (319 B)    453-506   (49 B)
//  100,000    10-11  (61 B)   60-64  (256 B)    555-559   (49 B)
//  1,000,000  60-65  (50 B)   60-70  (407 B)    1059-1154 (49 B)
// ```
// The wheel is about 6x faster than the heap up to about a hundred thousand
// timers.  At a million timers, every structure is limited by cache misses
// and the wheel is about as fast as the heap, but the heap then holds about
// ten stale entries per live timer and uses about 8x the memory.  Using
// `rescheduleInRange` with 1000 ticks of slack instead of `reschedule` was
// slightly slower in this workload (14.5, 14.5, and 64 ns), because the
// activity of a connection rarely falls within the slack of its previous
// deadline.
//
// When every timer fires instead (`n` timers with delays uniform in
// `[1, 1024]`, advancing one tick at a time; best of three runs), the
// wheel took 18, 19, and 150 ns per timer for 10,000, 100,000, and
// 1,000,000 timers, against 68, 90, and 125 ns for the heap and 332, 450,
// and 690 ns for the `multimap`.  With delays spread over `[1, 2^20]`
// (most timers cascade once or twice), the wheel took 367, 101, and 244 ns,
// against 292, 122, and 167 ns for the heap.
//
// Use a `bdlc::TimerWheel` when there are many timers, most of which are
// cancelled or rescheduled before they fire (the case it is built for), or
// when the memory a lazily cancelled heap holds for stale entries matters.
// Prefer a `bsl::priority_queue` when timers almost always fire and are
// sparse in time, or very numerous; prefer `bdlcc::TimeQueue` or
// `bdlmt::EventScheduler` when several threads share the timers.  Note
// that the cascading of a slot is done in one call to `advance`: in a
// prototype of the first workload with a million timers, the slowest 0.1%
// of the one-tick `advance` calls took up to about 50 microseconds.
//
///Usage
///-----
// In this section we show intended use of this component.
//
///Example 1: Timing Out Idle Connections
/// - - - - - - - - - - - - - - - - - - -
// Suppose an event loop keeps a number of connections open, and wants to
// close a connection that has been idle for 30 seconds.  Each message on a
// connection pushes its deadline back.  We count time in milliseconds.
//
// First, we create a wheel whose values are connection ids, and a table of
// the handle of the timer of each connection:
// ```
// typedef bdlc::TimerWheel<int> Wheel;
//
// const Wheel::Tick k_TIMEOUT = 30000;  // 30 s, in 1 ms ticks
//
// Wheel                      wheel;
// bsl::vector<Wheel::Handle> timerOf(3);
// ```
// Then, three connections open at time 0 and each gets a timer:
// ```
// for (int id = 0; id < 3; ++id) {
//     timerOf[id] = wheel.schedule(k_TIMEOUT, id);
// }
// assert(3 == wheel.size());
// ```
// Next, a message arrives on connection 1 at time 20000 ms and on connection
// 2 at time 25000 ms; each reschedules the timer of its connection:
// ```
// bsl::vector<int> idle;
// wheel.advance(20000, bsl::back_inserter(idle));
// assert(idle.empty());
//
// int rc = wheel.reschedule(timerOf[1], 20000 + k_TIMEOUT);
// assert(0 == rc);
//
// wheel.advance(25000, bsl::back_inserter(idle));
// rc = wheel.reschedule(timerOf[2], 25000 + k_TIMEOUT);
// assert(0 == rc);
// ```
// Then, when the event loop next wakes up, it can ask how long it may sleep
// before a timer is due, capped at one second:
// ```
// assert(5000 == wheel.ticksToNextExpiry(1000000));
// assert(1000 == wheel.ticksToNextExpiry(1000));
// ```
// Now, at time 30000 ms, connection 0 has been idle for 30 seconds and its
// timer expires:
// ```
// bsl::size_t numExpired = wheel.advance(30000,
//                                        bsl::back_inserter(idle));
// assert(1 == numExpired);
// assert(1 == idle.size());
// assert(0 == idle[0]);
// assert(!wheel.isScheduled(timerOf[0]));
// ```
// Finally, connection 2 closes cleanly, so its timer is cancelled; a stale
// handle is detected rather than misused:
// ```
// rc = wheel.cancel(timerOf[2]);
// assert(0 == rc);
// rc = wheel.cancel(timerOf[2]);
// assert(0 != rc);
// rc = wheel.cancel(timerOf[0]);  // already expired
// assert(0 != rc);
// assert(1 == wheel.size());
// ```
//
///Example 2: A Simple Callback Scheduler
/// - - - - - - - - - - - - - - - - - - -
// A wheel of `bsl::function<void()>` objects is a simple single-threaded
// callback scheduler.  The wheel never calls the functions itself: the
// client calls those that `advance` hands back.
//
// First, we define a function object that records that it was called:
// ```
// struct Record {
//     bsl::vector<int> *d_log_p;  // where to record (held, not owned)
//     int               d_id;     // what to record
//
//     void operator()() const
//     {
//         d_log_p->push_back(d_id);
//     }
// };
// ```
// Then, we schedule three callbacks, two of them due at the same tick, by
// constructing each `bsl::function` in place:
// ```
// typedef bdlc::TimerWheel<bsl::function<void()> > Scheduler;
//
// bsl::vector<int> log;
// Scheduler        scheduler;
//
// const Record first  = { &log, 1 };
// const Record second = { &log, 2 };
// const Record third  = { &log, 3 };
//
// scheduler.emplaceSchedule(10, first);
// scheduler.emplaceSchedule( 5, second);
// scheduler.emplaceSchedule(10, third);
// ```
// Finally, we advance to tick 10 and call the callbacks that are due, which
// come back by expiry tick, and in scheduling order within a tick:
// ```
// bsl::vector<bsl::function<void()> > due;
// scheduler.advance(10, bsl::back_inserter(due));
// for (bsl::size_t i = 0; i < due.size(); ++i) {
//     due[i]();
// }
// assert(3 == log.size());
// assert(2 == log[0]);
// assert(1 == log[1]);
// assert(3 == log[2]);
// ```
//
///Example 3: Timeouts Measured in `bsls::TimeInterval`
/// - - - - - - - - - - - - - - - - - - - - - - - - - -
// Suppose the event loop of Example 1 reads its clock as a
// `bsls::TimeInterval` and wants 10 ms timer resolution.
//
// First, we create a wheel whose tick 0 is the current time:
// ```
// typedef bdlc::TimerWheelTimeAdapter<int> TimeWheel;
//
// const bsls::TimeInterval k_RESOLUTION(0, 10 * 1000 * 1000);  // 10 ms
// const bsls::TimeInterval start(1000, 0);                      // now
//
// TimeWheel timeWheel(k_RESOLUTION, start);
// ```
// Then, we schedule a timer for 1.005 seconds from now; its expiry is
// rounded up to the next 10 ms tick:
// ```
// const bsls::TimeInterval due = start + bsls::TimeInterval(1, 5000000);
// const TimeWheel::Handle  h   = timeWheel.schedule(due, 7);
// assert(bsls::TimeInterval(1001, 10000000) == timeWheel.expiryTime(h));
//
// const bsls::TimeInterval maxDelay(5, 0);
// assert(bsls::TimeInterval(1, 10000000) ==
//                                    timeWheel.timeToNextExpiry(maxDelay));
// ```
// Next, advancing to 1.009 seconds from now hands back nothing, as that
// time is rounded down to a tick:
// ```
// bsl::vector<int> fired;
// timeWheel.advance(bsls::TimeInterval(1001, 9000000),
//                   bsl::back_inserter(fired));
// assert(fired.empty());
// assert(bsls::TimeInterval(0, 1000000) ==
//                                    timeWheel.timeToNextExpiry(maxDelay));
// ```
// Finally, advancing to the expiry time hands back the timer:
// ```
// timeWheel.advance(bsls::TimeInterval(1001, 10000000),
//                   bsl::back_inserter(fired));
// assert(1 == fired.size());
// assert(7 == fired[0]);
// ```

#include <bdlscm_version.h>

#include <bdlb_bitutil.h>

#include <bslma_allocatorutil.h>
#include <bslma_bslallocator.h>
#include <bslma_constructionutil.h>
#include <bslma_destructionutil.h>
#include <bslma_usesbslmaallocator.h>

#include <bslmf_movableref.h>
#include <bslmf_nestedtraitdeclaration.h>
#include <bslmf_util.h>    // 'forward(V)'

#include <bsls_assert.h>
#include <bsls_compilerfeatures.h>
#include <bsls_keyword.h>
#include <bsls_objectbuffer.h>
#include <bsls_timeinterval.h>
#include <bsls_types.h>
#include <bsls_util.h>     // 'forward<T>(V)'

#include <bslstl_stdexceptutil.h>

#include <bsl_cstddef.h>

#if BSLS_COMPILERFEATURES_SIMULATE_CPP11_FEATURES
// clang-format off
// Include version that can be compiled with C++03
// Generated on Fri Dec 04 11:15:49 2026
// Command line: sim_cpp11_features bdlc_timerwheel.h

# define COMPILING_BDLC_TIMERWHEEL_H
# include <bdlc_timerwheel_cpp03.h>
# undef COMPILING_BDLC_TIMERWHEEL_H

// clang-format on
#else

namespace BloombergLP {
namespace bdlc {

// FORWARD DECLARATIONS
template <class VALUE>
class TimerWheel;

template <class VALUE>
void swap(TimerWheel<VALUE>& a, TimerWheel<VALUE>& b);

template <class VALUE>
class TimerWheelTimeAdapter;

template <class VALUE>
void swap(TimerWheelTimeAdapter<VALUE>& a, TimerWheelTimeAdapter<VALUE>& b);

                             // ================
                             // class TimerWheel
                             // ================

/// This class template implements a single-threaded hierarchical timing
/// wheel holding timers, each an object of the (template parameter) type
/// `VALUE` with an expiry tick, identified by handles.  Scheduling,
/// cancelling, and rescheduling a timer take constant time, and `advance`
/// hands back the values of expired timers in order of expiry.  See
/// {Levels, Slots, and Cascading} and {Requirements on `VALUE`}.
template <class VALUE>
class TimerWheel {

  public:
    // PUBLIC TYPES
    typedef VALUE               value_type;
    typedef bsls::Types::Uint64 Tick;            // a point in time
    typedef bsls::Types::Uint64 Handle;          // identifies a timer
    typedef bsl::size_t         size_type;
    typedef bsl::allocator<>    allocator_type;

  private:
    // PRIVATE TYPES
    typedef bslmf::MovableRefUtil MoveUtil;
    typedef bsls::Types::Uint64   Uint64;
    typedef unsigned int          Uint32;

    /// This component-private `struct` holds the links of a node in a
    /// circular doubly linked list; a slot head is a `Link` that is not a
    /// `Node`.
    struct Link {
        // PUBLIC DATA
        Link *d_next_p;  // next link in the list
        Link *d_prev_p;  // previous link in the list
    };

    /// This component-private `struct` holds one timer, or, if it is not in
    /// use, the generation that its next timer will be issued with.
    struct Node : Link {
        // PUBLIC DATA
        Tick                      d_expiry;      // expiry tick (if in use)

        Uint32                    d_generation;  // odd if in use, even if
                                                 // free

        Uint32                    d_index;       // index of this node

        bsls::ObjectBuffer<VALUE> d_value;       // the value (if in use)
    };

    /// This component-private class is a proctor that, unless released,
    /// destroys all timers of a wheel and releases its memory on
    /// destruction.
    class Proctor {

        // DATA
        TimerWheel *d_wheel_p;  // proctored wheel (held, not owned), or 0

      private:
        // NOT IMPLEMENTED
        Proctor(const Proctor&);
        Proctor& operator=(const Proctor&);

      public:
        // CREATORS

        /// Create a proctor for the specified `wheel`.
        explicit Proctor(TimerWheel *wheel);

        /// Destroy this proctor, calling `destroyAll` on the proctored
        /// wheel unless `release` was called.
        ~Proctor();

        // MANIPULATORS

        /// Release the proctored wheel from management by this proctor.
        void release();
    };

    enum {
        k_BITS_PER_LEVEL   = 8,                         // bits of a tick
                                                        // per level

        k_SLOTS_PER_LEVEL  = 1 << k_BITS_PER_LEVEL,     // slots per level

        k_NUM_LEVELS       = 64 / k_BITS_PER_LEVEL,     // levels to cover
                                                        // `Uint64`

        k_NUM_SLOTS        = k_NUM_LEVELS * k_SLOTS_PER_LEVEL,

        k_WORDS_PER_LEVEL  = k_SLOTS_PER_LEVEL / 64,    // bitmap words per
                                                        // level

        k_FIRST_CHUNK_BITS = 4,                         // first chunk has
                                                        // 16 nodes

        k_MAX_CHUNKS       = 32 - k_FIRST_CHUNK_BITS    // chunks to hold
                                                        // `2^32 - 16` nodes
    };

    // DATA
    Link            *d_heads_p;     // array of `k_NUM_SLOTS` slot heads
                                    // (owned), or 0 if not yet allocated

    Uint64           d_occupied[k_NUM_LEVELS][k_WORDS_PER_LEVEL];
                                    // bitmap of the non-empty slots of
                                    // each level

    unsigned         d_levelMask;   // bit `k` is set if level `k` has a
                                    // non-empty slot

    Node            *d_chunks[k_MAX_CHUNKS];
                                    // node chunks (owned); chunk `i` has
                                    // `16 << i` nodes

    int              d_numChunks;   // number of allocated chunks

    Uint32           d_capacity;    // number of nodes in all chunks

    Uint32           d_numUsed;     // number of nodes ever handed out
                                    // (nodes `[0, d_numUsed)`)

    Node            *d_freeList_p;  // singly linked (by `d_next_p`) list
                                    // of free nodes below `d_numUsed`

    Tick             d_currentTick; // current tick

    size_type        d_size;        // number of scheduled timers

    allocator_type   d_allocator;   // allocator used to supply memory
                                    // (held, not owned)

    // FRIENDS
    friend class Proctor;

    // PRIVATE CLASS METHODS

    /// Return the handle of the timer held in the specified `node`.
    static Handle makeHandle(const Node *node);

    // PRIVATE MANIPULATORS

    /// Return the address of a node that is ready to receive a new timer,
    /// allocating the slot heads and a new chunk of nodes if needed.  The
    /// returned node is not yet claimed: until `claimNode` is called on
    /// it, the state of this wheel (other than its capacity) is unchanged.
    /// Throw `bsl::length_error` if `2^32 - 16` nodes are in use.
    Node *acquireNode();

    /// Hand back each timer that is due at or before the specified `now`,
    /// up to the specified `maxTimers` of them, to the specified `output`,
    /// and load the number of timers handed back into the specified
    /// `numExpired`.  Return 0 if every due timer was handed back (in which
    /// case `currentTick()` is `now`), and a non-zero value otherwise.  The
    /// behavior is undefined unless `currentTick() <= now`.
    template <class OUTPUT_ITERATOR>
    int advanceImp(Tick              now,
                   size_type         maxTimers,
                   OUTPUT_ITERATOR&  output,
                   size_type        *numExpired);

    /// Move each timer in the slot at the specified `level` and `slot`
    /// into the slot given by its expiry and the current tick.  The
    /// behavior is undefined unless `0 < level`, that slot is the first
    /// non-empty slot of the lowest non-empty level, and the current tick
    /// is the first tick covered by that slot.
    void cascade(int level, unsigned slot);

    /// Mark as in use the specified `node`, returned by the latest call to
    /// `acquireNode`, which must hold a constructed value; schedule it with
    /// the specified `expiry` (or `currentTick()` if `expiry` is earlier);
    /// and return its handle.
    Handle claimNode(Node *node, Tick expiry);

    /// Mark as empty the slot having the specified `slotIndex` (counting
    /// over all levels).
    void clearSlotBit(unsigned slotIndex);

    /// Destroy every timer of this wheel and release all memory, leaving
    /// it empty, with no memory, and with its current tick unchanged.
    void destroyAll();

    /// Insert the specified `node` at the end of the slot given by its
    /// expiry and the current tick.  The behavior is undefined unless the
    /// slot heads are allocated and `currentTick() <= node->d_expiry`.
    void insertNode(Node *node);

    /// Take ownership of the timers of the specified `original` wheel,
    /// which uses a different allocator, by move-inserting each value into
    /// a node of this wheel having the same index and generation, so that
    /// the handles of `original` are valid for this wheel.  The behavior
    /// is undefined unless this wheel is empty and has no memory.  If an
    /// exception is thrown, this wheel may hold some of the timers.
    void moveFromOther(TimerWheel *original);

    /// Destroy the value of the specified `node`, which must have been
    /// removed from its slot, and return the node to the free list.
    void releaseNode(Node *node);

    /// Remove the specified `node` from its slot.
    void removeNode(Node *node);

    /// Leave this wheel empty and without memory (without destroying any
    /// value or releasing any memory), with its current tick unchanged.
    void resetToEmpty();

    /// Take the state of the specified `original` wheel, leaving `original`
    /// empty and without memory.  The behavior is undefined unless this
    /// wheel is empty and has no memory.
    void stealFrom(TimerWheel *original);

    // PRIVATE ACCESSORS

    /// Return the address of the node of the timer identified by the
    /// specified `handle`, or 0 if `handle` does not identify a scheduled
    /// timer of this wheel.
    Node *findNode(Handle handle) const;

    /// Load into the specified `level` and `slot` the first non-empty slot
    /// of the lowest non-empty level, and into the specified `tick` the
    /// first tick that slot covers.  Return `true` on success, and `false`
    /// (with no effect) if this wheel is empty.
    bool nextSlot(int *level, unsigned *slot, Tick *tick) const;

    /// Return the address of the node having the specified `index`.  The
    /// behavior is undefined unless `index < d_capacity`.
    Node *nodeAt(Uint32 index) const;

  private:
    // NOT IMPLEMENTED
    TimerWheel(const TimerWheel&) BSLS_KEYWORD_DELETED;
    TimerWheel& operator=(const TimerWheel&) BSLS_KEYWORD_DELETED;

  public:
    // TRAITS
    BSLMF_NESTED_TRAIT_DECLARATION(TimerWheel, bslma::UsesBslmaAllocator);

    // CLASS METHODS

    /// Return the tick in the range `[earliest, latest]` having the most
    /// trailing zero bits (the one that needs the fewest cascades).  The
    /// behavior is undefined unless `earliest <= latest`.
    static Tick bestTickInRange(Tick earliest, Tick latest);

    // CREATORS

    /// Create an empty timer wheel whose current tick is 0.  Optionally
    /// specify an `allocator` (e.g., the address of a `bslma::Allocator`
    /// object) to supply memory; otherwise, the default allocator is used.
    /// No memory is allocated.
    TimerWheel();
    explicit TimerWheel(const allocator_type& allocator);

    /// Create an empty timer wheel whose current tick is the specified
    /// `startTick`.  Optionally specify an `allocator` (e.g., the address
    /// of a `bslma::Allocator` object) to supply memory; otherwise, the
    /// default allocator is used.  No memory is allocated.
    explicit TimerWheel(Tick                  startTick,
                        const allocator_type& allocator = allocator_type());

    /// Create a timer wheel holding the timers, having the current tick,
    /// and using the allocator of the specified `original` wheel.  The
    /// timers are transferred (in constant time) with their handles, which
    /// identify them in the new wheel, `original` is left empty and
    /// without memory (with its current tick unchanged), and no exceptions
    /// are thrown.
    TimerWheel(bslmf::MovableRef<TimerWheel> original) BSLS_KEYWORD_NOEXCEPT;

    /// Create a timer wheel holding the timers and having the current tick
    /// of the specified `original` wheel, using the specified `allocator`
    /// (e.g., the address of a `bslma::Allocator` object) to supply
    /// memory.  The handles of the timers of `original` identify the same
    /// timers in the new wheel.  If `allocator == original.get_allocator()`,
    /// the timers are transferred in constant time, `original` is left
    /// empty and without memory, and no exceptions are thrown; otherwise,
    /// each value is move-inserted into the new wheel, and `original` is
    /// left in a valid but unspecified state.  This method requires that
    /// `VALUE` be move-insertable.
    TimerWheel(bslmf::MovableRef<TimerWheel> original,
               const allocator_type&         allocator);

    /// Destroy this object and the value of each of its timers.
    ~TimerWheel();

    // MANIPULATORS

    /// Make this wheel hold the timers and have the current tick of the
    /// specified `rhs` wheel, and return a reference providing modifiable
    /// access to this object.  The timers previously held by this wheel are
    /// destroyed, and the handles of the timers of `rhs` identify the same
    /// timers in this wheel.  If `get_allocator() == rhs.get_allocator()`,
    /// the timers are transferred in constant time, `rhs` is left empty
    /// and without memory, and no exceptions are thrown; otherwise, each
    /// value is move-inserted into this wheel, and `rhs` is left in a valid
    /// but unspecified state.  This method requires that `VALUE` be
    /// move-insertable.
    TimerWheel& operator=(bslmf::MovableRef<TimerWheel> rhs);

    /// Set the current tick of this wheel to the specified `now`, and
    /// assign, to successive positions of the specified `output` iterator,
    /// the value of each timer whose expiry tick is at most `now` (moving
    /// the value, and then removing the timer), in increasing order of
    /// expiry tick and in scheduling order within a tick (see {Expiry
    /// Order}).  Return the number of timers that expired.  The behavior
    /// is undefined unless `currentTick() <= now`, and unless assigning to
    /// `output` leaves this wheel unchanged.  If assigning to `output`
    /// throws, this method provides the basic guarantee (see {Exception
    /// Safety}).  Note that the time taken is constant per expired or
    /// cascaded timer plus, for each non-empty slot visited, a small cost
    /// independent of the number of idle ticks skipped.
    template <class OUTPUT_ITERATOR>
    size_type advance(Tick now, OUTPUT_ITERATOR output);

    /// As `advance(now, output)`, but stop before handing back more than
    /// the specified `maxTimers` values.  Return 0 if every timer due at or
    /// before the specified `now` was handed back to the specified
    /// `output` (in which case `currentTick()` is `now`), and a non-zero
    /// value otherwise (in which case `currentTick()` is the expiry tick of
    /// the next timer due, and a later call to `advance`, with the same or
    /// a later tick, resumes where this call stopped).  The behavior is
    /// undefined unless `currentTick() <= now`, and unless assigning to
    /// `output` leaves this wheel unchanged.  If assigning to `output`
    /// throws, this method provides the basic guarantee (see {Exception
    /// Safety}).
    template <class OUTPUT_ITERATOR>
    int advance(Tick now, size_type maxTimers, OUTPUT_ITERATOR output);

    /// Cancel the timer identified by the specified `handle`, destroying
    /// its value.  Return 0 on success, and a non-zero value (with no
    /// effect) if `handle` does not identify a scheduled timer of this
    /// wheel.
    int cancel(Handle handle);

    /// Cancel the timer identified by the specified `handle`, first moving
    /// its value into the specified `removedValue`.  Return 0 on success,
    /// and a non-zero value (with no effect) if `handle` does not identify
    /// a scheduled timer of this wheel.  If the move assignment throws,
    /// the timer remains scheduled.  This method requires that `VALUE` be
    /// move-assignable.
    int cancel(Handle handle, VALUE *removedValue);

    /// Cancel every timer of this wheel, destroying their values; every
    /// handle of this wheel becomes stale.  The current tick is unchanged,
    /// and memory is kept for reuse.
    void clear();

#if !BSLS_COMPILERFEATURES_SIMULATE_CPP11_FEATURES
    /// Schedule a new timer expiring at the specified `expiry` tick (or at
    /// `currentTick()`, if `expiry` is earlier), whose value is constructed
    /// in place by forwarding the allocator of this wheel (if `VALUE` is
    /// allocator-aware) and the specified (variable number of) `arguments`
    /// to the corresponding constructor of `VALUE`, and return its handle.
    /// This method requires that `VALUE` be emplace-constructible from
    /// `arguments`.  Note that `arguments` may refer to the value of a
    /// timer of this wheel.
    template <class... ARGS>
    Handle emplaceSchedule(Tick expiry, ARGS&&... arguments);
#endif

    /// Reschedule the timer identified by the specified `handle` to expire
    /// at the specified `newExpiry` tick (or at `currentTick()`, if
    /// `newExpiry` is earlier), as if it were scheduled anew (see {Expiry
    /// Order}).  Return 0 on success, and a non-zero value (with no
    /// effect) if `handle` does not identify a scheduled timer of this
    /// wheel.  The handle stays valid, and the value is neither copied nor
    /// moved.
    int reschedule(Handle handle, Tick newExpiry);

    /// If the timer identified by the specified `handle` expires at a tick
    /// in the range `[earliest, latest]` (both specified), leave it
    /// unchanged; otherwise reschedule it to expire at
    /// `bestTickInRange(earliest, latest)` (see {Choosing a Tick in a
    /// Range}).  Return 0 on success, and a non-zero value (with no
    /// effect) if `handle` does not identify a scheduled timer of this
    /// wheel.  The behavior is undefined unless `earliest <= latest`.
    int rescheduleInRange(Handle handle, Tick earliest, Tick latest);

    /// Allocate memory, if needed, so that this wheel can hold at least
    /// the specified `numTimers` timers, and schedule timers until it does,
    /// without allocating.  Throw `bsl::length_error` if
    /// `numTimers > 2^32 - 16`.
    void reserve(size_type numTimers);

    /// Schedule a new timer expiring at the specified `expiry` tick (or at
    /// `currentTick()`, if `expiry` is earlier), whose value is a copy of
    /// the specified `value`, and return its handle.  This method requires
    /// that `VALUE` be copy-insertable.  Note that `value` may refer to the
    /// value of a timer of this wheel.
    Handle schedule(Tick expiry, const VALUE& value);

    /// Schedule a new timer expiring at the specified `expiry` tick (or at
    /// `currentTick()`, if `expiry` is earlier), whose value is
    /// move-inserted from the specified `value`, and return its handle.
    /// `value` is left in a valid but unspecified state.  This method
    /// requires that `VALUE` be move-insertable.
    Handle schedule(Tick expiry, bslmf::MovableRef<VALUE> value);

    /// Efficiently exchange the timers and current tick of this wheel with
    /// those of the specified `other` wheel.  Handles move with their
    /// timers.  This method provides the no-throw exception-safety
    /// guarantee.  The behavior is undefined unless
    /// `get_allocator() == other.get_allocator()`.
    void swap(TimerWheel& other);

    /// Return a reference providing modifiable access to the value of the
    /// timer identified by the specified `handle`.  The behavior is
    /// undefined unless `isScheduled(handle)`.
    VALUE& value(Handle handle);

    // ACCESSORS

    /// Return the current tick of this wheel.
    Tick currentTick() const;

    /// Return `true` if this wheel holds no timers, and `false` otherwise.
    bool empty() const;

    /// Return the expiry tick of the timer identified by the specified
    /// `handle`.  The behavior is undefined unless `isScheduled(handle)`.
    Tick expiry(Handle handle) const;

    /// Return the allocator used by this wheel to supply memory.
    allocator_type get_allocator() const;

    /// Return `true` if the specified `handle` identifies a scheduled timer
    /// of this wheel, and `false` otherwise (in particular, if the timer
    /// has expired or been cancelled).  Note that a handle of a timer
    /// whose node has since been reused 2^31 times could identify a
    /// different timer.
    bool isScheduled(Handle handle) const;

    /// Return the number of timers held by this wheel.
    size_type size() const;

    /// Return the number of ticks from the current tick to the earliest
    /// expiry tick of the timers of this wheel (0 if a timer is due), or
    /// the specified `maxTicks` if that number is larger or the wheel is
    /// empty.  The time taken is constant, plus, if the earliest timer is
    /// not in level 0 and its slot begins less than `maxTicks` ticks from
    /// now, linear in the number of timers in that slot.
    Tick ticksToNextExpiry(Tick maxTicks) const;

    /// Return a reference providing non-modifiable access to the value of
    /// the timer identified by the specified `handle`.  The behavior is
    /// undefined unless `isScheduled(handle)`.
    const VALUE& value(Handle handle) const;
};

                        // ==========================
                        // struct TimerWheel_TimeUtil
                        // ==========================

/// This component-private utility `struct` converts between durations
/// (`bsls::TimeInterval` objects) and numbers of ticks of a given
/// resolution, using 128-bit intermediate values so that the whole range
/// of `bsls::TimeInterval` can be converted without overflow.
struct TimerWheel_TimeUtil {

    // CLASS METHODS

    /// Load into the specified `result` the number of ticks of the
    /// specified `resolution` (in nanoseconds) in the specified
    /// `duration`, rounded up if the specified `roundUp` is `true`, and
    /// down otherwise.  Return 0 on success, and a non-zero value (with no
    /// effect) if the result is not representable as `bsls::Types::Uint64`.
    /// The behavior is undefined unless `TimeInterval() <= duration` and
    /// `0 < resolution`.
    static int durationToTicks(bsls::Types::Uint64       *result,
                               const bsls::TimeInterval&  duration,
                               bsls::Types::Int64         resolution,
                               bool                       roundUp);

    /// Load into the specified `result` the duration of the specified
    /// `ticks` ticks of the specified `resolution` (in nanoseconds).
    /// Return 0 on success, and a non-zero value (with no effect) if the
    /// result is not representable as a `bsls::TimeInterval`.  The
    /// behavior is undefined unless `0 < resolution`.
    static int ticksToDuration(bsls::TimeInterval  *result,
                               bsls::Types::Uint64  ticks,
                               bsls::Types::Int64   resolution);
};

                         // ===========================
                         // class TimerWheelTimeAdapter
                         // ===========================

/// This class template adapts a `TimerWheel<VALUE>` to times expressed as
/// `bsls::TimeInterval` objects: tick `t` of the wheel stands for the time
/// `origin() + t * resolution()`.  An expiry time is rounded *up* to a tick,
/// and the time passed to `advance` is rounded *down*, so that no timer is
/// handed back before its requested time.  See {Time Intervals}.
template <class VALUE>
class TimerWheelTimeAdapter {

  public:
    // PUBLIC TYPES
    typedef TimerWheel<VALUE>                    Wheel;
    typedef typename Wheel::value_type           value_type;
    typedef typename Wheel::Tick                 Tick;
    typedef typename Wheel::Handle               Handle;
    typedef typename Wheel::size_type            size_type;
    typedef typename Wheel::allocator_type       allocator_type;

  private:
    // PRIVATE TYPES
    typedef bslmf::MovableRefUtil MoveUtil;

    // DATA
    Wheel              d_wheel;       // the timers, by tick
    bsls::Types::Int64 d_resolution;  // length of a tick, in nanoseconds
    bsls::TimeInterval d_origin;      // time of tick 0
    bsls::TimeInterval d_now;         // latest time passed to `advance`
                                      // (initially `d_origin`)

  private:
    // NOT IMPLEMENTED
    TimerWheelTimeAdapter(const TimerWheelTimeAdapter&)
                                                         BSLS_KEYWORD_DELETED;
    TimerWheelTimeAdapter& operator=(const TimerWheelTimeAdapter&)
                                                         BSLS_KEYWORD_DELETED;

  public:
    // TRAITS
    BSLMF_NESTED_TRAIT_DECLARATION(TimerWheelTimeAdapter,
                                   bslma::UsesBslmaAllocator);

    // CREATORS

    /// Create an empty timer wheel whose ticks have the specified
    /// `resolution`, and whose tick 0, and current time, is the optionally
    /// specified `origin` (the time `TimeInterval()` if `origin` is not
    /// specified).  Optionally specify an `allocator` (e.g., the address of
    /// a `bslma::Allocator` object) to supply memory; otherwise, the
    /// default allocator is used.  No memory is allocated.  The behavior is
    /// undefined unless `TimeInterval() < resolution` and
    /// `resolution.totalNanoseconds()` is representable as
    /// `bsls::Types::Int64` (a resolution of at most about 292 years).
    explicit TimerWheelTimeAdapter(
                       const bsls::TimeInterval& resolution,
                       const allocator_type&     allocator = allocator_type());
    TimerWheelTimeAdapter(
                       const bsls::TimeInterval& resolution,
                       const bsls::TimeInterval& origin,
                       const allocator_type&     allocator = allocator_type());

    /// Create a timer wheel holding the timers, and having the resolution,
    /// origin, current time, and allocator, of the specified `original`
    /// wheel, as for the move constructor of `TimerWheel`.  `original` is
    /// left empty, with its resolution, origin, and current time unchanged.
    TimerWheelTimeAdapter(bslmf::MovableRef<TimerWheelTimeAdapter> original)
                                                         BSLS_KEYWORD_NOEXCEPT;

    /// Create a timer wheel holding the timers, and having the resolution,
    /// origin, and current time, of the specified `original` wheel, using
    /// the specified `allocator` (e.g., the address of a `bslma::Allocator`
    /// object) to supply memory, as for the extended move constructor of
    /// `TimerWheel`.  This method requires that `VALUE` be move-insertable.
    TimerWheelTimeAdapter(
                        bslmf::MovableRef<TimerWheelTimeAdapter> original,
                        const allocator_type&                    allocator);

    // MANIPULATORS

    /// Make this wheel hold the timers, and have the resolution, origin,
    /// and current time, of the specified `rhs` wheel, as for the move
    /// assignment operator of `TimerWheel`, and return a reference
    /// providing modifiable access to this object.  This method requires
    /// that `VALUE` be move-insertable.
    TimerWheelTimeAdapter& operator=(
                                 bslmf::MovableRef<TimerWheelTimeAdapter> rhs);

    /// Set the current time of this wheel to the specified `now`, and
    /// assign, to successive positions of the specified `output` iterator,
    /// the value of each timer whose expiry tick is at most `now` rounded
    /// down to a tick, as `TimerWheel::advance(tick, output)` does.  Return
    /// the number of timers that expired.  The behavior is undefined unless
    /// `currentTime() <= now`, `toTickFloor(now)` is representable, and
    /// `wheel().currentTick() <= toTickFloor(now)`.
    template <class OUTPUT_ITERATOR>
    size_type advance(const bsls::TimeInterval& now, OUTPUT_ITERATOR output);

    /// As `advance(now, output)`, but stop before handing back more than
    /// the specified `maxTimers` values, as
    /// `TimerWheel::advance(tick, maxTimers, output)` does.  Return 0 if
    /// every due timer was handed back to the specified `output`, and a
    /// non-zero value otherwise.  The current time is set to the specified
    /// `now` in either case.  The behavior is undefined unless
    /// `currentTime() <= now`, `toTickFloor(now)` is representable, and
    /// `wheel().currentTick() <= toTickFloor(now)`.
    template <class OUTPUT_ITERATOR>
    int advance(const bsls::TimeInterval& now,
                size_type                 maxTimers,
                OUTPUT_ITERATOR           output);

    /// Cancel the timer identified by the specified `handle`, destroying
    /// its value.  Return 0 on success, and a non-zero value (with no
    /// effect) if `handle` does not identify a scheduled timer of this
    /// wheel.
    int cancel(Handle handle);

#if !BSLS_COMPILERFEATURES_SIMULATE_CPP11_FEATURES
    /// Schedule a new timer expiring at the specified `time` rounded up to
    /// a tick, whose value is constructed in place from the specified
    /// (variable number of) `arguments` as by
    /// `TimerWheel::emplaceSchedule`, and return its handle.  The behavior
    /// is undefined unless `origin() <= time` and `toTickCeil(time)` is
    /// representable.
    template <class... ARGS>
    Handle emplaceSchedule(const bsls::TimeInterval& time,
                           ARGS&&...                 arguments);
#endif

    /// Reschedule the timer identified by the specified `handle` to expire
    /// at the specified `time` rounded up to a tick, as
    /// `TimerWheel::reschedule` does.  Return 0 on success, and a non-zero
    /// value (with no effect) if `handle` does not identify a scheduled
    /// timer of this wheel.  The behavior is undefined unless
    /// `origin() <= time` and `toTickCeil(time)` is representable.
    int reschedule(Handle handle, const bsls::TimeInterval& time);

    /// Schedule a new timer expiring at the specified `time` rounded up to
    /// a tick, whose value is a copy of the specified `value`, and return
    /// its handle.  The behavior is undefined unless `origin() <= time` and
    /// `toTickCeil(time)` is representable.  This method requires that
    /// `VALUE` be copy-insertable.
    Handle schedule(const bsls::TimeInterval& time, const VALUE& value);

    /// Schedule a new timer expiring at the specified `time` rounded up to
    /// a tick, whose value is move-inserted from the specified `value`, and
    /// return its handle.  The behavior is undefined unless
    /// `origin() <= time` and `toTickCeil(time)` is representable.  This
    /// method requires that `VALUE` be move-insertable.
    Handle schedule(const bsls::TimeInterval&  time,
                    bslmf::MovableRef<VALUE>   value);

    /// Exchange the timers, resolution, origin, and current time of this
    /// wheel with those of the specified `other` wheel.  This method
    /// provides the no-throw exception-safety guarantee.  The behavior is
    /// undefined unless `get_allocator() == other.get_allocator()`.
    void swap(TimerWheelTimeAdapter& other);

    /// Return a reference providing modifiable access to the underlying
    /// tick-based wheel, for the operations taking a handle (`value`,
    /// `rescheduleInRange`, `cancel` with an output value, ...).  The
    /// behavior is undefined if the underlying wheel is advanced past
    /// `toTickFloor(currentTime())`.
    Wheel& wheel();

    // ACCESSORS

    /// Return the latest time passed to `advance`, or the origin if
    /// `advance` has not been called.
    bsls::TimeInterval currentTime() const;

    /// Return the time of the expiry tick of the timer identified by the
    /// specified `handle` (its requested time rounded up to a tick).  The
    /// behavior is undefined unless `wheel().isScheduled(handle)`.
    bsls::TimeInterval expiryTime(Handle handle) const;

    /// Return the allocator used by this wheel to supply memory.
    allocator_type get_allocator() const;

    /// Return the time of tick 0 of this wheel.
    bsls::TimeInterval origin() const;

    /// Return the length of a tick of this wheel.
    bsls::TimeInterval resolution() const;

    /// Return the time from `currentTime()` until the time of the earliest
    /// expiry tick of the timers of this wheel (zero if that time is not
    /// after `currentTime()`), or the specified `maxDelay` if that time is
    /// later than `currentTime() + maxDelay` or the wheel is empty.  The
    /// behavior is undefined unless `TimeInterval() <= maxDelay` and
    /// `currentTime() + maxDelay - origin()` is representable as a
    /// `bsls::TimeInterval`.
    bsls::TimeInterval timeToNextExpiry(
                                    const bsls::TimeInterval& maxDelay) const;

    /// Return the tick of the specified `time`, rounded up (the expiry
    /// tick of a timer requested for `time`).  The behavior is undefined
    /// unless `origin() <= time`, `time - origin()` is representable as a
    /// `bsls::TimeInterval`, and the result is representable as `Tick`.
    Tick toTickCeil(const bsls::TimeInterval& time) const;

    /// Return the tick of the specified `time`, rounded down (the tick
    /// that `advance(time, ...)` advances to).  The behavior is undefined
    /// unless `origin() <= time`, `time - origin()` is representable as a
    /// `bsls::TimeInterval`, and the result is representable as `Tick`.
    Tick toTickFloor(const bsls::TimeInterval& time) const;

    /// Return the time of the specified `tick`.  The behavior is undefined
    /// unless that time is representable as a `bsls::TimeInterval`.
    bsls::TimeInterval toTime(Tick tick) const;

    /// Return a reference providing non-modifiable access to the underlying
    /// tick-based wheel.
    const Wheel& wheel() const;
};

// FREE FUNCTIONS

/// Exchange the timers and current tick of the specified `a` and `b`
/// wheels.  Handles move with their timers.  If the two wheels use the same
/// allocator, this function provides the no-throw exception-safety
/// guarantee and takes constant time; otherwise, each wheel move-inserts
/// the values of the other into new storage, and this function provides
/// the basic guarantee.
template <class VALUE>
void swap(TimerWheel<VALUE>& a, TimerWheel<VALUE>& b);

/// Exchange the timers, resolutions, origins, and current times of the
/// specified `a` and `b` wheels, as the free `swap` of `TimerWheel` does.
template <class VALUE>
void swap(TimerWheelTimeAdapter<VALUE>& a, TimerWheelTimeAdapter<VALUE>& b);

// ============================================================================
//                             INLINE DEFINITIONS
// ============================================================================

                         // -------------------------
                         // class TimerWheel::Proctor
                         // -------------------------

// CREATORS
template <class VALUE>
inline
TimerWheel<VALUE>::Proctor::Proctor(TimerWheel *wheel)
: d_wheel_p(wheel)
{
}

template <class VALUE>
inline
TimerWheel<VALUE>::Proctor::~Proctor()
{
    if (d_wheel_p) {
        d_wheel_p->destroyAll();
    }
}

// MANIPULATORS
template <class VALUE>
inline
void TimerWheel<VALUE>::Proctor::release()
{
    d_wheel_p = 0;
}

                             // ----------------
                             // class TimerWheel
                             // ----------------

// PRIVATE CLASS METHODS
template <class VALUE>
inline
typename TimerWheel<VALUE>::Handle
TimerWheel<VALUE>::makeHandle(const Node *node)
{
    return (static_cast<Handle>(node->d_generation) << 32) | node->d_index;
}

// PRIVATE MANIPULATORS
template <class VALUE>
typename TimerWheel<VALUE>::Node *TimerWheel<VALUE>::acquireNode()
{
    if (!d_heads_p) {
        d_heads_p = bslma::AllocatorUtil::allocateObject<Link>(d_allocator,
                                                               k_NUM_SLOTS);
        for (int i = 0; i < k_NUM_SLOTS; ++i) {
            d_heads_p[i].d_next_p = d_heads_p + i;
            d_heads_p[i].d_prev_p = d_heads_p + i;
        }
    }

    if (d_freeList_p) {
        return d_freeList_p;                                          // RETURN
    }

    if (d_numUsed == d_capacity) {
        if (k_MAX_CHUNKS == d_numChunks) {
            BloombergLP::bslstl::StdExceptUtil::throwLengthError(
                                   "bdlc::TimerWheel: too many timers");
        }
        const Uint32 chunkSize = static_cast<Uint32>(1)
                                   << (k_FIRST_CHUNK_BITS + d_numChunks);

        d_chunks[d_numChunks] =
              bslma::AllocatorUtil::allocateObject<Node>(d_allocator,
                                                         chunkSize);
        ++d_numChunks;
        d_capacity += chunkSize;
    }

    Node *node = nodeAt(d_numUsed);
    node->d_index      = d_numUsed;
    node->d_generation = 0;
    return node;
}

template <class VALUE>
template <class OUTPUT_ITERATOR>
int TimerWheel<VALUE>::advanceImp(Tick              now,
                                  size_type         maxTimers,
                                  OUTPUT_ITERATOR&  output,
                                  size_type        *numExpired)
{
    BSLS_ASSERT(d_currentTick <= now);

    size_type count = 0;
    int       level;
    unsigned  slot;
    Tick      tick;

    while (nextSlot(&level, &slot, &tick) && tick <= now) {
        d_currentTick = tick;
        if (0 != level) {
            cascade(level, slot);
            continue;                                               // CONTINUE
        }

        Link *head = d_heads_p + slot;
        while (head->d_next_p != head) {
            if (count == maxTimers) {
                *numExpired = count;
                return 1;                                             // RETURN
            }
            Node *node = static_cast<Node *>(head->d_next_p);

            *output = MoveUtil::move(node->d_value.object());
            ++output;
            ++count;

            removeNode(node);
            releaseNode(node);
        }
    }
    d_currentTick = now;
    *numExpired   = count;
    return 0;
}

template <class VALUE>
void TimerWheel<VALUE>::cascade(int level, unsigned slot)
{
    BSLS_ASSERT_SAFE(0 < level);

    const unsigned  slotIndex = level * k_SLOTS_PER_LEVEL + slot;
    Link           *head      = d_heads_p + slotIndex;
    Link           *link      = head->d_next_p;

    head->d_next_p = head;
    head->d_prev_p = head;
    clearSlotBit(slotIndex);

    while (link != head) {
        Link *next = link->d_next_p;
        insertNode(static_cast<Node *>(link));
        link = next;
    }
}

template <class VALUE>
inline
typename TimerWheel<VALUE>::Handle
TimerWheel<VALUE>::claimNode(Node *node, Tick expiry)
{
    if (node == d_freeList_p) {
        d_freeList_p = static_cast<Node *>(d_freeList_p->d_next_p);
    }
    else {
        BSLS_ASSERT_SAFE(node->d_index == d_numUsed);

        ++d_numUsed;
    }
    ++node->d_generation;
    node->d_expiry = expiry < d_currentTick ? d_currentTick : expiry;
    insertNode(node);
    ++d_size;
    return makeHandle(node);
}

template <class VALUE>
inline
void TimerWheel<VALUE>::clearSlotBit(unsigned slotIndex)
{
    const unsigned level = slotIndex / k_SLOTS_PER_LEVEL;
    const unsigned slot  = slotIndex % k_SLOTS_PER_LEVEL;
    Uint64        *words = d_occupied[level];

    words[slot / 64] &= ~(static_cast<Uint64>(1) << (slot % 64));

    Uint64 any = 0;
    for (int i = 0; i < k_WORDS_PER_LEVEL; ++i) {
        any |= words[i];
    }
    if (0 == any) {
        d_levelMask &= ~(1u << level);
    }
}

template <class VALUE>
void TimerWheel<VALUE>::destroyAll()
{
    if (d_heads_p) {
        for (int i = 0; i < k_NUM_SLOTS; ++i) {
            Link *head = d_heads_p + i;
            for (Link *link = head->d_next_p; link != head;) {
                Link *next = link->d_next_p;
                bslma::DestructionUtil::destroy(
                               static_cast<Node *>(link)->d_value.address());
                link = next;
            }
        }
        bslma::AllocatorUtil::deallocateObject(d_allocator,
                                               d_heads_p,
                                               k_NUM_SLOTS);
    }
    for (int i = 0; i < d_numChunks; ++i) {
        bslma::AllocatorUtil::deallocateObject(
                     d_allocator,
                     d_chunks[i],
                     static_cast<Uint32>(1) << (k_FIRST_CHUNK_BITS + i));
    }
    resetToEmpty();
}

template <class VALUE>
inline
void TimerWheel<VALUE>::insertNode(Node *node)
{
    BSLS_ASSERT_SAFE(d_heads_p);
    BSLS_ASSERT_SAFE(d_currentTick <= node->d_expiry);

    const Uint64   diff  = node->d_expiry ^ d_currentTick;
    const unsigned level = 0 == diff
                         ? 0
                         : static_cast<unsigned>(
                               63 - bdlb::BitUtil::numLeadingUnsetBits(diff))
                                                           / k_BITS_PER_LEVEL;
    const unsigned slot  = static_cast<unsigned>(
                                 node->d_expiry >> (level * k_BITS_PER_LEVEL))
                         & (k_SLOTS_PER_LEVEL - 1);

    Link *head = d_heads_p + level * k_SLOTS_PER_LEVEL + slot;

    node->d_next_p         = head;
    node->d_prev_p         = head->d_prev_p;
    head->d_prev_p->d_next_p = node;
    head->d_prev_p         = node;

    d_occupied[level][slot / 64] |= static_cast<Uint64>(1) << (slot % 64);
    d_levelMask                  |= 1u << level;
}

template <class VALUE>
void TimerWheel<VALUE>::moveFromOther(TimerWheel *original)
{
    BSLS_ASSERT_SAFE(0 == d_heads_p);
    BSLS_ASSERT_SAFE(0 == d_numChunks);

    d_currentTick = original->d_currentTick;
    if (0 == original->d_numUsed) {
        return;                                                       // RETURN
    }

    reserve(original->d_numUsed);  // also allocates the slot heads

    // Give every node used by `original` the same index and generation
    // here, so that handles carry over and stale handles stay stale.

    for (Uint32 i = 0; i < original->d_numUsed; ++i) {
        Node *node = nodeAt(i);
        node->d_index      = i;
        node->d_generation = original->nodeAt(i)->d_generation;
    }
    d_numUsed = original->d_numUsed;

    Node *freeTail = 0;
    for (Node *from = original->d_freeList_p;
         from;
         from = static_cast<Node *>(from->d_next_p)) {
        Node *node = nodeAt(from->d_index);
        if (freeTail) {
            freeTail->d_next_p = node;
        }
        else {
            d_freeList_p = node;
        }
        freeTail = node;
    }
    if (freeTail) {
        freeTail->d_next_p = 0;
    }

    // Rebuild each slot in the same order; the placement is the same, as
    // the current tick is the same.

    for (unsigned s = 0; s < k_NUM_SLOTS; ++s) {
        Link *fromHead = original->d_heads_p + s;
        for (Link *link = fromHead->d_next_p;
             link != fromHead;
             link = link->d_next_p) {
            Node *from = static_cast<Node *>(link);
            Node *node = nodeAt(from->d_index);

            bslma::ConstructionUtil::construct(
                                  node->d_value.address(),
                                  d_allocator,
                                  MoveUtil::move(from->d_value.object()));
            node->d_expiry = from->d_expiry;
            insertNode(node);
            ++d_size;
        }
    }
}

template <class VALUE>
inline
void TimerWheel<VALUE>::releaseNode(Node *node)
{
    bslma::DestructionUtil::destroy(node->d_value.address());
    ++node->d_generation;
    node->d_next_p = d_freeList_p;
    d_freeList_p   = node;
    --d_size;
}

template <class VALUE>
inline
void TimerWheel<VALUE>::removeNode(Node *node)
{
    Link *prev = node->d_prev_p;
    Link *next = node->d_next_p;

    prev->d_next_p = next;
    next->d_prev_p = prev;
    if (prev == next) {
        // Only a slot head can be both neighbors of a node: the slot is
        // now empty.

        clearSlotBit(static_cast<unsigned>(prev - d_heads_p));
    }
}

template <class VALUE>
inline
void TimerWheel<VALUE>::resetToEmpty()
{
    d_heads_p = 0;
    for (int i = 0; i < k_NUM_LEVELS; ++i) {
        for (int j = 0; j < k_WORDS_PER_LEVEL; ++j) {
            d_occupied[i][j] = 0;
        }
    }
    d_levelMask = 0;
    for (int i = 0; i < k_MAX_CHUNKS; ++i) {
        d_chunks[i] = 0;
    }
    d_numChunks   = 0;
    d_capacity    = 0;
    d_numUsed     = 0;
    d_freeList_p  = 0;
    d_size        = 0;
}

template <class VALUE>
void TimerWheel<VALUE>::stealFrom(TimerWheel *original)
{
    BSLS_ASSERT_SAFE(0 == d_heads_p);
    BSLS_ASSERT_SAFE(0 == d_numChunks);

    d_heads_p = original->d_heads_p;
    for (int i = 0; i < k_NUM_LEVELS; ++i) {
        for (int j = 0; j < k_WORDS_PER_LEVEL; ++j) {
            d_occupied[i][j] = original->d_occupied[i][j];
        }
    }
    d_levelMask = original->d_levelMask;
    for (int i = 0; i < k_MAX_CHUNKS; ++i) {
        d_chunks[i] = original->d_chunks[i];
    }
    d_numChunks   = original->d_numChunks;
    d_capacity    = original->d_capacity;
    d_numUsed     = original->d_numUsed;
    d_freeList_p  = original->d_freeList_p;
    d_currentTick = original->d_currentTick;
    d_size        = original->d_size;

    original->resetToEmpty();
}

// PRIVATE ACCESSORS
template <class VALUE>
inline
typename TimerWheel<VALUE>::Node *
TimerWheel<VALUE>::findNode(Handle handle) const
{
    const Uint32 index      = static_cast<Uint32>(handle);
    const Uint32 generation = static_cast<Uint32>(handle >> 32);

    if (index >= d_numUsed || 0 == (generation & 1)) {
        return 0;                                                     // RETURN
    }
    Node *node = nodeAt(index);
    return node->d_generation == generation ? node : 0;
}

template <class VALUE>
inline
bool TimerWheel<VALUE>::nextSlot(int *level, unsigned *slot, Tick *tick) const
{
    if (0 == d_levelMask) {
        return false;                                                 // RETURN
    }
    const int     lvl   = bdlb::BitUtil::numTrailingUnsetBits(d_levelMask);
    const Uint64 *words = d_occupied[lvl];

    int word = 0;
    while (0 == words[word]) {
        ++word;
    }
    const unsigned s = static_cast<unsigned>(
               word * 64 + bdlb::BitUtil::numTrailingUnsetBits(words[word]));

    // Every timer in level `lvl` shares the bits above that level with the
    // current tick, and the slots of level `lvl` that are occupied are at
    // or after the current one, so the slot begins at the current tick's
    // high bits followed by `s` and zeros.

    const int  shift = lvl * k_BITS_PER_LEVEL;
    const Tick high  = shift + k_BITS_PER_LEVEL >= 64
                     ? 0
                     : (d_currentTick >> (shift + k_BITS_PER_LEVEL))
                                                << (shift + k_BITS_PER_LEVEL);

    *level = lvl;
    *slot  = s;
    *tick  = high | (static_cast<Tick>(s) << shift);
    return true;
}

template <class VALUE>
inline
typename TimerWheel<VALUE>::Node *TimerWheel<VALUE>::nodeAt(Uint32 index) const
{
    BSLS_ASSERT_SAFE(index < d_capacity);

    // Chunk `i` holds the nodes `[16 * (2^i - 1), 16 * (2^(i + 1) - 1))`.

    const Uint64 biased = static_cast<Uint64>(index)
                        + (static_cast<Uint64>(1) << k_FIRST_CHUNK_BITS);
    const int    top    = 63 - bdlb::BitUtil::numLeadingUnsetBits(biased);

    return d_chunks[top - k_FIRST_CHUNK_BITS]
         + (biased - (static_cast<Uint64>(1) << top));
}

// CLASS METHODS
template <class VALUE>
inline
typename TimerWheel<VALUE>::Tick
TimerWheel<VALUE>::bestTickInRange(Tick earliest, Tick latest)
{
    BSLS_ASSERT(earliest <= latest);

    if (0 == earliest) {
        return 0;                                                     // RETURN
    }

    // The ticks in `(earliest - 1, latest]` share the bits of `latest`
    // above the highest bit in which `earliest - 1` and `latest` differ;
    // `latest` has that bit set, and clearing all lower bits of `latest`
    // gives a tick in the range with the most trailing zero bits.

    const Tick diff = (earliest - 1) ^ latest;
    const int  top  = 63 - bdlb::BitUtil::numLeadingUnsetBits(diff);

    return latest & ~((static_cast<Tick>(1) << top) - 1);
}

// CREATORS
template <class VALUE>
TimerWheel<VALUE>::TimerWheel()
: d_currentTick(0)
, d_allocator()
{
    resetToEmpty();
}

template <class VALUE>
TimerWheel<VALUE>::TimerWheel(const allocator_type& allocator)
: d_currentTick(0)
, d_allocator(allocator)
{
    resetToEmpty();
}

template <class VALUE>
TimerWheel<VALUE>::TimerWheel(Tick startTick, const allocator_type& allocator)
: d_currentTick(startTick)
, d_allocator(allocator)
{
    resetToEmpty();
}

template <class VALUE>
TimerWheel<VALUE>::TimerWheel(
                 bslmf::MovableRef<TimerWheel> original) BSLS_KEYWORD_NOEXCEPT
: d_currentTick(MoveUtil::access(original).d_currentTick)
, d_allocator(MoveUtil::access(original).d_allocator)
{
    resetToEmpty();
    stealFrom(&MoveUtil::access(original));
}

template <class VALUE>
TimerWheel<VALUE>::TimerWheel(bslmf::MovableRef<TimerWheel> original,
                              const allocator_type&         allocator)
: d_currentTick(MoveUtil::access(original).d_currentTick)
, d_allocator(allocator)
{
    TimerWheel& lvalue = original;

    resetToEmpty();
    if (allocator == lvalue.d_allocator) {
        stealFrom(&lvalue);
    }
    else {
        Proctor proctor(this);
        moveFromOther(&lvalue);
        proctor.release();
    }
}

template <class VALUE>
TimerWheel<VALUE>::~TimerWheel()
{
    destroyAll();
}

// MANIPULATORS
template <class VALUE>
TimerWheel<VALUE>&
TimerWheel<VALUE>::operator=(bslmf::MovableRef<TimerWheel> rhs)
{
    TimerWheel& lvalue = rhs;

    if (this != &lvalue) {
        if (d_allocator == lvalue.d_allocator) {
            destroyAll();
            stealFrom(&lvalue);
        }
        else {
            TimerWheel other(MoveUtil::move(lvalue), d_allocator);
            swap(other);
        }
    }
    return *this;
}

template <class VALUE>
template <class OUTPUT_ITERATOR>
inline
typename TimerWheel<VALUE>::size_type
TimerWheel<VALUE>::advance(Tick now, OUTPUT_ITERATOR output)
{
    BSLS_ASSERT(d_currentTick <= now);

    size_type numExpired;
    advanceImp(now, ~static_cast<size_type>(0), output, &numExpired);
    return numExpired;
}

template <class VALUE>
template <class OUTPUT_ITERATOR>
inline
int TimerWheel<VALUE>::advance(Tick            now,
                               size_type       maxTimers,
                               OUTPUT_ITERATOR output)
{
    BSLS_ASSERT(d_currentTick <= now);

    size_type numExpired;
    return advanceImp(now, maxTimers, output, &numExpired);
}

template <class VALUE>
inline
int TimerWheel<VALUE>::cancel(Handle handle)
{
    Node *node = findNode(handle);
    if (!node) {
        return 1;                                                     // RETURN
    }
    removeNode(node);
    releaseNode(node);
    return 0;
}

template <class VALUE>
inline
int TimerWheel<VALUE>::cancel(Handle handle, VALUE *removedValue)
{
    BSLS_ASSERT(removedValue);

    Node *node = findNode(handle);
    if (!node) {
        return 1;                                                     // RETURN
    }
    *removedValue = MoveUtil::move(node->d_value.object());
    removeNode(node);
    releaseNode(node);
    return 0;
}

template <class VALUE>
void TimerWheel<VALUE>::clear()
{
    if (!d_heads_p) {
        return;                                                       // RETURN
    }
    int      level;
    unsigned slot;
    Tick     tick;
    while (nextSlot(&level, &slot, &tick)) {
        const unsigned  slotIndex = level * k_SLOTS_PER_LEVEL + slot;
        Link           *head      = d_heads_p + slotIndex;

        for (Link *link = head->d_next_p; link != head;) {
            Link *next = link->d_next_p;
            releaseNode(static_cast<Node *>(link));
            link = next;
        }
        head->d_next_p = head;
        head->d_prev_p = head;
        clearSlotBit(slotIndex);
    }
}

#if !BSLS_COMPILERFEATURES_SIMULATE_CPP11_FEATURES
template <class VALUE>
template <class... ARGS>
typename TimerWheel<VALUE>::Handle
TimerWheel<VALUE>::emplaceSchedule(Tick expiry, ARGS&&... arguments)
{
    Node *node = acquireNode();
    bslma::ConstructionUtil::construct(
                            node->d_value.address(),
                            d_allocator,
                            BSLS_COMPILERFEATURES_FORWARD(ARGS, arguments)...);
    return claimNode(node, expiry);
}
#endif

template <class VALUE>
inline
int TimerWheel<VALUE>::reschedule(Handle handle, Tick newExpiry)
{
    Node *node = findNode(handle);
    if (!node) {
        return 1;                                                     // RETURN
    }
    removeNode(node);
    node->d_expiry = newExpiry < d_currentTick ? d_currentTick : newExpiry;
    insertNode(node);
    return 0;
}

template <class VALUE>
inline
int TimerWheel<VALUE>::rescheduleInRange(Handle handle,
                                         Tick   earliest,
                                         Tick   latest)
{
    BSLS_ASSERT(earliest <= latest);

    Node *node = findNode(handle);
    if (!node) {
        return 1;                                                     // RETURN
    }
    if (earliest <= node->d_expiry && node->d_expiry <= latest) {
        return 0;                                                     // RETURN
    }
    const Tick newExpiry = bestTickInRange(earliest, latest);

    removeNode(node);
    node->d_expiry = newExpiry < d_currentTick ? d_currentTick : newExpiry;
    insertNode(node);
    return 0;
}

template <class VALUE>
void TimerWheel<VALUE>::reserve(size_type numTimers)
{
    const size_type k_MAX_TIMERS =
        (static_cast<size_type>(1) << k_FIRST_CHUNK_BITS)
        * ((static_cast<size_type>(1) << k_MAX_CHUNKS) - 1);

    if (numTimers > k_MAX_TIMERS) {
        BloombergLP::bslstl::StdExceptUtil::throwLengthError(
                                   "bdlc::TimerWheel: too many timers");
    }
    if (0 == numTimers) {
        return;                                                       // RETURN
    }
    if (!d_heads_p) {
        d_heads_p = bslma::AllocatorUtil::allocateObject<Link>(d_allocator,
                                                               k_NUM_SLOTS);
        for (int i = 0; i < k_NUM_SLOTS; ++i) {
            d_heads_p[i].d_next_p = d_heads_p + i;
            d_heads_p[i].d_prev_p = d_heads_p + i;
        }
    }
    while (d_capacity < numTimers) {
        const Uint32 chunkSize = static_cast<Uint32>(1)
                                   << (k_FIRST_CHUNK_BITS + d_numChunks);

        d_chunks[d_numChunks] =
              bslma::AllocatorUtil::allocateObject<Node>(d_allocator,
                                                         chunkSize);
        ++d_numChunks;
        d_capacity += chunkSize;
    }
}

template <class VALUE>
inline
typename TimerWheel<VALUE>::Handle
TimerWheel<VALUE>::schedule(Tick expiry, const VALUE& value)
{
    Node *node = acquireNode();
    bslma::ConstructionUtil::construct(node->d_value.address(),
                                       d_allocator,
                                       value);
    return claimNode(node, expiry);
}

template <class VALUE>
inline
typename TimerWheel<VALUE>::Handle
TimerWheel<VALUE>::schedule(Tick expiry, bslmf::MovableRef<VALUE> value)
{
    Node *node = acquireNode();
    bslma::ConstructionUtil::construct(node->d_value.address(),
                                       d_allocator,
                                       MoveUtil::move(value));
    return claimNode(node, expiry);
}

template <class VALUE>
void TimerWheel<VALUE>::swap(TimerWheel& other)
{
    BSLS_ASSERT(d_allocator == other.d_allocator);

    TimerWheel temp(d_currentTick, d_allocator);
    temp.stealFrom(this);
    stealFrom(&other);
    other.stealFrom(&temp);
}

template <class VALUE>
inline
VALUE& TimerWheel<VALUE>::value(Handle handle)
{
    Node *node = findNode(handle);

    BSLS_ASSERT(node);

    return node->d_value.object();
}

// ACCESSORS
template <class VALUE>
inline
typename TimerWheel<VALUE>::Tick TimerWheel<VALUE>::currentTick() const
{
    return d_currentTick;
}

template <class VALUE>
inline
bool TimerWheel<VALUE>::empty() const
{
    return 0 == d_size;
}

template <class VALUE>
inline
typename TimerWheel<VALUE>::Tick TimerWheel<VALUE>::expiry(
                                                           Handle handle) const
{
    const Node *node = findNode(handle);

    BSLS_ASSERT(node);

    return node->d_expiry;
}

template <class VALUE>
inline
typename TimerWheel<VALUE>::allocator_type
TimerWheel<VALUE>::get_allocator() const
{
    return d_allocator;
}

template <class VALUE>
inline
bool TimerWheel<VALUE>::isScheduled(Handle handle) const
{
    return 0 != findNode(handle);
}

template <class VALUE>
inline
typename TimerWheel<VALUE>::size_type TimerWheel<VALUE>::size() const
{
    return d_size;
}

template <class VALUE>
typename TimerWheel<VALUE>::Tick
TimerWheel<VALUE>::ticksToNextExpiry(Tick maxTicks) const
{
    int      level;
    unsigned slot;
    Tick     tick;

    if (!nextSlot(&level, &slot, &tick)) {
        return maxTicks;                                              // RETURN
    }

    // `tick` is the first tick covered by the slot holding the earliest
    // timer, a lower bound of its expiry that is exact in level 0.

    if (tick - d_currentTick >= maxTicks) {
        return maxTicks;                                              // RETURN
    }
    Tick earliest = tick;
    if (0 != level) {
        const Link *head = d_heads_p + level * k_SLOTS_PER_LEVEL + slot;

        earliest = static_cast<const Node *>(head->d_next_p)->d_expiry;
        for (const Link *link = head->d_next_p->d_next_p;
             link != head;
             link = link->d_next_p) {
            const Tick expiry = static_cast<const Node *>(link)->d_expiry;
            if (expiry < earliest) {
                earliest = expiry;
            }
        }
    }
    const Tick ticks = earliest - d_currentTick;
    return ticks < maxTicks ? ticks : maxTicks;
}

template <class VALUE>
inline
const VALUE& TimerWheel<VALUE>::value(Handle handle) const
{
    const Node *node = findNode(handle);

    BSLS_ASSERT(node);

    return node->d_value.object();
}

                         // ---------------------------
                         // class TimerWheelTimeAdapter
                         // ---------------------------

// CREATORS
template <class VALUE>
TimerWheelTimeAdapter<VALUE>::TimerWheelTimeAdapter(
                                       const bsls::TimeInterval& resolution,
                                       const allocator_type&     allocator)
: d_wheel(allocator)
, d_resolution(resolution.totalNanoseconds())
, d_origin()
, d_now()
{
    BSLS_ASSERT(0 < d_resolution);
}

template <class VALUE>
TimerWheelTimeAdapter<VALUE>::TimerWheelTimeAdapter(
                                       const bsls::TimeInterval& resolution,
                                       const bsls::TimeInterval& origin,
                                       const allocator_type&     allocator)
: d_wheel(allocator)
, d_resolution(resolution.totalNanoseconds())
, d_origin(origin)
, d_now(origin)
{
    BSLS_ASSERT(0 < d_resolution);
}

template <class VALUE>
TimerWheelTimeAdapter<VALUE>::TimerWheelTimeAdapter(
       bslmf::MovableRef<TimerWheelTimeAdapter> original) BSLS_KEYWORD_NOEXCEPT
: d_wheel(MoveUtil::move(MoveUtil::access(original).d_wheel))
, d_resolution(MoveUtil::access(original).d_resolution)
, d_origin(MoveUtil::access(original).d_origin)
, d_now(MoveUtil::access(original).d_now)
{
}

template <class VALUE>
TimerWheelTimeAdapter<VALUE>::TimerWheelTimeAdapter(
                        bslmf::MovableRef<TimerWheelTimeAdapter> original,
                        const allocator_type&                    allocator)
: d_wheel(MoveUtil::move(MoveUtil::access(original).d_wheel), allocator)
, d_resolution(MoveUtil::access(original).d_resolution)
, d_origin(MoveUtil::access(original).d_origin)
, d_now(MoveUtil::access(original).d_now)
{
}

// MANIPULATORS
template <class VALUE>
TimerWheelTimeAdapter<VALUE>& TimerWheelTimeAdapter<VALUE>::operator=(
                                  bslmf::MovableRef<TimerWheelTimeAdapter> rhs)
{
    TimerWheelTimeAdapter& lvalue = rhs;

    if (this != &lvalue) {
        d_wheel      = MoveUtil::move(lvalue.d_wheel);
        d_resolution = lvalue.d_resolution;
        d_origin     = lvalue.d_origin;
        d_now        = lvalue.d_now;
    }
    return *this;
}

template <class VALUE>
template <class OUTPUT_ITERATOR>
inline
typename TimerWheelTimeAdapter<VALUE>::size_type
TimerWheelTimeAdapter<VALUE>::advance(const bsls::TimeInterval& now,
                                      OUTPUT_ITERATOR           output)
{
    BSLS_ASSERT(d_now <= now);

    const Tick tick = toTickFloor(now);
    d_now = now;
    return d_wheel.advance(tick, output);
}

template <class VALUE>
template <class OUTPUT_ITERATOR>
inline
int TimerWheelTimeAdapter<VALUE>::advance(const bsls::TimeInterval& now,
                                          size_type                 maxTimers,
                                          OUTPUT_ITERATOR           output)
{
    BSLS_ASSERT(d_now <= now);

    const Tick tick = toTickFloor(now);
    d_now = now;
    return d_wheel.advance(tick, maxTimers, output);
}

template <class VALUE>
inline
int TimerWheelTimeAdapter<VALUE>::cancel(Handle handle)
{
    return d_wheel.cancel(handle);
}

#if !BSLS_COMPILERFEATURES_SIMULATE_CPP11_FEATURES
template <class VALUE>
template <class... ARGS>
inline
typename TimerWheelTimeAdapter<VALUE>::Handle
TimerWheelTimeAdapter<VALUE>::emplaceSchedule(
                                       const bsls::TimeInterval& time,
                                       ARGS&&...                 arguments)
{
    return d_wheel.emplaceSchedule(
                            toTickCeil(time),
                            BSLS_COMPILERFEATURES_FORWARD(ARGS, arguments)...);
}
#endif

template <class VALUE>
inline
int TimerWheelTimeAdapter<VALUE>::reschedule(Handle                    handle,
                                             const bsls::TimeInterval& time)
{
    return d_wheel.reschedule(handle, toTickCeil(time));
}

template <class VALUE>
inline
typename TimerWheelTimeAdapter<VALUE>::Handle
TimerWheelTimeAdapter<VALUE>::schedule(const bsls::TimeInterval& time,
                                       const VALUE&              value)
{
    return d_wheel.schedule(toTickCeil(time), value);
}

template <class VALUE>
inline
typename TimerWheelTimeAdapter<VALUE>::Handle
TimerWheelTimeAdapter<VALUE>::schedule(const bsls::TimeInterval& time,
                                       bslmf::MovableRef<VALUE>  value)
{
    return d_wheel.schedule(toTickCeil(time), MoveUtil::move(value));
}

template <class VALUE>
void TimerWheelTimeAdapter<VALUE>::swap(TimerWheelTimeAdapter& other)
{
    BSLS_ASSERT(get_allocator() == other.get_allocator());

    d_wheel.swap(other.d_wheel);

    const bsls::Types::Int64 resolution = d_resolution;
    d_resolution       = other.d_resolution;
    other.d_resolution = resolution;

    const bsls::TimeInterval origin = d_origin;
    d_origin       = other.d_origin;
    other.d_origin = origin;

    const bsls::TimeInterval now = d_now;
    d_now       = other.d_now;
    other.d_now = now;
}

template <class VALUE>
inline
typename TimerWheelTimeAdapter<VALUE>::Wheel&
TimerWheelTimeAdapter<VALUE>::wheel()
{
    return d_wheel;
}

// ACCESSORS
template <class VALUE>
inline
bsls::TimeInterval TimerWheelTimeAdapter<VALUE>::currentTime() const
{
    return d_now;
}

template <class VALUE>
inline
bsls::TimeInterval TimerWheelTimeAdapter<VALUE>::expiryTime(
                                                           Handle handle) const
{
    return toTime(d_wheel.expiry(handle));
}

template <class VALUE>
inline
typename TimerWheelTimeAdapter<VALUE>::allocator_type
TimerWheelTimeAdapter<VALUE>::get_allocator() const
{
    return d_wheel.get_allocator();
}

template <class VALUE>
inline
bsls::TimeInterval TimerWheelTimeAdapter<VALUE>::origin() const
{
    return d_origin;
}

template <class VALUE>
inline
bsls::TimeInterval TimerWheelTimeAdapter<VALUE>::resolution() const
{
    bsls::TimeInterval result;
    result.setTotalNanoseconds(d_resolution);
    return result;
}

template <class VALUE>
bsls::TimeInterval TimerWheelTimeAdapter<VALUE>::timeToNextExpiry(
                                     const bsls::TimeInterval& maxDelay) const
{
    BSLS_ASSERT(bsls::TimeInterval() <= maxDelay);

    if (d_wheel.empty()) {
        return maxDelay;                                              // RETURN
    }

    // Look no further than the tick of `d_now + maxDelay`, rounded up.

    const Tick current = d_wheel.currentTick();
    Tick       limit;
    if (0 != TimerWheel_TimeUtil::durationToTicks(&limit,
                                                  d_now + maxDelay - d_origin,
                                                  d_resolution,
                                                  true)) {
        limit = ~static_cast<Tick>(0);
    }
    const Tick maxTicks = limit - current == ~static_cast<Tick>(0)
                        ? limit - current
                        : limit - current + 1;
    const Tick ticks    = d_wheel.ticksToNextExpiry(maxTicks);
    if (ticks >= maxTicks) {
        return maxDelay;                                              // RETURN
    }

    const bsls::TimeInterval delay = toTime(current + ticks) - d_now;
    if (delay < bsls::TimeInterval()) {
        return bsls::TimeInterval();                                  // RETURN
    }
    return delay < maxDelay ? delay : maxDelay;
}

template <class VALUE>
inline
typename TimerWheelTimeAdapter<VALUE>::Tick
TimerWheelTimeAdapter<VALUE>::toTickCeil(const bsls::TimeInterval& time) const
{
    BSLS_ASSERT(d_origin <= time);

    Tick      result;
    const int rc = TimerWheel_TimeUtil::durationToTicks(&result,
                                                        time - d_origin,
                                                        d_resolution,
                                                        true);
    BSLS_ASSERT(0 == rc);
    (void)rc;

    return result;
}

template <class VALUE>
inline
typename TimerWheelTimeAdapter<VALUE>::Tick
TimerWheelTimeAdapter<VALUE>::toTickFloor(
                                         const bsls::TimeInterval& time) const
{
    BSLS_ASSERT(d_origin <= time);

    Tick      result;
    const int rc = TimerWheel_TimeUtil::durationToTicks(&result,
                                                        time - d_origin,
                                                        d_resolution,
                                                        false);
    BSLS_ASSERT(0 == rc);
    (void)rc;

    return result;
}

template <class VALUE>
inline
bsls::TimeInterval TimerWheelTimeAdapter<VALUE>::toTime(Tick tick) const
{
    bsls::TimeInterval duration;
    const int          rc = TimerWheel_TimeUtil::ticksToDuration(&duration,
                                                                 tick,
                                                                 d_resolution);
    BSLS_ASSERT(0 == rc);
    (void)rc;

    return d_origin + duration;
}

template <class VALUE>
inline
const typename TimerWheelTimeAdapter<VALUE>::Wheel&
TimerWheelTimeAdapter<VALUE>::wheel() const
{
    return d_wheel;
}

}  // close package namespace

// FREE FUNCTIONS
template <class VALUE>
void bdlc::swap(TimerWheel<VALUE>& a, TimerWheel<VALUE>& b)
{
    if (a.get_allocator() == b.get_allocator()) {
        a.swap(b);
        return;                                                       // RETURN
    }

    typedef bslmf::MovableRefUtil MoveUtil;

    TimerWheel<VALUE> futureA(MoveUtil::move(b), a.get_allocator());
    TimerWheel<VALUE> futureB(MoveUtil::move(a), b.get_allocator());

    futureA.swap(a);
    futureB.swap(b);
}

template <class VALUE>
void bdlc::swap(TimerWheelTimeAdapter<VALUE>& a,
                TimerWheelTimeAdapter<VALUE>& b)
{
    if (a.get_allocator() == b.get_allocator()) {
        a.swap(b);
        return;                                                       // RETURN
    }

    typedef bslmf::MovableRefUtil MoveUtil;

    TimerWheelTimeAdapter<VALUE> futureA(MoveUtil::move(b),
                                          a.get_allocator());
    TimerWheelTimeAdapter<VALUE> futureB(MoveUtil::move(a),
                                          b.get_allocator());

    futureA.swap(a);
    futureB.swap(b);
}

}  // close enterprise namespace

#endif // End C++11 code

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
