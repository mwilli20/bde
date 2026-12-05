// bdlsk_countminsketch.h                                             -*-C++-*-
#ifndef INCLUDED_BDLSK_COUNTMINSKETCH
#define INCLUDED_BDLSK_COUNTMINSKETCH

#include <bsls_ident.h>
BSLS_IDENT("$Id: $")

//@PURPOSE: Provide a Count-Min sketch estimating the frequencies of keys.
//
//@CLASSES:
//  bdlsk::CountMinSketch: frequency sketch of keys with seeded double hashing
//
//@SEE_ALSO: bdlsk_hashutil, bdlsk_seededhasher, bdlsk_bloomfilter
//
//@DESCRIPTION: This component defines a class template,
// `bdlsk::CountMinSketch`, that implements a Count-Min sketch: a fixed-size,
// probabilistic summary of a stream of (key, count) updates that estimates
// how many times each key of the (template parameter) type `KEY` has
// occurred.  An estimate never undercounts (see {Error Bounds} for the one
// exception, saturation), and overcounts by more than a small, tunable
// fraction of the total count of the stream only with a small, tunable
// probability.  The keys themselves are not stored, and the memory used by a
// sketch does not depend on the number of keys or updates.
//
// A Count-Min sketch is a table of `depth` rows of `width` counters each,
// initially all 0.  Each row has its own hash function, mapping a key to one
// counter (column) of the row.  Incrementing a key by `c` adds `c` to the
// `depth` counters of the key, one per row, and the estimated count of a key
// is the *minimum* of its `depth` counters.  Each counter of a key is the
// count of the key plus the counts of the other keys that hash to the same
// counter, so every counter (and therefore the minimum) is at least the count
// of the key, and taking the minimum over independent rows makes a large
// overcount unlikely.
//
// See: G. Cormode, S. Muthukrishnan, "An Improved Data Stream Summary: The
// Count-Min Sketch and its Applications", Journal of Algorithms 55(1), 2005.
//
///Attributes
///----------
// The salient attributes of a `bdlsk::CountMinSketch` are:
//
// * `width`: the number of counters per row.
// * `depth`: the number of rows.
// * `seed`: the 64-bit seed of the hash functions.
// * `totalCount`: the sum of the counts of all increments (saturating at
//   the maximum value of `bsl::uint64_t`), as modified by `halve`, `merge`,
//   and `clear`.
// * The counters of the sketch (i.e., the result of `counter` for each row
//   in `[0 .. depth() - 1]` and column in `[0 .. width() - 1]`).
//
// The allocator of a sketch is *not* a salient attribute.  Note that two
// sketches having the same `width`, `depth`, and `seed` to which the same
// multiset of (key, count) updates has been applied by `increment` (in any
// order) have the same value.
//
///Error Bounds
///------------
// Let `N` be the total count of the stream (`totalCount()`), `f(x)` the true
// count of a key `x` (the sum of the counts with which `x` was incremented),
// `w` the width, and `d` the depth of a sketch.  Then:
//
// 1. `f(x) <= estimate(x)`: an estimate never undercounts, unless a counter
//    of `x` has *saturated* (see {Counter Width and Saturation}), in which
//    case the estimate is `maxValue()`.
//
// 2. `estimate(x) <= N`.
//
// 3. With probability at least `1 - delta`, `estimate(x) <= f(x) + epsilon N`,
//    where `epsilon = e / w` and `delta = e^-d` (`e` is the base of the
//    natural logarithm).
//
// Hence, to estimate counts within `epsilon N` with probability `1 - delta`,
// choose `w = ceil(e / epsilon)` and `d = ceil(ln(1 / delta))`; the class
// methods `widthForEpsilon` and `depthForDelta` compute these quantities, and
// the accessors `epsilon` and `delta` return them for an existing sketch.
// For example, `epsilon = 0.001` and `delta = 0.01` give `w = 2719` and
// `d = 5`, i.e., 13,595 counters (about 53 KiB with 32-bit counters, or 13
// KiB with 8-bit counters),
// whatever the number of distinct keys.  Note that the bound is relative to
// the *total* count `N`: the estimates of frequent keys (the "heavy
// hitters") are accurate in relative terms, whereas the estimates of rare
// keys are dominated by the noise from collisions.
//
// Bound 3 is proved for `d` *independent* (pairwise-independent) hash
// functions.  A `bdlsk::CountMinSketch` derives the `d` columns of a key from
// a single 64-bit hash value by double hashing (see {Hashing}), as is common
// in practice; the measured error is consistent with the bound (see
// {Performance}).
//
///Conservative Update
///-------------------
// `incrementConservative` implements the *conservative update* of Estan and
// Varghese: rather than adding the count to every counter of the key, it
// raises each counter of the key only as far as needed for the estimate of
// the key to grow by the count, i.e., to `max(counter, estimate + count)`.
// Bounds 1 to 3 still hold, and the overcounts are typically much smaller.
// `increment` and `incrementConservative` can be applied to the same sketch.
// Note that, after conservative updates, the value of a sketch depends on the
// order of the updates.
//
// See: C. Estan, G. Varghese, "New Directions in Traffic Measurement and
// Accounting", Proceedings of ACM SIGCOMM 2002.
//
///Counter Width and Saturation
///----------------------------
// Each counter is the (template parameter) `BITS` bits wide (by default, 32),
// where `1 <= BITS <= 64`, and the counters are stored packed in a
// `bdlsk::PackedCounterArray<BITS>` (see {`bdlsk_packedcounterarray`}): 8-,
// 16-, 32-, and 64-bit counters each occupy one integer of that width, and
// counters of other widths are packed `64 / BITS` (rounded down) to a 64-bit
// word.  A narrower counter uses less memory, so more counters (a smaller
// error) fit in the same memory, at the price of a lower maximum count,
// `maxValue()`, i.e., `2^BITS - 1`.  For example, the frequency sketch of the
// TinyLFU cache-admission policy uses 4-bit counters, aged by `halve` long
// before they saturate.
//
// Counters *saturate*: an update that would take a counter beyond
// `maxValue()` sets it to `maxValue()` instead of wrapping around, and a
// saturated counter remains saturated until `halve` or `clear` is called.
// Hence the estimate of a key whose true count exceeds `maxValue()` is
// `maxValue()`.  `totalCount` saturates at the maximum value of
// `bsl::uint64_t` in the same way.
//
///Aging
///-----
// `halve` divides every counter, and the total count, by 2 (rounding down).
// Applied periodically, it makes the sketch estimate a *recent* frequency, in
// which the contribution of an update decays exponentially with its age, as
// required, for example, by the TinyLFU cache-admission policy.  If every
// true count is halved (rounding down) at the same time, bounds 1 and 2 still
// hold.
//
///Merging
///-------
// `merge` adds, counter by counter, the counters of another sketch having the
// same `width`, `depth`, and `seed` (and counter width), saturating, and adds
// its total count.
// If only `increment` was used, the result is identical to the sketch that
// would result from applying to one sketch all the updates applied to the
// other, so sketches of parts of a stream can be built separately (e.g., in
// different threads or processes) and then combined.  Sketches having
// different parameters cannot be merged.
//
///Hashing
///-------
// A `bdlsk::CountMinSketch` hashes a key by applying the (template parameter)
// `HASH_ALGORITHM` (by default, `bslh::DefaultSeededHashAlgorithm`), seeded by
// the `seed` of the sketch, to the key through the `hashAppend` customization
// point described in `bslh_hash` (see `bdlsk_seededhasher`).  Hence `KEY` can
// be any type for which `hashAppend` is defined, including the fundamental
// types, `bsl::string`, and user-defined types that define a `hashAppend`
// free function for their salient attributes.  Note that keys that are equal
// must hash identically.
//
// The `d` columns of a key are derived from a single 64-bit hash value by
// double hashing: the column of the key in row `i` is `(h1 + i * h2) mod w`,
// where `h1` and `h2` are derived from the hash value (see
// `bdlsk::HashUtil::initProbe`).
//
// See: A. Kirsch, M. Mitzenmacher, "Less Hashing, Same Performance: Building
// a Better Bloom Filter", Proceedings of the 14th Annual European Symposium
// on Algorithms (ESA 2006).
//
// The seed of a sketch defaults to 0; supply a randomly chosen seed if the
// keys can be chosen by an adversary (see {`bdlsk_seededhasher`|Choosing a
// Seed}).  Sketches built with the same seed (and parameters) in different
// processes can be compared and merged.
//
///Memory Use
///----------
// The `width * depth` counters are allocated, in one block of `numBytes()`
// bytes, by the constructor of a sketch, so no update (`increment`,
// `incrementConservative`, `merge`, `halve`, or `clear`) allocates memory or
// throws an exception.  `clear` does not release the counters.
//
///Sketches Having No Counters
///---------------------------
// A default-constructed sketch, and a sketch that was the source of a move
// operation (unless the allocators differ), have *no* counters: their width
// and depth are 0, their total count is 0, they use no memory, and a
// moved-from sketch keeps its seed.  Such a sketch can be assigned to, or
// updated: an update adds to the total count only, and the estimate of every
// key is `min(totalCount(), maxValue())`, which is still an upper bound of its
// true count (see {Error Bounds}).  A sketch having no counters can be merged
// only with another sketch having no counters (and the same seed).
//
///Exception Safety
///----------------
// The constructors, the copy- and move-assignment operators, and the free
// `swap` function (when the two sketches have different allocators) may
// allocate memory.  These operations provide the strong exception-safety
// guarantee, except that the free `swap` function provides the basic
// guarantee, and all other operations provide the no-throw guarantee (see
// {`bsldoc_glossary`|Exception Safety}), unless `hashAppend` or
// `HASH_ALGORITHM` throws (in which case the sketch is unchanged).
//
///Thread Safety
///-------------
// `bdlsk::CountMinSketch` is *const* *thread-safe*: accessors may be invoked
// concurrently from multiple threads on the same object, but a manipulator
// may not be invoked concurrently with any other method on the same object.
//
///Performance
///-----------
// The following measurements were taken on an ARM64 (`aarch64`, Qualcomm,
// 12 cores, WSL2) machine with g++ at `-O2` (test case -1 of the test
// driver; medians of three runs, which varied by up to 30%).  A stream of
// N = 10,000,000 `bsl::uint64_t` keys, drawn from an (approximately) Zipf(1)
// distribution over a universe of `U` keys, was counted by a sketch having
// `epsilon = 0.001` and `delta = 0.01` (`w = 2719`, `d = 5`, 32-bit counters),
// and exactly by `bsl::unordered_map<bsl::uint64_t, bsl::uint32_t>` and
// `bdlc::FlatHashMap<bsl::uint64_t, bsl::uint32_t>`.  Times are per update
// and per query (of the keys of the stream, in stream order):
// ```
// +-------------+-----------+---------------+---------------+---------------+
// |      U      | distinct  |    sketch     | unordered_map | FlatHashMap   |
// |             |   keys    | update  query | update  query | update  query |
// +-------------+-----------+---------------+---------------+---------------+
// |      10,000 |     9,999 |  16 ns  14 ns |   8 ns   7 ns |   4 ns   4 ns |
// |   1,000,000 |   762,733 |  15 ns  16 ns |  34 ns  20 ns |  18 ns  11 ns |
// | 100,000,000 | 2,985,859 |  16 ns  15 ns | 131 ns  23 ns |  44 ns  21 ns |
// +-------------+-----------+---------------+---------------+---------------+
// ```
// The memory used (in bytes), and the error of the sketch over the distinct
// keys (the bound `epsilon * N` is 9,997; "over bound" is the fraction of
// the distinct keys whose error exceeded it):
// ```
// +-------------+--------+-------------+------------+-------+---------+------+
// |      U      | sketch | unordered_  | FlatHash-  | mean  |   max   | over |
// |             |        |    map      |    Map     | error |  error  | bound|
// +-------------+--------+-------------+------------+-------+---------+------+
// |      10,000 | 54,380 |     595,040 |    278,528 |   395 |   3,925 |   0% |
// |   1,000,000 | 54,380 |  42,038,768 | 17,825,792 | 1,420 |  52,556 | 9e-6 |
// | 100,000,000 | 54,380 | 182,039,040 | 71,303,168 | 1,965 | 153,872 | 8e-6 |
// +-------------+--------+-------------+------------+-------+---------+------+
// ```
// The same sketch with other counter widths (the range over the three
// universes and three runs; with 4- and 8-bit counters, the counters of the
// frequent keys saturate on this stream, so these widths need `halve`):
// ```
// +------+--------+----------+-------------------------+----------+
// | BITS | bytes  |  update  | `incrementConservative` |  query   |
// +------+--------+----------+-------------------------+----------+
// |    4 |  6,800 | 19-30 ns |        25-31 ns         | 15-19 ns |
// |    8 | 13,595 | 14-24 ns |        17-25 ns         | 13-20 ns |
// |   16 | 27,190 | 14-20 ns |        35-52 ns         | 12-16 ns |
// |   32 | 54,380 | 14-18 ns |        31-49 ns         | 15-21 ns |
// +------+--------+----------+-------------------------+----------+
// ```
// The cost of an update or query of the sketch (one hash and `d` counter
// accesses within a table that fits in the cache) does not depend on the
// number of keys, and its memory is fixed, whereas the exact maps grow with
// the number of distinct keys and slow down once they no longer fit in the
// cache.  The fraction of keys whose error exceeded `epsilon * N` was far
// below `delta()` (`e^-5`, about 0.67%).  Note that the sketch was slower
// than the exact maps when all the keys fit in the cache.  Narrower counters
// save memory but did not make updates faster (4-bit counters, which share a
// word, were the slowest), and `incrementConservative`, which reads the
// counters of the key before raising them, cost up to about twice as much as
// `increment`.
//
// Use a `bdlsk::CountMinSketch` when the number of distinct keys is large (or
// unbounded) and approximate counts with an error proportional to the total
// count are acceptable; prefer an exact hash map (e.g., `bdlc::FlatHashMap`)
// when the number of distinct keys is small enough for the map to fit in
// memory, or when exact counts or the set of keys are needed.
//
///Usage
///-----
// This section illustrates intended usage of this component.
//
///Example 1: Finding the Most Frequent Clients
/// - - - - - - - - - - - - - - - - - - - - - -
// Suppose that a server receives requests from a very large number of
// clients, and that we want to detect the clients sending a large fraction of
// the requests, without keeping a counter for every client.
//
// First, we choose the parameters of the sketch: we want each estimate to be
// within 0.1% of the total number of requests with probability 99%:
// ```
// const bsl::size_t width = bdlsk::CountMinSketch<int>::widthForEpsilon(
//                                                                     0.001);
// const int         depth = bdlsk::CountMinSketch<int>::depthForDelta(0.01);
//
// assert(2719 == width);
// assert(5    == depth);
// ```
// Then, we create the sketch, and record a stream of 100,000 requests, in
// which client 7 sends 10% of the requests, client 42 sends 5%, and the other
// requests come from 20,000 other clients, each sending about 4 requests:
// ```
// bslma::TestAllocator oa("object");
//
// bdlsk::CountMinSketch<int> requests(width, depth, &oa);
//
// for (int i = 0; i < 100000; ++i) {
//     const int client = 0 == i % 10 ? 7
//                      : 1 == i % 20 ? 42
//                      : 1000 + i % 20000;
//     requests.increment(client);
// }
// assert(100000 == requests.totalCount());
// ```
// Next, we observe that the estimated counts of the two heavy clients are at
// least their true counts, and within 0.1% of the total of their true counts
// (100 requests):
// ```
// assert(10000 <= requests.estimate(7));
// assert(10100 >= requests.estimate(7));
// assert( 5000 <= requests.estimate(42));
// assert( 5100 >= requests.estimate(42));
// ```
// Now, we observe that the estimated count of a client that sent no request
// is small:
// ```
// assert(100 >= requests.estimate(999));
// ```
// Finally, we observe that the sketch uses about 53 KiB (32-bit counters),
// whatever the number of clients:
// ```
// assert(width * depth * sizeof(bsl::uint32_t) == requests.numBytes());
// assert(requests.numBytes() ==
//                              static_cast<bsl::size_t>(oa.numBytesInUse()));
// ```
//
///Example 2: Combining and Aging Sketches
///- - - - - - - - - - - - - - - - - - - -
// Suppose that two threads each count the words of half of a document in
// their own sketch, and that we want the counts for the whole document.
// Because the sketches have the same parameters (including the seed), we can
// merge them.
//
// First, we create two sketches having the same parameters, using 16-bit
// counters, and count the words of each half:
// ```
// typedef bdlsk::CountMinSketch<bsl::string, 16> WordSketch;
//
// const bsl::uint64_t seed = 0x5eedULL;
//
// WordSketch firstHalf(1024, 4, seed, &oa);
// WordSketch secondHalf(1024, 4, seed, &oa);
//
// firstHalf.increment("the", 3);
// firstHalf.increment("sketch");
// secondHalf.increment("the", 2);
// secondHalf.increment("counter", 4);
// ```
// Then, we merge the second sketch into the first:
// ```
// firstHalf.merge(secondHalf);
// assert(10 == firstHalf.totalCount());
// ```
// Next, we observe that the merged sketch has the same value as a sketch that
// counted the whole document:
// ```
// WordSketch whole(1024, 4, seed, &oa);
// whole.increment("the", 5);
// whole.increment("sketch");
// whole.increment("counter", 4);
//
// assert(whole == firstHalf);
// assert(5 <= whole.estimate("the"));
// ```
// Finally, we age the counts, so that older words count half as much as new
// ones:
// ```
// whole.halve();
// assert(5 == whole.totalCount());
// assert(2 <= whole.estimate("the"));
// assert(2 <= whole.estimate("counter"));
// ```

#include <bdlscm_version.h>

#include <bdlsk_hashutil.h>
#include <bdlsk_packedcounterarray.h>
#include <bdlsk_seededhasher.h>

#include <bslalg_swaputil.h>

#include <bslh_defaultseededhashalgorithm.h>

#include <bslim_printer.h>

#include <bslma_bslallocator.h>
#include <bslma_usesbslmaallocator.h>

#include <bslmf_assert.h>
#include <bslmf_isbitwisemoveable.h>
#include <bslmf_movableref.h>
#include <bslmf_nestedtraitdeclaration.h>

#include <bsls_assert.h>
#include <bsls_keyword.h>
#include <bsls_review.h>

#include <bsl_cmath.h>
#include <bsl_cstddef.h>
#include <bsl_cstdint.h>
#include <bsl_ostream.h>

namespace BloombergLP {
namespace bdlsk {

template <class KEY, int BITS, class HASH_ALGORITHM>
class CountMinSketch;

template <class KEY, int BITS, class HASH_ALGORITHM>
bool operator==(const CountMinSketch<KEY, BITS, HASH_ALGORITHM>& lhs,
                const CountMinSketch<KEY, BITS, HASH_ALGORITHM>& rhs);

                            // ====================
                            // class CountMinSketch
                            // ====================

/// This value-semantic class template implements a Count-Min sketch of the
/// counts of keys of the (template parameter) type `KEY`, using counters of
/// the (template parameter) `BITS` bits, and hashing keys with the (template
/// parameter) `HASH_ALGORITHM` (which must meet the requirements of a seeded
/// `bslh` hashing algorithm; see `bslh_seededhash`).  A `hashAppend`
/// overload accepting `HASH_ALGORITHM` must be available for `KEY`.  See
/// {`bdlsk_countminsketch`}.
template <class KEY,
          int   BITS           = 32,
          class HASH_ALGORITHM = bslh::DefaultSeededHashAlgorithm>
class CountMinSketch {

    BSLMF_ASSERT(1 <= BITS && BITS <= 64);

    // PRIVATE TYPES
    typedef PackedCounterArray<BITS>     CounterArray;
    typedef SeededHasher<HASH_ALGORITHM> Hasher;
    typedef bslmf::MovableRefUtil        MoveUtil;

    // DATA
    CounterArray  d_counters;    // `d_depth` rows of `d_width` counters,
                                 // row by row

    bsl::size_t   d_width;       // number of counters per row

    int           d_depth;       // number of rows

    bsl::uint64_t d_totalCount;  // saturating sum of the counts of the
                                 // updates

    Hasher        d_hasher;      // seeded hash functor

    // FRIENDS
    friend bool operator==<>(const CountMinSketch&, const CountMinSketch&);

    // PRIVATE CLASS METHODS

    /// Return the number of counters of a sketch having the specified
    /// `width` and `depth`.  The behavior is undefined unless `0 < width`
    /// and `0 < depth`.
    static bsl::size_t numCounters(bsl::size_t width, int depth);

    /// Return the sum of the specified `value` and the specified `count`, or
    /// the maximum value of `bsl::uint64_t` if the sum exceeds it.
    static bsl::uint64_t saturatingAdd(bsl::uint64_t value,
                                       bsl::uint64_t count);

    // PRIVATE ACCESSORS

    /// Return the upper bound of every estimate of this sketch, i.e., the
    /// minimum of `totalCount()` and `maxValue()`.
    bsl::uint64_t estimateBound() const;

  public:
    // PUBLIC TYPES
    typedef KEY              key_type;
    typedef bsl::allocator<> allocator_type;

    enum {
        k_BITS = BITS  // width of a counter, in bits
    };

    // TRAITS
    BSLMF_NESTED_TRAIT_DECLARATION(CountMinSketch, bslma::UsesBslmaAllocator);
    BSLMF_NESTED_TRAIT_DECLARATION(CountMinSketch, bslmf::IsBitwiseMoveable);

    // CLASS METHODS

    /// Return the depth (number of rows) for which the probability that an
    /// estimate exceeds the error bound `epsilon * totalCount()` is at most
    /// the specified `delta`, i.e., `ceil(ln(1 / delta))`.  The behavior is
    /// undefined unless `0 < delta < 1`.  See {Error Bounds}.
    static int depthForDelta(double delta);

    /// Return the maximum value of a counter, `2^BITS - 1`.  See {Counter
    /// Width and Saturation}.
    static bsl::uint64_t maxValue();

    /// Return the width (number of counters per row) for which an estimate
    /// exceeds the true count by at most the specified `epsilon` times
    /// `totalCount()` (with the probability determined by the depth), i.e.,
    /// `ceil(e / epsilon)`.  The behavior is undefined unless `0 < epsilon`
    /// and the result is less than 2^52.  See {Error Bounds}.
    static bsl::size_t widthForEpsilon(double epsilon);

    // CREATORS

    /// Create a sketch having no counters (a width and depth of 0), a total
    /// count of 0, and a seed of 0.  Optionally specify an `allocator`
    /// (e.g., the address of a `bslma::Allocator` object) to supply memory;
    /// otherwise, the default allocator is used.  No memory is allocated.
    /// See {Sketches Having No Counters}.
    CountMinSketch();
    explicit CountMinSketch(const allocator_type& allocator);

    /// Create a sketch, all of whose counters are 0, having the specified
    /// `width` counters per row, the specified `depth` rows, and a seed of 0.
    /// Optionally specify an `allocator` (e.g., the address of a
    /// `bslma::Allocator` object) to supply memory; otherwise, the default
    /// allocator is used.  The behavior is undefined unless `0 < width`,
    /// `0 < depth`, and `width * depth` counters can be allocated.  Note that
    /// `widthForEpsilon` and `depthForDelta` compute `width` and `depth` from
    /// error bounds.
    CountMinSketch(bsl::size_t           width,
                   int                   depth,
                   const allocator_type& allocator = allocator_type());

    /// Create a sketch, all of whose counters are 0, having the specified
    /// `width` counters per row, the specified `depth` rows, and the
    /// specified `seed`.  Optionally specify an `allocator` (e.g., the
    /// address of a `bslma::Allocator` object) to supply memory; otherwise,
    /// the default allocator is used.  The behavior is undefined unless
    /// `0 < width`, `0 < depth`, and `width * depth` counters can be
    /// allocated.
    CountMinSketch(bsl::size_t           width,
                   int                   depth,
                   bsl::uint64_t         seed,
                   const allocator_type& allocator = allocator_type());

    /// Create a sketch having the same value as the specified `original`
    /// sketch.  Optionally specify an `allocator` (e.g., the address of a
    /// `bslma::Allocator` object) to supply memory; otherwise, the default
    /// allocator is used.
    CountMinSketch(const CountMinSketch&  original,
                   const allocator_type&  allocator = allocator_type());

    /// Create a sketch having the same value and the same allocator as the
    /// specified `original` sketch.  `original` is left having no counters
    /// and a total count of 0 (and the same seed), and uses no memory.  See
    /// {Sketches Having No Counters}.
    CountMinSketch(bslmf::MovableRef<CountMinSketch> original)
                                                         BSLS_KEYWORD_NOEXCEPT;

    /// Create a sketch having the same value as the specified `original`
    /// sketch, using the specified `allocator` (e.g., the address of a
    /// `bslma::Allocator` object) to supply memory.  If `original` and the
    /// newly created object have the same allocator, `original` is left
    /// having no counters and a total count of 0 (and the same seed) and no
    /// exception is thrown; otherwise, `original` is unchanged (and an
    /// exception may be thrown).
    CountMinSketch(bslmf::MovableRef<CountMinSketch> original,
                   const allocator_type&             allocator);

    //! ~CountMinSketch() = default;
        // Destroy this object.

    // MANIPULATORS

    /// Assign to this object the value of the specified `rhs` sketch, and
    /// return a non-`const` reference to this object.  This operation
    /// provides the strong exception-safety guarantee, and does not allocate
    /// memory if this object and `rhs` have the same number of counters.
    CountMinSketch& operator=(const CountMinSketch& rhs);

    /// Assign to this object the value of the specified `rhs` sketch, and
    /// return a non-`const` reference to this object.  The allocators of
    /// this object and `rhs` both remain unchanged.  If `rhs` and this object
    /// have the same allocator, `rhs` is left having no counters and a total
    /// count of 0 (and the same seed) and no exception is thrown; otherwise,
    /// `rhs` is unchanged (and an exception may be thrown).
    CountMinSketch& operator=(bslmf::MovableRef<CountMinSketch> rhs);

    /// Set every counter, and the total count, of this sketch to 0.  The
    /// width, depth, and seed are unchanged, and no memory is released.
    void clear();

    /// Divide every counter, and the total count, of this sketch by 2,
    /// rounding down.  See {Aging}.
    void halve();

    /// Add the optionally specified `count` (by default, 1) to the count of
    /// the specified `key` in this sketch, i.e., add `count` to each of the
    /// `depth()` counters of `key` and to the total count (saturating; see
    /// {Counter Width and Saturation}), and return the resulting estimate of
    /// the count of `key` (i.e., `estimate(key)`).  If `0 == count`, this
    /// sketch is unchanged.
    bsl::uint64_t increment(const KEY& key, bsl::uint64_t count = 1);

    /// Add the optionally specified `count` (by default, 1) to the count of
    /// the specified `key` in this sketch using the conservative update rule,
    /// i.e., set each of the `depth()` counters of `key` to the maximum of
    /// its value and `estimate(key) + count` (saturating), add `count` to the
    /// total count (saturating), and return the resulting estimate of the
    /// count of `key`.  If `0 == count`, this sketch is unchanged.  See
    /// {Conservative Update}.
    bsl::uint64_t incrementConservative(const KEY&    key,
                                        bsl::uint64_t count = 1);

    /// Add to each counter of this sketch the corresponding counter of the
    /// specified `other` sketch, and add the total count of `other` to the
    /// total count of this sketch (saturating; see {Counter Width and
    /// Saturation}).  The behavior is undefined unless `other` has the same
    /// `width`, `depth`, and `seed` as this sketch.  Note that `other` may be
    /// this object.  See {Merging}.
    void merge(const CountMinSketch& other);

    /// Efficiently exchange the value of this object with the value of the
    /// specified `other` object.  This method provides the no-throw
    /// exception-safety guarantee.  The behavior is undefined unless this
    /// object was created with the same allocator as `other`.
    void swap(CountMinSketch& other);

    // ACCESSORS

    /// Return the value of the counter at the specified `row` and `column`
    /// of this sketch.  The behavior is undefined unless `0 <= row`,
    /// `row < depth()`, and `column < width()`.
    bsl::uint64_t counter(int row, bsl::size_t column) const;

    /// Return the probability bound, `e^-depth()`, for the error bound of
    /// this sketch: an estimate exceeds the true count by more than
    /// `epsilon() * totalCount()` with probability at most `delta()`.  See
    /// {Error Bounds}.  The behavior is undefined unless `0 < depth()`.
    double delta() const;

    /// Return the number of rows of this sketch.
    int depth() const;

    /// Return the relative error bound, `e / width()`, of this sketch: an
    /// estimate exceeds the true count by more than
    /// `epsilon() * totalCount()` with probability at most `delta()`.  See
    /// {Error Bounds}.  The behavior is undefined unless `0 < width()`.
    double epsilon() const;

    /// Return the estimated count of the specified `key` in this sketch,
    /// i.e., the minimum of the `depth()` counters of `key`, `totalCount()`,
    /// and `maxValue()`.  The estimate is never less than the true count of
    /// `key` (unless a counter of `key` has saturated), and never more than
    /// `totalCount()`.  See {Error Bounds}.
    bsl::uint64_t estimate(const KEY& key) const;

    /// Return the number of bytes of memory used by the counters of this
    /// sketch.
    bsl::size_t numBytes() const;

    /// Return the seed of the hash functions of this sketch.
    bsl::uint64_t seed() const;

    /// Return the total count of this sketch, i.e., the (saturating) sum of
    /// the counts of the updates to this sketch, as modified by `halve`,
    /// `merge`, and `clear`.
    bsl::uint64_t totalCount() const;

    /// Return the number of counters per row of this sketch.
    bsl::size_t width() const;

                                  // Aspects

    /// Return the allocator used by this object to supply memory.
    allocator_type get_allocator() const;

    /// Write the value of this object to the specified output `stream` in a
    /// human-readable format, and return a non-`const` reference to
    /// `stream`.  Optionally specify an initial indentation `level`, whose
    /// absolute value is incremented recursively for nested objects.  If
    /// `level` is specified, optionally specify `spacesPerLevel`, whose
    /// absolute value indicates the number of spaces per indentation level
    /// for this and all of its nested objects.  If `level` is negative,
    /// suppress indentation of the first line.  If `spacesPerLevel` is
    /// negative, format the entire output on one line, suppressing all but
    /// the initial indentation (as governed by `level`).  If `stream` is not
    /// valid on entry, this operation has no effect.  Note that the
    /// individual counters are not printed (only the width, depth, seed, and
    /// total count), and that the format is not fully specified and can
    /// change without notice.
    bsl::ostream& print(bsl::ostream& stream,
                        int           level          = 0,
                        int           spacesPerLevel = 4) const;
};

// FREE OPERATORS

/// Return `true` if the specified `lhs` and `rhs` sketches have the same
/// value, and `false` otherwise.  Two `CountMinSketch` objects have the same
/// value if they have the same width, depth, seed, and total count, and
/// their corresponding counters have the same values.
template <class KEY, int BITS, class HASH_ALGORITHM>
bool operator==(const CountMinSketch<KEY, BITS, HASH_ALGORITHM>& lhs,
                const CountMinSketch<KEY, BITS, HASH_ALGORITHM>& rhs);

/// Return `true` if the specified `lhs` and `rhs` sketches do not have the
/// same value, and `false` otherwise.  Two `CountMinSketch` objects do not
/// have the same value if they differ in width, depth, seed, or total count,
/// or if any of their corresponding counters have different values.
template <class KEY, int BITS, class HASH_ALGORITHM>
bool operator!=(const CountMinSketch<KEY, BITS, HASH_ALGORITHM>& lhs,
                const CountMinSketch<KEY, BITS, HASH_ALGORITHM>& rhs);

/// Write the value of the specified `sketch` to the specified output
/// `stream` in a single-line format, and return a non-`const` reference to
/// `stream`.  If `stream` is not valid on entry, this operation has no
/// effect.  Note that this human-readable format is not fully specified and
/// can change without notice.
template <class KEY, int BITS, class HASH_ALGORITHM>
bsl::ostream& operator<<(
                      bsl::ostream&                                    stream,
                      const CountMinSketch<KEY, BITS, HASH_ALGORITHM>& sketch);

// FREE FUNCTIONS

/// Exchange the values of the specified `a` and `b` objects.  This function
/// provides the no-throw exception-safety guarantee if the two objects were
/// created with the same allocator and the basic guarantee otherwise.
template <class KEY, int BITS, class HASH_ALGORITHM>
void swap(CountMinSketch<KEY, BITS, HASH_ALGORITHM>& a,
          CountMinSketch<KEY, BITS, HASH_ALGORITHM>& b);

// ============================================================================
//                             INLINE DEFINITIONS
// ============================================================================

                            // --------------------
                            // class CountMinSketch
                            // --------------------

// PRIVATE CLASS METHODS
template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bsl::size_t CountMinSketch<KEY, BITS, HASH_ALGORITHM>::numCounters(
                                                         bsl::size_t width,
                                                         int         depth)
{
    BSLS_ASSERT(0 < width);
    BSLS_ASSERT(0 < depth);

    return static_cast<bsl::size_t>(depth) * width;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bsl::uint64_t CountMinSketch<KEY, BITS, HASH_ALGORITHM>::saturatingAdd(
                                                         bsl::uint64_t value,
                                                         bsl::uint64_t count)
{
    return count >= ~value ? ~bsl::uint64_t(0) : value + count;
}

// PRIVATE ACCESSORS
template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bsl::uint64_t CountMinSketch<KEY, BITS, HASH_ALGORITHM>::estimateBound() const
{
    return d_totalCount < maxValue() ? d_totalCount : maxValue();
}

// CLASS METHODS
template <class KEY, int BITS, class HASH_ALGORITHM>
int CountMinSketch<KEY, BITS, HASH_ALGORITHM>::depthForDelta(double delta)
{
    BSLS_ASSERT(0 < delta);
    BSLS_ASSERT(delta < 1);

    const int depth = static_cast<int>(bsl::ceil(-bsl::log(delta)));
    return depth < 1 ? 1 : depth;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bsl::uint64_t CountMinSketch<KEY, BITS, HASH_ALGORITHM>::maxValue()
{
    return CounterArray::maxValue();
}

template <class KEY, int BITS, class HASH_ALGORITHM>
bsl::size_t
CountMinSketch<KEY, BITS, HASH_ALGORITHM>::widthForEpsilon(double epsilon)
{
    BSLS_ASSERT(0 < epsilon);

    const double width = bsl::ceil(2.718281828459045 / epsilon);

    BSLS_ASSERT(width < 4503599627370496.0);  // 2^52

    return static_cast<bsl::size_t>(width);
}

// CREATORS
template <class KEY, int BITS, class HASH_ALGORITHM>
inline
CountMinSketch<KEY, BITS, HASH_ALGORITHM>::CountMinSketch()
: d_counters()
, d_width(0)
, d_depth(0)
, d_totalCount(0)
, d_hasher(0)
{
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
CountMinSketch<KEY, BITS, HASH_ALGORITHM>::CountMinSketch(
                                             const allocator_type& allocator)
: d_counters(allocator)
, d_width(0)
, d_depth(0)
, d_totalCount(0)
, d_hasher(0)
{
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
CountMinSketch<KEY, BITS, HASH_ALGORITHM>::CountMinSketch(
                                             bsl::size_t           width,
                                             int                   depth,
                                             const allocator_type& allocator)
: d_counters(numCounters(width, depth), allocator)
, d_width(width)
, d_depth(depth)
, d_totalCount(0)
, d_hasher(0)
{
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
CountMinSketch<KEY, BITS, HASH_ALGORITHM>::CountMinSketch(
                                             bsl::size_t           width,
                                             int                   depth,
                                             bsl::uint64_t         seed,
                                             const allocator_type& allocator)
: d_counters(numCounters(width, depth), allocator)
, d_width(width)
, d_depth(depth)
, d_totalCount(0)
, d_hasher(seed)
{
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
CountMinSketch<KEY, BITS, HASH_ALGORITHM>::CountMinSketch(
                                            const CountMinSketch&  original,
                                            const allocator_type&  allocator)
: d_counters(original.d_counters, allocator)
, d_width(original.d_width)
, d_depth(original.d_depth)
, d_totalCount(original.d_totalCount)
, d_hasher(original.d_hasher)
{
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
CountMinSketch<KEY, BITS, HASH_ALGORITHM>::CountMinSketch(
             bslmf::MovableRef<CountMinSketch> original) BSLS_KEYWORD_NOEXCEPT
: d_counters(MoveUtil::move(MoveUtil::access(original).d_counters))
, d_width(MoveUtil::access(original).d_width)
, d_depth(MoveUtil::access(original).d_depth)
, d_totalCount(MoveUtil::access(original).d_totalCount)
, d_hasher(MoveUtil::access(original).d_hasher)
{
    CountMinSketch& lvalue = original;

    // The move constructor of `CounterArray` left `lvalue.d_counters` empty.

    lvalue.d_width      = 0;
    lvalue.d_depth      = 0;
    lvalue.d_totalCount = 0;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
CountMinSketch<KEY, BITS, HASH_ALGORITHM>::CountMinSketch(
                                 bslmf::MovableRef<CountMinSketch> original,
                                 const allocator_type&             allocator)
: d_counters(MoveUtil::move(MoveUtil::access(original).d_counters), allocator)
, d_width(MoveUtil::access(original).d_width)
, d_depth(MoveUtil::access(original).d_depth)
, d_totalCount(MoveUtil::access(original).d_totalCount)
, d_hasher(MoveUtil::access(original).d_hasher)
{
    CountMinSketch& lvalue = original;

    if (lvalue.get_allocator() == allocator) {
        // The counters were moved, leaving `lvalue.d_counters` empty.

        lvalue.d_width      = 0;
        lvalue.d_depth      = 0;
        lvalue.d_totalCount = 0;
    }
}

// MANIPULATORS
template <class KEY, int BITS, class HASH_ALGORITHM>
CountMinSketch<KEY, BITS, HASH_ALGORITHM>&
CountMinSketch<KEY, BITS, HASH_ALGORITHM>::operator=(
                                                     const CountMinSketch& rhs)
{
    // The assignment of the counters provides the strong guarantee, and the
    // assignments of the other members cannot throw.

    d_counters   = rhs.d_counters;
    d_width      = rhs.d_width;
    d_depth      = rhs.d_depth;
    d_totalCount = rhs.d_totalCount;
    d_hasher     = rhs.d_hasher;

    return *this;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
CountMinSketch<KEY, BITS, HASH_ALGORITHM>&
CountMinSketch<KEY, BITS, HASH_ALGORITHM>::operator=(
                                         bslmf::MovableRef<CountMinSketch> rhs)
{
    CountMinSketch& lvalue = rhs;

    if (this != &lvalue) {
        if (get_allocator() == lvalue.get_allocator()) {
            CountMinSketch other(MoveUtil::move(lvalue));
            swap(other);
        }
        else {
            CountMinSketch other(lvalue, get_allocator());
            swap(other);
        }
    }
    return *this;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
void CountMinSketch<KEY, BITS, HASH_ALGORITHM>::clear()
{
    d_counters.reset();
    d_totalCount = 0;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
void CountMinSketch<KEY, BITS, HASH_ALGORITHM>::halve()
{
    d_counters.halveAll();
    d_totalCount >>= 1;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
bsl::uint64_t CountMinSketch<KEY, BITS, HASH_ALGORITHM>::increment(
                                                     const KEY&    key,
                                                     bsl::uint64_t count)
{
    if (0 == count) {
        return estimate(key);                                         // RETURN
    }

    const bsl::uint64_t hash = d_hasher(key);

    d_totalCount = saturatingAdd(d_totalCount, count);

    bsl::uint64_t result = estimateBound();
    if (0 == d_depth) {
        return result;                                                // RETURN
    }

    bsl::uint64_t column;
    bsl::uint64_t step;
    HashUtil::initProbe(&column, &step, hash, d_width);

    bsl::size_t rowStart = 0;
    for (int i = 0; i < d_depth; ++i, rowStart += d_width) {
        const bsl::uint64_t value = d_counters.add(
                                 rowStart + static_cast<bsl::size_t>(column),
                                 count);
        if (value < result) {
            result = value;
        }
        HashUtil::advanceProbe(&column, step, d_width);
    }
    return result;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
bsl::uint64_t CountMinSketch<KEY, BITS, HASH_ALGORITHM>::incrementConservative(
                                                     const KEY&    key,
                                                     bsl::uint64_t count)
{
    if (0 == count) {
        return estimate(key);                                         // RETURN
    }

    const bsl::uint64_t hash = d_hasher(key);

    d_totalCount = saturatingAdd(d_totalCount, count);

    if (0 == d_depth) {
        return estimateBound();                                       // RETURN
    }

    bsl::uint64_t firstColumn;
    bsl::uint64_t step;
    HashUtil::initProbe(&firstColumn, &step, hash, d_width);

    // First pass: compute the current estimate.

    bsl::uint64_t column   = firstColumn;
    bsl::uint64_t minimum  = maxValue();
    bsl::size_t   rowStart = 0;
    for (int i = 0; i < d_depth; ++i, rowStart += d_width) {
        const bsl::uint64_t value = d_counters[rowStart
                                          + static_cast<bsl::size_t>(column)];
        if (value < minimum) {
            minimum = value;
        }
        HashUtil::advanceProbe(&column, step, d_width);
    }

    // Second pass: raise the counters below the new estimate.  Note that
    // `minimum + count` does not exceed the (new) total count.

    const bsl::uint64_t target = count >= maxValue() - minimum
                                 ? maxValue()
                                 : minimum + count;

    column   = firstColumn;
    rowStart = 0;
    for (int i = 0; i < d_depth; ++i, rowStart += d_width) {
        d_counters.raise(rowStart + static_cast<bsl::size_t>(column), target);
        HashUtil::advanceProbe(&column, step, d_width);
    }
    return target;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
void CountMinSketch<KEY, BITS, HASH_ALGORITHM>::merge(
                                                   const CountMinSketch& other)
{
    BSLS_ASSERT(d_width  == other.d_width);
    BSLS_ASSERT(d_depth  == other.d_depth);
    BSLS_ASSERT(d_hasher == other.d_hasher);

    d_counters.addAll(other.d_counters);
    d_totalCount = saturatingAdd(d_totalCount, other.d_totalCount);
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
void CountMinSketch<KEY, BITS, HASH_ALGORITHM>::swap(CountMinSketch& other)
{
    BSLS_ASSERT(get_allocator() == other.get_allocator());

    d_counters.swap(other.d_counters);
    bslalg::SwapUtil::swap(&d_width,      &other.d_width);
    bslalg::SwapUtil::swap(&d_depth,      &other.d_depth);
    bslalg::SwapUtil::swap(&d_totalCount, &other.d_totalCount);
    bslalg::SwapUtil::swap(&d_hasher,     &other.d_hasher);
}

// ACCESSORS
template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bsl::uint64_t CountMinSketch<KEY, BITS, HASH_ALGORITHM>::counter(
                                                    int         row,
                                                    bsl::size_t column) const
{
    BSLS_ASSERT_SAFE(0 <= row);
    BSLS_ASSERT_SAFE(row < d_depth);
    BSLS_ASSERT_SAFE(column < d_width);

    return d_counters[static_cast<bsl::size_t>(row) * d_width + column];
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
double CountMinSketch<KEY, BITS, HASH_ALGORITHM>::delta() const
{
    BSLS_ASSERT_SAFE(0 < d_depth);

    return bsl::exp(-static_cast<double>(d_depth));
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
int CountMinSketch<KEY, BITS, HASH_ALGORITHM>::depth() const
{
    return d_depth;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
double CountMinSketch<KEY, BITS, HASH_ALGORITHM>::epsilon() const
{
    BSLS_ASSERT_SAFE(0 < d_width);

    return 2.718281828459045 / static_cast<double>(d_width);
}

template <class KEY, int BITS, class HASH_ALGORITHM>
bsl::uint64_t
CountMinSketch<KEY, BITS, HASH_ALGORITHM>::estimate(const KEY& key) const
{
    const bsl::uint64_t hash = d_hasher(key);

    bsl::uint64_t result = estimateBound();
    if (0 == d_depth) {
        return result;                                                // RETURN
    }

    bsl::uint64_t column;
    bsl::uint64_t step;
    HashUtil::initProbe(&column, &step, hash, d_width);

    bsl::size_t rowStart = 0;
    for (int i = 0; i < d_depth; ++i, rowStart += d_width) {
        const bsl::uint64_t value = d_counters[rowStart
                                          + static_cast<bsl::size_t>(column)];
        if (value < result) {
            result = value;
        }
        HashUtil::advanceProbe(&column, step, d_width);
    }
    return result;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bsl::size_t CountMinSketch<KEY, BITS, HASH_ALGORITHM>::numBytes() const
{
    return d_counters.numBytes();
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bsl::uint64_t CountMinSketch<KEY, BITS, HASH_ALGORITHM>::seed() const
{
    return d_hasher.seed();
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bsl::uint64_t CountMinSketch<KEY, BITS, HASH_ALGORITHM>::totalCount() const
{
    return d_totalCount;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bsl::size_t CountMinSketch<KEY, BITS, HASH_ALGORITHM>::width() const
{
    return d_width;
}

                                  // Aspects

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
typename CountMinSketch<KEY, BITS, HASH_ALGORITHM>::allocator_type
CountMinSketch<KEY, BITS, HASH_ALGORITHM>::get_allocator() const
{
    return d_counters.get_allocator();
}

template <class KEY, int BITS, class HASH_ALGORITHM>
bsl::ostream& CountMinSketch<KEY, BITS, HASH_ALGORITHM>::print(
                                            bsl::ostream& stream,
                                            int           level,
                                            int           spacesPerLevel) const
{
    if (stream.bad()) {
        return stream;                                                // RETURN
    }

    bslim::Printer printer(&stream, level, spacesPerLevel);
    printer.start();
    printer.printAttribute("width",      d_width);
    printer.printAttribute("depth",      d_depth);
    printer.printAttribute("seed",       d_hasher.seed());
    printer.printAttribute("totalCount", d_totalCount);
    printer.end();

    return stream;
}

}  // close package namespace

// FREE OPERATORS
template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bool bdlsk::operator==(const CountMinSketch<KEY, BITS, HASH_ALGORITHM>& lhs,
                       const CountMinSketch<KEY, BITS, HASH_ALGORITHM>& rhs)
{
    return lhs.d_width      == rhs.d_width
        && lhs.d_depth      == rhs.d_depth
        && lhs.d_hasher     == rhs.d_hasher
        && lhs.d_totalCount == rhs.d_totalCount
        && lhs.d_counters   == rhs.d_counters;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bool bdlsk::operator!=(const CountMinSketch<KEY, BITS, HASH_ALGORITHM>& lhs,
                       const CountMinSketch<KEY, BITS, HASH_ALGORITHM>& rhs)
{
    return !(lhs == rhs);
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bsl::ostream& bdlsk::operator<<(
                       bsl::ostream&                                    stream,
                       const CountMinSketch<KEY, BITS, HASH_ALGORITHM>& sketch)
{
    return sketch.print(stream, 0, -1);
}

// FREE FUNCTIONS
template <class KEY, int BITS, class HASH_ALGORITHM>
void bdlsk::swap(CountMinSketch<KEY, BITS, HASH_ALGORITHM>& a,
                 CountMinSketch<KEY, BITS, HASH_ALGORITHM>& b)
{
    typedef CountMinSketch<KEY, BITS, HASH_ALGORITHM> Sketch;

    if (a.get_allocator() == b.get_allocator()) {
        a.swap(b);
        return;                                                       // RETURN
    }

    Sketch futureA(b, a.get_allocator());
    Sketch futureB(a, b.get_allocator());

    futureA.swap(a);
    futureB.swap(b);
}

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
