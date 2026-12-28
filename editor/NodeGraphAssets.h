#pragma once

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace DekiNodeGraph
{

/// Every asset the nodes of a graph document name, by GUID: the sound an
/// action plays, the animation another one starts. States, groups and child
/// stacks are looked through too.
inline void CollectGraphAssets(const nlohmann::json& part, std::vector<std::string>& guids)
{
    if (part.is_object())
    {
        // An AssetRef: the asset, and the file it came from when that differs.
        for (const char* key : { "guid", "source" })
        {
            const auto it = part.find(key);
            if (part.contains("guid") && it != part.end() && it->is_string() &&
                !it->get_ref<const std::string&>().empty())
            {
                guids.push_back(it->get<std::string>());
            }
        }
    }
    if (part.is_structured())
    {
        for (const nlohmann::json& inner : part)
        {
            CollectGraphAssets(inner, guids);
        }
    }
}

/// Tells the asset pipeline which assets a graph uses, so a build ships them.
/// Safe to call again.
void RegisterGraphAssets();
/// Forgets that it was told, when the pipeline drops its callbacks.
void ForgetGraphAssets();

}  // namespace DekiNodeGraph
