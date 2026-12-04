// bdlc_indexmap_table.t.cpp                                          -*-C++-*-
#include <bdlc_indexmap_table.h>

#include <bslim_testutil.h>

#include <bslma_default.h>
#include <bslma_defaultallocatorguard.h>
#include <bslma_destructorproctor.h>
#include <bslma_mallocfreeallocator.h>
#include <bslma_testallocator.h>
#include <bslma_testallocatormonitor.h>
#include <bslma_usesbslmaallocator.h>

#include <bslmf_assert.h>
#include <bslmf_isbitwisemoveable.h>
#include <bslmf_movableref.h>

#include <bsls_asserttest.h>
#include <bsls_objectbuffer.h>
#include <bsls_types.h>

#include <bsltf_alloctesttype.h>
#include <bsltf_movablealloctesttype.h>
#include <bsltf_moveonlyalloctesttype.h>
#include <bsltf_templatetestfacility.h>

#include <bsl_algorithm.h>
#include <bsl_cstdlib.h>
#include <bsl_cstring.h>
#include <bsl_functional.h>
#include <bsl_iostream.h>
#include <bsl_stdexcept.h>
#include <bsl_string.h>
#include <bsl_vector.h>

using namespace BloombergLP;
using namespace bsl;

// ============================================================================
//                             TEST PLAN
// ----------------------------------------------------------------------------
//                              Overview
//                              --------
// The component under test is the implementation of `bdlc::IndexMap` and
// `bdlc::IndexSet`: a dense array of entries, in insertion order, indexed by
// an open-addressed table of slots storing entry positions.  The concerns
// are that the slots and the dense array stay consistent (as verified by
// `isConsistent`, which is itself tested) through every manipulator, that the
// order of the entries is exactly as documented, that all memory comes from
// the object allocator, and that the documented exception guarantees hold.
// The order is checked against a reference sequence (a string of entry
// identifiers) after every operation.
//
// The private manipulators and accessors are tested through the public
// manipulators that use them; the case that covers each one is listed below.
//
// Primary Manipulators:
//  - `insertNew(ENTRY *, size_t)`
//  - `clear`
//
// Basic Accessors:
//  - `begin`, `end`, `size`, `findIndex`, `hashValueAt`, `isConsistent`
//
// Global Concerns:
//  - No memory is ever allocated from the global or default allocator.
//  - Injected exceptions are safely propagated during memory allocation.
//  - Precondition violations are detected in appropriate build modes.
// ----------------------------------------------------------------------------
// PRIVATE CLASSES
// [ 9] HoleProctor(IndexMap_Table *, size_t, size_t);
// [ 9] ~HoleProctor();
// [ 9] void HoleProctor::release();
// [ 9] void HoleProctor::setHole(size_t, size_t);
// [ 4] explicit ResetProctor(IndexMap_Table *);
// [ 4] ~ResetProctor();
// [ 4] void ResetProctor::release();
// [ 8] IndexComparator(const ENTRY *, COMPARATOR *);
// [ 8] bool IndexComparator::operator()(size_t, size_t) const;
// [ 8] bool KeyLess::operator()(const ENTRY&, const ENTRY&) const;
//
// PRIVATE CLASS METHODS
// [ 6] static size_t maxLoad(size_t);
// [ 6] static size_t numSlotsFor(size_t);
//
// PRIVATE MANIPULATORS
// [ 9] void abandon(size_t, size_t);
// [ 7] void eraseSlot(size_t);
// [ 6] void growEntries(size_t);
// [ 2] void insertSlot(size_t, size_t);
// [ 8] void permute(size_t *);
// [ 6] void prepareForInsert();
// [ 6] void rebuildSlots();
// [ 6] void resizeSlots(size_t);
//
// PRIVATE ACCESSORS
// [ 3] size_t findSlot(const KEY&, size_t) const;
// [ 7] size_t findSlotOfIndex(size_t, size_t) const;
//
// CREATORS
// [ 2] IndexMap_Table(size_t, const HASH&, const EQUAL&, const A& = {});
// [ 4] IndexMap_Table(const IndexMap_Table&, const A& = {});
// [ 5] IndexMap_Table(MovableRef<IndexMap_Table>);
// [ 5] IndexMap_Table(MovableRef<IndexMap_Table>, const A&);
// [ 2] ~IndexMap_Table();
//
// MANIPULATORS
// [ 4] IndexMap_Table& operator=(const IndexMap_Table&);
// [ 5] IndexMap_Table& operator=(MovableRef<IndexMap_Table>);
// [ 3] ENTRY *begin();
// [ 2] void clear();
// [ 3] ENTRY *end();
// [ 2] void insertNew(ENTRY *, size_t);
// [ 6] void reserve(size_t);
// [ 2] void reset();
// [ 7] void shiftRemove(size_t, size_t);
// [ 8] void sortBy(COMPARATOR);
// [ 8] void sortByKey();
// [ 5] void swap(IndexMap_Table&);
// [ 8] void swapIndices(size_t, size_t);
// [ 7] void swapRemove(size_t);
// [ 7] void truncate(size_t);
//
// ACCESSORS
// [ 3] const ENTRY *begin() const;
// [ 6] size_t capacity() const;
// [ 3] const ENTRY *end() const;
// [ 3] size_t findIndex(const KEY&) const;
// [ 3] size_t findIndex(const KEY&, size_t) const;
// [ 3] size_t hashOf(const KEY&) const;
// [ 3] HASH hash_function() const;
// [ 3] size_t hashValueAt(size_t) const;
// [ 3] bool isConsistent() const;
// [ 3] EQUAL key_eq() const;
// [ 7] size_t numErasedSlots() const;
// [ 6] size_t numSlots() const;
// [ 3] size_t size() const;
// [ 3] allocator_type get_allocator() const;
// ----------------------------------------------------------------------------
// [ 1] BREATHING TEST
// [10] CONCERN: random operations agree with a reference model
// [11] CONCERN: move-only entries are supported
// [12] CONCERN: the type has the expected traits
// [13] CONCERN: precondition violations are detected
// [14] USAGE EXAMPLE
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
typedef bsls::Types::Uint64         Uint64;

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
/// the identifier of the object.  If constructed in "constant" mode, every
/// key has the same hash value (the seed), so as to force collisions.
template <class KEY>
class TestHash {

    // DATA
    bsl::size_t d_seed;      // added to the hash value
    bool        d_constant;  // `true` if every key hashes to `d_seed`

  public:
    // CREATORS

    /// Create a hash functor having the optionally specified `seed`, which
    /// returns `seed` for every key if the optionally specified `constant`
    /// is `true`.
    explicit TestHash(bsl::size_t seed = 0, bool constant = false)
    : d_seed(seed)
    , d_constant(constant)
    {
    }

    // ACCESSORS

    /// Return a hash value for the specified `key`.
    bsl::size_t operator()(const KEY& key) const
    {
        if (d_constant) {
            return d_seed;                                            // RETURN
        }
        const Uint64 h = static_cast<Uint64>(TTF::getIdentifier(key) + 1)
                                                      * 0x9E3779B97F4A7C15ULL;
        return static_cast<bsl::size_t>(h ^ (h >> 29)) + d_seed;
    }

    /// Return the seed of this functor.
    bsl::size_t seed() const
    {
        return d_seed;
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

                            // ===================
                            // struct IdentityUtil
                            // ===================

/// This utility provides the `key` function required of `ENTRY_UTIL` for
/// tables whose entries are their own keys.
struct IdentityUtil {

    // CLASS METHODS

    /// Return the specified `entry`.
    template <class TYPE>
    static const TYPE& key(const TYPE& entry)
    {
        return entry;
    }
};

                              // ==============
                              // struct IdLess
                              // ==============

/// This class provides a comparator ordering `bsltf` test objects by
/// identifier, ascending or descending, or by identifier modulo 3 (so that
/// many objects are equivalent).
template <class TYPE>
struct IdLess {

    // DATA
    int d_mode;  // 0: ascending, 1: descending, 2: identifier modulo 3

    // CREATORS

    /// Create a comparator having the optionally specified `mode`.
    explicit IdLess(int mode = 0)
    : d_mode(mode)
    {
    }

    // ACCESSORS

    /// Return `true` if the specified `lhs` is ordered before the specified
    /// `rhs`, and `false` otherwise.
    bool operator()(const TYPE& lhs, const TYPE& rhs) const
    {
        const int l = TTF::getIdentifier(lhs);
        const int r = TTF::getIdentifier(rhs);

        switch (d_mode) {
          case 0: return l < r;                                       // RETURN
          case 1: return r < l;                                       // RETURN
          default: return l % 3 < r % 3;                              // RETURN
        }
    }
};

                       // =============================
                       // function templates for tables
                       // =============================

/// Return a string holding, in order, the characters whose codes are the
/// identifiers of the entries of the specified `table`.
template <class OBJ>
bsl::string idsOf(const OBJ& table)
{
    bsl::string result(scratchAllocator());
    for (bsl::size_t i = 0; i < table.size(); ++i) {
        result.push_back(static_cast<char>(
                                       TTF::getIdentifier(table.begin()[i])));
    }
    return result;
}

/// Return `true` if the specified `table` is consistent, as reported by
/// `isConsistent` and as observed through `findIndex`, and `false`
/// otherwise.
template <class OBJ>
bool verify(const OBJ& table)
{
    if (!table.isConsistent()) {
        return false;                                                 // RETURN
    }
    if (table.end() - table.begin() !=
                                static_cast<bsl::ptrdiff_t>(table.size())) {
        return false;                                                 // RETURN
    }
    for (bsl::size_t i = 0; i < table.size(); ++i) {
        if (table.findIndex(table.begin()[i]) != i
         || table.hashValueAt(i) != table.hashOf(table.begin()[i])) {
            return false;                                             // RETURN
        }
    }
    return true;
}

/// Append to the specified `table` an entry having the specified `id`,
/// created using the allocator of `table`, unless an entry having that
/// identifier is already present.  Return `true` if an entry was appended,
/// and `false` otherwise.  If an exception is thrown, `table` is unchanged.
template <class OBJ, class TYPE>
bool insertId(OBJ *table, int id)
{
    bsls::ObjectBuffer<TYPE> buffer;
    TTF::emplace(buffer.address(), id, table->get_allocator().mechanism());
    bslma::DestructorProctor<TYPE> proctor(buffer.address());

    const bsl::size_t hashValue = table->hashOf(buffer.object());
    if (table->findIndex(buffer.object(), hashValue) != table->size()) {
        return false;                                                 // RETURN
    }

    table->insertNew(buffer.address(), hashValue);
    proctor.release();
    return true;
}

/// Append to the specified `table` an entry for each character of the
/// specified `spec` (whose code is the identifier), and return a reference
/// to `table`.  A `~` character calls `clear`.
template <class OBJ, class TYPE>
OBJ& gg(OBJ *table, const char *spec)
{
    for (; *spec; ++spec) {
        if ('~' == *spec) {
            table->clear();
        }
        else {
            insertId<OBJ, TYPE>(table, *spec);
        }
    }
    return *table;
}

/// Return `true` if the specified `ids` has no repeated character and each
/// of its characters occurs in the specified `original`, and `false`
/// otherwise.
bool isSubsetOf(const bsl::string& ids, const char *original)
{
    for (bsl::size_t i = 0; i < ids.size(); ++i) {
        if (0 == strchr(original, ids[i])
         || ids.find(ids[i], i + 1) != bsl::string::npos) {
            return false;                                             // RETURN
        }
    }
    return true;
}

/// Return `true` if the specified `prefix` is a prefix of the specified
/// `str`, and `false` otherwise.
bool isPrefixOf(const bsl::string& prefix, const char *str)
{
    return 0 == strncmp(prefix.c_str(), str, prefix.size())
        && prefix.size() <= strlen(str);
}

                            // ==================
                            // class TwoGroupHash
                            // ==================

/// This class provides a hash functor on `int` that maps the values below
/// 10000 to the first group of slots of a table and the others to the last
/// group.
struct TwoGroupHash {

    // ACCESSORS

    /// Return the hash value of the specified `key`.
    bsl::size_t operator()(int key) const
    {
        return key < 10000 ? static_cast<bsl::size_t>(key & 0x7F)
                           : ~static_cast<bsl::size_t>(key & 0x7F);
    }
};

// ============================================================================
//                          TEST DRIVER TEMPLATE
// ----------------------------------------------------------------------------

/// This class template provides the test cases that are run over many entry
/// types.  The table under test stores entries of the (template parameter)
/// type `TYPE`, which are their own keys.
template <class TYPE>
struct TestDriver {

    // TYPES
    typedef bdlc::IndexMap_Table<TYPE,
                                 TYPE,
                                 IdentityUtil,
                                 TestHash<TYPE>,
                                 TestEqual<TYPE> > Obj;

    // CONSTANTS

    /// `true` if moving a `TYPE` object can allocate memory (and so throw).
    static const bool k_MOVE_MAY_ALLOCATE =
                                    !bslmf::IsBitwiseMoveable<TYPE>::value
                                 && bslma::UsesBslmaAllocator<TYPE>::value;

    // TEST CASES

    /// Test the value constructor, `insertNew`, `clear`, and `reset`.
    static void testCase2();

    /// Test the basic accessors.
    static void testCase3();

    /// Test copy construction and copy assignment.
    static void testCase4();

    /// Test move construction, move assignment, and `swap`.
    static void testCase5();

    /// Test removal.
    static void testCase7();

    /// Test reordering.
    static void testCase8();

    /// Test the exception safety of the relocating manipulators.
    static void testCase9();

    /// Test random operations against a reference model.
    static void testCase10();
};

static const char *const SPECS[] = {
    "",
    "A",
    "AB",
    "BA",
    "ABC",
    "CAB",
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

    if (verbose) printf("\tTesting the value constructor.\n");
    {
        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        {
            Obj mX(0, TestHash<TYPE>(3), TestEqual<TYPE>(4));
            ASSERT(&da == mX.get_allocator().mechanism());
            ASSERT(0   == mX.size());
            ASSERT(0   == mX.capacity());
            ASSERT(0   == mX.numSlots());
            ASSERT(3   == mX.hash_function().seed());
            ASSERT(4   == mX.key_eq().id());
            ASSERT(0   == da.numBlocksTotal());
            ASSERT(mX.isConsistent());
        }
        {
            Obj mX(0, TestHash<TYPE>(), TestEqual<TYPE>(), &oa);
            ASSERT(&oa == mX.get_allocator().mechanism());
            ASSERT(0   == oa.numBlocksTotal());
        }
        for (bsl::size_t cap = 1; cap < 200; cap += 13) {
            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                Obj mX(cap, TestHash<TYPE>(), TestEqual<TYPE>(), &oa);
                ASSERTV(cap, cap <= mX.capacity());
                ASSERTV(cap, 0   == mX.size());
                ASSERTV(cap, mX.isConsistent());
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            ASSERTV(cap, 0 == oa.numBlocksInUse());
        }
    }

    if (verbose) printf("\tTesting `insertNew`, `clear`, and `reset`.\n");

    for (int ti = 0; ti < NUM_SPECS; ++ti) {
        const char *const SPEC   = SPECS[ti];
        const bsl::size_t LENGTH = strlen(SPEC);

        for (int constant = 0; constant < 2; ++constant) {
            bslma::TestAllocator oa("object", veryVeryVeryVerbose);

            const TestHash<TYPE> HASH(7, constant);

            Obj        mX(0, HASH, TestEqual<TYPE>(), &oa);
            const Obj& X = mX;

            for (bsl::size_t i = 0; i < LENGTH; ++i) {
                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    // `insertId` guarantees the entry it creates is
                    // destroyed if `insertNew` throws.

                    const bsl::string before = idsOf(X);

                    try {
                        ASSERTV(ti, i, (insertId<Obj, TYPE>(&mX,
                                                           SPEC[i])));
                    }
                    catch (...) {
                        ASSERTV(ti, i, before == idsOf(X));
                        ASSERTV(ti, i, verify(X));
                        throw;
                    }
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                ASSERTV(ti, i, i + 1 == X.size());
                ASSERTV(ti, i, verify(X));
                ASSERTV(ti, i, SPEC[i] == TTF::getIdentifier(X.end()[-1]));
            }
            ASSERTV(ti, SPEC == idsOf(X));

            // `clear` retains memory.

            const bsl::size_t CAP   = X.capacity();
            const bsl::size_t SLOTS = X.numSlots();
            {
                bslma::TestAllocatorMonitor oam(&oa);
                mX.clear();
                ASSERTV(ti, 0     == X.size());
                ASSERTV(ti, CAP   == X.capacity());
                ASSERTV(ti, SLOTS == X.numSlots());
                ASSERTV(ti, 0     == X.numErasedSlots());
                ASSERTV(ti, verify(X));
                ASSERTV(ti, oam.isTotalSame());
            }

            gg<Obj, TYPE>(&mX, SPEC);
            ASSERTV(ti, SPEC == idsOf(X));
            ASSERTV(ti, verify(X));

            // `reset` releases memory.

            mX.reset();
            ASSERTV(ti, 0 == X.size());
            ASSERTV(ti, 0 == X.capacity());
            ASSERTV(ti, 0 == X.numSlots());
            ASSERTV(ti, 0 == oa.numBlocksInUse());
            ASSERTV(ti, verify(X));

            gg<Obj, TYPE>(&mX, SPEC);
            ASSERTV(ti, SPEC == idsOf(X));
        }
    }

    if (verbose) printf("\tTesting the destructor.\n");
    {
        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        {
            Obj mX(0, TestHash<TYPE>(), TestEqual<TYPE>(), &oa);
            gg<Obj, TYPE>(&mX, SPECS[NUM_SPECS - 1]);
            ASSERT(0 < oa.numBlocksInUse());
        }
        ASSERT(0 == oa.numBlocksInUse());
    }
    ASSERT(0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase3()
{
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);
    bslma::TestAllocator         sa("scratch", veryVeryVeryVerbose);
    bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);

    for (int ti = 0; ti < NUM_SPECS; ++ti) {
        const char *const SPEC   = SPECS[ti];
        const bsl::size_t LENGTH = strlen(SPEC);

        for (int constant = 0; constant < 2; ++constant) {
            const TestHash<TYPE> HASH(5, constant);

            Obj        mX(0, HASH, TestEqual<TYPE>(6), &oa);
            const Obj& X = gg<Obj, TYPE>(&mX, SPEC);

            bslma::TestAllocatorMonitor oam(&oa);

            ASSERTV(ti, LENGTH == X.size());
            ASSERTV(ti, X.begin() == mX.begin());
            ASSERTV(ti, X.end()   == mX.end());
            ASSERTV(ti, X.begin() + LENGTH == X.end());
            ASSERTV(ti, 5 == X.hash_function().seed());
            ASSERTV(ti, 6 == X.key_eq().id());
            ASSERTV(ti, &oa == X.get_allocator().mechanism());
            ASSERTV(ti, X.isConsistent());

            for (bsl::size_t i = 0; i < LENGTH; ++i) {
                bsls::ObjectBuffer<TYPE> key;
                TTF::emplace(key.address(), SPEC[i], &sa);
                bslma::DestructorProctor<TYPE> proctor(key.address());

                const bsl::size_t h = X.hashOf(key.object());
                ASSERTV(ti, i, h == HASH(key.object()));
                ASSERTV(ti, i, h == X.hashValueAt(i));
                ASSERTV(ti, i, i == X.findIndex(key.object()));
                ASSERTV(ti, i, i == X.findIndex(key.object(), h));
                ASSERTV(ti, i, SPEC[i] == TTF::getIdentifier(X.begin()[i]));
            }

            // Absent keys (including all keys of an empty table) are not
            // found.

            for (char c = '0'; c <= '9'; ++c) {
                bsls::ObjectBuffer<TYPE> key;
                TTF::emplace(key.address(), c, &sa);
                bslma::DestructorProctor<TYPE> proctor(key.address());

                ASSERTV(ti, c, LENGTH == X.findIndex(key.object()));
                ASSERTV(ti, c, LENGTH == X.findIndex(key.object(),
                                                    X.hashOf(key.object())));
            }
            ASSERTV(ti, oam.isTotalSame());
        }
    }
    ASSERT(0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase4()
{
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);
    bslma::TestAllocator         sa("scratch", veryVeryVeryVerbose);

    for (int ti = 0; ti < NUM_SPECS; ++ti) {
        const char *const SPEC1 = SPECS[ti];

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other",  veryVeryVeryVerbose);

        Obj        mX(0, TestHash<TYPE>(3), TestEqual<TYPE>(4), &oa);
        const Obj& X = gg<Obj, TYPE>(&mX, SPEC1);

        // Copy construction (the `ResetProctor` releases partial copies).

        {
            const Obj Y(X);
            ASSERTV(ti, SPEC1 == idsOf(Y));
            ASSERTV(ti, &da == Y.get_allocator().mechanism());
        }
        {
            bslma::TestAllocatorMonitor oam(&oa);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(za) {
                const Obj Y(X, &za);
                ASSERTV(ti, SPEC1 == idsOf(Y));
                ASSERTV(ti, 3 == Y.hash_function().seed());
                ASSERTV(ti, 4 == Y.key_eq().id());
                ASSERTV(ti, &za == Y.get_allocator().mechanism());
                ASSERTV(ti, verify(Y));
                for (bsl::size_t i = 0; i < Y.size(); ++i) {
                    ASSERTV(ti, i, X.hashValueAt(i) == Y.hashValueAt(i));
                }
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(ti, 0 == za.numBlocksInUse());
            ASSERTV(ti, oam.isTotalSame());
        }

        // Copy assignment (strong guarantee) and self-assignment.

        for (int tj = 0; tj < NUM_SPECS; ++tj) {
            const char *const SPEC2 = SPECS[tj];

            Obj        mZ(0, TestHash<TYPE>(9), TestEqual<TYPE>(8), &za);
            const Obj& Z = gg<Obj, TYPE>(&mZ, SPEC2);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(za) {
                const bsl::string before = idsOf(Z);
                try {
                    Obj *mR = &(mZ = X);
                    ASSERTV(ti, tj, mR == &mZ);
                }
                catch (...) {
                    ASSERTV(ti, tj, before == idsOf(Z));
                    ASSERTV(ti, tj, 9 == Z.hash_function().seed());
                    ASSERTV(ti, tj, verify(Z));
                    throw;
                }
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(ti, tj, SPEC1 == idsOf(Z));
            ASSERTV(ti, tj, 3 == Z.hash_function().seed());
            ASSERTV(ti, tj, 4 == Z.key_eq().id());
            ASSERTV(ti, tj, &za == Z.get_allocator().mechanism());
            ASSERTV(ti, tj, verify(Z));
            ASSERTV(ti, tj, SPEC1 == idsOf(X));

            bslma::TestAllocatorMonitor zam(&za);
            mZ = Z;
            ASSERTV(ti, tj, SPEC1 == idsOf(Z));
            ASSERTV(ti, tj, zam.isTotalSame());
        }
        ASSERTV(ti, 0 == za.numBlocksInUse());
    }
    // Only the copies created without an allocator use the default
    // allocator.

    ASSERT(0 == da.numBlocksInUse());
}

template <class TYPE>
void TestDriver<TYPE>::testCase5()
{
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);
    bslma::TestAllocator         sa("scratch", veryVeryVeryVerbose);

    for (int ti = 0; ti < NUM_SPECS; ++ti) {
        const char *const SPEC = SPECS[ti];

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other",  veryVeryVeryVerbose);

        if (veryVerbose) printf("\t\tMove construction.\n");
        {
            Obj mX(0, TestHash<TYPE>(5), TestEqual<TYPE>(6), &oa);
            gg<Obj, TYPE>(&mX, SPEC);

            bslma::TestAllocatorMonitor oam(&oa);

            Obj mY(bslmf::MovableRefUtil::move(mX));
            ASSERTV(ti, SPEC == idsOf(mY));
            ASSERTV(ti, &oa == mY.get_allocator().mechanism());
            ASSERTV(ti, 5 == mY.hash_function().seed());
            ASSERTV(ti, 6 == mY.key_eq().id());
            ASSERTV(ti, verify(mY));
            ASSERTV(ti, 0 == mX.size());
            ASSERTV(ti, 0 == mX.capacity());
            ASSERTV(ti, verify(mX));
            ASSERTV(ti, oam.isTotalSame());

            // The moved-from table is usable.

            gg<Obj, TYPE>(&mX, SPEC);
            ASSERTV(ti, SPEC == idsOf(mX));
        }

        if (veryVerbose) printf("\t\tExtended move, same allocator.\n");
        {
            Obj mX(0, TestHash<TYPE>(5), TestEqual<TYPE>(6), &oa);
            gg<Obj, TYPE>(&mX, SPEC);

            bslma::TestAllocatorMonitor oam(&oa);

            Obj mY(bslmf::MovableRefUtil::move(mX), &oa);
            ASSERTV(ti, SPEC == idsOf(mY));
            ASSERTV(ti, 0 == mX.size());
            ASSERTV(ti, verify(mY));
            ASSERTV(ti, oam.isTotalSame());
        }

        if (veryVerbose) printf("\t\tExtended move, other allocator.\n");
        {
            Obj mX(0, TestHash<TYPE>(5), TestEqual<TYPE>(6), &oa);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(za) {
                if (idsOf(mX) != SPEC) {
                    mX.clear();
                    gg<Obj, TYPE>(&mX, SPEC);
                }

                try {
                    Obj mY(bslmf::MovableRefUtil::move(mX), &za);

                    ASSERTV(ti, SPEC == idsOf(mY));
                    ASSERTV(ti, &za == mY.get_allocator().mechanism());
                    ASSERTV(ti, 5 == mY.hash_function().seed());
                    ASSERTV(ti, verify(mY));
                }
                catch (...) {
                    // The source is left empty and its memory released.

                    ASSERTV(ti, 0 == mX.size());
                    ASSERTV(ti, 0 == mX.capacity());
                    ASSERTV(ti, verify(mX));
                    throw;
                }
                ASSERTV(ti, 0 == mX.size());
                ASSERTV(ti, verify(mX));
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            ASSERTV(ti, 0 == za.numBlocksInUse());
        }

        if (veryVerbose) printf("\t\tMove assignment.\n");
        for (int tj = 0; tj < NUM_SPECS; ++tj) {
            const char *const SPEC2 = SPECS[tj];

            {
                // Same allocator: the contents are moved.

                Obj mX(0, TestHash<TYPE>(1), TestEqual<TYPE>(1), &oa);
                Obj mY(0, TestHash<TYPE>(2), TestEqual<TYPE>(2), &oa);
                gg<Obj, TYPE>(&mX, SPEC);
                gg<Obj, TYPE>(&mY, SPEC2);

                bslma::TestAllocatorMonitor oam(&oa);

                Obj *mR = &(mY = bslmf::MovableRefUtil::move(mX));
                ASSERTV(ti, tj, mR == &mY);
                ASSERTV(ti, tj, SPEC == idsOf(mY));
                ASSERTV(ti, tj, 1 == mY.hash_function().seed());
                ASSERTV(ti, tj, 0 == mX.size());
                ASSERTV(ti, tj, verify(mX));
                ASSERTV(ti, tj, verify(mY));
                ASSERTV(ti, tj, oam.isInUseSame() || oam.isInUseDown());
                ASSERTV(ti, tj, 0 == oam.numBlocksTotalChange());

                // Self-move-assignment (aliasing) has no effect.

                mY = bslmf::MovableRefUtil::move(mY);
                ASSERTV(ti, tj, SPEC == idsOf(mY));
            }
            {
                // Different allocators: each entry is moved; the target is
                // unchanged and the source left empty if an exception is
                // thrown.

                Obj mX(0, TestHash<TYPE>(1), TestEqual<TYPE>(1), &oa);
                Obj mY(0, TestHash<TYPE>(2), TestEqual<TYPE>(2), &za);
                gg<Obj, TYPE>(&mY, SPEC2);

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(za) {
                    if (idsOf(mX) != SPEC) {
                        mX.clear();
                        gg<Obj, TYPE>(&mX, SPEC);
                    }

                    try {
                        mY = bslmf::MovableRefUtil::move(mX);
                    }
                    catch (...) {
                        ASSERTV(ti, tj, SPEC2 == idsOf(mY));
                        ASSERTV(ti, tj, 2 == mY.hash_function().seed());
                        ASSERTV(ti, tj, verify(mY));
                        ASSERTV(ti, tj, 0 == mX.size());
                        ASSERTV(ti, tj, verify(mX));
                        throw;
                    }
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                ASSERTV(ti, tj, SPEC == idsOf(mY));
                ASSERTV(ti, tj, &za == mY.get_allocator().mechanism());
                ASSERTV(ti, tj, 1 == mY.hash_function().seed());
                ASSERTV(ti, tj, 0 == mX.size());
                ASSERTV(ti, tj, verify(mY));
            }
            ASSERTV(ti, tj, 0 == za.numBlocksInUse());
        }

        if (veryVerbose) printf("\t\tSwap.\n");
        for (int tj = 0; tj < NUM_SPECS; ++tj) {
            const char *const SPEC2 = SPECS[tj];

            Obj mX(0, TestHash<TYPE>(1), TestEqual<TYPE>(1), &oa);
            Obj mY(0, TestHash<TYPE>(2), TestEqual<TYPE>(2), &oa);
            gg<Obj, TYPE>(&mX, SPEC);
            gg<Obj, TYPE>(&mY, SPEC2);

            bslma::TestAllocatorMonitor oam(&oa);

            mX.swap(mY);
            ASSERTV(ti, tj, SPEC2 == idsOf(mX));
            ASSERTV(ti, tj, SPEC  == idsOf(mY));
            ASSERTV(ti, tj, 2 == mX.hash_function().seed());
            ASSERTV(ti, tj, 2 == mX.key_eq().id());
            ASSERTV(ti, tj, 1 == mY.hash_function().seed());
            ASSERTV(ti, tj, verify(mX));
            ASSERTV(ti, tj, verify(mY));

            // Self-swap (aliasing) has no effect.

            mX.swap(mX);
            ASSERTV(ti, tj, SPEC2 == idsOf(mX));
            ASSERTV(ti, tj, verify(mX));
            ASSERTV(ti, tj, oam.isTotalSame());
        }
        ASSERTV(ti, 0 == oa.numBlocksInUse());
    }
    ASSERT(0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase7()
{
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);
    bslma::TestAllocator         sa("scratch", veryVeryVeryVerbose);

    const char *const SPEC = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrst";
    const int         LEN  = static_cast<int>(strlen(SPEC));

    for (int constant = 0; constant < 2; ++constant) {
        if (veryVerbose) printf("\t\t`swapRemove`.\n");

        for (int len = 0; len <= LEN; len += (len < 6 ? 1 : 7)) {
            const bsl::string INIT(SPEC, len, scratchAllocator());

            for (int index = 0; index < len; ++index) {
                bslma::TestAllocator oa("object", veryVeryVeryVerbose);

                Obj mX(0, TestHash<TYPE>(1, constant), TestEqual<TYPE>(), &oa);
                gg<Obj, TYPE>(&mX, INIT.c_str());

                bsl::string expected(INIT, scratchAllocator());
                expected[index] = expected[len - 1];
                expected.resize(len - 1);

                bslma::TestAllocatorMonitor oam(&oa);

                mX.swapRemove(index);

                ASSERTV(len, index, expected == idsOf(mX));
                ASSERTV(len, index, verify(mX));
                ASSERTV(len, index, k_MOVE_MAY_ALLOCATE || oam.isTotalSame());

                // The removed key can be inserted again, at the end.

                insertId<Obj, TYPE>(&mX, INIT[index]);
                ASSERTV(len, index, INIT[index] == idsOf(mX)[len - 1]);
                ASSERTV(len, index, verify(mX));
            }
        }

        if (veryVerbose) printf("\t\t`shiftRemove`.\n");

        for (int len = 0; len <= LEN; len += (len < 6 ? 1 : 9)) {
            const bsl::string INIT(SPEC, len, scratchAllocator());

            for (int first = 0; first <= len; ++first) {
                for (int last = first; last <= len; ++last) {
                    bslma::TestAllocator oa("object", veryVeryVeryVerbose);

                    Obj mX(0,
                           TestHash<TYPE>(1, constant),
                           TestEqual<TYPE>(),
                           &oa);
                    gg<Obj, TYPE>(&mX, INIT.c_str());

                    bsl::string expected(INIT, scratchAllocator());
                    expected.erase(first, last - first);

                    bslma::TestAllocatorMonitor oam(&oa);

                    mX.shiftRemove(first, last);

                    ASSERTV(len, first, last, expected == idsOf(mX));
                    ASSERTV(len, first, last, verify(mX));
                    ASSERTV(len, first, last,
                            k_MOVE_MAY_ALLOCATE || oam.isTotalSame());
                }
            }
        }

        if (veryVerbose) printf("\t\t`truncate`.\n");

        for (int len = 0; len <= LEN; len += 5) {
            const bsl::string INIT(SPEC, len, scratchAllocator());

            for (int n = 0; n <= len + 2; ++n) {
                bslma::TestAllocator oa("object", veryVeryVeryVerbose);

                Obj mX(0, TestHash<TYPE>(1, constant), TestEqual<TYPE>(), &oa);
                gg<Obj, TYPE>(&mX, INIT.c_str());

                const bsl::size_t CAP = mX.capacity();

                bslma::TestAllocatorMonitor oam(&oa);

                mX.truncate(n);

                const int EXP = n < len ? n : len;
                ASSERTV(len, n, bsl::string(INIT, 0, EXP, scratchAllocator())
                                                             == idsOf(mX));
                ASSERTV(len, n, verify(mX));
                ASSERTV(len, n, CAP == mX.capacity());
                ASSERTV(len, n, oam.isTotalSame());

                gg<Obj, TYPE>(&mX, INIT.c_str());
                ASSERTV(len, n, INIT == idsOf(mX));
                ASSERTV(len, n, verify(mX));
            }
        }
    }

    if (verbose) printf("\tTesting erased and empty slots.\n");
    {
        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        // With distinct hash values in a large table, no group is ever
        // full, so removal marks slots empty rather than erased.

        Obj mX(1000, TestHash<TYPE>(), TestEqual<TYPE>(), &oa);
        gg<Obj, TYPE>(&mX, "ABCDEFGHIJ");
        mX.swapRemove(0);
        mX.shiftRemove(0, 2);
        mX.truncate(3);
        ASSERT(0 == mX.numErasedSlots());
        ASSERT(verify(mX));

        // With a constant hash value, the first group fills, and removing
        // one of its entries leaves an erased slot.

        Obj mY(0, TestHash<TYPE>(0, true), TestEqual<TYPE>(), &oa);
        gg<Obj, TYPE>(&mY, SPEC);
        ASSERT(0 == mY.numErasedSlots());

        mY.swapRemove(0);
        ASSERT(1 == mY.numErasedSlots());
        ASSERT(verify(mY));

        // Whether a removed slot is erased depends on its group, but the
        // number of erased slots never decreases on removal.

        mY.shiftRemove(0, 3);
        ASSERT(1 <= mY.numErasedSlots());
        ASSERT(4 >= mY.numErasedSlots());
        ASSERT(verify(mY));

        // `clear` resets the erased slots.

        mY.clear();
        ASSERT(0 == mY.numErasedSlots());
        ASSERT(verify(mY));
    }
    ASSERT(0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase8()
{
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);
    bslma::TestAllocator         sa("scratch", veryVeryVeryVerbose);

    if (verbose) printf("\tTesting `swapIndices`.\n");
    {
        const char *const SPEC = "ABCDEFGHIJ";
        const int         LEN  = static_cast<int>(strlen(SPEC));

        for (int constant = 0; constant < 2; ++constant) {
            for (int i = 0; i < LEN; ++i) {
                for (int j = 0; j < LEN; ++j) {
                    bslma::TestAllocator oa("object", veryVeryVeryVerbose);

                    Obj mX(0,
                           TestHash<TYPE>(1, constant),
                           TestEqual<TYPE>(),
                           &oa);
                    gg<Obj, TYPE>(&mX, SPEC);

                    bsl::string expected(SPEC, scratchAllocator());
                    using bsl::swap;
                    swap(expected[i], expected[j]);

                    bslma::TestAllocatorMonitor oam(&oa);

                    mX.swapIndices(i, j);

                    ASSERTV(i, j, expected == idsOf(mX));
                    ASSERTV(i, j, verify(mX));
                    ASSERTV(i, j, k_MOVE_MAY_ALLOCATE || oam.isTotalSame());
                }
            }
        }
    }

    if (verbose) printf("\tTesting `sortBy`.\n");
    {
        static const struct {
            int         d_line;   // source line
            const char *d_spec;   // initial value
            const char *d_asc;    // expected after ascending sort
            const char *d_mod3;   // expected after sorting by id % 3
        } DATA[] = {
            { L_, "",           "",           ""           },
            { L_, "A",          "A",          "A"          },
            { L_, "BA",         "AB",         "BA"         },
            { L_, "CBA",        "ABC",        "BCA"        },
            { L_, "JIHGFEDCBA", "ABCDEFGHIJ", "HEBIFCJGDA" },
            { L_, "zyxABCabcZ", "ABCZabcxyz", "xBcZyCazAb" },
        };
        const int NUM_DATA = static_cast<int>(sizeof DATA / sizeof *DATA);

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int         LINE = DATA[ti].d_line;
            const char *const SPEC = DATA[ti].d_spec;
            const char *const ASC  = DATA[ti].d_asc;
            const char *const MOD3 = DATA[ti].d_mod3;

            bsl::string desc(ASC, scratchAllocator());
            bsl::reverse(desc.begin(), desc.end());

            bslma::TestAllocator oa("object", veryVeryVeryVerbose);

            Obj mX(0, TestHash<TYPE>(), TestEqual<TYPE>(), &oa);
            gg<Obj, TYPE>(&mX, SPEC);

            mX.sortBy(IdLess<TYPE>(0));
            ASSERTV(LINE, ASC == idsOf(mX));
            ASSERTV(LINE, verify(mX));

            mX.sortBy(IdLess<TYPE>(1));
            ASSERTV(LINE, desc == idsOf(mX));
            ASSERTV(LINE, verify(mX));

            // Stability: equivalent entries keep their relative order.

            mX.clear();
            gg<Obj, TYPE>(&mX, SPEC);
            mX.sortBy(IdLess<TYPE>(2));
            ASSERTV(LINE, MOD3, idsOf(mX), MOD3 == idsOf(mX));
            ASSERTV(LINE, verify(mX));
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

    const char *const SPEC = "ABCDEFGHIJKLMNOPQRST";
    const int         LEN  = static_cast<int>(strlen(SPEC));

    // Each operation is retried, from the initial value, until it succeeds.
    // After each exception the table must be consistent and hold a subset of
    // its entries, and for `shiftRemove` and `swapRemove`, a prefix of the
    // expected result.

    for (int op = 0; op < 5; ++op) {
        for (int a = 0; a < LEN; a += 3) {
            const int b = (a * 7 + 5) % LEN;

            bslma::TestAllocator oa("object", veryVeryVeryVerbose);

            Obj mX(0, TestHash<TYPE>(), TestEqual<TYPE>(), &oa);

            bsl::string expected(SPEC, scratchAllocator());
            switch (op) {
              case 0: {
                expected[a] = expected[LEN - 1];
                expected.resize(LEN - 1);
              } break;
              case 1: {
                const int first = a < b ? a : b;
                const int last  = a < b ? b : a;
                expected.erase(first, last - first);
              } break;
              case 2: {
                using bsl::swap;
                swap(expected[a], expected[b]);
              } break;
              case 3: {
                bsl::sort(expected.begin(), expected.end());
                bsl::reverse(expected.begin(), expected.end());
              } break;
              default: {
                expected.resize(a);
              } break;
            }

            int numExceptions = 0;

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                if (idsOf(mX) != SPEC) {
                    mX.clear();
                    const bsls::Types::Int64 limit = oa.allocationLimit();
                    oa.setAllocationLimit(-1);
                    gg<Obj, TYPE>(&mX, SPEC);
                    oa.setAllocationLimit(limit);
                }

                try {
                    switch (op) {
                      case 0: {
                        mX.swapRemove(a);
                      } break;
                      case 1: {
                        mX.shiftRemove(a < b ? a : b, a < b ? b : a);
                      } break;
                      case 2: {
                        mX.swapIndices(a, b);
                      } break;
                      case 3: {
                        mX.sortBy(IdLess<TYPE>(1));
                      } break;
                      default: {
                        mX.truncate(a);
                      } break;
                    }
                }
                catch (...) {
                    ++numExceptions;

                    const bsl::string ids = idsOf(mX);
                    ASSERTV(op, a, b, verify(mX));
                    ASSERTV(op, a, b, isSubsetOf(ids, SPEC));
                    if (op < 2) {
                        ASSERTV(op, a, ids, expected,
                                isPrefixOf(ids, expected.c_str()));
                    }
                    if (3 == op && !k_MOVE_MAY_ALLOCATE) {
                        // Only the temporary array can fail to allocate,
                        // before any entry is moved.

                        ASSERTV(op, a, ids, SPEC == ids);
                    }
                    if (2 == op) {
                        ASSERTV(op, a, ids, expected,
                                isPrefixOf(ids, expected.c_str())
                             || isPrefixOf(ids, SPEC));
                    }
                    throw;
                }
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(op, a, b, expected == idsOf(mX));
            ASSERTV(op, a, b, verify(mX));

            // Only an entry type whose move constructor can allocate (and so
            // throw) can cause an exception, except for the one allocation
            // made by `sortBy`.

            if (!k_MOVE_MAY_ALLOCATE) {
                ASSERTV(op, a, b, numExceptions,
                        (3 == op ? 1 : 0) == numExceptions);
            }
        }
    }
    ASSERT(0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase10()
{
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);
    bslma::TestAllocator         sa("scratch", veryVeryVeryVerbose);

    // The reference model is a string of identifiers.  Identifiers are drawn
    // from 64 printable characters.

    const char *const ALPHABET =
         "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+-";

    for (int constant = 0; constant < 2; ++constant) {
        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        Obj mX(0, TestHash<TYPE>(11, constant), TestEqual<TYPE>(), &oa);

        bsl::string model(scratchAllocator());
        Uint64      state = 12345 + constant;

        for (int iteration = 0; iteration < 3000; ++iteration) {
            state = state * 6364136223846793005ULL + 1442695040888963407ULL;
            const unsigned    r  = static_cast<unsigned>(state >> 33);
            const char        id = ALPHABET[r % 64];
            const int         op = static_cast<int>((r >> 8) % 10);
            const bsl::size_t n  = model.size();

            switch (op) {
              case 0:
              case 1:
              case 2:
              case 3: {
                const bool inserted = insertId<Obj, TYPE>(&mX, id);
                ASSERTV(iteration,
                        inserted == (bsl::string::npos == model.find(id)));
                if (inserted) {
                    model.push_back(id);
                }
              } break;
              case 4: {
                if (n) {
                    const bsl::size_t i = (r >> 12) % n;
                    mX.swapRemove(i);
                    model[i] = model[n - 1];
                    model.resize(n - 1);
                }
              } break;
              case 5: {
                if (n) {
                    const bsl::size_t i = (r >> 12) % n;
                    const bsl::size_t j = i + (r >> 20) % (n - i + 1);
                    mX.shiftRemove(i, j);
                    model.erase(i, j - i);
                }
              } break;
              case 6: {
                if (n) {
                    const bsl::size_t i = (r >> 12) % n;
                    const bsl::size_t j = (r >> 20) % n;
                    mX.swapIndices(i, j);
                    using bsl::swap;
                    swap(model[i], model[j]);
                }
              } break;
              case 7: {
                if (0 == (r >> 12) % 8) {
                    mX.sortBy(IdLess<TYPE>(0));
                    bsl::sort(model.begin(), model.end());
                }
              } break;
              case 8: {
                if (0 == (r >> 12) % 4) {
                    const bsl::size_t m = (r >> 16) % (n + 2);
                    mX.truncate(m);
                    if (m < n) {
                        model.resize(m);
                    }
                }
              } break;
              default: {
                if (0 == (r >> 12) % 16) {
                    mX.reserve((r >> 16) % 100);
                }
              } break;
            }

            ASSERTV(iteration, op, model, idsOf(mX), model == idsOf(mX));
            if (0 == iteration % 7) {
                ASSERTV(iteration, op, verify(mX));
            }
        }
        ASSERT(verify(mX));
    }
    ASSERT(0 == da.numBlocksTotal());
}

// ============================================================================
//                            USAGE EXAMPLE TYPES
// ----------------------------------------------------------------------------

///Example 1: Basic Usage
/// - - - - - - - - - - -
// First, we define the utility that returns the key of an entry; here, each
// entry is its own key:
// ```

/// This utility provides the key of an `int` entry, which is the entry.
struct IntEntryUtil {

    // CLASS METHODS

    /// Return the specified `entry`.
    static const int& key(const int& entry)
    {
        return entry;
    }
};

typedef bdlc::IndexMap_Table<int,
                             int,
                             IntEntryUtil,
                             bsl::hash<int>,
                             bsl::equal_to<int> > IntTable;
// ```

// ============================================================================
//                            MAIN PROGRAM
// ----------------------------------------------------------------------------

int main(int argc, char *argv[])
{
    int            test = argc > 1 ? atoi(argv[1]) : 0;

    verbose             = argc > 2;
    veryVerbose         = argc > 3;
    veryVeryVerbose     = argc > 4;
    veryVeryVeryVerbose = argc > 5;

    printf("TEST " __FILE__ " CASE %d\n", test);

    // CONCERN: In no case does memory come from the global allocator.

    bslma::TestAllocator globalAllocator("global", veryVeryVeryVerbose);
    bslma::Default::setGlobalAllocator(&globalAllocator);

    // CONCERN: In no case does memory come from the default allocator.

    bslma::TestAllocator defaultAllocator("default", veryVeryVeryVerbose);
    ASSERT(0 == bslma::Default::setDefaultAllocator(&defaultAllocator));

    switch (test) { case 0:  // Zero is always the leading case.
      case 14: {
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

// Then, we create a table, and append three entries, each with the hash value
// of its key, after checking that the key is not already present:
// ```
    bslma::TestAllocator oa("object", veryVeryVeryVerbose);

    IntTable table(0, bsl::hash<int>(), bsl::equal_to<int>(), &oa);

    const int values[] = { 30, 10, 20, 10 };

    for (int i = 0; i < 4; ++i) {
        int               entry     = values[i];
        const bsl::size_t hashValue = table.hashOf(entry);

        if (table.size() == table.findIndex(entry, hashValue)) {
            table.insertNew(&entry, hashValue);
        }
    }

    ASSERT(3  == table.size());
    ASSERT(30 == table.begin()[0]);
    ASSERT(1  == table.findIndex(10));
// ```
// Next, we remove the first entry in constant time; the last entry takes its
// position:
// ```
    table.swapRemove(0);

    ASSERT(2  == table.size());
    ASSERT(20 == table.begin()[0]);
    ASSERT(0  == table.findIndex(20));
    ASSERT(2  == table.findIndex(30));  // not found: `size()`
// ```
// Finally, we sort the entries by key:
// ```
    table.sortByKey();

    ASSERT(10 == table.begin()[0]);
    ASSERT(20 == table.begin()[1]);
    ASSERT(table.isConsistent());
// ```
      } break;
      case 13: {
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

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator za("other",  veryVeryVeryVerbose);

        bsls::AssertTestHandlerGuard hG;

        IntTable mX(0, bsl::hash<int>(), bsl::equal_to<int>(), &oa);

        for (int i = 0; i < 3; ++i) {
            int entry = i;
            mX.insertNew(&entry, mX.hashOf(entry));
        }

        int entry = 1;
        ASSERT_SAFE_FAIL(mX.insertNew(0, mX.hashOf(1)));
        ASSERT_SAFE_FAIL(mX.insertNew(&entry, mX.hashOf(1)));  // duplicate
        entry = 5;
        ASSERT_SAFE_FAIL(mX.insertNew(&entry, mX.hashOf(5) + 1));
        ASSERT_SAFE_PASS(mX.insertNew(&entry, mX.hashOf(5)));
        ASSERT(4 == mX.size());

        ASSERT_SAFE_FAIL(mX.hashValueAt(4));
        ASSERT_SAFE_PASS(mX.hashValueAt(3));

        ASSERT_SAFE_FAIL(mX.shiftRemove(2, 1));
        ASSERT_SAFE_FAIL(mX.shiftRemove(0, 5));
        ASSERT_SAFE_PASS(mX.shiftRemove(4, 4));

        ASSERT_SAFE_FAIL(mX.swapIndices(4, 0));
        ASSERT_SAFE_FAIL(mX.swapIndices(0, 4));
        ASSERT_SAFE_PASS(mX.swapIndices(0, 3));

        ASSERT_SAFE_FAIL(mX.swapRemove(4));
        ASSERT_SAFE_PASS(mX.swapRemove(3));
        ASSERT(3 == mX.size());

        IntTable mY(0, bsl::hash<int>(), bsl::equal_to<int>(), &oa);
        IntTable mZ(0, bsl::hash<int>(), bsl::equal_to<int>(), &za);
        ASSERT_SAFE_FAIL(mX.swap(mZ));
        ASSERT_SAFE_PASS(mX.swap(mY));
      } break;
      case 12: {
        // --------------------------------------------------------------------
        // TYPE TRAITS
        //
        // Concerns:
        // 1. `IndexMap_Table` declares the `bslma::UsesBslmaAllocator` trait,
        //    and its allocator type is `bsl::allocator<char>`.
        //
        // 2. The minimum number of slots is two groups, and the maximum size
        //    is 2^32 - 1.
        //
        // Plan:
        // 1. Use `BSLMF_ASSERT` and `ASSERT` to verify the traits and
        //    constants.  (C-1,2)
        //
        // Testing:
        //   CONCERN: the type has the expected traits
        // --------------------------------------------------------------------

        if (verbose) printf("\nTYPE TRAITS"
                            "\n===========\n");

        BSLMF_ASSERT(bslma::UsesBslmaAllocator<IntTable>::value);
        BSLMF_ASSERT((bsl::is_same<IntTable::allocator_type,
                                   bsl::allocator<char> >::value));

        ASSERT(2 * bdlc::FlatHashTable_GroupControl::k_SIZE ==
                                                   IntTable::k_MIN_NUM_SLOTS);
        ASSERT(0xFFFFFFFFu == IntTable::k_MAX_SIZE);
      } break;
      case 11: {
        // --------------------------------------------------------------------
        // MOVE-ONLY ENTRIES
        //
        // Concerns:
        // 1. A table of move-only, allocator-aware entries supports every
        //    operation except copying.
        //
        // Plan:
        // 1. Run the test cases that do not copy the table with
        //    `bsltf::MoveOnlyAllocTestType` entries.  (C-1)
        //
        // Testing:
        //   CONCERN: move-only entries are supported
        // --------------------------------------------------------------------

        if (verbose) printf("\nMOVE-ONLY ENTRIES"
                            "\n=================\n");

        TestDriver<bsltf::MoveOnlyAllocTestType>::testCase2();
        TestDriver<bsltf::MoveOnlyAllocTestType>::testCase3();
        TestDriver<bsltf::MoveOnlyAllocTestType>::testCase5();
        TestDriver<bsltf::MoveOnlyAllocTestType>::testCase7();
        TestDriver<bsltf::MoveOnlyAllocTestType>::testCase8();
        TestDriver<bsltf::MoveOnlyAllocTestType>::testCase9();
        TestDriver<bsltf::MoveOnlyAllocTestType>::testCase10();
      } break;
      case 10: {
        // --------------------------------------------------------------------
        // RANDOM OPERATIONS
        //
        // Concerns:
        // 1. Any sequence of insertions, removals, reorderings, truncations,
        //    and reservations leaves the table with the entries, in the
        //    order, of a reference model, and consistent.
        //
        // 2. This holds also when every key has the same hash value.
        //
        // Plan:
        // 1. Apply a pseudo-random sequence of operations to a table and to
        //    a string of identifiers, comparing them after each operation.
        //    Repeat with a constant hash function.  (C-1,2)
        //
        // Testing:
        //   CONCERN: random operations agree with a reference model
        // --------------------------------------------------------------------

        if (verbose) printf("\nRANDOM OPERATIONS"
                            "\n=================\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(
                                TestDriver,
                                testCase10,
                                int,
                                bsltf::AllocTestType,
                                bsltf::MovableAllocTestType);
      } break;
      case 9: {
        // --------------------------------------------------------------------
        // EXCEPTION SAFETY OF RELOCATION
        //
        // Concerns:
        // 1. If moving an entry throws during `swapRemove`, `shiftRemove`,
        //    `swapIndices`, or `sortBy`, the table is consistent and holds a
        //    subset of its entries (for `swapRemove` and `shiftRemove`, a
        //    prefix of the expected result), and no memory is leaked.
        //
        // 2. `truncate` never throws.
        //
        // 3. If the entries are bitwise movable or do not allocate, no
        //    exception is thrown.
        //
        // Plan:
        // 1. Perform each operation inside the exception-test macros, using
        //    entry types whose move constructor allocates, retrying from the
        //    initial value after each exception, and check the state of the
        //    table when an exception propagates.  (C-1..3)
        //
        // Testing:
        //   HoleProctor(IndexMap_Table *, size_t, size_t);
        //   ~HoleProctor();
        //   void HoleProctor::release();
        //   void HoleProctor::setHole(size_t, size_t);
        //   void abandon(size_t, size_t);
        // --------------------------------------------------------------------

        if (verbose) printf("\nEXCEPTION SAFETY OF RELOCATION"
                            "\n==============================\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(
                                TestDriver,
                                testCase9,
                                BSLTF_TEMPLATETESTFACILITY_TEST_TYPES_REGULAR);
      } break;
      case 8: {
        // --------------------------------------------------------------------
        // REORDERING
        //
        // Concerns:
        // 1. `swapIndices` exchanges exactly the two entries, including
        //    when `i == j` and when `j < i`, and does not allocate.
        //
        // 2. `sortBy` sorts stably by the comparator.
        //
        // 3. `sortByKey` sorts by `operator<` on the keys.
        //
        // 4. The slots are consistent after each operation.
        //
        // Plan:
        // 1. Swap every pair of positions of a table, with distinct and with
        //    constant hash values, and compare with a reference.  (C-1,4)
        //
        // 2. Sort tables ascending, descending, and by identifier modulo 3
        //    (which has many equivalent entries), and compare with expected
        //    results.  (C-2,4)
        //
        // 3. Sort tables of `int` and of `bsl::string` entries by key.  (C-3)
        //
        // Testing:
        //   void swapIndices(size_t, size_t);
        //   void sortBy(COMPARATOR);
        //   void sortByKey();
        //   void permute(size_t *);
        //   IndexComparator(const ENTRY *, COMPARATOR *);
        //   bool IndexComparator::operator()(size_t, size_t) const;
        //   bool KeyLess::operator()(const ENTRY&, const ENTRY&) const;
        // --------------------------------------------------------------------

        if (verbose) printf("\nREORDERING"
                            "\n==========\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(
                                TestDriver,
                                testCase8,
                                BSLTF_TEMPLATETESTFACILITY_TEST_TYPES_REGULAR,
                                BSLTF_TEMPLATETESTFACILITY_TEST_TYPES_AWKWARD);

        if (verbose) printf("\tTesting `sortByKey`.\n");
        {
            bslma::TestAllocator oa("object", veryVeryVeryVerbose);

            IntTable mX(0, bsl::hash<int>(), bsl::equal_to<int>(), &oa);

            const int VALUES[] = { 5, -3, 9, 0, 2, -8, 7, 1 };
            const int N        = sizeof VALUES / sizeof *VALUES;
            for (int i = 0; i < N; ++i) {
                int entry = VALUES[i];
                mX.insertNew(&entry, mX.hashOf(entry));
            }

            mX.sortByKey();

            ASSERT(N == static_cast<int>(mX.size()));
            for (int i = 0; i + 1 < N; ++i) {
                ASSERTV(i, mX.begin()[i] < mX.begin()[i + 1]);
            }
            ASSERT(mX.isConsistent());

            typedef bdlc::IndexMap_Table<bsl::string,
                                         bsl::string,
                                         IdentityUtil,
                                         bsl::hash<bsl::string>,
                                         bsl::equal_to<bsl::string> > SObj;

            SObj mS(0,
                    bsl::hash<bsl::string>(),
                    bsl::equal_to<bsl::string>(),
                    &oa);

            const char *const WORDS[] = { "pear", "apple", "fig", "kiwi" };
            for (int i = 0; i < 4; ++i) {
                bsl::string entry(WORDS[i], &oa);
                mS.insertNew(&entry, mS.hashOf(entry));
            }

            mS.sortByKey();

            ASSERT("apple" == mS.begin()[0]);
            ASSERT("fig"   == mS.begin()[1]);
            ASSERT("kiwi"  == mS.begin()[2]);
            ASSERT("pear"  == mS.begin()[3]);
            ASSERT(mS.isConsistent());
            ASSERT(&oa == mS.begin()[0].get_allocator().mechanism());
        }
      } break;
      case 7: {
        // --------------------------------------------------------------------
        // REMOVAL
        //
        // Concerns:
        // 1. `swapRemove` removes the entry at the position and moves the
        //    last entry into it (for the first, a middle, the last, and the
        //    only entry).
        //
        // 2. `shiftRemove` removes any range, including empty ranges,
        //    preserving the order of the remaining entries.
        //
        // 3. `truncate` removes the trailing entries, retaining memory, and
        //    has no effect if the size is not greater than the argument.
        //
        // 4. Removal does not allocate, and the slots are consistent
        //    afterwards, also when keys collide.
        //
        // 5. A slot is marked empty if its group has never been full, and
        //    erased otherwise; `clear` resets the erased slots.
        //
        // 6. Removed keys can be inserted again.
        //
        // Plan:
        // 1. Remove at every position and range of tables of several sizes,
        //    with distinct and with constant hash values, and compare with a
        //    reference.  (C-1..4,6)
        //
        // 2. Check `numErasedSlots` after removals from a sparse table and
        //    from a table whose keys collide.  (C-5)
        //
        // Testing:
        //   void shiftRemove(size_t, size_t);
        //   void swapRemove(size_t);
        //   void truncate(size_t);
        //   size_t numErasedSlots() const;
        //   void eraseSlot(size_t);
        //   size_t findSlotOfIndex(size_t, size_t) const;
        // --------------------------------------------------------------------

        if (verbose) printf("\nREMOVAL"
                            "\n=======\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(
                                TestDriver,
                                testCase7,
                                BSLTF_TEMPLATETESTFACILITY_TEST_TYPES_REGULAR,
                                BSLTF_TEMPLATETESTFACILITY_TEST_TYPES_AWKWARD);
      } break;
      case 6: {
        // --------------------------------------------------------------------
        // RESERVE AND GROWTH
        //
        // Concerns:
        // 1. The number of slots is 0 or a power of two at least
        //    `k_MIN_NUM_SLOTS`, and the number of entries never exceeds
        //    7/8 of it.
        //
        // 2. `reserve(n)` makes the capacity at least `n`, so that `n`
        //    entries can be inserted without allocating, and provides the
        //    strong guarantee.
        //
        // 3. `capacity` is the smaller of the dense-array capacity and the
        //    slot load limit.
        //
        // 4. Repeated removal and insertion of distinct keys at a constant
        //    size reuses erased slots without allocating.
        //
        // 5. `reserve` throws `bsl::length_error`, without changing the
        //    table, if the argument exceeds `k_MAX_SIZE`.
        //
        // Plan:
        // 1. Insert many entries, checking the number of slots, the
        //    capacity, and consistency after each insertion.  (C-1,3)
        //
        // 2. Reserve various capacities inside the exception-test macros,
        //    then insert that many entries, checking that nothing is
        //    allocated.  (C-2)
        //
        // 3. With a constant hash function, so that removals leave erased
        //    slots, cycle removal and insertion of new keys many times and
        //    check that nothing is allocated.  (C-4)
        //
        // 4. Call `reserve(k_MAX_SIZE + 1)` (on 64-bit platforms).  (C-5)
        //
        // Testing:
        //   void reserve(size_t);
        //   size_t capacity() const;
        //   size_t numSlots() const;
        //   static size_t maxLoad(size_t);
        //   static size_t numSlotsFor(size_t);
        //   void growEntries(size_t);
        //   void prepareForInsert();
        //   void rebuildSlots();
        //   void resizeSlots(size_t);
        // --------------------------------------------------------------------

        if (verbose) printf("\nRESERVE AND GROWTH"
                            "\n==================\n");

        typedef bdlc::IndexMap_Table<int,
                                     int,
                                     IdentityUtil,
                                     TestHash<int>,
                                     TestEqual<int> > Obj;

        const bsl::size_t MIN = Obj::k_MIN_NUM_SLOTS;

        if (verbose) printf("\tTesting growth.\n");
        {
            bslma::TestAllocator oa("object", veryVeryVeryVerbose);

            Obj mX(0, TestHash<int>(), TestEqual<int>(), &oa);

            bsl::size_t prevSlots = 0;

            for (int i = 0; i < 5000; ++i) {
                int entry = i;
                mX.insertNew(&entry, mX.hashOf(entry));

                const bsl::size_t slots = mX.numSlots();
                ASSERTV(i, MIN <= slots);
                ASSERTV(i, 0 == (slots & (slots - 1)));
                ASSERTV(i, mX.size() <= slots / 8 * 7);
                ASSERTV(i, mX.size() <= mX.capacity());
                ASSERTV(i, mX.capacity() <= slots / 8 * 7);

                // The slots grow only when the previous slots are full.

                ASSERTV(i, slots == prevSlots
                        || mX.size() - 1 == prevSlots / 8 * 7);
                prevSlots = slots;

                if (i < 100 || 0 == i % 211) {
                    ASSERTV(i, mX.isConsistent());
                }
            }
            ASSERT(mX.isConsistent());
        }

        if (verbose) printf("\tTesting `reserve`.\n");
        {
            const bsl::size_t SIZES[] = { 0, 1, 2, 27, 28, 29, 56, 57, 100,
                                          1000, 3583, 3584, 3585 };
            const int         NUM_SIZES = static_cast<int>(sizeof SIZES
                                                           / sizeof *SIZES);

            for (int ti = 0; ti < NUM_SIZES; ++ti) {
                const bsl::size_t N = SIZES[ti];

                for (int pre = 0; pre < 3; ++pre) {
                    bslma::TestAllocator oa("object", veryVeryVeryVerbose);

                    Obj mX(0, TestHash<int>(), TestEqual<int>(), &oa);
                    for (int i = 0; i < pre * 10; ++i) {
                        int entry = 100000 + i;
                        mX.insertNew(&entry, mX.hashOf(entry));
                    }

                    BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                        // The capacity is not part of the value, and may
                        // grow even if an exception is thrown.

                        const bsl::string IDS  = idsOf(mX);
                        const bsl::size_t SIZE = mX.size();
                        try {
                            mX.reserve(N);
                        }
                        catch (...) {
                            ASSERTV(N, pre, SIZE == mX.size());
                            ASSERTV(N, pre, IDS  == idsOf(mX));
                            ASSERTV(N, pre, mX.isConsistent());
                            throw;
                        }
                    } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                    ASSERTV(N, pre, N <= mX.capacity());
                    ASSERTV(N, pre, mX.isConsistent());

                    // `reserve` never shrinks.

                    const bsl::size_t CAP = mX.capacity();
                    mX.reserve(0);
                    ASSERTV(N, pre, CAP == mX.capacity());

                    bslma::TestAllocatorMonitor oam(&oa);

                    while (mX.size() < N) {
                        int entry = static_cast<int>(mX.size());
                        mX.insertNew(&entry, mX.hashOf(entry));
                    }
                    ASSERTV(N, pre, oam.isTotalSame());
                    ASSERTV(N, pre, mX.isConsistent());
                }
            }
        }

        if (verbose) printf("\tTesting the maximum size.\n");
        if (sizeof(bsl::size_t) > 4) {
            bslma::TestAllocator oa("object", veryVeryVeryVerbose);

            Obj mX(0, TestHash<int>(), TestEqual<int>(), &oa);
            int entry = 1;
            mX.insertNew(&entry, mX.hashOf(entry));

            bslma::TestAllocatorMonitor oam(&oa);

            bool caught = false;
            try {
                mX.reserve(Obj::k_MAX_SIZE + 1);
            }
            catch (const bsl::length_error&) {
                caught = true;
            }
            ASSERT(caught);
            ASSERT(1 == mX.size());
            ASSERT(oam.isTotalSame());
            ASSERT(mX.isConsistent());
        }

        if (verbose) printf("\tTesting reuse of erased slots.\n");
        {
            bslma::TestAllocator oa("object", veryVeryVeryVerbose);

            Obj mX(0, TestHash<int>(3, true), TestEqual<int>(), &oa);

            for (int i = 0; i < 10; ++i) {
                int entry = i;
                mX.insertNew(&entry, mX.hashOf(entry));
            }

            const bsl::size_t SLOTS = mX.numSlots();
            bsl::size_t       maxErased = 0;

            bslma::TestAllocatorMonitor oam(&oa);

            for (int i = 10; i < 2000; ++i) {
                mX.swapRemove(static_cast<bsl::size_t>(i) % mX.size());

                if (mX.numErasedSlots() > maxErased) {
                    maxErased = mX.numErasedSlots();
                }

                int entry = i;
                mX.insertNew(&entry, mX.hashOf(entry));

                ASSERTV(i, 10 == mX.size());
                if (0 == i % 37) {
                    ASSERTV(i, mX.isConsistent());
                }
            }
            ASSERT(SLOTS == mX.numSlots());
            ASSERT(0     <  maxErased);
            ASSERT(oam.isTotalSame());
            ASSERT(mX.isConsistent());

        }
        {
            // Erased slots accumulate when the removed entries are in a
            // group that has been full and new entries go to another group.
            // `TwoGroupHash` sends identifiers below 10000 to the first
            // group and the others to the last group.  When the erased
            // slots would push the load over the limit, but the entries
            // alone fill at most half of it, the slots are rebuilt in place.

            typedef bdlc::IndexMap_Table<int,
                                         int,
                                         IdentityUtil,
                                         TwoGroupHash,
                                         bsl::equal_to<int> > TObj;

            const int GROUP = static_cast<int>(
                                     bdlc::FlatHashTable_GroupControl::k_SIZE);

            bslma::TestAllocator oa("object", veryVeryVeryVerbose);

            TObj mX(0, TwoGroupHash(), bsl::equal_to<int>(), &oa);
            for (int i = 0; i < GROUP; ++i) {
                int entry = i;
                mX.insertNew(&entry, mX.hashOf(entry));
            }
            const bsl::size_t SLOTS = mX.numSlots();
            ASSERT(TObj::k_MIN_NUM_SLOTS == SLOTS);

            while (mX.size()) {
                mX.swapRemove(0);
            }
            ASSERT(GROUP == static_cast<int>(mX.numErasedSlots()));
            ASSERT(mX.isConsistent());

            bslma::TestAllocatorMonitor oam(&oa);

            bool rebuilt = false;
            for (int i = 0; !rebuilt; ++i) {
                ASSERTV(i, i < GROUP);

                int entry = 10000 + i;
                mX.insertNew(&entry, mX.hashOf(entry));

                rebuilt = 0 == mX.numErasedSlots();
                ASSERTV(i, mX.isConsistent());
            }
            ASSERT(SLOTS == mX.numSlots());
            ASSERT(oam.isTotalSame());
        }
      } break;
      case 5: {
        // --------------------------------------------------------------------
        // MOVE AND SWAP
        //
        // Concerns:
        // 1. Move construction, and extended move construction with the same
        //    allocator, take the contents in constant time without
        //    allocating, and leave the source empty and usable.
        //
        // 2. Extended move construction with a different allocator moves
        //    each entry into memory from the new allocator, and leaves the
        //    source empty; if an exception is thrown, the source is empty
        //    and holds no memory.
        //
        // 3. Move assignment with the same allocator moves the contents;
        //    with different allocators, it moves each entry, and if an
        //    exception is thrown the target is unchanged and the source
        //    empty.  The hasher and comparator are moved too.
        //
        // 4. Self-move-assignment and self-swap have no effect.
        //
        // 5. `swap` exchanges the contents, hashers, and comparators without
        //    allocating.
        //
        // Plan:
        // 1. For each pair of values, perform each operation, with
        //    exception injection where the allocators differ, and check the
        //    values, functors, allocators, and consistency.  (C-1..5)
        //
        // Testing:
        //   IndexMap_Table(MovableRef<IndexMap_Table>);
        //   IndexMap_Table(MovableRef<IndexMap_Table>, const A&);
        //   IndexMap_Table& operator=(MovableRef<IndexMap_Table>);
        //   void swap(IndexMap_Table&);
        // --------------------------------------------------------------------

        if (verbose) printf("\nMOVE AND SWAP"
                            "\n=============\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(
                                TestDriver,
                                testCase5,
                                BSLTF_TEMPLATETESTFACILITY_TEST_TYPES_REGULAR);
      } break;
      case 4: {
        // --------------------------------------------------------------------
        // COPY CONSTRUCTION AND COPY ASSIGNMENT
        //
        // Concerns:
        // 1. A copy has the same entries, in the same order, the same hash
        //    values, hasher, and comparator, and uses the specified (or the
        //    default) allocator.
        //
        // 2. Copy construction is exception neutral and leaks nothing.
        //
        // 3. Copy assignment provides the strong guarantee, does not change
        //    the allocator, and self-assignment has no effect.
        //
        // Plan:
        // 1. Copy-construct and copy-assign tables of each value, inside the
        //    exception-test macros, and check the results.  (C-1..3)
        //
        // Testing:
        //   IndexMap_Table(const IndexMap_Table&, const A& = {});
        //   IndexMap_Table& operator=(const IndexMap_Table&);
        //   explicit ResetProctor(IndexMap_Table *);
        //   ~ResetProctor();
        //   void ResetProctor::release();
        // --------------------------------------------------------------------

        if (verbose) printf("\nCOPY CONSTRUCTION AND COPY ASSIGNMENT"
                            "\n=====================================\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(
                                TestDriver,
                                testCase4,
                                BSLTF_TEMPLATETESTFACILITY_TEST_TYPES_REGULAR);
      } break;
      case 3: {
        // --------------------------------------------------------------------
        // BASIC ACCESSORS
        //
        // Concerns:
        // 1. `begin`, `end`, and `size` describe the dense array.
        //
        // 2. `findIndex` returns the position of a present key, with or
        //    without a supplied hash value, and `size()` for an absent key.
        //
        // 3. `hashOf` applies the hasher; `hashValueAt` returns the stored
        //    hash value; `hash_function`, `key_eq`, and `get_allocator`
        //    return the values supplied at construction.
        //
        // 4. `isConsistent` returns `true` for a valid table.
        //
        // 5. The accessors do not allocate, also when keys collide.
        //
        // Plan:
        // 1. Create tables of each value, with distinct and with constant
        //    hash values, and check each accessor.  (C-1..5)
        //
        // Testing:
        //   ENTRY *begin();
        //   ENTRY *end();
        //   const ENTRY *begin() const;
        //   const ENTRY *end() const;
        //   size_t findIndex(const KEY&) const;
        //   size_t findIndex(const KEY&, size_t) const;
        //   size_t hashOf(const KEY&) const;
        //   HASH hash_function() const;
        //   size_t hashValueAt(size_t) const;
        //   bool isConsistent() const;
        //   EQUAL key_eq() const;
        //   size_t size() const;
        //   allocator_type get_allocator() const;
        //   size_t findSlot(const KEY&, size_t) const;
        // --------------------------------------------------------------------

        if (verbose) printf("\nBASIC ACCESSORS"
                            "\n===============\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(
                                TestDriver,
                                testCase3,
                                BSLTF_TEMPLATETESTFACILITY_TEST_TYPES_REGULAR,
                                BSLTF_TEMPLATETESTFACILITY_TEST_TYPES_AWKWARD);
      } break;
      case 2: {
        // --------------------------------------------------------------------
        // PRIMARY MANIPULATORS
        //
        // Concerns:
        // 1. The value constructor creates an empty table using the supplied
        //    functors and allocator (or the default allocator), allocating
        //    only if the capacity is not 0.
        //
        // 2. `insertNew` appends the entry, moving it into memory from the
        //    table's allocator, and provides the strong guarantee.
        //
        // 3. `clear` destroys the entries and retains memory; `reset` also
        //    releases memory; the table is usable afterwards.
        //
        // 4. The destructor releases all memory.
        //
        // Plan:
        // 1. Create tables with each constructor argument, inside the
        //    exception-test macros.  (C-1)
        //
        // 2. Append the entries of each value, with distinct and with
        //    constant hash values, inside the exception-test macros, checking
        //    the table after each.  (C-2)
        //
        // 3. Call `clear` and `reset`, then insert again.  (C-3,4)
        //
        // Testing:
        //   IndexMap_Table(size_t, const HASH&, const EQUAL&, const A& = {});
        //   ~IndexMap_Table();
        //   void clear();
        //   void insertNew(ENTRY *, size_t);
        //   void reset();
        //   void insertSlot(size_t, size_t);
        // --------------------------------------------------------------------

        if (verbose) printf("\nPRIMARY MANIPULATORS"
                            "\n====================\n");

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(
                                TestDriver,
                                testCase2,
                                BSLTF_TEMPLATETESTFACILITY_TEST_TYPES_REGULAR,
                                BSLTF_TEMPLATETESTFACILITY_TEST_TYPES_AWKWARD);
      } break;
      case 1: {
        // --------------------------------------------------------------------
        // BREATHING TEST
        //
        // Concerns:
        // 1. The class is sufficiently functional to enable comprehensive
        //    testing in subsequent test cases.
        //
        // Plan:
        // 1. Insert, find, remove, reorder, copy, and clear entries of a
        //    table of `int`, checking consistency after each step.  (C-1)
        //
        // Testing:
        //   BREATHING TEST
        // --------------------------------------------------------------------

        if (verbose) printf("\nBREATHING TEST"
                            "\n==============\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        {
            IntTable mX(0, bsl::hash<int>(), bsl::equal_to<int>(), &oa);

            for (int i = 0; i < 100; ++i) {
                int entry = i * 3;
                mX.insertNew(&entry, mX.hashOf(entry));
                ASSERTV(i, i + 1 == static_cast<int>(mX.size()));
            }
            ASSERT(mX.isConsistent());
            ASSERT(10  == mX.findIndex(30));
            ASSERT(100 == mX.findIndex(31));

            mX.swapRemove(0);
            ASSERT(99 * 3 == mX.begin()[0]);
            ASSERT(mX.isConsistent());

            mX.shiftRemove(0, 10);
            ASSERT(10 * 3 == mX.begin()[0]);
            ASSERT(mX.isConsistent());

            mX.swapIndices(0, 5);
            ASSERT(15 * 3 == mX.begin()[0]);
            ASSERT(mX.isConsistent());

            mX.sortByKey();
            ASSERT(10 * 3 == mX.begin()[0]);
            ASSERT(mX.isConsistent());

            IntTable mY(mX, &oa);
            ASSERT(mY.size() == mX.size());
            ASSERT(mY.isConsistent());

            mX.truncate(5);
            ASSERT(5 == mX.size());
            ASSERT(mX.isConsistent());

            mX.clear();
            ASSERT(0 == mX.size());
            ASSERT(mX.isConsistent());
        }
        ASSERT(0 == oa.numBlocksInUse());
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
