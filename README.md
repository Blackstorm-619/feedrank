# FeedRank: Social Feed Ranking System

A high-performance C++ social feed system using Max Heap-based ranking, SQLite persistence, and REST API via Crow framework.

## Architecture

```
FeedRank/
├── src/
│   ├── main.cpp           # Entry point
│   ├── database.cpp       # SQLite operations
│   ├── feed.cpp           # Max Heap ranking logic
│   └── api.cpp            # Crow REST API
├── include/
│   ├── models.h           # Data structures (User, Post, Like, Comment)
│   ├── database.h         # Database interface
│   ├── feed.h             # Feed ranking interface
│   └── api.h              # API interface
├── CMakeLists.txt         # Build configuration
├── Dockerfile             # Container image
└── docker-compose.yml     # Orchestration
```

## Key Features

### 1. **Max Heap Feed Ranking**
Posts ranked by engagement score:
```
score = (likes * 2 + comments * 3) / (1 + sqrt(age_in_hours))
```
- Comments weighted higher (more meaningful engagement)
- Older posts decay exponentially
- New posts with traction rank high

### 2. **SQLite Database**
Schema:
- `users` - User accounts
- `posts` - Feed posts (with like/comment counts denormalized for speed)
- `likes` - Like relationships (prevents duplicates with UNIQUE constraint)
- `comments` - Comments on posts

### 3. **Crow REST API**
RESTful endpoints:
- `POST /users` - Create user
- `GET /users/{id}` - Get user info
- `POST /posts` - Create post
- `GET /feed?limit=10` - Get ranked feed
- `POST /posts/{id}/like` - Like a post
- `POST /posts/{id}/comments` - Add comment

### 4. **Docker Containerization**
Multi-stage build:
- Builder stage: Compiles C++ with CMake
- Runtime stage: Lean image with only runtime deps
- Health checks: Automatic restart on failure

## Build Locally

### Prerequisites
```bash
apt-get install cmake g++ libsqlite3-dev libboost-all-dev
```

### Compile
```bash
cd feedrank
mkdir build
cd build
cmake ..
make
```

### Run
```bash
./feedrank
# Server starts on http://localhost:8080
```

## Docker Deployment

### Build image
```bash
docker build -t feedrank:latest .
```

### Run container
```bash
docker run -p 8080:8080 -v $(pwd)/data:/data feedrank:latest
```

### Using Docker Compose
```bash
docker-compose up -d
```

Access the API at `http://localhost:8080`

## API Examples

### Create User
```bash
curl -X POST http://localhost:8080/users \
  -H "Content-Type: application/json" \
  -d '{"username": "Annant"}'
```

### Create Post
```bash
curl -X POST http://localhost:8080/posts \
  -H "Content-Type: application/json" \
  -d '{"user_id": 1, "content": "Hello FeedRank From IIT H!"}'
```

### Get Feed
```bash
curl http://localhost:8080/feed?limit=10
```

### Like Post
```bash
curl -X POST http://localhost:8080/posts/1/like \
  -H "Content-Type: application/json" \
  -d '{"user_id": 2}'
```

### Add Comment
```bash
curl -X POST http://localhost:8080/posts/1/comments \
  -H "Content-Type: application/json" \
  -d '{"user_id": 2, "text": "Great post!"}'
```

## Interview Talking Points

1. **Max Heap Implementation**: Why priority queue vs. sorting? (O(n log n) vs. O(n) insertion, streaming-friendly)
2. **Database Design**: Why denormalize like/comment counts? (Read-heavy workload, avoid JOIN overhead)
3. **Concurrency**: Thread-safe access to shared database via mutex-protected SQLite wrapper
4. **Scaling**: 
   - Cache frequently accessed posts in Redis
   - Sharding by user_id for horizontal scaling
   - Batch insert liked posts into feed cache
5. **Ranking Trade-offs**: Why this scoring function? (Recency + engagement, avoids "click-farm" bias)

## Performance Notes

- **Feed ranking**: O(n log k) for top-k posts (n = total posts, k = limit)
- **Database writes**: O(1) amortized (denormalized counts)
- **Database reads**: O(log n) for indexed lookups
- **Container startup**: ~2 seconds

## Next Steps

1. ✅ Single-threaded MVP (all 7 functions)
2. 🔄 Add thread-safe database wrapper with mutexes
3. 🔄 Cache layer (Redis integration)
4. 🔄 Authentication (JWT tokens)
5. 🔄 Load testing (Apache Bench, wrk)

## License

MIT
