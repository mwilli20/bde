// bdlc_linkedhashmap.t.cpp                                           -*-C++-*-
#include <bdlc_linkedhashmap.h>

#include <bslim_testutil.h>

#include <bslma_allocator.h>
#include <bslma_bslallocator.h>
#include <bslma_constructionutil.h>
#include <bslma_default.h>
#include <bslma_defaultallocatorguard.h>
#include <bslma_destructionutil.h>
#include <bslma_newdeleteallocator.h>
#include <bslma_testallocator.h>
#include <bslma_testallocatormonitor.h>
#include <bslma_usesbslmaallocator.h>

#include <bslmf_isbitwisemoveable.h>
#include <bslmf_movableref.h>
#include <bslmf_nestedtraitdeclaration.h>

#include <bsls_asserttest.h>
#include <bsls_buildtarget.h>
#include <bsls_nameof.h>
#include <bsls_objectbuffer.h>
#include <bsls_stopwatch.h>
#include <bsls_types.h>

#include <bsltf_alloctesttype.h>
#include <bsltf_movablealloctesttype.h>
#include <bsltf_movestate.h>

#include <bsl_cstdio.h>
#include <bsl_cstdlib.h>
#include <bsl_functional.h>
#include <bsl_iostream.h>
#include <bsl_list.h>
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
// The component under test is a value-semantic, allocator-aware hash map
// whose iteration order is a list maintained according to an ordering
// policy.  The map is a thin wrapper over `bdlc::LinkedHashTable`, which has
// its own thorough test driver, so the concerns here are that each method
// forwards correctly, that each method classifies its effect on an existing
// element (write, access, or none) as documented, that all memory comes from
// the object allocator, and that the documented exception guarantees hold.
// The order is checked against a reference model (a `bsl::vector` of
// key-value pairs) after every operation.
//
// Primary Manipulators:
//  - `insert(const value_type&)`
//  - `clear`
//
// Basic Accessors:
//  - `begin`, `end` (and iterator traversal), `size`, `get_allocator`,
//    `orderingPolicy`
//
// Global Concerns:
//  - No memory is ever allocated from the global or default allocator.
//  - Injected exceptions are safely propagated during memory allocation.
//  - Precondition violations are detected in appropriate build modes.
// ----------------------------------------------------------------------------
// CREATORS
// [ 2] LinkedHashMap();
// [ 2] LinkedHashMap(const allocator_type& allocator);
// [11] LinkedHashMap(OrderingPolicy, const allocator_type& a = {});
// [11] LinkedHashMap(OrderingPolicy, size_t, a = {});
// [11] LinkedHashMap(OrderingPolicy, size_t, const HASH&, a = {});
// [11] LinkedHashMap(OrderingPolicy, size_t, HASH, EQUAL, a = {});
// [11] LinkedHashMap(INPUT_ITERATOR, INPUT_ITERATOR, a = {});
// [11] LinkedHashMap(INPUT_ITERATOR, INPUT_ITERATOR, OrderingPolicy, a);
// [11] LinkedHashMap(initializer_list<value_type>, a = {});
// [11] LinkedHashMap(initializer_list<value_type>, OrderingPolicy, a);
// [ 7] LinkedHashMap(const LinkedHashMap&, a = {});
// [10] LinkedHashMap(MovableRef<LinkedHashMap>);
// [10] LinkedHashMap(MovableRef<LinkedHashMap>, const allocator_type&);
// [ 2] ~LinkedHashMap();
//
// MANIPULATORS
// [ 9] LinkedHashMap& operator=(const LinkedHashMap&);
// [10] LinkedHashMap& operator=(MovableRef<LinkedHashMap>);
// [11] LinkedHashMap& operator=(initializer_list<value_type>);
// [12] VALUE& operator[](const KEY&);
// [12] VALUE& operator[](MovableRef<KEY>);
// [12] VALUE& at(const KEY&);
// [14] value_type& back();
// [ 4] iterator begin();
// [ 2] void clear();
// [ 4] iterator end();
// [14] size_t erase(const KEY&);
// [14] iterator erase(const_iterator);
// [14] iterator erase(iterator);
// [14] iterator erase(const_iterator, const_iterator);
// [12] iterator find(const KEY&);
// [14] value_type& front();
// [ 2] pair<iterator, bool> insert(const value_type&);
// [13] pair<iterator, bool> insert(MovableRef<value_type>);
// [13] iterator insert(const_iterator, const value_type&);
// [13] iterator insert(const_iterator, MovableRef<value_type>);
// [13] void insert(INPUT_ITERATOR, INPUT_ITERATOR);
// [13] void insert(initializer_list<value_type>);
// [12] pair<iterator, bool> insert_or_assign(const KEY&, OBJ&&);
// [12] pair<iterator, bool> insert_or_assign(MovableRef<KEY>, OBJ&&);
// [14] void moveToBack(const_iterator);
// [14] void moveToFront(const_iterator);
// [12] iterator peek(const KEY&);
// [14] void pop_back();
// [14] void pop_front();
// [ 4] reverse_iterator rbegin();
// [14] void rehash(size_t);
// [ 4] reverse_iterator rend();
// [14] void reserve(size_t);
// [ 8] void swap(LinkedHashMap&);
//
// ACCESSORS
// [12] const VALUE& at(const KEY&) const;
// [14] const value_type& back() const;
// [ 4] const_iterator begin() const;
// [ 4] size_t bucket_count() const;
// [ 4] const_iterator cbegin() const;
// [ 4] const_iterator cend() const;
// [12] bool contains(const KEY&) const;
// [12] size_t count(const KEY&) const;
// [ 4] const_reverse_iterator crbegin() const;
// [ 4] const_reverse_iterator crend() const;
// [ 4] bool empty() const;
// [ 4] const_iterator end() const;
// [12] pair<const_iter, const_iter> equal_range(const KEY&) const;
// [12] const_iterator find(const KEY&) const;
// [14] const value_type& front() const;
// [ 4] allocator_type get_allocator() const;
// [ 4] HASH hash_function() const;
// [ 4] EQUAL key_eq() const;
// [14] float load_factor() const;
// [ 4] float max_load_factor() const;
// [ 4] OrderingPolicy orderingPolicy() const;
// [12] const_iterator peek(const KEY&) const;
// [ 4] const_reverse_iterator rbegin() const;
// [ 4] const_reverse_iterator rend() const;
// [ 4] size_t size() const;
// [ 5] ostream& print(ostream&, int level = 0, int sPL = 4) const;
//
// FREE OPERATORS
// [ 6] bool operator==(const LinkedHashMap&, const LinkedHashMap&);
// [ 6] bool operator!=(const LinkedHashMap&, const LinkedHashMap&);
// [ 5] ostream& operator<<(ostream&, const LinkedHashMap&);
//
// FREE FUNCTIONS
// [ 8] void swap(LinkedHashMap&, LinkedHashMap&);
// ----------------------------------------------------------------------------
// [ 1] BREATHING TEST
// [ 3] int ggg(Obj *object, const char *spec, bool verbose = true);
// [ 3] Obj& gg(Obj *object, const char *spec);
// [12] CONCERN: each method reorders as documented for each policy
// [14] CONCERN: iterators and references are stable
// [15] CONCERN: the type has the expected traits
// [15] CONCERN: precondition violations are detected
// [16] USAGE EXAMPLE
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

bslma::Allocator *g_scratch_p;  // allocator for reference models and temps

// ============================================================================
//                  GLOBAL TYPEDEFS/CONSTANTS FOR TESTING
// ----------------------------------------------------------------------------

typedef bdlc::LinkedHashTableOrdering     Ordering;
typedef bdlc::LinkedHashMap<int, int>     Obj;
typedef Obj::value_type                   Value;
typedef bsl::pair<int, int>               ModelEntry;
typedef bsl::vector<ModelEntry>           Model;
typedef bsls::Types::Uint64               Uint64;

const Ordering::Enum k_POLICIES[] = { Ordering::e_INSERTION_ORDER,
                                      Ordering::e_WRITE_ORDER,
                                      Ordering::e_ACCESS_ORDER };
const int            k_NUM_POLICIES = sizeof k_POLICIES / sizeof *k_POLICIES;

// ============================================================================
//                  GLOBAL CLASSES/STRUCTS FOR TESTING
// ----------------------------------------------------------------------------

                              // ==============
                              // class TestHash
                              // ==============

/// This class provides a hash functor for `int` with an identity, so that
/// tests can tell which functor a container holds.
class TestHash {

    // DATA
    int d_id;  // identity of this functor

  public:
    // CREATORS

    /// Create a `TestHash` having the optionally specified `id`.
    explicit TestHash(int id = 0)
    : d_id(id)
    {
    }

    // ACCESSORS

    /// Return a hash of the specified `key`.
    bsl::size_t operator()(int key) const
    {
        return static_cast<bsl::size_t>(key) * 31u;
    }

    /// Return the identity of this functor.
    int id() const
    {
        return d_id;
    }
};

                              // ===============
                              // class TestEqual
                              // ===============

/// This class provides an equality functor for `int` with an identity.
class TestEqual {

    // DATA
    int d_id;  // identity of this functor

  public:
    // CREATORS

    /// Create a `TestEqual` having the optionally specified `id`.
    explicit TestEqual(int id = 0)
    : d_id(id)
    {
    }

    // ACCESSORS

    /// Return `true` if the specified `lhs` equals the specified `rhs`.
    bool operator()(int lhs, int rhs) const
    {
        return lhs == rhs;
    }

    /// Return the identity of this functor.
    int id() const
    {
        return d_id;
    }
};

typedef bdlc::LinkedHashMap<int, int, TestHash, TestEqual> FunctorObj;

                              // ============
                              // class Holder
                              // ============

/// This class holds an object of the (template parameter) `TYPE`
/// constructed with the scratch allocator, so that building a test value
/// never uses the default allocator.
template <class TYPE>
class Holder {

    // DATA
    bsls::ObjectBuffer<TYPE> d_buffer;  // the held object

    // NOT IMPLEMENTED
    Holder(const Holder&);
    Holder& operator=(const Holder&);

  public:
    // CREATORS

    /// Create an object holding a default-constructed `TYPE`, using the
    /// scratch allocator.
    Holder()
    {
        bslma::ConstructionUtil::construct(d_buffer.address(), g_scratch_p);
    }

    /// Create an object holding a `TYPE` constructed from the specified
    /// `a1`, using the scratch allocator.
    template <class A1>
    explicit Holder(const A1& a1)
    {
        bslma::ConstructionUtil::construct(d_buffer.address(),
                                           g_scratch_p,
                                           a1);
    }

    /// Create an object holding a `TYPE` constructed from the specified
    /// `a1` and `a2`, using the scratch allocator.
    template <class A1, class A2>
    Holder(const A1& a1, const A2& a2)
    {
        bslma::ConstructionUtil::construct(d_buffer.address(),
                                           g_scratch_p,
                                           a1,
                                           a2);
    }

    /// Destroy this object.
    ~Holder()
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
                            // class StrongGuard
                            // ==================

/// This class verifies, on destruction, that a map has the value it had on
/// construction unless `release` is called.  It is used to check the strong
/// exception-safety guarantee.
template <class MAP>
class StrongGuard {

    // DATA
    const MAP *d_object_p;  // object under test, or 0 if released
    MAP        d_copy;      // value of the object on construction
    int        d_line;      // line of the test

  public:
    // CREATORS

    /// Create a guard for the specified `object`, used on the specified
    /// `line`.
    StrongGuard(const MAP *object, int line)
    : d_object_p(object)
    , d_copy(*object, g_scratch_p)
    , d_line(line)
    {
    }

    /// Verify that the guarded object has its original value, unless
    /// released, and destroy this guard.
    ~StrongGuard()
    {
        if (d_object_p) {
            ASSERTV(d_line, d_copy == *d_object_p);
        }
    }

    // MANIPULATORS

    /// Stop guarding the object.
    void release()
    {
        d_object_p = 0;
    }
};

// ============================================================================
//                       GLOBAL HELPER FUNCTIONS
// ----------------------------------------------------------------------------

/// Load into the specified `key` a test key derived from the specified `id`.
void loadKey(int *key, int id)
{
    *key = id;
}

/// Load into the specified `key` a test key derived from the specified `id`
/// that is too long for the short-string buffer.
void loadKey(bsl::string *key, int id)
{
    char buffer[64];
    bsl::sprintf(buffer, "a-key-too-long-for-the-short-buffer-%d", id);
    key->assign(buffer);
}

/// Return the identifier of the specified `key`.
int keyId(int key)
{
    return key;
}

/// Return the identifier of the specified `key`.
int keyId(const bsl::string& key)
{
    return bsl::atoi(key.c_str() + 36);
}

/// Load into the specified `value` a test value derived from the specified
/// `id`.
void loadValue(int *value, int id)
{
    *value = id;
}

/// Load into the specified `value` a test value derived from the specified
/// `id`.
void loadValue(bsl::string *value, int id)
{
    loadKey(value, id);
}

/// Load into the specified `value` a test value derived from the specified
/// `id`.
void loadValue(bsltf::AllocTestType *value, int id)
{
    bsltf::AllocTestType tmp(id, g_scratch_p);
    *value = tmp;
}

/// Load into the specified `value` a test value derived from the specified
/// `id`.
void loadValue(bsltf::MovableAllocTestType *value, int id)
{
    bsltf::MovableAllocTestType tmp(id, g_scratch_p);
    *value = tmp;
}

/// Return the identifier of the specified `value`.
int valueId(int value)
{
    return value;
}

/// Return the identifier of the specified `value`.
int valueId(const bsl::string& value)
{
    return keyId(value);
}

/// Return the identifier of the specified `value`.
int valueId(const bsltf::AllocTestType& value)
{
    return value.data();
}

/// Return the identifier of the specified `value`.
int valueId(const bsltf::MovableAllocTestType& value)
{
    return value.data();
}

/// Return `true` if the specified `object` uses the specified `allocator`
/// or allocates no memory.
bool usesAllocator(int, bslma::Allocator *)
{
    return true;
}

/// Return `true` if the specified `object` uses the specified `allocator`.
bool usesAllocator(const bsl::string& object, bslma::Allocator *allocator)
{
    return object.get_allocator().mechanism() == allocator;
}

/// Return `true` if the specified `object` uses the specified `allocator`.
bool usesAllocator(const bsltf::AllocTestType& object,
                   bslma::Allocator           *allocator)
{
    return object.allocator() == allocator;
}

/// Return `true` if the specified `object` uses the specified `allocator`.
bool usesAllocator(const bsltf::MovableAllocTestType& object,
                   bslma::Allocator                  *allocator)
{
    return object.allocator() == allocator;
}

/// Return `true` if the iteration order of the specified `map` (traversed
/// forwards and backwards) equals the specified `model`, every key is found
/// by `peek`, and `front` and `back` agree; and `false` otherwise.
template <class MAP>
bool verify(const MAP& map, const Model& model)
{
    if (map.size() != model.size() || map.empty() != model.empty()) {
        return false;                                                 // RETURN
    }

    bsl::size_t                  i  = 0;
    typename MAP::const_iterator it = map.begin();
    for (; it != map.end(); ++it, ++i) {
        if (keyId(it->first)    != model[i].first
         || valueId(it->second) != model[i].second
         || map.peek(it->first) != it) {
            return false;                                             // RETURN
        }
    }
    if (i != model.size()) {
        return false;                                                 // RETURN
    }

    typename MAP::const_reverse_iterator rit = map.rbegin();
    for (; rit != map.rend(); ++rit) {
        --i;
        if (keyId(rit->first) != model[i].first) {
            return false;                                             // RETURN
        }
    }
    if (0 != i) {
        return false;                                                 // RETURN
    }

    if (!model.empty()) {
        if (keyId(map.front().first) != model.front().first
         || keyId(map.back().first)  != model.back().first) {
            return false;                                             // RETURN
        }
    }
    return true;
}

/// Return the position of the specified `key` in the specified `model`, or
/// -1 if it is absent.
int modelFind(const Model& model, int key)
{
    for (bsl::size_t i = 0; i < model.size(); ++i) {
        if (model[i].first == key) {
            return static_cast<int>(i);                               // RETURN
        }
    }
    return -1;
}

/// Move the entry at the specified `index` of the specified `model` to the
/// back.
void modelMoveToBack(Model *model, int index)
{
    ModelEntry entry = (*model)[index];
    model->erase(model->begin() + index);
    model->push_back(entry);
}

/// Move the entry at the specified `index` of the specified `model` to the
/// front.
void modelMoveToFront(Model *model, int index)
{
    ModelEntry entry = (*model)[index];
    model->erase(model->begin() + index);
    model->insert(model->begin(), entry);
}

/// Return the next value of a 64-bit pseudo-random sequence whose state is
/// held in the specified `state` (SplitMix64).
Uint64 nextRandom64(Uint64 *state)
{
    Uint64 z = (*state += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

// ============================================================================
//                       GENERATOR FUNCTIONS
// ----------------------------------------------------------------------------
// The generator language is a sequence of letters.  An uppercase letter
// `A`..`Z` inserts the key 1..26 with value 10 times the key; a lowercase
// letter `a`..`z` inserts the same key with value 10 times the key plus 1.
// Elements are inserted (in spec order) with `insert(const value_type&)`.  A
// spec in which a key appears twice is invalid.
//
// Spec           Map (key, value), in iteration order
// -------------  ----------------------------------------------------------
// ""             empty
// "A"            (1, 10)
// "Ab"           (1, 10) (2, 21)
// "CBA"          (3, 30) (2, 20) (1, 10)
// ----------------------------------------------------------------------------

/// Configure the specified `object` according to the specified `spec`,
/// using only the primary manipulator `insert`.  Optionally specify a
/// `false` `verboseFlag` to suppress diagnostics on an invalid spec.  Return
/// the index of the first invalid character, and a negative value
/// otherwise.
int ggg(Obj *object, const char *spec, bool verboseFlag = true)
{
    for (int i = 0; spec[i]; ++i) {
        const char c = spec[i];
        int        key;
        int        value;
        if ('A' <= c && c <= 'Z') {
            key   = c - 'A' + 1;
            value = key * 10;
        }
        else if ('a' <= c && c <= 'z') {
            key   = c - 'a' + 1;
            value = key * 10 + 1;
        }
        else {
            if (verboseFlag) {
                cout << "Error, bad character ('" << c << "') in spec \""
                     << spec << "\" at position " << i << '.' << endl;
            }
            return i;                                                 // RETURN
        }
        if (!object->insert(Value(key, value)).second) {
            if (verboseFlag) {
                cout << "Error, duplicate key ('" << c << "') in spec \""
                     << spec << "\" at position " << i << '.' << endl;
            }
            return i;                                                 // RETURN
        }
    }
    return -1;
}

/// Return, by reference, the specified `object` with its value adjusted
/// according to the specified `spec`.
Obj& gg(Obj *object, const char *spec)
{
    ASSERTV(spec, ggg(object, spec) < 0);
    return *object;
}

/// Load into the specified `model` the sequence described by the specified
/// `spec` (see `ggg`).
void ggModel(Model *model, const char *spec)
{
    model->clear();
    for (int i = 0; spec[i]; ++i) {
        const char c = spec[i];
        if ('A' <= c && c <= 'Z') {
            model->push_back(ModelEntry(c - 'A' + 1, (c - 'A' + 1) * 10));
        }
        else {
            model->push_back(ModelEntry(c - 'a' + 1,
                                        (c - 'a' + 1) * 10 + 1));
        }
    }
}

// ============================================================================
//                     TEST DRIVER TEMPLATE
// ----------------------------------------------------------------------------

                            // =================
                            // struct TestDriver
                            // =================

/// This `struct` provides a namespace for test cases that are run for a
/// number of (template parameter) `KEY` and `VALUE` types.
template <class KEY, class VALUE>
struct TestDriver {

    // TYPES
    typedef bdlc::LinkedHashMap<KEY, VALUE> Map;
    typedef typename Map::value_type        MapValue;
    typedef typename Map::iterator          Iter;
    typedef Holder<MapValue>                TempEntry;

    // CLASS METHODS

    /// Load into the specified `map` the elements with ids `0` to the
    /// specified `n - 1`, with values equal to the keys plus the specified
    /// `offset`, and load the same sequence into the specified `model`.
    static void fill(Map *map, Model *model, int n, int offset = 0);

    /// Test the default constructor, `insert`, `clear`, and the destructor.
    static void testCase2();

    /// Test the copy constructor.
    static void testCase7();

    /// Test copy assignment.
    static void testCase9();

    /// Test the move constructors and move assignment.
    static void testCase10();

    /// Test `operator[]`, `at`, and `insert_or_assign`.
    static void testCase12();

    /// Test the remaining `insert` overloads.
    static void testCase13();
};

template <class KEY, class VALUE>
void TestDriver<KEY, VALUE>::fill(Map *map, Model *model, int n, int offset)
{
    for (int i = 0; i < n; ++i) {
        Holder<KEY>   hk;
        Holder<VALUE> hv;
        KEY&          key   = hk.object();
        VALUE&        value = hv.object();
        loadKey(&key, i);
        loadValue(&value, i + offset);
        TempEntry entry(key, value);
        map->insert(entry.object());
        if (model) {
            model->push_back(ModelEntry(i, i + offset));
        }
    }
}

template <class KEY, class VALUE>
void TestDriver<KEY, VALUE>::testCase2()
{
    const char *NAME = bsls::NameOf<MapValue>().name();
    if (veryVerbose) { P(NAME) }

    for (int n = 0; n < 20; n += 3) {
        bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator         da("default", veryVeryVeryVerbose);
        bslma::DefaultAllocatorGuard dag(&da);
        {
            Map mX(&oa);  const Map& X = mX;
            ASSERTV(NAME, n, &oa == X.get_allocator().mechanism());
            ASSERTV(NAME, n, 0 == oa.numBlocksTotal());

            Model model(g_scratch_p);
            for (int i = 0; i < n; ++i) {
                Holder<KEY>   hk;
                Holder<VALUE> hv;
                KEY&          key   = hk.object();
                VALUE&        value = hv.object();
                loadKey(&key, i);
                loadValue(&value, 100 + i);
                TempEntry entry(key, value);

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    StrongGuard<Map>      guard(&X, L_);
                    bsl::pair<Iter, bool> rc = mX.insert(entry.object());
                    guard.release();

                    ASSERTV(NAME, n, i, rc.second);
                    ASSERTV(NAME, n, i, keyId(rc.first->first) == i);
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
                model.push_back(ModelEntry(i, 100 + i));

                // Inserting a duplicate key changes nothing and allocates
                // nothing.

                bslma::TestAllocatorMonitor oam(&oa);
                TempEntry                   dup(key, value);
                bsl::pair<Iter, bool>       rc = mX.insert(dup.object());
                ASSERTV(NAME, n, i, !rc.second);
                ASSERTV(NAME, n, i, oam.isTotalSame());
                ASSERTV(NAME, n, i, verify(X, model));
            }

            for (Iter it = mX.begin(); it != mX.end(); ++it) {
                ASSERTV(NAME, n, usesAllocator(it->first,  &oa));
                ASSERTV(NAME, n, usesAllocator(it->second, &oa));
            }

            const bsl::size_t B = X.bucket_count();
            mX.clear();
            ASSERTV(NAME, n, X.empty());
            ASSERTV(NAME, n, B == X.bucket_count());
            ASSERTV(NAME, n, X.begin() == X.end());
            ASSERTV(NAME, n, (n ? 1 : 0) == oa.numBlocksInUse());

            fill(&mX, 0, n);
            ASSERTV(NAME, n, static_cast<bsl::size_t>(n) == X.size());
        }
        ASSERTV(NAME, n, 0 == oa.numBlocksInUse());
        ASSERTV(NAME, n, 0 == da.numBlocksTotal());
    }
}

template <class KEY, class VALUE>
void TestDriver<KEY, VALUE>::testCase7()
{
    const char *NAME = bsls::NameOf<MapValue>().name();
    if (veryVerbose) { P(NAME) }

    for (int n = 0; n < 12; n += 5) {
        for (int p = 0; p < k_NUM_POLICIES; ++p) {
            bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
            bslma::TestAllocator         za("other",   veryVeryVeryVerbose);
            bslma::TestAllocator         da("default", veryVeryVeryVerbose);
            bslma::DefaultAllocatorGuard dag(&da);

            Map   mX(k_POLICIES[p], &oa);  const Map& X = mX;
            Model model(g_scratch_p);
            fill(&mX, &model, n);
            if (n) {
                mX.moveToFront(--mX.end());   // order differs from insertion
                modelMoveToFront(&model, n - 1);
            }

            const bslma::TestAllocatorMonitor oam(&oa);

            {
                // Copy with the default allocator.

                Map mY(X);  const Map& Y = mY;
                ASSERTV(NAME, n, p, X == Y);
                ASSERTV(NAME, n, p, verify(Y, model));
                ASSERTV(NAME, n, p, &da == Y.get_allocator().mechanism());
                ASSERTV(NAME, n, p, k_POLICIES[p] == Y.orderingPolicy());
                ASSERTV(NAME, n, p, (0 == n) == (0 == da.numBlocksInUse()));
            }

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(za) {
                Map mY(X, &za);  const Map& Y = mY;
                ASSERTV(NAME, n, p, X == Y);
                ASSERTV(NAME, n, p, verify(Y, model));
                ASSERTV(NAME, n, p, &za == Y.get_allocator().mechanism());
                ASSERTV(NAME, n, p, k_POLICIES[p] == Y.orderingPolicy());
                for (typename Map::const_iterator it = Y.begin();
                     it != Y.end();
                     ++it) {
                    ASSERTV(NAME, n, usesAllocator(it->first,  &za));
                    ASSERTV(NAME, n, usesAllocator(it->second, &za));
                }

                // The copy is independent of the original.

                if (n) {
                    mY.pop_front();
                    ASSERTV(NAME, n, p, X != Y);
                    ASSERTV(NAME, n, p, verify(X, model));
                }
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(NAME, n, p, oam.isTotalSame());
            ASSERTV(NAME, n, p, 0 == za.numBlocksInUse());
        }
    }
}

template <class KEY, class VALUE>
void TestDriver<KEY, VALUE>::testCase9()
{
    const char *NAME = bsls::NameOf<MapValue>().name();
    if (veryVerbose) { P(NAME) }

    for (int n = 0; n < 12; n += 5) {
        for (int m = 0; m < 12; m += 5) {
            bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
            bslma::TestAllocator         za("other",   veryVeryVeryVerbose);
            bslma::TestAllocator         da("default", veryVeryVeryVerbose);
            bslma::DefaultAllocatorGuard dag(&da);

            Map   mX(Ordering::e_ACCESS_ORDER, &oa);  const Map& X = mX;
            Model model(g_scratch_p);
            fill(&mX, &model, n, 7);

            Map mY(Ordering::e_INSERTION_ORDER, &za);  const Map& Y = mY;
            fill(&mY, 0, m, 3);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(za) {
                StrongGuard<Map> guard(&Y, L_);
                Map             *mR = &(mY = X);
                guard.release();

                ASSERTV(NAME, n, m, mR == &mY);
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(NAME, n, m, X == Y);
            ASSERTV(NAME, n, m, verify(Y, model));
            ASSERTV(NAME, n, m, &za == Y.get_allocator().mechanism());
            ASSERTV(NAME, n, m, Ordering::e_ACCESS_ORDER ==
                                                         Y.orderingPolicy());
            for (typename Map::const_iterator it = Y.begin();
                 it != Y.end();
                 ++it) {
                ASSERTV(NAME, n, m, usesAllocator(it->first,  &za));
                ASSERTV(NAME, n, m, usesAllocator(it->second, &za));
            }

            // Self-assignment is a no-op.

            const bslma::TestAllocatorMonitor zam(&za);
            Map&                              mZ = mY;
            Map                              *mR = &(mY = mZ);
            ASSERTV(NAME, n, m, &mY == mR);
            ASSERTV(NAME, n, m, verify(Y, model));
            ASSERTV(NAME, n, m, zam.isTotalSame());
            ASSERTV(NAME, n, m, 0 == da.numBlocksTotal());
        }
    }
}

template <class KEY, class VALUE>
void TestDriver<KEY, VALUE>::testCase10()
{
    const char *NAME = bsls::NameOf<MapValue>().name();
    if (veryVerbose) { P(NAME) }

    for (int n = 0; n < 12; n += 5) {
        bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator         za("other",   veryVeryVeryVerbose);
        bslma::TestAllocator         da("default", veryVeryVeryVerbose);
        bslma::DefaultAllocatorGuard dag(&da);

        Model model(g_scratch_p);

        // Move construction steals the nodes and allocates nothing.
        {
            Map mX(Ordering::e_WRITE_ORDER, &oa);
            fill(&mX, &model, n);
            const Map      *ADDR = n ? &mX : 0;
            const MapValue *FIRST = n ? &*mX.begin() : 0;

            const bslma::TestAllocatorMonitor oam(&oa);

            Map mY(bslmf::MovableRefUtil::move(mX));  const Map& Y = mY;
            ASSERTV(NAME, n, oam.isTotalSame());
            ASSERTV(NAME, n, verify(Y, model));
            ASSERTV(NAME, n, &oa == Y.get_allocator().mechanism());
            ASSERTV(NAME, n, Ordering::e_WRITE_ORDER == Y.orderingPolicy());
            ASSERTV(NAME, n, mX.empty());
            ASSERTV(NAME, n, !n || FIRST == &*Y.begin());
            (void)ADDR;

            // The moved-from object is usable.

            fill(&mX, 0, 3);
            ASSERTV(NAME, n, 3 == mX.size());
        }
        ASSERTV(NAME, n, 0 == oa.numBlocksInUse());

        // Extended move construction with the same allocator.
        {
            Map mX(&oa);
            model.clear();
            fill(&mX, &model, n);

            const bslma::TestAllocatorMonitor oam(&oa);

            Map mY(bslmf::MovableRefUtil::move(mX), &oa);
            ASSERTV(NAME, n, oam.isTotalSame());
            ASSERTV(NAME, n, verify(mY, model));
            ASSERTV(NAME, n, mX.empty());
        }

        // Extended move construction with a different allocator copies.

        BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(za) {
            Map mX(Ordering::e_ACCESS_ORDER, &oa);
            model.clear();
            fill(&mX, &model, n);

            Map        mY(bslmf::MovableRefUtil::move(mX), &za);
            const Map& Y = mY;
            ASSERTV(NAME, n, verify(Y, model));
            ASSERTV(NAME, n, &za == Y.get_allocator().mechanism());
            ASSERTV(NAME, n, Ordering::e_ACCESS_ORDER == Y.orderingPolicy());
            ASSERTV(NAME, n, static_cast<bsl::size_t>(n) == mX.size());
            for (typename Map::const_iterator it = Y.begin();
                 it != Y.end();
                 ++it) {
                ASSERTV(NAME, n, usesAllocator(it->first,  &za));
                ASSERTV(NAME, n, usesAllocator(it->second, &za));
            }
        } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
        ASSERTV(NAME, n, 0 == za.numBlocksInUse());

        // Move assignment with the same allocator.
        {
            Map mX(&oa);
            model.clear();
            fill(&mX, &model, n);
            Map mY(&oa);  const Map& Y = mY;
            fill(&mY, 0, 4, 9);

            Map *mR = &(mY = bslmf::MovableRefUtil::move(mX));
            ASSERTV(NAME, n, mR == &mY);
            ASSERTV(NAME, n, verify(Y, model));

            // Self-move-assignment is a no-op.

            Map& mZ = mY;
            mY = bslmf::MovableRefUtil::move(mZ);
            ASSERTV(NAME, n, verify(Y, model));
        }
        ASSERTV(NAME, n, 0 == oa.numBlocksInUse());

        // Move assignment with a different allocator.
        {
            Map mX(&oa);
            model.clear();
            fill(&mX, &model, n);
            Map mY(&za);  const Map& Y = mY;
            fill(&mY, 0, 4, 9);

            mY = bslmf::MovableRefUtil::move(mX);
            ASSERTV(NAME, n, verify(Y, model));
            ASSERTV(NAME, n, &za == Y.get_allocator().mechanism());
            for (typename Map::const_iterator it = Y.begin();
                 it != Y.end();
                 ++it) {
                ASSERTV(NAME, n, usesAllocator(it->second, &za));
            }
        }
        ASSERTV(NAME, n, 0 == oa.numBlocksInUse());
        ASSERTV(NAME, n, 0 == za.numBlocksInUse());
        ASSERTV(NAME, n, 0 == da.numBlocksTotal());
    }
}

template <class KEY, class VALUE>
void TestDriver<KEY, VALUE>::testCase12()
{
    const char *NAME = bsls::NameOf<MapValue>().name();
    if (veryVerbose) { P(NAME) }

    bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);

    {
        Map   mX(Ordering::e_WRITE_ORDER, &oa);  const Map& X = mX;
        Model model(g_scratch_p);

        for (int i = 0; i < 10; ++i) {
            Holder<KEY>   hk;
            Holder<VALUE> hv;
            KEY&          key   = hk.object();
            VALUE&        value = hv.object();
            loadKey(&key, i);
            loadValue(&value, 50 + i);

            // `operator[]` inserts a default value at the back.

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                StrongGuard<Map> guard(&X, L_);
                VALUE&           ref = mX[key];
                guard.release();

                ASSERTV(NAME, i, usesAllocator(ref, &oa));
                ref = value;
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            model.push_back(ModelEntry(i, 50 + i));
            ASSERTV(NAME, i, verify(X, model));
            ASSERTV(NAME, i, usesAllocator(mX.back().first,  &oa));
            ASSERTV(NAME, i, usesAllocator(mX.back().second, &oa));

            // `at` finds it.

            ASSERTV(NAME, i, 50 + i == valueId(mX.at(key)));
            ASSERTV(NAME, i, 50 + i == valueId(X.at(key)));
        }

        // `insert_or_assign` of a new key, from a key that is moved.

        for (int i = 10; i < 14; ++i) {
            Holder<KEY>   hk;
            Holder<VALUE> hv;
            KEY&          key   = hk.object();
            VALUE&        value = hv.object();
            loadKey(&key, i);
            loadValue(&value, 50 + i);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                StrongGuard<Map>      guard(&X, L_);
                Holder<KEY>           hc(key);  KEY& keyCopy = hc.object();
                bsl::pair<Iter, bool> rc = (i % 2)
                    ? mX.insert_or_assign(key, value)
                    : mX.insert_or_assign(bslmf::MovableRefUtil::move(keyCopy),
                                          value);
                guard.release();

                ASSERTV(NAME, i, rc.second);
                ASSERTV(NAME, i, i == keyId(rc.first->first));
                ASSERTV(NAME, i, usesAllocator(rc.first->first,  &oa));
                ASSERTV(NAME, i, usesAllocator(rc.first->second, &oa));
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            model.push_back(ModelEntry(i, 50 + i));
            ASSERTV(NAME, i, verify(X, model));
        }

        // `insert_or_assign` of an existing key assigns and is a write.

        for (int i = 0; i < 4; ++i) {
            Holder<KEY>   hk;
            Holder<VALUE> hv;
            KEY&          key   = hk.object();
            VALUE&        value = hv.object();
            loadKey(&key, i);
            loadValue(&value, 90 + i);

            bsl::pair<Iter, bool> rc = (i % 2)
                    ? mX.insert_or_assign(key, value)
                    : mX.insert_or_assign(bslmf::MovableRefUtil::move(key),
                                          value);
            ASSERTV(NAME, i, !rc.second);
            ASSERTV(NAME, i, 90 + i == valueId(rc.first->second));
            ASSERTV(NAME, i, usesAllocator(rc.first->second, &oa));

            int index = modelFind(model, i);
            model[index].second = 90 + i;
            modelMoveToBack(&model, index);
            ASSERTV(NAME, i, verify(X, model));
        }

        // `operator[]` of an existing key, with an rvalue key, is a write.

        {
            Holder<KEY> hk;  KEY& key = hk.object();
            loadKey(&key, 5);
            const bslma::TestAllocatorMonitor oam(&oa);

            VALUE& ref = mX[bslmf::MovableRefUtil::move(key)];
            ASSERTV(NAME, 55 == valueId(ref));
            ASSERTV(NAME, oam.isTotalSame());
            modelMoveToBack(&model, modelFind(model, 5));
            ASSERTV(NAME, verify(X, model));
        }

        // `operator[]` of a new rvalue key.

        {
            Holder<KEY> hk;  KEY& key = hk.object();
            loadKey(&key, 20);
            Holder<VALUE> hv;  VALUE& value = hv.object();
            loadValue(&value, 70);
            mX[bslmf::MovableRefUtil::move(key)] = value;
            model.push_back(ModelEntry(20, 70));
            ASSERTV(NAME, verify(X, model));
            ASSERTV(NAME, usesAllocator(mX.back().first, &oa));
        }

#ifdef BDE_BUILD_TARGET_EXC
        // `at` of an absent key throws `std::out_of_range`.

        {
            Holder<KEY> hk;  KEY& key = hk.object();
            loadKey(&key, 99);

            bool caught = false;
            try {
                mX.at(key);
            }
            catch (const bsl::out_of_range&) {
                caught = true;
            }
            ASSERTV(NAME, caught);

            caught = false;
            try {
                X.at(key);
            }
            catch (const bsl::out_of_range&) {
                caught = true;
            }
            ASSERTV(NAME, caught);
            ASSERTV(NAME, verify(X, model));
        }
#endif
    }
    ASSERTV(NAME, 0 == oa.numBlocksInUse());
    ASSERTV(NAME, 0 == da.numBlocksTotal());
}

template <class KEY, class VALUE>
void TestDriver<KEY, VALUE>::testCase13()
{
    const char *NAME = bsls::NameOf<MapValue>().name();
    if (veryVerbose) { P(NAME) }

    bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);

    {
        Map   mX(Ordering::e_ACCESS_ORDER, &oa);  const Map& X = mX;
        Model model(g_scratch_p);

        for (int i = 0; i < 12; ++i) {
            Holder<KEY>   hk;
            Holder<VALUE> hv;
            KEY&          key   = hk.object();
            VALUE&        value = hv.object();
            loadKey(&key, i);
            loadValue(&value, 30 + i);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                StrongGuard<Map> guard(&X, L_);
                TempEntry        entry(key, value);
                Iter             it;
                switch (i % 3) {
                  case 0: {
                    it = mX.insert(bslmf::MovableRefUtil::move(
                                                     entry.object())).first;
                  } break;
                  case 1: {
                    it = mX.insert(X.begin(), entry.object());
                  } break;
                  default: {
                    it = mX.insert(X.end(),
                                   bslmf::MovableRefUtil::move(
                                                            entry.object()));
                  } break;
                }
                guard.release();

                ASSERTV(NAME, i, i == keyId(it->first));
                ASSERTV(NAME, i, usesAllocator(it->first,  &oa));
                ASSERTV(NAME, i, usesAllocator(it->second, &oa));
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            model.push_back(ModelEntry(i, 30 + i));
            ASSERTV(NAME, i, verify(X, model));
        }

        // Inserting an existing key (by any overload) is an access: the
        // value is unchanged and, under `e_ACCESS_ORDER`, the element moves
        // to the back.

        for (int i = 0; i < 4; ++i) {
            Holder<KEY>   hk;
            Holder<VALUE> hv;
            KEY&          key   = hk.object();
            VALUE&        value = hv.object();
            loadKey(&key, i);
            loadValue(&value, 99);
            TempEntry entry(key, value);

            const bslma::TestAllocatorMonitor oam(&oa);
            Iter                              it;
            switch (i) {
              case 0: {
                bsl::pair<Iter, bool> rc = mX.insert(entry.object());
                ASSERTV(NAME, !rc.second);
                it = rc.first;
              } break;
              case 1: {
                bsl::pair<Iter, bool> rc = mX.insert(
                               bslmf::MovableRefUtil::move(entry.object()));
                ASSERTV(NAME, !rc.second);
                it = rc.first;
              } break;
              case 2: {
                it = mX.insert(X.end(), entry.object());
              } break;
              default: {
                it = mX.insert(X.begin(),
                               bslmf::MovableRefUtil::move(entry.object()));
              } break;
            }
            ASSERTV(NAME, i, oam.isTotalSame());
            ASSERTV(NAME, i, 30 + i == valueId(it->second));
            modelMoveToBack(&model, modelFind(model, i));
            ASSERTV(NAME, i, verify(X, model));
        }

        // Range insertion.

        Map mY(&oa);  const Map& Y = mY;
        fill(&mY, 0, 16, 1);   // keys 12..15 are new, the rest exist
        mX.insert(Y.begin(), Y.end());
        for (int i = 0; i < 12; ++i) {
            // Each existing key was accessed, in order.

            modelMoveToBack(&model, modelFind(model, i));
        }
        for (int i = 12; i < 16; ++i) {
            model.push_back(ModelEntry(i, i + 1));
        }
        ASSERTV(NAME, verify(X, model));
        for (typename Map::const_iterator it = X.begin(); it != X.end();
                                                                       ++it) {
            ASSERTV(NAME, usesAllocator(it->first,  &oa));
            ASSERTV(NAME, usesAllocator(it->second, &oa));
        }
    }
    ASSERTV(NAME, 0 == oa.numBlocksInUse());
    ASSERTV(NAME, 0 == da.numBlocksTotal());
}

// ============================================================================
//                       BENCHMARK SUPPORT (CASE -1)
// ----------------------------------------------------------------------------

/// Load into the specified `key` a benchmark key made from the specified
/// `value`.
void loadBenchKey(Uint64 *key, Uint64 value)
{
    *key = value;
}

/// Load into the specified `key` a benchmark key made from the specified
/// `value`.
void loadBenchKey(bsl::string *key, Uint64 value)
{
    char buffer[32];
    bsl::sprintf(buffer,
                 "key-%016llx",
                 static_cast<unsigned long long>(value));
    key->assign(buffer);
}

                         // ======================
                         // class BenchLruBaseline
                         // ======================

/// This class implements the LRU structure used by `bdlcc::Cache`: a
/// `bsl::unordered_map` from each key to its value and its position in a
/// `bsl::list` of keys that holds the recency order.
template <class KEY>
class BenchLruBaseline {

    // PRIVATE TYPES
    typedef bsl::list<KEY>                             List;
    typedef bsl::pair<Uint64, typename List::iterator> Mapped;
    typedef bsl::unordered_map<KEY, Mapped>            Map;

    // DATA
    List d_list;  // keys, least recently used first
    Map  d_map;   // key to value and list position

    // NOT IMPLEMENTED
    BenchLruBaseline(const BenchLruBaseline&);
    BenchLruBaseline& operator=(const BenchLruBaseline&);

  public:
    // PUBLIC TYPES
    typedef bsl::allocator<> allocator_type;

    // TRAITS
    BSLMF_NESTED_TRAIT_DECLARATION(BenchLruBaseline,
                                   bslma::UsesBslmaAllocator);

    // CREATORS

    /// Create an empty object.  Optionally specify an `allocator` (e.g., the
    /// address of a `bslma::Allocator` object) to supply memory; otherwise,
    /// the default allocator is used.
    explicit BenchLruBaseline(const allocator_type& allocator =
                                                             allocator_type())
    : d_list(allocator)
    , d_map(allocator)
    {
    }

    // MANIPULATORS

    /// Insert the specified `key` (which must be absent) with the specified
    /// `value` as the most recently used element.
    void insertNew(const KEY& key, Uint64 value)
    {
        typename List::iterator it = d_list.insert(d_list.end(), key);
        Mapped&                 m  = d_map[key];
        m.first  = value;
        m.second = it;
    }

    /// Return a pointer to the value of the specified `key`, making it the
    /// most recently used element, or 0 if it is absent.
    Uint64 *touch(const KEY& key)
    {
        typename Map::iterator it = d_map.find(key);
        if (it == d_map.end()) {
            return 0;                                                 // RETURN
        }
        d_list.splice(d_list.end(), d_list, it->second.second);
        return &it->second.first;
    }

    /// Remove the least recently used element.
    void evict()
    {
        d_map.erase(d_list.front());
        d_list.pop_front();
    }

    /// Remove the specified `key`.
    void erase(const KEY& key)
    {
        typename Map::iterator it = d_map.find(key);
        d_list.erase(it->second.second);
        d_map.erase(it);
    }

    // ACCESSORS

    /// Return the allocator used by this object to supply memory.
    allocator_type get_allocator() const
    {
        return d_map.get_allocator();
    }

    /// Return the number of elements.
    bsl::size_t size() const
    {
        return d_map.size();
    }
};

/// Return the elapsed time of the specified `timer` divided by the
/// specified `count`, in nanoseconds.
double nsPer(const bsls::Stopwatch& timer, Uint64 count)
{
    return timer.elapsedTime() * 1e9 / static_cast<double>(count);
}

/// Benchmark `bdlc::LinkedHashMap`, `bsl::unordered_map`, and the
/// `bdlcc::Cache`-style LRU baseline with the specified `numKeys` keys of
/// the (template parameter) `KEY` type, labelled with the specified
/// `keyName`, and print one line per measurement.
template <class KEY>
void benchmark(const char *keyName, Uint64 numKeys)
{
    typedef bdlc::LinkedHashMap<KEY, Uint64>  LinkedMap;
    typedef bsl::unordered_map<KEY, Uint64>   UnorderedMap;
    typedef BenchLruBaseline<KEY>             Baseline;

    bslma::NewDeleteAllocator nda;

    const Uint64 k_NUM_OPS = 4000000;
    const Uint64 reps      = numKeys >= 1000000
                             ? 1
                             : (2000000 + numKeys - 1) / numKeys;

    bsl::vector<KEY> keys(&nda);
    bsl::vector<KEY> absent(&nda);
    bsl::vector<KEY> queries(&nda);
    bsl::vector<KEY> lruQueries(&nda);
    Uint64           state = numKeys * 13 + 5;
    for (Uint64 i = 0; i < numKeys; ++i) {
        KEY key;
        loadBenchKey(&key, nextRandom64(&state));
        keys.push_back(key);
        loadBenchKey(&key, nextRandom64(&state));
        absent.push_back(key);
    }
    for (Uint64 i = 0; i < k_NUM_OPS && i < (1u << 20); ++i) {
        queries.push_back(keys[nextRandom64(&state) % numKeys]);
    }

    // LRU workload: a cache holding `numKeys / 2` of the `numKeys` keys,
    // with a skewed key choice (two random draws, the smaller wins) so the
    // hit rate is about 70%.

    const Uint64 capacity = numKeys / 2;
    for (Uint64 i = 0; i < (1u << 20); ++i) {
        Uint64 a = nextRandom64(&state) % numKeys;
        Uint64 b = nextRandom64(&state) % numKeys;
        lruQueries.push_back(keys[a < b ? a : b]);
    }

    bsls::Stopwatch tLi, tLh, tLp, tLm, tLit, tLe;
    bsls::Stopwatch tUi, tUh, tUm, tUit, tUe;
    bsls::Stopwatch tBi, tBh, tBe;
    Uint64          sL = 0, sU = 0, sB = 0;

    for (Uint64 r = 0; r < reps; ++r) {
        LinkedMap    lm(&nda);
        UnorderedMap um(&nda);
        Baseline     bl(&nda);

        tLi.start();
        for (Uint64 i = 0; i < numKeys; ++i) {
            lm[keys[i]] = i;
        }
        tLi.stop();

        tUi.start();
        for (Uint64 i = 0; i < numKeys; ++i) {
            um[keys[i]] = i;
        }
        tUi.stop();

        tBi.start();
        for (Uint64 i = 0; i < numKeys; ++i) {
            bl.insertNew(keys[i], i);
        }
        tBi.stop();

        if (0 == r) {
            const Uint64 numLookups = k_NUM_OPS;
            const Uint64 mask       = queries.size();

            tLh.start();
            for (Uint64 i = 0; i < numLookups; ++i) {
                sL += lm.peek(queries[i % mask])->second;
            }
            tLh.stop();

            tUh.start();
            for (Uint64 i = 0; i < numLookups; ++i) {
                sU += um.find(queries[i % mask])->second;
            }
            tUh.stop();

            // Lookups that reorder: access-order `find` vs. the baseline's
            // `find` + `splice`.

            LinkedMap la(Ordering::e_ACCESS_ORDER, &nda);
            for (Uint64 i = 0; i < numKeys; ++i) {
                la[keys[i]] = i;
            }
            tLp.start();
            for (Uint64 i = 0; i < numLookups; ++i) {
                sL += la.find(queries[i % mask])->second;
            }
            tLp.stop();

            tBh.start();
            for (Uint64 i = 0; i < numLookups; ++i) {
                sB += *bl.touch(queries[i % mask]);
            }
            tBh.stop();

            tLm.start();
            for (Uint64 i = 0; i < numLookups; ++i) {
                sL += lm.peek(absent[i % numKeys]) == lm.end();
            }
            tLm.stop();

            tUm.start();
            for (Uint64 i = 0; i < numLookups; ++i) {
                sU += um.find(absent[i % numKeys]) == um.end();
            }
            tUm.stop();
        }

        const Uint64 iterReps = (4000000 + numKeys - 1) / numKeys;
        tLit.start();
        for (Uint64 k = 0; k < iterReps; ++k) {
            for (typename LinkedMap::const_iterator it = lm.begin();
                 it != lm.end();
                 ++it) {
                sL += it->second;
            }
        }
        tLit.stop();

        tUit.start();
        for (Uint64 k = 0; k < iterReps; ++k) {
            for (typename UnorderedMap::const_iterator it = um.begin();
                 it != um.end();
                 ++it) {
                sU += it->second;
            }
        }
        tUit.stop();

        tLe.start();
        for (Uint64 i = 0; i < numKeys; ++i) {
            sL += lm.erase(queries[i % queries.size()]);
        }
        tLe.stop();

        tUe.start();
        for (Uint64 i = 0; i < numKeys; ++i) {
            sU += um.erase(queries[i % queries.size()]);
        }
        tUe.stop();

        tBe.start();
        for (Uint64 i = 0; i < numKeys; ++i) {
            const KEY& key = keys[numKeys - 1 - i];
            bl.erase(key);
        }
        tBe.stop();
    }

    // LRU cache workload.

    bsls::Stopwatch tLl, tBl;
    Uint64          hitsL = 0, hitsB = 0;
    {
        LinkedMap lm(Ordering::e_ACCESS_ORDER, &nda);
        tLl.start();
        for (Uint64 i = 0; i < k_NUM_OPS; ++i) {
            const KEY&                   key = lruQueries[i % (1u << 20)];
            typename LinkedMap::iterator it  = lm.find(key);
            if (it != lm.end()) {
                ++hitsL;
                sL += it->second;
            }
            else {
                if (lm.size() == capacity) {
                    lm.pop_front();
                }
                lm[key] = i;
            }
        }
        tLl.stop();
    }
    {
        Baseline bl(&nda);
        tBl.start();
        for (Uint64 i = 0; i < k_NUM_OPS; ++i) {
            const KEY& key   = lruQueries[i % (1u << 20)];
            Uint64    *value = bl.touch(key);
            if (value) {
                ++hitsB;
                sB += *value;
            }
            else {
                if (bl.size() == capacity) {
                    bl.evict();
                }
                bl.insertNew(key, i);
            }
        }
        tBl.stop();
    }
    ASSERTV(keyName, numKeys, hitsL == hitsB);

    // Memory.

    bsls::Types::Int64 bytesL, bytesU, bytesB, blocksL, blocksU, blocksB;
    {
        bslma::TestAllocator ta("bench", false);
        LinkedMap            lm(&ta);
        for (Uint64 i = 0; i < numKeys; ++i) {
            lm[keys[i]] = i;
        }
        bytesL  = ta.numBytesInUse();
        blocksL = ta.numBlocksInUse();
    }
    {
        bslma::TestAllocator ta("bench", false);
        UnorderedMap         um(&ta);
        for (Uint64 i = 0; i < numKeys; ++i) {
            um[keys[i]] = i;
        }
        bytesU  = ta.numBytesInUse();
        blocksU = ta.numBlocksInUse();
    }
    {
        bslma::TestAllocator ta("bench", false);
        Baseline             bl(&ta);
        for (Uint64 i = 0; i < numKeys; ++i) {
            bl.insertNew(keys[i], i);
        }
        bytesB  = ta.numBytesInUse();
        blocksB = ta.numBlocksInUse();
    }

    const double N  = static_cast<double>(numKeys);
    const Uint64 NR = numKeys * reps;
    printf("%-6s n=%-8llu (ns/op)          Linked  unordered   LRU-base\n",
           keyName,
           static_cast<unsigned long long>(numKeys));
    printf("  insert                      %8.1f %8.1f %8.1f\n",
           nsPer(tLi, NR), nsPer(tUi, NR), nsPer(tBi, NR));
    printf("  find hit (no reorder)       %8.1f %8.1f        -\n",
           nsPer(tLh, k_NUM_OPS), nsPer(tUh, k_NUM_OPS));
    printf("  find hit + move to back     %8.1f        - %8.1f\n",
           nsPer(tLp, k_NUM_OPS), nsPer(tBh, k_NUM_OPS));
    printf("  find miss                   %8.1f %8.1f        -\n",
           nsPer(tLm, k_NUM_OPS), nsPer(tUm, k_NUM_OPS));
    printf("  iterate (per element)       %8.2f %8.2f        -\n",
           nsPer(tLit, NR * ((4000000 + numKeys - 1) / numKeys)),
           nsPer(tUit, NR * ((4000000 + numKeys - 1) / numKeys)));
    printf("  erase                       %8.1f %8.1f %8.1f\n",
           nsPer(tLe, NR), nsPer(tUe, NR), nsPer(tBe, NR));
    printf("  LRU op (cap n/2, %4.1f%% hit) %8.1f        - %8.1f\n",
           100.0 * static_cast<double>(hitsL) / k_NUM_OPS,
           nsPer(tLl, k_NUM_OPS), nsPer(tBl, k_NUM_OPS));
    printf("  bytes/key (blocks/key)      %5.1f(%.2f) %5.1f(%.2f) "
           "%5.1f(%.2f)\n",
           bytesL / N, blocksL / N,
           bytesU / N, blocksU / N,
           bytesB / N, blocksB / N);
    if (veryVerbose) {
        P_(sL) P_(sU) P(sB)
    }
}

// ============================================================================
//                            USAGE EXAMPLE
// ----------------------------------------------------------------------------

static int numLookups = 0;

/// Return the display name of the specified `userId`.
bsl::string lookUpDisplayName(int userId)
{
    ++numLookups;
    return bsl::string(static_cast<bsl::size_t>(userId % 26),
                       static_cast<char>('a' + userId % 26));
}

typedef bdlc::LinkedHashMap<int, bsl::string> NameCache;

/// Return the display name of the specified `userId`, using the specified
/// `cache` (holding at most the specified `capacity` elements) to avoid
/// calling `lookUpDisplayName` if possible.
const bsl::string& displayName(NameCache   *cache,
                               int          userId,
                               bsl::size_t  capacity)
{
    NameCache::iterator it = cache->find(userId);
    if (cache->end() != it) {
        return it->second;                                            // RETURN
    }

    if (cache->size() == capacity) {
        cache->pop_front();
    }
    return cache->insert(NameCache::value_type(
                                               userId,
                                               lookUpDisplayName(userId)))
                                                          .first->second;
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

    bslma::TestAllocator scratchAllocator("scratch", veryVeryVeryVerbose);
    g_scratch_p = &scratchAllocator;

    switch (test) { case 0:  // Zero is always the leading case.
      case 16: {
        // --------------------------------------------------------------------
        // USAGE EXAMPLE
        //   Extracted from component header file.
        //
        // Concerns:
        // 1. The usage examples provided in the component header file compile,
        //    link, and run as shown.
        //
        // Plan:
        // 1. Incorporate the usage examples from the header file into the
        //    test driver, remove leading comment characters, and replace
        //    `assert` with `ASSERT`.  (C-1)
        //
        // Testing:
        //   USAGE EXAMPLE
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "USAGE EXAMPLE" << endl
                          << "=============" << endl;

        // The example builds temporary strings with the default allocator.

        bslma::TestAllocator         da("default", veryVeryVeryVerbose);
        bslma::DefaultAllocatorGuard dag(&da);

///Example 1: A Least-Recently-Used Cache
/// - - - - - - - - - - - - - - - - - - -
// Next, we create a cache:
// ```
        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        NameCache cache(bdlc::LinkedHashTableOrdering::e_ACCESS_ORDER, &oa);
// ```
// Then, we look up some names:
// ```
        ASSERT("b"   == displayName(&cache, 1, 3));
        ASSERT("cc"  == displayName(&cache, 2, 3));
        ASSERT("ddd" == displayName(&cache, 3, 3));
        ASSERT(3     == numLookups);

        ASSERT("b"   == displayName(&cache, 1, 3));   // hit; 1 is most recent
        ASSERT(3     == numLookups);

        ASSERT("eeee" == displayName(&cache, 4, 3));  // miss; evicts 2
        ASSERT(4      == numLookups);
// ```
// Now, we verify the content of the cache, from least to most recently used,
// using `peek`, which (unlike `find`) does not change the order:
// ```
        ASSERT(3 == cache.size());
        ASSERT(3 == cache.front().first);
        ASSERT(4 == cache.back().first);
        ASSERT(cache.end() == cache.peek(2));
        ASSERT(cache.end() != cache.peek(3));
        ASSERT(3 == cache.front().first);             // `peek` did not reorder
// ```
//
///Example 2: Iterating in the Order of the Most Recent Update
/// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
// First, we create a map using the write-order policy:
// ```
        bdlc::LinkedHashMap<bsl::string, double> readings(
                                 bdlc::LinkedHashTableOrdering::e_WRITE_ORDER,
                                 &oa);
// ```
// Then, we record readings for three sensors:
// ```
        readings.insert_or_assign("north", 1.5);
        readings.insert_or_assign("south", 2.5);
        readings.insert_or_assign("east",  3.5);
// ```
// Next, we read a value with `find`, which, under `e_WRITE_ORDER`, does not
// reorder:
// ```
        ASSERT(1.5 == readings.find("north")->second);
        ASSERT("north" == readings.front().first);
// ```
// Then, we update the "north" sensor, which moves it to the back:
// ```
        readings.insert_or_assign("north", 1.75);
// ```
// Finally, we print the readings in update order:
// ```
        bsl::ostringstream os(&oa);
        for (bdlc::LinkedHashMap<bsl::string, double>::const_iterator
                                                        it  = readings.begin();
                                                        it != readings.end();
                                                      ++it) {
            os << it->first << '=' << it->second << ' ';
        }
        ASSERT("south=2.5 east=3.5 north=1.75 " == os.str());
// ```
      } break;
      case 15: {
        // --------------------------------------------------------------------
        // TRAITS AND PRECONDITIONS
        //
        // Concerns:
        // 1. The map declares `bslma::UsesBslmaAllocator` and
        //    `bslalg::HasStlIterators`, and is not bitwise moveable (the
        //    list is anchored in the object).
        //
        // 2. The documented preconditions of `front`, `back`, `pop_front`,
        //    `pop_back`, `erase(position)`, `moveToBack`, `moveToFront`, and
        //    member `swap` are checked in safe mode.
        //
        // Plan:
        // 1. Check the traits with `BSLMF_ASSERT`-style runtime checks.
        //    (C-1)
        //
        // 2. Use `ASSERT_SAFE_FAIL` and `ASSERT_SAFE_PASS` on empty and
        //    non-empty maps.  (C-2)
        //
        // Testing:
        //   CONCERN: the type has the expected traits
        //   CONCERN: precondition violations are detected
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "TRAITS AND PRECONDITIONS" << endl
                          << "========================" << endl;

        ASSERT( bslma::UsesBslmaAllocator<Obj>::value);
        ASSERT( bslalg::HasStlIterators<Obj>::value);
        ASSERT(!bslmf::IsBitwiseMoveable<Obj>::value);
        ASSERT((bsl::is_same<Obj::allocator_type, bsl::allocator<> >::value));
        ASSERT((bsl::is_same<Obj::OrderingPolicy, Ordering::Enum>::value));

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other",  veryVeryVeryVerbose);

        bsls::AssertTestHandlerGuard hG;

        Obj mX(&oa);  const Obj& X = mX;

        ASSERT_SAFE_FAIL(mX.front());
        ASSERT_SAFE_FAIL(X.front());
        ASSERT_SAFE_FAIL(mX.back());
        ASSERT_SAFE_FAIL(X.back());
        ASSERT_SAFE_FAIL(mX.pop_front());
        ASSERT_SAFE_FAIL(mX.pop_back());
        ASSERT_SAFE_FAIL(mX.erase(X.end()));
        ASSERT_SAFE_FAIL(mX.moveToBack(X.end()));
        ASSERT_SAFE_FAIL(mX.moveToFront(X.end()));

        gg(&mX, "ABC");

        ASSERT_SAFE_PASS(mX.front());
        ASSERT_SAFE_PASS(X.front());
        ASSERT_SAFE_PASS(mX.back());
        ASSERT_SAFE_PASS(X.back());
        ASSERT_SAFE_PASS(mX.moveToBack(X.begin()));
        ASSERT_SAFE_PASS(mX.moveToFront(--X.end()));
        ASSERT_SAFE_FAIL(mX.erase(X.end()));
        ASSERT_SAFE_FAIL(mX.moveToBack(X.end()));
        ASSERT_SAFE_FAIL(mX.moveToFront(X.end()));
        ASSERT_SAFE_PASS(mX.erase(X.begin()));
        ASSERT_SAFE_PASS(mX.pop_front());
        ASSERT_SAFE_PASS(mX.pop_back());
        ASSERT(X.empty());

        Obj mY(&oa);
        Obj mZ(&za);
        ASSERT_SAFE_PASS(mX.swap(mY));
        ASSERT_SAFE_FAIL(mX.swap(mZ));
      } break;
      case 14: {
        // --------------------------------------------------------------------
        // ERASE, POP, REORDER, REHASH, AND STABILITY
        //
        // Concerns:
        // 1. `erase(key)` returns the number of elements removed, and the
        //    `erase` overloads taking positions return the position after
        //    the erased elements.
        //
        // 2. `pop_front` and `pop_back` remove the first and last elements,
        //    and `front` and `back` (both overloads) refer to them; the
        //    non-`const` overloads give modifiable access.
        //
        // 3. `moveToBack` and `moveToFront` reorder an element regardless of
        //    the policy.
        //
        // 4. `rehash` and `reserve` never decrease below the size, keep the
        //    order, and `load_factor` is `size() / bucket_count()`.
        //
        // 5. Erasure releases memory, and no iterator, pointer, or reference
        //    to an element other than an erased one is invalidated by any
        //    operation in this test.
        //
        // Plan:
        // 1. For each policy, apply each operation to a map and to a model
        //    and compare, keeping a pointer to every element and checking
        //    that it is unchanged.  (C-1..5)
        //
        // Testing:
        //   size_t erase(const KEY&);
        //   iterator erase(const_iterator);
        //   iterator erase(iterator);
        //   iterator erase(const_iterator, const_iterator);
        //   value_type& front();
        //   value_type& back();
        //   const value_type& front() const;
        //   const value_type& back() const;
        //   void pop_front();
        //   void pop_back();
        //   void moveToBack(const_iterator);
        //   void moveToFront(const_iterator);
        //   void rehash(size_t);
        //   void reserve(size_t);
        //   float load_factor() const;
        //   CONCERN: iterators and references are stable
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "ERASE, POP, REORDER, REHASH, AND STABILITY"
                          << endl
                          << "=========================================="
                          << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        for (int p = 0; p < k_NUM_POLICIES; ++p) {
            const Ordering::Enum POLICY = k_POLICIES[p];

            Obj   mX(POLICY, &oa);  const Obj& X = mX;
            Model model(g_scratch_p);
            gg(&mX, "ABCDEFGHIJ");
            ggModel(&model, "ABCDEFGHIJ");

            bsl::vector<const Value *> addresses(11, 0, g_scratch_p);
            for (Obj::const_iterator it = X.begin(); it != X.end(); ++it) {
                addresses[it->first] = &*it;
            }

            // `front`, `back`, and modifiable access.

            mX.front().second = 1000;
            mX.back().second  = 1001;
            model.front().second = 1000;
            model.back().second  = 1001;
            ASSERTV(p, &X.front() == addresses[1]);
            ASSERTV(p, &X.back()  == addresses[10]);
            ASSERTV(p, verify(X, model));

            // `moveToBack` and `moveToFront` reorder under every policy.

            mX.moveToBack(X.peek(3));
            modelMoveToBack(&model, modelFind(model, 3));
            ASSERTV(p, verify(X, model));

            mX.moveToFront(X.peek(7));
            modelMoveToFront(&model, modelFind(model, 7));
            ASSERTV(p, verify(X, model));

            mX.moveToFront(X.begin());   // no-op moves
            mX.moveToBack(--X.end());
            ASSERTV(p, verify(X, model));

            // `rehash` and `reserve`.

            mX.rehash(1000);
            ASSERTV(p, X.bucket_count() >= 1000);
            ASSERTV(p, verify(X, model));
            ASSERTV(p, X.load_factor() ==
                                     static_cast<float>(X.size()) /
                                     static_cast<float>(X.bucket_count()));
            mX.rehash(0);
            ASSERTV(p, X.bucket_count() >= X.size());
            ASSERTV(p, verify(X, model));
            mX.reserve(500);
            ASSERTV(p, X.bucket_count() >= 500);
            ASSERTV(p, verify(X, model));
            mX.reserve(0);
            ASSERTV(p, verify(X, model));

            // `erase(key)`.

            const bsls::Types::Int64 BLOCKS = oa.numBlocksInUse();
            ASSERTV(p, 1 == mX.erase(5));
            ASSERTV(p, 0 == mX.erase(5));
            ASSERTV(p, 0 == mX.erase(99));
            model.erase(model.begin() + modelFind(model, 5));
            addresses[5] = 0;
            ASSERTV(p, verify(X, model));
            ASSERTV(p, BLOCKS - 1 == oa.numBlocksInUse());

            // `erase(const_iterator)` and `erase(iterator)`.

            {
                Obj::const_iterator pos  = X.peek(2);
                Obj::const_iterator next = pos;
                ++next;
                ASSERTV(p, next == mX.erase(pos));
                model.erase(model.begin() + modelFind(model, 2));
                addresses[2] = 0;
                ASSERTV(p, verify(X, model));

                Obj::iterator mpos = mX.peek(4);
                Obj::iterator mnext = mpos;
                ++mnext;
                ASSERTV(p, mnext == mX.erase(mpos));
                model.erase(model.begin() + modelFind(model, 4));
                addresses[4] = 0;
                ASSERTV(p, verify(X, model));
            }

            // `pop_front` and `pop_back`.

            addresses[X.front().first] = 0;
            mX.pop_front();
            model.erase(model.begin());
            ASSERTV(p, verify(X, model));

            addresses[X.back().first] = 0;
            mX.pop_back();
            model.pop_back();
            ASSERTV(p, verify(X, model));

            // All surviving elements are where they were.

            for (Obj::const_iterator it = X.begin(); it != X.end(); ++it) {
                ASSERTV(p, it->first, addresses[it->first] == &*it);
            }

            // `erase(first, last)`, for every sub-range.

            for (int f = 0; f <= static_cast<int>(model.size()); ++f) {
                for (int l = f; l <= static_cast<int>(model.size()); ++l) {
                    Obj   mY(X, &oa);  const Obj& Y = mY;
                    Model m2(model, g_scratch_p);

                    Obj::const_iterator first = Y.begin();
                    for (int i = 0; i < f; ++i) {
                        ++first;
                    }
                    Obj::const_iterator last = Y.begin();
                    for (int i = 0; i < l; ++i) {
                        ++last;
                    }
                    ASSERTV(p, f, l, last == mY.erase(first, last));
                    m2.erase(m2.begin() + f, m2.begin() + l);
                    ASSERTV(p, f, l, verify(Y, m2));
                }
            }

            while (!X.empty()) {
                mX.pop_back();
            }
            ASSERTV(p, 1 == oa.numBlocksInUse());   // the bucket array
        }
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 13: {
        // --------------------------------------------------------------------
        // INSERT OVERLOADS
        //
        // Concerns:
        // 1. Each `insert` overload inserts a new element at the back,
        //    copying or moving the argument into memory from the object
        //    allocator, and returns its position.
        //
        // 2. Inserting an existing key does not change its value and does
        //    not allocate; it is an access (the element moves to the back
        //    only under `e_ACCESS_ORDER`).  The hint is ignored.
        //
        // 3. Range and initializer-list insertion insert in order, as
        //    individual `insert` calls would.
        //
        // 4. Inserting a single element provides the strong guarantee.
        //
        // Plan:
        // 1. Using `TestDriver::testCase13` for several key and value types,
        //    insert with each overload under exception injection, and check
        //    the order against a model.  (C-1..4)
        //
        // 2. Check each overload of `insert` for an existing key, for each
        //    policy, against a model.  (C-2)
        //
        // 3. Insert from an initializer list.  (C-3)
        //
        // Testing:
        //   pair<iterator, bool> insert(MovableRef<value_type>);
        //   iterator insert(const_iterator, const value_type&);
        //   iterator insert(const_iterator, MovableRef<value_type>);
        //   void insert(INPUT_ITERATOR, INPUT_ITERATOR);
        //   void insert(initializer_list<value_type>);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "INSERT OVERLOADS" << endl
                          << "================" << endl;

        TestDriver<int, int>::testCase13();
        TestDriver<int, bsltf::AllocTestType>::testCase13();
        TestDriver<bsl::string, bsl::string>::testCase13();
        TestDriver<bsl::string, bsltf::MovableAllocTestType>::testCase13();

        // A moved `value_type` has its mapped value moved.
        {
            typedef bdlc::LinkedHashMap<int, bsltf::MovableAllocTestType>
                                                                     MoveMap;
            bslma::TestAllocator oa("object", veryVeryVeryVerbose);
            MoveMap              mX(&oa);

            Holder<MoveMap::value_type> entry(1, bsltf::MovableAllocTestType(
                                                              7, g_scratch_p));
            mX.insert(bslmf::MovableRefUtil::move(entry.object()));
            ASSERT(bsltf::MoveState::e_MOVED ==
                                                mX.front().second.movedInto());
            ASSERT(&oa == mX.front().second.allocator());
        }

        if (verbose) cout << "Existing keys, for each policy." << endl;

        for (int p = 0; p < k_NUM_POLICIES; ++p) {
            bslma::TestAllocator oa("object", veryVeryVeryVerbose);
            Obj                  mX(k_POLICIES[p], &oa);  const Obj& X = mX;
            Model                model(g_scratch_p);
            gg(&mX, "ABCDE");
            ggModel(&model, "ABCDE");

            const bslma::TestAllocatorMonitor oam(&oa);
            for (int k = 1; k <= 4; ++k) {
                Value v(k, 999);
                switch (k) {
                  case 1: mX.insert(v);                         break;
                  case 2: mX.insert(bslmf::MovableRefUtil::move(v)); break;
                  case 3: mX.insert(X.begin(), v);              break;
                  default: mX.insert(X.end(),
                                     bslmf::MovableRefUtil::move(v));
                }
                if (Ordering::e_ACCESS_ORDER == k_POLICIES[p]) {
                    modelMoveToBack(&model, modelFind(model, k));
                }
                ASSERTV(p, k, verify(X, model));
            }
            ASSERTV(p, oam.isTotalSame());
        }

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
        if (verbose) cout << "Initializer list." << endl;
        {
            bslma::TestAllocator oa("object", veryVeryVeryVerbose);
            Obj                  mX(&oa);  const Obj& X = mX;
            Model                model(g_scratch_p);
            gg(&mX, "AB");
            mX.insert({ Value(3, 30), Value(1, 99), Value(4, 40) });
            ggModel(&model, "ABCD");
            ASSERT(verify(X, model));
        }
#endif
      } break;
      case 12: {
        // --------------------------------------------------------------------
        // ORDERING POLICIES AND ELEMENT ACCESS
        //
        // Concerns:
        // 1. Under each policy, each method classifies its effect on an
        //    existing element as documented: `insert_or_assign` and
        //    `operator[]` are writes; `insert`, non-`const` `find`, and
        //    non-`const` `at` are accesses; `peek`, `contains`, `count`,
        //    `equal_range`, `const` `find`, and `const` `at` never reorder.
        //    A new element is always placed at the back.
        //
        // 2. `operator[]` inserts a default-constructed value, `at` throws
        //    `std::out_of_range` for an absent key, and `insert_or_assign`
        //    assigns an existing value.  Both key overloads (copied and
        //    moved) behave the same.
        //
        // 3. The elements use the object allocator, and inserting one
        //    element provides the strong guarantee.
        //
        // Plan:
        // 1. For each policy, apply 3000 pseudo-random operations, drawn
        //    from every method under test, on 16 keys to a map and to a
        //    model that implements the documented rules, and compare after
        //    each operation.  (C-1)
        //
        // 2. Using `TestDriver::testCase12` for several key and value types,
        //    exercise `operator[]`, `at`, and `insert_or_assign` with
        //    exception injection and allocator checks.  (C-2,3)
        //
        // Testing:
        //   VALUE& operator[](const KEY&);
        //   VALUE& operator[](MovableRef<KEY>);
        //   VALUE& at(const KEY&);
        //   iterator find(const KEY&);
        //   pair<iterator, bool> insert_or_assign(const KEY&, OBJ&&);
        //   pair<iterator, bool> insert_or_assign(MovableRef<KEY>, OBJ&&);
        //   iterator peek(const KEY&);
        //   const VALUE& at(const KEY&) const;
        //   bool contains(const KEY&) const;
        //   size_t count(const KEY&) const;
        //   pair<const_iter, const_iter> equal_range(const KEY&) const;
        //   const_iterator find(const KEY&) const;
        //   const_iterator peek(const KEY&) const;
        //   CONCERN: each method reorders as documented for each policy
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "ORDERING POLICIES AND ELEMENT ACCESS" << endl
                          << "====================================" << endl;

        for (int p = 0; p < k_NUM_POLICIES; ++p) {
            const Ordering::Enum POLICY = k_POLICIES[p];
            const bool           WRITES = Ordering::e_INSERTION_ORDER
                                                                    != POLICY;
            const bool           ACCESSES = Ordering::e_ACCESS_ORDER
                                                                    == POLICY;

            bslma::TestAllocator oa("object", veryVeryVeryVerbose);
            Obj                  mX(POLICY, &oa);  const Obj& X = mX;
            Model                model(g_scratch_p);

            Uint64 state = 12345 + p;
            for (int op = 0; op < 3000; ++op) {
                const int  key   = static_cast<int>(nextRandom64(&state) % 16);
                const int  value = op;
                const int  kind  = static_cast<int>(nextRandom64(&state) % 17);
                const int  index = modelFind(model, key);
                const bool found = index >= 0;

                if (veryVeryVerbose) { P_(op) P_(kind) P(key) }

                // `reorder` is the kind of effect on an existing element: 0
                // for none, 1 for an access, 2 for a write.

                int reorder = 0;

                switch (kind) {
                  case 0: {
                    bsl::pair<Obj::iterator, bool> rc =
                                                 mX.insert(Value(key, value));
                    ASSERTV(p, op, rc.second == !found);
                    ASSERTV(p, op, key == rc.first->first);
                    if (!found) {
                        model.push_back(ModelEntry(key, value));
                    }
                    reorder = 1;
                  } break;
                  case 1: {
                    bsl::pair<Obj::iterator, bool> rc =
                                               mX.insert_or_assign(key, value);
                    ASSERTV(p, op, rc.second == !found);
                    ASSERTV(p, op, value == rc.first->second);
                    if (found) {
                        model[index].second = value;
                    }
                    else {
                        model.push_back(ModelEntry(key, value));
                    }
                    reorder = 2;
                  } break;
                  case 2: {
                    int                            k = key;
                    bsl::pair<Obj::iterator, bool> rc = mX.insert_or_assign(
                                         bslmf::MovableRefUtil::move(k),
                                         value);
                    ASSERTV(p, op, rc.second == !found);
                    if (found) {
                        model[index].second = value;
                    }
                    else {
                        model.push_back(ModelEntry(key, value));
                    }
                    reorder = 2;
                  } break;
                  case 3: {
                    int& ref = mX[key];
                    ASSERTV(p, op, found || 0 == ref);
                    ref = value;
                    if (found) {
                        model[index].second = value;
                    }
                    else {
                        model.push_back(ModelEntry(key, value));
                    }
                    reorder = 2;
                  } break;
                  case 4: {
                    int  k = key;
                    int& ref = mX[bslmf::MovableRefUtil::move(k)];
                    ASSERTV(p, op, !found || model[index].second == ref);
                    if (!found) {
                        ASSERTV(p, op, 0 == ref);
                        model.push_back(ModelEntry(key, 0));
                    }
                    reorder = 2;
                  } break;
                  case 5: {
                    Obj::iterator it = mX.find(key);
                    ASSERTV(p, op, found == (X.end() != it));
                    ASSERTV(p, op, !found || model[index].second ==
                                                                  it->second);
                    reorder = 1;
                  } break;
                  case 6: {
                    if (found) {
                        ASSERTV(p, op, model[index].second == mX.at(key));
                        reorder = 1;
                    }
                  } break;
                  case 7: {
                    Obj::iterator it = mX.peek(key);
                    ASSERTV(p, op, found == (X.end() != it));
                    if (found) {
                        it->second = value;            // modify, no reorder
                        model[index].second = value;
                    }
                  } break;
                  case 8: {
                    ASSERTV(p, op, found == (X.end() != X.peek(key)));
                    ASSERTV(p, op, found == (X.end() != X.find(key)));
                    ASSERTV(p, op, found == X.contains(key));
                    ASSERTV(p, op, (found ? 1u : 0u) == X.count(key));
                    if (found) {
                        ASSERTV(p, op, model[index].second == X.at(key));
                    }
                    bsl::pair<Obj::const_iterator, Obj::const_iterator> range =
                                                         X.equal_range(key);
                    ASSERTV(p, op, found == (range.first != range.second));
                    if (found) {
                        ASSERTV(p, op, key == range.first->first);
                        ++range.first;
                        ASSERTV(p, op, range.first == range.second);
                    }
                    else {
                        ASSERTV(p, op, X.end() == range.first);
                    }
                  } break;
                  case 9: {
                    ASSERTV(p, op, (found ? 1u : 0u) == mX.erase(key));
                    if (found) {
                        model.erase(model.begin() + index);
                    }
                  } break;
                  case 10: {
                    if (found) {
                        mX.moveToBack(X.peek(key));
                        modelMoveToBack(&model, index);
                    }
                  } break;
                  case 11: {
                    if (found) {
                        mX.moveToFront(X.peek(key));
                        modelMoveToFront(&model, index);
                    }
                  } break;
                  case 12: {
                    if (!X.empty()) {
                        mX.pop_front();
                        model.erase(model.begin());
                    }
                  } break;
                  case 13: {
                    if (!X.empty()) {
                        mX.pop_back();
                        model.pop_back();
                    }
                  } break;
                  case 14: {
                    Obj::iterator it = mX.insert(X.begin(), Value(key, value));
                    ASSERTV(p, op, key == it->first);
                    if (!found) {
                        model.push_back(ModelEntry(key, value));
                    }
                    reorder = 1;
                  } break;
                  case 15: {
                    mX.rehash(static_cast<bsl::size_t>(op % 64));
                  } break;
                  default: {
                    if (found) {
                        mX.erase(X.peek(key));
                        model.erase(model.begin() + index);
                    }
                  } break;
                }

                if (found && ((1 == reorder && ACCESSES)
                           || (2 == reorder && WRITES))) {
                    modelMoveToBack(&model, modelFind(model, key));
                }
                ASSERTV(p, op, kind, verify(X, model));
            }
        }

        if (verbose) cout << "Allocators and exceptions." << endl;

        TestDriver<int, int>::testCase12();
        TestDriver<int, bsltf::AllocTestType>::testCase12();
        TestDriver<bsl::string, bsl::string>::testCase12();
        TestDriver<bsl::string, bsltf::MovableAllocTestType>::testCase12();
      } break;
      case 11: {
        // --------------------------------------------------------------------
        // VALUE CONSTRUCTORS AND INITIALIZER-LIST ASSIGNMENT
        //
        // Concerns:
        // 1. Each constructor sets the ordering policy, the functors, the
        //    allocator, and the initial capacity it is given, using the
        //    defaults (`e_INSERTION_ORDER`, default functors, default
        //    allocator) for the arguments it is not given.
        //
        // 2. The range and initializer-list constructors insert in order,
        //    ignoring later duplicates (the first value wins).
        //
        // 3. Initializer-list assignment replaces the elements and keeps the
        //    policy and allocator.
        //
        // 4. The constructors are exception neutral.
        //
        // Plan:
        // 1. Construct with each constructor, with and without an allocator,
        //    and check the attributes.  (C-1)
        //
        // 2. Construct from ranges containing duplicates, under exception
        //    injection, and compare with a model.  (C-2,4)
        //
        // 3. Assign from an initializer list.  (C-3)
        //
        // Testing:
        //   LinkedHashMap(OrderingPolicy, const allocator_type& a = {});
        //   LinkedHashMap(OrderingPolicy, size_t, a = {});
        //   LinkedHashMap(OrderingPolicy, size_t, const HASH&, a = {});
        //   LinkedHashMap(OrderingPolicy, size_t, HASH, EQUAL, a = {});
        //   LinkedHashMap(INPUT_ITERATOR, INPUT_ITERATOR, a = {});
        //   LinkedHashMap(INPUT_ITERATOR, INPUT_ITERATOR, OrderingPolicy, a);
        //   LinkedHashMap(initializer_list<value_type>, a = {});
        //   LinkedHashMap(initializer_list<value_type>, OrderingPolicy, a);
        //   LinkedHashMap& operator=(initializer_list<value_type>);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                     << "VALUE CONSTRUCTORS AND INITIALIZER-LIST ASSIGNMENT"
                     << endl
                     << "=================================================="
                     << endl;

        bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator         da("default", veryVeryVeryVerbose);
        bslma::DefaultAllocatorGuard dag(&da);

        for (int p = 0; p < k_NUM_POLICIES; ++p) {
            const Ordering::Enum POLICY = k_POLICIES[p];
            {
                Obj mX(POLICY);
                ASSERTV(p, POLICY == mX.orderingPolicy());
                ASSERTV(p, &da == mX.get_allocator().mechanism());
                ASSERTV(p, 0 == mX.bucket_count());
                Obj mY(POLICY, &oa);
                ASSERTV(p, POLICY == mY.orderingPolicy());
                ASSERTV(p, &oa == mY.get_allocator().mechanism());
                ASSERTV(p, 0 == oa.numBlocksInUse());
            }
            {
                Obj mX(POLICY, 100);
                ASSERTV(p, POLICY == mX.orderingPolicy());
                ASSERTV(p, &da == mX.get_allocator().mechanism());
                ASSERTV(p, 100 <= mX.bucket_count());
                Obj mY(POLICY, 100, &oa);
                ASSERTV(p, 100 <= mY.bucket_count());
                ASSERTV(p, &oa == mY.get_allocator().mechanism());
                ASSERTV(p, 1 == oa.numBlocksInUse());
                Obj mZ(POLICY, 0, &oa);
                ASSERTV(p, 0 == mZ.bucket_count());
            }
            {
                FunctorObj mX(POLICY, 10, TestHash(7));
                ASSERTV(p, 7 == mX.hash_function().id());
                ASSERTV(p, 0 == mX.key_eq().id());
                ASSERTV(p, POLICY == mX.orderingPolicy());
                ASSERTV(p, 10 <= mX.bucket_count());
                ASSERTV(p, &da == mX.get_allocator().mechanism());
                FunctorObj mY(POLICY, 10, TestHash(7), &oa);
                ASSERTV(p, 7 == mY.hash_function().id());
                ASSERTV(p, &oa == mY.get_allocator().mechanism());
            }
            {
                FunctorObj mX(POLICY, 3, TestHash(4), TestEqual(5));
                ASSERTV(p, 4 == mX.hash_function().id());
                ASSERTV(p, 5 == mX.key_eq().id());
                ASSERTV(p, POLICY == mX.orderingPolicy());
                ASSERTV(p, &da == mX.get_allocator().mechanism());
                FunctorObj mY(POLICY, 3, TestHash(4), TestEqual(5), &oa);
                ASSERTV(p, 5 == mY.key_eq().id());
                ASSERTV(p, &oa == mY.get_allocator().mechanism());
                mY[1] = 2;
                ASSERTV(p, 1 == mY.count(1));
            }
            ASSERTV(p, 0 == oa.numBlocksInUse());
        }
        ASSERT(0 == da.numBlocksInUse());

        if (verbose) cout << "Range constructors." << endl;
        {
            bsl::vector<Value> values(g_scratch_p);
            values.push_back(Value(3, 30));
            values.push_back(Value(1, 10));
            values.push_back(Value(3, 99));   // duplicate: ignored
            values.push_back(Value(2, 20));

            Model model(g_scratch_p);
            model.push_back(ModelEntry(3, 30));
            model.push_back(ModelEntry(1, 10));
            model.push_back(ModelEntry(2, 20));

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                Obj mX(values.begin(), values.end(), &oa);
                ASSERT(verify(mX, model));
                ASSERT(Ordering::e_INSERTION_ORDER == mX.orderingPolicy());
                ASSERT(&oa == mX.get_allocator().mechanism());
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                Obj mX(values.begin(),
                       values.end(),
                       Ordering::e_ACCESS_ORDER,
                       &oa);

                // The duplicate is an access under `e_ACCESS_ORDER`.

                Model m2(g_scratch_p);
                m2.push_back(ModelEntry(1, 10));
                m2.push_back(ModelEntry(3, 30));
                m2.push_back(ModelEntry(2, 20));
                ASSERT(verify(mX, m2));
                ASSERT(Ordering::e_ACCESS_ORDER == mX.orderingPolicy());
                ASSERT(&oa == mX.get_allocator().mechanism());
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            ASSERT(0 == oa.numBlocksInUse());

            {
                Obj mX(values.begin(), values.end());
                ASSERT(verify(mX, model));
                ASSERT(&da == mX.get_allocator().mechanism());
                Obj mY(values.begin(), values.end(), Ordering::e_WRITE_ORDER);
                ASSERT(verify(mY, model));
                ASSERT(Ordering::e_WRITE_ORDER == mY.orderingPolicy());
                ASSERT(&da == mY.get_allocator().mechanism());
            }
            ASSERT(0 == da.numBlocksInUse());
        }

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
        if (verbose) cout << "Initializer lists." << endl;
        {
            Model model(g_scratch_p);
            model.push_back(ModelEntry(3, 30));
            model.push_back(ModelEntry(1, 10));

            Obj mX({ Value(3, 30), Value(1, 10), Value(3, 99) }, &oa);
            ASSERT(verify(mX, model));
            ASSERT(&oa == mX.get_allocator().mechanism());

            Obj mY({ Value(3, 30), Value(1, 10) },
                   Ordering::e_ACCESS_ORDER,
                   &oa);
            ASSERT(verify(mY, model));
            ASSERT(Ordering::e_ACCESS_ORDER == mY.orderingPolicy());

            Obj mZ({ Value(3, 30), Value(1, 10) });
            ASSERT(&da == mZ.get_allocator().mechanism());
            Obj mW({ Value(3, 30), Value(1, 10) }, Ordering::e_WRITE_ORDER);
            ASSERT(Ordering::e_WRITE_ORDER == mW.orderingPolicy());

            Obj *mR = &(mY = { Value(5, 50), Value(6, 60) });
            ASSERT(mR == &mY);
            Model m2(g_scratch_p);
            m2.push_back(ModelEntry(5, 50));
            m2.push_back(ModelEntry(6, 60));
            ASSERT(verify(mY, m2));
            ASSERT(Ordering::e_ACCESS_ORDER == mY.orderingPolicy());
            ASSERT(&oa == mY.get_allocator().mechanism());
        }
        ASSERT(0 == oa.numBlocksInUse());
        ASSERT(0 == da.numBlocksInUse());
#endif
      } break;
      case 10: {
        // --------------------------------------------------------------------
        // MOVE CONSTRUCTORS AND MOVE ASSIGNMENT
        //   Note that BDEX streaming is not provided.
        //
        // Concerns:
        // 1. The move constructor, and the extended move constructor given
        //    the same allocator, take the elements without allocating, keep
        //    the policy, and leave the source empty and usable.
        //
        // 2. The extended move constructor given a different allocator moves
        //    each element into memory from that allocator and is exception
        //    neutral.
        //
        // 3. Move assignment gives the target the source's value, using the
        //    target's allocator; self-move-assignment is a no-op.
        //
        // Plan:
        // 1. Using `TestDriver::testCase10` for several key and value types,
        //    move maps of several sizes and check the results, the
        //    allocators, and allocator usage.  (C-1..3)
        //
        // Testing:
        //   LinkedHashMap(MovableRef<LinkedHashMap>);
        //   LinkedHashMap(MovableRef<LinkedHashMap>, const allocator_type&);
        //   LinkedHashMap& operator=(MovableRef<LinkedHashMap>);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "MOVE CONSTRUCTORS AND MOVE ASSIGNMENT" << endl
                          << "=====================================" << endl;

        TestDriver<int, int>::testCase10();
        TestDriver<int, bsltf::AllocTestType>::testCase10();
        TestDriver<bsl::string, bsl::string>::testCase10();
        TestDriver<bsl::string, bsltf::MovableAllocTestType>::testCase10();
      } break;
      case 9: {
        // --------------------------------------------------------------------
        // COPY-ASSIGNMENT OPERATOR
        //
        // Concerns:
        // 1. The target gets the value and policy of the source, keeps its
        //    allocator, and the elements use the target's allocator.
        //
        // 2. The operator returns a reference to the target.
        //
        // 3. Self-assignment is a no-op and does not allocate.
        //
        // 4. The strong guarantee is provided.
        //
        // Plan:
        // 1. Using `TestDriver::testCase9` for several key and value types,
        //    assign maps of all combinations of sizes under exception
        //    injection, with a guard that checks the target is unchanged on
        //    an exception.  (C-1..4)
        //
        // Testing:
        //   LinkedHashMap& operator=(const LinkedHashMap&);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "COPY-ASSIGNMENT OPERATOR" << endl
                          << "========================" << endl;

        TestDriver<int, int>::testCase9();
        TestDriver<int, bsltf::AllocTestType>::testCase9();
        TestDriver<bsl::string, bsl::string>::testCase9();
        TestDriver<bsl::string, bsltf::MovableAllocTestType>::testCase9();
      } break;
      case 8: {
        // --------------------------------------------------------------------
        // SWAP MEMBER AND FREE FUNCTIONS
        //
        // Concerns:
        // 1. Member `swap` exchanges the values, policies, and functors of
        //    two objects with the same allocator, without allocating.
        //
        // 2. Free `swap` does the same when the allocators are equal, and
        //    otherwise exchanges the values while each object keeps its
        //    allocator.
        //
        // 3. Swapping an object with itself is a no-op.
        //
        // 4. Iterators to elements remain valid and refer to the same
        //    elements, now in the other object, when the allocators match.
        //
        // Plan:
        // 1. Swap maps for all pairs of a set of specs, with the same and
        //    with different allocators, and compare with models.  (C-1..4)
        //
        // Testing:
        //   void swap(LinkedHashMap&);
        //   void swap(LinkedHashMap&, LinkedHashMap&);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "SWAP MEMBER AND FREE FUNCTIONS" << endl
                          << "==============================" << endl;

        static const char *SPECS[] = { "", "A", "AB", "CBA", "ABCDEFGHIJKL" };
        const int          NUM_SPECS = sizeof SPECS / sizeof *SPECS;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other",  veryVeryVeryVerbose);

        for (int i = 0; i < NUM_SPECS; ++i) {
            for (int j = 0; j < NUM_SPECS; ++j) {
                Model mi(g_scratch_p);  ggModel(&mi, SPECS[i]);
                Model mj(g_scratch_p);  ggModel(&mj, SPECS[j]);

                {
                    FunctorObj mX(Ordering::e_ACCESS_ORDER,
                                  0,
                                  TestHash(1),
                                  TestEqual(2),
                                  &oa);
                    FunctorObj mY(Ordering::e_WRITE_ORDER,
                                  0,
                                  TestHash(3),
                                  TestEqual(4),
                                  &oa);
                    for (bsl::size_t k = 0; k < mi.size(); ++k) {
                        mX[mi[k].first] = mi[k].second;
                    }
                    for (bsl::size_t k = 0; k < mj.size(); ++k) {
                        mY[mj[k].first] = mj[k].second;
                    }
                    FunctorObj::const_iterator xb = mX.begin();

                    const bslma::TestAllocatorMonitor oam(&oa);
                    mX.swap(mY);
                    ASSERTV(i, j, oam.isTotalSame());
                    ASSERTV(i, j, verify(mX, mj));
                    ASSERTV(i, j, verify(mY, mi));
                    ASSERTV(i, j, 3 == mX.hash_function().id());
                    ASSERTV(i, j, 4 == mX.key_eq().id());
                    ASSERTV(i, j, 1 == mY.hash_function().id());
                    ASSERTV(i, j, Ordering::e_WRITE_ORDER ==
                                                         mX.orderingPolicy());
                    ASSERTV(i, j, Ordering::e_ACCESS_ORDER ==
                                                         mY.orderingPolicy());
                    ASSERTV(i, j, mi.empty() || xb == mY.begin());

                    swap(mX, mY);
                    ASSERTV(i, j, oam.isTotalSame());
                    ASSERTV(i, j, verify(mX, mi));
                    ASSERTV(i, j, verify(mY, mj));

                    mX.swap(mX);
                    ASSERTV(i, j, verify(mX, mi));
                    swap(mY, mY);
                    ASSERTV(i, j, verify(mY, mj));
                    ASSERTV(i, j, oam.isTotalSame());
                }
                {
                    Obj mX(Ordering::e_ACCESS_ORDER, &oa);
                    Obj mY(&za);
                    gg(&mX, SPECS[i]);
                    gg(&mY, SPECS[j]);

                    swap(mX, mY);
                    ASSERTV(i, j, verify(mX, mj));
                    ASSERTV(i, j, verify(mY, mi));
                    ASSERTV(i, j, &oa == mX.get_allocator().mechanism());
                    ASSERTV(i, j, &za == mY.get_allocator().mechanism());
                    ASSERTV(i, j, Ordering::e_INSERTION_ORDER ==
                                                         mX.orderingPolicy());
                    ASSERTV(i, j, Ordering::e_ACCESS_ORDER ==
                                                         mY.orderingPolicy());
                }
                ASSERTV(i, j, 0 == oa.numBlocksInUse());
                ASSERTV(i, j, 0 == za.numBlocksInUse());
            }
        }
      } break;
      case 7: {
        // --------------------------------------------------------------------
        // COPY CONSTRUCTOR
        //
        // Concerns:
        // 1. The copy has the value (in the same order) and the policy of
        //    the original, and uses the supplied allocator (or the default
        //    allocator if none is supplied) for itself and its elements.
        //
        // 2. The original is unchanged, and the copy is independent of it.
        //
        // 3. The constructor is exception neutral.
        //
        // Plan:
        // 1. Using `TestDriver::testCase7` for several key and value types,
        //    copy maps of several sizes and policies, with and without an
        //    allocator, under exception injection.  (C-1..3)
        //
        // Testing:
        //   LinkedHashMap(const LinkedHashMap&, a = {});
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "COPY CONSTRUCTOR" << endl
                          << "================" << endl;

        TestDriver<int, int>::testCase7();
        TestDriver<int, bsltf::AllocTestType>::testCase7();
        TestDriver<bsl::string, bsl::string>::testCase7();
        TestDriver<bsl::string, bsltf::MovableAllocTestType>::testCase7();
      } break;
      case 6: {
        // --------------------------------------------------------------------
        // EQUALITY-COMPARISON OPERATORS
        //
        // Concerns:
        // 1. Two maps are equal if and only if they have the same size and
        //    equal (key, value) pairs at each position of their iteration
        //    orders.
        //
        // 2. The policy, the allocator, and the number of buckets are not
        //    salient.
        //
        // 3. `operator==` and `operator!=` are symmetric and are inverses.
        //
        // 4. Comparison does not allocate.
        //
        // Plan:
        // 1. Compare maps for all pairs of a table of specs, built with
        //    different policies, allocators, and capacities.  (C-1..4)
        //
        // Testing:
        //   bool operator==(const LinkedHashMap&, const LinkedHashMap&);
        //   bool operator!=(const LinkedHashMap&, const LinkedHashMap&);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "EQUALITY-COMPARISON OPERATORS" << endl
                          << "=============================" << endl;

        static const char *SPECS[] = {
            "", "A", "a", "B", "AB", "BA", "Ab", "aB", "ABC", "ACB", "CBA",
            "ABCD", "ABCDEFGHIJ", "ABCDEFGHIj", "JIHGFEDCBA"
        };
        const int          NUM_SPECS = sizeof SPECS / sizeof *SPECS;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other",  veryVeryVeryVerbose);

        for (int i = 0; i < NUM_SPECS; ++i) {
            for (int j = 0; j < NUM_SPECS; ++j) {
                const bool EXP = (i == j);

                Obj        mX(Ordering::e_ACCESS_ORDER, &oa);
                Obj        mY(Ordering::e_INSERTION_ORDER, 64, &za);
                const Obj& X = gg(&mX, SPECS[i]);
                const Obj& Y = gg(&mY, SPECS[j]);

                const bslma::TestAllocatorMonitor oam(&oa);
                const bslma::TestAllocatorMonitor zam(&za);

                ASSERTV(i, j, EXP == (X == Y));
                ASSERTV(i, j, EXP == (Y == X));
                ASSERTV(i, j, !EXP == (X != Y));
                ASSERTV(i, j, !EXP == (Y != X));
                ASSERTV(i, j, oam.isTotalSame());
                ASSERTV(i, j, zam.isTotalSame());
            }
        }
      } break;
      case 5: {
        // --------------------------------------------------------------------
        // PRINT AND OUTPUT OPERATOR
        //
        // Concerns:
        // 1. `print` writes the elements in iteration order, formatted by
        //    `bslim::Printer` according to `level` and `spacesPerLevel`, and
        //    returns the stream.
        //
        // 2. `operator<<` writes the single-line format and returns the
        //    stream.
        //
        // 3. Nothing is written to a bad stream.
        //
        // Plan:
        // 1. Use a table of specs, levels, and spacings with the expected
        //    output, and compare.  (C-1..3)
        //
        // Testing:
        //   ostream& print(ostream&, int level = 0, int sPL = 4) const;
        //   ostream& operator<<(ostream&, const LinkedHashMap&);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "PRINT AND OUTPUT OPERATOR" << endl
                          << "=========================" << endl;

        // `ostringstream::str()` returns a string that uses the default
        // allocator.

        bslma::TestAllocator         da("default", veryVeryVeryVerbose);
        bslma::DefaultAllocatorGuard dag(&da);

        static const struct {
            int         d_line;
            const char *d_spec;
            int         d_level;
            int         d_spl;
            const char *d_expected;
        } DATA[] = {
            { L_, "",   0,  4, "[\n]\n"                                    },
            { L_, "",   0, -1, "[ ]"                                       },
            { L_, "BA", 0, -1, "[ [ 2 20 ] [ 1 10 ] ]"                     },
            { L_, "BA", 1,  2,
                 "  [\n    [\n      2\n      20\n    ]\n"
                 "    [\n      1\n      10\n    ]\n  ]\n"                  },
            { L_, "A", -1,  2, "[\n    [\n      1\n      10\n    ]\n  ]\n" },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int LINE = DATA[ti].d_line;

            Obj mX(&oa);  const Obj& X = gg(&mX, DATA[ti].d_spec);

            bsl::ostringstream os(&oa);
            ASSERTV(LINE, &os == &X.print(os,
                                          DATA[ti].d_level,
                                          DATA[ti].d_spl));
            ASSERTV(LINE, os.str(), DATA[ti].d_expected == os.str());

            if (0 == DATA[ti].d_level && -1 == DATA[ti].d_spl) {
                bsl::ostringstream os2(&oa);
                ASSERTV(LINE, &os2 == &(os2 << X));
                ASSERTV(LINE, os2.str(), DATA[ti].d_expected == os2.str());
            }

            bsl::ostringstream bad(&oa);
            bad.setstate(bsl::ios::badbit);
            X.print(bad, DATA[ti].d_level, DATA[ti].d_spl);
            bad << X;
            ASSERTV(LINE, bad.str().empty());
        }
      } break;
      case 4: {
        // --------------------------------------------------------------------
        // BASIC ACCESSORS
        //
        // Concerns:
        // 1. `begin`, `end`, `cbegin`, `cend`, `rbegin`, `rend`, `crbegin`,
        //    and `crend` (and the non-`const` overloads) traverse the
        //    elements in iteration order, forwards or backwards, and the
        //    iterators of a non-`const` map give modifiable access to the
        //    mapped values.
        //
        // 2. `size`, `empty`, `bucket_count`, `get_allocator`,
        //    `hash_function`, `key_eq`, `max_load_factor`, and
        //    `orderingPolicy` report the state of the object.
        //
        // 3. The accessors are `const` and do not allocate.
        //
        // Plan:
        // 1. For a table of specs, compare the traversals with a model, and
        //    check each attribute through a `const` reference while
        //    monitoring the allocator.  (C-1..3)
        //
        // Testing:
        //   iterator begin();
        //   iterator end();
        //   reverse_iterator rbegin();
        //   reverse_iterator rend();
        //   const_iterator begin() const;
        //   size_t bucket_count() const;
        //   const_iterator cbegin() const;
        //   const_iterator cend() const;
        //   const_reverse_iterator crbegin() const;
        //   const_reverse_iterator crend() const;
        //   bool empty() const;
        //   const_iterator end() const;
        //   allocator_type get_allocator() const;
        //   HASH hash_function() const;
        //   EQUAL key_eq() const;
        //   float max_load_factor() const;
        //   OrderingPolicy orderingPolicy() const;
        //   const_reverse_iterator rbegin() const;
        //   const_reverse_iterator rend() const;
        //   size_t size() const;
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "BASIC ACCESSORS" << endl
                          << "===============" << endl;

        static const char *SPECS[] = { "", "A", "BA", "CAB", "ABCDEFGHIJ" };
        const int          NUM_SPECS = sizeof SPECS / sizeof *SPECS;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        for (int i = 0; i < NUM_SPECS; ++i) {
            for (int p = 0; p < k_NUM_POLICIES; ++p) {
                FunctorObj        mX(k_POLICIES[p],
                                     0,
                                     TestHash(i),
                                     TestEqual(p),
                                     &oa);
                const FunctorObj& X = mX;
                Model             model(g_scratch_p);
                ggModel(&model, SPECS[i]);
                for (bsl::size_t k = 0; k < model.size(); ++k) {
                    mX.insert(Value(model[k].first, model[k].second));
                }

                const bslma::TestAllocatorMonitor oam(&oa);

                ASSERTV(i, p, model.size() == X.size());
                ASSERTV(i, p, model.empty() == X.empty());
                ASSERTV(i, p, X.size() <= X.bucket_count());
                ASSERTV(i, p, model.empty() == (0 == X.bucket_count()));
                ASSERTV(i, p, &oa == X.get_allocator().mechanism());
                ASSERTV(i, p, i == X.hash_function().id());
                ASSERTV(i, p, p == X.key_eq().id());
                ASSERTV(i, p, 1.0f == X.max_load_factor());
                ASSERTV(i, p, k_POLICIES[p] == X.orderingPolicy());

                bsl::size_t k = 0;
                for (FunctorObj::const_iterator it = X.cbegin();
                     it != X.cend();
                     ++it, ++k) {
                    ASSERTV(i, p, k, model[k].first == it->first);
                }
                ASSERTV(i, p, model.size() == k);
                ASSERTV(i, p, X.begin() == X.cbegin());
                ASSERTV(i, p, X.end()   == X.cend());

                for (FunctorObj::const_reverse_iterator it = X.crbegin();
                     it != X.crend();
                     ++it) {
                    --k;
                    ASSERTV(i, p, k, model[k].first == it->first);
                }
                ASSERTV(i, p, 0 == k);
                ASSERTV(i, p, X.rbegin() == X.crbegin());
                ASSERTV(i, p, X.rend()   == X.crend());

                // The non-`const` overloads give modifiable access.

                for (FunctorObj::iterator it = mX.begin(); it != mX.end();
                                                                       ++it) {
                    it->second += 1000;
                    ++k;
                }
                ASSERTV(i, p, model.size() == k);
                for (FunctorObj::reverse_iterator it = mX.rbegin();
                     it != mX.rend();
                     ++it) {
                    --k;
                    ASSERTV(i, p, model[k].second + 1000 == it->second);
                }
                ASSERTV(i, p, oam.isTotalSame());
            }
        }
      } break;
      case 3: {
        // --------------------------------------------------------------------
        // GENERATOR FUNCTIONS
        //
        // Concerns:
        // 1. Valid specs produce the expected maps, in spec order.
        //
        // 2. Invalid specs (bad characters and duplicate keys) are reported
        //    at the first bad position.
        //
        // 3. `gg` returns a reference to its argument.
        //
        // Plan:
        // 1. Use a table of specs with the expected result and compare
        //    against `ggModel`, and against explicit values.  (C-1..3)
        //
        // Testing:
        //   int ggg(Obj *object, const char *spec, bool verbose = true);
        //   Obj& gg(Obj *object, const char *spec);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "GENERATOR FUNCTIONS" << endl
                          << "===================" << endl;

        static const struct {
            int         d_line;
            const char *d_spec;
            int         d_index;   // expected result of `ggg`
        } DATA[] = {
            { L_, "",       -1 },
            { L_, "A",      -1 },
            { L_, "z",      -1 },
            { L_, "Ab",     -1 },
            { L_, "CBA",    -1 },
            { L_, "AZaz",    2 },
            { L_, "A1",      1 },
            { L_, " ",       0 },
            { L_, "ABa",     2 },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int LINE = DATA[ti].d_line;
            Obj       mX(&oa);
            ASSERTV(LINE, DATA[ti].d_index == ggg(&mX, DATA[ti].d_spec,
                                                  veryVerbose));
            if (DATA[ti].d_index < 0) {
                Model model(g_scratch_p);
                ggModel(&model, DATA[ti].d_spec);
                ASSERTV(LINE, verify(mX, model));
                Obj mY(&oa);
                ASSERTV(LINE, &mY == &gg(&mY, DATA[ti].d_spec));
            }
        }

        Obj mX(&oa);  const Obj& X = gg(&mX, "Cb");
        ASSERT(2 == X.size());
        ASSERT(3 == X.front().first);
        ASSERT(30 == X.front().second);
        ASSERT(2 == X.back().first);
        ASSERT(21 == X.back().second);
      } break;
      case 2: {
        // --------------------------------------------------------------------
        // DEFAULT CTOR, PRIMARY MANIPULATORS, AND DTOR
        //
        // Concerns:
        // 1. A default-constructed map is empty, uses the insertion-order
        //    policy and the default allocator, and allocates nothing.
        //
        // 2. A map constructed with an allocator uses it for all its memory,
        //    including that of the elements.
        //
        // 3. `insert` adds a new element at the back, returns its position
        //    and `true`, and provides the strong guarantee; inserting an
        //    existing key returns `false` and allocates nothing.
        //
        // 4. `clear` removes every element, keeps the buckets, and leaves
        //    the map usable.
        //
        // 5. The destructor releases all memory.
        //
        // Plan:
        // 1. Default-construct maps, with and without an allocator, and
        //    check their state.  (C-1)
        //
        // 2. Using `TestDriver::testCase2` for several key and value types,
        //    insert elements under exception injection, check allocator
        //    use, clear, and destroy.  (C-2..5)
        //
        // Testing:
        //   LinkedHashMap();
        //   LinkedHashMap(const allocator_type& allocator);
        //   ~LinkedHashMap();
        //   pair<iterator, bool> insert(const value_type&);
        //   void clear();
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "DEFAULT CTOR, PRIMARY MANIPULATORS, AND DTOR"
                          << endl
                          << "============================================"
                          << endl;

        {
            bslma::TestAllocator         da("default", veryVeryVeryVerbose);
            bslma::DefaultAllocatorGuard dag(&da);

            Obj mX;  const Obj& X = mX;
            ASSERT(X.empty());
            ASSERT(0 == X.size());
            ASSERT(X.begin() == X.end());
            ASSERT(Ordering::e_INSERTION_ORDER == X.orderingPolicy());
            ASSERT(&da == X.get_allocator().mechanism());
            ASSERT(0 == da.numBlocksTotal());

            gg(&mX, "ABC");
            ASSERT(0 < da.numBlocksInUse());
        }

        TestDriver<int, int>::testCase2();
        TestDriver<int, bsltf::AllocTestType>::testCase2();
        TestDriver<bsl::string, bsl::string>::testCase2();
        TestDriver<bsl::string, bsltf::MovableAllocTestType>::testCase2();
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
        // 1. Create a map, insert, look up, reorder, erase, copy, and
        //    compare.  (C-1)
        //
        // Testing:
        //   BREATHING TEST
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "BREATHING TEST" << endl
                          << "==============" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        Obj mX(Ordering::e_ACCESS_ORDER, &oa);  const Obj& X = mX;

        for (int i = 0; i < 100; ++i) {
            ASSERT(mX.insert(Value(i, i * 2)).second);
        }
        ASSERT(100 == X.size());
        ASSERT(0   == X.front().first);
        ASSERT(99  == X.back().first);

        ASSERT(0 == mX.find(0)->second);
        ASSERT(1 == X.front().first);
        ASSERT(0 == X.back().first);

        ASSERT(X.end() != X.peek(1));
        ASSERT(1 == X.front().first);

        mX[1] = 7;
        ASSERT(2 == X.front().first);
        ASSERT(1 == X.back().first);
        ASSERT(7 == X.back().second);

        ASSERT(1 == mX.erase(50));
        ASSERT(X.end() == X.find(50));
        ASSERT(99 == X.size());

        Obj mY(X, &oa);  const Obj& Y = mY;
        ASSERT(X == Y);

        mY.moveToFront(mY.peek(1));
        ASSERT(X != Y);

        mX.pop_front();
        ASSERT(3 == X.front().first);

        mX.clear();
        ASSERT(X.empty());
      } break;
      case -1: {
        // --------------------------------------------------------------------
        // PERFORMANCE TEST
        //   Compare `bdlc::LinkedHashMap` with `bsl::unordered_map` and with
        //   the LRU structure of `bdlcc::Cache` (a `bsl::unordered_map` to
        //   positions in a `bsl::list`).
        //
        // Concerns:
        // 1. Report the time per insertion, lookup (with and without moving
        //    the element to the back), failed lookup, iteration step, and
        //    erasure, the time per operation of an LRU cache workload, and
        //    the memory per element, for `Uint64` and `bsl::string` keys
        //    and a range of sizes.
        //
        // 2. The LRU implementations have the same hits.
        //
        // Plan:
        // 1. Time each operation with `bsls::Stopwatch`, using a
        //    `bslma::NewDeleteAllocator`, and measure memory with a
        //    `bslma::TestAllocator`.  Build with optimization (for example
        //    with `bench.sh`); the timings of a debug build are meaningless.
        //    An optional second argument gives a single size.  (C-1,2)
        //
        // Testing:
        //   PERFORMANCE TEST
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "PERFORMANCE TEST" << endl
                          << "================" << endl;

        // The baseline builds temporaries with the default allocator.

        bslma::NewDeleteAllocator    nda;
        bslma::DefaultAllocatorGuard dag(&nda);

        const Uint64 SIZES[] = { 1000, 100000, 1000000 };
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
// ----------------------------- END-OF-FILE ----------------------------------
