#pragma once

// A node graph being edited, without the editor's libraries.
//
// The Node Graph window edits a NodeGraphDocument, which saves JSON. A game
// that has a node editor of its own runs where there is neither JSON nor
// exceptions, so it edits one of these: the same tree of graphs, read from and
// written to the compiled MessagePack that NodeGraphData loads (its header has
// the schema). Only in a build that carries descriptions
// (DEKI_HAS_DESCRIPTIONS), which say what a node is made of.

#include <deki/reflection/Property.h>

#ifdef DEKI_HAS_DESCRIPTIONS

#include "deki-nodegraph/DekiNode.h"
#include "deki-nodegraph/NodeGraphApi.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace DekiNodeGraph
{

struct DraftGraph;

/// One entry of a node's stack of children (DEKI_NODE_CHILDREN).
struct DraftChild
{
    const DekiNodeMeta* meta = nullptr;
    void* instance = nullptr;
    bool enabled = true;
};

struct DraftNode
{
    uint32_t id = 0;
    const DekiNodeMeta* meta = nullptr;
    void* instance = nullptr;
    float x = 0.0f;
    float y = 0.0f;
    std::vector<DraftChild> children;
    // What is inside a DEKI_NODE_SUBGRAPH node, or nullptr.
    DraftGraph* inner = nullptr;
};

struct DraftLink
{
    uint32_t fromNode = 0;
    int32_t fromPin = 0;
    uint32_t toNode = 0;
    int32_t toPin = 0;
};

/// One level: the outermost graph, or what is inside a node.
struct DraftGraph
{
    std::vector<DraftNode> nodes;
    std::vector<DraftLink> links;
};

/// A node graph being edited. Pointers to nodes are good until the next call
/// that adds or removes one.
class DEKI_NODEGRAPH_API NodeGraphDraft
{
public:
    NodeGraphDraft() = default;
    ~NodeGraphDraft();
    NodeGraphDraft(const NodeGraphDraft&) = delete;
    NodeGraphDraft& operator=(const NodeGraphDraft&) = delete;

    /// Replaces the draft with the compiled graph in `data`. False, with the
    /// draft empty and the reason logged, when it is not one or names a node
    /// type this build does not have.
    bool Load(const uint8_t* data, size_t size);

    /// The compiled graph, for NodeGraphData::LoadFromMemory and for Load.
    std::vector<uint8_t> Save() const;

    void Clear();

    /// The graph inside node `owner`, or the outermost one for 0. Null when
    /// there is no such node or it has no inside.
    DraftGraph* GraphOf(uint32_t owner);
    const DraftGraph* GraphOf(uint32_t owner) const;

    /// The node with this id, however deep it is.
    DraftNode* FindNode(uint32_t id);
    const DraftNode* FindNode(uint32_t id) const;

    /// The node that `id` is inside of, or 0 at the outermost level.
    uint32_t OwnerOf(uint32_t id) const;

    /// Adds a node inside `owner` and returns its id, or 0. A node with an
    /// inside gets it, with its entry node.
    uint32_t AddNode(const DekiNodeMeta& meta, float x, float y, uint32_t owner = 0);

    /// Adds a copy of a node and everything inside it, `dx`, `dy` beside it and
    /// without its links. Returns its id, or 0 for a node that is a fixed part
    /// of its graph.
    uint32_t CopyNode(uint32_t id, float dx, float dy);

    /// Adds what every graph of `domain` has and this one lacks.
    void AddPermanentNodes(const char* domain);

    /// Removes a node, everything inside it, and its links. False for a node
    /// that is a fixed part of its graph (DEKI_NODE_PERMANENT).
    bool RemoveNode(uint32_t id);

    /// Links an output to an input of the same graph. A pin leads to one
    /// place, so what left it before is taken off.
    bool AddLink(const DraftLink& link);
    /// Takes off what leaves output `pin` of `node`.
    bool RemoveLinkFrom(uint32_t node, int32_t pin);
    /// What leaves output `pin` of `node`, or null.
    const DraftLink* LinkFrom(uint32_t node, int32_t pin) const;

    /// A node's outputs, whether fixed or one for each entry of a list.
    static int OutputCount(const DraftNode& node);
    static std::string OutputName(const DraftNode& node, int pin);

    /// Adds or removes an entry of the list that gives a node its outputs
    /// (DEKI_NODE_DYNAMIC_OUTPUTS). The other outputs keep their links.
    bool AddOutput(uint32_t node, const std::string& name);
    bool RemoveOutput(uint32_t node, int pin);

    /// Adds a child to a node's stack. Returns its place, or -1.
    int AddChild(uint32_t node, const DekiNodeMeta& meta);
    bool RemoveChild(uint32_t node, int index);

    /// The name a node goes by: its title property, else its type's name.
    static std::string Title(const DekiNodeMeta& meta, const void* instance);
    /// The type's name for people.
    static std::string TypeTitle(const DekiNodeMeta& meta);

private:
    DraftGraph m_Root;
    uint32_t m_NextId = 1;
};

/// The property called `name`, or null.
DEKI_NODEGRAPH_API const Deki::PropertyInfo* FindNodeProperty(const DekiNodeMeta& meta, const char* name);

/// A property's value as text: a number, "true" or "false", an enum's name.
/// "" for what has no text form (a list, a reference).
DEKI_NODEGRAPH_API std::string NodeValueText(const void* instance, const Deki::PropertyInfo& property);

/// Sets a property from what NodeValueText gives. False, leaving it alone,
/// when `text` is no value for it. A number outside the property's range is
/// brought inside.
DEKI_NODEGRAPH_API bool SetNodeValueText(void* instance, const Deki::PropertyInfo& property, const std::string& text);

/// The field of a node instance a property describes.
template <typename T>
T& NodeField(void* instance, const Deki::PropertyInfo& property)
{
    return *reinterpret_cast<T*>(static_cast<char*>(instance) + property.offset);
}

template <typename T>
const T& NodeField(const void* instance, const Deki::PropertyInfo& property)
{
    return *reinterpret_cast<const T*>(static_cast<const char*>(instance) + property.offset);
}

}  // namespace DekiNodeGraph

#endif  // DEKI_HAS_DESCRIPTIONS
