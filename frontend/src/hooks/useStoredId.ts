import { useCallback, useState } from 'react';

import { readStorage, writeStorage } from '../lib/storage';

function parseId(raw: string | null): number | null {
  const n = raw === null ? NaN : Number(raw);
  return Number.isInteger(n) && n > 0 ? n : null;
}

/** A positive integer id persisted in localStorage (e.g. the "acting as" user). */
export function useStoredId(key: string): [number | null, (id: number | null) => void] {
  const [id, setId] = useState<number | null>(() => parseId(readStorage(key)));

  const update = useCallback(
    (next: number | null) => {
      setId(next);
      writeStorage(key, next === null ? null : String(next));
    },
    [key],
  );

  return [id, update];
}
