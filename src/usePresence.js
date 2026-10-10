import { useEffect, useState } from 'react';

// Keep dismissed UI in the tree long enough to finish its CSS exit animation.
// Reopening cancels the timer, and reduced motion removes it immediately.
export function usePresence(value, reducedMotion = false, duration = 320) {
  const [retained, setRetained] = useState(value);
  useEffect(() => {
    if (value) {
      if (retained !== value) setRetained(value);
      return;
    }
    if (!retained) return;
    const timer = window.setTimeout(() => setRetained(null), reducedMotion ? 0 : duration);
    return () => window.clearTimeout(timer);
  }, [value, retained, reducedMotion, duration]);
  return { value: value || retained, exiting: !value && Boolean(retained) };
}

export function useSystemReducedMotion() {
  const [reduced, setReduced] = useState(() => window.matchMedia('(prefers-reduced-motion: reduce)').matches);
  useEffect(() => {
    const query = window.matchMedia('(prefers-reduced-motion: reduce)');
    const update = () => setReduced(query.matches);
    query.addEventListener('change', update);
    return () => query.removeEventListener('change', update);
  }, []);
  return reduced;
}
