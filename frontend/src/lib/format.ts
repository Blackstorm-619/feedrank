// Pure formatting helpers. No React, no DOM: unit-tested in format.test.ts.

/** Current Unix time in seconds. */
export const nowSeconds = (): number => Math.floor(Date.now() / 1000);

/** Compact age: "now", "12m", "3h", "2d". */
export function relativeTime(createdAt: number, now: number): string {
  const s = Math.max(0, now - createdAt);
  if (s < 60) return 'now';
  if (s < 3600) return `${Math.floor(s / 60)}m`;
  if (s < 86400) return `${Math.floor(s / 3600)}h`;
  return `${Math.floor(s / 86400)}d`;
}

/** Two-digit rank numeral: 1 -> "01", 12 -> "12", 104 -> "104". */
export const padRank = (rank: number): string => String(rank).padStart(2, '0');

/** Fixed-precision score for display. */
export const formatScore = (score: number): string => score.toFixed(2);

export interface ScoreBreakdown {
  likes: number;
  comments: number;
  engagement: number;
  hours: number;
  decay: number;
  score: number;
}

/**
 * Recomputes the backend's ranking formula for display:
 *   score = (2·likes + 3·comments) / (1 + √hours)
 * Must match Post::getScore in include/models.h.
 */
export function scoreBreakdown(
  post: { likes_count: number; comments_count: number; created_at: number },
  now: number,
): ScoreBreakdown {
  const hours = Math.max(0, now - post.created_at) / 3600;
  const engagement = 2 * post.likes_count + 3 * post.comments_count;
  const decay = 1 + Math.sqrt(hours);
  return {
    likes: post.likes_count,
    comments: post.comments_count,
    engagement,
    hours,
    decay,
    score: engagement / decay,
  };
}

/** "(2·3 + 3·2) / (1+√3.0h) = 4.39" */
export function formatBreakdown(b: ScoreBreakdown): string {
  return `(2·${b.likes} + 3·${b.comments}) / (1+√${b.hours.toFixed(1)}h) = ${formatScore(b.score)}`;
}

/** Up to two uppercase initials from a username: "maya" -> "MA", "ada_lovelace" -> "AL". */
export function initials(username: string): string {
  const parts = username.split(/[_\d]+/).filter(Boolean);
  if (parts.length >= 2) return (parts[0]!.charAt(0) + parts[1]!.charAt(0)).toUpperCase();
  const word = parts[0] ?? username;
  return word.slice(0, 2).toUpperCase() || '?';
}

/** Stable, well-spread hue per user id (golden-angle steps around the colour wheel). */
export const userHue = (id: number): number => Math.round((id * 137.508) % 360);

/** Number of user-visible characters (code points), matching the backend's length rule. */
export const charCount = (text: string): number => [...text].length;
