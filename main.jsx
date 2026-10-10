import React from 'react';
import { createRoot } from 'react-dom/client';
import '@fontsource/syne/latin-600.css';
import '@fontsource/syne/latin-700.css';
import '@fontsource/manrope/latin-400.css';
import '@fontsource/manrope/latin-500.css';
import '@fontsource/manrope/latin-600.css';
import '@fontsource/manrope/latin-700.css';
import '@fontsource/geist-mono/latin-400.css';
import '@fontsource/geist-mono/latin-500.css';
import App from './App.jsx';
import './styles.css';
import './home.css';
import './lumen.css';
import './idle.css';

createRoot(document.getElementById('root')).render(<App />);
