import React, { useState, useEffect, useRef, useCallback, useMemo } from 'react';
import {
  Activity, ArrowUpRight, ArrowDownRight, ArrowRight, Bell, Bookmark, CalendarDays,
  Check, ChevronDown, ChevronRight, Clock3, Command, ExternalLink, FlaskConical,
  Info, Layers3, Menu, Minus, Radio, RefreshCw, Search, Settings2, ShieldCheck,
  ShieldAlert, SlidersHorizontal, Sparkles, Target, Trash2, TrendingUp, TrendingDown, X, Zap,
  BookOpen, Plus, CircleHelp, CheckCheck,
} from 'lucide-react';
import { stories, calendarEvents, chartPaths } from './data.js';
import Home from './Home.jsx';
import { usePresence, useSystemReducedMotion } from './usePresence.js';
import { useLiveNews } from './useLiveNews.js';

const DEFAULT_BOOKMARKS = ['inflation', 'chips', 'options'];
const riskLevel = (score) => score < 40 ? 'low' : score < 60 ? 'medium' : 'high';
const pretty = (text) => text.charAt(0).toUpperCase() + text.slice(1);
const liveInitials = (name) => name.replace(/[^A-Za-z ]+/g, ' ').split(' ').filter(Boolean).slice(0, 2).map(w => w[0]).join('').toUpperCase();

function useStoredState(key, initial) {
  const [value, setValue] = useState(() => {
    try { const saved = localStorage.getItem(key); return saved ? JSON.parse(saved) : initial; }
    catch { return initial; }
  });
  useEffect(() => { try { localStorage.setItem(key, JSON.stringify(value)); } catch {} }, [key, value]);
  return [value, setValue];
}

function useDialogFocus(active, ref) {
  useEffect(() => {
    if (!active || !ref.current) return;
    const previous = document.activeElement;
    const element = ref.current;
    const select = () => [...element.querySelectorAll('button:not(:disabled), input, select, textarea, [tabindex="0"]')].filter(el => el.offsetParent !== null);
    select()[0]?.focus();
    const trap = (event) => {
      if (event.key !== 'Tab') return;
      const items = select();
      if (!items.length) return;
      if (event.shiftKey && document.activeElement === items[0]) { event.preventDefault(); items.at(-1).focus(); }
      else if (!event.shiftKey && document.activeElement === items.at(-1)) { event.preventDefault(); items[0].focus(); }
    };
    element.addEventListener('keydown', trap);
    return () => { element.removeEventListener('keydown', trap); if (previous?.isConnected) previous.focus(); };
  }, [active, ref]);
}

function useEscapeDismiss(active, dismiss) {
  useEffect(() => {
    if (!active) return;
    const handle = event => { if (event.key === 'Escape') dismiss(); };
    window.addEventListener('keydown', handle);
    return () => window.removeEventListener('keydown', handle);
  }, [active, dismiss]);
}

// Decorative interpolation of a fixed fixture, not a news/scoring calculation.
function AnimatedNumber({ value, disabled = false, duration = 1150 }) {
  const [display, setDisplay] = useState(disabled ? value : 0);
  useEffect(() => {
    if (disabled || window.matchMedia('(prefers-reduced-motion: reduce)').matches) {
      setDisplay(value);
      return;
    }
    let frame;
    let start;
    setDisplay(0);
    const tick = time => {
      if (start === undefined) start = time;
      const progress = Math.min((time - start) / duration, 1);
      const eased = 1 - Math.pow(1 - progress, 3);
      setDisplay(Math.round(value * eased));
      if (progress < 1) frame = requestAnimationFrame(tick);
    };
    frame = requestAnimationFrame(tick);
    return () => cancelAnimationFrame(frame);
  }, [value, disabled, duration]);
  return display;
}

function BrandMark({ size = 27 }) {
  return <svg width={size} height={size} viewBox="0 0 32 32" fill="none" aria-hidden="true"><path className="brand-wave" pathLength="1" d="M2 17h6l4-10 7 19 5-13h6" stroke="currentColor" strokeWidth="2.7" strokeLinecap="round" strokeLinejoin="round" /></svg>;
}

function DiscordMark({ size = 14 }) {
  return <svg width={size} height={size} viewBox="0 0 24 24" fill="currentColor" aria-hidden="true"><path d="M20.317 4.37a19.79 19.79 0 0 0-4.885-1.515.074.074 0 0 0-.079.037c-.21.375-.444.865-.608 1.25a18.27 18.27 0 0 0-5.487 0 12.64 12.64 0 0 0-.617-1.25.077.077 0 0 0-.079-.037A19.736 19.736 0 0 0 3.677 4.37a.07.07 0 0 0-.032.027C.533 9.046-.32 13.58.098 18.058a.082.082 0 0 0 .031.056 19.9 19.9 0 0 0 5.993 3.03.078.078 0 0 0 .084-.028 14.09 14.09 0 0 0 1.226-1.994.076.076 0 0 0-.041-.106 13.11 13.11 0 0 1-1.872-.892.077.077 0 0 1-.008-.128c.126-.094.252-.192.372-.292a.074.074 0 0 1 .077-.01c3.928 1.793 8.18 1.793 12.062 0a.074.074 0 0 1 .078.01c.12.098.246.198.373.292a.077.077 0 0 1-.006.127 12.3 12.3 0 0 1-1.873.892.077.077 0 0 0-.041.106c.36.699.772 1.363 1.225 1.993a.076.076 0 0 0 .084.029 19.84 19.84 0 0 0 6.002-3.03.077.077 0 0 0 .032-.054c.5-5.177-.838-9.674-3.549-13.66a.061.061 0 0 0-.031-.03ZM8.02 15.331c-1.183 0-2.157-1.085-2.157-2.419 0-1.333.955-2.419 2.157-2.419 1.21 0 2.176 1.096 2.157 2.42 0 1.333-.956 2.418-2.157 2.418Zm7.975 0c-1.183 0-2.157-1.085-2.157-2.419 0-1.333.955-2.419 2.157-2.419 1.21 0 2.176 1.096 2.157 2.42 0 1.333-.946 2.418-2.157 2.418Z" /></svg>;
}

function IconButton({ children, label, onClick, className = '', ...rest }) {
  return <button type="button" className={`icon-button ${className}`} aria-label={label} title={label} onClick={onClick} {...rest}>{children}</button>;
}

function SignalBadge({ sentiment, small = false }) {
  const Icon = sentiment === 'bullish' ? ArrowUpRight : sentiment === 'bearish' ? ArrowDownRight : Minus;
  return <span className={`signal-badge ${sentiment} ${small ? 'small' : ''}`}><Icon size={small ? 12 : 14} strokeWidth={2} />{pretty(sentiment)}</span>;
}

function Impact({ value }) {
  return <span className={`impact ${value}`} title={`${pretty(value)} potential market impact (demo)`}><span className="impact-bars"><i /><i /><i /></span>{pretty(value)} impact</span>;
}

function Switch({ checked, onChange, label }) {
  return <button className={`switch ${checked ? 'on' : ''}`} type="button" role="switch" aria-checked={checked} aria-label={label} onClick={() => onChange(!checked)}><span /></button>;
}

function Sidebar({ view, navigate, savedCount, alertCount, mobileOpen, mobilePresent, exiting, closeMobile, openModal, motionReduced }) {
  const sidebarRef = useRef(null);
  useDialogFocus(mobileOpen, sidebarRef);
  const [marketOpen, setMarketOpen] = useState(false);
  const marketLayer = usePresence(marketOpen, motionReduced, 180);
  useEscapeDismiss(marketOpen, () => setMarketOpen(false));
  const nav = [
    { id: 'home', label: 'Home', icon: Sparkles },
    { id: 'radar', label: 'News radar', icon: Radio },
    { id: 'watchlist', label: 'Watchlist', icon: Bookmark, count: savedCount },
    { id: 'calendar', label: 'Economic calendar', icon: CalendarDays },
    { id: 'alerts', label: 'Signal alerts', icon: Bell, count: alertCount },
  ];
  return <>
    {mobilePresent && <button className={`mobile-scrim ${exiting ? 'is-exiting' : ''}`} aria-label="Close navigation" onClick={closeMobile} />}
    <aside ref={sidebarRef} inert={exiting ? true : undefined} className={`sidebar ${mobilePresent ? 'mobile-open' : ''} ${exiting ? 'is-exiting' : ''}`}>
      <button className="brand" onClick={() => navigate('home')} aria-label="Royal home"><span className="brand-mark"><BrandMark /></span><span className="brand-name">royal<span className="brand-dot">.</span></span></button>
      <div className="market-picker-wrap">
        <button className="market-picker" onClick={() => setMarketOpen(!marketOpen)} aria-expanded={marketOpen} aria-label="Select market"><span className="market-symbol">NQ</span><span className="market-picker-text"><strong>Nasdaq 100</strong><span>Futures intelligence</span></span><ChevronDown size={13} /></button>
        {marketLayer.value && <><button className="popover-scrim" aria-label="Close market selector" onClick={() => setMarketOpen(false)} /><div className={`market-popover popover ${marketLayer.exiting ? 'is-exiting' : ''}`}><span className="eyebrow">YOUR MARKETS</span><button onClick={() => setMarketOpen(false)}><span><b>NQ</b> Nasdaq 100</span><Check size={14} /></button><button disabled><span><b>ES</b> S&P 500</span><span className="soon">Soon</span></button><button disabled><span><b>YM</b> Dow Jones</span><span className="soon">Soon</span></button></div></>}
      </div>
      <div className="nav-section-label">WORKSPACE</div>
      <nav className="main-nav" aria-label="Main navigation">{nav.map(({ id, label, icon: Icon, count }) => <button key={id} className={`nav-item ${view === id ? 'active' : ''}`} onClick={() => navigate(id)} aria-current={view === id ? 'page' : undefined} title={label}><Icon size={18} strokeWidth={1.7} /><span>{label}</span>{count > 0 && <span className="nav-count">{count}</span>}{view === id && <i className="nav-active-dot" />}</button>)}</nav>
      <div className="sidebar-bottom">
        <nav className="secondary-nav" aria-label="Workspace tools"><button className="nav-item" onClick={() => openModal('settings')} title="Display settings"><Settings2 size={18} strokeWidth={1.6} /><span>Display settings</span></button><button className="nav-item" onClick={() => openModal('guide')} title="Quick guide"><CircleHelp size={18} strokeWidth={1.6} /><span>Quick guide</span><ArrowUpRight size={13} className="nav-end" /></button></nav>
        <button className="workspace-status" onClick={() => openModal('demo')}><span className="workspace-icon"><Layers3 size={17} /></span><span><strong>Preview workspace</strong><small><i />Live data not connected</small></span><ChevronRight size={13} /></button>
        <div className="sidebar-footer"><span>ROYAL INTELLIGENCE</span><span>v0.1</span></div>
      </div>
    </aside>
  </>;
}

function Topbar({ view, savedCount, searchRef, setMobileOpen, openModal, alerts, navigate, motionReduced }) {
  const [notificationsOpen, setNotificationsOpen] = useState(false);
  const notificationLayer = usePresence(notificationsOpen, motionReduced, 180);
  useEscapeDismiss(notificationsOpen, () => setNotificationsOpen(false));
  const nav = [
    { id: 'home', label: 'Home' },
    { id: 'radar', label: 'News radar' },
    { id: 'watchlist', label: 'Watchlist', count: savedCount },
    { id: 'calendar', label: 'Calendar', accessible: 'Economic calendar' },
    { id: 'alerts', label: 'Alerts', accessible: 'Signal alerts', count: alerts.length },
  ];
  return <header className="topbar"><div className="topbar-inner">
    <IconButton className="mobile-menu" label="Open navigation" onClick={() => setMobileOpen(true)}><Menu size={20} /></IconButton>
    <button className="brand header-brand" onClick={() => navigate('home')} aria-label="Royal home"><span className="brand-mark"><BrandMark size={24} /></span><span className="brand-name">royal<span className="brand-dot">.</span></span></button>
    <nav className="site-nav" aria-label="Main navigation">{nav.map(({ id, label, accessible, count }) => <button key={id} className={view === id ? 'active' : ''} aria-label={accessible ? `${accessible}${count > 0 ? ` ${count}` : ''}` : undefined} aria-current={view === id ? 'page' : undefined} onClick={() => navigate(id)}>{label}{count > 0 && <span>{count}</span>}</button>)}</nav>
    <div className="topbar-right">
      <button className="demo-badge" onClick={() => openModal('demo')}><FlaskConical size={12} /><span>Demo mode</span></button>
      <IconButton className="header-guide" label="Quick guide" onClick={() => openModal('guide')}><CircleHelp size={18} strokeWidth={1.5} /></IconButton>
      <IconButton label="Display settings" onClick={() => openModal('settings')}><Settings2 size={18} strokeWidth={1.5} /></IconButton>
      <div className="notifications-wrap"><IconButton label="Notifications" className={notificationsOpen ? 'selected' : ''} onClick={() => setNotificationsOpen(!notificationsOpen)}><Bell size={18} strokeWidth={1.5} />{alerts.length > 0 && <i className="notification-dot" />}</IconButton>{notificationLayer.value && <><button className="popover-scrim" aria-label="Close notifications" onClick={() => setNotificationsOpen(false)} /><div className={`notification-popover popover ${notificationLayer.exiting ? 'is-exiting' : ''}`}><div className="popover-heading"><strong>Notifications</strong><span className="tiny-tag">PREVIEW</span></div><div className="notification-empty"><Bell size={23} /><strong>Quiet for now</strong><p>Live notifications aren’t connected. Your {alerts.length ? `${alerts.length} saved alert ${alerts.length === 1 ? 'rule is' : 'rules are'}` : 'alert rules will be'} ready for the next step.</p></div><button className="popover-footer" onClick={() => { navigate('alerts'); setNotificationsOpen(false); }}>Manage alert rules<ArrowRight size={14} /></button></div></>}</div>
      {view === 'home' ? <button className="header-launch" onClick={() => navigate('radar')}>Enter workspace<ArrowUpRight size={14} /></button> : <IconButton label="Search workspace" onClick={() => { navigate('radar'); requestAnimationFrame(() => searchRef.current?.focus()); }}><Search size={18} strokeWidth={1.5} /></IconButton>}
    </div>
  </div></header>;
}

function SearchField({ search, setSearch, searchRef }) {
  return <div className="global-search"><Search size={17} strokeWidth={1.7} /><input ref={searchRef} aria-label="Search news" value={search} onChange={event => setSearch(event.target.value)} placeholder="Search headlines, themes, tickers..." />{search ? <IconButton label="Clear search" onClick={() => setSearch('')}><X size={14} /></IconButton> : <kbd>/</kbd>}</div>;
}

function MarketSnapshot({ period, setPeriod }) {
  return <section className="market-snapshot" aria-label="Illustrative NQ market snapshot">
    <div className="quote-instrument"><span className="instrument-icon"><TrendingUp size={20} strokeWidth={1.6} /></span><div><strong>NQ1!</strong><span>NASDAQ 100 FUTURES</span></div></div>
    <div className="quote-price"><strong className="mono">21,428.75</strong><span className="quote-change"><ArrowUpRight size={13} />142.50 <span>(0.67%)</span></span></div>
    <div className="snapshot-chart">
      <svg viewBox="0 0 220 68" fill="none" preserveAspectRatio="none" aria-label="Illustrative upward NQ price trend">
        <defs>
          <linearGradient id="chartFill" x1="0" y1="0" x2="0" y2="1"><stop offset="0%" stopColor="#999999" stopOpacity=".19" /><stop offset="100%" stopColor="#c0c0c0" stopOpacity="0" /></linearGradient>
          <linearGradient id="graphiteLine" x1="0%" y1="0%" x2="100%" y2="0%"><stop offset="0%" stopColor="#bebebe" /><stop offset="45%" stopColor="#9f9f9f" /><stop offset="100%" stopColor="#797979" /></linearGradient>
          <filter id="chartGlow" x="-15%" y="-65%" width="140%" height="230%"><feGaussianBlur stdDeviation="1.35" result="glow" /><feMerge><feMergeNode in="glow" /><feMergeNode in="SourceGraphic" /></feMerge></filter>
        </defs>
        <path className="chart-fill" d={`${chartPaths[period]} L220 68 L0 68 Z`} fill="url(#chartFill)" />
        <path d="M0 55H220 M0 25H220" stroke="#dfdfdf" strokeDasharray="3 4" strokeWidth=".6" />
        <path key={period} className="price-line" pathLength="1" d={chartPaths[period]} stroke="url(#graphiteLine)" strokeWidth="1.7" strokeLinejoin="round" strokeLinecap="round" filter="url(#chartGlow)" />
        <path key={`${period}-current`} className="chart-particle" pathLength="1" d={chartPaths[period]} stroke="#9d9d9d" strokeWidth="2" strokeLinejoin="round" strokeLinecap="round" filter="url(#chartGlow)" aria-hidden="true" />
        <circle className="chart-ripple" cx="220" cy="6" r="4" fill="none" stroke="#4b4b4b" strokeWidth=".65" aria-hidden="true" />
        <circle className="chart-dot" cx="220" cy="6" r="2.2" fill="#8d8d8d" />
      </svg>
      <div className="chart-periods" aria-label="Sample chart timeframe">{['1H', '4H', '1D'].map(p => <button className={period === p ? 'active' : ''} key={p} onClick={() => setPeriod(p)} aria-pressed={period === p}>{p}</button>)}</div>
    </div>
    <div className="day-range"><span className="metric-label">SESSION RANGE</span><div className="range-values mono"><span>21,198.25</span><span>21,486.00</span></div><div className="range-track"><i /></div></div>
    <div className="session-time"><span className="metric-label">DEMO SESSION</span><strong className="mono">09:41 <span>ET</span></strong><span className="session-date">Oct 08, 2026</span></div>
  </section>;
}

function Overview({ openGuide, reduceMotion }) {
  return <div className="overview-grid">
    <section className="overview-card bias-card"><div className="overview-heading"><span>MARKET BIAS</span><IconButton label="About market bias" onClick={openGuide}><Info size={14} /></IconButton></div><div className="bias-body"><span className="bias-arrow"><ArrowUpRight size={28} strokeWidth={1.7} /></span><div><h2>Bullish</h2><span>Buyers have the edge</span></div><span className="conviction-tag">Risk-on</span></div><div className="sentiment-distribution"><i className="bullish-segment" /><i className="bearish-segment" /><i className="neutral-segment" /></div><div className="distribution-labels"><span><i className="green-dot" /><b>62%</b> Bullish</span><span><i className="red-dot" /><b>23%</b> Bearish</span><span><i className="gray-dot" /><b>15%</b> Neutral</span></div></section>
    <section className="overview-card confidence-card"><div className="overview-heading"><span>SIGNAL CONFIDENCE</span><IconButton label="About signal confidence" onClick={openGuide}><Info size={14} /></IconButton></div><div className="confidence-body"><div><div className="large-metric mono"><AnimatedNumber value={79} disabled={reduceMotion} /><span>%</span><span className="metric-tag green-text">HIGH</span></div><span className="metric-description">Strong directional agreement</span></div><div className="confidence-ring"><svg viewBox="0 0 66 66" aria-label="Illustrative confidence 79 percent"><circle cx="33" cy="33" r="27" fill="none" stroke="#ececec" strokeWidth="4" /><circle cx="33" cy="33" r="27" className="confidence-progress" fill="none" stroke="var(--graphite)" strokeWidth="4" strokeDasharray="134 170" transform="rotate(-90 33 33)" strokeLinecap="round" /></svg><Target size={19} strokeWidth={1.4} /></div></div><div className="overview-footnote"><Layers3 size={12} /><span>Across 8 illustrative news signals</span></div></section>
    <section className="overview-card trap-card"><div className="overview-heading"><span>TRAP RISK</span><IconButton label="About trap risk" onClick={openGuide}><Info size={14} /></IconButton></div><div className="trap-body"><div className="large-metric mono"><AnimatedNumber value={32} disabled={reduceMotion} /><span className="metric-denominator">/100</span></div><span className="risk-label low"><ShieldCheck size={13} />Low risk</span></div><div className="risk-scale"><span /><span /><span /><i style={{ left: '32%' }} /></div><div className="overview-footnote"><span>Watch for reversals near the open.</span></div></section>
  </div>;
}

function LiveStoryCard({ story, saved, toggleSave, open, index, compact }) {
  const ageLabel = story.age < 60 ? `${story.age}m ago` : story.age < 1440 ? `${Math.floor(story.age / 60)}h ago` : '1d+ ago';
  return <article className={`story-card live-story ${compact ? 'compact' : ''}`} style={{ '--card-delay': `${Math.min(index, 5) * 45}ms` }} onClick={() => open(story)}>
    <div className="story-top"><span className={`source-avatar live-avatar lane-${story.lane}`}>{liveInitials(story.source)}</span><span className="source-name">{story.source}</span><span className="meta-dot">·</span><time title={story.timeET ? `${story.timeET} ET` : undefined}>{ageLabel}</time><span className="category-tag">{story.lane}</span><div className="story-top-right"><span className="live-chip small"><i />LIVE</span><IconButton className={`save-button ${saved ? 'saved' : ''}`} label={saved ? 'Remove from watchlist' : 'Save to watchlist'} aria-pressed={saved} onClick={e => { e.stopPropagation(); toggleSave(story.id); }}><Bookmark size={15} fill={saved ? 'currentColor' : 'none'} strokeWidth={1.5} /></IconButton></div></div>
    <button className="story-title" onClick={e => { e.stopPropagation(); open(story); }}>{story.title}<ArrowUpRight className="story-open-icon" size={16} /></button>
    <div className="story-bottom"><span className="live-unscored"><Radio size={11} />Live wire</span><span className="live-unscored-note">Scores withheld until engine v1</span><span className="live-open-hint">Open source<ExternalLink size={11} /></span></div>
  </article>;
}

function StoryCard({ story, saved, toggleSave, open, index, compact }) {
  if (story.live) return <LiveStoryCard story={story} saved={saved} toggleSave={toggleSave} open={open} index={index} compact={compact} />;
  const RiskIcon = story.trap < 40 ? ShieldCheck : ShieldAlert;
  return <article className={`story-card ${story.sentiment}-story ${index === 0 && story.id === 'inflation' ? 'top-story' : ''} ${compact ? 'compact' : ''}`} style={{ '--card-delay': `${Math.min(index, 5) * 45}ms` }} onClick={() => open(story)}>
    <div className="story-top"><span className={`source-avatar source-${story.category.toLowerCase().replaceAll(' ', '-')}`}>{story.initials}</span><span className="source-name">{story.source}</span><span className="meta-dot">·</span><time>{story.age < 60 ? `${story.age}m ago` : '1h ago'}</time><span className="category-tag">{story.category}</span><div className="story-top-right">{story.id === 'inflation' && <span className="top-signal"><Sparkles size={10} />Top signal</span>}<IconButton className={`save-button ${saved ? 'saved' : ''}`} label={saved ? 'Remove from watchlist' : 'Save to watchlist'} aria-pressed={saved} onClick={e => { e.stopPropagation(); toggleSave(story.id); }}><Bookmark size={15} fill={saved ? 'currentColor' : 'none'} strokeWidth={1.5} /></IconButton></div></div>
    <button className="story-title" onClick={e => { e.stopPropagation(); open(story); }}>{story.title}<ArrowUpRight className="story-open-icon" size={16} /></button>
    {!compact && <p className="story-summary">{story.summary}</p>}
    <div className="story-bottom"><SignalBadge sentiment={story.sentiment} small /><span className="story-metric"><span>Confidence</span><b className="mono">{story.confidence}%</b><i className="mini-meter"><i style={{ width: `${story.confidence}%` }} /></i></span><span className={`story-metric trap-metric ${riskLevel(story.trap)}`}><RiskIcon size={12} /><span>Trap risk</span><b className="mono">{story.trap}<small>/100</small></b></span><Impact value={story.impact} /></div>
  </article>;
}

function FilterPopover({ filters, setFilters, close, exiting = false }) {
  const update = (key, value) => setFilters(f => ({ ...f, [key]: value }));
  return <><button className="popover-scrim" aria-label="Close filters" onClick={close} /><div className={`filter-popover popover ${exiting ? 'is-exiting' : ''}`}><div className="popover-heading"><strong>Fine-tune your feed</strong><IconButton label="Close filters" onClick={close}><X size={15} /></IconButton></div><label className="field-label">Category<select aria-label="Category" value={filters.category} onChange={e => update('category', e.target.value)}><option value="all">All categories</option>{[...new Set(stories.map(s => s.category))].map(c => <option key={c} value={c}>{c}</option>)}</select></label><label className="field-label">Source<select aria-label="Source" value={filters.source} onChange={e => update('source', e.target.value)}><option value="all">All sample sources</option>{[...new Set(stories.map(s => s.source))].map(c => <option key={c} value={c}>{c}</option>)}</select></label><label className="field-label">Market impact<select aria-label="Market impact" value={filters.impact} onChange={e => update('impact', e.target.value)}><option value="all">All impact levels</option><option value="high">High impact</option><option value="medium">Medium impact</option></select></label><div className="filter-switch"><div><strong>High trap risk only</strong><span>Score of 60 or above</span></div><Switch checked={filters.highTrap} onChange={v => update('highTrap', v)} label="Show only high trap risk stories" /></div><div className="filter-popover-bottom"><button className="text-button" onClick={() => setFilters({ category: 'all', source: 'all', impact: 'all', highTrap: false })}>Reset filters</button><button className="primary-button small-button" onClick={close}>Apply<Check size={13} /></button></div></div></>;
}

function NewsFeed({ items, baseItems, sentiment, setSentiment, sort, setSort, filters, setFilters, bookmarks, toggleSave, openStory, compact, search, clearFilters, isWatchlist, navigate, motionReduced }) {
  const [filterOpen, setFilterOpen] = useState(false);
  const filterLayer = usePresence(filterOpen, motionReduced, 180);
  useEscapeDismiss(filterOpen, () => setFilterOpen(false));
  const activeFilterCount = Number(filters.category !== 'all') + Number(filters.source !== 'all') + Number(filters.impact !== 'all') + Number(filters.highTrap);
  return <section className="news-feed"><div className="section-heading"><div><h2>{isWatchlist ? 'Saved intelligence' : 'Intelligence feed'}</h2><span className="story-count">{items.length} {items.length === 1 ? 'story' : 'stories'}</span></div><label className="sort-label"><span className="sr-only">Sort stories</span><select aria-label="Sort stories" value={sort} onChange={e => setSort(e.target.value)}><option value="newest">Newest first</option><option value="confidence">Highest confidence</option><option value="trap">Highest trap risk</option></select><ChevronDown size={12} /></label></div>
    <div className="feed-controls"><div className="sentiment-tabs" role="group" aria-label="Filter by sentiment">{['all', 'bullish', 'bearish', 'neutral'].map(tab => <button key={tab} data-sentiment={tab} className={sentiment === tab ? 'active' : ''} aria-pressed={sentiment === tab} onClick={() => setSentiment(tab)}>{tab === 'all' ? 'All news' : pretty(tab)}<span>{baseItems.filter(s => tab === 'all' || s.sentiment === tab).length}</span></button>)}</div><div className="filter-button-wrap"><button className={`filter-button ${activeFilterCount ? 'has-filters' : ''}`} onClick={() => setFilterOpen(!filterOpen)} aria-expanded={filterOpen}><SlidersHorizontal size={13} /><span>Filters</span>{activeFilterCount > 0 && <b>{activeFilterCount}</b>}</button>{filterLayer.value && <FilterPopover filters={filters} setFilters={setFilters} close={() => setFilterOpen(false)} exiting={filterLayer.exiting} />}</div></div>
    {(activeFilterCount > 0 || search) && <div className="active-filters"><span>{search ? `Results for “${search}”` : 'Custom filters applied'}</span><button onClick={clearFilters}>Clear all<X size={11} /></button></div>}
    <div className="story-list">{items.map((s, i) => <StoryCard key={s.id} story={s} index={i} saved={bookmarks.includes(s.id)} toggleSave={toggleSave} open={openStory} compact={compact} />)}{items.length === 0 && <div className="empty-state"><span className="empty-icon">{isWatchlist && baseItems.length === 0 ? <Bookmark size={26} /> : <Search size={26} />}</span><h3>{isWatchlist && baseItems.length === 0 ? 'A little less noise. A lot more focus.' : 'No stories match just yet.'}</h3><p>{isWatchlist && baseItems.length === 0 ? 'Save a story from the news radar to keep it here.' : 'Try another keyword or loosen your filters.'}</p><button className="secondary-button" onClick={() => isWatchlist && baseItems.length === 0 ? navigate('radar') : clearFilters()}>{isWatchlist && baseItems.length === 0 ? 'Explore news radar' : 'Reset filters'}<ArrowRight size={14} /></button></div>}</div>
    <div className="feed-footer"><span><FlaskConical size={12} />Sample headlines. Illustrative scores.</span><span>All caught up<CheckCheck size={13} /></span></div>
  </section>;
}

function LiveNewsFeed({ liveNews, search, bookmarks, toggleSave, openStory, compact, clearSearch }) {
  const [laneFilter, setLaneFilter] = useState('all');
  const okLanes = liveNews.lanes.filter(l => l.ok);
  const laneCounts = useMemo(() => liveNews.items.reduce((acc, s) => ({ ...acc, [s.lane]: (acc[s.lane] || 0) + 1 }), {}), [liveNews.items]);
  const laneNames = useMemo(() => ['all', ...new Set(liveNews.items.map(s => s.lane))], [liveNews.items]);
  const query = search.toLowerCase().trim();
  const items = liveNews.items.filter(s => (laneFilter === 'all' || s.lane === laneFilter) && (!query || `${s.title} ${s.source} ${s.lane}`.toLowerCase().includes(query)));
  const updatedAgo = liveNews.lastPoll ? Math.max(0, Math.round((Date.now() - liveNews.lastPoll) / 1000)) : null;
  return <section className="news-feed live-feed"><div className="section-heading"><div><h2>Intelligence feed <span className="live-chip"><i />LIVE</span></h2><span className="story-count">{items.length} headline{items.length === 1 ? '' : 's'}</span></div><span className="live-meta">{updatedAgo !== null ? `Updated ${updatedAgo < 5 ? 'just now' : `${updatedAgo}s ago`} · ` : ''}{okLanes.length}/{liveNews.lanes.length} sources online</span></div>
    <div className="feed-controls"><div className="sentiment-tabs" role="group" aria-label="Filter by source lane">{laneNames.map(l => <button key={l} className={laneFilter === l ? 'active' : ''} aria-pressed={laneFilter === l} onClick={() => setLaneFilter(l)}>{l === 'all' ? 'All sources' : l}<span>{l === 'all' ? liveNews.items.length : laneCounts[l] ?? 0}</span></button>)}</div></div>
    {search && <div className="active-filters"><span>{`Results for “${search}”`}</span><button onClick={clearSearch}>Clear all<X size={11} /></button></div>}
    <div className="story-list">{items.map((s, i) => <LiveStoryCard key={s.id} story={s} index={i} saved={bookmarks.includes(s.id)} toggleSave={toggleSave} open={openStory} compact={compact} />)}{items.length === 0 && <div className="empty-state"><span className="empty-icon"><Search size={26} /></span><h3>No live headlines match.</h3><p>Try another keyword or switch the source lane.</p><button className="secondary-button" onClick={() => setLaneFilter('all')}>Show all sources<ArrowRight size={14} /></button></div>}</div>
    <div className="feed-footer"><span><Radio size={12} />Real headlines from verified sources.</span><span>Scores arrive with engine v1<CheckCheck size={13} /></span></div>
  </section>;
}

function ContextRail({ navigate, openGuide }) {
  return <aside className="context-rail" aria-label="Session context">
    <section className="context-card catalyst-card"><div className="context-heading"><h3><CalendarDays size={15} />Session catalysts</h3><span className="tiny-tag">ET</span></div><div className="context-subheading">THU, OCT 08 <span>DEMO SCHEDULE</span></div><div className="catalyst-list">{calendarEvents['08'].map((e, i) => <button className="catalyst-item" key={e.id} onClick={() => navigate('calendar')}><span className="catalyst-time mono">{e.time}<span>{i < 2 ? 'Released' : 'Up next'}</span></span><span className="catalyst-info"><strong>{e.id === 'cpi' ? 'US CPI' : e.title}</strong><span><i className={e.impact} />{pretty(e.impact)} impact</span></span><ChevronRight size={12} /></button>)}</div><button className="card-link" onClick={() => navigate('calendar')}>View economic calendar<ArrowRight size={13} /></button></section>
    <section className="context-card driver-card"><div className="context-heading"><h3><Activity size={15} />What’s moving NQ</h3><Info size={13} className="muted-icon" /></div><span className="context-description">Share of today’s sample catalysts</span><div className="drivers"><div><span>Macro & rates<b className="mono">54%</b></span><i><i style={{ width: '54%' }} /></i></div><div><span>AI & semiconductors<b className="mono">32%</b></span><i><i style={{ width: '32%' }} /></i></div><div><span>Risk appetite<b className="mono">14%</b></span><i><i style={{ width: '14%' }} /></i></div></div><div className="driver-footer"><i className="green-dot" />Macro is leading the conversation</div></section>
    <button className="risk-note" onClick={openGuide}><ShieldAlert size={18} /><span><strong>Context before conviction.</strong><p>A strong headline can still be a trap. Check the source, timing, and price reaction.</p><span className="risk-note-link">How to read the signals<ArrowUpRight size={12} /></span></span></button>
  </aside>;
}

function CalendarView({ search, setSearch, showToast }) {
  const [day, setDay] = useState('08');
  const [impact, setImpact] = useState('all');
  const [expanded, setExpanded] = useState(null);
  const days = [['Mon', '05'], ['Tue', '06'], ['Wed', '07'], ['Thu', '08'], ['Fri', '09']];
  const dayEvents = calendarEvents[day];
  const events = dayEvents.filter(e => (impact === 'all' || e.impact === impact) && `${e.title} ${e.category}`.toLowerCase().includes(search.toLowerCase()));
  const weekday = { '05': 'Monday', '06': 'Tuesday', '07': 'Wednesday', '08': 'Thursday', '09': 'Friday' }[day];
  const highCount = dayEvents.filter(e => e.impact === 'high').length;
  const delta = (forecast, previous) => {
    const next = parseFloat(forecast), prior = parseFloat(previous);
    if (Number.isNaN(next) || Number.isNaN(prior)) return null;
    return next > prior ? 'up' : next < prior ? 'down' : 'flat';
  };
  return <div className="calendar-view"><div className="calendar-notice"><FlaskConical size={16} /><span>Illustrative schedule only. Dates, releases, and estimates are not verified market data.</span></div><div className="calendar-panel"><div className="calendar-toolbar"><h2>October 05 – 09, 2026</h2><span><Clock3 size={13} />New York · ET</span></div><div className="calendar-days">{days.map(([name, date]) => <button className={day === date ? 'active' : ''} key={date} onClick={() => { setDay(date); setExpanded(null); }} aria-pressed={day === date}><span className="day-name">{name}{date === '08' && <em className="day-today">TODAY</em>}</span><strong className="mono">{date}</strong><span className="day-count mono">{calendarEvents[date].length} {calendarEvents[date].length === 1 ? 'event' : 'events'}</span><i className={date === '08' ? 'selected-day' : ''} /></button>)}</div><div className="calendar-table-top"><span>{weekday}’s catalysts</span><label>Impact<select aria-label="Filter calendar impact" value={impact} onChange={e => setImpact(e.target.value)}><option value="all">All levels</option><option value="high">High impact</option><option value="medium">Medium impact</option></select></label></div><div className="calendar-summary" aria-live="polite"><span className="summary-stat"><b className="mono">{weekday.slice(0, 3).toUpperCase()} {day}</b>{day === '08' && <i className="summary-today-dot" />}focus day</span><span className="summary-stat"><b className="mono">{events.length}</b>{events.length === 1 ? 'catalyst' : 'catalysts'}{events.length !== dayEvents.length ? ` of ${dayEvents.length}` : ''}</span><span className="summary-stat high"><b className="mono">{highCount}</b>high impact</span><span className="summary-stat"><b className="mono">{dayEvents[0].time} ET</b>first release</span><span className="summary-legend"><span><i className="legend-dot high" />High</span><span><i className="legend-dot medium" />Medium</span></span></div><div className="event-table"><div className="event-table-header"><span>TIME (ET)</span><span>EVENT</span><span>IMPACT</span><span>FORECAST</span><span>PREVIOUS</span><span /></div>{events.map(e => { const move = delta(e.forecast, e.previous); return <React.Fragment key={e.id}><button className={`event-row impact-${e.impact} ${expanded === e.id ? 'expanded' : ''}`} onClick={() => setExpanded(expanded === e.id ? null : e.id)} aria-expanded={expanded === e.id}><span className="event-time mono">{e.time}<em>ET</em></span><span className="event-name"><span className="country-label">US</span><span><strong>{e.title}</strong><small>{e.category}</small></span></span><Impact value={e.impact} /><span className="mono event-forecast">{e.forecast}{move && <span className={`forecast-delta ${move}`}>{move === 'up' ? <TrendingUp size={10} /> : move === 'down' ? <TrendingDown size={10} /> : <Minus size={10} />}vs prev</span>}</span><span className="mono muted-text">{e.previous}</span><ChevronDown size={14} /></button>{expanded === e.id && <div className="event-details"><div><span className="eyebrow">WHY NQ TRADERS WATCH IT</span><p>{e.note}</p></div><div className="event-detail-stats"><span><small>FORECAST</small><b className="mono">{e.forecast}</b></span><span><small>PREVIOUS</small><b className="mono">{e.previous}</b></span><span><small>IMPACT</small><Impact value={e.impact} /></span></div><span className="tiny-tag">SAMPLE EVENT</span></div>}</React.Fragment>; })}{events.length === 0 && <div className="empty-state small-empty"><Search size={22} /><h3>No matching catalysts.</h3><button className="text-button" onClick={() => { setImpact('all'); setSearch(''); }}>Clear filters</button></div>}</div></div><div className="calendar-bottom-note"><ShieldAlert size={16} /><p>High-impact releases can create fast moves in both directions. Give the initial reaction context before assigning conviction.</p><button className="text-button" onClick={() => showToast('Calendar subscriptions will be available when a live event provider is connected.')}>Calendar connection<ArrowUpRight size={13} /></button></div></div>;
}

function AlertsView({ alerts, setAlerts, openAlert, showToast, search }) {
  const matches = alerts.filter(a => `${a.name} ${a.direction}`.toLowerCase().includes(search.toLowerCase()));
  const activeCount = alerts.filter(a => a.enabled).length;
  return <section className="alerts-view"><div className="alerts-notice"><div className="alerts-notice-icon"><Bell size={21} /></div><div><h3>Your rules. Your edge.</h3><p>Build your alert preferences now. Rules use local browser storage when available, or session memory in sandboxed previews. Delivery and live evaluation come later.</p></div><div className="alerts-stats"><span><b className="mono">{alerts.length}</b>saved</span><span><b className="mono">{activeCount}</b>active</span><span className="tiny-tag">LOCAL PREVIEW</span></div></div><div className="section-heading"><div><h2>Your alert rules</h2><span className="story-count">{alerts.length}</span></div><button className="primary-button small-button" onClick={openAlert}><Plus size={14} />New rule</button></div>{matches.length > 0 ? <div className="alert-list">{matches.map(a => <div key={a.id} className={`alert-rule-card ${a.enabled ? '' : 'disabled'}`}><div className="alert-rule-icon"><Zap size={19} /></div><div className="alert-rule-main"><div className="alert-rule-top"><h3>{a.name}</h3><span className={`alert-status ${a.enabled ? 'active' : 'paused'}`}><i />{a.enabled ? 'Active' : 'Paused'}</span></div><div className="alert-chips"><span className="alert-chip mono">NQ FUTURES</span><span className="alert-chip">{a.direction === 'any' ? 'Any direction' : <SignalBadge small sentiment={a.direction} />}</span><span className="alert-chip">Confidence ≥ <b>{a.confidence}%</b><i className="chip-meter"><i style={{ width: `${a.confidence}%` }} /></i></span><span className="alert-chip">Trap risk ≤ <b>{a.trap}</b><i className="chip-meter trap"><i style={{ width: `${a.trap}%` }} /></i></span></div><small>{a.enabled ? 'Rule enabled locally' : 'Rule paused'} · Notifications not connected</small></div><div className="alert-actions"><Switch checked={a.enabled} onChange={checked => setAlerts(items => items.map(i => i.id === a.id ? { ...i, enabled: checked } : i))} label={`${a.enabled ? 'Pause' : 'Enable'} ${a.name}`} /><IconButton label={`Delete ${a.name}`} onClick={() => { setAlerts(items => items.filter(i => i.id !== a.id)); showToast('Alert rule removed from this browser.'); }}><Trash2 size={16} /></IconButton></div></div>)}</div> : <div className="alerts-empty empty-state"><span className="empty-icon"><Bell size={29} /></span><span className="eyebrow">LESS NOISE. BETTER TIMING.</span><h3>{alerts.length ? 'No matching alert rules.' : 'Make room for the signals that matter.'}</h3><p>{alerts.length ? 'Try a different search term.' : 'Choose a direction, a confidence threshold, and your maximum trap risk. We’ll save the rule for when the live feed arrives.'}</p><button className="primary-button" onClick={openAlert}><Plus size={15} />{alerts.length ? 'Create another rule' : 'Create your first rule'}</button><span className="empty-note"><ShieldCheck size={12} />Preview rule only. No notifications sent.</span></div>}</section>;
}

function Modal({ title, subtitle, children, close, exiting = false, className = '' }) {
  const ref = useRef(null);
  useDialogFocus(!exiting, ref);
  return <div className={`modal-overlay ${exiting ? 'is-exiting' : ''}`} data-state={exiting ? 'closing' : 'open'} onMouseDown={e => { if (e.target === e.currentTarget) close(); }}><section ref={ref} className={`modal ${className}`} role="dialog" aria-modal="true" aria-label={title}><div className="modal-heading"><div><h2>{title}</h2>{subtitle && <p>{subtitle}</p>}</div><IconButton label="Close dialog" onClick={close}><X size={19} /></IconButton></div>{children}</section></div>;
}

function AlertForm({ initialDirection, save, close }) {
  const [name, setName] = useState('High-conviction NQ signal');
  const [direction, setDirection] = useState(initialDirection || 'any');
  const [confidence, setConfidence] = useState(80);
  const [trap, setTrap] = useState(40);
  return <form className="alert-form" onSubmit={e => { e.preventDefault(); if (name.trim()) save({ name: name.trim(), direction, confidence, trap }); }}><label className="field-label">Rule name<input required maxLength={70} value={name} onChange={e => setName(e.target.value)} placeholder="Give your rule a name" /></label><label className="field-label">Signal direction<select aria-label="Signal direction" value={direction} onChange={e => setDirection(e.target.value)}><option value="any">Any direction</option><option value="bullish">Bullish only</option><option value="bearish">Bearish only</option><option value="neutral">Neutral only</option></select></label><label className="slider-field"><span>Minimum confidence<b className="mono">{confidence}%</b></span><input aria-label="Minimum confidence" type="range" min="0" max="100" step="1" value={confidence} style={{ '--range-value': `${confidence}%` }} onChange={e => setConfidence(Number(e.target.value))} /><span className="slider-endpoints"><span>0%</span><span>100%</span></span></label><label className="slider-field"><span>Maximum trap risk<b className="mono">{trap}<small>/100</small></b></span><input aria-label="Maximum trap risk" type="range" min="0" max="100" step="1" value={trap} style={{ '--range-value': `${trap}%` }} onChange={e => setTrap(Number(e.target.value))} /><span className="slider-endpoints"><span>Low risk</span><span>High risk</span></span></label><div className="form-note"><Info size={15} /><span>Preview only. This keeps a rule in your preview, but won’t evaluate news or send an alert.</span></div><div className="modal-actions"><button type="button" className="secondary-button" onClick={close}>Cancel</button><button className="primary-button" type="submit"><Check size={15} />Save rule</button></div></form>;
}

function GuideContent() {
  return <div className="guide-content"><div className="guide-item"><span className="guide-icon"><TrendingUp size={20} /></span><div><h3>Direction is a bias, not a prediction.</h3><p>Bullish, bearish, or neutral describes a headline’s potential directional effect on NQ. Price action may tell a different story.</p></div></div><div className="guide-item"><span className="guide-icon"><Target size={20} /></span><div><h3>Confidence measures conviction.</h3><p>The intended metric will express how strongly the analysis supports its label. It is not a win rate or a guarantee of a profitable trade.</p></div></div><div className="guide-item"><span className="guide-icon amber"><ShieldAlert size={20} /></span><div><h3>Trap risk keeps the other side in view.</h3><p>An intended 0–100 caution score for contradictory context or a potential reversal. Below 40 is low, 40–59 moderate, and 60+ elevated in this preview.</p></div></div><div className="form-note"><FlaskConical size={16} /><span>All current scores are illustrative placeholders. No scoring or prediction system has been implemented.</span></div></div>;
}

function NewsDrawer({ story, saved, toggleSave, close, createAlert, modalOpen, exiting = false }) {
  const ref = useRef(null);
  useDialogFocus(!modalOpen && !exiting, ref);
  return <div className={`drawer-overlay ${exiting ? 'is-exiting' : ''}`} data-state={exiting ? 'closing' : 'open'} onMouseDown={e => { if (e.target === e.currentTarget) close(); }}><section ref={ref} className="news-drawer" role="dialog" aria-modal={!modalOpen} aria-label="News signal detail"><div className="drawer-toolbar"><span><span className="small-brand"><BrandMark size={18} /></span>SIGNAL BRIEF</span><IconButton label="Close story detail" onClick={close}><X size={20} /></IconButton></div><div className="drawer-body"><div className="drawer-source"><span className={`source-avatar source-${story.category.toLowerCase().replaceAll(' ', '-')}`}>{story.initials}</span><span>{story.source}</span><span className="meta-dot">·</span><span>{story.time} ET</span><span className="category-tag">{story.category}</span></div><h2>{story.title}</h2><p className="drawer-summary">{story.summary}</p><div className="drawer-metrics"><div><span>DIRECTION</span><SignalBadge sentiment={story.sentiment} /></div><div><span>CONFIDENCE</span><strong className="mono">{story.confidence}<small>%</small></strong></div><div><span>TRAP RISK</span><strong className={`mono ${riskLevel(story.trap)}-text`}>{story.trap}<small>/100</small></strong></div></div><div className="drawer-section"><h3><Sparkles size={16} />Why it could move NQ</h3><p>{story.reason}</p><ul>{story.evidence.map(e => <li key={e}><span /><span>{e}</span></li>)}</ul></div><div className="drawer-caution"><h3><ShieldAlert size={16} />Watch for the trap</h3><p>{story.caution}</p></div><div className="drawer-section related-section"><h3>Related instruments</h3><div className="ticker-chips">{story.tickers.map(t => <span className="mono" key={t}>{t}</span>)}</div></div><div className="drawer-demo-note"><FlaskConical size={15} /><p>This is a fictional sample story with illustrative analysis and scores. No live source or scoring model is connected. Not financial advice.</p></div></div><div className="drawer-actions"><button className={`secondary-button ${saved ? 'is-saved' : ''}`} onClick={() => toggleSave(story.id)}><Bookmark size={15} fill={saved ? 'currentColor' : 'none'} />{saved ? 'Saved to watchlist' : 'Save to watchlist'}</button><button className="primary-button" onClick={createAlert}><Bell size={15} />Create rule</button></div></section></div>;
}

function LiveNewsDrawer({ story, saved, toggleSave, close, modalOpen, exiting = false }) {
  const ref = useRef(null);
  useDialogFocus(!modalOpen && !exiting, ref);
  return <div className={`drawer-overlay ${exiting ? 'is-exiting' : ''}`} data-state={exiting ? 'closing' : 'open'} onMouseDown={e => { if (e.target === e.currentTarget) close(); }}><section ref={ref} className="news-drawer live-drawer" role="dialog" aria-modal={!modalOpen} aria-label="Live wire headline"><div className="drawer-toolbar"><span><span className="small-brand"><BrandMark size={18} /></span>LIVE WIRE</span><IconButton label="Close headline" onClick={close}><X size={20} /></IconButton></div><div className="drawer-body"><div className="drawer-source"><span className={`source-avatar live-avatar lane-${story.lane}`}>{liveInitials(story.source)}</span><span>{story.source}</span><span className="meta-dot">·</span><span>{story.timeET} ET</span><span className="category-tag">{story.lane}</span><span className="live-chip small"><i />LIVE</span></div><h2>{story.title}</h2><div className="drawer-section"><h3><Radio size={16} />From the live wire</h3><p>This headline arrived through the <b>{story.lane}</b> lane of the server-side news wire, which polls verified sources about once a minute. Read the original at the source before acting on it.</p></div><div className="drawer-demo-note"><FlaskConical size={15} /><p><b>Unscored, on purpose.</b> Direction, confidence, and trap risk stay withheld until scoring engine v1 ships (docs/scoring-and-data-plan.md). A single unconfirmed headline is a lead, not a signal — Royal never invents numbers. Not financial advice.</p></div></div><div className="drawer-actions"><button className={`secondary-button ${saved ? 'is-saved' : ''}`} onClick={() => toggleSave(story.id)}><Bookmark size={15} fill={saved ? 'currentColor' : 'none'} />{saved ? 'Saved to watchlist' : 'Save to watchlist'}</button><a className="primary-button live-link" href={story.url} target="_blank" rel="noreferrer noopener">Open original article<ExternalLink size={15} /></a></div></section></div>;
}

export default function App() {
  const [view, setView] = useState(() => { const initial = window.location.hash.slice(1); return ['home', 'radar', 'watchlist', 'calendar', 'alerts'].includes(initial) ? initial : 'home'; });
  const [search, setSearch] = useState('');
  const [sentiment, setSentiment] = useState('all');
  const [sort, setSort] = useState('newest');
  const [filters, setFilters] = useState({ category: 'all', source: 'all', impact: 'all', highTrap: false });
  // Retain the original storage keys so rebranding does not reset local preferences.
  const [bookmarks, setBookmarks] = useStoredState('pulse.watchlist.v1', DEFAULT_BOOKMARKS);
  const [alerts, setAlerts] = useStoredState('pulse.alerts.v1', []);
  const [compact, setCompact] = useStoredState('pulse.compact.v1', false);
  const [reduceMotion, setReduceMotion] = useStoredState('pulse.motion.v1', false);
  const [period, setPeriod] = useState('1H');
  const [selectedStory, setSelectedStory] = useState(null);
  const [modal, setModal] = useState(null);
  const [alertDirection, setAlertDirection] = useState('any');
  const [mobileOpen, setMobileOpen] = useState(false);
  const [toast, setToast] = useState(null);
  const [refreshing, setRefreshing] = useState(false);
  const liveNews = useLiveNews();
  const searchRef = useRef(null);
  const mainRef = useRef(null);
  const systemReducedMotion = useSystemReducedMotion();
  const motionReduced = reduceMotion || systemReducedMotion;
  const storyLayer = usePresence(selectedStory, motionReduced, 320);
  const modalLayer = usePresence(modal, motionReduced, 240);
  const navLayer = usePresence(mobileOpen, motionReduced, 280);
  const visibleStory = storyLayer.value;
  const visibleModal = modalLayer.value;
  const toastLayer = usePresence(toast, motionReduced, 220);
  const visibleToast = toastLayer.value;

  const glassPointer = event => {
    if (motionReduced || event.pointerType === 'touch') return;
    const panel = event.target.closest('.story-card, .overview-card, .feature-card, .context-card');
    if (!panel) return;
    const bounds = panel.getBoundingClientRect();
    panel.style.setProperty('--glass-x', `${event.clientX - bounds.left}px`);
    panel.style.setProperty('--glass-y', `${event.clientY - bounds.top}px`);
  };

  const showToast = useCallback((message) => setToast({ message, id: Date.now() }), []);
  useEffect(() => { if (!toast) return; const timer = setTimeout(() => setToast(null), 4200); return () => clearTimeout(timer); }, [toast]);
  useEffect(() => {
    const handler = e => {
      const typing = ['INPUT', 'TEXTAREA', 'SELECT'].includes(document.activeElement?.tagName);
      if (!visibleModal && !visibleStory && ((e.key === '/' && !typing) || (e.key.toLowerCase() === 'k' && (e.metaKey || e.ctrlKey)))) { e.preventDefault(); setMobileOpen(false); if (view === 'home') setView('radar'); requestAnimationFrame(() => searchRef.current?.focus()); }
      if (e.key === 'Escape') { if (modal) setModal(null); else if (selectedStory) setSelectedStory(null); setMobileOpen(false); searchRef.current?.blur(); }
    };
    window.addEventListener('keydown', handler);
    return () => window.removeEventListener('keydown', handler);
  }, [modal, selectedStory, view, visibleModal, visibleStory]);
  useEffect(() => { document.body.style.overflow = visibleModal || visibleStory || navLayer.value ? 'hidden' : ''; return () => { document.body.style.overflow = ''; }; }, [visibleModal, visibleStory, navLayer.value]);

  const navigate = useCallback((next) => { setView(next); try { window.history.replaceState(null, '', `#${next}`); } catch {} setSearch(''); setSentiment('all'); setFilters({ category: 'all', source: 'all', impact: 'all', highTrap: false }); setMobileOpen(false); setSelectedStory(null); window.scrollTo({ top: 0, behavior: 'instant' }); }, []);
  const toggleSave = id => { const exists = bookmarks.includes(id); setBookmarks(items => exists ? items.filter(i => i !== id) : [...items, id]); showToast(exists ? 'Story removed from your watchlist.' : 'Story saved to your watchlist.'); };
  const clearFilters = () => { setSearch(''); setSentiment('all'); setFilters({ category: 'all', source: 'all', impact: 'all', highTrap: false }); };
  const createAlert = (direction = 'any') => { setAlertDirection(direction); setModal('alert'); };
  const saveAlert = a => { setAlerts(items => [...items, { ...a, id: `rule-${Date.now()}`, enabled: true }]); setModal(null); showToast('Alert rule saved to this preview. Live notifications aren’t connected yet.'); };
  const refreshFeed = async () => {
    if (refreshing) return;
    setRefreshing(true);
    if (liveNews.live) {
      const next = await liveNews.refresh();
      setRefreshing(false);
      const data = next ?? liveNews;
      const online = data.lanes.filter(l => l.ok).length;
      showToast(next ? `Live wire refreshed — ${data.items.length} headlines · ${online}/${data.lanes.length} sources online.` : 'Live wire unreachable right now — showing the last copy.');
    } else {
      setTimeout(() => { setRefreshing(false); showToast('Live wire not reachable from this preview — showing the sample feed.'); }, 700);
    }
  };
  const storyPool = useMemo(() => (liveNews.live ? stories.concat(liveNews.items) : stories), [liveNews.live, liveNews.items]);
  const baseItems = useMemo(() => storyPool.filter(s => view !== 'watchlist' || bookmarks.includes(s.id)), [storyPool, view, bookmarks]);
  const filteredStories = useMemo(() => baseItems.filter(s => {
    const query = search.toLowerCase().trim();
    return (sentiment === 'all' || s.sentiment === sentiment) && (filters.category === 'all' || filters.category === s.category) && (filters.source === 'all' || filters.source === s.source) && (filters.impact === 'all' || filters.impact === s.impact) && (!filters.highTrap || s.trap >= 60) && (!query || `${s.title} ${s.summary} ${s.category} ${s.source} ${s.tickers.join(' ')}`.toLowerCase().includes(query));
  }).sort((a, b) => sort === 'confidence' ? b.confidence - a.confidence : sort === 'trap' ? b.trap - a.trap : a.age - b.age), [baseItems, sentiment, filters, search, sort]);
  const pageMeta = {
    radar: ['News radar', 'Less noise. More conviction.'],
    watchlist: ['Your watchlist', 'The stories worth keeping an eye on.'],
    calendar: ['Economic calendar', 'Know the catalyst before it hits.'],
    alerts: ['Signal alerts', 'The right signal, on your terms.'],
  };

  return <div className={`app pearl lumen ${reduceMotion ? 'reduce-motion' : ''}`} onPointerMove={glassPointer}><div className="lumen-backdrop" aria-hidden="true"><i /><i /><span /></div>
    <Sidebar view={view} navigate={navigate} savedCount={bookmarks.length} alertCount={alerts.length} mobileOpen={mobileOpen} mobilePresent={Boolean(navLayer.value)} exiting={navLayer.exiting} motionReduced={motionReduced} closeMobile={() => setMobileOpen(false)} openModal={setModal} />
    <div className="workspace"><Topbar view={view} savedCount={bookmarks.length} searchRef={searchRef} setMobileOpen={setMobileOpen} openModal={setModal} alerts={alerts} navigate={navigate} motionReduced={motionReduced} />
      {view === 'home' ? <main key="home" className="home-main" id="main-content"><Home navigate={navigate} reduceMotion={reduceMotion} openGuide={() => setModal('guide')} previewStories={[stories[0], stories[2]].map((story, index) => <StoryCard key={story.id} story={story} index={index} saved={bookmarks.includes(story.id)} toggleSave={toggleSave} open={setSelectedStory} compact={false} />)} /></main> : <main key={view} className="main-content" ref={mainRef} id="main-content">
        <div className="page-heading" key={view}><div><div className="page-eyebrow">NASDAQ FUTURES INTELLIGENCE</div><h1>{pageMeta[view][0]}</h1><p>{pageMeta[view][1]}</p></div><div className="page-actions"><SearchField search={search} setSearch={setSearch} searchRef={searchRef} />{view === 'radar' ? <button className="secondary-button refresh-button" onClick={refreshFeed} disabled={refreshing}><RefreshCw size={15} className={refreshing ? 'spinning' : ''} /><span>Refresh</span></button> : view === 'alerts' ? <button className="primary-button" onClick={() => createAlert()}><Plus size={15} />Create rule</button> : null}</div></div>
        {view === 'radar' && <><MarketSnapshot period={period} setPeriod={setPeriod} /><Overview openGuide={() => setModal('guide')} reduceMotion={reduceMotion} /></>}
        {(view === 'radar' || view === 'watchlist') && <div className={`intelligence-layout ${view === 'watchlist' ? 'watchlist-layout' : ''}`}>
          {view === 'radar' && liveNews.live
            ? <LiveNewsFeed liveNews={liveNews} search={search} bookmarks={bookmarks} toggleSave={toggleSave} openStory={setSelectedStory} compact={compact} clearSearch={() => setSearch('')} />
            : <NewsFeed items={filteredStories} baseItems={baseItems} sentiment={sentiment} setSentiment={setSentiment} sort={sort} setSort={setSort} filters={filters} setFilters={setFilters} bookmarks={bookmarks} toggleSave={toggleSave} openStory={setSelectedStory} compact={compact} search={search} clearFilters={clearFilters} isWatchlist={view === 'watchlist'} navigate={navigate} motionReduced={motionReduced} />}
          <ContextRail navigate={navigate} openGuide={() => setModal('guide')} />
        </div>}
        {view === 'calendar' && <CalendarView search={search} setSearch={setSearch} showToast={showToast} />}
        {view === 'alerts' && <AlertsView alerts={alerts} setAlerts={setAlerts} openAlert={() => createAlert()} showToast={showToast} search={search} />}
      </main>}
      <footer className="main-footer">
        <div className="main-footer-row"><span><BrandMark size={15} />Built for perspective. Not prediction.</span><span>UI preview only · Not financial advice</span><button onClick={() => setModal('demo')}>About this preview<ArrowUpRight size={12} /></button></div>
        <div className="footer-divider" aria-hidden="true" />
        <div className="credits-grid">
          <span className="credit-made"><span className="credit-title">Made by <strong>look</strong></span><span className="credit-handle mono">@looktrades · Discord</span></span>
          <a className="discord-link" href="https://discord.gg/A2H6QmbFGu" target="_blank" rel="noopener noreferrer" aria-label="Join the Royal Discord server at discord.gg/A2H6QmbFGu"><DiscordMark size={14} /><span>discord.gg/A2H6QmbFGu</span><ArrowUpRight size={11} /></a>
          <span className="credit-property">Property of <strong>Glory Corporation</strong><span className="credit-year mono">© 2026</span></span>
        </div>
      </footer>
    </div>
    {visibleStory && (visibleStory.live
      ? <LiveNewsDrawer story={visibleStory} saved={bookmarks.includes(visibleStory.id)} toggleSave={toggleSave} close={() => setSelectedStory(null)} modalOpen={Boolean(visibleModal)} exiting={storyLayer.exiting} />
      : <NewsDrawer story={visibleStory} saved={bookmarks.includes(visibleStory.id)} toggleSave={toggleSave} close={() => setSelectedStory(null)} createAlert={() => createAlert(visibleStory.sentiment)} modalOpen={Boolean(visibleModal)} exiting={storyLayer.exiting} />)}
    {visibleModal === 'alert' && <Modal exiting={modalLayer.exiting} title="Create an alert rule" subtitle="Keep your focus on the setups that fit your edge." close={() => setModal(null)}><AlertForm initialDirection={alertDirection} save={saveAlert} close={() => setModal(null)} /></Modal>}
    {visibleModal === 'guide' && <Modal exiting={modalLayer.exiting} title="Read the signal. Keep the context." subtitle="A quick guide to your intelligence dashboard." close={() => setModal(null)} className="guide-modal"><GuideContent /><div className="modal-actions"><button className="primary-button" onClick={() => setModal(null)}>Got it<Check size={15} /></button></div></Modal>}
    {visibleModal === 'demo' && <Modal exiting={modalLayer.exiting} title="A preview, not a live terminal." subtitle="The interface is real. The market data is a sample." close={() => setModal(null)}><div className="demo-modal-content"><div className="demo-illustration"><span><Radio size={23} /></span><i /><span><Sparkles size={23} /></span><i /><span><BrandMark size={26} /></span></div><h3>The foundation for your NQ news edge.</h3><p>Every headline, quote, event, and score in this workspace is fictional demo data. There is no live feed or analysis running in the background.</p><div className="demo-checks"><span><Check size={14} />Search, filter, and explore stories</span><span><Check size={14} />Save a watchlist for this workspace</span><span><Check size={14} />Build local alert preferences</span></div><div className="form-note"><Zap size={16} /><span>Next step: connect verified news sources and implement the sentiment, confidence, and trap-risk logic.</span></div></div><div className="modal-actions"><button className="primary-button" onClick={() => setModal(null)}>Explore the preview<ArrowRight size={15} /></button></div></Modal>}
    {visibleModal === 'settings' && <Modal exiting={modalLayer.exiting} title="Make Royal feel like yours." subtitle="Small preferences. A clearer workspace." close={() => setModal(null)}><div className="settings-content"><div className="setting-row"><span><strong>Compact intelligence feed</strong><p>More headlines, less scrolling. Hide story summaries.</p></span><Switch checked={compact} onChange={setCompact} label="Compact intelligence feed" /></div><div className="setting-row"><span><strong>Reduce motion</strong><p>Switch off idle effects, dragon movement, and animated transitions.</p></span><Switch checked={reduceMotion} onChange={setReduceMotion} label="Reduce motion" /></div><div className="settings-storage"><ShieldCheck size={16} /><span>Saved only on this device when browser storage is available. In a sandboxed file preview, changes last for this session. No account is connected.</span></div><button className="text-button reset-demo" onClick={() => { setBookmarks(DEFAULT_BOOKMARKS); setAlerts([]); setCompact(false); setReduceMotion(false); showToast('Local preview data restored to its defaults.'); }}>Reset saved preview data<RefreshCw size={13} /></button></div><div className="modal-actions"><button className="primary-button" onClick={() => setModal(null)}>Done<Check size={15} /></button></div></Modal>}
    {visibleToast && <div key={visibleToast.id} className={`toast ${toastLayer.exiting ? 'is-exiting' : ''}`} role="status"><span className="toast-check"><Check size={15} /></span><span>{visibleToast.message}</span><IconButton label="Dismiss notification" onClick={() => setToast(null)}><X size={14} /></IconButton></div>}
  </div>;
}
