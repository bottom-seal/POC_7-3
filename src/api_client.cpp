#include "api_client.h"

#include <curl/curl.h>

#include <stdexcept>
#include <string>

#include "api_db.h"

static std::string normalize_param(const json& api, const std::string& name) {
    if (!name.empty() && name[0] == '$') {
        return name;
    }
    std::string odata = "$" + name;
    for (const auto& param : api.value("params", json::array())) {
        if (param.value("name", "") == odata) {
            return odata;
        }
    }
    return name;
}

static size_t write_string(void* data, size_t size, size_t count, void* out) {
    static_cast<std::string*>(out)->append(static_cast<char*>(data), size * count);
    return size * count;
}

static std::string url_encode(CURL* curl, const std::string& value) {
    char* raw = curl_easy_escape(curl, value.c_str(), static_cast<int>(value.size()));
    if (!raw) {
        throw std::runtime_error("url encode failed");
    }
    std::string out(raw);
    curl_free(raw);
    return out;
}

json build_request(const json& selection, const std::string& token) {
    json db = load_database();
    const json& api = api_by_name(db, selection.at("api").get<std::string>());
    CURL* curl = curl_easy_init();
    if (!curl) {
        throw std::runtime_error("curl init failed");
    }

    json headers = {{"Accept", "application/json"}};
    if (!token.empty()) {
        headers["Authorization"] = "Bearer " + token;
    }

    std::string url = api.value("baseUrl", "") + api.value("path", "");
    char separator = '?';
    json params = selection.value("params", json::object());
    if (!params.is_object()) {
        params = json::object();
    }

    for (auto it = params.begin(); it != params.end(); ++it) {
        std::string name = normalize_param(api, it.key());
        std::string value = it.value().is_string() ? it.value().get<std::string>() : it.value().dump();
        std::string location = "query";
        for (const auto& param : api.value("params", json::array())) {
            if (param.value("name", "") == name) {
                location = param.value("in", "query");
                break;
            }
        }
        if (location == "header") {
            headers[name] = value;
        } else {
            url += separator;
            url += url_encode(curl, name) + "=" + url_encode(curl, value);
            separator = '&';
        }
    }
    curl_easy_cleanup(curl);
    return {{"method", "GET"}, {"url", url}, {"headers", headers}};
}

json send_api(const json& selection, const std::string& token) {
    json request = build_request(selection, token);
    CURL* curl = curl_easy_init();
    if (!curl) {
        throw std::runtime_error("curl init failed");
    }

    struct curl_slist* header_list = nullptr;
    for (const auto& item : request["headers"].items()) {
        std::string header = item.key() + ": " + item.value().get<std::string>();
        header_list = curl_slist_append(header_list, header.c_str());
    }

    std::string body;
    curl_easy_setopt(curl, CURLOPT_URL, request["url"].get<std::string>().c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, header_list);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "api-diagnostic-poc/1.0");
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 5L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_string);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
    CURLcode result = curl_easy_perform(curl);
    long status = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    curl_slist_free_all(header_list);
    curl_easy_cleanup(curl);

    json parsed = json::parse(body, nullptr, false);
    return {
        {"status", status},
        {"body", body},
        {"json", parsed.is_discarded() ? json(nullptr) : parsed},
        {"curlOk", result == CURLE_OK},
        {"curlError", result == CURLE_OK ? "" : curl_easy_strerror(result)}
    };
}
