import { useId } from 'react';

import type { Post } from '../api/types';
import { formatBreakdown, formatScore, scoreBreakdown } from '../lib/format';

interface ScoreBarProps {
  post: Post;
  /** Highest score in the feed; bars are drawn relative to it. */
  topScore: number;
  /** When the scores were computed (Unix seconds), so the breakdown matches. */
  scoredAt: number;
}

/** Thin bar + monospace score; hover/focus reveals the formula breakdown. */
export default function ScoreBar({ post, topScore, scoredAt }: ScoreBarProps) {
  const tipId = useId();
  const pct = topScore > 0 ? Math.max(0, Math.min(100, (post.score / topScore) * 100)) : 0;
  const breakdown = formatBreakdown({ ...scoreBreakdown(post, scoredAt), score: post.score });

  return (
    <div className="score" tabIndex={0} aria-describedby={tipId}>
      <div className="score-track" aria-hidden="true">
        <div className="score-fill" style={{ width: `${pct}%` }} />
      </div>
      <span className="mono score-value">{formatScore(post.score)}</span>
      <span role="tooltip" id={tipId} className="tooltip mono">
        {breakdown}
      </span>
    </div>
  );
}
