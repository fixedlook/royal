import { test, expect } from '@playwright/test';

const openBrief = async page => {
  await page.goto('/#radar');
  await page.locator('.story-title').first().click();
  await page.locator('.news-drawer').evaluate(element => Promise.all(element.getAnimations().filter(animation => animation.effect.getTiming().iterations !== Infinity).map(animation => animation.finished.catch(() => {}))));
};

test('open-form dragon, new local fonts, and glass styling load together', async ({ page }) => {
  await page.goto('/');
  await expect(page.getByRole('heading', { name: 'Clarity is your edge.' })).toBeVisible();
  await expect(page.locator('.dragon-art')).toHaveAttribute('src', /dragon-flow\.webp/);
  await expect(page.locator('.dragon-art')).toHaveAttribute('alt', /four attached legs.*head on the right.*tail ending on the left/);
  expect(await page.locator('.dragon-art').evaluate(image => image.complete && image.naturalWidth > 0)).toBe(true);
  await expect(page.locator('.hero-copy h1')).toHaveCSS('font-family', /Syne/);
  await expect(page.locator('.dragon-hero')).toHaveCSS('backdrop-filter', /blur/);
  await expect(page.locator('.hero-lens')).toContainText('DEMO LENS');
});

for (const method of ['close button','click away','Escape']) {
  test(`signal brief exits smoothly via ${method} before being removed`, async ({ page }) => {
    await openBrief(page);
    if (method === 'close button') await page.getByRole('button', { name: 'Close story detail', exact: true }).click();
    else if (method === 'click away') await page.locator('.drawer-overlay').click({ position: { x: 30, y: 250 } });
    else await page.keyboard.press('Escape');
    await expect(page.locator('.drawer-overlay')).toHaveAttribute('data-state', 'closing');
    await expect(page.locator('.news-drawer')).toHaveCSS('animation-name', 'brief-out');
    expect(await page.evaluate(() => document.body.style.overflow)).toBe('hidden');
    await expect(page.locator('.drawer-overlay')).toHaveCount(0);
    expect(await page.evaluate(() => document.body.style.overflow)).toBe('');
  });
}

test('dialogs and small menus also retain their exit animation', async ({ page }) => {
  await page.goto('/#radar');
  await page.getByRole('button', { name: 'Display settings', exact: true }).click();
  await page.locator('.modal').evaluate(element => Promise.all(element.getAnimations().filter(animation => animation.effect.getTiming().iterations !== Infinity).map(animation => animation.finished.catch(() => {}))));
  await page.getByRole('button', { name: 'Done', exact: true }).click();
  await expect(page.locator('.modal-overlay')).toHaveAttribute('data-state', 'closing');
  await expect(page.locator('.modal')).toHaveCSS('animation-name', 'glass-out');
  await expect(page.locator('.modal-overlay')).toHaveCount(0);
  await page.getByRole('button', { name: 'Filters', exact: true }).click();
  await page.getByRole('button', { name: 'Apply', exact: true }).click();
  await expect(page.locator('.filter-popover')).toHaveClass(/is-exiting/);
  await expect(page.locator('.filter-popover')).toHaveCount(0);
});

test('reopening a dismissing brief cancels its removal cleanly', async ({ page }) => {
  await openBrief(page);
  await page.getByRole('button', { name: 'Close story detail', exact: true }).click();
  await expect(page.locator('.drawer-overlay')).toHaveAttribute('data-state', 'closing');
  await page.locator('.story-title').first().dispatchEvent('click');
  await expect(page.locator('.drawer-overlay')).toHaveAttribute('data-state', 'open');
  await page.locator('.news-drawer').evaluate(element => Promise.all(element.getAnimations().filter(animation => animation.effect.getTiming().iterations !== Infinity).map(animation => animation.finished.catch(() => {}))));
  await expect(page.getByRole('dialog', { name: 'News signal detail' })).toBeVisible();
});

test('OS reduced motion dismisses without a slide animation', async ({ page }) => {
  await page.emulateMedia({ reducedMotion: 'reduce' });
  await openBrief(page);
  await expect(page.locator('.news-drawer')).toHaveCSS('animation-name', 'none');
  await page.keyboard.press('Escape');
  await expect(page.locator('.drawer-overlay')).toHaveCount(0);
});

test.describe('phone touch interaction', () => {
  test.use({ viewport: { width:390,height:844 }, isMobile:true, hasTouch:true });
  test('tap zoom persists until tapped again or focus leaves the scene', async ({ page }) => {
    await page.goto('/');
    const animate = page.getByRole('button', { name:'Animate dragon', exact:true });
    await expect(page.locator('.touch-hint')).toBeVisible();
    await animate.tap({ position:{ x:25,y:400 } });
    await expect(animate).toHaveAttribute('aria-pressed','true');
    await animate.tap({ position:{ x:25,y:400 } });
    await expect(animate).toHaveAttribute('aria-pressed','false');
  });
});
