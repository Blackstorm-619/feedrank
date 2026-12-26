// FLIP ("First, Last, Invert, Play") math, kept pure so it is unit-testable.

/** id -> vertical offset (px) of each row. */
export type Positions = ReadonlyMap<string, number>;

/**
 * For every row present in both layouts that moved, the offset to start from
 * (old - new): animating translateY(offset) -> 0 makes it slide into place.
 * Rows that are new, gone, or unmoved are omitted.
 */
export function computeShifts(before: Positions, after: Positions, minPx = 1): Map<string, number> {
  const shifts = new Map<string, number>();
  for (const [id, top] of after) {
    const old = before.get(id);
    if (old === undefined) continue;
    const dy = old - top;
    if (Math.abs(dy) >= minPx) shifts.set(id, dy);
  }
  return shifts;
}
