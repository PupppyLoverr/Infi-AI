import { chromium } from 'playwright';

const out = 'artifacts/nexios';
const executablePath = process.env.CHROME_PATH || '/home/ubuntu/.local/bin/google-chrome';

async function screenshotSurfaces() {
  const browser = await chromium.launch({ headless: true, executablePath, args: ['--no-sandbox'] });
  const page = await browser.newPage({ viewport: { width: 1440, height: 960 } });
  const errors = [];
  page.on('console', (message) => {
    if (message.type() === 'error' && !message.text().includes('404')) errors.push(message.text());
  });
  page.on('pageerror', (error) => errors.push(error.message));

  await page.goto('http://127.0.0.1:4174/', { waitUntil: 'networkidle' });
  await page.waitForTimeout(150);
  await page.screenshot({ path: `${out}/01-boot.png`, fullPage: true });
  await page.waitForTimeout(1250);
  await page.screenshot({ path: `${out}/02-setup.png`, fullPage: true });

  const skip = page.getByRole('button', { name: /skip setup/i });
  if (await skip.count()) await skip.click();
  await page.waitForTimeout(150);
  await page.screenshot({ path: `${out}/03-lock.png`, fullPage: true });
  await page.getByRole('button', { name: /swipe up|unlock/i }).click();
  await page.waitForTimeout(300);
  await page.screenshot({ path: `${out}/04-phone-home.png`, fullPage: true });

  await page.locator('.nx-dynamic-summary').click();
  await page.waitForTimeout(150);
  await page.screenshot({ path: `${out}/05-nexi-dynamic.png`, fullPage: true });
  await page.getByRole('button', { name: 'Close' }).click();

  await page.locator('button[aria-label="Open notifications"]').click();
  await page.waitForTimeout(150);
  await page.screenshot({ path: `${out}/06-notifications.png`, fullPage: true });
  await page.locator('button[aria-label="Close notifications"]').click();

  await page.locator('button[aria-label="Open control centre"]').click();
  await page.waitForTimeout(150);
  await page.screenshot({ path: `${out}/07-control-centre.png`, fullPage: true });
  await page.locator('button[aria-label="Close control centre"]').click();

  const openApp = async (name, file) => {
    await page
      .getByRole('button', { name: new RegExp(`^${name}`) })
      .first()
      .click();
    await page.waitForTimeout(220);
    await page.screenshot({ path: `${out}/${file}`, fullPage: true });
  };
  const closeApp = async () => {
    await page.locator('button[aria-label="Close app"]').first().click();
    await page.waitForTimeout(100);
  };

  await openApp('Settings', '08-settings.png');
  await closeApp();
  await openApp('Personalise', '09-personalisation.png');
  await closeApp();
  await openApp('Privacy', '10-privacy.png');
  await closeApp();
  await openApp('Nexi AI', '11-nexi-ai.png');
  await closeApp();
  await openApp('Connect', '12-connect.png');
  await closeApp();
  await openApp('Direct', '13-direct.png');
  await closeApp();
  await openApp('Files', '14-files.png');
  await closeApp();

  await page.getByRole('button', { name: 'Tablet', exact: true }).click();
  await page.waitForTimeout(350);
  await page.screenshot({ path: `${out}/15-tablet-home.png`, fullPage: true });
  await page
    .getByRole('button', { name: /^Settings/ })
    .first()
    .click();
  await page.waitForTimeout(180);
  await page.locator('.nx-tablet-taskbar.floating button', { hasText: 'Connect' }).click();
  await page.waitForTimeout(250);
  await page.screenshot({ path: `${out}/16-tablet-split.png`, fullPage: true });

  console.log(JSON.stringify({ errors, screenshots: 16 }, null, 2));
  await browser.close();
  if (errors.length) process.exitCode = 1;
}

screenshotSurfaces().catch((error) => {
  console.error(error);
  process.exit(1);
});
