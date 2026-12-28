// The assets a graph names must ship with it: a build that leaves one out
// plays no sound, with nothing wrong on the PC.

#include <gtest/gtest.h>

#include "../editor/NodeGraphAssets.h"

using namespace DekiNodeGraph;

TEST(NodeGraphAssets, FindsThemInsideStatesAndChildStacks)
{
    const auto graph = nlohmann::json::parse(R"({
      "type": "FsmGraph",
      "nodes": [
        { "id": 1, "type": "FsmState", "values": { "name": "Eat" },
          "graph": { "nodes": [ { "id": 2, "type": "PlaySound",
            "values": { "sound": { "guid": "beep", "source": "" }, "volume": 0.5 } } ] } },
        { "id": 3, "type": "Stack", "values": {},
          "children": [ { "type": "Show", "values": { "sprite": { "guid": "frame", "source": "sheet" } } } ] }
      ] })");
    std::vector<std::string> guids;
    CollectGraphAssets(graph, guids);
    EXPECT_EQ(guids, (std::vector<std::string>{ "beep", "frame", "sheet" }));
}

TEST(NodeGraphAssets, LeavesOutEmptyReferencesAndOtherValues)
{
    const auto graph = nlohmann::json::parse(R"({
      "nodes": [ { "id": 1, "values": {
        "sound": { "guid": "", "source": "" },
        "target": { "object": "Cat", "component": "Transform", "field": "x" },
        "source": "a text of a node's own" } } ] })");
    std::vector<std::string> guids;
    CollectGraphAssets(graph, guids);
    EXPECT_TRUE(guids.empty());
}
