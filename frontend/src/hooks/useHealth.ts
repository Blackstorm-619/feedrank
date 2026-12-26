import { useEffect, useState } from 'react';

import { api } from '../api/client';

export interface HealthState {
  status: 'checking' | 'up' | 'down';
  devMode: boolean;
}

const POLL_MS = 15_000;

/** Polls GET /health so the header dot reflects backend and database reachability. */
export function useHealth(): HealthState {
  const [state, setState] = useState<HealthState>({ status: 'checking', devMode: false });

  useEffect(() => {
    let cancelled = false;
    const controller = new AbortController();

    const check = () => {
      api
        .health(controller.signal)
        .then((h) => {
          if (!cancelled) setState({ status: h.db === 'ok' ? 'up' : 'down', devMode: Boolean(h.dev_mode) });
        })
        .catch(() => {
          if (!cancelled) setState((s) => ({ ...s, status: 'down' }));
        });
    };

    check();
    const timer = window.setInterval(check, POLL_MS);
    return () => {
      cancelled = true;
      controller.abort();
      window.clearInterval(timer);
    };
  }, []);

  return state;
}
