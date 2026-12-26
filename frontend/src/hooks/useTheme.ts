import { useCallback, useEffect, useState } from 'react';

import { readStorage, writeStorage } from '../lib/storage';

export type Theme = 'light' | 'dark';

/** Must match the key read by the inline script in index.html (prevents a flash on load). */
export const THEME_KEY = 'feedrank.theme';

const initialTheme = (): Theme => (readStorage(THEME_KEY) === 'dark' ? 'dark' : 'light');

/** Light ("Warm Editorial") by default; dark ("Forest Terminal") when chosen. Persisted. */
export function useTheme() {
  const [theme, setTheme] = useState<Theme>(initialTheme);

  useEffect(() => {
    document.documentElement.dataset.theme = theme;
    writeStorage(THEME_KEY, theme);
  }, [theme]);

  const toggleTheme = useCallback(() => setTheme((t) => (t === 'light' ? 'dark' : 'light')), []);
  return { theme, toggleTheme };
}
