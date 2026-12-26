import { type FormEvent, useCallback, useEffect, useRef, useState } from 'react';

import { ApiError, api } from '../api/client';
import type { PostDetail, User } from '../api/types';
import { charCount, formatBreakdown, formatScore, nowSeconds, padRank, relativeTime, scoreBreakdown } from '../lib/format';
import { CommentIcon, HeartIcon } from './Icons';

const COMMENT_MAX = 300; // matches validation::kCommentMax in the backend

interface PostDrawerProps {
  postId: number;
  viewer: User | null;
  /** Global rank from the current feed, if the post is in it. */
  rank: number | null;
  /** Bumped by the parent after every feed refresh so the drawer reloads too. */
  version: number;
  onClose: () => void;
  /** Called after any change made here; the parent refreshes the feed. */
  onChanged: () => Promise<void>;
  onFilterUser: (userId: number) => void;
}

const errorMessage = (err: unknown, fallback: string) => (err instanceof ApiError ? err.message : fallback);

/** Side drawer with the full post, score breakdown, comments, like and delete. */
export default function PostDrawer({
  postId,
  viewer,
  rank,
  version,
  onClose,
  onChanged,
  onFilterUser,
}: PostDrawerProps) {
  const [detail, setDetail] = useState<PostDetail | null>(null);
  const [loadedAt, setLoadedAt] = useState(nowSeconds);
  const [error, setError] = useState<string | null>(null);
  const [reply, setReply] = useState('');
  const [busy, setBusy] = useState(false);
  const [confirmDelete, setConfirmDelete] = useState(false);

  const panelRef = useRef<HTMLDivElement>(null);
  const closeRef = useRef<HTMLButtonElement>(null);
  const viewerId = viewer?.id;

  // ---- Data ----

  const load = useCallback(
    async (signal?: AbortSignal) => {
      try {
        const next = await api.getPost(postId, viewerId, signal);
        setDetail(next);
        setLoadedAt(nowSeconds());
      } catch (err) {
        if (signal?.aborted) return;
        if (err instanceof ApiError && err.status === 404) onClose();
        else setError(errorMessage(err, 'Could not load this post'));
      }
    },
    [postId, viewerId, onClose],
  );

  useEffect(() => {
    const controller = new AbortController();
    void load(controller.signal);
    return () => controller.abort();
  }, [load, version]);

  useEffect(() => setConfirmDelete(false), [postId]);

  // ---- Focus management: focus close on open, restore on close, Esc closes ----

  useEffect(() => {
    const previouslyFocused = document.activeElement as HTMLElement | null;
    closeRef.current?.focus();
    const { overflow } = document.body.style;
    document.body.style.overflow = 'hidden';
    return () => {
      document.body.style.overflow = overflow;
      previouslyFocused?.focus?.();
    };
  }, []);

  // Listen on the document, not the panel: when a button disables itself mid-request the
  // browser moves focus to <body>, and Esc/Tab must still work.
  useEffect(() => {
    const onKeyDown = (e: globalThis.KeyboardEvent) => {
      if (e.key === 'Escape') {
        e.preventDefault();
        onClose();
        return;
      }
      const panel = panelRef.current;
      if (e.key !== 'Tab' || !panel) return;
      const focusable = panel.querySelectorAll<HTMLElement>(
        'button:not(:disabled), textarea:not(:disabled), input:not(:disabled), [tabindex]:not([tabindex="-1"])',
      );
      const first = focusable[0];
      const last = focusable[focusable.length - 1];
      if (!first || !last) return;
      const active = document.activeElement;
      if (!panel.contains(active)) {
        e.preventDefault();
        (e.shiftKey ? last : first).focus();
      } else if (e.shiftKey && active === first) {
        e.preventDefault();
        last.focus();
      } else if (!e.shiftKey && active === last) {
        e.preventDefault();
        first.focus();
      }
    };
    document.addEventListener('keydown', onKeyDown);
    return () => document.removeEventListener('keydown', onKeyDown);
  }, [onClose]);

  // ---- Actions ----

  const run = async (action: () => Promise<unknown>, fallback: string) => {
    setBusy(true);
    setError(null);
    try {
      await action();
      await onChanged(); // parent refresh bumps `version`, which reloads this drawer
      return true;
    } catch (err) {
      setError(errorMessage(err, fallback));
      return false;
    } finally {
      setBusy(false);
    }
  };

  const toggleLike = () => {
    if (!detail || viewerId === undefined) return;
    const liked = detail.liked_by_me;
    setDetail({ ...detail, liked_by_me: !liked, likes_count: detail.likes_count + (liked ? -1 : 1) });
    void run(() => (liked ? api.unlike(postId, viewerId) : api.like(postId, viewerId)), 'Could not update like');
  };

  const submitReply = async (e: FormEvent) => {
    e.preventDefault();
    const text = reply.trim();
    if (viewerId === undefined || text === '' || charCount(text) > COMMENT_MAX) return;
    if (await run(() => api.addComment(postId, viewerId, text), 'Could not add comment')) setReply('');
  };

  const deletePost = async () => {
    if (viewerId === undefined) return;
    if (!confirmDelete) {
      setConfirmDelete(true);
      return;
    }
    if (await run(() => api.deletePost(postId, viewerId), 'Could not delete post')) onClose();
  };

  // ---- Render ----

  const isOwner = detail !== null && viewerId === detail.user_id;
  const breakdown = detail ? { ...scoreBreakdown(detail, loadedAt), score: detail.score } : null;
  const replyCount = charCount(reply.trim());

  return (
    <div className="drawer-root">
      <div className="scrim" onClick={onClose} aria-hidden="true" />
      <div
        ref={panelRef}
        className="drawer"
        role="dialog"
        aria-modal="true"
        aria-labelledby="drawer-title"
      >
        <div className="drawer-top">
          <span className="rank mono drawer-rank">{rank === null ? '—' : padRank(rank)}</span>
          <h2 id="drawer-title" className="drawer-title">
            {detail ? (
              <>
                <button
                  type="button"
                  className="author"
                  onClick={() => {
                    onFilterUser(detail.user_id);
                    onClose();
                  }}
                >
                  @{detail.username}
                </button>
                <span className="sep" aria-hidden="true">
                  ·
                </span>
                <time className="mono muted">{relativeTime(detail.created_at, loadedAt)}</time>
              </>
            ) : (
              'Loading…'
            )}
          </h2>
          <button ref={closeRef} type="button" className="icon-button" onClick={onClose} aria-label="Close">
            <span aria-hidden="true" className="close-glyph">
              ×
            </span>
          </button>
        </div>

        {detail && breakdown && (
          <>
            <p className="drawer-content">{detail.content}</p>

            <div className="post-actions">
              <button
                type="button"
                className={`action like${detail.liked_by_me ? ' is-liked' : ''}`}
                onClick={toggleLike}
                disabled={!viewer || busy}
                aria-pressed={detail.liked_by_me}
                aria-label={`${detail.liked_by_me ? 'Unlike' : 'Like'} (${detail.likes_count} likes)`}
              >
                <HeartIcon filled={detail.liked_by_me} />
                <span>{detail.likes_count}</span>
              </button>
              <span className="action" aria-label={`${detail.comments_count} comments`}>
                <CommentIcon />
                <span>{detail.comments_count}</span>
              </span>
              {isOwner && (
                <button
                  type="button"
                  className={`action danger${confirmDelete ? ' is-armed' : ''}`}
                  onClick={deletePost}
                  onBlur={() => setConfirmDelete(false)}
                  disabled={busy}
                >
                  {confirmDelete ? 'Confirm delete' : 'Delete'}
                </button>
              )}
            </div>

            <section className="breakdown" aria-label="Score breakdown">
              <div className="breakdown-row">
                <span className="breakdown-label">score</span>
                <span className="mono breakdown-score">{formatScore(detail.score)}</span>
              </div>
              <p className="mono breakdown-formula">{formatBreakdown(breakdown)}</p>
              <dl className="breakdown-terms">
                <div>
                  <dt>engagement</dt>
                  <dd className="mono">
                    2·{breakdown.likes} + 3·{breakdown.comments} = {breakdown.engagement}
                  </dd>
                </div>
                <div>
                  <dt>age decay</dt>
                  <dd className="mono">1 + √{breakdown.hours.toFixed(1)}h = {breakdown.decay.toFixed(2)}</dd>
                </div>
              </dl>
            </section>

            <section className="comments" aria-label="Comments">
              <h3 className="comments-title">
                {detail.comments.length === 0
                  ? 'No comments yet'
                  : `${detail.comments.length} comment${detail.comments.length === 1 ? '' : 's'}`}
              </h3>
              <ul className="comment-list">
                {detail.comments.map((c) => (
                  <li key={c.id} className="comment">
                    <div className="comment-meta">
                      <span className="comment-author">@{c.username}</span>
                      <span className="sep" aria-hidden="true">
                        ·
                      </span>
                      <time className="mono muted">{relativeTime(c.created_at, loadedAt)}</time>
                    </div>
                    <p className="comment-text">{c.text}</p>
                  </li>
                ))}
              </ul>

              <form className="reply" onSubmit={submitReply}>
                <textarea
                  className="composer-input reply-input"
                  value={reply}
                  onChange={(e) => setReply(e.target.value)}
                  onKeyDown={(e) => {
                    if (e.key === 'Enter' && (e.ctrlKey || e.metaKey)) void submitReply(e);
                  }}
                  placeholder={viewer ? `Reply as @${viewer.username}` : 'Pick a user to reply'}
                  aria-label="Add a comment"
                  rows={1}
                  disabled={!viewer || busy}
                />
                <div className="composer-footer">
                  <span className={`mono counter${replyCount > COMMENT_MAX ? ' is-over' : ''}`}>
                    {replyCount}/{COMMENT_MAX}
                  </span>
                  <button
                    type="submit"
                    className="pill-button"
                    disabled={!viewer || busy || replyCount === 0 || replyCount > COMMENT_MAX}
                  >
                    Reply
                  </button>
                </div>
              </form>
            </section>
          </>
        )}

        {error && (
          <p className="notice" role="alert">
            {error}
          </p>
        )}
      </div>
    </div>
  );
}
