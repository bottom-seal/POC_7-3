#include "http_server.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <regex>
#include <sstream>
#include <stdexcept>
#include <string>

#include <nlohmann/json.hpp>

#include "agent.h"
#include "api_client.h"
#include "api_db.h"

using json = nlohmann::json;

static std::map<std::string, std::string> tokens;
static std::map<std::string, json> sessions;

struct HttpRequest {
    std::string method;
    std::string path;
    std::string body;
};

static std::string session_id() {
    static std::mt19937_64 rng{std::random_device{}()};
    std::ostringstream out;
    out << std::hex << rng() << rng();
    return out.str();
}

static HttpRequest parse_request(const std::string& raw) {
    std::istringstream in(raw);
    HttpRequest req;
    in >> req.method >> req.path;
    size_t header_end = raw.find("\r\n\r\n");
    if (header_end != std::string::npos) {
        req.body = raw.substr(header_end + 4);
    }
    return req;
}

static std::string read_file(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return "";
    }
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

static std::string http_response(int status, const std::string& type, const std::string& body) {
    std::string label = status == 200 ? "OK" : status == 404 ? "Not Found" : "Bad Request";
    std::ostringstream out;
    out << "HTTP/1.1 " << status << " " << label << "\r\n"
        << "Content-Type: " << type << "\r\n"
        << "Content-Length: " << body.size() << "\r\n"
        << "Connection: close\r\n\r\n"
        << body;
    return out.str();
}

static std::string json_response(const json& data, int status = 200) {
    return http_response(status, "application/json", data.dump(2));
}

static std::string handle(const HttpRequest& req) {
    try {
        if (req.method == "GET" && (req.path == "/" || req.path == "/static/index.html")) {
            std::string body = read_file("static/index.html");
            return body.empty()
                ? http_response(404, "text/plain", "not found")
                : http_response(200, "text/html", body);
        }

        json payload = req.body.empty() ? json::object() : json::parse(req.body);
        if (req.method == "POST" && req.path == "/api/generate-db") {
            json db = fallback_database();
            save_database(db);
            return json_response({{"status", "ok"}, {"database", db}});
        }
        if (req.method == "POST" && req.path == "/api/query") {
            std::string id = payload.value("sessionId", "");
            if (id.empty()) {
                id = session_id();
            }
            json result = agent_query(sessions[id], payload.value("query", ""));
            result["sessionId"] = id;
            return json_response(result);
        }
        if (req.method == "POST" && req.path == "/api/credential") {
            std::string id = payload.value("sessionId", "");
            if (id.empty()) {
                id = session_id();
            }
            std::string token = payload.value("token", "");
            if (token.empty()) {
                return json_response({{"status", "need_credential"}, {"sessionId", id}, {"message", "Paste an access token to continue."}});
            }
            json selection = payload.contains("selection")
                ? payload["selection"]
                : sessions[id].value("selection", json::object());
            if (!selection.contains("api")) {
                return json_response({{"status", "need_followup"}, {"sessionId", id}, {"question", "Send a query before sending credentials."}});
            }
            tokens[id] = token;
            json result = {{"status", "sent"}, {"sessionId", id}, {"request", build_request(selection)}, {"response", send_api(selection, token)}};
            sessions[id]["status"] = "sent";
            sessions[id]["lastResult"] = result;
            return json_response(result);
        }
        if (req.method == "POST" && req.path == "/api/logout") {
            std::string id = payload.value("sessionId", "");
            tokens.erase(id);
            return json_response({{"status", "ok"}, {"sessionId", id}});
        }
    } catch (const std::exception& error) {
        return json_response({{"error", error.what()}}, 400);
    }
    return http_response(404, "text/plain", "not found");
}

static std::string recv_all(int client) {
    std::string raw;
    char buffer[4096];
    ssize_t n = recv(client, buffer, sizeof(buffer), 0);
    if (n > 0) {
        raw.append(buffer, static_cast<size_t>(n));
    }
    size_t headers = raw.find("\r\n\r\n");
    size_t content_length = 0;
    if (headers != std::string::npos) {
        std::string head = raw.substr(0, headers);
        std::smatch match;
        if (std::regex_search(head, match, std::regex("Content-Length: ([0-9]+)", std::regex::icase))) {
            content_length = static_cast<size_t>(std::stoul(match[1].str()));
        }
        while (raw.size() < headers + 4 + content_length) {
            n = recv(client, buffer, sizeof(buffer), 0);
            if (n <= 0) {
                break;
            }
            raw.append(buffer, static_cast<size_t>(n));
        }
    }
    return raw;
}

void serve() {
    int server = socket(AF_INET, SOCK_STREAM, 0);
    if (server < 0) {
        throw std::runtime_error("socket failed");
    }
    int yes = 1;
    setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(8000);
    addr.sin_addr.s_addr = inet_addr("127.0.0.1");
    if (bind(server, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        throw std::runtime_error("bind failed on 127.0.0.1:8000");
    }
    if (listen(server, 16) < 0) {
        throw std::runtime_error("listen failed");
    }

    std::cout << "Serving http://127.0.0.1:8000\n";
    while (true) {
        int client = accept(server, nullptr, nullptr);
        if (client < 0) {
            continue;
        }
        std::string response = handle(parse_request(recv_all(client)));
        send(client, response.c_str(), response.size(), 0);
        close(client);
    }
}
