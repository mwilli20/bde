// bdlc_adaptiveradixtree.h                                           -*-C++-*-
#ifndef INCLUDED_BDLC_ADAPTIVERADIXTREE
#define INCLUDED_BDLC_ADAPTIVERADIXTREE

#include <bsls_ident.h>
BSLS_IDENT("$Id: $")

//@PURPOSE: Provide an ordered map keyed by byte strings using an ART.
//
//@CLASSES:
//  bdlc::AdaptiveRadixTree: ordered map keyed by byte strings
//
//@SEE_ALSO: bdlc_artkeyutil, bslstl_map
//
//@DESCRIPTION: This component defines a single class template,
// `bdlc::AdaptiveRadixTree`, implementing an ordered associative container
// that maps unique byte-string keys to values of the (template parameter)
// type `VALUE`.  The container is an Adaptive Radix Tree (ART), as described
// in V. Leis, A. Kemper, T. Neumann, "The Adaptive Radix Tree: ARTful
// Indexing for Main-Memory Databases", ICDE 2013: a trie whose inner nodes
// adapt their representation (4, 16, 48, or 256 children) to the number of
// children they have, and in which chains of single-child nodes are
// compressed into a prefix.  Lookup, insertion, and erasure take time
// proportional to the length of the key, independent of the number of
// elements, and the elements can be iterated in key order and queried by key
// range and by key prefix.
//
// An instantiation of `bdlc::AdaptiveRadixTree` is an allocator-aware,
// value-semantic type whose salient attributes are its size (number of
// elements) and the sequence of key-value pairs it contains.  The allocator
// is not a salient attribute.
//
///Keys
///----
// Keys are arbitrary sequences of bytes, passed as `bsl::string_view`; they
// may be empty, may contain embedded null bytes, and may be prefixes of one
// another.  The tree stores a copy of each key; the `first` member of each
// element (`value_type`) is a `bsl::string_view` referring to that copy, and
// remains valid until the element is erased.  Keys are ordered
// lexicographically, comparing bytes as `unsigned char` (the order of
// `bsl::string_view::compare`, and so of `bsl::map<bsl::string, VALUE>`); a
// key sorts before every key of which it is a proper prefix.  To use numeric
// (or composite) keys, encode them with `bdlc::ArtKeyUtil` (see
// `bdlc_artkeyutil`), whose encodings preserve numeric order.
//
///Implementation Notes
///--------------------
// This implementation follows the paper with these choices:
//
// * *Hybrid path compression*: each inner node stores the length of its
//   compressed path and up to its first 8 bytes.  Lookups skip the bytes not
//   stored and verify them against the full key stored in the leaf.
// * *Lazy expansion*: a leaf hangs directly from the inner node in which its
//   key first differs from all other keys.
// * *Keys that are prefixes of other keys*: rather than reserving a
//   terminator byte (which would forbid that byte in keys), each inner node
//   has a slot for the leaf whose key ends at that node.
// * *Node16 search* uses SSE2 instructions where available, and a portable
//   loop otherwise.
// * Every node records its parent, so iteration needs no stack and
//   iterators are a pair of pointers.
//
// The type-independent algorithms are implemented in the private component
// `bdlc_adaptiveradixtree_imp`.
//
///Requirements on `VALUE`
///-----------------------
// `VALUE` must be copy-constructible (or move-constructible, for the methods
// taking a `bslmf::MovableRef<VALUE>`).  `operator[]` additionally requires
// `VALUE` to be default-constructible, `insert_or_assign` requires it to be
// copy-assignable, `operator==` requires `VALUE` to be equality-comparable,
// and `print` and `operator<<` require `VALUE` to be streamable.  If `VALUE`
// is allocator-aware, each element is constructed with the allocator of the
// container.
//
///Iterator, Pointer, and Reference Invalidation
///---------------------------------------------
// Elements never move in memory: inserting an element invalidates no
// iterators, pointers, or references, and erasing an element invalidates
// only those referring to the erased element.  `clear`, assignment, and
// destruction invalidate all of them; `swap` exchanges them along with the
// elements.
//
///Exception Safety
///----------------
// `bdlc::AdaptiveRadixTree` is exception neutral.  Single-element insertion
// (`insert`, `operator[]`, `insert_or_assign` when inserting) provides the
// strong guarantee.  Erasure does not throw (a node that would be shrunk to
// a smaller representation is kept as-is if memory for the smaller node
// cannot be obtained).  Copy assignment provides the strong guarantee;
// range insertion provides the basic guarantee.
//
///Interface Differences with `bsl::map`
///-------------------------------------
// `bdlc::AdaptiveRadixTree<VALUE>` resembles
// `bsl::map<bsl::string_view, VALUE>`, except that:
//
// * The key is copied into the tree, so the `bsl::string_view` passed to
//   modifiers need not outlive the call.
// * There is no comparator; the order is fixed (see {Keys}).
// * `emplace` and the hinted `insert` overloads are not provided;
//   `insert(key, value)` takes the key and value separately.
// * `prefixRange` and `erasePrefix` operate on all keys having a prefix.
// * The allocator follows the bsl-AA model (`bsl::allocator<>`).
//
///Performance
///-----------
// Test case -1 of the test driver compares `bdlc::AdaptiveRadixTree<int>`
// with `bsl::map<bsl::string, int>` and `bsl::unordered_map<bsl::string,
// int>` for `n` keys of three kinds: "int" (random 64-bit integers encoded
// with `bdlc::ArtKeyUtil`, 8 bytes), "string" (26 random lowercase letters),
// and "url" (a common 35-byte prefix, a random number of up to 11 digits, and
// a common suffix).  The following times were measured with `-O2` on an
// ARM64 (Qualcomm, `aarch64`) machine running Linux under WSL2.  Times are in
// nanoseconds per element: "insert" builds the container one key at a time,
// "hit" and "miss" look up present (in random order) and absent keys,
// "iter" iterates, and "erase" erases every key one at a time; "bytes" is
// the memory allocated per element, including the keys:
// ```
//  n = 1,000,000   insert    hit   miss   iter  erase  bytes
//  -------------   ------  -----  -----  -----  -----  -----
//  int     ART        355    167    106    206    413     74
//          map       1106   1047   1024    189   1280     81
//          umap       366    351    104     66    452     90
//  string  ART        542    327    169    186    801    116
//          map       1838   1820   1652    190   1926    108
//          umap       754    534    337     83    874    117
//  url     ART        476    787    389    226    783    142
//          map       1977   1989   1803    167   2194    135
//          umap       644    567    362     87    898    145
//
//  n = 10,000      insert    hit   miss   iter  erase  bytes
//  -------------   ------  -----  -----  -----  -----  -----
//  int     ART         96     19     13     23     60     72
//          map        374    156    146     34    287     81
//          umap       137     43     29      5    107    100
//  string  ART        104     54     42     20    100    105
//          map        406    175    186     36    334    108
//          umap       205     60     48      8    161    127
//  url     ART        175     94     71     25    152    142
//          map        443    204    211     38    398    136
//          umap       207     64     45      8    176    155
// ```
// At 100 keys the ratios are similar to those at 10,000 (for example,
// "string" lookups take 18 ns with the tree, 47 ns with `bsl::map`, and 47
// ns with `bsl::unordered_map`).
//
// A separate program, built the same way, compared the tree with
// `bdlc::FlatHashMap<bsl::string, int>` and
// `bdlc::SortedVectorMap<bsl::string, int>` (which this component cannot
// include, being at a lower level).  At
// 1,000,000 "string" keys, `bdlc::FlatHashMap` took 550 ns per insertion, 428
// ns per hit, 74 ns per miss, 5 ns per element to iterate, and 147 bytes per
// element; `bdlc::SortedVectorMap` took 1135 ns per hit and 1086 ns per miss
// (83 bytes per element).  At 10,000 keys, the tree and `bdlc::FlatHashMap`
// performed lookups at about the same speed (54 to 58 ns per hit for
// "string" keys), and at 100 keys the tree was about twice as fast (18 ns
// against 41 ns).
//
// In summary, compared with `bsl::map<bsl::string, VALUE>`, the tree inserts,
// finds, and erases 2.5 to 10 times faster, iterates at about the same speed,
// and uses about the same memory.  Compared with the hash maps, it is as fast
// or faster for insertion and erasure, and for lookup of short or random keys
// at all sizes, but slower to look up keys that share long prefixes in large
// trees (the "url" rows: each byte of the distinguishing digits is a level of
// the tree, and so a cache miss), and much slower to iterate.  Prefer
// `bdlc::AdaptiveRadixTree` to `bsl::map` for string-keyed ordered maps, and
// to a hash map when ordered iteration, range queries (`lower_bound`,
// `upper_bound`), or prefix queries (`prefixRange`, `erasePrefix`) are
// needed, or when keys are short or random.  Prefer a hash map for lookups
// alone, in particular of long keys sharing long prefixes, and when
// iteration speed matters.
//
// Allocating inner nodes from per-node-type pools (`bdlma::Pool`) was
// measured and gave no consistent gain (insertion times varied within the
// run-to-run noise of about 20%), so the tree allocates each node and leaf
// directly from its allocator.  Clients that insert and erase heavily may
// supply a pooling allocator (e.g., `bdlma::MultipoolAllocator`).
//
///Usage
///-----
// In this section we show intended use of this component.
//
///Example 1: An Index of Words
/// - - - - - - - - - - - - - -
// Suppose we want to count occurrences of words, and later find all words
// starting with a given prefix, in alphabetical order.
//
// First, we create a tree mapping words to counts:
// ```
// bslma::TestAllocator oa("object", veryVeryVeryVerbose);
//
// bdlc::AdaptiveRadixTree<int> counts(&oa);
// ```
// Then, we count the words of a text:
// ```
// const char *text[] = { "the", "theme", "then", "there", "the", "art",
//                        "artful", "tree", "the", "then" };
// const int   numWords = static_cast<int>(sizeof text / sizeof *text);
//
// for (int i = 0; i < numWords; ++i) {
//     ++counts[text[i]];
// }
//
// assert(7 == counts.size());
// assert(3 == counts["the"]);
// assert(2 == counts["then"]);
// ```
// Next, we visit the words beginning with "the", which are presented in
// lexicographic order (note that "the" itself comes first):
// ```
// typedef bdlc::AdaptiveRadixTree<int>::const_iterator ConstIterator;
//
// bsl::pair<ConstIterator, ConstIterator> range = counts.prefixRange("the");
//
// const char *expected[] = { "the", "theme", "then", "there" };
// int         n          = 0;
// for (ConstIterator it = range.first; it != range.second; ++it, ++n) {
//     assert(expected[n] == it->first);
// }
// assert(4 == n);
// ```
// Then, we find the first word not less than "b":
// ```
// ConstIterator it = counts.lower_bound("b");
// assert("the" == it->first);
// ```
// Finally, we remove all the words starting with "art":
// ```
// assert(2 == counts.erasePrefix("art"));
// assert(5 == counts.size());
// assert(counts.end() == counts.find("artful"));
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
#include <bslma_destructorguard.h>
#include <bslma_usesbslmaallocator.h>

#include <bslmf_movableref.h>
#include <bslmf_nestedtraitdeclaration.h>
#include <bslmf_removeconst.h>

#include <bsls_alignmentfromtype.h>
#include <bsls_assert.h>
#include <bsls_keyword.h>
#include <bsls_libraryfeatures.h>
#include <bsls_objectbuffer.h>

#include <bslstl_stdexceptutil.h>

#include <bsl_cstddef.h>
#include <bsl_cstring.h>
#include <bsl_iterator.h>
#include <bsl_new.h>
#include <bsl_ostream.h>
#include <bsl_string_view.h>
#include <bsl_utility.h>

#if defined(BSLS_LIBRARYFEATURES_HAS_CPP11_PAIR_PIECEWISE_CONSTRUCTOR)
#include <bsl_tuple.h>
#endif

namespace BloombergLP {
namespace bdlc {

// FORWARD DECLARATIONS
template <class VALUE>
class AdaptiveRadixTree;

                       // ============================
                       // class AdaptiveRadixTree_Leaf
                       // ============================

/// This `struct` template is the leaf of an `AdaptiveRadixTree<VALUE>`.  A
/// leaf is allocated as a single block holding this object followed by the
/// bytes of its key, to which the `first` member of the element refers.
template <class VALUE>
struct AdaptiveRadixTree_Leaf : AdaptiveRadixTree_ImpNode {

    // PUBLIC TYPES
    typedef bsl::pair<const bsl::string_view, VALUE> ValueType;
    typedef bsl::allocator<>                         allocator_type;

    // PUBLIC DATA
    bsls::ObjectBuffer<ValueType> d_value;  // the element (key and value)

    // CLASS METHODS

    /// Return the alignment of the block holding a leaf.
    static bsl::size_t alignment();

    /// Return the address of a newly allocated leaf, obtained from the
    /// specified `allocator`, holding a copy of the specified `key` but
    /// whose element (`d_value`) is not yet constructed.
    static AdaptiveRadixTree_Leaf *allocate(
                                     const bsl::string_view& key,
                                     const allocator_type&   allocator);

    /// Return the number of bytes of the block holding a leaf having a key
    /// of the specified `keyLength`.
    static bsl::size_t allocationSize(bsl::size_t keyLength);

    /// Destroy the element of the specified `leaf` and return the memory of
    /// `leaf` to the specified `allocator`.  The behavior is undefined
    /// unless `leaf` is the address of an `AdaptiveRadixTree_Leaf<VALUE>`
    /// whose element is constructed, allocated from `allocator`.
    static void destroy(AdaptiveRadixTree_ImpNode *leaf,
                        const allocator_type&      allocator);

    /// Return the key of the specified `leaf`.  The behavior is undefined
    /// unless `leaf` is the address of an `AdaptiveRadixTree_Leaf<VALUE>`
    /// whose element is constructed.
    static bsl::string_view key(const AdaptiveRadixTree_ImpNode *leaf);

    /// Return the address of the copy of the key held by the specified
    /// `leaf`.
    static char *keyData(AdaptiveRadixTree_Leaf *leaf);

};

                    // ===================================
                    // class AdaptiveRadixTree_LeafProctor
                    // ===================================

/// This class template implements a proctor that, unless released, destroys
/// a fully constructed `AdaptiveRadixTree_Leaf<VALUE>` upon its own
/// destruction.
template <class VALUE>
class AdaptiveRadixTree_LeafProctor {

    // PRIVATE TYPES
    typedef AdaptiveRadixTree_Leaf<VALUE> Leaf;

    // DATA
    Leaf             *d_leaf_p;     // managed leaf, or 0 if released
    bsl::allocator<>  d_allocator;  // allocator of the managed leaf

  private:
    // NOT IMPLEMENTED
    AdaptiveRadixTree_LeafProctor(const AdaptiveRadixTree_LeafProctor&);
    AdaptiveRadixTree_LeafProctor& operator=(
                                         const AdaptiveRadixTree_LeafProctor&);

  public:
    // CREATORS

    /// Create a proctor managing the specified `leaf`, allocated from the
    /// specified `allocator`.
    AdaptiveRadixTree_LeafProctor(Leaf                    *leaf,
                                  const bsl::allocator<>&  allocator);

    /// Destroy the managed leaf, if any, and this proctor.
    ~AdaptiveRadixTree_LeafProctor();

    // MANIPULATORS

    /// Release the managed leaf from management by this proctor.
    void release();
};

                      // ================================
                      // class AdaptiveRadixTree_Iterator
                      // ================================

/// This class template implements a bidirectional iterator over the
/// elements of an `AdaptiveRadixTree<VALUE>`.  The (template parameter)
/// `ENTRY` is the element type, `const`-qualified for a constant iterator.
template <class VALUE, class ENTRY>
class AdaptiveRadixTree_Iterator {

    // PRIVATE TYPES
    typedef AdaptiveRadixTree_ImpNode                          Node;
    typedef AdaptiveRadixTree_Imp                              Imp;
    typedef AdaptiveRadixTree_Leaf<VALUE>                      Leaf;
    typedef typename bsl::remove_const<ENTRY>::type            NcEntry;
    typedef AdaptiveRadixTree_Iterator<VALUE, NcEntry>         NcIterator;

    // DATA
    Node      *d_node_p;  // current leaf, or 0 for the end position
    const Imp *d_tree_p;  // tree iterated over, or 0 if default-constructed

    // FRIENDS
    template <class OTHER_VALUE, class OTHER_ENTRY>
    friend class AdaptiveRadixTree_Iterator;

    friend class AdaptiveRadixTree<VALUE>;

    // PRIVATE CREATORS

    /// Create an iterator referring to the specified `node` (or to the end
    /// position, if `node` is 0) of the specified `tree`.
    AdaptiveRadixTree_Iterator(Node *node, const Imp *tree);

  public:
    // PUBLIC TYPES
    typedef bsl::bidirectional_iterator_tag iterator_category;
    typedef NcEntry                         value_type;
    typedef bsl::ptrdiff_t                  difference_type;
    typedef ENTRY                          *pointer;
    typedef ENTRY&                          reference;

    // CREATORS

    /// Create a singular iterator (one that does not refer to any tree).
    AdaptiveRadixTree_Iterator();

    /// Create an iterator referring to the same position as the specified
    /// `original` iterator.  Note that this constructor is the copy
    /// constructor when `ENTRY` is not `const`, and otherwise converts a
    /// modifiable iterator to a constant iterator.
    AdaptiveRadixTree_Iterator(const NcIterator& original);         // IMPLICIT

    // MANIPULATORS

    /// Make this iterator refer to the same position as the specified `rhs`
    /// iterator, and return a reference providing modifiable access to this
    /// iterator.
    AdaptiveRadixTree_Iterator& operator=(const NcIterator& rhs);

    /// Advance this iterator to the next element in key order (or to the
    /// end position), and return a reference providing modifiable access
    /// to this iterator.  The behavior is undefined unless this iterator
    /// refers to an element.
    AdaptiveRadixTree_Iterator& operator++();

    /// Move this iterator to the previous element in key order, and return
    /// a reference providing modifiable access to this iterator.  The
    /// behavior is undefined unless this iterator refers to an element
    /// other than the first, or to the end position of a non-empty tree.
    AdaptiveRadixTree_Iterator& operator--();

    /// Advance this iterator as by `operator++`, and return its value
    /// before the call.
    AdaptiveRadixTree_Iterator operator++(int);

    /// Move this iterator as by `operator--`, and return its value before
    /// the call.
    AdaptiveRadixTree_Iterator operator--(int);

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
};

// FREE OPERATORS

/// Return `true` if the specified `lhs` and `rhs` iterators refer to the
/// same position, and `false` otherwise.  The behavior is undefined unless
/// `lhs` and `rhs` refer to the same tree.
template <class VALUE, class ENTRY1, class ENTRY2>
bool operator==(const AdaptiveRadixTree_Iterator<VALUE, ENTRY1>& lhs,
                const AdaptiveRadixTree_Iterator<VALUE, ENTRY2>& rhs);

/// Return `true` if the specified `lhs` and `rhs` iterators do not refer to
/// the same position, and `false` otherwise.  The behavior is undefined
/// unless `lhs` and `rhs` refer to the same tree.
template <class VALUE, class ENTRY1, class ENTRY2>
bool operator!=(const AdaptiveRadixTree_Iterator<VALUE, ENTRY1>& lhs,
                const AdaptiveRadixTree_Iterator<VALUE, ENTRY2>& rhs);

                          // =======================
                          // class AdaptiveRadixTree
                          // =======================

/// This class template implements a value-semantic, ordered associative
/// container mapping unique byte-string keys to values of the (template
/// parameter) type `VALUE`, using an adaptive radix tree.  See
/// {Requirements on `VALUE`}.
template <class VALUE>
class AdaptiveRadixTree {

    // PRIVATE TYPES
    typedef AdaptiveRadixTree_Imp                Imp;
    typedef AdaptiveRadixTree_ImpNode            Node;
    typedef AdaptiveRadixTree_ImpInsertLocation  InsertLocation;
    typedef AdaptiveRadixTree_Leaf<VALUE>        Leaf;
    typedef AdaptiveRadixTree_LeafProctor<VALUE> LeafProctor;
    typedef bslmf::MovableRefUtil                MoveUtil;

  public:
    // PUBLIC TYPES
    typedef bsl::string_view                                key_type;
    typedef VALUE                                           mapped_type;
    typedef bsl::pair<const bsl::string_view, VALUE>        value_type;
    typedef bsl::size_t                                     size_type;
    typedef bsl::ptrdiff_t                                  difference_type;
    typedef value_type&                                     reference;
    typedef const value_type&                               const_reference;
    typedef value_type                                     *pointer;
    typedef const value_type                               *const_pointer;
    typedef AdaptiveRadixTree_Iterator<VALUE, value_type>   iterator;
    typedef AdaptiveRadixTree_Iterator<VALUE, const value_type>
                                                            const_iterator;
    typedef bsl::reverse_iterator<iterator>                 reverse_iterator;
    typedef bsl::reverse_iterator<const_iterator>
                                                       const_reverse_iterator;
    typedef bsl::allocator<>                                allocator_type;

  private:
    // DATA
    Imp d_imp;  // type-independent tree (owns nodes and leaves)

    // PRIVATE CLASS METHODS

    /// Return a reference offering modifiable access to the value of the
    /// element at the specified `node`.
    static VALUE& valueOf(Node *node);

    // PRIVATE MANIPULATORS

    /// Return the address of a new leaf, allocated from this tree's
    /// allocator, holding the specified `key` and a default-constructed
    /// `VALUE`.
    Leaf *createLeaf(const bsl::string_view& key);

    /// Return the address of a new leaf, allocated from this tree's
    /// allocator, holding the specified `key` and a copy of the specified
    /// `value`.
    Leaf *createLeaf(const bsl::string_view& key, const VALUE& value);

    /// Return the address of a new leaf, allocated from this tree's
    /// allocator, holding the specified `key` and the specified `value`
    /// moved into it.
    Leaf *createLeaf(const bsl::string_view&  key,
                     bslmf::MovableRef<VALUE> value);

    /// Link the specified `leaf` into this tree at the specified
    /// `location`, destroying `leaf` if an exception is thrown, and return
    /// an iterator referring to `leaf`.
    iterator linkLeaf(const InsertLocation& location, Leaf *leaf);

  public:
    // TRAITS
    BSLMF_NESTED_TRAIT_DECLARATION(AdaptiveRadixTree,
                                   bslma::UsesBslmaAllocator);
    BSLMF_NESTED_TRAIT_DECLARATION(AdaptiveRadixTree,
                                   bslalg::HasStlIterators);

    // CREATORS

    /// Create an empty tree.  Optionally specify an `allocator` (e.g., the
    /// address of a `bslma::Allocator` object) to supply memory; otherwise,
    /// the default allocator is used.
    AdaptiveRadixTree();
    explicit AdaptiveRadixTree(const allocator_type& allocator);

    /// Create a tree having the same value as the specified `original`
    /// tree.  Optionally specify an `allocator` (e.g., the address of a
    /// `bslma::Allocator` object) to supply memory; otherwise, the default
    /// allocator is used.
    AdaptiveRadixTree(const AdaptiveRadixTree& original,
                      const allocator_type&    allocator = allocator_type());

    /// Create a tree having the same value and allocator as the specified
    /// `original` tree by moving (in constant time) the contents of
    /// `original` to the new tree.  `original` is left empty.
    AdaptiveRadixTree(bslmf::MovableRef<AdaptiveRadixTree> original)
                                                         BSLS_KEYWORD_NOEXCEPT;

    /// Create a tree having the same value as the specified `original` tree
    /// that uses the specified `allocator` to supply memory.  If
    /// `allocator == original.get_allocator()`, the contents of `original`
    /// are moved (in constant time) and `original` is left empty;
    /// otherwise, each value of `original` is moved into a new element and
    /// `original` is left valid but unspecified.
    AdaptiveRadixTree(bslmf::MovableRef<AdaptiveRadixTree> original,
                      const allocator_type&                allocator);

    /// Destroy this object and each of its elements.
    ~AdaptiveRadixTree();

    // MANIPULATORS

    /// Assign to this object the value of the specified `rhs` object, and
    /// return a reference providing modifiable access to this object.  If
    /// an exception is thrown, this object is unchanged.
    AdaptiveRadixTree& operator=(const AdaptiveRadixTree& rhs);

    /// Assign to this object the value of the specified `rhs` object, and
    /// return a reference providing modifiable access to this object.  If
    /// this object and `rhs` have the same allocator, the contents of `rhs`
    /// are moved (in constant time) and `rhs` is left empty; otherwise, the
    /// values of `rhs` are moved into new elements and `rhs` is left valid
    /// but unspecified.
    AdaptiveRadixTree& operator=(bslmf::MovableRef<AdaptiveRadixTree> rhs);

    /// Return a reference providing modifiable access to the value of the
    /// element having the specified `key`, first inserting an element
    /// having `key` and a default-constructed `VALUE` if there is no such
    /// element.
    VALUE& operator[](const bsl::string_view& key);

    /// Return a reference providing modifiable access to the value of the
    /// element having the specified `key`.  Throw `std::out_of_range` if
    /// there is no such element.
    VALUE& at(const bsl::string_view& key);

    /// Return an iterator referring to the first element of this tree in
    /// key order, or `end()` if this tree is empty.
    iterator begin();

    /// Remove all elements from this tree.
    void clear();

    /// Return an iterator referring to the past-the-end position of this
    /// tree.
    iterator end();

    /// Return a pair of iterators delimiting the (empty or single-element)
    /// sequence of elements having the specified `key`.
    bsl::pair<iterator, iterator> equal_range(const bsl::string_view& key);

    /// Remove the element having the specified `key` from this tree, if it
    /// exists, and return 1; otherwise, return 0 with no other effect.
    size_type erase(const bsl::string_view& key);

    /// Remove the element at the specified `position` from this tree, and
    /// return an iterator referring to the element following it (or
    /// `end()`).  The behavior is undefined unless `position` refers to an
    /// element of this tree.
    iterator erase(const_iterator position);
    iterator erase(iterator position);

    /// Remove the elements from the specified `first` position up to, but
    /// not including, the specified `last` position, and return `last`.
    /// The behavior is undefined unless `first` and `last` are positions in
    /// this tree and `first` is not after `last`.
    iterator erase(const_iterator first, const_iterator last);

    /// Remove all elements whose keys begin with the specified `prefix`
    /// from this tree, and return the number of elements removed.  Note
    /// that an empty `prefix` removes all elements.
    size_type erasePrefix(const bsl::string_view& prefix);

    /// Return an iterator referring to the element having the specified
    /// `key`, or `end()` if there is no such element.
    iterator find(const bsl::string_view& key);

    /// Insert into this tree an element having the specified `key` and a
    /// copy of the specified `value`, if there is no element having `key`;
    /// otherwise, this method has no effect.  Return a pair whose `first`
    /// member refers to the element having `key`, and whose `second` member
    /// is `true` if a new element was inserted, and `false` otherwise.
    bsl::pair<iterator, bool> insert(const bsl::string_view& key,
                                     const VALUE&            value);

    /// Insert into this tree an element having the specified `key` and the
    /// specified `value` moved into it, if there is no element having
    /// `key`; otherwise, this method has no effect (and `value` is
    /// unchanged).  Return a pair whose `first` member refers to the
    /// element having `key`, and whose `second` member is `true` if a new
    /// element was inserted, and `false` otherwise.
    bsl::pair<iterator, bool> insert(const bsl::string_view&  key,
                                     bslmf::MovableRef<VALUE> value);

    /// Insert into this tree an element for each element of the input
    /// iterator range specified by `first` through `last` (including
    /// `first`, excluding `last`) whose key is not already present.  Each
    /// element `e` of the range must provide `e.first`, convertible to
    /// `bsl::string_view`, and `e.second`, convertible to `VALUE`.  The
    /// behavior is undefined unless `first` and `last` refer to a valid
    /// range.  Note that if a key appears more than once in the range,
    /// only its first occurrence is inserted.
    template <class INPUT_ITERATOR>
    void insert(INPUT_ITERATOR first, INPUT_ITERATOR last);

    /// Assign a copy of the specified `value` to the element having the
    /// specified `key` if there is one; otherwise, insert an element having
    /// `key` and a copy of `value`.  Return a pair whose `first` member
    /// refers to the element having `key`, and whose `second` member is
    /// `true` if a new element was inserted, and `false` otherwise.
    bsl::pair<iterator, bool> insert_or_assign(const bsl::string_view& key,
                                               const VALUE&            value);

    /// Return an iterator referring to the first element whose key is not
    /// less than the specified `key`, or `end()` if there is none.
    iterator lower_bound(const bsl::string_view& key);

    /// Return a pair of iterators delimiting the (possibly empty) sequence
    /// of elements whose keys begin with the specified `prefix`.  If there
    /// is no such element, both iterators are `lower_bound(prefix)`.
    bsl::pair<iterator, iterator> prefixRange(const bsl::string_view& prefix);

    /// Return a reverse iterator referring to the last element of this
    /// tree in key order, or `rend()` if this tree is empty.
    reverse_iterator rbegin();

    /// Return a reverse iterator referring to the position before the
    /// first element of this tree.
    reverse_iterator rend();

    /// Return an iterator referring to the first element whose key is
    /// greater than the specified `key`, or `end()` if there is none.
    iterator upper_bound(const bsl::string_view& key);

                                  // Aspects

    /// Efficiently exchange the value of this object with the value of the
    /// specified `other` object.  This method does not throw.  The behavior
    /// is undefined unless this object and `other` have the same allocator.
    void swap(AdaptiveRadixTree& other);

    // ACCESSORS

    /// Return a reference providing non-modifiable access to the value of
    /// the element having the specified `key`.  Throw `std::out_of_range`
    /// if there is no such element.
    const VALUE& at(const bsl::string_view& key) const;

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

    /// Return the number of elements having the specified `key` (0 or 1).
    size_type count(const bsl::string_view& key) const;

    /// Return a reverse iterator referring to the last element of this
    /// tree in key order, or `crend()` if this tree is empty.
    const_reverse_iterator crbegin() const;

    /// Return a reverse iterator referring to the position before the
    /// first element of this tree.
    const_reverse_iterator crend() const;

    /// Return `true` if this tree has no elements, and `false` otherwise.
    bool empty() const;

    /// Return an iterator referring to the past-the-end position of this
    /// tree.
    const_iterator end() const;

    /// Return a pair of iterators delimiting the (empty or single-element)
    /// sequence of elements having the specified `key`.
    bsl::pair<const_iterator, const_iterator> equal_range(
                                          const bsl::string_view& key) const;

    /// Return an iterator referring to the element having the specified
    /// `key`, or `end()` if there is no such element.
    const_iterator find(const bsl::string_view& key) const;

    /// Return an iterator referring to the first element whose key is not
    /// less than the specified `key`, or `end()` if there is none.
    const_iterator lower_bound(const bsl::string_view& key) const;

    /// Return a pair of iterators delimiting the (possibly empty) sequence
    /// of elements whose keys begin with the specified `prefix`.  If there
    /// is no such element, both iterators are `lower_bound(prefix)`.
    bsl::pair<const_iterator, const_iterator> prefixRange(
                                       const bsl::string_view& prefix) const;

    /// Return a reverse iterator referring to the last element of this
    /// tree in key order, or `rend()` if this tree is empty.
    const_reverse_iterator rbegin() const;

    /// Return a reverse iterator referring to the position before the
    /// first element of this tree.
    const_reverse_iterator rend() const;

    /// Return the number of elements in this tree.
    size_type size() const;

    /// Return an iterator referring to the first element whose key is
    /// greater than the specified `key`, or `end()` if there is none.
    const_iterator upper_bound(const bsl::string_view& key) const;

                                  // Aspects

    /// Return the allocator used by this tree to supply memory.
    allocator_type get_allocator() const;

    /// Format this object to the specified output `stream` at the (absolute
    /// value of) the optionally specified indentation `level`, and return a
    /// reference to the modifiable `stream`.  If `level` is specified,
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
/// value, and `false` otherwise.  Two `AdaptiveRadixTree` objects have the
/// same value if they have the same size and, in key order, each element of
/// one has the same key and an equal value to the corresponding element of
/// the other.
template <class VALUE>
bool operator==(const AdaptiveRadixTree<VALUE>& lhs,
                const AdaptiveRadixTree<VALUE>& rhs);

/// Return `true` if the specified `lhs` and `rhs` objects do not have the
/// same value, and `false` otherwise.  See `operator==`.
template <class VALUE>
bool operator!=(const AdaptiveRadixTree<VALUE>& lhs,
                const AdaptiveRadixTree<VALUE>& rhs);

/// Write the value of the specified `tree` to the specified output `stream`
/// in a single-line format, and return a reference providing modifiable
/// access to `stream`.  If `stream` is not valid on entry, this operation
/// has no effect.  Note that this human-readable format is not fully
/// specified and can change without notice.
template <class VALUE>
bsl::ostream& operator<<(bsl::ostream&                   stream,
                         const AdaptiveRadixTree<VALUE>& tree);

// FREE FUNCTIONS

/// Exchange the values of the specified `a` and `b` objects.  This function
/// provides the no-throw exception-safety guarantee if the two objects
/// have the same allocator, and the basic guarantee otherwise.
template <class VALUE>
void swap(AdaptiveRadixTree<VALUE>& a, AdaptiveRadixTree<VALUE>& b);

// ============================================================================
//                             INLINE DEFINITIONS
// ============================================================================

                       // ----------------------------
                       // class AdaptiveRadixTree_Leaf
                       // ----------------------------

// CLASS METHODS

template <class VALUE>
inline
bsl::size_t AdaptiveRadixTree_Leaf<VALUE>::alignment()
{
    return bsls::AlignmentFromType<AdaptiveRadixTree_Leaf>::VALUE;
}

template <class VALUE>
AdaptiveRadixTree_Leaf<VALUE> *AdaptiveRadixTree_Leaf<VALUE>::allocate(
                                     const bsl::string_view& key,
                                     const allocator_type&   allocator)
{
    void *memory = bslma::AllocatorUtil::allocateBytes(
                                                allocator,
                                                allocationSize(key.size()),
                                                alignment());

    AdaptiveRadixTree_Leaf *leaf =
                    ::new (memory) AdaptiveRadixTree_Leaf();
    leaf->d_parent_p = 0;
    leaf->d_slot     = 0;
    leaf->d_type     = AdaptiveRadixTree_ImpNode::e_LEAF;
    if (key.size()) {
        bsl::memcpy(keyData(leaf), key.data(), key.size());
    }
    return leaf;
}

template <class VALUE>
inline
bsl::size_t AdaptiveRadixTree_Leaf<VALUE>::allocationSize(
                                                         bsl::size_t keyLength)
{
    return sizeof(AdaptiveRadixTree_Leaf) + keyLength;
}

template <class VALUE>
void AdaptiveRadixTree_Leaf<VALUE>::destroy(
                                     AdaptiveRadixTree_ImpNode *leaf,
                                     const allocator_type&      allocator)
{
    BSLS_ASSERT_SAFE(leaf);
    BSLS_ASSERT_SAFE(AdaptiveRadixTree_ImpNode::e_LEAF == leaf->d_type);

    AdaptiveRadixTree_Leaf *p = static_cast<AdaptiveRadixTree_Leaf *>(leaf);
    const bsl::size_t       n = p->d_value.object().first.size();

    bslma::DestructionUtil::destroy(p->d_value.address());
    bslma::AllocatorUtil::deallocateBytes(allocator,
                                          static_cast<void *>(p),
                                          allocationSize(n),
                                          alignment());
}

template <class VALUE>
inline
bsl::string_view AdaptiveRadixTree_Leaf<VALUE>::key(
                                         const AdaptiveRadixTree_ImpNode *leaf)
{
    BSLS_ASSERT_SAFE(leaf);

    return static_cast<const AdaptiveRadixTree_Leaf *>(leaf)->
                                                       d_value.object().first;
}

template <class VALUE>
inline
char *AdaptiveRadixTree_Leaf<VALUE>::keyData(AdaptiveRadixTree_Leaf *leaf)
{
    return reinterpret_cast<char *>(leaf) + sizeof(AdaptiveRadixTree_Leaf);
}

                    // -----------------------------------
                    // class AdaptiveRadixTree_LeafProctor
                    // -----------------------------------

// CREATORS
template <class VALUE>
inline
AdaptiveRadixTree_LeafProctor<VALUE>::AdaptiveRadixTree_LeafProctor(
                                          Leaf                    *leaf,
                                          const bsl::allocator<>&  allocator)
: d_leaf_p(leaf)
, d_allocator(allocator)
{
}

template <class VALUE>
inline
AdaptiveRadixTree_LeafProctor<VALUE>::~AdaptiveRadixTree_LeafProctor()
{
    if (d_leaf_p) {
        Leaf::destroy(d_leaf_p, d_allocator);
    }
}

// MANIPULATORS
template <class VALUE>
inline
void AdaptiveRadixTree_LeafProctor<VALUE>::release()
{
    d_leaf_p = 0;
}

                      // --------------------------------
                      // class AdaptiveRadixTree_Iterator
                      // --------------------------------

// PRIVATE CREATORS
template <class VALUE, class ENTRY>
inline
AdaptiveRadixTree_Iterator<VALUE, ENTRY>::AdaptiveRadixTree_Iterator(
                                                            Node      *node,
                                                            const Imp *tree)
: d_node_p(node)
, d_tree_p(tree)
{
}

// CREATORS
template <class VALUE, class ENTRY>
inline
AdaptiveRadixTree_Iterator<VALUE, ENTRY>::AdaptiveRadixTree_Iterator()
: d_node_p(0)
, d_tree_p(0)
{
}

template <class VALUE, class ENTRY>
inline
AdaptiveRadixTree_Iterator<VALUE, ENTRY>::AdaptiveRadixTree_Iterator(
                                                   const NcIterator& original)
: d_node_p(original.d_node_p)
, d_tree_p(original.d_tree_p)
{
}

// MANIPULATORS
template <class VALUE, class ENTRY>
inline
AdaptiveRadixTree_Iterator<VALUE, ENTRY>&
AdaptiveRadixTree_Iterator<VALUE, ENTRY>::operator=(const NcIterator& rhs)
{
    d_node_p = rhs.d_node_p;
    d_tree_p = rhs.d_tree_p;
    return *this;
}

template <class VALUE, class ENTRY>
inline
AdaptiveRadixTree_Iterator<VALUE, ENTRY>&
AdaptiveRadixTree_Iterator<VALUE, ENTRY>::operator++()
{
    BSLS_ASSERT_SAFE(d_node_p);

    d_node_p = AdaptiveRadixTree_ImpNodeUtil::next(d_node_p);
    return *this;
}

template <class VALUE, class ENTRY>
inline
AdaptiveRadixTree_Iterator<VALUE, ENTRY>&
AdaptiveRadixTree_Iterator<VALUE, ENTRY>::operator--()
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
AdaptiveRadixTree_Iterator<VALUE, ENTRY>
AdaptiveRadixTree_Iterator<VALUE, ENTRY>::operator++(int)
{
    AdaptiveRadixTree_Iterator result(*this);
    ++*this;
    return result;
}

template <class VALUE, class ENTRY>
inline
AdaptiveRadixTree_Iterator<VALUE, ENTRY>
AdaptiveRadixTree_Iterator<VALUE, ENTRY>::operator--(int)
{
    AdaptiveRadixTree_Iterator result(*this);
    --*this;
    return result;
}

// ACCESSORS
template <class VALUE, class ENTRY>
inline
typename AdaptiveRadixTree_Iterator<VALUE, ENTRY>::reference
AdaptiveRadixTree_Iterator<VALUE, ENTRY>::operator*() const
{
    BSLS_ASSERT_SAFE(d_node_p);

    return static_cast<Leaf *>(d_node_p)->d_value.object();
}

template <class VALUE, class ENTRY>
inline
typename AdaptiveRadixTree_Iterator<VALUE, ENTRY>::pointer
AdaptiveRadixTree_Iterator<VALUE, ENTRY>::operator->() const
{
    BSLS_ASSERT_SAFE(d_node_p);

    return static_cast<Leaf *>(d_node_p)->d_value.address();
}

template <class VALUE, class ENTRY>
inline
AdaptiveRadixTree_ImpNode *
AdaptiveRadixTree_Iterator<VALUE, ENTRY>::node() const
{
    return d_node_p;
}

                          // -----------------------
                          // class AdaptiveRadixTree
                          // -----------------------

// PRIVATE CLASS METHODS
template <class VALUE>
inline
VALUE& AdaptiveRadixTree<VALUE>::valueOf(Node *node)
{
    BSLS_ASSERT_SAFE(node);

    return static_cast<Leaf *>(node)->d_value.object().second;
}

// PRIVATE MANIPULATORS
template <class VALUE>
typename AdaptiveRadixTree<VALUE>::Leaf *
AdaptiveRadixTree<VALUE>::createLeaf(const bsl::string_view& key)
{
    const allocator_type allocator = get_allocator();

    Leaf *leaf = Leaf::allocate(key, allocator);

    bslma::DeallocateBytesProctor<allocator_type> proctor(
                                         allocator,
                                         leaf,
                                         Leaf::allocationSize(key.size()),
                                         Leaf::alignment());

    const bsl::string_view storedKey(Leaf::keyData(leaf), key.size());

#if defined(BSLS_LIBRARYFEATURES_HAS_CPP11_PAIR_PIECEWISE_CONSTRUCTOR)
    bslma::ConstructionUtil::construct(leaf->d_value.address(),
                                       allocator,
                                       std::piecewise_construct,
                                       std::forward_as_tuple(storedKey),
                                       std::forward_as_tuple());
#else
    bsls::ObjectBuffer<VALUE> temp;  // for default `VALUE`

    bslma::ConstructionUtil::construct(temp.address(), allocator);

    bslma::DestructorGuard<VALUE> guard(temp.address());

    bslma::ConstructionUtil::construct(leaf->d_value.address(),
                                       allocator,
                                       storedKey,
                                       temp.object());
#endif

    proctor.release();
    return leaf;
}

template <class VALUE>
typename AdaptiveRadixTree<VALUE>::Leaf *
AdaptiveRadixTree<VALUE>::createLeaf(const bsl::string_view& key,
                                     const VALUE&            value)
{
    const allocator_type allocator = get_allocator();

    Leaf *leaf = Leaf::allocate(key, allocator);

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
typename AdaptiveRadixTree<VALUE>::Leaf *
AdaptiveRadixTree<VALUE>::createLeaf(const bsl::string_view&  key,
                                     bslmf::MovableRef<VALUE> value)
{
    const allocator_type allocator = get_allocator();

    Leaf *leaf = Leaf::allocate(key, allocator);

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
typename AdaptiveRadixTree<VALUE>::iterator
AdaptiveRadixTree<VALUE>::linkLeaf(const InsertLocation&  location,
                                   Leaf                  *leaf)
{
    LeafProctor proctor(leaf, get_allocator());

    d_imp.insertLeaf(location, leaf);

    proctor.release();
    return iterator(leaf, &d_imp);
}

// CREATORS
template <class VALUE>
inline
AdaptiveRadixTree<VALUE>::AdaptiveRadixTree()
: d_imp(&Leaf::key, &Leaf::destroy, allocator_type())
{
}

template <class VALUE>
inline
AdaptiveRadixTree<VALUE>::AdaptiveRadixTree(const allocator_type& allocator)
: d_imp(&Leaf::key, &Leaf::destroy, allocator)
{
}

template <class VALUE>
AdaptiveRadixTree<VALUE>::AdaptiveRadixTree(
                                       const AdaptiveRadixTree& original,
                                       const allocator_type&    allocator)
: d_imp(&Leaf::key, &Leaf::destroy, allocator)
{
    // Note that if an exception is thrown, `d_imp` (fully constructed)
    // destroys the elements copied so far.

    insert(original.begin(), original.end());
}

template <class VALUE>
inline
AdaptiveRadixTree<VALUE>::AdaptiveRadixTree(
                    bslmf::MovableRef<AdaptiveRadixTree> original)
                                                          BSLS_KEYWORD_NOEXCEPT
: d_imp(&Leaf::key,
        &Leaf::destroy,
        MoveUtil::access(original).get_allocator())
{
    d_imp.swap(MoveUtil::access(original).d_imp);
}

template <class VALUE>
AdaptiveRadixTree<VALUE>::AdaptiveRadixTree(
                    bslmf::MovableRef<AdaptiveRadixTree> original,
                    const allocator_type&                allocator)
: d_imp(&Leaf::key, &Leaf::destroy, allocator)
{
    AdaptiveRadixTree& lvalue = original;

    if (allocator == lvalue.get_allocator()) {
        d_imp.swap(lvalue.d_imp);
    }
    else {
        for (iterator it = lvalue.begin(); it != lvalue.end(); ++it) {
            insert(it->first, MoveUtil::move(it->second));
        }
    }
}

template <class VALUE>
inline
AdaptiveRadixTree<VALUE>::~AdaptiveRadixTree()
{
}

// MANIPULATORS

template <class VALUE>
AdaptiveRadixTree<VALUE>&
AdaptiveRadixTree<VALUE>::operator=(const AdaptiveRadixTree& rhs)
{
    if (this != &rhs) {
        AdaptiveRadixTree other(rhs, get_allocator());
        swap(other);
    }
    return *this;
}

template <class VALUE>
AdaptiveRadixTree<VALUE>&
AdaptiveRadixTree<VALUE>::operator=(bslmf::MovableRef<AdaptiveRadixTree> rhs)
{
    AdaptiveRadixTree& lvalue = rhs;

    if (this != &lvalue) {
        AdaptiveRadixTree other(MoveUtil::move(lvalue), get_allocator());
        swap(other);
    }
    return *this;
}

template <class VALUE>
VALUE& AdaptiveRadixTree<VALUE>::operator[](const bsl::string_view& key)
{
    InsertLocation  location;
    Node           *node = d_imp.findInsertLocation(&location, key);
    if (node) {
        return valueOf(node);                                         // RETURN
    }
    return linkLeaf(location, createLeaf(key))->second;
}

template <class VALUE>
VALUE& AdaptiveRadixTree<VALUE>::at(const bsl::string_view& key)
{
    Node *node = d_imp.find(key);
    if (!node) {
        bslstl::StdExceptUtil::throwOutOfRange(
                                   "AdaptiveRadixTree::at: key not found");
    }
    return valueOf(node);
}

template <class VALUE>
inline
typename AdaptiveRadixTree<VALUE>::iterator AdaptiveRadixTree<VALUE>::begin()
{
    return iterator(d_imp.first(), &d_imp);
}

template <class VALUE>
inline
void AdaptiveRadixTree<VALUE>::clear()
{
    d_imp.clear();
}

template <class VALUE>
inline
typename AdaptiveRadixTree<VALUE>::iterator AdaptiveRadixTree<VALUE>::end()
{
    return iterator(0, &d_imp);
}

template <class VALUE>
bsl::pair<typename AdaptiveRadixTree<VALUE>::iterator,
          typename AdaptiveRadixTree<VALUE>::iterator>
AdaptiveRadixTree<VALUE>::equal_range(const bsl::string_view& key)
{
    Node *node = d_imp.find(key);
    if (node) {
        return bsl::pair<iterator, iterator>(
                    iterator(node, &d_imp),
                    iterator(AdaptiveRadixTree_ImpNodeUtil::next(node),
                             &d_imp));                                // RETURN
    }
    iterator it = lower_bound(key);
    return bsl::pair<iterator, iterator>(it, it);
}

template <class VALUE>
typename AdaptiveRadixTree<VALUE>::size_type
AdaptiveRadixTree<VALUE>::erase(const bsl::string_view& key)
{
    Node *node = d_imp.find(key);
    if (!node) {
        return 0;                                                     // RETURN
    }
    d_imp.eraseLeaf(node);
    return 1;
}

template <class VALUE>
typename AdaptiveRadixTree<VALUE>::iterator
AdaptiveRadixTree<VALUE>::erase(const_iterator position)
{
    BSLS_ASSERT_SAFE(position.node());
    BSLS_ASSERT_SAFE(position.d_tree_p == &d_imp);

    Node *node = position.node();
    Node *next = AdaptiveRadixTree_ImpNodeUtil::next(node);
    d_imp.eraseLeaf(node);
    return iterator(next, &d_imp);
}

template <class VALUE>
inline
typename AdaptiveRadixTree<VALUE>::iterator
AdaptiveRadixTree<VALUE>::erase(iterator position)
{
    return erase(const_iterator(position));
}

template <class VALUE>
typename AdaptiveRadixTree<VALUE>::iterator
AdaptiveRadixTree<VALUE>::erase(const_iterator first, const_iterator last)
{
    while (first != last) {
        first = erase(first);
    }
    return iterator(last.node(), &d_imp);
}

template <class VALUE>
typename AdaptiveRadixTree<VALUE>::size_type
AdaptiveRadixTree<VALUE>::erasePrefix(const bsl::string_view& prefix)
{
    bsl::pair<iterator, iterator> range = prefixRange(prefix);

    const size_type oldSize = size();
    erase(range.first, range.second);
    return oldSize - size();
}

template <class VALUE>
inline
typename AdaptiveRadixTree<VALUE>::iterator
AdaptiveRadixTree<VALUE>::find(const bsl::string_view& key)
{
    return iterator(d_imp.find(key), &d_imp);
}

template <class VALUE>
bsl::pair<typename AdaptiveRadixTree<VALUE>::iterator, bool>
AdaptiveRadixTree<VALUE>::insert(const bsl::string_view& key,
                                 const VALUE&            value)
{
    InsertLocation  location;
    Node           *node = d_imp.findInsertLocation(&location, key);
    if (node) {
        return bsl::pair<iterator, bool>(iterator(node, &d_imp), false);
                                                                      // RETURN
    }
    return bsl::pair<iterator, bool>(
                                 linkLeaf(location, createLeaf(key, value)),
                                 true);
}

template <class VALUE>
bsl::pair<typename AdaptiveRadixTree<VALUE>::iterator, bool>
AdaptiveRadixTree<VALUE>::insert(const bsl::string_view&  key,
                                 bslmf::MovableRef<VALUE> value)
{
    InsertLocation  location;
    Node           *node = d_imp.findInsertLocation(&location, key);
    if (node) {
        return bsl::pair<iterator, bool>(iterator(node, &d_imp), false);
                                                                      // RETURN
    }
    return bsl::pair<iterator, bool>(
                  linkLeaf(location, createLeaf(key, MoveUtil::move(value))),
                  true);
}

template <class VALUE>
template <class INPUT_ITERATOR>
void AdaptiveRadixTree<VALUE>::insert(INPUT_ITERATOR first,
                                      INPUT_ITERATOR last)
{
    for (; first != last; ++first) {
        insert(bsl::string_view(first->first), first->second);
    }
}

template <class VALUE>
bsl::pair<typename AdaptiveRadixTree<VALUE>::iterator, bool>
AdaptiveRadixTree<VALUE>::insert_or_assign(const bsl::string_view& key,
                                           const VALUE&            value)
{
    InsertLocation  location;
    Node           *node = d_imp.findInsertLocation(&location, key);
    if (node) {
        valueOf(node) = value;
        return bsl::pair<iterator, bool>(iterator(node, &d_imp), false);
                                                                      // RETURN
    }
    return bsl::pair<iterator, bool>(
                                 linkLeaf(location, createLeaf(key, value)),
                                 true);
}

template <class VALUE>
inline
typename AdaptiveRadixTree<VALUE>::iterator
AdaptiveRadixTree<VALUE>::lower_bound(const bsl::string_view& key)
{
    return iterator(d_imp.lowerBound(key), &d_imp);
}

template <class VALUE>
bsl::pair<typename AdaptiveRadixTree<VALUE>::iterator,
          typename AdaptiveRadixTree<VALUE>::iterator>
AdaptiveRadixTree<VALUE>::prefixRange(const bsl::string_view& prefix)
{
    Node *first;
    Node *last;
    d_imp.prefixRange(&first, &last, prefix);
    return bsl::pair<iterator, iterator>(iterator(first, &d_imp),
                                         iterator(last,  &d_imp));
}

template <class VALUE>
inline
typename AdaptiveRadixTree<VALUE>::reverse_iterator
AdaptiveRadixTree<VALUE>::rbegin()
{
    return reverse_iterator(end());
}

template <class VALUE>
inline
typename AdaptiveRadixTree<VALUE>::reverse_iterator
AdaptiveRadixTree<VALUE>::rend()
{
    return reverse_iterator(begin());
}

template <class VALUE>
inline
typename AdaptiveRadixTree<VALUE>::iterator
AdaptiveRadixTree<VALUE>::upper_bound(const bsl::string_view& key)
{
    return iterator(d_imp.upperBound(key), &d_imp);
}

                                  // Aspects

template <class VALUE>
inline
void AdaptiveRadixTree<VALUE>::swap(AdaptiveRadixTree& other)
{
    BSLS_ASSERT_SAFE(get_allocator() == other.get_allocator());

    d_imp.swap(other.d_imp);
}

// ACCESSORS

template <class VALUE>
const VALUE& AdaptiveRadixTree<VALUE>::at(const bsl::string_view& key) const
{
    Node *node = d_imp.find(key);
    if (!node) {
        bslstl::StdExceptUtil::throwOutOfRange(
                                   "AdaptiveRadixTree::at: key not found");
    }
    return valueOf(node);
}

template <class VALUE>
inline
typename AdaptiveRadixTree<VALUE>::const_iterator
AdaptiveRadixTree<VALUE>::begin() const
{
    return const_iterator(iterator(d_imp.first(), &d_imp));
}

template <class VALUE>
inline
typename AdaptiveRadixTree<VALUE>::const_iterator
AdaptiveRadixTree<VALUE>::cbegin() const
{
    return begin();
}

template <class VALUE>
inline
typename AdaptiveRadixTree<VALUE>::const_iterator
AdaptiveRadixTree<VALUE>::cend() const
{
    return end();
}

template <class VALUE>
inline
bool AdaptiveRadixTree<VALUE>::contains(const bsl::string_view& key) const
{
    return 0 != d_imp.find(key);
}

template <class VALUE>
inline
typename AdaptiveRadixTree<VALUE>::size_type
AdaptiveRadixTree<VALUE>::count(const bsl::string_view& key) const
{
    return contains(key) ? 1 : 0;
}

template <class VALUE>
inline
typename AdaptiveRadixTree<VALUE>::const_reverse_iterator
AdaptiveRadixTree<VALUE>::crbegin() const
{
    return rbegin();
}

template <class VALUE>
inline
typename AdaptiveRadixTree<VALUE>::const_reverse_iterator
AdaptiveRadixTree<VALUE>::crend() const
{
    return rend();
}

template <class VALUE>
inline
bool AdaptiveRadixTree<VALUE>::empty() const
{
    return 0 == d_imp.size();
}

template <class VALUE>
inline
typename AdaptiveRadixTree<VALUE>::const_iterator
AdaptiveRadixTree<VALUE>::end() const
{
    return const_iterator(iterator(0, &d_imp));
}

template <class VALUE>
inline
bsl::pair<typename AdaptiveRadixTree<VALUE>::const_iterator,
          typename AdaptiveRadixTree<VALUE>::const_iterator>
AdaptiveRadixTree<VALUE>::equal_range(const bsl::string_view& key) const
{
    bsl::pair<iterator, iterator> range =
                  const_cast<AdaptiveRadixTree *>(this)->equal_range(key);
    return bsl::pair<const_iterator, const_iterator>(range.first,
                                                     range.second);
}

template <class VALUE>
inline
typename AdaptiveRadixTree<VALUE>::const_iterator
AdaptiveRadixTree<VALUE>::find(const bsl::string_view& key) const
{
    return const_iterator(iterator(d_imp.find(key), &d_imp));
}

template <class VALUE>
inline
typename AdaptiveRadixTree<VALUE>::const_iterator
AdaptiveRadixTree<VALUE>::lower_bound(const bsl::string_view& key) const
{
    return const_iterator(iterator(d_imp.lowerBound(key), &d_imp));
}

template <class VALUE>
inline
bsl::pair<typename AdaptiveRadixTree<VALUE>::const_iterator,
          typename AdaptiveRadixTree<VALUE>::const_iterator>
AdaptiveRadixTree<VALUE>::prefixRange(const bsl::string_view& prefix) const
{
    bsl::pair<iterator, iterator> range =
                const_cast<AdaptiveRadixTree *>(this)->prefixRange(prefix);
    return bsl::pair<const_iterator, const_iterator>(range.first,
                                                     range.second);
}

template <class VALUE>
inline
typename AdaptiveRadixTree<VALUE>::const_reverse_iterator
AdaptiveRadixTree<VALUE>::rbegin() const
{
    return const_reverse_iterator(end());
}

template <class VALUE>
inline
typename AdaptiveRadixTree<VALUE>::const_reverse_iterator
AdaptiveRadixTree<VALUE>::rend() const
{
    return const_reverse_iterator(begin());
}

template <class VALUE>
inline
typename AdaptiveRadixTree<VALUE>::size_type
AdaptiveRadixTree<VALUE>::size() const
{
    return d_imp.size();
}

template <class VALUE>
inline
typename AdaptiveRadixTree<VALUE>::const_iterator
AdaptiveRadixTree<VALUE>::upper_bound(const bsl::string_view& key) const
{
    return const_iterator(iterator(d_imp.upperBound(key), &d_imp));
}

                                  // Aspects

template <class VALUE>
inline
typename AdaptiveRadixTree<VALUE>::allocator_type
AdaptiveRadixTree<VALUE>::get_allocator() const
{
    return d_imp.get_allocator();
}

template <class VALUE>
bsl::ostream&
AdaptiveRadixTree<VALUE>::print(bsl::ostream& stream,
                                int           level,
                                int           spacesPerLevel) const
{
    if (stream.bad()) {
        return stream;                                                // RETURN
    }

    bslim::Printer printer(&stream, level, spacesPerLevel);

    printer.start();

    for (const_iterator it = begin(); it != end(); ++it) {
        printer.printValue(*it);
    }

    printer.end();

    return stream;
}

}  // close package namespace

// FREE OPERATORS
template <class VALUE, class ENTRY1, class ENTRY2>
inline
bool bdlc::operator==(const AdaptiveRadixTree_Iterator<VALUE, ENTRY1>& lhs,
                      const AdaptiveRadixTree_Iterator<VALUE, ENTRY2>& rhs)
{
    return lhs.node() == rhs.node();
}

template <class VALUE, class ENTRY1, class ENTRY2>
inline
bool bdlc::operator!=(const AdaptiveRadixTree_Iterator<VALUE, ENTRY1>& lhs,
                      const AdaptiveRadixTree_Iterator<VALUE, ENTRY2>& rhs)
{
    return lhs.node() != rhs.node();
}

template <class VALUE>
bool bdlc::operator==(const AdaptiveRadixTree<VALUE>& lhs,
                      const AdaptiveRadixTree<VALUE>& rhs)
{
    if (lhs.size() != rhs.size()) {
        return false;                                                 // RETURN
    }

    typedef typename AdaptiveRadixTree<VALUE>::const_iterator ConstIterator;

    ConstIterator l = lhs.begin();
    ConstIterator r = rhs.begin();
    for (; l != lhs.end(); ++l, ++r) {
        if (!(l->first == r->first) || !(l->second == r->second)) {
            return false;                                             // RETURN
        }
    }
    return true;
}

template <class VALUE>
inline
bool bdlc::operator!=(const AdaptiveRadixTree<VALUE>& lhs,
                      const AdaptiveRadixTree<VALUE>& rhs)
{
    return !(lhs == rhs);
}

template <class VALUE>
inline
bsl::ostream& bdlc::operator<<(bsl::ostream&                   stream,
                               const AdaptiveRadixTree<VALUE>& tree)
{
    return tree.print(stream, 0, -1);
}

// FREE FUNCTIONS
template <class VALUE>
void bdlc::swap(AdaptiveRadixTree<VALUE>& a, AdaptiveRadixTree<VALUE>& b)
{
    if (a.get_allocator() == b.get_allocator()) {
        a.swap(b);
        return;                                                       // RETURN
    }

    AdaptiveRadixTree<VALUE> futureA(b, a.get_allocator());
    AdaptiveRadixTree<VALUE> futureB(a, b.get_allocator());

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
