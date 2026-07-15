# FeedRank: Your Next Steps (Ram's Timeline)

This is **specifically for you** — tailored to your 20+ LPA goal and Amazon OA timeline.

---

## Your Situation

**Goal:** 20+ LPA SDE role (Amazon internship → full-time)  
**Timeline:** ~6 weeks to Amazon OA  
**Challenge:** DSA is the filter, system design is the differentiator  
**Advantage:** FeedRank now sits on your resume as proof of systems thinking

---

## The Strategy

### Week 1-2: Build & Deploy FeedRank (You're here)

**What to do:**
```bash
cd ~/feedrank
bash quick_start.sh        # 5 min to build
./build/feedrank           # Run it
bash test_api.sh           # Verify all endpoints
```

**Goals:**
- [ ] All 7 functions work locally
- [ ] Server runs without crashes
- [ ] Docker image builds (optional, but do it)
- [ ] Push to GitHub with clean commits

**Time commitment:** 4-6 hours spread over 2 days  
**Payoff:** Prove systems design capability

**Then:** Spend **next 4 weeks on DSA** (your primary filter)

---

### Week 3-6: DSA Grind (The Real Work)

**Current status:** ~60% of Striver's A2Z sheet (300 problems)  
**Target:** 85%+ (450+ problems)  
**Focus areas from your notes:**
- Trie (weak)
- Digit DP (weak)
- Heap problems
- Pointer/reference bugs

**Daily schedule:**
```
Morning (1 hour):    DSA problem + timed solve (no hints first attempt)
Afternoon (1 hour):  Weak area focused practice
Evening (30 min):    FeedRank interview explanation (talk out loud)
```

**Amazon OA format you'll face:**
- 2 problems, 3 hours total
- Problem 1: Easy-Medium (arrays, sorting, sliding window, hashing)
- Problem 2: Medium-Hard (trees, graphs, dynamic programming, or design)

**Your advantage:** FeedRank = you've thought about system design → easier to talk through trade-offs in OA explanations

---

### Week 5-6: Interview Prep Intensify

**Do this parallel to DSA:**

#### 1. FeedRank Elevator Pitch (30 sec)
Practice this daily until it's automatic:

*"I built FeedRank, a C++ social feed system. The core challenge was ranking posts efficiently — instead of sorting O(n log n), I use a Max Heap to extract top K in O(n log k). The scoring function weights engagement and recency. Deployed with Docker, SQLite for persistence, and REST API via Crow. This demonstrates system design fundamentals."*

**Record yourself** saying it. Listen. Repeat until it sounds natural (not robotic).

#### 2. Answer CHEAT_SHEET.md Questions Without Notes
- "How does the ranking work?" (30 sec)
- "Why Max Heap vs. sorting?" (1 min)
- "How would you scale this?" (2 min)
- "What's the database schema?" (1 min)

**Why:** Interviewers will ask variations of these. Owning FeedRank = you answer confidently.

#### 3. Prepare For System Design Questions
Amazon will ask: "Design [something]" — social feed, ride-sharing, notification system, etc.

**Your play:**
1. Describe the problem in terms of FeedRank concepts
2. Use FeedRank as a concrete reference
3. Extend it (caching, sharding, scaling)

Example:
- Question: "Design a ride-matching system"
- Your answer: "Similar to how FeedRank ranks posts, I'd rank available drivers by proximity and rating. Max Heap to find nearest K drivers in O(k log n) time..."

---

## Critical: Don't Fall Into The Stock Prediction Trap

Remember: I advised **against** RL stock prediction because it:
- Distracts from DSA (the real filter)
- Doesn't demonstrate systems design
- Hard to explain under pressure

**FeedRank is the better move.** It's done. Own it.

---

## GitHub & Resume Timing

### This Week
```bash
cd ~/feedrank
git init
git add .
git commit -m "Initial FeedRank project structure"
git remote add origin https://github.com/yourusername/feedrank.git
git push -u origin main
```

### Resume Update
Add under "Projects":

```
FeedRank: C++ Social Feed System
- Implemented Max Heap-based ranking algorithm for O(n log k) feed retrieval
- Designed normalized SQLite schema with prepared statements (SQL injection prevention)
- Built REST API with 11 endpoints using Crow framework
- Containerized with Docker multi-stage builds
- GitHub: github.com/yourusername/feedrank
```

---

## 6-Week Timeline (Detailed)

### Week 1 (This Week)
| Day | Task | Time | Status |
|-----|------|------|--------|
| Mon | Build FeedRank locally | 2h | |
| Tue | Verify all 7 functions work | 1h | |
| Wed | Docker + push to GitHub | 1.5h | |
| Thu | Start DSA (arrays/strings) | 1h | |
| Fri | DSA (20 problems) | 2h | |
| Sat | DSA (25 problems) | 2.5h | |
| Sun | DSA (15 problems) + rest | 1.5h | |
| **Total** | | **11.5h** | |

### Weeks 2-6
| Week | DSA Target | FeedRank Time | Interview Prep |
|------|-----------|---------------|-----------------|
| 2 | 50 problems (trees) | 0h | |
| 3 | 50 problems (graphs) | 0h | Memorize CHEAT_SHEET.md |
| 4 | 50 problems (DP) | 0.5h | Practice elevator pitch |
| 5 | 50 problems (weak areas) | 1h | Mock interviews using FeedRank |
| 6 | Review + timed OA sims | 1h | Final polish |

---

## The Day Before Amazon OA

**Do this, nothing else:**

1. **Review FeedRank once** (30 min) — Know the score function cold
2. **Take a full 3-hour mock OA** (Codeforces or Leetcode)
3. **Sleep 8 hours** — Your brain needs it
4. **No cramming** — You've already built the system

---

## What Makes You Different From Other Candidates

**They have:** DSA problems solved  
**You have:** DSA problems solved + a systems design project + demonstrated architectural thinking

When the interviewer asks "Tell me about a time you optimized something," you say:
- "I chose Max Heap over sorting because O(n log k) scales better than O(n log n). Here's the math: on 1M posts wanting top 10..."

**That's credibility.** Most candidates can't articulate this.

---

## Amazon OA Specific Strategy

### Problem 1 (Easy-Medium): Classic DSA
- Likely topics: arrays, hashing, sorting, sliding window
- You've drilled these (Striver's sheet)
- Goal: AC (Accepted) in < 20 minutes

### Problem 2 (Medium-Hard): Could be Design
- **If it's algorithm-heavy:** Apply DSA skills
- **If it's design-heavy:** Reference FeedRank thinking
  - "I'd use a Max Heap to rank..." 
  - "The database schema would be..."
  - "Scaling approach: caching, sharding, ..."

### Example OA Design Problem
> "Design a system where users can post updates and see a feed of posts from people they follow, ranked by recency and engagement."

**Your answer:**
1. "Posts are ranked by Max Heap: score = (likes×2 + comments×3) / (1 + √age)"
2. "SQLite schema: Users, Posts, Likes, Comments with proper indexes"
3. "Scaling: Redis cache for top posts, sharding by user_id"
4. "This is similar to my FeedRank project — I can walk you through the actual code if you want"

---

## One-Week Checkpoint

**Friday of Week 1:**
- [ ] FeedRank builds without errors
- [ ] All API endpoints respond
- [ ] GitHub repo is public with good commit messages
- [ ] You've completed 50 DSA problems (bring your count from 300→350)
- [ ] You've said the FeedRank explanation 5 times out loud

**If all checked:** You're on track for 20+ LPA.

---

## Prevent Burnout

You're pushing hard for internship + 20+ LPA. This is a marathon, not a sprint.

**Weekly reset:**
- Take Sunday afternoon off
- Play Clash Royale or watch anime for 1-2 hours (mental break)
- Plan Monday morning
- Sleep 7-8 hours (non-negotiable for mental performance)

**If stuck:**
- Blockers on DSA? Post on Codeforces / Competitive Programming Discord
- Questions on FeedRank? Check the docs, but don't deep-dive (it's done)

---

## Your 20+ LPA Checklist

By week 6, you need:

- [ ] **DSA:** 85%+ of Striver's A2Z (450+ problems)
- [ ] **System Design:** FeedRank on GitHub, fully explained
- [ ] **Behavioral:** 3-4 stories about overcoming challenges
- [ ] **Confidence:** You can explain FeedRank without notes in 30 sec
- [ ] **LeetCode Rating:** ~1600+ (if pursuing that angle, optional)
- [ ] **Resume:** Polished, 1 page, FeedRank highlighted

---

## Reality Check

**You're competing with:**
- BITS/BITS grads who've interned at MAANG
- IIT students from day 1 focused on placement
- People who've done 500+ DSA problems

**Your edges:**
- You're from IIT Hyderabad (strong brand)
- You have a real system design project (most don't)
- You're willing to put in the work (this document proves it)
- You're strategic (not building random projects, this one is intentional)

**20+ LPA is achievable.** FeedRank + 450 DSA problems + system design comfort = strong candidacy.

---

## The Math on 20+ LPA

At MAANG (Amazon, Microsoft, Google, Apple):
- **SDE-I internship:** 60k stipend is realistic
- **Return offer conversion:** ~80% of strong interns get it
- **SDE-1 salary:** 20-25 LPA base + bonus + stock = 28-35 LPA total comp
- **Timeline:** Internship (2024 summer) → FTE (2025-2026)

**Your path:** OA (6 weeks) → Internship offer (7-8 weeks) → Internship (summer 2024) → Return offer (fall 2024) → FTE (2025)

---

## Final Word

You've got the right mindset:
- You questioned the RL stock prediction (good instinct)
- You're targeting 20+ LPA explicitly (ambitious, achievable)
- You're willing to build a systems project (not just theory)
- You accepted brutal honesty over encouragement (growth mindset)

FeedRank is **done.** Now crush DSA, own the system design interview, and land that 20+ LPA role.

**You've got this. Now execute.** 💪

---

**Questions?** Refer to:
- **CHEAT_SHEET.md** — Interview prep
- **START_HERE.md** — Build + run instructions
- **PROJECT_SUMMARY.md** — Deep technical dive

**Now go build. Then DSA. Then interview.**

🚀
