import { describe, expect, it } from 'vitest';

import {
  charCount,
  formatBreakdown,
  initials,
  padRank,
  relativeTime,
  scoreBreakdown,
  userHue,
} from './format';

const NOW = 1_700_000_000;

describe('relativeTime', () => {
  it.each([
    [0, 'now'],
    [59, 'now'],
    [60, '1m'],
    [45 * 60, '45m'],
    [3 * 3600, '3h'],
    [30 * 3600, '1d'],
    [2 * 86400, '2d'],
  ])('%is ago -> %s', (age, expected) => {
    expect(relativeTime(NOW - age, NOW)).toBe(expected);
  });

  it('treats future timestamps as now', () => {
    expect(relativeTime(NOW + 120, NOW)).toBe('now');
  });
});

describe('padRank', () => {
  it('pads to two digits', () => {
    expect(padRank(1)).toBe('01');
    expect(padRank(12)).toBe('12');
    expect(padRank(104)).toBe('104');
  });
});

describe('scoreBreakdown', () => {
  it('matches the backend formula (same values as the C++ tests)', () => {
    expect(scoreBreakdown({ likes_count: 2, comments_count: 1, created_at: NOW }, NOW).score).toBeCloseTo(7);
    expect(scoreBreakdown({ likes_count: 2, comments_count: 1, created_at: NOW - 3600 }, NOW).score).toBeCloseTo(3.5);
    expect(scoreBreakdown({ likes_count: 3, comments_count: 0, created_at: NOW - 4 * 3600 }, NOW).score).toBeCloseTo(2);
  });

  it('clamps future timestamps like the backend', () => {
    const b = scoreBreakdown({ likes_count: 2, comments_count: 1, created_at: NOW + 600 }, NOW);
    expect(b.hours).toBe(0);
    expect(b.score).toBeCloseTo(7);
  });

  it('formats the tooltip text', () => {
    const b = scoreBreakdown({ likes_count: 3, comments_count: 2, created_at: NOW - 3 * 3600 }, NOW);
    expect(formatBreakdown(b)).toBe('(2·3 + 3·2) / (1+√3.0h) = 4.39');
  });
});

describe('initials', () => {
  it.each([
    ['maya', 'MA'],
    ['ada_lovelace', 'AL'],
    ['smoke_a_123', 'SA'],
    ['x9', 'X'],
    ['42', '42'],
  ])('%s -> %s', (name, expected) => {
    expect(initials(name)).toBe(expected);
  });
});

describe('misc', () => {
  it('userHue is stable and in range', () => {
    expect(userHue(1)).toBe(userHue(1));
    for (let id = 1; id < 50; id++) {
      expect(userHue(id)).toBeGreaterThanOrEqual(0);
      expect(userHue(id)).toBeLessThan(360);
    }
  });

  it('charCount counts code points, not UTF-16 units', () => {
    expect(charCount('hello')).toBe(5);
    expect(charCount('🚀🚀')).toBe(2);
  });
});
