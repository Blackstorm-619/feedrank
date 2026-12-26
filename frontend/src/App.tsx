import { useEffect, useState } from 'react';

import { ApiError, api } from './api/client';
import type { Health } from './api/types';

type Connection =
  | { state: 'checking' }
  | { state: 'up'; health: Health; users: number; posts: number }
  | { state: 'down'; message: string };

/**
 * M6 placeholder: proves the dev proxy and typed client work end to end.
 * Replaced by the ranked feed screen in M7.
 */
export default function App() {
  const [conn, setConn] = useState<Connection>({ state: 'checking' });

  useEffect(() => {
    const controller = new AbortController();
    const { signal } = controller;

    Promise.all([api.health(signal), api.listUsers(signal), api.feed({ limit: 100, signal })])
      .then(([health, users, feed]) => setConn({ state: 'up', health, users: users.length, posts: feed.length }))
      .catch((err: unknown) => {
        if (signal.aborted) return;
        const message = err instanceof ApiError ? err.message : 'Unexpected error';
        setConn({ state: 'down', message });
      });

    return () => controller.abort();
  }, []);

  return (
    <main className="shell">
      <h1>FeedRank</h1>
      <p className="muted">Social feed ranked by a bounded max-heap in C++.</p>

      <section className="card" aria-live="polite">
        {conn.state === 'checking' && <p>Connecting to the API…</p>}
        {conn.state === 'up' && (
          <p>
            <span className="dot dot-up" aria-hidden="true" /> API connected · {conn.users} users ·{' '}
            {conn.posts} posts{conn.health.dev_mode ? ' · dev mode' : ''}
          </p>
        )}
        {conn.state === 'down' && (
          <p>
            <span className="dot dot-down" aria-hidden="true" /> API unavailable: {conn.message}
          </p>
        )}
      </section>
    </main>
  );
}
