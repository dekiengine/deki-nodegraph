#ifdef DEKI_EDITOR

#include "NodeGraphAssets.h"

#include <deki-editor/AssetPipeline.h>

#include "deki-nodegraph/NodeGraphDomainRegistry.h"

#include <filesystem>
#include <fstream>

namespace DekiNodeGraph
{
namespace
{
bool s_Registered = false;

std::vector<std::string> AssetsOf(const std::string& absolutePath)
{
    std::vector<std::string> guids;
    std::ifstream file(std::filesystem::path(absolutePath), std::ios::binary);
    const nlohmann::json graph = nlohmann::json::parse(file, nullptr, /*allow_exceptions=*/false);
    // Other kinds of asset end in .asset too.
    if (graph.is_object() && graph.contains("type") && graph["type"].is_string() &&
        NodeGraphDomainRegistry::Instance().Get(graph["type"].get<std::string>()))
    {
        CollectGraphAssets(graph, guids);
    }
    return guids;
}
}  // namespace

void RegisterGraphAssets()
{
    if (s_Registered)
    {
        return;
    }
    s_Registered = true;
    DekiEditor::AssetPipeline::OnStarted(
        [](DekiEditor::AssetPipeline* pipeline)
        {
            pipeline->RegisterDependencyReporter(".asset",
                                                 [](const std::string& absolutePath, DekiEditor::AssetPipeline*)
                                                 { return AssetsOf(absolutePath); });
        });
}

void ForgetGraphAssets()
{
    s_Registered = false;
}

}  // namespace DekiNodeGraph

#endif  // DEKI_EDITOR
