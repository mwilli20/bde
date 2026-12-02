// bdlc_ringbuffer.h                                                  -*-C++-*-
#ifndef INCLUDED_BDLC_RINGBUFFER
#define INCLUDED_BDLC_RINGBUFFER

#include <bsls_ident.h>
BSLS_IDENT("$Id: $")

//@PURPOSE: Provide a circular buffer with a configurable overflow policy.
//
//@CLASSES:
//   bdlc::RingBuffer: contiguous circular buffer of `VALUE` objects
//   bdlc::RingBufferOverflowPolicy: namespace for overflow policy enumerators
//
//@SEE_ALSO: bdlc_queue, bdlcc_fixedqueue
//
//@DESCRIPTION: This component defines a class template, `bdlc::RingBuffer`,
// that implements a circular buffer (also called a ring buffer) of objects of
// the (template parameter) type `VALUE`, and a `struct`,
// `bdlc::RingBufferOverflowPolicy`, that enumerates the actions a ring buffer
// may take when an element is added to it while it is full.
//
// A `bdlc::RingBuffer` stores its elements in a single contiguous array of
// `capacity()` slots, treated as a ring.  Elements can be added (`push_back`,
// `push_front`) and removed (`pop_back`, `pop_front`) at either end in
// constant time (elements can also be constructed in place with
// `emplace_back` and `emplace_front`), and every element can be accessed by
// its position from the front (`operator[]`) in constant time.  Iteration
// (via random-access iterators) visits the elements in order from front to
// back.
//
// An instantiation of `bdlc::RingBuffer` is an allocator-aware,
// value-semantic type whose salient attributes are its size and the sequence
// of values of its elements, in order from front to back.  The capacity, the
// overflow policy, and the allocator of a `bdlc::RingBuffer` are *not*
// salient attributes.  In particular, two ring buffers having different
// capacities or different overflow policies compare equal if they hold the
// same sequence of element values.
//
///Overflow Policy
///---------------
// What happens when an element is added to a `bdlc::RingBuffer` that is full
// (i.e., `size() == capacity()`) is determined by the overflow policy
// supplied at construction (`e_GROW` by default):
//
// * `e_GROW`: The buffer reallocates its storage to a larger capacity (twice
//   the current capacity, or 1 if the current capacity is 0), relocating the
//   existing elements, and then adds the new element.  An add operation
//   always succeeds (barring an exception).  This makes the ring buffer
//   behave like an unbounded double-ended queue.
//
// * `e_SATURATE`: The new element is rejected: the add operation has no
//   effect and returns a non-zero status.
//
// * `e_OVERWRITE`: The element at the *opposite* end of the buffer is
//   destroyed and removed, and then the new element is added.  For example,
//   `push_back` on a full buffer evicts the front (oldest) element, so the
//   buffer always retains the `capacity()` most recently added elements.  If
//   the capacity is 0, there is no room for the new element, and the add
//   operation has no effect and returns a non-zero status.
//
// The `push_back`, `push_front`, `emplace_back`, and `emplace_front` methods
// return 0 if the new element was added to the buffer, and a non-zero value
// otherwise.  Note that under the
// `e_OVERWRITE` policy, a successful add operation may have evicted an
// element: a client that needs the evicted value should copy (or move) it
// from `front()` (or `back()`) when `full()` returns `true`, before adding.
//
// The capacity of a ring buffer changes only when it grows under the `e_GROW`
// policy, or when `reserve` is called.  The capacity is never rounded: the
// buffer holds exactly `capacity()` elements before the overflow policy is
// applied, and storage for exactly `capacity()` elements is allocated.
//
///Requirements on `VALUE`
///-----------------------
// The (template parameter) type `VALUE` must be destructible.  The methods
// that copy elements (the copy constructor, copy-assignment operator,
// `push_back(const VALUE&)`, `push_front(const VALUE&)`, the
// `initializer_list` constructor, and the free `swap` function when the two
// buffers use different allocators) require that `VALUE` be
// copy-insertable.  The methods taking a `bslmf::MovableRef<VALUE>` require
// that `VALUE` be move-insertable.  `emplace_back` and `emplace_front`
// require that `VALUE` be emplace-constructible from their arguments, and
// move-insertable unless the overflow policy is `e_SATURATE`.  Methods that
// may relocate the elements (`reserve`, and adding an element to a full
// buffer under the `e_GROW` policy) require that `VALUE` be move-insertable.
// `operator==` and `operator!=` require that `VALUE` be equality-comparable,
// and `print` (and `operator<<`) require that `VALUE` be supported by
// `bslim::Printer`.
//
// If `VALUE` is allocator-aware, each element is constructed using the
// allocator of the ring buffer.
//
///Exception Safety
///----------------
// Unless stated otherwise in the function-level documentation, the methods of
// `bdlc::RingBuffer` provide the strong exception-safety guarantee (see
// {`bsldoc_glossary`|Exception Safety}), provided that the destructor of
// `VALUE` does not throw.  In particular, a growing add operation and
// `reserve` leave the buffer unchanged if an exception is thrown, provided
// that the move constructor of `VALUE` does not throw or that `VALUE` is
// copy-insertable (elements are relocated using
// `bslmf::MovableRefUtil::move_if_noexcept`).  An add operation that evicts
// an element under the `e_OVERWRITE` policy provides only the basic
// guarantee: if constructing the new element throws, the evicted element has
// already been removed.  (`emplace_back` and `emplace_front` construct the new
// element in a temporary before evicting, so they leave the buffer unchanged
// if that construction throws, and provide the basic guarantee only if
// move-inserting the temporary throws.)
//
///Iterator, Pointer, and Reference Invalidation
///---------------------------------------------
// Any manipulator that adds or removes elements, or changes the capacity
// (including `clear`, `reserve`, `swap`, and assignment), invalidates all
// iterators into the buffer.  Pointers and references to elements remain
// valid, except for those referring to removed (e.g., popped or evicted)
// elements, and except when the operation reallocates the storage (`reserve`
// with a larger capacity, adding to a full buffer under the `e_GROW` policy,
// and assignment), in which case all pointers and references to elements are
// invalidated.
//
///Interface Differences with `bsl::deque`
///---------------------------------------
// `bdlc::RingBuffer` offers a deque-like interface restricted to the two
// ends: there is no `insert` or `erase` in the middle of the sequence, and no
// `resize`.  `push_back`, `push_front`, `emplace_back`, and `emplace_front`
// return an `int` status instead of `void` (or a reference), since an element
// may be rejected under the `e_SATURATE` policy.
// Allocator use follows BDE style (`bsl::allocator<>`), and the various
// allocator propagation attributes are not present.
//
///Thread Safety
///-------------
// `bdlc::RingBuffer` is *const* *thread-safe*: distinct objects may be
// accessed concurrently from different threads, and a single object may be
// accessed concurrently through `const` methods only.  See `bdlcc` for
// thread-safe containers.
//
///Performance
///-----------
// A `bdlc::RingBuffer` keeps its elements in one contiguous array, while
// `bsl::deque` keeps them in fixed-size blocks reached through a block map.
// The test driver's case -1 compares the two (built with `-O2` on an ARM64
// machine, for 16 to 1,048,576 elements):
//
// * As a FIFO queue in a steady state (push at the back, pop at the front),
//   a ring buffer of `int` takes about 3.5 ns per operation against about
//   5 ns for `bsl::deque`.  For `bsl::string` elements, the two are within
//   the measurement noise of each other (about 6 to 9 ns).
// * As a sliding window of the most recent N values, an `e_OVERWRITE` ring
//   buffer of `int` takes about 3.4 ns per addition, against about 9 ns for
//   `bsl::deque` with an explicit `pop_front`.  For `bsl::string`, the two
//   are within the measurement noise of each other (about 7 to 11 ns).
// * Reading an element by index takes about 0.45 ns for `int` (against
//   about 1.35 ns for `bsl::deque`), and about the same time for
//   `bsl::string`.
// * A ring buffer allocates exactly `capacity()` elements in one block: for
//   16 `int` values it allocates 64 bytes against 240 bytes for
//   `bsl::deque`, and about 7% less for large buffers.
//
// Use a `bdlc::RingBuffer` when the maximum size is known or bounded (a
// fixed-size history, a bounded queue, a sliding window), or when indexed
// access is frequent.  Prefer `bsl::deque` when references to elements must
// remain valid while the container grows, or when elements must be inserted
// or erased in the middle.
//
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
// bslma::TestAllocator oa("object", veryVeryVeryVerbose);
//
// bdlc::RingBuffer<int> latencies(
//                                4,
//                                bdlc::RingBufferOverflowPolicy::e_OVERWRITE,
//                                &oa);
//
// assert(0 == latencies.size());
// assert(4 == latencies.capacity());
// ```
// Then, we record six measurements.  Once the buffer is full, each new
// measurement evicts the oldest one:
// ```
// const int measurements[] = { 10, 20, 30, 40, 50, 60 };
//
// for (int i = 0; i < 6; ++i) {
//     int rc = latencies.push_back(measurements[i]);
//     assert(0 == rc);
// }
//
// assert(4 == latencies.size());
// assert(latencies.full());
// assert(30 == latencies.front());
// assert(60 == latencies.back());
// ```
// Next, we compute the moving average of the retained measurements:
// ```
// int sum = 0;
// for (bdlc::RingBuffer<int>::const_iterator it  = latencies.cbegin();
//                                            it != latencies.cend();
//                                          ++it) {
//     sum += *it;
// }
//
// assert(45 == sum / static_cast<int>(latencies.size()));
// ```
// Finally, note that no memory was allocated after the buffer was created:
// ```
// assert(1 == oa.numAllocations());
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
// bdlc::RingBuffer<bsl::string> pending(
//                                 2,
//                                 bdlc::RingBufferOverflowPolicy::e_SATURATE,
//                                 &oa);
// ```
// Then, we add three requests and observe that the third is rejected:
// ```
// assert(0 == pending.push_back("first"));
// assert(0 == pending.push_back("second"));
// assert(0 != pending.push_back("third"));
//
// assert(2 == pending.size());
// ```
// Finally, we handle the oldest request, which makes room for another one:
// ```
// assert("first" == pending.front());
// pending.pop_front();
//
// assert(0 == pending.push_back("third"));
// assert("second" == pending[0]);
// assert("third"  == pending[1]);
// ```

#include <bdlscm_version.h>

#include <bslalg_autoarraydestructor.h>
#include <bslalg_hasstliterators.h>
#include <bslalg_swaputil.h>

#include <bslim_printer.h>

#include <bslma_allocatorutil.h>
#include <bslma_bslallocator.h>
#include <bslma_constructionutil.h>
#include <bslma_deallocateobjectproctor.h>
#include <bslma_destructionutil.h>
#include <bslma_destructorguard.h>
#include <bslma_destructorproctor.h>
#include <bslma_usesbslmaallocator.h>

#include <bslmf_isbitwisemoveable.h>
#include <bslmf_movableref.h>
#include <bslmf_nestedtraitdeclaration.h>
#include <bslmf_util.h>    // 'forward(V)'

#include <bsls_assert.h>
#include <bsls_compilerfeatures.h>
#include <bsls_keyword.h>
#include <bsls_objectbuffer.h>
#include <bsls_util.h>     // 'forward<T>(V)', 'addressOf'

#include <bslstl_randomaccessiterator.h>

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
#include <bsl_initializer_list.h>
#endif
#include <bsl_cstddef.h>
#include <bsl_cstring.h>
#include <bsl_iterator.h>
#include <bsl_ostream.h>

#if BSLS_COMPILERFEATURES_SIMULATE_CPP11_FEATURES
// clang-format off
// Include version that can be compiled with C++03
// Generated on Tue Dec 01 21:12:04 2026
// Command line: sim_cpp11_features bdlc_ringbuffer.h

# define COMPILING_BDLC_RINGBUFFER_H
# include <bdlc_ringbuffer_cpp03.h>
# undef COMPILING_BDLC_RINGBUFFER_H

// clang-format on
#else

namespace BloombergLP {
namespace bdlc {

// FORWARD DECLARATIONS
template <class VALUE>
class RingBuffer;

template <class VALUE>
bool operator==(const RingBuffer<VALUE>& lhs, const RingBuffer<VALUE>& rhs);

template <class VALUE>
bool operator!=(const RingBuffer<VALUE>& lhs, const RingBuffer<VALUE>& rhs);

template <class VALUE>
void swap(RingBuffer<VALUE>& a, RingBuffer<VALUE>& b);

                       // ===============================
                       // struct RingBufferOverflowPolicy
                       // ===============================

/// This `struct` provides a namespace for enumerating the actions a
/// `RingBuffer` may take when an element is added to it while it is full.
/// See {Overflow Policy}.
struct RingBufferOverflowPolicy {

    // TYPES
    enum Enum {
        e_GROW,      // reallocate to a larger capacity, then add the element

        e_SATURATE,  // reject the new element and return non-zero status

        e_OVERWRITE  // evict the element at the opposite end, then add the
                     // new element
    };

    // CLASS METHODS

    /// Return the non-modifiable string representation corresponding to the
    /// specified enumeration `value`, if it exists, and a unique (error)
    /// string otherwise.  The string representation of `value` matches its
    /// corresponding enumerator name with the "e_" prefix elided.  For
    /// example:
    /// ```
    /// bsl::cout << RingBufferOverflowPolicy::toAscii(
    ///                            RingBufferOverflowPolicy::e_OVERWRITE);
    /// ```
    /// will print the following on standard output:
    /// ```
    /// OVERWRITE
    /// ```
    /// Note that specifying a `value` that does not match any of the
    /// enumerators will result in a string representation that is distinct
    /// from any of those corresponding to the enumerators, but is otherwise
    /// unspecified.
    static const char *toAscii(RingBufferOverflowPolicy::Enum value);
};

                        // ============================
                        // class RingBuffer_IteratorImp
                        // ============================

/// This component-private class provides the minimal operations required by
/// `bslstl::RandomAccessIterator` to implement the iterators of
/// `RingBuffer`.  An object of this class identifies an element by its
/// logical position (its distance from the front of the buffer), and
/// computes the physical slot of that element from a snapshot of the
/// storage, capacity, and front slot of the buffer taken at construction.
template <class VALUE>
class RingBuffer_IteratorImp {

    // DATA
    VALUE       *d_data_p;    // storage of the buffer (held, not owned)
    bsl::size_t  d_capacity;  // number of slots in `d_data_p`
    bsl::size_t  d_head;      // physical slot of the front element
    bsl::size_t  d_index;     // logical position of the referenced element

    // FRIENDS
    template <class OTHER>
    friend bool operator==(const RingBuffer_IteratorImp<OTHER>&,
                           const RingBuffer_IteratorImp<OTHER>&);

    template <class OTHER>
    friend bool operator<(const RingBuffer_IteratorImp<OTHER>&,
                          const RingBuffer_IteratorImp<OTHER>&);

    template <class OTHER>
    friend bsl::ptrdiff_t operator-(const RingBuffer_IteratorImp<OTHER>&,
                                    const RingBuffer_IteratorImp<OTHER>&);

  public:
    // CREATORS

    /// Create an iterator implementation that does not refer to any
    /// element.
    RingBuffer_IteratorImp();

    /// Create an iterator implementation referring to the element at the
    /// specified logical `index` of the ring buffer whose storage is the
    /// specified `data` array of the specified `capacity` slots and whose
    /// front element is in the specified `head` slot.  The behavior is
    /// undefined unless `head < capacity || 0 == capacity`.
    RingBuffer_IteratorImp(VALUE       *data,
                           bsl::size_t  capacity,
                           bsl::size_t  head,
                           bsl::size_t  index);

    //! RingBuffer_IteratorImp(const RingBuffer_IteratorImp&) = default;
    //! ~RingBuffer_IteratorImp() = default;

    // MANIPULATORS
    //! RingBuffer_IteratorImp& operator=(const RingBuffer_IteratorImp&) =
    //!                                                               default;

    /// Advance this object to refer to the next element.
    void operator++();

    /// Move this object to refer to the previous element.
    void operator--();

    /// Advance this object by the specified `offset` elements (moving it
    /// backward if `offset` is negative).
    void operator+=(bsl::ptrdiff_t offset);

    /// Move this object backward by the specified `offset` elements (moving
    /// it forward if `offset` is negative).
    void operator-=(bsl::ptrdiff_t offset);

    // ACCESSORS

    /// Return a reference providing modifiable access to the element
    /// referred to by this object.  The behavior is undefined unless this
    /// object refers to an element of a ring buffer.
    VALUE& operator*() const;
};

/// Return `true` if the specified `lhs` and `rhs` refer to the same
/// position in the same ring buffer, and `false` otherwise.
template <class VALUE>
bool operator==(const RingBuffer_IteratorImp<VALUE>& lhs,
                const RingBuffer_IteratorImp<VALUE>& rhs);

/// Return `true` if the specified `lhs` refers to a position before the
/// position referred to by the specified `rhs`, and `false` otherwise.  The
/// behavior is undefined unless `lhs` and `rhs` refer to the same ring
/// buffer.
template <class VALUE>
bool operator<(const RingBuffer_IteratorImp<VALUE>& lhs,
               const RingBuffer_IteratorImp<VALUE>& rhs);

/// Return the number of elements from the position referred to by the
/// specified `rhs` to the position referred to by the specified `lhs`.  The
/// behavior is undefined unless `lhs` and `rhs` refer to the same ring
/// buffer.
template <class VALUE>
bsl::ptrdiff_t operator-(const RingBuffer_IteratorImp<VALUE>& lhs,
                         const RingBuffer_IteratorImp<VALUE>& rhs);

                              // ================
                              // class RingBuffer
                              // ================

/// This class template implements a value-semantic container holding a
/// sequence of objects of the (template parameter) type `VALUE` in a
/// contiguous circular buffer, supporting constant-time addition and removal
/// at both ends and constant-time random access.  The action taken when an
/// element is added to a full buffer is determined by the overflow policy
/// of the buffer.  See {Overflow Policy} and {Requirements on `VALUE`}.
template <class VALUE>
class RingBuffer {

  public:
    // PUBLIC TYPES
    typedef VALUE                                       value_type;
    typedef bsl::size_t                                 size_type;
    typedef bsl::ptrdiff_t                              difference_type;
    typedef value_type&                                 reference;
    typedef const value_type&                           const_reference;
    typedef value_type                                 *pointer;
    typedef const value_type                           *const_pointer;
    typedef bsl::allocator<>                            allocator_type;

    typedef bslstl::RandomAccessIterator<VALUE,
                                         RingBuffer_IteratorImp<VALUE> >
                                                        iterator;
    typedef bslstl::RandomAccessIterator<const VALUE,
                                         RingBuffer_IteratorImp<VALUE> >
                                                        const_iterator;
    typedef bsl::reverse_iterator<iterator>             reverse_iterator;
    typedef bsl::reverse_iterator<const_iterator>       const_reverse_iterator;

  private:
    // PRIVATE TYPES
    typedef bslmf::MovableRefUtil                       MoveUtil;
    typedef RingBuffer_IteratorImp<VALUE>               IteratorImp;

    // DATA
    VALUE                          *d_data_p;     // storage for
                                                  // `d_capacity` elements
                                                  // (owned; null if
                                                  // `0 == d_capacity`)

    size_type                       d_capacity;   // number of slots in
                                                  // `d_data_p`

    size_type                       d_head;       // physical slot of the
                                                  // front element (0 if
                                                  // `0 == d_capacity`)

    size_type                       d_size;       // number of elements

    RingBufferOverflowPolicy::Enum  d_policy;     // action taken when adding
                                                  // to a full buffer

    allocator_type                  d_allocator;  // allocator used to supply
                                                  // memory (held, not owned)

    // FRIENDS
    friend bool operator==<>(const RingBuffer&, const RingBuffer&);

    // PRIVATE CLASS METHODS

    /// Return the address of a newly allocated array of storage for the
    /// specified `capacity` objects of type `VALUE`, using the specified
    /// `allocator`, or a null pointer if `0 == capacity`.
    static VALUE *allocateStorage(const allocator_type& allocator,
                                  size_type             capacity);

    // PRIVATE MANIPULATORS

#if !BSLS_COMPILERFEATURES_SIMULATE_CPP11_FEATURES
    /// Add a new element, constructed by forwarding the allocator of this
    /// buffer (if `VALUE` is allocator-aware) and the specified (variable
    /// number of) `arguments` to the corresponding constructor of `VALUE`,
    /// at the back of this buffer if the specified `atBack` is `true`, and
    /// at the front otherwise.  The behavior is undefined unless
    /// `size() < capacity()`.
    template <class... ARGS>
    void constructAtEnd(bool atBack, ARGS&&... arguments);
#endif

    /// Destroy all elements of this buffer and deallocate its storage.
    /// Note that this method leaves this object in an invalid state.
    void destroyAndDeallocate();

#if !BSLS_COMPILERFEATURES_SIMULATE_CPP11_FEATURES
    /// Add a new element, constructed by forwarding the allocator of this
    /// buffer (if `VALUE` is allocator-aware) and the specified (variable
    /// number of) `arguments` to the corresponding constructor of `VALUE`,
    /// at the back of this buffer if the specified `atBack` is `true`, and
    /// at the front otherwise, applying the overflow policy of this buffer
    /// if it is full.  Return 0 if the element was added, and a non-zero
    /// value otherwise.  Note that `arguments` may refer to any element of
    /// this buffer, including the one that would be evicted: under the
    /// `e_OVERWRITE` policy, the new element is first constructed in a
    /// temporary, which is then move-inserted after the eviction.
    template <class... ARGS>
    int emplaceImp(bool atBack, ARGS&&... arguments);

    /// Reallocate the storage of this buffer to twice its capacity (or to a
    /// capacity of 1 if `0 == capacity()`), and add a new element,
    /// constructed by forwarding the allocator of this buffer (if `VALUE`
    /// is allocator-aware) and the specified (variable number of)
    /// `arguments` to the corresponding constructor of `VALUE`, at the back
    /// of this buffer if the specified `atBack` is `true`, and at the front
    /// otherwise.  If an exception is thrown, this buffer is unchanged.
    /// The behavior is undefined unless `full()`.
    template <class... ARGS>
    void growAndAdd(bool atBack, ARGS&&... arguments);
#endif

    /// Add a new element, constructed from the specified `argument`, at the
    /// back of this buffer if the specified `atBack` is `true`, and at the
    /// front otherwise, applying the overflow policy of this buffer if it is
    /// full.  Return 0 if the element was added, and a non-zero value
    /// otherwise.  The behavior is undefined unless `argument` does not
    /// refer to the element that would be evicted (see `rotateIfEvicted`).
    template <class ARG>
    int pushImp(bool atBack, BSLS_COMPILERFEATURES_FORWARD_REF(ARG) argument);

    /// Relocate, in order from front to back, the elements of this buffer
    /// to the uninitialized array at the specified `destination`, which must
    /// have room for at least `size()` elements.  On return, the storage of
    /// this buffer holds no live objects, but the other data members are
    /// unchanged (so that this object is in an invalid state until the
    /// caller adopts `destination`).  If an exception is thrown, no objects
    /// are live in `destination` and this buffer is unchanged.
    void relocateElements(VALUE *destination);

    /// If the overflow policy of this buffer is `e_OVERWRITE`, `full()` is
    /// `true`, `0 < size()`, and the specified `address` is the address of
    /// the element that an add operation would evict (the front element if
    /// the specified `atBack` is `true`, and the back element otherwise),
    /// rotate this buffer by one position so that the element becomes the
    /// newly added element (at the back if `atBack` is `true`, and at the
    /// front otherwise), and return `true`; otherwise, return `false` with
    /// no effect.  Note that adding a copy of the element to be evicted is
    /// equivalent to this rotation.
    bool rotateIfEvicted(const VALUE *address, bool atBack);

    // PRIVATE ACCESSORS

    /// Return the physical slot of the element at the specified logical
    /// `index`.  The behavior is undefined unless `index < capacity()`.
    size_type physicalIndex(size_type index) const;

  public:
    // TRAITS
    BSLMF_NESTED_TRAIT_DECLARATION(RingBuffer, bslma::UsesBslmaAllocator);
    BSLMF_NESTED_TRAIT_DECLARATION(RingBuffer, bslmf::IsBitwiseMoveable);
    BSLMF_NESTED_TRAIT_DECLARATION(RingBuffer, bslalg::HasStlIterators);

    // CREATORS

    /// Create an empty ring buffer having a capacity of 0 and the `e_GROW`
    /// overflow policy.  Optionally specify an `allocator` (e.g., the
    /// address of a `bslma::Allocator` object) to supply memory; otherwise,
    /// the default allocator is used.  No memory is allocated.
    RingBuffer();
    explicit RingBuffer(const allocator_type& allocator);

    /// Create an empty ring buffer having the specified `capacity` and the
    /// specified overflow `policy`.  Optionally specify an `allocator`
    /// (e.g., the address of a `bslma::Allocator` object) to supply memory;
    /// otherwise, the default allocator is used.  Storage for exactly
    /// `capacity` elements is allocated (no memory is allocated if
    /// `0 == capacity`).
    RingBuffer(size_type                      capacity,
               RingBufferOverflowPolicy::Enum policy,
               const allocator_type&          allocator = allocator_type());

    /// Create a ring buffer having the same value, capacity, and overflow
    /// policy as the specified `original` object.  Optionally specify an
    /// `allocator` (e.g., the address of a `bslma::Allocator` object) to
    /// supply memory; otherwise, the default allocator is used.  This
    /// method requires that `VALUE` be copy-insertable.
    RingBuffer(const RingBuffer&     original,
               const allocator_type& allocator = allocator_type());

    /// Create a ring buffer having the same value, capacity, overflow
    /// policy, and allocator as the specified `original` object.  The
    /// contents of `original` are moved (in constant time) to the new
    /// object, `original` is left empty with a capacity of 0 (and its
    /// overflow policy unchanged), and no exceptions will be thrown.
    RingBuffer(bslmf::MovableRef<RingBuffer> original) BSLS_KEYWORD_NOEXCEPT;

    /// Create a ring buffer having the same value, capacity, and overflow
    /// policy as the specified `original` object, using the specified
    /// `allocator` (e.g., the address of a `bslma::Allocator` object) to
    /// supply memory.  If `allocator == original.get_allocator()`, the
    /// contents of `original` are moved (in constant time) to the new
    /// object, `original` is left empty with a capacity of 0, and no
    /// exceptions will be thrown; otherwise, each element of `original` is
    /// move-inserted into the new object, and `original` is left in a valid
    /// state having the same size (holding moved-from elements).  This
    /// method requires that `VALUE` be move-insertable.
    RingBuffer(bslmf::MovableRef<RingBuffer> original,
               const allocator_type&         allocator);

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
    /// Create a ring buffer holding, in order, copies of the elements of
    /// the specified `values`, having a capacity of `values.size()` and the
    /// `e_GROW` overflow policy.  Optionally specify an `allocator` (e.g.,
    /// the address of a `bslma::Allocator` object) to supply memory;
    /// otherwise, the default allocator is used.  This method requires that
    /// `VALUE` be copy-insertable.
    RingBuffer(bsl::initializer_list<VALUE> values,
               const allocator_type&        allocator = allocator_type());
#endif

    /// Destroy this object and each of its elements.
    ~RingBuffer();

    // MANIPULATORS

    /// Assign to this object the value, capacity, and overflow policy of
    /// the specified `rhs` object, and return a reference providing
    /// modifiable access to this object.  This method requires that `VALUE`
    /// be copy-insertable.
    RingBuffer& operator=(const RingBuffer& rhs);

    /// Assign to this object the value, capacity, and overflow policy of
    /// the specified `rhs` object, and return a reference providing
    /// modifiable access to this object.  If
    /// `get_allocator() == rhs.get_allocator()`, the contents of `rhs` are
    /// moved (in constant time) to this object, and `rhs` is left empty
    /// with a capacity of 0; otherwise, each element of `rhs` is
    /// move-inserted into this object, and `rhs` is left in a valid state.
    /// This method requires that `VALUE` be move-insertable.
    RingBuffer& operator=(bslmf::MovableRef<RingBuffer> rhs);

    /// Return a reference providing modifiable access to the element at the
    /// specified `index` (counting from the front, which is at index 0).
    /// The behavior is undefined unless `index < size()`.
    reference operator[](size_type index);

    /// Return a reference providing modifiable access to the last element
    /// of this buffer.  The behavior is undefined unless `!empty()`.
    reference back();

    /// Return an iterator providing modifiable access to the first element
    /// of this buffer, or the past-the-end iterator if this buffer is empty.
    iterator begin();

    /// Remove all elements from this buffer.  Note that the capacity and
    /// the overflow policy are unchanged, and no memory is deallocated.
    void clear();

#if !BSLS_COMPILERFEATURES_SIMULATE_CPP11_FEATURES
    /// Add a new element as the last element of this buffer, constructed
    /// in place by forwarding the allocator of this buffer (if `VALUE` is
    /// allocator-aware) and the specified (variable number of) `arguments`
    /// to the corresponding constructor of `VALUE`, applying the overflow
    /// policy of this buffer if it is full (see {Overflow Policy}).  Return
    /// 0 if the element was added, and a non-zero value otherwise (in which
    /// case this method has no effect).  If the element is added by
    /// evicting the front element under the `e_OVERWRITE` policy, the new
    /// element is first constructed in a temporary object, then
    /// move-inserted once the front element has been removed; this method
    /// then provides the strong exception-safety guarantee if constructing
    /// the temporary throws, and the basic guarantee if move-inserting it
    /// throws.  This method requires that `VALUE` be emplace-constructible
    /// from `arguments`, and move-insertable unless the policy is
    /// `e_SATURATE`.  Note that `arguments` may refer to an element of this
    /// buffer, including the element to be evicted.
    template <class... ARGS>
    int emplace_back(ARGS&&... arguments);

    /// Add a new element as the first element of this buffer, constructed
    /// in place by forwarding the allocator of this buffer (if `VALUE` is
    /// allocator-aware) and the specified (variable number of) `arguments`
    /// to the corresponding constructor of `VALUE`, applying the overflow
    /// policy of this buffer if it is full (see {Overflow Policy}).  Return
    /// 0 if the element was added, and a non-zero value otherwise (in which
    /// case this method has no effect).  If the element is added by
    /// evicting the back element under the `e_OVERWRITE` policy, the new
    /// element is first constructed in a temporary object, then
    /// move-inserted once the back element has been removed; this method
    /// then provides the strong exception-safety guarantee if constructing
    /// the temporary throws, and the basic guarantee if move-inserting it
    /// throws.  This method requires that `VALUE` be emplace-constructible
    /// from `arguments`, and move-insertable unless the policy is
    /// `e_SATURATE`.  Note that `arguments` may refer to an element of this
    /// buffer, including the element to be evicted.
    template <class... ARGS>
    int emplace_front(ARGS&&... arguments);
#endif

    /// Return the past-the-end iterator providing modifiable access to the
    /// elements of this buffer.
    iterator end();

    /// Return a reference providing modifiable access to the first element
    /// of this buffer.  The behavior is undefined unless `!empty()`.
    reference front();

    /// Destroy and remove the last element of this buffer.  The behavior is
    /// undefined unless `!empty()`.
    void pop_back();

    /// Destroy and remove the first element of this buffer.  The behavior
    /// is undefined unless `!empty()`.
    void pop_front();

    /// Add a copy of the specified `value` as the new last element of this
    /// buffer, applying the overflow policy of this buffer if it is full
    /// (see {Overflow Policy}).  Return 0 if the element was added, and a
    /// non-zero value otherwise (in which case this method has no effect).
    /// This method requires that `VALUE` be copy-insertable.  Note that
    /// `value` may refer to an element of this buffer.
    int push_back(const VALUE& value);

    /// Add the specified `value` as the new last element of this buffer by
    /// move-inserting it, applying the overflow policy of this buffer if it
    /// is full (see {Overflow Policy}).  Return 0 if the element was added,
    /// and a non-zero value otherwise (in which case `value` is unchanged).
    /// `value` is left in a valid but unspecified state if it was added.
    /// This method requires that `VALUE` be move-insertable.
    int push_back(bslmf::MovableRef<VALUE> value);

    /// Add a copy of the specified `value` as the new first element of this
    /// buffer, applying the overflow policy of this buffer if it is full
    /// (see {Overflow Policy}).  Return 0 if the element was added, and a
    /// non-zero value otherwise (in which case this method has no effect).
    /// This method requires that `VALUE` be copy-insertable.  Note that
    /// `value` may refer to an element of this buffer.
    int push_front(const VALUE& value);

    /// Add the specified `value` as the new first element of this buffer by
    /// move-inserting it, applying the overflow policy of this buffer if it
    /// is full (see {Overflow Policy}).  Return 0 if the element was added,
    /// and a non-zero value otherwise (in which case `value` is unchanged).
    /// `value` is left in a valid but unspecified state if it was added.
    /// This method requires that `VALUE` be move-insertable.
    int push_front(bslmf::MovableRef<VALUE> value);

    /// Return a reverse iterator providing modifiable access to the last
    /// element of this buffer, or the past-the-end reverse iterator if this
    /// buffer is empty.
    reverse_iterator rbegin();

    /// Return the past-the-end reverse iterator providing modifiable access
    /// to the elements of this buffer in reverse order.
    reverse_iterator rend();

    /// Change the capacity of this buffer to the specified `newCapacity` if
    /// `capacity() < newCapacity`; otherwise, this method has no effect.
    /// Note that this method applies to every overflow policy; for the
    /// `e_SATURATE` and `e_OVERWRITE` policies, it raises the number of
    /// elements the buffer holds before the overflow policy applies.  This
    /// method requires that `VALUE` be move-insertable.
    void reserve(size_type newCapacity);

    /// Exchange the value, capacity, and overflow policy of this object
    /// with those of the specified `other` object.  This method provides
    /// the no-throw exception-safety guarantee.  The behavior is undefined
    /// unless `get_allocator() == other.get_allocator()`.
    void swap(RingBuffer& other);

    // ACCESSORS

    /// Return a reference providing non-modifiable access to the element at
    /// the specified `index` (counting from the front, which is at index
    /// 0).  The behavior is undefined unless `index < size()`.
    const_reference operator[](size_type index) const;

    /// Return a reference providing non-modifiable access to the last
    /// element of this buffer.  The behavior is undefined unless
    /// `!empty()`.
    const_reference back() const;

    /// Return an iterator providing non-modifiable access to the first
    /// element of this buffer, or the past-the-end iterator if this buffer
    /// is empty.
    const_iterator begin() const;
    const_iterator cbegin() const;

    /// Return the number of elements this buffer can hold before its
    /// overflow policy is applied.
    size_type capacity() const;

    /// Return the past-the-end iterator providing non-modifiable access to
    /// the elements of this buffer.
    const_iterator cend() const;
    const_iterator end() const;

    /// Return a reverse iterator providing non-modifiable access to the
    /// last element of this buffer, or the past-the-end reverse iterator if
    /// this buffer is empty.
    const_reverse_iterator crbegin() const;
    const_reverse_iterator rbegin() const;

    /// Return the past-the-end reverse iterator providing non-modifiable
    /// access to the elements of this buffer in reverse order.
    const_reverse_iterator crend() const;
    const_reverse_iterator rend() const;

    /// Return `true` if this buffer has no elements, and `false` otherwise.
    bool empty() const;

    /// Return a reference providing non-modifiable access to the first
    /// element of this buffer.  The behavior is undefined unless
    /// `!empty()`.
    const_reference front() const;

    /// Return `true` if `size() == capacity()`, and `false` otherwise.
    /// Note that adding an element to a full buffer applies its overflow
    /// policy.
    bool full() const;

    /// Return the allocator used by this buffer to supply memory.
    allocator_type get_allocator() const;

    /// Return the overflow policy of this buffer.
    RingBufferOverflowPolicy::Enum overflowPolicy() const;

    /// Write the value of this object to the specified output `stream` in
    /// a human-readable format, and return a reference to `stream`.
    /// Optionally specify an initial indentation `level`, whose absolute
    /// value is incremented recursively for nested objects.  If `level` is
    /// specified, optionally specify `spacesPerLevel`, whose absolute value
    /// indicates the number of spaces per indentation level for this and
    /// all of its nested objects.  If `level` is negative, suppress
    /// indentation of the first line.  If `spacesPerLevel` is negative,
    /// format the entire output on one line, suppressing all but the
    /// initial indentation (as governed by `level`).  If `stream` is not
    /// valid on entry, this operation has no effect.  Note that the format
    /// is not fully specified, and can change without notice.
    bsl::ostream& print(bsl::ostream& stream,
                        int           level          = 0,
                        int           spacesPerLevel = 4) const;

    /// Return the number of elements in this buffer.
    size_type size() const;
};

// FREE OPERATORS

/// Return `true` if the specified `lhs` and `rhs` objects have the same
/// value, and `false` otherwise.  Two `RingBuffer` objects have the same
/// value if they have the same size, and each element of `lhs` compares
/// equal (using `operator==`) to the element of `rhs` at the same index.
/// Note that the capacity and overflow policy are not compared.  This
/// method requires that `VALUE` be equality-comparable.
template <class VALUE>
bool operator==(const RingBuffer<VALUE>& lhs, const RingBuffer<VALUE>& rhs);

/// Return `true` if the specified `lhs` and `rhs` objects do not have the
/// same value, and `false` otherwise.  Two `RingBuffer` objects do not have
/// the same value if they do not have the same size, or if any element of
/// `lhs` does not compare equal to the element of `rhs` at the same index.
/// This method requires that `VALUE` be equality-comparable.
template <class VALUE>
bool operator!=(const RingBuffer<VALUE>& lhs, const RingBuffer<VALUE>& rhs);

/// Write the value of the specified `buffer` to the specified output
/// `stream` in a single-line format, and return a reference providing
/// modifiable access to `stream`.  If `stream` is not valid on entry, this
/// operation has no effect.  Note that this human-readable format is not
/// fully specified and can change without notice.
template <class VALUE>
bsl::ostream& operator<<(bsl::ostream&            stream,
                         const RingBuffer<VALUE>& buffer);

// FREE FUNCTIONS

/// Exchange the value, capacity, and overflow policy of the specified `a`
/// object with those of the specified `b` object.  If
/// `a.get_allocator() == b.get_allocator()`, this function provides the
/// no-throw exception-safety guarantee; otherwise, it makes copies of `a`
/// and `b` using each other's allocators, provides the basic guarantee, and
/// requires that `VALUE` be copy-insertable.
template <class VALUE>
void swap(RingBuffer<VALUE>& a, RingBuffer<VALUE>& b);

// ============================================================================
//                             INLINE DEFINITIONS
// ============================================================================

                        // ----------------------------
                        // class RingBuffer_IteratorImp
                        // ----------------------------

// CREATORS
template <class VALUE>
inline
RingBuffer_IteratorImp<VALUE>::RingBuffer_IteratorImp()
: d_data_p(0)
, d_capacity(0)
, d_head(0)
, d_index(0)
{
}

template <class VALUE>
inline
RingBuffer_IteratorImp<VALUE>::RingBuffer_IteratorImp(VALUE       *data,
                                                      bsl::size_t  capacity,
                                                      bsl::size_t  head,
                                                      bsl::size_t  index)
: d_data_p(data)
, d_capacity(capacity)
, d_head(head)
, d_index(index)
{
    BSLS_ASSERT_SAFE(head < capacity || 0 == capacity);
}

// MANIPULATORS
template <class VALUE>
inline
void RingBuffer_IteratorImp<VALUE>::operator++()
{
    ++d_index;
}

template <class VALUE>
inline
void RingBuffer_IteratorImp<VALUE>::operator--()
{
    --d_index;
}

template <class VALUE>
inline
void RingBuffer_IteratorImp<VALUE>::operator+=(bsl::ptrdiff_t offset)
{
    d_index += static_cast<bsl::size_t>(offset);
}

template <class VALUE>
inline
void RingBuffer_IteratorImp<VALUE>::operator-=(bsl::ptrdiff_t offset)
{
    d_index -= static_cast<bsl::size_t>(offset);
}

// ACCESSORS
template <class VALUE>
inline
VALUE& RingBuffer_IteratorImp<VALUE>::operator*() const
{
    BSLS_ASSERT_SAFE(d_index < d_capacity);

    bsl::size_t slot = d_head + d_index;
    if (slot >= d_capacity) {
        slot -= d_capacity;
    }
    return d_data_p[slot];
}

}  // close package namespace

// FREE OPERATORS
template <class VALUE>
inline
bool bdlc::operator==(const RingBuffer_IteratorImp<VALUE>& lhs,
                      const RingBuffer_IteratorImp<VALUE>& rhs)
{
    return lhs.d_data_p == rhs.d_data_p && lhs.d_index == rhs.d_index;
}

template <class VALUE>
inline
bool bdlc::operator<(const RingBuffer_IteratorImp<VALUE>& lhs,
                     const RingBuffer_IteratorImp<VALUE>& rhs)
{
    BSLS_ASSERT_SAFE(lhs.d_data_p == rhs.d_data_p);

    return lhs.d_index < rhs.d_index;
}

template <class VALUE>
inline
bsl::ptrdiff_t bdlc::operator-(const RingBuffer_IteratorImp<VALUE>& lhs,
                               const RingBuffer_IteratorImp<VALUE>& rhs)
{
    BSLS_ASSERT_SAFE(lhs.d_data_p == rhs.d_data_p);

    return static_cast<bsl::ptrdiff_t>(lhs.d_index - rhs.d_index);
}

namespace bdlc {

                              // ----------------
                              // class RingBuffer
                              // ----------------

// PRIVATE CLASS METHODS
template <class VALUE>
inline
VALUE *RingBuffer<VALUE>::allocateStorage(const allocator_type& allocator,
                                          size_type             capacity)
{
    if (0 == capacity) {
        return 0;                                                     // RETURN
    }
    return bslma::AllocatorUtil::allocateObject<VALUE>(allocator, capacity);
}

// PRIVATE MANIPULATORS
#if !BSLS_COMPILERFEATURES_SIMULATE_CPP11_FEATURES
template <class VALUE>
template <class... ARGS>
inline
void RingBuffer<VALUE>::constructAtEnd(bool atBack, ARGS&&... arguments)
{
    BSLS_ASSERT_SAFE(d_size < d_capacity);

    if (atBack) {
        bslma::ConstructionUtil::construct(
                            d_data_p + physicalIndex(d_size),
                            d_allocator,
                            BSLS_COMPILERFEATURES_FORWARD(ARGS, arguments)...);
    }
    else {
        const size_type slot = 0 == d_head ? d_capacity - 1 : d_head - 1;

        bslma::ConstructionUtil::construct(
                            d_data_p + slot,
                            d_allocator,
                            BSLS_COMPILERFEATURES_FORWARD(ARGS, arguments)...);
        d_head = slot;
    }
    ++d_size;
}
#endif

template <class VALUE>
void RingBuffer<VALUE>::destroyAndDeallocate()
{
    for (size_type i = 0; i < d_size; ++i) {
        bslma::DestructionUtil::destroy(d_data_p + physicalIndex(i));
    }
    if (d_data_p) {
        bslma::AllocatorUtil::deallocateObject(d_allocator,
                                               d_data_p,
                                               d_capacity);
    }
}

#if !BSLS_COMPILERFEATURES_SIMULATE_CPP11_FEATURES
template <class VALUE>
template <class... ARGS>
int RingBuffer<VALUE>::emplaceImp(bool atBack, ARGS&&... arguments)
{
    if (d_size < d_capacity) {
        constructAtEnd(atBack,
                       BSLS_COMPILERFEATURES_FORWARD(ARGS, arguments)...);
        return 0;                                                     // RETURN
    }

    switch (d_policy) {
      case RingBufferOverflowPolicy::e_GROW: {
        growAndAdd(atBack, BSLS_COMPILERFEATURES_FORWARD(ARGS, arguments)...);
      } break;
      case RingBufferOverflowPolicy::e_OVERWRITE: {
        if (0 == d_capacity) {
            return 1;                                                 // RETURN
        }

        // `arguments` may refer to the element to be evicted, so construct
        // the new element before evicting.

        bsls::ObjectBuffer<VALUE> temp;
        bslma::ConstructionUtil::construct(
                            temp.address(),
                            d_allocator,
                            BSLS_COMPILERFEATURES_FORWARD(ARGS, arguments)...);
        bslma::DestructorGuard<VALUE> tempGuard(temp.address());

        if (atBack) {
            pop_front();
        }
        else {
            pop_back();
        }
        constructAtEnd(atBack, MoveUtil::move(temp.object()));
      } break;
      default: {
        BSLS_ASSERT(RingBufferOverflowPolicy::e_SATURATE == d_policy);

        return 1;                                                     // RETURN
      }
    }
    return 0;
}

template <class VALUE>
template <class... ARGS>
void RingBuffer<VALUE>::growAndAdd(bool atBack, ARGS&&... arguments)
{
    BSLS_ASSERT_SAFE(d_size == d_capacity);

    const size_type newCapacity = 0 == d_capacity ? 1 : 2 * d_capacity;

    VALUE *newData = allocateStorage(d_allocator, newCapacity);

    bslma::DeallocateObjectProctor<allocator_type, VALUE> deallocator(
                                                                 d_allocator,
                                                                 newData,
                                                                 newCapacity);

    // Construct the new element first, as `arguments` may refer to an element
    // of this buffer.

    VALUE *newElement = newData + (atBack ? d_size : 0);

    bslma::ConstructionUtil::construct(
                            newElement,
                            d_allocator,
                            BSLS_COMPILERFEATURES_FORWARD(ARGS, arguments)...);

    bslma::DestructorProctor<VALUE> elementGuard(newElement);

    relocateElements(newData + (atBack ? 0 : 1));

    elementGuard.release();
    deallocator.release();

    if (d_data_p) {
        bslma::AllocatorUtil::deallocateObject(d_allocator,
                                               d_data_p,
                                               d_capacity);
    }

    d_data_p   = newData;
    d_capacity = newCapacity;
    d_head     = 0;
    ++d_size;
}
#endif

template <class VALUE>
template <class ARG>
int RingBuffer<VALUE>::pushImp(bool                                   atBack,
                               BSLS_COMPILERFEATURES_FORWARD_REF(ARG) argument)
{
    if (d_size < d_capacity) {
        constructAtEnd(atBack, BSLS_COMPILERFEATURES_FORWARD(ARG, argument));
        return 0;                                                     // RETURN
    }

    switch (d_policy) {
      case RingBufferOverflowPolicy::e_GROW: {
        growAndAdd(atBack, BSLS_COMPILERFEATURES_FORWARD(ARG, argument));
      } break;
      case RingBufferOverflowPolicy::e_OVERWRITE: {
        if (0 == d_capacity) {
            return 1;                                                 // RETURN
        }
        if (atBack) {
            pop_front();
        }
        else {
            pop_back();
        }
        constructAtEnd(atBack, BSLS_COMPILERFEATURES_FORWARD(ARG, argument));
      } break;
      default: {
        BSLS_ASSERT(RingBufferOverflowPolicy::e_SATURATE == d_policy);

        return 1;                                                     // RETURN
      }
    }
    return 0;
}

template <class VALUE>
void RingBuffer<VALUE>::relocateElements(VALUE *destination)
{
    if (0 == d_size) {
        return;                                                       // RETURN
    }

    if (bslmf::IsBitwiseMoveable<VALUE>::value) {
        size_type firstPart = d_capacity - d_head;
        if (firstPart > d_size) {
            firstPart = d_size;
        }
        bsl::memcpy(static_cast<void *>(destination),
                    static_cast<const void *>(d_data_p + d_head),
                    firstPart * sizeof(VALUE));
        if (firstPart < d_size) {
            bsl::memcpy(static_cast<void *>(destination + firstPart),
                        static_cast<const void *>(d_data_p),
                        (d_size - firstPart) * sizeof(VALUE));
        }
        return;                                                       // RETURN
    }

    bslalg::AutoArrayDestructor<VALUE, allocator_type> guard(destination,
                                                             destination,
                                                             d_allocator);
    for (size_type i = 0; i < d_size; ++i) {
        bslma::ConstructionUtil::construct(
                     destination + i,
                     d_allocator,
                     MoveUtil::move_if_noexcept(d_data_p[physicalIndex(i)]));
        guard.moveEnd();
    }
    guard.release();

    for (size_type i = 0; i < d_size; ++i) {
        bslma::DestructionUtil::destroy(d_data_p + physicalIndex(i));
    }
}

template <class VALUE>
bool RingBuffer<VALUE>::rotateIfEvicted(const VALUE *address, bool atBack)
{
    if (RingBufferOverflowPolicy::e_OVERWRITE != d_policy
     || d_size != d_capacity
     || 0 == d_size) {
        return false;                                                 // RETURN
    }

    if (atBack) {
        if (address != d_data_p + d_head) {
            return false;                                             // RETURN
        }
        d_head = physicalIndex(1 == d_capacity ? 0 : 1);
    }
    else {
        const size_type backSlot = physicalIndex(d_size - 1);
        if (address != d_data_p + backSlot) {
            return false;                                             // RETURN
        }
        d_head = backSlot;
    }
    return true;
}

// PRIVATE ACCESSORS
template <class VALUE>
inline
typename RingBuffer<VALUE>::size_type
RingBuffer<VALUE>::physicalIndex(size_type index) const
{
    BSLS_ASSERT_SAFE(index < d_capacity);

    size_type slot = d_head + index;
    if (slot >= d_capacity) {
        slot -= d_capacity;
    }
    return slot;
}

// CREATORS
template <class VALUE>
inline
RingBuffer<VALUE>::RingBuffer()
: d_data_p(0)
, d_capacity(0)
, d_head(0)
, d_size(0)
, d_policy(RingBufferOverflowPolicy::e_GROW)
, d_allocator()
{
}

template <class VALUE>
inline
RingBuffer<VALUE>::RingBuffer(const allocator_type& allocator)
: d_data_p(0)
, d_capacity(0)
, d_head(0)
, d_size(0)
, d_policy(RingBufferOverflowPolicy::e_GROW)
, d_allocator(allocator)
{
}

template <class VALUE>
inline
RingBuffer<VALUE>::RingBuffer(size_type                      capacity,
                              RingBufferOverflowPolicy::Enum policy,
                              const allocator_type&          allocator)
: d_data_p(allocateStorage(allocator, capacity))
, d_capacity(capacity)
, d_head(0)
, d_size(0)
, d_policy(policy)
, d_allocator(allocator)
{
}

template <class VALUE>
RingBuffer<VALUE>::RingBuffer(const RingBuffer&     original,
                              const allocator_type& allocator)
: d_data_p(allocateStorage(allocator, original.d_capacity))
, d_capacity(original.d_capacity)
, d_head(0)
, d_size(0)
, d_policy(original.d_policy)
, d_allocator(allocator)
{
    bslma::DeallocateObjectProctor<allocator_type, VALUE> deallocator(
                                                                 d_allocator,
                                                                 d_data_p,
                                                                 d_capacity);

    bslalg::AutoArrayDestructor<VALUE, allocator_type> guard(d_data_p,
                                                             d_data_p,
                                                             d_allocator);
    for (size_type i = 0; i < original.d_size; ++i) {
        bslma::ConstructionUtil::construct(d_data_p + i,
                                           d_allocator,
                                           original[i]);
        guard.moveEnd();
    }
    guard.release();
    deallocator.release();

    d_size = original.d_size;
}

template <class VALUE>
inline
RingBuffer<VALUE>::RingBuffer(bslmf::MovableRef<RingBuffer> original)
                                                          BSLS_KEYWORD_NOEXCEPT
: d_data_p(MoveUtil::access(original).d_data_p)
, d_capacity(MoveUtil::access(original).d_capacity)
, d_head(MoveUtil::access(original).d_head)
, d_size(MoveUtil::access(original).d_size)
, d_policy(MoveUtil::access(original).d_policy)
, d_allocator(MoveUtil::access(original).d_allocator)
{
    RingBuffer& lvalue = original;

    lvalue.d_data_p   = 0;
    lvalue.d_capacity = 0;
    lvalue.d_head     = 0;
    lvalue.d_size     = 0;
}

template <class VALUE>
RingBuffer<VALUE>::RingBuffer(bslmf::MovableRef<RingBuffer> original,
                              const allocator_type&         allocator)
: d_data_p(0)
, d_capacity(0)
, d_head(0)
, d_size(0)
, d_policy(MoveUtil::access(original).d_policy)
, d_allocator(allocator)
{
    RingBuffer& lvalue = original;

    if (allocator == lvalue.d_allocator) {
        d_data_p   = lvalue.d_data_p;
        d_capacity = lvalue.d_capacity;
        d_head     = lvalue.d_head;
        d_size     = lvalue.d_size;

        lvalue.d_data_p   = 0;
        lvalue.d_capacity = 0;
        lvalue.d_head     = 0;
        lvalue.d_size     = 0;
        return;                                                       // RETURN
    }

    d_data_p = allocateStorage(d_allocator, lvalue.d_capacity);

    bslma::DeallocateObjectProctor<allocator_type, VALUE> deallocator(
                                                           d_allocator,
                                                           d_data_p,
                                                           lvalue.d_capacity);

    bslalg::AutoArrayDestructor<VALUE, allocator_type> guard(d_data_p,
                                                             d_data_p,
                                                             d_allocator);
    for (size_type i = 0; i < lvalue.d_size; ++i) {
        bslma::ConstructionUtil::construct(d_data_p + i,
                                           d_allocator,
                                           MoveUtil::move(lvalue[i]));
        guard.moveEnd();
    }
    guard.release();
    deallocator.release();

    d_capacity = lvalue.d_capacity;
    d_size     = lvalue.d_size;
}

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
template <class VALUE>
RingBuffer<VALUE>::RingBuffer(bsl::initializer_list<VALUE> values,
                              const allocator_type&        allocator)
: d_data_p(allocateStorage(allocator, values.size()))
, d_capacity(values.size())
, d_head(0)
, d_size(0)
, d_policy(RingBufferOverflowPolicy::e_GROW)
, d_allocator(allocator)
{
    bslma::DeallocateObjectProctor<allocator_type, VALUE> deallocator(
                                                                 d_allocator,
                                                                 d_data_p,
                                                                 d_capacity);

    bslalg::AutoArrayDestructor<VALUE, allocator_type> guard(d_data_p,
                                                             d_data_p,
                                                             d_allocator);

    size_type i = 0;
    for (const VALUE *it = values.begin(); it != values.end(); ++it, ++i) {
        bslma::ConstructionUtil::construct(d_data_p + i, d_allocator, *it);
        guard.moveEnd();
    }
    guard.release();
    deallocator.release();

    d_size = d_capacity;
}
#endif

template <class VALUE>
inline
RingBuffer<VALUE>::~RingBuffer()
{
    BSLS_ASSERT_SAFE(d_size <= d_capacity);
    BSLS_ASSERT_SAFE(d_head < d_capacity || 0 == d_capacity);

    destroyAndDeallocate();
}

// MANIPULATORS
template <class VALUE>
RingBuffer<VALUE>& RingBuffer<VALUE>::operator=(const RingBuffer& rhs)
{
    if (this != &rhs) {
        RingBuffer(rhs, d_allocator).swap(*this);
    }
    return *this;
}

template <class VALUE>
RingBuffer<VALUE>& RingBuffer<VALUE>::operator=(
                                             bslmf::MovableRef<RingBuffer> rhs)
{
    RingBuffer& lvalue = rhs;

    if (this != &lvalue) {
        RingBuffer(MoveUtil::move(lvalue), d_allocator).swap(*this);
    }
    return *this;
}

template <class VALUE>
inline
typename RingBuffer<VALUE>::reference
RingBuffer<VALUE>::operator[](size_type index)
{
    BSLS_ASSERT_SAFE(index < d_size);

    return d_data_p[physicalIndex(index)];
}

template <class VALUE>
inline
typename RingBuffer<VALUE>::reference RingBuffer<VALUE>::back()
{
    BSLS_ASSERT_SAFE(0 < d_size);

    return d_data_p[physicalIndex(d_size - 1)];
}

template <class VALUE>
inline
typename RingBuffer<VALUE>::iterator RingBuffer<VALUE>::begin()
{
    return iterator(IteratorImp(d_data_p, d_capacity, d_head, 0));
}

template <class VALUE>
inline
void RingBuffer<VALUE>::clear()
{
    for (size_type i = 0; i < d_size; ++i) {
        bslma::DestructionUtil::destroy(d_data_p + physicalIndex(i));
    }
    d_size = 0;
    d_head = 0;
}

#if !BSLS_COMPILERFEATURES_SIMULATE_CPP11_FEATURES
template <class VALUE>
template <class... ARGS>
inline
int RingBuffer<VALUE>::emplace_back(ARGS&&... arguments)
{
    return emplaceImp(true, BSLS_COMPILERFEATURES_FORWARD(ARGS, arguments)...);
}

template <class VALUE>
template <class... ARGS>
inline
int RingBuffer<VALUE>::emplace_front(ARGS&&... arguments)
{
    return emplaceImp(false,
                      BSLS_COMPILERFEATURES_FORWARD(ARGS, arguments)...);
}
#endif

template <class VALUE>
inline
typename RingBuffer<VALUE>::iterator RingBuffer<VALUE>::end()
{
    return iterator(IteratorImp(d_data_p, d_capacity, d_head, d_size));
}

template <class VALUE>
inline
typename RingBuffer<VALUE>::reference RingBuffer<VALUE>::front()
{
    BSLS_ASSERT_SAFE(0 < d_size);

    return d_data_p[d_head];
}

template <class VALUE>
inline
void RingBuffer<VALUE>::pop_back()
{
    BSLS_ASSERT_SAFE(0 < d_size);

    bslma::DestructionUtil::destroy(d_data_p + physicalIndex(d_size - 1));
    --d_size;
}

template <class VALUE>
inline
void RingBuffer<VALUE>::pop_front()
{
    BSLS_ASSERT_SAFE(0 < d_size);

    bslma::DestructionUtil::destroy(d_data_p + d_head);
    d_head = d_head + 1 == d_capacity ? 0 : d_head + 1;
    --d_size;
}

template <class VALUE>
inline
int RingBuffer<VALUE>::push_back(const VALUE& value)
{
    if (d_size < d_capacity) {
        constructAtEnd(true, value);
        return 0;                                                     // RETURN
    }
    if (rotateIfEvicted(bsls::Util::addressOf(value), true)) {
        return 0;                                                     // RETURN
    }
    return pushImp(true, value);
}

template <class VALUE>
inline
int RingBuffer<VALUE>::push_back(bslmf::MovableRef<VALUE> value)
{
    VALUE& lvalue = value;

    if (d_size < d_capacity) {
        constructAtEnd(true, MoveUtil::move(lvalue));
        return 0;                                                     // RETURN
    }
    if (rotateIfEvicted(bsls::Util::addressOf(lvalue), true)) {
        return 0;                                                     // RETURN
    }
    return pushImp(true, MoveUtil::move(lvalue));
}

template <class VALUE>
inline
int RingBuffer<VALUE>::push_front(const VALUE& value)
{
    if (d_size < d_capacity) {
        constructAtEnd(false, value);
        return 0;                                                     // RETURN
    }
    if (rotateIfEvicted(bsls::Util::addressOf(value), false)) {
        return 0;                                                     // RETURN
    }
    return pushImp(false, value);
}

template <class VALUE>
inline
int RingBuffer<VALUE>::push_front(bslmf::MovableRef<VALUE> value)
{
    VALUE& lvalue = value;

    if (d_size < d_capacity) {
        constructAtEnd(false, MoveUtil::move(lvalue));
        return 0;                                                     // RETURN
    }
    if (rotateIfEvicted(bsls::Util::addressOf(lvalue), false)) {
        return 0;                                                     // RETURN
    }
    return pushImp(false, MoveUtil::move(lvalue));
}

template <class VALUE>
inline
typename RingBuffer<VALUE>::reverse_iterator RingBuffer<VALUE>::rbegin()
{
    return reverse_iterator(end());
}

template <class VALUE>
inline
typename RingBuffer<VALUE>::reverse_iterator RingBuffer<VALUE>::rend()
{
    return reverse_iterator(begin());
}

template <class VALUE>
void RingBuffer<VALUE>::reserve(size_type newCapacity)
{
    if (newCapacity <= d_capacity) {
        return;                                                       // RETURN
    }

    VALUE *newData = allocateStorage(d_allocator, newCapacity);

    bslma::DeallocateObjectProctor<allocator_type, VALUE> deallocator(
                                                                 d_allocator,
                                                                 newData,
                                                                 newCapacity);

    relocateElements(newData);

    deallocator.release();

    if (d_data_p) {
        bslma::AllocatorUtil::deallocateObject(d_allocator,
                                               d_data_p,
                                               d_capacity);
    }

    d_data_p   = newData;
    d_capacity = newCapacity;
    d_head     = 0;
}

template <class VALUE>
inline
void RingBuffer<VALUE>::swap(RingBuffer& other)
{
    BSLS_ASSERT_SAFE(d_allocator == other.d_allocator);

    bslalg::SwapUtil::swap(&d_data_p,   &other.d_data_p);
    bslalg::SwapUtil::swap(&d_capacity, &other.d_capacity);
    bslalg::SwapUtil::swap(&d_head,     &other.d_head);
    bslalg::SwapUtil::swap(&d_size,     &other.d_size);
    bslalg::SwapUtil::swap(&d_policy,   &other.d_policy);
}

// ACCESSORS
template <class VALUE>
inline
typename RingBuffer<VALUE>::const_reference
RingBuffer<VALUE>::operator[](size_type index) const
{
    BSLS_ASSERT_SAFE(index < d_size);

    return d_data_p[physicalIndex(index)];
}

template <class VALUE>
inline
typename RingBuffer<VALUE>::const_reference RingBuffer<VALUE>::back() const
{
    BSLS_ASSERT_SAFE(0 < d_size);

    return d_data_p[physicalIndex(d_size - 1)];
}

template <class VALUE>
inline
typename RingBuffer<VALUE>::const_iterator RingBuffer<VALUE>::begin() const
{
    return const_iterator(IteratorImp(d_data_p, d_capacity, d_head, 0));
}

template <class VALUE>
inline
typename RingBuffer<VALUE>::size_type RingBuffer<VALUE>::capacity() const
{
    return d_capacity;
}

template <class VALUE>
inline
typename RingBuffer<VALUE>::const_iterator RingBuffer<VALUE>::cbegin() const
{
    return begin();
}

template <class VALUE>
inline
typename RingBuffer<VALUE>::const_iterator RingBuffer<VALUE>::cend() const
{
    return end();
}

template <class VALUE>
inline
typename RingBuffer<VALUE>::const_reverse_iterator
RingBuffer<VALUE>::crbegin() const
{
    return const_reverse_iterator(end());
}

template <class VALUE>
inline
typename RingBuffer<VALUE>::const_reverse_iterator
RingBuffer<VALUE>::crend() const
{
    return const_reverse_iterator(begin());
}

template <class VALUE>
inline
bool RingBuffer<VALUE>::empty() const
{
    return 0 == d_size;
}

template <class VALUE>
inline
typename RingBuffer<VALUE>::const_iterator RingBuffer<VALUE>::end() const
{
    return const_iterator(IteratorImp(d_data_p, d_capacity, d_head, d_size));
}

template <class VALUE>
inline
typename RingBuffer<VALUE>::const_reference RingBuffer<VALUE>::front() const
{
    BSLS_ASSERT_SAFE(0 < d_size);

    return d_data_p[d_head];
}

template <class VALUE>
inline
bool RingBuffer<VALUE>::full() const
{
    return d_size == d_capacity;
}

template <class VALUE>
inline
typename RingBuffer<VALUE>::allocator_type
RingBuffer<VALUE>::get_allocator() const
{
    return d_allocator;
}

template <class VALUE>
inline
RingBufferOverflowPolicy::Enum RingBuffer<VALUE>::overflowPolicy() const
{
    return d_policy;
}

template <class VALUE>
bsl::ostream& RingBuffer<VALUE>::print(bsl::ostream& stream,
                                       int           level,
                                       int           spacesPerLevel) const
{
    if (stream.bad()) {
        return stream;                                                // RETURN
    }

    bslim::Printer printer(&stream, level, spacesPerLevel);

    printer.start();

    for (size_type i = 0; i < d_size; ++i) {
        printer.printValue((*this)[i]);
    }

    printer.end();

    return stream;
}

template <class VALUE>
inline
typename RingBuffer<VALUE>::const_reverse_iterator
RingBuffer<VALUE>::rbegin() const
{
    return const_reverse_iterator(end());
}

template <class VALUE>
inline
typename RingBuffer<VALUE>::const_reverse_iterator
RingBuffer<VALUE>::rend() const
{
    return const_reverse_iterator(begin());
}

template <class VALUE>
inline
typename RingBuffer<VALUE>::size_type RingBuffer<VALUE>::size() const
{
    return d_size;
}

}  // close package namespace

// FREE OPERATORS
template <class VALUE>
bool bdlc::operator==(const RingBuffer<VALUE>& lhs,
                      const RingBuffer<VALUE>& rhs)
{
    if (lhs.d_size != rhs.d_size) {
        return false;                                                 // RETURN
    }
    for (bsl::size_t i = 0; i < lhs.d_size; ++i) {
        if (!(lhs[i] == rhs[i])) {
            return false;                                             // RETURN
        }
    }
    return true;
}

template <class VALUE>
inline
bool bdlc::operator!=(const RingBuffer<VALUE>& lhs,
                      const RingBuffer<VALUE>& rhs)
{
    return !(lhs == rhs);
}

template <class VALUE>
inline
bsl::ostream& bdlc::operator<<(bsl::ostream&            stream,
                               const RingBuffer<VALUE>& buffer)
{
    return buffer.print(stream, 0, -1);
}

// FREE FUNCTIONS
template <class VALUE>
void bdlc::swap(RingBuffer<VALUE>& a, RingBuffer<VALUE>& b)
{
    if (a.get_allocator() == b.get_allocator()) {
        a.swap(b);
        return;                                                       // RETURN
    }

    RingBuffer<VALUE> futureA(b, a.get_allocator());
    RingBuffer<VALUE> futureB(a, b.get_allocator());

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
