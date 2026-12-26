import { type FormEvent, useEffect, useRef, useState } from 'react';

import type { HealthState } from '../hooks/useHealth';
import type { Theme } from '../hooks/useTheme';
import { MoonIcon, SunIcon } from './Icons';

interface HeaderProps {
  health: HealthState;
  /** Wipes and reloads demo data (dev mode only). Resolves to an error message or null. */
  onSeed: () => Promise<string | null>;
  theme: Theme;
  onToggleTheme: () => void;
  /** Resolves to an error message, or null on success. */
  onCreateUser: (username: string) => Promise<string | null>;
}

const USERNAME_RE = /^[A-Za-z0-9_]{3,32}$/;

const healthLabel: Record<HealthState['status'], string> = {
  checking: 'Checking API…',
  up: 'API and database healthy',
  down: 'API unreachable',
};

export default function Header({ health, onSeed, theme, onToggleTheme, onCreateUser }: HeaderProps) {
  const [open, setOpen] = useState(false);
  const [seedArmed, setSeedArmed] = useState(false);
  const [seeding, setSeeding] = useState(false);
  const [name, setName] = useState('');
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState<string | null>(null);
  const inputRef = useRef<HTMLInputElement>(null);

  useEffect(() => {
    if (open) inputRef.current?.focus();
  }, [open]);

  // Seeding wipes the database, so it takes two clicks; the second must come within 4s.
  useEffect(() => {
    if (!seedArmed) return;
    const t = window.setTimeout(() => setSeedArmed(false), 4000);
    return () => window.clearTimeout(t);
  }, [seedArmed]);

  const seed = async () => {
    if (!seedArmed) {
      setSeedArmed(true);
      return;
    }
    setSeedArmed(false);
    setSeeding(true);
    await onSeed();
    setSeeding(false);
  };

  const close = () => {
    setOpen(false);
    setName('');
    setError(null);
  };

  const submit = async (e: FormEvent) => {
    e.preventDefault();
    const username = name.trim();
    if (!USERNAME_RE.test(username)) {
      setError('3–32 letters, digits or underscores');
      return;
    }
    setBusy(true);
    const err = await onCreateUser(username);
    setBusy(false);
    if (err) setError(err);
    else close();
  };

  return (
    <header className="header">
      <div className="header-row">
        <div className="brand">
          <span className="wordmark">FeedRank</span>
          <span
            className={`health-dot health-${health.status}`}
            role="status"
            aria-label={healthLabel[health.status]}
            title={healthLabel[health.status]}
          />
        </div>

        <div className="header-actions">
          {health.devMode && (
            <button
              type="button"
              className={`text-button muted seed${seedArmed ? ' is-armed' : ''}`}
              onClick={seed}
              disabled={seeding}
              title="Dev only: wipe the database and load demo data"
            >
              {seeding ? 'Seeding…' : seedArmed ? 'Wipe & seed?' : 'Seed demo'}
            </button>
          )}
          <button
            type="button"
            className="icon-button"
            onClick={onToggleTheme}
            aria-label={theme === 'light' ? 'Switch to dark theme' : 'Switch to light theme'}
            title={theme === 'light' ? 'Forest Terminal' : 'Warm Editorial'}
          >
            {theme === 'light' ? <MoonIcon /> : <SunIcon />}
          </button>
          <button
            type="button"
            className="text-button"
            onClick={() => (open ? close() : setOpen(true))}
            aria-expanded={open}
          >
            + New user
          </button>
        </div>
      </div>

      {open && (
        <form className="new-user" onSubmit={submit}>
          <input
            ref={inputRef}
            className="line-input"
            value={name}
            onChange={(e) => {
              setName(e.target.value);
              setError(null);
            }}
            onKeyDown={(e) => e.key === 'Escape' && close()}
            placeholder="username"
            aria-label="New username"
            maxLength={32}
            autoComplete="off"
            spellCheck={false}
          />
          <button type="submit" className="pill-button" disabled={busy || name.trim() === ''}>
            {busy ? 'Creating…' : 'Create'}
          </button>
          <button type="button" className="text-button muted" onClick={close}>
            Cancel
          </button>
          {error && (
            <p className="field-error" role="alert">
              {error}
            </p>
          )}
        </form>
      )}
    </header>
  );
}
