# FeedRank

A social feed whose ranking engine is written in C++17. Posts are scored by engagement with a time decay, and the top *k* are chosen with a bounded min-heap in **O(n log k)**. The backend is a small Crow REST API on SQLite. A React + TypeScript frontend shows ranks moving live as people like and comment.

![FeedRank feed, light theme](docs/media/feed-light.png)

| Rank change after a like | Score breakdown drawer | Dark theme, filtered by user |
| --- | --- | --- |
| ![Rank change](docs/media/rank-change.png) | ![Post drawer](docs/media/post-drawer.png) | ![Dark theme](docs/media/user-filter-dark.png) |

🎬 **Demo video (30 s):** [docs/media/demo.webm](docs/media/demo.webm). It was recorded before the seed users were renamed, so the names in it differ from the screenshots.

---

## Quick start (Docker)

```bash
cp .env.example .env              # optional: change ports, enable dev seed
docker compose up --build
```

| Service | URL | What it is |
| --- | --- | --- |
| `web` | http://localhost:8090 | nginx serving the built frontend, proxying `/api/*` to the backend |
| `feedrank` | http://localhost:8080 | C++ API (host port set by `FEEDRANK_HOST_PORT`) |

To fill the feed with demo data, set `FEEDRANK_DEV=1` in `.env`. Then click **Seed demo** in the header twice (the second click confirms), or run:

```bash
curl -X POST http://localhost:8080/dev/seed
```

Both images build in multiple stages and run their tests during the build. A failing unit test fails `docker compose build`. The runtime containers run as non-root users and have health checks. The web service starts only once the backend reports healthy.

## Architecture

```mermaid
flowchart LR
    subgraph Browser
        UI["React 19 + TS SPA<br/>FLIP rank animations"]
    end
    subgraph web["web container (nginx)"]
        Static["static assets<br/>SPA fallback"]
        Proxy["/api/* → strip prefix"]
    end
    subgraph api["feedrank container (C++17)"]
        Crow["Crow HTTP<br/>RequestLogger + CORS"]
        Val["validation"]
        Feed["FeedManager<br/>bounded min-heap top-k"]
        DB["Database<br/>mutex + transactions"]
    end
    SQLite[("SQLite (WAL)<br/>named volume")]

    UI -->|GET /| Static
    UI -->|fetch /api/...| Proxy
    Proxy --> Crow
    Crow --> Val
    Crow --> Feed
    Crow --> DB
    Feed --> DB
    DB --> SQLite
```

During local development, the Vite dev server takes nginx's place: it proxies `/api/*` to `FEEDRANK_API_URL` and strips the prefix the same way.

### What happens when someone likes a post

```mermaid
sequenceDiagram
    actor U as User
    participant UI as React app
    participant API as Crow API
    participant DB as SQLite
    participant FM as FeedManager

    U->>UI: click ♥ on post #5
    UI->>API: POST /posts/5/like {user_id}
    API->>DB: BEGIN IMMEDIATE, insert like, recompute likes_count, COMMIT
    DB-->>API: likes_count = 7
    API-->>UI: 200 {liked: true, likes_count: 7}
    UI->>API: GET /feed?limit=100&viewer_id=…
    API->>API: now = unixNow() (once per request)
    API->>FM: getFeed(limit, now)
    FM->>DB: getAllPosts()
    FM->>FM: push each score into a min-heap capped at k
    FM-->>API: top-k, best first
    API-->>UI: [{rank, score, liked_by_me, …}]
    UI->>UI: diff old vs new ranks → ▲/▼ chips + FLIP animation
```

## Ranking

```
score = (2 · likes + 3 · comments) / (1 + √(age_hours))
```

- **Engagement:** a comment counts for more than a like, because it takes more effort.
- **Decay:** dividing by `1 + √hours` makes a post fade over time, quickly at first and then more slowly. A fresh post with little engagement can still beat an old one with a lot. Age is clamped at 0, so a clock skew or a future `created_at` can never produce a negative or `NaN` divisor.
- **One clock per request:** `/feed` reads `unixNow()` once and passes it through the whole heap build and the response. Every score in a single response is therefore measured against the same instant.
- **Top-k selection:** [`rankTopK`](src/feed.cpp) keeps a min-heap of at most `k` posts. Each post is compared with the weakest kept post and replaces it if it ranks higher. That is **O(n log k)** time and **O(k)** extra space, against O(n log n) for sorting everything. The heap is drained at the end to give best-first order.
- **Deterministic ties:** higher score wins, then the newer post, then the higher id. A randomized test checks 300 trials against `std::sort` using the same comparator.

The frontend's score bar shows the formula on hover, and the post drawer breaks a post's score into engagement and decay:

![Score tooltip](docs/media/score-tooltip.png)

## API

All bodies are JSON. Every error uses the same shape:

```json
{ "error": { "code": "validation_error", "message": "content must be at most 500 characters" } }
```

The codes are `bad_request` and `validation_error` (400), `not_found` (404), `forbidden` (403), `conflict` (409) and `internal` (500). Any route that doesn't exist returns a JSON 404.

| Method | Path | Body / query | Notes |
| --- | --- | --- | --- |
| GET | `/health` | | `{status, db, dev_mode}`. Returns 503 if the DB ping fails |
| GET | `/users` | | All users |
| POST | `/users` | `{username}` | 3–32 chars, `[A-Za-z0-9_]`. Returns 409 if the name is taken |
| GET | `/users/:id` | | |
| GET | `/users/:id/posts` | `?viewer_id=` | Newest first, with `score` |
| GET | `/feed` | `?limit=1..100&viewer_id=` | Ranked posts with `rank`, `score` and `liked_by_me` |
| POST | `/posts` | `{user_id, content}` | Up to 500 Unicode code points |
| GET | `/posts/:id` | `?viewer_id=` | Post plus its comments |
| DELETE | `/posts/:id` | `{user_id}` | Only the author (403 otherwise). Likes and comments are deleted with the post |
| POST | `/posts/:id/like` | `{user_id}` | Returns 409 if already liked |
| POST | `/posts/:id/unlike` | `{user_id}` | Returns 409 if not liked |
| GET | `/posts/:id/comments` | | Oldest first |
| POST | `/posts/:id/comments` | `{user_id, text}` | Up to 300 code points |
| POST | `/dev/seed` | | **Only when `FEEDRANK_DEV=1`.** Wipes the data and loads 6 users and 8 posts with staggered ages |

## Configuration

Backend settings are read from the environment. An invalid value stops the server with exit code 2 instead of running with a guess.

| Variable | Default | Purpose |
| --- | --- | --- |
| `PORT` | `8080` | Port the API listens on |
| `DB_PATH` | `feedrank.db` (`/data/feedrank.db` in Docker) | SQLite file |
| `CORS_ORIGIN` | `http://localhost:5173` | Allowed browser origin |
| `FEEDRANK_DEV` | `0` | `1` turns on `POST /dev/seed` |

Docker Compose (`.env`):

| Variable | Default | Purpose |
| --- | --- | --- |
| `FEEDRANK_HOST_PORT` | `8080` | Host port for the API |
| `FEEDRANK_WEB_PORT` | `8090` | Host port for the web UI |

Frontend (`frontend/.env.local`):

| Variable | Default | Purpose |
| --- | --- | --- |
| `FEEDRANK_API_URL` | `http://localhost:8080` | Where `npm run dev` proxies `/api/*` |
| `VITE_API_BASE` | `/api` | Base path the client calls; set at build time |

## Local development

**Backend.** Needs CMake ≥ 3.16, a C++17 compiler, `libsqlite3-dev` and `libboost-dev`. CMake fetches nlohmann/json and doctest and checks their SHA-256 hashes. Crow is vendored in `include/`.

```bash
./quick_start.sh                  # configure, build, run unit tests
FEEDRANK_DEV=1 ./build/feedrank   # serve on :8080
```

**Frontend.** Needs Node 22 or later (the Docker build uses Node 24).

```bash
cd frontend
npm ci
npm run dev                       # http://localhost:5173, proxies /api → FEEDRANK_API_URL
```

## Testing

| Layer | Command | Coverage |
| --- | --- | --- |
| C++ unit tests (doctest) | `ctest --test-dir build --output-on-failure` | 35 cases and 1,700+ assertions: config parsing, scoring against a fixed clock, top-k ordering, tie-breaks and limits, randomized checks against `std::sort`, DB constraints and cascades, 8-thread concurrent likes, validation, seed |
| Sanitizers | build with `-fsanitize=address,undefined` or `-fsanitize=thread` | ASan, UBSan and TSan clean on the full suite |
| Frontend (Vitest) | `cd frontend && npm test` | API client, formatting, rank diffs, FLIP shift math |
| Type check | `cd frontend && npm run typecheck` | Strict TS with `noUncheckedIndexedAccess` |
| End-to-end smoke | `scripts/smoke.sh` | 44 curl checks against a running server. Point `BASE_URL` at it, for example `BASE_URL=http://localhost:8090/api` to go through nginx |

## Design notes

- **Data integrity:** each write runs in a `BEGIN IMMEDIATE` transaction. `likes_count` and `comments_count` are recomputed from the rows instead of being incremented, so they cannot drift. Foreign keys are enforced and deletes cascade.
- **Concurrency:** Crow serves requests on several threads. One SQLite connection is shared behind a mutex. WAL mode keeps reads cheap, and TSan confirms there are no data races.
- **Typed results:** database methods return `DbResult<T>` with `Ok / NotFound / Conflict / Forbidden` instead of using `bool` or `-1`. The API turns these into HTTP status codes in one place.
- **Frontend:** a borderless editorial layout, about 720 px wide with hairline rules. Monospace is used only for numbers. There are two themes (Warm Editorial and Forest Terminal). When ranks change, rows slide to their new places with FLIP animations that use the Web Animations API. The drawer traps keyboard focus and restores it on close. If several fetches overlap, only the newest result is applied.

![Mobile layout](docs/media/mobile.png)

## Known limitations

This is a portfolio and demo project, not a production social network:

- **No authentication.** The acting user is a `user_id` in the request body, so any client can act as any user.
- **The feed loads every post** on each request before choosing the top *k*. The heap keeps the selection step cheap, but at scale you'd want to pre-filter candidates (a recent time window, or a cached score index).
- **One SQLite connection behind a mutex** caps write throughput. That's fine for a single node, but it isn't built to scale horizontally.
- **A wrong method on a known route** (for example `PUT /posts/1`) returns the catch-all 404, not 405.
- **`/dev/seed` deletes all data.** It's off by default and must be enabled explicitly.

## Project layout

```
include/            headers (models, database, feed, api, config, validation, seed) + vendored crow_all.h
src/                implementation; main.cpp wires Config → Database → FeedManager → API
tests/              doctest suite (test_main.cpp)
scripts/smoke.sh    end-to-end curl checks
frontend/           Vite + React + TS app, Dockerfile, nginx template
docs/media/         screenshots and demo recording
Dockerfile          backend: build + test stage → slim non-root runtime
docker-compose.yml  feedrank (API) + web (nginx)
```
