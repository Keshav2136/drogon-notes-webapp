#include <drogon/drogon.h>
#include "NoteStore.h"

using namespace drogon;

static NoteStore store;

static Json::Value toJson(const Note& n) {
    Json::Value j;
    j["id"] = static_cast<Json::Int64>(n.id);
    j["title"] = n.title;
    j["body"] = n.body;
    j["tags"] = Json::Value(Json::arrayValue);
    for (const auto& t : n.tags) j["tags"].append(t);
    return j;
}
static HttpResponsePtr jsonResp(const Json::Value& j, HttpStatusCode code = k200OK) {
    auto resp = HttpResponse::newHttpJsonResponse(j);
    resp->setStatusCode(code);
    return resp;
}
static HttpResponsePtr errorResp(const std::string& msg, HttpStatusCode code) {
    Json::Value j;
    j["error"] = msg;
    return jsonResp(j, code);
}
static bool parseNote(const HttpRequestPtr& req, std::string& title, std::string& body,
                      std::vector<std::string>& tags) {
    auto json = req->getJsonObject();
    if (!json || !(*json)["title"].isString()) return false;
    title = (*json)["title"].asString();
    body = (*json)["body"].isString() ? (*json)["body"].asString() : "";
    if ((*json)["tags"].isArray())
        for (const auto& t : (*json)["tags"])
            if (t.isString()) tags.push_back(t.asString());
    return NoteStore::valid(title, body);
}

int main(int argc, char* argv[]) {
    int port = argc > 1 ? std::stoi(argv[1]) : 8084;

    app().registerHandler("/healthz",
        [](const HttpRequestPtr&, std::function<void(const HttpResponsePtr&)>&& cb) {
            Json::Value j; j["status"] = "ok"; cb(jsonResp(j));
        }, {Get});

    app().registerHandler("/notes",
        [](const HttpRequestPtr& req, std::function<void(const HttpResponsePtr&)>&& cb) {
            if (req->method() == Post) {
                std::string title, body; std::vector<std::string> tags;
                if (!parseNote(req, title, body, tags))
                    return cb(errorResp("title required (<=200 chars), body <=10000 chars", k400BadRequest));
                auto note = store.create(title, body, tags);
                return cb(jsonResp(toJson(*note), k201Created));
            }
            Json::Value arr(Json::arrayValue);
            for (const auto& n : store.list(req->getParameter("search"), req->getParameter("tag")))
                arr.append(toJson(n));
            cb(jsonResp(arr));
        }, {Get, Post});

    app().registerHandler("/notes/{id}",
        [](const HttpRequestPtr& req, std::function<void(const HttpResponsePtr&)>&& cb, long long id) {
            if (req->method() == Get) {
                auto note = store.get(id);
                return cb(note ? jsonResp(toJson(*note)) : errorResp("note not found", k404NotFound));
            }
            if (req->method() == Put) {
                if (!store.get(id)) return cb(errorResp("note not found", k404NotFound));
                std::string title, body; std::vector<std::string> tags;
                if (!parseNote(req, title, body, tags))
                    return cb(errorResp("title required (<=200 chars), body <=10000 chars", k400BadRequest));
                return cb(jsonResp(toJson(*store.update(id, title, body, tags))));
            }
            return cb(store.erase(id) ? jsonResp(Json::Value("deleted"))
                                       : errorResp("note not found", k404NotFound));
        }, {Get, Put, Delete});

    app().addListener("127.0.0.1", port).setThreadNum(2).run();
    return 0;
}
