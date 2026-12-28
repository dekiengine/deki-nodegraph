#include "deki-nodegraph/NodeGraphDraft.h"

#ifdef DEKI_HAS_DESCRIPTIONS

#include <deki/LogSystem.h>
#include <deki/SceneMessagePack.h>
#include <deki/assets/AssetRef.h>
#include <deki/reflection/NodeRef.h>
#include <deki/reflection/PropertyRef.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace DekiNodeGraph
{

namespace
{
using Deki::PropertyInfo;
using Deki::PropertyType;
using Deki::SceneFormat::SceneMsgPackParser;

// ---------------------------------------------------------------------------
// Writing
// ---------------------------------------------------------------------------

class PackWriter
{
public:
    std::vector<uint8_t> bytes;

    void Map(size_t count) { Container(count, 0x80, 0xde); }
    void List(size_t count) { Container(count, 0x90, 0xdc); }

    void Text(const std::string& text)
    {
        // The reader takes strings of up to 64 KB.
        const size_t size = std::min<size_t>(text.size(), 0xffff);
        if (size < 32)
        {
            bytes.push_back(static_cast<uint8_t>(0xa0 | size));
        }
        else
        {
            bytes.push_back(0xda);
            Big(size, 2);
        }
        bytes.insert(bytes.end(), text.begin(), text.begin() + static_cast<std::ptrdiff_t>(size));
    }

    void Bool(bool value) { bytes.push_back(value ? 0xc3 : 0xc2); }

    void Int(int64_t value)
    {
        if (value >= 0 && value < 128)
        {
            bytes.push_back(static_cast<uint8_t>(value));
        }
        else if (value >= INT32_MIN && value <= INT32_MAX)
        {
            bytes.push_back(0xd2);
            Big(static_cast<uint64_t>(value), 4);
        }
        else if (value > 0 && value <= UINT32_MAX)
        {
            bytes.push_back(0xce);
            Big(static_cast<uint64_t>(value), 4);
        }
        else
        {
            bytes.push_back(0xd3);
            Big(static_cast<uint64_t>(value), 8);
        }
    }

    void Float(float value)
    {
        uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        bytes.push_back(0xca);
        Big(bits, 4);
    }

private:
    void Big(uint64_t value, int size)
    {
        for (int i = size - 1; i >= 0; --i)
        {
            bytes.push_back(static_cast<uint8_t>(value >> (8 * i)));
        }
    }

    void Container(size_t count, uint8_t small, uint8_t large)
    {
        if (count < 16)
        {
            bytes.push_back(static_cast<uint8_t>(small | count));
        }
        else
        {
            bytes.push_back(large);
            Big(count, 2);
        }
    }
};

// Whole numbers and enums, whatever their size.
bool ReadWhole(const void* instance, const PropertyInfo& p, int64_t& out)
{
    switch (p.type)
    {
        case PropertyType::Int8: out = NodeField<int8_t>(instance, p); return true;
        case PropertyType::Int16: out = NodeField<int16_t>(instance, p); return true;
        case PropertyType::Int32: out = NodeField<int32_t>(instance, p); return true;
        case PropertyType::Int64: out = NodeField<int64_t>(instance, p); return true;
        case PropertyType::UInt8: out = NodeField<uint8_t>(instance, p); return true;
        case PropertyType::UInt16: out = NodeField<uint16_t>(instance, p); return true;
        case PropertyType::UInt32: out = NodeField<uint32_t>(instance, p); return true;
        case PropertyType::UInt64: out = static_cast<int64_t>(NodeField<uint64_t>(instance, p)); return true;
        case PropertyType::NodeRef: out = NodeField<Deki::NodeRef>(instance, p).targetId; return true;
        case PropertyType::Enum:
            switch (p.enumSize)
            {
                case 1: out = NodeField<uint8_t>(instance, p); return true;
                case 2: out = NodeField<uint16_t>(instance, p); return true;
                default: out = NodeField<int32_t>(instance, p); return true;
            }
        default: return false;
    }
}

bool WriteWhole(void* instance, const PropertyInfo& p, int64_t value)
{
    switch (p.type)
    {
        case PropertyType::Int8: NodeField<int8_t>(instance, p) = static_cast<int8_t>(value); return true;
        case PropertyType::Int16: NodeField<int16_t>(instance, p) = static_cast<int16_t>(value); return true;
        case PropertyType::Int32: NodeField<int32_t>(instance, p) = static_cast<int32_t>(value); return true;
        case PropertyType::Int64: NodeField<int64_t>(instance, p) = value; return true;
        case PropertyType::UInt8: NodeField<uint8_t>(instance, p) = static_cast<uint8_t>(value); return true;
        case PropertyType::UInt16: NodeField<uint16_t>(instance, p) = static_cast<uint16_t>(value); return true;
        case PropertyType::UInt32: NodeField<uint32_t>(instance, p) = static_cast<uint32_t>(value); return true;
        case PropertyType::UInt64: NodeField<uint64_t>(instance, p) = static_cast<uint64_t>(value); return true;
        case PropertyType::NodeRef:
            NodeField<Deki::NodeRef>(instance, p).targetId = static_cast<uint32_t>(value);
            return true;
        case PropertyType::Enum:
            switch (p.enumSize)
            {
                case 1: NodeField<uint8_t>(instance, p) = static_cast<uint8_t>(value); return true;
                case 2: NodeField<uint16_t>(instance, p) = static_cast<uint16_t>(value); return true;
                default: NodeField<int32_t>(instance, p) = static_cast<int32_t>(value); return true;
            }
        default: return false;
    }
}

bool IsWritten(const PropertyInfo& p)
{
    switch (p.type)
    {
        case PropertyType::Float:
        case PropertyType::Double:
        case PropertyType::Bool:
        case PropertyType::String:
        case PropertyType::PropertyRef:
        case PropertyType::AssetRef: return true;
        case PropertyType::Array:
            return p.elementType == PropertyType::Float || p.elementType == PropertyType::Int32 ||
                   p.elementType == PropertyType::String;
        default: break;
    }
    const uint64_t none = 0;
    PropertyInfo atZero = p;
    atZero.offset = 0;
    int64_t unused = 0;
    return ReadWhole(&none, atZero, unused);
}

void WriteValue(PackWriter& out, const void* instance, const PropertyInfo& p)
{
    switch (p.type)
    {
        case PropertyType::Float: out.Float(NodeField<float>(instance, p)); return;
        case PropertyType::Double: out.Float(static_cast<float>(NodeField<double>(instance, p))); return;
        case PropertyType::Bool: out.Bool(NodeField<bool>(instance, p)); return;
        case PropertyType::String: out.Text(NodeField<std::string>(instance, p)); return;
        case PropertyType::PropertyRef:
        {
            const auto& ref = NodeField<Deki::PropertyRef>(instance, p);
            out.Map(3);
            out.Text("component");
            out.Text(ref.component);
            out.Text("field");
            out.Text(ref.field);
            out.Text("object");
            out.Text(ref.object);
            return;
        }
        case PropertyType::AssetRef:
        {
            const auto& ref = NodeField<Deki::AssetRefBase>(instance, p);
            out.Map(2);
            out.Text("guid");
            out.Text(ref.guid);
            out.Text("source");
            out.Text(ref.source);
            return;
        }
        case PropertyType::Array:
            if (p.elementType == PropertyType::Float)
            {
                const auto& list = NodeField<std::vector<float>>(instance, p);
                out.List(list.size());
                for (const float value : list)
                {
                    out.Float(value);
                }
            }
            else if (p.elementType == PropertyType::Int32)
            {
                const auto& list = NodeField<std::vector<int32_t>>(instance, p);
                out.List(list.size());
                for (const int32_t value : list)
                {
                    out.Int(value);
                }
            }
            else
            {
                const auto& list = NodeField<std::vector<std::string>>(instance, p);
                out.List(list.size());
                for (const std::string& value : list)
                {
                    out.Text(value);
                }
            }
            return;
        default: break;
    }
    int64_t whole = 0;
    ReadWhole(instance, p, whole);
    out.Int(whole);
}

void WriteValues(PackWriter& out, const DekiNodeMeta& meta, const void* instance)
{
    size_t count = 0;
    for (int i = 0; i < meta.propertyCount; ++i)
    {
        count += IsWritten(meta.properties[i]) ? 1 : 0;
    }
    out.Map(count);
    for (int i = 0; i < meta.propertyCount; ++i)
    {
        if (IsWritten(meta.properties[i]))
        {
            out.Text(meta.properties[i].name);
            WriteValue(out, instance, meta.properties[i]);
        }
    }
}

void WriteGraph(PackWriter& out, const DraftGraph& graph, uint32_t nextId);

// The keys of every map go in alphabetical order, as the loader needs.
void WriteNode(PackWriter& out, const DraftNode& node)
{
    const bool hasChildren = !node.children.empty();
    out.Map(5 + (hasChildren ? 1 : 0) + (node.inner ? 1 : 0));
    if (hasChildren)
    {
        out.Text("children");
        out.List(node.children.size());
        for (const DraftChild& child : node.children)
        {
            out.Map(3);
            out.Text("enabled");
            out.Bool(child.enabled);
            out.Text("type");
            out.Text(child.meta->name);
            out.Text("values");
            WriteValues(out, *child.meta, child.instance);
        }
    }
    if (node.inner)
    {
        out.Text("graph");
        WriteGraph(out, *node.inner, 0);
    }
    out.Text("id");
    out.Int(node.id);
    out.Text("type");
    out.Text(node.meta->name);
    out.Text("values");
    WriteValues(out, *node.meta, node.instance);
    out.Text("x");
    out.Float(node.x);
    out.Text("y");
    out.Float(node.y);
}

void WriteGraph(PackWriter& out, const DraftGraph& graph, uint32_t nextId)
{
    out.Map(nextId ? 3 : 2);
    out.Text("links");
    out.List(graph.links.size());
    for (const DraftLink& link : graph.links)
    {
        out.Map(4);
        out.Text("from");
        out.Int(link.fromNode);
        out.Text("fromPin");
        out.Int(link.fromPin);
        out.Text("to");
        out.Int(link.toNode);
        out.Text("toPin");
        out.Int(link.toPin);
    }
    if (nextId)
    {
        out.Text("nextNodeId");
        out.Int(nextId);
    }
    out.Text("nodes");
    out.List(graph.nodes.size());
    for (const DraftNode& node : graph.nodes)
    {
        WriteNode(out, node);
    }
}

// ---------------------------------------------------------------------------
// Reading
// ---------------------------------------------------------------------------

void DestroyGraph(DraftGraph& graph);

void DestroyNode(DraftNode& node)
{
    for (DraftChild& child : node.children)
    {
        child.meta->destroyFunc(child.instance);
    }
    node.children.clear();
    if (node.inner)
    {
        DestroyGraph(*node.inner);
        delete node.inner;
        node.inner = nullptr;
    }
    if (node.instance)
    {
        node.meta->destroyFunc(node.instance);
        node.instance = nullptr;
    }
}

void DestroyGraph(DraftGraph& graph)
{
    for (DraftNode& node : graph.nodes)
    {
        DestroyNode(node);
    }
    graph.nodes.clear();
    graph.links.clear();
}

bool ReadText(SceneMsgPackParser& parser, std::string& out)
{
    const char* text = nullptr;
    uint16_t size = 0;
    if (!parser.ReadString(text, size))
    {
        return false;
    }
    out.assign(text, size);
    return true;
}

bool ReadType(SceneMsgPackParser& parser, const DekiNodeMeta*& meta, void*& instance)
{
    std::string name;
    if (instance || !ReadText(parser, name))
    {
        return false;
    }
    meta = NodeTypeRegistry::Instance().GetMeta(name);
    if (!meta)
    {
        DEKI_LOG_ERROR("NodeGraphDraft: this build has no node type '%s'", name.c_str());
        return false;
    }
    instance = meta->createFunc();
    return true;
}

bool ReadValues(SceneMsgPackParser& parser, const DekiNodeMeta* meta, void* instance)
{
    uint32_t count = 0;
    return instance && parser.ReadMapSize(count) &&
           SceneFormat::NodeFactory::Instance().Deserialize(meta->typeId, instance, parser, count);
}

bool ReadChild(SceneMsgPackParser& parser, DraftNode& node)
{
    DraftChild child;
    uint32_t count = 0;
    bool fine = parser.ReadMapSize(count);
    for (uint32_t i = 0; i < count && fine; ++i)
    {
        std::string key;
        fine = ReadText(parser, key);
        if (!fine)
        {
            break;
        }
        if (key == "enabled")
        {
            fine = parser.ReadBool(child.enabled);
        }
        else if (key == "type")
        {
            fine = ReadType(parser, child.meta, child.instance);
        }
        else if (key == "values")
        {
            fine = ReadValues(parser, child.meta, child.instance);
        }
        else
        {
            fine = parser.SkipValue();
        }
    }
    if (child.instance)
    {
        // Its node destroys it from here on, whatever comes of the rest.
        node.children.push_back(child);
    }
    return fine && child.instance;
}

bool ReadGraph(SceneMsgPackParser& parser, DraftGraph& graph, uint32_t& nextId);

bool ReadNode(SceneMsgPackParser& parser, DraftNode& node, uint32_t& nextId)
{
    uint32_t count = 0;
    if (!parser.ReadMapSize(count))
    {
        return false;
    }
    for (uint32_t i = 0; i < count; ++i)
    {
        std::string key;
        if (!ReadText(parser, key))
        {
            return false;
        }
        bool fine = true;
        if (key == "children")
        {
            uint32_t children = 0;
            fine = parser.ReadArraySize(children);
            for (uint32_t c = 0; c < children && fine; ++c)
            {
                fine = ReadChild(parser, node);
            }
        }
        else if (key == "graph")
        {
            if (!node.inner)
            {
                node.inner = new DraftGraph();
            }
            fine = ReadGraph(parser, *node.inner, nextId);
        }
        else if (key == "id")
        {
            int32_t id = 0;
            fine = parser.ReadInt(id) && id > 0;
            node.id = static_cast<uint32_t>(id);
            nextId = std::max(nextId, node.id + 1);
        }
        else if (key == "type")
        {
            fine = ReadType(parser, node.meta, node.instance);
        }
        else if (key == "values")
        {
            fine = ReadValues(parser, node.meta, node.instance);
        }
        else if (key == "x")
        {
            fine = parser.ReadFloat(node.x);
        }
        else if (key == "y")
        {
            fine = parser.ReadFloat(node.y);
        }
        else
        {
            fine = parser.SkipValue();
        }
        if (!fine)
        {
            return false;
        }
    }
    return node.id != 0 && node.instance;
}

bool ReadLink(SceneMsgPackParser& parser, DraftLink& link)
{
    uint32_t count = 0;
    if (!parser.ReadMapSize(count))
    {
        return false;
    }
    for (uint32_t i = 0; i < count; ++i)
    {
        std::string key;
        int32_t value = 0;
        if (!ReadText(parser, key) || !parser.ReadInt(value))
        {
            return false;
        }
        if (key == "from")
        {
            link.fromNode = static_cast<uint32_t>(value);
        }
        else if (key == "fromPin")
        {
            link.fromPin = value;
        }
        else if (key == "to")
        {
            link.toNode = static_cast<uint32_t>(value);
        }
        else if (key == "toPin")
        {
            link.toPin = value;
        }
    }
    return true;
}

bool ReadGraph(SceneMsgPackParser& parser, DraftGraph& graph, uint32_t& nextId)
{
    uint32_t count = 0;
    if (!parser.ReadMapSize(count))
    {
        return false;
    }
    for (uint32_t i = 0; i < count; ++i)
    {
        std::string key;
        if (!ReadText(parser, key))
        {
            return false;
        }
        if (key == "links")
        {
            uint32_t links = 0;
            if (!parser.ReadArraySize(links))
            {
                return false;
            }
            for (uint32_t l = 0; l < links; ++l)
            {
                graph.links.emplace_back();
                if (!ReadLink(parser, graph.links.back()))
                {
                    return false;
                }
            }
        }
        else if (key == "nodes")
        {
            uint32_t nodes = 0;
            if (!parser.ReadArraySize(nodes))
            {
                return false;
            }
            for (uint32_t n = 0; n < nodes; ++n)
            {
                // In the graph already, so a failure half way destroys it too.
                graph.nodes.emplace_back();
                if (!ReadNode(parser, graph.nodes.back(), nextId))
                {
                    return false;
                }
            }
        }
        else if (!parser.SkipValue())
        {
            return false;
        }
    }
    return true;
}

// ---------------------------------------------------------------------------
// Finding
// ---------------------------------------------------------------------------

DraftNode* FindIn(DraftGraph& graph, uint32_t id, uint32_t owner, uint32_t* outOwner)
{
    for (DraftNode& node : graph.nodes)
    {
        if (node.id == id)
        {
            if (outOwner)
            {
                *outOwner = owner;
            }
            return &node;
        }
        if (node.inner)
        {
            if (DraftNode* found = FindIn(*node.inner, id, node.id, outOwner))
            {
                return found;
            }
        }
    }
    return nullptr;
}

// Ids are unique in the whole draft, so a copy gets its own, inside too.
void GiveNewIds(DraftNode& node, uint32_t& nextId)
{
    node.id = nextId++;
    if (!node.inner)
    {
        return;
    }
    for (DraftNode& inside : node.inner->nodes)
    {
        const uint32_t before = inside.id;
        GiveNewIds(inside, nextId);
        for (DraftLink& link : node.inner->links)
        {
            // New ids are higher than any there was, so none is given twice.
            link.fromNode = link.fromNode == before ? inside.id : link.fromNode;
            link.toNode = link.toNode == before ? inside.id : link.toNode;
        }
    }
}

// The list of names that gives a node its outputs, or null.
std::vector<std::string>* OutputNames(const DraftNode& node)
{
    if (!node.meta->dynamicOutputsProperty)
    {
        return nullptr;
    }
    const PropertyInfo* p = FindNodeProperty(*node.meta, node.meta->dynamicOutputsProperty);
    if (!p || p->type != PropertyType::Array || p->elementType != PropertyType::String)
    {
        return nullptr;
    }
    return &NodeField<std::vector<std::string>>(node.instance, *p);
}

// A number without the zeros at its end.
std::string NumberText(double value)
{
    char text[40];
    std::snprintf(text, sizeof(text), "%.3f", value);
    std::string out = text;
    out.erase(out.find_last_not_of('0') + 1);
    if (!out.empty() && out.back() == '.')
    {
        out.pop_back();
    }
    return out == "-0" ? "0" : out;
}

bool ParseNumber(const std::string& text, double& out)
{
    char* end = nullptr;
    out = std::strtod(text.c_str(), &end);
    while (end && *end == ' ')
    {
        ++end;
    }
    return end && end != text.c_str() && *end == 0 && std::isfinite(out);
}
}  // namespace

NodeGraphDraft::~NodeGraphDraft()
{
    Clear();
}

void NodeGraphDraft::Clear()
{
    DestroyGraph(m_Root);
    m_NextId = 1;
}

bool NodeGraphDraft::Load(const uint8_t* data, size_t size)
{
    Clear();
    if (data && size)
    {
        SceneMsgPackParser parser(data, size);
        if (ReadGraph(parser, m_Root, m_NextId))
        {
            return true;
        }
    }
    DEKI_LOG_ERROR("NodeGraphDraft: not a graph this build can read (%u bytes)", static_cast<unsigned>(size));
    Clear();
    return false;
}

std::vector<uint8_t> NodeGraphDraft::Save() const
{
    PackWriter out;
    out.bytes.reserve(2048);
    WriteGraph(out, m_Root, m_NextId);
    return std::move(out.bytes);
}

DraftGraph* NodeGraphDraft::GraphOf(uint32_t owner)
{
    if (owner == 0)
    {
        return &m_Root;
    }
    DraftNode* node = FindNode(owner);
    return node ? node->inner : nullptr;
}

const DraftGraph* NodeGraphDraft::GraphOf(uint32_t owner) const
{
    return const_cast<NodeGraphDraft*>(this)->GraphOf(owner);
}

DraftNode* NodeGraphDraft::FindNode(uint32_t id)
{
    return id ? FindIn(m_Root, id, 0, nullptr) : nullptr;
}

const DraftNode* NodeGraphDraft::FindNode(uint32_t id) const
{
    return const_cast<NodeGraphDraft*>(this)->FindNode(id);
}

uint32_t NodeGraphDraft::OwnerOf(uint32_t id) const
{
    uint32_t owner = 0;
    FindIn(const_cast<DraftGraph&>(m_Root), id, 0, &owner);
    return owner;
}

uint32_t NodeGraphDraft::AddNode(const DekiNodeMeta& meta, float x, float y, uint32_t owner)
{
    DraftGraph* graph = GraphOf(owner);
    if (!graph)
    {
        return 0;
    }
    DraftNode node;
    node.id = m_NextId++;
    node.meta = &meta;
    node.instance = meta.createFunc();
    node.x = x;
    node.y = y;
    if (meta.subgraphCategory && *meta.subgraphCategory)
    {
        node.inner = new DraftGraph();
    }
    const uint32_t id = node.id;
    const bool entered = node.inner && meta.subgraphEntry && *meta.subgraphEntry;
    graph->nodes.push_back(std::move(node));
    if (entered)
    {
        if (const DekiNodeMeta* entry = NodeTypeRegistry::Instance().GetMeta(std::string(meta.subgraphEntry)))
        {
            AddNode(*entry, 60.0f, 60.0f, id);
        }
    }
    return id;
}

uint32_t NodeGraphDraft::CopyNode(uint32_t id, float dx, float dy)
{
    const DraftNode* node = FindNode(id);
    if (!node || node->meta->permanent)
    {
        return 0;
    }
    PackWriter out;
    WriteNode(out, *node);
    SceneMsgPackParser parser(out.bytes.data(), out.bytes.size());
    DraftNode copy;
    uint32_t unused = 0;
    if (!ReadNode(parser, copy, unused))
    {
        DestroyNode(copy);
        return 0;
    }
    copy.x += dx;
    copy.y += dy;
    GiveNewIds(copy, m_NextId);
    const uint32_t copyId = copy.id;
    GraphOf(OwnerOf(id))->nodes.push_back(copy);
    return copyId;
}

void NodeGraphDraft::AddPermanentNodes(const char* domain)
{
    // An entry node is permanent too, but belongs inside its node.
    const auto& all = NodeTypeRegistry::Instance().GetAllNodes();
    auto isEntry = [&](const DekiNodeMeta* meta)
    {
        return std::any_of(all.begin(), all.end(), [&](const DekiNodeMeta* other)
                           { return other->subgraphEntry && std::strcmp(other->subgraphEntry, meta->name) == 0; });
    };
    const size_t length = std::strlen(domain);
    float y = 40.0f;
    for (const DraftNode& node : m_Root.nodes)
    {
        y = node.meta->permanent ? std::max(y, node.y + 130.0f) : y;
    }
    for (const DekiNodeMeta* meta : all)
    {
        const bool ours = std::strncmp(meta->category, domain, length) == 0 && meta->category[length] == '/';
        const bool there = std::any_of(m_Root.nodes.begin(), m_Root.nodes.end(),
                                       [&](const DraftNode& node) { return node.meta == meta; });
        if (ours && meta->permanent && !there && !isEntry(meta))
        {
            AddNode(*meta, 40.0f, y);
            y += 130.0f;
        }
    }
}

bool NodeGraphDraft::RemoveNode(uint32_t id)
{
    DraftGraph* graph = GraphOf(OwnerOf(id));
    auto it = std::find_if(graph->nodes.begin(), graph->nodes.end(), [id](const DraftNode& n) { return n.id == id; });
    if (it == graph->nodes.end() || it->meta->permanent)
    {
        return false;
    }
    DestroyNode(*it);
    graph->nodes.erase(it);
    std::erase_if(graph->links, [id](const DraftLink& link) { return link.fromNode == id || link.toNode == id; });
    return true;
}

bool NodeGraphDraft::AddLink(const DraftLink& link)
{
    const DraftNode* from = FindNode(link.fromNode);
    const DraftNode* to = FindNode(link.toNode);
    if (!from || !to || OwnerOf(link.fromNode) != OwnerOf(link.toNode) || link.fromPin < 0 || link.toPin < 0 ||
        link.fromPin >= OutputCount(*from) || link.toPin >= to->meta->inputPinCount)
    {
        return false;
    }
    RemoveLinkFrom(link.fromNode, link.fromPin);
    GraphOf(OwnerOf(link.fromNode))->links.push_back(link);
    return true;
}

bool NodeGraphDraft::RemoveLinkFrom(uint32_t node, int32_t pin)
{
    return std::erase_if(GraphOf(OwnerOf(node))->links,
                         [&](const DraftLink& link) { return link.fromNode == node && link.fromPin == pin; }) > 0;
}

const DraftLink* NodeGraphDraft::LinkFrom(uint32_t node, int32_t pin) const
{
    for (const DraftLink& link : GraphOf(OwnerOf(node))->links)
    {
        if (link.fromNode == node && link.fromPin == pin)
        {
            return &link;
        }
    }
    return nullptr;
}

int NodeGraphDraft::OutputCount(const DraftNode& node)
{
    if (const std::vector<std::string>* names = OutputNames(node))
    {
        return static_cast<int>(names->size());
    }
    if (node.meta->dynamicOutputsProperty)
    {
        const PropertyInfo* p = FindNodeProperty(*node.meta, node.meta->dynamicOutputsProperty);
        int64_t count = 0;
        return p && ReadWhole(node.instance, *p, count) ? static_cast<int>(count) : 0;
    }
    return node.meta->outputPinCount;
}

std::string NodeGraphDraft::OutputName(const DraftNode& node, int pin)
{
    if (pin < 0 || pin >= OutputCount(node))
    {
        return "";
    }
    if (const std::vector<std::string>* names = OutputNames(node))
    {
        return (*names)[static_cast<size_t>(pin)];
    }
    return node.meta->dynamicOutputsProperty ? std::to_string(pin) : node.meta->outputPins[pin];
}

bool NodeGraphDraft::AddOutput(uint32_t node, const std::string& name)
{
    DraftNode* found = FindNode(node);
    std::vector<std::string>* names = found ? OutputNames(*found) : nullptr;
    if (!names)
    {
        return false;
    }
    names->push_back(name);
    return true;
}

bool NodeGraphDraft::RemoveOutput(uint32_t node, int pin)
{
    DraftNode* found = FindNode(node);
    std::vector<std::string>* names = found ? OutputNames(*found) : nullptr;
    if (!names || pin < 0 || pin >= static_cast<int>(names->size()))
    {
        return false;
    }
    names->erase(names->begin() + pin);
    RemoveLinkFrom(node, pin);
    for (DraftLink& link : GraphOf(OwnerOf(node))->links)
    {
        if (link.fromNode == node && link.fromPin > pin)
        {
            --link.fromPin;
        }
    }
    return true;
}

int NodeGraphDraft::AddChild(uint32_t node, const DekiNodeMeta& meta)
{
    DraftNode* found = FindNode(node);
    if (!found || !found->meta->childCategory)
    {
        return -1;
    }
    DraftChild child;
    child.meta = &meta;
    child.instance = meta.createFunc();
    found->children.push_back(child);
    return static_cast<int>(found->children.size()) - 1;
}

bool NodeGraphDraft::RemoveChild(uint32_t node, int index)
{
    DraftNode* found = FindNode(node);
    if (!found || index < 0 || index >= static_cast<int>(found->children.size()))
    {
        return false;
    }
    DraftChild& child = found->children[static_cast<size_t>(index)];
    child.meta->destroyFunc(child.instance);
    found->children.erase(found->children.begin() + index);
    return true;
}

std::string NodeGraphDraft::TypeTitle(const DekiNodeMeta& meta)
{
    if (meta.displayName && *meta.displayName)
    {
        return meta.displayName;
    }
    // "HeroJump" reads "Hero Jump".
    std::string title;
    for (const char* c = meta.name; *c; ++c)
    {
        const bool upper = *c >= 'A' && *c <= 'Z';
        if (upper && !title.empty() && c[-1] >= 'a' && c[-1] <= 'z')
        {
            title += ' ';
        }
        title += *c;
    }
    return title;
}

std::string NodeGraphDraft::Title(const DekiNodeMeta& meta, const void* instance)
{
    if (meta.titleProperty)
    {
        const PropertyInfo* p = FindNodeProperty(meta, meta.titleProperty);
        if (p && p->type == PropertyType::String && !NodeField<std::string>(instance, *p).empty())
        {
            return NodeField<std::string>(instance, *p);
        }
    }
    return TypeTitle(meta);
}

const PropertyInfo* FindNodeProperty(const DekiNodeMeta& meta, const char* name)
{
    for (int i = 0; i < meta.propertyCount && name; ++i)
    {
        if (std::strcmp(meta.properties[i].name, name) == 0)
        {
            return &meta.properties[i];
        }
    }
    return nullptr;
}

std::string NodeValueText(const void* instance, const PropertyInfo& p)
{
    switch (p.type)
    {
        case PropertyType::Float: return NumberText(NodeField<float>(instance, p));
        case PropertyType::Double: return NumberText(NodeField<double>(instance, p));
        case PropertyType::Bool: return NodeField<bool>(instance, p) ? "true" : "false";
        case PropertyType::String: return NodeField<std::string>(instance, p);
        default: break;
    }
    int64_t whole = 0;
    if (!ReadWhole(instance, p, whole))
    {
        return "";
    }
    if (p.type == PropertyType::Enum)
    {
        const int index = Deki::EnumIndexForValue(p, static_cast<int32_t>(whole));
        if (index >= 0)
        {
            return p.enumValues[index];
        }
    }
    return std::to_string(whole);
}

bool SetNodeValueText(void* instance, const PropertyInfo& p, const std::string& text)
{
    if (p.type == PropertyType::String)
    {
        NodeField<std::string>(instance, p) = text;
        return true;
    }
    if (p.type == PropertyType::Bool)
    {
        if (text != "true" && text != "false")
        {
            return false;
        }
        NodeField<bool>(instance, p) = text == "true";
        return true;
    }
    if (p.type == PropertyType::Enum)
    {
        int32_t value = 0;
        return Deki::EnumValueForName(p, text.c_str(), value) && WriteWhole(instance, p, value);
    }
    double number = 0.0;
    if (!ParseNumber(text, number))
    {
        return false;
    }
    if (p.hasRange)
    {
        number = std::clamp(number, static_cast<double>(p.minValue), static_cast<double>(p.maxValue));
    }
    if (p.type == PropertyType::Float)
    {
        NodeField<float>(instance, p) = static_cast<float>(number);
        return true;
    }
    if (p.type == PropertyType::Double)
    {
        NodeField<double>(instance, p) = number;
        return true;
    }
    return WriteWhole(instance, p, std::llround(number));
}

}  // namespace DekiNodeGraph

#endif  // DEKI_HAS_DESCRIPTIONS
