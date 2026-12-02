// bdlc_linkedhashset.t.cpp                                           -*-C++-*-
#include <bdlc_linkedhashset.h>

#include <bslim_testutil.h>

#include <bslma_allocator.h>
#include <bslma_constructionutil.h>
#include <bslma_default.h>
#include <bslma_defaultallocatorguard.h>
#include <bslma_destructionutil.h>
#include <bslma_testallocator.h>
#include <bslma_testallocatormonitor.h>
#include <bslma_usesbslmaallocator.h>

#include <bslmf_isbitwisemoveable.h>
#include <bslmf_movableref.h>

#include <bsls_asserttest.h>
#include <bsls_nameof.h>
#include <bsls_objectbuffer.h>
#include <bsls_types.h>

#include <bsl_cstdio.h>
#include <bsl_cstdlib.h>
#include <bsl_functional.h>
#include <bsl_iostream.h>
#include <bsl_sstream.h>
#include <bsl_string.h>
#include <bsl_utility.h>
#include <bsl_vector.h>

using namespace BloombergLP;
using namespace bsl;

// ============================================================================
//                             TEST PLAN
// ----------------------------------------------------------------------------
//                              Overview
//                              --------
// The component under test is a value-semantic, allocator-aware hash set
// whose iteration order is a list maintained according to an ordering
// policy.  The set is a thin wrapper over `bdlc::LinkedHashTable`, which has
// its own thorough test driver, so the concerns here are that each method
// forwards correctly, that each method reorders an existing element exactly
// as documented (only an *access* under `e_ACCESS_ORDER`; a set has no
// writes), that all memory comes from the object allocator, and that the
// documented exception guarantees hold.  The order is checked against a
// reference model (a `bsl::vector` of keys) after every operation.
//
// Primary Manipulators:
//  - `insert(const KEY&)`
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
// [ 2] LinkedHashSet();
// [ 2] LinkedHashSet(const allocator_type& allocator);
// [11] LinkedHashSet(OrderingPolicy, const allocator_type& a = {});
// [11] LinkedHashSet(OrderingPolicy, size_t, a = {});
// [11] LinkedHashSet(OrderingPolicy, size_t, const HASH&, a = {});
// [11] LinkedHashSet(OrderingPolicy, size_t, HASH, EQUAL, a = {});
// [11] LinkedHashSet(INPUT_ITERATOR, INPUT_ITERATOR, a = {});
// [11] LinkedHashSet(INPUT_ITERATOR, INPUT_ITERATOR, OrderingPolicy, a);
// [11] LinkedHashSet(initializer_list<KEY>, a = {});
// [11] LinkedHashSet(initializer_list<KEY>, OrderingPolicy, a = {});
// [ 7] LinkedHashSet(const LinkedHashSet&, a = {});
// [10] LinkedHashSet(MovableRef<LinkedHashSet>);
// [10] LinkedHashSet(MovableRef<LinkedHashSet>, const allocator_type&);
// [ 2] ~LinkedHashSet();
//
// MANIPULATORS
// [ 9] LinkedHashSet& operator=(const LinkedHashSet&);
// [10] LinkedHashSet& operator=(MovableRef<LinkedHashSet>);
// [11] LinkedHashSet& operator=(initializer_list<KEY>);
// [ 2] void clear();
// [14] size_t erase(const KEY&);
// [14] const_iterator erase(const_iterator);
// [14] const_iterator erase(const_iterator, const_iterator);
// [12] const_iterator find(const KEY&);
// [ 2] pair<const_iterator, bool> insert(const KEY&);
// [13] pair<const_iterator, bool> insert(MovableRef<KEY>);
// [13] const_iterator insert(const_iterator, const KEY&);
// [13] const_iterator insert(const_iterator, MovableRef<KEY>);
// [13] void insert(INPUT_ITERATOR, INPUT_ITERATOR);
// [13] void insert(initializer_list<KEY>);
// [14] void moveToBack(const_iterator);
// [14] void moveToFront(const_iterator);
// [14] void pop_back();
// [14] void pop_front();
// [14] void rehash(size_t);
// [14] void reserve(size_t);
// [ 8] void swap(LinkedHashSet&);
//
// ACCESSORS
// [14] const KEY& back() const;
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
// [14] const KEY& front() const;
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
// [ 6] bool operator==(const LinkedHashSet&, const LinkedHashSet&);
// [ 6] bool operator!=(const LinkedHashSet&, const LinkedHashSet&);
// [ 5] ostream& operator<<(ostream&, const LinkedHashSet&);
//
// FREE FUNCTIONS
// [ 8] void swap(LinkedHashSet&, LinkedHashSet&);
// ----------------------------------------------------------------------------
// [ 1] BREATHING TEST
// [ 3] int ggg(Obj *object, const char *spec, bool verbose = true);
// [ 3] Obj& gg(Obj *object, const char *spec);
// [12] CONCERN: each method reorders as documented for each policy
// [14] CONCERN: iterators and references are stable
// [15] CONCERN: the type has the expected traits
// [15] CONCERN: precondition violations are detected
// [16] USAGE EXAMPLE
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
typedef bdlc::LinkedHashSet<int>          Obj;
typedef bsl::vector<int>                  Model;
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

typedef bdlc::LinkedHashSet<int, TestHash, TestEqual> FunctorObj;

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

/// This class verifies, on destruction, that a container has the value it
/// had on construction unless `release` is called.  It is used to check the
/// strong exception-safety guarantee.
template <class OBJECT>
class StrongGuard {

    // DATA
    const OBJECT *d_object_p;  // object under test, or 0 if released
    OBJECT        d_copy;      // value of the object on construction
    int           d_line;      // line of the test

  public:
    // CREATORS

    /// Create a guard for the specified `object`, used on the specified
    /// `line`.
    StrongGuard(const OBJECT *object, int line)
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

/// Return `true` if the iteration order of the specified `set` (traversed
/// forwards and backwards) equals the specified `model`, every key is found
/// by `peek`, and `front` and `back` agree; and `false` otherwise.
template <class SET>
bool verify(const SET& set, const Model& model)
{
    if (set.size() != model.size() || set.empty() != model.empty()) {
        return false;                                                 // RETURN
    }

    bsl::size_t                  i  = 0;
    typename SET::const_iterator it = set.begin();
    for (; it != set.end(); ++it, ++i) {
        if (keyId(*it) != model[i] || set.peek(*it) != it) {
            return false;                                             // RETURN
        }
    }
    if (i != model.size()) {
        return false;                                                 // RETURN
    }

    typename SET::const_reverse_iterator rit = set.rbegin();
    for (; rit != set.rend(); ++rit) {
        --i;
        if (keyId(*rit) != model[i]) {
            return false;                                             // RETURN
        }
    }
    if (0 != i) {
        return false;                                                 // RETURN
    }

    if (!model.empty()) {
        if (keyId(set.front()) != model.front()
         || keyId(set.back())  != model.back()) {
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
        if (model[i] == key) {
            return static_cast<int>(i);                               // RETURN
        }
    }
    return -1;
}

/// Move the entry at the specified `index` of the specified `model` to the
/// back.
void modelMoveToBack(Model *model, int index)
{
    int key = (*model)[index];
    model->erase(model->begin() + index);
    model->push_back(key);
}

/// Move the entry at the specified `index` of the specified `model` to the
/// front.
void modelMoveToFront(Model *model, int index)
{
    int key = (*model)[index];
    model->erase(model->begin() + index);
    model->insert(model->begin(), key);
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
// The generator language is a sequence of uppercase letters.  The letter
// `A`..`Z` inserts the key 1..26.  Elements are inserted (in spec order) with
// `insert(const KEY&)`.  A spec in which a key appears twice is invalid.
//
// Spec           Set, in iteration order
// -------------  ----------------------------------------------------------
// ""             empty
// "A"            1
// "CBA"          3 2 1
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
        if (c < 'A' || 'Z' < c) {
            if (verboseFlag) {
                cout << "Error, bad character ('" << c << "') in spec \""
                     << spec << "\" at position " << i << '.' << endl;
            }
            return i;                                                 // RETURN
        }
        if (!object->insert(c - 'A' + 1).second) {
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
        model->push_back(spec[i] - 'A' + 1);
    }
}

// ============================================================================
//                     TEST DRIVER TEMPLATE
// ----------------------------------------------------------------------------

                            // =================
                            // struct TestDriver
                            // =================

/// This `struct` provides a namespace for test cases that are run for a
/// number of (template parameter) `KEY` types.
template <class KEY>
struct TestDriver {

    // TYPES
    typedef bdlc::LinkedHashSet<KEY>       Set;
    typedef typename Set::const_iterator   Iter;

    // CLASS METHODS

    /// Load into the specified `set` the keys with ids from the specified
    /// `first` to `first + n - 1`, where `n` is the specified count, and
    /// append the same ids to the specified `model`, if not 0.
    static void fill(Set *set, Model *model, int first, int n);

    /// Test the default constructor, `insert`, `clear`, and the destructor.
    static void testCase2();

    /// Test the copy constructor.
    static void testCase7();

    /// Test copy assignment.
    static void testCase9();

    /// Test the move constructors and move assignment.
    static void testCase10();

    /// Test the remaining `insert` overloads.
    static void testCase13();
};

template <class KEY>
void TestDriver<KEY>::fill(Set *set, Model *model, int first, int n)
{
    for (int i = first; i < first + n; ++i) {
        Holder<KEY> hk;  KEY& key = hk.object();
        loadKey(&key, i);
        set->insert(key);
        if (model) {
            model->push_back(i);
        }
    }
}

template <class KEY>
void TestDriver<KEY>::testCase2()
{
    const char *NAME = bsls::NameOf<KEY>().name();
    if (veryVerbose) { P(NAME) }

    for (int n = 0; n < 20; n += 3) {
        bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator         da("default", veryVeryVeryVerbose);
        bslma::DefaultAllocatorGuard dag(&da);
        {
            Set mX(&oa);  const Set& X = mX;
            ASSERTV(NAME, n, &oa == X.get_allocator().mechanism());
            ASSERTV(NAME, n, 0 == oa.numBlocksTotal());

            Model model(g_scratch_p);
            for (int i = 0; i < n; ++i) {
                Holder<KEY> hk;  KEY& key = hk.object();
                loadKey(&key, i);

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    StrongGuard<Set>      guard(&X, L_);
                    bsl::pair<Iter, bool> rc = mX.insert(key);
                    guard.release();

                    ASSERTV(NAME, n, i, rc.second);
                    ASSERTV(NAME, n, i, keyId(*rc.first) == i);
                    ASSERTV(NAME, n, i, usesAllocator(*rc.first, &oa));
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
                model.push_back(i);

                // Inserting a duplicate key changes nothing and allocates
                // nothing.

                bslma::TestAllocatorMonitor oam(&oa);
                bsl::pair<Iter, bool>       rc = mX.insert(key);
                ASSERTV(NAME, n, i, !rc.second);
                ASSERTV(NAME, n, i, oam.isTotalSame());
                ASSERTV(NAME, n, i, verify(X, model));
            }

            const bsl::size_t B = X.bucket_count();
            mX.clear();
            ASSERTV(NAME, n, X.empty());
            ASSERTV(NAME, n, B == X.bucket_count());
            ASSERTV(NAME, n, X.begin() == X.end());
            ASSERTV(NAME, n, (n ? 1 : 0) == oa.numBlocksInUse());

            fill(&mX, 0, 0, n);
            ASSERTV(NAME, n, static_cast<bsl::size_t>(n) == X.size());
        }
        ASSERTV(NAME, n, 0 == oa.numBlocksInUse());
        ASSERTV(NAME, n, 0 == da.numBlocksTotal());
    }
}

template <class KEY>
void TestDriver<KEY>::testCase7()
{
    const char *NAME = bsls::NameOf<KEY>().name();
    if (veryVerbose) { P(NAME) }

    for (int n = 0; n < 12; n += 5) {
        for (int p = 0; p < k_NUM_POLICIES; ++p) {
            bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
            bslma::TestAllocator         za("other",   veryVeryVeryVerbose);
            bslma::TestAllocator         da("default", veryVeryVeryVerbose);
            bslma::DefaultAllocatorGuard dag(&da);

            Set   mX(k_POLICIES[p], &oa);  const Set& X = mX;
            Model model(g_scratch_p);
            fill(&mX, &model, 0, n);
            if (n) {
                mX.moveToFront(--mX.end());   // order differs from insertion
                modelMoveToFront(&model, n - 1);
            }

            const bslma::TestAllocatorMonitor oam(&oa);

            {
                // Copy with the default allocator.

                Set mY(X);  const Set& Y = mY;
                ASSERTV(NAME, n, p, X == Y);
                ASSERTV(NAME, n, p, verify(Y, model));
                ASSERTV(NAME, n, p, &da == Y.get_allocator().mechanism());
                ASSERTV(NAME, n, p, k_POLICIES[p] == Y.orderingPolicy());
            }

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(za) {
                Set mY(X, &za);  const Set& Y = mY;
                ASSERTV(NAME, n, p, X == Y);
                ASSERTV(NAME, n, p, verify(Y, model));
                ASSERTV(NAME, n, p, &za == Y.get_allocator().mechanism());
                ASSERTV(NAME, n, p, k_POLICIES[p] == Y.orderingPolicy());
                for (Iter it = Y.begin(); it != Y.end(); ++it) {
                    ASSERTV(NAME, n, usesAllocator(*it, &za));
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

template <class KEY>
void TestDriver<KEY>::testCase9()
{
    const char *NAME = bsls::NameOf<KEY>().name();
    if (veryVerbose) { P(NAME) }

    for (int n = 0; n < 12; n += 5) {
        for (int m = 0; m < 12; m += 5) {
            bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
            bslma::TestAllocator         za("other",   veryVeryVeryVerbose);
            bslma::TestAllocator         da("default", veryVeryVeryVerbose);
            bslma::DefaultAllocatorGuard dag(&da);

            Set   mX(Ordering::e_ACCESS_ORDER, &oa);  const Set& X = mX;
            Model model(g_scratch_p);
            fill(&mX, &model, 7, n);

            Set mY(Ordering::e_INSERTION_ORDER, &za);  const Set& Y = mY;
            fill(&mY, 0, 3, m);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(za) {
                StrongGuard<Set> guard(&Y, L_);
                Set             *mR = &(mY = X);
                guard.release();

                ASSERTV(NAME, n, m, mR == &mY);
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(NAME, n, m, X == Y);
            ASSERTV(NAME, n, m, verify(Y, model));
            ASSERTV(NAME, n, m, &za == Y.get_allocator().mechanism());
            ASSERTV(NAME, n, m, Ordering::e_ACCESS_ORDER ==
                                                         Y.orderingPolicy());
            for (Iter it = Y.begin(); it != Y.end(); ++it) {
                ASSERTV(NAME, n, m, usesAllocator(*it, &za));
            }

            // Self-assignment is a no-op.

            const bslma::TestAllocatorMonitor zam(&za);
            Set&                              mZ = mY;
            Set                              *mR = &(mY = mZ);
            ASSERTV(NAME, n, m, &mY == mR);
            ASSERTV(NAME, n, m, verify(Y, model));
            ASSERTV(NAME, n, m, zam.isTotalSame());
            ASSERTV(NAME, n, m, 0 == da.numBlocksTotal());
        }
    }
}

template <class KEY>
void TestDriver<KEY>::testCase10()
{
    const char *NAME = bsls::NameOf<KEY>().name();
    if (veryVerbose) { P(NAME) }

    for (int n = 0; n < 12; n += 5) {
        bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator         za("other",   veryVeryVeryVerbose);
        bslma::TestAllocator         da("default", veryVeryVeryVerbose);
        bslma::DefaultAllocatorGuard dag(&da);

        Model model(g_scratch_p);

        // Move construction steals the nodes and allocates nothing.
        {
            Set mX(Ordering::e_ACCESS_ORDER, &oa);
            fill(&mX, &model, 0, n);
            const KEY *FIRST = n ? &*mX.begin() : 0;

            const bslma::TestAllocatorMonitor oam(&oa);

            Set mY(bslmf::MovableRefUtil::move(mX));  const Set& Y = mY;
            ASSERTV(NAME, n, oam.isTotalSame());
            ASSERTV(NAME, n, verify(Y, model));
            ASSERTV(NAME, n, &oa == Y.get_allocator().mechanism());
            ASSERTV(NAME, n, Ordering::e_ACCESS_ORDER == Y.orderingPolicy());
            ASSERTV(NAME, n, mX.empty());
            ASSERTV(NAME, n, !n || FIRST == &*Y.begin());

            // The moved-from object is usable.

            fill(&mX, 0, 0, 3);
            ASSERTV(NAME, n, 3 == mX.size());
        }
        ASSERTV(NAME, n, 0 == oa.numBlocksInUse());

        // Extended move construction with the same allocator.
        {
            Set mX(&oa);
            model.clear();
            fill(&mX, &model, 0, n);

            const bslma::TestAllocatorMonitor oam(&oa);

            Set mY(bslmf::MovableRefUtil::move(mX), &oa);
            ASSERTV(NAME, n, oam.isTotalSame());
            ASSERTV(NAME, n, verify(mY, model));
            ASSERTV(NAME, n, mX.empty());
        }

        // Extended move construction with a different allocator copies.

        BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(za) {
            Set mX(Ordering::e_ACCESS_ORDER, &oa);
            model.clear();
            fill(&mX, &model, 0, n);

            Set        mY(bslmf::MovableRefUtil::move(mX), &za);
            const Set& Y = mY;
            ASSERTV(NAME, n, verify(Y, model));
            ASSERTV(NAME, n, &za == Y.get_allocator().mechanism());
            ASSERTV(NAME, n, Ordering::e_ACCESS_ORDER == Y.orderingPolicy());
            ASSERTV(NAME, n, static_cast<bsl::size_t>(n) == mX.size());
            for (Iter it = Y.begin(); it != Y.end(); ++it) {
                ASSERTV(NAME, n, usesAllocator(*it, &za));
            }
        } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
        ASSERTV(NAME, n, 0 == za.numBlocksInUse());

        // Move assignment with the same allocator.
        {
            Set mX(&oa);
            model.clear();
            fill(&mX, &model, 0, n);
            Set mY(&oa);  const Set& Y = mY;
            fill(&mY, 0, 50, 4);

            Set *mR = &(mY = bslmf::MovableRefUtil::move(mX));
            ASSERTV(NAME, n, mR == &mY);
            ASSERTV(NAME, n, verify(Y, model));

            // Self-move-assignment is a no-op.

            Set& mZ = mY;
            mY = bslmf::MovableRefUtil::move(mZ);
            ASSERTV(NAME, n, verify(Y, model));
        }
        ASSERTV(NAME, n, 0 == oa.numBlocksInUse());

        // Move assignment with a different allocator.
        {
            Set mX(&oa);
            model.clear();
            fill(&mX, &model, 0, n);
            Set mY(&za);  const Set& Y = mY;
            fill(&mY, 0, 50, 4);

            mY = bslmf::MovableRefUtil::move(mX);
            ASSERTV(NAME, n, verify(Y, model));
            ASSERTV(NAME, n, &za == Y.get_allocator().mechanism());
            for (Iter it = Y.begin(); it != Y.end(); ++it) {
                ASSERTV(NAME, n, usesAllocator(*it, &za));
            }
        }
        ASSERTV(NAME, n, 0 == oa.numBlocksInUse());
        ASSERTV(NAME, n, 0 == za.numBlocksInUse());
        ASSERTV(NAME, n, 0 == da.numBlocksTotal());
    }
}

template <class KEY>
void TestDriver<KEY>::testCase13()
{
    const char *NAME = bsls::NameOf<KEY>().name();
    if (veryVerbose) { P(NAME) }

    bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);

    {
        Set   mX(Ordering::e_ACCESS_ORDER, &oa);  const Set& X = mX;
        Model model(g_scratch_p);

        for (int i = 0; i < 12; ++i) {
            Holder<KEY> hk;  KEY& key = hk.object();
            loadKey(&key, i);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                StrongGuard<Set> guard(&X, L_);
                Holder<KEY>      hc(key);  KEY& keyCopy = hc.object();
                Iter             it;
                switch (i % 3) {
                  case 0: {
                    it = mX.insert(bslmf::MovableRefUtil::move(keyCopy)).first;
                  } break;
                  case 1: {
                    it = mX.insert(X.begin(), keyCopy);
                  } break;
                  default: {
                    it = mX.insert(X.end(),
                                   bslmf::MovableRefUtil::move(keyCopy));
                  } break;
                }
                guard.release();

                ASSERTV(NAME, i, i == keyId(*it));
                ASSERTV(NAME, i, usesAllocator(*it, &oa));
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            model.push_back(i);
            ASSERTV(NAME, i, verify(X, model));
        }

        // Inserting an existing key (by any overload) is an access: under
        // `e_ACCESS_ORDER`, the element moves to the back.

        for (int i = 0; i < 4; ++i) {
            Holder<KEY> hk;  KEY& key = hk.object();
            loadKey(&key, i);

            const bslma::TestAllocatorMonitor oam(&oa);
            Iter                              it;
            switch (i) {
              case 0: {
                bsl::pair<Iter, bool> rc = mX.insert(key);
                ASSERTV(NAME, !rc.second);
                it = rc.first;
              } break;
              case 1: {
                bsl::pair<Iter, bool> rc = mX.insert(
                                         bslmf::MovableRefUtil::move(key));
                ASSERTV(NAME, !rc.second);
                it = rc.first;
              } break;
              case 2: {
                it = mX.insert(X.end(), key);
              } break;
              default: {
                it = mX.insert(X.begin(), bslmf::MovableRefUtil::move(key));
              } break;
            }
            ASSERTV(NAME, i, oam.isTotalSame());
            ASSERTV(NAME, i, i == keyId(*it));
            modelMoveToBack(&model, modelFind(model, i));
            ASSERTV(NAME, i, verify(X, model));
        }

        // Range insertion.

        Set mY(&oa);  const Set& Y = mY;
        fill(&mY, 0, 0, 16);   // keys 12..15 are new, the rest exist
        mX.insert(Y.begin(), Y.end());
        for (int i = 0; i < 12; ++i) {
            // Each existing key was accessed, in order.

            modelMoveToBack(&model, modelFind(model, i));
        }
        for (int i = 12; i < 16; ++i) {
            model.push_back(i);
        }
        ASSERTV(NAME, verify(X, model));
        for (Iter it = X.begin(); it != X.end(); ++it) {
            ASSERTV(NAME, usesAllocator(*it, &oa));
        }
    }
    ASSERTV(NAME, 0 == oa.numBlocksInUse());
    ASSERTV(NAME, 0 == da.numBlocksTotal());
}

// ============================================================================
//                            USAGE EXAMPLE
// ----------------------------------------------------------------------------

///Example 1: Remembering Recently Seen Request Identifiers
/// - - - - - - - - - - - - - - - - - - - - - - - - - - - -
// Suppose a server must drop duplicate requests, but has room to remember
// only the identifiers of the 3 most recently seen requests.  A
// `bdlc::LinkedHashSet` using the access-order policy keeps the least
// recently seen identifier at the front, so that it can be evicted.
//
// First, we define a function that returns `true` if a request identifier has
// been seen recently, and records it in either case:
// ```
typedef bdlc::LinkedHashSet<int> RecentIds;

/// Return `true` if the specified `id` is in the specified `recent` set,
/// and `false` otherwise.  Make `id` the most recently seen identifier,
/// and keep at most the specified `capacity` identifiers.
bool isDuplicate(RecentIds *recent, int id, bsl::size_t capacity)
{
    // `insert` of a present key is an access, so it moves `id` to the back
    // under the access-order policy.

    bool isNew = recent->insert(id).second;

    if (recent->size() > capacity) {
        recent->pop_front();
    }
    return !isNew;
}
// ```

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
        // 1. The usage example provided in the component header file
        //    compiles, links, and runs as shown.
        //
        // Plan:
        // 1. Incorporate the usage example from the header file into the
        //    test driver, remove leading comment characters, and replace
        //    `assert` with `ASSERT`.  (C-1)
        //
        // Testing:
        //   USAGE EXAMPLE
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "USAGE EXAMPLE" << endl
                          << "=============" << endl;

// Then, we create the set:
// ```
        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        RecentIds recent(bdlc::LinkedHashTableOrdering::e_ACCESS_ORDER, &oa);
// ```
// Next, we process a sequence of requests:
// ```
        ASSERT(false == isDuplicate(&recent, 101, 3));
        ASSERT(false == isDuplicate(&recent, 102, 3));
        ASSERT(true  == isDuplicate(&recent, 101, 3));   // 101 is now newest
        ASSERT(false == isDuplicate(&recent, 103, 3));
        ASSERT(false == isDuplicate(&recent, 104, 3));   // evicts 102
// ```
// Then, we see that the oldest remembered identifier is 101, because 102 was
// evicted:
// ```
        ASSERT(3   == recent.size());
        ASSERT(101 == recent.front());
        ASSERT(104 == recent.back());
        ASSERT(!recent.contains(102));
// ```
// Finally, we note that `contains` (like `peek`) never reorders the set, so
// checking for 101 does not save it from eviction:
// ```
        ASSERT(recent.contains(101));
        ASSERT(false == isDuplicate(&recent, 105, 3));   // evicts 101
        ASSERT(!recent.contains(101));
// ```
      } break;
      case 15: {
        // --------------------------------------------------------------------
        // TRAITS AND PRECONDITIONS
        //
        // Concerns:
        // 1. The set declares `bslma::UsesBslmaAllocator` and
        //    `bslalg::HasStlIterators`, and is not bitwise moveable (the
        //    list is anchored in the object).
        //
        // 2. The documented preconditions of `front`, `back`, `pop_front`,
        //    `pop_back`, `erase(position)`, `moveToBack`, `moveToFront`, and
        //    member `swap` are checked in safe mode.
        //
        // Plan:
        // 1. Check the traits.  (C-1)
        //
        // 2. Use `ASSERT_SAFE_FAIL` and `ASSERT_SAFE_PASS` on empty and
        //    non-empty sets.  (C-2)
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
        ASSERT((bsl::is_same<Obj::iterator, Obj::const_iterator>::value));

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other",  veryVeryVeryVerbose);

        bsls::AssertTestHandlerGuard hG;

        Obj mX(&oa);  const Obj& X = mX;

        ASSERT_SAFE_FAIL(X.front());
        ASSERT_SAFE_FAIL(X.back());
        ASSERT_SAFE_FAIL(mX.pop_front());
        ASSERT_SAFE_FAIL(mX.pop_back());
        ASSERT_SAFE_FAIL(mX.erase(X.end()));
        ASSERT_SAFE_FAIL(mX.moveToBack(X.end()));
        ASSERT_SAFE_FAIL(mX.moveToFront(X.end()));

        gg(&mX, "ABC");

        ASSERT_SAFE_PASS(X.front());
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
        //    to which `front` and `back` refer.
        //
        // 3. `moveToBack` and `moveToFront` reorder an element regardless of
        //    the policy.
        //
        // 4. `rehash` and `reserve` never decrease below the size, keep the
        //    order, and `load_factor` is `size() / bucket_count()`.
        //
        // 5. Erasure releases memory, and no iterator, pointer, or reference
        //    to an element other than an erased one is invalidated.
        //
        // Plan:
        // 1. For each policy, apply each operation to a set and to a model
        //    and compare, keeping a pointer to every element and checking
        //    that it is unchanged.  (C-1..5)
        //
        // Testing:
        //   size_t erase(const KEY&);
        //   const_iterator erase(const_iterator);
        //   const_iterator erase(const_iterator, const_iterator);
        //   const KEY& front() const;
        //   const KEY& back() const;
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

            bsl::vector<const int *> addresses(11, 0, g_scratch_p);
            for (Obj::const_iterator it = X.begin(); it != X.end(); ++it) {
                addresses[*it] = &*it;
            }
            ASSERTV(p, &X.front() == addresses[1]);
            ASSERTV(p, &X.back()  == addresses[10]);

            mX.moveToBack(X.peek(3));
            modelMoveToBack(&model, modelFind(model, 3));
            ASSERTV(p, verify(X, model));

            mX.moveToFront(X.peek(7));
            modelMoveToFront(&model, modelFind(model, 7));
            ASSERTV(p, verify(X, model));

            mX.moveToFront(X.begin());   // no-op moves
            mX.moveToBack(--X.end());
            ASSERTV(p, verify(X, model));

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

            const bsls::Types::Int64 BLOCKS = oa.numBlocksInUse();
            ASSERTV(p, 1 == mX.erase(5));
            ASSERTV(p, 0 == mX.erase(5));
            ASSERTV(p, 0 == mX.erase(99));
            model.erase(model.begin() + modelFind(model, 5));
            addresses[5] = 0;
            ASSERTV(p, verify(X, model));
            ASSERTV(p, BLOCKS - 1 == oa.numBlocksInUse());

            {
                Obj::const_iterator pos  = X.peek(2);
                Obj::const_iterator next = pos;
                ++next;
                ASSERTV(p, next == mX.erase(pos));
                model.erase(model.begin() + modelFind(model, 2));
                addresses[2] = 0;
                ASSERTV(p, verify(X, model));
            }

            addresses[X.front()] = 0;
            mX.pop_front();
            model.erase(model.begin());
            ASSERTV(p, verify(X, model));

            addresses[X.back()] = 0;
            mX.pop_back();
            model.pop_back();
            ASSERTV(p, verify(X, model));

            for (Obj::const_iterator it = X.begin(); it != X.end(); ++it) {
                ASSERTV(p, *it, addresses[*it] == &*it);
            }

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
        // 2. Inserting an existing key does not allocate; it is an access
        //    (the element moves to the back only under `e_ACCESS_ORDER`).
        //    The hint is ignored.
        //
        // 3. Range and initializer-list insertion insert in order, as
        //    individual `insert` calls would.
        //
        // 4. Inserting a single element provides the strong guarantee.
        //
        // Plan:
        // 1. Using `TestDriver::testCase13` for `int` and `bsl::string`,
        //    insert with each overload under exception injection, and check
        //    the order against a model.  (C-1..4)
        //
        // 2. Check each overload of `insert` for an existing key, for each
        //    policy, against a model.  (C-2)
        //
        // 3. Insert from an initializer list.  (C-3)
        //
        // Testing:
        //   pair<const_iterator, bool> insert(MovableRef<KEY>);
        //   const_iterator insert(const_iterator, const KEY&);
        //   const_iterator insert(const_iterator, MovableRef<KEY>);
        //   void insert(INPUT_ITERATOR, INPUT_ITERATOR);
        //   void insert(initializer_list<KEY>);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "INSERT OVERLOADS" << endl
                          << "================" << endl;

        TestDriver<int>::testCase13();
        TestDriver<bsl::string>::testCase13();

        if (verbose) cout << "Existing keys, for each policy." << endl;

        for (int p = 0; p < k_NUM_POLICIES; ++p) {
            bslma::TestAllocator oa("object", veryVeryVeryVerbose);
            Obj                  mX(k_POLICIES[p], &oa);  const Obj& X = mX;
            Model                model(g_scratch_p);
            gg(&mX, "ABCDE");
            ggModel(&model, "ABCDE");

            const bslma::TestAllocatorMonitor oam(&oa);
            for (int k = 1; k <= 4; ++k) {
                int v = k;
                switch (k) {
                  case 1: mX.insert(v);                              break;
                  case 2: mX.insert(bslmf::MovableRefUtil::move(v)); break;
                  case 3: mX.insert(X.begin(), v);                   break;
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
            mX.insert({ 3, 1, 4 });
            ggModel(&model, "ABCD");
            ASSERT(verify(X, model));
        }
#endif
      } break;
      case 12: {
        // --------------------------------------------------------------------
        // ORDERING POLICIES AND LOOKUP
        //
        // Concerns:
        // 1. Under `e_ACCESS_ORDER`, `insert` of an existing key and the
        //    non-`const` `find` move the element to the back; under the
        //    other policies (including `e_WRITE_ORDER`, as a set has no
        //    writes) they do not.  `peek`, `contains`, `count`,
        //    `equal_range`, and the `const` `find` never reorder.  A new
        //    element is always placed at the back.
        //
        // 2. The lookup methods report presence correctly.
        //
        // Plan:
        // 1. For each policy, apply 3000 pseudo-random operations, drawn
        //    from every method under test, on 16 keys to a set and to a
        //    model that implements the documented rules, and compare after
        //    each operation.  (C-1,2)
        //
        // Testing:
        //   const_iterator find(const KEY&);
        //   bool contains(const KEY&) const;
        //   size_t count(const KEY&) const;
        //   pair<const_iter, const_iter> equal_range(const KEY&) const;
        //   const_iterator find(const KEY&) const;
        //   const_iterator peek(const KEY&) const;
        //   CONCERN: each method reorders as documented for each policy
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "ORDERING POLICIES AND LOOKUP" << endl
                          << "============================" << endl;

        for (int p = 0; p < k_NUM_POLICIES; ++p) {
            const Ordering::Enum POLICY   = k_POLICIES[p];
            const bool           ACCESSES = Ordering::e_ACCESS_ORDER
                                                                    == POLICY;

            bslma::TestAllocator oa("object", veryVeryVeryVerbose);
            Obj                  mX(POLICY, &oa);  const Obj& X = mX;
            Model                model(g_scratch_p);

            Uint64 state = 54321 + p;
            for (int op = 0; op < 3000; ++op) {
                const int  key   = static_cast<int>(nextRandom64(&state) % 16);
                const int  kind  = static_cast<int>(nextRandom64(&state) % 12);
                const int  index = modelFind(model, key);
                const bool found = index >= 0;
                bool       accessed = false;

                if (veryVeryVerbose) { P_(op) P_(kind) P(key) }

                switch (kind) {
                  case 0: {
                    bsl::pair<Obj::const_iterator, bool> rc = mX.insert(key);
                    ASSERTV(p, op, rc.second == !found);
                    ASSERTV(p, op, key == *rc.first);
                    if (!found) {
                        model.push_back(key);
                    }
                    accessed = true;
                  } break;
                  case 1: {
                    Obj::const_iterator it = mX.find(key);
                    ASSERTV(p, op, found == (X.end() != it));
                    accessed = true;
                  } break;
                  case 2: {
                    ASSERTV(p, op, found == (X.end() != X.peek(key)));
                    ASSERTV(p, op, found == (X.end() != X.find(key)));
                    ASSERTV(p, op, found == X.contains(key));
                    ASSERTV(p, op, (found ? 1u : 0u) == X.count(key));
                    bsl::pair<Obj::const_iterator, Obj::const_iterator> range =
                                                         X.equal_range(key);
                    ASSERTV(p, op, found == (range.first != range.second));
                    if (found) {
                        ASSERTV(p, op, key == *range.first);
                        ++range.first;
                        ASSERTV(p, op, range.first == range.second);
                    }
                    else {
                        ASSERTV(p, op, X.end() == range.first);
                    }
                  } break;
                  case 3: {
                    ASSERTV(p, op, (found ? 1u : 0u) == mX.erase(key));
                    if (found) {
                        model.erase(model.begin() + index);
                    }
                  } break;
                  case 4: {
                    if (found) {
                        mX.moveToBack(X.peek(key));
                        modelMoveToBack(&model, index);
                    }
                  } break;
                  case 5: {
                    if (found) {
                        mX.moveToFront(X.peek(key));
                        modelMoveToFront(&model, index);
                    }
                  } break;
                  case 6: {
                    if (!X.empty()) {
                        mX.pop_front();
                        model.erase(model.begin());
                    }
                  } break;
                  case 7: {
                    if (!X.empty()) {
                        mX.pop_back();
                        model.pop_back();
                    }
                  } break;
                  case 8: {
                    Obj::const_iterator it = mX.insert(X.begin(), key);
                    ASSERTV(p, op, key == *it);
                    if (!found) {
                        model.push_back(key);
                    }
                    accessed = true;
                  } break;
                  case 9: {
                    int k = key;
                    mX.insert(bslmf::MovableRefUtil::move(k));
                    if (!found) {
                        model.push_back(key);
                    }
                    accessed = true;
                  } break;
                  case 10: {
                    mX.rehash(static_cast<bsl::size_t>(op % 64));
                  } break;
                  default: {
                    if (found) {
                        mX.erase(X.peek(key));
                        model.erase(model.begin() + index);
                    }
                  } break;
                }

                if (found && accessed && ACCESSES) {
                    modelMoveToBack(&model, modelFind(model, key));
                }
                ASSERTV(p, op, kind, verify(X, model));
            }
        }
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
        //    ignoring later duplicates.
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
        //   LinkedHashSet(OrderingPolicy, const allocator_type& a = {});
        //   LinkedHashSet(OrderingPolicy, size_t, a = {});
        //   LinkedHashSet(OrderingPolicy, size_t, const HASH&, a = {});
        //   LinkedHashSet(OrderingPolicy, size_t, HASH, EQUAL, a = {});
        //   LinkedHashSet(INPUT_ITERATOR, INPUT_ITERATOR, a = {});
        //   LinkedHashSet(INPUT_ITERATOR, INPUT_ITERATOR, OrderingPolicy, a);
        //   LinkedHashSet(initializer_list<KEY>, a = {});
        //   LinkedHashSet(initializer_list<KEY>, OrderingPolicy, a = {});
        //   LinkedHashSet& operator=(initializer_list<KEY>);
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
                mY.insert(1);
                ASSERTV(p, 1 == mY.count(1));
            }
            ASSERTV(p, 0 == oa.numBlocksInUse());
        }
        ASSERT(0 == da.numBlocksInUse());

        if (verbose) cout << "Range constructors." << endl;
        {
            bsl::vector<int> values(g_scratch_p);
            values.push_back(3);
            values.push_back(1);
            values.push_back(3);   // duplicate: an access
            values.push_back(2);

            Model model(g_scratch_p);
            model.push_back(3);
            model.push_back(1);
            model.push_back(2);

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

                Model m2(g_scratch_p);
                m2.push_back(1);
                m2.push_back(3);
                m2.push_back(2);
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
            model.push_back(3);
            model.push_back(1);

            Obj mX({ 3, 1, 3 }, &oa);
            ASSERT(verify(mX, model));
            ASSERT(&oa == mX.get_allocator().mechanism());

            Obj mY({ 3, 1 }, Ordering::e_ACCESS_ORDER, &oa);
            ASSERT(verify(mY, model));
            ASSERT(Ordering::e_ACCESS_ORDER == mY.orderingPolicy());

            Obj mZ({ 3, 1 });
            ASSERT(&da == mZ.get_allocator().mechanism());
            Obj mW({ 3, 1 }, Ordering::e_WRITE_ORDER);
            ASSERT(Ordering::e_WRITE_ORDER == mW.orderingPolicy());

            Obj *mR = &(mY = { 5, 6 });
            ASSERT(mR == &mY);
            Model m2(g_scratch_p);
            m2.push_back(5);
            m2.push_back(6);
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
        // 1. Using `TestDriver::testCase10` for `int` and `bsl::string`,
        //    move sets of several sizes and check the results, the
        //    allocators, and allocator usage.  (C-1..3)
        //
        // Testing:
        //   LinkedHashSet(MovableRef<LinkedHashSet>);
        //   LinkedHashSet(MovableRef<LinkedHashSet>, const allocator_type&);
        //   LinkedHashSet& operator=(MovableRef<LinkedHashSet>);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "MOVE CONSTRUCTORS AND MOVE ASSIGNMENT" << endl
                          << "=====================================" << endl;

        TestDriver<int>::testCase10();
        TestDriver<bsl::string>::testCase10();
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
        // 1. Using `TestDriver::testCase9` for `int` and `bsl::string`,
        //    assign sets of all combinations of sizes under exception
        //    injection, with a guard that checks the target is unchanged on
        //    an exception.  (C-1..4)
        //
        // Testing:
        //   LinkedHashSet& operator=(const LinkedHashSet&);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "COPY-ASSIGNMENT OPERATOR" << endl
                          << "========================" << endl;

        TestDriver<int>::testCase9();
        TestDriver<bsl::string>::testCase9();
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
        // 1. Swap sets for all pairs of a set of specs, with the same and
        //    with different allocators, and compare with models.  (C-1..4)
        //
        // Testing:
        //   void swap(LinkedHashSet&);
        //   void swap(LinkedHashSet&, LinkedHashSet&);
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
                    mX.insert(mi.begin(), mi.end());
                    mY.insert(mj.begin(), mj.end());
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
        // 1. Using `TestDriver::testCase7` for `int` and `bsl::string`, copy
        //    sets of several sizes and policies, with and without an
        //    allocator, under exception injection.  (C-1..3)
        //
        // Testing:
        //   LinkedHashSet(const LinkedHashSet&, a = {});
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "COPY CONSTRUCTOR" << endl
                          << "================" << endl;

        TestDriver<int>::testCase7();
        TestDriver<bsl::string>::testCase7();
      } break;
      case 6: {
        // --------------------------------------------------------------------
        // EQUALITY-COMPARISON OPERATORS
        //
        // Concerns:
        // 1. Two sets are equal if and only if they have the same size and
        //    equal keys at each position of their iteration orders.
        //
        // 2. The policy, the allocator, and the number of buckets are not
        //    salient.
        //
        // 3. `operator==` and `operator!=` are symmetric and are inverses.
        //
        // 4. Comparison does not allocate.
        //
        // Plan:
        // 1. Compare sets for all pairs of a table of specs, built with
        //    different policies, allocators, and capacities.  (C-1..4)
        //
        // Testing:
        //   bool operator==(const LinkedHashSet&, const LinkedHashSet&);
        //   bool operator!=(const LinkedHashSet&, const LinkedHashSet&);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "EQUALITY-COMPARISON OPERATORS" << endl
                          << "=============================" << endl;

        static const char *SPECS[] = {
            "", "A", "B", "AB", "BA", "ABC", "ACB", "CBA", "ABCD",
            "ABCDEFGHIJ", "ABCDEFGHIK", "JIHGFEDCBA"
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
        //   ostream& operator<<(ostream&, const LinkedHashSet&);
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
            { L_, "",    0,  4, "[\n]\n"                        },
            { L_, "",    0, -1, "[ ]"                           },
            { L_, "CA",  0, -1, "[ 3 1 ]"                       },
            { L_, "CA",  1,  2, "  [\n    3\n    1\n  ]\n"      },
            { L_, "A",  -1,  2, "[\n    1\n  ]\n"               },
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
        //    and `crend` traverse the elements in iteration order, forwards
        //    or backwards.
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
                mX.insert(model.begin(), model.end());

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
                    ASSERTV(i, p, k, model[k] == *it);
                }
                ASSERTV(i, p, model.size() == k);
                ASSERTV(i, p, X.begin() == X.cbegin());
                ASSERTV(i, p, X.end()   == X.cend());

                for (FunctorObj::const_reverse_iterator it = X.crbegin();
                     it != X.crend();
                     ++it) {
                    --k;
                    ASSERTV(i, p, k, model[k] == *it);
                }
                ASSERTV(i, p, 0 == k);
                ASSERTV(i, p, X.rbegin() == X.crbegin());
                ASSERTV(i, p, X.rend()   == X.crend());
                ASSERTV(i, p, oam.isTotalSame());
            }
        }
      } break;
      case 3: {
        // --------------------------------------------------------------------
        // GENERATOR FUNCTIONS
        //
        // Concerns:
        // 1. Valid specs produce the expected sets, in spec order.
        //
        // 2. Invalid specs (bad characters and duplicate keys) are reported
        //    at the first bad position.
        //
        // 3. `gg` returns a reference to its argument.
        //
        // Plan:
        // 1. Use a table of specs with the expected result and compare
        //    against `ggModel`.  (C-1..3)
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
            { L_, "Z",      -1 },
            { L_, "CBA",    -1 },
            { L_, "AZA",     2 },
            { L_, "Aa",      1 },
            { L_, " ",       0 },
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

        Obj mX(&oa);  const Obj& X = gg(&mX, "CB");
        ASSERT(2 == X.size());
        ASSERT(3 == X.front());
        ASSERT(2 == X.back());
      } break;
      case 2: {
        // --------------------------------------------------------------------
        // DEFAULT CTOR, PRIMARY MANIPULATORS, AND DTOR
        //
        // Concerns:
        // 1. A default-constructed set is empty, uses the insertion-order
        //    policy and the default allocator, and allocates nothing.
        //
        // 2. A set constructed with an allocator uses it for all its memory,
        //    including that of the elements.
        //
        // 3. `insert` adds a new element at the back, returns its position
        //    and `true`, and provides the strong guarantee; inserting an
        //    existing key returns `false` and allocates nothing.
        //
        // 4. `clear` removes every element, keeps the buckets, and leaves
        //    the set usable.
        //
        // 5. The destructor releases all memory.
        //
        // Plan:
        // 1. Default-construct sets, with and without an allocator, and
        //    check their state.  (C-1)
        //
        // 2. Using `TestDriver::testCase2` for `int` and `bsl::string`,
        //    insert elements under exception injection, check allocator
        //    use, clear, and destroy.  (C-2..5)
        //
        // Testing:
        //   LinkedHashSet();
        //   LinkedHashSet(const allocator_type& allocator);
        //   ~LinkedHashSet();
        //   pair<const_iterator, bool> insert(const KEY&);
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

        TestDriver<int>::testCase2();
        TestDriver<bsl::string>::testCase2();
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
        // 1. Create a set, insert, look up, reorder, erase, copy, and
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
            ASSERT(mX.insert(i).second);
        }
        ASSERT(100 == X.size());
        ASSERT(0   == X.front());
        ASSERT(99  == X.back());

        mX.find(0);
        ASSERT(1 == X.front());
        ASSERT(0 == X.back());

        ASSERT(X.end() != X.peek(1));
        ASSERT(1 == X.front());

        ASSERT(1 == mX.erase(50));
        ASSERT(X.end() == X.find(50));

        Obj mY(X, &oa);  const Obj& Y = mY;
        ASSERT(X == Y);

        mY.moveToFront(Y.peek(2));
        ASSERT(X != Y);

        mX.pop_front();
        ASSERT(2 == X.front());

        mX.clear();
        ASSERT(X.empty());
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
