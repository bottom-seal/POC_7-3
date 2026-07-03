#include "api_db.h"

#include <cstdlib>
#include <fstream>
#include <stdexcept>

static const char* db_file = "data/api_db.json";

json fallback_database() {
    return {
        {"apis", {
            {
                {"name", "users"},
                {"baseUrl", "https://graph.microsoft.com/v1.0"},
                {"path", "/users"},
                {"params", {
                    {{"description", "Indicates the requested consistency level. Documentation URL: https://docs.microsoft.com/graph/aad-advanced-queries"}, {"in", "header"}, {"name", "ConsistencyLevel"}, {"required", false}, {"type", "string"}},
                    {{"description", "Show only the first n items"}, {"in", "query"}, {"name", "$top"}, {"required", false}, {"type", "integer"}},
                    {{"description", "Search items by search phrases"}, {"in", "query"}, {"name", "$search"}, {"required", false}, {"type", "string"}},
                    {{"description", "Filter items by property values"}, {"in", "query"}, {"name", "$filter"}, {"required", false}, {"type", "string"}},
                    {{"description", "Include count of items"}, {"in", "query"}, {"name", "$count"}, {"required", false}, {"type", "boolean"}},
                    {{"description", "Order items by property values"}, {"in", "query"}, {"name", "$orderby"}, {"required", false}, {"type", "array<string>"}},
                    {{"description", "Select properties to be returned"}, {"in", "query"}, {"name", "$select"}, {"required", false}, {"type", "array<string>"}},
                    {{"description", "Expand related entities"}, {"in", "query"}, {"name", "$expand"}, {"required", false}, {"type", "array<string>"}}
                }}
            },
            {
                {"name", "service-principals"},
                {"baseUrl", "https://graph.microsoft.com/v1.0"},
                {"path", "/servicePrincipals"},
                {"params", {
                    {{"description", "Indicates the requested consistency level. Documentation URL: https://docs.microsoft.com/graph/aad-advanced-queries"}, {"in", "header"}, {"name", "ConsistencyLevel"}, {"required", false}, {"type", "string"}},
                    {{"description", "Show only the first n items"}, {"in", "query"}, {"name", "$top"}, {"required", false}, {"type", "integer"}},
                    {{"description", "Skip the first n items"}, {"in", "query"}, {"name", "$skip"}, {"required", false}, {"type", "integer"}},
                    {{"description", "Search items by search phrases"}, {"in", "query"}, {"name", "$search"}, {"required", false}, {"type", "string"}},
                    {{"description", "Filter items by property values"}, {"in", "query"}, {"name", "$filter"}, {"required", false}, {"type", "string"}},
                    {{"description", "Include count of items"}, {"in", "query"}, {"name", "$count"}, {"required", false}, {"type", "boolean"}},
                    {{"description", "Order items by property values"}, {"in", "query"}, {"name", "$orderby"}, {"required", false}, {"type", "array<string>"}},
                    {{"description", "Select properties to be returned"}, {"in", "query"}, {"name", "$select"}, {"required", false}, {"type", "array<string>"}},
                    {{"description", "Expand related entities"}, {"in", "query"}, {"name", "$expand"}, {"required", false}, {"type", "array<string>"}}
                }}
            },
            {
                {"name", "conditional-access-policies"},
                {"baseUrl", "https://graph.microsoft.com/v1.0"},
                {"path", "/identity/conditionalAccess/policies"},
                {"params", {
                    {{"description", "Show only the first n items"}, {"in", "query"}, {"name", "$top"}, {"required", false}, {"type", "integer"}},
                    {{"description", "Skip the first n items"}, {"in", "query"}, {"name", "$skip"}, {"required", false}, {"type", "integer"}},
                    {{"description", "Search items by search phrases"}, {"in", "query"}, {"name", "$search"}, {"required", false}, {"type", "string"}},
                    {{"description", "Filter items by property values"}, {"in", "query"}, {"name", "$filter"}, {"required", false}, {"type", "string"}},
                    {{"description", "Include count of items"}, {"in", "query"}, {"name", "$count"}, {"required", false}, {"type", "boolean"}},
                    {{"description", "Order items by property values"}, {"in", "query"}, {"name", "$orderby"}, {"required", false}, {"type", "array<string>"}},
                    {{"description", "Select properties to be returned"}, {"in", "query"}, {"name", "$select"}, {"required", false}, {"type", "array<string>"}},
                    {{"description", "Expand related entities"}, {"in", "query"}, {"name", "$expand"}, {"required", false}, {"type", "array<string>"}}
                }}
            }
        }}
    };
}

json load_database() {
    std::ifstream file(db_file);
    if (!file) {
        return fallback_database();
    }
    json data;
    file >> data;
    return data;
}

void save_database(const json& data) {
    system("mkdir -p data");
    std::ofstream(db_file) << data.dump(2) << "\n";
}

const json& api_by_name(const json& db, const std::string& name) {
    for (const auto& api : db.at("apis")) {
        if (api.value("name", "") == name) {
            return api;
        }
    }
    throw std::runtime_error("unknown api: " + name);
}
