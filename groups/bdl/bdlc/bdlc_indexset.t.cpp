// bdlc_indexset.t.cpp                                                -*-C++-*-
#include <bdlc_indexset.h>

#include <bdlc_linkedhashset.h>

#include <bslalg_hasstliterators.h>

#include <bslim_testutil.h>

#include <bslma_constructionutil.h>
#include <bslma_default.h>
#include <bslma_defaultallocatorguard.h>
#include <bslma_destructionutil.h>
#include <bslma_destructorguard.h>
#include <bslma_mallocfreeallocator.h>
#include <bslma_newdeleteallocator.h>
#include <bslma_testallocator.h>
#include <bslma_testallocatorexception.h>
#include <bslma_testallocatormonitor.h>
#include <bslma_usesbslmaallocator.h>

#include <bslmf_assert.h>
#include <bslmf_movableref.h>

#include <bsls_asserttest.h>
#include <bsls_objectbuffer.h>
#include <bsls_stopwatch.h>
#include <bsls_types.h>

#include <bsltf_alloctesttype.h>
#include <bsltf_movablealloctesttype.h>
#include <bsltf_moveonlyalloctesttype.h>
#include <bsltf_templatetestfacility.h>

#include <bsl_algorithm.h>
#include <bsl_cstdio.h>
#include <bsl_cstdlib.h>
#include <bsl_cstring.h>
#include <bsl_functional.h>
#include <bsl_iostream.h>
#include <bsl_sstream.h>
#include <bsl_stdexcept.h>
#include <bsl_string.h>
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
// The component under test defines `bdlc::IndexSet`, an insertion-ordered
// hash set with positional access, implemented on top of the private
// component `bdlc_indexmap_table`.  The general concerns are correctness of
// the value and of the *order* of elements, consistency of the index table
// with the entry array after every operation, allocator usage, exception
// safety, and precondition checking.
//
// The central consistency check, `isConsistent`, verifies through the public
// interface that, for every position `i`, `getIndexOf(*nth(i)) == i` and
// `find(*nth(i)) == begin() + i`; it is applied after every operation in
// every test case.
//
// Primary Manipulators:
//  - `insert(const KEY&)`
//  - `clear`
//
// Basic Accessors:
//  - `size`, `nth`, `begin`, `end`, `find`, `getIndexOf`
//  - `get_allocator`, `hash_function`, `key_eq`, `capacity`
//
// Global Concerns:
//  - No memory is ever allocated from the global allocator.
//  - Any allocated memory is always from the object allocator.
//  - Injected exceptions are safely propagated during memory allocation.
//  - Precondition violations are detected in appropriate build modes.
// ----------------------------------------------------------------------------
// CREATORS
// [ 2] IndexSet();
// [ 2] explicit IndexSet(const allocator_type&);
// [ 2] explicit IndexSet(size_t capacity, const allocator_type& = {});
// [ 2] IndexSet(size_t, const HASH&, const allocator_type& = {});
// [ 2] IndexSet(size_t, const HASH&, const EQUAL&, const alloc& = {});
// [14] IndexSet(INPUT_ITERATOR, INPUT_ITERATOR, const alloc& = {});
// [14] IndexSet(II, II, size_t, const alloc& = {});
// [14] IndexSet(II, II, size_t, const HASH&, const alloc& = {});
// [14] IndexSet(II, II, size_t, const H&, const EQ&, const A& = {});
// [14] IndexSet(initializer_list<KEY>, const alloc& = {});
// [14] IndexSet(initializer_list<KEY>, size_t, const alloc& = {});
// [14] IndexSet(init_list<KEY>, size_t, const HASH&, const A& = {});
// [14] IndexSet(init_list<KEY>, size_t, const H&, const EQ&, const A&);
// [ 7] IndexSet(const IndexSet&, const allocator_type& = {});
// [11] IndexSet(MovableRef<IndexSet>);
// [11] IndexSet(MovableRef<IndexSet>, const allocator_type&);
// [ 2] ~IndexSet();
//
// MANIPULATORS
// [ 9] IndexSet& operator=(const IndexSet&);
// [12] IndexSet& operator=(MovableRef<IndexSet>);
// [14] IndexSet& operator=(initializer_list<KEY>);
// [ 2] void clear();
// [15] size_t erase(const KEY&);
// [15] const_iterator erase(const_iterator);
// [15] const_iterator erase(const_iterator, const_iterator);
// [ 2] pair<const_iterator, bool> insert(const KEY&);
// [13] pair<const_iterator, bool> insert(MovableRef<KEY>);
// [14] void insert(INPUT_ITERATOR, INPUT_ITERATOR);
// [14] void insert(initializer_list<KEY>);
// [17] void pop_back();
// [19] void reserve(size_t);
// [ 2] void reset();
// [15] size_t shiftRemove(const KEY&);
// [15] void shiftRemoveIndex(size_t);
// [18] void sort();
// [18] void sortBy(COMPARATOR);
// [17] void swapIndices(size_t, size_t);
// [16] size_t swapRemove(const KEY&);
// [16] void swapRemoveIndex(size_t);
// [17] void truncate(size_t);
// [ 8] void swap(IndexSet&);
//
// ACCESSORS
// [17] const KEY& back() const;
// [ 4] const_iterator begin() const;
// [ 4] size_t capacity() const;
// [ 4] const_iterator cbegin() const;
// [ 4] const_iterator cend() const;
// [ 4] bool contains(const KEY&) const;
// [ 4] size_t count(const KEY&) const;
// [ 4] bool empty() const;
// [ 4] const_iterator end() const;
// [ 4] const_iterator find(const KEY&) const;
// [17] const KEY& front() const;
// [ 4] size_t getIndexOf(const KEY&) const;
// [ 4] HASH hash_function() const;
// [ 4] EQUAL key_eq() const;
// [ 4] const_iterator nth(size_t) const;
// [ 4] size_t size() const;
// [ 4] allocator_type get_allocator() const;
// [ 5] ostream& print(ostream&, int level = 0, int spl = 4) const;
//
// FREE OPERATORS
// [ 6] bool operator==(const IndexSet&, const IndexSet&);
// [ 6] bool operator!=(const IndexSet&, const IndexSet&);
// [ 5] ostream& operator<<(ostream&, const IndexSet&);
//
// FREE FUNCTIONS
// [ 8] void swap(IndexSet&, IndexSet&);
// ----------------------------------------------------------------------------
// [ 1] BREATHING TEST
// [ 3] TESTING `gg` AND `ggg`
// [10] BDEX STREAMING: not applicable
// [19] CONCERN: growth and collisions preserve order and consistency
// [19] CONCERN: random operations agree with a reference model
// [20] CONCERN: move-only `KEY` types are supported
// [21] CONCERN: precondition violations are detected
// [22] CONCERN: `IndexSet` has the necessary type traits
// [23] USAGE EXAMPLE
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

typedef bsltf::TemplateTestFacility TTF;

// ============================================================================
//                  GLOBAL CLASSES/STRUCTS FOR TESTING
// ----------------------------------------------------------------------------

/// Return the allocator used for strings that are local to the test driver
/// (and are not under test), so that they use neither the global nor the
/// default allocator.
bslma::Allocator *scratchAllocator()
{
    return &bslma::MallocFreeAllocator::singleton();
}

                              // ==============
                              // class TestHash
                              // ==============

/// This class provides a hash functor for `bsltf` test types, computed from
/// the identifier of the object.  The hash value can be offset by a seed,
/// so that two functors can be distinguished.
template <class KEY>
class TestHash {

    // DATA
    bsl::size_t d_seed;  // added to the hash value

  public:
    // CREATORS

    /// Create a hash functor having the optionally specified `seed`.
    explicit TestHash(bsl::size_t seed = 0)
    : d_seed(seed)
    {
    }

    // ACCESSORS

    /// Return a hash value for the specified `key`.
    bsl::size_t operator()(const KEY& key) const
    {
        const bsls::Types::Uint64 h =
                 static_cast<bsls::Types::Uint64>(TTF::getIdentifier(key) + 1)
                                                  * 0x9E3779B97F4A7C15ULL;
        return static_cast<bsl::size_t>(h ^ (h >> 29)) + d_seed;
    }

    /// Return the seed of this functor.
    bsl::size_t seed() const
    {
        return d_seed;
    }
};

                            // ==================
                            // class ConstantHash
                            // ==================

/// This class provides a hash functor that returns the same, configurable
/// value for all keys, so as to force collisions.
template <class KEY>
class ConstantHash {

    // DATA
    bsl::size_t d_value;  // value returned for every key

  public:
    // CREATORS

    /// Create a functor that returns the optionally specified `value`.
    explicit ConstantHash(bsl::size_t value = 0)
    : d_value(value)
    {
    }

    // ACCESSORS

    /// Return the configured value.
    bsl::size_t operator()(const KEY&) const
    {
        return d_value;
    }
};

                             // ===============
                             // class TestEqual
                             // ===============

/// This class provides an equality functor for `bsltf` test types that
/// compares identifiers, and carries an identifier of its own so that two
/// functors can be distinguished.
template <class KEY>
class TestEqual {

    // DATA
    int d_id;  // identifier of this functor

  public:
    // CREATORS

    /// Create an equality functor having the optionally specified `id`.
    explicit TestEqual(int id = 0)
    : d_id(id)
    {
    }

    // ACCESSORS

    /// Return `true` if the specified `lhs` and `rhs` have the same
    /// identifier, and `false` otherwise.
    bool operator()(const KEY& lhs, const KEY& rhs) const
    {
        return TTF::getIdentifier(lhs) == TTF::getIdentifier(rhs);
    }

    /// Return the identifier of this functor.
    int id() const
    {
        return d_id;
    }
};

                              // ===========
                              // struct IdLess
                              // ===========

/// This class provides a comparator of set elements ordering them by their
/// identifiers, in ascending or descending order.
template <class VALUE_TYPE>
struct IdLess {

    // DATA
    bool d_descending;  // `true` to order in descending order

    // CREATORS

    /// Create a comparator ordering in ascending order unless the
    /// optionally specified `descending` is `true`.
    explicit IdLess(bool descending = false)
    : d_descending(descending)
    {
    }

    // ACCESSORS

    /// Return `true` if the specified `lhs` is ordered before the
    /// specified `rhs`.
    bool operator()(const VALUE_TYPE& lhs, const VALUE_TYPE& rhs) const
    {
        const int l = TTF::getIdentifier(lhs);
        const int r = TTF::getIdentifier(rhs);
        return d_descending ? r < l : l < r;
    }
};

                            // ==================
                            // struct IdModLess
                            // ==================

/// This class provides a comparator of set elements ordering them by their
/// identifier modulo 3, so that many elements are equivalent (used to verify
/// stability).
template <class VALUE_TYPE>
struct IdModLess {

    // ACCESSORS

    /// Return `true` if the specified `lhs` is ordered before the
    /// specified `rhs`.
    bool operator()(const VALUE_TYPE& lhs, const VALUE_TYPE& rhs) const
    {
        return TTF::getIdentifier(lhs) % 3 < TTF::getIdentifier(rhs) % 3;
    }
};

                             // ================
                             // class TestValues
                             // ================

/// This class holds an array of `KEY` objects having the identifiers of the
/// letters `A-Z` and `a-z`.
template <class KEY>
class TestValues {

  public:
    // PUBLIC TYPES
    enum { k_NUM_VALUES = 52 };

  private:
    // DATA
    bsls::ObjectBuffer<KEY> d_values[k_NUM_VALUES];  // values

    // NOT IMPLEMENTED
    TestValues(const TestValues&);
    TestValues& operator=(const TestValues&);

  public:
    // CLASS METHODS

    /// Return the index in the array of the specified letter `c`, or -1 if
    /// `c` is not a letter.
    static int indexOf(char c)
    {
        if ('A' <= c && c <= 'Z') {
            return c - 'A';                                           // RETURN
        }
        if ('a' <= c && c <= 'z') {
            return c - 'a' + 26;                                      // RETURN
        }
        return -1;
    }

    // CREATORS

    /// Create the values using the specified `allocator`.
    explicit TestValues(bslma::Allocator *allocator)
    {
        for (int i = 0; i < k_NUM_VALUES; ++i) {
            const int id = i < 26 ? 'A' + i : 'a' + i - 26;

            TTF::emplace(d_values[i].address(), id, allocator);
        }
    }

    /// Destroy this object.
    ~TestValues()
    {
        for (int i = 0; i < k_NUM_VALUES; ++i) {
            bslma::DestructionUtil::destroy(d_values[i].address());
        }
    }

    // ACCESSORS

    /// Return the value for the specified letter `c`.
    const KEY& operator[](char c) const
    {
        BSLS_ASSERT(0 <= indexOf(c));
        return d_values[indexOf(c)].object();
    }
};

                        // ===========================
                        // function template keyIdAt
                        // ===========================

/// Return the identifier of the element at the specified `index` of the
/// specified `object`.
template <class OBJ>
int keyIdAt(const OBJ& object, bsl::size_t index)
{
    return TTF::getIdentifier(object.begin()[index]);
}

                        // ==========================
                        // function template keysOf
                        // ==========================

/// Return a string holding, in order, the characters whose codes are the
/// identifiers of the keys of the specified `object`.
template <class OBJ>
bsl::string keysOf(const OBJ& object)
{
    bsl::string result(scratchAllocator());
    for (bsl::size_t i = 0; i < object.size(); ++i) {
        result.push_back(static_cast<char>(keyIdAt(object, i)));
    }
    return result;
}

                       // ===============================
                       // function template isConsistent
                       // ===============================

/// Return `true` if the index table of the specified `object` agrees with
/// its sequence of elements, as observed through the public interface, and
/// `false` otherwise.
template <class OBJ>
bool isConsistent(const OBJ& object)
{
    if (object.end() - object.begin() !=
                       static_cast<bsl::ptrdiff_t>(object.size())) {
        return false;                                                 // RETURN
    }
    if (object.empty() != (0 == object.size())) {
        return false;                                                 // RETURN
    }
    if (object.size() > object.capacity()) {
        return false;                                                 // RETURN
    }
    for (bsl::size_t i = 0; i < object.size(); ++i) {
        const typename OBJ::key_type& key = *object.nth(i);

        if (object.getIndexOf(key) != i
         || object.find(key)       != object.begin() + i
         || !object.contains(key)
         || 1 != object.count(key)) {
            return false;                                             // RETURN
        }
    }
    return true;
}

                         // =========================
                         // function template gg/ggg
                         // =========================

/// Configure the specified `object` according to the specified `spec`,
/// using the specified `values`, and return the index of the first invalid
/// character, or -1 if `spec` is valid.  A letter appends the
/// corresponding value with `insert`, and `~` calls `clear`.  If the
/// specified `verboseFlag` is `true`, report an invalid character.
template <class OBJ, class VALUES>
int ggg(OBJ *object, const char *spec, const VALUES& values, bool verboseFlag)
{
    for (int i = 0; spec[i]; ++i) {
        if ('~' == spec[i]) {
            object->clear();
        }
        else if (0 <= VALUES::indexOf(spec[i])) {
            object->insert(values[spec[i]]);
        }
        else {
            if (verboseFlag) {
                cout << "Error, bad character ('" << spec[i]
                     << "') in spec \"" << spec << "\" at position " << i
                     << '.' << endl;
            }
            return i;                                                 // RETURN
        }
    }
    return -1;
}

/// Return, by reference, the specified `object` with its value adjusted
/// according to the specified `spec` using the specified `values`.
template <class OBJ, class VALUES>
OBJ& gg(OBJ *object, const char *spec, const VALUES& values)
{
    ASSERTV(spec, ggg(object, spec, values, true) < 0);
    return *object;
}

                       // ===========================
                       // class ConsistencyProctor
                       // ===========================

/// This class verifies, on destruction, that a set remains consistent
/// (used to check the basic guarantee when an exception propagates).
template <class OBJ>
class ConsistencyProctor {

    // DATA
    const OBJ *d_object_p;  // object to verify
    int        d_line;      // line number for reporting

  public:
    // CREATORS

    /// Create a proctor verifying the specified `object`, reporting the
    /// specified `line`.
    ConsistencyProctor(const OBJ *object, int line)
    : d_object_p(object)
    , d_line(line)
    {
    }

    /// Verify the consistency of the object and destroy this proctor.
    ~ConsistencyProctor()
    {
        ASSERTV(d_line, isConsistent(*d_object_p));
    }
};

                         // ========================
                         // class UnchangedProctor
                         // ========================

/// This class verifies, unless released, that a set still has the value of
/// a copy taken at construction (used to check the strong guarantee when an
/// exception propagates).
template <class OBJ>
class UnchangedProctor {

    // DATA
    const OBJ               *d_object_p;  // object to verify, or 0 if
                                          // released

    bsls::ObjectBuffer<OBJ>  d_expected;  // expected value (a copy)

    int                      d_line;      // line number for reporting

    // NOT IMPLEMENTED
    UnchangedProctor(const UnchangedProctor&);
    UnchangedProctor& operator=(const UnchangedProctor&);

  public:
    // CREATORS

    /// Create a proctor verifying the specified `object` keeps its current
    /// value, reporting the specified `line`, and using the specified
    /// `allocator` for the copy.
    UnchangedProctor(const OBJ        *object,
                     int               line,
                     bslma::Allocator *allocator)
    : d_object_p(object)
    , d_line(line)
    {
        new (d_expected.buffer()) OBJ(*object, allocator);
    }

    /// Unless released, verify that the object is unchanged and
    /// consistent, and destroy this proctor.
    ~UnchangedProctor()
    {
        if (d_object_p) {
            ASSERTV(d_line, d_expected.object() == *d_object_p);
            ASSERTV(d_line, isConsistent(*d_object_p));
        }
        d_expected.object().~OBJ();
    }

    // MANIPULATORS

    /// Release this proctor.
    void release()
    {
        d_object_p = 0;
    }
};

// ============================================================================
//                          TEST DRIVER TEMPLATE
// ----------------------------------------------------------------------------

/// This class template provides the test cases that are run over many
/// element types.  The set under test has `KEY` of the (template parameter)
/// type `TYPE`.
template <class TYPE>
struct TestDriver {

    // TYPES
    typedef bdlc::IndexSet<TYPE, TestHash<TYPE>, TestEqual<TYPE> > Obj;
    typedef typename Obj::value_type                       ValueType;
    typedef TestValues<TYPE>                               Values;
    typedef typename Obj::iterator                         Iter;
    typedef typename Obj::const_iterator                   CIter;

    // TEST CASES

    /// Test primary manipulators.
    static void testCase2();

    /// Test copy constructor.
    static void testCase7();

    /// Test swap.
    static void testCase8();

    /// Test copy assignment.
    static void testCase9();

    /// Test move constructors.
    static void testCase11();

    /// Test move assignment.
    static void testCase12();

    /// Test move insertion.
    static void testCase13();

    /// Test shift removal.
    static void testCase15();

    /// Test swap removal.
    static void testCase16();

    /// Test `swapIndices`, `truncate`, `pop_back`, `front`, and `back`.
    static void testCase17();

    /// Test sorting.
    static void testCase18();
};

static const char *const SPECS[] = {
    "",
    "A",
    "AB",
    "BA",
    "ABC",
    "CAB",
    "ABCD",
    "DCBA",
    "ABCDE",
    "EDCBAFG",
    "ABCDEFGHIJKLMNOP",
    "ponmlkjihgfedcbaABCDEFGHIJKLMNOPQRSTUVWXYZqrstuvwxyz",
};
const int                NUM_SPECS =
                           static_cast<int>(sizeof SPECS / sizeof *SPECS);

template <class TYPE>
void TestDriver<TYPE>::testCase2()
{
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);
    bslma::TestAllocator         sa("scratch", veryVeryVeryVerbose);

    const Values V(&sa);

    if (verbose) printf("\tTesting constructors.\n");
    {
        {
            Obj mX;  const Obj& X = mX;
            ASSERT(&da == X.get_allocator().mechanism());
            ASSERT(0   == X.size());
            ASSERT(0   == X.capacity());
            ASSERT(0   == X.hash_function().seed());
            ASSERT(0   == X.key_eq().id());
            ASSERT(0   == da.numBlocksTotal());
        }
        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        {
            Obj mX(&oa);  const Obj& X = mX;
            ASSERT(&oa == X.get_allocator().mechanism());
            ASSERT(0   == X.size());
            ASSERT(0   == oa.numBlocksTotal());
        }
        {
            Obj mX(0, &oa);  const Obj& X = mX;
            ASSERT(&oa == X.get_allocator().mechanism());
            ASSERT(0   == X.capacity());
            ASSERT(0   == oa.numBlocksTotal());
        }
        {
            Obj mX(10, &oa);  const Obj& X = mX;
            ASSERT(10  <= X.capacity());
            ASSERT(0   == X.size());
            ASSERT(0   <  oa.numBlocksInUse());
        }
        ASSERT(0 == oa.numBlocksInUse());
        {
            Obj mX(10, TestHash<TYPE>(7), &oa);  const Obj& X = mX;
            ASSERT(10  <= X.capacity());
            ASSERT(7   == X.hash_function().seed());
            ASSERT(0   == X.key_eq().id());
        }
        {
            Obj        mX(0, TestHash<TYPE>(7), TestEqual<TYPE>(9), &oa);
            const Obj& X = mX;
            ASSERT(7   == X.hash_function().seed());
            ASSERT(9   == X.key_eq().id());
            ASSERT(&oa == X.get_allocator().mechanism());
        }
        ASSERT(0 == oa.numBlocksInUse());
        ASSERT(0 == da.numBlocksTotal());
    }

    if (verbose) printf("\tTesting `insert`, `clear`, and `reset`.\n");

    for (int ti = 0; ti < NUM_SPECS; ++ti) {
        const char *const SPEC = SPECS[ti];
        const bsl::size_t LENGTH = strlen(SPEC);

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        Obj mX(&oa);  const Obj& X = mX;

        for (bsl::size_t i = 0; i < LENGTH; ++i) {
            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                UnchangedProctor<Obj> proctor(&X, L_, &sa);

                bsl::pair<Iter, bool> rv = mX.insert(V[SPEC[i]]);

                proctor.release();

                ASSERTV(ti, i, rv.second);
                ASSERTV(ti, i, rv.first == X.begin() + i);
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(ti, i, i + 1 == X.size());
            ASSERTV(ti, i, isConsistent(X));
            ASSERTV(ti, i, SPEC[i] == keyIdAt(X, i));

            // Inserting an existing key has no effect and does not
            // allocate.

            bslma::TestAllocatorMonitor oam(&oa);

            bsl::pair<Iter, bool> rv = mX.insert(V[SPEC[0]]);

            ASSERTV(ti, i, !rv.second);
            ASSERTV(ti, i, rv.first == X.begin());
            ASSERTV(ti, i, i + 1 == X.size());
            ASSERTV(ti, i, oam.isTotalSame());
        }
        ASSERTV(ti, SPEC == keysOf(X));

        // `clear` retains memory.

        const bsl::size_t CAP = X.capacity();
        {
            bslma::TestAllocatorMonitor oam(&oa);
            mX.clear();
            ASSERTV(ti, 0   == X.size());
            ASSERTV(ti, CAP == X.capacity());
            ASSERTV(ti, isConsistent(X));
            ASSERTV(ti, oam.isInUseSame() || 0 == LENGTH
                                          || oam.isInUseDown());
        }

        // Reinsert after `clear`.

        gg(&mX, SPEC, V);
        ASSERTV(ti, SPEC == keysOf(X));
        ASSERTV(ti, isConsistent(X));

        // `reset` releases memory.

        mX.reset();
        ASSERTV(ti, 0 == X.size());
        ASSERTV(ti, 0 == X.capacity());
        ASSERTV(ti, 0 == oa.numBlocksInUse());

        gg(&mX, SPEC, V);
        ASSERTV(ti, SPEC == keysOf(X));
    }
    ASSERT(0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase7()
{
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);
    bslma::TestAllocator         sa("scratch", veryVeryVeryVerbose);

    const Values V(&sa);

    for (int ti = 0; ti < NUM_SPECS; ++ti) {
        const char *const SPEC = SPECS[ti];

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other",  veryVeryVeryVerbose);

        Obj        mX(0, TestHash<TYPE>(3), TestEqual<TYPE>(4), &oa);
        const Obj& X = gg(&mX, SPEC, V);

        {
            // Copy with the default allocator.

            const Obj Y(X);
            ASSERTV(ti, X == Y);
            ASSERTV(ti, &da == Y.get_allocator().mechanism());
            ASSERTV(ti, 3 == Y.hash_function().seed());
            ASSERTV(ti, 4 == Y.key_eq().id());
            ASSERTV(ti, isConsistent(Y));
        }
        {
            bslma::TestAllocatorMonitor oam(&oa);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(za) {
                const Obj Y(X, &za);
                ASSERTV(ti, X == Y);
                ASSERTV(ti, SPEC == keysOf(Y));
                ASSERTV(ti, &za == Y.get_allocator().mechanism());
                ASSERTV(ti, isConsistent(Y));
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(ti, oam.isTotalSame());
            ASSERTV(ti, 0 == za.numBlocksInUse());
        }
        ASSERTV(ti, SPEC == keysOf(X));
    }
}

template <class TYPE>
void TestDriver<TYPE>::testCase8()
{
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);
    bslma::TestAllocator         sa("scratch", veryVeryVeryVerbose);

    const Values V(&sa);

    for (int ti = 0; ti < NUM_SPECS; ++ti) {
        for (int tj = 0; tj < NUM_SPECS; ++tj) {
            const char *const SPEC1 = SPECS[ti];
            const char *const SPEC2 = SPECS[tj];

            bslma::TestAllocator oa("object", veryVeryVeryVerbose);
            bslma::TestAllocator za("other",  veryVeryVeryVerbose);

            {
                // Member and free `swap` with equal allocators.

                Obj        mX(0, TestHash<TYPE>(1), TestEqual<TYPE>(1), &oa);
                Obj        mY(0, TestHash<TYPE>(2), TestEqual<TYPE>(2), &oa);
                const Obj& X = gg(&mX, SPEC1, V);
                const Obj& Y = gg(&mY, SPEC2, V);

                bslma::TestAllocatorMonitor oam(&oa);

                mX.swap(mY);
                ASSERTV(ti, tj, SPEC2 == keysOf(X));
                ASSERTV(ti, tj, SPEC1 == keysOf(Y));
                ASSERTV(ti, tj, 2 == X.hash_function().seed());
                ASSERTV(ti, tj, 2 == X.key_eq().id());
                ASSERTV(ti, tj, isConsistent(X));
                ASSERTV(ti, tj, isConsistent(Y));

                swap(mX, mY);
                ASSERTV(ti, tj, SPEC1 == keysOf(X));
                ASSERTV(ti, tj, SPEC2 == keysOf(Y));
                ASSERTV(ti, tj, 1 == X.hash_function().seed());
                ASSERTV(ti, tj, oam.isTotalSame());

                // Self-swap (aliasing).

                mX.swap(mX);
                ASSERTV(ti, tj, SPEC1 == keysOf(X));
                swap(mX, mX);
                ASSERTV(ti, tj, SPEC1 == keysOf(X));
                ASSERTV(ti, tj, isConsistent(X));
            }
            {
                // Free `swap` with different allocators.

                Obj mX(&oa);  const Obj& X = gg(&mX, SPEC1, V);
                Obj mY(&za);  const Obj& Y = gg(&mY, SPEC2, V);

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    UnchangedProctor<Obj> px(&X, L_, &sa);
                    UnchangedProctor<Obj> py(&Y, L_, &sa);

                    swap(mX, mY);

                    px.release();
                    py.release();
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                ASSERTV(ti, tj, SPEC2 == keysOf(X));
                ASSERTV(ti, tj, SPEC1 == keysOf(Y));
                ASSERTV(ti, tj, &oa == X.get_allocator().mechanism());
                ASSERTV(ti, tj, &za == Y.get_allocator().mechanism());
                ASSERTV(ti, tj, isConsistent(X));
                ASSERTV(ti, tj, isConsistent(Y));
            }
            ASSERTV(ti, tj, 0 == oa.numBlocksInUse());
            ASSERTV(ti, tj, 0 == za.numBlocksInUse());
        }
    }
    ASSERT(0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase9()
{
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);
    bslma::TestAllocator         sa("scratch", veryVeryVeryVerbose);

    const Values V(&sa);

    for (int ti = 0; ti < NUM_SPECS; ++ti) {
        for (int tj = 0; tj < NUM_SPECS; ++tj) {
            const char *const SPEC1 = SPECS[ti];
            const char *const SPEC2 = SPECS[tj];

            bslma::TestAllocator oa("object", veryVeryVeryVerbose);
            bslma::TestAllocator za("other",  veryVeryVeryVerbose);

            Obj        mX(0, TestHash<TYPE>(1), TestEqual<TYPE>(1), &oa);
            const Obj& X = gg(&mX, SPEC1, V);

            Obj        mZ(0, TestHash<TYPE>(2), TestEqual<TYPE>(2), &za);
            const Obj& Z = gg(&mZ, SPEC2, V);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                UnchangedProctor<Obj> proctor(&X, L_, &sa);

                Obj *mR = &(mX = Z);

                proctor.release();

                ASSERTV(ti, tj, mR == &mX);
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(ti, tj, Z == X);
            ASSERTV(ti, tj, SPEC2 == keysOf(X));
            ASSERTV(ti, tj, SPEC2 == keysOf(Z));
            ASSERTV(ti, tj, 2 == X.hash_function().seed());
            ASSERTV(ti, tj, 2 == X.key_eq().id());
            ASSERTV(ti, tj, &oa == X.get_allocator().mechanism());
            ASSERTV(ti, tj, isConsistent(X));

            // Self-assignment (aliasing).

            bslma::TestAllocatorMonitor oam(&oa);

            mX = X;
            ASSERTV(ti, tj, SPEC2 == keysOf(X));
            ASSERTV(ti, tj, isConsistent(X));
            ASSERTV(ti, tj, oam.isTotalSame());
        }
    }
    ASSERT(0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase11()
{
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);
    bslma::TestAllocator         sa("scratch", veryVeryVeryVerbose);

    const Values V(&sa);

    for (int ti = 0; ti < NUM_SPECS; ++ti) {
        const char *const SPEC = SPECS[ti];

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other",  veryVeryVeryVerbose);

        {
            // Move construction (no allocator) steals the contents.

            Obj mX(0, TestHash<TYPE>(5), TestEqual<TYPE>(6), &oa);
            gg(&mX, SPEC, V);

            bslma::TestAllocatorMonitor oam(&oa);

            const Obj Y(bslmf::MovableRefUtil::move(mX));

            ASSERTV(ti, SPEC == keysOf(Y));
            ASSERTV(ti, &oa == Y.get_allocator().mechanism());
            ASSERTV(ti, 5 == Y.hash_function().seed());
            ASSERTV(ti, 6 == Y.key_eq().id());
            ASSERTV(ti, isConsistent(Y));
            ASSERTV(ti, isConsistent(mX));
            ASSERTV(ti, 0 == mX.size());
            ASSERTV(ti, oam.isTotalSame());

            // The moved-from object is usable.

            gg(&mX, SPEC, V);
            ASSERTV(ti, SPEC == keysOf(mX));
        }
        {
            // Extended move construction with the same allocator.

            Obj mX(&oa);  gg(&mX, SPEC, V);

            bslma::TestAllocatorMonitor oam(&oa);

            const Obj Y(bslmf::MovableRefUtil::move(mX), &oa);

            ASSERTV(ti, SPEC == keysOf(Y));
            ASSERTV(ti, 0 == mX.size());
            ASSERTV(ti, oam.isTotalSame());
            ASSERTV(ti, isConsistent(Y));
        }
        {
            // Extended move construction with a different allocator moves
            // each element, and leaves the source empty (also if an
            // exception is thrown).

            Obj mX(&oa);  const Obj& X = mX;

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(za) {
                {
                    ConsistencyProctor<Obj> proctor(&X, L_);

                    if (keysOf(X) != SPEC) {
                        mX.clear();
                        gg(&mX, SPEC, V);
                    }
                }

                {
                    ConsistencyProctor<Obj> proctor(&X, L_);

                    const Obj Y(bslmf::MovableRefUtil::move(mX), &za);

                    ASSERTV(ti, SPEC == keysOf(Y));
                    ASSERTV(ti, &za == Y.get_allocator().mechanism());
                    ASSERTV(ti, isConsistent(Y));
                }
                ASSERTV(ti, X.empty());
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(ti, X.empty());
            ASSERTV(ti, isConsistent(X));
        }
        ASSERTV(ti, 0 == oa.numBlocksInUse());
        ASSERTV(ti, 0 == za.numBlocksInUse());
    }
    ASSERT(0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase12()
{
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);
    bslma::TestAllocator         sa("scratch", veryVeryVeryVerbose);

    const Values V(&sa);

    for (int ti = 0; ti < NUM_SPECS; ++ti) {
        for (int tj = 0; tj < NUM_SPECS; ++tj) {
            const char *const SPEC1 = SPECS[ti];
            const char *const SPEC2 = SPECS[tj];

            bslma::TestAllocator oa("object", veryVeryVeryVerbose);
            bslma::TestAllocator za("other",  veryVeryVeryVerbose);

            {
                // Same allocator: contents are moved.

                Obj mX(&oa);  const Obj& X = gg(&mX, SPEC1, V);
                Obj mZ(0, TestHash<TYPE>(2), TestEqual<TYPE>(2), &oa);
                gg(&mZ, SPEC2, V);

                Obj *mR = &(mX = bslmf::MovableRefUtil::move(mZ));

                ASSERTV(ti, tj, mR == &mX);
                ASSERTV(ti, tj, SPEC2 == keysOf(X));
                ASSERTV(ti, tj, 2 == X.hash_function().seed());
                ASSERTV(ti, tj, 0 == mZ.size());
                ASSERTV(ti, tj, isConsistent(X));
                ASSERTV(ti, tj, isConsistent(mZ));

                // Self-move-assignment (aliasing) has no effect.

                mX = bslmf::MovableRefUtil::move(mX);
                ASSERTV(ti, tj, SPEC2 == keysOf(X));
            }
            {
                // Different allocators: each element is moved, and the
                // source is left empty.  If an exception is thrown, the
                // target is unchanged and the source is left empty.

                Obj mX(&oa);  const Obj& X = gg(&mX, SPEC1, V);
                Obj mZ(&za);  const Obj& Z = mZ;

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    if (keysOf(Z) != SPEC2) {
                        mZ.clear();
                        gg(&mZ, SPEC2, V);
                    }

                    UnchangedProctor<Obj>   proctor(&X, L_, &sa);
                    ConsistencyProctor<Obj> zProctor(&Z, L_);

                    mX = bslmf::MovableRefUtil::move(mZ);

                    proctor.release();
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                ASSERTV(ti, tj, SPEC2 == keysOf(X));
                ASSERTV(ti, tj, Z.empty());
                ASSERTV(ti, tj, &oa == X.get_allocator().mechanism());
                ASSERTV(ti, tj, isConsistent(X));
            }
            ASSERTV(ti, tj, 0 == oa.numBlocksInUse());
            ASSERTV(ti, tj, 0 == za.numBlocksInUse());
        }
    }
    ASSERT(0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase13()
{
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);
    bslma::TestAllocator         sa("scratch", veryVeryVeryVerbose);

    const Values V(&sa);

    const char *const SPEC = "ABCDEFGHIJ";

    if (verbose) printf("\tTesting `insert(MovableRef<KEY>)`.\n");
    {
        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        Obj mX(&oa);  const Obj& X = gg(&mX, SPEC, V);

        for (char c = 'A'; c <= 'Z'; ++c) {
            const bsl::size_t SIZE = X.size();

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                UnchangedProctor<Obj> proctor(&X, L_, &sa);

                bsls::ObjectBuffer<TYPE> buffer;
                TTF::emplace(buffer.address(), c, &sa);
                bslma::DestructorGuard<TYPE> guard(buffer.address());

                bsl::pair<Iter, bool> rv = mX.insert(
                                bslmf::MovableRefUtil::move(buffer.object()));

                proctor.release();

                if (c < 'K') {
                    // Existing key: no effect.

                    ASSERTV(c, !rv.second);
                    ASSERTV(c, rv.first == X.begin() + (c - 'A'));
                }
                else {
                    ASSERTV(c, rv.second);
                    ASSERTV(c, rv.first == X.end() - 1);
                }
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(c, isConsistent(X));
            ASSERTV(c, c == keyIdAt(X, c - 'A'));
            ASSERTV(c, (c < 'K' ? SIZE : SIZE + 1) == X.size());
        }
        ASSERT(26 == X.size());
    }

    if (verbose) printf("\tTesting aliasing.\n");
    {
        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        // Inserting an element of the set into itself has no effect, also
        // when the set is at capacity.

        Obj mX(&oa);  const Obj& X = mX;
        while (X.size() < X.capacity() || X.empty()) {
            mX.insert(V[static_cast<char>('A' + X.size())]);
        }
        const bsl::size_t SIZE = X.size();

        bslma::TestAllocatorMonitor oam(&oa);

        for (bsl::size_t i = 0; i < SIZE; ++i) {
            bsl::pair<Iter, bool> rv = mX.insert(X.nth(i)[0]);
            ASSERTV(i, !rv.second);
            ASSERTV(i, rv.first == X.begin() + i);
        }
        ASSERT(SIZE == X.size());
        ASSERT(oam.isTotalSame());
        ASSERT(isConsistent(X));
    }
    ASSERT(0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase15()
{
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);
    bslma::TestAllocator         sa("scratch", veryVeryVeryVerbose);

    const Values V(&sa);

    static const struct {
        int         d_line;      // source line
        const char *d_spec;      // initial value
        char        d_key;       // key to remove
        int         d_removed;   // expected return value
        const char *d_expected;  // expected keys afterwards
    } DATA[] = {
        { L_, "",       'A', 0, ""      },
        { L_, "A",      'A', 1, ""      },
        { L_, "A",      'B', 0, "A"     },
        { L_, "AB",     'A', 1, "B"     },
        { L_, "AB",     'B', 1, "A"     },
        { L_, "ABC",    'B', 1, "AC"    },
        { L_, "ABCDE",  'A', 1, "BCDE"  },
        { L_, "ABCDE",  'C', 1, "ABDE"  },
        { L_, "ABCDE",  'E', 1, "ABCD"  },
        { L_, "ABCDE",  'Z', 0, "ABCDE" },
        { L_, "EDCBAFGHIJKLMNOPQRSTUVWXYZ", 'A', 1,
                                            "EDCBFGHIJKLMNOPQRSTUVWXYZ" },
    };
    const int NUM_DATA = static_cast<int>(sizeof DATA / sizeof *DATA);

    for (int ti = 0; ti < NUM_DATA; ++ti) {
        const int         LINE     = DATA[ti].d_line;
        const char *const SPEC     = DATA[ti].d_spec;
        const char        KEY      = DATA[ti].d_key;
        const int         REMOVED  = DATA[ti].d_removed;
        const char *const EXPECTED = DATA[ti].d_expected;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        // `shiftRemove(key)`, with exception injection (basic guarantee).
        {
            Obj mX(&oa);  const Obj& X = gg(&mX, SPEC, V);

            bsl::size_t rv = 99;
            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                if (veryVeryVerbose) { T_ T_ P(keysOf(X)) }

                ConsistencyProctor<Obj> proctor(&X, LINE);

                if (keysOf(X) != SPEC) {
                    // A previous attempt lost elements; start over.

                    mX.clear();
                    const bsls::Types::Int64 limit = oa.allocationLimit();
                    oa.setAllocationLimit(-1);
                    gg(&mX, SPEC, V);
                    oa.setAllocationLimit(limit);
                }
                rv = mX.shiftRemove(V[KEY]);
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(LINE, REMOVED == static_cast<int>(rv));
            ASSERTV(LINE, EXPECTED == keysOf(X));
            ASSERTV(LINE, isConsistent(X));
        }

        // `erase(key)`
        {
            Obj mX(&oa);  const Obj& X = gg(&mX, SPEC, V);

            ASSERTV(LINE, REMOVED == static_cast<int>(mX.erase(V[KEY])));
            ASSERTV(LINE, EXPECTED == keysOf(X));
            ASSERTV(LINE, isConsistent(X));
        }

        if (!REMOVED) {
            continue;
        }

        const bsl::size_t INDEX = strchr(SPEC, KEY) - SPEC;

        // `shiftRemoveIndex`
        {
            Obj mX(&oa);  const Obj& X = gg(&mX, SPEC, V);

            mX.shiftRemoveIndex(INDEX);
            ASSERTV(LINE, EXPECTED == keysOf(X));
            ASSERTV(LINE, isConsistent(X));
        }

        // `erase(const_iterator)`
        {
            Obj mX(&oa);  const Obj& X = gg(&mX, SPEC, V);

            Iter it = mX.erase(X.begin() + INDEX);
            ASSERTV(LINE, it == X.begin() + INDEX);
            ASSERTV(LINE, EXPECTED == keysOf(X));
            ASSERTV(LINE, isConsistent(X));
        }
    }

    if (verbose) printf("\tTesting `erase(const_iterator, const_iterator)`."
                        "\n");
    {
        const char *const SPEC = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
        const int         LEN  = static_cast<int>(strlen(SPEC));

        for (int first = 0; first <= LEN; first += 3) {
            for (int last = first; last <= LEN; last += 2) {
                bslma::TestAllocator oa("object", veryVeryVeryVerbose);

                Obj mX(&oa);  const Obj& X = gg(&mX, SPEC, V);

                bsl::string expected(SPEC, scratchAllocator());
                expected.erase(first, last - first);

                Iter it = mX.erase(X.begin() + first, X.begin() + last);

                ASSERTV(first, last, it == X.begin() + first);
                ASSERTV(first, last, expected == keysOf(X));
                ASSERTV(first, last, isConsistent(X));

                // The set remains usable: reinsert removed keys at the end.

                for (int i = first; i < last; ++i) {
                    mX.insert(V[SPEC[i]]);
                }
                ASSERTV(first, last, LEN == static_cast<int>(X.size()));
                ASSERTV(first, last, isConsistent(X));
            }
        }
    }
    ASSERT(0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase16()
{
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);
    bslma::TestAllocator         sa("scratch", veryVeryVeryVerbose);

    const Values V(&sa);

    static const struct {
        int         d_line;      // source line
        const char *d_spec;      // initial value
        char        d_key;       // key to remove
        int         d_removed;   // expected return value
        const char *d_expected;  // expected keys afterwards
    } DATA[] = {
        { L_, "",       'A', 0, ""      },
        { L_, "A",      'A', 1, ""      },   // only entry
        { L_, "A",      'B', 0, "A"     },
        { L_, "AB",     'A', 1, "B"     },   // first entry
        { L_, "AB",     'B', 1, "A"     },   // last entry
        { L_, "ABC",    'A', 1, "CB"    },
        { L_, "ABC",    'B', 1, "AC"    },
        { L_, "ABC",    'C', 1, "AB"    },
        { L_, "ABCDE",  'B', 1, "AECD"  },
        { L_, "ABCDE",  'Z', 0, "ABCDE" },
        { L_, "ABCDEFGHIJKLMNOPQRSTUVWXYZ", 'A', 1,
                                            "ZBCDEFGHIJKLMNOPQRSTUVWXY" },
    };
    const int NUM_DATA = static_cast<int>(sizeof DATA / sizeof *DATA);

    for (int ti = 0; ti < NUM_DATA; ++ti) {
        const int         LINE     = DATA[ti].d_line;
        const char *const SPEC     = DATA[ti].d_spec;
        const char        KEY      = DATA[ti].d_key;
        const int         REMOVED  = DATA[ti].d_removed;
        const char *const EXPECTED = DATA[ti].d_expected;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        {
            Obj mX(&oa);  const Obj& X = gg(&mX, SPEC, V);

            bsl::size_t rv = 99;
            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                ConsistencyProctor<Obj> proctor(&X, LINE);

                if (keysOf(X) != SPEC) {
                    // A previous attempt lost elements; start over.

                    mX.clear();
                    const bsls::Types::Int64 limit = oa.allocationLimit();
                    oa.setAllocationLimit(-1);
                    gg(&mX, SPEC, V);
                    oa.setAllocationLimit(limit);
                }
                rv = mX.swapRemove(V[KEY]);
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(LINE, REMOVED == static_cast<int>(rv));
            ASSERTV(LINE, EXPECTED, keysOf(X), EXPECTED == keysOf(X));
            ASSERTV(LINE, isConsistent(X));
        }

        if (!REMOVED) {
            continue;
        }

        const bsl::size_t INDEX = strchr(SPEC, KEY) - SPEC;
        {
            Obj mX(&oa);  const Obj& X = gg(&mX, SPEC, V);

            mX.swapRemoveIndex(INDEX);
            ASSERTV(LINE, EXPECTED == keysOf(X));
            ASSERTV(LINE, isConsistent(X));

            // Removing every remaining element, always the first, leaves
            // an empty, consistent set.

            while (!X.empty()) {
                mX.swapRemoveIndex(0);
                ASSERTV(LINE, isConsistent(X));
            }
        }
    }
    ASSERT(0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase17()
{
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);
    bslma::TestAllocator         sa("scratch", veryVeryVeryVerbose);

    const Values V(&sa);

    if (verbose) printf("\tTesting `swapIndices`.\n");
    {
        const char *const SPEC = "ABCDEFGH";
        const int         LEN  = static_cast<int>(strlen(SPEC));

        for (int i = 0; i < LEN; ++i) {
            for (int j = 0; j < LEN; ++j) {
                bslma::TestAllocator oa("object", veryVeryVeryVerbose);

                Obj mX(&oa);  const Obj& X = gg(&mX, SPEC, V);

                bsl::string expected(SPEC, scratchAllocator());
                using bsl::swap;
                swap(expected[i], expected[j]);

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    ConsistencyProctor<Obj> proctor(&X, L_);

                    if (keysOf(X) != SPEC) {
                        mX.clear();
                        const bsls::Types::Int64 limit = oa.allocationLimit();
                        oa.setAllocationLimit(-1);
                        gg(&mX, SPEC, V);
                        oa.setAllocationLimit(limit);
                    }
                    mX.swapIndices(i, j);
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                ASSERTV(i, j, expected == keysOf(X));
                ASSERTV(i, j, isConsistent(X));
            }
        }
    }

    if (verbose) printf("\tTesting `truncate`.\n");
    {
        const char *const SPEC = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
        const int         LEN  = static_cast<int>(strlen(SPEC));

        for (int n = 0; n <= LEN + 2; ++n) {
            bslma::TestAllocator oa("object", veryVeryVeryVerbose);

            Obj mX(&oa);  const Obj& X = gg(&mX, SPEC, V);

            bslma::TestAllocatorMonitor oam(&oa);

            mX.truncate(n);

            const int EXP = n < LEN ? n : LEN;
            ASSERTV(n, EXP == static_cast<int>(X.size()));
            ASSERTV(n,
                    bsl::string(SPEC, EXP, scratchAllocator()) == keysOf(X));
            ASSERTV(n, isConsistent(X));
            ASSERTV(n, oam.isTotalSame());

            // Removed keys can be inserted again.

            gg(&mX, SPEC, V);
            ASSERTV(n, SPEC == keysOf(X));
            ASSERTV(n, isConsistent(X));
        }
    }

    if (verbose) printf("\tTesting `pop_back`, `front`, and `back`.\n");
    {
        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        const char *const SPEC = "ABCDEFGHIJ";

        Obj mX(&oa);  const Obj& X = gg(&mX, SPEC, V);

        for (int n = static_cast<int>(strlen(SPEC)); n > 0; --n) {
            ASSERTV(n, 'A'         == TTF::getIdentifier(X.front()));
            ASSERTV(n, SPEC[n - 1] == TTF::getIdentifier(X.back()));
            ASSERTV(n, &X.front()  == X.begin());
            ASSERTV(n, &X.back()   == X.end() - 1);

            mX.pop_back();

            ASSERTV(n, n - 1 == static_cast<int>(X.size()));
            ASSERTV(n, isConsistent(X));
            ASSERTV(n, !X.contains(V[SPEC[n - 1]]));
        }
        ASSERT(X.empty());
    }
    ASSERT(0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase18()
{
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);
    bslma::TestAllocator         sa("scratch", veryVeryVeryVerbose);

    const Values V(&sa);

    static const struct {
        int         d_line;        // source line
        const char *d_spec;        // initial value
        const char *d_ascending;   // expected after ascending sort
    } DATA[] = {
        { L_, "",           ""           },
        { L_, "A",          "A"          },
        { L_, "BA",         "AB"         },
        { L_, "ABC",        "ABC"        },
        { L_, "CBA",        "ABC"        },
        { L_, "DBCAE",      "ABCDE"      },
        { L_, "zyxABCabcZ", "ABCZabcxyz" },
        { L_, "ponmlkjihgfedcbaABCDEFGHIJKLMNOPQRSTUVWXYZqrstuvwxyz",
              "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz" },
    };
    const int NUM_DATA = static_cast<int>(sizeof DATA / sizeof *DATA);

    for (int ti = 0; ti < NUM_DATA; ++ti) {
        const int         LINE = DATA[ti].d_line;
        const char *const SPEC = DATA[ti].d_spec;
        const char *const ASC  = DATA[ti].d_ascending;

        bsl::string desc(ASC, scratchAllocator());
        bsl::reverse(desc.begin(), desc.end());

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        {
            Obj mX(&oa);  const Obj& X = gg(&mX, SPEC, V);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                ConsistencyProctor<Obj> proctor(&X, LINE);

                if (keysOf(X) != SPEC) {
                    mX.clear();
                    const bsls::Types::Int64 limit = oa.allocationLimit();
                    oa.setAllocationLimit(-1);
                    gg(&mX, SPEC, V);
                    oa.setAllocationLimit(limit);
                }
                mX.sortBy(IdLess<ValueType>());
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(LINE, ASC == keysOf(X));
            ASSERTV(LINE, isConsistent(X));
            mX.sortBy(IdLess<ValueType>(true));
            ASSERTV(LINE, desc == keysOf(X));
            ASSERTV(LINE, isConsistent(X));
        }
        ASSERTV(LINE, 0 == oa.numBlocksInUse());
    }

    if (verbose) printf("\tTesting stability of `sortBy`.\n");
    {
        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        const char *const SPEC = "JIHGFEDCBA";

        Obj mX(&oa);  const Obj& X = gg(&mX, SPEC, V);

        mX.sortBy(IdModLess<ValueType>());

        // Equivalent elements keep their relative order.

        bsl::string expected(scratchAllocator());
        for (int r = 0; r < 3; ++r) {
            for (const char *p = SPEC; *p; ++p) {
                if (*p % 3 == r) {
                    expected.push_back(*p);
                }
            }
        }
        ASSERTV(expected, keysOf(X), expected == keysOf(X));
        ASSERT(isConsistent(X));
    }
    ASSERT(0 == da.numBlocksTotal());
}

// ============================================================================
//                        BENCHMARK SUPPORT (CASE -1)
// ----------------------------------------------------------------------------

/// Return the next value of a SplitMix64 sequence whose state is held in
/// the specified `state`.
bsls::Types::Uint64 nextRandom64(bsls::Types::Uint64 *state)
{
    bsls::Types::Uint64 z = (*state += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

/// Load into the specified `key` a benchmark key made from the specified
/// `value`.
void loadBenchKey(bsls::Types::Uint64 *key, bsls::Types::Uint64 value)
{
    *key = value;
}

/// Load into the specified `key` a benchmark key made from the specified
/// `value`.
void loadBenchKey(bsl::string *key, bsls::Types::Uint64 value)
{
    char buffer[32];
    snprintf(buffer,
             sizeof buffer,
             "key-%016llx",
             static_cast<unsigned long long>(value));
    key->assign(buffer);
}

/// Return a value read from the specified `key`, used to keep the compiler
/// from optimizing away the reads of benchmark loops.
bsls::Types::Uint64 benchValue(bsls::Types::Uint64 key)
{
    return key;
}

/// Return a value read from the specified `key`, used to keep the compiler
/// from optimizing away the reads of benchmark loops.
bsls::Types::Uint64 benchValue(const bsl::string& key)
{
    return key.size();
}

/// Return the elapsed time of the specified `timer` divided by the
/// specified `count`, in nanoseconds.
double nsPer(const bsls::Stopwatch& timer, bsls::Types::Uint64 count)
{
    return timer.elapsedTime() * 1e9 / static_cast<double>(count);
}

/// Time inserting the specified `keys` into the specified `set`, finding
/// the specified `queries` and `absent` keys, iterating over the set, and
/// erasing the keys (with the specified `erase` function), accumulating the
/// elapsed times into the specified `timers` (insert, hit, miss, iterate,
/// erase) and a checksum into the specified `sum`.  Time lookups only if
/// the specified `lookups` is `true`.  Do nothing if `keys` is empty.
template <class SET, class KEY, class ERASE>
void timeSet(SET                     *set,
             const bsl::vector<KEY>&  keys,
             const bsl::vector<KEY>&  queries,
             const bsl::vector<KEY>&  absent,
             ERASE                    erase,
             bool                     lookups,
             bsls::Stopwatch         *timers,
             bsls::Types::Uint64     *sum)
{
    typedef bsls::Types::Uint64 Uint64;

    const Uint64 k_NUM_OPS = 4000000;
    const Uint64 n         = keys.size();
    const Uint64 mask      = queries.size() - 1;

    if (0 == n) {
        return;                                                       // RETURN
    }

    timers[0].start();
    for (Uint64 i = 0; i < n; ++i) {
        set->insert(keys[i]);
    }
    timers[0].stop();

    if (lookups) {
        timers[1].start();
        for (Uint64 i = 0; i < k_NUM_OPS; ++i) {
            *sum += set->find(queries[i & mask]) != set->end();
        }
        timers[1].stop();

        timers[2].start();
        for (Uint64 i = 0; i < k_NUM_OPS; ++i) {
            *sum += set->find(absent[i % n]) == set->end();
        }
        timers[2].stop();
    }

    const Uint64 iterReps = (4000000 + n - 1) / n;
    timers[3].start();
    for (Uint64 k = 0; k < iterReps; ++k) {
        for (typename SET::const_iterator it = set->begin();
             it != set->end();
             ++it) {
            *sum += benchValue(*it);
        }
    }
    timers[3].stop();

    timers[4].start();
    for (Uint64 i = 0; i < n; ++i) {
        *sum += erase(set, keys[i]);
    }
    timers[4].stop();
}

/// Erase the specified `key` from the specified `set` with `swapRemove`,
/// and return the number of elements removed.
template <class SET, class KEY>
bsl::size_t swapRemoveKey(SET *set, const KEY& key)
{
    return set->swapRemove(key);
}

/// Erase the specified `key` from the specified `set` with `erase`, and
/// return the number of elements removed.
template <class SET, class KEY>
bsl::size_t eraseKey(SET *set, const KEY& key)
{
    return set->erase(key);
}

/// Return the number of bytes allocated by a set of the (template
/// parameter) type `SET` holding the specified `keys`.
template <class SET, class KEY>
double bytesPerKey(const bsl::vector<KEY>& keys)
{
    bslma::TestAllocator ta("bench", false);
    SET                  set(&ta);
    for (bsl::size_t i = 0; i < keys.size(); ++i) {
        set.insert(keys[i]);
    }
    return static_cast<double>(ta.numBytesInUse())
         / static_cast<double>(keys.size());
}

/// Benchmark `bdlc::IndexSet` against `bsl::unordered_set` and
/// `bdlc::LinkedHashSet` with the specified `numKeys` keys of the (template
/// parameter) `KEY` type, labelled with the specified `keyName`, and print
/// one line per measurement.
template <class KEY>
void benchmark(const char *keyName, bsls::Types::Uint64 numKeys)
{
    typedef bsls::Types::Uint64           Uint64;
    typedef bdlc::IndexSet<KEY>           IndexSet;
    typedef bsl::unordered_set<KEY>       UnorderedSet;
    typedef bdlc::LinkedHashSet<KEY>      LinkedSet;

    bslma::NewDeleteAllocator nda;

    const Uint64 k_NUM_OPS = 4000000;
    const Uint64 reps      = numKeys >= 1000000
                             ? 1
                             : (2000000 + numKeys - 1) / numKeys;

    bsl::vector<KEY>    keys(&nda);
    bsl::vector<KEY>    absent(&nda);
    bsl::vector<KEY>    queries(&nda);
    bsl::vector<Uint64> positions(&nda);
    Uint64              state = numKeys * 13 + 5;
    for (Uint64 i = 0; i < numKeys; ++i) {
        KEY key;
        loadBenchKey(&key, nextRandom64(&state));
        keys.push_back(key);
        loadBenchKey(&key, nextRandom64(&state));
        absent.push_back(key);
    }
    for (Uint64 i = 0; i < (1u << 20); ++i) {
        queries.push_back(keys[nextRandom64(&state) % numKeys]);
        positions.push_back(nextRandom64(&state) % numKeys);
    }

    bsls::Stopwatch tI[5], tU[5], tL[5], tIn;
    Uint64          sum = 0;

    for (Uint64 r = 0; r < reps; ++r) {
        IndexSet     is(&nda);
        UnorderedSet us(&nda);
        LinkedSet    ls(&nda);

        timeSet(&is, keys, queries, absent,
                &swapRemoveKey<IndexSet, KEY>, 0 == r, tI, &sum);
        timeSet(&us, keys, queries, absent,
                &eraseKey<UnorderedSet, KEY>, 0 == r, tU, &sum);
        timeSet(&ls, keys, queries, absent,
                &eraseKey<LinkedSet, KEY>, 0 == r, tL, &sum);
    }
    {
        IndexSet is(keys.begin(), keys.end(), &nda);

        tIn.start();
        for (Uint64 i = 0; i < k_NUM_OPS; ++i) {
            sum += benchValue(*is.nth(positions[i & ((1u << 20) - 1)]));
        }
        tIn.stop();
    }

    const Uint64 NR = numKeys * reps;
    const Uint64 NI = NR * ((4000000 + numKeys - 1) / numKeys);
    printf("%-6s n=%-8llu (ns/op)   IndexSet unordered   Linked\n",
           keyName,
           static_cast<unsigned long long>(numKeys));
    printf("  insert               %8.1f %8.1f %8.1f\n",
           nsPer(tI[0], NR), nsPer(tU[0], NR), nsPer(tL[0], NR));
    printf("  find hit             %8.1f %8.1f %8.1f\n",
           nsPer(tI[1], k_NUM_OPS), nsPer(tU[1], k_NUM_OPS),
           nsPer(tL[1], k_NUM_OPS));
    printf("  find miss            %8.1f %8.1f %8.1f\n",
           nsPer(tI[2], k_NUM_OPS), nsPer(tU[2], k_NUM_OPS),
           nsPer(tL[2], k_NUM_OPS));
    printf("  nth (random index)   %8.1f        -        -\n",
           nsPer(tIn, k_NUM_OPS));
    printf("  iterate (per elem)   %8.2f %8.2f %8.2f\n",
           nsPer(tI[3], NI), nsPer(tU[3], NI), nsPer(tL[3], NI));
    printf("  erase (swapRemove)   %8.1f %8.1f %8.1f\n",
           nsPer(tI[4], NR), nsPer(tU[4], NR), nsPer(tL[4], NR));
    printf("  bytes/key            %8.1f %8.1f %8.1f\n",
           bytesPerKey<IndexSet>(keys),
           bytesPerKey<UnorderedSet>(keys),
           bytesPerKey<LinkedSet>(keys));
    if (veryVerbose) {
        P(sum)
    }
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
      case 23: {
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

///Example 1: Maintaining a List of Recently Opened Files
/// - - - - - - - - - - - - - - - - - - - - - - - - - - -
// Suppose an editor keeps a list of the files a user has opened, without
// duplicates, in the order in which they were first opened, and must be able
// to display the list by position.
//
// First, we define the type of the list, and create an object:
// ```
    typedef bdlc::IndexSet<bsl::string> FileList;

    bslma::TestAllocator oa("object", veryVeryVeryVerbose);

    FileList files(&oa);
// ```
// Then, we record each opened file.  Opening a file a second time does not
// change the list:
// ```
    ASSERT(true  == files.insert("main.cpp").second);
    ASSERT(true  == files.insert("util.h").second);
    ASSERT(true  == files.insert("util.cpp").second);
    ASSERT(false == files.insert("main.cpp").second);
    ASSERT(true  == files.insert("README").second);

    ASSERT(4 == files.size());
// ```
// Next, we observe that the files can be accessed by position, and that the
// position of a file can be found from its name:
// ```
    ASSERT("main.cpp" == *files.nth(0));
    ASSERT("util.cpp" == *files.nth(2));
    ASSERT(1          == files.getIndexOf("util.h"));
    ASSERT(4          == files.getIndexOf("missing.h"));  // `size()`
// ```
// Then, the user closes "util.h", and we remove it while keeping the order of
// the remaining files:
// ```
    ASSERT(1          == files.shiftRemove("util.h"));
    ASSERT("util.cpp" == *files.nth(1));
    ASSERT("README"   == files.back());
// ```
// Finally, we sort the list by name for display:
// ```
    files.sort();

    ASSERT("README"   == *files.nth(0));
    ASSERT("main.cpp" == *files.nth(1));
    ASSERT("util.cpp" == *files.nth(2));

    if (verbose) {
        files.print(bsl::cout, 0, -1) << bsl::endl;
    }
// ```
      } break;
      case 22: {
        // --------------------------------------------------------------------
        // TYPE TRAITS
        //
        // Concerns:
        // 1. `IndexSet` declares the `bslma::UsesBslmaAllocator` and
        //    `bslalg::HasStlIterators` traits.
        //
        // 2. The iterators are random-access (pointer) iterators to `const
        //    KEY`, and `iterator` and `const_iterator` are the same type.
        //
        // Plan:
        // 1. Use `BSLMF_ASSERT` to verify the traits and iterator types.
        //    (C-1,2)
        //
        // Testing:
        //   CONCERN: `IndexSet` has the necessary type traits
        // --------------------------------------------------------------------

        if (verbose) printf("\nTYPE TRAITS"
                            "\n===========\n");

        typedef bdlc::IndexSet<bsl::string> Obj;

        BSLMF_ASSERT(bslma::UsesBslmaAllocator<Obj>::value);
        BSLMF_ASSERT(bslalg::HasStlIterators<Obj>::value);
        BSLMF_ASSERT((bsl::is_same<Obj::iterator,
                                   const bsl::string *>::value));
        BSLMF_ASSERT((bsl::is_same<Obj::const_iterator,
                                   const bsl::string *>::value));
        BSLMF_ASSERT((bsl::is_same<Obj::value_type, bsl::string>::value));
        BSLMF_ASSERT((bsl::is_same<Obj::allocator_type,
                                   bsl::allocator<char> >::value));

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        Obj                  mX(&oa);

        ASSERT(&oa == mX.get_allocator().mechanism());
      } break;
      case 21: {
        // --------------------------------------------------------------------
        // NEGATIVE TESTS
        //
        // Concerns:
        // 1. Each documented, checkable precondition is checked in safe
        //    builds.
        //
        // Plan:
        // 1. Use `ASSERT_SAFE_FAIL` and `ASSERT_SAFE_PASS` on each method
        //    having a precondition, at the boundaries.  (C-1)
        //
        // Testing:
        //   CONCERN: precondition violations are detected
        // --------------------------------------------------------------------

        if (verbose) printf("\nNEGATIVE TESTS"
                            "\n==============\n");

        typedef bdlc::IndexSet<int> Obj;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other",  veryVeryVeryVerbose);

        bsls::AssertTestHandlerGuard hG;

        Obj mE(&oa);  const Obj& E = mE;
        Obj mX(&oa);  const Obj& X = mX;
        mX.insert(1);
        mX.insert(2);
        mX.insert(3);

        ASSERT_SAFE_FAIL(E.front());
        ASSERT_SAFE_FAIL(E.back());
        ASSERT_SAFE_FAIL(mE.pop_back());
        ASSERT_SAFE_PASS(X.front());
        ASSERT_SAFE_PASS(X.back());

        ASSERT_SAFE_FAIL(X.nth(3));
        ASSERT_SAFE_PASS(X.nth(2));

        ASSERT_SAFE_FAIL(mX.swapIndices(0, 3));
        ASSERT_SAFE_FAIL(mX.swapIndices(3, 0));
        ASSERT_SAFE_PASS(mX.swapIndices(0, 2));

        ASSERT_SAFE_FAIL(mX.erase(X.end()));
        ASSERT_SAFE_FAIL(mX.erase(X.begin() + 2, X.begin() + 1));
        ASSERT_SAFE_FAIL(mX.erase(X.begin(), X.end() + 1));

        ASSERT_SAFE_FAIL(mX.shiftRemoveIndex(3));
        ASSERT_SAFE_FAIL(mX.swapRemoveIndex(3));
        ASSERT_SAFE_PASS(mX.swapRemoveIndex(2));
        ASSERT_SAFE_PASS(mX.shiftRemoveIndex(1));
        ASSERT(1 == X.size());

        ASSERT_SAFE_PASS(mX.pop_back());
        ASSERT(X.empty());

        Obj mZ(&za);
        ASSERT_SAFE_FAIL(mX.swap(mZ));
        ASSERT_SAFE_PASS(mX.swap(mE));
      } break;
      case 20: {
        // --------------------------------------------------------------------
        // MOVE-ONLY KEY TYPES
        //
        // Concerns:
        // 1. A set whose `KEY` is a move-only, allocator-aware type can be
        //    populated with move insertion, and supports every operation
        //    that relocates elements.
        //
        // 2. Moved-in elements use the set's allocator.
        //
        // 3. Moving a set to an object using a different allocator moves
        //    each element into memory from the new allocator, leaves the
        //    source empty, and is exception neutral (the source is left
        //    empty if an exception is thrown).
        //
        // Plan:
        // 1. Use `bsltf::MoveOnlyAllocTestType` for `KEY`, and exercise
        //    insertion, removal, reordering, and moving the set, verifying
        //    consistency after each operation.  (C-1,2)
        //
        // 2. Move-construct and move-assign a set using a different
        //    allocator, inside the exception-test macros.  (C-3)
        //
        // Testing:
        //   CONCERN: move-only `KEY` types are supported
        // --------------------------------------------------------------------

        if (verbose) printf("\nMOVE-ONLY KEY TYPES"
                            "\n===================\n");

        typedef bsltf::MoveOnlyAllocTestType                Type;
        typedef bdlc::IndexSet<Type, TestHash<Type> >       Obj;

        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator za("other",   veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        {
            Obj mX(&oa);  const Obj& X = mX;

            for (int i = 0; i < 40; ++i) {
                Type key(i, &sa);

                bsl::pair<Obj::iterator, bool> rv =
                                   mX.insert(bslmf::MovableRefUtil::move(key));
                ASSERTV(i, rv.second);
                ASSERTV(i, isConsistent(X));
                ASSERTV(i, &oa == X.nth(i)->allocator());
                ASSERTV(i, i   == X.nth(i)->data());
            }
            ASSERT(40 == X.size());

            {
                Type key(7, &sa);

                bsl::pair<Obj::iterator, bool> rv =
                                   mX.insert(bslmf::MovableRefUtil::move(key));
                ASSERT(!rv.second);
                ASSERT(X.begin() + 7 == rv.first);
            }

            ASSERT(1 == mX.shiftRemove(Type(0, &sa)));
            ASSERT(1 == mX.swapRemove(Type(1, &sa)));
            ASSERT(isConsistent(X));
            ASSERT(39 == X.nth(0)->data());

            mX.swapIndices(0, 5);
            ASSERT(isConsistent(X));

            mX.sortBy(IdLess<Type>());
            ASSERT(isConsistent(X));
            for (bsl::size_t i = 0; i + 1 < X.size(); ++i) {
                ASSERTV(i, X.nth(i)->data() < X.nth(i + 1)->data());
            }

            mX.erase(X.begin() + 3, X.begin() + 10);
            ASSERT(isConsistent(X));

            Obj mY(bslmf::MovableRefUtil::move(mX));
            ASSERT(isConsistent(mY));
            ASSERT(0 == X.size());

            mX = bslmf::MovableRefUtil::move(mY);
            ASSERT(isConsistent(X));
            ASSERT(0 == mY.size());

            mX.truncate(3);
            ASSERT(3 == X.size());
            ASSERT(isConsistent(X));

            mX.pop_back();
            ASSERT(2 == X.size());
            ASSERT(isConsistent(X));
        }
        ASSERT(0 == oa.numBlocksInUse());

        if (verbose) printf("\tMove to a different allocator.\n");
        {
            const int N = 20;

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(za) {
                Obj mX(&oa);  const Obj& X = mX;
                for (int i = 0; i < N; ++i) {
                    Type key(i, &sa);
                    mX.insert(bslmf::MovableRefUtil::move(key));
                }

                bslma::TestAllocatorMonitor oam(&oa);

                {
                    ConsistencyProctor<Obj> proctor(&X, L_);

                    Obj        mY(bslmf::MovableRefUtil::move(mX), &za);
                    const Obj& Y = mY;

                    ASSERT(N == static_cast<int>(Y.size()));
                    ASSERT(isConsistent(Y));
                    for (int i = 0; i < N; ++i) {
                        ASSERTV(i, i   == Y.nth(i)->data());
                        ASSERTV(i, &za == Y.nth(i)->allocator());
                    }
                }
                ASSERT(0 == X.size());
                ASSERT(oam.isTotalSame());
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            ASSERT(0 == oa.numBlocksInUse());
            ASSERT(0 == za.numBlocksInUse());

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(za) {
                Obj mX(&oa);  const Obj& X = mX;
                for (int i = 0; i < N; ++i) {
                    Type key(i, &sa);
                    mX.insert(bslmf::MovableRefUtil::move(key));
                }
                Obj mY(&za);  const Obj& Y = mY;

                Type key(99, &sa);
                mY.insert(bslmf::MovableRefUtil::move(key));

                {
                    ConsistencyProctor<Obj> xProctor(&X, L_);
                    ConsistencyProctor<Obj> yProctor(&Y, L_);

                    mY = bslmf::MovableRefUtil::move(mX);
                }
                ASSERT(0 == X.size());
                ASSERT(N == static_cast<int>(Y.size()));
                for (int i = 0; i < N; ++i) {
                    ASSERTV(i, i   == Y.nth(i)->data());
                    ASSERTV(i, &za == Y.nth(i)->allocator());
                }
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            ASSERT(0 == oa.numBlocksInUse());
            ASSERT(0 == za.numBlocksInUse());
        }
      } break;
      case 19: {
        // --------------------------------------------------------------------
        // GROWTH, COLLISIONS, AND RANDOM OPERATIONS
        //
        // Concerns:
        // 1. Growth of the element array and of the index table preserves
        //    the order of the elements and the consistency of the index.
        //
        // 2. `reserve` provides the requested capacity, after which
        //    insertions do not allocate, has no effect if the capacity is
        //    already sufficient, and provides the strong guarantee.  It
        //    throws `bsl::length_error` beyond the maximum size, 2^32 - 1.
        //
        // 3. The set is correct when all keys have the same hash value.
        //
        // 4. Repeated insertions and removals (creating erased slots) do not
        //    cause unbounded growth, and the set stays consistent.
        //
        // 5. Any sequence of operations produces the same sequence of
        //    elements as a simple reference model.
        //
        // Plan:
        // 1. Insert many elements, verifying order and consistency after
        //    each insertion.  (C-1)
        //
        // 2. Call `reserve` for various sizes, under exception injection,
        //    and verify the capacity and the absence of allocation on
        //    subsequent insertion.  (C-2)
        //
        // 3. Use a hash functor returning a constant.  (C-3)
        //
        // 4. Alternately insert and remove elements many times, and verify
        //    the capacity stays bounded.  (C-4)
        //
        // 5. Apply a pseudo-random sequence of operations to a set and to a
        //    `bsl::vector` used as a model, comparing after every operation.
        //    (C-5)
        //
        // Testing:
        //   void reserve(size_t);
        //   CONCERN: growth and collisions preserve order and consistency
        //   CONCERN: random operations agree with a reference model
        // --------------------------------------------------------------------

        if (verbose) printf("\nGROWTH, COLLISIONS, AND RANDOM OPERATIONS"
                            "\n=========================================\n");

        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        if (verbose) printf("\tTesting growth.\n");
        {
            typedef bdlc::IndexSet<int> Obj;

            Obj mX(&oa);  const Obj& X = mX;

            for (int i = 0; i < 2000; ++i) {
                const int key = (i * 7919) % 2003;

                ASSERTV(i, mX.insert(key).second);
                ASSERTV(i, i + 1 == static_cast<int>(X.size()));
                ASSERTV(i, key == X.back());
                if (0 == i % 97 || i < 70) {
                    ASSERTV(i, isConsistent(X));
                    for (int j = 0; j <= i; ++j) {
                        ASSERTV(i, j, (j * 7919) % 2003 == *X.nth(j));
                    }
                }
            }
            ASSERT(isConsistent(X));
        }

        if (verbose) printf("\tTesting `reserve`.\n");
        {
            typedef bdlc::IndexSet<int> Obj;

            for (int n = 0; n < 300; n += 7) {
                Obj mX(&oa);  const Obj& X = mX;
                for (int i = 0; i < n / 2; ++i) {
                    mX.insert(i);
                }

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    UnchangedProctor<Obj> proctor(&X, L_, &sa);

                    mX.reserve(n);

                    proctor.release();
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                ASSERTV(n, static_cast<bsl::size_t>(n) <= X.capacity());
                ASSERTV(n, isConsistent(X));

                const bsl::size_t           CAP = X.capacity();
                bslma::TestAllocatorMonitor oam(&oa);

                mX.reserve(n / 2);
                ASSERTV(n, CAP == X.capacity());

                for (int i = n / 2; i < n; ++i) {
                    mX.insert(i);
                }
                ASSERTV(n, oam.isTotalSame());
                ASSERTV(n, isConsistent(X));
            }
        }

        if (verbose) printf("\tTesting the maximum size.\n");
        if (sizeof(bsl::size_t) > 4) {
            typedef bdlc::IndexSet<int> Obj;

            Obj mX(&oa);  const Obj& X = mX;
            mX.insert(1);

            bool caught = false;
            try {
                mX.reserve(static_cast<bsl::size_t>(0xFFFFFFFFu) + 1);
            }
            catch (const bsl::length_error&) {
                caught = true;
            }
            ASSERT(caught);
            ASSERT(1 == X.size());
            ASSERT(isConsistent(X));
        }

        if (verbose) printf("\tTesting collisions.\n");
        {
            typedef bdlc::IndexSet<int, ConstantHash<int> > Obj;

            for (int h = 0; h < 3; ++h) {
                const bsl::size_t HASH = 0 == h ? 0
                                       : 1 == h ? ~static_cast<bsl::size_t>(0)
                                       : static_cast<bsl::size_t>(0x55);

                Obj        mX(0, ConstantHash<int>(HASH), &oa);
                const Obj& X = mX;

                for (int i = 0; i < 100; ++i) {
                    mX.insert(99 - i);
                    ASSERTV(h, i, isConsistent(X));
                }
                for (int i = 0; i < 100; i += 3) {
                    ASSERTV(h, i, 1 == mX.swapRemove(i));
                    ASSERTV(h, i, isConsistent(X));
                }
                for (int i = 1; i < 100; i += 3) {
                    ASSERTV(h, i, 1 == mX.shiftRemove(i));
                    ASSERTV(h, i, isConsistent(X));
                }
                mX.sort();
                ASSERTV(h, isConsistent(X));
                for (bsl::size_t i = 0; i + 1 < X.size(); ++i) {
                    ASSERTV(h, i, *X.nth(i) < *X.nth(i + 1));
                }
            }
        }

        if (verbose) printf("\tTesting insert/remove churn.\n");
        {
            typedef bdlc::IndexSet<int> Obj;

            Obj mX(&oa);  const Obj& X = mX;

            for (int i = 0; i < 50; ++i) {
                mX.insert(i);
            }
            const bsl::size_t CAP = X.capacity();

            for (int i = 50; i < 20000; ++i) {
                mX.insert(i);
                ASSERTV(i, 1 == ((i & 1) ? mX.swapRemove(i - 50)
                                         : mX.shiftRemove(i - 50)));
                ASSERTV(i, 50 == X.size());
                if (0 == i % 1009) {
                    ASSERTV(i, isConsistent(X));
                }
            }
            ASSERT(isConsistent(X));
            ASSERTV(CAP, X.capacity(), X.capacity() <= 2 * CAP);
        }

        if (verbose) printf("\tTesting against a reference model.\n");
        {
            typedef bdlc::IndexSet<int> Obj;
            typedef bsl::vector<int>    Model;

            Obj   mX(&oa);  const Obj& X = mX;
            Model model(&oa);

            unsigned int seed = 12345;
            for (int iteration = 0; iteration < 20000; ++iteration) {
                seed = seed * 1103515245u + 12345u;
                const unsigned int r   = seed >> 8;
                const int          op  = r % 10;
                const int          key = static_cast<int>((r >> 4) % 64);

                Model::iterator mit = bsl::find(model.begin(),
                                                model.end(),
                                                key);
                const bool      present = mit != model.end();

                switch (op) {
                  case 0:
                  case 1:
                  case 2:
                  case 3: {
                    const bool inserted = mX.insert(key).second;
                    ASSERTV(iteration, inserted == !present);
                    if (!present) {
                        model.push_back(key);
                    }
                  } break;
                  case 4: {
                    ASSERTV(iteration, present == (1 == mX.swapRemove(key)));
                    if (present) {
                        *mit = model.back();
                        model.pop_back();
                    }
                  } break;
                  case 5: {
                    ASSERTV(iteration, present == (1 == mX.shiftRemove(key)));
                    if (present) {
                        model.erase(mit);
                    }
                  } break;
                  case 6: {
                    if (model.size() >= 2) {
                        const bsl::size_t i = r % model.size();
                        const bsl::size_t j = (r >> 12) % model.size();
                        mX.swapIndices(i, j);
                        using bsl::swap;
                        swap(model[i], model[j]);
                    }
                  } break;
                  case 7: {
                    if (0 == (r >> 16) % 8) {
                        mX.sort();
                        bsl::sort(model.begin(), model.end());
                    }
                    else if (!model.empty() && 0 == (r >> 16) % 3) {
                        mX.pop_back();
                        model.pop_back();
                    }
                  } break;
                  case 8: {
                    if (0 == (r >> 16) % 16) {
                        const bsl::size_t n = model.size() / 2;
                        mX.truncate(n);
                        model.resize(n);
                    }
                  } break;
                  default: {
                    ASSERTV(iteration, present == X.contains(key));
                    if (present) {
                        ASSERTV(iteration,
                                mit - model.begin() ==
                                 static_cast<bsl::ptrdiff_t>(
                                                        X.getIndexOf(key)));
                    }
                  } break;
                }

                ASSERTV(iteration, model.size() == X.size());
                ASSERTV(iteration, bsl::equal(model.begin(),
                                              model.end(),
                                              X.begin()));
                if (0 == iteration % 101) {
                    ASSERTV(iteration, isConsistent(X));
                }
            }
            ASSERT(isConsistent(X));
        }
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 18: {
        // --------------------------------------------------------------------
        // SORTING
        //
        // Concerns:
        // 1. `sortBy` orders the elements by the supplied comparator, and is
        //    stable.
        //
        // 2. `sort` orders the elements by `operator<` on `KEY`.
        //
        // 3. The index table is consistent after sorting.
        //
        // 4. If an exception is thrown, the set remains consistent and no
        //    memory is leaked.
        //
        // Plan:
        // 1. Using a table of specs, sort in ascending and descending order
        //    for many element types, under exception injection.  (C-1,3,4)
        //
        // 2. Sort with a comparator with many equivalent elements and verify
        //    stability.  (C-1)
        //
        // 3. Sort sets of `bsl::string` and `int` keys using `sort`.  (C-2)
        //
        // Testing:
        //   void sort();
        //   void sortBy(COMPARATOR);
        // --------------------------------------------------------------------

        if (verbose) printf("\nSORTING"
                            "\n=======\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(
                                TestDriver,
                                testCase18,
                                BSLTF_TEMPLATETESTFACILITY_TEST_TYPES_REGULAR);

        {
            bslma::TestAllocator oa("object", veryVeryVeryVerbose);

            typedef bdlc::IndexSet<bsl::string> Obj;

            Obj mX(&oa);  const Obj& X = mX;
            mX.insert("pear");
            mX.insert("apple");
            mX.insert("zebra");
            mX.insert("banana");

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                ConsistencyProctor<Obj> proctor(&X, L_);

                mX.sort();
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERT("apple"  == *X.nth(0));
            ASSERT("banana" == *X.nth(1));
            ASSERT("pear"   == *X.nth(2));
            ASSERT("zebra"  == *X.nth(3));
            ASSERT(&oa      == X.nth(0)->get_allocator().mechanism());
            ASSERT(isConsistent(X));

            typedef bdlc::IndexSet<int> IObj;

            IObj mY(&oa);  const IObj& Y = mY;
            for (int i = 0; i < 100; ++i) {
                mY.insert((i * 37) % 101 - 50);
            }
            mY.sort();
            ASSERT(100 == Y.size());
            for (bsl::size_t i = 0; i + 1 < Y.size(); ++i) {
                ASSERTV(i, *Y.nth(i) < *Y.nth(i + 1));
            }
            ASSERT(isConsistent(Y));
        }
      } break;
      case 17: {
        // --------------------------------------------------------------------
        // REORDERING AND END ACCESS
        //   Test `swapIndices`, `truncate`, `pop_back`, `front`, and `back`.
        //
        // Concerns:
        // 1. `swapIndices(i, j)` exchanges exactly the two elements, for all
        //    pairs including `i == j`.
        //
        // 2. `truncate(n)` removes the elements at positions `n` and later,
        //    and has no effect if `n >= size()`.
        //
        // 3. `pop_back` removes the last element.
        //
        // 4. `front` and `back` refer to the first and last elements.
        //
        // 5. The index table is consistent after each operation, removed
        //    keys can be inserted again, and no memory is allocated.
        //
        // Plan:
        // 1. Exhaustively apply `swapIndices` to all pairs of positions of a
        //    set, under exception injection.  (C-1,5)
        //
        // 2. Apply `truncate` for all sizes.  (C-2,5)
        //
        // 3. Repeatedly call `pop_back`, checking `front` and `back`.
        //    (C-3..5)
        //
        // Testing:
        //   void swapIndices(size_t, size_t);
        //   void truncate(size_t);
        //   void pop_back();
        //   const KEY& front() const;
        //   const KEY& back() const;
        // --------------------------------------------------------------------

        if (verbose) printf("\nREORDERING AND END ACCESS"
                            "\n=========================\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(
                                TestDriver,
                                testCase17,
                                BSLTF_TEMPLATETESTFACILITY_TEST_TYPES_REGULAR);
      } break;
      case 16: {
        // --------------------------------------------------------------------
        // SWAP REMOVAL
        //
        // Concerns:
        // 1. `swapRemove(key)` removes the element having `key`, moving the
        //    last element into its position, and returns 1; it returns 0
        //    with no effect if `key` is not present.
        //
        // 2. Removing the last, the first, and the only element work.
        //
        // 3. `swapRemoveIndex` has the same effect for a position.
        //
        // 4. The index table is consistent after each removal.
        //
        // 5. If moving the last element throws, the set remains consistent
        //    and no memory is leaked.
        //
        // Plan:
        // 1. Using a table of specs, apply `swapRemove` under exception
        //    injection and `swapRemoveIndex`, for many element types.
        //    (C-1..5)
        //
        // Testing:
        //   size_t swapRemove(const KEY&);
        //   void swapRemoveIndex(size_t);
        // --------------------------------------------------------------------

        if (verbose) printf("\nSWAP REMOVAL"
                            "\n============\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(
                                TestDriver,
                                testCase16,
                                BSLTF_TEMPLATETESTFACILITY_TEST_TYPES_REGULAR);
      } break;
      case 15: {
        // --------------------------------------------------------------------
        // SHIFT REMOVAL
        //
        // Concerns:
        // 1. `shiftRemove(key)` and `erase(key)` remove the element having
        //    `key`, preserving the order of the other elements, and return 1;
        //    they return 0 with no effect if `key` is not present.
        //
        // 2. `shiftRemoveIndex` and `erase(const_iterator)` remove the
        //    element at a position; `erase(const_iterator)` returns an
        //    iterator at the same position.
        //
        // 3. `erase(first, last)` removes a range, including empty ranges and
        //    the whole set.
        //
        // 4. The index table is consistent after each removal, and the set
        //    remains usable.
        //
        // 5. If shifting an element throws, the set remains consistent and
        //    no memory is leaked.
        //
        // Plan:
        // 1. Using a table of specs, apply each removal method (under
        //    exception injection for `shiftRemove`) for many element types.
        //    (C-1,2,4,5)
        //
        // 2. Apply `erase(first, last)` for many ranges.  (C-3,4)
        //
        // Testing:
        //   size_t erase(const KEY&);
        //   const_iterator erase(const_iterator);
        //   const_iterator erase(const_iterator, const_iterator);
        //   size_t shiftRemove(const KEY&);
        //   void shiftRemoveIndex(size_t);
        // --------------------------------------------------------------------

        if (verbose) printf("\nSHIFT REMOVAL"
                            "\n=============\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(
                                TestDriver,
                                testCase15,
                                BSLTF_TEMPLATETESTFACILITY_TEST_TYPES_REGULAR);
      } break;
      case 14: {
        // --------------------------------------------------------------------
        // RANGE AND INITIALIZER-LIST INSERTION
        //
        // Concerns:
        // 1. The range constructors and `insert(first, last)` insert the
        //    values in order, ignoring later duplicates, and pass the
        //    capacity, hasher, equality functor, and allocator through.
        //
        // 2. The initializer-list constructors, `insert`, and assignment
        //    behave likewise.
        //
        // 3. All memory comes from the object allocator, and range
        //    construction is exception neutral.
        //
        // Plan:
        // 1. Construct sets from an array containing duplicates with each
        //    constructor and verify the value and attributes.  (C-1,3)
        //
        // 2. Repeat with initializer lists when supported.  (C-2,3)
        //
        // Testing:
        //   IndexSet(INPUT_ITERATOR, INPUT_ITERATOR, const alloc& = {});
        //   IndexSet(II, II, size_t, const alloc& = {});
        //   IndexSet(II, II, size_t, const HASH&, const alloc& = {});
        //   IndexSet(II, II, size_t, const H&, const EQ&, const A& = {});
        //   IndexSet(initializer_list<KEY>, const alloc& = {});
        //   IndexSet(initializer_list<KEY>, size_t, const alloc& = {});
        //   IndexSet(init_list<KEY>, size_t, const HASH&, const A& = {});
        //   IndexSet(init_list<KEY>, size_t, const H&, const EQ&, const A&);
        //   IndexSet& operator=(initializer_list<KEY>);
        //   void insert(INPUT_ITERATOR, INPUT_ITERATOR);
        //   void insert(initializer_list<KEY>);
        // --------------------------------------------------------------------

        if (verbose) printf("\nRANGE AND INITIALIZER-LIST INSERTION"
                            "\n====================================\n");

        typedef TestHash<int>                     Hash;
        typedef TestEqual<int>                    Equal;
        typedef bdlc::IndexSet<int, Hash, Equal>  Obj;

        const int DATA[]   = { 5, 3, 5, 1, 3, 9 };
        const int NUM_DATA = static_cast<int>(sizeof DATA / sizeof *DATA);

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        {
            const Obj A(DATA, DATA + NUM_DATA, &oa);
            const Obj B(DATA, DATA + NUM_DATA, 100, &oa);
            const Obj C(DATA, DATA + NUM_DATA, 0, Hash(4), &oa);
            const Obj D(DATA, DATA + NUM_DATA, 0, Hash(4), Equal(5), &oa);

            const Obj *OBJS[] = { &A, &B, &C, &D };
            for (int i = 0; i < 4; ++i) {
                const Obj& X = *OBJS[i];
                ASSERTV(i, 4  == X.size());
                ASSERTV(i, 5  == *X.nth(0));
                ASSERTV(i, 3  == *X.nth(1));
                ASSERTV(i, 1  == *X.nth(2));
                ASSERTV(i, 9  == *X.nth(3));
                ASSERTV(i, &oa == X.get_allocator().mechanism());
                ASSERTV(i, isConsistent(X));
            }
            ASSERT(100 <= B.capacity());
            ASSERT(4 == C.hash_function().seed());
            ASSERT(4 == D.hash_function().seed());
            ASSERT(5 == D.key_eq().id());

            Obj mX(&oa);  const Obj& X = mX;
            mX.insert(9);
            mX.insert(DATA, DATA + NUM_DATA);
            ASSERT(4 == X.size());
            ASSERT(9 == *X.nth(0));
            ASSERT(5 == *X.nth(1));
            ASSERT(isConsistent(X));

            // Exception safety of range construction.

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                const Obj Y(DATA, DATA + NUM_DATA, &oa);
                ASSERT(A == Y);
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
        }
#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
        {
            const Obj A({ 5, 3, 5 }, &oa);
            const Obj B({ 5, 3, 5 }, 100, &oa);
            const Obj C({ 5, 3, 5 }, 0, Hash(4), &oa);
            const Obj D({ 5, 3, 5 }, 0, Hash(4), Equal(5), &oa);

            const Obj *OBJS[] = { &A, &B, &C, &D };
            for (int i = 0; i < 4; ++i) {
                const Obj& X = *OBJS[i];
                ASSERTV(i, 2  == X.size());
                ASSERTV(i, 5  == *X.nth(0));
                ASSERTV(i, 3  == *X.nth(1));
                ASSERTV(i, &oa == X.get_allocator().mechanism());
                ASSERTV(i, isConsistent(X));
            }
            ASSERT(100 <= B.capacity());
            ASSERT(4 == C.hash_function().seed());
            ASSERT(5 == D.key_eq().id());

            Obj mX(0, Hash(6), &oa);  const Obj& X = mX;
            mX.insert({ 7, 5, 7 });
            ASSERT(2 == X.size());
            ASSERT(7 == *X.nth(0));

            Obj *mR = &(mX = { 1, 2, 1 });
            ASSERT(mR == &mX);
            ASSERT(2 == X.size());
            ASSERT(1 == *X.nth(0));
            ASSERT(2 == *X.nth(1));
            ASSERT(6 == X.hash_function().seed());
            ASSERT(&oa == X.get_allocator().mechanism());
            ASSERT(isConsistent(X));
        }
#endif
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 13: {
        // --------------------------------------------------------------------
        // MOVE INSERTION
        //
        // Concerns:
        // 1. `insert(MovableRef<KEY>)` appends a moved key that is not
        //    present, using the set's allocator, and has no effect (and does
        //    not allocate) for a key that is present.
        //
        // 2. Insertion provides the strong exception guarantee.
        //
        // 3. Inserting an element of the set into itself has no effect,
        //    also when the set is at capacity.
        //
        // Plan:
        // 1. For many element types, move-insert keys into sets built from
        //    specs, with exception injection.  (C-1,2)
        //
        // 2. Insert each element of a full set into the set.  (C-3)
        //
        // Testing:
        //   pair<const_iterator, bool> insert(MovableRef<KEY>);
        // --------------------------------------------------------------------

        if (verbose) printf("\nMOVE INSERTION"
                            "\n==============\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(
                                TestDriver,
                                testCase13,
                                BSLTF_TEMPLATETESTFACILITY_TEST_TYPES_REGULAR);
      } break;
      case 12: {
        // --------------------------------------------------------------------
        // MOVE-ASSIGNMENT OPERATOR
        //
        // Concerns:
        // 1. With equal allocators, the contents are moved without
        //    allocation and the source is left empty and usable.
        //
        // 2. With different allocators, each element is moved, the source
        //    is left empty, and if an exception is thrown the target is
        //    unchanged and the source is left empty (and consistent).
        //
        // 3. The hasher and equality functor are assigned.
        //
        // 4. Self-move-assignment has no effect.
        //
        // Plan:
        // 1. For all pairs of specs and many element types, move-assign with
        //    equal and different allocators, under exception injection for
        //    the latter.  (C-1..4)
        //
        // Testing:
        //   IndexSet& operator=(MovableRef<IndexSet>);
        // --------------------------------------------------------------------

        if (verbose) printf("\nMOVE-ASSIGNMENT OPERATOR"
                            "\n========================\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(
                                TestDriver,
                                testCase12,
                                BSLTF_TEMPLATETESTFACILITY_TEST_TYPES_REGULAR);
      } break;
      case 11: {
        // --------------------------------------------------------------------
        // MOVE CONSTRUCTORS
        //
        // Concerns:
        // 1. The move constructor steals the contents, hasher, equality
        //    functor, and allocator without allocating, and leaves the
        //    source empty and usable.
        //
        // 2. The extended move constructor moves the contents with an equal
        //    allocator, and moves each element with a different one; in
        //    both cases, and if an exception is thrown, the source is left
        //    empty and consistent.
        //
        // Plan:
        // 1. For each spec and many element types, move-construct with and
        //    without allocators, verifying values, attributes, allocator
        //    use, and exception neutrality.  (C-1,2)
        //
        // Testing:
        //   IndexSet(MovableRef<IndexSet>);
        //   IndexSet(MovableRef<IndexSet>, const allocator_type&);
        // --------------------------------------------------------------------

        if (verbose) printf("\nMOVE CONSTRUCTORS"
                            "\n=================\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(
                                TestDriver,
                                testCase11,
                                BSLTF_TEMPLATETESTFACILITY_TEST_TYPES_REGULAR);
      } break;
      case 10: {
        // --------------------------------------------------------------------
        // BDEX STREAMING
        //
        // Concerns:
        // 1. Not applicable: `IndexSet` does not support BDEX streaming.
        //
        // Plan:
        // 1. None.
        //
        // Testing:
        //   BDEX STREAMING: not applicable
        // --------------------------------------------------------------------

        if (verbose) printf("\nBDEX STREAMING"
                            "\n==============\n");
      } break;
      case 9: {
        // --------------------------------------------------------------------
        // COPY-ASSIGNMENT OPERATOR
        //
        // Concerns:
        // 1. The value, hasher, and equality functor of the source are
        //    assigned; the allocator is not.
        //
        // 2. The source is unchanged, and the result is consistent.
        //
        // 3. The strong guarantee holds, and self-assignment has no effect.
        //
        // Plan:
        // 1. For all pairs of specs and many element types, assign under
        //    exception injection, and self-assign.  (C-1..3)
        //
        // Testing:
        //   IndexSet& operator=(const IndexSet&);
        // --------------------------------------------------------------------

        if (verbose) printf("\nCOPY-ASSIGNMENT OPERATOR"
                            "\n========================\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(
                                TestDriver,
                                testCase9,
                                BSLTF_TEMPLATETESTFACILITY_TEST_TYPES_REGULAR);
      } break;
      case 8: {
        // --------------------------------------------------------------------
        // SWAP MEMBER AND FREE FUNCTIONS
        //
        // Concerns:
        // 1. Member and free `swap` exchange values, hashers, and equality
        //    functors without allocating when the allocators are equal.
        //
        // 2. Free `swap` with different allocators exchanges values, leaves
        //    the allocators in place, and provides the strong guarantee.
        //
        // 3. Swapping an object with itself has no effect.
        //
        // Plan:
        // 1. For all pairs of specs and many element types, swap with equal
        //    and different allocators.  (C-1..3)
        //
        // Testing:
        //   void swap(IndexSet&);
        //   void swap(IndexSet&, IndexSet&);
        // --------------------------------------------------------------------

        if (verbose) printf("\nSWAP MEMBER AND FREE FUNCTIONS"
                            "\n==============================\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(
                                TestDriver,
                                testCase8,
                                BSLTF_TEMPLATETESTFACILITY_TEST_TYPES_REGULAR);
      } break;
      case 7: {
        // --------------------------------------------------------------------
        // COPY CONSTRUCTOR
        //
        // Concerns:
        // 1. The copy has the value, order, hasher, and equality functor of
        //    the original, and the specified (or default) allocator.
        //
        // 2. The original is unchanged, and no memory is allocated from its
        //    allocator.
        //
        // 3. The constructor is exception neutral.
        //
        // Plan:
        // 1. For each spec and many element types, copy with and without an
        //    allocator, under exception injection.  (C-1..3)
        //
        // Testing:
        //   IndexSet(const IndexSet&, const allocator_type& = {});
        // --------------------------------------------------------------------

        if (verbose) printf("\nCOPY CONSTRUCTOR"
                            "\n================\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(
                                TestDriver,
                                testCase7,
                                BSLTF_TEMPLATETESTFACILITY_TEST_TYPES_REGULAR);
      } break;
      case 6: {
        // --------------------------------------------------------------------
        // EQUALITY-COMPARISON OPERATORS
        //
        // Concerns:
        // 1. Two sets compare equal if and only if they have the same
        //    elements in the same order.
        //
        // 2. The hasher, equality functor, allocator, and capacity are not
        //    salient.
        //
        // 3. `operator!=` is the negation of `operator==`, and both are
        //    symmetric.
        //
        // Plan:
        // 1. Compare sets built from all pairs of a table of specs, using
        //    different allocators, hashers, and capacities.  (C-1..3)
        //
        // Testing:
        //   bool operator==(const IndexSet&, const IndexSet&);
        //   bool operator!=(const IndexSet&, const IndexSet&);
        // --------------------------------------------------------------------

        if (verbose) printf("\nEQUALITY-COMPARISON OPERATORS"
                            "\n=============================\n");

        typedef bsltf::AllocTestType                                   Type;
        typedef bdlc::IndexSet<Type, TestHash<Type>, TestEqual<Type> > Obj;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator za("other",   veryVeryVeryVerbose);

        const TestValues<Type> V(&sa);

        static const char *const EQ_SPECS[] = {
            "", "A", "B", "AB", "BA", "ABC", "ACB", "ABCD", "DCBA"
        };
        const int                NUM_EQ =
                         static_cast<int>(sizeof EQ_SPECS / sizeof *EQ_SPECS);

        for (int ti = 0; ti < NUM_EQ; ++ti) {
            for (int tj = 0; tj < NUM_EQ; ++tj) {
                Obj        mX(0,   TestHash<Type>(1), TestEqual<Type>(1), &oa);
                Obj        mY(100, TestHash<Type>(2), TestEqual<Type>(2), &za);
                const Obj& X = gg(&mX, EQ_SPECS[ti], V);
                const Obj& Y = gg(&mY, EQ_SPECS[tj], V);

                bslma::TestAllocatorMonitor oam(&oa);
                bslma::TestAllocatorMonitor zam(&za);

                const bool EXP = ti == tj;

                ASSERTV(ti, tj,  EXP == (X == Y));
                ASSERTV(ti, tj,  EXP == (Y == X));
                ASSERTV(ti, tj, !EXP == (X != Y));
                ASSERTV(ti, tj, !EXP == (Y != X));
                ASSERTV(ti, tj, oam.isTotalSame());
                ASSERTV(ti, tj, zam.isTotalSame());
            }
        }
      } break;
      case 5: {
        // --------------------------------------------------------------------
        // PRINT AND OUTPUT OPERATOR
        //
        // Concerns:
        // 1. `print` writes the elements, in order, honoring `level` and
        //    `spacesPerLevel`, and returns the stream.
        //
        // 2. `operator<<` writes the single-line format and returns the
        //    stream.
        //
        // 3. Nothing is written to a bad stream.
        //
        // Plan:
        // 1. Compare the output of `print` and `operator<<` against expected
        //    strings for a table of inputs.  (C-1..3)
        //
        // Testing:
        //   ostream& print(ostream&, int level = 0, int spl = 4) const;
        //   ostream& operator<<(ostream&, const IndexSet&);
        // --------------------------------------------------------------------

        if (verbose) printf("\nPRINT AND OUTPUT OPERATOR"
                            "\n=========================\n");

        typedef bdlc::IndexSet<int> Obj;

        // `bsl::ostringstream::str` returns a temporary string that uses the
        // default allocator; install a local default allocator for it.

        bslma::TestAllocator         da("default", veryVeryVeryVerbose);
        bslma::DefaultAllocatorGuard dag(&da);
        bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);

        Obj mX(&oa);  const Obj& X = mX;
        mX.insert(3);
        mX.insert(1);

        static const struct {
            int         d_line;
            int         d_level;
            int         d_spl;
            const char *d_expected;
        } DATA[] = {
            { L_,  0,  0, "[\n3\n1\n]\n"                                 },
            { L_,  0, -1, "[ 3 1 ]"                                          },
            { L_,  1,  2, "  [\n    3\n    1\n  ]\n"                        },
            { L_, -1,  2, "[\n    3\n    1\n  ]\n"                          },
        };
        const int NUM_DATA = static_cast<int>(sizeof DATA / sizeof *DATA);

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int LINE = DATA[ti].d_line;

            bsl::ostringstream  os(&oa);
            bsl::ostream       *rv = &X.print(os,
                                              DATA[ti].d_level,
                                              DATA[ti].d_spl);

            ASSERTV(LINE, rv == &os);
            ASSERTV(LINE, os.str(), DATA[ti].d_expected == os.str());
        }
        {
            bsl::ostringstream  os(&oa);
            bsl::ostream       *rv = &(os << X);
            ASSERT(rv == &os);
            ASSERTV(os.str(), "[ 3 1 ]" == os.str());
        }
        {
            bsl::ostringstream os(&oa);
            os.setstate(bsl::ios::badbit);
            X.print(os);
            ASSERT(os.str().empty());
        }
        {
            const Obj          E(&oa);
            bsl::ostringstream os(&oa);
            os << E;
            ASSERTV(os.str(), "[ ]" == os.str());
        }
      } break;
      case 4: {
        // --------------------------------------------------------------------
        // BASIC ACCESSORS
        //
        // Concerns:
        // 1. Each accessor returns the expected value for sets of various
        //    sizes, and lookup accessors agree with each other.
        //
        // 2. Lookup of an absent key returns `end()` / `size()` / `false` /
        //    0.
        //
        // 3. Accessors do not allocate.
        //
        // Plan:
        // 1. For each spec, verify every accessor against the spec, and
        //    against keys not in the set, with an allocator monitor.
        //    (C-1..3)
        //
        // Testing:
        //   const_iterator begin() const;
        //   size_t capacity() const;
        //   const_iterator cbegin() const;
        //   const_iterator cend() const;
        //   bool contains(const KEY&) const;
        //   size_t count(const KEY&) const;
        //   bool empty() const;
        //   const_iterator end() const;
        //   const_iterator find(const KEY&) const;
        //   size_t getIndexOf(const KEY&) const;
        //   HASH hash_function() const;
        //   EQUAL key_eq() const;
        //   const_iterator nth(size_t) const;
        //   size_t size() const;
        //   allocator_type get_allocator() const;
        // --------------------------------------------------------------------

        if (verbose) printf("\nBASIC ACCESSORS"
                            "\n===============\n");

        typedef bsltf::AllocTestType                                   Type;
        typedef bdlc::IndexSet<Type, TestHash<Type>, TestEqual<Type> > Obj;

        bslma::TestAllocator   sa("scratch", veryVeryVeryVerbose);
        const TestValues<Type> V(&sa);

        for (int ti = 0; ti < NUM_SPECS; ++ti) {
            const char *const SPEC   = SPECS[ti];
            const bsl::size_t LENGTH = strlen(SPEC);

            bslma::TestAllocator oa("object", veryVeryVeryVerbose);

            Obj        mX(0, TestHash<Type>(8), TestEqual<Type>(9), &oa);
            const Obj& X = gg(&mX, SPEC, V);

            bslma::TestAllocatorMonitor oam(&oa);

            ASSERTV(ti, LENGTH      == X.size());
            ASSERTV(ti, (0 == LENGTH) == X.empty());
            ASSERTV(ti, LENGTH      <= X.capacity());
            ASSERTV(ti, 8           == X.hash_function().seed());
            ASSERTV(ti, 9           == X.key_eq().id());
            ASSERTV(ti, &oa         == X.get_allocator().mechanism());
            ASSERTV(ti, X.begin()   == X.cbegin());
            ASSERTV(ti, X.end()     == X.cend());
            ASSERTV(ti, mX.begin()  == X.begin());
            ASSERTV(ti, mX.end()    == X.end());
            ASSERTV(ti, X.end() - X.begin() ==
                                       static_cast<bsl::ptrdiff_t>(LENGTH));

            for (bsl::size_t i = 0; i < LENGTH; ++i) {
                const Type& KEY = V[SPEC[i]];

                ASSERTV(ti, i, X.nth(i)    == X.begin() + i);
                ASSERTV(ti, i, mX.nth(i)   == X.begin() + i);
                ASSERTV(ti, i, SPEC[i]     == keyIdAt(X, i));
                ASSERTV(ti, i, X.find(KEY) == X.begin() + i);
                ASSERTV(ti, i, mX.find(KEY) == X.begin() + i);
                ASSERTV(ti, i, i           == X.getIndexOf(KEY));
                ASSERTV(ti, i, X.contains(KEY));
                ASSERTV(ti, i, 1           == X.count(KEY));
            }
            for (char c = 'A'; c <= 'z'; ++c) {
                if (TestValues<Type>::indexOf(c) < 0
                 || 0 != strchr(SPEC, c)) {
                    continue;
                }
                const Type& KEY = V[c];

                ASSERTV(ti, c, X.end()   == X.find(KEY));
                ASSERTV(ti, c, mX.end()  == mX.find(KEY));
                ASSERTV(ti, c, LENGTH    == X.getIndexOf(KEY));
                ASSERTV(ti, c, !X.contains(KEY));
                ASSERTV(ti, c, 0         == X.count(KEY));
            }
            ASSERTV(ti, oam.isTotalSame());
        }
      } break;
      case 3: {
        // --------------------------------------------------------------------
        // GENERATOR FUNCTIONS
        //   Test the generator functions `gg` and `ggg`.
        //
        // Concerns:
        // 1. Valid specs produce the expected sequence of elements, `~`
        //    clears the set, and invalid characters are reported at the
        //    correct position.
        //
        // Plan:
        // 1. Use a table of specs, verifying the result with the basic
        //    accessors.  (C-1)
        //
        // Testing:
        //   TESTING `gg` AND `ggg`
        // --------------------------------------------------------------------

        if (verbose) printf("\nGENERATOR FUNCTIONS"
                            "\n===================\n");

        typedef bdlc::IndexSet<int, TestHash<int>, TestEqual<int> > Obj;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);

        const TestValues<int> V(&sa);

        static const struct {
            int         d_line;
            const char *d_spec;
            int         d_badIndex;
            const char *d_expected;
        } DATA[] = {
            { L_, "",       -1, ""     },
            { L_, "A",      -1, "A"    },
            { L_, "AB",     -1, "AB"   },
            { L_, "ABA",    -1, "AB"   },
            { L_, "AB~",    -1, ""     },
            { L_, "AB~CA",  -1, "CA"   },
            { L_, "zZ",     -1, "zZ"   },
            { L_, "A1",      1, "A"    },
            { L_, "AB C",    2, "AB"   },
            { L_, "?",       0, ""     },
        };
        const int NUM_DATA = static_cast<int>(sizeof DATA / sizeof *DATA);

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int LINE = DATA[ti].d_line;

            Obj mX(&oa);  const Obj& X = mX;

            const int rv = ggg(&mX, DATA[ti].d_spec, V, veryVerbose);
            ASSERTV(LINE, DATA[ti].d_badIndex == rv);
            ASSERTV(LINE, DATA[ti].d_expected == keysOf(X));
            ASSERTV(LINE, isConsistent(X));

            if (rv < 0) {
                Obj mY(&oa);
                ASSERTV(LINE, &mY == &gg(&mY, DATA[ti].d_spec, V));
                ASSERTV(LINE, X == mY);
            }
        }
      } break;
      case 2: {
        // --------------------------------------------------------------------
        // PRIMARY MANIPULATORS
        //
        // Concerns:
        // 1. Each constructor creates an empty set with the specified
        //    capacity, hasher, equality functor, and allocator (the default
        //    allocator if none is specified), allocating only if a non-zero
        //    capacity is requested.
        //
        // 2. `insert` appends a new key at the end, returns an iterator to
        //    it and `true`, and provides the strong guarantee; inserting an
        //    existing key returns the existing element and `false` without
        //    allocating.
        //
        // 3. `clear` removes all elements and retains memory; `reset` also
        //    releases memory.
        //
        // 4. The index table is consistent after every operation.
        //
        // 5. No memory is leaked, and all memory comes from the object
        //    allocator.
        //
        // Plan:
        // 1. Construct sets with each constructor and verify the attributes.
        //    (C-1,5)
        //
        // 2. For each spec and many element types, insert each element under
        //    exception injection, verifying the result and consistency;
        //    then `clear`, reinsert, and `reset`.  (C-2..5)
        //
        // Testing:
        //   IndexSet();
        //   explicit IndexSet(const allocator_type&);
        //   explicit IndexSet(size_t capacity, const allocator_type& = {});
        //   IndexSet(size_t, const HASH&, const allocator_type& = {});
        //   IndexSet(size_t, const HASH&, const EQUAL&, const alloc& = {});
        //   ~IndexSet();
        //   pair<const_iterator, bool> insert(const KEY&);
        //   void clear();
        //   void reset();
        // --------------------------------------------------------------------

        if (verbose) printf("\nPRIMARY MANIPULATORS"
                            "\n====================\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(
                                TestDriver,
                                testCase2,
                                BSLTF_TEMPLATETESTFACILITY_TEST_TYPES_REGULAR);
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
        // 1. Insert, look up, and remove elements, checking order and
        //    positions.  (C-1)
        //
        // Testing:
        //   BREATHING TEST
        // --------------------------------------------------------------------

        if (verbose) printf("\nBREATHING TEST"
                            "\n==============\n");

        typedef bdlc::IndexSet<int> Obj;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        {
            Obj mX(&oa);  const Obj& X = mX;

            ASSERT(X.empty());

            for (int i = 0; i < 10; ++i) {
                ASSERT(mX.insert(10 - i).second);
            }
            ASSERT(!mX.insert(4).second);
            ASSERT(10 == X.size());
            ASSERT(10 == X.front());
            ASSERT( 1 == X.back());
            ASSERT( 3 == X.getIndexOf(7));
            ASSERT(X.contains(5));
            ASSERT(!X.contains(11));
            ASSERT(X.end() == X.find(0));

            ASSERT(1 == mX.swapRemove(10));
            ASSERT( 1 == X.front());
            ASSERT( 9 == X.size());

            ASSERT(1 == mX.shiftRemove(9));
            ASSERT( 1 == *X.nth(0));
            ASSERT( 8 == *X.nth(1));
            ASSERT(isConsistent(X));

            Obj mY(X, &oa);  const Obj& Y = mY;
            ASSERT(X == Y);

            mY.swapIndices(0, 1);
            ASSERT(X != Y);

            mX.sort();
            ASSERT(1 == X.front());
            ASSERT(8 == X.back());
            ASSERT(isConsistent(X));

            mX.clear();
            ASSERT(X.empty());
        }
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case -1: {
        // --------------------------------------------------------------------
        // PERFORMANCE TEST
        //   Compare `bdlc::IndexSet` with `bsl::unordered_set` and
        //   `bdlc::LinkedHashSet`.
        //
        // Concerns:
        // 1. Report the time per insertion, lookup, failed lookup, lookup
        //    by position, iteration step, and removal, and the memory per
        //    element, for `Uint64` and `bsl::string` keys and a range of
        //    sizes.
        //
        // Plan:
        // 1. Time each operation with `bsls::Stopwatch`, using a
        //    `bslma::NewDeleteAllocator`, and measure memory with a
        //    `bslma::TestAllocator`.  Build with optimization (for example
        //    with `bench.sh`); the timings of a debug build are meaningless.
        //    An optional second argument gives a single size.  (C-1)
        //
        // Testing:
        //   PERFORMANCE TEST
        // --------------------------------------------------------------------

        if (verbose) printf("\nPERFORMANCE TEST"
                            "\n================\n");

        // The baselines build temporaries with the default allocator.

        bslma::NewDeleteAllocator    nda;
        bslma::DefaultAllocatorGuard dag(&nda);

        typedef bsls::Types::Uint64 Uint64;

        const Uint64 SIZES[]   = { 1000, 100000, 1000000 };
        const int    NUM_SIZES = sizeof SIZES / sizeof *SIZES;

        for (int i = 0; i < NUM_SIZES; ++i) {
            const Uint64 n = argc > 2
                             ? static_cast<Uint64>(bsl::atoi(argv[2]))
                             : SIZES[i];
            benchmark<Uint64>("Uint64", n);
            benchmark<bsl::string>("string", n);
            if (argc > 2) {
                break;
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
// ----------------------------------------------------------------------------
