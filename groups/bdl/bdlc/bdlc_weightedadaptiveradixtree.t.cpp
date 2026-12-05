// bdlc_weightedadaptiveradixtree.t.cpp                               -*-C++-*-

#include <bdlc_weightedadaptiveradixtree.h>

#include <bdlc_adaptiveradixtree_imp.h>

#include <bslalg_hasstliterators.h>

#include <bslim_testutil.h>

#include <bslma_constructionutil.h>
#include <bslma_default.h>
#include <bslma_defaultallocatorguard.h>
#include <bslma_destructorguard.h>
#include <bslma_newdeleteallocator.h>
#include <bslma_testallocator.h>
#include <bslma_testallocatormonitor.h>
#include <bslma_usesbslmaallocator.h>

#include <bslmf_movableref.h>

#include <bsls_alignmentfromtype.h>
#include <bsls_asserttest.h>
#include <bsls_objectbuffer.h>
#include <bsls_systemtime.h>
#include <bsls_timeinterval.h>
#include <bsls_types.h>

#include <bsltf_moveonlyalloctesttype.h>
#include <bsltf_nondefaultconstructibletesttype.h>
#include <bsltf_templatetestfacility.h>
#include <bsltf_wellbehavedmoveonlyalloctesttype.h>

#include <bsl_algorithm.h>
#include <bsl_cstdint.h>
#include <bsl_cstdio.h>
#include <bsl_cstdlib.h>
#include <bsl_cstring.h>
#include <bsl_iostream.h>
#include <bsl_map.h>
#include <bsl_sstream.h>
#include <bsl_string.h>
#include <bsl_string_view.h>
#include <bsl_type_traits.h>
#include <bsl_utility.h>
#include <bsl_vector.h>

using namespace BloombergLP;
using namespace bsl;

// ============================================================================
//                             TEST PLAN
// ----------------------------------------------------------------------------
//                              Overview
//                              --------
// The component under test defines an ordered map keyed by byte strings
// whose elements carry weights, with top-k weighted prefix queries,
// implemented on the private component `bdlc_adaptiveradixtree_imp` (whose
// own test driver covers the node layout, the maintenance of subtree
// weights, and the top-k search at the level of nodes).  The general
// concerns are the ordered-map semantics, the weights (set on insertion,
// changed with `setWeight` and `insert_or_assign`, compared by `operator==`,
// and kept by copies and moves), the results of `topK` (order, ties,
// prefixes, `k`), allocator use, and exception safety.  Correctness is
// checked chiefly by *differential testing* against a
// `bsl::map<bsl::string, bsl::pair<weight, VALUE> >` and a brute-force top-k
// computation (sorting every element having the prefix).
//
// Primary Manipulators:
//  - `insert(const string_view&, weight_type, const VALUE&)`
//  - `clear`
//
// Basic Accessors:
//  - `begin`, `end` (and iteration, including `weight()`)
//  - `find`
//  - `size`
//  - `get_allocator`
//
// Global Concerns:
//  - No memory is ever allocated from the global allocator.
//  - No memory is allocated from the default allocator once an object
//    allocator is supplied.
//  - Any allocated memory is always from the object allocator.
//  - Injected exceptions are safely propagated during memory allocation.
//  - Precondition violations are detected in appropriate build modes.
// ----------------------------------------------------------------------------
// CREATORS
// [ 2] WeightedAdaptiveRadixTree();
// [ 2] WeightedAdaptiveRadixTree(const allocator_type& allocator);
// [ 7] WeightedAdaptiveRadixTree(const Obj&, const allocator_type&);
// [11] WeightedAdaptiveRadixTree(MovableRef<Obj> original);
// [11] WeightedAdaptiveRadixTree(MovableRef<Obj>, const allocator_type&);
// [ 2] ~WeightedAdaptiveRadixTree();
//
// MANIPULATORS
// [ 9] Obj& operator=(const Obj& rhs);
// [12] Obj& operator=(MovableRef<Obj> rhs);
// [16] iterator begin();
// [ 2] void clear();
// [16] iterator end();
// [13] size_type erase(const string_view& key);
// [13] iterator erase(const_iterator position);
// [13] iterator erase(iterator position);
// [15] iterator find(const string_view& key);
// [ 2] pair<iterator, bool> insert(const string_view&, weight, const V&);
// [14] pair<iterator, bool> insert(const string_view&, weight, MovRef);
// [14] insert_or_assign(const string_view&, weight, const VALUE&);
// [15] iterator lower_bound(const string_view& key);
// [15] pair<iterator, iterator> prefixRange(const string_view& prefix);
// [17] void setWeight(const_iterator position, weight_type weight);
// [ 8] void swap(WeightedAdaptiveRadixTree& other);
//
// ACCESSORS
// [ 4] const_iterator begin() const;
// [16] const_iterator cbegin() const;
// [16] const_iterator cend() const;
// [ 4] bool contains(const string_view& key) const;
// [ 4] bool empty() const;
// [ 4] const_iterator end() const;
// [ 4] const_iterator find(const string_view& key) const;
// [15] const_iterator lower_bound(const string_view& key) const;
// [15] pair<const_iterator, const_iterator> prefixRange(prefix) const;
// [ 4] size_type size() const;
// [18] void topK(vector<const_iterator> *, const string_view&, size_t);
// [ 4] allocator_type get_allocator() const;
// [ 5] ostream& print(ostream& s, int level = 0, int sPL = 4) const;
//
// FREE OPERATORS
// [ 6] bool operator==(const Obj& lhs, const Obj& rhs);
// [ 6] bool operator!=(const Obj& lhs, const Obj& rhs);
// [ 5] ostream& operator<<(ostream&, const WeightedAdaptiveRadixTree&);
// [16] bool operator==(const iterator&, const const_iterator&);
// [16] bool operator!=(const iterator&, const const_iterator&);
//
// FREE FUNCTIONS
// [ 8] void swap(WeightedAdaptiveRadixTree&, WeightedAdaptiveRadixTree&);
//
// WeightedAdaptiveRadixTree_Iterator
// [16] WeightedAdaptiveRadixTree_Iterator();
// [16] WeightedAdaptiveRadixTree_Iterator(const NcIterator& original);
// [16] WeightedAdaptiveRadixTree_Iterator& operator=(const NcIterator&);
// [16] WeightedAdaptiveRadixTree_Iterator& operator++();
// [16] WeightedAdaptiveRadixTree_Iterator& operator--();
// [16] WeightedAdaptiveRadixTree_Iterator operator++(int);
// [16] WeightedAdaptiveRadixTree_Iterator operator--(int);
// [16] reference operator*() const;
// [16] pointer operator->() const;
// [16] Node *node() const;
// [ 4] bsl::uint32_t weight() const;
//
// WeightedAdaptiveRadixTree_Leaf, _LeafProctor (component-private)
// [20] Leaf *allocate(const string_view&, uint32_t, const alloc_type&);
// [20] size_t alignment();
// [20] size_t allocationSize(size_t keyLength);
// [20] void destroy(Node *leaf, const allocator_type& allocator);
// [20] string_view key(const Node *leaf);
// [20] char *keyData(WeightedAdaptiveRadixTree_Leaf *leaf);
// [20] WeightedAdaptiveRadixTree_LeafProctor(Leaf *, const allocator<>&);
// [20] ~WeightedAdaptiveRadixTree_LeafProctor();
// [20] void release();
//
// TEST APPARATUS
// [ 3] Obj& gg(Obj *object, const char *spec);
// [ 3] int ggg(Obj *object, const char *spec, bool verbose = true);
// ----------------------------------------------------------------------------
// [ 1] BREATHING TEST
// [10] BDEX STREAMING (not applicable)
// [19] CONCERN: random operations agree with a model and brute force
// [21] CONCERN: element types (`bsltf`)
// [22] CONCERN: precondition violations are detected
// [23] CONCERN: type traits
// [24] USAGE EXAMPLE
// [-1] PERFORMANCE TEST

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
//                     GLOBAL VARIABLES FOR TESTING
// ----------------------------------------------------------------------------

bool verbose;
bool veryVerbose;
bool veryVeryVerbose;
bool veryVeryVeryVerbose;

// ============================================================================
//                  GLOBAL TYPEDEFS/CONSTANTS FOR TESTING
// ----------------------------------------------------------------------------

typedef bdlc::WeightedAdaptiveRadixTree<int>         Obj;
typedef bdlc::WeightedAdaptiveRadixTree<bsl::string> SObj;
typedef Obj::const_iterator                          ConstIter;
typedef Obj::iterator                                Iter;
typedef bsl::uint32_t                                Weight;
typedef bsl::pair<Weight, int>                       WeightedValue;
typedef bsl::map<bsl::string, WeightedValue>         Model;
typedef bdlc::AdaptiveRadixTree_ImpNode              ImpNode;
typedef bslmf::MovableRefUtil                        MoveUtil;

// ============================================================================
//                       HELPER FUNCTIONS FOR TESTING
// ----------------------------------------------------------------------------

namespace {

/// Return a pseudo-random number using (and updating) the specified
/// `state`.
unsigned int nextRandom(unsigned int *state)
{
    *state = *state * 1103515245U + 12345U;
    return (*state >> 8) & 0xFFFFFF;
}

/// Configure the specified `object` according to the specified `spec`,
/// using only the primary manipulator `insert`, and return the index of the
/// first invalid key (one already present), or -1 on success.  The `spec`
/// is a sequence of elements separated by single spaces; an element is a
/// key optionally followed by `:` and a decimal weight (0 if omitted).
/// Within a key, `_` alone denotes the empty key and `@` denotes a null
/// byte.  The value of the `i`th element of `spec` is `i`.  Optionally
/// specify `verboseFlag`: if `true` (the default), report invalid specs.
int ggg(Obj *object, const char *spec, bool verboseFlag = true)
{
    char        buffer[256];
    int         index = 0;
    const char *p     = spec;

    while (*p) {
        bsl::size_t n = 0;
        while (*p && ' ' != *p && ':' != *p) {
            buffer[n++] = '@' == *p ? '\0' : *p;
            ++p;
        }
        if (1 == n && '_' == buffer[0]) {
            n = 0;
        }
        Weight weight = 0;
        if (':' == *p) {
            ++p;
            while ('0' <= *p && *p <= '9') {
                weight = weight * 10 + static_cast<Weight>(*p - '0');
                ++p;
            }
        }
        if (!object->insert(bsl::string_view(buffer, n), weight, index)
                                                                    .second) {
            if (verboseFlag) {
                cout << "Error, duplicate key in spec \"" << spec
                     << "\" at index " << index << endl;
            }
            return index;                                             // RETURN
        }
        ++index;
        if (' ' == *p) {
            ++p;
        }
    }
    return -1;
}

/// Return a reference to the specified `object` after configuring it
/// according to the specified `spec` (see `ggg`).
Obj& gg(Obj *object, const char *spec)
{
    ASSERT(ggg(object, spec) < 0);
    return *object;
}

/// Return `true` if the specified `object` holds exactly the elements
/// (keys, weights, and values) of the specified `model`, in the same order,
/// and `false` otherwise.  Also verify `find` of each key and backward
/// iteration.
bool sameAs(const Obj& object, const Model& model)
{
    if (object.size() != model.size()) {
        return false;                                                 // RETURN
    }
    ConstIter             it = object.begin();
    Model::const_iterator mt = model.begin();
    for (; mt != model.end(); ++it, ++mt) {
        if (it == object.end()
         || it->first != bsl::string_view(mt->first)
         || it.weight() != mt->second.first
         || it->second  != mt->second.second) {
            return false;                                             // RETURN
        }
        if (object.find(mt->first) != it) {
            return false;                                             // RETURN
        }
    }
    if (it != object.end()) {
        return false;                                                 // RETURN
    }
    Model::const_reverse_iterator rmt = model.rbegin();
    for (; rmt != model.rend(); ++rmt) {
        if (it == object.begin()) {
            return false;                                             // RETURN
        }
        --it;
        if (it->first != bsl::string_view(rmt->first)) {
            return false;                                             // RETURN
        }
    }
    return it == object.begin();
}

/// This `struct` is an element of the brute-force top-k computation.
struct Ranked {
    Weight           d_weight;
    bsl::string_view d_key;  // refers to a key of the model

    /// Return `true` if this element precedes the specified `rhs` in the
    /// order of `topK` (decreasing weight, then increasing key).
    bool operator<(const Ranked& rhs) const
    {
        return d_weight != rhs.d_weight ? d_weight > rhs.d_weight
                                        : d_key < rhs.d_key;
    }
};

/// Return `true` if `topK` on the specified `object` for the specified
/// `prefix` and `k` returns the elements a brute-force computation on the
/// specified `model` returns, in the same order, and `false` otherwise.
/// Use the specified `allocator` for the result and temporaries.
bool checkTopK(const Obj&              object,
               const Model&            model,
               const bsl::string_view& prefix,
               bsl::size_t             k,
               bslma::Allocator       *allocator)
{
    bsl::vector<Ranked> expected(allocator);
    for (Model::const_iterator it = model.begin(); it != model.end(); ++it) {
        if (it->first.size() >= prefix.size()
         && bsl::string_view(it->first).substr(0, prefix.size()) == prefix) {
            Ranked r = { it->second.first, it->first };
            expected.push_back(r);
        }
    }
    bsl::sort(expected.begin(), expected.end());
    if (expected.size() > k) {
        expected.erase(expected.begin() + k, expected.end());
    }

    bsl::vector<ConstIter> result(allocator);
    result.push_back(object.end());  // discarded by `topK`
    object.topK(&result, prefix, k);
    if (result.size() != expected.size()) {
        return false;                                                 // RETURN
    }
    for (bsl::size_t i = 0; i < result.size(); ++i) {
        if (result[i]->first   != expected[i].d_key
         || result[i].weight() != expected[i].d_weight
         || object.find(expected[i].d_key) != result[i]) {
            return false;                                             // RETURN
        }
    }
    return true;
}

/// Return a string holding the keys of the specified `result`, separated by
/// spaces, using the specified `allocator`.
bsl::string keysOf(const bsl::vector<ConstIter>& result,
                   bslma::Allocator             *allocator)
{
    bsl::string s(allocator);
    for (bsl::size_t i = 0; i < result.size(); ++i) {
        if (i) {
            s.push_back(' ');
        }
        s.append(result[i]->first.data(), result[i]->first.size());
    }
    return s;
}

/// Generate into the specified `result` a pseudo-random key using the
/// specified random `state`.  Keys are drawn from a small alphabet that
/// includes a null byte and the byte 0xFF, have lengths from 0 to 8, and
/// sometimes start with a common 18- to 20-byte stem (exercising prefixes
/// longer than the 8 bytes stored in a node).
void randomKey(bsl::string *result, unsigned int *state)
{
    static const char k_ALPHABET[] = { 'a', 'b', 'c', '\0', '\xFF' };
    static const char k_STEM[]     = "0123456789abcdefghij";

    result->clear();
    unsigned int r = nextRandom(state);
    if (0 == r % 3) {
        result->append(k_STEM, 20 - (r / 3) % 3);
    }
    const unsigned int length = nextRandom(state) % 9;
    for (unsigned int i = 0; i < length; ++i) {
        result->push_back(k_ALPHABET[nextRandom(state) % 5]);
    }
}

}  // close unnamed namespace

// ============================================================================
//                       BENCHMARK SUPPORT (CASE -1)
// ----------------------------------------------------------------------------

namespace {

/// Return a pseudo-random 64-bit number using (and updating) the specified
/// `state` (SplitMix64, so that every bit is random).
bsls::Types::Uint64 nextRandom64(bsls::Types::Uint64 *state)
{
    bsls::Types::Uint64 z = (*state += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

/// Return the number of seconds elapsed since the specified `start`.
double elapsed(const bsls::TimeInterval& start)
{
    return (bsls::SystemTime::nowMonotonicClock() - start)
                                                     .totalSecondsAsDouble();
}

/// This `struct` is an element of the brute-force top-k search of the
/// benchmark.
struct BenchRanked {
    Weight           d_weight;
    bsl::string_view d_key;

    /// Return `true` if this element precedes the specified `rhs` in the
    /// order of `topK`.
    bool operator<(const BenchRanked& rhs) const
    {
        return d_weight != rhs.d_weight ? d_weight > rhs.d_weight
                                        : d_key < rhs.d_key;
    }
};

/// Run the benchmark for the specified `n` keys: build a tree of `n`
/// random words (3 to 12 lowercase letters, letter frequencies skewed
/// towards the start of the alphabet) having Zipf-like weights, then time
/// `topK` against a brute-force search (iterating `prefixRange` and
/// `bsl::partial_sort`) for random prefixes of each length from 0 to 4,
/// and print one line per prefix length.
void benchmark(int n)
{
    bsls::Types::Uint64      state = 12345;
    Obj                      tree;
    bsl::vector<bsl::string> words;
    bsl::string              word;

    while (static_cast<int>(tree.size()) < n) {
        bsls::Types::Uint64 r      = nextRandom64(&state);
        const int           length = 3 + static_cast<int>(r % 10);
        word.clear();
        for (int i = 0; i < length; ++i) {
            // Product of two uniform letters skews towards 'a'.

            r = nextRandom64(&state);
            const unsigned int a = static_cast<unsigned int>(r % 26);
            const unsigned int b = static_cast<unsigned int>((r >> 8) % 26);
            word.push_back(static_cast<char>('a' + a * b / 25));
        }
        // Zipf-like weight: about `2^32 / rank`.

        const Weight weight = static_cast<Weight>(
                          0xFFFFFFFFULL / (1 + nextRandom64(&state) % n));
        if (tree.insert(word, weight, static_cast<int>(tree.size())).second) {
            words.push_back(word);
        }
    }

    const bsl::size_t           k = 10;
    bsl::vector<ConstIter>      result;
    bsl::vector<BenchRanked>    all;
    printf("n = %d, k = %d\n", n, static_cast<int>(k));
    printf("  prefix   matches     topK    brute  speedup   (us per query)\n");
    for (int length = 0; length <= 4; ++length) {
        // Choose prefixes of present words, as an autocomplete would see.

        // The brute-force search visits every match, so it runs fewer
        // queries for short prefixes.

        const int numQueries      = 2000;
        const int numBruteQueries = 0 == length ? 5
                                  : 1 == length ? 50
                                  : 2 == length ? 500
                                  :               2000;

        bsl::vector<bsl::string> prefixes;
        for (int q = 0; q < numQueries; ++q) {
            const bsl::string& w = words[nextRandom64(&state) % words.size()];
            prefixes.push_back(w.substr(0, length));
        }

        bsl::size_t         matches = 0;
        bsls::Types::Uint64 check   = 0;

        bsls::TimeInterval start = bsls::SystemTime::nowMonotonicClock();
        for (int q = 0; q < numQueries; ++q) {
            tree.topK(&result, prefixes[q], k);
            if (q < numBruteQueries) {
                check += result.size() ? result[0].weight() : 0;
            }
        }
        const double topKTime = elapsed(start);

        start = bsls::SystemTime::nowMonotonicClock();
        for (int q = 0; q < numBruteQueries; ++q) {
            bsl::pair<ConstIter, ConstIter> range =
                                                tree.prefixRange(prefixes[q]);
            all.clear();
            for (ConstIter it = range.first; it != range.second; ++it) {
                BenchRanked e = { it.weight(), it->first };
                all.push_back(e);
            }
            matches += all.size();
            const bsl::size_t m = bsl::min(k, all.size());
            bsl::partial_sort(all.begin(), all.begin() + m, all.end());
            check -= m ? all[0].d_weight : 0;
        }
        const double bruteTime = elapsed(start);

        ASSERTV(check, 0 == check);
        printf("  %6d %9.0f %8.2f %8.2f %8.1f\n",
               length,
               static_cast<double>(matches) / numBruteQueries,
               topKTime  * 1e6 / numQueries,
               bruteTime * 1e6 / numBruteQueries,
               bruteTime * numQueries / numBruteQueries / topKTime);
    }
}

}  // close unnamed namespace

// ============================================================================
//                       TEST DRIVER FOR ELEMENT TYPES
// ----------------------------------------------------------------------------

/// Element types that are copy constructible, copy assignable, and equality
/// comparable.
#define TEST_TYPES_COPYABLE                                                   \
        BSLTF_TEMPLATETESTFACILITY_TEST_TYPES_REGULAR,                        \
        bsltf::NonDefaultConstructibleTestType

#if defined(BSLMF_MOVABLEREF_USES_RVALUE_REFERENCES)
/// Element types that can be inserted by moving, including move-only types
/// (a C++03 `bsl::pair` cannot be constructed from a moved value, so only
/// copyable types are used there).
#define TEST_TYPES_MOVABLE                                                    \
        TEST_TYPES_COPYABLE,                                                  \
        bsltf::MoveOnlyAllocTestType,                                         \
        bsltf::WellBehavedMoveOnlyAllocTestType
#else
#define TEST_TYPES_MOVABLE TEST_TYPES_COPYABLE
#endif

                            // =================
                            // struct TestDriver
                            // =================

/// This `struct` provides a namespace for test cases that are run for a
/// number of (template parameter) `TYPE` element types.
template <class TYPE>
struct TestDriver {

    // TYPES
    typedef bdlc::WeightedAdaptiveRadixTree<TYPE> TObj;
    typedef bsltf::TemplateTestFacility           TTF;

    enum { k_NUM_KEYS = 40 };

    // CLASS METHODS

    /// Load into the specified `result` the key having the specified
    /// `index`: keys share prefixes, and one is empty.
    static void key(bsl::string *result, int index)
    {
        result->assign(static_cast<bsl::size_t>(index % 7), 'k');
        result->push_back(static_cast<char>('a' + index / 7));
    }

    /// Return the weight of the key having the specified `index`.
    static Weight weight(int index)
    {
        return static_cast<Weight>((index * 7) % 11);
    }

    /// Test insertion (by copy and `insert_or_assign`), lookup, `topK`,
    /// copy construction, equality, and erasure with copyable elements,
    /// under injected exceptions.
    static void testCopyable();

    /// Test insertion by move, lookup, move construction (with the same
    /// and with a different allocator), `swap`, and erasure, with elements
    /// that may be move-only.
    static void testMovable();
};

template <class TYPE>
void TestDriver<TYPE>::testCopyable()
{
    bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
    bslma::TestAllocator oa2("object2", veryVeryVeryVerbose);
    bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

    {
        TObj        mX(&oa);
        const TObj& X = mX;
        bsl::string k(&sa);

        for (int i = 0; i < k_NUM_KEYS; ++i) {
            bsls::ObjectBuffer<TYPE> buffer;
            TTF::emplace(buffer.address(), i, &sa);
            bslma::DestructorGuard<TYPE> guard(buffer.address());

            key(&k, i);
            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                ASSERTV(i, mX.insert(k, weight(i), buffer.object()).second);
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            ASSERTV(i, !mX.insert(k, 99, buffer.object()).second);
            ASSERTV(i, static_cast<bsl::size_t>(i + 1) == X.size());
        }
        for (int i = 0; i < k_NUM_KEYS; ++i) {
            key(&k, i);
            typename TObj::const_iterator it = X.find(k);
            ASSERTV(i, X.end() != it);
            ASSERTV(i, i == TTF::getIdentifier(it->second));
            ASSERTV(i, weight(i) == it.weight());
        }

        // `topK` over every key: weights decrease, ties by key.

        bsl::vector<typename TObj::const_iterator> top(&sa);
        X.topK(&top, "", k_NUM_KEYS);
        ASSERT(static_cast<bsl::size_t>(k_NUM_KEYS) == top.size());
        for (bsl::size_t i = 1; i < top.size(); ++i) {
            ASSERTV(i, top[i - 1].weight() >= top[i].weight());
            ASSERTV(i, top[i - 1].weight() > top[i].weight()
                    || top[i - 1]->first < top[i]->first);
        }

        // Replace the value and weight of every other key.

        for (int i = 0; i < k_NUM_KEYS; i += 2) {
            bsls::ObjectBuffer<TYPE> buffer;
            TTF::emplace(buffer.address(), 50 + i, &sa);
            bslma::DestructorGuard<TYPE> guard(buffer.address());

            key(&k, i);
            ASSERTV(i,
                    !mX.insert_or_assign(k, 100 + i, buffer.object()).second);
            ASSERTV(i, 50 + i == TTF::getIdentifier(X.find(k)->second));
            ASSERTV(i, Weight(100 + i) == X.find(k).weight());
        }
        X.topK(&top, "", 1);
        ASSERT(1 == top.size());
        ASSERT(Weight(100 + k_NUM_KEYS - 2) == top[0].weight());

        // Copy construction with another allocator.

        BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa2) {
            TObj        mY(X, &oa2);
            const TObj& Y = mY;
            ASSERT(X == Y);
        } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
        ASSERT(0 == oa2.numBlocksInUse());

        // Erasure.

        for (int i = 0; i < k_NUM_KEYS; i += 3) {
            key(&k, i);
            ASSERTV(i, 1 == mX.erase(k));
            ASSERTV(i, X.end() == X.find(k));
        }
        mX.clear();
        ASSERT(0 == oa.numBlocksInUse());
    }
    ASSERT(0 == oa.numBlocksInUse());
}

template <class TYPE>
void TestDriver<TYPE>::testMovable()
{
    typedef bslmf::MovableRefUtil MoveUtil;

    bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
    bslma::TestAllocator oa2("object2", veryVeryVeryVerbose);
    bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

    {
        TObj        mX(&oa);
        const TObj& X = mX;
        bsl::string k(&sa);

        for (int i = 0; i < k_NUM_KEYS; ++i) {
            bsls::ObjectBuffer<TYPE> buffer;
            TTF::emplace(buffer.address(), i, &oa);
            bslma::DestructorGuard<TYPE> guard(buffer.address());

            key(&k, i);
            ASSERTV(i, mX.insert(k,
                                 weight(i),
                                 MoveUtil::move(buffer.object())).second);
        }
        for (int i = 0; i < k_NUM_KEYS; ++i) {
            key(&k, i);
            typename TObj::const_iterator it = X.find(k);
            ASSERTV(i, X.end() != it);
            ASSERTV(i, i == TTF::getIdentifier(it->second));
        }

        // Move construction with the same allocator moves the tree.

        bslma::TestAllocatorMonitor oam(&oa);
        TObj                        mY(MoveUtil::move(mX));
        const TObj&                 Y = mY;
        ASSERT(oam.isTotalSame());
        ASSERT(X.empty());
        ASSERT(static_cast<bsl::size_t>(k_NUM_KEYS) == Y.size());

        // Move construction with a different allocator moves each element
        // and keeps the weights.

        TObj        mZ(MoveUtil::move(mY), &oa2);
        const TObj& Z = mZ;
        ASSERT(static_cast<bsl::size_t>(k_NUM_KEYS) == Z.size());
        for (int i = 0; i < k_NUM_KEYS; ++i) {
            key(&k, i);
            ASSERTV(i, i == TTF::getIdentifier(Z.find(k)->second));
            ASSERTV(i, weight(i) == Z.find(k).weight());
        }

        // `swap` with the same allocator.

        TObj mW(&oa2);
        mW.swap(mZ);
        ASSERT(Z.empty());
        ASSERT(static_cast<bsl::size_t>(k_NUM_KEYS) == mW.size());

        for (int i = 0; i < k_NUM_KEYS; ++i) {
            key(&k, i);
            ASSERTV(i, 1 == mW.erase(k));
        }
        ASSERT(mW.empty());
        mY.clear();
    }
    ASSERT(0 == oa.numBlocksInUse());
    ASSERT(0 == oa2.numBlocksInUse());
}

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
      case 24: {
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

///Example 1: Ranking Search Suggestions
///- - - - - - - - - - - - - - - - - - -
// Suppose we want to suggest, as a user types a search query, the most
// frequent past queries beginning with what has been typed so far.
//
// First, we create a tree mapping each past query to an identifier, with
// the number of times the query was made as its weight:
// ```
    bslma::TestAllocator oa("object", veryVeryVeryVerbose);

    typedef bdlc::WeightedAdaptiveRadixTree<int> Tree;

    Tree queries(&oa);

    queries.insert("weather",          950, 1);
    queries.insert("weather tomorrow", 400, 2);
    queries.insert("web browser",      300, 3);
    queries.insert("wedding dresses",  120, 4);
    queries.insert("weekend",          400, 5);
    queries.insert("world cup",        800, 6);
    ASSERT(6 == queries.size());
// ```
// Then, when the user has typed "we", we obtain the three most frequent
// queries beginning with it, most frequent first ("weather tomorrow" and
// "weekend" have the same weight, and are presented in key order):
// ```
    bsl::vector<Tree::const_iterator> top(&oa);
    queries.topK(&top, "we", 3);

    ASSERT(3 == top.size());
    ASSERT("weather"          == top[0]->first);
    ASSERT(950                == top[0].weight());
    ASSERT("weather tomorrow" == top[1]->first);
    ASSERT("weekend"          == top[2]->first);
// ```
// Next, the user picks "web browser" many times, so we raise its weight:
// ```
    queries.setWeight(queries.find("web browser"), 1000);

    queries.topK(&top, "we", 2);

    ASSERT(2             == top.size());
    ASSERT("web browser" == top[0]->first);
    ASSERT("weather"     == top[1]->first);
// ```
// Finally, we note that the elements are also available in key order, as
// in `bdlc::AdaptiveRadixTree`, and that a prefix having no match yields no
// suggestions:
// ```
    ASSERT("weather" == queries.begin()->first);
    ASSERT(1         == queries.begin()->second);

    queries.topK(&top, "x", 3);
    ASSERT(top.empty());
// ```
      } break;
      case 23: {
        // --------------------------------------------------------------------
        // TESTING TYPE TRAITS
        //
        // Concerns:
        // 1. The tree declares `bslma::UsesBslmaAllocator` and
        //    `bslalg::HasStlIterators`.
        //
        // 2. The iterator types provide the bidirectional iterator typedefs.
        //
        // Plan:
        // 1. Check the traits and typedefs with `ASSERT`.  (C-1,2)
        //
        // Testing:
        //   CONCERN: type traits
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING TYPE TRAITS"
                            "\n===================\n");

        ASSERT(bslma::UsesBslmaAllocator<Obj>::value);
        ASSERT(bslma::UsesBslmaAllocator<SObj>::value);
        ASSERT(bslalg::HasStlIterators<Obj>::value);

        ASSERT((bsl::is_same<Iter::iterator_category,
                             bsl::bidirectional_iterator_tag>::value));
        ASSERT((bsl::is_same<Iter::value_type, Obj::value_type>::value));
        ASSERT((bsl::is_same<ConstIter::value_type,
                             Obj::value_type>::value));
        ASSERT((bsl::is_same<ConstIter::reference,
                             const Obj::value_type&>::value));
        ASSERT((bsl::is_same<Iter::pointer, Obj::value_type *>::value));
        ASSERT((bsl::is_same<Obj::weight_type, bsl::uint32_t>::value));
        ASSERT((bsl::is_same<Obj::key_type, bsl::string_view>::value));
        ASSERT((bsl::is_same<Obj::mapped_type, int>::value));
        ASSERT((bsl::is_same<Obj::allocator_type, bsl::allocator<> >::value));
      } break;
      case 22: {
        // --------------------------------------------------------------------
        // TESTING PRECONDITIONS
        //
        // Concerns:
        // 1. Precondition violations are detected in appropriate build
        //    modes.
        //
        // Plan:
        // 1. Use `ASSERT_SAFE_FAIL`/`ASSERT_FAIL` and the matching `PASS`
        //    macros on each checked precondition.  (C-1)
        //
        // Testing:
        //   CONCERN: precondition violations are detected
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING PRECONDITIONS"
                            "\n=====================\n");

        bslma::TestAllocator         oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator         oa2("other", veryVeryVeryVerbose);
        bsls::AssertTestHandlerGuard hG;

        Obj mX(&oa);  const Obj& X = mX;
        gg(&mX, "a:1 b:2");
        Obj mY(&oa2);
        Obj mZ(&oa);
        gg(&mZ, "a:1");

        ConstIter singular;
        ASSERT_SAFE_FAIL(++singular);
        ASSERT_SAFE_FAIL(--singular);
        ASSERT_SAFE_FAIL(*singular);
        ASSERT_SAFE_FAIL(singular.operator->());
        ASSERT_SAFE_FAIL(singular.weight());

        ConstIter e = X.end();
        ASSERT_SAFE_FAIL(++e);
        ASSERT_SAFE_FAIL(*e);
        ASSERT_SAFE_FAIL(e.weight());
        ASSERT_SAFE_PASS(--e);

        ConstIter b = X.begin();
        ASSERT_SAFE_FAIL(--b);

        ASSERT_SAFE_FAIL(mX.erase(X.end()));
        ASSERT_SAFE_FAIL(mX.erase(mZ.begin()));
        ASSERT_SAFE_FAIL(mX.setWeight(X.end(), 1));
        ASSERT_SAFE_FAIL(mX.setWeight(mZ.begin(), 1));
        ASSERT_SAFE_PASS(mX.setWeight(X.begin(), 1));
        ASSERT_SAFE_FAIL(mX.swap(mY));
        ASSERT_SAFE_PASS(mX.swap(mZ));

        bsl::vector<ConstIter> result(&oa);
        ASSERT_FAIL(X.topK(0, "", 1));
        ASSERT_PASS(X.topK(&result, "", 1));
      } break;
      case 21: {
        // --------------------------------------------------------------------
        // TESTING ELEMENT TYPES
        //
        // Concerns:
        // 1. The tree works with allocating, non-default-constructible, and
        //    bitwise-movable `VALUE` types, using the object allocator for
        //    each element, and is exception neutral.
        //
        // 2. Move-only types can be inserted by move and moved between
        //    trees.
        //
        // 3. The weights are kept by copies and moves.
        //
        // Plan:
        // 1. Run `testCopyable` for the copyable `bsltf` types, using the
        //    exception-test macros around insertions and copies.  (C-1,3)
        //
        // 2. Run `testMovable` for the copyable and move-only `bsltf` types.
        //    (C-2,3)
        //
        // Testing:
        //   CONCERN: element types (`bsltf`)
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING ELEMENT TYPES"
                            "\n=====================\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCopyable,
                                                 TEST_TYPES_COPYABLE);
        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testMovable,
                                                 TEST_TYPES_MOVABLE);
      } break;
      case 20: {
        // --------------------------------------------------------------------
        // TESTING LEAF AND LEAF PROCTOR
        //
        // Concerns:
        // 1. `allocate` obtains one block of `allocationSize(n)` bytes at
        //    `alignment()` from the allocator, holding the key bytes (at
        //    `keyData`) and the weight, with the node header of a leaf.
        //
        // 2. `key` returns the stored key once the element is constructed,
        //    and `destroy` destroys the element and returns the block.
        //
        // 3. The proctor destroys its leaf unless released.
        //
        // Plan:
        // 1. Allocate leaves with keys of several lengths (including empty
        //    and holding a null byte) from a test allocator, construct their
        //    elements, check the fields, and destroy them, checking the
        //    allocator after each step.  (C-1,2)
        //
        // 2. Let a proctor destroy a leaf, and release another.  (C-3)
        //
        // Testing:
        //   Leaf *allocate(const string_view&, uint32_t, const alloc_type&);
        //   size_t alignment();
        //   size_t allocationSize(size_t keyLength);
        //   void destroy(Node *leaf, const allocator_type& allocator);
        //   string_view key(const Node *leaf);
        //   char *keyData(WeightedAdaptiveRadixTree_Leaf *leaf);
        //   WeightedAdaptiveRadixTree_LeafProctor(Leaf *, const allocator<>&);
        //   ~WeightedAdaptiveRadixTree_LeafProctor();
        //   void release();
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING LEAF AND LEAF PROCTOR"
                            "\n=============================\n");

        typedef bdlc::WeightedAdaptiveRadixTree_Leaf<bsl::string>  Leaf;
        typedef bdlc::WeightedAdaptiveRadixTree_LeafProctor<bsl::string>
                                                                   Proctor;
        typedef Leaf::allocator_type                               Alloc;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        const Alloc          alloc(&oa);

        ASSERT(bsls::AlignmentFromType<Leaf>::VALUE == Leaf::alignment());
        ASSERT(sizeof(Leaf) + 5 == Leaf::allocationSize(5));
        ASSERT(sizeof(Leaf)     == Leaf::allocationSize(0));

        static const struct {
            int         d_line;
            const char *d_key;
            bsl::size_t d_length;
            Weight      d_weight;
        } DATA[] = {
            { L_, "",          0, 0           },
            { L_, "a",         1, 1           },
            { L_, "a\0b",      3, 0xFFFFFFFFU },
            { L_, "abcdefghi", 9, 12345       },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int              LINE = DATA[ti].d_line;
            const bsl::string_view KEY(DATA[ti].d_key, DATA[ti].d_length);

            Leaf *leaf = Leaf::allocate(KEY, DATA[ti].d_weight, alloc);
            ASSERTV(LINE, 1 == oa.numBlocksInUse());
            // The allocator may round the size up to the alignment.

            const bsls::Types::Int64 SIZE = static_cast<bsls::Types::Int64>(
                                            Leaf::allocationSize(KEY.size()));
            const bsls::Types::Int64 ALIGN = static_cast<bsls::Types::Int64>(
                                                           Leaf::alignment());
            ASSERTV(LINE, oa.numBytesInUse(), SIZE,
                    SIZE <= oa.numBytesInUse()
                                       && oa.numBytesInUse() < SIZE + ALIGN);
            ASSERTV(LINE, 0 == reinterpret_cast<bsl::size_t>(leaf) %
                                                          Leaf::alignment());
            ASSERTV(LINE, ImpNode::e_LEAF   == leaf->d_type);
            ASSERTV(LINE, 0                 == leaf->d_parent_p);
            ASSERTV(LINE, DATA[ti].d_weight == leaf->d_weight);
            ASSERTV(LINE, Leaf::keyData(leaf) ==
                               reinterpret_cast<char *>(leaf) + sizeof(Leaf));
            ASSERTV(LINE, 0 == bsl::memcmp(Leaf::keyData(leaf),
                                           KEY.data(),
                                           KEY.size()));

            // Construct the element with an allocating value.

            bslma::ConstructionUtil::construct(
                       leaf->d_value.address(),
                       alloc,
                       bsl::string_view(Leaf::keyData(leaf), KEY.size()),
                       bsl::string("a string long enough to allocate", &oa));
            ASSERTV(LINE, 2 == oa.numBlocksInUse());
            ASSERTV(LINE, KEY == Leaf::key(leaf));

            if (0 == ti % 2) {
                Leaf::destroy(leaf, alloc);
            }
            else {
                Proctor proctor(leaf, alloc);
            }
            ASSERTV(LINE, 0 == oa.numBlocksInUse());
        }

        // A released proctor does not destroy its leaf.

        {
            Leaf *leaf = Leaf::allocate("key", 1, alloc);
            bslma::ConstructionUtil::construct(
                                  leaf->d_value.address(),
                                  alloc,
                                  bsl::string_view(Leaf::keyData(leaf), 3),
                                  bsl::string(&oa));
            {
                Proctor proctor(leaf, alloc);
                proctor.release();
            }
            ASSERT(0 < oa.numBlocksInUse());
            Leaf::destroy(leaf, alloc);
            ASSERT(0 == oa.numBlocksInUse());
        }
      } break;
      case 19: {
        // --------------------------------------------------------------------
        // TESTING RANDOM OPERATIONS
        //
        // Concerns:
        // 1. Any sequence of insertions (by copy and `insert_or_assign`),
        //    erasures (by key and by position), and weight changes (raising,
        //    lowering, and keeping weights) leaves the tree equal to a model,
        //    and `topK` agrees with a brute-force computation, for keys with
        //    null bytes, 0xFF bytes, shared stems longer than 8 bytes, and
        //    keys that are prefixes of other keys.
        //
        // 2. This holds for weights drawn from small ranges (many ties) and
        //    from the full 32-bit range.
        //
        // Plan:
        // 1. For several seeds and weight ranges, apply random operations to
        //    a tree and a model, comparing them after each; every few
        //    operations compare `topK` with a brute-force computation for a
        //    random prefix and several `k`.  Erase everything at the end.
        //    (C-1,2)
        //
        // Testing:
        //   CONCERN: random operations agree with a model and brute force
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING RANDOM OPERATIONS"
                            "\n=========================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        static const Weight MODULI[] = { 1, 4, 1000, 0 };  // 0: 32-bit range
        for (int mi = 0; mi < 4; ++mi) {
        for (unsigned int seed = 1; seed <= 2; ++seed) {
            const Weight MOD   = MODULI[mi];
            unsigned int state = seed * 104729 + mi;

            Obj         mX(&oa);  const Obj& X = mX;
            Model       model(&sa);
            bsl::string key(&sa);

            for (int op = 0; op < 2000; ++op) {
                randomKey(&key, &state);
                const unsigned int r = nextRandom(&state) % 12;
                Weight             w = (nextRandom(&state) << 8)
                                     ^ nextRandom(&state);
                if (MOD) {
                    w %= MOD;
                }
                if (r < 5) {
                    const bool isNew = 0 == model.count(key);
                    ASSERTV(mi, seed, op,
                            isNew == mX.insert(key, w, op).second);
                    if (isNew) {
                        model[key] = WeightedValue(w, op);
                    }
                }
                else if (r < 6) {
                    const bool isNew = 0 == model.count(key);
                    ASSERTV(mi, seed, op,
                            isNew == mX.insert_or_assign(key, w, op).second);
                    model[key] = WeightedValue(w, op);
                }
                else if (r < 7) {
                    ASSERTV(mi, seed, op,
                            model.erase(key) == mX.erase(key));
                }
                else if (r < 8 && !model.empty()) {
                    Model::iterator mt = model.lower_bound(key);
                    if (mt == model.end()) {
                        mt = model.begin();
                    }
                    mX.erase(X.find(mt->first));
                    model.erase(mt);
                }
                else if (!model.empty()) {
                    Model::iterator mt = model.lower_bound(key);
                    if (mt == model.end()) {
                        mt = model.begin();
                    }
                    const Weight nw = 0 == r % 3 ? mt->second.first : w;
                    mX.setWeight(X.find(mt->first), nw);
                    mt->second.first = nw;
                }
                ASSERTV(mi, seed, op, sameAs(X, model));

                if (0 == op % 7) {
                    bsl::string prefix(key, &sa);
                    prefix.resize(nextRandom(&state) % (key.size() + 1));
                    static const bsl::size_t KS[] = { 0, 1, 3, 10, 5000 };
                    for (int ki = 0; ki < 5; ++ki) {
                        ASSERTV(mi, seed, op, KS[ki],
                                checkTopK(X, model, prefix, KS[ki], &sa));
                    }
                }
            }
            while (!model.empty()) {
                ASSERTV(mi, seed, 1 == mX.erase(model.begin()->first));
                model.erase(model.begin());
                if (0 == model.size() % 16) {
                    ASSERTV(mi, seed, sameAs(X, model));
                    ASSERTV(mi, seed, checkTopK(X, model, "", 5, &sa));
                }
            }
            ASSERTV(mi, seed, X.empty());
            ASSERTV(mi, seed, 0 == oa.numBlocksInUse());
        }
        }
      } break;
      case 18: {
        // --------------------------------------------------------------------
        // TESTING TOP-K QUERIES
        //
        // Concerns:
        // 1. `topK` loads the (at most) `k` elements of greatest weight
        //    whose keys begin with `prefix`, by decreasing weight, and by
        //    increasing key among equal weights.
        //
        // 2. `k == 0`, a `k` larger than the number of matches, an empty
        //    prefix, a prefix equal to a key, a prefix ending inside a
        //    compressed path, and a prefix having no match are handled.
        //
        // 3. The previous contents of `result` are discarded.
        //
        // 4. Temporary memory comes from the allocator of `result` only (not
        //    from the tree's allocator or the default allocator), and if an
        //    exception is thrown `result` is unchanged.
        //
        // 5. Weights at the extremes (0 and `0xFFFFFFFF`) are ordered
        //    correctly.
        //
        // Plan:
        // 1. For a table of specs, prefixes, and `k`, compare the keys
        //    returned with the expected keys.  (C-1..3,5)
        //
        // 2. Build trees whose nodes are of each size class, with distinct
        //    and with equal weights, and compare `topK` with brute force for
        //    every prefix length and several `k`.  (C-1,2)
        //
        // 3. Use a separate test allocator for `result`, run `topK` within
        //    the exception-test macros, and monitor the object and default
        //    allocators.  (C-4)
        //
        // Testing:
        //   void topK(vector<const_iterator> *, const string_view&, size_t);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING TOP-K QUERIES"
                            "\n=====================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator ra("result", veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        if (verbose) printf("\tTable of queries.\n");
        {
            static const struct {
                int         d_line;
                const char *d_spec;
                const char *d_prefix;
                int         d_k;
                const char *d_expected;
            } DATA[] = {
                { L_, "",                  "",    3, ""                     },
                { L_, "a:1",               "",    0, ""                     },
                { L_, "a:1",               "",    1, "a"                    },
                { L_, "a:1",               "a",   5, "a"                    },
                { L_, "a:1",               "ab",  5, ""                     },
                { L_, "a:1",               "b",   5, ""                     },
                { L_, "a:1 b:2 c:3",       "",    2, "c b"                  },
                { L_, "a:1 b:2 c:3",       "",    9, "c b a"                },
                { L_, "c:5 b:5 a:5",       "",    2, "a b"                  },
                { L_, "c:5 b:5 a:5 d:6",   "",    3, "d a b"                },
                { L_, "ab:1 a:1 abc:1",    "a",   3, "a ab abc"             },
                { L_, "ab:1 a:1 abc:1",    "ab",  3, "ab abc"               },
                { L_, "ab:3 a:1 abc:2",    "a",   2, "ab abc"               },
                { L_, "ab:3 a:1 abc:2",    "abc", 2, "abc"                  },
                { L_, "_:7 a:1",           "",    1, ""                     },
                { L_, "_:7 a:9",           "",    2, "a "                   },
                { L_, "x:0 y:4294967295",  "",    2, "y x"                  },
                { L_, "x:4294967295 y:0",  "",    1, "x"                    },
                { L_, "abcdefghijk:1 abcdefghijm:2 abcdefghx:3",
                                           "abcdefghij", 5,
                                                   "abcdefghijm abcdefghijk" },
                { L_, "abcdefghijk:1 abcdefghijm:2 abcdefghx:3",
                                           "abcdefgh", 1, "abcdefghx"       },
                { L_, "abcdefghijk:1 abcdefghijm:2 abcdefghx:3",
                                           "abcdefghiz", 1, ""              },
                { L_, "ba:2 bb:2 bc:9 a:9 c:9", "b", 2, "bc ba"             },
                { L_, "ba:2 bb:2 bc:9 a:9 c:9", "",  4, "a bc c ba"         },
            };
            const int NUM_DATA = sizeof DATA / sizeof *DATA;

            for (int ti = 0; ti < NUM_DATA; ++ti) {
                const int LINE = DATA[ti].d_line;

                Obj mX(&oa);  const Obj& X = mX;
                gg(&mX, DATA[ti].d_spec);

                bsl::vector<ConstIter> result(&ra);
                result.push_back(X.begin());
                X.topK(&result, DATA[ti].d_prefix, DATA[ti].d_k);

                // The empty key is shown as nothing between separators.

                const bsl::string keys = keysOf(result, &sa);
                ASSERTV(LINE, keys, DATA[ti].d_expected == keys);
            }
        }
        {
            // The empty key ranks first when heaviest.

            Obj mX(&oa);  const Obj& X = mX;
            gg(&mX, "_:7 a:1 b:3");
            bsl::vector<ConstIter> result(&ra);
            X.topK(&result, "", 2);
            ASSERT(2 == result.size());
            ASSERT(result[0]->first.empty());
            ASSERT(7 == result[0].weight());
            ASSERT("b" == result[1]->first);
        }

        if (verbose) printf("\tNodes of each size class.\n");
        {
            static const int NUMS[] = { 1, 2, 4, 5, 16, 17, 48, 49, 256 };
            const int        NUM_NUMS = sizeof NUMS / sizeof *NUMS;

            for (int ni = 0; ni < NUM_NUMS; ++ni) {
            for (int distinct = 0; distinct < 2; ++distinct) {
                const int N = NUMS[ni];

                Obj   mX(&oa);  const Obj& X = mX;
                Model model(&sa);

                for (int i = 0; i < N; ++i) {
                    // A 10-byte stem, a distinguishing byte, and a tail;
                    // the stem alone is also a key.

                    bsl::string key("stemstemst", &sa);
                    key.push_back(static_cast<char>((i * 97) % 256));
                    key.append(i % 2 ? "x" : "yz");
                    const Weight w = distinct ? static_cast<Weight>(
                                                         (i * 31) % 1000 + 1)
                                              : 5;
                    ASSERTV(N, i, mX.insert(key, w, i).second);
                    model[key] = WeightedValue(w, i);
                }
                mX.insert("stemstemst", 5, -1);
                model["stemstemst"] = WeightedValue(5, -1);
                mX.insert("other", 3, -2);
                model["other"] = WeightedValue(3, -2);
                ASSERTV(N, sameAs(X, model));

                static const char *PREFIXES[] = { "", "s", "stem",
                                                  "stemstems",
                                                  "stemstemst", "o", "z" };
                for (int pi = 0; pi < 7; ++pi) {
                    static const bsl::size_t KS[] = { 0, 1, 2, 7, 300 };
                    for (int ki = 0; ki < 5; ++ki) {
                        ASSERTV(N, pi, KS[ki], checkTopK(X,
                                                         model,
                                                         PREFIXES[pi],
                                                         KS[ki],
                                                         &sa));
                    }
                }
                // A prefix ending at the distinguishing byte.

                bsl::string prefix("stemstemst", &sa);
                prefix.push_back(static_cast<char>(97 % 256));
                ASSERTV(N, checkTopK(X, model, prefix, 3, &sa));
            }
            }
        }

        if (verbose) printf("\tAllocators and exception safety.\n");
        {
            Obj mX(&oa);  const Obj& X = mX;
            gg(&mX, "a:5 ab:7 abc:1 abd:7 b:9 ba:2 c:0");

            bslma::TestAllocator         da("default", veryVeryVeryVerbose);
            bslma::DefaultAllocatorGuard dag(&da);
            bslma::TestAllocatorMonitor  oam(&oa);

            bsl::vector<ConstIter> result(&ra);
            result.push_back(X.end());
            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(ra) {
                ASSERT(1 == result.size() && X.end() == result[0]);
                X.topK(&result, "a", 3);
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            ASSERT("ab abd a" == keysOf(result, &sa));
            ASSERT(oam.isTotalSame());
            ASSERT(0 == da.numBlocksTotal());
        }
        ASSERT(0 == oa.numBlocksInUse());
        ASSERT(0 == ra.numBlocksInUse());
      } break;
      case 17: {
        // --------------------------------------------------------------------
        // TESTING WEIGHT CHANGES
        //
        // Concerns:
        // 1. `setWeight` sets the weight of the element (raising, lowering,
        //    or keeping it, including to 0 and `0xFFFFFFFF`), and subsequent
        //    `topK` queries reflect the change.
        //
        // 2. Neither the key nor the value changes, no memory is allocated,
        //    and no iterator is invalidated.
        //
        // Plan:
        // 1. For a tree from a spec, change the weight of each element in
        //    turn to each of a set of weights, and compare the tree and
        //    `topK` with a model after each change; monitor the allocator
        //    and keep iterators to every element.  (C-1,2)
        //
        // Testing:
        //   void setWeight(const_iterator position, weight_type weight);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING WEIGHT CHANGES"
                            "\n======================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        static const char SPEC[] =
                    "_:3 a:5 ab:7 abc:1 abcdefghijkl:4 abcdefghijkm:4 b:9 c:0";

        Obj mX(&oa);  const Obj& X = mX;
        gg(&mX, SPEC);

        Model                  model(&sa);
        bsl::vector<ConstIter> iterators(&sa);
        for (ConstIter it = X.begin(); it != X.end(); ++it) {
            model[bsl::string(it->first, &sa)] =
                                       WeightedValue(it.weight(), it->second);
            iterators.push_back(it);
        }

        static const Weight WEIGHTS[] = { 0, 1, 4, 8, 0xFFFFFFFFU, 4, 0 };
        const int           NUM_WEIGHTS = sizeof WEIGHTS / sizeof *WEIGHTS;

        bslma::TestAllocatorMonitor oam(&oa);
        for (bsl::size_t i = 0; i < iterators.size(); ++i) {
            for (int wi = 0; wi < NUM_WEIGHTS; ++wi) {
                const Weight W = WEIGHTS[wi];
                mX.setWeight(iterators[i], W);
                model[bsl::string(iterators[i]->first, &sa)].first = W;

                ASSERTV(i, wi, W == iterators[i].weight());
                ASSERTV(i, wi, sameAs(X, model));
                ASSERTV(i, wi, checkTopK(X, model, "", 3, &sa));
                ASSERTV(i, wi, checkTopK(X, model, "a", 2, &sa));
                ASSERTV(i, wi, checkTopK(X, model, "abcdefghijk", 1, &sa));
            }
        }
        ASSERT(oam.isTotalSame());

        // Iterators still refer to the same elements.

        bsl::size_t i = 0;
        for (ConstIter it = X.begin(); it != X.end(); ++it, ++i) {
            ASSERTV(i, iterators[i] == it);
        }
      } break;
      case 16: {
        // --------------------------------------------------------------------
        // TESTING ITERATORS
        //
        // Concerns:
        // 1. Forward and backward iteration (pre- and post-increment and
        //    decrement) visit the elements in key order, and decrementing
        //    `end()` reaches the last element.
        //
        // 2. `operator*`, `operator->`, `weight()`, and `node()` access the
        //    element; values are modifiable through `iterator`.
        //
        // 3. An `iterator` converts to a `const_iterator`; iterators and
        //    constant iterators compare equal exactly when they refer to the
        //    same position; a default-constructed iterator compares equal to
        //    another.
        //
        // 4. `begin`, `end`, `cbegin`, and `cend` delimit the elements.
        //
        // Plan:
        // 1. For a tree from a spec, iterate in both directions with each
        //    operator, compare with the expected keys, weights, and values,
        //    and modify the values through an `iterator`.  (C-1..4)
        //
        // Testing:
        //   iterator begin();
        //   iterator end();
        //   const_iterator cbegin() const;
        //   const_iterator cend() const;
        //   bool operator==(const iterator&, const const_iterator&);
        //   bool operator!=(const iterator&, const const_iterator&);
        //   WeightedAdaptiveRadixTree_Iterator();
        //   WeightedAdaptiveRadixTree_Iterator(const NcIterator& original);
        //   WeightedAdaptiveRadixTree_Iterator& operator=(const NcIterator&);
        //   WeightedAdaptiveRadixTree_Iterator& operator++();
        //   WeightedAdaptiveRadixTree_Iterator& operator--();
        //   WeightedAdaptiveRadixTree_Iterator operator++(int);
        //   WeightedAdaptiveRadixTree_Iterator operator--(int);
        //   reference operator*() const;
        //   pointer operator->() const;
        //   Node *node() const;
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING ITERATORS"
                            "\n=================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        {
            // Default-constructed iterators.

            Iter      i1;
            Iter      i2;
            ConstIter c1;
            ASSERT(i1 == i2);
            ASSERT(i1 == c1);
            ASSERT(c1 == i1);
            ASSERT(0 == c1.node());
        }

        Obj mX(&oa);  const Obj& X = mX;
        gg(&mX, "b:2 a:1 ab:4 _:3 c@:5");

        static const char *const KEYS[]    = { "", "a", "ab", "b", "c" };
        static const Weight      WEIGHTS[] = { 3, 1, 4, 2, 5 };
        static const int         VALUES[]  = { 3, 1, 2, 0, 4 };
        const int                N         = 5;

        ASSERT(X.begin() == X.cbegin());
        ASSERT(X.end()   == X.cend());
        ASSERT(mX.begin() == X.begin());
        ASSERT(mX.end()   == X.end());
        ASSERT(mX.begin() != X.end());

        // Forward, pre-increment.

        int i = 0;
        for (Iter it = mX.begin(); it != mX.end(); ++it, ++i) {
            const bsl::size_t len = 4 == i ? 2 : bsl::strlen(KEYS[i]);
            ASSERTV(i, bsl::string_view(KEYS[i], len) == it->first);
            ASSERTV(i, bsl::string_view(KEYS[i], len) == (*it).first);
            ASSERTV(i, WEIGHTS[i] == it.weight());
            ASSERTV(i, VALUES[i]  == it->second);
            ASSERTV(i, ImpNode::e_LEAF == it.node()->d_type);
            it->second += 10;
        }
        ASSERT(N == i);

        // Forward, post-increment, through constant iterators.

        i = 0;
        for (ConstIter it = X.cbegin(); it != X.cend(); ++i) {
            ConstIter prev = it++;
            ASSERTV(i, VALUES[i] + 10 == prev->second);
            ASSERTV(i, WEIGHTS[i] == prev.weight());
        }
        ASSERT(N == i);

        // Backward, pre- and post-decrement.

        ConstIter it = X.end();
        for (i = N - 1; i >= 0; --i) {
            --it;
            ASSERTV(i, VALUES[i] + 10 == it->second);
        }
        ASSERT(X.begin() == it);

        it = X.end();
        ConstIter prev = it--;
        ASSERT(X.end() == prev);
        ASSERT(VALUES[N - 1] + 10 == it->second);

        Iter mit = mX.end();
        Iter mprev = mit--;
        ASSERT(mX.end() == mprev);
        ASSERT(VALUES[N - 1] + 10 == mit->second);
        Iter mnext = mit++;
        ASSERT(mX.end() == mit);
        ASSERT(VALUES[N - 1] + 10 == mnext->second);

        // Conversion, assignment, and mixed comparison.

        Iter      m = mX.begin();
        ConstIter c(m);
        ASSERT(c == m);
        ASSERT(m == c);
        ++m;
        ASSERT(c != m);
        ASSERT(m != c);
        c = m;
        ASSERT(c == m);
        Iter m2;
        m2 = m;
        ASSERT(m2 == m);
        ASSERT(m2.node() == m.node());
      } break;
      case 15: {
        // --------------------------------------------------------------------
        // TESTING FIND, LOWER BOUND, AND PREFIX RANGE
        //
        // Concerns:
        // 1. `find` (modifiable) finds present keys and returns `end()` for
        //    absent ones.
        //
        // 2. `lower_bound` returns the first element not less than the key.
        //
        // 3. `prefixRange` delimits exactly the elements whose keys begin
        //    with the prefix, in key order, or two `lower_bound(prefix)`
        //    iterators if there are none.
        //
        // 4. The `const` and non-`const` overloads agree.
        //
        // Plan:
        // 1. For a tree from a spec, compare with a model for a table of
        //    probe keys.  (C-1..4)
        //
        // Testing:
        //   iterator find(const string_view& key);
        //   iterator lower_bound(const string_view& key);
        //   pair<iterator, iterator> prefixRange(const string_view& prefix);
        //   const_iterator lower_bound(const string_view& key) const;
        //   pair<const_iterator, const_iterator> prefixRange(prefix) const;
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING FIND, LOWER BOUND, AND PREFIX RANGE"
                            "\n===========================================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        Obj mX(&oa);  const Obj& X = mX;
        gg(&mX, "_:1 a:2 ab:3 abc:4 abcdefghijkl:5 abcdefghijkm:6 b:7 bb:8 "
                "c:9");

        Model model(&sa);
        for (ConstIter it = X.begin(); it != X.end(); ++it) {
            model[bsl::string(it->first, &sa)] =
                                       WeightedValue(it.weight(), it->second);
        }

        static const char *PROBES[] = { "", "a", "aa", "ab", "abc", "abcd",
                                        "abcdefghijk", "abcdefghijkl",
                                        "abcdefghijkz", "b", "ba", "bb",
                                        "bc", "c", "d", "\xFF" };

        const int NUM_PROBES = sizeof PROBES / sizeof *PROBES;

        for (int pi = 0; pi < NUM_PROBES; ++pi) {
            const bsl::string PROBE(PROBES[pi], &sa);

            Model::const_iterator mt = model.find(PROBE);
            Iter                  it = mX.find(PROBE);
            ASSERTV(PROBE, (mt == model.end()) == (it == mX.end()));
            if (mt != model.end()) {
                ASSERTV(PROBE, mt->second.second == it->second);
            }

            Model::const_iterator lb  = model.lower_bound(PROBE);
            Iter                  mlb = mX.lower_bound(PROBE);
            ConstIter             clb = X.lower_bound(PROBE);
            ASSERTV(PROBE, mlb == clb);
            if (lb == model.end()) {
                ASSERTV(PROBE, X.end() == clb);
            }
            else {
                ASSERTV(PROBE, X.end() != clb
                            && bsl::string_view(lb->first) == clb->first);
            }

            bsl::pair<Iter, Iter>           mr = mX.prefixRange(PROBE);
            bsl::pair<ConstIter, ConstIter> cr = X.prefixRange(PROBE);
            ASSERTV(PROBE, mr.first == cr.first && mr.second == cr.second);

            bsl::vector<bsl::string> expected(&sa);
            for (mt = model.begin(); mt != model.end(); ++mt) {
                if (0 == mt->first.compare(0, PROBE.size(), PROBE)) {
                    expected.push_back(mt->first);
                }
            }
            bsl::size_t n = 0;
            for (ConstIter j = cr.first; j != cr.second; ++j, ++n) {
                ASSERTV(PROBE, n < expected.size()
                            && bsl::string_view(expected[n]) == j->first);
            }
            ASSERTV(PROBE, expected.size() == n);
            if (expected.empty()) {
                ASSERTV(PROBE, clb == cr.first && clb == cr.second);
            }
        }
      } break;
      case 14: {
        // --------------------------------------------------------------------
        // TESTING MOVE INSERTION AND INSERT OR ASSIGN
        //
        // Concerns:
        // 1. `insert` with a `MovableRef` inserts a new element having the
        //    weight and the moved value, and has no effect (leaving the
        //    value unmoved) if the key is present.
        //
        // 2. `insert_or_assign` assigns the weight and value of a present
        //    element (returning `false`) and inserts otherwise (returning
        //    `true`), raising or lowering the weight.
        //
        // 3. Elements are created with the object allocator, and an
        //    exception during insertion leaves the tree unchanged.
        //
        // Plan:
        // 1. Insert allocating string values by move and by
        //    `insert_or_assign` into a tree of strings, checking the
        //    results, the weights reported by `topK`, the moved-from
        //    values, and the allocators, under injected exceptions.
        //    (C-1..3)
        //
        // Testing:
        //   pair<iterator, bool> insert(const string_view&, weight, MovRef);
        //   insert_or_assign(const string_view&, weight, const VALUE&);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING MOVE INSERTION AND INSERT OR ASSIGN"
                            "\n===========================================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        const char *LONG = "a value long enough to require an allocation";

        {
            SObj mX(&oa);  const SObj& X = mX;

            bsl::string                     v1(LONG, &oa);
            bsl::pair<SObj::iterator, bool> r =
                                       mX.insert("k1", 5, MoveUtil::move(v1));
            ASSERT(r.second);
            ASSERT(LONG == r.first->second);
            ASSERT(5    == r.first.weight());
            ASSERT(&oa == r.first->second.get_allocator().mechanism());

            bsl::string v2(LONG, &sa);
            r = mX.insert("k1", 9, MoveUtil::move(v2));
            ASSERT(!r.second);
            ASSERT(LONG == v2);  // not moved
            ASSERT(5    == r.first.weight());

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                bsl::string       v3(LONG, &sa);
                const bsl::size_t size = X.size();
                r = mX.insert("k2", 7, MoveUtil::move(v3));
                ASSERT(size + 1 == X.size());
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            ASSERT(2 == X.size());
            ASSERT(7 == X.find("k2").weight());
            ASSERT(&oa == X.find("k2")->second.get_allocator().mechanism());

            // `insert_or_assign`: assign (raise and lower), then insert.

            bsl::string v4("short", &sa);
            r = mX.insert_or_assign("k1", 100, v4);
            ASSERT(!r.second);
            ASSERT("short" == r.first->second);
            ASSERT(100     == r.first.weight());

            bsl::vector<SObj::const_iterator> top(&sa);
            X.topK(&top, "k", 1);
            ASSERT(1 == top.size() && "k1" == top[0]->first);

            r = mX.insert_or_assign("k1", 1, v4);
            ASSERT(!r.second);
            ASSERT(1 == r.first.weight());
            X.topK(&top, "k", 1);
            ASSERT(1 == top.size() && "k2" == top[0]->first);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                const bsl::string v5(LONG, &sa);
                const bsl::size_t size = X.size();
                r = mX.insert_or_assign("k3", 50, v5);
                ASSERT(size + 1 == X.size());
                ASSERT(r.second);
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            ASSERT(3  == X.size());
            ASSERT(50 == X.find("k3").weight());
            ASSERT(&oa == X.find("k3")->second.get_allocator().mechanism());
            X.topK(&top, "", 3);
            ASSERT(3 == top.size());
            ASSERT("k3" == top[0]->first);
            ASSERT("k2" == top[1]->first);
            ASSERT("k1" == top[2]->first);
        }
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 13: {
        // --------------------------------------------------------------------
        // TESTING ERASE
        //
        // Concerns:
        // 1. `erase(key)` removes the element having the key and returns 1,
        //    or returns 0 with no effect if there is none.
        //
        // 2. `erase(position)` (both overloads) removes the element and
        //    returns an iterator to the following element.
        //
        // 3. Erasure frees the element's memory, keeps the other iterators
        //    valid, and updates the results of `topK` (in particular when
        //    the erased element was the heaviest).
        //
        // Plan:
        // 1. For each element of trees built from a table of specs, erase it
        //    by key and by position from copies, and compare the trees with
        //    a model and `topK` with brute force.  (C-1..3)
        //
        // Testing:
        //   size_type erase(const string_view& key);
        //   iterator erase(const_iterator position);
        //   iterator erase(iterator position);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING ERASE"
                            "\n=============\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        static const char *SPECS[] = {
            "a:1",
            "a:1 b:2",
            "_:5 a:1 ab:9 abc:2",
            "abcdefghijkl:3 abcdefghijkm:4 abcdefghx:5 b:1",
            "a:9 b:9 c:9 d:9 e:9",
        };

        const int NUM_SPECS = sizeof SPECS / sizeof *SPECS;

        for (int si = 0; si < NUM_SPECS; ++si) {
            Obj mX(&oa);  const Obj& X = mX;
            gg(&mX, SPECS[si]);

            Model full(&sa);
            for (ConstIter it = X.begin(); it != X.end(); ++it) {
                full[bsl::string(it->first, &sa)] =
                                       WeightedValue(it.weight(), it->second);
            }

            ASSERTV(si, 0 == mX.erase("absent"));
            ASSERTV(si, sameAs(X, full));

            for (int mode = 0; mode < 3; ++mode) {
                for (Model::const_iterator mt = full.begin();
                     mt != full.end();
                     ++mt) {
                    Obj   mY(X, &oa);  const Obj& Y = mY;
                    Model model(full, &sa);
                    model.erase(mt->first);

                    ConstIter next = Y.find(mt->first);
                    ++next;
                    const bsls::Types::Int64 blocks = oa.numBlocksInUse();
                    if (0 == mode) {
                        ASSERTV(si, 1 == mY.erase(mt->first));
                        ASSERTV(si, 0 == mY.erase(mt->first));
                    }
                    else if (1 == mode) {
                        ConstIter pos = Y.find(mt->first);
                        ASSERTV(si, next == mY.erase(pos));
                    }
                    else {
                        Iter pos = mY.find(mt->first);
                        ASSERTV(si, next == mY.erase(pos));
                    }
                    ASSERTV(si, mode, blocks > oa.numBlocksInUse());
                    ASSERTV(si, mode, sameAs(Y, model));
                    ASSERTV(si, mode, checkTopK(Y, model, "", 2, &sa));
                    ASSERTV(si, mode, checkTopK(Y, model, "a", 1, &sa));
                }
            }
        }
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 12: {
        // --------------------------------------------------------------------
        // TESTING MOVE ASSIGNMENT
        //
        // Concerns:
        // 1. With the same allocator, the contents (and weights) are moved
        //    without allocation, and the source is left empty.
        //
        // 2. With different allocators, the target gets the source's value,
        //    using its own allocator.
        //
        // 3. Self-assignment has no effect, and the operator returns a
        //    reference to the target.
        //
        // Plan:
        // 1. For pairs of specs, move-assign with the same and with
        //    different allocators, and compare with a copy of the source
        //    taken beforehand.  (C-1..3)
        //
        // Testing:
        //   Obj& operator=(MovableRef<Obj> rhs);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING MOVE ASSIGNMENT"
                            "\n=======================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator oa2("object2", veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        static const char *SPECS[] = { "", "a:1", "a:1 b:2 ab:3",
                                       "abcdefghijkl:7 _:0" };

        const int NUM_SPECS = sizeof SPECS / sizeof *SPECS;

        for (int i = 0; i < NUM_SPECS; ++i) {
            for (int j = 0; j < NUM_SPECS; ++j) {
                Obj mZ(&sa);  const Obj& Z = mZ;
                gg(&mZ, SPECS[j]);

                {
                    Obj mX(&oa);  const Obj& X = mX;
                    gg(&mX, SPECS[i]);
                    Obj mY(&oa);  const Obj& Y = mY;
                    gg(&mY, SPECS[j]);

                    bslma::TestAllocatorMonitor oam(&oa);

                    Obj *mR = &(mX = MoveUtil::move(mY));
                    ASSERTV(i, j, &X == mR);
                    ASSERTV(i, j, oam.isTotalSame());
                    ASSERTV(i, j, Z == X);
                    ASSERTV(i, j, Y.empty());
                }
                {
                    Obj mX(&oa);  const Obj& X = mX;
                    gg(&mX, SPECS[i]);
                    Obj mY(&oa2);
                    gg(&mY, SPECS[j]);

                    Obj *mR = &(mX = MoveUtil::move(mY));
                    ASSERTV(i, j, &X == mR);
                    ASSERTV(i, j, Z == X);
                    ASSERTV(i, j, &oa == X.get_allocator().mechanism());
                }
                ASSERTV(i, j, 0 == oa2.numBlocksInUse());
            }

            Obj mX(&oa);  const Obj& X = mX;
            gg(&mX, SPECS[i]);
            Obj mZ(X, &sa);

            bslma::TestAllocatorMonitor oam(&oa);

            Obj *mR = &(mX = MoveUtil::move(mX));
            ASSERTV(i, &X == mR);
            ASSERTV(i, oam.isTotalSame());
            ASSERTV(i, mZ == X);
        }
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 11: {
        // --------------------------------------------------------------------
        // TESTING MOVE CONSTRUCTORS
        //
        // Concerns:
        // 1. The move constructor takes the source's allocator, moves the
        //    contents (and weights) without allocation, and leaves the
        //    source empty.
        //
        // 2. The extended move constructor moves the contents if the
        //    allocators are equal, and otherwise moves each element into
        //    memory from the new allocator.
        //
        // 3. `topK` works on the moved-to tree.
        //
        // Plan:
        // 1. For a table of specs, move-construct with each constructor and
        //    compare with a copy of the source taken beforehand.  (C-1..3)
        //
        // Testing:
        //   WeightedAdaptiveRadixTree(MovableRef<Obj> original);
        //   WeightedAdaptiveRadixTree(MovableRef<Obj>, const allocator_type&);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING MOVE CONSTRUCTORS"
                            "\n=========================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator oa2("object2", veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        static const char *SPECS[] = { "", "a:1", "a:1 b:2 ab:3",
                                       "abcdefghijkl:7 _:0 c:9" };

        const int NUM_SPECS = sizeof SPECS / sizeof *SPECS;

        for (int i = 0; i < NUM_SPECS; ++i) {
            Obj mZ(&sa);  const Obj& Z = mZ;
            gg(&mZ, SPECS[i]);
            bsl::vector<ConstIter> expected(&sa);
            Z.topK(&expected, "", 2);

            {
                Obj mX(&oa);  const Obj& X = mX;
                gg(&mX, SPECS[i]);

                bslma::TestAllocatorMonitor oam(&oa);

                Obj mY(MoveUtil::move(mX));  const Obj& Y = mY;
                ASSERTV(i, oam.isTotalSame());
                ASSERTV(i, Z == Y);
                ASSERTV(i, X.empty());
                ASSERTV(i, &oa == Y.get_allocator().mechanism());

                bsl::vector<ConstIter> top(&sa);
                Y.topK(&top, "", 2);
                ASSERTV(i, keysOf(expected, &sa) == keysOf(top, &sa));
            }
            {
                Obj mX(&oa);  const Obj& X = mX;
                gg(&mX, SPECS[i]);

                bslma::TestAllocatorMonitor oam(&oa);

                Obj mY(MoveUtil::move(mX), &oa);  const Obj& Y = mY;
                ASSERTV(i, oam.isTotalSame());
                ASSERTV(i, Z == Y);
                ASSERTV(i, X.empty());
            }
            {
                Obj mX(&oa);
                gg(&mX, SPECS[i]);

                Obj mY(MoveUtil::move(mX), &oa2);  const Obj& Y = mY;
                ASSERTV(i, Z == Y);
                ASSERTV(i, &oa2 == Y.get_allocator().mechanism());

                bsl::vector<ConstIter> top(&sa);
                Y.topK(&top, "", 2);
                ASSERTV(i, keysOf(expected, &sa) == keysOf(top, &sa));
            }
            ASSERTV(i, 0 == oa.numBlocksInUse());
            ASSERTV(i, 0 == oa2.numBlocksInUse());
        }
      } break;
      case 10: {
        // --------------------------------------------------------------------
        // BDEX STREAMING
        //   The component does not support BDEX streaming.
        //
        // Concerns:
        // 1. N/A
        //
        // Plan:
        // 1. N/A
        //
        // Testing:
        //   BDEX STREAMING (not applicable)
        // --------------------------------------------------------------------

        if (verbose) printf("\nBDEX STREAMING"
                            "\n==============\n");
      } break;
      case 9: {
        // --------------------------------------------------------------------
        // TESTING COPY ASSIGNMENT
        //
        // Concerns:
        // 1. The target gets the source's value (including weights), using
        //    its own allocator, and the source is unchanged.
        //
        // 2. Self-assignment has no effect, and the operator returns a
        //    reference to the target.
        //
        // 3. If an exception is thrown, the target is unchanged.
        //
        // Plan:
        // 1. For all pairs of specs, assign within the exception-test
        //    macros and compare.  (C-1..3)
        //
        // Testing:
        //   Obj& operator=(const Obj& rhs);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING COPY ASSIGNMENT"
                            "\n=======================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator oa2("object2", veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        static const char *SPECS[] = { "", "a:1", "a:2", "a:1 b:2 ab:3",
                                       "abcdefghijkl:7 _:0 c:9" };

        const int NUM_SPECS = sizeof SPECS / sizeof *SPECS;

        for (int i = 0; i < NUM_SPECS; ++i) {
            for (int j = 0; j < NUM_SPECS; ++j) {
                Obj mY(&oa2);  const Obj& Y = mY;
                gg(&mY, SPECS[j]);
                Obj mZ(Y, &sa);

                Obj mX(&oa);  const Obj& X = mX;
                gg(&mX, SPECS[i]);
                Obj mW(X, &sa);

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    ASSERTV(i, j, mW == X || mZ == X);
                    Obj *mR = &(mX = Y);
                    ASSERTV(i, j, &X == mR);
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
                ASSERTV(i, j, mZ == X);
                ASSERTV(i, j, mZ == Y);
                ASSERTV(i, j, &oa == X.get_allocator().mechanism());
            }

            Obj mX(&oa);  const Obj& X = mX;
            gg(&mX, SPECS[i]);
            Obj mZ(X, &sa);

            bslma::TestAllocatorMonitor oam(&oa);

            Obj *mR = &(mX = X);
            ASSERTV(i, &X == mR);
            ASSERTV(i, oam.isTotalSame());
            ASSERTV(i, mZ == X);
        }
        ASSERT(0 == oa.numBlocksInUse());
        ASSERT(0 == oa2.numBlocksInUse());
      } break;
      case 8: {
        // --------------------------------------------------------------------
        // TESTING SWAP
        //
        // Concerns:
        // 1. The member `swap` exchanges the values (including weights)
        //    without allocation, and keeps iterators valid (now referring
        //    to the other tree).
        //
        // 2. The free `swap` does the same with equal allocators, and
        //    exchanges the values with unequal allocators.
        //
        // 3. Swapping an object with itself has no effect.
        //
        // Plan:
        // 1. For all pairs of specs, swap with the member and free functions
        //    and compare with copies taken beforehand.  (C-1..3)
        //
        // Testing:
        //   void swap(WeightedAdaptiveRadixTree& other);
        //   void swap(WeightedAdaptiveRadixTree&, WeightedAdaptiveRadixTree&);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING SWAP"
                            "\n============\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator oa2("object2", veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        static const char *SPECS[] = { "", "a:1", "a:2", "a:1 b:2 ab:3",
                                       "abcdefghijkl:7 _:0 c:9" };

        const int NUM_SPECS = sizeof SPECS / sizeof *SPECS;

        for (int i = 0; i < NUM_SPECS; ++i) {
            for (int j = 0; j < NUM_SPECS; ++j) {
                Obj mU(&sa);  gg(&mU, SPECS[i]);
                Obj mV(&sa);  gg(&mV, SPECS[j]);

                Obj mX(&oa);  const Obj& X = mX;  gg(&mX, SPECS[i]);
                Obj mY(&oa);  const Obj& Y = mY;  gg(&mY, SPECS[j]);

                ConstIter xb = X.begin();

                bslma::TestAllocatorMonitor oam(&oa);
                mX.swap(mY);
                ASSERTV(i, j, oam.isTotalSame());
                ASSERTV(i, j, mV == X && mU == Y);
                ASSERTV(i, j, xb == Y.begin());

                swap(mX, mY);
                ASSERTV(i, j, oam.isTotalSame());
                ASSERTV(i, j, mU == X && mV == Y);

                Obj mW(&oa2);  const Obj& W = mW;  gg(&mW, SPECS[j]);
                swap(mX, mW);
                ASSERTV(i, j, mV == X && mU == W);
                ASSERTV(i, j, &oa  == X.get_allocator().mechanism());
                ASSERTV(i, j, &oa2 == W.get_allocator().mechanism());
            }

            Obj mX(&oa);  const Obj& X = mX;  gg(&mX, SPECS[i]);
            Obj mU(X, &sa);
            mX.swap(mX);
            ASSERTV(i, mU == X);
            swap(mX, mX);
            ASSERTV(i, mU == X);
        }
        ASSERT(0 == oa.numBlocksInUse());
        ASSERT(0 == oa2.numBlocksInUse());
      } break;
      case 7: {
        // --------------------------------------------------------------------
        // TESTING COPY CONSTRUCTOR
        //
        // Concerns:
        // 1. The copy has the source's value (including weights), and the
        //    source is unchanged.
        //
        // 2. The copy uses the supplied allocator, or the default allocator
        //    if none is supplied.
        //
        // 3. The copy answers `topK` like the source.
        //
        // 4. The constructor is exception neutral.
        //
        // Plan:
        // 1. For a table of specs, copy-construct with and without an
        //    allocator, within the exception-test macros, and compare.
        //    (C-1..4)
        //
        // Testing:
        //   WeightedAdaptiveRadixTree(const Obj&, const allocator_type&);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING COPY CONSTRUCTOR"
                            "\n========================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator oa2("object2", veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        static const char *SPECS[] = { "", "a:1", "a:1 b:2 ab:3",
                                       "abcdefghijkl:7 _:0 c:9 abcdefghijkm:7"
                                     };

        const int NUM_SPECS = sizeof SPECS / sizeof *SPECS;

        for (int i = 0; i < NUM_SPECS; ++i) {
            Obj mX(&oa);  const Obj& X = mX;
            gg(&mX, SPECS[i]);
            Obj mZ(&sa);
            gg(&mZ, SPECS[i]);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa2) {
                Obj mY(X, &oa2);  const Obj& Y = mY;
                ASSERTV(i, X == Y);
                ASSERTV(i, &oa2 == Y.get_allocator().mechanism());

                bsl::vector<ConstIter> t1(&sa);
                bsl::vector<ConstIter> t2(&sa);
                X.topK(&t1, "", 3);
                Y.topK(&t2, "", 3);
                ASSERTV(i, keysOf(t1, &sa) == keysOf(t2, &sa));
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            ASSERTV(i, mZ == X);

            {
                bslma::TestAllocator da("default", veryVeryVeryVerbose);

                bslma::DefaultAllocatorGuard dag(&da);

                Obj mY(X);  const Obj& Y = mY;
                ASSERTV(i, X == Y);
                ASSERTV(i, &da == Y.get_allocator().mechanism());
            }
            ASSERTV(i, 0 == oa2.numBlocksInUse());
        }
      } break;
      case 6: {
        // --------------------------------------------------------------------
        // TESTING EQUALITY OPERATORS
        //
        // Concerns:
        // 1. Two trees are equal exactly when they have the same keys, with
        //    the same weights and equal values, irrespective of the order of
        //    insertion and of the allocator.
        //
        // 2. `operator!=` is the negation of `operator==`.
        //
        // 3. The operators allocate no memory.
        //
        // Plan:
        // 1. Compare all pairs of trees built from a table of specs, some
        //    differing only in a weight or a value, and some equal but built
        //    in a different order.  (C-1..3)
        //
        // Testing:
        //   bool operator==(const Obj& lhs, const Obj& rhs);
        //   bool operator!=(const Obj& lhs, const Obj& rhs);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING EQUALITY OPERATORS"
                            "\n==========================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator oa2("object2", veryVeryVeryVerbose);

        // Specs having the same "group" are equal.  The value of an element
        // is its index in the spec, so equal specs list keys in the same
        // order.

        static const struct {
            int         d_line;
            int         d_group;
            const char *d_spec;
        } DATA[] = {
            { L_, 0, ""              },
            { L_, 1, "a:1"           },
            { L_, 2, "a:2"           },
            { L_, 3, "b:1"           },
            { L_, 4, "a:1 b:1"       },
            { L_, 5, "b:1 a:1"       },  // values differ from group 4
            { L_, 6, "a:1 b:2"       },
            { L_, 7, "a:1 b:1 c:1"   },
            { L_, 8, "_:0"           },
            { L_, 9, "_:1"           },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        for (int i = 0; i < NUM_DATA; ++i) {
            for (int j = 0; j < NUM_DATA; ++j) {
                Obj mX(&oa);   const Obj& X = mX;  gg(&mX, DATA[i].d_spec);
                Obj mY(&oa2);  const Obj& Y = mY;  gg(&mY, DATA[j].d_spec);

                const bool EXP = DATA[i].d_group == DATA[j].d_group;

                bslma::TestAllocatorMonitor oam(&oa);
                bslma::TestAllocatorMonitor oam2(&oa2);
                ASSERTV(DATA[i].d_line, DATA[j].d_line, EXP == (X == Y));
                ASSERTV(DATA[i].d_line, DATA[j].d_line, !EXP == (X != Y));
                ASSERT(oam.isTotalSame());
                ASSERT(oam2.isTotalSame());
            }
        }

        // Equal values inserted in different orders.

        Obj mX(&oa);  const Obj& X = mX;
        mX.insert("b", 2, 7);
        mX.insert("a", 1, 8);
        Obj mY(&oa);  const Obj& Y = mY;
        mY.insert("a", 1, 8);
        mY.insert("b", 2, 7);
        ASSERT(X == Y);
        mY.setWeight(mY.find("b"), 3);
        ASSERT(X != Y);
      } break;
      case 5: {
        // --------------------------------------------------------------------
        // TESTING PRINT AND OUTPUT OPERATOR
        //
        // Concerns:
        // 1. `print` and `operator<<` format the elements in key order, each
        //    as its key, weight, and value, honor `level` and
        //    `spacesPerLevel`, and return the stream.
        //
        // 2. Nothing is printed to a bad stream.
        //
        // Plan:
        // 1. Compare output with expected strings for a small table.  (C-1,2)
        //
        // Testing:
        //   ostream& print(ostream& s, int level = 0, int sPL = 4) const;
        //   ostream& operator<<(ostream&, const WeightedAdaptiveRadixTree&);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING PRINT AND OUTPUT OPERATOR"
                            "\n=================================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        // `ostringstream::str` returns a string using the default allocator.

        bslma::TestAllocator         da("default", veryVeryVeryVerbose);
        bslma::DefaultAllocatorGuard dag(&da);

        static const struct {
            int         d_line;
            const char *d_spec;
            int         d_level;
            int         d_spacesPerLevel;
            const char *d_expected;
        } DATA[] = {
            { L_, "",        0,  4, "[\n]\n"                               },
            { L_, "",        0, -1, "[ ]"                                  },
            { L_, "b a:7",   0, -1, "[ [ \"a\" 7 1 ] [ \"b\" 0 0 ] ]"      },
            { L_, "b a:7",   1,  2, "  [\n    [\n      \"a\"\n      7\n"
                                    "      1\n    ]\n"
                                    "    [\n      \"b\"\n      0\n"
                                    "      0\n    ]\n"
                                    "  ]\n"                                },
            { L_, "b a:7",  -1,  2, "[\n    [\n      \"a\"\n      7\n"
                                    "      1\n    ]\n"
                                    "    [\n      \"b\"\n      0\n"
                                    "      0\n    ]\n"
                                    "  ]\n"                                },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int LINE = DATA[ti].d_line;

            Obj mX(&oa);  const Obj& X = mX;
            gg(&mX, DATA[ti].d_spec);

            bsl::ostringstream os(&oa);
            ASSERTV(LINE, &os == &X.print(os,
                                          DATA[ti].d_level,
                                          DATA[ti].d_spacesPerLevel));
            ASSERTV(LINE, os.str(), DATA[ti].d_expected == os.str());

            if (-1 == DATA[ti].d_spacesPerLevel && 0 == DATA[ti].d_level) {
                bsl::ostringstream os2(&oa);
                ASSERTV(LINE, &os2 == &(os2 << X));
                ASSERTV(LINE, os2.str(), DATA[ti].d_expected == os2.str());
            }

            bsl::ostringstream bad(&oa);
            bad.setstate(bsl::ios::badbit);
            X.print(bad);
            ASSERTV(LINE, bad.str().empty());
        }
      } break;
      case 4: {
        // --------------------------------------------------------------------
        // TESTING BASIC ACCESSORS
        //
        // Concerns:
        // 1. `begin`/`end` (const) delimit the elements in key order, and
        //    `weight()` returns each element's weight.
        //
        // 2. `find` (const) finds present keys and returns `end()` for
        //    absent ones; `contains` agrees.
        //
        // 3. `size` and `empty` report the number of elements.
        //
        // 4. `get_allocator` returns the object allocator.
        //
        // 5. The accessors allocate no memory.
        //
        // Plan:
        // 1. For a table of specs, compare the accessors with the spec,
        //    monitoring the allocator.  (C-1..5)
        //
        // Testing:
        //   const_iterator begin() const;
        //   bool contains(const string_view& key) const;
        //   bool empty() const;
        //   const_iterator end() const;
        //   const_iterator find(const string_view& key) const;
        //   size_type size() const;
        //   allocator_type get_allocator() const;
        //   bsl::uint32_t weight() const;
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING BASIC ACCESSORS"
                            "\n=======================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        static const struct {
            int         d_line;
            const char *d_spec;
            const char *d_sortedKeys;  // keys in order, space separated
            const char *d_weights;     // matching weights, one digit each
        } DATA[] = {
            { L_, "",                  "",              ""      },
            { L_, "a:1",               "a",             "1"     },
            { L_, "b:2 a:1",           "a b",           "12"    },
            { L_, "ab:3 a:1 abc:9 b",  "a ab abc b",    "1390"  },
            { L_, "x:4 abcdefghij:5",  "abcdefghij x",  "54"    },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int LINE = DATA[ti].d_line;

            Obj mX(&oa);  const Obj& X = mX;
            gg(&mX, DATA[ti].d_spec);

            bslma::TestAllocatorMonitor oam(&oa);

            const bsl::size_t N = bsl::strlen(DATA[ti].d_weights);
            ASSERTV(LINE, N == X.size());
            ASSERTV(LINE, (0 == N) == X.empty());
            ASSERTV(LINE, &oa == X.get_allocator().mechanism());

            ConstIter   it = X.begin();
            const char *k  = DATA[ti].d_sortedKeys;
            for (bsl::size_t i = 0; i < N; ++i, ++it) {
                const char             *e   = bsl::strchr(k, ' ');
                const bsl::size_t       len = e
                                            ? static_cast<bsl::size_t>(e - k)
                                            : bsl::strlen(k);
                const bsl::string_view  KEY(k, len);
                ASSERTV(LINE, i, X.end() != it);
                ASSERTV(LINE, i, KEY == it->first);
                ASSERTV(LINE, i, Weight(DATA[ti].d_weights[i] - '0') ==
                                                                it.weight());
                ASSERTV(LINE, i, it == X.find(KEY));
                ASSERTV(LINE, i, X.contains(KEY));
                k += len + (e ? 1 : 0);
            }
            ASSERTV(LINE, X.end() == it);
            ASSERTV(LINE, X.end() == X.find("zz"));
            ASSERTV(LINE, !X.contains("zz"));
            ASSERTV(LINE, oam.isTotalSame());
        }
      } break;
      case 3: {
        // --------------------------------------------------------------------
        // TESTING GENERATOR FUNCTIONS
        //
        // Concerns:
        // 1. `ggg` inserts the keys of a spec with their weights (0 if
        //    omitted) and values (their indices), decoding `_` and `@`.
        //
        // 2. `ggg` reports the index of a duplicate key, and `gg` returns a
        //    reference to its argument.
        //
        // Plan:
        // 1. Apply `ggg` to a table of specs and check the results with the
        //    basic accessors.  (C-1,2)
        //
        // Testing:
        //   Obj& gg(Obj *object, const char *spec);
        //   int ggg(Obj *object, const char *spec, bool verbose = true);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING GENERATOR FUNCTIONS"
                            "\n===========================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        static const struct {
            int         d_line;
            const char *d_spec;
            int         d_result;
        } DATA[] = {
            { L_, "",            -1 },
            { L_, "a",           -1 },
            { L_, "a:12",        -1 },
            { L_, "a b:3 _:7",   -1 },
            { L_, "a a",          1 },
            { L_, "a:1 b a:2",    2 },
            { L_, "_ _",          1 },
            { L_, "x@y:5",       -1 },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int LINE = DATA[ti].d_line;
            Obj       mX(&oa);
            ASSERTV(LINE, DATA[ti].d_result == ggg(&mX, DATA[ti].d_spec,
                                                   false));
        }

        Obj mX(&oa);  const Obj& X = mX;
        ASSERT(&mX == &gg(&mX, "b:3 _:7 x@y:5 a"));
        ASSERT(4 == X.size());
        ASSERT(3 == X.find("b").weight() && 0 == X.find("b")->second);
        ASSERT(7 == X.find("").weight()  && 1 == X.find("")->second);
        ASSERT(5 == X.find(bsl::string_view("x\0y", 3)).weight());
        ASSERT(2 == X.find(bsl::string_view("x\0y", 3))->second);
        ASSERT(0 == X.find("a").weight() && 3 == X.find("a")->second);
      } break;
      case 2: {
        // --------------------------------------------------------------------
        // TESTING PRIMARY MANIPULATORS
        //
        // Concerns:
        // 1. A default-constructed tree is empty and uses the default
        //    allocator; one constructed with an allocator uses it.
        //
        // 2. `insert` adds an element having the key, weight, and value, and
        //    returns an iterator to it and `true`; for a present key it has
        //    no effect and returns an iterator to the present element and
        //    `false`.
        //
        // 3. All memory comes from the object allocator; `insert` is
        //    exception neutral with the strong guarantee.
        //
        // 4. `clear` removes every element and releases all memory, and the
        //    tree is reusable; the destructor releases all memory.
        //
        // Plan:
        // 1. Construct trees with each constructor and check the allocator
        //    and emptiness.  (C-1)
        //
        // 2. Insert the keys of a table (including the empty key, null
        //    bytes, keys that are prefixes of others, and keys sharing long
        //    stems) within the exception-test macros, comparing with a model
        //    after each.  (C-2,3)
        //
        // 3. Clear and refill; let the destructor run.  (C-4)
        //
        // Testing:
        //   WeightedAdaptiveRadixTree();
        //   WeightedAdaptiveRadixTree(const allocator_type& allocator);
        //   ~WeightedAdaptiveRadixTree();
        //   pair<iterator, bool> insert(const string_view&, weight, const V&);
        //   void clear();
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING PRIMARY MANIPULATORS"
                            "\n============================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        {
            bslma::TestAllocator         da("default", veryVeryVeryVerbose);
            bslma::DefaultAllocatorGuard dag(&da);

            Obj mX;  const Obj& X = mX;
            ASSERT(X.empty());
            ASSERT(&da == X.get_allocator().mechanism());
            mX.insert("a", 1, 1);
            ASSERT(0 < da.numBlocksInUse());

            Obj mY(&oa);  const Obj& Y = mY;
            ASSERT(Y.empty());
            ASSERT(&oa == Y.get_allocator().mechanism());
            ASSERT(0 == oa.numBlocksTotal());
        }
        ASSERT(0 == oa.numBlocksInUse());

        static const struct {
            int         d_line;
            const char *d_key;
            bsl::size_t d_length;
            Weight      d_weight;
        } DATA[] = {
            { L_, "abc",               3, 5           },
            { L_, "abd",               3, 7           },
            { L_, "",                  0, 1           },
            { L_, "ab",                2, 9           },
            { L_, "a\0b",              3, 0           },
            { L_, "abcdefghijklmnop",  16, 0xFFFFFFFFU },
            { L_, "abcdefghijklmnoq",  16, 3           },
            { L_, "abcdefghijk",       11, 3           },
            { L_, "b",                 1, 2           },
            { L_, "\xFF",              1, 4           },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        for (int pass = 0; pass < 2; ++pass) {
            Obj   mX(&oa);  const Obj& X = mX;
            Model model(&sa);

            for (int round = 0; round < 2 - pass; ++round) {
                for (int ti = 0; ti < NUM_DATA; ++ti) {
                    const int              LINE = DATA[ti].d_line;
                    const bsl::string_view KEY(DATA[ti].d_key,
                                               DATA[ti].d_length);
                    const Weight           W = DATA[ti].d_weight;

                    BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                        ASSERTV(LINE, sameAs(X, model));
                        bsl::pair<Iter, bool> r = mX.insert(KEY, W, ti);
                        ASSERTV(LINE, r.second);
                        ASSERTV(LINE, KEY == r.first->first);
                        ASSERTV(LINE, W   == r.first.weight());
                        ASSERTV(LINE, ti  == r.first->second);
                    } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
                    model[bsl::string(KEY, &sa)] = WeightedValue(W, ti);
                    ASSERTV(LINE, sameAs(X, model));

                    bsl::pair<Iter, bool> r = mX.insert(KEY, W + 1, -1);
                    ASSERTV(LINE, !r.second);
                    ASSERTV(LINE, X.find(KEY) == r.first);
                    ASSERTV(LINE, W == r.first.weight());
                    ASSERTV(LINE, sameAs(X, model));
                }
                if (0 == pass) {
                    mX.clear();
                    model.clear();
                    ASSERT(X.empty());
                    ASSERT(0 == oa.numBlocksInUse());
                }
            }
        }
        ASSERT(0 == oa.numBlocksInUse());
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
        // 1. Insert, find, rank, re-weight, copy, compare, and erase a few
        //    elements.  (C-1)
        //
        // Testing:
        //   BREATHING TEST
        // --------------------------------------------------------------------

        if (verbose) printf("\nBREATHING TEST"
                            "\n==============\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        Obj mX(&oa);  const Obj& X = mX;
        ASSERT(X.empty());
        ASSERT(mX.insert("apple",   10, 1).second);
        ASSERT(mX.insert("apricot", 30, 2).second);
        ASSERT(mX.insert("banana",  20, 3).second);
        ASSERT(!mX.insert("apple",  99, 4).second);
        ASSERT(3 == X.size());
        ASSERT(10 == X.find("apple").weight());

        bsl::vector<ConstIter> top(&oa);
        X.topK(&top, "ap", 5);
        ASSERT(2 == top.size());
        ASSERT("apricot" == top[0]->first);
        ASSERT("apple"   == top[1]->first);

        mX.setWeight(X.find("apple"), 40);
        X.topK(&top, "", 1);
        ASSERT(1 == top.size() && "apple" == top[0]->first);

        Obj mY(X, &oa);
        ASSERT(X == mY);
        mY.setWeight(mY.find("banana"), 21);
        ASSERT(X != mY);

        ASSERT(1 == mX.erase("apple"));
        X.topK(&top, "", 1);
        ASSERT(1 == top.size() && "apricot" == top[0]->first);

        if (verbose) { X.print(cout); }
      } break;
      case -1: {
        // --------------------------------------------------------------------
        // PERFORMANCE TEST
        //   Compare `topK` with a brute-force search over `prefixRange`.
        //
        // Concerns:
        // 1. Report, for several tree sizes and prefix lengths, the time per
        //    top-10 query with `topK`, and with a brute-force search that
        //    collects every element having the prefix (by `prefixRange`) and
        //    selects the 10 heaviest with `bsl::partial_sort`.
        //
        // Plan:
        // 1. For each size (up to the optionally specified second argument,
        //    1,000,000 by default), build a tree of random words with
        //    Zipf-like weights and time 2000 queries for prefixes of present
        //    words of each length from 0 to 4.  (C-1)
        //
        // Testing:
        //   PERFORMANCE TEST
        // --------------------------------------------------------------------

        if (verbose) printf("\nPERFORMANCE TEST"
                            "\n================\n");

        bslma::NewDeleteAllocator    nda;
        bslma::DefaultAllocatorGuard dag(&nda);

        const int MAX = argc > 2 ? atoi(argv[2]) : 1000000;

        for (int n = 10000; n <= MAX; n *= 10) {
            benchmark(n);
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
