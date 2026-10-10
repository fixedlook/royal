import React, { useRef, useState } from 'react';
import { ArrowUpRight, ArrowDown, Target, ShieldCheck, MousePointer2, Minus, Activity, ScanLine } from 'lucide-react';

const dragonArtwork = '/images/dragon-flow.webp';

function DragonHero({ navigate, reduceMotion, featuresRef }) {
  const stageRef = useRef(null);
  const [hovered, setHovered] = useState(false);
  const [awakened, setAwakened] = useState(false);
  const motionAllowed = () => !reduceMotion && !window.matchMedia('(prefers-reduced-motion: reduce)').matches;
  const move = event => {
    if (!motionAllowed() || event.pointerType === 'touch') return;
    const bounds = stageRef.current.getBoundingClientRect();
    const x = Math.max(-1, Math.min(1, (event.clientX - bounds.left) / bounds.width * 2 - 1));
    const y = Math.max(-1, Math.min(1, (event.clientY - bounds.top) / bounds.height * 2 - 1));
    stageRef.current.style.setProperty('--pointer-x', `${x * 18}px`);
    stageRef.current.style.setProperty('--pointer-y', `${y * 12}px`);
    stageRef.current.style.setProperty('--pointer-rx', `${-y * 2.5}deg`);
    stageRef.current.style.setProperty('--pointer-ry', `${x * 4}deg`);
    stageRef.current.style.setProperty('--spot-x', `${event.clientX - bounds.left}px`);
    stageRef.current.style.setProperty('--spot-y', `${event.clientY - bounds.top}px`);
  };
  const reset = () => {
    setHovered(false);
    setAwakened(false);
    ['--pointer-x', '--pointer-y', '--pointer-rx', '--pointer-ry', '--spot-x', '--spot-y'].forEach(key => stageRef.current?.style.removeProperty(key));
  };
  const explore = () => featuresRef.current?.scrollIntoView({ behavior: motionAllowed() ? 'smooth' : 'instant', block: 'start' });

  return <section ref={stageRef} className={`dragon-hero ${hovered ? 'is-hovered' : ''} ${awakened ? 'is-awakened' : ''}`} onPointerMove={move} onPointerEnter={event => { if (event.pointerType !== 'touch' && motionAllowed()) setHovered(true); }} onPointerLeave={event => { if (event.pointerType !== 'touch') reset(); }} aria-labelledby="home-title">
    <div className="hero-atmosphere" aria-hidden="true" />
    <div className="hero-grid" aria-hidden="true" />
    <div className="hero-spectrum" aria-hidden="true"><i /><i /><i /></div>
    <div className="hero-hover-light" aria-hidden="true" />
    <svg className="hero-energy-lines" viewBox="0 0 1280 700" preserveAspectRatio="none" aria-hidden="true"><defs><linearGradient id="hero-spectrum-line" x1="0" x2="1"><stop offset="0" stopColor="#aeaeae" stopOpacity="0" /><stop offset=".55" stopColor="#ababab" stopOpacity=".8" /><stop offset="1" stopColor="#b8b8b8" stopOpacity="0" /></linearGradient></defs><path className="energy-line" d="M250 590C470 485 612 617 803 459S1086 238 1250 323" /><path className="energy-line secondary" d="M150 616C501 570 604 686 904 564S1108 459 1290 481" /></svg>
    <div className="dragon-ground" aria-hidden="true" />
    <div className="dragon-scene"><div className="dragon-float"><img className="dragon-art" src={dragonArtwork} alt="A white and silver Chinese dragon in a flowing open S-shaped pose, with four attached legs, a distinct head on the right and a long tapering tail ending on the left" fetchPriority="high" draggable="false" /></div></div>
    <button className="dragon-hit-area" aria-label="Animate dragon" aria-pressed={awakened} onClick={() => { if (motionAllowed()) setAwakened(value => !value); }} onFocus={() => { if (motionAllowed()) setHovered(true); }} onBlur={reset} />
    <div className="hero-copy"><div className="hero-kicker"><span />NQ NEWS INTELLIGENCE<i>01 / ROYAL</i></div><h1 id="home-title">Clarity is<br /><span>your edge.</span></h1><p>See the story. Understand the signal.<br />Keep the whole picture in view.</p><div className="hero-action-row"><button className="hero-cta" onClick={() => navigate('radar')}>Open news radar<span><ArrowUpRight size={18} /></span></button><button className="hero-secondary" onClick={explore}>Explore the signals<ArrowDown size={12} /></button></div></div>
    <div className="hero-lens"><div className="lens-heading"><ScanLine size={12} /><span>DEMO LENS</span><i /></div><div className="lens-reading"><div><span className="mono">NQ1!</span><small>Signal confidence</small></div><strong className="mono">79<small>%</small></strong></div><svg className="lens-chart" viewBox="0 0 150 28" fill="none" aria-hidden="true"><path d="M1 23L13 20L25 23L36 15L48 19L59 12L71 15L82 8L94 13L105 6L116 9L128 4L140 6L149 2" /></svg></div>
    <div className="hero-designation" aria-hidden="true"><span>FORM 02</span><i /><span>LESS NOISE. MORE SIGNAL.</span></div>
    <div className="hero-bottom"><span><span className="hero-mini-mark">R / NQ</span>Built for perspective. Not prediction.</span><span className="dragon-hint"><MousePointer2 size={12} />{awakened ? 'Click or tap to settle' : <><span className="hover-hint">Hover to awaken</span><span className="touch-hint">Tap to awaken</span></>}</span></div>
    <div className="hero-vertical-label" aria-hidden="true">PERSPECTIVE IN MOTION — ROYAL / NQ</div>
  </section>;
}

export default function Home({ navigate, reduceMotion, openGuide, previewStories }) {
  const featuresRef = useRef(null);
  const features = [
    { number: '01', icon: ArrowUpRight, title: 'Find the direction.', label: 'MARKET BIAS', text: 'Bullish, bearish, or neutral. A clear read on how a headline could influence NQ.', detail: 'See beyond the headline' },
    { number: '02', icon: Target, title: 'Measure conviction.', label: 'SIGNAL CONFIDENCE', text: 'Know how strongly an analysis supports its direction. Not just what it says.', detail: 'Keep conviction in context' },
    { number: '03', icon: ShieldCheck, title: 'Respect the risk.', label: 'TRAP AWARENESS', text: 'The first move isn’t always the real move. Keep reversals and conflicting context in view.', detail: 'Leave room for the other side' },
  ];
  return <div className="home-page">
    <DragonHero navigate={navigate} reduceMotion={reduceMotion} featuresRef={featuresRef} />
    <div className="home-caption"><span><Activity size={13} />Made for Nasdaq 100 futures</span><span>Fewer distractions. A clearer perspective.</span><span><i />Interface preview · Sample data</span></div>
    <section ref={featuresRef} className="home-signals"><div className="home-section-intro"><span className="home-overline">PERSPECTIVE, IN THREE SIGNALS</span><h2>Less noise.<br /><span>More understanding.</span></h2><p>News moves fast. Your workspace<br />should give you room to think.</p></div><div className="feature-grid">{features.map(({ number, icon: Icon, title, label, text, detail }) => <button key={number} className="feature-card" onClick={openGuide}><div className="feature-top"><span className="feature-icon"><Icon size={21} strokeWidth={1.5} /></span><span className="mono feature-number">{number}</span></div><span className="feature-label">{label}</span><h3>{title}</h3><p>{text}</p><span className="feature-detail">{detail}<ArrowUpRight size={14} /></span></button>)}</div></section>
    <section className="home-radar-preview"><div className="home-preview-intro"><span className="home-overline">INSIDE THE RADAR</span><h2>The story.<br />The signal.<br /><span>The whole picture.</span></h2><p>A calmer, more considered view of the news that matters to NQ. All the context, with room to breathe.</p><button className="primary-button" onClick={() => navigate('radar')}>Explore the radar<ArrowUpRight size={16} /></button></div><div className="home-preview-stories"><div className="home-preview-heading"><span>From the sample feed</span><span className="tiny-tag">DEMO</span></div>{previewStories}<div className="home-preview-note"><Minus size={14} />Illustrative stories and scores. No live feed connected.</div></div></section>
    <section className="home-closing"><span className="home-overline">YOUR NEXT MOVE STARTS WITH PERSPECTIVE.</span><h2>Give yourself<br />a little more clarity.</h2><button className="hero-cta" onClick={() => navigate('radar')}>Enter the workspace<span><ArrowUpRight size={17} /></span></button></section>
  </div>;
}
