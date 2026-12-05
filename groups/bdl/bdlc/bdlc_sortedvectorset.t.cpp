// bdlc_sortedvectorset.t.cpp                                         -*-C++-*-
#include <bdlc_sortedvectorset.h>

#include <bdlc_sorteduniquetag.h>

#include <bslim_testutil.h>

#include <bslma_allocator.h>
#include <bslma_default.h>
#include <bslma_defaultallocatorguard.h>
#include <bslma_destructionutil.h>
#include <bslma_newdeleteallocator.h>
#include <bslma_testallocator.h>
#include <bslma_testallocatormonitor.h>
#include <bslma_usesbslmaallocator.h>

#include <bslmf_assert.h>
#include <bslmf_isbitwisemoveable.h>
#include <bslmf_isnothrowmoveconstructible.h>
#include <bslmf_issame.h>
#include <bslmf_movableref.h>

#include <bsls_asserttest.h>
#include <bsls_buildtarget.h>
#include <bsls_compilerfeatures.h>
#include <bsls_nameof.h>
#include <bsls_objectbuffer.h>
#include <bsls_stopwatch.h>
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
#include <bsl_cstdio.h>
#include <bsl_cstdlib.h>
#include <bsl_cstring.h>
#include <bsl_functional.h>
#include <bsl_iostream.h>
#include <bsl_set.h>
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
// The component under test is `bdlc::SortedVectorSet`, a value-semantic,
// allocator-aware ordered set held in a sorted `bsl::vector`.  It is a thin
// wrapper over `bdlc::SortedVectorImp`, which has its own thorough test
// driver (including exception-safety, aliasing, and differential tests), so
// the concerns here are that each method forwards correctly, that every
// constructor installs the right comparator and allocator, that all memory
// comes from the object allocator, and that the wrapper-specific features
// (reverse iterators, transparent lookup gated by
// `bslmf::IsTransparentPredicate`, `print`, initializer lists) work.  The
// set is instantiated over the `bsltf` element types, including allocating,
// move-only, bitwise-movable, and non-default-constructible types.
//
// Primary Manipulators:
//  - `insert(MovableRef<value_type>)`
//  - `clear`
//
// Basic Accessors:
//  - `begin`, `end` (and iterator traversal), `size`, `get_allocator`,
//    `key_comp`
//
// Global Concerns:
//  - No memory is ever allocated from the global or default allocator.
//  - Injected exceptions are safely propagated during memory allocation.
//  - Precondition violations are detected in appropriate build modes.
// ----------------------------------------------------------------------------
// CREATORS
// [ 2] SortedVectorSet();
// [ 2] SortedVectorSet(const allocator_type&);
// [ 2] SortedVectorSet(const COMPARATOR&, const allocator_type& = {});
// [11] SortedVectorSet(ITER, ITER, const A&);
// [11] SortedVectorSet(ITER, ITER, const C& = {}, const A& = {});
// [11] SortedVectorSet(SortedUniqueTag, ITER, ITER, const A&);
// [11] SortedVectorSet(SortedUniqueTag, ITER, ITER, const C&, A = {});
// [11] SortedVectorSet(SortedUniqueTag, MovableRef<Container>, A = {});
// [11] SortedVectorSet(SortedUniqueTag, MovableRef<Container>, C, A);
// [11] SortedVectorSet(initializer_list<KEY>, const A&);
// [11] SortedVectorSet(initializer_list<KEY>, const C& = {}, A = {});
// [ 7] SortedVectorSet(const SortedVectorSet&, const A& = {});
// [10] SortedVectorSet(MovableRef<SortedVectorSet>);
// [10] SortedVectorSet(MovableRef<SortedVectorSet>, const A&);
// [ 2] ~SortedVectorSet();
//
// MANIPULATORS
// [ 9] SortedVectorSet& operator=(const SortedVectorSet&);
// [10] SortedVectorSet& operator=(MovableRef<SortedVectorSet>);
// [11] SortedVectorSet& operator=(initializer_list<KEY>);
// [ 2] void clear();
// [13] pair<iterator, bool> emplace(ARGS&&...);
// [13] iterator emplace_hint(const_iterator, ARGS&&...);
// [14] iterator erase(const_iterator);
// [14] size_type erase(const key_type&);
// [14] iterator erase(const_iterator, const_iterator);
// [15] container_type extract();
// [13] pair<iterator, bool> insert(const value_type&);
// [ 2] pair<iterator, bool> insert(MovableRef<value_type>);
// [13] iterator insert(const_iterator, const value_type&);
// [13] iterator insert(const_iterator, MovableRef<value_type>);
// [13] void insert(INPUT_ITERATOR, INPUT_ITERATOR);
// [13] void insert(SortedUniqueTag, INPUT_ITERATOR, INPUT_ITERATOR);
// [13] void insert(initializer_list<KEY>);
// [15] void replace(MovableRef<container_type>);
// [15] void reserve(size_type);
// [15] void shrink_to_fit();
// [ 8] void swap(SortedVectorSet&);
//
// ACCESSORS
// [ 4] const_iterator begin() const;
// [ 4] const_iterator cbegin() const;
// [ 4] const_iterator end() const;
// [ 4] const_iterator cend() const;
// [ 4] const_reverse_iterator rbegin() const;
// [ 4] const_reverse_iterator crbegin() const;
// [ 4] const_reverse_iterator rend() const;
// [ 4] const_reverse_iterator crend() const;
// [ 4] size_type capacity() const;
// [12] bool contains(const key_type&) const;
// [12] bool contains(const LOOKUP_KEY&) const;
// [12] size_type count(const key_type&) const;
// [12] size_type count(const LOOKUP_KEY&) const;
// [ 4] const container_type& sequence() const;
// [ 4] bool empty() const;
// [12] pair<CIter, CIter> equal_range(const key_type&) const;
// [12] pair<CIter, CIter> equal_range(const LOOKUP_KEY&) const;
// [12] const_iterator find(const key_type&) const;
// [12] const_iterator find(const LOOKUP_KEY&) const;
// [ 4] allocator_type get_allocator() const;
// [ 4] key_compare key_comp() const;
// [12] const_iterator lower_bound(const key_type&) const;
// [12] const_iterator lower_bound(const LOOKUP_KEY&) const;
// [ 4] size_type max_size() const;
// [ 5] ostream& print(ostream&, int level = 0, int sPL = 4) const;
// [ 4] size_type size() const;
// [12] const_iterator upper_bound(const key_type&) const;
// [12] const_iterator upper_bound(const LOOKUP_KEY&) const;
// [ 4] value_compare value_comp() const;
//
// FREE OPERATORS
// [ 6] bool operator==(const SortedVectorSet&, const SortedVectorSet&);
// [ 6] bool operator!=(const SortedVectorSet&, const SortedVectorSet&);
// [ 5] ostream& operator<<(ostream&, const SortedVectorSet&);
//
// FREE FUNCTIONS
// [ 8] void swap(SortedVectorSet&, SortedVectorSet&);
//
// SortedVectorSet_EntryUtil
// [ 4] static const KEY& key(const KEY& entry);
// ----------------------------------------------------------------------------
// [ 1] BREATHING TEST
// [ 3] int ggg(Obj *object, const char *spec, bool verbose = true);
// [ 3] Obj& gg(Obj *object, const char *spec);
// [13] CONCERN: inserting an element of the set itself (aliasing)
// [15] CONCERN: iterators are invalidated only as documented
// [16] CONCERN: the type has the expected traits
// [16] CONCERN: precondition violations are detected
// [17] USAGE EXAMPLE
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

#define ASSERT_SAFE_PASS_RAW(EXPR) BSLS_ASSERTTEST_ASSERT_SAFE_PASS_RAW(EXPR)
#define ASSERT_SAFE_FAIL_RAW(EXPR) BSLS_ASSERTTEST_ASSERT_SAFE_FAIL_RAW(EXPR)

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

                            // ====================
                            // class TestComparator
                            // ====================

/// This class orders `bsltf` test values by their identifiers, counts its
/// calls in `g_numCompares`, and has an identity so that tests can tell
/// which comparator a container holds.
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

    /// Return the identity of this functor.
    int id() const
    {
        return d_id;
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
/// the container, which clears itself if an element shift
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
// character code, using the primary manipulator
// `insert(MovableRef<value_type>)`.  A letter may appear more than once:
// inserting a present key is a no-op.
//
// Spec           Set, in order
// -------------  ----------------------------------------------------------
// ""             empty
// "A"            A
// "CBA"          A B C
// "ABA"          A B
// ----------------------------------------------------------------------------

/// Configure the specified `object` according to the specified `spec`,
/// using only the primary manipulator `insert(MovableRef<value_type>)`.
/// Optionally specify a `false` `verboseFlag` to suppress diagnostics on an
/// invalid spec.  Return the index of the first invalid character, and a
/// negative value otherwise.
template <class OBJ>
int ggg(OBJ *object, const char *spec, bool verboseFlag = true)
{
    typedef typename OBJ::value_type Value;

    for (int i = 0; spec[i]; ++i) {
        const char c = spec[i];
        if (c < 'A' || 'Z' < c) {
            if (verboseFlag) {
                cout << "Error, bad character ('" << c << "') in spec \""
                     << spec << "\" at position " << i << '.' << endl;
            }
            return i;                                                 // RETURN
        }
        TestValue<Value> value(c);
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
/// characters of the specified `spec`, in order.
template <class TYPE>
void fillVector(bsl::vector<TYPE> *container, const char *spec)
{
    for (; *spec; ++spec) {
        TestValue<TYPE> value(*spec);
        container->push_back(MoveUtil::move(value.object()));
    }
}

// ============================================================================
//                     TRANSPARENT COMPARATOR SUPPORT
// ----------------------------------------------------------------------------

                                 // ==========
                                 // class Name
                                 // ==========

/// This class refers to a C string; it is a lookup key for sets of
/// `bsl::string` that is not convertible to `bsl::string`, so that only the
/// transparent lookup overloads accept it.
class Name {

    // DATA
    const char *d_text_p;  // referenced string (held, not owned)

  public:
    // CREATORS

    /// Create a `Name` referring to the specified `text`.
    explicit Name(const char *text)
    : d_text_p(text)
    {
    }

    // ACCESSORS

    /// Return the referenced string.
    const char *text() const
    {
        return d_text_p;
    }
};

                          // ========================
                          // struct TransparentLess
                          // ========================

/// This transparent comparator orders `bsl::string` and `Name` objects by
/// their characters.
struct TransparentLess {

    // TYPES
    typedef void is_transparent;

    // ACCESSORS

    /// Return `true` if the specified `lhs` is ordered before the specified
    /// `rhs`, and `false` otherwise.
    bool operator()(const bsl::string& lhs, const bsl::string& rhs) const
    {
        return lhs < rhs;
    }

    /// Return `true` if the specified `lhs` is ordered before the specified
    /// `rhs`, and `false` otherwise.
    bool operator()(const bsl::string& lhs, const Name& rhs) const
    {
        return bsl::strcmp(lhs.c_str(), rhs.text()) < 0;
    }

    /// Return `true` if the specified `lhs` is ordered before the specified
    /// `rhs`, and `false` otherwise.
    bool operator()(const Name& lhs, const bsl::string& rhs) const
    {
        return bsl::strcmp(lhs.text(), rhs.c_str()) < 0;
    }
};

// ============================================================================
//                     TEST DRIVER TEMPLATE
// ----------------------------------------------------------------------------

                            // =================
                            // struct TestDriver
                            // =================

/// This `struct` provides a namespace for test cases that are run for a
/// number of (template parameter) `TYPE` element types.
template <class TYPE>
struct TestDriver {

    // TYPES
    typedef bdlc::SortedVectorSet<TYPE, TestComparator> Obj;
    typedef typename Obj::container_type                Container;
    typedef typename Obj::iterator                      Iter;
    typedef typename Obj::const_iterator                CIter;
    typedef typename Obj::const_reverse_iterator        CRIter;
    typedef bsltf::TestValuesArray<TYPE>                Values;

    // CONSTANTS

    /// `true` if shifting elements of `TYPE` cannot throw, so that single
    /// insertions provide the strong guarantee.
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

    /// Test the range and sorted-container constructors.
    static void testCase11();

    /// Test the lookup methods.
    static void testCase12();

    /// Test the `insert` overloads taking a `const` reference or a range.
    static void testCase13Copy();

    /// Test the `insert` overloads taking a `MovableRef`, and `emplace`.
    static void testCase13Move();

    /// Test the `erase` methods.
    static void testCase14();

    /// Test `extract`, `replace`, `reserve`, and `shrink_to_fit`.
    static void testCase15();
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

        for (char cfg = 'a'; cfg <= 'd'; ++cfg) {
            bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
            bslma::TestAllocator         da("default", veryVeryVeryVerbose);
            bslma::DefaultAllocatorGuard dag(&da);

            Obj                  *objPtr = 0;
            bslma::TestAllocator *objAllocatorPtr = 0;
            int                   comparatorId    = 0;

            switch (cfg) {
              case 'a': {
                objPtr          = new (da) Obj();
                objAllocatorPtr = &da;
              } break;
              case 'b': {
                objPtr          = new (oa) Obj(&oa);
                objAllocatorPtr = &oa;
              } break;
              case 'c': {
                objPtr          = new (da) Obj(TestComparator(LINE));
                objAllocatorPtr = &da;
                comparatorId    = LINE;
              } break;
              case 'd': {
                objPtr          = new (oa) Obj(TestComparator(LINE), &oa);
                objAllocatorPtr = &oa;
                comparatorId    = LINE;
              } break;
            }

            bslma::TestAllocator& ta = *objAllocatorPtr;
            Obj&                  mX = *objPtr;
            const Obj&            X  = mX;

            const bsls::Types::Int64 OBJ_BLOCKS = ta.numBlocksTotal();

            ASSERTV(NAME, LINE, cfg, &ta == X.get_allocator().mechanism());
            ASSERTV(NAME, LINE, cfg, comparatorId == X.key_comp().id());
            ASSERTV(NAME, LINE, cfg, verifySpec(X, "", &ta));

            // The constructor allocates nothing (besides the object itself).

            ASSERTV(NAME, LINE, cfg, 1 == OBJ_BLOCKS);

            for (int i = 0; SPEC[i]; ++i) {
                const bsl::string BEFORE = sortedUniquePrefix(SPEC, i);
                const bsl::string AFTER  = sortedUniquePrefix(SPEC, i + 1);
                const bool        IS_NEW = BEFORE.size() != AFTER.size();

                TestValue<TYPE>       value(SPEC[i]);
                bsl::pair<Iter, bool> rc =
                                     mX.insert(MoveUtil::move(value.object()));

                ASSERTV(NAME, LINE, cfg, i, IS_NEW == rc.second);
                ASSERTV(NAME, LINE, cfg, i,
                        SPEC[i] == TTF::getIdentifier(*rc.first));
                ASSERTV(NAME, LINE, cfg, i, verifySpec(X, AFTER.c_str(), &ta));
            }
            ASSERTV(NAME, LINE, cfg, verifySpec(X, RESULTS, &ta));

            const bsl::size_t CAPACITY = X.capacity();
            mX.clear();
            ASSERTV(NAME, LINE, cfg, verifySpec(X, "", &ta));
            ASSERTV(NAME, LINE, cfg, CAPACITY == X.capacity());

            gg(&mX, SPEC);
            ASSERTV(NAME, LINE, cfg, verifySpec(X, RESULTS, &ta));

            ta.deleteObject(objPtr);

            ASSERTV(NAME, LINE, cfg, 0 == oa.numBlocksInUse());
            ASSERTV(NAME, LINE, cfg, 0 == da.numBlocksInUse());
            if ('b' == cfg || 'd' == cfg) {
                ASSERTV(NAME, LINE, cfg, 0 == da.numBlocksTotal());
            }
        }

        // Exception safety of `insert` from each prefix of `SPEC`.

        bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator         da("default", veryVeryVeryVerbose);
        bslma::DefaultAllocatorGuard dag(&da);

        for (int i = 0; SPEC[i]; ++i) {
            const bsl::string BEFORE = sortedUniquePrefix(SPEC, i);
            const bsl::string AFTER  = sortedUniquePrefix(SPEC, i + 1);
            const bsl::string PREFIX(SPEC, i, g_scratch_p);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                oa.setAllocationLimit(-1);
                Obj             mX(&oa);
                const Obj&      X = gg(&mX, PREFIX.c_str());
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

        Obj mX(&oa);  const Obj& X = mX;

        ASSERTV(NAME, LINE, 0 > ggg(&mX, SPEC));
        ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));

        Obj        mY(&oa);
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

        Obj mX(&oa);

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

        Obj        mX(TestComparator(LINE), &oa);
        const Obj& X = gg(&mX, SPEC);

        bslma::TestAllocatorMonitor oam(&oa);

        ASSERTV(NAME, LINE, LENGTH == X.size());
        ASSERTV(NAME, LINE, (0 == LENGTH) == X.empty());
        ASSERTV(NAME, LINE, LENGTH <= X.capacity());
        ASSERTV(NAME, LINE, X.sequence().capacity() == X.capacity());
        ASSERTV(NAME, LINE, X.sequence().max_size() == X.max_size());
        ASSERTV(NAME, LINE, LINE == X.key_comp().id());
        ASSERTV(NAME, LINE, LINE == X.value_comp().id());
        ASSERTV(NAME, LINE, &oa == X.get_allocator().mechanism());
        ASSERTV(NAME, LINE, 0 == LENGTH || &X.sequence()[0] == &*X.begin());

        ASSERTV(NAME, LINE, X.begin() == X.cbegin());
        ASSERTV(NAME, LINE, X.end()   == X.cend());
        ASSERTV(NAME, LINE, X.rbegin() == X.crbegin());
        ASSERTV(NAME, LINE, X.rend()   == X.crend());
        ASSERTV(NAME, LINE, LENGTH == static_cast<bsl::size_t>(
                                                         X.end() - X.begin()));
        ASSERTV(NAME, LINE, LENGTH == static_cast<bsl::size_t>(
                                                       X.rend() - X.rbegin()));

        bsl::size_t i = 0;
        for (CIter it = X.cbegin(); it != X.cend(); ++it, ++i) {
            ASSERTV(NAME, LINE, i, RESULTS[i] == TTF::getIdentifier(*it));
            ASSERTV(NAME, LINE, i,
                    &*it == &bdlc::SortedVectorSet_EntryUtil<TYPE>::key(*it));
        }
        ASSERTV(NAME, LINE, LENGTH == i);

        for (CRIter it = X.crbegin(); it != X.crend(); ++it) {
            --i;
            ASSERTV(NAME, LINE, i, RESULTS[i] == TTF::getIdentifier(*it));
        }
        ASSERTV(NAME, LINE, 0 == i);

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

        ASSERTV(NAME, LINE1,   X == X);
        ASSERTV(NAME, LINE1, !(X != X));

        for (int tj = 0; tj < NUM_DEFAULT_DATA; ++tj) {
            const int         LINE2    = DEFAULT_DATA[tj].d_line;
            const char *const SPEC2    = DEFAULT_DATA[tj].d_spec;
            const char *const RESULTS2 = DEFAULT_DATA[tj].d_results;

            const bool EXP = 0 == bsl::strcmp(RESULTS1, RESULTS2);

            Obj        mY(TestComparator(2), &oa2);
            const Obj& Y = gg(&mY, SPEC2);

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

        Obj        mZ(TestComparator(LINE), &sa);
        const Obj& Z = gg(&mZ, SPEC);

        bslma::TestAllocatorMonitor sam(&sa);

        BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
            const Obj X(Z, &oa);

            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
            ASSERTV(NAME, LINE, Z == X);
            ASSERTV(NAME, LINE, LINE == X.key_comp().id());
            ASSERTV(NAME, LINE, &oa == X.get_allocator().mechanism());
        } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

        // Without an allocator, the copy uses the default allocator.

        {
            const Obj X(Z);

            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &da));
            ASSERTV(NAME, LINE, &da == X.get_allocator().mechanism());
            ASSERTV(NAME, LINE, LINE == X.key_comp().id());
        }
        ASSERTV(NAME, LINE, 0 == da.numBlocksInUse());

        ASSERTV(NAME, LINE, verifySpec(Z, RESULTS, &sa));
        ASSERTV(NAME, LINE, sam.isTotalSame());
        ASSERTV(NAME, LINE, 0 == oa.numBlocksInUse());
    }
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

        {
            Obj        mX(TestComparator(1), &oa);
            const Obj& X = gg(&mX, SPEC1);

            bslma::TestAllocatorMonitor oam(&oa);

            mX.swap(mX);
            ASSERTV(NAME, LINE1, verifySpec(X, RESULTS1, &oa));
            bdlc::swap(mX, mX);
            ASSERTV(NAME, LINE1, verifySpec(X, RESULTS1, &oa));
            ASSERTV(NAME, LINE1, 1 == X.key_comp().id());
            ASSERTV(NAME, LINE1, oam.isTotalSame());
        }

        for (int tj = 0; tj < NUM_DEFAULT_DATA; ++tj) {
            const int         LINE2    = DEFAULT_DATA[tj].d_line;
            const char *const SPEC2    = DEFAULT_DATA[tj].d_spec;
            const char *const RESULTS2 = DEFAULT_DATA[tj].d_results;

            {
                Obj        mX(TestComparator(1), &oa);
                const Obj& X = gg(&mX, SPEC1);
                Obj        mY(TestComparator(2), &oa);
                const Obj& Y = gg(&mY, SPEC2);

                bslma::TestAllocatorMonitor oam(&oa);

                mX.swap(mY);
                ASSERTV(NAME, LINE1, LINE2, verifySpec(X, RESULTS2, &oa));
                ASSERTV(NAME, LINE1, LINE2, verifySpec(Y, RESULTS1, &oa));
                ASSERTV(NAME, LINE1, LINE2, 2 == X.key_comp().id());
                ASSERTV(NAME, LINE1, LINE2, 1 == Y.key_comp().id());

                bdlc::swap(mX, mY);
                ASSERTV(NAME, LINE1, LINE2, verifySpec(X, RESULTS1, &oa));
                ASSERTV(NAME, LINE1, LINE2, verifySpec(Y, RESULTS2, &oa));
                ASSERTV(NAME, LINE1, LINE2, oam.isTotalSame());
            }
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
                ASSERTV(NAME, LINE1, LINE2, 2 == X.key_comp().id());
                ASSERTV(NAME, LINE1, LINE2, 1 == Y.key_comp().id());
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

        {
            Obj        mX(TestComparator(1), &oa);
            const Obj& X = gg(&mX, SPEC1);

            bslma::TestAllocatorMonitor oam(&oa);

            Obj *mR = &(mX = X);
            ASSERTV(NAME, LINE1, mR == &mX);
            ASSERTV(NAME, LINE1, verifySpec(X, RESULTS1, &oa));
            ASSERTV(NAME, LINE1, oam.isTotalSame());
        }

        for (int tj = 0; tj < NUM_DEFAULT_DATA; ++tj) {
            const int         LINE2 = DEFAULT_DATA[tj].d_line;
            const char *const SPEC2 = DEFAULT_DATA[tj].d_spec;

            Obj        mZ(TestComparator(1), &sa);
            const Obj& Z = gg(&mZ, SPEC1);
            Obj        mX(TestComparator(2), &oa);
            const Obj& X = gg(&mX, SPEC2);

            const bsl::string ORIGINAL = sortedUnique(SPEC2);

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
            ASSERTV(NAME, LINE1, LINE2, 1 == X.key_comp().id());
            ASSERTV(NAME, LINE1, LINE2, verifySpec(Z, RESULTS1, &sa));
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

        {
            Obj         mZ(TestComparator(LINE), &oa);  gg(&mZ, SPEC);
            const CIter B = mZ.begin();

            bslma::TestAllocatorMonitor oam(&oa);

            const Obj X(MoveUtil::move(mZ));

            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
            ASSERTV(NAME, LINE, LINE == X.key_comp().id());
            ASSERTV(NAME, LINE, &oa == X.get_allocator().mechanism());
            ASSERTV(NAME, LINE, B == X.begin());
            ASSERTV(NAME, LINE, oam.isTotalSame());
        }
        {
            Obj         mZ(TestComparator(LINE), &oa);  gg(&mZ, SPEC);
            const CIter B = mZ.begin();

            bslma::TestAllocatorMonitor oam(&oa);

            const Obj X(MoveUtil::move(mZ), &oa);

            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
            ASSERTV(NAME, LINE, B == X.begin());
            ASSERTV(NAME, LINE, oam.isTotalSame());
        }
        {
            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                Obj mZ(TestComparator(LINE), &oa2);  gg(&mZ, SPEC);

                const Obj X(MoveUtil::move(mZ), &oa);

                ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
                ASSERTV(NAME, LINE, LINE == X.key_comp().id());
                ASSERTV(NAME, LINE, &oa == X.get_allocator().mechanism());
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
        }

        for (int tj = 0; tj < NUM_DEFAULT_DATA; ++tj) {
            const int         LINE2 = DEFAULT_DATA[tj].d_line;
            const char *const SPEC2 = DEFAULT_DATA[tj].d_spec;

            {
                Obj         mZ(TestComparator(1), &oa);  gg(&mZ, SPEC);
                Obj         mX(TestComparator(2), &oa);
                const Obj&  X = gg(&mX, SPEC2);
                const CIter B = mZ.begin();

                bslma::TestAllocatorMonitor oam(&oa);

                Obj *mR = &(mX = MoveUtil::move(mZ));

                ASSERTV(NAME, LINE, LINE2, mR == &mX);
                ASSERTV(NAME, LINE, LINE2, verifySpec(X, RESULTS, &oa));
                ASSERTV(NAME, LINE, LINE2, 1 == X.key_comp().id());
                ASSERTV(NAME, LINE, LINE2, B == X.begin());
                ASSERTV(NAME, LINE, LINE2, !oam.isTotalUp());
            }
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
                ASSERTV(NAME, LINE, LINE2, 1 == X.key_comp().id());
            }
        }

        {
            Obj        mX(TestComparator(LINE), &oa);
            const Obj& X = gg(&mX, SPEC);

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
    bslma::TestAllocator         oa2("other",  veryVeryVeryVerbose);
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);

    for (int ti = 0; ti < NUM_DEFAULT_DATA; ++ti) {
        const int         LINE    = DEFAULT_DATA[ti].d_line;
        const char *const SPEC    = DEFAULT_DATA[ti].d_spec;
        const char *const RESULTS = DEFAULT_DATA[ti].d_results;

        // Range constructors (single-pass input iterators).

        BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
            Values    values(SPEC, g_scratch_p);
            const Obj X(values.begin(), values.end(), &oa);

            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
            ASSERTV(NAME, LINE, 0 == X.key_comp().id());
        } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

        BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
            Values    values(SPEC, g_scratch_p);
            const Obj X(values.begin(),
                        values.end(),
                        TestComparator(LINE),
                        &oa);

            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
            ASSERTV(NAME, LINE, LINE == X.key_comp().id());
        } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

        {
            Values    values(SPEC, g_scratch_p);
            const Obj X(values.begin(), values.end());

            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &da));
            ASSERTV(NAME, LINE, &da == X.get_allocator().mechanism());
        }

        // Sorted-unique range constructors.

        BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
            Values    values(RESULTS, g_scratch_p);
            const Obj X(bdlc::SortedUniqueTag(),
                        values.begin(),
                        values.end(),
                        &oa);

            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
        } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

        BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
            Values    values(RESULTS, g_scratch_p);
            const Obj X(bdlc::SortedUniqueTag(),
                        values.begin(),
                        values.end(),
                        TestComparator(LINE),
                        &oa);

            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
            ASSERTV(NAME, LINE, LINE == X.key_comp().id());
        } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

        {
            Values    values(RESULTS, g_scratch_p);
            const Obj X(bdlc::SortedUniqueTag(), values.begin(), values.end());

            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &da));
        }
        ASSERTV(NAME, LINE, 0 == da.numBlocksInUse());

        // Sorted-container constructors: adopt with the same allocator
        // (no allocation, same storage), move-insert otherwise.

        {
            Container c(&oa);
            fillVector(&c, RESULTS);
            const TYPE *DATA = c.data();

            bslma::TestAllocatorMonitor oam(&oa);

            const Obj X(bdlc::SortedUniqueTag(), MoveUtil::move(c), &oa);

            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
            ASSERTV(NAME, LINE, X.empty() || DATA == &*X.begin());
            ASSERTV(NAME, LINE, oam.isTotalSame());
        }
        {
            Container c(&oa);
            fillVector(&c, RESULTS);

            const Obj X(bdlc::SortedUniqueTag(),
                        MoveUtil::move(c),
                        TestComparator(LINE),
                        &oa);

            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
            ASSERTV(NAME, LINE, LINE == X.key_comp().id());
        }
        BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
            Container c(&oa2);
            fillVector(&c, RESULTS);

            const Obj X(bdlc::SortedUniqueTag(),
                        MoveUtil::move(c),
                        TestComparator(LINE),
                        &oa);

            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
        } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
        {
            Container c(&da);
            fillVector(&c, RESULTS);

            const Obj X(bdlc::SortedUniqueTag(), MoveUtil::move(c));

            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &da));
        }
        ASSERTV(NAME, LINE, 0 == da.numBlocksInUse());
    }
    ASSERTV(NAME, 0 == oa.numBlocksInUse());
    ASSERTV(NAME, 0 == oa2.numBlocksInUse());
}

template <class TYPE>
void TestDriver<TYPE>::testCase12()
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

        Obj mX(&oa);  const Obj& X = gg(&mX, SPEC);

        bslma::TestAllocatorMonitor oam(&oa);

        for (char c = 'A' - 1; c <= 'Z' + 1; ++c) {
            const char *p   = bsl::strchr(RESULTS, c);
            const bool  HAS = 0 != p && '\0' != *p;

            bsl::size_t lower = 0;
            while (lower < LENGTH && RESULTS[lower] < c) {
                ++lower;
            }
            const bsl::size_t upper = HAS ? lower + 1 : lower;

            TestValue<TYPE> key(c);
            const TYPE&     K = key.object();
            const CIter     B = X.begin();

            ASSERTV(NAME, LINE, c, HAS == X.contains(K));
            ASSERTV(NAME, LINE, c, (HAS ? 1u : 0u) == X.count(K));
            ASSERTV(NAME, LINE, c, (HAS ? B + lower : X.end()) == X.find(K));
            ASSERTV(NAME, LINE, c, B + lower == X.lower_bound(K));
            ASSERTV(NAME, LINE, c, B + upper == X.upper_bound(K));

            const bsl::pair<CIter, CIter> R = X.equal_range(K);
            ASSERTV(NAME, LINE, c, B + lower == R.first);
            ASSERTV(NAME, LINE, c, B + upper == R.second);
        }
        ASSERTV(NAME, LINE, oam.isTotalSame());
    }
    ASSERTV(NAME, 0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase13Copy()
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
        //LINE  RANGE                        SORTED
        //----  ---------------------------  ------
        { L_,   "",                          true   },
        { L_,   "A",                         true   },
        { L_,   "BA",                        false  },
        { L_,   "ACEG",                      true   },
        { L_,   "JHFDBJHFDB",                false  },
        { L_,   "ABCDEFGHIJKLMNOPQRSTUVWXYZ", true   },
        { L_,   "XAXBXC",                    false  },
    };
    const int NUM_RANGES = sizeof RANGES / sizeof *RANGES;

    for (int ti = 0; ti < NUM_DEFAULT_DATA; ++ti) {
        const int         LINE    = DEFAULT_DATA[ti].d_line;
        const char *const SPEC    = DEFAULT_DATA[ti].d_spec;
        const char *const RESULTS = DEFAULT_DATA[ti].d_results;
        const int         LENGTH  = static_cast<int>(bsl::strlen(RESULTS));

        // Single values, copied.

        for (char c = 'A'; c <= 'Z'; c = static_cast<char>(c + 2)) {
            const bool        HAS   = 0 != bsl::strchr(RESULTS, c);
            const bsl::string AFTER = sortedUnique(RESULTS, c);
            const int         POS   = static_cast<int>(AFTER.find(c));

            for (int hint = -1; hint <= LENGTH; ++hint) {
                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    oa.setAllocationLimit(-1);
                    Obj             mX(&oa);
                    const Obj&      X = gg(&mX, SPEC);
                    TestValue<TYPE> value(c);
                    const TYPE&     V = value.object();
                    oa.setAllocationLimit(bslmaExceptionCounter);

                    ExceptionGuard<Obj> guard(&X,
                                              RESULTS,
                                              !k_NOTHROW_SHIFT,
                                              &oa,
                                              LINE);
                    Iter                result;
                    if (0 > hint) {
                        bsl::pair<Iter, bool> rc = mX.insert(V);
                        ASSERTV(NAME, LINE, c, !HAS == rc.second);
                        result = rc.first;
                    }
                    else {
                        result = mX.insert(X.begin() + hint, V);
                    }
                    guard.release();

                    ASSERTV(NAME, LINE, c, hint, X.begin() + POS == result);
                    ASSERTV(NAME, LINE, c, hint,
                            verifySpec(X, AFTER.c_str(), &oa));
                    ASSERTV(NAME, LINE, c, c == TTF::getIdentifier(V));
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            }
        }

        // Ranges.

        for (int tj = 0; tj < NUM_RANGES; ++tj) {
            const int         LINE2  = RANGES[tj].d_line;
            const char *const RANGE  = RANGES[tj].d_range;
            const bool        SORTED = RANGES[tj].d_sorted;

            const bsl::string AFTER = sortedUnique(RESULTS, RANGE);

            for (int tagged = 0; tagged < 2; ++tagged) {
                if (tagged && !SORTED) {
                    continue;                                       // CONTINUE
                }
                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    oa.setAllocationLimit(-1);
                    Obj        mX(&oa);
                    const Obj& X = gg(&mX, SPEC);
                    Values     values(RANGE, g_scratch_p);
                    oa.setAllocationLimit(bslmaExceptionCounter);

                    ExceptionGuard<Obj> guard(&X, RESULTS, false, &oa, LINE);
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
            }
        }

        // Aliasing: inserting (and emplacing) an element of the set itself
        // finds it and allocates nothing.

        Obj mX(&oa);  const Obj& X = gg(&mX, SPEC);

        bslma::TestAllocatorMonitor oam(&oa);

        for (int i = 0; i < LENGTH; ++i) {
            ASSERTV(NAME, LINE, i, !mX.insert(X.begin()[i]).second);
            ASSERTV(NAME, LINE, i,
                    X.begin() + i == mX.insert(X.end(), X.begin()[i]));
        }
        ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
        ASSERTV(NAME, LINE, oam.isTotalSame());

        for (int i = 0; i < LENGTH; ++i) {
            ASSERTV(NAME, LINE, i, !mX.emplace(X.begin()[i]).second);
            ASSERTV(NAME, LINE, i,
                    X.begin() + i == mX.emplace_hint(X.begin(),
                                                     X.begin()[i]));
        }
        ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
    }
    ASSERTV(NAME, 0 == oa.numBlocksInUse());
    ASSERTV(NAME, 0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase13Move()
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

        for (char c = 'A'; c <= 'Z'; c = static_cast<char>(c + 2)) {
            const bool        HAS   = 0 != bsl::strchr(RESULTS, c);
            const bsl::string AFTER = sortedUnique(RESULTS, c);
            const int         POS   = static_cast<int>(AFTER.find(c));

            for (int hint = 0; hint <= LENGTH; ++hint) {
                for (int method = 0; method < 4; ++method) {
                    // 0: insert(MovableRef)  1: insert(hint, MovableRef)
                    // 2: emplace             3: emplace_hint

                    if ((0 == method || 2 == method) && 0 != hint) {
                        continue;                                   // CONTINUE
                    }

                    BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                        oa.setAllocationLimit(-1);
                        Obj             mX(&oa);
                        const Obj&      X = gg(&mX, SPEC);
                        TestValue<TYPE> value(c);
                        const CIter     HINT = X.begin() + hint;
                        oa.setAllocationLimit(bslmaExceptionCounter);

                        ExceptionGuard<Obj> guard(&X,
                                                  RESULTS,
                                                  !k_NOTHROW_SHIFT,
                                                  &oa,
                                                  LINE);

                        Iter                result;
                        bool                inserted = !HAS;
                        switch (method) {
                          case 0: {
                            bsl::pair<Iter, bool> rc =
                                     mX.insert(MoveUtil::move(value.object()));
                            result   = rc.first;
                            inserted = rc.second;
                          } break;
                          case 1: {
                            result = mX.insert(
                                             HINT,
                                             MoveUtil::move(value.object()));
                          } break;
                          case 2: {
                            bsl::pair<Iter, bool> rc =
                                    mX.emplace(MoveUtil::move(value.object()));
                            result   = rc.first;
                            inserted = rc.second;
                          } break;
                          default: {
                            result = mX.emplace_hint(
                                             HINT,
                                             MoveUtil::move(value.object()));
                          } break;
                        }
                        guard.release();

                        ASSERTV(NAME, LINE, c, method, !HAS == inserted);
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
void TestDriver<TYPE>::testCase14()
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

        for (int i = 0; i < LENGTH; ++i) {
            bsl::string after(RESULTS, g_scratch_p);
            after.erase(i, 1);

            Obj mX(&oa);  const Obj& X = gg(&mX, SPEC);

            const CIter B      = X.begin();
            const Iter  result = mX.erase(X.begin() + i);
            ASSERTV(NAME, LINE, i, X.begin() + i == result);
            ASSERTV(NAME, LINE, i, B == X.begin());
            ASSERTV(NAME, LINE, i, verifySpec(X, after.c_str(), &oa));
        }

        for (int i = 0; i <= LENGTH; ++i) {
            for (int j = i; j <= LENGTH; ++j) {
                bsl::string after(RESULTS, g_scratch_p);
                after.erase(i, j - i);

                Obj mX(&oa);  const Obj& X = gg(&mX, SPEC);

                const Iter result = mX.erase(X.begin() + i, X.begin() + j);
                ASSERTV(NAME, LINE, i, j, X.begin() + i == result);
                ASSERTV(NAME, LINE, i, j, verifySpec(X, after.c_str(), &oa));
            }
        }

        for (char c = 'A' - 1; c <= 'Z' + 1; ++c) {
            const char *p   = bsl::strchr(RESULTS, c);
            const bool  HAS = 0 != p && '\0' != *p;

            bsl::string after(RESULTS, g_scratch_p);
            if (HAS) {
                after.erase(p - RESULTS, 1);
            }

            Obj             mX(&oa);
            const Obj&      X = gg(&mX, SPEC);
            TestValue<TYPE> key(c);

            ASSERTV(NAME, LINE, c, (HAS ? 1u : 0u) == mX.erase(key.object()));
            ASSERTV(NAME, LINE, c, verifySpec(X, after.c_str(), &oa));

            // Aliasing: erase by a key that is an element of the set.

            if (!X.empty()) {
                const bsl::size_t SIZE = X.size();
                ASSERTV(NAME, LINE, c, 1u == mX.erase(*X.begin()));
                ASSERTV(NAME, LINE, c, SIZE - 1 == X.size());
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
    bslma::TestAllocator         oa2("other",  veryVeryVeryVerbose);
    bslma::TestAllocator         da("default", veryVeryVeryVerbose);
    bslma::DefaultAllocatorGuard dag(&da);

    for (int ti = 0; ti < NUM_DEFAULT_DATA; ++ti) {
        const int         LINE    = DEFAULT_DATA[ti].d_line;
        const char *const RESULTS = DEFAULT_DATA[ti].d_results;
        const bsl::size_t LENGTH  = bsl::strlen(RESULTS);

        Obj mX(&oa);  const Obj& X = gg(&mX, RESULTS);

        const TYPE *DATA = LENGTH ? &*X.begin() : 0;

        bslma::TestAllocatorMonitor oam(&oa);

        // `extract` gives up the storage; `replace` adopts it back.

        Container c = mX.extract();
        ASSERTV(NAME, LINE, X.empty());
        ASSERTV(NAME, LINE, LENGTH == c.size());
        ASSERTV(NAME, LINE, 0 == LENGTH || DATA == c.data());
        ASSERTV(NAME, LINE, &oa == c.get_allocator().mechanism());

        mX.replace(MoveUtil::move(c));
        ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
        ASSERTV(NAME, LINE, 0 == LENGTH || DATA == &*X.begin());
        ASSERTV(NAME, LINE, oam.isTotalSame());

        // `replace` with a vector having another allocator.

        {
            Container d(&oa2);
            fillVector(&d, "XYZ");
            mX.replace(MoveUtil::move(d));
            ASSERTV(NAME, LINE, verifySpec(X, "XYZ", &oa));
        }

        // `reserve` prevents reallocation by later insertions.

        mX.reserve(40);
        ASSERTV(NAME, LINE, 40 <= X.capacity());
        const TYPE *BEGIN = &*X.begin();
        gg(&mX, RESULTS);
        ASSERTV(NAME, LINE, BEGIN == &*X.begin());

        mX.shrink_to_fit();
        ASSERTV(NAME, LINE, X.size() == X.capacity());
    }
    ASSERTV(NAME, 0 == oa.numBlocksInUse());
    ASSERTV(NAME, 0 == oa2.numBlocksInUse());
    ASSERTV(NAME, 0 == da.numBlocksTotal());
}

// ============================================================================
//                         BENCHMARK SUPPORT (CASE -1)
// ----------------------------------------------------------------------------

/// Return a benchmark key of the (template parameter) type `KEY` made from
/// the specified `value`.
template <class KEY>
KEY makeBenchKey(Uint64 value);

template <>
int makeBenchKey<int>(Uint64 value)
{
    return static_cast<int>(value & 0x7FFFFFFF);
}

template <>
bsl::string makeBenchKey<bsl::string>(Uint64 value)
{
    char buffer[40];
    bsl::snprintf(buffer,
                  sizeof buffer,
                  "sym.%llx.field",
                  static_cast<unsigned long long>(value));
    return buffer;
}

/// Return a value derived from the specified `key`, used to fold lookup
/// results into a checksum.
Uint64 benchValue(int key)
{
    return static_cast<Uint64>(key);
}

/// Return a value derived from the specified `key`, used to fold lookup
/// results into a checksum.
Uint64 benchValue(const bsl::string& key)
{
    return key.size();
}

/// Return the average time, in nanoseconds per query, of looking up each of
/// the specified `queries` in the specified `set`, `rounds` times, adding
/// a result-dependent value to the specified `checksum`.
template <class SET, class KEY>
double benchLookups(const SET&              set,
                    const bsl::vector<KEY>& queries,
                    int                     rounds,
                    Uint64                 *checksum)
{
    bsls::Stopwatch timer;
    timer.start();
    for (int r = 0; r < rounds; ++r) {
        for (bsl::size_t i = 0; i < queries.size(); ++i) {
            typename SET::const_iterator it = set.find(queries[i]);
            *checksum += set.end() == it ? 1 : benchValue(*it);
        }
    }
    timer.stop();
    return timer.accumulatedWallTime() * 1e9 /
                              (static_cast<double>(rounds) * queries.size());
}

/// Return the average time, in nanoseconds per element, of iterating over
/// the specified `set` `rounds` times, adding to the specified `checksum`.
template <class SET>
double benchIterate(const SET& set, int rounds, Uint64 *checksum)
{
    bsls::Stopwatch timer;
    timer.start();
    for (int r = 0; r < rounds; ++r) {
        for (typename SET::const_iterator it = set.begin(); it != set.end();
                                                                        ++it) {
            *checksum += benchValue(*it);
        }
    }
    timer.stop();
    return timer.accumulatedWallTime() * 1e9 /
                                (static_cast<double>(rounds) * set.size());
}

/// Benchmark `bdlc::SortedVectorSet` against `bsl::set` for the (template
/// parameter) `KEY` type, named by the specified `keyName`, with the
/// specified `n` random keys, and print one line per operation.
template <class KEY>
void benchmark(const char *keyName, int n)
{
    typedef bdlc::SortedVectorSet<KEY> Flat;
    typedef bsl::set<KEY>              Tree;

    Uint64           state = 12345;
    bsl::vector<KEY> keys;
    bsl::vector<KEY> misses;
    for (int i = 0; i < n; ++i) {
        keys.push_back(makeBenchKey<KEY>(nextRandom64(&state)));
        misses.push_back(makeBenchKey<KEY>(nextRandom64(&state)));
    }
    bsl::vector<KEY> sorted(keys);
    bsl::sort(sorted.begin(), sorted.end());
    sorted.erase(bsl::unique(sorted.begin(), sorted.end()), sorted.end());

    const int rounds  = n >= 1000000 ? 1 : 1000000 / n;
    Uint64    sumFlat = 0;
    Uint64    sumTree = 0;

    bsls::Stopwatch timer;
    double          flat;
    double          tree;

    const double perBuild = 1e9 / (static_cast<double>(rounds) * n);

    // Build from unsorted input.

    timer.reset();  timer.start();
    for (int r = 0; r < rounds; ++r) {
        Flat s(keys.begin(), keys.end());
        sumFlat += s.size();
    }
    timer.stop();  flat = timer.accumulatedWallTime() * perBuild;
    timer.reset();  timer.start();
    for (int r = 0; r < rounds; ++r) {
        Tree s(keys.begin(), keys.end());
        sumTree += s.size();
    }
    timer.stop();  tree = timer.accumulatedWallTime() * perBuild;
    printf("%-6s %8d  build-unsorted   %9.1f %9.1f  ns/elem\n",
           keyName, n, flat, tree);

    // Build from sorted, unique input.

    timer.reset();  timer.start();
    for (int r = 0; r < rounds; ++r) {
        Flat s(bdlc::SortedUniqueTag(), sorted.begin(), sorted.end());
        sumFlat += s.size();
    }
    timer.stop();  flat = timer.accumulatedWallTime() * perBuild;
    timer.reset();  timer.start();
    for (int r = 0; r < rounds; ++r) {
        Tree s(sorted.begin(), sorted.end());
        sumTree += s.size();
    }
    timer.stop();  tree = timer.accumulatedWallTime() * perBuild;
    printf("%-6s %8d  build-sorted     %9.1f %9.1f  ns/elem\n",
           keyName, n, flat, tree);

    Flat flatSet(keys.begin(), keys.end());
    Tree treeSet(keys.begin(), keys.end());

    const int lookupRounds = n >= 1000000 ? 2 : 4000000 / n;

    flat = benchLookups(flatSet, keys, lookupRounds, &sumFlat);
    tree = benchLookups(treeSet, keys, lookupRounds, &sumTree);
    printf("%-6s %8d  lookup-hit       %9.1f %9.1f  ns/op\n",
           keyName, n, flat, tree);

    flat = benchLookups(flatSet, misses, lookupRounds, &sumFlat);
    tree = benchLookups(treeSet, misses, lookupRounds, &sumTree);
    printf("%-6s %8d  lookup-miss      %9.1f %9.1f  ns/op\n",
           keyName, n, flat, tree);

    flat = benchIterate(flatSet, lookupRounds * 4, &sumFlat);
    tree = benchIterate(treeSet, lookupRounds * 4, &sumTree);
    printf("%-6s %8d  iterate          %9.2f %9.2f  ns/elem\n",
           keyName, n, flat, tree);

    // Single (random-order) insertions; quadratic for the flat set, so
    // only up to 100,000 elements.

    if (n <= 100000) {
        timer.reset();  timer.start();
        for (int r = 0; r < rounds; ++r) {
            Flat s;
            for (int i = 0; i < n; ++i) {
                s.insert(keys[i]);
            }
            sumFlat += s.size();
        }
        timer.stop();  flat = timer.accumulatedWallTime() * perBuild;
        timer.reset();  timer.start();
        for (int r = 0; r < rounds; ++r) {
            Tree s;
            for (int i = 0; i < n; ++i) {
                s.insert(keys[i]);
            }
            sumTree += s.size();
        }
        timer.stop();  tree = timer.accumulatedWallTime() * perBuild;
        printf("%-6s %8d  single-insert    %9.1f %9.1f  ns/elem\n",
               keyName, n, flat, tree);
    }

    // Memory: bytes allocated (by the container and its elements) per
    // element, after building from unsorted input and shrinking.

    {
        bslma::TestAllocator ta;
        bsl::vector<KEY>     copy(keys.begin(), keys.end(), &ta);
        const double         base = static_cast<double>(ta.numBytesInUse());
        {
            Flat s(copy.begin(), copy.end(), &ta);
            s.shrink_to_fit();
            flat = (static_cast<double>(ta.numBytesInUse()) - base) /
                                                                     s.size();
        }
        {
            Tree s(copy.begin(), copy.end(), &ta);
            tree = (static_cast<double>(ta.numBytesInUse()) - base) /
                                                                     s.size();
        }
        printf("%-6s %8d  bytes/elem       %9.1f %9.1f\n",
               keyName, n, flat, tree);
    }

    ASSERTV(keyName, n, sumFlat == sumTree);
}

// ============================================================================
//                            USAGE EXAMPLE
// ----------------------------------------------------------------------------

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

///Example 1: Building a Read-Mostly Set of Identifiers
/// - - - - - - - - - - - - - - - - - - - - - - - - - -
// Suppose we receive a batch of (possibly repeated) security identifiers and
// want a compact, sorted set of the distinct identifiers against which we
// will perform many membership tests.
//
// First, we define the input data:
// ```
        const int         IDS[]   = { 1042, 17, 386, 17, 99,
                                      1042, 5, 386, 250 };
        const bsl::size_t NUM_IDS = sizeof IDS / sizeof *IDS;
// ```
// Then, we create the set from the unsorted batch in a single (bulk)
// operation, which sorts the input and removes duplicates:
// ```
        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        typedef bdlc::SortedVectorSet<int> IdSet;

        IdSet ids(IDS, IDS + NUM_IDS, &oa);

        ASSERT(6 == ids.size());
// ```
// Next, we perform membership tests and range queries:
// ```
        ASSERT( ids.contains(386));
        ASSERT(!ids.contains(387));

        IdSet::const_iterator it = ids.lower_bound(100);
        ASSERT(250 == *it);
        ASSERT(3   == ids.end() - it);   // random-access iterators
// ```
// Finally, we observe that the identifiers are stored contiguously in
// increasing order:
// ```
        const int EXPECTED[] = { 5, 17, 99, 250, 386, 1042 };
        ASSERT(bsl::equal(ids.begin(), ids.end(), EXPECTED));
// ```
      } break;
      case 16: {
        // --------------------------------------------------------------------
        // TRAITS AND PRECONDITIONS
        //
        // Concerns:
        // 1. The set declares `bslma::UsesBslmaAllocator` and
        //    `bslalg::HasStlIterators`, its `allocator_type` is
        //    `bsl::allocator<>`, its iterators are random access, and
        //    `iterator` and `const_iterator` are the same type.
        //
        // 2. The checkable preconditions of the forwarding methods are
        //    checked in safe mode: `swap` of sets with different allocators,
        //    sorted-unique input that is not sorted and unique, hints
        //    outside the set, and erasing `end()`.
        //
        // Plan:
        // 1. Check the traits and types with `BSLMF_ASSERT`.  (C-1)
        //
        // 2. Use `ASSERT_SAFE_FAIL_RAW` and `ASSERT_SAFE_PASS_RAW` (most
        //    checks are made by `bdlc_sortedvectorimp`, so the component
        //    of the failing assertion is not checked) at each boundary.
        //    (C-2)
        //
        // Testing:
        //   CONCERN: the type has the expected traits
        //   CONCERN: precondition violations are detected
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "TRAITS AND PRECONDITIONS" << endl
                          << "========================" << endl;

        typedef bdlc::SortedVectorSet<int> IntSet;

        BSLMF_ASSERT(bslma::UsesBslmaAllocator<IntSet>::value);
        BSLMF_ASSERT(bslalg::HasStlIterators<IntSet>::value);
        BSLMF_ASSERT((bsl::is_same<IntSet::allocator_type,
                                   bsl::allocator<> >::value));
        BSLMF_ASSERT((bsl::is_same<IntSet::iterator,
                                   IntSet::const_iterator>::value));
        BSLMF_ASSERT((bsl::is_same<IntSet::container_type,
                                   bsl::vector<int> >::value));
        BSLMF_ASSERT((bsl::is_same<IntSet::key_compare,
                                   bsl::less<int> >::value));
        BSLMF_ASSERT((bsl::is_same<
                          bsl::iterator_traits<IntSet::iterator>::
                                                         iterator_category,
                          bsl::random_access_iterator_tag>::value));

        bsls::AssertTestHandlerGuard hG;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator oa2("other", veryVeryVeryVerbose);

        const int SORTED[]   = { 1, 2, 3 };
        const int UNSORTED[] = { 1, 3, 2 };

        {
            IntSet mX(&oa);
            IntSet mY(&oa);
            IntSet mZ(&oa2);

            ASSERT_SAFE_FAIL_RAW(mX.swap(mZ));
            ASSERT_SAFE_PASS_RAW(mX.swap(mY));
        }
        {
            IntSet mX(&oa);

            ASSERT_SAFE_FAIL_RAW(mX.insert(bdlc::SortedUniqueTag(),
                                       UNSORTED,
                                       UNSORTED + 3));
            ASSERT_SAFE_PASS_RAW(mX.insert(bdlc::SortedUniqueTag(),
                                       SORTED,
                                       SORTED + 3));
            ASSERT_SAFE_FAIL_RAW(IntSet(bdlc::SortedUniqueTag(),
                                    UNSORTED,
                                    UNSORTED + 3,
                                    &oa));
            ASSERT_SAFE_PASS_RAW(IntSet(bdlc::SortedUniqueTag(),
                                    SORTED,
                                    SORTED + 3,
                                    &oa));

            bsl::vector<int> bad(UNSORTED, UNSORTED + 3, &oa);
            bsl::vector<int> good(SORTED, SORTED + 3, &oa);
            ASSERT_SAFE_FAIL_RAW(mX.replace(MoveUtil::move(bad)));
            ASSERT_SAFE_PASS_RAW(mX.replace(MoveUtil::move(good)));

            bsl::vector<int> bad2(UNSORTED, UNSORTED + 3, &oa);
            bsl::vector<int> good2(SORTED, SORTED + 3, &oa);
            ASSERT_SAFE_FAIL_RAW(IntSet(bdlc::SortedUniqueTag(),
                                    MoveUtil::move(bad2),
                                    &oa));
            ASSERT_SAFE_PASS_RAW(IntSet(bdlc::SortedUniqueTag(),
                                    MoveUtil::move(good2),
                                    &oa));
        }
        {
            IntSet mX(SORTED, SORTED + 3, &oa);  const IntSet& X = mX;

            ASSERT_SAFE_FAIL_RAW(mX.insert(X.end() + 1, 7));
            ASSERT_SAFE_PASS_RAW(mX.insert(X.end(), 7));
            ASSERT_SAFE_FAIL_RAW(mX.emplace_hint(X.end() + 1, 8));
            ASSERT_SAFE_PASS_RAW(mX.emplace_hint(X.end(), 8));
            ASSERT_SAFE_FAIL_RAW(mX.erase(X.end()));
            ASSERT_SAFE_PASS_RAW(mX.erase(X.end() - 1));
            ASSERT_SAFE_FAIL_RAW(mX.erase(X.end(), X.begin()));
            ASSERT_SAFE_PASS_RAW(mX.erase(X.begin(), X.begin()));
        }
      } break;
      case 15: {
        // --------------------------------------------------------------------
        // EXTRACT, REPLACE, RESERVE, AND SHRINK_TO_FIT
        //
        // Concerns:
        // 1. `extract` returns the underlying vector (same storage and
        //    allocator) and leaves the set empty; `replace` adopts a vector
        //    having the set's allocator without allocating, and move-inserts
        //    one having another allocator.
        //
        // 2. After `reserve(n)`, inserting up to `n` elements does not
        //    reallocate (iterators remain valid); `shrink_to_fit` makes the
        //    capacity equal to the size.
        //
        // Plan:
        // 1. For each row of the default table, extract and replace the
        //    vector, checking its storage address and allocations; then
        //    replace with a vector using another allocator.  (C-1)
        //
        // 2. Reserve, refill, and check `begin()`; shrink.  (C-2)
        //
        // Testing:
        //   container_type extract();
        //   void replace(MovableRef<container_type>);
        //   void reserve(size_type);
        //   void shrink_to_fit();
        //   CONCERN: iterators are invalidated only as documented
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "EXTRACT, REPLACE, RESERVE, AND SHRINK_TO_FIT"
                          << endl
                          << "============================================"
                          << endl;

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase15,
                                                 TEST_TYPES_COPYABLE);
      } break;
      case 14: {
        // --------------------------------------------------------------------
        // ERASE
        //
        // Concerns:
        // 1. `erase(position)` and `erase(first, last)` remove exactly the
        //    designated elements and return an iterator to the following
        //    element; elements before the erasure point do not move.
        //
        // 2. `erase(key)` removes the equivalent element, if any, and
        //    returns the number removed; the key may be an element of the
        //    set itself (aliasing).
        //
        // Plan:
        // 1. For each row of the default table, erase at every position,
        //    every range, and every key.  (C-1, 2)
        //
        // Testing:
        //   iterator erase(const_iterator);
        //   size_type erase(const key_type&);
        //   iterator erase(const_iterator, const_iterator);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "ERASE" << endl
                          << "=====" << endl;

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase14,
                                                 TEST_TYPES_MOVABLE);
      } break;
      case 13: {
        // --------------------------------------------------------------------
        // INSERT AND EMPLACE
        //
        // Concerns:
        // 1. Each `insert` and `emplace` overload inserts an absent key at
        //    its sorted position, finds a present key, returns the expected
        //    iterator (and flag), and allocates only from the set's
        //    allocator.
        //
        // 2. Range insertion (unsorted with duplicates, and sorted-unique)
        //    inserts the absent keys, with single-pass input iterators, and
        //    provides the strong guarantee.
        //
        // 3. Inserting or emplacing an element of the set itself (aliasing)
        //    changes nothing and allocates nothing.
        //
        // 4. If a single insertion throws, the set is unchanged, or (only
        //    for element types whose moves may throw) empty.
        //
        // 5. `insert(initializer_list)` inserts the absent keys.
        //
        // Plan:
        // 1. For each row of the default table, insert keys with every
        //    overload (and hint) inside the exception-test loop, checking
        //    failures with `ExceptionGuard`.  (C-1, 2, 4)
        //
        // 2. Insert and emplace each element of the set into itself.  (C-3)
        //
        // 3. Insert initializer lists into `int` sets.  (C-5)
        //
        // Testing:
        //   pair<iterator, bool> emplace(ARGS&&...);
        //   iterator emplace_hint(const_iterator, ARGS&&...);
        //   pair<iterator, bool> insert(const value_type&);
        //   iterator insert(const_iterator, const value_type&);
        //   iterator insert(const_iterator, MovableRef<value_type>);
        //   void insert(INPUT_ITERATOR, INPUT_ITERATOR);
        //   void insert(SortedUniqueTag, INPUT_ITERATOR, INPUT_ITERATOR);
        //   void insert(initializer_list<KEY>);
        //   CONCERN: inserting an element of the set itself (aliasing)
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "INSERT AND EMPLACE" << endl
                          << "==================" << endl;

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase13Move,
                                                 TEST_TYPES_MOVABLE);

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase13Copy,
                                                 TEST_TYPES_COPYABLE);

        if (verbose) cout << "\tEmplacing from several arguments" << endl;
        {
            bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
            bslma::TestAllocator         da("default", veryVeryVeryVerbose);
            bslma::DefaultAllocatorGuard dag(&da);

            bdlc::SortedVectorSet<bsl::string> mX(&oa);

            const char *LONG = "a string too long for the short buffer";

            ASSERT(mX.emplace(LONG, 6).second);        // "a stri"
            ASSERT(mX.emplace(LONG).second);
            ASSERT(!mX.emplace(LONG, 6).second);
            ASSERT(mX.emplace_hint(mX.end(), 3, 'z') == mX.end() - 1);
            ASSERT(3 == mX.size());
            ASSERT(&oa == mX.begin()[1].get_allocator().mechanism());
            ASSERT(0 == da.numBlocksTotal());
        }

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
        if (verbose) cout << "\tInitializer lists" << endl;
        {
            bslma::TestAllocator oa("object", veryVeryVeryVerbose);

            bdlc::SortedVectorSet<int> mX(&oa);
            mX.insert({ 5, 1, 5, 3 });
            ASSERT(3 == mX.size());
            mX.insert({ 2, 3 });
            ASSERT(4 == mX.size());
            ASSERT(2 == mX.begin()[1]);
        }
#endif
      } break;
      case 12: {
        // --------------------------------------------------------------------
        // LOOKUP
        //
        // Concerns:
        // 1. `find`, `lower_bound`, `upper_bound`, `equal_range`,
        //    `contains`, and `count` return the correct results for keys
        //    below, between, equal to, and above the keys of the set, and
        //    allocate nothing.
        //
        // 2. With a transparent comparator, the `LOOKUP_KEY` overloads accept
        //    a key of another type without creating a `key_type` object.
        //
        // 3. With a non-transparent comparator, a lookup argument is
        //    converted to `key_type`.
        //
        // Plan:
        // 1. For each row of the default table, look up every key and
        //    compare with positions computed from the expected sequence.
        //    (C-1)
        //
        // 2. Look up `Name` keys (not convertible to `bsl::string`) in a set
        //    using `TransparentLess`, checking that the default allocator is
        //    not used.  (C-2)
        //
        // 3. Look up long C strings in a `bsl::less<bsl::string>` set and
        //    observe the temporary strings in the default allocator.  (C-3)
        //
        // Testing:
        //   bool contains(const key_type&) const;
        //   bool contains(const LOOKUP_KEY&) const;
        //   size_type count(const key_type&) const;
        //   size_type count(const LOOKUP_KEY&) const;
        //   pair<CIter, CIter> equal_range(const key_type&) const;
        //   pair<CIter, CIter> equal_range(const LOOKUP_KEY&) const;
        //   const_iterator find(const key_type&) const;
        //   const_iterator find(const LOOKUP_KEY&) const;
        //   const_iterator lower_bound(const key_type&) const;
        //   const_iterator lower_bound(const LOOKUP_KEY&) const;
        //   const_iterator upper_bound(const key_type&) const;
        //   const_iterator upper_bound(const LOOKUP_KEY&) const;
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "LOOKUP" << endl
                          << "======" << endl;

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase12,
                                                 TEST_TYPES_MOVABLE);

        if (verbose) cout << "\tTransparent comparator" << endl;
        {
            bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
            bslma::TestAllocator         da("default", veryVeryVeryVerbose);
            bslma::DefaultAllocatorGuard dag(&da);

            typedef bdlc::SortedVectorSet<bsl::string, TransparentLess> TSet;
            typedef TSet::const_iterator                                TIter;

            static const char *const WORDS[] = {
                "apple-is-a-long-enough-word",
                "banana-is-a-long-enough-word",
                "cherry-is-a-long-enough-word",
            };

            TSet        mX(&oa);
            const TSet& X = mX;
            for (int i = 0; i < 3; ++i) {
                mX.insert(bsl::string(WORDS[i], &oa));
            }

            const Name APPLE(WORDS[0]);
            const Name BANANA(WORDS[1]);
            const Name ZEBRA("zebra-is-a-long-enough-word");
            const Name AARDVARK("aardvark-is-a-long-enough-word");

            ASSERT(X.contains(BANANA));
            ASSERT(!X.contains(ZEBRA));
            ASSERT(1 == X.count(APPLE));
            ASSERT(0 == X.count(AARDVARK));
            ASSERT(X.begin() + 1 == X.find(BANANA));
            ASSERT(X.end() == X.find(ZEBRA));
            ASSERT(X.begin() == X.lower_bound(AARDVARK));
            ASSERT(X.begin() + 1 == X.lower_bound(BANANA));
            ASSERT(X.begin() + 2 == X.upper_bound(BANANA));
            ASSERT(X.end() == X.upper_bound(ZEBRA));

            const bsl::pair<TIter, TIter> R = X.equal_range(APPLE);
            ASSERT(X.begin() == R.first);
            ASSERT(X.begin() + 1 == R.second);

            ASSERT(0 == da.numBlocksTotal());
        }

        if (verbose) cout << "\tNon-transparent comparator" << endl;
        {
            bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
            bslma::TestAllocator         da("default", veryVeryVeryVerbose);
            bslma::DefaultAllocatorGuard dag(&da);

            const char *LONG = "a string too long for the short buffer";

            bdlc::SortedVectorSet<bsl::string> mX(&oa);
            mX.insert(bsl::string(LONG, &oa));

            ASSERT(0 == da.numBlocksTotal());
            ASSERT(mX.contains(LONG));               // converts to a string
            ASSERT(0 < da.numBlocksTotal());
            ASSERT(0 == da.numBlocksInUse());
        }
      } break;
      case 11: {
        // --------------------------------------------------------------------
        // RANGE, SORTED-UNIQUE, AND INITIALIZER-LIST CONSTRUCTORS
        //
        // Concerns:
        // 1. The range constructors insert the elements of the range,
        //    ignoring repeated keys, with the supplied (or default)
        //    comparator and allocator, exception neutrally.
        //
        // 2. The sorted-unique range constructors hold the elements of the
        //    range.
        //
        // 3. The sorted-container constructors adopt a vector having the
        //    set's allocator in constant time, and move-insert one having
        //    another allocator.
        //
        // 4. The initializer-list constructors and assignment operator
        //    produce the sorted, unique keys of the list.
        //
        // Plan:
        // 1. For each row of the default table, construct with each
        //    overload (inside the exception-test loop where an allocator is
        //    supplied), checking value, comparator, and allocator.
        //    (C-1..3)
        //
        // 2. Construct `int` sets from initializer lists, and assign one.
        //    (C-4)
        //
        // Testing:
        //   SortedVectorSet(ITER, ITER, const A&);
        //   SortedVectorSet(ITER, ITER, const C& = {}, const A& = {});
        //   SortedVectorSet(SortedUniqueTag, ITER, ITER, const A&);
        //   SortedVectorSet(SortedUniqueTag, ITER, ITER, const C&, A = {});
        //   SortedVectorSet(SortedUniqueTag, MovableRef<Container>, A = {});
        //   SortedVectorSet(SortedUniqueTag, MovableRef<Container>, C, A);
        //   SortedVectorSet(initializer_list<KEY>, const A&);
        //   SortedVectorSet(initializer_list<KEY>, const C& = {}, A = {});
        //   SortedVectorSet& operator=(initializer_list<KEY>);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "RANGE, SORTED-UNIQUE, AND INITIALIZER-LIST "
                             "CONSTRUCTORS" << endl
                          << "==========================================="
                             "============" << endl;

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase11,
                                                 TEST_TYPES_COPYABLE);

#if defined(BSLS_COMPILERFEATURES_SUPPORT_GENERALIZED_INITIALIZERS)
        if (verbose) cout << "\tInitializer lists" << endl;
        {
            bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
            bslma::TestAllocator         da("default", veryVeryVeryVerbose);
            bslma::DefaultAllocatorGuard dag(&da);

            typedef bdlc::SortedVectorSet<int, bsl::greater<int> > GSet;

            const GSet A({ 3, 1, 2, 3 }, &oa);
            ASSERT(3 == A.size());
            ASSERT(3 == A.begin()[0]);
            ASSERT(1 == A.begin()[2]);
            ASSERT(&oa == A.get_allocator().mechanism());

            const GSet B({ 4, 4 }, bsl::greater<int>(), &oa);
            ASSERT(1 == B.size());

            const GSet C({ 1, 2 });
            ASSERT(&da == C.get_allocator().mechanism());

            GSet  mD(&oa);
            GSet *mR = &(mD = { 9, 7, 9, 8 });
            ASSERT(mR == &mD);
            ASSERT(3 == mD.size());
            ASSERT(9 == mD.begin()[0]);
            ASSERT(&oa == mD.get_allocator().mechanism());
        }
#endif
      } break;
      case 10: {
        // --------------------------------------------------------------------
        // MOVE CONSTRUCTORS AND MOVE ASSIGNMENT
        //
        // Concerns:
        // 1. The move constructor transfers the storage, comparator, and
        //    allocator without allocating.
        //
        // 2. The extended move constructor and move assignment transfer the
        //    storage if the allocators are equal, and otherwise move-insert
        //    the elements into memory from the target's allocator,
        //    exception neutrally (move assignment: strong guarantee).
        //
        // 3. Self move assignment (aliasing) changes nothing.
        //
        // Plan:
        // 1. For each row (and pair of rows) of the default table, move
        //    construct and move assign with equal and unequal allocators.
        //    (C-1..3)
        //
        // Testing:
        //   SortedVectorSet(MovableRef<SortedVectorSet>);
        //   SortedVectorSet(MovableRef<SortedVectorSet>, const A&);
        //   SortedVectorSet& operator=(MovableRef<SortedVectorSet>);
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
        // 1. The target gets the value and comparator of the source and
        //    keeps its allocator; the source is unchanged.
        //
        // 2. Assignment returns a reference to the target, and provides the
        //    strong guarantee.
        //
        // 3. Self-assignment (aliasing) changes nothing.
        //
        // Plan:
        // 1. For each pair of rows of the default table, assign inside the
        //    exception-test loop; assign each set to itself.  (C-1..3)
        //
        // Testing:
        //   SortedVectorSet& operator=(const SortedVectorSet&);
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
        // 1. Member and free `swap` exchange values and comparators of sets
        //    having equal allocators without allocating.
        //
        // 2. Free `swap` of sets having unequal allocators exchanges values
        //    and comparators, each set keeping its allocator.
        //
        // 3. Swapping a set with itself (aliasing) changes nothing.
        //
        // Plan:
        // 1. For each pair of rows of the default table, swap with equal
        //    and unequal allocators; swap each set with itself.  (C-1..3)
        //
        // Testing:
        //   void swap(SortedVectorSet&);
        //   void swap(SortedVectorSet&, SortedVectorSet&);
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
        // 1. The copy has the value and comparator of the original and uses
        //    the supplied allocator, or the default allocator if none is
        //    supplied.
        //
        // 2. The original is unchanged, and the constructor is exception
        //    neutral.
        //
        // Plan:
        // 1. For each row of the default table, copy with and without an
        //    allocator (inside the exception-test loop).  (C-1, 2)
        //
        // Testing:
        //   SortedVectorSet(const SortedVectorSet&, const A& = {});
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
        // 1. Two sets are equal if and only if they have the same elements;
        //    the comparator and allocator are not salient.
        //
        // 2. `==` and `!=` are reflexive, symmetric, and complementary, and
        //    allocate nothing.
        //
        // Plan:
        // 1. Compare sets built from every pair of rows of the default
        //    table.  (C-1, 2)
        //
        // Testing:
        //   bool operator==(const SortedVectorSet&, const SortedVectorSet&);
        //   bool operator!=(const SortedVectorSet&, const SortedVectorSet&);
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
        // PRINT AND OUTPUT OPERATOR
        //
        // Concerns:
        // 1. `print` writes the elements in order, honoring `level` and
        //    `spacesPerLevel`, and returns the stream.
        //
        // 2. `operator<<` writes the single-line format and returns the
        //    stream.
        //
        // 3. Nothing is written to a bad stream.
        //
        // Plan:
        // 1. Print `int` sets from a table of levels, spacings, and
        //    expected outputs.  (C-1, 2)
        //
        // 2. Print to a stream in a bad state.  (C-3)
        //
        // Testing:
        //   ostream& print(ostream&, int level = 0, int sPL = 4) const;
        //   ostream& operator<<(ostream&, const SortedVectorSet&);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "PRINT AND OUTPUT OPERATOR" << endl
                          << "=========================" << endl;

        bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator         da("default", veryVeryVeryVerbose);
        bslma::DefaultAllocatorGuard dag(&da);

        typedef bdlc::SortedVectorSet<int> IntSet;

        static const struct {
            int         d_line;   // source line number
            const char *d_spec;   // elements, as digits
            int         d_level;  // indentation level
            int         d_spl;    // spaces per level
            const char *d_exp;    // expected output (`#` for operator<<)
        } DATA[] = {
            //LINE  SPEC  LEVEL  SPL  EXPECTED
            //----  ----  -----  ---  ---------------------------------
            { L_,   "",      0,   4,  "[\n]\n"                          },
            { L_,   "21",    0,   4,  "[\n    1\n    2\n]\n"            },
            { L_,   "21",    1,   2,  "  [\n    1\n    2\n  ]\n"        },
            { L_,   "21",   -1,   4,  "[\n        1\n        2\n    ]\n"},
            { L_,   "21",    0,  -1,  "[ 1 2 ]"                         },
            { L_,   "21",    2,  -2,  "    [ 1 2 ]"                     },
            { L_,   "",      0,  -1,  "[ ]"                             },
            { L_,   "312",   9,   9,  "#"                               },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int         LINE  = DATA[ti].d_line;
            const char *const SPEC  = DATA[ti].d_spec;
            const int         LEVEL = DATA[ti].d_level;
            const int         SPL   = DATA[ti].d_spl;
            const char *const EXP   = DATA[ti].d_exp;

            IntSet mX(&oa);  const IntSet& X = mX;
            for (const char *p = SPEC; *p; ++p) {
                mX.insert(*p - '0');
            }

            bsl::ostringstream os(&oa);
            if ('#' == EXP[0]) {
                ASSERTV(LINE, &os == &(os << X));
                ASSERTV(LINE, os.str(), "[ 1 2 3 ]" == os.str());
            }
            else {
                ASSERTV(LINE, &os == &X.print(os, LEVEL, SPL));
                ASSERTV(LINE, os.str(), EXP == os.str());
            }
        }

        {
            IntSet mX(&oa);
            mX.insert(1);

            bsl::ostringstream os(&oa);
            os.setstate(bsl::ios_base::badbit);
            mX.print(os);
            os << mX;
            ASSERT(os.str().empty());
        }
        ASSERT(0 == da.numBlocksInUse());
      } break;
      case 4: {
        // --------------------------------------------------------------------
        // BASIC ACCESSORS
        //
        // Concerns:
        // 1. The (reverse) iterators delimit the sorted elements, and the
        //    `c` variants agree with the plain ones.
        //
        // 2. `size`, `empty`, `capacity`, `max_size`, `key_comp`,
        //    `value_comp`, `get_allocator`, and `sequence` return the
        //    expected values, and allocate nothing.
        //
        // 3. `SortedVectorSet_EntryUtil::key` returns its argument.
        //
        // Plan:
        // 1. For each row of the default table, check every accessor against
        //    the expected sequence.  (C-1..3)
        //
        // Testing:
        //   const_iterator begin() const;
        //   const_iterator cbegin() const;
        //   const_iterator end() const;
        //   const_iterator cend() const;
        //   const_reverse_iterator rbegin() const;
        //   const_reverse_iterator crbegin() const;
        //   const_reverse_iterator rend() const;
        //   const_reverse_iterator crend() const;
        //   size_type capacity() const;
        //   const container_type& sequence() const;
        //   bool empty() const;
        //   allocator_type get_allocator() const;
        //   key_compare key_comp() const;
        //   size_type max_size() const;
        //   size_type size() const;
        //   value_compare value_comp() const;
        //   static const KEY& key(const KEY& entry);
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
        // 1. Valid specs produce the expected values; `ggg` returns the
        //    index of the first invalid character; `gg` returns its
        //    argument.
        //
        // Plan:
        // 1. Apply `ggg` and `gg` to each row of the default table, and
        //    `ggg` to a table of invalid specs.  (C-1)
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
        // DEFAULT CONSTRUCTORS, PRIMARY MANIPULATORS, AND DESTRUCTOR
        //
        // Concerns:
        // 1. Each default constructor creates an empty set holding the
        //    supplied (or a default-constructed) comparator and the supplied
        //    (or the default) allocator, and allocates nothing.
        //
        // 2. `insert(MovableRef)` inserts absent keys at their sorted
        //    positions and finds present keys, allocating only from the
        //    set's allocator.
        //
        // 3. `clear` removes every element and keeps the capacity; the
        //    destructor releases all memory.
        //
        // 4. If `insert` throws, the set is unchanged, or (only for element
        //    types whose moves may throw) empty.
        //
        // Plan:
        // 1. For each row of the default table and each of four
        //    constructor configurations, insert the spec one element at a
        //    time and check the value; `clear`, refill, and destroy.
        //    (C-1..3)
        //
        // 2. Insert each element of each prefix inside the exception-test
        //    loop.  (C-4)
        //
        // Testing:
        //   SortedVectorSet();
        //   SortedVectorSet(const allocator_type&);
        //   SortedVectorSet(const COMPARATOR&, const allocator_type& = {});
        //   pair<iterator, bool> insert(MovableRef<value_type>);
        //   void clear();
        //   ~SortedVectorSet();
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "DEFAULT CONSTRUCTORS, PRIMARY MANIPULATORS, "
                             "AND DESTRUCTOR" << endl
                          << "============================================"
                             "==============" << endl;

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
        // 1. Insert, look up, copy, compare, and erase `int` elements.
        //    (C-1)
        //
        // Testing:
        //   BREATHING TEST
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "BREATHING TEST" << endl
                          << "==============" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        typedef bdlc::SortedVectorSet<int> IntSet;

        IntSet mX(&oa);  const IntSet& X = mX;
        ASSERT(X.empty());
        ASSERT(mX.insert(3).second);
        ASSERT(mX.insert(1).second);
        ASSERT(!mX.insert(3).second);
        ASSERT(2 == X.size());
        ASSERT(1 == *X.begin());
        ASSERT(3 == *X.rbegin());
        ASSERT(X.contains(1));
        ASSERT(!X.contains(2));

        IntSet mY(X, &oa);  const IntSet& Y = mY;
        ASSERT(X == Y);
        ASSERT(1 == mY.erase(1));
        ASSERT(X != Y);

        mY = X;
        ASSERT(X == Y);
        mX.clear();
        ASSERT(X.empty());
        ASSERT(2 == oa.numBlocksInUse());  // capacity of `X` and `Y`
      } break;
      case -1: {
        // --------------------------------------------------------------------
        // PERFORMANCE TEST
        //   Compare `bdlc::SortedVectorSet` with `bsl::set`.
        //
        // Concerns:
        // 1. Report, for `int` and `bsl::string` keys and several sizes, the
        //    time to build from unsorted and from sorted input, to look up
        //    present and absent keys, to iterate, and to build by single
        //    insertions, and the memory per element.
        //
        // 2. Both containers produce the same results.
        //
        // Plan:
        // 1. For each key type and size (up to the optionally specified
        //    second argument, 1,000,000 by default), time each operation on
        //    both containers and print one line per operation (in the order
        //    sorted-vector set, `bsl::set`).  (C-1)
        //
        // 2. Compare checksums of the results.  (C-2)
        //
        // Testing:
        //   PERFORMANCE TEST
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "PERFORMANCE TEST" << endl
                          << "================" << endl;

        bslma::NewDeleteAllocator    nda;
        bslma::DefaultAllocatorGuard dag(&nda);

        const int MAX = argc > 2 ? atoi(argv[2]) : 1000000;

        printf("key         n  operation        svset     bsl::set\n");
        for (int n = 100; n <= MAX; n *= 100) {
            benchmark<int>("int", n);
            benchmark<bsl::string>("string", n);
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
