import { type RefObject, useLayoutEffect, useRef } from 'react';

import { type Positions, computeShifts } from '../lib/flip';

const DURATION_MS = 560;
const EASING = 'cubic-bezier(0.2, 0.8, 0.2, 1)';

function measure(container: HTMLElement): Map<string, number> {
  const positions = new Map<string, number>();
  for (const node of container.querySelectorAll<HTMLElement>('[data-flip-id]')) {
    // offsetTop ignores CSS transforms, so in-flight animations don't skew it.
    positions.set(node.dataset.flipId!, node.offsetTop);
  }
  return positions;
}

/**
 * Animates children marked with data-flip-id from their previous position to their
 * new one after every re-render (FLIP). Rows that rise are raised above rows that
 * fall and get a brief "pop" on their rank numeral.
 *
 * `scope` identifies the list being shown (e.g. the active filter): when it changes,
 * positions are re-baselined instead of animated, so switching views never slides.
 */
export function useFlip(container: RefObject<HTMLElement | null>, scope: unknown): void {
  const previous = useRef<Positions | null>(null);
  const previousScope = useRef<unknown>(scope);

  useLayoutEffect(() => {
    const el = container.current;
    if (!el) return;
    const next = measure(el);
    const reduceMotion = window.matchMedia('(prefers-reduced-motion: reduce)').matches;

    if (previous.current && previousScope.current === scope && !reduceMotion) {
      for (const [id, dy] of computeShifts(previous.current, next)) {
        const node = el.querySelector<HTMLElement>(`[data-flip-id="${CSS.escape(id)}"]`);
        if (!node || typeof node.animate !== 'function') continue;

        const rising = dy > 0;
        node.style.zIndex = rising ? '2' : '1';
        const anim = node.animate([{ transform: `translateY(${dy}px)` }, { transform: 'translateY(0)' }], {
          duration: DURATION_MS,
          easing: EASING,
        });
        anim.onfinish = anim.oncancel = () => {
          node.style.zIndex = '';
        };

        if (rising) {
          node.querySelector('.rank')?.animate(
            [{ transform: 'scale(1)' }, { transform: 'scale(1.18)' }, { transform: 'scale(1)' }],
            { duration: DURATION_MS, easing: 'ease-out', delay: DURATION_MS * 0.5 },
          );
        }
      }
    }

    previous.current = next;
    previousScope.current = scope;
  });
}
