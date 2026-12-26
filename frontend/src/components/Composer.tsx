import { type FormEvent, useState } from 'react';

import type { User } from '../api/types';
import { charCount } from '../lib/format';

const MAX_CHARS = 500; // matches validation::kPostMax in the backend

interface ComposerProps {
  author: User | null;
  /** Resolves to true when the post was created. */
  onSubmit: (content: string) => Promise<boolean>;
}

/** Borderless composer: bottom hairline only, pill Post button. Ctrl/⌘+Enter posts. */
export default function Composer({ author, onSubmit }: ComposerProps) {
  const [text, setText] = useState('');
  const [busy, setBusy] = useState(false);

  const count = charCount(text.trim());
  const over = count > MAX_CHARS;
  const disabled = !author || busy || count === 0 || over;

  const submit = async (e?: FormEvent) => {
    e?.preventDefault();
    if (disabled) return;
    setBusy(true);
    const ok = await onSubmit(text.trim());
    setBusy(false);
    if (ok) setText('');
  };

  return (
    <form className="composer" onSubmit={submit}>
      <textarea
        className="composer-input"
        value={text}
        onChange={(e) => setText(e.target.value)}
        onKeyDown={(e) => {
          if (e.key === 'Enter' && (e.ctrlKey || e.metaKey)) void submit();
        }}
        placeholder={author ? `What's new, @${author.username}?` : 'Create or pick a user to post'}
        aria-label="New post"
        rows={2}
        disabled={!author}
      />
      <div className="composer-footer">
        <span className={`mono counter${over ? ' is-over' : ''}`} aria-live="polite">
          {count}/{MAX_CHARS}
        </span>
        <button type="submit" className="pill-button" disabled={disabled}>
          {busy ? 'Posting…' : 'Post'}
        </button>
      </div>
    </form>
  );
}
