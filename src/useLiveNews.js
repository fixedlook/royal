import { useState, useEffect, useCallback, useRef } from 'react';

// Polls the server-side live wire (Netlify function). On any failure
// (dev server without functions, offline, bad payload) the app silently
// stays on the labeled demo fixtures.
const POLL_MS = 20_000;
const WIRE_URL = '/.netlify/functions/news';

const ET = new Intl.DateTimeFormat('en-US', { timeZone: 'America/New_York', hour: '2-digit', minute: '2-digit', hour12: false });

function toLiveStory(item) {
  const ts = Date.parse(item.ts);
  const ageMin = Math.max(0, Math.round((Date.now() - ts) / 60_000));
  return {
    ...item,
    live: true,
    id: item.id,
    age: ageMin,
    timeET: Number.isFinite(ts) ? ET.format(ts) : '',
    sentiment: undefined, confidence: undefined, trap: undefined,
    summary: undefined,
    category: item.lane,
    source: item.source,
    tickers: [],
  };
}

function valid(payload) {
  return payload && Array.isArray(payload.items) && payload.items.every((i) => i && typeof i.title === 'string' && typeof i.url === 'string' && !Number.isNaN(Date.parse(i.ts)));
}

export function useLiveNews() {
  const [state, setState] = useState({ status: 'idle', items: [], lanes: [], generatedAt: null, lastPoll: null });
  const inFlight = useRef(false);

  const refresh = useCallback(async () => {
    if (inFlight.current || typeof fetch !== 'function') return state.status === 'ok' ? state : null;
    inFlight.current = true;
    let next = null;
    try {
      const res = await fetch(WIRE_URL, { headers: { accept: 'application/json' }, cache: 'no-store' });
      const type = res.headers.get('content-type') || '';
      if (!res.ok || !type.includes('json')) throw new Error(`wire unavailable (${res.status})`);
      const payload = await res.json();
      if (!valid(payload)) throw new Error('wire payload failed shape check');
      next = {
        status: payload.items.length > 0 ? 'ok' : 'empty',
        items: payload.items.map(toLiveStory),
        lanes: payload.meta?.lanes ?? [],
        generatedAt: payload.meta?.generated_at ?? null,
        lastPoll: Date.now(),
      };
    } catch {
      next = null;
      setState((s) => ({ ...s, status: s.status === 'ok' ? 'ok' : 'unavailable' }));
    }
    if (next) setState(next);
    inFlight.current = false;
    return next;
  }, [state.status]);

  useEffect(() => {
    refresh();
    const timer = setInterval(() => { if (document.visibilityState === 'visible') refresh(); }, POLL_MS);
    const onVis = () => { if (document.visibilityState === 'visible') refresh(); };
    document.addEventListener('visibilitychange', onVis);
    return () => { clearInterval(timer); document.removeEventListener('visibilitychange', onVis); };
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, []);

  return { ...state, refresh, live: state.status === 'ok' && state.items.length > 0 };
}
