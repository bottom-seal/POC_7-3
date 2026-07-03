#pragma once

#include <string>

#include <nlohmann/json.hpp>

using json = nlohmann::json;

json fallback_database();
json load_database();
void save_database(const json& data);
const json& api_by_name(const json& db, const std::string& name);
