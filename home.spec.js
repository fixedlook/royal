import { test, expect } from '@playwright/test';

test('cinematic home loads its dragon and opens the radar', async ({ page }) => {
  await page.goto('/');
  await expect(page.getByRole('heading', { name: 'Clarity is your edge.' })).toBeVisible();
  await expect(page.locator('.dragon-art')).toBeVisible();
  expect(await page.locator('.dragon-art').evaluate(image => image.complete && image.naturalWidth > 0)).toBe(true);
  await page.getByRole('button', { name: 'Open news radar', exact: true }).click();
  await expect(page.getByRole('heading', { name: 'News radar', exact: true })).toBeVisible();
  await expect(page.locator('.story-card')).toHaveCount(8);
  await page.getByRole('button', { name: 'Home', exact: true }).click();
  await expect(page.getByRole('heading', { name: 'Clarity is your edge.' })).toBeVisible();
});

test('dragon responds to hover, pointer movement, and keyboard activation', async ({ page }) => {
  await page.goto('/');
  const hero = page.locator('.dragon-hero');
  await hero.hover({ position: { x: 150, y: 150 } });
  await expect(hero).toHaveClass(/is-hovered/);
  expect(await hero.evaluate(element => parseFloat(element.style.getPropertyValue('--pointer-x')))).not.toBe(0);
  const activate = page.getByRole('button', { name: 'Animate dragon', exact: true });
  await activate.focus();
  await page.keyboard.press('Enter');
  await expect(hero).toHaveClass(/is-awakened/);
  await page.keyboard.press('Enter');
  await expect(hero).not.toHaveClass(/is-awakened/);
});

test('reduced motion keeps the dragon and all scores completely static', async ({ page }) => {
  await page.emulateMedia({ reducedMotion: 'reduce' });
  await page.goto('/');
  await page.locator('.dragon-hero').hover({ position: { x: 130, y: 130 } });
  await expect(page.locator('.dragon-float')).toHaveCSS('animation-name', 'none');
  await expect(page.locator('.dragon-scene')).toHaveCSS('transform', 'none');
  await page.getByRole('button', { name: 'Open news radar', exact: true }).click();
  await expect(page.locator('.price-line')).toHaveCSS('animation-name', 'none');
  await expect(page.locator('.confidence-card .large-metric')).toHaveText('79%HIGH');
  await expect(page.locator('.trap-card .large-metric')).toHaveText('32/100');
});

test('home and radar reflow cleanly across phone, tablet, and desktop', async ({ page }) => {
  const errors=[];
  page.on('pageerror', error => errors.push(error.message));
  await page.goto('/');
  for (const width of [320,390,768,1024,1440]) {
    await page.setViewportSize({ width, height: 900 });
    expect(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth)).toBe(true);
  }
  await page.getByRole('button', { name: 'Open news radar', exact: true }).click();
  for (const width of [320,390,768,1024,1440]) {
    await page.setViewportSize({ width, height: 900 });
    expect(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth)).toBe(true);
  }
  expect(errors).toEqual([]);
});

test('app motion preference pauses the dragon and keeps white bullish badges', async ({ page }) => {
  await page.goto('/');
  await expect(page.locator('.signal-badge.bullish').first()).toHaveCSS('background-color', 'rgb(255, 255, 255)');
  await page.getByRole('button', { name: 'Display settings', exact: true }).click();
  await page.getByRole('switch', { name: 'Reduce motion', exact: true }).click();
  await page.getByRole('button', { name: 'Done', exact: true }).click();
  await expect(page.locator('.dragon-float')).toHaveCSS('animation-name', 'none');
  await expect(page.locator('.dragon-scene')).toHaveCSS('transform', 'none');
  await page.reload();
  await expect(page.locator('.dragon-float')).toHaveCSS('animation-name', 'none');
});

test('home news previews and signal guide remain interactive', async ({ page }) => {
  await page.goto('/');
  await page.locator('.home-preview-stories .story-title').first().click();
  await expect(page.getByRole('dialog', { name: 'News signal detail' })).toBeVisible();
  await page.keyboard.press('Escape');
  await expect(page.locator('.drawer-overlay')).toHaveCount(0);
  await page.locator('.feature-card').nth(1).click();
  await expect(page.getByRole('dialog')).toContainText('Confidence');
  await page.keyboard.press('Escape');
});

test('keyboard search opens the radar from home', async ({ page }) => {
  await page.goto('/');
  await expect(page.getByRole('heading', { name: 'Clarity is your edge.' })).toBeVisible();
  await page.keyboard.press('/');
  const search = page.getByRole('textbox', { name: 'Search news' });
  await expect(search).toBeFocused();
  await search.fill('chip');
  await expect(page.locator('.story-card')).toHaveCount(2);
});
