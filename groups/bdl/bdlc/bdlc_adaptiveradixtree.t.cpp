// bdlc_adaptiveradixtree.t.cpp                                       -*-C++-*-

#include <bdlc_adaptiveradixtree.h>

#include <bdlc_adaptiveradixtree_imp.h>
#include <bdlc_artkeyutil.h>

#include <bslalg_hasstliterators.h>

#include <bslim_testutil.h>

#include <bslma_default.h>
#include <bslma_defaultallocatorguard.h>
#include <bslma_destructorguard.h>
#include <bslma_newdeleteallocator.h>
#include <bslma_testallocator.h>
#include <bslma_testallocatormonitor.h>
#include <bslma_usesbslmaallocator.h>

#include <bslmf_movableref.h>

#include <bsls_asserttest.h>
#include <bsls_objectbuffer.h>
#include <bsls_systemtime.h>
#include <bsls_timeinterval.h>
#include <bsls_types.h>

#include <bsltf_alloctesttype.h>
#include <bsltf_moveonlyalloctesttype.h>
#include <bsltf_nondefaultconstructibletesttype.h>
#include <bsltf_templatetestfacility.h>
#include <bsltf_wellbehavedmoveonlyalloctesttype.h>

#include <bsl_cstdio.h>
#include <bsl_cstdlib.h>
#include <bsl_cstring.h>
#include <bsl_iostream.h>
#include <bsl_map.h>
#include <bsl_sstream.h>
#include <bsl_stdexcept.h>
#include <bsl_string.h>
#include <bsl_string_view.h>
#include <bsl_unordered_map.h>
#include <bsl_unordered_set.h>
#include <bsl_utility.h>
#include <bsl_vector.h>

using namespace BloombergLP;
using namespace bsl;

// ============================================================================
//                             TEST PLAN
// ----------------------------------------------------------------------------
//                              Overview
//                              --------
// The component under test defines an ordered map keyed by byte strings,
// implemented as an adaptive radix tree on top of the private component
// `bdlc_adaptiveradixtree_imp` (which has its own test driver covering node
// layout, growth, and shrinkage in isolation).  The general concerns are
// correctness of the ordered-map semantics for arbitrary byte-string keys
// (empty keys, embedded null bytes, keys that are prefixes of other keys,
// keys sharing long compressed paths), allocator use, and exception safety.
// Correctness is checked chiefly by *differential testing* against
// `bsl::map<bsl::string, VALUE>`, whose key order (that of
// `bsl::string::compare`) is the order this component documents.
//
// Primary Manipulators:
//  - `insert(const string_view&, const VALUE&)`
//  - `clear`
//
// Basic Accessors:
//  - `begin`, `end` (and iteration)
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
// [ 2] AdaptiveRadixTree();
// [ 2] AdaptiveRadixTree(const allocator_type& allocator);
// [ 7] AdaptiveRadixTree(const AdaptiveRadixTree&, const alloc_type&);
// [11] AdaptiveRadixTree(MovableRef<AdaptiveRadixTree> original);
// [11] AdaptiveRadixTree(MovableRef<AdaptiveRadixTree>, const alloc&);
// [ 2] ~AdaptiveRadixTree();
//
// MANIPULATORS
// [ 9] AdaptiveRadixTree& operator=(const AdaptiveRadixTree& rhs);
// [12] AdaptiveRadixTree& operator=(MovableRef<AdaptiveRadixTree> rhs);
// [14] VALUE& operator[](const string_view& key);
// [14] VALUE& at(const string_view& key);
// [17] iterator begin();
// [17] iterator end();
// [17] reverse_iterator rbegin();
// [17] reverse_iterator rend();
// [ 2] void clear();
// [13] size_type erase(const string_view& key);
// [13] iterator erase(const_iterator position);
// [13] iterator erase(iterator position);
// [13] iterator erase(const_iterator first, const_iterator last);
// [13] size_type erasePrefix(const string_view& prefix);
// [ 4] iterator find(const string_view& key);
// [ 2] pair<iterator, bool> insert(const string_view&, const VALUE&);
// [14] pair<iterator, bool> insert(const string_view&, MovableRef<V>);
// [14] void insert(INPUT_ITERATOR first, INPUT_ITERATOR last);
// [14] insert_or_assign(const string_view& key, const VALUE& value);
// [15] iterator lower_bound(const string_view& key);
// [16] pair<iterator, iterator> prefixRange(const string_view& prefix);
// [15] iterator upper_bound(const string_view& key);
// [15] pair<iterator, iterator> equal_range(const string_view& key);
// [ 8] void swap(AdaptiveRadixTree& other);
//
// ACCESSORS
// [14] const VALUE& at(const string_view& key) const;
// [ 4] const_iterator begin() const;
// [17] const_iterator cbegin() const;
// [ 4] const_iterator end() const;
// [17] const_iterator cend() const;
// [17] const_reverse_iterator rbegin() const;
// [17] const_reverse_iterator crbegin() const;
// [17] const_reverse_iterator rend() const;
// [17] const_reverse_iterator crend() const;
// [ 4] bool contains(const string_view& key) const;
// [ 4] size_type count(const string_view& key) const;
// [ 4] bool empty() const;
// [15] pair<const_iterator, const_iterator> equal_range(key) const;
// [ 4] const_iterator find(const string_view& key) const;
// [15] const_iterator lower_bound(const string_view& key) const;
// [16] pair<const_iterator, const_iterator> prefixRange(prefix) const;
// [ 4] size_type size() const;
// [15] const_iterator upper_bound(const string_view& key) const;
// [ 4] allocator_type get_allocator() const;
// [ 5] ostream& print(ostream& s, int level = 0, int sPL = 4) const;
//
// FREE OPERATORS
// [ 6] bool operator==(const Obj& lhs, const Obj& rhs);
// [ 6] bool operator!=(const Obj& lhs, const Obj& rhs);
// [ 5] ostream& operator<<(ostream&, const AdaptiveRadixTree&);
// [17] bool operator==(const iterator&, const const_iterator&);
// [17] bool operator!=(const iterator&, const const_iterator&);
//
// FREE FUNCTIONS
// [ 8] void swap(AdaptiveRadixTree&, AdaptiveRadixTree&);
//
// AdaptiveRadixTree_Iterator
// [17] AdaptiveRadixTree_Iterator();
// [17] AdaptiveRadixTree_Iterator(const NcIterator& original);
// [17] AdaptiveRadixTree_Iterator& operator=(const NcIterator& rhs);
// [17] AdaptiveRadixTree_Iterator& operator++();
// [17] AdaptiveRadixTree_Iterator& operator--();
// [17] AdaptiveRadixTree_Iterator operator++(int);
// [17] AdaptiveRadixTree_Iterator operator--(int);
// [17] reference operator*() const;
// [17] pointer operator->() const;
// [17] Node *node() const;
//
// AdaptiveRadixTree_Leaf, AdaptiveRadixTree_LeafProctor (component-private)
// [20] Leaf *allocate(const string_view& key, const allocator_type& a);
// [20] size_t alignment();
// [20] size_t allocationSize(size_t keyLength);
// [20] void destroy(Node *leaf, const allocator_type& allocator);
// [20] string_view key(const Node *leaf);
// [20] char *keyData(AdaptiveRadixTree_Leaf *leaf);
// [20] AdaptiveRadixTree_LeafProctor(Leaf *leaf, const allocator<>& a);
// [20] ~AdaptiveRadixTree_LeafProctor();
// [20] void release();
//
// TEST APPARATUS
// [ 3] Obj& gg(Obj *object, const char *spec);
// [ 3] int ggg(Obj *object, const char *spec, bool verbose);
// ----------------------------------------------------------------------------
// [ 1] BREATHING TEST
// [10] BDEX STREAMING
// [18] CONCERN: node growth and shrinkage at every boundary
// [19] CONCERN: differential testing against `bsl::map`
// [20] CONCERN: exception safety of manipulators
// [21] CONCERN: traits and allocator propagation to elements
// [22] CONCERN: precondition violations are detected
// [23] CONCERN: element types
// [24] USAGE EXAMPLE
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
//                     GLOBAL VARIABLES FOR TESTING
// ----------------------------------------------------------------------------

bool verbose;
bool veryVerbose;
bool veryVeryVerbose;
bool veryVeryVeryVerbose;

// ============================================================================
//                  GLOBAL TYPEDEFS/CONSTANTS FOR TESTING
// ----------------------------------------------------------------------------

typedef bdlc::AdaptiveRadixTree<int>         Obj;
typedef bdlc::AdaptiveRadixTree<bsl::string> SObj;
typedef bsl::map<bsl::string, int>           Model;
typedef bdlc::AdaptiveRadixTree_ImpNode      ImpNode;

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
/// using only the primary manipulator `insert`, and return a reference to
/// `object`.  The `spec` is a sequence of keys separated by single spaces;
/// within a key, `_` alone denotes the empty key and `@` denotes a null
/// byte.  The value of the `i`th key of `spec` is `i`.  Return the index of
/// the first invalid key (one already present), or -1 on success, via
/// `ggg`.
int ggg(Obj *object, const char *spec, bool verboseFlag = true)
{
    char        buffer[256];
    int         index = 0;
    const char *p     = spec;

    while (*p) {
        bsl::size_t n = 0;
        while (*p && ' ' != *p) {
            buffer[n++] = '@' == *p ? '\0' : *p;
            ++p;
        }
        if (1 == n && '_' == buffer[0]) {
            n = 0;
        }
        if (!object->insert(bsl::string_view(buffer, n), index).second) {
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

/// Return `true` if the specified `object` holds exactly the elements of
/// the specified `model`, in the same order, and `false` otherwise.  Also
/// verify reverse iteration and `find` of each key.
template <class VALUE>
bool sameAs(const bdlc::AdaptiveRadixTree<VALUE>&    object,
            const bsl::map<bsl::string, VALUE>&      model)
{
    if (object.size() != model.size()) {
        return false;                                                 // RETURN
    }
    typename bdlc::AdaptiveRadixTree<VALUE>::const_iterator it =
                                                               object.begin();
    typename bsl::map<bsl::string, VALUE>::const_iterator   mt = model.begin();
    for (; mt != model.end(); ++it, ++mt) {
        if (it == object.end()
         || it->first != bsl::string_view(mt->first)
         || !(it->second == mt->second)) {
            return false;                                             // RETURN
        }
        if (object.find(mt->first) != it) {
            return false;                                             // RETURN
        }
    }
    if (it != object.end()) {
        return false;                                                 // RETURN
    }

    typename bdlc::AdaptiveRadixTree<VALUE>::const_reverse_iterator rit =
                                                              object.rbegin();
    typename bsl::map<bsl::string, VALUE>::const_reverse_iterator   rmt =
                                                               model.rbegin();
    for (; rmt != model.rend(); ++rit, ++rmt) {
        if (rit == object.rend() || rit->first != bsl::string_view(
                                                               rmt->first)) {
            return false;                                             // RETURN
        }
    }
    return rit == object.rend();
}

/// Return the type (an `ImpNode::Type` value) of the parent of the leaf
/// holding the specified `key` in the specified `object`, or -1 if `key` is
/// not in `object` or its leaf is the root.  This function inspects the
/// implementation and is used to verify node growth and shrinkage.
int stemNodeType(const Obj& object, const bsl::string_view& key)
{
    Obj::const_iterator it = object.find(key);
    if (object.end() == it || !it.node()->d_parent_p) {
        return -1;                                                    // RETURN
    }
    return it.node()->d_parent_p->d_type;
}

/// Return the type of an inner node that has grown, by insertion, to the
/// specified `numChildren` children, and has a terminal leaf if the
/// specified `withTerminal` is `true`, or -1 if there is no such node
/// (because a single entry is stored as a leaf).
int expectedGrowType(int numChildren, bool withTerminal)
{
    if (numChildren + withTerminal < 2) {
        return -1;                                                    // RETURN
    }
    return numChildren <=  4 ? ImpNode::e_NODE4
         : numChildren <= 16 ? ImpNode::e_NODE16
         : numChildren <= 48 ? ImpNode::e_NODE48
         :                     ImpNode::e_NODE256;
}

/// Return the type of an inner node that has shrunk, by erasure from a
/// `Node256`, to the specified `numChildren` children, and has a terminal
/// leaf if the specified `withTerminal` is `true`, or -1 if there is no
/// such node.
int expectedShrinkType(int numChildren, bool withTerminal)
{
    if (numChildren + withTerminal < 2) {
        return -1;                                                    // RETURN
    }
    return numChildren > 37 ? ImpNode::e_NODE256
         : numChildren > 12 ? ImpNode::e_NODE48
         : numChildren >  3 ? ImpNode::e_NODE16
         :                    ImpNode::e_NODE4;
}

/// Generate into the specified `result` a pseudo-random key using the
/// specified random `state`.  Keys are drawn from a small alphabet that
/// includes a null byte and the byte 0xFF, have lengths from 0 to 12, and
/// sometimes start with a common 20-byte stem (exercising prefixes longer
/// than the 8 bytes stored in a node).
void randomKey(bsl::string *result, unsigned int *state)
{
    static const char k_ALPHABET[] = { 'a', 'b', 'c', '\0', '\xFF' };
    static const char k_STEM[]     = "0123456789abcdefghij";

    result->clear();
    unsigned int r = nextRandom(state);
    if (0 == r % 3) {
        result->append(k_STEM, 20 - (r / 3) % 3);  // stems of 18..20 bytes
    }
    const unsigned int length = nextRandom(state) % 13;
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

/// Load into the specified `result` a key of the specified `kind` ("int":
/// a random 64-bit integer encoded with `bdlc::ArtKeyUtil`; "string": 26
/// random lowercase letters; "url": a 34-byte common prefix followed by a
/// random decimal number and a common suffix) using the specified random
/// `state`.
void benchmarkKey(bsl::string         *result,
                  const char          *kind,
                  bsls::Types::Uint64 *state)
{
    bsls::Types::Uint64 r = nextRandom64(state);
    result->clear();
    if ('i' == kind[0]) {
        char buffer[8];
        bdlc::ArtKeyUtil::encodeUint64(buffer, r);
        result->assign(buffer, 8);
    }
    else if ('s' == kind[0]) {
        for (int i = 0; i < 26; ++i) {
            result->push_back(static_cast<char>('a' + r % 26));
            r = 0 == i % 12 ? nextRandom64(state) : r / 26;
        }
    }
    else {
        char buffer[32];
        snprintf(buffer, sizeof buffer, "%llu", r % 100000000000ULL);
        result->assign("https://www.example.com/catalog/id/");
        result->append(buffer);
        result->append("/details");
    }
}

/// Return the number of seconds elapsed since the specified `start`.
double elapsed(const bsls::TimeInterval& start)
{
    return (bsls::SystemTime::nowMonotonicClock() - start)
                                                     .totalSecondsAsDouble();
}

/// Time, for the specified `CONTAINER` (a map from `bsl::string` or
/// `bsl::string_view` to `int`) holding the specified `keys`, single
/// insertions, lookups of the keys (in the specified `probes` order) and of
/// the specified `misses`, iteration, and erasure; print the nanoseconds per
/// operation and the bytes allocated per element, preceded by the specified
/// `name`.
template <class CONTAINER>
void benchmarkContainer(const char                      *name,
                        const bsl::vector<bsl::string>&  keys,
                        const bsl::vector<bsl::string>&  probes,
                        const bsl::vector<bsl::string>&  misses)
{
    const double n     = static_cast<double>(keys.size());
    const int    REPS  = keys.size() <= 100 ? 2000
                       : keys.size() <= 10000 ? 20 : 1;
    double       tInsert = 0, tHit = 0, tMiss = 0, tIter = 0, tErase = 0;
    long long    check = 0;

    for (int rep = 0; rep < REPS; ++rep) {
        CONTAINER c;

        bsls::TimeInterval t = bsls::SystemTime::nowMonotonicClock();
        for (bsl::size_t i = 0; i < keys.size(); ++i) {
            c[keys[i]] = static_cast<int>(i);
        }
        tInsert += elapsed(t);

        t = bsls::SystemTime::nowMonotonicClock();
        for (bsl::size_t i = 0; i < probes.size(); ++i) {
            check += c.find(probes[i])->second;
        }
        tHit += elapsed(t);

        t = bsls::SystemTime::nowMonotonicClock();
        for (bsl::size_t i = 0; i < misses.size(); ++i) {
            check += c.end() == c.find(misses[i]);
        }
        tMiss += elapsed(t);

        t = bsls::SystemTime::nowMonotonicClock();
        for (typename CONTAINER::const_iterator it = c.begin();
             it != c.end();
             ++it) {
            check += it->second;
        }
        tIter += elapsed(t);

        t = bsls::SystemTime::nowMonotonicClock();
        for (bsl::size_t i = 0; i < probes.size(); ++i) {
            check += c.erase(probes[i]);
        }
        tErase += elapsed(t);
    }

    // Memory, measured separately with a counting allocator.

    bslma::TestAllocator         ta("bench");
    bsls::Types::Int64           bytes = 0;
    {
        bslma::DefaultAllocatorGuard dag(&ta);
        CONTAINER                    c;
        for (bsl::size_t i = 0; i < keys.size(); ++i) {
            c[keys[i]] = static_cast<int>(i);
        }
        bytes = ta.numBytesInUse();
    }

    const double k = 1e9 / (n * REPS);
    printf("  %-14s %7.1f %7.1f %7.1f %7.1f %7.1f %7.1f   (%lld)\n",
           name,
           tInsert * k,
           tHit * k,
           tMiss * k,
           tIter * k,
           tErase * k,
           static_cast<double>(bytes) / n,
           check % 10);
}

/// Run the benchmark for keys of the specified `kind` (see `benchmarkKey`)
/// and the specified number `n` of keys.
void benchmark(const char *kind, int n)
{
    bsls::Types::Uint64      state = 12345;
    bsl::vector<bsl::string> keys;
    bsl::vector<bsl::string> misses;
    bsl::string              key;

    bsl::unordered_set<bsl::string> seen;
    while (static_cast<int>(keys.size()) < n) {
        benchmarkKey(&key, kind, &state);
        if (seen.insert(key).second) {
            keys.push_back(key);
        }
    }
    while (static_cast<int>(misses.size()) < n) {
        benchmarkKey(&key, kind, &state);
        if (!seen.count(key)) {
            misses.push_back(key);
        }
    }
    bsl::vector<bsl::string> probes(keys);
    for (bsl::size_t i = probes.size(); i > 1; --i) {
        bsl::swap(probes[i - 1], probes[nextRandom64(&state) % i]);
    }

    printf("%s keys, n = %d\n"
           "  container       insert     hit    miss    iter   erase"
           "   bytes\n", kind, n);
    benchmarkContainer<bdlc::AdaptiveRadixTree<int> >("ART",
                                                      keys,
                                                      probes,
                                                      misses);
    benchmarkContainer<bsl::map<bsl::string, int> >("bsl::map",
                                                    keys,
                                                    probes,
                                                    misses);
    benchmarkContainer<bsl::unordered_map<bsl::string, int> >(
                                                            "unordered_map",
                                                            keys,
                                                            probes,
                                                            misses);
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
    typedef bdlc::AdaptiveRadixTree<TYPE> TObj;
    typedef bsltf::TemplateTestFacility   TTF;
    typedef bslmf::MovableRefUtil         MoveUtil;

    enum { k_NUM_KEYS = 40 };

    // CLASS METHODS

    /// Load into the specified `result` the key having the specified
    /// `index`: keys share prefixes, and one is empty.
    static void key(bsl::string *result, int index)
    {
        result->assign(static_cast<bsl::size_t>(index % 7), 'k');
        result->push_back(static_cast<char>('a' + index / 7));
    }

    /// Test insertion (by copy, by move, and `insert_or_assign`), lookup,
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
                ASSERTV(i, mX.insert(k, buffer.object()).second);
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            ASSERTV(i, !mX.insert(k, buffer.object()).second);
            ASSERTV(i, static_cast<bsl::size_t>(i + 1) == X.size());
        }
        for (int i = 0; i < k_NUM_KEYS; ++i) {
            key(&k, i);
            typename TObj::const_iterator it = X.find(k);
            ASSERTV(i, X.end() != it);
            ASSERTV(i, i == TTF::getIdentifier(it->second));
        }

        // Replace the value of every other key.

        for (int i = 0; i < k_NUM_KEYS; i += 2) {
            bsls::ObjectBuffer<TYPE> buffer;
            TTF::emplace(buffer.address(), 50 + i, &sa);
            bslma::DestructorGuard<TYPE> guard(buffer.address());

            key(&k, i);
            ASSERTV(i, !mX.insert_or_assign(k, buffer.object()).second);
            ASSERTV(i, 50 + i == TTF::getIdentifier(X.at(k)));
        }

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
            ASSERTV(i, mX.insert(k, MoveUtil::move(buffer.object())).second);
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

        // Move construction with a different allocator moves each element.

        TObj        mZ(MoveUtil::move(mY), &oa2);
        const TObj& Z = mZ;
        ASSERT(static_cast<bsl::size_t>(k_NUM_KEYS) == Z.size());
        for (int i = 0; i < k_NUM_KEYS; ++i) {
            key(&k, i);
            ASSERTV(i, i == TTF::getIdentifier(Z.find(k)->second));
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

///Example 1: An Index of Words
/// - - - - - - - - - - - - - -
// Suppose we want to count occurrences of words, and later find all words
// starting with a given prefix, in alphabetical order.
//
// First, we create a tree mapping words to counts:
// ```
    bslma::TestAllocator oa("object", veryVeryVeryVerbose);

    bdlc::AdaptiveRadixTree<int> counts(&oa);
// ```
// Then, we count the words of a text:
// ```
    const char *text[] = { "the", "theme", "then", "there", "the", "art",
                           "artful", "tree", "the", "then" };
    const int   numWords = static_cast<int>(sizeof text / sizeof *text);

    for (int i = 0; i < numWords; ++i) {
        ++counts[text[i]];
    }

    ASSERT(7 == counts.size());
    ASSERT(3 == counts["the"]);
    ASSERT(2 == counts["then"]);
// ```
// Next, we visit the words beginning with "the", which are presented in
// lexicographic order (note that "the" itself comes first):
// ```
    typedef bdlc::AdaptiveRadixTree<int>::const_iterator ConstIterator;

    bsl::pair<ConstIterator, ConstIterator> range = counts.prefixRange("the");

    const char *expected[] = { "the", "theme", "then", "there" };
    int         n          = 0;
    for (ConstIterator it = range.first; it != range.second; ++it, ++n) {
        ASSERT(expected[n] == it->first);
    }
    ASSERT(4 == n);
// ```
// Then, we find the first word not less than "b":
// ```
    ConstIterator it = counts.lower_bound("b");
    ASSERT("the" == it->first);
// ```
// Finally, we remove all the words starting with "art":
// ```
    ASSERT(2 == counts.erasePrefix("art"));
    ASSERT(5 == counts.size());
    ASSERT(counts.end() == counts.find("artful"));
// ```
      } break;
      case 23: {
        // --------------------------------------------------------------------
        // TESTING ELEMENT TYPES
        //
        // Concerns:
        // 1. Insertion, lookup, assignment of values, copy construction,
        //    equality, and erasure work for elements of many types
        //    (allocating or not, bitwise-movable or not, non-default
        //    constructible), with the strong guarantee for insertion.
        //
        // 2. Insertion by move, move construction, `swap`, and erasure work
        //    for move-only element types.
        //
        // 3. Elements are constructed with the object allocator.
        //
        // Plan:
        // 1. Run `testCopyable` for the copyable `bsltf` types, using the
        //    exception-test macros around insertions and copies.  (C-1, 3)
        //
        // 2. Run `testMovable` for the copyable and move-only `bsltf` types.
        //    (C-2, 3)
        //
        // Testing:
        //   CONCERN: element types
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
      case 22: {
        // --------------------------------------------------------------------
        // TESTING PRECONDITION VIOLATIONS
        //
        // Concerns:
        // 1. Each checkable precondition is checked in safe mode.
        //
        // Plan:
        // 1. Using `bsls::AssertTestHandlerGuard`, verify that violating each
        //    precondition fails (and that valid uses pass).  (C-1)
        //
        // Testing:
        //   CONCERN: precondition violations are detected
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING PRECONDITION VIOLATIONS"
                            "\n===============================\n");

        bsls::AssertTestHandlerGuard hG;

        bslma::TestAllocator oa1("object1", veryVeryVeryVerbose);
        bslma::TestAllocator oa2("object2", veryVeryVeryVerbose);

        Obj mX(&oa1);  const Obj& X = mX;
        Obj mY(&oa1);
        Obj mZ(&oa2);

        gg(&mX, "a b");

        Obj::iterator it = mX.end();
        Obj::iterator singular;

        if (verbose) printf("\t`operator++`, `operator*`, `operator->`\n");
        {
            ASSERT_SAFE_FAIL(++it);
            ASSERT_SAFE_FAIL(*it);
            ASSERT_SAFE_FAIL(it->second);
            ASSERT_SAFE_PASS(--it);
            ASSERT_SAFE_PASS(*it);
        }

        if (verbose) printf("\t`operator--`\n");
        {
            Obj::iterator b = mX.begin();
            ASSERT_SAFE_FAIL(--b);
            ASSERT_SAFE_FAIL(--singular);
            Obj mE(&oa1);

            Obj::iterator e = mE.end();
            ASSERT_SAFE_FAIL(--e);
        }

        if (verbose) printf("\t`erase`\n");
        {
            ASSERT_SAFE_FAIL(mX.erase(X.end()));
            ASSERT_SAFE_FAIL(mX.erase(mY.end()));
            Obj mW(&oa1);
            gg(&mW, "c");
            ASSERT_SAFE_FAIL(mX.erase(mW.cbegin()));
            ASSERT_SAFE_PASS(mX.erase(X.begin()));
        }

        if (verbose) printf("\t`swap`\n");
        {
            ASSERT_SAFE_FAIL(mX.swap(mZ));
            ASSERT_SAFE_PASS(mX.swap(mY));
        }
      } break;
      case 21: {
        // --------------------------------------------------------------------
        // TESTING TRAITS AND ALLOCATOR PROPAGATION
        //
        // Concerns:
        // 1. The class has the `bslma::UsesBslmaAllocator` and
        //    `bslalg::HasStlIterators` traits.
        //
        // 2. Allocator-aware elements are constructed with the object
        //    allocator, by every inserting manipulator and by copy and move
        //    construction.
        //
        // Plan:
        // 1. Check the traits with `BSLMF_ASSERT`-like `ASSERT`s.  (C-1)
        //
        // 2. Use `bsltf::AllocTestType` and `bsl::string` values; verify the
        //    allocator of each element.  (C-2)
        //
        // Testing:
        //   CONCERN: traits and allocator propagation to elements
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING TRAITS AND ALLOCATOR PROPAGATION"
                            "\n========================================\n");

        ASSERT(bslma::UsesBslmaAllocator<Obj>::value);
        ASSERT(bslma::UsesBslmaAllocator<SObj>::value);
        ASSERT(bslalg::HasStlIterators<Obj>::value);

        typedef bdlc::AdaptiveRadixTree<bsltf::AllocTestType> AObj;

        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator oa2("object2", veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        {
            AObj mX(&oa);  const AObj& X = mX;

            bsltf::AllocTestType v(5, &sa);
            mX.insert("a", v);
            mX.insert("b", bslmf::MovableRefUtil::move(v));
            mX["c"];
            mX.insert_or_assign("d", bsltf::AllocTestType(7, &sa));

            for (AObj::const_iterator it = X.begin(); it != X.end(); ++it) {
                ASSERTV(it->first, &oa == it->second.allocator());
            }
            ASSERT(5 == X.at("a").data());
            ASSERT(7 == X.at("d").data());

            AObj mY(X, &oa2);  const AObj& Y = mY;
            for (AObj::const_iterator it = Y.begin(); it != Y.end(); ++it) {
                ASSERTV(it->first, &oa2 == it->second.allocator());
            }
            ASSERT(X == Y);

            AObj mZ(bslmf::MovableRefUtil::move(mY), &oa);

            const AObj& Z = mZ;
            for (AObj::const_iterator it = Z.begin(); it != Z.end(); ++it) {
                ASSERTV(it->first, &oa == it->second.allocator());
            }
            ASSERT(X == Z);
        }
        ASSERT(0 == oa.numBlocksInUse());
        ASSERT(0 == oa2.numBlocksInUse());

        {
            SObj mX(&oa);  const SObj& X = mX;
            mX.insert("k", bsl::string("a string long enough to allocate",
                                       &sa));
            ASSERT(&oa == X.begin()->second.get_allocator().mechanism());
        }
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 20: {
        // --------------------------------------------------------------------
        // TESTING EXCEPTION SAFETY
        //
        // Concerns:
        // 1. `insert`, `operator[]`, and `insert_or_assign` provide the
        //    strong guarantee: if an allocation fails, the tree is unchanged
        //    and no memory is leaked; this holds for every kind of structural
        //    change (new root, leaf split, prefix split, terminal leaf, child
        //    addition, node growth).
        //
        // 2. Copy construction and copy assignment leak no memory and (for
        //    assignment) leave the target unchanged when an exception is
        //    thrown.
        //
        // 3. `erase` does not throw, even when shrinking a node would need to
        //    allocate.
        //
        // Plan:
        // 1. For a table of starting specs and keys to insert (chosen to
        //    produce each structural change), perform the insertion within
        //    `BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN/END`, and in the
        //    exception path verify the tree still equals its original value
        //    and no memory is leaked.  (C-1)
        //
        // 2. Copy-construct and copy-assign within the exception-test
        //    macros, checking value and memory.  (C-2)
        //
        // 3. Erase from a `Node256` down to the shrink threshold within the
        //    exception-test macros; verify that no exception escapes.  (C-3)
        //
        // Testing:
        //   CONCERN: exception safety of manipulators
        //   Leaf *allocate(const string_view& key, const allocator_type& a);
        //   size_t alignment();
        //   size_t allocationSize(size_t keyLength);
        //   void destroy(Node *leaf, const allocator_type& allocator);
        //   string_view key(const Node *leaf);
        //   char *keyData(AdaptiveRadixTree_Leaf *leaf);
        //   AdaptiveRadixTree_LeafProctor(Leaf *leaf, const allocator<>& a);
        //   ~AdaptiveRadixTree_LeafProctor();
        //   void release();
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING EXCEPTION SAFETY"
                            "\n========================\n");

        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        static const struct {
            int         d_line;
            const char *d_spec;    // initial tree
            const char *d_key;     // key to insert
        } DATA[] = {
            // new root
            { L_, "",                         "a"               },

            // split of a leaf, terminal leaf, split of a leaf
            { L_, "abc",                      "abd"             },
            { L_, "abc",                      "ab"              },
            { L_, "abc",                      "abcd"            },

            // split of a prefix beyond the 8 stored bytes
            { L_, "abcdefghijklmnop1 abcdefghijklmnop2",
                                              "abcdefghijklmnX" },

            // split of a prefix, terminal leaf, child added
            { L_, "abcx1 abcx2",              "abd"             },
            { L_, "abcx1 abcx2",              "abcx"            },
            { L_, "a1 a2 a3",                 "a4"              },

            // growth from `Node4` to `Node16` and from `Node16` to `Node48`
            { L_, "a1 a2 a3 a4",              "a5"              },
            { L_, "a1 a2 a3 a4 a5 a6 a7 a8 a9 aA aB aC aD aE aF aG",
                                              "aH"              },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int   LINE = DATA[ti].d_line;
            const char *SPEC = DATA[ti].d_spec;
            const char *KEY  = DATA[ti].d_key;

            if (veryVerbose) { T_ P_(LINE) P_(SPEC) P(KEY) }

            for (int method = 0; method < 3; ++method) {
                Obj mX(&oa);  const Obj& X = mX;
                gg(&mX, SPEC);

                Obj mW(&sa);  const Obj& W = mW;  // control
                gg(&mW, SPEC);

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    ASSERTV(LINE, W == X);

                    switch (method) {
                      case 0: {
                        ASSERTV(LINE, mX.insert(KEY, 99).second);
                      } break;
                      case 1: {
                        mX[KEY] = 99;
                      } break;
                      default: {
                        ASSERTV(LINE, mX.insert_or_assign(KEY, 99).second);
                      } break;
                    }
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                mW.insert(KEY, 99);
                ASSERTV(LINE, method, W == X);
            }
            ASSERTV(LINE, 0 == oa.numBlocksInUse());
        }

        if (verbose) printf("\tNode256 growth under exceptions\n");
        {
            Obj mX(&oa);  const Obj& X = mX;
            Obj mW(&sa);  const Obj& W = mW;
            for (int b = 0; b < 48; ++b) {
                const char key[2] = { 'p', static_cast<char>(b) };
                mX.insert(bsl::string_view(key, 2), b);
                mW.insert(bsl::string_view(key, 2), b);
            }
            const char key[2] = { 'p', static_cast<char>(200) };
            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                ASSERT(W == X);
                mX.insert(bsl::string_view(key, 2), 200);
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            mW.insert(bsl::string_view(key, 2), 200);
            ASSERT(W == X);
            ASSERT(ImpNode::e_NODE256 ==
                                 stemNodeType(X, bsl::string_view(key, 2)));
        }
        ASSERT(0 == oa.numBlocksInUse());

        if (verbose) printf("\tcopy construction and assignment\n");
        {
            Obj mW(&sa);  const Obj& W = mW;
            gg(&mW, "_ a ab abc abd b@ b@@ zzzzzzzzzzzzzzzzzzzz1 "
                    "zzzzzzzzzzzzzzzzzzzz2");

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                Obj mX(W, &oa);  const Obj& X = mX;
                ASSERT(W == X);
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            ASSERT(0 == oa.numBlocksInUse());

            Obj mX(&oa);  const Obj& X = mX;
            gg(&mX, "q r s");
            Obj mXX(&sa);  const Obj& XX = mXX;
            gg(&mXX, "q r s");

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                ASSERT(XX == X);
                mX = W;
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            ASSERT(W == X);
        }
        ASSERT(0 == oa.numBlocksInUse());

        if (verbose) printf("\terase does not throw\n");
        {
            Obj mX(&oa);  const Obj& X = mX;
            for (int b = 0; b < 256; ++b) {
                const char key[2] = { 'p', static_cast<char>(b) };
                mX.insert(bsl::string_view(key, 2), b);
            }
            for (int b = 255; b >= 0; --b) {
                const char key[2] = { 'p', static_cast<char>(b) };
                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    // An exception escaping `erase` would be reported by the
                    // macro as an unexpected retry with a changed tree; we
                    // verify the size instead.

                    ASSERTV(b, 1 == mX.erase(bsl::string_view(key, 2)));
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
                ASSERTV(b, static_cast<bsl::size_t>(b) == X.size());
            }
        }
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 19: {
        // --------------------------------------------------------------------
        // DIFFERENTIAL TESTING AGAINST A MAP
        //
        // Concerns:
        // 1. For any sequence of insertions and erasures of byte-string keys
        //    -- including the empty key, keys with embedded null bytes and
        //    0xFF bytes, keys that are prefixes of other keys, and keys
        //    sharing compressed paths longer than the 8 stored prefix bytes
        //    -- the tree holds the same elements, in the same order, as a
        //    `bsl::map<bsl::string, int>` subjected to the same operations.
        //
        // 2. `find`, `lower_bound`, `upper_bound`, and `prefixRange` agree
        //    with the model for present and absent keys.
        //
        // 3. All memory is returned when the tree is emptied.
        //
        // Plan:
        // 1. Run several pseudo-random sequences of operations (`insert`,
        //    `operator[]`, `erase` by key and by iterator, `erasePrefix`,
        //    `clear`), applying each to the tree and the model, and compare
        //    after every operation; compare the query results against those
        //    of the model for random probe keys.  (C-1..3)
        //
        // Testing:
        //   CONCERN: differential testing against `bsl::map`
        // --------------------------------------------------------------------

        if (verbose) printf("\nDIFFERENTIAL TESTING AGAINST A MAP"
                            "\n==================================\n");

        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        const int NUM_SEEDS = 12;
        const int NUM_OPS   = 3000;

        for (unsigned int seed = 1; seed <= NUM_SEEDS; ++seed) {
            unsigned int state = seed;

            Obj   mX(&oa);  const Obj& X = mX;
            Model model(&sa);

            bsl::string key(&sa);
            bsl::string probe(&sa);

            for (int op = 0; op < NUM_OPS; ++op) {
                randomKey(&key, &state);
                const unsigned int action = nextRandom(&state) % 100;

                if (action < 45) {
                    const int value = static_cast<int>(nextRandom(&state));

                    bool r1 = mX.insert(key, value).second;
                    bool r2 = model.emplace(key, value).second;
                    ASSERTV(seed, op, r1 == r2);
                }
                else if (action < 55) {
                    mX[key] += 3;
                    model[key] += 3;
                }
                else if (action < 80) {
                    bsl::size_t r1 = mX.erase(key);
                    bsl::size_t r2 = model.erase(key);
                    ASSERTV(seed, op, r1 == r2);
                }
                else if (action < 90) {
                    Obj::iterator it = mX.lower_bound(key);
                    if (it != mX.end()) {
                        model.erase(bsl::string(it->first, &sa));
                        Obj::iterator next = it;
                        ++next;
                        ASSERTV(seed, op, next == mX.erase(it));
                    }
                }
                else if (action < 92) {
                    key.resize(key.size() / 2);
                    bsl::size_t n = 0;
                    for (Model::iterator mt = model.begin();
                         mt != model.end();) {
                        if (0 == mt->first.compare(0, key.size(), key)) {
                            mt = model.erase(mt);
                            ++n;
                        }
                        else {
                            ++mt;
                        }
                    }
                    ASSERTV(seed, op, n == mX.erasePrefix(key));
                }
                else if (action < 93) {
                    mX.clear();
                    model.clear();
                }
                else {
                    // Queries.

                    for (int q = 0; q < 4; ++q) {
                        randomKey(&probe, &state);
                        if (0 == q && !model.empty()) {
                            probe = model.begin()->first;
                        }

                        Model::const_iterator mlb = model.lower_bound(probe);
                        Obj::const_iterator   lb  = X.lower_bound(probe);
                        ASSERTV(seed, op, (mlb == model.end())
                                                       == (lb == X.end()));
                        if (lb != X.end() && mlb != model.end()) {
                            ASSERTV(seed, op, lb->first ==
                                              bsl::string_view(mlb->first));
                        }

                        Model::const_iterator mub = model.upper_bound(probe);
                        Obj::const_iterator   ub  = X.upper_bound(probe);
                        ASSERTV(seed, op, (mub == model.end())
                                                       == (ub == X.end()));
                        if (ub != X.end() && mub != model.end()) {
                            ASSERTV(seed, op, ub->first ==
                                              bsl::string_view(mub->first));
                        }

                        ASSERTV(seed, op, (model.find(probe) == model.end())
                                              == (X.find(probe) == X.end()));

                        // Prefix range of a random prefix length.

                        probe.resize(nextRandom(&state) % (probe.size() + 1));
                        bsl::pair<Obj::const_iterator, Obj::const_iterator>
                                                range = X.prefixRange(probe);
                        for (mlb = model.lower_bound(probe);
                             mlb != model.end() &&
                                 0 == mlb->first.compare(0,
                                                         probe.size(),
                                                         probe);
                             ++mlb) {
                            ASSERTV(seed, op, range.first != range.second);
                            if (range.first == range.second) {
                                break;
                            }
                            ASSERTV(seed, op, range.first->first ==
                                              bsl::string_view(mlb->first));
                            ++range.first;
                        }
                        ASSERTV(seed, op, range.first == range.second);
                    }
                }

                ASSERTV(seed, op, sameAs(X, model));
                if (!sameAs(X, model)) {
                    break;
                }
            }
            if (veryVerbose) { T_ P_(seed) P(X.size()) }
        }
        ASSERT(0 == oa.numBlocksInUse());

        if (verbose) printf("\tkeys that are prefixes of one another\n");
        {
            Obj   mX(&oa);  const Obj& X = mX;
            Model model(&sa);

            bsl::string key(&sa);
            for (int i = 0; i < 40; ++i) {
                mX.insert(key, i);
                model[key] = i;
                key.push_back(0 == i % 3 ? '\0' : 'x');
            }
            ASSERT(sameAs(X, model));
            // Erase every other key, front to back, then the rest.

            int i = 0;
            for (Model::iterator mt = model.begin(); mt != model.end(); ++i) {
                if (i % 2) {
                    ASSERT(1 == mX.erase(mt->first));
                    mt = model.erase(mt);
                }
                else {
                    ++mt;
                }
                ASSERT(sameAs(X, model));
            }
            while (!model.empty()) {
                ASSERT(1 == mX.erase(model.rbegin()->first));
                model.erase(--model.end());
                ASSERT(sameAs(X, model));
            }
        }
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 18: {
        // --------------------------------------------------------------------
        // TESTING NODE GROWTH AND SHRINKAGE
        //
        // Concerns:
        // 1. Adding the 5th, 17th, and 49th child to an inner node grows it
        //    to a `Node16`, `Node48`, and `Node256` respectively, preserving
        //    all elements and their order.
        //
        // 2. Removing children shrinks a `Node256` to a `Node48` at 37
        //    children, a `Node48` to a `Node16` at 12, and a `Node16` to a
        //    `Node4` at 3; a node left with a single entry is replaced by
        //    that entry (path compression / lazy expansion), preserving all
        //    elements and their order.
        //
        // 3. The above holds for the root node and for a node below the
        //    root, with and without a terminal leaf, and for child bytes
        //    inserted in ascending, descending, and scrambled order.
        //
        // Plan:
        // 1. For each configuration, insert keys `stem + byte` one at a time,
        //    checking the node type (via the implementation) and comparing to
        //    a `bsl::map` model after each insertion; then erase them one at
        //    a time checking the same.  (C-1..3)
        //
        // Testing:
        //   CONCERN: node growth and shrinkage at every boundary
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING NODE GROWTH AND SHRINKAGE"
                            "\n=================================\n");

        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        static const char *STEMS[] = { "", "stem", "s" };

        const int NUM_STEMS = sizeof STEMS / sizeof *STEMS;

        for (int si = 0; si < NUM_STEMS; ++si) {
        for (int withTerminal = 0; withTerminal < 2; ++withTerminal) {
        for (int order = 0; order < 3; ++order) {
            const bsl::string stem(STEMS[si], &sa);

            if (veryVerbose) { T_ P_(stem) P_(withTerminal) P(order) }

            Obj   mX(&oa);  const Obj& X = mX;
            Model model(&sa);

            // A sibling key so that the stem node is not the root (except
            // for the empty stem).

            if (!stem.empty()) {
                mX.insert("zz", -1);
                model["zz"] = -1;
            }
            if (withTerminal) {
                mX.insert(stem, -2);
                model[stem] = -2;
            }

            bsl::vector<int> bytes(&sa);
            for (int b = 0; b < 256; ++b) {
                bytes.push_back(0 == order ? b
                              : 1 == order ? 255 - b
                              : (b * 167 + 13) % 256);
            }

            for (int i = 0; i < 256; ++i) {
                bsl::string key(stem, &sa);
                key.push_back(static_cast<char>(bytes[i]));
                mX.insert(key, bytes[i]);
                model[key] = bytes[i];

                // With a single entry, the stem node does not exist: the
                // leaf is the root (empty stem) or hangs from the root
                // `Node4` holding "zz".

                const int n   = i + 1;  // number of children of the stem node
                int       exp = expectedGrowType(n, withTerminal);
                if (-1 == exp && !stem.empty()) {
                    exp = ImpNode::e_NODE4;
                }
                ASSERTV(si, withTerminal, order, i, exp,
                        exp == stemNodeType(X, key));
                ASSERTV(si, withTerminal, order, i, sameAs(X, model));
            }

            for (int i = 0; i < 256; ++i) {
                bsl::string key(stem, &sa);
                key.push_back(static_cast<char>(bytes[i]));
                ASSERTV(i, 1 == mX.erase(key));
                model.erase(key);
                ASSERTV(si, withTerminal, order, i, sameAs(X, model));

                const int n = 255 - i;  // remaining children of the stem node
                if (n) {
                    bsl::string other(stem, &sa);
                    other.push_back(static_cast<char>(bytes[255]));
                    int exp = expectedShrinkType(n, withTerminal);
                    if (-1 == exp && !stem.empty()) {
                        exp = ImpNode::e_NODE4;
                    }
                    ASSERTV(si, withTerminal, order, i, exp,
                            exp == stemNodeType(X, other));
                }
            }
            mX.clear();
            ASSERT(0 == oa.numBlocksInUse());
        }
        }
        }
      } break;
      case 17: {
        // --------------------------------------------------------------------
        // TESTING ITERATORS
        //
        // Concerns:
        // 1. Forward and reverse iteration visit the elements in key order
        //    (with the empty key first and prefixes before their
        //    extensions), both through `iterator` and `const_iterator`.
        //
        // 2. `iterator` converts to `const_iterator`; the two compare
        //    correctly with each other.
        //
        // 3. Post-increment and post-decrement return the prior position;
        //    `--end()` is the last element.
        //
        // 4. The value of an element can be modified through `iterator`.
        //
        // 6. Default-constructed iterators compare equal and refer to no
        //    node; `node` returns the leaf of an element, and 0 for `end()`.
        //
        // 5. Iterators to other elements remain valid across insertions
        //    (including those that restructure nodes) and erasures.
        //
        // Plan:
        // 1. Build trees from specs and walk them in every manner, comparing
        //    with the expected key sequence; compare default-constructed
        //    iterators and check `node`.  (C-1..4, 6)
        //
        // 2. Save iterators to all elements, perform many insertions and
        //    erasures of other keys, and verify the saved iterators.  (C-5)
        //
        // Testing:
        //   iterator begin();
        //   iterator end();
        //   reverse_iterator rbegin();
        //   reverse_iterator rend();
        //   const_iterator cbegin() const;
        //   const_iterator cend() const;
        //   const_reverse_iterator rbegin() const;
        //   const_reverse_iterator crbegin() const;
        //   const_reverse_iterator rend() const;
        //   const_reverse_iterator crend() const;
        //   bool operator==(const iterator&, const const_iterator&);
        //   bool operator!=(const iterator&, const const_iterator&);
        //   AdaptiveRadixTree_Iterator();
        //   AdaptiveRadixTree_Iterator(const NcIterator& original);
        //   AdaptiveRadixTree_Iterator& operator=(const NcIterator& rhs);
        //   AdaptiveRadixTree_Iterator& operator++();
        //   AdaptiveRadixTree_Iterator& operator--();
        //   AdaptiveRadixTree_Iterator operator++(int);
        //   AdaptiveRadixTree_Iterator operator--(int);
        //   reference operator*() const;
        //   pointer operator->() const;
        //   Node *node() const;
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING ITERATORS"
                            "\n=================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        Obj mX(&oa);  const Obj& X = mX;
        gg(&mX, "b a@ _ a ab@ ab abc @ @@");

        static const struct {
            const char  *d_key;
            bsl::size_t  d_length;
        } EXPECTED[] = {
            { "",      0 },
            { "\0",    1 },
            { "\0\0",  2 },
            { "a",     1 },
            { "a\0",   2 },
            { "ab",    2 },
            { "ab\0",  3 },
            { "abc",   3 },
            { "b",     1 },
        };
        const int NUM_EXPECTED = sizeof EXPECTED / sizeof *EXPECTED;

        ASSERT(NUM_EXPECTED == static_cast<int>(X.size()));

        int i = 0;
        for (Obj::iterator it = mX.begin(); it != mX.end(); ++it, ++i) {
            ASSERTV(i, it->first == bsl::string_view(EXPECTED[i].d_key,
                                                     EXPECTED[i].d_length));
            it->second = i;  // modifiable
        }
        ASSERT(NUM_EXPECTED == i);

        i = 0;
        for (Obj::const_iterator it = X.cbegin(); it != X.cend(); it++, ++i) {
            ASSERTV(i, i == it->second);
            ASSERTV(i, i == (*it).second);
        }

        i = NUM_EXPECTED;
        for (Obj::reverse_iterator it = mX.rbegin(); it != mX.rend(); ++it) {
            --i;
            ASSERTV(i, i == it->second);
        }
        ASSERT(0 == i);

        i = NUM_EXPECTED;
        for (Obj::const_reverse_iterator it = X.crbegin();
             it != X.crend();
             ++it) {
            --i;
            ASSERTV(i, i == it->second);
        }
        ASSERT(0 == i);
        ASSERT(X.rbegin() == X.crbegin());
        ASSERT(X.rend()   == X.crend());

        Obj::iterator       mi = mX.begin();
        Obj::const_iterator ci = mi;
        ASSERT(mi == ci);  ASSERT(ci == mi);
        ASSERT(!(mi != ci));
        Obj::iterator       old = mi++;
        ASSERT(old == ci);  ASSERT(mi != ci);
        old = mi--;
        ASSERT(mi == ci);  ASSERT(old != ci);

        Obj::iterator last = mX.end();
        --last;
        ASSERT(NUM_EXPECTED - 1 == last->second);
        Obj::iterator e = mX.end();
        Obj::iterator pre = e--;
        ASSERT(pre == mX.end());  ASSERT(e == last);

        Obj::iterator       di1;
        Obj::iterator       di2;
        Obj::const_iterator dci;
        ASSERT(di1 == di2);
        ASSERT(di1 == dci);
        ASSERT(0 == di1.node());

        dci = last;
        ASSERT(dci == last);
        ASSERT(last.node() && ImpNode::e_LEAF == last.node()->d_type);
        ASSERT(0 == mX.end().node());

        if (verbose) printf("\titerator stability\n");
        {
            bsl::vector<Obj::iterator> saved(&oa);
            for (Obj::iterator it = mX.begin(); it != mX.end(); ++it) {
                saved.push_back(it);
            }
            for (int b = 0; b < 256; ++b) {
                const char key[3] = { 'a', 'q', static_cast<char>(b) };
                mX.insert(bsl::string_view(key, 3), 1000 + b);
                const char key2[1] = { static_cast<char>(b) };
                mX.insert(bsl::string_view(key2, 1), 2000 + b);
            }
            for (int b = 0; b < 256; ++b) {
                const char key[3] = { 'a', 'q', static_cast<char>(b) };
                mX.erase(bsl::string_view(key, 3));
            }
            for (bsl::size_t k = 0; k < saved.size(); ++k) {
                ASSERTV(k, static_cast<int>(k) == saved[k]->second);
                ASSERTV(k, saved[k]->first == bsl::string_view(
                                                       EXPECTED[k].d_key,
                                                       EXPECTED[k].d_length));
            }
        }
      } break;
      case 16: {
        // --------------------------------------------------------------------
        // TESTING PREFIX RANGE
        //
        // Concerns:
        // 1. `prefixRange(p)` delimits exactly the elements whose keys begin
        //    with `p`, in order, whether `p` ends in the middle of a
        //    compressed prefix (stored or not stored), at a node, at a leaf,
        //    or beyond the tree.
        //
        // 2. An empty `p` delimits all elements.
        //
        // 3. If no key begins with `p`, both iterators are
        //    `lower_bound(p)`.
        //
        // 4. The `const` and non-`const` overloads agree.
        //
        // Plan:
        // 1. Use a table of specs and prefixes with expected counts and first
        //    keys.  (C-1..4)
        //
        // Testing:
        //   pair<iterator, iterator> prefixRange(const string_view& prefix);
        //   pair<const_iterator, const_iterator> prefixRange(prefix) const;
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING PREFIX RANGE"
                            "\n====================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        static const char *SPEC = "_ a ab abc abd b bcdefghijklmnopq1 "
                                  "bcdefghijklmnopq2 bcdefghijklmnopq "
                                  "c@ c@@ d";

        static const struct {
            int         d_line;
            const char *d_prefix;
            int         d_count;
            const char *d_first;   // first key of range, or of lower_bound
                                   // ("" for end)
        } DATA[] = {
            { L_, "",                    12, ""                   },
            { L_, "a",                    4, "a"                  },
            { L_, "ab",                   3, "ab"                 },
            { L_, "abc",                  1, "abc"                },
            { L_, "abcd",                 0, "abd"                },
            { L_, "abe",                  0, "b"                  },
            { L_, "b",                    4, "b"                  },
            { L_, "bc",                   3, "bcdefghijklmnopq"   },
            { L_, "bcdefghij",            3, "bcdefghijklmnopq"   },
            { L_, "bcdefghijklmn",        3, "bcdefghijklmnopq"   },
            { L_, "bcdefghijklmnopq",     3, "bcdefghijklmnopq"   },
            { L_, "bcdefghijklmnopq1",    1, "bcdefghijklmnopq1"  },
            { L_, "bcdefghijklmnopq3",    0, "c"                  },
            { L_, "bcdefghijklmnoX",      0, "bcdefghijklmnopq"   },
            { L_, "bcdefghijklmnoq",      0, "c"                  },
            { L_, "c",                    2, "c"                  },
            { L_, "d",                    1, "d"                  },
            { L_, "da",                   0, ""                   },
            { L_, "e",                    0, ""                   },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        Obj mX(&oa);  const Obj& X = mX;
        gg(&mX, SPEC);
        ASSERT(12 == X.size());

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int   LINE   = DATA[ti].d_line;
            const char *PREFIX = DATA[ti].d_prefix;
            const int   COUNT  = DATA[ti].d_count;
            bsl::string FIRST(DATA[ti].d_first, &oa);
            if ("c" == FIRST) {
                FIRST.push_back('\0');
            }

            if (veryVerbose) { T_ P_(LINE) P_(PREFIX) P(COUNT) }

            bsl::pair<Obj::iterator, Obj::iterator> mr =
                                                      mX.prefixRange(PREFIX);

            bsl::pair<Obj::const_iterator, Obj::const_iterator> cr =
                                                       X.prefixRange(PREFIX);
            ASSERTV(LINE, mr.first == cr.first);
            ASSERTV(LINE, mr.second == cr.second);

            int n = 0;
            for (Obj::const_iterator it = cr.first; it != cr.second; ++it) {
                ASSERTV(LINE, 0 == it->first.compare(0,
                                                     bsl::strlen(PREFIX),
                                                     PREFIX));
                ++n;
            }
            ASSERTV(LINE, n, COUNT == n);

            if (0 == COUNT) {
                ASSERTV(LINE, cr.first == X.lower_bound(PREFIX));
            }
            if (FIRST.empty() && 0 == COUNT) {
                ASSERTV(LINE, cr.first == X.end());
            }
            else if (!FIRST.empty() || COUNT) {
                ASSERTV(LINE, cr.first != X.end());
                if (cr.first != X.end() && !(COUNT == 12)) {
                    ASSERTV(LINE, cr.first->first,
                            cr.first->first == bsl::string_view(FIRST));
                }
            }
        }
      } break;
      case 15: {
        // --------------------------------------------------------------------
        // TESTING BOUNDS AND EQUAL RANGE
        //
        // Concerns:
        // 1. `lower_bound(k)` refers to the first element whose key is not
        //    less than `k`, and `upper_bound(k)` to the first whose key is
        //    greater than `k`, for `k` present, absent, a prefix of present
        //    keys, an extension of present keys, before all keys, and after
        //    all keys, including where `k` diverges from a compressed prefix
        //    beyond its 8 stored bytes.
        //
        // 2. `equal_range(k)` is `[find(k), next)` if `k` is present and
        //    `[lower_bound(k), lower_bound(k))` otherwise.
        //
        // 3. The `const` and non-`const` overloads agree.
        //
        // Plan:
        // 1. Compare against a `bsl::map` model for an exhaustive set of
        //    probe keys derived from the tree's keys (each key, each key with
        //    a byte appended, removed, incremented, or decremented).  (C-1..3)
        //
        // Testing:
        //   iterator lower_bound(const string_view& key);
        //   iterator upper_bound(const string_view& key);
        //   pair<iterator, iterator> equal_range(const string_view& key);
        //   const_iterator lower_bound(const string_view& key) const;
        //   const_iterator upper_bound(const string_view& key) const;
        //   pair<const_iterator, const_iterator> equal_range(key) const;
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING BOUNDS AND EQUAL RANGE"
                            "\n==============================\n");

        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        static const char *SPECS[] = {
            "",
            "m",
            "_",
            "_ a",
            "a ab abc abcd",
            "abcdefghijklmnopqrstu1 abcdefghijklmnopqrstu2 abcdefghij",
            "b@ b@@ b@a b@b c d e f g h",
            "xyzxyzxyzxyzxyzxyzA xyzxyzxyzxyzxyzxyzB xyzxyzxyzxyz",
        };

        const int NUM_SPECS = sizeof SPECS / sizeof *SPECS;

        for (int ti = 0; ti < NUM_SPECS; ++ti) {
            Obj mX(&oa);  const Obj& X = mX;
            gg(&mX, SPECS[ti]);

            Model model(&sa);
            for (Obj::const_iterator it = X.begin(); it != X.end(); ++it) {
                model[bsl::string(it->first, &sa)] = it->second;
            }

            bsl::vector<bsl::string> probes(&sa);
            probes.push_back(bsl::string(&sa));
            probes.push_back(bsl::string("\xFF\xFF", &sa));
            for (Model::const_iterator mt = model.begin();
                 mt != model.end();
                 ++mt) {
                const bsl::string& k = mt->first;
                probes.push_back(k);
                for (int c = 0; c < 256; c += 51) {
                    bsl::string p(k, &sa);
                    p.push_back(static_cast<char>(c));
                    probes.push_back(p);
                }
                for (bsl::size_t len = 0; len < k.size(); ++len) {
                    bsl::string p(k.substr(0, len), &sa);
                    probes.push_back(p);
                    bsl::string q(p, &sa);
                    q.push_back(static_cast<char>(k[len] + 1));
                    probes.push_back(q);
                    bsl::string r(p, &sa);
                    r.push_back(static_cast<char>(k[len] - 1));
                    probes.push_back(r);
                }
            }

            for (bsl::size_t pi = 0; pi < probes.size(); ++pi) {
                const bsl::string& PROBE = probes[pi];

                Model::const_iterator mlb = model.lower_bound(PROBE);
                Model::const_iterator mub = model.upper_bound(PROBE);

                Obj::iterator       lb  = mX.lower_bound(PROBE);
                Obj::const_iterator clb = X.lower_bound(PROBE);
                Obj::iterator       ub  = mX.upper_bound(PROBE);
                Obj::const_iterator cub = X.upper_bound(PROBE);

                ASSERTV(ti, PROBE, lb == clb);
                ASSERTV(ti, PROBE, ub == cub);

                ASSERTV(ti, PROBE, (mlb == model.end()) == (lb == mX.end()));
                if (mlb != model.end() && lb != mX.end()) {
                    ASSERTV(ti, PROBE, lb->first ==
                                                bsl::string_view(mlb->first));
                }
                ASSERTV(ti, PROBE, (mub == model.end()) == (ub == mX.end()));
                if (mub != model.end() && ub != mX.end()) {
                    ASSERTV(ti, PROBE, ub->first ==
                                                bsl::string_view(mub->first));
                }

                bsl::pair<Obj::iterator, Obj::iterator> er =
                                                       mX.equal_range(PROBE);

                bsl::pair<Obj::const_iterator, Obj::const_iterator> cer =
                                                        X.equal_range(PROBE);
                ASSERTV(ti, PROBE, er.first  == cer.first);
                ASSERTV(ti, PROBE, er.second == cer.second);
                ASSERTV(ti, PROBE, er.first  == lb);
                ASSERTV(ti, PROBE, er.second == ub);
            }
        }
      } break;
      case 14: {
        // --------------------------------------------------------------------
        // TESTING ELEMENT ACCESS AND INSERT OVERLOADS
        //
        // Concerns:
        // 1. `operator[]` returns the existing value, or inserts a
        //    default-constructed value, and returns a reference offering
        //    modifiable access.
        //
        // 2. `at` returns the value, and throws `std::out_of_range` if the
        //    key is absent (both overloads).
        //
        // 3. `insert(key, MovableRef<VALUE>)` moves the value into a new
        //    element, and leaves it unchanged if the key is present.
        //
        // 4. `insert_or_assign` inserts or assigns, returning the proper
        //    `bool`.
        //
        // 5. The range `insert` inserts the first occurrence of each key from
        //    a range of pairs whose `first` is a `bsl::string`.
        //
        // Plan:
        // 1. Exercise each method on small trees, checking values, return
        //    values, and allocator use.  (C-1..5)
        //
        // Testing:
        //   VALUE& operator[](const string_view& key);
        //   VALUE& at(const string_view& key);
        //   const VALUE& at(const string_view& key) const;
        //   pair<iterator, bool> insert(const string_view&, MovableRef<V>);
        //   void insert(INPUT_ITERATOR first, INPUT_ITERATOR last);
        //   insert_or_assign(const string_view& key, const VALUE& value);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING ELEMENT ACCESS AND INSERT OVERLOADS"
                            "\n===========================================\n");

        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        {
            Obj mX(&oa);  const Obj& X = mX;

            ASSERT(0 == mX["a"]);
            ASSERT(1 == X.size());
            mX["a"] = 5;
            ASSERT(5 == mX["a"]);
            ASSERT(5 == X.at("a"));
            ASSERT(5 == mX.at("a"));
            mX.at("a") = 6;
            ASSERT(6 == X.at("a"));
            mX[bsl::string_view("\0", 1)] = 7;
            ASSERT(7 == X.at(bsl::string_view("\0", 1)));
            ASSERT(2 == X.size());

#if defined(BDE_BUILD_TARGET_EXC)
            bool caught = false;
            try {
                X.at("b");
            }
            catch (const std::out_of_range&) {
                caught = true;
            }
            ASSERT(caught);

            caught = false;
            try {
                mX.at("");
            }
            catch (const std::out_of_range&) {
                caught = true;
            }
            ASSERT(caught);
#endif

            bsl::pair<Obj::iterator, bool> r = mX.insert_or_assign("a", 9);
            ASSERT(!r.second);  ASSERT(9 == r.first->second);
            r = mX.insert_or_assign("b", 10);
            ASSERT(r.second);   ASSERT(10 == r.first->second);
            ASSERT(3 == X.size());
        }
        ASSERT(0 == oa.numBlocksInUse());

        if (verbose) printf("\tmove insertion\n");
        {
            SObj mX(&oa);  const SObj& X = mX;

            bsl::string v("a string long enough to allocate memory", &oa);

            bsl::pair<SObj::iterator, bool> r =
                                mX.insert("k", bslmf::MovableRefUtil::move(v));
            ASSERT(r.second);
            ASSERT("a string long enough to allocate memory" ==
                                                              r.first->second);

            bsl::string w("another long string, not to be moved here", &oa);
            r = mX.insert("k", bslmf::MovableRefUtil::move(w));
            ASSERT(!r.second);
            ASSERT("another long string, not to be moved here" == w);
            ASSERT(1 == X.size());
        }
        ASSERT(0 == oa.numBlocksInUse());

        if (verbose) printf("\trange insertion\n");
        {
            bsl::vector<bsl::pair<bsl::string, int> > data(&sa);
            data.push_back(bsl::make_pair(bsl::string("b", &sa), 1));
            data.push_back(bsl::make_pair(bsl::string("a", &sa), 2));
            data.push_back(bsl::make_pair(bsl::string("b", &sa), 3));
            data.push_back(bsl::make_pair(bsl::string("",  &sa), 4));

            Obj mX(&oa);  const Obj& X = mX;

            bslma::TestAllocatorMonitor dam(&defaultAllocator);
            mX.insert(data.begin(), data.end());
            ASSERT(dam.isTotalSame());

            ASSERT(3 == X.size());
            ASSERT(1 == X.at("b"));
            ASSERT(2 == X.at("a"));
            ASSERT(4 == X.at(""));
        }
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 13: {
        // --------------------------------------------------------------------
        // TESTING ERASE AND ERASE PREFIX
        //
        // Concerns:
        // 1. `erase(key)` removes the element having `key` and returns 1, or
        //    returns 0 (with no effect) if there is none.
        //
        // 2. `erase(position)` (for `iterator` and `const_iterator`) removes
        //    the element and returns an iterator to the next element.
        //
        // 3. `erase(first, last)` removes the range and returns `last`.
        //
        // 4. `erasePrefix(p)` removes exactly the elements whose keys begin
        //    with `p` and returns their number.
        //
        // 5. Erasure releases the memory of the element and of any node
        //    made redundant, and allocates no memory that it does not
        //    release (other than shrinking nodes).
        //
        // Plan:
        // 1. For each spec, erase each key in turn from a fresh copy and
        //    compare against a model; check memory use.  (C-1,2,5)
        //
        // 2. Erase various ranges and prefixes.  (C-3,4)
        //
        // Testing:
        //   size_type erase(const string_view& key);
        //   iterator erase(const_iterator position);
        //   iterator erase(iterator position);
        //   iterator erase(const_iterator first, const_iterator last);
        //   size_type erasePrefix(const string_view& prefix);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING ERASE AND ERASE PREFIX"
                            "\n==============================\n");

        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        static const char *SPECS[] = {
            "a",
            "_",
            "_ a",
            "a b",
            "a ab",
            "ab abc abd",
            "ab@ ab@@ ab@a abcdefghijklmnopqr abcdefghijklmnopqs",
            "a b c d e",
            "x _ xa xab xabc xabcd y",
        };

        const int NUM_SPECS = sizeof SPECS / sizeof *SPECS;

        for (int ti = 0; ti < NUM_SPECS; ++ti) {
            const char *SPEC = SPECS[ti];

            Obj mW(&sa);  const Obj& W = mW;
            gg(&mW, SPEC);

            for (bsl::size_t k = 0; k < W.size(); ++k) {
                Obj::const_iterator wit = W.begin();
                for (bsl::size_t j = 0; j < k; ++j) {
                    ++wit;
                }
                const bsl::string KEY(wit->first, &sa);

                for (int method = 0; method < 3; ++method) {
                    Obj mX(W, &oa);  const Obj& X = mX;

                    Model model(&sa);
                    for (Obj::const_iterator it = W.begin();
                         it != W.end();
                         ++it) {
                        model[bsl::string(it->first, &sa)] = it->second;
                    }
                    model.erase(KEY);

                    switch (method) {
                      case 0: {
                        ASSERTV(ti, KEY, 1 == mX.erase(KEY));
                        ASSERTV(ti, KEY, 0 == mX.erase(KEY));
                      } break;
                      case 1: {
                        Obj::iterator it   = mX.find(KEY);
                        Obj::iterator next = it;
                        ++next;
                        ASSERTV(ti, KEY, next == mX.erase(it));
                      } break;
                      default: {
                        Obj::const_iterator it   = X.find(KEY);
                        Obj::const_iterator next = it;
                        ++next;
                        ASSERTV(ti, KEY, next == mX.erase(it));
                      } break;
                    }
                    ASSERTV(ti, KEY, method, sameAs(X, model));
                }
                ASSERT(0 == oa.numBlocksInUse());
            }

            // Erase all, then check memory.

            Obj mX(W, &oa);
            ASSERTV(ti, mX.end() == mX.erase(mX.cbegin(), mX.cend()));
            ASSERTV(ti, mX.empty());
            ASSERTV(ti, 0 == oa.numBlocksInUse());
        }

        if (verbose) printf("\trange erase\n");
        {
            Obj mX(&oa);  const Obj& X = mX;
            gg(&mX, "a b c d e f");
            Obj::const_iterator first = X.find("b");
            Obj::const_iterator last  = X.find("e");
            Obj::iterator       r     = mX.erase(first, last);
            ASSERT(r == X.find("e"));
            ASSERT(3 == X.size());
            ASSERT(mX.find("e") == mX.erase(r, r));
            ASSERT(3 == X.size());
        }

        if (verbose) printf("\t`erasePrefix`\n");
        {
            static const struct {
                int         d_line;
                const char *d_prefix;
                bsl::size_t d_removed;
            } DATA[] = {
                { L_, "q",                    0 },
                { L_, "abcdefghijklmnopz",    0 },
                { L_, "abcdefghijklmnop",     2 },
                { L_, "abcdefghij",           3 },
                { L_, "ab",                   5 },
                { L_, "a",                    6 },
                { L_, "",                     8 },
            };
            const int NUM_DATA = sizeof DATA / sizeof *DATA;

            for (int ti = 0; ti < NUM_DATA; ++ti) {
                Obj mX(&oa);  const Obj& X = mX;
                gg(&mX, "_ a ab abc abcdefghij abcdefghijklmnop1 "
                        "abcdefghijklmnop2 b");
                ASSERTV(DATA[ti].d_line,
                        DATA[ti].d_removed ==
                                          mX.erasePrefix(DATA[ti].d_prefix));
                ASSERTV(DATA[ti].d_line, 8 - DATA[ti].d_removed == X.size());
                for (Obj::const_iterator it = X.begin(); it != X.end(); ++it)
                {
                    ASSERTV(DATA[ti].d_line,
                            0 != it->first.compare(
                                           0,
                                           bsl::strlen(DATA[ti].d_prefix),
                                           DATA[ti].d_prefix)
                         || 0 == bsl::strlen(DATA[ti].d_prefix));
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
        // 1. With equal allocators, the contents of the source are moved in
        //    constant time (no allocation) and the source is left empty.
        //
        // 2. With different allocators, the target gets the value, using its
        //    own allocator; the source is left valid.
        //
        // 3. Self-move-assignment has no effect on the value.
        //
        // 4. The previous elements of the target are released.
        //
        // Plan:
        // 1. Move-assign between trees built from specs, with the same and
        //    different allocators, checking values and allocator use.
        //    (C-1..4)
        //
        // Testing:
        //   AdaptiveRadixTree& operator=(MovableRef<AdaptiveRadixTree> rhs);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING MOVE ASSIGNMENT"
                            "\n=======================\n");

        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator za("other",   veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        static const char *SPECS[] = { "", "a", "a b ab", "_ x@ xyz" };

        const int NUM_SPECS = sizeof SPECS / sizeof *SPECS;

        for (int ti = 0; ti < NUM_SPECS; ++ti) {
        for (int tj = 0; tj < NUM_SPECS; ++tj) {
            Obj mW(&sa);  const Obj& W = mW;
            gg(&mW, SPECS[tj]);

            {
                Obj mX(&oa);  const Obj& X = mX;
                gg(&mX, SPECS[ti]);
                Obj mY(&oa);  const Obj& Y = mY;
                gg(&mY, SPECS[tj]);

                bslma::TestAllocatorMonitor oam(&oa);

                Obj *mR = &(mX = bslmf::MovableRefUtil::move(mY));
                ASSERTV(ti, tj, mR == &mX);
                ASSERTV(ti, tj, W == X);
                ASSERTV(ti, tj, Y.empty());
                ASSERTV(ti, tj, oam.isTotalSame());
                ASSERTV(ti, tj, &oa == X.get_allocator().mechanism());
            }
            ASSERT(0 == oa.numBlocksInUse());
            {
                Obj mX(&oa);  const Obj& X = mX;
                gg(&mX, SPECS[ti]);
                Obj mY(&za);  const Obj& Y = mY;
                gg(&mY, SPECS[tj]);

                mX = bslmf::MovableRefUtil::move(mY);
                ASSERTV(ti, tj, W == X);
                ASSERTV(ti, tj, &oa == X.get_allocator().mechanism());
                ASSERTV(ti, tj, &za == Y.get_allocator().mechanism());
            }
            ASSERT(0 == oa.numBlocksInUse());
            ASSERT(0 == za.numBlocksInUse());
        }
            Obj mX(&oa);  const Obj& X = mX;
            gg(&mX, SPECS[ti]);
            Obj mW(&sa);  const Obj& W = mW;
            gg(&mW, SPECS[ti]);
            Obj& alias = mX;
            mX = bslmf::MovableRefUtil::move(alias);
            ASSERTV(ti, W == X);
        }
      } break;
      case 11: {
        // --------------------------------------------------------------------
        // TESTING MOVE CONSTRUCTORS
        //
        // Concerns:
        // 1. The move constructor takes the contents (and allocator) of the
        //    source in constant time without allocating; the source is left
        //    empty and usable.
        //
        // 2. The extended move constructor with the same allocator behaves
        //    as (1); with a different allocator it creates the value using
        //    the specified allocator, leaving the source valid.
        //
        // Plan:
        // 1. Move-construct from trees built from specs, checking value,
        //    allocator, and allocations.  (C-1,2)
        //
        // Testing:
        //   AdaptiveRadixTree(MovableRef<AdaptiveRadixTree> original);
        //   AdaptiveRadixTree(MovableRef<AdaptiveRadixTree>, const alloc&);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING MOVE CONSTRUCTORS"
                            "\n=========================\n");

        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator za("other",   veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        static const char *SPECS[] = { "", "a", "a b ab", "_ x@ xyz" };

        const int NUM_SPECS = sizeof SPECS / sizeof *SPECS;

        for (int ti = 0; ti < NUM_SPECS; ++ti) {
            Obj mW(&sa);  const Obj& W = mW;
            gg(&mW, SPECS[ti]);

            for (char cfg = 'a'; cfg <= 'c'; ++cfg) {
                Obj mY(&oa);  const Obj& Y = mY;
                gg(&mY, SPECS[ti]);

                bslma::TestAllocatorMonitor oam(&oa);
                bslma::TestAllocatorMonitor zam(&za);

                Obj *objPtr = 0;

                bslma::TestAllocator fa("footprint", veryVeryVeryVerbose);
                switch (cfg) {
                  case 'a': {
                    objPtr = new (fa) Obj(bslmf::MovableRefUtil::move(mY));
                  } break;
                  case 'b': {
                    objPtr = new (fa) Obj(bslmf::MovableRefUtil::move(mY),
                                          &oa);
                  } break;
                  default: {
                    objPtr = new (fa) Obj(bslmf::MovableRefUtil::move(mY),
                                          &za);
                  } break;
                }
                const Obj& X = *objPtr;
                ASSERTV(ti, cfg, W == X);

                if ('c' == cfg) {
                    ASSERTV(ti, &za == X.get_allocator().mechanism());
                    ASSERTV(ti, W.empty() || zam.isTotalUp());
                    ASSERTV(ti, W == Y);
                }
                else {
                    ASSERTV(ti, &oa == X.get_allocator().mechanism());
                    ASSERTV(ti, oam.isTotalSame());
                    ASSERTV(ti, Y.empty());
                    mY.insert("reuse", 1);  // source remains usable
                    ASSERTV(ti, 1 == Y.size());
                }
                fa.deleteObject(objPtr);
            }
            ASSERT(0 == oa.numBlocksInUse());
            ASSERT(0 == za.numBlocksInUse());
        }
      } break;
      case 10: {
        // --------------------------------------------------------------------
        // BDEX STREAMING
        //   Not applicable: `bdlc::AdaptiveRadixTree` does not support BDEX.
        //
        // Concerns:
        // 1. N/A
        //
        // Plan:
        // 1. N/A
        //
        // Testing:
        //   BDEX STREAMING
        // --------------------------------------------------------------------

        if (verbose) printf("\nBDEX STREAMING"
                            "\n==============\n");
      } break;
      case 9: {
        // --------------------------------------------------------------------
        // TESTING COPY ASSIGNMENT
        //
        // Concerns:
        // 1. The target gets the value of the source, keeps its own
        //    allocator, and returns a reference to itself.
        //
        // 2. The source is unchanged; self-assignment has no effect.
        //
        // 3. All memory comes from the target's allocator, and the target's
        //    previous elements are released.
        //
        // Plan:
        // 1. Assign between all pairs of trees built from specs, checking
        //    values, allocators, and memory.  (C-1..3)
        //
        // Testing:
        //   AdaptiveRadixTree& operator=(const AdaptiveRadixTree& rhs);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING COPY ASSIGNMENT"
                            "\n=======================\n");

        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator za("other",   veryVeryVeryVerbose);

        static const char *SPECS[] = { "", "a", "_", "a b ab", "_ x@ xyz",
                     "abcdefghijklmnopqrst1 abcdefghijklmnopqrst2 a" };

        const int NUM_SPECS = sizeof SPECS / sizeof *SPECS;

        for (int ti = 0; ti < NUM_SPECS; ++ti) {
            for (int tj = 0; tj < NUM_SPECS; ++tj) {
                Obj mX(&oa);  const Obj& X = mX;
                gg(&mX, SPECS[ti]);
                Obj mY(&za);  const Obj& Y = mY;
                gg(&mY, SPECS[tj]);
                Obj mW(&za);  const Obj& W = mW;
                gg(&mW, SPECS[tj]);

                bslma::TestAllocatorMonitor zam(&za);

                Obj *mR = &(mX = Y);
                ASSERTV(ti, tj, mR == &mX);
                ASSERTV(ti, tj, W == X);
                ASSERTV(ti, tj, W == Y);
                ASSERTV(ti, tj, &oa == X.get_allocator().mechanism());
                ASSERTV(ti, tj, zam.isTotalSame());
            }
            ASSERT(0 == oa.numBlocksInUse());

            Obj mX(&oa);  const Obj& X = mX;
            gg(&mX, SPECS[ti]);
            Obj mW(&za);  const Obj& W = mW;
            gg(&mW, SPECS[ti]);
            bslma::TestAllocatorMonitor oam(&oa);

            const Obj& Z = mX;
            mX = Z;
            ASSERTV(ti, W == X);
            ASSERTV(ti, oam.isTotalSame());
        }
      } break;
      case 8: {
        // --------------------------------------------------------------------
        // TESTING SWAP
        //
        // Concerns:
        // 1. Member `swap` exchanges values without allocating, and
        //    iterators move with their elements.
        //
        // 2. Free `swap` with equal allocators behaves as member `swap`; with
        //    different allocators it exchanges values and each object keeps
        //    its allocator.
        //
        // 3. Swapping an object with itself has no effect.
        //
        // Plan:
        // 1. Swap all pairs of trees built from specs in both manners.
        //    (C-1..3)
        //
        // Testing:
        //   void swap(AdaptiveRadixTree& other);
        //   void swap(AdaptiveRadixTree&, AdaptiveRadixTree&);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING SWAP"
                            "\n============\n");

        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator za("other",   veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        static const char *SPECS[] = { "", "a", "_", "a b ab", "_ x@ xyz" };

        const int NUM_SPECS = sizeof SPECS / sizeof *SPECS;

        for (int ti = 0; ti < NUM_SPECS; ++ti) {
            Obj mXX(&sa);  const Obj& XX = mXX;
            gg(&mXX, SPECS[ti]);

            {
                Obj mX(&oa);  const Obj& X = mX;
                gg(&mX, SPECS[ti]);
                mX.swap(mX);
                ASSERTV(ti, XX == X);
                swap(mX, mX);
                ASSERTV(ti, XX == X);
            }

            for (int tj = 0; tj < NUM_SPECS; ++tj) {
                Obj mYY(&sa);  const Obj& YY = mYY;
                gg(&mYY, SPECS[tj]);

                Obj mX(&oa);  const Obj& X = mX;
                gg(&mX, SPECS[ti]);
                Obj mY(&oa);  const Obj& Y = mY;
                gg(&mY, SPECS[tj]);

                Obj::const_iterator xb = X.begin();

                bslma::TestAllocatorMonitor oam(&oa);
                mX.swap(mY);
                ASSERTV(ti, tj, YY == X);
                ASSERTV(ti, tj, XX == Y);
                ASSERTV(ti, tj, xb == Y.begin());
                swap(mX, mY);
                ASSERTV(ti, tj, XX == X);
                ASSERTV(ti, tj, YY == Y);
                ASSERTV(ti, tj, oam.isTotalSame());

                Obj mZ(&za);  const Obj& Z = mZ;
                gg(&mZ, SPECS[tj]);
                swap(mX, mZ);
                ASSERTV(ti, tj, YY == X);
                ASSERTV(ti, tj, XX == Z);
                ASSERTV(ti, tj, &oa == X.get_allocator().mechanism());
                ASSERTV(ti, tj, &za == Z.get_allocator().mechanism());
            }
        }
        ASSERT(0 == oa.numBlocksInUse());
        ASSERT(0 == za.numBlocksInUse());
      } break;
      case 7: {
        // --------------------------------------------------------------------
        // TESTING COPY CONSTRUCTOR
        //
        // Concerns:
        // 1. The new object has the value of the original, which is
        //    unchanged.
        //
        // 2. The new object uses the specified allocator (or the default
        //    allocator if none is specified), and the original's allocator is
        //    not used.
        //
        // 3. The copy is independent of the original: its keys are its own
        //    copies.
        //
        // Plan:
        // 1. Copy trees built from specs with and without an allocator,
        //    checking value and allocator use; modify the original and
        //    verify the copy is unaffected.  (C-1..3)
        //
        // Testing:
        //   AdaptiveRadixTree(const AdaptiveRadixTree&, const alloc_type&);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING COPY CONSTRUCTOR"
                            "\n========================\n");

        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator za("other",   veryVeryVeryVerbose);

        static const char *SPECS[] = { "", "a", "_", "a b ab", "_ x@ xyz",
                     "abcdefghijklmnopqrst1 abcdefghijklmnopqrst2 a" };

        const int NUM_SPECS = sizeof SPECS / sizeof *SPECS;

        for (int ti = 0; ti < NUM_SPECS; ++ti) {
            Obj mW(&oa);  const Obj& W = mW;
            gg(&mW, SPECS[ti]);
            Obj mWW(&oa);  const Obj& WW = mWW;
            gg(&mWW, SPECS[ti]);

            {
                bslma::TestAllocatorMonitor oam(&oa);

                Obj mX(W, &za);  const Obj& X = mX;
                ASSERTV(ti, W == X);
                ASSERTV(ti, WW == W);
                ASSERTV(ti, &za == X.get_allocator().mechanism());
                ASSERTV(ti, oam.isTotalSame());

                mW.clear();
                ASSERTV(ti, WW == X);
                gg(&mW, SPECS[ti]);
            }
            {
                bslma::DefaultAllocatorGuard dag(&za);

                Obj mX(W);  const Obj& X = mX;
                ASSERTV(ti, W == X);
                ASSERTV(ti, &za == X.get_allocator().mechanism());
            }
            ASSERTV(ti, 0 == za.numBlocksInUse());
        }
      } break;
      case 6: {
        // --------------------------------------------------------------------
        // TESTING EQUALITY OPERATORS
        //
        // Concerns:
        // 1. Two objects compare equal if and only if they have the same keys
        //    with equal values; the allocator is not salient.
        //
        // 2. Keys differing only by an embedded null byte, or by being a
        //    prefix, compare unequal.
        //
        // 3. The operators do not allocate.
        //
        // Plan:
        // 1. Compare all pairs from a table of specs (distinct specs denote
        //    distinct values), using different allocators.  (C-1..3)
        //
        // Testing:
        //   bool operator==(const Obj& lhs, const Obj& rhs);
        //   bool operator!=(const Obj& lhs, const Obj& rhs);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING EQUALITY OPERATORS"
                            "\n==========================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other",  veryVeryVeryVerbose);

        static const char *SPECS[] = {
            "", "_", "a", "a@", "@a", "a b", "b a", "a ab", "ab a", "ab",
            "a b c", "abcdefghijklmnopqrs1 abcdefghijklmnopqrs2",
            "abcdefghijklmnopqrs1 abcdefghijklmnopqrs3",
        };
        // Note that "a b" and "b a" hold the same keys with different values.

        const int NUM_SPECS = sizeof SPECS / sizeof *SPECS;

        for (int ti = 0; ti < NUM_SPECS; ++ti) {
            for (int tj = 0; tj < NUM_SPECS; ++tj) {
                Obj mX(&oa);  const Obj& X = mX;
                gg(&mX, SPECS[ti]);
                Obj mY(&za);  const Obj& Y = mY;
                gg(&mY, SPECS[tj]);

                bslma::TestAllocatorMonitor oam(&oa);
                bslma::TestAllocatorMonitor zam(&za);

                const bool EXP = ti == tj;
                ASSERTV(ti, tj, EXP == (X == Y));
                ASSERTV(ti, tj, EXP == (Y == X));
                ASSERTV(ti, tj, !EXP == (X != Y));
                ASSERTV(ti, tj, !EXP == (Y != X));

                ASSERTV(ti, tj, oam.isTotalSame());
                ASSERTV(ti, tj, zam.isTotalSame());
            }
        }
      } break;
      case 5: {
        // --------------------------------------------------------------------
        // TESTING PRINT AND OUTPUT OPERATOR
        //
        // Concerns:
        // 1. `print` and `operator<<` format the elements in key order, honor
        //    `level` and `spacesPerLevel`, and return the stream.
        //
        // 2. Nothing is printed to a bad stream.
        //
        // Plan:
        // 1. Compare output with expected strings for a small table.  (C-1,2)
        //
        // Testing:
        //   ostream& print(ostream& s, int level = 0, int sPL = 4) const;
        //   ostream& operator<<(ostream&, const AdaptiveRadixTree&);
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
            { L_, "",      0,  4, "[\n]\n"                               },
            { L_, "",      0, -1, "[ ]"                                  },
            { L_, "b a",   0, -1, "[ [ \"a\" 1 ] [ \"b\" 0 ] ]"          },
            { L_, "b a",   1,  2, "  [\n    [\n      \"a\"\n      1\n    ]\n"
                                  "    [\n      \"b\"\n      0\n    ]\n"
                                  "  ]\n"                                  },
            { L_, "b a",  -1,  2, "[\n    [\n      \"a\"\n      1\n    ]\n"
                                  "    [\n      \"b\"\n      0\n    ]\n"
                                  "  ]\n"                                  },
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
        // 1. `size`, `empty`, `begin`, `end`, `find`, `contains`, `count`,
        //    and `get_allocator` report the state set by the primary
        //    manipulators, for present and absent keys, including keys that
        //    are prefixes or extensions of present keys and keys that differ
        //    from present keys only beyond the 8 stored prefix bytes.
        //
        // 2. The accessors are `const` and do not allocate.
        //
        // Plan:
        // 1. For a table of specs and probe keys, verify each accessor.
        //    (C-1,2)
        //
        // Testing:
        //   iterator find(const string_view& key);
        //   const_iterator begin() const;
        //   const_iterator end() const;
        //   bool contains(const string_view& key) const;
        //   size_type count(const string_view& key) const;
        //   bool empty() const;
        //   const_iterator find(const string_view& key) const;
        //   size_type size() const;
        //   allocator_type get_allocator() const;
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING BASIC ACCESSORS"
                            "\n=======================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        static const char *SPEC = "_ a ab abc abcdefghijklmnopqrstuv1 "
                                  "abcdefghijklmnopqrstuv2 b@ b@@ z";

        static const struct {
            int          d_line;
            const char  *d_key;
            bsl::size_t  d_length;
            bool         d_present;
        } DATA[] = {
            { L_, "",                         0, true  },
            { L_, "a",                        1, true  },
            { L_, "ab",                       2, true  },
            { L_, "abc",                      3, true  },
            { L_, "abcd",                     4, false },
            { L_, "abcdefghijklmnopqrstuv1", 23, true  },
            { L_, "abcdefghijklmnopqrstuv2", 23, true  },
            { L_, "abcdefghijklmnopqrstuv3", 23, false },
            { L_, "abcdefghijklmnopqrstuv",  22, false },
            { L_, "abcdefghiXklmnopqrstuv1", 23, false },
            { L_, "abcdefghijklmnopqrstuX1", 23, false },
            { L_, "b",                        1, false },
            { L_, "b\0",                      2, true  },
            { L_, "b\0\0",                    3, true  },
            { L_, "b\0\0\0",                  4, false },
            { L_, "z",                        1, true  },
            { L_, "zz",                       2, false },
            { L_, "\0",                       1, false },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        Obj mX(&oa);  const Obj& X = mX;

        ASSERT(X.empty());
        ASSERT(0 == X.size());
        ASSERT(X.begin() == X.end());
        ASSERT(&oa == X.get_allocator().mechanism());

        gg(&mX, SPEC);

        bslma::TestAllocatorMonitor oam(&oa);

        ASSERT(!X.empty());
        ASSERT(9 == X.size());

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int              LINE = DATA[ti].d_line;
            const bsl::string_view KEY(DATA[ti].d_key, DATA[ti].d_length);
            const bool             EXP  = DATA[ti].d_present;

            ASSERTV(LINE, EXP == X.contains(KEY));
            ASSERTV(LINE, (EXP ? 1u : 0u) == X.count(KEY));
            ASSERTV(LINE, EXP == (X.find(KEY) != X.end()));
            ASSERTV(LINE, EXP == (mX.find(KEY) != mX.end()));
            if (EXP) {
                ASSERTV(LINE, KEY == X.find(KEY)->first);
                ASSERTV(LINE, X.find(KEY) == mX.find(KEY));
            }
        }
        ASSERT(oam.isTotalSame());
      } break;
      case 3: {
        // --------------------------------------------------------------------
        // TESTING GENERATOR FUNCTIONS
        //
        // Concerns:
        // 1. Valid specs produce the expected keys and values, including the
        //    empty key (`_`) and null bytes (`@`).
        //
        // 2. `ggg` reports the index of a duplicate key.
        //
        // Plan:
        // 1. Apply specs and verify the result by iteration.  (C-1,2)
        //
        // Testing:
        //   Obj& gg(Obj *object, const char *spec);
        //   int ggg(Obj *object, const char *spec, bool verbose);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING GENERATOR FUNCTIONS"
                            "\n===========================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        {
            Obj mX(&oa);  const Obj& X = mX;
            ASSERT(&mX == &gg(&mX, "b _ a@b"));
            ASSERT(3 == X.size());
            Obj::const_iterator it = X.begin();
            ASSERT(it->first == "");
            ASSERT(1 == it->second);
            ++it;
            ASSERT(it->first == bsl::string_view("a\0b", 3));
            ASSERT(2 == it->second);
            ++it;
            ASSERT(it->first == "b");
            ASSERT(0 == it->second);
        }
        {
            Obj mX(&oa);
            ASSERT(-1 == ggg(&mX, "", false));
            ASSERT(-1 == ggg(&mX, "a b", false));
            ASSERT( 1 == ggg(&mX, "c a", false));
        }
        {
            Obj mX(&oa);
            ASSERT( 2 == ggg(&mX, "_ x _", false));
        }
      } break;
      case 2: {
        // --------------------------------------------------------------------
        // TESTING PRIMARY MANIPULATORS
        //
        // Concerns:
        // 1. A default-constructed object is empty and uses the default
        //    allocator; one constructed with an allocator uses that
        //    allocator, and the default allocator is not used.
        //
        // 2. `insert` adds an element if (and only if) the key is absent,
        //    returning an iterator to the element and whether it inserted;
        //    the key is copied (the argument need not outlive the call).
        //
        // 3. `clear` removes all elements and releases all memory; the object
        //    remains usable.
        //
        // 4. The destructor releases all memory.
        //
        // 5. `insert` is exception neutral.
        //
        // Plan:
        // 1. Construct objects in each manner and insert keys from a table
        //    (in table order) under the exception-test macros, verifying the
        //    contents, return values, and memory.  (C-1..5)
        //
        // Testing:
        //   AdaptiveRadixTree();
        //   AdaptiveRadixTree(const allocator_type& allocator);
        //   ~AdaptiveRadixTree();
        //   pair<iterator, bool> insert(const string_view&, const VALUE&);
        //   void clear();
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING PRIMARY MANIPULATORS"
                            "\n============================\n");

        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        static const char *KEYS[] = {
            "romane", "romanus", "romulus", "rubens", "ruber", "rubicon",
            "rubicundus", "", "r", "rom", "romanesque_and_so_on_and_on_1",
            "romanesque_and_so_on_and_on_2", "romanesque_and_so_on",
        };

        const int NUM_KEYS = sizeof KEYS / sizeof *KEYS;

        for (char cfg = 'a'; cfg <= 'b'; ++cfg) {
            bslma::TestAllocator da("tdefault", veryVeryVeryVerbose);

            bslma::DefaultAllocatorGuard dag(&da);

            Obj                   *objPtr;
            bslma::TestAllocator&  ua = 'a' == cfg ? da : oa;
            bslma::TestAllocator&  na = 'a' == cfg ? oa : da;

            if ('a' == cfg) {
                objPtr = new (sa) Obj();
            }
            else {
                objPtr = new (sa) Obj(&oa);
            }
            Obj& mX = *objPtr;  const Obj& X = mX;

            ASSERTV(cfg, &ua == X.get_allocator().mechanism());
            ASSERTV(cfg, X.empty());
            ASSERTV(cfg, 0 == ua.numBlocksTotal());

            Model model(&sa);
            for (int ti = 0; ti < NUM_KEYS; ++ti) {
                bsl::string key(KEYS[ti], &sa);

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(ua) {
                    bsl::pair<Obj::iterator, bool> r = mX.insert(key, ti);
                    ASSERTV(cfg, ti, r.second);
                    ASSERTV(cfg, ti, r.first->first == bsl::string_view(key));
                    ASSERTV(cfg, ti, ti == r.first->second);
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                model[key] = ti;

                // The stored key is a copy.

                if (!key.empty()) {
                    key[0] = 'X';
                }
                ASSERTV(cfg, ti, sameAs(X, model));

                bsl::pair<Obj::iterator, bool> r = mX.insert(KEYS[ti], -1);
                ASSERTV(cfg, ti, !r.second);
                ASSERTV(cfg, ti, ti == r.first->second);
            }
            ASSERTV(cfg, 0 == na.numBlocksTotal());
            ASSERTV(cfg, 0 <  ua.numBlocksInUse());

            mX.clear();
            ASSERTV(cfg, X.empty());
            ASSERTV(cfg, X.begin() == X.end());
            ASSERTV(cfg, 0 == ua.numBlocksInUse());

            mX.insert("again", 1);
            ASSERTV(cfg, 1 == X.size());

            sa.deleteObject(objPtr);
            ASSERTV(cfg, 0 == ua.numBlocksInUse());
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
        // 1. Insert, find, iterate, and erase a few keys.  (C-1)
        //
        // Testing:
        //   BREATHING TEST
        // --------------------------------------------------------------------

        if (verbose) printf("\nBREATHING TEST"
                            "\n==============\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        Obj mX(&oa);  const Obj& X = mX;

        ASSERT(mX.insert("hello", 1).second);
        ASSERT(mX.insert("help", 2).second);
        ASSERT(mX.insert("he", 3).second);
        ASSERT(!mX.insert("he", 4).second);
        ASSERT(3 == X.size());

        ASSERT(X.find("hel") == X.end());
        ASSERT(1 == X.find("hello")->second);

        Obj::const_iterator it = X.begin();
        ASSERT("he" == it->first);    ++it;
        ASSERT("hello" == it->first); ++it;
        ASSERT("help" == it->first);  ++it;
        ASSERT(X.end() == it);

        ASSERT(1 == mX.erase("hello"));
        ASSERT(0 == mX.erase("hello"));
        ASSERT(2 == X.size());

        Obj mY(X, &oa);
        ASSERT(X == mY);
        mY["new"] = 7;
        ASSERT(X != mY);

        if (verbose) { X.print(cout); }
      } break;
      case -1: {
        // --------------------------------------------------------------------
        // PERFORMANCE TEST
        //   Compare `bdlc::AdaptiveRadixTree` with `bsl::map` and
        //   `bsl::unordered_map`.
        //
        // Concerns:
        // 1. Report, for several key kinds and sizes, the time per element to
        //    insert (one key at a time), look up present and absent keys,
        //    iterate, and erase, and the memory per element.
        //
        // Plan:
        // 1. For each key kind and size (up to the optionally specified
        //    second argument, 1,000,000 by default), time each operation on
        //    each container and print one line per container.  (C-1)
        //
        // Testing:
        //   PERFORMANCE TEST
        // --------------------------------------------------------------------

        if (verbose) printf("\nPERFORMANCE TEST"
                            "\n================\n");

        bslma::NewDeleteAllocator    nda;
        bslma::DefaultAllocatorGuard dag(&nda);

        const int MAX = argc > 2 ? atoi(argv[2]) : 1000000;

        printf("ns per operation; bytes allocated per element\n");
        for (int n = 100; n <= MAX; n *= 100) {
            benchmark("int",    n);
            benchmark("string", n);
            benchmark("url",    n);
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
