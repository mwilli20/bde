// bdlc_adaptiveradixtree_imp.h                                       -*-C++-*-
#ifndef INCLUDED_BDLC_ADAPTIVERADIXTREE_IMP
#define INCLUDED_BDLC_ADAPTIVERADIXTREE_IMP

#include <bsls_ident.h>
BSLS_IDENT("$Id: $")

//@PURPOSE: Provide a type-independent adaptive radix tree implementation.
//
//@CLASSES:
//  bdlc::AdaptiveRadixTree_ImpNode: header common to leaves and inner nodes
//  bdlc::AdaptiveRadixTree_ImpInnerNode: header common to all inner nodes
//  bdlc::AdaptiveRadixTree_ImpNode4: inner node having up to 4 children
//  bdlc::AdaptiveRadixTree_ImpNode16: inner node having up to 16 children
//  bdlc::AdaptiveRadixTree_ImpNode48: inner node having up to 48 children
//  bdlc::AdaptiveRadixTree_ImpNode256: inner node having up to 256 children
//  bdlc::AdaptiveRadixTree_ImpNodeUtil: operations on the children of a node
//  bdlc::AdaptiveRadixTree_ImpInsertLocation: where a new leaf is to be linked
//  bdlc::AdaptiveRadixTree_Imp: type-independent adaptive radix tree
//
//@SEE_ALSO: bdlc_adaptiveradixtree, bdlc_weightedadaptiveradixtree
//
//@DESCRIPTION: This component provides the node types, node utilities, and
// the (non-template) tree algorithms of an Adaptive Radix Tree (ART), as
// described in V. Leis, A. Kemper, T. Neumann, "The Adaptive Radix Tree:
// ARTful Indexing for Main-Memory Databases", ICDE 2013.  The component is
// used to implement `bdlc::AdaptiveRadixTree` (see `bdlc_adaptiveradixtree`)
// and is not intended for direct client use.
//
// The tree indexes *leaves* by byte-string keys.  This component neither
// creates nor knows the layout of leaves beyond their common header
// (`bdlc::AdaptiveRadixTree_ImpNode`): the client supplies, at construction
// of a `bdlc::AdaptiveRadixTree_Imp`, a function that returns the key of a
// leaf and a function that destroys a leaf, and inserts leaves that it has
// created itself.
//
///Node Layout
///-----------
// Every inner node begins with an `bdlc::AdaptiveRadixTree_ImpInnerNode`
// header and has one of four types, chosen by the number of children:
//
// * `Node4`: up to 4 children; sorted key bytes and a parallel child array.
// * `Node16`: up to 16 children; as `Node4`, searched with SSE2 when
//   available.
// * `Node48`: up to 48 children; a 256-entry byte-to-index map.
// * `Node256`: up to 256 children; a 256-entry child array indexed by byte.
//
// A node grows to the next larger type when a child is added to a full node,
// and a `Node16`, `Node48`, or `Node256` shrinks to the next smaller type
// when the number of its children falls to its `k_SHRINK_SIZE` (3, 12, and
// 37 respectively; the hysteresis avoids repeated grow/shrink cycles).
//
///Path Compression
///----------------
// Chains of nodes having a single child are collapsed into a *prefix* stored
// in the node below the chain.  This component uses the paper's *hybrid*
// scheme: the length of the prefix is always stored, but only the first
// `k_MAX_PREFIX_LENGTH` (8) bytes of it are.  Lookups compare the stored
// bytes and skip the rest optimistically (the full key is compared at the
// leaf); insertion and range queries obtain the bytes not stored from the key
// of the minimum leaf of the node's subtree.
//
///Lazy Expansion and Keys that are Prefixes of Other Keys
///-------------------------------------------------------
// A leaf hangs directly from the inner node in which its key first differs
// from all other keys (*lazy expansion*): no inner node has a single leaf as
// its only entry.  Because keys are arbitrary byte strings (no byte value is
// reserved as a terminator), each inner node has, in addition to its
// children, a *terminal* slot holding the leaf (if any) whose key ends exactly
// at the node's branching position.  The terminal leaf sorts before all of
// the node's children.
//
///Parent Links
///------------
// Every leaf and inner node records its parent and its *slot* in the parent
// (the key byte, or `k_TERMINAL_SLOT`).  This permits iteration, erasure, and
// restructuring without recursion and without auxiliary storage.
//
///Weights
///-------
// Every node has a `d_weight` field, held in what would otherwise be padding
// of the node header (so it costs no memory).  The weighted operations
// (`insertWeightedLeaf`, `eraseWeightedLeaf`, `setLeafWeight`, and
// `findTopWeighted`), used by `bdlc::WeightedAdaptiveRadixTree` (see
// `bdlc_weightedadaptiveradixtree`), treat the `d_weight` of a leaf as its
// weight and maintain the `d_weight` of each inner node as the maximum
// weight of the leaves of its subtree (0 for a node created by
// `createNode`), which lets `findTopWeighted` skip subtrees that cannot hold
// one of the leaves it seeks.  The other operations neither read nor
// maintain `d_weight` (except that `copyToNewNode` copies it), so a tree
// that uses only them pays nothing for weights.  A tree must use either the
// weighted insertion and erasure operations or the unweighted ones
// throughout.
//
///Exception Safety
///----------------
// `AdaptiveRadixTree_Imp::insertLeaf` allocates at most one inner node, and
// does so before modifying the tree, providing the strong guarantee.
// `AdaptiveRadixTree_Imp::eraseLeaf` does not throw: if allocation of a
// smaller node fails while shrinking, the larger node is retained.  The same
// holds for `insertWeightedLeaf` and `eraseWeightedLeaf`; `setLeafWeight`
// does not throw, and `findTopWeighted` provides the strong guarantee.
//
///Usage
///-----
// There is no usage example for this component since it is not meant for
// direct client use.

#include <bdlscm_version.h>

#include <bslma_bslallocator.h>

#include <bsls_assert.h>
#include <bsls_platform.h>

#include <bsl_cstddef.h>
#include <bsl_cstdint.h>
#include <bsl_string_view.h>
#include <bsl_vector.h>

namespace BloombergLP {
namespace bdlc {

struct AdaptiveRadixTree_ImpInnerNode;

                      // ===============================
                      // class AdaptiveRadixTree_ImpNode
                      // ===============================

/// This `struct` is the header common to every leaf and inner node of an
/// adaptive radix tree.  A client defines its leaf type by deriving from
/// this `struct` (setting `d_type` to `e_LEAF`).
struct AdaptiveRadixTree_ImpNode {

    // PUBLIC TYPES
    enum Type {
        e_LEAF    = 0,  // a leaf (defined by the client)
        e_NODE4   = 1,  // an `AdaptiveRadixTree_ImpNode4`
        e_NODE16  = 2,  // an `AdaptiveRadixTree_ImpNode16`
        e_NODE48  = 3,  // an `AdaptiveRadixTree_ImpNode48`
        e_NODE256 = 4   // an `AdaptiveRadixTree_ImpNode256`
    };

    // PUBLIC CLASS DATA
    static const bsl::uint16_t k_TERMINAL_SLOT = 256;  // slot of a terminal
                                                       // leaf in its parent

    // PUBLIC DATA
    AdaptiveRadixTree_ImpInnerNode *d_parent_p;  // parent node, or 0 if root

    bsl::uint16_t                   d_slot;      // key byte under which this
                                                 // node is stored in its
                                                 // parent, or
                                                 // `k_TERMINAL_SLOT`

    bsl::uint8_t                    d_type;      // `Type` of this node

    bsl::uint32_t                   d_weight;    // weight of a leaf, or
                                                 // maximum weight of the
                                                 // leaves of the subtree of
                                                 // an inner node (see
                                                 // {Weights})
};

                    // ====================================
                    // class AdaptiveRadixTree_ImpInnerNode
                    // ====================================

/// This `struct` is the header common to every inner node of an adaptive
/// radix tree.
struct AdaptiveRadixTree_ImpInnerNode : AdaptiveRadixTree_ImpNode {

    // PUBLIC CLASS DATA
    static const bsl::size_t k_MAX_PREFIX_LENGTH = 8;  // maximum number of
                                                       // prefix bytes stored

    // PUBLIC DATA
    bsl::uint16_t              d_numChildren;   // number of children (not
                                                // counting the terminal leaf)

    unsigned char              d_prefix[k_MAX_PREFIX_LENGTH];
                                                // first (up to 8) bytes of
                                                // the compressed path

    bsl::size_t                d_prefixLength;  // full length of the
                                                // compressed path

    AdaptiveRadixTree_ImpNode *d_terminal_p;    // leaf whose key ends at this
                                                // node's branching position,
                                                // or 0
};

                     // ================================
                     // class AdaptiveRadixTree_ImpNode4
                     // ================================

/// This `struct` is an inner node having up to 4 children, stored with
/// their key bytes in ascending order.
struct AdaptiveRadixTree_ImpNode4 : AdaptiveRadixTree_ImpInnerNode {

    // PUBLIC CLASS DATA
    static const int k_CAPACITY = 4;

    // PUBLIC DATA
    unsigned char              d_keys[k_CAPACITY];      // sorted key bytes
    AdaptiveRadixTree_ImpNode *d_children[k_CAPACITY];  // children
};

                     // =================================
                     // class AdaptiveRadixTree_ImpNode16
                     // =================================

/// This `struct` is an inner node having up to 16 children, stored with
/// their key bytes in ascending order.
struct AdaptiveRadixTree_ImpNode16 : AdaptiveRadixTree_ImpInnerNode {

    // PUBLIC CLASS DATA
    static const int k_CAPACITY    = 16;
    static const int k_SHRINK_SIZE = 3;   // shrink to `Node4` at this size

    // PUBLIC DATA
    unsigned char              d_keys[k_CAPACITY];      // sorted key bytes
    AdaptiveRadixTree_ImpNode *d_children[k_CAPACITY];  // children
};

                     // =================================
                     // class AdaptiveRadixTree_ImpNode48
                     // =================================

/// This `struct` is an inner node having up to 48 children.  The entry of
/// `d_childIndex` for a key byte is 0 if there is no child for that byte,
/// and one more than the index of the child in `d_children` otherwise.
struct AdaptiveRadixTree_ImpNode48 : AdaptiveRadixTree_ImpInnerNode {

    // PUBLIC CLASS DATA
    static const int k_CAPACITY    = 48;
    static const int k_SHRINK_SIZE = 12;  // shrink to `Node16` at this size

    // PUBLIC DATA
    unsigned char              d_childIndex[256];       // byte -> index + 1
    AdaptiveRadixTree_ImpNode *d_children[k_CAPACITY];  // children (0 if
                                                        // unused)
};

                     // ==================================
                     // class AdaptiveRadixTree_ImpNode256
                     // ==================================

/// This `struct` is an inner node having up to 256 children, indexed
/// directly by key byte.
struct AdaptiveRadixTree_ImpNode256 : AdaptiveRadixTree_ImpInnerNode {

    // PUBLIC CLASS DATA
    static const int k_CAPACITY    = 256;
    static const int k_SHRINK_SIZE = 37;  // shrink to `Node48` at this size

    // PUBLIC DATA
    AdaptiveRadixTree_ImpNode *d_children[k_CAPACITY];  // children (0 if
                                                        // absent)
};

                   // ===================================
                   // struct AdaptiveRadixTree_ImpNodeUtil
                   // ===================================

/// This `struct` provides a namespace for utility functions that create,
/// destroy, resize, and navigate the inner nodes of an adaptive radix tree.
/// None of these functions inspect the keys of leaves.
struct AdaptiveRadixTree_ImpNodeUtil {

    // PUBLIC TYPES
    typedef AdaptiveRadixTree_ImpNode      Node;
    typedef AdaptiveRadixTree_ImpInnerNode InnerNode;
    typedef bsl::allocator<>               allocator_type;

    // CLASS METHODS

    /// Add the specified `child` to the specified `node` under the
    /// specified key `byte`, and set the parent and slot of `child`
    /// accordingly.  The behavior is undefined unless `node` is not full
    /// and has no child for `byte`.
    static void addChild(InnerNode *node, unsigned char byte, Node *child);

    /// Return the number of children `node` can hold for a node of the
    /// specified `type`.  The behavior is undefined unless `type` is the
    /// type of an inner node.
    static int capacity(int type);

    /// Return the child of the specified `node` having the smallest key
    /// byte greater than the specified `byte`, or 0 if there is no such
    /// child.  If `byte` is -1, return the child having the smallest key
    /// byte.  The behavior is undefined unless `-1 <= byte <= 255`.
    static Node *childAfter(const InnerNode *node, int byte);

    /// Return the child of the specified `node` having the largest key byte
    /// less than the specified `byte`, or 0 if there is no such child.  If
    /// `byte` is 256, return the child having the largest key byte.  The
    /// behavior is undefined unless `0 <= byte <= 256`.
    static Node *childBefore(const InnerNode *node, int byte);

    /// Return the address of a newly created inner node of the specified
    /// `type`, allocated using the specified `allocator`, having the same
    /// parent, slot, prefix, terminal leaf, and children as the specified
    /// `node`, and update the terminal leaf and the children to refer to
    /// the new node as their parent.  Note that `node` is left unchanged
    /// except that it no longer owns its entries; the caller must replace
    /// `node` by the returned node in the parent of `node` (or as the root)
    /// and then destroy `node`.  If an exception is thrown, no node is
    /// modified.  The behavior is undefined unless `type` is the type of an
    /// inner node that can hold the children of `node`.
    static InnerNode *copyToNewNode(InnerNode             *node,
                                    int                    type,
                                    const allocator_type&  allocator);

    /// Return the address of a newly created inner node of the specified
    /// `type`, having no parent, no prefix, no terminal leaf, and no
    /// children, allocated using the specified `allocator`.  The behavior
    /// is undefined unless `type` is the type of an inner node.
    static InnerNode *createNode(int type, const allocator_type& allocator);

    /// Destroy the specified inner `node` and return its memory to the
    /// specified `allocator`.  The entries of `node` are not destroyed.
    static void destroyNode(InnerNode *node, const allocator_type& allocator);

    /// Return the child of the specified `node` for the specified key
    /// `byte`, or 0 if there is no such child.
    static Node *findChild(const InnerNode *node, unsigned char byte);

    /// Set the weight (`d_weight`) of the specified `node` to the maximum
    /// of the weights of its terminal leaf and children (or to 0 if it has
    /// neither), and return `true` if the weight changed, and `false`
    /// otherwise.  See {Weights}.
    static bool recomputeWeight(InnerNode *node);

    /// Return `true` if the specified `node` holds as many children as its
    /// type allows, and `false` otherwise.
    static bool isFull(const InnerNode *node);

    /// Return the leaf having the largest key in the subtree rooted at the
    /// specified `node`.  The behavior is undefined unless `node` is a
    /// valid (non-empty) subtree.
    static Node *maximum(Node *node);

    /// Return the leaf having the smallest key in the subtree rooted at the
    /// specified `node`.  The behavior is undefined unless `node` is a
    /// valid (non-empty) subtree.
    static Node *minimum(Node *node);

    /// Return the leaf following the specified `leaf` in key order, or 0 if
    /// `leaf` is the last leaf of its tree.
    static Node *next(Node *leaf);

    /// Return the leaf preceding the specified `leaf` in key order, or 0 if
    /// `leaf` is the first leaf of its tree.
    static Node *previous(Node *leaf);

    /// Remove the child for the specified key `byte` from the specified
    /// `node`.  The behavior is undefined unless `node` has a child for
    /// `byte`.  Note that the child is neither destroyed nor modified.
    static void removeChild(InnerNode *node, unsigned char byte);

    /// Replace the child for the specified key `byte` in the specified
    /// `node` with the specified `child`, and set the parent and slot of
    /// `child` accordingly.  The behavior is undefined unless `node` has a
    /// child for `byte`.
    static void replaceChild(InnerNode *node, unsigned char byte, Node *child);
};

                 // =========================================
                 // struct AdaptiveRadixTree_ImpInsertLocation
                 // =========================================

/// This `struct` describes where, and how, a new leaf having a given key is
/// to be linked into an adaptive radix tree.  It is loaded by
/// `AdaptiveRadixTree_Imp::findInsertLocation` and consumed by
/// `AdaptiveRadixTree_Imp::insertLeaf`.
struct AdaptiveRadixTree_ImpInsertLocation {

    // PUBLIC TYPES
    enum Kind {
        e_EMPTY_TREE,    // the tree is empty; the leaf becomes the root
        e_SPLIT_LEAF,    // replace leaf `d_node_p` by a `Node4` holding it
                         // and the new leaf
        e_SPLIT_PREFIX,  // split the prefix of `d_node_p` at `d_mismatch`
        e_SET_TERMINAL,  // make the new leaf the terminal leaf of `d_node_p`
        e_ADD_CHILD      // add the new leaf as a child of `d_node_p`
    };

    // PUBLIC DATA
    Kind                       d_kind;      // how to link the leaf

    AdaptiveRadixTree_ImpNode *d_node_p;    // node at which to link

    bsl::size_t                d_depth;     // key offset at which the prefix
                                            // of `d_node_p` (or, for a leaf,
                                            // the unconsumed key) begins; for
                                            // `e_ADD_CHILD`, the offset of the
                                            // child key byte

    bsl::size_t                d_mismatch;  // length of the common prefix,
                                            // from `d_depth`, of the new key
                                            // and `d_node_p`
};

                        // ===========================
                        // class AdaptiveRadixTree_Imp
                        // ===========================

/// This class implements the (key-type and value-type independent)
/// algorithms of an adaptive radix tree that owns a set of leaves having
/// unique byte-string keys.  Leaves are created by the client, linked into
/// the tree with `insertLeaf`, and destroyed by the tree (using the
/// leaf-deleter supplied at construction) when erased or when the tree is
/// cleared or destroyed.
class AdaptiveRadixTree_Imp {

  public:
    // PUBLIC TYPES
    typedef AdaptiveRadixTree_ImpNode           Node;
    typedef AdaptiveRadixTree_ImpInnerNode      InnerNode;
    typedef AdaptiveRadixTree_ImpNodeUtil       NodeUtil;
    typedef AdaptiveRadixTree_ImpInsertLocation InsertLocation;
    typedef bsl::allocator<>                    allocator_type;

    /// Function returning the key of the specified leaf.
    typedef bsl::string_view (*LeafKeyFunction)(const Node *leaf);

    /// Function destroying the specified leaf, which was allocated with the
    /// specified allocator.
    typedef void (*LeafDeleter)(Node *leaf, const allocator_type& allocator);

  private:
    // DATA
    Node            *d_root_p;       // root (a leaf or inner node), or 0
    bsl::size_t      d_numLeaves;    // number of leaves in the tree
    LeafKeyFunction  d_leafKey;      // returns the key of a leaf
    LeafDeleter      d_leafDeleter;  // destroys a leaf
    allocator_type   d_allocator;    // allocator for nodes and leaves

    // PRIVATE MANIPULATORS

    /// Replace the specified `oldNode` by the specified `newNode` in the
    /// parent of `oldNode` (or as the root, if `oldNode` is the root).
    void replaceInParent(Node *oldNode, Node *newNode);

    /// Restructure the specified `node`, from which an entry was just
    /// removed: replace it by its only remaining entry if it has exactly
    /// one, or attempt to shrink it to a smaller node type if it has few
    /// enough children.
    void restructureAfterRemoval(InnerNode *node);

    // PRIVATE ACCESSORS

    /// Return the byte at the specified `index` of the (full) prefix of the
    /// specified `node`, whose prefix begins at the specified key offset
    /// `depth`.  The behavior is undefined unless
    /// `index < node->d_prefixLength`.
    unsigned char prefixByte(const InnerNode *node,
                             bsl::size_t      index,
                             bsl::size_t      depth) const;

    /// Return the length of the longest common prefix of the (full) prefix
    /// of the specified `node`, whose prefix begins at the specified key
    /// offset `depth`, and of the specified `key` starting at offset
    /// `depth`.  The behavior is undefined unless `depth <= key.size()`.
    bsl::size_t prefixMismatch(const InnerNode         *node,
                               const bsl::string_view&  key,
                               bsl::size_t              depth) const;

  private:
    // NOT IMPLEMENTED
    AdaptiveRadixTree_Imp(const AdaptiveRadixTree_Imp&);
    AdaptiveRadixTree_Imp& operator=(const AdaptiveRadixTree_Imp&);

  public:
    // CREATORS

    /// Create an empty tree that uses the specified `leafKey` to obtain the
    /// key of a leaf, the specified `leafDeleter` to destroy a leaf, and
    /// the specified `allocator` to supply memory for inner nodes.  The
    /// behavior is undefined unless `leafKey` and `leafDeleter` are not
    /// null.
    AdaptiveRadixTree_Imp(LeafKeyFunction       leafKey,
                          LeafDeleter           leafDeleter,
                          const allocator_type& allocator);

    /// Destroy this object, its inner nodes, and (using the leaf-deleter)
    /// its leaves.
    ~AdaptiveRadixTree_Imp();

    // MANIPULATORS

    /// Remove and destroy every leaf and inner node of this tree.
    void clear();

    /// Remove the specified `leaf` from this tree and destroy it.  The
    /// behavior is undefined unless `leaf` is a leaf of this tree.  Note
    /// that this method does not throw.
    void eraseLeaf(Node *leaf);

    /// Remove the specified `leaf` from this tree and destroy it, as
    /// `eraseLeaf` does, and update the weights of the inner nodes above
    /// `leaf` (see {Weights}).  The behavior is undefined unless `leaf` is
    /// a leaf of this tree and the weights of this tree are maintained.
    /// Note that this method does not throw.
    void eraseWeightedLeaf(Node *leaf);

    /// Link the specified `leaf` into this tree at the specified
    /// `location`, which was loaded by `findInsertLocation` for the key of
    /// `leaf`, with no intervening modification of this tree.  The tree
    /// takes ownership of `leaf`.  If an exception is thrown, this tree is
    /// unchanged and the caller retains ownership of `leaf`.  The behavior
    /// is undefined unless `leaf` was allocated from the allocator of this
    /// tree and has its `d_type` set to `Node::e_LEAF`.
    void insertLeaf(const InsertLocation& location, Node *leaf);

    /// Link the specified `leaf` into this tree at the specified
    /// `location`, as `insertLeaf` does, and update the weights of the
    /// inner nodes above `leaf` for the weight (`d_weight`) of `leaf` (see
    /// {Weights}).  If an exception is thrown, this tree is unchanged and
    /// the caller retains ownership of `leaf`.  The behavior is undefined
    /// unless the requirements of `insertLeaf` are met and the weights of
    /// this tree are maintained.
    void insertWeightedLeaf(const InsertLocation& location, Node *leaf);

    /// Set the weight of the specified `leaf` to the specified `weight`,
    /// and update the weights of the inner nodes above `leaf` (see
    /// {Weights}).  The behavior is undefined unless `leaf` is a leaf of
    /// this tree and the weights of this tree are maintained.
    void setLeafWeight(Node *leaf, bsl::uint32_t weight);

    /// Efficiently exchange the value of this object with that of the
    /// specified `other` object.  The behavior is undefined unless this
    /// object and `other` have the same allocator, leaf-key function, and
    /// leaf-deleter.
    void swap(AdaptiveRadixTree_Imp& other);

    // ACCESSORS

    /// Return the leaf of this tree having the specified `key`, or 0 if
    /// there is no such leaf.
    Node *find(const bsl::string_view& key) const;

    /// Return the leaf of this tree having the specified `key` if there is
    /// one; otherwise, load into the specified `location` where a leaf
    /// having `key` is to be linked, and return 0.
    Node *findInsertLocation(InsertLocation          *location,
                             const bsl::string_view&  key) const;

    /// Return the root of the subtree of this tree whose leaves are exactly
    /// the leaves of this tree whose keys begin with the specified
    /// `prefix` (a single leaf, or an inner node), or 0 if no key of this
    /// tree begins with `prefix`.
    Node *findPrefixSubtree(const bsl::string_view& prefix) const;

    /// Load into the specified `result` the leaves of this tree whose keys
    /// begin with the specified `prefix` and that have the specified `k`
    /// largest weights, in order of decreasing weight and, among leaves of
    /// equal weight, increasing key; load all such leaves if there are
    /// fewer than `k`.  The previous contents of `result` are discarded.
    /// Temporary memory is supplied by the allocator of `result`.  If an
    /// exception is thrown, `result` is unchanged.  The behavior is
    /// undefined unless the weights of this tree are maintained (see
    /// {Weights}).
    void findTopWeighted(bsl::vector<Node *>     *result,
                         const bsl::string_view&  prefix,
                         bsl::size_t              k) const;

    /// Return the leaf of this tree having the smallest key, or 0 if this
    /// tree is empty.
    Node *first() const;

    /// Return the leaf of this tree having the largest key, or 0 if this
    /// tree is empty.
    Node *last() const;

    /// Return the key of the specified `leaf`.
    bsl::string_view leafKey(const Node *leaf) const;

    /// Return the first leaf of this tree whose key is not less than the
    /// specified `key`, or 0 if there is no such leaf.
    Node *lowerBound(const bsl::string_view& key) const;

    /// Load into the specified `first` the first leaf of this tree whose
    /// key begins with the specified `prefix`, and into the specified
    /// `last` the first leaf following that whose key does not begin with
    /// `prefix` (or 0 if there is no such leaf).  If no key begins with
    /// `prefix`, load `lowerBound(prefix)` into both `first` and `last`.
    void prefixRange(Node                    **first,
                     Node                    **last,
                     const bsl::string_view&   prefix) const;

    /// Return the root of this tree, or 0 if this tree is empty.
    Node *root() const;

    /// Return the number of leaves in this tree.
    bsl::size_t size() const;

    /// Return the first leaf of this tree whose key is greater than the
    /// specified `key`, or 0 if there is no such leaf.
    Node *upperBound(const bsl::string_view& key) const;

                                  // Aspects

    /// Return the allocator used by this tree to supply memory.
    allocator_type get_allocator() const;
};

// ============================================================================
//                             INLINE DEFINITIONS
// ============================================================================

                   // -----------------------------------
                   // struct AdaptiveRadixTree_ImpNodeUtil
                   // -----------------------------------

// CLASS METHODS
inline
bool AdaptiveRadixTree_ImpNodeUtil::isFull(const InnerNode *node)
{
    BSLS_ASSERT_SAFE(node);

    return node->d_numChildren == capacity(node->d_type);
}

                        // ---------------------------
                        // class AdaptiveRadixTree_Imp
                        // ---------------------------

// ACCESSORS
inline
AdaptiveRadixTree_ImpNode *AdaptiveRadixTree_Imp::first() const
{
    return d_root_p ? NodeUtil::minimum(d_root_p) : 0;
}

inline
AdaptiveRadixTree_ImpNode *AdaptiveRadixTree_Imp::last() const
{
    return d_root_p ? NodeUtil::maximum(d_root_p) : 0;
}

inline
bsl::string_view AdaptiveRadixTree_Imp::leafKey(const Node *leaf) const
{
    BSLS_ASSERT_SAFE(leaf);
    BSLS_ASSERT_SAFE(Node::e_LEAF == leaf->d_type);

    return d_leafKey(leaf);
}

inline
AdaptiveRadixTree_ImpNode *AdaptiveRadixTree_Imp::root() const
{
    return d_root_p;
}

inline
bsl::size_t AdaptiveRadixTree_Imp::size() const
{
    return d_numLeaves;
}

                                  // Aspects

inline
AdaptiveRadixTree_Imp::allocator_type
AdaptiveRadixTree_Imp::get_allocator() const
{
    return d_allocator;
}

}  // close package namespace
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
