#pragma once
// Optional Postgres persistence via libpq. This header is included only
// when the app is built with -DWITH_POSTGRES=ON (see CMakeLists.txt); the
// default build never sees it and needs no libpq headers.
//
// Model: write-through dual-write. The in-memory store remains the runtime
// source of truth; loadAll() hydrates it at startup and upsert()/erase()
// mirror each successful mutation. All queries are parameterized
// (PQexecParams, no named prepared statements, so transaction-mode
// poolers such as Supabase's are usable). One connection, mutex-guarded;
// no pooling/reconnect. Failures return false and set lastError(); the
// caller logs and keeps serving from memory.
#include <libpq-fe.h>
#include <mutex>
#include <string>
#include <vector>
#include "NoteStore.h"

class NotePostgresStore {
  public:
    explicit NotePostgresStore(const std::string& connectionString)
        : conn_(PQconnectdb(connectionString.c_str())) {}
    ~NotePostgresStore() { if (conn_) PQfinish(conn_); }
    NotePostgresStore(const NotePostgresStore&) = delete;
    NotePostgresStore& operator=(const NotePostgresStore&) = delete;

    bool ok() const { return conn_ && PQstatus(conn_) == CONNECTION_OK; }
    std::string lastError() const {
        std::lock_guard<std::mutex> lock(mu_);
        return lastError_;
    }
    bool ensureSchema() {
        std::lock_guard<std::mutex> lock(mu_);
        return execLocked(kSchema, {});
    }

    std::vector<Note> loadAll() {
        std::lock_guard<std::mutex> lock(mu_);
        std::vector<Note> out;
        PGresult* res = queryLocked(
            "SELECT n.id, n.title, n.body, t.tag FROM notes n "
            "LEFT JOIN note_tags t ON t.note_id = n.id "
            "ORDER BY n.id, t.position", {});
        if (!res) return out;
        for (int i = 0; i < PQntuples(res); ++i) {
            const long long id = std::stoll(cell(res, i, 0));
            if (out.empty() || out.back().id != id)
                out.push_back(Note{id, cell(res, i, 1), cell(res, i, 2), {}});
            if (!PQgetisnull(res, i, 3)) out.back().tags.push_back(cell(res, i, 3));
        }
        PQclear(res);
        return out;
    }
    bool upsert(const Note& note) {
        std::lock_guard<std::mutex> lock(mu_);
        const std::string id = std::to_string(note.id);
        bool okTx = execLocked("BEGIN", {}) &&
            execLocked("INSERT INTO notes (id, title, body) VALUES ($1, $2, $3) "
                       "ON CONFLICT (id) DO UPDATE SET title = EXCLUDED.title, "
                       "body = EXCLUDED.body",
                       {id, note.title, note.body}) &&
            execLocked("DELETE FROM note_tags WHERE note_id = $1", {id});
        for (std::size_t i = 0; okTx && i < note.tags.size(); ++i)
            okTx = execLocked("INSERT INTO note_tags (note_id, position, tag) "
                              "VALUES ($1, $2, $3)",
                              {id, std::to_string(i), note.tags[i]});
        if (okTx && execLocked("COMMIT", {})) return true;
        execLocked("ROLLBACK", {});
        return false;
    }
    bool erase(long long id) {  // note_tags rows go via ON DELETE CASCADE
        std::lock_guard<std::mutex> lock(mu_);
        return execLocked("DELETE FROM notes WHERE id = $1", {std::to_string(id)});
    }

  private:
    // Caller must hold mu_. Returns false and records lastError_ on failure.
    bool execLocked(const char* sql, const std::vector<std::string>& params) {
        if (!ok()) { lastError_ = conn_ ? PQerrorMessage(conn_) : "no connection"; return false; }
        std::vector<const char*> values;
        values.reserve(params.size());
        for (const auto& p : params) values.push_back(p.c_str());
        PGresult* res = PQexecParams(conn_, sql, static_cast<int>(values.size()),
                                     nullptr, values.data(), nullptr, nullptr, 0);
        const ExecStatusType status = res ? PQresultStatus(res) : PGRES_FATAL_ERROR;
        if (res) PQclear(res);
        if (status != PGRES_COMMAND_OK && status != PGRES_TUPLES_OK) {
            lastError_ = PQerrorMessage(conn_);
            return false;
        }
        return true;
    }
    // Caller must hold mu_. Returns nullptr on failure (lastError_ set).
    PGresult* queryLocked(const char* sql, const std::vector<std::string>& params) {
        if (!ok()) { lastError_ = conn_ ? PQerrorMessage(conn_) : "no connection"; return nullptr; }
        std::vector<const char*> values;
        values.reserve(params.size());
        for (const auto& p : params) values.push_back(p.c_str());
        PGresult* res = PQexecParams(conn_, sql, static_cast<int>(values.size()),
                                     nullptr, values.data(), nullptr, nullptr, 0);
        if (!res || PQresultStatus(res) != PGRES_TUPLES_OK) {
            lastError_ = PQerrorMessage(conn_);
            if (res) PQclear(res);
            return nullptr;
        }
        return res;
    }
    static std::string cell(PGresult* res, int row, int col) {
        return PQgetisnull(res, row, col) ? std::string() : PQgetvalue(res, row, col);
    }

    PGconn* conn_;
    mutable std::mutex mu_;
    std::string lastError_;
    static constexpr const char* kSchema = R"SQL(
CREATE TABLE IF NOT EXISTS notes (
    id    BIGINT PRIMARY KEY,
    title TEXT NOT NULL,
    body  TEXT NOT NULL DEFAULT ''
);
CREATE TABLE IF NOT EXISTS note_tags (
    note_id  BIGINT NOT NULL REFERENCES notes (id) ON DELETE CASCADE,
    position INTEGER NOT NULL,
    tag      TEXT NOT NULL,
    PRIMARY KEY (note_id, position)
);
)SQL";
};
