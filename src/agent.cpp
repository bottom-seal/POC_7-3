#include "agent.h"

#include <curl/curl.h>

#include <cstdlib>
#include <fstream>
#include <regex>
#include <sstream>
#include <string>

#include "api_client.h"
#include "api_db.h"

static std::string lower(std::string s) {
    for (char& ch : s) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return s;
}

static size_t write_string(void* data, size_t size, size_t count, void* out) {
    static_cast<std::string*>(out)->append(static_cast<char*>(data), size * count);
    return size * count;
}

static std::string runtime_prompt() {
    std::ifstream file("runtime/AGENT_PROMPT.md");
    if (!file) {
        return "Choose a supported API and return only JSON with api, confidence, params, followup.";
    }
    std::ostringstream out;
    out << file.rdbuf();
    return out.str();
}

static json selection_response(const json& selected) {
    std::string api = selected.value("api", "");
    double confidence = selected.value("confidence", 0.0);
    json db = load_database();
    try {
        api_by_name(db, api);
    } catch (const std::exception&) {
        confidence = 0.0;
    }

    if (confidence < 0.7) {
        return {
            {"status", "need_followup"},
            {"question", selected.value("followup", "Which target do you want to test: users, service principals, or conditional access policies?")}
        };
    }

    json params = selected.value("params", json::object());
    if (!params.is_object()) {
        params = json::object();
    }
    json selection = {{"api", api}, {"path", api_by_name(db, api).value("path", "")}, {"params", params}};
    return {
        {"status", "need_credential"},
        {"selection", selection},
        {"request", build_request(selection)},
        {"message", "API selected. Provide an access token to send it."}
    };
}

static json heuristic_select(const std::string& text) {
    std::string s = lower(text);
    std::string api;
    if (s.find("conditional access") != std::string::npos || s.find("policy") != std::string::npos) {
        api = "conditional-access-policies";
    } else if (s.find("service principal") != std::string::npos || s.find("application") != std::string::npos || s.find("app registration") != std::string::npos) {
        api = "service-principals";
    } else if (s.find("user") != std::string::npos || s.find("account") != std::string::npos) {
        api = "users";
    }

    if (api.empty()) {
        return {{"api", ""}, {"confidence", 0.0}};
    }

    json params = json::object();
    std::smatch match;
    if (std::regex_search(s, match, std::regex(R"((top\s*[=:]?\s*|first\s+)(\d+))"))) {
        params["top"] = match[2].str();
    }
    if (std::regex_search(s, match, std::regex(R"(select\s+([a-z0-9_, ]+))"))) {
        std::string value = match[1].str();
        while (!value.empty() && value.back() == ' ') {
            value.pop_back();
        }
        params["select"] = value;
    }
    return {{"api", api}, {"confidence", 0.9}, {"params", params}};
}

static json call_llm(const json& messages) {
    const char* key = std::getenv("OPENAI_API_KEY");
    if (!key || !*key) {
        return json();
    }

    std::string base = std::getenv("OPENAI_BASE_URL") ? std::getenv("OPENAI_BASE_URL") : "https://api.openai.com/v1";
    while (!base.empty() && base.back() == '/') {
        base.pop_back();
    }
    std::string model = std::getenv("OPENAI_MODEL") ? std::getenv("OPENAI_MODEL") : "gpt-4.1-mini";
    json body = {
        {"model", model},
        {"response_format", {{"type", "json_object"}}},
        {"messages", messages}
    };

    CURL* curl = curl_easy_init();
    if (!curl) {
        return json();
    }
    std::string response;
    struct curl_slist* headers = nullptr;
    std::string auth = std::string("Authorization: Bearer ") + key;
    headers = curl_slist_append(headers, auth.c_str());
    headers = curl_slist_append(headers, "Content-Type: application/json");
    std::string url = base + "/chat/completions";
    std::string payload = body.dump();
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, payload.c_str());
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "api-diagnostic-poc/1.0");
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 45L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_string);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    CURLcode result = curl_easy_perform(curl);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    if (result != CURLE_OK) {
        return json();
    }

    json parsed = json::parse(response, nullptr, false);
    if (parsed.is_discarded() || !parsed.contains("choices")) {
        return json();
    }
    json selected = json::parse(parsed["choices"][0]["message"].value("content", ""), nullptr, false);
    return selected.is_discarded() ? json() : selected;
}

static json llm_pick_api(const std::string& text) {
    return call_llm({
        {{"role", "system"}, {"content", runtime_prompt()}},
        {{"role", "user"}, {"content", "Select the API only. User request: " + text}}
    });
}

static json llm_extract_params(const std::string& text, const json& api) {
    return call_llm({
        {{"role", "system"}, {"content", runtime_prompt()}},
        {{"role", "user"}, {"content",
            "Extract params for this selected API from the same user request.\n"
            "Selected API metadata from data/api_db.json:\n" + api.dump(2) +
            "\nUser request:\n" + text}}
    });
}

static json heuristic_params(const std::string& text) {
    std::string s = lower(text);
    json params = json::object();
    std::smatch match;
    if (std::regex_search(s, match, std::regex(R"((top\s*[=:]?\s*|first\s+)(\d+))"))) {
        params["top"] = match[2].str();
    }
    if (std::regex_search(s, match, std::regex(R"(select\s+([a-z0-9_, ]+))"))) {
        std::string value = match[1].str();
        while (!value.empty() && value.back() == ' ') {
            value.pop_back();
        }
        params["select"] = value;
    }
    return {{"params", params}, {"confidence", 0.9}};
}

json agent_query(json& session, const std::string& text) {
    if (!session.is_object()) {
        session = json::object();
    }

    std::string effective = text;
    if (session.value("status", "") == "need_followup") {
        effective = session.value("originalQuery", "") + "\nFollow-up answer: " + text;
    } else {
        session["originalQuery"] = text;
    }

    json selected = llm_pick_api(effective);
    if (!selected.is_object()) {
        selected = heuristic_select(effective);
        if (selected.value("confidence", 0.0) < 0.7) {
            selected["followup"] = "Which target do you want to test: users, service principals, or conditional access policies?";
        }
    }

    if (selected.value("confidence", 0.0) >= 0.7) {
        json db = load_database();
        try {
            const json& api = api_by_name(db, selected.value("api", ""));
            json extracted = llm_extract_params(effective, api);
            if (!extracted.is_object()) {
                extracted = heuristic_params(effective);
            }
            if (extracted.value("confidence", 0.0) < 0.7) {
                selected["confidence"] = extracted.value("confidence", 0.0);
                selected["followup"] = extracted.value("followup", "Which parameter value should be used?");
            } else {
                selected["params"] = extracted.value("params", json::object());
            }
        } catch (const std::exception&) {
            selected["confidence"] = 0.0;
            selected["followup"] = "Which target do you want to test: users, service principals, or conditional access policies?";
        }
    }

    json result = selection_response(selected);
    session["status"] = result.value("status", "");
    session["lastQuery"] = text;
    session["lastResult"] = result;
    if (result.contains("selection")) {
        session["selection"] = result["selection"];
        session.erase("originalQuery");
    }
    return result;
}
