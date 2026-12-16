#pragma once
#include <algorithm>
#include <cctype>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

struct Note {
    long long id;
    std::string title;
    std::string body;
    std::vector<std::string> tags;
};

/** Thread-safe in-memory note store. Pure logic, no Drogon dependency. */
class NoteStore {
  public:
    std::optional<Note> create(std::string title, std::string body,
                               std::vector<std::string> tags) {
        if (!valid(title, body)) return std::nullopt;
        std::lock_guard<std::mutex> lock(mu_);
        Note note{nextId_++, std::move(title), std::move(body), std::move(tags)};
        notes_.push_back(note);
        return note;
    }
    std::vector<Note> list(const std::string& search, const std::string& tag) const {
        std::lock_guard<std::mutex> lock(mu_);
        std::vector<Note> out;
        for (const auto& n : notes_) {
            if (!tag.empty() &&
                std::find(n.tags.begin(), n.tags.end(), tag) == n.tags.end())
                continue;
            if (!search.empty() && !containsCi(n.title, search) &&
                !containsCi(n.body, search))
                continue;
            out.push_back(n);
        }
        return out;
    }
    std::optional<Note> get(long long id) const {
        std::lock_guard<std::mutex> lock(mu_);
        for (const auto& n : notes_)
            if (n.id == id) return n;
        return std::nullopt;
    }
    std::optional<Note> update(long long id, std::string title, std::string body,
                               std::vector<std::string> tags) {
        if (!valid(title, body)) return std::nullopt;
        std::lock_guard<std::mutex> lock(mu_);
        for (auto& n : notes_)
            if (n.id == id) {
                n.title = std::move(title);
                n.body = std::move(body);
                n.tags = std::move(tags);
                return n;
            }
        return std::nullopt;
    }
    bool erase(long long id) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = std::remove_if(notes_.begin(), notes_.end(),
                                 [id](const Note& n) { return n.id == id; });
        if (it == notes_.end()) return false;
        notes_.erase(it, notes_.end());
        return true;
    }
    // Hydrate one persisted note at startup (Postgres load); keeps its id.
    bool load(const Note& note) {
        if (note.id <= 0 || !valid(note.title, note.body)) return false;
        std::lock_guard<std::mutex> lock(mu_);
        for (const auto& n : notes_)
            if (n.id == note.id) return false;
        notes_.push_back(note);
        if (note.id >= nextId_) nextId_ = note.id + 1;
        return true;
    }
    static bool valid(const std::string& title, const std::string& body) {
        return !title.empty() && title.size() <= 200 && body.size() <= 10000;
    }

  private:
    static bool containsCi(const std::string& hay, const std::string& needle) {
        auto lower = [](std::string s) {
            std::transform(s.begin(), s.end(), s.begin(),
                           [](unsigned char ch) { return std::tolower(ch); });
            return s;
        };
        return lower(hay).find(lower(needle)) != std::string::npos;
    }
    mutable std::mutex mu_;
    std::vector<Note> notes_;
    long long nextId_ = 1;
};
