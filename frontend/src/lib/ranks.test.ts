import { describe, expect, it } from 'vitest';

import { byRanking, feedDeltas, rankDelta, rankMap } from './ranks';

describe('rankDelta', () => {
  const prev = rankMap([
    { id: 10, rank: 1 },
    { id: 20, rank: 2 },
    { id: 30, rank: 3 },
  ]);

  it('is null on first load', () => {
    expect(rankDelta(null, 10, 1)).toBeNull();
  });

  it('detects moves up, down, unchanged and new posts', () => {
    expect(rankDelta(prev, 30, 1)).toEqual({ kind: 'up', by: 2 });
    expect(rankDelta(prev, 10, 2)).toEqual({ kind: 'down', by: 1 });
    expect(rankDelta(prev, 20, 2)).toBeNull();
    expect(rankDelta(prev, 99, 4)).toEqual({ kind: 'new' });
  });

  it('computes a whole feed', () => {
    const next = [
      { id: 30, rank: 1 },
      { id: 10, rank: 2 },
      { id: 20, rank: 3 },
    ];
    const d = feedDeltas(prev, next);
    expect(d.get(30)).toEqual({ kind: 'up', by: 2 });
    expect(d.get(10)).toEqual({ kind: 'down', by: 1 });
    expect(d.get(20)).toEqual({ kind: 'down', by: 1 });
  });
});

describe('byRanking', () => {
  it('orders like the backend: score, then newer, then higher id', () => {
    const posts = [
      { id: 1, score: 1, created_at: 100 },
      { id: 2, score: 5, created_at: 100 },
      { id: 3, score: 1, created_at: 200 },
      { id: 4, score: 1, created_at: 200 },
    ];
    expect([...posts].sort(byRanking).map((p) => p.id)).toEqual([2, 4, 3, 1]);
  });
});
