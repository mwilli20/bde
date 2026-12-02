// bdlc_linkedhashtable.t.cpp                                         -*-C++-*-
#include <bdlc_linkedhashtable.h>

#include <bslim_testutil.h>

#include <bslma_allocator.h>
#include <bslma_default.h>
#include <bslma_defaultallocatorguard.h>
#include <bslma_destructorguard.h>
#include <bslma_testallocator.h>
#include <bslma_testallocatormonitor.h>
#include <bslma_usesbslmaallocator.h>

#include <bslmf_isbitwisemoveable.h>
#include <bslmf_movableref.h>

#include <bsls_asserttest.h>
#include <bsls_nameof.h>
#include <bsls_objectbuffer.h>
#include <bsls_types.h>

#include <bsltf_alloctesttype.h>
#include <bsltf_movablealloctesttype.h>
#include <bsltf_simpletesttype.h>
#include <bsltf_templatetestfacility.h>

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
// The component under test is the implementation of `bdlc::LinkedHashMap` and
// `bdlc::LinkedHashSet`: a separately chained hash table whose entries are
// also linked in a circular list (anchored at a sentinel member) that defines
// the iteration order.  The concerns are that the hash index and the list
// stay consistent through every manipulator, that the ordering policies are
// applied exactly by `recordAccess` and `recordWrite`, that all memory comes
// from the object allocator, and that the documented exception guarantees
// hold.  The order is checked against a simple reference model (a
// `bsl::vector` of keys) after every operation.
//
// Primary Manipulators:
//  - `insert(const ENTRY&)`
//  - `clear`
//
// Basic Accessors:
//  - `begin`, `end` (and iterator traversal)
//  - `size`
//  - `bucket_count`
//  - `orderingPolicy`
//  - `get_allocator`
//
// Global Concerns:
//  - No memory is ever allocated from the global or default allocator.
//  - Injected exceptions are safely propagated during memory allocation.
//  - Precondition violations are detected in appropriate build modes.
// ----------------------------------------------------------------------------
// LinkedHashTableOrdering
// [ 3] static ostream& print(ostream&, Enum, int level = 0, int sPL = 4);
// [ 3] static const char *toAscii(Enum value);
// [ 3] ostream& operator<<(ostream&, LinkedHashTableOrdering::Enum);
//
// LinkedHashTable
// CREATORS
// [ 2] LinkedHashTable();
// [ 2] LinkedHashTable(const allocator_type& allocator);
// [ 2] LinkedHashTable(Enum, size_t, const HASH&, const EQUAL&, a = {});
// [ 6] LinkedHashTable(const LinkedHashTable&, a = {});
// [ 9] LinkedHashTable(MovableRef<LinkedHashTable>);
// [ 9] LinkedHashTable(MovableRef<LinkedHashTable>, const alloc_type&);
// [ 2] ~LinkedHashTable();
//
// MANIPULATORS
// [ 8] LinkedHashTable& operator=(const LinkedHashTable&);
// [10] LinkedHashTable& operator=(MovableRef<LinkedHashTable>);
// [ 4] iterator begin();
// [ 2] void clear();
// [12] iterator emplaceNew(size_t hashCode, ARG1&&);
// [12] iterator emplaceNew(size_t hashCode, ARG1&&, ARG2&&);
// [ 4] iterator end();
// [11] size_t erase(const KEY&);
// [11] iterator erase(const_iterator);
// [11] iterator erase(const_iterator, const_iterator);
// [12] iterator find(const KEY&);
// [12] iterator find(const KEY&, size_t hashCode);
// [ 2] pair<iterator, bool> insert(const ENTRY&);
// [12] pair<iterator, bool> insert(MovableRef<ENTRY>);
// [13] void moveToBack(const_iterator);
// [13] void moveToFront(const_iterator);
// [13] void recordAccess(const_iterator);
// [13] void recordWrite(const_iterator);
// [14] void rehash(size_t);
// [14] void reserve(size_t);
// [ 7] void swap(LinkedHashTable&);
//
// ACCESSORS
// [ 4] const_iterator begin() const;
// [ 4] size_t bucket_count() const;
// [ 4] const_iterator end() const;
// [12] const_iterator find(const KEY&) const;
// [12] const_iterator find(const KEY&, size_t hashCode) const;
// [ 4] allocator_type get_allocator() const;
// [ 4] HASH hash_function() const;
// [12] size_t hashCode(const KEY&) const;
// [ 4] EQUAL key_eq() const;
// [14] float load_factor() const;
// [ 4] float max_load_factor() const;
// [ 4] Enum orderingPolicy() const;
// [ 4] size_t size() const;
//
// FREE OPERATORS
// [ 5] bool operator==(const LinkedHashTable&, const LinkedHashTable&);
// [ 5] bool operator!=(const LinkedHashTable&, const LinkedHashTable&);
//
// FREE FUNCTIONS
// [ 7] void swap(LinkedHashTable&, LinkedHashTable&);
// ----------------------------------------------------------------------------
// [ 1] BREATHING TEST
// [15] CONCERN: iterators are bidirectional and stable
// [15] CONCERN: the type has the expected traits
// [16] CONCERN: precondition violations are detected
// [17] USAGE EXAMPLE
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

bslma::Allocator *g_scratch_p;  // allocator for reference models

// ============================================================================
//                  GLOBAL TYPEDEFS/CONSTANTS FOR TESTING
// ----------------------------------------------------------------------------

typedef bdlc::LinkedHashTableOrdering Ordering;
typedef bsltf::TemplateTestFacility   TstFacility;

const Ordering::Enum k_POLICIES[] = { Ordering::e_INSERTION_ORDER,
                                      Ordering::e_WRITE_ORDER,
                                      Ordering::e_ACCESS_ORDER };
const int            k_NUM_POLICIES = 3;

// ============================================================================
//                  GLOBAL CLASSES/STRUCTS FOR TESTING
// ----------------------------------------------------------------------------

                             // ================
                             // class SeedIsHash
                             // ================

/// This class provides a hash functor that returns the same (seed) value
/// for every key, so that every entry lands in the same bucket.
class SeedIsHash {

    // DATA
    bsl::size_t d_seed;  // value returned for every key

  public:
    // CREATORS

    /// Create a `SeedIsHash` object returning the optionally specified
    /// `seed`.
    explicit SeedIsHash(bsl::size_t seed = 0)
    : d_seed(seed)
    {
    }

    // ACCESSORS

    /// Return the seed of this object.
    bsl::size_t operator()(int) const
    {
        return d_seed;
    }

    /// Return the seed of this object.
    bsl::size_t seed() const
    {
        return d_seed;
    }
};

                          // ===================
                          // struct IntEntryUtil
                          // ===================

/// This utility provides the key of an `int` entry, which is the entry
/// itself.
struct IntEntryUtil {

    // CLASS METHODS

    /// Return the specified `entry`.
    static const int& key(const int& entry)
    {
        return entry;
    }
};

                          // ====================
                          // struct PairEntryUtil
                          // ====================

/// This utility provides the key of a `pair` entry, which is its `first`.
template <class ENTRY>
struct PairEntryUtil {

    // CLASS METHODS

    /// Return the `first` member of the specified `entry`.
    static const typename ENTRY::first_type& key(const ENTRY& entry)
    {
        return entry.first;
    }
};

                             // ===============
                             // class TestHash
                             // ===============

/// This class provides a hash functor for `bsltf` test types based on their
/// identifier.
template <class TYPE>
class TestHash {

    // DATA
    int d_id;  // identity of this functor

  public:
    // CREATORS

    /// Create a `TestHash` object having the optionally specified `id`.
    explicit TestHash(int id = 0)
    : d_id(id)
    {
    }

    // ACCESSORS

    /// Return the hash of the specified `value`.
    bsl::size_t operator()(const TYPE& value) const
    {
        return TstFacility::getIdentifier(value);
    }

    /// Return the identity of this functor.
    int id() const
    {
        return d_id;
    }
};

                            // ================
                            // class TestEqual
                            // ================

/// This class provides an equality functor for `bsltf` test types based on
/// their identifier.
template <class TYPE>
class TestEqual {

    // DATA
    int d_id;  // identity of this functor

  public:
    // CREATORS

    /// Create a `TestEqual` object having the optionally specified `id`.
    explicit TestEqual(int id = 0)
    : d_id(id)
    {
    }

    // ACCESSORS

    /// Return `true` if the specified `lhs` and `rhs` have the same
    /// identifier, and `false` otherwise.
    bool operator()(const TYPE& lhs, const TYPE& rhs) const
    {
        return TstFacility::getIdentifier(lhs)
                                            == TstFacility::getIdentifier(rhs);
    }

    /// Return the identity of this functor.
    int id() const
    {
        return d_id;
    }
};

/// Integer table with the standard hash, used by most cases.
typedef bdlc::LinkedHashTable<int,
                              int,
                              IntEntryUtil,
                              bsl::hash<int>,
                              bsl::equal_to<int> > Obj;

/// Integer table with a constant hash, so every entry collides.
typedef bdlc::LinkedHashTable<int,
                              int,
                              IntEntryUtil,
                              SeedIsHash,
                              bsl::equal_to<int> > CollideObj;

/// Map-like table with an allocating mapped type.
typedef bsl::pair<const int, bsltf::AllocTestType> AllocEntry;
typedef bdlc::LinkedHashTable<int,
                              AllocEntry,
                              PairEntryUtil<AllocEntry>,
                              bsl::hash<int>,
                              bsl::equal_to<int> > AllocObj;

// ============================================================================
//                       GLOBAL HELPER FUNCTIONS
// ----------------------------------------------------------------------------

/// Return `true` if the iteration order of the specified `table` (traversed
/// both forwards and backwards) equals the specified `expected` sequence of
/// keys, every key is found through the hash index, and the size and load
/// factor are consistent; and `false` otherwise.
template <class TABLE>
bool verifyTable(const TABLE& table, const bsl::vector<int>& expected)
{
    typedef typename TABLE::entry_util_type Util;

    if (table.size() != expected.size()) {
        return false;                                                 // RETURN
    }
    if (table.bucket_count() && table.size() > table.bucket_count()) {
        return false;                                                 // RETURN
    }

    bsl::size_t                     i  = 0;
    typename TABLE::const_iterator  it = table.begin();
    for (; it != table.end(); ++it, ++i) {
        if (i >= expected.size()
         || TstFacility::getIdentifier(Util::key(*it)) != expected[i]) {
            return false;                                             // RETURN
        }
        if (table.find(Util::key(*it)) != it) {
            return false;                                             // RETURN
        }
    }
    if (i != expected.size()) {
        return false;                                                 // RETURN
    }

    it = table.end();
    while (i > 0) {
        --it;
        --i;
        if (TstFacility::getIdentifier(Util::key(*it)) != expected[i]) {
            return false;                                             // RETURN
        }
    }
    return it == table.begin();
}

/// Move the specified `key` to the back of the specified `model`.  The
/// behavior is undefined unless `key` is in `model`.
void modelMoveToBack(bsl::vector<int> *model, int key)
{
    for (bsl::size_t i = 0; i < model->size(); ++i) {
        if ((*model)[i] == key) {
            model->erase(model->begin() + i);
            model->push_back(key);
            return;                                                   // RETURN
        }
    }
    ASSERT(!"key not in model");
}

/// Move the specified `key` to the front of the specified `model`.  The
/// behavior is undefined unless `key` is in `model`.
void modelMoveToFront(bsl::vector<int> *model, int key)
{
    for (bsl::size_t i = 0; i < model->size(); ++i) {
        if ((*model)[i] == key) {
            model->erase(model->begin() + i);
            model->insert(model->begin(), key);
            return;                                                   // RETURN
        }
    }
    ASSERT(!"key not in model");
}

/// Remove the specified `key` from the specified `model`, if present, and
/// return the number of keys removed.
bsl::size_t modelErase(bsl::vector<int> *model, int key)
{
    for (bsl::size_t i = 0; i < model->size(); ++i) {
        if ((*model)[i] == key) {
            model->erase(model->begin() + i);
            return 1;                                                 // RETURN
        }
    }
    return 0;
}

/// Return `true` if the specified `model` contains the specified `key`.
bool modelContains(const bsl::vector<int>& model, int key)
{
    for (bsl::size_t i = 0; i < model.size(); ++i) {
        if (model[i] == key) {
            return true;                                              // RETURN
        }
    }
    return false;
}

                            // ==================
                            // struct TestDriver
                            // ==================

/// This `struct` provides test cases that are run for many `bsltf` key
/// types, using a set-like table whose entry is the key.
template <class KEY>
struct TestDriver {

    // TYPES
    typedef bdlc::LinkedHashTable<KEY,
                                  KEY,
                                  TestDriver,
                                  TestHash<KEY>,
                                  TestEqual<KEY> > Table;

    // CLASS METHODS

    /// Return the specified `entry`.
    static const KEY& key(const KEY& entry)
    {
        return entry;
    }

    /// Exercise insertion, lookup, erasure, copying, and the ordering
    /// policies for `KEY`, under exception injection, verifying that all
    /// memory comes from the object allocator.
    static void testPrimary();
};

template <class KEY>
void TestDriver<KEY>::testPrimary()
{
    const char *NAME = bsls::NameOf<KEY>().name();
    if (veryVerbose) { P(NAME); }

    for (int pi = 0; pi < k_NUM_POLICIES; ++pi) {
        const Ordering::Enum POLICY = k_POLICIES[pi];

        bslma::TestAllocator         oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator         da("default", veryVeryVeryVerbose);
        bslma::DefaultAllocatorGuard dag(&da);

        Table        mX(POLICY, 0, TestHash<KEY>(), TestEqual<KEY>(), &oa);
        const Table& X = mX;

        bsl::vector<int> model(g_scratch_p);

        for (int i = 0; i < 20; ++i) {
            const int ID = (i * 7) % 20;
            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                bsls::ObjectBuffer<KEY> buffer;
                TstFacility::emplace(buffer.address(), ID, &oa);
                bslma::DestructorGuard<KEY> guard(buffer.address());

                bsl::pair<typename Table::iterator, bool> rc =
                                                    mX.insert(buffer.object());
                ASSERTV(NAME, ID, rc.second);
                ASSERTV(NAME, ID, ID == TstFacility::getIdentifier(*rc.first));
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            model.push_back(ID);
            ASSERTV(NAME, POLICY, i, verifyTable(X, model));
        }

        // Re-inserting an existing key does not reorder.

        {
            bsls::ObjectBuffer<KEY> buffer;
            TstFacility::emplace(buffer.address(), model[0], &oa);
            bslma::DestructorGuard<KEY> guard(buffer.address());

            ASSERTV(NAME, !mX.insert(buffer.object()).second);
            ASSERTV(NAME, verifyTable(X, model));

            // Access and write the front entry and check the policy.

            typename Table::iterator it = mX.find(buffer.object());
            ASSERTV(NAME, X.end() != it);
            mX.recordAccess(it);
            if (Ordering::e_ACCESS_ORDER == POLICY) {
                modelMoveToBack(&model, model[0]);
            }
            ASSERTV(NAME, POLICY, verifyTable(X, model));

            it = mX.begin();
            const int FRONT = TstFacility::getIdentifier(*it);
            mX.recordWrite(it);
            if (Ordering::e_INSERTION_ORDER != POLICY) {
                modelMoveToBack(&model, FRONT);
            }
            ASSERTV(NAME, POLICY, verifyTable(X, model));
        }

        // Copy, then erase half of the keys.

        {
            bslma::TestAllocator        sa("supplied", veryVeryVeryVerbose);
            bslma::TestAllocatorMonitor oam(&oa);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(sa) {
                Table mY(X, &sa);  const Table& Y = mY;
                ASSERTV(NAME, X == Y);
                ASSERTV(NAME, POLICY == Y.orderingPolicy());
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(NAME, oam.isTotalSame());
            ASSERTV(NAME, 0 == sa.numBlocksInUse());
        }

        for (int id = 0; id < 20; id += 2) {
            bsls::ObjectBuffer<KEY> buffer;
            TstFacility::emplace(buffer.address(), id, &oa);
            bslma::DestructorGuard<KEY> guard(buffer.address());

            ASSERTV(NAME, id, 1 == mX.erase(buffer.object()));
            ASSERTV(NAME, id, 0 == mX.erase(buffer.object()));
            modelErase(&model, id);
            ASSERTV(NAME, id, verifyTable(X, model));
        }

        mX.clear();
        model.clear();
        ASSERTV(NAME, verifyTable(X, model));

        ASSERTV(NAME, 0 == da.numBlocksTotal());
    }
}

// ============================================================================
//                            USAGE EXAMPLE TYPES
// ----------------------------------------------------------------------------

///Usage
///-----
// In this section we show intended use of this component.
//
///Example 1: A Most-Recently-Written Table of Prices
/// - - - - - - - - - - - - - - - - - - - - - - - - -
// Suppose we want to keep the last price of each of a number of securities,
// and to visit the securities ordered from the one updated least recently to
// the one updated most recently.  Most clients would use `bdlc::LinkedHashMap`
// for this; here we show the underlying table directly.
//
// First, we define the entry type and a utility to extract its key:
// ```
typedef bsl::pair<const int, double> PriceEntry;

struct PriceEntryUtil {
    // CLASS METHODS

    /// Return the key of the specified `entry`.
    static const int& key(const PriceEntry& entry)
    {
        return entry.first;
    }
};

typedef bdlc::LinkedHashTable<int,
                              PriceEntry,
                              PriceEntryUtil,
                              bsl::hash<int>,
                              bsl::equal_to<int> > PriceTable;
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
      case 17: {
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

        if (verbose) cout << endl
                          << "USAGE EXAMPLE" << endl
                          << "=============" << endl;

// Then, we create a table that uses the write-order policy:
// ```
    bslma::TestAllocator oa("object", veryVeryVeryVerbose);

    PriceTable prices(bdlc::LinkedHashTableOrdering::e_WRITE_ORDER,
                      0,
                      bsl::hash<int>(),
                      bsl::equal_to<int>(),
                      &oa);
// ```
// Next, we insert prices for three securities:
// ```
    prices.insert(PriceEntry(7, 10.5));
    prices.insert(PriceEntry(3, 22.0));
    prices.insert(PriceEntry(9, 99.25));

    ASSERT(3 == prices.size());
    ASSERT(7 == prices.begin()->first);
// ```
// Then, we update the price of security 7.  The update is a write, so we
// call `recordWrite` to tell the table:
// ```
    PriceTable::iterator it = prices.find(7);
    ASSERT(prices.end() != it);

    it->second = 11.0;
    prices.recordWrite(it);
// ```
// Finally, we see that security 7 is now at the back of the iteration order:
// ```
    const int EXPECTED[] = { 3, 9, 7 };

    int i = 0;
    for (PriceTable::const_iterator iter  = prices.begin();
                                    iter != prices.end();
                                  ++iter, ++i) {
        ASSERT(EXPECTED[i] == iter->first);
    }
    ASSERT(3 == i);
// ```
      } break;
      case 16: {
        // --------------------------------------------------------------------
        // NEGATIVE TESTS
        //
        // Concerns:
        // 1. Precondition violations of the position-taking manipulators,
        //    of iterator movement, of `emplaceNew`, and of `find` with a
        //    supplied hash code are detected in safe builds.
        //
        // 2. `swap` of objects with different allocators is detected.
        //
        // 3. An invalid ordering policy is detected.
        //
        // Plan:
        // 1. Use `ASSERT_SAFE_FAIL` and `ASSERT_SAFE_PASS` on each.  (C-1..3)
        //
        // Testing:
        //   CONCERN: precondition violations are detected
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "NEGATIVE TESTS" << endl
                          << "==============" << endl;

        bsls::AssertTestHandlerGuard hG;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator oa2("object2", veryVeryVeryVerbose);

        Obj mX(&oa);  const Obj& X = mX;
        mX.insert(1);
        mX.insert(2);

        const Obj::const_iterator END = X.end();
        const Obj::const_iterator NUL;
        const Obj::const_iterator FIRST = X.begin();

        ASSERT_SAFE_FAIL(mX.erase(END));
        ASSERT_SAFE_FAIL(mX.erase(NUL));
        ASSERT_SAFE_FAIL(mX.moveToBack(END));
        ASSERT_SAFE_FAIL(mX.moveToFront(END));
        ASSERT_SAFE_FAIL(mX.recordAccess(END));
        ASSERT_SAFE_FAIL(mX.recordWrite(END));
        ASSERT_SAFE_PASS(mX.moveToBack(FIRST));
        ASSERT_SAFE_PASS(mX.moveToFront(FIRST));
        ASSERT_SAFE_PASS(mX.recordAccess(FIRST));
        ASSERT_SAFE_PASS(mX.recordWrite(FIRST));

        {
            Obj::const_iterator it = NUL;
            ASSERT_SAFE_FAIL(++it);
            ASSERT_SAFE_FAIL(--it);
            ASSERT_SAFE_FAIL(*it);
        }

        const bsl::size_t H3 = X.hashCode(3);
        ASSERT_SAFE_FAIL(X.find(3, H3 + 1));
        ASSERT_SAFE_PASS(X.find(3, H3));
        ASSERT_SAFE_FAIL(mX.find(3, H3 + 1));
        ASSERT_SAFE_FAIL(mX.emplaceNew(H3 + 1, 3));
        ASSERT_SAFE_PASS(mX.emplaceNew(H3, 3));

        {
            Obj mY(&oa);
            Obj mZ(&oa2);
            ASSERT_SAFE_PASS(mX.swap(mY));
            ASSERT_SAFE_FAIL(mX.swap(mZ));
        }

        ASSERT_SAFE_FAIL(Obj(static_cast<Ordering::Enum>(-1),
                             0,
                             bsl::hash<int>(),
                             bsl::equal_to<int>(),
                             &oa));
        ASSERT_SAFE_FAIL(Obj(static_cast<Ordering::Enum>(3),
                             0,
                             bsl::hash<int>(),
                             bsl::equal_to<int>(),
                             &oa));
        ASSERT_SAFE_PASS(Obj(Ordering::e_ACCESS_ORDER,
                             0,
                             bsl::hash<int>(),
                             bsl::equal_to<int>(),
                             &oa));
      } break;
      case 15: {
        // --------------------------------------------------------------------
        // ITERATORS AND TRAITS
        //
        // Concerns:
        // 1. Iterators are bidirectional: `--end()` refers to the last entry
        //    and pre/post increment/decrement work.
        //
        // 2. A mutable iterator converts to a `const_iterator`, and they
        //    compare equal.
        //
        // 3. Iterators, pointers, and references remain valid across
        //    insertion of other entries, rehashing, reordering, and erasure
        //    of other entries.
        //
        // 4. The table declares `bslma::UsesBslmaAllocator` and is not
        //    bitwise moveable.
        //
        // Plan:
        // 1. Traverse a table in both directions.  (C-1,2)
        //
        // 2. Record pointers to every entry, perform operations that cause
        //    rehashes and reorderings, and verify the pointers.  (C-3)
        //
        // 3. Check the traits.  (C-4)
        //
        // Testing:
        //   CONCERN: iterators are bidirectional and stable
        //   CONCERN: the type has the expected traits
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "ITERATORS AND TRAITS" << endl
                          << "====================" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        {
            Obj mX(&oa);  const Obj& X = mX;

            ASSERT(X.begin() == X.end());

            for (int i = 0; i < 5; ++i) {
                mX.insert(i);
            }

            Obj::iterator       it  = mX.begin();
            Obj::const_iterator cit = it;
            ASSERT(cit == it);
            ASSERT(0 == *it++);
            ASSERT(1 == *it);
            ASSERT(2 == *++it);
            ASSERT(2 == *it--);
            ASSERT(0 == *--it);
            ASSERT(cit == it);

            Obj::const_iterator last = X.end();
            --last;
            ASSERT(4 == *last);
            ++last;
            ASSERT(X.end() == last);
        }

        {
            Obj mX(&oa);  const Obj& X = mX;

            const int  N = 100;
            const int *ADDRESSES[N];
            for (int i = 0; i < N; ++i) {
                ADDRESSES[i] = &*mX.insert(i).first;
            }
            ASSERT(N <= static_cast<int>(X.bucket_count()));

            mX.moveToFront(X.find(50));
            mX.moveToBack(X.find(0));
            mX.rehash(1000);
            mX.erase(99);
            mX.rehash(0);
            for (int i = N; i < 2 * N; ++i) {
                mX.insert(i);
            }

            for (int i = 0; i < N - 1; ++i) {
                ASSERTV(i, ADDRESSES[i] == &*X.find(i));
                ASSERTV(i, i == *ADDRESSES[i]);
            }
        }

        ASSERT( bslma::UsesBslmaAllocator<Obj>::value);
        ASSERT(!bslmf::IsBitwiseMoveable<Obj>::value);
        ASSERT( bslma::UsesBslmaAllocator<AllocObj>::value);
      } break;
      case 14: {
        // --------------------------------------------------------------------
        // REHASH AND RESERVE
        //
        // Concerns:
        // 1. The number of buckets is 0 or a power of two not less than 8,
        //    and the load factor never exceeds 1.0.
        //
        // 2. `rehash(n)` sets the bucket count to the smallest valid value
        //    not less than `max(n, size())`; `rehash(0)` on an empty table
        //    releases the bucket array.
        //
        // 3. `reserve(n)` never shrinks, and allows `n` entries without
        //    further allocation of buckets.
        //
        // 4. The order and content are unchanged by rehashing, including
        //    when every key collides.
        //
        // 5. `rehash` and `reserve` provide the strong guarantee.
        //
        // 6. Rehashing does not call the hash functor (hash codes are
        //    cached).
        //
        // Plan:
        // 1. Insert many keys and check the bucket count and load factor
        //    after each.  (C-1)
        //
        // 2. Call `rehash` and `reserve` with various values, under
        //    exception injection, and check the bucket count and value.
        //    (C-2..5)
        //
        // 3. Use a table whose hash functor counts calls.  (C-6)
        //
        // Testing:
        //   void rehash(size_t);
        //   void reserve(size_t);
        //   float load_factor() const;
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "REHASH AND RESERVE" << endl
                          << "==================" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        if (verbose) cout << "Growth on insertion." << endl;
        {
            Obj              mX(&oa);  const Obj& X = mX;
            bsl::vector<int> model(g_scratch_p);

            ASSERT(0 == X.bucket_count());
            ASSERT(0.0f == X.load_factor());
            ASSERT(1.0f == X.max_load_factor());

            for (int i = 0; i < 200; ++i) {
                mX.insert(i * 31);
                model.push_back(i * 31);

                const bsl::size_t B = X.bucket_count();
                ASSERTV(i, B >= 8);
                ASSERTV(i, 0 == (B & (B - 1)));
                ASSERTV(i, X.load_factor() <= X.max_load_factor());
                ASSERTV(i, X.load_factor() ==
                         static_cast<float>(X.size()) / static_cast<float>(B));
            }
            ASSERT(verifyTable(X, model));
        }

        if (verbose) cout << "Explicit rehash and reserve." << endl;
        {
            static const struct {
                int         d_line;
                int         d_size;
                bsl::size_t d_request;
                bsl::size_t d_expRehash;
                bsl::size_t d_expReserveFromEmpty;
            } DATA[] = {
                //LINE SIZE  REQUEST  REHASH  RESERVE
                //---- ----  -------  ------  -------
                { L_,     0,       0,      0,       0 },
                { L_,     0,       1,      8,       8 },
                { L_,     0,       8,      8,       8 },
                { L_,     0,       9,     16,      16 },
                { L_,     5,       0,      8,       0 },
                { L_,     5,     100,    128,     128 },
                { L_,    20,       3,     32,       8 },
                { L_,    32,      32,     32,      32 },
                { L_,    33,       0,     64,       0 },
            };
            const int NUM_DATA = sizeof DATA / sizeof *DATA;

            for (int ti = 0; ti < NUM_DATA; ++ti) {
                const int         LINE    = DATA[ti].d_line;
                const int         SIZE    = DATA[ti].d_size;
                const bsl::size_t REQUEST = DATA[ti].d_request;
                const bsl::size_t EXP     = DATA[ti].d_expRehash;

                for (int collide = 0; collide < 2; ++collide) {
                    bsl::vector<int>  model(g_scratch_p);
                    CollideObj        mX(Ordering::e_INSERTION_ORDER,
                                         0,
                                         SeedIsHash(collide ? 7 : 0),
                                         bsl::equal_to<int>(),
                                         &oa);
                    const CollideObj& X = mX;
                    for (int i = 0; i < SIZE; ++i) {
                        mX.insert(SIZE - i);
                        model.push_back(SIZE - i);
                    }

                    BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                        const bsl::size_t B = X.bucket_count();
                        if (0 < bslmaExceptionCounter) {
                            // Strong guarantee.

                            ASSERTV(LINE, verifyTable(X, model));
                        }
                        (void)B;
                        mX.rehash(REQUEST);
                    } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                    ASSERTV(LINE, EXP, X.bucket_count(),
                            EXP == X.bucket_count());
                    ASSERTV(LINE, verifyTable(X, model));

                    mX.reserve(0);
                    ASSERTV(LINE, EXP == X.bucket_count());
                    mX.reserve(X.bucket_count() + 1);
                    ASSERTV(LINE, 2 * EXP == X.bucket_count() || 0 == EXP);
                    ASSERTV(LINE, verifyTable(X, model));
                }

                {
                    Obj mY(&oa);  const Obj& Y = mY;
                    mY.reserve(REQUEST);
                    ASSERTV(LINE, DATA[ti].d_expReserveFromEmpty
                                                        == Y.bucket_count());

                    const bsl::size_t B = Y.bucket_count();
                    for (bsl::size_t i = 0; i < REQUEST; ++i) {
                        mY.insert(static_cast<int>(i));
                    }
                    ASSERTV(LINE, B == Y.bucket_count());
                }
            }
        }

        if (verbose) cout << "Hash functor is not called by rehash." << endl;
        {
            Obj mX(&oa);  const Obj& X = mX;
            for (int i = 0; i < 10; ++i) {
                mX.insert(i);
            }

            // `SeedIsHash` is stateless with respect to calls, so instead
            // verify that the cached codes survive rehashing: every key must
            // still be found with the code supplied explicitly.

            mX.rehash(256);
            for (int i = 0; i < 10; ++i) {
                ASSERTV(i, X.end() != X.find(i, X.hashCode(i)));
            }
            mX.rehash(0);
            ASSERT(16 == X.bucket_count());
            mX.clear();
            ASSERT(16 == X.bucket_count());
            mX.rehash(0);
            ASSERT(0 == X.bucket_count());
        }
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 13: {
        // --------------------------------------------------------------------
        // REORDERING MANIPULATORS
        //
        // Concerns:
        // 1. `recordAccess` moves the entry to the back only under
        //    `e_ACCESS_ORDER`.
        //
        // 2. `recordWrite` moves the entry to the back under `e_WRITE_ORDER`
        //    and `e_ACCESS_ORDER`, but not `e_INSERTION_ORDER`.
        //
        // 3. `moveToBack` and `moveToFront` reorder under every policy,
        //    including when the entry is already at the destination and
        //    when the table has one entry.
        //
        // 4. Reordering never allocates and keeps the hash index consistent.
        //
        // Plan:
        // 1. For each policy, apply a long pseudo-random sequence of
        //    insertions, erasures, and reorderings to a table and to a
        //    reference model, and compare after every step.  (C-1..4)
        //
        // Testing:
        //   void moveToBack(const_iterator);
        //   void moveToFront(const_iterator);
        //   void recordAccess(const_iterator);
        //   void recordWrite(const_iterator);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "REORDERING MANIPULATORS" << endl
                          << "=======================" << endl;

        for (int pi = 0; pi < k_NUM_POLICIES; ++pi) {
            const Ordering::Enum POLICY = k_POLICIES[pi];

            if (veryVerbose) { P(POLICY); }

            bslma::TestAllocator oa("object", veryVeryVeryVerbose);

            Obj        mX(POLICY,
                          0,
                          bsl::hash<int>(),
                          bsl::equal_to<int>(),
                          &oa);
            const Obj& X = mX;

            bsl::vector<int> model(g_scratch_p);

            // Single-entry table.

            mX.insert(42);
            model.push_back(42);
            mX.moveToBack(X.begin());
            mX.moveToFront(X.begin());
            mX.recordAccess(X.begin());
            mX.recordWrite(X.begin());
            ASSERTV(POLICY, verifyTable(X, model));

            unsigned int seed = 12345;
            for (int step = 0; step < 5000; ++step) {
                seed = seed * 1103515245u + 12345u;
                const int OP  = static_cast<int>((seed >> 16) % 7);
                const int KEY = static_cast<int>((seed >> 8) % 32);

                const bool PRESENT = modelContains(model, KEY);

                bslma::TestAllocatorMonitor oam(&oa);

                switch (OP) {
                  case 0: {
                    const bool INSERTED = mX.insert(KEY).second;
                    ASSERTV(step, INSERTED == !PRESENT);
                    if (!PRESENT) {
                        model.push_back(KEY);
                    }
                  } break;
                  case 1: {
                    ASSERTV(step, modelErase(&model, KEY) == mX.erase(KEY));
                  } break;
                  case 2: {
                    if (PRESENT) {
                        mX.recordAccess(mX.find(KEY));
                        if (Ordering::e_ACCESS_ORDER == POLICY) {
                            modelMoveToBack(&model, KEY);
                        }
                        ASSERTV(step, oam.isTotalSame());
                    }
                  } break;
                  case 3: {
                    if (PRESENT) {
                        mX.recordWrite(mX.find(KEY));
                        if (Ordering::e_INSERTION_ORDER != POLICY) {
                            modelMoveToBack(&model, KEY);
                        }
                        ASSERTV(step, oam.isTotalSame());
                    }
                  } break;
                  case 4: {
                    if (PRESENT) {
                        mX.moveToBack(X.find(KEY));
                        modelMoveToBack(&model, KEY);
                        ASSERTV(step, oam.isTotalSame());
                    }
                  } break;
                  case 5: {
                    if (PRESENT) {
                        mX.moveToFront(X.find(KEY));
                        modelMoveToFront(&model, KEY);
                        ASSERTV(step, oam.isTotalSame());
                    }
                  } break;
                  case 6: {
                    // A lookup never reorders.

                    ASSERTV(step, PRESENT == (X.end() != X.find(KEY)));
                    ASSERTV(step, PRESENT == (mX.end() != mX.find(KEY)));
                    ASSERTV(step, oam.isTotalSame());
                  } break;
                }
                ASSERTV(POLICY, step, OP, KEY, verifyTable(X, model));
            }
        }
      } break;
      case 12: {
        // --------------------------------------------------------------------
        // FIND, HASHCODE, EMPLACENEW, AND MOVE-INSERT
        //
        // Concerns:
        // 1. `find` (with or without a hash code, `const` or not) returns the
        //    entry with an equivalent key or `end()`, and never reorders.
        //
        // 2. `hashCode` returns the hash functor's value.
        //
        // 3. `emplaceNew` constructs the entry from one or two arguments with
        //    the object allocator, appends it, and provides the strong
        //    guarantee.
        //
        // 4. `insert(MovableRef<ENTRY>)` moves the entry when it is inserted
        //    and leaves it unchanged otherwise.
        //
        // Plan:
        // 1. Exercise each method on tables with `int` and allocating
        //    entries, under exception injection, comparing to a model.
        //    (C-1..4)
        //
        // Testing:
        //   iterator emplaceNew(size_t hashCode, ARG1&&);
        //   iterator emplaceNew(size_t hashCode, ARG1&&, ARG2&&);
        //   iterator find(const KEY&);
        //   iterator find(const KEY&, size_t hashCode);
        //   pair<iterator, bool> insert(MovableRef<ENTRY>);
        //   const_iterator find(const KEY&) const;
        //   const_iterator find(const KEY&, size_t hashCode) const;
        //   size_t hashCode(const KEY&) const;
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "FIND, HASHCODE, EMPLACENEW, AND MOVE-INSERT"
                          << endl
                          << "==========================================="
                          << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        {
            Obj              mX(Ordering::e_ACCESS_ORDER,
                                0,
                                bsl::hash<int>(),
                                bsl::equal_to<int>(),
                                &oa);
            const Obj&       X = mX;
            bsl::vector<int> model(g_scratch_p);

            for (int i = 0; i < 30; ++i) {
                ASSERTV(i, X.hashCode(i) == bsl::hash<int>()(i));
                ASSERTV(i, X.end() == X.find(i));
                ASSERTV(i, mX.end() == mX.find(i, X.hashCode(i)));

                Obj::iterator it = mX.emplaceNew(X.hashCode(i), i);
                ASSERTV(i, i == *it);
                model.push_back(i);
                ASSERTV(i, verifyTable(X, model));
            }
            for (int i = 0; i < 30; ++i) {
                ASSERTV(i, i == *X.find(i));
                ASSERTV(i, i == *mX.find(i));
                ASSERTV(i, i == *X.find(i, X.hashCode(i)));
                ASSERTV(i, i == *mX.find(i, X.hashCode(i)));
            }
            ASSERT(verifyTable(X, model));  // `find` never reorders
        }

        {
            AllocObj mX(&oa);  const AllocObj& X = mX;

            for (int i = 0; i < 10; ++i) {
                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    ASSERTV(i, static_cast<bsl::size_t>(i) == X.size());

                    const bsltf::AllocTestType VALUE(i + 100, &oa);
                    AllocObj::iterator         it =
                          (i % 2) ? mX.emplaceNew(X.hashCode(i), i, VALUE)
                                  : mX.emplaceNew(X.hashCode(i),
                                                  AllocEntry(i, VALUE, &oa));
                    ASSERTV(i, i == it->first);
                    ASSERTV(i, i + 100 == it->second.data());
                    ASSERTV(i, &oa == it->second.allocator());
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            }
            ASSERT(10 == X.size());
        }

        {
            typedef bsltf::MovableAllocTestType MT;
            typedef bdlc::LinkedHashTable<MT,
                                          MT,
                                          TestDriver<MT>,
                                          TestHash<MT>,
                                          TestEqual<MT> > MovObj;

            MovObj mX(&oa);  const MovObj& X = mX;

            MT a(1, &oa);
            ASSERT(mX.insert(bslmf::MovableRefUtil::move(a)).second);
            ASSERT(bsltf::MoveState::e_MOVED == a.movedFrom());
            ASSERT(1 == X.begin()->data());

            MT b(1, &oa);
            ASSERT(!mX.insert(bslmf::MovableRefUtil::move(b)).second);
            ASSERT(bsltf::MoveState::e_NOT_MOVED == b.movedFrom());
            ASSERT(1 == b.data());
        }
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 11: {
        // --------------------------------------------------------------------
        // ERASE
        //
        // Concerns:
        // 1. `erase(key)` returns the number of entries removed.
        //
        // 2. `erase(position)` returns the following position.
        //
        // 3. `erase(first, last)` removes the range and returns `last`.
        //
        // 4. Erasure from the front, middle, and back, and from a bucket
        //    chain at the head, middle, and tail, keeps the table
        //    consistent and releases memory.
        //
        // Plan:
        // 1. Using a table where every key collides and one with the
        //    standard hash, erase in many patterns and compare with a model.
        //    (C-1..4)
        //
        // Testing:
        //   size_t erase(const KEY&);
        //   iterator erase(const_iterator);
        //   iterator erase(const_iterator, const_iterator);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "ERASE" << endl
                          << "=====" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        for (int collide = 0; collide < 2; ++collide) {
            for (int target = 0; target < 6; ++target) {
                CollideObj        mX(Ordering::e_INSERTION_ORDER,
                                     0,
                                     SeedIsHash(),
                                     bsl::equal_to<int>(),
                                     &oa);
                const CollideObj& X = mX;
                Obj               mY(&oa);  const Obj& Y = mY;

                bsl::vector<int> model(g_scratch_p);
                for (int i = 0; i < 6; ++i) {
                    mX.insert(i);
                    mY.insert(i);
                    model.push_back(i);
                }

                const bsls::Types::Int64 BLOCKS = oa.numBlocksInUse();

                if (collide) {
                    CollideObj::const_iterator it = X.find(target);
                    CollideObj::const_iterator next = it;
                    ++next;
                    ASSERTV(target, next == mX.erase(it));
                }
                else {
                    ASSERTV(target, 1 == mY.erase(target));
                    ASSERTV(target, 0 == mY.erase(target));
                    mX.erase(target);
                }
                modelErase(&model, target);

                ASSERTV(target, verifyTable(X, model));
                ASSERTV(target, verifyTable(Y, model) || collide);
                ASSERTV(target, oa.numBlocksInUse() < BLOCKS);
            }
        }

        for (int first = 0; first <= 6; ++first) {
            for (int last = first; last <= 6; ++last) {
                Obj              mX(&oa);  const Obj& X = mX;
                bsl::vector<int> model(g_scratch_p);
                for (int i = 0; i < 6; ++i) {
                    mX.insert(i);
                    model.push_back(i);
                }

                Obj::const_iterator f = X.begin();
                for (int i = 0; i < first; ++i) {
                    ++f;
                }
                Obj::const_iterator l = X.begin();
                for (int i = 0; i < last; ++i) {
                    ++l;
                }

                Obj::iterator rc = mX.erase(f, l);
                ASSERTV(first, last, rc == l);

                model.erase(model.begin() + first, model.begin() + last);
                ASSERTV(first, last, verifyTable(X, model));
            }
        }
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 10: {
        // --------------------------------------------------------------------
        // MOVE-ASSIGNMENT OPERATOR
        //
        // Concerns:
        // 1. Move assignment with equal allocators transfers the contents
        //    without allocation and leaves the source empty.
        //
        // 2. Move assignment with different allocators copies the value
        //    using this object's allocator, with the strong guarantee.
        //
        // 3. The ordering policy and functors are assigned.
        //
        // 4. Self-assignment has no effect.
        //
        // Plan:
        // 1. Perform each kind of move assignment and check the results and
        //    allocator usage.  (C-1..4)
        //
        // Testing:
        //   LinkedHashTable& operator=(MovableRef<LinkedHashTable>);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "MOVE-ASSIGNMENT OPERATOR" << endl
                          << "========================" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other", veryVeryVeryVerbose);

        for (int same = 0; same < 2; ++same) {
            AllocObj mW(Ordering::e_ACCESS_ORDER,
                        0,
                        bsl::hash<int>(),
                        bsl::equal_to<int>(),
                        &oa);
            for (int i = 0; i < 10; ++i) {
                mW.insert(AllocEntry(i, bsltf::AllocTestType(i, &oa), &oa));
            }
            const AllocObj W(mW, &oa);

            AllocObj mX(&oa);  const AllocObj& X = mX;
            mX.insert(AllocEntry(99, bsltf::AllocTestType(99, &oa), &oa));

            bslma::TestAllocator& sa = same ? oa : za;

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                AllocObj mY(W, &sa);  const AllocObj& Y = mY;

                bslma::TestAllocatorMonitor oam(&oa);

                mX = bslmf::MovableRefUtil::move(mY);

                ASSERTV(same, W == X);
                ASSERTV(same, Ordering::e_ACCESS_ORDER == X.orderingPolicy());
                if (same) {
                    ASSERTV(oam.isTotalSame());
                    ASSERTV(0 == Y.size());
                }
                ASSERTV(same, &oa == X.get_allocator());
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            mX = bslmf::MovableRefUtil::move(mX);
            ASSERTV(same, W == X);
        }
        ASSERT(0 == oa.numBlocksInUse());
        ASSERT(0 == za.numBlocksInUse());
      } break;
      case 9: {
        // --------------------------------------------------------------------
        // MOVE CONSTRUCTORS
        //
        // Concerns:
        // 1. The move constructor transfers the contents in constant time
        //    without allocation, uses the source's allocator, and leaves the
        //    source empty and usable.
        //
        // 2. The extended move constructor with an equal allocator behaves
        //    as (1); with a different allocator it move-inserts each entry
        //    using the new allocator, and is exception neutral.
        //
        // 3. Moving an empty table works.
        //
        // Plan:
        // 1. Move-construct from tables of various sizes and check the
        //    value, order, policy, and allocator usage.  (C-1..3)
        //
        // Testing:
        //   LinkedHashTable(MovableRef<LinkedHashTable>);
        //   LinkedHashTable(MovableRef<LinkedHashTable>, const alloc_type&);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "MOVE CONSTRUCTORS" << endl
                          << "=================" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other", veryVeryVeryVerbose);

        for (int n = 0; n < 12; n += 3) {
            AllocObj mW(Ordering::e_WRITE_ORDER,
                        0,
                        bsl::hash<int>(),
                        bsl::equal_to<int>(),
                        &oa);
            for (int i = 0; i < n; ++i) {
                mW.insert(AllocEntry(n - i,
                                     bsltf::AllocTestType(i, &oa),
                                     &oa));
            }
            const AllocObj& W = mW;

            {
                AllocObj mS(W, &oa);  const AllocObj& S = mS;

                bslma::TestAllocatorMonitor oam(&oa);

                AllocObj        mX(bslmf::MovableRefUtil::move(mS));
                const AllocObj& X = mX;

                ASSERTV(n, oam.isTotalSame());
                ASSERTV(n, W == X);
                ASSERTV(n, 0 == S.size());
                ASSERTV(n, S.begin() == S.end());
                ASSERTV(n, &oa == X.get_allocator());
                ASSERTV(n, Ordering::e_WRITE_ORDER == X.orderingPolicy());

                // The source remains usable.

                mS.insert(AllocEntry(1, bsltf::AllocTestType(1, &oa), &oa));
                ASSERTV(n, 1 == S.size());
            }
            {
                AllocObj mS(W, &oa);

                bslma::TestAllocatorMonitor oam(&oa);

                AllocObj mX(bslmf::MovableRefUtil::move(mS), &oa);
                ASSERTV(n, oam.isTotalSame());
                ASSERTV(n, W == mX);
            }
            {
                AllocObj mS(W, &oa);  const AllocObj& S = mS;

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(za) {
                    AllocObj        mX(bslmf::MovableRefUtil::move(mS), &za);
                    const AllocObj& X = mX;

                    ASSERTV(n, W == X);
                    ASSERTV(n, &za == X.get_allocator());
                    ASSERTV(n, W.size() == S.size());
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
                ASSERTV(n, 0 == za.numBlocksInUse());
            }
        }
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 8: {
        // --------------------------------------------------------------------
        // COPY-ASSIGNMENT OPERATOR
        //
        // Concerns:
        // 1. The assigned object has the value, policy, and functors of the
        //    source, keeps its allocator, and the source is unchanged.
        //
        // 2. Assignment provides the strong guarantee.
        //
        // 3. Self-assignment (aliasing) has no effect.
        //
        // Plan:
        // 1. For a table of objects of various sizes and policies, assign
        //    every object to every other, under exception injection.
        //    (C-1..3)
        //
        // Testing:
        //   LinkedHashTable& operator=(const LinkedHashTable&);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "COPY-ASSIGNMENT OPERATOR" << endl
                          << "========================" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other", veryVeryVeryVerbose);

        const int SIZES[]   = { 0, 1, 2, 5, 9 };
        const int NUM_SIZES = sizeof SIZES / sizeof *SIZES;

        for (int ti = 0; ti < NUM_SIZES; ++ti) {
            for (int tj = 0; tj < NUM_SIZES; ++tj) {
                AllocObj        mZ(k_POLICIES[ti % 3],
                                   0,
                                   bsl::hash<int>(),
                                   bsl::equal_to<int>(),
                                   &za);
                const AllocObj& Z = mZ;
                for (int i = 0; i < SIZES[ti]; ++i) {
                    mZ.insert(AllocEntry(i * 3,
                                         bsltf::AllocTestType(i, &za),
                                         &za));
                }
                const AllocObj ZZ(Z, &za);

                AllocObj mX(&oa);  const AllocObj& X = mX;
                for (int i = 0; i < SIZES[tj]; ++i) {
                    mX.insert(AllocEntry(i + 1,
                                         bsltf::AllocTestType(i, &oa),
                                         &oa));
                }
                const AllocObj XX(X, &oa);

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    if (0 < bslmaExceptionCounter) {
                        ASSERTV(ti, tj, XX == X);
                    }
                    AllocObj *mR = &(mX = Z);
                    ASSERTV(ti, tj, mR == &mX);
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                ASSERTV(ti, tj, Z  == X);
                ASSERTV(ti, tj, ZZ == Z);
                ASSERTV(ti, tj, &oa == X.get_allocator());
                ASSERTV(ti, tj, Z.orderingPolicy() == X.orderingPolicy());

                mX = X;
                ASSERTV(ti, tj, ZZ == X);
            }
        }
      } break;
      case 7: {
        // --------------------------------------------------------------------
        // SWAP MEMBER AND FREE FUNCTIONS
        //
        // Concerns:
        // 1. Both functions exchange the values, policies, and functors.
        //
        // 2. With equal allocators, no memory is allocated, and the
        //    iterators to entries remain valid (referring to the other
        //    object).
        //
        // 3. The free function works with different allocators.
        //
        // 4. Swapping with self, and swapping empty objects, works.
        //
        // Plan:
        // 1. Swap pairs of objects of various sizes and check.  (C-1..4)
        //
        // Testing:
        //   void swap(LinkedHashTable&);
        //   void swap(LinkedHashTable&, LinkedHashTable&);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "SWAP MEMBER AND FREE FUNCTIONS" << endl
                          << "==============================" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other", veryVeryVeryVerbose);

        const int SIZES[]   = { 0, 1, 2, 7 };
        const int NUM_SIZES = sizeof SIZES / sizeof *SIZES;

        for (int ti = 0; ti < NUM_SIZES; ++ti) {
            for (int tj = 0; tj < NUM_SIZES; ++tj) {
                CollideObj        mX(Ordering::e_ACCESS_ORDER,
                                     0,
                                     SeedIsHash(1),
                                     bsl::equal_to<int>(),
                                     &oa);
                const CollideObj& X = mX;
                CollideObj        mY(Ordering::e_WRITE_ORDER,
                                     0,
                                     SeedIsHash(2),
                                     bsl::equal_to<int>(),
                                     &oa);
                const CollideObj& Y = mY;

                bsl::vector<int> mx(g_scratch_p), my(g_scratch_p);
                for (int i = 0; i < SIZES[ti]; ++i) {
                    mX.insert(i);
                    mx.push_back(i);
                }
                for (int i = 0; i < SIZES[tj]; ++i) {
                    mY.insert(100 - i);
                    my.push_back(100 - i);
                }

                const int *FIRST = X.size() ? &*X.begin() : 0;

                bslma::TestAllocatorMonitor oam(&oa);

                mX.swap(mY);
                ASSERTV(ti, tj, verifyTable(X, my));
                ASSERTV(ti, tj, verifyTable(Y, mx));
                ASSERTV(ti, tj, Ordering::e_WRITE_ORDER == X.orderingPolicy());
                ASSERTV(ti, tj, 2 == X.hash_function().seed());
                ASSERTV(ti, tj, !FIRST || FIRST == &*Y.begin());

                swap(mX, mY);
                ASSERTV(ti, tj, verifyTable(X, mx));
                ASSERTV(ti, tj, verifyTable(Y, my));
                ASSERTV(ti, tj, oam.isTotalSame());

                mX.swap(mX);
                ASSERTV(ti, tj, verifyTable(X, mx));

                CollideObj        mZ(Ordering::e_INSERTION_ORDER,
                                     0,
                                     SeedIsHash(3),
                                     bsl::equal_to<int>(),
                                     &za);
                const CollideObj& Z = mZ;
                for (int i = 0; i < SIZES[tj]; ++i) {
                    mZ.insert(100 - i);
                }
                swap(mX, mZ);
                ASSERTV(ti, tj, verifyTable(X, my));
                ASSERTV(ti, tj, verifyTable(Z, mx));
                ASSERTV(ti, tj, &oa == X.get_allocator());
                ASSERTV(ti, tj, &za == Z.get_allocator());
                ASSERTV(ti, tj, 3 == X.hash_function().seed());
            }
        }
      } break;
      case 6: {
        // --------------------------------------------------------------------
        // COPY CONSTRUCTOR
        //
        // Concerns:
        // 1. The copy has the value, order, policy, and functors of the
        //    original, and uses the supplied (or default) allocator.
        //
        // 2. The original is unchanged.
        //
        // 3. The constructor is exception neutral and does not leak.
        //
        // Plan:
        // 1. Copy tables of various sizes with and without an allocator,
        //    under exception injection.  (C-1..3)
        //
        // Testing:
        //   LinkedHashTable(const LinkedHashTable&, a = {});
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "COPY CONSTRUCTOR" << endl
                          << "================" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other", veryVeryVeryVerbose);

        for (int n = 0; n < 20; n += 4) {
            AllocObj        mW(Ordering::e_ACCESS_ORDER,
                               0,
                               bsl::hash<int>(),
                               bsl::equal_to<int>(),
                               &za);
            const AllocObj& W = mW;
            for (int i = 0; i < n; ++i) {
                mW.insert(AllocEntry(n - i,
                                     bsltf::AllocTestType(i, &za),
                                     &za));
            }
            const AllocObj WW(W, &za);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                AllocObj mX(W, &oa);  const AllocObj& X = mX;
                ASSERTV(n, W == X);
                ASSERTV(n, &oa == X.get_allocator());
                ASSERTV(n, Ordering::e_ACCESS_ORDER == X.orderingPolicy());
                for (AllocObj::const_iterator it = X.begin();
                     it != X.end();
                     ++it) {
                    ASSERTV(n, &oa == it->second.allocator());
                }
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            ASSERTV(n, 0 == oa.numBlocksInUse());
            ASSERTV(n, WW == W);

            {
                bslma::TestAllocator         da("default",
                                                veryVeryVeryVerbose);
                bslma::DefaultAllocatorGuard dag(&da);

                AllocObj mX(W);  const AllocObj& X = mX;
                ASSERTV(n, W == X);
                ASSERTV(n, &da == X.get_allocator());
            }
        }
      } break;
      case 5: {
        // --------------------------------------------------------------------
        // EQUALITY-COMPARISON OPERATORS
        //
        // Concerns:
        // 1. Two tables are equal if and only if they have the same entries
        //    in the same iteration order.
        //
        // 2. The policy, functors, bucket count, and allocator are not
        //    salient.
        //
        // 3. The operators are symmetric and do not allocate.
        //
        // Plan:
        // 1. Build tables from a set of specifications (orderings of keys),
        //    with various non-salient attributes, and compare every pair.
        //    (C-1..3)
        //
        // Testing:
        //   bool operator==(const LinkedHashTable&, const LinkedHashTable&);
        //   bool operator!=(const LinkedHashTable&, const LinkedHashTable&);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "EQUALITY-COMPARISON OPERATORS" << endl
                          << "=============================" << endl;

        static const char *SPECS[] = {
            "", "A", "B", "AB", "BA", "ABC", "ACB", "CBA", "ABCD", "ABCE"
        };
        const int          NUM_SPECS = sizeof SPECS / sizeof *SPECS;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other", veryVeryVeryVerbose);

        for (int ti = 0; ti < NUM_SPECS; ++ti) {
            for (int tj = 0; tj < NUM_SPECS; ++tj) {
                const bool EXP = ti == tj;

                Obj mX(k_POLICIES[ti % 3],
                       0,
                       bsl::hash<int>(),
                       bsl::equal_to<int>(),
                       &oa);
                Obj mY(k_POLICIES[tj % 3],
                       50,
                       bsl::hash<int>(),
                       bsl::equal_to<int>(),
                       &za);
                for (const char *p = SPECS[ti]; *p; ++p) {
                    mX.insert(*p);
                }
                for (const char *p = SPECS[tj]; *p; ++p) {
                    mY.insert(*p);
                }
                const Obj& X = mX;
                const Obj& Y = mY;

                bslma::TestAllocatorMonitor oam(&oa), zam(&za);

                ASSERTV(ti, tj, EXP == (X == Y));
                ASSERTV(ti, tj, EXP == (Y == X));
                ASSERTV(ti, tj, !EXP == (X != Y));
                ASSERTV(ti, tj, !EXP == (Y != X));

                ASSERTV(ti, tj, oam.isTotalSame());
                ASSERTV(ti, tj, zam.isTotalSame());
            }
        }
      } break;
      case 4: {
        // --------------------------------------------------------------------
        // BASIC ACCESSORS
        //
        // Concerns:
        // 1. Each accessor returns the value of the attribute it reports.
        //
        // 2. Each accessor is `const` and does not allocate.
        //
        // Plan:
        // 1. Create tables with distinct attribute values and check each
        //    accessor through a `const` reference.  (C-1,2)
        //
        // Testing:
        //   iterator begin();
        //   iterator end();
        //   const_iterator begin() const;
        //   size_t bucket_count() const;
        //   const_iterator end() const;
        //   allocator_type get_allocator() const;
        //   HASH hash_function() const;
        //   EQUAL key_eq() const;
        //   float max_load_factor() const;
        //   Enum orderingPolicy() const;
        //   size_t size() const;
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "BASIC ACCESSORS" << endl
                          << "===============" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        for (int pi = 0; pi < k_NUM_POLICIES; ++pi) {
            typedef bdlc::LinkedHashTable<int,
                                          int,
                                          IntEntryUtil,
                                          TestHash<int>,
                                          TestEqual<int> > FObj;

            FObj        mX(k_POLICIES[pi],
                           20,
                           TestHash<int>(pi + 1),
                           TestEqual<int>(pi + 2),
                           &oa);
            const FObj& X = mX;

            bslma::TestAllocatorMonitor oam(&oa);

            ASSERTV(pi, k_POLICIES[pi] == X.orderingPolicy());
            ASSERTV(pi, pi + 1 == X.hash_function().id());
            ASSERTV(pi, pi + 2 == X.key_eq().id());
            ASSERTV(pi, 32 == X.bucket_count());
            ASSERTV(pi, 0 == X.size());
            ASSERTV(pi, &oa == X.get_allocator());
            ASSERTV(pi, 1.0f == X.max_load_factor());
            ASSERTV(pi, X.begin() == X.end());
            ASSERTV(pi, mX.begin() == mX.end());
            ASSERTV(pi, oam.isTotalSame());

            mX.insert(5);
            mX.insert(6);
            ASSERTV(pi, 2 == X.size());
            ASSERTV(pi, 5 == *X.begin());
            ASSERTV(pi, 5 == *mX.begin());
            ASSERTV(pi, 6 == *--X.end());
            ASSERTV(pi, 6 == *--mX.end());
        }
      } break;
      case 3: {
        // --------------------------------------------------------------------
        // ORDERING ENUMERATION
        //
        // Concerns:
        // 1. `toAscii` returns the enumerator name without the "e_" prefix,
        //    and a distinct string for an invalid value.
        //
        // 2. `print` honors `level` and `spacesPerLevel`, and `operator<<`
        //    prints on one line.
        //
        // Plan:
        // 1. Use a table of enumerators, levels, and expected output.
        //    (C-1,2)
        //
        // Testing:
        //   static ostream& print(ostream&, Enum, int level = 0, int sPL = 4);
        //   static const char *toAscii(Enum value);
        //   ostream& operator<<(ostream&, LinkedHashTableOrdering::Enum);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "ORDERING ENUMERATION" << endl
                          << "====================" << endl;

        static const struct {
            int         d_line;
            int         d_value;
            int         d_level;
            int         d_spl;
            const char *d_exp;
        } DATA[] = {
            { L_, Ordering::e_INSERTION_ORDER, 0,  4, "INSERTION_ORDER\n"   },
            { L_, Ordering::e_WRITE_ORDER,     0,  4, "WRITE_ORDER\n"       },
            { L_, Ordering::e_ACCESS_ORDER,    0,  4, "ACCESS_ORDER\n"      },
            { L_, Ordering::e_ACCESS_ORDER,    1,  2, "  ACCESS_ORDER\n"    },
            { L_, Ordering::e_ACCESS_ORDER,   -1,  2, "ACCESS_ORDER\n"      },
            { L_, Ordering::e_WRITE_ORDER,     2, -1, "  WRITE_ORDER"       },
            { L_, 99,                          0,  4, "(* UNKNOWN *)\n"     },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        bslma::TestAllocator sa("stream", veryVeryVeryVerbose);

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int            LINE  = DATA[ti].d_line;
            const Ordering::Enum VALUE =
                                static_cast<Ordering::Enum>(DATA[ti].d_value);

            bsl::ostringstream os(&sa);
            ASSERTV(LINE, &os == &Ordering::print(os,
                                                  VALUE,
                                                  DATA[ti].d_level,
                                                  DATA[ti].d_spl));
            ASSERTV(LINE, os.str(), DATA[ti].d_exp == os.str());

            bsl::ostringstream os2(&sa);
            os2 << VALUE;
            bsl::string exp(DATA[ti].d_exp, &sa);
            if (!exp.empty() && '\n' == exp[exp.size() - 1]) {
                exp.resize(exp.size() - 1);
            }
            while (!exp.empty() && ' ' == exp[0]) {
                exp.erase(0, 1);
            }
            ASSERTV(LINE, os2.str(), exp == os2.str());
            ASSERTV(LINE, exp == Ordering::toAscii(VALUE));
        }

      } break;
      case 2: {
        // --------------------------------------------------------------------
        // PRIMARY MANIPULATORS AND CONSTRUCTORS
        //
        // Concerns:
        // 1. Each constructor creates an empty table with the requested
        //    policy, functors, bucket count, and allocator; only the
        //    `capacity` constructor allocates, and only when `capacity > 0`.
        //
        // 2. `insert` appends new keys, ignores existing keys, returns the
        //    correct iterator and flag, allocates only from the object
        //    allocator, and provides the strong guarantee.
        //
        // 3. `clear` destroys every entry, releases its memory, and keeps
        //    the buckets.
        //
        // 4. The destructor releases all memory.
        //
        // 5. The above hold for many element types (`bsltf`).
        //
        // Plan:
        // 1. Construct with each constructor and check the attributes and
        //    allocator usage.  (C-1)
        //
        // 2. Run `TestDriver::testPrimary` for many `bsltf` types: it
        //    inserts under exception injection, checks the order against a
        //    model, erases, clears, and checks allocator usage.  (C-2..5)
        //
        // Testing:
        //   LinkedHashTable();
        //   LinkedHashTable(const allocator_type& allocator);
        //   LinkedHashTable(Enum, size_t, const HASH&, const EQUAL&, a = {});
        //   ~LinkedHashTable();
        //   void clear();
        //   pair<iterator, bool> insert(const ENTRY&);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "PRIMARY MANIPULATORS AND CONSTRUCTORS" << endl
                          << "=====================================" << endl;

        {
            bslma::TestAllocator         oa("object", veryVeryVeryVerbose);
            bslma::TestAllocator         da("default", veryVeryVeryVerbose);
            bslma::DefaultAllocatorGuard dag(&da);

            {
                Obj mX;  const Obj& X = mX;
                ASSERT(&da == X.get_allocator());
                ASSERT(0 == X.size());
                ASSERT(0 == X.bucket_count());
                ASSERT(Ordering::e_INSERTION_ORDER == X.orderingPolicy());
                ASSERT(0 == da.numBlocksTotal());
            }
            {
                Obj mX(&oa);  const Obj& X = mX;
                ASSERT(&oa == X.get_allocator());
                ASSERT(0 == oa.numBlocksTotal());
            }
            {
                Obj        mX(Ordering::e_WRITE_ORDER,
                              0,
                              bsl::hash<int>(),
                              bsl::equal_to<int>(),
                              &oa);
                const Obj& X = mX;
                ASSERT(0 == oa.numBlocksTotal());
                ASSERT(0 == X.bucket_count());
                ASSERT(Ordering::e_WRITE_ORDER == X.orderingPolicy());
            }
            {
                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    Obj        mX(Ordering::e_ACCESS_ORDER,
                                  9,
                                  bsl::hash<int>(),
                                  bsl::equal_to<int>(),
                                  &oa);
                    const Obj& X = mX;
                    ASSERT(16 == X.bucket_count());
                    ASSERT(1 == oa.numBlocksInUse());
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            }
            ASSERT(0 == oa.numBlocksInUse());

            {
                Obj mX(&oa);  const Obj& X = mX;
                for (int i = 0; i < 10; ++i) {
                    BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                        ASSERTV(i, static_cast<bsl::size_t>(i) == X.size());
                        bsl::pair<Obj::iterator, bool> rc = mX.insert(i);
                        ASSERTV(i, rc.second);
                        ASSERTV(i, i == *rc.first);
                    } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                    bslma::TestAllocatorMonitor    oam(&oa);
                    bsl::pair<Obj::iterator, bool> rc = mX.insert(i);
                    ASSERTV(i, !rc.second);
                    ASSERTV(i, i == *rc.first);
                    ASSERTV(i, oam.isTotalSame());
                }

                const bsl::size_t B = X.bucket_count();
                mX.clear();
                ASSERT(0 == X.size());
                ASSERT(B == X.bucket_count());
                ASSERT(1 == oa.numBlocksInUse());
                ASSERT(X.begin() == X.end());

                mX.insert(3);
                ASSERT(1 == X.size());
            }
            ASSERT(0 == oa.numBlocksInUse());
            ASSERT(0 == da.numBlocksTotal());
        }

        if (verbose) cout << "Running over `bsltf` types." << endl;

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(
                                    TestDriver,
                               testPrimary,
                               BSLTF_TEMPLATETESTFACILITY_TEST_TYPES_REGULAR);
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
        // 1. Create a table, insert, look up, reorder, erase, copy, and
        //    compare.  (C-1)
        //
        // Testing:
        //   BREATHING TEST
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "BREATHING TEST" << endl
                          << "==============" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        Obj        mX(Ordering::e_ACCESS_ORDER,
                      0,
                      bsl::hash<int>(),
                      bsl::equal_to<int>(),
                      &oa);
        const Obj& X = mX;

        for (int i = 0; i < 100; ++i) {
            ASSERT(mX.insert(i).second);
        }
        ASSERT(100 == X.size());
        ASSERT(0 == *X.begin());

        mX.recordAccess(mX.find(0));
        ASSERT(1 == *X.begin());
        ASSERT(0 == *--X.end());

        ASSERT(1 == mX.erase(50));
        ASSERT(X.end() == X.find(50));

        Obj mY(X, &oa);  const Obj& Y = mY;
        ASSERT(X == Y);

        mY.moveToFront(mY.find(0));
        ASSERT(X != Y);

        mX.clear();
        ASSERT(0 == X.size());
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
