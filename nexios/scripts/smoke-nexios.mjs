import { chromium } from 'playwright';

const executablePath = process.env.CHROME_PATH || '/home/ubuntu/.local/bin/google-chrome';
const browser = await chromium.launch({ headless: true, executablePath, args: ['--no-sandbox'] });
const page = await browser.newPage({ viewport: { width: 1440, height: 960 } });
const results = [];
const check = (name, ok) => results.push(`${ok ? 'PASS' : 'FAIL'} ${name}`);

try {
  await page.goto('http://127.0.0.1:4174/', { waitUntil: 'networkidle' });
  await page.waitForTimeout(1400);
  const skip = page.getByRole('button', { name: /skip setup/i });
  if (await skip.count()) await skip.click();
  await page.getByRole('button', { name: /swipe up|unlock/i }).click();

  await page.locator('button[aria-label="Open control centre"]').click();
  await page.locator('.nx-tile', { hasText: 'Wi‑Fi' }).click();
  const wifiTile = await page.locator('.nx-tile', { hasText: 'Wi‑Fi' }).first().textContent();
  check('control centre wifi toggle changes visible state', !!wifiTile?.includes('Off'));
  await page.locator('button[aria-label="Close control centre"]').click();

  await page
    .getByRole('button', { name: /^Nexi AI/ })
    .first()
    .click();
  await page
    .getByPlaceholder('Ask Nexi AI')
    .fill('summarise NexiOS protects privacy. It uses explicit permissions.');
  await page.getByRole('button', { name: 'Send' }).click();
  await page.waitForTimeout(800);
  const aiText = await page.locator('.nx-message-list').textContent();
  check('AI deterministic response appears', !!aiText?.includes('Summary'));
  await page.locator('button[aria-label="Close app"]').first().click();

  await page
    .getByRole('button', { name: /^Connect/ })
    .first()
    .click();
  await page.locator('.nx-setting-row', { hasText: 'Development discovery' }).getByRole('switch').click();
  const first = page.locator('.nx-device-card').first();
  await first.getByPlaceholder('Fixture code').fill('000000');
  await first.getByRole('button', { name: 'Pair' }).click();
  const wrongText = await first.textContent();
  check('wrong Connect pairing code does not pair', !wrongText?.includes('paired and connected'));
  await first.getByPlaceholder('Fixture code').fill('246810');
  await first.getByRole('button', { name: 'Pair' }).click();
  const rightText = await page.locator('.nx-device-card').first().textContent();
  check('correct Connect pairing code pairs fixture', !!rightText?.includes('paired and connected'));
  await page.locator('button[aria-label="Close app"]').first().click();

  await page
    .getByRole('button', { name: /^Direct/ })
    .first()
    .click();
  await page.getByPlaceholder('Message locally').fill('Local transport smoke test');
  await page.getByRole('button', { name: 'Send' }).click();
  const directText = await page.locator('.nx-message-list').textContent();
  check('Direct message is labelled local-only', !!directText?.includes('Stored locally only'));

  console.log(results.join('\n'));
  if (results.some((result) => result.startsWith('FAIL'))) process.exitCode = 1;
} finally {
  await browser.close();
}
