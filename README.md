# Notes API (C++ / Drogon)

Drogon 1.9 / C++17 notes REST API. Store logic is a pure header
(`src/NoteStore.h`, thread-safe, no Drogon dependency) with its own test.

## Build and run
```sh
cmake -B build -DCMAKE_PREFIX_PATH=/path/to/drogon-install
cmake --build build
./build/store_test        # unit test
./build/notes_api 8084    # http://127.0.0.1:8084
```

## Endpoints
- `GET /healthz`
- `POST /notes` `{"title":"Shopping","body":"milk","tags":["home"]}` -> 201
- `GET /notes?search=milk&tag=home` (search is case-insensitive, title+body)
- `GET|PUT|DELETE /notes/{id}`

## Honest limits
Starter-grade: in-memory (notes lost on restart), no auth, binds
127.0.0.1 only. Not production.
