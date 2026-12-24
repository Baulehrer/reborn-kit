// Plays the browser version of a port: node web_check.cjs PAGE.html FOLDER [FILE of the original game ...]
// Needs playwright-core (NODE_PATH) and a browser: WEB_BROWSER=chromium or firefox, WEB_BROWSER_PATH=its program.
// Loads the files, starts the game, opens its menu, and looks after a reload whether the browser kept them. Pictures go
// into FOLDER. Without files it only looks at the start menu, or also plays with PLAY=1.
const assert = require("node:assert/strict");
const fs = require("node:fs");
const http = require("node:http");
const path = require("node:path");
const playwright = require("playwright-core");

const [page_, folder, ...files] = process.argv.slice(2);
const pause = milliseconds => new Promise(done => setTimeout(done, milliseconds));

(async () => {
  fs.mkdirSync(folder, { recursive: true });
  const server = http.createServer((request, answer) => {
    answer.writeHead(request.url === "/" ? 200 : 404, { "Content-Type": "text/html; charset=utf-8" });
    answer.end(request.url === "/" ? fs.readFileSync(page_) : "");
  });
  await new Promise(done => server.listen(0, "127.0.0.1", done));
  const kind = process.env.WEB_BROWSER || "chromium";
  const browser = await playwright[kind].launch({
    executablePath: process.env.WEB_BROWSER_PATH, args: kind === "chromium" ? ["--enable-unsafe-swiftshader", "--autoplay-policy=user-gesture-required"] : [],
    firefoxUserPrefs: { "webgl.force-enabled": true },
  });
  const problems = [], lines = [];
  try {
    const context = await browser.newContext({ viewport: { width: 1280, height: 720 } });
    const page = await context.newPage();
    page.on("pageerror", error => problems.push(error.message));
    page.on("console", line => lines.push(line.text()));
    page.on("request", request => assert.match(request.url(), /^(http:\/\/127\.0\.0\.1:\d+\/(favicon\.ico)?$|data:|blob:)/, "The page must work alone"));
    const open = async () => {
      await page.waitForFunction(() => document.getElementById("message").hidden, null, { timeout: 30000 });
      await pause(1500);
    };
    // Remembers the sound output of the game.
    await page.addInitScript(() => {
      const Original = window.AudioContext;
      window.AudioContext = class extends Original { constructor(...all) { super(...all); window.testSound = this; } };
    });
    let number = 0;
    const shot = async name => { await page.screenshot({ path: path.join(folder, `${++number}-${name}.png`) }); };
    await page.goto(`http://127.0.0.1:${server.address().port}/`);
    await open();
    await shot("start");
    const bounds = await page.locator("#canvas").boundingBox();
    assert.deepEqual([bounds.width, bounds.height], [1280, 720], "The game fills the page");
    if (files.length) {
      // "Load disks" has the focus after opening the page of the disks.
      await page.mouse.click(Number(process.env.DISKS_X || 170), Number(process.env.DISKS_Y || 650));
      await pause(600);
      await shot("disks");
      const chooser = page.waitForEvent("filechooser", { timeout: 15000 });
      await page.mouse.click(Number(process.env.LOAD_X || 950), Number(process.env.LOAD_Y || 228));
      await (await chooser).setFiles(files);
      await pause(Number(process.env.IMPORT_TIME || 6000));
      await shot("loaded");
      assert.deepEqual(await page.evaluate(() => Module.FS.analyzePath("/tmp/chosen").exists ? Module.FS.readdir("/tmp/chosen/1").length - 2 : 0), 0,
                       "Copies of the disks are removed");
      await page.keyboard.press("Escape");
      await pause(800);
      await shot("ready");
    }
    if (files.length || process.env.PLAY) {
      await page.keyboard.press("Enter");
      await pause(Number(process.env.PLAY_TIME || 6000));
      await shot("game");
      assert.equal(await page.evaluate(() => window.testSound?.state), "running", "The game has sound");
      const rate = await page.evaluate(() => new Promise(done => {
        let count = 0; const start = performance.now();
        const next = () => { ++count; performance.now() - start > 3000 ? done(count / 3) : requestAnimationFrame(next); };
        next();
      }));
      await page.keyboard.press("Escape");
      await pause(1000);
      await shot("menu");
      await page.reload();
      await open();
      await shot("again");
      console.log(`Pictures in a second: ${rate.toFixed(0)}`);
    }
    assert.deepEqual(problems, []);
    console.log(`${kind} ${browser.version()}: the page works`);
  } catch (error) {
    console.error([...problems, ...lines.slice(-10)].join("\n"));
    throw error;
  } finally {
    fs.writeFileSync(path.join(folder, "console.txt"), lines.join("\n") + "\n");
    await browser.close();
    server.close();
  }
})().catch(error => { console.error(error); process.exitCode = 1; });
