// Rank-change tracking between two feed snapshots.

export type RankMap = ReadonlyMap<number, number>;

/** How a post moved since the previous snapshot. */
export type Delta = { kind: 'up'; by: number } | { kind: 'down'; by: number } | { kind: 'new' } | null;

/** post id -> rank */
export function rankMap(feed: ReadonlyArray<{ id: number; rank: number }>): RankMap {
  return new Map(feed.map((p) => [p.id, p.rank]));
}

/**
 * Movement of one post. No previous snapshot -> null (first load shows no chips).
 * A post absent from the previous snapshot -> "new".
 */
export function rankDelta(prev: RankMap | null, id: number, rank: number): Delta {
  if (prev === null) return null;
  const before = prev.get(id);
  if (before === undefined) return { kind: 'new' };
  if (before > rank) return { kind: 'up', by: before - rank };
  if (before < rank) return { kind: 'down', by: rank - before };
  return null;
}

/** Deltas for a whole feed against the previous snapshot. */
export function feedDeltas(
  prev: RankMap | null,
  feed: ReadonlyArray<{ id: number; rank: number }>,
): Map<number, Delta> {
  return new Map(feed.map((p) => [p.id, rankDelta(prev, p.id, p.rank)]));
}

/** Same ordering as the backend: score desc, then newer, then higher id. */
export function byRanking(
  a: { score: number; created_at: number; id: number },
  b: { score: number; created_at: number; id: number },
): number {
  return b.score - a.score || b.created_at - a.created_at || b.id - a.id;
}
