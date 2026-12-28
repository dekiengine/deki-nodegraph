#pragma once

#include <deki/Component.h>

#include <cstddef>
#include <cstdint>
#include <string>

namespace DekiNodeGraph
{

/// A component that runs a node graph, as deki-fsm's FsmComponent does.
///
/// A node editor inside the game works on any component with this interface:
/// it finds them with ComponentInterfaceAdapters, asks for the graph they were
/// given, and hands them a changed one while the game runs. It never names
/// their classes.
class INodeGraphHost
{
public:
    static constexpr uint32_t kInterfaceID = Deki::HashString("INodeGraphHost");

    virtual ~INodeGraphHost() = default;

    /// The first part of the category of the nodes this graph is made of
    /// ("Fsm" for "Fsm/Flow").
    virtual const char* GraphDomain() const = 0;

    /// The GUID of the graph asset the component was given, or "".
    virtual std::string GraphGuid() const = 0;

    /// Runs the compiled graph (MessagePack) in `data` from its beginning, in
    /// place of the asset. False, still running what it ran, when it cannot be
    /// loaded; the reason is logged.
    virtual bool RunGraph(const uint8_t* data, size_t size) = 0;

    /// True while node `id` is what the graph is doing, for an editor to light
    /// it up.
    virtual bool IsNodeRunning([[maybe_unused]] uint32_t id) const { return false; }

    /// What stopped the graph, or "" while it runs.
    virtual const std::string& GraphError() const = 0;
};

}  // namespace DekiNodeGraph
