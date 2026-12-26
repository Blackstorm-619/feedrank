import { useCallback, useEffect, useMemo, useRef, useState } from 'react';

import { ApiError, api } from './api/client';
import type { FeedPost, Post, User } from './api/types';
import Composer from './components/Composer';
import Header from './components/Header';
import MetricsStrip from './components/MetricsStrip';
import PostDrawer from './components/PostDrawer';
import PostItem from './components/PostItem';
import UsersStrip from './components/UsersStrip';
import { useFlip } from './hooks/useFlip';
import { useHealth } from './hooks/useHealth';
import { useStoredId } from './hooks/useStoredId';
import { useTheme } from './hooks/useTheme';
import { nowSeconds } from './lib/format';
import { type Delta, type RankMap, byRanking, feedDeltas, rankMap } from './lib/ranks';

/** Enough for the demo; also drives the "posts" metric (shown as N+ when capped). */
const FEED_LIMIT = 100;

const errorMessage = (err: unknown, fallback: string) => (err instanceof ApiError ? err.message : fallback);

export default function App() {
  const { theme, toggleTheme } = useTheme();
  const health = useHealth();

  const [users, setUsers] = useState<User[]>([]);
  const [actingId, setActingId] = useStoredId('feedrank.actingUser');
  const [filterId, setFilterId] = useState<number | null>(null);

  const [feed, setFeed] = useState<FeedPost[]>([]);
  const [userPosts, setUserPosts] = useState<Post[] | null>(null);
  const [deltas, setDeltas] = useState<Map<number, Delta>>(new Map());
  const [scoredAt, setScoredAt] = useState(nowSeconds);
  const [status, setStatus] = useState<'loading' | 'ready' | 'error'>('loading');
  const [notice, setNotice] = useState<string | null>(null);
  const [openPostId, setOpenPostId] = useState<number | null>(null);
  /** Incremented after each successful refresh so the open drawer reloads as well. */
  const [feedVersion, setFeedVersion] = useState(0);

  const prevRanks = useRef<RankMap | null>(null);
  const requestSeq = useRef(0);
  const streamRef = useRef<HTMLOListElement>(null);

  // Slide rows to their new rank after every re-order (re-baselined when the filter changes).
  useFlip(streamRef, filterId);

  // Transient error line clears itself.
  useEffect(() => {
    if (!notice) return;
    const t = window.setTimeout(() => setNotice(null), 4000);
    return () => window.clearTimeout(t);
  }, [notice]);

  /** Reloads users + the full ranked feed (+ one user's posts when filtered). Latest call wins. */
  const refresh = useCallback(async () => {
    const seq = ++requestSeq.current;
    const viewerId = actingId ?? undefined;
    try {
      const [nextUsers, nextFeed, nextUserPosts] = await Promise.all([
        api.listUsers(),
        api.feed({ limit: FEED_LIMIT, viewerId }),
        filterId === null
          ? Promise.resolve(null)
          : api.userPosts(filterId, viewerId).catch((err: unknown) => {
              if (err instanceof ApiError && err.status === 404) return null; // user no longer exists
              throw err;
            }),
      ]);
      if (seq !== requestSeq.current) return;

      setDeltas(feedDeltas(prevRanks.current, nextFeed));
      prevRanks.current = rankMap(nextFeed);
      setUsers(nextUsers);
      setFeed(nextFeed);
      setUserPosts(nextUserPosts);
      if (filterId !== null && nextUserPosts === null) setFilterId(null);
      setScoredAt(nowSeconds());
      setStatus('ready');
      setFeedVersion((v) => v + 1);
    } catch (err) {
      if (seq !== requestSeq.current) return;
      setStatus('error');
      setNotice(errorMessage(err, 'Could not load the feed'));
    }
  }, [actingId, filterId]);

  useEffect(() => {
    void refresh();
  }, [refresh]);

  // Keep "acting as" pointing at a real user (e.g. after a reseed or on first visit).
  useEffect(() => {
    if (status !== 'ready') return;
    if (users.length === 0) {
      if (actingId !== null) setActingId(null);
    } else if (actingId === null || !users.some((u) => u.id === actingId)) {
      setActingId(users[0]?.id ?? null);
    }
  }, [status, users, actingId, setActingId]);

  const actingUser = users.find((u) => u.id === actingId) ?? null;
  const globalRanks = useMemo(() => rankMap(feed), [feed]);
  const topScore = useMemo(() => feed.reduce((max, p) => Math.max(max, p.score), 0), [feed]);

  const rows = useMemo(() => {
    if (filterId === null) {
      return feed.map((post) => ({ post: post as Post, rank: post.rank, delta: deltas.get(post.id) ?? null }));
    }
    return [...(userPosts ?? [])]
      .sort(byRanking)
      .map((post) => ({ post, rank: globalRanks.get(post.id) ?? null, delta: null as Delta }));
  }, [filterId, feed, deltas, userPosts, globalRanks]);

  // ---- Actions ----

  const createUser = useCallback(
    async (username: string): Promise<string | null> => {
      try {
        const user = await api.createUser(username);
        setUsers((prev) => [...prev, user]); // before switching, so the guard effect sees it
        setActingId(user.id);
        return null;
      } catch (err) {
        return errorMessage(err, 'Could not create user');
      }
    },
    [setActingId],
  );

  const createPost = useCallback(
    async (content: string): Promise<boolean> => {
      if (actingId === null) return false;
      try {
        await api.createPost(actingId, content);
        await refresh();
        return true;
      } catch (err) {
        setNotice(errorMessage(err, 'Could not publish'));
        return false;
      }
    },
    [actingId, refresh],
  );

  const toggleLike = useCallback(
    async (post: Post) => {
      if (actingId === null) return;
      const liked = post.liked_by_me;
      // Optimistic update; the refresh below brings authoritative counts and new ranks.
      const flip = <T extends Post>(p: T): T =>
        p.id === post.id ? { ...p, liked_by_me: !liked, likes_count: p.likes_count + (liked ? -1 : 1) } : p;
      setFeed((f) => f.map(flip));
      setUserPosts((ps) => ps && ps.map(flip));
      try {
        await (liked ? api.unlike(post.id, actingId) : api.like(post.id, actingId));
      } catch (err) {
        setNotice(errorMessage(err, 'Could not update like'));
      }
      await refresh();
    },
    [actingId, refresh],
  );

  const seed = useCallback(async (): Promise<string | null> => {
    try {
      await api.seed();
      prevRanks.current = null; // fresh dataset: no rank deltas against the old one
      setOpenPostId(null);
      setFilterId(null);
      await refresh();
      return null;
    } catch (err) {
      const message = errorMessage(err, 'Could not seed demo data');
      setNotice(message);
      return message;
    }
  }, [refresh]);

  const closeDrawer = useCallback(() => setOpenPostId(null), []);
  const afterDrawerChange = useCallback(async () => {
    await refresh();
  }, [refresh]);

  const filteredUser = users.find((u) => u.id === filterId) ?? null;

  return (
    <div className="page">
      <Header
        health={health}
        onSeed={seed}
        theme={theme}
        onToggleTheme={toggleTheme}
        onCreateUser={createUser}
      />

      <UsersStrip
        users={users}
        actingId={actingId}
        filterId={filterId}
        onSelect={setActingId}
        onFilter={setFilterId}
      />

      <MetricsStrip
        posts={feed.length}
        postsCapped={feed.length >= FEED_LIMIT}
        users={users.length}
        topScore={topScore}
      />

      <Composer author={actingUser} onSubmit={createPost} />

      {notice && (
        <p className="notice" role="alert">
          {notice}
        </p>
      )}

      <main>
        <h2 className="visually-hidden">
          {filteredUser ? `Posts by @${filteredUser.username}` : 'Ranked feed'}
        </h2>

        {status === 'loading' && <p className="empty">Loading the feed…</p>}
        {status !== 'loading' && rows.length === 0 && (
          <p className="empty">
            {filteredUser
              ? `@${filteredUser.username} hasn't posted yet.`
              : users.length === 0
                ? 'No users yet. Create one with “+ New user”.'
                : 'No posts yet. Write the first one above.'}
          </p>
        )}

        <ol className="stream" ref={streamRef}>
          {rows.map(({ post, rank, delta }) => (
            <PostItem
              key={post.id}
              post={post}
              rank={rank}
              delta={delta}
              topScore={topScore}
              scoredAt={scoredAt}
              canLike={actingId !== null}
              onToggleLike={toggleLike}
              onFilterUser={setFilterId}
              onOpen={setOpenPostId}
            />
          ))}
        </ol>
      </main>

      {openPostId !== null && (
        <PostDrawer
          postId={openPostId}
          viewer={actingUser}
          rank={globalRanks.get(openPostId) ?? null}
          version={feedVersion}
          onClose={closeDrawer}
          onChanged={afterDrawerChange}
          onFilterUser={setFilterId}
        />
      )}
    </div>
  );
}
