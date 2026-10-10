// All news, market values, dates, and scores are synthetic UI fixtures.
// No live market API or sentiment model is connected.
export const stories = [
  {
    id: 'inflation', source: 'Macro Brief', initials: 'MB', category: 'Macro', time: '09:36', age: 5,
    title: 'Inflation cools more than expected, lifting rate-cut bets',
    summary: 'A softer inflation print sends Treasury yields lower and gives rate-sensitive tech a tailwind.',
    sentiment: 'bullish', confidence: 87, trap: 22, impact: 'high', tickers: ['NQ', 'QQQ', 'TLT'],
    reason: 'Lower inflation can give the Fed more room to ease. Lower discount rates tend to support the valuations of growth-heavy indexes like the Nasdaq 100.',
    evidence: ['Inflation comes in below the sample consensus estimate.', 'Short-dated Treasury yields move lower in the scenario.', 'Rate-sensitive megacap technology stocks strengthen.'],
    caution: 'A quick reversal in yields, weak market breadth, or a rally that fails to hold after the cash open could undermine the initial reaction.',
  },
  {
    id: 'chips', source: 'Tech Monitor', initials: 'TM', category: 'Technology', time: '09:29', age: 12,
    title: 'Chipmakers rise as the AI spending outlook stays strong',
    summary: 'Resilient demand for AI infrastructure supports semiconductor names ahead of the cash open.',
    sentiment: 'bullish', confidence: 81, trap: 34, impact: 'high', tickers: ['NQ', 'NVDA', 'AMD', 'SOXX'],
    reason: 'Semiconductors have a meaningful influence on Nasdaq performance. A supportive infrastructure spending outlook can improve expectations for earnings growth.',
    evidence: ['The sample demand outlook remains constructive.', 'Chip stocks lead the illustrative premarket session.', 'Strength extends beyond a single heavyweight.'],
    caution: 'Watch whether the move broadens. An index lift driven by only one or two names may be more fragile than the headline suggests.',
  },
  {
    id: 'yields', source: 'Rates Desk', initials: 'RD', category: 'Rates', time: '09:21', age: 20,
    title: 'Treasury yields rebound ahead of the cash open',
    summary: 'The 10-year yield recovers from its early lows, putting a check on the initial risk-on move.',
    sentiment: 'bearish', confidence: 74, trap: 68, impact: 'high', tickers: ['NQ', 'US10Y', 'TLT'],
    reason: 'Higher yields can raise the discount rate applied to future earnings, creating a headwind for growth stocks and the Nasdaq 100.',
    evidence: ['The sample 10-year yield retraces its first move.', 'Growth-stock momentum slows in the scenario.', 'The dollar firms alongside the yield rebound.'],
    caution: 'This is a potentially noisy reversal rather than a new trend. A failed yield rebound or improving breadth could trap traders leaning too bearish.',
  },
  {
    id: 'fed', source: 'Policy Watch', initials: 'PW', category: 'Fed', time: '09:15', age: 26,
    title: 'Fed commentary keeps the path to easing uncertain',
    summary: 'A cautious policy tone tempers aggressive rate-cut expectations despite the softer inflation backdrop.',
    sentiment: 'bearish', confidence: 78, trap: 55, impact: 'high', tickers: ['NQ', 'DXY', 'US02Y'],
    reason: 'A more cautious policy stance can delay the easing priced into growth stocks and reduce confidence in the initial bullish macro reaction.',
    evidence: ['The sample policy tone emphasizes more incoming data.', 'Rate-cut expectations pull back slightly.', 'The illustrative dollar index stabilizes.'],
    caution: 'A single comment may not represent the broader policy outlook. Confirm the full context rather than relying on a short headline.',
  },
  {
    id: 'breadth', source: 'Market Wire', initials: 'MW', category: 'Market structure', time: '09:08', age: 33,
    title: 'Nasdaq breadth improves, but megacaps still do the lifting',
    summary: 'More constituents turn positive, while the largest technology names continue to dominate index gains.',
    sentiment: 'bullish', confidence: 72, trap: 61, impact: 'medium', tickers: ['NQ', 'QQQ', 'NDXE'],
    reason: 'Broadening participation can support a more durable advance, though a concentration of gains in megacaps still leaves the index exposed.',
    evidence: ['The sample advancing-to-declining ratio improves.', 'Equal-weight performance remains behind the index.', 'Large technology names account for most of the move.'],
    caution: 'Headline index strength can mask weakness underneath. Look for equal-weight confirmation before assuming broad risk appetite.',
  },
  {
    id: 'options', source: 'Flow Report', initials: 'FR', category: 'Options', time: '09:02', age: 39,
    title: 'Options positioning clusters around the 21,500 level',
    summary: 'A nearby concentration of open interest could amplify choppy price action around the session highs.',
    sentiment: 'neutral', confidence: 64, trap: 79, impact: 'medium', tickers: ['NQ', 'QQQ', 'VXN'],
    reason: 'Concentrated options positioning can influence short-term flows without clearly determining direction. The scenario favors caution over a directional conclusion.',
    evidence: ['The sample open interest clusters near a round-number strike.', 'The level sits just above the illustrative session range.', 'Directional price confirmation remains mixed.'],
    caution: 'Repeated breaks of a crowded level can fail quickly. Do not equate a momentary breakout with a sustained directional move.',
  },
  {
    id: 'exports', source: 'Tech Monitor', initials: 'TM', category: 'Technology', time: '08:52', age: 49,
    title: 'Export restrictions weigh on semiconductor sentiment',
    summary: 'Potential limits on advanced chip sales bring revenue exposure back into focus for key Nasdaq names.',
    sentiment: 'bearish', confidence: 83, trap: 26, impact: 'high', tickers: ['NQ', 'NVDA', 'AMD'],
    reason: 'Restrictions can reduce the addressable market for advanced semiconductors, affecting expectations for revenue and margins in heavily weighted technology companies.',
    evidence: ['The sample policy proposal targets advanced chip exports.', 'Affected companies have meaningful overseas sales.', 'Semiconductor relative strength weakens in the scenario.'],
    caution: 'Proposals can change before implementation. Distinguish an initial report from a confirmed rule and review company-specific exposure.',
  },
  {
    id: 'cloud', source: 'Company Brief', initials: 'CB', category: 'Earnings', time: '08:40', age: 61,
    title: 'Cloud spending outlook strengthens across software names',
    summary: 'Improving enterprise demand points to a more constructive earnings backdrop for large cloud platforms.',
    sentiment: 'bullish', confidence: 77, trap: 39, impact: 'medium', tickers: ['NQ', 'MSFT', 'AMZN', 'GOOGL'],
    reason: 'A healthier enterprise spending cycle can strengthen earnings expectations for large cloud and software companies represented in the Nasdaq 100.',
    evidence: ['The sample enterprise demand commentary improves.', 'Cloud platforms benefit from a recurring-revenue model.', 'Guidance in the illustrative scenario remains constructive.'],
    caution: 'Positive demand commentary may already be reflected in valuations. Compare earnings expectations with the price reaction.',
  },
];

export const calendarEvents = {
  '05': [{ id: 'ism', time: '10:00', title: 'ISM Services PMI', country: 'US', category: 'Growth', impact: 'high', forecast: '51.8', previous: '51.5', note: 'Services activity can shift expectations for economic momentum and rates.' }],
  '06': [{ id: 'jolts', time: '10:00', title: 'JOLTS job openings', country: 'US', category: 'Labor', impact: 'high', forecast: '7.1M', previous: '7.2M', note: 'Labor demand is relevant to the Fed’s assessment of inflation and employment.' }],
  '07': [{ id: 'fed-wed', time: '14:00', title: 'Fed policy discussion', country: 'US', category: 'Fed', impact: 'medium', forecast: '—', previous: '—', note: 'Policy language can influence the expected path of interest rates.' }],
  '08': [
    { id: 'cpi', time: '08:30', title: 'US Consumer Price Index', country: 'US', category: 'Inflation', impact: 'high', forecast: '0.2%', previous: '0.3%', note: 'A key inflation catalyst for yields, rate expectations, and growth-stock valuations.' },
    { id: 'claims', time: '08:30', title: 'Initial jobless claims', country: 'US', category: 'Labor', impact: 'high', forecast: '225K', previous: '219K', note: 'A weekly read on the labor market. Watch the trend rather than a single print.' },
    { id: 'speaker', time: '10:00', title: 'Fed member speaks', country: 'US', category: 'Fed', impact: 'medium', forecast: '—', previous: '—', note: 'Listen for comments on inflation persistence and the pace of potential easing.' },
  ],
  '09': [{ id: 'sentiment', time: '10:00', title: 'Consumer sentiment', country: 'US', category: 'Consumer', impact: 'medium', forecast: '68.0', previous: '67.5', note: 'Consumer expectations can affect inflation assumptions and the risk backdrop.' }],
};

export const chartPaths = {
  '1H': 'M0 49 L9 48 L17 53 L25 43 L34 47 L44 34 L53 40 L62 35 L70 38 L79 26 L89 31 L99 24 L108 29 L117 20 L126 24 L136 14 L144 20 L154 14 L163 22 L172 16 L182 19 L191 8 L200 13 L210 10 L220 6',
  '4H': 'M0 52 L12 58 L23 47 L34 49 L46 35 L57 40 L69 45 L80 39 L92 32 L103 38 L115 24 L126 30 L138 20 L149 25 L161 15 L172 20 L184 12 L195 17 L208 8 L220 6',
  '1D': 'M0 55 L10 42 L22 45 L35 36 L46 51 L58 55 L68 39 L80 44 L92 32 L104 34 L116 29 L128 41 L140 34 L152 20 L164 27 L176 23 L188 17 L200 20 L210 10 L220 6',
};
