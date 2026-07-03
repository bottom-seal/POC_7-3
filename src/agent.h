#pragma once

#include <string>

#include <nlohmann/json.hpp>

using json = nlohmann::json;

json agent_query(json& session, const std::string& text);
