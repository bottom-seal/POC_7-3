#pragma once

#include <string>

#include <nlohmann/json.hpp>

using json = nlohmann::json;

json build_request(const json& selection, const std::string& token = "");
json send_api(const json& selection, const std::string& token);
