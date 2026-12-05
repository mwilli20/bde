// bdlc_sortedvectorimp.t.cpp                                         -*-C++-*-
#include <bdlc_sortedvectorimp.h>

#include <bslim_testutil.h>

#include <bslma_allocator.h>
#include <bslma_constructionutil.h>
#include <bslma_default.h>
#include <bslma_defaultallocatorguard.h>
#include <bslma_destructionutil.h>
#include <bslma_testallocator.h>
#include <bslma_testallocatormonitor.h>
#include <bslma_usesbslmaallocator.h>

#include <bslmf_assert.h>
#include <bslmf_isbitwisemoveable.h>
#include <bslmf_isnothrowmoveconstructible.h>
#include <bslmf_istriviallycopyable.h>
#include <bslmf_movableref.h>

#include <bsls_asserttest.h>
#include <bsls_buildtarget.h>
#include <bsls_nameof.h>
#include <bsls_objectbuffer.h>
#include <bsls_types.h>

#include <bsltf_allocbitwisemoveabletesttype.h>
#include <bsltf_alloctesttype.h>
#include <bsltf_movablealloctesttype.h>
#include <bsltf_moveonlyalloctesttype.h>
#include <bsltf_nondefaultconstructibletesttype.h>
#include <bsltf_templatetestfacility.h>
#include <bsltf_testvaluesarray.h>
#include <bsltf_wellbehavedmoveonlyalloctesttype.h>

#include <bsl_algorithm.h>
#include <bsl_cstddef.h>
#include <bsl_cstdio.h>
#include <bsl_cstdlib.h>
#include <bsl_cstring.h>
#include <bsl_functional.h>
#include <bsl_iostream.h>
#include <bsl_map.h>
#include <bsl_set.h>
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
// The component under test provides `bdlc::SortedVectorImp`, the common
// implementation of `bdlc::SortedVectorSet` and `bdlc::SortedVectorMap`: a
// value-semantic, allocator-aware sequence of entries held in a `bsl::vector`,
// sorted by key and free of equivalent keys.  It also provides two
// component-private helpers,
// `bdlc::SortedVectorImp_ClearGuard` and `bdlc::SortedVectorImp_EntryPtrLess`,
// which are tested directly.
//
// The class is instantiated with a set-like entry utility (the entry is its
// own key) over the `bsltf` element types (including allocating, move-only,
// bitwise-movable, and non-default-constructible types), and with a map-like
// entry utility over `bsl::pair` entries.  Every lookup and modification is
// also checked against `bsl::set`/`bsl::map` over long random operation
// sequences.
//
// Primary Manipulators:
//  - `insert(MovableRef<ENTRY>)`
//  - `clear`
//
// Basic Accessors:
//  - `begin`, `end` (and iterator traversal), `size`, `get_allocator`,
//    `comparator`
//
// Global Concerns:
//  - No memory is ever allocated from the global or default allocator.
//  - Injected exceptions are safely propagated during memory allocation, and
//    each method provides the documented exception-safety guarantee.
//  - Precondition violations are detected in appropriate build modes.
// ----------------------------------------------------------------------------
// SortedVectorImp_ClearGuard
// [ 5] SortedVectorImp_ClearGuard(CONTAINER *container);
// [ 5] ~SortedVectorImp_ClearGuard();
// [ 5] void release();
//
// SortedVectorImp_EntryPtrLess
// [ 5] SortedVectorImp_EntryPtrLess(const COMPARATOR& comparator);
// [ 5] bool operator()(const ENTRY *lhs, const ENTRY *rhs) const;
//
// SortedVectorImp
// CLASS METHODS
// [ 5] static bool isSortedUnique(const ContainerType&, const COMP&);
//
// CREATORS
// [ 2] SortedVectorImp(const COMPARATOR&, const allocator_type&);
// [16] SortedVectorImp(SortedUniqueTag, MovableRef<ContainerType>, C, A);
// [ 7] SortedVectorImp(const SortedVectorImp&, const allocator_type&);
// [10] SortedVectorImp(MovableRef<SortedVectorImp>);
// [10] SortedVectorImp(MovableRef<SortedVectorImp>, const allocator&);
// [ 2] ~SortedVectorImp();
//
// MANIPULATORS
// [ 9] SortedVectorImp& operator=(const SortedVectorImp&);
// [10] SortedVectorImp& operator=(MovableRef<SortedVectorImp>);
// [ 4] iterator begin();
// [ 4] iterator end();
// [ 2] void clear();
// [13] pair<iterator, bool> emplace(ARGS&&... args);
// [13] iterator emplace_hint(const_iterator, ARGS&&... args);
// [11] pair<iterator, iterator> equal_range(const LOOKUP_KEY&);
// [15] iterator erase(const_iterator);
// [15] iterator erase(const_iterator, const_iterator);
// [15] size_t eraseKey(const KEY&);
// [16] ContainerType extract();
// [11] iterator find(const LOOKUP_KEY&);
// [12] pair<iterator, bool> insert(const ENTRY&);
// [ 2] pair<iterator, bool> insert(MovableRef<ENTRY>);
// [12] iterator insert(const_iterator, const ENTRY&);
// [12] iterator insert(const_iterator, MovableRef<ENTRY>);
// [14] void insert(INPUT_ITERATOR, INPUT_ITERATOR);
// [14] void insert(SortedUniqueTag, INPUT_ITERATOR, INPUT_ITERATOR);
// [12] iterator insertAt(const_iterator, const ENTRY&);
// [12] iterator insertAt(const_iterator, MovableRef<ENTRY>);
// [11] iterator lower_bound(const LOOKUP_KEY&);
// [16] void replace(MovableRef<ContainerType>);
// [16] void reserve(size_t);
// [16] void shrink_to_fit();
// [ 8] void swap(SortedVectorImp&);
// [11] iterator upper_bound(const LOOKUP_KEY&);
//
// ACCESSORS
// [ 4] const_iterator begin() const;
// [ 4] size_t capacity() const;
// [ 4] const COMPARATOR& comparator() const;
// [ 4] const ContainerType& container() const;
// [11] bool contains(const LOOKUP_KEY&) const;
// [11] size_t count(const LOOKUP_KEY&) const;
// [ 4] bool empty() const;
// [ 4] const_iterator end() const;
// [11] pair<const_iter, const_iter> equal_range(const LOOKUP_KEY&) const;
// [11] const_iterator find(const LOOKUP_KEY&) const;
// [ 4] allocator_type get_allocator() const;
// [11] const_iterator lower_bound(const LOOKUP_KEY&) const;
// [ 4] size_t max_size() const;
// [ 4] size_t size() const;
// [11] const_iterator upper_bound(const LOOKUP_KEY&) const;
//
// FREE OPERATORS
// [ 6] bool operator==(const SortedVectorImp&, const SortedVectorImp&);
// [ 6] bool operator!=(const SortedVectorImp&, const SortedVectorImp&);
//
// FREE FUNCTIONS
// [ 8] void swap(SortedVectorImp&, SortedVectorImp&);
// ----------------------------------------------------------------------------
// [ 1] BREATHING TEST
// [ 3] int ggg(Obj *object, const char *spec, bool verbose = true);
// [ 3] Obj& gg(Obj *object, const char *spec);
// [12] CONCERN: inserting an element of the container itself (aliasing)
// [12] CONCERN: a correct hint avoids the binary search
// [14] CONCERN: the first of several equivalent new entries is kept
// [17] CONCERN: iterators are invalidated only as documented
// [17] CONCERN: the capacity grows geometrically
// [18] CONCERN: every operation agrees with `bsl::set` and `bsl::map`
// [19] CONCERN: the type has the expected traits
// [19] CONCERN: precondition violations are detected
// [20] USAGE EXAMPLE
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

bslma::Allocator *g_scratch_p;      // allocator for test values and models
int               g_numCompares;    // number of calls of `TestComparator`

// ============================================================================
//                  GLOBAL TYPEDEFS/CONSTANTS FOR TESTING
// ----------------------------------------------------------------------------

typedef bslmf::MovableRefUtil       MoveUtil;
typedef bsltf::TemplateTestFacility TTF;
typedef bsls::Types::Uint64         Uint64;

#ifdef BSLS_ASSERT_SAFE_IS_ACTIVE
const int k_HINT_COMPARES = 4;  // comparisons to insert at a correct hint
#else
const int k_HINT_COMPARES = 2;  // comparisons to insert at a correct hint
#endif

/// Element types that are copy constructible and copy assignable.
#define TEST_TYPES_COPYABLE                                                   \
        BSLTF_TEMPLATETESTFACILITY_TEST_TYPES_REGULAR,                        \
        bsltf::NonDefaultConstructibleTestType

/// Element types that are move-insertable, including move-only types.
#define TEST_TYPES_MOVABLE                                                    \
        TEST_TYPES_COPYABLE,                                                  \
        bsltf::MoveOnlyAllocTestType,                                         \
        bsltf::WellBehavedMoveOnlyAllocTestType

/// This `struct` describes a row of the default test table: inserting the
/// elements identified by the characters of `d_spec`, in order, yields the
/// elements identified by the characters of `d_results`.
struct DefaultDataRow {
    int         d_line;     // source line number
    const char *d_spec;     // `gg` specification (may repeat a key)
    const char *d_results;  // expected identifiers, in order
};

static const DefaultDataRow DEFAULT_DATA[] = {
    //LINE  SPEC                          RESULTS
    //----  ----------------------------  ---------------------------
    { L_,   "",                           ""                          },
    { L_,   "A",                          "A"                         },
    { L_,   "AA",                         "A"                         },
    { L_,   "B",                          "B"                         },
    { L_,   "AB",                         "AB"                        },
    { L_,   "BA",                         "AB"                        },
    { L_,   "ABC",                        "ABC"                       },
    { L_,   "CBA",                        "ABC"                       },
    { L_,   "ACB",                        "ABC"                       },
    { L_,   "BCA",                        "ABC"                       },
    { L_,   "ABCD",                       "ABCD"                      },
    { L_,   "DBCA",                       "ABCD"                      },
    { L_,   "ABCDE",                      "ABCDE"                     },
    { L_,   "EDCBAE",                     "ABCDE"                     },
    { L_,   "ABCDEFGH",                   "ABCDEFGH"                  },
    { L_,   "HGFEDCBA",                   "ABCDEFGH"                  },
    { L_,   "AEBFCGDHAEBFCGDH",           "ABCDEFGH"                  },
    { L_,   "ABCDEFGHIJKLMNOPQ",          "ABCDEFGHIJKLMNOPQ"         },
    { L_,   "QPONMLKJIHGFEDCBA",          "ABCDEFGHIJKLMNOPQ"         },
    { L_,   "MZANBYCODXEPFWGQ",           "ABCDEFGMNOPQWXYZ"          },
};
const int                   NUM_DEFAULT_DATA = sizeof DEFAULT_DATA /
                                                      sizeof *DEFAULT_DATA;

// ============================================================================
//                  GLOBAL CLASSES/STRUCTS FOR TESTING
// ----------------------------------------------------------------------------

                              // ==============
                              // class LookupId
                              // ==============

/// This class is a lookup key, distinct from every element type, that
/// identifies an element by its `bsltf` identifier.  It is used to test
/// heterogeneous lookup.
class LookupId {

    // DATA
    int d_id;  // identifier of the elements this key matches

  public:
    // CREATORS

    /// Create a lookup key matching elements having the specified `id`.
    explicit LookupId(int id)
    : d_id(id)
    {
    }

    // ACCESSORS

    /// Return the identifier this key matches.
    int id() const
    {
        return d_id;
    }
};

                            // ====================
                            // class TestComparator
                            // ====================

/// This class orders `bsltf` test values by their identifiers, counts its
/// calls in `g_numCompares`, and has an identity so that tests can tell
/// which comparator a container holds.  It also compares test values with
/// `LookupId` keys.
class TestComparator {

    // DATA
    int d_id;  // identity of this functor

  public:
    // CREATORS

    /// Create a comparator having the optionally specified `id`.
    explicit TestComparator(int id = 0)
    : d_id(id)
    {
    }

    // ACCESSORS

    /// Return `true` if the identifier of the specified `lhs` is less than
    /// that of the specified `rhs`, and `false` otherwise.
    template <class TYPE>
    bool operator()(const TYPE& lhs, const TYPE& rhs) const
    {
        ++g_numCompares;
        return TTF::getIdentifier(lhs) < TTF::getIdentifier(rhs);
    }

    /// Return `true` if the identifier of the specified `lhs` is less than
    /// that of the specified `rhs`, and `false` otherwise.
    template <class TYPE>
    bool operator()(const TYPE& lhs, const LookupId& rhs) const
    {
        ++g_numCompares;
        return TTF::getIdentifier(lhs) < rhs.id();
    }

    /// Return `true` if the identifier of the specified `lhs` is less than
    /// that of the specified `rhs`, and `false` otherwise.
    template <class TYPE>
    bool operator()(const LookupId& lhs, const TYPE& rhs) const
    {
        ++g_numCompares;
        return lhs.id() < TTF::getIdentifier(rhs);
    }

    /// Return the identity of this functor.
    int id() const
    {
        return d_id;
    }
};

                            // ===================
                            // struct IdentityUtil
                            // ===================

/// This utility provides the entry-to-key mapping of a set: the key of an
/// entry is the entry itself.
struct IdentityUtil {

    // CLASS METHODS

    /// Return the specified `entry`.
    template <class TYPE>
    static const TYPE& key(const TYPE& entry)
    {
        return entry;
    }
};

                              // ===============
                              // struct PairUtil
                              // ===============

/// This utility provides the entry-to-key mapping of a map: the key of a
/// `bsl::pair` entry is its `first` member.
struct PairUtil {

    // CLASS METHODS

    /// Return the `first` member of the specified `entry`.
    template <class KEY, class VALUE>
    static const KEY& key(const bsl::pair<KEY, VALUE>& entry)
    {
        return entry.first;
    }
};

                              // ===============
                              // class TestValue
                              // ===============

/// This class holds a `bsltf` test value of the (template parameter) `TYPE`
/// having a given identifier, created with the scratch allocator, so that
/// creating a test value never uses the object or default allocator.
template <class TYPE>
class TestValue {

    // DATA
    bsls::ObjectBuffer<TYPE> d_buffer;  // the held value

    // NOT IMPLEMENTED
    TestValue(const TestValue&);
    TestValue& operator=(const TestValue&);

  public:
    // CREATORS

    /// Create an object holding a value having the specified `id`.
    explicit TestValue(int id)
    {
        TTF::emplace(d_buffer.address(), id, g_scratch_p);
    }

    /// Destroy this object.
    ~TestValue()
    {
        bslma::DestructionUtil::destroy(d_buffer.address());
    }

    // MANIPULATORS

    /// Return a reference providing modifiable access to the held value.
    TYPE& object()
    {
        return d_buffer.object();
    }
};

// ============================================================================
//                       GLOBAL HELPER FUNCTIONS
// ----------------------------------------------------------------------------

/// Return `true` (the specified `value` allocates no memory, or need not
/// use the specified `allocator`).
template <class TYPE>
bool usesAllocator(const TYPE& value, bslma::Allocator *allocator)
{
    (void)value;
    (void)allocator;
    return true;
}

/// Return `true` if the specified `value` uses the specified `allocator`.
bool usesAllocator(const bsltf::AllocTestType& value,
                   bslma::Allocator           *allocator)
{
    return value.allocator() == allocator;
}

/// Return `true` if the specified `value` uses the specified `allocator`.
bool usesAllocator(const bsltf::MovableAllocTestType& value,
                   bslma::Allocator                  *allocator)
{
    return value.allocator() == allocator;
}

/// Return `true` if the specified `value` uses the specified `allocator`.
bool usesAllocator(const bsltf::AllocBitwiseMoveableTestType& value,
                   bslma::Allocator                          *allocator)
{
    return value.allocator() == allocator;
}

/// Return `true` if the specified `value` uses the specified `allocator`.
bool usesAllocator(const bsltf::MoveOnlyAllocTestType& value,
                   bslma::Allocator                   *allocator)
{
    return value.allocator() == allocator;
}

/// Return `true` if the specified `value` uses the specified `allocator`.
bool usesAllocator(const bsltf::WellBehavedMoveOnlyAllocTestType& value,
                   bslma::Allocator                              *allocator)
{
    return value.allocator() == allocator;
}

/// Return `true` if the specified `value` uses the specified `allocator`.
bool usesAllocator(const bsl::string& value, bslma::Allocator *allocator)
{
    return value.get_allocator().mechanism() == allocator;
}

/// Return the sorted sequence of the distinct characters of the specified
/// `spec`, using the scratch allocator.
bsl::string sortedUnique(const char *spec)
{
    bsl::string result(spec, g_scratch_p);
    bsl::sort(result.begin(), result.end());
    result.erase(bsl::unique(result.begin(), result.end()), result.end());
    return result;
}

/// Return the sorted sequence of the distinct characters of the specified
/// `spec` and `more`, using the scratch allocator.
bsl::string sortedUnique(const char *spec, const char *more)
{
    bsl::string all(spec, g_scratch_p);
    all.append(more);
    return sortedUnique(all.c_str());
}

/// Return the sorted sequence of the distinct characters of the specified
/// `spec` and the specified `extra` character, using the scratch allocator.
bsl::string sortedUnique(const char *spec, char extra)
{
    bsl::string all(spec, g_scratch_p);
    all.push_back(extra);
    return sortedUnique(all.c_str());
}

/// Return the sorted sequence of the distinct characters of the first
/// specified `length` characters of the specified `spec`, using the scratch
/// allocator.
bsl::string sortedUniquePrefix(const char *spec, int length)
{
    bsl::string prefix(spec, length, g_scratch_p);
    return sortedUnique(prefix.c_str());
}

/// Return `true` if the elements of the specified `object`, in order, have
/// the identifiers given by the characters of the specified `expected`
/// string, every element uses the specified `allocator`, and `size` and
/// `empty` agree; and `false` otherwise.
template <class OBJ>
bool verifySpec(const OBJ&        object,
                const char       *expected,
                bslma::Allocator *allocator)
{
    const bsl::size_t length = bsl::strlen(expected);

    if (object.size() != length || object.empty() != (0 == length)) {
        return false;                                                 // RETURN
    }
    if (static_cast<bsl::size_t>(object.end() - object.begin()) != length) {
        return false;                                                 // RETURN
    }
    for (bsl::size_t i = 0; i < length; ++i) {
        if (TTF::getIdentifier(object.begin()[i]) != expected[i]) {
            return false;                                             // RETURN
        }
        if (!usesAllocator(object.begin()[i], allocator)) {
            return false;                                             // RETURN
        }
    }
    return true;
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

/// Return `true` if the specified `object` holds exactly the entries of the
/// specified `model`, in order, and `false` otherwise.
template <class OBJ, class MODEL>
bool equalsModel(const OBJ& object, const MODEL& model)
{
    if (object.size() != model.size()) {
        return false;                                                 // RETURN
    }
    typename MODEL::const_iterator mit = model.begin();
    for (typename OBJ::const_iterator it = object.begin();
         it != object.end();
         ++it, ++mit) {
        if (!(it->first == mit->first && it->second == mit->second)) {
            return false;                                             // RETURN
        }
    }
    return true;
}

                            // ====================
                            // class ExceptionGuard
                            // ====================

/// This class verifies, on destruction, that the object it guards has the
/// value given by a spec string unless `release` was called; if the guard
/// permits it, the object may instead be empty (the basic guarantee of
/// `bdlc::SortedVectorImp`, which clears itself if an element shift
/// throws).
template <class OBJ>
class ExceptionGuard {

    // DATA
    const OBJ        *d_object_p;   // guarded object, or 0 if released
    const char       *d_expected;   // expected identifiers
    bool              d_mayClear;   // `true` if the object may be empty
    bslma::Allocator *d_allocator;  // allocator of the elements
    int               d_line;       // line of the test

  public:
    // CREATORS

    /// Create a guard for the specified `object`, which must have the
    /// value given by the specified `expected` spec (whose elements use the
    /// specified `allocator`) if an exception propagates, or, if the
    /// specified `mayClear` is `true`, may instead be empty.  Report
    /// failures with the specified `line`.
    ExceptionGuard(const OBJ        *object,
                   const char       *expected,
                   bool              mayClear,
                   bslma::Allocator *allocator,
                   int               line)
    : d_object_p(object)
    , d_expected(expected)
    , d_mayClear(mayClear)
    , d_allocator(allocator)
    , d_line(line)
    {
    }

    /// Verify the guarded object, unless released, and destroy this guard.
    ~ExceptionGuard()
    {
        if (d_object_p) {
            const bool ok = verifySpec(*d_object_p, d_expected, d_allocator)
                         || (d_mayClear && d_object_p->empty());
            ASSERTV(d_line, d_expected, ok);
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
//                       GENERATOR FUNCTIONS
// ----------------------------------------------------------------------------
// The generator language is a sequence of uppercase letters.  Each letter
// `A`..`Z` inserts the element whose `bsltf` identifier is the letter's
// character code, using the primary manipulator `insert(MovableRef<ENTRY>)`.
// A letter may appear more than once: inserting a present key is a no-op.
//
// Spec           Object, in order
// -------------  ----------------------------------------------------------
// ""             empty
// "A"            A
// "CBA"          A B C
// "ABA"          A B
// ----------------------------------------------------------------------------

/// Configure the specified `object` according to the specified `spec`,
/// using only the primary manipulator `insert(MovableRef<ENTRY>)`.
/// Optionally specify a `false` `verboseFlag` to suppress diagnostics on an
/// invalid spec.  Return the index of the first invalid character, and a
/// negative value otherwise.
template <class OBJ>
int ggg(OBJ *object, const char *spec, bool verboseFlag = true)
{
    typedef typename OBJ::ContainerType::value_type Entry;

    for (int i = 0; spec[i]; ++i) {
        const char c = spec[i];
        if (c < 'A' || 'Z' < c) {
            if (verboseFlag) {
                cout << "Error, bad character ('" << c << "') in spec \""
                     << spec << "\" at position " << i << '.' << endl;
            }
            return i;                                                 // RETURN
        }
        TestValue<Entry> value(c);
        object->insert(MoveUtil::move(value.object()));
    }
    return -1;
}

/// Return, by reference, the specified `object` with its value adjusted
/// according to the specified `spec`.
template <class OBJ>
OBJ& gg(OBJ *object, const char *spec)
{
    ASSERTV(spec, ggg(object, spec) < 0);
    return *object;
}

/// Append to the specified `container` the elements identified by the
/// characters of the specified `spec`, in order (the `ggg` language applied
/// to a `bsl::vector`).
template <class TYPE>
void fillVector(bsl::vector<TYPE> *container, const char *spec)
{
    for (; *spec; ++spec) {
        TestValue<TYPE> value(*spec);
        container->push_back(MoveUtil::move(value.object()));
    }
}

// ============================================================================
//                     TEST DRIVER TEMPLATE
// ----------------------------------------------------------------------------

                            // =================
                            // struct TestDriver
                            // =================

/// This `struct` provides a namespace for test cases that are run for a
/// number of (template parameter) `TYPE` element types, using a set-like
/// instantiation of `bdlc::SortedVectorImp`.
template <class TYPE>
struct TestDriver {

    // TYPES
    typedef bdlc::SortedVectorImp<TYPE, TYPE, IdentityUtil, TestComparator>
                                                Obj;
    typedef typename Obj::ContainerType         Container;
    typedef typename Obj::iterator              Iter;
    typedef typename Obj::const_iterator        CIter;
    typedef bsltf::TestValuesArray<TYPE>        Values;

    // CONSTANTS

    /// `true` if shifting elements of `TYPE` cannot throw, so that single
    /// insertions and erasures provide the strong guarantee.
    static const bool k_NOTHROW_SHIFT =
                            bslmf::IsBitwiseMoveable<TYPE>::value
                         || bsl::is_nothrow_move_constructible<TYPE>::value;

    // CLASS METHODS

    /// Test the primary manipulators.
    static void testCase2();

    /// Test the generator functions.
    static void testCase3();

    /// Test the basic accessors.
    static void testCase4();

    /// Test the equality operators.
    static void testCase6();

    /// Test the copy constructor.
    static void testCase7();

    /// Test `swap`.
    static void testCase8();

    /// Test copy assignment.
    static void testCase9();

    /// Test the move constructors and move assignment.
    static void testCase10();

    /// Test the lookup methods.
    static void testCase11();

    /// Test the single-element `insert` and `insertAt` overloads that take
    /// a `MovableRef`.
    static void testCase12Move();

    /// Test the single-element `insert` and `insertAt` overloads that take
    /// a `const` reference, including aliasing.
    static void testCase12Copy();

    /// Test `emplace` and `emplace_hint`.
    static void testCase13();

    /// Test range insertion.
    static void testCase14();

    /// Test the `erase` methods.
    static void testCase15();

    /// Test the sorted-unique constructor, `extract`, `replace`, `reserve`,
    /// and `shrink_to_fit`.
    static void testCase16();
};

template <class TYPE>
void TestDriver<TYPE>::testCase2()
{
    const char *NAME = bsls::NameOf<TYPE>().name();
    if (veryVerbose) { P(NAME) }

    for (int ti = 0; ti < NUM_DEFAULT_DATA; ++ti) {
        const int         LINE    = DEFAULT_DATA[ti].d_line;
        const char *const SPEC    = DEFAULT_DATA[ti].d_spec;
        const char *const RESULTS = DEFAULT_DATA[ti].d_results;

        bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator         da("default", veryVeryVeryVerbose);
        bslma::DefaultAllocatorGuard dag(&da);

        {
            Obj mX(TestComparator(LINE), &oa);  const Obj& X = mX;

            ASSERTV(NAME, LINE, &oa == X.get_allocator().mechanism());
            ASSERTV(NAME, LINE, LINE == X.comparator().id());
            ASSERTV(NAME, LINE, 0 == oa.numBlocksTotal());
            ASSERTV(NAME, LINE, verifySpec(X, "", &oa));

            // Insert each element of `SPEC` in turn, checking the value
            // after each insertion.

            for (int i = 0; SPEC[i]; ++i) {
                const bsl::string BEFORE = sortedUniquePrefix(SPEC, i);
                const bsl::string AFTER  = sortedUniquePrefix(SPEC, i + 1);
                const bool        IS_NEW = BEFORE.size() != AFTER.size();

                TestValue<TYPE>          value(SPEC[i]);
                bsl::pair<Iter, bool>    rc =
                                     mX.insert(MoveUtil::move(value.object()));

                ASSERTV(NAME, LINE, i, IS_NEW == rc.second);
                ASSERTV(NAME, LINE, i,
                        SPEC[i] == TTF::getIdentifier(*rc.first));
                ASSERTV(NAME, LINE, i, verifySpec(X, AFTER.c_str(), &oa));
            }
            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
            ASSERTV(NAME, LINE, LINE == X.comparator().id());

            // `clear` removes every element and keeps the capacity.

            const bsl::size_t CAPACITY = X.capacity();
            mX.clear();
            ASSERTV(NAME, LINE, verifySpec(X, "", &oa));
            ASSERTV(NAME, LINE, CAPACITY == X.capacity());

            // The object can be reused after `clear`.

            gg(&mX, SPEC);
            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
        }
        ASSERTV(NAME, LINE, 0 == oa.numBlocksInUse());
        ASSERTV(NAME, LINE, 0 == da.numBlocksTotal());

        // Exception safety: each insertion from each prefix of `SPEC`.

        for (int i = 0; SPEC[i]; ++i) {
            const bsl::string PREFIX(SPEC, i, g_scratch_p);
            const bsl::string BEFORE = sortedUnique(PREFIX.c_str());
            const bsl::string AFTER  = sortedUniquePrefix(SPEC, i + 1);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                oa.setAllocationLimit(-1);
                Obj mX(TestComparator(), &oa);  const Obj& X = mX;
                gg(&mX, PREFIX.c_str());
                TestValue<TYPE> value(SPEC[i]);
                oa.setAllocationLimit(bslmaExceptionCounter);

                ExceptionGuard<Obj> guard(&X,
                                          BEFORE.c_str(),
                                          !k_NOTHROW_SHIFT,
                                          &oa,
                                          LINE);
                mX.insert(MoveUtil::move(value.object()));
                guard.release();

                ASSERTV(NAME, LINE, i, verifySpec(X, AFTER.c_str(), &oa));
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
        }
        ASSERTV(NAME, LINE, 0 == oa.numBlocksInUse());
        ASSERTV(NAME, LINE, 0 == da.numBlocksTotal());
    }
}

template <class TYPE>
void TestDriver<TYPE>::testCase3()
{
    const char *NAME = bsls::NameOf<TYPE>().name();
    if (veryVerbose) { P(NAME) }

    bslma::TestAllocator oa("object", veryVeryVeryVerbose);

    for (int ti = 0; ti < NUM_DEFAULT_DATA; ++ti) {
        const int         LINE    = DEFAULT_DATA[ti].d_line;
        const char *const SPEC    = DEFAULT_DATA[ti].d_spec;
        const char *const RESULTS = DEFAULT_DATA[ti].d_results;

        Obj mX(TestComparator(), &oa);  const Obj& X = mX;

        ASSERTV(NAME, LINE, 0 > ggg(&mX, SPEC));
        ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));

        Obj        mY(TestComparator(), &oa);
        const Obj& Y = gg(&mY, SPEC);
        ASSERTV(NAME, LINE, &Y == &mY);
        ASSERTV(NAME, LINE, verifySpec(Y, RESULTS, &oa));
    }

    static const struct {
        int         d_line;   // source line number
        const char *d_spec;   // specification string
        int         d_index;  // offending character index, or -1
    } DATA[] = {
        //LINE  SPEC      INDEX
        //----  --------  -----
        { L_,   "",       -1    },
        { L_,   "A",      -1    },
        { L_,   "Z",      -1    },
        { L_,   "a",       0    },
        { L_,   "@",       0    },
        { L_,   "[",       0    },
        { L_,   "AB1",     2    },
        { L_,   "A B",     1    },
    };
    const int NUM_DATA = sizeof DATA / sizeof *DATA;

    for (int ti = 0; ti < NUM_DATA; ++ti) {
        const int         LINE  = DATA[ti].d_line;
        const char *const SPEC  = DATA[ti].d_spec;
        const int         INDEX = DATA[ti].d_index;

        Obj mX(TestComparator(), &oa);

        ASSERTV(NAME, LINE, INDEX == ggg(&mX, SPEC, veryVerbose));
    }
}

template <class TYPE>
void TestDriver<TYPE>::testCase4()
{
    const char *NAME = bsls::NameOf<TYPE>().name();
    if (veryVerbose) { P(NAME) }

    bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);

    for (int ti = 0; ti < NUM_DEFAULT_DATA; ++ti) {
        const int         LINE    = DEFAULT_DATA[ti].d_line;
        const char *const SPEC    = DEFAULT_DATA[ti].d_spec;
        const char *const RESULTS = DEFAULT_DATA[ti].d_results;
        const bsl::size_t LENGTH  = bsl::strlen(RESULTS);

        Obj mX(TestComparator(LINE), &oa);  const Obj& X = gg(&mX, SPEC);

        bslma::TestAllocatorMonitor oam(&oa);

        // `const` accessors

        ASSERTV(NAME, LINE, LENGTH == X.size());
        ASSERTV(NAME, LINE, (0 == LENGTH) == X.empty());
        ASSERTV(NAME, LINE, LENGTH <= X.capacity());
        ASSERTV(NAME, LINE, X.size() <= X.max_size());
        ASSERTV(NAME, LINE, X.container().max_size() == X.max_size());
        ASSERTV(NAME, LINE, LINE == X.comparator().id());
        ASSERTV(NAME, LINE, &oa == X.get_allocator().mechanism());
        ASSERTV(NAME, LINE, X.container().size() == LENGTH);
        ASSERTV(NAME, LINE, X.container().capacity() == X.capacity());
        ASSERTV(NAME, LINE, &oa ==
                           X.container().get_allocator().mechanism());

        const CIter B = X.begin();
        const CIter E = X.end();
        ASSERTV(NAME, LINE, LENGTH == static_cast<bsl::size_t>(E - B));
        ASSERTV(NAME, LINE, X.container().begin() == B);
        ASSERTV(NAME, LINE, X.container().end()   == E);

        bsl::size_t i = 0;
        for (CIter it = B; it != E; ++it, ++i) {
            ASSERTV(NAME, LINE, i, RESULTS[i] == TTF::getIdentifier(*it));
        }
        ASSERTV(NAME, LINE, LENGTH == i);

        // Non-`const` `begin` and `end` refer to the same elements.

        ASSERTV(NAME, LINE, B == mX.begin());
        ASSERTV(NAME, LINE, E == mX.end());

        ASSERTV(NAME, LINE, oam.isTotalSame());
    }
    ASSERTV(NAME, 0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase6()
{
    const char *NAME = bsls::NameOf<TYPE>().name();
    if (veryVerbose) { P(NAME) }

    bslma::TestAllocator         oa1("object1", veryVeryVeryVerbose);
    bslma::TestAllocator         oa2("object2", veryVeryVeryVerbose);
    bslma::TestAllocator         da("default",  veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);

    for (int ti = 0; ti < NUM_DEFAULT_DATA; ++ti) {
        const int         LINE1    = DEFAULT_DATA[ti].d_line;
        const char *const SPEC1    = DEFAULT_DATA[ti].d_spec;
        const char *const RESULTS1 = DEFAULT_DATA[ti].d_results;

        Obj mX(TestComparator(1), &oa1);  const Obj& X = gg(&mX, SPEC1);

        // Reflexivity

        ASSERTV(NAME, LINE1,   X == X);
        ASSERTV(NAME, LINE1, !(X != X));

        for (int tj = 0; tj < NUM_DEFAULT_DATA; ++tj) {
            const int         LINE2    = DEFAULT_DATA[tj].d_line;
            const char *const SPEC2    = DEFAULT_DATA[tj].d_spec;
            const char *const RESULTS2 = DEFAULT_DATA[tj].d_results;

            const bool EXP = 0 == bsl::strcmp(RESULTS1, RESULTS2);

            // The allocator and the comparator are not salient.

            Obj mY(TestComparator(2), &oa2);  const Obj& Y = gg(&mY, SPEC2);

            bslma::TestAllocatorMonitor oam1(&oa1);
            bslma::TestAllocatorMonitor oam2(&oa2);

            ASSERTV(NAME, LINE1, LINE2,  EXP == (X == Y));
            ASSERTV(NAME, LINE1, LINE2,  EXP == (Y == X));
            ASSERTV(NAME, LINE1, LINE2, !EXP == (X != Y));
            ASSERTV(NAME, LINE1, LINE2, !EXP == (Y != X));

            ASSERTV(NAME, LINE1, LINE2, oam1.isTotalSame());
            ASSERTV(NAME, LINE1, LINE2, oam2.isTotalSame());
        }
    }
    ASSERTV(NAME, 0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase7()
{
    const char *NAME = bsls::NameOf<TYPE>().name();
    if (veryVerbose) { P(NAME) }

    bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
    bslma::TestAllocator         sa("source",  veryVeryVeryVerbose);
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);

    for (int ti = 0; ti < NUM_DEFAULT_DATA; ++ti) {
        const int         LINE    = DEFAULT_DATA[ti].d_line;
        const char *const SPEC    = DEFAULT_DATA[ti].d_spec;
        const char *const RESULTS = DEFAULT_DATA[ti].d_results;

        Obj mZ(TestComparator(LINE), &sa);  const Obj& Z = gg(&mZ, SPEC);

        bslma::TestAllocatorMonitor sam(&sa);

        BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
            const Obj X(Z, &oa);

            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
            ASSERTV(NAME, LINE, Z == X);
            ASSERTV(NAME, LINE, LINE == X.comparator().id());
            ASSERTV(NAME, LINE, &oa == X.get_allocator().mechanism());
        } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

        // The source is unchanged and allocated nothing.

        ASSERTV(NAME, LINE, verifySpec(Z, RESULTS, &sa));
        ASSERTV(NAME, LINE, sam.isTotalSame());
        ASSERTV(NAME, LINE, 0 == oa.numBlocksInUse());
    }
    ASSERTV(NAME, 0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase8()
{
    const char *NAME = bsls::NameOf<TYPE>().name();
    if (veryVerbose) { P(NAME) }

    bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
    bslma::TestAllocator         oa2("other",  veryVeryVeryVerbose);
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);

    for (int ti = 0; ti < NUM_DEFAULT_DATA; ++ti) {
        const int         LINE1    = DEFAULT_DATA[ti].d_line;
        const char *const SPEC1    = DEFAULT_DATA[ti].d_spec;
        const char *const RESULTS1 = DEFAULT_DATA[ti].d_results;

        // Self-swap (aliasing) is a no-op that allocates nothing.

        {
            Obj mX(TestComparator(1), &oa);  const Obj& X = gg(&mX, SPEC1);

            bslma::TestAllocatorMonitor oam(&oa);

            mX.swap(mX);
            ASSERTV(NAME, LINE1, verifySpec(X, RESULTS1, &oa));
            ASSERTV(NAME, LINE1, 1 == X.comparator().id());

            bdlc::swap(mX, mX);
            ASSERTV(NAME, LINE1, verifySpec(X, RESULTS1, &oa));
            ASSERTV(NAME, LINE1, oam.isTotalSame());
        }

        for (int tj = 0; tj < NUM_DEFAULT_DATA; ++tj) {
            const int         LINE2    = DEFAULT_DATA[tj].d_line;
            const char *const SPEC2    = DEFAULT_DATA[tj].d_spec;
            const char *const RESULTS2 = DEFAULT_DATA[tj].d_results;

            // Member and free `swap` with equal allocators exchange values
            // and comparators without allocating.

            {
                Obj        mX(TestComparator(1), &oa);
                const Obj& X = gg(&mX, SPEC1);
                Obj        mY(TestComparator(2), &oa);
                const Obj& Y = gg(&mY, SPEC2);

                const CIter XB = X.begin();
                const CIter YB = Y.begin();

                bslma::TestAllocatorMonitor oam(&oa);

                mX.swap(mY);
                ASSERTV(NAME, LINE1, LINE2, verifySpec(X, RESULTS2, &oa));
                ASSERTV(NAME, LINE1, LINE2, verifySpec(Y, RESULTS1, &oa));
                ASSERTV(NAME, LINE1, LINE2, 2 == X.comparator().id());
                ASSERTV(NAME, LINE1, LINE2, 1 == Y.comparator().id());

                // Iterators remain valid and refer to the other object.

                ASSERTV(NAME, LINE1, LINE2, YB == X.begin());
                ASSERTV(NAME, LINE1, LINE2, XB == Y.begin());

                bdlc::swap(mX, mY);
                ASSERTV(NAME, LINE1, LINE2, verifySpec(X, RESULTS1, &oa));
                ASSERTV(NAME, LINE1, LINE2, verifySpec(Y, RESULTS2, &oa));
                ASSERTV(NAME, LINE1, LINE2, 1 == X.comparator().id());
                ASSERTV(NAME, LINE1, LINE2, oam.isTotalSame());
            }

            // Free `swap` with unequal allocators exchanges values (and
            // comparators); each object keeps its allocator.

            {
                Obj        mX(TestComparator(1), &oa);
                const Obj& X = gg(&mX, SPEC1);
                Obj        mY(TestComparator(2), &oa2);
                const Obj& Y = gg(&mY, SPEC2);

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    bdlc::swap(mX, mY);
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                ASSERTV(NAME, LINE1, LINE2, verifySpec(X, RESULTS2, &oa));
                ASSERTV(NAME, LINE1, LINE2, verifySpec(Y, RESULTS1, &oa2));
                ASSERTV(NAME, LINE1, LINE2, 2 == X.comparator().id());
                ASSERTV(NAME, LINE1, LINE2, 1 == Y.comparator().id());
                ASSERTV(NAME, LINE1, LINE2,
                        &oa  == X.get_allocator().mechanism());
                ASSERTV(NAME, LINE1, LINE2,
                        &oa2 == Y.get_allocator().mechanism());
            }
        }
    }
    ASSERTV(NAME, 0 == oa.numBlocksInUse());
    ASSERTV(NAME, 0 == oa2.numBlocksInUse());
    ASSERTV(NAME, 0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase9()
{
    const char *NAME = bsls::NameOf<TYPE>().name();
    if (veryVerbose) { P(NAME) }

    bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
    bslma::TestAllocator         sa("source",  veryVeryVeryVerbose);
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);

    for (int ti = 0; ti < NUM_DEFAULT_DATA; ++ti) {
        const int         LINE1    = DEFAULT_DATA[ti].d_line;
        const char *const SPEC1    = DEFAULT_DATA[ti].d_spec;
        const char *const RESULTS1 = DEFAULT_DATA[ti].d_results;

        // Self-assignment (aliasing) is a no-op.

        {
            Obj mX(TestComparator(1), &oa);  const Obj& X = gg(&mX, SPEC1);

            bslma::TestAllocatorMonitor oam(&oa);

            Obj *mR = &(mX = X);
            ASSERTV(NAME, LINE1, mR == &mX);
            ASSERTV(NAME, LINE1, verifySpec(X, RESULTS1, &oa));
            ASSERTV(NAME, LINE1, oam.isTotalSame());
        }

        for (int tj = 0; tj < NUM_DEFAULT_DATA; ++tj) {
            const int         LINE2    = DEFAULT_DATA[tj].d_line;
            const char *const SPEC2    = DEFAULT_DATA[tj].d_spec;

            Obj mZ(TestComparator(1), &sa);  const Obj& Z = gg(&mZ, SPEC1);
            Obj mX(TestComparator(2), &oa);  const Obj& X = gg(&mX, SPEC2);

            const bsl::string ORIGINAL = sortedUnique(SPEC2);

            bslma::TestAllocatorMonitor sam(&sa);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                ExceptionGuard<Obj> guard(&X,
                                          ORIGINAL.c_str(),
                                          false,
                                          &oa,
                                          LINE2);
                Obj                *mR = &(mX = Z);
                guard.release();

                ASSERTV(NAME, LINE1, LINE2, mR == &mX);
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(NAME, LINE1, LINE2, verifySpec(X, RESULTS1, &oa));
            ASSERTV(NAME, LINE1, LINE2, Z == X);
            ASSERTV(NAME, LINE1, LINE2, 1 == X.comparator().id());
            ASSERTV(NAME, LINE1, LINE2,
                    &oa == X.get_allocator().mechanism());
            ASSERTV(NAME, LINE1, LINE2, verifySpec(Z, RESULTS1, &sa));
            ASSERTV(NAME, LINE1, LINE2, sam.isTotalSame());
        }
    }
    ASSERTV(NAME, 0 == oa.numBlocksInUse());
    ASSERTV(NAME, 0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase10()
{
    const char *NAME = bsls::NameOf<TYPE>().name();
    if (veryVerbose) { P(NAME) }

    bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
    bslma::TestAllocator         oa2("other",  veryVeryVeryVerbose);
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);

    for (int ti = 0; ti < NUM_DEFAULT_DATA; ++ti) {
        const int         LINE    = DEFAULT_DATA[ti].d_line;
        const char *const SPEC    = DEFAULT_DATA[ti].d_spec;
        const char *const RESULTS = DEFAULT_DATA[ti].d_results;

        // Move constructor: constant time, no allocation, same allocator.

        {
            Obj         mZ(TestComparator(LINE), &oa);  gg(&mZ, SPEC);
            const CIter B = mZ.begin();

            bslma::TestAllocatorMonitor oam(&oa);

            const Obj X(MoveUtil::move(mZ));

            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
            ASSERTV(NAME, LINE, LINE == X.comparator().id());
            ASSERTV(NAME, LINE, &oa == X.get_allocator().mechanism());
            ASSERTV(NAME, LINE, B == X.begin());
            ASSERTV(NAME, LINE, oam.isTotalSame());
        }

        // Extended move constructor with the same allocator.

        {
            Obj         mZ(TestComparator(LINE), &oa);  gg(&mZ, SPEC);
            const CIter B = mZ.begin();

            bslma::TestAllocatorMonitor oam(&oa);

            const Obj X(MoveUtil::move(mZ), &oa);

            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
            ASSERTV(NAME, LINE, LINE == X.comparator().id());
            ASSERTV(NAME, LINE, B == X.begin());
            ASSERTV(NAME, LINE, oam.isTotalSame());
        }

        // Extended move constructor with a different allocator: the
        // elements are moved into new memory from the new allocator.

        {
            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                Obj mZ(TestComparator(LINE), &oa2);  gg(&mZ, SPEC);

                const Obj X(MoveUtil::move(mZ), &oa);

                ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
                ASSERTV(NAME, LINE, LINE == X.comparator().id());
                ASSERTV(NAME, LINE, &oa == X.get_allocator().mechanism());
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
        }

        for (int tj = 0; tj < NUM_DEFAULT_DATA; ++tj) {
            const int         LINE2    = DEFAULT_DATA[tj].d_line;
            const char *const SPEC2    = DEFAULT_DATA[tj].d_spec;

            // Move assignment with the same allocator: no allocation, and
            // the elements of the source are adopted.

            {
                Obj         mZ(TestComparator(1), &oa);  gg(&mZ, SPEC);
                Obj         mX(TestComparator(2), &oa);
                const Obj&  X = gg(&mX, SPEC2);
                const CIter B = mZ.begin();

                bslma::TestAllocatorMonitor oam(&oa);

                Obj *mR = &(mX = MoveUtil::move(mZ));

                ASSERTV(NAME, LINE, LINE2, mR == &mX);
                ASSERTV(NAME, LINE, LINE2, verifySpec(X, RESULTS, &oa));
                ASSERTV(NAME, LINE, LINE2, 1 == X.comparator().id());
                ASSERTV(NAME, LINE, LINE2, B == X.begin());
                ASSERTV(NAME, LINE, LINE2, oam.isTotalUp() == false);
            }

            // Move assignment with a different allocator.

            {
                Obj        mX(TestComparator(2), &oa);
                const Obj& X = gg(&mX, SPEC2);

                const bsl::string ORIGINAL = sortedUnique(SPEC2);

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    Obj mZ(TestComparator(1), &oa2);  gg(&mZ, SPEC);

                    ExceptionGuard<Obj> guard(&X,
                                              ORIGINAL.c_str(),
                                              false,
                                              &oa,
                                              LINE2);
                    mX = MoveUtil::move(mZ);
                    guard.release();
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                ASSERTV(NAME, LINE, LINE2, verifySpec(X, RESULTS, &oa));
                ASSERTV(NAME, LINE, LINE2, 1 == X.comparator().id());
                ASSERTV(NAME, LINE, LINE2,
                        &oa == X.get_allocator().mechanism());
            }
        }

        // Self move assignment (aliasing) is a no-op.

        {
            Obj mX(TestComparator(LINE), &oa);  const Obj& X = gg(&mX, SPEC);

            bslma::TestAllocatorMonitor oam(&oa);

            mX = MoveUtil::move(mX);
            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
            ASSERTV(NAME, LINE, oam.isTotalSame());
        }
    }
    ASSERTV(NAME, 0 == oa.numBlocksInUse());
    ASSERTV(NAME, 0 == oa2.numBlocksInUse());
    ASSERTV(NAME, 0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase11()
{
    const char *NAME = bsls::NameOf<TYPE>().name();
    if (veryVerbose) { P(NAME) }

    bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);

    for (int ti = 0; ti < NUM_DEFAULT_DATA; ++ti) {
        const int         LINE    = DEFAULT_DATA[ti].d_line;
        const char *const SPEC    = DEFAULT_DATA[ti].d_spec;
        const char *const RESULTS = DEFAULT_DATA[ti].d_results;
        const bsl::size_t LENGTH  = bsl::strlen(RESULTS);

        Obj mX(TestComparator(), &oa);  const Obj& X = gg(&mX, SPEC);

        bslma::TestAllocatorMonitor oam(&oa);

        // Look up every key from just below `A` to just above `Z`, both as
        // an element value and as a heterogeneous `LookupId`.

        for (char c = 'A' - 1; c <= 'Z' + 1; ++c) {
            const char *p   = bsl::strchr(RESULTS, c);
            const bool  HAS = 0 != c && 0 != p && '\0' != *p;

            bsl::size_t lower = 0;
            while (lower < LENGTH && RESULTS[lower] < c) {
                ++lower;
            }
            const bsl::size_t upper = HAS ? lower + 1 : lower;

            TestValue<TYPE> key(c);
            const TYPE&     K  = key.object();
            const LookupId  LK(c);

            const CIter XB = X.begin();
            const Iter  MB = mX.begin();

            ASSERTV(NAME, LINE, c, HAS == X.contains(K));
            ASSERTV(NAME, LINE, c, HAS == X.contains(LK));
            ASSERTV(NAME, LINE, c, (HAS ? 1u : 0u) == X.count(K));
            ASSERTV(NAME, LINE, c, (HAS ? 1u : 0u) == X.count(LK));

            const CIter EXP_FIND = HAS ? XB + lower : X.end();
            ASSERTV(NAME, LINE, c, EXP_FIND == X.find(K));
            ASSERTV(NAME, LINE, c, EXP_FIND == X.find(LK));
            ASSERTV(NAME, LINE, c, EXP_FIND == CIter(mX.find(K)));
            ASSERTV(NAME, LINE, c, EXP_FIND == CIter(mX.find(LK)));

            ASSERTV(NAME, LINE, c, XB + lower == X.lower_bound(K));
            ASSERTV(NAME, LINE, c, XB + lower == X.lower_bound(LK));
            ASSERTV(NAME, LINE, c, MB + lower == mX.lower_bound(K));
            ASSERTV(NAME, LINE, c, MB + lower == mX.lower_bound(LK));

            ASSERTV(NAME, LINE, c, XB + upper == X.upper_bound(K));
            ASSERTV(NAME, LINE, c, XB + upper == X.upper_bound(LK));
            ASSERTV(NAME, LINE, c, MB + upper == mX.upper_bound(K));
            ASSERTV(NAME, LINE, c, MB + upper == mX.upper_bound(LK));

            const bsl::pair<CIter, CIter> CR = X.equal_range(K);
            ASSERTV(NAME, LINE, c, XB + lower == CR.first);
            ASSERTV(NAME, LINE, c, XB + upper == CR.second);

            const bsl::pair<CIter, CIter> CLR = X.equal_range(LK);
            ASSERTV(NAME, LINE, c, XB + lower == CLR.first);
            ASSERTV(NAME, LINE, c, XB + upper == CLR.second);

            const bsl::pair<Iter, Iter> MR = mX.equal_range(K);
            ASSERTV(NAME, LINE, c, MB + lower == MR.first);
            ASSERTV(NAME, LINE, c, MB + upper == MR.second);

            const bsl::pair<Iter, Iter> MLR = mX.equal_range(LK);
            ASSERTV(NAME, LINE, c, MB + lower == MLR.first);
            ASSERTV(NAME, LINE, c, MB + upper == MLR.second);
        }

        // Lookup takes `O[log(n)]` comparisons.

        g_numCompares = 0;
        TestValue<TYPE> key('M');
        X.find(key.object());
        int limit = 2;
        for (bsl::size_t n = LENGTH; n; n /= 2) {
            ++limit;
        }
        ASSERTV(NAME, LINE, g_numCompares, g_numCompares <= limit);

        ASSERTV(NAME, LINE, oam.isTotalSame());
    }
    ASSERTV(NAME, 0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase12Move()
{
    const char *NAME = bsls::NameOf<TYPE>().name();
    if (veryVerbose) { P(NAME) }

    bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);

    for (int ti = 0; ti < NUM_DEFAULT_DATA; ++ti) {
        const int         LINE    = DEFAULT_DATA[ti].d_line;
        const char *const SPEC    = DEFAULT_DATA[ti].d_spec;
        const char *const RESULTS = DEFAULT_DATA[ti].d_results;
        const int         LENGTH  = static_cast<int>(bsl::strlen(RESULTS));

        for (char c = 'A'; c <= 'Z'; ++c) {
            const bool        HAS = 0 != bsl::strchr(RESULTS, c);
            const bsl::string AFTER = sortedUnique(RESULTS, c);
            const int         POS = static_cast<int>(AFTER.find(c));

            // Try every hint (the correct one is `POS`), and no hint.

            for (int hint = -1; hint <= LENGTH; ++hint) {
                for (int method = 0; method < 3; ++method) {
                    // 0: insert(MovableRef)  1: insert(hint, MovableRef)
                    // 2: insertAt(position, MovableRef)

                    if (0 == method && 0 <= hint) {
                        continue;                                   // CONTINUE
                    }
                    if (0 != method && 0 > hint) {
                        continue;                                   // CONTINUE
                    }
                    if (2 == method && (HAS || hint != POS)) {
                        continue;                                   // CONTINUE
                    }

                    BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                        oa.setAllocationLimit(-1);
                        Obj             mX(TestComparator(), &oa);
                        const Obj&      X = gg(&mX, SPEC);
                        TestValue<TYPE> value(c);
                        const CIter     HINT =
                                         X.begin() + (0 > hint ? 0 : hint);
                        oa.setAllocationLimit(bslmaExceptionCounter);

                        ExceptionGuard<Obj> guard(&X,
                                                  RESULTS,
                                                  !k_NOTHROW_SHIFT,
                                                  &oa,
                                                  LINE);

                        g_numCompares = 0;

                        Iter result;
                        bool inserted = true;
                        if (0 == method) {
                            bsl::pair<Iter, bool> rc =
                                     mX.insert(MoveUtil::move(value.object()));
                            result   = rc.first;
                            inserted = rc.second;
                        }
                        else if (1 == method) {
                            result = mX.insert(HINT,
                                             MoveUtil::move(value.object()));
                        }
                        else {
                            result = mX.insertAt(HINT,
                                             MoveUtil::move(value.object()));
                        }
                        guard.release();

                        if (0 == method) {
                            ASSERTV(NAME, LINE, c, !HAS == inserted);
                        }
                        if (0 != method && !HAS && hint == POS) {
                            // A correct hint needs at most two comparisons
                            // (twice as many in safe mode, where `insertAt`
                            // checks the position again).

                            ASSERTV(NAME, LINE, c, g_numCompares,
                                    g_numCompares <= k_HINT_COMPARES);
                        }
                        ASSERTV(NAME, LINE, c, hint, method,
                                X.begin() + POS == result);
                        ASSERTV(NAME, LINE, c, hint, method,
                                verifySpec(X, AFTER.c_str(), &oa));
                    } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
                }
            }
        }
    }
    ASSERTV(NAME, 0 == oa.numBlocksInUse());
    ASSERTV(NAME, 0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase12Copy()
{
    const char *NAME = bsls::NameOf<TYPE>().name();
    if (veryVerbose) { P(NAME) }

    bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);

    for (int ti = 0; ti < NUM_DEFAULT_DATA; ++ti) {
        const int         LINE    = DEFAULT_DATA[ti].d_line;
        const char *const SPEC    = DEFAULT_DATA[ti].d_spec;
        const char *const RESULTS = DEFAULT_DATA[ti].d_results;
        const int         LENGTH  = static_cast<int>(bsl::strlen(RESULTS));

        for (char c = 'A'; c <= 'Z'; ++c) {
            const bool        HAS = 0 != bsl::strchr(RESULTS, c);
            const bsl::string AFTER = sortedUnique(RESULTS, c);
            const int         POS = static_cast<int>(AFTER.find(c));

            for (int hint = -1; hint <= LENGTH; ++hint) {
                for (int method = 0; method < 3; ++method) {
                    // 0: insert(const&)  1: insert(hint, const&)
                    // 2: insertAt(position, const&)

                    if (0 == method && 0 <= hint) {
                        continue;                                   // CONTINUE
                    }
                    if (0 != method && 0 > hint) {
                        continue;                                   // CONTINUE
                    }
                    if (2 == method && (HAS || hint != POS)) {
                        continue;                                   // CONTINUE
                    }

                    BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                        oa.setAllocationLimit(-1);
                        Obj             mX(TestComparator(), &oa);
                        const Obj&      X = gg(&mX, SPEC);
                        TestValue<TYPE> value(c);
                        const TYPE&     V = value.object();
                        const CIter     HINT =
                                         X.begin() + (0 > hint ? 0 : hint);
                        oa.setAllocationLimit(bslmaExceptionCounter);

                        ExceptionGuard<Obj> guard(&X,
                                                  RESULTS,
                                                  !k_NOTHROW_SHIFT,
                                                  &oa,
                                                  LINE);

                        Iter result;
                        bool inserted = true;
                        if (0 == method) {
                            bsl::pair<Iter, bool> rc = mX.insert(V);
                            result   = rc.first;
                            inserted = rc.second;
                        }
                        else if (1 == method) {
                            result = mX.insert(HINT, V);
                        }
                        else {
                            result = mX.insertAt(HINT, V);
                        }
                        guard.release();

                        if (0 == method) {
                            ASSERTV(NAME, LINE, c, !HAS == inserted);
                        }
                        ASSERTV(NAME, LINE, c, hint, method,
                                X.begin() + POS == result);
                        ASSERTV(NAME, LINE, c, hint, method,
                                verifySpec(X, AFTER.c_str(), &oa));

                        // The source value is unchanged.

                        ASSERTV(NAME, LINE, c, c == TTF::getIdentifier(V));
                    } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
                }
            }
        }

        // Aliasing: inserting an element of the container itself (with and
        // without a hint) finds it and changes nothing.

        Obj mX(TestComparator(), &oa);  const Obj& X = gg(&mX, SPEC);

        bslma::TestAllocatorMonitor oam(&oa);

        for (int i = 0; i < LENGTH; ++i) {
            const TYPE&           E  = X.begin()[i];
            bsl::pair<Iter, bool> rc = mX.insert(E);
            ASSERTV(NAME, LINE, i, !rc.second);
            ASSERTV(NAME, LINE, i, X.begin() + i == rc.first);

            for (int hint = 0; hint <= LENGTH; ++hint) {
                ASSERTV(NAME, LINE, i, hint,
                        X.begin() + i ==
                                    mX.insert(X.begin() + hint, X.begin()[i]));
            }
        }
        ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
        ASSERTV(NAME, LINE, oam.isTotalSame());
    }
    ASSERTV(NAME, 0 == oa.numBlocksInUse());
    ASSERTV(NAME, 0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase13()
{
    const char *NAME = bsls::NameOf<TYPE>().name();
    if (veryVerbose) { P(NAME) }

    bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);

    for (int ti = 0; ti < NUM_DEFAULT_DATA; ++ti) {
        const int         LINE    = DEFAULT_DATA[ti].d_line;
        const char *const SPEC    = DEFAULT_DATA[ti].d_spec;
        const char *const RESULTS = DEFAULT_DATA[ti].d_results;
        const int         LENGTH  = static_cast<int>(bsl::strlen(RESULTS));

        for (char c = 'A'; c <= 'Z'; c = static_cast<char>(c + 3)) {
            const bool        HAS = 0 != bsl::strchr(RESULTS, c);
            const bsl::string AFTER = sortedUnique(RESULTS, c);
            const int         POS = static_cast<int>(AFTER.find(c));

            for (int hint = -1; hint <= LENGTH; ++hint) {
                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    oa.setAllocationLimit(-1);
                    Obj             mX(TestComparator(), &oa);
                    const Obj&      X = gg(&mX, SPEC);
                    TestValue<TYPE> value(c);
                    oa.setAllocationLimit(bslmaExceptionCounter);

                    ExceptionGuard<Obj> guard(&X,
                                              RESULTS,
                                              !k_NOTHROW_SHIFT,
                                              &oa,
                                              LINE);

                    // The new element is created with the object
                    // allocator, by moving `value`.

                    Iter result;
                    if (0 > hint) {
                        bsl::pair<Iter, bool> rc =
                                    mX.emplace(MoveUtil::move(value.object()));
                        ASSERTV(NAME, LINE, c, !HAS == rc.second);
                        result = rc.first;
                    }
                    else {
                        result = mX.emplace_hint(
                                            X.begin() + hint,
                                            MoveUtil::move(value.object()));
                    }
                    guard.release();

                    ASSERTV(NAME, LINE, c, hint, X.begin() + POS == result);
                    ASSERTV(NAME, LINE, c, hint,
                            verifySpec(X, AFTER.c_str(), &oa));
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            }
        }
    }
    ASSERTV(NAME, 0 == oa.numBlocksInUse());
    ASSERTV(NAME, 0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase14()
{
    const char *NAME = bsls::NameOf<TYPE>().name();
    if (veryVerbose) { P(NAME) }

    bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);

    static const struct {
        int         d_line;    // source line number
        const char *d_range;   // inserted range (may repeat keys)
        bool        d_sorted;  // `d_range` is sorted and unique
    } RANGES[] = {
        //LINE  RANGE                  SORTED
        //----  ---------------------  ------
        { L_,   "",                    true   },
        { L_,   "A",                   true   },
        { L_,   "M",                   true   },
        { L_,   "Z",                   true   },
        { L_,   "AB",                  true   },
        { L_,   "BA",                  false  },
        { L_,   "AA",                  false  },
        { L_,   "ACEG",                true   },
        { L_,   "GECA",                false  },
        { L_,   "BDFHJ",               true   },
        { L_,   "JHFDBJHFDB",          false  },
        { L_,   "ABCDEFGHIJKLMNOPQRSTUVWXYZ",  true   },
        { L_,   "ZYXWVUTSRQPONMLKJIHGFEDCBA",  false  },
        { L_,   "QQQQ",                false  },
        { L_,   "WXYZ",                true   },
        { L_,   "XAXBXC",              false  },
    };
    const int NUM_RANGES = sizeof RANGES / sizeof *RANGES;

    for (int ti = 0; ti < NUM_DEFAULT_DATA; ++ti) {
        const int         LINE    = DEFAULT_DATA[ti].d_line;
        const char *const SPEC    = DEFAULT_DATA[ti].d_spec;
        const char *const RESULTS = DEFAULT_DATA[ti].d_results;

        for (int tj = 0; tj < NUM_RANGES; ++tj) {
            const int         LINE2  = RANGES[tj].d_line;
            const char *const RANGE  = RANGES[tj].d_range;
            const bool        SORTED = RANGES[tj].d_sorted;

            const bsl::string AFTER = sortedUnique(RESULTS, RANGE);

            for (int tagged = 0; tagged < 2; ++tagged) {
                if (tagged && !SORTED) {
                    continue;                                       // CONTINUE
                }

                // Range insertion provides the strong guarantee (copyable
                // elements are copied, not moved, out of the object).

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    oa.setAllocationLimit(-1);
                    Obj        mX(TestComparator(), &oa);
                    const Obj& X = gg(&mX, SPEC);
                    Values     values(RANGE, g_scratch_p);
                    oa.setAllocationLimit(bslmaExceptionCounter);

                    ExceptionGuard<Obj> guard(&X, RESULTS, false, &oa, LINE);

                    // `Values` iterators are single-pass input iterators.

                    if (tagged) {
                        mX.insert(bdlc::SortedUniqueTag(),
                                  values.begin(),
                                  values.end());
                    }
                    else {
                        mX.insert(values.begin(), values.end());
                    }
                    guard.release();

                    ASSERTV(NAME, LINE, LINE2, tagged,
                            verifySpec(X, AFTER.c_str(), &oa));
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

                // Forward (pointer) iterators, without exceptions.

                {
                    Obj        mX(TestComparator(), &oa);
                    const Obj& X = gg(&mX, SPEC);

                    bsl::vector<TYPE> values(g_scratch_p);
                    for (const char *p = RANGE; *p; ++p) {
                        TestValue<TYPE> value(*p);
                        values.push_back(value.object());
                    }
                    const TYPE *first = values.data();
                    const TYPE *last  = first + values.size();

                    if (tagged) {
                        mX.insert(bdlc::SortedUniqueTag(), first, last);
                    }
                    else {
                        mX.insert(first, last);
                    }
                    ASSERTV(NAME, LINE, LINE2, tagged,
                            verifySpec(X, AFTER.c_str(), &oa));
                }
            }
        }
    }
    ASSERTV(NAME, 0 == oa.numBlocksInUse());
    ASSERTV(NAME, 0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase15()
{
    const char *NAME = bsls::NameOf<TYPE>().name();
    if (veryVerbose) { P(NAME) }

    bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);

    for (int ti = 0; ti < NUM_DEFAULT_DATA; ++ti) {
        const int         LINE    = DEFAULT_DATA[ti].d_line;
        const char *const SPEC    = DEFAULT_DATA[ti].d_spec;
        const char *const RESULTS = DEFAULT_DATA[ti].d_results;
        const int         LENGTH  = static_cast<int>(bsl::strlen(RESULTS));

        // `erase(const_iterator)` at every position.

        for (int i = 0; i < LENGTH; ++i) {
            bsl::string after(RESULTS, g_scratch_p);
            after.erase(i, 1);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                oa.setAllocationLimit(-1);
                Obj               mX(TestComparator(), &oa);
                const Obj&        X = gg(&mX, SPEC);
                const bsl::size_t CAPACITY = X.capacity();
                oa.setAllocationLimit(bslmaExceptionCounter);

                ExceptionGuard<Obj> guard(&X,
                                          RESULTS,
                                          !k_NOTHROW_SHIFT,
                                          &oa,
                                          LINE);
                const Iter          result = mX.erase(X.begin() + i);
                guard.release();

                ASSERTV(NAME, LINE, i, X.begin() + i == result);
                ASSERTV(NAME, LINE, i, verifySpec(X, after.c_str(), &oa));
                ASSERTV(NAME, LINE, i, CAPACITY == X.capacity());
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
        }

        // `erase(const_iterator, const_iterator)` for every range.

        for (int i = 0; i <= LENGTH; ++i) {
            for (int j = i; j <= LENGTH; ++j) {
                bsl::string after(RESULTS, g_scratch_p);
                after.erase(i, j - i);

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    oa.setAllocationLimit(-1);
                    Obj        mX(TestComparator(), &oa);
                    const Obj& X = gg(&mX, SPEC);
                    oa.setAllocationLimit(bslmaExceptionCounter);

                    ExceptionGuard<Obj> guard(&X,
                                              RESULTS,
                                              !k_NOTHROW_SHIFT,
                                              &oa,
                                              LINE);
                    const Iter          result = mX.erase(X.begin() + i,
                                                 X.begin() + j);
                    guard.release();

                    ASSERTV(NAME, LINE, i, j, X.begin() + i == result);
                    ASSERTV(NAME, LINE, i, j,
                            verifySpec(X, after.c_str(), &oa));
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            }
        }

        // `eraseKey` for present and absent keys, including (aliasing) a
        // key that is an element of the container.

        for (char c = 'A' - 1; c <= 'Z' + 1; ++c) {
            const char *p   = bsl::strchr(RESULTS, c);
            const bool  HAS = 0 != p && '\0' != *p;

            bsl::string after(RESULTS, g_scratch_p);
            if (HAS) {
                after.erase(p - RESULTS, 1);
            }

            Obj             mX(TestComparator(), &oa);
            const Obj&      X = gg(&mX, SPEC);
            TestValue<TYPE> key(c);

            ASSERTV(NAME, LINE, c,
                    (HAS ? 1u : 0u) == mX.eraseKey(key.object()));
            ASSERTV(NAME, LINE, c, verifySpec(X, after.c_str(), &oa));

            if (!X.empty()) {
                const bsl::size_t SIZE = X.size();
                const int         ID   = TTF::getIdentifier(X.begin()[0]);
                ASSERTV(NAME, LINE, c, 1u == mX.eraseKey(X.begin()[0]));
                ASSERTV(NAME, LINE, c, SIZE - 1 == X.size());
                ASSERTV(NAME, LINE, c, !X.contains(LookupId(ID)));
            }
        }
    }
    ASSERTV(NAME, 0 == oa.numBlocksInUse());
    ASSERTV(NAME, 0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase16()
{
    const char *NAME = bsls::NameOf<TYPE>().name();
    if (veryVerbose) { P(NAME) }

    bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
    bslma::TestAllocator         oa2("other",  veryVeryVeryVerbose);
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);

    for (int ti = 0; ti < NUM_DEFAULT_DATA; ++ti) {
        const int         LINE    = DEFAULT_DATA[ti].d_line;
        const char *const RESULTS = DEFAULT_DATA[ti].d_results;
        const bsl::size_t LENGTH  = bsl::strlen(RESULTS);

        // Sorted-unique constructor, same allocator: adopts the vector in
        // constant time without allocating.

        {
            Container c(&oa);
            fillVector(&c, RESULTS);
            const TYPE *DATA = c.data();

            bslma::TestAllocatorMonitor oam(&oa);

            Obj        mX(bdlc::SortedUniqueTag(),
                   MoveUtil::move(c),
                   TestComparator(LINE),
                   &oa);
            const Obj& X = mX;

            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
            ASSERTV(NAME, LINE, LINE == X.comparator().id());
            ASSERTV(NAME, LINE, 0 == LENGTH || DATA == &*X.begin());
            ASSERTV(NAME, LINE, oam.isTotalSame());

            // `extract` returns the vector (same storage and allocator) and
            // leaves the object empty.

            Container e = mX.extract();
            ASSERTV(NAME, LINE, X.empty());
            ASSERTV(NAME, LINE, LENGTH == e.size());
            ASSERTV(NAME, LINE, 0 == LENGTH || DATA == e.data());
            ASSERTV(NAME, LINE, &oa == e.get_allocator().mechanism());
            ASSERTV(NAME, LINE, oam.isTotalSame());

            // `replace` with the same allocator adopts the vector.

            mX.replace(MoveUtil::move(e));
            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
            ASSERTV(NAME, LINE, 0 == LENGTH || DATA == &*X.begin());
            ASSERTV(NAME, LINE, oam.isTotalSame());

            // `reserve` and `shrink_to_fit` change only the capacity.

            mX.reserve(LENGTH + 10);
            ASSERTV(NAME, LINE, LENGTH + 10 <= X.capacity());
            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));

            mX.shrink_to_fit();
            ASSERTV(NAME, LINE, LENGTH == X.capacity());
            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
        }

        // Sorted-unique constructor and `replace` with a different
        // allocator: the elements are moved into memory from the object
        // allocator.

        {
            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                Container c(&oa2);
                fillVector(&c, RESULTS);

                Obj mX(bdlc::SortedUniqueTag(),
                       MoveUtil::move(c),
                       TestComparator(LINE),
                       &oa);
                ASSERTV(NAME, LINE, verifySpec(mX, RESULTS, &oa));
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            Obj mX(TestComparator(), &oa);  const Obj& X = gg(&mX, "XYZ");

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                Container c(&oa2);
                fillVector(&c, RESULTS);

                ExceptionGuard<Obj> guard(&X, "XYZ", true, &oa, LINE);
                mX.replace(MoveUtil::move(c));
                guard.release();
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
        }

        // `reserve` and `shrink_to_fit` provide the strong guarantee.

        {
            Obj mX(TestComparator(), &oa);  const Obj& X = gg(&mX, RESULTS);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                ExceptionGuard<Obj> guard(&X, RESULTS, false, &oa, LINE);
                mX.reserve(2 * LENGTH + 5);
                guard.release();
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            ASSERTV(NAME, LINE, 2 * LENGTH + 5 <= X.capacity());

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                ExceptionGuard<Obj> guard(&X, RESULTS, false, &oa, LINE);
                mX.shrink_to_fit();
                guard.release();
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            ASSERTV(NAME, LINE, LENGTH == X.capacity());
            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
        }
    }
    ASSERTV(NAME, 0 == oa.numBlocksInUse());
    ASSERTV(NAME, 0 == oa2.numBlocksInUse());
    ASSERTV(NAME, 0 == da.numBlocksTotal());
}

// ============================================================================
//                        BINARY-SEARCH VERIFICATION
// ----------------------------------------------------------------------------

/// Return the key of the (template parameter) type `KEY` having the
/// specified `value`, preserving order.
template <class KEY>
KEY makeOrderedKey(int value);

template <>
int makeOrderedKey<int>(int value)
{
    return value;
}

template <>
bsl::string makeOrderedKey<bsl::string>(int value)
{
    char buffer[16];
    bsl::snprintf(buffer, sizeof buffer, "k%06d", value + 100);
    return buffer;
}

/// For every size from 0 to the specified `maxSize`, build a set-like
/// `SortedVectorImp` of the (template parameter) `KEY` type holding the
/// even keys `0, 2, ..., 2 * (size - 1)`, and check that `lower_bound` and
/// `upper_bound` agree with `bsl::lower_bound` and `bsl::upper_bound` for
/// every key from -1 to `2 * size`.
template <class KEY>
void verifyBinarySearch(int maxSize)
{
    typedef bdlc::SortedVectorImp<KEY, KEY, IdentityUtil, bsl::less<KEY> >
                                                                   Imp;

    bslma::TestAllocator oa("object", veryVeryVeryVerbose);

    for (int size = 0; size <= maxSize; ++size) {
        bsl::vector<KEY> keys(&oa);
        for (int i = 0; i < size; ++i) {
            keys.push_back(makeOrderedKey<KEY>(2 * i));
        }
        Imp mX(bsl::less<KEY>(), &oa);  const Imp& X = mX;
        mX.insert(bdlc::SortedUniqueTag(), keys.begin(), keys.end());

        for (int k = -1; k <= 2 * size; ++k) {
            const KEY key = makeOrderedKey<KEY>(k);

            const bsl::ptrdiff_t LOWER =
                bsl::lower_bound(keys.begin(), keys.end(), key) - keys.begin();
            const bsl::ptrdiff_t UPPER =
                bsl::upper_bound(keys.begin(), keys.end(), key) - keys.begin();

            ASSERTV(size, k, LOWER == X.lower_bound(key) - X.begin());
            ASSERTV(size, k, UPPER == X.upper_bound(key) - X.begin());
        }
    }
}

// ============================================================================
//                       MAP-LIKE INSTANTIATION
// ----------------------------------------------------------------------------

typedef bsl::pair<int, int>                                   IntPair;
typedef bdlc::SortedVectorImp<int, IntPair, PairUtil, bsl::less<int> >
                                                              PairImp;
typedef bsl::pair<int, bsl::string>                           StringPair;
typedef bdlc::SortedVectorImp<int, StringPair, PairUtil, bsl::less<int> >
                                                              StringPairImp;

                              // ===============
                              // struct Triple
                              // ===============

/// This `struct` is an entry type constructible from three arguments, used
/// to test argument forwarding by `emplace`.
struct Triple {

    // DATA
    int d_key;     // key
    int d_second;  // second constructor argument
    int d_third;   // third constructor argument

    // CREATORS

    /// Create a `Triple` from the specified `key`, `second`, and `third`.
    Triple(int key, int second, int third)
    : d_key(key)
    , d_second(second)
    , d_third(third)
    {
    }
};

/// Return `true` if the specified `lhs` and `rhs` have the same members.
bool operator==(const Triple& lhs, const Triple& rhs)
{
    return lhs.d_key    == rhs.d_key
        && lhs.d_second == rhs.d_second
        && lhs.d_third  == rhs.d_third;
}

                            // =================
                            // struct TripleUtil
                            // =================

/// This utility provides the key of a `Triple` entry.
struct TripleUtil {

    // CLASS METHODS

    /// Return the key of the specified `entry`.
    static const int& key(const Triple& entry)
    {
        return entry.d_key;
    }
};

typedef bdlc::SortedVectorImp<int, Triple, TripleUtil, bsl::less<int> >
                                                              TripleImp;

// ============================================================================
//                            USAGE EXAMPLE
// ----------------------------------------------------------------------------

///Example 1: Implementing a Simple Ordered Set
/// - - - - - - - - - - - - - - - - - - - - - -
// Suppose we want to build a minimal set of `int` values on top of
// `bdlc::SortedVectorImp`.
//
// First, we define the entry utility; for a set, the key of an entry is the
// entry itself:
// ```
struct IntEntryUtil {
    // CLASS METHODS

    /// Return the specified `entry`.
    static const int& key(const int& entry)
    {
        return entry;
    }
};
// ```
// Then, we define the implementation type:
// ```
typedef bdlc::SortedVectorImp<int, int, IntEntryUtil, bsl::less<int> >
                                                                       IntImp;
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
      case 20: {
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

// Next, we create an object and insert some values, in no particular order:
// ```
        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        IntImp mX(bsl::less<int>(), &oa);  const IntImp& X = mX;

        mX.insert(5);
        mX.insert(1);
        mX.insert(3);
        bsl::pair<IntImp::iterator, bool> rc = mX.insert(3);
        ASSERT(false == rc.second);
// ```
// Then, we insert a range of unsorted values containing duplicates:
// ```
        const int DATA[] = { 4, 2, 4, 1, 0 };
        mX.insert(DATA, DATA + sizeof DATA / sizeof *DATA);
// ```
// Finally, we observe that the values are stored in sorted order, without
// duplicates, and that lookup works as expected:
// ```
        ASSERT(6 == X.size());
        for (int i = 0; i < 6; ++i) {
            ASSERT(i == X.begin()[i]);
        }
        ASSERT(X.end()   != X.find(4));
        ASSERT(X.end()   == X.find(9));
        ASSERT(X.begin() == X.lower_bound(-1));
// ```
      } break;
      case 19: {
        // --------------------------------------------------------------------
        // TRAITS AND PRECONDITIONS
        //
        // Concerns:
        // 1. `SortedVectorImp` declares `bslma::UsesBslmaAllocator`, and its
        //    `allocator_type` is `bsl::allocator<>`.
        //
        // 2. Every checkable precondition is checked in safe mode: `insertAt`
        //    at a wrong position or with a present key, hints and positions
        //    outside the object, erasing `end()` or a reversed range,
        //    sorted-unique input that is not sorted and unique, and `swap`
        //    of objects with different allocators.
        //
        // Plan:
        // 1. Check the traits with `BSLMF_ASSERT`.  (C-1)
        //
        // 2. Use `bsls::AssertTestHandlerGuard` and the `ASSERT_SAFE_FAIL`
        //    and `ASSERT_SAFE_PASS` macros to check each precondition at its
        //    boundary.  (C-2)
        //
        // Testing:
        //   CONCERN: the type has the expected traits
        //   CONCERN: precondition violations are detected
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "TRAITS AND PRECONDITIONS" << endl
                          << "========================" << endl;

        BSLMF_ASSERT(bslma::UsesBslmaAllocator<IntImp>::value);
        BSLMF_ASSERT(bslma::UsesBslmaAllocator<PairImp>::value);
        BSLMF_ASSERT((bsl::is_same<IntImp::allocator_type,
                                   bsl::allocator<> >::value));
        BSLMF_ASSERT((bsl::is_same<IntImp::ContainerType,
                                   bsl::vector<int> >::value));

        bsls::AssertTestHandlerGuard hG;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator oa2("other", veryVeryVeryVerbose);

        IntImp mX(bsl::less<int>(), &oa);  const IntImp& X = mX;
        mX.insert(10);
        mX.insert(20);
        mX.insert(30);

        if (verbose) cout << "\t`insertAt`" << endl;
        {
            ASSERT_SAFE_FAIL(mX.insertAt(X.begin(), 15));      // wrong place
            ASSERT_SAFE_FAIL(mX.insertAt(X.begin() + 2, 15));  // wrong place
            ASSERT_SAFE_FAIL(mX.insertAt(X.begin() + 1, 20));  // present
            ASSERT_SAFE_FAIL(mX.insertAt(X.begin() + 1, 10));  // present
            ASSERT_SAFE_FAIL(mX.insertAt(X.end(), 5));         // wrong place
            ASSERT_SAFE_FAIL(mX.insertAt(X.end() + 1, 40));    // outside
            ASSERT_SAFE_FAIL(mX.insertAt(X.begin() - 1, 5));   // outside
            ASSERT_SAFE_PASS(mX.insertAt(X.begin() + 1, 15));
            ASSERT_SAFE_PASS(mX.insertAt(X.end(), 40));
            ASSERT_SAFE_PASS(mX.insertAt(X.begin(), 5));
            ASSERT(6 == X.size());

            int v = 25;
            ASSERT_SAFE_FAIL(mX.insertAt(X.begin(), MoveUtil::move(v)));
            ASSERT_SAFE_PASS(mX.insertAt(X.begin() + 4, MoveUtil::move(v)));
            ASSERT(7 == X.size());
        }

        if (verbose) cout << "\tHints" << endl;
        {
            ASSERT_SAFE_FAIL(mX.insert(X.end() + 1, 1));
            ASSERT_SAFE_FAIL(mX.insert(X.begin() - 1, 1));
            ASSERT_SAFE_PASS(mX.insert(X.end(), 1));
            ASSERT_SAFE_PASS(mX.insert(X.begin(), 2));

            int v = 3;
            ASSERT_SAFE_FAIL(mX.insert(X.end() + 1, MoveUtil::move(v)));
            ASSERT_SAFE_PASS(mX.insert(X.end(), MoveUtil::move(v)));
        }

        if (verbose) cout << "\t`erase`" << endl;
        {
            ASSERT_SAFE_FAIL(mX.erase(X.end()));
            ASSERT_SAFE_FAIL(mX.erase(X.begin() - 1));
            ASSERT_SAFE_PASS(mX.erase(X.end() - 1));

            ASSERT_SAFE_FAIL(mX.erase(X.begin() + 1, X.begin()));
            ASSERT_SAFE_FAIL(mX.erase(X.begin() - 1, X.begin()));
            ASSERT_SAFE_FAIL(mX.erase(X.end(), X.end() + 1));
            ASSERT_SAFE_PASS(mX.erase(X.end(), X.end()));
            ASSERT_SAFE_PASS(mX.erase(X.begin(), X.begin() + 1));
        }

        if (verbose) cout << "\tSorted-unique input" << endl;
        {
            const int SORTED[]   = { 1, 2, 3 };
            const int UNSORTED[] = { 1, 3, 2 };
            const int REPEATED[] = { 1, 2, 2 };

            IntImp mY(bsl::less<int>(), &oa);

            ASSERT_SAFE_FAIL(mY.insert(bdlc::SortedUniqueTag(),
                                       UNSORTED,
                                       UNSORTED + 3));
            ASSERT_SAFE_FAIL(mY.insert(bdlc::SortedUniqueTag(),
                                       REPEATED,
                                       REPEATED + 3));
            ASSERT_SAFE_PASS(mY.insert(bdlc::SortedUniqueTag(),
                                       SORTED,
                                       SORTED + 3));

            bsl::vector<int> bad(UNSORTED, UNSORTED + 3, &oa);
            bsl::vector<int> good(SORTED, SORTED + 3, &oa);

            ASSERT_SAFE_FAIL(mY.replace(MoveUtil::move(bad)));
            ASSERT_SAFE_PASS(mY.replace(MoveUtil::move(good)));

            bsl::vector<int> bad2(REPEATED, REPEATED + 3, &oa);
            ASSERT_SAFE_FAIL(IntImp(bdlc::SortedUniqueTag(),
                                    MoveUtil::move(bad2),
                                    bsl::less<int>(),
                                    &oa));
            bsl::vector<int> good2(SORTED, SORTED + 3, &oa);
            ASSERT_SAFE_PASS(IntImp(bdlc::SortedUniqueTag(),
                                    MoveUtil::move(good2),
                                    bsl::less<int>(),
                                    &oa));
        }

        if (verbose) cout << "\t`swap`" << endl;
        {
            IntImp mY(bsl::less<int>(), &oa);
            IntImp mZ(bsl::less<int>(), &oa2);

            ASSERT_SAFE_FAIL(mX.swap(mZ));
            ASSERT_SAFE_PASS(mX.swap(mY));
        }
      } break;
      case 18: {
        // --------------------------------------------------------------------
        // DIFFERENTIAL TEST AGAINST BSL::SET AND BSL::MAP
        //
        // Concerns:
        // 1. Over long sequences of random insertions (of every kind),
        //    erasures, and lookups, a set-like `SortedVectorImp` holds
        //    exactly the keys a `bsl::set` holds, and every lookup returns
        //    the corresponding result.
        //
        // 2. A map-like `SortedVectorImp` (with `bsl::pair` entries) keeps
        //    the mapped value of the first insertion of a key, exactly as
        //    `bsl::map::insert` does, including for bulk insertion.
        //
        // Plan:
        // 1. For several seeds and key ranges, apply random operations
        //    (chosen by a SplitMix64 generator, over the full 64-bit range
        //    reduced to the key range) to both containers, and compare
        //    their contents and lookup results after every operation.
        //    (C-1, 2)
        //
        // Testing:
        //   CONCERN: every operation agrees with `bsl::set` and `bsl::map`
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "DIFFERENTIAL TEST AGAINST BSL::SET AND BSL::MAP"
                          << endl
                          << "==============================================="
                          << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        static const struct {
            int d_line;      // source line number
            int d_keyRange;  // keys are in `[0 .. d_keyRange)`
            int d_numOps;    // number of operations
        } DATA[] = {
            //LINE  KEY_RANGE  NUM_OPS
            //----  ---------  -------
            { L_,           1,     200 },
            { L_,           4,     500 },
            { L_,          32,    3000 },
            { L_,        1000,    5000 },
            { L_,     1000000,    3000 },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int LINE      = DATA[ti].d_line;
            const int KEY_RANGE = DATA[ti].d_keyRange;
            const int NUM_OPS   = DATA[ti].d_numOps;

            for (Uint64 seed = 1; seed <= 3; ++seed) {
                Uint64 state = seed * 0x1234567ULL + LINE;

                PairImp                mX(bsl::less<int>(), &oa);
                const PairImp&         X = mX;
                bsl::map<int, int>     model(g_scratch_p);
                int                    stamp = 0;

                for (int op = 0; op < NUM_OPS; ++op) {
                    const Uint64  r    = nextRandom64(&state);
                    const int     kind = static_cast<int>(r % 10);
                    const int     key  = static_cast<int>(
                                                (r >> 8) % Uint64(KEY_RANGE));
                    const IntPair entry(key, ++stamp);

                    switch (kind) {
                      case 0: {
                        const bool isNew = model.insert(entry).second;

                        bsl::pair<PairImp::iterator, bool> rc =
                                                             mX.insert(entry);
                        ASSERTV(LINE, seed, op, isNew == rc.second);
                        ASSERTV(LINE, seed, op, key == rc.first->first);
                      } break;
                      case 1: {
                        const PairImp::const_iterator hint =
                                    X.begin() + (r >> 40) % (X.size() + 1);

                        PairImp::iterator it = mX.insert(hint, entry);
                        model.insert(entry);
                        ASSERTV(LINE, seed, op, key == it->first);
                      } break;
                      case 2: {
                        IntPair moved(entry);
                        mX.insert(MoveUtil::move(moved));
                        model.insert(entry);
                      } break;
                      case 3: {
                        // Bulk insertion of a few random entries, possibly
                        // repeating keys: the first of each key wins.

                        const int n = static_cast<int>((r >> 32) % 6);

                        bsl::vector<IntPair> batch(g_scratch_p);
                        for (int i = 0; i < n; ++i) {
                            const Uint64 r2 = nextRandom64(&state);
                            batch.push_back(IntPair(
                                   static_cast<int>(r2 % Uint64(KEY_RANGE)),
                                   ++stamp));
                        }
                        mX.insert(batch.begin(), batch.end());
                        model.insert(batch.begin(), batch.end());
                      } break;
                      case 4: {
                        const bsl::size_t n = mX.eraseKey(key);
                        ASSERTV(LINE, seed, op, model.erase(key) == n);
                      } break;
                      case 5: {
                        if (!X.empty()) {
                            const bsl::size_t i = (r >> 40) % X.size();
                            const int         k = X.begin()[i].first;
                            mX.erase(X.begin() + i);
                            model.erase(k);
                        }
                      } break;
                      case 6: {
                        if (0 == (r >> 50) % 20) {
                            mX.clear();
                            model.clear();
                        }
                      } break;
                      default: {
                        // Lookups

                        bsl::map<int, int>::const_iterator mit =
                                                             model.find(key);
                        PairImp::const_iterator            it = X.find(key);
                        ASSERTV(LINE, seed, op,
                                (model.end() == mit) == (X.end() == it));
                        if (model.end() != mit && X.end() != it) {
                            ASSERTV(LINE, seed, op, mit->second == it->second);
                        }
                        ASSERTV(LINE, seed, op,
                                model.count(key) == X.count(key));
                        ASSERTV(LINE, seed, op,
                                bsl::distance(model.begin(),
                                              model.lower_bound(key)) ==
                                              X.lower_bound(key) - X.begin());
                        ASSERTV(LINE, seed, op,
                                bsl::distance(model.begin(),
                                              model.upper_bound(key)) ==
                                              X.upper_bound(key) - X.begin());
                      }
                    }

                    ASSERTV(LINE, seed, op, model.size() == X.size());
                    if (0 == op % 64 || KEY_RANGE < 40) {
                        ASSERTV(LINE, seed, op, equalsModel(X, model));
                    }
                }
                ASSERTV(LINE, seed, equalsModel(X, model));
                ASSERTV(LINE, seed,
                        PairImp::isSortedUnique(X.container(),
                                                bsl::less<int>()));
            }
        }

        if (verbose) cout << "\tSet-like instantiation vs. `bsl::set`"
                          << endl;
        {
            typedef bdlc::SortedVectorImp<int,
                                          int,
                                          IdentityUtil,
                                          bsl::less<int> > SetImp;

            for (Uint64 seed = 1; seed <= 5; ++seed) {
                Uint64        state = seed;
                SetImp        mX(bsl::less<int>(), &oa);
                const SetImp& X = mX;
                bsl::set<int> model(g_scratch_p);

                for (int op = 0; op < 4000; ++op) {
                    const Uint64 r   = nextRandom64(&state);
                    const int    key = static_cast<int>((r >> 8) % 300);

                    if (0 == r % 3) {
                        ASSERTV(seed, op, model.erase(key) ==
                                                          mX.eraseKey(key));
                    }
                    else {
                        ASSERTV(seed, op, model.insert(key).second ==
                                                       mX.insert(key).second);
                    }
                    ASSERTV(seed, op, model.size() == X.size());
                }
                ASSERTV(seed, bsl::equal(X.begin(), X.end(), model.begin()));
            }
        }
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 17: {
        // --------------------------------------------------------------------
        // ITERATOR INVALIDATION AND CAPACITY GROWTH
        //
        // Concerns:
        // 1. An insertion that does not change the capacity leaves pointers
        //    to the elements before the insertion point valid (referring to
        //    the same elements).
        //
        // 2. An erasure leaves pointers to the elements before the erasure
        //    point valid.
        //
        // 3. After `reserve(n)`, inserting up to `n` elements in total does
        //    not reallocate.
        //
        // 4. Growth is geometric: inserting `n` elements one at a time
        //    allocates `O[log(n)]` times.
        //
        // 5. A lookup, and an insertion of a present key, never invalidate
        //    anything.
        //
        // Plan:
        // 1. Insert keys in random order into a reserved object, recording
        //    the address of the first element and checking element
        //    addresses before the insertion point.  (C-1, 3)
        //
        // 2. Erase elements and check addresses before the erasure point.
        //    (C-2)
        //
        // 3. Count allocations while inserting 10,000 elements.  (C-4)
        //
        // 4. Re-insert present keys and check that `begin()` is unchanged.
        //    (C-5)
        //
        // Testing:
        //   CONCERN: iterators are invalidated only as documented
        //   CONCERN: the capacity grows geometrically
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "ITERATOR INVALIDATION AND CAPACITY GROWTH"
                          << endl
                          << "========================================="
                          << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        {
            IntImp mX(bsl::less<int>(), &oa);  const IntImp& X = mX;
            mX.reserve(200);

            const int *const BEGIN = &*X.begin();

            Uint64 state = 7;
            for (int i = 0; i < 200; ++i) {
                const int key = static_cast<int>(nextRandom64(&state) % 1000);

                bsl::vector<const int *> addresses(g_scratch_p);
                bsl::vector<int>         values(g_scratch_p);
                for (IntImp::const_iterator it = X.begin(); it != X.end();
                                                                        ++it) {
                    addresses.push_back(&*it);
                    values.push_back(*it);
                }

                bslma::TestAllocatorMonitor oam(&oa);

                bsl::pair<IntImp::iterator, bool> rc = mX.insert(key);
                const bsl::size_t                 pos = rc.first - X.begin();

                ASSERTV(i, oam.isTotalSame());
                ASSERTV(i, BEGIN == &*X.begin());
                for (bsl::size_t j = 0; j < pos; ++j) {
                    ASSERTV(i, j, addresses[j] == &X.begin()[j]);
                    ASSERTV(i, j, values[j] == *addresses[j]);
                }
                if (!rc.second) {
                    // Nothing moved at all.

                    for (bsl::size_t j = 0; j < values.size(); ++j) {
                        ASSERTV(i, j, values[j] == X.begin()[j]);
                    }
                }
            }

            while (!X.empty()) {
                const bsl::size_t pos = static_cast<bsl::size_t>(
                                       nextRandom64(&state) % X.size());
                bsl::vector<int>  values(X.begin(), X.begin() + pos,
                                        g_scratch_p);
                const int *const  FIRST = &*X.begin();

                mX.erase(X.begin() + pos);
                ASSERTV(pos, X.empty() || FIRST == &*X.begin());
                for (bsl::size_t j = 0; j < pos; ++j) {
                    ASSERTV(pos, j, values[j] == FIRST[j]);
                }
            }
        }

        {
            IntImp mX(bsl::less<int>(), &oa);  const IntImp& X = mX;

            const bsls::Types::Int64 BEFORE = oa.numAllocations();
            for (int i = 10000; i > 0; --i) {
                mX.insert(i);
            }
            const bsls::Types::Int64 COUNT = oa.numAllocations() - BEFORE;
            ASSERTV(COUNT, COUNT <= 20);
            ASSERT(10000 == X.size());
            ASSERT(X.capacity() < 2 * 10000 + 8);

            const int *const BEGIN = &*X.begin();
            for (int i = 1; i <= 10000; i += 7) {
                ASSERTV(i, !mX.insert(i).second);
                ASSERTV(i, X.end() != X.find(i));
            }
            ASSERT(BEGIN == &*X.begin());
        }
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 16: {
        // --------------------------------------------------------------------
        // SORTED-UNIQUE CONSTRUCTOR, EXTRACT, REPLACE, RESERVE, SHRINK
        //
        // Concerns:
        // 1. The `SortedUniqueTag` constructor adopts a vector having the
        //    object allocator in constant time (same storage, no
        //    allocation), and copies (move-inserts) one having a different
        //    allocator into memory from the object allocator.
        //
        // 2. `extract` returns the vector, with the object allocator and the
        //    same storage, and leaves the object empty.
        //
        // 3. `replace` adopts or move-inserts a vector as the constructor
        //    does.
        //
        // 4. `reserve` and `shrink_to_fit` change only the capacity, and
        //    provide the strong guarantee.
        //
        // 5. Every allocation comes from the object allocator, and is
        //    exception neutral.
        //
        // Plan:
        // 1. For each row of the default table, build a sorted vector, and
        //    check the address of its storage through each operation, using
        //    `bslma::TestAllocatorMonitor` to check that no memory is
        //    allocated.  (C-1..4)
        //
        // 2. Repeat with a vector using another allocator inside the
        //    exception-test loop.  (C-1, 3, 5)
        //
        // Testing:
        //   SortedVectorImp(SortedUniqueTag, MovableRef<ContainerType>, C, A);
        //   ContainerType extract();
        //   void replace(MovableRef<ContainerType>);
        //   void reserve(size_t);
        //   void shrink_to_fit();
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "SORTED-UNIQUE CONSTRUCTOR, EXTRACT, REPLACE, "
                             "RESERVE, SHRINK" << endl
                          << "============================================="
                             "===============" << endl;

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase16,
                                                 TEST_TYPES_COPYABLE);
      } break;
      case 15: {
        // --------------------------------------------------------------------
        // ERASE
        //
        // Concerns:
        // 1. `erase(position)` removes exactly the element at `position`,
        //    and returns an iterator to the following element.
        //
        // 2. `erase(first, last)` removes exactly the elements in the range,
        //    for every range (including empty ranges), and returns `first`.
        //
        // 3. `eraseKey` removes the element having an equivalent key, if
        //    any, and returns the number removed; the key may be an element
        //    of the object itself (aliasing).
        //
        // 4. Erasure does not change the capacity.
        //
        // 5. If an element shift throws, the object is either unchanged, or
        //    (only for element types whose moves may throw) empty.
        //
        // Plan:
        // 1. For each row of the default table, erase at every position,
        //    every range, and every key in the exception-test loop, checking
        //    the result with `ExceptionGuard` and `verifySpec`.  (C-1..5)
        //
        // Testing:
        //   iterator erase(const_iterator);
        //   iterator erase(const_iterator, const_iterator);
        //   size_t eraseKey(const KEY&);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "ERASE" << endl
                          << "=====" << endl;

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase15,
                                                 TEST_TYPES_MOVABLE);
      } break;
      case 14: {
        // --------------------------------------------------------------------
        // RANGE INSERTION
        //
        // Concerns:
        // 1. `insert(first, last)` inserts each element of the range whose
        //    key is not already present, ignoring repeated keys within the
        //    range, for sorted, reverse-sorted, and random ranges, and for
        //    empty and non-empty objects.
        //
        // 2. `insert(SortedUniqueTag, first, last)` inserts a sorted, unique
        //    range, ignoring keys already present.
        //
        // 3. Both accept single-pass input iterators and forward iterators.
        //
        // 4. Range insertion provides the strong guarantee for copyable
        //    elements, and allocates only from the object allocator.
        //
        // 5. Of several new entries having equivalent keys, the first in the
        //    range is kept, and no new entry replaces an existing one.
        //
        // Plan:
        // 1. For each row of the default table and each range of a second
        //    table, insert the range (with `bsltf::TestValuesArray` input
        //    iterators, inside the exception-test loop, and with pointers)
        //    and compare the result with the sorted union.  (C-1..4)
        //
        // 2. Insert ranges of `bsl::pair` entries whose keys repeat, and
        //    check that the mapped value of the first occurrence of each key
        //    is kept.  (C-5)
        //
        // Testing:
        //   void insert(INPUT_ITERATOR, INPUT_ITERATOR);
        //   void insert(SortedUniqueTag, INPUT_ITERATOR, INPUT_ITERATOR);
        //   CONCERN: the first of several equivalent new entries is kept
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "RANGE INSERTION" << endl
                          << "===============" << endl;

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase14,
                                                 TEST_TYPES_COPYABLE);

        if (verbose) cout << "\tThe first of equivalent entries is kept"
                          << endl;
        {
            bslma::TestAllocator oa("object", veryVeryVeryVerbose);

            static const struct {
                int         d_line;      // source line number
                const char *d_existing;  // keys already present (value 0)
                const char *d_range;     // keys inserted (value = position)
            } DATA[] = {
                //LINE  EXISTING  RANGE
                //----  --------  ----------------
                { L_,   "",       "AAAA"           },
                { L_,   "",       "BABA"           },
                { L_,   "",       "CBACBA"         },
                { L_,   "B",      "ABCABC"         },
                { L_,   "ACE",    "EDCBAEDCBA"     },
                { L_,   "Z",      "ZYZYZY"         },
                { L_,   "",       "MLKJIHGFEDCBAM" },
            };
            const int NUM_DATA = sizeof DATA / sizeof *DATA;

            for (int ti = 0; ti < NUM_DATA; ++ti) {
                const int         LINE     = DATA[ti].d_line;
                const char *const EXISTING = DATA[ti].d_existing;
                const char *const RANGE    = DATA[ti].d_range;

                PairImp mX(bsl::less<int>(), &oa);  const PairImp& X = mX;
                for (const char *p = EXISTING; *p; ++p) {
                    mX.insert(IntPair(*p, 0));
                }

                bsl::vector<IntPair> range(g_scratch_p);
                for (int i = 0; RANGE[i]; ++i) {
                    range.push_back(IntPair(RANGE[i], i + 1));
                }
                mX.insert(range.begin(), range.end());

                for (PairImp::const_iterator it = X.begin(); it != X.end();
                                                                        ++it) {
                    const char  key = static_cast<char>(it->first);
                    const char *e   = bsl::strchr(EXISTING, key);
                    const int   EXP = e && *e
                                    ? 0
                                    : static_cast<int>(
                                             bsl::strchr(RANGE, key) - RANGE)
                                      + 1;
                    ASSERTV(LINE, key, EXP == it->second);
                }
                ASSERTV(LINE, X.size() ==
                     sortedUnique(EXISTING, RANGE).size());
            }
            ASSERT(0 == oa.numBlocksInUse());
        }
      } break;
      case 13: {
        // --------------------------------------------------------------------
        // EMPLACE AND EMPLACE_HINT
        //
        // Concerns:
        // 1. `emplace` and `emplace_hint` create the entry from the
        //    arguments (and the object allocator, if the entry is
        //    allocator-aware) and insert it if its key is absent.
        //
        // 2. The arguments are forwarded, including rvalues (moved) and
        //    several arguments.
        //
        // 3. The arguments may refer to an element of the object (aliasing).
        //
        // 4. The exception guarantee is that of `insert`.
        //
        // Plan:
        // 1. Emplace (by moving a test value) into each row of the default
        //    table with every hint, inside the exception-test loop.
        //    (C-1, 4)
        //
        // 2. Emplace `bsl::pair<int, bsl::string>` entries from two
        //    arguments, and `Triple` entries from three, checking the
        //    allocator of the string.  (C-1, 2)
        //
        // 3. Emplace a copy of an element of the object, with and without a
        //    hint.  (C-3)
        //
        // Testing:
        //   pair<iterator, bool> emplace(ARGS&&... args);
        //   iterator emplace_hint(const_iterator, ARGS&&... args);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "EMPLACE AND EMPLACE_HINT" << endl
                          << "========================" << endl;

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase13,
                                                 TEST_TYPES_MOVABLE);

        if (verbose) cout << "\tForwarding and the allocator" << endl;
        {
            bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
            bslma::TestAllocator         da("default", veryVeryVeryVerbose);
            bslma::DefaultAllocatorGuard dag(&da);

            const char *LONG = "a string too long for the short buffer";

            StringPairImp        mX(bsl::less<int>(), &oa);
            const StringPairImp& X = mX;

            bsl::pair<StringPairImp::iterator, bool> rc = mX.emplace(2, LONG);
            ASSERT(rc.second);
            ASSERT(2 == rc.first->first);
            ASSERT(LONG == rc.first->second);
            ASSERT(&oa == rc.first->second.get_allocator().mechanism());

            rc = mX.emplace(2, "other");
            ASSERT(!rc.second);
            ASSERT(LONG == rc.first->second);

            StringPairImp::iterator it = mX.emplace_hint(X.begin(), 1, LONG);
            ASSERT(it == X.begin());
            ASSERT(&oa == it->second.get_allocator().mechanism());

            // An rvalue argument is moved.

            bsl::string s(LONG, &oa);
            rc = mX.emplace(3, MoveUtil::move(s));
            ASSERT(rc.second);
            ASSERT(LONG == rc.first->second);

            // Zero arguments: a value-initialized entry.

            rc = mX.emplace();
            ASSERT(rc.second);
            ASSERT(X.begin() == rc.first);
            ASSERT(0 == rc.first->first);
            ASSERT(rc.first->second.empty());

            // Aliasing: emplace a copy of an element of the object.

            rc = mX.emplace(X.begin()[1]);
            ASSERT(!rc.second);
            it = mX.emplace_hint(X.end(), X.begin()[2]);
            ASSERT(X.begin() + 2 == it);
            ASSERT(4 == X.size());

            // Three arguments.

            TripleImp mT(bsl::less<int>(), &oa);  const TripleImp& T = mT;
            ASSERT(mT.emplace(5, 6, 7).second);
            ASSERT(mT.emplace_hint(T.begin(), 1, 2, 3)->d_third == 3);
            ASSERT(!mT.emplace(5, 0, 0).second);
            ASSERT(2 == T.size());
            ASSERT(Triple(1, 2, 3) == T.begin()[0]);
            ASSERT(Triple(5, 6, 7) == T.begin()[1]);

            ASSERT(0 == da.numBlocksTotal());
        }
      } break;
      case 12: {
        // --------------------------------------------------------------------
        // SINGLE-ELEMENT INSERTION
        //
        // Concerns:
        // 1. `insert` (copy and move, with and without a hint) inserts an
        //    absent key at its sorted position and returns an iterator to
        //    it, and finds a present key without changing the object.
        //
        // 2. A wrong hint is ignored; a correct hint avoids the binary
        //    search (at most two comparisons).
        //
        // 3. `insertAt` inserts at the given (correct) position.
        //
        // 4. Inserting an element of the object itself (aliasing), with or
        //    without a hint, finds it and allocates nothing.
        //
        // 5. If an exception is thrown, the object is unchanged, or (only
        //    for element types whose moves may throw) empty.
        //
        // 6. All memory comes from the object allocator.
        //
        // Plan:
        // 1. For each row of the default table, each key `A`..`Z`, and every
        //    hint, insert the key with each method inside the exception-test
        //    loop (rebuilding the object with injection disabled), checking
        //    the result with `ExceptionGuard` and `verifySpec`, and counting
        //    comparisons with `g_numCompares`.  (C-1..3, 5, 6)
        //
        // 2. Insert each element of the object into itself.  (C-4)
        //
        // Testing:
        //   pair<iterator, bool> insert(const ENTRY&);
        //   iterator insert(const_iterator, const ENTRY&);
        //   iterator insert(const_iterator, MovableRef<ENTRY>);
        //   iterator insertAt(const_iterator, const ENTRY&);
        //   iterator insertAt(const_iterator, MovableRef<ENTRY>);
        //   CONCERN: inserting an element of the container itself (aliasing)
        //   CONCERN: a correct hint avoids the binary search
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "SINGLE-ELEMENT INSERTION" << endl
                          << "========================" << endl;

        if (verbose) cout << "\tMovable values" << endl;

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase12Move,
                                                 TEST_TYPES_MOVABLE);

        if (verbose) cout << "\tCopied values and aliasing" << endl;

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase12Copy,
                                                 TEST_TYPES_COPYABLE);
      } break;
      case 11: {
        // --------------------------------------------------------------------
        // LOOKUP
        //
        // Concerns:
        // 1. `find`, `lower_bound`, `upper_bound`, `equal_range`,
        //    `contains`, and `count` return the correct results for every
        //    key below, between, equal to, and above the keys of the object,
        //    through both `const` and non-`const` overloads.
        //
        // 2. Each accepts a heterogeneous key (`LOOKUP_KEY`) that the
        //    comparator can compare with the key type.
        //
        // 3. Lookup performs `O[log(n)]` comparisons and allocates nothing.
        //
        // 4. Both binary searches (the branchless one used for trivially
        //    copyable keys and the branching one used otherwise) are
        //    correct for every size, including 0, 1, and sizes that are
        //    and are not powers of two.
        //
        // Plan:
        // 1. For each row of the default table, look up every key from just
        //    below `A` to just above `Z` (as a test value and as a
        //    `LookupId`), and compare each result with the position
        //    computed from the expected sequence.  (C-1, 2)
        //
        // 2. Count comparisons with `g_numCompares` and check allocations
        //    with `bslma::TestAllocatorMonitor`.  (C-3)
        //
        // 3. For `int` and `bsl::string` keys and every size up to 70,
        //    compare `lower_bound` and `upper_bound` with `bsl::lower_bound`
        //    and `bsl::upper_bound` for every key below, between, equal to,
        //    and above the keys of the object.  (C-4)
        //
        // Testing:
        //   pair<iterator, iterator> equal_range(const LOOKUP_KEY&);
        //   iterator find(const LOOKUP_KEY&);
        //   iterator lower_bound(const LOOKUP_KEY&);
        //   iterator upper_bound(const LOOKUP_KEY&);
        //   bool contains(const LOOKUP_KEY&) const;
        //   size_t count(const LOOKUP_KEY&) const;
        //   pair<const_iter, const_iter> equal_range(const LOOKUP_KEY&) const;
        //   const_iterator find(const LOOKUP_KEY&) const;
        //   const_iterator lower_bound(const LOOKUP_KEY&) const;
        //   const_iterator upper_bound(const LOOKUP_KEY&) const;
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "LOOKUP" << endl
                          << "======" << endl;

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase11,
                                                 TEST_TYPES_MOVABLE);

        if (verbose) cout << "\nBoth binary searches, all small sizes.\n";

        BSLMF_ASSERT( bsl::is_trivially_copyable<int>::value);
        BSLMF_ASSERT(!bsl::is_trivially_copyable<bsl::string>::value);

        verifyBinarySearch<int>(70);
        verifyBinarySearch<bsl::string>(70);
      } break;
      case 10: {
        // --------------------------------------------------------------------
        // MOVE CONSTRUCTORS AND MOVE ASSIGNMENT
        //
        // Concerns:
        // 1. The move constructor transfers the elements (same storage),
        //    comparator, and allocator in constant time without allocating.
        //
        // 2. The extended move constructor does the same if the allocators
        //    are equal, and otherwise move-inserts the elements into memory
        //    from the new allocator, exception neutrally.
        //
        // 3. Move assignment transfers the elements and comparator without
        //    allocating if the allocators are equal, and otherwise
        //    move-inserts them, providing the strong guarantee; the target
        //    keeps its allocator.
        //
        // 4. Self move assignment (aliasing) changes nothing.
        //
        // Plan:
        // 1. For each row (and pair of rows) of the default table, move
        //    construct and move assign with equal and unequal allocators,
        //    checking the storage address, the value, the comparator, and
        //    the allocator, with exception tests for unequal allocators.
        //    (C-1..4)
        //
        // Testing:
        //   SortedVectorImp(MovableRef<SortedVectorImp>);
        //   SortedVectorImp(MovableRef<SortedVectorImp>, const allocator&);
        //   SortedVectorImp& operator=(MovableRef<SortedVectorImp>);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "MOVE CONSTRUCTORS AND MOVE ASSIGNMENT" << endl
                          << "=====================================" << endl;

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase10,
                                                 TEST_TYPES_MOVABLE);
      } break;
      case 9: {
        // --------------------------------------------------------------------
        // COPY-ASSIGNMENT OPERATOR
        //
        // Concerns:
        // 1. The target gets the value and comparator of the source, keeps
        //    its allocator, and the source is unchanged.
        //
        // 2. The operator returns a reference to the target.
        //
        // 3. Assignment provides the strong guarantee.
        //
        // 4. Self-assignment (aliasing) changes nothing and allocates
        //    nothing.
        //
        // Plan:
        // 1. For each pair of rows of the default table, assign inside the
        //    exception-test loop, with `ExceptionGuard` checking that a
        //    failed assignment changes nothing.  (C-1..3)
        //
        // 2. Assign each object to itself.  (C-4)
        //
        // Testing:
        //   SortedVectorImp& operator=(const SortedVectorImp&);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "COPY-ASSIGNMENT OPERATOR" << endl
                          << "========================" << endl;

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase9,
                                                 TEST_TYPES_COPYABLE);
      } break;
      case 8: {
        // --------------------------------------------------------------------
        // SWAP MEMBER AND FREE FUNCTIONS
        //
        // Concerns:
        // 1. Member and free `swap` exchange the values and comparators of
        //    two objects having equal allocators in constant time, without
        //    allocating, and iterators keep referring to the same elements.
        //
        // 2. Free `swap` of objects having unequal allocators exchanges the
        //    values and comparators, each object keeps its allocator, and
        //    the operation is exception neutral.
        //
        // 3. Swapping an object with itself (aliasing) changes nothing.
        //
        // Plan:
        // 1. For each pair of rows of the default table, swap with equal
        //    allocators (checking iterators and allocations) and with
        //    unequal allocators (inside the exception-test loop).  (C-1, 2)
        //
        // 2. Swap each object with itself.  (C-3)
        //
        // Testing:
        //   void swap(SortedVectorImp&);
        //   void swap(SortedVectorImp&, SortedVectorImp&);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "SWAP MEMBER AND FREE FUNCTIONS" << endl
                          << "==============================" << endl;

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase8,
                                                 TEST_TYPES_COPYABLE);
      } break;
      case 7: {
        // --------------------------------------------------------------------
        // COPY CONSTRUCTOR
        //
        // Concerns:
        // 1. The new object has the value and comparator of the original,
        //    and uses the supplied allocator for all its memory.
        //
        // 2. The original is unchanged and allocates nothing.
        //
        // 3. The constructor is exception neutral.
        //
        // Plan:
        // 1. For each row of the default table, copy an object (using a
        //    source allocator) inside the exception-test loop, and check
        //    both objects.  (C-1..3)
        //
        // Testing:
        //   SortedVectorImp(const SortedVectorImp&, const allocator_type&);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "COPY CONSTRUCTOR" << endl
                          << "================" << endl;

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase7,
                                                 TEST_TYPES_COPYABLE);
      } break;
      case 6: {
        // --------------------------------------------------------------------
        // EQUALITY-COMPARISON OPERATORS
        //
        // Concerns:
        // 1. Two objects are equal if and only if they have the same
        //    sequence of elements; the comparator and the allocator are not
        //    salient.
        //
        // 2. `==` and `!=` are reflexive, symmetric, and complementary, and
        //    allocate nothing.
        //
        // Plan:
        // 1. Compare objects built from every pair of rows of the default
        //    table, with different comparators and allocators.  (C-1, 2)
        //
        // Testing:
        //   bool operator==(const SortedVectorImp&, const SortedVectorImp&);
        //   bool operator!=(const SortedVectorImp&, const SortedVectorImp&);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "EQUALITY-COMPARISON OPERATORS" << endl
                          << "=============================" << endl;

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase6,
                                                 TEST_TYPES_MOVABLE);
      } break;
      case 5: {
        // --------------------------------------------------------------------
        // HELPER CLASSES AND IS-SORTED-UNIQUE
        //
        // Concerns:
        // 1. `SortedVectorImp_ClearGuard` clears the managed container on
        //    destruction unless `release` was called.
        //
        // 2. `SortedVectorImp_EntryPtrLess` orders pointers by the keys of
        //    the entries they address, and pointers to entries having
        //    equivalent keys by address, using the supplied comparator.
        //
        // 3. `isSortedUnique` returns `true` exactly for sequences whose keys
        //    are strictly increasing (including empty and one-element
        //    sequences), according to the supplied comparator.
        //
        // Plan:
        // 1. Create guards over vectors, with and without `release`.  (C-1)
        //
        // 2. Compare pointers into an array of pairs with repeated keys,
        //    with `bsl::less` and `bsl::greater`.  (C-2)
        //
        // 3. Call `isSortedUnique` on a table of sequences.  (C-3)
        //
        // Testing:
        //   SortedVectorImp_ClearGuard(CONTAINER *container);
        //   ~SortedVectorImp_ClearGuard();
        //   void release();
        //   SortedVectorImp_EntryPtrLess(const COMPARATOR& comparator);
        //   bool operator()(const ENTRY *lhs, const ENTRY *rhs) const;
        //   static bool isSortedUnique(const ContainerType&, const COMP&);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "HELPER CLASSES AND IS-SORTED-UNIQUE" << endl
                          << "===================================" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        if (verbose) cout << "\t`SortedVectorImp_ClearGuard`" << endl;
        {
            typedef bdlc::SortedVectorImp_ClearGuard<bsl::vector<int> > Guard;

            bsl::vector<int> v(&oa);
            v.push_back(1);
            v.push_back(2);
            {
                Guard guard(&v);
                guard.release();
            }
            ASSERT(2 == v.size());
            {
                Guard guard(&v);
            }
            ASSERT(v.empty());
            ASSERT(0 < v.capacity());
        }

        if (verbose) cout << "\t`SortedVectorImp_EntryPtrLess`" << endl;
        {
            typedef bdlc::SortedVectorImp_EntryPtrLess<IntPair,
                                                       PairUtil,
                                                       bsl::less<int> > Less;
            typedef bdlc::SortedVectorImp_EntryPtrLess<IntPair,
                                                       PairUtil,
                                                       bsl::greater<int> >
                                                                       Greater;

            const IntPair A[] = { IntPair(1, 0), IntPair(2, 0),
                                  IntPair(1, 1), IntPair(3, 0) };

            const bsl::less<int>    less;
            const bsl::greater<int> greater;
            const Less              LT(less);
            const Greater           GT(greater);

            static const struct {
                int  d_line;     // source line number
                int  d_lhs;      // index of the left operand
                int  d_rhs;      // index of the right operand
                bool d_less;     // expected result with `bsl::less`
                bool d_greater;  // expected result with `bsl::greater`
            } DATA[] = {
                //LINE  LHS  RHS  LESS   GREATER
                //----  ---  ---  -----  -------
                { L_,     0,   0, false, false   },
                { L_,     0,   1, true,  false   },
                { L_,     1,   0, false, true    },
                { L_,     0,   2, true,  true    },  // equal keys: address
                { L_,     2,   0, false, false   },
                { L_,     2,   1, true,  false   },
                { L_,     3,   2, false, true    },
                { L_,     1,   3, true,  false   },
            };
            const int NUM_DATA = sizeof DATA / sizeof *DATA;

            for (int ti = 0; ti < NUM_DATA; ++ti) {
                const int  LINE    = DATA[ti].d_line;
                const int  LHS     = DATA[ti].d_lhs;
                const int  RHS     = DATA[ti].d_rhs;
                const bool LESS    = DATA[ti].d_less;
                const bool GREATER = DATA[ti].d_greater;

                ASSERTV(LINE, LESS    == LT(&A[LHS], &A[RHS]));
                ASSERTV(LINE, GREATER == GT(&A[LHS], &A[RHS]));
            }

            // Sorting pointers is stable for equivalent keys.

            const IntPair *ptrs[] = { &A[3], &A[2], &A[1], &A[0] };
            bsl::sort(ptrs, ptrs + 4, LT);
            ASSERT(&A[0] == ptrs[0]);
            ASSERT(&A[2] == ptrs[1]);
            ASSERT(&A[1] == ptrs[2]);
            ASSERT(&A[3] == ptrs[3]);

            // A copy compares the same way.

            const Less LT2(LT);
            ASSERT(LT2(&A[0], &A[1]));
            ASSERT(!LT2(&A[1], &A[0]));
        }

        if (verbose) cout << "\t`isSortedUnique`" << endl;
        {
            static const struct {
                int         d_line;     // source line number
                const char *d_spec;     // sequence of keys
                bool        d_less;     // expected with `bsl::less`
                bool        d_greater;  // expected with `bsl::greater`
            } DATA[] = {
                //LINE  SPEC     LESS   GREATER
                //----  -------  -----  -------
                { L_,   "",      true,  true    },
                { L_,   "A",     true,  true    },
                { L_,   "AA",    false, false   },
                { L_,   "AB",    true,  false   },
                { L_,   "BA",    false, true    },
                { L_,   "ABC",   true,  false   },
                { L_,   "ABB",   false, false   },
                { L_,   "ACB",   false, false   },
                { L_,   "CBA",   false, true    },
                { L_,   "ABCDZ", true,  false   },
                { L_,   "ABCZD", false, false   },
            };
            const int NUM_DATA = sizeof DATA / sizeof *DATA;

            typedef bdlc::SortedVectorImp<int,
                                          int,
                                          IdentityUtil,
                                          bsl::greater<int> > GreaterImp;

            for (int ti = 0; ti < NUM_DATA; ++ti) {
                const int         LINE    = DATA[ti].d_line;
                const char *const SPEC    = DATA[ti].d_spec;
                const bool        LESS    = DATA[ti].d_less;
                const bool        GREATER = DATA[ti].d_greater;

                bsl::vector<int> v(SPEC, SPEC + bsl::strlen(SPEC), &oa);

                ASSERTV(LINE, LESS    == IntImp::isSortedUnique(
                                                           v,
                                                           bsl::less<int>()));
                ASSERTV(LINE, GREATER == GreaterImp::isSortedUnique(
                                                        v,
                                                        bsl::greater<int>()));
            }
        }

        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 4: {
        // --------------------------------------------------------------------
        // BASIC ACCESSORS
        //
        // Concerns:
        // 1. `begin` and `end` (`const` and non-`const`) delimit the sorted
        //    elements, and agree with `container()`.
        //
        // 2. `size`, `empty`, `capacity`, `max_size`, `comparator`, and
        //    `get_allocator` return the expected values.
        //
        // 3. The accessors allocate nothing.
        //
        // Plan:
        // 1. For each row of the default table, check every accessor against
        //    the expected result string, and check allocations with
        //    `bslma::TestAllocatorMonitor`.  (C-1..3)
        //
        // Testing:
        //   iterator begin();
        //   iterator end();
        //   const_iterator begin() const;
        //   size_t capacity() const;
        //   const COMPARATOR& comparator() const;
        //   const ContainerType& container() const;
        //   bool empty() const;
        //   const_iterator end() const;
        //   allocator_type get_allocator() const;
        //   size_t max_size() const;
        //   size_t size() const;
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "BASIC ACCESSORS" << endl
                          << "===============" << endl;

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase4,
                                                 TEST_TYPES_MOVABLE);
      } break;
      case 3: {
        // --------------------------------------------------------------------
        // GENERATOR FUNCTIONS GG AND GGG
        //
        // Concerns:
        // 1. Valid specs produce the expected values.
        //
        // 2. `ggg` returns the index of the first invalid character.
        //
        // 3. `gg` returns a reference to its argument.
        //
        // Plan:
        // 1. Apply `ggg` and `gg` to each row of the default table, and
        //    `ggg` to a table of invalid specs.  (C-1..3)
        //
        // Testing:
        //   int ggg(Obj *object, const char *spec, bool verbose = true);
        //   Obj& gg(Obj *object, const char *spec);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "GENERATOR FUNCTIONS GG AND GGG" << endl
                          << "==============================" << endl;

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase3,
                                                 TEST_TYPES_MOVABLE);
      } break;
      case 2: {
        // --------------------------------------------------------------------
        // PRIMARY MANIPULATORS
        //
        // Concerns:
        // 1. The constructor creates an empty object holding the supplied
        //    comparator and allocator, and allocates nothing.
        //
        // 2. `insert(MovableRef<ENTRY>)` inserts an absent key at its sorted
        //    position (allocating only from the object allocator), finds a
        //    present key, and returns the expected iterator and flag.
        //
        // 3. `clear` removes every element and keeps the capacity.
        //
        // 4. The destructor releases all memory.
        //
        // 5. If `insert` throws, the object is unchanged, or (only for
        //    element types whose moves may throw) empty.
        //
        // Plan:
        // 1. For each row of the default table, insert the elements of the
        //    spec one at a time, checking the value after each insertion;
        //    then `clear` and refill.  (C-1..4)
        //
        // 2. Insert each element from each prefix inside the exception-test
        //    loop, checking failures with `ExceptionGuard`.  (C-5)
        //
        // Testing:
        //   SortedVectorImp(const COMPARATOR&, const allocator_type&);
        //   pair<iterator, bool> insert(MovableRef<ENTRY>);
        //   void clear();
        //   ~SortedVectorImp();
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "PRIMARY MANIPULATORS" << endl
                          << "====================" << endl;

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase2,
                                                 TEST_TYPES_MOVABLE);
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
        // 1. Insert, look up, copy, compare, and erase `int` entries.  (C-1)
        //
        // Testing:
        //   BREATHING TEST
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "BREATHING TEST" << endl
                          << "==============" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        IntImp mX(bsl::less<int>(), &oa);  const IntImp& X = mX;
        ASSERT(X.empty());

        ASSERT(mX.insert(3).second);
        ASSERT(mX.insert(1).second);
        ASSERT(mX.insert(2).second);
        ASSERT(!mX.insert(2).second);
        ASSERT(3 == X.size());
        ASSERT(1 == X.begin()[0]);
        ASSERT(2 == X.begin()[1]);
        ASSERT(3 == X.begin()[2]);

        ASSERT(X.contains(2));
        ASSERT(!X.contains(4));
        ASSERT(X.begin() + 1 == X.find(2));
        ASSERT(X.end() == X.find(0));

        IntImp mY(X, &oa);  const IntImp& Y = mY;
        ASSERT(X == Y);

        ASSERT(1 == mY.eraseKey(2));
        ASSERT(0 == mY.eraseKey(2));
        ASSERT(X != Y);

        const int MORE[] = { 9, 7, 8, 7 };
        mY.insert(MORE, MORE + 4);
        ASSERT(5 == Y.size());
        ASSERT(9 == Y.end()[-1]);

        mX = Y;
        ASSERT(X == Y);

        mX.clear();
        ASSERT(X.empty());
        ASSERT(0 < X.capacity());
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
