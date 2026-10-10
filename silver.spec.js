import { test, expect } from '@playwright/test';

const pseudo = (page, selector, part, property) => page.locator(selector).first().evaluate((element,args) => getComputedStyle(element,args.part).getPropertyValue(args.property), {part,property});

const isGray = color => {
  const values=color.match(/[\d.]+/g)?.map(Number);
  return values && values.length>=3 && values[0]===values[1] && values[1]===values[2];
};

test('all three summary widgets use a neutral gray palette', async ({ page }) => {
  await page.goto('/#radar');
  await expect(page.getByRole('heading',{name:'News radar',exact:true})).toBeVisible();
  for(const selector of ['.bullish-segment','.risk-scale > span:first-child','.confidence-progress','.brand-mark','.bias-arrow']) {
    const colors=await page.locator(selector).first().evaluate(element=>{
      const style=getComputedStyle(element);
      return [style.color,style.backgroundColor,style.stroke,style.backgroundImage].join(' ');
    });
    for(const color of colors.match(/rgba?\([^)]+\)/g)||[]) expect(isGray(color)).toBeTruthy();
  }
  await expect(page.locator('.confidence-progress')).toHaveCSS('stroke','rgb(139, 139, 139)');
  await expect(page.locator('.signal-badge.bullish').first()).toHaveCSS('background-color','rgb(255, 255, 255)');
});

test('summary widgets and other panels have running idle animations without changing scores', async ({ page }) => {
  await page.goto('/#radar');
  await expect(page.locator('.confidence-card .large-metric')).toHaveText('79%HIGH');
  await expect(page.locator('.trap-card .large-metric')).toHaveText('32/100');
  expect(await pseudo(page,'.overview-card','::after','animation-name')).toBe('silver-edge');
  expect(await pseudo(page,'.story-card','::after','animation-name')).toBe('silver-edge');
  expect(await pseudo(page,'.context-card','::after','animation-name')).toBe('silver-edge');
  expect(await pseudo(page,'.confidence-ring','::after','animation-name')).toBe('confidence-orbit');
  expect(await pseudo(page,'.sentiment-distribution','::after','animation-name')).toBe('meter-reflection');
  await expect(page.locator('.risk-scale > i')).toHaveCSS('animation-name','risk-beacon');
  await expect(page.locator('.bias-arrow > svg')).toHaveCSS('animation-name','bias-drift');
  const positions=await page.locator('.confidence-ring').evaluate(async element=>{
    const orbit=document.getAnimations().find(animation=>animation.animationName==='confidence-orbit');
    const before=orbit?.currentTime;
    await new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve)));
    return [before,orbit?.currentTime];
  });
  expect(positions[1]).toBeGreaterThan(positions[0]);
  await expect(page.locator('.risk-scale > i')).toHaveAttribute('style',/left: 32%/);
  await expect(page.locator('.confidence-card .large-metric')).toHaveText('79%HIGH');
  await expect(page.locator('.trap-card .large-metric')).toHaveText('32/100');
});

test('idle decorations stop for both app and OS reduced-motion preferences', async ({ page }) => {
  await page.goto('/#radar');
  await page.getByRole('button',{name:'Display settings',exact:true}).click();
  await page.getByRole('switch',{name:'Reduce motion',exact:true}).click();
  await page.getByRole('button',{name:'Done',exact:true}).click();
  expect(await pseudo(page,'.overview-card','::after','animation-name')).toBe('none');
  expect(await pseudo(page,'.confidence-ring','::after','display')).toBe('none');
  await expect(page.locator('.risk-scale > i')).toHaveCSS('animation-name','none');
  await expect(page.locator('.bias-arrow > svg')).toHaveCSS('animation-name','none');
  await page.evaluate(()=>localStorage.removeItem('pulse.motion.v1'));
  await page.emulateMedia({reducedMotion:'reduce'});
  await page.reload();
  expect(await pseudo(page,'.overview-card','::after','animation-name')).toBe('none');
  expect(await pseudo(page,'.confidence-ring','::after','display')).toBe('none');
  await expect(page.locator('.confidence-card .large-metric')).toHaveText('79%HIGH');
  await expect(page.locator('.trap-card .large-metric')).toHaveText('32/100');
});
