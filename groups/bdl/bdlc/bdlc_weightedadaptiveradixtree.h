// bdlc_weightedadaptiveradixtree.h                                   -*-C++-*-
#ifndef INCLUDED_BDLC_WEIGHTEDADAPTIVERADIXTREE
#define INCLUDED_BDLC_WEIGHTEDADAPTIVERADIXTREE

#include <bsls_ident.h>
BSLS_IDENT("$Id: $")

//@PURPOSE: Provide a weighted byte-string map with top-k prefix queries.
//
//@CLASSES:
//  bdlc::WeightedAdaptiveRadixTree: map with top-k weighted prefix queries
//
//@SEE_ALSO: bdlc_adaptiveradixtree
//
//@DESCRIPTION: This component defines a single class template,
// `bdlc::WeightedAdaptiveRadixTree`, implementing an ordered associative
// container that maps unique byte-string keys to values of the (template
// parameter) type `VALUE`, each element also carrying an unsigned 32-bit
// *weight*, and that answers *top-k prefix queries*: "which `k` elements of
// greatest weight have keys beginning with this prefix?" (as needed, for
// example, to rank the completions offered by an autocomplete box).
//
// The container is an Adaptive Radix Tree (ART), the data structure of
// `bdlc::AdaptiveRadixTree` (see `bdlc_adaptiveradixtree`, whose
// implementation it shares), in which every inner node also records the
// greatest weight of the elements below it.  A top-k query descends to the
// subtree holding the keys having the prefix, then searches it best-first,
// visiting only subtrees whose greatest weight can place an element among
// the `k` results; its cost depends on `k`, the key lengths, and the
// fan-out of the nodes visited, rather than on the number of keys having the
// prefix.
//
// An instantiation of `bdlc::WeightedAdaptiveRadixTree` is an
// allocator-aware, value-semantic type whose salient attributes are its size
// (number of elements) and the sequence of key, weight, and value triples it
// contains.  The allocator is not a salient attribute.
//
///Keys and Weights
///----------------
// Keys are arbitrary sequences of bytes, passed as `bsl::string_view`, and
// are ordered as in `bdlc::AdaptiveRadixTree`: lexicographically, comparing
// bytes as `unsigned char`.  The tree stores a copy of each key; the `first`
// member of each element (`value_type`) is a `bsl::string_view` referring to
// that copy.  The weight of an element (`weight_type`, `bsl::uint32_t`) is
// set when the element is inserted, changed with `setWeight` (or
// `insert_or_assign`), and obtained from an iterator with `weight()`.
//
// `topK(&result, prefix, k)` loads `result` with iterators to the `k`
// elements having the greatest weights among those whose keys begin with
// `prefix` (all of them, if there are fewer than `k`), in order of
// decreasing weight; elements of equal weight are ordered by increasing key.
// Note that ties are resolved by visiting every subtree whose greatest
// weight equals the weight of the last result, so many elements of equal
// weight make a query slower (in the worst case, when every weight is the
// same, a query visits every element having the prefix).
//
///Requirements on `VALUE`
///-----------------------
// `VALUE` must be copy-constructible (or move-constructible, for the methods
// taking a `bslmf::MovableRef<VALUE>`).  `insert_or_assign` additionally
// requires `VALUE` to be copy-assignable, `operator==` requires `VALUE` to be
// equality-comparable, and `print` and `operator<<` require `VALUE` to be
// streamable.  If `VALUE` is allocator-aware, each element is constructed
// with the allocator of the container.
//
///Iterator, Pointer, and Reference Invalidation
///---------------------------------------------
// Elements never move in memory: inserting an element or changing a weight
// invalidates no iterators, pointers, or references, and erasing an element
// invalidates only those referring to the erased element.  `clear`,
// assignment, and destruction invalidate all of them; `swap` exchanges them
// along with the elements.
//
///Exception Safety
///----------------
// `bdlc::WeightedAdaptiveRadixTree` is exception neutral.  `insert` and
// `insert_or_assign` provide the strong guarantee.  Erasure and `setWeight`
// do not throw.  `topK` provides the strong guarantee (it allocates
// temporary memory from the allocator of its `result` vector, not from the
// tree).  Copy assignment provides the strong guarantee.
//
///Interface Differences with `bdlc::AdaptiveRadixTree`
///----------------------------------------------------
// `bdlc::WeightedAdaptiveRadixTree<VALUE>` resembles
// `bdlc::AdaptiveRadixTree<VALUE>`, except that:
//
// * `insert` and `insert_or_assign` take a weight between the key and the
//   value, iterators provide `weight()`, `setWeight` changes the weight of
//   an element, and `topK` performs top-k prefix queries.
// * Two trees are equal only if their elements also have equal weights.
// * `operator[]`, `at`, `count`, `equal_range`, `upper_bound`,
//   `erasePrefix`, range `erase` and `insert`, and reverse iteration are not
//   provided.
//
///Performance
///-----------
// Test case -1 of the test driver compares `topK` with a brute-force search
// that collects every element having the prefix (iterating `prefixRange`)
// and selects the heaviest with `bsl::partial_sort`.  The tree holds `n`
// random words (3 to 12 lowercase letters, skewed towards the start of the
// alphabet) with Zipf-like weights, and each query asks for the top 10
// completions of a prefix (of length 0 to 4) of a present word.  The
// following times, in microseconds per query, were measured with `-O2` on
// an ARM64 (Qualcomm, `aarch64`) machine running Linux under WSL2;
// "matches" is the average number of elements having the prefix:
// ```
//  n          prefix  matches    topK     brute  speedup
//  ---------  ------  -------  ------  --------  -------
//  10,000          0    10000    5.89    483.48     82.1
//                  1      871    3.15     18.29      5.8
//                  2       68    1.67      1.82      1.1
//                  3        7    0.51      0.28      0.6
//  100,000         0   100000    8.41  16078.97   1911.4
//                  1     7232    8.91    874.18     98.1
//                  2      636    7.05     51.65      7.3
//                  3       51    3.63      3.42      0.9
//  1,000,000       0  1000000   15.88 194242.76  12231.2
//                  1    67846   11.13  13060.86   1173.7
//                  2     5994   12.33   1129.60     91.6
//                  3      514   15.63    101.30      6.5
//                  4       41    2.89      6.32      2.2
// ```
// A query takes a few to about 16 microseconds whatever the number of
// matches, while the brute-force search takes about 0.2 microseconds per
// match; `topK` is faster once a prefix has more than about 50 matches, and
// up to about twice as slow for prefixes having only a few.
//
// A separate program, built the same way, compared the tree with
// `bdlc::AdaptiveRadixTree<int>` (which this component's test driver
// cannot include) for 26-letter random keys.  Both use the same memory per
// element (105 bytes at 10,000 keys and 116 bytes at 1,000,000, including
// the keys), because the weights are stored in what is padding in
// `bdlc::AdaptiveRadixTree`.  Insertion and lookup took the same time
// within the run-to-run noise (at 1,000,000 keys, about 320 to 380 ns per
// insertion and 400 to 440 ns per lookup for both), and erasure, which may
// recompute the greatest weights of the nodes above the erased element, was
// about 20% slower (1160 to 1200 ns against 900 to 1000 ns).
//
// Use `bdlc::WeightedAdaptiveRadixTree` when the heaviest elements having a
// prefix are needed and prefixes can match many elements (autocomplete,
// ranked suggestions).  Use `bdlc::AdaptiveRadixTree` (with `prefixRange`)
// when weights are not needed or every prefix matches only a few elements.
//
///Usage
///-----
// In this section we show intended use of this component.
//
///Example 1: Ranking Search Suggestions
///- - - - - - - - - - - - - - - - - - -
// Suppose we want to suggest, as a user types a search query, the most
// frequent past queries beginning with what has been typed so far.
//
// First, we create a tree mapping each past query to an identifier, with
// the number of times the query was made as its weight:
// ```
// bslma::TestAllocator oa("object", veryVeryVeryVerbose);
//
// typedef bdlc::WeightedAdaptiveRadixTree<int> Tree;
//
// Tree queries(&oa);
//
// queries.insert("weather",          950, 1);
// queries.insert("weather tomorrow", 400, 2);
// queries.insert("web browser",      300, 3);
// queries.insert("wedding dresses",  120, 4);
// queries.insert("weekend",          400, 5);
// queries.insert("world cup",        800, 6);
// assert(6 == queries.size());
// ```
// Then, when the user has typed "we", we obtain the three most frequent
// queries beginning with it, most frequent first ("weather tomorrow" and
// "weekend" have the same weight, and are presented in key order):
// ```
// bsl::vector<Tree::const_iterator> top(&oa);
// queries.topK(&top, "we", 3);
//
// assert(3 == top.size());
// assert("weather"          == top[0]->first);
// assert(950                == top[0].weight());
// assert("weather tomorrow" == top[1]->first);
// assert("weekend"          == top[2]->first);
// ```
// Next, the user picks "web browser" many times, so we raise its weight:
// ```
// queries.setWeight(queries.find("web browser"), 1000);
//
// queries.topK(&top, "we", 2);
//
// assert(2             == top.size());
// assert("web browser" == top[0]->first);
// assert("weather"     == top[1]->first);
// ```
// Finally, we note that the elements are also available in key order, as
// in `bdlc::AdaptiveRadixTree`, and that a prefix having no match yields no
// suggestions:
// ```
// assert("weather" == queries.begin()->first);
// assert(1         == queries.begin()->second);
//
// queries.topK(&top, "x", 3);
// assert(top.empty());
// ```

#include <bdlscm_version.h>

#include <bdlc_adaptiveradixtree_imp.h>

#include <bslalg_hasstliterators.h>

#include <bslim_printer.h>

#include <bslma_allocatorutil.h>
#include <bslma_bslallocator.h>
#include <bslma_constructionutil.h>
#include <bslma_deallocatebytesproctor.h>
#include <bslma_destructionutil.h>
#include <bslma_usesbslmaallocator.h>

#include <bslmf_movableref.h>
#include <bslmf_nestedtraitdeclaration.h>
#include <bslmf_removeconst.h>

#include <bsls_alignmentfromtype.h>
#include <bsls_assert.h>
#include <bsls_keyword.h>
#include <bsls_objectbuffer.h>

#include <bsl_cstddef.h>
#include <bsl_cstdint.h>
#include <bsl_cstring.h>
#include <bsl_iterator.h>
#include <bsl_new.h>
#include <bsl_ostream.h>
#include <bsl_string_view.h>
#include <bsl_utility.h>
#include <bsl_vector.h>

namespace BloombergLP {
namespace bdlc {

// FORWARD DECLARATIONS
template <class VALUE>
class WeightedAdaptiveRadixTree;

                   // ====================================
                   // class WeightedAdaptiveRadixTree_Leaf
                   // ====================================

/// This `struct` template is the leaf of a
/// `WeightedAdaptiveRadixTree<VALUE>`.  A leaf is allocated as a single
/// block holding this object followed by the bytes of its key, to which the
/// `first` member of the element refers.  The weight of the element is the
/// `d_weight` member of the node header.
template <class VALUE>
struct WeightedAdaptiveRadixTree_Leaf : AdaptiveRadixTree_ImpNode {

    // PUBLIC TYPES
    typedef bsl::pair<const bsl::string_view, VALUE> ValueType;
    typedef bsl::allocator<>                         allocator_type;

    // PUBLIC DATA
    bsls::ObjectBuffer<ValueType> d_value;  // the element (key and value)

    // CLASS METHODS

    /// Return the alignment of the block holding a leaf.
    static bsl::size_t alignment();

    /// Return the address of a newly allocated leaf, obtained from the
    /// specified `allocator`, having the specified `weight` and holding a
    /// copy of the specified `key`, but whose element (`d_value`) is not
    /// yet constructed.
    static WeightedAdaptiveRadixTree_Leaf *allocate(
                                         const bsl::string_view& key,
                                         bsl::uint32_t           weight,
                                         const allocator_type&   allocator);

    /// Return the number of bytes of the block holding a leaf having a key
    /// of the specified `keyLength`.
    static bsl::size_t allocationSize(bsl::size_t keyLength);

    /// Destroy the element of the specified `leaf` and return the memory of
    /// `leaf` to the specified `allocator`.  The behavior is undefined
    /// unless `leaf` is the address of a
    /// `WeightedAdaptiveRadixTree_Leaf<VALUE>` whose element is
    /// constructed, allocated from `allocator`.
    static void destroy(AdaptiveRadixTree_ImpNode *leaf,
                        const allocator_type&      allocator);

    /// Return the key of the specified `leaf`.  The behavior is undefined
    /// unless `leaf` is the address of a
    /// `WeightedAdaptiveRadixTree_Leaf<VALUE>` whose element is
    /// constructed.
    static bsl::string_view key(const AdaptiveRadixTree_ImpNode *leaf);

    /// Return the address of the copy of the key held by the specified
    /// `leaf`.
    static char *keyData(WeightedAdaptiveRadixTree_Leaf *leaf);
};

                // ===========================================
                // class WeightedAdaptiveRadixTree_LeafProctor
                // ===========================================

/// This class template implements a proctor that, unless released, destroys
/// a fully constructed `WeightedAdaptiveRadixTree_Leaf<VALUE>` upon its own
/// destruction.
template <class VALUE>
class WeightedAdaptiveRadixTree_LeafProctor {

    // PRIVATE TYPES
    typedef WeightedAdaptiveRadixTree_Leaf<VALUE> Leaf;

    // DATA
    Leaf             *d_leaf_p;     // managed leaf, or 0 if released
    bsl::allocator<>  d_allocator;  // allocator of the managed leaf

  private:
    // NOT IMPLEMENTED
    WeightedAdaptiveRadixTree_LeafProctor(
                                 const WeightedAdaptiveRadixTree_LeafProctor&);
    WeightedAdaptiveRadixTree_LeafProctor& operator=(
                                 const WeightedAdaptiveRadixTree_LeafProctor&);

  public:
    // CREATORS

    /// Create a proctor managing the specified `leaf`, allocated from the
    /// specified `allocator`.
    WeightedAdaptiveRadixTree_LeafProctor(Leaf                    *leaf,
                                          const bsl::allocator<>&  allocator);

    /// Destroy the managed leaf, if any, and this proctor.
    ~WeightedAdaptiveRadixTree_LeafProctor();

    // MANIPULATORS

    /// Release the managed leaf from management by this proctor.
    void release();
};

                  // ========================================
                  // class WeightedAdaptiveRadixTree_Iterator
                  // ========================================

/// This class template implements a bidirectional iterator over the
/// elements of a `WeightedAdaptiveRadixTree<VALUE>`.  The (template
/// parameter) `ENTRY` is the element type, `const`-qualified for a constant
/// iterator.
template <class VALUE, class ENTRY>
class WeightedAdaptiveRadixTree_Iterator {

    // PRIVATE TYPES
    typedef AdaptiveRadixTree_ImpNode                          Node;
    typedef AdaptiveRadixTree_Imp                              Imp;
    typedef WeightedAdaptiveRadixTree_Leaf<VALUE>              Leaf;
    typedef typename bsl::remove_const<ENTRY>::type            NcEntry;
    typedef WeightedAdaptiveRadixTree_Iterator<VALUE, NcEntry> NcIterator;

    // DATA
    Node      *d_node_p;  // current leaf, or 0 for the end position
    const Imp *d_tree_p;  // tree iterated over, or 0 if default-constructed

    // FRIENDS
    template <class OTHER_VALUE, class OTHER_ENTRY>
    friend class WeightedAdaptiveRadixTree_Iterator;

    friend class WeightedAdaptiveRadixTree<VALUE>;

    // PRIVATE CREATORS

    /// Create an iterator referring to the specified `node` (or to the end
    /// position, if `node` is 0) of the specified `tree`.
    WeightedAdaptiveRadixTree_Iterator(Node *node, const Imp *tree);

  public:
    // PUBLIC TYPES
    typedef bsl::bidirectional_iterator_tag iterator_category;
    typedef NcEntry                         value_type;
    typedef bsl::ptrdiff_t                  difference_type;
    typedef ENTRY                          *pointer;
    typedef ENTRY&                          reference;

    // CREATORS

    /// Create a singular iterator (one that does not refer to any tree).
    WeightedAdaptiveRadixTree_Iterator();

    /// Create an iterator referring to the same position as the specified
    /// `original` iterator.  Note that this constructor is the copy
    /// constructor when `ENTRY` is not `const`, and otherwise converts a
    /// modifiable iterator to a constant iterator.
    WeightedAdaptiveRadixTree_Iterator(const NcIterator& original);
                                                                    // IMPLICIT

    // MANIPULATORS

    /// Make this iterator refer to the same position as the specified `rhs`
    /// iterator, and return a reference providing modifiable access to this
    /// iterator.
    WeightedAdaptiveRadixTree_Iterator& operator=(const NcIterator& rhs);

    /// Advance this iterator to the next element in key order (or to the
    /// end position), and return a reference providing modifiable access
    /// to this iterator.  The behavior is undefined unless this iterator
    /// refers to an element.
    WeightedAdaptiveRadixTree_Iterator& operator++();

    /// Move this iterator to the previous element in key order, and return
    /// a reference providing modifiable access to this iterator.  The
    /// behavior is undefined unless this iterator refers to an element
    /// other than the first, or to the end position of a non-empty tree.
    WeightedAdaptiveRadixTree_Iterator& operator--();

    /// Advance this iterator as by `operator++`, and return its value
    /// before the call.
    WeightedAdaptiveRadixTree_Iterator operator++(int);

    /// Move this iterator as by `operator--`, and return its value before
    /// the call.
    WeightedAdaptiveRadixTree_Iterator operator--(int);

    // ACCESSORS

    /// Return a reference to the element this iterator refers to.  The
    /// behavior is undefined unless this iterator refers to an element.
    reference operator*() const;

    /// Return the address of the element this iterator refers to.  The
    /// behavior is undefined unless this iterator refers to an element.
    pointer operator->() const;

    /// Return the address of the leaf this iterator refers to, or 0 for the
    /// end position.  Note that this method is for implementation use.
    Node *node() const;

    /// Return the weight of the element this iterator refers to.  The
    /// behavior is undefined unless this iterator refers to an element.
    bsl::uint32_t weight() const;
};

// FREE OPERATORS

/// Return `true` if the specified `lhs` and `rhs` iterators refer to the
/// same position, and `false` otherwise.  The behavior is undefined unless
/// `lhs` and `rhs` refer to the same tree.
template <class VALUE, class ENTRY1, class ENTRY2>
bool operator==(const WeightedAdaptiveRadixTree_Iterator<VALUE, ENTRY1>& lhs,
                const WeightedAdaptiveRadixTree_Iterator<VALUE, ENTRY2>& rhs);

/// Return `true` if the specified `lhs` and `rhs` iterators do not refer to
/// the same position, and `false` otherwise.  The behavior is undefined
/// unless `lhs` and `rhs` refer to the same tree.
template <class VALUE, class ENTRY1, class ENTRY2>
bool operator!=(const WeightedAdaptiveRadixTree_Iterator<VALUE, ENTRY1>& lhs,
                const WeightedAdaptiveRadixTree_Iterator<VALUE, ENTRY2>& rhs);

                      // ===============================
                      // class WeightedAdaptiveRadixTree
                      // ===============================

/// This class template implements a value-semantic, ordered associative
/// container mapping unique byte-string keys to weighted values of the
/// (template parameter) type `VALUE`, and providing top-k weighted prefix
/// queries.  See {Requirements on `VALUE`}.
template <class VALUE>
class WeightedAdaptiveRadixTree {

    // PRIVATE TYPES
    typedef AdaptiveRadixTree_Imp                        Imp;
    typedef AdaptiveRadixTree_ImpNode                    Node;
    typedef AdaptiveRadixTree_ImpInsertLocation          InsertLocation;
    typedef WeightedAdaptiveRadixTree_Leaf<VALUE>        Leaf;
    typedef WeightedAdaptiveRadixTree_LeafProctor<VALUE> LeafProctor;
    typedef bslmf::MovableRefUtil                        MoveUtil;

  public:
    // PUBLIC TYPES
    typedef bsl::string_view                                key_type;
    typedef VALUE                                           mapped_type;
    typedef bsl::uint32_t                                   weight_type;
    typedef bsl::pair<const bsl::string_view, VALUE>        value_type;
    typedef bsl::size_t                                     size_type;
    typedef bsl::ptrdiff_t                                  difference_type;
    typedef value_type&                                     reference;
    typedef const value_type&                               const_reference;
    typedef value_type                                     *pointer;
    typedef const value_type                               *const_pointer;
    typedef WeightedAdaptiveRadixTree_Iterator<VALUE, value_type>
                                                            iterator;
    typedef WeightedAdaptiveRadixTree_Iterator<VALUE, const value_type>
                                                            const_iterator;
    typedef bsl::allocator<>                                allocator_type;

  private:
    // DATA
    Imp d_imp;  // type-independent tree (owns nodes and leaves)

    // PRIVATE MANIPULATORS

    /// Return the address of a new leaf, allocated from this tree's
    /// allocator, holding the specified `key`, the specified `weight`, and
    /// a copy of the specified `value`.
    Leaf *createLeaf(const bsl::string_view& key,
                     weight_type             weight,
                     const VALUE&            value);

    /// Return the address of a new leaf, allocated from this tree's
    /// allocator, holding the specified `key`, the specified `weight`, and
    /// the specified `value` moved into it.
    Leaf *createLeaf(const bsl::string_view&  key,
                     weight_type              weight,
                     bslmf::MovableRef<VALUE> value);

    /// Link the specified `leaf` into this tree at the specified
    /// `location`, destroying `leaf` if an exception is thrown, and return
    /// an iterator referring to `leaf`.
    iterator linkLeaf(const InsertLocation& location, Leaf *leaf);

  public:
    // TRAITS
    BSLMF_NESTED_TRAIT_DECLARATION(WeightedAdaptiveRadixTree,
                                   bslma::UsesBslmaAllocator);
    BSLMF_NESTED_TRAIT_DECLARATION(WeightedAdaptiveRadixTree,
                                   bslalg::HasStlIterators);

    // CREATORS

    /// Create an empty tree.  Optionally specify an `allocator` (e.g., the
    /// address of a `bslma::Allocator` object) to supply memory; otherwise,
    /// the default allocator is used.
    WeightedAdaptiveRadixTree();
    explicit WeightedAdaptiveRadixTree(const allocator_type& allocator);

    /// Create a tree having the same value as the specified `original`
    /// tree.  Optionally specify an `allocator` (e.g., the address of a
    /// `bslma::Allocator` object) to supply memory; otherwise, the default
    /// allocator is used.
    WeightedAdaptiveRadixTree(
                        const WeightedAdaptiveRadixTree& original,
                        const allocator_type&            allocator =
                                                             allocator_type());

    /// Create a tree having the same value and allocator as the specified
    /// `original` tree by moving (in constant time) the contents of
    /// `original` to the new tree.  `original` is left empty.
    WeightedAdaptiveRadixTree(
                       bslmf::MovableRef<WeightedAdaptiveRadixTree> original)
                                                         BSLS_KEYWORD_NOEXCEPT;

    /// Create a tree having the same value as the specified `original` tree
    /// that uses the specified `allocator` to supply memory.  If
    /// `allocator == original.get_allocator()`, the contents of `original`
    /// are moved (in constant time) and `original` is left empty;
    /// otherwise, each value of `original` is moved into a new element and
    /// `original` is left valid but unspecified.
    WeightedAdaptiveRadixTree(
                       bslmf::MovableRef<WeightedAdaptiveRadixTree> original,
                       const allocator_type&                        allocator);

    /// Destroy this object and each of its elements.
    ~WeightedAdaptiveRadixTree();

    // MANIPULATORS

    /// Assign to this object the value of the specified `rhs` object, and
    /// return a reference providing modifiable access to this object.  If
    /// an exception is thrown, this object is unchanged.
    WeightedAdaptiveRadixTree& operator=(const WeightedAdaptiveRadixTree& rhs);

    /// Assign to this object the value of the specified `rhs` object, and
    /// return a reference providing modifiable access to this object.  If
    /// this object and `rhs` have the same allocator, the contents of `rhs`
    /// are moved (in constant time) and `rhs` is left empty; otherwise, the
    /// values of `rhs` are moved into new elements and `rhs` is left valid
    /// but unspecified.
    WeightedAdaptiveRadixTree& operator=(
                            bslmf::MovableRef<WeightedAdaptiveRadixTree> rhs);

    /// Return an iterator referring to the first element of this tree in
    /// key order, or `end()` if this tree is empty.
    iterator begin();

    /// Remove all elements from this tree.
    void clear();

    /// Return an iterator referring to the past-the-end position of this
    /// tree.
    iterator end();

    /// Remove the element having the specified `key` from this tree, if it
    /// exists, and return 1; otherwise, return 0 with no other effect.
    size_type erase(const bsl::string_view& key);

    /// Remove the element at the specified `position` from this tree, and
    /// return an iterator referring to the element following it (or
    /// `end()`).  The behavior is undefined unless `position` refers to an
    /// element of this tree.
    iterator erase(const_iterator position);
    iterator erase(iterator position);

    /// Return an iterator referring to the element having the specified
    /// `key`, or `end()` if there is no such element.
    iterator find(const bsl::string_view& key);

    /// Insert into this tree an element having the specified `key`, the
    /// specified `weight`, and a copy of the specified `value`, if there is
    /// no element having `key`; otherwise, this method has no effect.
    /// Return a pair whose `first` member refers to the element having
    /// `key`, and whose `second` member is `true` if a new element was
    /// inserted, and `false` otherwise.
    bsl::pair<iterator, bool> insert(const bsl::string_view& key,
                                     weight_type             weight,
                                     const VALUE&            value);

    /// Insert into this tree an element having the specified `key`, the
    /// specified `weight`, and the specified `value` moved into it, if
    /// there is no element having `key`; otherwise, this method has no
    /// effect (and `value` is unchanged).  Return a pair whose `first`
    /// member refers to the element having `key`, and whose `second`
    /// member is `true` if a new element was inserted, and `false`
    /// otherwise.
    bsl::pair<iterator, bool> insert(const bsl::string_view&  key,
                                     weight_type              weight,
                                     bslmf::MovableRef<VALUE> value);

    /// Assign the specified `weight` and a copy of the specified `value` to
    /// the element having the specified `key` if there is one; otherwise,
    /// insert an element having `key`, `weight`, and a copy of `value`.
    /// Return a pair whose `first` member refers to the element having
    /// `key`, and whose `second` member is `true` if a new element was
    /// inserted, and `false` otherwise.  If an exception is thrown while
    /// assigning `value`, the weight is unchanged.
    bsl::pair<iterator, bool> insert_or_assign(const bsl::string_view& key,
                                               weight_type             weight,
                                               const VALUE&            value);

    /// Return an iterator referring to the first element whose key is not
    /// less than the specified `key`, or `end()` if there is none.
    iterator lower_bound(const bsl::string_view& key);

    /// Return a pair of iterators delimiting the (possibly empty) sequence,
    /// in key order, of elements whose keys begin with the specified
    /// `prefix`.  If there is no such element, both iterators are
    /// `lower_bound(prefix)`.
    bsl::pair<iterator, iterator> prefixRange(const bsl::string_view& prefix);

    /// Set the weight of the element at the specified `position` to the
    /// specified `weight`.  The behavior is undefined unless `position`
    /// refers to an element of this tree.  Note that this method does not
    /// throw, and takes time proportional to the depth of the element (and,
    /// when lowering the greatest weight of a subtree, to the fan-out of
    /// the nodes above the element).
    void setWeight(const_iterator position, weight_type weight);

                                  // Aspects

    /// Efficiently exchange the value of this object with the value of the
    /// specified `other` object.  This method does not throw.  The behavior
    /// is undefined unless this object and `other` have the same allocator.
    void swap(WeightedAdaptiveRadixTree& other);

    // ACCESSORS

    /// Return an iterator referring to the first element of this tree in
    /// key order, or `end()` if this tree is empty.
    const_iterator begin() const;

    /// Return an iterator referring to the first element of this tree in
    /// key order, or `cend()` if this tree is empty.
    const_iterator cbegin() const;

    /// Return an iterator referring to the past-the-end position of this
    /// tree.
    const_iterator cend() const;

    /// Return `true` if this tree contains an element having the specified
    /// `key`, and `false` otherwise.
    bool contains(const bsl::string_view& key) const;

    /// Return `true` if this tree has no elements, and `false` otherwise.
    bool empty() const;

    /// Return an iterator referring to the past-the-end position of this
    /// tree.
    const_iterator end() const;

    /// Return an iterator referring to the element having the specified
    /// `key`, or `end()` if there is no such element.
    const_iterator find(const bsl::string_view& key) const;

    /// Return an iterator referring to the first element whose key is not
    /// less than the specified `key`, or `end()` if there is none.
    const_iterator lower_bound(const bsl::string_view& key) const;

    /// Return a pair of iterators delimiting the (possibly empty) sequence,
    /// in key order, of elements whose keys begin with the specified
    /// `prefix`.  If there is no such element, both iterators are
    /// `lower_bound(prefix)`.
    bsl::pair<const_iterator, const_iterator> prefixRange(
                                       const bsl::string_view& prefix) const;

    /// Return the number of elements in this tree.
    size_type size() const;

    /// Load into the specified `result` iterators referring to the
    /// specified `k` elements of greatest weight among the elements of this
    /// tree whose keys begin with the specified `prefix` (or to all of
    /// those elements, if there are fewer than `k`), in order of decreasing
    /// weight and, for equal weights, increasing key.  The previous
    /// contents of `result` are discarded.  Temporary memory is supplied by
    /// the allocator of `result`.  If an exception is thrown, `result` is
    /// unchanged.  Note that an empty `prefix` selects every element.
    void topK(bsl::vector<const_iterator> *result,
              const bsl::string_view&      prefix,
              size_type                    k) const;

                                  // Aspects

    /// Return the allocator used by this tree to supply memory.
    allocator_type get_allocator() const;

    /// Format this object to the specified output `stream` at the (absolute
    /// value of) the optionally specified indentation `level`, and return a
    /// reference to the modifiable `stream`.  Each element is formatted as
    /// a sequence of its key, weight, and value.  If `level` is specified,
    /// optionally specify `spacesPerLevel`, the number of spaces per
    /// indentation level for this and all of its nested objects.  If
    /// `level` is negative, suppress indentation of the first line.  If
    /// `spacesPerLevel` is negative, format the entire output on one line,
    /// suppressing all but the initial indentation (as governed by
    /// `level`).  If `stream` is not valid on entry, this operation has no
    /// effect.
    bsl::ostream& print(bsl::ostream& stream,
                        int           level          = 0,
                        int           spacesPerLevel = 4) const;
};

// FREE OPERATORS

/// Return `true` if the specified `lhs` and `rhs` objects have the same
/// value, and `false` otherwise.  Two `WeightedAdaptiveRadixTree` objects
/// have the same value if they have the same size and, in key order, each
/// element of one has the same key, the same weight, and an equal value to
/// the corresponding element of the other.
template <class VALUE>
bool operator==(const WeightedAdaptiveRadixTree<VALUE>& lhs,
                const WeightedAdaptiveRadixTree<VALUE>& rhs);

/// Return `true` if the specified `lhs` and `rhs` objects do not have the
/// same value, and `false` otherwise.  See `operator==`.
template <class VALUE>
bool operator!=(const WeightedAdaptiveRadixTree<VALUE>& lhs,
                const WeightedAdaptiveRadixTree<VALUE>& rhs);

/// Write the value of the specified `tree` to the specified output `stream`
/// in a single-line format, and return a reference providing modifiable
/// access to `stream`.  If `stream` is not valid on entry, this operation
/// has no effect.  Note that this human-readable format is not fully
/// specified and can change without notice.
template <class VALUE>
bsl::ostream& operator<<(bsl::ostream&                           stream,
                         const WeightedAdaptiveRadixTree<VALUE>& tree);

// FREE FUNCTIONS

/// Exchange the values of the specified `a` and `b` objects.  This function
/// provides the no-throw exception-safety guarantee if the two objects
/// have the same allocator, and the basic guarantee otherwise.
template <class VALUE>
void swap(WeightedAdaptiveRadixTree<VALUE>& a,
          WeightedAdaptiveRadixTree<VALUE>& b);

// ============================================================================
//                             INLINE DEFINITIONS
// ============================================================================

                   // ------------------------------------
                   // class WeightedAdaptiveRadixTree_Leaf
                   // ------------------------------------

// CLASS METHODS
template <class VALUE>
inline
bsl::size_t WeightedAdaptiveRadixTree_Leaf<VALUE>::alignment()
{
    return bsls::AlignmentFromType<WeightedAdaptiveRadixTree_Leaf>::VALUE;
}

template <class VALUE>
WeightedAdaptiveRadixTree_Leaf<VALUE> *
WeightedAdaptiveRadixTree_Leaf<VALUE>::allocate(
                                         const bsl::string_view& key,
                                         bsl::uint32_t           weight,
                                         const allocator_type&   allocator)
{
    void *memory = bslma::AllocatorUtil::allocateBytes(
                                                allocator,
                                                allocationSize(key.size()),
                                                alignment());

    WeightedAdaptiveRadixTree_Leaf *leaf =
                               ::new (memory) WeightedAdaptiveRadixTree_Leaf();
    leaf->d_parent_p = 0;
    leaf->d_slot     = 0;
    leaf->d_type     = AdaptiveRadixTree_ImpNode::e_LEAF;
    leaf->d_weight   = weight;
    if (key.size()) {
        bsl::memcpy(keyData(leaf), key.data(), key.size());
    }
    return leaf;
}

template <class VALUE>
inline
bsl::size_t WeightedAdaptiveRadixTree_Leaf<VALUE>::allocationSize(
                                                         bsl::size_t keyLength)
{
    return sizeof(WeightedAdaptiveRadixTree_Leaf) + keyLength;
}

template <class VALUE>
void WeightedAdaptiveRadixTree_Leaf<VALUE>::destroy(
                                     AdaptiveRadixTree_ImpNode *leaf,
                                     const allocator_type&      allocator)
{
    BSLS_ASSERT_SAFE(leaf);
    BSLS_ASSERT_SAFE(AdaptiveRadixTree_ImpNode::e_LEAF == leaf->d_type);

    WeightedAdaptiveRadixTree_Leaf *p =
                           static_cast<WeightedAdaptiveRadixTree_Leaf *>(leaf);
    const bsl::size_t               n = p->d_value.object().first.size();

    bslma::DestructionUtil::destroy(p->d_value.address());
    bslma::AllocatorUtil::deallocateBytes(allocator,
                                          static_cast<void *>(p),
                                          allocationSize(n),
                                          alignment());
}

template <class VALUE>
inline
bsl::string_view WeightedAdaptiveRadixTree_Leaf<VALUE>::key(
                                         const AdaptiveRadixTree_ImpNode *leaf)
{
    BSLS_ASSERT_SAFE(leaf);

    return static_cast<const WeightedAdaptiveRadixTree_Leaf *>(leaf)->
                                                       d_value.object().first;
}

template <class VALUE>
inline
char *WeightedAdaptiveRadixTree_Leaf<VALUE>::keyData(
                                          WeightedAdaptiveRadixTree_Leaf *leaf)
{
    return reinterpret_cast<char *>(leaf) +
                                        sizeof(WeightedAdaptiveRadixTree_Leaf);
}

                // -------------------------------------------
                // class WeightedAdaptiveRadixTree_LeafProctor
                // -------------------------------------------

// CREATORS
template <class VALUE>
inline
WeightedAdaptiveRadixTree_LeafProctor<VALUE>::
                                         WeightedAdaptiveRadixTree_LeafProctor(
                                          Leaf                    *leaf,
                                          const bsl::allocator<>&  allocator)
: d_leaf_p(leaf)
, d_allocator(allocator)
{
}

template <class VALUE>
inline
WeightedAdaptiveRadixTree_LeafProctor<VALUE>::
                                       ~WeightedAdaptiveRadixTree_LeafProctor()
{
    if (d_leaf_p) {
        Leaf::destroy(d_leaf_p, d_allocator);
    }
}

// MANIPULATORS
template <class VALUE>
inline
void WeightedAdaptiveRadixTree_LeafProctor<VALUE>::release()
{
    d_leaf_p = 0;
}

                  // ----------------------------------------
                  // class WeightedAdaptiveRadixTree_Iterator
                  // ----------------------------------------

// PRIVATE CREATORS
template <class VALUE, class ENTRY>
inline
WeightedAdaptiveRadixTree_Iterator<VALUE, ENTRY>::
               WeightedAdaptiveRadixTree_Iterator(Node *node, const Imp *tree)
: d_node_p(node)
, d_tree_p(tree)
{
}

// CREATORS
template <class VALUE, class ENTRY>
inline
WeightedAdaptiveRadixTree_Iterator<VALUE, ENTRY>::
                                          WeightedAdaptiveRadixTree_Iterator()
: d_node_p(0)
, d_tree_p(0)
{
}

template <class VALUE, class ENTRY>
inline
WeightedAdaptiveRadixTree_Iterator<VALUE, ENTRY>::
                 WeightedAdaptiveRadixTree_Iterator(const NcIterator& original)
: d_node_p(original.d_node_p)
, d_tree_p(original.d_tree_p)
{
}

// MANIPULATORS
template <class VALUE, class ENTRY>
inline
WeightedAdaptiveRadixTree_Iterator<VALUE, ENTRY>&
WeightedAdaptiveRadixTree_Iterator<VALUE, ENTRY>::operator=(
                                                        const NcIterator& rhs)
{
    d_node_p = rhs.d_node_p;
    d_tree_p = rhs.d_tree_p;
    return *this;
}

template <class VALUE, class ENTRY>
inline
WeightedAdaptiveRadixTree_Iterator<VALUE, ENTRY>&
WeightedAdaptiveRadixTree_Iterator<VALUE, ENTRY>::operator++()
{
    BSLS_ASSERT_SAFE(d_node_p);

    d_node_p = AdaptiveRadixTree_ImpNodeUtil::next(d_node_p);
    return *this;
}

template <class VALUE, class ENTRY>
inline
WeightedAdaptiveRadixTree_Iterator<VALUE, ENTRY>&
WeightedAdaptiveRadixTree_Iterator<VALUE, ENTRY>::operator--()
{
    BSLS_ASSERT_SAFE(d_tree_p);

    if (d_node_p) {
        d_node_p = AdaptiveRadixTree_ImpNodeUtil::previous(d_node_p);
    }
    else {
        d_node_p = d_tree_p->last();
    }

    BSLS_ASSERT_SAFE(d_node_p);

    return *this;
}

template <class VALUE, class ENTRY>
inline
WeightedAdaptiveRadixTree_Iterator<VALUE, ENTRY>
WeightedAdaptiveRadixTree_Iterator<VALUE, ENTRY>::operator++(int)
{
    WeightedAdaptiveRadixTree_Iterator result(*this);
    ++*this;
    return result;
}

template <class VALUE, class ENTRY>
inline
WeightedAdaptiveRadixTree_Iterator<VALUE, ENTRY>
WeightedAdaptiveRadixTree_Iterator<VALUE, ENTRY>::operator--(int)
{
    WeightedAdaptiveRadixTree_Iterator result(*this);
    --*this;
    return result;
}

// ACCESSORS
template <class VALUE, class ENTRY>
inline
typename WeightedAdaptiveRadixTree_Iterator<VALUE, ENTRY>::reference
WeightedAdaptiveRadixTree_Iterator<VALUE, ENTRY>::operator*() const
{
    BSLS_ASSERT_SAFE(d_node_p);

    return static_cast<Leaf *>(d_node_p)->d_value.object();
}

template <class VALUE, class ENTRY>
inline
typename WeightedAdaptiveRadixTree_Iterator<VALUE, ENTRY>::pointer
WeightedAdaptiveRadixTree_Iterator<VALUE, ENTRY>::operator->() const
{
    BSLS_ASSERT_SAFE(d_node_p);

    return static_cast<Leaf *>(d_node_p)->d_value.address();
}

template <class VALUE, class ENTRY>
inline
AdaptiveRadixTree_ImpNode *
WeightedAdaptiveRadixTree_Iterator<VALUE, ENTRY>::node() const
{
    return d_node_p;
}

template <class VALUE, class ENTRY>
inline
bsl::uint32_t WeightedAdaptiveRadixTree_Iterator<VALUE, ENTRY>::weight() const
{
    BSLS_ASSERT_SAFE(d_node_p);

    return d_node_p->d_weight;
}

                      // -------------------------------
                      // class WeightedAdaptiveRadixTree
                      // -------------------------------

// PRIVATE MANIPULATORS
template <class VALUE>
typename WeightedAdaptiveRadixTree<VALUE>::Leaf *
WeightedAdaptiveRadixTree<VALUE>::createLeaf(const bsl::string_view& key,
                                             weight_type             weight,
                                             const VALUE&            value)
{
    const allocator_type allocator = get_allocator();

    Leaf *leaf = Leaf::allocate(key, weight, allocator);

    bslma::DeallocateBytesProctor<allocator_type> proctor(
                                         allocator,
                                         leaf,
                                         Leaf::allocationSize(key.size()),
                                         Leaf::alignment());

    const bsl::string_view storedKey(Leaf::keyData(leaf), key.size());

    bslma::ConstructionUtil::construct(leaf->d_value.address(),
                                       allocator,
                                       storedKey,
                                       value);

    proctor.release();
    return leaf;
}

template <class VALUE>
typename WeightedAdaptiveRadixTree<VALUE>::Leaf *
WeightedAdaptiveRadixTree<VALUE>::createLeaf(
                                       const bsl::string_view&  key,
                                       weight_type              weight,
                                       bslmf::MovableRef<VALUE> value)
{
    const allocator_type allocator = get_allocator();

    Leaf *leaf = Leaf::allocate(key, weight, allocator);

    bslma::DeallocateBytesProctor<allocator_type> proctor(
                                         allocator,
                                         leaf,
                                         Leaf::allocationSize(key.size()),
                                         Leaf::alignment());

    const bsl::string_view storedKey(Leaf::keyData(leaf), key.size());

    bslma::ConstructionUtil::construct(leaf->d_value.address(),
                                       allocator,
                                       storedKey,
                                       MoveUtil::move(
                                                   MoveUtil::access(value)));

    proctor.release();
    return leaf;
}

template <class VALUE>
inline
typename WeightedAdaptiveRadixTree<VALUE>::iterator
WeightedAdaptiveRadixTree<VALUE>::linkLeaf(const InsertLocation&  location,
                                           Leaf                  *leaf)
{
    LeafProctor proctor(leaf, get_allocator());

    d_imp.insertWeightedLeaf(location, leaf);

    proctor.release();
    return iterator(leaf, &d_imp);
}

// CREATORS
template <class VALUE>
inline
WeightedAdaptiveRadixTree<VALUE>::WeightedAdaptiveRadixTree()
: d_imp(&Leaf::key, &Leaf::destroy, allocator_type())
{
}

template <class VALUE>
inline
WeightedAdaptiveRadixTree<VALUE>::WeightedAdaptiveRadixTree(
                                               const allocator_type& allocator)
: d_imp(&Leaf::key, &Leaf::destroy, allocator)
{
}

template <class VALUE>
WeightedAdaptiveRadixTree<VALUE>::WeightedAdaptiveRadixTree(
                                    const WeightedAdaptiveRadixTree& original,
                                    const allocator_type&            allocator)
: d_imp(&Leaf::key, &Leaf::destroy, allocator)
{
    // Note that if an exception is thrown, `d_imp` (fully constructed)
    // destroys the elements copied so far.

    for (const_iterator it = original.begin(); it != original.end(); ++it) {
        insert(it->first, it.weight(), it->second);
    }
}

template <class VALUE>
inline
WeightedAdaptiveRadixTree<VALUE>::WeightedAdaptiveRadixTree(
                         bslmf::MovableRef<WeightedAdaptiveRadixTree> original)
                                                          BSLS_KEYWORD_NOEXCEPT
: d_imp(&Leaf::key,
        &Leaf::destroy,
        MoveUtil::access(original).get_allocator())
{
    d_imp.swap(MoveUtil::access(original).d_imp);
}

template <class VALUE>
WeightedAdaptiveRadixTree<VALUE>::WeightedAdaptiveRadixTree(
                        bslmf::MovableRef<WeightedAdaptiveRadixTree> original,
                        const allocator_type&                        allocator)
: d_imp(&Leaf::key, &Leaf::destroy, allocator)
{
    WeightedAdaptiveRadixTree& lvalue = original;

    if (allocator == lvalue.get_allocator()) {
        d_imp.swap(lvalue.d_imp);
    }
    else {
        for (iterator it = lvalue.begin(); it != lvalue.end(); ++it) {
            insert(it->first, it.weight(), MoveUtil::move(it->second));
        }
    }
}

template <class VALUE>
inline
WeightedAdaptiveRadixTree<VALUE>::~WeightedAdaptiveRadixTree()
{
}

// MANIPULATORS
template <class VALUE>
WeightedAdaptiveRadixTree<VALUE>&
WeightedAdaptiveRadixTree<VALUE>::operator=(
                                         const WeightedAdaptiveRadixTree& rhs)
{
    if (this != &rhs) {
        WeightedAdaptiveRadixTree other(rhs, get_allocator());
        swap(other);
    }
    return *this;
}

template <class VALUE>
WeightedAdaptiveRadixTree<VALUE>&
WeightedAdaptiveRadixTree<VALUE>::operator=(
                             bslmf::MovableRef<WeightedAdaptiveRadixTree> rhs)
{
    WeightedAdaptiveRadixTree& lvalue = rhs;

    if (this != &lvalue) {
        WeightedAdaptiveRadixTree other(MoveUtil::move(lvalue),
                                        get_allocator());
        swap(other);
    }
    return *this;
}

template <class VALUE>
inline
typename WeightedAdaptiveRadixTree<VALUE>::iterator
WeightedAdaptiveRadixTree<VALUE>::begin()
{
    return iterator(d_imp.first(), &d_imp);
}

template <class VALUE>
inline
void WeightedAdaptiveRadixTree<VALUE>::clear()
{
    d_imp.clear();
}

template <class VALUE>
inline
typename WeightedAdaptiveRadixTree<VALUE>::iterator
WeightedAdaptiveRadixTree<VALUE>::end()
{
    return iterator(0, &d_imp);
}

template <class VALUE>
typename WeightedAdaptiveRadixTree<VALUE>::size_type
WeightedAdaptiveRadixTree<VALUE>::erase(const bsl::string_view& key)
{
    Node *node = d_imp.find(key);
    if (!node) {
        return 0;                                                     // RETURN
    }
    d_imp.eraseWeightedLeaf(node);
    return 1;
}

template <class VALUE>
typename WeightedAdaptiveRadixTree<VALUE>::iterator
WeightedAdaptiveRadixTree<VALUE>::erase(const_iterator position)
{
    BSLS_ASSERT_SAFE(position.node());
    BSLS_ASSERT_SAFE(position.d_tree_p == &d_imp);

    Node *node = position.node();
    Node *next = AdaptiveRadixTree_ImpNodeUtil::next(node);
    d_imp.eraseWeightedLeaf(node);
    return iterator(next, &d_imp);
}

template <class VALUE>
inline
typename WeightedAdaptiveRadixTree<VALUE>::iterator
WeightedAdaptiveRadixTree<VALUE>::erase(iterator position)
{
    return erase(const_iterator(position));
}

template <class VALUE>
inline
typename WeightedAdaptiveRadixTree<VALUE>::iterator
WeightedAdaptiveRadixTree<VALUE>::find(const bsl::string_view& key)
{
    return iterator(d_imp.find(key), &d_imp);
}

template <class VALUE>
bsl::pair<typename WeightedAdaptiveRadixTree<VALUE>::iterator, bool>
WeightedAdaptiveRadixTree<VALUE>::insert(const bsl::string_view& key,
                                         weight_type             weight,
                                         const VALUE&            value)
{
    InsertLocation  location;
    Node           *node = d_imp.findInsertLocation(&location, key);
    if (node) {
        return bsl::pair<iterator, bool>(iterator(node, &d_imp), false);
                                                                      // RETURN
    }
    return bsl::pair<iterator, bool>(
                         linkLeaf(location, createLeaf(key, weight, value)),
                         true);
}

template <class VALUE>
bsl::pair<typename WeightedAdaptiveRadixTree<VALUE>::iterator, bool>
WeightedAdaptiveRadixTree<VALUE>::insert(const bsl::string_view&  key,
                                         weight_type              weight,
                                         bslmf::MovableRef<VALUE> value)
{
    InsertLocation  location;
    Node           *node = d_imp.findInsertLocation(&location, key);
    if (node) {
        return bsl::pair<iterator, bool>(iterator(node, &d_imp), false);
                                                                      // RETURN
    }
    return bsl::pair<iterator, bool>(
          linkLeaf(location, createLeaf(key, weight, MoveUtil::move(value))),
          true);
}

template <class VALUE>
bsl::pair<typename WeightedAdaptiveRadixTree<VALUE>::iterator, bool>
WeightedAdaptiveRadixTree<VALUE>::insert_or_assign(
                                               const bsl::string_view& key,
                                               weight_type             weight,
                                               const VALUE&            value)
{
    InsertLocation  location;
    Node           *node = d_imp.findInsertLocation(&location, key);
    if (node) {
        static_cast<Leaf *>(node)->d_value.object().second = value;
        d_imp.setLeafWeight(node, weight);
        return bsl::pair<iterator, bool>(iterator(node, &d_imp), false);
                                                                      // RETURN
    }
    return bsl::pair<iterator, bool>(
                         linkLeaf(location, createLeaf(key, weight, value)),
                         true);
}

template <class VALUE>
inline
typename WeightedAdaptiveRadixTree<VALUE>::iterator
WeightedAdaptiveRadixTree<VALUE>::lower_bound(const bsl::string_view& key)
{
    return iterator(d_imp.lowerBound(key), &d_imp);
}

template <class VALUE>
bsl::pair<typename WeightedAdaptiveRadixTree<VALUE>::iterator,
          typename WeightedAdaptiveRadixTree<VALUE>::iterator>
WeightedAdaptiveRadixTree<VALUE>::prefixRange(const bsl::string_view& prefix)
{
    Node *first;
    Node *last;
    d_imp.prefixRange(&first, &last, prefix);
    return bsl::pair<iterator, iterator>(iterator(first, &d_imp),
                                         iterator(last,  &d_imp));
}

template <class VALUE>
inline
void WeightedAdaptiveRadixTree<VALUE>::setWeight(const_iterator position,
                                                 weight_type    weight)
{
    BSLS_ASSERT_SAFE(position.node());
    BSLS_ASSERT_SAFE(position.d_tree_p == &d_imp);

    d_imp.setLeafWeight(position.node(), weight);
}

                                  // Aspects

template <class VALUE>
inline
void WeightedAdaptiveRadixTree<VALUE>::swap(WeightedAdaptiveRadixTree& other)
{
    BSLS_ASSERT_SAFE(get_allocator() == other.get_allocator());

    d_imp.swap(other.d_imp);
}

// ACCESSORS
template <class VALUE>
inline
typename WeightedAdaptiveRadixTree<VALUE>::const_iterator
WeightedAdaptiveRadixTree<VALUE>::begin() const
{
    return const_iterator(d_imp.first(), &d_imp);
}

template <class VALUE>
inline
typename WeightedAdaptiveRadixTree<VALUE>::const_iterator
WeightedAdaptiveRadixTree<VALUE>::cbegin() const
{
    return begin();
}

template <class VALUE>
inline
typename WeightedAdaptiveRadixTree<VALUE>::const_iterator
WeightedAdaptiveRadixTree<VALUE>::cend() const
{
    return end();
}

template <class VALUE>
inline
bool WeightedAdaptiveRadixTree<VALUE>::contains(
                                            const bsl::string_view& key) const
{
    return 0 != d_imp.find(key);
}

template <class VALUE>
inline
bool WeightedAdaptiveRadixTree<VALUE>::empty() const
{
    return 0 == d_imp.size();
}

template <class VALUE>
inline
typename WeightedAdaptiveRadixTree<VALUE>::const_iterator
WeightedAdaptiveRadixTree<VALUE>::end() const
{
    return const_iterator(0, &d_imp);
}

template <class VALUE>
inline
typename WeightedAdaptiveRadixTree<VALUE>::const_iterator
WeightedAdaptiveRadixTree<VALUE>::find(const bsl::string_view& key) const
{
    return const_iterator(d_imp.find(key), &d_imp);
}

template <class VALUE>
inline
typename WeightedAdaptiveRadixTree<VALUE>::const_iterator
WeightedAdaptiveRadixTree<VALUE>::lower_bound(
                                            const bsl::string_view& key) const
{
    return const_iterator(d_imp.lowerBound(key), &d_imp);
}

template <class VALUE>
bsl::pair<typename WeightedAdaptiveRadixTree<VALUE>::const_iterator,
          typename WeightedAdaptiveRadixTree<VALUE>::const_iterator>
WeightedAdaptiveRadixTree<VALUE>::prefixRange(
                                         const bsl::string_view& prefix) const
{
    Node *first;
    Node *last;
    d_imp.prefixRange(&first, &last, prefix);
    return bsl::pair<const_iterator, const_iterator>(
                                               const_iterator(first, &d_imp),
                                               const_iterator(last,  &d_imp));
}

template <class VALUE>
inline
typename WeightedAdaptiveRadixTree<VALUE>::size_type
WeightedAdaptiveRadixTree<VALUE>::size() const
{
    return d_imp.size();
}

template <class VALUE>
void WeightedAdaptiveRadixTree<VALUE>::topK(
                                 bsl::vector<const_iterator> *result,
                                 const bsl::string_view&      prefix,
                                 size_type                    k) const
{
    BSLS_ASSERT(result);

    bsl::vector<Node *> leaves(result->get_allocator());
    d_imp.findTopWeighted(&leaves, prefix, k);

    bsl::vector<const_iterator> iterators(result->get_allocator());
    iterators.reserve(leaves.size());
    for (bsl::size_t i = 0; i < leaves.size(); ++i) {
        iterators.push_back(const_iterator(leaves[i], &d_imp));
    }
    result->swap(iterators);
}

                                  // Aspects

template <class VALUE>
inline
typename WeightedAdaptiveRadixTree<VALUE>::allocator_type
WeightedAdaptiveRadixTree<VALUE>::get_allocator() const
{
    return d_imp.get_allocator();
}

template <class VALUE>
bsl::ostream&
WeightedAdaptiveRadixTree<VALUE>::print(bsl::ostream& stream,
                                        int           level,
                                        int           spacesPerLevel) const
{
    if (stream.bad()) {
        return stream;                                                // RETURN
    }

    bslim::Printer printer(&stream, level, spacesPerLevel);

    printer.start();

    for (const_iterator it = begin(); it != end(); ++it) {
        printer.printIndentation();

        bslim::Printer element(&stream,
                               -(printer.absLevel() + 1),
                               spacesPerLevel);
        element.start();
        element.printValue(it->first);
        element.printValue(it.weight());
        element.printValue(it->second);
        element.end();
    }

    printer.end();

    return stream;
}

}  // close package namespace

// FREE OPERATORS
template <class VALUE, class ENTRY1, class ENTRY2>
inline
bool bdlc::operator==(
                const WeightedAdaptiveRadixTree_Iterator<VALUE, ENTRY1>& lhs,
                const WeightedAdaptiveRadixTree_Iterator<VALUE, ENTRY2>& rhs)
{
    return lhs.node() == rhs.node();
}

template <class VALUE, class ENTRY1, class ENTRY2>
inline
bool bdlc::operator!=(
                const WeightedAdaptiveRadixTree_Iterator<VALUE, ENTRY1>& lhs,
                const WeightedAdaptiveRadixTree_Iterator<VALUE, ENTRY2>& rhs)
{
    return lhs.node() != rhs.node();
}

template <class VALUE>
bool bdlc::operator==(const WeightedAdaptiveRadixTree<VALUE>& lhs,
                      const WeightedAdaptiveRadixTree<VALUE>& rhs)
{
    if (lhs.size() != rhs.size()) {
        return false;                                                 // RETURN
    }

    typedef typename WeightedAdaptiveRadixTree<VALUE>::const_iterator
                                                                ConstIterator;

    ConstIterator l = lhs.begin();
    ConstIterator r = rhs.begin();
    for (; l != lhs.end(); ++l, ++r) {
        if (!(l->first == r->first)
         || l.weight() != r.weight()
         || !(l->second == r->second)) {
            return false;                                             // RETURN
        }
    }
    return true;
}

template <class VALUE>
inline
bool bdlc::operator!=(const WeightedAdaptiveRadixTree<VALUE>& lhs,
                      const WeightedAdaptiveRadixTree<VALUE>& rhs)
{
    return !(lhs == rhs);
}

template <class VALUE>
inline
bsl::ostream& bdlc::operator<<(bsl::ostream&                           stream,
                               const WeightedAdaptiveRadixTree<VALUE>& tree)
{
    return tree.print(stream, 0, -1);
}

// FREE FUNCTIONS
template <class VALUE>
void bdlc::swap(WeightedAdaptiveRadixTree<VALUE>& a,
                WeightedAdaptiveRadixTree<VALUE>& b)
{
    if (a.get_allocator() == b.get_allocator()) {
        a.swap(b);
        return;                                                       // RETURN
    }

    WeightedAdaptiveRadixTree<VALUE> futureA(b, a.get_allocator());
    WeightedAdaptiveRadixTree<VALUE> futureB(a, b.get_allocator());

    futureA.swap(a);
    futureB.swap(b);
}

}  // close enterprise namespace

#endif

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
