// bdlc_indexmap.t.cpp                                                -*-C++-*-
#include <bdlc_indexmap.h>

#include <bdlc_linkedhashmap.h>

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
#include <bslmf_nestedtraitdeclaration.h>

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
#include <bsl_unordered_map.h>
#include <bsl_utility.h>
#include <bsl_vector.h>

using namespace BloombergLP;
using namespace bsl;

// ============================================================================
//                             TEST PLAN
// ----------------------------------------------------------------------------
//                              Overview
//                              --------
// The component under test defines `bdlc::IndexMap`, an insertion-ordered
// hash map with positional access, implemented on top of the private
// component `bdlc_indexmap_table`.  The general concerns are correctness of
// the value and of the *order* of elements, consistency of the index table
// with the entry array after every operation, allocator usage, exception
// safety, and precondition checking.
//
// The central consistency check, `isConsistent`, verifies through the public
// interface that, for every position `i`, `getIndexOf(nth(i)->first) == i`
// and `find(nth(i)->first) == begin() + i`; it is applied after every
// operation in every test case.
//
// Primary Manipulators:
//  - `insert(const value_type&)`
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
// [ 2] IndexMap();
// [ 2] explicit IndexMap(const allocator_type&);
// [ 2] explicit IndexMap(size_t capacity, const allocator_type& = {});
// [ 2] IndexMap(size_t, const HASH&, const allocator_type& = {});
// [ 2] IndexMap(size_t, const HASH&, const EQUAL&, const alloc& = {});
// [14] IndexMap(INPUT_ITERATOR, INPUT_ITERATOR, const alloc& = {});
// [14] IndexMap(II, II, size_t, const alloc& = {});
// [14] IndexMap(II, II, size_t, const HASH&, const alloc& = {});
// [14] IndexMap(II, II, size_t, const H&, const EQ&, const A& = {});
// [14] IndexMap(initializer_list<value_type>, const alloc& = {});
// [14] IndexMap(initializer_list<vt>, size_t, const alloc& = {});
// [14] IndexMap(init_list<vt>, size_t, const HASH&, const A& = {});
// [14] IndexMap(init_list<vt>, size_t, const H&, const EQ&, const A&);
// [ 7] IndexMap(const IndexMap&, const allocator_type& = {});
// [11] IndexMap(MovableRef<IndexMap>);
// [11] IndexMap(MovableRef<IndexMap>, const allocator_type&);
// [ 2] ~IndexMap();
//
// MANIPULATORS
// [ 9] IndexMap& operator=(const IndexMap&);
// [12] IndexMap& operator=(MovableRef<IndexMap>);
// [14] IndexMap& operator=(initializer_list<value_type>);
// [13] VALUE& operator[](const KEY&);
// [13] VALUE& operator[](MovableRef<KEY>);
// [13] VALUE& at(const KEY&);
// [17] value_type& back();
// [ 4] iterator begin();
// [ 2] void clear();
// [ 4] iterator end();
// [15] size_t erase(const KEY&);
// [15] iterator erase(const_iterator);
// [15] iterator erase(const_iterator, const_iterator);
// [ 4] iterator find(const KEY&);
// [17] value_type& front();
// [ 2] pair<iterator, bool> insert(const value_type&);
// [13] pair<iterator, bool> insert(MovableRef<value_type>);
// [14] void insert(INPUT_ITERATOR, INPUT_ITERATOR);
// [14] void insert(initializer_list<value_type>);
// [13] pair<iterator, bool> insert_or_assign(const KEY&, MAPPED&&);
// [ 4] iterator nth(size_t);
// [17] void pop_back();
// [19] void reserve(size_t);
// [ 2] void reset();
// [15] size_t shiftRemove(const KEY&);
// [15] void shiftRemoveIndex(size_t);
// [18] void sortBy(COMPARATOR);
// [18] void sortKeys();
// [17] void swapIndices(size_t, size_t);
// [16] size_t swapRemove(const KEY&);
// [16] void swapRemoveIndex(size_t);
// [17] void truncate(size_t);
// [ 8] void swap(IndexMap&);
//
// ACCESSORS
// [13] const VALUE& at(const KEY&) const;
// [17] const value_type& back() const;
// [ 4] const_iterator begin() const;
// [ 4] size_t capacity() const;
// [ 4] const_iterator cbegin() const;
// [ 4] const_iterator cend() const;
// [ 4] bool contains(const KEY&) const;
// [ 4] size_t count(const KEY&) const;
// [ 4] bool empty() const;
// [ 4] const_iterator end() const;
// [ 4] const_iterator find(const KEY&) const;
// [17] const value_type& front() const;
// [ 4] size_t getIndexOf(const KEY&) const;
// [ 4] HASH hash_function() const;
// [ 4] EQUAL key_eq() const;
// [ 4] const_iterator nth(size_t) const;
// [ 4] size_t size() const;
// [ 4] allocator_type get_allocator() const;
// [ 5] ostream& print(ostream&, int level = 0, int spl = 4) const;
//
// FREE OPERATORS
// [ 6] bool operator==(const IndexMap&, const IndexMap&);
// [ 6] bool operator!=(const IndexMap&, const IndexMap&);
// [ 5] ostream& operator<<(ostream&, const IndexMap&);
//
// FREE FUNCTIONS
// [ 8] void swap(IndexMap&, IndexMap&);
// ----------------------------------------------------------------------------
// [ 1] BREATHING TEST
// [ 3] TESTING `gg` AND `ggg`
// [10] BDEX STREAMING: not applicable
// [19] CONCERN: growth and collisions preserve order and consistency
// [19] CONCERN: random operations agree with a reference model
// [20] CONCERN: move-only `VALUE` types are supported
// [21] CONCERN: precondition violations are detected
// [22] CONCERN: `IndexMap` has the necessary type traits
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

/// This class provides a comparator of map elements ordering them by the
/// identifier of their keys, in ascending or descending order.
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
        const int l = TTF::getIdentifier(lhs.first);
        const int r = TTF::getIdentifier(rhs.first);
        return d_descending ? r < l : l < r;
    }
};

                          // =====================
                          // struct ValueIdModLess
                          // =====================

/// This class provides a comparator of map elements ordering them by the
/// identifier of their mapped value modulo 3, so that many elements are
/// equivalent (used to verify stability).
template <class VALUE_TYPE>
struct ValueIdModLess {

    // ACCESSORS

    /// Return `true` if the specified `lhs` is ordered before the
    /// specified `rhs`.
    bool operator()(const VALUE_TYPE& lhs, const VALUE_TYPE& rhs) const
    {
        return TTF::getIdentifier(lhs.second) % 3
             < TTF::getIdentifier(rhs.second) % 3;
    }
};

                             // ================
                             // class TestValues
                             // ================

/// This class holds an array of `bsl::pair<const KEY, VALUE>` objects whose
/// keys and values have the identifiers of the letters `A-Z` and `a-z`.
/// The mapped value of each element has the identifier of the key plus the
/// optionally specified offset.
template <class KEY, class VALUE>
class TestValues {

  public:
    // PUBLIC TYPES
    typedef bsl::pair<const KEY, VALUE> ValueType;

    enum { k_NUM_VALUES = 52 };

  private:
    // DATA
    bsls::ObjectBuffer<ValueType>  d_values[k_NUM_VALUES];  // values
    bslma::Allocator              *d_allocator_p;           // allocator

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

    /// Create the values using the specified `allocator`, with mapped
    /// values offset by the optionally specified `valueOffset`.
    explicit TestValues(bslma::Allocator *allocator, int valueOffset = 0)
    : d_allocator_p(allocator)
    {
        for (int i = 0; i < k_NUM_VALUES; ++i) {
            const int id = i < 26 ? 'A' + i : 'a' + i - 26;

            bsls::ObjectBuffer<KEY>   key;
            bsls::ObjectBuffer<VALUE> value;
            TTF::emplace(key.address(), id, allocator);
            TTF::emplace(value.address(), id + valueOffset, allocator);

            bslma::ConstructionUtil::construct(
                                  d_values[i].address(),
                                  allocator,
                                  bslmf::MovableRefUtil::move(key.object()),
                                  bslmf::MovableRefUtil::move(value.object()));

            bslma::DestructionUtil::destroy(key.address());
            bslma::DestructionUtil::destroy(value.address());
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
    const ValueType& operator[](char c) const
    {
        BSLS_ASSERT(0 <= indexOf(c));
        return d_values[indexOf(c)].object();
    }
};

                        // ===========================
                        // function template keyIdAt
                        // ===========================

/// Return the identifier of the key at the specified `index` of the
/// specified `object`.
template <class OBJ>
int keyIdAt(const OBJ& object, bsl::size_t index)
{
    return TTF::getIdentifier(object.begin()[index].first);
}

/// Return the identifier of the mapped value at the specified `index` of
/// the specified `object`.
template <class OBJ>
int valueIdAt(const OBJ& object, bsl::size_t index)
{
    return TTF::getIdentifier(object.begin()[index].second);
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
        const typename OBJ::key_type& key = object.nth(i)->first;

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

/// This class verifies, on destruction, that a map remains consistent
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

/// This class verifies, unless released, that a map still has the value of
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
/// element types.  The map under test has `KEY` and `VALUE` both of the
/// (template parameter) type `TYPE`.
template <class TYPE>
struct TestDriver {

    // TYPES
    typedef bdlc::IndexMap<TYPE, TYPE, TestHash<TYPE>, TestEqual<TYPE> > Obj;
    typedef typename Obj::value_type                       ValueType;
    typedef TestValues<TYPE, TYPE>                         Values;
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

    /// Test `operator[]`, `at`, `insert_or_assign`, and move insertion.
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
            ASSERTV(ti, i, SPEC[i] == valueIdAt(X, i));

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
    const Values W(&sa, 1);  // mapped values offset by one

    const char *const SPEC = "ABCDEFGHIJ";

    if (verbose) printf("\tTesting `operator[](const KEY&)`.\n");
    {
        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        Obj mX(&oa);  const Obj& X = gg(&mX, SPEC, V);

        // Existing key: returns the mapped value, no allocation.
        {
            bslma::TestAllocatorMonitor oam(&oa);
            TYPE&                       ref = mX[V['C'].first];
            ASSERT(&ref == &mX.nth(2)->second);
            ASSERT('C'  == TTF::getIdentifier(ref));
            ASSERT(oam.isTotalSame());
        }

        // New key: appends a default value.
        for (char c = 'K'; c <= 'Z'; ++c) {
            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                UnchangedProctor<Obj> proctor(&X, L_, &sa);

                TYPE& ref = mX[V[c].first];

                proctor.release();

                ASSERTV(c, &ref == &X.back().second);
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(c, c == keyIdAt(X, X.size() - 1));
            ASSERTV(c, isConsistent(X));
        }
        ASSERT(26 == X.size());
    }

    if (verbose) printf("\tTesting `operator[](MovableRef<KEY>)`.\n");
    {
        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        Obj mX(&oa);  const Obj& X = gg(&mX, SPEC, V);

        for (char c = 'A'; c <= 'Z'; ++c) {
            bsls::ObjectBuffer<TYPE> buffer;
            TTF::emplace(buffer.address(), c, &sa);
            bslma::DestructorGuard<TYPE> guard(buffer.address());

            const bsl::size_t SIZE = X.size();

            TYPE& ref = mX[bslmf::MovableRefUtil::move(buffer.object())];

            ASSERTV(c, isConsistent(X));
            ASSERTV(c, c == TTF::getIdentifier(X.nth(c - 'A')->first));
            if (c < 'K') {
                ASSERTV(c, SIZE == X.size());
                ASSERTV(c, c    == TTF::getIdentifier(ref));
            }
            else {
                ASSERTV(c, SIZE + 1 == X.size());
            }
        }
    }

    if (verbose) printf("\tTesting `at`.\n");
    {
        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        Obj mX(&oa);  const Obj& X = gg(&mX, SPEC, V);

        for (char c = 'A'; c <= 'J'; ++c) {
            ASSERTV(c, &mX.at(V[c].first) == &X.nth(c - 'A')->second);
            ASSERTV(c, &X.at(V[c].first)  == &X.nth(c - 'A')->second);
        }

        bool caught = false;
        try {
            mX.at(V['Z'].first);
        }
        catch (const bsl::out_of_range&) {
            caught = true;
        }
        ASSERT(caught);

        caught = false;
        try {
            X.at(V['Z'].first);
        }
        catch (const bsl::out_of_range&) {
            caught = true;
        }
        ASSERT(caught);
        ASSERT(10 == X.size());
    }

    if (verbose) printf("\tTesting `insert_or_assign`.\n");
    {
        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        Obj mX(&oa);  const Obj& X = gg(&mX, SPEC, V);

        // Assign to existing keys: positions unchanged.
        for (char c = 'A'; c <= 'J'; ++c) {
            bsl::pair<Iter, bool> rv = mX.insert_or_assign(W[c].first,
                                                           W[c].second);
            ASSERTV(c, !rv.second);
            ASSERTV(c, rv.first == X.begin() + (c - 'A'));
            ASSERTV(c, c + 1 == valueIdAt(X, c - 'A'));
        }
        ASSERT(SPEC == keysOf(X));

        // Insert new keys.
        for (char c = 'K'; c <= 'T'; ++c) {
            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                UnchangedProctor<Obj> proctor(&X, L_, &sa);

                bsl::pair<Iter, bool> rv = mX.insert_or_assign(W[c].first,
                                                               W[c].second);
                proctor.release();

                ASSERTV(c, rv.second);
                ASSERTV(c, rv.first == X.end() - 1);
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(c, c + 1 == valueIdAt(X, X.size() - 1));
            ASSERTV(c, isConsistent(X));
        }

        // Aliasing: the mapped value refers to an element of the map, and
        // the insertion causes the element array to grow.

        mX.reset();
        gg(&mX, "A", V);
        for (char c = 'B'; c <= 'Z'; ++c) {
            mX.insert_or_assign(V[c].first, X.front().second);
            ASSERTV(c, 'A' == valueIdAt(X, X.size() - 1));
        }
        ASSERT(isConsistent(X));
    }

    if (verbose) printf("\tTesting `insert(MovableRef<value_type>)`.\n");
    {
        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        Obj mX(&oa);  const Obj& X = mX;

        for (char c = 'A'; c <= 'Z'; ++c) {
            bsls::ObjectBuffer<ValueType> buffer;
            bslma::ConstructionUtil::construct(buffer.address(),
                                               &sa,
                                               V[c]);
            bslma::DestructorGuard<ValueType> guard(buffer.address());

            bsl::pair<Iter, bool> rv = mX.insert(
                               bslmf::MovableRefUtil::move(buffer.object()));
            ASSERTV(c, rv.second);
            ASSERTV(c, rv.first == X.end() - 1);
            ASSERTV(c, c == valueIdAt(X, X.size() - 1));

            rv = mX.insert(bslmf::MovableRefUtil::move(buffer.object()));
            ASSERTV(c, !rv.second);
            ASSERTV(c, isConsistent(X));
        }

        // Aliasing: insert an element of the map into itself.

        bsl::pair<Iter, bool> rv = mX.insert(X.nth(3)[0]);
        ASSERT(!rv.second);
        ASSERT(rv.first == X.begin() + 3);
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
                rv = mX.shiftRemove(V[KEY].first);
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(LINE, REMOVED == static_cast<int>(rv));
            ASSERTV(LINE, EXPECTED == keysOf(X));
            ASSERTV(LINE, isConsistent(X));
        }

        // `erase(key)`
        {
            Obj mX(&oa);  const Obj& X = gg(&mX, SPEC, V);

            ASSERTV(LINE, REMOVED == static_cast<int>(mX.erase(V[KEY].first)));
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

                // The map remains usable: reinsert removed keys at the end.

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
                rv = mX.swapRemove(V[KEY].first);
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
            // an empty, consistent map.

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
                ASSERTV(i, j, SPEC[j] == valueIdAt(X, i));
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
            ASSERTV(n, 'A'         == TTF::getIdentifier(X.front().first));
            ASSERTV(n, 'A'         == TTF::getIdentifier(mX.front().first));
            ASSERTV(n, SPEC[n - 1] == TTF::getIdentifier(X.back().first));
            ASSERTV(n, SPEC[n - 1] == TTF::getIdentifier(mX.back().first));
            ASSERTV(n, &X.front()  == X.begin());
            ASSERTV(n, &X.back()   == X.end() - 1);

            mX.pop_back();

            ASSERTV(n, n - 1 == static_cast<int>(X.size()));
            ASSERTV(n, isConsistent(X));
            ASSERTV(n, !X.contains(V[SPEC[n - 1]].first));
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
            for (bsl::size_t i = 0; i < X.size(); ++i) {
                ASSERTV(LINE, i, keyIdAt(X, i) == valueIdAt(X, i));
            }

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

        mX.sortBy(ValueIdModLess<ValueType>());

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

                          // ======================
                          // class BenchVectorIndex
                          // ======================

/// This class implements the usual hand-written alternative to
/// `bdlc::IndexMap`: a `bsl::vector` of (key, value) pairs in insertion
/// order, and a `bsl::unordered_map` from each key to its position.
template <class KEY>
class BenchVectorIndex {

    // PRIVATE TYPES
    typedef bsls::Types::Uint64                     Uint64;
    typedef bsl::pair<KEY, Uint64>                  Entry;
    typedef bsl::unordered_map<KEY, bsl::size_t>    Index;

    // DATA
    bsl::vector<Entry> d_entries;  // entries in insertion order
    Index              d_index;    // position of each key

    // NOT IMPLEMENTED
    BenchVectorIndex(const BenchVectorIndex&);
    BenchVectorIndex& operator=(const BenchVectorIndex&);

  public:
    // TRAITS
    BSLMF_NESTED_TRAIT_DECLARATION(BenchVectorIndex,
                                   bslma::UsesBslmaAllocator);

    // CREATORS

    /// Create an empty object using the specified `allocator`.
    explicit BenchVectorIndex(bslma::Allocator *allocator)
    : d_entries(allocator)
    , d_index(allocator)
    {
    }

    // MANIPULATORS

    /// Append the specified `key` with the specified `value` unless `key`
    /// is present.
    void insert(const KEY& key, Uint64 value)
    {
        if (d_index.insert(bsl::make_pair(key, d_entries.size())).second) {
            d_entries.push_back(Entry(key, value));
        }
    }

    /// Remove the specified `key`, if present, by moving the last entry
    /// into its position, and return the number of entries removed.
    bsl::size_t swapRemove(const KEY& key)
    {
        typename Index::iterator it = d_index.find(key);
        if (it == d_index.end()) {
            return 0;                                                 // RETURN
        }
        const bsl::size_t pos = it->second;
        d_index.erase(it);
        if (pos + 1 != d_entries.size()) {
            d_entries[pos] = bslmf::MovableRefUtil::move(d_entries.back());
            d_index[d_entries[pos].first] = pos;
        }
        d_entries.pop_back();
        return 1;
    }

    // ACCESSORS

    /// Return the address of the value of the specified `key`, or 0 if
    /// `key` is absent.
    const Uint64 *find(const KEY& key) const
    {
        typename Index::const_iterator it = d_index.find(key);
        return it == d_index.end() ? 0 : &d_entries[it->second].second;
    }

    /// Return the entry at the specified `index`.
    const Entry& nth(bsl::size_t index) const
    {
        return d_entries[index];
    }

    /// Return the number of entries.
    bsl::size_t size() const
    {
        return d_entries.size();
    }
};

/// Return the elapsed time of the specified `timer` divided by the
/// specified `count`, in nanoseconds.
double nsPer(const bsls::Stopwatch& timer, bsls::Types::Uint64 count)
{
    return timer.elapsedTime() * 1e9 / static_cast<double>(count);
}

/// Benchmark `bdlc::IndexMap` against `bsl::unordered_map`,
/// `bdlc::LinkedHashMap`, and `BenchVectorIndex`, with the specified
/// `numKeys` keys of the (template parameter) `KEY` type, labelled with the
/// specified `keyName`, and print one line per measurement.
template <class KEY>
void benchmark(const char *keyName, bsls::Types::Uint64 numKeys)
{
    typedef bsls::Types::Uint64                  Uint64;
    typedef bdlc::IndexMap<KEY, Uint64>          IndexMap;
    typedef bsl::unordered_map<KEY, Uint64>      UnorderedMap;
    typedef bdlc::LinkedHashMap<KEY, Uint64>     LinkedMap;
    typedef BenchVectorIndex<KEY>                VectorIndex;

    bslma::NewDeleteAllocator nda;

    const Uint64 k_NUM_OPS = 4000000;
    const Uint64 k_MASK    = (1u << 20) - 1;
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
    for (Uint64 i = 0; i <= k_MASK; ++i) {
        queries.push_back(keys[nextRandom64(&state) % numKeys]);
        positions.push_back(nextRandom64(&state) % numKeys);
    }

    bsls::Stopwatch tIi, tIh, tIm, tIit, tIn, tIe;
    bsls::Stopwatch tUi, tUh, tUm, tUit, tUe;
    bsls::Stopwatch tLi, tLh, tLm, tLit, tLe;
    bsls::Stopwatch tVi, tVh, tVm, tVit, tVn, tVe;
    Uint64          sI = 0, sU = 0, sL = 0, sV = 0;

    for (Uint64 r = 0; r < reps; ++r) {
        IndexMap     im(&nda);
        UnorderedMap um(&nda);
        LinkedMap    lm(&nda);
        VectorIndex  vi(&nda);

        tIi.start();
        for (Uint64 i = 0; i < numKeys; ++i) {
            im[keys[i]] = i;
        }
        tIi.stop();

        tUi.start();
        for (Uint64 i = 0; i < numKeys; ++i) {
            um[keys[i]] = i;
        }
        tUi.stop();

        tLi.start();
        for (Uint64 i = 0; i < numKeys; ++i) {
            lm[keys[i]] = i;
        }
        tLi.stop();

        tVi.start();
        for (Uint64 i = 0; i < numKeys; ++i) {
            vi.insert(keys[i], i);
        }
        tVi.stop();

        if (0 == r) {
            tIh.start();
            for (Uint64 i = 0; i < k_NUM_OPS; ++i) {
                sI += im.find(queries[i & k_MASK])->second;
            }
            tIh.stop();

            tUh.start();
            for (Uint64 i = 0; i < k_NUM_OPS; ++i) {
                sU += um.find(queries[i & k_MASK])->second;
            }
            tUh.stop();

            tLh.start();
            for (Uint64 i = 0; i < k_NUM_OPS; ++i) {
                sL += lm.peek(queries[i & k_MASK])->second;
            }
            tLh.stop();

            tVh.start();
            for (Uint64 i = 0; i < k_NUM_OPS; ++i) {
                sV += *vi.find(queries[i & k_MASK]);
            }
            tVh.stop();

            tIm.start();
            for (Uint64 i = 0; i < k_NUM_OPS; ++i) {
                sI += im.find(absent[i % numKeys]) == im.end();
            }
            tIm.stop();

            tUm.start();
            for (Uint64 i = 0; i < k_NUM_OPS; ++i) {
                sU += um.find(absent[i % numKeys]) == um.end();
            }
            tUm.stop();

            tLm.start();
            for (Uint64 i = 0; i < k_NUM_OPS; ++i) {
                sL += lm.peek(absent[i % numKeys]) == lm.end();
            }
            tLm.stop();

            tVm.start();
            for (Uint64 i = 0; i < k_NUM_OPS; ++i) {
                sV += 0 == vi.find(absent[i % numKeys]);
            }
            tVm.stop();

            tIn.start();
            for (Uint64 i = 0; i < k_NUM_OPS; ++i) {
                sI += im.nth(positions[i & k_MASK])->second;
            }
            tIn.stop();

            tVn.start();
            for (Uint64 i = 0; i < k_NUM_OPS; ++i) {
                sV += vi.nth(positions[i & k_MASK]).second;
            }
            tVn.stop();
        }

        const Uint64 iterReps = (4000000 + numKeys - 1) / numKeys;

        tIit.start();
        for (Uint64 k = 0; k < iterReps; ++k) {
            for (typename IndexMap::const_iterator it = im.begin();
                 it != im.end();
                 ++it) {
                sI += it->second;
            }
        }
        tIit.stop();

        tUit.start();
        for (Uint64 k = 0; k < iterReps; ++k) {
            for (typename UnorderedMap::const_iterator it = um.begin();
                 it != um.end();
                 ++it) {
                sU += it->second;
            }
        }
        tUit.stop();

        tLit.start();
        for (Uint64 k = 0; k < iterReps; ++k) {
            for (typename LinkedMap::const_iterator it = lm.begin();
                 it != lm.end();
                 ++it) {
                sL += it->second;
            }
        }
        tLit.stop();

        tVit.start();
        for (Uint64 k = 0; k < iterReps; ++k) {
            for (bsl::size_t i = 0; i < vi.size(); ++i) {
                sV += vi.nth(i).second;
            }
        }
        tVit.stop();

        tIe.start();
        for (Uint64 i = 0; i < numKeys; ++i) {
            sI += im.swapRemove(keys[i]);
        }
        tIe.stop();

        tUe.start();
        for (Uint64 i = 0; i < numKeys; ++i) {
            sU += um.erase(keys[i]);
        }
        tUe.stop();

        tLe.start();
        for (Uint64 i = 0; i < numKeys; ++i) {
            sL += lm.erase(keys[i]);
        }
        tLe.stop();

        tVe.start();
        for (Uint64 i = 0; i < numKeys; ++i) {
            sV += vi.swapRemove(keys[i]);
        }
        tVe.stop();
    }

    // Memory.

    bsls::Types::Int64 bytesI, bytesU, bytesL, bytesV;
    {
        bslma::TestAllocator ta("bench", false);
        IndexMap             im(&ta);
        for (Uint64 i = 0; i < numKeys; ++i) {
            im[keys[i]] = i;
        }
        bytesI = ta.numBytesInUse();
    }
    {
        bslma::TestAllocator ta("bench", false);
        UnorderedMap         um(&ta);
        for (Uint64 i = 0; i < numKeys; ++i) {
            um[keys[i]] = i;
        }
        bytesU = ta.numBytesInUse();
    }
    {
        bslma::TestAllocator ta("bench", false);
        LinkedMap            lm(&ta);
        for (Uint64 i = 0; i < numKeys; ++i) {
            lm[keys[i]] = i;
        }
        bytesL = ta.numBytesInUse();
    }
    {
        bslma::TestAllocator ta("bench", false);
        VectorIndex          vi(&ta);
        for (Uint64 i = 0; i < numKeys; ++i) {
            vi.insert(keys[i], i);
        }
        bytesV = ta.numBytesInUse();
    }

    const double N  = static_cast<double>(numKeys);
    const Uint64 NR = numKeys * reps;
    const Uint64 NI = NR * ((4000000 + numKeys - 1) / numKeys);
    printf("%-6s n=%-8llu (ns/op)   IndexMap unordered   Linked vec+umap\n",
           keyName,
           static_cast<unsigned long long>(numKeys));
    printf("  insert               %8.1f %8.1f %8.1f %8.1f\n",
           nsPer(tIi, NR), nsPer(tUi, NR), nsPer(tLi, NR), nsPer(tVi, NR));
    printf("  find hit             %8.1f %8.1f %8.1f %8.1f\n",
           nsPer(tIh, k_NUM_OPS), nsPer(tUh, k_NUM_OPS),
           nsPer(tLh, k_NUM_OPS), nsPer(tVh, k_NUM_OPS));
    printf("  find miss            %8.1f %8.1f %8.1f %8.1f\n",
           nsPer(tIm, k_NUM_OPS), nsPer(tUm, k_NUM_OPS),
           nsPer(tLm, k_NUM_OPS), nsPer(tVm, k_NUM_OPS));
    printf("  nth (random index)   %8.1f        -        - %8.1f\n",
           nsPer(tIn, k_NUM_OPS), nsPer(tVn, k_NUM_OPS));
    printf("  iterate (per elem)   %8.2f %8.2f %8.2f %8.2f\n",
           nsPer(tIit, NI), nsPer(tUit, NI), nsPer(tLit, NI), nsPer(tVit, NI));
    printf("  erase (swapRemove)   %8.1f %8.1f %8.1f %8.1f\n",
           nsPer(tIe, NR), nsPer(tUe, NR), nsPer(tLe, NR), nsPer(tVe, NR));
    printf("  bytes/key            %8.1f %8.1f %8.1f %8.1f\n",
           static_cast<double>(bytesI) / N,
           static_cast<double>(bytesU) / N,
           static_cast<double>(bytesL) / N,
           static_cast<double>(bytesV) / N);
    if (veryVerbose) {
        P_(sI) P_(sU) P_(sL) P(sV)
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

///Example 1: Counting Words in Order of First Appearance
/// - - - - - - - - - - - - - - - - - - - - - - - - - - -
// Suppose we want to count the occurrences of each word in a text, and to
// report the counts in the order in which the words first appear.
//
// First, we define the type of the map and the input text:
// ```
    typedef bdlc::IndexMap<bsl::string, int> WordCounts;

    const char *const text[] = {
        "the", "quick", "brown", "fox", "jumps", "over", "the", "lazy", "dog",
        "the", "fox"
    };
    const bsl::size_t numWords = sizeof text / sizeof *text;
// ```
// Then, we create a map and count each word using `operator[]`, which inserts
// a value-initialized count the first time a word is seen:
// ```
    bslma::TestAllocator oa("object", veryVeryVeryVerbose);

    WordCounts counts(&oa);

    for (bsl::size_t i = 0; i < numWords; ++i) {
        ++counts[text[i]];
    }

    ASSERT(8 == counts.size());
// ```
// Next, we observe that the elements are kept in order of first appearance,
// and can be accessed either by key or by position:
// ```
    ASSERT("the"   == counts.nth(0)->first);
    ASSERT(3       == counts.nth(0)->second);
    ASSERT("quick" == counts.nth(1)->first);
    ASSERT("dog"   == counts.nth(7)->first);
    ASSERT(3       == counts.getIndexOf("fox"));
    ASSERT(2       == counts["fox"]);
// ```
// Then, we remove "quick" with `shiftRemove`, which preserves the order of
// the remaining words:
// ```
    ASSERT(1       == counts.shiftRemove("quick"));
    ASSERT("brown" == counts.nth(1)->first);
    ASSERT(2       == counts.getIndexOf("fox"));
// ```
// Next, we remove "the" with `swapRemove`, which runs in constant time by
// moving the last word, "dog", into the vacated position:
// ```
    ASSERT(1     == counts.swapRemove("the"));
    ASSERT("dog" == counts.nth(0)->first);
    ASSERT(6     == counts.size());
// ```
// Finally, we sort the words alphabetically, and print them:
// ```
    counts.sortKeys();

    ASSERT("brown" == counts.front().first);
    ASSERT("over"  == counts.back().first);

    if (verbose) {
        for (WordCounts::const_iterator it  = counts.begin();
                                        it != counts.end();
                                        ++it) {
            bsl::cout << it->first << ": " << it->second << bsl::endl;
        }
    }
// ```
// Standard output shows:
// ```
// brown: 1
// dog: 1
// fox: 2
// jumps: 1
// lazy: 1
// over: 1
// ```
      } break;
      case 22: {
        // --------------------------------------------------------------------
        // TYPE TRAITS
        //
        // Concerns:
        // 1. `IndexMap` declares the `bslma::UsesBslmaAllocator` and
        //    `bslalg::HasStlIterators` traits.
        //
        // 2. The iterators are random-access (pointer) iterators.
        //
        // Plan:
        // 1. Use `BSLMF_ASSERT` to verify the traits and iterator types.
        //    (C-1,2)
        //
        // Testing:
        //   CONCERN: `IndexMap` has the necessary type traits
        // --------------------------------------------------------------------

        if (verbose) printf("\nTYPE TRAITS"
                            "\n===========\n");

        typedef bdlc::IndexMap<int, bsl::string> Obj;

        BSLMF_ASSERT(bslma::UsesBslmaAllocator<Obj>::value);
        BSLMF_ASSERT(bslalg::HasStlIterators<Obj>::value);
        typedef bsl::pair<const int, bsl::string> Pair;

        BSLMF_ASSERT((bsl::is_same<Obj::iterator,       Pair *>::value));
        BSLMF_ASSERT((bsl::is_same<Obj::const_iterator,
                                   const Pair *>::value));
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

        typedef bdlc::IndexMap<int, int> Obj;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other",  veryVeryVeryVerbose);

        bsls::AssertTestHandlerGuard hG;

        Obj mE(&oa);  const Obj& E = mE;
        Obj mX(&oa);  const Obj& X = mX;
        mX[1] = 1;
        mX[2] = 2;
        mX[3] = 3;

        ASSERT_SAFE_FAIL(mE.front());
        ASSERT_SAFE_FAIL(E.front());
        ASSERT_SAFE_FAIL(mE.back());
        ASSERT_SAFE_FAIL(E.back());
        ASSERT_SAFE_FAIL(mE.pop_back());
        ASSERT_SAFE_PASS(mX.front());
        ASSERT_SAFE_PASS(X.back());

        ASSERT_SAFE_FAIL(mX.nth(3));
        ASSERT_SAFE_FAIL(X.nth(3));
        ASSERT_SAFE_PASS(mX.nth(2));
        ASSERT_SAFE_PASS(X.nth(0));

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

        Obj mZ(&za);
        ASSERT_SAFE_FAIL(mX.swap(mZ));
        ASSERT_SAFE_PASS(mX.swap(mE));
      } break;
      case 20: {
        // --------------------------------------------------------------------
        // MOVE-ONLY VALUE TYPES
        //
        // Concerns:
        // 1. A map whose `VALUE` is a move-only, allocator-aware type (and
        //    whose `KEY` is an allocator-aware, copyable type) can be
        //    populated with move insertion and `operator[]`, and supports
        //    every operation that relocates elements.
        //
        // 2. Moved-in elements use the map's allocator.
        //
        // 3. Moving a map to an object using a different allocator moves
        //    each element into memory from the new allocator, leaves the
        //    source empty, and is exception neutral (the source is left
        //    empty if an exception is thrown).
        //
        // Plan:
        // 1. Use `bsltf::AllocTestType` for `KEY` and
        //    `bsltf::MoveOnlyAllocTestType` for `VALUE` (in C++03,
        //    `bsltf::MovableAllocTestType`), and exercise
        //    insertion, removal, reordering, and moving the map, verifying
        //    consistency after each operation.  (C-1,2)
        //
        // 2. Move-construct and move-assign a map using a different
        //    allocator, inside the exception-test macros.  (C-3)
        //
        // Testing:
        //   CONCERN: move-only `VALUE` types are supported
        // --------------------------------------------------------------------

        if (verbose) printf("\nMOVE-ONLY VALUE TYPES"
                            "\n=====================\n");

        typedef bsltf::AllocTestType                          Key;
#if defined(BSLMF_MOVABLEREF_USES_RVALUE_REFERENCES)
        typedef bsltf::MoveOnlyAllocTestType                  Type;
#else
        // In C++03, `bsl::pair<const KEY, VALUE>` is reported as copy
        // constructible whatever `VALUE` is, so relocating the elements of
        // the map copies them, and `VALUE` must be copyable.

        typedef bsltf::MovableAllocTestType                   Type;
#endif
        typedef bdlc::IndexMap<Key, Type, TestHash<Key> >     Obj;
        typedef Obj::value_type                               ValueType;

        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator za("other",   veryVeryVeryVerbose);
        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);

        {
            Obj mX(&oa);  const Obj& X = mX;

            for (int i = 0; i < 40; ++i) {
                Type value(i + 100, &sa);
                mX[Key(i, &sa)] = bslmf::MovableRefUtil::move(value);
                ASSERTV(i, isConsistent(X));
                ASSERTV(i, &oa == X.nth(i)->first.allocator());
                ASSERTV(i, &oa == X.nth(i)->second.allocator());
            }
            ASSERT(40 == X.size());

            {
                Key       key(40, &sa);
                Type      value(140, &sa);
                ValueType v(bslmf::MovableRefUtil::move(key),
                            bslmf::MovableRefUtil::move(value),
                            &sa);

                bsl::pair<Obj::iterator, bool> rv =
                                     mX.insert(bslmf::MovableRefUtil::move(v));
                ASSERT(rv.second);
                ASSERT(41 == X.size());
                ASSERT(&oa == X.back().second.allocator());
                ASSERT(140 == X.back().second.data());

                Key       key3(40, &sa);
                Type      value2(999, &sa);
                ValueType w(key3, bslmf::MovableRefUtil::move(value2), &sa);
                rv = mX.insert(bslmf::MovableRefUtil::move(w));
                ASSERT(!rv.second);
                ASSERT(140 == rv.first->second.data());
                ASSERT(X.end() - 1 == rv.first);
            }

            ASSERT(1 == mX.shiftRemove(Key(0, &sa)));
            ASSERT(1 == mX.swapRemove(Key(1, &sa)));
            ASSERT(isConsistent(X));
            ASSERT(40 == X.nth(0)->first.data());

            mX.swapIndices(0, 5);
            ASSERT(isConsistent(X));

            mX.sortBy(IdLess<ValueType>());
            ASSERT(isConsistent(X));
            for (bsl::size_t i = 0; i + 1 < X.size(); ++i) {
                ASSERTV(i,
                        X.nth(i)->first.data() < X.nth(i + 1)->first.data());
                ASSERTV(i, X.nth(i)->first.data() + 100
                                                   == X.nth(i)->second.data());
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
        }
        ASSERT(0 == oa.numBlocksInUse());

        if (verbose) printf("\tMove to a different allocator.\n");
        {
            const int N = 20;

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(za) {
                Obj mX(&oa);  const Obj& X = mX;
                for (int i = 0; i < N; ++i) {
                    Type value(i + 100, &sa);
                    mX[Key(i, &sa)] = bslmf::MovableRefUtil::move(value);
                }

                bslma::TestAllocatorMonitor oam(&oa);

                Obj        mY(bslmf::MovableRefUtil::move(mX), &za);
                const Obj& Y = mY;

                ASSERT(0 == X.size());
                ASSERT(isConsistent(X));
                ASSERT(N == static_cast<int>(Y.size()));
                ASSERT(isConsistent(Y));
                for (int i = 0; i < N; ++i) {
                    ASSERTV(i, i       == Y.nth(i)->first.data());
                    ASSERTV(i, i + 100 == Y.nth(i)->second.data());
                    ASSERTV(i, &za == Y.nth(i)->second.allocator());
                }
                ASSERT(oam.isTotalSame());
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            ASSERT(0 == oa.numBlocksInUse());
            ASSERT(0 == za.numBlocksInUse());

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(za) {
                Obj mX(&oa);  const Obj& X = mX;
                for (int i = 0; i < N; ++i) {
                    Type value(i + 100, &sa);
                    mX[Key(i, &sa)] = bslmf::MovableRefUtil::move(value);
                }
                Obj mY(&za);  const Obj& Y = mY;

                Type value(199, &sa);
                mY[Key(99, &sa)] = bslmf::MovableRefUtil::move(value);

                bool done = false;
                {
                    ConsistencyProctor<Obj> xProctor(&X, L_);
                    ConsistencyProctor<Obj> yProctor(&Y, L_);

                    mY = bslmf::MovableRefUtil::move(mX);
                    done = true;
                }
                ASSERT(done);
                ASSERT(0 == X.size());
                ASSERT(N == static_cast<int>(Y.size()));
                for (int i = 0; i < N; ++i) {
                    ASSERTV(i, i + 100 == Y.nth(i)->second.data());
                    ASSERTV(i, &za == Y.nth(i)->second.allocator());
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
        //    already sufficient, and throws `bsl::length_error` beyond the
        //    maximum size, 2^32 - 1.
        //
        // 3. The map is correct when all keys have the same hash value.
        //
        // 4. Repeated insertions and removals (creating erased slots) do not
        //    cause unbounded growth, and the map stays consistent.
        //
        // 5. Any sequence of operations produces the same sequence of
        //    elements as a simple reference model.
        //
        // Plan:
        // 1. Insert many elements, verifying order and consistency after
        //    each insertion.  (C-1)
        //
        // 2. Call `reserve` for various sizes and verify the capacity and
        //    absence of allocation on subsequent insertion.  (C-2)
        //
        // 3. Use a hash functor returning a constant.  (C-3)
        //
        // 4. Alternately insert and remove elements many times, and verify
        //    the capacity stays bounded.  (C-4)
        //
        // 5. Apply a pseudo-random sequence of operations to a map and to a
        //    `bsl::vector` of pairs used as a model, comparing after every
        //    operation.  (C-5)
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
            typedef bdlc::IndexMap<int, int> Obj;

            Obj mX(&oa);  const Obj& X = mX;

            for (int i = 0; i < 2000; ++i) {
                const int key = (i * 7919) % 2003;

                ASSERTV(i, mX.insert(Obj::value_type(key, i)).second);
                ASSERTV(i, i + 1 == static_cast<int>(X.size()));
                ASSERTV(i, key == X.back().first);
                if (0 == i % 97 || i < 70) {
                    ASSERTV(i, isConsistent(X));
                    for (int j = 0; j <= i; ++j) {
                        ASSERTV(i, j, j == X.nth(j)->second);
                    }
                }
            }
            ASSERT(isConsistent(X));
        }

        if (verbose) printf("\tTesting `reserve`.\n");
        {
            typedef bdlc::IndexMap<int, int> Obj;

            for (int n = 0; n < 300; n += 7) {
                Obj mX(&oa);  const Obj& X = mX;
                for (int i = 0; i < n / 2; ++i) {
                    mX[i] = i;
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
                    mX[i] = i;
                }
                ASSERTV(n, oam.isTotalSame());
                ASSERTV(n, isConsistent(X));
            }
        }

        if (verbose) printf("\tTesting the maximum size.\n");
        if (sizeof(bsl::size_t) > 4) {
            typedef bdlc::IndexMap<int, int> Obj;

            Obj mX(&oa);  const Obj& X = mX;
            mX[1] = 1;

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
            typedef bdlc::IndexMap<int, int, ConstantHash<int> > Obj;

            for (int h = 0; h < 3; ++h) {
                const bsl::size_t HASH = 0 == h ? 0
                                       : 1 == h ? ~static_cast<bsl::size_t>(0)
                                       : static_cast<bsl::size_t>(0x55);

                Obj mX(0, ConstantHash<int>(HASH), &oa);  const Obj& X = mX;

                for (int i = 0; i < 100; ++i) {
                    mX[i] = -i;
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
                mX.sortKeys();
                ASSERTV(h, isConsistent(X));
                for (bsl::size_t i = 0; i + 1 < X.size(); ++i) {
                    ASSERTV(h, i, X.nth(i)->first < X.nth(i + 1)->first);
                    ASSERTV(h, i, X.nth(i)->first == -X.nth(i)->second);
                }
            }
        }

        if (verbose) printf("\tTesting insert/remove churn.\n");
        {
            typedef bdlc::IndexMap<int, int> Obj;

            Obj mX(&oa);  const Obj& X = mX;

            for (int i = 0; i < 50; ++i) {
                mX[i] = i;
            }
            const bsl::size_t CAP = X.capacity();

            for (int i = 50; i < 20000; ++i) {
                mX[i] = i;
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
            typedef bdlc::IndexMap<int, int>   Obj;
            typedef bsl::pair<int, int>        Pair;
            typedef bsl::vector<Pair>          Model;

            Obj   mX(&oa);  const Obj& X = mX;
            Model model(&oa);

            unsigned int seed = 12345;
            for (int iteration = 0; iteration < 20000; ++iteration) {
                seed = seed * 1103515245u + 12345u;
                const unsigned int r   = seed >> 8;
                const int          op  = r % 10;
                const int          key = static_cast<int>((r >> 4) % 64);

                Model::iterator mit = model.begin();
                while (mit != model.end() && mit->first != key) {
                    ++mit;
                }
                const bool present = mit != model.end();

                switch (op) {
                  case 0:
                  case 1:
                  case 2: {
                    const bool inserted =
                             mX.insert(Obj::value_type(key, iteration)).second;
                    ASSERTV(iteration, inserted == !present);
                    if (!present) {
                        model.push_back(Pair(key, iteration));
                    }
                  } break;
                  case 3: {
                    mX.insert_or_assign(key, iteration);
                    if (present) {
                        mit->second = iteration;
                    }
                    else {
                        model.push_back(Pair(key, iteration));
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
                        bsl::swap(model[i], model[j]);
                    }
                  } break;
                  case 7: {
                    if (0 == (r >> 16) % 8) {
                        mX.sortKeys();
                        bsl::stable_sort(model.begin(), model.end());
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
                bool same = model.size() == X.size();
                for (bsl::size_t i = 0; same && i < model.size(); ++i) {
                    same = model[i].first  == X.nth(i)->first
                        && model[i].second == X.nth(i)->second;
                }
                ASSERTV(iteration, same);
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
        // 1. `sortBy` orders the elements by the supplied comparator, keeps
        //    each key with its mapped value, and is stable.
        //
        // 2. `sortKeys` orders the elements by `operator<` on `KEY`.
        //
        // 3. The index table is consistent after sorting.
        //
        // 4. If an exception is thrown, the map remains consistent and no
        //    memory is leaked.
        //
        // Plan:
        // 1. Using a table of specs, sort in ascending and descending order
        //    for many element types, under exception injection.  (C-1,3,4)
        //
        // 2. Sort with a comparator with many equivalent elements and verify
        //    stability.  (C-1)
        //
        // 3. Sort a map with `bsl::string` keys using `sortKeys`.  (C-2)
        //
        // Testing:
        //   void sortBy(COMPARATOR);
        //   void sortKeys();
        // --------------------------------------------------------------------

        if (verbose) printf("\nSORTING"
                            "\n=======\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(
                                TestDriver,
                                testCase18,
                                BSLTF_TEMPLATETESTFACILITY_TEST_TYPES_REGULAR);

        {
            bslma::TestAllocator oa("object", veryVeryVeryVerbose);

            typedef bdlc::IndexMap<bsl::string, int> Obj;

            Obj mX(&oa);  const Obj& X = mX;
            mX["pear"]   = 1;
            mX["apple"]  = 2;
            mX["zebra"]  = 3;
            mX["banana"] = 4;

            mX.sortKeys();

            ASSERT("apple"  == X.nth(0)->first);
            ASSERT(2        == X.nth(0)->second);
            ASSERT("banana" == X.nth(1)->first);
            ASSERT("pear"   == X.nth(2)->first);
            ASSERT("zebra"  == X.nth(3)->first);
            ASSERT(isConsistent(X));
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
        //    map, under exception injection.  (C-1,5)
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
        //   value_type& front();
        //   value_type& back();
        //   const value_type& front() const;
        //   const value_type& back() const;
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
        // 5. If moving the last element throws, the map remains consistent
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
        //    the whole map.
        //
        // 4. The index table is consistent after each removal, and the map
        //    remains usable.
        //
        // 5. If shifting an element throws, the map remains consistent and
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
        //   iterator erase(const_iterator);
        //   iterator erase(const_iterator, const_iterator);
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
        // 3. All memory comes from the object allocator.
        //
        // Plan:
        // 1. Construct maps from an array of pairs containing duplicates
        //    with each constructor and verify the value and attributes.
        //    (C-1,3)
        //
        // 2. Repeat with initializer lists when supported.  (C-2,3)
        //
        // Testing:
        //   IndexMap(INPUT_ITERATOR, INPUT_ITERATOR, const alloc& = {});
        //   IndexMap(II, II, size_t, const alloc& = {});
        //   IndexMap(II, II, size_t, const HASH&, const alloc& = {});
        //   IndexMap(II, II, size_t, const H&, const EQ&, const A& = {});
        //   IndexMap(initializer_list<value_type>, const alloc& = {});
        //   IndexMap(initializer_list<vt>, size_t, const alloc& = {});
        //   IndexMap(init_list<vt>, size_t, const HASH&, const A& = {});
        //   IndexMap(init_list<vt>, size_t, const H&, const EQ&, const A&);
        //   IndexMap& operator=(initializer_list<value_type>);
        //   void insert(INPUT_ITERATOR, INPUT_ITERATOR);
        //   void insert(initializer_list<value_type>);
        // --------------------------------------------------------------------

        if (verbose) printf("\nRANGE AND INITIALIZER-LIST INSERTION"
                            "\n====================================\n");

        typedef TestHash<int>                            Hash;
        typedef TestEqual<int>                           Equal;
        typedef bdlc::IndexMap<int, int, Hash, Equal>    Obj;
        typedef Obj::value_type                          ValueType;

        const ValueType DATA[] = {
            ValueType(5, 50), ValueType(3, 30), ValueType(5, 51),
            ValueType(1, 10), ValueType(3, 31), ValueType(9, 90)
        };
        const int       NUM_DATA = static_cast<int>(sizeof DATA /
                                                    sizeof *DATA);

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
                ASSERTV(i, 5  == X.nth(0)->first);
                ASSERTV(i, 50 == X.nth(0)->second);
                ASSERTV(i, 3  == X.nth(1)->first);
                ASSERTV(i, 30 == X.nth(1)->second);
                ASSERTV(i, 1  == X.nth(2)->first);
                ASSERTV(i, 9  == X.nth(3)->first);
                ASSERTV(i, &oa == X.get_allocator().mechanism());
                ASSERTV(i, isConsistent(X));
            }
            ASSERT(100 <= B.capacity());
            ASSERT(4 == C.hash_function().seed());
            ASSERT(4 == D.hash_function().seed());
            ASSERT(5 == D.key_eq().id());

            Obj mX(&oa);  const Obj& X = mX;
            mX[9] = 0;
            mX.insert(DATA, DATA + NUM_DATA);
            ASSERT(4 == X.size());
            ASSERT(9 == X.nth(0)->first);
            ASSERT(5 == X.nth(1)->first);
            ASSERT(isConsistent(X));

            // Exception safety of range construction.

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                const Obj Y(DATA, DATA + NUM_DATA, &oa);
                ASSERT(A == Y);
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
        }
#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
        {
            const Obj A({ {5, 50}, {3, 30}, {5, 51} }, &oa);
            const Obj B({ {5, 50}, {3, 30}, {5, 51} }, 100, &oa);
            const Obj C({ {5, 50}, {3, 30}, {5, 51} }, 0, Hash(4), &oa);
            const Obj D({ {5, 50}, {3, 30}, {5, 51} },
                        0,
                        Hash(4),
                        Equal(5),
                        &oa);

            const Obj *OBJS[] = { &A, &B, &C, &D };
            for (int i = 0; i < 4; ++i) {
                const Obj& X = *OBJS[i];
                ASSERTV(i, 2  == X.size());
                ASSERTV(i, 5  == X.nth(0)->first);
                ASSERTV(i, 50 == X.nth(0)->second);
                ASSERTV(i, 3  == X.nth(1)->first);
                ASSERTV(i, &oa == X.get_allocator().mechanism());
                ASSERTV(i, isConsistent(X));
            }
            ASSERT(100 <= B.capacity());
            ASSERT(5 == D.key_eq().id());

            Obj mX(0, Hash(6), &oa);  const Obj& X = mX;
            mX.insert({ {7, 70}, {5, 50}, {7, 71} });
            ASSERT(2 == X.size());
            ASSERT(7 == X.nth(0)->first);

            Obj *mR = &(mX = { {1, 10}, {2, 20} });
            ASSERT(mR == &mX);
            ASSERT(2 == X.size());
            ASSERT(1 == X.nth(0)->first);
            ASSERT(2 == X.nth(1)->first);
            ASSERT(6 == X.hash_function().seed());
            ASSERT(&oa == X.get_allocator().mechanism());
            ASSERT(isConsistent(X));
        }
#endif
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 13: {
        // --------------------------------------------------------------------
        // ELEMENT ACCESS AND INSERTION BY KEY
        //
        // Concerns:
        // 1. `operator[]` returns the mapped value of an existing key without
        //    allocating, and otherwise appends a value-initialized element.
        //
        // 2. The `MovableRef<KEY>` overload of `operator[]` moves the key in.
        //
        // 3. `at` returns the mapped value or throws `bsl::out_of_range`.
        //
        // 4. `insert_or_assign` assigns in place for an existing key (leaving
        //    its position unchanged) and appends otherwise, including when
        //    the mapped value aliases an element of the map.
        //
        // 5. `insert(MovableRef<value_type>)` appends a moved value.
        //
        // 6. Insertion provides the strong exception guarantee.
        //
        // Plan:
        // 1. For many element types, exercise each method on maps built from
        //    specs, with exception injection where allocation occurs.
        //    (C-1..6)
        //
        // Testing:
        //   VALUE& operator[](const KEY&);
        //   VALUE& operator[](MovableRef<KEY>);
        //   VALUE& at(const KEY&);
        //   const VALUE& at(const KEY&) const;
        //   pair<iterator, bool> insert(MovableRef<value_type>);
        //   pair<iterator, bool> insert_or_assign(const KEY&, MAPPED&&);
        // --------------------------------------------------------------------

        if (verbose) printf("\nELEMENT ACCESS AND INSERTION BY KEY"
                            "\n===================================\n");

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
        //   IndexMap& operator=(MovableRef<IndexMap>);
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
        //   IndexMap(MovableRef<IndexMap>);
        //   IndexMap(MovableRef<IndexMap>, const allocator_type&);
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
        // 1. Not applicable: `IndexMap` does not support BDEX streaming.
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
        //   IndexMap& operator=(const IndexMap&);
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
        //   void swap(IndexMap&);
        //   void swap(IndexMap&, IndexMap&);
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
        //   IndexMap(const IndexMap&, const allocator_type& = {});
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
        // 1. Two maps compare equal if and only if they have the same
        //    elements in the same order.
        //
        // 2. The hasher, equality functor, allocator, and capacity are not
        //    salient.
        //
        // 3. `operator!=` is the negation of `operator==`, and both are
        //    symmetric.
        //
        // Plan:
        // 1. Compare maps built from all pairs of a table of specs, using
        //    different allocators, hashers, and capacities.  (C-1..3)
        //
        // Testing:
        //   bool operator==(const IndexMap&, const IndexMap&);
        //   bool operator!=(const IndexMap&, const IndexMap&);
        // --------------------------------------------------------------------

        if (verbose) printf("\nEQUALITY-COMPARISON OPERATORS"
                            "\n=============================\n");

        typedef bsltf::AllocTestType                                   Type;
        typedef bdlc::IndexMap<Type, Type, TestHash<Type>,
                               TestEqual<Type> >                       Obj;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator za("other",   veryVeryVeryVerbose);

        const TestValues<Type, Type> V(&sa);
        const TestValues<Type, Type> W(&sa, 1);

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

        // Same keys, different mapped values.

        Obj mX(&oa);  const Obj& X = gg(&mX, "ABC", V);
        Obj mY(&oa);  const Obj& Y = gg(&mY, "ABC", W);
        ASSERT(!(X == Y));
        ASSERT(  X != Y);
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
        //   ostream& operator<<(ostream&, const IndexMap&);
        // --------------------------------------------------------------------

        if (verbose) printf("\nPRINT AND OUTPUT OPERATOR"
                            "\n=========================\n");

        typedef bdlc::IndexMap<int, int> Obj;

        // `bsl::ostringstream::str` returns a temporary string that uses the
        // default allocator; install a local default allocator for it.

        bslma::TestAllocator         da("default", veryVeryVeryVerbose);
        bslma::DefaultAllocatorGuard dag(&da);
        bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);

        Obj mX(&oa);  const Obj& X = mX;
        mX[3] = 30;
        mX[1] = 10;

        static const struct {
            int         d_line;
            int         d_level;
            int         d_spl;
            const char *d_expected;
        } DATA[] = {
            { L_,  0,  0, "[\n[\n3\n30\n]\n[\n1\n10\n]\n]\n"                 },
            { L_,  0, -1, "[ [ 3 30 ] [ 1 10 ] ]"                            },
            { L_,  1,  2, "  [\n    [\n      3\n      30\n    ]\n"
                          "    [\n      1\n      10\n    ]\n  ]\n"           },
            { L_, -1,  2, "[\n    [\n      3\n      30\n    ]\n"
                          "    [\n      1\n      10\n    ]\n  ]\n"           },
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
            ASSERTV(os.str(), "[ [ 3 30 ] [ 1 10 ] ]" == os.str());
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
        // 1. Each accessor returns the expected value for maps of various
        //    sizes, and lookup accessors agree with each other.
        //
        // 2. Lookup of an absent key returns `end()` / `size()` / `false` /
        //    0.
        //
        // 3. Accessors do not allocate.
        //
        // Plan:
        // 1. For each spec, verify every accessor against the spec, and
        //    against keys not in the map, with an allocator monitor.
        //    (C-1..3)
        //
        // Testing:
        //   iterator begin();
        //   iterator end();
        //   iterator find(const KEY&);
        //   iterator nth(size_t);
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
        typedef bdlc::IndexMap<Type, Type, TestHash<Type>,
                               TestEqual<Type> >                       Obj;

        bslma::TestAllocator         sa("scratch", veryVeryVeryVerbose);
        const TestValues<Type, Type> V(&sa);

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
                const Type& KEY = V[SPEC[i]].first;

                ASSERTV(ti, i, X.nth(i)    == X.begin() + i);
                ASSERTV(ti, i, mX.nth(i)   == X.begin() + i);
                ASSERTV(ti, i, SPEC[i]     == keyIdAt(X, i));
                ASSERTV(ti, i, SPEC[i]     == valueIdAt(X, i));
                ASSERTV(ti, i, X.find(KEY) == X.begin() + i);
                ASSERTV(ti, i, mX.find(KEY) == X.begin() + i);
                ASSERTV(ti, i, i           == X.getIndexOf(KEY));
                ASSERTV(ti, i, X.contains(KEY));
                ASSERTV(ti, i, 1           == X.count(KEY));
            }
            for (char c = 'A'; c <= 'z'; ++c) {
                if (TestValues<Type, Type>::indexOf(c) < 0
                 || 0 != strchr(SPEC, c)) {
                    continue;
                }
                const Type& KEY = V[c].first;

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
        //    clears the map, and invalid characters are reported at the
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

        typedef bdlc::IndexMap<int, int, TestHash<int>, TestEqual<int> > Obj;

        bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
        bslma::TestAllocator oa("object",  veryVeryVeryVerbose);

        const TestValues<int, int> V(&sa);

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
        // 1. Each constructor creates an empty map with the specified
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
        // 1. Construct maps with each constructor and verify the attributes.
        //    (C-1,5)
        //
        // 2. For each spec and many element types, insert each element under
        //    exception injection, verifying the result and consistency;
        //    then `clear`, reinsert, and `reset`.  (C-2..5)
        //
        // Testing:
        //   IndexMap();
        //   explicit IndexMap(const allocator_type&);
        //   explicit IndexMap(size_t capacity, const allocator_type& = {});
        //   IndexMap(size_t, const HASH&, const allocator_type& = {});
        //   IndexMap(size_t, const HASH&, const EQUAL&, const alloc& = {});
        //   ~IndexMap();
        //   pair<iterator, bool> insert(const value_type&);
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

        typedef bdlc::IndexMap<int, int> Obj;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        {
            Obj mX(&oa);  const Obj& X = mX;

            ASSERT(X.empty());

            for (int i = 0; i < 10; ++i) {
                ASSERT(mX.insert(Obj::value_type(10 - i, i)).second);
            }
            ASSERT(10 == X.size());
            ASSERT(10 == X.front().first);
            ASSERT( 1 == X.back().first);
            ASSERT( 3 == X.getIndexOf(7));
            ASSERT(X.contains(5));
            ASSERT(!X.contains(11));
            ASSERT(X.end() == X.find(0));

            ASSERT(1 == mX.swapRemove(10));
            ASSERT( 1 == X.front().first);
            ASSERT( 9 == X.size());

            ASSERT(1 == mX.shiftRemove(9));
            ASSERT( 1 == X.nth(0)->first);
            ASSERT( 8 == X.nth(1)->first);
            ASSERT(isConsistent(X));

            Obj mY(X, &oa);  const Obj& Y = mY;
            ASSERT(X == Y);

            mY.swapIndices(0, 1);
            ASSERT(X != Y);

            mX.sortKeys();
            ASSERT(1 == X.front().first);
            ASSERT(8 == X.back().first);
            ASSERT(isConsistent(X));

            mX[100] = 5;
            ASSERT(5 == X.at(100));
            ASSERT(100 == X.back().first);

            mX.clear();
            ASSERT(X.empty());
        }
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case -1: {
        // --------------------------------------------------------------------
        // PERFORMANCE TEST
        //   Compare `bdlc::IndexMap` with `bsl::unordered_map`,
        //   `bdlc::LinkedHashMap`, and the usual hand-written alternative, a
        //   `bsl::vector` of pairs indexed by a `bsl::unordered_map` from key
        //   to position.
        //
        // Concerns:
        // 1. Report the time per insertion, lookup, failed lookup, lookup
        //    by position, iteration step, and (swap) removal, and the memory
        //    per element, for `Uint64` and `bsl::string` keys and a range of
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
