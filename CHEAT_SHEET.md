# FeedRank Cheat Sheet

Quick reference for building, running, and interviewing about FeedRank.

---

## Build & Run Commands

### Quick Start (all-in-one)
```bash
cd ~/feedrank
bash quick_start.sh
./build/feedrank
```

### Manual Build
```bash
cd ~/feedrank
mkdir -p build
cd build
cmake ..
make
./feedrank
```

### Docker
```bash
docker build -t feedrank:latest .
docker run -p 8080:8080 -v $(pwd)/data:/data feedrank:latest
```

### Test
```bash
bash test_api.sh                          # Full test suite
curl http://localhost:8080/health         # Quick health check
```

---

## API Endpoints Cheat Sheet

### Users
```bash
# Create user
curl -X POST http://localhost:8080/users \
  -H "Content-Type: application/json" \
  -d '{"username":"alice"}'

# Get user
curl http://localhost:8080/users/1
```

### Posts
```bash
# Create post
curl -X POST http://localhost:8080/posts \
  -H "Content-Type: application/json" \
  -d '{"user_id":1,"content":"Hello world"}'

# Get post
curl http://localhost:8080/posts/1

# Delete post
curl -X DELETE http://localhost:8080/posts/1 \
  -H "Content-Type: application/json" \
  -d '{"user_id":1}'

# Get user's posts
curl http://localhost:8080/users/1/posts
```

### Feed (Main Algorithm)
```bash
# Get ranked feed
curl http://localhost:8080/feed?limit=10
```

### Likes
```bash
# Like a post
curl -X POST http://localhost:8080/posts/1/like \
  -H "Content-Type: application/json" \
  -d '{"user_id":2}'

# Unlike a post
curl -X POST http://localhost:8080/posts/1/unlike \
  -H "Content-Type: application/json" \
  -d '{"user_id":2}'
```

### Comments
```bash
# Add comment
curl -X POST http://localhost:8080/posts/1/comments \
  -H "Content-Type: application/json" \
  -d '{"user_id":2,"text":"Great post!"}'

# Get comments
curl http://localhost:8080/posts/1/comments
```

---

## Interview Script (Practice This!)

### "Walk me through FeedRank"
*[30 seconds, calm tone]*

"FeedRank is a C++ social feed system. The core problem is ranking posts efficiently. Instead of sorting all posts (O(n log n)), I use a Max Heap to extract the top K posts in O(n log k) time.

The ranking function considers both recency and engagement:
- score = (likes × 2 + comments × 3) / (1 + √age_in_hours)
- Comments weighted higher because they signal deeper engagement

The database uses SQLite with denormalized like/comment counts on the post table. This trades write complexity for read speed — the feed API doesn't need JOINs.

Deployed with Docker using a multi-stage build. The runtime image is ~45MB with only the libraries it needs."

---

### "Why Max Heap instead of sorting?"

**Quick math:**
- 1M posts, want top 10
- Sorting: 1,000,000 × log(1,000,000) ≈ 20M operations
- Max Heap: 1,000,000 × log(10) ≈ 3.3M operations
- **6× faster**

"Also, in streaming scenarios (posts arriving continuously), Max Heap updates in O(log k) per insertion, whereas sorting requires re-sorting everything."

---

### "How do you prevent SQL injection?"

"Prepared statements. Every user input is bound via sqlite3_bind_text or sqlite3_bind_int, never string concatenation.

Example (safe):
```cpp
sqlite3_bind_text(stmt, 1, username.c_str(), -1, SQLITE_STATIC);
```

Not like this (unsafe):
```cpp
query = "SELECT * FROM users WHERE username = '" + username + "'";
```

The parameterized approach separates code from data, so even if username is `' OR '1'='1`, it's treated as a literal string."

---

### "How would you scale this to 100M users?"

"Four layers:

1. **Caching**: Redis stores top 100 posts for each user. Feed hit rate ~90%, cache miss falls back to database.

2. **Sharding**: Partition posts by user_id % N. Each shard is an independent FeedRank instance. Router (load balancer) directs requests.

3. **Read Replicas**: Write to primary, read from replicas. Async replication with ~100ms lag.

4. **Message Queue**: Post creation goes to Kafka → fan-out service → updates caches in parallel.

For real-time: WebSocket connections for live feed updates, not polling."

---

### "Why C++ and not Python or Go?"

"Three reasons:

1. **Type Safety**: Compiler catches bugs at build time. In Python, a typo lives until runtime. At scale, that's cost-prohibitive.

2. **Performance**: C++ runs at near-machine speed. Python is 10-100× slower. For a high-QPS feed system, that matters.

3. **Systems Thinking**: Building in C++ forces you to understand memory layout, concurrency primitives, and resource management. It's harder, but you learn more."

---

### "What's the Max Heap score function? Why those weights?"

"score = (likes × 2 + comments × 3) / (1 + √age_in_hours)

**Weights:**
- Likes: 1 (quick engagement)
- Comments: 3 (deeper engagement, indicates relevance)
- √age: Soft time decay (posts from 1 hour ago still rank high, but 1-month-old posts decay fast)

**Why √ not exponential?**
- Exponential (e^-age) kills old posts too aggressively
- Linear decay spreads ranking too evenly
- √ is a middle ground: new posts win, but good old posts don't disappear

**Tuning:** This is a hyperparameter. In production, you'd A/B test different weightings against user engagement metrics."

---

### "What's the database schema, and why?"

Three tables:

```sql
Users: id, username, created_at
Posts: id, user_id, content, created_at, likes_count, comments_count
Likes: id, post_id, user_id, created_at (UNIQUE on post_id + user_id)
Comments: id, post_id, user_id, text, created_at
```

**Why denormalize likes_count and comments_count on Posts?**
- Read-heavy workload: Feed query doesn't need COUNT(*) JOIN, just reads a field
- Trade-off: Write complexity (increment on like, decrement on unlike)
- At scale, reads >> writes, so worth it

**Why UNIQUE constraint on Likes?**
- Prevents user from liking same post twice
- Database enforces this, not application logic"

---

### "How would you test this system?"

"Unit tests:
- Max Heap sorting: create N posts with different scores, verify order
- Score function: edge cases (age=0, likes=0, negative age)
- SQL edge cases: duplicate likes, delete nonexistent post

Integration tests:
- Create user → post → like → check feed ranking
- Comment doesn't appear in feed, but increments comments_count ✓
- Delete post removes from feed ✓

Load tests:
- 1000 users, 10k posts, concurrent likes
- Measure latency of getFeed() at different dataset sizes
- Measure cache hit rate (if caching added)"

---

## Debug Commands

### Check if server is running
```bash
curl http://localhost:8080/health
# Returns: {"status":"ok"}
```

### View database (SQLite)
```bash
sqlite3 feedrank.db
> .schema
> SELECT * FROM posts ORDER BY id DESC;
> .quit
```

### Check if port is in use
```bash
lsof -i :8080
ps aux | grep feedrank
```

### Kill server
```bash
pkill -f "./build/feedrank"
# or: Ctrl+C in the terminal where it's running
```

### Rebuild from scratch
```bash
cd ~/feedrank
rm -rf build
mkdir build
cd build
cmake ..
make
```

---

## File Quick Reference

| File | Size | Purpose | Read Time |
|------|------|---------|-----------|
| START_HERE.md | 8KB | First-timer guide | 5 min |
| README.md | 4KB | Full documentation | 10 min |
| PROJECT_SUMMARY.md | 11KB | Deep dive + interview prep | 15 min |
| VS_CODE_SETUP.md | 6KB | Debug setup | 10 min |
| include/models.h | 1KB | Data structures + score function | 5 min |
| include/database.h | 2KB | Database interface | 3 min |
| src/database.cpp | 20KB | SQLite operations | 20 min |
| src/feed.cpp | 1KB | Max Heap logic | 2 min |
| src/api.cpp | 18KB | REST endpoints | 15 min |
| src/main.cpp | 0.5KB | Startup | 1 min |

---

## Resume One-Liner

Pick one:

**Short:**
"Built FeedRank, a C++ social feed system using Max Heap ranking, SQLite, and Docker."

**Medium:**
"Designed and deployed FeedRank, a C++ social feed system with Max Heap-based ranking (O(n log k)), SQLite persistence with prepared statements for SQL injection prevention, and Docker containerization."

**Long:**
"Built FeedRank, a production-grade social feed system in C++. Implemented Max Heap ranking for O(n log k) feed retrieval, normalized database schema with prepared statements, and deployed via Docker with multi-stage builds. Demonstrates systems design fundamentals including data structure optimization, query performance, and containerization."

---

## Common Mistakes to Avoid in Interview

❌ "The Max Heap is in the database"
✅ "The Max Heap is in memory (std::priority_queue)"

❌ "We sort all posts by likes"
✅ "We use a Max Heap to extract top K posts in O(n log k) time"

❌ "Comments are cached in Redis"
✅ "The feed result is cached; comments are fetched separately on demand"

❌ "I use user_id as the database password"
✅ "Each component uses proper secrets management (not shown in MVP)"

---

## Time Estimates for Interviewers

| Question | Answer Time | Prep Time |
|----------|------------|-----------|
| "Tell me about FeedRank" | 1-2 min | Daily |
| "How does the ranking work?" | 30 sec | Memorize |
| "Why Max Heap?" | 1 min | Understand math |
| "How would you scale?" | 2-3 min | Think ahead |
| "What's the schema?" | 1 min | Know it cold |
| "Code walkthrough" | 10-15 min | Rehearse live |

---

## Red Flags (Avoid These)

- "I copied this from GitHub" — Always build it yourself
- "The database is NoSQL" — SQLite is SQL, relational
- "We don't need indexes" — Indexing is essential for performance
- "The Max Heap is sorted" — No, a heap is partially sorted
- "There are no tradeoffs" — There always are (denormalization, cache invalidation)

---

## Green Flags (Emphasize These)

- ✅ "I measured performance before and after"
- ✅ "There's a tradeoff here between X and Y, I chose Y because..."
- ✅ "The system handles concurrent requests with locks"
- ✅ "I wrote tests to verify correctness"
- ✅ "The Dockerfile is production-grade with multi-stage build"
- ✅ "I documented the schema and API"

---

## Final Checklist

Before the interview:

- [ ] Run `./build/feedrank` — verify server starts in <2 seconds
- [ ] Test one API endpoint — prove it works live
- [ ] Read your own README — you wrote it, own it
- [ ] Practice the 30-second explanation — record yourself
- [ ] Understand the Max Heap score function — explain without notes
- [ ] Know the tradeoffs (denormalization, caching, sharding)
- [ ] Have GitHub link ready — public repo, clean commits

---

## GitHub Checklist

Before sharing with recruiters:

- [ ] README.md is complete
- [ ] Code is well-commented
- [ ] No hardcoded secrets or passwords
- [ ] .gitignore prevents build artifacts
- [ ] Commit messages are clear ("Add Max Heap ranking" not "fix")
- [ ] No large binary files
- [ ] Dockerfile builds successfully
- [ ] Public repo (not private)

---

**You're ready. Go get that interview. 🚀**
