import type { CSSProperties } from 'react';

import type { User } from '../api/types';
import { initials, userHue } from '../lib/format';

interface UsersStripProps {
  users: User[];
  actingId: number | null;
  filterId: number | null;
  onSelect: (id: number) => void;
  onFilter: (id: number | null) => void;
}

/**
 * Stories-style row of avatar rings. Clicking a ring switches the "acting as" user;
 * the chips below narrow the feed to one user's posts (a lightweight profile view).
 */
export default function UsersStrip({ users, actingId, filterId, onSelect, onFilter }: UsersStripProps) {
  const acting = users.find((u) => u.id === actingId) ?? null;
  const filtered = users.find((u) => u.id === filterId) ?? null;

  return (
    <section className="users" aria-label="Users">
      <ul className="avatar-row">
        {users.map((user) => {
          const active = user.id === actingId;
          return (
            <li key={user.id}>
              <button
                type="button"
                className={`avatar${active ? ' is-active' : ''}`}
                style={{ '--hue': userHue(user.id) } as CSSProperties}
                onClick={() => onSelect(user.id)}
                aria-pressed={active}
                aria-label={`Act as @${user.username}`}
                title={`Act as @${user.username}`}
              >
                <span className="avatar-ring">
                  <span className="avatar-face">{initials(user.username)}</span>
                </span>
                <span className="avatar-name">{user.username}</span>
              </button>
            </li>
          );
        })}
      </ul>

      <div className="chips" role="group" aria-label="Filter feed">
        <span className="chips-label">
          Acting as <strong>{acting ? `@${acting.username}` : 'nobody'}</strong>
        </span>
        <button
          type="button"
          className={`chip${filterId === null ? ' is-active' : ''}`}
          onClick={() => onFilter(null)}
          aria-pressed={filterId === null}
        >
          All
        </button>
        {acting && (
          <button
            type="button"
            className={`chip${filterId === acting.id ? ' is-active' : ''}`}
            onClick={() => onFilter(filterId === acting.id ? null : acting.id)}
            aria-pressed={filterId === acting.id}
          >
            @{acting.username}'s posts
          </button>
        )}
        {filtered && filtered.id !== actingId && (
          <button
            type="button"
            className="chip is-active"
            onClick={() => onFilter(null)}
            aria-label={`Clear filter for @${filtered.username}`}
          >
            @{filtered.username}'s posts ×
          </button>
        )}
      </div>
    </section>
  );
}
