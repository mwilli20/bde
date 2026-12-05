// bdlc_adaptiveradixtree_imp.cpp                                     -*-C++-*-
#include <bdlc_adaptiveradixtree_imp.h>

#include <bsls_ident.h>
BSLS_IDENT_RCSID(bdlc_adaptiveradixtree_imp_cpp,"$Id$ $CSID$")

#include <bdlb_bitutil.h>

#include <bslma_allocatorutil.h>

#include <bsls_exceptionutil.h>

#include <bsl_algorithm.h>
#include <bsl_cstring.h>
#include <bsl_new.h>

#if defined(BSLS_PLATFORM_CPU_SSE2)
#include <emmintrin.h>
#endif

///Implementation Notes
///--------------------
// All of the tree algorithms are iterative: parent links (`d_parent_p` and
// `d_slot`) are used to climb the tree, so neither recursion (whose depth
// would be bounded only by the key length) nor auxiliary storage is needed.
//
// The `d_depth` of an `AdaptiveRadixTree_ImpInsertLocation`, and the `depth`
// variables below, are offsets into a key.  For an inner node, the "prefix
// depth" is the offset of the first byte of its (compressed) prefix, and the
// "branching depth" is the prefix depth plus the prefix length: the offset
// of the key byte that selects a child.  A leaf whose key length equals the
// branching depth of its parent is the parent's terminal leaf.

namespace BloombergLP {
namespace bdlc {

namespace {

typedef AdaptiveRadixTree_ImpNode      Node;
typedef AdaptiveRadixTree_ImpInnerNode InnerNode;
typedef AdaptiveRadixTree_ImpNode4     Node4;
typedef AdaptiveRadixTree_ImpNode16    Node16;
typedef AdaptiveRadixTree_ImpNode48    Node48;
typedef AdaptiveRadixTree_ImpNode256   Node256;

const bsl::size_t k_MAX_PREFIX = InnerNode::k_MAX_PREFIX_LENGTH;

/// Return the index of the specified `byte` in the specified sorted `keys`
/// array of the specified `numKeys` length, or -1 if `byte` is not present.
/// The behavior is undefined unless `keys` has at least 16 readable bytes
/// and `numKeys <= 16`.
inline
int findKeyIndex16(const unsigned char *keys, int numKeys, unsigned char byte)
{
#if defined(BSLS_PLATFORM_CPU_SSE2)
    const __m128i data = _mm_loadu_si128(static_cast<const __m128i *>(
                                             static_cast<const void *>(keys)));
    const __m128i cmp  = _mm_cmpeq_epi8(
                                      _mm_set1_epi8(static_cast<char>(byte)),
                                      data);

    const bsl::uint32_t mask =
                      static_cast<bsl::uint32_t>(_mm_movemask_epi8(cmp))
                    & ((static_cast<bsl::uint32_t>(1) << numKeys) - 1);

    return mask ? bdlb::BitUtil::numTrailingUnsetBits(mask) : -1;
#else
    for (int i = 0; i < numKeys; ++i) {
        if (keys[i] == byte) {
            return i;                                                 // RETURN
        }
        if (keys[i] > byte) {
            break;
        }
    }
    return -1;
#endif
}

/// Return the index of the specified `byte` in the specified sorted `keys`
/// array of the specified `numKeys` length, or -1 if `byte` is not present.
inline
int findKeyIndex(const unsigned char *keys, int numKeys, unsigned char byte)
{
    for (int i = 0; i < numKeys; ++i) {
        if (keys[i] == byte) {
            return i;                                                 // RETURN
        }
    }
    return -1;
}

/// Insert the specified `byte` and `child` into the specified sorted `keys`
/// and parallel `children` arrays, currently holding the specified
/// `numKeys` entries, maintaining the order of `keys`.  The behavior is
/// undefined unless the arrays have room for another entry and `byte` is
/// not in `keys`.
inline
void insertSorted(unsigned char  *keys,
                  Node          **children,
                  int             numKeys,
                  unsigned char   byte,
                  Node           *child)
{
    int pos = 0;
    while (pos < numKeys && keys[pos] < byte) {
        ++pos;
    }
    for (int i = numKeys; i > pos; --i) {
        keys[i]     = keys[i - 1];
        children[i] = children[i - 1];
    }
    keys[pos]     = byte;
    children[pos] = child;
}

/// Remove the entry at the specified `index` from the specified `keys` and
/// parallel `children` arrays, currently holding the specified `numKeys`
/// entries.
inline
void removeSorted(unsigned char  *keys,
                  Node          **children,
                  int             numKeys,
                  int             index)
{
    for (int i = index + 1; i < numKeys; ++i) {
        keys[i - 1]     = keys[i];
        children[i - 1] = children[i];
    }
    keys[numKeys - 1]     = 0;
    children[numKeys - 1] = 0;
}

/// Return the inner node at the specified `node` address, cast to the
/// specified `NODE_TYPE`.
template <class NODE_TYPE>
inline
NODE_TYPE *cast(InnerNode *node)
{
    return static_cast<NODE_TYPE *>(node);
}

template <class NODE_TYPE>
inline
const NODE_TYPE *cast(const InnerNode *node)
{
    return static_cast<const NODE_TYPE *>(node);
}

/// Return a newly created, value-initialized node of the specified
/// `NODE_TYPE` having the specified `type`, allocated from the specified
/// `allocator`.
template <class NODE_TYPE>
NODE_TYPE *createTypedNode(int type, const bsl::allocator<>& allocator)
{
    NODE_TYPE *node = bslma::AllocatorUtil::allocateObject<NODE_TYPE>(
                                                                    allocator);
    ::new (static_cast<void *>(node)) NODE_TYPE();
    node->d_type = static_cast<bsl::uint8_t>(type);
    return node;
}

/// Return the address of the array of child pointers of the specified
/// `node`, and load into the specified `length` the number of entries of
/// that array to examine.  Entries of the array may be 0 (meaning no child)
/// for a `Node48` or `Node256`.
Node *const *childArray(const InnerNode *node, int *length)
{
    switch (node->d_type) {
      case Node::e_NODE4: {
        *length = node->d_numChildren;
        return cast<Node4>(node)->d_children;                         // RETURN
      }
      case Node::e_NODE16: {
        *length = node->d_numChildren;
        return cast<Node16>(node)->d_children;                        // RETURN
      }
      case Node::e_NODE48: {
        *length = Node48::k_CAPACITY;
        return cast<Node48>(node)->d_children;                        // RETURN
      }
      default: {
        BSLS_ASSERT_SAFE(Node::e_NODE256 == node->d_type);
      } break;
    }
    *length = Node256::k_CAPACITY;
    return cast<Node256>(node)->d_children;
}

                         // =======================
                         // struct TopWeightedEntry
                         // =======================

/// This `struct` is an entry of the frontier searched by
/// `AdaptiveRadixTree_Imp::findTopWeighted`: a subtree, its (maximum)
/// weight, and, once computed, its leaf having the smallest key.
struct TopWeightedEntry {

    // PUBLIC DATA
    Node          *d_node_p;   // root of the subtree (a leaf or inner node)
    bsl::uint32_t  d_weight;   // weight of `d_node_p`
    Node          *d_first_p;  // leaf of the subtree having the smallest
                               // key, or 0 if not yet computed
};

                          // =====================
                          // class TopWeightedLess
                          // =====================

/// This class implements the ordering of the priority queue (a max-heap) of
/// `findTopWeighted`: an entry has a lower priority than another if it has
/// a smaller weight or, for equal weights, if its keys follow those of the
/// other (the subtrees of two entries never overlap, so comparing their
/// smallest keys suffices).  The smallest key of an entry is computed on
/// first use, so it is computed only for entries of equal weight.
class TopWeightedLess {

    // DATA
    const AdaptiveRadixTree_Imp *d_tree_p;  // tree searched

    // PRIVATE ACCESSORS

    /// Return the key of the leaf having the smallest key in the subtree of
    /// the specified `entry`, computing (and storing in `entry`) that leaf
    /// on first use.
    bsl::string_view firstKey(TopWeightedEntry& entry) const;

  public:
    // CREATORS

    /// Create a comparator for the entries of the specified `tree`.
    explicit TopWeightedLess(const AdaptiveRadixTree_Imp *tree);

    // ACCESSORS

    /// Return `true` if the specified `lhs` has a lower priority than the
    /// specified `rhs`, and `false` otherwise.
    bool operator()(TopWeightedEntry& lhs, TopWeightedEntry& rhs) const;
};

                          // ---------------------
                          // class TopWeightedLess
                          // ---------------------

// PRIVATE ACCESSORS
bsl::string_view TopWeightedLess::firstKey(TopWeightedEntry& entry) const
{
    if (!entry.d_first_p) {
        entry.d_first_p = AdaptiveRadixTree_ImpNodeUtil::minimum(
                                                              entry.d_node_p);
    }
    return d_tree_p->leafKey(entry.d_first_p);
}

// CREATORS
TopWeightedLess::TopWeightedLess(const AdaptiveRadixTree_Imp *tree)
: d_tree_p(tree)
{
}

// ACCESSORS
bool TopWeightedLess::operator()(TopWeightedEntry& lhs,
                                 TopWeightedEntry& rhs) const
{
    if (lhs.d_weight != rhs.d_weight) {
        return lhs.d_weight < rhs.d_weight;                           // RETURN
    }
    return firstKey(rhs) < firstKey(lhs);
}

/// Append to the specified `heap`, and push onto the heap order defined by
/// the specified `less`, an entry for the specified `node`.
void pushEntry(bsl::vector<TopWeightedEntry> *heap,
               const TopWeightedLess&         less,
               Node                          *node)
{
    TopWeightedEntry entry = { node, node->d_weight, 0 };
    heap->push_back(entry);
    bsl::push_heap(heap->begin(), heap->end(), less);
}

}  // close unnamed namespace

                      // -------------------------------
                      // class AdaptiveRadixTree_ImpNode
                      // -------------------------------

// PUBLIC CLASS DATA
const bsl::uint16_t AdaptiveRadixTree_ImpNode::k_TERMINAL_SLOT;

                    // ------------------------------------
                    // class AdaptiveRadixTree_ImpInnerNode
                    // ------------------------------------

// PUBLIC CLASS DATA
const bsl::size_t AdaptiveRadixTree_ImpInnerNode::k_MAX_PREFIX_LENGTH;

                     // --------------------------------
                     // class AdaptiveRadixTree_ImpNode4
                     // --------------------------------

// PUBLIC CLASS DATA
const int AdaptiveRadixTree_ImpNode4::k_CAPACITY;

                     // ---------------------------------
                     // class AdaptiveRadixTree_ImpNode16
                     // ---------------------------------

// PUBLIC CLASS DATA
const int AdaptiveRadixTree_ImpNode16::k_CAPACITY;
const int AdaptiveRadixTree_ImpNode16::k_SHRINK_SIZE;

                     // ---------------------------------
                     // class AdaptiveRadixTree_ImpNode48
                     // ---------------------------------

// PUBLIC CLASS DATA
const int AdaptiveRadixTree_ImpNode48::k_CAPACITY;
const int AdaptiveRadixTree_ImpNode48::k_SHRINK_SIZE;

                     // ----------------------------------
                     // class AdaptiveRadixTree_ImpNode256
                     // ----------------------------------

// PUBLIC CLASS DATA
const int AdaptiveRadixTree_ImpNode256::k_CAPACITY;
const int AdaptiveRadixTree_ImpNode256::k_SHRINK_SIZE;

                   // -----------------------------------
                   // struct AdaptiveRadixTree_ImpNodeUtil
                   // -----------------------------------

// CLASS METHODS

void AdaptiveRadixTree_ImpNodeUtil::addChild(InnerNode     *node,
                                             unsigned char  byte,
                                             Node          *child)
{
    BSLS_ASSERT_SAFE(node);
    BSLS_ASSERT_SAFE(child);
    BSLS_ASSERT_SAFE(!isFull(node));
    BSLS_ASSERT_SAFE(!findChild(node, byte));

    switch (node->d_type) {
      case Node::e_NODE4: {
        Node4 *n = cast<Node4>(node);
        insertSorted(n->d_keys, n->d_children, n->d_numChildren, byte, child);
      } break;
      case Node::e_NODE16: {
        Node16 *n = cast<Node16>(node);
        insertSorted(n->d_keys, n->d_children, n->d_numChildren, byte, child);
      } break;
      case Node::e_NODE48: {
        Node48 *n   = cast<Node48>(node);
        int     pos = 0;
        while (n->d_children[pos]) {
            ++pos;
        }
        n->d_children[pos]     = child;
        n->d_childIndex[byte]  = static_cast<unsigned char>(pos + 1);
      } break;
      default: {
        BSLS_ASSERT_SAFE(Node::e_NODE256 == node->d_type);

        cast<Node256>(node)->d_children[byte] = child;
      } break;
    }

    ++node->d_numChildren;
    child->d_parent_p = node;
    child->d_slot     = byte;
}

int AdaptiveRadixTree_ImpNodeUtil::capacity(int type)
{
    switch (type) {
      case Node::e_NODE4:  return Node4::k_CAPACITY;                  // RETURN
      case Node::e_NODE16: return Node16::k_CAPACITY;                 // RETURN
      case Node::e_NODE48: return Node48::k_CAPACITY;                 // RETURN
      default: {
        BSLS_ASSERT_SAFE(Node::e_NODE256 == type);
      } break;
    }
    return Node256::k_CAPACITY;
}

AdaptiveRadixTree_ImpNode *
AdaptiveRadixTree_ImpNodeUtil::childAfter(const InnerNode *node, int byte)
{
    BSLS_ASSERT_SAFE(node);
    BSLS_ASSERT_SAFE(-1 <= byte);
    BSLS_ASSERT_SAFE(byte <= 255);

    switch (node->d_type) {
      case Node::e_NODE4: {
        const Node4 *n = cast<Node4>(node);
        for (int i = 0; i < n->d_numChildren; ++i) {
            if (n->d_keys[i] > byte) {
                return n->d_children[i];                              // RETURN
            }
        }
      } break;
      case Node::e_NODE16: {
        const Node16 *n = cast<Node16>(node);
        for (int i = 0; i < n->d_numChildren; ++i) {
            if (n->d_keys[i] > byte) {
                return n->d_children[i];                              // RETURN
            }
        }
      } break;
      case Node::e_NODE48: {
        const Node48 *n = cast<Node48>(node);
        for (int b = byte + 1; b < 256; ++b) {
            if (n->d_childIndex[b]) {
                return n->d_children[n->d_childIndex[b] - 1];         // RETURN
            }
        }
      } break;
      default: {
        BSLS_ASSERT_SAFE(Node::e_NODE256 == node->d_type);

        const Node256 *n = cast<Node256>(node);
        for (int b = byte + 1; b < 256; ++b) {
            if (n->d_children[b]) {
                return n->d_children[b];                              // RETURN
            }
        }
      } break;
    }
    return 0;
}

AdaptiveRadixTree_ImpNode *
AdaptiveRadixTree_ImpNodeUtil::childBefore(const InnerNode *node, int byte)
{
    BSLS_ASSERT_SAFE(node);
    BSLS_ASSERT_SAFE(0 <= byte);
    BSLS_ASSERT_SAFE(byte <= 256);

    switch (node->d_type) {
      case Node::e_NODE4: {
        const Node4 *n = cast<Node4>(node);
        for (int i = n->d_numChildren - 1; i >= 0; --i) {
            if (n->d_keys[i] < byte) {
                return n->d_children[i];                              // RETURN
            }
        }
      } break;
      case Node::e_NODE16: {
        const Node16 *n = cast<Node16>(node);
        for (int i = n->d_numChildren - 1; i >= 0; --i) {
            if (n->d_keys[i] < byte) {
                return n->d_children[i];                              // RETURN
            }
        }
      } break;
      case Node::e_NODE48: {
        const Node48 *n = cast<Node48>(node);
        for (int b = byte - 1; b >= 0; --b) {
            if (n->d_childIndex[b]) {
                return n->d_children[n->d_childIndex[b] - 1];         // RETURN
            }
        }
      } break;
      default: {
        BSLS_ASSERT_SAFE(Node::e_NODE256 == node->d_type);

        const Node256 *n = cast<Node256>(node);
        for (int b = byte - 1; b >= 0; --b) {
            if (n->d_children[b]) {
                return n->d_children[b];                              // RETURN
            }
        }
      } break;
    }
    return 0;
}

AdaptiveRadixTree_ImpInnerNode *
AdaptiveRadixTree_ImpNodeUtil::copyToNewNode(InnerNode             *node,
                                             int                    type,
                                             const allocator_type&  allocator)
{
    BSLS_ASSERT_SAFE(node);
    BSLS_ASSERT_SAFE(node->d_numChildren <= capacity(type));

    InnerNode *result = createNode(type, allocator);  // only throwing step

    result->d_parent_p     = node->d_parent_p;
    result->d_slot         = node->d_slot;
    result->d_weight       = node->d_weight;
    result->d_prefixLength = node->d_prefixLength;
    bsl::memcpy(result->d_prefix, node->d_prefix, k_MAX_PREFIX);

    result->d_terminal_p = node->d_terminal_p;
    if (result->d_terminal_p) {
        result->d_terminal_p->d_parent_p = result;
    }

    for (Node *child = childAfter(node, -1);
         child;
         child = childAfter(node, child->d_slot)) {
        // Note that `addChild` changes `child->d_slot` only to the same
        // value, so the iteration over `node` is unaffected.

        addChild(result, static_cast<unsigned char>(child->d_slot), child);
    }

    return result;
}

AdaptiveRadixTree_ImpInnerNode *
AdaptiveRadixTree_ImpNodeUtil::createNode(int                   type,
                                          const allocator_type& allocator)
{
    switch (type) {
      case Node::e_NODE4: {
        return createTypedNode<Node4>(type, allocator);               // RETURN
      }
      case Node::e_NODE16: {
        return createTypedNode<Node16>(type, allocator);              // RETURN
      }
      case Node::e_NODE48: {
        return createTypedNode<Node48>(type, allocator);              // RETURN
      }
      default: {
        BSLS_ASSERT_SAFE(Node::e_NODE256 == type);
      } break;
    }
    return createTypedNode<Node256>(type, allocator);
}

void AdaptiveRadixTree_ImpNodeUtil::destroyNode(
                                            InnerNode             *node,
                                            const allocator_type&  allocator)
{
    BSLS_ASSERT_SAFE(node);

    switch (node->d_type) {
      case Node::e_NODE4: {
        bslma::AllocatorUtil::deallocateObject(allocator, cast<Node4>(node));
      } break;
      case Node::e_NODE16: {
        bslma::AllocatorUtil::deallocateObject(allocator, cast<Node16>(node));
      } break;
      case Node::e_NODE48: {
        bslma::AllocatorUtil::deallocateObject(allocator, cast<Node48>(node));
      } break;
      default: {
        BSLS_ASSERT_SAFE(Node::e_NODE256 == node->d_type);

        bslma::AllocatorUtil::deallocateObject(allocator,
                                               cast<Node256>(node));
      } break;
    }
}

AdaptiveRadixTree_ImpNode *
AdaptiveRadixTree_ImpNodeUtil::findChild(const InnerNode *node,
                                         unsigned char    byte)
{
    BSLS_ASSERT_SAFE(node);

    switch (node->d_type) {
      case Node::e_NODE4: {
        const Node4 *n = cast<Node4>(node);
        const int    i = findKeyIndex(n->d_keys, n->d_numChildren, byte);
        return i < 0 ? 0 : n->d_children[i];                          // RETURN
      }
      case Node::e_NODE16: {
        const Node16 *n = cast<Node16>(node);
        const int     i = findKeyIndex16(n->d_keys, n->d_numChildren, byte);
        return i < 0 ? 0 : n->d_children[i];                          // RETURN
      }
      case Node::e_NODE48: {
        const Node48 *n = cast<Node48>(node);
        const int     i = n->d_childIndex[byte];
        return i ? n->d_children[i - 1] : 0;                          // RETURN
      }
      default: {
        BSLS_ASSERT_SAFE(Node::e_NODE256 == node->d_type);
      } break;
    }
    return cast<Node256>(node)->d_children[byte];
}

AdaptiveRadixTree_ImpNode *AdaptiveRadixTree_ImpNodeUtil::maximum(Node *node)
{
    BSLS_ASSERT_SAFE(node);

    while (Node::e_LEAF != node->d_type) {
        InnerNode *inner = static_cast<InnerNode *>(node);
        Node      *child = childBefore(inner, 256);
        if (!child) {
            BSLS_ASSERT_SAFE(inner->d_terminal_p);

            return inner->d_terminal_p;                               // RETURN
        }
        node = child;
    }
    return node;
}

AdaptiveRadixTree_ImpNode *AdaptiveRadixTree_ImpNodeUtil::minimum(Node *node)
{
    BSLS_ASSERT_SAFE(node);

    while (Node::e_LEAF != node->d_type) {
        InnerNode *inner = static_cast<InnerNode *>(node);
        if (inner->d_terminal_p) {
            return inner->d_terminal_p;                               // RETURN
        }
        node = childAfter(inner, -1);

        BSLS_ASSERT_SAFE(node);
    }
    return node;
}

AdaptiveRadixTree_ImpNode *AdaptiveRadixTree_ImpNodeUtil::next(Node *leaf)
{
    BSLS_ASSERT_SAFE(leaf);

    Node *node = leaf;
    while (node->d_parent_p) {
        InnerNode *parent = node->d_parent_p;
        Node      *child  = childAfter(parent,
                                       Node::k_TERMINAL_SLOT == node->d_slot
                                       ? -1
                                       : static_cast<int>(node->d_slot));
        if (child) {
            return minimum(child);                                    // RETURN
        }
        node = parent;
    }
    return 0;
}

AdaptiveRadixTree_ImpNode *AdaptiveRadixTree_ImpNodeUtil::previous(Node *leaf)
{
    BSLS_ASSERT_SAFE(leaf);

    Node *node = leaf;
    while (node->d_parent_p) {
        InnerNode *parent = node->d_parent_p;
        if (Node::k_TERMINAL_SLOT != node->d_slot) {
            Node *child = childBefore(parent, node->d_slot);
            if (child) {
                return maximum(child);                                // RETURN
            }
            if (parent->d_terminal_p) {
                return parent->d_terminal_p;                          // RETURN
            }
        }
        node = parent;
    }
    return 0;
}

bool AdaptiveRadixTree_ImpNodeUtil::recomputeWeight(InnerNode *node)
{
    BSLS_ASSERT_SAFE(node);

    bsl::uint32_t weight = node->d_terminal_p ? node->d_terminal_p->d_weight
                                              : 0;
    int           length;
    Node *const  *children = childArray(node, &length);

    for (int i = 0; i < length; ++i) {
        if (children[i] && children[i]->d_weight > weight) {
            weight = children[i]->d_weight;
        }
    }

    if (weight == node->d_weight) {
        return false;                                                 // RETURN
    }
    node->d_weight = weight;
    return true;
}

void AdaptiveRadixTree_ImpNodeUtil::removeChild(InnerNode     *node,
                                                unsigned char  byte)
{
    BSLS_ASSERT_SAFE(node);
    BSLS_ASSERT_SAFE(findChild(node, byte));

    switch (node->d_type) {
      case Node::e_NODE4: {
        Node4 *n = cast<Node4>(node);
        removeSorted(n->d_keys,
                     n->d_children,
                     n->d_numChildren,
                     findKeyIndex(n->d_keys, n->d_numChildren, byte));
      } break;
      case Node::e_NODE16: {
        Node16 *n = cast<Node16>(node);
        removeSorted(n->d_keys,
                     n->d_children,
                     n->d_numChildren,
                     findKeyIndex16(n->d_keys, n->d_numChildren, byte));
      } break;
      case Node::e_NODE48: {
        Node48 *n = cast<Node48>(node);
        n->d_children[n->d_childIndex[byte] - 1] = 0;
        n->d_childIndex[byte]                    = 0;
      } break;
      default: {
        BSLS_ASSERT_SAFE(Node::e_NODE256 == node->d_type);

        cast<Node256>(node)->d_children[byte] = 0;
      } break;
    }

    --node->d_numChildren;
}

void AdaptiveRadixTree_ImpNodeUtil::replaceChild(InnerNode     *node,
                                                 unsigned char  byte,
                                                 Node          *child)
{
    BSLS_ASSERT_SAFE(node);
    BSLS_ASSERT_SAFE(child);
    BSLS_ASSERT_SAFE(findChild(node, byte));

    switch (node->d_type) {
      case Node::e_NODE4: {
        Node4 *n = cast<Node4>(node);
        n->d_children[findKeyIndex(n->d_keys, n->d_numChildren, byte)] =
                                                                         child;
      } break;
      case Node::e_NODE16: {
        Node16 *n = cast<Node16>(node);
        n->d_children[findKeyIndex16(n->d_keys, n->d_numChildren, byte)] =
                                                                         child;
      } break;
      case Node::e_NODE48: {
        Node48 *n = cast<Node48>(node);
        n->d_children[n->d_childIndex[byte] - 1] = child;
      } break;
      default: {
        BSLS_ASSERT_SAFE(Node::e_NODE256 == node->d_type);

        cast<Node256>(node)->d_children[byte] = child;
      } break;
    }

    child->d_parent_p = node;
    child->d_slot     = byte;
}

                        // ---------------------------
                        // class AdaptiveRadixTree_Imp
                        // ---------------------------

// PRIVATE MANIPULATORS
void AdaptiveRadixTree_Imp::replaceInParent(Node *oldNode, Node *newNode)
{
    BSLS_ASSERT_SAFE(oldNode);
    BSLS_ASSERT_SAFE(newNode);

    InnerNode *parent = oldNode->d_parent_p;
    if (!parent) {
        BSLS_ASSERT_SAFE(d_root_p == oldNode);

        d_root_p           = newNode;
        newNode->d_parent_p = 0;
        newNode->d_slot     = 0;
    }
    else if (Node::k_TERMINAL_SLOT == oldNode->d_slot) {
        parent->d_terminal_p = newNode;
        newNode->d_parent_p  = parent;
        newNode->d_slot      = Node::k_TERMINAL_SLOT;
    }
    else {
        NodeUtil::replaceChild(parent,
                               static_cast<unsigned char>(oldNode->d_slot),
                               newNode);
    }
}

void AdaptiveRadixTree_Imp::restructureAfterRemoval(InnerNode *node)
{
    BSLS_ASSERT_SAFE(node);

    if (0 == node->d_numChildren) {
        // Only the terminal leaf remains: it replaces `node` (lazy
        // expansion).

        Node *terminal = node->d_terminal_p;

        BSLS_ASSERT_SAFE(terminal);

        replaceInParent(node, terminal);
        NodeUtil::destroyNode(node, d_allocator);
        return;                                                       // RETURN
    }

    if (1 == node->d_numChildren && !node->d_terminal_p) {
        // A single child remains: it replaces `node`.  If the child is an
        // inner node, the prefix of `node` and the child's key byte are
        // prepended to the child's prefix (path compression).

        Node *child = NodeUtil::childAfter(node, -1);

        BSLS_ASSERT_SAFE(child);

        if (Node::e_LEAF != child->d_type) {
            InnerNode     *inner = static_cast<InnerNode *>(child);
            unsigned char  buffer[k_MAX_PREFIX];
            bsl::size_t    n = bsl::min(node->d_prefixLength, k_MAX_PREFIX);

            bsl::memcpy(buffer, node->d_prefix, n);
            if (n < k_MAX_PREFIX) {
                buffer[n++] = static_cast<unsigned char>(child->d_slot);
            }
            const bsl::size_t m = bsl::min(inner->d_prefixLength,
                                           k_MAX_PREFIX - n);
            bsl::memcpy(buffer + n, inner->d_prefix, m);
            n += m;

            bsl::memcpy(inner->d_prefix, buffer, n);
            inner->d_prefixLength += node->d_prefixLength + 1;
        }

        replaceInParent(node, child);
        NodeUtil::destroyNode(node, d_allocator);
        return;                                                       // RETURN
    }

    int newType = -1;
    switch (node->d_type) {
      case Node::e_NODE16: {
        if (node->d_numChildren <= AdaptiveRadixTree_ImpNode16::k_SHRINK_SIZE)
        {
            newType = Node::e_NODE4;
        }
      } break;
      case Node::e_NODE48: {
        if (node->d_numChildren <= AdaptiveRadixTree_ImpNode48::k_SHRINK_SIZE)
        {
            newType = Node::e_NODE16;
        }
      } break;
      case Node::e_NODE256: {
        if (node->d_numChildren <=
                                  AdaptiveRadixTree_ImpNode256::k_SHRINK_SIZE)
        {
            newType = Node::e_NODE48;
        }
      } break;
      default: {
      } break;
    }

    if (newType >= 0) {
        // Shrinking is an optimization: if allocation fails, keep the larger
        // node so that erasure does not throw.

        BSLS_TRY {
            InnerNode *smaller = NodeUtil::copyToNewNode(node,
                                                         newType,
                                                         d_allocator);
            replaceInParent(node, smaller);
            NodeUtil::destroyNode(node, d_allocator);
        }
        BSLS_CATCH(...) {
        }
    }
}

// PRIVATE ACCESSORS
unsigned char AdaptiveRadixTree_Imp::prefixByte(const InnerNode *node,
                                                bsl::size_t      index,
                                                bsl::size_t      depth) const
{
    BSLS_ASSERT_SAFE(node);
    BSLS_ASSERT_SAFE(index < node->d_prefixLength);

    if (index < k_MAX_PREFIX) {
        return node->d_prefix[index];                                 // RETURN
    }

    const bsl::string_view key = d_leafKey(
                       NodeUtil::minimum(const_cast<InnerNode *>(node)));
    return static_cast<unsigned char>(key[depth + index]);
}

bsl::size_t AdaptiveRadixTree_Imp::prefixMismatch(
                                       const InnerNode         *node,
                                       const bsl::string_view&  key,
                                       bsl::size_t              depth) const
{
    BSLS_ASSERT_SAFE(node);
    BSLS_ASSERT_SAFE(depth <= key.size());

    const bsl::size_t maxCmp = bsl::min(node->d_prefixLength,
                                        key.size() - depth);
    const bsl::size_t stored = bsl::min(maxCmp, k_MAX_PREFIX);

    for (bsl::size_t i = 0; i < stored; ++i) {
        if (node->d_prefix[i] != static_cast<unsigned char>(key[depth + i])) {
            return i;                                                 // RETURN
        }
    }

    if (maxCmp > k_MAX_PREFIX) {
        const bsl::string_view leafKey = d_leafKey(
                             NodeUtil::minimum(const_cast<InnerNode *>(node)));
        for (bsl::size_t i = k_MAX_PREFIX; i < maxCmp; ++i) {
            if (leafKey[depth + i] != key[depth + i]) {
                return i;                                             // RETURN
            }
        }
    }

    return maxCmp;
}

// CREATORS
AdaptiveRadixTree_Imp::AdaptiveRadixTree_Imp(LeafKeyFunction       leafKey,
                                             LeafDeleter           leafDeleter,
                                             const allocator_type& allocator)
: d_root_p(0)
, d_numLeaves(0)
, d_leafKey(leafKey)
, d_leafDeleter(leafDeleter)
, d_allocator(allocator)
{
    BSLS_ASSERT_SAFE(leafKey);
    BSLS_ASSERT_SAFE(leafDeleter);
}

AdaptiveRadixTree_Imp::~AdaptiveRadixTree_Imp()
{
    clear();
}

// MANIPULATORS
void AdaptiveRadixTree_Imp::clear()
{
    if (!d_root_p) {
        return;                                                       // RETURN
    }

    // Post-order traversal: destroy the first (deepest, leftmost) entry,
    // then continue with the minimum of its next sibling or, if it has none,
    // with its parent (all of whose entries have then been destroyed).  The
    // parent's arrays are read, but not modified, after a child is
    // destroyed.

    Node *node = NodeUtil::minimum(d_root_p);
    while (node) {
        InnerNode     *parent = node->d_parent_p;
        bsl::uint16_t  slot   = node->d_slot;

        if (Node::e_LEAF == node->d_type) {
            d_leafDeleter(node, d_allocator);
        }
        else {
            NodeUtil::destroyNode(static_cast<InnerNode *>(node),
                                  d_allocator);
        }

        if (!parent) {
            break;
        }

        Node *sibling = NodeUtil::childAfter(parent,
                                             Node::k_TERMINAL_SLOT == slot
                                             ? -1
                                             : static_cast<int>(slot));
        node = sibling ? NodeUtil::minimum(sibling) : parent;
    }

    d_root_p    = 0;
    d_numLeaves = 0;
}

void AdaptiveRadixTree_Imp::eraseLeaf(Node *leaf)
{
    BSLS_ASSERT_SAFE(leaf);
    BSLS_ASSERT_SAFE(Node::e_LEAF == leaf->d_type);
    BSLS_ASSERT_SAFE(0 < d_numLeaves);

    InnerNode *parent = leaf->d_parent_p;
    if (!parent) {
        BSLS_ASSERT_SAFE(d_root_p == leaf);

        d_root_p = 0;
    }
    else if (Node::k_TERMINAL_SLOT == leaf->d_slot) {
        parent->d_terminal_p = 0;
    }
    else {
        NodeUtil::removeChild(parent,
                              static_cast<unsigned char>(leaf->d_slot));
    }

    --d_numLeaves;
    d_leafDeleter(leaf, d_allocator);

    if (parent) {
        restructureAfterRemoval(parent);
    }
}

void AdaptiveRadixTree_Imp::eraseWeightedLeaf(Node *leaf)
{
    BSLS_ASSERT_SAFE(leaf);
    BSLS_ASSERT_SAFE(Node::e_LEAF == leaf->d_type);

    InnerNode *parent = leaf->d_parent_p;
    if (!parent || leaf->d_weight < parent->d_weight) {
        // The maximum weight of no subtree changes.  Note that a node that
        // `eraseLeaf` shrinks copies the (unchanged) weight of `parent`, and
        // that a node that replaces `parent` has the weight of its own
        // subtree.

        eraseLeaf(leaf);
        return;                                                       // RETURN
    }

    // `leaf` may hold the maximum weight of `parent` and of nodes above it.
    // `parent` may be destroyed by `eraseLeaf`, so find what replaces it
    // through its own parent.

    const bsl::uint32_t  weight      = leaf->d_weight;
    InnerNode           *grandparent = parent->d_parent_p;
    const unsigned char  slot        = static_cast<unsigned char>(
                                                             parent->d_slot);

    eraseLeaf(leaf);

    Node *node = grandparent ? NodeUtil::findChild(grandparent, slot)
                             : d_root_p;

    BSLS_ASSERT_SAFE(node);

    if (Node::e_LEAF != node->d_type) {
        NodeUtil::recomputeWeight(static_cast<InnerNode *>(node));
    }
    if (node->d_weight == weight) {
        return;                                                       // RETURN
    }

    for (InnerNode *p = grandparent;
         p && p->d_weight == weight && NodeUtil::recomputeWeight(p);
         p = p->d_parent_p) {
    }
}

void AdaptiveRadixTree_Imp::insertLeaf(const InsertLocation&  location,
                                       Node                  *leaf)
{
    BSLS_ASSERT_SAFE(leaf);
    BSLS_ASSERT_SAFE(Node::e_LEAF == leaf->d_type);

    const bsl::string_view key   = d_leafKey(leaf);
    const bsl::size_t      depth = location.d_depth;

    switch (location.d_kind) {
      case InsertLocation::e_EMPTY_TREE: {
        BSLS_ASSERT_SAFE(!d_root_p);

        d_root_p         = leaf;
        leaf->d_parent_p = 0;
        leaf->d_slot     = 0;
      } break;
      case InsertLocation::e_SPLIT_LEAF:
      case InsertLocation::e_SPLIT_PREFIX: {
        // A new `Node4` replaces `d_node_p`, taking as its prefix the first
        // `d_mismatch` bytes (shared by the new key and `d_node_p`), and
        // holding both `d_node_p` (adjusted) and the new leaf.

        Node              *old      = location.d_node_p;
        const bsl::size_t  mismatch = location.d_mismatch;

        BSLS_ASSERT_SAFE(old);
        BSLS_ASSERT_SAFE(depth + mismatch <= key.size());

        // Gather the bytes of `old` needed after the split *before* any
        // modification (they may come from a leaf below `old`).

        unsigned char oldByte = 0;
        unsigned char oldPrefix[k_MAX_PREFIX];
        bsl::size_t   oldPrefixLength = 0;
        bool          oldIsTerminal   = false;

        if (InsertLocation::e_SPLIT_LEAF == location.d_kind) {
            BSLS_ASSERT_SAFE(Node::e_LEAF == old->d_type);

            const bsl::string_view oldKey = d_leafKey(old);
            if (oldKey.size() == depth + mismatch) {
                oldIsTerminal = true;
            }
            else {
                oldByte = static_cast<unsigned char>(oldKey[depth + mismatch]);
            }
        }
        else {
            BSLS_ASSERT_SAFE(Node::e_LEAF != old->d_type);

            const InnerNode *inner = static_cast<InnerNode *>(old);

            BSLS_ASSERT_SAFE(mismatch < inner->d_prefixLength);

            oldByte         = prefixByte(inner, mismatch, depth);
            oldPrefixLength = inner->d_prefixLength - mismatch - 1;

            const bsl::size_t n = bsl::min(oldPrefixLength, k_MAX_PREFIX);
            for (bsl::size_t i = 0; i < n; ++i) {
                oldPrefix[i] = prefixByte(inner, mismatch + 1 + i, depth);
            }
        }

        InnerNode *node = NodeUtil::createNode(Node::e_NODE4, d_allocator);

        // No exception can be thrown after this point.

        node->d_prefixLength = mismatch;
        bsl::memcpy(node->d_prefix,
                    key.data() + depth,
                    bsl::min(mismatch, k_MAX_PREFIX));

        replaceInParent(old, node);

        if (oldIsTerminal) {
            node->d_terminal_p = old;
            old->d_parent_p    = node;
            old->d_slot        = Node::k_TERMINAL_SLOT;
        }
        else {
            if (Node::e_LEAF != old->d_type) {
                InnerNode *inner = static_cast<InnerNode *>(old);
                inner->d_prefixLength = oldPrefixLength;
                bsl::memcpy(inner->d_prefix,
                            oldPrefix,
                            bsl::min(oldPrefixLength, k_MAX_PREFIX));
            }
            NodeUtil::addChild(node, oldByte, old);
        }

        if (key.size() == depth + mismatch) {
            BSLS_ASSERT_SAFE(!oldIsTerminal);

            node->d_terminal_p = leaf;
            leaf->d_parent_p   = node;
            leaf->d_slot       = Node::k_TERMINAL_SLOT;
        }
        else {
            NodeUtil::addChild(
                         node,
                         static_cast<unsigned char>(key[depth + mismatch]),
                         leaf);
        }
      } break;
      case InsertLocation::e_SET_TERMINAL: {
        InnerNode *node = static_cast<InnerNode *>(location.d_node_p);

        BSLS_ASSERT_SAFE(node);
        BSLS_ASSERT_SAFE(Node::e_LEAF != node->d_type);
        BSLS_ASSERT_SAFE(!node->d_terminal_p);

        node->d_terminal_p = leaf;
        leaf->d_parent_p   = node;
        leaf->d_slot       = Node::k_TERMINAL_SLOT;
      } break;
      default: {
        BSLS_ASSERT_SAFE(InsertLocation::e_ADD_CHILD == location.d_kind);

        InnerNode *node = static_cast<InnerNode *>(location.d_node_p);

        BSLS_ASSERT_SAFE(node);
        BSLS_ASSERT_SAFE(Node::e_LEAF != node->d_type);
        BSLS_ASSERT_SAFE(depth < key.size());

        if (NodeUtil::isFull(node)) {
            InnerNode *larger = NodeUtil::copyToNewNode(node,
                                                        node->d_type + 1,
                                                        d_allocator);
            replaceInParent(node, larger);
            NodeUtil::destroyNode(node, d_allocator);
            node = larger;
        }
        NodeUtil::addChild(node,
                           static_cast<unsigned char>(key[depth]),
                           leaf);
      } break;
    }

    ++d_numLeaves;
}

void AdaptiveRadixTree_Imp::insertWeightedLeaf(
                                          const InsertLocation&  location,
                                          Node                  *leaf)
{
    BSLS_ASSERT_SAFE(leaf);

    insertLeaf(location, leaf);

    InnerNode *parent = leaf->d_parent_p;
    if (!parent) {
        return;                                                       // RETURN
    }

    const bsl::uint32_t weight = leaf->d_weight;

    if (InsertLocation::e_SPLIT_LEAF   == location.d_kind
     || InsertLocation::e_SPLIT_PREFIX == location.d_kind) {
        // `parent` is a new `Node4` (of weight 0) holding `leaf` and the
        // node it split, whose weight its ancestors already account for.

        NodeUtil::recomputeWeight(parent);
    }
    else if (parent->d_weight < weight) {
        parent->d_weight = weight;
    }

    for (InnerNode *p = parent->d_parent_p;
         p && p->d_weight < weight;
         p = p->d_parent_p) {
        p->d_weight = weight;
    }
}

void AdaptiveRadixTree_Imp::setLeafWeight(Node *leaf, bsl::uint32_t weight)
{
    BSLS_ASSERT_SAFE(leaf);
    BSLS_ASSERT_SAFE(Node::e_LEAF == leaf->d_type);

    const bsl::uint32_t oldWeight = leaf->d_weight;

    leaf->d_weight = weight;

    if (oldWeight < weight) {
        for (InnerNode *p = leaf->d_parent_p;
             p && p->d_weight < weight;
             p = p->d_parent_p) {
            p->d_weight = weight;
        }
    }
    else {
        // Only nodes whose maximum was `oldWeight` can change.

        for (InnerNode *p = leaf->d_parent_p;
             p && p->d_weight == oldWeight && NodeUtil::recomputeWeight(p);
             p = p->d_parent_p) {
        }
    }
}

void AdaptiveRadixTree_Imp::swap(AdaptiveRadixTree_Imp& other)
{
    BSLS_ASSERT_SAFE(d_allocator   == other.d_allocator);
    BSLS_ASSERT_SAFE(d_leafKey     == other.d_leafKey);
    BSLS_ASSERT_SAFE(d_leafDeleter == other.d_leafDeleter);

    using bsl::swap;
    swap(d_root_p,    other.d_root_p);
    swap(d_numLeaves, other.d_numLeaves);
}

// ACCESSORS
AdaptiveRadixTree_ImpNode *
AdaptiveRadixTree_Imp::find(const bsl::string_view& key) const
{
    Node        *node  = d_root_p;
    bsl::size_t  depth = 0;

    while (node) {
        if (Node::e_LEAF == node->d_type) {
            return d_leafKey(node) == key ? node : 0;                 // RETURN
        }

        const InnerNode   *inner  = static_cast<InnerNode *>(node);
        const bsl::size_t  length = inner->d_prefixLength;

        if (length) {
            // Optimistic (hybrid) prefix check: compare the stored bytes and
            // skip the rest; the final key comparison at the leaf validates
            // the skipped bytes.

            if (key.size() - depth < length) {
                return 0;                                             // RETURN
            }
            if (0 != bsl::memcmp(inner->d_prefix,
                                 key.data() + depth,
                                 bsl::min(length, k_MAX_PREFIX))) {
                return 0;                                             // RETURN
            }
            depth += length;
        }

        if (depth == key.size()) {
            node = inner->d_terminal_p;
        }
        else {
            node = NodeUtil::findChild(
                                   inner,
                                   static_cast<unsigned char>(key[depth]));
            ++depth;
        }
    }
    return 0;
}

AdaptiveRadixTree_ImpNode *AdaptiveRadixTree_Imp::findInsertLocation(
                                    InsertLocation          *location,
                                    const bsl::string_view&  key) const
{
    BSLS_ASSERT_SAFE(location);

    location->d_node_p   = 0;
    location->d_depth    = 0;
    location->d_mismatch = 0;

    if (!d_root_p) {
        location->d_kind = InsertLocation::e_EMPTY_TREE;
        return 0;                                                     // RETURN
    }

    Node        *node  = d_root_p;
    bsl::size_t  depth = 0;

    while (true) {
        if (Node::e_LEAF == node->d_type) {
            const bsl::string_view leafKey = d_leafKey(node);
            if (leafKey == key) {
                return node;                                          // RETURN
            }

            // Lazy expansion: the leaf is split into a `Node4` whose prefix
            // is the remaining common prefix of the two keys.

            BSLS_ASSERT_SAFE(depth <= leafKey.size());
            BSLS_ASSERT_SAFE(depth <= key.size());

            const bsl::size_t maxCmp = bsl::min(leafKey.size(), key.size());
            bsl::size_t       i      = depth;
            while (i < maxCmp && leafKey[i] == key[i]) {
                ++i;
            }

            location->d_kind     = InsertLocation::e_SPLIT_LEAF;
            location->d_node_p   = node;
            location->d_depth    = depth;
            location->d_mismatch = i - depth;
            return 0;                                                 // RETURN
        }

        InnerNode         *inner    = static_cast<InnerNode *>(node);
        const bsl::size_t  mismatch = prefixMismatch(inner, key, depth);

        if (mismatch < inner->d_prefixLength) {
            location->d_kind     = InsertLocation::e_SPLIT_PREFIX;
            location->d_node_p   = node;
            location->d_depth    = depth;
            location->d_mismatch = mismatch;
            return 0;                                                 // RETURN
        }

        depth += inner->d_prefixLength;

        if (depth == key.size()) {
            if (inner->d_terminal_p) {
                BSLS_ASSERT_SAFE(d_leafKey(inner->d_terminal_p) == key);

                return inner->d_terminal_p;                           // RETURN
            }
            location->d_kind   = InsertLocation::e_SET_TERMINAL;
            location->d_node_p = node;
            location->d_depth  = depth;
            return 0;                                                 // RETURN
        }

        Node *child = NodeUtil::findChild(
                                   inner,
                                   static_cast<unsigned char>(key[depth]));
        if (!child) {
            location->d_kind   = InsertLocation::e_ADD_CHILD;
            location->d_node_p = node;
            location->d_depth  = depth;
            return 0;                                                 // RETURN
        }

        node = child;
        ++depth;
    }
}

AdaptiveRadixTree_ImpNode *
AdaptiveRadixTree_Imp::findPrefixSubtree(const bsl::string_view& prefix) const
{
    Node        *node  = d_root_p;
    bsl::size_t  depth = 0;

    while (node) {
        if (Node::e_LEAF == node->d_type) {
            const bsl::string_view leafKey = d_leafKey(node);
            if (leafKey.size() >= prefix.size()
             && 0 == bsl::memcmp(leafKey.data(),
                                 prefix.data(),
                                 prefix.size())) {
                return node;                                          // RETURN
            }
            return 0;                                                 // RETURN
        }

        InnerNode         *inner     = static_cast<InnerNode *>(node);
        const bsl::size_t  available = prefix.size() - depth;
        const bsl::size_t  mismatch  = prefixMismatch(inner, prefix, depth);

        if (mismatch < bsl::min(inner->d_prefixLength, available)) {
            return 0;                                                 // RETURN
        }

        if (inner->d_prefixLength >= available) {
            // `prefix` is exhausted: every key of this subtree begins with
            // it.

            return node;                                              // RETURN
        }

        depth += inner->d_prefixLength;
        node   = NodeUtil::findChild(
                                  inner,
                                  static_cast<unsigned char>(prefix[depth]));
        ++depth;
    }
    return 0;
}

void AdaptiveRadixTree_Imp::findTopWeighted(
                                     bsl::vector<Node *>     *result,
                                     const bsl::string_view&  prefix,
                                     bsl::size_t              k) const
{
    BSLS_ASSERT(result);

    // Best-first search: the frontier is a max-heap of disjoint subtrees
    // ordered by weight (then key).  The weight of a subtree is that of one
    // of its leaves, and no leaf of a subtree weighs more, so a leaf at the
    // top of the heap is the next leaf in the requested order, and a subtree
    // is expanded only if its weight is at least that of the `k`th leaf
    // found.

    bsl::vector<Node *> leaves(result->get_allocator());
    Node               *start = k ? findPrefixSubtree(prefix) : 0;

    if (start) {
        bsl::vector<TopWeightedEntry> heap(result->get_allocator());
        const TopWeightedLess         less(this);

        pushEntry(&heap, less, start);
        while (!heap.empty() && leaves.size() < k) {
            bsl::pop_heap(heap.begin(), heap.end(), less);
            Node *node = heap.back().d_node_p;
            heap.pop_back();

            if (Node::e_LEAF == node->d_type) {
                leaves.push_back(node);
                continue;                                           // CONTINUE
            }

            const InnerNode *inner = static_cast<InnerNode *>(node);
            if (inner->d_terminal_p) {
                pushEntry(&heap, less, inner->d_terminal_p);
            }

            int          length;
            Node *const *children = childArray(inner, &length);
            for (int i = 0; i < length; ++i) {
                if (children[i]) {
                    pushEntry(&heap, less, children[i]);
                }
            }
        }
    }

    result->swap(leaves);
}

AdaptiveRadixTree_ImpNode *
AdaptiveRadixTree_Imp::lowerBound(const bsl::string_view& key) const
{
    Node        *node  = d_root_p;
    bsl::size_t  depth = 0;

    while (node) {
        if (Node::e_LEAF == node->d_type) {
            return d_leafKey(node).compare(key) >= 0
                   ? node
                   : NodeUtil::next(node);                            // RETURN
        }

        InnerNode         *inner    = static_cast<InnerNode *>(node);
        const bsl::size_t  mismatch = prefixMismatch(inner, key, depth);

        if (mismatch < inner->d_prefixLength) {
            // Either `key` ends within the prefix (every key of the subtree
            // is greater), or the bytes differ.

            if (depth + mismatch == key.size()
             || prefixByte(inner, mismatch, depth) >
                     static_cast<unsigned char>(key[depth + mismatch])) {
                return NodeUtil::minimum(node);                       // RETURN
            }
            return NodeUtil::next(NodeUtil::maximum(node));           // RETURN
        }

        depth += inner->d_prefixLength;

        if (depth == key.size()) {
            return NodeUtil::minimum(node);                           // RETURN
        }

        const unsigned char byte  = static_cast<unsigned char>(key[depth]);
        Node               *child = NodeUtil::findChild(inner, byte);
        if (!child) {
            child = NodeUtil::childAfter(inner, byte);
            return child ? NodeUtil::minimum(child)
                         : NodeUtil::next(NodeUtil::maximum(node));   // RETURN
        }

        node = child;
        ++depth;
    }
    return 0;
}

void AdaptiveRadixTree_Imp::prefixRange(
                                     Node                    **first,
                                     Node                    **last,
                                     const bsl::string_view&   prefix) const
{
    BSLS_ASSERT_SAFE(first);
    BSLS_ASSERT_SAFE(last);

    Node        *node  = d_root_p;
    bsl::size_t  depth = 0;

    while (node) {
        if (Node::e_LEAF == node->d_type) {
            const bsl::string_view leafKey = d_leafKey(node);
            if (leafKey.size() >= prefix.size()
             && 0 == bsl::memcmp(leafKey.data(),
                                 prefix.data(),
                                 prefix.size())) {
                *first = node;
                *last  = NodeUtil::next(node);
                return;                                               // RETURN
            }
            break;
        }

        InnerNode         *inner     = static_cast<InnerNode *>(node);
        const bsl::size_t  available = prefix.size() - depth;
        const bsl::size_t  mismatch  = prefixMismatch(inner, prefix, depth);

        if (mismatch < bsl::min(inner->d_prefixLength, available)) {
            break;
        }

        if (inner->d_prefixLength >= available) {
            // `prefix` is exhausted: every key of this subtree begins with
            // it.

            *first = NodeUtil::minimum(node);
            *last  = NodeUtil::next(NodeUtil::maximum(node));
            return;                                                   // RETURN
        }

        depth += inner->d_prefixLength;
        node   = NodeUtil::findChild(
                                  inner,
                                  static_cast<unsigned char>(prefix[depth]));
        ++depth;
    }

    *first = *last = lowerBound(prefix);
}

AdaptiveRadixTree_ImpNode *
AdaptiveRadixTree_Imp::upperBound(const bsl::string_view& key) const
{
    Node *node = lowerBound(key);
    if (node && d_leafKey(node) == key) {
        node = NodeUtil::next(node);
    }
    return node;
}

}  // close package namespace
}  // close enterprise namespace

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
