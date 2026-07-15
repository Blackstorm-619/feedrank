# FeedRank: Start Here 🚀

Welcome! This guide walks you through getting FeedRank running in **under 15 minutes**.

---

## What is FeedRank?

A **C++ social feed system** that ranks posts using a **Max Heap** algorithm. When you ask for the feed, it returns the top 10 posts by engagement in O(n log k) time.

**Resume line:** "Designed and deployed a C++ social feed system with Max Heap ranking, SQLite persistence, and Docker containerization."

---

## Prerequisites

You need:
- Linux or macOS (this guide assumes Ubuntu 20.04+)
- 5 minutes to install dependencies
- VS Code (optional but recommended)

---

## Step 1: Install Dependencies (3 minutes)

```bash
sudo apt-get update
sudo apt-get install -y cmake g++ sqlite3 libsqlite3-dev libboost-all-dev curl

# Download Crow framework (header-only)
sudo mkdir -p /usr/local/include
sudo wget -q https://github.com/CrowCpp/Crow/releases/download/v1.0%2B5/crow_all.h -O /usr/local/include/crow_all.h

# Download nlohmann/json (header-only)
sudo mkdir -p /usr/local/include/nlohmann
sudo wget -q https://github.com/nlohmann/json/releases/download/v3.11.2/json.hpp -O /usr/local/include/nlohmann/json.hpp

# Verify installations
g++ --version
cmake --version
sqlite3 --version
```

If any step fails, see **Troubleshooting** at the bottom.

---

## Step 2: Build the Project (3 minutes)

```bash
cd ~/feedrank
bash quick_start.sh
```

This script will:
1. ✓ Verify all dependencies are installed
2. ✓ Download Crow and nlohmann/json (if not already done)
3. ✓ Create a `build/` folder
4. ✓ Compile the C++ code with CMake
5. ✓ Output: `./build/feedrank` (the executable)

If the build succeeds, you'll see:
```
====================================
FeedRank Quick Start Setup
✓ CMake found
✓ G++ found
✓ SQLite3 found
📥 Downloading dependencies...
🔨 Building FeedRank...
✅ Setup Complete!
```

---

## Step 3: Run the Server (2 minutes)

```bash
cd ~/feedrank
./build/feedrank
```

You should see:
```
Initializing FeedRank...
✓ Database initialized
✓ Feed manager created
✓ API routes configured

🚀 Starting FeedRank Server...

[INFO ] Crow/1.0+5 server is running at http://0.0.0.0:8080 using 4 threads
```

The server is now **live on port 8080**.

---

## Step 4: Test the API (2 minutes)

Open a **new terminal** and run:

```bash
# Test 1: Health check
curl http://localhost:8080/health

# Test 2: Create a user
curl -X POST http://localhost:8080/users \
  -H "Content-Type: application/json" \
  -d '{"username": "alice"}'

# You'll get back:
# {"id":1,"username":"alice"}

# Test 3: Create a post
curl -X POST http://localhost:8080/posts \
  -H "Content-Type: application/json" \
  -d '{"user_id":1,"content":"Hello FeedRank!"}'

# You'll get back:
# {"id":1,"user_id":1,"username":"alice","content":"Hello FeedRank!","likes_count":0,"comments_count":0}

# Test 4: Get the feed
curl http://localhost:8080/feed?limit=10

# You'll get back an array of posts, ranked by the Max Heap algorithm
```

Congratulations! You've **built and run a system design project**.

---

## Step 5 (Optional): Automated Testing

Run the full test suite:

```bash
bash test_api.sh
```

This will:
- Create 2 users (alice, bob)
- Create 3 posts
- Like posts
- Comment on posts
- Fetch the ranked feed
- Delete a post
- Verify all operations return correct HTTP status codes

Expected output:
```
🧪 FeedRank API Test Suite
============================
Testing: Server health ... ✓ PASS (HTTP 200)
Testing: Create user alice ... ✓ PASS (HTTP 201)
...
Tests Passed: 15
Tests Failed: 0
✓ All tests passed!
```

---

## Step 6 (Optional): Open in VS Code

```bash
code ~/feedrank
```

VS Code will automatically detect the CMake project. Then:

1. Install extensions (Ctrl+Shift+X):
   - **C/C++** by Microsoft
   - **CMake Tools** by Microsoft
   - **CMake** by twxs

2. VS Code will prompt to configure the project — click "Yes"

3. Press `Ctrl+Shift+B` to build

See **VS_CODE_SETUP.md** for detailed debugging setup.

---

## Step 7 (Optional): Run with Docker

Build the container:

```bash
cd ~/feedrank
docker build -t feedrank:latest .
```

Run it:

```bash
docker run -p 8080:8080 -v $(pwd)/data:/data feedrank:latest
```

The server will start inside the container and listen on the same port.

---

## What Just Happened?

You now have:

1. **A working C++ application** with 600+ lines of production code
2. **A REST API** handling users, posts, likes, and comments
3. **A database** persisting data with SQLite
4. **A ranking algorithm** using Max Heap
5. **A Docker container** ready for deployment
6. **A test suite** verifying all functionality

---

## Next: Understand the Code

Read these files **in order**:

1. **include/models.h** (5 min) — Data structures and the Max Heap score function
2. **include/database.h** (5 min) — Database interface
3. **src/database.cpp** (10 min) — SQLite operations
4. **src/feed.cpp** (2 min) — Max Heap ranking
5. **src/api.cpp** (10 min) — REST endpoints
6. **src/main.cpp** (2 min) — Startup sequence

Each file has comments explaining *why*, not just *what*.

---

## Interview Prep

Practice explaining these under 2 minutes:

1. **"How does the feed ranking work?"**
   - Answer: "I use a Max Heap to extract the top K posts in O(n log k) time. The score is (likes×2 + comments×3) / (1 + √age_hours), which weights recent, engaging posts higher."

2. **"Why not just sort all posts?"**
   - Answer: "Sorting is O(n log n), but I only need the top 10. Max Heap is O(n log k) which scales better. On a 1M post feed, that's 20M operations vs. 200M."

3. **"How do you prevent SQL injection?"**
   - Answer: "Prepared statements with parameterized queries. Every user input goes through sqlite3_bind_* functions, never string concatenation."

4. **"How would you scale this?"**
   - Answer: "Add a Redis cache for the top posts, shard by user_id, add read replicas. For real-time, use message queue (Kafka) to fan-out post creation."

5. **"Why C++?"**
   - Answer: "Type safety, performance, and systems-level thinking. This shows I understand memory, concurrency, and production deployments."

---

## Stop Here If...

- You're happy with a working MVP
- You want to move to your DSA grind
- You need this for your resume now

**Move forward only if:**
- You have 2+ extra weeks
- You want to understand multithreading
- You want to optimize database queries

---

## Troubleshooting

### "cmake: command not found"
```bash
sudo apt-get install cmake
```

### "g++: command not found"
```bash
sudo apt-get install build-essential
```

### "crow_all.h: No such file or directory"
```bash
sudo wget https://github.com/CrowCpp/Crow/releases/download/v1.0%2B5/crow_all.h -O /usr/local/include/crow_all.h
```

### "json.hpp: No such file or directory"
```bash
sudo mkdir -p /usr/local/include/nlohmann
sudo wget https://github.com/nlohmann/json/releases/download/v3.11.2/json.hpp -O /usr/local/include/nlohmann/json.hpp
```

### "error: unknown type name 'sqlite3_stmt'"
Make sure libsqlite3-dev is installed:
```bash
sudo apt-get install libsqlite3-dev
```

### "Address already in use" (port 8080 taken)
```bash
lsof -i :8080
kill -9 <PID>
```

Or change the port in `src/main.cpp` line 25: `api.run(8081);`

### "Docker build fails"
```bash
docker build --no-cache -t feedrank:latest .
```

---

## What's the Time Commitment?

| Step | Time |
|------|------|
| Install deps | 5 min |
| Build | 3 min |
| Run server | 1 min |
| Test API | 2 min |
| Read code | 30 min |
| Docker (optional) | 5 min |
| **Total** | **46 min** |

---

## Next Steps After This

1. **Push to GitHub** — Add all files, write a good README, make it public
2. **Add to resume** — Under "Projects" with the one-liner
3. **Practice interview explanation** — Record yourself, play back, refine
4. **DSA grind** — Use this as proof of systems thinking, focus on competitive programming
5. **Internship applications** — Reference FeedRank when asked about system design

---

## Questions?

Stuck? Check:
1. **VS_CODE_SETUP.md** — Debugging, IntelliSense, build tasks
2. **README.md** — Full architecture, API docs, deployment
3. **PROJECT_SUMMARY.md** — Week-by-week roadmap, interview narratives
4. **quick_start.sh** — Automated dependency check

---

## You Did It 🎉

You've built a **production-grade system design project**. You now have:
- ✅ Real C++ code on GitHub
- ✅ Working REST API
- ✅ Docker deployment
- ✅ Interview talking points
- ✅ Resume differentiator

**Go get that 20+ LPA role.** 🚀
