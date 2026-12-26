import type { Post } from '../api/types';
import { padRank, relativeTime } from '../lib/format';
import type { Delta } from '../lib/ranks';
import { CommentIcon, HeartIcon } from './Icons';
import ScoreBar from './ScoreBar';

interface PostItemProps {
  post: Post;
  /** Global feed rank, or null when the post is outside the fetched ranking. */
  rank: number | null;
  delta: Delta;
  topScore: number;
  scoredAt: number;
  canLike: boolean;
  onToggleLike: (post: Post) => void;
  onFilterUser: (userId: number) => void;
  onOpen: (postId: number) => void;
}

function DeltaChip({ delta }: { delta: Delta }) {
  if (delta === null) return null;
  if (delta.kind === 'new') return <span className="delta delta-new mono">new</span>;
  const up = delta.kind === 'up';
  return (
    <span
      className={`delta mono ${up ? 'delta-up' : 'delta-down'}`}
      aria-label={`${up ? 'up' : 'down'} ${delta.by} place${delta.by === 1 ? '' : 's'}`}
    >
      {up ? '▲' : '▼'}
      {delta.by}
    </span>
  );
}

export default function PostItem({
  post,
  rank,
  delta,
  topScore,
  scoredAt,
  canLike,
  onToggleLike,
  onFilterUser,
  onOpen,
}: PostItemProps) {
  return (
    <li className="post" data-flip-id={post.id}>
      <div className="gutter">
        <span className="rank mono" aria-label={rank === null ? 'unranked' : `rank ${rank}`}>
          {rank === null ? '—' : padRank(rank)}
        </span>
        <DeltaChip delta={delta} />
      </div>

      <article className="post-body">
        <header className="post-meta">
          <button
            type="button"
            className="author"
            onClick={() => onFilterUser(post.user_id)}
            title={`Only @${post.username}'s posts`}
          >
            @{post.username}
          </button>
          <span className="sep" aria-hidden="true">
            ·
          </span>
          <time className="mono muted" dateTime={new Date(post.created_at * 1000).toISOString()}>
            {relativeTime(post.created_at, scoredAt)}
          </time>
        </header>

        {/* Mouse shortcut; the comments button below is the accessible trigger. */}
        <p className="post-content is-clickable" onClick={() => onOpen(post.id)}>
          {post.content}
        </p>

        <div className="post-actions">
          <button
            type="button"
            className={`action like${post.liked_by_me ? ' is-liked' : ''}`}
            onClick={() => onToggleLike(post)}
            disabled={!canLike}
            aria-pressed={post.liked_by_me}
            aria-label={`${post.liked_by_me ? 'Unlike' : 'Like'} (${post.likes_count} likes)`}
          >
            <HeartIcon filled={post.liked_by_me} />
            <span>{post.likes_count}</span>
          </button>
          <button
            type="button"
            className="action"
            onClick={() => onOpen(post.id)}
            aria-label={`Open discussion (${post.comments_count} comments)`}
          >
            <CommentIcon />
            <span>{post.comments_count}</span>
          </button>
        </div>

        <ScoreBar post={post} topScore={topScore} scoredAt={scoredAt} />
      </article>
    </li>
  );
}
