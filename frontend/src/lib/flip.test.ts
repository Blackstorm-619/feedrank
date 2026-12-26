import { describe, expect, it } from 'vitest';

import { computeShifts } from './flip';

const pos = (entries: Array<[string, number]>) => new Map(entries);

describe('computeShifts', () => {
  it('returns old minus new for rows that moved', () => {
    const before = pos([
      ['a', 0],
      ['b', 100],
      ['c', 200],
    ]);
    const after = pos([
      ['c', 0],
      ['a', 100],
      ['b', 200],
    ]);
    const shifts = computeShifts(before, after);
    expect(shifts.get('c')).toBe(200); // moved up: starts 200px lower
    expect(shifts.get('a')).toBe(-100); // moved down: starts 100px higher
    expect(shifts.get('b')).toBe(-100);
  });

  it('skips new, removed and unmoved rows', () => {
    const before = pos([
      ['a', 0],
      ['gone', 100],
    ]);
    const after = pos([
      ['a', 0],
      ['new', 100],
    ]);
    expect(computeShifts(before, after).size).toBe(0);
  });

  it('ignores sub-pixel jitter', () => {
    expect(computeShifts(pos([['a', 10]]), pos([['a', 10.4]])).size).toBe(0);
  });
});
