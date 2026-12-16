#include <drogon/drogon.h>
#include "NoteStore.h"
#include "WebUi.h"
#include <iostream>
#include <memory>
#include "AuthConfig.h"
#include "DbConfig.h"
#ifdef WITH_POSTGRES
#include "PostgresStore.h"
#endif

using namespace drogon;

static NoteStore store;


static const authconfig::Config authConfig = authconfig::fromEnv();
#ifdef WITH_POSTGRES
static std::unique_ptr<NotePostgresStore> pg;
#endif

static bool authorized(const HttpRequestPtr& req) {
    return authconfig::authorized(authConfig, req->getHeader("x-api-key"),
                                  req->getHeader("authorization"));
}
static void persistUpsert(const Note& item) {
#ifdef WITH_POSTGRES
    if (pg && !pg->upsert(item))
        std::cerr << "postgres upsert failed: " << pg->lastError() << "\n";
#else
    (void)item;
#endif
}
static void persistErase(long long id) {
#ifdef WITH_POSTGRES
    if (pg && !pg->erase(id))
        std::cerr << "postgres delete failed: " << pg->lastError() << "\n";
#else
    (void)id;
#endif
}
// Reads DATABASE_URL/PG* + APP_API_KEY state, hydrates the in-memory store
// from Postgres when enabled and reachable, and logs the active mode.
static void initStorage() {
    if (authConfig.enabled())
        std::cerr << "auth: APP_API_KEY set; mutating endpoints require X-Api-Key\n";
    const dbconfig::Config cfg = dbconfig::fromEnv();
    if (!cfg.enabled) {
        std::cerr << "storage: in-memory (default; build with -DWITH_POSTGRES=ON and "
                     "set DATABASE_URL or PG* for Postgres)\n";
        return;
    }
#ifdef WITH_POSTGRES
    pg = std::make_unique<NotePostgresStore>(cfg.connectionString);
    if (!pg->ok() || !pg->ensureSchema()) {
        std::cerr << "storage: Postgres unavailable (" << pg->lastError()
                  << "); continuing in-memory\n";
        pg.reset();
        return;
    }
    std::size_t loaded = 0;
    for (const auto& item : pg->loadAll())
        if (store.load(item)) ++loaded;
    std::cerr << "storage: Postgres via " << cfg.source << " (" << loaded
              << " notes loaded)\n";
#else
    std::cerr << "storage: " << cfg.source
              << " set but built without -DWITH_POSTGRES=ON; using in-memory\n";
#endif
}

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

static HttpResponsePtr htmlResp() {
    auto resp = HttpResponse::newHttpResponse();
    resp->setContentTypeCode(CT_TEXT_HTML);
    resp->setBody(webui::indexHtml());
    return resp;
}
int main(int argc, char* argv[]) {
    int port = argc > 1 ? std::stoi(argv[1]) : 8084;
    initStorage();

    app().registerHandler("/",
        [](const HttpRequestPtr&, std::function<void(const HttpResponsePtr&)>&& cb) {
            cb(htmlResp());
        }, {Get});

    app().registerHandler("/healthz",
        [](const HttpRequestPtr&, std::function<void(const HttpResponsePtr&)>&& cb) {
            Json::Value j; j["status"] = "ok"; cb(jsonResp(j));
        }, {Get});

    app().registerHandler("/notes",
        [](const HttpRequestPtr& req, std::function<void(const HttpResponsePtr&)>&& cb) {
            if (req->method() == Post) {
                if (!authorized(req)) return cb(errorResp("unauthorized: valid X-Api-Key required", k401Unauthorized));
                std::string title, body; std::vector<std::string> tags;
                if (!parseNote(req, title, body, tags))
                    return cb(errorResp("title required (<=200 chars), body <=10000 chars", k400BadRequest));
                auto note = store.create(title, body, tags);
                persistUpsert(*note);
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
                if (!authorized(req)) return cb(errorResp("unauthorized: valid X-Api-Key required", k401Unauthorized));
                if (!store.get(id)) return cb(errorResp("note not found", k404NotFound));
                std::string title, body; std::vector<std::string> tags;
                if (!parseNote(req, title, body, tags))
                    return cb(errorResp("title required (<=200 chars), body <=10000 chars", k400BadRequest));
                auto updated = store.update(id, title, body, tags);
                if (updated) persistUpsert(*updated);
                return cb(jsonResp(toJson(*updated)));
            }
            if (!authorized(req)) return cb(errorResp("unauthorized: valid X-Api-Key required", k401Unauthorized));
            const bool erased = store.erase(id);
            if (erased) persistErase(id);
            return cb(erased ? jsonResp(Json::Value("deleted"))
                             : errorResp("note not found", k404NotFound));
        }, {Get, Put, Delete});

    app().addListener("127.0.0.1", port).setThreadNum(2).run();
    return 0;
}
