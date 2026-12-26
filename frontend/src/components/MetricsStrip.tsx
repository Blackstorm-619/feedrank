import { formatScore } from '../lib/format';

interface MetricsStripProps {
  posts: number;
  postsCapped: boolean;
  users: number;
  topScore: number;
}

/** Inline KPI row on the page background (no container). */
export default function MetricsStrip({ posts, postsCapped, users, topScore }: MetricsStripProps) {
  return (
    <dl className="metrics" aria-label="Feed metrics">
      <div className="metric">
        <dt>posts</dt>
        <dd className="mono">
          {posts}
          {postsCapped ? '+' : ''}
        </dd>
      </div>
      <div className="metric">
        <dt>users</dt>
        <dd className="mono">{users}</dd>
      </div>
      <div className="metric">
        <dt>top score</dt>
        <dd className="mono">{formatScore(topScore)}</dd>
      </div>
      <div className="metric metric-formula">
        <dt>score</dt>
        <dd className="mono">(2·likes + 3·comments) / (1+√hours)</dd>
      </div>
    </dl>
  );
}
