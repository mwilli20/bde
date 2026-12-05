// bdlc_adaptiveradixtree_imp.t.cpp                                   -*-C++-*-
#include <bdlc_adaptiveradixtree_imp.h>

#include <bslim_testutil.h>

#include <bslma_allocatorutil.h>
#include <bslma_default.h>
#include <bslma_testallocator.h>
#include <bslma_testallocatorexception.h>

#include <bsls_asserttest.h>
#include <bsls_types.h>

#include <bsl_algorithm.h>
#include <bsl_cstdio.h>
#include <bsl_cstdint.h>
#include <bsl_cstdlib.h>
#include <bsl_cstring.h>
#include <bsl_iostream.h>
#include <bsl_map.h>
#include <bsl_string.h>
#include <bsl_string_view.h>
#include <bsl_vector.h>

using namespace BloombergLP;
using namespace bsl;

// ============================================================================
//                             TEST PLAN
// ----------------------------------------------------------------------------
//                              Overview
//                              --------
// The component under test provides the type-independent node types, node
// utilities, and tree algorithms of an adaptive radix tree.  The node
// utilities are tested directly on nodes of each type holding stand-in
// children.  The tree (`AdaptiveRadixTree_Imp`) is tested with a minimal
// leaf type defined by this driver; after every modification, a checker
// verifies every structural invariant (parent links and slots, child
// counts, node types within their size bounds, no inner node with a single
// entry, stored prefix bytes, and that every leaf's key matches its path),
// and the leaves, in iteration order, are compared with a sorted model.
//
// The private manipulators and accessors (`replaceInParent`,
// `restructureAfterRemoval`, `prefixByte`, `prefixMismatch`) are tested
// through the public methods whose cases are listed with them below.
// ----------------------------------------------------------------------------
// AdaptiveRadixTree_ImpNodeUtil
// [ 2] void addChild(InnerNode *node, unsigned char byte, Node *child);
// [ 2] int capacity(int type);
// [ 2] InnerNode *createNode(int type, const allocator_type& allocator);
// [ 3] InnerNode *copyToNewNode(InnerNode *, int, const allocator_type&);
// [ 2] void destroyNode(InnerNode *node, const allocator_type& a);
// [ 2] void removeChild(InnerNode *node, unsigned char byte);
// [ 2] void replaceChild(InnerNode *node, unsigned char, Node *child);
// [ 2] Node *childAfter(const InnerNode *node, int byte);
// [ 2] Node *childBefore(const InnerNode *node, int byte);
// [ 2] Node *findChild(const InnerNode *node, unsigned char byte);
// [ 2] bool isFull(const InnerNode *node);
// [ 5] Node *maximum(Node *node);
// [ 5] Node *minimum(Node *node);
// [ 5] Node *next(Node *leaf);
// [ 5] Node *previous(Node *leaf);
// [11] bool recomputeWeight(InnerNode *node);
//
// AdaptiveRadixTree_Imp
// [ 4] AdaptiveRadixTree_Imp(LeafKeyFunction, LeafDeleter, const alloc&);
// [ 4] ~AdaptiveRadixTree_Imp();
// [ 7] void clear();
// [ 6] void eraseLeaf(Node *leaf);
// [11] void eraseWeightedLeaf(Node *leaf);
// [ 4] void insertLeaf(const InsertLocation& location, Node *leaf);
// [11] void insertWeightedLeaf(const InsertLocation&, Node *leaf);
// [11] void setLeafWeight(Node *leaf, bsl::uint32_t weight);
// [ 7] void swap(AdaptiveRadixTree_Imp& other);
// [ 4] Node *find(const string_view& key) const;
// [ 4] Node *findInsertLocation(Location *, const string_view&) const;
// [11] Node *findPrefixSubtree(const string_view& prefix) const;
// [11] void findTopWeighted(vector<Node*> *, const string_view&, size_t);
// [ 5] Node *first() const;
// [ 5] Node *last() const;
// [ 4] string_view leafKey(const Node *leaf) const;
// [ 8] Node *lowerBound(const string_view& key) const;
// [ 8] void prefixRange(Node **, Node **, const string_view&) const;
// [ 4] Node *root() const;
// [ 4] size_t size() const;
// [ 8] Node *upperBound(const string_view& key) const;
// [ 4] allocator_type get_allocator() const;
// [ 4] void replaceInParent(Node *oldNode, Node *newNode);
// [ 6] void restructureAfterRemoval(InnerNode *node);
// [ 4] unsigned char prefixByte(const InnerNode *, size_t, size_t);
// [ 4] size_t prefixMismatch(const InnerNode *, string_view, size_t);
// ----------------------------------------------------------------------------
// [ 1] BREATHING TEST
// [ 9] CONCERN: exception safety of `insertLeaf` and `eraseLeaf`
// [10] CONCERN: precondition violations are detected
// [11] CONCERN: the weight costs no memory (`sizeof(InnerNode) == 48`)
// [11] CONCERN: exception safety of the weighted operations
// [12] USAGE EXAMPLE (none: the component is not for direct client use)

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

bslma::Allocator *g_scratch_p = 0;  // allocator for strings built by helpers

// ============================================================================
//                  GLOBAL TYPEDEFS/CONSTANTS FOR TESTING
// ----------------------------------------------------------------------------

typedef bdlc::AdaptiveRadixTree_Imp               Obj;
typedef bdlc::AdaptiveRadixTree_ImpNode           Node;
typedef bdlc::AdaptiveRadixTree_ImpInnerNode      InnerNode;
typedef bdlc::AdaptiveRadixTree_ImpNode4          Node4;
typedef bdlc::AdaptiveRadixTree_ImpNode16         Node16;
typedef bdlc::AdaptiveRadixTree_ImpNode48         Node48;
typedef bdlc::AdaptiveRadixTree_ImpNode256        Node256;
typedef bdlc::AdaptiveRadixTree_ImpNodeUtil       Util;
typedef bdlc::AdaptiveRadixTree_ImpInsertLocation Location;
typedef bsl::allocator<>                          Alloc;
typedef bsl::vector<bsl::string>                  Model;  // sorted keys

// ============================================================================
//                       HELPER FUNCTIONS FOR TESTING
// ----------------------------------------------------------------------------

namespace {

/// This `struct` is the leaf type used to test the tree.  The key bytes
/// are stored after the object, in the same block.
struct TestLeaf : Node {

    // DATA
    bsl::size_t d_length;  // length of the key
};

/// Return the key of the specified `leaf`.
bsl::string_view testLeafKey(const Node *leaf)
{
    const TestLeaf *p = static_cast<const TestLeaf *>(leaf);
    return bsl::string_view(reinterpret_cast<const char *>(p + 1),
                            p->d_length);
}

/// Destroy the specified `leaf` and return its memory to the specified
/// `allocator`.
void testLeafDelete(Node *leaf, const Alloc& allocator)
{
    TestLeaf *p = static_cast<TestLeaf *>(leaf);
    bslma::AllocatorUtil::deallocateBytes(allocator,
                                          p,
                                          sizeof(TestLeaf) + p->d_length);
}

/// Return a new leaf having the specified `key`, allocated from the
/// specified `allocator`.
TestLeaf *makeLeaf(const bsl::string_view& key, const Alloc& allocator)
{
    TestLeaf *p = static_cast<TestLeaf *>(
                  bslma::AllocatorUtil::allocateBytes(allocator,
                                                      sizeof(TestLeaf)
                                                                + key.size()));
    p->d_parent_p = 0;
    p->d_slot     = 0;
    p->d_type     = Node::e_LEAF;
    p->d_length   = key.size();
    if (key.size()) {
        bsl::memcpy(p + 1, key.data(), key.size());
    }
    return p;
}

/// Insert the specified `key` into the specified `tree` and return `true`,
/// or return `false` (and leave `tree` unchanged) if `key` is already
/// present.  Optionally specify `kind`, into which the kind of insertion
/// location is loaded.  If an exception is thrown, `tree` is unchanged and
/// no memory is leaked.
bool insertKey(Obj *tree, const bsl::string_view& key, int *kind = 0)
{
    Location location;
    if (tree->findInsertLocation(&location, key)) {
        return false;                                                 // RETURN
    }
    if (kind) {
        *kind = location.d_kind;
    }
    TestLeaf *leaf = makeLeaf(key, tree->get_allocator());
    try {
        tree->insertLeaf(location, leaf);
    }
    catch (...) {
        testLeafDelete(leaf, tree->get_allocator());
        throw;
    }
    return true;
}

/// Erase the specified `key` from the specified `tree` and return `true`,
/// or return `false` if `key` is not present.
bool eraseKey(Obj *tree, const bsl::string_view& key)
{
    Node *leaf = tree->find(key);
    if (!leaf) {
        return false;                                                 // RETURN
    }
    tree->eraseLeaf(leaf);
    return true;
}

/// Return the number of entries (children and terminal leaf) of the
/// specified `node`.
int numEntries(const InnerNode *node)
{
    return node->d_numChildren + (node->d_terminal_p ? 1 : 0);
}

/// Return the smallest number of children a node of the specified `type`
/// may have after any sequence of insertions and erasures (that did not
/// fail to allocate).
int minChildren(int type)
{
    switch (type) {
      case Node::e_NODE16:  return Node16::k_SHRINK_SIZE + 1;         // RETURN
      case Node::e_NODE48:  return Node48::k_SHRINK_SIZE + 1;         // RETURN
      case Node::e_NODE256: return Node256::k_SHRINK_SIZE + 1;        // RETURN
      default: break;
    }
    return 0;
}

/// Verify the invariants of the subtree rooted at the specified `node`,
/// whose path from the root is the specified `path`, having the specified
/// `parent` and `slot`; append the keys of its leaves, in iteration order,
/// to the specified `keys`; and return the number of errors found.  If the
/// specified `strict` is `true`, also require that each node has more
/// children than the shrink threshold of its type.
int verifySubtree(bsl::vector<bsl::string> *keys,
                  const Obj&                tree,
                  const Node               *node,
                  const InnerNode          *parent,
                  int                       slot,
                  const bsl::string&        path,
                  bool                      strict)
{
    int errors = 0;
    if (node->d_parent_p != parent) {
        ++errors;
    }
    if (parent && node->d_slot != slot) {
        ++errors;
    }

    if (Node::e_LEAF == node->d_type) {
        const bsl::string_view key = tree.leafKey(node);
        if (key.size() < path.size()
         || key.substr(0, path.size()) != bsl::string_view(path)) {
            ++errors;
        }
        if (Node::k_TERMINAL_SLOT == slot && key.size() != path.size()) {
            ++errors;
        }
        keys->push_back(bsl::string(key, g_scratch_p));
        return errors;                                                // RETURN
    }

    const InnerNode *inner = static_cast<const InnerNode *>(node);
    if (numEntries(inner) < 2) {
        ++errors;
    }
    if (inner->d_numChildren > Util::capacity(inner->d_type)) {
        ++errors;
    }
    if (strict && inner->d_numChildren < minChildren(inner->d_type)) {
        ++errors;
    }

    // The full prefix is that of the minimum leaf, beginning at the path.

    const bsl::string_view minKey =
                  tree.leafKey(Util::minimum(const_cast<InnerNode *>(inner)));
    if (minKey.size() < path.size() + inner->d_prefixLength) {
        return errors + 1;                                            // RETURN
    }
    const bsl::size_t stored = bsl::min(inner->d_prefixLength,
                                        InnerNode::k_MAX_PREFIX_LENGTH);
    if (0 != bsl::memcmp(inner->d_prefix,
                         minKey.data() + path.size(),
                         stored)) {
        ++errors;
    }
    bsl::string nodePath(path, g_scratch_p);
    nodePath.append(minKey.data() + path.size(), inner->d_prefixLength);

    if (inner->d_terminal_p) {
        errors += verifySubtree(keys,
                                tree,
                                inner->d_terminal_p,
                                inner,
                                Node::k_TERMINAL_SLOT,
                                nodePath,
                                strict);
    }

    int count = 0;
    for (int b = 0; b < 256; ++b) {
        const Node *child = Util::findChild(inner,
                                            static_cast<unsigned char>(b));
        if (child) {
            ++count;
            bsl::string childPath(nodePath, g_scratch_p);
            childPath.push_back(static_cast<char>(b));
            errors += verifySubtree(keys,
                                    tree,
                                    child,
                                    inner,
                                    b,
                                    childPath,
                                    strict);
        }
    }
    if (count != inner->d_numChildren) {
        ++errors;
    }
    return errors;
}

/// Return `true` if the specified `tree` satisfies every structural
/// invariant and holds exactly the keys of the specified sorted `model`,
/// in iteration order (forward and backward), and `false` otherwise.
/// Optionally specify `strict`: if `false`, nodes may have as few children
/// as their type's shrink threshold (after a failed shrink).
bool verify(const Obj& tree, const Model& model, bool strict = true)
{
    bsl::vector<bsl::string> keys(g_scratch_p);
    int                      errors = 0;
    if (tree.root()) {
        errors = verifySubtree(&keys,
                               tree,
                               tree.root(),
                               0,
                               0,
                               bsl::string(g_scratch_p),
                               strict);
    }
    if (errors || keys != model || tree.size() != model.size()) {
        return false;                                                 // RETURN
    }

    // Iteration with `next` and `previous`.

    bsl::size_t i = 0;
    for (Node *p = tree.first(); p; p = Util::next(p), ++i) {
        if (i >= model.size() || tree.leafKey(p) != model[i]) {
            return false;                                             // RETURN
        }
    }
    if (i != model.size()) {
        return false;                                                 // RETURN
    }
    for (Node *p = tree.last(); p; p = Util::previous(p)) {
        if (0 == i || tree.leafKey(p) != model[--i]) {
            return false;                                             // RETURN
        }
    }
    return 0 == i;
}

/// Insert the specified `key` into the specified sorted `model`, if not
/// present.
void modelInsert(Model *model, const bsl::string& key)
{
    Model::iterator it = bsl::lower_bound(model->begin(), model->end(), key);
    if (it == model->end() || *it != key) {
        model->insert(it, key);
    }
}

/// Remove the specified `key` from the specified sorted `model`, if
/// present.
void modelErase(Model *model, const bsl::string& key)
{
    Model::iterator it = bsl::lower_bound(model->begin(), model->end(), key);
    if (it != model->end() && *it == key) {
        model->erase(it);
    }
}

/// Return a pseudo-random number using (and updating) the specified
/// `state`.
unsigned int nextRandom(unsigned int *state)
{
    *state = *state * 1103515245U + 12345U;
    return (*state >> 8) & 0xFFFFFF;
}

/// Load into the specified `result` a pseudo-random key using the specified
/// `state`: 0 to 10 bytes from a 5-letter alphabet including 0x00 and 0xFF,
/// sometimes preceded by a stem of 9 to 11 bytes (longer than the 8 prefix
/// bytes stored in a node).
void randomKey(bsl::string *result, unsigned int *state)
{
    static const char k_ALPHABET[] = { 'a', 'b', '\0', '\xFF', 'm' };

    result->clear();
    const unsigned int r = nextRandom(state);
    if (0 == r % 2) {
        result->append("stemstemstem", 9 + (r / 2) % 3);
    }
    const unsigned int length = nextRandom(state) % 11;
    for (unsigned int i = 0; i < length; ++i) {
        result->push_back(k_ALPHABET[nextRandom(state) % 5]);
    }
}

/// Return the node type that holds the specified `numChildren` children
/// after growth by insertion.
int grownType(int numChildren)
{
    return numChildren <= 4  ? Node::e_NODE4
         : numChildren <= 16 ? Node::e_NODE16
         : numChildren <= 48 ? Node::e_NODE48
         :                     Node::e_NODE256;
}

typedef bsl::map<bsl::string, bsl::uint32_t> WeightModel;  // key -> weight

/// Insert the specified `key` having the specified `weight` into the
/// specified `tree` using `insertWeightedLeaf`, and return `true`, or
/// return `false` (and leave `tree` unchanged) if `key` is already present.
/// If an exception is thrown, `tree` is unchanged and no memory is leaked.
bool insertWeightedKey(Obj                     *tree,
                       const bsl::string_view&  key,
                       bsl::uint32_t            weight)
{
    Location location;
    if (tree->findInsertLocation(&location, key)) {
        return false;                                                 // RETURN
    }
    TestLeaf *leaf = makeLeaf(key, tree->get_allocator());
    leaf->d_weight = weight;
    try {
        tree->insertWeightedLeaf(location, leaf);
    }
    catch (...) {
        testLeafDelete(leaf, tree->get_allocator());
        throw;
    }
    return true;
}

/// Erase the specified `key` from the specified `tree` using
/// `eraseWeightedLeaf`, and return `true`, or return `false` if `key` is
/// not present.
bool eraseWeightedKey(Obj *tree, const bsl::string_view& key)
{
    Node *leaf = tree->find(key);
    if (!leaf) {
        return false;                                                 // RETURN
    }
    tree->eraseWeightedLeaf(leaf);
    return true;
}

/// Return the number of inner nodes of the subtree rooted at the specified
/// `node` whose weight is not the maximum of the weights of their entries,
/// plus the number of leaves whose weight differs from that of their key in
/// the specified `model`, using the specified `tree` to obtain keys.
int verifyWeightsRec(const Obj&         tree,
                     const Node        *node,
                     const WeightModel& model)
{
    if (Node::e_LEAF == node->d_type) {
        WeightModel::const_iterator it =
                     model.find(bsl::string(tree.leafKey(node), g_scratch_p));
        return it == model.end() || it->second != node->d_weight ? 1 : 0;
                                                                      // RETURN
    }
    const InnerNode *inner  = static_cast<const InnerNode *>(node);
    int              errors = 0;
    bsl::uint32_t    max    = 0;
    if (inner->d_terminal_p) {
        max     = inner->d_terminal_p->d_weight;
        errors += verifyWeightsRec(tree, inner->d_terminal_p, model);
    }
    for (int b = 0; b < 256; ++b) {
        const Node *child = Util::findChild(inner,
                                            static_cast<unsigned char>(b));
        if (child) {
            max     = bsl::max(max, child->d_weight);
            errors += verifyWeightsRec(tree, child, model);
        }
    }
    return errors + (max == inner->d_weight ? 0 : 1);
}

/// Return `true` if the specified `tree` satisfies every structural
/// invariant (see `verify`), holds exactly the keys of the specified
/// `model` with their weights, and every inner node's weight is the maximum
/// weight of its subtree, and `false` otherwise.  Optionally specify
/// `strict` (see `verify`).
bool verifyWeighted(const Obj&         tree,
                    const WeightModel& model,
                    bool               strict = true)
{
    Model keys(g_scratch_p);
    for (WeightModel::const_iterator it = model.begin();
         it != model.end();
         ++it) {
        keys.push_back(it->first);
    }
    if (!verify(tree, keys, strict)) {
        return false;                                                 // RETURN
    }
    return !tree.root() || 0 == verifyWeightsRec(tree, tree.root(), model);
}

/// This `struct` is an element of the brute-force top-k computation.
struct WeightedKey {
    bsl::uint32_t    d_weight;
    bsl::string_view d_key;  // refers to a key of the model

    /// Return `true` if this element precedes the specified `rhs` in the
    /// order of `findTopWeighted` (decreasing weight, then increasing key).
    bool operator<(const WeightedKey& rhs) const
    {
        return d_weight != rhs.d_weight ? d_weight > rhs.d_weight
                                        : d_key < rhs.d_key;
    }
};

/// Return `true` if `findTopWeighted` on the specified `tree` for the
/// specified `prefix` and `k` returns the same leaves, in the same order,
/// as a brute-force computation on the specified `model`, and `false`
/// otherwise.  Also check that `findPrefixSubtree(prefix)` returns the
/// subtree holding exactly the keys of `model` beginning with `prefix`.
bool checkTopWeighted(const Obj&              tree,
                      const WeightModel&      model,
                      const bsl::string_view& prefix,
                      bsl::size_t             k)
{
    bsl::vector<WeightedKey> expected(g_scratch_p);
    Model                    matching(g_scratch_p);
    for (WeightModel::const_iterator it = model.begin();
         it != model.end();
         ++it) {
        if (it->first.size() >= prefix.size()
         && bsl::string_view(it->first).substr(0, prefix.size()) == prefix) {
            WeightedKey e = { it->second, it->first };
            expected.push_back(e);
            matching.push_back(it->first);
        }
    }
    bsl::sort(expected.begin(), expected.end());
    if (expected.size() > k) {
        expected.erase(expected.begin() + k, expected.end());
    }

    bsl::vector<Node *> result(g_scratch_p);
    result.push_back(0);  // discarded by `findTopWeighted`
    tree.findTopWeighted(&result, prefix, k);
    if (result.size() != expected.size()) {
        return false;                                                 // RETURN
    }
    for (bsl::size_t i = 0; i < result.size(); ++i) {
        if (tree.leafKey(result[i]) != expected[i].d_key
         || result[i]->d_weight != expected[i].d_weight) {
            return false;                                             // RETURN
        }
    }

    Node *subtree = tree.findPrefixSubtree(prefix);
    if (!subtree) {
        return matching.empty();                                      // RETURN
    }
    Node        *last = Util::maximum(subtree);
    bsl::size_t  i    = 0;
    for (Node *p = Util::minimum(subtree); ; p = Util::next(p), ++i) {
        if (i >= matching.size() || tree.leafKey(p) != matching[i]) {
            return false;                                             // RETURN
        }
        if (p == last) {
            break;
        }
    }
    return i + 1 == matching.size();
}

}  // close unnamed namespace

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

    // Scratch memory (models, key strings) comes from this allocator.

    bslma::TestAllocator sa("scratch", veryVeryVeryVerbose);
    g_scratch_p = &sa;

    switch (test) { case 0:  // Zero is always the leading case.
      case 12: {
        // --------------------------------------------------------------------
        // USAGE EXAMPLE
        //   This component is not intended for direct client use and has no
        //   usage example.
        //
        // Concerns:
        // 1. N/A
        //
        // Plan:
        // 1. N/A
        //
        // Testing:
        //   USAGE EXAMPLE (none: the component is not for direct client use)
        // --------------------------------------------------------------------

        if (verbose) printf("\nUSAGE EXAMPLE"
                            "\n=============\n");
      } break;
      case 11: {
        // --------------------------------------------------------------------
        // TESTING WEIGHTED OPERATIONS
        //
        // Concerns:
        // 1. The weight occupies padding: `sizeof(Node)` and
        //    `sizeof(InnerNode)` are 16 and 48 on 64-bit platforms (so
        //    `bdlc::AdaptiveRadixTree` pays no memory for weights).
        //
        // 2. `createNode` creates a node of weight 0, and `copyToNewNode`
        //    copies the weight.
        //
        // 3. `recomputeWeight` sets the weight of a node of each type to the
        //    maximum of the weights of its terminal leaf and children (0 if
        //    none), and returns whether it changed.
        //
        // 4. After every `insertWeightedLeaf`, `eraseWeightedLeaf`, and
        //    `setLeafWeight` (raising, lowering, or keeping the weight), the
        //    weight of every inner node is the maximum weight of its
        //    subtree, including after splits of leaves and prefixes, growth,
        //    shrinkage, and replacement of a node by its last entry.
        //
        // 5. `findPrefixSubtree` returns the root of the subtree holding
        //    exactly the keys beginning with the prefix (including the empty
        //    prefix and prefixes ending inside a compressed path longer than
        //    the 8 stored bytes), or 0 if there are none.
        //
        // 6. `findTopWeighted` returns the `k` heaviest leaves having the
        //    prefix, by decreasing weight and then increasing key, for `k`
        //    of 0, 1, and more than the number of matches, discarding the
        //    previous contents of `result`.
        //
        // 7. `findTopWeighted` takes temporary memory from the allocator of
        //    `result` only, and leaves `result` unchanged if an exception is
        //    thrown; `insertWeightedLeaf` leaves the tree unchanged if an
        //    exception is thrown, and `eraseWeightedLeaf` does not throw if
        //    shrinking a node fails.
        //
        // Plan:
        // 1. Check `sizeof` on 64-bit platforms.  (C-1)
        //
        // 2. Create a node of each type, check its weight, give it stand-in
        //    leaves of various weights, and check `recomputeWeight` and
        //    `copyToNewNode` (to a larger type).  (C-2,3)
        //
        // 3. For several seeds and weight ranges (including ranges small
        //    enough to cause many ties), apply random weighted insertions,
        //    erasures, and weight changes, and after each verify the tree
        //    and its weights against a model; periodically compare
        //    `findTopWeighted` and `findPrefixSubtree` with a brute-force
        //    computation for random prefixes and `k`.  Then erase every key.
        //    (C-4..6)
        //
        // 4. Build trees whose nodes are of each type and repeat the
        //    comparison, with all weights equal and with distinct weights.
        //    (C-4..6)
        //
        // 5. Use a separate allocator for the result of `findTopWeighted`,
        //    and run `insertWeightedLeaf`, `eraseWeightedLeaf`, and
        //    `findTopWeighted` within the exception-test macros.  (C-7)
        //
        // Testing:
        //   bool recomputeWeight(InnerNode *node);
        //   void eraseWeightedLeaf(Node *leaf);
        //   void insertWeightedLeaf(const InsertLocation&, Node *leaf);
        //   void setLeafWeight(Node *leaf, bsl::uint32_t weight);
        //   Node *findPrefixSubtree(const string_view& prefix) const;
        //   void findTopWeighted(vector<Node*> *, const string_view&, size_t);
        //   CONCERN: the weight costs no memory (`sizeof(InnerNode) == 48`)
        //   CONCERN: exception safety of the weighted operations
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING WEIGHTED OPERATIONS"
                            "\n===========================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        if (verbose) printf("\tLayout.\n");
        if (8 == sizeof(void *)) {
            ASSERTV(sizeof(Node), 16 == sizeof(Node));
            ASSERTV(sizeof(InnerNode), 48 == sizeof(InnerNode));
        }

        if (verbose) printf("\t`recomputeWeight` and `copyToNewNode`.\n");
        {
            static const int TYPES[] = { Node::e_NODE4,
                                         Node::e_NODE16,
                                         Node::e_NODE48,
                                         Node::e_NODE256 };
            for (int ti = 0; ti < 4; ++ti) {
                const int  TYPE = TYPES[ti];
                const int  CAP  = Util::capacity(TYPE);
                InnerNode *n    = Util::createNode(TYPE, &oa);
                ASSERTV(TYPE, 0 == n->d_weight);
                ASSERTV(TYPE, false == Util::recomputeWeight(n));

                bsl::vector<TestLeaf> leaves(CAP + 1, &sa);
                for (int i = 0; i <= CAP; ++i) {
                    leaves[i].d_type   = Node::e_LEAF;
                    leaves[i].d_weight = static_cast<bsl::uint32_t>(
                                                         (i * 37 + 11) % 101);
                }
                leaves[CAP].d_weight = 0xFFFFFFFFU;

                bsl::uint32_t max = 0;
                for (int i = 0; i < CAP; ++i) {
                    // Spread the key bytes to exercise `Node48` indexing.

                    Util::addChild(n,
                                   static_cast<unsigned char>(255 - i),
                                   &leaves[i]);
                    const bool changed = leaves[i].d_weight > max;
                    max = bsl::max(max, leaves[i].d_weight);
                    ASSERTV(TYPE, i, changed == Util::recomputeWeight(n));
                    ASSERTV(TYPE, i, max == n->d_weight);
                }
                ASSERTV(TYPE, false == Util::recomputeWeight(n));

                n->d_terminal_p        = &leaves[CAP];
                leaves[CAP].d_parent_p = n;
                ASSERTV(TYPE, true == Util::recomputeWeight(n));
                ASSERTV(TYPE, 0xFFFFFFFFU == n->d_weight);

                if (Node::e_NODE256 != TYPE) {
                    InnerNode *m = Util::copyToNewNode(n, TYPE + 1, &oa);
                    ASSERTV(TYPE, 0xFFFFFFFFU == m->d_weight);
                    Util::destroyNode(m, &oa);
                }
                InnerNode *m = Util::copyToNewNode(n, TYPE, &oa);
                ASSERTV(TYPE, 0xFFFFFFFFU == m->d_weight);

                m->d_terminal_p = 0;
                ASSERTV(TYPE, true == Util::recomputeWeight(m));
                ASSERTV(TYPE, max == m->d_weight);
                Util::removeChild(m, 255);
                Util::recomputeWeight(m);
                bsl::uint32_t max2 = 0;
                for (int i = 1; i < CAP; ++i) {
                    max2 = bsl::max(max2, leaves[i].d_weight);
                }
                ASSERTV(TYPE, max2 == m->d_weight);
                Util::destroyNode(m, &oa);
                Util::destroyNode(n, &oa);
            }
            ASSERT(0 == oa.numBlocksInUse());
        }

        if (verbose) printf("\tRandom operations against a model.\n");
        {
            static const bsl::uint32_t MODULI[] = { 1, 3, 1000, 0 };
                                                       // 0: full 32-bit range
            for (int mi = 0; mi < 4; ++mi) {
            for (unsigned int seed = 1; seed <= 2; ++seed) {
                const bsl::uint32_t MOD   = MODULI[mi];
                unsigned int        state = seed * 7919 + mi;
                Obj                 mX(&testLeafKey, &testLeafDelete, &oa);
                const Obj&          X = mX;
                WeightModel         model(&sa);
                bsl::string         key(&sa);

                for (int op = 0; op < 1500; ++op) {
                    randomKey(&key, &state);
                    const unsigned int  r = nextRandom(&state) % 10;
                    bsl::uint32_t       w = (nextRandom(&state) << 8)
                                          ^ nextRandom(&state);
                    if (MOD) {
                        w %= MOD;
                    }
                    if (r < 5) {
                        const bool isNew = 0 == model.count(key);
                        ASSERTV(mi, seed, op,
                                isNew == insertWeightedKey(&mX, key, w));
                        if (isNew) {
                            model[key] = w;
                        }
                    }
                    else if (r < 7) {
                        ASSERTV(mi, seed, op,
                                (0 != model.erase(key))
                                               == eraseWeightedKey(&mX, key));
                    }
                    else if (!model.empty()) {
                        // Change the weight of a present key: raise, lower,
                        // or keep it.

                        WeightModel::iterator it = model.lower_bound(key);
                        if (it == model.end()) {
                            it = model.begin();
                        }
                        const bsl::uint32_t nw = 0 == r % 3 ? it->second : w;
                        mX.setLeafWeight(X.find(it->first), nw);
                        it->second = nw;
                    }
                    ASSERTV(mi, seed, op, verifyWeighted(X, model));

                    if (0 == op % 10) {
                        static const bsl::size_t KS[] = { 0, 1, 2, 5, 1000 };

                        bsl::string prefix(key, &sa);
                        prefix.resize(nextRandom(&state) % (key.size() + 1));
                        for (int ki = 0; ki < 5; ++ki) {
                            ASSERTV(mi, seed, op, prefix, KS[ki],
                                 checkTopWeighted(X, model, prefix, KS[ki]));
                        }
                        ASSERTV(mi, seed, op,
                                checkTopWeighted(X, model, "", 3));
                    }
                }
                while (!model.empty()) {
                    const bsl::string k(model.begin()->first, &sa);
                    ASSERTV(mi, seed, eraseWeightedKey(&mX, k));
                    model.erase(model.begin());
                    ASSERTV(mi, seed, verifyWeighted(X, model));
                }
                ASSERTV(mi, seed, 0 == X.size());
            }
            }
            ASSERT(0 == oa.numBlocksInUse());
        }

        if (verbose) printf("\tNodes of each type.\n");
        {
            static const int NUMS[] = { 2, 4, 5, 16, 17, 48, 49, 256 };
            for (int ni = 0; ni < 8; ++ni) {
            for (int distinct = 0; distinct < 2; ++distinct) {
                const int   N = NUMS[ni];
                Obj         mX(&testLeafKey, &testLeafDelete, &oa);
                const Obj&  X = mX;
                WeightModel model(&sa);

                for (int i = 0; i < N; ++i) {
                    // Keys "stemstemstem" + byte + "xy"; one key ends at
                    // the branching position (a terminal leaf).

                    bsl::string key("stemstemstem", &sa);
                    key.push_back(static_cast<char>((i * 97) % 256));
                    key.append("xy");
                    const bsl::uint32_t w = distinct
                                     ? static_cast<bsl::uint32_t>(i * 13 % N)
                                     : 7;
                    ASSERTV(N, i, insertWeightedKey(&mX, key, w));
                    model[key] = w;
                }
                ASSERTV(N, insertWeightedKey(&mX, "stemstemstem", 5));
                model["stemstemstem"] = 5;
                ASSERTV(N, verifyWeighted(X, model));

                static const char *PREFIXES[] = { "", "s", "stemstem",
                                                  "stemstemste",
                                                  "stemstemstem",
                                                  "stemstemstemx", "t" };
                for (int pi = 0; pi < 7; ++pi) {
                    for (bsl::size_t k = 0; k <= 4; ++k) {
                        ASSERTV(N, pi, k, checkTopWeighted(X,
                                                           model,
                                                           PREFIXES[pi],
                                                           k));
                    }
                    ASSERTV(N, pi, checkTopWeighted(X,
                                                    model,
                                                    PREFIXES[pi],
                                                    300));
                }

                // Lower the heaviest leaves one at a time, then erase.

                for (int i = 0; i < N; ++i) {
                    bsl::vector<Node *> top(&sa);
                    X.findTopWeighted(&top, "", 1);
                    ASSERTV(N, 1 == top.size());
                    const bsl::string k(X.leafKey(top[0]), &sa);
                    mX.setLeafWeight(top[0], 0);
                    model[k] = 0;
                    ASSERTV(N, i, verifyWeighted(X, model));
                }
                for (int i = 0; i < N; ++i) {
                    bsl::string key("stemstemstem", &sa);
                    key.push_back(static_cast<char>((i * 97) % 256));
                    key.append("xy");
                    ASSERTV(N, i, eraseWeightedKey(&mX, key));
                    model.erase(key);
                    ASSERTV(N, i, verifyWeighted(X, model));
                    ASSERTV(N, i, checkTopWeighted(X, model, "stem", 3));
                }
            }
            }
            ASSERT(0 == oa.numBlocksInUse());
        }

        if (verbose) printf("\tAllocators and exception safety.\n");
        {
            bslma::TestAllocator ra("result", veryVeryVeryVerbose);
            Obj                  mX(&testLeafKey, &testLeafDelete, &oa);
            const Obj&           X = mX;
            WeightModel          model(&sa);

            for (int b = 0; b < 256; ++b) {
                bsl::string key("q", &sa);
                key.push_back(static_cast<char>(b));
                const bsl::uint32_t w = static_cast<bsl::uint32_t>(b % 17);

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    ASSERTV(b, verifyWeighted(X, model));
                    ASSERTV(b, insertWeightedKey(&mX, key, w));
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
                model[key] = w;
                ASSERTV(b, verifyWeighted(X, model));
            }

            const bsls::Types::Int64 numObjectAllocations =
                                                       oa.numAllocations();

            bsl::vector<Node *> result(&ra);
            result.push_back(X.root());
            BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(ra) {
                ASSERT(1 == result.size() && X.root() == result[0]);
                X.findTopWeighted(&result, "q", 20);
            } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
            ASSERT(20 == result.size());
            ASSERT(checkTopWeighted(X, model, "q", 20));
            ASSERT(numObjectAllocations == oa.numAllocations());

            for (int b = 0; b < 256; ++b) {
                bsl::string key("q", &sa);
                key.push_back(static_cast<char>(b));

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    ASSERTV(b, eraseWeightedKey(&mX, key));
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
                model.erase(key);
                ASSERTV(b, verifyWeighted(X, model, false));
            }
        }
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 10: {
        // --------------------------------------------------------------------
        // TESTING PRECONDITIONS
        //
        // Concerns:
        // 1. Precondition violations of the node utilities and the tree are
        //    detected in safe mode.
        //
        // Plan:
        // 1. Use `ASSERT_SAFE_FAIL` and `ASSERT_SAFE_PASS` on representative
        //    preconditions.  (C-1)
        //
        // Testing:
        //   CONCERN: precondition violations are detected
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING PRECONDITIONS"
                            "\n=====================\n");

        bslma::TestAllocator         oa("object", veryVeryVeryVerbose);
        bsls::AssertTestHandlerGuard hG;

        {
            Obj mX(&testLeafKey, &testLeafDelete, &oa);
            ASSERT_SAFE_FAIL(Obj(0, &testLeafDelete, &oa));
            ASSERT_SAFE_FAIL(Obj(&testLeafKey, 0, &oa));

            ASSERT(insertKey(&mX, "ab"));
            ASSERT(insertKey(&mX, "ac"));

            InnerNode *root = static_cast<InnerNode *>(mX.root());
            ASSERT_SAFE_FAIL(mX.leafKey(root));
            ASSERT_SAFE_FAIL(mX.leafKey(0));
            ASSERT_SAFE_PASS(mX.leafKey(mX.first()));
            ASSERT_SAFE_FAIL(mX.eraseLeaf(root));
            ASSERT_SAFE_FAIL(mX.eraseLeaf(0));

            Location location;
            ASSERT_SAFE_FAIL(mX.findInsertLocation(0, "x"));
            ASSERT_SAFE_PASS(mX.findInsertLocation(&location, "x"));
            ASSERT_SAFE_FAIL(mX.insertLeaf(location, 0));
            ASSERT_SAFE_FAIL(mX.insertLeaf(location, root));
            ASSERT_SAFE_FAIL(mX.insertWeightedLeaf(location, 0));
            ASSERT_SAFE_FAIL(mX.insertWeightedLeaf(location, root));
            ASSERT_SAFE_FAIL(mX.eraseWeightedLeaf(root));
            ASSERT_SAFE_FAIL(mX.eraseWeightedLeaf(0));
            ASSERT_SAFE_FAIL(mX.setLeafWeight(root, 1));
            ASSERT_SAFE_FAIL(mX.setLeafWeight(0, 1));
            ASSERT_SAFE_FAIL(Util::recomputeWeight(0));
            ASSERT_SAFE_PASS(Util::recomputeWeight(root));

            bsl::vector<Node *> result(&oa);
            ASSERT_FAIL(mX.findTopWeighted(0, "a", 1));
            ASSERT_PASS(mX.findTopWeighted(&result, "a", 1));

            ASSERT_SAFE_PASS(Util::childAfter(root, -1));
            ASSERT_SAFE_PASS(Util::childAfter(root, 255));
            ASSERT_SAFE_FAIL(Util::childAfter(root, -2));
            ASSERT_SAFE_FAIL(Util::childAfter(root, 256));
            ASSERT_SAFE_PASS(Util::childBefore(root, 0));
            ASSERT_SAFE_PASS(Util::childBefore(root, 256));
            ASSERT_SAFE_FAIL(Util::childBefore(root, -1));
            ASSERT_SAFE_FAIL(Util::childBefore(root, 257));

            ASSERT_SAFE_FAIL(Util::isFull(0));
            ASSERT_SAFE_PASS(Util::isFull(root));
            ASSERT_SAFE_FAIL(Util::copyToNewNode(0, Node::e_NODE4, &oa));

            bslma::TestAllocator oa2("other", veryVeryVeryVerbose);
            Obj                  mY(&testLeafKey, &testLeafDelete, &oa2);
            ASSERT_SAFE_FAIL(mX.swap(mY));
        }
        {
            // Shrinking into a node too small for the children.

            bslma::TestAllocator oa3("object3", veryVeryVeryVerbose);
            TestLeaf             leaves[5];

            InnerNode *n = Util::createNode(Node::e_NODE16, &oa3);
            for (int i = 0; i < 5; ++i) {
                leaves[i].d_type = Node::e_LEAF;
                Util::addChild(n, static_cast<unsigned char>(i), &leaves[i]);
            }
            ASSERT_SAFE_FAIL(Util::copyToNewNode(n, Node::e_NODE4, &oa3));
            Util::destroyNode(n, &oa3);
        }
      } break;
      case 9: {
        // --------------------------------------------------------------------
        // TESTING EXCEPTION SAFETY
        //
        // Concerns:
        // 1. If allocating the inner node needed by `insertLeaf` fails, the
        //    tree is unchanged, and no memory is leaked.
        //
        // 2. `eraseLeaf` does not throw when shrinking a node fails to
        //    allocate; the larger node is kept, and the tree is valid.
        //
        // Plan:
        // 1. Insert keys causing each kind of insertion (split of a leaf,
        //    split of a prefix, growth of each node type) within the
        //    exception-test macros, and verify the tree against the model
        //    on each pass.  (C-1)
        //
        // 2. Erase all children of a `Node256` within the exception-test
        //    macros; verify (non-strictly) after each erasure.  (C-2)
        //
        // Testing:
        //   CONCERN: exception safety of `insertLeaf` and `eraseLeaf`
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING EXCEPTION SAFETY"
                            "\n========================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        {
            Obj   mX(&testLeafKey, &testLeafDelete, &oa);
            Model model(&sa);

            bsl::vector<bsl::string> keys(&sa);
            keys.push_back(bsl::string("abcdefghijklmnop1", &sa));
            keys.push_back(bsl::string("abcdefghijklmnop2", &sa));
            keys.push_back(bsl::string("abcdefghijklX", &sa));
            keys.push_back(bsl::string("abc", &sa));
            keys.push_back(bsl::string("ab", &sa));
            for (int b = 0; b < 256; ++b) {
                bsl::string key("q", &sa);
                key.push_back(static_cast<char>(b));
                keys.push_back(key);
            }

            for (bsl::size_t i = 0; i < keys.size(); ++i) {
                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    ASSERTV(i, verify(mX, model));
                    ASSERTV(i, insertKey(&mX, keys[i]));
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
                modelInsert(&model, keys[i]);
                ASSERTV(i, verify(mX, model));
            }

            for (int b = 0; b < 256; ++b) {
                bsl::string key("q", &sa);
                key.push_back(static_cast<char>(b));

                BSLMA_TESTALLOCATOR_EXCEPTION_TEST_BEGIN(oa) {
                    ASSERTV(b, eraseKey(&mX, key));
                } BSLMA_TESTALLOCATOR_EXCEPTION_TEST_END
                modelErase(&model, key);
                ASSERTV(b, verify(mX, model, false));
            }
        }
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 8: {
        // --------------------------------------------------------------------
        // TESTING RANGE QUERIES
        //
        // Concerns:
        // 1. `lowerBound` and `upperBound` return the same leaf as a binary
        //    search of the sorted model, for present and absent keys, keys
        //    diverging inside a compressed prefix (both within and beyond
        //    the 8 stored bytes), keys ending inside a prefix, and keys
        //    beyond all others.
        //
        // 2. `prefixRange` delimits exactly the keys having the prefix, and
        //    returns an empty range positioned at `lowerBound(prefix)` if
        //    there is none.
        //
        // Plan:
        // 1. For several pseudo-random trees, compare the results for every
        //    prefix of every key and of random probe keys, with the last
        //    byte incremented and decremented, against the model.  (C-1..2)
        //
        // Testing:
        //   Node *lowerBound(const string_view& key) const;
        //   Node *upperBound(const string_view& key) const;
        //   void prefixRange(Node **, Node **, const string_view&) const;
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING RANGE QUERIES"
                            "\n=====================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        for (unsigned int seed = 1; seed <= 20; ++seed) {
            unsigned int state = seed;
            Obj          mX(&testLeafKey, &testLeafDelete, &oa);
            const Obj&   X = mX;
            Model        model(&sa);

            const int    numKeys = static_cast<int>(seed * seed) % 150;
            bsl::string  key(&sa);
            for (int i = 0; i < numKeys; ++i) {
                randomKey(&key, &state);
                insertKey(&mX, key);
                modelInsert(&model, key);
            }
            ASSERTV(seed, verify(X, model));

            bsl::vector<bsl::string> probes(&sa);
            for (bsl::size_t i = 0; i < model.size(); ++i) {
                for (bsl::size_t n = 0; n <= model[i].size(); ++n) {
                    probes.push_back(bsl::string(model[i], 0, n, &sa));
                }
            }
            for (int i = 0; i < 50; ++i) {
                randomKey(&key, &state);
                probes.push_back(key);
            }
            const bsl::size_t numProbes = probes.size();
            for (bsl::size_t i = 0; i < numProbes; ++i) {
                if (!probes[i].empty()) {
                    bsl::string up(probes[i], &sa);
                    bsl::string down(probes[i], &sa);
                    ++up[up.size() - 1];
                    --down[down.size() - 1];
                    probes.push_back(up);
                    probes.push_back(down);
                }
            }

            for (bsl::size_t i = 0; i < probes.size(); ++i) {
                const bsl::string& PROBE = probes[i];

                Model::const_iterator lb = bsl::lower_bound(model.begin(),
                                                            model.end(),
                                                            PROBE);
                Model::const_iterator ub = bsl::upper_bound(model.begin(),
                                                            model.end(),
                                                            PROBE);
                const Node           *LB = X.lowerBound(PROBE);
                const Node           *UB = X.upperBound(PROBE);
                ASSERTV(seed, PROBE, (lb == model.end()) == !LB);
                ASSERTV(seed, PROBE, (ub == model.end()) == !UB);
                if (LB && lb != model.end()) {
                    ASSERTV(seed, PROBE, X.leafKey(LB) == *lb);
                }
                if (UB && ub != model.end()) {
                    ASSERTV(seed, PROBE, X.leafKey(UB) == *ub);
                }

                Model::const_iterator pe = lb;
                while (pe != model.end()
                    && 0 == pe->compare(0, PROBE.size(), PROBE)) {
                    ++pe;
                }
                Node *first = reinterpret_cast<Node *>(1);
                Node *last  = reinterpret_cast<Node *>(1);
                X.prefixRange(&first, &last, PROBE);
                if (lb == pe) {
                    ASSERTV(seed, PROBE, first == last);
                    ASSERTV(seed, PROBE, first == LB);
                }
                else {
                    ASSERTV(seed, PROBE, first && X.leafKey(first) == *lb);
                    ASSERTV(seed, PROBE, (pe == model.end()) == !last);
                    if (last && pe != model.end()) {
                        ASSERTV(seed, PROBE, X.leafKey(last) == *pe);
                    }
                }
            }
        }
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 7: {
        // --------------------------------------------------------------------
        // TESTING CLEAR AND SWAP
        //
        // Concerns:
        // 1. `clear` destroys every leaf (with the leaf deleter) and inner
        //    node, leaving an empty, usable tree, for trees of every shape.
        //
        // 2. `swap` exchanges the roots and sizes in constant time without
        //    allocating, and both trees remain valid.
        //
        // Plan:
        // 1. Build trees of growing size, `clear` them, check that no memory
        //    is in use, and insert again.  (C-1)
        //
        // 2. Swap pairs of trees, verifying both against the swapped
        //    models.  (C-2)
        //
        // Testing:
        //   void clear();
        //   void swap(AdaptiveRadixTree_Imp& other);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING CLEAR AND SWAP"
                            "\n======================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        for (unsigned int n = 0; n < 300; n += 1 + n / 4) {
            unsigned int state = n + 7;
            Obj          mX(&testLeafKey, &testLeafDelete, &oa);
            Obj          mY(&testLeafKey, &testLeafDelete, &oa);
            Model        mx(&sa);
            Model        my(&sa);
            bsl::string  key(&sa);

            for (unsigned int i = 0; i < n; ++i) {
                randomKey(&key, &state);
                insertKey(&mX, key);
                modelInsert(&mx, key);
            }
            for (unsigned int i = 0; i < n / 2; ++i) {
                randomKey(&key, &state);
                insertKey(&mY, key);
                modelInsert(&my, key);
            }

            const bsls::Types::Int64 numBlocks = oa.numBlocksTotal();
            mX.swap(mY);
            ASSERTV(n, numBlocks == oa.numBlocksTotal());
            ASSERTV(n, verify(mX, my));
            ASSERTV(n, verify(mY, mx));
            mX.swap(mX);
            ASSERTV(n, verify(mX, my));

            mX.clear();
            ASSERTV(n, 0 == mX.size());
            ASSERTV(n, 0 == mX.root());
            ASSERTV(n, 0 == mX.first() && 0 == mX.last());
            mY.clear();
            ASSERTV(n, 0 == oa.numBlocksInUse());
            mY.clear();

            ASSERTV(n, insertKey(&mX, "again"));
            ASSERTV(n, 1 == mX.size());
        }
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 6: {
        // --------------------------------------------------------------------
        // TESTING ERASURE
        //
        // Concerns:
        // 1. Erasing a child shrinks a `Node256` to a `Node48` when it has
        //    37 children, a `Node48` to a `Node16` at 12, and a `Node16` to
        //    a `Node4` at 3.
        //
        // 2. A node left with only its terminal leaf, or only one child and
        //    no terminal leaf, is replaced by that entry; an inner child
        //    absorbs the node's prefix and key byte into its own prefix,
        //    including when the result exceeds the 8 stored bytes.
        //
        // 3. Erasing the root leaf empties the tree; all memory is returned.
        //
        // 4. Arbitrary interleavings of insertions and erasures keep every
        //    invariant.
        //
        // Plan:
        // 1. Fill a node with 256 children (with and without a terminal
        //    leaf) and erase them in several orders, checking the node type
        //    and verifying the tree after each erasure.  (C-1..3)
        //
        // 2. Build chains of nodes whose merged prefixes span 0 to 20 bytes,
        //    erase the sibling that keeps them apart, and verify.  (C-2)
        //
        // 3. Random insertions and erasures against the model.  (C-4)
        //
        // Testing:
        //   void eraseLeaf(Node *leaf);
        //   void restructureAfterRemoval(InnerNode *node);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING ERASURE"
                            "\n===============\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        if (verbose) printf("\tshrinking\n");
        for (int withTerminal = 0; withTerminal < 2; ++withTerminal) {
        for (int order = 0; order < 3; ++order) {
            Obj   mX(&testLeafKey, &testLeafDelete, &oa);
            Model model(&sa);

            if (withTerminal) {
                insertKey(&mX, "p");
                modelInsert(&model, "p");
            }
            for (int b = 0; b < 256; ++b) {
                bsl::string key("p", &sa);
                key.push_back(static_cast<char>(b));
                insertKey(&mX, key);
                modelInsert(&model, key);
            }
            ASSERT(verify(mX, model));
            ASSERT(Node::e_NODE256 == mX.root()->d_type);

            for (int i = 0; i < 256; ++i) {
                const int   b = 0 == order ? i
                              : 1 == order ? 255 - i
                              :              (i * 101 + 7) % 256;
                bsl::string key("p", &sa);
                key.push_back(static_cast<char>(b));
                ASSERTV(i, eraseKey(&mX, key));
                modelErase(&model, key);
                ASSERTV(withTerminal, order, i, verify(mX, model));

                const int n = 255 - i;
                if (n + withTerminal >= 2) {
                    const int EXP = n > 37 ? Node::e_NODE256
                                  : n > 12 ? Node::e_NODE48
                                  : n >  3 ? Node::e_NODE16
                                  :          Node::e_NODE4;
                    ASSERTV(withTerminal, order, i,
                            EXP == mX.root()->d_type);
                }
                else if (n + withTerminal == 1) {
                    ASSERTV(i, Node::e_LEAF == mX.root()->d_type);
                }
            }
            if (withTerminal) {
                ASSERT(eraseKey(&mX, "p"));
            }
            ASSERT(0 == mX.root());
            ASSERT(0 == oa.numBlocksInUse());
        }
        }

        if (verbose) printf("\tprefix merging\n");
        for (int len1 = 0; len1 <= 10; ++len1) {
        for (int len2 = 0; len2 <= 10; ++len2) {
        for (int eraseTerminal = 0; eraseTerminal < 2; ++eraseTerminal) {
            // Keys: S = 'x' * len1, then a node at depth len1 with children
            // 'a' and 'b' (or a terminal leaf S and child 'a'); below 'a', a
            // node with prefix 'y' * len2 and children '1' and '2'.  Erasing
            // the sibling makes the upper node collapse into the lower one.

            Obj   mX(&testLeafKey, &testLeafDelete, &oa);
            Model model(&sa);

            const bsl::string S(len1, 'x', &sa);
            bsl::string       lower(S, &sa);
            lower.push_back('a');
            lower.append(len2, 'y');
            bsl::string K1(lower, &sa);
            bsl::string K2(lower, &sa);
            bsl::string OTHER(S, &sa);
            K1.push_back('1');
            K2.push_back('2');
            if (!eraseTerminal) {
                OTHER.push_back('b');
            }

            insertKey(&mX, K1);
            insertKey(&mX, K2);
            insertKey(&mX, OTHER);
            modelInsert(&model, K1);
            modelInsert(&model, K2);
            modelInsert(&model, OTHER);
            ASSERTV(len1, len2, verify(mX, model));

            ASSERTV(len1, len2, eraseKey(&mX, OTHER));
            modelErase(&model, OTHER);
            ASSERTV(len1, len2, eraseTerminal, verify(mX, model));

            const InnerNode *root = static_cast<InnerNode *>(mX.root());
            ASSERTV(len1, len2, Node::e_NODE4 == root->d_type);
            ASSERTV(len1, len2,
                    static_cast<bsl::size_t>(len1 + len2 + 1) ==
                                                         root->d_prefixLength);
            ASSERTV(len1, len2, mX.find(K1) && mX.find(K2));
            ASSERTV(len1, len2, !mX.find(OTHER));
        }
        }
        }
        ASSERT(0 == oa.numBlocksInUse());

        if (verbose) printf("\trandom operations\n");
        for (unsigned int seed = 1; seed <= 10; ++seed) {
            unsigned int state = seed;
            Obj          mX(&testLeafKey, &testLeafDelete, &oa);
            Model        model(&sa);
            bsl::string  key(&sa);

            for (int op = 0; op < 2000; ++op) {
                randomKey(&key, &state);
                if (nextRandom(&state) % 5 < 3) {
                    const bool EXP = !bsl::binary_search(model.begin(),
                                                         model.end(),
                                                         key);
                    ASSERTV(seed, op, EXP == insertKey(&mX, key));
                    modelInsert(&model, key);
                }
                else {
                    const bool EXP = bsl::binary_search(model.begin(),
                                                        model.end(),
                                                        key);
                    ASSERTV(seed, op, EXP == eraseKey(&mX, key));
                    modelErase(&model, key);
                }
                if (0 == op % 10) {
                    ASSERTV(seed, op, verify(mX, model));
                }
            }
            ASSERTV(seed, verify(mX, model));
        }
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 5: {
        // --------------------------------------------------------------------
        // TESTING ITERATION
        //
        // Concerns:
        // 1. `minimum` and `maximum` return the smallest and largest leaf of
        //    a subtree, a terminal leaf being smaller than every child.
        //
        // 2. `next` and `previous` visit every leaf in key order, crossing
        //    terminal leaves and every node type, and return 0 past the
        //    ends.
        //
        // 3. `first` and `last` return 0 for an empty tree, and otherwise
        //    the minimum and maximum of the root.
        //
        // Plan:
        // 1. Build trees with every node type and terminal leaves at several
        //    depths, then iterate both ways comparing with the model (see
        //    `verify`), and check `minimum`/`maximum` of every inner node
        //    against the first and last model key having its path.
        //    (C-1..3)
        //
        // Testing:
        //   Node *maximum(Node *node);
        //   Node *minimum(Node *node);
        //   Node *next(Node *leaf);
        //   Node *previous(Node *leaf);
        //   Node *first() const;
        //   Node *last() const;
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING ITERATION"
                            "\n=================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        {
            Obj mX(&testLeafKey, &testLeafDelete, &oa);
            ASSERT(0 == mX.first());
            ASSERT(0 == mX.last());

            insertKey(&mX, "only");
            ASSERT(mX.first() == mX.root());
            ASSERT(mX.last()  == mX.root());
            ASSERT(0 == Util::next(mX.root()));
            ASSERT(0 == Util::previous(mX.root()));
        }

        static const int FANOUTS[] = { 2, 4, 5, 16, 17, 48, 49, 256 };
        const int        NUM_FANOUTS = sizeof FANOUTS / sizeof *FANOUTS;

        for (int fi = 0; fi < NUM_FANOUTS; ++fi) {
            const int FANOUT = FANOUTS[fi];

            Obj   mX(&testLeafKey, &testLeafDelete, &oa);
            Model model(&sa);

            // Two levels of nodes of the fanout, each with a terminal leaf,
            // using bytes spread over 0..255.

            for (int i = -1; i < FANOUT; ++i) {
                bsl::string upper("u", &sa);
                if (i >= 0) {
                    upper.push_back(static_cast<char>(i * 255 / FANOUT));
                }
                insertKey(&mX, upper);
                modelInsert(&model, upper);
                if (i >= 0 && i % 7 == 0) {
                    for (int j = 0; j < FANOUT; ++j) {
                        bsl::string lower(upper, &sa);
                        lower.push_back(static_cast<char>(255 - j));
                        insertKey(&mX, lower);
                        modelInsert(&model, lower);
                    }
                }
            }
            ASSERTV(FANOUT, verify(mX, model));
            ASSERTV(FANOUT, grownType(FANOUT) == mX.root()->d_type);
            ASSERTV(FANOUT, mX.leafKey(mX.first()) == model.front());
            ASSERTV(FANOUT, mX.leafKey(mX.last())  == model.back());

            // `minimum`/`maximum` of each child subtree of the root.

            InnerNode *root = static_cast<InnerNode *>(mX.root());
            ASSERTV(FANOUT, mX.leafKey(Util::minimum(root)) == "u");
            for (Node *child = Util::childAfter(root, -1);
                 child;
                 child = Util::childAfter(root, child->d_slot)) {
                bsl::string path("u", &sa);
                path.push_back(static_cast<char>(child->d_slot));

                Model::const_iterator lo = bsl::lower_bound(model.begin(),
                                                            model.end(),
                                                            path);
                Model::const_iterator hi = lo;
                while (hi != model.end()
                    && 0 == hi->compare(0, path.size(), path)) {
                    ++hi;
                }
                --hi;
                ASSERTV(FANOUT, mX.leafKey(Util::minimum(child)) == *lo);
                ASSERTV(FANOUT, mX.leafKey(Util::maximum(child)) == *hi);
            }
        }
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 4: {
        // --------------------------------------------------------------------
        // TESTING INSERTION AND FIND
        //
        // Concerns:
        // 1. The constructor creates an empty tree using the allocator.
        //
        // 2. `findInsertLocation` returns the leaf for a present key, and
        //    otherwise the location kind matching the tree: `e_EMPTY_TREE`,
        //    `e_SPLIT_LEAF` (including when either key is a prefix of the
        //    other), `e_SPLIT_PREFIX` (divergence within and beyond the 8
        //    stored prefix bytes, and a key ending inside the prefix),
        //    `e_SET_TERMINAL`, and `e_ADD_CHILD` (including into full nodes
        //    of each type).
        //
        // 3. `insertLeaf` links the leaf there, keeping every invariant, and
        //    `find` then returns it; `find` returns 0 for absent keys,
        //    including those that match a node's stored prefix bytes but
        //    differ in the bytes not stored.
        //
        // 4. `size`, `root`, `leafKey`, and `get_allocator` report the state.
        //
        // 5. Inner nodes come from the tree's allocator; the destructor
        //    destroys every leaf and node.
        //
        // Plan:
        // 1. For a table of (spec, key, expected kind) rows, build the tree
        //    from the spec, check the location kind, insert, and verify.
        //    (C-1..5)
        //
        // 2. Build a tree whose root prefix exceeds 8 bytes and search for
        //    keys that differ only beyond the 8th byte.  (C-3)
        //
        // Testing:
        //   AdaptiveRadixTree_Imp(LeafKeyFunction, LeafDeleter, const alloc&);
        //   ~AdaptiveRadixTree_Imp();
        //   void insertLeaf(const InsertLocation& location, Node *leaf);
        //   Node *find(const string_view& key) const;
        //   Node *findInsertLocation(Location *, const string_view&) const;
        //   string_view leafKey(const Node *leaf) const;
        //   Node *root() const;
        //   size_t size() const;
        //   allocator_type get_allocator() const;
        //   void replaceInParent(Node *oldNode, Node *newNode);
        //   unsigned char prefixByte(const InnerNode *, size_t, size_t);
        //   size_t prefixMismatch(const InnerNode *, string_view, size_t);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING INSERTION AND FIND"
                            "\n==========================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        const int EMPTY  = Location::e_EMPTY_TREE;
        const int LEAF   = Location::e_SPLIT_LEAF;
        const int PREFIX = Location::e_SPLIT_PREFIX;
        const int TERM   = Location::e_SET_TERMINAL;
        const int CHILD  = Location::e_ADD_CHILD;
        const int FOUND  = -1;

        static const struct {
            int         d_line;
            const char *d_spec;  // keys separated by spaces; `_` is empty
            const char *d_key;   // key to insert (`_` is empty)
            int         d_kind;  // expected location kind
        } DATA[] = {
            { L_, "",                       "a",               EMPTY   },
            { L_, "",                       "_",               EMPTY   },
            { L_, "a",                      "a",               FOUND   },
            { L_, "_",                      "_",               FOUND   },
            { L_, "a",                      "b",               LEAF    },
            { L_, "abc",                    "abd",             LEAF    },
            { L_, "abc",                    "ab",              LEAF    },
            { L_, "ab",                     "abc",             LEAF    },
            { L_, "_",                      "a",               LEAF    },
            { L_, "a",                      "_",               LEAF    },
            { L_, "abcx abcy",              "abd",             PREFIX  },
            { L_, "abcx abcy",              "ab",              PREFIX  },
            { L_, "abcx abcy",              "b",               PREFIX  },
            { L_, "abcx abcy",              "_",               PREFIX  },
            { L_, "abcdefghijklm1 abcdefghijklm2",
                                            "abcdefghijkX",    PREFIX  },
            { L_, "abcdefghijklm1 abcdefghijklm2",
                                            "abcdefghijk",     PREFIX  },
            { L_, "abcdefghijklm1 abcdefghijklm2",
                                            "abcdefgX",        PREFIX  },
            { L_, "abcdefghijklm1 abcdefghijklm2",
                                            "abcdefghijklm",   TERM    },
            { L_, "abcx abcy",              "abc",             TERM    },
            { L_, "abcx abcy",              "abcz",            CHILD   },
            { L_, "abcx abcy",              "abcxq",           LEAF    },
            { L_, "a b c d",                "e",               CHILD   },
            { L_, "a b c d e f g h i j k l m n o p",
                                            "q",               CHILD   },
            { L_, "_ a b c d",              "e",               CHILD   },
            { L_, "ab ac",                  "a",               TERM    },
            { L_, "_ ab ac",                "a",               TERM    },
        };
        const int NUM_DATA = sizeof DATA / sizeof *DATA;

        for (int ti = 0; ti < NUM_DATA; ++ti) {
            const int   LINE = DATA[ti].d_line;
            const char *SPEC = DATA[ti].d_spec;
            const int   KIND = DATA[ti].d_kind;

            const bsl::string KEY('_' == DATA[ti].d_key[0]
                                  ? "" : DATA[ti].d_key, &sa);

            if (veryVerbose) { T_ P_(LINE) P_(SPEC) P(KEY) }

            {
                Obj        mX(&testLeafKey, &testLeafDelete, &oa);
                const Obj& X = mX;

                ASSERTV(LINE, &oa == X.get_allocator().mechanism());
                ASSERTV(LINE, 0 == X.size());
                ASSERTV(LINE, 0 == X.root());

                Model       model(&sa);
                const char *p = SPEC;
                while (*p) {
                    const char *e = p;
                    while (*e && ' ' != *e) {
                        ++e;
                    }
                    bsl::string k(p, e, &sa);
                    if ("_" == k) {
                        k.clear();
                    }
                    ASSERTV(LINE, insertKey(&mX, k));
                    modelInsert(&model, k);
                    p = *e ? e + 1 : e;
                }
                ASSERTV(LINE, verify(X, model));

                Location location;
                Node    *found = X.findInsertLocation(&location, KEY);
                if (FOUND == KIND) {
                    ASSERTV(LINE, found && X.leafKey(found) == KEY);
                    ASSERTV(LINE, found == X.find(KEY));
                    continue;
                }
                ASSERTV(LINE, !found);
                ASSERTV(LINE, KIND, location.d_kind,
                        KIND == location.d_kind);
                ASSERTV(LINE, 0 == X.find(KEY));

                TestLeaf *leaf = makeLeaf(KEY, &oa);
                mX.insertLeaf(location, leaf);
                modelInsert(&model, KEY);

                ASSERTV(LINE, verify(X, model));
                ASSERTV(LINE, model.size() == X.size());
                ASSERTV(LINE, leaf == X.find(KEY));
                ASSERTV(LINE, X.leafKey(leaf) == KEY);
                for (bsl::size_t i = 0; i < model.size(); ++i) {
                    ASSERTV(LINE, i, X.find(model[i]));
                }
            }
            ASSERTV(LINE, 0 == oa.numBlocksInUse());
        }

        if (verbose) printf("\tbytes not stored in a prefix\n");
        {
            Obj   mX(&testLeafKey, &testLeafDelete, &oa);
            Model model(&sa);

            static const char *KEYS[] = { "0123456789abcdefXYZ1",
                                          "0123456789abcdefXYZ2" };
            for (int i = 0; i < 2; ++i) {
                insertKey(&mX, KEYS[i]);
                modelInsert(&model, KEYS[i]);
            }
            const InnerNode *root = static_cast<InnerNode *>(mX.root());
            ASSERT(19 == root->d_prefixLength);

            for (int pos = 0; pos < 19; ++pos) {
                bsl::string key(KEYS[0], &sa);
                ++key[pos];
                ASSERTV(pos, 0 == mX.find(key));
                key.resize(19);
                ASSERTV(pos, 0 == mX.find(key));

                // Inserting a key diverging at `pos` splits the prefix
                // there.

                bsl::string key2(KEYS[0], &sa);
                key2[pos] = '~';
                ASSERTV(pos, insertKey(&mX, key2));
                modelInsert(&model, key2);
                ASSERTV(pos, verify(mX, model));
                ASSERTV(pos, eraseKey(&mX, key2));
                modelErase(&model, key2);
                ASSERTV(pos, verify(mX, model));
            }
        }
        ASSERT(0 == oa.numBlocksInUse());
      } break;
      case 3: {
        // --------------------------------------------------------------------
        // TESTING COPY TO NEW NODE
        //
        // Concerns:
        // 1. The new node has the requested type and the same parent, slot,
        //    prefix, prefix length, terminal leaf, and children as the
        //    original, and the parent links of the terminal leaf and the
        //    children refer to the new node.
        //
        // 2. Memory for the new node comes from the specified allocator.
        //
        // Plan:
        // 1. For each pair of node types and numbers of children that fit
        //    both, fill a node with stand-in children (with and without a
        //    terminal leaf), copy it, and check every field.  (C-1..2)
        //
        // Testing:
        //   InnerNode *copyToNewNode(InnerNode *, int, const allocator_type&);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING COPY TO NEW NODE"
                            "\n========================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        TestLeaf  leaves[257];
        Node4     parent;
        for (int i = 0; i < 257; ++i) {
            leaves[i].d_type   = Node::e_LEAF;
            leaves[i].d_length = 0;
        }

        static const int COUNTS[] = { 0, 1, 3, 4, 5, 12, 16, 17, 37, 48, 49,
                                      200, 256 };
        const int        NUM_COUNTS = sizeof COUNTS / sizeof *COUNTS;

        for (int from = Node::e_NODE4; from <= Node::e_NODE256; ++from) {
        for (int to = Node::e_NODE4; to <= Node::e_NODE256; ++to) {
        for (int ci = 0; ci < NUM_COUNTS; ++ci) {
        for (int withTerminal = 0; withTerminal < 2; ++withTerminal) {
            const int N = COUNTS[ci];
            if (N > Util::capacity(from) || N > Util::capacity(to)) {
                continue;
            }

            InnerNode *node = Util::createNode(from, &oa);
            node->d_parent_p     = &parent;
            node->d_slot         = 42;
            node->d_prefixLength = 11;
            bsl::memcpy(node->d_prefix, "prefix!!", 8);
            if (withTerminal) {
                node->d_terminal_p      = &leaves[256];
                leaves[256].d_parent_p  = node;
                leaves[256].d_slot      = Node::k_TERMINAL_SLOT;
            }
            for (int i = 0; i < N; ++i) {
                Util::addChild(node,
                               static_cast<unsigned char>((i * 7) % 256),
                               &leaves[i]);
            }

            const bsls::Types::Int64  numBlocks = oa.numBlocksTotal();
            InnerNode                *copy = Util::copyToNewNode(node,
                                                                 to,
                                                                 &oa);
            ASSERTV(from, to, N, numBlocks + 1 == oa.numBlocksTotal());

            ASSERTV(from, to, N, to == copy->d_type);
            ASSERTV(from, to, N, node->d_parent_p == copy->d_parent_p);
            ASSERTV(from, to, N, 42 == copy->d_slot);
            ASSERTV(from, to, N, 11 == copy->d_prefixLength);
            ASSERTV(from, to, N, 0 == bsl::memcmp(copy->d_prefix,
                                                  "prefix!!",
                                                  8));
            ASSERTV(from, to, N, N == copy->d_numChildren);
            if (withTerminal) {
                ASSERTV(from, to, N, &leaves[256] == copy->d_terminal_p);
                ASSERTV(from, to, N, copy == leaves[256].d_parent_p);
            }
            else {
                ASSERTV(from, to, N, 0 == copy->d_terminal_p);
            }
            for (int i = 0; i < N; ++i) {
                const unsigned char b =
                                     static_cast<unsigned char>((i * 7) % 256);
                ASSERTV(from, to, N, i, &leaves[i] ==
                                                  Util::findChild(copy, b));
                ASSERTV(from, to, N, i, copy == leaves[i].d_parent_p);
                ASSERTV(from, to, N, i, b == leaves[i].d_slot);
            }

            Util::destroyNode(node, &oa);
            Util::destroyNode(copy, &oa);
            ASSERTV(from, to, N, 0 == oa.numBlocksInUse());
        }
        }
        }
        }
      } break;
      case 2: {
        // --------------------------------------------------------------------
        // TESTING NODE UTILITIES
        //
        // Concerns:
        // 1. `createNode` returns a zero-initialized node of the requested
        //    type from the specified allocator; `destroyNode` returns it.
        //
        // 2. `capacity` is 4, 16, 48, and 256; `isFull` is `true` exactly
        //    when a node holds that many children.
        //
        // 3. `addChild` stores a child for a byte (setting its parent and
        //    slot) in any order of bytes, keeping the children of `Node4`
        //    and `Node16` sorted; `findChild` finds every present byte
        //    (including 0 and 255, with every number of children of a
        //    `Node16`, exercising the SIMD search where available) and no
        //    absent byte.
        //
        // 4. `childAfter` and `childBefore` return the neighbors of any byte
        //    (present or absent), and the first and last children for -1
        //    and 256 respectively.
        //
        // 5. `replaceChild` and `removeChild` update only the specified
        //    byte's child.
        //
        // Plan:
        // 1. For each node type and several byte orders, add children up to
        //    the capacity, checking `findChild`, `childAfter`, `childBefore`,
        //    and `isFull` against a reference array after each addition;
        //    then replace each child, and remove children one at a time
        //    checking the same.  (C-1..5)
        //
        // Testing:
        //   void addChild(InnerNode *node, unsigned char byte, Node *child);
        //   int capacity(int type);
        //   InnerNode *createNode(int type, const allocator_type& allocator);
        //   void destroyNode(InnerNode *node, const allocator_type& a);
        //   void removeChild(InnerNode *node, unsigned char byte);
        //   void replaceChild(InnerNode *node, unsigned char, Node *child);
        //   Node *childAfter(const InnerNode *node, int byte);
        //   Node *childBefore(const InnerNode *node, int byte);
        //   Node *findChild(const InnerNode *node, unsigned char byte);
        //   bool isFull(const InnerNode *node);
        // --------------------------------------------------------------------

        if (verbose) printf("\nTESTING NODE UTILITIES"
                            "\n======================\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);

        ASSERT(  4 == Util::capacity(Node::e_NODE4));
        ASSERT( 16 == Util::capacity(Node::e_NODE16));
        ASSERT( 48 == Util::capacity(Node::e_NODE48));
        ASSERT(256 == Util::capacity(Node::e_NODE256));

        TestLeaf leaves[256];
        TestLeaf others[256];
        for (int i = 0; i < 256; ++i) {
            leaves[i].d_type = Node::e_LEAF;
            others[i].d_type = Node::e_LEAF;
        }

        for (int type = Node::e_NODE4; type <= Node::e_NODE256; ++type) {
        for (int order = 0; order < 4; ++order) {
            const int CAP = Util::capacity(type);

            InnerNode *node = Util::createNode(type, &oa);
            ASSERTV(type, 1 == oa.numBlocksInUse());
            ASSERTV(type, type == node->d_type);
            ASSERTV(type, 0 == node->d_numChildren);
            ASSERTV(type, 0 == node->d_terminal_p);
            ASSERTV(type, 0 == node->d_prefixLength);
            ASSERTV(type, 0 == node->d_parent_p);

            // The bytes to add: spread over 0..255, including both ends.

            bsl::vector<int> bytes(&sa);
            for (int i = 0; i < CAP; ++i) {
                bytes.push_back(CAP == 256 ? i : i * 255 / (CAP - 1));
            }
            if (1 == order) {
                bsl::reverse(bytes.begin(), bytes.end());
            }
            else if (2 == order) {
                for (int i = 0; i < CAP; ++i) {
                    using bsl::swap;
                    swap(bytes[i], bytes[(i * 37 + 11) % CAP]);
                }
            }
            else if (3 == order) {
                for (int i = 0; i < CAP; ++i) {
                    bytes[i] = 255 - bytes[i];
                }
            }

            Node *ref[256] = { 0 };

            for (int i = 0; i < CAP; ++i) {
                ASSERTV(type, i, !Util::isFull(node));
                const unsigned char b = static_cast<unsigned char>(bytes[i]);
                Util::addChild(node, b, &leaves[b]);
                ref[b] = &leaves[b];
                ASSERTV(type, i, node == leaves[b].d_parent_p);
                ASSERTV(type, i, b == leaves[b].d_slot);
                ASSERTV(type, i, i + 1 == node->d_numChildren);

                for (int c = 0; c < 256; ++c) {
                    const unsigned char cb = static_cast<unsigned char>(c);
                    ASSERTV(type, order, i, c,
                            ref[c] == Util::findChild(node, cb));
                }
                for (int c = -1; c <= 256; ++c) {
                    Node *after  = 0;
                    Node *before = 0;
                    for (int d = c + 1; d < 256 && !after; ++d) {
                        after = d >= 0 ? ref[d] : 0;
                    }
                    for (int d = c - 1; d >= 0 && !before; --d) {
                        before = d < 256 ? ref[d] : 0;
                    }
                    if (c <= 255) {
                        ASSERTV(type, i, c,
                                after == Util::childAfter(node, c));
                    }
                    if (c >= 0) {
                        ASSERTV(type, i, c,
                                before == Util::childBefore(node, c));
                    }
                }
            }
            ASSERTV(type, Util::isFull(node));
            ASSERTV(type, 1 == oa.numBlocksInUse());

            for (int i = 0; i < CAP; ++i) {
                const unsigned char b = static_cast<unsigned char>(bytes[i]);
                Util::replaceChild(node, b, &others[b]);
                ref[b] = &others[b];
                ASSERTV(type, i, node == others[b].d_parent_p);
                ASSERTV(type, i, b == others[b].d_slot);
                ASSERTV(type, i, CAP == node->d_numChildren);
                ASSERTV(type, i, &others[b] == Util::findChild(node, b));
            }

            for (int i = 0; i < CAP; ++i) {
                const unsigned char b =
                       static_cast<unsigned char>(bytes[(i * 5 + 3) % CAP]);
                if (!ref[b]) {
                    continue;
                }
                Util::removeChild(node, b);
                ref[b] = 0;
                ASSERTV(type, i, !Util::isFull(node));

                for (int c = 0; c < 256; ++c) {
                    const unsigned char cb = static_cast<unsigned char>(c);
                    ASSERTV(type, order, i, c,
                            ref[c] == Util::findChild(node, cb));
                }
                for (int c = -1; c <= 256; c += 5) {
                    Node *after  = 0;
                    Node *before = 0;
                    for (int d = c + 1; d < 256 && !after; ++d) {
                        after = d >= 0 ? ref[d] : 0;
                    }
                    for (int d = c - 1; d >= 0 && !before; --d) {
                        before = d < 256 ? ref[d] : 0;
                    }
                    if (c <= 255) {
                        ASSERTV(type, i, c,
                                after == Util::childAfter(node, c));
                    }
                    if (c >= 0) {
                        ASSERTV(type, i, c,
                                before == Util::childBefore(node, c));
                    }
                }
            }

            Util::destroyNode(node, &oa);
            ASSERTV(type, 0 == oa.numBlocksInUse());
        }
        }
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
        // 1. Insert, find, iterate over, and erase a few keys.  (C-1)
        //
        // Testing:
        //   BREATHING TEST
        // --------------------------------------------------------------------

        if (verbose) printf("\nBREATHING TEST"
                            "\n==============\n");

        bslma::TestAllocator oa("object", veryVeryVeryVerbose);
        {
            Obj   mX(&testLeafKey, &testLeafDelete, &oa);
            Model model(&sa);

            static const char *KEYS[] = { "romane", "romanus", "romulus",
                                          "rubens", "ruber", "rubicon",
                                          "rubicundus", "r", "" };
            for (int i = 0; i < 9; ++i) {
                ASSERTV(i, insertKey(&mX, KEYS[i]));
                ASSERTV(i, !insertKey(&mX, KEYS[i]));
                modelInsert(&model, KEYS[i]);
                ASSERTV(i, verify(mX, model));
            }
            for (int i = 0; i < 9; ++i) {
                ASSERTV(i, eraseKey(&mX, KEYS[i]));
                ASSERTV(i, !eraseKey(&mX, KEYS[i]));
                modelErase(&model, KEYS[i]);
                ASSERTV(i, verify(mX, model));
            }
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
