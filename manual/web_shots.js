// Takes the pictures of the web page. Start "node simulator/web/server.js" first:  node manual/web_shots.js
const fs = require('fs');
const path = require('path');
const { openBrowser } = require('./browser');

const ADDRESS = 'http://localhost:8123';
const PAGES = ['midi', 'pcmap', 'bluetooth', 'external', 'order', 'setlist', 'wifi', 'device', 'backup', 'firmware'];
const DESKTOP = { width: 800, height: 610 };
const PHONE = { width: 390, height: 620 };
const SETTINGS = fs.readFileSync(path.join(__dirname, '..', 'source', 'CMakeLists.txt'), 'utf8');
const INFORMATION = { version: SETTINGS.match(/PROJECT_VER "([^"]+)"/)[1], board: 'Waveshare 4.3B', max_size: 4194304 };
const INSTALLER = { width: 760, height: 640 };
const INSTALLER_ADDRESS = 'http://localhost:8124';
const LOADING_MS = 900;
const LANGUAGES = [['ko-KR', 'images'], ['en-US', 'images_english']];

async function takeShots(browser, locale, folder) {
    const page = await browser.newPage({ viewport: DESKTOP, deviceScaleFactor: 2, locale });
    const save = (name) => page.screenshot({ path: path.join(__dirname, folder, `web_${name}.png`) });

    await page.route(`${INSTALLER_ADDRESS}/**`, (route) => {
        const name = path.basename(new URL(route.request().url()).pathname);
        return name === 'firmware.json' ? route.fulfill({ json: { version: INFORMATION.version, parts: [] } })
            : route.fulfill({ path: path.join(__dirname, '..', 'installer', name) });
    });
    await page.route('**/update', (route) => route.fulfill({ json: INFORMATION }));
    await page.goto(ADDRESS);
    await page.waitForTimeout(LOADING_MS);
    for (const name of PAGES) {
        await page.click(`nav a[href="#${name}"]`);
        await page.evaluate(() => { document.activeElement.blur(); scrollTo(0, 0); });
        await save(name);
    }
    await page.setViewportSize(PHONE);
    await page.click('nav a[href="#midi"]');
    await save('phone');
    await page.setViewportSize(INSTALLER);
    await page.goto(`${INSTALLER_ADDRESS}/index.html`);
    await page.waitForSelector('button.main:enabled');
    await save('installer');
    await page.close();
}

(async () => {
    const browser = await openBrowser();
    for (const [locale, folder] of LANGUAGES) {
        await takeShots(browser, locale, folder);
    }
    await browser.close();
})();
