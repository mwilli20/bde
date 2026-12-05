// bdlsk_hyperloglog.h                                                -*-C++-*-
#ifndef INCLUDED_BDLSK_HYPERLOGLOG
#define INCLUDED_BDLSK_HYPERLOGLOG

#include <bsls_ident.h>
BSLS_IDENT("$Id: $")

//@PURPOSE: Provide a HyperLogLog sketch estimating the count of distinct keys.
//
//@CLASSES:
//  bdlsk::HyperLogLog: cardinality sketch of keys with a seeded 64-bit hash
//  bdlsk::HyperLogLog_Imp: (component-private) estimator and hash fields
//
//@SEE_ALSO: bdlsk_seededhasher, bdlsk_packedcounterarray, bdlsk_bloomfilter
//
//@DESCRIPTION: This component defines a class template, `bdlsk::HyperLogLog`,
// that implements a HyperLogLog sketch: a small, fixed-size, probabilistic
// summary of a stream of keys of the (template parameter) type `KEY` that
// estimates the number of *distinct* keys in the stream (its *cardinality*),
// with a relative standard error of about `1.04 / sqrt(m)` using `m` small
// registers, whatever the number of keys.  The keys themselves are not
// stored, and inserting a key that was already inserted does not change the
// sketch.
//
// A HyperLogLog sketch consists of `m = 2^p` registers, initially all 0,
// where `p` is the *precision* of the sketch.  Inserting a key computes a
// 64-bit hash value of the key; the first `p` bits of the hash value select a
// register, and the register is set to the maximum of its value and the
// *rank* of the remaining `64 - p` bits (the number of leading zero bits plus
// 1, or `65 - p` if they are all 0).  A rank of `r` occurs with probability
// `2^-r`, so the registers record, for `m` random subsets of the distinct
// keys, the logarithm of the size of each subset; the cardinality is
// estimated from all the registers.
//
// See: P. Flajolet, E. Fusy, O. Gandouet, F. Meunier, "HyperLogLog: the
// analysis of a near-optimal cardinality estimation algorithm", Proceedings
// of the 2007 Conference on Analysis of Algorithms (AofA 2007).
//
///Attributes
///----------
// The salient attributes of a `bdlsk::HyperLogLog` are:
//
// * `precision`: the number, `p`, of hash bits selecting a register; the
//   sketch has `m = 2^p` registers.
// * `seed`: the 64-bit seed of the hash function.
// * `isSparse`: whether the sketch uses the sparse representation (see
//   {Sparse Representation}).
// * The content of the sketch: the registers (i.e., the result of
//   `registerValue` for each index in `[0 .. numRegisters() - 1]`) of a
//   dense sketch, or the sparse entries of a sparse sketch.
//
// The allocator of a sketch, and the width of its registers, are *not*
// salient attributes.  Note that two sketches having the same `precision`,
// `seed`, and representation into which the same *set* of keys has been
// inserted (in any order, any number of times) have the same value, unless
// only one of them was converted from the sparse representation (see
// {Sparse Representation}).
//
///Estimator and Error Bounds
///--------------------------
// `estimate` returns the cardinality estimate of the improved estimator of
// Ertl, computed from the histogram of the register values.  This estimator
// is nearly unbiased over the whole range of cardinalities, from 0 to well
// beyond `2^50`, without the empirical bias-correction tables of HLL++
// (Heule et al.) and without switching between estimators: for small
// cardinalities (when many registers are 0) it behaves as linear counting,
// and for large ones as the harmonic-mean estimator of the original
// HyperLogLog paper.  Because the hash values have 64 bits, no correction is
// needed for large cardinalities.  Note that the estimate of a sketch into
// which a single key was inserted is slightly more than 1 (up to about
// 1.03), not exactly 1.
//
// See: O. Ertl, "New cardinality estimation algorithms for HyperLogLog
// sketches", arXiv:1702.01284, 2017.
//
// The relative standard error of the estimate, `standardError()`, is about
// `1.04 / sqrt(m)`: for a cardinality `n`, the estimate lies in
// `n * (1 +/- standardError())` about 68% of the time, in
// `n * (1 +/- 2 * standardError())` about 95% of the time, and in
// `n * (1 +/- 3 * standardError())` about 99.7% of the time (the error is
// approximately normally distributed).  For cardinalities much smaller than
// `m` the error is much smaller (the estimate is then nearly exact).  The
// following table shows the memory used by the registers (with the default
// 6-bit registers) and the standard error for several precisions:
// ```
// +-----------+-----------+-----------+----------------+
// | precision | registers |  memory   | standard error |
// +-----------+-----------+-----------+----------------+
// |     4     |        16 |      16 B |     26.0%      |
// |     8     |       256 |     208 B |      6.5%      |
// |    10     |     1,024 |     824 B |      3.25%     |
// |    12     |     4,096 |   3.2 KiB |      1.63%     |
// |    14     |    16,384 |  12.8 KiB |      0.81%     |
// |    16     |    65,536 |  51.2 KiB |      0.41%     |
// |    18     |   262,144 | 204.8 KiB |      0.20%     |
// +-----------+-----------+-----------+----------------+
// ```
// The class method `precisionForStandardError` computes the smallest
// precision achieving a given standard error.  Note that these bounds assume
// that the hash values of distinct keys behave as independent, uniformly
// distributed random values (see {Hashing}).
//
///Register Width
///--------------
// Each register is the (template parameter) `BITS` bits wide (by default, 6),
// where `6 <= BITS <= 8`, and the registers are stored packed in a
// `bdlsk::PackedCounterArray<BITS>` (see {`bdlsk_packedcounterarray`}): 6-bit
// registers are packed 10 to a 64-bit word (0.8 bytes per register), 7-bit
// registers 9 to a word, and 8-bit registers occupy one byte each.  A
// register holds a rank in `[0 .. 65 - p]`, i.e., at most 61, which fits in 6
// bits for every supported precision.  The register width affects only the
// memory used and the speed (see {Performance}): the estimates, the value of
// a sketch, and its BDEX representation do not depend on it.
//
///Sparse Representation
///---------------------
// A sketch created with the `e_SPARSE` representation (see the constructors)
// starts in the *sparse* representation of HLL++: rather than `m` registers,
// it stores a sorted array of 32-bit *entries*, one for each distinct value
// of the first 25 bits of the hash values of the inserted keys, holding these
// 25 bits and the rank of the remaining 39 bits.  This is exactly a
// HyperLogLog sketch of precision 25 from which the registers that are 0 are
// omitted.  A sparse sketch therefore uses memory proportional to the number
// of distinct keys inserted (4 bytes per entry), which is much less than the
// `m` registers while few keys were inserted, and its estimate (computed for
// precision 25) is much more accurate: nearly exact up to thousands of keys.
//
// When a sparse sketch would need more entries than the bytes of the
// registers of a dense sketch of the same precision divided by 4 (i.e., when
// it would use more memory than a dense sketch), it is converted to the dense
// representation, which it keeps from then on (`clear` does not convert it
// back).  The registers of the converted sketch are exactly those of a dense
// sketch into which the same keys were inserted, so the converted sketch
// compares equal to such a dense sketch (having the same seed and
// precision), whereas a sparse sketch never compares equal to a dense one.
// `registerValue` returns the register values of either representation.
//
// Use the sparse representation when a large number of sketches, most of
// which receive few keys, must be kept (e.g., one per user or per page);
// otherwise, prefer the default dense representation, whose `insert` is
// faster and never allocates memory.
//
// See: S. Heule, M. Nunkesser, A. Hall, "HyperLogLog in Practice: Algorithmic
// Engineering of a State of The Art Cardinality Estimation Algorithm",
// Proceedings of EDBT 2013.
//
///Merging
///-------
// `merge` sets each register of a sketch to the maximum of its value and the
// value of the corresponding register of another sketch having the same
// `precision` and `seed` (whatever the representations of the two
// sketches).  The result has the same registers as the sketch that would
// result from inserting into one sketch all the keys inserted into the
// other, so its estimate is the estimated cardinality of the *union* of the
// two streams.  Sketches of parts of a stream can therefore be built
// separately (e.g., in different threads or processes, or for different time
// periods) and then combined.  The union of two sparse sketches remains
// sparse unless it has too many entries; merging a dense sketch into a
// sparse one converts the sparse one to the dense representation.  Sketches
// having different parameters cannot be merged.
//
///Hashing
///-------
// A `bdlsk::HyperLogLog` hashes a key by applying the (template parameter)
// `HASH_ALGORITHM` (by default, `bslh::DefaultSeededHashAlgorithm`), seeded by
// the `seed` of the sketch, to the key through the `hashAppend` customization
// point described in `bslh_hash` (see `bdlsk_seededhasher`).  Hence `KEY` can
// be any type for which `hashAppend` is defined, including the fundamental
// types, `bsl::string`, and user-defined types that define a `hashAppend`
// free function for their salient attributes.  Note that keys that are equal
// must hash identically.  The first (most significant) bits of the 64-bit
// hash value select the register, so all 64 bits of the hash value must be
// well distributed.
//
// The seed of a sketch defaults to 0; supply a randomly chosen seed if the
// keys can be chosen by an adversary (see {`bdlsk_seededhasher`|Choosing a
// Seed}).  Sketches built with the same seed (and precision) in different
// processes can be compared and merged.
//
///BDEX Streaming
///--------------
// `bdlsk::HyperLogLog` supports BDEX streaming (see the `bslx` package).
// Version 1 of the format is, in order: the precision (`Int32`), the
// representation (`Int8`: 0 for dense, 1 for sparse), and the seed
// (`Uint64`), followed, for a dense sketch, by the `2^precision` register
// values (`Uint8` each), or, for a sparse sketch, by the number of entries
// (`Uint32`) and the entries in increasing order (`Uint32` each: the first 25
// bits of the hash value shifted left by 6, plus the rank of the remaining
// 39 bits).  The format does not depend on the register width.
// `bdexStreamIn` invalidates the stream, and leaves the sketch unchanged, if
// the data are incomplete or describe an invalid sketch: a precision outside
// `[k_MIN_PRECISION .. k_MAX_PRECISION]`, an unknown representation, a
// register value greater than `65 - precision`, more than `2^25` entries,
// entries not in strictly increasing order of their first 25 bits, or a rank
// outside `[1 .. 40]`.  A sparse representation having more entries than a
// sparse sketch of this type may hold is converted to the dense
// representation.  The memory allocated while reading is bounded by the size
// of the registers (at most `2^18` of them) and of the data actually present
// in the stream.
//
// The streamed data contain the seed but not the hashing algorithm: a sketch
// must be streamed in by a `HyperLogLog` having the same `KEY` and
// `HASH_ALGORITHM` as the one that streamed it out.  Since the hash values of
// `bslh::DefaultSeededHashAlgorithm` may change between releases of BDE, use
// a stable algorithm (e.g., `bslh::SipHashAlgorithm`) for sketches that are
// stored or sent between processes built separately.
//
///Memory Use
///----------
// The `2^p` registers of a dense sketch are allocated, in one block, by the
// constructor, so no `insert` into a dense sketch allocates memory or throws
// an exception.  A sparse sketch allocates its entries as they are inserted,
// and its registers when it is converted to the dense representation.  A
// sketch that was the source of a move operation (unless the allocators
// differ) is left an empty *sparse* sketch, having the same precision and
// seed, that uses no memory.  `clear` does not release memory.
//
///Exception Safety
///----------------
// The constructors (except those creating a sparse sketch), the copy- and
// move-assignment operators, `bdexStreamIn`, the free `swap` function (when
// the two sketches have different allocators), and, for a sparse sketch,
// `insert` and `merge` may allocate memory.  These operations provide the
// strong exception-safety guarantee, except that the free `swap` function
// provides the basic guarantee, and all other operations provide the no-throw
// guarantee (see {`bsldoc_glossary`|Exception Safety}), unless `hashAppend`
// or `HASH_ALGORITHM` throws (in which case the sketch is unchanged).
//
///Thread Safety
///-------------
// `bdlsk::HyperLogLog` is *const* *thread-safe*: accessors may be invoked
// concurrently from multiple threads on the same object, but a manipulator
// may not be invoked concurrently with any other method on the same object.
//
///Performance
///-----------
// The following measurements were taken on an ARM64 (`aarch64`, Qualcomm,
// 12 cores, WSL2) machine with g++ at `-O2` (test case -1 of the test
// driver; ranges over three runs).  The distinct keys of a stream of
// 10,000,000 `bsl::uint64_t` keys, drawn uniformly from a universe of `U`
// keys, were counted by dense sketches of several precisions, and exactly by
// `bsl::unordered_set<bsl::uint64_t>` ("uset") and
// `bdlc::FlatHashSet<bsl::uint64_t>` ("fset"):
// ```
// +-------------+-----------+-------------------+-----------------------+
// |      U      | distinct  |    insert (ns)    | memory (bytes) of the |
// |             |   keys    | HLL   uset   fset |     uset      fset    |
// +-------------+-----------+-------------------+-----------------------+
// |      10,000 |    10,000 | 6-10  10-12   4-5 |   514,920    147,456  |
// |   1,000,000 |   999,958 | 6-10  64-67 23-24 |   41.7 MB    18.9 MB  |
// | 100,000,000 | 9,515,920 | 6-9  451-463 93-96|  403.1 MB   151.0 MB  |
// +-------------+-----------+-------------------+-----------------------+
// ```
// The insertion time of a dense sketch did not depend on the precision (10 to
// 16) or on the register width (6 or 8 bits).  The measured relative errors
// (identical for both register widths), the memory of the registers, and the
// time of one call to `estimate`, which visits every register, were:
// ```
// +-----+---------+----------+----------+----------+-------------+-----------+
// |  p  |   std   | U = 10^4 | U = 10^6 | U = 10^8 |   memory    | estimate()|
// |     |  error  |          |          |          | 6 / 8 bits  |  (6 bits) |
// +-----+---------+----------+----------+----------+-------------+-----------+
// | 10  |  3.25%  |  +3.92%  |  +7.33%  |  +1.34%  |   824 / 1 K |   1.2 us  |
// | 14  |  0.81%  |  -0.01%  |  -1.44%  |  +0.35%  |  13 K / 16 K| 18-32 us  |
// | 16  |  0.41%  |  +0.02%  |  +0.29%  |  -0.20%  |  51 K / 64 K| 84-218 us |
// +-----+---------+----------+----------+----------+-------------+-----------+
// ```
// Every error was within 2.3 standard errors.  With 8-bit registers,
// `estimate` took 0.8-1.2 us, 12-39 us, and 50-195 us for these precisions,
// about the same or up to 3 times faster than with 6-bit registers, for 25%
// more memory; the default, 6 bits, favors memory.
//
// For many small sketches, the following table shows the time per key of
// inserting `n` distinct keys into a new sketch of precision 14 (or set) and
// calling `estimate` once, and the memory of one sketch (or set):
// ```
// +-------+---------+-------------+-------+--------+--------+--------+
// |       |    time per key (ns)          |   memory (bytes)         |
// |   n   |  sparse |    dense    |  fset | sparse |  dense |  fset  |
// +-------+---------+-------------+-------+--------+--------+--------+
// |    10 | 102-104 | 4,250-4,543 | 13-14 |     64 | 13,112 |    144 |
// |   100 |      95 |     429-435 | 25-30 |    512 | 13,112 |  1,152 |
// | 1,000 | 122-125 |       51-56 | 35-40 |  4,096 | 13,112 | 18,432 |
// | 3,000 | 179-188 |       23-28 | 26-27 | 13,112 | 13,112 | 36,864 |
// +-------+---------+-------------+-------+--------+--------+--------+
// ```
// The sparse sketches were nearly exact (mean error at most 0.001%); at
// 3,000 keys they had converted to the dense representation.
//
// The sketch was faster than both exact sets once the set no longer fit in
// the cache (1,000,000 distinct keys and more), and used 3 to 5 orders of
// magnitude less memory, but was slower than `bdlc::FlatHashSet` for 10,000
// keys.  Use a `bdlsk::HyperLogLog` when the number of distinct keys is large
// (or unbounded), an estimate within a few standard errors is acceptable, or
// sketches must be combined (e.g., the union of the keys seen by several
// processes); prefer an exact set (e.g., `bdlc::FlatHashSet`) when the
// distinct keys fit comfortably in memory, or when the exact count or the
// keys themselves are needed.  Use the sparse representation for many
// sketches of mostly few keys: it uses less memory than a dense sketch (and
// than an exact set), at the price of slower insertions than either.
//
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
// typedef bdlsk::HyperLogLog<int> Sketch;
//
// const int precision = Sketch::precisionForStandardError(0.01);
// assert(14 == precision);
// ```
// Then, we create a sketch, and insert the identifiers of 200,000 visits made
// by 50,000 distinct visitors (each visiting 4 times):
// ```
// bslma::TestAllocator oa("object");
//
// Sketch visitors(precision, &oa);
//
// for (int i = 0; i < 200000; ++i) {
//     visitors.insert(i % 50000);
// }
// ```
// Next, we observe that the estimated number of unique visitors is within 4%
// (about 4 standard errors) of 50,000:
// ```
// const double estimate = visitors.estimate();
// assert(48000 < estimate && estimate < 52000);
// assert(visitors.standardError() < 0.01);
// ```
// Finally, we observe that the sketch uses about 13 KiB (16,384 registers of
// 6 bits), whatever the number of visitors:
// ```
// assert(13112 == visitors.numBytes());
// assert(13112 == oa.numBytesInUse());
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
// const bsl::uint64_t seed = 0x5eedULL;
//
// bdlsk::HyperLogLog<bsl::string> serverA(12, seed, &oa);
// bdlsk::HyperLogLog<bsl::string> serverB(12, seed, &oa);
//
// for (int i = 0; i < 4000; ++i) {
//     bsl::ostringstream name;
//     name << "user" << i;
//     if (i < 3000) {
//         serverA.insert(name.str());
//     }
//     if (i >= 2000) {
//         serverB.insert(name.str());
//     }
// }
// ```
// Then, we merge the second sketch into a copy of the first:
// ```
// bdlsk::HyperLogLog<bsl::string> both(serverA, &oa);
// both.merge(serverB);
// ```
// Finally, we observe that the estimate of the union is close to 4,000, the
// number of distinct names, whereas the sum of the two estimates is close to
// 5,000:
// ```
// assert(3800 < both.estimate() && both.estimate() < 4200);
// assert(4800 < serverA.estimate() + serverB.estimate());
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
// Sketch page(14, 0, Sketch::e_SPARSE, &oa);
// for (int i = 0; i < 100; ++i) {
//     page.insert(i);
// }
// ```
// Then, we observe that the sketch is still sparse, uses much less memory
// than the 13 KiB of a dense sketch, and that its estimate is nearly exact:
// ```
// assert(page.isSparse());
// assert(page.numBytes() <= 4 * 128);
// assert(99.5 < page.estimate() && page.estimate() < 100.5);
// ```
// Finally, we observe that, after many more insertions, the sketch converts
// itself to the dense representation, using no more memory than a dense
// sketch:
// ```
// for (int i = 100; i < 100000; ++i) {
//     page.insert(i);
// }
// assert(!page.isSparse());
// assert(13112 == page.numBytes());
// ```

#include <bdlscm_version.h>

#include <bdlsk_packedcounterarray.h>
#include <bdlsk_seededhasher.h>

#include <bdlb_bitutil.h>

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
#include <bsls_types.h>

#include <bsl_algorithm.h>
#include <bsl_cmath.h>
#include <bsl_cstddef.h>
#include <bsl_cstdint.h>
#include <bsl_ostream.h>
#include <bsl_vector.h>

namespace BloombergLP {
namespace bdlsk {

template <class KEY, int BITS, class HASH_ALGORITHM>
class HyperLogLog;

template <class KEY, int BITS, class HASH_ALGORITHM>
bool operator==(const HyperLogLog<KEY, BITS, HASH_ALGORITHM>& lhs,
                const HyperLogLog<KEY, BITS, HASH_ALGORITHM>& rhs);

                          // ======================
                          // struct HyperLogLog_Imp
                          // ======================

/// This component-private utility `struct` provides the non-template parts
/// of `HyperLogLog`: the cardinality estimator, and the functions computing
/// the register index and rank of a hash value, and the sparse entry of a
/// hash value (see {Sparse Representation}).
struct HyperLogLog_Imp {

    // TYPES
    enum {
        k_SPARSE_PRECISION = 25,  // precision of the sparse representation

        k_RANK_BITS        = 6,   // low bits of a sparse entry holding the
                                  // rank

        k_MAX_SPARSE_RANK  = 64 - k_SPARSE_PRECISION + 1
                                  // maximum rank in a sparse entry (40)
    };

    // CLASS METHODS

    /// Return the index of the register of the specified `hash` in a dense
    /// sketch having the specified `precision`, i.e., the first `precision`
    /// bits of `hash`.  The behavior is undefined unless
    /// `1 <= precision <= 63`.
    static bsl::size_t denseIndex(bsl::uint64_t hash, int precision);

    /// Return the index of the register of the specified sparse `entry` in a
    /// dense sketch having the specified `precision`.  The behavior is
    /// undefined unless `1 <= precision <= k_SPARSE_PRECISION`.
    static bsl::size_t denseIndexOfEntry(bsl::uint32_t entry, int precision);

    /// Return the rank of the specified `hash` in a dense sketch having the
    /// specified `precision`, i.e., the number of leading 0 bits of the last
    /// `64 - precision` bits of `hash` plus 1, or `65 - precision` if these
    /// bits are all 0.  The behavior is undefined unless
    /// `1 <= precision <= 63`.
    static int denseRank(bsl::uint64_t hash, int precision);

    /// Return the rank, in a dense sketch having the specified `precision`,
    /// of the hash values represented by the specified sparse `entry`.  The
    /// behavior is undefined unless `1 <= precision < k_SPARSE_PRECISION`,
    /// and the rank of `entry` is in `[1 .. k_MAX_SPARSE_RANK]`.
    static int denseRankOfEntry(bsl::uint32_t entry, int precision);

    /// Return the cardinality estimate of Ertl's improved estimator for a
    /// sketch having the specified `numRegisters` registers and `q + 1` as
    /// the maximum register value, from the specified `histogram` of its
    /// register values (`histogram[k]` is the number of registers holding
    /// `k`, for `k` in `[0 .. q + 1]`); return 0 if every register is 0, and
    /// positive infinity if every register holds `q + 1`.  The behavior is
    /// undefined unless `1 <= q`, `1 <= numRegisters`, and the sum of
    /// `histogram[0 .. q + 1]` is `numRegisters`.
    static double estimate(const bsl::uint64_t *histogram,
                           int                  q,
                           bsl::uint64_t        numRegisters);

    /// Return the value of the function `sigma(x) = x + sum(x^(2^k) 2^(k-1))`
    /// (summing over `1 <= k`) of Ertl's estimator for the specified `x`, or
    /// positive infinity if `1 == x`.  The behavior is undefined unless
    /// `0 <= x <= 1`.
    static double sigma(double x);

    /// Return the sparse entry of the specified `hash`: the first
    /// `k_SPARSE_PRECISION` bits of `hash`, shifted left by `k_RANK_BITS`,
    /// plus the rank of the remaining bits (see `denseRank`).
    static bsl::uint32_t sparseEntry(bsl::uint64_t hash);

    /// Return the value of the function
    /// `tau(x) = (1 - x - sum((1 - x^(2^-k))^2 2^-k)) / 3` (summing over
    /// `1 <= k`) of Ertl's estimator for the specified `x`.  The behavior is
    /// undefined unless `0 <= x <= 1`.
    static double tau(double x);
};

                             // =================
                             // class HyperLogLog
                             // =================

/// This value-semantic class template implements a HyperLogLog sketch of the
/// distinct keys of the (template parameter) type `KEY`, using registers of
/// the (template parameter) `BITS` bits, and hashing keys with the (template
/// parameter) `HASH_ALGORITHM` (which must meet the requirements of a seeded
/// `bslh` hashing algorithm; see `bslh_seededhash`).  A `hashAppend`
/// overload accepting `HASH_ALGORITHM` must be available for `KEY`.  See
/// {`bdlsk_hyperloglog`}.
template <class KEY,
          int   BITS           = 6,
          class HASH_ALGORITHM = bslh::DefaultSeededHashAlgorithm>
class HyperLogLog {

    BSLMF_ASSERT(6 <= BITS && BITS <= 8);

    // PRIVATE TYPES
    typedef PackedCounterArray<BITS>     RegisterArray;
    typedef bsl::vector<bsl::uint32_t>   EntryArray;
    typedef HyperLogLog_Imp              Imp;
    typedef SeededHasher<HASH_ALGORITHM> Hasher;
    typedef bslmf::MovableRefUtil        MoveUtil;

    enum {
        k_STREAM_CHUNK = 256  // values per BDEX array operation
    };

    // DATA
    RegisterArray d_registers;  // `2^d_precision` registers if dense, and
                                // empty if sparse

    EntryArray    d_entries;    // sparse entries in increasing order, one
                                // per value of their first 25 bits, if
                                // sparse, and empty if dense

    int           d_precision;  // number of hash bits selecting a register

    bool          d_isSparse;   // `true` if the sketch is sparse

    Hasher        d_hasher;     // seeded hash functor

    // FRIENDS
    friend bool operator==<>(const HyperLogLog&, const HyperLogLog&);

    // PRIVATE CLASS METHODS

    /// Raise each register of the specified `registers` of a sketch having
    /// the specified `precision` to the rank of each of the specified sparse
    /// `entries` mapped to it.
    static void foldEntries(RegisterArray     *registers,
                            const EntryArray&  entries,
                            int                precision);

    /// Return the number of bytes of the registers of a dense sketch having
    /// the specified `precision`.
    static bsl::size_t numDenseBytes(int precision);

    // PRIVATE MANIPULATORS

    /// Convert this sparse sketch to the dense representation, releasing its
    /// entries.  If an exception is thrown, this sketch is unchanged.  The
    /// behavior is undefined unless this sketch is sparse.
    void convertToDense();

    /// Insert the specified sparse `entry` into this sparse sketch,
    /// converting it to the dense representation if it would otherwise have
    /// more than `maxNumEntries()` entries.  Return `true` if the sketch
    /// changed, and `false` otherwise.  If an exception is thrown, this
    /// sketch is unchanged.  The behavior is undefined unless this sketch is
    /// sparse.
    bool insertEntry(bsl::uint32_t entry);

    // PRIVATE ACCESSORS

    /// Return the maximum number of entries of a sparse sketch having the
    /// precision of this sketch, i.e., the number of bytes of the registers
    /// of a dense sketch divided by 4.
    bsl::size_t maxNumEntries() const;

  public:
    // PUBLIC TYPES
    typedef KEY              key_type;
    typedef bsl::allocator<> allocator_type;

    /// Enumerate the representations of a sketch.
    enum Representation {
        e_DENSE  = 0,  // `2^precision` registers
        e_SPARSE = 1   // sorted entries, until there are too many
    };

    enum {
        k_BITS          = BITS,  // width of a register, in bits
        k_MIN_PRECISION = 4,     // smallest supported precision
        k_MAX_PRECISION = 18     // largest supported precision
    };

    // TRAITS
    BSLMF_NESTED_TRAIT_DECLARATION(HyperLogLog, bslma::UsesBslmaAllocator);
    BSLMF_NESTED_TRAIT_DECLARATION(HyperLogLog, bslmf::IsBitwiseMoveable);

    // CLASS METHODS

    /// Return the smallest precision in
    /// `[k_MIN_PRECISION .. k_MAX_PRECISION]` for which the relative standard
    /// error, `1.04 / sqrt(2^precision)`, is at most the specified
    /// `standardError`, or `k_MAX_PRECISION` if there is none.  The behavior
    /// is undefined unless `0 < standardError`.  See {Estimator and Error
    /// Bounds}.
    static int precisionForStandardError(double standardError);

                                // Aspects

    /// Return the maximum valid BDEX format version, as indicated by the
    /// specified `versionSelector`, to be passed to the `bdexStreamOut`
    /// method.  Note that it is highly recommended that `versionSelector`
    /// be formatted as "YYYYMMDD", a date representation.  Also note that
    /// `versionSelector` should be a *compile*-time-chosen value that
    /// selects a format version supported by both externalizer and
    /// unexternalizer.  See the `bslx` package-level documentation for more
    /// information on BDEX streaming of value-semantic types and
    /// containers.
    static int maxSupportedBdexVersion(int versionSelector);

    // CREATORS

    /// Create an empty, dense sketch having the specified `precision` (i.e.,
    /// `2^precision` registers) and a seed of 0.  Optionally specify an
    /// `allocator` (e.g., the address of a `bslma::Allocator` object) to
    /// supply memory; otherwise, the default allocator is used.  The
    /// registers are allocated by this constructor.  The behavior is
    /// undefined unless `k_MIN_PRECISION <= precision <= k_MAX_PRECISION`.
    /// Note that `precisionForStandardError` computes `precision` from an
    /// error bound.
    explicit HyperLogLog(int                   precision,
                         const allocator_type& allocator = allocator_type());

    /// Create an empty, dense sketch having the specified `precision` (i.e.,
    /// `2^precision` registers) and the specified `seed`.  Optionally specify
    /// an `allocator` (e.g., the address of a `bslma::Allocator` object) to
    /// supply memory; otherwise, the default allocator is used.  The
    /// registers are allocated by this constructor.  The behavior is
    /// undefined unless `k_MIN_PRECISION <= precision <= k_MAX_PRECISION`.
    HyperLogLog(int                   precision,
                bsl::uint64_t         seed,
                const allocator_type& allocator = allocator_type());

    /// Create an empty sketch having the specified `precision` (i.e.,
    /// `2^precision` registers), the specified `seed`, and the specified
    /// `representation`.  Optionally specify an `allocator` (e.g., the
    /// address of a `bslma::Allocator` object) to supply memory; otherwise,
    /// the default allocator is used.  The registers of a dense sketch are
    /// allocated by this constructor; a sparse sketch allocates no memory
    /// until a key is inserted (see {Sparse Representation}).  The behavior
    /// is undefined unless
    /// `k_MIN_PRECISION <= precision <= k_MAX_PRECISION`.
    HyperLogLog(int                   precision,
                bsl::uint64_t         seed,
                Representation        representation,
                const allocator_type& allocator = allocator_type());

    /// Create a sketch having the same value as the specified `original`
    /// sketch.  Optionally specify an `allocator` (e.g., the address of a
    /// `bslma::Allocator` object) to supply memory; otherwise, the default
    /// allocator is used.
    HyperLogLog(const HyperLogLog&    original,
                const allocator_type& allocator = allocator_type());

    /// Create a sketch having the same value and the same allocator as the
    /// specified `original` sketch.  `original` is left an empty, sparse
    /// sketch having the same precision and seed, and uses no memory.
    HyperLogLog(bslmf::MovableRef<HyperLogLog> original)
                                                         BSLS_KEYWORD_NOEXCEPT;

    /// Create a sketch having the same value as the specified `original`
    /// sketch, using the specified `allocator` (e.g., the address of a
    /// `bslma::Allocator` object) to supply memory.  If `original` and the
    /// newly created object have the same allocator, `original` is left an
    /// empty, sparse sketch having the same precision and seed, and no
    /// exception is thrown; otherwise, `original` is unchanged (and an
    /// exception may be thrown).
    HyperLogLog(bslmf::MovableRef<HyperLogLog> original,
                const allocator_type&          allocator);

    //! ~HyperLogLog() = default;
        // Destroy this object.

    // MANIPULATORS

    /// Assign to this object the value of the specified `rhs` sketch, and
    /// return a non-`const` reference to this object.  This operation
    /// provides the strong exception-safety guarantee, and does not allocate
    /// memory if this object and `rhs` are both dense and have the same
    /// precision.
    HyperLogLog& operator=(const HyperLogLog& rhs);

    /// Assign to this object the value of the specified `rhs` sketch, and
    /// return a non-`const` reference to this object.  The allocators of
    /// this object and `rhs` both remain unchanged.  If `rhs` and this object
    /// have the same allocator, `rhs` is left an empty, sparse sketch having
    /// the same precision and seed, and no exception is thrown; otherwise,
    /// `rhs` is unchanged (and an exception may be thrown).
    HyperLogLog& operator=(bslmf::MovableRef<HyperLogLog> rhs);

    /// Remove all keys from this sketch (i.e., set all of its registers to
    /// 0, or remove all of its entries).  The precision, seed, and
    /// representation are unchanged, and no memory is released.
    void clear();

    /// Insert the specified `key` into this sketch.  Return `true` if the
    /// sketch changed (in which case `key` had definitely not been inserted
    /// before), and `false` otherwise.  Inserting into a dense sketch never
    /// allocates memory; inserting into a sparse sketch may allocate memory,
    /// and may convert it to the dense representation (see {Sparse
    /// Representation}), in which case this method provides the strong
    /// exception-safety guarantee.
    bool insert(const KEY& key);

    /// Set each register of this sketch to the maximum of its value and the
    /// value of the corresponding register of the specified `other` sketch,
    /// so that this sketch represents the union of the keys inserted into
    /// either sketch.  If this sketch is sparse, this method may allocate
    /// memory and convert it to the dense representation (see {Merging}),
    /// and provides the strong exception-safety guarantee.  The behavior is
    /// undefined unless `other` has the same `precision` and `seed` as this
    /// sketch.  Note that `other` may be this object.
    void merge(const HyperLogLog& other);

    /// Efficiently exchange the value of this object with the value of the
    /// specified `other` object.  This method provides the no-throw
    /// exception-safety guarantee.  The behavior is undefined unless this
    /// object was created with the same allocator as `other`.
    void swap(HyperLogLog& other);

                                // Aspects

    /// Assign to this object the value read from the specified input
    /// `stream` using the specified `version` format, and return a
    /// reference to `stream`.  If `stream` is initially invalid, this
    /// operation has no effect.  If `version` is not supported, or if the
    /// data read are incomplete or do not describe a valid sketch (see
    /// {BDEX Streaming}), this object is unaltered and `stream` is
    /// invalidated.  This operation provides the strong exception-safety
    /// guarantee.  Note that no version is read from `stream`.  See the
    /// `bslx` package-level documentation for more information on BDEX
    /// streaming of value-semantic types and containers.
    template <class STREAM>
    STREAM& bdexStreamIn(STREAM& stream, int version);

    // ACCESSORS

    /// Return the estimated number of distinct keys inserted into this
    /// sketch, or 0 if no key was inserted.  Return positive infinity if
    /// every register of a dense sketch holds its maximum value,
    /// `65 - precision()` (which requires astronomically many keys, about
    /// `2^(64 - precision())` per register).  Note that this method visits
    /// every register of a dense sketch, or every entry of a sparse one.
    /// See {Estimator and Error Bounds}.
    double estimate() const;

    /// Return `true` if this sketch uses the sparse representation, and
    /// `false` otherwise.  See {Sparse Representation}.
    bool isSparse() const;

    /// Return the number of bytes of memory used by the registers or the
    /// entries (including unused capacity) of this sketch.
    bsl::size_t numBytes() const;

    /// Return the number of registers of this sketch, i.e.,
    /// `2^precision()`.
    bsl::size_t numRegisters() const;

    /// Return the precision of this sketch, i.e., the number of bits of the
    /// hash value of a key selecting a register.
    int precision() const;

    /// Return the value of the register at the specified `index` of this
    /// sketch, which is in `[0 .. 65 - precision()]`.  For a sparse sketch,
    /// return the value the register would have in a dense sketch into which
    /// the same keys were inserted.  The behavior is undefined unless
    /// `index < numRegisters()`.
    int registerValue(bsl::size_t index) const;

    /// Return the seed of the hash function of this sketch.
    bsl::uint64_t seed() const;

    /// Return the relative standard error of the estimate of this sketch,
    /// `1.04 / sqrt(numRegisters())`.  Note that the estimate of a sparse
    /// sketch is more accurate.  See {Estimator and Error Bounds}.
    double standardError() const;

                                  // Aspects

    /// Write the value of this object, using the specified `version`
    /// format, to the specified output `stream`, and return a reference to
    /// `stream`.  If `stream` is initially invalid, this operation has no
    /// effect.  If `version` is not supported, `stream` is invalidated, but
    /// otherwise unmodified.  Note that `version` is not written to
    /// `stream`.  See {BDEX Streaming} for the format, and the `bslx`
    /// package-level documentation for more information on BDEX streaming of
    /// value-semantic types and containers.
    template <class STREAM>
    STREAM& bdexStreamOut(STREAM& stream, int version) const;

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
    /// individual registers are not printed (only the precision, the seed,
    /// the representation, and the estimate), and that the format is not
    /// fully specified and can change without notice.
    bsl::ostream& print(bsl::ostream& stream,
                        int           level          = 0,
                        int           spacesPerLevel = 4) const;
};

// FREE OPERATORS

/// Return `true` if the specified `lhs` and `rhs` sketches have the same
/// value, and `false` otherwise.  Two `HyperLogLog` objects have the same
/// value if they have the same precision, seed, and representation, and
/// their corresponding registers (if dense) or entries (if sparse) have the
/// same values.
template <class KEY, int BITS, class HASH_ALGORITHM>
bool operator==(const HyperLogLog<KEY, BITS, HASH_ALGORITHM>& lhs,
                const HyperLogLog<KEY, BITS, HASH_ALGORITHM>& rhs);

/// Return `true` if the specified `lhs` and `rhs` sketches do not have the
/// same value, and `false` otherwise.  Two `HyperLogLog` objects do not have
/// the same value if they differ in precision, seed, or representation, or
/// if any of their corresponding registers (if dense) or entries (if sparse)
/// have different values.
template <class KEY, int BITS, class HASH_ALGORITHM>
bool operator!=(const HyperLogLog<KEY, BITS, HASH_ALGORITHM>& lhs,
                const HyperLogLog<KEY, BITS, HASH_ALGORITHM>& rhs);

/// Write the value of the specified `sketch` to the specified output
/// `stream` in a single-line format, and return a non-`const` reference to
/// `stream`.  If `stream` is not valid on entry, this operation has no
/// effect.  Note that this human-readable format is not fully specified and
/// can change without notice.
template <class KEY, int BITS, class HASH_ALGORITHM>
bsl::ostream& operator<<(
                         bsl::ostream&                                 stream,
                         const HyperLogLog<KEY, BITS, HASH_ALGORITHM>& sketch);

// FREE FUNCTIONS

/// Exchange the values of the specified `a` and `b` objects.  This function
/// provides the no-throw exception-safety guarantee if the two objects were
/// created with the same allocator and the basic guarantee otherwise.
template <class KEY, int BITS, class HASH_ALGORITHM>
void swap(HyperLogLog<KEY, BITS, HASH_ALGORITHM>& a,
          HyperLogLog<KEY, BITS, HASH_ALGORITHM>& b);

// ============================================================================
//                             INLINE DEFINITIONS
// ============================================================================

                          // ----------------------
                          // struct HyperLogLog_Imp
                          // ----------------------

// CLASS METHODS
inline
bsl::size_t HyperLogLog_Imp::denseIndex(bsl::uint64_t hash, int precision)
{
    BSLS_ASSERT_SAFE(1 <= precision);
    BSLS_ASSERT_SAFE(precision <= 63);

    return static_cast<bsl::size_t>(hash >> (64 - precision));
}

inline
bsl::size_t HyperLogLog_Imp::denseIndexOfEntry(bsl::uint32_t entry,
                                               int           precision)
{
    BSLS_ASSERT_SAFE(1 <= precision);
    BSLS_ASSERT_SAFE(precision <= k_SPARSE_PRECISION);

    return entry >> (k_RANK_BITS + k_SPARSE_PRECISION - precision);
}

inline
int HyperLogLog_Imp::denseRank(bsl::uint64_t hash, int precision)
{
    BSLS_ASSERT_SAFE(1 <= precision);
    BSLS_ASSERT_SAFE(precision <= 63);

    // Note that the low `precision` bits of `rest` are 0, so a non-zero
    // `rest` has at most `63 - precision` leading 0 bits.

    const bsl::uint64_t rest = hash << precision;
    return 0 == rest ? 65 - precision
                     : bdlb::BitUtil::numLeadingUnsetBits(rest) + 1;
}

inline
int HyperLogLog_Imp::denseRankOfEntry(bsl::uint32_t entry, int precision)
{
    BSLS_ASSERT_SAFE(1 <= precision);
    BSLS_ASSERT_SAFE(precision < k_SPARSE_PRECISION);

    // The bits of the hash value following the first `precision` are the
    // last `k_SPARSE_PRECISION - precision` bits of the sparse index, then
    // the bits whose rank the entry holds.

    const int           lowBits = k_SPARSE_PRECISION - precision;
    const bsl::uint32_t low     = (entry >> k_RANK_BITS)
                                & ((bsl::uint32_t(1) << lowBits) - 1);
    if (0 != low) {
        return bdlb::BitUtil::numLeadingUnsetBits(low) - (32 - lowBits) + 1;
                                                                      // RETURN
    }
    return lowBits
         + static_cast<int>(entry & ((bsl::uint32_t(1) << k_RANK_BITS) - 1));
}

inline
bsl::uint32_t HyperLogLog_Imp::sparseEntry(bsl::uint64_t hash)
{
    const bsl::uint32_t index = static_cast<bsl::uint32_t>(
                                           hash >> (64 - k_SPARSE_PRECISION));
    return (index << k_RANK_BITS)
         | static_cast<bsl::uint32_t>(denseRank(hash, k_SPARSE_PRECISION));
}

                             // -----------------
                             // class HyperLogLog
                             // -----------------

// PRIVATE CLASS METHODS
template <class KEY, int BITS, class HASH_ALGORITHM>
void HyperLogLog<KEY, BITS, HASH_ALGORITHM>::foldEntries(
                                                RegisterArray     *registers,
                                                const EntryArray&  entries,
                                                int                precision)
{
    const bsl::size_t numEntries = entries.size();
    for (bsl::size_t i = 0; i < numEntries; ++i) {
        registers->raise(Imp::denseIndexOfEntry(entries[i], precision),
                         Imp::denseRankOfEntry(entries[i], precision));
    }
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bsl::size_t
HyperLogLog<KEY, BITS, HASH_ALGORITHM>::numDenseBytes(int precision)
{
    const bsl::size_t numRegisters = bsl::size_t(1) << precision;

    if (8 == BITS) {
        return numRegisters;                                          // RETURN
    }

    const bsl::size_t perWord = 64 / BITS;
    return (numRegisters + perWord - 1) / perWord * sizeof(bsl::uint64_t);
}

// PRIVATE MANIPULATORS
template <class KEY, int BITS, class HASH_ALGORITHM>
void HyperLogLog<KEY, BITS, HASH_ALGORITHM>::convertToDense()
{
    BSLS_ASSERT(d_isSparse);

    RegisterArray registers(numRegisters(), get_allocator());
    foldEntries(&registers, d_entries, d_precision);

    d_registers.swap(registers);
    EntryArray(get_allocator()).swap(d_entries);
    d_isSparse = false;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
bool HyperLogLog<KEY, BITS, HASH_ALGORITHM>::insertEntry(bsl::uint32_t entry)
{
    BSLS_ASSERT(d_isSparse);

    // The entries are sorted, and have distinct indices (in their high bits)
    // and non-zero ranks (in their low bits), so the first entry not less
    // than `entry` with its rank cleared is the entry having the index of
    // `entry`, if any.

    const bsl::uint32_t rankMask = (bsl::uint32_t(1) << Imp::k_RANK_BITS) - 1;

    typename EntryArray::iterator it = bsl::lower_bound(d_entries.begin(),
                                                        d_entries.end(),
                                                        entry & ~rankMask);

    if (it != d_entries.end() && (*it & ~rankMask) == (entry & ~rankMask)) {
        if (*it < entry) {
            *it = entry;
            return true;                                              // RETURN
        }
        return false;                                                 // RETURN
    }

    const bsl::size_t maxEntries = maxNumEntries();

    if (d_entries.size() >= maxEntries) {
        convertToDense();
        d_registers.raise(Imp::denseIndexOfEntry(entry, d_precision),
                          Imp::denseRankOfEntry(entry, d_precision));
        return true;                                                  // RETURN
    }

    if (d_entries.size() == d_entries.capacity()) {
        // Grow geometrically, but never beyond `maxEntries`, so that a
        // sparse sketch never uses more memory than a dense one.

        const bsl::size_t position = it - d_entries.begin();
        bsl::size_t       capacity = 2 * d_entries.capacity();
        if (capacity < 4) {
            capacity = 4;
        }
        if (capacity > maxEntries) {
            capacity = maxEntries;
        }
        d_entries.reserve(capacity);
        it = d_entries.begin() + position;
    }
    d_entries.insert(it, entry);
    return true;
}

// PRIVATE ACCESSORS
template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bsl::size_t HyperLogLog<KEY, BITS, HASH_ALGORITHM>::maxNumEntries() const
{
    return numDenseBytes(d_precision) / sizeof(bsl::uint32_t);
}

// CLASS METHODS
template <class KEY, int BITS, class HASH_ALGORITHM>
int HyperLogLog<KEY, BITS, HASH_ALGORITHM>::precisionForStandardError(
                                                          double standardError)
{
    BSLS_ASSERT(0 < standardError);

    for (int precision = k_MIN_PRECISION;
         precision < k_MAX_PRECISION;
         ++precision) {
        const double numRegisters =
                             static_cast<double>(bsl::size_t(1) << precision);
        if (1.04 / bsl::sqrt(numRegisters) <= standardError) {
            return precision;                                         // RETURN
        }
    }
    return k_MAX_PRECISION;
}

                                // Aspects

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
int HyperLogLog<KEY, BITS, HASH_ALGORITHM>::maxSupportedBdexVersion(int)
{
    return 1;
}

// CREATORS
template <class KEY, int BITS, class HASH_ALGORITHM>
inline
HyperLogLog<KEY, BITS, HASH_ALGORITHM>::HyperLogLog(
                                             int                   precision,
                                             const allocator_type& allocator)
: d_registers(allocator)
, d_entries(allocator)
, d_precision(precision)
, d_isSparse(false)
, d_hasher(0)
{
    BSLS_ASSERT(k_MIN_PRECISION <= precision);
    BSLS_ASSERT(precision <= k_MAX_PRECISION);

    RegisterArray(numRegisters(), allocator).swap(d_registers);
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
HyperLogLog<KEY, BITS, HASH_ALGORITHM>::HyperLogLog(
                                             int                   precision,
                                             bsl::uint64_t         seed,
                                             const allocator_type& allocator)
: d_registers(allocator)
, d_entries(allocator)
, d_precision(precision)
, d_isSparse(false)
, d_hasher(seed)
{
    BSLS_ASSERT(k_MIN_PRECISION <= precision);
    BSLS_ASSERT(precision <= k_MAX_PRECISION);

    RegisterArray(numRegisters(), allocator).swap(d_registers);
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
HyperLogLog<KEY, BITS, HASH_ALGORITHM>::HyperLogLog(
                                        int                   precision,
                                        bsl::uint64_t         seed,
                                        Representation        representation,
                                        const allocator_type& allocator)
: d_registers(allocator)
, d_entries(allocator)
, d_precision(precision)
, d_isSparse(e_SPARSE == representation)
, d_hasher(seed)
{
    BSLS_ASSERT(k_MIN_PRECISION <= precision);
    BSLS_ASSERT(precision <= k_MAX_PRECISION);

    if (!d_isSparse) {
        RegisterArray(numRegisters(), allocator).swap(d_registers);
    }
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
HyperLogLog<KEY, BITS, HASH_ALGORITHM>::HyperLogLog(
                                             const HyperLogLog&    original,
                                             const allocator_type& allocator)
: d_registers(original.d_registers, allocator)
, d_entries(original.d_entries, allocator)
, d_precision(original.d_precision)
, d_isSparse(original.d_isSparse)
, d_hasher(original.d_hasher)
{
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
HyperLogLog<KEY, BITS, HASH_ALGORITHM>::HyperLogLog(
                bslmf::MovableRef<HyperLogLog> original) BSLS_KEYWORD_NOEXCEPT
: d_registers(MoveUtil::move(MoveUtil::access(original).d_registers))
, d_entries(MoveUtil::access(original).d_entries.get_allocator())
, d_precision(MoveUtil::access(original).d_precision)
, d_isSparse(MoveUtil::access(original).d_isSparse)
, d_hasher(MoveUtil::access(original).d_hasher)
{
    HyperLogLog& lvalue = original;

    // The registers were moved, leaving `lvalue.d_registers` empty.

    d_entries.swap(lvalue.d_entries);
    lvalue.d_isSparse = true;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
HyperLogLog<KEY, BITS, HASH_ALGORITHM>::HyperLogLog(
                                    bslmf::MovableRef<HyperLogLog> original,
                                    const allocator_type&          allocator)
: d_registers(MoveUtil::move(MoveUtil::access(original).d_registers),
              allocator)
, d_entries(allocator)
, d_precision(MoveUtil::access(original).d_precision)
, d_isSparse(MoveUtil::access(original).d_isSparse)
, d_hasher(MoveUtil::access(original).d_hasher)
{
    HyperLogLog& lvalue = original;

    if (lvalue.get_allocator() == allocator) {
        // The registers were moved, leaving `lvalue.d_registers` empty.

        d_entries.swap(lvalue.d_entries);
        lvalue.d_isSparse = true;
    }
    else {
        d_entries = lvalue.d_entries;
    }
}

// MANIPULATORS
template <class KEY, int BITS, class HASH_ALGORITHM>
HyperLogLog<KEY, BITS, HASH_ALGORITHM>&
HyperLogLog<KEY, BITS, HASH_ALGORITHM>::operator=(const HyperLogLog& rhs)
{
    if (this != &rhs) {
        if (!d_isSparse && !rhs.d_isSparse
         && d_precision == rhs.d_precision) {
            // The registers have the same size, so their assignment does not
            // allocate, and no exception can be thrown.

            d_registers = rhs.d_registers;
            d_hasher    = rhs.d_hasher;
        }
        else {
            HyperLogLog copy(rhs, get_allocator());
            swap(copy);
        }
    }
    return *this;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
HyperLogLog<KEY, BITS, HASH_ALGORITHM>&
HyperLogLog<KEY, BITS, HASH_ALGORITHM>::operator=(
                                         bslmf::MovableRef<HyperLogLog> rhs)
{
    HyperLogLog& lvalue = rhs;

    if (this != &lvalue) {
        if (get_allocator() == lvalue.get_allocator()) {
            HyperLogLog other(MoveUtil::move(lvalue));
            swap(other);
        }
        else {
            HyperLogLog other(lvalue, get_allocator());
            swap(other);
        }
    }
    return *this;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
void HyperLogLog<KEY, BITS, HASH_ALGORITHM>::clear()
{
    d_registers.reset();
    d_entries.clear();
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bool HyperLogLog<KEY, BITS, HASH_ALGORITHM>::insert(const KEY& key)
{
    const bsl::uint64_t hash = d_hasher(key);

    if (d_isSparse) {
        return insertEntry(Imp::sparseEntry(hash));                   // RETURN
    }
    return d_registers.raise(Imp::denseIndex(hash, d_precision),
                             Imp::denseRank(hash, d_precision));
}

template <class KEY, int BITS, class HASH_ALGORITHM>
void HyperLogLog<KEY, BITS, HASH_ALGORITHM>::merge(const HyperLogLog& other)
{
    BSLS_ASSERT(d_precision == other.d_precision);
    BSLS_ASSERT(d_hasher    == other.d_hasher);

    if (this == &other) {
        return;                                                       // RETURN
    }

    if (!other.d_isSparse) {
        if (!d_isSparse) {
            d_registers.raiseAll(other.d_registers);
            return;                                                   // RETURN
        }

        RegisterArray registers(other.d_registers, get_allocator());
        foldEntries(&registers, d_entries, d_precision);

        d_registers.swap(registers);
        EntryArray(get_allocator()).swap(d_entries);
        d_isSparse = false;
        return;                                                       // RETURN
    }

    if (!d_isSparse) {
        foldEntries(&d_registers, other.d_entries, d_precision);
        return;                                                       // RETURN
    }

    // Both sketches are sparse: count the entries of the union (the entries
    // having the same index in both sketches count once).

    const bsl::uint32_t rankMask = (bsl::uint32_t(1) << Imp::k_RANK_BITS) - 1;
    const EntryArray&   a        = d_entries;
    const EntryArray&   b        = other.d_entries;

    bsl::size_t numUnion = a.size() + b.size();
    for (bsl::size_t i = 0, j = 0; i < a.size() && j < b.size(); ) {
        const bsl::uint32_t ia = a[i] & ~rankMask;
        const bsl::uint32_t ib = b[j] & ~rankMask;
        if (ia == ib) {
            --numUnion;
            ++i;
            ++j;
        }
        else if (ia < ib) {
            ++i;
        }
        else {
            ++j;
        }
    }

    if (numUnion > maxNumEntries()) {
        RegisterArray registers(numRegisters(), get_allocator());
        foldEntries(&registers, a, d_precision);
        foldEntries(&registers, b, d_precision);

        d_registers.swap(registers);
        EntryArray(get_allocator()).swap(d_entries);
        d_isSparse = false;
        return;                                                       // RETURN
    }

    EntryArray result(get_allocator());
    result.reserve(numUnion);

    bsl::size_t i = 0;
    bsl::size_t j = 0;
    while (i < a.size() && j < b.size()) {
        const bsl::uint32_t ia = a[i] & ~rankMask;
        const bsl::uint32_t ib = b[j] & ~rankMask;
        if (ia == ib) {
            result.push_back(a[i] < b[j] ? b[j] : a[i]);
            ++i;
            ++j;
        }
        else if (ia < ib) {
            result.push_back(a[i++]);
        }
        else {
            result.push_back(b[j++]);
        }
    }
    result.insert(result.end(), a.begin() + i, a.end());
    result.insert(result.end(), b.begin() + j, b.end());

    d_entries.swap(result);
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
void HyperLogLog<KEY, BITS, HASH_ALGORITHM>::swap(HyperLogLog& other)
{
    BSLS_ASSERT(get_allocator() == other.get_allocator());

    d_registers.swap(other.d_registers);
    d_entries.swap(other.d_entries);
    bslalg::SwapUtil::swap(&d_precision, &other.d_precision);
    bslalg::SwapUtil::swap(&d_isSparse,  &other.d_isSparse);
    bslalg::SwapUtil::swap(&d_hasher,    &other.d_hasher);
}

                                // Aspects

template <class KEY, int BITS, class HASH_ALGORITHM>
template <class STREAM>
STREAM& HyperLogLog<KEY, BITS, HASH_ALGORITHM>::bdexStreamIn(STREAM& stream,
                                                             int     version)
{
    if (!stream) {
        return stream;                                                // RETURN
    }

    if (1 != version) {
        stream.invalidate();
        return stream;                                                // RETURN
    }

    int                 precision;
    char                representation;
    bsls::Types::Uint64 seed;

    stream.getInt32(precision);
    stream.getInt8(representation);
    stream.getUint64(seed);
    if (!stream) {
        return stream;                                                // RETURN
    }

    if (precision < k_MIN_PRECISION
     || precision > k_MAX_PRECISION
     || (e_DENSE != representation && e_SPARSE != representation)) {
        stream.invalidate();
        return stream;                                                // RETURN
    }

    HyperLogLog result(precision,
                       seed,
                       static_cast<Representation>(representation),
                       get_allocator());

    if (e_DENSE == representation) {
        const bsl::size_t numRegisters = result.numRegisters();
        const int         maxRank      = 65 - precision;
        unsigned char     buffer[k_STREAM_CHUNK];

        for (bsl::size_t done = 0; done < numRegisters; ) {
            const bsl::size_t remaining = numRegisters - done;
            const int         chunk     = remaining < k_STREAM_CHUNK
                                        ? static_cast<int>(remaining)
                                        : static_cast<int>(k_STREAM_CHUNK);

            stream.getArrayUint8(buffer, chunk);
            if (!stream) {
                return stream;                                        // RETURN
            }
            for (int i = 0; i < chunk; ++i) {
                if (buffer[i] > maxRank) {
                    stream.invalidate();
                    return stream;                                    // RETURN
                }
                result.d_registers.set(done + i, buffer[i]);
            }
            done += chunk;
        }
    }
    else {
        unsigned int numEntries;
        stream.getUint32(numEntries);
        if (!stream) {
            return stream;                                            // RETURN
        }
        if (numEntries > (1u << Imp::k_SPARSE_PRECISION)) {
            stream.invalidate();
            return stream;                                            // RETURN
        }

        // Read the entries in chunks, so that the memory allocated is
        // bounded by the size of the data actually present in `stream`.

        EntryArray    entries(get_allocator());
        unsigned int  buffer[k_STREAM_CHUNK];
        bsl::uint64_t nextIndex = 0;  // smallest valid index of the next
                                      // entry

        for (bsl::size_t done = 0; done < numEntries; ) {
            const bsl::size_t remaining = numEntries - done;
            const int         chunk     = remaining < k_STREAM_CHUNK
                                        ? static_cast<int>(remaining)
                                        : static_cast<int>(k_STREAM_CHUNK);

            stream.getArrayUint32(buffer, chunk);
            if (!stream) {
                return stream;                                        // RETURN
            }
            for (int i = 0; i < chunk; ++i) {
                const bsl::uint64_t index = buffer[i] >> Imp::k_RANK_BITS;
                const unsigned int  rank  = buffer[i]
                                       & ((1u << Imp::k_RANK_BITS) - 1);
                if (index < nextIndex
                 || index >= (bsl::uint64_t(1) << Imp::k_SPARSE_PRECISION)
                 || rank < 1
                 || rank > Imp::k_MAX_SPARSE_RANK) {
                    stream.invalidate();
                    return stream;                                    // RETURN
                }
                nextIndex = index + 1;
            }
            entries.insert(entries.end(), buffer, buffer + chunk);
            done += chunk;
        }

        if (entries.size() > result.maxNumEntries()) {
            RegisterArray registers(result.numRegisters(), get_allocator());
            foldEntries(&registers, entries, precision);
            result.d_registers.swap(registers);
            result.d_isSparse = false;
        }
        else {
            result.d_entries.swap(entries);
        }
    }

    swap(result);
    return stream;
}

// ACCESSORS
template <class KEY, int BITS, class HASH_ALGORITHM>
double HyperLogLog<KEY, BITS, HASH_ALGORITHM>::estimate() const
{
    // `histogram[k]` is the number of registers holding `k`; a register
    // holds at most `65 - precision` (dense) or `k_MAX_SPARSE_RANK`
    // (sparse), and both are at most `65 - k_MIN_PRECISION`.

    bsl::uint64_t histogram[65 - k_MIN_PRECISION + 1] = { 0 };

    if (d_isSparse) {
        const bsl::size_t numEntries = d_entries.size();
        for (bsl::size_t i = 0; i < numEntries; ++i) {
            ++histogram[d_entries[i] & ((1u << Imp::k_RANK_BITS) - 1)];
        }

        const bsl::uint64_t m = bsl::uint64_t(1) << Imp::k_SPARSE_PRECISION;
        histogram[0] = m - numEntries;

        return Imp::estimate(histogram,
                             64 - Imp::k_SPARSE_PRECISION,
                             m);                                      // RETURN
    }

    const bsl::size_t m = numRegisters();
    for (bsl::size_t i = 0; i < m; ++i) {
        ++histogram[d_registers[i]];
    }
    return Imp::estimate(histogram, 64 - d_precision, m);
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bool HyperLogLog<KEY, BITS, HASH_ALGORITHM>::isSparse() const
{
    return d_isSparse;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bsl::size_t HyperLogLog<KEY, BITS, HASH_ALGORITHM>::numBytes() const
{
    return d_registers.numBytes()
         + d_entries.capacity() * sizeof(bsl::uint32_t);
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bsl::size_t HyperLogLog<KEY, BITS, HASH_ALGORITHM>::numRegisters() const
{
    return bsl::size_t(1) << d_precision;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
int HyperLogLog<KEY, BITS, HASH_ALGORITHM>::precision() const
{
    return d_precision;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
int HyperLogLog<KEY, BITS, HASH_ALGORITHM>::registerValue(
                                                      bsl::size_t index) const
{
    BSLS_ASSERT_SAFE(index < numRegisters());

    if (!d_isSparse) {
        return static_cast<int>(d_registers[index]);                  // RETURN
    }

    // The entries of register `index` are those whose first `d_precision`
    // index bits are `index`, a contiguous range of the sorted entries.

    const int           shift = Imp::k_RANK_BITS
                              + Imp::k_SPARSE_PRECISION
                              - d_precision;
    const bsl::uint32_t first = static_cast<bsl::uint32_t>(index) << shift;
    const bsl::uint64_t last  = (bsl::uint64_t(index) + 1) << shift;

    int result = 0;
    for (typename EntryArray::const_iterator it =
                                         bsl::lower_bound(d_entries.begin(),
                                                          d_entries.end(),
                                                          first);
         it != d_entries.end() && *it < last;
         ++it) {
        const int rank = Imp::denseRankOfEntry(*it, d_precision);
        if (rank > result) {
            result = rank;
        }
    }
    return result;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bsl::uint64_t HyperLogLog<KEY, BITS, HASH_ALGORITHM>::seed() const
{
    return d_hasher.seed();
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
double HyperLogLog<KEY, BITS, HASH_ALGORITHM>::standardError() const
{
    return 1.04 / bsl::sqrt(static_cast<double>(numRegisters()));
}

                                  // Aspects

template <class KEY, int BITS, class HASH_ALGORITHM>
template <class STREAM>
STREAM& HyperLogLog<KEY, BITS, HASH_ALGORITHM>::bdexStreamOut(
                                                         STREAM& stream,
                                                         int     version) const
{
    switch (version) {
      case 1: {
        stream.putInt32(d_precision);
        stream.putInt8(d_isSparse ? e_SPARSE : e_DENSE);
        stream.putUint64(d_hasher.seed());

        if (!d_isSparse) {
            const bsl::size_t numRegisters = d_registers.size();
            unsigned char     buffer[k_STREAM_CHUNK];

            for (bsl::size_t done = 0; done < numRegisters; ) {
                const bsl::size_t remaining = numRegisters - done;
                const int         chunk     = remaining < k_STREAM_CHUNK
                                            ? static_cast<int>(remaining)
                                            : static_cast<int>(k_STREAM_CHUNK);

                for (int i = 0; i < chunk; ++i) {
                    buffer[i] = static_cast<unsigned char>(
                                                      d_registers[done + i]);
                }
                stream.putArrayUint8(buffer, chunk);
                done += chunk;
            }
        }
        else {
            const bsl::size_t numEntries = d_entries.size();
            unsigned int      buffer[k_STREAM_CHUNK];

            stream.putUint32(static_cast<unsigned int>(numEntries));
            for (bsl::size_t done = 0; done < numEntries; ) {
                const bsl::size_t remaining = numEntries - done;
                const int         chunk     = remaining < k_STREAM_CHUNK
                                            ? static_cast<int>(remaining)
                                            : static_cast<int>(k_STREAM_CHUNK);

                for (int i = 0; i < chunk; ++i) {
                    buffer[i] = d_entries[done + i];
                }
                stream.putArrayUint32(buffer, chunk);
                done += chunk;
            }
        }
      } break;
      default: {
        stream.invalidate();
      }
    }
    return stream;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
typename HyperLogLog<KEY, BITS, HASH_ALGORITHM>::allocator_type
HyperLogLog<KEY, BITS, HASH_ALGORITHM>::get_allocator() const
{
    return d_entries.get_allocator();
}

template <class KEY, int BITS, class HASH_ALGORITHM>
bsl::ostream& HyperLogLog<KEY, BITS, HASH_ALGORITHM>::print(
                                            bsl::ostream& stream,
                                            int           level,
                                            int           spacesPerLevel) const
{
    if (stream.bad()) {
        return stream;                                                // RETURN
    }

    bslim::Printer printer(&stream, level, spacesPerLevel);
    printer.start();
    printer.printAttribute("precision", d_precision);
    printer.printAttribute("seed",      d_hasher.seed());
    printer.printAttribute("isSparse",  d_isSparse);
    printer.printAttribute("estimate",  estimate());
    printer.end();

    return stream;
}

}  // close package namespace

// FREE OPERATORS
template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bool bdlsk::operator==(const HyperLogLog<KEY, BITS, HASH_ALGORITHM>& lhs,
                       const HyperLogLog<KEY, BITS, HASH_ALGORITHM>& rhs)
{
    if (lhs.d_precision != rhs.d_precision
     || lhs.d_isSparse  != rhs.d_isSparse
     || lhs.d_hasher    != rhs.d_hasher) {
        return false;                                                 // RETURN
    }
    return lhs.d_isSparse ? lhs.d_entries   == rhs.d_entries
                          : lhs.d_registers == rhs.d_registers;
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bool bdlsk::operator!=(const HyperLogLog<KEY, BITS, HASH_ALGORITHM>& lhs,
                       const HyperLogLog<KEY, BITS, HASH_ALGORITHM>& rhs)
{
    return !(lhs == rhs);
}

template <class KEY, int BITS, class HASH_ALGORITHM>
inline
bsl::ostream& bdlsk::operator<<(
                          bsl::ostream&                                 stream,
                          const HyperLogLog<KEY, BITS, HASH_ALGORITHM>& sketch)
{
    return sketch.print(stream, 0, -1);
}

// FREE FUNCTIONS
template <class KEY, int BITS, class HASH_ALGORITHM>
void bdlsk::swap(HyperLogLog<KEY, BITS, HASH_ALGORITHM>& a,
                 HyperLogLog<KEY, BITS, HASH_ALGORITHM>& b)
{
    typedef HyperLogLog<KEY, BITS, HASH_ALGORITHM> Sketch;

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
