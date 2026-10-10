import { test, expect } from '@playwright/test';

test.beforeEach(async ({ page }) => {
  await page.goto('/#radar');
});

test('demo dashboard, sentiment filtering, search, and sorting', async ({ page }) => {
  await expect(page.getByRole('heading', { name: 'News radar', exact: true })).toBeVisible();
  await expect(page.locator('.story-card')).toHaveCount(8);
  await page.getByRole('button', { name: 'Bearish 3', exact: true }).click();
  await expect(page.locator('.story-card')).toHaveCount(3);
  await page.getByRole('button', { name: 'All news 8', exact: true }).click();
  await page.getByRole('textbox', { name: 'Search news' }).fill('chip');
  await expect(page.locator('.story-card')).toHaveCount(2);
  await page.getByRole('button', { name: 'Clear all', exact: true }).click();
  await page.getByLabel('Sort stories').selectOption('trap');
  await expect(page.locator('.story-title').first()).toContainText('Options positioning');
  await page.getByLabel('Sort stories').selectOption('confidence');
  await expect(page.locator('.story-title').first()).toContainText('Inflation cools');
});

test('category filters and elevated trap-risk filters', async ({ page }) => {
  await page.getByRole('button', { name: 'Filters', exact: true }).click();
  await page.getByRole('switch', { name: 'Show only high trap risk stories' }).click();
  await page.getByRole('button', { name: 'Apply', exact: true }).click();
  await expect(page.locator('.story-card')).toHaveCount(3);
  await page.getByRole('button', { name: 'Clear all', exact: true }).click();
  await page.getByRole('button', { name: 'Filters', exact: true }).click();
  await page.getByLabel('Category', { exact: true }).selectOption('Technology');
  await page.getByRole('button', { name: 'Apply', exact: true }).click();
  await expect(page.locator('.story-card')).toHaveCount(2);
});

test('watchlist persists and story detail has context', async ({ page }) => {
  await page.locator('.story-card').first().getByRole('button', { name: 'Remove from watchlist' }).click();
  await page.getByRole('button', { name: 'Watchlist 2', exact: true }).click();
  await expect(page.locator('.story-card')).toHaveCount(2);
  await page.reload();
  await page.getByRole('button', { name: 'Watchlist 2', exact: true }).click();
  await expect(page.locator('.story-card')).toHaveCount(2);
  await page.locator('.story-title').first().click();
  const drawer = page.getByRole('dialog', { name: 'News signal detail' });
  await expect(drawer.getByRole('heading', { name: 'Why it could move NQ' })).toBeVisible();
  await expect(drawer.getByRole('heading', { name: 'Watch for the trap' })).toBeVisible();
  await page.keyboard.press('Escape');
  await expect(drawer).not.toBeVisible();
});

test('alert rule can be created, paused, restored, and removed', async ({ page }) => {
  await page.getByRole('button', { name: 'Signal alerts', exact: true }).click();
  await page.getByRole('button', { name: 'Create rule', exact: true }).click();
  await page.getByLabel('Rule name', { exact: true }).fill('My NQ bullish setup');
  await page.getByLabel('Signal direction', { exact: true }).selectOption('bullish');
  await page.getByRole('slider', { name: 'Minimum confidence', exact: true }).focus();
  await page.keyboard.press('ArrowRight');
  await page.getByRole('button', { name: 'Save rule', exact: true }).click();
  await expect(page.locator('.alert-rule-card')).toHaveCount(1);
  await expect(page.locator('.alert-rule-card')).toContainText('81%');
  await page.getByRole('switch', { name: 'Pause My NQ bullish setup' }).click();
  await expect(page.locator('.alert-rule-card')).toContainText('Rule paused');
  await page.reload();
  await page.getByRole('button', { name: 'Signal alerts 1', exact: true }).click();
  await expect(page.locator('.alert-rule-card')).toHaveCount(1);
  await page.getByRole('switch', { name: 'Enable My NQ bullish setup' }).click();
  await page.getByRole('button', { name: 'Delete My NQ bullish setup' }).click();
  await expect(page.locator('.alert-rule-card')).toHaveCount(0);
});

test('calendar selection and event explanations', async ({ page }) => {
  await page.getByRole('button', { name: 'Economic calendar', exact: true }).click();
  await expect(page.locator('.event-row')).toHaveCount(3);
  await page.locator('.event-row').first().click();
  await expect(page.locator('.event-details')).toContainText('A key inflation catalyst');
  await page.locator('.calendar-days button').nth(1).click();
  await expect(page.locator('.calendar-table-top')).toContainText('Tuesday’s catalysts');
  await expect(page.locator('.event-row')).toHaveCount(1);
  await page.getByLabel('Filter calendar impact').selectOption('medium');
  await expect(page.getByRole('heading', { name: 'No matching catalysts.' })).toBeVisible();
});

test('preferences persist and preview disclosures are explicit', async ({ page }) => {
  await page.getByRole('button', { name: 'Display settings', exact: true }).click();
  await page.getByRole('switch', { name: 'Compact intelligence feed', exact: true }).click();
  await page.getByRole('switch', { name: 'Reduce motion', exact: true }).click();
  await page.getByRole('button', { name: 'Done', exact: true }).click();
  await expect(page.locator('.story-summary')).toHaveCount(0);
  await page.reload();
  await expect(page.locator('.story-summary')).toHaveCount(0);
  await page.getByRole('button', { name: 'Demo mode', exact: true }).click();
  await expect(page.getByRole('dialog')).toContainText('no live feed or analysis running');
  await page.keyboard.press('Escape');
  await expect(page.getByRole('dialog')).not.toBeVisible();
});

test('responsive layouts have no horizontal overflow or runtime errors', async ({ page }) => {
  const errors = [];
  page.on('pageerror', e => errors.push(e.message));
  for (const width of [320, 390, 768, 1024, 1440]) {
    await page.setViewportSize({ width, height: 900 });
    expect(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth)).toBe(true);
  }
  await page.setViewportSize({ width: 390, height: 844 });
  await page.getByRole('button', { name: 'Open navigation', exact: true }).click();
  await page.getByRole('button', { name: 'Watchlist 3', exact: true }).click();
  await expect(page.getByRole('heading', { name: 'Your watchlist' })).toBeVisible();
  await expect(page.locator('.story-card')).toHaveCount(3);
  expect(errors).toEqual([]);
});
