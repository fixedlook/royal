import { test, expect } from '@playwright/test';

test('Royal branding is consistent across all workspace views', async ({ page }) => {
  await page.goto('/');
  const headings = ['Clarity is your edge.', 'News radar', 'Your watchlist', 'Economic calendar', 'Signal alerts'];
  for (const [index, heading] of headings.entries()) {
    if (index > 0) await page.locator('.site-nav button').nth(index).click();
    await expect(page.getByRole('heading', { name: heading, exact: true })).toBeVisible();
    await expect(page).toHaveTitle('Royal — NQ News Intelligence');
    await expect(page.locator('meta[name="description"]')).toHaveAttribute('content', /^Royal —/);
    await expect(page.locator('.header-brand .brand-name')).toHaveText('royal.');
    await expect(page.getByRole('button', { name: 'Royal home', exact: true })).toBeVisible();
    await expect(page.locator('#root')).not.toContainText(/\bpulse\b/i);
  }
});

test('Royal home control and display settings use the new brand', async ({ page }) => {
  await page.goto('/#radar');
  await page.getByRole('button', { name: 'Royal home', exact: true }).click();
  await expect(page.getByRole('heading', { name: 'Clarity is your edge.' })).toBeVisible();
  await expect(page.locator('.hero-kicker')).toContainText('01 / ROYAL');
  await expect(page.locator('.hero-mini-mark')).toHaveText('R / NQ');
  await expect(page.locator('.hero-vertical-label')).toContainText('ROYAL / NQ');
  await page.getByRole('button', { name: 'Display settings', exact: true }).click();
  await expect(page.getByRole('heading', { name: 'Make Royal feel like yours.', exact: true })).toBeVisible();
  await expect(page.getByRole('dialog')).not.toContainText(/\bpulse\b/i);
});

test('rebranding keeps existing locally saved watchlist and preferences', async ({ page }) => {
  await page.goto('/');
  await expect(page.getByRole('heading', { name: 'Clarity is your edge.' })).toBeVisible();
  await page.evaluate(() => {
    localStorage.setItem('pulse.watchlist.v1', JSON.stringify(['inflation']));
    localStorage.setItem('pulse.compact.v1', JSON.stringify(true));
    localStorage.setItem('pulse.motion.v1', JSON.stringify(true));
  });
  await page.reload();
  await expect(page.locator('.header-brand .brand-name')).toHaveText('royal.');
  await expect(page.locator('.dragon-float')).toHaveCSS('animation-name', 'none');
  await page.getByRole('button', { name: 'Watchlist 1', exact: true }).click();
  await expect(page.locator('.story-card')).toHaveCount(1);
  await expect(page.locator('.story-summary')).toHaveCount(0);
  await page.getByRole('button', { name: 'Display settings', exact: true }).click();
  await expect(page.getByRole('switch', { name: 'Reduce motion', exact: true })).toHaveAttribute('aria-checked', 'true');
  await expect(page.getByRole('switch', { name: 'Compact intelligence feed', exact: true })).toHaveAttribute('aria-checked', 'true');
});
