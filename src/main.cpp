#include <curl/curl.h>

#include <fstream>
#include <iostream>
#include <string>

#include <nlohmann/json.hpp>

#include "agent.h"
#include "api_client.h"
#include "api_db.h"
#include "http_server.h"

using json = nlohmann::json;

static int self_check() {
    json db = fallback_database();
    if (api_by_name(db, "users").value("path", "") != "/users") {
        return 1;
    }

    json params = json::object();
    params["top"] = "1";
    params["select"] = "id,displayName";
    json selection = json::object();
    selection["api"] = "users";
    selection["params"] = params;

    json request = build_request(selection, "token");
    std::string url = request.value("url", "");
    if (request.value("method", "") != "GET" ||
        url.find("/users?") == std::string::npos ||
        url.find("%24top=1") == std::string::npos ||
        url.find("%24select=id%2CdisplayName") == std::string::npos) {
        return 1;
    }

    json session = json::object();
    json first = agent_query(session, "test the API");
    json second = agent_query(session, "users top 1");
    if (first.value("status", "") != "need_followup" ||
        second.value("status", "") != "need_credential" ||
        second["selection"].value("api", "") != "users") {
        return 1;
    }

    return 0;
}

int main(int argc, char** argv) {
    curl_global_init(CURL_GLOBAL_DEFAULT);
    try {
        if (argc > 1 && std::string(argv[1]) == "--self-check") {
            return self_check();
        }
        if (!std::ifstream("data/api_db.json")) {
            save_database(fallback_database());
        }
        serve();
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << "\n";
        curl_global_cleanup();
        return 1;
    }
    curl_global_cleanup();
    return 0;
}
