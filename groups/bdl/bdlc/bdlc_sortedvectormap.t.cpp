// bdlc_sortedvectormap.t.cpp                                         -*-C++-*-
#include <bdlc_sortedvectormap.h>

#include <bdlc_sorteduniquetag.h>

#include <bslalg_hasstliterators.h>

#include <bslim_testutil.h>

#include <bslma_allocator.h>
#include <bslma_constructionutil.h>
#include <bslma_default.h>
#include <bslma_defaultallocatorguard.h>
#include <bslma_destructionutil.h>
#include <bslma_destructorguard.h>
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
#include <bsltf_inputiterator.h>
#include <bsltf_movablealloctesttype.h>
#include <bsltf_moveonlyalloctesttype.h>
#include <bsltf_nondefaultconstructibletesttype.h>
#include <bsltf_templatetestfacility.h>
#include <bsltf_wellbehavedmoveonlyalloctesttype.h>

#include <bsl_algorithm.h>
#include <bsl_cstdio.h>
#include <bsl_cstdlib.h>
#include <bsl_cstring.h>
#include <bsl_functional.h>
#include <bsl_iostream.h>
#include <bsl_iterator.h>
#include <bsl_map.h>
#include <bsl_sstream.h>
#include <bsl_stdexcept.h>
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
// The component under test is `bdlc::SortedVectorMap`, a value-semantic,
// allocator-aware ordered map held in a sorted `bsl::vector` of
// `bsl::pair<KEY, VALUE>` elements.  It is a wrapper over
// `bdlc::SortedVectorImp`, which has its own thorough test driver (including
// exception-safety, aliasing, and differential tests), so the concerns here
// are that each method forwards correctly, that every constructor installs
// the right comparator and allocator, that all memory comes from the object
// allocator, and that the map-specific features (`operator[]`, `at`,
// `insert_or_assign`, `try_emplace`, the two-argument `emplace`, non-`const`
// lookup, transparent lookup gated by `bslmf::IsTransparentPredicate`,
// `print`, initializer lists) work.  The map is instantiated with the `bsltf`
// element types as both key and mapped type, including allocating,
// move-only, bitwise-movable, and non-default-constructible types; a final
// differential test compares a `bdlc::SortedVectorMap<int, bsl::string>`
// with a `bsl::map` over long random sequences of operations.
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
// [ 2] SortedVectorMap();
// [ 2] SortedVectorMap(const allocator_type&);
// [ 2] SortedVectorMap(const COMPARATOR&, const allocator_type& = {});
// [11] SortedVectorMap(ITER, ITER, const A&);
// [11] SortedVectorMap(ITER, ITER, const C& = {}, const A& = {});
// [11] SortedVectorMap(SortedUniqueTag, ITER, ITER, const A&);
// [11] SortedVectorMap(SortedUniqueTag, ITER, ITER, const C&, A = {});
// [11] SortedVectorMap(SortedUniqueTag, MovableRef<Container>, A = {});
// [11] SortedVectorMap(SortedUniqueTag, MovableRef<Container>, C, A);
// [11] SortedVectorMap(initializer_list<value_type>, const A&);
// [11] SortedVectorMap(initializer_list<value_type>, C = {}, A = {});
// [ 7] SortedVectorMap(const SortedVectorMap&, const A& = {});
// [10] SortedVectorMap(MovableRef<SortedVectorMap>);
// [10] SortedVectorMap(MovableRef<SortedVectorMap>, const A&);
// [ 2] ~SortedVectorMap();
//
// MANIPULATORS
// [ 9] SortedVectorMap& operator=(const SortedVectorMap&);
// [10] SortedVectorMap& operator=(MovableRef<SortedVectorMap>);
// [11] SortedVectorMap& operator=(initializer_list<value_type>);
// [16] VALUE& operator[](const key_type&);
// [16] VALUE& operator[](MovableRef<key_type>);
// [16] VALUE& at(const key_type&);
// [ 4] iterator begin();
// [ 4] iterator end();
// [ 4] reverse_iterator rbegin();
// [ 4] reverse_iterator rend();
// [ 2] void clear();
// [13] pair<iterator, bool> emplace(ARGS&&...);
// [13] iterator emplace_hint(const_iterator, ARGS&&...);
// [12] pair<iterator, iterator> equal_range(const key_type&);
// [12] pair<iterator, iterator> equal_range(const LOOKUP_KEY&);
// [14] iterator erase(const_iterator);
// [14] iterator erase(iterator);
// [14] size_type erase(const key_type&);
// [14] iterator erase(const_iterator, const_iterator);
// [15] container_type extract();
// [12] iterator find(const key_type&);
// [12] iterator find(const LOOKUP_KEY&);
// [13] pair<iterator, bool> insert(const value_type&);
// [ 2] pair<iterator, bool> insert(MovableRef<value_type>);
// [13] iterator insert(const_iterator, const value_type&);
// [13] iterator insert(const_iterator, MovableRef<value_type>);
// [13] void insert(INPUT_ITERATOR, INPUT_ITERATOR);
// [13] void insert(SortedUniqueTag, INPUT_ITERATOR, INPUT_ITERATOR);
// [11] void insert(initializer_list<value_type>);
// [16] pair<iterator, bool> insert_or_assign(const key_type&, OTHER&&);
// [16] pair<iterator, bool> insert_or_assign(MovableRef<key_type>, O&&);
// [12] iterator lower_bound(const key_type&);
// [12] iterator lower_bound(const LOOKUP_KEY&);
// [15] void replace(MovableRef<container_type>);
// [15] void reserve(size_type);
// [15] void shrink_to_fit();
// [ 8] void swap(SortedVectorMap&);
// [16] pair<iterator, bool> try_emplace(const key_type&, ARGS&&...);
// [16] pair<iterator, bool> try_emplace(MovableRef<key_type>, ARGS&&...);
// [12] iterator upper_bound(const key_type&);
// [12] iterator upper_bound(const LOOKUP_KEY&);
//
// ACCESSORS
// [16] const VALUE& at(const key_type&) const;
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
// [ 4] const container_type& sequence() const;
// [ 4] size_type size() const;
// [12] const_iterator upper_bound(const key_type&) const;
// [12] const_iterator upper_bound(const LOOKUP_KEY&) const;
// [ 4] value_compare value_comp() const;
//
// FREE OPERATORS
// [ 6] bool operator==(const SortedVectorMap&, const SortedVectorMap&);
// [ 6] bool operator!=(const SortedVectorMap&, const SortedVectorMap&);
// [ 5] ostream& operator<<(ostream&, const SortedVectorMap&);
//
// FREE FUNCTIONS
// [ 8] void swap(SortedVectorMap&, SortedVectorMap&);
//
// SortedVectorMap::value_compare
// [ 4] value_compare(const COMPARATOR&);
// [ 4] bool operator()(const value_type&, const value_type&) const;
//
// SortedVectorMap_EntryUtil
// [ 4] static const KEY& key(const bsl::pair<KEY, VALUE>& entry);
// ----------------------------------------------------------------------------
// [ 1] BREATHING TEST
// [ 3] int ggg(Obj *object, const char *spec, bool verbose = true);
// [ 3] Obj& gg(Obj *object, const char *spec);
// [13] CONCERN: inserting an element of the map itself (aliasing)
// [15] CONCERN: iterators are invalidated only as documented
// [16] CONCERN: `try_emplace` keeps its arguments if the key exists
// [17] CONCERN: every operation agrees with `bsl::map`
// [18] CONCERN: the type has the expected traits
// [18] CONCERN: precondition violations are detected
// [19] USAGE EXAMPLE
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

#if defined(BSLMF_MOVABLEREF_USES_RVALUE_REFERENCES)
/// Element types that are move-insertable, including move-only types (a
/// C++03 `bsl::pair` cannot be moved, so only copyable types are used
/// there).
#define TEST_TYPES_MOVABLE                                                    \
        TEST_TYPES_COPYABLE,                                                  \
        bsltf::MoveOnlyAllocTestType,                                         \
        bsltf::WellBehavedMoveOnlyAllocTestType
#else
#define TEST_TYPES_MOVABLE TEST_TYPES_COPYABLE
#endif

/// This `struct` describes a row of the default test table: inserting the
/// entries identified by the characters of `d_spec`, in order, yields the
/// entries identified by the characters of `d_results` (see `ggg`).
struct DefaultDataRow {
    int         d_line;     // source line number
    const char *d_spec;     // `gg` specification (may repeat a key)
    const char *d_results;  // expected entry identifiers, in order
};

static const DefaultDataRow DEFAULT_DATA[] = {
    //LINE  SPEC                          RESULTS
    //----  ----------------------------  ---------------------------
    { L_,   "",                           ""                          },
    { L_,   "A",                          "A"                         },
    { L_,   "a",                          "a"                         },
    { L_,   "AA",                         "A"                         },
    { L_,   "Aa",                         "A"                         },
    { L_,   "aA",                         "a"                         },
    { L_,   "B",                          "B"                         },
    { L_,   "AB",                         "AB"                        },
    { L_,   "bA",                         "Ab"                        },
    { L_,   "ABC",                        "ABC"                       },
    { L_,   "CbA",                        "AbC"                       },
    { L_,   "ACB",                        "ABC"                       },
    { L_,   "BCA",                        "ABC"                       },
    { L_,   "ABCD",                       "ABCD"                      },
    { L_,   "DbCa",                       "abCD"                      },
    { L_,   "ABCDE",                      "ABCDE"                     },
    { L_,   "EDCBAe",                     "ABCDE"                     },
    { L_,   "ABCDEFGH",                   "ABCDEFGH"                  },
    { L_,   "HGFEDCBA",                   "ABCDEFGH"                  },
    { L_,   "AEBFCGDHaebfcgdh",           "ABCDEFGH"                  },
    { L_,   "aebfcgdhAEBFCGDH",           "abcdefgh"                  },
    { L_,   "ABCDEFGHIJKLMNOPQ",          "ABCDEFGHIJKLMNOPQ"         },
    { L_,   "QPONMLKJIHGFEDCBA",          "ABCDEFGHIJKLMNOPQ"         },
    { L_,   "MZANBYCODXEPFWGQ",           "ABCDEFGMNOPQWXYZ"          },
    { L_,   "mZaNbYcOdXePfWgQ",           "abcdefgmNOPQWXYZ"          },
};
const int                   NUM_DEFAULT_DATA = sizeof DEFAULT_DATA /
                                                      sizeof *DEFAULT_DATA;

// ============================================================================
//                  GLOBAL CLASSES/STRUCTS FOR TESTING
// ----------------------------------------------------------------------------

                            // ====================
                            // class TestComparator
                            // ====================

/// This class orders `bsltf` test values by their identifiers and has an
/// identity so that tests can tell which comparator a container holds.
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

/// Return the key identifier of the entry identified by the specified `c`:
/// the upper-case letter corresponding to `c` if `c` is a lower-case
/// letter, and `c` otherwise.
char keyOf(char c)
{
    return 'a' <= c && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
}

/// Return the index in the specified `entries` of the entry whose key
/// identifier is the specified `key`, or -1 if there is no such entry.
int findKey(const char *entries, char key)
{
    for (int i = 0; entries[i]; ++i) {
        if (keyOf(entries[i]) == key) {
            return i;                                                 // RETURN
        }
    }
    return -1;
}

/// Return the number of entries in the specified `entries` whose key
/// identifier is less than the specified `key`.
int countLess(const char *entries, char key)
{
    int result = 0;
    for (; *entries; ++entries) {
        if (keyOf(*entries) < key) {
            ++result;
        }
    }
    return result;
}

/// This `struct` orders entry identifiers by their key identifiers.
struct KeyOrder {

    /// Return `true` if the key of the specified `lhs` is less than that of
    /// the specified `rhs`, and `false` otherwise.
    bool operator()(char lhs, char rhs) const
    {
        return keyOf(lhs) < keyOf(rhs);
    }
};

/// Return the entry identifiers, in key order, of a map into which the
/// entries identified by the characters of the specified `spec` are
/// inserted in order (the first entry having a given key is kept), using
/// the scratch allocator.
bsl::string mapResult(const char *spec)
{
    bsl::string result(g_scratch_p);
    for (; *spec; ++spec) {
        if (0 > findKey(result.c_str(), keyOf(*spec))) {
            result.push_back(*spec);
        }
    }
    bsl::sort(result.begin(), result.end(), KeyOrder());
    return result;
}

/// Return the entry identifiers, in key order, of a map into which the
/// entries identified by the characters of the specified `spec` and then of
/// the specified `more` are inserted in order.
bsl::string mapResult(const char *spec, const char *more)
{
    bsl::string all(spec, g_scratch_p);
    all.append(more);
    return mapResult(all.c_str());
}

/// Return the entry identifiers, in key order, of a map into which the
/// entries identified by the characters of the specified `spec` and then
/// the specified `extra` are inserted in order.
bsl::string mapResult(const char *spec, char extra)
{
    bsl::string all(spec, g_scratch_p);
    all.push_back(extra);
    return mapResult(all.c_str());
}

/// Return the entry identifiers, in key order, of the map identified by
/// the specified `entries` after the entry identified by the specified
/// `entry` is inserted or, if its key is present, assigned.
bsl::string mapAssign(const char *entries, char entry)
{
    bsl::string result(entries, g_scratch_p);
    const int   index = findKey(entries, keyOf(entry));
    if (0 <= index) {
        result[index] = entry;
        return result;                                                // RETURN
    }
    return mapResult(entries, entry);
}

/// Return the entry identifiers of the first specified `length` characters
/// of the specified `spec` (see `mapResult`).
bsl::string mapResultPrefix(const char *spec, int length)
{
    bsl::string prefix(spec, length, g_scratch_p);
    return mapResult(prefix.c_str());
}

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

/// Return `true` if the elements of the specified `object`, in order, have
/// the key and mapped-value identifiers given by the characters of the
/// specified `expected` string (see `ggg`), the key and mapped value of
/// every element use the specified `allocator`, and `size` and `empty`
/// agree; and `false` otherwise.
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
        const typename OBJ::value_type& entry = object.begin()[i];

        if (TTF::getIdentifier(entry.first)  != keyOf(expected[i])
         || TTF::getIdentifier(entry.second) != expected[i]) {
            return false;                                             // RETURN
        }
        if (!usesAllocator(entry.first, allocator)
         || !usesAllocator(entry.second, allocator)) {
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

                              // ===============
                              // class TestEntry
                              // ===============

/// This class holds a map entry, a `bsl::pair` of two `bsltf` test values
/// of the (template parameter) `TYPE`, identified by a character (see
/// `ggg`) and created with the scratch allocator.
template <class TYPE>
class TestEntry {

    // PRIVATE TYPES
    typedef bsl::pair<TYPE, TYPE> Entry;

    // DATA
    bsls::ObjectBuffer<Entry> d_buffer;  // the held entry

    // NOT IMPLEMENTED
    TestEntry(const TestEntry&);
    TestEntry& operator=(const TestEntry&);

  public:
    // CREATORS

    /// Create an object holding the entry identified by the specified `c`.
    explicit TestEntry(char c)
    {
        TestValue<TYPE> key(keyOf(c));
        TestValue<TYPE> value(c);
        bslma::ConstructionUtil::construct(d_buffer.address(),
                                           g_scratch_p,
                                           MoveUtil::move(key.object()),
                                           MoveUtil::move(value.object()));
    }

    /// Destroy this object.
    ~TestEntry()
    {
        bslma::DestructionUtil::destroy(d_buffer.address());
    }

    // MANIPULATORS

    /// Return a reference providing modifiable access to the held entry.
    Entry& object()
    {
        return d_buffer.object();
    }
};

                              // ================
                              // class EntryArray
                              // ================

/// This class holds the entries identified by the characters of a spec,
/// created with the scratch allocator, and provides single-pass input
/// iterators over them.
template <class TYPE>
class EntryArray {

    // PRIVATE TYPES
    typedef bsl::pair<TYPE, TYPE> Entry;

    // DATA
    bsl::vector<Entry> d_entries;  // the held entries

  public:
    // PUBLIC TYPES
    typedef bsltf::InputIterator<const Entry> iterator;

    // CREATORS

    /// Create an object holding the entries identified by the characters
    /// of the specified `spec`, in order.
    explicit EntryArray(const char *spec)
    : d_entries(g_scratch_p)
    {
        d_entries.reserve(bsl::strlen(spec));
        for (; *spec; ++spec) {
            TestEntry<TYPE> entry(*spec);
            d_entries.push_back(MoveUtil::move(entry.object()));
        }
    }

    // ACCESSORS

    /// Return an input iterator to the first held entry.
    iterator begin() const
    {
        return iterator(d_entries.data());
    }

    /// Return an input iterator one past the last held entry.
    iterator end() const
    {
        return iterator(d_entries.data() + d_entries.size());
    }
};

                            // ====================
                            // class ExceptionGuard
                            // ====================

/// This class verifies, on destruction, that the object it guards has the
/// value given by a spec string unless `release` was called; if the guard
/// permits it, the object may instead be empty (the basic guarantee of the
/// container, which clears itself if an element shift throws).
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
// The generator language is a sequence of letters, each identifying an
// entry.  An upper-case letter `A`..`Z` identifies the entry whose key and
// mapped value both have the letter's character code as their `bsltf`
// identifier; a lower-case letter `a`..`z` identifies the entry whose key
// has the identifier of the corresponding upper-case letter and whose mapped
// value has the identifier of the lower-case letter.  Each letter inserts its
// entry using the primary manipulator `insert(MovableRef<value_type>)`.
// Inserting an entry whose key is present is a no-op (the first entry
// having a given key is kept).
//
// Spec           Map, in key order (key:value)
// -------------  ----------------------------------------------------------
// ""             empty
// "A"            A:A
// "CbA"          A:A B:b C:C
// "aA"           A:a
// ----------------------------------------------------------------------------

/// Configure the specified `object` according to the specified `spec`,
/// using only the primary manipulator `insert(MovableRef<value_type>)`.
/// Optionally specify a `false` `verboseFlag` to suppress diagnostics on an
/// invalid spec.  Return the index of the first invalid character, and a
/// negative value otherwise.
template <class OBJ>
int ggg(OBJ *object, const char *spec, bool verboseFlag = true)
{
    typedef typename OBJ::key_type Key;

    for (int i = 0; spec[i]; ++i) {
        const char c = spec[i];
        if ((c < 'A' || 'Z' < c) && (c < 'a' || 'z' < c)) {
            if (verboseFlag) {
                cout << "Error, bad character ('" << c << "') in spec \""
                     << spec << "\" at position " << i << '.' << endl;
            }
            return i;                                                 // RETURN
        }
        TestEntry<Key> entry(c);
        object->insert(MoveUtil::move(entry.object()));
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

/// Append to the specified `container` the entries identified by the
/// characters of the specified `spec`, in order.
template <class TYPE>
void fillVector(bsl::vector<bsl::pair<TYPE, TYPE> > *container,
                const char                          *spec)
{
    for (; *spec; ++spec) {
        TestEntry<TYPE> entry(*spec);
        container->push_back(MoveUtil::move(entry.object()));
    }
}

// ============================================================================
//                     TRANSPARENT COMPARATOR SUPPORT
// ----------------------------------------------------------------------------

                                 // ==========
                                 // class Name
                                 // ==========

/// This class refers to a C string; it is a lookup key for maps keyed by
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
/// number of (template parameter) `TYPE` types, used as both the key and
/// the mapped type.
template <class TYPE>
struct TestDriver {

    // TYPES
    typedef bdlc::SortedVectorMap<TYPE, TYPE, TestComparator> Obj;
    typedef typename Obj::value_type                          Entry;
    typedef typename Obj::container_type                      Container;
    typedef typename Obj::iterator                            Iter;
    typedef typename Obj::const_iterator                      CIter;
    typedef typename Obj::reverse_iterator                    RIter;
    typedef typename Obj::const_reverse_iterator              CRIter;
    typedef EntryArray<TYPE>                                  Values;
    typedef bdlc::SortedVectorMap_EntryUtil<TYPE, TYPE>       EntryUtil;

    // CONSTANTS

    /// `true` if shifting entries cannot throw, so that single insertions
    /// provide the strong guarantee.
    static const bool k_NOTHROW_SHIFT =
                           bslmf::IsBitwiseMoveable<Entry>::value
                        || bsl::is_nothrow_move_constructible<Entry>::value;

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

    /// Test the `insert` and `emplace` overloads taking `const` references
    /// or a range.
    static void testCase13Copy();

    /// Test the `insert` overloads taking a `MovableRef`, and `emplace`.
    static void testCase13Move();

    /// Test the `erase` methods.
    static void testCase14();

    /// Test `extract`, `replace`, `reserve`, and `shrink_to_fit`.
    static void testCase15();

    /// Test `at`, `insert_or_assign`, and `try_emplace` with a value.
    static void testCase16();

    /// Test `operator[]` and `try_emplace` without a value (which require
    /// a default-constructible mapped type).
    static void testCase16Default();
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
                const bsl::string BEFORE = mapResultPrefix(SPEC, i);
                const bsl::string AFTER  = mapResultPrefix(SPEC, i + 1);
                const bool        IS_NEW = BEFORE.size() != AFTER.size();
                const char        KEY    = keyOf(SPEC[i]);
                const char        VALUE  = AFTER[findKey(AFTER.c_str(), KEY)];

                TestEntry<TYPE>       entry(SPEC[i]);
                bsl::pair<Iter, bool> rc =
                                     mX.insert(MoveUtil::move(entry.object()));

                ASSERTV(NAME, LINE, cfg, i, IS_NEW == rc.second);
                ASSERTV(NAME, LINE, cfg, i,
                        KEY == TTF::getIdentifier(rc.first->first));
                ASSERTV(NAME, LINE, cfg, i,
                        VALUE == TTF::getIdentifier(rc.first->second));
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
            const bsl::string BEFORE = mapResultPrefix(SPEC, i);
            const bsl::string AFTER  = mapResultPrefix(SPEC, i + 1);
            const bsl::string PREFIX(SPEC, i, g_scratch_p);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                oa.setAllocationLimit(-1);
                Obj             mX(&oa);
                const Obj&      X = gg(&mX, PREFIX.c_str());
                TestEntry<TYPE> entry(SPEC[i]);
                oa.setAllocationLimit(bslmaExceptionCounter);

                ExceptionGuard<Obj> guard(&X,
                                          BEFORE.c_str(),
                                          !k_NOTHROW_SHIFT,
                                          &oa,
                                          LINE);
                mX.insert(MoveUtil::move(entry.object()));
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

        ASSERTV(NAME, LINE, mapResult(SPEC) == RESULTS);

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
        { L_,   "a",      -1    },
        { L_,   "z",      -1    },
        { L_,   "@",       0    },
        { L_,   "[",       0    },
        { L_,   "`",       0    },
        { L_,   "{",       0    },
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
        ASSERTV(NAME, LINE, &oa == X.get_allocator().mechanism());
        ASSERTV(NAME, LINE, 0 == LENGTH || &X.sequence()[0] == &*X.begin());

        ASSERTV(NAME, LINE, X.begin()  == X.cbegin());
        ASSERTV(NAME, LINE, X.end()    == X.cend());
        ASSERTV(NAME, LINE, X.rbegin() == X.crbegin());
        ASSERTV(NAME, LINE, X.rend()   == X.crend());
        ASSERTV(NAME, LINE, CIter(mX.begin()) == X.begin());
        ASSERTV(NAME, LINE, CIter(mX.end())   == X.end());
        ASSERTV(NAME, LINE, CRIter(mX.rbegin()) == X.rbegin());
        ASSERTV(NAME, LINE, CRIter(mX.rend())   == X.rend());
        ASSERTV(NAME, LINE, LENGTH == static_cast<bsl::size_t>(
                                                         X.end() - X.begin()));
        ASSERTV(NAME, LINE, LENGTH == static_cast<bsl::size_t>(
                                                       X.rend() - X.rbegin()));

        bsl::size_t i = 0;
        for (Iter it = mX.begin(); it != mX.end(); ++it, ++i) {
            ASSERTV(NAME, LINE, i,
                    keyOf(RESULTS[i]) == TTF::getIdentifier(it->first));
            ASSERTV(NAME, LINE, i,
                    RESULTS[i] == TTF::getIdentifier(it->second));
            ASSERTV(NAME, LINE, i, &it->first == &EntryUtil::key(*it));
        }
        ASSERTV(NAME, LINE, LENGTH == i);

        for (CRIter it = X.crbegin(); it != X.crend(); ++it) {
            --i;
            ASSERTV(NAME, LINE, i,
                    keyOf(RESULTS[i]) == TTF::getIdentifier(it->first));
        }
        ASSERTV(NAME, LINE, 0 == i);

        for (RIter it = mX.rbegin(); it != mX.rend(); ++it) {
            ++i;
        }
        ASSERTV(NAME, LINE, LENGTH == i);

        // `value_comp` orders entries by key only, using the comparator.

        const typename Obj::value_compare VC = X.value_comp();
        for (bsl::size_t j = 0; j < LENGTH; ++j) {
            for (bsl::size_t k = 0; k < LENGTH; ++k) {
                ASSERTV(NAME, LINE, j, k,
                        (j < k) == VC(X.begin()[j], X.begin()[k]));
            }
        }

        ASSERTV(NAME, LINE, oam.isTotalSame());
    }

    // `value_compare` holds a copy of the supplied comparator and ignores
    // the mapped values.

    {
        typedef bdlc::SortedVectorMap<int, int, bsl::greater<int> > GMap;

        const GMap::value_compare VC((bsl::greater<int>()));

        ASSERT( VC(GMap::value_type(2, 0), GMap::value_type(1, 9)));
        ASSERT(!VC(GMap::value_type(1, 9), GMap::value_type(2, 0)));
        ASSERT(!VC(GMap::value_type(1, 0), GMap::value_type(1, 9)));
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

            // Maps having the same keys but different mapped values differ.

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
    }
    ASSERTV(NAME, 0 == oa.numBlocksInUse());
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
            const int         LINE2    = DEFAULT_DATA[tj].d_line;
            const char *const SPEC2    = DEFAULT_DATA[tj].d_spec;
            const char *const RESULTS2 = DEFAULT_DATA[tj].d_results;

            Obj        mZ(TestComparator(1), &sa);
            const Obj& Z = gg(&mZ, SPEC1);
            Obj        mX(TestComparator(2), &oa);
            const Obj& X = gg(&mX, SPEC2);

            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                ExceptionGuard<Obj> guard(&X, RESULTS2, false, &oa, LINE2);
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
            const int         LINE2    = DEFAULT_DATA[tj].d_line;
            const char *const SPEC2    = DEFAULT_DATA[tj].d_spec;
            const char *const RESULTS2 = DEFAULT_DATA[tj].d_results;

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

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    Obj mZ(TestComparator(1), &oa2);  gg(&mZ, SPEC);

                    ExceptionGuard<Obj> guard(&X,
                                              RESULTS2,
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
            Values    values(SPEC);
            const Obj X(values.begin(), values.end(), &oa);

            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
            ASSERTV(NAME, LINE, 0 == X.key_comp().id());
        } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

        BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
            Values    values(SPEC);
            const Obj X(values.begin(),
                        values.end(),
                        TestComparator(LINE),
                        &oa);

            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
            ASSERTV(NAME, LINE, LINE == X.key_comp().id());
        } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

        {
            Values    values(SPEC);
            const Obj X(values.begin(), values.end());

            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &da));
            ASSERTV(NAME, LINE, &da == X.get_allocator().mechanism());
        }

        // Sorted-unique range constructors.

        BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
            Values    values(RESULTS);
            const Obj X(bdlc::SortedUniqueTag(),
                        values.begin(),
                        values.end(),
                        &oa);

            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
        } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

        BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
            Values    values(RESULTS);
            const Obj X(bdlc::SortedUniqueTag(),
                        values.begin(),
                        values.end(),
                        TestComparator(LINE),
                        &oa);

            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
            ASSERTV(NAME, LINE, LINE == X.key_comp().id());
        } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END

        {
            Values    values(RESULTS);
            const Obj X(bdlc::SortedUniqueTag(), values.begin(), values.end());

            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &da));
        }
        ASSERTV(NAME, LINE, 0 == da.numBlocksInUse());

        // Sorted-container constructors: adopt with the same allocator
        // (no allocation, same storage), move-insert otherwise.

        {
            Container c(&oa);
            fillVector(&c, RESULTS);
            const Entry *DATA = c.data();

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

        Obj mX(&oa);  const Obj& X = gg(&mX, SPEC);

        bslma::TestAllocatorMonitor oam(&oa);

        for (char c = 'A' - 1; c <= 'Z' + 1; ++c) {
            const bool        HAS   = 0 <= findKey(RESULTS, c);
            const bsl::size_t lower = countLess(RESULTS, c);
            const bsl::size_t upper = HAS ? lower + 1 : lower;

            TestValue<TYPE> key(c);
            const TYPE&     K  = key.object();
            const CIter     B  = X.begin();
            const Iter      MB = mX.begin();

            ASSERTV(NAME, LINE, c, HAS == X.contains(K));
            ASSERTV(NAME, LINE, c, (HAS ? 1u : 0u) == X.count(K));
            ASSERTV(NAME, LINE, c, (HAS ? B + lower : X.end()) == X.find(K));
            ASSERTV(NAME, LINE, c, B + lower == X.lower_bound(K));
            ASSERTV(NAME, LINE, c, B + upper == X.upper_bound(K));

            ASSERTV(NAME, LINE, c,
                    (HAS ? MB + lower : mX.end()) == mX.find(K));
            ASSERTV(NAME, LINE, c, MB + lower == mX.lower_bound(K));
            ASSERTV(NAME, LINE, c, MB + upper == mX.upper_bound(K));

            const bsl::pair<CIter, CIter> R = X.equal_range(K);
            ASSERTV(NAME, LINE, c, B + lower == R.first);
            ASSERTV(NAME, LINE, c, B + upper == R.second);

            const bsl::pair<Iter, Iter> MR = mX.equal_range(K);
            ASSERTV(NAME, LINE, c, MB + lower == MR.first);
            ASSERTV(NAME, LINE, c, MB + upper == MR.second);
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
        bool        d_sorted;  // `d_range` is sorted and unique by key
    } RANGES[] = {
        //LINE  RANGE                         SORTED
        //----  ----------------------------  ------
        { L_,   "",                           true   },
        { L_,   "A",                          true   },
        { L_,   "a",                          true   },
        { L_,   "BA",                         false  },
        { L_,   "aCeG",                       true   },
        { L_,   "JHFDBjhfdb",                 false  },
        { L_,   "ABCDEFGHIJKLMNOPQRSTUVWXYZ", true   },
        { L_,   "abcdefghijklmnopqrstuvwxyz", true   },
        { L_,   "XAxBXC",                     false  },
    };
    const int NUM_RANGES = sizeof RANGES / sizeof *RANGES;

    for (int ti = 0; ti < NUM_DEFAULT_DATA; ++ti) {
        const int         LINE    = DEFAULT_DATA[ti].d_line;
        const char *const SPEC    = DEFAULT_DATA[ti].d_spec;
        const char *const RESULTS = DEFAULT_DATA[ti].d_results;
        const int         LENGTH  = static_cast<int>(bsl::strlen(RESULTS));

        // Single entries, copied.

        for (int k = 0; k < 26; k += 2) {
            const char        e     = static_cast<char>((k % 4 ? 'a' : 'A')
                                                                        + k);
            const char        KEY   = keyOf(e);
            const bool        HAS   = 0 <= findKey(RESULTS, KEY);
            const bsl::string AFTER = mapResult(RESULTS, e);
            const int         POS   = findKey(AFTER.c_str(), KEY);

            for (int hint = -1; hint <= LENGTH; ++hint) {
                for (int method = 0; method < 2; ++method) {
                    // 0: insert         1: emplace(key, value)

                    BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                        oa.setAllocationLimit(-1);
                        Obj             mX(&oa);
                        const Obj&      X = gg(&mX, SPEC);
                        TestEntry<TYPE> entry(e);
                        const Entry&    V = entry.object();
                        oa.setAllocationLimit(bslmaExceptionCounter);

                        ExceptionGuard<Obj> guard(&X,
                                                  RESULTS,
                                                  !k_NOTHROW_SHIFT,
                                                  &oa,
                                                  LINE);
                        Iter                result;
                        if (0 > hint) {
                            bsl::pair<Iter, bool> rc =
                                              method
                                              ? mX.emplace(V.first, V.second)
                                              : mX.insert(V);
                            ASSERTV(NAME, LINE, e, !HAS == rc.second);
                            result = rc.first;
                        }
                        else if (method) {
                            result = mX.emplace_hint(X.begin() + hint,
                                                     V.first,
                                                     V.second);
                        }
                        else {
                            result = mX.insert(X.begin() + hint, V);
                        }
                        guard.release();

                        ASSERTV(NAME, LINE, e, hint, method,
                                X.begin() + POS == result);
                        ASSERTV(NAME, LINE, e, hint, method,
                                verifySpec(X, AFTER.c_str(), &oa));
                        ASSERTV(NAME, LINE, e,
                                e == TTF::getIdentifier(V.second));
                    } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
                }
            }
        }

        // Ranges.

        for (int tj = 0; tj < NUM_RANGES; ++tj) {
            const int         LINE2  = RANGES[tj].d_line;
            const char *const RANGE  = RANGES[tj].d_range;
            const bool        SORTED = RANGES[tj].d_sorted;

            const bsl::string AFTER = mapResult(RESULTS, RANGE);

            for (int tagged = 0; tagged < 2; ++tagged) {
                if (tagged && !SORTED) {
                    continue;                                       // CONTINUE
                }
                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    oa.setAllocationLimit(-1);
                    Obj        mX(&oa);
                    const Obj& X = gg(&mX, SPEC);
                    Values     values(RANGE);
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

        // Aliasing: inserting (and emplacing) an element of the map itself
        // finds it and allocates nothing.

        Obj mX(&oa);  const Obj& X = gg(&mX, SPEC);

        bslma::TestAllocatorMonitor oam(&oa);

        for (int i = 0; i < LENGTH; ++i) {
            const Entry& E = X.begin()[i];

            ASSERTV(NAME, LINE, i, !mX.insert(E).second);
            ASSERTV(NAME, LINE, i, X.begin() + i == mX.insert(X.end(), E));
        }
        ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
        ASSERTV(NAME, LINE, oam.isTotalSame());

        // `emplace` creates the element before searching, so it may
        // allocate (temporarily) even if the key is present.

        for (int i = 0; i < LENGTH; ++i) {
            const Entry& E = X.begin()[i];

            ASSERTV(NAME, LINE, i, !mX.emplace(E).second);
            ASSERTV(NAME, LINE, i,
                    X.begin() + i == mX.emplace_hint(X.begin(), E));
            ASSERTV(NAME, LINE, i, !mX.emplace(E.first, E.second).second);
            ASSERTV(NAME, LINE, i,
                    X.begin() + i == mX.emplace_hint(X.end(),
                                                     E.first,
                                                     E.second));
        }
        ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
        ASSERTV(NAME, LINE, oam.isInUseSame());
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

        for (int k = 0; k < 26; k += 2) {
            const char        e     = static_cast<char>((k % 4 ? 'a' : 'A')
                                                                        + k);
            const char        KEY   = keyOf(e);
            const bool        HAS   = 0 <= findKey(RESULTS, KEY);
            const bsl::string AFTER = mapResult(RESULTS, e);
            const int         POS   = findKey(AFTER.c_str(), KEY);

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
                        TestEntry<TYPE> entry(e);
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
                                     mX.insert(MoveUtil::move(entry.object()));
                            result   = rc.first;
                            inserted = rc.second;
                          } break;
                          case 1: {
                            result = mX.insert(
                                             HINT,
                                             MoveUtil::move(entry.object()));
                          } break;
                          case 2: {
                            bsl::pair<Iter, bool> rc =
                                    mX.emplace(MoveUtil::move(entry.object()));
                            result   = rc.first;
                            inserted = rc.second;
                          } break;
                          default: {
                            result = mX.emplace_hint(
                                             HINT,
                                             MoveUtil::move(entry.object()));
                          } break;
                        }
                        guard.release();

                        ASSERTV(NAME, LINE, e, method, !HAS == inserted);
                        ASSERTV(NAME, LINE, e, hint, method,
                                X.begin() + POS == result);
                        ASSERTV(NAME, LINE, e, hint, method,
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

            for (int useIter = 0; useIter < 2; ++useIter) {
                Obj mX(&oa);  const Obj& X = gg(&mX, SPEC);

                const CIter B      = X.begin();
                const Iter  result = useIter
                                   ? mX.erase(mX.begin() + i)
                                   : mX.erase(X.begin() + i);
                ASSERTV(NAME, LINE, i, X.begin() + i == result);
                ASSERTV(NAME, LINE, i, B == X.begin());
                ASSERTV(NAME, LINE, i, verifySpec(X, after.c_str(), &oa));
            }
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
            const int index = findKey(RESULTS, c);

            bsl::string after(RESULTS, g_scratch_p);
            if (0 <= index) {
                after.erase(index, 1);
            }

            Obj             mX(&oa);
            const Obj&      X = gg(&mX, SPEC);
            TestValue<TYPE> key(c);

            ASSERTV(NAME, LINE, c,
                    (0 <= index ? 1u : 0u) == mX.erase(key.object()));
            ASSERTV(NAME, LINE, c, verifySpec(X, after.c_str(), &oa));

            // Aliasing: erase by a key that is a key of the map.

            if (!X.empty()) {
                const bsl::size_t SIZE = X.size();
                ASSERTV(NAME, LINE, c, 1u == mX.erase(X.begin()->first));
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

        const Entry *DATA = LENGTH ? &*X.begin() : 0;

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
            fillVector(&d, "XyZ");
            mX.replace(MoveUtil::move(d));
            ASSERTV(NAME, LINE, verifySpec(X, "XyZ", &oa));
        }

        // `reserve` prevents reallocation by later insertions.

        mX.reserve(40);
        ASSERTV(NAME, LINE, 40 <= X.capacity());
        const Entry *BEGIN = &*X.begin();
        gg(&mX, RESULTS);
        ASSERTV(NAME, LINE, BEGIN == &*X.begin());

        mX.shrink_to_fit();
        ASSERTV(NAME, LINE, X.size() == X.capacity());
    }
    ASSERTV(NAME, 0 == oa.numBlocksInUse());
    ASSERTV(NAME, 0 == oa2.numBlocksInUse());
    ASSERTV(NAME, 0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase16()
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

        // `at`

        {
            Obj mX(&oa);  const Obj& X = gg(&mX, SPEC);

            bslma::TestAllocatorMonitor oam(&oa);

            for (char c = 'A' - 1; c <= 'Z' + 1; ++c) {
                const int       index = findKey(RESULTS, c);
                TestValue<TYPE> key(c);
                const TYPE&     K = key.object();

                if (0 <= index) {
                    ASSERTV(NAME, LINE, c, &X.begin()[index].second ==
                                                                   &X.at(K));
                    ASSERTV(NAME, LINE, c, &X.begin()[index].second ==
                                                                  &mX.at(K));
                    ASSERTV(NAME, LINE, c, RESULTS[index] ==
                                                 TTF::getIdentifier(X.at(K)));
                    continue;                                       // CONTINUE
                }
#if defined(BDE_BUILD_TARGET_EXC)
                bool caught = false;
                try {
                    X.at(K);
                }
                catch (const bsl::out_of_range&) {
                    caught = true;
                }
                ASSERTV(NAME, LINE, c, caught);

                caught = false;
                try {
                    mX.at(K);
                }
                catch (const bsl::out_of_range&) {
                    caught = true;
                }
                ASSERTV(NAME, LINE, c, caught);
#endif
            }
            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
            ASSERTV(NAME, LINE, oam.isInUseSame());
        }

        for (int k = 0; k < 26; k += 1) {
            const char        e      = static_cast<char>((k % 2 ? 'a' : 'A')
                                                                         + k);
            const char        KEY    = keyOf(e);
            const bool        HAS    = 0 <= findKey(RESULTS, KEY);
            const bsl::string ASSIGN = mapAssign(RESULTS, e);
            const bsl::string FIRST  = mapResult(RESULTS, e);
            const int         POS    = findKey(ASSIGN.c_str(), KEY);

            for (int method = 0; method < 4; ++method) {
                // 0: insert_or_assign(const key&, const value&)
                // 1: insert_or_assign(MovableRef key, MovableRef value)
                // 2: try_emplace(const key&, const value&)
                // 3: try_emplace(MovableRef key, MovableRef value)

                const bool         ASSIGNS  = method < 2;
                const bsl::string& EXPECTED = ASSIGNS ? ASSIGN : FIRST;

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    oa.setAllocationLimit(-1);
                    Obj             mX(&oa);
                    const Obj&      X = gg(&mX, SPEC);
                    TestValue<TYPE> key(KEY);
                    TestValue<TYPE> value(e);
                    oa.setAllocationLimit(bslmaExceptionCounter);

                    ExceptionGuard<Obj> guard(&X,
                                              RESULTS,
                                              !k_NOTHROW_SHIFT,
                                              &oa,
                                              LINE);

                    bsl::pair<Iter, bool> rc;
                    switch (method) {
                      case 0: {
                        rc = mX.insert_or_assign(key.object(),
                                                 value.object());
                      } break;
                      case 1: {
                        rc = mX.insert_or_assign(
                                             MoveUtil::move(key.object()),
                                             MoveUtil::move(value.object()));
                      } break;
                      case 2: {
                        rc = mX.try_emplace(key.object(), value.object());
                      } break;
                      default: {
                        rc = mX.try_emplace(MoveUtil::move(key.object()),
                                            MoveUtil::move(value.object()));
                      } break;
                    }
                    guard.release();

                    ASSERTV(NAME, LINE, e, method, !HAS == rc.second);
                    ASSERTV(NAME, LINE, e, method,
                            X.begin() + POS == rc.first);
                    ASSERTV(NAME, LINE, e, method,
                            verifySpec(X, EXPECTED.c_str(), &oa));

                    // `try_emplace` does not consume its arguments if the
                    // key is present.

                    if (HAS && !ASSIGNS) {
                        ASSERTV(NAME, LINE, e, method,
                                KEY == TTF::getIdentifier(key.object()));
                        ASSERTV(NAME, LINE, e, method,
                                e == TTF::getIdentifier(value.object()));
                    }
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            }
        }

        // Aliasing: assign an element's own mapped value to it.

        {
            Obj mX(&oa);  const Obj& X = gg(&mX, SPEC);

            for (Iter it = mX.begin(); it != mX.end(); ++it) {
                ASSERTV(NAME, LINE,
                        !mX.insert_or_assign(it->first, it->second).second);
                ASSERTV(NAME, LINE, !mX.try_emplace(it->first,
                                                    it->second).second);
            }
            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
        }
    }
    ASSERTV(NAME, 0 == oa.numBlocksInUse());
    ASSERTV(NAME, 0 == da.numBlocksTotal());
}

template <class TYPE>
void TestDriver<TYPE>::testCase16Default()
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

        for (int k = 0; k < 26; k += 1) {
            const char        e      = static_cast<char>((k % 2 ? 'a' : 'A')
                                                                         + k);
            const char        KEY    = keyOf(e);
            const int         INDEX  = findKey(RESULTS, KEY);
            const bool        HAS    = 0 <= INDEX;
            const bsl::string ASSIGN = mapAssign(RESULTS, e);
            const int         POS    = findKey(ASSIGN.c_str(), KEY);

            for (int method = 0; method < 3; ++method) {
                // 0: operator[](const key&)  1: operator[](MovableRef key)
                // 2: try_emplace(const key&)

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    oa.setAllocationLimit(-1);
                    Obj             mX(&oa);
                    const Obj&      X = gg(&mX, SPEC);
                    TestValue<TYPE> key(KEY);
                    TestValue<TYPE> value(e);
                    oa.setAllocationLimit(bslmaExceptionCounter);

                    ExceptionGuard<Obj> guard(&X,
                                              RESULTS,
                                              !k_NOTHROW_SHIFT,
                                              &oa,
                                              LINE);

                    TYPE *result = 0;
                    switch (method) {
                      case 0: {
                        result = &mX[key.object()];
                      } break;
                      case 1: {
                        result = &mX[MoveUtil::move(key.object())];
                      } break;
                      default: {
                        bsl::pair<Iter, bool> rc =
                                                 mX.try_emplace(key.object());
                        ASSERTV(NAME, LINE, e, !HAS == rc.second);
                        result = &rc.first->second;
                      } break;
                    }
                    guard.release();

                    ASSERTV(NAME, LINE, e, method,
                            &X.begin()[POS].second == result);
                    if (HAS) {
                        ASSERTV(NAME, LINE, e, method,
                                verifySpec(X, RESULTS, &oa));
                    }
                    else {
                        // A default-constructed value was inserted.

                        ASSERTV(NAME, LINE, e, method,
                                bsl::strlen(RESULTS) + 1 == X.size());
                        ASSERTV(NAME, LINE, e, method,
                                usesAllocator(*result, &oa));
                    }

                    // Assign through the returned reference.

                    oa.setAllocationLimit(-1);
                    *result = value.object();
                    ASSERTV(NAME, LINE, e, method,
                            verifySpec(X, ASSIGN.c_str(), &oa));
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            }
        }

        // Aliasing: subscript by a key of the map itself.

        {
            Obj mX(&oa);  const Obj& X = gg(&mX, SPEC);

            bslma::TestAllocatorMonitor oam(&oa);

            for (CIter it = X.begin(); it != X.end(); ++it) {
                ASSERTV(NAME, LINE, &it->second == &mX[it->first]);
            }
            ASSERTV(NAME, LINE, verifySpec(X, RESULTS, &oa));
            ASSERTV(NAME, LINE, oam.isTotalSame());
        }
    }
    ASSERTV(NAME, 0 == oa.numBlocksInUse());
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

/// Return the average time, in nanoseconds per query, of looking up each of
/// the specified `queries` in the specified `map`, `rounds` times, adding
/// a result-dependent value to the specified `checksum`.
template <class MAP, class KEY>
double benchLookups(const MAP&              map,
                    const bsl::vector<KEY>& queries,
                    int                     rounds,
                    Uint64                 *checksum)
{
    bsls::Stopwatch timer;
    timer.start();
    for (int r = 0; r < rounds; ++r) {
        for (bsl::size_t i = 0; i < queries.size(); ++i) {
            typename MAP::const_iterator it = map.find(queries[i]);
            *checksum += map.end() == it ? 1 : it->second;
        }
    }
    timer.stop();
    return timer.accumulatedWallTime() * 1e9 /
                              (static_cast<double>(rounds) * queries.size());
}

/// Return the average time, in nanoseconds per element, of iterating over
/// the specified `map` `rounds` times, adding to the specified `checksum`.
template <class MAP>
double benchIterate(const MAP& map, int rounds, Uint64 *checksum)
{
    bsls::Stopwatch timer;
    timer.start();
    for (int r = 0; r < rounds; ++r) {
        for (typename MAP::const_iterator it = map.begin(); it != map.end();
                                                                        ++it) {
            *checksum += it->second;
        }
    }
    timer.stop();
    return timer.accumulatedWallTime() * 1e9 /
                                (static_cast<double>(rounds) * map.size());
}

/// Benchmark `bdlc::SortedVectorMap` against `bsl::map` for the (template
/// parameter) `KEY` type, named by the specified `keyName`, mapped to `int`
/// values, with the specified `n` random keys, and print one line per
/// operation.
template <class KEY>
void benchmark(const char *keyName, int n)
{
    typedef bdlc::SortedVectorMap<KEY, int> Flat;
    typedef bsl::map<KEY, int>              Tree;
    typedef bsl::pair<KEY, int>             Entry;

    Uint64             state = 12345;
    bsl::vector<Entry> entries;
    bsl::vector<KEY>   keys;
    bsl::vector<KEY>   misses;
    for (int i = 0; i < n; ++i) {
        keys.push_back(makeBenchKey<KEY>(nextRandom64(&state)));
        misses.push_back(makeBenchKey<KEY>(nextRandom64(&state)));
        entries.push_back(Entry(keys.back(), i));
    }

    // The sorted, unique entries: the first entry of each key, as kept by
    // both containers.

    const Flat         reference(entries.begin(), entries.end());
    bsl::vector<Entry> sorted(reference.begin(), reference.end());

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
        Flat m(entries.begin(), entries.end());
        sumFlat += m.size();
    }
    timer.stop();  flat = timer.accumulatedWallTime() * perBuild;
    timer.reset();  timer.start();
    for (int r = 0; r < rounds; ++r) {
        Tree m(entries.begin(), entries.end());
        sumTree += m.size();
    }
    timer.stop();  tree = timer.accumulatedWallTime() * perBuild;
    printf("%-6s %8d  build-unsorted   %9.1f %9.1f  ns/elem\n",
           keyName, n, flat, tree);

    // Build from sorted, unique input.

    timer.reset();  timer.start();
    for (int r = 0; r < rounds; ++r) {
        Flat m(bdlc::SortedUniqueTag(), sorted.begin(), sorted.end());
        sumFlat += m.size();
    }
    timer.stop();  flat = timer.accumulatedWallTime() * perBuild;
    timer.reset();  timer.start();
    for (int r = 0; r < rounds; ++r) {
        Tree m(sorted.begin(), sorted.end());
        sumTree += m.size();
    }
    timer.stop();  tree = timer.accumulatedWallTime() * perBuild;
    printf("%-6s %8d  build-sorted     %9.1f %9.1f  ns/elem\n",
           keyName, n, flat, tree);

    Flat flatMap(entries.begin(), entries.end());
    Tree treeMap(entries.begin(), entries.end());

    const int lookupRounds = n >= 1000000 ? 2 : 4000000 / n;

    flat = benchLookups(flatMap, keys, lookupRounds, &sumFlat);
    tree = benchLookups(treeMap, keys, lookupRounds, &sumTree);
    printf("%-6s %8d  lookup-hit       %9.1f %9.1f  ns/op\n",
           keyName, n, flat, tree);

    flat = benchLookups(flatMap, misses, lookupRounds, &sumFlat);
    tree = benchLookups(treeMap, misses, lookupRounds, &sumTree);
    printf("%-6s %8d  lookup-miss      %9.1f %9.1f  ns/op\n",
           keyName, n, flat, tree);

    flat = benchIterate(flatMap, lookupRounds * 4, &sumFlat);
    tree = benchIterate(treeMap, lookupRounds * 4, &sumTree);
    printf("%-6s %8d  iterate          %9.2f %9.2f  ns/elem\n",
           keyName, n, flat, tree);

    // Single (random-order) insertions with `operator[]`; quadratic for the
    // flat map, so only up to 100,000 elements.

    if (n <= 100000) {
        timer.reset();  timer.start();
        for (int r = 0; r < rounds; ++r) {
            Flat m;
            for (int i = 0; i < n; ++i) {
                m[keys[i]] += i;
            }
            sumFlat += m.size();
        }
        timer.stop();  flat = timer.accumulatedWallTime() * perBuild;
        timer.reset();  timer.start();
        for (int r = 0; r < rounds; ++r) {
            Tree m;
            for (int i = 0; i < n; ++i) {
                m[keys[i]] += i;
            }
            sumTree += m.size();
        }
        timer.stop();  tree = timer.accumulatedWallTime() * perBuild;
        printf("%-6s %8d  single-insert    %9.1f %9.1f  ns/elem\n",
               keyName, n, flat, tree);
    }

    // Memory: bytes allocated (by the container and its elements) per
    // element, after building from unsorted input and shrinking.

    {
        bslma::TestAllocator ta;
        bsl::vector<Entry>   copy(entries.begin(), entries.end(), &ta);
        const double         base = static_cast<double>(ta.numBytesInUse());
        {
            Flat m(copy.begin(), copy.end(), &ta);
            m.shrink_to_fit();
            flat = (static_cast<double>(ta.numBytesInUse()) - base) /
                                                                     m.size();
        }
        {
            Tree m(copy.begin(), copy.end(), &ta);
            tree = (static_cast<double>(ta.numBytesInUse()) - base) /
                                                                     m.size();
        }
        printf("%-6s %8d  bytes/elem       %9.1f %9.1f\n",
               keyName, n, flat, tree);
    }

    ASSERTV(keyName, n, sumFlat == sumTree);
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
      case 19: {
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

///Example 1: Building a Map from Sorted Data
/// - - - - - - - - - - - - - - - - - - - - -
// Suppose we have a vector of (symbol, price) pairs, already sorted by symbol
// (e.g., produced by merging other sorted sources), and we want to provide
// fast lookup of the price of a symbol without copying or re-sorting the
// data.
//
// First, we create the sorted data, using the same allocator that the map
// will use:
// ```
        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        typedef bdlc::SortedVectorMap<bsl::string, double> PriceMap;

        PriceMap::container_type data(&oa);
        data.push_back(PriceMap::value_type("AAPL", 189.5));
        data.push_back(PriceMap::value_type("IBM",  171.0));
        data.push_back(PriceMap::value_type("MSFT", 410.25));
// ```
// Then, we create the map by adopting the vector.  Because the data is known
// to be sorted and unique, we pass a `bdlc::SortedUniqueTag`; and because the
// allocators match, no element is copied and no memory is allocated:
// ```
        bslma::TestAllocatorMonitor oam(&oa);

        PriceMap prices(bdlc::SortedUniqueTag(),
                        bslmf::MovableRefUtil::move(data),
                        &oa);

        ASSERT(oam.isTotalSame());
        ASSERT(3 == prices.size());
// ```
// Next, we look up prices:
// ```
        ASSERT(171.0 == prices.at("IBM"));
        ASSERT(prices.end() == prices.find("GOOG"));
// ```
// Then, we update an existing price and add a new symbol; `operator[]`
// inserts a default-constructed value for a new key:
// ```
        prices["IBM"]  = 172.5;
        prices["GOOG"] = 140.0;
        ASSERT(4 == prices.size());
// ```
// Finally, we iterate over the map, observing that the symbols are in sorted
// order:
// ```
        const char *EXPECTED[] = { "AAPL", "GOOG", "IBM", "MSFT" };
        int         i          = 0;
        for (PriceMap::const_iterator it  = prices.begin();
                                      it != prices.end();
                                    ++it, ++i) {
            ASSERT(EXPECTED[i] == it->first);
        }
        ASSERT(172.5 == prices.begin()[2].second);
// ```
      } break;
      case 18: {
        // --------------------------------------------------------------------
        // TRAITS AND PRECONDITIONS
        //
        // Concerns:
        // 1. The map declares `bslma::UsesBslmaAllocator` and
        //    `bslalg::HasStlIterators`, its `allocator_type` is
        //    `bsl::allocator<>`, its `value_type` is `bsl::pair<KEY, VALUE>`
        //    (with a non-`const` key), and its iterators are random access.
        //
        // 2. The checkable preconditions of the forwarding methods are
        //    checked in safe mode: `swap` of maps with different allocators,
        //    sorted-unique input that is not sorted and unique, hints
        //    outside the map, and erasing `end()`.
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

        typedef bdlc::SortedVectorMap<int, int> IntMap;
        typedef IntMap::value_type              IntEntry;

        BSLMF_ASSERT(bslma::UsesBslmaAllocator<IntMap>::value);
        BSLMF_ASSERT(bslalg::HasStlIterators<IntMap>::value);
        BSLMF_ASSERT((bsl::is_same<IntMap::allocator_type,
                                   bsl::allocator<> >::value));
        BSLMF_ASSERT((bsl::is_same<IntMap::value_type,
                                   bsl::pair<int, int> >::value));
        BSLMF_ASSERT((bsl::is_same<IntMap::container_type,
                                   bsl::vector<IntEntry> >::value));
        BSLMF_ASSERT((bsl::is_same<IntMap::key_type, int>::value));
        BSLMF_ASSERT((bsl::is_same<IntMap::mapped_type, int>::value));
        BSLMF_ASSERT((bsl::is_same<IntMap::key_compare,
                                   bsl::less<int> >::value));
        BSLMF_ASSERT((bsl::is_same<IntMap::reference, IntEntry&>::value));
        BSLMF_ASSERT((bsl::is_same<
                          bsl::iterator_traits<IntMap::iterator>::
                                                         iterator_category,
                          bsl::random_access_iterator_tag>::value));

        bsls::AssertTestHandlerGuard hG;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        bslma::TestAllocator oa2("other", veryVeryVeryVerbose);

        const IntEntry SORTED[]   = { IntEntry(1, 0),
                                      IntEntry(2, 0),
                                      IntEntry(3, 0) };
        const IntEntry UNSORTED[] = { IntEntry(1, 0),
                                      IntEntry(3, 0),
                                      IntEntry(2, 0) };
        const IntEntry REPEATED[] = { IntEntry(1, 0),
                                      IntEntry(2, 0),
                                      IntEntry(2, 1) };

        {
            IntMap mX(&oa);
            IntMap mY(&oa);
            IntMap mZ(&oa2);

            ASSERT_SAFE_FAIL_RAW(mX.swap(mZ));
            ASSERT_SAFE_PASS_RAW(mX.swap(mY));
        }
        {
            IntMap mX(&oa);

            ASSERT_SAFE_FAIL_RAW(mX.insert(bdlc::SortedUniqueTag(),
                                           UNSORTED,
                                           UNSORTED + 3));
            ASSERT_SAFE_FAIL_RAW(mX.insert(bdlc::SortedUniqueTag(),
                                           REPEATED,
                                           REPEATED + 3));
            ASSERT_SAFE_PASS_RAW(mX.insert(bdlc::SortedUniqueTag(),
                                           SORTED,
                                           SORTED + 3));
            ASSERT_SAFE_FAIL_RAW(IntMap(bdlc::SortedUniqueTag(),
                                        UNSORTED,
                                        UNSORTED + 3,
                                        &oa));
            ASSERT_SAFE_PASS_RAW(IntMap(bdlc::SortedUniqueTag(),
                                        SORTED,
                                        SORTED + 3,
                                        &oa));

            bsl::vector<IntEntry> bad(UNSORTED, UNSORTED + 3, &oa);
            bsl::vector<IntEntry> good(SORTED, SORTED + 3, &oa);
            ASSERT_SAFE_FAIL_RAW(mX.replace(MoveUtil::move(bad)));
            ASSERT_SAFE_PASS_RAW(mX.replace(MoveUtil::move(good)));

            bsl::vector<IntEntry> bad2(UNSORTED, UNSORTED + 3, &oa);
            bsl::vector<IntEntry> good2(SORTED, SORTED + 3, &oa);
            ASSERT_SAFE_FAIL_RAW(IntMap(bdlc::SortedUniqueTag(),
                                        MoveUtil::move(bad2),
                                        &oa));
            ASSERT_SAFE_PASS_RAW(IntMap(bdlc::SortedUniqueTag(),
                                        MoveUtil::move(good2),
                                        &oa));
        }
        {
            IntMap mX(SORTED, SORTED + 3, &oa);  const IntMap& X = mX;

            ASSERT_SAFE_FAIL_RAW(mX.insert(X.end() + 1, IntEntry(7, 0)));
            ASSERT_SAFE_PASS_RAW(mX.insert(X.end(), IntEntry(7, 0)));
            ASSERT_SAFE_FAIL_RAW(mX.emplace_hint(X.end() + 1, 8, 0));
            ASSERT_SAFE_PASS_RAW(mX.emplace_hint(X.end(), 8, 0));
            ASSERT_SAFE_FAIL_RAW(mX.erase(X.end()));
            ASSERT_SAFE_PASS_RAW(mX.erase(X.end() - 1));
            ASSERT_SAFE_FAIL_RAW(mX.erase(mX.end()));
            ASSERT_SAFE_PASS_RAW(mX.erase(mX.end() - 1));
            ASSERT_SAFE_FAIL_RAW(mX.erase(X.end(), X.begin()));
            ASSERT_SAFE_PASS_RAW(mX.erase(X.begin(), X.begin()));
        }
      } break;
      case 17: {
        // --------------------------------------------------------------------
        // DIFFERENTIAL TEST AGAINST BSL::MAP
        //
        // Concerns:
        // 1. Over long sequences of random operations (every kind of
        //    insertion, assignment, and erasure, and every lookup), a
        //    `SortedVectorMap<int, bsl::string>` holds exactly the entries
        //    that a `bsl::map` holds, and every operation returns the
        //    corresponding result.
        //
        // 2. All memory comes from the object allocator.
        //
        // Plan:
        // 1. For several seeds and key ranges, apply random operations
        //    (chosen by a SplitMix64 generator over the full 64-bit range,
        //    reduced to the key range) to both containers, and compare
        //    their results after every operation and their contents
        //    periodically and at the end.  (C-1)
        //
        // 2. Use a test allocator for both containers and check the default
        //    allocator at the end of `main`.  (C-2)
        //
        // Testing:
        //   CONCERN: every operation agrees with `bsl::map`
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "DIFFERENTIAL TEST AGAINST BSL::MAP" << endl
                          << "==================================" << endl;

        typedef bdlc::SortedVectorMap<int, bsl::string> StrMap;
        typedef bsl::map<int, bsl::string>              Model;
        typedef StrMap::value_type                      StrEntry;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        static const struct {
            int d_line;      // source line number
            int d_keyRange;  // keys are in `[0 .. d_keyRange)`
            int d_numOps;    // number of operations
        } DATA[] = {
            //LINE  KEY_RANGE  NUM_OPS
            //----  ---------  -------
            { L_,           1,    500 },
            { L_,           8,   2000 },
            { L_,          30,   4000 },
            { L_,         200,   8000 },
            { L_,        5000,   8000 },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int LINE      = DATA[ti].d_line;
            const int KEY_RANGE = DATA[ti].d_keyRange;
            const int NUM_OPS   = DATA[ti].d_numOps;

            for (Uint64 seed = 1; seed <= 3; ++seed) {
                Uint64 state = seed * 7919 + KEY_RANGE;

                StrMap        mX(&oa);  const StrMap& X = mX;
                Model         model(&oa);

                for (int op = 0; op < NUM_OPS; ++op) {
                    const Uint64 r   = nextRandom64(&state);
                    const int    key = static_cast<int>(
                                                  r % Uint64(KEY_RANGE));

                    char buffer[32];
                    bsl::snprintf(buffer,
                                  sizeof buffer,
                                  "value-%d-long-enough-%d",
                                  key,
                                  op);
                    const bsl::string VALUE(buffer, &oa);

                    switch ((r >> 32) % 12) {
                      case 0: {
                        mX[key]    = VALUE;
                        model[key] = VALUE;
                      } break;
                      case 1: {
                        const bool a =
                               mX.insert(StrEntry(key, VALUE, &oa)).second;
                        const bool b =
                               model.insert(Model::value_type(key, VALUE, &oa))
                                                                      .second;
                        ASSERTV(LINE, seed, op, a == b);
                      } break;
                      case 2: {
                        const bool a = mX.insert_or_assign(key, VALUE).second;
                        const bool b = model.find(key) == model.end();
                        model[key]   = VALUE;
                        ASSERTV(LINE, seed, op, a == b);
                      } break;
                      case 3: {
                        const bool a = mX.try_emplace(key, VALUE).second;
                        const bool b =
                               model.insert(Model::value_type(key, VALUE, &oa))
                                                                      .second;
                        ASSERTV(LINE, seed, op, a == b);
                      } break;
                      case 4: {
                        const bool a = mX.emplace(key, VALUE).second;
                        const bool b =
                               model.insert(Model::value_type(key, VALUE, &oa))
                                                                      .second;
                        ASSERTV(LINE, seed, op, a == b);
                      } break;
                      case 5: {
                        // Bulk insertion of a few random entries, possibly
                        // repeating keys: the first of each key wins.

                        const int n = static_cast<int>((r >> 40) % 6);

                        bsl::vector<StrEntry> batch(&oa);
                        for (int i = 0; i < n; ++i) {
                            const Uint64 r2 = nextRandom64(&state);
                            batch.push_back(StrEntry(
                                   static_cast<int>(r2 % Uint64(KEY_RANGE)),
                                   VALUE,
                                   &oa));
                        }
                        mX.insert(batch.begin(), batch.end());
                        model.insert(batch.begin(), batch.end());
                      } break;
                      case 6: {
                        ASSERTV(LINE, seed, op,
                                model.erase(key) == mX.erase(key));
                      } break;
                      case 7: {
                        if (!X.empty()) {
                            const bsl::size_t i = (r >> 40) % X.size();
                            const int         k = X.begin()[i].first;
                            mX.erase(X.begin() + i);
                            model.erase(k);
                        }
                      } break;
                      case 8: {
                        if (0 == (r >> 50) % 20) {
                            mX.clear();
                            model.clear();
                        }
                      } break;
                      default: {
                        // Lookups

                        Model::const_iterator  mit = model.find(key);
                        StrMap::const_iterator it  = X.find(key);
                        ASSERTV(LINE, seed, op,
                                (model.end() == mit) == (X.end() == it));
                        if (model.end() != mit && X.end() != it) {
                            ASSERTV(LINE, seed, op, mit->second == it->second);
                            ASSERTV(LINE, seed, op,
                                    mit->second == X.at(key));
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
            }
        }
      } break;
      case 16: {
        // --------------------------------------------------------------------
        // ELEMENT ACCESS, INSERT_OR_ASSIGN, AND TRY_EMPLACE
        //
        // Concerns:
        // 1. `at` returns a reference to the mapped value of the element
        //    having the key, and throws `bsl::out_of_range` if there is no
        //    such element.
        //
        // 2. `operator[]` returns a reference to the mapped value of the
        //    element having the key, inserting an element with a
        //    default-constructed mapped value (using the object allocator)
        //    if there is none, whether the key is passed as a `const`
        //    reference or a `MovableRef`.
        //
        // 3. `insert_or_assign` inserts an element if the key is absent and
        //    assigns the mapped value otherwise, returning the position and
        //    whether an element was inserted.
        //
        // 4. `try_emplace` inserts an element whose mapped value is created
        //    from the arguments if the key is absent, and otherwise does
        //    nothing; in particular, it does not consume (move from) its
        //    arguments.
        //
        // 5. Each of these is exception neutral: the map is unchanged (or,
        //    if shifting entries can throw, possibly empty) if an exception
        //    is thrown.
        //
        // 6. The key or mapped value passed may refer to an element of the
        //    map itself (aliasing).
        //
        // Plan:
        // 1. For each row of the default table, look up every key with
        //    `at` (both overloads), and check the result or the exception.
        //    (C-1)
        //
        // 2. For each row of the default table and each key, call each
        //    overload inside the exception-test loop, and check the result,
        //    the value of the map, and (for `try_emplace`) the arguments.
        //    Assign through the reference returned by `operator[]`.
        //    (C-2..5)
        //
        // 3. Call each method with the key and mapped value of an element.
        //    (C-6)
        //
        // Testing:
        //   VALUE& operator[](const key_type&);
        //   VALUE& operator[](MovableRef<key_type>);
        //   VALUE& at(const key_type&);
        //   const VALUE& at(const key_type&) const;
        //   pair<iterator, bool> insert_or_assign(const key_type&, OTHER&&);
        //   pair<iterator, bool> insert_or_assign(MovableRef<key_type>, O&&);
        //   pair<iterator, bool> try_emplace(const key_type&, ARGS&&...);
        //   pair<iterator, bool> try_emplace(MovableRef<key_type>, ARGS&&...);
        //   CONCERN: `try_emplace` keeps its arguments if the key exists
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "ELEMENT ACCESS, INSERT_OR_ASSIGN, AND "
                             "TRY_EMPLACE" << endl
                          << "======================================"
                             "===========" << endl;

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase16,
                                                 TEST_TYPES_COPYABLE);

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(
                                TestDriver,
                                testCase16Default,
                                BSLTF_TEMPLATETESTFACILITY_TEST_TYPES_REGULAR);
      } break;
      case 15: {
        // --------------------------------------------------------------------
        // EXTRACT, REPLACE, RESERVE, AND SHRINK_TO_FIT
        //
        // Concerns:
        // 1. `extract` returns the underlying vector (same storage and
        //    allocator) and leaves the map empty; `replace` adopts a vector
        //    having the map's allocator without allocating, and move-inserts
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
                                                 TEST_TYPES_MOVABLE);
      } break;
      case 14: {
        // --------------------------------------------------------------------
        // ERASE
        //
        // Concerns:
        // 1. `erase(position)` (with an `iterator` or a `const_iterator`)
        //    and `erase(first, last)` remove exactly the designated elements
        //    and return an iterator to the following element; elements
        //    before the erasure point do not move.
        //
        // 2. `erase(key)` removes the element having the key, if any, and
        //    returns the number removed; the key may be the key of an
        //    element of the map itself (aliasing).
        //
        // Plan:
        // 1. For each row of the default table, erase at every position,
        //    every range, and every key.  (C-1, 2)
        //
        // Testing:
        //   iterator erase(const_iterator);
        //   iterator erase(iterator);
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
        // 1. Each single-element `insert`, `emplace`, and `emplace_hint`
        //    overload inserts the element if its key is absent and returns
        //    the position of the element having the key (and whether it was
        //    inserted), with or without a (correct or incorrect) hint.  The
        //    mapped value of an existing element is not changed.
        //
        // 2. `emplace` and `emplace_hint` accept the key and the mapped
        //    value as separate arguments.
        //
        // 3. Range `insert` (with and without `SortedUniqueTag`) keeps the
        //    existing element, or the first new element, for each key.
        //
        // 4. Each insertion is exception neutral: the map is unchanged (or,
        //    if shifting entries can throw, possibly empty) if an exception
        //    is thrown.
        //
        // 5. Inserting an element of the map itself finds it and allocates
        //    nothing (aliasing).
        //
        // Plan:
        // 1. For each row of the default table, insert entries having
        //    present and absent keys with each overload and every hint,
        //    inside the exception-test loop.  (C-1, 2, 4)
        //
        // 2. Insert each range of a table, with and without the tag.
        //    (C-3, 4)
        //
        // 3. Insert and emplace each element of the map.  (C-5)
        //
        // Testing:
        //   pair<iterator, bool> emplace(ARGS&&...);
        //   iterator emplace_hint(const_iterator, ARGS&&...);
        //   pair<iterator, bool> insert(const value_type&);
        //   iterator insert(const_iterator, const value_type&);
        //   iterator insert(const_iterator, MovableRef<value_type>);
        //   void insert(INPUT_ITERATOR, INPUT_ITERATOR);
        //   void insert(SortedUniqueTag, INPUT_ITERATOR, INPUT_ITERATOR);
        //   CONCERN: inserting an element of the map itself (aliasing)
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
      } break;
      case 12: {
        // --------------------------------------------------------------------
        // LOOKUP
        //
        // Concerns:
        // 1. `find`, `lower_bound`, `upper_bound`, `equal_range`,
        //    `contains`, and `count` return the correct results for every
        //    key below, between, equal to, and above the keys of the map,
        //    through both `const` and non-`const` overloads, and allocate
        //    nothing.
        //
        // 2. With a transparent comparator, each accepts a key of another
        //    type without converting it to `KEY`.
        //
        // 3. With a non-transparent comparator, a key of another type is
        //    converted to `KEY`.
        //
        // Plan:
        // 1. For each row of the default table, look up every key from just
        //    below `A` to just above `Z`, and compare each result with the
        //    position computed from the expected sequence.  (C-1)
        //
        // 2. Look up `Name` objects in a map keyed by `bsl::string` with
        //    `TransparentLess`, through `const` and non-`const` overloads,
        //    and check that the default allocator is unused.  (C-2)
        //
        // 3. Look up long C strings in a `bsl::less<bsl::string>` map and
        //    observe the temporary strings in the default allocator.  (C-3)
        //
        // Testing:
        //   pair<iterator, iterator> equal_range(const key_type&);
        //   pair<iterator, iterator> equal_range(const LOOKUP_KEY&);
        //   iterator find(const key_type&);
        //   iterator find(const LOOKUP_KEY&);
        //   iterator lower_bound(const key_type&);
        //   iterator lower_bound(const LOOKUP_KEY&);
        //   iterator upper_bound(const key_type&);
        //   iterator upper_bound(const LOOKUP_KEY&);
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

            typedef bdlc::SortedVectorMap<bsl::string, int, TransparentLess>
                                                                  TMap;
            typedef TMap::const_iterator                          TCIter;
            typedef TMap::iterator                                TIter;

            static const char *const WORDS[] = {
                "apple-is-a-long-enough-word",
                "banana-is-a-long-enough-word",
                "cherry-is-a-long-enough-word",
            };

            TMap        mX(&oa);
            const TMap& X = mX;
            for (int i = 0; i < 3; ++i) {
                mX[bsl::string(WORDS[i], &oa)] = i;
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

            const bsl::pair<TCIter, TCIter> R = X.equal_range(APPLE);
            ASSERT(X.begin() == R.first);
            ASSERT(X.begin() + 1 == R.second);

            ASSERT(mX.begin() + 1 == mX.find(BANANA));
            ASSERT(mX.end() == mX.find(ZEBRA));
            ASSERT(mX.begin() + 1 == mX.lower_bound(BANANA));
            ASSERT(mX.begin() + 2 == mX.upper_bound(BANANA));

            const bsl::pair<TIter, TIter> MR = mX.equal_range(BANANA);
            ASSERT(mX.begin() + 1 == MR.first);
            ASSERT(mX.begin() + 2 == MR.second);

            mX.find(BANANA)->second = 7;
            ASSERT(7 == X.begin()[1].second);

            ASSERT(0 == da.numBlocksTotal());
        }

        if (verbose) cout << "\tNon-transparent comparator" << endl;
        {
            bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
            bslma::TestAllocator         da("default", veryVeryVeryVerbose);
            bslma::DefaultAllocatorGuard dag(&da);

            const char *LONG = "a string too long for the short buffer";

            bdlc::SortedVectorMap<bsl::string, int> mX(&oa);
            mX[bsl::string(LONG, &oa)] = 1;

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
        //    keeping the first element having each key, with the supplied
        //    (or default) comparator and allocator, exception neutrally.
        //
        // 2. The sorted-unique range constructors hold the elements of the
        //    range.
        //
        // 3. The sorted-container constructors adopt a vector having the
        //    map's allocator in constant time, and move-insert one having
        //    another allocator.
        //
        // 4. The initializer-list constructors, assignment operator, and
        //    `insert` produce the sorted elements of the list, keeping the
        //    first element having each key.
        //
        // Plan:
        // 1. For each row of the default table, construct with each
        //    overload (inside the exception-test loop where an allocator is
        //    supplied), checking value, comparator, and allocator.
        //    (C-1..3)
        //
        // 2. Construct `int` maps from initializer lists, assign one, and
        //    insert one.  (C-4)
        //
        // Testing:
        //   SortedVectorMap(ITER, ITER, const A&);
        //   SortedVectorMap(ITER, ITER, const C& = {}, const A& = {});
        //   SortedVectorMap(SortedUniqueTag, ITER, ITER, const A&);
        //   SortedVectorMap(SortedUniqueTag, ITER, ITER, const C&, A = {});
        //   SortedVectorMap(SortedUniqueTag, MovableRef<Container>, A = {});
        //   SortedVectorMap(SortedUniqueTag, MovableRef<Container>, C, A);
        //   SortedVectorMap(initializer_list<value_type>, const A&);
        //   SortedVectorMap(initializer_list<value_type>, C = {}, A = {});
        //   SortedVectorMap& operator=(initializer_list<value_type>);
        //   void insert(initializer_list<value_type>);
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

            typedef bdlc::SortedVectorMap<int, int, bsl::greater<int> > GMap;
            typedef GMap::value_type                                     GE;

            const GMap A({ GE(3, 0), GE(1, 1), GE(2, 2), GE(3, 3) }, &oa);
            ASSERT(3 == A.size());
            ASSERT(3 == A.begin()[0].first);
            ASSERT(0 == A.begin()[0].second);
            ASSERT(1 == A.begin()[2].first);
            ASSERT(&oa == A.get_allocator().mechanism());

            const GMap B({ GE(4, 0), GE(4, 1) }, bsl::greater<int>(), &oa);
            ASSERT(1 == B.size());
            ASSERT(0 == B.begin()->second);

            const GMap C({ GE(1, 0), GE(2, 0) });
            ASSERT(&da == C.get_allocator().mechanism());

            GMap  mD(&oa);
            GMap *mR = &(mD = { GE(9, 0), GE(7, 0), GE(9, 1), GE(8, 0) });
            ASSERT(mR == &mD);
            ASSERT(3 == mD.size());
            ASSERT(9 == mD.begin()[0].first);
            ASSERT(0 == mD.begin()[0].second);
            ASSERT(&oa == mD.get_allocator().mechanism());

            mD.insert({ GE(8, 5), GE(10, 1), GE(10, 2) });
            ASSERT(4 == mD.size());
            ASSERT(10 == mD.begin()[0].first);
            ASSERT(1 == mD.begin()[0].second);
            ASSERT(0 == mD.begin()[2].second);
        }
#endif
      } break;
      case 10: {
        // --------------------------------------------------------------------
        // MOVE CONSTRUCTORS AND MOVE ASSIGNMENT
        //
        // Concerns:
        // 1. The move constructor takes the storage of the source without
        //    allocating, keeping its allocator and comparator.
        //
        // 2. The extended move constructor takes the storage if the
        //    allocators are equal, and otherwise moves each element into
        //    storage obtained from the supplied allocator, exception
        //    neutrally.
        //
        // 3. Move assignment takes the storage if the allocators are equal,
        //    and otherwise moves the elements (strong guarantee), and copies
        //    the comparator; self-move-assignment leaves the value unchanged.
        //
        // Plan:
        // 1. For each row (and pair of rows) of the default table, move with
        //    each overload and check value, storage address, comparator,
        //    allocator, and allocations.  (C-1..3)
        //
        // Testing:
        //   SortedVectorMap(MovableRef<SortedVectorMap>);
        //   SortedVectorMap(MovableRef<SortedVectorMap>, const A&);
        //   SortedVectorMap& operator=(MovableRef<SortedVectorMap>);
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
        // 1. The target takes the value and the comparator of the source,
        //    keeps its allocator, and returns a reference to itself.
        //
        // 2. The source is unchanged, and self-assignment allocates
        //    nothing.
        //
        // 3. Assignment provides the strong guarantee.
        //
        // Plan:
        // 1. For each pair of rows of the default table, assign inside the
        //    exception-test loop with an `ExceptionGuard`.  (C-1..3)
        //
        // Testing:
        //   SortedVectorMap& operator=(const SortedVectorMap&);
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
        // 1. Both functions exchange the values and comparators of two maps
        //    having the same allocator, without allocating.
        //
        // 2. Swapping a map with itself leaves it unchanged.
        //
        // 3. The free function is found by ADL.
        //
        // Plan:
        // 1. For each pair of rows of the default table, swap with each
        //    function and check the values, comparators, and allocations.
        //    (C-1..3)
        //
        // Testing:
        //   void swap(SortedVectorMap&);
        //   void swap(SortedVectorMap&, SortedVectorMap&);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "SWAP MEMBER AND FREE FUNCTIONS" << endl
                          << "==============================" << endl;

        BSLTF_TEMPLATETESTFACILITY_RUN_EACH_TYPE(TestDriver,
                                                 testCase8,
                                                 TEST_TYPES_COPYABLE);

        {
            bslma::TestAllocator oa("object", veryVeryVeryVerbose);

            bdlc::SortedVectorMap<int, int> mX(&oa);
            bdlc::SortedVectorMap<int, int> mY(&oa);
            mX[1] = 2;
            swap(mX, mY);                                       // ADL
            ASSERT(mX.empty());
            ASSERT(2 == mY.at(1));
        }
      } break;
      case 7: {
        // --------------------------------------------------------------------
        // COPY CONSTRUCTOR
        //
        // Concerns:
        // 1. The copy has the value and comparator of the source, and uses
        //    the supplied allocator (or the default allocator if none is
        //    supplied).
        //
        // 2. The source is unchanged and its allocator is not used.
        //
        // 3. The constructor is exception neutral.
        //
        // Plan:
        // 1. For each row of the default table, copy inside the
        //    exception-test loop and check the copy and the source.
        //    (C-1..3)
        //
        // Testing:
        //   SortedVectorMap(const SortedVectorMap&, const A& = {});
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
        // 1. Two maps are equal if and only if they hold the same sequence
        //    of keys and mapped values; maps differing only in a mapped
        //    value are not equal.
        //
        // 2. Neither the comparator nor the allocator is salient.
        //
        // 3. The operators are symmetric, allocate nothing, and `!=` is the
        //    negation of `==`.
        //
        // Plan:
        // 1. Compare every pair of rows of the default table (which include
        //    rows with the same keys and different mapped values), using
        //    maps with different comparators and allocators.  (C-1..3)
        //
        // Testing:
        //   bool operator==(const SortedVectorMap&, const SortedVectorMap&);
        //   bool operator!=(const SortedVectorMap&, const SortedVectorMap&);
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
        // 1. Print `int` maps from a table of levels, spacings, and
        //    expected outputs.  (C-1, 2)
        //
        // 2. Print to a stream in a bad state.  (C-3)
        //
        // Testing:
        //   ostream& print(ostream&, int level = 0, int sPL = 4) const;
        //   ostream& operator<<(ostream&, const SortedVectorMap&);
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "PRINT AND OUTPUT OPERATOR" << endl
                          << "=========================" << endl;

        bslma::TestAllocator         oa("object",  veryVeryVeryVerbose);
        bslma::TestAllocator         da("default", veryVeryVeryVerbose);
        bslma::DefaultAllocatorGuard dag(&da);

        typedef bdlc::SortedVectorMap<int, int> IntMap;

        static const struct {
            int         d_line;   // source line number
            const char *d_spec;   // keys, as digits (value is 10 * key)
            int         d_level;  // indentation level
            int         d_spl;    // spaces per level
            const char *d_exp;    // expected output (`#` for operator<<)
        } DATA[] = {
            //LINE  SPEC  LEVEL  SPL  EXPECTED
            //----  ----  -----  ---  ---------------------------------
            { L_,   "",      0,   4,  "[\n]\n"                          },
            { L_,   "21",    0,   4,  "[\n    [\n        1\n        10\n"
                                      "    ]\n    [\n        2\n"
                                      "        20\n    ]\n]\n"          },
            { L_,   "21",    1,   2,  "  [\n    [\n      1\n      10\n"
                                      "    ]\n    [\n      2\n"
                                      "      20\n    ]\n  ]\n"          },
            { L_,   "21",    0,  -1,  "[ [ 1 10 ] [ 2 20 ] ]"           },
            { L_,   "21",    2,  -2,  "    [ [ 1 10 ] [ 2 20 ] ]"       },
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

            IntMap mX(&oa);  const IntMap& X = mX;
            for (const char *p = SPEC; *p; ++p) {
                mX[*p - '0'] = 10 * (*p - '0');
            }

            bsl::ostringstream os(&oa);
            if ('#' == EXP[0]) {
                ASSERTV(LINE, &os == &(os << X));
                ASSERTV(LINE, os.str(),
                        "[ [ 1 10 ] [ 2 20 ] [ 3 30 ] ]" == os.str());
            }
            else {
                ASSERTV(LINE, &os == &X.print(os, LEVEL, SPL));
                ASSERTV(LINE, os.str(), EXP == os.str());
            }
        }

        {
            IntMap mX(&oa);
            mX[1] = 1;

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
        // 1. The (reverse) iterators, through `const` and non-`const`
        //    overloads, delimit the sorted elements, and the `c`-prefixed
        //    overloads return the same iterators.
        //
        // 2. `size`, `empty`, `capacity`, `max_size`, `sequence`,
        //    `get_allocator`, `key_comp`, and `value_comp` report the state
        //    of the map; `value_comp` orders elements by key only.
        //
        // 3. `SortedVectorMap_EntryUtil::key` returns the key of an
        //    element.
        //
        // 4. The accessors allocate nothing.
        //
        // Plan:
        // 1. For each row of the default table, check every accessor
        //    against the expected sequence, under a
        //    `bslma::TestAllocatorMonitor`.  (C-1..4)
        //
        // Testing:
        //   iterator begin();
        //   iterator end();
        //   reverse_iterator rbegin();
        //   reverse_iterator rend();
        //   const_iterator begin() const;
        //   const_iterator cbegin() const;
        //   const_iterator end() const;
        //   const_iterator cend() const;
        //   const_reverse_iterator rbegin() const;
        //   const_reverse_iterator crbegin() const;
        //   const_reverse_iterator rend() const;
        //   const_reverse_iterator crend() const;
        //   size_type capacity() const;
        //   bool empty() const;
        //   allocator_type get_allocator() const;
        //   key_compare key_comp() const;
        //   size_type max_size() const;
        //   const container_type& sequence() const;
        //   size_type size() const;
        //   value_compare value_comp() const;
        //   value_compare(const COMPARATOR&);
        //   bool operator()(const value_type&, const value_type&) const;
        //   static const KEY& key(const bsl::pair<KEY, VALUE>& entry);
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
        // 1. Valid specs produce the expected maps, and `gg` returns a
        //    reference to its argument.
        //
        // 2. `ggg` returns the index of the first invalid character.
        //
        // 3. `mapResult` computes the expected value of each spec.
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
        // DEFAULT CONSTRUCTORS, PRIMARY MANIPULATORS, AND DESTRUCTOR
        //
        // Concerns:
        // 1. Each default constructor creates an empty map having the
        //    supplied (or default) comparator and allocator, and allocates
        //    nothing.
        //
        // 2. `insert(MovableRef<value_type>)` inserts the element if its key
        //    is absent and returns its position and whether it was
        //    inserted; all memory comes from the object allocator.
        //
        // 3. `clear` removes all elements but keeps the capacity.
        //
        // 4. The destructor releases all memory.
        //
        // 5. `insert` is exception neutral.
        //
        // Plan:
        // 1. For each row of the default table and each constructor, insert
        //    the elements of the spec one at a time, checking the result
        //    and the value after each, then clear and destroy.  (C-1..4)
        //
        // 2. Insert each element of the spec inside the exception-test
        //    loop.  (C-5)
        //
        // Testing:
        //   SortedVectorMap();
        //   SortedVectorMap(const allocator_type&);
        //   SortedVectorMap(const COMPARATOR&, const allocator_type& = {});
        //   ~SortedVectorMap();
        //   pair<iterator, bool> insert(MovableRef<value_type>);
        //   void clear();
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
        // 1. Insert, look up, copy, compare, erase, and clear an `int` map.
        //    (C-1)
        //
        // Testing:
        //   BREATHING TEST
        // --------------------------------------------------------------------

        if (verbose) cout << endl
                          << "BREATHING TEST" << endl
                          << "==============" << endl;

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        typedef bdlc::SortedVectorMap<int, int> IntMap;
        typedef IntMap::value_type              IntEntry;

        IntMap mX(&oa);  const IntMap& X = mX;
        ASSERT(X.empty());
        ASSERT(mX.insert(IntEntry(3, 30)).second);
        ASSERT(mX.insert(IntEntry(1, 10)).second);
        ASSERT(!mX.insert(IntEntry(3, 99)).second);
        ASSERT(2 == X.size());
        ASSERT(1 == X.begin()->first);
        ASSERT(30 == X.rbegin()->second);
        ASSERT(X.contains(1));
        ASSERT(!X.contains(2));
        ASSERT(30 == X.at(3));

        mX[2] = 20;
        ASSERT(3 == X.size());
        ASSERT(20 == X.begin()[1].second);

        IntMap mY(X, &oa);  const IntMap& Y = mY;
        ASSERT(X == Y);
        mY[2] = 21;
        ASSERT(X != Y);
        ASSERT(1 == mY.erase(1));

        mY = X;
        ASSERT(X == Y);
        mX.clear();
        ASSERT(X.empty());
        ASSERT(2 == oa.numBlocksInUse());  // capacity of `X` and `Y`
      } break;
      case -1: {
        // --------------------------------------------------------------------
        // PERFORMANCE TEST
        //   Compare `bdlc::SortedVectorMap` with `bsl::map`.
        //
        // Concerns:
        // 1. Report, for `int` and `bsl::string` keys (mapped to `int`) and
        //    several sizes, the time to build from unsorted and from sorted
        //    input, to look up present and absent keys, to iterate, and to
        //    build by single insertions, and the memory per element.
        //
        // 2. Both containers produce the same results.
        //
        // Plan:
        // 1. For each key type and size (up to the optionally specified
        //    second argument, 1,000,000 by default), time each operation on
        //    both containers and print one line per operation (in the order
        //    sorted-vector map, `bsl::map`).  (C-1)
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

        printf("key         n  operation        svmap     bsl::map\n");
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
